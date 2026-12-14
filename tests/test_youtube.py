import importlib.util
import json
from pathlib import Path
import signal
import tempfile
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location("yt", Path(__file__).resolve().parents[1] / "ports/kplayer/youtube_fetch.py")
yt = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(yt)


class YouTubeTest(unittest.TestCase):
    def test_public_search_zero_login_and_duration(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(yt, "web_origin", return_value=""), \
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

    def test_public_search_fallback_and_urls(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(yt, "web_origin", return_value=""), \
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

    def test_slow_resolver_tries_arm_with_remaining_budget(self):
        with patch.object(yt.sys, "version_info", (3, 11)), patch.object(yt.Path, "is_file", return_value=True), \
                patch.object(yt.os, "access", return_value=True), patch.object(yt, "diagnostic") as log, \
                patch.object(yt.subprocess, "run") as run:
            run.side_effect = [yt.subprocess.TimeoutExpired("pyz", 45),
                               yt.subprocess.CompletedProcess([], 0, stdout='{"id":"test"}')]
            self.assertEqual(yt.ytdlp("--no-playlist"), [{"id": "test"}])
            self.assertEqual([c.kwargs["timeout"] for c in run.call_args_list], [45, 75])
            self.assertTrue(run.call_args.args[0][0].endswith("yt-dlp"))
            log.assert_any_call("TIMEOUT", 45)
            log.assert_any_call("ARM")
            run.side_effect = [yt.subprocess.TimeoutExpired("pyz", 45),
                               yt.subprocess.TimeoutExpired("arm", 75)]
            with self.assertRaises(yt.subprocess.TimeoutExpired):
                yt.ytdlp("--no-playlist")
            log.assert_called_with("TIMEOUT", 75)

    def test_interrupted_resolution_logs_elapsed_seconds(self):
        def stop(*args):
            signal.raise_signal(signal.SIGTERM)

        previous = signal.getsignal(signal.SIGTERM)
        self.addCleanup(signal.signal, signal.SIGTERM, previous)
        with patch.object(yt.sys, "argv", ["youtube_fetch.py", "--resolve=Abcdefg-123"]), \
                patch.object(yt, "resolve_stream", side_effect=stop), \
                patch.object(yt.time, "monotonic", side_effect=[100, 117]), \
                patch.object(yt, "diagnostic") as log:
            with self.assertRaises(SystemExit) as result:
                yt.main()
            self.assertEqual(result.exception.code, 143)
            log.assert_called_once_with("INTERRUPTED", 17)

    def test_resolver(self):
        with patch.object(yt, "ytdlp") as helper, patch.object(yt, "serve_media", return_value=0) as relay, patch.object(yt, "diagnostic"):
            helper.return_value = [json.loads('{"url":"https://example.test/audio"}')]
            self.assertEqual(yt.resolve_stream("bad", "music", "out"), 1)
            helper.assert_not_called()
            for mode in ("music", "video"):
                self.assertEqual(yt.resolve_stream("Abcdefg-123", mode, "out"), 0)
                fmt = helper.call_args.args[3]
                self.assertIn("height<=480", fmt)
                self.assertIn("best[protocol=https]", fmt)
                self.assertEqual(fmt.startswith("bestaudio"), mode == "music")
                self.assertIn("acodec^=opus", fmt)
                self.assertIn("acodec^=mp4a", fmt)
                if mode == "video":
                    self.assertIn("bestvideo", fmt)
                    self.assertIn("vcodec^=vp9", fmt)
                    self.assertIn("vcodec^=avc1", fmt)
            video = {"url": "https://example.test/video", "vcodec": "avc1"}
            audio = {"url": "https://example.test/audio", "acodec": "opus"}
            helper.return_value = [{"requested_formats": [video, audio], "duration": 42}]
            self.assertEqual(yt.resolve_stream("Abcdefg-123", "video", "out"), 0)
            relay.assert_called_with(video["url"], {}, "out", 42, audio)
            self.assertEqual(yt.resolve_stream("Abcdefg-123", "music", "out"), 1)
        self.assertEqual(yt.serve_media("file:///bad", {}, "out"), 1)
        self.assertEqual(yt.serve_media("https://", {}, "out"), 1)
