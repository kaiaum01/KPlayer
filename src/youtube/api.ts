import type {
  YtAuthStatus,
  YtAuthUser,
  YtChannel,
  YtPlaylist,
  YtQrFlow,
  YtSearchMode,
  YtSkipSegment,
  YtTrack,
} from './types';

function authHeaders(sessionToken: string | null): HeadersInit {
  return sessionToken ? { Authorization: `Bearer ${sessionToken}` } : {};
}

export async function fetchYtAuthStatus(sessionToken: string | null): Promise<YtAuthStatus> {
  const res = await fetch('/api/youtube/auth/status', {
    headers: authHeaders(sessionToken),
    credentials: 'same-origin',
  });
  if (!res.ok) throw new Error('status_failed');
  const data = (await res.json()) as Partial<YtAuthStatus>;
  return {
    configured: Boolean(data.configured),
    searchConfigured: Boolean(data.searchConfigured),
    connected: Boolean(data.connected),
    user: data.user ?? null,
  };
}

export async function startYtQrLogin(): Promise<
  { ok: true; flow: YtQrFlow } | { ok: false; needsSetup?: boolean; error: string }
> {
  const res = await fetch('/api/youtube/auth/device/start', {
    method: 'POST',
    credentials: 'same-origin',
  });
  const data = (await res.json()) as Partial<YtQrFlow> & {
    ok?: boolean;
    needsSetup?: boolean;
    error?: string;
  };
  if (!res.ok || !data.ok || !data.flowId || !data.qrDataUrl || !data.userCode || !data.verificationUrl) {
    return {
      ok: false,
      needsSetup: Boolean(data.needsSetup),
      error: data.error || 'Não foi possível gerar o QR Code de login Google.',
    };
  }
  return {
    ok: true,
    flow: {
      flowId: data.flowId,
      userCode: data.userCode,
      verificationUrl: data.verificationUrl,
      qrDataUrl: data.qrDataUrl,
      expiresIn: Number(data.expiresIn || 1800),
      interval: Number(data.interval || 5),
    },
  };
}

export async function pollYtQrLogin(flowId: string): Promise<{
  status: 'pending' | 'authorized' | 'denied' | 'expired' | 'invalid' | 'error';
  interval?: number;
  sessionToken?: string;
  user?: YtAuthUser;
  error?: string;
}> {
  const res = await fetch(`/api/youtube/auth/device/poll?flowId=${encodeURIComponent(flowId)}`, {
    credentials: 'same-origin',
  });
  const data = (await res.json()) as {
    status?: 'pending' | 'authorized' | 'denied' | 'expired' | 'invalid' | 'error';
    interval?: number;
    sessionToken?: string;
    user?: YtAuthUser;
    error?: string;
  };
  return {
    status: data.status || (res.ok ? 'pending' : 'error'),
    interval: data.interval,
    sessionToken: data.sessionToken,
    user: data.user,
    error: data.error,
  };
}

export async function logoutYtAccount(sessionToken: string | null): Promise<void> {
  await fetch('/api/youtube/auth/logout', {
    method: 'POST',
    headers: {
      ...authHeaders(sessionToken),
      'X-Requested-With': 'KPlayer',
    },
    credentials: 'same-origin',
  }).catch(() => {});
}

export async function fetchYtOEmbed(videoId: string): Promise<YtTrack> {
  const res = await fetch(`/api/youtube/oembed?id=${encodeURIComponent(videoId)}`);
  if (res.ok) {
    const data = (await res.json()) as { ok?: boolean; track?: YtTrack };
    if (data.ok && data.track) return data.track;
  }
  return {
    id: videoId,
    title: `YouTube · ${videoId}`,
    artist: 'YouTube Music',
    thumbnail: `https://i.ytimg.com/vi/${videoId}/hqdefault.jpg`,
  };
}

export async function fetchYtHome(
  mode: YtSearchMode,
  sessionToken: string | null,
  signal?: AbortSignal
): Promise<{ tracks: YtTrack[]; source: 'api' | 'rss'; error?: string }> {
  const params = new URLSearchParams({ mode });
  const res = await fetch(`/api/youtube/home?${params.toString()}`, {
    headers: authHeaders(sessionToken),
    credentials: 'same-origin',
    signal,
  });
  const data = (await res.json().catch(() => ({}))) as {
    tracks?: YtTrack[];
    source?: 'api' | 'rss';
    error?: string;
  };
  if (!res.ok) {
    return { tracks: [], source: 'rss', error: data.error || 'Não foi possível carregar os vídeos.' };
  }
  return {
    tracks: Array.isArray(data.tracks) ? data.tracks : [],
    source: data.source === 'api' ? 'api' : 'rss',
  };
}

