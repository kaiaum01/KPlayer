import type { Express, Request, Response } from 'express';
import crypto from 'node:crypto';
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

const GOOGLE_SCOPES = [
  'https://www.googleapis.com/auth/youtube.readonly',
  'https://www.googleapis.com/auth/userinfo.profile',
].join(' ');

const VIDEO_ID_RE = /^[A-Za-z0-9_-]{11}$/;
const PLAYLIST_ID_RE = /^[A-Za-z0-9_-]{2,128}$/;
const FLOW_ID_RE = /^[a-f0-9]{48}$/;

const MAX_PENDING_FLOWS = 200;
const MAX_SESSIONS = 500;
const SESSION_TTL_MS = 7 * 24 * 60 * 60 * 1000;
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
  user: YtUserProfile;
}

interface YtTrack {
  id: string;
  title: string;
  artist: string;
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
};

const pendingFlows = (globalYtStore.__kpYtPendingFlows ??= new Map());
const sessions = (globalYtStore.__kpYtSessions ??= new Map());

function getClientId(): string {
  return (process.env.GOOGLE_YOUTUBE_CLIENT_ID || '').trim();
}

function getClientSecret(): string {
  return (process.env.GOOGLE_YOUTUBE_CLIENT_SECRET || '').trim();
}

function getPublicApiKey(): string {
  return (process.env.YOUTUBE_API_KEY || '').trim();
}

