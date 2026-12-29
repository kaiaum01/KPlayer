#!/usr/bin/env python3
"""Unlimited, category-by-category IPTV/VOD fetcher for KPlayer R36S.

Supports:
  - Canais (https://canais-saimo.pages.dev/)
  - Filmes (https://filmes-saimo.pages.dev/) — all ~31k+ movies by shelf, category, genre, and A-Z
  - Séries (https://filmes-saimo.pages.dev/) — all ~12k+ series by shelf, category, genre, and A-Z,
    plus on-demand full season/episode loading (zero caps)
  - Usuário (ports/kplayer/iptv_usuario/ files + playlists.txt URLs) — zero channel cap

CLI subcommands:
  iptv_fetch.py categories <canais|filmes|series|usuario> <out_tsv> [--refresh]
  iptv_fetch.py list <canais|filmes|series|usuario> <cat_id> <out_m3u8> [--refresh]
  iptv_fetch.py episodes <letter> <shard> <title> <out_m3u8> [--refresh]
  iptv_fetch.py user-add-url <url> [name]
  iptv_fetch.py user-list <out_tsv>
"""
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import hashlib
import html as html_lib
import http.cookiejar
import ipaddress
import json
import os
import re
import sys
import time
import unicodedata
import urllib.parse
import urllib.request

import gzip
import xml.etree.ElementTree as ET
from datetime import datetime, timezone

CANAIS_BASE = "https://canais-saimo.pages.dev/"
RAMYS_CANAIS_URL = "https://raw.githubusercontent.com/Ramys/Iptv-Brasil-2026/master/Canais.m3u8"
IPTV_ORG_INDEX_URL = "https://iptv-org.github.io/iptv/index.m3u"
IPTV_ORG_LANG_URL = "https://iptv-org.github.io/iptv/index.language.m3u"
IPTV_ORG_BR_URL = "https://iptv-org.github.io/iptv/countries/br.m3u"
EPG_BR_URLS = (
    "https://epgshare01.online/epgshare01/epg_ripper_BR1.xml.gz",
    "https://www.open-epg.com/files/brazil1.xml.gz",
)
FILMES_BASE = "https://filmes-saimo.pages.dev/"
PORNHUB_API_BASE = "https://www.pornhub.com/webmasters"
XVIDEOS_BASE = "https://www.xvideos.com"
ADULT_VIDEO_ID_RE = re.compile(r"^[a-zA-Z0-9_-]{4,40}$")
ADULT_CAT_SLUG_RE = re.compile(r"^[a-zA-Z0-9_-]{1,60}$")
ADULT_ALLOWED_HOST_SUFFIXES = (
    "pornhub.com",
    "phncdn.com",
    "xvideos.com",
    "xvideos-cdn.com",
    "xnxx-cdn.com",
)
UA = "KPlayer-R36S/2.2.1"
BROWSER_UA = (
    "Mozilla/5.0 (X11; Linux aarch64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36"
)

CACHE_DIR = Path("iptv/.cache")
USER_DIR = Path("iptv_usuario")
USER_PLAYLISTS_FILE = USER_DIR / "playlists.txt"

CAT_LABELS = {
    "anime": "Animes",
    "dorama": "Doramas",
    "kids": "Kids",
    "novela": "Novelas",
}

ATTR_RE = re.compile(r'([a-zA-Z0-9_-]+)="([^"]*)"')


def is_safe_url(raw: str) -> bool:
    try:
        parsed = urllib.parse.urlparse(raw.strip())
    except Exception:
        return False
    if parsed.scheme not in ("http", "https"):
        return False
    host = (parsed.hostname or "").lower()
    if not host or host in ("localhost", "127.0.0.1", "0.0.0.0", "::1"):
        return False
    try:
        ip = ipaddress.ip_address(host)
        if ip.is_private or ip.is_loopback or ip.is_link_local or ip.is_reserved:
            return False
    except ValueError:
        pass
    return True


def is_valid_adult_video_id(video_id: str) -> bool:
    return bool(video_id and ADULT_VIDEO_ID_RE.fullmatch(video_id.strip()))


def is_allowed_adult_url(raw: str) -> bool:
    if not is_safe_url(raw):
        return False
    parsed = urllib.parse.urlparse(raw.strip())
    if parsed.scheme != "https":
        return False
    host = (parsed.hostname or "").lower()
    return any(host == suf or host.endswith("." + suf) for suf in ADULT_ALLOWED_HOST_SUFFIXES)


def _adult_http_get(
    url: str,
    timeout: int = 16,
    max_bytes: int = 4 * 1024 * 1024,
    opener: urllib.request.OpenerDirector | None = None,
    extra_headers: dict[str, str] | None = None,
) -> str:
    if not is_allowed_adult_url(url):
        raise ValueError("Host não permitido para API +18")
    headers = {
        "User-Agent": BROWSER_UA,
        "Accept": "application/json, text/html;q=0.9, */*;q=0.8",
        "Accept-Language": "en-US,en;q=0.9,pt-BR;q=0.7",
    }
    if opener is None:
        headers["Cookie"] = "age_verified=1; accessAgeDisclaimerPH=1; platform=pc"
    if extra_headers:
        headers.update(extra_headers)
    req = urllib.request.Request(url, headers=headers)
    open_fn = opener.open if opener is not None else urllib.request.urlopen
    with open_fn(req, timeout=timeout) as resp:
        final_url = resp.geturl()
        if final_url and not is_allowed_adult_url(final_url):
            raise ValueError("Redirecionamento fora do domínio permitido")
        return resp.read(max_bytes).decode("utf-8", errors="replace")


def _adult_api_json(endpoint: str, params: dict[str, str] | None = None, cache_key: str = "", ttl: int = 900, refresh: bool = False) -> dict:
    query = urllib.parse.urlencode(params or {})
    url = f"{PORNHUB_API_BASE}/{endpoint.lstrip('/')}" + (f"?{query}" if query else "")
    CACHE_DIR.mkdir(parents=True, exist_ok=True)
    cache_path = CACHE_DIR / re.sub(r"[^a-zA-Z0-9._-]", "_", cache_key) if cache_key else None
    if cache_path and not refresh and cache_path.is_file():
        try:
            if time.time() - cache_path.stat().st_mtime < ttl and cache_path.stat().st_size > 2:
                return json.loads(cache_path.read_text(encoding="utf-8", errors="replace"))
        except Exception:
            pass
    try:
        text = _adult_http_get(url)
        data = json.loads(text)
        if cache_path and isinstance(data, dict):
            tmp = cache_path.with_suffix(".tmp")
            tmp.write_text(text, encoding="utf-8")
            os.replace(tmp, cache_path)
        return data if isinstance(data, dict) else {}
    except Exception:
        if cache_path and cache_path.is_file():
            try:
                return json.loads(cache_path.read_text(encoding="utf-8", errors="replace"))
            except Exception:
                pass
        raise


def load_adult_categories(refresh: bool = False) -> list[tuple[str, str, int]]:
    rows: list[tuple[str, str, int]] = [
        ("ord:mostviewed:weekly", "Mais vistos (Semana)", 30),
        ("ord:mostviewed:monthly", "Mais vistos (Mês)", 30),
        ("ord:newest:weekly", "Mais recentes", 30),
        ("ord:rating:weekly", "Melhor avaliados", 30),
        ("ord:mostviewed:all", "Populares (Geral)", 30),
    ]
    try:
        data = _adult_api_json("categories", cache_key="adult18_categories.json", ttl=3600, refresh=refresh)
        cats = data.get("categories") or []
        seen: set[str] = set()
        parsed_cats: list[tuple[str, str]] = []
        for item in cats:
            if not isinstance(item, dict):
                continue
            raw_cat = str(item.get("category") or "").strip()
            if not raw_cat:
                continue
            slug = re.sub(r"[^a-zA-Z0-9_-]", "-", raw_cat.lower()).strip("-")
            if not slug or slug in seen or not ADULT_CAT_SLUG_RE.fullmatch(slug):
                continue
            seen.add(slug)
            label = sanitize_title(raw_cat.replace("-", " ").title())
            parsed_cats.append((f"cat:{slug}", label))
        parsed_cats.sort(key=lambda pair: pair[1].lower())
        for cid, cname in parsed_cats:
            rows.append((cid, cname, 30))
    except Exception:
        pass
    return rows


def load_adult_items(cat_id: str, refresh: bool = False) -> list[dict[str, str]]:
    params: dict[str, str] = {"thumbsize": "medium", "page": "1"}
    group_label = "+18"
    if cat_id.startswith("ord:"):
        parts = cat_id.split(":")
        ordering = parts[1] if len(parts) > 1 and parts[1] in ("mostviewed", "newest", "rating", "featured") else "mostviewed"
        period = parts[2] if len(parts) > 2 and parts[2] in ("weekly", "monthly", "all") else "weekly"
        params["ordering"] = ordering
        params["period"] = period
        group_label = f"+18 • {ordering}"
    elif cat_id.startswith("cat:"):
        slug = re.sub(r"[^a-zA-Z0-9_-]", "", cat_id[4:])[:60]
        if slug:
            params["category"] = slug
            group_label = sanitize_title(slug.replace("-", " ").title())
        params["ordering"] = "mostviewed"
        params["period"] = "weekly"
    elif cat_id.startswith("search:"):
        query = sanitize_title(cat_id[7:])[:80]
        if query:
            params["search"] = query
            group_label = f"Busca • {query}"
        params["ordering"] = "mostviewed"
    else:
        params["ordering"] = "mostviewed"
        params["period"] = "weekly"

    ckey = "adult18_list_" + hashlib.sha1(cat_id.encode("utf-8", errors="ignore")).hexdigest()[:12] + ".json"
    data = _adult_api_json("search", params=params, cache_key=ckey, ttl=600, refresh=refresh)
    videos = data.get("videos") or []
    entries: list[dict[str, str]] = []
    for v in videos:
        if not isinstance(v, dict):
            continue
        vid = str(v.get("video_id") or "").strip()
        if not is_valid_adult_video_id(vid):
            continue
        title = sanitize_title(str(v.get("title") or f"Vídeo {vid}"))
        thumb = str(v.get("default_thumb") or v.get("thumb") or "").strip()
        if thumb and not is_safe_url(thumb):
            thumb = ""
        dur = sanitize_title(str(v.get("duration") or ""))
        views = v.get("views")
        rating = v.get("rating")
        meta_parts: list[str] = []
        if dur:
            meta_parts.append(dur)
        if views is not None:
            meta_parts.append(f"{views} views")
        if rating is not None:
            try:
                meta_parts.append(f"{round(float(rating))}%")
            except (TypeError, ValueError):
                pass
        entries.append(
            {
                "name": title,
                "url": f"kplayer-adult://pornhub/{vid}",
                "logo": thumb,
                "group": group_label,
                "id": " • ".join(meta_parts) if meta_parts else "+18",
            }
        )
    return entries


