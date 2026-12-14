import type {
  YtAuthUser,
  YtChannel,
  YtPlaylist,
  YtPreferences,
  YtResumeEntry,
  YtSubChannel,
  YtTrack,
} from './types';

// Local non-credential metadata matching R36S yt_extras.py & u_preferences.txt.
// OAuth tokens are never stored in localStorage.
export const YT_STORAGE_KEYS = {
  prefs: 'kplayer_yt_prefs_v1',
  favorites: 'kplayer_yt_favorites_v1',
  subs: 'kplayer_yt_subs_v1',
  history: 'kplayer_ytmusic_recent_v1',
  positions: 'kplayer_yt_positions_v1',
  seen: 'kplayer_yt_seen_v1',
  searches: 'kplayer_yt_searches_v1',
  blocked: 'kplayer_yt_blocked_v1',
  accountCache: 'kplayer_yt_account_cache_v1',
} as const;

export interface YtAccountCache {
  user: YtAuthUser | null;
  playlists: YtPlaylist[];
  likedTracks: YtTrack[];
  subscriptions: YtChannel[];
  updatedAt: number;
}

export const DEFAULT_YT_PREFS: YtPreferences = {
  quality: 'auto',
  sponsorblock: false,
  sbCategories: 'sponsor,intro,outro,selfpromo,interaction',
  autoplay: true,
  hideShorts: true,
  hideSeen: false,
  resumeEnabled: true,
  region: 'BR',
};

const VIDEO_ID_RE = /^[A-Za-z0-9_-]{11}$/;
const CHANNEL_ID_RE = /^UC[A-Za-z0-9_-]{20,28}$/;

function readJson<T>(key: string, fallback: T): T {
  try {
    const raw = window.localStorage.getItem(key);
    if (!raw) return fallback;
    const parsed = JSON.parse(raw) as unknown;
    if (Array.isArray(fallback)) {
      return (Array.isArray(parsed) ? parsed : fallback) as T;
    }
    if (parsed && typeof parsed === 'object' && !Array.isArray(parsed)) {
      return parsed as T;
    }
    return fallback;
  } catch {
    return fallback;
  }
}

function writeJson(key: string, value: unknown): void {
  try {
    window.localStorage.setItem(key, JSON.stringify(value));
  } catch {
    // Ignore storage quota errors
  }
}

export function loadYtPrefs(): YtPreferences {
  const raw = readJson<Partial<YtPreferences>>(YT_STORAGE_KEYS.prefs, {});
  const quality = raw.quality === '360' || raw.quality === '480' ? raw.quality : 'auto';
  const region = String(raw.region || 'BR').replace(/[^A-Za-z]/g, '').toUpperCase().slice(0, 2) || 'BR';
  return {
    quality,
    sponsorblock: Boolean(raw.sponsorblock),
    sbCategories: typeof raw.sbCategories === 'string' && raw.sbCategories.trim()
      ? raw.sbCategories.trim().slice(0, 120)
      : DEFAULT_YT_PREFS.sbCategories,
    autoplay: raw.autoplay !== false,
    hideShorts: raw.hideShorts !== false,
    hideSeen: Boolean(raw.hideSeen),
    resumeEnabled: raw.resumeEnabled !== false,
    region,
  };
}

export function saveYtPrefs(prefs: YtPreferences): YtPreferences {
  const clean: YtPreferences = {
    quality: prefs.quality === '360' || prefs.quality === '480' ? prefs.quality : 'auto',
    sponsorblock: Boolean(prefs.sponsorblock),
    sbCategories: prefs.sbCategories.trim().slice(0, 120) || DEFAULT_YT_PREFS.sbCategories,
    autoplay: Boolean(prefs.autoplay),
    hideShorts: Boolean(prefs.hideShorts),
    hideSeen: Boolean(prefs.hideSeen),
    resumeEnabled: Boolean(prefs.resumeEnabled),
    region: prefs.region.replace(/[^A-Za-z]/g, '').toUpperCase().slice(0, 2) || 'BR',
  };
  writeJson(YT_STORAGE_KEYS.prefs, clean);
  return clean;
}

function isValidTrack(item: unknown): item is YtTrack {
  return (
    Boolean(item) &&
    typeof item === 'object' &&
    VIDEO_ID_RE.test(String((item as YtTrack).id || '')) &&
    typeof (item as YtTrack).title === 'string'
  );
}

export function loadYtHistory(): YtTrack[] {
  return readJson<unknown[]>(YT_STORAGE_KEYS.history, []).filter(isValidTrack).slice(0, 80);
}

