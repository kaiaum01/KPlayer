"""Google TV device authorization and read-only YouTube library for K Player."""
import hashlib
import json
import os
from pathlib import Path
import re
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request

DEVICE = "https://oauth2.googleapis.com/device/code"
TOKEN = "https://oauth2.googleapis.com/token"
# Set only to a trusted deployment at build time. Never accept a relay from a QR or playlist.
SHARED_ORIGIN = "https://kplayer-youtube.kaiolegal0.workers.dev"
DATA = "https://www.googleapis.com/youtube/v3/"
SCOPE = "https://www.googleapis.com/auth/youtube.readonly"


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


class AccountError(Exception):
    def __init__(self, code):
        self.code = code


def request(url, form=None, bearer=None):
    body = urllib.parse.urlencode(form).encode("ascii") if form else None
    req = urllib.request.Request(url, data=body)
    req.add_header("User-Agent", "KPlayer/3.2.3 (+https://github.com/kaiaum01/KPlayer)")
    if bearer:
        req.add_unredirected_header("Authorization", "Bearer " + bearer)
    try:
        with urllib.request.build_opener(NoRedirect).open(req, timeout=15) as response:
            return json.loads(response.read(2 * 1024 * 1024))
    except urllib.error.HTTPError as exc:
        if url in (DEVICE, TOKEN) and exc.code in (400, 401, 403, 428, 429):
            return json.loads(exc.read(32768))
        raise


def client_config(folder):
    for path in (folder / "client.json", Path("youtube-client.json")):
        if path.is_file() and not path.is_symlink():
            try:
                config = json.loads(path.read_text(encoding="utf-8-sig"))
                settings = config.get("installed", config)
                cid, secret = settings["client_id"], settings["client_secret"]
                if not isinstance(cid, str) or not isinstance(secret, str):
                    raise ValueError()
                cid, secret = cid.strip(), secret.strip()
                if cid.startswith("GOCSPX-") and secret.endswith(".apps.googleusercontent.com"):
                    cid, secret = secret, cid
                if not cid.endswith(".apps.googleusercontent.com") or not secret:
                    raise ValueError()
                return {"client_id": cid, "client_secret": secret}
            except (AttributeError, ValueError, TypeError, KeyError):
                raise AccountError(8)
    if re.fullmatch(r"https://[A-Za-z0-9.-]+(?::[0-9]{1,5})?", SHARED_ORIGIN):
        return {}
    raise AccountError(3)


def activation(url, code, lifetime):
    from wifi_transfer import encode_qr_matrix
    url = str(url or "").strip()
    code = str(code or "").strip()
    parsed = urllib.parse.urlsplit(url)
    if (parsed.scheme != "https" or parsed.netloc.lower() not in
            {"google.com", "www.google.com", "accounts.google.com",
             "youtube.com", "www.youtube.com", "m.youtube.com", "yt.be"}
            or not re.fullmatch(r"[!-~]{1,240}", url) or not re.fullmatch(r"[ -~]{1,30}", code)):
        raise AccountError(8)
    rows = encode_qr_matrix(url)
    tmp = Path(".youtube-code.tmp")
    tmp.write_text("\n".join([code, url, str(lifetime), *rows]) + "\n", encoding="ascii")
    tmp.replace(".youtube-code")