def _xvideos_text_cached(url: str, cache_key: str, ttl: int = 900, refresh: bool = False) -> str:
    CACHE_DIR.mkdir(parents=True, exist_ok=True)
    safe_key = re.sub(r"[^a-zA-Z0-9._-]", "_", cache_key)
    cache_path = CACHE_DIR / safe_key if cache_key else None
    if cache_path and not refresh and cache_path.is_file():
        try:
            if time.time() - cache_path.stat().st_mtime < ttl and cache_path.stat().st_size > 20:
                return cache_path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            pass
    try:
        raw = _adult_http_get(
            url,
            timeout=16,
            max_bytes=2 * 1024 * 1024,
            extra_headers={"Accept-Language": "pt-BR,pt;q=0.9,en;q=0.8"},
        )
        if cache_path and raw:
            tmp = cache_path.with_suffix(".tmp")
            tmp.write_text(raw, encoding="utf-8")
            os.replace(tmp, cache_path)
        return raw
    except Exception:
        if cache_path and cache_path.is_file():
            return cache_path.read_text(encoding="utf-8", errors="replace")
        raise


def load_xvideos_categories(refresh: bool = False) -> list[tuple[str, str, int]]:
    rows: list[tuple[str, str, int]] = [
        ("xv:home", "Destaques (Início)", 30),
        ("xv:best", "Melhores do Mês", 30),
        ("xv:new", "Mais Recentes", 30),
        ("xv:tag:brazilian", "Brasil", 30),
        ("xv:tag:amateur", "Amador", 30),
        ("xv:tag:latina", "Latina", 30),
        ("xv:tag:milf", "MILF", 30),
    ]
    seen = {"brazilian", "amateur", "latina", "milf"}
    try:
        page = _xvideos_text_cached(
            f"{XVIDEOS_BASE}/tags",
            cache_key="xvideos_tags.html",
            ttl=3600,
            refresh=refresh,
        )
        tag_matches = re.findall(
            r'<a\s+href="/tags/([a-z0-9_-]+)"[^>]*>\s*<b>([^<]+)</b>\s*<span[^>]*>([^<]*)</span>',
            page,
            re.I,
        )
        parsed: list[tuple[int, str, str]] = []
        for raw_slug, raw_name, raw_cnt in tag_matches:
            slug = raw_slug.strip().lower()
            if not slug or slug in seen or not ADULT_CAT_SLUG_RE.fullmatch(slug):
                continue
            seen.add(slug)
            digits = re.sub(r"[^0-9]", "", raw_cnt or "")
            cnt = int(digits) if digits.isdigit() else 0
            label = sanitize_title(html_lib.unescape(raw_name).replace("-", " ").strip().title())
            if label:
                parsed.append((cnt, slug, label))
        # Keep top 160 tags by volume, sorted alphabetically for fast navigation
        parsed.sort(key=lambda item: -item[0])
        top_tags = sorted(parsed[:160], key=lambda item: item[2].lower())
        for _, slug, label in top_tags:
            rows.append((f"xv:tag:{slug}", label, 30))
    except Exception:
        pass
    return rows


def _parse_xvideos_cards(page_html: str, group_label: str) -> list[dict[str, str]]:
    entries: list[dict[str, str]] = []
    seen: set[str] = set()
    blocks = re.split(r'<div\s+id="video-thumb-', page_html)
    for blk in blocks[1:]:
        id_m = re.match(r'([a-zA-Z0-9_-]{4,40})"', blk)
        if not id_m:
            continue
        vid = id_m.group(1).strip()
        if not is_valid_adult_video_id(vid) or vid in seen:
            continue
        seen.add(vid)
        snippet = blk[:3200]
        title = ""
        tm = re.search(r'<div\s+class="title"\s+title="([^"]+)"', snippet, re.I)
        if not tm:
            tm = re.search(r'<img[^>]+alt="([^"]+)"', snippet, re.I)
        if tm:
            title = sanitize_title(html_lib.unescape(tm.group(1)))
        if not title:
            title = f"Vídeo {vid}"

        thumb = ""
        im = re.search(r'data-src="(https://[^"]+\.(?:jpg|jpeg|png|webp)[^"]*)"', snippet, re.I)
        if not im:
            im = re.search(r'"sfwThumbUrl"\s*:\s*"(https:\\/\\/[^"]+)"', snippet)
        if im:
            cand_thumb = im.group(1).replace("\\/", "/").strip()
            if is_allowed_adult_url(cand_thumb):
                thumb = cand_thumb

        meta_parts: list[str] = []
        dm = re.search(r'<span\s+class="duration">([^<]+)</span>', snippet, re.I)
        if dm:
            meta_parts.append(sanitize_title(html_lib.unescape(dm.group(1))))
        vm = re.search(r'<span\s+class="views-count">([^<]+)</span>', snippet, re.I)
        if vm:
            meta_parts.append(f"{sanitize_title(html_lib.unescape(vm.group(1)))} views")
        hm = re.search(r'<span\s+class="video-hd-mark">([^<]+)</span>', snippet, re.I)
        if hm:
            meta_parts.append(sanitize_title(html_lib.unescape(hm.group(1))))

        entries.append(
            {
                "name": title,
                "url": f"kplayer-adult://xvideos/{vid}",
                "logo": thumb,
                "group": group_label,
                "id": " • ".join(meta_parts) if meta_parts else "XVideos (+18)",
            }
        )
    return entries


def load_xvideos_items(cat_id: str, refresh: bool = False) -> list[dict[str, str]]:
    group_label = "XVideos"
    if cat_id == "xv:best":
        url = f"{XVIDEOS_BASE}/best/"
        group_label = "XVideos • Melhores"
    elif cat_id == "xv:new":
        url = f"{XVIDEOS_BASE}/new/1"
        group_label = "XVideos • Recentes"
    elif cat_id.startswith("xv:tag:"):
        slug = re.sub(r"[^a-zA-Z0-9_-]", "", cat_id[7:].lower())[:60]
        if slug:
            url = f"{XVIDEOS_BASE}/tags/{urllib.parse.quote(slug)}"
            group_label = f"XVideos • {slug.replace('-', ' ').title()}"
        else:
            url = f"{XVIDEOS_BASE}/"
    elif cat_id.startswith("search:"):
        query = sanitize_title(cat_id[7:])[:80]
        if query:
            url = f"{XVIDEOS_BASE}/?k={urllib.parse.quote_plus(query)}"
            group_label = f"XVideos • {query}"
        else:
            url = f"{XVIDEOS_BASE}/"
    else:
        url = f"{XVIDEOS_BASE}/"
        group_label = "XVideos • Destaques"

    ckey = "xvideos_list_" + hashlib.sha1(cat_id.encode("utf-8", errors="ignore")).hexdigest()[:12] + ".html"
    page_html = _xvideos_text_cached(url, cache_key=ckey, ttl=600, refresh=refresh)
    return _parse_xvideos_cards(page_html, group_label)


def resolve_xvideos_stream_url(video_id: str) -> str:
    vid = (video_id or "").strip()
    if not is_valid_adult_video_id(vid):
        raise ValueError("video_id xvideos inválido")
    page_url = f"{XVIDEOS_BASE}/video.{urllib.parse.quote(vid)}/v"
    page_html = _adult_http_get(
        page_url,
        timeout=16,
        max_bytes=2 * 1024 * 1024,
        extra_headers={"Accept-Language": "pt-BR,pt;q=0.9,en;q=0.8"},
    )
    for pat in (
        r"html5player\.setVideoHLS\(\s*'([^']+)'\s*\)",
        r"html5player\.setVideoUrlHigh\(\s*'([^']+)'\s*\)",
        r"html5player\.setVideoUrlLow\(\s*'([^']+)'\s*\)",
    ):
        m = re.search(pat, page_html)
        if m:
            cand = m.group(1).strip()
            if cand and is_allowed_adult_url(cand):
                return cand
    return ""


def _extract_json_array_after(text: str, marker: str) -> str:
    idx = text.find(marker)
    if idx < 0:
        return ""
    start = text.find("[", idx + len(marker))
    if start < 0:
        return ""
    depth = 0
    in_str = False
    esc = False
    for i in range(start, len(text)):
        ch = text[i]
        if in_str:
            if esc:
                esc = False
            elif ch == "\\":
                esc = True
            elif ch == '"':
                in_str = False
        else:
            if ch == '"':
                in_str = True
            elif ch == "[":
                depth += 1
            elif ch == "]":
                depth -= 1
                if depth == 0:
                    return text[start : i + 1]
    return ""


def _pick_best_adult_stream(media_defs: list[dict]) -> str:
    candidates: list[tuple[int, str]] = []
    seen: set[str] = set()
    for item in media_defs:
        if not isinstance(item, dict):
            continue
        u = str(item.get("videoUrl") or "").strip()
        if not u or u in seen or not is_allowed_adult_url(u):
            continue
        low = u.lower()
        if "/video/get_media" in low:
            continue
        seen.add(u)
        fmt = str(item.get("format") or "").lower()
        q_raw = item.get("quality")
        q_num = 0
        if isinstance(q_raw, (int, float)):
            q_num = int(q_raw)
        elif isinstance(q_raw, str) and q_raw.isdigit():
            q_num = int(q_raw)
        elif isinstance(q_raw, list) and q_raw:
            try:
                q_num = int(str(q_raw[0]))
            except ValueError:
                q_num = 480
        host = (urllib.parse.urlparse(u).hostname or "").lower()
        # Prefer working ee-h.phncdn.com HLS or ev.phncdn.com MP4 (480p/720p) for smooth RK3326 playback
        score = 0
        if host.startswith("hv-h."):
            score -= 220
        elif host.startswith("ee-h."):
            score += 60
        elif host.startswith("ev."):
            score += 50
        if fmt == "mp4" or ".mp4?" in low or low.endswith(".mp4"):
            score += 200
        elif fmt == "hls" or ".m3u8" in low:
            score += 195
        if 360 <= q_num <= 720:
            score += q_num // 10
        elif q_num > 720:
            score += 40
        candidates.append((score, u))
    if not candidates:
        return ""
    candidates.sort(key=lambda pair: -pair[0])
    return candidates[0][1]


