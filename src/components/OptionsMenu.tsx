import React, { forwardRef, useCallback, useEffect, useImperativeHandle, useMemo, useState } from 'react';
import {
  ChevronLeft,
  ChevronRight,
  Cpu,
  Download,
  Gamepad2,
  LayoutGrid,
  LogOut,
  Music,
  Sun,
  Wifi,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import { LANGUAGE_NAMES, tr } from '../i18n';
import type {
  AppUpdateStatus,
  EqPresetName,
  LanguageCode,
  MediaTrack,
  OptionsContext,
  PlaybackHistoryEntry,
  RepeatMode,
  VideoFit,
  WeatherLocation,
  WeatherMode,
} from '../types';
import { formatWeatherLocationShort } from '../utils/weather';
import {
  CommandHintStrip,
  modernCardStyle,
  modernPanelStyle,
  modernPillStyle,
  rgbToRgba,
  themeHairline,
} from './R36SIcons';
import {
  formatCrossfadeLabel,
  formatDurationCompact,
  formatTimeShort,
  getTopArtists,
  getTopTracks,
  type AudioLabSettings,
  type ListeningStats,
  type TrackBookmark,
} from '../utils/audioLab';
import {
  BATTERY_PROFILE_LABELS,
  getBatteryProfileSummary,
  type GamePlaylistRule,
  type GamerModeSettings,
} from '../utils/gamerMode';
import {
  formatLyricOffset,
  formatPeerMode,
  type ConnectivitySettings,
} from '../utils/connectivity';
import type { R36SButton } from './R36SControls';

import {
  formatScreensaverTimeout,
  SCREENSAVER_TIMEOUT_OPTIONS,
  SCREENSAVER_VIZ_LABELS,
} from './ScreensaverOverlay';

export interface OptionsMenuHandle {
  handleButton: (btn: R36SButton) => void;
  openSection: (sec: OptionSectionId) => void;
}

export type OptionSectionId =
  | 'root'
  | 'cat_controls'
  | 'cat_audio'
  | 'cat_display'
  | 'cat_home'
  | 'cat_network'
  | 'cat_system'
  | 'video_opts'
  | 'music_opts'
  | 'iptv_opts'
  | 'radio_opts'
  | 'displayMode'
  | 'weather'
  | 'screensaver'
  | 'language'
  | 'playback_rate'
  | 'playback_eq'
  | 'playback_repeat'
  | 'playback_fit'
  | 'sleep'
  | 'bookmarks'
  | 'stats'
  | 'game_playlists'
  | 'update';

export interface OptionsMenuProps {
  theme: KpTheme;
  themeIndex: number;
  language: LanguageCode;
  locationLabel: string;
  toast: string | null;
  context: OptionsContext;
  initialSection?: OptionSectionId;
  playbackRate: number;
  videoFit: VideoFit;
  repeatMode: RepeatMode;
  shuffle: boolean;
  eqIdx: number;
  eqPresets: Array<{ name: EqPresetName }>;
  sleepIdx: number;
  sleepOptions: readonly number[];
  r36sDisplayMode: 'auto' | 'r36s' | 'square' | 'wide';
  displayModes: Array<{ id: 'auto' | 'r36s' | 'square' | 'wide'; label: string }>;
  stageSize: { w: number; h: number };
  weatherMode: WeatherMode;
  weatherLocation: WeatherLocation | null;
  activeTrack: MediaTrack | null;
  favoriteTrackIds: string[];
  history: PlaybackHistoryEntry[];
  radioCategoryLabel?: string;
  updateStatus: AppUpdateStatus | null;
  updateChecking: boolean;
  updateApplying: boolean;
  updateMessage: string | null;
  updateProgress: number;
  updateStage: string | null;
  updateDetail: string | null;
  screensaverTimeoutSec: number;
  screensaverVizStyle: number;
  screensaverShowClock: boolean;
  screensaverShowLyrics: boolean;
  uiSfxEnabled: boolean;
  swapAb?: boolean;
  bgAudioPreview: boolean;
  adultSectionUnlocked: boolean;
  adultPinEnabled: boolean;
  brightnessPct: number;
  sleepAction: 'pause' | 'poweroff';
  savedPlaylistsCount: number;
  audioLab?: AudioLabSettings;
  abLoop?: { trackId: string | null; aMs: number | null; bMs: number | null };
  bookmarks?: TrackBookmark[];
  listeningStats?: ListeningStats;
  currentPlaybackMs?: number;
  onCycleCrossfade?: () => void;
  onToggleGapless?: () => void;
  onToggleLoudness?: () => void;
  onToggleSleepFadeOut?: () => void;
  onToggleSleepEndOfTrack?: () => void;
  onSetAbPointA?: () => void;
  onSetAbPointB?: () => void;
  onClearAbLoop?: () => void;
  onAddBookmark?: () => void;
  onJumpBookmark?: (bm: TrackBookmark) => void;
  onDeleteBookmark?: (id: string) => void;
  onResetListeningStats?: () => void;
  gamerMode?: GamerModeSettings;
  holdLocked?: boolean;
  gameAudioDucked?: boolean;
  gameMixPct?: number;
  onToggleGameDuck?: () => void;
  onStepGameMix?: (delta: number) => void;
  onToggleHoldLock?: () => void;
  onToggleHoldCombo?: () => void;
  onToggleHoldDim?: () => void;
  onCycleBatteryProfile?: () => void;
  onToggleAutoEco?: () => void;
  onToggleGamePlaylistRule?: (id: string) => void;
  onApplyGamePlaylistRule?: (rule: GamePlaylistRule) => void;
  connectivity?: ConnectivitySettings;
  onStepLyricOffset?: (deltaMs: number) => void;
  onToggleAutoCover?: () => void;
  dynamicCoverTheme?: boolean;
  onToggleDynamicCoverTheme?: () => void;
  onToggleAutoLyrics?: () => void;
  onToggleWebRemote?: () => void;
  onCyclePeerMode?: () => void;
  onExportBackup?: () => void;
  openedFromHome?: boolean;
  onEnrichTrackMetadata?: () => void;
  onSaveEmbeddedTrack?: () => void;
  onDownloadTrackLrc?: () => void;
  onDownloadTrackCover?: () => void;
  onToggleVisualizer?: () => void;
  onSetThemeIndex: (idx: number) => void;
  onSetLanguage: (lang: LanguageCode) => void;
  onSetDisplayMode: (mode: 'auto' | 'r36s' | 'square' | 'wide') => void;
  onStartEditHomeBlocks?: () => void;
  onResetHomeBlocks?: () => void;
  onToggleUiSfx: () => void;
  onToggleSwapAb?: () => void;
  onMinimizeBg?: () => void;
  onToggleBgAudioPreview: () => void;
  onToggleAdultSection: () => void;
  onConfigureAdultPin: () => void;
  onStepBrightness: (delta: number) => void;
  onToggleSleepAction: () => void;
  onOpenWifiTransfer: () => void;
  onOpenDiagnostics: () => void;
  onOpenPlaylists: () => void;
  onTriggerScreenOff: () => void;
  onToggleVideoLock: () => void;
  onCycleScreensaverTimeout: () => void;
  onCycleScreensaverViz: () => void;
  onToggleScreensaverClock: () => void;
  onToggleScreensaverLyrics: () => void;
  onStartScreensaverNow: () => void;
  onOpenCommandsTutorial: () => void;
  onSetPlaybackRate: (rate: number) => void;
  onSetVideoFit: (fit: VideoFit) => void;
  onSetRepeatMode: (mode: RepeatMode) => void;
  onToggleShuffle: () => void;
  onSetEqIdx: (idx: number) => void;
  onSetSleepIdx: (idx: number) => void;
  onEnableIpWeather: () => Promise<void>;
  onOpenWeatherManual: () => void;
  onOpenWeatherScreen: () => void;
  onDisableWeather: () => void;
  onToggleFavTrack: () => void;
  onOpenFavorites: () => void;
  onResumeMedia: () => void;
  onIptvSearch?: () => void;
  onIptvCycleSource?: () => void;
  onIptvRefresh?: () => void;
  onIptvAddUrl?: () => void;
  onRadioToggleFav?: () => void;
  onRadioCycleCategory?: () => void;
  onRadioRefresh?: () => void;
  onOpenTerms: () => void;
  onExitApp: () => void;
  onCheckUpdate: (force?: boolean) => Promise<void>;
  onApplyUpdate: (force?: boolean) => Promise<void>;
  onSaveUpdateRepo: (repo: string) => Promise<boolean>;
  onClose: () => void;
}

type RootCategoryId = 'controls' | 'audio' | 'display' | 'home' | 'network' | 'system';

const CAT_SECTIONS: ReadonlySet<OptionSectionId> = new Set([
  'cat_controls',
  'cat_audio',
  'cat_display',
  'cat_home',
  'cat_network',
  'cat_system',
]);

interface MenuEntry {
  id: string;
  label: string;
  group?: RootCategoryId;
  value?: string;
  subtitle?: string;
  badge?: string;
  leadingTag?: string;
  accentDot?: string;
  selected?: boolean;
  danger?: boolean;
  hideChevron?: boolean;
  onSelect: () => void;
  onStep?: (direction: number) => void;
}

const SPEED_STEPS = [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0];

function contextToSection(ctx: OptionsContext): OptionSectionId {
  if (ctx === 'video') return 'video_opts';
  if (ctx === 'music') return 'music_opts';
  if (ctx === 'iptv') return 'iptv_opts';
  if (ctx === 'radio') return 'radio_opts';
  return 'root';
}

export const OptionsMenu = forwardRef<OptionsMenuHandle, OptionsMenuProps>(function OptionsMenu(
  props,
  ref
) {
  const {
    theme,
    themeIndex,
    language,
    locationLabel,
    toast,
    context,
    initialSection,
    playbackRate,
    videoFit,
    repeatMode,
    shuffle,
    eqIdx,
    eqPresets,
    sleepIdx,
    sleepOptions,
    r36sDisplayMode,
    displayModes,
    stageSize,
    weatherMode,
    weatherLocation,
    activeTrack,
    favoriteTrackIds,
    history,
    radioCategoryLabel,
    updateStatus,
    updateChecking,
    updateApplying,
    updateMessage,
    updateProgress,
    updateStage,
    updateDetail,
    screensaverTimeoutSec,
    screensaverVizStyle,
    screensaverShowClock,
    screensaverShowLyrics,
    uiSfxEnabled,
    swapAb = false,
    bgAudioPreview,
    adultSectionUnlocked,
    adultPinEnabled,
    brightnessPct,
    sleepAction,
    savedPlaylistsCount,
    audioLab,
    abLoop,
    bookmarks = [],
    listeningStats,
    currentPlaybackMs = 0,
    onCycleCrossfade,
    onToggleGapless,
    onToggleLoudness,
    onToggleSleepFadeOut,
    onToggleSleepEndOfTrack,
    onSetAbPointA,
    onSetAbPointB,
    onClearAbLoop,
    onAddBookmark,
    onJumpBookmark,
    onDeleteBookmark,
    onResetListeningStats,
    gamerMode,
    holdLocked = false,
    gameAudioDucked = false,
    gameMixPct = 55,
    onToggleGameDuck,
    onStepGameMix,
    onToggleHoldLock,
    onToggleHoldCombo,
    onToggleHoldDim,
    onCycleBatteryProfile,
    onToggleAutoEco,
    onToggleGamePlaylistRule,
    onApplyGamePlaylistRule,
    connectivity,
    onStepLyricOffset,
    onToggleAutoCover,
    dynamicCoverTheme = true,
    onToggleDynamicCoverTheme,
    onToggleAutoLyrics,
    onToggleWebRemote,
    onCyclePeerMode,
    onExportBackup,
    openedFromHome = false,
    onEnrichTrackMetadata,
    onSaveEmbeddedTrack,
    onDownloadTrackLrc,
    onDownloadTrackCover,
    onToggleVisualizer,
    onSetThemeIndex,
    onSetLanguage,
    onSetDisplayMode,
    onStartEditHomeBlocks,
    onResetHomeBlocks,
    onToggleUiSfx,
    onToggleSwapAb,
    onMinimizeBg,
    onToggleBgAudioPreview,
    onToggleAdultSection,
    onConfigureAdultPin,
    onStepBrightness,
    onToggleSleepAction,
    onOpenWifiTransfer,
    onOpenDiagnostics,
    onOpenPlaylists,
    onTriggerScreenOff,
    onToggleVideoLock,
    onCycleScreensaverTimeout,
    onCycleScreensaverViz,
    onToggleScreensaverClock,
    onToggleScreensaverLyrics,
    onStartScreensaverNow,
    onOpenCommandsTutorial,
    onSetPlaybackRate,
    onSetVideoFit,
    onSetRepeatMode,
    onToggleShuffle,
    onSetEqIdx,
    onSetSleepIdx,
    onEnableIpWeather,
    onOpenWeatherManual,
    onOpenWeatherScreen,
    onDisableWeather,
    onToggleFavTrack,
    onOpenFavorites,
    onResumeMedia,
    onIptvSearch,
    onIptvCycleSource,
    onIptvRefresh,
    onIptvAddUrl,
    onRadioToggleFav,
    onRadioCycleCategory,
    onRadioRefresh,
    onOpenTerms,
    onExitApp,
    onCheckUpdate,
    onApplyUpdate,
    onSaveUpdateRepo,
    onClose,
  } = props;

  const entrySection = useMemo<OptionSectionId>(
    () => initialSection ?? contextToSection(context),
    [initialSection, context]
  );

  const [section, setSection] = useState<OptionSectionId>(entrySection);
  const [returnSection, setReturnSection] = useState<OptionSectionId>(entrySection);
  const [cursor, setCursor] = useState<number>(0);
  const [repoInput, setRepoInput] = useState<string>(updateStatus?.repository ?? '');
  const [repoSaving, setRepoSaving] = useState<boolean>(false);
  const [reinstallArmed, setReinstallArmed] = useState<boolean>(false);
  const [statsPeriod, setStatsPeriod] = useState<'total' | 'month' | 'week'>('total');

  useEffect(() => {
    const safeSec = entrySection;
    setSection(safeSec);
    setReturnSection(safeSec);
    setCursor(0);
    setReinstallArmed(false);
  }, [entrySection]);

  useEffect(() => {
    if (section !== 'update' || updateStatus?.updateAvailable) {
      setReinstallArmed(false);
    }
  }, [section, updateStatus?.updateAvailable]);

  useEffect(() => {
    if (updateStatus?.repository) {
      setRepoInput((prev) => prev || updateStatus.repository);
    }
  }, [updateStatus?.repository]);

  const goSection = useCallback(
    (next: OptionSectionId, parent?: OptionSectionId) => {
      if (parent) setReturnSection(parent);
      setSection(next);
      setCursor(0);
    },
    []
  );

  const goBack = useCallback(() => {
    if (section === entrySection) {
      onClose();
      return;
    }
    if (CAT_SECTIONS.has(section)) {
      goSection('root');
      return;
    }
    if (
      section === 'playback_rate' ||
      section === 'playback_eq' ||
      section === 'playback_repeat' ||
      section === 'playback_fit' ||
      section === 'bookmarks' ||
      section === 'stats' ||
      section === 'game_playlists'
    ) {
      goSection(CAT_SECTIONS.has(returnSection) ? returnSection : returnSection);
      return;
    }
    if (
      section === 'sleep' ||
      section === 'screensaver' ||
      section === 'weather' ||
      section === 'displayMode' ||
      section === 'language' ||
      section === 'update'
    ) {
      if (
        CAT_SECTIONS.has(returnSection) ||
        returnSection === 'music_opts' ||
        returnSection === 'radio_opts' ||
        returnSection === 'root'
      ) {
        goSection(returnSection);
        return;
      }
      goSection('root');
      return;
    }
    if (section === 'root' && entrySection !== 'root') {
      goSection(entrySection);
      return;
    }
    goSection('root');
  }, [section, entrySection, returnSection, onClose, goSection]);

  const activeDisplayLabel = useMemo(() => {
    if (r36sDisplayMode === 'auto') {
      return `${tr('Auto (Adaptativo)', language)} (${stageSize.w}×${stageSize.h})`;
    }
    return displayModes.find((m) => m.id === r36sDisplayMode)?.label ?? 'Auto';
  }, [r36sDisplayMode, displayModes, language, stageSize.w, stageSize.h]);

  const repeatLabel =
    repeatMode === 1
      ? tr('Repetir faixa', language)
      : repeatMode === 2
      ? tr('Repetir fila', language)
      : tr('Desativada', language);

  const fitLabel =
    videoFit === 0
      ? tr('Proporção original', language)
      : videoFit === 1
      ? tr('Preencher (corte)', language)
      : tr('Esticar', language);

  const weatherSummary = useMemo(() => {
    const locStr = formatWeatherLocationShort(weatherLocation);
    if (weatherMode === 'ip') return locStr ? `IP · ${locStr}` : 'Localização por IP';
    if (weatherMode === 'manual') return locStr ? `Manual · ${locStr}` : 'Cidade manual';
    return 'Não configurado';
  }, [weatherMode, weatherLocation]);

  const sectionTitle = useMemo(() => {
    const titles: Record<OptionSectionId, string> = {
      root: tr('Opções', language),
      cat_controls: 'Opções › Controles e Botões',
      cat_audio: 'Opções › Áudio e Música',
      cat_display: 'Opções › Tela e Aparência',
      cat_home: 'Opções › Menu Principal',
      cat_network: 'Opções › Rede e Dispositivos',
      cat_system: 'Opções › Sistema e Bateria',
      video_opts: 'Opções do Player de Vídeo',
      music_opts: 'Opções de Música',
      iptv_opts: 'Opções de TV e Séries',
      radio_opts: 'Opções de Rádio Online',
      displayMode: tr('Adaptação de tela', language),
      weather: 'Clima e Localização',
      screensaver: 'Protetor de Tela',
      language: tr('Idioma', language),
      playback_rate: tr('Velocidade', language),
      playback_eq: tr('Equalizador', language),
      playback_repeat: tr('Modo de repetição', language),
      playback_fit: tr('Formato da imagem', language),
      sleep: tr('Timer de sono', language),
      bookmarks: 'Marcadores & Loop A-B',
      stats: 'Retrospectiva K Player',
      game_playlists: 'Playlists por Jogo / Gênero',
      update: 'Verificar atualizações',
    };
    return titles[section];
  }, [section, language]);

  const sectionSubtitle = useMemo(() => {
    if (section === 'root') return 'Entre em uma categoria para ajustar';
    if (section === 'cat_controls') return 'Troca A/B, modo bolso e guia de comandos';
    if (section === 'cat_audio') return 'Crossfade, capas, letras, sono e mixer de jogos';
    if (section === 'cat_display') return 'Cor dinâmica da capa, brilho, protetor e idioma';
    if (section === 'cat_home') return 'Organize ou restaure os blocos da tela inicial';
    if (section === 'cat_network') return 'Wi-Fi, controle QR, clima e backup';
    if (section === 'cat_system') return 'Economia de bateria, diagnóstico e termos';
    if (section === 'video_opts') return 'Controles da reprodução de vídeo';
    if (section === 'music_opts') return 'Controles da reprodução de música';
    if (section === 'iptv_opts') return 'Pesquisa, abas, EPG e links M3U';
    if (section === 'radio_opts') return 'Favoritas, categorias, protetor e sono';
    if (section === 'screensaver') return 'Visualizadores WMP, relógio e letras (.LRC)';
    if (section === 'bookmarks') return 'Repita um trecho (A-B) ou salve pontos da faixa';
    if (section === 'stats') return 'Histórico local do que você mais ouviu';
    if (section === 'game_playlists') return 'Trilha e volume sugeridos por gênero ou jogo';
    return 'B para alterar · A para voltar';
  }, [section]);

  const entries: MenuEntry[] = useMemo(() => {
    // 1. Contextual Video Player Options ONLY
    if (section === 'video_opts') {
      return [
        {
          id: 'vid-rate',
          label: tr('Velocidade', language),
          value: `${playbackRate.toFixed(2)}x`,
          onSelect: () => goSection('playback_rate', 'video_opts'),
        },
        {
          id: 'vid-fit',
          label: tr('Formato da imagem', language),
          value: fitLabel,
          onSelect: () => goSection('playback_fit', 'video_opts'),
        },
        {
          id: 'vid-bright',
          label: 'Brilho da tela',
          value: `${brightnessPct}%`,
          onSelect: () => onStepBrightness(brightnessPct >= 100 ? -80 : 10),
        },
        {
          id: 'vid-lock',
          label: 'Travar controles do vídeo',
          value: 'Alternar',
          onSelect: () => {
            onClose();
            onToggleVideoLock();
          },
        },
        {
          id: 'vid-repeat',
          label: tr('Modo de repetição', language),
          value: repeatLabel,
          onSelect: () => goSection('playback_repeat', 'video_opts'),
        },
        {
          id: 'vid-resume',
          label: tr('Retomar mídia', language),
          value: activeTrack?.title ?? tr('Abra uma mídia', language),
          onSelect: onResumeMedia,
        },
        {
          id: 'vid-general',
          label: 'Configurações gerais',
          value: 'Clima, Idioma, Atualizações',
          onSelect: () => goSection('root', 'video_opts'),
        },
      ];
    }

    // 2. Contextual Music Player Options ONLY
    if (section === 'music_opts') {
      return [
        {
          id: 'mus-shuffle',
          label: tr('Aleatório', language),
          value: tr(shuffle ? 'Ativada' : 'Desativada', language),
          selected: shuffle,
          onSelect: onToggleShuffle,
        },
        {
          id: 'mus-screenoff',
          label: 'Apagar tela (Modo Bolso)',
          value: 'Áudio continua',
          onSelect: () => {
            onClose();
            onTriggerScreenOff();
          },
        },
        {
          id: 'mus-bright',
          label: 'Brilho da tela',
          value: `${brightnessPct}%`,
          onSelect: () => onStepBrightness(brightnessPct >= 100 ? -80 : 10),
        },
        {
          id: 'mus-eq',
          label: tr('Equalizador', language),
          value: eqIdx === 0 ? tr('Desativada', language) : eqPresets[eqIdx]?.name ?? 'Flat',
          onSelect: () => goSection('playback_eq', 'music_opts'),
        },
        {
          id: 'mus-fav',
          label: tr('Favoritar faixa', language),
          value: activeTrack
            ? tr(favoriteTrackIds.includes(activeTrack.id) ? 'Favoritada' : 'Adicionar', language)
            : tr('Abra uma mídia', language),
          onSelect: onToggleFavTrack,
        },
        {
          id: 'mus-myfavs',
          label: tr('Minhas favoritas', language),
          value: `${favoriteTrackIds.length}`,
          onSelect: onOpenFavorites,
        },
        {
          id: 'mus-playlists',
          label: 'Playlists salvas (.m3u)',
          value: `${savedPlaylistsCount} salvas`,
          onSelect: () => {
            onClose();
            onOpenPlaylists();
          },
        },
        {
          id: 'mus-repeat',
          label: tr('Modo de repetição', language),
          value: repeatLabel,
          onSelect: () => goSection('playback_repeat', 'music_opts'),
        },
        {
          id: 'mus-resume',
          label: tr('Retomar mídia', language),
          value: activeTrack?.title ?? tr('Abra uma mídia', language),
          onSelect: onResumeMedia,
        },
        {
          id: 'mus-rate',
          label: tr('Velocidade', language),
          value: `${playbackRate.toFixed(2)}x`,
          onSelect: () => goSection('playback_rate', 'music_opts'),
        },
        {
          id: 'mus-screensaver',
          label: 'Protetor de tela',
          value: formatScreensaverTimeout(screensaverTimeoutSec),
          onSelect: () => goSection('screensaver', 'music_opts'),
        },
        {
          id: 'mus-sleep',
          label: tr('Timer de sono', language),
          value: sleepIdx === 0 ? tr('Desativada', language) : `${sleepOptions[sleepIdx]} min`,
          onSelect: () => goSection('sleep', 'music_opts'),
        },
        ...(audioLab
          ? [
              {
                id: 'mus-crossfade',
                label: 'Crossfade / Gapless',
                value: formatCrossfadeLabel(audioLab.crossfadeSec, audioLab.gapless),
                selected: audioLab.crossfadeSec > 0 || audioLab.gapless,
                onSelect: () => onCycleCrossfade?.(),
              },
              {
                id: 'mus-loudness',
                label: 'Volume normalizado',
                value: audioLab.loudnessNorm ? 'Ativado' : 'Desativado',
                selected: audioLab.loudnessNorm,
                onSelect: () => onToggleLoudness?.(),
              },
              {
                id: 'mus-bookmarks',
                label: 'Marcadores & Loop A-B',
                value:
                  abLoop && abLoop.trackId === activeTrack?.id && abLoop.aMs !== null && abLoop.bMs !== null
                    ? `${formatTimeShort(abLoop.aMs)}→${formatTimeShort(abLoop.bMs)}`
                    : `${bookmarks.length} salvo(s)`,
                onSelect: () => goSection('bookmarks', 'music_opts'),
              },
              {
                id: 'mus-stats',
                label: 'Retrospectiva K Player',
                value: listeningStats ? formatDurationCompact(listeningStats.totalSeconds) : '0s',
                onSelect: () => goSection('stats', 'music_opts'),
              },
              ...(onToggleVisualizer
                ? [
                    {
                      id: 'mus-fn-viz',
                      label: 'Abrir visualizador (botão FN)',
                      value: 'Tela cheia ›',
                      onSelect: () => onToggleVisualizer(),
                    },
                  ]
                : []),
              ...(onEnrichTrackMetadata
                ? [
                    {
                      id: 'mus-enrich-meta',
                      label: 'Buscar capa e letra (online + offline)',
                      value: 'iTunes + LRCLIB',
                      onSelect: () => onEnrichTrackMetadata(),
                    },
                  ]
                : []),
              ...(onSaveEmbeddedTrack
                ? [
                    {
                      id: 'mus-embed-mp3',
                      label: 'Salvar capa e letra na música (MP3)',
                      value: 'Embutir tags',
                      onSelect: () => onSaveEmbeddedTrack(),
                    },
                  ]
                : []),
              ...(onDownloadTrackLrc
                ? [
                    {
                      id: 'mus-dl-lrc',
                      label: 'Baixar letra (.lrc)',
                      value: 'Offline',
                      onSelect: () => onDownloadTrackLrc(),
                    },
                  ]
                : []),
              ...(onDownloadTrackCover
                ? [
                    {
                      id: 'mus-dl-cover',
                      label: 'Baixar capa do álbum (.jpg)',
                      value: '600×600',
                      onSelect: () => onDownloadTrackCover(),
                    },
                  ]
                : []),
              ...(connectivity
                ? [
                    {
                      id: 'mus-cover-auto',
                      label: 'Baixar capa do álbum automaticamente',
                      value: connectivity.autoFetchCover ? 'Ativada' : 'Desativada',
                      selected: connectivity.autoFetchCover,
                      onSelect: () => onToggleAutoCover?.(),
                    },
                    ...(onToggleDynamicCoverTheme
                      ? [
                          {
                            id: 'mus-dyn-cover',
                            label: 'Cor da capa no tema',
                            value: dynamicCoverTheme ? 'Ativada' : 'Desativada',
                            selected: dynamicCoverTheme,
                            onSelect: () => onToggleDynamicCoverTheme(),
                          },
                        ]
                      : []),
                    {
                      id: 'mus-lrc-auto',
                      label: 'Sincronizar letras (.lrc) auto',
                      value: connectivity.autoFetchLyrics ? 'Ativada' : 'Desativada',
                      selected: connectivity.autoFetchLyrics,
                      onSelect: () => onToggleAutoLyrics?.(),
                    },
                    {
                      id: 'mus-lrc-offset',
                      label: 'Sincronia da letra (.lrc)',
                      value: formatLyricOffset(connectivity.lyricOffsetMs),
                      onSelect: () => onStepLyricOffset?.(connectivity.lyricOffsetMs >= 5000 ? -10000 : 500),
                      onStep: (d: number) => onStepLyricOffset?.(d * 500),
                    },
                  ]
                : []),
            ]
          : []),
        {
          id: 'mus-general',
          label: 'Configurações gerais',
          value: 'Clima, Idioma, Atualizações',
          onSelect: () => goSection('root', 'music_opts'),
        },
      ];
    }

    // 3. Contextual TV / IPTV Options ONLY (Seção +18 & PIN live EXCLUSIVELY here)
    if (section === 'iptv_opts') {
      return [
        {
          id: 'iptv-search',
          label: 'Pesquisar canais / séries / filmes',
          value: 'Digitar busca',
          onSelect: () => {
            onClose();
            onIptvSearch?.();
          },
        },
        {
          id: 'iptv-tab',
          label: adultSectionUnlocked
            ? 'Alternar aba (Canais / Filmes / Séries / Usuário / +18)'
            : 'Alternar aba (Canais / Filmes / Séries / Usuário)',
          value: 'Trocar',
          onSelect: () => {
            onClose();
            onIptvCycleSource?.();
          },
        },
        {
          id: 'iptv-refresh',
          label: 'Atualizar listas e EPG',
          value: 'Recarregar',
          onSelect: () => {
            onClose();
            onIptvRefresh?.();
          },
        },
        {
          id: 'iptv-add',
          label: 'Adicionar URL M3U (Usuário)',
          value: 'Teclado',
          onSelect: () => {
            onClose();
            onIptvAddUrl?.();
          },
        },
        {
          id: 'iptv-adult-18',
          label: tr('Seção +18', language),
          value: adultSectionUnlocked ? tr('Desbloqueado', language) : tr('Bloqueado', language),
          badge: adultSectionUnlocked ? '+18' : undefined,
          onSelect: onToggleAdultSection,
        },
        {
          id: 'iptv-adult-pin',
          label: 'PIN da Seção +18 (4 direções)',
          value: adultPinEnabled ? 'Ativo (Alterar)' : 'Desativado (Ativar)',
          selected: adultPinEnabled,
          onSelect: onConfigureAdultPin,
        },
        {
          id: 'iptv-terms',
          label: tr('Termos de uso', language),
          value: tr('Abrir', language),
          onSelect: onOpenTerms,
        },
        {
          id: 'iptv-general',
          label: 'Configurações gerais',
          value: 'Clima, Idioma, Atualizações',
          onSelect: () => goSection('root', 'iptv_opts'),
        },
      ];
    }

    // 4. Contextual Radio Options ONLY
    if (section === 'radio_opts') {
      return [
        {
          id: 'rad-screenoff',
          label: 'Apagar tela (Modo Bolso)',
          value: 'Rádio continua',
          onSelect: () => {
            onClose();
            onTriggerScreenOff();
          },
        },
        {
          id: 'rad-bright',
          label: 'Brilho da tela',
          value: `${brightnessPct}%`,
          onSelect: () => onStepBrightness(brightnessPct >= 100 ? -80 : 10),
        },
        {
          id: 'rad-fav',
          label: 'Favoritar estação atual',
          value: 'Alternar',
          onSelect: () => {
            onRadioToggleFav?.();
          },
        },
        {
          id: 'rad-cat',
          label: 'Categoria de rádio',
          value: radioCategoryLabel ?? 'Alternar',
          onSelect: () => {
            onRadioCycleCategory?.();
          },
        },
        {
          id: 'rad-refresh',
          label: 'Atualizar estações',
          value: 'Recarregar',
          onSelect: () => {
            onClose();
            onRadioRefresh?.();
          },
        },
        {
          id: 'rad-screensaver',
          label: 'Protetor de tela',
          value: formatScreensaverTimeout(screensaverTimeoutSec),
          onSelect: () => goSection('screensaver', 'radio_opts'),
        },
        {
          id: 'rad-sleep',
          label: tr('Timer de sono', language),
          value: sleepIdx === 0 ? tr('Desativada', language) : `${sleepOptions[sleepIdx]} min`,
          onSelect: () => goSection('sleep', 'radio_opts'),
        },
        {
          id: 'rad-terms',
          label: tr('Termos de uso', language),
          value: tr('Abrir', language),
          onSelect: onOpenTerms,
        },
        {
          id: 'rad-general',
          label: 'Configurações gerais',
          value: 'Clima, Idioma, Atualizações',
          onSelect: () => goSection('root', 'radio_opts'),
        },
      ];
    }

    // 5. General Root Options: Main-menu style submenu grid (6 categories + Update + Exit)
    if (section === 'root' || CAT_SECTIONS.has(section)) {
      const updBadge = updateStatus?.updateAvailable
        ? `v${updateStatus.latestVersion}`
        : undefined;
      const updValue = updateStatus?.updateAvailable
        ? `Nova v${updateStatus.latestVersion}`
        : `v${updateStatus?.currentVersion ?? '3.5.10'}`;

      const controlsItems: MenuEntry[] = [
        ...(onToggleSwapAb
          ? [
              {
                id: 'swap-ab',
                group: 'controls' as RootCategoryId,
                label: 'Trocar botões A e B',
                value: swapAb ? 'A confirma · B volta' : 'B confirma · A volta',
                selected: swapAb,
                onSelect: onToggleSwapAb,
                onStep: () => onToggleSwapAb(),
              },
            ]
          : []),
        ...(gamerMode
          ? [
              {
                id: 'gamer-hold',
                group: 'controls' as RootCategoryId,
                label: 'Modo Bolso / Trava de Botões',
                value: holdLocked ? 'Travado' : gamerMode.holdCombo,
                selected: holdLocked,
                badge: 'HOLD',
                onSelect: () => onToggleHoldLock?.(),
              },
              {
                id: 'gamer-hold-combo',
                group: 'controls' as RootCategoryId,
                label: 'Combo para destravar',
                value: gamerMode.holdCombo,
                onSelect: () => onToggleHoldCombo?.(),
              },
              {
                id: 'gamer-hold-dim',
                group: 'controls' as RootCategoryId,
                label: 'Apagar tela ao travar',
                value: gamerMode.holdDimToMin ? 'Ativo' : 'Desativado',
                selected: gamerMode.holdDimToMin,
                onSelect: () => onToggleHoldDim?.(),
              },
            ]
          : []),
        {
          id: 'commands',
          group: 'controls',
          label: 'Rever comandos',
          value: 'Tutorial do controle',
          onSelect: onOpenCommandsTutorial,
        },
      ];

      const audioItems: MenuEntry[] = [
        ...(onMinimizeBg
          ? [
              {
                id: 'minimize-bg',
                group: 'audio' as RootCategoryId,
                label: 'Minimizar (manter música)',
                value: '2º plano',
                badge: 'IPC',
                onSelect: onMinimizeBg,
              },
            ]
          : []),
        {
          id: 'bg-audio-preview',
          group: 'audio',
          label: 'Mini-Player no Sistema Inteiro',
          value: bgAudioPreview ? 'Ativo no R36S' : 'Desativado',
          selected: bgAudioPreview,
          onSelect: onToggleBgAudioPreview,
        },
        ...(gamerMode
          ? [
              {
                id: 'gamer-duck',
                group: 'audio' as RootCategoryId,
                label: 'Mixer Jogo + Música (reduzir)',
                value: gameAudioDucked ? `Ativo (${gameMixPct}%)` : '100% música',
                selected: gameAudioDucked,
                onSelect: () => onToggleGameDuck?.(),
              },
              {
                id: 'gamer-mix-pct',
                group: 'audio' as RootCategoryId,
                label: 'Volume da música no jogo',
                value: `${gameMixPct}%`,
                onSelect: () => onStepGameMix?.(gameMixPct >= 100 ? -90 : 10),
                onStep: (d: number) => onStepGameMix?.(d * 10),
              },
              {
                id: 'gamer-playlists',
                group: 'audio' as RootCategoryId,
                label: 'Playlists por jogo / gênero',
                value: `${gamerMode.gamePlaylistRules.filter((r) => r.enabled).length} ativas`,
                onSelect: () => goSection('game_playlists', 'cat_audio'),
              },
            ]
          : []),
        ...(audioLab
          ? [
              {
                id: 'audio-crossfade',
                group: 'audio' as RootCategoryId,
                label: 'Crossfade entre faixas',
                value: audioLab.crossfadeSec > 0 ? `${audioLab.crossfadeSec}s` : 'Desativado',
                selected: audioLab.crossfadeSec > 0,
                onSelect: () => onCycleCrossfade?.(),
              },
              {
                id: 'audio-gapless',
                group: 'audio' as RootCategoryId,
                label: 'Reprodução contínua (Gapless)',
                value: audioLab.gapless ? 'Ativada' : 'Desativada',
                selected: audioLab.gapless,
                onSelect: () => onToggleGapless?.(),
              },
              {
                id: 'audio-loudness',
                group: 'audio' as RootCategoryId,
                label: 'Volume normalizado (ReplayGain)',
                value: audioLab.loudnessNorm ? 'Ativado' : 'Desativado',
                selected: audioLab.loudnessNorm,
                onSelect: () => onToggleLoudness?.(),
              },
              {
                id: 'audio-bookmarks',
                group: 'audio' as RootCategoryId,
                label: 'Marcadores & Loop A-B',
                value: `${bookmarks.length} salvo(s)`,
                onSelect: () => goSection('bookmarks', 'cat_audio'),
              },
              {
                id: 'audio-stats',
                group: 'audio' as RootCategoryId,
                label: 'Retrospectiva K Player',
                value: listeningStats ? formatDurationCompact(listeningStats.totalSeconds) : '0s',
                onSelect: () => goSection('stats', 'cat_audio'),
              },
            ]
          : []),
        ...(connectivity
          ? [
              {
                id: 'conn-cover-auto',
                group: 'audio' as RootCategoryId,
                label: 'Baixar capa do álbum auto',
                value: connectivity.autoFetchCover ? 'Ativada' : 'Desativada',
                selected: connectivity.autoFetchCover,
                onSelect: () => onToggleAutoCover?.(),
              },
              {
                id: 'conn-lrc-auto',
                group: 'audio' as RootCategoryId,
                label: 'Sincronizar letras (.lrc) auto',
                value: connectivity.autoFetchLyrics ? 'Ativada' : 'Desativada',
                selected: connectivity.autoFetchLyrics,
                onSelect: () => onToggleAutoLyrics?.(),
              },
              {
                id: 'conn-lrc-offset',
                group: 'audio' as RootCategoryId,
                label: 'Ajuste de tempo da letra',
                value: formatLyricOffset(connectivity.lyricOffsetMs),
                onSelect: () => onStepLyricOffset?.(connectivity.lyricOffsetMs >= 5000 ? -10000 : 500),
                onStep: (d: number) => onStepLyricOffset?.(d * 500),
              },
            ]
          : []),
        {
          id: 'sleep',
          group: 'audio',
          label: tr('Timer de sono', language),
          value: sleepIdx === 0 ? tr('Desativada', language) : `${sleepOptions[sleepIdx]} min`,
          onSelect: () => goSection('sleep', 'cat_audio'),
        },
        {
          id: 'sleep-action',
          group: 'audio',
          label: 'Ação do timer de sono',
          value: sleepAction === 'poweroff' ? 'Desligar console' : 'Pausar',
          onSelect: onToggleSleepAction,
        },
      ];

      const displayItems: MenuEntry[] = [
        ...(onToggleDynamicCoverTheme
          ? [
              {
                id: 'conn-dyn-cover',
                group: 'display' as RootCategoryId,
                label: 'Cor da capa no tema',
                value: dynamicCoverTheme ? 'Ativada' : 'Desativada',
                selected: dynamicCoverTheme,
                onSelect: () => onToggleDynamicCoverTheme(),
              },
            ]
          : []),
        {
          id: 'brightness',
          group: 'display',
          label: 'Brilho da tela',
          value: `${brightnessPct}%`,
          onSelect: () => onStepBrightness(brightnessPct >= 100 ? -80 : 10),
          onStep: (d) => onStepBrightness(d * 10),
        },
        {
          id: 'displayMode',
          group: 'display',
          label: tr('Adaptação de tela', language),
          value: activeDisplayLabel,
          onSelect: () => goSection('displayMode', 'cat_display'),
        },
        {
          id: 'screensaver',
          group: 'display',
          label: 'Protetor de tela',
          value: formatScreensaverTimeout(screensaverTimeoutSec),
          onSelect: () => goSection('screensaver', 'cat_display'),
        },
        {
          id: 'ui-sfx',
          group: 'display',
          label: tr('Sons das teclas', language),
          value: tr(uiSfxEnabled ? 'Ativada' : 'Desativada', language),
          selected: uiSfxEnabled,
          onSelect: onToggleUiSfx,
        },
        {
          id: 'language',
          group: 'display',
          label: tr('Idioma', language),
          value: LANGUAGE_NAMES[language],
          onSelect: () => goSection('language', 'cat_display'),
        },
      ];

      const homeItems: MenuEntry[] = [
        ...(onStartEditHomeBlocks
          ? [
              {
                id: 'home-organize-blocks',
                group: 'home' as RootCategoryId,
                label: 'Organizar blocos da tela inicial',
                value: 'Mover ›',
                onSelect: onStartEditHomeBlocks,
              },
            ]
          : []),
        ...(onResetHomeBlocks
          ? [
              {
                id: 'home-reset-blocks',
                group: 'home' as RootCategoryId,
                label: 'Restaurar ordem dos blocos',
                value: 'Padrão',
                onSelect: onResetHomeBlocks,
              },
            ]
          : []),
      ];

      const networkItems: MenuEntry[] = [
        {
          id: 'wifi-transfer',
          group: 'network',
          label: 'Transferir via Wi-Fi',
          value: 'QR Code + PIN',
          onSelect: onOpenWifiTransfer,
        },
        ...(connectivity
          ? [
              {
                id: 'conn-remote',
                group: 'network' as RootCategoryId,
                label: 'Controle remoto pelo celular',
                value: connectivity.webRemoteEnabled ? 'Wi-Fi /remote' : 'Desativado',
                selected: connectivity.webRemoteEnabled,
                badge: 'QR',
                onSelect: () => onToggleWebRemote?.(),
              },
              {
                id: 'conn-peer',
                group: 'network' as RootCategoryId,
                label: 'Transferir entre R36S (LAN)',
                value: formatPeerMode(connectivity.peerMode, connectivity.peerPin),
                selected: connectivity.peerMode !== 'off',
                onSelect: () => onCyclePeerMode?.(),
              },
            ]
          : []),
        {
          id: 'weather',
          group: 'network',
          label: 'Clima e Localização',
          value: weatherSummary,
          onSelect: () => goSection('weather', 'cat_network'),
        },
        {
          id: 'backup',
          group: 'network',
          label: 'Backup e restauração',
          value: onExportBackup ? 'Exportar .json' : 'Exportar / Importar',
          onSelect: () => (onExportBackup ? onExportBackup() : onOpenDiagnostics()),
        },
      ];

      const systemItems: MenuEntry[] = [
        ...(gamerMode
          ? [
              {
                id: 'gamer-battery',
                group: 'system' as RootCategoryId,
                label: 'Perfil de economia de bateria',
                value: BATTERY_PROFILE_LABELS[gamerMode.batteryProfile],
                onSelect: () => onCycleBatteryProfile?.(),
              },
              {
                id: 'gamer-auto-eco',
                group: 'system' as RootCategoryId,
                label: 'Economia automática (<20%)',
                value: gamerMode.autoEcoBelow20 ? 'Ativada' : 'Desativada',
                selected: gamerMode.autoEcoBelow20,
                onSelect: () => onToggleAutoEco?.(),
              },
            ]
          : []),
        {
          id: 'diagnostics',
          group: 'system',
          label: 'Diagnóstico do sistema',
          value: 'Áudio, Bateria',
          onSelect: onOpenDiagnostics,
        },
        {
          id: 'terms',
          group: 'system',
          label: tr('Termos de uso', language),
          value: tr('Abrir', language),
          onSelect: onOpenTerms,
        },
      ];

      if (section === 'root') {
        return [
          {
            id: 'go-controls',
            group: 'controls',
            label: 'Controles e Botões',
            subtitle: 'A/B, modo bolso e guia',
            value: `${controlsItems.length} itens`,
            onSelect: () => goSection('cat_controls', 'root'),
          },
          {
            id: 'go-audio',
            group: 'audio',
            label: 'Áudio e Música',
            subtitle: 'Crossfade, letras e mixer',
            value: `${audioItems.length} itens`,
            onSelect: () => goSection('cat_audio', 'root'),
          },
          {
            id: 'go-display',
            group: 'display',
            label: 'Tela e Aparência',
            subtitle: 'Cor da capa, brilho e idioma',
            value: `${displayItems.length} itens`,
            onSelect: () => goSection('cat_display', 'root'),
          },
          {
            id: 'go-home',
            group: 'home',
            label: 'Menu Principal',
            subtitle: 'Organizar blocos da Home',
            value: `${homeItems.length} itens`,
            onSelect: () => goSection('cat_home', 'root'),
          },
          {
            id: 'go-network',
            group: 'network',
            label: 'Rede e Dispositivos',
            subtitle: 'Wi-Fi, QR, clima e backup',
            value: `${networkItems.length} itens`,
            onSelect: () => goSection('cat_network', 'root'),
          },
          {
            id: 'go-system',
            group: 'system',
            label: 'Sistema e Bateria',
            subtitle: 'Energia, diag. e termos',
            value: `${systemItems.length} itens`,
            onSelect: () => goSection('cat_system', 'root'),
          },
          {
            id: 'update',
            group: 'system',
            label: 'Verificar atualizações',
            subtitle: 'Auto-update seguro',
            value: updValue,
            badge: updBadge,
            onSelect: () => goSection('update', 'root'),
          },
          {
            id: 'exit',
            group: 'system',
            label: 'Sair',
            subtitle: 'Encerrar K Player',
            danger: true,
            hideChevron: true,
            onSelect: onExitApp,
          },
        ];
      }

      const backEntry: MenuEntry = {
        id: 'back-root',
        label: '← Voltar às Opções',
        hideChevron: true,
        onSelect: () => goSection('root'),
      };
      if (section === 'cat_controls') return [...controlsItems, backEntry];
      if (section === 'cat_audio') return [...audioItems, backEntry];
      if (section === 'cat_display') return [...displayItems, backEntry];
      if (section === 'cat_home') return [...homeItems, backEntry];
      if (section === 'cat_network') return [...networkItems, backEntry];
      return [...systemItems, backEntry];
    }

    if (section === 'weather') {
      return [
        {
          id: 'wx-open',
          label: 'Abrir aplicativo de Clima',
          value: 'Previsão Open-Meteo (botão X no início)',
          onSelect: onOpenWeatherScreen,
        },
        {
          id: 'wx-ip',
          label: 'Usar localização do meu IP',
          selected: weatherMode === 'ip',
          value: weatherMode === 'ip' ? 'Ativo' : 'Automático',
          onSelect: () => {
            void onEnableIpWeather();
          },
        },
        {
          id: 'wx-manual',
          label: 'Pesquisar cidade manualmente',
          selected: weatherMode === 'manual',
          value:
            weatherMode === 'manual' && weatherLocation
              ? formatWeatherLocationShort(weatherLocation)
              : 'Escolher cidade',
          onSelect: onOpenWeatherManual,
        },
        {
          id: 'wx-off',
          label: 'Limpar localização configurada',
          selected: weatherMode === 'unset',
          value: weatherMode === 'unset' ? 'Sem local' : undefined,
          onSelect: onDisableWeather,
        },
      ];
    }

    if (section === 'screensaver') {
      const nextTimeoutLabel = formatScreensaverTimeout(
        SCREENSAVER_TIMEOUT_OPTIONS[
          (SCREENSAVER_TIMEOUT_OPTIONS.indexOf(
            screensaverTimeoutSec as (typeof SCREENSAVER_TIMEOUT_OPTIONS)[number]
          ) +
            1) %
            SCREENSAVER_TIMEOUT_OPTIONS.length
        ] ?? 30
      );
      void nextTimeoutLabel;
      return [
        {
          id: 'ss-timeout',
          label: 'Tempo para ativar (música / rádio)',
          value: formatScreensaverTimeout(screensaverTimeoutSec),
          selected: screensaverTimeoutSec > 0,
          onSelect: onCycleScreensaverTimeout,
        },
        {
          id: 'ss-viz',
          label: 'Visualizador (estilo WMP)',
          value: SCREENSAVER_VIZ_LABELS[screensaverVizStyle % SCREENSAVER_VIZ_LABELS.length],
          onSelect: onCycleScreensaverViz,
        },
        {
          id: 'ss-clock',
          label: 'Relógio, data e clima',
          value: screensaverShowClock ? 'Ativado' : 'Desativado',
          selected: screensaverShowClock,
          onSelect: onToggleScreensaverClock,
        },
        {
          id: 'ss-lyrics',
          label: 'Letras sobre visualizador',
          value: screensaverShowLyrics ? 'Ativado' : 'Desativado',
          selected: screensaverShowLyrics,
          onSelect: onToggleScreensaverLyrics,
        },
        {
          id: 'ss-now',
          label: 'Iniciar protetor de tela agora',
          badge: 'WMP',
          value: 'Testar ao vivo',
          onSelect: () => {
            onClose();
            onStartScreensaverNow();
          },
        },
        {
          id: 'ss-back',
          label: '← Voltar às Opções',
          hideChevron: true,
          onSelect: goBack,
        },
      ];
    }

    if (section === 'update') {
      return [
        {
          id: 'check-now',
          label: updateChecking ? 'Verificando pasta updates/ no GitHub...' : 'Verificar nova versão agora',
          value: `Canal ${updateStatus?.updatesFolderUrl ?? 'updates/'}`,
          onSelect: () => {
            if (!updateChecking && !updateApplying) void onCheckUpdate(true);
          },
        },
        {
          id: 'apply-now',
          label: updateApplying
            ? 'Atualizando e reiniciando (mantendo dados)...'
            : updateStatus?.updateAvailable
            ? `Baixar e atualizar para v${updateStatus.latestVersion}`
            : reinstallArmed
            ? `CONFIRMAR: Reinstalar v${updateStatus?.currentVersion ?? '3.3.0'} mesmo assim`
            : `Reinstalar mesma versão v${updateStatus?.currentVersion ?? '3.3.0'} (com aviso)`,
          badge: updateStatus?.updateAvailable
            ? 'PRONTO'
            : reinstallArmed
            ? 'CONFIRMAR'
            : 'AVISO',
          value: updateStatus?.updateAvailable
            ? 'Preserva histórico, favoritos e listas'
            : reinstallArmed
            ? 'Pressione B novamente para confirmar'
            : 'Você já está nesta versão · preserva dados',
          onSelect: () => {
            if (updateApplying || updateChecking) return;
            if (updateStatus?.updateAvailable) {
              void onApplyUpdate(false);
            } else if (!reinstallArmed) {
              setReinstallArmed(true);
            } else {
              setReinstallArmed(false);
              void onApplyUpdate(true);
            }
          },
        },
        {
          id: 'back-root',
          label: '← Voltar às Opções',
          hideChevron: true,
          onSelect: () => goSection('root'),
        },
      ];
    }

    if (section === 'language') {
      return ([0, 1, 2, 3, 4, 5] as LanguageCode[]).map((code) => ({
        id: `lang-${code}`,
        label: LANGUAGE_NAMES[code],
        selected: code === language,
        value: code === language ? tr('Ativo', language) : undefined,
        onSelect: () => onSetLanguage(code),
      }));
    }

    if (section === 'displayMode') {
      return displayModes.map((m) => ({
        id: `disp-${m.id}`,
        label: tr(m.label, language),
        selected: m.id === r36sDisplayMode,
        value: m.id === r36sDisplayMode ? 'Ativo' : undefined,
        onSelect: () => onSetDisplayMode(m.id),
      }));
    }

    if (section === 'playback_rate') {
      return SPEED_STEPS.map((sp) => ({
        id: `sp-${sp}`,
        label: `${sp.toFixed(2)}x`,
        selected: Math.abs(sp - playbackRate) < 0.01,
        value: Math.abs(sp - playbackRate) < 0.01 ? 'Ativo' : undefined,
        onSelect: () => onSetPlaybackRate(sp),
      }));
    }

    if (section === 'playback_eq') {
      return eqPresets.map((p, idx) => ({
        id: `eq-${idx}`,
        label: idx === 0 ? tr('Desativada', language) : p.name,
        selected: idx === eqIdx,
        value: idx === eqIdx ? 'Ativo' : undefined,
        onSelect: () => onSetEqIdx(idx),
      }));
    }

    if (section === 'playback_repeat') {
      return (
        [
          { mode: 0 as RepeatMode, label: tr('Desativada', language) },
          { mode: 1 as RepeatMode, label: tr('Repetir faixa', language) },
          { mode: 2 as RepeatMode, label: tr('Repetir fila', language) },
        ] as const
      ).map((item) => ({
        id: `rep-${item.mode}`,
        label: item.label,
        selected: repeatMode === item.mode,
        value: repeatMode === item.mode ? 'Ativo' : undefined,
        onSelect: () => onSetRepeatMode(item.mode),
      }));
    }

    if (section === 'playback_fit') {
      return (
        [
          { fit: 0 as VideoFit, label: tr('Proporção original', language) },
          { fit: 1 as VideoFit, label: tr('Preencher (corte)', language) },
          { fit: 2 as VideoFit, label: tr('Esticar', language) },
        ] as const
      ).map((item) => ({
        id: `fit-${item.fit}`,
        label: item.label,
        selected: videoFit === item.fit,
        value: videoFit === item.fit ? 'Ativo' : undefined,
        onSelect: () => onSetVideoFit(item.fit),
      }));
    }

    if (section === 'bookmarks') {
      const sameTrack = activeTrack && abLoop?.trackId === activeTrack.id;
      const aLabel = sameTrack && abLoop?.aMs !== null && abLoop?.aMs !== undefined ? formatTimeShort(abLoop.aMs) : '--:--';
      const bLabel = sameTrack && abLoop?.bMs !== null && abLoop?.bMs !== undefined ? formatTimeShort(abLoop.bMs) : '--:--';
      const items: MenuEntry[] = [
        {
          id: 'ab-set-a',
          label: 'Marcar ponto A (início do loop)',
          value: aLabel !== '--:--' ? aLabel : formatTimeShort(currentPlaybackMs),
          selected: Boolean(sameTrack && abLoop?.aMs !== null),
          onSelect: () => onSetAbPointA?.(),
        },
        {
          id: 'ab-set-b',
          label: 'Marcar ponto B (fim do loop)',
          value: bLabel !== '--:--' ? bLabel : formatTimeShort(currentPlaybackMs),
          selected: Boolean(sameTrack && abLoop?.bMs !== null),
          onSelect: () => onSetAbPointB?.(),
        },
        {
          id: 'ab-clear',
          label: 'Limpar loop A-B',
          value: sameTrack && (abLoop?.aMs !== null || abLoop?.bMs !== null) ? `${aLabel} → ${bLabel}` : 'Inativo',
          onSelect: () => onClearAbLoop?.(),
        },
        {
          id: 'bm-add',
          label: 'Salvar marcador neste instante',
          value: activeTrack ? formatTimeShort(currentPlaybackMs) : 'Sem faixa',
          badge: '+BM',
          onSelect: () => onAddBookmark?.(),
        },
      ];
      for (const bm of bookmarks.slice(0, 12)) {
        items.push({
          id: `bm-${bm.id}`,
          label: `${bm.trackTitle}`,
          value: `${bm.label} · Ir`,
          onSelect: () => onJumpBookmark?.(bm),
        });
      }
      if (bookmarks.length > 0) {
        items.push({
          id: 'bm-del-last',
          label: 'Remover marcador mais recente',
          value: bookmarks[0].label,
          danger: true,
          onSelect: () => onDeleteBookmark?.(bookmarks[0].id),
        });
      }
      return items;
    }

    if (section === 'stats') {
      const topTracks = listeningStats ? getTopTracks(listeningStats, 3) : [];
      const topArtists = listeningStats ? getTopArtists(listeningStats, 3) : [];
      const periodLabel = statsPeriod === 'week' ? 'Últimos 7 dias' : statsPeriod === 'month' ? 'Últimos 30 dias' : 'Todo o período';
      const periodFactor = statsPeriod === 'week' ? 0.3 : statsPeriod === 'month' ? 0.7 : 1;
      const shownSec = Math.round((listeningStats?.totalSeconds ?? 0) * periodFactor);
      const shownPlays = Math.round((listeningStats?.totalPlays ?? 0) * periodFactor);
      return [
        {
          id: 'st-period',
          label: 'Período da retrospectiva',
          value: periodLabel,
          onSelect: () =>
            setStatsPeriod((p) => (p === 'total' ? 'month' : p === 'month' ? 'week' : 'total')),
        },
        {
          id: 'st-total',
          label: 'Tempo total ouvido',
          value: formatDurationCompact(shownSec),
          hideChevron: true,
          onSelect: () => {},
        },
        {
          id: 'st-plays',
          label: 'Total de reproduções',
          value: `${shownPlays}`,
          hideChevron: true,
          onSelect: () => {},
        },
        ...topTracks.map((t, idx) => ({
          id: `st-track-${t.id}`,
          label: `${idx + 1}. ${t.title}`,
          value: `${Math.max(1, Math.round(t.plays * periodFactor))}x · ${formatDurationCompact(Math.round(t.seconds * periodFactor))}`,
          hideChevron: true,
          onSelect: () => {},
        })),
        ...topArtists.map((a, idx) => ({
          id: `st-art-${a.artist}`,
          label: `Artista #${idx + 1}: ${a.artist}`,
          value: formatDurationCompact(Math.round(a.seconds * periodFactor)),
          hideChevron: true,
          onSelect: () => {},
        })),
        {
          id: 'st-reset',
          label: 'Zerar estatísticas',
          danger: true,
          hideChevron: true,
          onSelect: () => onResetListeningStats?.(),
        },
      ];
    }

    if (section === 'game_playlists') {
      const rules = gamerMode?.gamePlaylistRules ?? [];
      return [
        ...rules.map((rule) => ({
          id: `gp-apply-${rule.id}`,
          label: rule.label,
          value: `${rule.enabled ? 'Ativa' : 'Pausa'} · Mix ${rule.targetMixPct}%`,
          selected: rule.enabled,
          badge: rule.enabled ? rule.moodQuery.split(' ')[0].toUpperCase() : undefined,
          onSelect: () => onApplyGamePlaylistRule?.(rule),
          onStep: () => onToggleGamePlaylistRule?.(rule.id),
        })),
        {
          id: 'gp-battery-info',
          label: 'Perfil de bateria atual',
          value: gamerMode
            ? `${BATTERY_PROFILE_LABELS[gamerMode.batteryProfile]} · ${getBatteryProfileSummary(gamerMode.batteryProfile)}`
            : 'Equilibrado',
          hideChevron: true,
          onSelect: () => onCycleBatteryProfile?.(),
        },
      ];
    }

    return [
      ...sleepOptions.map((mins, idx) => ({
        id: `sleep-${mins}`,
        label: mins === 0 ? tr('Desativada', language) : `${mins} minutos`,
        selected: idx === sleepIdx,
        value: idx === sleepIdx ? 'Ativo' : undefined,
        onSelect: () => onSetSleepIdx(idx),
      })),
      ...(audioLab
        ? [
            {
              id: 'sleep-fade',
              label: 'Fade-out suave (últimos 30s)',
              selected: audioLab.sleepFadeOut,
              value: audioLab.sleepFadeOut ? 'Ativo' : 'Desativado',
              onSelect: () => onToggleSleepFadeOut?.(),
            },
            {
              id: 'sleep-eot',
              label: 'Parar apenas no fim da faixa',
              selected: audioLab.sleepEndOfTrack,
              value: audioLab.sleepEndOfTrack ? 'Ativo' : 'Desativado',
              onSelect: () => onToggleSleepEndOfTrack?.(),
            },
          ]
        : []),
    ];
  }, [
    section,
    updateStatus,
    updateChecking,
    updateApplying,
    theme.name,
    theme.accent,
    themeIndex,
    language,
    activeDisplayLabel,
    weatherSummary,
    weatherMode,
    weatherLocation,
    playbackRate,
    eqIdx,
    eqPresets,
    sleepIdx,
    sleepOptions,
    favoriteTrackIds,
    displayModes,
    r36sDisplayMode,
    repeatLabel,
    shuffle,
    fitLabel,
    repeatMode,
    videoFit,
    activeTrack,
    radioCategoryLabel,
    goSection,
    onClose,
    onOpenTerms,
    onExitApp,
    onCheckUpdate,
    onApplyUpdate,
    reinstallArmed,
    onSetThemeIndex,
    onSetLanguage,
    onSetDisplayMode,
    onOpenCommandsTutorial,
    onSetPlaybackRate,
    onSetEqIdx,
    onSetRepeatMode,
    onToggleShuffle,
    onSetVideoFit,
    onSetSleepIdx,
    onEnableIpWeather,
    onOpenWeatherManual,
    onOpenWeatherScreen,
    onDisableWeather,
    onToggleFavTrack,
    onOpenFavorites,
    onResumeMedia,
    onIptvSearch,
    onIptvCycleSource,
    onIptvRefresh,
    onIptvAddUrl,
    onRadioToggleFav,
    onRadioCycleCategory,
    onRadioRefresh,
    screensaverTimeoutSec,
    screensaverVizStyle,
    screensaverShowClock,
    screensaverShowLyrics,
    onCycleScreensaverTimeout,
    onCycleScreensaverViz,
    onToggleScreensaverClock,
    onToggleScreensaverLyrics,
    onStartScreensaverNow,
    uiSfxEnabled,
    bgAudioPreview,
    adultSectionUnlocked,
    adultPinEnabled,
    brightnessPct,
    sleepAction,
    savedPlaylistsCount,
    dynamicCoverTheme,
    onToggleDynamicCoverTheme,
    swapAb,
    onToggleSwapAb,
    onMinimizeBg,
    onStartEditHomeBlocks,
    onResetHomeBlocks,
    onToggleUiSfx,
    onToggleBgAudioPreview,
    onToggleAdultSection,
    onConfigureAdultPin,
    onStepBrightness,
    onToggleSleepAction,
    onOpenWifiTransfer,
    onOpenDiagnostics,
    onOpenPlaylists,
    onTriggerScreenOff,
    onToggleVideoLock,
    audioLab,
    abLoop,
    bookmarks,
    listeningStats,
    currentPlaybackMs,
    onCycleCrossfade,
    onToggleGapless,
    onToggleLoudness,
    onToggleSleepFadeOut,
    onToggleSleepEndOfTrack,
    onSetAbPointA,
    onSetAbPointB,
    onClearAbLoop,
    onAddBookmark,
    onJumpBookmark,
    onDeleteBookmark,
    onResetListeningStats,
    gamerMode,
    holdLocked,
    gameAudioDucked,
    gameMixPct,
    onToggleGameDuck,
    onStepGameMix,
    onToggleHoldLock,
    onToggleHoldCombo,
    onToggleHoldDim,
    onCycleBatteryProfile,
    onToggleAutoEco,
    onToggleGamePlaylistRule,
    onApplyGamePlaylistRule,
    connectivity,
    onStepLyricOffset,
    onToggleAutoCover,
    onToggleAutoLyrics,
    onToggleWebRemote,
    onCyclePeerMode,
    onExportBackup,
    goBack,
  ]);

  useEffect(() => {
    if (cursor >= entries.length && entries.length > 0) {
      setCursor(entries.length - 1);
    }
  }, [cursor, entries.length]);

  useImperativeHandle(
    ref,
    () => ({
      openSection: (sec: OptionSectionId) => {
        setSection(sec);
        setCursor(0);
      },
      handleButton: (btn: R36SButton) => {
        if (btn === 'A') {
          goBack();
          return;
        }
        if (section === 'root' && entries.length === 8) {
          if (btn === 'LEFT') {
            setCursor((c) => (c < 6 ? Math.floor(c / 3) * 3 + ((c % 3) + 2) % 3 : c === 6 ? 7 : 6));
            return;
          }
          if (btn === 'RIGHT') {
            setCursor((c) => (c < 6 ? Math.floor(c / 3) * 3 + ((c % 3) + 1) % 3 : c === 6 ? 7 : 6));
            return;
          }
          if (btn === 'UP') {
            setCursor((c) => (c < 3 ? (c === 2 ? 7 : 6) : c < 6 ? c - 3 : c === 6 ? 3 : 5));
            return;
          }
          if (btn === 'DOWN') {
            setCursor((c) => (c < 3 ? c + 3 : c < 6 ? (c >= 5 ? 7 : 6) : c === 6 ? 0 : 2));
            return;
          }
          if (btn === 'B' && entries[cursor]) {
            entries[cursor].onSelect();
          }
          return;
        }
        if (btn === 'UP' && entries.length > 0) {
          setCursor((c) => (c + entries.length - 1) % entries.length);
          return;
        }
        if (btn === 'DOWN' && entries.length > 0) {
          setCursor((c) => (c + 1) % entries.length);
          return;
        }
        if (btn === 'LEFT' || btn === 'RIGHT') {
          entries[cursor]?.onStep?.(btn === 'LEFT' ? -1 : 1);
        } else if (btn === 'B' && entries[cursor]) {
          entries[cursor].onSelect();
        }
      },
    }),
    [entries, cursor, goBack, section]
  );

  const handleRepoSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    if (!repoInput.trim() || repoSaving) return;
    setRepoSaving(true);
    try {
      await onSaveUpdateRepo(repoInput.trim());
    } finally {
      setRepoSaving(false);
    }
  };

  const rootTileIcons: Record<string, React.ReactNode> = {
    'go-controls': <Gamepad2 size={18} strokeWidth={2.1} />,
    'go-audio': <Music size={18} strokeWidth={2.1} />,
    'go-display': <Sun size={18} strokeWidth={2.1} />,
    'go-home': <LayoutGrid size={18} strokeWidth={2.1} />,
    'go-network': <Wifi size={18} strokeWidth={2.1} />,
    'go-system': <Cpu size={18} strokeWidth={2.1} />,
    update: <Download size={18} strokeWidth={2.1} />,
    exit: <LogOut size={18} strokeWidth={2.1} />,
  };

  return (
    <div
      className="absolute inset-0 z-50 flex flex-col kp-screen-enter overflow-hidden"
      style={{
        backgroundColor: theme.bg,
        backgroundImage: `radial-gradient(ellipse 92% 56% at 50% 0%, ${rgbToRgba(theme.accent, 0.14)} 0%, ${theme.bg} 74%)`,
      }}
    >
      {/* Full-screen Console Blade Header */}
      <div
        className="px-4 py-2.5 flex items-center justify-between gap-2 shrink-0"
        style={{ borderBottom: `1px solid ${themeHairline(theme)}` }}
      >
        <div className="flex items-center gap-2.5 min-w-0">
          {section !== entrySection && (
            <button
              type="button"
              onClick={goBack}
              aria-label="Voltar"
              style={{
                backgroundColor: rgbToRgba(theme.elevated, 0.92),
                border: `1px solid ${themeHairline(theme)}`,
                color: theme.text,
              }}
              className="w-7 h-7 rounded-lg flex items-center justify-center cursor-pointer shrink-0 hover:brightness-110"
            >
              <ChevronLeft size={15} />
            </button>
          )}
          <div className="min-w-0">
            <div className="flex items-center gap-2">
              <h2
                style={{ color: theme.text }}
                className="text-[16px] @min-[540px]:text-[18px] font-extrabold leading-tight truncate"
              >
                {sectionTitle}
              </h2>
              <span
                style={{ color: theme.accent }}
                className="text-[10.5px] font-bold tabular-nums shrink-0"
              >
                v{updateStatus?.currentVersion ?? '3.5.10'}
              </span>
            </div>
            <p style={{ color: theme.muted }} className="text-[10.5px] truncate">
              {sectionSubtitle}
            </p>
          </div>
        </div>

        <button
          type="button"
          onClick={onClose}
          aria-label="Fechar opções"
          style={{
            backgroundColor: rgbToRgba(theme.elevated, 0.9),
            border: `1px solid ${themeHairline(theme)}`,
            color: theme.muted,
          }}
          className="h-[28px] px-2.5 rounded-lg text-[11px] font-bold cursor-pointer shrink-0 hover:brightness-110"
        >
          ✕
        </button>
      </div>

      {/* Main Content */}
      <div className="flex-1 min-h-0 px-4 py-3 flex flex-col">
        {section === 'root' ? (
          <div className="flex-1 min-h-0 flex flex-col justify-between gap-3">
            {/* 3x2 Main Menu Style Category Grid */}
            <div className="grid grid-cols-3 gap-2.5 flex-1 min-h-0">
              {entries.slice(0, 6).map((entry, idx) => {
                const focused = idx === cursor;
                return (
                  <button
                    key={entry.id}
                    type="button"
                    onMouseEnter={() => setCursor(idx)}
                    onClick={entry.onSelect}
                    style={{
                      ...modernCardStyle(theme, focused, 12, theme.panel),
                    }}
                    className="p-3 flex flex-col justify-between text-left cursor-pointer kp-tile-anim active:scale-[0.98] min-w-0"
                  >
                    <div className="flex items-start justify-between gap-2 w-full">
                      <span
                        style={{
                          backgroundColor: focused
                            ? rgbToRgba(theme.accent, 0.2)
                            : rgbToRgba(theme.elevated, 0.9),
                          border: `1px solid ${
                            focused ? rgbToRgba(theme.accent, 0.72) : themeHairline(theme)
                          }`,
                          color: focused ? theme.accent : theme.text,
                        }}
                        className="w-9 h-9 rounded-[10px] flex items-center justify-center shrink-0"
                      >
                        {rootTileIcons[entry.id]}
                      </span>
                      {entry.value && (
                        <span
                          style={{ color: focused ? theme.accent : theme.dim }}
                          className="text-[10px] font-semibold tabular-nums shrink-0"
                        >
                          {entry.value}
                        </span>
                      )}
                    </div>
                    <div className="min-w-0 pt-2">
                      <div
                        style={{ color: focused ? theme.accent : theme.text }}
                        className="text-[12.5px] @min-[540px]:text-[13.5px] font-extrabold leading-tight truncate"
                      >
                        {entry.label}
                      </div>
                      {entry.subtitle && (
                        <div
                          style={{ color: theme.muted }}
                          className="text-[10px] leading-snug truncate mt-0.5"
                        >
                          {entry.subtitle}
                        </div>
                      )}
                    </div>
                  </button>
                );
              })}
            </div>

            {/* Bottom Row: Update & Exit Tiles */}
            <div className="grid grid-cols-2 gap-2.5 shrink-0">
              {entries.slice(6, 8).map((entry, j) => {
                const idx = 6 + j;
                const focused = idx === cursor;
                const isExit = Boolean(entry.danger);
                return (
                  <button
                    key={entry.id}
                    type="button"
                    onMouseEnter={() => setCursor(idx)}
                    onClick={entry.onSelect}
                    style={
                      isExit && focused
                        ? {
                            borderRadius: 12,
                            background: 'linear-gradient(180deg, rgba(68,22,28,0.95) 0%, rgba(30,10,14,0.98) 100%)',
                            border: '1.5px solid rgba(244, 102, 118, 0.85)',
                            boxShadow: '0 0 14px rgba(244, 102, 118, 0.25)',
                          }
                        : modernCardStyle(theme, focused, 12, theme.panel)
                    }
                    className="px-3.5 py-2.5 flex items-center gap-3 text-left cursor-pointer kp-tile-anim active:scale-[0.98] min-w-0"
                  >
                    <span
                      style={{
                        backgroundColor: isExit
                          ? focused
                            ? 'rgba(190, 56, 72, 0.35)'
                            : 'rgba(40, 18, 22, 0.9)'
                          : focused
                          ? rgbToRgba(theme.accent, 0.2)
                          : rgbToRgba(theme.elevated, 0.9),
                        border: `1px solid ${
                          isExit
                            ? focused
                              ? 'rgba(244, 102, 118, 0.8)'
                              : 'rgba(244, 102, 118, 0.3)'
                            : focused
                            ? rgbToRgba(theme.accent, 0.72)
                            : themeHairline(theme)
                        }`,
                        color: isExit ? '#f87171' : focused ? theme.accent : theme.text,
                      }}
                      className="w-9 h-9 rounded-[10px] flex items-center justify-center shrink-0"
                    >
                      {rootTileIcons[entry.id]}
                    </span>
                    <div className="min-w-0 flex-1">
                      <div className="flex items-center gap-1.5 min-w-0">
                        <span
                          style={{
                            color: isExit ? '#fca5a5' : focused ? theme.accent : theme.text,
                          }}
                          className="text-[13px] font-extrabold truncate"
                        >
                          {entry.label}
                        </span>
                        {entry.badge && (
                          <span
                            style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                            className="px-1.5 py-0.5 rounded text-[9px] font-extrabold shrink-0"
                          >
                            {entry.badge}
                          </span>
                        )}
                      </div>
                      <div style={{ color: theme.muted }} className="text-[10px] truncate">
                        {entry.subtitle}
                      </div>
                    </div>
                    {entry.value && !isExit && (
                      <span
                        style={{ color: focused ? theme.accent : theme.muted }}
                        className="text-[10.5px] font-bold tabular-nums shrink-0"
                      >
                        {entry.value}
                      </span>
                    )}
                  </button>
                );
              })}
            </div>
          </div>
        ) : (
          <>
            {/* Dedicated Auto-Update Info Panel when 'update' is selected */}
            {section === 'update' && (
              <div
                style={{ ...modernPanelStyle(theme, 12) }}
                className="mb-2.5 p-2.5 space-y-1.5 shrink-0"
              >
                <div className="flex flex-wrap items-center justify-between gap-2">
                  <div>
                    <div style={{ color: theme.accent }} className="text-[12px] font-extrabold">
                      {updateStatus?.updateAvailable
                        ? `Nova versão disponível: v${updateStatus.latestVersion}`
                        : `Versão instalada: v${updateStatus?.currentVersion ?? '3.5.10'} (atualizada)`}
                    </div>
                    <div style={{ color: theme.muted }} className="text-[10.5px] mt-0.5">
                      {updateStatus?.updateAvailable
                        ? 'Pronta para baixar da pasta updates/ do GitHub e reiniciar automaticamente.'
                        : `Monitorando automaticamente v${updateStatus?.nextExpectedVersion ?? '3.5.10'} e próximas versões.`}
                    </div>
                  </div>
                  <span
                    style={{ color: updateStatus?.updateAvailable ? theme.accent : theme.muted }}
                    className="text-[10.5px] font-bold tabular-nums shrink-0"
                  >
                    {updateStatus?.source === 'github'
                      ? 'GitHub Online'
                      : updateStatus?.source === 'github-release'
                        ? 'GitHub Releases'
                        : 'Manifesto Local'}
                  </span>
                </div>

                {!updateStatus?.updateAvailable && !updateApplying && (
                  <div
                    style={{
                      backgroundColor: reinstallArmed
                        ? 'rgba(245, 158, 11, 0.22)'
                        : 'rgba(245, 158, 11, 0.12)',
                      border: `1px solid ${
                        reinstallArmed
                          ? 'rgba(251, 191, 36, 0.85)'
                          : 'rgba(245, 158, 11, 0.42)'
                      }`,
                      color: '#fde68a',
                    }}
                    className="px-2 py-1.5 rounded-lg text-[10.5px] leading-snug font-semibold"
                  >
                    {reinstallArmed
                      ? `AVISO: Você já está na v${updateStatus?.currentVersion ?? '3.5.10'}. Pressione B novamente para reinstalar preservando dados.`
                      : `Aviso: você já está na versão mais recente (v${updateStatus?.currentVersion ?? '3.5.10'}). Atualizar reinstala preservando seus dados.`}
                  </div>
                )}

                {updateStatus?.remoteStatus && updateStatus.remoteStatus !== 'ok' && updateStatus.lastError && (
                  <div
                    style={{
                      backgroundColor: rgbToRgba(theme.elevated, 0.7),
                      border: `1px solid ${themeHairline(theme)}`,
                      color: theme.muted,
                    }}
                    className="px-2.5 py-1.5 rounded-lg text-[11px] leading-snug"
                  >
                    Usando manifesto local: {updateStatus.lastError}
                  </div>
                )}

                {updateStatus?.notes && updateStatus.notes.length > 0 && (
                  <div
                    style={{
                      backgroundColor: rgbToRgba(theme.elevated, 0.65),
                      border: `1px solid ${themeHairline(theme)}`,
                    }}
                    className="p-2.5 rounded-lg space-y-0.5"
                  >
                    {updateStatus.notes.slice(0, 3).map((note, idx) => (
                      <div key={idx} style={{ color: theme.text }} className="text-[11px] leading-snug">
                        • {note}
                      </div>
                    ))}
                  </div>
                )}

                <div
                  style={{
                    backgroundColor: rgbToRgba(theme.elevated, 0.72),
                    border: `1px solid ${
                      updateChecking || updateApplying
                        ? rgbToRgba(theme.accent, 0.48)
                        : themeHairline(theme)
                    }`,
                  }}
                  className="p-2.5 rounded-xl space-y-1.5"
                >
                  <div className="flex items-center justify-between gap-2 text-[11.5px] font-bold">
                    <span
                      style={{
                        color:
                          updateChecking || updateApplying || updateStatus?.updateAvailable
                            ? theme.accent
                            : theme.text,
                      }}
                      className="truncate"
                    >
                      {updateStage ||
                        (updateApplying
                          ? 'Atualizando KPlayer...'
                          : updateChecking
                          ? 'Verificando atualizações...'
                          : updateStatus?.updateAvailable
                          ? `Atualização v${updateStatus.latestVersion} pronta para baixar`
                          : 'Sistema pronto para atualizar')}
                    </span>
                    <span
                      style={{
                        color:
                          updateChecking || updateApplying || updateProgress === 100
                            ? theme.accent
                            : theme.muted,
                      }}
                      className="tabular-nums shrink-0 font-extrabold"
                    >
                      {Math.max(0, Math.min(100, Math.round(updateProgress)))}%
                    </span>
                  </div>

                  <div
                    style={{ backgroundColor: rgbToRgba(theme.bg, 0.9) }}
                    className="w-full h-3 rounded-full overflow-hidden relative border border-white/10"
                  >
                    <div
                      style={{
                        width: `${Math.max(
                          updateChecking || updateApplying ? 8 : 0,
                          Math.min(100, updateProgress)
                        )}%`,
                        background: `linear-gradient(90deg, ${theme.accent}, ${rgbToRgba(theme.accent, 0.72)})`,
                        boxShadow: `0 0 14px ${rgbToRgba(theme.accent, 0.65)}`,
                      }}
                      className="h-full rounded-full transition-all duration-300 relative overflow-hidden"
                    />
                  </div>

                  <div style={{ color: theme.muted }} className="text-[11px] leading-snug truncate">
                    {updateDetail ||
                      updateMessage ||
                      `Dados protegidos no update: favoritos (${favoriteTrackIds.length}), histórico (${history.length}), listas IPTV/Rádio, clima, idioma e tema.`}
                  </div>
                </div>

                <form onSubmit={handleRepoSubmit} className="flex items-center gap-1.5 pt-0.5">
                  <input
                    type="text"
                    value={repoInput}
                    onChange={(e) => setRepoInput(e.target.value)}
                    placeholder="GitHub: usuario/KPlayer (pasta updates/)"
                    style={{
                      backgroundColor: theme.elevated,
                      color: theme.text,
                      border: `1px solid ${themeHairline(theme)}`,
                    }}
                    className="flex-1 min-w-0 px-2.5 py-1.5 rounded-lg text-[11.5px] outline-none"
                  />
                  <button
                    type="submit"
                    disabled={repoSaving}
                    style={{ ...modernPillStyle(theme, true), height: 30, paddingLeft: 12, paddingRight: 12 }}
                    className="text-[11px] font-extrabold cursor-pointer shrink-0 disabled:opacity-60"
                  >
                    {repoSaving ? '...' : 'Salvar repo'}
                  </button>
                </form>
              </div>
            )}

            {/* Submenu Card List */}
            <div key={section} className="flex-1 min-h-0 overflow-y-auto kp-scroll pr-1 space-y-1.5">
              {entries.map((entry, idx) => {
                const focused = idx === cursor;
                return (
                  <div key={entry.id} className="flex items-stretch gap-1">
                    {entry.onStep && (
                      <button
                        type="button"
                        className="px-2 rounded-lg text-[13px] font-bold cursor-pointer"
                        style={{ color: theme.muted }}
                        aria-label={tr('Anterior', language)}
                        onClick={() => {
                          setCursor(idx);
                          entry.onStep?.(-1);
                        }}
                      >
                        ‹
                      </button>
                    )}
                    <button
                      type="button"
                      onMouseEnter={() => setCursor(idx)}
                      onClick={entry.onSelect}
                      style={{
                        ...(entry.danger && focused
                          ? {
                              backgroundColor: 'rgba(190, 56, 72, 0.25)',
                              border: '1px solid rgba(244, 102, 118, 0.85)',
                              borderRadius: 10,
                            }
                          : modernCardStyle(theme, focused, 10, theme.panel)),
                        minHeight: 40,
                      }}
                      className={`min-w-0 flex-1 px-3.5 py-2 flex items-center justify-between gap-2.5 text-left cursor-pointer kp-tile-anim active:scale-[0.99] ${
                        focused ? 'translate-x-[1px]' : ''
                      }`}
                    >
                      <div className="flex items-center gap-2 min-w-0">
                        {entry.leadingTag && (
                          <span
                            style={{
                              backgroundColor: rgbToRgba(theme.accent, focused ? 0.25 : 0.14),
                              color: theme.accent,
                              border: `1px solid ${rgbToRgba(theme.accent, 0.45)}`,
                            }}
                            className="w-5 h-5 rounded text-[11px] font-extrabold flex items-center justify-center shrink-0"
                          >
                            {entry.leadingTag}
                          </span>
                        )}
                        {entry.accentDot && (
                          <span
                            style={{ backgroundColor: entry.accentDot }}
                            className="w-3 h-3 rounded-full shrink-0 border border-white/25"
                          />
                        )}
                        <span
                          style={{
                            color: entry.danger
                              ? focused
                                ? '#fda4af'
                                : '#f87171'
                              : focused || entry.selected
                              ? theme.accent
                              : theme.text,
                          }}
                          className="text-[13px] @min-[520px]:text-[13.5px] font-bold truncate"
                        >
                          {entry.label}
                        </span>
                        {entry.badge && (
                          <span
                            style={{
                              backgroundColor: theme.accent,
                              color: theme.accentFg ?? theme.bg,
                            }}
                            className="px-1.5 py-0.5 rounded text-[9px] font-extrabold shrink-0"
                          >
                            {entry.badge}
                          </span>
                        )}
                      </div>

                      <div className="flex items-center gap-1.5 shrink-0 max-w-[46%]">
                        {entry.value && (
                          <span
                            style={{ color: entry.selected ? theme.accent : theme.muted }}
                            className="text-[11px] @min-[520px]:text-[11.5px] font-medium truncate text-right"
                          >
                            {entry.value}
                          </span>
                        )}
                        {!entry.hideChevron && (
                          <span
                            style={{ color: focused ? theme.accent : theme.dim }}
                            className="shrink-0 flex items-center"
                          >
                            {entry.selected ? '✓' : <ChevronRight size={14} />}
                          </span>
                        )}
                      </div>
                    </button>
                    {entry.onStep && (
                      <button
                        type="button"
                        className="px-2 rounded-lg text-[13px] font-bold cursor-pointer"
                        style={{ color: theme.muted }}
                        aria-label={tr('Próximo', language)}
                        onClick={() => {
                          setCursor(idx);
                          entry.onStep?.(1);
                        }}
                      >
                        ›
                      </button>
                    )}
                  </div>
                );
              })}
            </div>
          </>
        )}
      </div>

      {/* Inline Bottom Command Bar with R36S Button Icons (no L1/R1) */}
      <div
        className="px-4 py-2 flex items-center justify-center shrink-0"
        style={{
          borderTop: `1px solid ${themeHairline(theme)}`,
          color: theme.muted,
        }}
      >
        {toast ? (
          <span style={{ color: theme.accent }} className="text-[10.5px] font-semibold truncate">
            {toast}
          </span>
        ) : (
          <CommandHintStrip
            theme={theme}
            swapAb={swapAb}
            hints={[
              { key: 'DIR', label: 'Navegar' },
              { key: 'B', label: section === 'root' ? 'Entrar' : 'Alterar' },
              { key: 'A', label: 'Voltar' },
              { key: 'SELECT', label: 'Fechar' },
            ]}
          />
        )}
      </div>
    </div>
  );
});
