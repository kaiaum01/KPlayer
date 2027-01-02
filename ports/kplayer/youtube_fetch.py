#!/usr/bin/env python3
"""R36S YouTube client with optional K Player Web account pairing."""
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import hashlib
import http.client
import json
from queue import Empty, Queue
import secrets
import ssl
import stat
import tempfile
import threading
import time
import urllib.parse
import argparse
import os
import re
import shutil
import subprocess
import sys
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET

_SELF_DIR = str(Path(__file__).resolve().parent)
if _SELF_DIR not in sys.path:
    sys.path.insert(0, _SELF_DIR)
import yt_extras  # noqa: E402
import yt_account  # noqa: E402

USER_AGENT = "KPlayer/3.6.2 (+https://github.com/kaiaum01/KPlayer)"
TIMEOUT_SEC = None
VIDEO_ID_RE = re.compile(r"^[A-Za-z0-9_-]{11}$")

# Verified public official YouTube RSS feeds (HTTP 200, live entries)
MUSIC_FEEDS = [
    ("Lofi Girl", "UCSJ4gkVC6NrvII8umztf0Ow"),
    ("Chillhop Music", "UCOxqgCwgOqC2lMqC5PYz_Dg"),
    ("NPR Music", "UC4eYXhJI4-7wSWc8UNRwD4A"),
    ("KondZilla", "UCffDXn7ycAzwL2LDlbyWOTw"),
    ("GR6 Explode", "UCNUQK9mQoqi4yNXw2_Rj6SA"),
    ("COLORS", "UC2Qw1dzXDBAZPwS7zm37g8g"),
]

VIDEO_FEEDS = [
    ("IGN", "UCKy1dAqELo0zrOtPkf0eTMw"),
    ("Flow Games", "UCUTMBmYeeK1S-wZ6Jo9WbWg"),
    ("Nerdologia", "UClu474HMt895mVxZdlIHXEA"),
    ("BBC News Brasil", "UCthbIFAxbXTTQEC7EcQvP1Q"),
]

ATOM_NS = {
    "atom": "http://www.w3.org/2005/Atom",
    "yt": "http://www.youtube.com/xml/schemas/2015",
    "media": "http://search.yahoo.com/mrss/",
}


def clean_tsv(value: str, limit: int) -> str:
    text = re.sub(r"[\r\n\t]+", " ", value or "").strip()
    return text[:limit]


def fetch_channel_rss(channel_name: str, channel_id: str, max_items: int = 8):
    url = f"https://www.youtube.com/feeds/videos.xml?channel_id={channel_id}"
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    items = []
    try:
        with urllib.request.urlopen(req, timeout=TIMEOUT_SEC) as resp:
            raw = resp.read(512 * 1024)
    except (urllib.error.URLError, TimeoutError, OSError):
        return items

    try:
        root = ET.fromstring(raw)
    except ET.ParseError:
        return items

    for entry in root.findall("atom:entry", ATOM_NS):
        vid_el = entry.find("yt:videoId", ATOM_NS)
        title_el = entry.find("atom:title", ATOM_NS)
        author_el = entry.find("atom:author/atom:name", ATOM_NS)
        link_el = entry.find("atom:link", ATOM_NS)
        vid = (vid_el.text or "").strip() if vid_el is not None else ""
        if not VIDEO_ID_RE.match(vid):
            continue
        href = link_el.attrib.get("href", "") if link_el is not None else ""
        if "/shorts/" in href:
            continue
        title = clean_tsv(title_el.text if title_el is not None else "", 220)
        author = clean_tsv(
            author_el.text if author_el is not None and author_el.text else channel_name,
            96,
        )
        thumb = f"https://i.ytimg.com/vi/{vid}/hqdefault.jpg"
        items.append((vid, title or vid, author or channel_name, thumb))
        if len(items) >= max_items:
            break
    return items


def write_atomic(path: str, content: str, mode=None) -> None:
    tmp = f"{path}.tmp"
    with open(tmp, "w", encoding="utf-8") as fh:
        fh.write(content)
        fh.flush()
        try:
            os.fsync(fh.fileno())
        except OSError:
            pass
    if mode is not None:
        try:
            os.chmod(tmp, mode)
        except OSError:
            pass
    os.replace(tmp, path)


def _first_catalog(path, fallback, *, grace=0.8, **params):
    """Race only read-only metadata. Only the caller publishes results to SDL."""
    if not public_server_available():
        return fallback()
    done = Queue()

    def run(fn):
        try:
            rows = fn()
            if not isinstance(rows, list):
                rows = []
            rows = [r for r in rows if isinstance(r, dict) and
                    VIDEO_ID_RE.fullmatch(str(r.get("id") or ""))]
        except (OSError, ValueError, KeyError, TypeError, http.client.HTTPException):
            rows = []
        done.put(rows)

    # This helper runs in a short-lived CLI. Do not join a stalled HTTP request on exit.
    threading.Thread(target=run, args=(lambda: api(path, **params)["tracks"],), daemon=True).start()
    waiting = 2
    try:
        rows = done.get(timeout=grace)
        if rows:
            return rows
        waiting -= 1
    except Empty:
        pass
    threading.Thread(target=run, args=(fallback,), daemon=True).start()
    for _ in range(waiting):
        rows = done.get()
        if rows:
            return rows
    return []


def _rss_catalog(mode):
    feeds = MUSIC_FEEDS if mode == "music" else VIDEO_FEEDS
    per_channel = 8 if mode == "music" else 10
    seen = set()
    rows = []
    # Interleave across channels so the first page feels varied
    done = Queue()
    def request(index, feed):
        try:
            bucket = fetch_channel_rss(*feed, per_channel)
        except (OSError, ValueError, http.client.HTTPException):
            bucket = []
        done.put((index, bucket))

    buckets = [[] for _ in feeds]
    for i, feed in enumerate(feeds):
        threading.Thread(target=request, args=(i, feed), daemon=True).start()
    for _ in feeds:
        index, bucket = done.get()
        buckets[index] = bucket
    max_len = max((len(b) for b in buckets), default=0)
    for idx in range(max_len):
        for channel_index, bucket in enumerate(buckets):
            if idx < len(bucket):
                vid, title, author, thumb = bucket[idx]
                if vid not in seen:
                    seen.add(vid)
                    rows.append(dict(id=vid, title=title, artist=author, channel_id=feeds[channel_index][1]))
                if len(rows) >= 48:
                    break
        if len(rows) >= 48:
            break

    return rows


def fetch_feed(mode: str, out_path: str) -> int:
    start = time.monotonic()
    rows = _first_catalog("home", lambda: _rss_catalog(mode), mode=mode)
    diagnostic("FEED_MS", int((time.monotonic() - start) * 1000))
    if not rows:
        return search("Brasil em alta", mode, out_path)
    return save_tracks(rows, out_path)


def diagnostic(event, number=0):
    # Only fixed event names and integer counts. Do not persist titles, IDs, URLs or stderr.
    try:
        with open(".youtube-diagnostic", "a", encoding="ascii") as log:
            if log.tell() < 16384:
                log.write("YT %s %d\n" % (event, number))
    except OSError:
        pass