def _extract_adult_defs_from_page(
    page_url: str,
    opener: urllib.request.OpenerDirector,
) -> list[dict]:
    html = _adult_http_get(
        page_url,
        timeout=16,
        max_bytes=3 * 1024 * 1024,
        opener=opener,
        extra_headers={"Cookie": "age_verified=1; accessAgeDisclaimerPH=1; platform=pc"},
    )
    arr_text = _extract_json_array_after(html, '"mediaDefinitions"')
    if not arr_text:
        return []
    raw_defs = json.loads(arr_text)
    if not isinstance(raw_defs, list):
        return []
    expanded: list[dict] = []
    for entry in raw_defs:
        if not isinstance(entry, dict):
            continue
        vurl = str(entry.get("videoUrl") or "").strip()
        if not vurl:
            continue
        if "/video/get_media" in vurl.lower() and is_allowed_adult_url(vurl):
            try:
                sub_raw = _adult_http_get(
                    vurl,
                    timeout=12,
                    max_bytes=512 * 1024,
                    opener=opener,
                    extra_headers={
                        "Referer": page_url,
                        "X-Requested-With": "XMLHttpRequest",
                    },
                )
                sub = json.loads(sub_raw)
                if isinstance(sub, list):
                    expanded.extend([x for x in sub if isinstance(x, dict)])
            except Exception:
                pass
            continue
        expanded.append(entry)
    return expanded


def resolve_adult_stream_url(video_id: str) -> str:
    vid = (video_id or "").strip()
    if not is_valid_adult_video_id(vid):
        raise ValueError("video_id inválido")

    cj = http.cookiejar.CookieJar()
    opener = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(cj))
    collected: list[dict] = []

    # 1. Embed page first (lightweight, provides working ee-h.phncdn.com HLS 480p + get_media)
    embed_url = f"https://www.pornhub.com/embed/{urllib.parse.quote(vid)}"
    try:
        collected.extend(_extract_adult_defs_from_page(embed_url, opener))
    except Exception:
        pass

    # 2. Also query view_video.php with session cookies to collect ev.phncdn.com MP4 variants
    has_ev_mp4 = any(
        isinstance(x, dict)
        and "ev.phncdn.com" in str(x.get("videoUrl") or "").lower()
        for x in collected
    )
    if not collected or not has_ev_mp4:
        page_url = f"https://www.pornhub.com/view_video.php?viewkey={urllib.parse.quote(vid)}"
        try:
            collected.extend(_extract_adult_defs_from_page(page_url, opener))
        except Exception:
            pass

    return _pick_best_adult_stream(collected)


def cmd_resolve_adult(video_spec: str, out_path: Path) -> bool:
    raw = (video_spec or "").strip()
    provider = "pornhub"
    vid = raw
    if "/" in raw:
        p, v = raw.split("/", 1)
        provider = p.strip().lower()
        vid = v.strip()
    elif ":" in raw:
        p, v = raw.split(":", 1)
        provider = p.strip().lower()
        vid = v.strip()

    if provider == "xvideos":
        url = resolve_xvideos_stream_url(vid)
    else:
        url = resolve_adult_stream_url(vid)
    if not url or not is_allowed_adult_url(url):
        write_atomic(out_path, "")
        return False
    write_atomic(out_path, url + "\n")
    return True


def fetch_text_cached(
    url: str,
    cache_key: str,
    ttl_seconds: int = 3600,
    refresh: bool = False,
    timeout: int = 18,
    max_bytes: int = 48 * 1024 * 1024,
) -> str:
    CACHE_DIR.mkdir(parents=True, exist_ok=True)
    safe_key = re.sub(r"[^a-zA-Z0-9._-]", "_", cache_key)
    cache_path = CACHE_DIR / safe_key
    if not refresh and cache_path.is_file():
        try:
            age = time.time() - cache_path.stat().st_mtime
            if age < ttl_seconds and cache_path.stat().st_size > 0:
                return cache_path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            pass
    try:
        req = urllib.request.Request(url, headers={"User-Agent": UA})
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            data = resp.read(max_bytes)
        text = data.decode("utf-8", errors="replace")
        tmp = cache_path.with_suffix(".tmp")
        tmp.write_text(text, encoding="utf-8")
        os.replace(tmp, cache_path)
        return text
    except Exception:
        if cache_path.is_file():
            return cache_path.read_text(encoding="utf-8", errors="replace")
        raise


def write_atomic(out_path: Path, text: str) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    tmp = out_path.with_name(out_path.name + ".tmp")
    tmp.write_text(text, encoding="utf-8")
    os.replace(tmp, out_path)


def letter_for_title(title: str) -> str:
    s = title.strip()
    if not s:
        return "#"
    ch = unicodedata.normalize("NFD", s[0])[0].upper()
    if "A" <= ch <= "Z":
        return ch
    return "#"


def letter_slug(letter: str) -> str:
    ch = letter.strip().upper()
    if len(ch) == 1 and "A" <= ch <= "Z":
        return ch
    return "%23"


def sanitize_attr(val: str) -> str:
    return val.replace('"', "'").replace("\r", " ").replace("\n", " ").replace("\t", " ").strip()


def sanitize_title(val: str) -> str:
    return val.replace("\r", " ").replace("\n", " ").replace("\t", " ").strip()


def norm_title(val: str) -> str:
    return re.sub(r"\s*\(\d{4}\)\s*$", "", val.strip().lower())


def resolve_token(token: str, bases: dict[str, str]) -> str:
    t = token.strip()
    if not t:
        return ""
    if t.startswith("http://") or t.startswith("https://"):
        if "desativado.invalid" in t:
            return ""
        return t
    if ":" in t:
        bid, rest = t.split(":", 1)
        base = bases.get(bid.strip(), "")
        if not base or "desativado.invalid" in base:
            return ""
        rest = rest.strip()
        if not rest:
            return ""
        low = rest.lower()
        if not any(ext in low for ext in (".mp4", ".m3u8", ".mkv", ".ts", "?")):
            rest = rest + ".mp4"
        return base + rest
    return ""


def pick_best_url(tokens: list[str], bases: dict[str, str]) -> str:
    resolved: list[str] = []
    for tok in tokens:
        u = resolve_token(tok, bases)
        if u and u not in resolved:
            resolved.append(u)
    if not resolved:
        return ""
    for u in resolved:
        if u.startswith("https://") and ("nixplay" in u or u.lower().endswith(".mp4") or ".m3u8" in u.lower()):
            return u
    for u in resolved:
        if u.startswith("https://"):
            return u
    return resolved[0]


def parse_movie_line_urls(rest_cols: list[str], bases: dict[str, str]) -> tuple[str, str]:
    dub_tokens: list[str] = []
    leg_tokens: list[str] = []
    for col in rest_cols:
        col = col.strip()
        if col.startswith("dub="):
            dub_tokens.extend(col[4:].split(","))
        elif col.startswith("leg="):
            leg_tokens.extend(col[4:].split(","))
    u = pick_best_url(dub_tokens, bases)
    if u:
        return u, "DUB"
    u = pick_best_url(leg_tokens, bases)
    if u:
        return u, "LEG"
    return "", ""


def parse_m3u_entries(text: str, default_group: str = "Geral") -> list[dict[str, str]]:
    entries: list[dict[str, str]] = []
    name = ""
    logo = ""
    group = ""
    tvg_id = ""
    for raw in text.splitlines():
        line = raw.lstrip("\ufeff").strip()
        if not line:
            continue
        if line.upper().startswith("#EXTINF:"):
            header = re.match(r'^(?:[^",]|"[^"]*")*,', line)
            name = line[header.end():].strip() if header else ""
            attrs = {k.lower(): v for k, v in ATTR_RE.findall(header.group() if header else line)}
            logo = attrs.get("tvg-logo", "")
            group = attrs.get("group-title", "")
            tvg_id = attrs.get("tvg-id", "")
        elif not line.startswith("#"):
            if (line.startswith("http://") or line.startswith("https://")) and " " not in line and "\t" not in line:
                entries.append(
                    {
                        "name": name or f"Canal {len(entries) + 1}",
                        "url": line,
                        "logo": logo,
                        "group": group or default_group,
                        "id": tvg_id,
                    }
                )
            name = logo = group = tvg_id = ""
    return entries


def format_m3u_entries(entries: list[dict[str, str]]) -> str:
    lines = ["#EXTM3U"]
    for item in entries:
        lines.append(
            f'#EXTINF:-1 tvg-id="{sanitize_attr(item.get("id", ""))}" '
            f'tvg-logo="{sanitize_attr(item.get("logo", ""))}" '
            f'group-title="{sanitize_attr(item.get("group", ""))}",'
            f'{sanitize_title(item.get("name", "Item"))}'
        )
        lines.append(item["url"])
    return "\n".join(lines) + "\n"


def _norm_canais_key(raw: str) -> str:
    s = unicodedata.normalize("NFD", raw)
    s = "".join(ch for ch in s if unicodedata.category(ch) != "Mn").lower()
    s = re.sub(r"\s*\([^)]*\)\s*", " ", s)
    s = re.sub(r"\bchannel\b", " ", s)
    s = re.sub(r"[^a-z0-9]+", " ", s).strip()
    return s


def _norm_reserve_group(raw: str) -> str:
    low = raw.strip().lower()
    if not low:
        return "Canais"
    if low in ("esportes", "espn"):
        return "Esportes"
    if low in ("filmes e séries", "filmes e series"):
        return "Filmes e Séries"
    return raw.strip()


