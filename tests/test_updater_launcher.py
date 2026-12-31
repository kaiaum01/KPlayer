#!/usr/bin/env python3
"""Tests verifying stable KPlayer.sh launcher restoration, v2.1.7 native port handoff + system injector, and never touching gamelist.xml."""
from pathlib import Path
import importlib.util
import tempfile
import unittest
from unittest import mock

BASE = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("kp_updater", BASE / "ports/kplayer/updater.py")
assert SPEC and SPEC.loader
updater = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(updater)


class UpdaterLauncherTest(unittest.TestCase):
    def test_223_offers_300_only_after_publication(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            gamedir = Path(tmp)
            with mock.patch.object(updater, "read_installed_version", return_value="2.2.3"), \
                 mock.patch.object(updater, "managed_by_system", return_value=False), \
                 mock.patch.object(updater, "fetch_manifest") as fetch:
                fetch.return_value = ({"version": "2.2.3", "nextVersion": "3.0.0"}, "updates", "")
                info = updater.check_update(gamedir)
                self.assertEqual(info["nextExpectedVersion"], "3.0.0")
                self.assertFalse(info["updateAvailable"])
                fetch.return_value = ({"version": "3.0.0"}, "updates", "")
                info = updater.check_update(gamedir)
                self.assertEqual(info["latestVersion"], "3.0.0")
                self.assertTrue(info["updateAvailable"])

    def test_3510_waits_for_360_publication(self):
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(updater, "fetch_manifest") as fetch:
            app = Path(tmp)
            (app / "installed-version.txt").write_text("3.5.10")
            for latest in ("3.5.10", "3.6.0"):
                fetch.return_value = ({"version": latest}, "updates", "")
                result = updater.check_update(app)
                self.assertEqual(result["nextExpectedVersion"], "3.6.0")
                self.assertEqual(result["updateAvailable"], latest == "3.6.0")

    def test_direct_330_upgrade(self):
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(
                updater, "fetch_manifest", return_value=({"version": "3.3.0"}, "github", "")):
            app = Path(tmp)
            for current in ("3.2.7", "3.2.8", "3.2.9"):
                (app / "installed-version.txt").write_text(current)
                self.assertEqual(updater.next_expected_version(current), "3.3.0")
                result = updater.check_update(app)
                self.assertTrue(result["updateAvailable"])
                self.assertEqual(result["latestVersion"], "3.3.0")
                self.assertEqual(result["nextExpectedVersion"], "3.3.0")

    def test_bridge_309_to_3010_to_310(self) -> None:
        manifest = {"version": "3.0.10", "nextVersion": "3.1.0", "r36s": {"sha256": "a" * 64}}
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(
                updater, "fetch_manifest", return_value=(manifest, "github", "")):
            base = Path(tmp)
            installed = base / "installed-version.txt"
            installed.write_text("3.0.9")
            self.assertEqual(updater.check_update(base)["latestVersion"], "3.0.10")
            installed.write_text("3.0.10")
            info = updater.check_update(base)
            self.assertFalse(info["updateAvailable"])
            self.assertEqual(info["nextExpectedVersion"], "3.1.0")
            manifest["nextRelease"] = {"version": "3.1.0", "r36s": {"sha256": "b" * 64}}
            info = updater.check_update(base)
            self.assertTrue(info["updateAvailable"])
            self.assertEqual(info["latestVersion"], "3.1.0")
            self.assertEqual(info["r36s"]["sha256"], "b" * 64)
            installed.write_text("3.1.0")
            self.assertFalse(updater.check_update(base)["updateAvailable"])

    def test_system_managed_install_skips_port_updates(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            gamedir = Path(tmp)
            (gamedir / "packaged").touch()
            with mock.patch.object(updater, "fetch_manifest") as fetch:
                self.assertFalse(updater.check_update(gamedir)["updateAvailable"])
                self.assertEqual(updater.apply_update(gamedir, force=True), 1)
                fetch.assert_not_called()
            self.assertFalse((gamedir / ".update.lock").exists())

    def test_kplayer_sh_supports_v217_bg_audio_handoff_and_system_inject(self) -> None:
        sh = (BASE / "ports/KPlayer.sh").read_text(encoding="utf-8")
        self.assertIn(f'KPLAYER_VERSION="{updater.CURRENT_FALLBACK}"', sh)
        self.assertIn('"$result" -eq 43', sh)
        self.assertIn('"$result" -eq 44', sh)
        self.assertIn(".bg-minimize.json", sh)
        self.assertIn("--bg-ctl QUIT", sh)
        self.assertIn("bg_audio.py", sh)
        self.assertIn("pdf_ops.py", sh)
        self.assertIn("system_inject.py", sh)
        self.assertIn('KPLAYER_DISABLE_OVERLAY="1"', sh)
        self.assertIn("/dev/shm/kplayer-main.lock", sh)
        self.assertTrue((BASE / "ports/kplayer/bg_audio.py").is_file())
        self.assertTrue((BASE / "ports/kplayer/pdf_ops.py").is_file())
        self.assertTrue((BASE / "ports/kplayer/system_inject.py").is_file())
        self.assertIn("kplayer/tuya_user.txt", updater.PRESERVE_PREFIXES)
        self.assertIn("kplayer/tuya_session.json", updater.PRESERVE_PREFIXES)
        self.assertNotIn("kplayer/tuya.cfg", updater.PRESERVE_PREFIXES)
        self.assertNotIn("kplayer/tuya_devices.json", updater.PRESERVE_PREFIXES)

    def test_restores_stable_kplayer_sh_cleans_broken_v208_and_never_touches_xml(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            ports = Path(tmp) / "ports"
            gamedir = ports / "kplayer"
            gamedir.mkdir(parents=True)

            # Simulate a broken v2.0.8 installation where KPlayer.sh was replaced by KPlayer v2.0.8.sh
            broken_sh = ports / "KPlayer v2.0.8.sh"
            broken_sh.write_text(
                '#!/bin/bash\n# KPlayer v2.0.8 - dArkOS\nKPLAYER_VERSION="2.0.8"\necho old\n',
                encoding="utf-8",
            )
            # Bundled fresh template from the v2.1.7 update package
            tmpl = gamedir / "KPlayer.sh.tmpl"
            tmpl.write_text(
                '#!/bin/bash\n# KPlayer v2.1.7 - dArkOS / Debian 13 ARM64 / PortMaster\nKPLAYER_VERSION="2.1.7"\nexec bash "$script_dir/KPlayer.sh"\n',
                encoding="utf-8",
            )

            existing_xml = '<?xml version="1.0"?>\n<gameList><game><name>Celeste</name></game></gameList>\n'
            gamelist = ports / "gamelist.xml"
            gamelist.write_text(existing_xml, encoding="utf-8")

            res = updater.ensure_stable_launcher(ports, gamedir, "2.1.7")
            self.assertIsNotNone(res)

            stable_sh = ports / "KPlayer.sh"
            self.assertTrue(stable_sh.is_file())
            self.assertFalse(broken_sh.exists())

            sh_text = stable_sh.read_text(encoding="utf-8")
            self.assertIn('KPLAYER_VERSION="2.1.7"', sh_text)
            self.assertIn("# KPlayer v2.1.7", sh_text)
            self.assertIn('exec bash "$script_dir/KPlayer.sh"', sh_text)

            # Confirm gamelist.xml is 100% untouched byte-for-byte
            self.assertEqual(gamelist.read_text(encoding="utf-8"), existing_xml)
            self.assertFalse((gamedir / "gamelist.xml").exists())

    def test_release_sequence_and_last_result(self):
        self.assertEqual(updater.next_expected_version("3.2.9"), "3.3.0")
        with tempfile.TemporaryDirectory() as tmp:
            app = Path(tmp)
            updater.write_progress(app, 0, "Falha no download")
            updater.write_progress(app, 100, "KPlayer atualizado")
            self.assertIn("Wi-Fi", (app / ".last-update").read_text(encoding="utf-8"))

    def test_same_version_update_requires_force_and_preserves_user_data(self) -> None:
        import hashlib
        import io
        import zipfile

        with tempfile.TemporaryDirectory() as tmp:
            ports = Path(tmp) / "ports"
            gamedir = ports / "kplayer"
            gamedir.mkdir(parents=True)
            (gamedir / "installed-version.txt").write_text("2.1.7\n", encoding="utf-8")
            (gamedir / "favorites.txt").write_text("fav-track\n", encoding="utf-8")
            (gamedir / "news.cfg").write_text("api_key=local-test\n", encoding="utf-8")

            buf = io.BytesIO()
            with zipfile.ZipFile(buf, "w") as zf:
                zf.writestr("KPlayer.sh", '#!/bin/bash\n# KPlayer v2.1.7\nKPLAYER_VERSION="2.1.7"\n')
                zf.writestr("kplayer/changelog.txt", "KPlayer v2.1.7 test\n")
                zf.writestr("kplayer/favorites.txt", "SHOULD-NOT-OVERWRITE\n")
                zf.writestr("kplayer/news.cfg", "SHOULD-NOT-OVERWRITE\n")
            zip_bytes = buf.getvalue()
            zip_sha = hashlib.sha256(zip_bytes).hexdigest()

            fake_info = {
                "currentVersion": "2.1.7",
                "latestVersion": "2.1.7",
                "nextExpectedVersion": "2.1.8",
                "updateAvailable": False,
                "repository": "kaiaum01/KPlayer",
                "branch": "main",
                "source": "github",
                "error": "",
                "notes": ["Reinstall test"],
                "r36s": {
                    "filename": "KPlayer-v2.1.7-R36S.zip",
                    "path": "updates/v2.1.7/KPlayer-v2.1.7-R36S.zip",
                    "url": "https://raw.githubusercontent.com/kaiaum01/KPlayer/main/updates/v2.1.7/KPlayer-v2.1.7-R36S.zip",
                    "sha256": zip_sha,
                },
            }

            class _FakeResp(io.BytesIO):
                def __init__(self, data: bytes) -> None:
                    super().__init__(data)
                    self.headers = {"Content-Length": str(len(data))}

                def __enter__(self) -> "_FakeResp":
                    return self

                def __exit__(self, *args: object) -> None:
                    self.close()

            with mock.patch.object(updater, "check_update", return_value=fake_info):
                # Without --force, same version exits cleanly (0) without overwriting
                rc_no_force = updater.apply_update(gamedir, force=False)
                self.assertEqual(rc_no_force, 0)
                self.assertFalse((gamedir / "changelog.txt").exists())

                # Fail before replacing anything when space for recovery is unavailable.
                with mock.patch.object(updater.shutil, "disk_usage", return_value=mock.Mock(free=1024)), \
                        mock.patch.object(updater, "urlopen_with_retry", return_value=_FakeResp(zip_bytes)):
                    self.assertEqual(updater.apply_update(gamedir, force=True), 1)
                self.assertFalse((gamedir / updater.ROLLBACK).exists())
                self.assertFalse((gamedir / "changelog.txt").exists())
                # With --force, same version reinstalls (returns 42) and preserves user files
                with mock.patch.object(updater, "urlopen_with_retry", return_value=_FakeResp(zip_bytes)):
                    rc_force = updater.apply_update(gamedir, force=True)
                self.assertEqual(rc_force, 42)
                self.assertIn("instalada", (gamedir / ".last-update").read_text(encoding="utf-8"))
                self.assertEqual((gamedir / "changelog.txt").read_text(encoding="utf-8"), "KPlayer v2.1.7 test\n")
                self.assertEqual((gamedir / "favorites.txt").read_text(encoding="utf-8"), "fav-track\n")
                self.assertEqual((gamedir / "news.cfg").read_text(encoding="utf-8"), "api_key=local-test\n")

    def test_interrupted_install_recovers_even_after_second_interruption(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            gamedir = root / "kplayer"
            gamedir.mkdir()
            launcher = root / "KPlayer.sh"
            binary = gamedir / "kplayer"
            new_file = gamedir / "new.py"
            prefs = gamedir / "settings.cfg"
            launcher.write_bytes(b"old launcher")
            binary.write_bytes(b"old binary")
            prefs.write_bytes(b"my settings")
            with mock.patch.object(updater.os, "link", side_effect=OSError("FAT")):
                updater._begin_update(gamedir, [launcher, binary, new_file])
                launcher.write_bytes(b"new launcher")
                binary.write_bytes(b"new binary")
                new_file.write_bytes(b"new")
                with mock.patch.object(updater.os, "replace", side_effect=OSError("interrupted")):
                    with self.assertRaises(OSError):
                        updater.recover_update(gamedir)
                updater.recover_update(gamedir)
                updater.recover_update(gamedir)
            self.assertIn("restaurada", (gamedir / ".last-update").read_text(encoding="utf-8"))
            self.assertEqual(launcher.read_bytes(), b"old launcher")
            self.assertEqual(binary.read_bytes(), b"old binary")
            self.assertFalse(new_file.exists())
            self.assertEqual(prefs.read_bytes(), b"my settings")
            self.assertFalse((gamedir / updater.ROLLBACK).exists())

    def test_missing_backup_never_partially_restores(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            app = root / "kplayer"
            app.mkdir()
            files = [app / "kplayer", app / "updater.py"]
            for path in files:
                path.write_bytes(b"old")
            updater._begin_update(app, files)
            for path in files:
                incoming = app / updater.ROLLBACK / "incoming"
                incoming.write_bytes(b"new")
                incoming.replace(path)
            (app / updater.ROLLBACK / "0").unlink()
            with self.assertRaises(ValueError):
                updater.recover_update(app)
            self.assertEqual([p.read_bytes() for p in files], [b"new", b"new"])
            self.assertTrue((app / updater.ROLLBACK / "journal").exists())

    def test_stream_comparison_checks_content_not_only_size(self):
        import zipfile
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp) / "cover.png"
            with zipfile.ZipFile(Path(tmp) / "test.zip", "w") as z:
                z.writestr("cover.png", b"A" * 65536 + b"B")
                member = z.getinfo("cover.png")
                target.write_bytes(b"A" * 65536 + b"B")
                self.assertTrue(updater._unchanged(z, member, target))
                target.write_bytes(b"A" * 65536 + b"C")
                self.assertFalse(updater._unchanged(z, member, target))

    def test_recovery_excludes_other_ports_and_preferences(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            for name in ["game.sh", "kplayer/../other", "kplayer/settings.cfg", "kplayer/bg-state.ini"]:
                with self.assertRaises(ValueError):
                    updater._target(root, name)

    def test_archr_support_in_launcher_and_system_inject(self) -> None:
        sh = (BASE / "ports/KPlayer.sh").read_text(encoding="utf-8")
        self.assertIn("/storage/roms/ports/PortMaster", sh)
        self.assertIn("mod_ArchR.txt", sh)
        self.assertIn('export KPLAYER_CFW="archr"', sh)
        self.assertIn("/usr/lib/vlc/plugins", sh)
        self.assertIn("/usr/lib/compat", sh)
        self.assertIn("KPLAYER_AOUT", sh)
        self.assertIn("WAYLAND_DISPLAY", sh)
        self.assertIn("pm_platform_helper", sh)
        self.assertIn("pm_finish", sh)
        self.assertIn("/var/run/0-runtime-dir/pulse/native", sh)
        self.assertIn("libamem_plugin.so", sh)

        sys_inj = (BASE / "ports/kplayer/system_inject.py").read_text(encoding="utf-8")
        self.assertIn("/storage/roms/ports/PortMaster", sys_inj)
        self.assertIn("archr-launcher", sys_inj)
        self.assertIn("/usr/lib/vlc/plugins", sys_inj)
        self.assertIn("/usr/lib/compat", sys_inj)
        self.assertIn("/var/run/0-runtime-dir/pulse/native", sys_inj)

        vlc_sh = (BASE / "tools/build_libvlc_arm64.sh").read_text(encoding="utf-8")
        self.assertIn("libvmem_plugin.so", vlc_sh)
        self.assertIn("libamem_plugin.so", vlc_sh)
        self.assertIn("--disable-wayland", vlc_sh)
        self.assertIn("--disable-gles2", vlc_sh)

        pkg = (BASE / "tools/package_release.py").read_text(encoding="utf-8")
        self.assertIn("FORBIDDEN_ARCHR_LIB_PREFIXES", pkg)
        self.assertIn("vlc_plugins_dir", pkg)
        self.assertIn("Arch R", pkg)


if __name__ == "__main__":
    unittest.main()
