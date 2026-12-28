import { forwardRef, useCallback, useEffect, useImperativeHandle, useMemo, useRef, useState } from 'react';
import {
  ArrowLeft,
  Ban,
  Check,
  Clock3,
  Download,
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
  SlidersHorizontal,
  Trash2,
  UserCheck,
  UserPlus,
  Video,
  X,
} from 'lucide-react';
import { HeaderBar } from './HeaderBar';
import { FooterBar, R36SButtonIcon, rgbToRgba, themeHairline } from './R36SIcons';
import type { R36SButton } from './R36SControls';
import { tr } from '../i18n';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';
import {
  fetchYtAuthStatus,
  fetchYtChannelFeed,
  fetchYtHome,
  fetchYtLibrary,
  fetchYtPlaylistTracks,
  fetchYtSuggestions,
  logoutYtAccount,
  searchYtTracks,
} from '../youtube/api';
import { QrLoginModal } from '../youtube/QrLoginModal';
import { preloadYouTubeIframeApi } from '../youtube/useYouTubePlayer';
import {
  clearYtAccountCache,
  DEFAULT_YT_PREFS,
  formatMs,
  formatPrefsAsTxt,
  getYtResumeMs,
  isYtBlocked,
  isYtSubscribed,
  loadYtAccountCache,
  loadYtBlocked,
  loadYtFavorites,
  loadYtHistory,
  loadYtPositions,
  loadYtPrefs,
  loadYtSearches,
  loadYtSeen,
  loadYtSubs,
  saveYtAccountCache,
  saveYtBlocked,
  saveYtFavorites,
  saveYtHistory,
  saveYtPrefs,
  saveYtSearches,
  saveYtSeen,
  saveYtSubs,
  recordYtSearchTerm,
} from '../youtube/store';
import type {
  YtAuthStatus,
  YtAuthUser,
  YtChannel,
  YtLibrarySection,
  YtPlaylist,
  YtPreferences,
  YtResumeEntry,
  YtSearchMode,
  YtSubChannel,
  YtTab,
  YtTrack,
} from '../youtube/types';

export interface YouTubeScreenHandle {
  handleButton: (btn: R36SButton) => void;
}

interface Props {
  theme: KpTheme;
  language: LanguageCode;
  locationLabel: string;
  toast?: string | null;
  onBack: () => void;
  onOpenGlobalOptions?: () => void;
  onPlayMusic: (tracks: YtTrack[], startIndex: number) => void;
  onPlayVideo: (track: YtTrack) => void;
  initialSearchQuery?: { query: string; nonce: number } | null;
}

const SB_CATEGORY_OPTIONS: Array<{ id: string; label: string }> = [
  { id: 'sponsor', label: 'Patrocínio' },
  { id: 'intro', label: 'Introdução' },
  { id: 'outro', label: 'Encerramento' },
  { id: 'selfpromo', label: 'Autopromoção' },
  { id: 'interaction', label: 'Inscrição / Like' },
  { id: 'music_offtopic', label: 'Trecho não musical' },
];

function YtThumb({
  src,
  alt,
  duration,
  progressPct,
  isVideo,
  accent,
  elevated,
  muted,
}: {
  src: string;
  alt: string;
  duration?: string;
  progressPct?: number;
  isVideo?: boolean;
  accent: string;
  elevated: string;
  muted: string;
}) {
  const [failed, setFailed] = useState(false);

  return (
    <div
      className="relative aspect-video w-full h-full overflow-hidden flex items-center justify-center"
      style={{ backgroundColor: elevated }}
    >
      {!failed && src ? (
        <img
          src={src}
          alt={alt}
          referrerPolicy="no-referrer"
          loading="lazy"
          onError={() => setFailed(true)}
          className="w-full h-full object-cover"
        />
      ) : (
        <div
          aria-hidden="true"
          className="w-full h-full flex items-center justify-center"
          style={{
            background: `linear-gradient(135deg, ${elevated} 0%, rgba(0,0,0,0.45) 100%)`,
            color: muted,
          }}
        >
          {isVideo ? <Video size={20} /> : <Music2 size={20} />}
        </div>
      )}
      {duration && (
        <span className="absolute bottom-1.5 right-1.5 px-1.5 py-0.5 rounded bg-black/82 text-[10px] font-semibold text-white tabular-nums leading-none">
          {duration}
        </span>
      )}
      {typeof progressPct === 'number' && progressPct > 0 && (
        <div className="absolute bottom-0 left-0 right-0 h-[3px] bg-black/55">
          <div
            className="h-full"
            style={{ width: `${Math.max(4, Math.min(100, progressPct))}%`, backgroundColor: accent }}
          />
        </div>
      )}
    </div>
  );
}