def parse_saimo_catalogo(text: str) -> list[dict[str, str]]:
    channels: list[dict[str, object]] = []
    cur: dict[str, object] | None = None
    cur_src: dict[str, str] | None = None

    for raw in text.splitlines():
        line = raw.lstrip("\ufeff").strip()
        if not line or line.startswith("#") or ":" not in line:
            continue
        key, val = line.split(":", 1)
        key = key.strip().lower()
        val = val.strip()

        if key == "canal":
            if cur is not None and cur["sources"]:
                channels.append(cur)
            cur = {"name": val or "Canal", "group": "Canais", "logo": "", "sources": []}
            cur_src = None
        elif cur is not None:
            if key == "categoria" and val:
                cur["group"] = val
            elif key == "logo" and val:
                cur["logo"] = val
            elif key == "fonte" and (val.startswith("http://") or val.startswith("https://")):
                cur_src = {"url": val, "referer": "", "agent": "", "key": "", "quality": ""}
                cur["sources"].append(cur_src)  # type: ignore[union-attr]
            elif cur_src is not None:
                if key == "referer" and val:
                    cur_src["referer"] = val
                elif key == "agente" and val:
                    cur_src["agent"] = val
                elif key == "chave" and val:
                    cur_src["key"] = val
                elif key == "qualidade" and val:
                    cur_src["quality"] = val

    if cur is not None and cur["sources"]:
        channels.append(cur)

    def _score_src(s: dict[str, str]) -> int:
        u = s["url"].lower()
        has_key = bool(s["key"])
        is_mpd = ".mpd" in u
        is_m3u8 = ".m3u8" in u
        is_err = u.endswith("/error.txt")
        score = 0
        if has_key or is_mpd:
            score -= 50
        elif is_m3u8 and not s["referer"]:
            score += 30
        elif is_m3u8 and s["referer"]:
            score += 24
        elif is_err:
            score += 12
        else:
            score += 16
        if s["url"].startswith("https://"):
            score += 2
        return score

    entries: list[dict[str, str]] = []
    for ch in channels:
        srcs: list[dict[str, str]] = ch["sources"]  # type: ignore[assignment]
        ranked = sorted(srcs, key=_score_src, reverse=True)
        best = ranked[0]
        quality = best.get("quality", "")
        if not quality:
            for s in ranked:
                if s.get("quality"):
                    quality = s["quality"]
                    break
        entries.append(
            {
                "name": str(ch["name"]),
                "url": best["url"],
                "logo": str(ch["logo"]),
                "group": str(ch["group"] or "Canais"),
                "id": quality or f"{len(ranked)} fontes",
            }
        )
    return entries


def _clean_ramys_group(raw: str) -> str:
    s = re.sub(r"^CANAIS\s*:\s*", "", raw.strip(), flags=re.I)
    s = re.sub(r"[^\w\sÀ-ÿ+&-]", "", s).strip()
    if not s:
        return "IPTV Brasil 2026"
    low = s.lower()
    mapping = {
        "filmes e series": "Filmes e Séries",
        "filmes e séries": "Filmes e Séries",
        "documentarios": "Documentários",
        "documentários": "Documentários",
        "esportes": "Esportes",
        "noticias": "Notícias",
        "notícias": "Notícias",
        "infantis": "Infantil",
        "variedades": "Variedades",
        "abertos": "TV Aberta",
        "musica": "Música",
        "música": "Música",
        "religiosos": "Religiosos",
    }
    return mapping.get(low, s.title())


def _clean_ramys_name(raw: str) -> str:
    s = re.sub(r"[¹²³⁴⁵⁶⁷⁸⁹⁰]+", "", raw)
    s = re.sub(r"\b(FHD|UHD|4K|HD|SD|H\.?265|HEVC)\b", "", s, flags=re.I)
    return re.sub(r"\s+", " ", s).strip() or raw.strip()


SAIMO_BR = Path(__file__).with_name("saimo-br.m3u")
SAIMO_PRIVATE = Path("iptv/.saimo-private.m3u")


def saimo_brasil(group: str = "") -> list[dict[str, str]]:
    """Read the bundled guide before making any network request."""
    seen = set()
    channels = []
    for path in (SAIMO_BR, SAIMO_PRIVATE):
        try:
            text = path.read_text(encoding="utf-8-sig")
        except (OSError, UnicodeError):
            continue
        for item in parse_m3u_entries(text):
            url = item["url"]
            groups = [g.strip() for g in item["group"].split(";") if g.strip()]
            if url in seen or not is_safe_url(url) or (group and group not in groups):
                continue
            seen.add(url)
            item["group"] = group or ";".join(groups)
            channels.append(item)
    return sorted(channels, key=lambda item: item["name"].casefold())


def saimo_vod() -> dict[str, list[dict[str, str]]]:
    library = {"filmes": [], "series": []}
    seen = set()
    for ext in ("m3u", "m3u8", "txt"):
        try:
            content = (USER_DIR / f"Filmes e Series.{ext}").read_text(encoding="utf-8-sig")
        except (OSError, UnicodeError):
            continue
        if "#EXTINF" not in content:
            continue
        for item in parse_m3u_entries(content):
            url = item["url"]
            if url in seen or not is_safe_url(url) or re.search(r"/manifest\.json(?:[?#]|$)", url, re.I):
                continue
            seen.add(url)
            group = item["group"].casefold()
            episode = re.search(r"\b(?:[st]\d{1,3}[ ._-]*e\d{1,4}|\d{1,2}x\d{1,3}|temporada|epis[oó]dio)\b", item["name"], re.I)
            series = episode or ("filme" not in group and re.search(r"\bs[eé]ries?\b", group))
            library["series" if series else "filmes"].append(item)
    return library


def load_canais_entries(refresh: bool = False) -> list[dict[str, str]]:
    def fetch(pair):
        url, key = pair
        try:
            return fetch_text_cached(url, key, ttl_seconds=900, refresh=refresh, timeout=6)
        except Exception:
            return ""

    with ThreadPoolExecutor(max_workers=3) as pool:
        catalogo_txt, reserve_txt, ramys_txt = pool.map(fetch, [
            (CANAIS_BASE + "catalogo.txt", "saimo_catalogo.txt"),
            (CANAIS_BASE + "canais.txt", "saimo_canais.txt"),
            (RAMYS_CANAIS_URL, "ramys_iptv_br_2026.m3u8"),
        ])

    entries = parse_saimo_catalogo(catalogo_txt) if catalogo_txt else []
    seen_norm = {_norm_canais_key(e["name"]): e for e in entries}

    if reserve_txt:
        for r in parse_m3u_entries(reserve_txt, default_group="Canais"):
            nk = _norm_canais_key(r["name"])
            if nk in seen_norm:
                if not seen_norm[nk].get("logo") and r.get("logo"):
                    seen_norm[nk]["logo"] = r["logo"]
            else:
                r["group"] = _norm_reserve_group(r.get("group", ""))
                entries.append(r)
                seen_norm[nk] = r

    if ramys_txt:
        ramys_entries = parse_m3u_entries(ramys_txt, default_group="IPTV Brasil 2026")
        # Prefer standard H.264 streams over H.265 for widest device compatibility
        ramys_entries.sort(key=lambda x: (1 if "265" in x["name"].lower() else 0))
        for r in ramys_entries:
            clean_name = _clean_ramys_name(r["name"])
            nk = _norm_canais_key(clean_name)
            if not nk:
                continue
            if nk in seen_norm:
                if not seen_norm[nk].get("logo") and r.get("logo"):
                    seen_norm[nk]["logo"] = r["logo"]
            else:
                r["name"] = clean_name
                r["group"] = _clean_ramys_group(r.get("group", ""))
                r["id"] = r.get("id") or "IPTV Brasil 2026"
                entries.append(r)
                seen_norm[nk] = r

    local = saimo_brasil()
    urls = {item["url"] for item in local}
    return local + [item for item in entries if item["url"] not in urls]


IPTV_LANG_PT_NAMES: dict[str, str] = {
    "Portuguese": "Português • Brasil",
    "English": "Inglês (English)",
    "Spanish": "Espanhol (Español)",
    "French": "Francês (Français)",
    "Italian": "Italiano",
    "German": "Alemão (Deutsch)",
    "Russian": "Russo (Русский)",
    "Arabic": "Árabe (العربية)",
    "Chinese": "Chinês (中文)",
    "Mandarin": "Mandarim",
    "Japanese": "Japonês (日本語)",
    "Korean": "Coreano (한국어)",
    "Hindi": "Hindi (हिन्दी)",
    "Turkish": "Turco (Türkçe)",
    "Dutch": "Holandês (Nederlands)",
    "Polish": "Polonês (Polski)",
    "Ukrainian": "Ucraniano (Українська)",
    "Romanian": "Romeno (Română)",
    "Persian": "Persa (فارسی)",
    "Indonesian": "Indonésio",
    "Vietnamese": "Vietnamita",
    "Thai": "Tailandês",
    "Greek": "Grego (Ελληνικά)",
    "Swedish": "Sueco (Svenska)",
    "Norwegian": "Norueguês",
    "Danish": "Dinamarquês",
    "Finnish": "Finlandês",
    "Czech": "Tcheco",
    "Hungarian": "Húngaro",
    "Bulgarian": "Búlgaro",
    "Hebrew": "Hebraico",
    "Catalan": "Catalão",
    "Serbian": "Sérvio",
    "Croatian": "Croata",
    "Albanian": "Albanês",
    "Slovak": "Eslovaco",
    "Slovenian": "Esloveno",
    "Bengali": "Bengali",
    "Tamil": "Tâmil",
    "Telugu": "Telugu",
    "Malayalam": "Malaiala",
    "Kannada": "Canarês",
    "Panjabi": "Punjabi",
    "Urdu": "Urdu",
    "Kazakh": "Cazaque",
    "Kurdish": "Curdo",
    "Uzbek": "Uzbeque",
    "Mongolian": "Mongol",
    "Macedonian": "Macedônio",
    "Bosnian": "Bósnio",
    "Georgian": "Georgiano",
    "Armenian": "Armênio",
    "Azerbaijani": "Azerbaijano",
    "Lithuanian": "Lituano",
    "Latvian": "Letão",
    "Estonian": "Estoniano",
    "Icelandic": "Islandês",
    "Malay": "Malaio",
    "Tagalog": "Tagalo",
    "Swahili": "Suaíli",
    "Afrikaans": "Africâner",
    "Undefined": "Outros idiomas",
}


def format_iptv_lang_label(raw_lang: str) -> str:
    return IPTV_LANG_PT_NAMES.get(raw_lang, raw_lang)


