#!/usr/bin/env python3
"""PIN-protected file manager for the R36S storage volumes on the local network."""
from __future__ import annotations

import argparse
import json
import os
import re
import secrets
import shutil
import signal
import socket
import sys
import threading
import time
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any
from urllib.parse import parse_qs, quote, urlparse

DEFAULT_PORT = 8088
MAX_UPLOAD_BYTES = 512 * 1024 * 1024  # 512 MiB
CHUNK_SIZE = 65536

ALLOWED_EXTENSIONS = {
    ".mp3", ".flac", ".ogg", ".wav", ".m4a", ".aac", ".opus", ".wma",
    ".mp4", ".mkv", ".avi", ".mov", ".webm", ".ts", ".m4v", ".3gp",
    ".pdf", ".m3u", ".m3u8", ".pls", ".lrc", ".srt", ".vtt", ".jpg", ".jpeg", ".png",
}

CATEGORY_LABELS = {
    "music": "Músicas",
    "videos": "Vídeos",
    "pdfs": "Documentos PDF",
    "playlists": "Playlists (.m3u)",
    "iptv": "Listas IPTV (.m3u)",
    "radios": "Rádios (.m3u)",
}


def detect_lan_ip() -> str:
    """Return the active LAN IPv4 address (never sends packets)."""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect(("10.255.255.255", 1))
            ip = s.getsockname()[0]
            if ip and not ip.startswith("127."):
                return ip
    except OSError:
        pass
    try:
        host_ip = socket.gethostbyname(socket.gethostname())
        if host_ip and not host_ip.startswith("127."):
            return host_ip
    except OSError:
        pass
    return "127.0.0.1"


def youtube_report(gamedir: Path) -> str:
    allowed = set(("MUSIC VIDEO PYZ ARM MISSING FORMAT LOGIN TLS PERMISSION SPACE JS HTTP TIMEOUT "
                   "UNAVAILABLE RESOLVER RUNTIME EMPTY SINGLE SEPARATE H264 VP9 AAC OPUS STREAM "
                   "INTERRUPTED NETWORK OPEN AUDIO_ERROR SPAWN READY EXIT PCM FRAMES FEED SEARCH FAILED").split())
    lines = ["K Player 3.2.4 • YouTube", "Python " + sys.version.split()[0]]
    for name in ("kp-ffmpeg", "qjs", "yt-dlp", "yt-core.pyz"):
        path = gamedir / name
        ok = path.is_file() and os.access(path, os.R_OK if name.endswith(".pyz") else os.X_OK)
        lines.append(name + (" OK" if ok else " indisponível"))
    events = []
    path = gamedir / ".youtube-diagnostic"
    try:
        if path.is_file() and not path.is_symlink():
            with path.open("rb") as log:
                for line in log.read(16448).decode("ascii", "replace").splitlines():
                    match = re.fullmatch(r"YT ([A-Z0-9_]+) (-?[0-9]{1,12})", line)
                    if match and match[1] in allowed:
                        events.append(match[1] + " " + match[2])
    except OSError:
        pass
    return "\n".join(lines + (events or ["Sem registro. Tente reproduzir e abra o relatório de novo."]))


def resolve_category_dirs(gamedir: Path) -> dict[str, Path]:
    """Map safe upload categories to writable R36S or gamedir directories."""
    roms_base: Path | None = None
    for cand in (Path("/roms2"), Path("/roms")):
        if cand.is_dir() and os.access(cand, os.W_OK):
            roms_base = cand
            break

    media_root = gamedir / "midias"
    mapping = {
        "music": (roms_base / "music") if roms_base else (media_root / "musicas"),
        "videos": (roms_base / "movies") if roms_base else (media_root / "videos"),
        "pdfs": (roms_base / "documents") if roms_base else (media_root / "pdfs"),
        "playlists": gamedir / "playlists",
        "iptv": gamedir / "iptv_usuario",
        "radios": gamedir / "radios_usuario",
    }
    return {k: v.resolve() for k, v in mapping.items()}


def sanitize_filename(raw_name: str) -> str:
    """Strip directory components, control chars, and unsafe characters."""
    base = raw_name.replace("\\", "/").split("/")[-1]
    base = "".join(ch for ch in base if ord(ch) >= 32 and ord(ch) != 127)
    base = base.strip().lstrip(".")
    base = re.sub(r'[<>:"/\\|?*]+', "_", base)
    if not base or base in {".", ".."}:
        raise ValueError("Nome de arquivo inválido.")
    if len(base) > 180:
        stem, ext = os.path.splitext(base)
        base = stem[: 180 - len(ext)] + ext
    ext = Path(base).suffix.lower()
    if ext not in ALLOWED_EXTENSIONS:
        raise ValueError(f"Extensão não permitida: {ext or '(sem extensão)'}")
    return base


