import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { DEFAULT_THEME_INDEX, KP_THEMES } from './themes';
import { detectRegionalLanguage, getRegionForLanguage, LANGUAGE_NAMES, TERMS_PAGES, tr } from './i18n';
import type {
  AppUpdateStatus,
  EqPresetName,
  FootballMatch,
  IptvChannel,
  LanguageCode,
  MediaTrack,
  OptionsContext,
  PlaybackHistoryEntry,
  RadioStation,
  RepeatMode,
  ScreenMode,
  VideoFit,
  WeatherData,
  WeatherLocation,
  WeatherMode,
} from './types';
import {
  AUDIO_EXT_RE,
  VIDEO_EXT_RE,
  createInitialDemoTracks,
  formatBytes,
  formatTime,
  parseLrc,
} from './utils/media';
import { describeWeatherCode, formatWeatherLocationShort } from './utils/weather';
import { getWeatherHomeHero } from './utils/weatherMood';
import {
  CROSSFADE_OPTIONS,
  createTrackBookmark,
  emptyListeningStats,
  loadAudioLabSettings,
  loadListeningStats,
  loadTrackBookmarks,
  recordTrackListeningSeconds,
  recordTrackPlayStart,
  saveAudioLabSettings,
  saveListeningStats,
  saveTrackBookmarks,
  type AudioLabSettings,
  type ListeningStats,
  type TrackBookmark,
} from './utils/audioLab';
import {
  BATTERY_PROFILE_LABELS,
  BATTERY_PROFILE_ORDER,
  getBatteryProfileBrightnessCap,
  loadGamerModeSettings,
  saveGamerModeSettings,
  type GamerModeSettings,
} from './utils/gamerMode';
import {
  formatLyricOffset,
  formatPeerMode,
  loadConnectivitySettings,
  saveConnectivitySettings,
  type ConnectivitySettings,
} from './utils/connectivity';
import {
  dataUrlToBytes,
  embedId3MetadataInMp3,
  enrichTrackMetadata,
  getCachedTrackMetadata,
  safeFileStem,
  triggerDownload,
} from './utils/musicMetadataApi';
import { HeaderBar, UpdateBannerContext } from './components/HeaderBar';
import { OptionsMenu, type OptionsMenuHandle, type OptionSectionId } from './components/OptionsMenu';
import {
  ScreensaverOverlay,
  SCREENSAVER_TIMEOUT_OPTIONS,
  SCREENSAVER_VIZ_LABELS,
  formatScreensaverTimeout,
} from './components/ScreensaverOverlay';
import { WeatherGlyph, WeatherScreen, type WeatherScreenHandle } from './components/WeatherScreen';
import {
  AudioVisualizer,
  FooterBar,
  KpCardIcon,
  KpSprite,
  ModernBackdrop,
  PlayDisc,
  TileArrow,
  TransportSkipButton,
  VinylArt,
  mixRgb,
  modernCardStyle,
  modernPanelStyle,
  modernPillStyle,
  rgbToRgba,
  themeHairline,
} from './components/R36SIcons';
import { R36SControls, type R36SButton } from './components/R36SControls';
import type { ChatControls } from './components/HomeChat';
import { VideoScreen, type VideoScreenHandle } from './components/VideoScreen';
import { CloudSun, Mic, Newspaper, Lightbulb, Pause, Play, SkipBack, SkipForward, SlidersHorizontal, Wifi } from 'lucide-react';
import { PlacarDaBolaScreen, type PlacarDaBolaHandle } from './components/PlacarDaBolaScreen';
import { NewsScreen, type NewsScreenHandle } from './components/NewsScreen';
import { SmartHomeScreen, type SmartHomeHandle } from './components/SmartHomeScreen';
import { FileManagerScreen, type FileManagerScreenHandle } from './components/FileManagerScreen';
import { GameTrainerDemoStage, TRAINER_ROW_COUNT } from './components/GameTrainerOverlay';
import { IptvScreen, type IptvScreenHandle } from './components/IptvScreen';
import { BLADE_AI_INDEX, BLADE_COLUMNS, BLADE_FOOTBALL_INDEX, BLADE_HUB_COUNT, BLADE_PODCAST_INDEX, BLADE_YOUTUBE_INDEX, HOME_HUB_COLUMNS, HOME_HUB_COUNT, RedesignedHomeView, RedesignedMusicView } from './components/RedesignedViews';
import { PodcastScreen, type PodcastScreenHandle } from './components/PodcastScreen';
import { YouTubeScreen, type YouTubeScreenHandle } from './components/YouTubeScreen';
import { AiConsoleScreen, type AiConsoleScreenHandle } from './components/AiConsoleScreen';
import { useYouTubePlayer } from './youtube/useYouTubePlayer';
import { fetchYtSponsorBlock } from './youtube/api';
import { getYtResumeMs, loadYtPrefs, saveYtResumePosition } from './youtube/store';
import type { YtSkipSegment, YtTrack } from './youtube/types';
import { BootSplashScreen, type BootPreloadStatus } from './components/BootSplashScreen';
import { AndroidPlayerApp } from './components/AndroidPlayerApp';
import {
  DEFAULT_ADULT_PIN_HASH,
  DiagnosticsScreen,
  GamepadPinModal,
  SavedPlaylistsModal,
  ScreenOffCurtain,
  WifiTransferScreen,
  type SavedM3uPlaylist,
} from './components/SystemToolsModals';
import { playSfxForButton, playUiSfx, setUiSfxEnabled } from './utils/sfx';
import scraperCoverImg from './assets/images/kplayer_cover_transparent_v208.png';
import scraperBoxartImg from './assets/images/kplayer_boxart_disc_v208_1795391407681.jpg';
import scraperMarqueeImg from './assets/images/kplayer_marquee_transparent_v208.png';
import scraperFanartImg from './assets/images/kplayer_fanart_disc_v208_1795391408989.jpg';
import latestRelease from '../updates/latest.json';

const APP_VERSION = '3.3.0';
const DEFAULT_CHANGELOG_NOTES = [
  'YouTube unificado com apenas uma barra de busca (sem abas ou botões duplicados de Buscar) no R36S e na prévia Web.',
  'Menu próprio "Opções do YouTube" ao apertar SELECT no R36S e na prévia Web (conta, preferências, SponsorBlock, filtros, QR Wi-Fi e acesso às opções gerais do K Player).',
  'Refinamento visual no R36S e na Web: grade sem corte vertical na segunda linha, hierarquia mais limpa e melhor contraste.',
  ...latestRelease.notes.slice(0, 1),
];
const ORIGINAL_HOME_COLUMNS = 5;
const ORIGINAL_HOME_COUNT = 2 * ORIGINAL_HOME_COLUMNS;

const TRAINER_DEMO_FALLBACK_TRACKS = [
  'Vice Boulevard — Synthwave FM',
  'Los Santos Night Drive (R36S Mix)',
  'San Fierro Lo-Fi Beats',
  'Rádio Ilha 104.5 FM (Ao Vivo)',
];

const RADIO_CATEGORIES = [
  'Brasil',
  'Mais ouvidas',
  'Pop',
  'Rock',
  'Notícias',
  'Rádio do Usuário',
  'Favoritas',
] as const;

const SLEEP_OPTIONS = [0, 15, 30, 45, 60, 90, 120] as const;

const EQ_PRESETS: Array<{ name: EqPresetName; low: number; mid: number; high: number }> = [
  { name: 'Desativada', low: 0, mid: 0, high: 0 },
  { name: 'Flat', low: 0, mid: 0, high: 0 },
  { name: 'Bass Boost', low: 7, mid: 1, high: -1 },
  { name: 'Rock', low: 5, mid: -1, high: 4 },
  { name: 'Pop', low: -1, mid: 4, high: 3 },
  { name: 'Jazz', low: 3, mid: 2, high: 4 },
  { name: 'Classical', low: 3, mid: 0, high: 5 },
  { name: 'Electronic', low: 6, mid: 1, high: 5 },
];

type R36SDisplayMode = 'auto' | 'r36s' | 'square' | 'wide';

const R36S_DISPLAY_MODES: Array<{
  id: R36SDisplayMode;
  short: string;
  label: string;
  width?: number;
  height?: number;
}> = [
  { id: 'auto', short: 'Auto', label: 'Auto (Adaptativo)' },
  { id: 'r36s', short: '4:3', label: 'Clássico 4:3', width: 640, height: 480 },
  { id: 'square', short: '1:1', label: 'R36S Plus 1:1 (720×720)', width: 720, height: 720 },
  { id: 'wide', short: '16:9', label: 'Widescreen 16:9 (960×540)', width: 960, height: 540 },
];

type AndroidDisplayMode = 'auto' | 'phone' | 'landscape' | 'tablet';

const ANDROID_DISPLAY_MODES: Array<{
  id: AndroidDisplayMode;
  short: string;
  label: string;
  width?: number;
  height?: number;
}> = [
  { id: 'auto', short: 'Auto', label: 'Auto (Adaptativo)' },
  { id: 'phone', short: 'Celular', label: 'Celular Retrato (390×780)', width: 390, height: 780 },
  { id: 'landscape', short: 'Paisagem', label: 'Celular Paisagem (820×400)', width: 820, height: 400 },
  { id: 'tablet', short: 'Tablet', label: 'Tablet / Dobrável (960×640)', width: 960, height: 640 },
];


function loadStorage<T>(key: string, fallback: T): T {
  try {
    const raw = localStorage.getItem(key);
    return raw ? (JSON.parse(raw) as T) : fallback;
  } catch {
    return fallback;
  }
}