def load_iptv_org_by_language(refresh: bool = False) -> tuple[dict[str, list[dict[str, str]]], list[dict[str, str]]]:
    txt = ""
    try:
        txt = fetch_text_cached(
            IPTV_ORG_LANG_URL,
            "iptv_org_index_language.m3u",
            ttl_seconds=1800,
            refresh=refresh,
            timeout=24,
        )
    except Exception:
        txt = ""

    by_lang: dict[str, list[dict[str, str]]] = {}
    all_entries: list[dict[str, str]] = []
    seen_urls: set[str] = set()
    if not txt:
        return by_lang, all_entries

    for item in parse_m3u_entries(txt, default_group="Undefined"):
        raw_grp = (item.get("group") or "Undefined").strip()
        langs = [s.strip() for s in raw_grp.split(";") if s.strip()] or ["Undefined"]
        base_item = {
            "name": item["name"],
            "url": item["url"],
            "logo": item.get("logo", ""),
            "group": raw_grp,
            "id": item.get("id") or "IPTV-Org",
        }
        if base_item["url"] not in seen_urls:
            seen_urls.add(base_item["url"])
            all_entries.append(base_item)
        for lang in langs:
            copy_item = dict(base_item)
            copy_item["group"] = format_iptv_lang_label(lang)
            by_lang.setdefault(lang, []).append(copy_item)
    return by_lang, all_entries


def load_iptv_org_index(refresh: bool = False) -> list[dict[str, str]]:
    try:
        txt = fetch_text_cached(
            IPTV_ORG_INDEX_URL,
            "iptv_org_index.m3u",
            ttl_seconds=1800,
            refresh=refresh,
            timeout=24,
        )
        entries = parse_m3u_entries(txt, default_group="IPTV-Org")
        if entries:
            return entries
    except Exception:
        pass
    _, all_lang = load_iptv_org_by_language(refresh)
    return all_lang


def load_iptv_org_br(refresh: bool = False) -> list[dict[str, str]]:
    try:
        txt = fetch_text_cached(
            IPTV_ORG_BR_URL,
            "iptv_org_br.m3u",
            ttl_seconds=1800,
            refresh=refresh,
            timeout=16,
        )
        return parse_m3u_entries(txt, default_group="Brasil • IPTV-Org")
    except Exception:
        return []


def build_iptv_org_portuguese_entries(
    by_lang: dict[str, list[dict[str, str]]],
    br_org: list[dict[str, str]],
) -> list[dict[str, str]]:
    merged: list[dict[str, str]] = []
    seen_url: set[str] = set()
    seen_norm: dict[str, dict[str, str]] = {}

    pt_org = by_lang.get("Portuguese", [])
    for e in br_org + pt_org:
        if e["url"] in seen_url:
            continue
        seen_url.add(e["url"])
        nk = _norm_canais_key(e["name"])
        if nk and nk in seen_norm:
            if not seen_norm[nk].get("logo") and e.get("logo"):
                seen_norm[nk]["logo"] = e["logo"]
            continue
        copy = dict(e)
        if not copy.get("group"):
            copy["group"] = "Brasil • IPTV-Org"
        merged.append(copy)
        if nk:
            seen_norm[nk] = copy
    return merged


def load_user_playlists_meta() -> list[tuple[str, str]]:
    """Return list of (label, url) from iptv_usuario/playlists.txt."""
    USER_DIR.mkdir(parents=True, exist_ok=True)
    if not USER_PLAYLISTS_FILE.is_file():
        return []
    out: list[tuple[str, str]] = []
    seen: set[str] = set()
    for raw in USER_PLAYLISTS_FILE.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if "\t" in line:
            label, url = line.split("\t", 1)
            label, url = label.strip(), url.strip()
        else:
            url = line
            parsed = urllib.parse.urlparse(url)
            label = parsed.hostname or "Lista URL"
        if is_safe_url(url) and url not in seen:
            seen.add(url)
            out.append((label or "Lista URL", url))
    return out


def load_user_entries(refresh: bool = False) -> list[dict[str, str]]:
    USER_DIR.mkdir(parents=True, exist_ok=True)
    entries: list[dict[str, str]] = []
    seen_urls: set[str] = set()

    # 1) Local playlist files in iptv_usuario/ (and non-hidden user playlists in iptv/)
    scan_dirs = [USER_DIR, Path("iptv")]
    for directory in scan_dirs:
        if not directory.is_dir():
            continue
        for path in sorted(directory.iterdir()):
            if not path.is_file():
                continue
            if path.name.startswith("."):
                continue
            low = path.name.lower()
            if low in ("readme.txt", "playlists.txt"):
                continue
            if not low.endswith((".m3u", ".m3u8", ".txt")):
                continue
            try:
                content = path.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            default_grp = path.stem.replace("_", " ").strip() or "Minha Lista"
            for item in parse_m3u_entries(content, default_group=default_grp):
                if re.search(r"/manifest\.json(?:[?#]|$)", item["url"], re.I):
                    continue
                if item["url"] not in seen_urls:
                    seen_urls.add(item["url"])
                    entries.append(item)

    # 2) Remote playlist URLs saved via keyboard in iptv_usuario/playlists.txt
    urls = load_user_playlists_meta()
    if urls:
        def _load_one(label: str, url: str) -> list[dict[str, str]]:
            key = "user_" + hashlib.sha1(url.encode("utf-8")).hexdigest()[:16] + ".m3u"
            try:
                content = fetch_text_cached(url, key, ttl_seconds=900, refresh=refresh, timeout=18)
                return parse_m3u_entries(content, default_group=label)
            except Exception:
                return []

        with ThreadPoolExecutor(max_workers=4) as ex:
            futs = [ex.submit(_load_one, label, url) for label, url in urls]
            for fut in as_completed(futs):
                for item in fut.result():
                    if item["url"] not in seen_urls:
                        seen_urls.add(item["url"])
                        entries.append(item)

    return entries


def load_saimo_indice(refresh: bool = False) -> tuple[dict[str, str], list[tuple[str, int, int]]]:
    txt = fetch_text_cached(FILMES_BASE + "indice.txt", "saimo_indice.txt", ttl_seconds=3600, refresh=refresh)
    bases: dict[str, str] = {}
    letters: list[tuple[str, int, int]] = []
    for raw in txt.splitlines():
        line = raw.strip()
        if line.startswith("base:"):
            parts = line[5:].strip().split(None, 1)
            if len(parts) == 2:
                bases[parts[0].strip()] = parts[1].strip()
            continue
        cols = line.split("\t")
        if len(cols) >= 3 and len(cols[0].strip()) == 1 and cols[1].strip().isdigit() and cols[2].strip().isdigit():
            letters.append((cols[0].strip().upper(), int(cols[1].strip()), int(cols[2].strip())))
    return bases, letters


def load_saimo_destaques(refresh: bool = False) -> list[dict[str, str]]:
    txt = fetch_text_cached(FILMES_BASE + "destaques.txt", "saimo_destaques.txt", ttl_seconds=3600, refresh=refresh)
    capa_base = "https://image.tmdb.org/t/p/w342"
    shelf = "Em alta"
    items: list[dict[str, str]] = []
    for raw in txt.splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("capa:"):
            capa_base = line[5:].strip()
            continue
        cols = raw.rstrip("\r\n").split("\t")
        if cols[0] == "fila" and len(cols) >= 2:
            shelf = cols[1].strip() or "Destaques"
            continue
        if cols[0] in ("f", "s") and len(cols) >= 3:
            poster = cols[4].strip() if len(cols) >= 5 else ""
            logo = (capa_base + poster) if poster.startswith("/") else poster
            items.append(
                {
                    "kind": cols[0],
                    "title": cols[1].strip(),
                    "letter": cols[2].strip().upper() or "#",
                    "year": cols[3].strip() if len(cols) >= 4 else "",
                    "logo": logo,
                    "shelf": shelf,
                }
            )
    return items


def load_saimo_categorias(refresh: bool = False) -> list[tuple[str, str, list[str]]]:
    txt = fetch_text_cached(FILMES_BASE + "categorias.txt", "saimo_categorias.txt", ttl_seconds=3600, refresh=refresh)
    rows: list[tuple[str, str, list[str]]] = []
    for raw in txt.splitlines():
        if not raw or raw.startswith("#"):
            continue
        cols = raw.rstrip("\r\n").split("\t")
        if len(cols) >= 3 and cols[0] in ("f", "s"):
            cats = [c.strip().lower() for c in cols[2].split(",") if c.strip()]
            if cats:
                rows.append((cols[0], cols[1].strip(), cats))
    return rows


def load_saimo_generos(refresh: bool = False) -> list[tuple[str, str, list[str]]]:
    txt = fetch_text_cached(FILMES_BASE + "generos.txt", "saimo_generos.txt", ttl_seconds=3600, refresh=refresh)
    rows: list[tuple[str, str, list[str]]] = []
    for raw in txt.splitlines():
        if not raw or raw.startswith("#"):
            continue
        cols = raw.rstrip("\r\n").split("\t")
        if len(cols) >= 3 and cols[0] in ("f", "s"):
            gens = [g.strip() for g in cols[2].split(",") if g.strip()]
            if gens:
                rows.append((cols[0], cols[1].strip(), gens))
    return rows


def load_movie_letter_file(letter: str, bases: dict[str, str], refresh: bool = False) -> list[tuple[str, str, str]]:
    slug = letter_slug(letter)
    txt = fetch_text_cached(
        f"{FILMES_BASE}filmes-{slug}.txt",
        f"saimo_filmes_{slug}.txt",
        ttl_seconds=3600,
        refresh=refresh,
    )
    out: list[tuple[str, str, str]] = []
    for raw in txt.splitlines():
        cols = raw.rstrip("\r\n").split("\t")
        if len(cols) < 2:
            continue
        title = cols[0].strip()
        url, lang = parse_movie_line_urls(cols[1:], bases)
        if title and url:
            out.append((title, url, lang))
    return out


