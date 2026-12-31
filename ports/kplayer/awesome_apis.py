#!/usr/bin/env python3
"""Awesome-APIs worker for KPlayer (R36S + Web).

Integrates lightweight HTTPS services with offline
caching inside `midias/.discover/`:
  - deezer   : Artist/album/track search (with 30s preview URL on Web)
  - lastfm   : Similar artists (requires LASTFM_API_KEY for online requests)
  - tmdb     : Local movie metadata and small poster
  - trakt    : Read-only viewing history, never cached
  - tvmaze   : TV series search & schedule metadata
  - anilist  : Trending & searched anime via GraphQL
  - openf1   : Formula 1 sessions & races
  - games    : FreeToGame & GamerPower giveaways
  - wiki     : Today in History & Portuguese Wikipedia summary
  - currency : Frankfurter (with jsDelivr currency-api fallback)

Exit codes:
  0 = ok (online or cache hit)
  2 = network/upstream failed, served offline cache fallback
  3 = missing credentials and no cached results
  1 = error with no cache available
"""
from __future__ import annotations

import argparse
import hashlib
import html
import json
import os
import re
import sys
import tempfile
import time
from datetime import datetime, timezone
from http.client import HTTPException
from pathlib import Path
from typing import Any
from urllib.parse import urlencode
from urllib.request import HTTPRedirectHandler, Request, build_opener

from news_fetch import detect_image_ext, is_safe_http_url

CACHE_DIR = Path("midias/.discover")
MAX_RESPONSE_BYTES = 2 * 1024 * 1024
USER_AGENT = "KPlayer/3.5.10 (kaiaum01/KPlayer)"

_LANG_MAP = {
    "0": ("pt", "pt-BR"),
    "pt": ("pt", "pt-BR"),
    "pt-br": ("pt", "pt-BR"),
    "1": ("en", "en-US"),
    "en": ("en", "en-US"),
    "en-us": ("en", "en-US"),
    "2": ("es", "es-ES"),
    "es": ("es", "es-ES"),
    "es-es": ("es", "es-ES"),
    "3": ("ru", "ru-RU"),
    "ru": ("ru", "ru-RU"),
    "ru-ru": ("ru", "ru-RU"),
    "4": ("fr", "fr-FR"),
    "fr": ("fr", "fr-FR"),
    "fr-fr": ("fr", "fr-FR"),
    "5": ("de", "de-DE"),
    "de": ("de", "de-DE"),
    "de-de": ("de", "de-DE"),
}

_DEEZER_DEFAULT = {
    "pt": "rock brasil",
    "en": "top hits",
    "es": "rock español",
    "ru": "русский рок",
    "fr": "chanson française",
    "de": "deutschrock",
}

_STR = {
    "no_synopsis": {
        "pt": "Sinopse indisponível.",
        "en": "No synopsis available.",
        "es": "Sinopsis no disponible.",
        "ru": "Описание недоступно.",
        "fr": "Synopsis indisponible.",
        "de": "Keine Zusammenfassung verfügbar.",
    },
    "similar_to": {
        "pt": "Semelhante a {artist}",
        "en": "Similar to {artist}",
        "es": "Similar a {artist}",
        "ru": "Похоже на {artist}",
        "fr": "Similaire à {artist}",
        "de": "Ähnlich wie {artist}",
    },
    "lastfm_desc": {
        "pt": "Recomendação do Last.fm para quem ouve {artist}.",
        "en": "Last.fm recommendation for fans of {artist}.",
        "es": "Recomendación de Last.fm para quienes escuchan {artist}.",
        "ru": "Рекомендация Last.fm для слушателей {artist}.",
        "fr": "Recommandation Last.fm pour les fans de {artist}.",
        "de": "Last.fm-Empfehlung für Fans von {artist}.",
    },
    "movie": {"pt": "Filme", "en": "Movie", "es": "Película", "ru": "Фильм", "fr": "Film", "de": "Film"},
    "series": {"pt": "Série", "en": "Series", "es": "Serie", "ru": "Сериал", "fr": "Série", "de": "Serie"},
    "ep_prefix": {"pt": "T", "en": "S", "es": "T", "ru": "С", "fr": "S", "de": "S"},
    "free_badge": {"pt": "GRÁTIS", "en": "FREE", "es": "GRATIS", "ru": "БЕСПЛ.", "fr": "GRATUIT", "de": "GRATIS"},
    "today_hist": {
        "pt": "Hoje na História",
        "en": "On This Day",
        "es": "Un día como hoy",
        "ru": "В этот день",
        "fr": "Ce jour dans l'histoire",
        "de": "An diesem Tag",
    },
    "wiki_label": {
        "pt": "Wikipédia (PT)",
        "en": "Wikipedia (EN)",
        "es": "Wikipedia (ES)",
        "ru": "Википедия (RU)",
        "fr": "Wikipédia (FR)",
        "de": "Wikipedia (DE)",
    },
    "today": {"pt": "Hoje", "en": "Today", "es": "Hoy", "ru": "Сегодня", "fr": "Aujourd'hui", "de": "Heute"},
    "f1_desc": {
        "pt": "Corrida oficial F1 {yr} em {circuit} ({place}) — {date}.",
        "en": "Official F1 {yr} race at {circuit} ({place}) — {date}.",
        "es": "Carrera oficial de F1 {yr} en {circuit} ({place}) — {date}.",
        "ru": "Официальная гонка F1 {yr} на {circuit} ({place}) — {date}.",
        "fr": "Course officielle F1 {yr} à {circuit} ({place}) — {date}.",
        "de": "Offizielles F1-{yr}-Rennen in {circuit} ({place}) — {date}.",
    },
    "rate_desc": {
        "pt": "Cotação de referência ({api}) atualizada em {date}.",
        "en": "Reference exchange rate ({api}) updated on {date}.",
        "es": "Cotización de referencia ({api}) actualizada el {date}.",
        "ru": "Справочный курс ({api}), обновлён {date}.",
        "fr": "Taux de référence ({api}) mis à jour le {date}.",
        "de": "Referenzkurs ({api}), aktualisiert am {date}.",
    },
}

