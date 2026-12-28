import React, { useCallback, useEffect, useState } from 'react';
import { Disc3, RefreshCw, UserRound, X } from 'lucide-react';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';
import { tr } from '../i18n';
import { themeHairline } from './R36SIcons';

interface ArtistAlbum {
  name: string;
  year: string;
}

interface ArtistProfileData {
  ok: boolean;
  key: string;
  source: 'cache' | 'online';
  offlineFallback?: boolean;
  name: string;
  genre: string;
  style: string;
  formedYear: string;
  country: string;
  bio: string;
  bioLang: string;
  imageUrl: string | null;
  albums: ArtistAlbum[];
}

interface ArtistProfileModalProps {
  theme: KpTheme;
  language: LanguageCode;
  artistName: string;
  onClose: () => void;
}

export function ArtistProfileModal({
  theme,
  language,
  artistName,
  onClose,
}: ArtistProfileModalProps) {
  const [data, setData] = useState<ArtistProfileData | null>(null);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);
  const [tab, setTab] = useState<'bio' | 'albums'>('bio');
  const [imgFailed, setImgFailed] = useState(false);

  const loadArtist = useCallback(async (refresh: boolean) => {
    setLoading(true);
    setError(null);
    setImgFailed(false);
    try {
      const url = `/api/music/artist?name=${encodeURIComponent(artistName)}&refresh=${refresh ? '1' : '0'}`;
      const res = await fetch(url);
      const body = (await res.json()) as ArtistProfileData & { error?: string };
      if (!res.ok || !body.ok) {
        setError(body.error || tr('Artista não encontrado no TheAudioDB.', language));
        if (!refresh) setData(null);
      } else {
        setData(body);
      }
    } catch {
      setError(tr('Não foi possível consultar o perfil do artista.', language));
    } finally {
      setLoading(false);
    }
  }, [artistName, language]);

  useEffect(() => {
    void loadArtist(false);
  }, [loadArtist]);

  useEffect(() => {
    const onKey = (ev: KeyboardEvent) => {
      if (ev.key === 'Escape' || ev.key === 'Backspace') {
        ev.preventDefault();
        onClose();
      } else if (ev.key === 'x' || ev.key === 'X') {
        setTab((prev) => (prev === 'bio' ? 'albums' : 'bio'));
      } else if (ev.key === 'y' || ev.key === 'Y') {
        void loadArtist(true);
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [onClose, loadArtist]);

  const accentFg = theme.accentFg ?? theme.bg;
  const metaParts = [data?.genre, data?.style].filter(
    (v, i, arr) => Boolean(v) && arr.indexOf(v) === i,
  );
  const originParts = [
    data?.country,
    data?.formedYear ? `${tr('Desde', language)} ${data.formedYear}` : '',
  ].filter(Boolean);

  return (
    <div
      className="fixed inset-0 z-50 flex items-center justify-center p-3"
      style={{ backgroundColor: 'rgba(0,0,0,0.78)' }}
      role="dialog"
      aria-modal="true"
      aria-label={tr('Perfil do artista', language)}
      onClick={onClose}
    >
      <div
        className="w-full max-w-[600px] max-h-[440px] flex flex-col rounded-xl overflow-hidden shadow-2xl"
        style={{
          backgroundColor: theme.bg,
          border: `1px solid ${themeHairline(theme)}`,
          color: theme.text,
        }}
        onClick={(e) => e.stopPropagation()}
      >
        {/* Header */}
        <div
          className="flex items-center justify-between px-4 py-2.5 shrink-0"
          style={{
            backgroundColor: theme.panel,
            borderBottom: `1px solid ${themeHairline(theme)}`,
          }}
        >
          <div className="flex items-center gap-2 min-w-0">
            <UserRound size={16} style={{ color: theme.accent }} />
            <span className="text-xs font-bold uppercase tracking-wider truncate">
              {tr('Perfil do artista', language)}
            </span>
          </div>
          <div className="flex items-center gap-1.5">
            <button
              type="button"
              onClick={() => void loadArtist(true)}
              disabled={loading}
              className="flex items-center gap-1 px-2 py-1 rounded text-[11px] font-semibold cursor-pointer disabled:opacity-50"
              style={{
                backgroundColor: theme.elevated,
                color: theme.text,
                border: `1px solid ${themeHairline(theme)}`,
              }}
              title={tr('Atualizar do TheAudioDB', language)}
            >
              <RefreshCw size={12} className={loading ? 'animate-spin' : ''} />
              {tr('Atualizar', language)}
            </button>
            <button
              type="button"
              onClick={onClose}
              className="p-1 rounded cursor-pointer"
              style={{
                backgroundColor: theme.elevated,
                color: theme.muted,
                border: `1px solid ${themeHairline(theme)}`,
              }}
              aria-label={tr('Fechar', language)}
            >
              <X size={14} />
            </button>
          </div>
        </div>

        {/* Hero */}
        <div className="flex gap-3.5 p-4 shrink-0" style={{ backgroundColor: theme.panel }}>
          <div
            className="w-24 h-24 rounded-xl overflow-hidden shrink-0 flex items-center justify-center"
            style={{
              backgroundColor: theme.elevated,
              border: `1px solid ${themeHairline(theme)}`,
            }}
          >
            {data?.imageUrl && !imgFailed ? (
              <img
                src={data.imageUrl}
                alt={data.name}
                className="w-full h-full object-cover"
                onError={() => setImgFailed(true)}
              />
            ) : (
              <span className="text-3xl font-extrabold" style={{ color: theme.accent }}>
                {(data?.name || artistName || '?').slice(0, 1).toUpperCase()}
              </span>
            )}
          </div>

          <div className="min-w-0 flex-1 flex flex-col justify-center gap-1">
            <h2 className="text-xl font-extrabold truncate leading-tight">
              {data?.name || artistName}
            </h2>
            {metaParts.length > 0 && (
              <div className="text-xs font-semibold truncate" style={{ color: theme.accent }}>
                {metaParts.join(' · ')}
              </div>
            )}
            {originParts.length > 0 && (
              <div className="text-xs truncate" style={{ color: theme.muted }}>
                {originParts.join(' · ')}
              </div>
            )}
            {data && (
              <div className="flex items-center gap-1.5 mt-1">
                <span
                  className="text-[10px] font-bold uppercase px-2 py-0.5 rounded"
                  style={{
                    backgroundColor: data.source === 'cache' ? theme.elevated : `${theme.accent}26`,
                    color: data.source === 'cache' ? theme.text : theme.accent,
                  }}
                >
                  {data.offlineFallback
                    ? tr('Cache offline', language)
                    : data.source === 'cache'
                    ? tr('Cache local', language)
                    : 'TheAudioDB'}
                </span>
                {data.bioLang && (
                  <span
                    className="text-[10px] font-bold uppercase px-2 py-0.5 rounded"
                    style={{ backgroundColor: theme.elevated, color: theme.muted }}
                  >
                    BIO {data.bioLang}
                  </span>
                )}
              </div>
            )}
          </div>
        </div>

        {/* Tabs */}
        <div
          className="flex gap-1.5 px-4 py-2 shrink-0"
          style={{ borderTop: `1px solid ${themeHairline(theme)}`, borderBottom: `1px solid ${themeHairline(theme)}` }}
        >
          <button
            type="button"
            onClick={() => setTab('bio')}
            className="px-3 py-1 rounded text-xs font-bold cursor-pointer"
            style={
              tab === 'bio'
                ? { backgroundColor: theme.accent, color: accentFg }
                : { backgroundColor: theme.elevated, color: theme.muted }
            }
          >
            {tr('Biografia', language)}
          </button>
          <button
            type="button"
            onClick={() => setTab('albums')}
            className="px-3 py-1 rounded text-xs font-bold cursor-pointer flex items-center gap-1"
            style={
              tab === 'albums'
                ? { backgroundColor: theme.accent, color: accentFg }
                : { backgroundColor: theme.elevated, color: theme.muted }
            }
          >
            <Disc3 size={12} />
            {tr('Discografia', language)} ({data?.albums.length ?? 0})
          </button>
        </div>

        {/* Content */}
        <div className="flex-1 min-h-0 overflow-y-auto p-4 text-xs leading-relaxed">
          {loading && !data ? (
            <div className="py-8 text-center" style={{ color: theme.muted }}>
              {tr('Buscando foto, biografia e discografia...', language)}
            </div>
          ) : error && !data ? (
            <div className="py-8 text-center space-y-2">
              <div style={{ color: theme.text }}>{error}</div>
              <button
                type="button"
                onClick={() => void loadArtist(true)}
                className="px-3 py-1.5 rounded text-xs font-bold cursor-pointer"
                style={{ backgroundColor: theme.accent, color: accentFg }}
              >
                {tr('Tentar novamente', language)}
              </button>
            </div>
          ) : tab === 'bio' ? (
            data?.bio ? (
              <p className="whitespace-pre-line" style={{ color: theme.text }}>
                {data.bio}
              </p>
            ) : (
              <div className="py-6 text-center" style={{ color: theme.muted }}>
                {tr('Biografia não disponível para este artista.', language)}
              </div>
            )
          ) : data?.albums.length ? (
            <div className="space-y-1.5">
              {data.albums.map((alb, idx) => (
                <div
                  key={`${alb.name}-${alb.year}-${idx}`}
                  className="flex items-center justify-between gap-2 px-3 py-2 rounded-lg"
                  style={{ backgroundColor: idx % 2 === 0 ? theme.panel : theme.elevated }}
                >
                  <span className="font-semibold truncate">{alb.name}</span>
                  <span className="font-mono text-[11px] shrink-0" style={{ color: theme.accent }}>
                    {alb.year || '—'}
                  </span>
                </div>
              ))}
            </div>
          ) : (
            <div className="py-6 text-center" style={{ color: theme.muted }}>
              {tr('Discografia não disponível no momento.', language)}
            </div>
          )}
        </div>
      </div>
    </div>
  );
}
