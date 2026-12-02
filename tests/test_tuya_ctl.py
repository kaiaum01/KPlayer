"""Unit tests for ports/kplayer/tuya_ctl.py (Smart Life US QR-only engine)."""
from __future__ import annotations

import base64
import hashlib
import hmac
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ports" / "kplayer"))
import tuya_ctl  # noqa: E402


class SmartLifeUsQrTests(unittest.TestCase):
    def test_legacy_cloud_openapi_and_lan_code_removed(self) -> None:
        for legacy_attr in (
            "TUYA_UDP_KEY",
            "tuya_cloud_sign",
            "decode_udp_packet",
            "discover_lan",
            "send_lan_dps",
            "load_local_registry",
            "save_local_registry",
            "aes_ecb_encrypt",
            "is_private_lan_ipv4",
        ):
            self.assertFalse(hasattr(tuya_ctl, legacy_attr), f"Legacy symbol still present: {legacy_attr}")
        self.assertEqual(tuya_ctl.TUYA_US_ENDPOINT, "https://apigw.tuyaus.com")
        self.assertEqual(tuya_ctl.TUYA_SHARING_GATEWAY, "https://apigw.iotbing.com")

    def test_pure_python_aes128_gcm_nist_vector_and_official_sharing_secret(self) -> None:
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

        # Verify tuya_sharing_secret matches official tuya-device-sharing-sdk CustomerApi:
        # hmac.new(rid.encode(), message.encode(), sha256).hexdigest()[:16]
        rid = "12345678-1234-4123-8123-123456789abc"
        hash_key = "0123456789abcdef0123456789abcdef"
        expected_no_sid = hmac.new(rid.encode("utf-8"), hash_key.encode("utf-8"), hashlib.sha256).hexdigest()[:16]
        secret = tuya_ctl.tuya_sharing_secret(rid, "", hash_key)
        self.assertEqual(secret, expected_no_sid)
        self.assertEqual(len(secret), 16)

        sid = "abcdef0123456789"
        ecode = "".join(sid[ord(sid[i]) % 16] for i in range(16))
        expected_with_sid = hmac.new(
            rid.encode("utf-8"), f"{hash_key}_{ecode}".encode("utf-8"), hashlib.sha256
        ).hexdigest()[:16]
        self.assertEqual(tuya_ctl.tuya_sharing_secret(rid, sid, hash_key), expected_with_sid)

        # Encrypt/decrypt round-trip
        payload_json = '{"homeId":"987654321"}'
        enc_wire = tuya_ctl.tuya_sharing_encrypt(payload_json, secret)
        nonce_dec = base64.b64decode(enc_wire[:16])
        ct_tag_dec = base64.b64decode(enc_wire[16:])
        single_b64 = base64.b64encode(nonce_dec + ct_tag_dec).decode("ascii")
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

    def test_us_only_endpoint_allowlist_and_qr_v5_smartlife_token(self) -> None:
        self.assertTrue(tuya_ctl.is_allowed_tuya_endpoint("https://apigw.iotbing.com"))
        self.assertTrue(tuya_ctl.is_allowed_tuya_endpoint("https://apigw.tuyaus.com/path"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("https://openapi.tuyaeu.com"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("https://apigw.tuyaeu.com"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("https://apigw.tuyacn.com"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("http://apigw.tuyaus.com"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("https://evil-tuyaus.com"))
        self.assertFalse(tuya_ctl.is_allowed_tuya_endpoint("https://169.254.169.254/latest"))

        import wifi_transfer  # type: ignore

        qr_str = "tuyaSmart--qrLogin?token=AZ_1234567890abcdefghijklmnopqrstuvwxyz1234567890"
        matrix = wifi_transfer.encode_qr_matrix(qr_str)
        self.assertGreaterEqual(len(matrix), 33)
        self.assertEqual(len(matrix), len(matrix[0]))

    def test_user_code_session_pinning_and_device_discovery_with_access_fallback(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            gdir = Path(tmp)
            tuya_ctl.save_user_code(gdir, "USR998877")
            self.assertEqual(tuya_ctl.load_saved_user_code(gdir), "USR998877")
            self.assertTrue((gdir / "tuya_user.txt").is_file())

            # Saving session always normalizes endpoint to US region
            tuya_ctl.save_tuya_session(
                gdir,
                {
                    "userCode": "USR998877",
                    "username": "demo@example.com",
                    "uid": "az123",
                    "endpoint": "https://apigw.tuyaeu.com",
                    "terminalId": "term1",
                    "accessToken": "acc_token_123",
                    "refreshToken": "ref_token_456",
                    "expireTimeMs": 9999999999999,
                },
            )
            sess = tuya_ctl.load_tuya_session(gdir)
            assert sess is not None
            self.assertEqual(sess["endpoint"], "https://apigw.tuyaus.com")

            # Mock Smart Life US home + device responses
            def fake_request(_gdir, _sess, method, api_path, params=None, body=None, skip_refresh=False):
                if api_path == "/v1.0/m/life/users/homes":
                    return {"success": True, "result": [{"ownerId": 1001, "name": "Minha Casa"}]}
                if api_path == "/v1.0/m/life/ha/home/devices":
                    self.assertEqual(params, {"homeId": "1001"})
                    return {
                        "success": True,
                        "result": [
                            {
                                "id": "eb92a4c012345678",
                                "name": "Luz Sala",
                                "category": "dj",
                                "online": True,
                                "status": [
                                    {"code": "switch_led", "value": True},
                                    {"code": "bright_value_v2", "value": 800},
                                ],
                            }
                        ],
                    }
                return {"success": True, "result": []}

            with mock.patch.object(tuya_ctl, "tuya_sharing_request", side_effect=fake_request):
                res = tuya_ctl.list_all_devices(gdir)
                self.assertTrue(res["ok"])
                self.assertTrue(res["qrLinked"])
                self.assertEqual(res["region"], "us")
                self.assertEqual(res["qrUserCode"], "USR998877")
                self.assertEqual(len(res["devices"]), 1)
                self.assertEqual(res["devices"][0]["kind"], "light")
                self.assertEqual(res["devices"][0]["source"], "smartlife")
                self.assertTrue(res["devices"][0]["powerOn"])

                tuya_ctl.write_tsv_cache(gdir, res)
                tsv = (gdir / "tuya_cache.tsv").read_text(encoding="utf-8")
                self.assertIn("Luz Sala", tsv)
                status_txt = (gdir / "tuya_status.txt").read_text(encoding="utf-8")
                self.assertTrue(status_txt.startswith("1\tUSR998877\tdemo@example.com\t"))

            # Fallback to /v1.0/m/life/ha/access/devices when homes list yields 0 devices
            def fake_fallback(_gdir, _sess, method, api_path, params=None, body=None, skip_refresh=False):
                if api_path == "/v1.0/m/life/users/homes":
                    return {"success": True, "result": []}
                if api_path == "/v1.0/m/life/ha/access/devices":
                    return {
                        "success": True,
                        "result": [
                            {
                                "id": "eb11223344556677",
                                "name": "Tomada Quarto",
                                "category": "cz",
                                "online": True,
                                "status": [{"code": "switch_1", "value": False}],
                            }
                        ],
                    }
                return {"success": True, "result": []}

            with mock.patch.object(tuya_ctl, "tuya_sharing_request", side_effect=fake_fallback):
                res_fb = tuya_ctl.list_all_devices(gdir)
                self.assertEqual(len(res_fb["devices"]), 1)
                self.assertEqual(res_fb["devices"][0]["name"], "Tomada Quarto")
                self.assertEqual(res_fb["devices"][0]["kind"], "plug")

    def test_send_device_commands_updates_tsv_cache_power(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            gdir = Path(tmp)
            tuya_ctl.save_tuya_session(
                gdir,
                {
                    "userCode": "USR998877",
                    "username": "demo@example.com",
                    "uid": "az123",
                    "endpoint": "https://apigw.tuyaus.com",
                    "terminalId": "term1",
                    "accessToken": "acc_token_123",
                    "refreshToken": "ref_token_456",
                    "expireTimeMs": 9999999999999,
                },
            )
            (gdir / "tuya_cache.tsv").write_text(
                "eb92a4c012345678\tLuz Sala\tSala\tlight\t\t1\t1\tswitch_led\t800\t1000\tsmartlife\n",
                encoding="utf-8",
            )

            def fake_cmd(_gdir, _sess, method, api_path, params=None, body=None, skip_refresh=False):
                self.assertEqual(method, "POST")
                self.assertIn("eb92a4c012345678", api_path)
                return {"success": True, "result": True}

            with mock.patch.object(tuya_ctl, "tuya_sharing_request", side_effect=fake_cmd):
                res = tuya_ctl.send_device_commands(
                    gdir, "eb92a4c012345678", [{"code": "switch_led", "value": False}]
                )
                self.assertTrue(res["ok"])
                cols = (gdir / "tuya_cache.tsv").read_text(encoding="utf-8").strip().split("\t")
                self.assertEqual(cols[6], "0")

                res_on = tuya_ctl.send_device_commands(
                    gdir, "eb92a4c012345678", [{"code": "switch_led", "value": True}]
                )
                self.assertTrue(res_on["ok"])
                cols = (gdir / "tuya_cache.tsv").read_text(encoding="utf-8").strip().split("\t")
                self.assertEqual(cols[6], "1")


if __name__ == "__main__":
    unittest.main()
