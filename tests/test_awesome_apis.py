#!/usr/bin/env python3
"""Unit tests for ports/kplayer/awesome_apis.py."""
from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "ports" / "kplayer"))

import awesome_apis  # noqa: E402


class AwesomeApisTests(unittest.TestCase):
    def test_lastfm_cache_and_missing_key(self):
        data = {"similarartists": {"artist": [
            {"name": "Banda X"}, {"name": "Outra", "match": "0.83"},
            {"name": "outra"}, {"name": "Terceira", "match": "invalid"}]}}
        with tempfile.TemporaryDirectory() as td, patch.object(awesome_apis, "CACHE_DIR", Path(td)), \
             patch.dict(awesome_apis.os.environ, {"LASTFM_API_KEY": ""}), \
             patch.object(awesome_apis, "_http_json", return_value=data) as fetch:
            tsv = Path(td) / "result.tsv"
            code, result = awesome_apis.run_query("lastfm", "Banda X")
            self.assertEqual(code, 1)
            self.assertIn("LASTFM_API_KEY", result["error"])
            fetch.assert_not_called()
            with patch.dict(awesome_apis.os.environ, {"LASTFM_API_KEY": "fake-test-value"}):
                code, result = awesome_apis.run_query("lastfm", "Banda X", tsv_path=str(tsv))
                self.assertEqual(code, 0)
                self.assertIn("artist=Banda+X", fetch.call_args.args[0])
                self.assertEqual([i["badge"] for i in result["items"]], ["83%", ""])
                self.assertIn("Outra\tSemelhante a Banda X\t83%", tsv.read_text(encoding="utf8"))
                fetch.side_effect = OSError("fake-test-value")
                code, failure = awesome_apis.run_query("lastfm", "Outra")
                self.assertEqual(code, 1)
                self.assertNotIn("fake-test-value", str(failure))
            self.assertEqual(awesome_apis.run_query("lastfm", "Banda X")[1]["source"], "cache")
            self.assertEqual(awesome_apis.run_query("lastfm", "Banda X", refresh=True)[0], 2)
            for file in Path(td).iterdir():
                self.assertNotIn("fake-test-value", file.read_text(encoding="utf8"))

    def test_deezer_tvmaze_anilist_strip_html_and_validate_urls(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            cdir = Path(td)
            tsv = cdir / "current.tsv"
            with patch.object(awesome_apis, "CACHE_DIR", cdir):
                with patch.object(awesome_apis, "_http_json", return_value={
                    "data": [{
                        "id": 1,
                        "title": "Yellow",
                        "duration": 269,
                        "preview": "https://cdns-preview.dzcdn.net/test.mp3",
                        "link": "javascript:alert(1)",
                        "artist": {"name": "Coldplay"},
                        "album": {"title": "Parachutes", "cover_medium": "https://cdn-images.dzcdn.net/a.jpg"},
                    }]
                }):
                    code, res = awesome_apis.run_query("deezer", "coldplay", tsv_path=str(tsv))
                self.assertEqual(code, 0)
                self.assertEqual(res["items"][0]["badge"], "4:29")
                self.assertEqual(res["items"][0]["url"], "")  # Reject unsafe URL
                self.assertTrue(tsv.is_file())
                self.assertIn("#DISCOVER\tdeezer\tonline\t1", tsv.read_text(encoding="utf-8"))

                # Cache hit makes zero HTTP calls
                with patch.object(awesome_apis, "_http_json") as http_mock:
                    code2, res2 = awesome_apis.run_query("deezer", "coldplay")
                    http_mock.assert_not_called()
                self.assertEqual(code2, 0)
                self.assertEqual(res2["source"], "cache")

                # Network failure on forced refresh falls back to offline cache (exit code 2)
                with patch.object(awesome_apis, "_http_json", side_effect=OSError("offline")), \
                     patch("sys.stderr"):
                    code3, res3 = awesome_apis.run_query("deezer", "coldplay", refresh=True)
                self.assertEqual(code3, 2)
                self.assertTrue(res3["offlineFallback"])

                # TVmaze HTML stripping
                with patch.object(awesome_apis, "_http_json", return_value=[{
                    "show": {
                        "id": 17861,
                        "name": "Dark",
                        "genres": ["Drama", "Sci-Fi"],
                        "premiered": "2017-12-01",
                        "status": "Ended",
                        "rating": {"average": 8.8},
                        "summary": "<p>A <b>missing</b> child &amp; secrets.</p>",
                        "image": {"medium": "https://static.tvmaze.com/dark.jpg"},
                    }
                }]):
                    code4, res4 = awesome_apis.run_query("tvmaze", "dark")
                self.assertEqual(code4, 0)
                self.assertEqual(res4["items"][0]["desc"], "A missing child & secrets.")
                self.assertEqual(res4["items"][0]["badge"], "★ 8.8")

                # AniList GraphQL response
                with patch.object(awesome_apis, "_http_json", return_value={
                    "data": {"Page": {"media": [{
                        "id": 100,
                        "title": {"english": "Test Anime", "romaji": "Test"},
                        "averageScore": 84,
                        "episodes": 12,
                        "seasonYear": 2025,
                        "genres": ["Action"],
                        "description": "<i>Fast</i> paced.",
                        "coverImage": {"medium": "https://s4.anilist.co/cover.jpg"},
                        "siteUrl": "https://anilist.co/anime/100",
                    }]}}
                }):
                    code5, res5 = awesome_apis.run_query("anilist", "")
                self.assertEqual(code5, 0)
                self.assertEqual(res5["items"][0]["badge"], "84%")
                self.assertEqual(res5["items"][0]["desc"], "Fast paced.")

    def test_openf1_games_wiki_and_currency_fallback(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            with patch.object(awesome_apis, "CACHE_DIR", Path(td)):
                with patch.object(awesome_apis, "_http_json", return_value=[{
                    "session_key": 9693,
                    "circuit_short_name": "Interlagos",
                    "country_name": "Brazil",
                    "location": "São Paulo",
                    "date_start": "2025-11-09T17:00:00+00:00",
                }]):
                    code, res = awesome_apis.run_query("openf1", "2025")
                self.assertEqual(code, 0)
                self.assertEqual(res["items"][0]["title"], "GP Brazil")

                with patch.object(awesome_apis, "_http_json", return_value=[{
                    "id": 1,
                    "title": "Free Indie",
                    "worth": "$19.99",
                    "platforms": "PC",
                    "description": "<p>Claim now!</p>",
                    "thumbnail": "https://www.gamerpower.com/a.jpg",
                }]):
                    code2, res2 = awesome_apis.run_query("games", "giveaways")
                self.assertEqual(code2, 0)
                self.assertEqual(res2["items"][0]["badge"], "$19.99 → 0")

                with patch.object(awesome_apis, "_http_json", return_value={
                    "title": "Brasil",
                    "pageid": 1,
                    "description": "país na América do Sul",
                    "extract": "Brasil é o maior país da América do Sul.",
                }):
                    code3, res3 = awesome_apis.run_query("wiki", "Brasil")
                self.assertEqual(code3, 0)
                self.assertEqual(res3["items"][0]["badge"], "WIKI PT")

                # Currency falls back to CDN when Frankfurter raises
                with patch.object(awesome_apis, "_http_json", side_effect=[
                    OSError("frankfurter down"),
                    {"date": "2026-12-27", "usd": {"brl": 5.65, "eur": 0.93, "ars": 1000.0}},
                ]):
                    code4, res4 = awesome_apis.run_query("currency", "USD")
                self.assertEqual(code4, 0)
                self.assertIn("BRL", res4["rates"])
                self.assertIn("ARS", res4["rates"])


if __name__ == "__main__":
    unittest.main()
