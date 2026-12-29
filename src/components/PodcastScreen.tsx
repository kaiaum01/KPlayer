import { forwardRef, useEffect, useImperativeHandle, useRef, useState } from 'react';
import { ArrowLeft, Mic, Pause, Play, RefreshCw, RotateCcw, RotateCw, SkipBack, SkipForward } from 'lucide-react';
import { HeaderBar } from './HeaderBar';
import {
  AudioVisualizer,
  FooterBar,
  ModernBackdrop,
  PlayDisc,
  modernPanelStyle,
  rgbToRgba,
  themeHairline,
} from './R36SIcons';
import podcastCatalog from '../../ports/kplayer/podcast_catalog.json';
import { historyEpisodes, mergeEpisodes } from '../podcastSync';
import { tr } from '../i18n';
import { formatTime } from '../utils/media';
import type { KpTheme } from '../themes';
import type { LanguageCode, PodcastResult } from '../types';
import type { R36SButton } from './R36SControls';

export interface PodcastScreenHandle {
  handleButton: (button: R36SButton) => void;
  openPlayer: () => void;
}

interface Props {
  theme: KpTheme;
  language: LanguageCode;
  locationLabel: string;
  toast?: string | null;
  onBack: () => void;
  onPlay: (episode: PodcastResult, showTitle: string) => void;
  activeEpisode: {
    id: string;
    title: string;
    show?: string;
    artist?: string;
    artwork?: string;
    url?: string;
    paused: boolean;
  } | null;
  currentMs?: number;
  durationMs?: number;
  onSeekDelta?: (deltaSec: number) => void;
  onSeekTo?: (ms: number) => void;
  onTogglePlayback: () => void;
}

interface ActivePlayerContext {
  show: PodcastResult;
  episode: PodcastResult;
  episodes: PodcastResult[];
  index: number;
}

