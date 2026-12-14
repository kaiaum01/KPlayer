#!/usr/bin/env python3
"""R36S YouTube client with optional K Player Web account pairing."""
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import base64
import hashlib
import json
import secrets
import stat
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

USER_AGENT = "KPlayer/3.1.3 (+https://github.com/kaiaum01/KPlayer)"
TIMEOUT_SEC = 12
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


def write_atomic(path: str, content: str) -> None:
    tmp = f"{path}.tmp"
    with open(tmp, "w", encoding="utf-8") as fh:
        fh.write(content)
    os.replace(tmp, path)


def fetch_feed(mode: str, out_path: str) -> int:
    feeds = MUSIC_FEEDS if mode == "music" else VIDEO_FEEDS
    per_channel = 8 if mode == "music" else 10
    seen = set()
    rows = []
    # Interleave across channels so the first page feels varied
    if web_origin():
        try:
            tracks = api("home", mode=mode)["tracks"]
            if tracks:
                return save_tracks(tracks, out_path)
        except (OSError, ValueError, KeyError):
            pass
    with ThreadPoolExecutor(max_workers=6) as pool:
        buckets = list(pool.map(lambda item: fetch_channel_rss(*item, per_channel), feeds))
    max_len = max((len(b) for b in buckets), default=0)
    for idx in range(max_len):
        for bucket in buckets:
            if idx < len(bucket):
                vid, title, author, thumb = bucket[idx]
                if vid not in seen:
                    seen.add(vid)
                    rows.append(f"{vid}\t{title}\t{author}\t{thumb}\n")
                if len(rows) >= 48:
                    break
        if len(rows) >= 48:
            break

    if not rows:
        return search("Brasil em alta", mode, out_path)
    items = []
    for line in rows:
        parts = line.rstrip("\n").split("\t")
        if len(parts) >= 3:
            items.append({"id": parts[0], "title": parts[1], "artist": parts[2]})
    return save_tracks(items, out_path)


def ytdlp(*options):
    # Never use unrelated port files, user plugins or config files.
    root = Path(__file__).resolve().parent
    exe = root / "yt-dlp"
    if not exe.is_file() or not (root / "qjs").is_file():
        raise FileNotFoundError("YouTube runtime")
    command = [str(exe), "--ignore-config", "--no-plugin-dirs", "--no-warnings",
               "--js-runtimes", "quickjs:" + str(root / "qjs"), "--socket-timeout", "12",
               "--retries", "1", *options]
    env = os.environ.copy()
    for key in ("LD_PRELOAD", "LD_LIBRARY_PATH", "PYTHONHOME", "PYTHONPATH"):
        env.pop(key, None)
    proc = subprocess.run(command, capture_output=True, text=True, encoding="utf-8",
                          errors="replace", timeout=65, check=True, env=env)
    return [json.loads(line) for line in proc.stdout.splitlines() if line.strip()]


def web_origin():
    cfg = Path("youtube-server.txt")
    if not cfg.is_file():
        return ""
    url = cfg.read_text(encoding="utf-8").strip().rstrip("/")
    if not re.fullmatch(r"https://[a-zA-Z0-9.-]+(?::[0-9]{1,5})?", url):
        raise ValueError("HTTPS server required")
    return url


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def session_file():
    # Never store Google credentials or the web session on the shared ROM card.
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
    with urllib.request.build_opener(NoRedirect).open(req, timeout=15) as resp:
        return json.loads(resp.read(2 * 1024 * 1024))


def login():
    flow = api("auth/device/start", post=True)
    image = flow["qrDataUrl"]
    if not image.startswith("data:image/png;base64,"):
        return 1
    Path(".youtube-qr.png").write_bytes(base64.b64decode(image.split(",", 1)[1], validate=True))
    write_atomic(".youtube-code", clean_tsv(flow["userCode"], 20))
    interval = max(5, int(flow["interval"]))
    deadline = time.monotonic() + min(1800, int(flow["expiresIn"]))
    while time.monotonic() < deadline:
        time.sleep(interval)
        reply = api("auth/device/poll", flowId=flow["flowId"])
        if reply["status"] == "pending":
            interval = max(interval, int(reply.get("interval", interval)))
        elif reply["status"] == "authorized" and re.fullmatch("[0-9a-f]{64}", reply["sessionToken"]):
            write_atomic(str(session_file()), reply["sessionToken"])
            return 0
        else:
            break
    return 1


