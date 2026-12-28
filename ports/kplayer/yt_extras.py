#!/usr/bin/env python3
"""K Player YouTube data & network helpers (original implementation).

Manages human-editable preferences (u_preferences.txt), local JSON stores
(subscriptions, favorites, history, resume positions, seen tracking, recent
searches, blocked channels), SponsorBlock skip segments, search suggestions,
and quality-aware stream format selection.

OAuth session tokens are intentionally NOT stored on the shared ROM card;
youtube_fetch.py keeps optional account sessions in private user storage.
"""
from pathlib import Path
import json
import os
import re
import time
import urllib.error
import urllib.parse
import urllib.request

VIDEO_ID_RE = re.compile(r"^[A-Za-z0-9_-]{11}$")
CHANNEL_ID_RE = re.compile(r"^UC[A-Za-z0-9_-]{20,28}$")

PREFS_FILE = "u_preferences.txt"
SUBS_FILE = "yt_subs.json"
FAVORITES_FILE = "yt_favorites.json"
HISTORY_FILE = "yt_history.json"
POSITIONS_FILE = "yt_positions.json"
SEEN_FILE = "yt_seen.json"
SEARCHES_FILE = "yt_searches.json"
BLOCKED_FILE = "yt_blocked.json"

MAX_HISTORY = 200
MAX_FAVORITES = 300
MAX_SUBS = 150
MAX_SEARCHES = 24
MAX_POSITIONS = 400
MAX_SEEN = 1000
MAX_BLOCKED = 200

DEFAULT_PREFS = {
    "quality": "auto",        # auto | 360 | 480
    "sponsorblock": "false",   # true | false
    "sb_categories": "sponsor,intro,outro,selfpromo,interaction",
    "autoplay": "true",       # true | false
    "hide_shorts": "true",    # true | false
    "hide_seen": "false",     # true | false
    "resume_enabled": "true", # true | false
    "region": "BR",           # ISO 3166-1 alpha-2
}

VALID_SB_CATEGORIES = {
    "sponsor",
    "selfpromo",
    "interaction",
    "intro",
    "outro",
    "preview",
    "music_offtopic",
    "filler",
}

CATEGORY_QUERIES = {
    "trending": "Brasil em alta",
    "music": "musica brasileira sucessos",
    "lofi": "lofi hip hop beats",
    "gaming": "gameplay jogos brasil",
    "news": "noticias brasil hoje",
    "science": "ciencia curiosidades",
    "podcasts": "podcast completo brasil",
}

USER_AGENT = "KPlayer/3.2.4 (+https://github.com/kaiaum01/KPlayer)"


def _clean_text(value, limit=180):
    text = re.sub(r"[\r\n\t]+", " ", str(value or "")).strip()
    return text[:limit]


def _write_atomic_text(path, content):
    target = Path(path)
    tmp = target.with_name(target.name + ".%d.tmp" % os.getpid())
    with open(tmp, "w", encoding="utf-8") as fh:
        fh.write(content)
    os.replace(tmp, target)


def load_json(path, default):
    p = Path(path)
    if not p.is_file():
        return default
    try:
        if p.stat().st_size > 2 * 1024 * 1024:
            return default
        data = json.loads(p.read_text(encoding="utf-8"))
        return data if type(data) is type(default) else default
    except (OSError, ValueError, TypeError):
        return default


def save_json(path, data):
    _write_atomic_text(path, json.dumps(data, ensure_ascii=False, indent=2) + "\n")


def _as_bool(val, fallback=False):
    if isinstance(val, bool):
        return val
    low = str(val or "").strip().lower()
    if low in ("1", "true", "yes", "sim", "on"):
        return True
    if low in ("0", "false", "no", "nao", "não", "off"):
        return False
    return fallback