def load_series_letter_file(letter: str, refresh: bool = False) -> list[tuple[str, str, str, int]]:
    slug = letter_slug(letter)
    txt = fetch_text_cached(
        f"{FILMES_BASE}series-{slug}.txt",
        f"saimo_series_{slug}.txt",
        ttl_seconds=3600,
        refresh=refresh,
    )
    out: list[tuple[str, str, str, int]] = []
    for raw in txt.splitlines():
        cols = raw.rstrip("\r\n").split("\t")
        if len(cols) >= 3:
            title = cols[0].strip()
            year = cols[1].strip()
            shard = cols[2].strip()
            ep_count = int(cols[3].strip()) if len(cols) >= 4 and cols[3].strip().isdigit() else 0
            if title and shard:
                out.append((title, year, shard, ep_count))
    return out


def cmd_categories(source: str, out_path: Path, refresh: bool = False, preferred_lang: str = "pt") -> bool:
    rows: list[tuple[str, str, int]] = []
    if source in ("canais", "org"):
        with ThreadPoolExecutor(max_workers=2) as ex:
            f_lang = ex.submit(load_iptv_org_by_language, refresh)
            f_br = ex.submit(load_iptv_org_br, refresh)
            by_lang, all_org = f_lang.result()
            br_org = f_br.result()

        br_org = build_iptv_org_portuguese_entries(by_lang, br_org)

        pref_map = {
            "pt": "Portuguese",
            "en": "English",
            "es": "Spanish",
            "ru": "Russian",
            "fr": "French",
            "de": "German",
        }
        primary_lang = pref_map.get((preferred_lang or "pt").strip().lower(), "Portuguese")

        if primary_lang != "Portuguese" and by_lang.get(primary_lang):
            rows.append((f"lang:{primary_lang}", f"IPTV-Org • {format_iptv_lang_label(primary_lang)}", len(by_lang[primary_lang])))

        rows.append(("lang:Portuguese", "IPTV-Org • Português / Brasil", len(br_org)))
        other_langs = [
            (lang, lst)
            for lang, lst in by_lang.items()
            if lang not in ("Portuguese", primary_lang, "Undefined") and lst
        ]
        other_langs.sort(key=lambda kv: (-len(kv[1]), kv[0].lower()))
        for lang, lst in other_langs:
            rows.append((f"lang:{lang}", f"IPTV-Org • {format_iptv_lang_label(lang)}", len(lst)))
        if by_lang.get("Undefined"):
            rows.append(("lang:Undefined", f"IPTV-Org • {format_iptv_lang_label('Undefined')}", len(by_lang["Undefined"])))
        rows.append(("org:all", "IPTV-Org • Mundial (index.m3u)", len(all_org)))

    if source in ("canais", "saimo"):
        local = saimo_brasil()
        if local:
            rows.append(("br:local", "Brasil • Todos os canais", len(local)))
        vod = saimo_vod()
        for key, title in (("filmes", "Meus filmes"), ("series", "Meus episódios")):
            if vod[key]:
                rows.append((f"br:vod:{key}", title, len(vod[key])))
        saimo_entries = load_canais_entries(refresh) if refresh or not local or source == "canais" else []
        rows.append(("br:saimo", "Saimo TV • Brasil + listas online", len(saimo_entries)))
        br_counts: dict[str, int] = {}
        for item in local:
            for g in set(item["group"].split(";")):
                br_counts[g] = br_counts.get(g, 0) + 1
        for grp in sorted(br_counts, key=str.casefold):
            rows.append((f"br:local:{grp}", grp, br_counts[grp]))
        br_counts.clear()
        local_urls = {item["url"] for item in local}
        for item in saimo_entries:
            if item["url"] in local_urls:
                continue
            g = item["group"] or "Canais"
            br_counts[g] = br_counts.get(g, 0) + 1
        for grp in sorted(br_counts.keys(), key=lambda s: s.lower()):
            rows.append((f"grp:{grp}", f"Saimo TV • {grp}", br_counts[grp]))
    if source == "usuario":
        entries = load_user_entries(refresh)
        counts: dict[str, int] = {}
        for item in entries:
            g = item["group"] or "Minha Lista"
            counts[g] = counts.get(g, 0) + 1
        rows.append(("all", "Todos os canais", len(entries)))
        for grp in sorted(counts.keys(), key=lambda s: s.lower()):
            rows.append((f"grp:{grp}", grp, counts[grp]))
    elif source in ("filmes", "series"):
        kind = "f" if source == "filmes" else "s"
        _, letters = load_saimo_indice(refresh)
        destaques = load_saimo_destaques(refresh)
        cats = load_saimo_categorias(refresh)
        gens = load_saimo_generos(refresh)

        # 1) Destaques shelves
        shelf_counts: dict[str, int] = {}
        shelf_order: list[str] = []
        for d in destaques:
            if d["kind"] != kind:
                continue
            sh = d["shelf"]
            if sh not in shelf_counts:
                shelf_order.append(sh)
                shelf_counts[sh] = 0
            shelf_counts[sh] += 1
        for sh in shelf_order:
            rows.append((f"shelf:{sh}", f"Destaque • {sh}", shelf_counts[sh]))

        # 2) Special categories (Animes, Doramas, Kids, Novelas)
        cat_counts: dict[str, int] = {}
        for k, _, clist in cats:
            if k != kind:
                continue
            for c in clist:
                cat_counts[c] = cat_counts.get(c, 0) + 1
        for slug_c in ("anime", "dorama", "kids", "novela"):
            if cat_counts.get(slug_c, 0) > 0:
                rows.append((f"cat:{slug_c}", CAT_LABELS[slug_c], cat_counts[slug_c]))

        # 3) TMDB Genres (sorted by count desc)
        gen_counts: dict[str, int] = {}
        for k, _, glist in gens:
            if k != kind:
                continue
            for g in glist:
                gen_counts[g] = gen_counts.get(g, 0) + 1
        for gname, cnt in sorted(gen_counts.items(), key=lambda kv: (-kv[1], kv[0].lower())):
            rows.append((f"gen:{gname}", gname, cnt))

        # 4) Full A-Z catalog (exact full counts)
        prefix = "Filmes" if kind == "f" else "Séries"
        for ltr, m_cnt, s_cnt in letters:
            cnt = m_cnt if kind == "f" else s_cnt
            if cnt > 0:
                rows.append((f"az:{ltr}", f"{prefix} • {ltr}", cnt))
    elif source in ("adult18", "pornhub"):
        rows = load_adult_categories(refresh=refresh)
    elif source == "xvideos":
        rows = load_xvideos_categories(refresh=refresh)
    elif source not in ("canais", "org", "saimo"):
        return False

    lines = [f"{sanitize_title(cid)}\t{sanitize_title(cname)}\t{cnt}" for cid, cname, cnt in rows]
    write_atomic(out_path, "\n".join(lines) + ("\n" if lines else ""))
    return True


def catalog_key(title):
    folded = unicodedata.normalize("NFKD", norm_title(title).casefold())
    return " ".join(re.findall(r"[^\W_]+", "".join(c for c in folded if not unicodedata.combining(c))))


def search_catalog(query, refresh=False, *, exact_title=False, failures=None):
    """Search IPTV and VOD independently. Never include the locked providers."""
    needle = catalog_key(query)
    if not needle:
        return []
    matches = {}
    if failures is None:
        failures = set()

    def add(row, priority):
        name = catalog_key(row["name"])
        if needle not in name or not row.get("url"):
            return
        rank = (name != needle, not name.startswith(needle), priority, name)
        old = matches.get(row["url"])
        if not old or rank < old[0]:
            matches[row["url"]] = (rank, row)

    def channels(loader, label):
        return [dict(row, group=label + " • " + row.get("group", ""))
                for row in loader(refresh) if needle in catalog_key(row["name"])]

    with ThreadPoolExecutor(max_workers=3) as pool:
        tasks = [pool.submit(channels, loader, label) for loader, label in (
            (load_user_entries, "Usuário"), (load_canais_entries, "Saimo TV"),
            (load_iptv_org_index, "IPTV-Org"))]
        try:
            bases, letters = load_saimo_indice(refresh)
        except (OSError, ValueError):
            failures.add("VOD")
            bases, letters = {}, []
        first = letter_for_title(query)
        # For a known title, read its bucket and additional matches from highlights.
        wanted = {first}
        if letters:
            try:
                wanted.update(d["letter"] for d in load_saimo_destaques(refresh)
                              if needle in catalog_key(d["title"]))
            except (OSError, ValueError):
                pass
            if not exact_title:
                try:
                    index = load_saimo_categorias(refresh)
                    wanted.update(letter_for_title(title) for _, title, _ in index
                                  if needle in catalog_key(title))
                except (OSError, ValueError):
                    wanted.update(letter for letter, _, _ in letters)
        for letter, films, series in letters or [(first, 1, 1)]:
            if letter not in wanted:
                continue
            if films:
                try:
                    for title, url, lang in load_movie_letter_file(letter, bases, refresh):
                        add({"name": title, "url": url, "group": "Filmes", "id": "Filme • " + lang}, 0)
                except (OSError, ValueError):
                    failures.add("Filmes")
            if series:
                try:
                    for title, year, shard, count in load_series_letter_file(letter, refresh):
                        add({"name": title, "group": "Séries",
                             "id": f"series:{letter}:{shard}:Série • {year} • {count} eps",
                             "url": f"kplayer-series://{letter_slug(letter)}/{shard}"}, 1)
                except (OSError, ValueError):
                    failures.add("Séries")
        for task in tasks:
            try:
                for row in task.result():
                    add(row, 2)
            except (OSError, ValueError):
                failures.add("IPTV")
    return [row for _, row in sorted(matches.values(), key=lambda pair: pair[0])[:150]]


