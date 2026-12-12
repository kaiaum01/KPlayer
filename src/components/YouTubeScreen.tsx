import { useState } from 'react';
import { ExternalLink, Play } from 'lucide-react';
import { HeaderBar } from './HeaderBar';
import { tr } from '../i18n';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';

const videoIdPattern = /^[A-Za-z0-9_-]{11}$/;

function getVideoId(value: string): string | null {
  const input = value.trim();
  if (videoIdPattern.test(input)) return input;

  try {
    const url = new URL(input);
    if (url.protocol !== 'https:' && url.protocol !== 'http:') return null;
    const [, route, id] = url.pathname.split('/');
    let candidate: string | null = null;
    if (url.hostname === 'youtu.be') candidate = route;
    else if (['youtube.com', 'www.youtube.com', 'm.youtube.com'].includes(url.hostname)) {
      if (route === 'watch') candidate = url.searchParams.get('v');
      else if (['shorts', 'live', 'embed'].includes(route)) candidate = id;
    }
    return candidate && videoIdPattern.test(candidate) ? candidate : null;
  } catch {
    return null;
  }
}

interface Props {
  theme: KpTheme;
  language: LanguageCode;
  locationLabel: string;
  onBack: () => void;
  onLoad: () => void;
}

export function YouTubeScreen({ theme, language, locationLabel, onBack, onLoad }: Props) {
  const [input, setInput] = useState('');
  const [videoId, setVideoId] = useState<string | null>(null);
  const [invalid, setInvalid] = useState(false);
  const label = tr('Link ou ID do vídeo', language);

  return (
    <div className="flex h-full w-full flex-col" style={{ background: theme.bg, color: theme.text }}>
      <HeaderBar theme={theme} section="YouTube" location={locationLabel} />
      <div className="min-h-0 flex-1 overflow-auto p-3">
        <div className="mx-auto flex w-full max-w-[760px] flex-col gap-3">
          <form className="flex gap-2" onSubmit={(event) => {
            event.preventDefault();
            const id = getVideoId(input);
            setInvalid(!id);
            if (!id) return;
            onLoad();
            setVideoId(id);
          }}>
            <button type="button" onClick={onBack} className="rounded px-2" style={{ background: theme.panel }}>
              {tr('Voltar', language)}
            </button>
            <input value={input} maxLength={2048} aria-label={label} aria-invalid={invalid}
              placeholder={label} className="min-w-0 flex-1 rounded px-2 py-1.5"
              style={{ background: theme.panel }} onChange={(event) => {
                setInput(event.target.value);
                setInvalid(false);
              }} />
            <button type="submit" aria-label={tr('Tocar', language)} title={tr('Tocar', language)}
              disabled={!input.trim()} className="rounded px-3 disabled:opacity-50"
              style={{ background: theme.accent, color: theme.accentFg ?? theme.bg }}>
              <Play size={16} />
            </button>
          </form>
          {invalid && <p role="alert" className="text-sm">{tr('Use um link ou ID válido do YouTube.', language)}</p>}
          {videoId && (
            <>
              <iframe className="aspect-video min-h-[200px] w-full rounded bg-black" title="YouTube"
                src={`https://www.youtube.com/embed/${videoId}?playsinline=1`}
                referrerPolicy="strict-origin-when-cross-origin" allow="encrypted-media; picture-in-picture; fullscreen"
                allowFullScreen />
              <a className="flex w-fit items-center gap-1.5 text-xs underline"
                href={`https://www.youtube.com/watch?v=${videoId}`} target="_blank" rel="noopener noreferrer">
                <ExternalLink size={13} /> {tr('Abrir no YouTube', language)}
              </a>
            </>
          )}
        </div>
      </div>
    </div>
  );
}
