import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("football_fetch", Path(__file__).resolve().parents[1] / "ports/kplayer/football_fetch.py")
football = importlib.util.module_from_spec(spec)
spec.loader.exec_module(football)

class FootballTests(unittest.TestCase):
    def test_score_and_text(self):
        data = {"status": "ok", "data": [{"league": {"name": "Liga"}, "home_team": {"name": "São Paulo"}, "away_team": {"name": "Santos"}, "home_score": 0, "away_score": 2, "live_time": "45'"}]}
        self.assertEqual(football.convert(data), "Liga\tSão Paulo\t0 - 2\tSantos\t45'\n")

    def test_previous_result(self):
        game = {"homeTeamId": "1", "awayTeamId": "2", "homeTeamScore": 0,
                "awayTeamScore": 3, "gameResult": "W", "opponent": {"displayName": "Santos"}}
        events = [dict(game, id="3", gameDate="2026-12-03"),
                  dict(game, id="2", gameDate="2026-12-02", awayTeamScore=1),
                  dict(game, id="1", gameDate="2026-12-01"),
                  dict(game, id="4", gameDate="2026-12-04", gameResult="")]
        data = {"lastFiveGames": [{"team": {"id": "2"}, "events": events}]}
        self.assertEqual(football.previous_result(data, "2", "3", "2026-12-05"), "1 x 0  Santos")
        self.assertEqual(football.previous_result(data, "2", "9", "2026-12-02"), "3 x 0  Santos")
        self.assertEqual(football.previous_result(data, "8", "9", None), "")

    def test_empty_and_malformed(self):
        self.assertEqual(football.convert({"status": "ok", "data": []}), "")
        with self.assertRaises(ValueError):
            football.convert({"status": "error", "data": []})

    def test_limit_and_untrusted_fields(self):
        data = {"status": "ok", "data": [{"league": {"name": "A\tB"}}] * 200}
        rows = football.convert(data).splitlines()
        self.assertEqual(len(rows), 150)
        self.assertEqual(rows[0].count("\t"), 4)

if __name__ == "__main__":
    unittest.main()