export async function searchYtTracks(
  query: string,
  mode: YtSearchMode,
  sessionToken: string | null,
  signal?: AbortSignal
): Promise<{ tracks: YtTrack[]; source?: 'api' | 'public'; error?: string }> {
  const params = new URLSearchParams({ q: query, mode });
  const res = await fetch(`/api/youtube/search?${params.toString()}`, {
    headers: authHeaders(sessionToken),
    credentials: 'same-origin',
    signal,
  });
  const data = (await res.json().catch(() => ({}))) as {
    tracks?: YtTrack[];
    source?: 'api' | 'public';
    error?: string;
  };
  if (!res.ok) {
    return { tracks: [], error: data.error || 'Não foi possível buscar no YouTube.' };
  }
  return {
    tracks: Array.isArray(data.tracks) ? data.tracks : [],
    source: data.source === 'api' ? 'api' : 'public',
  };
}

export async function fetchYtLibrary(sessionToken: string | null): Promise<{
  playlists: YtPlaylist[];
  likedTracks: YtTrack[];
  subscriptions: YtChannel[];
  status: number;
  error?: string;
}> {
  const res = await fetch('/api/youtube/library', {
    headers: authHeaders(sessionToken),
    credentials: 'same-origin',
  });
  const data = (await res.json().catch(() => ({}))) as {
    playlists?: YtPlaylist[];
    likedTracks?: YtTrack[];
    subscriptions?: YtChannel[];
    error?: string;
  };
  if (!res.ok) {
    return {
      playlists: [],
      likedTracks: [],
      subscriptions: [],
      status: res.status,
      error: data.error || 'Não foi possível carregar sua biblioteca.',
    };
  }
  return {
    playlists: Array.isArray(data.playlists) ? data.playlists : [],
    likedTracks: Array.isArray(data.likedTracks) ? data.likedTracks : [],
    subscriptions: Array.isArray(data.subscriptions) ? data.subscriptions : [],
    status: res.status,
  };
}

export async function fetchYtPlaylistTracks(
  playlistId: string,
  sessionToken: string | null
): Promise<{ tracks: YtTrack[]; error?: string }> {
  const res = await fetch(`/api/youtube/playlist?id=${encodeURIComponent(playlistId)}`, {
    headers: authHeaders(sessionToken),
    credentials: 'same-origin',
  });
  const data = (await res.json().catch(() => ({}))) as { tracks?: YtTrack[]; error?: string };
  if (!res.ok) {
    return { tracks: [], error: data.error || 'Não foi possível abrir a playlist.' };
  }
  return { tracks: Array.isArray(data.tracks) ? data.tracks : [] };
}

export async function fetchYtSuggestions(
  query: string,
  region = 'BR',
  signal?: AbortSignal
): Promise<string[]> {
  const q = query.trim();
  if (!q) return [];
  const params = new URLSearchParams({ q, region });
  try {
    const res = await fetch(`/api/youtube/suggest?${params.toString()}`, { signal });
    if (!res.ok) return [];
    const data = (await res.json()) as { suggestions?: unknown };
    return Array.isArray(data.suggestions)
      ? data.suggestions.map((s) => String(s)).filter(Boolean).slice(0, 8)
      : [];
  } catch {
    return [];
  }
}

export async function fetchYtSponsorBlock(
  videoId: string,
  categories = 'sponsor,intro,outro,selfpromo,interaction',
  signal?: AbortSignal
): Promise<YtSkipSegment[]> {
  if (!/^[A-Za-z0-9_-]{11}$/.test(videoId)) return [];
  try {
    const params = new URLSearchParams({ categories });
    const res = await fetch(`/api/youtube/sponsorblock/${encodeURIComponent(videoId)}?${params.toString()}`, {
      signal,
    });
    if (!res.ok) return [];
    const data = (await res.json()) as { segments?: unknown };
    return Array.isArray(data.segments)
      ? data.segments.filter(
          (s): s is YtSkipSegment =>
            Boolean(s) &&
            typeof s === 'object' &&
            typeof (s as YtSkipSegment).startMs === 'number' &&
            typeof (s as YtSkipSegment).endMs === 'number' &&
            typeof (s as YtSkipSegment).category === 'string'
        )
      : [];
  } catch {
    return [];
  }
}

export async function fetchYtChannelFeed(
  channelId: string,
  signal?: AbortSignal
): Promise<YtTrack[]> {
  if (!/^UC[A-Za-z0-9_-]{20,28}$/.test(channelId)) return [];
  try {
    const res = await fetch(`/api/youtube/channel/${encodeURIComponent(channelId)}`, { signal });
    if (!res.ok) return [];
    const data = (await res.json()) as { tracks?: unknown };
    return Array.isArray(data.tracks) ? (data.tracks as YtTrack[]) : [];
  } catch {
    return [];
  }
}