def safe_target_path(base_dir: Path, raw_filename: str) -> Path:
    """Resolve destination path and strictly verify confinement inside base_dir."""
    clean_name = sanitize_filename(raw_filename)
    base_resolved = base_dir.resolve()
    base_resolved.mkdir(parents=True, exist_ok=True)
    target = (base_resolved / clean_name).resolve()
    base_prefix = str(base_resolved) + os.sep
    if not str(target).startswith(base_prefix):
        raise ValueError("Caminho de destino fora da pasta permitida.")
    return target


def storage_roots(gamedir: Path) -> dict[str, Path]:
    roots = {"K Player": gamedir}
    for label, path in (("Cartão SD 1", "/roms"), ("Cartão SD 2", "/roms2"),
                        ("Armazenamento", "/storage/roms")):
        volume = Path(path)
        if volume.is_dir() and volume.resolve() not in roots.values():
            roots[label] = volume.resolve()
    return roots


def checked_name(name: str) -> str:
    if (name.casefold().rstrip(" .") in {"youtube-client.json", ".youtube-code", ".youtube-code.tmp",
                                               ".youtube-profile.tsv", ".youtube-avatar.jpg",
                                               ".youtube-groups.tsv", ".youtube-playlist.tsv", ".youtube-liked.tsv"}
            or name in {"", ".", ".."} or len(name.encode("utf-8")) > 255
            or Path(name).name != name
            or any(ch in '/\\' or ord(ch) < 32 or ord(ch) == 127 for ch in name)):
        raise ValueError("Nome de arquivo ou pasta inválido.")
    return name


def storage_path(root: Path, relative: str) -> Path:
    target = root
    for part in relative.split("/") if relative else ():
        target = target / checked_name(part)
        if target.is_symlink():
            raise ValueError("Links simbólicos não estão disponíveis.")
    return target


# ==================== MINIMAL PURE-PYTHON QR CODE ENCODER (ISO 18004) ====================
# Supports Byte mode, Error Correction Level L, Versions 1..5 (up to 106 UTF-8 bytes)
# Sufficient for LAN URLs and Smart Life QR Login tokens ("tuyaSmart--qrLogin?token=...")

_QR_VER_INFO = {
    1: (21, 19, 7, []),
    2: (25, 34, 10, [6, 18]),
    3: (29, 55, 15, [6, 22]),
    4: (33, 80, 20, [6, 26]),
    5: (37, 108, 26, [6, 30]),
}


def _gf_mul(a: int, b: int) -> int:
    res = 0
    while b:
        if b & 1:
            res ^= a
        a <<= 1
        if a & 0x100:
            a ^= 0x11D
        b >>= 1
    return res


def _rs_encode(data: list[int], ec_count: int) -> list[int]:
    gen = [1]
    for i in range(ec_count):
        nxt = [0] * (len(gen) + 1)
        root = 1
        for _ in range(i):
            root = _gf_mul(root, 2)
        for j, c in enumerate(gen):
            nxt[j] ^= c
            nxt[j + 1] ^= _gf_mul(c, root)
        gen = nxt
    rem = [0] * ec_count
    for byte in data:
        factor = byte ^ rem[0]
        rem = rem[1:] + [0]
        for j in range(ec_count):
            rem[j] ^= _gf_mul(gen[j + 1], factor)
    return rem


