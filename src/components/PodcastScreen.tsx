import { forwardRef, useEffect, useImperativeHandle, useRef, useState } from 'react';
import { Mic, Pause, Play } from 'lucide-react';
import { HeaderBar } from './HeaderBar';
import { AudioVisualizer, ModernBackdrop, modernPanelStyle, themeHairline } from './R36SIcons';
import podcastCatalog from '../../ports/kplayer/podcast_catalog.json';
import { tr } from '../i18n';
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
  onBack: () => void;
  onPlay: (episode: PodcastResult, showTitle: string) => void;
  activeEpisode: { title: string; paused: boolean } | null;
  onTogglePlayback: () => void;
}

export const PodcastScreen = forwardRef<PodcastScreenHandle, Props>(function PodcastScreen(
  { theme, language, locationLabel, onBack, onPlay, activeEpisode, onTogglePlayback }, ref,
) {
  const [query, setQuery] = useState('');
  const [term, setTerm] = useState('');
  const [show, setShow] = useState<PodcastResult | null>(null);
  const [results, setResults] = useState<PodcastResult[]>([]);
  const [selection, setSelection] = useState(0);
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
        setResults(data.results);
        setStatus('ready');
      } catch {
        if (!controller.signal.aborted) setStatus('error');
      }
    })();
    return () => controller.abort();
  }, [show, term]);

  const open = (item: PodcastResult) => {
    if (!show) setShow(item);
    else if (item.url) onPlay(item, show.title);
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

  useImperativeHandle(ref, () => ({
    handleButton(button) {
      if (button === 'A') back();
      else if (button === 'X') searchRef.current?.focus();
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
      <HeaderBar theme={theme} section="Podcasts" location={locationLabel} />
      <div className="relative p-3 flex flex-col gap-2 flex-1 min-h-0">
        <form className="flex gap-2" onSubmit={(event) => {
          event.preventDefault();
          if (query.trim().length < 2) return;
          setShow(null);
          setTerm(query.trim());
          searchRef.current?.blur();
        }}>
          <button type="button" className="px-2 rounded" style={{ background: theme.panel }} onClick={back}>
            {tr('Voltar', language)}
          </button>
          <input ref={searchRef} value={query} maxLength={100} onChange={(event) => setQuery(event.target.value)}
            className="min-w-0 flex-1 rounded px-2 py-1.5" style={{ background: theme.panel }}
            aria-label={tr('Pesquisar podcasts', language)} placeholder={tr('Pesquisar podcasts', language)} />
          <button type="submit" disabled={query.trim().length < 2} className="px-2 rounded disabled:opacity-50"
            style={{ background: theme.accent, color: theme.accentFg ?? theme.bg }}>{tr('Buscar', language)}</button>
        </form>
        {!modern && featured && (
          <div className="flex items-center gap-3 rounded-lg p-2 shrink-0" style={{ background: theme.elevated, border: `1px solid ${themeHairline(theme)}` }}>
            <PodcastArtwork item={featured} />
            <div className="min-w-0">
              <h2 className="text-base font-extrabold truncate">{featured.title}</h2>
              <p className="text-xs font-semibold truncate" style={{ color: theme.accent }}>{featured.artist}</p>
              <p className="text-xs leading-snug line-clamp-2" style={{ color: theme.muted }}>{featured.description}</p>
            </div>
          </div>
        )}
        {!modern && activeEpisode && (
          <button type="button" className="text-left truncate rounded px-2 py-1 text-xs" style={{ background: theme.panel }}
            onClick={onTogglePlayback}>
            {tr(activeEpisode.paused ? 'Tocar' : 'Pausar', language)} · {activeEpisode.title}
          </button>
        )}
        <div className={`flex-1 min-h-0 ${modern ? 'grid grid-cols-1 grid-rows-[minmax(64px,1fr)_auto] @min-[540px]:grid-cols-[minmax(0,1fr)_clamp(160px,35%,246px)] @min-[540px]:grid-rows-[minmax(0,1fr)] gap-3' : 'flex flex-col'}`}>
        <div ref={listRef} className="flex-1 min-h-0 min-w-0 overflow-y-auto kp-scroll space-y-1">
          {results.map((item, index) => (
            <button type="button" key={item.id} onMouseEnter={() => setSelection(index)} onClick={() => open(item)}
              className="flex items-center gap-2 w-full text-left rounded-lg p-2"
              style={{ background: selection === index ? theme.elevated : theme.panel, border: `1px solid ${selection === index ? theme.accent : themeHairline(theme)}` }}>
              {show ? <Play size={16} className="shrink-0" /> : <PodcastArtwork item={item} compact />}
              <span className="min-w-0">
                <span className={`block truncate font-bold ${modern ? 'text-base' : 'text-sm'}`}>{item.title}</span>
                <span className="block truncate text-xs" style={{ color: theme.muted }}>{item.description || item.artist}</span>
              </span>
            </button>
          ))}
          {status === 'loading' && <p role="status">{tr('Carregando...', language)}</p>}
          {status === 'error' && <p role="status">{tr('Não foi possível carregar os podcasts.', language)}</p>}
          {status === 'ready' && !results.length && <p role="status">{tr('Nenhum resultado', language)}</p>}
        </div>
        {modern && featured && (
          <aside className="min-w-0 flex gap-2 p-2.5 items-center @min-[540px]:flex-col @min-[540px]:items-stretch @min-[540px]:overflow-y-auto"
            style={modernPanelStyle(theme, 12)}>
            <div className="shrink-0 @min-[540px]:flex @min-[540px]:justify-center">
              <PodcastArtwork item={featured} large />
            </div>
            <div className="flex-1 min-w-0">
              <h2 className="text-base @min-[540px]:text-xl leading-tight font-extrabold line-clamp-2">{featured.title}</h2>
              <p className="text-xs font-bold truncate" style={{ color: theme.accent }}>{featured.artist}</p>
              <p className="mt-1 text-xs leading-snug line-clamp-2 @min-[540px]:line-clamp-4" style={{ color: theme.muted }}>{featured.description}</p>
            </div>
            <div className="shrink-0 @min-[540px]:mt-auto">
              <div className="hidden @min-[540px]:block mb-2">
                <AudioVisualizer theme={theme} bars={16} width={108} height={19} active={active} />
              </div>
              {activeEpisode && <p className="hidden @min-[540px]:block text-xs font-bold truncate mb-1">{activeEpisode.title}</p>}
              <button type="button" disabled={!activeEpisode && !selected}
                onClick={() => activeEpisode ? onTogglePlayback() : selected && open(selected)}
                aria-label={tr(active ? 'Pausar' : show || activeEpisode ? 'Tocar' : 'Episódios', language)}
                className="flex items-center justify-center gap-2 w-full min-h-8 rounded px-2 text-xs font-bold disabled:opacity-50"
                style={{ background: theme.accent, color: theme.accentFg ?? theme.bg }}>
                {active ? <Pause size={15} /> : <Play size={15} />}
                <span className="hidden @min-[540px]:inline">{tr(active ? 'Pausar' : show || activeEpisode ? 'Tocar' : 'Episódios', language)}</span>
              </button>
            </div>
          </aside>
        )}
        </div>
      </div>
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
