import { forwardRef, useEffect, useImperativeHandle, useRef, useState } from 'react';
import { Mic, Pause, Play, RefreshCw, RotateCcw, RotateCw } from 'lucide-react';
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
import { tr } from '../i18n';
import { formatTime } from '../utils/media';
import type { KpTheme } from '../themes';
import type { LanguageCode, PodcastResult } from '../types';
import type { R36SButton } from './R36SControls';

export interface PodcastScreenHandle {
  handleButton: (button: R36SButton) => void;
}

interface Props {
  theme: KpTheme;
  language: LanguageCode;
  locationLabel: string;
  toast?: string | null;
  onBack: () => void;
  onPlay: (episode: PodcastResult, showTitle: string) => void;
  activeEpisode: { id: string; title: string; show?: string; paused: boolean } | null;
  currentMs?: number;
  durationMs?: number;
  onSeekDelta?: (deltaSec: number) => void;
  onSeekTo?: (ms: number) => void;
  onTogglePlayback: () => void;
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
  const searchRef = useRef<HTMLInputElement>(null);
  const listRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    setSelection(0);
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

  const open = (item: PodcastResult) => {
    if (!show) {
      setShow(item);
      return;
    }
    if (activeEpisode && activeEpisode.id === `podcast-${item.id}`) {
      onTogglePlayback();
      return;
    }
    if (item.url) onPlay(item, show.title);
  };

  const back = () => {
    if (show) setShow(null);
    else if (term) { setTerm(''); setQuery(''); }
    else onBack();
  };

  const featured = show ?? results[selection];
  const modern = Boolean(theme.uiStyle && theme.uiStyle !== 'original');
  const active = Boolean(activeEpisode && !activeEpisode.paused);
  const selected = results[selection];
  const progressPct = durationMs > 0 ? Math.min(100, (currentMs / durationMs) * 100) : 0;

  useImperativeHandle(ref, () => ({
    handleButton(button) {
      if (button === 'A') back();
      else if (button === 'X') searchRef.current?.focus();
      else if (button === 'Y') setReloadTick((t) => t + 1);
      else if (button === 'LEFT' && activeEpisode) onSeekDelta?.(-10);
      else if (button === 'RIGHT' && activeEpisode) onSeekDelta?.(10);
      else if (button === 'L1' && activeEpisode) onSeekDelta?.(-30);
      else if (button === 'R1' && activeEpisode) onSeekDelta?.(30);
      else if (button === 'START' && activeEpisode) onTogglePlayback();
      else if (button === 'B' && results[selection]) open(results[selection]);
      else if ((button === 'UP' || button === 'DOWN') && results.length) {
        const next = (selection + (button === 'UP' ? -1 : 1) + results.length) % results.length;
        setSelection(next);
        listRef.current?.children[next]?.scrollIntoView({ block: 'nearest' });
      }
    },
  }));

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

        {!modern && featured && (
          <div
            className="flex items-center gap-3 rounded-xl p-2 shrink-0"
            style={{ background: theme.elevated, border: `1px solid ${themeHairline(theme)}` }}
          >
            <PodcastArtwork item={featured} />
            <div className="min-w-0 flex-1">
              <h2 className="text-base font-extrabold truncate">{featured.title}</h2>
              <p className="text-xs font-semibold truncate" style={{ color: theme.accent }}>
                {show ? `${show.artist || 'Podcast'} · Episódios` : featured.artist}
              </p>
              <p className="text-xs leading-snug line-clamp-2" style={{ color: theme.muted }}>{featured.description}</p>
            </div>
          </div>
        )}

