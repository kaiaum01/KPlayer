"""Network jobs for the native player. The UI runs each job in a child process."""

import argparse
import hashlib
import json
from http.client import HTTPException
import os
from pathlib import Path
import re
import signal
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
        "User-Agent": "KPlayer/3.0.3 (kaiaum01/KPlayer)",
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


def search(term):
    query = urlencode({"term": term, "media": "podcast", "entity": "podcast", "limit": 30})
    data, _ = read_http("https://itunes.apple.com/search?" + query)
    rows = [(item.get("collectionName"), item["feedUrl"], feed_key(item["feedUrl"])) for item in json.loads(data)["results"]
            if is_safe_http_url(item.get("feedUrl", ""))]
    write_rows(DATA / "search.tsv", rows)


def discover():
    catalog = json.loads(Path(__file__).with_name("podcast_catalog.json").read_text(encoding="utf-8"))
    results = {}
    try:
        query = urlencode({"id": ",".join(show["id"] for show in catalog), "country": "BR"})
        data, _ = read_http("https://itunes.apple.com/lookup?" + query)
        results = {str(row.get("collectionId")): row for row in json.loads(data).get("results", [])}
    except (OSError, ValueError, HTTPException) as error:
        print(f"Aviso iTunes lookup: {error}", file=sys.stderr)
    rows = []
    for show in catalog:
        row = results.get(show["id"], {})
        feed = row.get("feedUrl") or show.get("feedUrl", "")
        if not is_safe_http_url(feed):
            continue
        key = feed_key(feed)
        rows.append((show["title"], feed, key, show["description"]))
        art = row.get("artworkUrl100", "")
        target = DATA / ("art-" + key)
        if is_safe_http_url(art) and not target.exists():
            try:
                image, _ = read_http(art, limit=512 * 1024)
                if detect_image_ext(image) in (".jpg", ".png"):
                    atomic_write(target, image)
            except (OSError, ValueError, HTTPException):
                pass
    if not rows:
        raise ValueError("Catálogo de podcasts indisponível")
    write_rows(DATA / "discover.tsv", rows)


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
    target = audio_save(url, DATA / "episodes", feed_key(url))
    listing = DATA / "downloads.tsv"
    old = listing.read_text(encoding="utf-8").splitlines() if listing.exists() else []
    rows = [tuple(row.split("\t")) for row in old if row.split("\t")[1:2] != [str(target)]]
    write_rows(listing, [(title, target, feed_key(url)), *rows][:120])


def lyrics(track, title, artist, album, duration):
    path = Path(track)
    if path.suffix.lower() not in {".mp3", ".flac"}:
        raise ValueError("Use uma faixa MP3 ou FLAC")
    dest = path.with_suffix(".lrc")
    if dest.exists() or path.with_suffix(".LRC").exists():
        return
    if not title or not artist or int(duration) <= 0:
        raise ValueError("A faixa precisa de título, artista e duração")
    query = urlencode({"track_name": title, "artist_name": artist, "album_name": album,
                       "duration": duration})
    try:
        data, _ = read_http("https://lrclib.net/api/get?" + query)
    except HTTPError as error:
        if error.code == 404:
            raise ValueError("Letra sincronizada não encontrada") from error
        raise
    synced = json.loads(data).get("syncedLyrics")
    if not isinstance(synced, str) or not re.search(r"(?m)^\[\d+:\d+", synced):
        raise ValueError("Letra sincronizada não encontrada")
    if not dest.exists() and not path.with_suffix(".LRC").exists():
        atomic_write(dest, (synced.rstrip() + "\n").encode("utf-8"))


def stop_recording(_sig, _frame):
    global stopping
    stopping = True


def cover_art(track, artist, album):
    path = Path(track)
    candidates = [path.with_suffix(".jpg"), path.with_suffix(".png")]
    candidates.extend(path.parent / name for name in
                      ("cover.jpg", "cover.png", "folder.jpg", "folder.png", "front.jpg", "front.png"))
    if any(candidate.exists() for candidate in candidates):
        return
    if not artist or not album:
        raise ValueError("A faixa precisa de artista e álbum para buscar a capa")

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
            return
    raise ValueError("Capa do álbum não encontrada")


def music_metadata(track, title, artist, album, duration, need_lyrics, need_cover):
    completed = False
    for needed, fetch, args in (
        (need_lyrics, lyrics, (track, title, artist, album, duration)),
        (need_cover, cover_art, (track, artist, album)),
    ):
        if needed != "1":
            continue
        try:
            fetch(*args)
            completed = True
        except (OSError, HTTPException, ValueError) as error:
            print(str(error), file=sys.stderr)
    return 0 if completed else 1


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
        elif command.action == "lyrics":
            lyrics(*args)
        elif command.action == "metadata":
            return music_metadata(*args)
        elif command.action == "record":
            signal.signal(signal.SIGTERM, stop_recording)
            stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
            station = re.sub(r"[^\w-]+", "-", args[2]).strip("-")[:56]
            audio_save(args[0], Path(args[1]), f"{stamp}-{os.getpid()}-{station}", recording=True)
        else:
            parser.error("ação desconhecida")
    except (OSError, HTTPException, ValueError, ElementTree.ParseError) as error:
        print(str(error), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
