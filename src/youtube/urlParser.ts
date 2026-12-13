const VIDEO_ID_RE = /^[A-Za-z0-9_-]{11}$/;
const PLAYLIST_ID_RE = /^[A-Za-z0-9_-]{10,128}$/;

export interface ParsedYouTubeInput {
  videoId: string | null;
  playlistId: string | null;
}

const YOUTUBE_HOSTS = new Set([
  'youtube.com',
  'www.youtube.com',
  'm.youtube.com',
  'music.youtube.com',
  'www.youtube-nocookie.com',
]);

export function parseYouTubeInput(raw: string): ParsedYouTubeInput {
  const input = raw.trim();
  if (!input) return { videoId: null, playlistId: null };

  if (VIDEO_ID_RE.test(input)) {
    return { videoId: input, playlistId: null };
  }

  try {
    const url = new URL(input);
    if (url.protocol !== 'https:' && url.protocol !== 'http:') {
      return { videoId: null, playlistId: null };
    }
    const host = url.hostname.toLowerCase();
    const listParam = url.searchParams.get('list');
    const playlistId = listParam && PLAYLIST_ID_RE.test(listParam) ? listParam : null;
    const [, route, id] = url.pathname.split('/');

    let videoCandidate: string | null = null;
    if (host === 'youtu.be') {
      videoCandidate = route || null;
    } else if (YOUTUBE_HOSTS.has(host)) {
      if (route === 'watch') {
        videoCandidate = url.searchParams.get('v');
      } else if (['shorts', 'live', 'embed'].includes(route)) {
        videoCandidate = id || null;
      }
    }

    const videoId = videoCandidate && VIDEO_ID_RE.test(videoCandidate) ? videoCandidate : null;
    return { videoId, playlistId };
  } catch {
    return { videoId: null, playlistId: null };
  }
}

export function getThumbnailUrl(videoId: string): string {
  return `https://i.ytimg.com/vi/${videoId}/hqdefault.jpg`;
}

export function safeExternalUrl(raw: string, fallback: string): string {
  try {
    const url = new URL(raw);
    if (url.protocol === 'https:' || url.protocol === 'http:') return url.toString();
    return fallback;
  } catch {
    return fallback;
  }
}
