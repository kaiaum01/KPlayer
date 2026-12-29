#!/usr/bin/env python3
"""Unit tests for ports/kplayer/awesome_apis.py."""
from __future__ import annotations

import io
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from urllib.parse import parse_qs, urlsplit

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "ports" / "kplayer"))

import awesome_apis  # noqa: E402
import iptv_fetch  # noqa: E402


class AwesomeApisTests(unittest.TestCase):
    def test_banner_shares_cache_but_keeps_explore_list_and_private_data_separate(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(awesome_apis, "CACHE_DIR", Path(folder)):
            banner = Path(folder) / "banner.tsv"
            current = Path(folder) / "current.tsv"
            current.write_text("open tab")
            result = {"items": [{"title": "Café\tAzul", "subtitle": "Demo\nlive", "badge": "2:05",
                                 "previewUrl": "private", "desc": "hidden"}]}
            with patch.object(awesome_apis, "_fetch_deezer", return_value=result) as fetch:
                for _ in range(2):
                    self.assertEqual(awesome_apis.banner_query("deezer", "", "pt-BR", banner), 0)
                fetch.assert_called_once()
            self.assertEqual(banner.read_text(encoding="utf-8"), "deezer\tCafé Azul\t2:05 · Demo live\n")
            self.assertEqual(current.read_text(), "open tab")
            with patch.object(awesome_apis, "run_query") as run:
                for kind in ("trakt", "lastfm", "tmdb"):
                    self.assertEqual(awesome_apis.banner_query(kind, "", "pt-BR", banner), 1)
                run.assert_not_called()

    def test_banner_refreshes_expired_rates_and_flags_offline_fallback(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(awesome_apis, "CACHE_DIR", Path(folder)):
            banner = Path(folder) / "banner.tsv"
            cache = awesome_apis._cache_path("currency", "USD")
            with patch.object(awesome_apis.time, "time", return_value=100):
                awesome_apis._write_cache(cache, {"items": [{"title": "USD → BRL", "badge": "2026-05-01"}]})
            with patch.object(awesome_apis, "_fetch_currency", side_effect=OSError("offline")) as fetch:
                self.assertEqual(awesome_apis.banner_query("currency", "USD", "pt-BR", banner), 2)
                fetch.assert_called_once()
            self.assertIn("USD → BRL\t2026-05-01", banner.read_text(encoding="utf-8"))

    def test_banner_selects_nearest_upcoming_race(self):
        with tempfile.TemporaryDirectory() as folder:
            banner = Path(folder) / "banner.tsv"
            data = {"items": [{"title": "Final", "badge": "2099-10-01"},
                              {"title": "Next", "badge": "2099-05-01"},
                              {"title": "Past", "badge": "2000-01-01"}]}
            with patch.object(awesome_apis, "run_query", return_value=(0, data)):
                self.assertEqual(awesome_apis.banner_query("openf1", "", "pt-BR", banner), 0)
            self.assertIn("Next", banner.read_text())

    def test_music_picks_merge_similar_tracks_without_duplicates_or_audio_urls(self):
        response = {"similartracks": {"track": [
            {"name": "Atual", "artist": {"name": "Banda"}},
            {"name": "Outra", "artist": {"name": "Vizinha"}}]}}
        deezer = {"items": [{"title": "outra", "subtitle": "vizinha"},
                            {"title": "Nova", "subtitle": "Banda", "previewUrl": "unused"}]}
        with patch.dict(os.environ, {"LASTFM_API_KEY": "mock"}), \
             patch.object(awesome_apis, "_http_json", return_value=response) as fetch, \
             patch.object(awesome_apis, "_fetch_deezer", return_value=deezer):
            mix = awesome_apis._fetch_music_mix("Banda\tAtual")
            self.assertIn("method=track.getsimilar", fetch.call_args.args[0])
            self.assertEqual([r["title"] for r in mix["items"]], ["Outra", "Nova"])
            self.assertNotIn("previewUrl", str(mix))
            fetch.side_effect = OSError("offline")
            self.assertEqual(awesome_apis._fetch_music_mix("Banda\tAtual")["items"][0]["badge"], "Deezer")

    def test_cinema_uses_user_movies_when_highlights_unavailable(self):
        with patch.object(iptv_fetch, "load_saimo_destaques", side_effect=OSError("522")), \
             patch.object(iptv_fetch, "load_user_entries", return_value=[
                 {"name": "Filme", "url": "https://example.invalid/movie.mp4"},
                 {"name": "Notícias", "url": "https://example.invalid/live.m3u8"}]):
            items = awesome_apis._fetch_cinema(False)["items"]
            self.assertEqual([x["title"] for x in items], ["Filme"])
            self.assertNotIn("url", items[0])

    def test_catalog_combines_sources_partial_results_and_series(self):
        movie = ("A Cidade", "https://example.invalid/movie", "PT")
        with tempfile.TemporaryDirectory() as tmp, \
             patch.object(iptv_fetch, "load_saimo_indice", return_value=({}, [("A", 1, 0), ("C", 0, 1)])), \
             patch.object(iptv_fetch, "load_saimo_categorias", return_value=[("f", "A Cidade", ["drama"])]), \
             patch.object(iptv_fetch, "load_saimo_destaques", return_value=[]), \
             patch.object(iptv_fetch, "load_movie_letter_file", return_value=[movie]), \
             patch.object(iptv_fetch, "load_series_letter_file", return_value=[("Cidade", "2020", "abc", 3)]), \
             patch.object(iptv_fetch, "load_canais_entries", side_effect=OSError("offline")), \
             patch.object(iptv_fetch, "load_iptv_org_index", return_value=[
                 {"name": "Cidade TV", "url": "https://example.invalid/tv"}]), \
             patch.object(iptv_fetch, "load_user_entries", return_value=[
                 {"name": "A Cidade", "url": movie[1]}, {"name": "Outro", "url": "https://example.invalid/no"}]), \
             patch.object(iptv_fetch, "load_adult_items") as locked:
            path = Path(tmp) / "catalog.m3u8"
            self.assertTrue(iptv_fetch.cmd_list("filmes", "catalog:CÍDADE", path))
            playlist = path.read_text(encoding="utf8")
            self.assertIn("#KPLAYER-PARTIAL", playlist)
            self.assertEqual(playlist.count(movie[1]), 1)
            self.assertIn("series:C:abc:", playlist)
            self.assertIn("Cidade TV", playlist)
            self.assertNotIn("Outro", playlist)
            self.assertTrue(iptv_fetch.cmd_list("filmes", "title:A Cidade (2020)", path))
            self.assertIn(movie[1], path.read_text(encoding="utf8"))
            locked.assert_not_called()

    def test_cinema_uses_title_and_year_and_reopens_offline(self):
        movie = {"title": "Um Filme", "release_date": "2020-05-01", "vote_average": 8.1,
                 "vote_count": 40, "overview": "Resumo", "poster_path": "/abc.jpg"}
        with tempfile.TemporaryDirectory() as td, patch.object(awesome_apis, "CACHE_DIR", Path(td)), \
             patch.dict(os.environ, {"TMDB_API_KEY": "example-key"}), \
             patch.object(awesome_apis, "_http_json", return_value={"results": [movie]}) as fetch, \
             patch.object(awesome_apis, "build_opener") as opener:
            opener.return_value.open.return_value = io.BytesIO(b"\xff\xd8\xff" + bytes(20))
            filename = "Um.Filme.(2020).1080p.mkv"
            tsv = Path(td) / "current.tsv"
            code, result = awesome_apis.run_query("tmdb", filename, tsv_path=str(tsv))
            self.assertEqual(code, 0)
            params = parse_qs(urlsplit(fetch.call_args.args[0]).query)
            self.assertEqual(params["query"], ["Um Filme"])
            self.assertEqual(params["primary_release_year"], ["2020"])
            self.assertEqual(params["language"], ["pt-BR"])
            item = result["items"][0]
            self.assertTrue((Path(td) / (item["poster"] + ".img")).is_file())
            self.assertIn("Um Filme\t2020\t8.1/10\tResumo", tsv.read_text(encoding="utf8"))
            os.environ["TMDB_API_KEY"] = ""
            self.assertEqual(awesome_apis.run_query("tmdb", filename)[1]["source"], "cache")
            self.assertEqual(awesome_apis.run_query("tmdb", filename, refresh=True)[0], 2)
            self.assertEqual(fetch.call_count, 1)
            self.assertNotIn("example-key", str(result))

    def test_trakt_read_only_no_disk_cache(self):
        rows = [{"movie": {"title": "Filme", "year": 2021}, "watched_at": "2026-01-01T00:00:00Z"},
                {"show": {"title": "Série"}, "episode": {"season": 2, "number": 4, "title": "Fim"}}]
        with tempfile.TemporaryDirectory() as td, patch.object(awesome_apis, "CACHE_DIR", Path(td)), \
             patch.dict(os.environ, {"TRAKT_CLIENT_ID": "test-id", "TRAKT_ACCESS_TOKEN": "test-token"}), \
             patch.object(awesome_apis, "_http_json", return_value=rows) as fetch:
            code, result = awesome_apis.run_query("trakt")
            self.assertEqual(code, 0)
            self.assertEqual(result["items"][1]["desc"], "T2 E4 • Fim")
            self.assertEqual(fetch.call_args.args, ("https://api.trakt.tv/sync/history?limit=24",))
            self.assertEqual(fetch.call_args.kwargs["credentials"]["Authorization"], "Bearer test-token")
            self.assertNotIn("test-token", str(result))
            self.assertEqual(awesome_apis.run_query("trakt", tsv_path=str(Path(td) / "current.tsv"))[0], 1)
            if Path("/proc/self/fd").is_dir():
                with tempfile.TemporaryFile() as stream:
                    code, _ = awesome_apis.run_query("trakt", tsv_path=f"/proc/self/fd/{stream.fileno()}")
                    self.assertEqual(code, 0)
                    stream.seek(0)
                    self.assertIn(b"Filme\t2026-01-01", stream.read())
            os.environ["TRAKT_ACCESS_TOKEN"] = ""
            fetch.reset_mock()
            self.assertEqual(awesome_apis.run_query("trakt")[0], 1)
            fetch.assert_not_called()
            self.assertEqual(list(Path(td).iterdir()), [])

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
