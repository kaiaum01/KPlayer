import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ports/kplayer"))
import yt_account as auth
import youtube_fetch as yt
import wifi_transfer


class DeviceTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        os.chdir(folder.name)
        self.private = Path(folder.name) / "private"
        self.private.mkdir()
        self.client = {"installed": {"client_id": "test.apps.googleusercontent.com", "client_secret": "example"}}
        Path("youtube-client.json").write_text(json.dumps(self.client))
        self.account = auth.GoogleAccount(self.private)
        self.flow = {"device_code": "private-device", "user_code": "CODE-1234",
                     "verification_url": "https://www.google.com/device", "interval": 5, "expires_in": 300}

    def test_default_activation(self):
        Path("youtube-client.json").unlink()
        account = auth.GoogleAccount(self.private)
        self.assertFalse(account.client)
        self.assertEqual(account.device_url, "https://kplayer-youtube.kaiolegal0.workers.dev/device/code")

    @patch.object(auth, "SHARED_ORIGIN", "https://relay.example.org")
    def test_shared_client(self):
        self.assertEqual(auth.GoogleAccount(self.private).token_url, auth.TOKEN)
        Path("youtube-client.json").unlink()
        account = auth.GoogleAccount(self.private)
        self.assertNotEqual(account.path, self.account.path)
        with patch.object(auth.time, "sleep"), patch.object(auth, "request") as req:
            req.side_effect = [self.flow, {"error": "authorization_pending"},
                               {"access_token": "first", "refresh_token": "renew", "expires_in": 3600},
                               {"access_token": "second", "expires_in": 3600}]
            self.assertEqual(account.login(), 0)
            self.assertEqual(account.access(renew=True), "second")
            self.assertEqual([c.args[0] for c in req.call_args_list],
                             [auth.SHARED_ORIGIN + "/device/code"] + [auth.SHARED_ORIGIN + "/token"] * 3)
            for call in req.call_args_list:
                self.assertNotIn("client_secret", call.args[1])
            account.logout()
            self.assertFalse(account.path.exists())

    def test_login_and_restore(self):
        with patch.object(auth.time, "sleep") as sleep, patch.object(auth, "request") as req:
            req.side_effect = [self.flow, {"error": "authorization_pending"}, {"error": "slow_down"},
                               {"access_token": "example-access", "refresh_token": "example-refresh", "expires_in": 3600}]
            self.assertEqual(self.account.login(), 0)
            self.assertEqual(req.call_args_list[0].args[1]["scope"], auth.SCOPE)
            self.assertEqual([c.args[0] for c in sleep.call_args_list], [5, 5, 10])
            display = Path(".youtube-code").read_text().splitlines()
            self.assertEqual(display[:3], ["CODE-1234", self.flow["verification_url"], "300"])
            self.assertTrue(all(len(row) == len(display)-3 for row in display[3:]))
            self.assertNotIn("private-device", "".join(display))
            restored = auth.GoogleAccount(self.private)
            self.assertEqual(restored.access(), "example-access")
            req.side_effect = [{"access_token": "new", "expires_in": 60}]
            self.assertEqual(restored.access(renew=True), "new")
            self.assertEqual(req.call_args.args[1]["refresh_token"], "example-refresh")
            restored.logout()
            self.assertFalse(restored.path.exists())

    def test_denied_expired_and_invalid(self):
        for error, code in (("access_denied", 6), ("expired_token", 5), ("invalid_client", 8)):
            with patch.object(auth.time, "sleep"), patch.object(auth, "request", side_effect=[self.flow, {"error": error}]):
                with self.assertRaises(auth.AccountError) as ex:
                    self.account.login()
                self.assertEqual(ex.exception.code, code)
                self.assertFalse(self.account.path.exists())
        with self.assertRaises(auth.AccountError):
            auth.activation("https://google.com.example.org/", "ABCD", 300)

    def test_library_and_playlist(self):
        self.account.save({"access_token": "sample", "expires_in": 3600})
        track = {"id": "Abcdefg-123", "snippet": {"title": "Item", "channelTitle": "Artist"}}
        sub = {"snippet": {"resourceId": {"channelId": "UC123"}, "title": "Canal"}}
        playlist = {"id": "PL123", "snippet": {"title": "Lista"}}
        with patch.object(auth, "request") as req:
            req.side_effect = [{"items": [v]} for v in (track, playlist, sub)]
            data = self.account.library()
            self.assertEqual(yt.library("liked", data), 0)
            self.assertIn("Abcdefg-123", Path("liked").read_text())
            self.assertIn("C:UC123", Path(".youtube-groups.tsv").read_text())
            self.assertTrue(all(c.kwargs["bearer"] == "sample" for c in req.call_args_list))
            track["snippet"]["resourceId"] = {"videoId": "12345678901"}
            req.side_effect = [{"items": [track]}]
            self.assertEqual(self.account.playlist("PL123")[0]["id"], "12345678901")

    def test_playlist_pages_and_account_switch(self):
        old = {"id": "PLold", "snippet": {"title": "Old", "channelTitle": "Artist"}}
        new = {"id": "PLnew", "snippet": {"title": "New", "channelTitle": "Band",
               "thumbnails": {"medium": {"url": "https://i.ytimg.com/vi/12345678901/mqdefault.jpg"}}},
               "contentDetails": {"itemCount": 42}}
        self.account.save({"access_token": "first", "expires_in": 3600})
        with patch.object(auth, "request") as req:
            req.side_effect = [{"items": [old], "nextPageToken": "pageB"}, {"items": [new]}]
            self.assertEqual(len(self.account.items("playlists", mine="true")), 2)
            self.assertIn("pageToken=pageB", req.call_args.args[0])
            self.assertIn("mine=true", req.call_args.args[0])
            req.side_effect = [{"items": []}, {"items": [old]}, {"items": []}]
            yt.library(".youtube-liked.tsv", self.account.library())
            self.assertIn("PLold", Path(".youtube-groups.tsv").read_text())
            self.account.logout()
            self.account.save({"access_token": "second", "expires_in": 3600})
            req.side_effect = [{"items": []}, {"items": [new]}, {"items": []}]
            yt.library(".youtube-liked.tsv", self.account.library())
            self.assertEqual(req.call_args.kwargs["bearer"], "second")
            groups = Path(".youtube-groups.tsv").read_text()
            self.assertNotIn("PLold", groups)
            self.assertIn("P:PLnew\tNew\tBand\t42\t", groups)
            key = groups.split("\t")[4]
            with patch.object(yt, "fetch_image") as image:
                yt.fetch_covers([key])
                image.assert_called_once_with(new["snippet"]["thumbnails"]["medium"]["url"],
                                              ".youtube-card-" + key + ".jpg")

    def test_foreign_cover_is_not_requested(self):
        yt.library("liked", {"likedTracks": [], "playlists": [
            {"id": "PL12", "title": "Fake", "thumbnail": "https://example.com/fake.jpg"}]})
        key = Path(".youtube-groups.tsv").read_text().split("\t")[4]
        with patch.object(yt, "fetch_image") as image:
            yt.fetch_covers([key])
            image.assert_not_called()

    @patch.object(auth, "SHARED_ORIGIN", "")
    def test_missing_config_and_protected_files(self):
        Path("youtube-client.json").unlink()
        with self.assertRaises(auth.AccountError) as ex:
            auth.GoogleAccount(self.private)
        self.assertEqual(ex.exception.code, 3)
        for name in (".youtube-code", "YouTube-Client.JSON"):
            with self.assertRaises(ValueError):
                wifi_transfer.checked_name(name)