def save_tracks(items, out_path, apply_filters=True):
    prefs = yt_extras.load_prefs()
    if apply_filters:
        items = yt_extras.filter_and_annotate(items, prefs=prefs)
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
        rows[vid] = f"{vid}\t{title}\t{artist}\t{duration}\thttps://i.ytimg.com/vi/{vid}/hqdefault.jpg\t{flags}\t{resume_ms}\n"
        if len(rows) >= 48:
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
            if isinstance(nav_url, str) and "/shorts/" in nav_url:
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
                "duration": duration,
            })
            if len(tracks) >= max_items:
                return tracks
    return tracks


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

    if web_origin():
        try:
            tracks = api("search", q=query, mode=mode)["tracks"]
            if tracks:
                yt_extras.record_search(query)
                return save_tracks(tracks, out_path)
        except (OSError, ValueError, KeyError):
            pass

    yt_extras.record_search(query)

    # Primary zero-login search (fast, works without yt-dlp/qjs, matches Web player)
    public_tracks = fetch_public_youtube_search(query, mode, max_items=32)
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
        for bucket in buckets:
            if idx < len(bucket):
                vid, title, author, _thumb = bucket[idx]
                if vid not in seen:
                    seen.add(vid)
                    items.append({"id": vid, "title": title, "artist": author})
                if len(items) >= 48:
                    break
        if len(items) >= 48:
            break
    return save_tracks(items, out_path)


def library(out_path):
    data = api("library")
    groups = []
    for key, prefix, label in (("playlists", "P", "Playlist"), ("subscriptions", "C", "Canal")):
        for item in data.get(key, [])[:48]:
            ident = item.get("id", "")
            if re.fullmatch("[a-zA-Z0-9_-]{2,128}", ident):
                groups.append(f"{prefix}:{ident}\t{clean_tsv(item['title'], 120)}\t{label}\t\t-\n")
    write_atomic(".youtube-groups.tsv", "".join(groups))
    return save_tracks(data["likedTracks"], out_path)


def _safe_send_error(handler, code):
    try:
        handler.send_error(code)
    except OSError:
        handler.close_connection = True


def serve_media(url, headers, out_path):
    # The standalone VLC build lacks TLS. Proxy one resolved stream locally,
    # including byte ranges for seeking. No URLs are accepted from clients.
    parsed = urllib.parse.urlparse(url or "")
    if parsed.scheme != "https" or not parsed.netloc:
        return 1
    endpoint = "/" + secrets.token_hex(20)
    upstream = {
        k: v for k, v in (headers or {}).items()
        if isinstance(k, str) and isinstance(v, str)
        and k.lower() in ("user-agent", "referer", "origin", "accept")
    }

    class LocalRelayServer(ThreadingHTTPServer):
        daemon_threads = True
        allow_reuse_address = True

    class Stream(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, *args):
            pass

        def do_HEAD(self):
            self.do_GET()

        def do_GET(self):
            if self.path != endpoint:
                _safe_send_error(self, 404)
                return
            req = urllib.request.Request(url, headers=upstream, method=self.command)
            if "Range" in self.headers:
                req.add_header("Range", self.headers["Range"])
            try:
                with urllib.request.urlopen(req, timeout=20) as resp:
                    self.send_response(resp.status)
                    has_len = False
                    for key in ("Content-Length", "Content-Type", "Content-Range", "Accept-Ranges"):
                        if key in resp.headers:
                            if key == "Content-Length":
                                has_len = True
                            self.send_header(key, resp.headers[key])
                    if not has_len:
                        self.send_header("Connection", "close")
                        self.close_connection = True
                    self.end_headers()
                    if self.command == "GET":
                        shutil.copyfileobj(resp, self.wfile, 65536)
            except urllib.error.HTTPError as err:
                _safe_send_error(self, err.code)
            except OSError:
                self.close_connection = True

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
    with LocalRelayServer(("127.0.0.1", 0), Stream) as server:
        server.timeout = 0.5
        write_atomic(out_path, "http://127.0.0.1:%d%s\n" % (server.server_port, endpoint))
        while not stop_flag and os.getppid() == parent and parent != 1:
            try:
                server.handle_request()
            except OSError:
                break
    return 0


