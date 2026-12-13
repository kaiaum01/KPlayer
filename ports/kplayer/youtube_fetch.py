#!/usr/bin/env python3
"""Public YouTube Music & Video feed fetcher and optional yt-dlp resolver for K Player R36S.

Zero API key and zero login required for browsing official public YouTube Atom RSS feeds.
If `yt-dlp` is installed on the handheld, `--resolve <id>` resolves a direct stream URL
for playback inside K Player's native libVLC audio/video players and miniplayer.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET

USER_AGENT = "KPlayer/3.1.1 (+https://github.com/kplayer)"
TIMEOUT_SEC = 12
VIDEO_ID_RE = re.compile(r"^[A-Za-z0-9_-]{6,20}$")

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
    buckets = [fetch_channel_rss(name, cid, per_channel) for name, cid in feeds]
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
        return 1
    write_atomic(out_path, "".join(rows))
    return 0


def find_ytdlp() -> str | None:
    found = shutil.which("yt-dlp")
    if found:
        return found
    for candidate in (
        "./yt-dlp",
        "/roms/tools/yt-dlp",
        "/roms2/tools/yt-dlp",
        "/storage/roms/tools/yt-dlp",
        os.path.expanduser("~/.local/bin/yt-dlp"),
    ):
        if os.path.isfile(candidate) and os.access(candidate, os.X_OK):
            return candidate
    return None


def resolve_stream(video_id: str, kind: str, out_path: str) -> int:
    if not VIDEO_ID_RE.match(video_id):
        return 1
    ytdlp = find_ytdlp()
    if not ytdlp:
        return 2  # Distinct exit code: yt-dlp not installed
    fmt = "bestaudio[ext=m4a]/bestaudio/best" if kind == "music" else "best[height<=480]/best[height<=720]/best"
    watch_url = f"https://www.youtube.com/watch?v={video_id}"
    try:
        proc = subprocess.run(
            [ytdlp, "--no-playlist", "--no-warnings", "-g", "-f", fmt, watch_url],
            capture_output=True,
            text=True,
            timeout=25,
            check=False,
        )
    except (OSError, subprocess.TimeoutExpired):
        return 1
    if proc.returncode != 0:
        return 1
    lines = [ln.strip() for ln in (proc.stdout or "").splitlines() if ln.strip().startswith("https://")]
    if not lines:
        return 1
    write_atomic(out_path, lines[0] + "\n")
    return 0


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
    args = parser.parse_args()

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
    raise SystemExit(main())