export const PodcastScreen = forwardRef<PodcastScreenHandle, Props>(function PodcastScreen(
  {
    theme,
    language,
    locationLabel,
    toast,
    onBack,
    onPlay,
    activeEpisode,
    currentMs = 0,
    durationMs = 0,
    onSeekDelta,
    onSeekTo,
    onTogglePlayback,
  },
  ref,
) {
  const [query, setQuery] = useState('');
  const [term, setTerm] = useState('');
  const [show, setShow] = useState<PodcastResult | null>(null);
  const [results, setResults] = useState<PodcastResult[]>([]);
  const [selection, setSelection] = useState(0);
  const [reloadTick, setReloadTick] = useState(0);
  const [status, setStatus] = useState<'idle' | 'loading' | 'ready' | 'error'>('idle');
  const [playerOpen, setPlayerOpen] = useState(false);
  const [playerCtx, setPlayerCtx] = useState<ActivePlayerContext | null>(null);
  const searchRef = useRef<HTMLInputElement>(null);
  const importRef = useRef<HTMLInputElement>(null);
  const [syncNote, setSyncNote] = useState('');
  const openHistory = () => {
    setTerm('');
    setShow({ id: 'r36s-history', title: 'Continuar ouvindo', artist: 'KPlayer' });
  };
  const listRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    setSelection(0);
    if (show?.id === 'r36s-history') {
      setResults(historyEpisodes().map(ep => ({
        id: 'history-' + ep.url, title: ep.title, artist: 'KPlayer', url: ep.url,
        description: ep.ms < 0 ? 'Concluído' : 'Retomar em ' + Math.floor(ep.ms / 60000) + ' min',
      })));
      setStatus('ready');
      return;
    }
    if (!show && !term) {
      setResults(podcastCatalog);
      setStatus('ready');
      return;
    }
    const controller = new AbortController();
    const params = new URLSearchParams(show ? { id: show.id } : { q: term });
    setResults([]);
    setStatus('loading');
    void (async () => {
      try {
        const response = await fetch(`/api/podcasts?${params}`, { signal: controller.signal });
        if (!response.ok) throw new Error('podcasts_unavailable');
        const data = await response.json() as { results: PodcastResult[] };
        if (controller.signal.aborted) return;
        setResults(Array.isArray(data.results) ? data.results : []);
        setStatus('ready');
      } catch {
        if (!controller.signal.aborted) setStatus('error');
      }
    })();
    return () => controller.abort();
  }, [show, term, reloadTick]);

  const startEpisode = (item: PodcastResult, index: number, targetShow: PodcastResult, epList: PodcastResult[]) => {
    if (!item.url) return;
    setPlayerCtx({ show: targetShow, episode: item, episodes: epList, index });
    setPlayerOpen(true);
    if (activeEpisode && activeEpisode.id === `podcast-${item.id}`) {
      if (activeEpisode.paused) onTogglePlayback();
      return;
    }
    onPlay(item, targetShow.title);
  };

  const open = (item: PodcastResult, index = selection) => {
    if (!show) {
      setShow(item);
      return;
    }
    startEpisode(item, index, show, results);
  };

  const stepEpisode = (delta: number) => {
    if (!playerCtx || playerCtx.episodes.length === 0) return;
    const len = playerCtx.episodes.length;
    const nextIdx = (playerCtx.index + delta + len) % len;
    const nextEp = playerCtx.episodes[nextIdx];
    if (!nextEp?.url) return;
    setSelection(nextIdx);
    setPlayerCtx({ ...playerCtx, episode: nextEp, index: nextIdx });
    onPlay(nextEp, playerCtx.show.title);
  };

  const back = () => {
    if (playerOpen) {
      setPlayerOpen(false);
    } else if (show) {
      setShow(null);
    } else if (term) {
      setTerm('');
      setQuery('');
    } else {
      onBack();
    }
  };

  const featured = show ?? results[selection];
  const isPlayingCurrent = Boolean(
    playerCtx && activeEpisode && activeEpisode.id === `podcast-${playerCtx.episode.id}`,
  );
  const active = Boolean(activeEpisode && !activeEpisode.paused);
  const selected = results[selection];
  const progressPct = durationMs > 0 ? Math.min(100, (currentMs / durationMs) * 100) : 0;

  const openActiveEpisodePlayer = () => {
    if (playerCtx) {
      setPlayerOpen(true);
      return;
    }
    if (!activeEpisode) return;
    const rawId = activeEpisode.id.replace(/^podcast-/, '');
    const matchedShow =
      podcastCatalog.find(
        (entry) =>
          (activeEpisode.show && entry.title.toLowerCase() === activeEpisode.show.toLowerCase()) ||
          (activeEpisode.artist && entry.artist.toLowerCase() === activeEpisode.artist.toLowerCase()),
      ) ?? podcastCatalog[0];
    const fallbackShow: PodcastResult = matchedShow ?? {
      id: 'podcast-active',
      title: activeEpisode.show || 'Podcasts',
      artist: activeEpisode.artist || 'Podcast',
      description: '',
      artwork: activeEpisode.artwork || '',
    };
    const fallbackEpisode: PodcastResult = {
      id: rawId,
      title: activeEpisode.title,
      artist: activeEpisode.artist || fallbackShow.artist,
      description: fallbackShow.description || '',
      artwork: activeEpisode.artwork || fallbackShow.artwork || '',
      url: activeEpisode.url,
    };
    setPlayerCtx({
      show: fallbackShow,
      episode: fallbackEpisode,
      episodes: [fallbackEpisode],
      index: 0,
    });
    setPlayerOpen(true);
  };

  useImperativeHandle(ref, () => ({
    openPlayer() {
      openActiveEpisodePlayer();
    },
    handleButton(button) {
      if (playerOpen && playerCtx) {
        if (button === 'A') {
          setPlayerOpen(false);
        } else if (button === 'B' || button === 'START') {
          if (isPlayingCurrent) onTogglePlayback();
          else if (playerCtx.episode.url) onPlay(playerCtx.episode, playerCtx.show.title);
        } else if (button === 'LEFT') {
          onSeekDelta?.(-10);
        } else if (button === 'RIGHT') {
          onSeekDelta?.(10);
        } else if (button === 'L1') {
          onSeekDelta?.(-30);
        } else if (button === 'R1') {
          onSeekDelta?.(30);
        } else if (button === 'UP') {
          stepEpisode(-1);
        } else if (button === 'DOWN') {
          stepEpisode(1);
        }
        return;
      }

      if (button === 'A') back();
      else if (button === 'X') searchRef.current?.focus();
      else if (button === 'Y') setReloadTick((t) => t + 1);
      else if (button === 'LEFT' && activeEpisode) onSeekDelta?.(-10);
      else if (button === 'RIGHT' && activeEpisode) onSeekDelta?.(10);
      else if (button === 'L1' && activeEpisode) onSeekDelta?.(-30);
      else if (button === 'R1' && activeEpisode) onSeekDelta?.(30);
      else if (button === 'START' && activeEpisode) onTogglePlayback();
      else if (button === 'B' && results[selection]) open(results[selection], selection);
      else if ((button === 'UP' || button === 'DOWN') && results.length) {
        const next = (selection + (button === 'UP' ? -1 : 1) + results.length) % results.length;
        setSelection(next);
        listRef.current?.children[next]?.scrollIntoView({ block: 'nearest' });
      }
    },
  }));

  /* ==================== DEDICATED MUSIC-PLAYER-STYLE EPISODE PLAYER ==================== */
  if (playerOpen && playerCtx) {
    const ep = playerCtx.episode;
    const epShow = playerCtx.show;
    const isPlayingThis = Boolean(isPlayingCurrent && !activeEpisode?.paused);

    return (
      <div className="relative w-full h-full flex flex-col overflow-hidden" style={{ background: theme.bg, color: theme.text }}>
        <ModernBackdrop theme={theme} />
        <HeaderBar theme={theme} section="PODCASTS" location={locationLabel} />

        <div className="relative z-10 flex-1 min-h-0 px-4 pt-2 pb-3 flex flex-col gap-3">
          {/* Top bar: back to episodes + show title */}
          <div className="flex items-center justify-between gap-2 shrink-0">
            <button
              type="button"
              onClick={() => setPlayerOpen(false)}
              className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg text-xs font-extrabold cursor-pointer transition-all hover:brightness-115"
              style={{
                backgroundColor: rgbToRgba(theme.elevated, 0.9),
                border: `1px solid ${themeHairline(theme)}`,
                color: theme.text,
              }}
            >
              <ArrowLeft size={14} /> Episódios
            </button>
            <div className="flex items-center gap-2 min-w-0">
              <span
                className="text-[10px] font-extrabold uppercase tracking-wider px-2.5 py-1 rounded-md shrink-0"
                style={{
                  backgroundColor: rgbToRgba(theme.accent, 0.14),
                  color: theme.accent,
                  border: `1px solid ${rgbToRgba(theme.accent, 0.3)}`,
                }}
              >
                EP {playerCtx.index + 1} / {playerCtx.episodes.length}
              </span>
              <span className="text-xs font-bold truncate" style={{ color: theme.muted }}>
                {epShow.title}
              </span>
            </div>
          </div>

          {/* Center Music-Player-style hero: large artwork + episode info & visualizer */}
          <div className="flex-1 min-h-0 grid grid-cols-1 @min-[520px]:grid-cols-[auto_minmax(0,1fr)] gap-4 items-center">
            <div className="flex justify-center">
              <div
                className="relative rounded-2xl p-2 shrink-0"
                style={{
                  ...modernPanelStyle(theme, 18),
                  boxShadow: `0 18px 40px rgba(0,0,0,0.42), 0 0 0 1px ${rgbToRgba(theme.accent, 0.25)}`,
                }}
              >
                <PodcastArtwork item={ep.artwork ? ep : epShow} hero />
              </div>
            </div>

            <div className="min-w-0 flex flex-col gap-2">
              <div className="flex items-center gap-2">
                <span
                  className="text-[10px] font-extrabold uppercase tracking-widest px-2 py-0.5 rounded-md"
                  style={{
                    backgroundColor: isPlayingThis ? rgbToRgba(theme.accent, 0.2) : rgbToRgba(theme.muted, 0.16),
                    color: isPlayingThis ? theme.accent : theme.muted,
                  }}
                >
                  {isPlayingThis ? 'REPRODUZINDO' : 'PAUSADO'}
                </span>
              </div>

              <h1 className="text-lg @min-[520px]:text-2xl font-extrabold leading-tight line-clamp-3" style={{ color: theme.text }}>
                {ep.title}
              </h1>

              <p className="text-sm font-bold truncate" style={{ color: theme.accent }}>
                {epShow.title} · {ep.artist || epShow.artist}
              </p>

              {(ep.description || epShow.description) && (
                <p className="text-xs leading-snug line-clamp-2" style={{ color: theme.muted }}>
                  {ep.description || epShow.description}
                </p>
              )}

              <div className="pt-1">
                <AudioVisualizer theme={theme} bars={24} width={220} height={24} active={isPlayingThis} />
              </div>
            </div>
          </div>

          {/* Bottom Console Blade Music-Player transport card */}
          <div
            className="shrink-0 rounded-2xl px-4 py-3 flex flex-col gap-2.5"
            style={{
              backgroundColor: 'rgba(15, 19, 27, 0.90)',
              border: `1px solid ${rgbToRgba(theme.accent, 0.3)}`,
              boxShadow: '0 12px 32px rgba(0, 0, 0, 0.45)',
            }}
          >
            {/* Seekable progress bar */}
            <div className="flex items-center gap-2.5">
              <span className="text-[11px] font-bold tabular-nums w-10 text-right shrink-0" style={{ color: theme.muted }}>
                {formatTime(isPlayingCurrent ? currentMs : 0)}
              </span>
              <div
                className="flex-1 h-[6px] rounded-full cursor-pointer relative"
                style={{ backgroundColor: rgbToRgba(theme.text, 0.14) }}
                onClick={(event) => {
                  if (!durationMs || !onSeekTo) return;
                  const rect = event.currentTarget.getBoundingClientRect();
                  const ratio = Math.max(0, Math.min(1, (event.clientX - rect.left) / rect.width));
                  onSeekTo(ratio * durationMs);
                }}
              >
                <div
                  className="h-full rounded-full transition-all duration-150 relative"
                  style={{ width: `${isPlayingCurrent ? progressPct : 0}%`, backgroundColor: theme.accent }}
                >
                  <span
                    className="absolute right-0 top-1/2 -translate-y-1/2 translate-x-1/2 w-3 h-3 rounded-full"
                    style={{
                      backgroundColor: theme.text,
                      boxShadow: `0 0 8px ${rgbToRgba(theme.accent, 0.8)}`,
                    }}
                  />
                </div>
              </div>
              <span className="text-[11px] font-bold tabular-nums w-10 shrink-0" style={{ color: theme.dim }}>
                {isPlayingCurrent && durationMs > 0 ? formatTime(durationMs) : '--:--'}
              </span>
            </div>

            {/* 5-control centered transport row matching Music Player */}
            <div className="flex items-center justify-center gap-3 @min-[520px]:gap-5">
              <button
                type="button"
                title="Episódio anterior"
                onClick={() => stepEpisode(-1)}
                style={{ background: theme.elevated, color: theme.text, border: `1px solid ${themeHairline(theme)}` }}
                className="w-9 h-9 rounded-full flex items-center justify-center cursor-pointer hover:brightness-115 active:scale-95 transition-all"
              >
                <SkipBack size={16} />
              </button>
              <button
                type="button"
                title="Voltar 10s"
                onClick={() => onSeekDelta?.(-10)}
                style={{ background: theme.elevated, color: theme.text, border: `1px solid ${themeHairline(theme)}` }}
                className="w-9 h-9 rounded-full flex items-center justify-center cursor-pointer hover:brightness-115 active:scale-95 transition-all"
              >
                <RotateCcw size={15} />
              </button>
              <PlayDisc
                theme={theme}
                size={46}
                playing={isPlayingThis}
                onClick={() => {
                  if (isPlayingCurrent) onTogglePlayback();
                  else if (ep.url) onPlay(ep, epShow.title);
                }}
                title={isPlayingThis ? 'Pausar' : 'Reproduzir'}
              />
              <button
                type="button"
                title="Avançar 10s"
                onClick={() => onSeekDelta?.(10)}
                style={{ background: theme.elevated, color: theme.text, border: `1px solid ${themeHairline(theme)}` }}
                className="w-9 h-9 rounded-full flex items-center justify-center cursor-pointer hover:brightness-115 active:scale-95 transition-all"
              >
                <RotateCw size={15} />
              </button>
              <button
                type="button"
                title="Próximo episódio"
                onClick={() => stepEpisode(1)}
                style={{ background: theme.elevated, color: theme.text, border: `1px solid ${themeHairline(theme)}` }}
                className="w-9 h-9 rounded-full flex items-center justify-center cursor-pointer hover:brightness-115 active:scale-95 transition-all"
              >
                <SkipForward size={16} />
              </button>
            </div>
          </div>
        </div>
        <FooterBar theme={theme} toast={toast} hints={[]} />
      </div>
    );
  }

  /* ==================== SHOWS / EPISODES BROWSER ==================== */
  return (
    <div className="relative w-full h-full flex flex-col overflow-hidden" style={{ background: theme.bg, color: theme.text }}>
      <ModernBackdrop theme={theme} />
      <HeaderBar theme={theme} section="PODCASTS" location={locationLabel} />
      <div className="relative p-3 flex flex-col gap-2 flex-1 min-h-0">
        <form className="flex gap-2 shrink-0" onSubmit={(event) => {
          event.preventDefault();
          if (query.trim().length < 2) return;
          setShow(null);
          setTerm(query.trim());
          searchRef.current?.blur();
        }}>
          <button
            type="button"
            className="px-2.5 rounded-lg text-xs font-bold cursor-pointer"
            style={{ background: theme.panel, border: `1px solid ${themeHairline(theme)}`, color: theme.text }}
            onClick={back}
          >
            {tr('Voltar', language)}
          </button>
          <input
            ref={searchRef}
            value={query}
            maxLength={100}
            onChange={(event) => setQuery(event.target.value)}
            className="min-w-0 flex-1 rounded-lg px-2.5 py-1.5 text-sm outline-none"
            style={{ background: theme.panel, border: `1px solid ${themeHairline(theme)}`, color: theme.text }}
            aria-label={tr('Pesquisar podcasts', language)}
            placeholder={tr('Pesquisar podcasts', language)}
          />
          <button
            type="submit"
            disabled={query.trim().length < 2}
            className="px-3 rounded-lg text-xs font-bold disabled:opacity-50 cursor-pointer"
            style={{ background: theme.accent, color: theme.accentFg ?? theme.bg }}
          >
            {tr('Buscar', language)}
          </button>
        </form>
        {!show && !term && <div className="flex flex-wrap items-center gap-2 text-xs" style={{color: theme.accent}}>
          <button onClick={openHistory}>Continuar ouvindo</button>
          <button onClick={() => importRef.current?.click()}>Importar do R36S</button>
          <input hidden type="file" ref={importRef} accept=".json" onChange={async e => {
            const file = e.target.files?.[0];
            e.target.value = '';
            if (!file) return;
            try {
              if (file.size > 1048576) throw new Error();
              const data = JSON.parse(await file.text());
              if (data?.version !== 1) throw new Error();
              const count = mergeEpisodes(data.episodes);
              setSyncNote(count + ' posições importadas');
            } catch { setSyncNote('Confira o arquivo e o armazenamento do navegador.'); }
          }} />
          <button onClick={() => {
            const data = JSON.stringify({version: 1, episodes: historyEpisodes()});
            const link = document.createElement('a');
            link.href = URL.createObjectURL(new Blob([data], {type:'application/json'}));
            link.download = 'kplayer-podcasts.json';
            link.click();
            setTimeout(() => URL.revokeObjectURL(link.href), 1000);
          }}>Exportar para R36S</button>
          <span role="status">{syncNote}</span>
        </div>}

        <div className="flex-1 min-h-0 grid grid-cols-1 grid-rows-[minmax(64px,1fr)_auto] @min-[540px]:grid-cols-[minmax(0,1fr)_clamp(168px,34%,248px)] @min-[540px]:grid-rows-[minmax(0,1fr)] gap-3">
          <div ref={listRef} className="flex-1 min-h-0 min-w-0 overflow-y-auto kp-scroll space-y-1.5 pr-0.5">
            {results.map((item, index) => {
              const isPlayingRow = activeEpisode?.id === `podcast-${item.id}`;
              const isFocused = selection === index;
              return (
                <button
                  type="button"
                  key={item.id}
                  onMouseEnter={() => setSelection(index)}
                  onClick={() => open(item, index)}
                  className="flex items-center gap-2.5 w-full text-left rounded-xl p-2 cursor-pointer transition-all"
                  style={{
                    background: isFocused ? theme.elevated : theme.panel,
                    border: `1px solid ${isFocused || isPlayingRow ? theme.accent : themeHairline(theme)}`,
                    borderLeft: isFocused ? `3px solid ${theme.accent}` : `1px solid ${themeHairline(theme)}`,
                  }}
                >
                  {show ? (
                    <span
                      style={{
                        backgroundColor: isPlayingRow ? theme.accent : rgbToRgba(theme.accent, 0.16),
                        color: isPlayingRow ? (theme.accentFg ?? theme.bg) : theme.accent,
                      }}
                      className="size-8 rounded-full flex items-center justify-center shrink-0"
                    >
                      {isPlayingRow && !activeEpisode?.paused ? <Pause size={14} /> : <Play size={14} />}
                    </span>
                  ) : (
                    <PodcastArtwork item={item} compact />
                  )}
                  <span className="min-w-0 flex-1">
                    <span
                      className="block truncate font-bold text-[14.5px]"
                      style={{ color: isFocused || isPlayingRow ? theme.accent : theme.text }}
                    >
                      {item.title}
                    </span>
                    <span className="block truncate text-xs" style={{ color: theme.muted }}>
                      {show ? (item.description || show.artist) : `${item.artist} · ${item.description}`}
                    </span>
                  </span>
                  {isPlayingRow && (
                    <span
                      style={{ backgroundColor: rgbToRgba(theme.accent, 0.18), color: theme.accent }}
                      className="text-[10px] font-extrabold px-2 py-0.5 rounded-md shrink-0"
                    >
                      {activeEpisode?.paused ? 'PAUSA' : 'PLAY'}
                    </span>
                  )}
                </button>
              );
            })}
            {status === 'loading' && (
              <p role="status" className="text-sm font-semibold text-center py-6" style={{ color: theme.accent }}>
                {tr('Carregando...', language)}
              </p>
            )}
            {status === 'error' && (
              <div
                className="flex flex-col items-center justify-center gap-2 rounded-xl p-5 text-center"
                style={{ background: theme.panel, border: `1px solid ${themeHairline(theme)}` }}
              >
                <p role="status" className="text-sm font-semibold">{tr('Não foi possível carregar os podcasts.', language)}</p>
                <button
                  type="button"
                  onClick={() => setReloadTick((t) => t + 1)}
                  className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg text-xs font-bold cursor-pointer"
                  style={{ background: theme.accent, color: theme.accentFg ?? theme.bg }}
                >
                  <RefreshCw size={13} /> Tentar novamente
                </button>
              </div>
            )}
            {status === 'ready' && !results.length && (
              <p role="status" className="text-sm text-center py-6" style={{ color: theme.muted }}>
                {tr('Nenhum resultado', language)}
              </p>
            )}
          </div>

          {featured && (
            <aside
              className="min-w-0 flex gap-2 p-3 items-center @min-[540px]:flex-col @min-[540px]:items-stretch @min-[540px]:overflow-y-auto"
              style={modernPanelStyle(theme, 14)}
            >
              <div className="shrink-0 @min-[540px]:flex @min-[540px]:justify-center">
                <PodcastArtwork item={featured} large />
              </div>
              <div className="flex-1 min-w-0">
                <h2 className="text-base @min-[540px]:text-lg leading-tight font-extrabold line-clamp-2">{featured.title}</h2>
                <p className="text-xs font-bold truncate" style={{ color: theme.accent }}>{featured.artist}</p>
                <p className="mt-1 text-xs leading-snug line-clamp-2 @min-[540px]:line-clamp-4" style={{ color: theme.muted }}>{featured.description}</p>
              </div>
              <div className="shrink-0 @min-[540px]:mt-auto space-y-2">
                {activeEpisode && (
                  <button
                    type="button"
                    onClick={openActiveEpisodePlayer}
                    className="w-full rounded-xl p-2 flex items-center gap-2 cursor-pointer text-left transition-all hover:brightness-110"
                    style={{
                      backgroundColor: rgbToRgba(theme.accent, 0.14),
                      border: `1px solid ${rgbToRgba(theme.accent, 0.35)}`,
                    }}
                  >
                    <AudioVisualizer theme={theme} bars={6} width={22} height={14} active={active} />
                    <div className="min-w-0 flex-1">
                      <div className="text-[10px] font-extrabold uppercase" style={{ color: theme.accent }}>
                        {active ? 'Abrir player' : 'Pausado · Abrir'}
                      </div>
                      <div className="text-[11px] font-bold truncate" style={{ color: theme.text }}>
                        {activeEpisode.title}
                      </div>
                    </div>
                  </button>
                )}
                <button
                  type="button"
                  disabled={!selected}
                  onClick={() => selected && open(selected, selection)}
                  aria-label={tr(show ? 'Tocar' : 'Episódios', language)}
                  className="flex items-center justify-center gap-2 w-full h-9 rounded-lg px-3 text-xs font-extrabold disabled:opacity-50 cursor-pointer"
                  style={{ background: theme.accent, color: theme.accentFg ?? theme.bg }}
                >
                  <Play size={15} />
                  <span>{tr(show ? 'Abrir no Player' : 'Ver Episódios', language)}</span>
                </button>
              </div>
            </aside>
          )}
        </div>
      </div>
      <FooterBar theme={theme} toast={toast} hints={[]} />
    </div>
  );
});

function PodcastArtwork({ item, compact, large, hero }: { item: PodcastResult; compact?: boolean; large?: boolean; hero?: boolean }) {
  const cls = hero
    ? 'size-32 @min-[520px]:size-44 rounded-xl'
    : compact
    ? 'size-10 rounded-lg'
    : large
    ? 'size-14 @min-[540px]:size-[clamp(76px,24cqh,126px)] rounded-xl'
    : 'size-14 rounded-lg';
  return (
    <div className={`relative flex shrink-0 items-center justify-center overflow-hidden bg-black/25 ${cls}`}>
      <Mic size={hero ? 42 : compact ? 16 : 24} aria-hidden />
      {item.artwork && (
        <img
          key={item.artwork}
          src={item.artwork}
          alt=""
          className="absolute inset-0 size-full object-cover"
          onError={(event) => {
            event.currentTarget.hidden = true;
          }}
        />
      )}
    </div>
  );
}
