#!/usr/bin/env python3
"""Safe atomic auto-updater for KPlayer R36S (v2.1.0).

Checks the GitHub updates/latest.json channel (with GitHub Releases fallback)
for any version newer than the installed one (e.g. 2.0.9 -> 2.1.0 -> 2.1.1),
downloads and SHA-256 verifies the R36S ZIP package, applies updated binaries
and assets atomically while strictly preserving all user data, gamelist.xml,
and history, keeps `KPlayer.sh` stable (updating the version inside it and
cleaning broken `KPlayer v*.sh` leftovers) without modifying any XML files,
and signals exit code 42 to restart immediately.
"""
from pathlib import Path
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request
import zipfile

CURRENT_FALLBACK = "3.5.10"
UA = f"KPlayer-Updater/{CURRENT_FALLBACK}"
ALLOWED_HOSTS = {
    "raw.githubusercontent.com",
    "api.github.com",
    "github.com",
    "objects.githubusercontent.com",
    "release-assets.githubusercontent.com",
}
MAX_MANIFEST_BYTES = 256 * 1024
MAX_PACKAGE_BYTES = 80 * 1024 * 1024
MAX_EXTRACT_BYTES = 160 * 1024 * 1024
SHA256_RE = re.compile(r"^[0-9a-f]{64}$")
REPO_SLUG_RE = re.compile(r"^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$")
BRANCH_RE = re.compile(r"^[A-Za-z0-9._-]+(?:/[A-Za-z0-9._-]+)*$")

PRESERVE_PREFIXES = (
    "gamelist.xml",
    "kplayer/iptv_usuario/",
    "kplayer/radios_usuario/",
    "kplayer/midias/",
    "kplayer/settings.cfg",
    "kplayer/preferences.cfg",
    "kplayer/weather.cfg",
    "kplayer/news.cfg",
    "kplayer/history.txt",
    "kplayer/favorites.txt",
    "kplayer/radio-favorites.tsv",
    "kplayer/radio-cache.tsv",
    "kplayer/resume.cfg",
    "kplayer/log.txt",
    "kplayer/.system-inject-state.json",
    "kplayer/system-audio.json",
    "kplayer/bg-state.ini",
    "kplayer/bg_audio.cfg",
    "kplayer/tuya_user.txt",
    "kplayer/tuya_session.json",
    "kplayer/tuya_cache.tsv",
    "kplayer/tuya_status.txt",
    "kplayer/tuya_miniplayer.cfg",
    "kplayer/miniplayer_tuya_panel.cfg",
    "kplayer/youtube-client.json",
    "kplayer/youtube-server.txt",
    "kplayer/u_preferences.txt",
    "kplayer/yt_subs.json",
    "kplayer/yt_favorites.json",
    "kplayer/yt_history.json",
    "kplayer/yt_positions.json",
    "kplayer/yt_seen.json",
    "kplayer/yt_searches.json",
    "kplayer/yt_blocked.json",
    "kplayer/.youtube-liked.tsv",
    "kplayer/.youtube-groups.tsv",
    "kplayer/.youtube-playlist.tsv",
    "kplayer/.youtube-profile.tsv",
    "kplayer/.youtube-avatar.jpg",
    "kplayer/.youtube-recent.tsv",
    "kplayer/.youtube-favorites.tsv",
    "kplayer/.youtube-subs.tsv",
)

EXECUTABLE_NAMES = {
    "KPlayer.sh",
    "kplayer",
    "golazo",
    "iptv_fetch.py",
    "football_fetch.py",
    "weather_fetch.py",
    "news_fetch.py",
    "file_ops.py",
    "bg_audio.py",
    "system_inject.py",
    "system_tools.py",
    "wifi_transfer.py",
    "tuya_ctl.py",
    "pdf_ops.py",
    "7zzs",
    "yt-dlp",
    "qjs",
    "kp-ffmpeg",
    "updater.py",
}

KPLAYER_SH_RE = re.compile(r"^KPlayer(?:\s+v?\d+\.\d+\.\d+)?\.sh$", re.IGNORECASE)


