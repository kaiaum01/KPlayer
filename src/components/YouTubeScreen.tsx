import { forwardRef, useCallback, useEffect, useImperativeHandle, useRef, useState } from 'react';
import {
  ArrowLeft,
  Clock3,
  Heart,
  Home,
  Library,
  ListMusic,
  Loader2,
  LogOut,
  Music2,
  Play,
  QrCode,
  RefreshCw,
  Search,
  Shuffle,
  Video,
} from 'lucide-react';
import { HeaderBar } from './HeaderBar';
import { FooterBar, rgbToRgba, themeHairline } from './R36SIcons';
import type { R36SButton } from './R36SControls';
import { tr } from '../i18n';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';
import {
  fetchYtAuthStatus,
  fetchYtHome,
  fetchYtLibrary,
  fetchYtPlaylistTracks,
  logoutYtAccount,
  searchYtTracks,
} from '../youtube/api';
import { QrLoginModal } from '../youtube/QrLoginModal';
import type {
  YtAuthStatus,
  YtAuthUser,
  YtChannel,
  YtPlaylist,
  YtSearchMode,
  YtTab,
  YtTrack,
} from '../youtube/types';

const RECENT_STORAGE_KEY = 'kplayer_ytmusic_recent_v1';
const MAX_RECENT_TRACKS = 16;

export interface YouTubeScreenHandle {
  handleButton: (btn: R36SButton) => void;
}

interface Props {
  theme: KpTheme;
  language: LanguageCode;
  locationLabel: string;
  toast?: string | null;
  onBack: () => void;
  onPlayMusic: (tracks: YtTrack[], startIndex: number) => void;
  onPlayVideo: (track: YtTrack) => void;
}

function loadRecentTracks(): YtTrack[] {
  try {
    const raw = window.localStorage.getItem(RECENT_STORAGE_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw) as unknown;
    if (!Array.isArray(parsed)) return [];
    return parsed
      .filter(
        (item): item is YtTrack =>
          Boolean(item) &&
          typeof item === 'object' &&
          typeof (item as YtTrack).id === 'string' &&
          typeof (item as YtTrack).title === 'string'
      )
      .slice(0, MAX_RECENT_TRACKS);
  } catch {
    return [];
  }
}

function saveRecentTracks(tracks: YtTrack[]): void {
  try {
    window.localStorage.setItem(RECENT_STORAGE_KEY, JSON.stringify(tracks.slice(0, MAX_RECENT_TRACKS)));
  } catch {
    // Ignore storage quota errors
  }
}

