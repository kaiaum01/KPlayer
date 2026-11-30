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

    def test_pure_python_aes128_gcm_nist_vector_and_tuya_sharing_wire_format(self) -> None:
        # NIST SP 800-38D Test Case 2 (128-bit zero key, 96-bit zero IV, 16-byte zero plaintext)
        key = bytes(16)
        nonce = bytes(12)
        pt = bytes(16)
        ct, tag = tuya_ctl.aes128_gcm_encrypt(pt, key, nonce)
        self.assertEqual(ct.hex(), "0388dace60b6a392f328c2b971b2fe78")
        self.assertEqual(tag.hex(), "ab6e47d42cec13bdf53a67b21257bddf")
        self.assertEqual(tuya_ctl.aes128_gcm_decrypt(ct, tag, key, nonce), pt)

        # Tampered tag must raise ValueError
        bad_tag = bytes([tag[0] ^ 0xFF]) + tag[1:]
        with self.assertRaises(ValueError):
            tuya_ctl.aes128_gcm_decrypt(ct, bad_tag, key, nonce)

        # Tuya Device Sharing secret, sign, and encrypt/decrypt round-trip
        rid = "12345678-1234-4123-8123-123456789abc"
        hash_key = "0123456789abcdef0123456789abcdef"
        secret = tuya_ctl.tuya_sharing_secret(rid, "", hash_key)
        self.assertEqual(len(secret), 16)

        payload_json = '{"homeId":"987654321"}'
        enc_wire = tuya_ctl.tuya_sharing_encrypt(payload_json, secret)
        # Wire encrypt = b64(12-byte nonce)[16 chars] + b64(ct+tag)
        nonce_dec = tuya_ctl.base64.b64decode(enc_wire[:16])
        ct_tag_dec = tuya_ctl.base64.b64decode(enc_wire[16:])
        single_b64 = tuya_ctl.base64.b64encode(nonce_dec + ct_tag_dec).decode("ascii")
        self.assertEqual(tuya_ctl.tuya_sharing_decrypt(single_b64, secret), payload_json)

        sig = tuya_ctl.tuya_sharing_sign(
            hash_key,
            enc_wire,
            "",
            {
                "X-appKey": tuya_ctl.TUYA_SHARING_CLIENT_ID,
                "X-requestId": rid,
                "X-sid": "",
                "X-time": "1700000000000",
                "X-token": "tok_sample",
            },
        )
        self.assertEqual(len(sig), 64)

    def test_allowed_tuya_endpoint_and_qr_v5_smartlife_token(self) -> None:
        self.assertTrue(tuya_ctl.is_allowed_tuya_endpoint("https://apigw.iotbing.com"))
        self.assertTrue(tuya_ctl.is_allowed_tuya_endpoint("https://apigw.tuyaus.com/path"))
        self.assertTrue(tuya_ctl.is_allowed_tuya_endpoint("https://openapi.tuyaeu.com"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("http://apigw.iotbing.com"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("https://evil-iotbing.com"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("https://169.254.169.254/latest"))

        import wifi_transfer  # type: ignore

        qr_str = "tuyaSmart--qrLogin?token=AZ_1234567890abcdefghijklmnopqrstuvwxyz1234567890"
        matrix = wifi_transfer.encode_qr_matrix(qr_str)
        self.assertGreaterEqual(len(matrix), 33)
        self.assertEqual(len(matrix), len(matrix[0]))


if __name__ == "__main__":
    unittest.main()