def stamp_sh_content(content: str, version: str) -> str:
    """Update the version header comment and KPLAYER_VERSION variable inside a KPlayer .sh script."""
    if not content.strip():
        return content
    if re.search(r"^#\s*K\s*PLAYER(?:\s+v?\d+\.\d+\.\d+)?\b.*$", content, flags=re.MULTILINE | re.IGNORECASE):
        out = re.sub(
            r"^#\s*K\s*PLAYER(?:\s+v?\d+\.\d+\.\d+)?\b.*$",
            f"# KPlayer v{version} - dArkOS / Debian 13 ARM64 / PortMaster",
            content,
            count=1,
            flags=re.MULTILINE | re.IGNORECASE,
        )
    else:
        lines = content.splitlines(keepends=True)
        insert_at = 1 if lines and lines[0].startswith("#!") else 0
        lines.insert(insert_at, f"# KPlayer v{version} - dArkOS / Debian 13 ARM64 / PortMaster\n")
        out = "".join(lines)
    if re.search(r'^KPLAYER_VERSION="[^"]*"', out, flags=re.MULTILINE):
        out = re.sub(
            r'^KPLAYER_VERSION="[^"]*"',
            f'KPLAYER_VERSION="{version}"',
            out,
            count=1,
            flags=re.MULTILINE,
        )
    else:
        lines = out.splitlines(keepends=True)
        insert_at = 2 if len(lines) >= 2 and lines[0].startswith("#!") else (1 if lines and lines[0].startswith("#!") else 0)
        lines.insert(insert_at, f'KPLAYER_VERSION="{version}"\n')
        out = "".join(lines)
    return out


def ensure_stable_launcher(ports_dir: Path, gamedir: Path, version: str) -> Path | None:
    """Keep a single fixed `KPlayer.sh` launcher (no spaces in filename) with the updated version inside.

    Also cleans up broken `KPlayer v*.sh` leftovers from v2.0.8 ONLY after `KPlayer.sh` is safely written.
    Does NOT edit or create any gamelist.xml or XML metadata files.
    """
    if not ports_dir.is_dir() or not re.fullmatch(r"\d+\.\d+\.\d+", version or ""):
        return None
    target_name = "KPlayer.sh"
    target_path = ports_dir / target_name

    existing: list[Path] = []
    try:
        for entry in ports_dir.iterdir():
            if entry.is_file() and KPLAYER_SH_RE.match(entry.name):
                existing.append(entry)
    except OSError:
        return None

    # Prefer fresh template bundled with the new version, then existing KPlayer.sh, then other KPlayer*.sh
    src_path: Path | None = None
    if (gamedir / "KPlayer.sh.tmpl").is_file():
        src_path = gamedir / "KPlayer.sh.tmpl"
    elif target_path.is_file():
        src_path = target_path
    elif existing:
        existing.sort(key=lambda p: (parse_semver(p.name), p.stat().st_mtime), reverse=True)
        src_path = existing[0]

    if src_path is None:
        return None

    try:
        raw = src_path.read_text(encoding="utf-8", errors="replace")
        stamped = stamp_sh_content(raw, version)
        if not stamped.strip():
            return None
        tmp = ports_dir / ".KPlayer.sh.tmp"
        tmp.write_text(stamped, encoding="utf-8")
        try:
            os.chmod(tmp, 0o755)
        except OSError:
            pass
        os.replace(tmp, target_path)
    except OSError:
        return None

    if target_path.is_file() and target_path.stat().st_size > 0:
        for old in existing:
            if old.name != target_name:
                try:
                    old.unlink()
                except OSError:
                    pass
    return target_path


sync_versioned_launcher = ensure_stable_launcher


def parse_semver(raw: str) -> tuple[int, int, int]:
    m = re.search(r"(\d+)\.(\d+)\.(\d+)", raw or "")
    if not m:
        return (0, 0, 0)
    return (int(m.group(1)), int(m.group(2)), int(m.group(3)))


def next_expected_version(ver: str) -> str:
    maj, min_, pat = parse_semver(ver)
    if (maj, min_, pat) == (3, 5, 10):
        return "3.6.0"
    if maj == 3 and min_ == 2 and 7 <= pat <= 9:
        return "3.3.0"
    if (maj, min_, pat) == (3, 0, 10):
        return "3.1.0"
    if (maj, min_, pat) == (2, 2, 3):
        return "3.0.0"
    return f"{maj}.{min_}.{pat + 1}"


def is_allowed_update_url(url: str) -> bool:
    try:
        p = urllib.parse.urlparse(url.strip())
    except Exception:
        return False
    return p.scheme == "https" and (p.hostname or "").lower() in ALLOWED_HOSTS


def read_installed_version(gamedir: Path) -> str:
    for name in ("installed-version.txt", "app-version.txt"):
        p = gamedir / name
        if p.is_file():
            v = p.read_text(encoding="utf-8", errors="replace").strip()
            if re.fullmatch(r"\d+\.\d+\.\d+", v):
                return v
    return CURRENT_FALLBACK


