import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location("yt", Path(__file__).resolve().parents[1] / "ports/kplayer/youtube_fetch.py")
yt = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(yt)


class YouTubeTest(unittest.TestCase):
    def test_public_search(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(yt, "web_origin", return_value=""), \
                patch.object(yt, "ytdlp") as helper:
            out = Path(tmp) / "list"
            helper.return_value = [{"id": "Abcdefg-123", "title": "A\tB", "channel": "Áudio\nBR"}] * 2
            self.assertEqual(yt.search("canal", "music", str(out)), 0)
            self.assertEqual(helper.call_args.args[-1], "ytsearch24:canal music")
            self.assertEqual(out.read_text(encoding="utf-8").splitlines()[0].split("\t")[:3],
                             ["Abcdefg-123", "A B", "Áudio BR"])
            self.assertEqual(len(out.read_text(encoding="utf-8").splitlines()), 1)
            self.assertEqual(yt.search("https://youtu.be/Abcdefg-123", "video", str(out)), 0)
            self.assertEqual(helper.call_args.args[-1], "https://www.youtube.com/watch?v=Abcdefg-123")
            self.assertEqual(yt.search("https://elsewhere.test/Abcdefg-123", "video", str(out)), 1)

    def test_web_library(self):
        with patch.object(yt, "api") as api, patch.object(yt, "write_atomic") as write:
            api.return_value = {"playlists": [{"id": "PL123", "title": "Lista"}],
                                "subscriptions": [{"id": "UC123", "title": "Canal"}],
                                "likedTracks": [{"id": "12345678901", "title": "Música"}]}
            self.assertEqual(yt.library("liked"), 0)
            self.assertIn("P:PL123", write.call_args_list[0].args[1])
            self.assertIn("C:UC123", write.call_args_list[0].args[1])
            self.assertIn("Música", write.call_args_list[1].args[1])

    def test_resolver(self):
        with patch.object(yt, "ytdlp") as helper, patch.object(yt, "serve_media", return_value=0):
            helper.return_value = [json.loads('{"url":"https://example.test/audio"}')]
            self.assertEqual(yt.resolve_stream("bad", "music", "out"), 1)
            helper.assert_not_called()
            for mode in ("music", "video"):
                self.assertEqual(yt.resolve_stream("Abcdefg-123", mode, "out"), 0)
                fmt = helper.call_args.args[3]
                self.assertIn("height<=480", fmt)
                self.assertEqual("bestaudio" in fmt, mode == "music")
        self.assertEqual(yt.serve_media("file:///bad", {}, "out"), 1)