_CURRENCY_NAMES = {
    "pt": {"BRL": "Real Brasileiro", "EUR": "Euro", "USD": "Dólar Americano", "GBP": "Libra Esterlina",
           "CAD": "Dólar Canadense", "JPY": "Iene Japonês", "ARS": "Peso Argentino"},
    "en": {"BRL": "Brazilian Real", "EUR": "Euro", "USD": "US Dollar", "GBP": "British Pound",
           "CAD": "Canadian Dollar", "JPY": "Japanese Yen", "ARS": "Argentine Peso"},
    "es": {"BRL": "Real Brasileño", "EUR": "Euro", "USD": "Dólar Estadounidense", "GBP": "Libra Esterlina",
           "CAD": "Dólar Canadiense", "JPY": "Yen Japonés", "ARS": "Peso Argentino"},
    "ru": {"BRL": "Бразильский реал", "EUR": "Евро", "USD": "Доллар США", "GBP": "Фунт стерлингов",
           "CAD": "Канадский доллар", "JPY": "Японская иена", "ARS": "Аргентинское песо"},
    "fr": {"BRL": "Réal Brésilien", "EUR": "Euro", "USD": "Dollar Américain", "GBP": "Livre Sterling",
           "CAD": "Dollar Canadien", "JPY": "Yen Japonais", "ARS": "Peso Argentin"},
    "de": {"BRL": "Brasilianischer Real", "EUR": "Euro", "USD": "US-Dollar", "GBP": "Britisches Pfund",
           "CAD": "Kanadischer Dollar", "JPY": "Japanischer Yen", "ARS": "Argentinischer Peso"},
}


def _normalize_lang(raw: str | None) -> tuple[str, str]:
    key = str(raw or "pt-BR").strip().lower().replace("_", "-")
    if key in _LANG_MAP:
        return _LANG_MAP[key]
    short = key.split("-", 1)[0]
    return _LANG_MAP.get(short, ("pt", "pt-BR"))


def _s(key: str, lang_short: str) -> str:
    table = _STR[key]
    return table.get(lang_short, table["pt"])


class _SafeRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if not str(newurl).startswith("https://") or not is_safe_http_url(newurl):
            raise ValueError("Redirecionamento inválido")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def _strip_html(raw: Any, limit: int = 360) -> str:
    text = html.unescape(str(raw or ""))
    text = re.sub(r"<br\s*/?>", " ", text, flags=re.IGNORECASE)
    text = re.sub(r"<[^>]+>", " ", text)
    text = re.sub(r"\s+", " ", text).strip()
    return text[:limit]


def _clean_tsv(value: Any, limit: int = 240) -> str:
    return re.sub(r"[\t\r\n]+", " ", str(value or "")).strip()[:limit]


def _safe_https_url(raw: Any) -> str:
    s = str(raw or "").strip()
    if s.startswith("https://") and is_safe_http_url(s):
        return s
    return ""


def _http_json(url: str, *, payload: dict | None = None, timeout: int = 10,
               credentials: dict | None = None, lang: str = "pt-BR") -> Any:
    if not url.startswith("https://") or not is_safe_http_url(url):
        raise ValueError("URL HTTPS inválida")
    short, bcp47 = _normalize_lang(lang)
    headers = {
        "User-Agent": USER_AGENT,
        "Accept": "application/json",
        "Accept-Language": f"{bcp47},{short};q=0.9,en;q=0.8",
    }
    if credentials:
        headers.update(credentials)
    body = None
    if payload is not None:
        body = json.dumps(payload).encode("utf-8")
        headers["Content-Type"] = "application/json"
    req = Request(url, data=body, headers=headers)
    class NoRedirect(HTTPRedirectHandler):
        def redirect_request(self, *args):
            return None
    with build_opener(NoRedirect() if credentials else _SafeRedirect()).open(req, timeout=timeout) as resp:
        raw = resp.read(MAX_RESPONSE_BYTES + 1)
        if len(raw) > MAX_RESPONSE_BYTES:
            raise ValueError("Resposta excedeu o limite permitido")
    return json.loads(raw.decode("utf-8", errors="replace"))