def read_repo_slug(gamedir: Path) -> str:
    env_repo = os.environ.get("KPLAYER_UPDATE_REPO", "").strip()
    if REPO_SLUG_RE.fullmatch(env_repo):
        return env_repo
    cfg = gamedir / "update-repo.txt"
    if cfg.is_file():
        val = cfg.read_text(encoding="utf-8", errors="replace").strip()
        val = re.sub(r"^https?://github\.com/", "", val, flags=re.I)
        val = re.sub(r"\.git$", "", val, flags=re.I).strip("/")
        if REPO_SLUG_RE.fullmatch(val):
            return val
    return ""


def read_branch() -> str:
    b = os.environ.get("KPLAYER_UPDATE_BRANCH", "main").strip() or "main"
    if ".." in b or not BRANCH_RE.fullmatch(b):
        return "main"
    return b


def urlopen_with_retry(url: str, timeout: int = 12, retries: int = 3, extra_headers: dict | None = None):
    if not is_allowed_update_url(url):
        raise ValueError("URL de atualizacao fora dos hosts permitidos")
    headers = {
        "User-Agent": UA,
        "Cache-Control": "no-cache, no-store",
        "Pragma": "no-cache",
    }
    if extra_headers:
        headers.update(extra_headers)
    last_exc: Exception | None = None
    for attempt in range(retries):
        try:
            req = urllib.request.Request(url, headers=headers)
            resp = urllib.request.urlopen(req, timeout=timeout)
            final_url = resp.geturl()
            if not is_allowed_update_url(final_url):
                resp.close()
                raise ValueError("Redirecionamento nao autorizado")
            return resp
        except urllib.error.HTTPError as exc:
            last_exc = exc
            if exc.code in (400, 401, 403, 404):
                raise
        except Exception as exc:
            last_exc = exc
        if attempt + 1 < retries:
            time.sleep(0.8 * (attempt + 1))
    assert last_exc is not None
    raise last_exc


def fetch_github_release_fallback(repo: str) -> dict[str, object] | None:
    url = f"https://api.github.com/repos/{repo}/releases/latest"
    try:
        with urlopen_with_retry(url, timeout=10, retries=2, extra_headers={"Accept": "application/vnd.github+json"}) as resp:
            data = json.loads(resp.read(MAX_MANIFEST_BYTES).decode("utf-8", errors="replace"))
    except Exception:
        return None
    if not isinstance(data, dict):
        return None
    tag = str(data.get("tag_name") or "").strip().lstrip("vV")
    if not re.fullmatch(r"\d+\.\d+\.\d+", tag):
        return None
    r36s_url = ""
    sha_url = ""
    size_bytes = 0
    for asset in data.get("assets") or []:
        if not isinstance(asset, dict):
            continue
        aname = str(asset.get("name") or "")
        dl = str(asset.get("browser_download_url") or "")
        if aname.endswith("-R36S.zip") and is_allowed_update_url(dl):
            r36s_url = dl
            size_bytes = int(asset.get("size") or 0)
        elif aname.endswith("-R36S.zip.sha256") and is_allowed_update_url(dl):
            sha_url = dl
    notes = [
        re.sub(r"^[-*]\s*", "", ln).strip()[:160]
        for ln in str(data.get("body") or "").splitlines()
        if ln.strip().startswith(("-", "*"))
    ][:5]
    return {
        "version": tag,
        "releasedAt": str(data.get("published_at") or ""),
        "notes": notes or [f"Release KPlayer v{tag} disponível no GitHub."],
        "r36s": {
            "filename": f"KPlayer-v{tag}-R36S.zip",
            "path": f"updates/v{tag}/KPlayer-v{tag}-R36S.zip",
            "url": r36s_url,
            "sha256Url": sha_url,
            "sha256": "",
            "sizeBytes": size_bytes,
        },
        "_source": "github-release",
    }


def fetch_manifest(gamedir: Path) -> tuple[dict[str, object] | None, str, str]:
    repo = read_repo_slug(gamedir)
    if not repo:
        return None, "unconfigured", "Configure o repositorio GitHub (update-repo.txt)."
    branch = read_branch()
    bust = int(time.time())
    url = f"https://raw.githubusercontent.com/{repo}/{branch}/updates/latest.json?t={bust}"
    try:
        with urlopen_with_retry(url, timeout=12, retries=2) as resp:
            raw = resp.read(MAX_MANIFEST_BYTES)
        manifest = json.loads(raw.decode("utf-8", errors="replace"))
        if isinstance(manifest, dict) and re.fullmatch(r"\d+\.\d+\.\d+", str(manifest.get("version") or "")):
            return manifest, "github", ""
    except Exception:
        pass

    # Secondary fallback: GitHub Releases API
    rel = fetch_github_release_fallback(repo)
    if rel:
        return rel, "github-release", ""
    return None, "network_error", "Nao foi possivel conectar ao canal updates/ do GitHub."


def managed_by_system(gamedir: Path) -> bool:
    return os.environ.get("KPLAYER_DISABLE_UPDATER") == "1" or (gamedir / "packaged").is_file()


