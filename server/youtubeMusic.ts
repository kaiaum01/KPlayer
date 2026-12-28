import type { Express, Request, Response } from 'express';
import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import QRCode from 'qrcode';

const GOOGLE_DEVICE_CODE_URL = 'https://oauth2.googleapis.com/device/code';
const GOOGLE_TOKEN_URL = 'https://oauth2.googleapis.com/token';
const GOOGLE_REVOKE_URL = 'https://oauth2.googleapis.com/revoke';
const GOOGLE_USERINFO_URL = 'https://www.googleapis.com/oauth2/v3/userinfo';
const YT_API_BASE = 'https://youtube.googleapis.com/youtube/v3';
const YT_OEMBED_URL = 'https://www.youtube.com/oembed';
const YT_RSS_BASE = 'https://www.youtube.com/feeds/videos.xml?channel_id=';

const PUBLIC_RSS_CHANNELS: Record<'music' | 'video', ReadonlyArray<string>> = {
  music: [
    'UCSJ4gkVC6NrvII8umztf0Ow', // Lofi Girl
    'UCOxqgCwgOqC2lMqC5PYz_Dg', // Chillhop Music
    'UC4eYXhJI4-7wSWc8UNRwD4A', // NPR Music (Tiny Desk)
    'UCffDXn7ycAzwL2LDlbyWOTw', // KondZilla
    'UCNUQK9mQoqi4yNXw2_Rj6SA', // GR6 Explode
    'UC2Qw1dzXDBAZPwS7zm37g8g', // COLORS
  ],
  video: [
    'UCKy1dAqELo0zrOtPkf0eTMw', // IGN
    'UCUTMBmYeeK1S-wZ6Jo9WbWg', // Flow Games
    'UClu474HMt895mVxZdlIHXEA', // Nerdologia
    'UCthbIFAxbXTTQEC7EcQvP1Q', // BBC News Brasil
  ],
};

const HOME_CACHE_TTL_MS = 10 * 60 * 1000;
const SEARCH_CACHE_TTL_MS = 5 * 60 * 1000;
const homeFeedCache = new Map<string, { ts: number; tracks: YtTrack[]; source: 'api' | 'rss' }>();
const searchCache = new Map<string, { ts: number; tracks: YtTrack[]; source: 'api' | 'public' }>();

const GOOGLE_SCOPES = 'https://www.googleapis.com/auth/youtube.readonly';

const VIDEO_ID_RE = /^[A-Za-z0-9_-]{11}$/;
const CHANNEL_ID_RE = /^UC[A-Za-z0-9_-]{20,28}$/;
const PLAYLIST_ID_RE = /^[A-Za-z0-9_-]{2,128}$/;
const FLOW_ID_RE = /^[a-f0-9]{48}$/;
const VALID_SB_CATEGORIES = new Set([
  'sponsor',
  'selfpromo',
  'interaction',
  'intro',
  'outro',
  'preview',
  'music_offtopic',
  'filler',
]);
const SB_CACHE_TTL_MS = 10 * 60 * 1000;
const sbCache = new Map<string, { ts: number; segments: Array<{ startMs: number; endMs: number; category: string }> }>();

const MAX_PENDING_FLOWS = 200;
const MAX_SESSIONS = 500;
const SESSION_COOKIE_NAME = 'kp_yt_session';
const SESSION_TTL_MS = 30 * 24 * 60 * 60 * 1000;
const SESSION_MAX_AGE_SEC = 30 * 24 * 60 * 60;
const SESSION_TOUCH_INTERVAL_MS = 24 * 60 * 60 * 1000;
const SESSION_DIR = path.join(process.cwd(), '.kplayer-sessions');
const SESSION_FILE = path.join(SESSION_DIR, 'yt-sessions.enc');
const DEFAULT_FLOW_TTL_SEC = 1800;

interface YtUserProfile {
  name: string;
  avatarUrl: string;
  channelTitle?: string;
}

interface PendingDeviceFlow {
  deviceCode: string;
  userCode: string;
  verificationUrl: string;
  intervalSec: number;
  expiresAtMs: number;
  lastPollAtMs: number;
}

interface YtSession {
  accessToken: string;
  refreshToken?: string;
  expiresAtMs: number;
  sessionExpiresAtMs: number;
  lastTouchedAtMs?: number;
  user: YtUserProfile;
}

interface YtTrack {
  id: string;
  title: string;
  artist: string;
  channelId?: string;
  thumbnail: string;
  duration?: string;
  isLive?: boolean;
  publishedAt?: string;
}

interface YtPlaylist {
  id: string;
  title: string;
  description: string;
  thumbnail: string;
  itemCount: number;
  owner?: string;
}

interface YtChannel {
  id: string;
  title: string;
  description: string;
  thumbnail: string;
}

const globalYtStore = globalThis as typeof globalThis & {
  __kpYtPendingFlows?: Map<string, PendingDeviceFlow>;
  __kpYtSessions?: Map<string, YtSession>;
  __kpYtSessionsLoaded?: boolean;
};

const pendingFlows = (globalYtStore.__kpYtPendingFlows ??= new Map());
const sessions = (globalYtStore.__kpYtSessions ??= new Map());

function cleanEnvValue(raw?: string): string {
  let value = (raw || '').trim();
  if (
    value.length >= 2 &&
    ((value.startsWith('"') && value.endsWith('"')) || (value.startsWith("'") && value.endsWith("'")))
  ) {
    value = value.slice(1, -1).trim();
  }
  return value;
}

function parseOAuthClientJson(raw: string): { clientId: string; clientSecret: string } | null {
  const cleaned = cleanEnvValue(raw);
  if (!cleaned.startsWith('{')) return null;
  try {
    const parsed = JSON.parse(cleaned) as {
      installed?: { client_id?: unknown; client_secret?: unknown };
      web?: { client_id?: unknown; client_secret?: unknown };
      client_id?: unknown;
      client_secret?: unknown;
    };
    const cfg =
      parsed.installed && typeof parsed.installed === 'object'
        ? parsed.installed
        : parsed.web && typeof parsed.web === 'object'
          ? parsed.web
          : parsed;
    const cid = typeof cfg.client_id === 'string' ? cleanEnvValue(cfg.client_id) : '';
    const secret = typeof cfg.client_secret === 'string' ? cleanEnvValue(cfg.client_secret) : '';
    if (cid && secret) {
      return { clientId: cid, clientSecret: secret };
    }
  } catch {
    // Ignore malformed env JSON
  }
  return null;
}

function readOAuthClient(): { clientId: string; clientSecret: string } {
  const rawId = process.env.GOOGLE_YOUTUBE_CLIENT_ID || '';
  const rawSecret = process.env.GOOGLE_YOUTUBE_CLIENT_SECRET || '';
  const rawJson = process.env.GOOGLE_YOUTUBE_CLIENT_JSON || '';

  const fromIdJson = parseOAuthClientJson(rawId);
  if (fromIdJson) return fromIdJson;

  const directId = cleanEnvValue(rawId);
  const directSecret = cleanEnvValue(rawSecret);
  if (directId && directSecret) {
    if (directId.startsWith('GOCSPX-') && directSecret.endsWith('.apps.googleusercontent.com')) {
      return { clientId: directSecret, clientSecret: directId };
    }
    return { clientId: directId, clientSecret: directSecret };
  }

  const fromJson = parseOAuthClientJson(rawJson);
  if (fromJson) return fromJson;

  return { clientId: directId, clientSecret: directSecret };
}

function getClientId(): string {
  return readOAuthClient().clientId;
}

function getClientSecret(): string {
  return readOAuthClient().clientSecret;
}

function getPublicApiKey(): string {
  return (process.env.YOUTUBE_API_KEY || '').trim();
}

function isOAuthConfigured(): boolean {
  const { clientId, clientSecret } = readOAuthClient();
  return Boolean(clientId && clientSecret);
}