        <div className={`flex-1 min-h-0 ${modern ? 'grid grid-cols-1 grid-rows-[minmax(64px,1fr)_auto] @min-[540px]:grid-cols-[minmax(0,1fr)_clamp(160px,35%,246px)] @min-[540px]:grid-rows-[minmax(0,1fr)] gap-3' : 'flex flex-col gap-2'}`}>
          <div ref={listRef} className="flex-1 min-h-0 min-w-0 overflow-y-auto kp-scroll space-y-1.5 pr-0.5">
            {results.map((item, index) => {
              const isPlayingRow = activeEpisode?.id === `podcast-${item.id}`;
              const isFocused = selection === index;
              return (
                <button
                  type="button"
                  key={item.id}
                  onMouseEnter={() => setSelection(index)}
                  onClick={() => open(item)}
                  className="flex items-center gap-2.5 w-full text-left rounded-lg p-2 cursor-pointer transition-colors"
                  style={{
                    background: isFocused ? theme.elevated : theme.panel,
                    border: `1px solid ${isFocused || isPlayingRow ? theme.accent : themeHairline(theme)}`,
                  }}
                >
                  {show ? (
                    <span
                      style={{
                        backgroundColor: isPlayingRow ? theme.accent : rgbToRgba(theme.accent, 0.16),
                        color: isPlayingRow ? theme.bg : theme.accent,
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
                      className={`block truncate font-bold ${modern ? 'text-base' : 'text-sm'}`}
                      style={{ color: isFocused || isPlayingRow ? theme.accent : theme.text }}
                    >
                      {item.title}
                    </span>
                    <span className="block truncate text-xs" style={{ color: theme.muted }}>
                      {item.description || item.artist}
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

          {modern && featured && (
            <aside
              className="min-w-0 flex gap-2 p-2.5 items-center @min-[540px]:flex-col @min-[540px]:items-stretch @min-[540px]:overflow-y-auto"
              style={modernPanelStyle(theme, 12)}
            >
              <div className="shrink-0 @min-[540px]:flex @min-[540px]:justify-center">
                <PodcastArtwork item={featured} large />
              </div>
              <div className="flex-1 min-w-0">
                <h2 className="text-base @min-[540px]:text-xl leading-tight font-extrabold line-clamp-2">{featured.title}</h2>
                <p className="text-xs font-bold truncate" style={{ color: theme.accent }}>{featured.artist}</p>
                <p className="mt-1 text-xs leading-snug line-clamp-2 @min-[540px]:line-clamp-4" style={{ color: theme.muted }}>{featured.description}</p>
              </div>
              <div className="shrink-0 @min-[540px]:mt-auto">
                <div className="hidden @min-[540px]:block mb-1.5">
                  <AudioVisualizer theme={theme} bars={16} width={108} height={19} active={active} />
                </div>
                {activeEpisode ? (
                  <div className="flex flex-col gap-1.5">
                    <div className="hidden @min-[540px]:block">
                      <p className="text-xs font-bold truncate" style={{ color: theme.text }}>
                        {activeEpisode.title}
                      </p>
                      <p className="text-[10px] tabular-nums" style={{ color: theme.accent }}>
                        {active ? 'Reproduzindo' : 'Pausado'} · {formatTime(currentMs)} / {durationMs > 0 ? formatTime(durationMs) : '--:--'}
                      </p>
                    </div>
                    <div
                      className="w-full h-[5px] rounded-full cursor-pointer relative overflow-hidden"
                      style={{ backgroundColor: rgbToRgba(theme.text, 0.14) }}
                      onClick={(event) => {
                        if (!durationMs || !onSeekTo) return;
                        const rect = event.currentTarget.getBoundingClientRect();
                        const ratio = Math.max(0, Math.min(1, (event.clientX - rect.left) / rect.width));
                        onSeekTo(ratio * durationMs);
                      }}
                    >
                      <div
                        className="h-full rounded-full transition-all duration-150"
                        style={{ width: `${progressPct}%`, backgroundColor: theme.accent }}
                      />
                    </div>
                    <div className="flex items-center justify-center gap-2">
                      <button
                        type="button"
                        title="Voltar 10s"
                        onClick={() => onSeekDelta?.(-10)}
                        style={{ background: theme.elevated, color: theme.text, border: `1px solid ${themeHairline(theme)}` }}
                        className="w-7 h-7 rounded-full flex items-center justify-center cursor-pointer hover:brightness-115"
                      >
                        <RotateCcw size={13} />
                      </button>
                      <PlayDisc
                        theme={theme}
                        size={34}
                        playing={active}
                        onClick={onTogglePlayback}
                        title={active ? 'Pausar' : 'Tocar'}
                      />
                      <button
                        type="button"
                        title="Avançar 10s"
                        onClick={() => onSeekDelta?.(10)}
                        style={{ background: theme.elevated, color: theme.text, border: `1px solid ${themeHairline(theme)}` }}
                        className="w-7 h-7 rounded-full flex items-center justify-center cursor-pointer hover:brightness-115"
                      >
                        <RotateCw size={13} />
                      </button>
                    </div>
                  </div>
                ) : (
                  <button
                    type="button"
                    disabled={!selected}
                    onClick={() => selected && open(selected)}
                    aria-label={tr(show ? 'Tocar' : 'Episódios', language)}
                    className="flex items-center justify-center gap-2 w-full min-h-8 rounded px-2 text-xs font-bold disabled:opacity-50 cursor-pointer"
                    style={{ background: theme.accent, color: theme.accentFg ?? theme.bg }}
                  >
                    <Play size={15} />
                    <span className="hidden @min-[540px]:inline">{tr(show ? 'Tocar' : 'Episódios', language)}</span>
                  </button>
                )}
              </div>
            </aside>
          )}
        </div>

        {/* Active Podcast Mini-Player with seek bar & Music-Player transport buttons */}
        {!modern && activeEpisode && (
          <div
            className="shrink-0 rounded-xl px-3 py-2 flex flex-col gap-1.5"
            style={{ background: theme.panel, border: `1px solid ${rgbToRgba(theme.accent, 0.45)}` }}
          >
            <div className="flex items-center gap-2.5">
              <div className="min-w-0 flex-1">
                <div className="text-[12.5px] font-extrabold truncate" style={{ color: theme.text }}>
                  {activeEpisode.title}
                </div>
                <div className="text-[10.5px] tabular-nums truncate" style={{ color: theme.accent }}>
                  {active ? 'Reproduzindo' : 'Pausado'} · {formatTime(currentMs)} / {durationMs > 0 ? formatTime(durationMs) : '--:--'}
                </div>
              </div>
              <div className="flex items-center gap-1.5 shrink-0">
                <button
                  type="button"
                  title="Voltar 10s"
                  onClick={() => onSeekDelta?.(-10)}
                  style={{ background: theme.elevated, color: theme.text, border: `1px solid ${themeHairline(theme)}` }}
                  className="w-7 h-7 rounded-full flex items-center justify-center cursor-pointer hover:brightness-115"
                >
                  <RotateCcw size={13} />
                </button>
                <PlayDisc
                  theme={theme}
                  size={34}
                  playing={active}
                  onClick={onTogglePlayback}
                  title={active ? 'Pausar' : 'Tocar'}
                />
                <button
                  type="button"
                  title="Avançar 10s"
                  onClick={() => onSeekDelta?.(10)}
                  style={{ background: theme.elevated, color: theme.text, border: `1px solid ${themeHairline(theme)}` }}
                  className="w-7 h-7 rounded-full flex items-center justify-center cursor-pointer hover:brightness-115"
                >
                  <RotateCw size={13} />
                </button>
              </div>
            </div>
            <div
              className="w-full h-[5px] rounded-full cursor-pointer relative overflow-hidden"
              style={{ backgroundColor: rgbToRgba(theme.text, 0.14) }}
              onClick={(event) => {
                if (!durationMs || !onSeekTo) return;
                const rect = event.currentTarget.getBoundingClientRect();
                const ratio = Math.max(0, Math.min(1, (event.clientX - rect.left) / rect.width));
                onSeekTo(ratio * durationMs);
              }}
            >
              <div
                className="h-full rounded-full transition-all duration-150"
                style={{ width: `${progressPct}%`, backgroundColor: theme.accent }}
              />
            </div>
          </div>
        )}
      </div>
      <FooterBar
        theme={theme}
        toast={toast}
        hints={[
          { key: 'DIR', label: activeEpisode ? 'Lista / ±10s' : 'Navegar' },
          { key: 'B', label: show ? 'Ouvir / Pausa' : 'Abrir' },
          { key: 'X', label: 'Buscar' },
          { key: 'Y', label: 'Atualizar' },
          { key: 'A', label: 'Voltar' },
        ]}
      />
    </div>
  );
});

function PodcastArtwork({ item, compact, large }: { item: PodcastResult; compact?: boolean; large?: boolean }) {
  return (
    <div className={`relative flex shrink-0 items-center justify-center overflow-hidden rounded bg-black/20 ${compact ? 'size-9' : large ? 'size-12 @min-[540px]:size-[clamp(64px,22cqh,120px)]' : 'size-14'}`}>
      <Mic size={compact ? 16 : 24} aria-hidden />
      {item.artwork && <img key={item.artwork} src={item.artwork} alt="" className="absolute inset-0 size-full object-cover"
        onError={(event) => { event.currentTarget.hidden = true; }} />}
    </div>
  );
}
