import React, { forwardRef, useCallback, useEffect, useImperativeHandle, useRef, useState } from 'react';
import {
  BookOpen,
  Coins,
  Compass,
  Flag,
  Gamepad2,
  Music2,
  Pause,
  Play,
  RefreshCw,
  Search,
  Sparkles,
  Tv,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import { HeaderBar } from './HeaderBar';
import type { R36SButton } from './R36SControls';
import { themeHairline } from './R36SIcons';

export interface DiscoverHubScreenHandle {
  handleButton: (btn: R36SButton) => void;
}

type DiscoverTab = 'deezer' | 'tvmaze' | 'anilist' | 'openf1' | 'games' | 'wiki' | 'currency' | 'lastfm';

interface DiscoverItem {
  id: string;
  title: string;
  subtitle: string;
  badge: string;
  desc: string;
  image?: string;
  url?: string;
  previewUrl?: string;
  rate?: number;
  code?: string;
}

interface DiscoverResponse {
  ok: boolean;
  kind: string;
  query: string;
  source?: 'cache' | 'online';
  offlineFallback?: boolean;
  date?: string;
  items: DiscoverItem[];
  error?: string;
}

interface DiscoverHubScreenProps {
  theme: KpTheme;
  locationLabel: string;
  onBack: () => void;
  onNotify: (msg: string) => void;
}

const TABS: { id: DiscoverTab; label: string; placeholder: string; icon: React.ReactNode }[] = [
  { id: 'deezer', label: 'Deezer', placeholder: 'Buscar música ou artista...', icon: <Music2 size={13} /> },
  { id: 'lastfm', label: 'Last.fm', placeholder: 'Buscar artistas semelhantes a...', icon: <Music2 size={13} /> },
  { id: 'tvmaze', label: 'Séries', placeholder: 'Buscar série no TVmaze...', icon: <Tv size={13} /> },
  { id: 'anilist', label: 'Animes', placeholder: 'Buscar anime (vazio = em alta)...', icon: <Sparkles size={13} /> },
  { id: 'openf1', label: 'F1', placeholder: 'Ano da temporada (ex.: 2025)...', icon: <Flag size={13} /> },
  { id: 'games', label: 'Grátis', placeholder: 'free ou giveaways', icon: <Gamepad2 size={13} /> },
  { id: 'wiki', label: 'Hoje / Wiki', placeholder: 'Buscar na Wikipédia PT...', icon: <BookOpen size={13} /> },
  { id: 'currency', label: 'Moedas', placeholder: 'Base (USD, EUR, BRL)...', icon: <Coins size={13} /> },
];

export const DiscoverHubScreen = forwardRef<DiscoverHubScreenHandle, DiscoverHubScreenProps>(
  function DiscoverHubScreen({ theme, locationLabel, onBack, onNotify }, ref) {
    const [tab, setTab] = useState<DiscoverTab>('deezer');
    const [query, setQuery] = useState('');
    const [gamesKind, setGamesKind] = useState<'free' | 'giveaways'>('giveaways');
    const [currencyBase, setCurrencyBase] = useState<'USD' | 'EUR' | 'BRL'>('USD');
    const [convertAmount, setConvertAmount] = useState('100');
    const [items, setItems] = useState<DiscoverItem[]>([]);
    const [source, setSource] = useState<'cache' | 'online' | null>(null);
    const [offlineFallback, setOfflineFallback] = useState(false);
    const [loading, setLoading] = useState(false);
    const [error, setError] = useState<string | null>(null);
    const [selectedIdx, setSelectedIdx] = useState(0);
    const [previewingId, setPreviewingId] = useState<string | null>(null);
    const audioRef = useRef<HTMLAudioElement | null>(null);
    const requestId = useRef(0);

    const stopPreview = useCallback(() => {
      if (audioRef.current) {
        audioRef.current.pause();
        audioRef.current = null;
      }
      setPreviewingId(null);
    }, []);

    useEffect(() => stopPreview, [stopPreview]);

    const effectiveQuery = useCallback(
      (activeTab: DiscoverTab, typed: string) => {
        if (activeTab === 'games') return gamesKind;
        if (activeTab === 'currency') return currencyBase;
        return typed.trim();
      },
      [gamesKind, currencyBase],
    );

    const fetchTab = useCallback(
      async (activeTab: DiscoverTab, q: string, refresh: boolean) => {
        const id = ++requestId.current;
        setLoading(true);
        setError(null);
        stopPreview();
        setItems([]);
        setSource(null);
        setOfflineFallback(false);
        if (activeTab === 'lastfm' && !q) {
          setLoading(false);
          setError('Informe um artista para descobrir nomes semelhantes.');
          return;
        }
        try {
          const params = new URLSearchParams();
          if (q) params.set('q', q);
          if (refresh) params.set('refresh', '1');
          const res = await fetch(`/api/discover/${activeTab}?${params.toString()}`);
          const body = (await res.json()) as DiscoverResponse;
          if (id !== requestId.current) return;
          if (!res.ok || !body.ok) {
            setItems([]);
            setError(body.error || 'Não foi possível carregar dados deste serviço.');
            setSource(null);
            setOfflineFallback(false);
          } else {
            setItems(body.items || []);
            setSource(body.source || 'online');
            setOfflineFallback(Boolean(body.offlineFallback));
            setSelectedIdx(0);
            if (body.offlineFallback) {
              onNotify('Sem conexão · exibindo cache offline');
            }
          }
        } catch {
          if (id !== requestId.current) return;
          setItems([]);
          setError('Falha de rede ao consultar o servidor.');
          setSource(null);
          setOfflineFallback(false);
        } finally {
          if (id === requestId.current) setLoading(false);
        }
      },
      [onNotify, stopPreview],
    );

    useEffect(() => {
      void fetchTab(tab, effectiveQuery(tab, query), false);
      // eslint-disable-next-line react-hooks/exhaustive-deps
    }, [tab, gamesKind, currencyBase]);

    const togglePreview = useCallback(
      (item: DiscoverItem) => {
        if (!item.previewUrl) return;
        if (previewingId === item.id) {
          stopPreview();
          return;
        }
        stopPreview();
        const audio = new Audio(item.previewUrl);
        audio.onended = () => setPreviewingId(null);
        audio.onerror = () => {
          setPreviewingId(null);
          onNotify('Não foi possível tocar a prévia.');
        };
        audioRef.current = audio;
        setPreviewingId(item.id);
        void audio.play().catch(() => {
          setPreviewingId(null);
          onNotify('Prévia bloqueada pelo navegador.');
        });
      },
      [onNotify, previewingId, stopPreview],
    );

    useImperativeHandle(ref, () => ({
      handleButton: (btn: R36SButton) => {
        const idx = TABS.findIndex((t) => t.id === tab);
        if (btn === 'A') {
          stopPreview();
          onBack();
        } else if (btn === 'L1') {
          setQuery('');
          setTab(TABS[(idx + TABS.length - 1) % TABS.length].id);
        } else if (btn === 'R1') {
          setQuery('');
          setTab(TABS[(idx + 1) % TABS.length].id);
        } else if (btn === 'UP' && items.length) {
          setSelectedIdx((i) => Math.max(0, i - 1));
        } else if (btn === 'DOWN' && items.length) {
          setSelectedIdx((i) => Math.min(items.length - 1, i + 1));
        } else if (btn === 'Y') {
          void fetchTab(tab, effectiveQuery(tab, query), true);
        } else if (btn === 'B' && items[selectedIdx]) {
          if (tab === 'deezer' && items[selectedIdx].previewUrl) {
            togglePreview(items[selectedIdx]);
          }
        }
      },
    }));

    const accentFg = theme.accentFg ?? theme.bg;
    const activeTabMeta = TABS.find((t) => t.id === tab)!;
    const parsedAmount = Number(convertAmount.replace(',', '.')) || 0;
    const showSearch = tab !== 'games' && tab !== 'currency';

    return (
      <div
        className="flex flex-col h-full min-h-0"
        style={{ backgroundColor: theme.bg, color: theme.text }}
      >
        <HeaderBar theme={theme} section="Explorar" location={locationLabel} />

        {/* Tabs */}
        <div
          className="flex items-center gap-1.5 px-3 py-2 overflow-x-auto shrink-0"
          style={{
            backgroundColor: theme.panel,
            borderBottom: `1px solid ${themeHairline(theme)}`,
          }}
        >
          {TABS.map((t) => {
            const active = t.id === tab;
            return (
              <button
                key={t.id}
                type="button"
                onClick={() => {
                  setQuery('');
                  setTab(t.id);
                }}
                className="flex items-center gap-1.5 px-2.5 py-1.5 rounded-lg text-xs font-bold whitespace-nowrap cursor-pointer shrink-0"
                style={
                  active
                    ? { backgroundColor: theme.accent, color: accentFg }
                    : {
                        backgroundColor: theme.elevated,
                        color: theme.muted,
                        border: `1px solid ${themeHairline(theme)}`,
                      }
                }
              >
                {t.icon}
                {t.label}
              </button>
            );
          })}
          <button
            type="button"
            onClick={() => void fetchTab(tab, effectiveQuery(tab, query), true)}
            disabled={loading}
            className="ml-auto flex items-center gap-1 px-2.5 py-1.5 rounded-lg text-xs font-semibold cursor-pointer shrink-0 disabled:opacity-50"
            style={{
              backgroundColor: theme.elevated,
              color: theme.text,
              border: `1px solid ${themeHairline(theme)}`,
            }}
            title="Atualizar dados online"
          >
            <RefreshCw size={12} className={loading ? 'animate-spin' : ''} />
            Atualizar
          </button>
        </div>

        {/* Filter / Search toolbar */}
        <div className="flex flex-wrap items-center gap-2 px-3 py-2 shrink-0">
          {showSearch ? (
            <form
              className="flex items-center gap-2 flex-1 min-w-[200px]"
              onSubmit={(e) => {
                e.preventDefault();
                void fetchTab(tab, effectiveQuery(tab, query), false);
              }}
            >
              <div
                className="flex items-center gap-2 flex-1 px-2.5 py-1.5 rounded-lg"
                style={{
                  backgroundColor: theme.panel,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
              >
                <Search size={13} style={{ color: theme.muted }} />
                <input
                  value={query}
                  onChange={(e) => setQuery(e.target.value)}
                  placeholder={activeTabMeta.placeholder}
                  className="bg-transparent outline-none text-xs flex-1 min-w-0"
                  style={{ color: theme.text }}
                />
              </div>
              <button
                type="submit"
                className="px-3 py-1.5 rounded-lg text-xs font-bold cursor-pointer"
                style={{ backgroundColor: theme.accent, color: accentFg }}
              >
                Buscar
              </button>
            </form>
          ) : tab === 'games' ? (
            <div className="flex items-center gap-1.5">
              {(['giveaways', 'free'] as const).map((g) => (
                <button
                  key={g}
                  type="button"
                  onClick={() => setGamesKind(g)}
                  className="px-3 py-1.5 rounded-lg text-xs font-bold cursor-pointer"
                  style={
                    gamesKind === g
                      ? { backgroundColor: theme.accent, color: accentFg }
                      : { backgroundColor: theme.elevated, color: theme.muted }
                  }
                >
                  {g === 'giveaways' ? 'Brindes ativos (GamerPower)' : 'Jogos Free (FreeToGame)'}
                </button>
              ))}
            </div>
          ) : (
            <div className="flex flex-wrap items-center gap-2">
              {(['USD', 'EUR', 'BRL'] as const).map((b) => (
                <button
                  key={b}
                  type="button"
                  onClick={() => setCurrencyBase(b)}
                  className="px-3 py-1.5 rounded-lg text-xs font-bold cursor-pointer"
                  style={
                    currencyBase === b
                      ? { backgroundColor: theme.accent, color: accentFg }
                      : { backgroundColor: theme.elevated, color: theme.muted }
                  }
                >
                  Base {b}
                </button>
              ))}
              <input
                value={convertAmount}
                onChange={(e) => setConvertAmount(e.target.value)}
                inputMode="decimal"
                className="w-24 px-2.5 py-1.5 rounded-lg text-xs font-mono outline-none"
                style={{
                  backgroundColor: theme.panel,
                  color: theme.text,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
                aria-label="Valor para converter"
              />
            </div>
          )}

          {source && (
            <span
              className="text-[10px] font-bold uppercase px-2 py-1 rounded ml-auto"
              style={{
                backgroundColor: source === 'cache' ? theme.elevated : `${theme.accent}24`,
                color: source === 'cache' ? theme.text : theme.accent,
              }}
            >
              {offlineFallback ? 'Cache offline' : source === 'cache' ? 'Cache local' : 'Online'}
            </span>
          )}
        </div>

        {/* Results */}
        <div className="flex-1 min-h-0 overflow-y-auto px-3 pb-3">
          {loading ? (
            <div className="py-12 text-center text-xs" style={{ color: theme.muted }}>
              Consultando {activeTabMeta.label}...
            </div>
          ) : error ? (
            <div className="py-12 text-center space-y-2">
              <div className="text-sm font-semibold">{error}</div>
              <button
                type="button"
                onClick={() => void fetchTab(tab, effectiveQuery(tab, query), true)}
                className="px-3 py-1.5 rounded-lg text-xs font-bold cursor-pointer"
                style={{ backgroundColor: theme.accent, color: accentFg }}
              >
                Tentar novamente
              </button>
            </div>
          ) : !items.length ? (
            <div className="py-12 text-center text-xs flex flex-col items-center gap-2" style={{ color: theme.muted }}>
              <Compass size={22} />
              <span>Nenhum resultado encontrado.</span>
            </div>
          ) : (
            <div className="grid grid-cols-1 md:grid-cols-2 gap-2">
              {items.map((item, idx) => {
                const isSelected = idx === selectedIdx;
                const isPreviewing = previewingId === item.id;
                const converted =
                  tab === 'currency' && typeof item.rate === 'number' && parsedAmount > 0
                    ? `${(parsedAmount * item.rate).toFixed(2)} ${item.code ?? ''}`
                    : null;
                return (
                  <div
                    key={`${item.id}-${idx}`}
                    onClick={() => setSelectedIdx(idx)}
                    className="flex gap-3 p-2.5 rounded-xl transition-colors cursor-pointer"
                    style={{
                      backgroundColor: theme.panel,
                      border: `1px solid ${isSelected ? theme.accent : themeHairline(theme)}`,
                    }}
                  >
                    {item.image && (
                      <img
                        src={item.image}
                        alt=""
                        loading="lazy"
                        className="w-16 h-16 rounded-lg object-cover shrink-0"
                        style={{ backgroundColor: theme.elevated }}
                        onError={(e) => {
                          (e.currentTarget as HTMLImageElement).style.display = 'none';
                        }}
                      />
                    )}
                    <div className="min-w-0 flex-1 flex flex-col justify-between gap-1">
                      <div>
                        <div className="flex items-start justify-between gap-2">
                          <div className="font-bold text-sm truncate leading-tight">{item.title}</div>
                          {item.badge && (
                            <span
                              className="text-[10px] font-bold px-1.5 py-0.5 rounded shrink-0"
                              style={{ backgroundColor: `${theme.accent}24`, color: theme.accent }}
                            >
                              {item.badge}
                            </span>
                          )}
                        </div>
                        {item.subtitle && (
                          <div className="text-[11px] truncate mt-0.5" style={{ color: theme.muted }}>
                            {item.subtitle}
                          </div>
                        )}
                      </div>

                      {converted ? (
                        <div className="text-xs font-mono font-bold" style={{ color: theme.accent }}>
                          {parsedAmount} {currencyBase} = {converted}
                        </div>
                      ) : (
                        item.desc && (
                          <p className="text-[11px] line-clamp-2 leading-snug" style={{ color: theme.muted }}>
                            {item.desc}
                          </p>
                        )
                      )}

                      {tab === 'deezer' && item.previewUrl && (
                        <button
                          type="button"
                          onClick={(e) => {
                            e.stopPropagation();
                            togglePreview(item);
                          }}
                          className="self-start mt-1 flex items-center gap-1 px-2 py-1 rounded text-[10px] font-bold cursor-pointer"
                          style={{
                            backgroundColor: isPreviewing ? theme.accent : theme.elevated,
                            color: isPreviewing ? accentFg : theme.text,
                          }}
                        >
                          {isPreviewing ? <Pause size={11} /> : <Play size={11} />}
                          {isPreviewing ? 'Pausar prévia' : 'Ouvir prévia 30s'}
                        </button>
                      )}
                    </div>
                  </div>
                );
              })}
            </div>
          )}
        </div>
      </div>
    );
  },
);