def ytdlp(*options):
    root = Path(__file__).resolve().parent
    compact = root / "yt-core.pyz"
    exe = root / "yt-dlp"
    js = root / ("qjs.exe" if os.name == "nt" else "qjs")
    launchers = []
    if exe.is_file() and os.access(exe, os.X_OK):
        launchers.append(("ARM", [str(exe)]))
    if sys.version_info >= (3, 11) and compact.is_file():
        launchers.append(("PYZ", [sys.executable, "-I", "-X", "utf8", str(compact)]))
    if not launchers:
        diagnostic("MISSING")
        raise FileNotFoundError("YouTube runtime")
    env = os.environ.copy()
    for key in ("LD_PRELOAD", "LD_LIBRARY_PATH", "PYTHONHOME", "PYTHONPATH"):
        env.pop(key, None)
    is_stream_probe = ("--dump-single-json" in options or "-j" in options) and "--extractor-args" not in options
    for index, (name, launcher) in enumerate(launchers):
        diagnostic(name)
        js_args = ["--js-runtimes", "quickjs:" + str(js)] if os.access(js, os.X_OK) else []
        attempts = [((), True)]
        if is_stream_probe:
            # Try lightweight mobile/TV clients first without QuickJS startup overhead.
            attempts = [
                (("--extractor-args", "youtube:player_client=android,tv"), False),
                ((), True),
            ]
        for attempt_idx, (extra_args, use_js) in enumerate(attempts):
            command = launcher + ["--ignore-config", "--no-plugin-dirs", "--no-warnings",
                                   "--no-progress", "--no-check-formats", "--no-call-home",
                                   *(js_args if use_js else ()),
                                   "--socket-timeout", "10", "--retries", "1", *extra_args, *options]
            try:
                proc = subprocess.run(command, capture_output=True, text=True, encoding="utf-8",
                                      errors="replace", timeout=None, check=True, env=env)
                rows = [json.loads(line) for line in proc.stdout.splitlines() if line.strip()]
                if "--dump-single-json" in options and not rows:
                    diagnostic("EMPTY")
                    if attempt_idx + 1 < len(attempts):
                        diagnostic("CLIENT_FALLBACK")
                        continue
                    if index + 1 < len(launchers):
                        break
                return rows
            except subprocess.CalledProcessError as exc:
                message = (exc.stderr or "").lower()
                reasons = (("requested format", "FORMAT"), ("sign in", "LOGIN"), ("certificate", "TLS"),
                           ("permission denied", "PERMISSION"), ("no space", "SPACE"),
                           ("javascript", "JS"), ("http error", "HTTP"), ("timed out", "TIMEOUT"),
                           ("unavailable", "UNAVAILABLE"))
                category = next((event for key, event in reasons if key in message), "RESOLVER")
                diagnostic(category, exc.returncode)
                if attempt_idx + 1 < len(attempts) and category in ("FORMAT", "JS", "HTTP", "LOGIN", "TIMEOUT", "RESOLVER"):
                    diagnostic("CLIENT_FALLBACK")
                    continue
                if index + 1 == len(launchers) or category not in ("RESOLVER", "JS", "TLS", "PERMISSION", "FORMAT", "TIMEOUT", "HTTP", "LOGIN"):
                    raise
                break
            except subprocess.TimeoutExpired:
                diagnostic("TIMEOUT", 0)
                if index + 1 == len(launchers):
                    raise
                break
            except (OSError, ValueError):
                diagnostic("RUNTIME")
                if index + 1 == len(launchers):
                    raise
                break
    return []



def web_origin():
    cfg = Path("youtube-server.txt")
    if not cfg.is_file():
        return ""
    url = cfg.read_text(encoding="utf-8").strip().rstrip("/")
    if not re.fullmatch(r"https://[a-zA-Z0-9.-]+(?::[0-9]{1,5})?", url):
        raise ValueError("HTTPS server required")
    return url


def public_server_available():
    try:
        return bool(web_origin())
    except (OSError, ValueError):
        return False


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def session_file():
    # Keep only the opaque K Player Web session, outside all shared volumes.
    # A private home supports restart. Read-only systems fall back to /tmp.
    try:
        import pwd
        home = Path(pwd.getpwuid(os.getuid()).pw_dir).resolve()
        roots = (Path.cwd().resolve(), Path("/roms"), Path("/roms2"), Path("/storage/roms"))
        if home != Path("/") and all(root != home and root not in home.parents for root in roots):
            private = home / ".kplayer-youtube"
            private.mkdir(mode=0o700, exist_ok=True)
            info = private.lstat()
            if (stat.S_ISDIR(info.st_mode) and info.st_uid == os.getuid()
                    and not info.st_mode & 0o077 and os.access(private, os.W_OK)):
                return private / hashlib.sha256(web_origin().encode()).hexdigest()
    except (ImportError, KeyError, OSError):
        pass
    folder = Path("/tmp") / ("kplayer-youtube-%d" % os.getuid())
    folder.mkdir(mode=0o700, exist_ok=True)
    info = folder.lstat()
    if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or info.st_mode & 0o077:
        raise ValueError("Unsafe session directory")
    return folder / hashlib.sha256(web_origin().encode()).hexdigest()


def api(path, post=False, **params):
    origin = web_origin()
    if not origin:
        raise ValueError("Missing server")
    url = origin + "/api/youtube/" + path
    if params:
        url += "?" + urllib.parse.urlencode(params)
    req = urllib.request.Request(url, data=b"" if post else None)
    token = session_file()
    if token.is_file() and not path.startswith("auth/device"):
        req.add_unredirected_header("Authorization", "Bearer " + token.read_text().strip())
    with urllib.request.build_opener(NoRedirect).open(req, timeout=None) as resp:
        return json.loads(resp.read(2 * 1024 * 1024))


def login():
    flow = api("auth/device/start", post=True)
    yt_account.activation(flow["verificationUrl"], flow["userCode"], int(flow["expiresIn"]))
    interval = max(5, int(flow["interval"]))
    deadline = time.monotonic() + min(1800, int(flow["expiresIn"]))
    while time.monotonic() < deadline:
        time.sleep(interval)
        reply = api("auth/device/poll", flowId=flow["flowId"])
        if reply["status"] == "pending":
            interval = max(interval, int(reply.get("interval", interval)))
        elif reply["status"] == "authorized" and re.fullmatch("[0-9a-f]{64}", reply["sessionToken"]):
            write_atomic(str(session_file()), reply["sessionToken"], mode=0o600)
            return 0
        else:
            return 6 if reply["status"] == "denied" else 5
    return 5


def save_tracks(items, out_path, apply_filters=True):
    prefs = yt_extras.load_prefs()
    if not apply_filters:
        prefs["hide_seen"] = "false"
    items = yt_extras.filter_and_annotate(items, prefs=prefs, blocked=None if apply_filters else [])
    rows = {}
    for item in items:
        if not isinstance(item, dict):
            continue
        vid = (item.get("id") or "").strip()
        if not VIDEO_ID_RE.fullmatch(vid) or vid in rows:
            continue
        title = clean_tsv(item.get("title") or vid, 180)
        artist = clean_tsv(item.get("artist") or item.get("channel") or item.get("uploader") or "YouTube", 80) or "YouTube"
        dur_raw = item.get("duration") or ""
        if isinstance(dur_raw, (int, float)) and dur_raw > 0:
            total = int(dur_raw)
            h, rem = divmod(total, 3600)
            m, s = divmod(rem, 60)
            duration = f"{h}:{m:02d}:{s:02d}" if h else f"{m}:{s:02d}"
        else:
            duration = clean_tsv(str(dur_raw), 16)
            if duration.startswith("http"):
                duration = ""
        flags = re.sub(r"[^FVS]", "", str(item.get("flags") or ""))
        try:
            resume_ms = max(0, int(item.get("resume_ms") or 0))
        except (ValueError, TypeError):
            resume_ms = 0
        cid = clean_tsv(item.get("channel_id") or "", 32)
        rows[vid] = f"{vid}\t{title}\t{artist}\t{duration}\thttps://i.ytimg.com/vi/{vid}/hqdefault.jpg\t{flags}\t{resume_ms}\t{cid}\n"
        if len(rows) >= 96:
            break
    write_atomic(out_path, "".join(rows.values()))
    return 0