def check_update(gamedir: Path) -> dict[str, object]:
    current = read_installed_version(gamedir)
    repo = read_repo_slug(gamedir)
    branch = read_branch()
    if managed_by_system(gamedir):
        manifest, source, err = None, "system", "Atualizado pelo sistema"
    else:
        manifest, source, err = fetch_manifest(gamedir)
    if not manifest:
        return {
            "currentVersion": current,
            "latestVersion": current,
            "nextExpectedVersion": next_expected_version(current),
            "updateAvailable": False,
            "repository": repo,
            "branch": branch,
            "source": source,
            "error": err,
            "notes": [],
            "r36s": {},
        }
    # Older clients see the intermediate package. Its updater can follow the
    # published successor with its own matching download URLs and checksum.
    successor = manifest.get("nextRelease")
    if (manifest.get("version") == "3.0.10" and parse_semver(current) >= (3, 0, 10)
            and isinstance(successor, dict) and successor.get("version") == "3.1.0"):
        manifest = successor
    latest = str(manifest.get("version") or current).strip()
    available = parse_semver(latest) > parse_semver(current)
    notes = manifest.get("notes")
    if not isinstance(notes, list):
        notes = []
    return {
        "currentVersion": current,
        "latestVersion": latest,
        "nextExpectedVersion": latest if available else next_expected_version(current),
        "updateAvailable": available,
        "repository": repo,
        "branch": branch,
        "source": source,
        "error": "",
        "notes": [str(n) for n in notes[:6]],
        "r36s": manifest.get("r36s", {}),
    }


def resolve_expected_sha256(r36s: dict[str, object], candidate_urls: list[str]) -> str:
    inline = str(r36s.get("sha256") or "").strip().lower()
    if SHA256_RE.fullmatch(inline):
        return inline
    sha_candidates: list[str] = []
    explicit_sha_url = str(r36s.get("sha256Url") or "").strip()
    if explicit_sha_url and is_allowed_update_url(explicit_sha_url):
        sha_candidates.append(explicit_sha_url)
    for u in candidate_urls:
        base = u.split("?")[0]
        if base.endswith(".zip"):
            sha_candidates.append(base + ".sha256")
    for sha_url in sha_candidates:
        try:
            with urlopen_with_retry(sha_url, timeout=8, retries=1) as resp:
                txt = resp.read(2048).decode("utf-8", errors="replace").strip()
            m = re.search(r"\b([0-9a-fA-F]{64})\b", txt)
            if m:
                return m.group(1).lower()
        except Exception:
            continue
    return ""


def build_download_candidates(info: dict[str, object]) -> list[str]:
    r36s = info.get("r36s")
    if not isinstance(r36s, dict):
        r36s = {}
    repo = str(info.get("repository") or "").strip()
    branch = str(info.get("branch") or "main").strip() or "main"
    latest = str(info.get("latestVersion") or "").strip()
    path = str(r36s.get("path") or f"updates/v{latest}/KPlayer-v{latest}-R36S.zip").lstrip("/")
    filename = str(r36s.get("filename") or f"KPlayer-v{latest}-R36S.zip")

    raw_urls = [
        str(r36s.get("url") or "").strip(),
        str(r36s.get("releaseUrl") or "").strip(),
        f"https://raw.githubusercontent.com/{repo}/{branch}/{path}" if repo and path else "",
        f"https://github.com/{repo}/releases/download/v{latest}/{filename}" if repo and latest else "",
    ]
    out: list[str] = []
    for u in raw_urls:
        if u and is_allowed_update_url(u) and u not in out:
            out.append(u)
    return out


def write_check_tsv(info: dict[str, object], out_path: Path | None) -> None:
    def clean(x: object) -> str:
        return str(x or "").replace("\t", " ").replace("\r", " ").replace("\n", " ").strip()

    notes = info.get("notes")
    note_list = notes if isinstance(notes, list) else []
    lines = [
        "\t".join(
            [
                "META",
                clean(info.get("currentVersion")),
                clean(info.get("latestVersion")),
                clean(info.get("nextExpectedVersion")),
                "1" if info.get("updateAvailable") else "0",
                clean(info.get("source")),
                clean(info.get("repository")),
                clean(info.get("error")),
            ]
        )
    ]
    for n in note_list[:5]:
        lines.append("NOTE\t" + clean(n))
    content = "\n".join(lines) + "\n"
    if out_path is not None:
        out_path.parent.mkdir(parents=True, exist_ok=True)
        tmp = out_path.with_name(out_path.name + ".tmp")
        tmp.write_text(content, encoding="utf-8")
        os.replace(tmp, out_path)
    else:
        print(content, end="")