def load_prefs(path=PREFS_FILE):
    prefs = dict(DEFAULT_PREFS)
    p = Path(path)
    if not p.is_file():
        return prefs
    try:
        lines = p.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return prefs
    for raw in lines[:128]:
        line = raw.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, val = line.split("=", 1)
        key = key.strip().lower()
        val = val.strip()
        if key in DEFAULT_PREFS and val:
            prefs[key] = val[:120]
    if prefs["quality"] not in ("auto", "360", "480"):
        prefs["quality"] = "auto"
    reg = re.sub(r"[^A-Za-z]", "", prefs["region"]).upper()
    prefs["region"] = reg[:2] if len(reg) == 2 else "BR"
    return prefs


def save_prefs(prefs=None, path=PREFS_FILE):
    merged = dict(DEFAULT_PREFS)
    if isinstance(prefs, dict):
        for k in DEFAULT_PREFS:
            if k in prefs and prefs[k] is not None:
                merged[k] = str(prefs[k]).strip()[:120]
    lines = [
        "# K Player — Preferências do YouTube (editável manualmente)",
        f"quality={merged['quality']}",
        f"sponsorblock={merged['sponsorblock']}",
        f"sb_categories={merged['sb_categories']}",
        f"autoplay={merged['autoplay']}",
        f"hide_shorts={merged['hide_shorts']}",
        f"hide_seen={merged['hide_seen']}",
        f"resume_enabled={merged['resume_enabled']}",
        f"region={merged['region']}",
        "",
    ]
    _write_atomic_text(path, "\n".join(lines))
    return merged


def ensure_prefs(path=PREFS_FILE):
    if not Path(path).is_file():
        return save_prefs(DEFAULT_PREFS, path)
    return load_prefs(path)


def sb_categories(prefs=None):
    prefs = prefs or load_prefs()
    cats = []
    for part in str(prefs.get("sb_categories", "")).split(","):
        c = part.strip().lower()
        if c in VALID_SB_CATEGORIES and c not in cats:
            cats.append(c)
    return cats or ["sponsor", "intro", "outro"]


def build_stream_format(kind="music", quality="auto"):
    cap = 360 if str(quality) == "360" else 480
    aac = "bestaudio[protocol=https][acodec^=mp4a]"
    opus = "bestaudio[protocol=https][acodec^=opus]"
    single = f"best[protocol=https][vcodec^=avc1][acodec^=mp4a][height<={cap}][fps<=30]"
    avc = f"bestvideo[protocol=https][vcodec^=avc1][height<={cap}][fps<=30]"
    vp9 = "bestvideo[protocol=https][vcodec^=vp9][height<=360][fps<=30]"
    if kind == "music":
        return "/".join((aac, opus, single))
    if quality == "auto":
        # Fallback when the extractor did not return a format table.
        single = single.replace("best[", "worst[")
        avc = avc.replace("bestvideo", "worstvideo")
        vp9 = vp9.replace("bestvideo", "worstvideo")
    return "/".join((single, avc+"+"+aac, avc+"+"+opus, vp9+"+"+opus, vp9+"+"+aac))


def select_streams(formats, kind, quality):
    """Rank direct HTTPS streams that the bundled ARM decoder can play."""
    audio, muxed, music_muxed, video = [], [], [], []
    cap = 360 if quality == "360" else 480
    for f in formats or []:
        if not isinstance(f, dict) or not str(f.get("url")).startswith("https://"):
            continue
        if f.get("has_drm") or f.get("protocol", "https") != "https":
            continue
        vc, ac = (f.get("vcodec") or "none").lower(), (f.get("acodec") or "none").lower()
        sound = ac.startswith(("mp4a", "opus", "aac", "vorbis"))
        is_h264 = vc.startswith(("avc1", "h264"))
        is_vp9 = vc.startswith(("vp9", "vp09"))
        if vc == "none" and sound:
            audio.append(f)
        elif sound and (is_h264 or is_vp9):
            music_muxed.append(f)
        if (is_h264 or is_vp9) and 0 < (f.get("height") or 0) <= (cap if is_h264 else 360) and (f.get("fps") or 0) <= 30:
            if sound:
                muxed.append(f)
            elif ac == "none":
                video.append(f)
    best_audio = max(audio, key=lambda f: (f.get("language_preference") or 0,
                     (f.get("acodec") or "").lower().startswith(("mp4a", "aac")), f.get("abr") or 0), default=None)
    if kind == "music":
        if best_audio:
            return [best_audio]
        if muxed:
            return [min(muxed, key=lambda f: (f.get("height") or 0, f.get("tbr") or float("inf")))]
        if music_muxed:
            return [min(music_muxed, key=lambda f: (f.get("height") or 0, f.get("tbr") or float("inf")))]
    choices = muxed + (video if best_audio else [])
    if not choices:
        return []
    if kind == "video" and quality == "auto":
        # Keep a single stream for the whole session: switching requires restarting FFmpeg.
        best = min(choices, key=lambda f: (f["height"], f not in muxed,
                   not (f.get("vcodec") or "").lower().startswith(("avc1", "h264")), f.get("tbr") or float("inf")))
    else:
        best = max(choices, key=lambda f: ((f.get("vcodec") or "").lower().startswith(("avc1", "h264")), f["height"], f in muxed))
    return [best] if best in muxed else [best, best_audio]


