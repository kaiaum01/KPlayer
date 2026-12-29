import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from urllib.parse import unquote

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ports/kplayer"))
import iptv_fetch as iptv


class SaimoGuideTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.out = self.root / "result"
        for key, value in (("SAIMO_PRIVATE", self.root / ".private.m3u"),
                           ("USER_DIR", self.root),
                           ("USER_PLAYLISTS_FILE", self.root / "playlists.txt")):
            change = patch.object(iptv, key, value)
            change.start()
            self.addCleanup(change.stop)

    def guide(self, source="saimo"):
        self.assertTrue(iptv.cmd_categories(source, self.out))
        return {key: int(count) for key, _, count in
                (line.split("\t") for line in self.out.read_text(encoding="utf8").splitlines())}

    def items(self, key):
        self.assertTrue(iptv.cmd_list("saimo", key, self.out))
        return iptv.parse_m3u_entries(self.out.read_text(encoding="utf8"))

    def test_offline_guide(self):
        with patch.object(iptv, "fetch_text_cached") as fetch:
            guide = self.guide()
            self.assertEqual(guide["br:local"], 355)
            groups = [key for key in guide if key.startswith("br:local:")]
            self.assertEqual(len(groups), 25)
            urls = {row["url"] for row in self.items("br:local")}
            self.assertEqual(len(urls), 355)
            self.assertFalse(any("token=" in unquote(url).lower() for url in urls))
            for key in groups:
                items = self.items(key)
                self.assertEqual(len(items), guide[key], key)
                self.assertTrue(all(row["url"] in urls for row in items))
            fetch.assert_not_called()

    def test_separate_providers(self):
        with patch.object(iptv, "load_iptv_org_by_language", return_value=({}, [])), \
             patch.object(iptv, "load_iptv_org_br", return_value=[]), \
             patch.object(iptv, "load_canais_entries") as saimo:
            org = self.guide("org")
            self.assertIn("org:all", org)
            self.assertFalse(any(key.startswith(("br:", "grp:")) for key in org))
            saimo.assert_not_called()

    def test_commas_in_attributes_and_titles(self):
        row, = iptv.parse_m3u_entries(
            '#EXTINF:-1 user-agent="A, B" group-title="Filmes",Filme, parte 2\nhttps://example.org/a')
        self.assertEqual(row["name"], "Filme, parte 2")
        self.assertEqual(row["group"], "Filmes")

    def test_remote_fallback(self):
        with patch.object(iptv, "fetch_text_cached", side_effect=OSError) as fetch:
            self.assertEqual(len(self.items("br:saimo")), 355)
            self.assertEqual(fetch.call_count, 3)

    def test_local_vod(self):
        (self.root / "Filmes e Series.txt").write_text("https://example.org/manifest.json")
        self.assertNotIn("br:vod:filmes", self.guide())
        (self.root / "Filmes e Series.m3u").write_text(
            '#EXTM3U\n#EXTINF:-1 group-title="Filmes e Series",A\nhttps://example.org/a.mp4\n'
            '#EXTINF:-1,B S01E02\nhttps://example.org/b.mp4\n'
            '#EXTINF:-1 group-title="Séries",C\nhttps://example.org/c.mp4\n'
            '#EXTINF:-1,D\nhttps://example.org/c.mp4\n'
            '#EXTINF:-1,E\nhttps://example.org/manifest.json\n'
            '#EXTINF:-1,F\nhttp://localhost/video\n', encoding="utf8")
        guide = self.guide()
        self.assertEqual(guide["br:vod:filmes"], 1)
        self.assertEqual(guide["br:vod:series"], 2)
        self.assertEqual([i["name"] for i in self.items("br:vod:series")], ["B S01E02", "C"])
