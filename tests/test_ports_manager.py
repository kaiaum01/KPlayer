#!/usr/bin/env python3
"""Unit tests for ports/kplayer/ports_manager.py."""
from __future__ import annotations

import os
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "ports" / "kplayer"))

import ports_manager  # noqa: E402


class PortsManagerTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.base = Path(self._tmp.name)
        self.ports = self.base / "ports"
        self.ports.mkdir()
        (self.ports / "images").mkdir()

        # Outside secret dir to ensure symlinks / traversal never leak or delete
        self.outside = self.base / "outside"
        self.outside.mkdir()
        (self.outside / "secret.txt").write_text("keep me", encoding="utf-8")
        (self.outside / "evil.png").write_bytes(b"\x89PNG\r\n\x1a\n")

        # Valid port with GAMEDIR pointing to a differently named folder
        (self.ports / "Awesome Game.sh").write_text(
            '#!/bin/bash\nGAMEDIR="/$directory/ports/AwesomeDir"\ncd "$GAMEDIR"\n',
            encoding="utf-8",
        )
        awesome_dir = self.ports / "AwesomeDir"
        awesome_dir.mkdir()
        (awesome_dir / "game.bin").write_bytes(b"A" * 1024)
        (awesome_dir / "data").mkdir()
        (awesome_dir / "data" / "level1.pak").write_bytes(b"B" * 2048)
        # Symlink inside folder pointing outside must NOT be counted or followed
        os.symlink(self.outside / "secret.txt", awesome_dir / "link.txt")
        (self.ports / "images" / "Awesome Game.png").write_bytes(b"\x89PNG\r\n\x1a\n")

        # Orphan gamelist entry (missing folder)
        (self.ports / "OrphanPort.sh").write_text("#!/bin/bash\necho hi\n", encoding="utf-8")

        # Protected KPlayer entry
        (self.ports / "KPlayer.sh").write_text(
            '#!/bin/bash\nGAMEDIR="/$directory/ports/kplayer"\n',
            encoding="utf-8",
        )
        kplayer_dir = self.ports / "kplayer"
        kplayer_dir.mkdir()
        (kplayer_dir / "kplayer").write_bytes(b"BIN")

        # Protected PortMaster system folder
        pm_dir = self.ports / "PortMaster"
        pm_dir.mkdir()
        (pm_dir / "pm.sh").write_text("#!/bin/bash\n", encoding="utf-8")

        # Escape image symlink entry
        os.symlink(self.outside / "evil.png", self.ports / "images" / "evil_link.png")
        (self.ports / "Traversal.sh").write_text("#!/bin/bash\n", encoding="utf-8")

        gamelist = """<?xml version="1.0"?>
<gameList>
  <game>
    <path>./Awesome Game.sh</path>
    <name>Awesome Game</name>
    <desc>Um jogo de teste com pasta customizada.</desc>
    <image>./images/Awesome Game.png</image>
    <developer>Indie Studio</developer>
    <genre>Ação</genre>
  </game>
  <game>
    <path>./OrphanPort.sh</path>
    <name>Orphan Port</name>
    <desc>Sem pasta correspondente.</desc>
  </game>
  <game>
    <path>./Traversal.sh</path>
    <name>Traversal Port</name>
    <image>./images/evil_link.png</image>
  </game>
  <game>
    <path>./KPlayer.sh</path>
    <name>KPlayer</name>
    <desc>Player oficial.</desc>
  </game>
</gameList>
"""
        (self.ports / "gamelist.xml").write_text(gamelist, encoding="utf-8")

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_scan_reads_gamelist_matches_gamedir_and_verifies_files(self) -> None:
        data = ports_manager.scan_ports(self.ports)
        self.assertTrue(data["ok"])
        self.assertTrue(data["gamelistFound"])

        by_sh = {p["shName"]: p for p in data["ports"]}
        # PortMaster directory must never appear as uninstallable port
        self.assertNotIn("", [p["shName"] for p in data["ports"] if p["folderName"] == "PortMaster"])

        awesome = by_sh["Awesome Game.sh"]
        self.assertEqual(awesome["name"], "Awesome Game")
        self.assertEqual(awesome["folderName"], "AwesomeDir")
        self.assertTrue(awesome["shExists"])
        self.assertTrue(awesome["folderExists"])
        self.assertTrue(awesome["imageExists"])
        self.assertTrue(awesome["inGamelist"])
        self.assertFalse(awesome["protected"])
        self.assertEqual(awesome["status"], "ok")
        # 2 real files in folder + 1 .sh script (symlink must not be counted)
        self.assertEqual(awesome["filesCount"], 3)
        self.assertGreaterEqual(awesome["sizeBytes"], 3072)

        orphan = by_sh["OrphanPort.sh"]
        self.assertTrue(orphan["shExists"])
        self.assertFalse(orphan["folderExists"])
        self.assertEqual(orphan["status"], "no_folder")

        kplayer = by_sh["KPlayer.sh"]
        self.assertTrue(kplayer["protected"])
        self.assertEqual(kplayer["status"], "protected")

        # Symlinked image pointing outside ports/ must be rejected
        traversal = by_sh["Traversal.sh"]
        self.assertFalse(traversal["imageExists"])
        self.assertEqual(traversal["imagePath"], "")

    def test_uninstall_refuses_protected_kplayer(self) -> None:
        data = ports_manager.scan_ports(self.ports)
        kplayer = next(p for p in data["ports"] if p["shName"] == "KPlayer.sh")
        code, res = ports_manager.uninstall_port(self.ports, kplayer["id"])
        self.assertEqual(code, 3)
        self.assertFalse(res["ok"])
        self.assertTrue((self.ports / "KPlayer.sh").is_file())
        self.assertTrue((self.ports / "kplayer").is_dir())

    def test_uninstall_deletes_sh_folder_and_gamelist_with_backup(self) -> None:
        data = ports_manager.scan_ports(self.ports)
        awesome = next(p for p in data["ports"] if p["shName"] == "Awesome Game.sh")

        code, res = ports_manager.uninstall_port(self.ports, awesome["id"])
        self.assertEqual(code, 0)
        self.assertTrue(res["ok"])
        self.assertTrue(res["deletedSh"])
        self.assertTrue(res["deletedFolder"])
        self.assertTrue(res["removedFromGamelist"])

        # Files deleted inside ports/
        self.assertFalse((self.ports / "Awesome Game.sh").exists())
        self.assertFalse((self.ports / "AwesomeDir").exists())
        # Outside symlink target must still exist untouched
        self.assertTrue((self.outside / "secret.txt").is_file())
        # Backup created and entry removed from gamelist.xml while KPlayer remains
        self.assertTrue((self.ports / "gamelist.xml.bak").is_file())
        xml_after = (self.ports / "gamelist.xml").read_text(encoding="utf-8")
        self.assertNotIn("Awesome Game.sh", xml_after)
        self.assertIn("KPlayer.sh", xml_after)

    def test_dtd_gamelist_is_rejected(self) -> None:
        (self.ports / "gamelist.xml").write_text(
            '<!DOCTYPE foo [<!ENTITY xxe SYSTEM "file:///etc/passwd">]><gameList/>',
            encoding="utf-8",
        )
        found, entries = ports_manager.parse_gamelist(self.ports)
        self.assertTrue(found)
        self.assertEqual(entries, [])


if __name__ == "__main__":
    unittest.main()
