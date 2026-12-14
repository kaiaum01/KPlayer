"""Serve the generated MP4 through the production YouTube relay in CI."""
import io
from pathlib import Path
import sys
from unittest.mock import patch

sys.path.insert(0, str(Path("ports/kplayer").resolve()))
import youtube_fetch

url = "https://example.invalid/media.mp4"


audio = "https://example.invalid/audio.m4a"
tracks = {url: Path("output/test-video.mp4").read_bytes(),
          audio: Path("output/test-audio.m4a").read_bytes()}


def source(req, timeout):
    assert timeout > 0
    clip = tracks[req.full_url]
    byte_range = req.get_header("Range")
    start = int(byte_range.split("=")[1].split("-")[0]) if byte_range else 0
    reply = io.BytesIO(clip[start:])
    reply.status = 206 if byte_range else 200
    reply.headers = {"Content-Length": str(len(clip) - start), "Accept-Ranges": "bytes",
                     "Content-Type": "video/mp4" if req.full_url == url else "audio/mp4"}
    if byte_range:
        reply.headers["Content-Range"] = f"bytes {start}-{len(clip)-1}/{len(clip)}"
    return reply


with patch.object(youtube_fetch.urllib.request, "urlopen", source):
    youtube_fetch.serve_media(url, {}, "output/test-relay.txt", 2, {"url": audio})