# --- Subscriptions ---
def load_subs(path=SUBS_FILE):
    raw = load_json(path, [])
    return [x for x in raw if isinstance(x, dict) and x.get("name")]


def toggle_sub(name, channel_id="", path=SUBS_FILE):
    clean_name = _clean_text(name, 96)
    cid = str(channel_id or "").strip()
    if cid and not CHANNEL_ID_RE.match(cid):
        cid = ""
    if not clean_name and not cid:
        return False
    subs = load_subs(path)
    low = clean_name.lower()
    kept = []
    removed = False
    for s in subs:
        same_id = cid and s.get("id") == cid
        same_name = clean_name and str(s.get("name", "")).lower() == low
        if same_id or same_name:
            removed = True
            continue
        kept.append(s)
    if not removed:
        kept.insert(0, {
            "id": cid,
            "name": clean_name or cid,
            "added_at": int(time.time()),
        })
    save_json(path, kept[:MAX_SUBS])
    return not removed


def is_subscribed(name="", channel_id="", subs=None):
    subs = subs if subs is not None else load_subs()
    cid = str(channel_id or "").strip()
    low = str(name or "").strip().lower()
    for s in subs:
        if cid and s.get("id") == cid:
            return True
        if low and str(s.get("name", "")).strip().lower() == low:
            return True
    return False


# --- Favorites ---
def load_favorites(path=FAVORITES_FILE):
    raw = load_json(path, [])
    return [x for x in raw if isinstance(x, dict) and VIDEO_ID_RE.match(str(x.get("id", "")))]


def toggle_favorite(video_id, title="", channel="", duration="", path=FAVORITES_FILE):
    vid = str(video_id or "").strip()
    if not VIDEO_ID_RE.match(vid):
        return False
    favs = load_favorites(path)
    kept = [x for x in favs if x.get("id") != vid]
    if len(kept) != len(favs):
        save_json(path, kept)
        return False
    kept.insert(0, {
        "id": vid,
        "title": _clean_text(title or vid, 180),
        "channel": _clean_text(channel or "YouTube", 80) or "YouTube",
        "duration": _clean_text(duration, 16),
        "added_at": int(time.time()),
    })
    save_json(path, kept[:MAX_FAVORITES])
    return True


# --- History ---
def load_history(path=HISTORY_FILE):
    raw = load_json(path, [])
    return [x for x in raw if isinstance(x, dict) and VIDEO_ID_RE.match(str(x.get("id", "")))]


def record_history(video_id, title="", channel="", duration="", path=HISTORY_FILE):
    vid = str(video_id or "").strip()
    if not VIDEO_ID_RE.match(vid):
        return False
    hist = [x for x in load_history(path) if x.get("id") != vid]
    hist.insert(0, {
        "id": vid,
        "title": _clean_text(title or vid, 180),
        "channel": _clean_text(channel or "YouTube", 80) or "YouTube",
        "duration": _clean_text(duration, 16),
        "played_at": int(time.time()),
    })
    save_json(path, hist[:MAX_HISTORY])
    return True


