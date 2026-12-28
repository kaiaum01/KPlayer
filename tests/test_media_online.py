"""Regression coverage for offline podcast files and synchronized lyrics."""
import io
import json
from email.message import Message
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

RUNTIME = Path(__file__).resolve().parents[1] / "ports" / "kplayer"
sys.path.insert(0, str(RUNTIME))
import media_online


class AudioResponse(io.BytesIO):
    def __init__(self, data, length=None):
        super().__init__(data)
        self.headers = Message()
        self.headers["Content-Type"] = "audio/mpeg"
        self.headers["Content-Length"] = str(len(data) if length is None else length)


class MediaOnlineTests(unittest.TestCase):
    def test_bluetooth_scan_lists_discovered_devices(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "devices.tsv"
            replies = ["Controller AA:AA:AA:AA:AA:AA adapter", "",
                       "[NEW] Device 11:22:33:44:55:66 Headset", ""]
            with patch.object(media_online, "BT_DEVICES", path), patch.object(
                media_online, "bluetooth_command",
                side_effect=[media_online.subprocess.CompletedProcess([], 0, stdout) for stdout in replies],
            ):
                self.assertEqual(media_online.bluetooth_scan(), 0)
            self.assertEqual(path.read_text().strip(), "11:22:33:44:55:66\tHeadset")

    def test_bluetooth_reconnects_paired_device_and_selects_its_sink(self):
        address = "11:22:33:44:55:66"
        replies = ["Paired: yes\nConnected: no\n", "", "Paired: yes\nConnected: yes\n"]
        sinks = "1\tbluez_output.AA_BB_CC_DD_EE_FF.1\n2\tbluez_output.11_22_33_44_55_66.1\n"
        with patch.object(media_online, "bluetooth_command",
                          side_effect=[media_online.subprocess.CompletedProcess([], 0, stdout) for stdout in replies]) as bt, \
             patch.object(media_online.subprocess, "run",
                          return_value=media_online.subprocess.CompletedProcess([], 0, sinks)) as pulse:
            self.assertEqual(media_online.bluetooth_pair(address), 0)
        self.assertEqual([call.args[0] for call in bt.call_args_list], ["info", "connect", "info"])
        self.assertEqual(pulse.call_args.args[0], ["pactl", "set-default-sink", "bluez_output.11_22_33_44_55_66.1"])

    def test_refresh_downloads_newest_episode_only_for_opted_in_feed(self):
        url = "https://example.org/feed"
        episodes = [("Latest", "https://example.org/new.mp3"), ("Older", "https://example.org/old.mp3")]
        with tempfile.TemporaryDirectory() as directory:
            data = Path(directory)
            with patch.object(media_online, "DATA", data), \
                 patch.object(media_online, "read_http", return_value=(b"", url)), \
                 patch.object(media_online, "feed_items", return_value=("Show", episodes)), \
                 patch.object(media_online, "download") as download:
                media_online.subscribe(url)
                download.assert_not_called()
                (data / ("auto-" + media_online.feed_key(url))).touch()
                media_online.subscribe(url)
                download.assert_called_once_with(episodes[0][1], episodes[0][0])

    def test_music_cover_matches_artist_before_saving_sidecar(self):
        with tempfile.TemporaryDirectory() as directory:
            track = Path(directory) / "Song.flac"
            group = {"title": "Album", "id": "12345678-1234-1234-1234-123456789abc",
                     "artist-credit": [{"name": "Artist"}]}
            other = dict(group, id="12345678-1234-1234-1234-123456789def",
                         **{"artist-credit": [{"name": "Another artist"}]})
            response = json.dumps({"release-groups": [other, group]}).encode()
            image = b"\xff\xd8\xff" + b"image bytes"
            with patch.object(media_online.time, "sleep"), \
                 patch.object(media_online, "_fetch_itunes_cover", return_value=None), \
                 patch.object(media_online, "read_http", side_effect=[(response, ""), (image, "")]) as fetch:
                media_online.cover_art(str(track), "Artist", "Album")
                media_online.cover_art(str(track), "Artist", "Album")
            self.assertEqual(fetch.call_count, 2)
            self.assertIn(group["id"], fetch.call_args.args[0])
            self.assertEqual(track.with_suffix(".jpg").read_bytes(), image)

    def test_missing_lyrics_does_not_block_cover_lookup(self):
        with patch.object(media_online, "lyrics", side_effect=ValueError("Missing")), \
             patch.object(media_online, "cover_art") as cover, patch("sys.stderr"):
            result = media_online.music_metadata("Song.flac", "Song", "Artist", "Album", "120", "1", "1")
        self.assertEqual(result, 0)
        cover.assert_called_once_with("Song.flac", "Artist", "Album", "Song")

    def test_rss_selects_unique_audio_enclosures_and_resolves_relative_links(self):
        feed = b"""<rss><channel><title>Test feed</title>
            <item><title>First</title><enclosure url="episodes/first.mp3" type="audio/mpeg"/></item>
            <item><title>Duplicate</title><enclosure url="episodes/first.mp3" type="audio/mpeg"/></item>
            <item><title>Video</title><enclosure url="first.mp4" type="video/mp4"/></item>
            <item><title>Unsafe</title><enclosure url="file:///etc/passwd" type="audio/mpeg"/></item>
            </channel></rss>"""
        self.assertEqual(media_online.feed_items(feed, "https://example.org/feed.xml"),
                         ("Test feed", [("First", "https://example.org/episodes/first.mp3")]))

    def test_download_uses_stable_filename_and_offline_listing(self):
        with tempfile.TemporaryDirectory() as directory:
            url = "https://example.org/episode.mp3"
            data = Path(directory)
            with patch.object(media_online, "DATA", data), patch.object(
                media_online, "http", side_effect=lambda *args, **kwargs: AudioResponse(b"audio")
            ), patch.object(media_online.signal, "signal"):
                media_online.download(url, "Example")
                media_online.download(url, "Example")
            episode = data / "episodes" / (media_online.feed_key(url) + ".mp3")
            self.assertEqual(episode.read_bytes(), b"audio")
            self.assertEqual(len((data / "downloads.tsv").read_text().splitlines()), 1)

    def test_recording_writes_audio_with_matching_extension(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with patch.object(media_online, "http", return_value=AudioResponse(b"audio")):
                target = media_online.audio_save("https://example.org/radio", root, "radio", recording=True)
            self.assertEqual(target, root / "radio.mp3")
            self.assertEqual(target.read_bytes(), b"audio")

    def test_incomplete_download_is_discarded(self):
        with tempfile.TemporaryDirectory() as directory:
            dest = Path(directory)
            with patch.object(media_online, "http", return_value=AudioResponse(b"a", length=10)):
                with self.assertRaisesRegex(ValueError, "Download incompleto"):
                    media_online.audio_save("https://example.org/episode.mp3", dest, "episode")
            self.assertEqual(list(dest.iterdir()), [])

    def test_fetches_synced_lyrics_but_preserves_existing_file(self):
        with tempfile.TemporaryDirectory() as directory:
            track = Path(directory) / "Song.flac"
            sibling = track.with_suffix(".lrc")
            lyrics = "[00:10.04] Hello"
            with patch.object(media_online, "read_http", return_value=(
                json.dumps({"syncedLyrics": lyrics}).encode(), ""
            )) as fetch:
                media_online.lyrics(str(track), "Song", "Artist", "Album", "120")
                self.assertEqual(sibling.read_text(encoding="utf-8").strip(), lyrics)
                sibling.write_text("[00:01.00] Existing", encoding="utf-8")
                media_online.lyrics(str(track), "Song", "Artist", "Album", "120")
            fetch.assert_called_once()
            self.assertEqual(sibling.read_text(encoding="utf-8"), "[00:01.00] Existing")
