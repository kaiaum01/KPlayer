"""Private R36S preview. Messages travel on a local socket, never in argv."""
import html
import json
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import stat
import sys
import tempfile
import textwrap
import urllib.error
import urllib.parse
import urllib.request

ORIGIN = "https://kplayer-ia-dev.kaiolegal0.workers.dev/ai/"


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def credential():
    from youtube_fetch import session_file
    return session_file().parent / "kplayer-ai-device"


def load_code():
    path = credential()
    if not path.exists():
        return ""
    info = path.lstat()
    if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or info.st_mode & 0o077:
        raise ValueError("Unsafe device file")
    code = path.read_text(encoding="ascii").strip()
    return code if re.fullmatch("[a-f0-9]{20}", code) else ""


def request(route, body, code, content_type="application/json"):
    if not code and route != "trial":
        raise ValueError("Pairing required")
    req = urllib.request.Request(ORIGIN + route, data=body, headers={
        "Content-Type": content_type, "User-Agent": "KPlayer/3.2.4 (R36S)"
    })
    if code:
        req.add_unredirected_header("Authorization", "Bearer " + code)
    with urllib.request.build_opener(NoRedirect).open(req, timeout=50 if route in ("chat", "trial") else 15) as response:
        return json.loads(response.read(32768))


def pair(code):
    if not re.fullmatch("[a-f0-9]{20}", code) or request("pair", b"{}", code).get("paired") is not True:
        return "PAIR"
    path = credential()
    with tempfile.NamedTemporaryFile(mode="w", dir=path.parent, delete=False) as tmp:
        tmp.write(code)
    os.replace(tmp.name, path)
    return "OK"


def fetch_results(url):
    # Only contact fixed search providers. Never fetch links from search results.
    req = urllib.request.Request(url, headers={"User-Agent": "KPlayer/3.2.4 (+https://github.com/kaiaum01/KPlayer)",
                                              "Accept-Language": "pt-BR"})
    with urllib.request.build_opener(NoRedirect).open(req, timeout=6) as response:
        raw = response.read(512000)
    if b"<!ENTITY" in raw or b"<!DOCTYPE" in raw:
        return []
    def plain(text):
        return " ".join(html.unescape(re.sub(r"<[^>]*>", " ", text)).split())
    if url.startswith("https://pt.wikipedia.org/"):
        return [{"title": item["title"][:115], "text": plain(item["snippet"])[:310],
                 "url": "https://pt.wikipedia.org/?curid=" + str(int(item["pageid"]))}
                for item in json.loads(raw)["query"]["search"][:3]]
    items = []
    for item in ET.fromstring(raw).findall("./channel/item"):
        link = item.findtext("link") or ""
        title = plain(item.findtext("title") or "")[:115]
        if not title or not re.match(r"^https://[a-z0-9.-]+/", link, re.I) or len(link) > 1500:
            continue
        description = plain(item.findtext("description") or title)
        items.append({"title": title, "url": link,
                      "text": ((item.findtext("pubDate") or "") + " " + description)[:310]})
        if len(items) == 3:
            break
    return items


def web_search(question):
    keywords = re.sub(r"^(pesquis[ae]|busque|procure|qual [ée]|quem [ée]|o que [ée])\s+", "", question, flags=re.I)
    q = urllib.parse.quote(keywords.rstrip("?! .")[:180], safe="")
    news = re.search("hoje|agora|recente|últim|ultim|not[ií]cia|atual|ontem|semana|placar", question, re.I)
    period = "1d" if re.search("hoje|agora", question, re.I) else "7d"
    urls = ["https://www.bing.com/search?format=rss&setlang=pt-BR&cc=br&q=" + q,
            "https://news.google.com/rss/search?hl=pt-BR&gl=BR&ceid=BR:pt-419&q=" + q + "+when:" + period if news else
            "https://pt.wikipedia.org/w/api.php?action=query&list=search&format=json&srlimit=3&srsearch=" + q]
    def safe_fetch(url):
        try:
            return fetch_results(url)
        except (OSError, ValueError, KeyError, TypeError, ET.ParseError, AttributeError):
            return []
    with ThreadPoolExecutor(max_workers=2) as pool:
        web, extra = pool.map(safe_fetch, urls)
    if news and extra:
        return extra[:3]
    return list({s["url"]: s for s in extra[:2 if news else 1] + web + extra}.values())[:3]


def run(lines):
    if not lines:
        return "ERROR"
    if lines[0] == "pair" and len(lines) == 2:
        return pair(lines[1])
    code = load_code()
    if lines[0] == "status":
        return "OK" if code else "TRIAL"
    if lines[0] != "chat" or len(lines) not in (2, 4, 6, 8, 10):
        return "ERROR"
    messages = [{"role": "assistant" if i % 2 else "user", "content": value}
                for i, value in enumerate(lines[1:])]
    result = request("chat" if code else "trial", json.dumps({
        "messages": messages if code else messages[-5:], "sources": web_search(lines[-1])
    }, ensure_ascii=False).encode(), code)
    clean = " ".join(result["answer"].split())[:2100]
    for i, source in enumerate(result.get("sources", [])[:3], 1):
        host = urllib.parse.urlsplit(source["url"]).hostname or ""
        title = " ".join(source["title"].split())[:72]
        clean += " [%d] %s - %s" % (i, host[:48], title)
    clean = clean[:2500]
    return "TEXT\n" + "\n".join(textwrap.wrap(clean, 50)) if clean else "ERROR"


if __name__ == "__main__":
    try:
        result = run(sys.stdin.buffer.read(65536).decode("utf-8").splitlines())
    except urllib.error.HTTPError as err:
        result = {401: "PAIR", 429: "LIMIT"}.get(err.code, "ERROR")
        if err.code == 429 and b'"daily":true' in err.read(256):
            result = "DAILY"
    except (ValueError, OSError, KeyError, TypeError, AttributeError):
        result = "ERROR"
    sys.stdout.buffer.write(result.encode("utf-8"))