def _last_update(gamedir: Path, message: str) -> None:
    # A failed status write must never interrupt installation or recovery.
    try:
        tmp = gamedir / ".last-update.tmp"
        tmp.write_text(message, encoding="utf-8")
        os.replace(tmp, gamedir / ".last-update")
    except OSError:
        pass


def write_progress(gamedir: Path, pct: int, stage: str, detail: str = "") -> None:
    try:
        if pct == 0:
            if stage == "Espaço insuficiente":
                _last_update(gamedir, "Libere espaço no cartão e tente de novo")
            elif stage == "Falha no download":
                _last_update(gamedir, "Confira o Wi-Fi e repita o download")
            else:
                _last_update(gamedir, stage + " • Baixe novamente")
        p = gamedir / "iptv" / ".cache" / "update-progress.tsv"
        p.parent.mkdir(parents=True, exist_ok=True)
        pct_clamped = max(0, min(100, int(pct)))
        s = stage.replace("\t", " ").replace("\r", " ").replace("\n", " ").strip()
        d = detail.replace("\t", " ").replace("\r", " ").replace("\n", " ").strip()
        tmp = p.with_name(p.name + ".tmp")
        tmp.write_text(f"PROG\t{pct_clamped}\t{s}\t{d}\n", encoding="utf-8")
        os.replace(tmp, p)
    except OSError:
        pass


ROLLBACK = ".kplayer-rollback"


def _target(root: Path, name: str) -> Path:
    """Only restore files managed by the installer, never shared media or other ports."""
    parts = Path(name).parts
    if (not parts or ".." in parts or Path(name).is_absolute() or
            (name not in {"KPlayer.sh", "images/KPlayer-image.png", "README_INSTALL.md",
                          "TERMS.md", "LICENSE", "SOURCE.txt"} and
             not (len(parts) >= 2 and parts[0] == "kplayer" and parts[1] != ROLLBACK)) or
            any(name.startswith(prefix) for prefix in PRESERVE_PREFIXES)):
        raise ValueError("Destino de atualização inválido")
    path = root / name
    if path.resolve() != path or path.is_symlink():
        raise ValueError("Destino redirecionado")
    return path


def _sync_dir(path: Path) -> None:
    if sys.platform.startswith("linux"):
        fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)


def _unchanged(zf: zipfile.ZipFile, member: zipfile.ZipInfo, target: Path) -> bool:
    if not target.is_file() or target.stat().st_size != member.file_size:
        return False
    if (target.name in EXECUTABLE_NAMES or target.name == "KPlayer.sh") and not os.access(target, os.X_OK):
        return False
    with target.open("rb") as old, zf.open(member) as new:
        while True:
            chunk = new.read(65536)
            if old.read(65536) != chunk:
                return False
            if not chunk:
                return True


def _required_space(targets: list[Path], new_size: int) -> int:
    # FAT needs real backup copies. Leave room for the largest restore operation too.
    old_sizes = [path.stat().st_size for path in set(targets) if path.is_file()]
    return max(new_size, sum(old_sizes)) + max(old_sizes, default=0) + 2 * 1024 * 1024


def _begin_update(gamedir: Path, targets: list[Path]) -> None:
    root = gamedir.parent
    backup = gamedir / ROLLBACK
    backup.mkdir(mode=0o700)
    records = []
    for i, path in enumerate(dict.fromkeys(targets)):
        name = path.relative_to(root).as_posix()
        _target(root, name)
        existed = path.is_file()
        if existed:
            saved = backup / str(i)
            try:
                os.link(path, saved)
            except OSError:  # FAT/exFAT
                shutil.copyfile(path, saved)
                with saved.open("r+b") as f:
                    os.fsync(f.fileno())
        records.append((name, path.stat().st_mode & 0o777 if existed else None))
    with (backup / "pending").open("x", encoding="utf-8") as f:
        json.dump(records, f)
        f.flush()
        os.fsync(f.fileno())
    os.replace(backup / "pending", backup / "journal")
    _sync_dir(backup)
    _sync_dir(gamedir)