def cmd_list(source: str, cat_id: str, out_path: Path, refresh: bool = False) -> bool:
    entries: list[dict[str, str]] = []

    if source == "filmes" and cat_id.startswith(("catalog:", "title:")):
        failures = set()
        entries = search_catalog(cat_id.split(":", 1)[1], refresh, exact_title=cat_id.startswith("title:"),
                                 failures=failures)
        playlist = format_m3u_entries(entries)
        if failures:
            playlist = playlist.replace("#EXTM3U\n", "#EXTM3U\n#KPLAYER-PARTIAL\n", 1)
        write_atomic(out_path, playlist)
        return True
    elif source in ("saimo", "canais") and cat_id in ("br:vod:filmes", "br:vod:series"):
        entries = saimo_vod()[cat_id[7:]]
    elif source in ("saimo", "canais") and (cat_id == "br:local" or cat_id.startswith("br:local:")):
        entries = saimo_brasil(cat_id[9:])
    elif source == "saimo":
        entries = load_canais_entries(refresh)
        if cat_id.startswith("grp:"):
            target = cat_id[4:]
            local_urls = {item["url"] for item in saimo_brasil()}
            entries = [entry for entry in entries if entry["url"] not in local_urls and (entry["group"] or "Canais") == target]
    elif source in ("canais", "org"):
        if cat_id == "lang:Portuguese":
            with ThreadPoolExecutor(max_workers=2) as ex:
                f_lang = ex.submit(load_iptv_org_by_language, refresh)
                f_br = ex.submit(load_iptv_org_br, refresh)
                entries = build_iptv_org_portuguese_entries(f_lang.result()[0], f_br.result())
        elif cat_id.startswith("lang:"):
            target_lang = cat_id[5:]
            by_lang, _ = load_iptv_org_by_language(refresh)
            entries = by_lang.get(target_lang, [])
        elif source == "canais" and cat_id == "br:saimo":
            entries = load_canais_entries(refresh)
        elif source == "canais" and cat_id.startswith("grp:"):
            target = cat_id[4:]
            local_urls = {item["url"] for item in saimo_brasil()}
            entries = [e for e in load_canais_entries(refresh) if e["url"] not in local_urls and (e["group"] or "") == target]
        elif cat_id == "org:all" or source == "org":
            entries = load_iptv_org_index(refresh)
        else:
            saimo_items = load_canais_entries(refresh)
            org_items = load_iptv_org_index(refresh)
            seen = {e["url"] for e in saimo_items}
            entries = list(saimo_items)
            for e in org_items:
                if e["url"] not in seen:
                    seen.add(e["url"])
                    entries.append(e)
    elif source == "usuario":
        all_items = load_user_entries(refresh)
        if cat_id == "all":
            entries = all_items
        elif cat_id.startswith("grp:"):
            target = cat_id[4:]
            entries = [e for e in all_items if (e["group"] or "") == target]
        else:
            entries = all_items
    elif source == "filmes":
        bases, _ = load_saimo_indice(refresh)
        destaques = load_saimo_destaques(refresh)
        poster_map = {d["title"].lower(): d["logo"] for d in destaques if d["kind"] == "f" and d["logo"]}
        year_map = {d["title"].lower(): d["year"] for d in destaques if d["kind"] == "f" and d["year"]}

        if cat_id.startswith("az:"):
            ltr = cat_id[3:].strip().upper() or "#"
            grp_label = f"Filmes • {ltr}"
            for title, url, lang in load_movie_letter_file(ltr, bases, refresh):
                tl = title.lower()
                yr = year_map.get(tl, "")
                entries.append(
                    {
                        "name": title,
                        "url": url,
                        "logo": poster_map.get(tl, ""),
                        "group": grp_label,
                        "id": f"Filme • {yr} • {lang}" if yr else f"Filme • {lang}",
                    }
                )
        elif cat_id.startswith("shelf:"):
            shelf_name = cat_id[6:]
            wanted = [d for d in destaques if d["kind"] == "f" and d["shelf"] == shelf_name]
            letters_needed = sorted({d["letter"] for d in wanted})
            url_map: dict[tuple[str, str], tuple[str, str]] = {}
            norm_map: dict[tuple[str, str], tuple[str, str]] = {}
            with ThreadPoolExecutor(max_workers=6) as ex:
                futs = {ex.submit(load_movie_letter_file, ltr, bases, refresh): ltr for ltr in letters_needed}
                for fut in as_completed(futs):
                    ltr = futs[fut]
                    try:
                        for title, url, lang in fut.result():
                            url_map[(ltr, title.lower())] = (url, lang)
                            norm_map.setdefault((ltr, norm_title(title)), (url, lang))
                    except Exception:
                        pass
            for d in wanted:
                hit = url_map.get((d["letter"], d["title"].lower())) or norm_map.get(
                    (d["letter"], norm_title(d["title"]))
                )
                if not hit:
                    continue
                url, lang = hit
                entries.append(
                    {
                        "name": d["title"],
                        "url": url,
                        "logo": d["logo"],
                        "group": shelf_name,
                        "id": f"Filme • {d['year']} • {lang}" if d["year"] else f"Filme • {lang}",
                    }
                )
        elif cat_id.startswith("cat:") or cat_id.startswith("gen:"):
            if cat_id.startswith("cat:"):
                target = cat_id[4:].lower()
                grp_label = CAT_LABELS.get(target, target.title())
                wanted_titles = [t for k, t, cs in load_saimo_categorias(refresh) if k == "f" and target in cs]
            else:
                target = cat_id[4:]
                grp_label = target
                wanted_titles = [t for k, t, gs in load_saimo_generos(refresh) if k == "f" and target in gs]

            by_letter: dict[str, set[str]] = {}
            by_letter_norm: dict[str, set[str]] = {}
            for t in wanted_titles:
                ltr = letter_for_title(t)
                by_letter.setdefault(ltr, set()).add(t.lower())
                by_letter_norm.setdefault(ltr, set()).add(norm_title(t))

            with ThreadPoolExecutor(max_workers=8) as ex:
                futs = {ex.submit(load_movie_letter_file, ltr, bases, refresh): ltr for ltr in sorted(by_letter.keys())}
                collected: list[dict[str, str]] = []
                for fut in as_completed(futs):
                    ltr = futs[fut]
                    exact_set = by_letter[ltr]
                    norm_set = by_letter_norm[ltr]
                    try:
                        for title, url, lang in fut.result():
                            tl = title.lower()
                            if tl in exact_set or norm_title(title) in norm_set:
                                yr = year_map.get(tl, "")
                                collected.append(
                                    {
                                        "name": title,
                                        "url": url,
                                        "logo": poster_map.get(tl, ""),
                                        "group": grp_label,
                                        "id": f"Filme • {yr} • {lang}" if yr else f"Filme • {lang}",
                                    }
                                )
                    except Exception:
                        pass
            collected.sort(key=lambda x: x["name"].lower())
            entries = collected
    elif source == "series":
        destaques = load_saimo_destaques(refresh)
        poster_map = {d["title"].lower(): d["logo"] for d in destaques if d["kind"] == "s" and d["logo"]}

        def make_series_entry(title: str, ltr: str, year: str, shard: str, ep_count: int, grp_label: str, logo: str = "") -> dict[str, str]:
            info = f"Série • {year} • {ep_count} eps" if year and ep_count else (f"Série • {ep_count} eps" if ep_count else "Série")
            return {
                "name": title,
                "url": f"kplayer-series://{letter_slug(ltr)}/{shard}",
                "logo": logo or poster_map.get(title.lower(), ""),
                "group": grp_label,
                "id": f"series:{ltr}:{shard}:{info}",
            }

        if cat_id.startswith("az:"):
            ltr = cat_id[3:].strip().upper() or "#"
            grp_label = f"Séries • {ltr}"
            for title, year, shard, ep_count in load_series_letter_file(ltr, refresh):
                entries.append(make_series_entry(title, ltr, year, shard, ep_count, grp_label))
        elif cat_id.startswith("shelf:"):
            shelf_name = cat_id[6:]
            wanted = [d for d in destaques if d["kind"] == "s" and d["shelf"] == shelf_name]
            letters_needed = sorted({d["letter"] for d in wanted})
            shard_map: dict[tuple[str, str], tuple[str, str, int]] = {}
            with ThreadPoolExecutor(max_workers=6) as ex:
                futs = {ex.submit(load_series_letter_file, ltr, refresh): ltr for ltr in letters_needed}
                for fut in as_completed(futs):
                    ltr = futs[fut]
                    try:
                        for title, year, shard, ep_count in fut.result():
                            shard_map[(ltr, title.lower())] = (year, shard, ep_count)
                            shard_map.setdefault((ltr, norm_title(title)), (year, shard, ep_count))
                    except Exception:
                        pass
            for d in wanted:
                hit = shard_map.get((d["letter"], d["title"].lower())) or shard_map.get(
                    (d["letter"], norm_title(d["title"]))
                )
                if not hit:
                    continue
                year, shard, ep_count = hit
                entries.append(
                    make_series_entry(d["title"], d["letter"], d["year"] or year, shard, ep_count, shelf_name, d["logo"])
                )
        elif cat_id.startswith("cat:") or cat_id.startswith("gen:"):
            if cat_id.startswith("cat:"):
                target = cat_id[4:].lower()
                grp_label = CAT_LABELS.get(target, target.title())
                wanted_titles = [t for k, t, cs in load_saimo_categorias(refresh) if k == "s" and target in cs]
            else:
                target = cat_id[4:]
                grp_label = target
                wanted_titles = [t for k, t, gs in load_saimo_generos(refresh) if k == "s" and target in gs]

            by_letter: dict[str, set[str]] = {}
            by_letter_norm: dict[str, set[str]] = {}
            for t in wanted_titles:
                ltr = letter_for_title(t)
                by_letter.setdefault(ltr, set()).add(t.lower())
                by_letter_norm.setdefault(ltr, set()).add(norm_title(t))

            with ThreadPoolExecutor(max_workers=8) as ex:
                futs = {ex.submit(load_series_letter_file, ltr, refresh): ltr for ltr in sorted(by_letter.keys())}
                collected: list[dict[str, str]] = []
                for fut in as_completed(futs):
                    ltr = futs[fut]
                    exact_set = by_letter[ltr]
                    norm_set = by_letter_norm[ltr]
                    try:
                        for title, year, shard, ep_count in fut.result():
                            if title.lower() in exact_set or norm_title(title) in norm_set:
                                collected.append(make_series_entry(title, ltr, year, shard, ep_count, grp_label))
                    except Exception:
                        pass
            collected.sort(key=lambda x: x["name"].lower())
            entries = collected
    elif source in ("adult18", "pornhub"):
        entries = load_adult_items(cat_id, refresh=refresh)
    elif source == "xvideos":
        entries = load_xvideos_items(cat_id, refresh=refresh)
    else:
        return False

    write_atomic(out_path, format_m3u_entries(entries))
    return True