export default function App() {
  // Persisted preferences matching KPlayer R36S settings.cfg & preferences.cfg
  const [language, setLanguage] = useState<LanguageCode>(() => {
    try {
      const raw = localStorage.getItem('kp_lang');
      if (raw !== null) {
        const parsed = JSON.parse(raw);
        if (typeof parsed === 'number' && parsed >= 0 && parsed < LANGUAGE_NAMES.length) {
          return parsed as LanguageCode;
        }
      }
    } catch {
      // Fall back to regional auto-detection
    }
    return detectRegionalLanguage();
  });
  const [onboarded, setOnboarded] = useState<boolean>(() => loadStorage('kp_onboarded', false));
  const [themeIndex, setThemeIndex] = useState<number>(DEFAULT_THEME_INDEX);
  const [welcomeFocus, setWelcomeFocus] = useState<0 | 1>(0);
  const [repeatMode, setRepeatMode] = useState<RepeatMode>(() => loadStorage('kp_repeat', 0));
  const [shuffle, setShuffle] = useState<boolean>(() => loadStorage('kp_shuffle', false));
  const [weatherMode, setWeatherMode] = useState<WeatherMode>(() => {
    const saved = loadStorage<string>('kp_weather_mode', '');
    if (saved === 'ip' || saved === 'manual' || saved === 'unset') return saved;
    return loadStorage<boolean>('kp_ip_loc', false) ? 'ip' : 'unset';
  });
  const [weatherLocation, setWeatherLocation] = useState<WeatherLocation | null>(() =>
    loadStorage<WeatherLocation | null>('kp_weather_loc', null)
  );
  const [weatherData, setWeatherData] = useState<WeatherData | null>(() => {
    const cached = loadStorage<WeatherData | null>('kp_weather_last_forecast', null);
    return weatherMode !== 'unset' && weatherLocation && cached?.current && cached.location &&
      Math.abs(cached.location.latitude - weatherLocation.latitude) < 0.01 &&
      Math.abs(cached.location.longitude - weatherLocation.longitude) < 0.01 &&
      Math.abs(Date.now() - cached.fetchedAt) < 12 * 60 * 60_000 ? cached : null;
  });
  useEffect(() => {
    try {
      if (weatherData) localStorage.setItem('kp_weather_last_forecast', JSON.stringify(weatherData));
      else if (weatherMode === 'unset') localStorage.removeItem('kp_weather_last_forecast');
    } catch { /* Weather still works when browser storage is unavailable. */ }
  }, [weatherData, weatherMode]);
  const [weatherLoading, setWeatherLoading] = useState<boolean>(false);
  const [weatherError, setWeatherError] = useState<string | null>(null);
  const [weatherSetupView, setWeatherSetupView] = useState<'auto' | 'choose' | 'manual'>('auto');
  const [favoriteTrackIds, setFavoriteTrackIds] = useState<string[]>(() =>
    loadStorage('kp_fav_tracks', [])
  );
  const [favoriteRadios, setFavoriteRadios] = useState<RadioStation[]>(() =>
    loadStorage('kp_fav_radios', [])
  );
  const [playbackHistory, setPlaybackHistory] = useState<PlaybackHistoryEntry[]>(() =>
    loadStorage('kp_history', [])
  );
  const [updateStatus, setUpdateStatus] = useState<AppUpdateStatus | null>(null);
  const [updateChecking, setUpdateChecking] = useState<boolean>(false);
  const [updateApplying, setUpdateApplying] = useState<boolean>(false);
  const [updateMessage, setUpdateMessage] = useState<string | null>(null);
  const [updateProgress, setUpdateProgress] = useState<number>(0);
  const [updateStage, setUpdateStage] = useState<string | null>(null);
  const [updateDetail, setUpdateDetail] = useState<string | null>(null);
  const [optionsInitialSection, setOptionsInitialSection] = useState<OptionSectionId | undefined>(undefined);
  const [optionsContext, setOptionsContext] = useState<OptionsContext>('general');
  const [homeLayoutInverted, setHomeLayoutInverted] = useState<boolean>(() =>
    loadStorage('kp_home_layout_inverted', false)
  );
  const [homeTileOrder, setHomeTileOrder] = useState<number[]>(() => {
    const fallback = Array.from({ length: BLADE_HUB_COUNT }, (_, i) => i);
    const saved = loadStorage<unknown>('kplayer_home_tile_order_v1', fallback);
    if (
      Array.isArray(saved) &&
      saved.length === BLADE_HUB_COUNT &&
      saved.every((n) => typeof n === 'number' && Number.isInteger(n) && n >= 0 && n < BLADE_HUB_COUNT) &&
      new Set(saved).size === BLADE_HUB_COUNT
    ) {
      return saved as number[];
    }
    return fallback;
  });
  const [homeEditMode, setHomeEditMode] = useState<boolean>(false);
  const [homeGrabbedSlot, setHomeGrabbedSlot] = useState<number | null>(null);
  const [screensaverTimeoutSec, setScreensaverTimeoutSec] = useState<number>(() => {
    const saved = loadStorage<number>('kp_ss_timeout_v207', 30);
    return (SCREENSAVER_TIMEOUT_OPTIONS as readonly number[]).includes(saved) ? saved : 30;
  });
  const [screensaverVizStyle, setScreensaverVizStyle] = useState<number>(() => {
    const saved = loadStorage<number>('kp_ss_viz', 0);
    return saved >= 0 && saved < SCREENSAVER_VIZ_LABELS.length ? saved : 0;
  });
  const [screensaverShowClock, setScreensaverShowClock] = useState<boolean>(() =>
    loadStorage('kp_ss_clock', true)
  );
  const [screensaverShowLyrics, setScreensaverShowLyrics] = useState<boolean>(() =>
    loadStorage('kp_ss_lyrics', true)
  );
  const [uiSfxEnabled, setUiSfxEnabledState] = useState<boolean>(() =>
    loadStorage('kp_ui_sfx', true)
  );
  useEffect(() => {
    setUiSfxEnabled(uiSfxEnabled);
    try {
      localStorage.setItem('kp_ui_sfx', JSON.stringify(uiSfxEnabled));
    } catch {
      // Ignore storage quota errors
    }
  }, [uiSfxEnabled]);
  const [bgAudioPreview, setBgAudioPreview] = useState<boolean>(() =>
    loadStorage('kp_bg_audio_preview', false)
  );
  const [adultSectionUnlocked, setAdultSectionUnlocked] = useState<boolean>(() =>
    loadStorage('kp_adult_unlocked', false)
  );
  const [adultPinEnabled, setAdultPinEnabled] = useState<boolean>(() =>
    loadStorage('kp_adult_pin_on', false)
  );
  const [adultPinHash, setAdultPinHash] = useState<string>(() =>
    loadStorage('kp_adult_pin_hash', DEFAULT_ADULT_PIN_HASH)
  );
  const [pinModalMode, setPinModalMode] = useState<'verify' | 'set' | null>(null);
  const [brightnessPct, setBrightnessPct] = useState<number>(() =>
    Math.max(20, Math.min(100, loadStorage('kp_brightness', 100)))
  );
  const [sleepAction, setSleepAction] = useState<'pause' | 'poweroff'>(() =>
    loadStorage('kp_sleep_action', 'pause')
  );
  const [sleepRemainingMin, setSleepRemainingMin] = useState<number>(0);
  const [autoDucking, setAutoDucking] = useState<boolean>(() =>
    loadStorage('kp_auto_ducking', true)
  );
  const [screenOffActive, setScreenOffActive] = useState<boolean>(false);
  const [watchHistory, setWatchHistory] = useState<Record<string, { sec: number; dur: number }>>(() =>
    loadStorage('kp_watch_history', {})
  );
  const [savedPlaylists, setSavedPlaylists] = useState<SavedM3uPlaylist[]>(() =>
    loadStorage('kp_saved_playlists', [])
  );
  const [playlistsModalOpen, setPlaylistsModalOpen] = useState<boolean>(false);
  const [radioSearchQuery, setRadioSearchQuery] = useState<string>('');
  const [gameAudioDucked, setGameAudioDucked] = useState<boolean>(false);
  const [gamerMode, setGamerMode] = useState<GamerModeSettings>(() => loadGamerModeSettings());
  const [bgAudioVolume, setBgAudioVolume] = useState<number>(() => loadGamerModeSettings().gameMixPct);
  const [holdLocked, setHoldLocked] = useState<boolean>(false);
  const holdChordRef = useRef<{ btn: 'L2' | 'R2'; at: number } | null>(null);
  useEffect(() => {
    saveGamerModeSettings(gamerMode);
  }, [gamerMode]);
  const [connectivity, setConnectivity] = useState<ConnectivitySettings>(() => loadConnectivitySettings());
  useEffect(() => {
    saveConnectivitySettings(connectivity);
  }, [connectivity]);
  // Interactive Mini-Player Preview Demo state (L3 + R3)
  const [trainerDemoActive, setTrainerDemoActive] = useState<boolean>(false);
  const [trainerDemoOpen, setTrainerDemoOpen] = useState<boolean>(true);
  const [trainerDemoRow, setTrainerDemoRow] = useState<number>(0);
  const [trainerDemoFallbackIdx, setTrainerDemoFallbackIdx] = useState<number>(0);
  const [trainerDemoFallbackPlaying, setTrainerDemoFallbackPlaying] = useState<boolean>(true);
  const [trainerDemoL3Armed, setTrainerDemoL3Armed] = useState<boolean>(false);
  const trainerDemoL3TimerRef = useRef<number | null>(null);
  useEffect(() => {
    try {
      localStorage.setItem('kp_bg_audio_preview', JSON.stringify(bgAudioPreview));
    } catch {
      // Ignore storage quota errors
    }
  }, [bgAudioPreview]);
  useEffect(() => {
    try {
      localStorage.setItem('kp_adult_unlocked', JSON.stringify(adultSectionUnlocked));
      localStorage.setItem('kp_adult_pin_on', JSON.stringify(adultPinEnabled));
      localStorage.setItem('kp_adult_pin_hash', JSON.stringify(adultPinHash));
      localStorage.setItem('kp_brightness', JSON.stringify(brightnessPct));
      localStorage.setItem('kp_sleep_action', JSON.stringify(sleepAction));
      localStorage.setItem('kp_auto_ducking', JSON.stringify(autoDucking));
      localStorage.setItem('kp_watch_history', JSON.stringify(watchHistory));
      localStorage.setItem('kp_saved_playlists', JSON.stringify(savedPlaylists));
    } catch {
      // Ignore storage quota errors
    }
  }, [
    adultSectionUnlocked,
    adultPinEnabled,
    adultPinHash,
    brightnessPct,
    sleepAction,
    autoDucking,
    watchHistory,
    savedPlaylists,
  ]);
  const [screensaverActive, setScreensaverActive] = useState<boolean>(false);
  const lastActivityRef = useRef<number>(Date.now());
  const [weatherMoodSeed] = useState<number>(() => Math.floor(Math.random() * 100000));
  const [lastSeenVersion, setLastSeenVersion] = useState<string>(() =>
    loadStorage<string>('kp_last_seen_version', '')
  );
  const lastSeenVersionRef = useRef<string>(lastSeenVersion);
  useEffect(() => {
    lastSeenVersionRef.current = lastSeenVersion;
  }, [lastSeenVersion]);
  const [tutorialDone, setTutorialDone] = useState<boolean>(() =>
    loadStorage('kp_tutorial_done_v206', false)
  );
  const [tutorialFromOptions, setTutorialFromOptions] = useState<boolean>(false);
  const tutorialDoneRef = useRef<boolean>(tutorialDone);
  useEffect(() => {
    tutorialDoneRef.current = tutorialDone;
  }, [tutorialDone]);
  useEffect(() => {
    try {
      localStorage.setItem('kp_ss_timeout_v207', JSON.stringify(screensaverTimeoutSec));
      localStorage.setItem('kp_ss_viz', JSON.stringify(screensaverVizStyle));
      localStorage.setItem('kp_ss_clock', JSON.stringify(screensaverShowClock));
      localStorage.setItem('kp_ss_lyrics', JSON.stringify(screensaverShowLyrics));
    } catch {
      // Ignore storage quota errors
    }
  }, [screensaverTimeoutSec, screensaverVizStyle, screensaverShowClock, screensaverShowLyrics]);
  const [libSearchQuery, setLibSearchQuery] = useState<string>('');
  const [showDeck, setShowDeck] = useState<boolean>(() =>
    typeof window !== 'undefined' ? window.innerWidth >= 820 : true
  );
  const [r36sDisplayMode, setR36sDisplayMode] = useState<R36SDisplayMode>(() => {
    const saved = loadStorage<string>('kp_r36s_display', 'auto');
    return saved === 'r36s' || saved === 'square' || saved === 'wide' ? saved : 'auto';
  });
  const [androidDisplayMode, setAndroidDisplayMode] = useState<AndroidDisplayMode>(() => {
    const saved = loadStorage<string>('kp_android_display', 'auto');
    return saved === 'phone' || saved === 'landscape' || saved === 'tablet' ? saved : 'auto';
  });
  const [editionView, setEditionView] = useState<'r36s' | 'android' | 'split'>('r36s');
  const [showR36sModal, setShowR36sModal] = useState<boolean>(false);
  const [showAndroidModal, setShowAndroidModal] = useState<boolean>(false);
  const [showSitePreview, setShowSitePreview] = useState<boolean>(false);
  const [r36sInfo, setR36sInfo] = useState<{
    ready: boolean;
    version: string;
    filename: string;
    sizeBytes: number;
    sha256: string;
    arch: string;
  } | null>(null);

  useEffect(() => {
    fetch('/api/r36s/info')
      .then((r) => (r.ok ? r.json() : null))
      .then((data) => {
        if (data?.ready) setR36sInfo(data);
      })
      .catch(() => {});
  }, []);

  const effectiveThemeIndex = DEFAULT_THEME_INDEX;
  const theme = KP_THEMES[effectiveThemeIndex];

  // Screen navigation — always starts on animated boot splash screen every time player turns on
  const [screen, setScreen] = useState<ScreenMode>('boot');
  const screenSurface = useRef<HTMLDivElement>(null);
  const screenTrail = useRef<ScreenMode[]>([]);
  useEffect(() => {
    const trail = screenTrail.current;
    if (trail.at(-1) === screen) return;
    const backTo = trail.lastIndexOf(screen);
    if (backTo >= 0) trail.splice(backTo + 1);
    else trail.push(screen);
    if ((trail.length < 2 && backTo < 0) || matchMedia('(prefers-reduced-motion: reduce)').matches) return;
    const movement = screenSurface.current?.animate(
      [{ translate: backTo >= 0 ? '0 -22px' : '0 22px', opacity: .72 }, { translate: '0 0', opacity: 1 }],
      { duration: 150, easing: 'cubic-bezier(.2,.75,.25,1)' },
    );
    return () => movement?.cancel();
  }, [screen]);
  const [prevScreen, setPrevScreen] = useState<ScreenMode>('home');
  const [swapAb, setSwapAb] = useState<boolean>(() => {
    try {
      return localStorage.getItem('kp_swap_ab') === '1';
    } catch {
      return false;
    }
  });
  const [wifiReturn, setWifiReturn] = useState<'home' | 'options'>('options');
  const [podcastReturn, setPodcastReturn] = useState<'home' | 'radio'>('home');
  const [termsPage, setTermsPage] = useState(0);
  const [termsReturn, setTermsReturn] = useState<ScreenMode>('welcome');
  const [streamNoticeAccepted, setStreamNoticeAccepted] = useState<boolean>(() => {
    try {
      return sessionStorage.getItem('kp_stream_notice_ok') === '1';
    } catch {
      return false;
    }
  });
  const [pendingStreamTarget, setPendingStreamTarget] = useState<
    'radio' | 'iptv' | 'adult18' | 'miniplayer_install' | 'miniplayer_uninstall' | 'miniplayer_demo'
  >('iptv');
  const [noticeReturn, setNoticeReturn] = useState<ScreenMode>('home');
  const [dashFocus, setDashFocus] = useState(0);
  const chatRef = useRef<ChatControls>(null);
  const [chatFocus, setChatFocus] = useState(false);

  // Boot splash animation & upfront preload state
  const [bootRunId, setBootRunId] = useState(0);
  const [bootProgress, setBootProgress] = useState(6);
  const [bootStep, setBootStep] = useState('Iniciando K PLAYER');
  const [bootFading, setBootFading] = useState(false);
  const [bootStatus, setBootStatus] = useState<BootPreloadStatus>({
    libraryReady: false,
    radioReady: false,
    iptvReady: false,
    footballReady: false,
    mediaCount: 0,
    radioCount: 0,
    iptvCount: 0,
    matchCount: 0,
  });
  const [preloadedMatches, setPreloadedMatches] = useState<FootballMatch[]>([]);
  const radioCacheRef = useRef<Map<number, RadioStation[]>>(new Map());

  // Header location & toast notification
  const [locationLabel, setLocationLabel] = useState('Mídias locais');
  const [toast, setToast] = useState<string | null>(null);
  const toastTimer = useRef<number | null>(null);

  const notify = useCallback((msg: string) => {
    setToast(msg);
    if (toastTimer.current) window.clearTimeout(toastTimer.current);
    toastTimer.current = window.setTimeout(() => setToast(null), 2600);
  }, []);

  // Media Library
  const [tracks, setTracks] = useState<MediaTrack[]>(() => createInitialDemoTracks());
  const [libFilter, setLibFilter] = useState<0 | 1 | 2>(0); // 0=All, 1=Audio, 2=Video
  const [libLocationsView, setLibLocationsView] = useState(false);
  const [libFavoritesOnly, setLibFavoritesOnly] = useState(false);
  const [libSelected, setLibSelected] = useState(0);
  const [libLocationSelected, setLibLocationSelected] = useState(0);

  // Active Playback (Audio / Radio / Video)
  const audioRef = useRef<HTMLAudioElement | null>(null);
  const videoRef = useRef<HTMLVideoElement | null>(null);
  const videoScreenRef = useRef<VideoScreenHandle | null>(null);
  const fileInputRef = useRef<HTMLInputElement | null>(null);
  const placarRef = useRef<PlacarDaBolaHandle | null>(null);
  const newsRef = useRef<NewsScreenHandle | null>(null);
  const smartHomeRef = useRef<SmartHomeHandle | null>(null);
  const fileManagerRef = useRef<FileManagerScreenHandle | null>(null);
  const iptvRef = useRef<IptvScreenHandle | null>(null);
  const optionsRef = useRef<OptionsMenuHandle | null>(null);
  const weatherRef = useRef<WeatherScreenHandle | null>(null);
  const podcastRef = useRef<PodcastScreenHandle | null>(null);
  const youtubeRef = useRef<YouTubeScreenHandle | null>(null);
  const aiRef = useRef<AiConsoleScreenHandle | null>(null);
  const openPodcastPlayerOnMountRef = useRef(false);

  useEffect(() => {
    if (screen === 'podcast' && openPodcastPlayerOnMountRef.current) {
      openPodcastPlayerOnMountRef.current = false;
      podcastRef.current?.openPlayer();
    }
  }, [screen]);

  const [activeTrack, setActiveTrack] = useState<MediaTrack | null>(() => tracks[0] ?? null);
  const [activeRadio, setActiveRadio] = useState<RadioStation | null>(null);
  const [activeVideoSrc, setActiveVideoSrc] = useState<string>('');
  const [activeVideoFallbacks, setActiveVideoFallbacks] = useState<string[]>([]);
  const [activeVideoTitle, setActiveVideoTitle] = useState<string>('');
  const [activeVideoLive, setActiveVideoLive] = useState<boolean>(false);
  const [activeVideoKind, setActiveVideoKind] = useState<'video' | 'iptv'>('video');
  const [activeVideoSection, setActiveVideoSection] = useState<string | undefined>(undefined);
  const [isPlaying, setIsPlaying] = useState(false);
  const [isPaused, setIsPaused] = useState(true);
  const [currentMs, setCurrentMs] = useState(0);
  const [durationMs, setDurationMs] = useState<number>(() => tracks[0]?.durationMs ?? 0);
  const [playbackRate, setPlaybackRate] = useState(1.0);
  const [videoFit, setVideoFit] = useState<VideoFit>(0);
  const [showVideoOsd, setShowVideoOsd] = useState(true);
  const [sleepIdx, setSleepIdx] = useState(0);
  const [eqIdx, setEqIdx] = useState(0);
  const [audioLab, setAudioLab] = useState<AudioLabSettings>(() => loadAudioLabSettings());
  const [bookmarks, setBookmarks] = useState<TrackBookmark[]>(() => loadTrackBookmarks());
  const [listeningStats, setListeningStats] = useState<ListeningStats>(() => loadListeningStats());
  const [abLoop, setAbLoop] = useState<{ trackId: string | null; aMs: number | null; bMs: number | null }>({
    trackId: null,
    aMs: null,
    bMs: null,
  });
  const [sleepEndPending, setSleepEndPending] = useState(false);
  const sleepFadeFactorRef = useRef<number>(1.0);
  const crossfadeGainRef = useRef<number>(1.0);
  const lastStatTickRef = useRef<number>(0);
  const lastStatSaveRef = useRef<number>(0);
  const [ytMusicQueue, setYtMusicQueue] = useState<MediaTrack[]>([]);
  const ytAudioEndedRef = useRef<() => void>(() => {});
  const activeYtAudioId = useMemo(() => {
    if (activeTrack?.kind !== 'audio' || !activeTrack.url?.startsWith('youtube://')) return null;
    const id = activeTrack.url.slice('youtube://'.length).trim();
    return /^[A-Za-z0-9_-]{11}$/.test(id) ? id : null;
  }, [activeTrack]);
  const ytSbSegsRef = useRef<YtSkipSegment[]>([]);
  const ytSbLastSkipRef = useRef<number>(-1);
  const ytResumedForRef = useRef<string | null>(null);
  const ytNextPosSaveRef = useRef<number>(0);
  const ytAudioPlayer = useYouTubePlayer({
    videoId: activeYtAudioId,
    volume: gameAudioDucked ? Math.max(10, Math.min(100, bgAudioVolume)) : 100,
    onEnded: () => ytAudioEndedRef.current(),
    onError: () => notify(tr('Não foi possível reproduzir esta faixa do YouTube.', language)),
  });
  useEffect(() => {
    ytSbSegsRef.current = [];
    ytSbLastSkipRef.current = -1;
    ytResumedForRef.current = null;
    ytNextPosSaveRef.current = Date.now() + 8000;
    if (!activeYtAudioId) return;
    const prefs = loadYtPrefs();
    if (!prefs.sponsorblock) return;
    const controller = new AbortController();
    fetchYtSponsorBlock(activeYtAudioId, prefs.sbCategories, controller.signal)
      .then((segs) => {
        if (!controller.signal.aborted) ytSbSegsRef.current = segs;
      })
      .catch(() => {});
    return () => controller.abort();
  }, [activeYtAudioId]);
  useEffect(() => {
    if (!activeYtAudioId) return;
    const posMs = Math.max(0, ytAudioPlayer.currentSec * 1000);
    const durMs = Math.max(0, ytAudioPlayer.durationSec * 1000);
    setCurrentMs(posMs);
    if (durMs > 0) {
      setDurationMs(durMs);
    }
    const prefs = loadYtPrefs();
    if (prefs.resumeEnabled && ytAudioPlayer.isPlaying && ytResumedForRef.current !== activeYtAudioId) {
      ytResumedForRef.current = activeYtAudioId;
      const savedMs = getYtResumeMs(activeYtAudioId);
      if (savedMs >= 5000 && (durMs <= 0 || savedMs < durMs * 0.95) && posMs < 3000) {
        ytAudioPlayer.seekTo(savedMs / 1000);
        return;
      }
    }
    if (prefs.sponsorblock && ytAudioPlayer.isPlaying && ytSbSegsRef.current.length > 0) {
      if (ytSbLastSkipRef.current < 0 || Math.abs(posMs - ytSbLastSkipRef.current) > 1500) {
        const hit = ytSbSegsRef.current.find((s) => posMs >= s.startMs && posMs < s.endMs - 500);
        if (hit) {
          ytSbLastSkipRef.current = hit.endMs;
          ytAudioPlayer.seekTo(hit.endMs / 1000);
          notify(tr('SponsorBlock: trecho pulado', language));
        }
      }
    }
    if (ytAudioPlayer.isPlaying && Date.now() >= ytNextPosSaveRef.current) {
      saveYtResumePosition(activeYtAudioId, posMs, durMs);
      ytNextPosSaveRef.current = Date.now() + 10000;
    }
  }, [activeYtAudioId, ytAudioPlayer.currentSec, ytAudioPlayer.durationSec, ytAudioPlayer.isPlaying, ytAudioPlayer.seekTo, notify, language]);
  useEffect(() => {
    if (!activeYtAudioId) return;
    if (ytAudioPlayer.isPlaying) {
      setIsPlaying(true);
      setIsPaused(false);
    } else if (!ytAudioPlayer.isBuffering && ytAudioPlayer.currentSec > 0.3) {
      setIsPaused(true);
    }
  }, [activeYtAudioId, ytAudioPlayer.isPlaying, ytAudioPlayer.isBuffering, ytAudioPlayer.currentSec]);

  // Music Screen Panel: 0=Lyrics, 1=Queue, 2=Folder
  const [audioPanel, setAudioPanel] = useState<0 | 1 | 2>(0);
  const [queueCursor, setQueueCursor] = useState(0);

  // Radio State
  const [radioCategory, setRadioCategory] = useState(0);
  const [radioStations, setRadioStations] = useState<RadioStation[]>([]);
  const [userRadios, setUserRadios] = useState<RadioStation[]>([]);
  const [radioSelected, setRadioSelected] = useState(0);
  const [radioLoading, setRadioLoading] = useState(false);
  const [radioError, setRadioError] = useState<string | null>(null);

  // Adaptive viewport measurement for R36S & Android (Auto fills device viewport; fixed presets scale cleanly)
  const stageRef = useRef<HTMLDivElement | null>(null);
  const [stageSize, setStageSize] = useState<{ w: number; h: number }>({ w: 960, h: 600 });
  const [scale, setScale] = useState(1);
  const [androidScale, setAndroidScale] = useState(1);

  const activePreset = useMemo(
    () => R36S_DISPLAY_MODES.find((m) => m.id === r36sDisplayMode) ?? R36S_DISPLAY_MODES[0],
    [r36sDisplayMode]
  );

  const activeAndroidPreset = useMemo(
    () => ANDROID_DISPLAY_MODES.find((m) => m.id === androidDisplayMode) ?? ANDROID_DISPLAY_MODES[0],
    [androidDisplayMode]
  );

  useEffect(() => {
    const updateViewport = () => {
      const el = stageRef.current;
      if (!el) return;
      const splitAllowance = editionView === 'split' ? 404 : 0;
      const availW = Math.max(280, Math.floor(el.clientWidth - 16 - splitAllowance));
      const availH = Math.max(260, Math.floor(el.clientHeight - 16));
      setStageSize({ w: availW, h: availH });

      const targetW = activePreset.width ?? 640;
      const targetH = activePreset.height ?? 480;
      const s = Math.max(0.35, Math.min(availW / targetW, availH / targetH, 1.6));
      setScale(s);

      const androidAvailW = Math.max(280, Math.floor(el.clientWidth - 20));
      const androidAvailH = Math.max(260, Math.floor(el.clientHeight - 20));
      const aW = activeAndroidPreset.width ?? 390;
      const aH = activeAndroidPreset.height ?? 780;
      const aScale = Math.max(0.35, Math.min(androidAvailW / aW, androidAvailH / aH, 1.35));
      setAndroidScale(aScale);
    };
    updateViewport();
    const ro = new ResizeObserver(updateViewport);
    if (stageRef.current) ro.observe(stageRef.current);
    window.addEventListener('resize', updateViewport);
    return () => {
      ro.disconnect();
      window.removeEventListener('resize', updateViewport);
    };
  }, [showDeck, editionView, activePreset, activeAndroidPreset]);

  // Persist settings
  useEffect(() => {
    try {
      localStorage.setItem('kp_lang', JSON.stringify(language));
      localStorage.setItem('kp_onboarded', JSON.stringify(onboarded));
      localStorage.setItem('kp_theme', JSON.stringify(effectiveThemeIndex));
      localStorage.setItem('kp_repeat', JSON.stringify(repeatMode));
      localStorage.setItem('kp_shuffle', JSON.stringify(shuffle));
      localStorage.setItem('kp_ip_loc', JSON.stringify(weatherMode === 'ip'));
      localStorage.setItem('kp_weather_mode', JSON.stringify(weatherMode));
      localStorage.setItem('kp_weather_loc', JSON.stringify(weatherLocation));
      localStorage.setItem('kp_fav_tracks', JSON.stringify(favoriteTrackIds));
      localStorage.setItem('kp_fav_radios', JSON.stringify(favoriteRadios));
      localStorage.setItem('kp_history', JSON.stringify(playbackHistory));
      localStorage.setItem('kp_r36s_display', JSON.stringify(r36sDisplayMode));
      localStorage.setItem('kp_android_display', JSON.stringify(androidDisplayMode));
      localStorage.setItem('kp_home_layout_inverted', JSON.stringify(homeLayoutInverted));
      localStorage.setItem('kp_tutorial_done_v206', JSON.stringify(tutorialDone));
    } catch {
      // Ignore storage quota errors
    }
  }, [
    language,
    onboarded,
    effectiveThemeIndex,

    repeatMode,
    shuffle,
    weatherMode,
    weatherLocation,
    favoriteTrackIds,
    favoriteRadios,
    playbackHistory,
    r36sDisplayMode,
    androidDisplayMode,
    homeLayoutInverted,
    tutorialDone,
  ]);

  const recordHistory = useCallback(
    (kind: PlaybackHistoryEntry['kind'], title: string, subtitle?: string) => {
      if (!title.trim()) return;
      setPlaybackHistory((prev) => {
        const filtered = prev.filter((item) => !(item.kind === kind && item.title === title));
        return [{ kind, title, subtitle, playedAt: Date.now() }, ...filtered].slice(0, 40);
      });
    },
    []
  );

  const checkForUpdates = useCallback(
    async (force = false) => {
      setUpdateChecking(true);
      setUpdateProgress(22);
      setUpdateStage('Verificando atualizações...');
      setUpdateDetail('Consultando pasta updates/ no GitHub');
      const pulseTimer = window.setInterval(() => {
        setUpdateProgress((p) => (p < 82 ? p + 12 : p));
      }, 180);
      try {
        const r = await fetch(`/api/update/check${force ? '?refresh=1' : ''}`);
        if (!r.ok) {
          setUpdateProgress(0);
          setUpdateStage('Falha na verificação');
          setUpdateDetail('Não foi possível consultar o canal agora.');
          return;
        }
        const data = (await r.json()) as AppUpdateStatus;
        setUpdateStatus(data);
        setUpdateProgress(100);
        if (data.updateAvailable) {
          setUpdateStage(`Nova versão v${data.latestVersion} pronta`);
          setUpdateDetail('Selecione Baixar e atualizar para instalar preservando dados.');
          if (force) {
            setUpdateMessage(`Nova versão v${data.latestVersion} disponível na pasta updates/!`);
            notify(`Nova versão v${data.latestVersion} disponível`);
          }
        } else {
          setUpdateStage('Verificação concluída');
          setUpdateDetail(
            `KPlayer v${data.currentVersion} em dia · Monitorando v${data.nextExpectedVersion}+`
          );
          if (force) {
            setUpdateMessage(
              `KPlayer v${data.currentVersion} atualizado. Monitorando v${data.nextExpectedVersion}+.`
            );
            notify(`KPlayer v${data.currentVersion} está em dia`);
          }
        }
      } catch {
        setUpdateProgress(0);
        setUpdateStage('Sem conexão com updates/');
        setUpdateDetail('Verifique sua conexão e tente novamente.');
        if (force) {
          setUpdateMessage('Não foi possível consultar a pasta updates/ agora.');
        }
      } finally {
        window.clearInterval(pulseTimer);
        setUpdateChecking(false);
      }
    },
    [notify]
  );

  const saveUpdateRepo = useCallback(
    async (repo: string): Promise<boolean> => {
      try {
        const r = await fetch('/api/update/repo', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ repository: repo }),
        });
        const d = (await r.json()) as { ok?: boolean; status?: AppUpdateStatus; error?: string };
        if (d.ok && d.status) {
          setUpdateStatus(d.status);
          setUpdateMessage(`Canal updates/ configurado para ${d.status.repository}`);
          notify('Canal de atualização salvo');
          return true;
        }
        setUpdateMessage(d.error || 'Formato inválido. Use usuario/repositorio');
        return false;
      } catch {
        setUpdateMessage('Falha ao salvar o repositório do GitHub.');
        return false;
      }
    },
    [notify]
  );

  const applyAppUpdate = useCallback(async (force = false) => {
    if (updateApplying) return;
    setUpdateApplying(true);
    setUpdateProgress(10);
    setUpdateStage(force ? 'Preparando reinstalação da mesma versão...' : 'Conectando ao canal updates/...');
    setUpdateDetail('Preparando download seguro (preservando dados e histórico)');
    setUpdateMessage(
      force
        ? 'Reinstalando a mesma versão a partir da pasta updates/ (preservando dados e histórico)...'
        : 'Baixando atualização da pasta updates/ (preservando dados e histórico)...'
    );

    const stepStages: Array<{ pct: number; stage: string; detail: string }> = [
      { pct: 28, stage: 'Baixando pacote R36S...', detail: 'Transferindo arquivos da pasta updates/' },
      { pct: 54, stage: 'Baixando pacote R36S...', detail: 'Verificando integridade dos blocos' },
      { pct: 76, stage: 'Validando checksum SHA-256...', detail: 'Garantindo autenticidade do pacote' },
      {
        pct: 90,
        stage: force ? 'Reinstalando arquivos do sistema...' : 'Aplicando atualização...',
        detail: 'Preservando favoritos, histórico, listas e clima',
      },
    ];
    let stepIdx = 0;
    const progressTimer = window.setInterval(() => {
      if (stepIdx < stepStages.length) {
        const s = stepStages[stepIdx++];
        setUpdateProgress(s.pct);
        setUpdateStage(s.stage);
        setUpdateDetail(s.detail);
      }
    }, 340);

    try {
      const r = await fetch('/api/update/apply', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ force }),
      });
      const d = (await r.json()) as {
        ok?: boolean;
        message?: string;
        targetVersion?: string;
        reinstalled?: boolean;
        restartRequired?: boolean;
      };
      window.clearInterval(progressTimer);
      if (d.ok) {
        setUpdateProgress(100);
        setUpdateStage(d.reinstalled ? 'Reinstalação concluída!' : 'Atualização concluída!');
        setUpdateDetail(
          `Versão v${d.targetVersion ?? updateStatus?.latestVersion ?? APP_VERSION} pronta · Reiniciando KPlayer...`
        );
        setUpdateMessage(
          d.message ||
            `Atualização v${d.targetVersion ?? updateStatus?.latestVersion ?? APP_VERSION} aplicada. Reiniciando...`
        );
        notify(
          d.reinstalled
            ? 'Reinstalação concluída! Reiniciando KPlayer...'
            : 'Atualização concluída! Reiniciando KPlayer...'
        );
        window.setTimeout(() => {
          setUpdateApplying(false);
          setUpdateMessage(null);
          setBootRunId((n) => n + 1);
        }, 1250);
        return;
      }
      setUpdateProgress(0);
      setUpdateStage('Falha ao atualizar');
      setUpdateDetail('Seus dados e histórico seguem intactos.');
      setUpdateMessage('Não foi possível aplicar a atualização agora.');
      setUpdateApplying(false);
    } catch {
      window.clearInterval(progressTimer);
      setUpdateProgress(0);
      setUpdateStage('Erro de conexão');
      setUpdateDetail('Seus dados e histórico seguem intactos.');
      setUpdateMessage('Erro de conexão ao aplicar atualização.');
      setUpdateApplying(false);
    }
  }, [updateApplying, updateStatus?.latestVersion, notify]);

  // Automatically check GitHub updates/ channel every time the app starts or restarts
  useEffect(() => {
    void checkForUpdates(false);
  }, [bootRunId, checkForUpdates]);

  // Open-Meteo Weather & Location Engine (IP auto-detect or manual city)
  const fetchWeatherForLocation = useCallback(
    async (loc: WeatherLocation, force = false) => {
      setWeatherLoading(true);
      setWeatherError(null);
      try {
        const params = new URLSearchParams({
          lat: String(loc.latitude),
          lon: String(loc.longitude),
          name: loc.name,
          region: loc.region ?? '',
          country: loc.country ?? '',
        });
        if (force) params.set('refresh', '1');
        const r = await fetch(`/api/weather?${params.toString()}`);
        if (!r.ok) throw new Error('weather_unavailable');
        const data = (await r.json()) as WeatherData;
        setWeatherData(data);
        const shortLoc = formatWeatherLocationShort(data.location);
        if (shortLoc) setLocationLabel(shortLoc);
      } catch {
        setWeatherError('Não foi possível carregar o clima da Open-Meteo agora.');
      } finally {
        setWeatherLoading(false);
      }
    },
    []
  );

  const enableIpWeather = useCallback(async () => {
    setWeatherLoading(true);
    setWeatherError(null);
    try {
      const r = await fetch('/api/location');
      const d = (await r.json()) as {
        ok?: boolean;
        location?: string;
        city?: string;
        region?: string;
        country?: string;
        latitude?: number;
        longitude?: number;
      };
      if (d.ok && d.city && typeof d.latitude === 'number' && typeof d.longitude === 'number') {
        const loc: WeatherLocation = {
          name: d.city,
          region: d.region || '',
          country: d.country || '',
          latitude: d.latitude,
          longitude: d.longitude,
        };
        setWeatherMode('ip');
        setWeatherLocation(loc);
        setLocationLabel(formatWeatherLocationShort(loc) || d.city);
        await fetchWeatherForLocation(loc, true);
        notify(`Clima ativado via IP: ${loc.name}`);
      } else {
        setWeatherError('Não foi possível detectar sua cidade pelo IP. Tente pesquisar manualmente.');
        setWeatherLoading(false);
      }
    } catch {
      setWeatherError('Erro ao detectar localização pelo IP. Tente pesquisar manualmente.');
      setWeatherLoading(false);
    }
  }, [fetchWeatherForLocation, notify]);

  const selectManualWeatherLocation = useCallback(
    async (loc: WeatherLocation) => {
      setWeatherMode('manual');
      setWeatherLocation(loc);
      setLocationLabel(formatWeatherLocationShort(loc) || loc.name);
      await fetchWeatherForLocation(loc, true);
      notify(`Clima definido: ${loc.name}`);
    },
    [fetchWeatherForLocation, notify]
  );

  const disableWeather = useCallback(() => {
    setWeatherMode('unset');
    setWeatherLocation(null);
    setWeatherData(null);
    setWeatherError(null);
    setLocationLabel(tr('Mídias locais', language));
    notify('Localização do clima removida');
  }, [language, notify]);

  const openWeatherScreen = useCallback(
    (setupMode: 'auto' | 'choose' | 'manual' = 'auto') => {
      setWeatherSetupView(setupMode);
      setScreen('weather');
      window.setTimeout(() => {
        if (setupMode === 'choose' || setupMode === 'manual') {
          weatherRef.current?.openSetup(setupMode);
        }
      }, 0);
    },
    []
  );

  // Sync weather automatically when configured via IP or manual city
  useEffect(() => {
    if (weatherMode === 'unset') {
      setLocationLabel(tr('Mídias locais', language));
      return;
    }
    if (weatherLocation) {
      setLocationLabel(formatWeatherLocationShort(weatherLocation) || weatherLocation.name);
      void fetchWeatherForLocation(weatherLocation, false);
      return;
    }
    if (weatherMode === 'ip') {
      void enableIpWeather();
    }
  }, [weatherMode, weatherLocation, language, fetchWeatherForLocation, enableIpWeather]);

  // Load user's actual .pls stations from ports/kplayer/radios_usuario/
  const fetchUserRadios = useCallback(async () => {
    try {
      const r = await fetch('/api/user-radios');
      const d = (await r.json()) as { stations?: RadioStation[] };
      const list = d.stations ?? [];
      setUserRadios(list);
      return list;
    } catch {
      setUserRadios([]);
      return [] as RadioStation[];
    }
  }, []);

  // Animated boot startup sequence: preloads library, radios, IPTV & Placar da Bola upfront
  // so entering screens inside KPlayer is instant with zero loading screen.
  const tracksCountRef = useRef(tracks.length);
  tracksCountRef.current = tracks.length;
  const onboardedRef = useRef(onboarded);
  onboardedRef.current = onboarded;

  useEffect(() => {
    let cancelled = false;
    setScreen('boot');
    setBootFading(false);
    setBootProgress(8);
    setBootStep('Iniciando K PLAYER');
    setBootStatus({
      libraryReady: false,
      radioReady: false,
      iptvReady: false,
      footballReady: false,
      mediaCount: 0,
      radioCount: 0,
      iptvCount: 0,
      matchCount: 0,
    });

    const sleep = (ms: number) => new Promise((resolve) => window.setTimeout(resolve, ms));

    const runBoot = async () => {
      const startTs = performance.now();

      // Phase 1: Library indexing ready
      await sleep(320);
      if (cancelled) return;
      setBootStep('Carregando biblioteca de mídias');
      setBootProgress(32);
      setBootStatus((prev) => ({
        ...prev,
        libraryReady: true,
        mediaCount: tracksCountRef.current,
      }));

      // Phase 2: Preload Radio, IPTV & Placar da Bola in parallel during boot animation
      await sleep(220);
      if (cancelled) return;
      setBootStep('Preparando rádios, IPTV e Placar da Bola');
      setBootProgress(52);

      const bootRegion = getRegionForLanguage(language);
      const radioTask = Promise.all([
        fetchUserRadios(),
        fetch(`/api/radio?category=0&country=${bootRegion.radioCountryCode}`)
          .then((r) => (r.ok ? r.json() : { stations: [] }))
          .then((d: { stations?: RadioStation[] }) => d.stations ?? [])
          .catch(() => [] as RadioStation[]),
      ]).then(([uList, brList]) => {
        if (cancelled) return;
        radioCacheRef.current.set(0, brList);
        setRadioStations(brList);
        setBootStatus((prev) => ({
          ...prev,
          radioReady: true,
          radioCount: brList.length + uList.length,
        }));
        setBootProgress((p) => Math.max(p, 68));
      });

      const iptvTask = fetch(`/api/iptv/categories?source=canais&lang=${bootRegion.apiLang}`)
        .then((r) => (r.ok ? r.json() : { totalCount: 0 }))
        .then((d: { totalCount?: number }) => Number(d.totalCount ?? 0))
        .catch(() => 0)
        .then((count) => {
          if (cancelled) return;
          setBootStatus((prev) => ({
            ...prev,
            iptvReady: true,
            iptvCount: count,
          }));
          setBootProgress((p) => Math.max(p, 82));
        });

      const footballTask = fetch('/api/football')
        .then((r) => (r.ok ? r.json() : { matches: [] }))
        .then((d: { matches?: FootballMatch[] }) => d.matches ?? [])
        .catch(() => [] as FootballMatch[])
        .then((list) => {
          if (cancelled) return;
          setPreloadedMatches(list);
          setBootStatus((prev) => ({
            ...prev,
            footballReady: true,
            matchCount: list.length,
          }));
          setBootProgress((p) => Math.max(p, 92));
        });

      // Wait for preloads (capped at 3.2s so boot never stalls offline)
      await Promise.race([Promise.all([radioTask, iptvTask, footballTask]), sleep(3200)]);
      if (cancelled) return;

      // Ensure smooth minimum ~1.9s animation so transitions feel fluid
      const elapsed = performance.now() - startTs;
      if (elapsed < 1850) {
        await sleep(1850 - elapsed);
      }
      if (cancelled) return;

      setBootStatus((prev) => ({
        ...prev,
        libraryReady: true,
        radioReady: true,
        iptvReady: true,
        footballReady: true,
      }));
      setBootStep('Tudo pronto!');
      setBootProgress(100);
      await sleep(360);
      if (cancelled) return;

      setBootFading(true);
      await sleep(280);
      if (cancelled) return;

      setScreen(
        !onboardedRef.current
          ? 'welcome'
          : !tutorialDoneRef.current
          ? 'tutorial'
          : lastSeenVersionRef.current !== APP_VERSION
          ? 'changelog'
          : 'home'
      );
      setBootFading(false);
    };

    runBoot();
    return () => {
      cancelled = true;
    };
  }, [bootRunId, fetchUserRadios]);

  // Web Audio Equalizer + Loudness Normalizer (ReplayGain-style compressor) chain
  const eqNodesRef = useRef<{
    ctx: AudioContext;
    low: BiquadFilterNode;
    mid: BiquadFilterNode;
    high: BiquadFilterNode;
    comp: DynamicsCompressorNode;
    makeup: GainNode;
  } | null>(null);

  const ensureAudioEq = useCallback(() => {
    const audio = audioRef.current;
    if (!audio || eqNodesRef.current) return;
    try {
      const AudioCtx = window.AudioContext || (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
      const ctx = new AudioCtx();
      const src = ctx.createMediaElementSource(audio);
      const low = ctx.createBiquadFilter();
      low.type = 'lowshelf';
      low.frequency.value = 120;
      const mid = ctx.createBiquadFilter();
      mid.type = 'peaking';
      mid.frequency.value = 1000;
      const high = ctx.createBiquadFilter();
      high.type = 'highshelf';
      high.frequency.value = 6000;
      const comp = ctx.createDynamicsCompressor();
      comp.threshold.value = -20;
      comp.knee.value = 18;
      comp.ratio.value = 1;
      comp.attack.value = 0.008;
      comp.release.value = 0.22;
      const makeup = ctx.createGain();
      makeup.gain.value = 1.0;
      src.connect(low);
      low.connect(mid);
      mid.connect(high);
      high.connect(comp);
      comp.connect(makeup);
      makeup.connect(ctx.destination);
      eqNodesRef.current = { ctx, low, mid, high, comp, makeup };
    } catch {
      // Fallback without Web Audio EQ
    }
  }, []);

  useEffect(() => {
    const preset = EQ_PRESETS[eqIdx] ?? EQ_PRESETS[0];
    if (eqNodesRef.current) {
      eqNodesRef.current.low.gain.value = preset.low;
      eqNodesRef.current.mid.gain.value = preset.mid;
      eqNodesRef.current.high.gain.value = preset.high;
    }
  }, [eqIdx]);

  useEffect(() => {
    saveAudioLabSettings(audioLab);
    if (eqNodesRef.current) {
      const { comp, makeup } = eqNodesRef.current;
      if (audioLab.loudnessNorm) {
        comp.threshold.value = -22;
        comp.ratio.value = 4.5;
        makeup.gain.value = 1.28;
      } else {
        comp.threshold.value = 0;
        comp.ratio.value = 1;
        makeup.gain.value = 1.0;
      }
    }
  }, [audioLab]);

  useEffect(() => {
    saveTrackBookmarks(bookmarks);
  }, [bookmarks]);

  const applyEffectiveAudioVolume = useCallback(() => {
    if (!audioRef.current) return;
    const base = gameAudioDucked ? Math.max(0.1, Math.min(1, bgAudioVolume / 100)) : 1.0;
    const combined = base * sleepFadeFactorRef.current * crossfadeGainRef.current;
    audioRef.current.volume = Math.max(0, Math.min(1, combined));
  }, [gameAudioDucked, bgAudioVolume]);

  const finishSleepTimer = useCallback(() => {
    audioRef.current?.pause();
    videoRef.current?.pause();
    setIsPlaying(false);
    setIsPaused(true);
    setSleepIdx(0);
    setSleepRemainingMin(0);
    setSleepEndPending(false);
    sleepFadeFactorRef.current = 1.0;
    if (audioRef.current) audioRef.current.volume = gameAudioDucked ? Math.max(0.1, Math.min(1, bgAudioVolume / 100)) : 1.0;
    if (sleepAction === 'poweroff') {
      setScreenOffActive(true);
      notify('Timer de sono: console colocado em repouso');
    } else {
      notify(`${tr('Timer de sono', language)}: reprodução pausada`);
    }
  }, [sleepAction, language, notify, gameAudioDucked, bgAudioVolume]);

  // Smart sleep timer with live countdown, 30s gradual fade-out, and optional end-of-track stop
  useEffect(() => {
    const mins = SLEEP_OPTIONS[sleepIdx];
    if (!mins) {
      setSleepRemainingMin(0);
      setSleepEndPending(false);
      sleepFadeFactorRef.current = 1.0;
      applyEffectiveAudioVolume();
      return;
    }
    const deadline = Date.now() + mins * 60_000;
    setSleepRemainingMin(mins);
    setSleepEndPending(false);
    sleepFadeFactorRef.current = 1.0;
    const tick = window.setInterval(() => {
      const msLeft = deadline - Date.now();
      const rem = Math.max(0, Math.ceil(msLeft / 60_000));
      setSleepRemainingMin(rem);
      if (audioLab.sleepFadeOut && msLeft <= 30_000 && msLeft > 0) {
        sleepFadeFactorRef.current = Math.max(0.05, msLeft / 30_000);
        applyEffectiveAudioVolume();
      } else if (msLeft > 30_000 && sleepFadeFactorRef.current !== 1.0) {
        sleepFadeFactorRef.current = 1.0;
        applyEffectiveAudioVolume();
      }
      if (msLeft <= 0) {
        window.clearInterval(tick);
        if (audioLab.sleepEndOfTrack && isPlaying && activeTrack?.kind === 'audio' && !activeRadio) {
          setSleepEndPending(true);
          notify('Timer de sono: vai pausar ao final desta faixa');
        } else {
          finishSleepTimer();
        }
      }
    }, 1000);
    return () => {
      window.clearInterval(tick);
    };
  }, [sleepIdx, audioLab.sleepFadeOut, audioLab.sleepEndOfTrack, applyEffectiveAudioVolume, finishSleepTimer, isPlaying, activeTrack?.kind, activeRadio, notify]);

  // Accumulate listening stats while audio is playing (Retrospectiva K Player)
  useEffect(() => {
    if (!isPlaying || !activeTrack || activeTrack.kind !== 'audio' || activeRadio) {
      lastStatTickRef.current = 0;
      return;
    }
    lastStatTickRef.current = Date.now();
    const id = window.setInterval(() => {
      const now = Date.now();
      const delta = Math.min(10, Math.max(0, (now - (lastStatTickRef.current || now)) / 1000));
      lastStatTickRef.current = now;
      if (delta <= 0) return;
      setListeningStats((prev) => {
        const next = recordTrackListeningSeconds(prev, activeTrack, delta);
        if (now - lastStatSaveRef.current > 10_000) {
          lastStatSaveRef.current = now;
          saveListeningStats(next);
        }
        return next;
      });
    }, 2000);
    return () => {
      window.clearInterval(id);
    };
  }, [isPlaying, activeTrack, activeRadio]);

  const stepBrightness = useCallback((delta: number) => {
    setBrightnessPct((prev) => Math.max(20, Math.min(100, prev + delta)));
  }, []);

  const reportVideoProgress = useCallback((key: string, sec: number, dur: number) => {
    if (!key || !Number.isFinite(dur) || dur <= 10) return;
    setWatchHistory((prev) => {
      const next = { ...prev };
      if (sec / dur >= 0.94 || sec < 5) {
        delete next[key];
      } else {
        next[key] = { sec: Math.floor(sec), dur: Math.floor(dur) };
      }
      return next;
    });
  }, []);
  const reportActiveVideoProgress = useCallback((sec: number, dur: number) => {
    reportVideoProgress(activeVideoTitle, sec, dur);
  }, [activeVideoTitle, reportVideoProgress]);

  const removeQueueTrack = useCallback(
    (trackId: string) => {
      setTracks((prev) => prev.filter((t) => t.id !== trackId));
      notify('Faixa removida da fila');
    },
    [notify]
  );

  const moveQueueTrack = useCallback((trackId: string, dir: -1 | 1) => {
    setTracks((prev) => {
      const audioIndices = prev
        .map((t, i) => (t.kind === 'audio' ? i : -1))
        .filter((i) => i >= 0);
      const pos = audioIndices.findIndex((idx) => prev[idx].id === trackId);
      const swapPos = pos + dir;
      if (pos < 0 || swapPos < 0 || swapPos >= audioIndices.length) return prev;
      const next = [...prev];
      const a = audioIndices[pos];
      const b = audioIndices[swapPos];
      [next[a], next[b]] = [next[b], next[a]];
      return next;
    });
  }, []);

  const playSoundTest = useCallback(() => {
    try {
      const AudioCtx = window.AudioContext || (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
      const ctx = new AudioCtx();
      [440, 554.37, 659.25].forEach((freq, i) => {
        const osc = ctx.createOscillator();
        const gain = ctx.createGain();
        osc.type = 'sine';
        osc.frequency.value = freq;
        gain.gain.setValueAtTime(0.08, ctx.currentTime + i * 0.09);
        gain.gain.exponentialRampToValueAtTime(0.001, ctx.currentTime + i * 0.09 + 0.35);
        osc.connect(gain);
        gain.connect(ctx.destination);
        osc.start(ctx.currentTime + i * 0.09);
        osc.stop(ctx.currentTime + i * 0.09 + 0.36);
      });
      notify('Teste de som reproduzido (A4 · C#5 · E5)');
    } catch {
      notify('Áudio indisponível no navegador');
    }
  }, [notify]);

  const exportSettingsBackup = useCallback(() => {
    const payload = {
      app: 'KPlayer',
      version: APP_VERSION,
      exportedAt: new Date().toISOString(),
      data: {
        language,
        themeIndex: effectiveThemeIndex,

        repeatMode,
        shuffle,
        brightnessPct,
        sleepAction,
        autoDucking,
        homeLayoutInverted,
        uiSfxEnabled,
        favoriteTrackIds,
        favoriteRadios,
        savedPlaylists,
        watchHistory,
        iptvFavs: loadStorage('kp_iptv_favs', {}),
        audioLab,
        bookmarks,
        listeningStats,
        gamerMode,
        connectivity,
      },
    };
    const blob = new Blob([JSON.stringify(payload, null, 2)], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `kplayer-backup-${APP_VERSION}.json`;
    a.click();
    URL.revokeObjectURL(url);
    notify('Backup completo exportado com sucesso');
  }, [
    language,
    effectiveThemeIndex,

    repeatMode,
    shuffle,
    brightnessPct,
    sleepAction,
    autoDucking,
    homeLayoutInverted,
    uiSfxEnabled,
    favoriteTrackIds,
    favoriteRadios,
    savedPlaylists,
    watchHistory,
    audioLab,
    bookmarks,
    listeningStats,
    gamerMode,
    connectivity,
    notify,
  ]);

  const importSettingsBackup = useCallback(
    async (file: File) => {
      try {
        const text = await file.text();
        const parsed = JSON.parse(text) as { app?: string; data?: Record<string, unknown> };
        if (parsed.app !== 'KPlayer' || !parsed.data || typeof parsed.data !== 'object') {
          notify('Arquivo de backup inválido');
          return;
        }
        const d = parsed.data;
        if (typeof d.themeIndex === 'number') {
          setThemeIndex(DEFAULT_THEME_INDEX);
        }
        if (d.language === 0 || d.language === 1 || d.language === 2) setLanguage(d.language);
        if (typeof d.brightnessPct === 'number') setBrightnessPct(Math.max(20, Math.min(100, d.brightnessPct)));
        if (d.sleepAction === 'pause' || d.sleepAction === 'poweroff') setSleepAction(d.sleepAction);
        if (typeof d.autoDucking === 'boolean') setAutoDucking(d.autoDucking);
        if (typeof d.homeLayoutInverted === 'boolean') setHomeLayoutInverted(d.homeLayoutInverted);
        if (Array.isArray(d.favoriteTrackIds)) setFavoriteTrackIds(d.favoriteTrackIds as string[]);
        if (Array.isArray(d.savedPlaylists)) setSavedPlaylists(d.savedPlaylists as SavedM3uPlaylist[]);
        if (d.watchHistory && typeof d.watchHistory === 'object') {
          setWatchHistory(d.watchHistory as Record<string, { sec: number; dur: number }>);
        }
        if (d.iptvFavs && typeof d.iptvFavs === 'object') {
          localStorage.setItem('kp_iptv_favs', JSON.stringify(d.iptvFavs));
        }
        if (d.audioLab && typeof d.audioLab === 'object') {
          setAudioLab((prev) => ({ ...prev, ...(d.audioLab as Partial<AudioLabSettings>) }));
        }
        if (Array.isArray(d.bookmarks)) {
          setBookmarks(d.bookmarks as TrackBookmark[]);
        }
        if (d.listeningStats && typeof d.listeningStats === 'object') {
          const st = d.listeningStats as ListeningStats;
          setListeningStats(st);
          saveListeningStats(st);
        }
        if (d.gamerMode && typeof d.gamerMode === 'object') {
          setGamerMode((prev) => ({ ...prev, ...(d.gamerMode as Partial<GamerModeSettings>) }));
        }
        if (d.connectivity && typeof d.connectivity === 'object') {
          setConnectivity((prev) => ({ ...prev, ...(d.connectivity as Partial<ConnectivitySettings>) }));
        }
        notify('Backup completo restaurado com sucesso');
      } catch {
        notify('Não foi possível restaurar o backup');
      }
    },
    [notify]
  );

  // Audio & video library partitions + Android shared helpers
  const audioTracks = useMemo(() => tracks.filter((t) => t.kind === 'audio'), [tracks]);
  const videoTracks = useMemo(() => tracks.filter((t) => t.kind === 'video'), [tracks]);
  const favoriteTrackSet = useMemo(() => new Set(favoriteTrackIds), [favoriteTrackIds]);
  const favoriteRadioSet = useMemo(() => new Set(favoriteRadios.map((r) => r.uuid)), [favoriteRadios]);

  const toggleFavoriteTrackById = useCallback((id: string) => {
    setFavoriteTrackIds((prev) =>
      prev.includes(id) ? prev.filter((item) => item !== id) : [...prev, id]
    );
  }, []);

  const toggleFavoriteRadioByUuid = useCallback(
    (uuid: string) => {
      setFavoriteRadios((prev) => {
        if (prev.some((s) => s.uuid === uuid)) {
          return prev.filter((s) => s.uuid !== uuid);
        }
        const match =
          radioStations.find((s) => s.uuid === uuid) ??
          userRadios.find((s) => s.uuid === uuid) ??
          (activeRadio?.uuid === uuid ? activeRadio : undefined);
        return match ? [...prev, match] : prev;
      });
    },
    [radioStations, userRadios, activeRadio]
  );

  const seekAudioMs = useCallback((ms: number) => {
    const clamped = Math.max(0, ms);
    if (activeYtAudioId) {
      ytAudioPlayer.seekTo(clamped / 1000);
      setCurrentMs(clamped);
      return;
    }
    const audio = audioRef.current;
    if (audio && Number.isFinite(audio.duration) && audio.duration > 0) {
      audio.currentTime = Math.min(audio.duration, clamped / 1000);
    }
    setCurrentMs(clamped);
  }, [activeYtAudioId, ytAudioPlayer]);

  const playMediaTrack = useCallback(
    (track: MediaTrack) => {
      if (track.kind === 'video') {
        audioRef.current?.pause();
        setActiveRadio(null);
        setActiveTrack(track);
        setActiveVideoTitle(track.title);
        setActiveVideoSrc(track.url ?? '');
        setActiveVideoFallbacks([]);
        setActiveVideoLive(false);
        setActiveVideoKind('video');
        setActiveVideoSection(undefined);
        setIsPaused(false);
        setIsPlaying(true);
        setShowVideoOsd(true);
        recordHistory('video', track.title, track.folder || 'Vídeo');
        setPrevScreen(screen === 'video' ? 'library' : screen);
        setScreen('video');
        return;
      }

      if (track.url?.startsWith('youtube://')) {
        audioRef.current?.pause();
        videoRef.current?.pause();
        setActiveVideoSrc('');
        setActiveRadio(null);
        setActiveTrack(track);
        setDurationMs(track.durationMs || 0);
        setCurrentMs(0);
        setIsPlaying(true);
        setIsPaused(false);
        recordHistory('audio', track.title, track.artist);
        setPrevScreen(screen === 'music' ? 'youtube' : screen);
        setScreen('music');
        return;
      }

      const audio = audioRef.current;
      if (!audio || !track.url) return;
      videoRef.current?.pause();
      setActiveVideoSrc('');
      setIsPlaying(false);
      setIsPaused(true);
      ensureAudioEq();
      if (eqNodesRef.current?.ctx.state === 'suspended') {
        eqNodesRef.current.ctx.resume().catch(() => {});
      }
      setActiveRadio(null);
      setActiveTrack(track);
      setDurationMs(track.durationMs || 0);
      setCurrentMs(0);
      const rawUrl = track.url;
      const isPodcastProxy = track.id.startsWith('podcast-') && rawUrl.startsWith('/api/stream?url=');
      audio.crossOrigin = 'anonymous';
      audio.src = rawUrl;
      audio.playbackRate = playbackRate;
      recordHistory('audio', track.title, track.artist);
      setListeningStats((prev) => {
        const next = recordTrackPlayStart(prev, track);
        saveListeningStats(next);
        return next;
      });
      if (abLoop.trackId && abLoop.trackId !== track.id) {
        setAbLoop({ trackId: null, aMs: null, bMs: null });
      }
      if (audioLab.crossfadeSec > 0 && !track.id.startsWith('podcast-')) {
        crossfadeGainRef.current = 0.08;
        applyEffectiveAudioVolume();
        const startedAt = Date.now();
        const fadeMs = Math.min(2500, audioLab.crossfadeSec * 500);
        const fadeTimer = window.setInterval(() => {
          const ratio = Math.min(1, (Date.now() - startedAt) / fadeMs);
          crossfadeGainRef.current = 0.08 + 0.92 * ratio;
          applyEffectiveAudioVolume();
          if (ratio >= 1) window.clearInterval(fadeTimer);
        }, 60);
      } else {
        crossfadeGainRef.current = 1.0;
        applyEffectiveAudioVolume();
      }
      audio
        .play()
        .then(() => {
          setIsPlaying(true);
          setIsPaused(false);
        })
        .catch(() => {
          if (audio.src === new URL(rawUrl, window.location.href).href)
            notify(tr(isPodcastProxy ? 'Não foi possível abrir o podcast' : 'Não foi possível abrir a mídia', language));
        });
    },
    [ensureAudioEq, playbackRate, screen, language, notify, recordHistory, abLoop.trackId, audioLab.crossfadeSec, applyEffectiveAudioVolume]
  );

  const playRadioStation = useCallback(
    (station: RadioStation) => {
      const audio = audioRef.current;
      if (!audio) return;
      videoRef.current?.pause();
      setActiveVideoSrc('');
      ensureAudioEq();
      if (eqNodesRef.current?.ctx.state === 'suspended') {
        eqNodesRef.current.ctx.resume().catch(() => {});
      }
      setActiveTrack(null);
      setActiveRadio(station);
      setDurationMs(0);
      setCurrentMs(0);
      recordHistory('radio', station.name, station.country);

      // Use server proxy for HTTP streams (avoid HTTPS mixed-content block) or fallback on error
      const proxied = `/api/stream?url=${encodeURIComponent(station.url)}`;
      const initialSrc = station.url.startsWith('http://') ? proxied : station.url;
      audio.src = initialSrc;
      audio.playbackRate = 1.0;

      audio
        .play()
        .then(() => {
          setIsPlaying(true);
          setIsPaused(false);
        })
        .catch(() => {
          if (initialSrc !== proxied) {
            audio.src = proxied;
            audio
              .play()
              .then(() => {
                setIsPlaying(true);
                setIsPaused(false);
              })
              .catch(() => {
                setIsPlaying(false);
                setIsPaused(true);
                notify(tr('Rádio indisponível', language));
              });
          } else {
            setIsPlaying(false);
            setIsPaused(true);
            notify(tr('Rádio indisponível', language));
          }
        });
    },
    [ensureAudioEq, language, notify, recordHistory]
  );

  const togglePlayPause = useCallback(() => {
    if (activeVideoSrc) {
      setIsPaused((p) => !p);
      return;
    }
    if (activeYtAudioId) {
      ytAudioPlayer.togglePlay();
      setIsPaused((p) => !p);
      return;
    }
    const audio = audioRef.current;
    if (!audio) return;
    if (audio.error && activeTrack?.id.startsWith('podcast-')) {
      playMediaTrack(activeTrack);
      return;
    }
    if (!audio.src) {
      if (activeTrack) {
        playMediaTrack(activeTrack);
        return;
      }
      if (audioTracks[0]) {
        playMediaTrack(audioTracks[0]);
        return;
      }
      return;
    }
    if (audio.paused) {
      if (eqNodesRef.current?.ctx.state === 'suspended') {
        eqNodesRef.current.ctx.resume().catch(() => {});
      }
      audio
        .play()
        .then(() => {
          setIsPlaying(true);
          setIsPaused(false);
        })
        .catch(() => {});
    } else {
      audio.pause();
      setIsPaused(true);
    }
  }, [activeVideoSrc, activeYtAudioId, ytAudioPlayer, activeTrack, audioTracks, playMediaTrack]);

  const stepTrack = useCallback(
    (dir: 1 | -1) => {
      if (activeRadio && radioStations.length > 0) {
        const idx = radioStations.findIndex((s) => s.url === activeRadio.url);
        const nextIdx = (idx + dir + radioStations.length) % radioStations.length;
        setRadioSelected(nextIdx);
        playRadioStation(radioStations[nextIdx]);
        return;
      }
      const list = activeYtAudioId && ytMusicQueue.length > 0 ? ytMusicQueue : audioTracks;
      if (list.length === 0) return;
      const idx = activeTrack ? list.findIndex((t) => t.id === activeTrack.id) : -1;
      let nextIdx: number;
      if (shuffle && list.length > 1) {
        do {
          nextIdx = Math.floor(Math.random() * list.length);
        } while (nextIdx === idx);
      } else {
        nextIdx = (idx + dir + list.length) % list.length;
      }
      playMediaTrack(list[nextIdx]);
    },
    [activeRadio, radioStations, playRadioStation, activeYtAudioId, ytMusicQueue, audioTracks, activeTrack, shuffle, playMediaTrack]
  );

  useEffect(() => {
    ytAudioEndedRef.current = () => {
      if (activeYtAudioId) {
        saveYtResumePosition(activeYtAudioId, Math.max(10000, durationMs), Math.max(10000, durationMs));
      }
      if (repeatMode === 1) {
        ytAudioPlayer.seekTo(0);
        ytAudioPlayer.togglePlay();
        return;
      }
      if (ytMusicQueue.length > 1 && loadYtPrefs().autoplay) {
        stepTrack(1);
      } else {
        setIsPaused(true);
      }
    };
  }, [activeYtAudioId, durationMs, repeatMode, stepTrack, ytAudioPlayer, ytMusicQueue.length]);

  useEffect(() => {
    if (audioRef.current && !activeRadio) {
      audioRef.current.playbackRate = playbackRate;
    }
  }, [playbackRate, activeRadio]);

  useEffect(() => {
    applyEffectiveAudioVolume();
  }, [applyEffectiveAudioVolume]);

  // Fetch Radio stations when category changes or Radio opens (instant when preloaded at boot)
  const loadRadioCategory = useCallback(
    async (cat: number, force = false) => {
      setRadioError(null);
      setRadioSelected(0);
      if (cat === 5) {
        setRadioStations(userRadios);
        return;
      }
      if (cat === 6) {
        setRadioStations(favoriteRadios);
        return;
      }
      const region = getRegionForLanguage(language);
      const cacheKey = cat === 0 ? -100 - language : cat;
      const cached = radioCacheRef.current.get(cacheKey);
      if (!force && cached && cached.length > 0) {
        setRadioStations(cached);
        setRadioLoading(false);
        return;
      }
      setRadioLoading(true);
      try {
        const countryParam = cat === 0 ? `&country=${region.radioCountryCode}` : '';
        const r = await fetch(`/api/radio?category=${cat}${countryParam}`);
        const d = (await r.json()) as { stations?: RadioStation[]; error?: string };
        const list = d.stations ?? [];
        if (list.length > 0) radioCacheRef.current.set(cacheKey, list);
        setRadioStations(list);
        if (d.error && list.length === 0) {
          setRadioError(tr('Rádio indisponível', language));
        }
      } catch {
        setRadioStations([]);
        setRadioError(tr('Rádio indisponível', language));
      } finally {
        setRadioLoading(false);
      }
    },
    [userRadios, favoriteRadios, language]
  );

  useEffect(() => {
    if (screen === 'radio') {
      loadRadioCategory(radioCategory, false);
    }
  }, [screen, radioCategory, loadRadioCategory]);

  const playIptvItem = useCallback(
    (ch: IptvChannel, sectionLabel: string, fromScreen: ScreenMode = 'iptv') => {
      audioRef.current?.pause();
      setActiveRadio(null);
      setActiveVideoTitle(ch.name);
      setActiveVideoSrc(ch.url);
      setActiveVideoFallbacks(ch.fallbackUrls ?? []);
      setActiveVideoLive(ch.mediaType ? ch.mediaType === 'live' : true);
      setActiveVideoKind('iptv');
      setActiveVideoSection(sectionLabel);
      setIsPaused(false);
      setIsPlaying(true);
      setShowVideoOsd(true);
      recordHistory('iptv', ch.name, ch.group || sectionLabel);
      setPrevScreen(fromScreen);
      setScreen('video');
    },
    [recordHistory]
  );

  const playNewsVideo = useCallback(
    (videoUrl: string, title: string, source: string) => {
      audioRef.current?.pause();
      setActiveRadio(null);
      setActiveVideoTitle(title || 'Notícias');
      setActiveVideoSrc(videoUrl);
      setActiveVideoFallbacks([]);
      setActiveVideoLive(false);
      setActiveVideoKind('video');
      setActiveVideoSection(source || 'Notícias');
      setIsPaused(false);
      setIsPlaying(true);
      setShowVideoOsd(true);
      recordHistory('video', title || 'Notícias', source || 'Notícias');
      setPrevScreen('news');
      setScreen('video');
    },
    [recordHistory]
  );

  // Handle local media / LRC upload
  const handleFilesSelected = useCallback(
    async (files: FileList | null) => {
      if (!files || files.length === 0) return;
      const lrcMap = new Map<string, string>();
      const mediaFiles: File[] = [];

      for (const file of Array.from(files)) {
        if (/\.lrc$/i.test(file.name)) {
          const base = file.name.replace(/\.lrc$/i, '').toLowerCase();
          lrcMap.set(base, await file.text());
        } else if (
          file.type.startsWith('audio/') ||
          file.type.startsWith('video/') ||
          AUDIO_EXT_RE.test(file.name) ||
          VIDEO_EXT_RE.test(file.name)
        ) {
          mediaFiles.push(file);
        }
      }

      if (mediaFiles.length === 0 && lrcMap.size > 0) {
        // Attach LRC to existing matching tracks
        setTracks((prev) =>
          prev.map((t) => {
            const base = t.name.replace(/\.[^.]+$/, '').toLowerCase();
            const lrcText = lrcMap.get(base);
            return lrcText ? { ...t, lyrics: parseLrc(lrcText) } : t;
          })
        );
        notify(tr('LETRAS SINCRONIZADAS', language));
        return;
      }

      const added: MediaTrack[] = mediaFiles.map((file, idx) => {
        const isVideo = file.type.startsWith('video/') || VIDEO_EXT_RE.test(file.name);
        const base = file.name.replace(/\.[^.]+$/, '');
        const ext = (file.name.split('.').pop() || (isVideo ? 'VIDEO' : 'AUDIO')).toUpperCase();
        const lrcText = lrcMap.get(base.toLowerCase());
        return {
          id: `local-${Date.now()}-${idx}-${file.name}`,
          name: file.name,
          title: base,
          artist: tr('Artista não informado', language),
          album: isVideo ? tr('Vídeos', language) : tr('Áudio local', language),
          kind: isVideo ? 'video' : 'audio',
          format: ext,
          sizeBytes: file.size,
          durationMs: 0,
          url: URL.createObjectURL(file),
          folder: '/ports/kplayer/midias',
          lyrics: lrcText ? parseLrc(lrcText) : undefined,
        };
      });

      if (added.length > 0) {
        setTracks((prev) => [...added, ...prev]);
        notify(`${added.length} ${tr('Mídias locais', language)}`);
        if (!activeTrack && added[0].kind === 'audio') {
          setActiveTrack(added[0]);
        }
      }
    },
    [activeTrack, language, notify]
  );

  // Filtered library list (with live typing search for Vídeos & Arquivos)
  const filteredLibrary = useMemo(() => {
    const q = libSearchQuery.trim().toLowerCase();
    return tracks.filter((t) => {
      if (libFavoritesOnly && !favoriteTrackIds.includes(t.id)) return false;
      if (libFilter === 1 && t.kind !== 'audio') return false;
      if (libFilter === 2 && t.kind !== 'video') return false;
      if (q) {
        const hay = `${t.name} ${t.title} ${t.artist} ${t.folder}`.toLowerCase();
        if (!hay.includes(q)) return false;
      }
      return true;
    });
  }, [tracks, libFilter, libFavoritesOnly, favoriteTrackIds, libSearchQuery]);

  const toggleRadioFav = useCallback(
    (station: RadioStation | undefined) => {
      if (!station) return;
      setFavoriteRadios((prev) => {
        const exists = prev.some((s) => s.url === station.url);
        const next = exists ? prev.filter((s) => s.url !== station.url) : [...prev, station];
        if (radioCategory === 6) setRadioStations(next);
        return next;
      });
      notify(tr('Favorita atualizada', language));
    },
    [radioCategory, language, notify]
  );

  const toggleTrackFav = useCallback(() => {
    if (!activeTrack) {
      notify(tr('Abra uma mídia', language));
      return;
    }
    setFavoriteTrackIds((prev) =>
      prev.includes(activeTrack.id)
        ? prev.filter((id) => id !== activeTrack.id)
        : [...prev, activeTrack.id]
    );
    notify(tr('Favorita atualizada', language));
  }, [activeTrack, language, notify]);

  const openStreamingScreen = useCallback(
    (target: 'radio' | 'iptv', from: ScreenMode = 'home') => {
      if (streamNoticeAccepted) {
        setScreen(target);
        return;
      }
      setPendingStreamTarget(target);
      setNoticeReturn(from);
      setScreen('notice');
    },
    [streamNoticeAccepted]
  );

  const acceptStreamNotice = useCallback(() => {
    if (pendingStreamTarget === 'adult18') {
      setAdultSectionUnlocked(true);
      setScreen(noticeReturn);
      notify('Seção +18 desbloqueada! A aba +18 agora aparece no serviço de IPTV.');
      return;
    }
    if (pendingStreamTarget === 'miniplayer_install') {
      setBgAudioPreview(true);
      void fetch('/api/system-miniplayer', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: 'install' }),
      }).catch(() => {});
      setScreen(noticeReturn);
      notify(
        'Mini-Player injetado! No R36S o aparelho reinicia automaticamente já com o Mini-Player ativado (L3 + R3).'
      );
      return;
    }
    if (pendingStreamTarget === 'miniplayer_uninstall') {
      setBgAudioPreview(false);
      void fetch('/api/system-miniplayer', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: 'uninstall' }),
      }).catch(() => {});
      setScreen(noticeReturn);
      notify(
        'Mini-Player removido e música do EmulationStation restaurada! No R36S o aparelho reinicia automaticamente.'
      );
      return;
    }
    if (pendingStreamTarget === 'miniplayer_demo') {
      setScreen(noticeReturn);
      setEditionView('r36s');
      setTrainerDemoActive(true);
      setTrainerDemoOpen(true);
      setTrainerDemoRow(0);
      return;
    }
    setStreamNoticeAccepted(true);
    try {
      sessionStorage.setItem('kp_stream_notice_ok', '1');
    } catch {
      // ignore storage failure
    }
    setScreen(pendingStreamTarget);
  }, [noticeReturn, notify, pendingStreamTarget]);

  const openOptionsScreen = useCallback(
    (initialSec?: OptionSectionId) => {
      const origin = screen === 'options' ? prevScreen : screen;
      if (screen !== 'options') {
        setPrevScreen(screen === 'boot' || screen === 'welcome' || screen === 'tutorial' ? 'home' : screen);
      }
      const ctx: OptionsContext =
        origin === 'video'
          ? 'video'
          : origin === 'music'
          ? 'music'
          : origin === 'iptv'
          ? 'iptv'
          : origin === 'radio'
          ? 'radio'
          : 'general';
      setOptionsContext(ctx);
      const targetSec: OptionSectionId =
        initialSec ??
        (ctx === 'video'
          ? 'video_opts'
          : ctx === 'music'
          ? 'music_opts'
          : ctx === 'iptv'
          ? 'iptv_opts'
          : ctx === 'radio'
          ? 'radio_opts'
          : 'root');
      setOptionsInitialSection(targetSec);
      setScreen('options');
      window.setTimeout(() => {
        optionsRef.current?.openSection(targetSec);
      }, 0);
    },
    [screen, prevScreen]
  );

  // Open dashboard card (v3.0.3 Original 5x2 grid with dedicated Podcasts & Opções)
  const openDashboardCard = useCallback(
    (idx: number) => {
      setDashFocus(idx);
      if (idx === 0) {
        setLibFavoritesOnly(false);
        setLibLocationsView(false);
        setLibFilter(0);
        setLibSelected(0);
        setScreen('library');
      } else if (idx === 1) {
        setScreen('filemanager');
      } else if (idx === 2) {
        openStreamingScreen('radio', 'home');
      } else if (idx === 3) {
        setPodcastReturn('home');
        setScreen('podcast');
      } else if (idx === 4) {
        openStreamingScreen('iptv', 'home');
      } else if (idx === 5) {
        setScreen('news');
      } else if (idx === 6) {
        setScreen('smarthome');
      } else if (idx === 7) {
        openWeatherScreen('auto');
      } else if (idx === 8) {
        setWifiReturn('home');
        setScreen('wifi');
      } else if (idx === 9) {
        openOptionsScreen('root');
      }
    },
    [openStreamingScreen, openWeatherScreen, openOptionsScreen]
  );

  useEffect(() => {
    try {
      localStorage.setItem('kplayer_home_tile_order_v1', JSON.stringify(homeTileOrder));
    } catch {
      // Ignore storage errors
    }
  }, [homeTileOrder]);

  const moveHomeTile = useCallback((fromSlot: number, toSlot: number) => {
    if (
      fromSlot === toSlot ||
      fromSlot < 0 ||
      toSlot < 0 ||
      fromSlot >= BLADE_HUB_COUNT ||
      toSlot >= BLADE_HUB_COUNT
    ) {
      return;
    }
    setHomeTileOrder((prev) => {
      const next = [...prev];
      const temp = next[fromSlot];
      next[fromSlot] = next[toSlot];
      next[toSlot] = temp;
      return next;
    });
    setDashFocus(toSlot);
    setHomeGrabbedSlot((cur) => (cur === fromSlot ? toSlot : cur));
    playUiSfx('move');
  }, []);

  const resetHomeTileOrder = useCallback(() => {
    setHomeTileOrder(Array.from({ length: BLADE_HUB_COUNT }, (_, i) => i));
    setHomeGrabbedSlot(null);
    playUiSfx('confirm');
    notify(tr('Ordem dos blocos restaurada', language));
  }, [language, notify]);

  const openRedesignedHubItem = useCallback(
    (idx: number) => {
      const blade = theme.uiStyle === 'blade';
      const focus = idx % (blade ? BLADE_HUB_COUNT : HOME_HUB_COUNT);
      setDashFocus(focus);
      if (blade && focus === BLADE_PODCAST_INDEX) {
        setPodcastReturn('home');
        setScreen('podcast');
        return;
      }
      if (blade && focus === BLADE_FOOTBALL_INDEX) {
        setScreen('football');
        return;
      }
      if (blade && focus === BLADE_YOUTUBE_INDEX) {
        setScreen('youtube');
        return;
      }
      if (blade && focus === BLADE_AI_INDEX) {
        setScreen('ai');
        return;
      }
      const safe = blade && focus > BLADE_PODCAST_INDEX ? focus - 1 : focus;
      if (safe === 0) {
        setLibFavoritesOnly(false);
        setLibLocationsView(false);
        setLibFilter(1);
        setLibSelected(0);
        setScreen('library');
      } else if (safe === 1) {
        setLibFavoritesOnly(false);
        setLibLocationsView(false);
        setLibFilter(2);
        setLibSelected(0);
        setScreen('library');
      } else if (safe === 2) {
        openStreamingScreen('radio', 'home');
      } else if (safe === 3) {
        openStreamingScreen('iptv', 'home');
      } else if (safe === 4) {
        setScreen('news');
      } else if (safe === 5) {
        setScreen('smarthome');
      } else if (safe === 6) {
        setScreen('filemanager');
      } else if (safe === 7) {
        openWeatherScreen('auto');
      } else if (safe === 8) {
        setWifiReturn('home');
        setScreen('wifi');
      } else if (safe === 9) {
        openOptionsScreen('root');
      }
    },
    [openStreamingScreen, openWeatherScreen, openOptionsScreen, theme.uiStyle]
  );

  // Automatic Screensaver idle trigger when playing Music or Radio
  useEffect(() => {
    const touch = () => {
      lastActivityRef.current = Date.now();
    };
    window.addEventListener('pointerdown', touch, { passive: true });
    window.addEventListener('keydown', touch, { passive: true });
    return () => {
      window.removeEventListener('pointerdown', touch);
      window.removeEventListener('keydown', touch);
    };
  }, []);

  useEffect(() => {
    if (screensaverTimeoutSec <= 0 || screensaverActive) return;
    const isAudioOrRadioPlaying =
      isPlaying && (Boolean(activeRadio) || activeTrack?.kind === 'audio');
    const blockedScreen =
      screen === 'boot' ||
      screen === 'welcome' ||
      screen === 'terms' ||
      screen === 'notice' ||
      screen === 'tutorial' ||
      screen === 'changelog' ||
      screen === 'video' ||
      updateApplying;
    if (!isAudioOrRadioPlaying || blockedScreen) return;

    const id = window.setInterval(() => {
      if (Date.now() - lastActivityRef.current >= screensaverTimeoutSec * 1000) {
        setScreensaverActive(true);
      }
    }, 1000);
    return () => window.clearInterval(id);
  }, [
    screensaverTimeoutSec,
    screensaverActive,
    isPlaying,
    activeRadio,
    activeTrack?.kind,
    screen,
    updateApplying,
  ]);

  const hasRealBgAudio = Boolean(
    activeRadio || (activeTrack && activeTrack.kind === 'audio') || audioTracks.length > 0
  );

  const trainerDemoAudio = useMemo(() => {
    if (activeRadio) {
      return {
        kind: 'radio' as const,
        title: activeRadio.name,
        index: Math.max(0, radioStations.findIndex((s) => s.url === activeRadio.url)),
        total: Math.max(1, radioStations.length),
        isPlaying,
      };
    }
    if (activeTrack && activeTrack.kind === 'audio') {
      return {
        kind: 'music' as const,
        title: activeTrack.title || activeTrack.name,
        index: Math.max(0, audioTracks.findIndex((t) => t.id === activeTrack.id)),
        total: Math.max(1, audioTracks.length),
        isPlaying,
      };
    }
    if (audioTracks.length > 0) {
      return {
        kind: 'music' as const,
        title: audioTracks[0].title || audioTracks[0].name,
        index: 0,
        total: audioTracks.length,
        isPlaying: false,
      };
    }
    const isRadioDemo = trainerDemoFallbackIdx === TRAINER_DEMO_FALLBACK_TRACKS.length - 1;
    return {
      kind: isRadioDemo ? ('radio' as const) : ('music' as const),
      title: TRAINER_DEMO_FALLBACK_TRACKS[trainerDemoFallbackIdx] ?? TRAINER_DEMO_FALLBACK_TRACKS[0],
      index: trainerDemoFallbackIdx,
      total: TRAINER_DEMO_FALLBACK_TRACKS.length,
      isPlaying: trainerDemoFallbackPlaying,
    };
  }, [
    activeRadio,
    activeTrack,
    audioTracks,
    isPlaying,
    radioStations,
    trainerDemoFallbackIdx,
    trainerDemoFallbackPlaying,
  ]);

  const trainerDemoTogglePlay = useCallback(() => {
    if (hasRealBgAudio) {
      togglePlayPause();
    } else {
      setTrainerDemoFallbackPlaying((p) => !p);
    }
  }, [hasRealBgAudio, togglePlayPause]);

  const trainerDemoStepTrack = useCallback(
    (delta: 1 | -1) => {
      if (hasRealBgAudio) {
        stepTrack(delta);
      } else {
        setTrainerDemoFallbackIdx(
          (i) =>
            (i + delta + TRAINER_DEMO_FALLBACK_TRACKS.length) %
            TRAINER_DEMO_FALLBACK_TRACKS.length
        );
        setTrainerDemoFallbackPlaying(true);
      }
    },
    [hasRealBgAudio, stepTrack]
  );

  const trainerDemoActivateRow = useCallback(
    (row: number) => {
      if (row === 0) {
        trainerDemoTogglePlay();
      } else if (row === 1) {
        trainerDemoStepTrack(1);
      } else if (row === 2) {
        trainerDemoStepTrack(-1);
      } else if (row === 3) {
        setBgAudioVolume((v) => (v >= 100 ? 20 : Math.min(100, v + 10)));
      } else if (row === 4) {
        stepBrightness(brightnessPct >= 100 ? -80 : 10);
      } else if (row === 5) {
        setShuffle((s) => !s);
      } else if (row === 6) {
        setRepeatMode((r) => ((r + 1) % 3) as RepeatMode);
      } else if (row === 7) {
        setAutoDucking((d) => !d);
      } else if (row === 8) {
        setTrainerDemoOpen(false);
      }
    },
    [trainerDemoStepTrack, trainerDemoTogglePlay, stepBrightness, brightnessPct]
  );

  const visibleRadioStations = useMemo(() => {
    const q = radioSearchQuery.trim().toLowerCase();
    if (!q) return radioStations;
    return radioStations.filter(
      (s) =>
        s.name.toLowerCase().includes(q) ||
        s.tags.toLowerCase().includes(q) ||
        s.country.toLowerCase().includes(q)
    );
  }, [radioStations, radioSearchQuery]);

  // Unified R36S physical / keyboard / on-screen button handler
  const handleButton = useCallback(
    (btn: R36SButton) => {
      lastActivityRef.current = Date.now();
      playSfxForButton(btn);

      if (btn === 'L2' || btn === 'R2') {
        const now = Date.now();
        const prev = holdChordRef.current;
        if (prev && prev.btn !== btn && now - prev.at <= 2500) {
          holdChordRef.current = null;
          setHoldLocked((locked) => {
            const next = !locked;
            setScreenOffActive(next && gamerMode.holdDimToMin);
            notify(
              next
                ? `Modo Bolso ativo (${gamerMode.holdCombo} para destravar)`
                : 'Botões destravados'
            );
            return next;
          });
          return;
        }
        holdChordRef.current = { btn, at: now };
        if (holdLocked) return;
      }

      if (holdLocked) {
        return;
      }

      if (screenOffActive) {
        setScreenOffActive(false);
        notify('Tela reativada');
        return;
      }

      if (pinModalMode) {
        if (btn === 'A') setPinModalMode(null);
        return;
      }

      if (playlistsModalOpen) {
        if (btn === 'A') setPlaylistsModalOpen(false);
        return;
      }

      if (trainerDemoActive) {
        if (btn === 'L3_R3') {
          setTrainerDemoL3Armed(false);
          setTrainerDemoOpen((o) => !o);
          return;
        }
        if (btn === 'L3' || btn === 'R3') {
          if (trainerDemoL3Armed) {
            setTrainerDemoL3Armed(false);
            setTrainerDemoOpen((o) => !o);
          } else {
            setTrainerDemoL3Armed(true);
            if (trainerDemoL3TimerRef.current !== null) {
              window.clearTimeout(trainerDemoL3TimerRef.current);
            }
            trainerDemoL3TimerRef.current = window.setTimeout(() => {
              setTrainerDemoL3Armed(false);
            }, 2200);
          }
          return;
        }
        if (trainerDemoOpen) {
          if (btn === 'UP') {
            setTrainerDemoRow((r) => (r + TRAINER_ROW_COUNT - 1) % TRAINER_ROW_COUNT);
          } else if (btn === 'DOWN') {
            setTrainerDemoRow((r) => (r + 1) % TRAINER_ROW_COUNT);
          } else if (btn === 'LEFT') {
            if (trainerDemoRow === 3) {
              setBgAudioVolume((v) => Math.max(10, v - 10));
            } else if (trainerDemoRow === 4) {
              stepBrightness(-10);
            } else if (trainerDemoRow === 5) {
              setShuffle((s) => !s);
            } else if (trainerDemoRow === 6) {
              setRepeatMode((r) => ((r + 2) % 3) as RepeatMode);
            } else if (trainerDemoRow === 7) {
              setAutoDucking((d) => !d);
            } else if (trainerDemoRow === 1 || trainerDemoRow === 2) {
              trainerDemoStepTrack(-1);
            } else if (trainerDemoRow === 0) {
              trainerDemoTogglePlay();
            }
          } else if (btn === 'RIGHT') {
            if (trainerDemoRow === 3) {
              setBgAudioVolume((v) => Math.min(100, v + 10));
            } else if (trainerDemoRow === 4) {
              stepBrightness(10);
            } else if (trainerDemoRow === 5) {
              setShuffle((s) => !s);
            } else if (trainerDemoRow === 6) {
              setRepeatMode((r) => ((r + 1) % 3) as RepeatMode);
            } else if (trainerDemoRow === 7) {
              setAutoDucking((d) => !d);
            } else if (trainerDemoRow === 1 || trainerDemoRow === 2) {
              trainerDemoStepTrack(1);
            } else if (trainerDemoRow === 0) {
              trainerDemoTogglePlay();
            }
          } else if (btn === 'B' || btn === 'START') {
            trainerDemoActivateRow(trainerDemoRow);
          } else if (btn === 'R2') {
            setTrainerDemoRow(1);
            trainerDemoStepTrack(1);
          } else if (btn === 'L2') {
            setTrainerDemoRow(2);
            trainerDemoStepTrack(-1);
          } else if (btn === 'A') {
            setTrainerDemoOpen(false);
          }
        }
        return;
      }

      if (btn === 'L3_R3') {
        if (screen === 'filemanager' && fileManagerRef.current?.isInGameLaunch()) {
          fileManagerRef.current.handleButton('L3_R3');
          return;
        }
        setTrainerDemoActive(true);
        setTrainerDemoOpen(true);
        setTrainerDemoRow(0);
        return;
      }

      if ((btn === 'L3' || btn === 'R3') && screen === 'filemanager' && fileManagerRef.current?.isInGameLaunch()) {
        fileManagerRef.current.handleButton(btn);
        return;
      }

      if (screen === 'boot') return;

      if (screensaverActive) {
        if (btn === 'L1') {
          setScreensaverVizStyle((v) => (v + SCREENSAVER_VIZ_LABELS.length - 1) % SCREENSAVER_VIZ_LABELS.length);
          return;
        }
        if (btn === 'R1') {
          setScreensaverVizStyle((v) => (v + 1) % SCREENSAVER_VIZ_LABELS.length);
          return;
        }
        if (btn === 'X') {
          setScreensaverShowLyrics((s) => !s);
          return;
        }
        if (btn === 'Y') {
          setScreensaverShowClock((s) => !s);
          return;
        }
        if (btn === 'START') {
          togglePlayPause();
          return;
        }
        setScreensaverActive(false);
        return;
      }

      if (screen === 'home' && chatRef.current?.press(btn)) return;
      if (btn === 'START') {
        if (screen === 'filemanager' && fileManagerRef.current?.isInGameLaunch()) {
          fileManagerRef.current.handleButton('START');
          return;
        }
        togglePlayPause();
        return;
      }

      if (btn === 'SELECT') {
        if (screen === 'filemanager' && fileManagerRef.current?.isInGameLaunch()) {
          fileManagerRef.current.handleButton('SELECT');
          return;
        }
        if (screen === 'youtube') {
          youtubeRef.current?.handleButton('SELECT');
          return;
        }
        if (screen === 'options') {
          setScreen(prevScreen);
        } else if (
          screen !== 'welcome' &&
          screen !== 'terms' &&
          screen !== 'notice' &&
          screen !== 'tutorial' &&
          screen !== 'changelog'
        ) {
          openOptionsScreen();
        }
        return;
      }

      if (screen === 'changelog') {
        if (btn === 'B' || btn === 'A' || btn === 'X' || btn === 'Y') {
          setLastSeenVersion(APP_VERSION);
          try {
            localStorage.setItem('kp_last_seen_version', JSON.stringify(APP_VERSION));
          } catch {
            // Ignore storage errors
          }
          setScreen('home');
        }
        return;
      }

      if (screen === 'tutorial') {
        if (btn === 'B' || btn === 'A' || btn === 'X' || btn === 'Y') {
          if (tutorialFromOptions) {
            setTutorialFromOptions(false);
            openOptionsScreen('root');
          } else {
            setTutorialDone(true);
            setScreen(lastSeenVersion !== APP_VERSION ? 'changelog' : 'home');
          }
        }
        return;
      }

      if (screen === 'welcome') {
        if (btn === 'UP' || btn === 'DOWN') {
          setWelcomeFocus(0);
        } else if (btn === 'LEFT') {
          setLanguage(((language + LANGUAGE_NAMES.length - 1) % LANGUAGE_NAMES.length) as LanguageCode);
        } else if (btn === 'RIGHT') {
          setLanguage(((language + 1) % LANGUAGE_NAMES.length) as LanguageCode);
        } else if (btn === 'B') {
          setOnboarded(true);
          if (!tutorialDone) {
            setTutorialFromOptions(false);
            setScreen('tutorial');
          } else if (lastSeenVersion !== APP_VERSION) {
            setScreen('changelog');
          } else {
            setScreen('home');
          }
        } else if (btn === 'Y') {
          setTermsReturn('welcome');
          setTermsPage(0);
          setScreen('terms');
        }
        return;
      }

      if (screen === 'notice') {
        if (btn === 'B') acceptStreamNotice();
        else if (btn === 'A') setScreen(noticeReturn);
        else if (
          btn === 'Y' &&
          pendingStreamTarget !== 'miniplayer_install' &&
          pendingStreamTarget !== 'miniplayer_uninstall' &&
          pendingStreamTarget !== 'miniplayer_demo'
        ) {
          setTermsReturn('notice');
          setTermsPage(pendingStreamTarget === 'adult18' ? 4 : 1);
          setScreen('terms');
        }
        return;
      }

      if (screen === 'filemanager') {
        fileManagerRef.current?.handleButton(btn);
        return;
      }

      if (btn === 'L1') {
        stepTrack(-1);
        return;
      }
      if (btn === 'R1') {
        stepTrack(1);
        return;
      }

      if (screen === 'terms') {
        const total = TERMS_PAGES.length;
        if (btn === 'LEFT') setTermsPage((p) => (p + total - 1) % total);
        else if (btn === 'RIGHT') setTermsPage((p) => (p + 1) % total);
        else if (btn === 'A' || btn === 'B') setScreen(termsReturn);
        return;
      }

      if (screen === 'home') {
        const style = theme.uiStyle ?? 'original';
        if (style === 'blade') {
          if (homeEditMode) {
            if (btn === 'A') {
              setHomeEditMode(false);
              setHomeGrabbedSlot(null);
              notify(tr('Ordem dos blocos salva', language));
              return;
            }
            if (btn === 'X') {
              resetHomeTileOrder();
              return;
            }
            if (btn === 'B') {
              setHomeGrabbedSlot((cur) => (cur === dashFocus ? null : dashFocus));
              playUiSfx('confirm');
              return;
            }
            let target = dashFocus;
            const row = Math.floor(dashFocus / BLADE_COLUMNS);
            const column = dashFocus % BLADE_COLUMNS;
            if (btn === 'LEFT' || btn === 'RIGHT') {
              const step = btn === 'LEFT' ? -1 : 1;
              const rowStart = row * BLADE_COLUMNS;
              const rowSize = Math.min(BLADE_COLUMNS, BLADE_HUB_COUNT - rowStart);
              target = rowStart + (column + step + rowSize) % rowSize;
            } else if (btn === 'UP' || btn === 'DOWN') {
              const step = btn === 'UP' ? -1 : 1;
              const rowCount = Math.ceil(BLADE_HUB_COUNT / BLADE_COLUMNS);
              const nextRow = (row + step + rowCount) % rowCount;
              target = Math.min(nextRow * BLADE_COLUMNS + column, BLADE_HUB_COUNT - 1);
            }
            if (homeGrabbedSlot !== null && target !== homeGrabbedSlot) {
              moveHomeTile(homeGrabbedSlot, target);
            } else {
              setDashFocus(target);
            }
            return;
          }
          const row = Math.floor(dashFocus / BLADE_COLUMNS);
          const column = dashFocus % BLADE_COLUMNS;
          if (chatFocus) {
            if (btn === 'B') chatRef.current?.open();
            else if (btn === 'DOWN' || btn === 'A') setChatFocus(false);
            else if (btn === 'UP') { setChatFocus(false); setDashFocus(BLADE_HUB_COUNT - 1); }
            return;
          }
          if (row === 0 && btn === 'UP') { setChatFocus(true); return; }
          if (btn === 'LEFT' || btn === 'RIGHT') {
            const step = btn === 'LEFT' ? -1 : 1;
            const rowStart = row * BLADE_COLUMNS;
            const rowSize = Math.min(BLADE_COLUMNS, BLADE_HUB_COUNT - rowStart);
            setDashFocus(rowStart + (column + step + rowSize) % rowSize);
          } else if (btn === 'UP' || btn === 'DOWN') {
            const step = btn === 'UP' ? -1 : 1;
            const rowCount = Math.ceil(BLADE_HUB_COUNT / BLADE_COLUMNS);
            const nextRow = (row + step + rowCount) % rowCount;
            setDashFocus(Math.min(nextRow * BLADE_COLUMNS + column, BLADE_HUB_COUNT - 1));
          } else if (btn === 'B') openRedesignedHubItem(homeTileOrder[dashFocus] ?? dashFocus);
          else if (btn === 'X') openWeatherScreen('auto');
          else if (btn === 'Y') openOptionsScreen('root');
          return;
        }
        if (style === 'hifi') {
          if (btn === 'UP' || btn === 'LEFT') setDashFocus((f) => (f + HOME_HUB_COUNT - 1) % HOME_HUB_COUNT);
          else if (btn === 'DOWN' || btn === 'RIGHT') setDashFocus((f) => (f + 1) % HOME_HUB_COUNT);
          else if (btn === 'B') openRedesignedHubItem(dashFocus);
          else if (btn === 'X') openWeatherScreen('auto');
          else if (btn === 'Y') openOptionsScreen('root');
          return;
        }
        const original = style === 'original';
        const columns = original ? ORIGINAL_HOME_COLUMNS : HOME_HUB_COLUMNS;
        const focus = dashFocus % (2 * columns);
        const column = focus % columns;
        if (btn === 'LEFT') setDashFocus(focus + (column === 0 ? columns - 1 : -1));
        else if (btn === 'RIGHT') setDashFocus(focus + (column === columns - 1 ? 1 - columns : 1));
        else if (btn === 'UP' || btn === 'DOWN') setDashFocus((focus + columns) % (2 * columns));
        else if (btn === 'B') (original ? openDashboardCard : openRedesignedHubItem)(focus);
        else if (btn === 'X') {
          openWeatherScreen('auto');
        } else if (btn === 'Y') {
          openOptionsScreen('root');
        }
        return;
      }

      if (screen === 'library') {
        if (btn === 'A') {
          if (!libLocationsView && !libFavoritesOnly) {
            setLibLocationsView(true);
          } else {
            setScreen('home');
          }
          return;
        }
        if (btn === 'LEFT') {
          setLibFilter(((libFilter + 2) % 3) as 0 | 1 | 2);
          setLibSelected(0);
          return;
        }
        if (btn === 'RIGHT') {
          setLibFilter(((libFilter + 1) % 3) as 0 | 1 | 2);
          setLibSelected(0);
          return;
        }
        if (btn === 'X') {
          setScreen('music');
          return;
        }
        if (btn === 'Y') {
          notify(tr('Biblioteca atualizada', language));
          return;
        }
        if (libLocationsView) {
          if (btn === 'UP') setLibLocationSelected((i) => (i + 3) % 4);
          else if (btn === 'DOWN') setLibLocationSelected((i) => (i + 1) % 4);
          else if (btn === 'B') {
            if (libLocationSelected === 3) {
              fileInputRef.current?.click();
            } else {
              setLibLocationsView(false);
              setLibSelected(0);
            }
          }
        } else {
          const len = filteredLibrary.length;
          if (btn === 'UP' && len) setLibSelected((i) => (i + len - 1) % len);
          else if (btn === 'DOWN' && len) setLibSelected((i) => (i + 1) % len);
          else if (btn === 'B' && len) {
            const picked = filteredLibrary[libSelected];
            if (picked) {
              playMediaTrack(picked);
              if (picked.kind === 'audio') setScreen('music');
            }
          }
        }
        return;
      }

      if (screen === 'music') {
        if (btn === 'A') setScreen('home');
        else if (btn === 'Y') setAudioPanel(0);
        else if (btn === 'X') setAudioPanel((p) => (p === 1 ? 2 : 1));
        else if (btn === 'LEFT') {
          if (audioRef.current) audioRef.current.currentTime = Math.max(0, audioRef.current.currentTime - 5);
        } else if (btn === 'RIGHT') {
          if (audioRef.current) audioRef.current.currentTime += 5;
        } else if (btn === 'UP' && audioPanel !== 0 && audioTracks.length) {
          setQueueCursor((c) => (c + audioTracks.length - 1) % audioTracks.length);
        } else if (btn === 'DOWN' && audioPanel !== 0 && audioTracks.length) {
          setQueueCursor((c) => (c + 1) % audioTracks.length);
        } else if (btn === 'B') {
          if (audioPanel !== 0 && audioTracks[queueCursor]) {
            playMediaTrack(audioTracks[queueCursor]);
          } else {
            togglePlayPause();
          }
        }
        return;
      }

      if (screen === 'video') {
        videoScreenRef.current?.handleButton(btn);
        return;
      }

      if (screen === 'wifi' || screen === 'diagnostics') {
        if (btn === 'A') setScreen(screen === 'wifi' ? wifiReturn : 'options');
        return;
      }

      if (screen === 'radio') {
        const len = visibleRadioStations.length;
        if (btn === 'L2') {
          setPodcastReturn('radio');
          setScreen('podcast');
        } else if (btn === 'A') setScreen('home');
        else if (btn === 'LEFT')
          setRadioCategory((c) => (c + RADIO_CATEGORIES.length - 1) % RADIO_CATEGORIES.length);
        else if (btn === 'RIGHT')
          setRadioCategory((c) => (c + 1) % RADIO_CATEGORIES.length);
        else if (btn === 'UP' && len) setRadioSelected((i) => (i + len - 1) % len);
        else if (btn === 'DOWN' && len) setRadioSelected((i) => (i + 1) % len);
        else if (btn === 'B' && len) {
          const st = visibleRadioStations[Math.min(radioSelected, len - 1)];
          if (activeRadio?.url === st.url && isPlaying) togglePlayPause();
          else playRadioStation(st);
        } else if (btn === 'X' && len) {
          toggleRadioFav(visibleRadioStations[Math.min(radioSelected, len - 1)]);
        } else if (btn === 'Y') {
          if (radioCategory === 5) fetchUserRadios().then(() => loadRadioCategory(5, true));
          else loadRadioCategory(radioCategory, true);
        }
        return;
      }

      if (screen === 'iptv') {
        iptvRef.current?.handleButton(btn);
        return;
      }

      if (screen === 'news') {
        newsRef.current?.handleButton(btn);
        return;
      }

      if (screen === 'football') {
        placarRef.current?.handleButton(btn);
        return;
      }

      if (screen === 'weather') {
        weatherRef.current?.handleButton(btn);
        return;
      }
      if (screen === 'youtube') {
        youtubeRef.current?.handleButton(btn);
        return;
      }
      if (screen === 'ai') {
        aiRef.current?.handleButton(btn);
        return;
      }

      if (screen === 'podcast') {
        podcastRef.current?.handleButton(btn);
        return;
      }

      if (screen === 'smarthome') {
        smartHomeRef.current?.handleButton(btn);
        return;
      }

      if (screen === 'options') {
        optionsRef.current?.handleButton(btn);
      }
    },
    [
      togglePlayPause,
      screensaverActive,
      screen,
      prevScreen,
      stepTrack,
      language,
      welcomeFocus,
      termsReturn,
      dashFocus,
      chatFocus,
      homeEditMode,
      homeGrabbedSlot,
      homeTileOrder,
      moveHomeTile,
      resetHomeTileOrder,
      notify,
      openDashboardCard,
      openRedesignedHubItem,
      wifiReturn,
      openWeatherScreen,
      activeRadio,
      libLocationsView,
      libFavoritesOnly,
      libFilter,
      libLocationSelected,
      filteredLibrary,
      libSelected,
      playMediaTrack,
      audioPanel,
      audioTracks,
      queueCursor,
      activeVideoLive,
      visibleRadioStations,
      radioSelected,
      isPlaying,
      playRadioStation,
      toggleRadioFav,
      radioCategory,
      fetchUserRadios,
      loadRadioCategory,
      openOptionsScreen,
      acceptStreamNotice,
      noticeReturn,
      openStreamingScreen,
      notify,
      tutorialDone,
      tutorialFromOptions,
      lastSeenVersion,
      trainerDemoActive,
      trainerDemoOpen,
      trainerDemoRow,
      trainerDemoL3Armed,
      trainerDemoActivateRow,
      trainerDemoStepTrack,
      trainerDemoTogglePlay,
      screenOffActive,
      pinModalMode,
      playlistsModalOpen,
      stepBrightness,

      theme.uiStyle,
    ]
  );

  // Keyboard bindings matching R36S / kplayer.gptk
  useEffect(() => {
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.target instanceof HTMLInputElement || e.target instanceof HTMLTextAreaElement) return;
      if (e.key === 'F12') {
        e.preventDefault();
        if (screensaverActive) {
          setScreensaverActive(false);
        } else if (screen === 'music') {
          setScreensaverActive(true);
        }
        return;
      }
      if (e.key === 'Escape' && trainerDemoActive && !trainerDemoOpen) {
        e.preventDefault();
        setTrainerDemoActive(false);
        return;
      }
      const map: Record<string, R36SButton> = {
        ArrowUp: 'UP',
        w: 'UP',
        ArrowDown: 'DOWN',
        s: 'DOWN',
        ArrowLeft: 'LEFT',
        a: 'LEFT',
        ArrowRight: 'RIGHT',
        d: 'RIGHT',
        Enter: 'B',
        z: 'B',
        Backspace: 'A',
        Escape: 'A',
        x: 'A',
        ' ': 'X',
        c: 'X',
        m: 'Y',
        v: 'Y',
        Tab: 'SELECT',
        o: 'SELECT',
        p: 'START',
        '[': 'L1',
        q: 'L1',
        ']': 'R1',
        e: 'R1',
        PageUp: 'L2',
        PageDown: 'R2',
        F8: 'L3_R3',
      };
      const mapped = map[e.key];
      if (mapped) {
        e.preventDefault();
        handleButton(mapped);
      }
    };
    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [handleButton, trainerDemoActive, trainerDemoOpen, screensaverActive, screen]);

  // Current synced lyric index (with fine manual offset adjustment)
  const activeLyricIndex = useMemo(() => {
    const list = activeTrack?.lyrics;
    if (!list || list.length === 0) return -1;
    const targetMs = currentMs + connectivity.lyricOffsetMs;
    let idx = -1;
    for (let i = 0; i < list.length; i++) {
      if (list[i].timeMs <= targetMs) idx = i;
      else break;
    }
    return idx;
  }, [activeTrack, currentMs, connectivity.lyricOffsetMs]);

  const upNextTrack = useMemo(() => {
    if (!activeTrack || audioTracks.length <= 1) return null;
    const i = audioTracks.findIndex((t) => t.id === activeTrack.id);
    return audioTracks[(i + 1) % audioTracks.length] ?? null;
  }, [activeTrack, audioTracks]);

  // Apply cached/offline cover & lyrics immediately and enrich online when enabled
  const enrichedAttemptedRef = useRef<Set<string>>(new Set());
  const applyEnrichedToTrack = useCallback(
    (
      trackId: string,
      meta: { coverDataUrl?: string | null; coverUrl?: string | null; album?: string | null; syncedLyrics?: string | null; plainLyrics?: string | null },
      opts?: { allowCover?: boolean; allowLyrics?: boolean }
    ) => {
      const allowCover = opts?.allowCover ?? true;
      const allowLyrics = opts?.allowLyrics ?? true;
      setTracks((prev) =>
        prev.map((t) => {
          if (t.id !== trackId) return t;
          const nextCover = allowCover
            ? t.coverUrl || meta.coverDataUrl || meta.coverUrl || undefined
            : t.coverUrl;
          const nextLyrics = allowLyrics
            ? t.lyrics && t.lyrics.length > 0
              ? t.lyrics
              : meta.syncedLyrics
              ? parseLrc(meta.syncedLyrics)
              : undefined
            : t.lyrics;
          const nextAlbum = allowCover ? t.album || meta.album || '' : t.album;
          return { ...t, coverUrl: nextCover, lyrics: nextLyrics, album: nextAlbum };
        })
      );
    },
    []
  );

  const handleEnrichActiveTrack = useCallback(
    async (force = false) => {
      if (!activeTrack || activeTrack.kind !== 'audio') {
        notify('Abra uma música para buscar capa e letra.');
        return;
      }
      if (force) notify('Buscando capa e letra (iTunes + LRCLIB)...');
      try {
        const meta = await enrichTrackMetadata({
          trackId: activeTrack.id,
          title: activeTrack.title,
          artist: activeTrack.artist || '',
          album: activeTrack.album || '',
          durationSec: activeTrack.durationMs ? Math.round(activeTrack.durationMs / 1000) : 0,
          force,
        });
        if (meta && (meta.coverDataUrl || meta.coverUrl || meta.syncedLyrics || meta.plainLyrics)) {
          applyEnrichedToTrack(
            activeTrack.id,
            meta,
            force
              ? { allowCover: true, allowLyrics: true }
              : { allowCover: connectivity.autoFetchCover, allowLyrics: connectivity.autoFetchLyrics }
          );
          if (force) {
            const parts: string[] = [];
            if (meta.coverDataUrl || meta.coverUrl) parts.push('capa');
            if (meta.syncedLyrics || meta.plainLyrics) parts.push('letra');
            notify(`Salvo para uso online e offline: ${parts.join(' e ')}.`);
          }
        } else if (force) {
          notify('Capa ou letra não encontrada para esta faixa.');
        }
      } catch {
        if (force) notify('Sem conexão para buscar capa e letra.');
      }
    },
    [activeTrack, applyEnrichedToTrack, connectivity.autoFetchCover, connectivity.autoFetchLyrics, notify]
  );

  useEffect(() => {
    if (!activeTrack || activeTrack.kind !== 'audio') return;
    const needCover = connectivity.autoFetchCover && !activeTrack.coverUrl;
    const needLyrics = connectivity.autoFetchLyrics && !activeTrack.lyrics?.length;
    const cached = getCachedTrackMetadata(activeTrack.id);
    if (cached && (needCover || needLyrics)) {
      applyEnrichedToTrack(activeTrack.id, cached, {
        allowCover: connectivity.autoFetchCover,
        allowLyrics: connectivity.autoFetchLyrics,
      });
    }
    if (!needCover && !needLyrics) return;
    const attemptKey = `${activeTrack.id}|c:${needCover ? 1 : 0}|l:${needLyrics ? 1 : 0}`;
    if (enrichedAttemptedRef.current.has(attemptKey)) return;
    enrichedAttemptedRef.current.add(attemptKey);
    void handleEnrichActiveTrack(false);
  }, [activeTrack, connectivity.autoFetchCover, connectivity.autoFetchLyrics, applyEnrichedToTrack, handleEnrichActiveTrack]);

  const handleSaveEmbeddedActiveTrack = useCallback(async () => {
    if (!activeTrack || activeTrack.kind !== 'audio') {
      notify('Abra uma música MP3 para embutir capa e letra.');
      return;
    }
    notify('Preparando MP3 com capa e letra salvas...');
    try {
      const meta =
        getCachedTrackMetadata(activeTrack.id) ??
        (await enrichTrackMetadata({
          trackId: activeTrack.id,
          title: activeTrack.title,
          artist: activeTrack.artist || '',
          album: activeTrack.album || '',
          durationSec: activeTrack.durationMs ? Math.round(activeTrack.durationMs / 1000) : 0,
        }));
      if (!activeTrack.url) {
        notify('Esta faixa é demonstrativa ou não tem arquivo MP3 local.');
        return;
      }
      const res = await fetch(activeTrack.url);
      if (!res.ok) throw new Error('audio_fetch_failed');
      const rawBytes = new Uint8Array(await res.arrayBuffer());
      const coverParsed = meta?.coverDataUrl ? dataUrlToBytes(meta.coverDataUrl) : null;
      const tagged = embedId3MetadataInMp3(rawBytes, {
        title: activeTrack.title,
        artist: activeTrack.artist || undefined,
        album: meta?.album || activeTrack.album || undefined,
        coverBytes: coverParsed?.bytes ?? null,
        coverMime: coverParsed?.mime ?? 'image/jpeg',
        lyrics: meta?.syncedLyrics || meta?.plainLyrics || null,
      });
      const outBytes = new Uint8Array(tagged.byteLength);
      outBytes.set(tagged);
      triggerDownload(new Blob([outBytes], { type: 'audio/mpeg' }), `${safeFileStem(activeTrack.title)}.mp3`);
      notify('MP3 baixado com capa e letra embutidas!');
    } catch {
      notify('Não foi possível embutir nesta faixa (verifique se é MP3 local).');
    }
  }, [activeTrack, notify]);

  const handleDownloadActiveLrc = useCallback(async () => {
    if (!activeTrack || activeTrack.kind !== 'audio') return;
    const cached = getCachedTrackMetadata(activeTrack.id);
    let text = cached?.syncedLyrics || cached?.plainLyrics || '';
    if (!text && activeTrack.lyrics?.length) {
      text = activeTrack.lyrics
        .map((l) => {
          const mm = String(Math.floor(l.timeMs / 60000)).padStart(2, '0');
          const ss = String(Math.floor((l.timeMs % 60000) / 1000)).padStart(2, '0');
          const ms = String(Math.floor((l.timeMs % 1000) / 10)).padStart(2, '0');
          return `[${mm}:${ss}.${ms}]${l.text}`;
        })
        .join('\n');
    }
    if (!text) {
      const meta = await enrichTrackMetadata({
        trackId: activeTrack.id,
        title: activeTrack.title,
        artist: activeTrack.artist || '',
        album: activeTrack.album || '',
        durationSec: activeTrack.durationMs ? Math.round(activeTrack.durationMs / 1000) : 0,
        force: true,
      });
      text = meta?.syncedLyrics || meta?.plainLyrics || '';
      if (meta) applyEnrichedToTrack(activeTrack.id, meta);
    }
    if (!text) {
      notify('Letra não disponível para download.');
      return;
    }
    triggerDownload(new Blob([text + '\n'], { type: 'text/plain;charset=utf-8' }), `${safeFileStem(activeTrack.title)}.lrc`);
    notify('Letra (.lrc) salva para uso offline!');
  }, [activeTrack, applyEnrichedToTrack, notify]);

  const handleDownloadActiveCover = useCallback(async () => {
    if (!activeTrack || activeTrack.kind !== 'audio') return;
    const cached = getCachedTrackMetadata(activeTrack.id);
    const dataUrl = cached?.coverDataUrl || '';
    if (dataUrl) {
      const parsed = dataUrlToBytes(dataUrl);
      if (parsed) {
        const ext = parsed.mime.includes('png') ? 'png' : 'jpg';
        const outBytes = new Uint8Array(parsed.bytes.byteLength);
        outBytes.set(parsed.bytes);
        triggerDownload(new Blob([outBytes], { type: parsed.mime }), `${safeFileStem(activeTrack.title)}.${ext}`);
        notify('Capa do álbum baixada!');
        return;
      }
    }
    const meta = await enrichTrackMetadata({
      trackId: activeTrack.id,
      title: activeTrack.title,
      artist: activeTrack.artist || '',
      album: activeTrack.album || '',
      durationSec: activeTrack.durationMs ? Math.round(activeTrack.durationMs / 1000) : 0,
      force: true,
    });
    if (meta?.coverDataUrl) {
      applyEnrichedToTrack(activeTrack.id, meta);
      const parsed = dataUrlToBytes(meta.coverDataUrl);
      if (parsed) {
        const ext = parsed.mime.includes('png') ? 'png' : 'jpg';
        const outBytes = new Uint8Array(parsed.bytes.byteLength);
        outBytes.set(parsed.bytes);
        triggerDownload(new Blob([outBytes], { type: parsed.mime }), `${safeFileStem(activeTrack.title)}.${ext}`);
        notify('Capa do álbum baixada!');
        return;
      }
    }
    notify('Capa não disponível para esta faixa.');
  }, [activeTrack, applyEnrichedToTrack, notify]);

  const updateBannerValue = useMemo(
    () => ({
      currentVersion: updateStatus?.currentVersion ?? APP_VERSION,
      updateAvailable: Boolean(updateStatus?.updateAvailable),
      latestVersion: updateStatus?.latestVersion ?? APP_VERSION,
      sleepRemainingMin,
      onOpenUpdate: () => openOptionsScreen('update'),
    }),
    [updateStatus, sleepRemainingMin, openOptionsScreen]
  );

  const selectedRadio = visibleRadioStations[radioSelected] ?? radioStations[radioSelected];

  const visualScreen: ScreenMode =
    screen === 'options' ? (prevScreen === 'options' ? 'home' : prevScreen) : screen;

  return (
    <UpdateBannerContext.Provider value={updateBannerValue}>
    <div className="h-screen w-screen bg-[#0a0c10] text-white flex flex-col overflow-hidden">
      {/* Hidden native input for real local media & LRC import */}
      <input
        ref={fileInputRef}
        type="file"
        multiple
        accept="audio/*,video/*,.lrc"
        className="hidden"
        onChange={(e) => {
          handleFilesSelected(e.target.files);
          e.target.value = '';
        }}
      />
      {/* Persistent hidden YouTube Music audio engine powering the native Music Player */}
      <div
        ref={ytAudioPlayer.containerRef}
        aria-hidden
        className="fixed -left-[9999px] top-0 w-[200px] h-[200px] opacity-0 pointer-events-none"
      />
      <audio
        ref={audioRef}
        crossOrigin="anonymous"
        onTimeUpdate={(e) => {
          const a = e.currentTarget;
          const curMs = a.currentTime * 1000;
          setCurrentMs(curMs);
          if (Number.isFinite(a.duration) && a.duration > 0) {
            const durMs = a.duration * 1000;
            setDurationMs(durMs);
            // A-B Loop enforcement
            if (
              activeTrack &&
              abLoop.trackId === activeTrack.id &&
              abLoop.aMs !== null &&
              abLoop.bMs !== null &&
              abLoop.bMs > abLoop.aMs + 500 &&
              curMs >= abLoop.bMs
            ) {
              a.currentTime = abLoop.aMs / 1000;
              return;
            }
            // Crossfade fade-out ramp before track end
            if (audioLab.crossfadeSec > 0 && !activeRadio && !activeTrack?.id.startsWith('podcast-')) {
              const remMs = durMs - curMs;
              const cfMs = audioLab.crossfadeSec * 1000;
              if (remMs > 0 && remMs < cfMs && curMs > cfMs) {
                crossfadeGainRef.current = Math.max(0.08, remMs / cfMs);
                applyEffectiveAudioVolume();
              } else if (crossfadeGainRef.current !== 1.0 && remMs >= cfMs && curMs > 2600) {
                crossfadeGainRef.current = 1.0;
                applyEffectiveAudioVolume();
              }
            }
          }
        }}
        onEnded={() => {
          if (sleepEndPending) {
            finishSleepTimer();
            return;
          }
          crossfadeGainRef.current = 1.0;
          applyEffectiveAudioVolume();
          if (activeTrack?.id.startsWith('podcast-')) {
            setIsPlaying(false);
            setIsPaused(true);
          } else if (repeatMode === 1 && audioRef.current) {
            audioRef.current.currentTime = 0;
            audioRef.current.play().catch(() => {});
          } else if (repeatMode === 2 || (audioLab.gapless && audioTracks.length > 1) || audioTracks.length > 1) {
            stepTrack(1);
          } else {
            setIsPlaying(false);
            setIsPaused(true);
          }
        }}
      />

      {/* Minimal Top Utility Bar for Edition Switcher, Media Import & Downloads */}
      <div className="min-h-10 px-3 py-1.5 bg-[#101319] border-b border-white/10 flex flex-wrap items-center justify-between gap-2 shrink-0">
        <div className="flex items-center gap-2.5 text-xs flex-wrap">
          <span className="font-bold text-zinc-100 whitespace-nowrap">
            KPlayer v{updateStatus?.currentVersion ?? APP_VERSION} • R36S
          </span>
          {updateStatus?.updateAvailable ? (
            <button
              type="button"
              onClick={() => openOptionsScreen('update')}
              style={{
                backgroundColor: rgbToRgba(theme.accent, 0.2),
                border: `1px solid ${rgbToRgba(theme.accent, 0.6)}`,
                color: theme.accent,
              }}
              className="px-2 py-0.5 rounded-full text-[11px] font-extrabold whitespace-nowrap cursor-pointer flex items-center gap-1.5 hover:brightness-110 transition-all"
              title="Nova versão pronta na pasta updates/ do GitHub — clique ou pressione SELECT"
            >
              <span
                style={{ backgroundColor: theme.accent }}
                className="w-1.5 h-1.5 rounded-full animate-pulse"
              />
              Atualização v{updateStatus.latestVersion} disponível · SELECT
            </button>
          ) : (
            <button
              type="button"
              onClick={() => openOptionsScreen('update')}
              className="px-2 py-0.5 rounded-full text-[10.5px] font-semibold bg-white/5 text-zinc-400 hover:text-zinc-200 border border-white/10 whitespace-nowrap cursor-pointer transition-colors"
              title="Auto-update monitorando novas versões na pasta updates/ do GitHub"
            >
              Auto-Update · SELECT
            </button>
          )}
        </div>
        <div className="flex items-center gap-1.5 flex-wrap">
          <button
            type="button"
            onClick={() => {
              if (trainerDemoActive) {
                setTrainerDemoActive(false);
              } else {
                setEditionView('r36s');
                setPendingStreamTarget('miniplayer_demo');
                setNoticeReturn(screen === 'notice' ? 'home' : screen);
                setScreen('notice');
              }
            }}
            style={
              trainerDemoActive
                ? {
                    backgroundColor: theme.accent,
                    color: theme.bg,
                    boxShadow: `0 0 12px ${rgbToRgba(theme.accent, 0.4)}`,
                  }
                : {
                    backgroundColor: rgbToRgba(theme.accent, 0.14),
                    border: `1px solid ${rgbToRgba(theme.accent, 0.55)}`,
                    color: theme.accent,
                  }
            }
            className="px-2.5 py-1 rounded-md text-xs font-extrabold hover:brightness-110 transition-all cursor-pointer whitespace-nowrap"
            title="Demonstração interativa do novo Mini-Player KPlayer no jogo (L3 + R3 / F8)"
          >
            {trainerDemoActive ? '✕ Fechar Demo' : 'Demo Mini-Player (L3+R3)'}
          </button>
          <button
            type="button"
            onClick={() => setShowR36sModal(true)}
            style={{
              backgroundColor: theme.accent,
              color: theme.bg,
              boxShadow: `0 0 12px ${rgbToRgba(theme.accent, 0.35)}`,
            }}
            className="px-2.5 py-1 rounded-md text-xs font-bold hover:brightness-110 transition-all cursor-pointer whitespace-nowrap"
          >
            ⬇ Pacote R36S (.zip)
          </button>
          <button
            type="button"
            onClick={() => {
              setEditionView('r36s');
              setShowSitePreview(false);
              setScreen('ai');
            }}
            style={
              screen === 'ai'
                ? { backgroundColor: theme.accent, color: theme.bg }
                : {
                    backgroundColor: rgbToRgba(theme.accent, 0.14),
                    border: `1px solid ${rgbToRgba(theme.accent, 0.45)}`,
                    color: theme.accent,
                  }
            }
            className="px-2.5 py-1 rounded-md text-xs font-bold hover:brightness-110 transition-all cursor-pointer whitespace-nowrap"
            title="Abrir Console IA (NVIDIA Nemotron 3 Ultra)"
          >
            Console IA
          </button>
          <button
            type="button"
            onClick={() => setShowSitePreview(true)}
            className="px-2.5 py-1 rounded-md text-xs font-medium bg-[#1e222c] text-zinc-100 hover:bg-[#282e3b] border border-white/10 transition-colors cursor-pointer whitespace-nowrap"
            title="Visualizar o site completo de download (/site/)"
          >
            Ver Site
          </button>
          <button
            type="button"
            onClick={() => fileInputRef.current?.click()}
            className="px-2.5 py-1 rounded-md text-xs font-medium bg-[#1e222c] text-zinc-100 hover:bg-[#282e3b] border border-white/10 transition-colors cursor-pointer whitespace-nowrap"
          >
            + {tr('Mídias locais', language)} / .LRC
          </button>
          {editionView === 'android' && (
            <div
              className="flex items-center gap-0.5 p-0.5 rounded-md bg-[#181c25] border border-white/10"
              title="Adaptação de tela Android"
            >
              {ANDROID_DISPLAY_MODES.map((mode) => {
                const active = androidDisplayMode === mode.id;
                return (
                  <button
                    key={mode.id}
                    type="button"
                    onClick={() => setAndroidDisplayMode(mode.id)}
                    style={
                      active
                        ? { backgroundColor: theme.accent, color: theme.bg }
                        : undefined
                    }
                    className={`px-2 py-0.5 rounded text-[11px] font-bold whitespace-nowrap cursor-pointer transition-colors ${
                      active ? '' : 'text-zinc-300 hover:text-white'
                    }`}
                  >
                    {mode.id === 'auto' ? `Auto (${stageSize.w}×${stageSize.h})` : mode.short}
                  </button>
                );
              })}
            </div>
          )}
          {editionView !== 'android' && (
            <>
              <div
                className="flex items-center gap-0.5 p-0.5 rounded-md bg-[#181c25] border border-white/10"
                title={tr('Adaptação de tela', language)}
              >
                {R36S_DISPLAY_MODES.map((mode) => {
                  const active = r36sDisplayMode === mode.id;
                  return (
                    <button
                      key={mode.id}
                      type="button"
                      onClick={() => setR36sDisplayMode(mode.id)}
                      style={
                        active
                          ? { backgroundColor: theme.accent, color: theme.bg }
                          : undefined
                      }
                      className={`px-2 py-0.5 rounded text-[11px] font-bold whitespace-nowrap cursor-pointer transition-colors ${
                        active ? '' : 'text-zinc-300 hover:text-white'
                      }`}
                    >
                      {mode.id === 'auto' ? `Auto (${stageSize.w}×${stageSize.h})` : mode.short}
                    </button>
                  );
                })}
              </div>
              <button
                type="button"
                onClick={() => setScreen('welcome')}
                className="px-2.5 py-1 rounded-md text-xs font-medium bg-[#1e222c] text-zinc-200 hover:bg-[#282e3b] border border-white/10 transition-colors cursor-pointer whitespace-nowrap"
                title="Visualizar tela inicial de boas-vindas"
              >
                Boas-vindas
              </button>
              <button
                type="button"
                onClick={() => setBootRunId((n) => n + 1)}
                className="px-2.5 py-1 rounded-md text-xs font-medium bg-[#1e222c] text-zinc-200 hover:bg-[#282e3b] border border-white/10 transition-colors cursor-pointer whitespace-nowrap"
                title="Reproduzir tela de inicialização"
              >
                ↻ Reiniciar
              </button>
              <button
                type="button"
                onClick={() => setShowDeck((v) => !v)}
                className="px-2.5 py-1 rounded-md text-xs font-medium bg-[#1e222c] text-zinc-200 hover:bg-[#282e3b] border border-white/10 transition-colors cursor-pointer whitespace-nowrap"
              >
                {showDeck ? 'Ocultar R36S Deck' : 'Mostrar R36S Deck'}
              </button>
            </>
          )}
        </div>
      </div>

      {/* Main Responsive Stage: R36S (Principal - Adaptativo) / Android (Adaptativo) / Lado a Lado */}
      <div
        ref={stageRef}
        className={`flex-1 min-h-0 flex items-center justify-center gap-4 sm:gap-6 overflow-auto ${
          (r36sDisplayMode === 'auto' && editionView === 'r36s') ||
          (androidDisplayMode === 'auto' && editionView === 'android')
            ? 'p-1.5 sm:p-2.5'
            : 'p-2.5 sm:p-3'
        }`}
      >
        {editionView !== 'android' && (() => {
          const isFluid = r36sDisplayMode === 'auto';
          const presetW = activePreset.width ?? 640;
          const presetH = activePreset.height ?? 480;
          return (
            <div
              className={`flex flex-col items-center gap-1.5 ${
                isFluid
                  ? editionView === 'split'
                    ? 'flex-1 h-full min-w-[300px]'
                    : 'w-full h-full'
                  : 'shrink-0'
              }`}
            >
              {editionView === 'split' && (
                <div className="text-[11px] font-semibold text-zinc-400 shrink-0">
                  {isFluid
                    ? `R36S (Principal · Adaptativo ${stageSize.w}×${stageSize.h} · dArkOS)`
                    : `R36S (Principal · ${presetW}×${presetH} · dArkOS)`}
                </div>
              )}
              <div
                style={
                  isFluid
                    ? undefined
                    : {
                        width: Math.round(presetW * scale),
                        height: Math.round(presetH * scale),
                      }
                }
                className={`relative rounded-[14px] overflow-hidden shadow-[0_24px_80px_rgba(0,0,0,0.75)] ring-2 ring-white/10 ${
                  isFluid ? 'w-full flex-1 min-h-0' : 'shrink-0'
                }`}
              >
                <div
                  style={
                    isFluid
                      ? {
                          width: '100%',
                          height: '100%',
                          backgroundColor: theme.bg,
                          color: theme.text,
                        }
                      : {
                          width: presetW,
                          height: presetH,
                          transform: `scale(${scale})`,
                          transformOrigin: 'top left',
                          backgroundColor: theme.bg,
                          color: theme.text,
                        }
                  }
                  className="kp-screen"
                  ref={screenSurface}
                >
            {/* ==================== ANIMATED BOOT SPLASH SCREEN ==================== */}
            {screen === 'boot' && (
              <BootSplashScreen
                theme={theme}
                lang={language}
                progress={bootProgress}
                stepLabel={bootStep}
                status={bootStatus}
                fadingOut={bootFading}
              />
            )}

            {/* ==================== WELCOME / ONBOARDING (ANIMATED BOOT STYLE v2.1.0) ==================== */}
            {screen === 'welcome' && (
              <div className="w-full h-full relative overflow-hidden flex flex-col items-center justify-center kp-screen-enter">
                <ModernBackdrop theme={theme} />

                {/* Ambient central aura matching Boot Splash */}
                <div
                  className="pointer-events-none absolute left-1/2 top-[128px] -translate-x-1/2 -translate-y-1/2 w-[280px] h-[280px] rounded-full blur-3xl opacity-30 transition-colors duration-500"
                  style={{ backgroundColor: theme.accent }}
                />

                {/* Subtle top-right Terms shortcut micro-pill */}
                <button
                  type="button"
                  onClick={() => {
                    setTermsReturn('welcome');
                    setTermsPage(0);
                    setScreen('terms');
                  }}
                  style={{
                    ...modernPanelStyle(theme, 12),
                    right: 16,
                    top: 14,
                    width: 166,
                    height: 24,
                    color: theme.muted,
                  }}
                  className="absolute z-20 flex items-center justify-center text-[11px] font-medium cursor-pointer hover:brightness-125 transition-all"
                >
                  {tr('Y  Termos de uso', language)}
                </button>

                {/* Animated Boot-style Centerpiece (Sonar rings + Orbiting sparks + Spinning Vinyl) */}
                <div className="relative z-10 flex flex-col items-center justify-center w-full px-4">
                  <div className="relative w-[108px] h-[108px] flex items-center justify-center kp-boot-float">
                    {[0, 0.7, 1.4].map((delay, i) => (
                      <span
                        key={i}
                        className="pointer-events-none absolute inset-2 rounded-full kp-boot-sonar"
                        style={{
                          border: `2px solid ${rgbToRgba(theme.accent, 0.65)}`,
                          animationDelay: `${delay}s`,
                        }}
                      />
                    ))}

                    <span
                      className="pointer-events-none absolute w-[7px] h-[7px] rounded-full kp-boot-orbit"
                      style={{
                        backgroundColor: theme.accent,
                        boxShadow: `0 0 12px ${theme.accent}`,
                      }}
                    />
                    <span
                      className="pointer-events-none absolute w-[5px] h-[5px] rounded-full kp-boot-orbit-rev"
                      style={{
                        backgroundColor: mixRgb(theme.accent, theme.text, 0.45),
                        boxShadow: `0 0 10px ${theme.accent}`,
                      }}
                    />

                    <div
                      className="rounded-full p-1 transition-shadow duration-300"
                      style={{
                        boxShadow: `0 0 32px ${rgbToRgba(theme.accent, 0.42)}`,
                      }}
                    >
                      <VinylArt theme={theme} size={76} spinning={true} />
                    </div>
                  </div>

                  {/* Brand wordmark + v2.0.3 pill + live equalizer */}
                  <div
                    className="mt-2 flex flex-col items-center kp-boot-rise"
                    style={{ animationDelay: '70ms' }}
                  >
                    <h1
                      style={{
                        color: theme.text,
                        textShadow: `0 0 22px ${rgbToRgba(theme.accent, 0.25)}`,
                      }}
                      className="text-[28px] font-extrabold tracking-tight leading-none"
                    >
                      K <span style={{ color: theme.accent }}>PLAYER</span>
                    </h1>

                    <div
                      style={{
                        backgroundColor: mixRgb(theme.elevated, theme.accent, 0.16),
                        border: `1px solid ${rgbToRgba(theme.accent, 0.35)}`,
                        color: theme.accent,
                      }}
                      className="mt-1.5 px-3 py-0.5 rounded-full text-[10px] font-extrabold tracking-wider"
                    >
                      v{latestRelease.version} • R36S
                    </div>
                  </div>

                  <div className="mt-2 kp-boot-rise" style={{ animationDelay: '130ms' }}>
                    <AudioVisualizer theme={theme} bars={24} width={220} height={14} active={true} />
                  </div>

                  {/* Row 0: Slim Unified 6-Language Capsule (2x3) */}
                  <div
                    className="mt-3 w-full flex flex-col items-center kp-boot-rise"
                    style={{ animationDelay: '190ms' }}
                  >
                    <div
                      style={{ color: welcomeFocus === 0 ? theme.accent : theme.muted }}
                      className="text-[10px] font-bold tracking-wider uppercase mb-1.5 transition-colors"
                    >
                      {tr('Idioma', language)} • {LANGUAGE_NAMES[language]}
                    </div>
                    <div
                      style={{
                        ...modernPanelStyle(theme, 16),
                        borderColor:
                          welcomeFocus === 0
                            ? rgbToRgba(theme.accent, 0.65)
                            : themeHairline(theme),
                        boxShadow:
                          welcomeFocus === 0
                            ? `0 0 14px ${rgbToRgba(theme.accent, 0.22)}`
                            : undefined,
                      }}
                      className="w-full max-w-[468px] p-1 grid grid-cols-3 gap-1 items-center transition-all"
                    >
                      {LANGUAGE_NAMES.map((name, idx) => {
                        const chosen = idx === language;
                        return (
                          <button
                            key={name}
                            type="button"
                            onClick={() => {
                              setWelcomeFocus(0);
                              setLanguage(idx as LanguageCode);
                            }}
                            style={
                              chosen
                                ? {
                                    backgroundColor: theme.accent,
                                    color: theme.bg,
                                    boxShadow: `0 0 12px ${rgbToRgba(theme.accent, 0.42)}`,
                                  }
                                : {
                                    backgroundColor: 'transparent',
                                    color: theme.muted,
                                  }
                            }
                            className="h-[26px] rounded-full text-[10.5px] @min-[420px]:text-[11.5px] font-bold flex items-center justify-center cursor-pointer transition-all hover:brightness-115 truncate px-1.5"
                          >
                            {name}
                          </button>
                        );
                      })}
                    </div>
                  </div>

                  {/* Theme selector hidden in v3.0.3 — Original theme locked as default */}

                  {/* Minimal borderless pulsing continue hint (R36S physical button only — no touch) */}
                  <button
                    type="button"
                    onClick={() => {
                      setOnboarded(true);
                      if (!tutorialDone) {
                        setTutorialFromOptions(false);
                        setScreen('tutorial');
                      } else if (lastSeenVersion !== APP_VERSION) {
                        setScreen('changelog');
                      } else {
                        setScreen('home');
                      }
                    }}
                    style={{ color: theme.muted }}
                    className="mt-4 text-[11.5px] font-medium tracking-wide cursor-pointer hover:brightness-125 animate-pulse transition-colors"
                  >
                    {tr('Pressione B para continuar', language)}
                  </button>
                </div>
              </div>
            )}

            {/* ==================== FIRST-RUN COMMANDS TUTORIAL (AND "REVER COMANDOS") ==================== */}
            {screen === 'tutorial' && (
              <div className="w-full h-full relative overflow-hidden flex flex-col">
                <ModernBackdrop theme={theme} />
                <HeaderBar theme={theme} section="COMANDOS" location={locationLabel} />
                <div className="relative z-10 flex-1 min-h-0 px-4 @min-[540px]:px-6 pt-3 pb-3.5 flex flex-col w-full max-w-[780px] mx-auto">
                  <div className="shrink-0">
                    <h2
                      style={{ color: theme.text }}
                      className="text-[20px] @min-[540px]:text-[24px] font-extrabold leading-tight"
                    >
                      {tutorialFromOptions ? 'Comandos do R36S' : 'Bem-vindo! Conheça os Comandos'}
                    </h2>
                    <p style={{ color: theme.muted }} className="text-[12px] mt-0.5">
                      {tutorialFromOptions
                        ? 'Lista completa de comandos do controle · Pressione B ou A para voltar'
                        : 'Tutorial inicial · Você pode rever quando quiser em Opções › Rever comandos'}
                    </p>
                  </div>

                  <div className="mt-2.5 flex-1 min-h-0 overflow-y-auto kp-scroll pr-1 grid grid-cols-1 @min-[680px]:grid-cols-2 gap-1.5 content-start">
                    {[
                      { btn: 'DIR', kb: 'Setas / WASD', desc: 'Navegar menus, listas e avançar/voltar 10s' },
                      { btn: 'B', kb: 'Enter / Z', desc: 'Confirmar, abrir item ou pausar/retomar' },
                      { btn: 'A', kb: 'Backspace / X', desc: 'Voltar à tela anterior ou fechar menu' },
                      { btn: 'X', kb: 'Espaço / C', desc: 'Clima completo (Início), trocar abas ou ocultar OSD' },
                      { btn: 'Y', kb: 'M / V', desc: 'Atualizar listas, trocar cidade ou Opções no início' },
                      { btn: 'L1 / R1', kb: 'Q / E', desc: 'Pesquisar (TV/Séries/Vídeos) ou trocar faixa' },
                      { btn: 'START', kb: 'P', desc: 'Pausar / retomar reprodução rapidamente' },
                      { btn: 'SELECT', kb: 'Tab / O', desc: 'Abrir opções da tela atual e atualizações' },
                    ].map((cmd) => (
                      <div
                        key={cmd.btn}
                        style={{
                          ...modernPanelStyle(theme, 11),
                        }}
                        className="px-3 py-2 flex items-center gap-2.5"
                      >
                        <span
                          style={{
                            backgroundColor: rgbToRgba(theme.accent, 0.18),
                            color: theme.accent,
                            border: `1px solid ${rgbToRgba(theme.accent, 0.45)}`,
                          }}
                          className="px-2 py-1 rounded-lg text-[11.5px] font-extrabold min-w-[64px] text-center shrink-0"
                        >
                          {cmd.btn}
                        </span>
                        <div className="min-w-0">
                          <div style={{ color: theme.text }} className="text-[13px] font-bold leading-snug">
                            {cmd.desc}
                          </div>
                          <div style={{ color: theme.muted }} className="text-[10.5px]">
                            Teclado: {cmd.kb}
                          </div>
                        </div>
                      </div>
                    ))}
                  </div>

                  <button
                    type="button"
                    onClick={() => {
                      if (tutorialFromOptions) {
                        setTutorialFromOptions(false);
                        openOptionsScreen('root');
                      } else {
                        setTutorialDone(true);
                        setScreen(lastSeenVersion !== APP_VERSION ? 'changelog' : 'home');
                      }
                    }}
                    style={{
                      backgroundColor: theme.accent,
                      color: theme.bg,
                      boxShadow: `0 0 18px ${rgbToRgba(theme.accent, 0.35)}`,
                    }}
                    className="mt-3 w-full py-2.5 rounded-xl text-[14px] font-extrabold cursor-pointer hover:brightness-110 transition-all shrink-0"
                  >
                    {tutorialFromOptions
                      ? 'B ou A  •  Voltar às Opções'
                      : 'B  •  Entendi, começar a usar o K PLAYER'}
                  </button>
                </div>
              </div>
            )}

            {/* ==================== ONE-TIME POST-UPDATE CHANGELOG (SHOWN ONCE PER VERSION) ==================== */}
            {screen === 'changelog' && (() => {
              const ver = updateStatus?.currentVersion ?? APP_VERSION;
              const notes =
                updateStatus?.notes && updateStatus.notes.length > 0 && updateStatus.latestVersion === ver
                  ? updateStatus.notes.slice(0, 6)
                  : DEFAULT_CHANGELOG_NOTES;
              const handleDismissChangelog = () => {
                setLastSeenVersion(APP_VERSION);
                try {
                  localStorage.setItem('kp_last_seen_version', JSON.stringify(APP_VERSION));
                } catch {
                  // Ignore storage errors
                }
                setScreen('home');
              };

              return (
                <div className="w-full h-full relative overflow-hidden flex flex-col">
                  <ModernBackdrop theme={theme} />
                  <HeaderBar
                    theme={theme}
                    section="NOVIDADES"
                    location={locationLabel}
                  />
                  <div className="relative z-10 flex-1 min-h-0 px-4 @min-[540px]:px-6 pt-3 pb-4 flex flex-col w-full max-w-[820px] mx-auto">
                    <div className="shrink-0 mb-3 flex items-baseline justify-between gap-2">
                      <div>
                        <h2
                          style={{ color: theme.text }}
                          className="text-[21px] @min-[540px]:text-[25px] font-extrabold leading-tight"
                        >
                          Novidades da versão v{ver}
                        </h2>
                        <p style={{ color: theme.muted }} className="text-[12px] @min-[540px]:text-[13px] mt-0.5">
                          O que mudou nesta atualização • exibido apenas uma vez
                        </p>
                      </div>
                      <span
                        style={{ color: theme.accent }}
                        className="text-[12px] font-extrabold font-mono tabular-nums tracking-wide shrink-0"
                      >
                        v{ver} • R36S
                      </span>
                    </div>

                    {/* Unified single changelog frame */}
                    <div
                      style={{ ...modernPanelStyle(theme, 16) }}
                      className="flex-1 min-h-0 overflow-y-auto kp-scroll px-4 py-2"
                    >
                      {notes.map((item, idx) => (
                        <div
                          key={idx}
                          className="py-3 flex items-start gap-3"
                          style={{
                            borderBottom:
                              idx < notes.length - 1 ? `1px solid ${themeHairline(theme)}` : undefined,
                          }}
                        >
                          <span
                            style={{
                              backgroundColor: theme.accent,
                              boxShadow: `0 0 8px ${rgbToRgba(theme.accent, 0.5)}`,
                            }}
                            className="w-2 h-2 rounded-full mt-1.5 shrink-0"
                          />
                          <div
                            style={{ color: theme.text }}
                            className="text-[13px] @min-[540px]:text-[13.5px] font-semibold leading-snug"
                          >
                            {item}
                          </div>
                        </div>
                      ))}
                    </div>

                    <button
                      type="button"
                      onClick={handleDismissChangelog}
                      style={{
                        backgroundColor: theme.accent,
                        color: theme.bg,
                        boxShadow: `0 0 18px ${rgbToRgba(theme.accent, 0.35)}`,
                      }}
                      className="mt-3 w-full py-2.5 rounded-xl text-[14px] font-extrabold cursor-pointer hover:brightness-110 transition-all shrink-0"
                    >
                      B  •  Continuar para o K PLAYER
                    </button>
                  </div>
                </div>
              );
            })()}

            {/* ==================== TERMS OF USE ==================== */}
            {screen === 'terms' && (
              <div className="w-full h-full relative overflow-hidden flex flex-col">
                <ModernBackdrop theme={theme} />
                <HeaderBar
                  theme={theme}
                  section={tr('Termos de uso', language)}
                  location={locationLabel}
                />
                <div className="relative z-10 flex-1 min-h-0 px-4 @min-[540px]:px-6 pt-3 pb-[54px] flex flex-col w-full max-w-[820px] mx-auto">
                  <h2 style={{ color: theme.text }} className="text-[22px] @min-[540px]:text-[26px] font-extrabold shrink-0">
                    {tr('Termos de uso', language)}
                  </h2>
                  <div
                    style={{ ...modernPanelStyle(theme, 16) }}
                    className="mt-3 flex-1 min-h-0 p-4 @min-[540px]:p-5 flex flex-col justify-between gap-3 overflow-y-auto kp-scroll"
                  >
                    <div>
                      <div style={{ color: theme.accent }} className="text-[17px] @min-[540px]:text-[19px] font-bold mb-2.5">
                        {tr(TERMS_PAGES[termsPage].title, language)}
                      </div>
                      <p style={{ color: theme.text }} className="text-[13px] @min-[540px]:text-[14px] leading-[1.6]">
                        {TERMS_PAGES[termsPage]?.body[language]}
                      </p>
                    </div>
                    <div className="flex items-center justify-between pt-2 shrink-0">
                      <button
                        type="button"
                        onClick={() =>
                          setTermsPage((p) => (p + TERMS_PAGES.length - 1) % TERMS_PAGES.length)
                        }
                        style={{ backgroundColor: theme.elevated, color: theme.text }}
                        className="px-3 py-1 rounded-full text-xs cursor-pointer hover:brightness-110"
                      >
                        ◀
                      </button>
                      <span style={{ color: theme.muted }} className="text-[12px] font-semibold">
                        {termsPage + 1} / {TERMS_PAGES.length}
                      </span>
                      <button
                        type="button"
                        onClick={() => setTermsPage((p) => (p + 1) % TERMS_PAGES.length)}
                        style={{ backgroundColor: theme.elevated, color: theme.text }}
                        className="px-3 py-1 rounded-full text-xs cursor-pointer hover:brightness-110"
                      >
                        ▶
                      </button>
                    </div>
                  </div>
                </div>

                <FooterBar
                  theme={theme}
                  themeIndex={themeIndex}
                  toast={toast}
                  hints={[
                    { key: 'A', label: tr('Voltar', language) },
                    { key: 'DIR', label: `${termsPage + 1} / ${TERMS_PAGES.length}` },
                  ]}
                />
              </div>
            )}

            {/* ==================== TRANSPARENCY / +18 / MINI-PLAYER EXPERIMENTAL NOTICE ==================== */}
            {screen === 'notice' && (() => {
              const isAdultNotice = pendingStreamTarget === 'adult18';
              const isMpInstall = pendingStreamTarget === 'miniplayer_install';
              const isMpUninstall = pendingStreamTarget === 'miniplayer_uninstall';
              const isMpDemo = pendingStreamTarget === 'miniplayer_demo';
              const isMpNotice = isMpInstall || isMpUninstall || isMpDemo;
              const badgeColor = isMpInstall || isMpDemo ? '#f59e0b' : theme.accent;
              return (
                <div className="w-full h-full relative overflow-hidden flex flex-col">
                  <ModernBackdrop theme={theme} />
                  <HeaderBar
                    theme={theme}
                    section={
                      isMpUninstall
                        ? 'DESATIVAR MINI-PLAYER'
                        : isMpNotice
                        ? 'AVISO EXPERIMENTAL'
                        : isAdultNotice
                        ? 'AVISO PRÉVIO +18'
                        : tr('TRANSPARÊNCIA', language)
                    }
                    location={locationLabel}
                  />
                  <div className="relative z-10 flex-1 min-h-0 px-4 @min-[540px]:px-6 pt-3 pb-[54px] flex flex-col w-full max-w-[820px] mx-auto">
                    <div className="flex items-center justify-between gap-2 shrink-0">
                      <div className="min-w-0">
                        <h2 style={{ color: theme.text }} className="text-[19px] @min-[540px]:text-[22px] font-extrabold leading-tight truncate">
                          {isMpUninstall
                            ? 'Remover Mini-Player do Sistema'
                            : isMpDemo
                            ? 'Mini-Player Global (Em Teste)'
                            : isMpInstall
                            ? 'Ativar Mini-Player no Sistema'
                            : isAdultNotice
                            ? 'Desbloquear Seção +18'
                            : tr('Aviso de Transparência', language)}
                        </h2>
                        <div style={{ color: theme.muted }} className="text-[11px] @min-[540px]:text-[11.5px] mt-0.5 truncate">
                          {isMpUninstall
                            ? 'Reverte os arquivos injetados e reinicia o aparelho automaticamente'
                            : isMpNotice
                            ? 'Recurso experimental em teste — leia o aviso de backup e risco antes de continuar'
                            : isAdultNotice
                            ? 'Leia atentamente o aviso prévio e os termos antes de desbloquear no IPTV'
                            : tr('Antes de acessar Rádio Online ou IPTV', language)}
                        </div>
                      </div>
                      <span
                        style={{
                          backgroundColor: isMpInstall || isMpDemo
                            ? 'rgba(245, 158, 11, 0.16)'
                            : mixRgb(theme.elevated, theme.accent, 0.2),
                          color: badgeColor,
                          border: `1px solid ${
                            isMpInstall || isMpDemo
                              ? 'rgba(245, 158, 11, 0.45)'
                              : rgbToRgba(theme.accent, 0.35)
                          }`,
                        }}
                        className="px-2.5 py-1 rounded-full text-[10px] font-bold uppercase tracking-wider shrink-0"
                      >
                        {isMpUninstall
                          ? 'REINICIAR'
                          : isMpNotice
                          ? 'EM TESTE · RISCO'
                          : isAdultNotice
                          ? '+18 RESTRITO'
                          : pendingStreamTarget === 'iptv'
                          ? 'IPTV'
                          : tr('Rádio Online', language)}
                      </span>
                    </div>

                    <div
                      style={{ ...modernPanelStyle(theme, 14) }}
                      className="mt-2.5 flex-1 min-h-0 p-4 flex flex-col justify-between gap-3 overflow-y-auto kp-scroll"
                    >
                      {isMpUninstall ? (
                        <div className="space-y-2.5">
                          <div>
                            <div style={{ color: theme.accent }} className="text-[12.5px] font-bold">
                              1. Reversão completa do Mini-Player no sistema
                            </div>
                            <p style={{ color: theme.text }} className="text-[12px] @min-[540px]:text-[12.5px] leading-[1.52] mt-0.5">
                              Esta ação remove o serviço de áudio em segundo plano, desfaz a injeção em /etc/ld.so.preload e restaura as configurações originais de áudio e do EmulationStation.
                            </p>
                          </div>

                          <div
                            style={{ borderTop: `1px solid ${rgbToRgba(theme.text, 0.08)}` }}
                            className="pt-2"
                          >
                            <div style={{ color: theme.accent }} className="text-[12.5px] font-bold">
                              2. O aparelho será reiniciado automaticamente
                            </div>
                            <p style={{ color: theme.text }} className="text-[12px] @min-[540px]:text-[12.5px] leading-[1.52] mt-0.5">
                              Após desativar no R36S, o console reiniciará automaticamente para limpar o overlay da memória e devolver o sistema ao estado normal.
                            </p>
                          </div>
                        </div>
                      ) : isMpNotice ? (
                        <div className="space-y-2.5">
                          <div>
                            <div style={{ color: '#f59e0b' }} className="text-[12.5px] font-bold">
                              1. Recurso em teste — faça backup antes (por sua conta e risco)
                            </div>
                            <p style={{ color: theme.text }} className="text-[12px] @min-[540px]:text-[12.5px] leading-[1.52] mt-0.5">
                              O Mini-Player Global ainda está em fase de testes e injeta arquivos de sistema (/etc/ld.so.preload, serviço systemd e áudio ALSA/Pulse) que podem ocasionar erros ou instabilidades no seu aparelho. Se você não tiver capacidade de fazer backup completo do cartão SD, NÃO FAÇA — prossiga somente por sua conta e risco.
                            </p>
                          </div>

                          <div
                            style={{ borderTop: `1px solid ${rgbToRgba(theme.text, 0.08)}` }}
                            className="pt-2"
                          >
                            <div style={{ color: theme.accent }} className="text-[12.5px] font-bold">
                              2. Reinicialização automática ao injetar e ao desativar
                            </div>
                            <p style={{ color: theme.text }} className="text-[12px] @min-[540px]:text-[12.5px] leading-[1.52] mt-0.5">
                              {isMpDemo
                                ? 'No console R36S, após injetar o Mini-Player o aparelho reinicia automaticamente para já iniciar com ele ativado (abra com L3+R3). Ao desativar depois, ele também reinicia automaticamente. Aqui no navegador será aberta apenas a demonstração visual.'
                                : 'Após injetar, o console R36S será reiniciado automaticamente para iniciar já com o Mini-Player ativado no sistema inteiro (use L3+R3). Quando você desativar depois nas Opções, o aparelho também reiniciará automaticamente.'}
                            </p>
                          </div>
                        </div>
                      ) : isAdultNotice ? (
                        <div className="space-y-2.5">
                          <div>
                            <div style={{ color: theme.accent }} className="text-[12.5px] font-bold">
                              1. Conteúdo adulto exclusivo para maiores de 18 anos
                            </div>
                            <p style={{ color: theme.text }} className="text-[12px] @min-[540px]:text-[12.5px] leading-[1.52] mt-0.5">
                              Ao desbloquear, você declara ter 18 anos ou mais e concorda em exibir a aba +18 junto ao serviço de IPTV (com escolha entre PornHub e XVideos). Esta seção vem bloqueada por padrão e pode ser bloqueada novamente a qualquer momento nas Opções do IPTV.
                            </p>
                          </div>

                          <div
                            style={{ borderTop: `1px solid ${rgbToRgba(theme.text, 0.08)}` }}
                            className="pt-2"
                          >
                            <div style={{ color: theme.accent }} className="text-[12.5px] font-bold">
                              2. APIs externas (Derfirm/pornhub-api e xvideos_api) e Termos de Uso
                            </div>
                            <p style={{ color: theme.text }} className="text-[12px] @min-[540px]:text-[12.5px] leading-[1.52] mt-0.5">
                              Os vídeos são consultados via APIs públicas externas compatíveis com Derfirm/pornhub-api e xvideos_api. O K PLAYER atua apenas como reprodutor, não hospeda conteúdo próprio e não possui afiliação com provedores de terceiros.
                            </p>
                          </div>
                        </div>
                      ) : (
                        <div className="space-y-2.5">
                          <div>
                            <div style={{ color: theme.accent }} className="text-[12.5px] font-bold">
                              1. {tr('Fontes abertas e agregadores públicos', language)}
                            </div>
                            <p style={{ color: theme.text }} className="text-[12px] @min-[540px]:text-[12.5px] leading-[1.52] mt-0.5">
                              {tr(
                                'Todos os dados de IPTV e Rádio são obtidos de agregadores públicos da internet e fontes abertas (como Radio-Browser e catálogos web públicos). O KPlayer é apenas um reprodutor e não hospeda nem transmite conteúdo próprio.',
                                language
                              )}
                            </p>
                          </div>

                          <div
                            style={{ borderTop: `1px solid ${rgbToRgba(theme.text, 0.08)}` }}
                            className="pt-2"
                          >
                            <div style={{ color: theme.accent }} className="text-[12.5px] font-bold">
                              2. {tr('Você tem direito de colocar seu próprio link', language)}
                            </div>
                            <p style={{ color: theme.text }} className="text-[12px] @min-[540px]:text-[12.5px] leading-[1.52] mt-0.5">
                              {tr(
                                'Com total transparência, você pode inserir seus próprios links e listas .m3u/.m3u8 (pelo teclado virtual ou na pasta iptv_usuario/) e rádios .pls/.m3u (em radios_usuario/) a qualquer momento.',
                                language
                              )}
                            </p>
                          </div>
                        </div>
                      )}

                      <div className="flex flex-wrap items-center gap-2 pt-1 shrink-0">
                        <button
                          type="button"
                          onClick={acceptStreamNotice}
                          style={{
                            backgroundColor: isMpInstall || isMpDemo ? '#f59e0b' : theme.accent,
                            color: isMpInstall || isMpDemo ? '#111827' : theme.bg,
                          }}
                          className="flex-1 min-w-[160px] py-2 px-3 rounded-xl text-[12px] font-extrabold cursor-pointer hover:brightness-110 transition-all"
                        >
                          {isMpUninstall
                            ? 'B • Desativar e reiniciar'
                            : isMpDemo
                            ? 'B • Entendi os riscos e abrir demo'
                            : isMpInstall
                            ? 'B • Assumo os riscos — Injetar e reiniciar'
                            : isAdultNotice
                            ? 'B • Tenho +18 e aceito (Desbloquear)'
                            : `B • ${tr('Concordo e continuar', language)}`}
                        </button>
                        {!isMpNotice && (
                          <button
                            type="button"
                            onClick={() => {
                              setTermsReturn('notice');
                              setTermsPage(isAdultNotice ? 4 : 1);
                              setScreen('terms');
                            }}
                            style={{
                              backgroundColor: theme.elevated,
                              color: theme.text,
                              border: `1px solid ${rgbToRgba(theme.text, 0.12)}`,
                            }}
                            className="py-2 px-3 rounded-xl text-[11.5px] font-bold cursor-pointer hover:brightness-110 transition-all"
                          >
                            Y • {isAdultNotice ? 'Ler Termos +18' : tr('Ler termos completos', language)}
                          </button>
                        )}
                        <button
                          type="button"
                          onClick={() => setScreen(noticeReturn)}
                          style={{
                            backgroundColor: theme.elevated,
                            color: theme.muted,
                          }}
                          className="py-2 px-3 rounded-xl text-[11.5px] font-bold cursor-pointer hover:brightness-110 transition-all"
                        >
                          A • {isMpNotice || isAdultNotice ? 'Cancelar' : tr('Voltar', language)}
                        </button>
                      </div>
                    </div>
                  </div>

                  <FooterBar
                    theme={theme}
                    themeIndex={themeIndex}
                    toast={toast}
                    hints={
                      isMpNotice
                        ? [
                            {
                              key: 'B',
                              label: isMpUninstall
                                ? 'Desativar e reiniciar'
                                : isMpDemo
                                ? 'Entendi e abrir'
                                : 'Injetar e reiniciar',
                            },
                            { key: 'A', label: 'Cancelar' },
                          ]
                        : [
                            {
                              key: 'B',
                              label: isAdultNotice ? 'Tenho +18 e desbloquear' : tr('Concordo e continuar', language),
                            },
                            { key: 'Y', label: isAdultNotice ? 'Termos +18' : tr('Termos de uso', language) },
                            { key: 'A', label: isAdultNotice ? 'Manter bloqueado' : tr('Voltar', language) },
                          ]
                    }
                  />
                </div>
              );
            })()}

            {/* ==================== DASHBOARD / HOME (v2.0.7: WEATHER-REACTIVE HERO + MINI PLAYER TOP + LARGE WEATHER BOTTOM) ==================== */}
            {visualScreen === 'home' && (() => {
              const wxInfo = weatherData
                ? describeWeatherCode(weatherData.current.weatherCode, weatherData.current.isDay)
                : null;
              const weatherHero = getWeatherHomeHero(weatherData, weatherMoodSeed);
              const cityShort = formatWeatherLocationShort(weatherData?.location ?? weatherLocation);
              const todayDaily = weatherData?.daily?.[0];
              const nowTitle = activeRadio
                ? activeRadio.name
                : activeTrack
                ? activeTrack.title
                : tr('Nada tocando', language);
              const nowSub = activeRadio
                ? `${activeRadio.country} • ${tr('AO VIVO', language)}`
                : activeTrack
                ? activeTrack.artist || tr('Reprodução local', language)
                : tr('Pronto para dar o play', language);

              const uiStyle = theme.uiStyle ?? 'original';
              if (uiStyle !== 'original') {
                return (
                  <div className="w-full h-full relative overflow-hidden flex flex-col kp-screen-enter">
                    <ModernBackdrop
                      theme={theme}
                      artUrl={activeTrack?.coverUrl || activeRadio?.favicon || undefined}
                    />
                    <HeaderBar
                      theme={theme}
                      section={tr('Início', language)}
                      location={locationLabel}
                    />
                    <RedesignedHomeView
                      chatRef={chatRef}
                      chatFocus={chatFocus && uiStyle === 'blade'}
                      theme={theme}
                      language={language}
                      dashFocus={dashFocus}
                      setDashFocus={idx => { setChatFocus(false); setDashFocus(idx); }}
                      onOpenHubItem={(i) => {
                        playUiSfx('confirm');
                        openRedesignedHubItem(i);
                      }}
                      onOpenNowPlaying={() => {
                        playUiSfx('confirm');
                        if (activeVideoSrc) setScreen('video');
                        else if (activeTrack?.id.startsWith('podcast-')) {
                          openPodcastPlayerOnMountRef.current = true;
                          setPodcastReturn('home');
                          setScreen('podcast');
                        } else setScreen(activeRadio ? 'radio' : 'music');
                      }}
                      onToggleMiniPlayback={togglePlayPause}
                      miniVideo={activeVideoSrc ? { title: activeVideoTitle, label: activeVideoSrc.startsWith('youtube://') ? 'YouTube' : activeVideoKind === 'iptv' ? 'IPTV' : tr('Vídeo', language) } : null}
                      onOpenPoster={(section) => section === 'news' ? setScreen('news') : openWeatherScreen('auto')}
                      activeTrack={activeTrack}
                      activeRadio={activeRadio}
                      isPlaying={isPlaying}
                      isPaused={isPaused}
                      currentMs={currentMs}
                      durationMs={durationMs}
                      formatTime={formatTime}
                      weatherData={weatherData}
                      weatherMoodSeed={weatherMoodSeed}
                      toast={toast}
                      tileOrder={homeTileOrder}
                      editLayoutMode={homeEditMode}
                      grabbedSlot={homeGrabbedSlot}
                      onToggleGrabSlot={(slot) => {
                        setDashFocus(slot);
                        setHomeGrabbedSlot((cur) => (cur === slot ? null : slot));
                        playUiSfx('confirm');
                      }}
                      onMoveTile={moveHomeTile}
                      onResetTileOrder={resetHomeTileOrder}
                      onExitEditLayout={() => {
                        setHomeEditMode(false);
                        setHomeGrabbedSlot(null);
                        notify(tr('Ordem dos blocos salva', language));
                      }}
                    />
                  </div>
                );
              }

              return (
              <div className="w-full h-full relative overflow-hidden flex flex-col kp-screen-enter">
                <ModernBackdrop theme={theme} />
                <HeaderBar
                  theme={theme}
                  section={tr('DASHBOARD', language)}
                  location={locationLabel}
                />

                <div className="relative z-10 flex-1 min-h-0 px-4 pt-2.5 pb-3 flex flex-col justify-between gap-2.5 overflow-y-auto kp-scroll w-full max-w-[1120px] mx-auto">
                  {/* Top Row: Weather-reactive Hero (or default "Seu som. Sua tela." when Weather is OFF) + Right Widget */}
                  <div className="shrink-0 flex items-center justify-between gap-3">
                    <div className="min-w-0">
                      {weatherHero ? (
                        <>
                          <div className="flex flex-wrap items-baseline gap-x-2 leading-tight">
                            <span
                              style={{ color: theme.text }}
                              className="text-[21px] @min-[520px]:text-[26px] @min-[840px]:text-[30px] font-extrabold tracking-tight"
                            >
                              {weatherHero.headline}
                            </span>
                            <span
                              style={{ color: theme.accent }}
                              className="text-[20px] @min-[520px]:text-[24px] @min-[840px]:text-[28px] font-extrabold tracking-tight tabular-nums"
                            >
                              • {weatherHero.accentSuffix}
                            </span>
                          </div>
                          <p
                            style={{ color: theme.muted }}
                            className="text-[12px] @min-[520px]:text-[13px] mt-0.5 truncate"
                          >
                            {weatherHero.subtitle}
                          </p>
                        </>
                      ) : (
                        <>
                          <div className="flex flex-wrap items-baseline gap-x-2.5 leading-tight">
                            <span style={{ color: theme.text }} className="text-[24px] @min-[520px]:text-[29px] @min-[840px]:text-[33px] font-extrabold tracking-tight">
                              {tr('Seu som.', language)}
                            </span>
                            <span style={{ color: theme.muted }} className="text-[24px] @min-[520px]:text-[29px] @min-[840px]:text-[33px] font-extrabold tracking-tight">
                              {tr('Sua tela.', language)}
                            </span>
                          </div>
                          <p style={{ color: theme.muted }} className="text-[12px] @min-[520px]:text-[13px] mt-0.5 truncate">
                            {tr('Músicas, vídeos, rádios e TV ao vivo num player só.', language)}
                          </p>
                        </>
                      )}
                    </div>

                    {!homeLayoutInverted ? (
                      /* DEFAULT v2.0.6 TOP-RIGHT: Compact Mini Player showing ONLY what's playing */
                      <button
                        type="button"
                        onClick={() => setScreen(activeRadio ? 'radio' : 'music')}
                        style={{
                          ...modernCardStyle(theme, isPlaying && !isPaused, 14, theme.panel),
                        }}
                        className="px-3 py-1.5 flex items-center gap-2.5 shrink-0 max-w-[48%] cursor-pointer transition-all hover:brightness-110 text-left"
                        title="Abrir Player"
                      >
                        <VinylArt
                          theme={theme}
                          size={34}
                          coverUrl={activeTrack?.coverUrl}
                          centerLogoUrl={activeRadio?.favicon || undefined}
                          spinning={isPlaying && !isPaused}
                        />
                        <div className="min-w-0">
                          <div className="flex items-center gap-1.5 leading-none">
                            <span
                              style={{ backgroundColor: isPlaying && !isPaused ? theme.accent : theme.dim }}
                              className={`w-1.5 h-1.5 rounded-full shrink-0 ${isPlaying && !isPaused ? 'animate-pulse' : ''}`}
                            />
                            <span
                              style={{ color: isPlaying ? theme.accent : theme.dim }}
                              className="text-[9.5px] font-extrabold tracking-wider uppercase whitespace-nowrap"
                            >
                              {isPlaying
                                ? !isPaused
                                  ? 'Reproduzindo'
                                  : tr('PAUSADO', language)
                                : 'Mini Player'}
                            </span>
                          </div>
                          <div
                            style={{ color: theme.text }}
                            className="text-[12.5px] @min-[520px]:text-[13.5px] font-extrabold truncate max-w-[135px] @min-[520px]:max-w-[185px] mt-0.5"
                          >
                            {nowTitle}
                          </div>
                        </div>
                      </button>
                    ) : (
                      /* INVERTED TOP-RIGHT: Compact Open-Meteo Weather Widget (Button X) */
                      <button
                        type="button"
                        onClick={() => openWeatherScreen('auto')}
                        style={{
                          ...modernCardStyle(theme, false, 14, theme.panel),
                        }}
                        className="px-3 py-1.5 flex items-center gap-2 shrink-0 max-w-[46%] cursor-pointer transition-all hover:brightness-110 text-right"
                        title="Abrir Clima (botão X)"
                      >
                        <div className="flex items-center justify-center shrink-0">
                          <WeatherGlyph
                            kind={wxInfo?.icon ?? 'partly-day'}
                            size={22}
                            color={theme.accent}
                          />
                        </div>
                        <div className="min-w-0">
                          {weatherData ? (
                            <>
                              <div className="flex items-baseline justify-end gap-1.5 leading-none">
                                <span
                                  style={{ color: theme.text }}
                                  className="text-[16px] @min-[520px]:text-[18px] font-extrabold tabular-nums"
                                >
                                  {Math.round(weatherData.current.temp)}°C
                                </span>
                                <span style={{ color: theme.accent }} className="text-[10px] font-extrabold shrink-0">
                                  X
                                </span>
                              </div>
                              <div
                                style={{ color: theme.muted }}
                                className="text-[10.5px] @min-[520px]:text-[11px] truncate max-w-[125px] @min-[520px]:max-w-[165px] mt-0.5"
                              >
                                {cityShort || wxInfo?.label}
                              </div>
                            </>
                          ) : (
                            <>
                              <div className="flex items-center justify-end gap-1 leading-none">
                                <span style={{ color: theme.text }} className="text-[12px] font-bold whitespace-nowrap">
                                  Clima
                                </span>
                                <span style={{ color: theme.accent }} className="text-[10px] font-extrabold">
                                  X
                                </span>
                              </div>
                              <div style={{ color: theme.muted }} className="text-[10px] truncate mt-0.5">
                                {weatherLoading ? 'Carregando...' : 'Definir local'}
                              </div>
                            </>
                          )}
                        </div>
                      </button>
                    )}
                  </div>

                  {/* Adaptive Category Card Area (Original Grid + 4 Redesigned Secret UI Styles) */}
                  {(() => {
                    const homeCards = [
                      {
                        kind: 'media',
                        spriteCol: 0,
                        tag: tr('LRC & Cinema', language),
                        name: tr('Músicas e Vídeos', language),
                        desc: tr('Áudio, vídeo e letras', language),
                      },
                      {
                        kind: 'folder',
                        spriteCol: 2,
                        tag: 'Gerenciador',
                        name: tr('Arquivos', language),
                        desc: 'Raiz, Editor, .sh e 7-Zip',
                      },
                      {
                        kind: 'radio',
                        spriteCol: 3,
                        tag: tr('Radio Browser', language),
                        name: tr('Rádio Online', language),
                        desc: tr('Estações do mundo', language),
                      },
                      {
                        kind: 'podcast',
                        spriteCol: -3,
                        tag: 'Áudio Online',
                        name: 'Podcasts',
                        desc: tr('Episódios e busca', language),
                      },
                      {
                        kind: 'iptv',
                        spriteCol: 4,
                        tag: tr('TV Online', language),
                        name: tr('IPTV', language),
                        desc: tr('Canais ao vivo', language),
                      },
                      {
                        kind: 'news',
                        spriteCol: -1,
                        tag: tr('Brasil · Ao vivo', language),
                        name: tr('Notícias & Placar', language),
                        desc: tr('Últimas do dia e jogos', language),
                      },
                      {
                        kind: 'smarthome',
                        spriteCol: -2,
                        tag: 'Tuya Smart IoT',
                        name: tr('Casa Smart', language),
                        desc: tr('Luzes, tomadas e sensores', language),
                      },
                      { kind: 'weather', spriteCol: -1, tag: 'Open-Meteo', name: tr('Clima', language), desc: 'Previsão 5 dias' },
                      { kind: 'wifi', spriteCol: -1, tag: 'Wi-Fi', name: tr('Transferência Wi-Fi', language), desc: tr('Arquivos', language) },
                      { kind: 'options', spriteCol: -4, tag: 'Sistema', name: tr('Opções', language), desc: 'Clima, Idioma, Update' },
                    ] as const;

                    const uiStyle = theme.uiStyle ?? 'original';

                    if (uiStyle === 'hifi') {
                      const activeCard = homeCards[dashFocus] ?? homeCards[0];
                      return (
                        <div className="grid grid-cols-1 @min-[480px]:grid-cols-[1.15fr_1fr] gap-2.5 flex-1 min-h-0 items-stretch">
                          {/* Hi-Fi Vertical Source Rail */}
                          <div className="flex flex-col justify-between gap-1.5">
                            {homeCards.map((cardItem, i) => {
                              const focused = i === dashFocus;
                              return (
                                <button
                                  key={cardItem.kind}
                                  type="button"
                                  onMouseEnter={() => setDashFocus(i)}
                                  onClick={() => {
                                    playUiSfx('confirm');
                                    openDashboardCard(i);
                                  }}
                                  style={modernCardStyle(theme, focused, 6, theme.panel)}
                                  className="px-2.5 py-1.5 flex items-center justify-between gap-2 text-left cursor-pointer transition-all"
                                >
                                  <div className="flex items-center gap-2 min-w-0">
                                    <span
                                      style={{
                                        color: focused ? theme.accent : theme.dim,
                                      }}
                                      className="text-[10px] font-mono font-bold tabular-nums shrink-0"
                                    >
                                      0{i + 1}
                                    </span>
                                    <span
                                      style={{ color: focused ? theme.text : theme.muted }}
                                      className="text-[13px] font-extrabold truncate"
                                    >
                                      {cardItem.name}
                                    </span>
                                  </div>
                                  <span
                                    style={{ color: focused ? theme.accent : theme.dim }}
                                    className="text-[9.5px] font-bold uppercase tracking-wider shrink-0"
                                  >
                                    {cardItem.tag}
                                  </span>
                                </button>
                              );
                            })}
                          </div>

                          {/* Hi-Fi Analog Spotlight + VU Console */}
                          <button
                            type="button"
                            onClick={() => {
                              playUiSfx('confirm');
                              openDashboardCard(dashFocus);
                            }}
                            style={modernPanelStyle(theme, 8)}
                            className="p-3.5 flex flex-col justify-between text-left cursor-pointer transition-all hover:brightness-105"
                          >
                            <div className="flex items-start justify-between gap-2">
                              <div
                                style={{
                                  width: 44,
                                  height: 44,
                                  borderRadius: 8,
                                  backgroundColor: rgbToRgba(theme.accent, 0.16),
                                  border: `1px solid ${rgbToRgba(theme.accent, 0.4)}`,
                                }}
                                className="flex items-center justify-center shrink-0"
                              >
                                {activeCard.spriteCol === -1 ? (
                                  <Newspaper style={{ color: theme.accent }} className="w-6 h-6" />
                                ) : activeCard.spriteCol === -2 ? (
                                  <Lightbulb style={{ color: theme.accent }} className="w-6 h-6" />
                                ) : (
                                  <KpSprite
                                    sheet="categorias"
                                    col={activeCard.spriteCol}
                                    themeIndex={effectiveThemeIndex}
                                    size={26}
                                  />
                                )}
                              </div>
                              <span
                                style={{
                                  backgroundColor: theme.accent,
                                  color: theme.accentFg ?? theme.bg,
                                  borderRadius: 4,
                                }}
                                className="px-2 py-0.5 text-[9.5px] font-black uppercase tracking-wider"
                              >
                                CH 0{dashFocus + 1} · {activeCard.tag}
                              </span>
                            </div>

                            <div className="my-2">
                              <div
                                style={{ color: theme.text }}
                                className="text-[19px] font-black tracking-tight leading-tight"
                              >
                                {activeCard.name}
                              </div>
                              <div
                                style={{ color: theme.muted }}
                                className="text-[11.5px] mt-1 leading-snug"
                              >
                                {activeCard.desc}
                              </div>
                            </div>

                            <div className="pt-2 border-t" style={{ borderColor: rgbToRgba(theme.accent, 0.2) }}>
                              <div className="flex items-center justify-between mb-1.5">
                                <span
                                  style={{ color: theme.dim }}
                                  className="text-[9px] font-mono uppercase tracking-widest"
                                >
                                  VU LEVEL
                                </span>
                                <span
                                  style={{ color: theme.accent }}
                                  className="text-[10px] font-extrabold uppercase"
                                >
                                  B · Abrir
                                </span>
                              </div>
                              <AudioVisualizer
                                theme={theme}
                                bars={24}
                                active={isPlaying && !isPaused}
                                width={196}
                                height={16}
                              />
                            </div>
                          </button>
                        </div>
                      );
                    }

                    return (
                      <div className="grid grid-cols-2 @min-[520px]:grid-cols-5 gap-2 @min-[520px]:gap-2.5 flex-1 content-center">
                        {homeCards.map((cardItem, i) => {
                          const focused = i === dashFocus % ORIGINAL_HOME_COUNT;
                          const isSolidFocus =
                            focused &&
                            (uiStyle === 'blade' ||
                              uiStyle === 'editorial' ||
                              uiStyle === 'cinema');
                          const accentFg = theme.accentFg ?? theme.bg;
                          const tileRadius =
                            uiStyle === 'blade'
                              ? 4
                              : uiStyle === 'editorial'
                              ? 6
                              : uiStyle === 'cinema'
                              ? 18
                              : 16;
                          const gradTop = mixRgb(theme.elevated, theme.accent, focused ? 0.22 : 0.1);
                          const tileStyle: React.CSSProperties =
                            uiStyle === 'blade'
                              ? focused
                                ? {
                                    borderRadius: tileRadius,
                                    border: `2px solid ${theme.accent}`,
                                    backgroundColor: theme.accent,
                                    boxShadow: `0 0 0 1px ${theme.accent}`,
                                  }
                                : {
                                    borderRadius: tileRadius,
                                    border: `1px solid ${rgbToRgba(theme.text, 0.12)}`,
                                    backgroundColor: theme.panel,
                                  }
                              : uiStyle === 'editorial'
                              ? focused
                                ? {
                                    borderRadius: tileRadius,
                                    border: `2px solid ${theme.text}`,
                                    backgroundColor: theme.accent,
                                    boxShadow: '3px 3px 0 rgba(22, 21, 20, 0.85)',
                                  }
                                : {
                                    borderRadius: tileRadius,
                                    border: `1px solid ${rgbToRgba(theme.text, 0.16)}`,
                                    backgroundColor: theme.panel,
                                  }
                              : uiStyle === 'cinema'
                              ? focused
                                ? {
                                    borderRadius: tileRadius,
                                    border: `1.5px solid ${rgbToRgba(theme.text, 0.36)}`,
                                    background: `linear-gradient(145deg, ${theme.accent} 0%, ${mixRgb(theme.accent, theme.bg, 0.35)} 100%)`,
                                    boxShadow: `0 10px 26px ${rgbToRgba(theme.accent, 0.42)}`,
                                  }
                                : {
                                    borderRadius: tileRadius,
                                    border: `1px solid ${rgbToRgba(theme.text, 0.13)}`,
                                    background: `linear-gradient(160deg, ${rgbToRgba(theme.elevated, 0.72)} 0%, ${rgbToRgba(theme.panel, 0.58)} 100%)`,
                                  }
                              : {
                                  borderRadius: tileRadius,
                                  border: focused
                                    ? `2px solid ${theme.accent}`
                                    : `1px solid ${themeHairline(theme)}`,
                                  background: `linear-gradient(180deg, ${gradTop} 0%, ${theme.panel} 100%)`,
                                  boxShadow: focused
                                    ? `0 6px 22px ${rgbToRgba(theme.accent, 0.38)}`
                                    : undefined,
                                };

                          const titleColor = isSolidFocus ? accentFg : theme.text;
                          const subColor = isSolidFocus ? rgbToRgba(accentFg, 0.78) : theme.muted;
                          const tagColor = isSolidFocus ? accentFg : theme.accent;
                          const arrowColor = isSolidFocus ? accentFg : focused ? theme.accent : theme.dim;
                          const iconTint = isSolidFocus ? accentFg : theme.accent;

                          return (
                            <button
                              key={cardItem.kind}
                              type="button"
                              onMouseEnter={() => setDashFocus(i)}
                              onClick={() => {
                                playUiSfx('confirm');
                                openDashboardCard(i);
                              }}
                              style={tileStyle}
                              className={`relative text-left p-2.5 @min-[520px]:p-3 min-h-[86px] @min-[520px]:min-h-[96px] @min-[820px]:min-h-[112px] flex flex-col justify-between cursor-pointer kp-tile-anim active:scale-[0.98] ${
                                focused ? '-translate-y-[2px]' : 'hover:-translate-y-[1px]'
                              }`}
                            >
                              <div className="flex items-start gap-2 @min-[520px]:gap-2.5">
                                <div
                                  style={{
                                    width: 36,
                                    height: 36,
                                    borderRadius: uiStyle === 'blade' ? 3 : uiStyle === 'editorial' ? 5 : 12,
                                    backgroundColor: isSolidFocus
                                      ? rgbToRgba(accentFg, 0.14)
                                      : rgbToRgba(theme.bg, 0.65),
                                    border: `1px solid ${
                                      isSolidFocus
                                        ? rgbToRgba(accentFg, 0.25)
                                        : mixRgb(theme.panel, theme.text, 0.09)
                                    }`,
                                  }}
                                  className="flex items-center justify-center shrink-0"
                                >
                                  {cardItem.kind === 'weather' ? (
                                    <CloudSun style={{ color: iconTint }} className="w-5 h-5" />
                                  ) : cardItem.kind === 'wifi' ? (
                                    <Wifi style={{ color: iconTint }} className="w-5 h-5" />
                                  ) : cardItem.kind === 'podcast' ? (
                                    <Mic style={{ color: iconTint }} className="w-5 h-5" />
                                  ) : cardItem.kind === 'options' ? (
                                    <SlidersHorizontal style={{ color: iconTint }} className="w-5 h-5" />
                                  ) : cardItem.spriteCol === -1 ? (
                                    <Newspaper style={{ color: iconTint }} className="w-5 h-5" />
                                  ) : cardItem.spriteCol === -2 ? (
                                    <Lightbulb style={{ color: iconTint }} className="w-5 h-5" />
                                  ) : (
                                    <KpSprite
                                      sheet="categorias"
                                      col={cardItem.spriteCol}
                                      themeIndex={isSolidFocus ? (uiStyle === 'blade' ? 2 : 0) : effectiveThemeIndex}
                                      size={24}
                                    />
                                  )}
                                </div>
                                <div className="min-w-0 flex-1 pt-0.5">
                                  <div
                                    style={{ color: tagColor }}
                                    className="text-[10px] @min-[520px]:text-[10.5px] font-bold leading-tight truncate pr-4"
                                  >
                                    {cardItem.tag}
                                  </div>
                                </div>
                                <div className="absolute right-2.5 top-2.5 @min-[520px]:right-3 @min-[520px]:top-3">
                                  <TileArrow color={arrowColor} size={11} />
                                </div>
                              </div>

                              <div className="mt-2">
                                <div
                                  style={{ color: titleColor }}
                                  className="text-[15.5px] @min-[520px]:text-[17px] font-extrabold leading-tight truncate"
                                >
                                  {cardItem.name}
                                </div>
                                <div style={{ color: subColor }} className="text-[10.5px] truncate mt-0.5">
                                  {cardItem.desc}
                                </div>
                              </div>
                            </button>
                          );
                        })}
                      </div>
                    );
                  })()}

                  {/* Bottom Large Area: DEFAULT = Large Open-Meteo Weather Card | INVERTED = Full Now Playing Player */}
                  {!homeLayoutInverted ? (
                    <button
                      type="button"
                      onClick={() => openWeatherScreen('auto')}
                      style={{
                        ...modernPanelStyle(theme, 18),
                      }}
                      className="w-full min-h-[106px] @min-[520px]:min-h-[120px] px-4 @min-[520px]:px-5 py-3 flex items-center justify-between gap-4 shrink-0 text-left cursor-pointer transition-all hover:brightness-105"
                      title="Abrir aplicativo completo de Clima (botão X)"
                    >
                      {weatherData ? (
                        <>
                          <div className="flex items-center gap-3.5 @min-[520px]:gap-4 min-w-0">
                            <div
                              style={{
                                backgroundColor: rgbToRgba(theme.accent, 0.14),
                                border: `1px solid ${rgbToRgba(theme.accent, 0.3)}`,
                              }}
                              className="w-[54px] h-[54px] @min-[520px]:w-[62px] @min-[520px]:h-[62px] rounded-2xl flex items-center justify-center shrink-0"
                            >
                              <WeatherGlyph
                                kind={wxInfo?.icon ?? 'partly-day'}
                                size={36}
                                color={theme.accent}
                              />
                            </div>
                            <div className="min-w-0">
                              <div className="flex items-baseline gap-2.5">
                                <span
                                  style={{ color: theme.text }}
                                  className="text-[32px] @min-[520px]:text-[38px] font-black leading-none tabular-nums"
                                >
                                  {Math.round(weatherData.current.temp)}°C
                                </span>
                                {todayDaily && (
                                  <span style={{ color: theme.muted }} className="text-[12px] font-bold tabular-nums">
                                    ↑{Math.round(todayDaily.tempMax)}° ↓{Math.round(todayDaily.tempMin)}°
                                  </span>
                                )}
                              </div>
                              <div
                                style={{ color: theme.text }}
                                className="text-[14.5px] @min-[520px]:text-[16px] font-extrabold truncate mt-1"
                              >
                                {cityShort || 'Clima Atual'}
                              </div>
                              <div style={{ color: theme.muted }} className="text-[12px] truncate">
                                {wxInfo?.label} · Sensação {Math.round(weatherData.current.apparentTemp)}°C
                              </div>
                            </div>
                          </div>

                          <div className="flex flex-col items-end justify-between gap-2 shrink-0 text-right">
                            <span
                              style={{
                                backgroundColor: rgbToRgba(theme.accent, 0.18),
                                color: theme.accent,
                                border: `1px solid ${rgbToRgba(theme.accent, 0.4)}`,
                              }}
                              className="px-2.5 py-1 rounded-lg text-[11px] font-extrabold whitespace-nowrap"
                            >
                              X • Clima completo
                            </span>
                            <div style={{ color: theme.muted }} className="text-[11.5px] tabular-nums hidden @min-[480px]:block">
                              Umid. {Math.round(weatherData.current.humidity)}% · Vento {Math.round(weatherData.current.windSpeed)} km/h
                            </div>
                          </div>
                        </>
                      ) : (
                        <div className="flex items-center justify-between gap-4 w-full">
                          <div className="flex items-center gap-3.5 min-w-0">
                            <div
                              style={{
                                backgroundColor: rgbToRgba(theme.accent, 0.14),
                                border: `1px solid ${rgbToRgba(theme.accent, 0.3)}`,
                              }}
                              className="w-[52px] h-[52px] rounded-2xl flex items-center justify-center shrink-0"
                            >
                              <WeatherGlyph kind="partly-day" size={32} color={theme.accent} />
                            </div>
                            <div className="min-w-0">
                              <div style={{ color: theme.accent }} className="text-[10.5px] font-extrabold uppercase tracking-wider">
                                OPEN-METEO • CLIMA
                              </div>
                              <div style={{ color: theme.text }} className="text-[16px] @min-[520px]:text-[18px] font-extrabold truncate mt-0.5">
                                {weatherLoading ? 'Carregando previsão do tempo...' : 'Configure sua localização do clima'}
                              </div>
                              <div style={{ color: theme.muted }} className="text-[12px] truncate">
                                Pressione X para usar localização por IP ou pesquisar cidade manualmente
                              </div>
                            </div>
                          </div>
                          <span
                            style={{ backgroundColor: theme.accent, color: theme.bg }}
                            className="px-3 py-1.5 rounded-xl text-[11.5px] font-extrabold shrink-0"
                          >
                            X • Configurar
                          </span>
                        </div>
                      )}
                    </button>
                  ) : (
                    /* INVERTED BOTTOM: Full Now Playing Card */
                    <div
                      style={{
                        ...modernPanelStyle(theme, 18),
                      }}
                      className="w-full min-h-[100px] @min-[520px]:min-h-[112px] px-3.5 @min-[520px]:px-4 py-2 flex items-center justify-between gap-2 shrink-0"
                    >
                      <button
                        type="button"
                        onClick={() => setScreen(activeRadio ? 'radio' : 'music')}
                        className="flex items-center gap-3 @min-[520px]:gap-4 min-w-0 flex-1 text-left cursor-pointer"
                      >
                        <VinylArt
                          theme={theme}
                          size={72}
                          coverUrl={activeTrack?.coverUrl}
                          centerLogoUrl={activeRadio?.favicon || undefined}
                          spinning={isPlaying && !isPaused}
                        />
                        <div className="min-w-0 flex-1">
                          <div
                            style={{ color: isPlaying ? theme.accent : theme.dim }}
                            className="text-[10px] @min-[520px]:text-[10.5px] font-bold tracking-wider uppercase"
                          >
                            {isPlaying
                              ? !isPaused
                                ? tr('TOCANDO AGORA', language)
                                : tr('PAUSADO', language)
                              : tr('NADA TOCANDO', language)}
                          </div>
                          <div
                            style={{ color: theme.text }}
                            className="text-[15.5px] @min-[520px]:text-[18px] font-extrabold truncate leading-snug mt-0.5"
                          >
                            {nowTitle}
                          </div>
                          <div style={{ color: theme.muted }} className="text-[12px] truncate">
                            {nowSub}
                          </div>
                          <div className="mt-1.5 hidden @min-[440px]:block overflow-hidden max-w-full">
                            <AudioVisualizer
                              theme={theme}
                              bars={28}
                              width={180}
                              height={13}
                              active={isPlaying && !isPaused}
                            />
                          </div>
                        </div>
                      </button>

                      <div className="flex items-center justify-center gap-2 @min-[520px]:gap-3 pl-2 pr-0.5 shrink-0">
                        <TransportSkipButton
                          theme={theme}
                          direction="prev"
                          size={28}
                          onClick={() => stepTrack(-1)}
                          title="Anterior"
                        />
                        <PlayDisc
                          theme={theme}
                          size={42}
                          playing={isPlaying && !isPaused}
                          onClick={togglePlayPause}
                          title="Reproduzir / Pausar"
                        />
                        <TransportSkipButton
                          theme={theme}
                          direction="next"
                          size={28}
                          onClick={() => stepTrack(1)}
                          title="Próxima"
                        />
                      </div>
                    </div>
                  )}
                </div>

                <FooterBar
                  theme={theme}
                  themeIndex={effectiveThemeIndex}
                  toast={toast}
                  hints={[
                    { key: 'DIR', label: 'Navegar' },
                    { key: 'B', label: 'Abrir' },
                    { key: 'X', label: 'Clima' },
                    { key: 'Y', label: 'Opções' },
                    { key: 'SELECT', label: 'Menu' },
                  ]}
                />
              </div>
              );
            })()}

            {/* ==================== LIBRARY / FILE BROWSER (v2.0.6: FULL-SCREEN, LARGER FONTS, TYPING SEARCH) ==================== */}
            {visualScreen === 'library' && (
              <div className="w-full h-full relative overflow-hidden flex flex-col">
                <ModernBackdrop theme={theme} />
                <HeaderBar
                  theme={theme}
                  section={
                    libLocationsView
                      ? tr('ARQUIVOS', language)
                      : tr('Músicas e Vídeos', language).toUpperCase()
                  }
                  location={locationLabel}
                />

                <div className="relative z-10 flex-1 min-h-0 px-4 pt-2.5 pb-3 flex flex-col w-full max-w-[1040px] mx-auto">
                  {/* Top Library Filter + Typing Search Banner */}
                  <div
                    style={{ ...modernPanelStyle(theme, 14) }}
                    className="px-3.5 py-2.5 flex flex-col gap-2 shrink-0"
                  >
                    <div className="flex flex-wrap items-center justify-between gap-2 min-w-0">
                      <div className="flex items-center gap-2.5 min-w-0">
                        <KpSprite sheet="categorias" col={2} themeIndex={themeIndex} size={24} />
                        <span style={{ color: theme.text }} className="text-[15px] @min-[520px]:text-[16px] font-extrabold truncate">
                          {libFavoritesOnly
                            ? tr('Minhas favoritas', language)
                            : libLocationsView
                            ? tr('Escolha o local das suas mídias', language)
                            : libFilter === 2
                            ? 'Meus Vídeos'
                            : tr('Pastas: /roms(2)/bgmusic e /roms(2)/videos', language)}
                        </span>
                      </div>

                      {!libLocationsView && (
                        <div className="flex items-center gap-1.5 w-full @min-[520px]:w-auto">
                          <input
                            type="text"
                            value={libSearchQuery}
                            onChange={(e) => {
                              setLibSearchQuery(e.target.value);
                              setLibSelected(0);
                            }}
                            placeholder={
                              libFilter === 2
                                ? 'Pesquisar vídeo digitando...'
                                : 'Pesquisar arquivo ou música...'
                            }
                            style={{
                              backgroundColor: rgbToRgba(theme.elevated, 0.95),
                              color: theme.text,
                              border: `1px solid ${libSearchQuery ? theme.accent : themeHairline(theme)}`,
                            }}
                            className="flex-1 @min-[520px]:w-[220px] px-3 py-1 rounded-lg text-[12.5px] outline-none"
                          />
                          {libSearchQuery && (
                            <button
                              type="button"
                              onClick={() => setLibSearchQuery('')}
                              style={{
                                backgroundColor: rgbToRgba(theme.elevated, 0.9),
                                color: theme.muted,
                                border: `1px solid ${themeHairline(theme)}`,
                              }}
                              className="px-2.5 py-1 rounded-lg text-[12px] font-bold cursor-pointer"
                            >
                              ×
                            </button>
                          )}
                        </div>
                      )}
                    </div>

                    <div className="flex flex-wrap items-center gap-1.5 @min-[520px]:gap-2">
                      {(['Todos', 'Músicas', 'Vídeos'] as const).map((tab, i) => {
                        const activeTab = i === libFilter;
                        return (
                          <button
                            key={tab}
                            type="button"
                            onClick={() => {
                              setLibFilter(i as 0 | 1 | 2);
                              setLibSelected(0);
                            }}
                            style={{
                              ...modernPillStyle(theme, activeTab),
                              height: 26,
                            }}
                            className="px-3.5 @min-[520px]:min-w-[92px] text-[12.5px] font-bold cursor-pointer transition-all"
                          >
                            {tr(tab, language)}
                          </button>
                        );
                      })}
                      <button
                        type="button"
                        onClick={() => fileInputRef.current?.click()}
                        style={{ backgroundColor: theme.elevated, color: theme.accent }}
                        className="ml-auto px-3 h-[26px] rounded-full text-[12px] font-bold cursor-pointer hover:brightness-110 whitespace-nowrap"
                      >
                        + {tr('Importar do dispositivo', language)}
                      </button>
                    </div>
                  </div>

                  {/* Locations View OR Full Scrollable Files List */}
                  <div className="mt-2.5 flex-1 min-h-0 overflow-y-auto kp-scroll pr-1 space-y-2">
                    {libLocationsView ? (
                      [
                        {
                          name: tr('Músicas (SD1)', language),
                          path: '/roms/bgmusic',
                          action: () => {
                            setLibFilter(1);
                            setLibLocationsView(false);
                          },
                        },
                        {
                          name: tr('Músicas (SD2)', language),
                          path: '/roms2/bgmusic',
                          action: () => {
                            setLibFilter(1);
                            setLibLocationsView(false);
                          },
                        },
                        {
                          name: tr('Vídeos (SD1)', language),
                          path: '/roms/videos',
                          action: () => {
                            setLibFilter(2);
                            setLibLocationsView(false);
                          },
                        },
                        {
                          name: tr('Vídeos (SD2)', language),
                          path: '/roms2/videos',
                          action: () => {
                            setLibFilter(2);
                            setLibLocationsView(false);
                          },
                        },
                      ].map((loc, idx) => {
                        const focus = idx === libLocationSelected;
                        return (
                          <button
                            key={loc.name}
                            type="button"
                            onMouseEnter={() => setLibLocationSelected(idx)}
                            onClick={loc.action}
                            style={{
                              ...modernCardStyle(theme, focus, 11, theme.panel),
                              height: 66,
                            }}
                            className="w-full px-4 flex items-center justify-between cursor-pointer text-left transition-all"
                          >
                            <div className="flex items-center gap-3.5 min-w-0">
                              <KpSprite sheet="categorias" col={2} themeIndex={themeIndex} size={28} />
                              <div className="min-w-0">
                                <div style={{ color: theme.text }} className="text-[16.5px] @min-[520px]:text-[18px] font-extrabold truncate">
                                  {loc.name}
                                </div>
                                <div style={{ color: theme.muted }} className="text-[12.5px] truncate">
                                  {loc.path}
                                </div>
                              </div>
                            </div>
                            <span style={{ color: theme.accent }} className="text-[14px] font-bold shrink-0 pl-2">
                              {tr('Abrir', language)}
                            </span>
                          </button>
                        );
                      })
                    ) : filteredLibrary.length === 0 ? (
                      <div className="py-12 text-center px-6">
                        <div style={{ color: theme.text }} className="text-[20px] font-bold">
                          {libSearchQuery
                            ? 'Nenhum arquivo encontrado para a pesquisa'
                            : tr('Nenhuma mídia neste filtro', language)}
                        </div>
                        <div style={{ color: theme.muted }} className="text-[13.5px] mt-2">
                          {libSearchQuery
                            ? 'Tente digitar outro termo ou limpe a busca acima.'
                            : tr('A volta. Esquerda/direita muda o filtro. Y atualiza.', language)}
                        </div>
                        <button
                          type="button"
                          onClick={() => (libSearchQuery ? setLibSearchQuery('') : fileInputRef.current?.click())}
                          style={{
                            backgroundColor: theme.accent,
                            color: theme.bg,
                            boxShadow: `0 0 16px ${rgbToRgba(theme.accent, 0.4)}`,
                          }}
                          className="mt-4 px-5 py-2 rounded-full text-[13.5px] font-bold cursor-pointer"
                        >
                          {libSearchQuery ? 'Limpar pesquisa' : `+ ${tr('Importar do dispositivo', language)}`}
                        </button>
                      </div>
                    ) : (
                      filteredLibrary.map((item, realIdx) => {
                        const focus = realIdx === libSelected;
                        const resumeInfo = item.kind === 'video' ? watchHistory[item.name] : undefined;
                        return (
                          <button
                            key={item.id}
                            type="button"
                            onMouseEnter={() => setLibSelected(realIdx)}
                            onClick={() => {
                              playMediaTrack(item);
                              if (item.kind === 'audio') setScreen('music');
                            }}
                            style={{
                              ...modernCardStyle(theme, focus, 10, theme.panel),
                              height: 54,
                            }}
                            className="w-full px-3.5 flex items-center justify-between text-left cursor-pointer transition-all"
                          >
                            <div className="flex items-center gap-3.5 min-w-0">
                              <KpSprite
                                sheet="categorias"
                                col={item.kind === 'audio' ? 0 : 1}
                                themeIndex={themeIndex}
                                size={26}
                              />
                              <div className="min-w-0">
                                <div style={{ color: theme.text }} className="text-[16px] font-bold truncate">
                                  {item.name}
                                </div>
                                <div style={{ color: theme.dim }} className="text-[11.5px] flex items-center gap-1.5 truncate">
                                  <span>
                                    {item.kind === 'audio' ? tr('Áudio', language) : tr('Vídeo', language)}
                                    {item.lyrics ? ' · LRC' : ''}
                                  </span>
                                  {resumeInfo && (
                                    <span style={{ color: theme.accent }} className="font-bold tabular-nums">
                                      · Continuar em {formatTime(resumeInfo.sec * 1000)}
                                    </span>
                                  )}
                                </div>
                              </div>
                            </div>
                            <span style={{ color: theme.muted }} className="text-[13px] font-semibold shrink-0 pl-2">
                              {formatBytes(item.sizeBytes)}
                            </span>
                          </button>
                        );
                      })
                    )}
                  </div>

                  {!libLocationsView && (
                    <div style={{ color: theme.dim }} className="pt-1.5 text-[12px] font-semibold shrink-0">
                      {filteredLibrary.length ? libSelected + 1 : 0} / {filteredLibrary.length}
                    </div>
                  )}
                </div>

                <FooterBar
                  theme={theme}
                  themeIndex={effectiveThemeIndex}
                  toast={toast}
                  hints={
                    libLocationsView
                      ? [
                          { key: 'DIR', label: 'Navegar' },
                          { key: 'B', label: 'Abrir pasta' },
                          { key: 'A', label: 'Voltar' },
                        ]
                      : [
                          { key: 'DIR', label: 'Navegar' },
                          { key: 'B', label: 'Tocar' },
                          { key: 'X', label: 'Buscar' },
                          { key: 'Y', label: 'Favoritar' },
                          { key: 'A', label: 'Voltar' },
                        ]
                  }
                />
              </div>
            )}

            {/* ==================== MUSIC PLAYER (ADAPTIVE MODERN SKIN + REDESIGNED HTML UI) ==================== */}
            {visualScreen === 'music' && (theme.uiStyle && theme.uiStyle !== 'original' ? (
              <div className="w-full h-full relative overflow-hidden flex flex-col kp-screen-enter">
                <ModernBackdrop theme={theme} artUrl={activeTrack?.coverUrl || undefined} />
                <HeaderBar
                  theme={theme}
                  section={tr('Músicas', language)}
                  location={locationLabel}
                />
                <RedesignedMusicView
                  theme={theme}
                  language={language}
                  activeTrack={activeTrack}
                  audioTracks={activeYtAudioId && ytMusicQueue.length > 0 ? ytMusicQueue : audioTracks}
                  audioPanel={audioPanel}
                  setAudioPanel={setAudioPanel}
                  queueCursor={queueCursor}
                  setQueueCursor={setQueueCursor}
                  activeLyricIndex={activeLyricIndex}
                  isPlaying={isPlaying}
                  isPaused={isPaused}
                  currentMs={currentMs}
                  durationMs={durationMs}
                  volume={bgAudioVolume}
                  formatTime={formatTime}
                  onTogglePlayPause={togglePlayPause}
                  onStepTrack={stepTrack}
                  repeatMode={repeatMode}
                  shuffled={shuffle}
                  favorite={Boolean(activeTrack && favoriteTrackSet.has(activeTrack.id))}
                  onCycleRepeat={() => setRepeatMode((r) => ((r + 1) % 3) as RepeatMode)}
                  onToggleShuffle={() => setShuffle((value) => !value)}
                  onToggleFavorite={() => { if (activeTrack) toggleFavoriteTrackById(activeTrack.id); }}
                  onSeekRatio={(ratio) => {
                    if (!durationMs) return;
                    const nextMs = Math.round(ratio * durationMs);
                    seekAudioMs(nextMs);
                  }}
                  onPlayTrack={playMediaTrack}
                  toast={toast}
                />
              </div>
            ) : (
              <div className="w-full h-full relative overflow-hidden flex flex-col">
                <ModernBackdrop theme={theme} />
                <HeaderBar
                  theme={theme}
                  section={tr('MÚSICAS', language)}
                  location={locationLabel}
                />

                <div className="relative z-10 flex-1 min-h-0 px-4 pt-2.5 pb-[52px] flex flex-col gap-2.5 w-full max-w-[1160px] mx-auto">
                  {/* Main Split: Album Metadata + Lyrics/Queue/Folder */}
                  <div className="flex-1 min-h-0 grid grid-cols-1 @min-[540px]:grid-cols-[minmax(216px,36%)_1fr] gap-3 overflow-hidden">
                    {/* Left Album & Metadata Card */}
                    <div
                      style={{
                        ...modernPanelStyle(theme, 16),
                      }}
                      className="p-3 flex flex-row @min-[540px]:flex-col items-center gap-3 @min-[540px]:gap-0 @min-[540px]:justify-center overflow-y-auto kp-scroll"
                    >
                      <VinylArt
                        theme={theme}
                        size={108}
                        coverUrl={activeTrack?.coverUrl}
                        spinning={isPlaying && !isPaused && !activeRadio}
                      />

                      <div className="min-w-0 flex-1 @min-[540px]:flex-none @min-[540px]:w-full @min-[540px]:mt-2.5 flex flex-col @min-[540px]:items-center">
                        <div
                          style={{ color: theme.text }}
                          className="text-[15px] @min-[540px]:text-[16px] font-extrabold @min-[540px]:text-center leading-tight line-clamp-2 w-full"
                        >
                          {activeTrack?.title ?? tr('Pronto para dar o play', language)}
                        </div>
                        <div
                          style={{ color: theme.accent }}
                          className="mt-1 text-[12px] font-semibold truncate w-full @min-[540px]:text-center"
                        >
                          {activeTrack?.artist ?? tr('Artista não informado', language)}
                        </div>
                        <div
                          style={{ color: theme.muted }}
                          className="text-[11px] truncate w-full @min-[540px]:text-center"
                        >
                          {activeTrack?.album ?? tr('Áudio local', language)}
                        </div>

                        <div className="mt-2 hidden @min-[540px]:flex justify-center max-w-full overflow-hidden">
                          <AudioVisualizer
                            theme={theme}
                            bars={26}
                            width={184}
                            height={15}
                            active={isPlaying && !isPaused && !activeRadio}
                          />
                        </div>

                        <div
                          style={{ backgroundColor: themeHairline(theme) }}
                          className="hidden @min-[540px]:block w-full h-[1px] my-2"
                        />

                        <div style={{ color: theme.text }} className="text-[10.5px] @min-[540px]:text-[11px] w-full truncate mt-1 @min-[540px]:mt-0">
                          {activeTrack?.format ?? 'AUDIO'} • {formatBytes(activeTrack?.sizeBytes ?? 0)} •{' '}
                          {formatTime(durationMs)}
                        </div>
                        <div style={{ color: theme.muted }} className="text-[10.5px] @min-[540px]:text-[11px] w-full truncate mt-0.5 hidden @min-[540px]:block">
                          {activeTrack?.sampleRate
                            ? `${(activeTrack.sampleRate / 1000).toFixed(1)} kHz • ${activeTrack.channels ?? 2} ${tr('canais', language)}`
                            : tr('Analisando dados técnicos...', language)}
                        </div>
                        {activeTrack?.bitrateKbps && (
                          <div style={{ color: theme.accent }} className="text-[11px] font-semibold w-full truncate mt-0.5 hidden @min-[540px]:block">
                            {activeTrack.bitrateKbps} kbps
                          </div>
                        )}
                      </div>
                    </div>

                    {/* Right Switchable Panel: Letras / Fila / Pasta */}
                    <div
                      style={{
                        ...modernPanelStyle(theme, 16),
                      }}
                      className="p-3 flex flex-col min-h-0 overflow-hidden"
                    >
                      <div className="grid grid-cols-3 gap-2 shrink-0">
                        {(['Letras', 'Fila', 'Pasta'] as const).map((tab, i) => {
                          const activeTab = i === audioPanel;
                          return (
                            <button
                              key={tab}
                              type="button"
                              onClick={() => setAudioPanel(i as 0 | 1 | 2)}
                              style={{
                                ...modernPillStyle(theme, activeTab),
                                height: 28,
                              }}
                              className="text-[12.5px] @min-[520px]:text-[13px] font-bold cursor-pointer transition-all"
                            >
                              {tr(tab, language)}
                            </button>
                          );
                        })}
                      </div>

                      {audioPanel === 0 ? (
                        <div className="flex-1 min-h-0 flex flex-col mt-3 overflow-hidden">
                          <div
                            style={{ color: theme.accent }}
                            className="text-[10px] font-bold tracking-wider uppercase shrink-0"
                          >
                            {activeTrack?.lyrics?.length
                              ? tr('LETRAS SINCRONIZADAS', language)
                              : tr('LETRAS', language)}
                          </div>
                          {activeTrack?.lyrics?.length ? (
                            <div className="flex-1 flex flex-col items-center justify-center gap-4 px-3 text-center">
                              <div style={{ color: theme.muted }} className="text-[13.5px] min-h-[20px]">
                                {activeLyricIndex > 0 ? activeTrack.lyrics[activeLyricIndex - 1].text : ''}
                              </div>
                              <div
                                style={{ color: theme.text }}
                                className="text-[18px] @min-[700px]:text-[22px] font-extrabold leading-snug"
                              >
                                {activeLyricIndex >= 0
                                  ? activeTrack.lyrics[activeLyricIndex].text
                                  : tr('Aguardando a letra...', language)}
                              </div>
                              <div style={{ color: theme.muted }} className="text-[13.5px] min-h-[20px]">
                                {activeLyricIndex + 1 < activeTrack.lyrics.length
                                  ? activeTrack.lyrics[activeLyricIndex + 1].text
                                  : ''}
                              </div>
                            </div>
                          ) : (
                            <div className="flex-1 flex flex-col items-center justify-center text-center px-4">
                              <div style={{ color: theme.text }} className="text-[16px] font-bold">
                                {tr('Letras indisponíveis', language)}
                              </div>
                              <div style={{ color: theme.muted }} className="text-[12px] mt-2">
                                {tr('Use um .lrc com o mesmo nome do áudio.', language)}
                              </div>
                            </div>
                          )}
                        </div>
                      ) : (
                        <div className="flex-1 min-h-0 flex flex-col mt-2.5 overflow-hidden">
                          <div className="flex items-center justify-between gap-2 mb-2 shrink-0">
                            <div style={{ color: theme.muted }} className="text-[11px] truncate">
                              {audioPanel === 2
                                ? '/roms/bgmusic  ·  /roms2/bgmusic'
                                : `${audioTracks.length} ${tr('Músicas', language).toLowerCase()} · Reordenar / Remover`}
                            </div>
                            {audioPanel === 1 && (
                              <button
                                type="button"
                                onClick={() => setPlaylistsModalOpen(true)}
                                style={{ color: theme.accent }}
                                className="text-[10.5px] font-bold hover:underline cursor-pointer shrink-0 whitespace-nowrap"
                              >
                                Playlists (.m3u)
                              </button>
                            )}
                          </div>
                          <div className="flex-1 min-h-0 space-y-1.5 overflow-y-auto kp-scroll pr-1">
                            {audioTracks.map((t, idx) => {
                              const focus = idx === queueCursor;
                              const isCur = activeTrack?.id === t.id;
                              return (
                                <div
                                  key={t.id}
                                  onMouseEnter={() => setQueueCursor(idx)}
                                  onClick={() => playMediaTrack(t)}
                                  role="button"
                                  tabIndex={0}
                                  onKeyDown={(e) => {
                                    if (e.key === 'Enter' || e.key === ' ') {
                                      e.preventDefault();
                                      playMediaTrack(t);
                                    }
                                  }}
                                  style={{
                                    ...modernCardStyle(theme, focus, 8, theme.panel),
                                    height: 41,
                                  }}
                                  className="w-full px-2.5 flex items-center gap-2 text-left cursor-pointer transition-all"
                                >
                                  <span
                                    style={{ color: isCur ? theme.accent : theme.muted }}
                                    className="w-4 h-4 flex items-center justify-center shrink-0"
                                  >
                                    {isCur ? (
                                      <svg width="12" height="12" viewBox="0 0 12 12" fill="currentColor" className="block">
                                        <rect x="1.5" y="4" width="2" height="7" rx="1" />
                                        <rect x="5" y="1" width="2" height="10" rx="1" />
                                        <rect x="8.5" y="3" width="2" height="8" rx="1" />
                                      </svg>
                                    ) : (
                                      <svg width="11" height="11" viewBox="0 0 12 12" fill="currentColor" className="block">
                                        <path d="M3 2.2C3 1.7 3.6 1.4 4 1.7L9.8 5.5C10.2 5.8 10.2 6.2 9.8 6.5L4 10.3C3.6 10.6 3 10.3 3 9.8V2.2Z" />
                                      </svg>
                                    )}
                                  </span>
                                  <div className="min-w-0 flex-1">
                                    <div
                                      style={{ color: isCur ? theme.accent : theme.text }}
                                      className="text-[13px] font-semibold truncate"
                                    >
                                      {t.title}
                                    </div>
                                    <div style={{ color: theme.muted }} className="text-[10px] truncate">
                                      {isCur ? tr('Em reprodução', language) : tr('B  Reproduzir', language)}
                                    </div>
                                  </div>
                                  {audioPanel === 1 && (
                                    <div className="flex items-center gap-1 shrink-0" onClick={(e) => e.stopPropagation()}>
                                      <button
                                        type="button"
                                        onClick={() => moveQueueTrack(t.id, -1)}
                                        style={{ color: theme.muted }}
                                        className="px-1.5 py-0.5 text-[11px] font-bold hover:text-white cursor-pointer"
                                        title="Mover para cima (L2)"
                                      >
                                        ↑
                                      </button>
                                      <button
                                        type="button"
                                        onClick={() => moveQueueTrack(t.id, 1)}
                                        style={{ color: theme.muted }}
                                        className="px-1.5 py-0.5 text-[11px] font-bold hover:text-white cursor-pointer"
                                        title="Mover para baixo (R2)"
                                      >
                                        ↓
                                      </button>
                                      <button
                                        type="button"
                                        onClick={() => removeQueueTrack(t.id)}
                                        className="px-1.5 py-0.5 text-[11px] font-bold text-rose-400 hover:text-rose-300 cursor-pointer"
                                        title="Remover da fila (Y)"
                                      >
                                        ×
                                      </button>
                                    </div>
                                  )}
                                </div>
                              );
                            })}
                          </div>
                        </div>
                      )}
                    </div>
                  </div>

                  {/* Adaptive Bottom Transport Bar */}
                  <div
                    style={{
                      ...modernPanelStyle(theme, 14),
                      minHeight: 56,
                    }}
                    className="w-full px-3 py-1.5 grid grid-cols-1 @min-[540px]:grid-cols-[minmax(146px,26%)_1fr_minmax(130px,24%)] items-center gap-2 shrink-0"
                  >
                    {/* Left column: Up Next */}
                    <div
                      style={{ borderRight: `1px solid ${themeHairline(theme)}` }}
                      className="hidden @min-[540px]:flex items-center gap-2.5 pr-2.5 h-[40px] min-w-0"
                    >
                      <div
                        style={{
                          backgroundColor: mixRgb(theme.elevated, theme.accent, 0.16),
                          color: theme.accent,
                        }}
                        className="w-[34px] h-[34px] rounded-[10px] flex items-center justify-center shrink-0"
                      >
                        <svg width="14" height="14" viewBox="0 0 16 16" fill="currentColor" className="block">
                          <path d="M4.5 2.7C4.5 2.1 5.2 1.8 5.7 2.1L13.1 7.4C13.5 7.7 13.5 8.3 13.1 8.6L5.7 13.9C5.2 14.2 4.5 13.9 4.5 13.3V2.7Z" />
                        </svg>
                      </div>
                      <div className="min-w-0">
                        <div style={{ color: theme.accent }} className="text-[9px] font-bold tracking-wider leading-tight">
                          {tr('A SEGUIR', language)}
                        </div>
                        <div style={{ color: theme.text }} className="text-[11.5px] font-semibold truncate leading-tight mt-0.5">
                          {upNextTrack ? upNextTrack.title : tr('Fim da fila', language)}
                        </div>
                      </div>
                    </div>

                    {/* Center Transport + Progress */}
                    <div className="flex flex-col items-center justify-center px-1 @min-[540px]:px-3 gap-1.5">
                      <div className="flex items-center justify-center gap-4">
                        <TransportSkipButton
                          theme={theme}
                          direction="prev"
                          size={24}
                          onClick={() => stepTrack(-1)}
                          title="Anterior"
                        />
                        <PlayDisc
                          theme={theme}
                          size={30}
                          playing={isPlaying && !isPaused}
                          onClick={togglePlayPause}
                          title="Reproduzir / Pausar"
                        />
                        <TransportSkipButton
                          theme={theme}
                          direction="next"
                          size={24}
                          onClick={() => stepTrack(1)}
                          title="Próxima"
                        />
                      </div>
                      <div className="w-full flex items-center justify-center gap-2">
                        <span
                          style={{ color: theme.muted }}
                          className="text-[9.5px] tabular-nums min-w-[28px] text-right leading-none"
                        >
                          {formatTime(currentMs)}
                        </span>
                        <div
                          style={{ backgroundColor: mixRgb(theme.elevated, theme.text, 0.14) }}
                          className="flex-1 h-[4px] rounded-full relative cursor-pointer"
                          onClick={(e) => {
                            if (!audioRef.current || !durationMs) return;
                            const rect = e.currentTarget.getBoundingClientRect();
                            const ratio = Math.max(0, Math.min(1, (e.clientX - rect.left) / rect.width));
                            audioRef.current.currentTime = (ratio * durationMs) / 1000;
                          }}
                        >
                          <div
                            style={{
                              width: `${durationMs > 0 ? Math.min(100, (currentMs / durationMs) * 100) : 0}%`,
                              backgroundColor: theme.accent,
                            }}
                            className="h-full rounded-full relative"
                          >
                            <span
                              style={{ backgroundColor: theme.text }}
                              className="absolute right-0 top-1/2 -translate-y-1/2 translate-x-1/2 w-[8px] h-[8px] rounded-full shadow"
                            />
                          </div>
                        </div>
                        <span
                          style={{ color: theme.muted }}
                          className="text-[9.5px] tabular-nums min-w-[28px] text-left leading-none"
                        >
                          {formatTime(durationMs)}
                        </span>
                      </div>
                    </div>

                    {/* Right column: Format pill + file size */}
                    <div
                      style={{ borderLeft: `1px solid ${themeHairline(theme)}` }}
                      className="hidden @min-[540px]:flex items-center justify-end gap-2 pl-2.5 h-[40px] min-w-0"
                    >
                      <span
                        style={{
                          backgroundColor: mixRgb(theme.elevated, theme.accent, 0.16),
                          color: theme.accent,
                        }}
                        className="px-2.5 py-0.5 rounded-full text-[10px] font-bold tracking-wide shrink-0"
                      >
                        {activeTrack?.format ?? 'AUDIO'}
                      </span>
                      <span style={{ color: theme.text }} className="text-[11px] font-medium tabular-nums truncate">
                        {formatBytes(activeTrack?.sizeBytes ?? 0)}
                      </span>
                    </div>
                  </div>
                </div>

                <FooterBar
                  theme={theme}
                  themeIndex={themeIndex}
                  toast={toast}
                  hints={[
                    { key: 'A', label: tr('Voltar', language) },
                    { key: 'Y', label: tr('Letras', language) },
                    { key: 'X', label: tr('Fila / Pasta', language) },
                    { key: 'SELECT', label: tr('Opções', language) },
                  ]}
                />
              </div>
            ))}

            {/* ==================== VIDEO & IPTV PLAYER ==================== */}
            {activeVideoSrc && (
              <div className={visualScreen === 'video' ? 'absolute inset-0 z-20' :
                visualScreen === 'home' && theme.uiStyle === 'blade' ? 'absolute top-[58px] right-5 z-20 overflow-hidden rounded pointer-events-none' : 'hidden'}
                style={visualScreen === 'home' && theme.uiStyle === 'blade' ? {
                  width: 'calc(max(108px, 34% - 8.16px) - 16px)',
                  height: 'calc(clamp(76px, 26cqh, 144px) - 40px)',
                } : undefined}>
              <VideoScreen
                ref={videoScreenRef}
                theme={theme}
                themeIndex={themeIndex}
                lang={language}
                location={locationLabel}
                title={activeVideoTitle}
                src={activeVideoSrc}
                fallbackUrls={activeVideoFallbacks}
                isLive={activeVideoLive}
                sectionLabel={activeVideoSection}
                fit={videoFit}
                rate={playbackRate}
                brightnessPct={brightnessPct}
                paused={isPaused}
                showOsd={showVideoOsd}
                compact={screen !== 'video'}
                initialPositionSec={!activeVideoLive ? (watchHistory[activeVideoTitle]?.sec ?? 0) : 0}
                onProgressReport={reportActiveVideoProgress}
                onCycleRate={setPlaybackRate}
                onCycleFit={setVideoFit}
                onStepBrightness={stepBrightness}
                onTogglePause={() => setIsPaused((p) => !p)}
                onSeekDelta={(sec) => {
                  if (videoRef.current) {
                    videoRef.current.currentTime = Math.max(0, videoRef.current.currentTime + sec);
                  }
                }}
                onToggleOsd={() => setShowVideoOsd((v) => !v)}
                onBack={() => {
                  if (theme.uiStyle === 'blade') {
                    setScreen('home');
                    return;
                  }
                  setIsPaused(true);
                  setActiveVideoSrc('');
                  setScreen(
                    prevScreen === 'iptv'
                      ? 'iptv'
                      : prevScreen === 'youtube'
                      ? 'youtube'
                      : prevScreen === 'filemanager'
                      ? 'filemanager'
                      : prevScreen === 'news'
                      ? 'news'
                      : 'library'
                  );
                }}
                onOpenOptions={() => {
                  setOptionsContext('video');
                  setOptionsInitialSection('video_opts');
                  setPrevScreen('video');
                  setScreen('options');
                }}
                onEnded={() => {
                  if (repeatMode === 1 && videoRef.current) {
                    videoRef.current.currentTime = 0;
                    videoRef.current.play().catch(() => {});
                  } else {
                    setIsPaused(true);
                  }
                }}
                videoRefExternal={videoRef}
              />
              </div>
            )}

            {/* ==================== ONLINE RADIO (ADAPTIVE MODERN SKIN) ==================== */}
            {visualScreen === 'youtube' && (
              <YouTubeScreen
                ref={youtubeRef}
                theme={theme}
                language={language}
                locationLabel={locationLabel}
                toast={toast}
                onBack={() => setScreen('home')}
                onOpenGlobalOptions={() => openOptionsScreen()}
                onPlayMusic={(tracksList: YtTrack[], startIdx: number) => {
                  const mapped: MediaTrack[] = tracksList.map((t) => ({
                    id: `yt-${t.id}`,
                    name: t.title,
                    title: t.title,
                    artist: t.artist || 'YouTube Music',
                    album: 'YouTube Music',
                    coverUrl: t.thumbnail,
                    kind: 'audio',
                    format: 'YT MUSIC',
                    sizeBytes: 0,
                    durationMs: 0,
                    folder: 'YouTube Music',
                    url: `youtube://${t.id}`,
                  }));
                  setYtMusicQueue(mapped);
                  const chosen = mapped[Math.max(0, Math.min(startIdx, mapped.length - 1))];
                  if (chosen) playMediaTrack(chosen);
                }}
                onPlayVideo={(track: YtTrack) => {
                  playMediaTrack({
                    id: `ytv-${track.id}`,
                    name: track.title,
                    title: track.title,
                    artist: track.artist || 'YouTube',
                    album: 'YouTube',
                    coverUrl: track.thumbnail,
                    kind: 'video',
                    format: 'YOUTUBE',
                    sizeBytes: 0,
                    durationMs: 0,
                    folder: 'YouTube',
                    url: `youtube://${track.id}`,
                  });
                }}
              />
            )}

            {visualScreen === 'ai' && (
              <AiConsoleScreen
                ref={aiRef}
                theme={theme}
                language={language}
                locationLabel={locationLabel}
                toast={toast}
                onBack={() => setScreen('home')}
              />
            )}

            {visualScreen === 'podcast' && (
              <PodcastScreen
                ref={podcastRef}
                theme={theme}
                language={language}
                locationLabel={locationLabel}
                toast={toast}
                onBack={() => setScreen(podcastReturn)}
                activeEpisode={
                  !activeVideoSrc && activeTrack?.id.startsWith('podcast-')
                    ? {
                        id: activeTrack.id,
                        title: activeTrack.title,
                        show: activeTrack.album,
                        artist: activeTrack.artist,
                        artwork: activeTrack.coverUrl,
                        url: activeTrack.url,
                        paused: isPaused,
                      }
                    : null
                }
                currentMs={currentMs}
                durationMs={durationMs}
                onSeekDelta={(deltaSec) => seekAudioMs(currentMs + deltaSec * 1000)}
                onSeekTo={(ms) => seekAudioMs(ms)}
                onTogglePlayback={togglePlayPause}
                onPlay={(episode, showTitle) => {
                  if (!episode.url) return;
                  playMediaTrack({
                    id: `podcast-${episode.id}`,
                    name: episode.title,
                    title: episode.title,
                    artist: episode.artist || showTitle,
                    album: showTitle,
                    coverUrl: episode.artwork,
                    kind: 'audio',
                    format: 'PODCAST',
                    sizeBytes: 0,
                    durationMs: 0,
                    folder: 'Podcasts',
                    url: `/api/stream?url=${encodeURIComponent(episode.url)}`,
                  });
                }}
              />
            )}

            {visualScreen === 'radio' && (() => {
              const onAir = Boolean(activeRadio && isPlaying && !isPaused);
              const featured = activeRadio ?? selectedRadio;
              const modern = Boolean(theme.uiStyle && theme.uiStyle !== 'original');
              const tune = (direction: -1 | 1) => {
                const count = visibleRadioStations.length;
                if (!count) return;
                const index = visibleRadioStations.findIndex((station) => station.url === featured?.url);
                const next = index < 0 ? (direction > 0 ? 0 : count - 1) : (index + direction + count) % count;
                setRadioSelected(next);
                playRadioStation(visibleRadioStations[next]);
              };
              const toggleStation = () => {
                if (activeRadio) togglePlayPause();
                else if (selectedRadio) playRadioStation(selectedRadio);
              };
              return (
                <div className="w-full h-full relative overflow-hidden flex flex-col">
                  <ModernBackdrop theme={theme} />
                  <HeaderBar
                    theme={theme}
                    section={tr('RÁDIO ONLINE', language)}
                    location={locationLabel}
                  />
                  <button type="button" className="relative z-10 self-end px-3 py-1 text-xs" style={{ color: theme.accent }}
                    onClick={() => { setPodcastReturn('radio'); setScreen('podcast'); }}>
                    Podcasts
                  </button>

                  <div className={`relative z-10 flex-1 min-h-0 px-3 pt-2.5 pb-[52px] grid grid-cols-1 gap-3 overflow-hidden w-full max-w-[1160px] mx-auto ${modern ? 'grid-rows-[auto_minmax(0,1fr)] @min-[540px]:grid-cols-[minmax(0,1fr)_clamp(160px,35%,246px)] @min-[540px]:grid-rows-[minmax(0,1fr)]' : '@min-[540px]:grid-cols-[minmax(216px,35%)_1fr]'}`}>
                    <div
                      style={{
                        ...modernPanelStyle(theme, 16),
                      }}
                      className={`p-2.5 @min-[540px]:p-3 flex flex-row @min-[540px]:flex-col items-center justify-between gap-2.5 @min-[540px]:gap-2 overflow-y-auto kp-scroll ${modern ? '@min-[540px]:col-start-2 @min-[540px]:row-start-1' : ''}`}
                    >
                      <div className="shrink-0">
                        <VinylArt
                          theme={theme}
                          size={72}
                          spinning={onAir}
                          pulse={onAir}
                          centerLogoUrl={featured?.favicon || undefined}
                        />
                      </div>

                      <span
                        style={{
                          backgroundColor: onAir ? theme.accent : theme.elevated,
                          color: onAir ? theme.bg : theme.muted,
                        }}
                        className="hidden @min-[540px]:inline-flex px-3.5 h-[19px] rounded-full items-center justify-center text-[10px] font-bold tracking-wider shrink-0"
                      >
                        {activeRadio ? tr('AO VIVO', language) : tr('RÁDIO ONLINE', language)}
                      </span>

                      <div className="min-w-0 flex-1 @min-[540px]:flex-none @min-[540px]:w-full @min-[540px]:text-center px-0.5">
                        <div style={{ color: theme.text }} className={`font-extrabold truncate ${modern ? 'text-base @min-[540px]:text-xl' : 'text-[14px] @min-[540px]:text-[16px]'}`}>
                          {featured?.name ?? tr('Estação online', language)}
                        </div>
                        <div style={{ color: theme.muted }} className="text-[10.5px] @min-[540px]:text-[11px] truncate mt-0.5">
                          {featured?.tags || featured?.country || 'Internet'}
                        </div>
                        <div
                          style={{
                            backgroundColor: mixRgb(theme.elevated, theme.accent, 0.16),
                            color: theme.accent,
                          }}
                          className="mt-1.5 py-0.5 px-2.5 rounded-full text-[10px] @min-[540px]:text-[11px] font-bold truncate inline-block max-w-full"
                        >
                          {featured?.codec || 'STREAM'} • {featured?.bitrate ?? 0} kbps
                        </div>
                      </div>

                      <div className="hidden @min-[540px]:flex justify-center max-w-full overflow-hidden shrink-0">
                        <AudioVisualizer
                          theme={theme}
                          bars={modern ? 16 : 26}
                          width={modern ? 108 : 164}
                          height={modern ? 19 : 12}
                          active={onAir}
                        />
                      </div>

                      {modern ? (
                        <div className="grid grid-cols-3 gap-1.5 shrink-0 @min-[540px]:w-full">
                          {[
                            { label: 'Estação anterior', icon: SkipBack, action: () => tune(-1) },
                            { label: onAir ? 'Pausar' : 'Tocar', icon: onAir ? Pause : Play, action: toggleStation },
                            { label: 'Próxima estação', icon: SkipForward, action: () => tune(1) },
                          ].map(({ label, icon: Icon, action }, index) => (
                            <button type="button" key={index} aria-label={tr(label, language)} title={tr(label, language)}
                              onClick={action} disabled={index === 1 ? !featured : !visibleRadioStations.length}
                              className="grid min-h-8 place-items-center rounded px-2 disabled:opacity-50"
                              style={{
                                background: index === 1 ? theme.accent : theme.elevated,
                                color: index === 1 ? theme.accentFg ?? theme.bg : theme.text,
                              }}>
                              <Icon size={16} />
                            </button>
                          ))}
                        </div>
                      ) : <div className="flex items-center justify-center gap-2 @min-[540px]:gap-3.5 shrink-0">
                        <TransportSkipButton
                          theme={theme}
                          direction="prev"
                          size={26}
                          onClick={() => stepTrack(-1)}
                          title="Estação anterior"
                        />
                        <PlayDisc
                          theme={theme}
                          size={38}
                          playing={onAir}
                          onClick={() => {
                            if (activeRadio) togglePlayPause();
                            else if (selectedRadio) playRadioStation(selectedRadio);
                          }}
                        />
                        <TransportSkipButton
                          theme={theme}
                          direction="next"
                          size={26}
                          onClick={() => stepTrack(1)}
                          title="Próxima estação"
                        />
                      </div>}

                      <button
                        type="button"
                        onClick={() => selectedRadio && playRadioStation(selectedRadio)}
                        style={{
                          backgroundColor: theme.elevated,
                          color: activeRadio ? theme.accent : theme.muted,
                        }}
                        className="hidden @min-[540px]:block w-full max-w-[176px] h-[24px] rounded-full text-[10.5px] font-bold cursor-pointer hover:brightness-110 shrink-0"
                      >
                        {onAir ? tr('Transmitindo agora', language) : tr('B  Ouvir estação', language)}
                      </button>
                    </div>

                    <div
                      style={{
                        ...modernPanelStyle(theme, 16),
                      }}
                      className={`p-3 flex flex-col min-h-0 overflow-hidden ${modern ? '@min-[540px]:col-start-1 @min-[540px]:row-start-1' : ''}`}
                    >
                      <div className="flex items-center justify-between gap-2 shrink-0">
                        <div style={{ color: theme.text }} className="text-[15.5px] @min-[520px]:text-[16px] font-extrabold truncate">
                          {radioCategory === 0
                            ? getRegionForLanguage(language).radioRegionLabel
                            : tr(RADIO_CATEGORIES[radioCategory], language)}
                        </div>
                        <div style={{ color: theme.muted }} className="text-[11px] tabular-nums shrink-0">
                          {visibleRadioStations.length} {tr('estações', language)}
                        </div>
                      </div>

                      {/* Quick Search Bar for Online Radio */}
                      <div className="mt-1.5 flex items-center gap-1.5 shrink-0">
                        <input
                          type="text"
                          value={radioSearchQuery}
                          onChange={(e) => {
                            setRadioSearchQuery(e.target.value);
                            setRadioSelected(0);
                          }}
                          placeholder="Buscar rádio por nome, gênero ou país..."
                          style={{
                            backgroundColor: rgbToRgba(theme.elevated, 0.85),
                            color: theme.text,
                            border: `1px solid ${themeHairline(theme)}`,
                          }}
                          className="flex-1 min-w-0 px-2.5 py-1 rounded-lg text-[11px] outline-none"
                        />
                        {radioSearchQuery && (
                          <button
                            type="button"
                            onClick={() => setRadioSearchQuery('')}
                            style={{ color: theme.accent }}
                            className="text-[10.5px] font-bold px-2 py-1 cursor-pointer shrink-0"
                          >
                            Limpar
                          </button>
                        )}
                      </div>

                      {/* 7 Category Tabs */}
                      <div className="flex gap-1 mt-1.5 overflow-x-auto pb-1 shrink-0">
                        {RADIO_CATEGORIES.map((cat, idx) => {
                          const activeCat = idx === radioCategory;
                          const tabLabel =
                            idx === 0 ? getRegionForLanguage(language).radioRegionLabel : tr(cat, language);
                          return (
                            <button
                              key={cat}
                              type="button"
                              onClick={() => setRadioCategory(idx)}
                              style={modernPillStyle(theme, activeCat)}
                              className="px-2.5 py-1 text-[9.5px] font-bold whitespace-nowrap cursor-pointer shrink-0 transition-all"
                            >
                              {tabLabel}
                            </button>
                          );
                        })}
                      </div>

                      {/* Full Scrollable Station Rows */}
                      <div className="mt-2 space-y-1.5 flex-1 min-h-0 overflow-y-auto kp-scroll pr-1">
                        {radioLoading ? (
                          <div
                            style={{ color: theme.accent }}
                            className="h-full flex items-center justify-center text-[14px] font-semibold"
                          >
                            {tr('Buscando estações...', language)}
                          </div>
                        ) : visibleRadioStations.length === 0 ? (
                          <div className="h-full flex flex-col items-center justify-center text-center px-4">
                            <div style={{ color: theme.text }} className="text-[15px] font-bold">
                              {radioSearchQuery
                                ? `Nenhuma estação para "${radioSearchQuery}"`
                                : radioCategory === 6
                                ? tr('Nenhuma rádio favorita', language)
                                : radioError ?? tr('Nenhuma estação encontrada', language)}
                            </div>
                            <div style={{ color: theme.muted }} className="text-[12px] mt-1">
                              {tr('Pressione Y para tentar novamente', language)}
                            </div>
                          </div>
                        ) : (
                          visibleRadioStations.map((st, realIdx) => {
                            const focus = realIdx === radioSelected;
                            const isFav = favoriteRadios.some((f) => f.url === st.url);
                            const isLiveNow = activeRadio?.url === st.url && !isPaused;
                            return (
                              <button
                                key={st.uuid + realIdx}
                                type="button"
                                onMouseEnter={() => setRadioSelected(realIdx)}
                                onClick={() => playRadioStation(st)}
                                style={{
                                  ...modernCardStyle(theme, focus, 10, theme.elevated),
                                  height: 49,
                                }}
                                className="w-full px-2.5 flex items-center justify-between text-left cursor-pointer transition-all"
                              >
                                <div className="flex items-center gap-2.5 min-w-0 pr-2">
                                  <span
                                    style={{
                                      backgroundColor: isLiveNow ? theme.accent : theme.panel,
                                      color: isLiveNow ? theme.bg : focus ? theme.accent : theme.muted,
                                    }}
                                    className="w-[22px] h-[22px] rounded-full flex items-center justify-center text-[11px] font-bold shrink-0"
                                  >
                                    {isLiveNow ? '▶' : '~'}
                                  </span>
                                  <div className="min-w-0">
                                    <div
                                      style={{ color: isLiveNow ? theme.accent : theme.text }}
                                      className="text-[13.5px] font-bold truncate"
                                    >
                                      {isFav ? '★ ' : ''}
                                      {st.name}
                                    </div>
                                    <div style={{ color: theme.muted }} className="text-[10px] truncate">
                                      {st.tags || st.country} {isLiveNow ? `• ${tr('AO VIVO', language)}` : ''}
                                    </div>
                                  </div>
                                </div>
                                <div className="text-right shrink-0">
                                  <div
                                    style={{ color: focus ? theme.accent : theme.muted }}
                                    className="text-[10px] font-bold"
                                  >
                                    {st.codec || 'STREAM'}
                                  </div>
                                  <div style={{ color: theme.muted }} className="text-[10px]">
                                    {st.bitrate} kbps
                                  </div>
                                </div>
                              </button>
                            );
                          })
                        )}
                      </div>
                    </div>
                  </div>

                  <FooterBar
                    theme={theme}
                    themeIndex={themeIndex}
                    toast={toast}
                    hints={[
                      { key: 'DIR', label: tr('Navegar', language) },
                      { key: 'B', label: tr('Ouvir', language) },
                      { key: 'X', label: tr('Favorita', language) },
                      { key: 'Y', label: tr('Atualizar', language) },
                      { key: 'A', label: tr('Início', language) },
                      { key: 'SELECT', label: tr('Opções', language) },
                    ]}
                  />
                </div>
              );
            })()}

            {/* ==================== IPTV (CANAIS, FILMES, SÉRIES & USUÁRIO) ==================== */}
            {visualScreen === 'iptv' && (
              <IptvScreen
                ref={iptvRef}
                theme={theme}
                themeIndex={themeIndex}
                language={language}
                locationLabel={locationLabel}
                toast={toast}
                notify={notify}
                adultSectionUnlocked={adultSectionUnlocked}
                onBackHome={() => setScreen('home')}
                onPlayItem={playIptvItem}
              />
            )}

            {/* ==================== NOTÍCIAS & PLACAR (HUB UNIFICADO) ==================== */}
            {visualScreen === 'news' && (
              <NewsScreen
                ref={newsRef}
                theme={theme}
                language={language}
                locationLabel={locationLabel}
                toast={toast}
                onBack={() => setScreen('home')}
                onPlayVideo={playNewsVideo}
                onSwitchToPlacar={() => setScreen('football')}
              />
            )}

            {/* ==================== GERENCIADOR DE ARQUIVOS COMPLETO (RAIZ + EDITOR + .SH + 7-ZIP) ==================== */}
            {visualScreen === 'filemanager' && (
              <FileManagerScreen
                ref={fileManagerRef}
                theme={theme}
                language={language}
                locationLabel={locationLabel}
                toast={toast}
                notify={notify}
                bgAudioPreview={bgAudioPreview}
                activeBackgroundAudio={
                  activeRadio
                    ? {
                        title: activeRadio.name,
                        kind: 'radio',
                        isPlaying,
                        index: Math.max(0, radioStations.findIndex((s) => s.url === activeRadio.url)),
                        total: Math.max(1, radioStations.length),
                      }
                    : activeTrack && activeTrack.kind === 'audio'
                    ? {
                        title: activeTrack.title || activeTrack.name,
                        kind: 'music',
                        isPlaying,
                        index: Math.max(0, audioTracks.findIndex((t) => t.id === activeTrack.id)),
                        total: Math.max(1, audioTracks.length),
                      }
                    : audioTracks.length > 0
                    ? {
                        title: audioTracks[0].title || audioTracks[0].name,
                        kind: 'music',
                        isPlaying: false,
                        index: 0,
                        total: audioTracks.length,
                      }
                    : null
                }
                bgAudioVolume={bgAudioVolume}
                onChangeBgAudioVolume={(delta) =>
                  setBgAudioVolume((v) => Math.max(10, Math.min(100, v + delta)))
                }
                onBgPrevTrack={() => stepTrack(-1)}
                onBgNextTrack={() => stepTrack(1)}
                onBgTogglePause={togglePlayPause}
                onSetGameAudioDucking={setGameAudioDucked}
                onBack={() => setScreen('home')}
                onPlayMedia={(item) => {
                  const extMatch = item.name.match(/\.([^.]+)$/);
                  playMediaTrack({
                    id: `fm:${item.path}`,
                    name: item.name,
                    title: item.name.replace(/\.[^.]+$/, ''),
                    artist: item.kind === 'video' ? 'Vídeo (Arquivos)' : 'Áudio (Arquivos)',
                    album: 'Gerenciador de Arquivos',
                    folder: item.path.slice(0, Math.max(1, item.path.lastIndexOf('/'))),
                    format: (extMatch ? extMatch[1] : item.kind === 'video' ? 'MP4' : 'WAV').toUpperCase(),
                    sizeBytes: 0,
                    kind: item.kind,
                    durationMs: 0,
                    url: item.url,
                  });
                  if (item.kind === 'audio') {
                    notify(`Tocando áudio: ${item.name}`);
                  }
                }}
                onPlayRadio={(item) => {
                  playRadioStation({
                    uuid: `fm-radio:${item.url}`,
                    name: item.name,
                    url: item.url,
                    country: item.group || 'Arquivo de Rádio',
                    tags: 'Arquivo local',
                    codec: 'STREAM',
                    favicon: '',
                    bitrate: 0,
                  });
                  notify(`Sintonizando rádio: ${item.name}`);
                }}
                onPlayPlaylistStream={(item) => {
                  if (item.isVideo) {
                    playIptvItem(
                      {
                        id: `fm-pl:${item.url}`,
                        name: item.name,
                        url: item.url,
                        group: item.group || 'Playlist',
                        logo: '',
                        mediaType: 'live',
                      },
                      item.group || 'Playlist M3U8',
                      'filemanager'
                    );
                  } else {
                    playRadioStation({
                      uuid: `fm-stream:${item.url}`,
                      name: item.name,
                      url: item.url,
                      country: item.group || 'Playlist',
                      tags: 'Stream M3U8',
                      codec: 'STREAM',
                      favicon: '',
                      bitrate: 0,
                    });
                    notify(`Reproduzindo stream: ${item.name}`);
                  }
                }}
              />
            )}

            {/* ==================== PLACAR DA BOLA (ABA DO HUB NOTÍCIAS & PLACAR) ==================== */}
            {visualScreen === 'football' && (
              <PlacarDaBolaScreen
                ref={placarRef}
                theme={theme}
                themeIndex={themeIndex}
                lang={language}
                location={locationLabel}
                toast={toast}
                initialMatches={preloadedMatches}
                onMatchesLoaded={setPreloadedMatches}
                onBack={() => setScreen('home')}
                onSwitchToNews={() => setScreen('news')}
              />
            )}

            {/* ==================== CASA SMART (TUYA SMART IOT) ==================== */}
            {visualScreen === 'smarthome' && (
              <SmartHomeScreen
                ref={smartHomeRef}
                theme={theme}
                language={language}
                locationLabel={locationLabel}
                toast={toast}
                onNotify={notify}
                onBack={() => setScreen('home')}
              />
            )}

            {/* ==================== OPEN-METEO WEATHER APP (OPENED VIA BUTTON X ON HOME) ==================== */}
            {visualScreen === 'weather' && (
              <WeatherScreen
                ref={weatherRef}
                theme={theme}
                language={language}
                locationLabel={locationLabel}
                toast={toast}
                weatherMode={weatherMode}
                weatherLocation={weatherLocation}
                weatherData={weatherData}
                weatherLoading={weatherLoading}
                weatherError={weatherError}
                initialSetupView={weatherSetupView}
                onChooseIpLocation={enableIpWeather}
                onSelectManualLocation={selectManualWeatherLocation}
                onRefreshWeather={async () => {
                  if (weatherLocation) await fetchWeatherForLocation(weatherLocation, true);
                  else if (weatherMode === 'ip') await enableIpWeather();
                }}
                onBack={() => setScreen('home')}
              />
            )}

            {/* ==================== WI-FI FILE TRANSFER & SYSTEM DIAGNOSTICS ==================== */}
            {visualScreen === 'wifi' && (
              <WifiTransferScreen
                theme={theme}
                themeIndex={themeIndex}
                locationLabel={locationLabel}
                onUploadFiles={(files) => handleFilesSelected(files)}
                onBack={() => setScreen(wifiReturn)}
              />
            )}

            {visualScreen === 'diagnostics' && (
              <DiagnosticsScreen
                theme={theme}
                themeIndex={themeIndex}
                locationLabel={locationLabel}
                systemMiniPlayerActive={bgAudioPreview}
                brightnessPct={brightnessPct}
                trackCount={tracks.length}
                favCount={favoriteTrackIds.length + favoriteRadios.length}
                playlistCount={savedPlaylists.length}
                onExportBackup={exportSettingsBackup}
                onImportBackup={(f) => void importSettingsBackup(f)}
                onSoundTest={playSoundTest}
                onBack={() => setScreen('options')}
              />
            )}

            {/* ==================== CONTEXTUAL SELECTION-FIRST OPTIONS MENU (OPENED VIA SELECT) ==================== */}
            {screen === 'options' && (
              <OptionsMenu
                ref={optionsRef}
                theme={theme}
                themeIndex={effectiveThemeIndex}

                language={language}
                locationLabel={locationLabel}
                toast={toast}
                context={optionsContext}
                initialSection={optionsInitialSection}
                homeLayoutInverted={homeLayoutInverted}
                playbackRate={playbackRate}
                videoFit={videoFit}
                repeatMode={repeatMode}
                shuffle={shuffle}
                eqIdx={eqIdx}
                eqPresets={EQ_PRESETS}
                sleepIdx={sleepIdx}
                sleepOptions={SLEEP_OPTIONS}
                r36sDisplayMode={r36sDisplayMode}
                displayModes={R36S_DISPLAY_MODES}
                stageSize={stageSize}
                weatherMode={weatherMode}
                weatherLocation={weatherLocation}
                activeTrack={activeTrack}
                favoriteTrackIds={favoriteTrackIds}
                history={playbackHistory}
                radioCategoryLabel={
                  radioCategory === 0
                    ? getRegionForLanguage(language).radioRegionLabel
                    : tr(RADIO_CATEGORIES[radioCategory] ?? 'Brasil', language)
                }
                updateStatus={updateStatus}
                updateChecking={updateChecking}
                updateApplying={updateApplying}
                updateMessage={updateMessage}
                updateProgress={updateProgress}
                updateStage={updateStage}
                updateDetail={updateDetail}
                screensaverTimeoutSec={screensaverTimeoutSec}
                screensaverVizStyle={screensaverVizStyle}
                screensaverShowClock={screensaverShowClock}
                screensaverShowLyrics={screensaverShowLyrics}
                uiSfxEnabled={uiSfxEnabled}
                swapAb={swapAb}
                bgAudioPreview={bgAudioPreview}
                adultSectionUnlocked={adultSectionUnlocked}
                adultPinEnabled={adultPinEnabled}
                brightnessPct={brightnessPct}
                sleepAction={sleepAction}
                savedPlaylistsCount={savedPlaylists.length}
                audioLab={audioLab}
                abLoop={abLoop}
                bookmarks={bookmarks}
                listeningStats={listeningStats}
                currentPlaybackMs={currentMs}
                onCycleCrossfade={() => {
                  setAudioLab((prev) => {
                    const idx = CROSSFADE_OPTIONS.indexOf(prev.crossfadeSec);
                    const nextSec = CROSSFADE_OPTIONS[(idx + 1) % CROSSFADE_OPTIONS.length];
                    notify(nextSec > 0 ? `Crossfade: ${nextSec}s` : prev.gapless ? 'Transição: Gapless' : 'Crossfade: Desativado');
                    return { ...prev, crossfadeSec: nextSec };
                  });
                }}
                onToggleGapless={() => {
                  setAudioLab((prev) => {
                    const next = !prev.gapless;
                    notify(`Reprodução contínua (Gapless): ${next ? 'Ativada' : 'Desativada'}`);
                    return { ...prev, gapless: next };
                  });
                }}
                onToggleLoudness={() => {
                  ensureAudioEq();
                  setAudioLab((prev) => {
                    const next = !prev.loudnessNorm;
                    notify(`Volume normalizado (ReplayGain): ${next ? 'Ativado' : 'Desativado'}`);
                    return { ...prev, loudnessNorm: next };
                  });
                }}
                onToggleSleepFadeOut={() => {
                  setAudioLab((prev) => {
                    const next = !prev.sleepFadeOut;
                    notify(`Fade-out no timer de sono: ${next ? 'Ativado (30s)' : 'Desativado'}`);
                    return { ...prev, sleepFadeOut: next };
                  });
                }}
                onToggleSleepEndOfTrack={() => {
                  setAudioLab((prev) => {
                    const next = !prev.sleepEndOfTrack;
                    notify(`Sono inteligente: ${next ? 'Parar no fim da música' : 'Parar no tempo exato'}`);
                    return { ...prev, sleepEndOfTrack: next };
                  });
                }}
                onSetAbPointA={() => {
                  if (!activeTrack || activeTrack.kind !== 'audio') {
                    notify('Abra uma música para marcar o ponto A');
                    return;
                  }
                  setAbLoop({ trackId: activeTrack.id, aMs: currentMs, bMs: null });
                  notify(`Loop A-B: ponto A marcado em ${formatTime(currentMs)}`);
                }}
                onSetAbPointB={() => {
                  if (!activeTrack || activeTrack.kind !== 'audio') {
                    notify('Abra uma música para marcar o ponto B');
                    return;
                  }
                  if (abLoop.trackId !== activeTrack.id || abLoop.aMs === null) {
                    notify('Marque primeiro o ponto A');
                    return;
                  }
                  if (currentMs <= abLoop.aMs + 500) {
                    notify('O ponto B precisa estar depois do ponto A');
                    return;
                  }
                  setAbLoop({ trackId: activeTrack.id, aMs: abLoop.aMs, bMs: currentMs });
                  notify(`Loop A-B ativo: ${formatTime(abLoop.aMs)} → ${formatTime(currentMs)}`);
                }}
                onClearAbLoop={() => {
                  setAbLoop({ trackId: null, aMs: null, bMs: null });
                  notify('Loop A-B limpo');
                }}
                onAddBookmark={() => {
                  if (!activeTrack || activeTrack.kind !== 'audio') {
                    notify('Abra uma faixa para salvar um marcador');
                    return;
                  }
                  const bm = createTrackBookmark(activeTrack, currentMs);
                  setBookmarks((prev) => [bm, ...prev].slice(0, 60));
                  notify(`Marcador salvo em ${bm.label}`);
                }}
                onJumpBookmark={(bm) => {
                  if (!activeTrack || activeTrack.id !== bm.trackId) {
                    const found = tracks.find((t) => t.id === bm.trackId);
                    if (found) {
                      playMediaTrack(found);
                      window.setTimeout(() => {
                        if (audioRef.current) audioRef.current.currentTime = bm.timeMs / 1000;
                        setCurrentMs(bm.timeMs);
                      }, 250);
                    } else {
                      notify('Faixa do marcador não encontrada');
                    }
                    return;
                  }
                  if (audioRef.current) audioRef.current.currentTime = bm.timeMs / 1000;
                  setCurrentMs(bm.timeMs);
                  notify(`Pulou para ${bm.label}`);
                }}
                onDeleteBookmark={(id) => {
                  setBookmarks((prev) => prev.filter((b) => b.id !== id));
                  notify('Marcador removido');
                }}
                onResetListeningStats={() => {
                  const empty = emptyListeningStats();
                  setListeningStats(empty);
                  saveListeningStats(empty);
                  notify('Retrospectiva zerada');
                }}
                gamerMode={gamerMode}
                holdLocked={holdLocked}
                gameAudioDucked={gameAudioDucked}
                gameMixPct={bgAudioVolume}
                onToggleGameDuck={() => {
                  setGameAudioDucked((prev) => {
                    const next = !prev;
                    notify(next ? `Mixer Jogo+Música: reduzido (${bgAudioVolume}%)` : 'Mixer Jogo+Música: 100%');
                    return next;
                  });
                }}
                onStepGameMix={(delta) => {
                  setBgAudioVolume((prev) => {
                    const next = Math.max(10, Math.min(100, prev + delta));
                    setGamerMode((gm) => ({ ...gm, gameMixPct: next }));
                    notify(`Volume da música durante jogo: ${next}%`);
                    return next;
                  });
                }}
                onToggleHoldLock={() => {
                  setHoldLocked((prev) => {
                    const next = !prev;
                    setScreenOffActive(next && gamerMode.holdDimToMin);
                    notify(next ? `Modo Bolso ativo (${gamerMode.holdCombo} p/ destravar)` : 'Botões destravados');
                    return next;
                  });
                }}
                onToggleHoldCombo={() => {
                  setGamerMode((gm) => {
                    const next = gm.holdCombo === 'L2+R2' ? 'FN+SELECT' : 'L2+R2';
                    notify(`Atalho do Modo Bolso: ${next}`);
                    return { ...gm, holdCombo: next };
                  });
                }}
                onToggleHoldDim={() => {
                  setGamerMode((gm) => {
                    const next = !gm.holdDimToMin;
                    notify(`Apagar tela no Modo Bolso: ${next ? 'Ativo' : 'Desativado'}`);
                    return { ...gm, holdDimToMin: next };
                  });
                }}
                onCycleBatteryProfile={() => {
                  setGamerMode((gm) => {
                    const idx = BATTERY_PROFILE_ORDER.indexOf(gm.batteryProfile);
                    const next = BATTERY_PROFILE_ORDER[(idx + 1) % BATTERY_PROFILE_ORDER.length];
                    const cap = getBatteryProfileBrightnessCap(next);
                    setBrightnessPct((b) => Math.min(b, cap));
                    notify(`Perfil de bateria: ${BATTERY_PROFILE_LABELS[next]} (brilho ≤${cap}%)`);
                    return { ...gm, batteryProfile: next };
                  });
                }}
                onToggleAutoEco={() => {
                  setGamerMode((gm) => {
                    const next = !gm.autoEcoBelow20;
                    notify(`Economia automática <20%: ${next ? 'Ativada' : 'Desativada'}`);
                    return { ...gm, autoEcoBelow20: next };
                  });
                }}
                onToggleGamePlaylistRule={(id) => {
                  setGamerMode((gm) => ({
                    ...gm,
                    gamePlaylistRules: gm.gamePlaylistRules.map((r) =>
                      r.id === id ? { ...r, enabled: !r.enabled } : r
                    ),
                  }));
                }}
                onApplyGamePlaylistRule={(rule) => {
                  setBgAudioVolume(rule.targetMixPct);
                  setGameAudioDucked(true);
                  setGamerMode((gm) => ({ ...gm, gameMixPct: rule.targetMixPct }));
                  notify(`Perfil ${rule.label}: mix ${rule.targetMixPct}% (${rule.moodQuery})`);
                }}
                connectivity={connectivity}
                onStepLyricOffset={(deltaMs) => {
                  setConnectivity((prev) => {
                    const next = Math.max(-5000, Math.min(5000, prev.lyricOffsetMs + deltaMs));
                    notify(`Sincronia da letra (.lrc): ${formatLyricOffset(next)}`);
                    return { ...prev, lyricOffsetMs: next };
                  });
                }}
                onToggleAutoCover={() => {
                  setConnectivity((prev) => {
                    const next = !prev.autoFetchCover;
                    notify(`Baixar capa do álbum automaticamente: ${next ? 'Ativada' : 'Desativada'}`);
                    return { ...prev, autoFetchCover: next };
                  });
                }}
                onToggleAutoLyrics={() => {
                  setConnectivity((prev) => {
                    const next = !prev.autoFetchLyrics;
                    notify(`Auto-buscar letra (.lrc): ${next ? 'Ativada' : 'Desativada'}`);
                    return { ...prev, autoFetchLyrics: next };
                  });
                }}
                onToggleWebRemote={() => {
                  setConnectivity((prev) => {
                    const next = !prev.webRemoteEnabled;
                    notify(next ? 'Controle remoto Web ativado (porta 8088 /remote)' : 'Controle remoto Web desativado');
                    return { ...prev, webRemoteEnabled: next };
                  });
                }}
                onCyclePeerMode={() => {
                  setConnectivity((prev) => {
                    const order: Array<'off' | 'send' | 'receive'> = ['off', 'send', 'receive'];
                    const next = order[(order.indexOf(prev.peerMode) + 1) % order.length];
                    notify(`R36S ↔ R36S: ${formatPeerMode(next, prev.peerPin)}`);
                    return { ...prev, peerMode: next };
                  });
                }}
                onExportBackup={exportSettingsBackup}
                openedFromHome={prevScreen === 'home'}
                onToggleVisualizer={() => {
                  setScreen('music');
                  setScreensaverActive(true);
                }}
                onEnrichTrackMetadata={() => {
                  void handleEnrichActiveTrack(true);
                }}
                onSaveEmbeddedTrack={() => {
                  void handleSaveEmbeddedActiveTrack();
                }}
                onDownloadTrackLrc={() => {
                  void handleDownloadActiveLrc();
                }}
                onDownloadTrackCover={() => {
                  void handleDownloadActiveCover();
                }}
                onSetThemeIndex={setThemeIndex}
                onSetLanguage={setLanguage}
                onSetDisplayMode={setR36sDisplayMode}
                onToggleHomeLayout={() => {
                  setHomeLayoutInverted((inv) => {
                    const next = !inv;
                    notify(
                      next
                        ? 'Início invertido: Clima no topo e Player embaixo'
                        : 'Início padrão: Mini player no topo e Clima grande embaixo'
                    );
                    return next;
                  });
                }}
                onStartEditHomeBlocks={() => {
                  setChatFocus(false);
                  setHomeGrabbedSlot(null);
                  setHomeEditMode(true);
                  setScreen('home');
                  notify(tr('Arraste os blocos ou use as setas. Banner e miniplayer ficam fixos.', language));
                }}
                onResetHomeBlocks={resetHomeTileOrder}
                onToggleUiSfx={() => {
                  setUiSfxEnabledState((prev) => {
                    const next = !prev;
                    setUiSfxEnabled(next);
                    if (next) playUiSfx('confirm');
                    notify(`Sons das teclas: ${next ? 'Ativado' : 'Desativado'}`);
                    return next;
                  });
                }}
                onToggleSwapAb={() => {
                  setSwapAb((prev) => {
                    const next = !prev;
                    try {
                      localStorage.setItem('kp_swap_ab', next ? '1' : '0');
                    } catch {
                      // ignore storage error
                    }
                    notify(next ? 'Botões trocados: A confirma · B volta' : 'Padrão: B confirma · A volta');
                    return next;
                  });
                }}
                onMinimizeBg={() => {
                  setScreen('home');
                  notify(
                    activeTrack
                      ? `Minimizando (2º plano ativo no R36S): ${activeTrack.title}`
                      : 'No R36S, este modo volta ao sistema mantendo a música tocando.'
                  );
                }}
                onToggleBgAudioPreview={() => {
                  setPendingStreamTarget(bgAudioPreview ? 'miniplayer_uninstall' : 'miniplayer_install');
                  setNoticeReturn('options');
                  setScreen('notice');
                }}
                onToggleAdultSection={() => {
                  if (!adultSectionUnlocked) {
                    if (adultPinEnabled) {
                      setPinModalMode('verify');
                    } else {
                      setPendingStreamTarget('adult18');
                      setNoticeReturn('options');
                      setScreen('notice');
                    }
                  } else {
                    setAdultSectionUnlocked(false);
                    notify('Seção +18 bloqueada e oculta do IPTV');
                  }
                }}
                onConfigureAdultPin={() => {
                  setPinModalMode('set');
                }}
                onStepBrightness={(delta) => {
                  const next = Math.max(20, Math.min(100, brightnessPct + delta));
                  setBrightnessPct(next);
                  notify(`Brilho da tela: ${next}%`);
                }}
                onToggleSleepAction={() => {
                  setSleepAction((prev) => {
                    const next = prev === 'pause' ? 'poweroff' : 'pause';
                    notify(`Ação do timer de sono: ${next === 'poweroff' ? 'Desligar console' : 'Pausar reprodução'}`);
                    return next;
                  });
                }}
                onOpenWifiTransfer={() => {
                  setWifiReturn('options');
                  setScreen('wifi');
                }}
                onOpenDiagnostics={() => setScreen('diagnostics')}
                onOpenPlaylists={() => setPlaylistsModalOpen(true)}
                onTriggerScreenOff={() => setScreenOffActive(true)}
                onToggleVideoLock={() => {
                  window.setTimeout(() => videoScreenRef.current?.toggleLock(), 40);
                }}
                onCycleScreensaverTimeout={() => {
                  setScreensaverTimeoutSec((cur) => {
                    const idx = SCREENSAVER_TIMEOUT_OPTIONS.indexOf(
                      cur as (typeof SCREENSAVER_TIMEOUT_OPTIONS)[number]
                    );
                    const next =
                      SCREENSAVER_TIMEOUT_OPTIONS[(idx + 1) % SCREENSAVER_TIMEOUT_OPTIONS.length];
                    notify(`Protetor de tela: ${formatScreensaverTimeout(next)}`);
                    return next;
                  });
                }}
                onCycleScreensaverViz={() => {
                  setScreensaverVizStyle((cur) => {
                    const next = (cur + 1) % SCREENSAVER_VIZ_LABELS.length;
                    notify(`Visualizador: ${SCREENSAVER_VIZ_LABELS[next]}`);
                    return next;
                  });
                }}
                onToggleScreensaverClock={() => setScreensaverShowClock((s) => !s)}
                onToggleScreensaverLyrics={() => setScreensaverShowLyrics((s) => !s)}
                onStartScreensaverNow={() => {
                  lastActivityRef.current = Date.now();
                  setScreensaverActive(true);
                }}
                onOpenCommandsTutorial={() => {
                  setTutorialFromOptions(true);
                  setScreen('tutorial');
                }}
                onSetPlaybackRate={setPlaybackRate}
                onSetVideoFit={setVideoFit}
                onSetRepeatMode={setRepeatMode}
                onToggleShuffle={() => setShuffle((s) => !s)}
                onSetEqIdx={setEqIdx}
                onSetSleepIdx={setSleepIdx}
                onEnableIpWeather={enableIpWeather}
                onOpenWeatherManual={() => openWeatherScreen('manual')}
                onOpenWeatherScreen={() => openWeatherScreen('auto')}
                onDisableWeather={disableWeather}
                onToggleFavTrack={toggleTrackFav}
                onOpenFavorites={() => {
                  setLibFavoritesOnly(true);
                  setLibLocationsView(false);
                  setLibFilter(1);
                  setLibSelected(0);
                  setScreen('library');
                }}
                onResumeMedia={() => {
                  if (activeTrack) {
                    if (activeTrack.kind === 'audio') setScreen('music');
                    else playMediaTrack(activeTrack);
                  } else {
                    notify(tr('Abra uma mídia', language));
                  }
                }}
                onIptvSearch={() => {
                  window.setTimeout(() => iptvRef.current?.focusSearch(), 40);
                }}
                onIptvCycleSource={() => {
                  window.setTimeout(() => iptvRef.current?.cycleSource(), 40);
                }}
                onIptvRefresh={() => {
                  window.setTimeout(() => iptvRef.current?.refreshCurrent(), 40);
                }}
                onIptvAddUrl={() => {
                  window.setTimeout(() => iptvRef.current?.openAddUrl(), 40);
                }}
                onRadioToggleFav={() => {
                  const st = activeRadio ?? radioStations[radioSelected];
                  if (st) toggleRadioFav(st);
                  else notify('Nenhuma estação selecionada');
                }}
                onRadioCycleCategory={() => {
                  setRadioCategory((c) => (c + 1) % RADIO_CATEGORIES.length);
                }}
                onRadioRefresh={() => {
                  if (radioCategory === 5) fetchUserRadios().then(() => loadRadioCategory(5, true));
                  else loadRadioCategory(radioCategory, true);
                }}
                onOpenTerms={() => {
                  setTermsReturn('options');
                  setTermsPage(0);
                  setScreen('terms');
                }}
                onExitApp={() => setScreen('welcome')}
                onCheckUpdate={checkForUpdates}
                onApplyUpdate={applyAppUpdate}
                onSaveUpdateRepo={saveUpdateRepo}
                onClose={() => setScreen(prevScreen)}
              />
            )}

            {/* ==================== PROTETOR DE TELA (WMP VISUALIZERS + RELÓGIO/CLIMA + LETRAS) ==================== */}
            {screensaverActive && (
              <ScreensaverOverlay
                theme={theme}
                audioElement={audioRef.current}
                isPlaying={isPlaying}
                activeTrack={activeTrack}
                activeRadio={activeRadio}
                lyrics={activeTrack?.lyrics}
                activeLyricIndex={activeLyricIndex}
                weatherData={weatherData}
                weatherLocation={weatherLocation}
                vizStyle={screensaverVizStyle}
                showClockWeather={screensaverShowClock}
                showLyrics={screensaverShowLyrics}
                onCycleViz={(dir) =>
                  setScreensaverVizStyle(
                    (v) => (v + dir + SCREENSAVER_VIZ_LABELS.length) % SCREENSAVER_VIZ_LABELS.length
                  )
                }
                onToggleClockWeather={() => setScreensaverShowClock((s) => !s)}
                onToggleLyrics={() => setScreensaverShowLyrics((s) => !s)}
                onExit={() => {
                  lastActivityRef.current = Date.now();
                  setScreensaverActive(false);
                }}
              />
            )}

            {/* ==================== DEMO INTERATIVA: MINI-PLAYER KPLAYER (L3 + R3) ==================== */}
            {trainerDemoActive && (
              <GameTrainerDemoStage
                theme={theme}
                trainerOpen={trainerDemoOpen}
                audio={{
                  ...trainerDemoAudio,
                  posSec: Math.floor(currentMs / 1000),
                  durSec: Math.floor(durationMs / 1000) || 198,
                }}
                volumePct={bgAudioVolume}
                brightnessPct={brightnessPct}
                shuffle={shuffle}
                repeatMode={repeatMode}
                autoDucking={autoDucking}
                selectedRow={trainerDemoRow}
                systemInjected={bgAudioPreview}
                onToggleTrainer={() => setTrainerDemoOpen((o) => !o)}
                onSelectRow={setTrainerDemoRow}
                onActivateRow={trainerDemoActivateRow}
                onVolumeDelta={(d) => setBgAudioVolume((v) => Math.max(10, Math.min(100, v + d)))}
                onBrightnessDelta={stepBrightness}
                onToggleShuffle={() => setShuffle((s) => !s)}
                onCycleRepeat={() => setRepeatMode((r) => ((r + 1) % 3) as RepeatMode)}
                onToggleAutoDucking={() => setAutoDucking((d) => !d)}
                onExitDemo={() => setTrainerDemoActive(false)}
              />
            )}

            {/* ==================== MODAIS: PLAYLISTS (.M3U), PIN +18 & TELA APAGADA ==================== */}
            {playlistsModalOpen && (
              <SavedPlaylistsModal
                theme={theme}
                playlists={savedPlaylists}
                currentQueue={audioTracks}
                onSaveCurrent={(name) => {
                  const pl: SavedM3uPlaylist = {
                    id: `pl-${Date.now()}`,
                    name,
                    createdAt: Date.now(),
                    trackIds: audioTracks.map((t) => t.id),
                    trackTitles: audioTracks.map((t) => t.title || t.name),
                  };
                  setSavedPlaylists((prev) => [pl, ...prev]);
                  notify(`Playlist "${name}.m3u" salva`);
                }}
                onLoadPlaylist={(pl) => {
                  const byId = new Map(audioTracks.map((t) => [t.id, t]));
                  const ordered = pl.trackIds
                    .map((id) => byId.get(id))
                    .filter((t): t is MediaTrack => Boolean(t));
                  if (ordered.length > 0) {
                    playMediaTrack(ordered[0]);
                    setPlaylistsModalOpen(false);
                    setScreen('music');
                    notify(`Playlist "${pl.name}" carregada (${ordered.length} faixas)`);
                  } else {
                    notify('Nenhuma faixa da playlist está na biblioteca atual');
                  }
                }}
                onDeletePlaylist={(id) => {
                  setSavedPlaylists((prev) => prev.filter((p) => p.id !== id));
                  notify('Playlist removida');
                }}
                onExportM3u={(pl) => {
                  const lines = ['#EXTM3U', ...pl.trackTitles.map((t) => `#EXTINF:-1,${t}\n${t}`)];
                  const blob = new Blob([lines.join('\n') + '\n'], { type: 'audio/x-mpegurl' });
                  const url = URL.createObjectURL(blob);
                  const a = document.createElement('a');
                  a.href = url;
                  a.download = `${pl.name}.m3u`;
                  a.click();
                  URL.revokeObjectURL(url);
                  notify(`Exportado ${pl.name}.m3u`);
                }}
                onClose={() => setPlaylistsModalOpen(false)}
              />
            )}

            {pinModalMode && (
              <GamepadPinModal
                theme={theme}
                mode={pinModalMode}
                expectedHash={adultPinHash}
                onSuccess={(newHash) => {
                  if (pinModalMode === 'set' && newHash) {
                    setAdultPinHash(newHash);
                    setAdultPinEnabled(true);
                    setPinModalMode(null);
                    notify('PIN da Seção +18 definido e ativado');
                  } else {
                    setPinModalMode(null);
                    setPendingStreamTarget('adult18');
                    setNoticeReturn('options');
                    setScreen('notice');
                  }
                }}
                onCancel={() => setPinModalMode(null)}
              />
            )}

            {screenOffActive && (
              <ScreenOffCurtain
                trackTitle={activeRadio?.name ?? activeTrack?.title ?? 'KPlayer'}
                isPlaying={isPlaying && !isPaused}
                holdLocked={holdLocked}
                holdCombo={gamerMode.holdCombo}
                onWake={() => {
                  setHoldLocked(false);
                  setScreenOffActive(false);
                  notify(holdLocked ? 'Botões destravados' : 'Tela reativada');
                }}
              />
            )}
                </div>
              </div>
            </div>
          );
        })()}

        {/* Modern Adaptive Android Edition (Side-by-Side or Dedicated Fluid/Preset View) */}
        {editionView !== 'r36s' && (() => {
          const isSplit = editionView === 'split';
          const isFluidAuto = !isSplit && androidDisplayMode === 'auto';
          const presetW = activeAndroidPreset.width ?? 390;
          const presetH = activeAndroidPreset.height ?? 780;
          const isBezelPreset = !isSplit && (androidDisplayMode === 'phone' || androidDisplayMode === 'landscape');

          const androidNode = (
            <AndroidPlayerApp
              theme={theme}
              themeIndex={effectiveThemeIndex}
              setThemeIndex={setThemeIndex}

              language={language}
              setLanguage={setLanguage}
              audioTracks={audioTracks}
              videoTracks={videoTracks}
              activeTrack={activeTrack}
              activeRadio={activeRadio}
              isPlaying={isPlaying}
              isPaused={isPaused}
              currentMs={currentMs}
              durationMs={durationMs}
              repeatMode={repeatMode}
              shuffle={shuffle}
              eqPreset={EQ_PRESETS[eqIdx]?.name ?? 'Desativada'}
              sleepMinutes={SLEEP_OPTIONS[sleepIdx] ?? 0}
              playbackSpeed={playbackRate}
              favoriteIds={favoriteTrackSet}
              radioFavorites={favoriteRadioSet}
              noticeAccepted={streamNoticeAccepted}
              onAcceptNotice={() => {
                setStreamNoticeAccepted(true);
                try {
                  sessionStorage.setItem('kp_stream_notice_ok', '1');
                } catch {
                  // Ignore
                }
              }}
              onPlayTrack={playMediaTrack}
              onPlayRadio={playRadioStation}
              onTogglePlayPause={togglePlayPause}
              onStepTrack={(d) => stepTrack(d > 0 ? 1 : -1)}
              onSeekMs={seekAudioMs}
              onCycleRepeat={() => setRepeatMode((r) => ((r + 1) % 3) as RepeatMode)}
              onToggleShuffle={() => setShuffle((s) => !s)}
              onToggleFavoriteTrack={toggleFavoriteTrackById}
              onToggleFavoriteRadio={toggleFavoriteRadioByUuid}
              onSetEqPreset={(name) => {
                const idx = EQ_PRESETS.findIndex((p) => p.name === name);
                if (idx >= 0) setEqIdx(idx);
              }}
              onSetSleepMinutes={(mins) => {
                const idx = SLEEP_OPTIONS.indexOf(mins as (typeof SLEEP_OPTIONS)[number]);
                setSleepIdx(idx >= 0 ? idx : 0);
              }}
              onSetPlaybackSpeed={(speed) => {
                setPlaybackRate(speed);
                if (audioRef.current) audioRef.current.playbackRate = speed;
              }}
              onImportLocalFiles={() => fileInputRef.current?.click()}
              preloadedMatches={preloadedMatches}
              onMatchesLoaded={setPreloadedMatches}
              compactFrame={isSplit || isBezelPreset}
              fluidAdaptive={!isSplit}
              updateStatus={updateStatus}
              updateChecking={updateChecking}
              updateApplying={updateApplying}
              updateMessage={updateMessage}
              historyCount={playbackHistory.length}
              onCheckUpdate={checkForUpdates}
              onApplyUpdate={applyAppUpdate}
              onSaveUpdateRepo={saveUpdateRepo}
              weatherData={weatherData}
              weatherLocation={weatherLocation}
              onOpenWeather={() => {
                setEditionView('r36s');
                openWeatherScreen('auto');
              }}
            />
          );

          if (isSplit) {
            return (
              <div className="flex flex-col items-center gap-1.5 h-full max-h-[770px] justify-center shrink-0">
                <div className="text-[11px] font-semibold text-zinc-400">
                  Android (Adaptativo · Compose + Media3)
                </div>
                {androidNode}
              </div>
            );
          }

          if (isFluidAuto) {
            return (
              <div className="w-full h-full flex flex-col min-w-0 min-h-0">
                {androidNode}
              </div>
            );
          }

          return (
            <div className="flex flex-col items-center gap-1.5 shrink-0">
              <div
                style={{
                  width: Math.round(presetW * androidScale),
                  height: Math.round(presetH * androidScale),
                }}
                className="relative shrink-0"
              >
                <div
                  style={{
                    width: presetW,
                    height: presetH,
                    transform: `scale(${androidScale})`,
                    transformOrigin: 'top left',
                  }}
                >
                  {androidNode}
                </div>
              </div>
            </div>
          );
        })()}
      </div>

      {/* Optional Interactive R36S Handheld Control Deck */}
      {showDeck && editionView !== 'android' && (
        <div className="px-3 pb-3 flex justify-center shrink-0">
          <R36SControls onPress={handleButton} />
        </div>
      )}

      {/* R36S Compiled ARM64 Package Download Modal */}
      {showR36sModal && (
        <div
          className="fixed inset-0 z-50 bg-black/75 backdrop-blur-xs flex items-center justify-center p-4"
          onClick={() => setShowR36sModal(false)}
        >
          <div
            className="w-full max-w-lg rounded-2xl bg-[#131720] border border-white/15 p-5 shadow-2xl text-zinc-100"
            onClick={(e) => e.stopPropagation()}
          >
            <div className="flex items-start justify-between gap-3">
              <div>
                <div className="text-xs font-bold uppercase tracking-wider text-[#1db954]">
                  Pacote Compilado ARM64 • R36S
                </div>
                <h2 className="text-xl font-extrabold mt-0.5">
                  KPlayer v{latestRelease.version} — Edição R36S
                </h2>
              </div>
              <button
                type="button"
                onClick={() => setShowR36sModal(false)}
                className="px-2.5 py-1 rounded-lg bg-white/10 hover:bg-white/20 text-xs cursor-pointer"
              >
                Fechar
              </button>
            </div>

            <div className="mt-4 flex gap-3.5 items-stretch">
              <div className="w-[144px] shrink-0 rounded-xl overflow-hidden border border-white/15 bg-[radial-gradient(circle_at_center,rgba(29,185,84,0.18),rgba(10,12,16,0.96))] p-2 flex items-center justify-center shadow-lg">
                <img
                  src={scraperCoverImg}
                  alt="Capa do KPlayer para R36S"
                  referrerPolicy="no-referrer"
                  className="w-full h-full object-contain"
                />
              </div>
              <div className="flex-1 rounded-xl bg-[#0c0f15] border border-white/10 p-3 text-xs space-y-1.5 min-w-0">
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Arquivo</span>
                  <span className="font-semibold text-zinc-100 truncate">
                    {r36sInfo?.filename ?? latestRelease.r36s.filename}
                  </span>
                </div>
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Lançador .sh</span>
                  <span className="font-medium text-[#1db954] truncate">
                    KPlayer.sh
                  </span>
                </div>
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Tamanho</span>
                  <span className="font-medium text-zinc-200">
                    {formatBytes(r36sInfo?.sizeBytes ?? latestRelease.r36s.sizeBytes)}
                  </span>
                </div>
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Artes Scraper</span>
                  <span className="font-medium text-[#1db954]">Capa & Marquee PNG Transparente</span>
                </div>
                {r36sInfo?.sha256 && (
                  <div className="pt-1 border-t border-white/10">
                    <div className="text-zinc-400 mb-0.5">SHA-256</div>
                    <div className="font-mono text-[9.5px] text-zinc-300 break-all leading-tight">
                      {r36sInfo.sha256}
                    </div>
                  </div>
                )}
              </div>
            </div>

            <div className="mt-3 rounded-xl bg-[#0c0f15] border border-white/10 p-2.5">
              <div className="text-[11px] font-bold text-zinc-200 mb-2">
                Artes em alta resolução em <code className="text-[#1db954]">kplayer/scraper/</code>
              </div>
              <div className="grid grid-cols-3 gap-2">
                <div className="rounded-lg overflow-hidden border border-white/10 bg-[#141923] flex flex-col">
                  <div className="h-16 flex items-center justify-center p-1.5 bg-[linear-gradient(45deg,#181c24_25%,#1f2530_25%,#1f2530_50%,#181c24_50%,#181c24_75%,#1f2530_75%)] bg-[length:12px_12px]">
                    <img
                      src={scraperMarqueeImg}
                      alt="Marquee Logo Transparente KPlayer R36S"
                      referrerPolicy="no-referrer"
                      className="max-w-full max-h-full object-contain"
                    />
                  </div>
                  <div className="text-[10px] text-center text-zinc-400 py-0.5 bg-black/70">Marquee PNG (1600×490)</div>
                </div>
                <div className="rounded-lg overflow-hidden border border-white/10 bg-black flex flex-col">
                  <img
                    src={scraperBoxartImg}
                    alt="Boxart Disco KPlayer R36S"
                    referrerPolicy="no-referrer"
                    className="w-full h-16 object-cover"
                  />
                  <div className="text-[10px] text-center text-zinc-400 py-0.5">Boxart (900×1200)</div>
                </div>
                <div className="rounded-lg overflow-hidden border border-white/10 bg-black flex flex-col">
                  <img
                    src={scraperFanartImg}
                    alt="Fanart Full HD KPlayer R36S"
                    referrerPolicy="no-referrer"
                    className="w-full h-16 object-cover"
                  />
                  <div className="text-[10px] text-center text-zinc-400 py-0.5">Fanart (1920×1080)</div>
                </div>
              </div>
            </div>

            <div className="mt-3 text-xs text-zinc-300 space-y-1.5">
              <div className="font-bold text-zinc-100">Como instalar no R36S com dArkOS ou Arch R</div>
              <ol className="list-decimal list-inside space-y-1 text-zinc-300">
                <li>Baixe e extraia <code className="text-zinc-100">{latestRelease.r36s.filename}</code>.</li>
                <li>
                  Copie <code className="text-zinc-100">KPlayer.sh</code> e a pasta{' '}
                  <code className="text-zinc-100">kplayer/</code> para{' '}
                  <code className="text-zinc-100">/roms/ports/</code>,{' '}
                  <code className="text-zinc-100">/roms2/ports/</code> ou{' '}
                  <code className="text-zinc-100">/storage/roms/ports/</code> (Arch R).
                </li>
                <li>
                  Abra <strong className="text-zinc-100">Ports → KPlayer</strong>. No Arch R, instalações sem configurações salvas começam com o tema <strong className="text-sky-400">Oceano Profundo</strong>.
                </li>
              </ol>
              <p className="text-[11px] text-zinc-400 pt-1">
                Se o KPlayer já estiver instalado, use <strong>SELECT → Verificar atualizações</strong> no console para atualizar preservando seus dados.{' '}
                <a
                  href={`https://github.com/${latestRelease.repository}/blob/${latestRelease.branch}/docs/INSTALL.md`}
                  target="_blank"
                  rel="noreferrer"
                  className="text-zinc-200 underline"
                >
                  Guia de instalação completo
                </a>
              </p>
            </div>

            <div className="mt-4 flex items-center gap-2.5">
              <a
                href="/api/r36s/download"
                download={latestRelease.r36s.filename}
                style={{ backgroundColor: theme.accent, color: theme.bg }}
                className="flex-1 py-2.5 px-4 rounded-xl text-center text-sm font-extrabold hover:brightness-110 transition-all"
              >
                ⬇ Baixar {latestRelease.r36s.filename}
              </a>
              <a
                href="/api/r36s/sha256"
                download={`${latestRelease.r36s.filename}.sha256`}
                className="py-2.5 px-3.5 rounded-xl bg-white/10 hover:bg-white/15 text-xs font-semibold text-zinc-200 transition-colors"
              >
                .sha256
              </a>
            </div>
          </div>
        </div>
      )}

      {/* KPlayer Android Edition Info & Build Modal */}
      {showAndroidModal && (
        <div
          className="fixed inset-0 z-50 bg-black/75 backdrop-blur-xs flex items-center justify-center p-4"
          onClick={() => setShowAndroidModal(false)}
        >
          <div
            className="w-full max-w-lg rounded-2xl bg-[#131720] border border-white/15 p-5 shadow-2xl text-zinc-100"
            onClick={(e) => e.stopPropagation()}
          >
            <div className="flex items-start justify-between gap-3">
              <div>
                <div className="text-xs font-bold tracking-wide text-[#1db954]">
                  Edição Android · Lado a Lado com R36S
                </div>
                <h2 className="text-xl font-extrabold mt-0.5">
                  KPlayer v2.0.4 — Android Adaptativo
                </h2>
              </div>
              <button
                type="button"
                onClick={() => setShowAndroidModal(false)}
                className="px-2.5 py-1 rounded-lg bg-white/10 hover:bg-white/20 text-xs cursor-pointer"
              >
                Fechar
              </button>
            </div>

            <div className="mt-4 flex gap-3.5 items-stretch">
              <div className="w-[128px] shrink-0 rounded-xl overflow-hidden border border-white/15 bg-black shadow-lg">
                <img
                  src={scraperBoxartImg}
                  alt="Capa KPlayer"
                  referrerPolicy="no-referrer"
                  className="w-full h-full object-cover"
                />
              </div>
              <div className="flex-1 rounded-xl bg-[#0c0f15] border border-white/10 p-3 text-xs space-y-1.5 min-w-0">
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Pacote</span>
                  <span className="font-semibold text-zinc-100 truncate">io.kplayer.android</span>
                </div>
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Stack Nativa</span>
                  <span className="font-medium text-zinc-200 truncate">Kotlin · Compose · Media3</span>
                </div>
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Layout</span>
                  <span className="font-medium text-zinc-200">Retrato, Paisagem, Dobrável & Tablet</span>
                </div>
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Android mínimo</span>
                  <span className="font-medium text-zinc-200">Android 8.0+ (API 26–35)</span>
                </div>
                <div className="flex justify-between gap-2">
                  <span className="text-zinc-400">Workflow CI</span>
                  <span className="font-medium text-[#1db954]">auto-update.yml (Release + APK)</span>
                </div>
              </div>
            </div>

            <div className="mt-4 text-xs text-zinc-300 space-y-2">
              <div className="font-bold text-zinc-100">Mesmo KPlayer, 100% adaptativo ao seu dispositivo:</div>
              <ul className="list-disc list-inside space-y-1 text-zinc-300">
                <li>Se adapta automaticamente a celulares (retrato e paisagem), dobráveis, tablets e telas grandes — alternando entre Barra Inferior, Trilho Lateral, grades multi-coluna e Now Playing em 2 painéis.</li>
                <li>Player de música com disco/capa grande, letras sincronizadas (.LRC) com toque para avançar, fila, equalizador de hardware e timer de sono.</li>
                <li>Vídeos locais e streams HLS via Media3 ExoPlayer, IPTV desbloqueado (Canais · Filmes · Séries · Usuário), Rádio Online, Placar da Bola e os mesmos 7 temas + Aviso de Transparência.</li>
              </ul>
              <p className="text-[11px] text-zinc-400 pt-1">
                O projeto nativo está em <code className="text-zinc-200">android/</code> e é compilado automaticamente no GitHub Actions gerando <code className="text-zinc-200">KPlayer-v2.0.4-Android.apk</code> e publicando a Release lado a lado com o pacote principal do R36S.
              </p>
            </div>

            <div className="mt-5 flex items-center gap-2.5">
              <button
                type="button"
                onClick={() => {
                  setShowAndroidModal(false);
                  setEditionView('android');
                }}
                style={{ backgroundColor: theme.accent, color: theme.bg }}
                className="flex-1 py-2.5 px-4 rounded-xl text-center text-sm font-extrabold hover:brightness-110 transition-all cursor-pointer"
              >
                Abrir Preview Android Adaptativo
              </button>
              <button
                type="button"
                onClick={() => {
                  setShowAndroidModal(false);
                  setEditionView('split');
                }}
                className="py-2.5 px-3.5 rounded-xl bg-white/10 hover:bg-white/15 text-xs font-semibold text-zinc-200 transition-colors cursor-pointer"
              >
                Ver Lado a Lado
              </button>
            </div>
          </div>
        </div>
      )}
      {showSitePreview && (
        <div className="fixed inset-0 z-[70] flex flex-col bg-[#080a0d]">
          <div className="h-10 px-3 bg-[#101318] border-b border-white/10 flex items-center justify-between gap-3 shrink-0">
            <div className="flex items-center gap-3 min-w-0">
              <button
                type="button"
                onClick={() => setShowSitePreview(false)}
                className="px-2.5 py-1 rounded-md text-xs font-semibold bg-white/10 hover:bg-white/15 text-zinc-100 transition-colors cursor-pointer whitespace-nowrap"
              >
                ← Voltar ao Player R36S
              </button>
              <span className="text-xs text-zinc-400 truncate">
                Visualizando /site/ (pronto para GitHub Pages)
              </span>
            </div>
            <a
              href="/site/"
              className="text-xs font-medium text-[#20d37a] hover:underline whitespace-nowrap shrink-0"
            >
              Abrir /site/ direto
            </a>
          </div>
          <iframe
            src="/site/"
            title="Site de download do K Player"
            className="flex-1 w-full border-0 bg-[#080a0d]"
          />
        </div>
      )}
    </div>
    </UpdateBannerContext.Provider>
  );
}
