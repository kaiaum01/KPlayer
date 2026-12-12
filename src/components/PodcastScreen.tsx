import { forwardRef, useEffect, useImperativeHandle, useRef, useState } from 'react';
import { HeaderBar } from './HeaderBar';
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
    if (!term) return;
    const controller = new AbortController();
    const params = new URLSearchParams(show ? { id: show.id } : { q: term });
    setResults([]);
    setSelection(0);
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
  const back = () => show ? setShow(null) : onBack();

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
    <div className="w-full h-full flex flex-col" style={{ background: theme.bg, color: theme.text }}>
      <HeaderBar theme={theme} section="Podcasts" location={locationLabel} />
      <div className="p-3 flex flex-col gap-2 flex-1 min-h-0">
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
        {show && <h2 className="text-sm font-bold truncate">{show.title}</h2>}
        {activeEpisode && (
          <button type="button" className="text-left truncate rounded px-2 py-1 text-xs" style={{ background: theme.panel }}
            onClick={onTogglePlayback}>
            {tr(activeEpisode.paused ? 'Tocar' : 'Pausar', language)} · {activeEpisode.title}
          </button>
        )}
        <div ref={listRef} className="flex-1 min-h-0 overflow-y-auto kp-scroll space-y-1">
          {results.map((item, index) => (
            <button type="button" key={item.id} onMouseEnter={() => setSelection(index)} onClick={() => open(item)}
              className="block w-full text-left rounded p-2" style={{ background: selection === index ? theme.elevated : theme.panel }}>
              <span className="block truncate text-sm font-bold">{item.title}</span>
              <span className="block truncate text-xs" style={{ color: theme.muted }}>{show ? tr('Ouvir', language) : item.artist}</span>
            </button>
          ))}
          {status === 'loading' && <p role="status">{tr('Carregando...', language)}</p>}
          {status === 'error' && <p role="status">{tr('Não foi possível carregar os podcasts.', language)}</p>}
          {status === 'ready' && !results.length && <p role="status">{tr('Nenhum resultado', language)}</p>}
        </div>
      </div>
    </div>
  );
});
