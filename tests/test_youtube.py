import importlib.util
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

PORTS_DIR = Path(__file__).resolve().parents[1] / "ports/kplayer"
if str(PORTS_DIR) not in sys.path:
    sys.path.insert(0, str(PORTS_DIR))

import yt_extras  # noqa: E402

SPEC = importlib.util.spec_from_file_location("yt", PORTS_DIR / "youtube_fetch.py")
yt = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(yt)


class YouTubeTest(unittest.TestCase):
    def test_public_search_zero_login_and_duration(self):
        with tempfile.TemporaryDirectory() as tmp:
            old_cwd = os.getcwd()
            os.chdir(tmp)
            try:
                with patch.object(yt, "web_origin", return_value=""), \
                        patch.object(yt, "fetch_public_youtube_search") as public_fn, \
                        patch.object(yt, "ytdlp") as helper:
                    out = Path(tmp) / "list"
                    public_fn.return_value = [
                        {"id": "Abcdefg-123", "title": "A\tB", "artist": "Áudio\nBR", "duration": "3:45"},
                        {"id": "Abcdefg-123", "title": "Dup", "artist": "Dup", "duration": "3:45"},
                    ]
                    self.assertEqual(yt.search("bohemian rhapsody", "music", str(out)), 0)
                    public_fn.assert_called_once()
                    helper.assert_not_called()
                    lines = out.read_text(encoding="utf-8").splitlines()
                    self.assertEqual(len(lines), 1)
                    self.assertEqual(lines[0].split("\t")[:4], ["Abcdefg-123", "A B", "Áudio BR", "3:45"])
                    self.assertEqual(yt_extras.load_searches(), ["bohemian rhapsody"])
            finally:
                os.chdir(old_cwd)

    def test_public_search_fallback_and_urls(self):
        with tempfile.TemporaryDirectory() as tmp:
            old_cwd = os.getcwd()
            os.chdir(tmp)
            try:
                with patch.object(yt, "web_origin", return_value=""), \
                        patch.object(yt, "fetch_public_youtube_search", return_value=[]), \
                        patch.object(yt, "ytdlp") as helper:
                    out = Path(tmp) / "list"
                    helper.return_value = [{"id": "Abcdefg-123", "title": "A\tB", "channel": "Áudio\nBR", "duration": 185}] * 2
                    self.assertEqual(yt.search("canal", "music", str(out)), 0)
                    self.assertEqual(helper.call_args.args[-1], "ytsearch24:canal music")
                    self.assertEqual(out.read_text(encoding="utf-8").splitlines()[0].split("\t")[:4],
                                     ["Abcdefg-123", "A B", "Áudio BR", "3:05"])
                    self.assertEqual(len(out.read_text(encoding="utf-8").splitlines()), 1)
                    self.assertEqual(yt.search("https://youtu.be/Abcdefg-123", "video", str(out)), 0)
                    self.assertEqual(helper.call_args.args[-1], "https://www.youtube.com/watch?v=Abcdefg-123")
                    self.assertEqual(yt.search("https://elsewhere.test/Abcdefg-123", "video", str(out)), 1)
            finally:
                os.chdir(old_cwd)

    def test_yt_initial_data_skips_shorts(self):
        payload = {
            "contents": {
                "twoColumnSearchResultsRenderer": {
                    "primaryContents": {
                        "sectionListRenderer": {
                            "contents": [{
                                "itemSectionRenderer": {
                                    "contents": [
                                        {
                                            "videoRenderer": {
                                                "videoId": "Short123456",
                                                "title": {"simpleText": "Short"},
                                                "navigationEndpoint": {"commandMetadata": {"webCommandMetadata": {"url": "/shorts/Short123456"}}},
                                            }
                                        },
                                        {
                                            "videoRenderer": {
                                                "videoId": "Track123456",
                                                "title": {"runs": [{"text": "Musica Real"}]},
                                                "ownerText": {"simpleText": "Banda X"},
                                                "lengthText": {"simpleText": "4:12"},
                                                "navigationEndpoint": {"commandMetadata": {"webCommandMetadata": {"url": "/watch?v=Track123456"}}},
                                            }
                                        },
                                    ]
                                }
                            }]
                        }
                    }
                }
            }
        }
        html = ("<html><script>var ytInitialData = " + json.dumps(payload) + ";</script></html>").encode("utf-8")

        class FakeResp:
            def __enter__(self): return self
            def __exit__(self, *args): pass
            def read(self, _n): return html

        with patch.object(yt.urllib.request, "urlopen", return_value=FakeResp()):
            tracks = yt.fetch_public_youtube_search("musica", "music")
            self.assertEqual(len(tracks), 1)
            self.assertEqual(tracks[0]["id"], "Track123456")
            self.assertEqual(tracks[0]["title"], "Musica Real")
            self.assertEqual(tracks[0]["artist"], "Banda X")
            self.assertEqual(tracks[0]["duration"], "4:12")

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
        with tempfile.TemporaryDirectory() as tmp:
            old_cwd = os.getcwd()
            os.chdir(tmp)
            try:
                yt_extras.save_prefs({"quality": "360"})
                with patch.object(yt, "ytdlp") as helper, patch.object(yt, "serve_media", return_value=0):
                    helper.return_value = [json.loads('{"url":"https://example.test/audio"}')]
                    self.assertEqual(yt.resolve_stream("bad", "music", "out"), 1)
                    helper.assert_not_called()
                    for mode in ("music", "video"):
                        self.assertEqual(yt.resolve_stream("Abcdefg-123", mode, "out"), 0)
                        fmt = helper.call_args.args[3]
                        self.assertIn("height<=360", fmt)
                        self.assertIn("best[protocol=https]", fmt)
                        self.assertEqual("bestaudio" in fmt, mode == "music")
                self.assertEqual(yt.serve_media("file:///bad", {}, "out"), 1)
                self.assertEqual(yt.serve_media("https://", {}, "out"), 1)
            finally:
                os.chdir(old_cwd)

    def test_yt_extras_stores_and_filters(self):
        with tempfile.TemporaryDirectory() as tmp:
            old_cwd = os.getcwd()
            os.chdir(tmp)
            try:
                prefs = yt_extras.ensure_prefs()
                self.assertEqual(prefs["quality"], "auto")
                self.assertEqual(prefs["sponsorblock"], "true")

                self.assertTrue(yt_extras.toggle_favorite("Abcdefg-123", "Song 1", "Artist A", "3:10"))
                self.assertEqual(len(yt_extras.load_favorites()), 1)
                self.assertTrue(yt_extras.toggle_sub("Artist A", "UC1234567890123456789012"))
                self.assertTrue(yt_extras.record_history("Abcdefg-123", "Song 1", "Artist A", "3:10"))
                self.assertTrue(yt_extras.save_position("Abcdefg-123", 45000, 190000))
                self.assertEqual(yt_extras.get_resume_ms("Abcdefg-123"), 45000)

                # Finishing >= 95% clears resume and marks as seen
                self.assertTrue(yt_extras.save_position("Abcdefg-123", 185000, 190000))
                self.assertEqual(yt_extras.get_resume_ms("Abcdefg-123"), 0)
                self.assertIn("Abcdefg-123", yt_extras.load_seen())

                self.assertTrue(yt_extras.toggle_blocked("Bad Channel"))
                filtered = yt_extras.filter_and_annotate([
                    {"id": "Abcdefg-123", "title": "Song 1", "artist": "Artist A"},
                    {"id": "Blocked1234", "title": "Spam", "artist": "Bad Channel"},
                ], prefs={"hide_seen": "false", "resume_enabled": "true"})
                self.assertEqual(len(filtered), 1)
                self.assertIn("F", filtered[0]["flags"])
                self.assertIn("V", filtered[0]["flags"])
                self.assertIn("S", filtered[0]["flags"])

                # Recent searches skip URLs and deduplicate case-insensitively
                self.assertFalse(yt_extras.record_search("https://youtu.be/Abcdefg-123"))
                self.assertTrue(yt_extras.record_search("Queen"))
                self.assertTrue(yt_extras.record_search("queen"))
                self.assertEqual(yt_extras.load_searches(), ["queen"])

                # Toggle off favorite
                self.assertFalse(yt_extras.toggle_favorite("Abcdefg-123"))
                self.assertEqual(yt_extras.load_favorites(), [])
            finally:
                os.chdir(old_cwd)

    def test_sponsorblock_and_suggestions(self):
        raw = json.dumps([
            {"category": "sponsor", "segment": [10.0, 25.5]},
            {"category": "intro", "segment": [0.0, 4.0]},
            {"category": "unknown", "segment": [5.0, 9.0]},
            {"category": "outro", "segment": [90.0, 90.2]},  # too short (<0.8s)
        ]).encode("utf-8")
        segs = yt_extras.parse_sponsorblock_payload(raw, ["sponsor", "intro", "outro"])
        self.assertEqual(len(segs), 2)
        self.assertEqual(segs[0]["category"], "intro")
        self.assertEqual(segs[1]["start_ms"], 10000)
        self.assertEqual(segs[1]["end_ms"], 25500)

        class FakeSuggestResp:
            def __enter__(self): return self
            def __exit__(self, *args): pass
            def read(self, _n): return json.dumps(["lofi", ["lofi hip hop", "lofi brasil", "lofi hip hop"]]).encode("utf-8")

        with patch.object(yt_extras.urllib.request, "urlopen", return_value=FakeSuggestResp()):
            self.assertEqual(yt_extras.fetch_suggestions("lofi"), ["lofi hip hop", "lofi brasil"])