export const YouTubeScreen = forwardRef<YouTubeScreenHandle, Props>(function YouTubeScreen(
  { theme, language, locationLabel, toast, onBack, onPlayMusic, onPlayVideo },
  ref
) {
  const [tab, setTab] = useState<YtTab>('home');
  const [homeMode, setHomeMode] = useState<YtSearchMode>('music');

  // Session token stays strictly in React memory (never persisted to localStorage)
  const [sessionToken, setSessionToken] = useState<string | null>(null);
  const [authStatus, setAuthStatus] = useState<YtAuthStatus>({
    configured: false,
    searchConfigured: false,
    connected: false,
    user: null,
  });
  const [qrOpen, setQrOpen] = useState(false);

  // Public Home Feeds (loaded automatically WITHOUT login!)
  const [homeMusic, setHomeMusic] = useState<YtTrack[]>([]);
  const [homeVideos, setHomeVideos] = useState<YtTrack[]>([]);
  const [homeLoading, setHomeLoading] = useState(false);
  const [homeError, setHomeError] = useState<string | null>(null);
  const [homeReloadTick, setHomeReloadTick] = useState(0);

  // Search state (searches real YouTube catalog by song/artist/video name)
  const [searchQuery, setSearchQuery] = useState('');
  const [searchMode, setSearchMode] = useState<YtSearchMode>('music');
  const [searchResults, setSearchResults] = useState<YtTrack[]>([]);
  const [searchLoading, setSearchLoading] = useState(false);
  const [searchError, setSearchError] = useState<string | null>(null);
  const [hasSearched, setHasSearched] = useState(false);

  // Library state
  const [playlists, setPlaylists] = useState<YtPlaylist[]>([]);
  const [likedTracks, setLikedTracks] = useState<YtTrack[]>([]);
  const [subscriptions, setSubscriptions] = useState<YtChannel[]>([]);
  const [libraryLoading, setLibraryLoading] = useState(false);
  const [libraryError, setLibraryError] = useState<string | null>(null);
  const [selectedPlaylist, setSelectedPlaylist] = useState<YtPlaylist | null>(null);
  const [playlistTracks, setPlaylistTracks] = useState<YtTrack[]>([]);
  const [playlistLoading, setPlaylistLoading] = useState(false);

  // Local history (track metadata only, no tokens)
  const [recentTracks, setRecentTracks] = useState<YtTrack[]>(() => loadRecentTracks());
  const [inlineMsg, setInlineMsg] = useState<string | null>(null);
  const searchAbortRef = useRef<AbortController | null>(null);

  const notify = useCallback((msg: string) => {
    setInlineMsg(msg);
    window.setTimeout(() => {
      setInlineMsg((prev) => (prev === msg ? null : prev));
    }, 2800);
  }, []);

  const pushRecent = useCallback((track: YtTrack) => {
    setRecentTracks((prev) => {
      const next = [track, ...prev.filter((t) => t.id !== track.id)].slice(0, MAX_RECENT_TRACKS);
      saveRecentTracks(next);
      return next;
    });
  }, []);

  const launchMusic = useCallback(
    (list: YtTrack[], idx: number) => {
      const target = list[idx];
      if (!target) return;
      pushRecent(target);
      onPlayMusic(list, idx);
    },
    [onPlayMusic, pushRecent]
  );

  const launchVideo = useCallback(
    (track: YtTrack) => {
      pushRecent(track);
      onPlayVideo(track);
    },
    [onPlayVideo, pushRecent]
  );

  // Load initial backend configuration status
  useEffect(() => {
    let active = true;
    fetchYtAuthStatus(sessionToken)
      .then((status) => {
        if (active) setAuthStatus(status);
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, [sessionToken]);

  // Load real YouTube Home feeds immediately (even WITHOUT login!)
  useEffect(() => {
    const controller = new AbortController();
    setHomeLoading(true);
    setHomeError(null);

    Promise.all([
      fetchYtHome('music', sessionToken, controller.signal),
      fetchYtHome('video', sessionToken, controller.signal),
    ])
      .then(([musicRes, videoRes]) => {
        if (controller.signal.aborted) return;
        setHomeMusic(musicRes.tracks);
        setHomeVideos(videoRes.tracks);
        if (!musicRes.tracks.length && !videoRes.tracks.length) {
          setHomeError(tr('Não foi possível carregar os vídeos agora.', language));
        }
      })
      .catch(() => {
        if (!controller.signal.aborted) {
          setHomeError(tr('Não foi possível carregar os vídeos agora.', language));
        }
      })
      .finally(() => {
        if (!controller.signal.aborted) setHomeLoading(false);
      });

    return () => controller.abort();
  }, [sessionToken, homeReloadTick, language]);

  const loadLibrary = useCallback(async (token: string) => {
    setLibraryLoading(true);
    setLibraryError(null);
    const data = await fetchYtLibrary(token);
    setLibraryLoading(false);
    if (data.status === 401) {
      setSessionToken(null);
      setAuthStatus((prev) => ({ ...prev, connected: false, user: null }));
      setLibraryError(data.error || 'Sessão expirada.');
      return;
    }
    if (data.error) {
      setLibraryError(data.error);
      return;
    }
    setPlaylists(data.playlists);
    setLikedTracks(data.likedTracks);
    setSubscriptions(data.subscriptions);
  }, []);

  const handleAuthorized = useCallback(
    (token: string, user: YtAuthUser) => {
      setSessionToken(token);
      setAuthStatus((prev) => ({ ...prev, connected: true, searchConfigured: true, user }));
      setQrOpen(false);
      notify(`${tr('Conectado como', language)} ${user.name}`);
      void loadLibrary(token);
      setTab('library');
    },
    [language, loadLibrary, notify]
  );

  const handleLogout = useCallback(async () => {
    await logoutYtAccount(sessionToken);
    setSessionToken(null);
    setPlaylists([]);
    setLikedTracks([]);
    setSubscriptions([]);
    setSelectedPlaylist(null);
    setPlaylistTracks([]);
    setAuthStatus((prev) => ({ ...prev, connected: false, user: null }));
    notify(tr('Conta Google desconectada.', language));
  }, [language, notify, sessionToken]);

  const openPlaylist = useCallback(
    async (playlist: YtPlaylist) => {
      setSelectedPlaylist(playlist);
      setPlaylistTracks([]);
      setPlaylistLoading(true);
      const res = await fetchYtPlaylistTracks(playlist.id, sessionToken);
      setPlaylistLoading(false);
      if (res.error) {
        notify(res.error);
        return;
      }
      setPlaylistTracks(res.tracks);
    },
    [notify, sessionToken]
  );

  const runSearch = useCallback(
    async (rawQuery: string, targetMode: YtSearchMode) => {
      const q = rawQuery.trim();
      if (!q) return;

      searchAbortRef.current?.abort();
      const controller = new AbortController();
      searchAbortRef.current = controller;

      setSearchLoading(true);
      setSearchError(null);
      setHasSearched(true);
      const res = await searchYtTracks(q, targetMode, sessionToken, controller.signal);
      if (controller.signal.aborted) return;
      setSearchLoading(false);
      if (res.error) {
        setSearchError(res.error);
        setSearchResults([]);
        return;
      }
      setSearchResults(res.tracks);
      if (res.tracks.length === 0) {
        setSearchError(tr('Nenhum resultado encontrado para essa busca.', language));
      }
    },
    [language, sessionToken]
  );

  const handleHomeSearchSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    const q = searchQuery.trim();
    if (!q) return;
    setSearchMode(homeMode);
    setTab('search');
    await runSearch(q, homeMode);
  };

  const handleSearchSubmit = async (e?: React.FormEvent) => {
    e?.preventDefault();
    await runSearch(searchQuery, searchMode);
  };

  const goBack = useCallback(() => {
    if (qrOpen) {
      setQrOpen(false);
      return;
    }
    if (tab === 'library' && selectedPlaylist) {
      setSelectedPlaylist(null);
      setPlaylistTracks([]);
      return;
    }
    onBack();
  }, [onBack, qrOpen, selectedPlaylist, tab]);

  useImperativeHandle(
    ref,
    () => ({
      handleButton: (btn: R36SButton) => {
        if (btn === 'A') {
          goBack();
        } else if (btn === 'L1') {
          const order: YtTab[] = ['home', 'search', 'library'];
          setTab((cur) => order[(order.indexOf(cur) - 1 + order.length) % order.length]);
        } else if (btn === 'R1') {
          const order: YtTab[] = ['home', 'search', 'library'];
          setTab((cur) => order[(order.indexOf(cur) + 1) % order.length]);
        }
      },
    }),
    [goBack]
  );

  const navItems: Array<{ id: YtTab; label: string; icon: typeof Home }> = [
    { id: 'home', label: tr('Início', language), icon: Home },
    { id: 'search', label: tr('Buscar', language), icon: Search },
    { id: 'library', label: tr('Biblioteca', language), icon: Library },
  ];

  const activeFeed = homeMode === 'music' ? homeMusic : homeVideos;

  const renderFeedCard = (track: YtTrack, idx: number, list: YtTrack[], defaultMode: YtSearchMode) => (
    <div
      key={`${defaultMode}-${track.id}`}
      className="group rounded-xl p-2 flex flex-col gap-2 cursor-pointer transition-colors hover:brightness-110"
      style={{
        backgroundColor: theme.panel,
        border: `1px solid ${themeHairline(theme)}`,
      }}
      onClick={() => (defaultMode === 'music' ? launchMusic(list, idx) : launchVideo(track))}
    >
      <div className="relative aspect-video w-full rounded-lg overflow-hidden bg-black/40">
        <img
          src={track.thumbnail}
          alt={track.title}
          referrerPolicy="no-referrer"
          loading="lazy"
          className="w-full h-full object-cover"
        />
        <div
          aria-hidden
          className="absolute inset-0 bg-gradient-to-t from-black/70 via-transparent to-transparent opacity-0 group-hover:opacity-100 transition-opacity flex items-center justify-center"
        >
          <span
            className="w-10 h-10 rounded-full flex items-center justify-center shadow-lg"
            style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
          >
            <Play size={18} className="ml-0.5" />
          </span>
        </div>
        {track.duration && (
          <span className="absolute bottom-1.5 right-1.5 px-1.5 py-0.5 rounded bg-black/80 text-[10px] font-semibold text-white tabular-nums">
            {track.duration}
          </span>
        )}
      </div>

      <div className="min-w-0 flex items-start justify-between gap-2">
        <div className="min-w-0 flex-1">
          <div className="text-xs font-bold leading-snug line-clamp-2">{track.title}</div>
          <div className="text-[11px] truncate mt-0.5" style={{ color: theme.muted }}>
            {track.artist}
          </div>
        </div>
        <button
          type="button"
          title={defaultMode === 'music' ? tr('Abrir no player de vídeo', language) : tr('Ouvir no player de música', language)}
          aria-label={defaultMode === 'music' ? tr('Abrir no player de vídeo', language) : tr('Ouvir no player de música', language)}
          onClick={(e) => {
            e.stopPropagation();
            if (defaultMode === 'music') launchVideo(track);
            else launchMusic(list, idx);
          }}
          className="shrink-0 min-h-[30px] min-w-[30px] rounded-lg flex items-center justify-center cursor-pointer hover:brightness-125"
          style={{ backgroundColor: theme.elevated, color: theme.accent }}
        >
          {defaultMode === 'music' ? <Video size={13} /> : <Music2 size={13} />}
        </button>
      </div>
    </div>
  );

  const renderTrackRow = (track: YtTrack, idx: number, list: YtTrack[], defaultMode: YtSearchMode) => (
    <div
      key={`${defaultMode}-${track.id}-${idx}`}
      className="flex items-center gap-3 px-3 py-2 rounded-xl cursor-pointer transition-colors hover:bg-white/5"
      onClick={() => (defaultMode === 'music' ? launchMusic(list, idx) : launchVideo(track))}
    >
      <div className="relative w-12 aspect-video rounded-md overflow-hidden shrink-0 bg-black/30">
        <img
          src={track.thumbnail}
          alt=""
          referrerPolicy="no-referrer"
          className="w-full h-full object-cover"
        />
      </div>
      <div className="min-w-0 flex-1">
        <div className="text-xs font-semibold truncate">{track.title}</div>
        <div className="text-[11px] truncate" style={{ color: theme.muted }}>
          {track.artist}
          {track.duration ? ` · ${track.duration}` : ''}
        </div>
      </div>
      <button
        type="button"
        onClick={(e) => {
          e.stopPropagation();
          launchMusic(list, idx);
        }}
        title={tr('Ouvir no player de música', language)}
        aria-label={tr('Ouvir no player de música', language)}
        className="min-h-[32px] min-w-[32px] flex items-center justify-center rounded-lg hover:bg-white/10 cursor-pointer shrink-0"
        style={{ color: defaultMode === 'music' ? theme.accent : theme.muted }}
      >
        <Music2 size={14} />
      </button>
      <button
        type="button"
        onClick={(e) => {
          e.stopPropagation();
          launchVideo(track);
        }}
        title={tr('Abrir no player de vídeo', language)}
        aria-label={tr('Abrir no player de vídeo', language)}
        className="min-h-[32px] min-w-[32px] flex items-center justify-center rounded-lg hover:bg-white/10 cursor-pointer shrink-0"
        style={{ color: defaultMode === 'video' ? theme.accent : theme.muted }}
      >
        <Video size={14} />
      </button>
    </div>
  );

  return (
    <div
      className="flex h-full w-full flex-col relative overflow-hidden"
      style={{ backgroundColor: theme.bg, color: theme.text }}
    >
      <HeaderBar theme={theme} section="YouTube Music" location={locationLabel} />

      <div className="flex shrink-0 justify-center bg-black py-1">
        <img src="/kplayer-youtube.svg" alt="K Player YouTube" width="300" height="56"
          className="block w-auto max-w-[90%] h-[clamp(36px,10vh,80px)] object-contain" />
      </div>

      {/* Workspace Toolbar: Back + Segmented Tabs + Google QR Account */}
      <div
        className="flex items-center justify-between gap-2 px-3 py-2 shrink-0 flex-wrap"
        style={{ borderBottom: `1px solid ${themeHairline(theme)}`, backgroundColor: theme.panel }}
      >
        <div className="flex items-center gap-2 min-w-0">
          <button
            type="button"
            onClick={goBack}
            aria-label={tr('Voltar', language)}
            className="min-h-[36px] px-2.5 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer shrink-0"
            style={{ backgroundColor: theme.elevated, color: theme.text }}
          >
            <ArrowLeft size={14} />
            <span className="hidden @min-[480px]:inline">{tr('Voltar', language)}</span>
          </button>

          <nav
            aria-label="YouTube Music"
            className="inline-flex items-center gap-1 p-1 rounded-lg"
            style={{ backgroundColor: theme.bg }}
          >
            {navItems.map((item) => {
              const Icon = item.icon;
              const active = tab === item.id;
              return (
                <button
                  key={item.id}
                  type="button"
                  onClick={() => setTab(item.id)}
                  className="min-h-[32px] px-2.5 rounded-md inline-flex items-center gap-1.5 text-xs font-semibold whitespace-nowrap shrink-0 cursor-pointer transition-colors"
                  style={
                    active
                      ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                      : { color: theme.muted }
                  }
                >
                  <Icon size={13} />
                  <span className="hidden @min-[460px]:inline">{item.label}</span>
                </button>
              );
            })}
          </nav>
        </div>

        <div className="flex items-center gap-2 shrink-0">
          {authStatus.connected && authStatus.user ? (
            <div className="flex items-center gap-2">
              {authStatus.user.avatarUrl ? (
                <img
                  src={authStatus.user.avatarUrl}
                  alt={authStatus.user.name}
                  referrerPolicy="no-referrer"
                  className="w-7 h-7 rounded-full object-cover"
                />
              ) : (
                <div
                  className="w-7 h-7 rounded-full flex items-center justify-center text-xs font-bold"
                  style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                >
                  {authStatus.user.name.slice(0, 1).toUpperCase()}
                </div>
              )}
              <span className="text-xs font-semibold truncate max-w-[110px] hidden @min-[560px]:inline">
                {authStatus.user.name}
              </span>
              <button
                type="button"
                onClick={() => void handleLogout()}
                aria-label={tr('Sair', language)}
                title={tr('Sair', language)}
                className="min-h-[34px] min-w-[34px] rounded-lg flex items-center justify-center cursor-pointer hover:brightness-125"
                style={{ backgroundColor: theme.elevated, color: theme.muted }}
              >
                <LogOut size={14} />
              </button>
            </div>
          ) : (
            <button
              type="button"
              onClick={() => setQrOpen(true)}
              className="min-h-[36px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-bold cursor-pointer whitespace-nowrap"
              style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
            >
              <QrCode size={14} />
              <span>{tr('Entrar com QR', language)}</span>
            </button>
          )}
        </div>
      </div>

      {/* Main Content Area */}
      <div className="flex-1 min-h-0 flex flex-col overflow-hidden">
        {/* HOME TAB: Real public Music & Video cards without login */}
        {tab === 'home' && (
          <div className="flex-1 overflow-y-auto p-3.5">
            <div className="mx-auto w-full max-w-[1040px] flex flex-col gap-4">
              {/* Top Quick Link Launcher + Mode Switcher */}
              <div className="flex flex-col @min-[680px]:flex-row items-stretch @min-[680px]:items-center gap-2">
                <div
                  className="inline-flex items-center gap-1 p-1 rounded-xl shrink-0 self-start"
                  style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                >
                  <button
                    type="button"
                    onClick={() => setHomeMode('music')}
                    className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap"
                    style={
                      homeMode === 'music'
                        ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                        : { color: theme.muted }
                    }
                  >
                    <Music2 size={14} />
                    {tr('Músicas', language)}
                  </button>
                  <button
                    type="button"
                    onClick={() => setHomeMode('video')}
                    className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap"
                    style={
                      homeMode === 'video'
                        ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                        : { color: theme.muted }
                    }
                  >
                    <Video size={14} />
                    {tr('Vídeos', language)}
                  </button>
                </div>

                <form className="flex-1 flex gap-2 min-w-0" onSubmit={(e) => void handleHomeSearchSubmit(e)}>
                  <input
                    value={searchQuery}
                    maxLength={140}
                    aria-label={tr('Buscar música, artista ou vídeo', language)}
                    placeholder={tr('Buscar música, artista ou vídeo...', language)}
                    onChange={(e) => {
                      setSearchQuery(e.target.value);
                      setSearchError(null);
                    }}
                    className="min-w-0 flex-1 min-h-[42px] rounded-xl px-3.5 text-xs outline-none"
                    style={{
                      backgroundColor: theme.panel,
                      color: theme.text,
                      border: `1px solid ${themeHairline(theme)}`,
                    }}
                  />
                  <button
                    type="submit"
                    disabled={!searchQuery.trim() || searchLoading}
                    className="min-h-[42px] px-4 rounded-xl inline-flex items-center gap-1.5 text-xs font-bold cursor-pointer disabled:opacity-50 shrink-0"
                    style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                  >
                    {searchLoading ? <Loader2 size={14} className="animate-spin" /> : <Search size={14} />}
                    <span>{tr('Buscar', language)}</span>
                  </button>
                </form>
              </div>

              {/* Primary Live Feed Grid */}
              <section className="flex flex-col gap-2.5">
                <div className="flex items-center justify-between gap-2">
                  <div>
                    <h1 className="text-base font-bold tracking-tight">
                      {homeMode === 'music' ? tr('Músicas em destaque', language) : tr('Vídeos em destaque', language)}
                    </h1>
                    <p className="text-[11px]" style={{ color: theme.muted }}>
                      {homeMode === 'music'
                        ? tr('Abre no player de música nativo do KPlayer', language)
                        : tr('Abre no player de vídeo nativo do KPlayer', language)}
                    </p>
                  </div>
                  <div className="flex items-center gap-2 shrink-0">
                    {homeMode === 'music' && activeFeed.length > 0 && (
                      <button
                        type="button"
                        onClick={() => launchMusic(activeFeed, 0)}
                        className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-bold cursor-pointer"
                        style={{ backgroundColor: rgbToRgba(theme.accent, 0.16), color: theme.accent }}
                      >
                        <Play size={13} />
                        {tr('Tocar tudo', language)}
                      </button>
                    )}
                    <button
                      type="button"
                      onClick={() => setHomeReloadTick((t) => t + 1)}
                      aria-label={tr('Atualizar', language)}
                      className="min-h-[34px] min-w-[34px] rounded-lg flex items-center justify-center cursor-pointer hover:brightness-125"
                      style={{ backgroundColor: theme.panel, color: theme.muted }}
                    >
                      <RefreshCw size={14} className={homeLoading ? 'animate-spin' : ''} />
                    </button>
                  </div>
                </div>

                {homeLoading && activeFeed.length === 0 ? (
                  <div className="py-12 flex justify-center">
                    <Loader2 size={26} className="animate-spin" style={{ color: theme.accent }} />
                  </div>
                ) : homeError && activeFeed.length === 0 ? (
                  <div
                    className="rounded-xl p-5 text-center flex flex-col items-center gap-2 text-xs"
                    style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                  >
                    <p>{homeError}</p>
                    <button
                      type="button"
                      onClick={() => setHomeReloadTick((t) => t + 1)}
                      className="min-h-[36px] px-4 rounded-lg font-bold cursor-pointer"
                      style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                    >
                      {tr('Tentar novamente', language)}
                    </button>
                  </div>
                ) : (
                  <div className="grid grid-cols-2 @min-[560px]:grid-cols-3 @min-[820px]:grid-cols-4 gap-3">
                    {activeFeed.map((t, idx) => renderFeedCard(t, idx, activeFeed, homeMode))}
                  </div>
                )}
              </section>

              {/* Recently Played */}
              {recentTracks.length > 0 && (
                <section className="flex flex-col gap-2 pt-1">
                  <h2 className="text-sm font-bold flex items-center gap-1.5">
                    <Clock3 size={14} style={{ color: theme.muted }} />
                    {tr('Ouvidas recentemente', language)}
                  </h2>
                  <div className="grid grid-cols-1 @min-[620px]:grid-cols-2 gap-1">
                    {recentTracks.slice(0, 6).map((t, idx) => renderTrackRow(t, idx, recentTracks, homeMode))}
                  </div>
                </section>
              )}
            </div>
          </div>
        )}

        {/* SEARCH TAB */}
        {tab === 'search' && (
          <div className="flex-1 overflow-y-auto p-3.5">
            <div className="mx-auto w-full max-w-[920px] flex flex-col gap-4">
              <form className="flex flex-col @min-[520px]:flex-row gap-2" onSubmit={(e) => void handleSearchSubmit(e)}>
                <div className="flex-1 flex gap-2">
                  <input
                    value={searchQuery}
                    maxLength={140}
                    onChange={(e) => {
                      setSearchQuery(e.target.value);
                      setSearchError(null);
                    }}
                    placeholder={tr('Buscar música, artista ou vídeo...', language)}
                    aria-label={tr('Buscar', language)}
                    className="min-w-0 flex-1 min-h-[42px] rounded-xl px-3.5 text-sm outline-none"
                    style={{
                      backgroundColor: theme.panel,
                      color: theme.text,
                      border: `1px solid ${themeHairline(theme)}`,
                    }}
                  />
                  <button
                    type="submit"
                    disabled={!searchQuery.trim() || searchLoading}
                    className="min-h-[42px] px-4 rounded-xl inline-flex items-center gap-1.5 text-xs font-bold cursor-pointer disabled:opacity-50"
                    style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                  >
                    {searchLoading ? <Loader2 size={15} className="animate-spin" /> : <Search size={15} />}
                    <span>{tr('Buscar', language)}</span>
                  </button>
                </div>

                <div
                  className="inline-flex items-center gap-1 p-1 rounded-xl shrink-0 self-start"
                  style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                >
                  <button
                    type="button"
                    onClick={() => {
                      setSearchMode('music');
                      if (searchQuery.trim() && hasSearched) void runSearch(searchQuery, 'music');
                    }}
                    className="min-h-[32px] px-3 rounded-lg inline-flex items-center gap-1 text-xs font-semibold cursor-pointer"
                    style={
                      searchMode === 'music'
                        ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                        : { color: theme.muted }
                    }
                  >
                    <Music2 size={13} />
                    {tr('Músicas', language)}
                  </button>
                  <button
                    type="button"
                    onClick={() => {
                      setSearchMode('video');
                      if (searchQuery.trim() && hasSearched) void runSearch(searchQuery, 'video');
                    }}
                    className="min-h-[32px] px-3 rounded-lg inline-flex items-center gap-1 text-xs font-semibold cursor-pointer"
                    style={
                      searchMode === 'video'
                        ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                        : { color: theme.muted }
                    }
                  >
                    <Video size={13} />
                    {tr('Vídeos', language)}
                  </button>
                </div>
              </form>

              {searchLoading && (
                <div className="py-12 flex justify-center">
                  <Loader2 size={26} className="animate-spin" style={{ color: theme.accent }} />
                </div>
              )}

              {!searchLoading && searchError && (
                <div
                  className="rounded-xl p-4 text-xs"
                  style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                >
                  <p role="alert" style={{ color: theme.text }}>
                    {searchError}
                  </p>
                </div>
              )}

              {!searchLoading && searchResults.length > 0 && (
                <div className="flex flex-col gap-1">
                  <div className="flex items-center justify-between px-1 pb-1 text-xs" style={{ color: theme.muted }}>
                    <span className="tabular-nums">{searchResults.length} {tr('resultados', language)}</span>
                    {searchMode === 'music' && (
                      <button
                        type="button"
                        onClick={() => launchMusic(searchResults, 0)}
                        className="font-semibold cursor-pointer"
                        style={{ color: theme.accent }}
                      >
                        {tr('Tocar fila', language)}
                      </button>
                    )}
                  </div>
                  {searchResults.map((track, idx) => renderTrackRow(track, idx, searchResults, searchMode))}
                </div>
              )}

              {!searchLoading && !searchError && searchResults.length === 0 && (
                <div className="py-12 text-center text-xs" style={{ color: theme.muted }}>
                  {tr('Digite o nome de uma música, artista ou vídeo para pesquisar.', language)}
                </div>
              )}
            </div>
          </div>
        )}

        {/* LIBRARY TAB */}
        {tab === 'library' && (
          <div className="flex-1 overflow-y-auto p-3.5">
            <div className="mx-auto w-full max-w-[920px] flex flex-col gap-5">
              {!authStatus.connected ? (
                <div
                  className="rounded-2xl p-6 text-center flex flex-col items-center gap-3"
                  style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                >
                  <QrCode size={40} style={{ color: theme.accent }} />
                  <h2 className="text-base font-bold">{tr('Conecte sua conta Google', language)}</h2>
                  <p className="text-xs max-w-sm" style={{ color: theme.muted }}>
                    {tr('Faça login por QR Code para sincronizar suas playlists, músicas curtidas e canais do YouTube Music.', language)}
                  </p>
                  <button
                    type="button"
                    onClick={() => setQrOpen(true)}
                    className="min-h-[42px] px-5 rounded-xl inline-flex items-center gap-2 text-xs font-bold cursor-pointer"
                    style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                  >
                    <QrCode size={15} />
                    {tr('Entrar com QR', language)}
                  </button>
                </div>
              ) : selectedPlaylist ? (
                <div className="flex flex-col gap-3">
                  <div className="flex items-center justify-between gap-3 flex-wrap">
                    <div className="flex items-center gap-3 min-w-0">
                      <button
                        type="button"
                        onClick={() => {
                          setSelectedPlaylist(null);
                          setPlaylistTracks([]);
                        }}
                        className="min-h-[36px] min-w-[36px] rounded-lg flex items-center justify-center cursor-pointer"
                        style={{ backgroundColor: theme.panel }}
                        aria-label={tr('Voltar', language)}
                      >
                        <ArrowLeft size={16} />
                      </button>
                      <div className="min-w-0">
                        <h2 className="text-base font-bold truncate">{selectedPlaylist.title}</h2>
                        <p className="text-xs" style={{ color: theme.muted }}>
                          {selectedPlaylist.owner || 'YouTube Music'} · {playlistTracks.length} {tr('faixas', language)}
                        </p>
                      </div>
                    </div>
                    {playlistTracks.length > 0 && (
                      <div className="flex items-center gap-2">
                        <button
                          type="button"
                          onClick={() => launchMusic(playlistTracks, 0)}
                          className="min-h-[38px] px-4 rounded-xl inline-flex items-center gap-1.5 text-xs font-bold cursor-pointer"
                          style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                        >
                          <Play size={14} />
                          {tr('Tocar tudo', language)}
                        </button>
                        <button
                          type="button"
                          onClick={() => {
                            const shuffled = [...playlistTracks].sort(() => Math.random() - 0.5);
                            launchMusic(shuffled, 0);
                          }}
                          className="min-h-[38px] px-3 rounded-xl inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer"
                          style={{ backgroundColor: theme.panel, color: theme.text }}
                        >
                          <Shuffle size={14} />
                          {tr('Aleatório', language)}
                        </button>
                      </div>
                    )}
                  </div>

                  {playlistLoading ? (
                    <div className="py-10 flex justify-center">
                      <Loader2 size={24} className="animate-spin" style={{ color: theme.accent }} />
                    </div>
                  ) : (
                    <div className="flex flex-col gap-1">
                      {playlistTracks.map((t, i) => renderTrackRow(t, i, playlistTracks, 'music'))}
                    </div>
                  )}
                </div>
              ) : libraryLoading ? (
                <div className="py-12 flex justify-center">
                  <Loader2 size={26} className="animate-spin" style={{ color: theme.accent }} />
                </div>
              ) : libraryError ? (
                <div className="rounded-xl p-4 text-xs text-rose-400" style={{ backgroundColor: theme.panel }}>
                  {libraryError}
                </div>
              ) : (
                <>
                  <section className="flex flex-col gap-2.5">
                    <h2 className="text-sm font-bold flex items-center gap-1.5">
                      <ListMusic size={15} style={{ color: theme.accent }} />
                      {tr('Suas playlists', language)}
                    </h2>
                    {playlists.length === 0 ? (
                      <p className="text-xs" style={{ color: theme.muted }}>
                        {tr('Nenhuma playlist encontrada nesta conta.', language)}
                      </p>
                    ) : (
                      <div className="grid grid-cols-2 @min-[620px]:grid-cols-3 @min-[820px]:grid-cols-4 gap-3">
                        {playlists.map((pl) => (
                          <button
                            key={pl.id}
                            type="button"
                            onClick={() => void openPlaylist(pl)}
                            className="text-left rounded-xl p-2.5 flex flex-col gap-2 cursor-pointer transition-colors hover:brightness-110"
                            style={{
                              backgroundColor: theme.panel,
                              border: `1px solid ${themeHairline(theme)}`,
                            }}
                          >
                            <div className="aspect-square w-full rounded-lg overflow-hidden bg-black/30 flex items-center justify-center">
                              {pl.thumbnail ? (
                                <img
                                  src={pl.thumbnail}
                                  alt={pl.title}
                                  referrerPolicy="no-referrer"
                                  className="w-full h-full object-cover"
                                />
                              ) : (
                                <ListMusic size={28} style={{ color: theme.muted }} />
                              )}
                            </div>
                            <div className="min-w-0">
                              <div className="text-xs font-bold truncate">{pl.title}</div>
                              <div className="text-[11px] tabular-nums truncate" style={{ color: theme.muted }}>
                                {pl.itemCount} {tr('itens', language)}
                              </div>
                            </div>
                          </button>
                        ))}
                      </div>
                    )}
                  </section>

                  {likedTracks.length > 0 && (
                    <section className="flex flex-col gap-2">
                      <div className="flex items-center justify-between">
                        <h2 className="text-sm font-bold flex items-center gap-1.5">
                          <Heart size={15} style={{ color: theme.accent }} />
                          {tr('Músicas curtidas', language)}
                        </h2>
                        <button
                          type="button"
                          onClick={() => launchMusic(likedTracks, 0)}
                          className="text-xs font-semibold cursor-pointer"
                          style={{ color: theme.accent }}
                        >
                          {tr('Tocar tudo', language)}
                        </button>
                      </div>
                      <div className="flex flex-col gap-1">
                        {likedTracks.map((t, i) => renderTrackRow(t, i, likedTracks, 'music'))}
                      </div>
                    </section>
                  )}

                  {subscriptions.length > 0 && (
                    <section className="flex flex-col gap-2">
                      <h2 className="text-sm font-bold">{tr('Canais inscritos', language)}</h2>
                      <div className="grid grid-cols-2 @min-[580px]:grid-cols-4 gap-2">
                        {subscriptions.map((ch) => (
                          <div
                            key={ch.id}
                            className="flex items-center gap-2 p-2 rounded-xl"
                            style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                          >
                            {ch.thumbnail ? (
                              <img
                                src={ch.thumbnail}
                                alt={ch.title}
                                referrerPolicy="no-referrer"
                                className="w-8 h-8 rounded-full object-cover shrink-0"
                              />
                            ) : (
                              <div className="w-8 h-8 rounded-full bg-white/10 shrink-0" />
                            )}
                            <span className="text-xs font-medium truncate">{ch.title}</span>
                          </div>
                        ))}
                      </div>
                    </section>
                  )}
                </>
              )}
            </div>
          </div>
        )}
      </div>

      {qrOpen && (
        <QrLoginModal
          theme={theme}
          language={language}
          configured={authStatus.configured}
          onClose={() => setQrOpen(false)}
          onAuthorized={handleAuthorized}
        />
      )}

      <FooterBar theme={theme} toast={inlineMsg || toast} hints={[]} />
    </div>
  );
});
