"""Serve the generated MP4 through the production YouTube relay in CI."""
import http.client
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import sys
from threading import Thread
from unittest.mock import patch

sys.path.insert(0, str(Path("ports/kplayer").resolve()))
import youtube_fetch

url = "https://example.invalid/media.mp4"


audio = "https://example.invalid/audio.m4a"
tracks = {url: Path("output/test-video.mp4").read_bytes(),
          audio: Path("output/test-audio.m4a").read_bytes()}


class MediaSource(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        address = "https://example.invalid" + self.path
        clip = tracks[address]
        byte_range = self.headers.get("Range")
        start, end = 0, len(clip) - 1
        if byte_range:
            first, last = byte_range.removeprefix("bytes=").split("-", 1)
            start = int(first) if first else max(0, len(clip) - int(last))
            if first and last:
                end = min(end, int(last))
            if start > end:
                self.send_error(416)
                return
        self.send_response(206 if byte_range else 200)
        self.send_header("Content-Length", str(end - start + 1))
        self.send_header("Accept-Ranges", "bytes")
        self.send_header("Content-Type", "video/mp4" if address == url else "audio/mp4")
        if byte_range:
            self.send_header("Content-Range", f"bytes {start}-{end}/{len(clip)}")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(clip[start:end + 1])

    do_HEAD = do_GET


# Keep real HTTP requests and responses, substituting only the upstream endpoint.
with ThreadingHTTPServer(("127.0.0.1", 0), MediaSource) as server:
    def local_connection(host, port, *, timeout, context):
        assert (host, port) == ("example.invalid", 443)
        return http.client.HTTPConnection(*server.server_address, timeout=timeout)

    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with patch.object(http.client, "HTTPSConnection", local_connection):
            youtube_fetch.serve_media(url, {}, "output/test-relay.txt", 2, {"url": audio})
    finally:
        server.shutdown()