def encode_qr_matrix(text: str) -> list[str]:
    """Encode short ASCII/UTF-8 payload into a square QR matrix ('#' = dark, '.' = light)."""
    payload = text.encode("utf-8")
    ver = 0
    for v in (1, 2, 3, 4, 5):
        _, cap_cw, _, _ = _QR_VER_INFO[v]
        # 4-bit mode + 8-bit len + payload bytes + 4-bit terminator
        if len(payload) + 2 <= cap_cw:
            ver = v
            break
    if ver == 0:
        return []

    size, data_cw, ec_cw, align_pos = _QR_VER_INFO[ver]
    bits: list[int] = []

    def push(val: int, width: int) -> None:
        for i in range(width - 1, -1, -1):
            bits.append((val >> i) & 1)

    push(0b0100, 4)  # Byte mode
    push(len(payload), 8)
    for b in payload:
        push(b, 8)
    rem_bits = data_cw * 8 - len(bits)
    push(0, min(4, max(0, rem_bits)))
    while len(bits) % 8 != 0:
        bits.append(0)
    codewords = [
        sum(bits[i + k] << (7 - k) for k in range(8))
        for i in range(0, len(bits), 8)
    ]
    pad_bytes = (0xEC, 0x11)
    pi = 0
    while len(codewords) < data_cw:
        codewords.append(pad_bytes[pi & 1])
        pi += 1
    all_cw = codewords + _rs_encode(codewords, ec_cw)
    all_bits = [(cw >> (7 - k)) & 1 for cw in all_cw for k in range(8)]

    grid = [[-1] * size for _ in range(size)]
    fixed = [[False] * size for _ in range(size)]

    def set_mod(r: int, c: int, val: int) -> None:
        if 0 <= r < size and 0 <= c < size:
            grid[r][c] = val
            fixed[r][c] = True

    # Finder patterns + separators
    for fr, fc in ((0, 0), (0, size - 7), (size - 7, 0)):
        for dr in range(-1, 8):
            for dc in range(-1, 8):
                r, c = fr + dr, fc + dc
                if not (0 <= r < size and 0 <= c < size):
                    continue
                if 0 <= dr <= 6 and 0 <= dc <= 6:
                    dark = (
                        dr in (0, 6)
                        or dc in (0, 6)
                        or (2 <= dr <= 4 and 2 <= dc <= 4)
                    )
                    set_mod(r, c, 1 if dark else 0)
                else:
                    set_mod(r, c, 0)

    # Alignment patterns
    for ar in align_pos:
        for ac in align_pos:
            if fixed[ar][ac]:
                continue
            for dr in range(-2, 3):
                for dc in range(-2, 3):
                    dark = max(abs(dr), abs(dc)) != 1
                    set_mod(ar + dr, ac + dc, 1 if dark else 0)

    # Timing patterns
    for i in range(8, size - 8):
        if not fixed[6][i]:
            set_mod(6, i, 1 if (i % 2 == 0) else 0)
        if not fixed[i][6]:
            set_mod(i, 6, 1 if (i % 2 == 0) else 0)

    # Dark module + reserve format info areas
    set_mod(4 * ver + 9, 8, 1)
    for i in range(9):
        if i != 6:
            fixed[8][i] = True
            fixed[i][8] = True
    for i in range(size - 8, size):
        fixed[8][i] = True
        fixed[i][8] = True

    # Place data bits with mask 0 ((r + c) % 2 == 0)
    bit_idx = 0
    col = size - 1
    upward = True
    while col > 0:
        if col == 6:
            col -= 1
        rows = range(size - 1, -1, -1) if upward else range(size)
        for r in rows:
            for dc in (0, -1):
                c = col + dc
                if not fixed[r][c]:
                    b = all_bits[bit_idx] if bit_idx < len(all_bits) else 0
                    bit_idx += 1
                    if (r + c) % 2 == 0:
                        b ^= 1
                    grid[r][c] = b
        col -= 2
        upward = not upward

    # Format bits for EC Level L (01) + Mask 0 (000) -> 0b111011111000100 (0x77C4)
    fmt = 0x77C4
    fmt_bits = [(fmt >> i) & 1 for i in range(15)]
    for i in range(6):
        grid[8][i] = fmt_bits[14 - i]
    grid[8][7] = fmt_bits[8]
    grid[8][8] = fmt_bits[7]
    grid[7][8] = fmt_bits[6]
    for i in range(6):
        grid[5 - i][8] = fmt_bits[5 - i]
    for i in range(8):
        grid[8][size - 1 - i] = fmt_bits[i]
    for i in range(7):
        grid[size - 7 + i][8] = fmt_bits[14 - i]

    return ["".join("#" if cell == 1 else "." for cell in row) for row in grid]


