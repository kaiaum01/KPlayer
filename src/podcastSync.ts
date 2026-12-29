type Episode = { title: string; url: string; ms: number; updated: number };
const KEY = 'kplayer.podcasts.v1';

export function episodeUrl(src: string) {
  if (!src.startsWith('/api/stream?url=')) return '';
  return new URLSearchParams(src.slice(src.indexOf('?'))).get('url') || '';
}

function valid(item: Episode) {
  if (!item || typeof item.title !== 'string' || typeof item.url !== 'string' || item.url.length > 510 ||
      !Number.isSafeInteger(item.ms) || item.ms < -1 || item.ms > 604800000 ||
      !Number.isSafeInteger(item.updated) || item.updated < 0 || item.updated > Date.now() + 300000) return false;
  try {
    const url = new URL(item.url);
    return /^https?:$/.test(url.protocol) && !url.username && !url.password && !/\s/.test(item.url);
  } catch { return false; }
}

export function historyEpisodes(): Episode[] {
  try {
    const entries = JSON.parse(localStorage.getItem(KEY) || '[]');
    return Array.isArray(entries) ? entries.filter(valid).slice(0, 120) : [];
  } catch { return []; }
}

export function mergeEpisodes(input: unknown) {
  if (!Array.isArray(input) || input.length > 120 || !input.every(valid))
    throw new Error('Formato inválido');
  const saved = new Map(historyEpisodes().map(e => [e.url, e]));
  let count = 0;
  for (const {title, url, ms, updated} of input as Episode[]) {
    if ((saved.get(url)?.updated ?? -1) >= updated) continue;
    saved.set(url, {title: title.slice(0, 160), url, ms, updated});
    count++;
  }
  localStorage.setItem(KEY, JSON.stringify([...saved.values()].sort((a,b) => b.updated - a.updated).slice(0,120)));
  return count;
}

let lastUrl = '';
let lastSave = 0;
export function saveEpisode(src: string | undefined, title: string, ms: number, force = false) {
  if (!src) return;
  const url = episodeUrl(src);
  if (!url || (ms !== -1 && ms < 5000)) return;
  const updated = Math.max(Date.now(), lastSave + 1);
  if (!force && lastUrl === url && updated - lastSave < 10000) return;
  try {
    mergeEpisodes([{title, url, ms: Math.floor(ms), updated}]);
    lastUrl = url;
    lastSave = updated;
  } catch { /* Playback remains available when browser storage is disabled. */ }
}
