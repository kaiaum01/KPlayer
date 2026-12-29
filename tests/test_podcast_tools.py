import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from xml.etree import ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ports/kplayer"))
import podcast_tools as pc
import ai_chat


class PodcastToolsTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        change = patch.object(pc, "DATA", self.root)
        change.start()
        self.addCleanup(change.stop)
        self.show = pc.catalog()[2]
        self.url = "https://example.org/sample.mp3"
        self.key = pc.media.feed_key(self.url)
        self.episode = ["Demo", self.url, self.key]
        pc.save("feeds", [self.show])

    def test_opml_merge_nested_and_reject_unsafe(self):
        pc.exchange_opml(True)
        path = self.root / "programas.opml"
        self.assertEqual(ET.parse(path).find(".//outline").get("xmlUrl"), self.show[1])
        path.write_text('<opml><body><outline><outline text="B" xmlUrl="https://example.org/b"/>'
                        '<outline xmlUrl="http://127.0.0.1/test"/></outline></body></opml>')
        pc.exchange_opml(False)
        pc.exchange_opml(False)
        self.assertEqual(len(pc.rows("feeds")), 2)
        path.write_text("<!DOCTYPE opml><opml/>")
        with self.assertRaises(ET.ParseError):
            pc.exchange_opml(False)

    def test_charts_and_suggestions(self):
        pc.save("feed-" + self.show[2], [self.episode])
        (self.root / ("time-" + self.key)).write_text("3900000")
        pc.run("stats", "")
        panel = (self.root / ".panel").read_text(encoding="utf-8")
        self.assertIn("1 h 5 min", panel)
        self.assertIn(self.show[0], panel)
        self.assertEqual(pc.suggestions()[0][3], self.show[3])
        self.assertNotEqual(pc.suggestions()[0][0], self.show[0])
        self.assertEqual(pc.run("genre-0", ""), 200)
        self.assertTrue(pc.rows("suggested"))
        self.assertEqual(set(x[3] for x in pc.catalog()), set(pc.GENRES))

    def test_cleanup_requires_all_conditions(self):
        pc.save("downloads", [self.episode])
        folder = self.root / "episodes"
        folder.mkdir()
        audio = folder / (self.key + ".mp3")
        audio.write_bytes(b"test")
        pos = self.root / ("pos-" + self.key)
        pos.write_text("-1")
        pc.cleanup(self.key)
        self.assertTrue(audio.exists())
        (self.root / ".cleanup").touch()
        pos.write_text("75000")
        pc.cleanup(self.key)
        self.assertTrue(audio.exists())
        pos.write_text("-1")
        other = folder / "unrelated.mp3"
        other.touch()
        pc.cleanup(self.key)
        self.assertFalse(audio.exists())
        self.assertTrue(other.exists())
        self.assertFalse(pc.rows("downloads"))

    def test_sync_newest_valid_position(self):
        pc.save("recent", [self.episode])
        pos = self.root / ("pos-" + self.key)
        pos.write_text("24000")
        pc.sync(True)
        path = self.root / "kplayer-podcasts.json"
        entry = json.loads(path.read_text())["episodes"][0]
        self.assertEqual(entry["ms"], 24000)
        entry.update(ms=35000, updated=entry["updated"] - 1000)
        path.write_text(json.dumps(dict(version=1, episodes=[entry])))
        pc.sync(False)
        self.assertEqual(pos.read_text(), "24000")
        entry["updated"] += 2000
        path.write_text(json.dumps(dict(version=1, episodes=[entry, dict(entry, url="file:///bad")])))
        pc.sync(False)
        self.assertEqual(pos.read_text(), "35000")
        self.assertEqual(pc.rows("recent"), [self.episode])

    def test_feed_notification_once(self):
        xml = b'<rss><channel><title>Demo</title><item><title>New</title><enclosure url="https://example.org/sample.mp3" type="audio/mpeg"/></item></channel></rss>'
        with patch.object(pc.media, "http") as http:
            response = http.return_value.__enter__.return_value
            response.read.return_value = xml
            response.geturl.return_value = self.show[1]
            self.assertEqual(pc.refresh(True), 1)
            self.assertEqual(pc.refresh(True), 0)
            self.assertEqual(http.call_count, 1)
            self.assertEqual(pc.refresh(False), 0)
            self.assertEqual(pc.rows("new")[0][2], self.key)

    def test_transcript_and_explicit_summary(self):
        pc.save("feed-" + self.show[2], [self.episode])
        xml = b'<rss><channel><item><enclosure url="https://example.org/sample.mp3"/><transcript type="text/plain" url="/text"/></item></channel></rss>'
        with patch.object(pc.media, "read_http", side_effect=[(xml, self.show[1]), (b"Hello", "")]), \
             patch.object(ai_chat, "load_code", return_value=""), \
             patch.object(ai_chat, "request", return_value={"answer":"Resumo"}) as send:
            pc.run("read", self.key)
            send.assert_not_called()
            pc.run("summary", self.key)
            send.assert_called_once()
            self.assertIn(b"Hello", send.call_args.args[1])
            self.assertNotIn(self.url.encode(), send.call_args.args[1])
            self.assertEqual(pc.episode_text(self.key), "Hello")

    def test_local_transcription_uses_download_and_no_network(self):
        (self.root / "episodes").mkdir()
        audio = self.root / "episodes" / (self.key + ".mp3")
        audio.write_bytes(b"fixture")
        calls = []

        def simulate(args, **kwargs):
            calls.append(args)
            self.assertTrue(kwargs["check"])
            if args[0] == "ffmpeg":
                self.assertIn(str(audio), args)
                Path(args[-1]).write_bytes(b"pcm")
            else:
                self.assertEqual(args[0], "whisper-cli")
                Path(args[-1] + ".txt").write_text("Transcrito")

        with patch.object(pc.shutil, "which", side_effect=lambda name: name), \
                patch.object(pc, "MODEL", audio), patch.object(pc.subprocess, "run", side_effect=simulate), \
                patch.object(pc.media, "read_http") as network, patch.object(ai_chat, "request") as ai:
            pc.run("local", self.key)
            self.assertEqual(len(calls), 2)
            self.assertEqual(pc.episode_text(self.key), "Transcrito")
            network.assert_not_called()
            ai.assert_not_called()