export function saveYtHistory(tracks: YtTrack[]): void {
  writeJson(YT_STORAGE_KEYS.history, tracks.filter(isValidTrack).slice(0, 80));
}

export function loadYtFavorites(): YtTrack[] {
  return readJson<unknown[]>(YT_STORAGE_KEYS.favorites, []).filter(isValidTrack).slice(0, 200);
}

export function saveYtFavorites(tracks: YtTrack[]): void {
  writeJson(YT_STORAGE_KEYS.favorites, tracks.filter(isValidTrack).slice(0, 200));
}

export function loadYtSubs(): YtSubChannel[] {
  return readJson<unknown[]>(YT_STORAGE_KEYS.subs, [])
    .filter(
      (item): item is YtSubChannel =>
        Boolean(item) &&
        typeof item === 'object' &&
        typeof (item as YtSubChannel).name === 'string' &&
        Boolean((item as YtSubChannel).name.trim())
    )
    .map((item) => ({
      id: CHANNEL_ID_RE.test(String(item.id || '')) ? String(item.id) : '',
      name: item.name.trim().slice(0, 96),
      addedAt: Number(item.addedAt || Date.now()),
    }))
    .slice(0, 120);
}

export function saveYtSubs(subs: YtSubChannel[]): void {
  writeJson(YT_STORAGE_KEYS.subs, subs.slice(0, 120));
}

export function isYtSubscribed(subs: YtSubChannel[], artist: string, channelId?: string): boolean {
  const cid = String(channelId || '').trim();
  const low = artist.trim().toLowerCase();
  return subs.some(
    (s) => (cid && s.id === cid) || (low && s.name.trim().toLowerCase() === low)
  );
}

export function loadYtSeen(): Record<string, number> {
  const raw = readJson<Record<string, unknown>>(YT_STORAGE_KEYS.seen, {});
  const out: Record<string, number> = {};
  for (const [k, v] of Object.entries(raw)) {
    if (VIDEO_ID_RE.test(k)) out[k] = Number(v) || Date.now();
  }
  return out;
}

export function saveYtSeen(seen: Record<string, number>): void {
  const entries = Object.entries(seen).slice(-1000);
  writeJson(YT_STORAGE_KEYS.seen, Object.fromEntries(entries));
}

export function loadYtPositions(): Record<string, YtResumeEntry> {
  const raw = readJson<Record<string, unknown>>(YT_STORAGE_KEYS.positions, {});
  const out: Record<string, YtResumeEntry> = {};
  for (const [k, v] of Object.entries(raw)) {
    if (!VIDEO_ID_RE.test(k) || !v || typeof v !== 'object') continue;
    const entry = v as Partial<YtResumeEntry>;
    const posMs = Math.max(0, Number(entry.posMs || 0));
    const durMs = Math.max(0, Number(entry.durMs || 0));
    if (posMs >= 5000 && !(durMs > 10000 && posMs >= durMs * 0.95)) {
      out[k] = { posMs, durMs, updatedAt: Number(entry.updatedAt || Date.now()) };
    }
  }
  return out;
}

export function saveYtResumePosition(videoId: string, posMs: number, durMs: number): {
  positions: Record<string, YtResumeEntry>;
  markedSeen: boolean;
} {
  const positions = loadYtPositions();
  if (!VIDEO_ID_RE.test(videoId)) return { positions, markedSeen: false };
  const safePos = Math.max(0, Math.round(posMs));
  const safeDur = Math.max(0, Math.round(durMs));
  let markedSeen = false;
  if (safeDur > 10000 && safePos >= safeDur * 0.95) {
    delete positions[videoId];
    const seen = loadYtSeen();
    seen[videoId] = Date.now();
    saveYtSeen(seen);
    markedSeen = true;
  } else if (safePos < 5000) {
    delete positions[videoId];
  } else {
    positions[videoId] = { posMs: safePos, durMs: safeDur, updatedAt: Date.now() };
  }
  const entries = Object.entries(positions)
    .sort((a, b) => b[1].updatedAt - a[1].updatedAt)
    .slice(0, 300);
  const trimmed = Object.fromEntries(entries);
  writeJson(YT_STORAGE_KEYS.positions, trimmed);
  return { positions: trimmed, markedSeen };
}