def read_runs_text(node):
    if not isinstance(node, dict):
        return ""
    simple = node.get("simpleText")
    if isinstance(simple, str):
        return simple.strip()
    runs = node.get("runs")
    if isinstance(runs, list):
        return "".join(r.get("text", "") for r in runs if isinstance(r, dict) and isinstance(r.get("text"), str)).strip()
    return ""


def fetch_public_youtube_search(query: str, mode: str, max_items: int = 24):
    """Fast zero-login YouTube search via ytInitialData (matches Web player, no yt-dlp/qjs needed)."""
    q = (query or "").strip()
    if not q:
        return []
    url = "https://www.youtube.com/results?search_query=" + urllib.parse.quote(q)
    req = urllib.request.Request(
        url,
        headers={
            "User-Agent": (
                "Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
                "AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36"
            ),
            "Accept-Language": "pt-BR,pt;q=0.9,en;q=0.8",
        },
    )
    try:
        with urllib.request.urlopen(req, timeout=TIMEOUT_SEC) as resp:
            raw = resp.read(5 * 1024 * 1024)
    except (urllib.error.URLError, TimeoutError, OSError):
        return []

    html = raw.decode("utf-8", errors="replace")
    marker = "var ytInitialData = "
    start_idx = html.find(marker)
    if start_idx == -1:
        return []
    json_start = start_idx + len(marker)
    end_idx = html.find(";</script>", json_start)
    if end_idx == -1:
        return []
    blob = html[json_start:end_idx].strip()
    if not blob.startswith("{") or len(blob) > 4_000_000:
        return []
    try:
        data = json.loads(blob)
    except (ValueError, TypeError):
        return []

    sections = (
        data.get("contents", {})
        .get("twoColumnSearchResultsRenderer", {})
        .get("primaryContents", {})
        .get("sectionListRenderer", {})
        .get("contents", [])
    )
    if not isinstance(sections, list):
        return []

    seen = set()
    tracks = []
    hide_shorts = yt_extras._as_bool(yt_extras.load_prefs()["hide_shorts"])
    for section in sections:
        items = section.get("itemSectionRenderer", {}).get("contents", []) if isinstance(section, dict) else []
        if not isinstance(items, list):
            continue
        for item in items:
            if not isinstance(item, dict):
                continue
            v = item.get("videoRenderer")
            if not isinstance(v, dict):
                continue
            vid = (v.get("videoId") or "").strip() if isinstance(v.get("videoId"), str) else ""
            if not VIDEO_ID_RE.fullmatch(vid) or vid in seen:
                continue
            nav_url = (
                v.get("navigationEndpoint", {})
                .get("commandMetadata", {})
                .get("webCommandMetadata", {})
                .get("url", "")
            )
            if hide_shorts and isinstance(nav_url, str) and "/shorts/" in nav_url:
                continue
            title = read_runs_text(v.get("title"))
            if not title:
                continue
            artist = (
                read_runs_text(v.get("ownerText"))
                or read_runs_text(v.get("longBylineText"))
                or read_runs_text(v.get("shortBylineText"))
                or "YouTube"
            )
            duration = read_runs_text(v.get("lengthText"))
            seen.add(vid)
            tracks.append({
                "id": vid,
                "title": title,
                "artist": artist,
                "channel_id": next((r.get("navigationEndpoint", {}).get("browseEndpoint", {}).get("browseId", "")
                                    for r in v.get("ownerText", {}).get("runs", []) if isinstance(r, dict)), ""),
                "duration": duration,
            })
            if len(tracks) >= max_items:
                return tracks
    return tracks


def ai_search(query, mode, out_path):
    original = query.strip()[:256]
    if not original or original.lower().startswith(("http:", "https:")):
        return search(original, mode, out_path)
    try:
        body = urllib.parse.urlencode({"q": original, "kind": mode}).encode("ascii")
        import ai_chat
        terms = ai_chat.request("search", body, ai_chat.load_code(), "application/x-www-form-urlencoded")["query"]
        if (not isinstance(terms, str) or not terms.strip() or len(terms) > 140
                or re.search(r"https?:|[\r\n<>]", terms, re.I)):
            raise ValueError("Invalid search terms")
    except (OSError, ValueError, TypeError, KeyError):
        # Exit 9 tells the UI that the original search succeeded without AI.
        return search(original, mode, out_path) or 9
    return search(terms.strip(), mode, out_path)


def search(query, mode, out_path):
    query = query.strip()[:256]
    if not query:
        return 1
    parsed = urllib.parse.urlparse(query)
    if parsed.scheme in ("https", "http"):
        host = (parsed.hostname or "").lower()
        if host not in ("youtu.be", "www.youtube.com", "youtube.com", "music.youtube.com", "m.youtube.com"):
            return 1
        args = urllib.parse.parse_qs(parsed.query)
        playlist = args.get("list", [""])[0]
        vid = args.get("v", [""])[0] or parsed.path.rsplit("/", 1)[-1]
        if VIDEO_ID_RE.fullmatch(vid):
            target = "https://www.youtube.com/watch?v=" + vid
        elif re.fullmatch("[A-Za-z0-9_-]{2,128}", playlist):
            target = "https://www.youtube.com/playlist?list=" + playlist
        else:
            return 1
        return save_tracks(ytdlp("--flat-playlist", "--playlist-end", "48", "-j", "--", target), out_path)

    yt_extras.record_search(query)
    start = time.monotonic()
    public_tracks = _first_catalog("search", lambda: fetch_public_youtube_search(query, mode, max_items=32),
                                   q=query, mode=mode)
    diagnostic("SEARCH_MS", int((time.monotonic() - start) * 1000))
    if public_tracks:
        return save_tracks(public_tracks, out_path)

    # Fallback to yt-dlp only if public HTML search yielded nothing
    target = "ytsearch24:" + query + (" music" if mode == "music" else "")
    return save_tracks(ytdlp("--flat-playlist", "--playlist-end", "48", "-j", "--", target), out_path)


def fetch_subs_feed(out_path: str) -> int:
    subs = yt_extras.load_subs()
    channel_subs = [(s.get("name", "Canal"), s.get("id", "")) for s in subs if yt_extras.CHANNEL_ID_RE.match(str(s.get("id", "")))]
    if not channel_subs:
        # If user subscribed by name only, fall back to Music/Video feeds filtered by name or empty
        write_atomic(out_path, "")
        return 0
    seen = set()
    items = []
    with ThreadPoolExecutor(max_workers=6) as pool:
        buckets = list(pool.map(lambda item: fetch_channel_rss(*item, 6), channel_subs[:20]))
    max_len = max((len(b) for b in buckets), default=0)
    for idx in range(max_len):
        for channel_index, bucket in enumerate(buckets):
            if idx < len(bucket):
                vid, title, author, _thumb = bucket[idx]
                if vid not in seen:
                    seen.add(vid)
                    items.append({"id": vid, "title": title, "artist": author, "channel_id": channel_subs[channel_index][1]})
                if len(items) >= 48:
                    break
        if len(items) >= 48:
            break
    return save_tracks(items, out_path)


