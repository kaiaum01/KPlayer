/**
 * Online + Offline album cover & lyrics enrichment helper.
 * - Fetches synced/plain lyrics (LRCLIB) and 600x600 cover art (iTunes) via /api/music/enrich.
 * - Caches results in localStorage so tracks keep their cover & lyrics even offline.
 * - Pure-TypeScript ID3v2.3 writer to embed cover (APIC) & lyrics (USLT) directly inside MP3 files.
 */

export interface CachedTrackMetadata {
  trackId: string;
  title: string;
  artist: string;
  album?: string | null;
  coverUrl?: string | null;
  coverDataUrl?: string | null;
  syncedLyrics?: string | null;
  plainLyrics?: string | null;
  sources: string[];
  savedAt: number;
}

const STORAGE_KEY = 'kp_offline_meta_v1';
const MAX_CACHED_TRACKS = 60;

function readCacheMap(): Record<string, CachedTrackMetadata> {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return {};
    const parsed = JSON.parse(raw) as unknown;
    return parsed && typeof parsed === 'object' ? (parsed as Record<string, CachedTrackMetadata>) : {};
  } catch {
    return {};
  }
}

function writeCacheMap(map: Record<string, CachedTrackMetadata>): void {
  try {
    const entries = Object.entries(map)
      .sort((a, b) => (b[1]?.savedAt ?? 0) - (a[1]?.savedAt ?? 0))
      .slice(0, MAX_CACHED_TRACKS);
    localStorage.setItem(STORAGE_KEY, JSON.stringify(Object.fromEntries(entries)));
  } catch {
    // Quota reached: silently drop oldest cached covers (keep lyrics)
    try {
      const stripped = Object.entries(map)
        .sort((a, b) => (b[1]?.savedAt ?? 0) - (a[1]?.savedAt ?? 0))
        .slice(0, 30)
        .map(([k, v]) => [k, { ...v, coverDataUrl: null }]);
      localStorage.setItem(STORAGE_KEY, JSON.stringify(Object.fromEntries(stripped)));
    } catch {
      // Ignore storage errors
    }
  }
}

export function getCachedTrackMetadata(trackId: string): CachedTrackMetadata | null {
  if (!trackId) return null;
  const map = readCacheMap();
  return map[trackId] ?? null;
}

export function saveCachedTrackMetadata(meta: CachedTrackMetadata): void {
  if (!meta.trackId) return;
  const map = readCacheMap();
  map[meta.trackId] = meta;
  writeCacheMap(map);
}

export async function enrichTrackMetadata(params: {
  trackId: string;
  title: string;
  artist: string;
  album?: string;
  durationSec?: number;
  force?: boolean;
}): Promise<CachedTrackMetadata | null> {
  const existing = getCachedTrackMetadata(params.trackId);
  if (existing && !params.force && (existing.coverDataUrl || existing.syncedLyrics || existing.plainLyrics)) {
    return existing;
  }

  const qs = new URLSearchParams({
    title: params.title || '',
    artist: params.artist || '',
    album: params.album || '',
    duration: String(Math.max(0, Math.round(params.durationSec || 0))),
  });

  const resp = await fetch(`/api/music/enrich?${qs.toString()}`);
  if (!resp.ok) return existing;
  const data = (await resp.json()) as {
    ok?: boolean;
    coverUrl?: string | null;
    coverDataUrl?: string | null;
    album?: string | null;
    syncedLyrics?: string | null;
    plainLyrics?: string | null;
    sources?: string[];
  };
  if (!data.ok) return existing;

  const saved: CachedTrackMetadata = {
    trackId: params.trackId,
    title: params.title,
    artist: params.artist,
    album: data.album || params.album || existing?.album || null,
    coverUrl: data.coverUrl || existing?.coverUrl || null,
    coverDataUrl: data.coverDataUrl || existing?.coverDataUrl || null,
    syncedLyrics: data.syncedLyrics || existing?.syncedLyrics || null,
    plainLyrics: data.plainLyrics || existing?.plainLyrics || null,
    sources: Array.isArray(data.sources) ? data.sources : existing?.sources || [],
    savedAt: Date.now(),
  };
  saveCachedTrackMetadata(saved);
  return saved;
}

export function dataUrlToBytes(dataUrl: string): { bytes: Uint8Array; mime: string } | null {
  const m = dataUrl.match(/^data:([^;]+);base64,([\s\S]+)$/);
  if (!m) return null;
  const bin = atob(m[2]);
  const bytes = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
  return { bytes, mime: m[1] || 'image/jpeg' };
}