def _atomic_write(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
        tmp_path = Path(tmp.name)
        try:
            tmp.write(data)
            tmp.close()
            tmp_path.replace(path)
        finally:
            tmp_path.unlink(missing_ok=True)


def _cache_path(kind: str, query: str, lang: str = "pt-BR") -> Path:
    short, _ = _normalize_lang(lang)
    digest = hashlib.sha256(f"{kind}:{short}:{query.strip().casefold()}".encode("utf-8")).hexdigest()[:20]
    safe_kind = re.sub(r"[^a-z0-9]+", "", kind.lower())[:16] or "api"
    return CACHE_DIR / f"{safe_kind}-{digest}.json"


def _read_cache(path: Path) -> dict[str, Any] | None:
    if not path.is_file():
        return None
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        return data if isinstance(data, dict) else None
    except (OSError, ValueError, json.JSONDecodeError):
        return None


def _write_cache(path: Path, payload: dict[str, Any]) -> None:
    payload = dict(payload)
    payload["cachedAt"] = int(time.time())
    _atomic_write(path, json.dumps(payload, ensure_ascii=False).encode("utf-8"))


def _write_tsv(out_path: Path, kind: str, source: str, items: list[dict[str, Any]]) -> None:
    lines = [f"#DISCOVER\t{_clean_tsv(kind, 24)}\t{_clean_tsv(source, 16)}\t{len(items)}"]
    for item in items[:24]:
        lines.append("\t".join([
            _clean_tsv(item.get("title"), 100),
            _clean_tsv(item.get("subtitle"), 100),
            _clean_tsv(item.get("badge"), 40),
            _clean_tsv(item.get("desc"), 600 if kind == "tmdb" else 240),
            *([_clean_tsv(item.get("poster"), 24)] if kind == "tmdb" else []),
        ]))
    content = ("\n".join(lines) + "\n").encode("utf-8")
    if kind == "trakt":
        if not re.fullmatch(r"/proc/self/fd/\d+", str(out_path)):
            raise ValueError("O histórico exige um arquivo temporário anônimo.")
        out_path.write_bytes(content)
    else:
        _atomic_write(out_path, content)


def _fetch_tmdb(query: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, bcp47 = _normalize_lang(lang)
    key = os.getenv("TMDB_API_KEY", "").strip()
    if not key:
        raise ValueError("Configure TMDB_API_KEY.")
    name = re.sub(r"\.(?:mp4|mkv|avi|mov|m4v|webm|ts|wmv|flv|mpg|mpeg)$", "", Path(query).name,
                  flags=re.I).replace(".", " ").replace("_", " ")
    year = re.compile(r"(?<!\S)[(\[]?((?:19|20)\d{2})\b").search(name, 1)
    if year:
        name = name[:year.start()]
    name = re.split(r"\b(?:720p|1080p|2160p|bluray|webrip|web-dl)\b", name, flags=re.I)[0]
    name = name.strip(" -([")
    if not name:
        raise ValueError("Título inválido")
    params = {"query": name, "language": bcp47, "api_key": key}
    if year:
        params["primary_release_year"] = year.group(1)
    try:
        data = _http_json("https://api.themoviedb.org/3/search/movie?" + urlencode(params), lang=bcp47)
    except (OSError, HTTPException, ValueError):
        raise ValueError("Falha ao consultar TMDB.") from None
    rows = data.get("results") if isinstance(data, dict) else None
    if not isinstance(rows, list) or not rows or not isinstance(rows[0], dict):
        raise ValueError("Filme não encontrado")
    movie = rows[0]
    vote = movie.get("vote_average")
    item = {"title": movie.get("title") or name, "subtitle": str(movie.get("release_date") or "")[:4],
            "badge": f"{vote:.1f}/10" if isinstance(vote, (int, float)) and movie.get("vote_count") else "",
            "desc": movie.get("overview") or _s("no_synopsis", short)}
    poster = str(movie.get("poster_path") or "")
    if re.fullmatch(r"/[\w-]+\.(jpg|png)", poster):
        ident = hashlib.sha256(poster.encode()).hexdigest()[:24]
        path = CACHE_DIR / (ident + ".img")
        try:
            if not path.is_file():
                with build_opener(_SafeRedirect()).open("https://image.tmdb.org/t/p/w185" + poster,
                                                       timeout=6) as response:
                    image = response.read(524289)
                if len(image) <= 524288 and detect_image_ext(image) in (".jpg", ".png"):
                    _atomic_write(path, image)
            if path.is_file():
                item["poster"] = ident
        except (OSError, HTTPException, ValueError):
            pass
    return {"ok": True, "kind": "tmdb", "query": name, "items": [item]}


def _fetch_trakt(lang: str = "pt-BR") -> dict[str, Any]:
    short, _ = _normalize_lang(lang)
    client = os.getenv("TRAKT_CLIENT_ID", "").strip()
    token = os.getenv("TRAKT_ACCESS_TOKEN", "").strip()
    if not client or not token:
        raise ValueError("Configure o acesso ao Trakt.")
    rows = _http_json("https://api.trakt.tv/sync/history?limit=24", credentials={
        "trakt-api-version": "2", "trakt-api-key": client, "Authorization": "Bearer " + token})
    if not isinstance(rows, list):
        raise ValueError("Resposta inválida do Trakt")
    ep_prefix = _s("ep_prefix", short)
    items = []
    for row in rows[:24]:
        if not isinstance(row, dict):
            continue
        title = row.get("movie") or row.get("show")
        if not isinstance(title, dict) or not title.get("title"):
            continue
        ep = row.get("episode")
        episode = isinstance(ep, dict)
        items.append({"title": title["title"], "subtitle": str(row.get("watched_at") or "")[:10],
                      "badge": _s("series", short) if episode else _s("movie", short),
                      "desc": f"{ep_prefix}{ep.get('season')} E{ep.get('number')} • {ep.get('title') or ''}"
                              if episode else str(title.get("year") or "")})
    return {"ok": True, "kind": "trakt", "items": items}


def _fetch_lastfm(query: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, bcp47 = _normalize_lang(lang)
    artist = query.strip()
    if not artist:
        raise ValueError("Informe o nome de um artista.")
    key = os.environ.get("LASTFM_API_KEY", "").strip()
    if not key:
        raise ValueError("Configure LASTFM_API_KEY para consultar o Last.fm.")
    params = urlencode({"method": "artist.getsimilar", "artist": artist, "limit": 12,
                        "api_key": key, "format": "json"})
    try:
        result = _http_json("https://ws.audioscrobbler.com/2.0/?" + params, lang=bcp47)
    except (OSError, HTTPException, ValueError):
        # URLs in transport errors may contain the API key.
        raise ValueError("Falha na consulta ao Last.fm.") from None
    similar = result.get("similarartists") if isinstance(result, dict) else None
    rows = similar.get("artist") if isinstance(similar, dict) else None
    if not isinstance(rows, list):
        raise ValueError("O Last.fm não retornou sugestões. Verifique o artista e a chave.")
    items = []
    seen = {artist.casefold()}
    for row in rows:
        if not isinstance(row, dict):
            continue
        name = _clean_tsv(row.get("name"), 100)
        if not name or name.casefold() in seen:
            continue
        seen.add(name.casefold())
        try:
            score = float(row.get("match"))
        except (ValueError, TypeError):
            score = -1
        items.append({"id": name, "title": name,
                      "subtitle": _s("similar_to", short).format(artist=artist),
                      "badge": f"{score:.0%}" if 0 <= score <= 1 else "",
                      "desc": _s("lastfm_desc", short).format(artist=artist),
                      "url": _safe_https_url(row.get("url"))})
        if len(items) == 12:
            break
    if not items:
        raise ValueError("Nenhum artista semelhante encontrado.")
    return {"ok": True, "kind": "lastfm", "query": artist, "items": items}


def _fetch_music_mix(query: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, bcp47 = _normalize_lang(lang)
    artist, _, current = query.partition("\t")
    artist = artist.strip()
    items, seen = [], set()
    if artist and current and os.getenv("LASTFM_API_KEY", "").strip():
        params = urlencode({"method": "track.getsimilar", "artist": artist, "track": current,
                            "limit": 12, "api_key": os.environ["LASTFM_API_KEY"], "format": "json"})
        try:
            result = _http_json("https://ws.audioscrobbler.com/2.0/?" + params, timeout=6, lang=bcp47)
            group = result.get("similartracks") if isinstance(result, dict) else None
            tracks = group.get("track") if isinstance(group, dict) else None
            for track in tracks if isinstance(tracks, list) else []:
                if isinstance(track, dict) and isinstance(track.get("artist"), dict):
                    items.append((track.get("name"), track["artist"].get("name"), "Last.fm"))
        except (OSError, HTTPException, ValueError):
            pass
    if len(items) < 6:
        try:
            for row in _fetch_deezer(artist or _DEEZER_DEFAULT.get(short, "rock brasil"), lang=bcp47)["items"]:
                items.append((row["title"], row["subtitle"], "Deezer"))
        except (OSError, HTTPException, ValueError):
            pass
    out = []
    seen.add((current.casefold(), artist.casefold()))
    for title, singer, source in items:
        title, singer = _clean_tsv(title, 90), _clean_tsv(singer, 90)
        key = title.casefold(), singer.casefold()
        if title and singer and key not in seen:
            seen.add(key)
            out.append({"title": title, "subtitle": singer, "badge": source})
    if not out:
        raise ValueError("Sem sugestões disponíveis")
    return {"ok": True, "kind": "mix", "items": out[:12]}


def _fetch_cinema(refresh: bool) -> dict[str, Any]:
    from iptv_fetch import load_saimo_destaques, load_user_entries
    items, seen = [], set()
    try:
        rows = load_saimo_destaques(refresh)
    except (OSError, ValueError):
        rows = []
    for row in rows:
        name = row["title"]
        if row["kind"] == "f" and name and name.casefold() not in seen:
            seen.add(name.casefold())
            items.append({"title": name, "subtitle": row["shelf"], "badge": row["year"],
                          "desc": "Destaque no catálogo de filmes • X abre a ficha do TMDB"})
        if len(items) == 24:
            break
    if len(items) < 24:
        try:
            for row in load_user_entries(refresh):
                name = row["name"]
                if not re.search(r"filme|cinema|movie|\bvod\b", row.get("group", ""), re.I) and not re.search(
                        r"\.(mp4|mkv|avi|mov|webm)(?:[?#]|$)", row["url"], re.I):
                    continue
                if name and name.casefold() not in seen:
                    items.append({"title": name, "subtitle": "Minhas listas", "badge": "IPTV",
                                  "desc": "Filme da sua lista • X abre a ficha do TMDB"})
                    seen.add(name.casefold())
                if len(items) == 24:
                    break
        except (OSError, ValueError):
            pass
    if not items:
        raise ValueError("Destaques indisponíveis")
    return {"ok": True, "kind": "cinema", "items": items}


def _fetch_deezer(query: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, bcp47 = _normalize_lang(lang)
    q = query.strip() or _DEEZER_DEFAULT.get(short, "rock brasil")
    data = _http_json(f"https://api.deezer.com/search/track?{urlencode({'q': q, 'limit': 12})}", lang=bcp47)
    rows = data.get("data") if isinstance(data, dict) else []
    items: list[dict[str, Any]] = []
    for row in rows if isinstance(rows, list) else []:
        if not isinstance(row, dict):
            continue
        artist = row.get("artist") if isinstance(row.get("artist"), dict) else {}
        album = row.get("album") if isinstance(row.get("album"), dict) else {}
        dur = int(row.get("duration") or 0)
        badge = f"{dur // 60}:{dur % 60:02d}" if dur > 0 else ""
        items.append({
            "id": str(row.get("id") or ""),
            "title": str(row.get("title") or "").strip()[:120],
            "subtitle": str(artist.get("name") or "").strip()[:100],
            "badge": badge,
            "desc": str(album.get("title") or "").strip()[:180],
            "image": _safe_https_url(album.get("cover_medium") or artist.get("picture_medium")),
            "previewUrl": _safe_https_url(row.get("preview")),
            "url": _safe_https_url(row.get("link")),
        })
    return {"ok": True, "kind": "deezer", "query": q, "items": items}


def _fetch_tvmaze(query: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, _ = _normalize_lang(lang)
    q = query.strip() or "dark"
    data = _http_json(f"https://api.tvmaze.com/search/shows?{urlencode({'q': q})}")
    items: list[dict[str, Any]] = []
    for row in (data if isinstance(data, list) else [])[:12]:
        show = row.get("show") if isinstance(row, dict) and isinstance(row.get("show"), dict) else None
        if not show:
            continue
        rating_obj = show.get("rating") if isinstance(show.get("rating"), dict) else {}
        rating = rating_obj.get("average")
        genres = ", ".join(str(g) for g in (show.get("genres") or [])[:3])
        premiered = str(show.get("premiered") or "")[:4]
        status = str(show.get("status") or "")
        sub_parts = [p for p in (genres, premiered, status) if p]
        img_obj = show.get("image") if isinstance(show.get("image"), dict) else {}
        items.append({
            "id": str(show.get("id") or ""),
            "title": str(show.get("name") or "").strip()[:120],
            "subtitle": " · ".join(sub_parts)[:120],
            "badge": f"★ {rating:.1f}" if isinstance(rating, (int, float)) else status[:16],
            "desc": _strip_html(show.get("summary"), 360) or _s("no_synopsis", short),
            "image": _safe_https_url(img_obj.get("medium") or img_obj.get("original")),
            "url": _safe_https_url(show.get("url")),
        })
    return {"ok": True, "kind": "tvmaze", "query": q, "items": items}


def _fetch_anilist(query: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, _ = _normalize_lang(lang)
    q = query.strip()
    if q:
        gql = """query ($search: String) {
          Page(perPage: 12) {
            media(type: ANIME, search: $search, sort: POPULARITY_DESC) {
              id title { romaji english } averageScore episodes seasonYear format
              genres description(asHtml: false) coverImage { large medium } siteUrl
            }
          }
        }"""
        variables: dict[str, Any] = {"search": q}
    else:
        gql = """query {
          Page(perPage: 12) {
            media(type: ANIME, sort: TRENDING_DESC) {
              id title { romaji english } averageScore episodes seasonYear format
              genres description(asHtml: false) coverImage { large medium } siteUrl
            }
          }
        }"""
        variables = {}
    data = _http_json("https://graphql.anilist.co", payload={"query": gql, "variables": variables})
    media = ((((data or {}).get("data") or {}).get("Page") or {}).get("media")) or []
    items: list[dict[str, Any]] = []
    for m in media if isinstance(media, list) else []:
        if not isinstance(m, dict):
            continue
        t_obj = m.get("title") if isinstance(m.get("title"), dict) else {}
        title = str(t_obj.get("english") or t_obj.get("romaji") or "").strip()
        genres = ", ".join(str(g) for g in (m.get("genres") or [])[:2])
        eps = m.get("episodes")
        yr = m.get("seasonYear")
        score = m.get("averageScore")
        sub_parts = [p for p in (genres, f"{eps} ep" if eps else "", str(yr) if yr else "") if p]
        cov = m.get("coverImage") if isinstance(m.get("coverImage"), dict) else {}
        items.append({
            "id": str(m.get("id") or ""),
            "title": title[:120],
            "subtitle": " · ".join(sub_parts)[:120],
            "badge": f"{score}%" if isinstance(score, (int, float)) else str(m.get("format") or ""),
            "desc": _strip_html(m.get("description"), 360) or _s("no_synopsis", short),
            "image": _safe_https_url(cov.get("medium") or cov.get("large")),
            "url": _safe_https_url(m.get("siteUrl")),
        })
    return {"ok": True, "kind": "anilist", "query": q, "items": items}


def _fetch_openf1(year: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, _ = _normalize_lang(lang)
    yr_str = year.strip()
    if not re.fullmatch(r"\d{4}", yr_str):
        yr_str = str(datetime.now(timezone.utc).year)
    rows = _http_json(f"https://api.openf1.org/v1/sessions?{urlencode({'session_name': 'Race', 'year': yr_str})}")
    if not isinstance(rows, list) or not rows:
        fallback_yr = str(int(yr_str) - 1)
        rows = _http_json(f"https://api.openf1.org/v1/sessions?{urlencode({'session_name': 'Race', 'year': fallback_yr})}")
        yr_str = fallback_yr
    items: list[dict[str, Any]] = []
    for row in reversed(rows if isinstance(rows, list) else []):
        if not isinstance(row, dict):
            continue
        circuit = str(row.get("circuit_short_name") or row.get("location") or "Circuit").strip()
        country = str(row.get("country_name") or "").strip()
        date_raw = str(row.get("date_start") or "")[:10]
        loc = str(row.get("location") or "").strip()
        items.append({
            "id": str(row.get("session_key") or ""),
            "title": f"GP {country or circuit}"[:120],
            "subtitle": " · ".join(p for p in (circuit, loc) if p)[:120],
            "badge": date_raw,
            "desc": _s("f1_desc", short).format(yr=yr_str, circuit=circuit, place=country or loc, date=date_raw),
            "image": "",
            "url": "",
        })
        if len(items) >= 16:
            break
    return {"ok": True, "kind": "openf1", "query": yr_str, "items": items}


def _fetch_games(kind: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, _ = _normalize_lang(lang)
    free_lbl = _s("free_badge", short)
    mode = "giveaways" if kind.strip().lower() == "giveaways" else "free"
    items: list[dict[str, Any]] = []
    if mode == "giveaways":
        rows = _http_json("https://www.gamerpower.com/api/giveaways?sort-by=popularity")
        for row in (rows if isinstance(rows, list) else [])[:16]:
            if not isinstance(row, dict):
                continue
            worth = str(row.get("worth") or free_lbl)
            plat = str(row.get("platforms") or "")
            items.append({
                "id": str(row.get("id") or ""),
                "title": str(row.get("title") or "").strip()[:120],
                "subtitle": plat[:100],
                "badge": free_lbl if worth in ("N/A", "") else f"{worth} → 0",
                "desc": _strip_html(row.get("description"), 320),
                "image": _safe_https_url(row.get("thumbnail") or row.get("image")),
                "url": _safe_https_url(row.get("open_giveaway_url") or row.get("gamerpower_url")),
            })
    else:
        rows = _http_json("https://www.freetogame.com/api/games?platform=all&sort-by=popularity")
        for row in (rows if isinstance(rows, list) else [])[:16]:
            if not isinstance(row, dict):
                continue
            genre = str(row.get("genre") or "")
            plat = str(row.get("platform") or "")
            items.append({
                "id": str(row.get("id") or ""),
                "title": str(row.get("title") or "").strip()[:120],
                "subtitle": " · ".join(p for p in (genre, plat) if p)[:100],
                "badge": free_lbl,
                "desc": _strip_html(row.get("short_description"), 320),
                "image": _safe_https_url(row.get("thumbnail")),
                "url": _safe_https_url(row.get("game_url")),
            })
    return {"ok": True, "kind": "games", "query": mode, "items": items}


def _fetch_wiki(query: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, bcp47 = _normalize_lang(lang)
    q = query.strip()
    items: list[dict[str, Any]] = []
    if q:
        slug = q.replace(" ", "_")
        data = _http_json(
            f"https://{short}.wikipedia.org/api/rest_v1/page/summary/{urlencode({'x': slug})[2:]}",
            lang=bcp47,
        )
        if isinstance(data, dict) and data.get("title"):
            thumb = (data.get("thumbnail") or {}).get("source") if isinstance(data.get("thumbnail"), dict) else ""
            urls = (data.get("content_urls") or {}).get("desktop") if isinstance(data.get("content_urls"), dict) else {}
            items.append({
                "id": str(data.get("pageid") or q),
                "title": str(data.get("title") or q)[:120],
                "subtitle": str(data.get("description") or _s("wiki_label", short))[:120],
                "badge": f"WIKI {short.upper()}",
                "desc": _strip_html(data.get("extract"), 520),
                "image": _safe_https_url(thumb),
                "url": _safe_https_url((urls or {}).get("page")),
            })
    else:
        now = datetime.now(timezone.utc)
        date_lbl = f"{now.day:02d}/{now.month:02d}"
        today_lbl = _s("today_hist", short)
        events: list[dict[str, Any]] = []
        try:
            wm_url = f"https://api.wikimedia.org/feed/v1/wikipedia/{short}/onthisday/events/{now.month:02d}/{now.day:02d}"
            wm_data = _http_json(wm_url, lang=bcp47)
            raw_events = (wm_data or {}).get("events") if isinstance(wm_data, dict) else []
            for idx, ev in enumerate((raw_events if isinstance(raw_events, list) else [])[:14]):
                if not isinstance(ev, dict):
                    continue
                yr = str(ev.get("year") or "")
                txt = _strip_html(ev.get("text"), 320)
                pages = ev.get("pages") if isinstance(ev.get("pages"), list) else []
                first_page = pages[0] if pages and isinstance(pages[0], dict) else {}
                urls = (first_page.get("content_urls") or {}).get("desktop") if isinstance(first_page.get("content_urls"), dict) else {}
                thumb = (first_page.get("thumbnail") or {}).get("source") if isinstance(first_page.get("thumbnail"), dict) else ""
                events.append({
                    "id": f"{short}-{date_lbl}-{yr}-{idx}",
                    "title": f"{yr} — {txt[:70]}" if len(txt) > 70 else f"{yr} — {txt}",
                    "subtitle": f"{today_lbl} · {date_lbl}",
                    "badge": yr,
                    "desc": txt,
                    "image": _safe_https_url(thumb),
                    "url": _safe_https_url((urls or {}).get("page")),
                })
        except (OSError, HTTPException, ValueError, json.JSONDecodeError):
            events = []
        if events:
            items.extend(events)
        else:
            data = _http_json("https://history.muffinlabs.com/date", lang=bcp47)
            date_lbl = str((data or {}).get("date") or _s("today", short))
            raw_fb = (((data or {}).get("data") or {}).get("Events")) or []
            for idx, ev in enumerate((raw_fb if isinstance(raw_fb, list) else [])[:14]):
                if not isinstance(ev, dict):
                    continue
                yr = str(ev.get("year") or "")
                txt = _strip_html(ev.get("text"), 320)
                links = ev.get("links") if isinstance(ev.get("links"), list) else []
                first_link = links[0].get("link") if links and isinstance(links[0], dict) else ""
                items.append({
                    "id": f"{date_lbl}-{yr}-{idx}",
                    "title": f"{yr} — {txt[:70]}" if len(txt) > 70 else f"{yr} — {txt}",
                    "subtitle": f"{today_lbl} · {date_lbl}",
                    "badge": yr,
                    "desc": txt,
                    "image": "",
                    "url": _safe_https_url(first_link),
                })
    return {"ok": True, "kind": "wiki", "query": q, "items": items}


def _fetch_currency(base: str, lang: str = "pt-BR") -> dict[str, Any]:
    short, _ = _normalize_lang(lang)
    code = base.strip().upper()
    if not re.fullmatch(r"[A-Z]{3}", code):
        code = "USD"
    wanted = ["BRL", "EUR", "USD", "GBP", "CAD", "JPY", "ARS"]
    targets = [t for t in wanted if t != code]
    names = _CURRENCY_NAMES.get(short, _CURRENCY_NAMES["pt"])
    rates: dict[str, float] = {}
    ref_date = ""
    source_api = "frankfurter"
    try:
        data = _http_json(f"https://api.frankfurter.app/latest?from={code}&to={','.join(t for t in targets if t != 'ARS')}")
        if isinstance(data, dict) and isinstance(data.get("rates"), dict):
            ref_date = str(data.get("date") or "")
            for k, v in data["rates"].items():
                if isinstance(v, (int, float)):
                    rates[str(k).upper()] = float(v)
    except (OSError, HTTPException, ValueError, json.JSONDecodeError):
        source_api = "currency-api"

    if not rates or "ARS" not in rates:
        try:
            low = code.lower()
            cdn = _http_json(f"https://cdn.jsdelivr.net/npm/@fawazahmed0/currency-api@latest/v1/currencies/{low}.json")
            table = cdn.get(low) if isinstance(cdn, dict) else None
            if isinstance(table, dict):
                if not ref_date:
                    ref_date = str(cdn.get("date") or "")
                for t in targets:
                    if t not in rates and isinstance(table.get(t.lower()), (int, float)):
                        rates[t] = float(table[t.lower()])
        except (OSError, HTTPException, ValueError, json.JSONDecodeError):
            pass

    if not rates:
        raise ValueError("Nenhuma cotação disponível no momento")

    items: list[dict[str, Any]] = []
    for t in targets:
        if t not in rates:
            continue
        val = rates[t]
        formatted = f"{val:.2f}" if val >= 10 else f"{val:.4f}"
        items.append({
            "id": f"{code}-{t}",
            "title": f"1 {code} → {formatted} {t}",
            "subtitle": names.get(t, t),
            "badge": ref_date or source_api.upper(),
            "desc": _s("rate_desc", short).format(api=source_api, date=ref_date or _s("today", short).lower()),
            "rate": val,
            "code": t,
            "image": "",
            "url": "",
        })
    return {"ok": True, "kind": "currency", "query": code, "date": ref_date, "rates": rates, "items": items}


def run_query(kind: str, query: str = "", refresh: bool = False, tsv_path: str = "",
              lang: str = "pt-BR") -> tuple[int, dict[str, Any]]:
    _, bcp47 = _normalize_lang(lang)
    if kind == "trakt":
        # Personal history must never enter the shared offline cache.
        try:
            result = _fetch_trakt(lang=bcp47)
            if tsv_path:
                _write_tsv(Path(tsv_path), kind, "online", result["items"])
            return 0, result
        except (ValueError, OSError, HTTPException):
            return 1, {"ok": False, "kind": kind, "error": "Falha ao consultar Trakt.", "items": []}
    k = kind.strip().lower()
    fetchers = {
        "deezer": lambda q: _fetch_deezer(q, lang=bcp47),
        "mix": lambda q: _fetch_music_mix(q, lang=bcp47),
        "cinema": lambda _: _fetch_cinema(refresh),
        "lastfm": lambda q: _fetch_lastfm(q, lang=bcp47),
        "tmdb": lambda q: _fetch_tmdb(q, lang=bcp47),
        "tvmaze": lambda q: _fetch_tvmaze(q, lang=bcp47),
        "anilist": lambda q: _fetch_anilist(q, lang=bcp47),
        "openf1": lambda q: _fetch_openf1(q, lang=bcp47),
        "games": lambda q: _fetch_games(q, lang=bcp47),
        "wiki": lambda q: _fetch_wiki(q, lang=bcp47),
        "currency": lambda q: _fetch_currency(q, lang=bcp47),
    }
    if k not in fetchers:
        raise ValueError(f"Serviço desconhecido: {k}")

    cpath = _cache_path(k, query, bcp47)
    cached = _read_cache(cpath)
    if cached and not refresh:
        out = dict(cached)
        out["source"] = "cache"
        out["offlineFallback"] = False
        if tsv_path:
            _write_tsv(Path(tsv_path), k, "cache", out.get("items") or [])
        return 0, out

    try:
        fresh = fetchers[k](query)
        _write_cache(cpath, fresh)
        fresh["source"] = "online"
        fresh["offlineFallback"] = False
        if tsv_path:
            _write_tsv(Path(tsv_path), k, "online", fresh.get("items") or [])
        return 0, fresh
    except (OSError, HTTPException, ValueError, json.JSONDecodeError) as exc:
        if cached:
            out = dict(cached)
            out["source"] = "cache"
            out["offlineFallback"] = True
            if tsv_path:
                _write_tsv(Path(tsv_path), k, "cache", out.get("items") or [])
            print(f"Sem conexão; exibindo cache ({exc})", file=sys.stderr)
            return 2, out
        return 1, {"ok": False, "kind": k, "error": str(exc), "items": []}


def banner_query(kind: str, query: str, lang: str, path: Path) -> int:
    """Only public Explorar tabs can publish to the shared home banner."""
    ttl = {"deezer": 3600, "lastfm": 21600, "tvmaze": 21600, "anilist": 3600,
           "openf1": 21600, "games": 1800, "wiki": 21600, "currency": 3600}
    if kind not in ttl or (kind == "lastfm" and not query.strip()):
        return 1
    now = time.time()
    cached = _read_cache(_cache_path(kind, query, lang)) or {}
    stamp = cached.get("cachedAt")
    valid = isinstance(stamp, (int, float)) and 0 <= now - stamp < ttl[kind]
    if valid and kind == "wiki":
        valid = time.localtime(stamp)[:3] == time.localtime(now)[:3]
    code, result = run_query(kind, query, refresh=not valid or not cached.get("items"), lang=lang)
    items = [item for item in (result.get("items") or [])[:24]
             if isinstance(item, dict) and _clean_tsv(item.get("title"), 100)]
    if not items or code not in (0, 2):
        return 1
    if kind == "openf1":
        today = datetime.now(timezone.utc).date().isoformat()
        upcoming = [it for it in items if str(it.get("badge") or "") >= today]
        item = min(upcoming, key=lambda it: it["badge"]) if upcoming else items[0]
    elif kind == "currency":
        item = items[0]
    else:
        item = items[int(now // 300) % len(items)]
    title = _clean_tsv(item["title"], 64)
    subtitle = _clean_tsv(item.get("subtitle"), 54)
    badge = _clean_tsv(item.get("badge"), 22)
    if kind == "wiki":
        badge = ""
    details = " · ".join(s for s in (badge, subtitle) if s)
    if not details:
        details = _clean_tsv(item.get("desc"), 52)
    def fit(value, limit):
        return value.encode("utf-8")[:limit].decode("utf-8", "ignore")
    line = f"{kind}\t{fit(title, 220)}\t{fit(details, 136)}\n"
    _atomic_write(path, line.encode("utf-8"))
    return code


def main() -> int:
    parser = argparse.ArgumentParser(description="KPlayer Awesome-APIs worker")
    parser.add_argument("kind", choices=["deezer", "tvmaze", "anilist", "openf1", "games", "wiki", "currency", "lastfm", "tmdb", "trakt", "mix", "cinema"])
    parser.add_argument("--query", default="")
    parser.add_argument("--lang", default="pt-BR")
    parser.add_argument("--refresh", action="store_true")
    parser.add_argument("--tsv", default="")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--banner", action="store_true")
    args = parser.parse_args()

    try:
        if args.banner:
            return banner_query(args.kind, args.query, args.lang, CACHE_DIR / "banner.tsv")
        code, result = run_query(args.kind, args.query, refresh=args.refresh, tsv_path=args.tsv, lang=args.lang)
    except ValueError as exc:
        print(str(exc), file=sys.stderr)
        return 1

    if args.json or not args.tsv:
        sys.stdout.write(json.dumps(result, ensure_ascii=False) + "\n")
    required = {"lastfm": ("LASTFM_API_KEY",), "tmdb": ("TMDB_API_KEY",),
                "trakt": ("TRAKT_CLIENT_ID", "TRAKT_ACCESS_TOKEN")}
    if code == 1 and any(not os.getenv(k, "").strip() for k in required.get(args.kind, ())):
        return 3
    return code


if __name__ == "__main__":
    raise SystemExit(main())