def library(out_path, data=None):
    if data is None:
        data = api("library")
    groups = []
    playlists = data.get("playlists", [])[:96]
    liked = data.get("likedTracks", [])[:96]
    subs = data.get("subscriptions", [])[:96]
    for key, prefix, label in (("playlists", "P", "Playlist"), ("subscriptions", "C", "Canal")):
        for item in data.get(key, [])[:96]:
            ident = item.get("id", "")
            if not re.fullmatch("[a-zA-Z0-9_-]{2,128}", ident):
                continue
            title = clean_tsv(item["title"], 120)
            owner = clean_tsv(item.get("owner") or label, 80)
            count = item.get("itemCount")
            size = str(count) if isinstance(count, int) and count >= 0 else ""
            url = clean_tsv(item.get("thumbnail") or "", 1024)
            cover = hashlib.sha256(url.encode()).hexdigest()[:11] if url else "-"
            groups.append(f"{prefix}:{ident}\t{title}\t{owner}\t{size}\t{cover}\t{url}\n")
    write_atomic(".youtube-groups.tsv", "".join(groups))
    res = save_tracks(liked, out_path, apply_filters=False)
    user = data.get("user") if isinstance(data.get("user"), dict) else {}
    if not user and web_origin():
        try:
            st = api("auth/status")
            if isinstance(st.get("user"), dict):
                user = st["user"]
        except (OSError, ValueError, KeyError):
            pass
    name = clean_tsv(str(user.get("channelTitle") or user.get("name") or "Minha conta"), 80)
    avatar = clean_tsv(str(user.get("avatarUrl") or ""), 1024)
    allowed_img = {"i.ytimg.com", "i1.ytimg.com", "yt3.ggpht.com", "yt3.googleusercontent.com",
                   "lh3.googleusercontent.com", "yt3.google.com"}
    parsed_av = urllib.parse.urlsplit(avatar)
    if avatar and parsed_av.scheme == "https" and parsed_av.netloc in allowed_img:
        fetch_image(avatar, ".youtube-avatar.jpg")
    else:
        avatar = ""
    write_atomic(
        ".youtube-profile.tsv",
        f"{name}\t{len(playlists)}\t{len(liked)}\t{len(subs)}\t{avatar}\n",
    )
    return res


def fetch_covers(keys):
    """Only retrieve thumbnails from the current library on YouTube's image hosts."""
    allowed = {"i.ytimg.com", "i1.ytimg.com", "yt3.ggpht.com", "yt3.googleusercontent.com",
               "lh3.googleusercontent.com", "yt3.google.com"}
    covers = {}
    for row in Path(".youtube-groups.tsv").read_text(encoding="utf-8").splitlines():
        fields = row.split("\t")
        if len(fields) != 6:
            continue
        key, url = fields[4:]
        if key not in keys or hashlib.sha256(url.encode()).hexdigest()[:11] != key:
            continue
        parsed = urllib.parse.urlsplit(url)
        if parsed.scheme == "https" and parsed.netloc in allowed:
            covers[key] = url
    with ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(lambda k: fetch_image(covers[k], ".youtube-card-" + k + ".jpg"), covers))
    return 0


def _safe_send_error(handler, code):
    try:
        handler.send_error(code)
    except OSError:
        handler.close_connection = True


_STREAM_CACHE_TTL = 900
_STREAM_CACHE_MAX = 24
_RELAY_FIRST_CHUNK = 16384
_RELAY_CHUNK = 65536
_RELAY_HEADER_ALLOW = ("user-agent", "referer", "origin", "accept")
_RELAY_RESP_HEADERS = ("Content-Length", "Content-Type", "Content-Range", "Accept-Ranges")


def _stream_cache_path():
    # Keep resolved signed stream URLs out of the shared ROM card in a user-private cache.
    base = Path.home() / ".cache" / "kplayer"
    try:
        base.mkdir(parents=True, exist_ok=True)
        if os.name != "nt":
            os.chmod(base, 0o700)
        return base / "yt-stream-cache.json"
    except OSError:
        return Path(tempfile.gettempdir()) / f"kplayer-yt-cache-{os.getuid() if hasattr(os, 'getuid') else 0}.json"


def _is_cacheable_stream_url(url):
    try:
        parsed = urllib.parse.urlsplit(str(url or ""))
    except ValueError:
        return False
    host = (parsed.hostname or "").lower()
    return parsed.scheme == "https" and (
        host.endswith(".googlevideo.com") or host == "googlevideo.com" or
        host.endswith(".youtube.com") or host == "youtube.com"
    )


def _stream_url_expiry(url, now):
    default_exp = now + _STREAM_CACHE_TTL
    try:
        qs = urllib.parse.parse_qs(urllib.parse.urlsplit(url).query)
        raw = qs.get("expire", [""])[0]
        if raw.isdigit():
            return min(default_exp, int(raw) - 120)
    except (ValueError, TypeError):
        pass
    return default_exp


def _load_stream_cache(video_id, kind, quality):
    if os.environ.get("KPLAYER_YT_CACHE", "1") == "0":
        return None
    path = _stream_cache_path()
    try:
        if not path.is_file() or path.stat().st_size > 256 * 1024:
            return None
        data = json.loads(path.read_text(encoding="utf-8"))
        if not isinstance(data, dict):
            return None
        key = f"{video_id}:{kind}:{quality}"
        entry = data.get(key)
        if not isinstance(entry, dict):
            return None
        now = time.time()
        if float(entry.get("exp") or 0) <= now:
            return None
        parts = entry.get("parts")
        if not isinstance(parts, list) or len(parts) not in (1, 2):
            return None
        if any(not isinstance(p, dict) or not _is_cacheable_stream_url(p.get("url")) for p in parts):
            return None
        return parts, float(entry.get("duration") or 0)
    except (OSError, ValueError, TypeError):
        return None