function isOAuthConfigured(): boolean {
  return Boolean(getClientId() && getClientSecret());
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

function extractBearerToken(req: Request): string | null {
  const header = req.headers.authorization;
  if (!header || typeof header !== 'string') return null;
  const match = header.match(/^Bearer\s+([a-f0-9]{64})$/i);
  return match ? match[1] : null;
}

function getSession(req: Request): { token: string; session: YtSession } | null {
  const token = extractBearerToken(req);
  if (!token) return null;
  const session = sessions.get(token);
  if (!session) return null;
  if (session.sessionExpiresAtMs <= Date.now()) {
    sessions.delete(token);
    return null;
  }
  return { token, session };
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

async function ensureFreshAccessToken(session: YtSession): Promise<string | null> {
  if (session.expiresAtMs > Date.now() + 60_000) return session.accessToken;
  if (!session.refreshToken || !isOAuthConfigured()) return null;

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
    const data = (await resp.json()) as {
      access_token?: string;
      expires_in?: number;
      refresh_token?: string;
    };
    if (!resp.ok || !data.access_token) return null;
    session.accessToken = data.access_token;
    if (data.refresh_token) session.refreshToken = data.refresh_token;
    session.expiresAtMs = Date.now() + Number(data.expires_in || 3600) * 1000;
    return session.accessToken;
  } catch {
    return null;
  }
}

async function ytFetchJson(
  endpoint: string,
  params: Record<string, string>,
  req: Request,
  requireUserAuth = false
): Promise<{ status: number; data: Record<string, unknown> | null; error?: string }> {
  const url = new URL(`${YT_API_BASE}/${endpoint}`);
  for (const [k, v] of Object.entries(params)) {
    url.searchParams.set(k, v);
  }

  const headers: Record<string, string> = { Accept: 'application/json' };
  const auth = getSession(req);
  if (auth) {
    const accessToken = await ensureFreshAccessToken(auth.session);
    if (!accessToken) {
      sessions.delete(auth.token);
      return { status: 401, data: null, error: 'Sessão Google expirada. Conecte novamente via QR Code.' };
    }
    headers.Authorization = `Bearer ${accessToken}`;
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
      signal: AbortSignal.timeout(12_000),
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
      if (ch?.title) channelTitle = String(ch.title).slice(0, 80);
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
    videoOwnerChannelTitle?: string;
    thumbnails?: Record<string, { url?: string }>;
    liveBroadcastContent?: string;
    publishedAt?: string;
  };
  const title = String(snippet.title || '').trim();
  if (!title || title === 'Deleted video' || title === 'Private video') return null;

  const contentDetails = (raw.contentDetails ?? {}) as { duration?: string };
  return {
    id: rawId,
    title,
    artist: String(snippet.videoOwnerChannelTitle || snippet.channelTitle || 'YouTube'),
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

function parseYouTubeRssEntries(xml: string): YtTrack[] {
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
    const pubMatch = entry.match(/<published>([\s\S]*?)<\/published>/);
    const thumbMatch = entry.match(/<media:thumbnail[^>]+url="(https:\/\/[^"]+)"/);

    const title = titleMatch ? decodeXmlEntities(titleMatch[1].trim()) : '';
    if (!title) continue;
    const artist = authorMatch ? decodeXmlEntities(authorMatch[1].trim()) : 'YouTube';
    const thumbnail = thumbMatch ? thumbMatch[1] : `https://i.ytimg.com/vi/${id}/hqdefault.jpg`;

    out.push({
      id,
      title: title.slice(0, 180),
      artist: artist.slice(0, 120),
      thumbnail,
      publishedAt: pubMatch ? pubMatch[1].trim() : undefined,
    });
  }
  return out;
}

async function fetchPublicRssHome(mode: 'music' | 'video'): Promise<YtTrack[]> {
  const channelIds = PUBLIC_RSS_CHANNELS[mode];
  const results = await Promise.allSettled(
    channelIds.map(async (cid) => {
      const resp = await fetch(`${YT_RSS_BASE}${cid}`, {
        headers: { 'User-Agent': 'KPlayer/3.1.2' },
        signal: AbortSignal.timeout(7_000),
      });
      if (!resp.ok) return [] as YtTrack[];
      const xml = await resp.text();
      return parseYouTubeRssEntries(xml).slice(0, 6);
    })
  );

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

      seen.add(id);
      tracks.push({
        id,
        title: title.slice(0, 180),
        artist: artist.slice(0, 120),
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
  // 1. Auth & configuration status
  app.get('/api/youtube/auth/status', (req: Request, res: Response) => {
    const auth = getSession(req);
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
        expires_in?: number;
        interval?: number;
        error?: string;
        error_description?: string;
      };

      if (!resp.ok || !data.device_code || !data.user_code || !data.verification_url) {
        return res.status(502).json({
          ok: false,
          error:
            data.error_description ||
            data.error ||
            'O Google não retornou um código de dispositivo válido. Verifique se o cliente OAuth é do tipo TVs e dispositivos de entrada limitada.',
        });
      }

      const rawVerifyUrl = data.verification_url_complete || data.verification_url;
      let safeVerifyUrl = 'https://www.google.com/device';
      try {
        const parsed = new URL(rawVerifyUrl);
        if (
          parsed.protocol === 'https:' &&
          (parsed.hostname === 'google.com' || parsed.hostname.endsWith('.google.com'))
        ) {
          safeVerifyUrl = parsed.toString();
        }
      } catch {
        // Fallback to canonical Google device verification URL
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
      pruneMap(sessions, (s) => s.sessionExpiresAtMs <= Date.now(), MAX_SESSIONS);
      const sessionToken = crypto.randomBytes(32).toString('hex');
      sessions.set(sessionToken, {
        accessToken: data.access_token,
        refreshToken: data.refresh_token,
        expiresAtMs: Date.now() + Number(data.expires_in || 3600) * 1000,
        sessionExpiresAtMs: Date.now() + SESSION_TTL_MS,
        user,
      });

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
    if (auth) {
      sessions.delete(auth.token);
      try {
        await fetch(GOOGLE_REVOKE_URL, {
          method: 'POST',
          headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
          body: new URLSearchParams({ token: auth.session.accessToken }),
          signal: AbortSignal.timeout(5_000),
        });
      } catch {
        // Ignore remote revoke error; local session is already removed
      }
    }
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

    const rssTracks = await fetchPublicRssHome(mode);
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
            false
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
      const tracks = await fetchPublicYouTubeSearch(q);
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
    const [playlistsRes, likedRes, subsRes] = await Promise.all([
      ytFetchJson(
        'playlists',
        { part: 'snippet,contentDetails', mine: 'true', maxResults: '25' },
        req,
        true
      ),
      ytFetchJson(
        'videos',
        { part: 'snippet,contentDetails', myRating: 'like', maxResults: '30' },
        req,
        true
      ),
      ytFetchJson(
        'subscriptions',
        { part: 'snippet', mine: 'true', maxResults: '25', order: 'alphabetical' },
        req,
        true
      ),
    ]);

    if (playlistsRes.status === 401 || likedRes.status === 401) {
      return res.status(401).json({
        ok: false,
        error: playlistsRes.error || likedRes.error || 'Sessão expirada.',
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
}