class TransferState:
    def __init__(self, gamedir: Path, status_path: Path, port: int, pin: str) -> None:
        self.gamedir = gamedir.resolve()
        self.status_path = status_path
        self.port = port
        self.pin = pin
        self.ip = detect_lan_ip()
        self.url = f"http://{self.ip}:{self.port}"
        self.remote_url = f"{self.url}/remote?p={self.pin}"
        self.qr = encode_qr_matrix(f"{self.url}/?p={self.pin}")
        self.qr_remote = encode_qr_matrix(self.remote_url)
        self.dirs = resolve_category_dirs(self.gamedir)
        self.roots = storage_roots(self.gamedir)
        self.lock = threading.Lock()
        self.pin_lock = threading.Lock()
        self.pin_failures = 0
        self.pin_retry_after = 0.0
        self.files_lock = threading.Lock()
        self.uploaded: list[dict[str, Any]] = []
        self.running = True
        self.page = Path(__file__).with_name("wifi_files.html").read_bytes()
        self.write_status()

    def record_upload(self, category: str, filename: str, size_bytes: int) -> None:
        with self.lock:
            self.uploaded.insert(
                0,
                {
                    "category": category,
                    "name": filename,
                    "size": size_bytes,
                    "ts": int(time.time()),
                },
            )
            self.uploaded = self.uploaded[:30]
            self.write_status()

    def write_status(self) -> None:
        payload = {
            "running": self.running,
            "ip": self.ip,
            "port": self.port,
            "url": self.url,
            "remote_url": self.remote_url,
            "pin": self.pin,
            "count": len(self.uploaded),
            "last_file": self.uploaded[0]["name"] if self.uploaded else "",
            "uploaded": self.uploaded[:8],
            "qr": self.qr,
            "qr_remote": self.qr_remote,
        }
        tmp = self.status_path.with_suffix(".tmp")
        try:
            self.status_path.parent.mkdir(parents=True, exist_ok=True)
            tmp.write_text(json.dumps(payload, ensure_ascii=False) + "\n", encoding="utf-8")
            os.replace(tmp, self.status_path)
        except OSError:
            pass