function pruneMap<T>(map: Map<string, T>, isExpired: (v: T) => boolean, maxSize: number): void {
  for (const [k, v] of map.entries()) {
    if (isExpired(v)) map.delete(k);
  }
  while (map.size >= maxSize) {
    const oldest = map.keys().next().value;
    if (!oldest) break;
    map.delete(oldest);
  }
}

function deriveSessionDiskKey(): Buffer | null {
  const keyMaterial = cleanEnvValue(process.env.SESSION_SECRET) || getClientSecret();
  if (!keyMaterial) return null;
  return crypto.createHash('sha256').update(`kplayer-yt-session-v1:${keyMaterial}`).digest();
}

function loadSessionsFromDisk(): void {
  if (globalYtStore.__kpYtSessionsLoaded) return;
  globalYtStore.__kpYtSessionsLoaded = true;
  const key = deriveSessionDiskKey();
  if (!key || !fs.existsSync(SESSION_FILE)) return;
  try {
    const raw = fs.readFileSync(SESSION_FILE, 'utf8');
    const envelope = JSON.parse(raw) as { v?: number; iv?: string; tag?: string; data?: string };
    if (envelope.v !== 1 || !envelope.iv || !envelope.tag || !envelope.data) return;
    const decipher = crypto.createDecipheriv('aes-256-gcm', key, Buffer.from(envelope.iv, 'base64'));
    decipher.setAuthTag(Buffer.from(envelope.tag, 'base64'));
    const plaintext = Buffer.concat([
      decipher.update(Buffer.from(envelope.data, 'base64')),
      decipher.final(),
    ]).toString('utf8');
    const entries = JSON.parse(plaintext) as unknown;
    if (!Array.isArray(entries)) return;
    const now = Date.now();
    for (const entry of entries) {
      if (!Array.isArray(entry) || entry.length !== 2) continue;
      const [token, session] = entry as [unknown, unknown];
      if (typeof token !== 'string' || !/^[a-f0-9]{64}$/i.test(token)) continue;
      if (!session || typeof session !== 'object') continue;
      const s = session as Partial<YtSession>;
      if (typeof s.accessToken !== 'string' || !s.accessToken) continue;
      if (typeof s.sessionExpiresAtMs !== 'number' || s.sessionExpiresAtMs <= now) continue;
      if (!s.user || typeof s.user !== 'object' || typeof s.user.name !== 'string') continue;
      sessions.set(token, {
        accessToken: s.accessToken,
        refreshToken: typeof s.refreshToken === 'string' && s.refreshToken ? s.refreshToken : undefined,
        expiresAtMs: typeof s.expiresAtMs === 'number' ? s.expiresAtMs : 0,
        sessionExpiresAtMs: s.sessionExpiresAtMs,
        lastTouchedAtMs: typeof s.lastTouchedAtMs === 'number' ? s.lastTouchedAtMs : now,
        user: {
          name: String(s.user.name).slice(0, 80),
          avatarUrl:
            typeof s.user.avatarUrl === 'string' && /^https:\/\//i.test(s.user.avatarUrl)
              ? s.user.avatarUrl
              : '',
          channelTitle:
            typeof s.user.channelTitle === 'string' ? s.user.channelTitle.slice(0, 80) : undefined,
        },
      });
    }
    pruneMap(sessions, (s) => s.sessionExpiresAtMs <= now, MAX_SESSIONS);
  } catch {
    // Ignore unreadable or key-rotated session store; users can simply sign in again
  }
}

function persistSessions(): void {
  const key = deriveSessionDiskKey();
  if (!key) return;
  try {
    const now = Date.now();
    pruneMap(sessions, (s) => s.sessionExpiresAtMs <= now, MAX_SESSIONS);
    const plaintext = JSON.stringify(Array.from(sessions.entries()));
    const iv = crypto.randomBytes(12);
    const cipher = crypto.createCipheriv('aes-256-gcm', key, iv);
    const encrypted = Buffer.concat([cipher.update(plaintext, 'utf8'), cipher.final()]);
    const payload = JSON.stringify({
      v: 1,
      iv: iv.toString('base64'),
      tag: cipher.getAuthTag().toString('base64'),
      data: encrypted.toString('base64'),
    });
    fs.mkdirSync(SESSION_DIR, { recursive: true, mode: 0o700 });
    const tmpFile = `${SESSION_FILE}.tmp.${process.pid}.${Date.now()}`;
    const fd = fs.openSync(tmpFile, 'w', 0o600);
    try {
      fs.writeFileSync(fd, payload, 'utf8');
      fs.fsyncSync(fd);
    } finally {
      fs.closeSync(fd);
    }
    fs.renameSync(tmpFile, SESSION_FILE);
  } catch {
    // Non-fatal: keep in-memory session usable even if filesystem is read-only
  }
}

function isHttpsRequest(req: Request): boolean {
  const xfProto = String(req.headers['x-forwarded-proto'] || '').split(',')[0].trim().toLowerCase();
  if (xfProto === 'https' || req.secure) return true;
  const host = String(req.headers['x-forwarded-host'] || req.headers.host || '').split(',')[0].trim();
  return /\.run\.app(?::\d+)?$/i.test(host);
}

function setSessionCookie(req: Request, res: Response, token: string): void {
  const attrs = isHttpsRequest(req)
    ? `HttpOnly; Secure; SameSite=None; Partitioned; Path=/; Max-Age=${SESSION_MAX_AGE_SEC}`
    : `HttpOnly; SameSite=Lax; Path=/; Max-Age=${SESSION_MAX_AGE_SEC}`;
  res.append('Set-Cookie', `${SESSION_COOKIE_NAME}=${token}; ${attrs}`);
}

function clearSessionCookie(req: Request, res: Response): void {
  const attrs = isHttpsRequest(req)
    ? 'HttpOnly; Secure; SameSite=None; Partitioned; Path=/; Max-Age=0'
    : 'HttpOnly; SameSite=Lax; Path=/; Max-Age=0';
  res.append('Set-Cookie', `${SESSION_COOKIE_NAME}=; ${attrs}`);
}

function readCookieValue(req: Request, name: string): string | null {
  const raw = req.headers.cookie;
  if (!raw || typeof raw !== 'string') return null;
  for (const part of raw.split(';')) {
    const idx = part.indexOf('=');
    if (idx === -1) continue;
    const k = part.slice(0, idx).trim();
    if (k !== name) continue;
    const v = part.slice(idx + 1).trim();
    return /^[a-f0-9]{64}$/i.test(v) ? v : null;
  }
  return null;
}

function extractSessionAuth(req: Request): { token: string; source: 'bearer' | 'cookie' } | null {
  const header = req.headers.authorization;
  if (header && typeof header === 'string') {
    const match = header.match(/^Bearer\s+([a-f0-9]{64})$/i);
    if (match) return { token: match[1], source: 'bearer' };
  }
  const cookieToken = readCookieValue(req, SESSION_COOKIE_NAME);
  if (cookieToken) return { token: cookieToken, source: 'cookie' };
  return null;
}

function isCsrfSafeForCookieMutation(req: Request): boolean {
  if (req.headers['x-requested-with'] === 'KPlayer') return true;
  const origin = req.headers.origin;
  if (!origin || typeof origin !== 'string') return false;
  const expectedHost = String(req.headers['x-forwarded-host'] || req.headers.host || '')
    .split(',')[0]
    .trim()
    .toLowerCase();
  if (!expectedHost) return false;
  try {
    return new URL(origin).host.toLowerCase() === expectedHost;
  } catch {
    return false;
  }
}