def resolve_stream(video_id, kind, out_path):
    if not VIDEO_ID_RE.fullmatch(video_id):
        return 1
    prefs = yt_extras.load_prefs()
    fmt = yt_extras.build_stream_format(kind, prefs.get("quality", "auto"))
    items = ytdlp("--no-playlist", "-j", "-f", fmt, "--", "https://www.youtube.com/watch?v=" + video_id)
    if not items or not isinstance(items[0], dict) or not items[0].get("url"):
        return 1
    return serve_media(items[0]["url"], items[0].get("http_headers", {}), out_path)


def fetch_thumb(video_id: str, out_path: str) -> int:
    if not VIDEO_ID_RE.match(video_id):
        return 1
    url = f"https://i.ytimg.com/vi/{video_id}/hqdefault.jpg"
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(req, timeout=TIMEOUT_SEC) as resp:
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


def main() -> int:
    parser = argparse.ArgumentParser(description="K Player YouTube RSS & resolver helper")
    parser.add_argument("--mode", choices=["music", "video"], help="Fetch public RSS feed")
    parser.add_argument("--resolve", metavar="VIDEO_ID", help="Resolve direct stream URL via yt-dlp")
    parser.add_argument("--kind", choices=["music", "video"], default="music")
    parser.add_argument("--thumb", metavar="VIDEO_ID", help="Download video thumbnail")
    parser.add_argument("--out", help="Output file path")
    parser.add_argument("--search")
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

    if args.prefs_init:
        yt_extras.ensure_prefs()
        return 0
    if args.favorites:
        out = args.out or ".youtube-favorites.tsv"
        return save_tracks(yt_extras.load_favorites(), out, apply_filters=False)
    if args.history:
        out = args.out or ".youtube-recent.tsv"
        return save_tracks(yt_extras.load_history(), out, apply_filters=True)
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

    if args.search:
        return search(args.search, args.kind, args.out)
    if args.account:
        if not web_origin():
            return 3
        if args.account == "login":
            return login()
        if args.account == "logout":
            try:
                api("auth/logout", post=True)
            finally:
                if session_file().exists():
                    session_file().unlink()
            return 0
        if not session_file().exists():
            return 4
        try:
            return library(args.out)
        except urllib.error.HTTPError as err:
            if err.code in (401, 403):
                session_file().unlink()
                return 4
            raise
    if args.group and re.fullmatch("[PC]:[A-Za-z0-9_-]{2,128}", args.group):
        ident = args.group[2:]
        if args.group.startswith("P:"):
            return save_tracks(api("playlist", id=ident)["tracks"], args.out)
        videos = fetch_channel_rss("YouTube", ident, 24)
        return save_tracks([dict(id=v, title=t, artist=a) for v, t, a, _ in videos], args.out)

    if args.mode:
        out = args.out or (".youtube-music.tsv" if args.mode == "music" else ".youtube-video.tsv")
        return fetch_feed(args.mode, out)
    if args.resolve:
        out = args.out or ".youtube-stream.txt"
        return resolve_stream(args.resolve, args.kind, out)
    if args.thumb:
        out = args.out or ".youtube-art.jpg"
        return fetch_thumb(args.thumb, out)

    parser.print_help(sys.stderr)
    return 1


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except FileNotFoundError:
        raise SystemExit(2)
    except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError):
        raise SystemExit(1)