def _make_handler(state: TransferState):
    class Handler(BaseHTTPRequestHandler):
        timeout = 30

        def log_message(self, fmt: str, *args: Any) -> None:
            return

        def _send_json(self, code: int, data: dict[str, Any]) -> None:
            body = json.dumps(data, ensure_ascii=False).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def _verified(self, pin: str) -> bool:
            with state.pin_lock:
                now = time.monotonic()
                if now >= state.pin_retry_after:
                    state.pin_failures = 0
                    state.pin_retry_after = now + 30
                limited = state.pin_failures >= 10
                if not limited:
                    if re.fullmatch(r"[0-9]{6}", pin) and secrets.compare_digest(pin, state.pin):
                        return True
                    state.pin_failures += 1
            if limited:
                self._send_json(HTTPStatus.TOO_MANY_REQUESTS,
                                {"ok": False, "error": "Muitas tentativas. Aguarde 30 segundos."})
                return False
            self._send_json(HTTPStatus.FORBIDDEN, {"ok": False, "error": "PIN incorreto."})
            return False

        def _problem(self, exc: Exception) -> None:
            if isinstance(exc, ValueError):
                code, message = HTTPStatus.BAD_REQUEST, str(exc)
            elif isinstance(exc, FileNotFoundError):
                code, message = HTTPStatus.NOT_FOUND, "Arquivo ou pasta não encontrado."
            elif isinstance(exc, FileExistsError):
                code, message = HTTPStatus.CONFLICT, "Já existe um item com esse nome."
            elif isinstance(exc, PermissionError):
                code, message = HTTPStatus.FORBIDDEN, "Acesso negado nesta pasta."
            else:
                code, message = HTTPStatus.BAD_REQUEST, "Operação indisponível. Verifique a pasta e o espaço livre."
            self._send_json(code, {"ok": False, "error": message})

        def do_GET(self) -> None:
            parsed = urlparse(self.path)
            if parsed.path == "/youtube-diagnostic":
                if not self._verified(self.headers.get("X-KPlayer-Pin", "")):
                    return
                self._send_json(HTTPStatus.OK, {"report": youtube_report(state.gamedir)})
                return
            if parsed.path == "/youtube-setup":
                if not self._verified(self.headers.get("X-KPlayer-Pin", "")):
                    return
                has_client = (state.gamedir / "youtube-client.json").is_file()
                if not has_client:
                    try:
                        import pwd
                        home = Path(pwd.getpwuid(os.getuid()).pw_dir).resolve()
                        has_client = (home / ".kplayer-youtube" / "client.json").is_file()
                    except (ImportError, KeyError, OSError):
                        pass
                server_file = state.gamedir / "youtube-server.txt"
                server_url = ""
                if server_file.is_file() and not server_file.is_symlink():
                    try:
                        raw = server_file.read_text(encoding="utf-8").strip().rstrip("/")
                        if re.fullmatch(r"https://[a-zA-Z0-9.-]+(?::[0-9]{1,5})?", raw):
                            server_url = raw
                    except OSError:
                        pass
                self._send_json(HTTPStatus.OK, {"hasClient": has_client, "serverUrl": server_url})
                return
            if parsed.path == "/files":
                if not self._verified(self.headers.get("X-KPlayer-Pin", "")):
                    return
                qs = parse_qs(parsed.query)
                root = qs.get("root", [""])[0]
                if not root:
                    self._send_json(HTTPStatus.OK, {"roots": list(state.roots)})
                    return
                try:
                    if root not in state.roots:
                        raise ValueError("Cartão inválido.")
                    with state.files_lock:
                        folder = storage_path(state.roots[root], qs.get("path", [""])[0])
                        entries = []
                        with os.scandir(folder) as contents:
                            for entry in contents:
                                try:
                                    checked_name(entry.name)
                                    if entry.is_dir(follow_symlinks=False):
                                        entries.append({"name": entry.name, "dir": True})
                                    elif entry.is_file(follow_symlinks=False):
                                        entries.append({"name": entry.name, "dir": False,
                                                        "size": entry.stat(follow_symlinks=False).st_size})
                                except (OSError, ValueError):
                                    continue
                        entries.sort(key=lambda entry: (not entry["dir"], entry["name"].casefold()))
                except (OSError, ValueError) as exc:
                    self._problem(exc)
                    return
                self._send_json(HTTPStatus.OK, {"entries": entries})
                return
            if parsed.path == "/status":
                with state.lock:
                    self._send_json(
                        HTTPStatus.OK,
                        {"ok": True, "count": len(state.uploaded)},
                    )
                return
            if parsed.path == "/api/peer/info":
                self._send_json(
                    HTTPStatus.OK,
                    {"ok": True, "app": "KPlayer", "ip": state.ip, "port": state.port},
                )
                return
            if parsed.path == "/api/peer/scan":
                peers: list[dict[str, Any]] = []
                arp = Path("/proc/net/arp")
                if arp.is_file():
                    try:
                        import urllib.request
                        for line in arp.read_text(encoding="utf-8", errors="ignore").splitlines()[1:40]:
                            parts = line.split()
                            if len(parts) < 4 or parts[2] == "0x0":
                                continue
                            cand_ip = parts[0]
                            if cand_ip == state.ip or cand_ip.startswith("127."):
                                continue
                            try:
                                with urllib.request.urlopen(f"http://{cand_ip}:{state.port}/api/peer/info", timeout=0.35) as resp:
                                    info = json.loads(resp.read(512).decode("utf-8", "ignore"))
                                    if isinstance(info, dict) and info.get("app") == "KPlayer":
                                        peers.append({"ip": cand_ip, "port": int(info.get("port") or state.port)})
                            except Exception:
                                pass
                    except OSError:
                        pass
                self._send_json(HTTPStatus.OK, {"ok": True, "peers": peers})
                return
            if parsed.path == "/remote":
                remote_html = (
                    "<!doctype html><html lang='pt-BR'><head><meta charset='utf-8'>"
                    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                    "<title>K Player · Controle Remoto</title>"
                    "<style>"
                    "body{margin:0;font-family:system-ui,-apple-system,sans-serif;background:#090b10;color:#f4f4f5;"
                    "display:flex;align-items:center;justify-content:center;min-height:100vh;padding:18px;box-sizing:border-box}"
                    ".card{width:100%;max-width:360px;background:#121620;border:1px solid #2a3142;border-radius:20px;padding:20px;text-align:center}"
                    "h1{font-size:18px;margin:0 0 6px}p{font-size:12px;color:#9ca3af;margin:0 0 16px}"
                    "input{width:100%;box-sizing:border-box;padding:11px 12px;border-radius:12px;border:1px solid #334155;"
                    "background:#0b0e16;color:#fff;font-size:16px;text-align:center;letter-spacing:4px;margin-bottom:14px}"
                    ".grid{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;margin-bottom:10px}"
                    "button{padding:14px 10px;border-radius:14px;border:1px solid #2e374b;background:#1b2232;color:#fff;"
                    "font-size:14px;font-weight:700;cursor:pointer}button.primary{background:#22d3ee;color:#051018;border:none}"
                    "#msg{font-size:12px;color:#22d3ee;min-height:18px;margin-top:8px}"
                    "</style></head><body><div class='card'>"
                    "<h1>K Player · Remoto</h1><p>Digite o PIN exibido no R36S para controlar a música.</p>"
                    "<input id='pin' type='text' inputmode='numeric' maxlength='6' placeholder='PIN 6 dígitos'>"
                    "<div class='grid'>"
                    "<button onclick=\"send('PREV')\">⏮ Ant.</button>"
                    "<button class='primary' onclick=\"send('TOGGLE')\">⏯ Play</button>"
                    "<button onclick=\"send('NEXT')\">Próx. ⏭</button>"
                    "</div><div class='grid' style='grid-template-columns:repeat(2,1fr)'>"
                    "<button onclick=\"send('VOL_DOWN')\">🔉 Vol -</button>"
                    "<button onclick=\"send('VOL_UP')\">🔊 Vol +</button>"
                    "</div><div id='msg'></div></div>"
                    "<script>"
                    "const pin=document.getElementById('pin'),msg=document.getElementById('msg');"
                    "const qp=new URLSearchParams(location.search).get('p');"
                    "pin.value=qp||localStorage.getItem('kp_rem_pin')||'';"
                    "if(qp)localStorage.setItem('kp_rem_pin',qp);"
                    "async function send(cmd){const p=pin.value.trim();if(!p){msg.textContent='Informe o PIN.';return;}"
                    "localStorage.setItem('kp_rem_pin',p);"
                    "try{const r=await fetch('/api/remote/cmd',{method:'POST',headers:{'Content-Type':'application/json','X-KPlayer-Pin':p},body:JSON.stringify({cmd})});"
                    "const j=await r.json();msg.textContent=j.ok?('Comando enviado: '+cmd):(j.error||'Falha');}"
                    "catch{msg.textContent='Sem conexão com o R36S.';}}"
                    "</script></body></html>"
                ).encode("utf-8")
                self.send_response(HTTPStatus.OK)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(remote_html)))
                self.send_header("Cache-Control", "no-store")
                self.send_header("Referrer-Policy", "no-referrer")
                self.send_header("X-Frame-Options", "DENY")
                self.end_headers()
                self.wfile.write(remote_html)
                return
            if parsed.path != "/":
                self.send_error(HTTPStatus.NOT_FOUND)
                return
            page = state.page
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(page)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("Referrer-Policy", "no-referrer")
            self.send_header("X-Frame-Options", "DENY")
            self.end_headers()
            self.wfile.write(page)

        def do_POST(self) -> None:
            parsed = urlparse(self.path)
            if parsed.path == "/api/remote/cmd":
                if not self._verified(self.headers.get("X-KPlayer-Pin", "")):
                    return
                try:
                    length = int(self.headers.get("Content-Length") or "0")
                except ValueError:
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Tamanho inválido."})
                    return
                if length <= 0 or length > 1024:
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Requisição inválida."})
                    return
                try:
                    body = json.loads(self.rfile.read(length).decode("utf-8"))
                except (ValueError, UnicodeDecodeError):
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "JSON inválido."})
                    return
                cmd = str(body.get("cmd") or "").upper() if isinstance(body, dict) else ""
                allowed_cmds = {"TOGGLE", "PREV", "NEXT", "VOL_UP", "VOL_DOWN", "PAUSE", "PLAY"}
                if cmd not in allowed_cmds:
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Comando não permitido."})
                    return
                sock_path = "/dev/shm/kplayer-bg.sock"
                try:
                    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
                        s.settimeout(1.2)
                        s.connect(sock_path)
                        s.sendall((cmd + "\n").encode("ascii"))
                    self._send_json(HTTPStatus.OK, {"ok": True, "cmd": cmd})
                except OSError:
                    self._send_json(HTTPStatus.SERVICE_UNAVAILABLE, {"ok": False, "error": "Player em 2º plano não está ativo."})
                return
            if parsed.path == "/youtube-setup":
                if not self._verified(self.headers.get("X-KPlayer-Pin", "")):
                    return
                try:
                    length = int(self.headers.get("Content-Length") or "0")
                except ValueError:
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Tamanho inválido."})
                    return
                if length <= 0 or length > 16384:
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Dados inválidos (máx. 16 KB)."})
                    return
                try:
                    body = json.loads(self.rfile.read(length).decode("utf-8"))
                except (ValueError, UnicodeDecodeError):
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "JSON inválido."})
                    return
                if not isinstance(body, dict):
                    self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Formato inválido."})
                    return
                client_raw = str(body.get("clientJson") or "").strip()
                server_raw = str(body.get("serverUrl") or "").strip().rstrip("/")
                if body.get("clear"):
                    (state.gamedir / "youtube-server.txt").unlink(missing_ok=True)
                    (state.gamedir / "youtube-client.json").unlink(missing_ok=True)
                    self._send_json(HTTPStatus.OK, {"ok": True, "hasClient": False, "serverUrl": ""})
                    return
                if client_raw:
                    try:
                        parsed_cfg = json.loads(client_raw)
                        settings = parsed_cfg.get("installed", parsed_cfg)
                        cid = str(settings.get("client_id") or "").strip()
                        secret = str(settings.get("client_secret") or "").strip()
                        if cid.startswith("GOCSPX-") and secret.endswith(".apps.googleusercontent.com"):
                            cid, secret = secret, cid
                        if not cid.endswith(".apps.googleusercontent.com") or not secret:
                            raise ValueError("missing fields")
                        clean_json = json.dumps({"installed": {"client_id": cid, "client_secret": secret}})
                    except (AttributeError, ValueError, TypeError):
                        self._send_json(HTTPStatus.BAD_REQUEST, {
                            "ok": False,
                            "error": "JSON OAuth inválido. Use o arquivo baixado do Google Cloud (tipo TV).",
                        })
                        return
                    target = state.gamedir / "youtube-client.json"
                    try:
                        import pwd
                        home = Path(pwd.getpwuid(os.getuid()).pw_dir).resolve()
                        roots = (state.gamedir.resolve(), Path("/roms"), Path("/roms2"), Path("/storage/roms"))
                        if home != Path("/") and all(r != home and r not in home.parents for r in roots):
                            priv = home / ".kplayer-youtube"
                            priv.mkdir(mode=0o700, exist_ok=True)
                            target = priv / "client.json"
                    except (ImportError, KeyError, OSError):
                        pass
                    tmp = target.with_suffix(".tmp")
                    tmp.write_text(clean_json, encoding="utf-8")
                    try:
                        os.chmod(tmp, 0o600)
                    except OSError:
                        pass
                    os.replace(tmp, target)
                if "serverUrl" in body:
                    sfile = state.gamedir / "youtube-server.txt"
                    if not server_raw:
                        sfile.unlink(missing_ok=True)
                    elif not re.fullmatch(r"https://[a-zA-Z0-9.-]+(?::[0-9]{1,5})?", server_raw):
                        self._send_json(HTTPStatus.BAD_REQUEST, {
                            "ok": False,
                            "error": "Informe uma URL HTTPS válida (sem caminho no final).",
                        })
                        return
                    else:
                        tmp = sfile.with_suffix(".tmp")
                        tmp.write_text(server_raw + "\n", encoding="utf-8")
                        os.replace(tmp, sfile)
                self._send_json(HTTPStatus.OK, {"ok": True})
                return
            if parsed.path in {"/download", "/mkdir", "/rename", "/remove", "/send"}:
                self._manage(parsed.path, parse_qs(parsed.query))
                return
            if parsed.path != "/upload":
                self._send_json(HTTPStatus.NOT_FOUND, {"ok": False, "error": "Rota inválida."})
                return

            pin_hdr = (self.headers.get("X-KPlayer-Pin") or "").strip()
            if not self._verified(pin_hdr):
                return

            qs = parse_qs(parsed.query)
            category = (qs.get("category") or ["music"])[0].strip().lower()
            raw_name = (qs.get("filename") or [""])[0].strip()
            if category not in state.dirs:
                self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Categoria inválida."})
                return

            try:
                content_len = int(self.headers.get("Content-Length") or "0")
            except ValueError:
                self._send_json(HTTPStatus.BAD_REQUEST, {"ok": False, "error": "Tamanho inválido."})
                return
            if content_len <= 0 or content_len > MAX_UPLOAD_BYTES:
                self._send_json(
                    HTTPStatus.REQUEST_ENTITY_TOO_LARGE,
                    {"ok": False, "error": "Arquivo vazio ou acima de 512 MB."},
                )
                return

            with state.files_lock:
                try:
                    dest = safe_target_path(state.dirs[category], raw_name)
                except (OSError, ValueError) as exc:
                    self._problem(exc)
                    return
                self._receive(dest, content_len, category, replace=True)

        def _manage(self, action: str, qs: dict[str, list[str]]) -> None:
            pin = self.headers.get("X-KPlayer-Pin", "")
            try:
                length = int(self.headers.get("Content-Length", "0"))
                if action == "/download" and 0 < length <= 32:
                    form = parse_qs(self.rfile.read(length).decode("ascii"))
                    pin = form.get("pin", [""])[0]
            except ValueError:
                self._problem(ValueError("Solicitação inválida."))
                return
            if not self._verified(pin):
                return
            root = state.roots.get(qs.get("root", [""])[0])
            if root is None:
                self._problem(ValueError("Cartão inválido."))
                return
            try:
                with state.files_lock:
                    folder = storage_path(root, qs.get("path", [""])[0])
                    if not folder.is_dir():
                        raise FileNotFoundError
                    item = folder / checked_name(qs.get("name", [""])[0])
                    if item.is_symlink():
                        raise ValueError("Links simbólicos não estão disponíveis.")
                    if action == "/download":
                        if not item.is_file():
                            raise FileNotFoundError
                        source = item.open("rb")
                    elif action == "/send":
                        if not 0 <= length <= MAX_UPLOAD_BYTES or self.headers.get("Content-Length") is None:
                            self._send_json(HTTPStatus.REQUEST_ENTITY_TOO_LARGE,
                                            {"ok": False, "error": "O limite por arquivo é de 512 MiB."})
                            return
                        self._receive(item, length, root.name, replace=False)
                        return
                    elif action == "/mkdir":
                        item.mkdir()
                    elif action == "/rename":
                        dest = folder / checked_name(qs.get("to", [""])[0])
                        if dest.exists() or dest.is_symlink():
                            raise FileExistsError
                        item.rename(dest)
                    elif item.is_dir():
                        item.rmdir()
                    else:
                        item.unlink()
            except (OSError, ValueError) as exc:
                self._problem(exc)
                return
            if action == "/download":
                with source:
                    try:
                        self.send_response(HTTPStatus.OK)
                        self.send_header("Content-Type", "application/octet-stream")
                        self.send_header("X-Content-Type-Options", "nosniff")
                        self.send_header("Content-Disposition", "attachment; filename*=UTF-8''" + quote(item.name))
                        self.send_header("Content-Length", str(os.fstat(source.fileno()).st_size))
                        self.send_header("Cache-Control", "no-store")
                        self.end_headers()
                        shutil.copyfileobj(source, self.wfile, CHUNK_SIZE)
                    except OSError:
                        pass
                return
            self._send_json(HTTPStatus.OK, {"ok": True})

        def _receive(self, dest: Path, content_len: int, category: str, *, replace: bool) -> None:
            if not replace and dest.exists():
                self._problem(FileExistsError())
                return
            part_path = dest.with_name(f".kplayer-{secrets.token_hex(12)}.part")
            remaining = content_len
            written = 0
            try:
                with part_path.open("xb") as out:
                    while remaining > 0:
                        chunk = self.rfile.read(min(CHUNK_SIZE, remaining))
                        if not chunk:
                            break
                        out.write(chunk)
                        written += len(chunk)
                        remaining -= len(chunk)
                if written != content_len:
                    part_path.unlink(missing_ok=True)
                    self._send_json(
                        HTTPStatus.BAD_REQUEST,
                        {"ok": False, "error": "Upload interrompido antes do fim."},
                    )
                    return
                os.replace(part_path, dest)
            except OSError:
                part_path.unlink(missing_ok=True)
                self._send_json(
                    HTTPStatus.INTERNAL_SERVER_ERROR,
                    {"ok": False, "error": "Falha ao gravar arquivo no cartão SD."},
                )
                return

            state.record_upload(category, dest.name, written)
            self._send_json(
                HTTPStatus.OK,
                {"ok": True, "filename": dest.name, "category": category, "size": written},
            )

    return Handler


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="KPlayer R36S Wi-Fi Transfer Server")
    parser.add_argument("--gamedir", default=str(Path(__file__).resolve().parent))
    parser.add_argument("--status", default="/tmp/kplayer-wifi-transfer.json")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    args = parser.parse_args(argv)

    port = args.port if 1024 <= args.port <= 65535 else DEFAULT_PORT
    pin = f"{secrets.randbelow(1_000_000):06d}"
    state = TransferState(Path(args.gamedir), Path(args.status), port, pin)
    server = ThreadingHTTPServer(("0.0.0.0", port), _make_handler(state))
    server.daemon_threads = True

    def _stop(_sig: int, _frame: Any) -> None:
        state.running = False
        state.write_status()
        threading.Thread(target=server.shutdown, daemon=True).start()

    signal.signal(signal.SIGINT, _stop)
    signal.signal(signal.SIGTERM, _stop)

    try:
        server.serve_forever(poll_interval=0.25)
    finally:
        state.running = False
        state.write_status()
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
