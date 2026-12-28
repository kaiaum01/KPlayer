import React, { useCallback, useEffect, useState } from 'react';
import { Clapperboard, History, RefreshCw, Search, Star, X } from 'lucide-react';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';
import { rgbToRgba, themeHairline } from './R36SIcons';

const CINEMA_LANG_TAGS: Record<LanguageCode, string> = {
  0: 'pt-BR',
  1: 'en-US',
  2: 'es-ES',
  3: 'ru-RU',
  4: 'fr-FR',
  5: 'de-DE',
};

interface MovieApiItem {
  id?: string;
  title: string;
  subtitle: string;
  badge: string;
  desc?: string;
  image?: string;
}

interface DiscoverResponse {
  ok: boolean;
  source?: 'cache' | 'online';
  offlineFallback?: boolean;
  missingCredentials?: boolean;
  items?: MovieApiItem[];
  error?: string;
}

export interface CinemaModalProps {
  theme: KpTheme;
  mode: 'movie' | 'history';
  language?: LanguageCode;
  movieTitle?: string;
  onClose: () => void;
  onSearchCatalog?: (title: string) => void;
  onOpenMovie?: (title: string) => void;
}

export function CinemaModal({
  theme,
  mode,
  language = 0,
  movieTitle = '',
  onClose,
  onSearchCatalog,
  onOpenMovie,
}: CinemaModalProps) {
  const [items, setItems] = useState<MovieApiItem[]>([]);
  const [source, setSource] = useState<'cache' | 'online' | null>(null);
  const [offlineFallback, setOfflineFallback] = useState(false);
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState<string | null>(null);

  const load = useCallback(
    async (refresh = false) => {
      setLoading(true);
      setError(null);
      try {
        const params = new URLSearchParams();
        params.set('lang', CINEMA_LANG_TAGS[language] ?? 'pt-BR');
        if (mode === 'movie' && movieTitle.trim()) {
          params.set('q', movieTitle.trim());
        }
        if (refresh) params.set('refresh', '1');
        const endpoint = mode === 'movie' ? '/api/discover/tmdb' : '/api/discover/trakt';
        const res = await fetch(`${endpoint}?${params.toString()}`, {
          cache: mode === 'history' ? 'no-store' : 'default',
        });
        const data = (await res.json()) as DiscoverResponse;
        if (!res.ok || !data.ok) {
          setItems([]);
          setSource(null);
          setError(data.error || 'Não foi possível consultar este serviço.');
          return;
        }
        setItems(Array.isArray(data.items) ? data.items : []);
        setSource(data.source ?? 'online');
        setOfflineFallback(Boolean(data.offlineFallback));
      } catch {
        setItems([]);
        setSource(null);
        setError('Falha de conexão com o servidor.');
      } finally {
        setLoading(false);
      }
    },
    [language, mode, movieTitle]
  );

  useEffect(() => {
    void load(false);
  }, [load]);

  const accentFg = theme.accentFg ?? theme.bg;
  const movie = mode === 'movie' ? items[0] : undefined;

  return (
    <div
      className="fixed inset-0 z-[90] flex items-center justify-center p-4"
      style={{ backgroundColor: 'rgba(0, 0, 0, 0.72)' }}
      onClick={onClose}
      role="dialog"
      aria-modal="true"
      aria-label={mode === 'movie' ? 'Ficha do filme (TMDB)' : 'Histórico Trakt'}
    >
      <div
        className="w-full max-w-[600px] max-h-[85vh] rounded-2xl flex flex-col overflow-hidden"
        style={{
          backgroundColor: theme.panel,
          border: `1px solid ${themeHairline(theme)}`,
          color: theme.text,
        }}
        onClick={(e) => e.stopPropagation()}
      >
        <div
          className="flex items-center justify-between gap-2 px-4 py-3 shrink-0"
          style={{ borderBottom: `1px solid ${themeHairline(theme)}` }}
        >
          <div className="flex items-center gap-2 min-w-0">
            {mode === 'movie' ? (
              <Clapperboard size={16} style={{ color: theme.accent }} className="shrink-0" />
            ) : (
              <History size={16} style={{ color: theme.accent }} className="shrink-0" />
            )}
            <span className="font-extrabold text-sm truncate">
              {mode === 'movie' ? 'Ficha do filme · TMDB' : 'Histórico recente · Trakt'}
            </span>
            {source && mode === 'movie' && (
              <span
                className="text-[10px] font-bold uppercase px-2 py-0.5 rounded shrink-0"
                style={{
                  backgroundColor: source === 'cache' ? theme.elevated : rgbToRgba(theme.accent, 0.16),
                  color: source === 'cache' ? theme.text : theme.accent,
                }}
              >
                {offlineFallback ? 'Cache offline' : source === 'cache' ? 'Cache' : 'Online'}
              </span>
            )}
          </div>
          <div className="flex items-center gap-1.5 shrink-0">
            <button
              type="button"
              onClick={() => void load(true)}
              disabled={loading}
              className="flex items-center gap-1 px-2.5 py-1 rounded-lg text-[11px] font-semibold cursor-pointer disabled:opacity-50"
              style={{
                backgroundColor: theme.elevated,
                color: theme.text,
                border: `1px solid ${themeHairline(theme)}`,
              }}
            >
              <RefreshCw size={12} className={loading ? 'animate-spin' : ''} />
              Atualizar
            </button>
            <button
              type="button"
              onClick={onClose}
              aria-label="Fechar"
              className="w-7 h-7 flex items-center justify-center rounded-lg cursor-pointer"
              style={{
                backgroundColor: theme.elevated,
                color: theme.text,
              }}
            >
              <X size={14} />
            </button>
          </div>
        </div>

        <div className="flex-1 min-h-0 overflow-y-auto p-4 kp-scroll">
          {loading ? (
            <div className="py-12 text-center text-xs" style={{ color: theme.muted }}>
              {mode === 'movie' ? 'Consultando TMDB...' : 'Consultando histórico do Trakt...'}
            </div>
          ) : error ? (
            <div className="py-10 text-center space-y-2">
              <div className="text-sm font-semibold">{error}</div>
              {mode === 'movie' && movieTitle && (
                <div className="text-xs" style={{ color: theme.muted }}>
                  Título consultado: {movieTitle}
                </div>
              )}
            </div>
          ) : mode === 'movie' ? (
            movie ? (
              <div className="flex flex-col sm:flex-row gap-4">
                {movie.image ? (
                  <img
                    src={movie.image}
                    alt={movie.title}
                    className="w-36 sm:w-40 aspect-[2/3] rounded-xl object-cover shrink-0 mx-auto sm:mx-0"
                    style={{ backgroundColor: theme.elevated }}
                  />
                ) : (
                  <div
                    className="w-36 sm:w-40 aspect-[2/3] rounded-xl flex items-center justify-center shrink-0 mx-auto sm:mx-0"
                    style={{ backgroundColor: theme.elevated, color: theme.accent }}
                  >
                    <Clapperboard size={42} />
                  </div>
                )}
                <div className="min-w-0 flex-1 flex flex-col gap-2">
                  <div className="text-xl font-extrabold leading-tight">{movie.title}</div>
                  <div className="flex flex-wrap items-center gap-2 text-xs">
                    {movie.subtitle && (
                      <span style={{ color: theme.muted }} className="font-semibold">
                        {movie.subtitle}
                      </span>
                    )}
                    {movie.badge && (
                      <span
                        className="inline-flex items-center gap-1 font-bold px-2 py-0.5 rounded"
                        style={{
                          backgroundColor: rgbToRgba(theme.accent, 0.16),
                          color: theme.accent,
                        }}
                      >
                        <Star size={11} />
                        {movie.badge}
                      </span>
                    )}
                  </div>
                  <p className="text-xs leading-relaxed mt-1" style={{ color: theme.text }}>
                    {movie.desc || 'Sinopse indisponível.'}
                  </p>
                  {onSearchCatalog && (
                    <div className="mt-auto pt-3">
                      <button
                        type="button"
                        onClick={() => {
                          onSearchCatalog(movie.title);
                          onClose();
                        }}
                        className="inline-flex items-center gap-1.5 px-3 py-2 rounded-lg text-xs font-bold cursor-pointer"
                        style={{ backgroundColor: theme.accent, color: accentFg }}
                      >
                        <Search size={13} />
                        Buscar no catálogo IPTV
                      </button>
                    </div>
                  )}
                </div>
              </div>
            ) : (
              <div className="py-10 text-center text-xs" style={{ color: theme.muted }}>
                Nenhum filme encontrado para "{movieTitle}".
              </div>
            )
          ) : items.length === 0 ? (
            <div className="py-10 text-center text-xs" style={{ color: theme.muted }}>
              Histórico vazio.
            </div>
          ) : (
            <div className="space-y-1.5">
              {items.map((row, idx) => (
                <div
                  key={`${row.title}-${row.subtitle}-${idx}`}
                  className="flex items-center justify-between gap-2 px-3 py-2 rounded-xl"
                  style={{
                    backgroundColor: theme.elevated,
                    border: `1px solid ${themeHairline(theme)}`,
                  }}
                >
                  <div className="min-w-0 flex-1">
                    <div className="flex items-center gap-2 min-w-0">
                      <span className="font-bold text-xs truncate">{row.title}</span>
                      {row.badge && (
                        <span
                          className="text-[10px] font-bold px-1.5 py-0.5 rounded shrink-0"
                          style={{
                            backgroundColor: rgbToRgba(theme.accent, 0.16),
                            color: theme.accent,
                          }}
                        >
                          {row.badge}
                        </span>
                      )}
                    </div>
                    <div className="text-[11px] truncate mt-0.5" style={{ color: theme.muted }}>
                      {[row.subtitle, row.desc].filter(Boolean).join(' · ')}
                    </div>
                  </div>
                  <div className="flex items-center gap-1 shrink-0">
                    {onOpenMovie && row.badge !== 'Série' && (
                      <button
                        type="button"
                        onClick={() => onOpenMovie(row.title)}
                        className="px-2 py-1 rounded-lg text-[10px] font-bold cursor-pointer"
                        style={{
                          backgroundColor: theme.panel,
                          color: theme.text,
                          border: `1px solid ${themeHairline(theme)}`,
                        }}
                      >
                        Ficha
                      </button>
                    )}
                    {onSearchCatalog && (
                      <button
                        type="button"
                        onClick={() => {
                          onSearchCatalog(row.title);
                          onClose();
                        }}
                        className="px-2 py-1 rounded-lg text-[10px] font-bold cursor-pointer"
                        style={{ backgroundColor: theme.accent, color: accentFg }}
                      >
                        IPTV
                      </button>
                    )}
                  </div>
                </div>
              ))}
            </div>
          )}
        </div>

        <div
          className="px-4 py-2 text-[10.5px] text-center shrink-0"
          style={{
            color: theme.muted,
            borderTop: `1px solid ${themeHairline(theme)}`,
          }}
        >
          {mode === 'movie'
            ? 'This product uses the TMDB API but is not endorsed or certified by TMDB.'
            : 'Somente leitura · nenhum vídeo é enviado ao Trakt e nada é salvo em cache.'}
        </div>
      </div>
    </div>
  );
}
