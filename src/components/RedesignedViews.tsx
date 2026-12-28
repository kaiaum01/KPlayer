import React, { useCallback, useEffect, useState } from 'react';
import { HomeChat, type ChatControls } from './HomeChat';
import { ArtistProfileModal } from './ArtistProfileModal';
import {
  Bluetooth,
  CloudSun,
  Film,
  FolderOpen,
  Lightbulb,
  Music2,
  Maximize2,
  Newspaper,
  Podcast,
  Radio,
  Sliders,
  Trophy,
  Tv,
  SquarePlay,
  Terminal,
  Wifi,
  Play,
  Pause,
  SkipBack,
  SkipForward,
  Heart,
  Check,
  ChevronLeft,
  ChevronRight,
  GripVertical,
  Repeat,
  Repeat1,
  RotateCcw,
  Shuffle,
  Trash2,
  UserRound,
  Compass,
  Sparkles,
  RefreshCw,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import type { LanguageCode, MediaTrack, NewsArticle, RadioStation, RepeatMode, WeatherData } from '../types';
import { tr } from '../i18n';
import { getWeatherHomeHero } from '../utils/weatherMood';
import { AudioVisualizer, rgbToRgba, themeHairline } from './R36SIcons';
import type { DiscoverTab } from './DiscoverHubScreen';

export interface HubAppItem {
  id: string;
  name: string;
  sub: string;
  icon: 'music' | 'video' | 'radio' | 'podcast' | 'football' | 'youtube' | 'iptv' | 'news' | 'smart' | 'files' | 'weather' | 'wifi' | 'ai' | 'ports' | 'discover' | 'bluetooth' | 'options';
}

export const HOME_HUB_COLUMNS = 5;
export const HOME_HUB_COUNT = 9;
export const BLADE_COLUMNS = 4;
export const BLADE_PAGE_SIZE = 2 * BLADE_COLUMNS;
export const BLADE_PODCAST_INDEX = 3;
export const BLADE_YOUTUBE_INDEX = HOME_HUB_COUNT + 1;
export const BLADE_AI_INDEX = BLADE_YOUTUBE_INDEX + 1;
export const BLADE_PORTS_INDEX = BLADE_AI_INDEX + 1;
export const BLADE_DISCOVER_INDEX = BLADE_PORTS_INDEX + 1;
export const BLADE_BLUETOOTH_INDEX = BLADE_DISCOVER_INDEX + 1;
export const BLADE_HUB_COUNT = BLADE_BLUETOOTH_INDEX + 1;
const POSTER_ROTATION_MS = 5 * 60_000;
const POSTER_BACKGROUND = '/assets/previews/cinema_still.jpg';
const BANNER_NEWS_FALLBACK = '/assets/banners/banner-news.jpg';

function weatherBannerImage(weatherData: WeatherData | null, hour: number): string {
  const code = weatherData?.current?.weatherCode ?? -1;
  const isDay = weatherData?.current?.isDay ?? (hour >= 6 && hour < 19);
  if (code >= 95) return '/assets/banners/weather-storm.jpg';
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return '/assets/banners/weather-snow.jpg';
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return '/assets/banners/weather-rain.jpg';
  if (code === 45 || code === 48) return '/assets/banners/weather-fog.jpg';
  if (code === 2 || code === 3) return '/assets/banners/weather-cloud.jpg';
  if (!isDay) return '/assets/banners/weather-night.jpg';
  if (hour >= 17 && hour <= 19) return '/assets/banners/weather-sunset.jpg';
  return '/assets/banners/weather-sun.jpg';
}

export function getRedesignedHubApps(language: LanguageCode, weatherTemp?: number | null): HubAppItem[] {
  return [
    {
      id: 'music',
      name: tr('Músicas', language),
      sub: `FLAC · MP3 · ${tr('Letras', language)}`,
      icon: 'music',
    },
    {
      id: 'video',
      name: tr('Vídeos', language),
      sub: `MP4 · MKV · ${tr('Legenda', language)}`,
      icon: 'video',
    },
    {
      id: 'radio',
      name: tr('Rádio Online', language),
      sub: tr('Estações ao vivo', language),
      icon: 'radio',
    },
    {
      id: 'iptv',
      name: 'IPTV',
      sub: 'Saimo TV · IPTV-Org',
      icon: 'iptv',
    },
    {
      id: 'smart',
      name: tr('Casa Smart', language),
      sub: tr('Tuya · Luzes & Tomadas', language),
      icon: 'smart',
    },
    {
      id: 'files',
      name: tr('Arquivos', language),
      sub: tr('Raiz · Editor · 7-Zip', language),
      icon: 'files',
    },
    {
      id: 'weather',
      name: tr('Clima', language),
      sub: weatherTemp != null ? `${Math.round(weatherTemp)}°C` : 'Open-Meteo',
      icon: 'weather',
    },
    {
      id: 'wifi',
      name: tr('Transferência Wi-Fi', language),
      sub: tr('Arquivos', language),
      icon: 'wifi',
    },
    {
      id: 'options',
      name: tr('Opções', language),
      sub: tr('Clima · Áudio · Sistema', language),
      icon: 'options',
    },
  ];
}

function HubIcon({
  kind,
  color,
  size = 17,
}: {
  kind: HubAppItem['icon'];
  color: string;
  size?: number;
}) {
  const style = { color, width: size, height: size };
  if (kind === 'music') return <Music2 style={style} strokeWidth={2} />;
  if (kind === 'video') return <Film style={style} strokeWidth={2} />;
  if (kind === 'radio') return <Radio style={style} strokeWidth={2} />;
  if (kind === 'podcast') return <Podcast style={style} strokeWidth={2} />;
  if (kind === 'football') return <Trophy style={style} strokeWidth={2} />;
  if (kind === 'youtube') return <SquarePlay style={style} strokeWidth={2} />;
  if (kind === 'iptv') return <Tv style={style} strokeWidth={2} />;
  if (kind === 'news') return <Newspaper style={style} strokeWidth={2} />;
  if (kind === 'smart') return <Lightbulb style={style} strokeWidth={2} />;
  if (kind === 'files') return <FolderOpen style={style} strokeWidth={2} />;
  if (kind === 'weather') return <CloudSun style={style} strokeWidth={2} />;
  if (kind === 'wifi') return <Wifi style={style} strokeWidth={2} />;
  if (kind === 'ai') return <Terminal style={style} strokeWidth={2} />;
  if (kind === 'ports') return <Trash2 style={style} strokeWidth={2} />;
  if (kind === 'discover') return <Compass style={style} strokeWidth={2} />;
  if (kind === 'bluetooth') return <Bluetooth style={style} strokeWidth={2} />;
  return <Sliders style={style} strokeWidth={2} />;
}

function surfaceStyle(theme: KpTheme): React.CSSProperties {
  return {
    backgroundColor: theme.panel,
    border: `1px solid ${themeHairline(theme)}`,
    borderRadius: 10,
  };
}

export function RedesignedFooterStrip({
  theme,
  toast,
}: {
  theme: KpTheme;
  hints: Array<{ k: string; l: string }>;
  toast?: string | null;
}) {
  if (!toast) return null;
  return (
    <div
      style={{
        height: 32,
        borderRadius: 14,
        backgroundColor: theme.elevated,
        color: theme.accent,
        border: `1px solid ${rgbToRgba(theme.accent, 0.45)}`,
        boxShadow: `0 4px 18px ${rgbToRgba(theme.bg, 0.55)}`,
        bottom: 12,
      }}
      className="kp-toast-in absolute left-4 right-4 max-w-[520px] mx-auto z-30 flex items-center justify-center text-[12px] font-semibold px-4 pointer-events-none"
    >
      <span className="truncate">{toast}</span>
    </div>
  );
}

interface RedesignedHomeProps {
  chatRef: React.Ref<ChatControls>;
  chatFocus: boolean;
  theme: KpTheme;
  language: LanguageCode;
  dashFocus: number;
  setDashFocus: (idx: number) => void;
  onOpenHubItem: (idx: number) => void;
  onOpenNowPlaying: () => void;
  onToggleMiniPlayback: () => void;
  miniVideo: { title: string; label: string } | null;
  onOpenPoster?: (section: 'news' | 'weather' | 'discover', discoverTab?: DiscoverTab) => void;
  activeTrack: MediaTrack | null;
  activeRadio: RadioStation | null;
  isPlaying: boolean;
  isPaused: boolean;
  currentMs: number;
  durationMs: number;
  formatTime: (ms: number) => string;
  weatherData: WeatherData | null;
  weatherMoodSeed: number;
  toast: string | null;
  tileOrder?: number[];
  editLayoutMode?: boolean;
  grabbedSlot?: number | null;
  onToggleGrabSlot?: (slot: number) => void;
  onMoveTile?: (fromSlot: number, toSlot: number) => void;
  onResetTileOrder?: () => void;
  onExitEditLayout?: () => void;
}

export function RedesignedHomeView({
  chatRef, chatFocus,
  theme,
  language,
  dashFocus,
  setDashFocus,
  onOpenHubItem,
  onOpenNowPlaying,
  onToggleMiniPlayback,
  miniVideo,
  onOpenPoster,
  activeTrack,
  activeRadio,
  isPlaying,
  isPaused,
  currentMs,
  durationMs,
  formatTime,
  weatherData,
  weatherMoodSeed,
  toast,
  tileOrder,
  editLayoutMode = false,
  grabbedSlot = null,
  onToggleGrabSlot,
  onMoveTile,
  onResetTileOrder,
  onExitEditLayout,
}: RedesignedHomeProps) {
  const baseApps = getRedesignedHubApps(language, weatherData?.current.temp ?? null);
  baseApps.splice(BLADE_PODCAST_INDEX, 0, {
    id: 'podcast', name: 'Podcasts', sub: tr('Episódios', language),
    icon: 'podcast',
  });
  baseApps.push({ id: 'youtube', name: 'YouTube Music', sub: tr('Músicas · Vídeos', language), icon: 'youtube' });
  baseApps.push({ id: 'ai', name: 'Console IA', sub: 'Nemotron 3 · Chat', icon: 'ai' });
  baseApps.push({ id: 'ports', name: 'Desinstalador de Ports', sub: 'gamelist.xml · .sh · pasta', icon: 'ports' });
  baseApps.push({ id: 'discover', name: tr('Explorar', language), sub: 'Notícias · Placar · APIs', icon: 'discover' });
  baseApps.push({ id: 'bluetooth', name: 'Bluetooth', sub: tr('Parear fones · Saída', language), icon: 'bluetooth' });
  const orderedSlots = React.useMemo(() => {
    const count = baseApps.length;
    if (tileOrder && tileOrder.length === count) {
      const seen = new Set(tileOrder);
      if (seen.size === count && tileOrder.every((n) => n >= 0 && n < count)) {
        return tileOrder;
      }
    }
    return Array.from({ length: count }, (_, idx) => idx);
  }, [baseApps.length, tileOrder]);
  const apps = orderedSlots.map((canonicalIdx) => ({ ...baseApps[canonicalIdx], canonicalIdx }));
  const safeFocus = ((dashFocus % apps.length) + apps.length) % apps.length;
  const pageSize = BLADE_PAGE_SIZE;
  const page = Math.floor(safeFocus / pageSize);
  const pageCount = Math.ceil(apps.length / pageSize);
  const swipeStart = React.useRef<{ x: number; y: number } | null>(null);
  const wheelChangedAt = React.useRef(0);
  const [dragFromSlot, setDragFromSlot] = React.useState<number | null>(null);
  const [dragOverSlot, setDragOverSlot] = React.useState<number | null>(null);
  const [online, setOnline] = React.useState(() => navigator.onLine);
  const [headlines, setHeadlines] = React.useState<NewsArticle[]>([]);
  const [posterStep, setPosterStep] = React.useState(0);
  React.useEffect(() => {
    const sync = () => {
      setOnline(navigator.onLine);
      setPosterStep(0);
    };
    window.addEventListener('online', sync);
    window.addEventListener('offline', sync);
    const timer = window.setInterval(() => setPosterStep((step) => step + 1), POSTER_ROTATION_MS);
    return () => {
      window.removeEventListener('online', sync);
      window.removeEventListener('offline', sync);
      window.clearInterval(timer);
    };
  }, []);
  React.useEffect(() => {
    if (!online) return;
    const controller = new AbortController();
    const refresh = async () => {
      const signal = AbortSignal.any([controller.signal, AbortSignal.timeout(25000)]);
      try {
        const response = await fetch('/api/news?category=all', { signal });
        if (!response.ok) throw new Error('news_unavailable');
        const data = await response.json() as { articles?: NewsArticle[]; fetchedAt?: number };
        if (!controller.signal.aborted) {
          const fresh = typeof data.fetchedAt === 'number' && Date.now() - data.fetchedAt < 10 * 60_000;
          setHeadlines(fresh && Array.isArray(data.articles) ? data.articles.slice(0, 4) : []);
        }
      } catch {
        if (!controller.signal.aborted) setHeadlines([]);
      }
    };
    void refresh();
    const timer = window.setInterval(refresh, 5 * 60_000);
    return () => { controller.abort(); window.clearInterval(timer); };
  }, [online]);
  const changePage = (direction: number) => {
    const nextPage = Math.max(0, Math.min(page + direction, pageCount - 1));
    if (nextPage !== page) setDashFocus(nextPage * pageSize);
  };
  const r = 10;
  const accentFg = theme.accentFg ?? theme.bg;
  const isPlayingActive = isPlaying && !isPaused;
  const miniPlaybackButton = (
    <button type="button" onClick={(e) => { e.stopPropagation(); onToggleMiniPlayback(); }} className="shrink-0 p-1.5 cursor-pointer"
      style={{ color: theme.accent }} aria-label={tr(isPlayingActive ? 'Pausar' : 'Tocar', language)}>
      {isPlayingActive ? <Pause size={18} /> : <Play size={18} />}
    </button>
  );
  const progressPct = durationMs > 0 ? Math.min(100, Math.max(0, (currentMs / durationMs) * 100)) : 0;

  const nowTitle = activeRadio
    ? activeRadio.name
    : activeTrack
    ? activeTrack.title
    : 'Midnight Drive';
  const nowSub = activeTrack?.id.startsWith('podcast-')
    ? `Podcasts · ${activeTrack.album}`
    : activeTrack?.url?.startsWith('youtube://')
    ? `YouTube Music · ${activeTrack.artist || 'YouTube'}`
    : activeRadio
    ? `${activeRadio.country || 'Online'} · ${tr('Ao vivo', language)}`
    : activeTrack
    ? activeTrack.artist || tr('Reprodução local', language)
    : tr('Pronto para dar o play', language);
  const nowCover = activeTrack?.coverUrl || activeRadio?.favicon || '/assets/previews/album_midnight.jpg';
  const weatherCopy = getWeatherHomeHero(weatherData, weatherMoodSeed);
  const hour = new Date().getHours();
  const greeting = tr(hour < 12 ? 'Bom dia' : hour < 18 ? 'Boa tarde' : 'Boa noite', language);
  type BannerSlide = {
    tag: string;
    title: string;
    sub: string;
    image: string;
    section: 'weather' | 'discover' | 'news' | 'promo';
    discoverTab?: DiscoverTab;
  };
  const welcomeSlide: BannerSlide = {
    tag: weatherCopy ? `${weatherCopy.headline} · ${weatherCopy.accentSuffix}` : tr('CLIMA', language),
    title: greeting,
    sub: weatherCopy?.subtitle ?? `${tr('Seu som.', language)} ${tr('Sua tela.', language)}`,
    image: weatherBannerImage(weatherData, hour),
    section: 'weather',
  };
  const explorarSlides: BannerSlide[] = [
    {
      tag: `${tr('EXPLORAR', language)} · ${tr('NOTÍCIAS', language)}`,
      title: tr('Manchetes do dia', language),
      sub: tr('Fotos, categorias e vídeos direto no Explorar', language),
      image: '/assets/banners/banner-news.jpg',
      section: 'discover',
      discoverTab: 'news',
    },
    {
      tag: `${tr('EXPLORAR', language)} · ${tr('PLACAR DA BOLA', language)}`,
      title: tr('Rodada e placares ao vivo', language),
      sub: tr('Estatísticas, eventos e escalações no Explorar', language),
      image: '/assets/banners/banner-football.jpg',
      section: 'discover',
      discoverTab: 'football',
    },
    {
      tag: `${tr('EXPLORAR', language)} · DEEZER`,
      title: tr('Paradas e prévias de 30s', language),
      sub: tr('Descubra músicas em alta e ouça prévias', language),
      image: '/assets/banners/banner-music.jpg',
      section: 'discover',
      discoverTab: 'deezer',
    },
    {
      tag: `${tr('EXPLORAR', language)} · LAST.FM`,
      title: tr('Artistas semelhantes', language),
      sub: tr('Encontre novos artistas pelo seu gosto musical', language),
      image: '/assets/banners/banner-lastfm.jpg',
      section: 'discover',
      discoverTab: 'lastfm',
    },
    {
      tag: `${tr('EXPLORAR', language)} · SÉRIES`,
      title: tr('Guia TVmaze', language),
      sub: tr('Sinopses, episódios e tendências da TV', language),
      image: '/assets/banners/banner-series.jpg',
      section: 'discover',
      discoverTab: 'tvmaze',
    },
    {
      tag: `${tr('EXPLORAR', language)} · ANIMES`,
      title: tr('Em alta no AniList', language),
      sub: tr('Temporadas, notas e novidades de anime', language),
      image: '/assets/banners/banner-anime.jpg',
      section: 'discover',
      discoverTab: 'anilist',
    },
    {
      tag: `${tr('EXPLORAR', language)} · FÓRMULA 1`,
      title: tr('Calendário OpenF1', language),
      sub: tr('Sessões, circuitos e datas da temporada', language),
      image: '/assets/banners/banner-f1.jpg',
      section: 'discover',
      discoverTab: 'openf1',
    },
    {
      tag: `${tr('EXPLORAR', language)} · JOGOS`,
      title: tr('Jogos grátis e brindes', language),
      sub: tr('Promoções ativas e títulos Free-to-Play', language),
      image: '/assets/banners/banner-games.jpg',
      section: 'discover',
      discoverTab: 'games',
    },
    {
      tag: `${tr('EXPLORAR', language)} · HOJE`,
      title: tr('Wikipédia do dia', language),
      sub: tr('Fatos históricos no idioma do player', language),
      image: '/assets/banners/banner-wiki.jpg',
      section: 'discover',
      discoverTab: 'wiki',
    },
    {
      tag: `${tr('EXPLORAR', language)} · MOEDAS`,
      title: tr('Câmbio e conversão', language),
      sub: tr('Consulte USD, EUR, BRL e outras moedas', language),
      image: '/assets/banners/banner-currency.jpg',
      section: 'discover',
      discoverTab: 'currency',
    },
  ];
  const promoSlides: BannerSlide[] = [
    {
      tag: tr('MÚSICAS', language),
      title: tr('Sua biblioteca', language),
      sub: tr('Álbuns, letras e favoritos', language),
      image: '/assets/banners/banner-music.jpg',
      section: 'promo',
    },
    {
      tag: tr('VÍDEOS', language),
      title: tr('Sessão de cinema', language),
      sub: tr('Assista aos vídeos do cartão', language),
      image: POSTER_BACKGROUND,
      section: 'promo',
    },
    {
      tag: tr('RÁDIO ONLINE', language),
      title: tr('Sintonize ao vivo', language),
      sub: tr('Busque estações e salve as favoritas', language),
      image: '/assets/previews/radio_dial.jpg',
      section: 'promo',
    },
    {
      tag: 'PODCASTS',
      title: tr('Episódios sob demanda', language),
      sub: tr('Player completo igual ao de música', language),
      image: '/assets/banners/banner-podcasts.jpg',
      section: 'promo',
    },
    {
      tag: 'IPTV · SAIMO TV',
      title: tr('Canais ao vivo em primeiro lugar', language),
      sub: tr('Abra o IPTV direto pelo Console Blade', language),
      image: '/assets/banners/banner-iptv.jpg',
      section: 'promo',
    },
    {
      tag: 'YOUTUBE MUSIC',
      title: tr('Músicas e vídeos', language),
      sub: tr('Toque direto no player e no miniplayer', language),
      image: '/assets/banners/banner-youtube.jpg',
      section: 'promo',
    },
    {
      tag: 'BLUETOOTH',
      title: tr('Parear fones e caixas', language),
      sub: tr('Gerencie saída de áudio sem fio', language),
      image: '/assets/banners/banner-options.jpg',
      section: 'promo',
    },
  ];
  const newsSlides: BannerSlide[] = (online ? headlines : []).map((article) => ({
    tag: tr('Notícias', language), title: article.title, sub: article.source,
    image: article.imageUrl || BANNER_NEWS_FALLBACK, section: 'news',
  }));
  const slides: BannerSlide[] = [welcomeSlide, ...explorarSlides, ...promoSlides, ...newsSlides];
  const activeSlideIndex = ((posterStep % slides.length) + slides.length) % slides.length;
  const currentPoster = slides[activeSlideIndex];
  const bannerImage = currentPoster.image;
  const posterBanner = (
    <div
      role="button"
      tabIndex={0}
      onClick={() => {
        if (currentPoster.section === 'weather') onOpenPoster?.('weather');
        else if (currentPoster.section === 'discover') onOpenPoster?.('discover', currentPoster.discoverTab);
        else if (currentPoster.section === 'news') onOpenPoster?.('news');
        else setPosterStep((step) => step + 1);
      }}
      onKeyDown={(e) => {
        if (e.key === 'Enter' || e.key === ' ') {
          e.preventDefault();
          if (currentPoster.section === 'weather') onOpenPoster?.('weather');
          else if (currentPoster.section === 'discover') onOpenPoster?.('discover', currentPoster.discoverTab);
          else if (currentPoster.section === 'news') onOpenPoster?.('news');
          else setPosterStep((step) => step + 1);
        }
      }}
      aria-label={currentPoster.title}
      style={{
        borderRadius: r,
        border: `1px solid ${themeHairline(theme)}`,
        background: `linear-gradient(112deg, ${theme.elevated}, ${theme.bg})`,
      }}
      className="group relative overflow-hidden text-left cursor-pointer transition-all hover:brightness-105 min-h-0"
    >
      <div key={`${currentPoster.section}-${activeSlideIndex}-${currentPoster.title}`} className="absolute inset-0 motion-safe:animate-[kp-banner-slide_360ms_ease-out]">
      {bannerImage && (
        <>
          <img
            key={bannerImage}
            src={bannerImage}
            alt={currentPoster.title}
            referrerPolicy="no-referrer"
            onError={(event) => {
              if (!event.currentTarget.src.endsWith(POSTER_BACKGROUND)) {
                event.currentTarget.src = POSTER_BACKGROUND;
              } else {
                event.currentTarget.hidden = true;
              }
            }}
            className="absolute inset-0 w-full h-full object-cover opacity-90"
          />
          <div className="absolute inset-0 bg-gradient-to-r from-black/84 via-black/48 to-black/18" />
          <div className="absolute inset-0 bg-gradient-to-t from-black/72 via-transparent to-black/22" />
        </>
      )}
      <div className="relative z-10 h-full flex flex-col justify-center px-3 py-1.5 pr-12">
        <div style={{ color: theme.accent }} className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-widest shrink-0">
          {currentPoster.section === 'weather' && <CloudSun size={16} className="shrink-0" aria-hidden="true" />}
          <span className="truncate">{currentPoster.tag}</span>
        </div>
        <div style={{ color: bannerImage ? '#fff' : theme.text }} className="text-[17px] @min-[560px]:text-[21px] font-bold tracking-tight leading-tight mt-0.5 line-clamp-2">
          {currentPoster.title}
        </div>
        <div style={{ color: bannerImage ? 'rgba(255,255,255,0.78)' : theme.muted }} className="text-[11px] mt-1 line-clamp-2 pr-8">{currentPoster.sub}</div>
      </div>
      </div>
      {slides.length > 1 && (
        <>
          <div className="absolute top-2 right-2 z-20 flex items-center gap-1">
            <button
              type="button"
              onClick={(e) => {
                e.stopPropagation();
                setPosterStep((step) => step - 1);
              }}
              aria-label={tr('Anterior', language)}
              className="w-6 h-6 rounded-full flex items-center justify-center bg-black/55 hover:bg-black/80 text-white cursor-pointer"
            >
              <ChevronLeft size={13} />
            </button>
            <button
              type="button"
              onClick={(e) => {
                e.stopPropagation();
                setPosterStep((step) => step + 1);
              }}
              aria-label={tr('Próximo anúncio', language)}
              className="w-6 h-6 rounded-full flex items-center justify-center bg-black/55 hover:bg-black/80 text-white cursor-pointer"
            >
              <ChevronRight size={13} />
            </button>
          </div>
          <div className="absolute bottom-2 right-2.5 z-20 flex items-center gap-1 max-w-[160px] overflow-hidden">
            {slides.map((_, idx) => (
              <button
                key={idx}
                type="button"
                onClick={(e) => {
                  e.stopPropagation();
                  setPosterStep(idx);
                }}
                aria-label={`Slide ${idx + 1}`}
                className="rounded-full transition-all cursor-pointer shrink-0"
                style={{
                  width: idx === activeSlideIndex ? 12 : 5,
                  height: 5,
                  backgroundColor: idx === activeSlideIndex ? theme.accent : 'rgba(255,255,255,0.38)',
                }}
              />
            ))}
          </div>
        </>
      )}
    </div>
  );

  const hints = [
    { k: 'D-Pad', l: tr('Navegar', language) },
    { k: 'B', l: tr('Abrir', language) },
    { k: 'X', l: tr('Clima', language) },
    { k: 'SELECT', l: tr('Opções', language) },
  ];

  return (
    <div className="flex-1 min-h-0 flex flex-col relative z-10">
      <div className="flex-1 min-h-0 p-3 flex flex-col gap-2.5 w-full mx-auto overflow-hidden">
        {/* Top Hero Strip: Spotlight Hero (left) + Compact Now Playing Card (right) */}
        <div className="grid gap-2.5 shrink-0 h-[clamp(76px,26cqh,144px)] grid-cols-[minmax(0,1fr)_minmax(108px,34%)]">
          {posterBanner}

          {miniVideo ? (
            <div
              role="button"
              tabIndex={0}
              onClick={onOpenNowPlaying}
              onKeyDown={(e) => {
                if (e.key === 'Enter' || e.key === ' ') {
                  e.preventDefault();
                  onOpenNowPlaying();
                }
              }}
              aria-label={tr('Abrir vídeo', language)}
              style={surfaceStyle(theme)}
              className="min-h-0 flex flex-col p-2 gap-1 cursor-pointer transition-all hover:brightness-105"
            >
              <div className="min-h-0 flex-1 rounded bg-black/70" />
              <div className="h-5 shrink-0 flex items-center gap-1.5" style={{ color: theme.text }}>
                <button
                  type="button"
                  onClick={(e) => {
                    e.stopPropagation();
                    onToggleMiniPlayback();
                  }}
                  className="shrink-0 cursor-pointer"
                  aria-label={tr(isPaused ? 'Tocar' : 'Pausar', language)}
                >
                  {isPaused ? <Play size={14} /> : <Pause size={14} />}
                </button>
                <span title={miniVideo.title} className="min-w-0 flex-1 truncate text-[10px] font-bold">{miniVideo.label} · {miniVideo.title}</span>
                <Maximize2 size={13} className="shrink-0" aria-hidden="true" />
              </div>
            </div>
          ) : (
          <div
            role="button"
            tabIndex={0}
            onClick={onOpenNowPlaying}
            onKeyDown={(e) => {
              if (e.key === 'Enter' || e.key === ' ') {
                e.preventDefault();
                onOpenNowPlaying();
              }
            }}
            aria-label={tr('Abrir player completo', language)}
            style={surfaceStyle(theme)}
            className="min-h-0 overflow-hidden flex flex-col justify-between cursor-pointer transition-all hover:brightness-105 gap-1 p-2"
          >
            <div className="text-left w-full min-w-0">
            <div className="flex items-center gap-2.5 min-w-0">
              <img
                src={nowCover}
                alt=""
                style={{ borderRadius: Math.max(4, r - 3) }}
                className="w-8 h-8 @min-[520px]:w-10 @min-[520px]:h-10 object-cover shrink-0"
                onError={(e) => {
                  (e.currentTarget as HTMLImageElement).src = '/assets/previews/album_midnight.jpg';
                }}
              />
              <div className="min-w-0 flex-1">
                <div style={{ color: theme.text }} className="text-[12.5px] font-bold truncate leading-tight mt-0.5">
                  {nowTitle}
                </div>
                <div style={{ color: theme.muted }} className="text-[10.5px] truncate">
                  {nowSub}
                </div>
              </div>
            </div>
            </div>

            <div className="flex items-center gap-2">
              {miniPlaybackButton}
              <div className="min-w-0 flex-1 space-y-1">
              <div
                style={{ backgroundColor: theme.elevated }}
                className="w-full h-[4px] rounded-full overflow-hidden"
              >
                <div
                  style={{
                    width: `${activeRadio ? 100 : progressPct}%`,
                    backgroundColor: theme.accent,
                  }}
                  className="h-full rounded-full transition-all"
                />
              </div>
              <div
                style={{ color: theme.muted }}
                className="flex items-center justify-between text-[9.5px] font-mono tabular-nums"
              >
                <span>{activeRadio ? tr('AO VIVO', language) : formatTime(currentMs)}</span>
                <span>{activeRadio ? 'FM' : formatTime(durationMs)}</span>
              </div>
              </div>
            </div>
          </div>
          )}
        </div>

        {!editLayoutMode && <HomeChat ref={chatRef} theme={theme} focused={chatFocus} />}
        {editLayoutMode && (
          <div
            style={{
              backgroundColor: theme.panel,
              border: `1px solid ${rgbToRgba(theme.accent, 0.45)}`,
              borderRadius: Math.max(8, r - 2),
            }}
            className="shrink-0 flex items-center justify-between gap-2 px-3 py-1.5"
          >
            <div className="flex items-center gap-2 min-w-0">
              <GripVertical size={14} style={{ color: theme.accent }} className="shrink-0" />
              <span style={{ color: theme.text }} className="text-[11px] font-semibold truncate">
                {tr('Organizar blocos · Banner e miniplayer fixos', language)}
              </span>
            </div>
            <div className="flex items-center gap-1.5 shrink-0">
              {pageCount > 1 && (
                <div className="inline-flex items-center gap-0.5 mr-1">
                  <button
                    type="button"
                    onClick={() => changePage(-1)}
                    disabled={page === 0}
                    aria-label={tr('Página anterior', language)}
                    style={{ backgroundColor: theme.elevated, color: theme.text }}
                    className="h-7 w-7 rounded-md grid place-items-center cursor-pointer disabled:opacity-40"
                  >
                    <ChevronLeft size={14} />
                  </button>
                  <button
                    type="button"
                    onClick={() => changePage(1)}
                    disabled={page >= pageCount - 1}
                    aria-label={tr('Próxima página', language)}
                    style={{ backgroundColor: theme.elevated, color: theme.text }}
                    className="h-7 w-7 rounded-md grid place-items-center cursor-pointer disabled:opacity-40"
                  >
                    <ChevronRight size={14} />
                  </button>
                </div>
              )}
              <button
                type="button"
                onClick={onResetTileOrder}
                style={{ backgroundColor: theme.elevated, color: theme.text }}
                className="h-7 px-2.5 rounded-md inline-flex items-center gap-1 text-[11px] font-semibold cursor-pointer"
              >
                <RotateCcw size={12} />
                {tr('Restaurar', language)}
              </button>
              <button
                type="button"
                onClick={onExitEditLayout}
                style={{ backgroundColor: theme.accent, color: accentFg }}
                className="h-7 px-2.5 rounded-md inline-flex items-center gap-1 text-[11px] font-bold cursor-pointer"
              >
                <Check size={13} />
                {tr('Concluir', language)}
              </button>
            </div>
          </div>
        )}

        <div
          className="w-full flex-1 min-h-0 overflow-hidden touch-pan-x"
          onWheel={(event) => {
            if (Math.abs(event.deltaY) <= Math.abs(event.deltaX) || event.ctrlKey) return;
            const now = Date.now();
            if (now - wheelChangedAt.current < 450) return;
            wheelChangedAt.current = now;
            changePage(event.deltaY > 0 ? 1 : -1);
          }}
          onTouchStart={!editLayoutMode ? (event) => {
            const touch = event.touches[0];
            swipeStart.current = { x: touch.clientX, y: touch.clientY };
          } : undefined}
          onTouchCancel={() => { swipeStart.current = null; }}
          onTouchEnd={!editLayoutMode ? (event) => {
            const start = swipeStart.current;
            swipeStart.current = null;
            if (!start) return;
            const touch = event.changedTouches[0];
            const dx = touch.clientX - start.x;
            const dy = touch.clientY - start.y;
            if (Math.abs(dy) > 35 && Math.abs(dy) > Math.abs(dx)) changePage(dy < 0 ? 1 : -1);
          } : undefined}
        >
          <div className="flex w-full transition-transform duration-300 motion-reduce:transition-none h-full flex-col"
               style={{ transform: `translateY(${-100 * page}%)` }}>
          {Array.from({ length: pageCount }, (_, p) => (
            <div key={p} inert={p !== page} className="grid w-full shrink-0 gap-2 h-full grid-cols-4 grid-rows-2">
          {apps.slice(p * pageSize, (p + 1) * pageSize).map((app, position) => {
            const i = p * pageSize + position;
            const focused = i === safeFocus && !chatFocus;
            const isEditing = editLayoutMode;
            const isGrabbed = isEditing && (grabbedSlot === i || dragFromSlot === i);
            const isDropTarget = isEditing && dragOverSlot === i && dragFromSlot !== null && dragFromSlot !== i;
            const fg = focused && !isEditing ? accentFg : isGrabbed ? accentFg : theme.text;
            const subFg = focused && !isEditing ? rgbToRgba(accentFg, 0.78) : isGrabbed ? rgbToRgba(accentFg, 0.82) : theme.muted;
            return (
              <div
                key={app.id}
                role="button"
                tabIndex={0}
                draggable={isEditing}
                onDragStart={isEditing ? (e) => {
                  setDragFromSlot(i);
                  e.dataTransfer.effectAllowed = 'move';
                  e.dataTransfer.setData('text/plain', String(i));
                } : undefined}
                onDragOver={isEditing ? (e) => {
                  e.preventDefault();
                  e.dataTransfer.dropEffect = 'move';
                  if (dragOverSlot !== i) setDragOverSlot(i);
                } : undefined}
                onDragLeave={isEditing ? () => {
                  if (dragOverSlot === i) setDragOverSlot(null);
                } : undefined}
                onDrop={isEditing ? (e) => {
                  e.preventDefault();
                  const fromRaw = e.dataTransfer.getData('text/plain');
                  const from = dragFromSlot ?? (fromRaw ? Number(fromRaw) : NaN);
                  setDragFromSlot(null);
                  setDragOverSlot(null);
                  if (Number.isInteger(from) && from >= 0 && from < apps.length && from !== i) {
                    onMoveTile?.(from, i);
                  }
                } : undefined}
                onDragEnd={isEditing ? () => {
                  setDragFromSlot(null);
                  setDragOverSlot(null);
                } : undefined}
                onMouseEnter={() => setDashFocus(i)}
                onClick={() => {
                  if (isEditing) onToggleGrabSlot?.(i);
                  else onOpenHubItem(app.canonicalIdx);
                }}
                onKeyDown={(e) => {
                  if (e.key === 'Enter' || e.key === ' ') {
                    e.preventDefault();
                    if (isEditing) onToggleGrabSlot?.(i);
                    else onOpenHubItem(app.canonicalIdx);
                  }
                }}
                style={
                  isGrabbed
                    ? {
                        backgroundColor: theme.accent,
                        border: `2px solid ${theme.text}`,
                        borderRadius: r,
                      }
                    : isDropTarget
                    ? {
                        backgroundColor: rgbToRgba(theme.accent, 0.2),
                        border: `2px dashed ${theme.accent}`,
                        borderRadius: r,
                      }
                    : isEditing
                    ? {
                        backgroundColor: theme.panel,
                        border: focused
                          ? `2px dashed ${theme.accent}`
                          : `1px dashed ${rgbToRgba(theme.accent, 0.55)}`,
                        borderRadius: r,
                      }
                    : focused
                    ? {
                        backgroundColor: theme.accent,
                        border: `1px solid ${theme.accent}`,
                        borderRadius: r,
                      }
                    : surfaceStyle(theme)
                }
                className={`flex min-w-0 flex-col justify-between text-left transition-all ${
                  isEditing ? 'cursor-grab active:cursor-grabbing' : 'cursor-pointer'
                } ${'min-h-0 overflow-hidden p-1.5 @min-[520px]:p-2.5'}`}
              >
                <div className="flex items-center justify-between w-full gap-1">
                  <HubIcon
                    kind={app.icon}
                    color={isGrabbed || (focused && !isEditing) ? accentFg : theme.accent}
                    size={22}
                  />
                  {isEditing && (
                    <div className="flex items-center gap-0.5 shrink-0" onClick={(e) => e.stopPropagation()}>
                      <button
                        type="button"
                        disabled={i === 0}
                        onClick={() => onMoveTile?.(i, i - 1)}
                        aria-label={tr('Mover para trás', language)}
                        style={{
                          backgroundColor: isGrabbed ? rgbToRgba(accentFg, 0.18) : theme.elevated,
                          color: isGrabbed ? accentFg : theme.text,
                        }}
                        className="h-5 w-5 rounded grid place-items-center cursor-pointer disabled:opacity-35"
                      >
                        <ChevronLeft size={12} />
                      </button>
                      <button
                        type="button"
                        disabled={i >= apps.length - 1}
                        onClick={() => onMoveTile?.(i, i + 1)}
                        aria-label={tr('Mover para frente', language)}
                        style={{
                          backgroundColor: isGrabbed ? rgbToRgba(accentFg, 0.18) : theme.elevated,
                          color: isGrabbed ? accentFg : theme.text,
                        }}
                        className="h-5 w-5 rounded grid place-items-center cursor-pointer disabled:opacity-35"
                      >
                        <ChevronRight size={12} />
                      </button>
                    </div>
                  )}
                </div>
                <div className="mt-1 min-w-0">
                  <div style={{ color: fg }} className="text-[12.5px] font-bold leading-tight line-clamp-2">
                    {app.name}
                  </div>
                  <div style={{ color: subFg }} className="text-[10px] truncate mt-0.5">
                    {isGrabbed ? tr('Movendo bloco...', language) : app.sub}
                  </div>
                </div>
              </div>
            );
          })}
            </div>
          ))}
          </div>
        </div>
      </div>

      <RedesignedFooterStrip theme={theme} hints={hints} toast={toast} />
    </div>
  );
}

interface RedesignedMusicProps {
  theme: KpTheme;
  language: LanguageCode;
  activeTrack: MediaTrack | null;
  audioTracks: MediaTrack[];
  audioPanel: 0 | 1 | 2;
  setAudioPanel: (panel: 0 | 1 | 2) => void;
  queueCursor: number;
  setQueueCursor: (idx: number) => void;
  activeLyricIndex: number;
  isPlaying: boolean;
  isPaused: boolean;
  currentMs: number;
  durationMs: number;
  volume: number;
  formatTime: (ms: number) => string;
  onTogglePlayPause: () => void;
  onStepTrack: (dir: -1 | 1) => void;
  onSeekRatio: (ratio: number) => void;
  repeatMode: RepeatMode;
  shuffled: boolean;
  favorite: boolean;
  onCycleRepeat: () => void;
  onToggleShuffle: () => void;
  onToggleFavorite: () => void;
  onPlayTrack: (t: MediaTrack) => void;
  onSearchYouTubeMusic?: (query: string) => void;
  youtubeNotice?: {
    kind: 'error' | 'blocked';
    message: string;
    videoId: string;
    onPlay?: () => void;
    onRetry: () => void;
  } | null;
  toast: string | null;
}

export function RedesignedMusicView({
  theme,
  language,
  activeTrack,
  audioTracks,
  audioPanel,
  setAudioPanel,
  queueCursor,
  setQueueCursor,
  activeLyricIndex,
  isPlaying,
  isPaused,
  currentMs,
  durationMs,
  volume,
  formatTime,
  onTogglePlayPause,
  onStepTrack,
  onSeekRatio,
  repeatMode,
  shuffled,
  favorite,
  onCycleRepeat,
  onToggleShuffle,
  onToggleFavorite,
  onPlayTrack,
  onSearchYouTubeMusic,
  youtubeNotice,
  toast,
}: RedesignedMusicProps) {
  const [artistModalOpen, setArtistModalOpen] = useState(false);
  const [showMixPanel, setShowMixPanel] = useState(false);
  const [mixItems, setMixItems] = useState<Array<{ title: string; subtitle: string; badge: string }>>([]);
  const [mixSource, setMixSource] = useState<'cache' | 'online' | null>(null);
  const [mixLoading, setMixLoading] = useState(false);
  const [mixError, setMixError] = useState<string | null>(null);
  const [mixLoadedSeed, setMixLoadedSeed] = useState<string | null>(null);
  const mixSeed = `${activeTrack?.artist ?? ''}\t${activeTrack?.title ?? ''}`;

  const loadMix = useCallback(async (refresh = false) => {
    setMixLoading(true);
    setMixError(null);
    try {
      const params = new URLSearchParams();
      if (activeTrack?.artist?.trim()) params.set('q', mixSeed);
      if (refresh) params.set('refresh', '1');
      const res = await fetch(`/api/discover/mix?${params.toString()}`);
      const data = (await res.json()) as {
        ok?: boolean;
        source?: 'cache' | 'online';
        items?: Array<{ title: string; subtitle: string; badge: string }>;
        error?: string;
      };
      if (!res.ok || !data.ok) {
        setMixItems([]);
        setMixSource(null);
        setMixError(data.error || 'Sem sugestões disponíveis.');
      } else {
        setMixItems(Array.isArray(data.items) ? data.items : []);
        setMixSource(data.source ?? 'online');
        setMixLoadedSeed(mixSeed);
      }
    } catch {
      setMixItems([]);
      setMixSource(null);
      setMixError('Não foi possível consultar sugestões agora.');
    } finally {
      setMixLoading(false);
    }
  }, [activeTrack?.artist, mixSeed]);

  useEffect(() => {
    if (showMixPanel && mixLoadedSeed !== mixSeed) {
      void loadMix(false);
    }
  }, [showMixPanel, mixLoadedSeed, mixSeed, loadMix]);

  const r = 10;
  const accentFg = theme.accentFg ?? theme.bg;
  const canOpenArtist = Boolean(activeTrack?.artist && activeTrack.artist.trim().length > 0);
  const isPlayingActive = isPlaying && !isPaused;
  const trackIdx = activeTrack ? audioTracks.findIndex((t) => t.id === activeTrack.id) : -1;
  const nextSong = repeatMode === 1 && activeTrack ? activeTrack.title
    : shuffled && audioTracks.length > 1 ? tr('Faixa aleatória', language)
    : (audioTracks.length > 1 || trackIdx < 0 || repeatMode === 2) && audioTracks.length
      ? audioTracks[(trackIdx + 1) % audioTracks.length].title : tr('Fim da fila', language);
  const progressPct = durationMs > 0 ? Math.min(100, Math.max(0, (currentMs / durationMs) * 100)) : 0;
  const coverSrc = activeTrack?.coverUrl || '/assets/previews/album_midnight.jpg';
  const repeatLabel = tr(repeatMode === 1 ? 'Repetir faixa' : repeatMode === 2 ? 'Repetir fila' : 'Repetição desligada', language);
  const quickControls = [
    { label: tr('Ordem aleatória', language), icon: <Shuffle size={16} />, pressed: shuffled, activate: onToggleShuffle },
    { label: repeatLabel, icon: repeatMode === 1 ? <Repeat1 size={16} /> : <Repeat size={16} />, pressed: repeatMode !== 0, activate: onCycleRepeat },
    { label: tr('Favorito', language), icon: <Heart size={16} fill={favorite ? 'currentColor' : 'none'} />, pressed: favorite, activate: onToggleFavorite, disabled: !activeTrack },
  ];

  const prevLyric =
    activeTrack?.lyrics?.length && activeLyricIndex > 0
      ? activeTrack.lyrics[activeLyricIndex - 1].text
      : '';
  const curLyric = activeTrack?.lyrics?.length
    ? activeLyricIndex >= 0
      ? activeTrack.lyrics[activeLyricIndex].text
      : tr('Aguardando a letra...', language)
    : tr('Letras sincronizadas (.lrc) prontas', language);
  const nextLyric =
    activeTrack?.lyrics?.length && activeLyricIndex + 1 < activeTrack.lyrics.length
      ? activeTrack.lyrics[activeLyricIndex + 1].text
      : activeTrack?.lyrics?.length
      ? ''
      : tr('Adicione um arquivo .lrc na pasta da música', language);

  const hints = [
    { k: 'B', l: isPlayingActive ? tr('Pausar', language) : tr('Tocar', language) },
    { k: 'L1/R1', l: tr('Faixa', language) },
    { k: 'X', l: tr('Aba', language) },
    { k: 'A', l: tr('Voltar', language) },
  ];

  return (
    <div className="flex-1 min-h-0 flex flex-col relative z-10">
      <div className="flex-1 min-h-0 p-3 grid grid-cols-1 @min-[540px]:grid-cols-[clamp(120px,40cqh,216px)_minmax(0,1fr)] gap-3 items-stretch overflow-y-auto w-full max-w-[960px] mx-auto">
        {/* Left Artwork Column */}
        <div className="flex flex-row flex-wrap @min-[540px]:flex-col @min-[540px]:items-stretch items-center gap-2">
          <div
            style={{
              borderRadius: r,
              border: `1px solid ${themeHairline(theme)}`,
            }}
            className="w-[88px] aspect-square @min-[540px]:w-full overflow-hidden shrink-0"
          >
            <img
              src={coverSrc}
              alt=""
              className="w-full h-full object-cover"
              onError={(e) => {
                (e.currentTarget as HTMLImageElement).src = '/assets/previews/album_midnight.jpg';
              }}
            />
          </div>
          <div
            style={{ color: theme.muted }}
            className="flex-1 @min-[540px]:flex-none @min-[540px]:w-full flex flex-col @min-[540px]:flex-row @min-[540px]:justify-between text-[10.5px] font-mono tabular-nums gap-0.5"
          >
            <span>
              {tr('Faixa', language)} {audioTracks.length ? trackIdx + 1 : 0}/{audioTracks.length}
            </span>
            <span>Vol {volume}%</span>
          </div>
          <div className="basis-full min-w-0 @min-[540px]:basis-auto @min-[540px]:mt-auto @min-[540px]:h-[70px] @min-[540px]:w-full rounded px-2 py-1.5"
            style={{ background: theme.panel, border: `1px solid ${themeHairline(theme)}` }}>
            <div className="text-[11px] font-bold" style={{ color: theme.accent }}>{tr('Próxima música', language)}</div>
            <div className="truncate text-sm font-bold" title={nextSong}>{nextSong}</div>
            <div className="mt-1">
              <AudioVisualizer theme={theme} bars={16} width={108} height={19} active={isPlayingActive} />
            </div>
          </div>
        </div>

        {/* Right Info + Lyrics/Queue + Transport Column */}
        <div className="flex flex-col justify-between gap-2 min-h-0 min-w-0">
          {/* Top Kicker + Tabs */}
          <div className="flex items-start justify-between gap-2">
            <div className="min-w-0">
              <div
                style={{ color: theme.accent }}
                className="text-[10px] font-mono font-bold uppercase tracking-widest truncate"
              >
                {activeTrack?.format ?? 'AUDIO'}
                {activeTrack?.bitrateKbps ? ` · ${activeTrack.bitrateKbps} kbps` : ''}
                {activeTrack?.album ? ` · ${activeTrack.album}` : ''}
              </div>
              <div
                style={{ color: theme.text }}
                className="text-[24px] @min-[620px]:text-[32px] font-extrabold tracking-tight leading-tight mt-0.5 truncate"
              >
                {activeTrack?.title ?? tr('Pronto para dar o play', language)}
              </div>
              {canOpenArtist ? (
                <button
                  type="button"
                  onClick={() => setArtistModalOpen(true)}
                  style={{ color: theme.muted }}
                  className="text-[15px] font-bold truncate mt-0.5 flex items-center gap-1.5 hover:underline cursor-pointer max-w-full"
                  title={tr('Abrir perfil do artista (TheAudioDB)', language)}
                >
                  <span className="truncate">{activeTrack?.artist}</span>
                  <UserRound size={13} style={{ color: theme.accent }} className="shrink-0" />
                </button>
              ) : (
                <div style={{ color: theme.muted }} className="text-[15px] font-bold truncate mt-0.5">
                  {activeTrack?.artist ?? tr('Artista não informado', language)}
                </div>
              )}
            </div>

            <div className="flex items-center gap-1 shrink-0">
              {(['Letras', 'Fila', 'Pasta'] as const).map((tab, idx) => {
                const active = !showMixPanel && audioPanel === idx;
                return (
                  <button
                    key={tab}
                    type="button"
                    onClick={() => {
                      setShowMixPanel(false);
                      setAudioPanel(idx as 0 | 1 | 2);
                    }}
                    style={
                      active
                        ? {
                            backgroundColor: theme.accent,
                            color: accentFg,
                            borderRadius: Math.max(4, r - 3),
                          }
                        : {
                            backgroundColor: theme.elevated,
                            color: theme.muted,
                            border: `1px solid ${themeHairline(theme)}`,
                            borderRadius: Math.max(4, r - 3),
                          }
                    }
                    className="px-2 py-1 text-[10px] font-semibold cursor-pointer"
                  >
                    {tr(tab, language)}
                  </button>
                );
              })}
              <button
                type="button"
                onClick={() => setShowMixPanel((v) => !v)}
                style={
                  showMixPanel
                    ? {
                        backgroundColor: theme.accent,
                        color: accentFg,
                        borderRadius: Math.max(4, r - 3),
                      }
                    : {
                        backgroundColor: theme.elevated,
                        color: theme.muted,
                        border: `1px solid ${themeHairline(theme)}`,
                        borderRadius: Math.max(4, r - 3),
                      }
                }
                className="px-2 py-1 text-[10px] font-semibold cursor-pointer inline-flex items-center gap-1"
                title="Sugestões Deezer / Last.fm"
              >
                <Sparkles size={10} />
                Sugestões
              </button>
            </div>
          </div>

          {/* Center Panel: Suggestions OR Synced 3-Line Lyrics OR Compact Queue/Folder */}
          {showMixPanel ? (
            <div
              style={{
                borderTop: `1px solid ${themeHairline(theme)}`,
                borderBottom: `1px solid ${themeHairline(theme)}`,
              }}
              className="py-2 flex-1 min-h-0 flex flex-col gap-1.5"
            >
              <div className="flex items-center justify-between gap-2 px-1 shrink-0">
                <span className="text-[11px] font-bold" style={{ color: theme.accent }}>
                  {activeTrack?.artist ? 'Recomendadas para você' : 'Descubra músicas'}
                  {mixSource === 'cache' ? ' · Cache' : ''}
                </span>
                <button
                  type="button"
                  onClick={() => void loadMix(true)}
                  disabled={mixLoading}
                  className="inline-flex items-center gap-1 px-2 py-0.5 rounded text-[10px] font-semibold cursor-pointer disabled:opacity-50"
                  style={{
                    backgroundColor: theme.elevated,
                    color: theme.text,
                    border: `1px solid ${themeHairline(theme)}`,
                  }}
                >
                  <RefreshCw size={10} className={mixLoading ? 'animate-spin' : ''} />
                  Atualizar
                </button>
              </div>
              <div className="flex-1 min-h-0 overflow-y-auto kp-scroll space-y-1">
                {mixLoading ? (
                  <div className="py-6 text-center text-xs" style={{ color: theme.muted }}>
                    Procurando sugestões...
                  </div>
                ) : mixError ? (
                  <div className="py-6 text-center text-xs" style={{ color: theme.muted }}>
                    {mixError}
                  </div>
                ) : (
                  mixItems.map((pick, idx) => (
                    <button
                      key={`${pick.title}-${pick.subtitle}-${idx}`}
                      type="button"
                      onClick={() => {
                        if (onSearchYouTubeMusic) {
                          onSearchYouTubeMusic(`${pick.title} ${pick.subtitle}`.trim());
                        }
                      }}
                      className="w-full px-2.5 py-1.5 flex items-center justify-between gap-2 text-left text-[12px] cursor-pointer rounded-lg"
                      style={{
                        backgroundColor: theme.panel,
                        border: `1px solid ${themeHairline(theme)}`,
                        color: theme.text,
                      }}
                      title="Buscar no YouTube Music"
                    >
                      <span className="min-w-0 flex-1">
                        <span className="block truncate font-semibold">{pick.title}</span>
                        <span className="block truncate text-[10.5px]" style={{ color: theme.muted }}>
                          {pick.subtitle}
                        </span>
                      </span>
                      <span
                        className="text-[9.5px] font-bold px-1.5 py-0.5 rounded shrink-0"
                        style={{ backgroundColor: rgbToRgba(theme.accent, 0.16), color: theme.accent }}
                      >
                        {pick.badge}
                      </span>
                    </button>
                  ))
                )}
              </div>
            </div>
          ) : audioPanel === 0 ? (
            <div
              style={{
                borderTop: `1px solid ${themeHairline(theme)}`,
                borderBottom: `1px solid ${themeHairline(theme)}`,
              }}
              className="py-3 flex-1 flex flex-col justify-center gap-1.5 min-h-[76px]"
            >
              <div style={{ color: theme.muted }} className="text-[12px] truncate min-h-[16px]">
                {prevLyric}
              </div>
              <div style={{ color: theme.text }} className="text-[17px] font-bold leading-snug line-clamp-2">
                {curLyric}
              </div>
              <div style={{ color: theme.muted }} className="text-[12px] truncate min-h-[16px]">
                {nextLyric}
              </div>
            </div>
          ) : (
            <div
              style={{
                borderTop: `1px solid ${themeHairline(theme)}`,
                borderBottom: `1px solid ${themeHairline(theme)}`,
              }}
              className="py-2 flex-1 min-h-0 overflow-y-auto kp-scroll space-y-1"
            >
              {audioTracks.map((t, idx) => {
                const cur = activeTrack?.id === t.id;
                const focused = idx === queueCursor;
                return (
                  <button
                    key={t.id}
                    type="button"
                    onMouseEnter={() => setQueueCursor(idx)}
                    onClick={() => onPlayTrack(t)}
                    style={
                      cur || focused
                        ? {
                            backgroundColor: cur ? theme.accent : theme.elevated,
                            color: cur ? accentFg : theme.text,
                            borderRadius: Math.max(4, r - 3),
                          }
                        : { color: theme.text, borderRadius: Math.max(4, r - 3) }
                    }
                    className="w-full px-2.5 py-1.5 flex items-center justify-between gap-2 text-left text-[12px] cursor-pointer"
                  >
                    <span className="truncate font-medium">
                      {String(idx + 1).padStart(2, '0')} · {t.title}
                    </span>
                    <span
                      style={{ color: cur ? rgbToRgba(accentFg, 0.8) : theme.muted }}
                      className="text-[10px] font-mono shrink-0"
                    >
                      {t.format}
                    </span>
                  </button>
                );
              })}
            </div>
          )}

          {youtubeNotice && (
            <div
              className="shrink-0 rounded-lg px-3 py-2 flex flex-wrap items-center justify-between gap-2 text-[11.5px]"
              style={{
                backgroundColor: rgbToRgba(theme.accent, 0.14),
                border: `1px solid ${rgbToRgba(theme.accent, 0.45)}`,
                color: theme.text,
              }}
            >
              <span className="font-semibold min-w-0 flex-1">{youtubeNotice.message}</span>
              <div className="flex items-center gap-1.5 shrink-0">
                {youtubeNotice.kind === 'blocked' && youtubeNotice.onPlay && (
                  <button
                    type="button"
                    onClick={youtubeNotice.onPlay}
                    className="px-2.5 py-1 rounded text-[11px] font-bold cursor-pointer"
                    style={{ backgroundColor: theme.accent, color: accentFg }}
                  >
                    {tr('Tocar', language)}
                  </button>
                )}
                <button
                  type="button"
                  onClick={youtubeNotice.onRetry}
                  className="px-2.5 py-1 rounded text-[11px] font-bold cursor-pointer"
                  style={{
                    backgroundColor: theme.elevated,
                    color: theme.text,
                    border: `1px solid ${themeHairline(theme)}`,
                  }}
                >
                  {tr('Tentar novamente', language)}
                </button>
                <a
                  href={`https://www.youtube.com/watch?v=${youtubeNotice.videoId}`}
                  target="_blank"
                  rel="noopener noreferrer"
                  className="px-2.5 py-1 rounded text-[11px] font-bold cursor-pointer"
                  style={{
                    backgroundColor: theme.elevated,
                    color: theme.text,
                    border: `1px solid ${themeHairline(theme)}`,
                  }}
                >
                  YouTube ↗
                </a>
              </div>
            </div>
          )}

          {/* Progress Bar + Transport Row */}
          <div className="space-y-2.5 shrink-0">
            <div className="space-y-1">
              <input type="range" min={0} max={100} step={0.1} value={progressPct}
                aria-label={tr('Posição da faixa', language)} disabled={durationMs <= 0}
                onChange={(event) => onSeekRatio(Number(event.target.value) / 100)}
                style={{ accentColor: theme.accent }} className="w-full cursor-pointer" />
              <div
                style={{ color: theme.muted }}
                className="flex justify-between text-[10px] font-mono tabular-nums"
              >
                <span>{formatTime(currentMs)}</span>
                <span>{formatTime(durationMs)}</span>
              </div>
            </div>

            <div className="grid grid-rows-[32px_32px] gap-1.5">
              <div className="grid grid-cols-3 gap-1.5 [&>button]:justify-center">
                <button
                  type="button"
                  onClick={() => onStepTrack(-1)}
                  aria-label={tr('Anterior', language)}
                  style={{
                    backgroundColor: theme.elevated,
                    color: theme.text,
                    border: `1px solid ${themeHairline(theme)}`,
                    borderRadius: Math.max(4, r - 3),
                  }}
                  className="px-2.5 py-1.5 text-[11px] font-semibold flex items-center gap-1.5 cursor-pointer"
                >
                  <SkipBack className="w-3.5 h-3.5" />
                </button>
                <button
                  type="button"
                  onClick={onTogglePlayPause}
                  aria-label={tr(isPlayingActive ? 'Pausar' : 'Tocar', language)}
                  style={{
                    backgroundColor: theme.accent,
                    color: accentFg,
                    borderRadius: Math.max(4, r - 3),
                  }}
                  className="px-3.5 py-1.5 text-[11.5px] font-bold flex items-center gap-1.5 cursor-pointer"
                >
                  {isPlayingActive ? <Pause className="w-3.5 h-3.5" /> : <Play className="w-3.5 h-3.5" />}
                </button>
                <button
                  type="button"
                  onClick={() => onStepTrack(1)}
                  aria-label={tr('Próxima', language)}
                  style={{
                    backgroundColor: theme.elevated,
                    color: theme.text,
                    border: `1px solid ${themeHairline(theme)}`,
                    borderRadius: Math.max(4, r - 3),
                  }}
                  className="px-2.5 py-1.5 text-[11px] font-semibold flex items-center gap-1.5 cursor-pointer"
                >
                  <SkipForward className="w-3.5 h-3.5" />
                </button>
              </div>

              <div className="grid grid-cols-5 gap-1.5">
                {[-10, 10].map((seconds) => (
                  <button key={seconds} type="button" disabled={durationMs <= 0}
                    onClick={() => onSeekRatio(Math.max(0, Math.min(1, (currentMs + seconds * 1000) / durationMs)))}
                    className="min-h-8 rounded px-2 text-xs font-bold disabled:opacity-50"
                    style={{ background: theme.elevated, color: theme.text }}>
                    {seconds > 0 ? '+' : '−'}10 s
                  </button>
                ))}
                {quickControls.map(({ label, icon, pressed, activate, disabled }) => (
                  <button key={label} type="button" title={label} aria-label={label} aria-pressed={pressed}
                    disabled={disabled} onClick={activate} className="grid min-h-8 place-items-center rounded disabled:opacity-50"
                    style={{ background: pressed ? theme.accent : theme.elevated, color: pressed ? accentFg : theme.text }}>
                    {icon}
                  </button>
                ))}
              </div>
            </div>
          </div>
        </div>
      </div>

      <RedesignedFooterStrip theme={theme} hints={hints} toast={toast} />
      {artistModalOpen && activeTrack?.artist && (
        <ArtistProfileModal
          theme={theme}
          language={language}
          artistName={activeTrack.artist}
          onClose={() => setArtistModalOpen(false)}
        />
      )}
    </div>
  );
}