export function getYtResumeMs(videoId: string, positions?: Record<string, YtResumeEntry>): number {
  const map = positions ?? loadYtPositions();
  const entry = map[videoId];
  if (!entry || entry.posMs < 5000) return 0;
  if (entry.durMs > 10000 && entry.posMs >= entry.durMs * 0.95) return 0;
  return entry.posMs;
}

export function loadYtSearches(): string[] {
  return readJson<unknown[]>(YT_STORAGE_KEYS.searches, [])
    .map((x) => String(x || '').trim())
    .filter(Boolean)
    .slice(0, 20);
}

export function saveYtSearches(items: string[]): void {
  writeJson(YT_STORAGE_KEYS.searches, items.slice(0, 20));
}

export function recordYtSearchTerm(query: string, current: string[]): string[] {
  const q = query.trim().slice(0, 140);
  if (!q || /^https?:\/\//i.test(q)) return current;
  const low = q.toLowerCase();
  const next = [q, ...current.filter((x) => x.toLowerCase() !== low)].slice(0, 20);
  saveYtSearches(next);
  return next;
}

export function loadYtBlocked(): string[] {
  return readJson<unknown[]>(YT_STORAGE_KEYS.blocked, [])
    .map((x) => String(x || '').trim().toLowerCase())
    .filter(Boolean)
    .slice(0, 150);
}

export function saveYtBlocked(items: string[]): void {
  writeJson(YT_STORAGE_KEYS.blocked, items.slice(0, 150));
}

export function isYtBlocked(blocked: string[], artist: string, channelId?: string): boolean {
  const low = artist.trim().toLowerCase();
  const cid = String(channelId || '').trim().toLowerCase();
  return blocked.includes(low) || (Boolean(cid) && blocked.includes(cid));
}

export function formatMs(ms: number): string {
  const totalSec = Math.max(0, Math.floor(ms / 1000));
  const h = Math.floor(totalSec / 3600);
  const m = Math.floor((totalSec % 3600) / 60);
  const s = totalSec % 60;
  if (h > 0) return `${h}:${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}`;
  return `${m}:${String(s).padStart(2, '0')}`;
}

export function loadYtAccountCache(): YtAccountCache | null {
  try {
    const raw = window.localStorage.getItem(YT_STORAGE_KEYS.accountCache);
    if (!raw) return null;
    const parsed = JSON.parse(raw) as Partial<YtAccountCache>;
    if (!parsed || typeof parsed !== 'object') return null;
    return {
      user:
        parsed.user && typeof parsed.user === 'object' && typeof parsed.user.name === 'string'
          ? {
              name: parsed.user.name,
              avatarUrl: typeof parsed.user.avatarUrl === 'string' ? parsed.user.avatarUrl : '',
              channelTitle:
                typeof parsed.user.channelTitle === 'string' ? parsed.user.channelTitle : undefined,
            }
          : null,
      playlists: Array.isArray(parsed.playlists) ? parsed.playlists.slice(0, 50) : [],
      likedTracks: Array.isArray(parsed.likedTracks) ? parsed.likedTracks.filter(isValidTrack).slice(0, 50) : [],
      subscriptions: Array.isArray(parsed.subscriptions) ? parsed.subscriptions.slice(0, 50) : [],
      updatedAt: Number(parsed.updatedAt || 0),
    };
  } catch {
    return null;
  }
}

export function saveYtAccountCache(cache: Omit<YtAccountCache, 'updatedAt'>): void {
  writeJson(YT_STORAGE_KEYS.accountCache, {
    user: cache.user,
    playlists: cache.playlists.slice(0, 50),
    likedTracks: cache.likedTracks.filter(isValidTrack).slice(0, 50),
    subscriptions: cache.subscriptions.slice(0, 50),
    updatedAt: Date.now(),
  } satisfies YtAccountCache);
}

export function clearYtAccountCache(): void {
  try {
    window.localStorage.removeItem(YT_STORAGE_KEYS.accountCache);
  } catch {
    // Ignore storage errors
  }
}

export function formatPrefsAsTxt(prefs: YtPreferences): string {
  return [
    '# K Player — Preferências do YouTube (compatível com u_preferences.txt)',
    `quality=${prefs.quality}`,
    `sponsorblock=${prefs.sponsorblock}`,
    `sb_categories=${prefs.sbCategories}`,
    `autoplay=${prefs.autoplay}`,
    `hide_shorts=${prefs.hideShorts}`,
    `hide_seen=${prefs.hideSeen}`,
    `resume_enabled=${prefs.resumeEnabled}`,
    `region=${prefs.region}`,
    '',
  ].join('\n');
}
