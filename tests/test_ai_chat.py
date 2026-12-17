import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ports" / "kplayer"))
import ai_chat


class ChatTests(unittest.TestCase):
    def test_public_and_private(self):
        source = {"title": "Title", "url": "https://example.org/", "text": "News"}
        for code, route, size in [("", "trial", 5), ("a"*20, "chat", 7)]:
            with patch.object(ai_chat, "load_code", return_value=code), \
                    patch.object(ai_chat, "web_search", return_value=[source]) as search, \
                    patch.object(ai_chat, "request", return_value={"answer":"OK", "sources":[source]}) as post:
                self.assertEqual(ai_chat.run(["status"]), "OK" if code else "TRIAL")
                answer = ai_chat.run(["chat"] + ["q", "a"]*3 + ["new"])
                search.assert_called_once_with("new")
                endpoint, body, secret = post.call_args[0]
                self.assertEqual((endpoint, secret), (route, code))
                self.assertEqual(len(json.loads(body)["messages"]), size)
                self.assertIn("example.org", answer)

    def test_offline_and_today(self):
        with patch.object(ai_chat, "fetch_results", side_effect=OSError) as fetch:
            self.assertEqual(ai_chat.web_search("noticias hoje"), [])
            self.assertTrue(any("when:1d" in args[0][0] for args in fetch.call_args_list))
