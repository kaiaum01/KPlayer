#!/usr/bin/env python3
"""Tuya Smart / Smart Life IoT discovery and control engine for KPlayer R36S.

Supports BOTH:
  1. Local Wi-Fi LAN UDP discovery (ports 6666 unencrypted v3.1/3.2 and 6667
     AES-128-ECB encrypted v3.3/3.4/3.5) + direct local TCP port 6668 control.
  2. Tuya Cloud OpenAPI v2.0 (HMAC-SHA256 signed REST API) using credentials
     configured in environment variables or ports/kplayer/tuya.cfg.

Zero third-party Python packages are required: includes a verified pure-Python
AES-128-ECB fallback when neither `cryptography` nor `pycryptodome` is present.
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import hmac
import ipaddress
import json
import os
import re
import secrets
import socket
import string
import struct
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid
import zlib
from pathlib import Path
from typing import Any

TUYA_REGIONS: dict[str, str] = {
    "us": "https://openapi.tuyaus.com",
    "eu": "https://openapi.tuyaeu.com",
    "cn": "https://openapi.tuyacn.com",
    "in": "https://openapi.tuyain.com",
}

TUYA_SHARING_GATEWAY = "https://apigw.iotbing.com"
TUYA_SHARING_CLIENT_ID = "HA_3y9q4ak7g4ephrvke"
TUYA_SHARING_SCHEMA = "haauthorize"
TUYA_ALLOWED_ENDPOINT_SUFFIXES = (
    "iotbing.com",
    "tuyaus.com",
    "tuyaeu.com",
    "tuyacn.com",
    "tuyain.com",
)

TUYA_UDP_KEY = hashlib.md5(b"yGAdlopoPVldABfn").digest()
TUYA_PREFIX_55AA = b"\x00\x00\x55\xaa"
TUYA_SUFFIX_AA55 = b"\x00\x00\xaa\x55"
TUYA_PREFIX_6699 = b"\x00\x00\x66\x99"

DEVICE_ID_RE = re.compile(r"^[a-zA-Z0-9_-]{6,64}$")
DP_CODE_RE = re.compile(r"^[a-zA-Z0-9_-]{1,48}$")
USER_CODE_RE = re.compile(r"^[a-zA-Z0-9_-]{4,32}$")
QR_TOKEN_RE = re.compile(r"^[a-zA-Z0-9._:-]{8,128}$")

# ==================== Pure-Python AES-128-ECB (NIST FIPS-197) ====================

_SBOX = (
    0x63, 0x7C, 0x77, 0x7B, 0xF2, 0x6B, 0x6F, 0xC5, 0x30, 0x01, 0x67, 0x2B, 0xFE, 0xD7, 0xAB, 0x76,
    0xCA, 0x82, 0xC9, 0x7D, 0xFA, 0x59, 0x47, 0xF0, 0xAD, 0xD4, 0xA2, 0xAF, 0x9C, 0xA4, 0x72, 0xC0,
    0xB7, 0xFD, 0x93, 0x26, 0x36, 0x3F, 0xF7, 0xCC, 0x34, 0xA5, 0xE5, 0xF1, 0x71, 0xD8, 0x31, 0x15,
    0x04, 0xC7, 0x23, 0xC3, 0x18, 0x96, 0x05, 0x9A, 0x07, 0x12, 0x80, 0xE2, 0xEB, 0x27, 0xB2, 0x75,
    0x09, 0x83, 0x2C, 0x1A, 0x1B, 0x6E, 0x5A, 0xA0, 0x52, 0x3B, 0xD6, 0xB3, 0x29, 0xE3, 0x2F, 0x84,
    0x53, 0xD1, 0x00, 0xED, 0x20, 0xFC, 0xB1, 0x5B, 0x6A, 0xCB, 0xBE, 0x39, 0x4A, 0x4C, 0x58, 0xCF,
    0xD0, 0xEF, 0xAA, 0xFB, 0x43, 0x4D, 0x33, 0x85, 0x45, 0xF9, 0x02, 0x7F, 0x50, 0x3C, 0x9F, 0xA8,
    0x51, 0xA3, 0x40, 0x8F, 0x92, 0x9D, 0x38, 0xF5, 0xBC, 0xB6, 0xDA, 0x21, 0x10, 0xFF, 0xF3, 0xD2,
    0xCD, 0x0C, 0x13, 0xEC, 0x5F, 0x97, 0x44, 0x17, 0xC4, 0xA7, 0x7E, 0x3D, 0x64, 0x5D, 0x19, 0x73,
    0x60, 0x81, 0x4F, 0xDC, 0x22, 0x2A, 0x90, 0x88, 0x46, 0xEE, 0xB8, 0x14, 0xDE, 0x5E, 0x0B, 0xDB,
    0xE0, 0x32, 0x3A, 0x0A, 0x49, 0x06, 0x24, 0x5C, 0xC2, 0xD3, 0xAC, 0x62, 0x91, 0x95, 0xE4, 0x79,
    0xE7, 0xC8, 0x37, 0x6D, 0x8D, 0xD5, 0x4E, 0xA9, 0x6C, 0x56, 0xF4, 0xEA, 0x65, 0x7A, 0xAE, 0x08,
    0xBA, 0x78, 0x25, 0x2E, 0x1C, 0xA6, 0xB4, 0xC6, 0xE8, 0xDD, 0x74, 0x1F, 0x4B, 0xBD, 0x8B, 0x8A,
    0x70, 0x3E, 0xB5, 0x66, 0x48, 0x03, 0xF6, 0x0E, 0x61, 0x35, 0x57, 0xB9, 0x86, 0xC1, 0x1D, 0x9E,
    0xE1, 0xF8, 0x98, 0x11, 0x69, 0xD9, 0x8E, 0x94, 0x9B, 0x1E, 0x87, 0xE9, 0xCE, 0x55, 0x28, 0xDF,
    0x8C, 0xA1, 0x89, 0x0D, 0xBF, 0xE6, 0x42, 0x68, 0x41, 0x99, 0x2D, 0x0F, 0xB0, 0x54, 0xBB, 0x16,
)
_INV_SBOX = [0] * 256
for _i, _v in enumerate(_SBOX):
    _INV_SBOX[_v] = _i
_RCON = (0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1B, 0x36)


def _xtime(a: int) -> int:
    return ((a << 1) ^ 0x1B) & 0xFF if (a & 0x80) else (a << 1)


def _gmul(a: int, b: int) -> int:
    p = 0
    for _ in range(8):
        if b & 1:
            p ^= a
        a = _xtime(a)
        b >>= 1
    return p


def _aes128_expand_key(key: bytes) -> list[list[int]]:
    if len(key) != 16:
        raise ValueError("AES-128 requer chave de 16 bytes")
    w = [list(key[i : i + 4]) for i in range(0, 16, 4)]
    for i in range(4, 44):
        temp = list(w[i - 1])
        if i % 4 == 0:
            temp = [_SBOX[temp[1]] ^ _RCON[i // 4], _SBOX[temp[2]], _SBOX[temp[3]], _SBOX[temp[0]]]
        w.append([w[i - 4][j] ^ temp[j] for j in range(4)])
    return [w[r * 4] + w[r * 4 + 1] + w[r * 4 + 2] + w[r * 4 + 3] for r in range(11)]


def _aes128_encrypt_block(block: bytes, rk: list[list[int]]) -> bytes:
    s = [block[i] ^ rk[0][i] for i in range(16)]
    for rnd in range(1, 11):
        s = [_SBOX[b] for b in s]
        # ShiftRows (column-major state)
        s = [
            s[0], s[5], s[10], s[15],
            s[4], s[9], s[14], s[3],
            s[8], s[13], s[2], s[7],
            s[12], s[1], s[6], s[11],
        ]
        if rnd < 10:
            ns = [0] * 16
            for c in range(4):
                i = c * 4
                a0, a1, a2, a3 = s[i], s[i + 1], s[i + 2], s[i + 3]
                ns[i] = _xtime(a0) ^ _xtime(a1) ^ a1 ^ a2 ^ a3
                ns[i + 1] = a0 ^ _xtime(a1) ^ _xtime(a2) ^ a2 ^ a3
                ns[i + 2] = a0 ^ a1 ^ _xtime(a2) ^ _xtime(a3) ^ a3
                ns[i + 3] = _xtime(a0) ^ a0 ^ a1 ^ a2 ^ _xtime(a3)
            s = ns
        key_r = rk[rnd]
        s = [s[i] ^ key_r[i] for i in range(16)]
    return bytes(s)


def _aes128_decrypt_block(block: bytes, rk: list[list[int]]) -> bytes:
    s = [block[i] ^ rk[10][i] for i in range(16)]
    for rnd in range(9, -1, -1):
        # InvShiftRows
        s = [
            s[0], s[13], s[10], s[7],
            s[4], s[1], s[14], s[11],
            s[8], s[5], s[2], s[15],
            s[12], s[9], s[6], s[3],
        ]
        s = [_INV_SBOX[b] for b in s]
        key_r = rk[rnd]
        s = [s[i] ^ key_r[i] for i in range(16)]
        if rnd > 0:
            ns = [0] * 16
            for c in range(4):
                i = c * 4
                a0, a1, a2, a3 = s[i], s[i + 1], s[i + 2], s[i + 3]
                ns[i] = _gmul(a0, 14) ^ _gmul(a1, 11) ^ _gmul(a2, 13) ^ _gmul(a3, 9)
                ns[i + 1] = _gmul(a0, 9) ^ _gmul(a1, 14) ^ _gmul(a2, 11) ^ _gmul(a3, 13)
                ns[i + 2] = _gmul(a0, 13) ^ _gmul(a1, 9) ^ _gmul(a2, 14) ^ _gmul(a3, 11)
                ns[i + 3] = _gmul(a0, 11) ^ _gmul(a1, 13) ^ _gmul(a2, 9) ^ _gmul(a3, 14)
            s = ns
    return bytes(s)


def pkcs7_pad(data: bytes, block_size: int = 16) -> bytes:
    pad_len = block_size - (len(data) % block_size)
    return data + bytes([pad_len]) * pad_len


def pkcs7_unpad(data: bytes, block_size: int = 16) -> bytes:
    if not data or len(data) % block_size != 0:
        raise ValueError("Dados com padding invalido")
    pad_len = data[-1]
    if pad_len < 1 or pad_len > block_size:
        raise ValueError("Padding PKCS7 fora dos limites")
    if data[-pad_len:] != bytes([pad_len]) * pad_len:
        raise ValueError("Verificacao PKCS7 falhou")
    return data[:-pad_len]


def aes_ecb_encrypt(plaintext: bytes, key: bytes) -> bytes:
    padded = pkcs7_pad(plaintext, 16)
    rk = _aes128_expand_key(key)
    out = bytearray()
    for i in range(0, len(padded), 16):
        out.extend(_aes128_encrypt_block(padded[i : i + 16], rk))
    return bytes(out)


def aes_ecb_decrypt(ciphertext: bytes, key: bytes) -> bytes:
    if not ciphertext or len(ciphertext) % 16 != 0:
        raise ValueError("Ciphertext invalido para AES-128-ECB")
    rk = _aes128_expand_key(key)
    out = bytearray()
    for i in range(0, len(ciphertext), 16):
        out.extend(_aes128_decrypt_block(ciphertext[i : i + 16], rk))
    return pkcs7_unpad(bytes(out), 16)


# ==================== Pure-Python AES-128-GCM (NIST SP 800-38D) ====================

_GCM_R = 0xE1000000000000000000000000000000


def _gcm_mul(x: int, y: int) -> int:
    z = 0
    v = y
    for i in range(127, -1, -1):
        if (x >> i) & 1:
            z ^= v
        if v & 1:
            v = (v >> 1) ^ _GCM_R
        else:
            v >>= 1
    return z


def _ghash(h_int: int, aad: bytes, ct: bytes) -> bytes:
    y = 0
    for data in (aad, ct):
        for off in range(0, len(data), 16):
            blk = data[off : off + 16]
            if len(blk) < 16:
                blk = blk + b"\x00" * (16 - len(blk))
            y = _gcm_mul(y ^ int.from_bytes(blk, "big"), h_int)
    len_blk = struct.pack(">QQ", len(aad) * 8, len(ct) * 8)
    y = _gcm_mul(y ^ int.from_bytes(len_blk, "big"), h_int)
    return y.to_bytes(16, "big")


def _aes128_ctr_xor(data: bytes, rk: list[list[int]], nonce12: bytes) -> bytes:
    out = bytearray(len(data))
    ctr = 2
    for off in range(0, len(data), 16):
        ks = _aes128_encrypt_block(nonce12 + struct.pack(">I", ctr & 0xFFFFFFFF), rk)
        chunk = data[off : off + 16]
        for i, b in enumerate(chunk):
            out[off + i] = b ^ ks[i]
        ctr += 1
    return bytes(out)


def aes128_gcm_encrypt(plaintext: bytes, key: bytes, nonce12: bytes, aad: bytes = b"") -> tuple[bytes, bytes]:
    if len(nonce12) != 12:
        raise ValueError("AES-GCM requer nonce de 12 bytes")
    rk = _aes128_expand_key(key)
    h_int = int.from_bytes(_aes128_encrypt_block(b"\x00" * 16, rk), "big")
    s0 = _aes128_encrypt_block(nonce12 + b"\x00\x00\x00\x01", rk)
    ct = _aes128_ctr_xor(plaintext, rk, nonce12)
    gh = _ghash(h_int, aad, ct)
    tag = bytes(a ^ b for a, b in zip(s0, gh))
    return ct, tag


def aes128_gcm_decrypt(
    ciphertext: bytes, tag: bytes, key: bytes, nonce12: bytes, aad: bytes = b""
) -> bytes:
    if len(nonce12) != 12 or len(tag) != 16:
        raise ValueError("Parametros AES-GCM invalidos")
    rk = _aes128_expand_key(key)
    h_int = int.from_bytes(_aes128_encrypt_block(b"\x00" * 16, rk), "big")
    s0 = _aes128_encrypt_block(nonce12 + b"\x00\x00\x00\x01", rk)
    gh = _ghash(h_int, aad, ciphertext)
    expected = bytes(a ^ b for a, b in zip(s0, gh))
    if not hmac.compare_digest(expected, tag):
        raise ValueError("Tag de autenticacao AES-GCM invalida")
    return _aes128_ctr_xor(ciphertext, rk, nonce12)


# ==================== Tuya Device Sharing SDK (Smart Life QR Login) ====================

def is_allowed_tuya_endpoint(raw_url: str) -> bool:
    try:
        parsed = urllib.parse.urlparse(raw_url.strip())
    except ValueError:
        return False
    if parsed.scheme != "https" or not parsed.hostname:
        return False
    host = parsed.hostname.lower()
    return any(host == s or host.endswith("." + s) for s in TUYA_ALLOWED_ENDPOINT_SUFFIXES)


def tuya_sharing_secret(rid: str, sid: str, hash_key: str) -> str:
    message = rid
    if sid:
        message += sid
    return hmac.new(hash_key.encode("utf-8"), message.encode("utf-8"), hashlib.sha256).hexdigest()[:16]


def tuya_sharing_encrypt(raw_json: str, secret: str) -> str:
    alphabet = string.ascii_letters + string.digits
    nonce_bytes = "".join(secrets.choice(alphabet) for _ in range(12)).encode("ascii")
    ct, tag = aes128_gcm_encrypt(raw_json.encode("utf-8"), secret.encode("utf-8"), nonce_bytes)
    return base64.b64encode(nonce_bytes).decode("ascii") + base64.b64encode(ct + tag).decode("ascii")


def tuya_sharing_decrypt(cipher_b64: str, secret: str) -> str:
    raw = base64.b64decode(cipher_b64)
    if len(raw) < 28:
        raise ValueError("Resposta criptografada invalida")
    nonce, ct, tag = raw[:12], raw[12:-16], raw[-16:]
    return aes128_gcm_decrypt(ct, tag, secret.encode("utf-8"), nonce).decode("utf-8")


def tuya_sharing_sign(hash_key: str, query_enc: str, body_enc: str, headers: dict[str, str]) -> str:
    order = ("X-appKey", "X-requestId", "X-sid", "X-time", "X-token")
    parts = [f"{k}={headers[k]}" for k in order if headers.get(k)]
    sign_str = "||".join(parts)
    if query_enc:
        sign_str += query_enc
    if body_enc:
        sign_str += body_enc
    return hmac.new(hash_key.encode("utf-8"), sign_str.encode("utf-8"), hashlib.sha256).hexdigest()


def load_tuya_session(gamedir: Path) -> dict[str, Any] | None:
    path = gamedir / "tuya_session.json"
    if not path.is_file():
        return None
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        if isinstance(data, dict) and data.get("accessToken") and data.get("refreshToken"):
            ep = str(data.get("endpoint") or TUYA_SHARING_GATEWAY)
            if not is_allowed_tuya_endpoint(ep):
                data["endpoint"] = TUYA_SHARING_GATEWAY
            return data
    except (OSError, ValueError):
        pass
    return None


def save_tuya_session(gamedir: Path, session: dict[str, Any]) -> None:
    path = gamedir / "tuya_session.json"
    tmp = gamedir / ".tuya_session.json.tmp"
    tmp.write_text(json.dumps(session, indent=2, ensure_ascii=False), encoding="utf-8")
    try:
        os.chmod(tmp, 0o600)
    except OSError:
        pass
    tmp.replace(path)
    try:
        os.chmod(path, 0o600)
    except OSError:
        pass


def clear_tuya_session(gamedir: Path) -> None:
    for fname in ("tuya_session.json", "tuya_qr.txt"):
        try:
            (gamedir / fname).unlink()
        except OSError:
            pass


def tuya_sharing_request(
    gamedir: Path,
    session: dict[str, Any],
    method: str,
    api_path: str,
    params: dict[str, Any] | None = None,
    body: dict[str, Any] | None = None,
    skip_refresh: bool = False,
    timeout_sec: float = 9.0,
) -> dict[str, Any]:
    active = dict(session)
    exp_ms = int(active.get("expireTimeMs") or 0)
    if not skip_refresh and exp_ms > 0 and exp_ms - 60_000 <= int(time.time() * 1000):
        try:
            refreshed = tuya_sharing_request(
                gamedir,
                active,
                "GET",
                f"/v1.0/m/token/{urllib.parse.quote(str(active['refreshToken']), safe='')}",
                skip_refresh=True,
                timeout_sec=timeout_sec,
            )
            rr = refreshed.get("result") if isinstance(refreshed.get("result"), dict) else {}
            if refreshed.get("success") and rr.get("accessToken") and rr.get("refreshToken"):
                active["accessToken"] = str(rr["accessToken"])
                active["refreshToken"] = str(rr["refreshToken"])
                if rr.get("uid"):
                    active["uid"] = str(rr["uid"])
                now_ms = int(refreshed.get("t") or int(time.time() * 1000))
                active["expireTimeMs"] = now_ms + int(rr.get("expireTime") or 7200) * 1000
                save_tuya_session(gamedir, active)
        except Exception:
            pass

    rid = str(uuid.uuid4())
    sid = ""
    hash_key = hashlib.md5((rid + str(active["refreshToken"])).encode("utf-8")).hexdigest()
    secret = tuya_sharing_secret(rid, sid, hash_key)

    endpoint = str(active.get("endpoint") or TUYA_SHARING_GATEWAY).rstrip("/")
    if not is_allowed_tuya_endpoint(endpoint):
        endpoint = TUYA_SHARING_GATEWAY

    query_enc = ""
    url = endpoint + api_path
    if params:
        query_enc = tuya_sharing_encrypt(json.dumps(params, separators=(",", ":")), secret)
        sep = "&" if "?" in api_path else "?"
        url += f"{sep}encdata={urllib.parse.quote(query_enc, safe='')}"

    body_enc = ""
    raw_body: bytes | None = None
    if body:
        body_enc = tuya_sharing_encrypt(json.dumps(body, separators=(",", ":")), secret)
        raw_body = json.dumps({"encdata": body_enc}, separators=(",", ":")).encode("utf-8")

    headers = {
        "X-appKey": TUYA_SHARING_CLIENT_ID,
        "X-requestId": rid,
        "X-sid": sid,
        "X-time": str(int(time.time() * 1000)),
        "Content-Type": "application/json",
    }
    if active.get("accessToken"):
        headers["X-token"] = str(active["accessToken"])
    headers["X-sign"] = tuya_sharing_sign(hash_key, query_enc, body_enc, headers)

    req = urllib.request.Request(url, data=raw_body, headers=headers, method=method.upper())
    with urllib.request.urlopen(req, timeout=timeout_sec) as resp:
        data = json.loads(resp.read().decode("utf-8", errors="ignore"))
    if not data.get("success"):
        raise RuntimeError(str(data.get("msg") or "Erro Smart Life"))
    res_val = data.get("result")
    if isinstance(res_val, str) and res_val:
        dec = tuya_sharing_decrypt(res_val, secret)
        try:
            data["result"] = json.loads(dec)
        except ValueError:
            data["result"] = dec
    return data


def qr_start_login(gamedir: Path, user_code: str) -> dict[str, Any]:
    code = user_code.strip()
    if not code:
        code = load_tuya_config(gamedir).get("user_code", "").strip()
    if not USER_CODE_RE.match(code):
        raise ValueError(
            "Defina user_code= em tuya.cfg (Smart Life -> Conta e Seguranca -> Codigo do Usuario)."
        )
    url = (
        f"{TUYA_SHARING_GATEWAY}/v1.0/m/life/home-assistant/qrcode/tokens"
        f"?clientid={urllib.parse.quote(TUYA_SHARING_CLIENT_ID, safe='')}"
        f"&usercode={urllib.parse.quote(code, safe='')}"
        f"&schema={urllib.parse.quote(TUYA_SHARING_SCHEMA, safe='')}"
    )
    req = urllib.request.Request(url, data=b"", method="POST")
    with urllib.request.urlopen(req, timeout=9.0) as resp:
        data = json.loads(resp.read().decode("utf-8", errors="ignore"))
    qr_token = str((data.get("result") or {}).get("qrcode") or "").strip()
    if not data.get("success") or not qr_token:
        raise RuntimeError(str(data.get("msg") or "Codigo do Usuario nao aceito pelo Smart Life."))

    qr_content = f"tuyaSmart--qrLogin?token={qr_token}"
    matrix: list[str] = []
    try:
        import wifi_transfer  # type: ignore
        matrix = wifi_transfer.encode_qr_matrix(qr_content)
    except Exception:
        matrix = []

    qr_file = gamedir / "tuya_qr.txt"
    tmp = gamedir / ".tuya_qr.txt.tmp"
    lines = [f"{qr_token}\t{code}\t{qr_content}"] + matrix
    tmp.write_text("\n".join(lines) + "\n", encoding="utf-8")
    tmp.replace(qr_file)
    return {
        "ok": True,
        "qrToken": qr_token,
        "userCode": code,
        "qrContent": qr_content,
        "matrixSize": len(matrix),
    }


def qr_poll_login(gamedir: Path, token: str, user_code: str) -> dict[str, Any]:
    tok = token.strip()
    code = user_code.strip()
    if not QR_TOKEN_RE.match(tok) or not USER_CODE_RE.match(code):
        raise ValueError("Parametros de QR Code invalidos.")
    url = (
        f"{TUYA_SHARING_GATEWAY}/v1.0/m/life/home-assistant/qrcode/tokens/"
        f"{urllib.parse.quote(tok, safe='')}"
        f"?clientid={urllib.parse.quote(TUYA_SHARING_CLIENT_ID, safe='')}"
        f"&usercode={urllib.parse.quote(code, safe='')}"
    )
    req = urllib.request.Request(url, method="GET")
    with urllib.request.urlopen(req, timeout=8.0) as resp:
        data = json.loads(resp.read().decode("utf-8", errors="ignore"))
    res = data.get("result") if isinstance(data.get("result"), dict) else {}
    if not data.get("success") or not res.get("access_token") or not res.get("refresh_token"):
        return {
            "ok": True,
            "confirmed": False,
            "message": str(data.get("msg") or "Aguardando leitura no app Smart Life..."),
        }
    raw_ep = str(res.get("endpoint") or TUYA_SHARING_GATEWAY).strip()
    ep = raw_ep.rstrip("/") if is_allowed_tuya_endpoint(raw_ep) else TUYA_SHARING_GATEWAY
    now_ms = int(data.get("t") or int(time.time() * 1000))
    session = {
        "userCode": code,
        "username": str(res.get("username") or code),
        "uid": str(res.get("uid") or ""),
        "endpoint": ep,
        "terminalId": str(res.get("terminal_id") or ""),
        "accessToken": str(res["access_token"]),
        "refreshToken": str(res["refresh_token"]),
        "expireTimeMs": now_ms + int(res.get("expire_time") or 7200) * 1000,
    }
    save_tuya_session(gamedir, session)
    try:
        (gamedir / "tuya_qr.txt").unlink()
    except OSError:
        pass
    return {
        "ok": True,
        "confirmed": True,
        "userCode": session["userCode"],
        "username": session["username"],
    }


def qr_logout(gamedir: Path) -> dict[str, Any]:
    session = load_tuya_session(gamedir)
    if session and session.get("terminalId"):
        try:
            tuya_sharing_request(
                gamedir,
                session,
                "POST",
                "/v1.0/m/token/terminal/expire",
                body={
                    "accessToken": session["accessToken"],
                    "terminalId": session["terminalId"],
                },
            )
        except Exception:
            pass
    clear_tuya_session(gamedir)
    return {"ok": True}


# ==================== Validation & Config ====================

def is_private_lan_ipv4(ip: str) -> bool:
    try:
        addr = ipaddress.IPv4Address(ip.strip())
        if addr.is_loopback or addr.is_link_local or addr.is_multicast or addr.is_unspecified:
            return False
        return addr.is_private
    except ValueError:
        return False


def validate_device_id(device_id: str) -> str:
    clean = device_id.strip()
    if not DEVICE_ID_RE.match(clean):
        raise ValueError("ID de dispositivo Tuya invalido.")
    return clean


def load_tuya_config(gamedir: Path) -> dict[str, str]:
    cfg = {
        "user_code": os.environ.get("TUYA_USER_CODE", "").strip(),
        "client_id": os.environ.get("TUYA_CLIENT_ID", "").strip(),
        "client_secret": os.environ.get("TUYA_CLIENT_SECRET", "").strip(),
        "region": os.environ.get("TUYA_REGION", "us").strip().lower() or "us",
        "uid": os.environ.get("TUYA_UID", "").strip(),
    }
    cfg_path = gamedir / "tuya.cfg"
    if cfg_path.is_file():
        try:
            for raw in cfg_path.read_text(encoding="utf-8", errors="ignore").splitlines():
                line = raw.strip()
                if not line or line.startswith("#") or "=" not in line:
                    continue
                k, v = line.split("=", 1)
                k = k.strip().lower()
                v = v.strip()
                if k in cfg and v and not cfg[k]:
                    cfg[k] = v
        except OSError:
            pass
    if cfg["region"] not in TUYA_REGIONS:
        cfg["region"] = "us"
    return cfg


def load_local_registry(gamedir: Path) -> list[dict[str, Any]]:
    path = gamedir / "tuya_devices.json"
    if not path.is_file():
        return []
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        if isinstance(data, list):
            return [d for d in data if isinstance(d, dict) and d.get("id")]
    except (OSError, ValueError):
        pass
    return []


def save_local_registry(gamedir: Path, devices: list[dict[str, Any]]) -> None:
    path = gamedir / "tuya_devices.json"
    tmp = gamedir / ".tuya_devices.json.tmp"
    tmp.write_text(json.dumps(devices, indent=2, ensure_ascii=False), encoding="utf-8")
    tmp.replace(path)


# ==================== Tuya LAN UDP Discovery (6666 / 6667) ====================

def decode_udp_packet(packet: bytes) -> dict[str, Any] | None:
    """Decode a Tuya UDP discovery frame (ports 6666 plain / 6667 AES-ECB)."""
    if len(packet) < 28:
        return None
    if packet[:4] == TUYA_PREFIX_55AA and packet[-4:] == TUYA_SUFFIX_AA55:
        # 16-byte header + payload + 8-byte CRC/suffix (20 bytes before JSON or 16+4)
        payload = packet[20:-8]
        raw_json: bytes | None = None
        if payload.startswith(b"{"):
            raw_json = payload
        else:
            try:
                raw_json = aes_ecb_decrypt(payload, TUYA_UDP_KEY)
            except ValueError:
                return None
        try:
            obj = json.loads(raw_json.decode("utf-8", errors="ignore").strip("\x00 "))
            if isinstance(obj, dict) and (obj.get("gwId") or obj.get("ip")):
                return obj
        except ValueError:
            return None
    return None


def discover_lan_devices(timeout_sec: float = 2.0) -> list[dict[str, Any]]:
    """Listen on UDP ports 6666 and 6667 for Tuya Smart LAN broadcast beacons."""
    found: dict[str, dict[str, Any]] = {}
    sockets: list[socket.socket] = []
    for port in (6666, 6667):
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            if hasattr(socket, "SO_REUSEPORT"):
                try:
                    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
                except OSError:
                    pass
            s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            s.setblocking(False)
            s.bind(("", port))
            sockets.append(s)
        except OSError:
            s.close()

    if not sockets:
        return []

    deadline = time.monotonic() + max(0.3, min(timeout_sec, 6.0))
    try:
        import select
        while time.monotonic() < deadline:
            rem = max(0.05, deadline - time.monotonic())
            readable, _, _ = select.select(sockets, [], [], min(0.25, rem))
            for sock in readable:
                try:
                    data, addr = sock.recvfrom(4096)
                except OSError:
                    continue
                parsed = decode_udp_packet(data)
                if not parsed:
                    continue
                dev_id = str(parsed.get("gwId") or parsed.get("devId") or "").strip()
                ip = str(parsed.get("ip") or addr[0]).strip()
                if not dev_id or not is_private_lan_ipv4(ip):
                    continue
                found[dev_id] = {
                    "id": dev_id,
                    "ip": ip,
                    "version": str(parsed.get("version") or "3.3"),
                    "productKey": str(parsed.get("productKey") or ""),
                    "online": True,
                    "source": "lan",
                }
    finally:
        for s in sockets:
            s.close()

    return list(found.values())


# ==================== Tuya LAN TCP Control (Port 6668, v3.3 / v3.1) ====================

def build_lan_frame(cmd: int, payload: bytes, seq: int = 1) -> bytes:
    body = struct.pack(">IIII", 0x000055AA, seq, cmd, len(payload) + 8) + payload
    crc = zlib.crc32(body) & 0xFFFFFFFF
    return body + struct.pack(">II", crc, 0x0000AA55)


def lan_send_dps(
    ip: str,
    device_id: str,
    local_key: str,
    dps: dict[str, Any],
    version: str = "3.3",
    timeout_sec: float = 3.0,
) -> dict[str, Any]:
    if not is_private_lan_ipv4(ip):
        raise ValueError("IP precisa ser um endereco privado da rede local.")
    dev_id = validate_device_id(device_id)
    key_bytes = local_key.encode("utf-8")
    if len(key_bytes) != 16:
        raise ValueError("Local key do dispositivo precisa ter 16 caracteres.")

    payload_obj = {
        "gwId": dev_id,
        "devId": dev_id,
        "uid": dev_id,
        "t": str(int(time.time())),
        "dps": dps,
    }
    raw_json = json.dumps(payload_obj, separators=(",", ":")).encode("utf-8")

    if version.startswith("3.1"):
        enc = base64.b64encode(aes_ecb_encrypt(raw_json, key_bytes))
        md5_hex = hashlib.md5(
            b"data=" + enc + b"||lpv=3.1||" + key_bytes
        ).hexdigest()[8:24].encode("ascii")
        wire_payload = b"3.1" + md5_hex + enc
    else:
        enc = aes_ecb_encrypt(raw_json, key_bytes)
        wire_payload = b"3.3" + (b"\x00" * 12) + enc

    frame = build_lan_frame(0x07, wire_payload, seq=1)
    with socket.create_connection((ip, 6668), timeout=timeout_sec) as sock:
        sock.settimeout(timeout_sec)
        sock.sendall(frame)
        try:
            resp = sock.recv(4096)
        except socket.timeout:
            resp = b""
    return {"ok": True, "ip": ip, "id": dev_id, "bytes_ack": len(resp)}


# ==================== Tuya Cloud OpenAPI v2.0 ====================

def tuya_cloud_sign(
    client_id: str,
    client_secret: str,
    method: str,
    path_with_query: str,
    body_str: str = "",
    access_token: str = "",
    timestamp_ms: str | None = None,
    nonce: str = "",
) -> tuple[str, str]:
    t = timestamp_ms or str(int(time.time() * 1000))
    content_hash = hashlib.sha256(body_str.encode("utf-8")).hexdigest()
    string_to_sign = f"{method.upper()}\n{content_hash}\n\n{path_with_query}"
    sign_payload = f"{client_id}{access_token}{t}{nonce}{string_to_sign}"
    sign = hmac.new(
        client_secret.encode("utf-8"),
        sign_payload.encode("utf-8"),
        hashlib.sha256,
    ).hexdigest().upper()
    return sign, t


def tuya_cloud_request(
    cfg: dict[str, str],
    method: str,
    path_with_query: str,
    body: dict[str, Any] | None = None,
    access_token: str = "",
    timeout_sec: float = 8.0,
) -> dict[str, Any]:
    base_url = TUYA_REGIONS.get(cfg.get("region", "us"), TUYA_REGIONS["us"])
    body_str = json.dumps(body, separators=(",", ":")) if body is not None else ""
    sign, t = tuya_cloud_sign(
        cfg["client_id"],
        cfg["client_secret"],
        method,
        path_with_query,
        body_str=body_str,
        access_token=access_token,
    )
    headers = {
        "client_id": cfg["client_id"],
        "sign": sign,
        "t": t,
        "sign_method": "HMAC-SHA256",
        "Content-Type": "application/json",
    }
    if access_token:
        headers["access_token"] = access_token
    req = urllib.request.Request(
        base_url + path_with_query,
        data=body_str.encode("utf-8") if body is not None else None,
        headers=headers,
        method=method.upper(),
    )
    with urllib.request.urlopen(req, timeout=timeout_sec) as resp:
        return json.loads(resp.read().decode("utf-8", errors="ignore"))


def tuya_cloud_get_token(cfg: dict[str, str]) -> str:
    res = tuya_cloud_request(cfg, "GET", "/v1.0/token?grant_type=1")
    if not res.get("success") or not isinstance(res.get("result"), dict):
        raise RuntimeError(res.get("msg") or "Falha ao autenticar no Tuya Cloud")
    return str(res["result"].get("access_token") or "")


def classify_category(cat: str) -> str:
    c = (cat or "").lower()
    if c in {"dj", "dd", "fwd", "xdd", "dc", "tgq", "tgkg"}:
        return "light"
    if c in {"cz", "pc", "kg", "tdq", "dlq"}:
        return "plug"
    if c in {"kt", "wk", "fs", "cs", "qn", "kj"}:
        return "climate"
    if c in {"wsdcg", "pir", "mcs", "rqbj", "ywbj", "sj", "ldcg"}:
        return "sensor"
    return "other"


def extract_power_dp(status_list: list[dict[str, Any]]) -> tuple[str, bool]:
    for code in ("switch_led", "switch_1", "switch", "Power", "power"):
        for item in status_list:
            if item.get("code") == code and isinstance(item.get("value"), bool):
                return code, bool(item["value"])
    for item in status_list:
        c = str(item.get("code") or "")
        if "switch" in c.lower() and isinstance(item.get("value"), bool):
            return c, bool(item["value"])
    return "switch_1", False


def list_all_devices(gamedir: Path, scan_lan: bool = True) -> dict[str, Any]:
    cfg = load_tuya_config(gamedir)
    cloud_configured = bool(cfg["client_id"] and cfg["client_secret"])
    qr_session = load_tuya_session(gamedir)
    cloud_error = ""
    merged: dict[str, dict[str, Any]] = {}

    # 1. Load saved local registry first
    for item in load_local_registry(gamedir):
        did = str(item.get("id") or "")
        if not did:
            continue
        merged[did] = {
            "id": did,
            "name": str(item.get("name") or f"Smart {did[-4:]}"),
            "room": str(item.get("room") or "Casa"),
            "category": str(item.get("category") or "cz"),
            "kind": classify_category(str(item.get("category") or "cz")),
            "ip": str(item.get("ip") or ""),
            "version": str(item.get("version") or "3.3"),
            "online": bool(item.get("online", False)),
            "hasLocalKey": bool(item.get("local_key")),
            "source": str(item.get("source") or "local"),
            "status": item.get("status") if isinstance(item.get("status"), list) else [],
        }

    # 1b. Fetch Smart Life QR-linked devices if session exists
    if qr_session:
        try:
            homes_res = tuya_sharing_request(gamedir, qr_session, "GET", "/v1.0/m/life/users/homes")
            homes = homes_res.get("result") if isinstance(homes_res.get("result"), list) else []
            for h in homes:
                if not isinstance(h, dict):
                    continue
                home_id = h.get("ownerId") or h.get("homeId") or h.get("id")
                home_name = str(h.get("name") or "Smart Life")
                if not home_id:
                    continue
                dev_res = tuya_sharing_request(
                    gamedir,
                    qr_session,
                    "GET",
                    "/v1.0/m/life/ha/home/devices",
                    params={"homeId": str(home_id)},
                )
                dev_list = dev_res.get("result") if isinstance(dev_res.get("result"), list) else []
                for d in dev_list:
                    if not isinstance(d, dict):
                        continue
                    did = str(d.get("id") or "")
                    if not did:
                        continue
                    status_list = d.get("status") if isinstance(d.get("status"), list) else []
                    cat = str(d.get("category") or "cz")
                    prev = merged.get(did, {})
                    merged[did] = {
                        "id": did,
                        "name": str(d.get("name") or prev.get("name") or f"Smart {did[-4:]}"),
                        "room": str(d.get("roomName") or prev.get("room") or home_name),
                        "category": cat,
                        "kind": classify_category(cat),
                        "ip": prev.get("ip") or str(d.get("ip") or ""),
                        "version": prev.get("version") or "3.3",
                        "online": bool(d.get("online", False)),
                        "hasLocalKey": bool(d.get("localKey") or d.get("local_key") or prev.get("hasLocalKey")),
                        "source": "smartlife",
                        "status": status_list,
                    }
        except Exception as exc:
            cloud_error = str(exc)

    # 2. Fetch Tuya Cloud OpenAPI v2.0 devices if credentials exist
    if cloud_configured:
        try:
            token = tuya_cloud_get_token(cfg)
            if cfg["uid"]:
                path = f"/v1.0/users/{urllib.parse.quote(cfg['uid'], safe='')}/devices"
            else:
                path = "/v1.0/iot-03/devices?page_no=1&page_size=50"
            resp = tuya_cloud_request(cfg, "GET", path, access_token=token)
            raw_list: list[dict[str, Any]] = []
            if resp.get("success"):
                res_obj = resp.get("result")
                if isinstance(res_obj, list):
                    raw_list = res_obj
                elif isinstance(res_obj, dict) and isinstance(res_obj.get("list"), list):
                    raw_list = res_obj["list"]
            else:
                cloud_error = str(resp.get("msg") or "Erro na API Tuya Cloud")
            for d in raw_list:
                did = str(d.get("id") or "")
                if not did:
                    continue
                status_list = d.get("status") if isinstance(d.get("status"), list) else []
                cat = str(d.get("category") or "cz")
                prev = merged.get(did, {})
                merged[did] = {
                    "id": did,
                    "name": str(d.get("name") or prev.get("name") or f"Tuya {did[-4:]}"),
                    "room": prev.get("room") or "Tuya Cloud",
                    "category": cat,
                    "kind": classify_category(cat),
                    "ip": prev.get("ip") or str(d.get("ip") or ""),
                    "version": prev.get("version") or "3.3",
                    "online": bool(d.get("online", False)),
                    "hasLocalKey": bool(d.get("local_key") or prev.get("hasLocalKey")),
                    "source": "cloud",
                    "status": status_list,
                }
        except Exception as exc:
            cloud_error = str(exc)

    # 3. Real UDP 6666/6667 LAN discovery
    lan_count = 0
    if scan_lan:
        for d in discover_lan_devices(timeout_sec=1.6):
            lan_count += 1
            did = d["id"]
            if did in merged:
                merged[did]["ip"] = d["ip"]
                merged[did]["version"] = d["version"]
                merged[did]["online"] = True
                if merged[did]["source"] == "cloud":
                    merged[did]["source"] = "cloud+lan"
            else:
                merged[did] = {
                    "id": did,
                    "name": f"Tuya {did[-4:].upper()}",
                    "room": "Rede Local",
                    "category": "cz",
                    "kind": "plug",
                    "ip": d["ip"],
                    "version": d["version"],
                    "online": True,
                    "hasLocalKey": False,
                    "source": "lan",
                    "status": [],
                }

    out_devices = []
    for dev in merged.values():
        p_code, p_val = extract_power_dp(dev.get("status") or [])
        dev["powerCode"] = p_code
        dev["powerOn"] = p_val
        out_devices.append(dev)
    out_devices.sort(key=lambda x: (not x.get("online", False), x.get("name", "").lower()))

    return {
        "ok": True,
        "cloudConfigured": cloud_configured,
        "qrLinked": bool(qr_session),
        "qrUserCode": str(qr_session.get("userCode") or "") if qr_session else "",
        "qrUsername": str(qr_session.get("username") or "") if qr_session else "",
        "region": cfg["region"],
        "cloudError": cloud_error,
        "lanDiscovered": lan_count,
        "devices": out_devices,
    }


def send_device_commands(
    gamedir: Path,
    device_id: str,
    commands: list[dict[str, Any]],
) -> dict[str, Any]:
    did = validate_device_id(device_id)
    clean_cmds: list[dict[str, Any]] = []
    for c in commands:
        code = str(c.get("code") or "").strip()
        if not DP_CODE_RE.match(code):
            raise ValueError(f"Codigo DP invalido: {code}")
        val = c.get("value")
        if not isinstance(val, (bool, int, float, str)):
            raise ValueError(f"Valor invalido para {code}")
        clean_cmds.append({"code": code, "value": val})
    if not clean_cmds:
        raise ValueError("Nenhum comando informado.")

    qr_session = load_tuya_session(gamedir)
    if qr_session:
        tuya_sharing_request(
            gamedir,
            qr_session,
            "POST",
            f"/v1.1/m/thing/{urllib.parse.quote(did, safe='')}/commands",
            body={"commands": clean_cmds},
        )
        return {"ok": True, "transport": "smartlife", "id": did, "commands": clean_cmds}

    cfg = load_tuya_config(gamedir)
    if cfg["client_id"] and cfg["client_secret"]:
        token = tuya_cloud_get_token(cfg)
        resp = tuya_cloud_request(
            cfg,
            "POST",
            f"/v1.0/iot-03/devices/{urllib.parse.quote(did, safe='')}/commands",
            body={"commands": clean_cmds},
            access_token=token,
        )
        if not resp.get("success"):
            raise RuntimeError(resp.get("msg") or "Tuya Cloud recusou o comando")
        return {"ok": True, "transport": "cloud", "id": did, "commands": clean_cmds}

    # Try local LAN TCP 6668 using local registry
    reg = load_local_registry(gamedir)
    target = next((d for d in reg if str(d.get("id")) == did), None)
    if target and target.get("ip") and target.get("local_key"):
        dps_map: dict[str, Any] = {}
        for idx, c in enumerate(clean_cmds, start=1):
            code = c["code"]
            if code.isdigit():
                dps_map[code] = c["value"]
            elif code in ("switch_led", "switch_1", "switch"):
                dps_map["1"] = bool(c["value"])
            elif code in ("bright_value_v2", "bright_value"):
                dps_map["22"] = int(c["value"])
            elif code in ("temp_value_v2", "temp_value"):
                dps_map["23"] = int(c["value"])
            elif code == "work_mode":
                dps_map["21"] = str(c["value"])
            elif code in ("countdown_1", "countdown"):
                dps_map["9"] = int(c["value"])
            else:
                dps_map[str(idx)] = c["value"]
        res = lan_send_dps(
            str(target["ip"]),
            did,
            str(target["local_key"]),
            dps_map,
            version=str(target.get("version") or "3.3"),
        )
        return {"ok": True, "transport": "lan", "id": did, "lan": res, "commands": clean_cmds}

    raise RuntimeError(
        "Configure TUYA_CLIENT_ID / TUYA_CLIENT_SECRET (ou tuya.cfg) para controle via Cloud, "
        "ou cadastre IP + local_key do dispositivo em tuya_devices.json para controle LAN."
    )


def write_tsv_cache(gamedir: Path, result: dict[str, Any]) -> None:
    cache = gamedir / "tuya_cache.tsv"
    tmp = gamedir / ".tuya_cache.tsv.tmp"
    lines = []
    for d in result.get("devices", []):
        st_map = {str(s.get("code")): s.get("value") for s in (d.get("status") or []) if isinstance(s, dict)}
        bright = int(st_map.get("bright_value_v2", st_map.get("bright_value", 0)) or 0)
        temp = int(st_map.get("temp_value_v2", st_map.get("temp_set", 0)) or 0)
        fields = [
            str(d.get("id") or ""),
            str(d.get("name") or "").replace("\t", " "),
            str(d.get("room") or "Casa").replace("\t", " "),
            str(d.get("kind") or "plug"),
            str(d.get("ip") or ""),
            "1" if d.get("online") else "0",
            "1" if d.get("powerOn") else "0",
            str(d.get("powerCode") or "switch_1"),
            str(bright),
            str(temp),
            str(d.get("source") or "lan"),
        ]
        lines.append("\t".join(fields))
    tmp.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8")
    tmp.replace(cache)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="KPlayer Tuya Smart IoT helper")
    parser.add_argument("--gamedir", default=".")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_scan = sub.add_parser("scan")
    p_scan.add_argument("--no-lan", action="store_true")
    p_scan.add_argument("--tsv", action="store_true")

    p_set = sub.add_parser("set")
    p_set.add_argument("--id", required=True)
    p_set.add_argument("--code", required=True)
    p_set.add_argument("--value", required=True)
    p_set.add_argument("--type", choices=["bool", "int", "str"], default="bool")

    p_qrs = sub.add_parser("qr-start")
    p_qrs.add_argument("--user-code", default="")

    p_qrp = sub.add_parser("qr-poll")
    p_qrp.add_argument("--token", required=True)
    p_qrp.add_argument("--user-code", required=True)

    sub.add_parser("qr-logout")

    args = parser.parse_args(argv)
    gamedir = Path(args.gamedir).resolve()

    try:
        if args.cmd == "scan":
            res = list_all_devices(gamedir, scan_lan=not args.no_lan)
            if args.tsv:
                write_tsv_cache(gamedir, res)
            print(json.dumps(res, ensure_ascii=False))
            return 0
        if args.cmd == "set":
            if args.type == "bool":
                val: Any = args.value.strip().lower() in ("1", "true", "on", "yes")
            elif args.type == "int":
                val = int(args.value)
            else:
                val = args.value
            res = send_device_commands(gamedir, args.id, [{"code": args.code, "value": val}])
            print(json.dumps(res, ensure_ascii=False))
            return 0
        if args.cmd == "qr-start":
            res = qr_start_login(gamedir, args.user_code)
            print(json.dumps(res, ensure_ascii=False))
            return 0
        if args.cmd == "qr-poll":
            res = qr_poll_login(gamedir, args.token, args.user_code)
            print(json.dumps(res, ensure_ascii=False))
            return 0 if res.get("confirmed") else 2
        if args.cmd == "qr-logout":
            res = qr_logout(gamedir)
            print(json.dumps(res, ensure_ascii=False))
            return 0
    except Exception as exc:
        print(json.dumps({"ok": False, "error": str(exc)}, ensure_ascii=False))
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
