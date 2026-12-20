import type { MediaTrack } from '../types';

export const CROSSFADE_OPTIONS = [0, 2, 4, 6] as const;
export type CrossfadeSec = (typeof CROSSFADE_OPTIONS)[number];

export interface TrackBookmark {
  id: string;
  trackId: string;
  trackTitle: string;
  artist: string;
  timeMs: number;
  label: string;
  createdAt: number;
}

export interface TrackStatEntry {
  id: string;
  title: string;
  artist: string;
  plays: number;
  seconds: number;
  lastPlayedAt: number;
}

export interface ListeningStats {
  monthKey: string;
  totalSeconds: number;
  totalPlays: number;
  tracks: Record<string, TrackStatEntry>;
}

export interface AudioLabSettings {
  crossfadeSec: CrossfadeSec;
  gapless: boolean;
  loudnessNorm: boolean;
  sleepFadeOut: boolean;
  sleepEndOfTrack: boolean;
}

const SETTINGS_KEY = 'kp_audio_lab_v1';
const BOOKMARKS_KEY = 'kp_track_bookmarks_v1';
const STATS_KEY = 'kp_listening_stats_v1';
const MAX_BOOKMARKS = 60;
const MAX_STAT_TRACKS = 200;

export const DEFAULT_AUDIO_LAB: AudioLabSettings = {
  crossfadeSec: 0,
  gapless: true,
  loudnessNorm: false,
  sleepFadeOut: true,
  sleepEndOfTrack: false,
};

function currentMonthKey(): string {
  const d = new Date();
  return `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}`;
}

export function loadAudioLabSettings(): AudioLabSettings {
  try {
    const raw = window.localStorage.getItem(SETTINGS_KEY);
    if (!raw) return DEFAULT_AUDIO_LAB;
    const parsed = JSON.parse(raw) as Partial<AudioLabSettings>;
    const cf = CROSSFADE_OPTIONS.includes(parsed.crossfadeSec as CrossfadeSec)
      ? (parsed.crossfadeSec as CrossfadeSec)
      : DEFAULT_AUDIO_LAB.crossfadeSec;
    return {
      crossfadeSec: cf,
      gapless: typeof parsed.gapless === 'boolean' ? parsed.gapless : DEFAULT_AUDIO_LAB.gapless,
      loudnessNorm: typeof parsed.loudnessNorm === 'boolean' ? parsed.loudnessNorm : DEFAULT_AUDIO_LAB.loudnessNorm,
      sleepFadeOut: typeof parsed.sleepFadeOut === 'boolean' ? parsed.sleepFadeOut : DEFAULT_AUDIO_LAB.sleepFadeOut,
      sleepEndOfTrack:
        typeof parsed.sleepEndOfTrack === 'boolean' ? parsed.sleepEndOfTrack : DEFAULT_AUDIO_LAB.sleepEndOfTrack,
    };
  } catch {
    return DEFAULT_AUDIO_LAB;
  }
}

export function saveAudioLabSettings(settings: AudioLabSettings): void {
  try {
    window.localStorage.setItem(SETTINGS_KEY, JSON.stringify(settings));
  } catch {
    // Ignore storage quota errors
  }
}

export function loadTrackBookmarks(): TrackBookmark[] {
  try {
    const raw = window.localStorage.getItem(BOOKMARKS_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw);
    if (!Array.isArray(parsed)) return [];
    return parsed
      .filter(
        (b): b is TrackBookmark =>
          Boolean(b) &&
          typeof b.id === 'string' &&
          typeof b.trackId === 'string' &&
          typeof b.timeMs === 'number'
      )
      .slice(0, MAX_BOOKMARKS);
  } catch {
    return [];
  }
}

export function saveTrackBookmarks(items: TrackBookmark[]): void {
  try {
    window.localStorage.setItem(BOOKMARKS_KEY, JSON.stringify(items.slice(0, MAX_BOOKMARKS)));
  } catch {
    // Ignore storage quota errors
  }
}

export function createTrackBookmark(track: MediaTrack, timeMs: number): TrackBookmark {
  const safeMs = Math.max(0, Math.round(timeMs));
  const totalSec = Math.floor(safeMs / 1000);
  const mm = Math.floor(totalSec / 60);
  const ss = String(totalSec % 60).padStart(2, '0');
  return {
    id: `${track.id}-${safeMs}-${Date.now().toString(36)}`,
    trackId: track.id,
    trackTitle: track.title || track.name,
    artist: track.artist || 'Desconhecido',
    timeMs: safeMs,
    label: `${mm}:${ss}`,
    createdAt: Date.now(),
  };
}

export function emptyListeningStats(): ListeningStats {
  return {
    monthKey: currentMonthKey(),
    totalSeconds: 0,
    totalPlays: 0,
    tracks: {},
  };
}