def cmd_episodes(letter: str, shard: str, title: str, out_path: Path, refresh: bool = False) -> bool:
    bases, _ = load_saimo_indice(refresh)
    slug = letter_slug(letter)
    safe_shard = re.sub(r"[^0-9]", "", shard)
    if not safe_shard:
        return False
    txt = fetch_text_cached(
        f"{FILMES_BASE}series-{slug}-{safe_shard}.txt",
        f"saimo_shard_{slug}_{safe_shard}.txt",
        ttl_seconds=3600,
        refresh=refresh,
    )
    target_exact = title.strip().lower()
    target_norm = norm_title(title)

    blocks: dict[str, list[tuple[int, int, str, str]]] = {}
    cur_title = ""
    for raw in txt.splitlines():
        if raw.startswith("@"):
            cur_title = raw[1:].split("\t", 1)[0].strip().lower()
            blocks.setdefault(cur_title, [])
            continue
        if not cur_title:
            continue
        cols = raw.rstrip("\r\n").split("\t")
        if len(cols) < 4:
            continue
        sea_s, ep_s, lang, urls_raw = cols[0].strip(), cols[1].strip(), cols[2].strip().upper(), cols[3].strip()
        if sea_s == "0" and ep_s == "0":
            continue
        u = pick_best_url(urls_raw.split(","), bases)
        if not u:
            continue
        sea_n = int(sea_s) if sea_s.isdigit() else 0
        ep_n = int(ep_s) if ep_s.isdigit() else 0
        blocks[cur_title].append((sea_n, ep_n, lang, u))

    eps = blocks.get(target_exact)
    if not eps:
        for k, v in blocks.items():
            if norm_title(k) == target_norm:
                eps = v
                break
    eps = eps or []

    # Deduplicate (season, episode) preferring DUB over LEG
    best_by_ep: dict[tuple[int, int], tuple[str, str]] = {}
    for sea_n, ep_n, lang, u in eps:
        key = (sea_n, ep_n)
        if key not in best_by_ep or (best_by_ep[key][0] != "DUB" and lang == "DUB"):
            best_by_ep[key] = (lang, u)

    entries: list[dict[str, str]] = []
    for (sea_n, ep_n) in sorted(best_by_ep.keys()):
        lang, u = best_by_ep[(sea_n, ep_n)]
        ep_tag = f"T{sea_n:02d}E{ep_n:02d}"
        entries.append(
            {
                "name": f"{title} — {ep_tag}",
                "url": u,
                "logo": "",
                "group": f"Temporada {sea_n}",
                "id": f"Série • {ep_tag} • {lang}",
            }
        )
    write_atomic(out_path, format_m3u_entries(entries))
    return len(entries) > 0


def cmd_user_add_url(url: str, name: str = "") -> bool:
    url = url.strip()
    if not is_safe_url(url):
        sys.stderr.write("Invalid or unsafe URL\n")
        return False
    USER_DIR.mkdir(parents=True, exist_ok=True)
    existing = load_user_playlists_meta()
    for _, existing_url in existing:
        if existing_url == url:
            return True
    parsed = urllib.parse.urlparse(url)
    label = sanitize_title(name) if name else (parsed.hostname or "Lista IPTV")
    existing.append((label, url))
    lines = [f"{lbl}\t{u}" for lbl, u in existing]
    write_atomic(USER_PLAYLISTS_FILE, "\n".join(lines) + "\n")
    return True


def _norm_epg_key(raw: str) -> str:
    s = unicodedata.normalize("NFD", raw or "")
    s = "".join(ch for ch in s if unicodedata.category(ch) != "Mn").lower()
    s = re.sub(r"\b(fhd|uhd|hd|sd|4k|h265|hevc|br|brasil|tv|canal|ao vivo)\b", " ", s)
    return re.sub(r"[^a-z0-9]+", "", s)


def _parse_xmltv_ts(raw: str) -> float:
    m = re.match(r"^(\d{14})\s*([+-]\d{4})?", (raw or "").strip())
    if not m:
        return 0.0
    dt = datetime.strptime(m.group(1), "%Y%m%d%H%M%S").replace(tzinfo=timezone.utc)
    ts = dt.timestamp()
    tz = m.group(2)
    if tz:
        sign = 1 if tz[0] == "+" else -1
        off = (int(tz[1:3]) * 60 + int(tz[3:5])) * 60
        ts -= sign * off
    return ts


def _load_epg_xml_cached(refresh: bool = False) -> Path | None:
    CACHE_DIR.mkdir(parents=True, exist_ok=True)
    xml_cache = CACHE_DIR / "epg_br.xml"
    if not refresh and xml_cache.is_file():
        try:
            if time.time() - xml_cache.stat().st_mtime < 3 * 3600 and xml_cache.stat().st_size > 1024:
                return xml_cache
        except OSError:
            pass
    for url in EPG_BR_URLS:
        try:
            req = urllib.request.Request(url, headers={"User-Agent": UA})
            with urllib.request.urlopen(req, timeout=20) as resp:
                raw = resp.read(32 * 1024 * 1024)
            xml_bytes = gzip.decompress(raw) if url.endswith(".gz") else raw
            tmp = xml_cache.with_suffix(".tmp")
            tmp.write_bytes(xml_bytes)
            os.replace(tmp, xml_cache)
            return xml_cache
        except Exception:
            continue
    return xml_cache if xml_cache.is_file() else None


def cmd_epg(channel_name: str, tvg_id: str, out_path: Path, refresh: bool = False) -> bool:
    xml_path = _load_epg_xml_cached(refresh=refresh)
    if not xml_path:
        write_atomic(out_path, "")
        return False
    want_id = _norm_epg_key(tvg_id)
    want_name = _norm_epg_key(channel_name)
    if not want_id and not want_name:
        write_atomic(out_path, "")
        return False

    matched_ids: set[str] = set()
    now_ts = time.time()
    now_prog: tuple[float, float, str] | None = None
    next_prog: tuple[float, float, str] | None = None

    try:
        for _event, elem in ET.iterparse(str(xml_path), events=("end",)):
            tag = elem.tag.rsplit("}", 1)[-1]
            if tag == "channel":
                cid = elem.attrib.get("id", "")
                cid_k = _norm_epg_key(cid)
                names = [cid_k]
                for dn in elem.findall("display-name"):
                    if dn.text:
                        names.append(_norm_epg_key(dn.text))
                if (want_id and want_id in names) or (
                    want_name and any(n and (n == want_name or want_name in n or n in want_name) for n in names)
                ):
                    matched_ids.add(cid)
                elem.clear()
            elif tag == "programme":
                cid = elem.attrib.get("channel", "")
                if cid in matched_ids or (want_id and _norm_epg_key(cid) == want_id):
                    st = _parse_xmltv_ts(elem.attrib.get("start", ""))
                    en = _parse_xmltv_ts(elem.attrib.get("stop", ""))
                    t_el = elem.find("title")
                    title = sanitize_title(t_el.text or "") if t_el is not None else ""
                    if title and st > 0 and en > st:
                        if st <= now_ts < en:
                            now_prog = (st, en, title)
                        elif st >= now_ts and (next_prog is None or st < next_prog[0]):
                            next_prog = (st, en, title)
                elem.clear()
    except Exception:
        pass

    def fmt_span(p: tuple[float, float, str] | None) -> tuple[str, str]:
        if not p:
            return ("", "")
        s1 = datetime.fromtimestamp(p[0]).strftime("%H:%M")
        s2 = datetime.fromtimestamp(p[1]).strftime("%H:%M")
        return (f"{s1}-{s2}", p[2])

    nt, np = fmt_span(now_prog)
    xt, xp = fmt_span(next_prog)
    out = f"NOW\t{nt}\t{np}\nNEXT\t{xt}\t{xp}\n"
    write_atomic(out_path, out)
    return bool(np or xp)


def main() -> int:
    raw_argv = sys.argv[1:]
    refresh = "--refresh" in raw_argv
    preferred_lang = "pt"
    args: list[str] = []
    idx = 0
    while idx < len(raw_argv):
        tok = raw_argv[idx]
        if tok == "--refresh":
            idx += 1
            continue
        if tok == "--lang" and idx + 1 < len(raw_argv):
            preferred_lang = raw_argv[idx + 1]
            idx += 2
            continue
        if tok.startswith("--lang="):
            preferred_lang = tok.split("=", 1)[1]
            idx += 1
            continue
        args.append(tok)
        idx += 1
    if not args:
        sys.stderr.write(
            "Usage:\n"
            "  iptv_fetch.py categories <canais|filmes|series|usuario|adult18> <out_tsv> [--lang pt|en|es|ru|fr|de] [--refresh]\n"
            "  iptv_fetch.py list <canais|filmes|series|usuario|adult18> <cat_id> <out_m3u8> [--refresh]\n"
            "  iptv_fetch.py episodes <letter> <shard> <title> <out_m3u8> [--refresh]\n"
            "  iptv_fetch.py resolve-adult <video_id> <out_txt>\n"
            "  iptv_fetch.py epg <channel_name> <tvg_id> <out_tsv> [--refresh]\n"
            "  iptv_fetch.py user-add-url <url> [name]\n"
        )
        return 2

    cmd = args[0]
    try:
        if cmd == "categories" and len(args) == 3:
            return 0 if cmd_categories(args[1], Path(args[2]), refresh=refresh, preferred_lang=preferred_lang) else 1
        if cmd == "list" and len(args) == 4:
            return 0 if cmd_list(args[1], args[2], Path(args[3]), refresh=refresh) else 1
        if cmd == "episodes" and len(args) == 5:
            return 0 if cmd_episodes(args[1], args[2], args[3], Path(args[4]), refresh=refresh) else 1
        if cmd == "resolve-adult" and len(args) == 3:
            return 0 if cmd_resolve_adult(args[1], Path(args[2])) else 1
        if cmd == "epg" and len(args) == 4:
            return 0 if cmd_epg(args[1], args[2], Path(args[3]), refresh=refresh) else 1
        if cmd == "user-add-url" and len(args) in (2, 3):
            return 0 if cmd_user_add_url(args[1], args[2] if len(args) == 3 else "") else 1
        # Legacy backwards-compat: iptv_fetch.py canais <out>
        if cmd in ("canais", "usuario") and len(args) == 2:
            return 0 if cmd_list(cmd, "all", Path(args[1]), refresh=refresh) else 1
        return 2
    except Exception as exc:
        sys.stderr.write(f"iptv_fetch error ({cmd}): {exc}\n")
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
