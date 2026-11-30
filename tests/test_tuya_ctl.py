"""Unit tests for ports/kplayer/tuya_ctl.py (Tuya Smart IoT engine)."""
from __future__ import annotations

import json
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ports" / "kplayer"))
import tuya_ctl  # noqa: E402


class TuyaCtlTests(unittest.TestCase):
    def test_pure_python_aes128_ecb_nist_fips197_vector(self) -> None:
        # Official NIST FIPS-197 Appendix B test vector
        key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
        plaintext = bytes.fromhex("3243f6a8885a308d313198a2e0370734")
        expected_block = bytes.fromhex("3925841d02dc09fbdc118597196a0b32")

        rk = tuya_ctl._aes128_expand_key(key)
        self.assertEqual(tuya_ctl._aes128_encrypt_block(plaintext, rk), expected_block)
        self.assertEqual(tuya_ctl._aes128_decrypt_block(expected_block, rk), plaintext)

        # Round-trip with PKCS7 padding
        msg = b'{"gwId":"bf1234567890","ip":"192.168.1.55","version":"3.3"}'
        ct = tuya_ctl.aes_ecb_encrypt(msg, tuya_ctl.TUYA_UDP_KEY)
        self.assertEqual(tuya_ctl.aes_ecb_decrypt(ct, tuya_ctl.TUYA_UDP_KEY), msg)

    def test_udp_packet_decoder_plain_and_encrypted(self) -> None:
        sample = {"gwId": "bf8901234567", "ip": "192.168.0.42", "version": "3.3", "productKey": "pk_light"}
        raw_json = json.dumps(sample).encode("utf-8")

        def wrap_udp(payload: bytes) -> bytes:
            header = struct.pack(">IIIII", 0x000055AA, 0, 0x00, len(payload) + 8, 0)
            body = header + payload
            crc = zlib.crc32(body) & 0xFFFFFFFF
            return body + struct.pack(">II", crc, 0x0000AA55)

        # Plain v3.1/3.2 (port 6666)
        pkt_plain = wrap_udp(raw_json)
        decoded_plain = tuya_ctl.decode_udp_packet(pkt_plain)
        self.assertIsNotNone(decoded_plain)
        self.assertEqual(decoded_plain["gwId"], "bf8901234567")

        # Encrypted v3.3/3.4 (port 6667)
        pkt_enc = wrap_udp(tuya_ctl.aes_ecb_encrypt(raw_json, tuya_ctl.TUYA_UDP_KEY))
        decoded_enc = tuya_ctl.decode_udp_packet(pkt_enc)
        self.assertIsNotNone(decoded_enc)
        self.assertEqual(decoded_enc["ip"], "192.168.0.42")

        # Reject malformed frames
        self.assertIsNone(tuya_ctl.decode_udp_packet(b"short"))
        self.assertIsNone(tuya_ctl.decode_udp_packet(b"\x00" * 40))

    def test_private_lan_ipv4_validation_blocks_loopback_metadata_and_public(self) -> None:
        self.assertTrue(tuya_ctl.is_private_lan_ipv4("192.168.1.20"))
        self.assertTrue(tuya_ctl.is_private_lan_ipv4("10.0.0.15"))
        self.assertTrue(tuya_ctl.is_private_lan_ipv4("172.16.4.8"))

        self.assertFalse(tuya_ctl.is_private_lan_ipv4("127.0.0.1"))
        self.assertFalse(tuya_ctl.is_private_lan_ipv4("169.254.169.254"))
        self.assertFalse(tuya_ctl.is_private_lan_ipv4("8.8.8.8"))
        self.assertFalse(tuya_ctl.is_private_lan_ipv4("0.0.0.0"))
        self.assertFalse(tuya_ctl.is_private_lan_ipv4("not-an-ip"))

    def test_cloud_hmac_signature_and_tsv_cache(self) -> None:
        sign, ts = tuya_ctl.tuya_cloud_sign(
            "demo_client",
            "demo_secret",
            "GET",
            "/v1.0/token?grant_type=1",
            timestamp_ms="1700000000000",
        )
        self.assertEqual(ts, "1700000000000")
        self.assertEqual(len(sign), 64)
        self.assertEqual(sign, sign.upper())

        with tempfile.TemporaryDirectory() as tmp:
            gdir = Path(tmp)
            tuya_ctl.save_local_registry(
                gdir,
                [
                    {
                        "id": "eb92a4c012345678",
                        "name": "Luz Sala",
                        "room": "Sala",
                        "category": "dj",
                        "ip": "192.168.1.44",
                        "version": "3.3",
                        "status": [{"code": "switch_led", "value": True}, {"code": "bright_value_v2", "value": 800}],
                    }
                ],
            )
            res = tuya_ctl.list_all_devices(gdir, scan_lan=False)
            self.assertTrue(res["ok"])
            self.assertEqual(len(res["devices"]), 1)
            self.assertEqual(res["devices"][0]["kind"], "light")
            self.assertTrue(res["devices"][0]["powerOn"])
            tuya_ctl.write_tsv_cache(gdir, res)
            tsv = (gdir / "tuya_cache.tsv").read_text(encoding="utf-8")
            self.assertIn("Luz Sala", tsv)
            self.assertIn("192.168.1.44", tsv)


if __name__ == "__main__":
    unittest.main()