def recover_update(gamedir: Path) -> None:
    backup = gamedir / ROLLBACK
    if not backup.exists():
        return
    if backup.is_symlink() or not backup.is_dir():
        raise ValueError("Diretório de recuperação inválido")
    if any(not (p.name.isdecimal() or p.name in {"journal", "pending", "incoming", "restoring", "version"})
           or not p.is_file() or p.is_symlink() for p in backup.iterdir()):
        raise ValueError("Conteúdo de recuperação desconhecido")
    journal = backup / "journal"
    if journal.is_file():
        records = json.loads(journal.read_text(encoding="utf-8"))
        # Check the entire recovery plan before changing even the first live file.
        if not isinstance(records, list) or not records:
            raise ValueError("Plano de recuperação vazio")
        plan = []
        for i, record in enumerate(records):
            if not isinstance(record, list) or len(record) != 2 or not isinstance(record[0], str):
                raise ValueError("Registro de recuperação inválido")
            name, mode = record
            dest = _target(gamedir.parent, name)
            saved = backup / str(i)
            if mode is not None and (type(mode) is not int or not 0 <= mode <= 0o777 or not saved.is_file()):
                raise ValueError("Backup de atualização incompleto")
            plan.append((dest, saved, mode))
        # A failed extraction can occupy the very space needed for a restore.
        for scratch in ("incoming", "restoring", "version"):
            (backup / scratch).unlink(missing_ok=True)
        for dest, saved, mode in reversed(plan):
            if mode is None:
                dest.unlink(missing_ok=True)
            elif not dest.exists() or not saved.samefile(dest):
                # Keep the backup until the whole restore succeeds, even after a second crash.
                tmp = backup / "restoring"
                tmp.unlink(missing_ok=True)
                try:
                    os.link(saved, tmp)
                except OSError:
                    shutil.copyfile(saved, tmp)
                    with tmp.open("r+b") as f:
                        os.fsync(f.fileno())
                    try:
                        tmp.chmod(mode & 0o777)
                    except OSError:
                        pass
                os.replace(tmp, dest)
        for folder in {dest.parent for dest, _, _ in plan}:
            if folder.is_dir():
                _sync_dir(folder)
        journal.unlink()
        _sync_dir(backup)
    shutil.rmtree(backup)
    _last_update(gamedir, "Versão anterior restaurada • Tente de novo")


def _apply_locked(gamedir: Path, force: bool) -> int:
    ports_dir = gamedir.parent.resolve()
    try:
        recover_update(gamedir)
        return _install(gamedir, ports_dir, force)
    except (OSError, ValueError, zipfile.BadZipFile) as exc:
        _last_update(gamedir, "Falha • Confira o cartão e tente de novo")
        print(f"Atualização interrompida: {exc}")
        try:
            recover_update(gamedir)
        except (OSError, ValueError) as restore_error:
            _last_update(gamedir, "Recuperação pendente • Reabra o K Player")
            print(f"Recuperação pendente: {restore_error}")
        return 1


def apply_update(gamedir: Path, force: bool = False) -> int:
    if managed_by_system(gamedir):
        print("Atualizado pelo sistema")
        return 1
    gamedir = gamedir.resolve()
    with (gamedir / ".update.lock").open("a+") as lock:
        if sys.platform.startswith("linux"):
            import fcntl
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                print("Outra atualizacao ja esta em andamento.")
                return 1
        return _apply_locked(gamedir, force)


