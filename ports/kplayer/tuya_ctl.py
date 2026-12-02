#!/usr/bin/env python3
"""Smart Life / Tuya QR Code Login IoT control engine for KPlayer R36S (US Region).

Uses ONLY the official Tuya Device Sharing protocol (Smart Life QR Code login):
  - QR Login broker: https://apigw.iotbing.com
  - Authenticated API (US Region): https://apigw.tuyaus.com

Zero third-party Python packages are required: includes a verified pure-Python
AES-128-GCM implementation matching NIST SP 800-38D and official tuya_sharing.
User code is entered directly inside the app (saved in tuya_user.txt, chmod 0600)
and tokens are persisted locally in tuya_session.json (chmod 0600).
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import hmac
import json
import os
import re
import secrets
import struct
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid
from pathlib import Path
from typing import Any

TUYA_SHARING_GATEWAY = "https://apigw.iotbing.com"
TUYA_US_ENDPOINT = "https://apigw.tuyaus.com"
TUYA_SHARING_CLIENT_ID = "HA_3y9q4ak7g4ephrvke"
TUYA_SHARING_SCHEMA = "haauthorize"
TUYA_NONCE_ALPHABET = "ABCDEFGHJKMNPQRSTWXYZabcdefhijkmnprstwxyz2345678"
TUYA_ALLOWED_HOSTS = (
    "apigw.iotbing.com",
    "apigw.tuyaus.com",
)

DEVICE_ID_RE = re.compile(r"^[a-zA-Z0-9_-]{6,64}$")
DP_CODE_RE = re.compile(r"^[a-zA-Z0-9_-]{1,48}$")
USER_CODE_RE = re.compile(r"^[a-zA-Z0-9_-]{4,32}$")
QR_TOKEN_RE = re.compile(r"^[a-zA-Z0-9._:-]{8,180}$")

# ==================== Pure-Python AES-128 Block Cipher (NIST FIPS-197) ====================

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
_RCON = (0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1B, 0x36)


def _xtime(a: int) -> int:
    return ((a << 1) ^ 0x1B) & 0xFF if (a & 0x80) else (a << 1)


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


# ==================== Smart Life QR Login (US Region) ====================

def is_allowed_tuya_endpoint(raw_url: str) -> bool:
    try:
        parsed = urllib.parse.urlparse(raw_url.strip())
    except ValueError:
        return False
    if parsed.scheme != "https" or not parsed.hostname:
        return False
    host = parsed.hostname.lower()
    return host in TUYA_ALLOWED_HOSTS


def validate_device_id(device_id: str) -> str:
    clean = device_id.strip()
    if not DEVICE_ID_RE.match(clean):
        raise ValueError("ID de dispositivo Smart Life invalido.")
    return clean


def tuya_sharing_secret(rid: str, sid: str, hash_key: str) -> str:
    """Official tuya_sharing _secret_generating: HMAC-SHA256(key=rid, msg=hash_key[_ecode])[:16]."""
    message = hash_key
    if sid:
        lim = min(len(sid), 16)
        ecode = "".join(sid[ord(sid[i]) % 16] for i in range(lim))
        message += f"_{ecode}"
    return hmac.new(rid.encode("utf-8"), message.encode("utf-8"), hashlib.sha256).hexdigest()[:16]


def tuya_sharing_encrypt(raw_json: str, secret: str) -> str:
    nonce_bytes = "".join(secrets.choice(TUYA_NONCE_ALPHABET) for _ in range(12)).encode("ascii")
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


def load_saved_user_code(gamedir: Path) -> str:
    path = gamedir / "tuya_user.txt"
    if path.is_file():
        try:
            code = path.read_text(encoding="utf-8", errors="ignore").strip()
            if USER_CODE_RE.match(code):
                return code
        except OSError:
            pass
    sess = load_tuya_session(gamedir)
    if sess:
        code = str(sess.get("userCode") or "").strip()
        if USER_CODE_RE.match(code):
            return code
    return ""


def _preserve_owner(tmp: Path, target: Path) -> None:
    try:
        if os.geteuid() == 0 and target.exists():
            st = target.stat()
            if st.st_uid != 0 or st.st_gid != 0:
                os.chown(tmp, st.st_uid, st.st_gid)
    except (AttributeError, OSError):
        pass


def save_user_code(gamedir: Path, user_code: str) -> None:
    clean = user_code.strip()
    if not USER_CODE_RE.match(clean):
        return
    path = gamedir / "tuya_user.txt"
    tmp = gamedir / ".tuya_user.txt.tmp"
    tmp.write_text(clean + "\n", encoding="utf-8")
    try:
        os.chmod(tmp, 0o600)
    except OSError:
        pass
    _preserve_owner(tmp, path)
    tmp.replace(path)
    try:
        os.chmod(path, 0o600)
    except OSError:
        pass


def load_tuya_session(gamedir: Path) -> dict[str, Any] | None:
    path = gamedir / "tuya_session.json"
    if not path.is_file():
        return None
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        if isinstance(data, dict) and data.get("accessToken") and data.get("refreshToken"):
            # Always pin to official US region endpoint per KPlayer configuration
            data["endpoint"] = TUYA_US_ENDPOINT
            return data
    except (OSError, ValueError):
        pass
    return None


def save_tuya_session(gamedir: Path, session: dict[str, Any]) -> None:
    payload = dict(session)
    payload["endpoint"] = TUYA_US_ENDPOINT
    path = gamedir / "tuya_session.json"
    tmp = gamedir / ".tuya_session.json.tmp"
    tmp.write_text(json.dumps(payload, indent=2, ensure_ascii=False), encoding="utf-8")
    try:
        os.chmod(tmp, 0o600)
    except OSError:
        pass
    _preserve_owner(tmp, path)
    tmp.replace(path)
    try:
        os.chmod(path, 0o600)
    except OSError:
        pass
    if payload.get("userCode"):
        save_user_code(gamedir, str(payload["userCode"]))


def clear_tuya_session(gamedir: Path) -> None:
    for fname in ("tuya_session.json", "tuya_qr.txt", "tuya_cache.tsv"):
        try:
            (gamedir / fname).unlink()
        except OSError:
            pass


def _refresh_session_token(
    gamedir: Path,
    session: dict[str, Any],
    timeout_sec: float = 9.0,
) -> bool:
    refreshed = tuya_sharing_request(
        gamedir,
        session,
        "GET",
        f"/v1.0/m/token/{urllib.parse.quote(str(session['refreshToken']), safe='')}",
        skip_refresh=True,
        timeout_sec=timeout_sec,
    )
    rr = refreshed.get("result") if isinstance(refreshed.get("result"), dict) else {}
    if refreshed.get("success") and rr.get("accessToken") and rr.get("refreshToken"):
        session["accessToken"] = str(rr["accessToken"])
        session["refreshToken"] = str(rr["refreshToken"])
        if rr.get("uid"):
            session["uid"] = str(rr["uid"])
        now_ms = int(refreshed.get("t") or int(time.time() * 1000))
        session["expireTimeMs"] = now_ms + int(rr.get("expireTime") or 7200) * 1000
        session["endpoint"] = TUYA_US_ENDPOINT
        save_tuya_session(gamedir, session)
        return True
    return False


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
    exp_ms = int(session.get("expireTimeMs") or 0)
    if not skip_refresh and exp_ms > 0 and exp_ms - 60_000 <= int(time.time() * 1000):
        try:
            _refresh_session_token(gamedir, session, timeout_sec=timeout_sec)
        except Exception:
            pass

    def _exec_once() -> dict[str, Any]:
        rid = str(uuid.uuid4())
        sid = ""
        hash_key = hashlib.md5((rid + str(session["refreshToken"])).encode("utf-8")).hexdigest()
        secret = tuya_sharing_secret(rid, sid, hash_key)

        query_enc = ""
        url = TUYA_US_ENDPOINT + api_path
        if params:
            query_enc = tuya_sharing_encrypt(json.dumps(params, separators=(",", ":")), secret)
            sep = "&" if "?" in api_path else "?"
            url += f"{sep}encdata={urllib.parse.quote(query_enc, safe='')}"

        body_enc = ""
        raw_body: bytes | None = None
        if body:
            body_enc = tuya_sharing_encrypt(json.dumps(body, separators=(",", ":")), secret)
            raw_body = json.dumps({"encdata": body_enc}, separators=(",", ":")).encode("utf-8")

        headers: dict[str, str] = {
            "X-appKey": TUYA_SHARING_CLIENT_ID,
            "X-requestId": rid,
            "X-sid": sid,
            "X-time": str(int(time.time() * 1000)),
        }
        if raw_body is not None:
            headers["Content-Type"] = "application/json"
        if session.get("accessToken"):
            headers["X-token"] = str(session["accessToken"])
        headers["X-sign"] = tuya_sharing_sign(hash_key, query_enc, body_enc, headers)

        req = urllib.request.Request(url, data=raw_body, headers=headers, method=method.upper())
        with urllib.request.urlopen(req, timeout=timeout_sec) as resp:
            data = json.loads(resp.read().decode("utf-8", errors="ignore"))
        if not data.get("success"):
            code_str = str(data.get("code") or "")
            msg_str = str(data.get("msg") or "Erro Smart Life")
            err = RuntimeError(f"({code_str}) {msg_str}" if code_str else msg_str)
            setattr(err, "tuya_code", code_str)
            raise err
        res_val = data.get("result")
        if isinstance(res_val, str) and res_val:
            dec = tuya_sharing_decrypt(res_val, secret)
            try:
                data["result"] = json.loads(dec)
            except ValueError:
                data["result"] = dec
        return data

    try:
        return _exec_once()
    except RuntimeError as exc:
        err_code = str(getattr(exc, "tuya_code", ""))
        err_msg = str(exc).lower()
        if not skip_refresh and (
            err_code in ("1010", "28841001", "1004") or "token" in err_msg or "expired" in err_msg
        ):
            try:
                if _refresh_session_token(gamedir, session, timeout_sec=timeout_sec):
                    return _exec_once()
            except Exception:
                pass
        raise


def qr_start_login(gamedir: Path, user_code: str) -> dict[str, Any]:
    code = user_code.strip()
    if not code:
        code = load_saved_user_code(gamedir)
    if not USER_CODE_RE.match(code):
        raise ValueError(
            "Digite o Codigo do Usuario dentro do app (Smart Life -> Conta e Seguranca -> Codigo do Usuario)."
        )
    save_user_code(gamedir, code)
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
        "region": "us",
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
    now_ms = int(data.get("t") or int(time.time() * 1000))
    session = {
        "userCode": code,
        "username": str(res.get("username") or code),
        "uid": str(res.get("uid") or ""),
        "endpoint": TUYA_US_ENDPOINT,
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
        "region": "us",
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
    write_status_file(gamedir, False, load_saved_user_code(gamedir), "", "")
    return {"ok": True}


# ==================== Device Normalization & Discovery ====================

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


def _extract_list(result: Any) -> list[dict[str, Any]]:
    if isinstance(result, list):
        return [x for x in result if isinstance(x, dict)]
    if isinstance(result, dict):
        for key in ("list", "devices", "homes", "data"):
            val = result.get(key)
            if isinstance(val, list):
                return [x for x in val if isinstance(x, dict)]
    return []


def list_all_devices(gamedir: Path) -> dict[str, Any]:
    qr_session = load_tuya_session(gamedir)
    saved_code = load_saved_user_code(gamedir)
    cloud_error = ""
    merged: dict[str, dict[str, Any]] = {}

    if qr_session:
        try:
            homes_res = tuya_sharing_request(gamedir, qr_session, "GET", "/v1.0/m/life/users/homes")
            homes = _extract_list(homes_res.get("result"))
            for h in homes:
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
                for d in _extract_list(dev_res.get("result")):
                    did = str(d.get("id") or "").strip()
                    if not did:
                        continue
                    status_list = d.get("status") if isinstance(d.get("status"), list) else []
                    cat = str(d.get("category") or "cz")
                    merged[did] = {
                        "id": did,
                        "name": str(d.get("name") or f"Smart {did[-4:]}"),
                        "room": str(d.get("roomName") or home_name),
                        "category": cat,
                        "kind": classify_category(cat),
                        "ip": str(d.get("ip") or ""),
                        "version": "3.3",
                        "online": bool(d.get("online", False)),
                        "source": "smartlife",
                        "status": status_list,
                    }

            if not merged:
                try:
                    fallback_res = tuya_sharing_request(
                        gamedir, qr_session, "GET", "/v1.0/m/life/ha/access/devices"
                    )
                    for d in _extract_list(fallback_res.get("result")):
                        did = str(d.get("id") or "").strip()
                        if not did:
                            continue
                        status_list = d.get("status") if isinstance(d.get("status"), list) else []
                        cat = str(d.get("category") or "cz")
                        merged[did] = {
                            "id": did,
                            "name": str(d.get("name") or f"Smart {did[-4:]}"),
                            "room": str(d.get("roomName") or "Smart Life"),
                            "category": cat,
                            "kind": classify_category(cat),
                            "ip": str(d.get("ip") or ""),
                            "version": "3.3",
                            "online": bool(d.get("online", False)),
                            "source": "smartlife",
                            "status": status_list,
                        }
                except Exception:
                    pass
        except Exception as exc:
            cloud_error = str(exc)

    out_devices = []
    for dev in merged.values():
        p_code, p_val = extract_power_dp(dev.get("status") or [])
        dev["powerCode"] = p_code
        dev["powerOn"] = p_val
        out_devices.append(dev)
    out_devices.sort(key=lambda x: (not x.get("online", False), x.get("name", "").lower()))

    return {
        "ok": True,
        "qrLinked": bool(qr_session),
        "qrUserCode": str(qr_session.get("userCode") or saved_code) if qr_session else saved_code,
        "qrUsername": str(qr_session.get("username") or "") if qr_session else "",
        "region": "us",
        "cloudError": cloud_error,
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
    if not qr_session:
        raise RuntimeError("Conecte sua conta Smart Life pelo QR Code (regiao US) primeiro.")

    tuya_sharing_request(
        gamedir,
        qr_session,
        "POST",
        f"/v1.1/m/thing/{urllib.parse.quote(did, safe='')}/commands",
        body={"commands": clean_cmds},
    )
    for c in clean_cmds:
        cname = str(c.get("code") or "").lower()
        if isinstance(c.get("value"), bool) and ("switch" in cname or cname == "power"):
            update_tsv_cache_power(gamedir, did, bool(c["value"]))
            break
    return {"ok": True, "transport": "smartlife", "id": did, "commands": clean_cmds}


def update_tsv_cache_power(gamedir: Path, device_id: str, power_on: bool) -> None:
    cache = gamedir / "tuya_cache.tsv"
    if not cache.is_file():
        return
    try:
        lines = cache.read_text(encoding="utf-8", errors="ignore").splitlines()
    except OSError:
        return
    changed = False
    out_lines: list[str] = []
    for ln in lines:
        parts = ln.split("\t")
        if len(parts) >= 8 and parts[0] == device_id:
            parts[6] = "1" if power_on else "0"
            out_lines.append("\t".join(parts))
            changed = True
        else:
            out_lines.append(ln)
    if not changed:
        return
    tmp = gamedir / ".tuya_cache.tsv.tmp"
    try:
        tmp.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
        _preserve_owner(tmp, cache)
        tmp.replace(cache)
    except OSError:
        pass


def write_status_file(
    gamedir: Path,
    linked: bool,
    user_code: str,
    username: str,
    error_msg: str,
) -> None:
    st_path = gamedir / "tuya_status.txt"
    tmp = gamedir / ".tuya_status.txt.tmp"
    clean = lambda s: (s or "").replace("\t", " ").replace("\r", " ").replace("\n", " ").strip()
    line = f"{'1' if linked else '0'}\t{clean(user_code)}\t{clean(username)}\t{clean(error_msg)}\n"
    tmp.write_text(line, encoding="utf-8")
    _preserve_owner(tmp, st_path)
    tmp.replace(st_path)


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
            str(d.get("room") or "Smart Life").replace("\t", " "),
            str(d.get("kind") or "plug"),
            str(d.get("ip") or ""),
            "1" if d.get("online") else "0",
            "1" if d.get("powerOn") else "0",
            str(d.get("powerCode") or "switch_1"),
            str(bright),
            str(temp),
            "smartlife",
        ]
        lines.append("\t".join(fields))
    tmp.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8")
    _preserve_owner(tmp, cache)
    tmp.replace(cache)
    write_status_file(
        gamedir,
        bool(result.get("qrLinked")),
        str(result.get("qrUserCode") or ""),
        str(result.get("qrUsername") or ""),
        str(result.get("cloudError") or ""),
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="KPlayer Smart Life QR Login (US) helper")
    parser.add_argument("--gamedir", default=".")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_scan = sub.add_parser("scan")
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
            res = list_all_devices(gamedir)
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