function encodeSyncsafe(val: number): Uint8Array {
  return new Uint8Array([
    (val >> 21) & 0x7f,
    (val >> 14) & 0x7f,
    (val >> 7) & 0x7f,
    val & 0x7f,
  ]);
}

function decodeSyncsafe(b: Uint8Array, offset: number): number {
  return (
    ((b[offset] & 0x7f) << 21) |
    ((b[offset + 1] & 0x7f) << 14) |
    ((b[offset + 2] & 0x7f) << 7) |
    (b[offset + 3] & 0x7f)
  );
}

function concatBytes(chunks: Uint8Array[]): Uint8Array {
  const total = chunks.reduce((acc, c) => acc + c.length, 0);
  const out = new Uint8Array(total);
  let pos = 0;
  for (const c of chunks) {
    out.set(c, pos);
    pos += c.length;
  }
  return out;
}

function makeId3Frame(id: string, payload: Uint8Array): Uint8Array {
  const header = new Uint8Array(10);
  for (let i = 0; i < 4; i++) header[i] = id.charCodeAt(i);
  const sz = payload.length;
  header[4] = (sz >>> 24) & 0xff;
  header[5] = (sz >>> 16) & 0xff;
  header[6] = (sz >>> 8) & 0xff;
  header[7] = sz & 0xff;
  return concatBytes([header, payload]);
}

function encodeUtf16LeWithBom(text: string): Uint8Array {
  const out = new Uint8Array(2 + text.length * 2);
  out[0] = 0xff;
  out[1] = 0xfe;
  for (let i = 0; i < text.length; i++) {
    const code = text.charCodeAt(i);
    out[2 + i * 2] = code & 0xff;
    out[2 + i * 2 + 1] = (code >> 8) & 0xff;
  }
  return out;
}

function makeTextFrame(id: string, value: string): Uint8Array {
  return makeId3Frame(id, concatBytes([new Uint8Array([0x01]), encodeUtf16LeWithBom(value)]));
}

/**
 * Pure-TS ID3v2.3 tagger: embeds cover art (APIC) and lyrics (USLT) directly inside an MP3 file.
 */
export function embedId3MetadataInMp3(
  original: Uint8Array,
  meta: {
    title?: string;
    artist?: string;
    album?: string;
    coverBytes?: Uint8Array | null;
    coverMime?: string;
    lyrics?: string | null;
  }
): Uint8Array {
  let audioData = original;
  if (original.length >= 10 && original[0] === 0x49 && original[1] === 0x44 && original[2] === 0x33) {
    const tagSize = decodeSyncsafe(original, 6);
    if (10 + tagSize <= original.length) {
      audioData = original.subarray(10 + tagSize);
    }
  }

  const frames: Uint8Array[] = [];
  if (meta.title) frames.push(makeTextFrame('TIT2', meta.title));
  if (meta.artist) frames.push(makeTextFrame('TPE1', meta.artist));
  if (meta.album) frames.push(makeTextFrame('TALB', meta.album));

  if (meta.coverBytes && meta.coverBytes.length > 0) {
    const mimeStr = meta.coverMime === 'image/png' ? 'image/png' : 'image/jpeg';
    const mimeBytes = new Uint8Array(mimeStr.length);
    for (let i = 0; i < mimeStr.length; i++) mimeBytes[i] = mimeStr.charCodeAt(i);
    const apicPayload = concatBytes([
      new Uint8Array([0x00]),
      mimeBytes,
      new Uint8Array([0x00, 0x03, 0x00]),
      meta.coverBytes,
    ]);
    frames.push(makeId3Frame('APIC', apicPayload));
  }

  if (meta.lyrics && meta.lyrics.trim()) {
    // USLT: encoding=1 (UTF-16), lang='por', empty desc (FF FE 00 00), BOM + lyrics
    const usltPayload = concatBytes([
      new Uint8Array([0x01, 0x70, 0x6f, 0x72, 0xff, 0xfe, 0x00, 0x00]),
      encodeUtf16LeWithBom(meta.lyrics.trim()),
    ]);
    frames.push(makeId3Frame('USLT', usltPayload));
  }

  const body = concatBytes([...frames, new Uint8Array(256)]);
  const header = concatBytes([new Uint8Array([0x49, 0x44, 0x33, 0x03, 0x00, 0x00]), encodeSyncsafe(body.length)]);
  return concatBytes([header, body, audioData]);
}

export function triggerDownload(blob: Blob, filename: string): void {
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  a.remove();
  window.setTimeout(() => URL.revokeObjectURL(url), 4000);
}

export function safeFileStem(name: string): string {
  return (name || 'musica').replace(/[<>:"/\\|?*\x00-\x1f]+/g, '_').trim().slice(0, 80) || 'musica';
}