def _install(gamedir: Path, ports_dir: Path, force: bool) -> int:
    write_progress(gamedir, 5, "Conectando ao GitHub...", "Lendo updates/latest.json")
    info = check_update(gamedir)
    if parse_semver(info["latestVersion"]) < parse_semver(info["currentVersion"]):
        print("Versão anterior ignorada.")
        return 0
    same_version_reinstall = not info.get("updateAvailable")
    if same_version_reinstall and not force:
        write_progress(gamedir, 100, "KPlayer atualizado", "Nenhuma versão mais nova disponível")
        print("KPlayer ja esta na versao mais recente.")
        return 0
    if same_version_reinstall:
        cur_v = str(info.get("latestVersion") or info.get("currentVersion") or CURRENT_FALLBACK)
        write_progress(
            gamedir,
            9,
            f"Reinstalando mesma versão (v{cur_v})...",
            "Aviso confirmado — preservando dados e histórico",
        )

    r36s = info.get("r36s")
    if not isinstance(r36s, dict):
        r36s = {}
    candidates = build_download_candidates(info)
    if not candidates:
        write_progress(gamedir, 0, "Erro ao localizar pacote", "Nenhuma URL válida encontrada")
        print("Nenhuma URL valida de atualizacao encontrada.")
        return 1

    write_progress(gamedir, 12, "Verificando assinatura...", "Consultando checksum SHA-256")
    expected_sha = resolve_expected_sha256(r36s, candidates)
    expected_size = int(r36s.get("sizeBytes") or 0) if str(r36s.get("sizeBytes") or "").isdigit() else 0
    has_user_repo = (gamedir / "update-repo.txt").is_file() and bool(
        (gamedir / "update-repo.txt").read_text(encoding="utf-8", errors="replace").strip()
    )

    # Keep the download on the card rather than filling a RAM-backed /tmp.
    if expected_size and shutil.disk_usage(ports_dir).free < expected_size + 2 * 1024 * 1024:
        write_progress(gamedir, 0, "Espaço insuficiente", "Sem espaço para baixar o pacote no cartão")
        return 1
    with tempfile.TemporaryFile(dir=gamedir) as out:
        downloaded = False
        actual_sha = ""

        for idx, pkg_url in enumerate(candidates):
            hasher = hashlib.sha256()
            total = 0
            last_emit = 0.0
            write_progress(
                gamedir,
                15,
                "Baixando pacote R36S...",
                f"Conectando ao espelho {idx + 1}/{len(candidates)}",
            )
            try:
                out.seek(0)
                out.truncate()
                with urlopen_with_retry(pkg_url, timeout=45, retries=2) as resp:
                    clen_hdr = resp.headers.get("Content-Length") if hasattr(resp, "headers") else None
                    content_len = int(clen_hdr) if clen_hdr and str(clen_hdr).isdigit() else expected_size
                    while True:
                        chunk = resp.read(65536)
                        if not chunk:
                            break
                        total += len(chunk)
                        if total > MAX_PACKAGE_BYTES:
                            raise ValueError("Pacote excede o limite permitido.")
                        hasher.update(chunk)
                        out.write(chunk)
                        now_t = time.monotonic()
                        if now_t - last_emit >= 0.12:
                            last_emit = now_t
                            mb_done = total / (1024 * 1024)
                            if content_len > 0:
                                frac = min(1.0, total / content_len)
                                pct = 15 + int(frac * 63)
                                mb_tot = content_len / (1024 * 1024)
                                write_progress(
                                    gamedir,
                                    pct,
                                    "Baixando pacote R36S...",
                                    f"{mb_done:.1f} MB / {mb_tot:.1f} MB",
                                )
                            else:
                                pct = min(76, 18 + int(mb_done * 2))
                                write_progress(
                                    gamedir,
                                    pct,
                                    "Baixando pacote R36S...",
                                    f"{mb_done:.1f} MB recebidos",
                                )
                write_progress(gamedir, 80, "Validando integridade...", "Conferindo assinatura SHA-256")
                actual_sha = hasher.hexdigest().lower()
                if expected_sha and actual_sha != expected_sha:
                    print(f"Checksum SHA-256 divergente em {pkg_url}; tentando proximo espelho...")
                    continue
                downloaded = True
                break
            except Exception as exc:
                print(f"Falha ao baixar {pkg_url}: {exc}")
                continue

        if not downloaded:
            write_progress(gamedir, 0, "Falha no download", "Não foi possível verificar o pacote")
            print("Nao foi possivel baixar um pacote verificado; atualizacao cancelada.")
            return 1

        write_progress(gamedir, 84, "Verificando pacote ZIP...", "Testando integridade dos arquivos")
        out.flush()
        out.seek(0)
        with zipfile.ZipFile(out) as zf:
            if zf.testzip() is not None:
                write_progress(gamedir, 0, "Pacote corrompido", "ZIP inválido — dados preservados")
                print("Arquivo ZIP corrompido; atualizacao cancelada.")
                return 1

            # Pre-validate uncompressed size and reject symlinks/path traversal
            uncompressed_total = 0
            safe_members: list[tuple[zipfile.ZipInfo, str, Path]] = []
            for member in zf.infolist():
                if member.is_dir():
                    continue
                unix_mode = member.external_attr >> 16
                if stat.S_ISLNK(unix_mode):
                    continue
                norm = member.filename.replace("\\", "/").lstrip("/")
                if not norm or ".." in norm.split("/"):
                    continue
                if any(norm == p or norm.startswith(p) for p in PRESERVE_PREFIXES):
                    continue
                if norm == "kplayer/update-repo.txt" and has_user_repo:
                    continue
                target = _target(ports_dir, norm)
                uncompressed_total += max(0, int(member.file_size))
                if uncompressed_total > MAX_EXTRACT_BYTES:
                    write_progress(gamedir, 0, "Limite de segurança", "Pacote extraído muito grande")
                    print("Pacote extraido excede o limite de seguranca.")
                    return 1
                safe_members.append((member, norm, target))

            if not safe_members:
                write_progress(gamedir, 0, "Pacote vazio", "Nenhum arquivo válido para aplicar")
                print("Pacote sem arquivos validos para aplicar.")
                return 1

            # Compare streams, avoiding writes of unchanged VLC, FFmpeg, fonts and artwork.
            safe_members = [(m, name, path) for m, name, path in safe_members
                            if not _unchanged(zf, m, path)]
            targets = [target for _, _, target in safe_members]
            targets.extend([ports_dir / "KPlayer.sh", gamedir / "installed-version.txt",
                            gamedir / "app-version.txt"])
            needed = _required_space(targets, sum(m.file_size for m, _, _ in safe_members))
            free = shutil.disk_usage(ports_dir).free
            if free < needed:
                missing = (needed - free + 1048575) // 1048576
                write_progress(gamedir, 0, "Espaço insuficiente", f"Libere mais {missing} MiB no cartão")
                return 1
            _begin_update(gamedir, targets)
            total_files = len(safe_members)
            for fidx, (member, _norm, target) in enumerate(safe_members, start=1):
                target.parent.mkdir(parents=True, exist_ok=True)
                tmp_target = gamedir / ROLLBACK / "incoming"
                with zf.open(member) as src_f, tmp_target.open("wb") as dst_f:
                    shutil.copyfileobj(src_f, dst_f)
                    dst_f.flush()
                    os.fsync(dst_f.fileno())
                mode = (member.external_attr >> 16) & 0o777
                if target.name in EXECUTABLE_NAMES or (
                    target.name.startswith("KPlayer") and target.name.endswith(".sh")
                ):
                    mode = 0o755
                elif not mode:
                    mode = 0o644
                try:
                    os.chmod(tmp_target, mode)
                except OSError:
                    pass
                os.replace(tmp_target, target)
                if fidx == 1 or fidx == total_files or fidx % 2 == 0:
                    pct = 86 + int((fidx / total_files) * 11)
                    write_progress(
                        gamedir,
                        pct,
                        "Instalando atualização...",
                        f"Arquivo {fidx}/{total_files} (dados preservados)",
                    )

    new_ver = str(info.get("latestVersion") or "").strip()
    if new_ver:
        for version_file in ("installed-version.txt", "app-version.txt"):
            tmp_version = gamedir / ROLLBACK / "version"
            tmp_version.write_text(new_ver + "\n", encoding="utf-8")
            os.replace(tmp_version, gamedir / version_file)
    write_progress(gamedir, 98, "Atualizando lançador KPlayer.sh...", new_ver)
    if not ensure_stable_launcher(ports_dir, gamedir, new_ver or CURRENT_FALLBACK):
        raise OSError("Falha ao instalar o lançador")
    for folder in {target.parent for target in targets}:
        _sync_dir(folder)
    (gamedir / ROLLBACK / "journal").unlink()
    _sync_dir(gamedir / ROLLBACK)
    shutil.rmtree(gamedir / ROLLBACK, ignore_errors=True)
    # Sync updated libkp_overlay.so to /usr/local/lib and restart Mini-Player service if installed
    try:
        src_so = gamedir / "libkp_overlay.so"
        dst_so = Path("/usr/local/lib/libkp_overlay.so")
        if src_so.is_file() and dst_so.is_file() and os.access(dst_so.parent, os.W_OK):
            src_bytes = src_so.read_bytes()
            if src_bytes[:4] == b"\x7fELF" and src_bytes != dst_so.read_bytes():
                tmp_so = dst_so.with_name("libkp_overlay.so.upd")
                tmp_so.write_bytes(src_bytes)
                os.chmod(tmp_so, 0o755)
                os.replace(tmp_so, dst_so)
        if shutil.which("systemctl") and Path("/etc/systemd/system/kplayer-miniplayer.service").is_file():
            subprocess.run(
                ["systemctl", "try-restart", "kplayer-miniplayer.service"],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                timeout=5,
                check=False,
            )
    except Exception:
        pass
    write_progress(
        gamedir,
        100,
        "Atualização concluída!",
        f"Reiniciando KPlayer v{new_ver or CURRENT_FALLBACK}...",
    )
    _last_update(gamedir, f"v{new_ver or CURRENT_FALLBACK} instalada com sucesso")
    print(f"Atualizado para v{new_ver} preservando dados e historico. Reiniciando...")
    return 42

def main() -> None:
    gamedir = Path(__file__).resolve().parent
    cmd = sys.argv[1] if len(sys.argv) > 1 else "check"
    if cmd == "recover":
        with (gamedir / ".update.lock").open("a+") as lock:
            if sys.platform.startswith("linux"):
                import fcntl
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            recover_update(gamedir)
        return
    if cmd == "check":
        print(json.dumps(check_update(gamedir), ensure_ascii=False))
        return
    if cmd == "check-tsv":
        out = Path(sys.argv[2]) if len(sys.argv) > 2 else None
        write_check_tsv(check_update(gamedir), out)
        return
    if cmd == "apply":
        force = "--force" in sys.argv[2:] or "force" in sys.argv[2:]
        sys.exit(apply_update(gamedir, force=force))
    print("Uso: updater.py [check|check-tsv [out]|apply [--force]]")
    sys.exit(2)


if __name__ == "__main__":
    main()
