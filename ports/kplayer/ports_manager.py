#!/usr/bin/env python3
"""KPlayer Ports Manager & Uninstaller (R36S + Web).

Reads a PortMaster/EmulationStation `ports/` directory and its `gamelist.xml`,
verifies launcher `.sh` scripts, port folders, cover images and sizes, and
safely uninstalls a port (deleting the `.sh`, the port folder, and its
`gamelist.xml` entry atomically while protecting KPlayer and PortMaster).

Subcommands:
  list [--ports-dir PATH] [--json] [--tsv OUT_PATH]
  uninstall --id ID [--ports-dir PATH] [--out OUT_PATH]
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
from typing import Any

MAX_GAMELIST_BYTES = 2 * 1024 * 1024
MAX_SH_READ_BYTES = 64 * 1024
MAX_WALK_ENTRIES = 20000

IMAGE_EXTS = (".png", ".jpg", ".jpeg", ".webp", ".gif")
SYSTEM_DIRS = {
    "portmaster",
    "images",
    "media",
    "manuals",
    "videos",
    "downloaded_images",
    "downloaded_videos",
    "screenshots",
    "marquees",
    "bezels",
    ".cache",
}
PROTECTED_IDS = {
    "kplayer",
    "kplayer (beta)",
    "kplayer-beta",
    "portmaster",
    "port master",
}

GAMEDIR_PATTERNS = (
    re.compile(r'^\s*(?:export\s+)?GAMEDIR\s*=\s*["\']?([^"\'\r\n#]+)', re.MULTILINE),
    re.compile(r'^\s*(?:export\s+)?PORTDIR\s*=\s*["\']?([^"\'\r\n#]+)', re.MULTILINE),
    re.compile(r'^\s*(?:export\s+)?GAME_DIR\s*=\s*["\']?([^"\'\r\n#]+)', re.MULTILINE),
    re.compile(r'^\s*cd\s+["\']?([^"\'\r\n#;&|]+)', re.MULTILINE),
)


def _clean_tsv(value: Any, limit: int = 220) -> str:
    text = re.sub(r"[\t\r\n]+", " ", str(value or "")).strip()
    return text[:limit]


def _normalize_key(name: str) -> str:
    return re.sub(r"[^a-z0-9]+", "", name.lower())


def _is_within(candidate: Path, root: Path) -> bool:
    try:
        cand_r = candidate.resolve(strict=False)
        root_r = root.resolve(strict=True)
        return os.path.commonpath([str(cand_r), str(root_r)]) == str(root_r) and cand_r != root_r
    except (OSError, ValueError):
        return False


def _is_direct_child(candidate: Path, root: Path) -> bool:
    try:
        root_r = root.resolve(strict=True)
        parent_r = candidate.parent.resolve(strict=True)
        if parent_r != root_r:
            return False
        name = candidate.name
        if not name or name in (".", "..") or "/" in name or "\\" in name:
            return False
        return True
    except (OSError, ValueError):
        return False


def _is_protected_entry(stem: str, folder_name: str, sh_name: str) -> bool:
    checks = (stem, folder_name, Path(sh_name).stem if sh_name else "")
    for raw in checks:
        low = raw.strip().lower()
        norm = _normalize_key(raw)
        if low in PROTECTED_IDS or norm in ("kplayer", "kplayerbeta", "portmaster"):
            return True
        if low.startswith("kplayer ") or low.startswith("kplayer-v") or low.startswith("kplayer_"):
            return True
    return False


def detect_ports_dir(explicit: str = "") -> Path:
    if explicit:
        return Path(explicit).expanduser()
    env_dir = os.environ.get("KPLAYER_PORTS_DIR", "").strip()
    if env_dir:
        return Path(env_dir).expanduser()
    self_parent = Path(__file__).resolve().parents[1]
    candidates = [
        self_parent,
        Path("/roms/ports"),
        Path("/roms2/ports"),
        Path("/storage/roms/ports"),
    ]
    for cand in candidates:
        try:
            if cand.is_dir() and ((cand / "gamelist.xml").is_file() or any(cand.glob("*.sh"))):
                return cand
        except OSError:
            continue
    return self_parent


def parse_gamelist(ports_dir: Path) -> tuple[bool, list[dict[str, str]]]:
    xml_path = ports_dir / "gamelist.xml"
    if not xml_path.is_file():
        return False, []
    try:
        if xml_path.stat().st_size > MAX_GAMELIST_BYTES:
            return True, []
        raw = xml_path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return False, []
    # Reject DTD/entity declarations to keep XML parsing safe.
    if re.search(r"<!\s*(DOCTYPE|ENTITY)\b", raw, flags=re.IGNORECASE):
        return True, []
    try:
        root = ET.fromstring(raw)
    except ET.ParseError:
        return True, []
    entries: list[dict[str, str]] = []
    for node in root.findall("game"):
        p_txt = (node.findtext("path") or "").strip()
        if not p_txt:
            continue
        entries.append({
            "path": p_txt,
            "name": (node.findtext("name") or "").strip(),
            "desc": (node.findtext("desc") or "").strip(),
            "image": (node.findtext("image") or "").strip(),
            "developer": (node.findtext("developer") or "").strip(),
            "genre": (node.findtext("genre") or "").strip(),
            "releasedate": (node.findtext("releasedate") or "").strip(),
        })
    return True, entries


def _resolve_gamelist_rel(ports_dir: Path, raw: str) -> Path | None:
    cleaned = raw.strip().replace("\\", "/")
    if not cleaned:
        return None
    if cleaned.startswith("./"):
        cleaned = cleaned[2:]
    if cleaned.startswith("/"):
        cand = Path(cleaned)
    else:
        cand = ports_dir / cleaned
    if not _is_within(cand, ports_dir):
        return None
    return cand


def _extract_folder_from_sh(sh_path: Path, ports_dir: Path, dir_map: dict[str, str]) -> str:
    try:
        with sh_path.open("r", encoding="utf-8", errors="replace") as fh:
            content = fh.read(MAX_SH_READ_BYTES)
    except OSError:
        return ""
    for pat in GAMEDIR_PATTERNS:
        for match in pat.finditer(content):
            expr = match.group(1).strip()
            # Drop trailing shell expressions or quotes
            expr = expr.split("||", 1)[0].split("&&", 1)[0].strip().strip("\"'")
            if not expr or expr in ("$GAMEDIR", "${GAMEDIR}", "$directory", "$script_dir"):
                continue
            # Common PortMaster forms:
            #   /$directory/ports/<folder>
            #   $directory/ports/<folder>
            #   $script_dir/<folder>
            #   $(dirname "$0")/<folder>
            #   ./<folder>
            m = re.search(r"/ports/([^/$\s\"']+)(?:/.*)?$", expr)
            if m:
                cand_name = m.group(1).strip()
            elif "/" in expr:
                parts = [p for p in expr.split("/") if p and p != "."]
                if len(parts) == 2 and parts[0].startswith(("$", "{")):
                    cand_name = parts[1].strip()
                elif len(parts) >= 2 and parts[0].startswith("$("):
                    cand_name = parts[-1].strip()
                elif len(parts) == 1:
                    cand_name = parts[0].strip()
                else:
                    continue
            else:
                cand_name = expr
            if not cand_name or cand_name.startswith("$") or cand_name in (".", ".."):
                continue
            low = cand_name.lower()
            if low in SYSTEM_DIRS:
                continue
            real = dir_map.get(low)
            if real and (ports_dir / real).is_dir():
                return real
    return ""


def _measure_folder(folder: Path) -> tuple[int, int]:
    total_bytes = 0
    file_count = 0
    seen = 0
    try:
        for dirpath, dirnames, filenames in os.walk(folder, followlinks=False):
            # Avoid descending into symlinked directories
            dirnames[:] = [
                d for d in dirnames
                if not os.path.islink(os.path.join(dirpath, d))
            ]
            for fn in filenames:
                seen += 1
                if seen > MAX_WALK_ENTRIES:
                    return total_bytes, file_count
                fp = os.path.join(dirpath, fn)
                try:
                    if os.path.islink(fp):
                        continue
                    st = os.lstat(fp)
                    if os.path.isfile(fp):
                        total_bytes += st.st_size
                        file_count += 1
                except OSError:
                    continue
    except OSError:
        pass
    return total_bytes, file_count


def _find_fallback_image(ports_dir: Path, stem: str, folder_name: str) -> str:
    img_dir = ports_dir / "images"
    candidates: list[Path] = []
    if img_dir.is_dir():
        for ext in IMAGE_EXTS:
            candidates.append(img_dir / f"{stem}{ext}")
            candidates.append(img_dir / f"{stem}-image{ext}")
            candidates.append(img_dir / f"{stem}-thumb{ext}")
            if folder_name:
                candidates.append(img_dir / f"{folder_name}{ext}")
    if folder_name:
        fdir = ports_dir / folder_name
        if fdir.is_dir():
            for nm in ("cover", "screenshot", "icon", "thumb", "box"):
                for ext in IMAGE_EXTS:
                    candidates.append(fdir / f"{nm}{ext}")
    for cand in candidates:
        try:
            if cand.is_file() and _is_within(cand, ports_dir):
                return str(cand.relative_to(ports_dir)).replace("\\", "/")
        except (OSError, ValueError):
            continue
    return ""


def scan_ports(ports_dir: Path) -> dict[str, Any]:
    if not ports_dir.is_dir():
        return {
            "ok": True,
            "portsDir": str(ports_dir),
            "gamelistFound": False,
            "totalPorts": 0,
            "totalBytes": 0,
            "ports": [],
        }

    gamelist_found, gl_entries = parse_gamelist(ports_dir)
    dir_map: dict[str, str] = {}
    dir_norm_map: dict[str, list[str]] = {}
    sh_files: dict[str, Path] = {}

    try:
        for entry in sorted(ports_dir.iterdir(), key=lambda p: p.name.lower()):
            name = entry.name
            if name.startswith("."):
                continue
            if entry.is_dir() and not entry.is_symlink():
                if name.lower() not in SYSTEM_DIRS:
                    dir_map[name.lower()] = name
                    norm = _normalize_key(name)
                    if norm:
                        dir_norm_map.setdefault(norm, []).append(name)
            elif (entry.is_file() or entry.is_symlink()) and name.lower().endswith(".sh"):
                sh_files[name.lower()] = entry
    except OSError:
        pass

    gl_by_sh: dict[str, dict[str, str]] = {}
    orphan_gl: list[dict[str, str]] = []
    for gl in gl_entries:
        rel = _resolve_gamelist_rel(ports_dir, gl["path"])
        if rel is None or rel.parent.resolve(strict=False) != ports_dir.resolve(strict=False):
            continue
        base = rel.name.lower()
        if base.endswith(".sh"):
            gl_by_sh[base] = gl
        else:
            orphan_gl.append(gl)

    matched_folders: set[str] = set()
    ports: list[dict[str, Any]] = []

    def build_entry(sh_name: str, sh_path: Path | None, gl: dict[str, str] | None, forced_folder: str = "") -> dict[str, Any]:
        stem = Path(sh_name).stem if sh_name else forced_folder
        sh_exists = bool(sh_path and (sh_path.is_file() or sh_path.is_symlink()) and _is_direct_child(sh_path, ports_dir))
        sh_size = 0
        if sh_exists and sh_path is not None:
            try:
                sh_size = sh_path.lstat().st_size
            except OSError:
                sh_size = 0

        folder_name = forced_folder
        if not folder_name and sh_exists and sh_path is not None:
            folder_name = _extract_folder_from_sh(sh_path, ports_dir, dir_map)
        if not folder_name and stem:
            exact = dir_map.get(stem.lower())
            if exact:
                folder_name = exact
            else:
                norm_matches = dir_norm_map.get(_normalize_key(stem), [])
                if len(norm_matches) == 1:
                    folder_name = norm_matches[0]

        folder_path = (ports_dir / folder_name) if folder_name else None
        folder_exists = bool(
            folder_path
            and folder_path.is_dir()
            and not folder_path.is_symlink()
            and _is_direct_child(folder_path, ports_dir)
            and folder_name.lower() not in SYSTEM_DIRS
        )
        if folder_exists:
            matched_folders.add(folder_name.lower())

        files_count = 0
        folder_bytes = 0
        if folder_exists and folder_path is not None:
            folder_bytes, files_count = _measure_folder(folder_path)
        total_bytes = sh_size + folder_bytes
        if sh_exists:
            files_count += 1

        img_rel = ""
        img_exists = False
        if gl and gl.get("image"):
            cand_img = _resolve_gamelist_rel(ports_dir, gl["image"])
            if cand_img and cand_img.is_file() and cand_img.suffix.lower() in IMAGE_EXTS:
                try:
                    img_rel = str(cand_img.relative_to(ports_dir)).replace("\\", "/")
                    img_exists = True
                except ValueError:
                    pass
        if not img_exists:
            fb = _find_fallback_image(ports_dir, stem, folder_name if folder_exists else "")
            if fb:
                img_rel = fb
                img_exists = True

        protected = _is_protected_entry(stem, folder_name, sh_name)
        in_gamelist = gl is not None

        issues: list[str] = []
        if not sh_exists:
            issues.append("Script .sh ausente")
        if not folder_exists:
            issues.append("Pasta do port não encontrada")
        if not img_exists:
            issues.append("Sem imagem")
        if not in_gamelist:
            issues.append("Fora do gamelist.xml")

        if protected:
            status = "protected"
        elif sh_exists and folder_exists:
            status = "ok"
        elif sh_exists and not folder_exists:
            status = "no_folder"
        elif folder_exists and not sh_exists:
            status = "no_sh"
        else:
            status = "missing"

        display_name = (gl.get("name") if gl else "") or stem.replace("_", " ").replace("-", " ").strip() or sh_name
        desc = (gl.get("desc") if gl else "") or (
            "Port protegido do sistema." if protected
            else "Sem descrição no gamelist.xml." if in_gamelist
            else "Entrada detectada diretamente na pasta ports."
        )
        desc = re.sub(r"\s+", " ", desc).strip()
        port_id = _safe_id(sh_name or folder_name)

        return {
            "id": port_id,
            "name": display_name[:120],
            "desc": desc[:320],
            "developer": (gl.get("developer") if gl else "")[:80],
            "genre": (gl.get("genre") if gl else "")[:60],
            "shName": sh_name,
            "shPath": str(sh_path) if sh_exists and sh_path is not None else "",
            "shExists": sh_exists,
            "folderName": folder_name if folder_exists else "",
            "folderPath": str(folder_path) if folder_exists and folder_path is not None else "",
            "folderExists": folder_exists,
            "imageRel": img_rel,
            "imagePath": str(ports_dir / img_rel) if img_exists and img_rel else "",
            "imageExists": img_exists,
            "inGamelist": in_gamelist,
            "gamelistPath": gl.get("path", "") if gl else "",
            "protected": protected,
            "sizeBytes": total_bytes,
            "filesCount": files_count,
            "status": status,
            "issues": issues,
        }

    # 1. All discovered .sh scripts (merged with matching gamelist.xml entry)
    for sh_low, sh_path in sh_files.items():
        gl = gl_by_sh.pop(sh_low, None)
        ports.append(build_entry(sh_path.name, sh_path, gl))

    # 2. Gamelist entries whose .sh file is missing
    for gl in gl_by_sh.values():
        rel = _resolve_gamelist_rel(ports_dir, gl["path"])
        sh_name = rel.name if rel else Path(gl["path"]).name
        ports.append(build_entry(sh_name, ports_dir / sh_name, gl))

    # 3. Orphan non-script gamelist entries (if any)
    for gl in orphan_gl:
        rel = _resolve_gamelist_rel(ports_dir, gl["path"])
        if rel is None:
            continue
        folder_name = rel.name if rel.is_dir() else ""
        ports.append(build_entry("", None, gl, forced_folder=folder_name))

    # 4. Unreferenced port folders (no .sh and no gamelist.xml entry)
    for low_dir, real_dir in sorted(dir_map.items()):
        if low_dir in matched_folders:
            continue
        ports.append(build_entry("", None, None, forced_folder=real_dir))

    ports.sort(key=lambda p: (1 if p["protected"] else 0, p["name"].lower()))
    total_bytes = sum(int(p["sizeBytes"]) for p in ports)
    return {
        "ok": True,
        "portsDir": str(ports_dir),
        "gamelistFound": gamelist_found,
        "totalPorts": len(ports),
        "totalBytes": total_bytes,
        "ports": ports,
    }


def _safe_id(raw: str) -> str:
    cleaned = re.sub(r"[^A-Za-z0-9._() -]+", "_", str(raw or "").strip())
    return cleaned[:120] or "port"


def _remove_from_gamelist(ports_dir: Path, target_sh: str, target_folder: str, target_gl_path: str) -> bool:
    xml_path = ports_dir / "gamelist.xml"
    if not xml_path.is_file():
        return False
    try:
        if xml_path.stat().st_size > MAX_GAMELIST_BYTES:
            return False
        raw = xml_path.read_text(encoding="utf-8", errors="replace")
        if re.search(r"<!\s*(DOCTYPE|ENTITY)\b", raw, flags=re.IGNORECASE):
            return False
        tree = ET.ElementTree(ET.fromstring(raw))
    except (OSError, ET.ParseError):
        return False

    root = tree.getroot()
    match_names = set()
    if target_sh:
        match_names.add(target_sh.lower())
    if target_folder:
        match_names.add(target_folder.lower())
    match_gl = target_gl_path.strip().replace("\\", "/").lstrip("./").lower()

    removed = False
    for game in list(root.findall("game")):
        p_txt = (game.findtext("path") or "").strip().replace("\\", "/")
        p_norm = p_txt.lstrip("./").lower()
        p_base = Path(p_txt).name.lower() if p_txt else ""
        if (match_gl and p_norm == match_gl) or (p_base and p_base in match_names):
            root.remove(game)
            removed = True

    if not removed:
        return False

    bak = ports_dir / "gamelist.xml.bak"
    tmp = ports_dir / f"gamelist.xml.{os.getpid()}.tmp"
    try:
        shutil.copy2(xml_path, bak)
        if hasattr(ET, "indent"):
            ET.indent(tree, space="  ")
        tree.write(tmp, encoding="utf-8", xml_declaration=True)
        os.replace(tmp, xml_path)
        return True
    except OSError:
        try:
            if tmp.exists():
                tmp.unlink()
        except OSError:
            pass
        return False


def uninstall_port(ports_dir: Path, port_id: str) -> tuple[int, dict[str, Any]]:
    data = scan_ports(ports_dir)
    target = next((p for p in data["ports"] if p["id"] == port_id), None)
    if target is None:
        return 1, {"ok": False, "error": "Port não encontrado na pasta ports."}
    if target["protected"]:
        return 3, {"ok": False, "error": "Este port é protegido e não pode ser desinstalado."}

    deleted_sh = False
    deleted_folder = False
    errors: list[str] = []

    sh_name = str(target.get("shName") or "")
    folder_name = str(target.get("folderName") or "")

    # 1. Remove launcher .sh script (strict direct child inside ports_dir)
    if sh_name:
        sh_path = ports_dir / sh_name
        if _is_direct_child(sh_path, ports_dir) and (sh_path.is_file() or sh_path.is_symlink()):
            try:
                sh_path.unlink()
                deleted_sh = True
            except OSError as exc:
                errors.append(f"Falha ao remover {sh_name}: {exc.strerror or exc}")

    # 2. Remove port directory (strict direct child, real directory, non-system, non-symlink)
    if folder_name and folder_name.lower() not in SYSTEM_DIRS:
        folder_path = ports_dir / folder_name
        if (
            _is_direct_child(folder_path, ports_dir)
            and folder_path.is_dir()
            and not folder_path.is_symlink()
        ):
            try:
                shutil.rmtree(folder_path)
                deleted_folder = True
            except OSError as exc:
                errors.append(f"Falha ao remover pasta {folder_name}: {exc.strerror or exc}")

    # 3. Remove matching entry from gamelist.xml
    removed_gamelist = _remove_from_gamelist(
        ports_dir,
        sh_name,
        folder_name,
        str(target.get("gamelistPath") or ""),
    )

    ok = len(errors) == 0 and (deleted_sh or deleted_folder or removed_gamelist)
    result: dict[str, Any] = {
        "ok": ok,
        "id": port_id,
        "name": target["name"],
        "deletedSh": deleted_sh,
        "shName": sh_name,
        "deletedFolder": deleted_folder,
        "folderName": folder_name,
        "removedFromGamelist": removed_gamelist,
        "freedBytes": int(target["sizeBytes"]) if (deleted_sh or deleted_folder) else 0,
        "removedFiles": int(target["filesCount"]) if (deleted_sh or deleted_folder) else 0,
        "errors": errors,
    }
    if not ok and not errors:
        result["error"] = "Nenhum arquivo deste port pôde ser removido."
    return (0 if ok else 1), result


def write_tsv(data: dict[str, Any], out_path: Path) -> None:
    lines: list[str] = []
    # Header metadata line prefixed with '#'
    lines.append(
        f"#PORTS\t{_clean_tsv(data['portsDir'], 240)}\t{1 if data['gamelistFound'] else 0}\t{data['totalPorts']}\t{data['totalBytes']}"
    )
    for p in data["ports"]:
        issues = " · ".join(p.get("issues") or [])
        fields = [
            _clean_tsv(p["id"], 120),
            _clean_tsv(p["name"], 120),
            _clean_tsv(p["desc"], 240),
            _clean_tsv(p["shName"], 120),
            "1" if p["shExists"] else "0",
            _clean_tsv(p["folderName"], 120),
            "1" if p["folderExists"] else "0",
            _clean_tsv(p["imagePath"], 260),
            "1" if p["imageExists"] else "0",
            "1" if p["inGamelist"] else "0",
            "1" if p["protected"] else "0",
            str(int(p["sizeBytes"])),
            str(int(p["filesCount"])),
            _clean_tsv(p["status"], 24),
            _clean_tsv(issues, 180),
        ]
        lines.append("\t".join(fields))
    tmp = out_path.with_name(f"{out_path.name}.{os.getpid()}.tmp")
    tmp.write_text("\n".join(lines) + "\n", encoding="utf-8")
    os.replace(tmp, out_path)


def main() -> int:
    parser = argparse.ArgumentParser(description="KPlayer Ports Uninstaller")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_list = sub.add_parser("list")
    p_list.add_argument("--ports-dir", default="")
    p_list.add_argument("--json", action="store_true")
    p_list.add_argument("--tsv", default="")

    p_del = sub.add_parser("uninstall")
    p_del.add_argument("--ports-dir", default="")
    p_del.add_argument("--id", required=True)
    p_del.add_argument("--out", default="")

    args = parser.parse_args()
    ports_dir = detect_ports_dir(args.ports_dir)

    if args.cmd == "list":
        data = scan_ports(ports_dir)
        if args.tsv:
            write_tsv(data, Path(args.tsv))
        if args.json or not args.tsv:
            sys.stdout.write(json.dumps(data, ensure_ascii=False) + "\n")
        return 0

    code, res = uninstall_port(ports_dir, args.id)
    if args.out:
        out_p = Path(args.out)
        tmp = out_p.with_name(f"{out_p.name}.{os.getpid()}.tmp")
        tmp.write_text(json.dumps(res, ensure_ascii=False) + "\n", encoding="utf-8")
        os.replace(tmp, out_p)
    sys.stdout.write(json.dumps(res, ensure_ascii=False) + "\n")
    return code


if __name__ == "__main__":
    raise SystemExit(main())
