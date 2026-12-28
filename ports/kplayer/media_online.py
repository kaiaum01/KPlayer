"""Network jobs for the native player. The UI runs each job in a child process."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from http.client import HTTPException
import os
from pathlib import Path
import re
import signal
import struct
import subprocess
import sys
import tempfile
import time
import unicodedata
from datetime import datetime
from urllib.error import HTTPError
from urllib.parse import urlencode, urljoin, urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener
from xml.etree import ElementTree

from news_fetch import detect_image_ext, is_safe_http_url, parse_rss_root

DATA = Path("midias/podcasts")
ARTIST_DATA = Path("midias/.artists")
BT_DEVICES = Path("midias/.bluetooth-devices.tsv")
CHUNK = 64 * 1024
AUDIO_TYPES = {
    "audio/mpeg": ".mp3", "audio/aac": ".aac", "audio/aacp": ".aac",
    "audio/mp4": ".m4a", "audio/x-m4a": ".m4a", "audio/ogg": ".ogg",
    "application/ogg": ".ogg", "audio/opus": ".opus", "audio/flac": ".flac",
    "audio/wav": ".wav", "audio/x-wav": ".wav",
}
stopping = False


class MediaRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if not is_safe_http_url(newurl):
            raise ValueError("Redirecionamento inválido")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def http(url, timeout=15):
    if not is_safe_http_url(url):
        raise ValueError("URL HTTP ou HTTPS inválida")
    request = Request(url, headers={
        "User-Agent": "KPlayer/3.2.4 (kaiaum01/KPlayer)",
        "Accept": "application/rss+xml, application/xml, application/json, audio/*, */*;q=0.8",
    })
    return build_opener(MediaRedirect()).open(request, timeout=timeout)


def read_http(url, limit=4 * 1024 * 1024):
    with http(url) as response:
        data = response.read(limit + 1)
        if len(data) > limit:
            raise ValueError("Resposta grande demais")
        return data, response.geturl()


def atomic_write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as temp:
        name = Path(temp.name)
        try:
            temp.write(data)
            temp.close()
            name.replace(path)
        finally:
            name.unlink(missing_ok=True)


def clean_field(value):
    return str(value or "").replace("\t", " ").replace("\r", " ").replace("\n", " ")


def write_rows(path, rows):
    data = "".join("\t".join(clean_field(value) for value in row) + "\n" for row in rows)
    atomic_write(path, data.encode("utf-8"))


def feed_key(url):
    return hashlib.sha256(url.encode()).hexdigest()[:24]


def feed_items(data, base):
    if isinstance(data, (bytes, bytearray)) and data.startswith(b"\xef\xbb\xbf"):
        data = data[3:]
    root = parse_rss_root(data)
    channel = root.find("channel")
    if channel is None:
        channel = root
    rows = []
    seen = set()
    for entry in channel:
        if entry.tag.rsplit("}", 1)[-1] not in {"item", "entry"}:
            continue
        title = next((child.text for child in entry if child.tag.rsplit("}", 1)[-1] == "title"), None)
        for child in entry:
            tag = child.tag.rsplit("}", 1)[-1]
            if tag == "enclosure":
                source = child.get("url", "")
            elif tag == "link" and child.get("rel") == "enclosure":
                source = child.get("href", "")
            else:
                continue
            if not source:
                continue
            url = urljoin(base, source)
            mime = child.get("type", "").split(";", 1)[0].lower()
            suffix = Path(urlsplit(url).path).suffix.lower()
            if not is_safe_http_url(url) or url in seen:
                continue
            if not mime.startswith("audio/") and mime not in AUDIO_TYPES and suffix not in AUDIO_TYPES.values():
                continue
            seen.add(url)
            rows.append((title or "Episódio", url))
            break
        if len(rows) == 120:
            break
    if not rows:
        raise ValueError("Feed sem episódios de áudio")
    name = next((child.text for child in channel if child.tag.rsplit("}", 1)[-1] == "title"), None)
    return name or urlsplit(base).hostname, rows


def subscribe(url):
    data, base = read_http(url)
    title, rows = feed_items(data, base)
    write_rows(DATA / ("feed-" + feed_key(url) + ".tsv"), [(name, link, feed_key(link)) for name, link in rows])
    feeds = DATA / "feeds.tsv"
    previous = feeds.read_text(encoding="utf-8").splitlines() if feeds.exists() else []
    kept = [tuple(row.split("\t")) for row in previous if row.split("\t")[1:2] != [url]]
    write_rows(feeds, [(title, url, feed_key(url)), *kept][:120])
    if (DATA / ("auto-" + feed_key(url))).is_file():
        name, link = rows[0]
        try:
            download(link, name)
        except (OSError, HTTPException, ValueError) as error:
            print(f"Podcast atualizado, mas o download automático falhou: {error}", file=sys.stderr)


def search(term):
    query = urlencode({"term": term, "media": "podcast", "entity": "podcast", "country": "BR", "limit": 30})
    data, _ = read_http("https://itunes.apple.com/search?" + query)
    rows = [(item.get("collectionName"), item["feedUrl"], feed_key(item["feedUrl"])) for item in json.loads(data)["results"]
            if is_safe_http_url(item.get("feedUrl", ""))]
    write_rows(DATA / "search.tsv", rows)


def discover():
    catalog = json.loads(Path(__file__).with_name("podcast_catalog.json").read_text(encoding="utf-8"))
    rows = []
    covers = []
    for show in catalog:
        feed = show.get("feedUrl", "")
        if not is_safe_http_url(feed):
            continue
        key = feed_key(feed)
        rows.append((show["title"], feed, key, show["description"]))
        art = show.get("artwork", "")
        target = DATA / ("art-" + key)
        if is_safe_http_url(art) and not target.exists():
            covers.append((art, target))
    if not rows:
        raise ValueError("Catálogo de podcasts indisponível")
    write_rows(DATA / "discover-v2.tsv", rows)
    with ThreadPoolExecutor(max_workers=8) as workers:
        list(workers.map(cache_podcast_art, covers))


def cache_podcast_art(cover):
    url, target = cover
    try:
        image, _ = read_http(url, limit=512 * 1024)
        if detect_image_ext(image) in (".jpg", ".png"):
            atomic_write(target, image)
    except (OSError, ValueError, HTTPException):
        pass


def audio_save(url, directory, stem, recording=False):
    directory.mkdir(parents=True, exist_ok=True)
    with http(url, timeout=5 if recording else 25) as response:
        mime = response.headers.get_content_type()
        suffix = AUDIO_TYPES.get(mime)
        if not suffix:
            candidate = Path(urlsplit(response.geturl()).path).suffix.lower()
            if mime in {"application/octet-stream", "binary/octet-stream"} and candidate in AUDIO_TYPES.values():
                suffix = candidate
        if not suffix:
            raise ValueError("Formato de áudio da transmissão não suportado")
        target = directory / (stem + suffix)
        expected = response.headers.get("Content-Length")
        with tempfile.NamedTemporaryFile(dir=directory, suffix=".part", delete=False) as temp:
            partial = Path(temp.name)
            total = 0
            try:
                try:
                    while not stopping:
                        chunk = response.read1(CHUNK)
                        if not chunk:
                            break
                        total += len(chunk)
                        if total > 512 * 1024 * 1024:
                            if recording:
                                break
                            raise ValueError("Episódio excede 512 MiB")
                        temp.write(chunk)
                except (OSError, HTTPException):
                    if not (recording and total):
                        raise
                if stopping and not recording:
                    raise ValueError("Download cancelado")
                if not recording and expected and total != int(expected):
                    raise ValueError("Download incompleto")
                if not total:
                    raise ValueError("Nenhum áudio recebido")
                temp.close()
                partial.replace(target)
                return target
            finally:
                temp.close()
                partial.unlink(missing_ok=True)


def download(url, title):
    signal.signal(signal.SIGTERM, stop_recording)
    episode_id = feed_key(url)
    directory = DATA / "episodes"
    target = next((path for path in directory.glob(episode_id + ".*")
                   if path.suffix in AUDIO_TYPES.values() and path.is_file()), None)
    if target is None:
        target = audio_save(url, directory, episode_id)
    listing = DATA / "downloads.tsv"
    old = listing.read_text(encoding="utf-8").splitlines() if listing.exists() else []
    rows = [tuple(row.split("\t")) for row in old if row.split("\t")[1:2] != [str(target)]]
    write_rows(listing, [(title, target, episode_id), *rows][:120])


def _syncsafe_encode(val: int) -> bytes:
    return bytes([
        (val >> 21) & 0x7F,
        (val >> 14) & 0x7F,
        (val >> 7) & 0x7F,
        val & 0x7F,
    ])


def _syncsafe_decode(raw: bytes) -> int:
    return ((raw[0] & 0x7F) << 21) | ((raw[1] & 0x7F) << 14) | ((raw[2] & 0x7F) << 7) | (raw[3] & 0x7F)


def _id3_frame(frame_id: bytes, payload: bytes) -> bytes:
    return frame_id + struct.pack(">I", len(payload)) + b"\x00\x00" + payload


def _build_apic_frame(image_bytes: bytes, mime: str) -> bytes:
    payload = b"\x00" + mime.encode("ascii", "ignore") + b"\x00\x03\x00" + image_bytes
    return _id3_frame(b"APIC", payload)


def _build_uslt_frame(lyrics_text: str) -> bytes:
    enc_text = lyrics_text.encode("utf-16")
    # ID3v2.3 USLT: encoding=1 (UTF-16 w/ BOM), lang='por', empty descriptor (UTF-16 NUL), text
    payload = b"\x01por\xff\xfe\x00\x00" + enc_text
    return _id3_frame(b"USLT", payload)


def _embed_mp3_tags(path: Path, *, image_bytes: bytes | None = None,
                    image_ext: str = ".jpg", lyrics_text: str | None = None) -> bool:
    if path.suffix.lower() != ".mp3" or (not image_bytes and not lyrics_text):
        return False
    if not path.is_file() or path.stat().st_size > 150 * 1024 * 1024:
        return False
    raw = path.read_bytes()
    has_id3 = len(raw) >= 10 and raw[:3] == b"ID3" and raw[3] in (2, 3, 4)
    old_frames = b""
    audio_data = raw
    if has_id3:
        tag_size = _syncsafe_decode(raw[6:10])
        if 10 + tag_size <= len(raw):
            flags = raw[5]
            ver = raw[3]
            body = raw[10:10 + tag_size]
            audio_data = raw[10 + tag_size:]
            if ver == 3 and not (flags & 0xC0):
                # Keep existing ID3v2.3 frames except any old APIC/USLT we are replacing
                pos = 0
                kept = bytearray()
                while pos + 10 <= len(body):
                    fid = body[pos:pos + 4]
                    if fid == b"\x00\x00\x00\x00" or not all(65 <= b <= 90 or 48 <= b <= 57 for b in fid):
                        break
                    fsize = struct.unpack(">I", body[pos + 4:pos + 8])[0]
                    end = pos + 10 + fsize
                    if end > len(body):
                        break
                    if not ((image_bytes and fid == b"APIC") or (lyrics_text and fid == b"USLT")):
                        kept.extend(body[pos:end])
                    pos = end
                old_frames = bytes(kept)
            elif ver == 4 and not (flags & 0xC0):
                # Upgrade-free preservation: skip re-writing v2.4 header safely if unknown
                pos = 0
                kept = bytearray()
                while pos + 10 <= len(body):
                    fid = body[pos:pos + 4]
                    if fid == b"\x00\x00\x00\x00" or not all(65 <= b <= 90 or 48 <= b <= 57 for b in fid):
                        break
                    fsize = _syncsafe_decode(body[pos + 4:pos + 8])
                    end = pos + 10 + fsize
                    if end > len(body):
                        break
                    if fid in (b"TIT2", b"TPE1", b"TALB", b"TRCK", b"TDRC", b"TCON"):
                        txt = body[pos + 10:end]
                        kept.extend(_id3_frame(fid, txt))
                    pos = end
                old_frames = bytes(kept)
    new_frames = bytearray(old_frames)
    if image_bytes:
        mime = "image/png" if image_ext == ".png" else "image/jpeg"
        new_frames.extend(_build_apic_frame(image_bytes, mime))
    if lyrics_text:
        new_frames.extend(_build_uslt_frame(lyrics_text))
    padding = b"\x00" * 512
    tag_body = bytes(new_frames) + padding
    header = b"ID3\x03\x00\x00" + _syncsafe_encode(len(tag_body))
    tmp = path.with_name(f".{path.name}.tag.tmp")
    try:
        tmp.write_bytes(header + tag_body + audio_data)
        tmp.replace(path)
        return True
    except OSError:
        tmp.unlink(missing_ok=True)
        return False


def _embed_flac_tags(path: Path, *, image_bytes: bytes | None = None,
                     image_ext: str = ".jpg", lyrics_text: str | None = None) -> bool:
    if path.suffix.lower() != ".flac" or (not image_bytes and not lyrics_text):
        return False
    if not path.is_file() or path.stat().st_size > 250 * 1024 * 1024:
        return False
    raw = path.read_bytes()
    if len(raw) < 42 or raw[:4] != b"fLaC":
        return False
    blocks: list[tuple[int, bytes]] = []
    pos = 4
    while pos + 4 <= len(raw):
        hdr = raw[pos]
        is_last = bool(hdr & 0x80)
        btype = hdr & 0x7F
        blen = int.from_bytes(raw[pos + 1:pos + 4], "big")
        pos += 4
        if pos + blen > len(raw):
            return False
        blocks.append((btype, raw[pos:pos + blen]))
        pos += blen
        if is_last:
            break
    audio_data = raw[pos:]
    if not blocks:
        return False
    updated: list[tuple[int, bytes]] = []
    saw_vorbis = False
    for btype, bdata in blocks:
        if image_bytes and btype == 6:
            continue  # Replace front cover PICTURE block
        if lyrics_text and btype == 4 and len(bdata) >= 8:
            saw_vorbis = True
            vlen = int.from_bytes(bdata[:4], "little")
            vpos = 4 + vlen
            if vpos + 4 <= len(bdata):
                vendor = bdata[:vpos]
                cnt = int.from_bytes(bdata[vpos:vpos + 4], "little")
                vpos += 4
                comments: list[bytes] = []
                for _ in range(cnt):
                    if vpos + 4 > len(bdata):
                        break
                    clen = int.from_bytes(bdata[vpos:vpos + 4], "little")
                    vpos += 4
                    entry = bdata[vpos:vpos + clen]
                    vpos += clen
                    if not entry.upper().startswith((b"LYRICS=", b"UNSYNCEDLYRICS=")):
                        comments.append(entry)
                comments.append(("LYRICS=" + lyrics_text).encode("utf-8"))
                out_vc = bytearray(vendor)
                out_vc.extend(len(comments).to_bytes(4, "little"))
                for c in comments:
                    out_vc.extend(len(c).to_bytes(4, "little"))
                    out_vc.extend(c)
                updated.append((4, bytes(out_vc)))
                continue
        updated.append((btype, bdata))
    if lyrics_text and not saw_vorbis:
        vendor = b"KPlayer"
        entry = ("LYRICS=" + lyrics_text).encode("utf-8")
        vc = len(vendor).to_bytes(4, "little") + vendor + (1).to_bytes(4, "little") + len(entry).to_bytes(4, "little") + entry
        updated.append((4, vc))
    if image_bytes:
        mime = (b"image/png" if image_ext == ".png" else b"image/jpeg")
        pic = (
            (3).to_bytes(4, "big")  # Cover (front)
            + len(mime).to_bytes(4, "big") + mime
            + (0).to_bytes(4, "big")  # description len
            + (0).to_bytes(4, "big") * 4  # w, h, depth, colors
            + len(image_bytes).to_bytes(4, "big") + image_bytes
        )
        updated.append((6, pic))
    out = bytearray(b"fLaC")
    for idx, (btype, bdata) in enumerate(updated):
        flag = 0x80 if idx == len(updated) - 1 else 0x00
        out.append(flag | (btype & 0x7F))
        out.extend(len(bdata).to_bytes(3, "big"))
        out.extend(bdata)
    out.extend(audio_data)
    tmp = path.with_name(f".{path.name}.tag.tmp")
    try:
        tmp.write_bytes(bytes(out))
        tmp.replace(path)
        return True
    except OSError:
        tmp.unlink(missing_ok=True)
        return False


def _embed_media_metadata(path: Path, *, image_bytes: bytes | None = None,
                          image_ext: str = ".jpg", lyrics_text: str | None = None) -> bool:
    ext = path.suffix.lower()
    if ext == ".mp3":
        return _embed_mp3_tags(path, image_bytes=image_bytes, image_ext=image_ext, lyrics_text=lyrics_text)
    if ext == ".flac":
        return _embed_flac_tags(path, image_bytes=image_bytes, image_ext=image_ext, lyrics_text=lyrics_text)
    return False


def lyrics(track, title, artist, album, duration):
    path = Path(track)
    if path.suffix.lower() not in {".mp3", ".flac"}:
        raise ValueError("Use uma faixa MP3 ou FLAC")
    dest = path.with_suffix(".lrc")
    if dest.exists() or path.with_suffix(".LRC").exists():
        return
    if not title or not artist:
        raise ValueError("A faixa precisa de título e artista")
    chosen = None
    dur_int = 0
    try:
        dur_int = max(0, int(duration))
    except (TypeError, ValueError):
        dur_int = 0
    if dur_int > 0:
        query = urlencode({"track_name": title, "artist_name": artist, "album_name": album,
                           "duration": dur_int})
        try:
            data, _ = read_http("https://lrclib.net/api/get?" + query)
            payload = json.loads(data)
            synced = payload.get("syncedLyrics")
            plain = payload.get("plainLyrics")
            if isinstance(synced, str) and re.search(r"(?m)^\[\d+:\d+", synced):
                chosen = synced.rstrip() + "\n"
            elif isinstance(plain, str) and plain.strip():
                chosen = plain.strip() + "\n"
        except HTTPError as error:
            if error.code != 404:
                raise
    if not chosen:
        squery = urlencode({"track_name": title, "artist_name": artist})
        try:
            sdata, _ = read_http("https://lrclib.net/api/search?" + squery)
            items = json.loads(sdata)
            if isinstance(items, list):
                for item in items:
                    synced = item.get("syncedLyrics") if isinstance(item, dict) else None
                    if isinstance(synced, str) and re.search(r"(?m)^\[\d+:\d+", synced):
                        chosen = synced.rstrip() + "\n"
                        break
                if not chosen:
                    for item in items:
                        plain = item.get("plainLyrics") if isinstance(item, dict) else None
                        if isinstance(plain, str) and plain.strip():
                            chosen = plain.strip() + "\n"
                            break
        except HTTPError as error:
            if error.code != 404:
                raise
    if not chosen:
        raise ValueError("Letra não encontrada")
    if not dest.exists() and not path.with_suffix(".LRC").exists():
        atomic_write(dest, chosen.encode("utf-8"))
    _embed_media_metadata(path, lyrics_text=chosen)


def stop_recording(_sig, _frame):
    global stopping
    stopping = True


def _fetch_itunes_cover(artist: str, title: str, album: str) -> bytes | None:
    term = " ".join(part for part in (artist, title or album) if part).strip()
    if not term:
        return None
    query = urlencode({"term": term, "entity": "song", "limit": 5})
    data, _ = read_http("https://itunes.apple.com/search?" + query)
    results = json.loads(data).get("results", [])
    if not isinstance(results, list):
        return None
    for row in results:
        if not isinstance(row, dict):
            continue
        art = row.get("artworkUrl100") or row.get("artworkUrl60")
        if not isinstance(art, str) or not art.startswith("https://"):
            continue
        hd_url = re.sub(r"\d+x\d+bb\.(jpg|png)", r"600x600bb.\1", art)
        try:
            image, _ = read_http(hd_url, limit=2 * 1024 * 1024)
            if detect_image_ext(image) in (".jpg", ".png"):
                return image
        except (OSError, HTTPException, ValueError):
            continue
    return None


def cover_art(track, artist, album, title=""):
    path = Path(track)
    candidates = [path.with_suffix(".jpg"), path.with_suffix(".png")]
    candidates.extend(path.parent / name for name in
                      ("cover.jpg", "cover.png", "folder.jpg", "folder.png", "front.jpg", "front.png"))
    if any(candidate.exists() for candidate in candidates):
        return
    if not artist and not title and not album:
        raise ValueError("A faixa precisa de artista, título ou álbum para buscar a capa")

    # 1) Fast iTunes Search API (works even when album tag is missing)
    try:
        image = _fetch_itunes_cover(artist, title, album)
        if image:
            extension = detect_image_ext(image)
            if extension in (".jpg", ".png"):
                atomic_write(path.with_suffix(extension), image)
                _embed_media_metadata(path, image_bytes=image, image_ext=extension)
                return
    except (OSError, HTTPException, ValueError):
        pass

    # 2) MusicBrainz + Cover Art Archive fallback
    if not artist or not album:
        raise ValueError("Capa do álbum não encontrada")

    def quoted(value):
        return '"' + re.sub(r'([\\"])', r'\\\1', value) + '"'

    def normalized(value):
        return " ".join(unicodedata.normalize("NFKC", value).casefold().split())

    query = urlencode({"query": f"releasegroup:{quoted(album)} AND artist:{quoted(artist)}",
                       "fmt": "json", "limit": 8})
    time.sleep(1)  # Only one online job runs at a time; honor MusicBrainz's request interval.
    data, _ = read_http("https://musicbrainz.org/ws/2/release-group/?" + query)
    for group in json.loads(data).get("release-groups", []):
        credit = "".join(part.get("name", "") + part.get("joinphrase", "")
                         for part in group.get("artist-credit", []))
        identifier = group.get("id", "")
        if (normalized(group.get("title", "")) != normalized(album)
                or normalized(credit) != normalized(artist)
                or not re.fullmatch(r"[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}", identifier)):
            continue
        try:
            image, _ = read_http(f"https://coverartarchive.org/release-group/{identifier}/front-500",
                                 limit=2 * 1024 * 1024)
        except HTTPError as error:
            if error.code == 404:
                continue
            raise
        extension = detect_image_ext(image)
        if extension in (".jpg", ".png"):
            if not any(candidate.exists() for candidate in candidates):
                atomic_write(path.with_suffix(extension), image)
                _embed_media_metadata(path, image_bytes=image, image_ext=extension)
            return
    raise ValueError("Capa do álbum não encontrada")


def music_metadata(track, title, artist, album, duration, need_lyrics, need_cover):
    completed = False
    for needed, fetch, args in (
        (need_lyrics, lyrics, (track, title, artist, album, duration)),
        (need_cover, cover_art, (track, artist, album, title)),
    ):
        if needed != "1":
            continue
        try:
            fetch(*args)
            completed = True
        except (OSError, HTTPException, ValueError) as error:
            print(str(error), file=sys.stderr)
    return 0 if completed else 1


def _fold_artist_name(value):
    text = unicodedata.normalize("NFKD", str(value or "").casefold())
    text = "".join(ch for ch in text if not unicodedata.combining(ch))
    return re.sub(r"[^a-z0-9]+", " ", text).strip()


def artist_key(name):
    return hashlib.sha256(_fold_artist_name(name).encode("utf-8")).hexdigest()[:24]


def _theaudiodb_key():
    key = (os.environ.get("THEAUDIODB_API_KEY") or "123").strip()
    return key if re.fullmatch(r"[A-Za-z0-9_-]{1,32}", key) else "123"


def _artist_row_matches(row, query):
    target = _fold_artist_name(query)
    if not target:
        return False
    candidate = _fold_artist_name(row.get("strArtist") or "")
    alt = _fold_artist_name(row.get("strArtistAlternate") or "")
    if candidate == target or (alt and alt == target):
        return True
    return False


def _write_artist_tsv(key, source, profile, has_image):
    rows = [[
        "ARTIST",
        key,
        source,
        profile.get("name", ""),
        profile.get("genre", ""),
        profile.get("style", ""),
        profile.get("year", ""),
        profile.get("country", ""),
        "1" if has_image else "0",
        profile.get("bio_lang", ""),
        profile.get("bio", ""),
    ]]
    for album in profile.get("albums", [])[:16]:
        rows.append(["ALBUM", album.get("year", ""), album.get("name", "")])
    write_rows(ARTIST_DATA / "current.tsv", rows)


def _fetch_theaudiodb_albums(artist_id):
    if not artist_id or not re.fullmatch(r"\d{1,12}", str(artist_id)):
        return []
    url = f"https://www.theaudiodb.com/api/v1/json/{_theaudiodb_key()}/album.php?{urlencode({'i': str(artist_id)})}"
    raw, _ = read_http(url, limit=512 * 1024)
    payload = json.loads(raw.decode("utf-8"))
    items = payload.get("album") or []
    seen = set()
    albums = []
    for item in items:
        title = clean_field(item.get("strAlbum") or "").strip()
        if not title:
            continue
        norm = _fold_artist_name(title)
        if not norm or norm in seen:
            continue
        seen.add(norm)
        year_raw = str(item.get("intYearReleased") or "").strip()
        year = year_raw if re.fullmatch(r"\d{4}", year_raw) and year_raw != "0000" else ""
        albums.append({"name": title, "year": year})
    albums.sort(key=lambda entry: (int(entry["year"]) if entry["year"] else 0, entry["name"].casefold()), reverse=True)
    return albums[:16]


def artist_profile(artist_name, force_refresh="0"):
    query = clean_field(artist_name).strip()
    if not query:
        raise ValueError("Nome do artista vazio")
    force = str(force_refresh) == "1"
    key = artist_key(query)
    meta_path = ARTIST_DATA / f"{key}.json"
    img_path = ARTIST_DATA / f"{key}.img"

    cached = None
    if meta_path.exists():
        try:
            loaded = json.loads(meta_path.read_text(encoding="utf-8"))
            if isinstance(loaded, dict) and loaded.get("name"):
                cached = loaded
        except (OSError, ValueError):
            cached = None

    if cached and not force:
        _write_artist_tsv(key, "cache", cached, img_path.exists())
        return 0

    try:
        search_url = (
            f"https://www.theaudiodb.com/api/v1/json/{_theaudiodb_key()}/search.php?"
            f"{urlencode({'s': query})}"
        )
        raw, _ = read_http(search_url, limit=512 * 1024)
        payload = json.loads(raw.decode("utf-8"))
        rows = payload.get("artists") or []
        match = next((row for row in rows if isinstance(row, dict) and _artist_row_matches(row, query)), None)
        if not match:
            raise ValueError("Artista não encontrado")

        bio_pt = clean_field(match.get("strBiographyPT") or "").strip()
        bio_en = clean_field(match.get("strBiographyEN") or "").strip()
        bio_es = clean_field(match.get("strBiographyES") or "").strip()
        if bio_pt:
            bio, bio_lang = bio_pt, "PT"
        elif bio_en:
            bio, bio_lang = bio_en, "EN"
        elif bio_es:
            bio, bio_lang = bio_es, "ES"
        else:
            bio, bio_lang = "", ""

        thumb = str(match.get("strArtistThumb") or "").strip()
        has_image = img_path.exists()
        if thumb and is_safe_http_url(thumb) and urlsplit(thumb).scheme == "https":
            try:
                if urlsplit(thumb).hostname in ("r2.theaudiodb.com", "www.theaudiodb.com"):
                    thumb = thumb.rstrip("/") + "/small"
                image_bytes, _ = read_http(thumb, limit=512 * 1024)
                if detect_image_ext(image_bytes) in (".jpg", ".png"):
                    atomic_write(img_path, image_bytes)
                    has_image = True
            except (OSError, HTTPException, ValueError):
                pass

        try:
            albums = _fetch_theaudiodb_albums(match.get("idArtist"))
        except (OSError, HTTPException, ValueError):
            albums = cached.get("albums", []) if cached else []

        year_raw = str(match.get("intFormedYear") or "").strip()
        profile = {
            "name": clean_field(match.get("strArtist") or query).strip(),
            "genre": clean_field(match.get("strGenre") or "").strip(),
            "style": clean_field(match.get("strStyle") or "").strip(),
            "year": year_raw if re.fullmatch(r"\d{4}", year_raw) and year_raw != "0000" else "",
            "country": clean_field(match.get("strCountry") or "").strip(),
            "bio_lang": bio_lang,
            "bio": bio[:2000],
            "albums": albums,
        }
        atomic_write(meta_path, json.dumps(profile, ensure_ascii=False).encode("utf-8"))
        _write_artist_tsv(key, "online", profile, has_image)
        return 0
    except (OSError, HTTPException, ValueError) as error:
        if cached:
            print(str(error), file=sys.stderr)
            _write_artist_tsv(key, "cache", cached, img_path.exists())
            return 2
        raise


def bluetooth_command(*args, seconds=8):
    command = ["bluetoothctl", "--timeout", str(seconds), *args]
    return subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True,
                          encoding="utf-8", errors="replace", timeout=seconds + 3,
                          env={**os.environ, "LC_ALL": "C"})


def bluetooth_scan():
    write_rows(BT_DEVICES, [])
    if not re.search(r"(?m)^Controller\s", bluetooth_command("list").stdout):
        print("Nenhum adaptador Bluetooth disponível", file=sys.stderr)
        return 2
    bluetooth_command("power", "on")
    scanned = bluetooth_command("scan", "on")
    listed = bluetooth_command("devices")
    devices = {}
    for line in (scanned.stdout + "\n" + listed.stdout).splitlines():
        line = re.sub(r"\x1b\[[0-?]*[ -/]*[@-~]", "", line)
        match = re.search(r"(?:^|\[NEW\]\s+)Device ((?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}) (.+)$", line)
        if match:
            address, name = match.groups()
            devices[address.upper()] = name
    write_rows(BT_DEVICES, devices.items())
    return 0


def bluetooth_pair(address):
    if not re.fullmatch(r"(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}", address):
        raise ValueError("Endereço Bluetooth inválido")
    state = bluetooth_command("info", address).stdout
    if not re.search(r"(?m)^\s*Paired: yes\s*$", state):
        bluetooth_command("--agent", "NoInputNoOutput", "pair", address, seconds=25)
        state = bluetooth_command("info", address).stdout
    if not re.search(r"(?m)^\s*Connected: yes\s*$", state):
        bluetooth_command("connect", address, seconds=15)
        state = bluetooth_command("info", address).stdout
    if not re.search(r"(?m)^\s*Connected: yes\s*$", state):
        return 1

    sink_address = address.replace(":", "_").lower()
    try:
        for attempt in range(5):
            if attempt:
                time.sleep(1)
            sinks = subprocess.run(["pactl", "list", "short", "sinks"], capture_output=True,
                                   text=True, timeout=3, check=True).stdout
            for line in sinks.splitlines():
                fields = line.split()
                if len(fields) > 1 and fields[1].startswith("bluez_") and sink_address in fields[1].lower():
                    subprocess.run(["pactl", "set-default-sink", fields[1]], timeout=3, check=True)
                    return 0
    except (OSError, subprocess.SubprocessError):
        pass
    return 3  # Connected, without a selectable audio output.


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action")
    parser.add_argument("args", nargs=argparse.REMAINDER)
    command = parser.parse_args()
    args = command.args
    try:
        if command.action == "subscribe":
            subscribe(*args)
        elif command.action == "search":
            search(*args)
        elif command.action == "discover":
            discover()
        elif command.action == "download":
            download(*args)
        elif command.action == "bluetooth-scan":
            return bluetooth_scan()
        elif command.action == "bluetooth-pair":
            return bluetooth_pair(*args)
        elif command.action == "lyrics":
            lyrics(*args)
        elif command.action == "metadata":
            return music_metadata(*args)
        elif command.action == "artist":
            return artist_profile(*args)
        elif command.action == "record":
            signal.signal(signal.SIGTERM, stop_recording)
            stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
            station = re.sub(r"[^\w-]+", "-", args[2]).strip("-")[:56]
            audio_save(args[0], Path(args[1]), f"{stamp}-{os.getpid()}-{station}", recording=True)
        else:
            parser.error("ação desconhecida")
    except (OSError, HTTPException, ValueError, ElementTree.ParseError, subprocess.SubprocessError) as error:
        print(str(error), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