export function loadListeningStats(): ListeningStats {
  try {
    const raw = window.localStorage.getItem(STATS_KEY);
    if (!raw) return emptyListeningStats();
    const parsed = JSON.parse(raw) as Partial<ListeningStats>;
    const nowMonth = currentMonthKey();
    if (!parsed || typeof parsed !== 'object') return emptyListeningStats();
    return {
      monthKey: typeof parsed.monthKey === 'string' ? parsed.monthKey : nowMonth,
      totalSeconds: typeof parsed.totalSeconds === 'number' ? Math.max(0, parsed.totalSeconds) : 0,
      totalPlays: typeof parsed.totalPlays === 'number' ? Math.max(0, parsed.totalPlays) : 0,
      tracks: parsed.tracks && typeof parsed.tracks === 'object' ? parsed.tracks : {},
    };
  } catch {
    return emptyListeningStats();
  }
}

export function saveListeningStats(stats: ListeningStats): void {
  try {
    const entries = Object.values(stats.tracks)
      .sort((a, b) => b.seconds - a.seconds || b.lastPlayedAt - a.lastPlayedAt)
      .slice(0, MAX_STAT_TRACKS);
    const trimmed: Record<string, TrackStatEntry> = {};
    for (const entry of entries) trimmed[entry.id] = entry;
    window.localStorage.setItem(STATS_KEY, JSON.stringify({ ...stats, tracks: trimmed }));
  } catch {
    // Ignore storage quota errors
  }
}

export function recordTrackPlayStart(stats: ListeningStats, track: MediaTrack): ListeningStats {
  const key = track.id || `${track.artist}-${track.title}`;
  const existing = stats.tracks[key];
  const nextEntry: TrackStatEntry = {
    id: key,
    title: track.title || track.name,
    artist: track.artist || 'Desconhecido',
    plays: (existing?.plays ?? 0) + 1,
    seconds: existing?.seconds ?? 0,
    lastPlayedAt: Date.now(),
  };
  return {
    ...stats,
    totalPlays: stats.totalPlays + 1,
    tracks: { ...stats.tracks, [key]: nextEntry },
  };
}

export function recordTrackListeningSeconds(
  stats: ListeningStats,
  track: MediaTrack,
  deltaSec: number
): ListeningStats {
  if (deltaSec <= 0) return stats;
  const key = track.id || `${track.artist}-${track.title}`;
  const existing = stats.tracks[key];
  const nextEntry: TrackStatEntry = {
    id: key,
    title: track.title || track.name,
    artist: track.artist || 'Desconhecido',
    plays: existing?.plays ?? 1,
    seconds: (existing?.seconds ?? 0) + deltaSec,
    lastPlayedAt: Date.now(),
  };
  return {
    ...stats,
    totalSeconds: stats.totalSeconds + deltaSec,
    tracks: { ...stats.tracks, [key]: nextEntry },
  };
}

export function getTopArtists(
  stats: ListeningStats,
  limit = 5
): Array<{ artist: string; plays: number; seconds: number }> {
  const map = new Map<string, { artist: string; plays: number; seconds: number }>();
  for (const t of Object.values(stats.tracks)) {
    const name = (t.artist || 'Desconhecido').trim() || 'Desconhecido';
    const cur = map.get(name) ?? { artist: name, plays: 0, seconds: 0 };
    cur.plays += t.plays;
    cur.seconds += t.seconds;
    map.set(name, cur);
  }
  return Array.from(map.values())
    .sort((a, b) => b.seconds - a.seconds || b.plays - a.plays)
    .slice(0, limit);
}

export function getTopTracks(stats: ListeningStats, limit = 5): TrackStatEntry[] {
  return Object.values(stats.tracks)
    .sort((a, b) => b.plays - a.plays || b.seconds - a.seconds)
    .slice(0, limit);
}

export function formatDurationCompact(totalSeconds: number): string {
  const sec = Math.max(0, Math.floor(totalSeconds));
  const hrs = Math.floor(sec / 3600);
  const mins = Math.floor((sec % 3600) / 60);
  if (hrs > 0) return `${hrs}h ${mins}m`;
  if (mins > 0) return `${mins} min`;
  return `${sec}s`;
}

export function formatTimeShort(ms: number): string {
  const totalSec = Math.max(0, Math.floor(ms / 1000));
  const mm = Math.floor(totalSec / 60);
  const ss = String(totalSec % 60).padStart(2, '0');
  return `${mm}:${ss}`;
}

export function formatCrossfadeLabel(sec: CrossfadeSec, gapless: boolean): string {
  if (sec > 0) return `${sec}s`;
  return gapless ? 'Gapless' : 'Desativado';
}