function getSession(req: Request): { token: string; source: 'bearer' | 'cookie'; session: YtSession } | null {
  loadSessionsFromDisk();
  const extracted = extractSessionAuth(req);
  if (!extracted) return null;
  const session = sessions.get(extracted.token);
  if (!session) return null;
  const now = Date.now();
  if (session.sessionExpiresAtMs <= now) {
    sessions.delete(extracted.token);
    persistSessions();
    return null;
  }
  if (!session.lastTouchedAtMs || now - session.lastTouchedAtMs >= SESSION_TOUCH_INTERVAL_MS) {
    session.lastTouchedAtMs = now;
    session.sessionExpiresAtMs = now + SESSION_TTL_MS;
    persistSessions();
  }
  return { token: extracted.token, source: extracted.source, session };
}

function pickThumbnail(
  thumbs?: Record<string, { url?: string } | undefined>,
  fallbackVideoId?: string
): string {
  const raw =
    thumbs?.high?.url ||
    thumbs?.medium?.url ||
    thumbs?.standard?.url ||
    thumbs?.default?.url ||
    '';
  if (raw && /^https:\/\//i.test(raw)) return raw;
  if (fallbackVideoId && VIDEO_ID_RE.test(fallbackVideoId)) {
    return `https://i.ytimg.com/vi/${fallbackVideoId}/hqdefault.jpg`;
  }
  return '';
}

function formatIsoDuration(iso?: string): string | undefined {
  if (!iso || typeof iso !== 'string') return undefined;
  const m = iso.match(/^PT(?:(\d+)H)?(?:(\d+)M)?(?:(\d+)S)?$/);
  if (!m) return undefined;
  const h = Number(m[1] || 0);
  const min = Number(m[2] || 0);
  const sec = Number(m[3] || 0);
  if (h > 0) {
    return `${h}:${String(min).padStart(2, '0')}:${String(sec).padStart(2, '0')}`;
  }
  return `${min}:${String(sec).padStart(2, '0')}`;
}

async function ensureFreshAccessToken(
  session: YtSession
): Promise<{ token: string | null; revoked: boolean }> {
  if (session.expiresAtMs > Date.now() + 60_000) {
    return { token: session.accessToken, revoked: false };
  }
  if (!session.refreshToken) {
    return { token: null, revoked: true };
  }
  if (!isOAuthConfigured()) {
    return { token: null, revoked: false };
  }

  try {
    const resp = await fetch(GOOGLE_TOKEN_URL, {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: new URLSearchParams({
        client_id: getClientId(),
        client_secret: getClientSecret(),
        refresh_token: session.refreshToken,
        grant_type: 'refresh_token',
      }),
      signal: AbortSignal.timeout(10_000),
    });
    const data = (await resp.json().catch(() => ({}))) as {
      access_token?: string;
      expires_in?: number;
      refresh_token?: string;
      error?: string;
    };
    if (!resp.ok || !data.access_token) {
      const revoked = data.error === 'invalid_grant' || resp.status === 401;
      return { token: null, revoked };
    }
    session.accessToken = data.access_token;
    if (data.refresh_token) session.refreshToken = data.refresh_token;
    session.expiresAtMs = Date.now() + Number(data.expires_in || 3600) * 1000;
    session.sessionExpiresAtMs = Date.now() + SESSION_TTL_MS;
    session.lastTouchedAtMs = Date.now();
    persistSessions();
    return { token: session.accessToken, revoked: false };
  } catch {
    return { token: null, revoked: false };
  }
}

async function ytFetchJson(
  endpoint: string,
  params: Record<string, string>,
  req: Request,
  requireUserAuth = false,
  res?: Response,
  timeoutMs = 12_000
): Promise<{ status: number; data: Record<string, unknown> | null; error?: string }> {
  const url = new URL(`${YT_API_BASE}/${endpoint}`);
  for (const [k, v] of Object.entries(params)) {
    url.searchParams.set(k, v);
  }

  const headers: Record<string, string> = { Accept: 'application/json' };
  const auth = getSession(req);
  if (auth) {
    const refreshed = await ensureFreshAccessToken(auth.session);
    if (!refreshed.token) {
      if (refreshed.revoked) {
        sessions.delete(auth.token);
        persistSessions();
        if (res && auth.source === 'cookie') clearSessionCookie(req, res);
        return { status: 401, data: null, error: 'Sessão Google expirada. Conecte novamente via QR Code.' };
      }
      return {
        status: 503,
        data: null,
        error: 'Não foi possível renovar sua sessão Google agora. Tente novamente em instantes.',
      };
    }
    headers.Authorization = `Bearer ${refreshed.token}`;
  } else if (requireUserAuth) {
    return { status: 401, data: null, error: 'Conecte sua conta Google via QR Code para acessar sua biblioteca.' };
  } else {
    const key = getPublicApiKey();
    if (!key) {
      return {
        status: 503,
        data: null,
        error: 'Conecte sua conta Google via QR Code ou configure YOUTUBE_API_KEY no servidor para buscar.',
      };
    }
    url.searchParams.set('key', key);
  }

  try {
    const resp = await fetch(url.toString(), {
      headers,
      signal: AbortSignal.timeout(timeoutMs),
    });
    const json = (await resp.json().catch(() => null)) as Record<string, unknown> | null;
    if (!resp.ok) {
      const apiErr = (json?.error as { message?: string } | undefined)?.message;
      return {
        status: resp.status === 401 ? 401 : resp.status >= 400 && resp.status < 500 ? resp.status : 502,
        data: null,
        error: apiErr || `Erro na API do YouTube (HTTP ${resp.status}).`,
      };
    }
    return { status: 200, data: json ?? {} };
  } catch {
    return { status: 502, data: null, error: 'Falha de conexão com o YouTube.' };
  }
}

async function fetchGoogleUserProfile(accessToken: string): Promise<YtUserProfile> {
  let name = 'Conta Google';
  let avatarUrl = '';
  let channelTitle: string | undefined;

  try {
    const infoResp = await fetch(GOOGLE_USERINFO_URL, {
      headers: { Authorization: `Bearer ${accessToken}` },
      signal: AbortSignal.timeout(8_000),
    });
    if (infoResp.ok) {
      const info = (await infoResp.json()) as { name?: string; picture?: string };
      if (info.name) name = String(info.name).slice(0, 80);
      if (info.picture && /^https:\/\//i.test(info.picture)) avatarUrl = info.picture;
    }
  } catch {
    // Profile name falls back cleanly
  }

  try {
    const chUrl = new URL(`${YT_API_BASE}/channels`);
    chUrl.searchParams.set('part', 'snippet');
    chUrl.searchParams.set('mine', 'true');
    const chResp = await fetch(chUrl.toString(), {
      headers: { Authorization: `Bearer ${accessToken}` },
      signal: AbortSignal.timeout(8_000),
    });
    if (chResp.ok) {
      const chData = (await chResp.json()) as {
        items?: Array<{ snippet?: { title?: string; thumbnails?: Record<string, { url?: string }> } }>;
      };
      const ch = chData.items?.[0]?.snippet;
      if (ch?.title) {
        channelTitle = String(ch.title).slice(0, 80);
        if (name === 'Conta Google') name = channelTitle;
      }
      if (!avatarUrl && ch?.thumbnails) avatarUrl = pickThumbnail(ch.thumbnails);
    }
  } catch {
    // Channel lookup is optional
  }

  return { name, avatarUrl, channelTitle };
}

function mapVideoItem(raw: Record<string, unknown>): YtTrack | null {
  const rawId =
    typeof raw.id === 'string'
      ? raw.id
      : (raw.id as { videoId?: string } | undefined)?.videoId ||
        ((raw.snippet as { resourceId?: { videoId?: string } } | undefined)?.resourceId?.videoId ?? '');
  if (!VIDEO_ID_RE.test(rawId)) return null;

  const snippet = (raw.snippet ?? {}) as {
    title?: string;
    channelTitle?: string;
    channelId?: string;
    videoOwnerChannelTitle?: string;
    videoOwnerChannelId?: string;
    thumbnails?: Record<string, { url?: string }>;
    liveBroadcastContent?: string;
    publishedAt?: string;
  };
  const title = String(snippet.title || '').trim();
  if (!title || title === 'Deleted video' || title === 'Private video') return null;

  const contentDetails = (raw.contentDetails ?? {}) as { duration?: string };
  const rawChannelId = String(snippet.videoOwnerChannelId || snippet.channelId || '').trim();
  return {
    id: rawId,
    title,
    artist: String(snippet.videoOwnerChannelTitle || snippet.channelTitle || 'YouTube'),
    channelId: CHANNEL_ID_RE.test(rawChannelId) ? rawChannelId : undefined,
    thumbnail: pickThumbnail(snippet.thumbnails, rawId),
    duration: formatIsoDuration(contentDetails.duration),
    isLive: snippet.liveBroadcastContent === 'live',
    publishedAt: snippet.publishedAt,
  };
}

function decodeXmlEntities(raw: string): string {
  return raw
    .replace(/&amp;/g, '&')
    .replace(/&lt;/g, '<')
    .replace(/&gt;/g, '>')
    .replace(/&quot;/g, '"')
    .replace(/&#39;|&apos;/g, "'")
    .replace(/&#(\d+);/g, (_m, n) => {
      const code = Number(n);
      return Number.isFinite(code) && code > 0 && code < 0x110000 ? String.fromCodePoint(code) : '';
    });
}

function parseYouTubeRssEntries(xml: string, fallbackChannelId?: string): YtTrack[] {
  const out: YtTrack[] = [];
  const entries = xml.match(/<entry>[\s\S]*?<\/entry>/g) || [];
  for (const entry of entries) {
    const idMatch = entry.match(/<yt:videoId>([A-Za-z0-9_-]{11})<\/yt:videoId>/);
    if (!idMatch) continue;
    const id = idMatch[1];
    // Prefer standard horizontal videos/music over vertical shorts
    if (entry.includes(`/shorts/${id}`)) continue;

    const titleMatch = entry.match(/<title>([\s\S]*?)<\/title>/);
    const authorMatch = entry.match(/<author>\s*<name>([\s\S]*?)<\/name>/);
    const chIdMatch = entry.match(/<yt:channelId>(UC[A-Za-z0-9_-]{20,28})<\/yt:channelId>/);
    const pubMatch = entry.match(/<published>([\s\S]*?)<\/published>/);
    const thumbMatch = entry.match(/<media:thumbnail[^>]+url="(https:\/\/[^"]+)"/);

    const title = titleMatch ? decodeXmlEntities(titleMatch[1].trim()) : '';
    if (!title) continue;
    const artist = authorMatch ? decodeXmlEntities(authorMatch[1].trim()) : 'YouTube';
    const thumbnail = thumbMatch ? thumbMatch[1] : `https://i.ytimg.com/vi/${id}/hqdefault.jpg`;
    const channelId = chIdMatch?.[1] || fallbackChannelId;

    out.push({
      id,
      title: title.slice(0, 180),
      artist: artist.slice(0, 120),
      channelId: channelId && CHANNEL_ID_RE.test(channelId) ? channelId : undefined,
      thumbnail,
      publishedAt: pubMatch ? pubMatch[1].trim() : undefined,
    });
  }
  return out;
}

// Share only anonymous reads. Never keep a rejected or completed request in flight.
const pendingCatalog = new Map<string, Promise<YtTrack[]>>();
function sharedCatalog(key: string, load: () => Promise<YtTrack[]>): Promise<YtTrack[]> {
  const pending = pendingCatalog.get(key);
  if (pending) return pending;
  const result = load().finally(() => pendingCatalog.delete(key));
  pendingCatalog.set(key, result);
  return result;
}

async function fetchPublicRssHome(mode: 'music' | 'video'): Promise<YtTrack[]> {
  const channelIds = PUBLIC_RSS_CHANNELS[mode];
  const controller = new AbortController();
  const unique = new Set<string>();
  const timer = setTimeout(() => controller.abort(), 7000);
  let grace: ReturnType<typeof setTimeout> | undefined;
  const results = await Promise.allSettled(
    channelIds.map(async (cid) => {
      const resp = await fetch(`${YT_RSS_BASE}${cid}`, {
        headers: { 'User-Agent': 'KPlayer/3.2.4' },
        signal: controller.signal,
      });
      if (!resp.ok) return [] as YtTrack[];
      const xml = await resp.text();
      const entries = parseYouTubeRssEntries(xml, cid).slice(0, 6);
      for (const track of entries) unique.add(track.id);
      if (!grace && unique.size >= 12) {
        grace = setTimeout(() => controller.abort(), 450);
      }
      return entries;
    })
  );
  clearTimeout(timer);
  clearTimeout(grace);

  const seen = new Set<string>();
  const combined: YtTrack[] = [];
  for (const res of results) {
    if (res.status !== 'fulfilled') continue;
    for (const track of res.value) {
      if (seen.has(track.id)) continue;
      seen.add(track.id);
      combined.push(track);
    }
  }

  combined.sort((a, b) => (b.publishedAt || '').localeCompare(a.publishedAt || ''));
  return combined.slice(0, 24);
}

function extractYtInitialData(html: string): Record<string, unknown> | null {
  const marker = 'var ytInitialData = ';
  const startIdx = html.indexOf(marker);
  if (startIdx === -1) return null;
  const jsonStart = startIdx + marker.length;
  const endIdx = html.indexOf(';</script>', jsonStart);
  if (endIdx === -1) return null;
  const raw = html.slice(jsonStart, endIdx).trim();
  if (!raw.startsWith('{') || raw.length > 4_000_000) return null;
  try {
    return JSON.parse(raw) as Record<string, unknown>;
  } catch {
    return null;
  }
}

function readRunsText(node: unknown): string {
  if (!node || typeof node !== 'object') return '';
  const obj = node as { simpleText?: unknown; runs?: Array<{ text?: unknown }> };
  if (typeof obj.simpleText === 'string') return obj.simpleText.trim();
  if (Array.isArray(obj.runs)) {
    return obj.runs
      .map((r) => (typeof r?.text === 'string' ? r.text : ''))
      .join('')
      .trim();
  }
  return '';
}

async function fetchPublicYouTubeSearch(query: string): Promise<YtTrack[]> {
  const url = `https://www.youtube.com/results?search_query=${encodeURIComponent(query)}`;
  const resp = await fetch(url, {
    headers: {
      'User-Agent':
        'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36',
      'Accept-Language': 'pt-BR,pt;q=0.9,en;q=0.8',
    },
    signal: AbortSignal.timeout(10_000),
  });
  if (!resp.ok) return [];
  const html = await resp.text();
  if (html.length > 5_000_000) return [];
  const data = extractYtInitialData(html);
  if (!data) return [];

  const contents = (
    data as {
      contents?: {
        twoColumnSearchResultsRenderer?: {
          primaryContents?: {
            sectionListRenderer?: {
              contents?: Array<{
                itemSectionRenderer?: {
                  contents?: Array<{ videoRenderer?: Record<string, unknown> }>;
                };
              }>;
            };
          };
        };
      };
    }
  )?.contents?.twoColumnSearchResultsRenderer?.primaryContents?.sectionListRenderer?.contents;

  if (!Array.isArray(contents)) return [];

  const seen = new Set<string>();
  const tracks: YtTrack[] = [];
  for (const section of contents) {
    const items = section?.itemSectionRenderer?.contents;
    if (!Array.isArray(items)) continue;
    for (const item of items) {
      const v = item?.videoRenderer;
      if (!v) continue;
      const id = typeof v.videoId === 'string' ? v.videoId.trim() : '';
      if (!VIDEO_ID_RE.test(id) || seen.has(id)) continue;

      const navUrl = String(
        (
          v.navigationEndpoint as {
            commandMetadata?: { webCommandMetadata?: { url?: string } };
          } | undefined
        )?.commandMetadata?.webCommandMetadata?.url || ''
      );
      if (navUrl.includes('/shorts/')) continue;

      const title = readRunsText(v.title);
      if (!title) continue;
      const artist =
        readRunsText(v.ownerText) ||
        readRunsText(v.longBylineText) ||
        readRunsText(v.shortBylineText) ||
        'YouTube';
      const duration = readRunsText(v.lengthText) || undefined;
      const badges = Array.isArray(v.badges) ? v.badges : [];
      const isLive =
        !duration &&
        badges.some((b) => {
          const style = (b as { metadataBadgeRenderer?: { style?: string } })?.metadataBadgeRenderer?.style;
          return style === 'BADGE_STYLE_TYPE_LIVE_NOW';
        });

      const thumbs = (v.thumbnail as { thumbnails?: Array<{ url?: string }> } | undefined)?.thumbnails;
      const lastThumb = Array.isArray(thumbs) && thumbs.length > 0 ? thumbs[thumbs.length - 1]?.url : '';
      const thumbnail =
        lastThumb && /^https:\/\//i.test(lastThumb)
          ? lastThumb
          : `https://i.ytimg.com/vi/${id}/hqdefault.jpg`;

      const ownerRuns = (v.ownerText as { runs?: Array<{ navigationEndpoint?: { browseEndpoint?: { browseId?: string } } }> } | undefined)?.runs;
      const rawChannelId = String(ownerRuns?.[0]?.navigationEndpoint?.browseEndpoint?.browseId || '').trim();

      seen.add(id);
      tracks.push({
        id,
        title: title.slice(0, 180),
        artist: artist.slice(0, 120),
        channelId: CHANNEL_ID_RE.test(rawChannelId) ? rawChannelId : undefined,
        thumbnail,
        duration,
        isLive: isLive || undefined,
      });
      if (tracks.length >= 20) return tracks;
    }
  }
  return tracks;
}

export function registerYouTubeRoutes(app: Express): void {
  loadSessionsFromDisk();

  // 1. Auth & configuration status (automatically restores saved HttpOnly session cookie)
  app.get('/api/youtube/auth/status', async (req: Request, res: Response) => {
    res.setHeader('Cache-Control', 'no-store');
    let auth = getSession(req);
    if (auth && auth.session.expiresAtMs <= Date.now() + 60_000) {
      const refreshed = await ensureFreshAccessToken(auth.session);
      if (!refreshed.token && refreshed.revoked) {
        sessions.delete(auth.token);
        persistSessions();
        if (auth.source === 'cookie') clearSessionCookie(req, res);
        auth = null;
      }
    }
    if (auth && auth.source === 'cookie') {
      setSessionCookie(req, res, auth.token);
    }
    return res.json({
      ok: true,
      configured: isOAuthConfigured(),
      searchConfigured: true,
      connected: Boolean(auth),
      user: auth ? auth.session.user : null,
    });
  });

  // 2. Start Google OAuth 2.0 Device Flow (for QR Code login)
  app.post('/api/youtube/auth/device/start', async (_req: Request, res: Response) => {
    if (!isOAuthConfigured()) {
      return res.status(503).json({
        ok: false,
        needsSetup: true,
        error:
          'Configure GOOGLE_YOUTUBE_CLIENT_ID e GOOGLE_YOUTUBE_CLIENT_SECRET (cliente OAuth do tipo "TVs e dispositivos de entrada limitada") no ambiente do servidor.',
      });
    }

    try {
      const resp = await fetch(GOOGLE_DEVICE_CODE_URL, {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: new URLSearchParams({
          client_id: getClientId(),
          scope: GOOGLE_SCOPES,
        }),
        signal: AbortSignal.timeout(10_000),
      });
      const data = (await resp.json()) as {
        device_code?: string;
        user_code?: string;
        verification_url?: string;
        verification_url_complete?: string;
        verification_uri?: string;
        verification_uri_complete?: string;
        expires_in?: number;
        interval?: number;
        error?: string;
        error_description?: string;
      };

      const rawVerifyUrl =
        data.verification_url_complete ||
        data.verification_uri_complete ||
        data.verification_url ||
        data.verification_uri ||
        '';

      if (!resp.ok || !data.device_code || !data.user_code || !rawVerifyUrl) {
        let friendlyError =
          data.error_description ||
          data.error ||
          'O Google não retornou um código de dispositivo válido. Verifique se o cliente OAuth é do tipo TVs e dispositivos de entrada limitada.';
        if (data.error === 'invalid_client') {
          const cid = getClientId();
          if (cid.startsWith('GOCSPX-')) {
            friendlyError =
              'Parece que GOOGLE_YOUTUBE_CLIENT_ID e GOOGLE_YOUTUBE_CLIENT_SECRET estão invertidos nos segredos do servidor.';
          } else if (!cid.endsWith('.apps.googleusercontent.com')) {
            friendlyError =
              'GOOGLE_YOUTUBE_CLIENT_ID não está no formato válido (...apps.googleusercontent.com). Confira os segredos do servidor.';
          } else {
            friendlyError =
              'O Google informou que este cliente OAuth não foi encontrado (pode ter sido excluído, recriado ou conter um erro de digitação). Atualize GOOGLE_YOUTUBE_CLIENT_ID e GOOGLE_YOUTUBE_CLIENT_SECRET.';
          }
        } else if (data.error === 'unauthorized_client') {
          friendlyError =
            'Este cliente OAuth não permite login de TV/dispositivo. Crie um cliente do tipo "TVs e dispositivos de entrada limitada".';
        } else if (data.error === 'invalid_scope') {
          friendlyError =
            'Escopo youtube.readonly não autorizado para este cliente OAuth. Ative a YouTube Data API v3 no Google Cloud.';
        }
        return res.status(502).json({
          ok: false,
          error: friendlyError,
        });
      }

      const ALLOWED_VERIFY_HOSTS = new Set([
        'google.com',
        'www.google.com',
        'accounts.google.com',
        'youtube.com',
        'www.youtube.com',
        'm.youtube.com',
        'yt.be',
      ]);
      let safeVerifyUrl = 'https://www.youtube.com/activate';
      try {
        const parsed = new URL(rawVerifyUrl);
        if (parsed.protocol === 'https:' && ALLOWED_VERIFY_HOSTS.has(parsed.hostname.toLowerCase())) {
          safeVerifyUrl = parsed.toString();
        }
      } catch {
        // Fallback to canonical YouTube activation URL
      }

      const expiresIn = Math.max(60, Math.min(3600, Number(data.expires_in || DEFAULT_FLOW_TTL_SEC)));
      const intervalSec = Math.max(5, Math.min(30, Number(data.interval || 5)));

      pruneMap(pendingFlows, (entry) => entry.expiresAtMs <= Date.now(), MAX_PENDING_FLOWS);
      const flowId = crypto.randomBytes(24).toString('hex');
      pendingFlows.set(flowId, {
        deviceCode: data.device_code,
        userCode: data.user_code,
        verificationUrl: safeVerifyUrl,
        intervalSec,
        expiresAtMs: Date.now() + expiresIn * 1000,
        lastPollAtMs: 0,
      });

      const qrDataUrl = await QRCode.toDataURL(safeVerifyUrl, {
        errorCorrectionLevel: 'M',
        margin: 2,
        width: 240,
        color: { dark: '#09090b', light: '#ffffff' },
      });

      return res.json({
        ok: true,
        flowId,
        userCode: data.user_code,
        verificationUrl: safeVerifyUrl,
        qrDataUrl,
        expiresIn,
        interval: intervalSec,
      });
    } catch {
      return res.status(502).json({
        ok: false,
        error: 'Não foi possível iniciar o login por QR Code com o Google.',
      });
    }
  });

  // 3. Poll Google OAuth 2.0 Device Flow status
  app.get('/api/youtube/auth/device/poll', async (req: Request, res: Response) => {
    const flowId = String(req.query.flowId || '').trim();
    if (!FLOW_ID_RE.test(flowId)) {
      return res.status(400).json({ ok: false, status: 'invalid', error: 'Fluxo de login inválido.' });
    }

    const flow = pendingFlows.get(flowId);
    if (!flow) {
      return res.status(404).json({ ok: false, status: 'expired', error: 'QR Code expirado. Gere um novo código.' });
    }
    if (flow.expiresAtMs <= Date.now()) {
      pendingFlows.delete(flowId);
      return res.json({ ok: true, status: 'expired' });
    }

    // Respect server-side polling interval to avoid hammering Google token endpoint
    const now = Date.now();
    if (flow.lastPollAtMs && now - flow.lastPollAtMs < (flow.intervalSec - 1) * 1000) {
      return res.json({ ok: true, status: 'pending', interval: flow.intervalSec });
    }
    flow.lastPollAtMs = now;

    try {
      const resp = await fetch(GOOGLE_TOKEN_URL, {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: new URLSearchParams({
          client_id: getClientId(),
          client_secret: getClientSecret(),
          device_code: flow.deviceCode,
          grant_type: 'urn:ietf:params:oauth:grant-type:device_code',
        }),
        signal: AbortSignal.timeout(10_000),
      });
      const data = (await resp.json()) as {
        access_token?: string;
        refresh_token?: string;
        expires_in?: number;
        error?: string;
        error_description?: string;
      };

      if (!resp.ok || !data.access_token) {
        if (data.error === 'authorization_pending') {
          return res.json({ ok: true, status: 'pending', interval: flow.intervalSec });
        }
        if (data.error === 'slow_down') {
          flow.intervalSec = Math.min(30, flow.intervalSec + 5);
          return res.json({ ok: true, status: 'pending', interval: flow.intervalSec });
        }
        if (data.error === 'access_denied') {
          pendingFlows.delete(flowId);
          return res.json({ ok: true, status: 'denied' });
        }
        if (data.error === 'expired_token') {
          pendingFlows.delete(flowId);
          return res.json({ ok: true, status: 'expired' });
        }
        return res.status(502).json({
          ok: false,
          status: 'error',
          error: data.error_description || 'Falha ao confirmar autorização no Google.',
        });
      }

      pendingFlows.delete(flowId);
      const user = await fetchGoogleUserProfile(data.access_token);
      const nowMs = Date.now();
      pruneMap(sessions, (s) => s.sessionExpiresAtMs <= nowMs, MAX_SESSIONS);
      const sessionToken = crypto.randomBytes(32).toString('hex');
      sessions.set(sessionToken, {
        accessToken: data.access_token,
        refreshToken: data.refresh_token,
        expiresAtMs: nowMs + Number(data.expires_in || 3600) * 1000,
        sessionExpiresAtMs: nowMs + SESSION_TTL_MS,
        lastTouchedAtMs: nowMs,
        user,
      });
      persistSessions();
      setSessionCookie(req, res, sessionToken);

      return res.json({
        ok: true,
        status: 'authorized',
        sessionToken,
        user,
      });
    } catch {
      return res.status(502).json({
        ok: false,
        status: 'error',
        error: 'Erro ao consultar confirmação no Google.',
      });
    }
  });

  // 4. Logout & revoke token
  app.post('/api/youtube/auth/logout', async (req: Request, res: Response) => {
    const auth = getSession(req);
    if (auth && auth.source === 'cookie' && !isCsrfSafeForCookieMutation(req)) {
      return res.status(403).json({ ok: false, error: 'Origem da solicitação inválida.' });
    }
    if (auth) {
      sessions.delete(auth.token);
      persistSessions();
      try {
        await fetch(GOOGLE_REVOKE_URL, {
          method: 'POST',
          headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
          body: new URLSearchParams({ token: auth.session.refreshToken || auth.session.accessToken }),
          signal: AbortSignal.timeout(5_000),
        });
      } catch {
        // Ignore remote revoke error; local session is already removed
      }
    }
    clearSessionCookie(req, res);
    return res.json({ ok: true });
  });

  // 5. Public zero-key metadata lookup for pasted links / IDs (official YouTube oEmbed)
  app.get('/api/youtube/oembed', async (req: Request, res: Response) => {
    const id = String(req.query.id || '').trim();
    if (!VIDEO_ID_RE.test(id)) {
      return res.status(400).json({ ok: false, error: 'ID de vídeo inválido.' });
    }
    try {
      const target = `https://www.youtube.com/watch?v=${id}`;
      const url = `${YT_OEMBED_URL}?url=${encodeURIComponent(target)}&format=json`;
      const resp = await fetch(url, { signal: AbortSignal.timeout(8_000) });
      if (!resp.ok) {
        return res.status(404).json({ ok: false, error: 'Não foi possível obter detalhes deste vídeo.' });
      }
      const data = (await resp.json()) as {
        title?: string;
        author_name?: string;
        thumbnail_url?: string;
      };
      const thumb =
        data.thumbnail_url && /^https:\/\//i.test(data.thumbnail_url)
          ? data.thumbnail_url
          : `https://i.ytimg.com/vi/${id}/hqdefault.jpg`;
      return res.json({
        ok: true,
        track: {
          id,
          title: String(data.title || id).slice(0, 180),
          artist: String(data.author_name || 'YouTube').slice(0, 120),
          thumbnail: thumb,
        } satisfies YtTrack,
      });
    } catch {
      return res.status(502).json({ ok: false, error: 'Erro ao consultar informações do YouTube.' });
    }
  });

  // 5b. Public Home feed (works WITHOUT login via official YouTube RSS feeds;
  //     upgrades to YouTube Data API v3 mostPopular when signed in or API key is set)
  app.get('/api/youtube/home', async (req: Request, res: Response) => {
    const mode: 'music' | 'video' = req.query.mode === 'video' ? 'video' : 'music';
    const hasAuth = Boolean(getSession(req) || getPublicApiKey());
    const cacheKey = `${mode}:${hasAuth ? 'api' : 'rss'}`;
    const cached = homeFeedCache.get(cacheKey);
    if (cached && Date.now() - cached.ts < HOME_CACHE_TTL_MS && cached.tracks.length > 0) {
      return res.json({ ok: true, mode, source: cached.source, tracks: cached.tracks });
    }

    if (hasAuth) {
      const params: Record<string, string> = {
        part: 'snippet,contentDetails',
        chart: 'mostPopular',
        regionCode: 'BR',
        maxResults: '24',
      };
      if (mode === 'music') params.videoCategoryId = '10';
      const apiRes = await ytFetchJson('videos', params, req, false);
      if (apiRes.data && Array.isArray(apiRes.data.items)) {
        const tracks = (apiRes.data.items as Array<Record<string, unknown>>)
          .map(mapVideoItem)
          .filter((t): t is YtTrack => t !== null);
        if (tracks.length > 0) {
          homeFeedCache.set(cacheKey, { ts: Date.now(), tracks, source: 'api' });
          return res.json({ ok: true, mode, source: 'api', tracks });
        }
      }
    }

    const rssTracks = await sharedCatalog('home:' + mode, () => fetchPublicRssHome(mode));
    if (rssTracks.length > 0) {
      homeFeedCache.set(cacheKey, { ts: Date.now(), tracks: rssTracks, source: 'rss' });
    }
    return res.json({
      ok: true,
      mode,
      source: 'rss',
      tracks: rssTracks,
    });
  });

  // 6. Search by song/artist/video name (uses Data API v3 when signed in/key set,
  //    falls back seamlessly to public YouTube search so zero login is required)
  app.get('/api/youtube/search', async (req: Request, res: Response) => {
    const q = String(req.query.q || '').trim().slice(0, 140);
    const mode: 'music' | 'video' = req.query.mode === 'video' ? 'video' : 'music';
    if (!q) {
      return res.status(400).json({ ok: false, error: 'Digite o nome da música ou vídeo para buscar.' });
    }

    const hasApiAuth = Boolean(getSession(req) || getPublicApiKey());
    const cacheKey = `${mode}:${hasApiAuth ? 'api' : 'public'}:${q.toLowerCase()}`;
    const cached = searchCache.get(cacheKey);
    if (cached && Date.now() - cached.ts < SEARCH_CACHE_TTL_MS && cached.tracks.length > 0) {
      return res.json({ ok: true, mode, source: cached.source, tracks: cached.tracks });
    }

    if (hasApiAuth) {
      const params: Record<string, string> = {
        part: 'snippet',
        type: 'video',
        maxResults: '20',
        q,
        safeSearch: 'none',
      };
      if (mode === 'music') {
        params.videoCategoryId = '10';
      }

      const result = await ytFetchJson('search', params, req, false);
      if (result.data) {
        const rawItems = Array.isArray(result.data.items)
          ? (result.data.items as Array<Record<string, unknown>>)
          : [];
        const tracks = rawItems.map(mapVideoItem).filter((t): t is YtTrack => t !== null);

        if (tracks.length > 0) {
          const details = await ytFetchJson(
            'videos',
            { part: 'contentDetails', id: tracks.map((t) => t.id).join(',') },
            req,
            false,
            undefined,
            800 // Optional durations must not hold up the video list.
          );
          if (details.data && Array.isArray(details.data.items)) {
            const durMap = new Map<string, string>();
            for (const item of details.data.items as Array<Record<string, unknown>>) {
              const vid = typeof item.id === 'string' ? item.id : '';
              const cd = item.contentDetails as { duration?: string } | undefined;
              const formatted = formatIsoDuration(cd?.duration);
              if (vid && formatted) durMap.set(vid, formatted);
            }
            for (const t of tracks) {
              if (durMap.has(t.id)) t.duration = durMap.get(t.id);
            }
          }
          pruneMap(searchCache, (e) => Date.now() - e.ts >= SEARCH_CACHE_TTL_MS, 200);
          searchCache.set(cacheKey, { ts: Date.now(), tracks, source: 'api' });
          return res.json({ ok: true, mode, source: 'api', tracks });
        }
      }
    }

    try {
      const tracks = await sharedCatalog('search:' + q, () => fetchPublicYouTubeSearch(q));
      if (tracks.length > 0) {
        pruneMap(searchCache, (e) => Date.now() - e.ts >= SEARCH_CACHE_TTL_MS, 200);
        searchCache.set(cacheKey, { ts: Date.now(), tracks, source: 'public' });
      }
      return res.json({ ok: true, mode, source: 'public', tracks });
    } catch {
      return res.status(502).json({
        ok: false,
        error: 'Não foi possível pesquisar no YouTube agora. Tente novamente.',
      });
    }
  });

  // 7. Authenticated Google user library: playlists, liked music/videos, subscriptions
  app.get('/api/youtube/library', async (req: Request, res: Response) => {
    res.setHeader('Cache-Control', 'no-store');
    const [playlistsRes, likedRes, subsRes] = await Promise.all([
      ytFetchJson(
        'playlists',
        { part: 'snippet,contentDetails', mine: 'true', maxResults: '25' },
        req,
        true,
        res
      ),
      ytFetchJson(
        'videos',
        { part: 'snippet,contentDetails', myRating: 'like', maxResults: '30' },
        req,
        true,
        res
      ),
      ytFetchJson(
        'subscriptions',
        { part: 'snippet', mine: 'true', maxResults: '25', order: 'alphabetical' },
        req,
        true,
        res
      ),
    ]);

    if (playlistsRes.status === 401 || likedRes.status === 401) {
      return res.status(401).json({
        ok: false,
        error: playlistsRes.error || likedRes.error || 'Sessão expirada.',
      });
    }
    if (playlistsRes.status === 503 && likedRes.status === 503 && subsRes.status === 503) {
      return res.status(503).json({
        ok: false,
        error: playlistsRes.error || 'Não foi possível renovar sua sessão Google agora.',
      });
    }

    const playlists: YtPlaylist[] = (
      Array.isArray(playlistsRes.data?.items)
        ? (playlistsRes.data.items as Array<Record<string, unknown>>)
        : []
    )
      .map((item): YtPlaylist | null => {
        const id = typeof item.id === 'string' ? item.id : '';
        if (!PLAYLIST_ID_RE.test(id)) return null;
        const snippet = (item.snippet ?? {}) as {
          title?: string;
          description?: string;
          channelTitle?: string;
          thumbnails?: Record<string, { url?: string }>;
        };
        const cd = (item.contentDetails ?? {}) as { itemCount?: number };
        return {
          id,
          title: String(snippet.title || 'Playlist'),
          description: String(snippet.description || ''),
          thumbnail: pickThumbnail(snippet.thumbnails),
          itemCount: Number(cd.itemCount || 0),
          owner: snippet.channelTitle,
        };
      })
      .filter((p): p is YtPlaylist => p !== null);

    const likedTracks: YtTrack[] = (
      Array.isArray(likedRes.data?.items)
        ? (likedRes.data.items as Array<Record<string, unknown>>)
        : []
    )
      .map(mapVideoItem)
      .filter((t): t is YtTrack => t !== null);

    const subscriptions: YtChannel[] = (
      Array.isArray(subsRes.data?.items)
        ? (subsRes.data.items as Array<Record<string, unknown>>)
        : []
    )
      .map((item): YtChannel | null => {
        const snippet = (item.snippet ?? {}) as {
          title?: string;
          description?: string;
          resourceId?: { channelId?: string };
          thumbnails?: Record<string, { url?: string }>;
        };
        const id = String(snippet.resourceId?.channelId || '');
        if (!id) return null;
        return {
          id,
          title: String(snippet.title || 'Canal'),
          description: String(snippet.description || ''),
          thumbnail: pickThumbnail(snippet.thumbnails),
        };
      })
      .filter((c): c is YtChannel => c !== null);

    return res.json({
      ok: true,
      playlists,
      likedTracks,
      subscriptions,
    });
  });

  // 8. Playlist tracks
  app.get('/api/youtube/playlist', async (req: Request, res: Response) => {
    const id = String(req.query.id || '').trim();
    if (!PLAYLIST_ID_RE.test(id)) {
      return res.status(400).json({ ok: false, error: 'ID de playlist inválido.' });
    }

    const result = await ytFetchJson(
      'playlistItems',
      { part: 'snippet,contentDetails', playlistId: id, maxResults: '50' },
      req,
      false
    );
    if (!result.data) {
      return res.status(result.status).json({ ok: false, error: result.error });
    }

    const items = Array.isArray(result.data.items)
      ? (result.data.items as Array<Record<string, unknown>>)
      : [];
    const tracks = items.map(mapVideoItem).filter((t): t is YtTrack => t !== null);

    return res.json({ ok: true, id, tracks });
  });

  // 8b. Stateless OAuth relay endpoints matching R36S yt_account.py & Cloudflare Worker
  //     Allows any published K Player Web deployment to power R36S login via youtube-server.txt / SHARED_ORIGIN.
  const DEVICE_GRANT = 'urn:ietf:params:oauth:grant-type:device_code';
  const relayValid = (val: unknown): val is string =>
    typeof val === 'string' && /^[!-~]{1,4096}$/.test(val);

  app.post('/device/code', async (_req: Request, res: Response) => {
    res.setHeader('Cache-Control', 'no-store');
    if (!isOAuthConfigured()) {
      return res.status(503).json({ error: 'unavailable' });
    }
    try {
      const upstream = await fetch(GOOGLE_DEVICE_CODE_URL, {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: new URLSearchParams({
          client_id: getClientId(),
          scope: GOOGLE_SCOPES,
        }),
        redirect: 'error',
        signal: AbortSignal.timeout(12_000),
      });
      const data = (await upstream.json().catch(() => null)) as Record<string, unknown> | null;
      if (!data || typeof data !== 'object') return res.status(502).json({ error: 'unavailable' });
      if (data.error) return res.json({ error: data.error });
      if (!upstream.ok) return res.status(502).json({ error: 'unavailable' });
      return res.json({
        device_code: data.device_code,
        verification_url: data.verification_url,
        verification_uri: data.verification_uri,
        user_code: data.user_code,
        expires_in: data.expires_in,
        interval: data.interval,
      });
    } catch {
      return res.status(502).json({ error: 'unavailable' });
    }
  });

  app.post('/token', async (req: Request, res: Response) => {
    res.setHeader('Cache-Control', 'no-store');
    if (!isOAuthConfigured()) {
      return res.status(503).json({ error: 'unavailable' });
    }
    const rawBody = req.body as Record<string, unknown> | undefined;
    const grant = typeof rawBody?.grant_type === 'string' ? rawBody.grant_type : '';
    const field = grant === DEVICE_GRANT ? 'device_code' : grant === 'refresh_token' ? 'refresh_token' : null;
    const tokenVal = field ? rawBody?.[field] : null;
    if (!field || !relayValid(tokenVal)) {
      return res.status(400).json({ error: 'invalid_request' });
    }
    try {
      const upstream = await fetch(GOOGLE_TOKEN_URL, {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: new URLSearchParams({
          client_id: getClientId(),
          client_secret: getClientSecret(),
          grant_type: grant,
          [field]: tokenVal,
        }),
        redirect: 'error',
        signal: AbortSignal.timeout(12_000),
      });
      const data = (await upstream.json().catch(() => null)) as Record<string, unknown> | null;
      if (!data || typeof data !== 'object') return res.status(502).json({ error: 'unavailable' });
      if (data.error) return res.json({ error: data.error });
      if (!upstream.ok) return res.status(502).json({ error: 'unavailable' });
      return res.json({
        access_token: data.access_token,
        refresh_token: data.refresh_token,
        expires_in: data.expires_in,
      });
    } catch {
      return res.status(502).json({ error: 'unavailable' });
    }
  });

  // 9. Public search suggestions (matches R36S yt_extras.fetch_suggestions)
  app.get('/api/youtube/suggest', async (req: Request, res: Response) => {
    const q = String(req.query.q || '').trim().slice(0, 100);
    if (!q) return res.json({ ok: true, suggestions: [] });
    const rawRegion = String(req.query.region || 'BR').replace(/[^A-Za-z]/g, '').toUpperCase();
    const gl = rawRegion.length === 2 ? rawRegion : 'BR';
    try {
      const url = new URL('https://suggestqueries.google.com/complete/search');
      url.searchParams.set('client', 'firefox');
      url.searchParams.set('ds', 'yt');
      url.searchParams.set('hl', 'pt-BR');
      url.searchParams.set('gl', gl);
      url.searchParams.set('q', q);
      const resp = await fetch(url.toString(), {
        headers: { 'User-Agent': 'KPlayer/3.2.4' },
        signal: AbortSignal.timeout(4_500),
      });
      if (!resp.ok) return res.json({ ok: true, suggestions: [] });
      const data = (await resp.json().catch(() => null)) as unknown;
      const list = Array.isArray(data) && Array.isArray(data[1]) ? data[1] : [];
      const suggestions: string[] = [];
      for (const item of list) {
        const text = String(item || '').trim().slice(0, 96);
        if (text && !suggestions.includes(text)) suggestions.push(text);
        if (suggestions.length >= 8) break;
      }
      return res.json({ ok: true, suggestions });
    } catch {
      return res.json({ ok: true, suggestions: [] });
    }
  });

  // 10. SponsorBlock skip segments proxy (matches R36S yt_extras.fetch_sponsorblock)
  app.get('/api/youtube/sponsorblock/:videoId', async (req: Request, res: Response) => {
    const videoId = String(req.params.videoId || '').trim();
    if (!VIDEO_ID_RE.test(videoId)) {
      return res.status(400).json({ ok: false, error: 'ID de vídeo inválido.' });
    }
    const rawCats = String(req.query.categories || 'sponsor,intro,outro,selfpromo,interaction');
    const cats = rawCats
      .split(',')
      .map((c) => c.trim().toLowerCase())
      .filter((c, i, arr) => VALID_SB_CATEGORIES.has(c) && arr.indexOf(c) === i);
    const activeCats = cats.length > 0 ? cats : ['sponsor', 'intro', 'outro'];
    const cacheKey = `${videoId}:${activeCats.join(',')}`;
    const cached = sbCache.get(cacheKey);
    if (cached && Date.now() - cached.ts < SB_CACHE_TTL_MS) {
      return res.json({ ok: true, videoId, segments: cached.segments });
    }
    try {
      const url = new URL('https://sponsor.ajay.app/api/skipSegments');
      url.searchParams.set('videoID', videoId);
      url.searchParams.set('categories', JSON.stringify(activeCats));
      const resp = await fetch(url.toString(), {
        headers: { 'User-Agent': 'KPlayer/3.2.4', Accept: 'application/json' },
        signal: AbortSignal.timeout(4_500),
      });
      if (resp.status === 404 || !resp.ok) {
        sbCache.set(cacheKey, { ts: Date.now(), segments: [] });
        return res.json({ ok: true, videoId, segments: [] });
      }
      const data = (await resp.json().catch(() => null)) as unknown;
      const segments: Array<{ startMs: number; endMs: number; category: string }> = [];
      if (Array.isArray(data)) {
        for (const entry of data) {
          if (!entry || typeof entry !== 'object') continue;
          const obj = entry as { category?: unknown; segment?: unknown };
          const cat = String(obj.category || '').trim().toLowerCase();
          if (!activeCats.includes(cat) || !Array.isArray(obj.segment) || obj.segment.length < 2) continue;
          const startMs = Math.round(Number(obj.segment[0]) * 1000);
          const endMs = Math.round(Number(obj.segment[1]) * 1000);
          if (Number.isFinite(startMs) && Number.isFinite(endMs) && startMs >= 0 && endMs - startMs >= 800) {
            segments.push({ startMs, endMs, category: cat });
          }
        }
        segments.sort((a, b) => a.startMs - b.startMs);
      }
      const trimmed = segments.slice(0, 64);
      pruneMap(sbCache, (e) => Date.now() - e.ts >= SB_CACHE_TTL_MS, 200);
      sbCache.set(cacheKey, { ts: Date.now(), segments: trimmed });
      return res.json({ ok: true, videoId, segments: trimmed });
    } catch {
      return res.json({ ok: true, videoId, segments: [] });
    }
  });

  // 11. Public channel Atom RSS feed (matches R36S local subscriptions)
  app.get('/api/youtube/channel/:channelId', async (req: Request, res: Response) => {
    const channelId = String(req.params.channelId || '').trim();
    if (!CHANNEL_ID_RE.test(channelId)) {
      return res.status(400).json({ ok: false, error: 'ID de canal inválido.' });
    }
    try {
      const resp = await fetch(`${YT_RSS_BASE}${channelId}`, {
        headers: { 'User-Agent': 'KPlayer/3.2.4' },
        signal: AbortSignal.timeout(7_000),
      });
      if (!resp.ok) return res.json({ ok: true, channelId, tracks: [] });
      const xml = await resp.text();
      return res.json({ ok: true, channelId, tracks: parseYouTubeRssEntries(xml, channelId).slice(0, 12) });
    } catch {
      return res.json({ ok: true, channelId, tracks: [] });
    }
  });
}