# --- Seen tracking ---
def load_seen(path=SEEN_FILE):
    raw = load_json(path, {})
    return {k: v for k, v in raw.items() if VIDEO_ID_RE.match(str(k))}


def mark_seen(video_id, path=SEEN_FILE):
    vid = str(video_id or "").strip()
    if not VIDEO_ID_RE.match(vid):
        return False
    seen = load_seen(path)
    seen[vid] = {"at": int(time.time())}
    if len(seen) > MAX_SEEN:
        oldest = sorted(seen.items(), key=lambda kv: kv[1].get("at", 0) if isinstance(kv[1], dict) else 0)
        seen = dict(oldest[-MAX_SEEN:])
    save_json(path, seen)
    return True


# --- Resume playback positions ---
def load_positions(path=POSITIONS_FILE):
    raw = load_json(path, {})
    return {k: v for k, v in raw.items() if VIDEO_ID_RE.match(str(k)) and isinstance(v, dict)}


def save_position(video_id, pos_ms, dur_ms=0, pos_path=POSITIONS_FILE, seen_path=SEEN_FILE):
    vid = str(video_id or "").strip()
    if not VIDEO_ID_RE.match(vid):
        return False
    try:
        pos = max(0, int(pos_ms))
        dur = max(0, int(dur_ms))
    except (ValueError, TypeError):
        return False
    positions = load_positions(pos_path)
    # Consider finished if >= 95% complete (or very short); clear resume and mark seen.
    if (dur > 10000 and pos >= int(dur * 0.95)) or pos < 5000:
        if dur > 10000 and pos >= int(dur * 0.95):
            mark_seen(vid, seen_path)
        if vid in positions:
            del positions[vid]
            save_json(pos_path, positions)
        return True
    positions[vid] = {"pos_ms": pos, "dur_ms": dur, "updated_at": int(time.time())}
    if len(positions) > MAX_POSITIONS:
        oldest = sorted(positions.items(), key=lambda kv: kv[1].get("updated_at", 0))
        positions = dict(oldest[-MAX_POSITIONS:])
    save_json(pos_path, positions)
    return True


def get_resume_ms(video_id, positions=None):
    vid = str(video_id or "").strip()
    positions = positions if positions is not None else load_positions()
    entry = positions.get(vid)
    if not isinstance(entry, dict):
        return 0
    pos = int(entry.get("pos_ms", 0) or 0)
    dur = int(entry.get("dur_ms", 0) or 0)
    if pos < 5000:
        return 0
    if dur > 10000 and pos >= int(dur * 0.95):
        return 0
    return pos


# --- Recent searches ---
def load_searches(path=SEARCHES_FILE):
    raw = load_json(path, [])
    return [str(x).strip() for x in raw if isinstance(x, str) and str(x).strip()][:MAX_SEARCHES]


def record_search(query, path=SEARCHES_FILE):
    q = _clean_text(query, 160)
    if not q or q.lower().startswith(("http://", "https://")):
        return False
    low = q.lower()
    items = [x for x in load_searches(path) if x.lower() != low]
    items.insert(0, q)
    save_json(path, items[:MAX_SEARCHES])
    return True


# --- Blocked channels ---
def load_blocked(path=BLOCKED_FILE):
    raw = load_json(path, [])
    return [str(x).strip().lower() for x in raw if isinstance(x, str) and str(x).strip()][:MAX_BLOCKED]


def toggle_blocked(channel_name, path=BLOCKED_FILE):
    clean = _clean_text(channel_name, 96).lower()
    if not clean:
        return False
    blocked = load_blocked(path)
    if clean in blocked:
        blocked = [x for x in blocked if x != clean]
        save_json(path, blocked)
        return False
    blocked.insert(0, clean)
    save_json(path, blocked[:MAX_BLOCKED])
    return True