export const YouTubeScreen = forwardRef<YouTubeScreenHandle, Props>(function YouTubeScreen(
  { theme, language, locationLabel, toast, onBack, onOpenGlobalOptions, onPlayMusic, onPlayVideo, initialSearchQuery },
  ref
) {
  const [tab, setTab] = useState<YtTab>('home');
  const [homeMode, setHomeMode] = useState<YtSearchMode>('music');
  const [libSection, setLibSection] = useState<YtLibrarySection>('recent');

  // Session stays in an HttpOnly cookie on the browser (never persisted to localStorage);
  // optional in-memory token is only set immediately after QR authorization.
  const [sessionToken, setSessionToken] = useState<string | null>(null);
  const [authStatus, setAuthStatus] = useState<YtAuthStatus>({
    configured: false,
    searchConfigured: false,
    connected: false,
    user: null,
  });
  const [qrOpen, setQrOpen] = useState(false);
  const [optionsOpen, setOptionsOpen] = useState(false);

  // Public Home Feeds (loaded automatically without login)
  const [homeMusic, setHomeMusic] = useState<YtTrack[]>([]);
  const [homeVideos, setHomeVideos] = useState<YtTrack[]>([]);
  const [homeLoading, setHomeLoading] = useState(false);
  const [homeError, setHomeError] = useState<string | null>(null);
  const [homeReloadTick, setHomeReloadTick] = useState(0);

  // Search state + live suggestions
  const [searchQuery, setSearchQuery] = useState('');
  const [searchMode, setSearchMode] = useState<YtSearchMode>('music');
  const [searchResults, setSearchResults] = useState<YtTrack[]>([]);
  const [searchLoading, setSearchLoading] = useState(false);
  const [searchError, setSearchError] = useState<string | null>(null);
  const [hasSearched, setHasSearched] = useState(false);
  const [suggestions, setSuggestions] = useState<string[]>([]);
  const [suggestOpen, setSuggestOpen] = useState(false);

  // Connected Google account library
  const [playlists, setPlaylists] = useState<YtPlaylist[]>([]);
  const [likedTracks, setLikedTracks] = useState<YtTrack[]>([]);
  const [accountSubs, setAccountSubs] = useState<YtChannel[]>([]);
  const [libraryLoading, setLibraryLoading] = useState(false);
  const [libraryError, setLibraryError] = useState<string | null>(null);
  const [selectedPlaylist, setSelectedPlaylist] = useState<YtPlaylist | null>(null);
  const [playlistTracks, setPlaylistTracks] = useState<YtTrack[]>([]);
  const [playlistLoading, setPlaylistLoading] = useState(false);
  const [accountView, setAccountView] = useState<'overview' | 'playlists' | 'liked' | 'channels'>('overview');
  const [selectedAccountChannel, setSelectedAccountChannel] = useState<YtChannel | null>(null);
  const [channelTracks, setChannelTracks] = useState<YtTrack[]>([]);
  const [channelLoading, setChannelLoading] = useState(false);

  // Local YouTube data stores (mirroring R36S yt_extras.py & u_preferences.txt)
  const [prefs, setPrefs] = useState<YtPreferences>(() => loadYtPrefs());
  const [favorites, setFavorites] = useState<YtTrack[]>(() => loadYtFavorites());
  const [subs, setSubs] = useState<YtSubChannel[]>(() => loadYtSubs());
  const [history, setHistory] = useState<YtTrack[]>(() => loadYtHistory());
  const [positions, setPositions] = useState<Record<string, YtResumeEntry>>(() => loadYtPositions());
  const [seenMap, setSeenMap] = useState<Record<string, number>>(() => loadYtSeen());
  const [recentSearches, setRecentSearches] = useState<string[]>(() => loadYtSearches());
  const [blocked, setBlocked] = useState<string[]>(() => loadYtBlocked());
  const [subsFeed, setSubsFeed] = useState<YtTrack[]>([]);
  const [subsFeedLoading, setSubsFeedLoading] = useState(false);
  const [clearArmed, setClearArmed] = useState(false);

  const [inlineMsg, setInlineMsg] = useState<string | null>(null);
  const searchAbortRef = useRef<AbortController | null>(null);
  const toastTimerRef = useRef<number | null>(null);

  const notify = useCallback((msg: string) => {
    setInlineMsg(msg);
    if (toastTimerRef.current) window.clearTimeout(toastTimerRef.current);
    toastTimerRef.current = window.setTimeout(() => {
      setInlineMsg((prev) => (prev === msg ? null : prev));
    }, 2600);
  }, []);

  useEffect(() => {
    preloadYouTubeIframeApi();
    return () => {
      searchAbortRef.current?.abort();
      if (toastTimerRef.current) window.clearTimeout(toastTimerRef.current);
    };
  }, []);

  const refreshLocalMeta = useCallback(() => {
    setPositions(loadYtPositions());
    setSeenMap(loadYtSeen());
  }, []);

  const favoriteIds = useMemo(() => new Set(favorites.map((f) => f.id)), [favorites]);

  const updatePrefs = useCallback(
    (patch: Partial<YtPreferences>) => {
      setPrefs((prev) => {
        const saved = saveYtPrefs({ ...prev, ...patch });
        return saved;
      });
    },
    []
  );

  const pushHistory = useCallback((track: YtTrack) => {
    setHistory((prev) => {
      const next = [track, ...prev.filter((t) => t.id !== track.id)].slice(0, 80);
      saveYtHistory(next);
      return next;
    });
  }, []);

  const toggleFavorite = useCallback(
    (track: YtTrack) => {
      setFavorites((prev) => {
        const exists = prev.some((f) => f.id === track.id);
        const next = exists ? prev.filter((f) => f.id !== track.id) : [track, ...prev].slice(0, 200);
        saveYtFavorites(next);
        notify(tr(exists ? 'Removido dos favoritos' : 'Adicionado aos favoritos', language));
        return next;
      });
    },
    [language, notify]
  );

  const toggleSub = useCallback(
    (artist: string, channelId?: string) => {
      const cleanName = artist.trim();
      const cid = String(channelId || '').trim();
      if (!cleanName && !cid) return;
      setSubs((prev) => {
        const exists = isYtSubscribed(prev, cleanName, cid);
        const next = exists
          ? prev.filter(
              (s) =>
                !((cid && s.id === cid) || (cleanName && s.name.trim().toLowerCase() === cleanName.toLowerCase()))
            )
          : [{ id: cid, name: cleanName || cid, addedAt: Date.now() }, ...prev].slice(0, 120);
        saveYtSubs(next);
        notify(tr(exists ? 'Inscrição removida' : 'Canal adicionado às inscrições', language));
        return next;
      });
    },
    [language, notify]
  );

  const toggleBlock = useCallback(
    (channelName: string) => {
      const clean = channelName.trim().toLowerCase();
      if (!clean) return;
      setBlocked((prev) => {
        const exists = prev.includes(clean);
        const next = exists ? prev.filter((b) => b !== clean) : [clean, ...prev].slice(0, 150);
        saveYtBlocked(next);
        notify(exists ? `${tr('Canal desbloqueado', language)}: ${channelName}` : `${tr('Canal bloqueado', language)}: ${channelName}`);
        return next;
      });
    },
    [language, notify]
  );

  const launchMusic = useCallback(
    (list: YtTrack[], idx: number) => {
      const target = list[idx];
      if (!target) return;
      pushHistory(target);
      onPlayMusic(list, idx);
    },
    [onPlayMusic, pushHistory]
  );

  const launchVideo = useCallback(
    (track: YtTrack) => {
      pushHistory(track);
      onPlayVideo(track);
    },
    [onPlayVideo, pushHistory]
  );

  const filterTracks = useCallback(
    (items: YtTrack[], ignoreFilters = false) => {
      if (ignoreFilters) return items;
      return items.filter((item) => {
        if (isYtBlocked(blocked, item.artist, item.channelId)) return false;
        if (prefs.hideSeen && item.id in seenMap) return false;
        return true;
      });
    },
    [blocked, prefs.hideSeen, seenMap]
  );

  // Sync auth status and automatically restore saved account library via HttpOnly cookie
  const authUserRef = useRef<YtAuthUser | null>(null);
  useEffect(() => {
    authUserRef.current = authStatus.user;
  }, [authStatus.user]);

  const loadLibrary = useCallback(async (token: string | null) => {
    setLibraryLoading(true);
    setLibraryError(null);
    const data = await fetchYtLibrary(token);
    setLibraryLoading(false);
    if (data.status === 401) {
      setSessionToken(null);
      clearYtAccountCache();
      setPlaylists([]);
      setLikedTracks([]);
      setAccountSubs([]);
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
    setAccountSubs(data.subscriptions);
    saveYtAccountCache({
      user: authUserRef.current,
      playlists: data.playlists,
      likedTracks: data.likedTracks,
      subscriptions: data.subscriptions,
    });
  }, []);

  useEffect(() => {
    let active = true;
    fetchYtAuthStatus(null)
      .then((status) => {
        if (!active) return;
        setAuthStatus(status);
        if (status.connected) {
          const cached = loadYtAccountCache();
          if (cached) {
            setPlaylists((prev) => (prev.length ? prev : cached.playlists));
            setLikedTracks((prev) => (prev.length ? prev : cached.likedTracks));
            setAccountSubs((prev) => (prev.length ? prev : cached.subscriptions));
          }
          authUserRef.current = status.user;
          void loadLibrary(null);
        } else {
          clearYtAccountCache();
        }
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, [loadLibrary]);

  // Periodically refresh resume positions / seen markers while viewing YouTube
  useEffect(() => {
    refreshLocalMeta();
    const id = window.setInterval(refreshLocalMeta, 12_000);
    return () => window.clearInterval(id);
  }, [refreshLocalMeta]);

  // Load public Home feeds immediately (no login required)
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

  // Fetch debounced live search suggestions
  useEffect(() => {
    const q = searchQuery.trim();
    if (q.length < 2 || !suggestOpen) {
      setSuggestions([]);
      return;
    }
    const controller = new AbortController();
    const timer = window.setTimeout(() => {
      fetchYtSuggestions(q, prefs.region, controller.signal)
        .then((list) => {
          if (!controller.signal.aborted) setSuggestions(list);
        })
        .catch(() => {});
    }, 220);
    return () => {
      window.clearTimeout(timer);
      controller.abort();
    };
  }, [searchQuery, prefs.region, suggestOpen]);

  // Fetch RSS feeds for locally subscribed channels when Subscriptions section opens
  useEffect(() => {
    if (tab !== 'library' || libSection !== 'subs') return;
    const rssSubs = subs.filter((s) => /^UC[A-Za-z0-9_-]{20,28}$/.test(s.id));
    if (rssSubs.length === 0) {
      setSubsFeed([]);
      return;
    }
    const controller = new AbortController();
    setSubsFeedLoading(true);
    Promise.allSettled(rssSubs.slice(0, 12).map((s) => fetchYtChannelFeed(s.id, controller.signal)))
      .then((results) => {
        if (controller.signal.aborted) return;
        const seen = new Set<string>();
        const merged: YtTrack[] = [];
        for (const r of results) {
          if (r.status !== 'fulfilled') continue;
          for (const t of r.value) {
            if (!seen.has(t.id)) {
              seen.add(t.id);
              merged.push(t);
            }
          }
        }
        merged.sort((a, b) => (b.publishedAt || '').localeCompare(a.publishedAt || ''));
        setSubsFeed(merged.slice(0, 36));
      })
      .finally(() => {
        if (!controller.signal.aborted) setSubsFeedLoading(false);
      });
    return () => controller.abort();
  }, [tab, libSection, subs]);

  const handleAuthorized = useCallback(
    (token: string, user: YtAuthUser) => {
      authUserRef.current = user;
      setSessionToken(token);
      setAuthStatus((prev) => ({ ...prev, connected: true, searchConfigured: true, user }));
      setQrOpen(false);
      notify(`${tr('Conectado como', language)} ${user.name}`);
      void loadLibrary(token);
      setTab('library');
      setLibSection('account');
      setAccountView('overview');
      setSelectedPlaylist(null);
      setSelectedAccountChannel(null);
    },
    [language, loadLibrary, notify]
  );

  const handleLogout = useCallback(async () => {
    await logoutYtAccount(sessionToken);
    authUserRef.current = null;
    clearYtAccountCache();
    setSessionToken(null);
    setPlaylists([]);
    setLikedTracks([]);
    setAccountSubs([]);
    setSelectedPlaylist(null);
    setPlaylistTracks([]);
    setSelectedAccountChannel(null);
    setChannelTracks([]);
    setAccountView('overview');
    setAuthStatus((prev) => ({ ...prev, connected: false, user: null }));
    notify(tr('Conta Google desconectada.', language));
  }, [language, notify, sessionToken]);

  const openPlaylist = useCallback(
    async (playlist: YtPlaylist) => {
      setSelectedAccountChannel(null);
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

  const openAccountChannel = useCallback(async (ch: YtChannel) => {
    setSelectedPlaylist(null);
    setSelectedAccountChannel(ch);
    setChannelTracks([]);
    setChannelLoading(true);
    const items = await fetchYtChannelFeed(ch.id);
    setChannelLoading(false);
    setChannelTracks(items);
  }, []);

  const runSearch = useCallback(
    async (rawQuery: string, targetMode: YtSearchMode, withAI = false) => {
      let q = rawQuery.trim();
      if (!q) return;
      setSuggestOpen(false);
      setSuggestions([]);
      setSearchQuery(q);

      searchAbortRef.current?.abort();
      const controller = new AbortController();
      searchAbortRef.current = controller;

      setSearchLoading(true);
      setSearchError(null);
      setHasSearched(true);
      if (withAI && !/^https?:/i.test(q)) {
        const ai = new AbortController();
        const cancel = () => ai.abort();
        controller.signal.addEventListener('abort', cancel, { once: true });
        const timer = window.setTimeout(cancel, 15000);
        try {
          if (window.location.origin !== 'http://127.0.0.1:3000') throw new Error('IA disponível na prévia local');
          const endpoint = '/api/preview/ai/search';
          const response = await fetch(endpoint, {
            method: 'POST', body: new URLSearchParams({ q, kind: targetMode }),
            signal: ai.signal, credentials: 'omit', redirect: 'error', referrerPolicy: 'no-referrer'
          });
          const terms = response.ok && (await response.json()).query;
          if (typeof terms !== 'string' || !terms.trim() || terms.length > 140 || /https?:|[\r\n<>]/i.test(terms))
            throw new Error('Invalid search terms');
          q = terms.trim();
        } catch {
          if (!controller.signal.aborted) notify(tr('IA indisponível. Usando busca normal.', language));
        } finally {
          window.clearTimeout(timer);
          controller.signal.removeEventListener('abort', cancel);
        }
        if (controller.signal.aborted) return;
        setSearchQuery(q);
      }
      setRecentSearches((prev) => recordYtSearchTerm(q, prev));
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
    [language, sessionToken, notify]
  );

  const lastInitialNonceRef = useRef<number | null>(null);
  useEffect(() => {
    if (!initialSearchQuery?.query?.trim()) return;
    if (lastInitialNonceRef.current === initialSearchQuery.nonce) return;
    lastInitialNonceRef.current = initialSearchQuery.nonce;
    setTab('search');
    setSearchMode('music');
    void runSearch(initialSearchQuery.query, 'music', false);
  }, [initialSearchQuery, runSearch]);

  const handleSearchSubmit = async (e?: React.FormEvent, overrideMode?: YtSearchMode, withAI = false) => {
    e?.preventDefault();
    const targetMode = overrideMode ?? searchMode;
    if (!searchQuery.trim()) return;
    setSearchMode(targetMode);
    setTab('search');
    await runSearch(searchQuery, targetMode, withAI);
  };

  const handleExportPrefs = () => {
    const content = formatPrefsAsTxt(prefs);
    const blob = new Blob([content], { type: 'text/plain;charset=utf-8' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'u_preferences.txt';
    a.click();
    window.setTimeout(() => URL.revokeObjectURL(url), 1000);
    notify(tr('u_preferences.txt exportado', language));
  };

  const handleClearLocalData = () => {
    if (!clearArmed) {
      setClearArmed(true);
      window.setTimeout(() => setClearArmed(false), 4500);
      return;
    }
    setClearArmed(false);
    setFavorites([]);
    saveYtFavorites([]);
    setSubs([]);
    saveYtSubs([]);
    setHistory([]);
    saveYtHistory([]);
    setSeenMap({});
    saveYtSeen({});
    setPositions({});
    saveYtSearches([]);
    setRecentSearches([]);
    setBlocked([]);
    saveYtBlocked([]);
    try {
      window.localStorage.removeItem('kplayer_yt_positions_v1');
    } catch {
      // Ignore
    }
    notify(tr('Dados locais do YouTube limpos', language));
  };

  const goBack = useCallback(() => {
    if (optionsOpen) {
      setOptionsOpen(false);
      return;
    }
    if (qrOpen) {
      setQrOpen(false);
      return;
    }
    if (suggestOpen) {
      setSuggestOpen(false);
      return;
    }
    if (tab === 'search') {
      setTab('home');
      setSearchError(null);
      return;
    }
    if (tab === 'library' && selectedPlaylist) {
      setSelectedPlaylist(null);
      setPlaylistTracks([]);
      return;
    }
    if (tab === 'library' && selectedAccountChannel) {
      setSelectedAccountChannel(null);
      setChannelTracks([]);
      return;
    }
    onBack();
  }, [onBack, optionsOpen, qrOpen, selectedAccountChannel, selectedPlaylist, suggestOpen, tab]);

  useImperativeHandle(
    ref,
    () => ({
      handleButton: (btn: R36SButton) => {
        if (btn === 'SELECT') {
          setOptionsOpen((cur) => !cur);
          return;
        }
        if (btn === 'A') {
          goBack();
          return;
        }
        if (btn === 'X') {
          if (tab === 'search') {
            const next = searchMode === 'music' ? 'video' : 'music';
            setSearchMode(next);
            if (searchQuery.trim() && hasSearched) void runSearch(searchQuery, next);
          } else {
            setHomeMode((cur) => (cur === 'music' ? 'video' : 'music'));
          }
          return;
        }
        if (btn === 'L1' || btn === 'R1') {
          setTab((cur) => (cur === 'library' ? 'home' : 'library'));
        }
      },
    }),
    [goBack, hasSearched, runSearch, searchMode, searchQuery, tab]
  );

  const navItems: Array<{ id: YtTab; label: string; icon: typeof Home }> = [
    { id: 'home', label: tr('Início', language), icon: Home },
    { id: 'library', label: tr('Biblioteca', language), icon: Library },
  ];

  const activeFeed = useMemo(
    () => filterTracks(homeMode === 'music' ? homeMusic : homeVideos),
    [filterTracks, homeMode, homeMusic, homeVideos]
  );

  const filteredSearchResults = useMemo(
    () => filterTracks(searchResults),
    [filterTracks, searchResults]
  );

  const filteredSubsFeed = useMemo(
    () => filterTracks(subsFeed),
    [filterTracks, subsFeed]
  );

  const trackProgress = (track: YtTrack): { resumeMs: number; pct: number } => {
    if (!prefs.resumeEnabled) return { resumeMs: 0, pct: 0 };
    const entry = positions[track.id];
    const resumeMs = getYtResumeMs(track.id, positions);
    if (!resumeMs) return { resumeMs: 0, pct: 0 };
    const pct = entry?.durMs ? Math.min(94, (resumeMs / entry.durMs) * 100) : 35;
    return { resumeMs, pct };
  };

  const renderFeedCard = (track: YtTrack, idx: number, list: YtTrack[], defaultMode: YtSearchMode) => {
    const isFav = favoriteIds.has(track.id);
    const isSeen = track.id in seenMap;
    const isSub = isYtSubscribed(subs, track.artist, track.channelId);
    const { resumeMs, pct } = trackProgress(track);
    const metaParts = [track.artist];
    if (resumeMs > 0) metaParts.push(`${tr('Continuar', language)} ${formatMs(resumeMs)}`);
    else if (isSeen) metaParts.push(tr('Visto', language));
    if (isSub) metaParts.push(tr('Inscrito', language));

    return (
      <article
        key={`${defaultMode}-${track.id}`}
        className="group rounded-xl p-2 flex flex-col gap-2 cursor-pointer transition-colors hover:brightness-105"
        style={{
          backgroundColor: theme.panel,
          border: `1px solid ${themeHairline(theme)}`,
        }}
        onClick={() => (defaultMode === 'music' ? launchMusic(list, idx) : launchVideo(track))}
      >
        <div className="relative aspect-video w-full rounded-lg overflow-hidden">
          <YtThumb
            src={track.thumbnail}
            alt={track.title}
            duration={track.duration}
            progressPct={pct}
            isVideo={defaultMode === 'video'}
            accent={theme.accent}
            elevated={theme.elevated}
            muted={theme.muted}
          />
          <div
            aria-hidden="true"
            className="absolute inset-0 bg-black/35 opacity-0 group-hover:opacity-100 transition-opacity flex items-center justify-center"
          >
            <span
              className="w-10 h-10 rounded-full flex items-center justify-center shadow-lg"
              style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
            >
              <Play size={18} className="ml-0.5" />
            </span>
          </div>
        </div>

        <div className="min-w-0 flex flex-col gap-1 px-0.5">
          <h3 className="text-[12.5px] font-semibold leading-snug line-clamp-2">{track.title}</h3>
          <div className="flex items-center justify-between gap-1.5">
            <p className="text-[11px] truncate tabular-nums min-w-0" style={{ color: theme.muted }}>
              {metaParts.join(' · ')}
            </p>
            <div className="flex items-center gap-0.5 shrink-0">
              <button
                type="button"
                aria-label={tr(isFav ? 'Remover dos favoritos' : 'Adicionar aos favoritos', language)}
                title={tr(isFav ? 'Remover dos favoritos' : 'Adicionar aos favoritos', language)}
                onClick={(e) => {
                  e.stopPropagation();
                  toggleFavorite(track);
                }}
                className="min-h-[28px] min-w-[28px] rounded-md flex items-center justify-center cursor-pointer hover:bg-white/10 transition-colors"
                style={{ color: isFav ? theme.accent : theme.muted }}
              >
                <Heart size={13} fill={isFav ? 'currentColor' : 'none'} />
              </button>
              <button
                type="button"
                aria-label={defaultMode === 'music' ? tr('Abrir no player de vídeo', language) : tr('Ouvir no player de música', language)}
                title={defaultMode === 'music' ? tr('Abrir no player de vídeo', language) : tr('Ouvir no player de música', language)}
                onClick={(e) => {
                  e.stopPropagation();
                  if (defaultMode === 'music') launchVideo(track);
                  else launchMusic(list, idx);
                }}
                className="min-h-[28px] min-w-[28px] rounded-md flex items-center justify-center cursor-pointer hover:bg-white/10 transition-colors"
                style={{ color: theme.muted }}
              >
                {defaultMode === 'music' ? <Video size={13} /> : <Music2 size={13} />}
              </button>
            </div>
          </div>
        </div>
      </article>
    );
  };

  const renderTrackRow = (track: YtTrack, idx: number, list: YtTrack[], defaultMode: YtSearchMode) => {
    const isFav = favoriteIds.has(track.id);
    const isSeen = track.id in seenMap;
    const isSub = isYtSubscribed(subs, track.artist, track.channelId);
    const { resumeMs, pct } = trackProgress(track);
    const metaParts = [track.artist];
    if (track.duration) metaParts.push(track.duration);
    if (resumeMs > 0) metaParts.push(`${tr('Retomar de', language)} ${formatMs(resumeMs)}`);
    else if (isSeen) metaParts.push(tr('Visto', language));

    return (
      <div
        key={`${defaultMode}-${track.id}-${idx}`}
        className="flex items-center gap-3 px-2.5 py-2 rounded-xl cursor-pointer transition-colors hover:bg-white/[0.05]"
        style={{ borderBottom: `1px solid ${rgbToRgba(theme.text, 0.05)}` }}
        onClick={() => (defaultMode === 'music' ? launchMusic(list, idx) : launchVideo(track))}
      >
        <div className="w-16 aspect-video rounded-md overflow-hidden shrink-0">
          <YtThumb
            src={track.thumbnail}
            alt=""
            progressPct={pct}
            isVideo={defaultMode === 'video'}
            accent={theme.accent}
            elevated={theme.elevated}
            muted={theme.muted}
          />
        </div>
        <div className="min-w-0 flex-1">
          <div className="text-[12.5px] font-semibold truncate">{track.title}</div>
          <div className="text-[11px] truncate tabular-nums mt-0.5" style={{ color: theme.muted }}>
            {metaParts.join(' · ')}
          </div>
        </div>
        <div className="flex items-center gap-1 shrink-0">
          <button
            type="button"
            onClick={(e) => {
              e.stopPropagation();
              toggleFavorite(track);
            }}
            title={tr(isFav ? 'Remover dos favoritos' : 'Favoritar', language)}
            aria-label={tr(isFav ? 'Remover dos favoritos' : 'Favoritar', language)}
            className="min-h-[34px] min-w-[34px] flex items-center justify-center rounded-lg hover:bg-white/10 cursor-pointer transition-colors"
            style={{ color: isFav ? theme.accent : theme.muted }}
          >
            <Heart size={14} fill={isFav ? 'currentColor' : 'none'} />
          </button>
          <button
            type="button"
            onClick={(e) => {
              e.stopPropagation();
              toggleSub(track.artist, track.channelId);
            }}
            title={tr(isSub ? 'Cancelar inscrição' : 'Inscrever-se no canal', language)}
            aria-label={tr(isSub ? 'Cancelar inscrição' : 'Inscrever-se no canal', language)}
            className="min-h-[34px] min-w-[34px] hidden @min-[480px]:flex items-center justify-center rounded-lg hover:bg-white/10 cursor-pointer transition-colors"
            style={{ color: isSub ? theme.accent : theme.muted }}
          >
            {isSub ? <UserCheck size={14} /> : <UserPlus size={14} />}
          </button>
          <button
            type="button"
            onClick={(e) => {
              e.stopPropagation();
              toggleBlock(track.artist);
            }}
            title={tr('Bloquear canal', language)}
            aria-label={tr('Bloquear canal', language)}
            className="min-h-[34px] min-w-[34px] hidden @min-[620px]:flex items-center justify-center rounded-lg hover:bg-white/10 cursor-pointer transition-colors"
            style={{ color: theme.muted }}
          >
            <Ban size={13} />
          </button>
          <button
            type="button"
            onClick={(e) => {
              e.stopPropagation();
              launchMusic(list, idx);
            }}
            title={tr('Ouvir no player de música', language)}
            aria-label={tr('Ouvir no player de música', language)}
            className="min-h-[34px] min-w-[34px] flex items-center justify-center rounded-lg hover:bg-white/10 cursor-pointer transition-colors"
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
            className="min-h-[34px] min-w-[34px] flex items-center justify-center rounded-lg hover:bg-white/10 cursor-pointer transition-colors"
            style={{ color: defaultMode === 'video' ? theme.accent : theme.muted }}
          >
            <Video size={14} />
          </button>
        </div>
      </div>
    );
  };

  const renderSearchBar = (modeOverride: YtSearchMode, showModeSwitch: boolean) => (
    <div className="relative flex flex-col @min-[620px]:flex-row items-stretch @min-[620px]:items-center gap-2.5">
      {showModeSwitch && (
        <div
          className="inline-flex items-center gap-1 p-1 rounded-xl shrink-0 self-start"
          style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
        >
          <button
            type="button"
            onClick={() => {
              if (tab === 'home') setHomeMode('music');
              else {
                setSearchMode('music');
                if (searchQuery.trim() && hasSearched) void runSearch(searchQuery, 'music');
              }
            }}
            className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap shrink-0 transition-colors"
            style={
              modeOverride === 'music'
                ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                : { color: theme.muted }
            }
          >
            <Music2 size={13} />
            <span>{tr('Músicas', language)}</span>
          </button>
          <button
            type="button"
            onClick={() => {
              if (tab === 'home') setHomeMode('video');
              else {
                setSearchMode('video');
                if (searchQuery.trim() && hasSearched) void runSearch(searchQuery, 'video');
              }
            }}
            className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap shrink-0 transition-colors"
            style={
              modeOverride === 'video'
                ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                : { color: theme.muted }
            }
          >
            <Video size={13} />
            <span>{tr('Vídeos', language)}</span>
          </button>
        </div>
      )}

      <form
        className="relative flex-1 min-w-0"
        onSubmit={(e) => void handleSearchSubmit(e, modeOverride)}
      >
        <div className="relative flex-1 min-w-0">
          <button
            type="submit"
            disabled={!searchQuery.trim() || searchLoading}
            aria-label={tr('Pesquisar', language)}
            title={tr('Pesquisar', language)}
            className="absolute left-1.5 top-1/2 -translate-y-1/2 min-h-[32px] min-w-[32px] rounded-lg flex items-center justify-center cursor-pointer disabled:opacity-60 transition-colors hover:bg-white/10"
            style={{ color: searchQuery.trim() ? theme.accent : theme.muted }}
          >
            {searchLoading ? <Loader2 size={15} className="animate-spin" /> : <Search size={15} />}
          </button>
          <input
            value={searchQuery}
            maxLength={140}
            aria-label={tr('Buscar música, artista ou vídeo', language)}
            placeholder={tr('Buscar música, artista ou vídeo...', language)}
            onFocus={() => setSuggestOpen(true)}
            onBlur={() => window.setTimeout(() => setSuggestOpen(false), 160)}
            onChange={(e) => {
              searchAbortRef.current?.abort();
              setSearchLoading(false);
              setSearchQuery(e.target.value);
              setSearchError(null);
              setSuggestOpen(true);
            }}
            className="w-full min-h-[42px] rounded-xl pl-10 pr-20 text-[12.5px] outline-none focus-visible:ring-2 transition-shadow"
            style={{
              backgroundColor: theme.panel,
              color: theme.text,
              border: `1px solid ${themeHairline(theme)}`,
            }}
          />
          <button type="button" disabled={searchLoading || !searchQuery.trim()}
            title={tr('Buscar com IA — envia o texto à NVIDIA', language)}
            aria-label={tr('Buscar com IA — envia o texto à NVIDIA', language)}
            onClick={() => void handleSearchSubmit(undefined, modeOverride, true)}
            className="absolute right-9 top-1/2 -translate-y-1/2 rounded-lg h-7 px-2 font-bold text-xs disabled:opacity-50 cursor-pointer"
            style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}>
            IA
          </button>
          {searchQuery && (
            <button
              type="button"
              aria-label={tr('Limpar busca', language)}
              onClick={() => {
                searchAbortRef.current?.abort();
                setSearchLoading(false);
                setSearchQuery('');
                setSuggestions([]);
                if (tab === 'search') setTab('home');
              }}
              className="absolute right-1.5 top-1/2 -translate-y-1/2 min-h-[30px] min-w-[30px] rounded-lg flex items-center justify-center hover:bg-white/10 cursor-pointer"
              style={{ color: theme.muted }}
            >
              <X size={13} />
            </button>
          )}
          {suggestOpen && (suggestions.length > 0 || (!searchQuery.trim() && recentSearches.length > 0)) && (
            <div
              role="listbox"
              className="absolute left-0 right-0 top-[calc(100%+6px)] z-30 rounded-xl py-1.5 shadow-2xl overflow-hidden"
              style={{
                backgroundColor: theme.panel,
                border: `1px solid ${themeHairline(theme)}`,
              }}
            >
              {(suggestions.length > 0 ? suggestions : recentSearches.slice(0, 6)).map((item) => (
                <button
                  key={item}
                  type="button"
                  onMouseDown={(e) => {
                    e.preventDefault();
                    setSearchMode(modeOverride);
                    setTab('search');
                    void runSearch(item, modeOverride);
                  }}
                  className="w-full px-3.5 py-2 text-left text-xs flex items-center gap-2 hover:bg-white/8 cursor-pointer transition-colors"
                  style={{ color: theme.text }}
                >
                  {suggestions.length > 0 ? (
                    <Search size={12} style={{ color: theme.muted }} className="shrink-0" />
                  ) : (
                    <Clock3 size={12} style={{ color: theme.muted }} className="shrink-0" />
                  )}
                  <span className="truncate">{item}</span>
                </button>
              ))}
            </div>
          )}
        </div>
      </form>
    </div>
  );

  const renderToggleRow = (
    title: string,
    description: string,
    checked: boolean,
    onToggle: () => void
  ) => (
    <button
      type="button"
      onClick={onToggle}
      className="w-full flex items-center justify-between gap-4 py-3 text-left cursor-pointer"
      style={{ borderBottom: `1px solid ${rgbToRgba(theme.text, 0.06)}` }}
    >
      <div className="min-w-0">
        <div className="text-[13px] font-semibold">{title}</div>
        <div className="text-[11.5px] mt-0.5 leading-snug" style={{ color: theme.muted }}>
          {description}
        </div>
      </div>
      <span
        aria-checked={checked}
        role="switch"
        className="w-10 h-6 rounded-full p-0.5 shrink-0 transition-colors flex items-center"
        style={{
          backgroundColor: checked ? theme.accent : theme.elevated,
          justifyContent: checked ? 'flex-end' : 'flex-start',
        }}
      >
        <span
          className="w-5 h-5 rounded-full block shadow-sm"
          style={{ backgroundColor: checked ? (theme.accentFg ?? '#09090b') : theme.text }}
        />
      </span>
    </button>
  );

  const libSections: Array<{ id: YtLibrarySection; label: string; count?: number }> = [
    { id: 'recent', label: tr('Recentes', language), count: history.length },
    { id: 'favorites', label: tr('Favoritos', language), count: favorites.length },
    { id: 'subs', label: tr('Inscrições', language), count: subs.length },
    { id: 'account', label: tr('Conta Google', language) },
    { id: 'blocked', label: tr('Bloqueados', language), count: blocked.length },
  ];

  const activeSbCats = prefs.sbCategories
    .split(',')
    .map((c) => c.trim().toLowerCase())
    .filter(Boolean);

  return (
    <div
      className="flex h-full w-full flex-col relative overflow-hidden"
      style={{ backgroundColor: theme.bg, color: theme.text }}
    >
      <HeaderBar theme={theme} section="YouTube" location={locationLabel} />

      <div
        className="flex shrink-0 justify-center py-1"
        style={{ backgroundColor: '#07080b', borderBottom: `1px solid ${themeHairline(theme)}` }}
      >
        <img
          src="/kplayer-youtube.svg"
          alt="K Player YouTube"
          width="300"
          height="56"
          className="block w-auto max-w-[88%] h-[clamp(30px,6.5vh,48px)] object-contain"
        />
      </div>

      {/* Single-row workspace bar (clean 2-tab nav + YouTube Options button + Account) */}
      <div
        className="flex items-center justify-between gap-2 px-3 py-2 shrink-0 overflow-x-auto"
        style={{ borderBottom: `1px solid ${themeHairline(theme)}`, backgroundColor: theme.panel }}
      >
        <div className="flex items-center gap-2 min-w-0 shrink-0">
          <button
            type="button"
            onClick={goBack}
            aria-label={tr('Voltar', language)}
            className="min-h-[36px] px-2.5 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer shrink-0 whitespace-nowrap"
            style={{ backgroundColor: theme.elevated, color: theme.text }}
          >
            <ArrowLeft size={14} />
            <span className="hidden @min-[520px]:inline">{tr('Voltar', language)}</span>
          </button>

          <nav
            aria-label="YouTube"
            className="inline-flex items-center gap-1 p-1 rounded-lg shrink-0"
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
                  className="min-h-[32px] px-3 rounded-md inline-flex items-center gap-1.5 text-xs font-semibold whitespace-nowrap shrink-0 cursor-pointer transition-colors"
                  style={
                    active
                      ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                      : { color: theme.muted }
                  }
                >
                  <Icon size={13} />
                  <span className="hidden @min-[420px]:inline">{item.label}</span>
                </button>
              );
            })}
          </nav>
        </div>

        <div className="flex items-center gap-2 shrink-0">
          <button
            type="button"
            onClick={() => setOptionsOpen(true)}
            aria-label={tr('Opções do YouTube', language)}
            title={tr('Opções do YouTube (SELECT)', language)}
            className="min-h-[36px] px-2.5 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap shrink-0 transition-colors hover:brightness-115"
            style={{
              backgroundColor: optionsOpen ? theme.accent : theme.elevated,
              color: optionsOpen ? (theme.accentFg ?? theme.bg) : theme.text,
              border: `1px solid ${themeHairline(theme)}`,
            }}
          >
            <SlidersHorizontal size={13} />
            <span className="hidden @min-[520px]:inline">{tr('Opções', language)}</span>
          </button>
          {authStatus.connected && authStatus.user ? (
            <div className="flex items-center gap-2 shrink-0">
              <button
                type="button"
                onClick={() => {
                  setTab('library');
                  setLibSection('account');
                  setSelectedPlaylist(null);
                  setSelectedAccountChannel(null);
                }}
                className="min-h-[34px] px-2 rounded-lg flex items-center gap-2 cursor-pointer hover:brightness-115 transition-colors"
                style={{
                  backgroundColor: tab === 'library' && libSection === 'account' ? rgbToRgba(theme.accent, 0.16) : theme.elevated,
                  color: theme.text,
                }}
              >
                {authStatus.user.avatarUrl ? (
                  <img
                    src={authStatus.user.avatarUrl}
                    alt={authStatus.user.name}
                    referrerPolicy="no-referrer"
                    className="w-6 h-6 rounded-full object-cover shrink-0"
                  />
                ) : (
                  <div
                    className="w-6 h-6 rounded-full flex items-center justify-center text-[11px] font-bold shrink-0"
                    style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                  >
                    {authStatus.user.name.slice(0, 1).toUpperCase()}
                  </div>
                )}
                <span className="text-xs font-semibold truncate max-w-[116px] hidden @min-[620px]:inline">
                  {authStatus.user.channelTitle || authStatus.user.name}
                </span>
              </button>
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
              className="min-h-[36px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap shrink-0 transition-colors hover:brightness-110"
              style={{
                backgroundColor: theme.elevated,
                color: theme.text,
                border: `1px solid ${themeHairline(theme)}`,
              }}
            >
              <QrCode size={14} style={{ color: theme.accent }} />
              <span>{tr('Entrar com QR', language)}</span>
            </button>
          )}
        </div>
      </div>

      {/* Main Content */}
      <div className="flex-1 min-h-0 flex flex-col overflow-hidden">
        {/* HOME */}
        {tab === 'home' && (
          <div className="flex-1 overflow-y-auto p-4">
            <div className="mx-auto w-full max-w-[1080px] flex flex-col gap-5">
              {renderSearchBar(homeMode, true)}

              <section className="flex flex-col gap-3">
                <div className="flex items-end justify-between gap-3">
                  <div className="min-w-0">
                    <h1 className="text-base font-bold tracking-tight" style={{ textWrap: 'balance' }}>
                      {homeMode === 'music' ? tr('Músicas em destaque', language) : tr('Vídeos em destaque', language)}
                    </h1>
                    <p className="text-[11.5px] mt-0.5 tabular-nums" style={{ color: theme.muted }}>
                      {homeMode === 'music'
                        ? tr('Player de música nativo', language)
                        : tr('Player de vídeo nativo', language)}
                      {prefs.sponsorblock ? ` · SponsorBlock ${tr('ativo', language)}` : ''}
                      {prefs.hideSeen ? ` · ${tr('Ocultando vistos', language)}` : ''}
                    </p>
                  </div>
                  <div className="flex items-center gap-2 shrink-0">
                    {homeMode === 'music' && activeFeed.length > 0 && (
                      <button
                        type="button"
                        onClick={() => launchMusic(activeFeed, 0)}
                        className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap"
                        style={{ backgroundColor: rgbToRgba(theme.accent, 0.16), color: theme.accent }}
                      >
                        <Play size={13} />
                        <span>{tr('Tocar tudo', language)}</span>
                      </button>
                    )}
                    <button
                      type="button"
                      onClick={() => setHomeReloadTick((t) => t + 1)}
                      aria-label={tr('Atualizar', language)}
                      title={tr('Atualizar', language)}
                      className="min-h-[34px] min-w-[34px] rounded-lg flex items-center justify-center cursor-pointer hover:brightness-125"
                      style={{ backgroundColor: theme.panel, color: theme.muted }}
                    >
                      <RefreshCw size={14} className={homeLoading ? 'animate-spin' : ''} />
                    </button>
                  </div>
                </div>

                {homeLoading && activeFeed.length === 0 ? (
                  <div className="py-14 flex justify-center">
                    <Loader2 size={24} className="animate-spin" style={{ color: theme.accent }} />
                  </div>
                ) : homeError && activeFeed.length === 0 ? (
                  <div
                    className="rounded-xl p-6 text-center flex flex-col items-center gap-3 text-xs"
                    style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                  >
                    <p>{homeError}</p>
                    <button
                      type="button"
                      onClick={() => setHomeReloadTick((t) => t + 1)}
                      className="min-h-[36px] px-4 rounded-lg font-semibold cursor-pointer"
                      style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                    >
                      {tr('Tentar novamente', language)}
                    </button>
                  </div>
                ) : (
                  <div className="grid grid-cols-2 @min-[560px]:grid-cols-3 @min-[840px]:grid-cols-4 gap-3">
                    {activeFeed.map((t, idx) => renderFeedCard(t, idx, activeFeed, homeMode))}
                  </div>
                )}
              </section>

              {history.length > 0 && (
                <section className="flex flex-col gap-2 pt-1">
                  <div className="flex items-center justify-between gap-2">
                    <h2 className="text-sm font-bold flex items-center gap-1.5">
                      <Clock3 size={14} style={{ color: theme.muted }} />
                      {tr('Reproduzidos recentemente', language)}
                    </h2>
                    <button
                      type="button"
                      onClick={() => {
                        setLibSection('recent');
                        setTab('library');
                      }}
                      className="text-xs font-semibold cursor-pointer whitespace-nowrap"
                      style={{ color: theme.accent }}
                    >
                      {tr('Ver tudo', language)}
                    </button>
                  </div>
                  <div className="grid grid-cols-1 @min-[700px]:grid-cols-2 gap-x-3">
                    {history.slice(0, 6).map((t, idx) => renderTrackRow(t, idx, history, homeMode))}
                  </div>
                </section>
              )}
            </div>
          </div>
        )}

        {/* SEARCH */}
        {tab === 'search' && (
          <div className="flex-1 overflow-y-auto p-4">
            <div className="mx-auto w-full max-w-[960px] flex flex-col gap-4">
              {renderSearchBar(searchMode, true)}

              {!searchLoading && recentSearches.length > 0 && (
                <div className="flex items-center gap-2 overflow-x-auto pb-1">
                  <span className="text-[11px] shrink-0 whitespace-nowrap" style={{ color: theme.muted }}>
                    {tr('Recentes:', language)}
                  </span>
                  {recentSearches.slice(0, 8).map((term) => (
                    <button
                      key={term}
                      type="button"
                      onClick={() => void runSearch(term, searchMode)}
                      className="min-h-[30px] px-2.5 rounded-lg text-[11.5px] font-medium whitespace-nowrap shrink-0 cursor-pointer hover:brightness-115 transition-colors"
                      style={{ backgroundColor: theme.panel, color: theme.text }}
                    >
                      {term}
                    </button>
                  ))}
                  <button
                    type="button"
                    onClick={() => {
                      setRecentSearches([]);
                      saveYtSearches([]);
                    }}
                    className="text-[11px] whitespace-nowrap shrink-0 px-2 cursor-pointer"
                    style={{ color: theme.muted }}
                  >
                    {tr('Limpar', language)}
                  </button>
                </div>
              )}

              {searchLoading && (
                <div className="py-14 flex justify-center">
                  <Loader2 size={24} className="animate-spin" style={{ color: theme.accent }} />
                </div>
              )}

              {!searchLoading && searchError && (
                <div
                  className="rounded-xl p-4 text-xs"
                  style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                >
                  <p role="alert">{searchError}</p>
                </div>
              )}

              {!searchLoading && filteredSearchResults.length > 0 && (
                <div className="flex flex-col">
                  <div className="flex items-center justify-between px-1 pb-2 text-xs" style={{ color: theme.muted }}>
                    <span className="tabular-nums">
                      {filteredSearchResults.length} {tr('resultados', language)}
                    </span>
                    {searchMode === 'music' && (
                      <button
                        type="button"
                        onClick={() => launchMusic(filteredSearchResults, 0)}
                        className="font-semibold cursor-pointer"
                        style={{ color: theme.accent }}
                      >
                        {tr('Tocar fila', language)}
                      </button>
                    )}
                  </div>
                  {filteredSearchResults.map((track, idx) =>
                    renderTrackRow(track, idx, filteredSearchResults, searchMode)
                  )}
                </div>
              )}

              {!searchLoading && !searchError && filteredSearchResults.length === 0 && (
                <div className="py-14 text-center text-xs" style={{ color: theme.muted }}>
                  {tr('Digite o nome de uma música, artista ou vídeo para pesquisar.', language)}
                </div>
              )}
            </div>
          </div>
        )}

        {/* LIBRARY (Local zero-login + optional Google Account) */}
        {tab === 'library' && (
          <div className="flex-1 overflow-y-auto p-4">
            <div className="mx-auto w-full max-w-[980px] flex flex-col gap-4">
              <div className="flex items-center gap-1.5 overflow-x-auto pb-1">
                {libSections.map((sec) => {
                  const active = libSection === sec.id;
                  return (
                    <button
                      key={sec.id}
                      type="button"
                      onClick={() => {
                        setLibSection(sec.id);
                        setSelectedPlaylist(null);
                      }}
                      className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold whitespace-nowrap shrink-0 cursor-pointer transition-colors"
                      style={
                        active
                          ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                          : { backgroundColor: theme.panel, color: theme.muted }
                      }
                    >
                      <span>{sec.label}</span>
                      {typeof sec.count === 'number' && (
                        <span className="tabular-nums opacity-80">{sec.count}</span>
                      )}
                    </button>
                  );
                })}
              </div>

              {libSection === 'recent' && (
                <section className="flex flex-col gap-2">
                  <div className="flex items-center justify-between gap-2">
                    <h2 className="text-sm font-bold">{tr('Histórico local', language)}</h2>
                    {history.length > 0 && (
                      <button
                        type="button"
                        onClick={() => {
                          setHistory([]);
                          saveYtHistory([]);
                          notify(tr('Histórico limpo', language));
                        }}
                        className="text-xs font-semibold cursor-pointer"
                        style={{ color: theme.muted }}
                      >
                        {tr('Limpar histórico', language)}
                      </button>
                    )}
                  </div>
                  {history.length === 0 ? (
                    <p className="text-xs py-10 text-center" style={{ color: theme.muted }}>
                      {tr('Nenhum item reproduzido ainda.', language)}
                    </p>
                  ) : (
                    <div>{history.map((t, i) => renderTrackRow(t, i, history, 'music'))}</div>
                  )}
                </section>
              )}

              {libSection === 'favorites' && (
                <section className="flex flex-col gap-2">
                  <div className="flex items-center justify-between gap-2">
                    <h2 className="text-sm font-bold">{tr('Favoritos locais', language)}</h2>
                    {favorites.length > 0 && (
                      <button
                        type="button"
                        onClick={() => launchMusic(favorites, 0)}
                        className="text-xs font-semibold cursor-pointer"
                        style={{ color: theme.accent }}
                      >
                        {tr('Tocar tudo', language)}
                      </button>
                    )}
                  </div>
                  {favorites.length === 0 ? (
                    <p className="text-xs py-10 text-center" style={{ color: theme.muted }}>
                      {tr('Toque no ícone de coração em qualquer música ou vídeo para salvar aqui.', language)}
                    </p>
                  ) : (
                    <div>{favorites.map((t, i) => renderTrackRow(t, i, favorites, 'music'))}</div>
                  )}
                </section>
              )}

              {libSection === 'subs' && (
                <section className="flex flex-col gap-4">
                  <div>
                    <h2 className="text-sm font-bold mb-2">{tr('Canais inscritos (local)', language)}</h2>
                    {subs.length === 0 ? (
                      <p className="text-xs py-8 text-center" style={{ color: theme.muted }}>
                        {tr('Inscreva-se em canais pela busca para acompanhar novidades via RSS sem login.', language)}
                      </p>
                    ) : (
                      <div className="grid grid-cols-1 @min-[520px]:grid-cols-2 @min-[820px]:grid-cols-3 gap-2">
                        {subs.map((ch) => (
                          <div
                            key={`${ch.id}-${ch.name}`}
                            className="flex items-center justify-between gap-2 px-3 py-2.5 rounded-xl"
                            style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                          >
                            <div className="min-w-0">
                              <div className="text-xs font-semibold truncate">{ch.name}</div>
                              <div className="text-[10.5px] truncate" style={{ color: theme.muted }}>
                                {ch.id ? tr('Feed RSS ativo', language) : tr('Canal salvo por nome', language)}
                              </div>
                            </div>
                            <button
                              type="button"
                              onClick={() => toggleSub(ch.name, ch.id)}
                              aria-label={tr('Remover inscrição', language)}
                              className="min-h-[32px] min-w-[32px] rounded-lg flex items-center justify-center hover:bg-white/10 cursor-pointer shrink-0"
                              style={{ color: theme.muted }}
                            >
                              <Trash2 size={13} />
                            </button>
                          </div>
                        ))}
                      </div>
                    )}
                  </div>

                  {subsFeedLoading && (
                    <div className="py-6 flex justify-center">
                      <Loader2 size={20} className="animate-spin" style={{ color: theme.accent }} />
                    </div>
                  )}

                  {!subsFeedLoading && filteredSubsFeed.length > 0 && (
                    <div className="flex flex-col gap-2">
                      <h3 className="text-xs font-bold" style={{ color: theme.muted }}>
                        {tr('Últimos envios dos seus canais', language)}
                      </h3>
                      <div className="grid grid-cols-2 @min-[560px]:grid-cols-3 @min-[840px]:grid-cols-4 gap-3">
                        {filteredSubsFeed.map((t, i) => renderFeedCard(t, i, filteredSubsFeed, 'video'))}
                      </div>
                    </div>
                  )}
                </section>
              )}

              {libSection === 'blocked' && (
                <section className="flex flex-col gap-2">
                  <h2 className="text-sm font-bold">{tr('Canais bloqueados', language)}</h2>
                  {blocked.length === 0 ? (
                    <p className="text-xs py-10 text-center" style={{ color: theme.muted }}>
                      {tr('Nenhum canal bloqueado.', language)}
                    </p>
                  ) : (
                    <div className="flex flex-col gap-2">
                      {blocked.map((name) => (
                        <div
                          key={name}
                          className="flex items-center justify-between gap-3 px-3.5 py-2.5 rounded-xl"
                          style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                        >
                          <span className="text-xs font-semibold truncate">{name}</span>
                          <button
                            type="button"
                            onClick={() => toggleBlock(name)}
                            className="min-h-[32px] px-3 rounded-lg text-xs font-semibold cursor-pointer whitespace-nowrap"
                            style={{ backgroundColor: theme.elevated, color: theme.accent }}
                          >
                            {tr('Desbloquear', language)}
                          </button>
                        </div>
                      ))}
                    </div>
                  )}
                </section>
              )}

              {libSection === 'account' && (
                <>
                  {!authStatus.connected ? (
                    <div
                      className="rounded-2xl p-6 text-center flex flex-col items-center gap-3"
                      style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
                    >
                      <QrCode size={36} style={{ color: theme.accent }} />
                      <h2 className="text-base font-bold">{tr('Conecte sua conta Google', language)}</h2>
                      <p className="text-xs max-w-md leading-relaxed" style={{ color: theme.muted }}>
                        {tr('Sincronize suas playlists, músicas e vídeos curtidos e inscrições via QR Code ou código de ativação. Os recursos locais já funcionam sem login.', language)}
                      </p>
                      <button
                        type="button"
                        onClick={() => setQrOpen(true)}
                        className="min-h-[40px] px-5 rounded-xl inline-flex items-center gap-2 text-xs font-semibold cursor-pointer"
                        style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                      >
                        <QrCode size={15} />
                        <span>{tr('Entrar com código / QR', language)}</span>
                      </button>
                    </div>
                  ) : (
                    <div className="flex flex-col gap-5">
                      {/* Logged-in Channel Hero Banner */}
                      <section
                        className="rounded-2xl p-4 flex items-center justify-between gap-4 flex-wrap"
                        style={{
                          background: `linear-gradient(135deg, ${rgbToRgba(theme.accent, 0.14)} 0%, ${theme.panel} 62%)`,
                          border: `1px solid ${themeHairline(theme)}`,
                        }}
                      >
                        <div className="flex items-center gap-3.5 min-w-0">
                          {authStatus.user?.avatarUrl ? (
                            <img
                              src={authStatus.user.avatarUrl}
                              alt={authStatus.user.channelTitle || authStatus.user.name}
                              referrerPolicy="no-referrer"
                              className="w-12 h-12 rounded-full object-cover shrink-0"
                              style={{ border: `2px solid ${rgbToRgba(theme.accent, 0.45)}` }}
                            />
                          ) : (
                            <div
                              className="w-12 h-12 rounded-full flex items-center justify-center text-lg font-bold shrink-0"
                              style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                            >
                              {(authStatus.user?.channelTitle || authStatus.user?.name || 'Y').slice(0, 1).toUpperCase()}
                            </div>
                          )}
                          <div className="min-w-0">
                            <h1 className="text-base font-bold truncate">
                              {authStatus.user?.channelTitle || authStatus.user?.name || tr('Minha conta', language)}
                            </h1>
                            <p className="text-xs mt-0.5 tabular-nums" style={{ color: theme.muted }}>
                              {playlists.length} {tr('playlists', language)} · {likedTracks.length} {tr('curtidos', language)} · {accountSubs.length} {tr('canais', language)}
                            </p>
                          </div>
                        </div>

                        <div className="flex items-center gap-2 shrink-0">
                          <button
                            type="button"
                            onClick={() => void loadLibrary(sessionToken)}
                            className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer hover:brightness-115"
                            style={{ backgroundColor: theme.elevated, color: theme.text }}
                          >
                            <RefreshCw size={13} className={libraryLoading ? 'animate-spin' : ''} />
                            <span>{tr('Atualizar', language)}</span>
                          </button>
                          <button
                            type="button"
                            onClick={() => void handleLogout()}
                            className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer hover:brightness-115"
                            style={{ backgroundColor: theme.elevated, color: theme.muted }}
                          >
                            <LogOut size={13} />
                            <span>{tr('Sair', language)}</span>
                          </button>
                        </div>
                      </section>

                      {selectedPlaylist ? (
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
                                <p className="text-xs tabular-nums" style={{ color: theme.muted }}>
                                  {selectedPlaylist.owner || 'YouTube'} · {playlistTracks.length} {tr('itens', language)}
                                </p>
                              </div>
                            </div>
                            {playlistTracks.length > 0 && (
                              <div className="flex items-center gap-2">
                                <button
                                  type="button"
                                  onClick={() => launchMusic(playlistTracks, 0)}
                                  className="min-h-[36px] px-4 rounded-xl inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer"
                                  style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                                >
                                  <Play size={13} />
                                  <span>{tr('Tocar tudo', language)}</span>
                                </button>
                                <button
                                  type="button"
                                  onClick={() => {
                                    const shuffled = [...playlistTracks].sort(() => Math.random() - 0.5);
                                    launchMusic(shuffled, 0);
                                  }}
                                  className="min-h-[36px] px-3 rounded-xl inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer"
                                  style={{ backgroundColor: theme.panel, color: theme.text }}
                                >
                                  <Shuffle size={13} />
                                  <span>{tr('Aleatório', language)}</span>
                                </button>
                              </div>
                            )}
                          </div>
                          {playlistLoading ? (
                            <div className="py-10 flex justify-center">
                              <Loader2 size={24} className="animate-spin" style={{ color: theme.accent }} />
                            </div>
                          ) : playlistTracks.length === 0 ? (
                            <p className="text-xs py-8 text-center" style={{ color: theme.muted }}>
                              {tr('Playlist vazia ou privada.', language)}
                            </p>
                          ) : (
                            <div>{playlistTracks.map((t, i) => renderTrackRow(t, i, playlistTracks, 'music'))}</div>
                          )}
                        </div>
                      ) : selectedAccountChannel ? (
                        <div className="flex flex-col gap-3">
                          <div className="flex items-center gap-3 min-w-0">
                            <button
                              type="button"
                              onClick={() => {
                                setSelectedAccountChannel(null);
                                setChannelTracks([]);
                              }}
                              className="min-h-[36px] min-w-[36px] rounded-lg flex items-center justify-center cursor-pointer shrink-0"
                              style={{ backgroundColor: theme.panel }}
                              aria-label={tr('Voltar', language)}
                            >
                              <ArrowLeft size={16} />
                            </button>
                            <div className="min-w-0">
                              <h2 className="text-base font-bold truncate">{selectedAccountChannel.title}</h2>
                              <p className="text-xs" style={{ color: theme.muted }}>
                                {tr('Vídeos recentes do canal', language)}
                              </p>
                            </div>
                          </div>
                          {channelLoading ? (
                            <div className="py-10 flex justify-center">
                              <Loader2 size={24} className="animate-spin" style={{ color: theme.accent }} />
                            </div>
                          ) : channelTracks.length === 0 ? (
                            <p className="text-xs py-8 text-center" style={{ color: theme.muted }}>
                              {tr('Nenhum vídeo público encontrado neste canal.', language)}
                            </p>
                          ) : (
                            <div className="grid grid-cols-2 @min-[560px]:grid-cols-3 @min-[840px]:grid-cols-4 gap-3">
                              {channelTracks.map((t, i) => renderFeedCard(t, i, channelTracks, 'video'))}
                            </div>
                          )}
                        </div>
                      ) : (
                        <>
                          {/* Account Sub-tabs */}
                          <div className="flex items-center gap-1.5 overflow-x-auto">
                            {(
                              [
                                { id: 'overview', label: tr('Visão geral', language) },
                                { id: 'playlists', label: `${tr('Playlists', language)} (${playlists.length})` },
                                { id: 'liked', label: `${tr('Curtidos', language)} (${likedTracks.length})` },
                                { id: 'channels', label: `${tr('Canais', language)} (${accountSubs.length})` },
                              ] as const
                            ).map((item) => {
                              const active = accountView === item.id;
                              return (
                                <button
                                  key={item.id}
                                  type="button"
                                  onClick={() => setAccountView(item.id)}
                                  className="min-h-[32px] px-3 rounded-lg text-xs font-semibold whitespace-nowrap shrink-0 cursor-pointer"
                                  style={
                                    active
                                      ? { backgroundColor: rgbToRgba(theme.accent, 0.18), color: theme.accent }
                                      : { backgroundColor: theme.panel, color: theme.muted }
                                  }
                                >
                                  {item.label}
                                </button>
                              );
                            })}
                          </div>

                          {libraryLoading ? (
                            <div className="py-12 flex justify-center">
                              <Loader2 size={24} className="animate-spin" style={{ color: theme.accent }} />
                            </div>
                          ) : libraryError ? (
                            <div className="rounded-xl p-4 text-xs text-rose-300" style={{ backgroundColor: theme.panel }}>
                              {libraryError}
                            </div>
                          ) : (
                            <div className="flex flex-col gap-6">
                              {(accountView === 'overview' || accountView === 'playlists') && (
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
                                          className="text-left rounded-xl p-2.5 flex flex-col gap-2 cursor-pointer transition-colors hover:brightness-105"
                                          style={{
                                            backgroundColor: theme.panel,
                                            border: `1px solid ${themeHairline(theme)}`,
                                          }}
                                        >
                                          <div className="aspect-video w-full rounded-lg overflow-hidden bg-black/30 flex items-center justify-center relative">
                                            {pl.thumbnail ? (
                                              <img
                                                src={pl.thumbnail}
                                                alt={pl.title}
                                                referrerPolicy="no-referrer"
                                                className="w-full h-full object-cover"
                                              />
                                            ) : (
                                              <ListMusic size={24} style={{ color: theme.muted }} />
                                            )}
                                            <span className="absolute bottom-1.5 right-1.5 px-1.5 py-0.5 rounded bg-black/82 text-[10px] font-semibold text-white tabular-nums leading-none">
                                              {pl.itemCount}
                                            </span>
                                          </div>
                                          <div className="min-w-0">
                                            <div className="text-xs font-semibold truncate">{pl.title}</div>
                                            <div className="text-[11px] truncate" style={{ color: theme.muted }}>
                                              {pl.owner || 'YouTube'}
                                            </div>
                                          </div>
                                        </button>
                                      ))}
                                    </div>
                                  )}
                                </section>
                              )}

                              {(accountView === 'overview' || accountView === 'liked') && (
                                <section className="flex flex-col gap-2.5">
                                  <div className="flex items-center justify-between gap-2">
                                    <h2 className="text-sm font-bold flex items-center gap-1.5">
                                      <Heart size={15} style={{ color: theme.accent }} />
                                      {tr('Seus vídeos e músicas curtidas', language)}
                                    </h2>
                                    {likedTracks.length > 0 && (
                                      <div className="flex items-center gap-2">
                                        <button
                                          type="button"
                                          onClick={() => launchMusic(likedTracks, 0)}
                                          className="text-xs font-semibold cursor-pointer"
                                          style={{ color: theme.accent }}
                                        >
                                          {tr('Tocar tudo', language)}
                                        </button>
                                        {accountView === 'overview' && likedTracks.length > 8 && (
                                          <button
                                            type="button"
                                            onClick={() => setAccountView('liked')}
                                            className="text-xs font-semibold cursor-pointer"
                                            style={{ color: theme.muted }}
                                          >
                                            {tr('Ver tudo', language)}
                                          </button>
                                        )}
                                      </div>
                                    )}
                                  </div>
                                  {likedTracks.length === 0 ? (
                                    <p className="text-xs" style={{ color: theme.muted }}>
                                      {tr('Nenhum vídeo ou música curtida encontrada.', language)}
                                    </p>
                                  ) : accountView === 'overview' ? (
                                    <div className="grid grid-cols-2 @min-[560px]:grid-cols-3 @min-[840px]:grid-cols-4 gap-3">
                                      {likedTracks.slice(0, 8).map((t, i) => renderFeedCard(t, i, likedTracks, 'video'))}
                                    </div>
                                  ) : (
                                    <div>{likedTracks.map((t, i) => renderTrackRow(t, i, likedTracks, 'music'))}</div>
                                  )}
                                </section>
                              )}

                              {(accountView === 'overview' || accountView === 'channels') && accountSubs.length > 0 && (
                                <section className="flex flex-col gap-2.5">
                                  <h2 className="text-sm font-bold">{tr('Inscrições da conta', language)}</h2>
                                  <div className="grid grid-cols-2 @min-[580px]:grid-cols-4 gap-2.5">
                                    {(accountView === 'overview' ? accountSubs.slice(0, 8) : accountSubs).map((ch) => (
                                      <button
                                        key={ch.id}
                                        type="button"
                                        onClick={() => void openAccountChannel(ch)}
                                        className="flex items-center gap-2.5 p-2.5 rounded-xl text-left cursor-pointer hover:brightness-110 transition-colors"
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
                                          <div
                                            className="w-8 h-8 rounded-full flex items-center justify-center text-xs font-bold shrink-0"
                                            style={{ backgroundColor: theme.elevated, color: theme.accent }}
                                          >
                                            {ch.title.slice(0, 1).toUpperCase()}
                                          </div>
                                        )}
                                        <span className="text-xs font-medium truncate">{ch.title}</span>
                                      </button>
                                    ))}
                                  </div>
                                </section>
                              )}

                              <div
                                className="rounded-xl px-3.5 py-2.5 text-[11.5px] leading-relaxed"
                                style={{ backgroundColor: theme.panel, color: theme.muted, border: `1px solid ${themeHairline(theme)}` }}
                              >
                                {tr('No R36S: abra Opções → Transferir via Wi-Fi para enviar seu JSON OAuth (tipo TV) ou URL HTTPS publicada pelo celular e entrar por código sem remover o cartão SD.', language)}
                              </div>
                            </div>
                          )}
                        </>
                      )}
                    </div>
                  )}
                </>
              )}
            </div>
          </div>
        )}

        {/* PREFERENCES (matches R36S u_preferences.txt) */}
        {tab === 'prefs' && (
          <div className="flex-1 overflow-y-auto p-4">
            <div className="mx-auto w-full max-w-[760px] flex flex-col gap-5">
              <div>
                <h1 className="text-base font-bold tracking-tight">{tr('Preferências do YouTube', language)}</h1>
                <p className="text-[11.5px] mt-0.5 tabular-nums" style={{ color: theme.muted }}>
                  {favorites.length} {tr('favoritos', language)} · {subs.length} {tr('inscrições', language)} · {history.length} {tr('histórico', language)} · {Object.keys(seenMap).length} {tr('vistos', language)} · {blocked.length} {tr('bloqueados', language)}
                </p>
              </div>

              <div
                className="rounded-2xl px-4 py-1"
                style={{ backgroundColor: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
              >
                <div
                  className="flex items-center justify-between gap-4 py-3"
                  style={{ borderBottom: `1px solid ${rgbToRgba(theme.text, 0.06)}` }}
                >
                  <div>
                    <div className="text-[13px] font-semibold">{tr('Qualidade preferida (R36S)', language)}</div>
                    <div className="text-[11.5px] mt-0.5" style={{ color: theme.muted }}>
                      {tr('Auto (mínima) escolhe a menor resolução compatível no R36S; selecione 360p ou 480p para priorizar imagem.', language)}
                    </div>
                  </div>
                  <div
                    className="inline-flex items-center gap-1 p-1 rounded-lg shrink-0"
                    style={{ backgroundColor: theme.bg }}
                  >
                    {(['auto', '360', '480'] as const).map((q) => (
                      <button
                        key={q}
                        type="button"
                        onClick={() => updatePrefs({ quality: q })}
                        className="min-h-[30px] px-2.5 rounded-md text-xs font-semibold cursor-pointer whitespace-nowrap"
                        style={
                          prefs.quality === q
                            ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                            : { color: theme.muted }
                        }
                      >
                        {q === 'auto' ? 'Auto (mínima)' : `${q}p`}
                      </button>
                    ))}
                  </div>
                </div>

                {renderToggleRow(
                  tr('Avanço automático', language),
                  tr('Toca a próxima música da fila automaticamente ao terminar.', language),
                  prefs.autoplay,
                  () => updatePrefs({ autoplay: !prefs.autoplay })
                )}
                {renderToggleRow(
                  tr('Retomar reprodução', language),
                  tr('Salva a posição e marca o item como visto ao atingir 95%.', language),
                  prefs.resumeEnabled,
                  () => updatePrefs({ resumeEnabled: !prefs.resumeEnabled })
                )}
                {renderToggleRow(
                  tr('Ocultar Shorts', language),
                  tr('Ignora vídeos verticais curtos nos feeds e buscas.', language),
                  prefs.hideShorts,
                  () => updatePrefs({ hideShorts: !prefs.hideShorts })
                )}
                {renderToggleRow(
                  tr('Ocultar assistidos', language),
                  tr('Esconde vídeos já concluídos nas listas públicas.', language),
                  prefs.hideSeen,
                  () => updatePrefs({ hideSeen: !prefs.hideSeen })
                )}
                {renderToggleRow(
                  'SponsorBlock',
                  tr('Pula automaticamente patrocínios, intros e trechos configurados.', language),
                  prefs.sponsorblock,
                  () => updatePrefs({ sponsorblock: !prefs.sponsorblock })
                )}

                {prefs.sponsorblock && (
                  <div className="py-3 flex flex-wrap items-center gap-2">
                    {SB_CATEGORY_OPTIONS.map((cat) => {
                      const on = activeSbCats.includes(cat.id);
                      return (
                        <button
                          key={cat.id}
                          type="button"
                          onClick={() => {
                            const next = on
                              ? activeSbCats.filter((c) => c !== cat.id)
                              : [...activeSbCats, cat.id];
                            updatePrefs({
                              sbCategories: (next.length > 0 ? next : ['sponsor']).join(','),
                            });
                          }}
                          className="min-h-[30px] px-2.5 rounded-lg inline-flex items-center gap-1.5 text-[11.5px] font-medium cursor-pointer whitespace-nowrap"
                          style={{
                            backgroundColor: on ? rgbToRgba(theme.accent, 0.16) : theme.bg,
                            color: on ? theme.accent : theme.muted,
                          }}
                        >
                          {on && <Check size={12} />}
                          <span>{cat.label}</span>
                        </button>
                      );
                    })}
                  </div>
                )}
              </div>

              <div className="flex flex-wrap items-center justify-between gap-3">
                <div className="flex items-center gap-2">
                  <span className="text-xs font-medium" style={{ color: theme.muted }}>
                    {tr('Região:', language)}
                  </span>
                  {(['BR', 'PT', 'US'] as const).map((reg) => (
                    <button
                      key={reg}
                      type="button"
                      onClick={() => updatePrefs({ region: reg })}
                      className="min-h-[32px] px-3 rounded-lg text-xs font-semibold cursor-pointer"
                      style={
                        prefs.region === reg
                          ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                          : { backgroundColor: theme.panel, color: theme.muted }
                      }
                    >
                      {reg}
                    </button>
                  ))}
                  <button
                    type="button"
                    onClick={() => {
                      saveYtPrefs(DEFAULT_YT_PREFS);
                      setPrefs(DEFAULT_YT_PREFS);
                      notify(tr('Preferências restauradas', language));
                    }}
                    className="min-h-[32px] px-3 rounded-lg text-xs font-medium cursor-pointer"
                    style={{ backgroundColor: theme.panel, color: theme.muted }}
                  >
                    {tr('Restaurar', language)}
                  </button>
                </div>

                <div className="flex items-center gap-2">
                  <button
                    type="button"
                    onClick={handleExportPrefs}
                    className="min-h-[36px] px-3.5 rounded-xl inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap"
                    style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                  >
                    <Download size={13} />
                    <span>{tr('Exportar u_preferences.txt', language)}</span>
                  </button>
                  <button
                    type="button"
                    onClick={handleClearLocalData}
                    className="min-h-[36px] px-3.5 rounded-xl inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer whitespace-nowrap"
                    style={{
                      backgroundColor: clearArmed ? 'rgba(239,68,68,0.2)' : theme.panel,
                      color: clearArmed ? '#fca5a5' : theme.muted,
                    }}
                  >
                    <Trash2 size={13} />
                    <span>{clearArmed ? tr('Confirmar limpeza', language) : tr('Limpar dados locais', language)}</span>
                  </button>
                </div>
              </div>
            </div>
          </div>
        )}
      </div>

      {optionsOpen && (
        <div
          role="dialog"
          aria-modal="true"
          aria-label={tr('Opções do YouTube', language)}
          className="absolute inset-0 z-40 flex items-center justify-center p-4 bg-black/70 backdrop-blur-xs"
          onClick={() => setOptionsOpen(false)}
        >
          <div
            className="w-full max-w-[540px] max-h-[88%] flex flex-col rounded-2xl overflow-hidden shadow-2xl"
            style={{
              backgroundColor: theme.panel,
              border: `1px solid ${themeHairline(theme)}`,
            }}
            onClick={(e) => e.stopPropagation()}
          >
            <div
              className="flex items-center justify-between gap-3 px-4 py-3 shrink-0"
              style={{ borderBottom: `1px solid ${themeHairline(theme)}` }}
            >
              <div className="min-w-0">
                <h2 className="text-sm font-bold tracking-tight">{tr('Opções do YouTube', language)}</h2>
                <p className="text-[11px] tabular-nums mt-0.5 flex items-center gap-1" style={{ color: theme.muted }}>
                  <R36SButtonIcon btn="SELECT" theme={theme} size={14} />
                  <span>{tr('para abrir ou fechar', language)} · {favorites.length} {tr('fav', language)} · {subs.length} {tr('canais', language)}</span>
                </p>
              </div>
              <button
                type="button"
                onClick={() => setOptionsOpen(false)}
                aria-label={tr('Fechar', language)}
                className="min-h-[34px] min-w-[34px] rounded-lg flex items-center justify-center cursor-pointer hover:bg-white/10"
                style={{ color: theme.muted }}
              >
                <X size={16} />
              </button>
            </div>

            <div className="flex-1 overflow-y-auto px-4 py-2 flex flex-col gap-1">
              <div className="py-2 flex flex-wrap items-center gap-2" style={{ borderBottom: `1px solid ${rgbToRgba(theme.text, 0.06)}` }}>
                {authStatus.connected ? (
                  <>
                    <button
                      type="button"
                      onClick={() => {
                        setOptionsOpen(false);
                        setTab('library');
                        setLibSection('account');
                      }}
                      className="min-h-[36px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer"
                      style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                    >
                      <UserCheck size={14} />
                      <span>{tr('Minha conta', language)}</span>
                    </button>
                    <button
                      type="button"
                      onClick={() => void handleLogout()}
                      className="min-h-[36px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer"
                      style={{ backgroundColor: theme.elevated, color: theme.text }}
                    >
                      <LogOut size={14} />
                      <span>{tr('Sair da conta', language)}</span>
                    </button>
                  </>
                ) : (
                  <button
                    type="button"
                    onClick={() => {
                      setOptionsOpen(false);
                      setQrOpen(true);
                    }}
                    className="min-h-[36px] px-3.5 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer"
                    style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                  >
                    <QrCode size={14} />
                    <span>{tr('Entrar no YouTube (QR)', language)}</span>
                  </button>
                )}
                <button
                  type="button"
                  onClick={() => {
                    setOptionsOpen(false);
                    setTab('library');
                    setLibSection('blocked');
                  }}
                  className="min-h-[36px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-medium cursor-pointer"
                  style={{ backgroundColor: theme.elevated, color: theme.text }}
                >
                  <Ban size={13} />
                  <span>{tr('Canais bloqueados', language)} ({blocked.length})</span>
                </button>
                <button
                  type="button"
                  onClick={() => {
                    setOptionsOpen(false);
                    setHomeReloadTick((t) => t + 1);
                    if (authStatus.connected) void loadLibrary(sessionToken);
                    notify(tr('Atualizando YouTube...', language));
                  }}
                  className="min-h-[36px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-medium cursor-pointer"
                  style={{ backgroundColor: theme.elevated, color: theme.text }}
                >
                  <RefreshCw size={13} />
                  <span>{tr('Atualizar lista', language)}</span>
                </button>
              </div>

              <div
                className="flex items-center justify-between gap-3 py-2.5"
                style={{ borderBottom: `1px solid ${rgbToRgba(theme.text, 0.06)}` }}
              >
                <span className="text-[12.5px] font-semibold">{tr('Qualidade (R36S)', language)}</span>
                <div className="inline-flex items-center gap-1 p-1 rounded-lg" style={{ backgroundColor: theme.bg }}>
                  {(['auto', '360', '480'] as const).map((q) => (
                    <button
                      key={q}
                      type="button"
                      onClick={() => updatePrefs({ quality: q })}
                      className="min-h-[30px] px-2.5 rounded-md text-xs font-semibold cursor-pointer"
                      style={
                        prefs.quality === q
                          ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                          : { color: theme.muted }
                      }
                    >
                      {q === 'auto' ? 'Auto (mínima)' : `${q}p`}
                    </button>
                  ))}
                </div>
              </div>

              {renderToggleRow(
                tr('Avanço automático', language),
                tr('Toca a próxima música automaticamente.', language),
                prefs.autoplay,
                () => updatePrefs({ autoplay: !prefs.autoplay })
              )}
              {renderToggleRow(
                tr('Retomar reprodução', language),
                tr('Salva o ponto e marca como visto em 95%.', language),
                prefs.resumeEnabled,
                () => updatePrefs({ resumeEnabled: !prefs.resumeEnabled })
              )}
              {renderToggleRow(
                tr('Ocultar Shorts', language),
                tr('Ignora vídeos curtos verticais nos feeds.', language),
                prefs.hideShorts,
                () => updatePrefs({ hideShorts: !prefs.hideShorts })
              )}
              {renderToggleRow(
                tr('Ocultar assistidos', language),
                tr('Esconde vídeos concluídos nas listas públicas.', language),
                prefs.hideSeen,
                () => updatePrefs({ hideSeen: !prefs.hideSeen })
              )}
              {renderToggleRow(
                'SponsorBlock',
                tr('Pula patrocínios, intros e trechos configurados.', language),
                prefs.sponsorblock,
                () => updatePrefs({ sponsorblock: !prefs.sponsorblock })
              )}

              <div className="py-2.5 flex flex-wrap items-center justify-between gap-2">
                <div className="flex items-center gap-1.5">
                  <span className="text-xs font-medium" style={{ color: theme.muted }}>
                    {tr('Região:', language)}
                  </span>
                  {(['BR', 'PT', 'US'] as const).map((reg) => (
                    <button
                      key={reg}
                      type="button"
                      onClick={() => updatePrefs({ region: reg })}
                      className="min-h-[30px] px-2.5 rounded-md text-xs font-semibold cursor-pointer"
                      style={
                        prefs.region === reg
                          ? { backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }
                          : { backgroundColor: theme.elevated, color: theme.muted }
                      }
                    >
                      {reg}
                    </button>
                  ))}
                </div>
                <button
                  type="button"
                  onClick={() => {
                    setOptionsOpen(false);
                    setTab('prefs');
                  }}
                  className="min-h-[32px] px-3 rounded-lg text-xs font-semibold cursor-pointer"
                  style={{ backgroundColor: theme.elevated, color: theme.accent }}
                >
                  {tr('Mais preferências', language)}
                </button>
              </div>
            </div>

            {onOpenGlobalOptions && (
              <div
                className="px-4 py-2.5 flex items-center justify-between gap-2 shrink-0"
                style={{ borderTop: `1px solid ${themeHairline(theme)}`, backgroundColor: theme.bg }}
              >
                <button
                  type="button"
                  onClick={() => {
                    setOptionsOpen(false);
                    onOpenGlobalOptions();
                  }}
                  className="text-xs font-semibold cursor-pointer hover:underline"
                  style={{ color: theme.muted }}
                >
                  {tr('Abrir opções gerais do K Player', language)}
                </button>
                <button
                  type="button"
                  onClick={handleExportPrefs}
                  className="min-h-[32px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer"
                  style={{ backgroundColor: theme.elevated, color: theme.text }}
                >
                  <Download size={13} />
                  <span>u_preferences.txt</span>
                </button>
              </div>
            )}
          </div>
        </div>
      )}

      {qrOpen && (
        <QrLoginModal
          theme={theme}
          language={language}
          configured={authStatus.configured}
          onClose={() => setQrOpen(false)}
          onAuthorized={handleAuthorized}
        />
      )}

      <FooterBar
        theme={theme}
        toast={inlineMsg || toast}
        hints={[
          { key: 'L/R', label: tr('Abas', language) },
          { key: 'X', label: tr('Modo', language) },
          { key: 'SELECT', label: tr('Opções do YouTube', language) },
          { key: 'A', label: tr('Voltar', language) },
        ]}
      />
    </div>
  );
});
