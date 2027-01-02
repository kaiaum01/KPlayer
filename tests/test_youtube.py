import importlib.util
import json
import os
from pathlib import Path
import sys
import signal
import tempfile
import threading
import unittest
from unittest.mock import patch

PORTS_DIR = Path(__file__).resolve().parents[1] / "ports/kplayer"
if str(PORTS_DIR) not in sys.path:
    sys.path.insert(0, str(PORTS_DIR))

import yt_extras  # noqa: E402

SPEC = importlib.util.spec_from_file_location("yt", PORTS_DIR / "youtube_fetch.py")
yt = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(yt)


import ai_chat


class YouTubeTest(unittest.TestCase):
    @patch.object(yt, "public_server_available", return_value=True)
    def test_first_valid_catalog(self, _available):
        rows = [{"id": "Abcdefg-123", "title": "Demo"}]
        with patch.object(yt, "api", return_value={"tracks": rows}):
            self.assertEqual(yt._first_catalog("home", lambda: self.fail("extra request")), rows)
        with patch.object(yt, "api", return_value={"tracks": [{"id": "bad"}]}):
            self.assertEqual(yt._first_catalog("home", lambda: rows), rows)
        release = threading.Event()
        def slow(*args, **kwargs):
            release.wait(2)
            return {"tracks": [{"id": "Abcdefg-456"}]}
        try:
            with patch.object(yt, "api", side_effect=slow):
                self.assertEqual(yt._first_catalog("search", lambda: rows, grace=0.01), rows)
        finally:
            release.set()

    def test_reuse_selected_pair(self):
        audio = dict(url="https://example.org/a", acodec="mp4a.40.2", vcodec="none")
        video = dict(url="https://example.org/v", vcodec="avc1.42", acodec="none", height=360)
        item = dict(requested_formats=[video, audio], duration=180)
        with patch.object(yt, "resolve_innertube_stream", return_value=None), \
                patch.object(yt, "ytdlp", return_value=[item]) as helper, \
                patch.object(yt, "_load_stream_cache", return_value=None), \
                patch.object(yt, "_save_stream_cache"), patch.object(yt, "diagnostic"), \
                patch.object(yt, "serve_media", return_value=0) as relay, \
                patch.object(yt_extras, "get_resume_ms", return_value=0), \
                patch.object(yt_extras, "load_prefs", return_value=dict(yt_extras.DEFAULT_PREFS)):
            self.assertEqual(yt.resolve_stream("Abcdefg-123", "video", "out"), 0)
            helper.assert_called_once()
            self.assertEqual(relay.call_args.args[4], audio)

    @patch.object(ai_chat, "load_code", return_value="mock-device")
    def test_ai_search_only_sends_query_and_kind(self, _code):
        with patch.object(yt.urllib.request, "build_opener") as opener, patch.object(yt, "search", return_value=0) as search:
            response = opener.return_value.open.return_value.__enter__.return_value
            response.read.return_value = b'{"query":"lofi instrumental study"}'
            self.assertEqual(yt.ai_search("musica para estudar", "music", "out"), 0)
            request = opener.return_value.open.call_args.args[0]
            self.assertEqual(yt.urllib.parse.parse_qs(request.data.decode()),
                             {"q": ["musica para estudar"], "kind": ["music"]})
            self.assertEqual(request.get_header("Authorization"), "Bearer mock-device")
            self.assertEqual(request.full_url, ai_chat.ORIGIN + "search")
            search.assert_called_once_with("lofi instrumental study", "music", "out")

    @patch.object(ai_chat, "load_code", return_value="mock-device")
    def test_ai_search_fallback(self, _code):
        with patch.object(yt.urllib.request, "build_opener") as opener, patch.object(yt, "search", return_value=0) as search:
            response = opener.return_value.open.return_value.__enter__.return_value
            response.read.return_value = b'{"query":"https://example.org"}'
            self.assertEqual(yt.ai_search("natureza", "video", "out"), 9)
            search.assert_called_with("natureza", "video", "out")
            opener.return_value.open.side_effect = TimeoutError()
            self.assertEqual(yt.ai_search("chuva", "music", "out"), 9)
            search.assert_called_with("chuva", "music", "out")
            search.return_value = 1
            self.assertEqual(yt.ai_search("chuva", "music", "out"), 1)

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

    def test_slow_resolver_tries_pyz_with_remaining_budget(self):
        with patch.object(yt.sys, "version_info", (3, 11)), patch.object(yt.Path, "is_file", return_value=True), \
                patch.object(yt.os, "access", return_value=True), patch.object(yt, "diagnostic") as log, \
                patch.object(yt.subprocess, "run") as run:
            run.side_effect = [yt.subprocess.TimeoutExpired("arm", 60),
                               yt.subprocess.CompletedProcess([], 0, stdout='{"id":"test"}')]
            self.assertEqual(yt.ytdlp("--no-playlist"), [{"id": "test"}])
            self.assertEqual([c.kwargs["timeout"] for c in run.call_args_list], [None, None])
            self.assertTrue(run.call_args_list[0].args[0][0].endswith("yt-dlp"))
            log.assert_any_call("TIMEOUT", 0)
            log.assert_any_call("ARM")
            log.assert_any_call("PYZ")
            run.side_effect = [yt.subprocess.TimeoutExpired("arm", 60),
                               yt.subprocess.TimeoutExpired("pyz", 60)]
            with self.assertRaises(yt.subprocess.TimeoutExpired):
                yt.ytdlp("--no-playlist")
            log.assert_called_with("TIMEOUT", 0)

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

    def test_metadata_selects_supported_tracks(self):
        audio = dict(url="https://example.org/a", acodec="mp4a.40.2", vcodec="none")
        video = dict(url="https://example.org/v", vcodec="avc1.42", acodec="none", height=480)
        mux = dict(video, url="https://example.org/m", height=360, acodec="mp4a")
        formats = [audio, video, mux, dict(video, height=720), dict(video, fps=60),
                   dict(video, vcodec="av01"), dict(video, has_drm=True)]
        self.assertEqual(yt_extras.select_streams(formats, "music", "auto"), [audio])
        self.assertEqual(yt_extras.select_streams(formats, "video", "360"), [mux])
        low = dict(video, height=144)
        self.assertEqual(yt_extras.select_streams(formats + [low], "video", "auto"), [low, audio])
        self.assertEqual(yt_extras.select_streams(formats + [low], "video", "480"), [video, audio])
        self.assertEqual(yt_extras.select_streams([low, mux], "video", "auto"), [mux])
        self.assertEqual(yt_extras.select_streams(formats, "video", "auto"), [mux])
        with patch.object(yt, "resolve_innertube_stream", return_value=None), \
                patch.object(yt, "_load_stream_cache", return_value=None), \
                patch.object(yt, "_save_stream_cache"), \
                patch.object(yt, "ytdlp", return_value=[dict(formats=formats, duration=180)]) as helper, \
                patch.object(yt, "serve_media", return_value=0) as relay, patch.object(yt, "diagnostic"), \
                patch.object(yt_extras, "get_resume_ms", return_value=21000), \
                patch.object(yt_extras, "load_prefs", return_value=dict(yt_extras.DEFAULT_PREFS, autoplay="false")):
            self.assertEqual(yt.resolve_stream("Abcdefg-123", "video", "out"), 0)
            self.assertIn("--dump-single-json", helper.call_args.args)
            relay.assert_called_once_with(mux["url"], {}, "out", 180, None, 21000, 0, False)

    def test_innertube_fast_resolver_and_fallback(self):
        payload = {
            "playabilityStatus": {"status": "OK"},
            "videoDetails": {"lengthSeconds": "215"},
            "streamingData": {
                "formats": [
                    {
                        "url": "https://rr1---sn.googlevideo.com/videoplayback?itag=18",
                        "mimeType": 'video/mp4; codecs="avc1.42001E, mp4a.40.2"',
                        "height": 360,
                        "fps": 30,
                        "bitrate": 500000,
                    },
                    {
                        "signatureCipher": "s=abc&url=https://rr1---sn.googlevideo.com/videoplayback",
                        "mimeType": 'video/mp4; codecs="avc1.42001E, mp4a.40.2"',
                        "height": 360,
                    },
                    {
                        "url": "https://rr1---sn.googlevideo.com/drm",
                        "mimeType": 'video/mp4; codecs="avc1.42001E, mp4a.40.2"',
                        "height": 360,
                        "drmFamilies": ["WIDEVINE"],
                    },
                ],
                "adaptiveFormats": [
                    {
                        "url": "https://rr1---sn.googlevideo.com/audioplayback?itag=140",
                        "mimeType": 'audio/mp4; codecs="mp4a.40.2"',
                        "bitrate": 128000,
                        "audioTrack": {"audioIsDefault": True},
                    }
                ],
            },
        }

        class FakeResp:
            def __init__(self, body):
                self._body = body
            def __enter__(self): return self
            def __exit__(self, *args): pass
            def read(self, _n): return self._body

        with patch.object(yt.urllib.request, "urlopen", return_value=FakeResp(json.dumps(payload).encode("utf-8"))), \
                patch.object(yt, "_load_stream_cache", return_value=None), \
                patch.object(yt, "_save_stream_cache") as save_cache, \
                patch.object(yt, "ytdlp") as helper, \
                patch.object(yt, "diagnostic") as log, \
                patch.object(yt, "serve_media", return_value=0) as relay, \
                patch.object(yt_extras, "get_resume_ms", return_value=0), \
                patch.object(yt_extras, "load_prefs", return_value=dict(yt_extras.DEFAULT_PREFS)):
            self.assertEqual(yt.resolve_stream("Abcdefg-123", "video", "out"), 0)
            helper.assert_not_called()
            save_cache.assert_called_once()
            self.assertIn("itag=18", relay.call_args.args[0])
            self.assertIsNone(relay.call_args.args[4])
            self.assertTrue(any(c.args[0] == "INNERTUBE_MS" for c in log.call_args_list))

        unplayable = json.dumps({"playabilityStatus": {"status": "LOGIN_REQUIRED"}}).encode("utf-8")
        with patch.object(yt.urllib.request, "urlopen", return_value=FakeResp(unplayable)):
            self.assertIsNone(yt.resolve_innertube_stream("Abcdefg-123", "video", "auto"))

        with patch.object(yt.urllib.request, "urlopen", side_effect=OSError("offline")):
            self.assertIsNone(yt.resolve_innertube_stream("Abcdefg-123", "video", "auto"))

    def test_console_menu(self):
        with tempfile.TemporaryDirectory() as folder:
            old = os.getcwd()
            os.chdir(folder)
            try:
                src, dst = ".youtube-video.tsv", "actions"
                vid, cid = "Abcdefg-123", "UC1234567890123456789012"
                yt.save_tracks([dict(id=vid, title="Vídeo", artist="Canal", channel_id=cid)], src)
                for key in ("menu", "fav", "sub", "quality", "block"):
                    self.assertEqual(yt.local_menu(key, vid, src, dst), 0)
                self.assertEqual(yt_extras.load_favorites()[0]["id"], vid)
                self.assertEqual(yt_extras.load_subs()[0]["id"], cid)
                self.assertEqual(yt_extras.load_prefs()["quality"], "360")
                self.assertEqual(Path(src).read_text(), "")
                yt.local_menu("unblock", "canal", src, dst)
                self.assertEqual(yt_extras.load_blocked(), [])
            finally:
                os.chdir(old)

    def test_resolver(self):
        with tempfile.TemporaryDirectory() as tmp:
            old_cwd = os.getcwd()
            os.chdir(tmp)
            try:
                yt_extras.save_prefs({"quality": "360"})
                with patch.object(yt, "resolve_innertube_stream", return_value=None), \
                        patch.object(yt, "ytdlp") as helper, patch.object(yt, "serve_media", return_value=0):
                    helper.return_value = [json.loads('{"url":"https://example.test/audio"}')]
                    self.assertEqual(yt.resolve_stream("bad", "music", "out"), 1)
                    helper.assert_not_called()
                    for mode in ("music", "video"):
                        self.assertEqual(yt.resolve_stream("Abcdefg-123", mode, "out"), 0)
                        fmt = helper.call_args.args[3]
                        self.assertIn("height<=360", fmt)
                        self.assertIn("best[protocol=https]", fmt)
                        self.assertEqual(fmt.startswith("bestaudio"), mode == "music")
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
                self.assertEqual(prefs["sponsorblock"], "false")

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