class GoogleAccount:
    def __init__(self, folder):
        self.client = client_config(folder)
        self.device_url = DEVICE if self.client else SHARED_ORIGIN + "/device/code"
        self.token_url = TOKEN if self.client else SHARED_ORIGIN + "/token"
        key = hashlib.sha256(self.client.get("client_id", SHARED_ORIGIN).encode()).hexdigest()
        self.path = folder / ("google-" + key + ".json")

    def save(self, reply, refresh=None):
        token = {"access_token": reply["access_token"],
                 "refresh_token": reply.get("refresh_token") or refresh,
                 "expires": int(time.time()) + int(reply["expires_in"])}
        with tempfile.NamedTemporaryFile(mode="w", dir=self.path.parent, delete=False) as tmp:
            json.dump(token, tmp)
            tmp.flush()
            os.fsync(tmp.fileno())
            tmp_name = tmp.name
        try:
            os.chmod(tmp_name, 0o600)
        except OSError:
            pass
        os.replace(tmp_name, self.path)
        return token["access_token"]

    def login(self):
        form = {"scope": SCOPE}
        if self.client:
            form["client_id"] = self.client["client_id"]
        flow = request(self.device_url, form)
        if "error" in flow:
            raise AccountError(8)
        lifetime = int(flow["expires_in"])
        interval = max(5, int(flow.get("interval", 5)))
        deadline = time.monotonic() + lifetime
        verify_url = (flow.get("verification_url_complete") or flow.get("verification_uri_complete")
                      or flow.get("verification_url") or flow.get("verification_uri") or "")
        activation(verify_url, flow["user_code"], lifetime)
        while time.monotonic() + interval < deadline:
            time.sleep(interval)
            reply = request(self.token_url, dict(self.client, device_code=flow["device_code"],
                                        grant_type="urn:ietf:params:oauth:grant-type:device_code"))
            error = reply.get("error")
            if not error and reply.get("access_token"):
                self.save(reply)
                return 0
            if error == "slow_down":
                interval += 5
            elif error == "authorization_pending":
                continue
            elif error == "expired_token":
                break
            else:
                raise AccountError(6 if error == "access_denied" else 8)
        raise AccountError(5)

    def logout(self):
        if self.path.is_file():
            self.path.unlink()

    def access(self, renew=False):
        if not self.path.is_file():
            raise AccountError(4)
        try:
            token = json.loads(self.path.read_text(encoding="utf-8"))
            expires = token["expires"]
            access_token = token["access_token"]
        except (OSError, ValueError, KeyError, TypeError):
            self.logout()
            raise AccountError(4)
        if not renew and expires > time.time() + 60:
            return access_token
        refresh = token.get("refresh_token")
        if not refresh:
            self.logout()
            raise AccountError(4)
        reply = request(self.token_url, dict(self.client, grant_type="refresh_token", refresh_token=refresh))
        if reply.get("error") == "invalid_grant":
            self.logout()
            raise AccountError(4)
        if not reply.get("access_token"):
            raise AccountError(8)
        return self.save(reply, refresh)

    def items(self, resource, part="snippet", **params):
        # Native queues and catalog pages hold up to 96 items.
        rows = []
        while len(rows) < 96:
            query = dict(part=part, maxResults=min(50, 96-len(rows)), **params)
            url = DATA + resource + "?" + urllib.parse.urlencode(query)
            try:
                data = request(url, bearer=self.access())
            except urllib.error.HTTPError as exc:
                if exc.code != 401:
                    raise
                data = request(url, bearer=self.access(renew=True))
            items = data.get("items", [])
            rows.extend(items)
            token = data.get("nextPageToken")
            if not items or not token or token == params.get("pageToken"):
                break
            params["pageToken"] = token
        return rows[:96]

    @staticmethod
    def collection(item):
        info = item["snippet"]
        thumbs = info.get("thumbnails") or {}
        url = next((thumbs[k]["url"] for k in ("medium", "high", "default")
                    if thumbs.get(k, {}).get("url")), "")
        return {"id": info.get("resourceId", {}).get("channelId") or item.get("id"),
                "title": info["title"], "owner": info.get("channelTitle"),
                "itemCount": item.get("contentDetails", {}).get("itemCount"), "thumbnail": url}

    @staticmethod
    def track(item):
        snippet = item["snippet"]
        return {"id": snippet.get("resourceId", {}).get("videoId") or item["id"],
                "title": snippet["title"], "artist": snippet.get("videoOwnerChannelTitle") or snippet.get("channelTitle"),
                "channel_id": snippet.get("videoOwnerChannelId") or snippet.get("channelId")}

    def profile(self):
        try:
            channels = self.items("channels", mine="true")
            if channels:
                info = channels[0].get("snippet") or {}
                thumbs = info.get("thumbnails") or {}
                url = next((thumbs[k]["url"] for k in ("medium", "high", "default")
                            if thumbs.get(k, {}).get("url")), "")
                return {"name": str(info.get("title") or "Conta Google")[:80], "avatarUrl": str(url)[:1024]}
        except (urllib.error.HTTPError, OSError, ValueError, KeyError, TypeError):
            pass
        return {"name": "Conta Google", "avatarUrl": ""}

    def library(self):
        return {
            "likedTracks": [self.track(v) for v in self.items("videos", myRating="like")],
            "playlists": [self.collection(v) for v in self.items("playlists", part="snippet,contentDetails", mine="true")],
            "subscriptions": [self.collection(v) for v in self.items("subscriptions", mine="true", order="alphabetical")],
        }

    def playlist(self, ident):
        return [self.track(v) for v in self.items("playlistItems", playlistId=ident)
                if v.get("snippet", {}).get("resourceId", {}).get("videoId")]
