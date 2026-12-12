import React from 'react';
import {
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
  Wifi,
  Play,
  Pause,
  SkipBack,
  SkipForward,
  Heart,
  Repeat,
  Repeat1,
  Shuffle,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import type { LanguageCode, MediaTrack, NewsArticle, RadioStation, RepeatMode, WeatherData } from '../types';
import { tr } from '../i18n';
import { getWeatherHomeHero } from '../utils/weatherMood';
import { AudioVisualizer, rgbToRgba, themeHairline } from './R36SIcons';

export interface HubAppItem {
  id: string;
  num: string;
  name: string;
  sub: string;
  icon: 'music' | 'video' | 'radio' | 'podcast' | 'football' | 'youtube' | 'iptv' | 'news' | 'smart' | 'files' | 'weather' | 'wifi' | 'options';
}

export const HOME_HUB_COLUMNS = 5;
export const HOME_HUB_COUNT = 2 * HOME_HUB_COLUMNS;
export const BLADE_COLUMNS = 4;
export const BLADE_PAGE_SIZE = 2 * BLADE_COLUMNS;
export const BLADE_PODCAST_INDEX = 3;
export const BLADE_FOOTBALL_INDEX = HOME_HUB_COUNT + 1;
export const BLADE_HUB_COUNT = BLADE_FOOTBALL_INDEX + 1;
const POSTER_ROTATION_MS = 5 * 60_000;
const POSTER_BACKGROUND = '/assets/previews/cinema_still.jpg';

export function getRedesignedHubApps(language: LanguageCode, weatherTemp?: number | null): HubAppItem[] {
  return [
    {
      id: 'music',
      num: '01',
      name: tr('Músicas', language),
      sub: `FLAC · MP3 · ${tr('Letras', language)}`,
      icon: 'music',
    },
    {
      id: 'video',
      num: '02',
      name: tr('Vídeos', language),
      sub: `MP4 · MKV · ${tr('Legenda', language)}`,
      icon: 'video',
    },
    {
      id: 'radio',
      num: '03',
      name: tr('Rádio Online', language),
      sub: tr('Estações ao vivo', language),
      icon: 'radio',
    },
    {
      id: 'iptv',
      num: '04',
      name: 'IPTV',
      sub: 'Saimo TV · IPTV-Org',
      icon: 'iptv',
    },
    {
      id: 'news',
      num: '05',
      name: tr('Notícias', language),
      sub: tr('Manchetes do dia', language),
      icon: 'news',
    },
    {
      id: 'smart',
      num: '06',
      name: tr('Casa Smart', language),
      sub: tr('Tuya · Luzes & Tomadas', language),
      icon: 'smart',
    },
    {
      id: 'files',
      num: '07',
      name: tr('Arquivos', language),
      sub: tr('Raiz · Editor · 7-Zip', language),
      icon: 'files',
    },
    {
      id: 'weather',
      num: '08',
      name: tr('Clima', language),
      sub: weatherTemp != null ? `${Math.round(weatherTemp)}°C` : 'Open-Meteo',
      icon: 'weather',
    },
    {
      id: 'wifi',
      num: '09',
      name: tr('Transferência Wi-Fi', language),
      sub: tr('Arquivos', language),
      icon: 'wifi',
    },
    {
      id: 'options',
      num: '10',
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
  return <Sliders style={style} strokeWidth={2} />;
}

function styleRadius(theme: KpTheme): number {
  const s = theme.uiStyle ?? 'original';
  if (s === 'hifi') return 6;
  if (s === 'editorial') return 8;
  if (s === 'cinema') return 12;
  return 10;
}

function surfaceStyle(theme: KpTheme): React.CSSProperties {
  const s = theme.uiStyle ?? 'original';
  const r = styleRadius(theme);
  if (s === 'cinema') {
    return {
      backgroundColor: rgbToRgba(theme.panel, 0.78),
      border: `1px solid ${themeHairline(theme)}`,
      borderRadius: r,
      backdropFilter: 'blur(14px)',
    };
  }
  return {
    backgroundColor: theme.panel,
    border: `1px solid ${themeHairline(theme)}`,
    borderRadius: r,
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
  theme: KpTheme;
  language: LanguageCode;
  dashFocus: number;
  setDashFocus: (idx: number) => void;
  onOpenHubItem: (idx: number) => void;
  onOpenNowPlaying: () => void;
  onToggleMiniPlayback: () => void;
  miniVideo: { title: string; label: string } | null;
  onOpenPoster?: (section: 'news' | 'weather') => void;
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
}

export function RedesignedHomeView({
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
}: RedesignedHomeProps) {
  const blade = theme.uiStyle === 'blade';
  const apps = getRedesignedHubApps(language, weatherData?.current.temp ?? null);
  if (blade) {
    apps.splice(BLADE_PODCAST_INDEX, 0, {
      id: 'podcast', num: '', name: 'Podcasts', sub: tr('Episódios', language),
      icon: 'podcast',
    });
    apps.push({ id: 'football', num: '', name: tr('Placar da Bola', language), sub: tr('Jogos ao vivo', language), icon: 'football' });
    apps.forEach((app, index) => { app.num = String(index + 1).padStart(2, '0'); });
  }
  const safeFocus = ((dashFocus % apps.length) + apps.length) % apps.length;
  const pageSize = blade ? BLADE_PAGE_SIZE : apps.length;
  const page = Math.floor(safeFocus / pageSize);
  const pageCount = Math.ceil(apps.length / pageSize);
  const swipeStart = React.useRef<{ x: number; y: number } | null>(null);
  const wheelChangedAt = React.useRef(0);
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
  const r = styleRadius(theme);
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
    : activeRadio
    ? `${activeRadio.country || 'Online'} · ${tr('Ao vivo', language)}`
    : activeTrack
    ? activeTrack.artist || tr('Reprodução local', language)
    : tr('Pronto para dar o play', language);
  const nowCover = activeTrack?.coverUrl || activeRadio?.favicon || '/assets/previews/album_midnight.jpg';
  const weatherCopy = getWeatherHomeHero(weatherData, weatherMoodSeed);
  const hour = new Date().getHours();
  const greeting = tr(hour < 12 ? 'Bom dia' : hour < 18 ? 'Boa tarde' : 'Boa noite', language);
  const welcomeSlide = {
    tag: weatherCopy ? `${weatherCopy.headline} · ${weatherCopy.accentSuffix}` : 'K PLAYER',
    title: greeting,
    sub: weatherCopy?.subtitle ?? `${tr('Seu som.', language)} ${tr('Sua tela.', language)}`,
    image: POSTER_BACKGROUND,
    section: 'weather' as const,
  };
  const promoSlides = [
    {
      tag: 'PODCASTS',
      title: tr('Episódios sob demanda', language),
      sub: tr('Player completo igual ao de música', language),
      image: POSTER_BACKGROUND,
      section: 'promo' as const,
    },
    {
      tag: 'IPTV · SAIMO TV',
      title: tr('Canais ao vivo em primeiro lugar', language),
      sub: tr('Abra o IPTV direto pelo Console Blade', language),
      image: POSTER_BACKGROUND,
      section: 'promo' as const,
    },
    {
      tag: tr('PLACAR DA BOLA', language),
      title: tr('Rodada e placares ao vivo', language),
      sub: tr('Acompanhe os jogos sem sair do player', language),
      image: POSTER_BACKGROUND,
      section: 'promo' as const,
    },
  ];
  const newsSlides = (online ? headlines : []).map((article) => ({
    tag: tr('Notícias', language), title: article.title, sub: article.source,
    image: article.imageUrl || POSTER_BACKGROUND, section: 'news' as const,
  }));
  const slides = [welcomeSlide, ...promoSlides, ...newsSlides];
  const activeSlideIndex = posterStep % slides.length;
  const currentPoster = slides[activeSlideIndex];
  const bannerImage = currentPoster.image;
  const posterBanner = (
    <button
      type="button"
      onClick={() => {
        void onOpenPoster;
        setPosterStep((step) => step + 1);
      }}
      aria-label={tr('Próximo anúncio', language)}
      style={{
        borderRadius: r,
        border: `1px solid ${themeHairline(theme)}`,
        background: `linear-gradient(112deg, ${theme.elevated}, ${theme.bg})`,
      }}
      className={`relative overflow-hidden text-left cursor-pointer transition-all hover:brightness-105 ${theme.uiStyle === 'hifi' ? 'flex-1 min-h-[140px]' : blade ? 'min-h-0' : 'min-h-[118px]'}`}
    >
      <div key={`${currentPoster.section}-${activeSlideIndex}-${currentPoster.title}`} className="absolute inset-0 motion-safe:animate-[kp-banner-slide_360ms_ease-out]">
      {bannerImage && (
        <>
          <img key={bannerImage} src={bannerImage} alt=""
            onError={(event) => { event.currentTarget.hidden = true; }}
            className="absolute inset-0 w-full h-full object-cover opacity-85" />
          <div className="absolute inset-0 bg-gradient-to-b from-black/35 to-black/85" />
        </>
      )}
      <div className="relative z-10 h-full flex flex-col justify-center px-3 py-1.5">
        <div style={{ color: theme.accent }} className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-widest shrink-0">
          {currentPoster.section === 'weather' && <CloudSun size={16} className="shrink-0" aria-hidden="true" />}
          <span className="truncate">{currentPoster.tag}</span>
        </div>
        <div style={{ color: bannerImage ? '#fff' : theme.text }} className="text-[17px] @min-[560px]:text-[21px] font-bold tracking-tight leading-tight mt-0.5 line-clamp-2">
          {currentPoster.title}
        </div>
        <div style={{ color: bannerImage ? 'rgba(255,255,255,0.75)' : theme.muted }} className="text-[11px] mt-1 line-clamp-2 pr-12">{currentPoster.sub}</div>
      </div>
      </div>
      {slides.length > 1 && (
        <div className="absolute bottom-2 right-2.5 z-20 flex items-center gap-1.5 pointer-events-none">
          {slides.map((_, idx) => (
            <span
              key={idx}
              className="rounded-full transition-all"
              style={{
                width: idx === activeSlideIndex ? 14 : 6,
                height: 6,
                backgroundColor: idx === activeSlideIndex ? theme.accent : 'rgba(255,255,255,0.38)',
              }}
            />
          ))}
        </div>
      )}
    </button>
  );

  const hints = [
    { k: 'D-Pad', l: tr('Navegar', language) },
    { k: 'B', l: tr('Abrir', language) },
    { k: 'X', l: tr('Clima', language) },
    { k: 'SELECT', l: tr('Opções', language) },
  ];

  // ==================== HI-FI DECK: SPLIT VERTICAL RAIL + SPOTLIGHT + VU METER ====================
  if (theme.uiStyle === 'hifi') {
    return (
      <div className="flex-1 min-h-0 flex flex-col relative z-10">
        <div className="flex-1 min-h-0 p-3 grid grid-cols-1 @min-[520px]:grid-cols-[205px_1fr] gap-2.5 overflow-hidden">
          {/* Left Vertical App Rail */}
          <div className="flex flex-col gap-1 overflow-y-auto kp-scroll min-h-0">
            {apps.map((app, i) => {
              const active = i === safeFocus;
              return (
                <button
                  key={app.id}
                  type="button"
                  onMouseEnter={() => setDashFocus(i)}
                  onClick={() => onOpenHubItem(i)}
                  style={
                    active
                      ? {
                          backgroundColor: theme.accent,
                          color: accentFg,
                          border: `1px solid ${theme.accent}`,
                          borderRadius: r,
                        }
                      : {
                          ...surfaceStyle(theme),
                          color: theme.text,
                        }
                  }
                  className="px-2.5 py-2 flex items-center justify-between gap-2 text-left cursor-pointer transition-colors shrink-0"
                >
                  <span className="flex items-center gap-2 min-w-0">
                    <HubIcon
                      kind={app.icon}
                      color={active ? accentFg : theme.muted}
                      size={14}
                    />
                    <span className="text-[12px] font-semibold truncate">{app.name}</span>
                  </span>
                  <span
                    style={{ color: active ? rgbToRgba(accentFg, 0.78) : theme.muted }}
                    className="text-[10px] font-mono tabular-nums shrink-0"
                  >
                    {app.num}
                  </span>
                </button>
              );
            })}
          </div>

          {/* Right Deck Column: Spotlight + VU-Meter Box */}
          <div className="flex flex-col gap-2.5 min-h-0">
            {posterBanner}

            {/* Hi-Fi VU-Meter & Now Playing Box */}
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
              style={surfaceStyle(theme)}
              className="p-3 flex flex-col gap-2 text-left shrink-0 cursor-pointer transition-all hover:brightness-105"
            >
              <div className="flex items-center justify-between gap-2">
                <div className="min-w-0 text-left">
                  <div style={{ color: theme.text }} className="text-[12px] font-bold truncate">
                    {nowTitle}
                  </div>
                  <div style={{ color: theme.muted }} className="text-[10px] font-mono truncate">
                    {activeTrack?.format ?? 'AUDIO'} · {nowSub}
                  </div>
                </div>
                <span style={{ color: theme.muted }} className="ml-auto text-[10px] font-mono tabular-nums shrink-0">{formatTime(currentMs)}</span>
                {miniPlaybackButton}
              </div>
              <div className="w-full overflow-hidden">
                <AudioVisualizer
                  theme={theme}
                  bars={28}
                  active={isPlayingActive}
                  width={340}
                  height={22}
                />
              </div>
            </div>
          </div>
        </div>
        <RedesignedFooterStrip theme={theme} hints={hints} toast={toast} />
      </div>
    );
  }

  // ==================== CONSOLE BLADE / EDITORIAL CLARO / CINEMA GLASS ====================
  return (
    <div className="flex-1 min-h-0 flex flex-col relative z-10">
      <div className={`flex-1 min-h-0 p-3 flex flex-col gap-2.5 w-full mx-auto ${blade ? 'overflow-hidden' : 'max-w-[960px] overflow-y-auto kp-scroll'}`}>
        {/* Top Hero Strip: Spotlight Hero (left) + Compact Now Playing Card (right) */}
        <div className={`grid gap-2.5 shrink-0 ${blade ? 'h-[clamp(76px,26cqh,144px)] grid-cols-[minmax(0,1fr)_minmax(108px,34%)]' : 'grid-cols-1 @min-[520px]:grid-cols-[1fr_196px]'}`}>
          {posterBanner}

          {blade && miniVideo ? (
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
            className={`min-h-0 overflow-hidden flex flex-col justify-between cursor-pointer transition-all hover:brightness-105 ${blade ? 'gap-1 p-2' : 'gap-2 p-3'}`}
          >
            <div className="text-left w-full min-w-0">
            <div className="flex items-center gap-2.5 min-w-0">
              <img
                src={nowCover}
                alt=""
                style={{ borderRadius: Math.max(4, r - 3) }}
                className={`${blade ? 'w-8 h-8 @min-[520px]:w-10 @min-[520px]:h-10' : 'w-11 h-11'} object-cover shrink-0`}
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

        <div
          className={blade ? 'w-full flex-1 min-h-0 overflow-hidden touch-pan-x' : 'flex-1 min-h-0 flex'}
          onWheel={blade ? (event) => {
            if (Math.abs(event.deltaY) <= Math.abs(event.deltaX) || event.ctrlKey) return;
            const now = Date.now();
            if (now - wheelChangedAt.current < 450) return;
            wheelChangedAt.current = now;
            changePage(event.deltaY > 0 ? 1 : -1);
          } : undefined}
          onTouchStart={blade ? (event) => {
            const touch = event.touches[0];
            swipeStart.current = { x: touch.clientX, y: touch.clientY };
          } : undefined}
          onTouchCancel={blade ? () => { swipeStart.current = null; } : undefined}
          onTouchEnd={blade ? (event) => {
            const start = swipeStart.current;
            swipeStart.current = null;
            if (!start) return;
            const touch = event.changedTouches[0];
            const dx = touch.clientX - start.x;
            const dy = touch.clientY - start.y;
            if (Math.abs(dy) > 35 && Math.abs(dy) > Math.abs(dx)) changePage(dy < 0 ? 1 : -1);
          } : undefined}
        >
          <div className={`flex w-full transition-transform duration-300 motion-reduce:transition-none ${blade ? 'h-full flex-col' : ''}`}
               style={blade ? { transform: `translateY(${-100 * page}%)` } : undefined}>
          {Array.from({ length: pageCount }, (_, p) => (
            <div key={p} inert={p !== page} className={`grid w-full shrink-0 gap-2 ${blade ? 'h-full grid-cols-4 grid-rows-2' : 'grid-cols-2 @min-[520px]:grid-cols-5'}`}>
          {apps.slice(p * pageSize, (p + 1) * pageSize).map((app, position) => {
            const i = p * pageSize + position;
            const focused = i === safeFocus;
            const fg = focused ? accentFg : theme.text;
            const subFg = focused ? rgbToRgba(accentFg, 0.78) : theme.muted;
            return (
              <button
                key={app.id}
                type="button"
                onMouseEnter={() => setDashFocus(i)}
                onClick={() => onOpenHubItem(i)}
                style={
                  focused
                    ? {
                        backgroundColor: theme.accent,
                        border: `1px solid ${theme.accent}`,
                        borderRadius: r,
                      }
                    : surfaceStyle(theme)
                }
                className={`flex min-w-0 flex-col justify-between text-left cursor-pointer transition-colors ${blade ? 'min-h-0 overflow-hidden p-1.5 @min-[520px]:p-2.5' : 'min-h-[76px] p-2.5'}`}
              >
                <div className="flex items-center justify-between w-full">
                  <HubIcon
                    kind={app.icon}
                    color={focused ? accentFg : theme.accent}
                    size={blade ? 22 : 17}
                  />
                  <span
                    style={{ color: subFg }}
                    className="text-[9.5px] font-mono tabular-nums"
                  >
                    {app.num}
                  </span>
                </div>
                <div className="mt-1 min-w-0">
                  <div style={{ color: fg }} className="text-[12.5px] font-bold leading-tight line-clamp-2">
                    {app.name}
                  </div>
                  <div style={{ color: subFg }} className="text-[10px] truncate mt-0.5">
                    {app.sub}
                  </div>
                </div>
              </button>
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
  toast,
}: RedesignedMusicProps) {
  const r = styleRadius(theme);
  const accentFg = theme.accentFg ?? theme.bg;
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
              <div style={{ color: theme.muted }} className="text-[15px] font-bold truncate mt-0.5">
                {activeTrack?.artist ?? tr('Artista não informado', language)}
              </div>
            </div>

            <div className="flex items-center gap-1 shrink-0">
              {(['Letras', 'Fila', 'Pasta'] as const).map((tab, idx) => {
                const active = audioPanel === idx;
                return (
                  <button
                    key={tab}
                    type="button"
                    onClick={() => setAudioPanel(idx as 0 | 1 | 2)}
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
            </div>
          </div>

          {/* Center Panel: Synced 3-Line Lyrics OR Compact Queue/Folder */}
          {audioPanel === 0 ? (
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
    </div>
  );
}
