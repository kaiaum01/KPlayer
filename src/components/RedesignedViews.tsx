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
  Tv,
  Wifi,
  Play,
  Pause,
  SkipBack,
  SkipForward,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import type { LanguageCode, MediaTrack, NewsArticle, RadioStation, WeatherData } from '../types';
import { tr } from '../i18n';
import { getWeatherHomeHero } from '../utils/weatherMood';
import { AudioVisualizer, rgbToRgba, themeHairline } from './R36SIcons';

export interface HubAppItem {
  id: string;
  num: string;
  name: string;
  sub: string;
  tag: string;
  heroImg: string;
  icon: 'music' | 'video' | 'radio' | 'podcast' | 'iptv' | 'news' | 'smart' | 'files' | 'weather' | 'wifi' | 'options';
}

export const HOME_HUB_COLUMNS = 5;
export const HOME_HUB_COUNT = 2 * HOME_HUB_COLUMNS;
export const BLADE_COLUMNS = 4;
export const BLADE_PAGE_SIZE = 2 * BLADE_COLUMNS;
export const BLADE_PODCAST_INDEX = 3;
export const BLADE_HUB_COUNT = HOME_HUB_COUNT + 1;

export function getRedesignedHubApps(language: LanguageCode, weatherTemp?: number | null): HubAppItem[] {
  return [
    {
      id: 'music',
      num: '01',
      name: tr('Músicas', language),
      sub: `FLAC · MP3 · ${tr('Letras', language)}`,
      tag: tr('Biblioteca de áudio', language),
      heroImg: '/assets/previews/album_midnight.jpg',
      icon: 'music',
    },
    {
      id: 'video',
      num: '02',
      name: tr('Vídeos', language),
      sub: `MP4 · MKV · ${tr('Legenda', language)}`,
      tag: tr('Cinema local', language),
      heroImg: '/assets/previews/cinema_still.jpg',
      icon: 'video',
    },
    {
      id: 'radio',
      num: '03',
      name: tr('Rádio Online', language),
      sub: tr('Estações ao vivo', language),
      tag: 'Radio Browser',
      heroImg: '/assets/previews/radio_dial.jpg',
      icon: 'radio',
    },
    {
      id: 'iptv',
      num: '04',
      name: 'IPTV',
      sub: tr('Idiomas · Brasil Saimo', language),
      tag: tr('TV ao vivo & VOD', language),
      heroImg: '/assets/previews/cinema_still.jpg',
      icon: 'iptv',
    },
    {
      id: 'news',
      num: '05',
      name: tr('Notícias', language),
      sub: tr('Manchetes & Placar', language),
      tag: tr('Ao vivo · Região', language),
      heroImg: '/assets/previews/radio_dial.jpg',
      icon: 'news',
    },
    {
      id: 'smart',
      num: '06',
      name: tr('Casa Smart', language),
      sub: tr('Tuya · Luzes & Tomadas', language),
      tag: 'Smart Life IoT',
      heroImg: '/assets/previews/album_midnight.jpg',
      icon: 'smart',
    },
    {
      id: 'files',
      num: '07',
      name: tr('Arquivos', language),
      sub: tr('Raiz · Editor · 7-Zip', language),
      tag: tr('Gerenciador', language),
      heroImg: '/assets/previews/cinema_still.jpg',
      icon: 'files',
    },
    {
      id: 'weather',
      num: '08',
      name: tr('Clima', language),
      sub: weatherTemp != null ? `${Math.round(weatherTemp)}°C` : 'Open-Meteo',
      tag: tr('Clima', language),
      heroImg: '/assets/previews/radio_dial.jpg',
      icon: 'weather',
    },
    {
      id: 'wifi',
      num: '09',
      name: tr('Transferência Wi-Fi', language),
      sub: tr('Arquivos', language),
      tag: 'Wi-Fi',
      heroImg: '/assets/previews/radio_dial.jpg',
      icon: 'wifi',
    },
    {
      id: 'options',
      num: '10',
      name: tr('Opções', language),
      sub: tr('Temas · Áudio · Sistema', language),
      tag: tr('Opções', language),
      heroImg: '/assets/previews/album_midnight.jpg',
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
  hints,
  toast,
}: {
  theme: KpTheme;
  hints: Array<{ k: string; l: string }>;
  toast?: string | null;
}) {
  const isCinema = theme.uiStyle === 'cinema';
  return (
    <div
      style={{
        height: 32,
        backgroundColor: isCinema ? rgbToRgba(theme.panel, 0.72) : theme.panel,
        borderTop: `1px solid ${themeHairline(theme)}`,
        ...(isCinema ? { backdropFilter: 'blur(14px)' } : {}),
      }}
      className="w-full px-3.5 flex items-center justify-between gap-2 shrink-0 relative z-20"
    >
      {toast ? (
        <div style={{ color: theme.accent }} className="text-[11px] font-semibold truncate">
          {toast}
        </div>
      ) : (
        <div className="flex items-center gap-3 overflow-hidden">
          {hints.map((h) => (
            <span key={h.k} className="flex items-center gap-1.5 text-[10.5px] shrink-0">
              <span
                style={{
                  backgroundColor: isCinema ? rgbToRgba(theme.elevated, 0.9) : theme.elevated,
                  color: theme.text,
                  border: `1px solid ${themeHairline(theme)}`,
                  borderRadius: 4,
                }}
                className="px-1.5 py-[1px] font-mono text-[9.5px] font-semibold"
              >
                {h.k}
              </span>
              <span style={{ color: theme.muted }}>{h.l}</span>
            </span>
          ))}
        </div>
      )}
      <span
        style={{ color: theme.muted }}
        className="text-[10.5px] font-mono shrink-0 hidden @min-[480px]:inline"
      >
        R36S · {theme.name}
      </span>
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
  onOpenPoster: (section: 'news' | 'weather') => void;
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
      tag: 'Podcasts', heroImg: '/assets/previews/radio_dial.jpg', icon: 'podcast',
    });
    apps.forEach((app, index) => { app.num = String(index + 1).padStart(2, '0'); });
  }
  const safeFocus = ((dashFocus % apps.length) + apps.length) % apps.length;
  const focusedApp = apps[safeFocus] ?? apps[0];
  const pageSize = blade ? BLADE_PAGE_SIZE : apps.length;
  const page = Math.floor(safeFocus / pageSize);
  const pageCount = Math.ceil(apps.length / pageSize);
  const swipeStart = React.useRef<{ x: number; y: number } | null>(null);
  const wheelChangedAt = React.useRef(0);
  const [online, setOnline] = React.useState(() => navigator.onLine);
  const [headlines, setHeadlines] = React.useState<NewsArticle[]>([]);
  const [posterStep, setPosterStep] = React.useState(0);
  React.useEffect(() => {
    if (!blade) return;
    const sync = () => {
      setOnline(navigator.onLine);
      setPosterStep(0);
    };
    window.addEventListener('online', sync);
    window.addEventListener('offline', sync);
    const timer = window.setInterval(() => setPosterStep((step) => step + 1), 8000);
    return () => {
      window.removeEventListener('online', sync);
      window.removeEventListener('offline', sync);
      window.clearInterval(timer);
    };
  }, [blade]);
  React.useEffect(() => {
    if (!blade || !online) return;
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
  }, [blade, online]);
  const changePage = (direction: number) => {
    const nextPage = Math.max(0, Math.min(page + direction, pageCount - 1));
    if (nextPage !== page) setDashFocus(nextPage * pageSize);
  };
  const r = styleRadius(theme);
  const accentFg = theme.accentFg ?? theme.bg;
  const isPlayingActive = isPlaying && !isPaused;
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
  const heroArt =
    focusedApp.id === 'music' && activeTrack?.coverUrl
      ? activeTrack.coverUrl
      : focusedApp.heroImg;
  const weatherCopy = getWeatherHomeHero(weatherData, weatherMoodSeed);
  const hour = new Date().getHours();
  const greeting = tr(hour < 12 ? 'Bom dia' : hour < 18 ? 'Boa tarde' : 'Boa noite', language);
  const poster = [{
    tag: weatherCopy ? `${weatherCopy.headline} · ${weatherCopy.accentSuffix}` : 'K Player',
    title: greeting,
    sub: weatherCopy?.subtitle ?? `${tr('Seu som.', language)} ${tr('Sua tela.', language)}`,
    image: nowCover,
    section: 'weather' as const,
  }];
  const weatherSlide = weatherCopy && {
    tag: tr('Clima', language), title: `${weatherCopy.headline} · ${weatherCopy.accentSuffix}`,
    sub: weatherCopy.subtitle, image: nowCover, section: 'weather' as const,
  };
  const newsSlides = (online ? headlines : []).map((article) => ({
    tag: tr('Notícias', language), title: article.title, sub: article.source,
    image: article.imageUrl || '/assets/previews/radio_dial.jpg', section: 'news' as const,
  }));
  const slides = [...poster, ...newsSlides.slice(0, 1), ...(online && weatherSlide ? [weatherSlide] : []), ...newsSlides.slice(1)];
  const currentPoster = slides[posterStep % slides.length];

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
            <button
              type="button"
              onClick={() => onOpenHubItem(safeFocus)}
              style={{
                borderRadius: r,
                border: `1px solid ${themeHairline(theme)}`,
              }}
              className="relative flex-1 min-h-[140px] overflow-hidden text-left cursor-pointer group"
            >
              <img
                src={heroArt}
                alt=""
                className="absolute inset-0 w-full h-full object-cover opacity-80 group-hover:scale-[1.02] transition-transform duration-300"
              />
              <div
                className="absolute inset-0"
                style={{
                  background:
                    'linear-gradient(180deg, rgba(0,0,0,0.08) 0%, rgba(0,0,0,0.78) 100%)',
                }}
              />
              <div className="relative z-10 h-full p-3.5 flex flex-col justify-end">
                <div
                  style={{ color: theme.accent }}
                  className="text-[10px] font-mono font-bold uppercase tracking-widest"
                >
                  {tr('Canal', language)} {focusedApp.num} · {focusedApp.tag}
                </div>
                <div className="text-[20px] font-bold tracking-tight text-white leading-tight mt-0.5 truncate">
                  {focusedApp.name}
                </div>
                <div className="text-[11px] text-white/75 mt-1 truncate">
                  {tr('Pressione B para abrir', language)} · {focusedApp.sub}
                </div>
              </div>
            </button>

            {/* Hi-Fi VU-Meter & Now Playing Box */}
            <button
              type="button"
              onClick={onOpenNowPlaying}
              style={surfaceStyle(theme)}
              className="p-3 flex flex-col gap-2 text-left cursor-pointer shrink-0 hover:brightness-105 transition-all"
            >
              <div className="flex items-center justify-between gap-2">
                <div className="min-w-0">
                  <div style={{ color: theme.text }} className="text-[12px] font-bold truncate">
                    {nowTitle}
                  </div>
                  <div style={{ color: theme.muted }} className="text-[10px] font-mono truncate">
                    {activeTrack?.format ?? 'AUDIO'} · {nowSub}
                  </div>
                </div>
                <span
                  style={{ color: isPlayingActive ? theme.accent : theme.muted }}
                  className="text-[10px] font-mono font-bold uppercase tracking-wider shrink-0"
                >
                  {isPlayingActive
                    ? `${tr('TOCANDO', language)} · ${formatTime(currentMs)}`
                    : isPaused
                    ? tr('PAUSADO', language)
                    : tr('DECK PRONTO', language)}
                </span>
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
            </button>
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
          {/* Spotlight Hero Card */}
          <button
            type="button"
            onClick={() => blade ? onOpenPoster(currentPoster.section) : onOpenHubItem(safeFocus)}
            style={{
              borderRadius: r,
              border: `1px solid ${themeHairline(theme)}`,
              minHeight: blade ? 0 : 118,
            }}
            className="relative overflow-hidden text-left cursor-pointer group"
          >
            <img
              src={blade ? currentPoster.image : heroArt}
              alt=""
              className="absolute inset-0 w-full h-full object-cover opacity-85 group-hover:scale-[1.02] transition-transform duration-300"
            />
            <div
              className="absolute inset-0"
              style={{
                background:
                  'linear-gradient(180deg, rgba(0,0,0,0.12) 0%, rgba(0,0,0,0.82) 100%)',
              }}
            />
            <div className={`relative z-10 h-full flex flex-col justify-end ${blade ? 'p-2.5' : 'p-3.5'}`}>
              <div
                style={{ color: theme.accent }}
                className="text-[10px] font-bold uppercase tracking-widest"
              >
                {blade ? currentPoster.tag : `${tr('Selecionado', language)} · ${focusedApp.tag}`}
              </div>
              <div className="text-[17px] @min-[560px]:text-[21px] font-bold tracking-tight text-white leading-tight mt-0.5 line-clamp-2">
                {blade ? currentPoster.title : focusedApp.name}
              </div>
              <div className={`text-[11px] text-white/75 mt-1 ${blade ? 'line-clamp-2' : 'truncate'}`}>
                {blade ? currentPoster.sub : `${tr('Pressione B para abrir', language)} · ${focusedApp.sub}`}
              </div>
            </div>
          </button>

          {blade && miniVideo ? (
            <div style={surfaceStyle(theme)} className="min-h-0 flex flex-col p-2 gap-1">
              <button type="button" aria-label={tr('Abrir vídeo', language)} onClick={onOpenNowPlaying}
                className="min-h-0 flex-1 rounded bg-black/70" />
              <div className="h-5 shrink-0 flex items-center gap-1.5" style={{ color: theme.text }}>
                <button type="button" onClick={onToggleMiniPlayback} className="shrink-0" aria-label={tr(isPaused ? 'Tocar' : 'Pausar', language)}>
                  {isPaused ? <Play size={14} /> : <Pause size={14} />}
                </button>
                <span title={miniVideo.title} className="min-w-0 flex-1 truncate text-[10px] font-bold">{miniVideo.label} · {miniVideo.title}</span>
                <button type="button" onClick={onOpenNowPlaying} aria-label={tr('Ampliar', language)} className="shrink-0"><Maximize2 size={13} /></button>
              </div>
            </div>
          ) : (
          <div style={surfaceStyle(theme)} className={`min-h-0 overflow-hidden flex flex-col justify-between ${blade ? 'gap-1 p-2' : 'gap-2 p-3'}`}>
            <button type="button" onClick={onOpenNowPlaying} className="text-left w-full min-w-0 cursor-pointer">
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
                <div
                  style={{ color: isPlayingActive ? theme.accent : theme.muted }}
                  className="text-[9.5px] font-bold uppercase tracking-wider"
                >
                  {isPlayingActive ? tr('TOCANDO', language) : isPaused ? tr('PAUSADO', language) : tr('PLAYER', language)}
                </div>
                <div style={{ color: theme.text }} className="text-[12.5px] font-bold truncate leading-tight mt-0.5">
                  {nowTitle}
                </div>
                <div style={{ color: theme.muted }} className="text-[10.5px] truncate">
                  {nowSub}
                </div>
              </div>
            </div>
            </button>

            <div className="flex items-center gap-2">
              {blade && <button type="button" onClick={onToggleMiniPlayback} className="shrink-0 p-1" style={{ color: theme.accent }}
                aria-label={tr(isPlayingActive ? 'Pausar' : 'Tocar', language)}>
                {isPlayingActive ? <Pause size={16} /> : <Play size={16} />}
              </button>}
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
  onPlayTrack,
  toast,
}: RedesignedMusicProps) {
  const r = styleRadius(theme);
  const accentFg = theme.accentFg ?? theme.bg;
  const isPlayingActive = isPlaying && !isPaused;
  const trackIdx = activeTrack ? Math.max(0, audioTracks.findIndex((t) => t.id === activeTrack.id)) : 0;
  const progressPct = durationMs > 0 ? Math.min(100, Math.max(0, (currentMs / durationMs) * 100)) : 0;
  const coverSrc = activeTrack?.coverUrl || '/assets/previews/album_midnight.jpg';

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
      <div className="flex-1 min-h-0 p-4 grid grid-cols-1 @min-[540px]:grid-cols-[216px_1fr] gap-4 items-center overflow-hidden w-full max-w-[960px] mx-auto">
        {/* Left Artwork Column */}
        <div className="flex flex-row @min-[540px]:flex-col items-center gap-3 @min-[540px]:gap-2.5">
          <div
            style={{
              borderRadius: r,
              border: `1px solid ${themeHairline(theme)}`,
            }}
            className="w-[88px] h-[88px] @min-[540px]:w-[216px] @min-[540px]:h-[216px] overflow-hidden shrink-0"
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
            className="w-full flex flex-col @min-[540px]:flex-row @min-[540px]:justify-between text-[10.5px] font-mono tabular-nums gap-0.5"
          >
            <span>
              {tr('Faixa', language)} {audioTracks.length ? trackIdx + 1 : 0}/{audioTracks.length}
            </span>
            <span>Vol {volume}%</span>
          </div>
        </div>

        {/* Right Info + Lyrics/Queue + Transport Column */}
        <div className="flex flex-col justify-between gap-3 h-full min-h-0 py-1">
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
                className="text-[19px] @min-[620px]:text-[22px] font-bold tracking-tight leading-tight mt-0.5 truncate"
              >
                {activeTrack?.title ?? tr('Pronto para dar o play', language)}
              </div>
              <div style={{ color: theme.muted }} className="text-[12px] truncate mt-0.5">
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
              <div style={{ color: theme.text }} className="text-[14.5px] font-semibold leading-snug line-clamp-2">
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
              <div
                style={{ backgroundColor: theme.elevated }}
                className="w-full h-[5px] rounded-full cursor-pointer overflow-hidden"
                onClick={(e) => {
                  const rect = e.currentTarget.getBoundingClientRect();
                  const ratio = Math.max(0, Math.min(1, (e.clientX - rect.left) / rect.width));
                  onSeekRatio(ratio);
                }}
              >
                <div
                  style={{ width: `${progressPct}%`, backgroundColor: theme.accent }}
                  className="h-full rounded-full"
                />
              </div>
              <div
                style={{ color: theme.muted }}
                className="flex justify-between text-[10px] font-mono tabular-nums"
              >
                <span>{formatTime(currentMs)}</span>
                <span>{formatTime(durationMs)}</span>
              </div>
            </div>

            <div className="flex items-center justify-between gap-2">
              <div className="flex items-center gap-2">
                <button
                  type="button"
                  onClick={() => onStepTrack(-1)}
                  style={{
                    backgroundColor: theme.elevated,
                    color: theme.text,
                    border: `1px solid ${themeHairline(theme)}`,
                    borderRadius: Math.max(4, r - 3),
                  }}
                  className="px-2.5 py-1.5 text-[11px] font-semibold flex items-center gap-1.5 cursor-pointer"
                >
                  <SkipBack className="w-3.5 h-3.5" />
                  <span className="hidden @min-[420px]:inline">{tr('Anterior', language)}</span>
                </button>
                <button
                  type="button"
                  onClick={onTogglePlayPause}
                  style={{
                    backgroundColor: theme.accent,
                    color: accentFg,
                    borderRadius: Math.max(4, r - 3),
                  }}
                  className="px-3.5 py-1.5 text-[11.5px] font-bold flex items-center gap-1.5 cursor-pointer"
                >
                  {isPlayingActive ? <Pause className="w-3.5 h-3.5" /> : <Play className="w-3.5 h-3.5" />}
                  <span>{isPlayingActive ? tr('Pausar', language) : tr('Tocar', language)}</span>
                </button>
                <button
                  type="button"
                  onClick={() => onStepTrack(1)}
                  style={{
                    backgroundColor: theme.elevated,
                    color: theme.text,
                    border: `1px solid ${themeHairline(theme)}`,
                    borderRadius: Math.max(4, r - 3),
                  }}
                  className="px-2.5 py-1.5 text-[11px] font-semibold flex items-center gap-1.5 cursor-pointer"
                >
                  <span className="hidden @min-[420px]:inline">{tr('Próxima', language)}</span>
                  <SkipForward className="w-3.5 h-3.5" />
                </button>
              </div>

              <AudioVisualizer
                theme={theme}
                bars={10}
                active={isPlayingActive}
                width={58}
                height={18}
              />
            </div>
          </div>
        </div>
      </div>

      <RedesignedFooterStrip theme={theme} hints={hints} toast={toast} />
    </div>
  );
}
