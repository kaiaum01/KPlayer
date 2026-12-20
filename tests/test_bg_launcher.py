"""Exercise the real minimize branch without running system services or the player."""
import os
import importlib.util
from unittest.mock import patch, MagicMock
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BASH = os.environ.get("KPLAYER_TEST_BASH") or shutil.which("bash")


class AudioReadiness(unittest.TestCase):
    def test_response_must_match_requested_state(self):
        spec = importlib.util.spec_from_file_location("bg_audio", ROOT / "ports/kplayer/bg_audio.py")
        bg = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(bg)
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "request.json"
            for autoplay, ready in (("true", b"playing"), ("false", b"idle")):
                path.write_text('{"auto_play":' + autoplay + '}')
                client = MagicMock()
                client.recv.side_effect = [b"OK\tpong\n", b"OK\twaiting\n", b"OK\t", ready + b"\n"]
                with patch.object(bg.socket, "socket") as create, patch.object(bg.time, "sleep"), \
                        patch.object(bg.socket, "AF_UNIX", 1, create=True):
                    create.return_value.__enter__.return_value = client
                    self.assertTrue(bg.wait_for_audio(path))
                    self.assertEqual(client.sendall.call_count, 3)
                    client.sendall.assert_called_with(b"READY\n")


@unittest.skipUnless(BASH, "Bash needed for the PortMaster launcher")
class BackgroundLauncher(unittest.TestCase):
    def run_case(self, resident, transient=True, ready=True):
        text = (ROOT / "ports/KPlayer.sh").read_text(encoding="utf8")
        setup = text[text.index("kp_bg_resident()"):text.index("ES_CFG=")]
        block = text[text.index('    if [ "$result" -eq 44 ]'):text.index('if [ "$minimized_bg" -eq 0 ]')]
        mocks = """
        GAMEDIR="$PWD"
        MAIN_LOCK=lock
        HOME="$PWD"
        KPLAYER_AOUT=pulse
        PULSE_SERVER=unix:/run/user/1000/pulse/native
        ES_CFG=missing
        ES_BGM_ORIG=original
        minimized_bg=0
        result=44
        : > "$MAIN_LOCK"
        : > .bg-minimize.json
        id() { echo 1000; }
        systemctl() { [ "$resident" = yes ]; }
        systemd-run() { echo "unit $*"; [ "$transient" = yes ]; }
        setsid() { : > fallback_started; }
        stop_mapper() { :; }
        start_mapper() { exit 8; }
        fake_ctl() { echo "ctl $*" >> commands; return 1; }
        python3() { [ -f "$MAIN_LOCK" ] || exit 9; echo "$*"; }
        rm() { if [ "$2" = lock ]; then echo unlock; fi; }
        """
        script = mocks + setup.replace("./kplayer --bg-ctl", "fake_ctl") + """
        kp_bg_ready() { [ "$ready" = yes ]; }
        while true; do
        """ + block + """
        wait
        if [ -f fallback_started ]; then echo fallback; fi
        echo "final $result $minimized_bg"
        """
        with tempfile.TemporaryDirectory() as folder:
            env = dict(os.environ, resident="yes" if resident else "no",
                       transient="yes" if transient else "no", ready="yes" if ready else "no")
            out = subprocess.run([BASH, "-c", script], cwd=folder, capture_output=True,
                                 text=True, encoding="utf8", env=env, timeout=10, check=True)
            return out.stdout, (Path(folder) / "commands").exists()

    def test_resident_keeps_socket_and_gets_queue_before_unlock(self):
        output, quit_sent = self.run_case(True)
        self.assertFalse(quit_sent)
        self.assertLess(output.index("sync-audio"), output.index("unlock"))
        self.assertNotIn("--bg-audio", output)
        self.assertIn("final 0 1", output)

    def test_isolated_service_inherits_audio_session(self):
        output, _ = self.run_case(False)
        self.assertIn("--uid=1000 --gid=1000", output)
        self.assertIn("PULSE_SERVER=unix:/run/user/1000/pulse/native", output)
        self.assertNotIn("fallback", output)
        self.assertIn("final 0 1", output)

    def test_fallback_does_not_report_false_success(self):
        output, _ = self.run_case(False, transient=False, ready=False)
        self.assertIn("fallback", output)
        self.assertIn("final 1 0", output)