# --- Filtering & Annotation ---
def filter_and_annotate(items, prefs=None, favs=None, seen=None, positions=None, blocked=None, subs=None):
    prefs = prefs if prefs is not None else load_prefs()
    hide_seen = _as_bool(prefs.get("hide_seen"), False)
    resume_on = _as_bool(prefs.get("resume_enabled"), True)
    fav_ids = {x.get("id") for x in (favs if favs is not None else load_favorites())}
    seen_map = seen if seen is not None else load_seen()
    pos_map = positions if positions is not None else load_positions()
    blocked_set = set(blocked if blocked is not None else load_blocked())
    subs_list = subs if subs is not None else load_subs()

    out = []
    for item in items:
        if not isinstance(item, dict):
            continue
        vid = str(item.get("id") or "").strip()
        if not VIDEO_ID_RE.match(vid):
            continue
        artist = str(item.get("artist") or item.get("channel") or item.get("uploader") or "YouTube").strip()
        cid = str(item.get("channel_id") or "").strip()
        if artist.lower() in blocked_set or (cid and cid.lower() in blocked_set):
            continue
        is_seen = vid in seen_map
        if hide_seen and is_seen:
            continue
        flags = ""
        if vid in fav_ids:
            flags += "F"
        if is_seen:
            flags += "V"
        if is_subscribed(artist, cid, subs_list):
            flags += "S"
        resume_ms = get_resume_ms(vid, pos_map) if resume_on else 0
        enriched = dict(item)
        enriched["flags"] = flags
        enriched["resume_ms"] = resume_ms
        out.append(enriched)
    return out


# --- SponsorBlock ---
def parse_sponsorblock_payload(raw_bytes, allowed_categories=None):
    allowed = set(allowed_categories) if allowed_categories else VALID_SB_CATEGORIES
    try:
        data = json.loads(raw_bytes.decode("utf-8", errors="replace"))
    except (ValueError, TypeError, AttributeError):
        return []
    if not isinstance(data, list):
        return []
    segments = []
    for entry in data:
        if not isinstance(entry, dict):
            continue
        cat = str(entry.get("category") or "").strip().lower()
        seg = entry.get("segment")
        if cat not in allowed or not isinstance(seg, list) or len(seg) < 2:
            continue
        try:
            start_ms = int(float(seg[0]) * 1000.0)
            end_ms = int(float(seg[1]) * 1000.0)
        except (ValueError, TypeError):
            continue
        if end_ms - start_ms >= 800 and start_ms >= 0:
            segments.append({"start_ms": start_ms, "end_ms": end_ms, "category": cat})
    segments.sort(key=lambda s: s["start_ms"])
    return segments[:64]


def fetch_sponsorblock(video_id, prefs=None, timeout=5):
    vid = str(video_id or "").strip()
    if not VIDEO_ID_RE.match(vid):
        return []
    prefs = prefs if prefs is not None else load_prefs()
    if not _as_bool(prefs.get("sponsorblock"), False):
        return []
    cats = sb_categories(prefs)
    params = urllib.parse.urlencode({
        "videoID": vid,
        "categories": json.dumps(cats, separators=(",", ":")),
    })
    url = f"https://sponsor.ajay.app/api/skipSegments?{params}"
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT, "Accept": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            raw = resp.read(256 * 1024)
    except (urllib.error.URLError, TimeoutError, OSError):
        return []
    return parse_sponsorblock_payload(raw, cats)


# --- Search Suggestions ---
def fetch_suggestions(query, region="BR", timeout=5):
    q = _clean_text(query, 120)
    if not q:
        return []
    gl = re.sub(r"[^A-Za-z]", "", str(region or "BR")).upper()[:2] or "BR"
    params = urllib.parse.urlencode({
        "client": "firefox",
        "ds": "yt",
        "hl": "pt-BR",
        "gl": gl,
        "q": q,
    })
    url = f"https://suggestqueries.google.com/complete/search?{params}"
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            raw = resp.read(128 * 1024)
        data = json.loads(raw.decode("utf-8", errors="replace"))
    except (urllib.error.URLError, TimeoutError, OSError, ValueError, TypeError):
        return []
    if not isinstance(data, list) or len(data) < 2 or not isinstance(data[1], list):
        return []
    out = []
    for item in data[1]:
        text = _clean_text(item, 96)
        if text and text not in out:
            out.append(text)
        if len(out) >= 10:
            break
    return out