def _save_stream_cache(video_id, kind, quality, parts, duration):
    if os.environ.get("KPLAYER_YT_CACHE", "1") == "0":
        return
    if not parts or any(not _is_cacheable_stream_url(p.get("url")) for p in parts):
        return
    now = time.time()
    exp = min(_stream_url_expiry(p["url"], now) for p in parts)
    if exp <= now + 30:
        return
    path = _stream_cache_path()
    try:
        data = {}
        if path.is_file() and path.stat().st_size <= 256 * 1024:
            loaded = json.loads(path.read_text(encoding="utf-8"))
            if isinstance(loaded, dict):
                data = {k: v for k, v in loaded.items() if isinstance(v, dict) and float(v.get("exp") or 0) > now}
        slim_parts = []
        for p in parts:
            hdrs = {k: v for k, v in (p.get("http_headers") or {}).items()
                    if isinstance(k, str) and isinstance(v, str) and k.lower() in _RELAY_HEADER_ALLOW}
            slim_parts.append({
                "url": p["url"],
                "http_headers": hdrs,
                "acodec": p.get("acodec") or "",
                "vcodec": p.get("vcodec") or "",
            })
        key = f"{video_id}:{kind}:{quality}"
        data[key] = {"exp": exp, "duration": float(duration or 0), "parts": slim_parts}
        if len(data) > _STREAM_CACHE_MAX:
            newest = sorted(data.items(), key=lambda kv: float(kv[1].get("exp") or 0))[-_STREAM_CACHE_MAX:]
            data = dict(newest)
        tmp = path.with_name(f"{path.name}.{os.getpid()}.tmp")
        fd = os.open(str(tmp), os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
        with os.fdopen(fd, "w", encoding="utf-8") as fh:
            json.dump(data, fh, separators=(",", ":"))
        os.replace(tmp, path)
    except (OSError, ValueError, TypeError):
        pass


def serve_media(url, headers, out_path, duration=0, audio=None, resume=0, autoplay=1, sponsorblock=False):
    # Only preselected HTTPS tracks can be read through the loopback relay.
    sources = {}
    parts = [{"url": url, "http_headers": headers}]
    if audio:
        parts.append(audio)
    for part in parts:
        address = part.get("url") or ""
        parsed = urllib.parse.urlparse(address)
        if parsed.scheme != "https" or not parsed.netloc:
            return 1
        upstream = {k: v for k, v in (part.get("http_headers") or {}).items()
                    if isinstance(k, str) and isinstance(v, str)
                    and k.lower() in _RELAY_HEADER_ALLOW}
        sources["/" + secrets.token_hex(20)] = (address, upstream)

    ssl_ctx = ssl.create_default_context()
    tls = threading.local()
    pool_lock = threading.Lock()
    all_conns = []

    def _drop_conn(conn, host_key=None):
        if conn is not None:
            try:
                conn.close()
            except OSError:
                pass
            with pool_lock:
                try:
                    all_conns.remove(conn)
                except ValueError:
                    pass
        if host_key is not None:
            conns = getattr(tls, "conns", None)
            if conns and conns.get(host_key) is conn:
                conns.pop(host_key, None)

    def _get_conn(host, port):
        conns = getattr(tls, "conns", None)
        if conns is None:
            conns = {}
            tls.conns = conns
        key = (host.lower(), port)
        existing = conns.get(key)
        if existing is not None:
            return existing, key, True
        conn = http.client.HTTPSConnection(host, port, timeout=None, context=ssl_ctx)
        conns[key] = conn
        with pool_lock:
            all_conns.append(conn)
        return conn, key, False

    def _open_upstream(start_url, base_headers, method, range_hdr):
        current = start_url
        for _ in range(5):
            parsed = urllib.parse.urlsplit(current)
            if parsed.scheme != "https" or not parsed.hostname:
                raise OSError("Non-HTTPS upstream rejected")
            port = parsed.port or 443
            target = (parsed.path or "/") + (f"?{parsed.query}" if parsed.query else "")
            req_headers = dict(base_headers)
            req_headers["Connection"] = "keep-alive"
            req_headers["Accept-Encoding"] = "identity"
            if range_hdr:
                req_headers["Range"] = range_hdr

            for attempt in range(2):
                conn, host_key, reused = _get_conn(parsed.hostname, port)
                try:
                    conn.request(method, target, headers=req_headers)
                    resp = conn.getresponse()
                except (http.client.RemoteDisconnected, http.client.CannotSendRequest,
                        http.client.ResponseNotReady, ConnectionResetError, BrokenPipeError):
                    _drop_conn(conn, host_key)
                    if reused and attempt == 0:
                        continue
                    raise
                except Exception:
                    _drop_conn(conn, host_key)
                    raise
                if resp.status in (301, 302, 303, 307, 308):
                    loc = resp.getheader("Location")
                    if not loc:
                        return conn, host_key, resp
                    try:
                        if resp.length is None or resp.length <= 65536:
                            resp.read()
                        else:
                            _drop_conn(conn, host_key)
                    except OSError:
                        _drop_conn(conn, host_key)
                    current = urllib.parse.urljoin(current, loc)
                    break
                return conn, host_key, resp
        raise OSError("Too many redirects")

    class LocalRelayServer(ThreadingHTTPServer):
        daemon_threads = True
        allow_reuse_address = True

    class Stream(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"
        disable_nagle_algorithm = True

        def log_message(self, *args):
            pass

        def do_HEAD(self):
            self.do_GET()

        def do_GET(self):
            if self.path not in sources:
                _safe_send_error(self, 404)
                return
            address, request_headers = sources[self.path]
            range_hdr = self.headers.get("Range")
            conn = host_key = resp = None
            keep_upstream = False
            try:
                conn, host_key, resp = _open_upstream(address, request_headers, self.command, range_hdr)
                if resp.status >= 400:
                    diagnostic("HTTP", resp.status)
                    try:
                        if self.command == "HEAD" or (resp.length is not None and resp.length <= 65536):
                            resp.read()
                    except OSError:
                        _drop_conn(conn, host_key)
                        conn = None
                    _safe_send_error(self, resp.status)
                    return

                diagnostic("STREAM", resp.status)
                self.send_response(resp.status)
                has_len = False
                for key in _RELAY_RESP_HEADERS:
                    val = resp.getheader(key)
                    if val is not None:
                        if key == "Content-Length":
                            has_len = True
                        self.send_header(key, val)
                if not has_len and self.command == "GET":
                    self.send_header("Connection", "close")
                    self.close_connection = True
                self.end_headers()

                if self.command == "HEAD":
                    resp.read()
                    keep_upstream = not resp.will_close
                    return

                first = resp.read1(_RELAY_FIRST_CHUNK)
                if first:
                    self.wfile.write(first)
                    self.wfile.flush()
                    while True:
                        chunk = resp.read1(_RELAY_CHUNK)
                        if not chunk:
                            break
                        self.wfile.write(chunk)
                keep_upstream = not resp.will_close
            except (BrokenPipeError, ConnectionResetError):
                self.close_connection = True
            except OSError:
                diagnostic("NETWORK")
                self.close_connection = True
            finally:
                if conn is not None and not keep_upstream:
                    _drop_conn(conn, host_key)

    stop_flag = False
    try:
        import signal

        def _on_term(_signum, _frame):
            nonlocal stop_flag
            stop_flag = True

        signal.signal(signal.SIGTERM, _on_term)
    except (ImportError, ValueError, OSError):
        pass

    parent = os.getppid()
    try:
        with LocalRelayServer(("127.0.0.1", 0), Stream) as server:
            server.timeout = 0.5
            urls = ["http://127.0.0.1:%d%s" % (server.server_port, key) for key in sources]
            write_atomic(out_path, "%s\n%d\n%s\n%d\n%d\n%d\n" % (
                urls[0], int(duration * 1000), urls[1] if audio else "", resume, autoplay, int(sponsorblock)))
            while not stop_flag and os.getppid() == parent and parent != 1:
                try:
                    server.handle_request()
                except OSError:
                    break
    finally:
        with pool_lock:
            stale = list(all_conns)
            all_conns.clear()
        for c in stale:
            try:
                c.close()
            except OSError:
                pass
    return 0


_INNERTUBE_CLIENTS = (
    (
        "com.google.android.youtube/20.10.38 (Linux; U; Android 11) gzip",
        {"clientName": "ANDROID", "clientVersion": "20.10.38", "androidSdkVersion": 30,
         "hl": "pt", "gl": "BR", "osName": "Android", "osVersion": "11"},
    ),
    (
        "com.google.ios.youtube/20.10.4 (iPhone16,2; U; CPU iOS 18_3_2 like Mac OS X;)",
        {"clientName": "IOS", "clientVersion": "20.10.4", "deviceMake": "Apple",
         "deviceModel": "iPhone16,2", "hl": "pt", "gl": "BR", "osName": "iPhone",
         "osVersion": "18.3.2.22D82"},
    ),
)


def _parse_innertube_formats(streaming_data, client_ua):
    raw_formats = list(streaming_data.get("formats") or []) + list(streaming_data.get("adaptiveFormats") or [])
    parsed = []
    for f in raw_formats:
        if not isinstance(f, dict):
            continue
        if f.get("drmFamilies") or f.get("signatureCipher") or f.get("cipher"):
            continue
        url = str(f.get("url") or "")
        if not _is_cacheable_stream_url(url):
            continue
        mime_full = str(f.get("mimeType") or "")
        mime_base = mime_full.split(";", 1)[0].strip().lower()
        codec_match = re.search(r'codecs="([^"]+)"', mime_full)
        codecs = [c.strip().lower() for c in codec_match.group(1).split(",")] if codec_match else []
        if mime_base.startswith("video/"):
            vcodec = codecs[0] if codecs else "none"
            acodec = codecs[1] if len(codecs) >= 2 else "none"
        elif mime_base.startswith("audio/"):
            vcodec = "none"
            acodec = codecs[0] if codecs else "none"
        else:
            continue
        bitrate = float(f.get("bitrate") or f.get("averageBitrate") or 0)
        audio_track = f.get("audioTrack") if isinstance(f.get("audioTrack"), dict) else {}
        parsed.append({
            "url": url,
            "protocol": "https",
            "vcodec": vcodec,
            "acodec": acodec,
            "height": int(f.get("height") or 0),
            "fps": int(f.get("fps") or 0),
            "tbr": bitrate / 1000.0 if bitrate > 0 else 0,
            "abr": bitrate / 1000.0 if (bitrate > 0 and vcodec == "none") else 0,
            "language_preference": 1 if audio_track.get("audioIsDefault") else 0,
            "http_headers": {"User-Agent": client_ua},
        })
    return parsed


def resolve_innertube_stream(video_id, kind, quality, timeout=5):
    """Fast direct InnerTube player lookup without spawning yt-dlp or QuickJS."""
    if os.environ.get("KPLAYER_YT_INNERTUBE", "1") == "0":
        return None
    if not VIDEO_ID_RE.fullmatch(video_id):
        return None
    endpoint = "https://www.youtube.com/youtubei/v1/player?prettyPrint=false"
    for client_ua, client_ctx in _INNERTUBE_CLIENTS:
        payload = json.dumps({
            "videoId": video_id,
            "context": {"client": client_ctx},
            "contentCheckOk": True,
            "racyCheckOk": True,
        }).encode("utf-8")
        req = urllib.request.Request(
            endpoint,
            data=payload,
            method="POST",
            headers={
                "Content-Type": "application/json",
                "User-Agent": client_ua,
                "Origin": "https://www.youtube.com",
            },
        )
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                data = json.loads(resp.read(2 * 1024 * 1024).decode("utf-8", errors="replace"))
        except (urllib.error.URLError, TimeoutError, OSError, ValueError):
            continue
        if not isinstance(data, dict):
            continue
        status = (data.get("playabilityStatus") or {}).get("status")
        if status != "OK":
            continue
        streaming = data.get("streamingData")
        if not isinstance(streaming, dict):
            continue
        formats = _parse_innertube_formats(streaming, client_ua)
        parts = yt_extras.select_streams(formats, kind, quality)
        if not parts or len(parts) not in (1, 2):
            continue
        if any(not isinstance(p, dict) or not _is_cacheable_stream_url(p.get("url")) for p in parts):
            continue
        if len(parts) == 2 and (kind != "video" or parts[0].get("vcodec") == "none" or parts[1].get("acodec") == "none"):
            continue
        details = data.get("videoDetails") if isinstance(data.get("videoDetails"), dict) else {}
        try:
            duration = float(details.get("lengthSeconds") or 0)
        except (ValueError, TypeError):
            duration = 0.0
        return parts, duration
    return None


def resolve_stream(video_id, kind, out_path):
    if not VIDEO_ID_RE.fullmatch(video_id):
        return 1
    prefs = yt_extras.load_prefs()
    quality = prefs["quality"]
    start = time.monotonic()
    resume = yt_extras.get_resume_ms(video_id) if yt_extras._as_bool(prefs["resume_enabled"]) else 0
    autoplay = int(yt_extras._as_bool(prefs["autoplay"]))
    sponsorblock = yt_extras._as_bool(prefs.get("sponsorblock"))
    cache_quality = "auto-low" if kind == "video" and quality == "auto" else quality

    cached = _load_stream_cache(video_id, kind, cache_quality)
    if cached is not None:
        parts, cached_dur = cached
        diagnostic("CACHE", 0)
        return serve_media(parts[0]["url"], parts[0].get("http_headers", {}), out_path,
                           cached_dur, parts[1] if len(parts) == 2 else None, resume, autoplay, sponsorblock)

    fast = resolve_innertube_stream(video_id, kind, quality)
    if fast is not None:
        parts, duration = fast
        diagnostic("INNERTUBE_MS", int((time.monotonic() - start) * 1000))
        if kind == "video":
            diagnostic("HEIGHT", int(parts[0].get("height") or 0))
        _save_stream_cache(video_id, kind, cache_quality, parts, duration)
        diagnostic("SEPARATE" if len(parts) == 2 else "SINGLE", int(time.monotonic() - start))
        for part in parts:
            for key, code in (("avc1", "H264"), ("vp9", "VP9"), ("mp4a", "AAC"), ("opus", "OPUS")):
                if any(str(part.get(k, "")).startswith(key) for k in ("acodec", "vcodec")):
                    diagnostic(code)
        return serve_media(parts[0]["url"], parts[0].get("http_headers", {}), out_path,
                           duration, parts[1] if len(parts) == 2 else None, resume, autoplay, sponsorblock)

    target = "https://www.youtube.com/watch?v=" + video_id
    items = ytdlp("--no-playlist", "--dump-single-json", "--", target)
    if not items or not isinstance(items[0], dict):
        diagnostic("EMPTY")
        return 1
    item = items[0]
    parts = yt_extras.select_streams(item.get("formats", []), kind, quality)
    if not parts:
        # yt-dlp may have already selected a playable track pair in this response.
        parts = yt_extras.select_streams(item.get("requested_formats") or [item], kind, quality)
    if not parts:
        # Retry with a bounded selector when a client omits format metadata.
        fmt = yt_extras.build_stream_format(kind, quality)
        retry = ytdlp("--no-playlist", "-j", "-f", fmt, "--", target)
        if not retry:
            diagnostic("FORMAT")
            return 1
        item = retry[0]
        parts = item.get("requested_formats") or [item]
    if len(parts) not in (1, 2) or any(not isinstance(p, dict) or not p.get("url") for p in parts):
        diagnostic("FORMAT")
        return 1
    if len(parts) == 2 and parts[0].get("vcodec") == "none" and parts[1].get("vcodec") not in (None, "none"):
        parts = [parts[1], parts[0]]
    if len(parts) == 2 and (kind != "video" or parts[0].get("vcodec") == "none" or
                            parts[1].get("acodec") == "none"):
        diagnostic("FORMAT")
        return 1
    duration = float(item.get("duration") or 0)
    diagnostic("RESOLVE_MS", int((time.monotonic() - start) * 1000))
    if kind == "video":
        diagnostic("HEIGHT", int(parts[0].get("height") or 0))
    _save_stream_cache(video_id, kind, cache_quality, parts, duration)
    diagnostic("SEPARATE" if len(parts) == 2 else "SINGLE", int(time.monotonic() - start))
    for part in parts:
        for key, code in (("avc1", "H264"), ("vp9", "VP9"), ("mp4a", "AAC"), ("opus", "OPUS")):
            if any(str(part.get(k, "")).startswith(key) for k in ("acodec", "vcodec")):
                diagnostic(code)
    return serve_media(parts[0]["url"], parts[0].get("http_headers", {}), out_path,
                       duration, parts[1] if len(parts) == 2 else None, resume, autoplay, sponsorblock)



def fetch_thumb(video_id: str, out_path: str) -> int:
    if not VIDEO_ID_RE.match(video_id):
        return 1
    return fetch_image(f"https://i.ytimg.com/vi/{video_id}/hqdefault.jpg", out_path)


def fetch_image(url, out_path):
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.build_opener(NoRedirect).open(req, timeout=None) as resp:
            data = resp.read(512 * 1024)
    except (urllib.error.URLError, TimeoutError, OSError):
        return 1
    if not data or len(data) < 512:
        return 1
    tmp = f"{out_path}.tmp"
    with open(tmp, "wb") as fh:
        fh.write(data)
    os.replace(tmp, out_path)
    return 0


def local_menu(action, video_id, source, dest):
    """Build console actions from the current catalog and the local library."""
    catalogs = {".youtube-" + key + ".tsv" for key in
                ("music", "video", "search-m", "search-v", "recent", "favorites",
                 "subs", "liked", "playlist", "groups")}
    if source not in catalogs:
        return 1
    entries = []
    if Path(source).is_file():
        for line in Path(source).read_text(encoding="utf-8", errors="replace").splitlines():
            fields = line.split("\t") + [""] * 8
            if VIDEO_ID_RE.fullmatch(fields[0]):
                entries.append(dict(id=fields[0], title=fields[1], artist=fields[2],
                                    duration=fields[3], channel_id=fields[7]))
    item = next((row for row in entries if row["id"] == video_id), None)
    prefs = yt_extras.load_prefs()
    options = {"quality": "Qualidade", "autoplay": "Avanço automático", "resume_enabled": "Retomar",
               "sponsorblock": "SponsorBlock", "hide_seen": "Ocultar assistidos", "hide_shorts": "Ocultar Shorts"}
    lines = []
    if action == "menu":
        if item:
            fav = any(v.get("id") == video_id for v in yt_extras.load_favorites())
            sub = yt_extras.is_subscribed(item["artist"], item["channel_id"])
            lines += [("fav", "Remover dos favoritos" if fav else "Adicionar aos favoritos"),
                      ("sub", "Cancelar inscrição" if sub else "Inscrever-se no canal"),
                      ("block", "Bloquear " + item["artist"])]
        lines += [("recent", "Buscas recentes"), ("blocked", "Desbloquear canal"),
                  ("settings", "Preferências do YouTube"), ("refresh", "Atualizar lista"),
                  ("wifi_setup", "Configurar login via QR Wi-Fi"),
                  ("kplayer_options", "Opções gerais do K Player")]
        linked = False
        try:
            path = session_file()
            linked = path.is_file() if web_origin() else yt_account.GoogleAccount(path.parent).path.is_file()
        except (yt_account.AccountError, OSError, ValueError, AttributeError):
            pass
        lines.insert(0, ("account", "Minha conta do YouTube" if linked else "Entrar no YouTube"))
        if linked:
            lines.insert(1, ("switch", "Trocar de conta"))
            lines.insert(2, ("logout", "Sair da conta"))
    elif action == "recent":
        lines = [("find", q) for q in yt_extras.load_searches()]
    elif action == "blocked":
        lines = [("unblock", name) for name in yt_extras.load_blocked()]
    elif action == "settings" or action in options:
        if action == "quality":
            prefs[action] = {"auto": "360", "360": "480", "480": "auto"}.get(prefs[action], "auto")
        elif action in options:
            prefs[action] = "false" if yt_extras._as_bool(prefs[action]) else "true"
        if action in options:
            yt_extras.save_prefs(prefs)
        for key, label in options.items():
            value = prefs[key] if key == "quality" else ("Sim" if yt_extras._as_bool(prefs[key]) else "Não")
            if key == "quality":
                value = "Auto (mínima)" if value == "auto" else value + "p"
            lines.append((key, label + "   " + value))
    elif action == "unblock":
        if video_id in yt_extras.load_blocked():
            yt_extras.toggle_blocked(video_id)
    elif item and action in ("fav", "sub", "block"):
        name = item["artist"]
        if action == "fav":
            yt_extras.toggle_favorite(video_id, item["title"], name, item["duration"])
        elif action == "block":
            yt_extras.toggle_blocked(name)
        else:
            cid = item["channel_id"]
            if not yt_extras.is_subscribed(name, cid) and not yt_extras.CHANNEL_ID_RE.fullmatch(cid):
                metadata = ytdlp("--no-playlist", "--dump-single-json", "--",
                                 "https://www.youtube.com/watch?v=" + video_id)
                cid = metadata[0].get("channel_id", "") if metadata else ""
                if not yt_extras.CHANNEL_ID_RE.fullmatch(cid):
                    return 1
            yt_extras.toggle_sub(name, cid)
        if source == ".youtube-favorites.tsv":
            entries = yt_extras.load_favorites()
        if source == ".youtube-subs.tsv":
            entries = [v for v in entries if yt_extras.is_subscribed(v["artist"], v["channel_id"])]
        save_tracks(entries, source, apply_filters=source != ".youtube-favorites.tsv")
    else:
        return 1
    write_atomic(dest, "".join(f"{key}\t{clean_tsv(label, 240)}\n" for key, label in lines))
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="K Player YouTube RSS & resolver helper")
    parser.add_argument("--local")
    parser.add_argument("--catalog")
    parser.add_argument("--cards")
    parser.add_argument("--covers")
    parser.add_argument("--mode", choices=["music", "video"], help="Fetch public RSS feed")
    parser.add_argument("--resolve", metavar="VIDEO_ID", help="Resolve direct stream URL via yt-dlp")
    parser.add_argument("--kind", choices=["music", "video"], default="music")
    parser.add_argument("--thumb", metavar="VIDEO_ID", help="Download video thumbnail")
    parser.add_argument("--out", help="Output file path")
    parser.add_argument("--search")
    parser.add_argument("--ai-search")
    parser.add_argument("--account", choices=["login", "logout", "library"])
    parser.add_argument("--group")
    parser.add_argument("--favorites", action="store_true", help="Export local favorites JSON to TSV")
    parser.add_argument("--history", action="store_true", help="Export local history JSON to TSV")
    parser.add_argument("--subs-feed", action="store_true", help="Fetch RSS feed from yt_subs.json")
    parser.add_argument("--searches", action="store_true", help="Export recent searches")
    parser.add_argument("--suggest", metavar="QUERY", help="Fetch YouTube search suggestions")
    parser.add_argument("--toggle-fav", metavar="VIDEO_ID", help="Toggle favorite track/video")
    parser.add_argument("--toggle-sub", metavar="CHANNEL", help="Toggle channel subscription")
    parser.add_argument("--block-channel", metavar="CHANNEL", help="Toggle blocked channel")
    parser.add_argument("--record-history", metavar="VIDEO_ID", help="Record track/video in yt_history.json")
    parser.add_argument("--save-pos", metavar="VIDEO_ID", help="Save resume position in yt_positions.json")
    parser.add_argument("--sponsorblock", metavar="VIDEO_ID", help="Fetch SponsorBlock skip segments")
    parser.add_argument("--prefs-init", action="store_true", help="Ensure default u_preferences.txt exists")
    parser.add_argument("--title", default="")
    parser.add_argument("--channel", default="")
    parser.add_argument("--duration", default="")
    parser.add_argument("--pos-ms", type=int, default=0)
    parser.add_argument("--dur-ms", type=int, default=0)
    args = parser.parse_args()

    if args.local:
        return local_menu(args.local, args.title, args.catalog, args.out)
    if args.covers:
        return fetch_covers(args.covers.split(",")[:3])
    if args.cards:
        ids = [item for item in args.cards.split(",")[:6] if VIDEO_ID_RE.fullmatch(item)]
        with ThreadPoolExecutor(max_workers=3) as pool:
            list(pool.map(lambda i: fetch_image(f"https://i.ytimg.com/vi/{i}/mqdefault.jpg",
                                                 ".youtube-card-" + i + ".jpg"), ids))
        return 0
    if args.prefs_init:
        yt_extras.ensure_prefs()
        return 0
    if args.favorites:
        out = args.out or ".youtube-favorites.tsv"
        return save_tracks(yt_extras.load_favorites(), out, apply_filters=False)
    if args.history or args.record_history:
        out = args.out or ".youtube-recent.tsv"
        if not Path(yt_extras.HISTORY_FILE).exists() and Path(out).is_file():
            legacy = []
            for line in Path(out).read_text(encoding="utf8", errors="replace").splitlines():
                fields = line.split("\t")
                if len(fields) >= 4 and VIDEO_ID_RE.fullmatch(fields[0]):
                    legacy.append(dict(id=fields[0], title=fields[1], artist=fields[2], duration=fields[3]))
            yt_extras.save_json(yt_extras.HISTORY_FILE, legacy)
        if args.history:
            return save_tracks(yt_extras.load_history(), out, apply_filters=False)
    if args.subs_feed:
        out = args.out or ".youtube-subs.tsv"
        return fetch_subs_feed(out)
    if args.searches:
        out = args.out or ".youtube-searches.txt"
        write_atomic(out, "\n".join(yt_extras.load_searches()) + "\n")
        return 0
    if args.suggest:
        prefs = yt_extras.load_prefs()
        out = args.out or ".youtube-suggest.txt"
        items = yt_extras.fetch_suggestions(args.suggest, prefs.get("region", "BR"))
        write_atomic(out, "\n".join(items) + ("\n" if items else ""))
        return 0
    if args.toggle_fav:
        yt_extras.toggle_favorite(args.toggle_fav, args.title, args.channel, args.duration)
        if args.out:
            return save_tracks(yt_extras.load_favorites(), args.out, apply_filters=False)
        return 0
    if args.toggle_sub:
        yt_extras.toggle_sub(args.toggle_sub, args.group or "")
        return 0
    if args.block_channel:
        yt_extras.toggle_blocked(args.block_channel)
        return 0
    if args.record_history:
        yt_extras.record_history(args.record_history, args.title, args.channel, args.duration)
        return 0
    if args.save_pos:
        yt_extras.save_position(args.save_pos, args.pos_ms, args.dur_ms)
        return 0
    if args.sponsorblock:
        out = args.out or ".youtube-sb.tsv"
        segs = yt_extras.fetch_sponsorblock(args.sponsorblock)
        lines = [f"{s['start_ms']}\t{s['end_ms']}\t{s['category']}\n" for s in segs]
        write_atomic(out, "".join(lines))
        return 0

    if args.ai_search:
        return ai_search(args.ai_search, args.kind, args.out)
    if args.search:
        return search(args.search, args.kind, args.out)
    if args.account:
        if not web_origin():
            google = yt_account.GoogleAccount(session_file().parent)
            if args.account == "login":
                return google.login()
            if args.account == "logout":
                google.logout()
                for stale in (".youtube-profile.tsv", ".youtube-avatar.jpg", ".youtube-groups.tsv",
                              ".youtube-liked.tsv", ".youtube-playlist.tsv"):
                    Path(stale).unlink(missing_ok=True)
                return 0
            data = google.library()
            data["user"] = google.profile()
            return library(args.out, data)
        if args.account == "login":
            return login()
        if args.account == "logout":
            try:
                api("auth/logout", post=True)
            finally:
                if session_file().exists():
                    session_file().unlink()
                for stale in (".youtube-profile.tsv", ".youtube-avatar.jpg", ".youtube-groups.tsv",
                              ".youtube-liked.tsv", ".youtube-playlist.tsv"):
                    Path(stale).unlink(missing_ok=True)
            return 0
        if not session_file().exists():
            return 4
        try:
            return library(args.out)
        except urllib.error.HTTPError as err:
            if err.code == 401:
                session_file().unlink(missing_ok=True)
                return 4
            raise
    if args.group and re.fullmatch("[PC]:[A-Za-z0-9_-]{2,128}", args.group):
        ident = args.group[2:]
        if args.group.startswith("P:"):
            if web_origin():
                return save_tracks(api("playlist", id=ident)["tracks"], args.out, apply_filters=False)
            return save_tracks(yt_account.GoogleAccount(session_file().parent).playlist(ident), args.out, apply_filters=False)
        videos = fetch_channel_rss("YouTube", ident, 24)
        return save_tracks([dict(id=v, title=t, artist=a) for v, t, a, _ in videos], args.out)

    if args.mode:
        out = args.out or (".youtube-music.tsv" if args.mode == "music" else ".youtube-video.tsv")
        return fetch_feed(args.mode, out)
    if args.resolve:
        out = args.out or ".youtube-stream.txt"
        # K Player terminates the job group on Back, Options or shutdown.
        # The relay installs its own handler once the stream is ready.
        import signal
        started = time.monotonic()

        def interrupted(_signum, _frame):
            raise SystemExit(143)

        signal.signal(signal.SIGTERM, interrupted)
        try:
            return resolve_stream(args.resolve, args.kind, out)
        except SystemExit as exc:
            if exc.code == 143:
                diagnostic("INTERRUPTED", int(time.monotonic() - started))
            raise
    if args.thumb:
        out = args.out or ".youtube-art.jpg"
        return fetch_thumb(args.thumb, out)

    parser.print_help(sys.stderr)
    return 1


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except yt_account.AccountError as exc:
        raise SystemExit(exc.code)
    except urllib.error.HTTPError as exc:
        if "--account" in sys.argv:
            if exc.code == 403:
                raise SystemExit(7)
            if exc.code == 404 and "login" in sys.argv:
                raise SystemExit(5)
        raise SystemExit(1)
    except FileNotFoundError:
        raise SystemExit(2)
    except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError):
        raise SystemExit(1)
