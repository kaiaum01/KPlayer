import React, { forwardRef, useCallback, useEffect, useImperativeHandle, useRef, useState } from 'react';
import {
  BookOpen,
  Coins,
  Compass,
  Flag,
  Gamepad2,
  Music2,
  Newspaper,
  Pause,
  Play,
  RefreshCw,
  Search,
  Sparkles,
  Trophy,
  Tv,
  UserRound,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';
import { HeaderBar } from './HeaderBar';
import type { R36SButton } from './R36SControls';
import { themeHairline } from './R36SIcons';
import { ArtistProfileModal } from './ArtistProfileModal';

export interface DiscoverHubScreenHandle {
  handleButton: (btn: R36SButton) => void;
}

export type DiscoverTab =
  | 'news'
  | 'football'
  | 'deezer'
  | 'tvmaze'
  | 'anilist'
  | 'openf1'
  | 'games'
  | 'wiki'
  | 'currency'
  | 'lastfm';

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
  language?: LanguageCode;
  initialTab?: DiscoverTab;
  onOpenNews?: () => void;
  onOpenFootball?: () => void;
  onBack: () => void;
  onNotify: (msg: string) => void;
}

const LANG_TAGS: Record<LanguageCode, string> = {
  0: 'pt-BR',
  1: 'en-US',
  2: 'es-ES',
  3: 'ru-RU',
  4: 'fr-FR',
  5: 'de-DE',
};

type DiscoverText = {
  section: string;
  refresh: string;
  search: string;
  retry: string;
  loading: string;
  empty: string;
  online: string;
  cacheLocal: string;
  cacheOffline: string;
  offlineToast: string;
  networkErr: string;
  genericErr: string;
  lastfmNeedArtist: string;
  previewPlay: string;
  previewPause: string;
  viewArtist: string;
  giveaways: string;
  freeGames: string;
  multiLangTag: string;
  enUpstreamTag: string;
  openNewsBtn: string;
  openFootballBtn: string;
  newsCardDesc: string;
  footballCardDesc: string;
  tabs: Record<DiscoverTab, { label: string; placeholder: string }>;
};

const DISCOVER_I18N: Record<LanguageCode, DiscoverText> = {
  0: {
    section: 'Explorar',
    refresh: 'Atualizar',
    search: 'Buscar',
    retry: 'Tentar novamente',
    loading: 'Consultando {tab}...',
    empty: 'Nenhum resultado encontrado.',
    online: 'Online',
    cacheLocal: 'Cache local',
    cacheOffline: 'Cache offline',
    offlineToast: 'Sem conexão · exibindo cache offline',
    networkErr: 'Falha de rede ao consultar o servidor.',
    genericErr: 'Não foi possível carregar dados deste serviço.',
    lastfmNeedArtist: 'Informe um artista para descobrir nomes semelhantes.',
    previewPlay: 'Ouvir prévia 30s',
    previewPause: 'Pausar prévia',
    viewArtist: 'Ver artista',
    giveaways: 'Brindes ativos (GamerPower)',
    freeGames: 'Jogos Free (FreeToGame)',
    multiLangTag: 'Multi-idioma',
    enUpstreamTag: 'API em EN',
    openNewsBtn: 'Abrir Notícias',
    openFootballBtn: 'Abrir Placar da Bola',
    newsCardDesc: 'Manchetes do dia, categorias, fotos e vídeos agora reunidos dentro do Explorar.',
    footballCardDesc: 'Jogos ao vivo, estatísticas, eventos e escalações agora reunidos dentro do Explorar.',
    tabs: {
      news: { label: 'Notícias', placeholder: '' },
      football: { label: 'Placar', placeholder: '' },
      deezer: { label: 'Deezer', placeholder: 'Buscar música ou artista...' },
      lastfm: { label: 'Last.fm', placeholder: 'Buscar artistas semelhantes a...' },
      tvmaze: { label: 'Séries', placeholder: 'Buscar série no TVmaze...' },
      anilist: { label: 'Animes', placeholder: 'Buscar anime (vazio = em alta)...' },
      openf1: { label: 'F1', placeholder: 'Ano da temporada (ex.: 2025)...' },
      games: { label: 'Grátis', placeholder: 'free ou giveaways' },
      wiki: { label: 'Hoje / Wiki', placeholder: 'Buscar na Wikipédia (PT)...' },
      currency: { label: 'Moedas', placeholder: 'Base (USD, EUR, BRL)...' },
    },
  },
  1: {
    section: 'Discover',
    refresh: 'Refresh',
    search: 'Search',
    retry: 'Try again',
    loading: 'Loading {tab}...',
    empty: 'No results found.',
    online: 'Online',
    cacheLocal: 'Local cache',
    cacheOffline: 'Offline cache',
    offlineToast: 'Offline · showing cached data',
    networkErr: 'Network error contacting server.',
    genericErr: 'Could not load data from this service.',
    lastfmNeedArtist: 'Enter an artist name to find similar artists.',
    previewPlay: 'Play 30s preview',
    previewPause: 'Pause preview',
    viewArtist: 'View artist',
    giveaways: 'Active giveaways (GamerPower)',
    freeGames: 'Free games (FreeToGame)',
    multiLangTag: 'Multi-language',
    enUpstreamTag: 'EN API',
    openNewsBtn: 'Open News',
    openFootballBtn: 'Open Scoreboard',
    newsCardDesc: 'Daily headlines, categories, photos and video clips inside Discover.',
    footballCardDesc: 'Live matches, stats, events and lineups inside Discover.',
    tabs: {
      news: { label: 'News', placeholder: '' },
      football: { label: 'Scores', placeholder: '' },
      deezer: { label: 'Deezer', placeholder: 'Search song or artist...' },
      lastfm: { label: 'Last.fm', placeholder: 'Find artists similar to...' },
      tvmaze: { label: 'Series', placeholder: 'Search show on TVmaze...' },
      anilist: { label: 'Anime', placeholder: 'Search anime (empty = trending)...' },
      openf1: { label: 'F1', placeholder: 'Season year (e.g. 2025)...' },
      games: { label: 'Free', placeholder: 'free or giveaways' },
      wiki: { label: 'Today / Wiki', placeholder: 'Search Wikipedia (EN)...' },
      currency: { label: 'Currency', placeholder: 'Base (USD, EUR, BRL)...' },
    },
  },
  2: {
    section: 'Explorar',
    refresh: 'Actualizar',
    search: 'Buscar',
    retry: 'Reintentar',
    loading: 'Consultando {tab}...',
    empty: 'No se encontraron resultados.',
    online: 'En línea',
    cacheLocal: 'Caché local',
    cacheOffline: 'Caché offline',
    offlineToast: 'Sin conexión · mostrando caché',
    networkErr: 'Error de red al consultar el servidor.',
    genericErr: 'No se pudieron cargar los datos de este servicio.',
    lastfmNeedArtist: 'Ingresa un artista para descubrir similares.',
    previewPlay: 'Escuchar avance 30s',
    previewPause: 'Pausar avance',
    viewArtist: 'Ver artista',
    giveaways: 'Regalos activos (GamerPower)',
    freeGames: 'Juegos gratis (FreeToGame)',
    multiLangTag: 'Multilenguaje',
    enUpstreamTag: 'API en EN',
    openNewsBtn: 'Abrir Noticias',
    openFootballBtn: 'Abrir Marcador',
    newsCardDesc: 'Titulares del día, categorías, fotos y videos integrados en Explorar.',
    footballCardDesc: 'Partidos en vivo, estadísticas, eventos y alineaciones en Explorar.',
    tabs: {
      news: { label: 'Noticias', placeholder: '' },
      football: { label: 'Marcador', placeholder: '' },
      deezer: { label: 'Deezer', placeholder: 'Buscar canción o artista...' },
      lastfm: { label: 'Last.fm', placeholder: 'Artistas similares a...' },
      tvmaze: { label: 'Series', placeholder: 'Buscar serie en TVmaze...' },
      anilist: { label: 'Animes', placeholder: 'Buscar anime (vacío = tendencia)...' },
      openf1: { label: 'F1', placeholder: 'Año de temporada (ej.: 2025)...' },
      games: { label: 'Gratis', placeholder: 'free o giveaways' },
      wiki: { label: 'Hoy / Wiki', placeholder: 'Buscar en Wikipedia (ES)...' },
      currency: { label: 'Monedas', placeholder: 'Base (USD, EUR, BRL)...' },
    },
  },
  3: {
    section: 'Обзор',
    refresh: 'Обновить',
    search: 'Поиск',
    retry: 'Повторить',
    loading: 'Загрузка {tab}...',
    empty: 'Ничего не найдено.',
    online: 'Онлайн',
    cacheLocal: 'Локальный кэш',
    cacheOffline: 'Офлайн кэш',
    offlineToast: 'Нет сети · показан кэш',
    networkErr: 'Ошибка сети при запросе к серверу.',
    genericErr: 'Не удалось загрузить данные.',
    lastfmNeedArtist: 'Укажите исполнителя для поиска похожих.',
    previewPlay: 'Превью 30с',
    previewPause: 'Пауза превью',
    viewArtist: 'Об артисте',
    giveaways: 'Раздачи (GamerPower)',
    freeGames: 'Бесплатные (FreeToGame)',
    multiLangTag: 'Мультиязык',
    enUpstreamTag: 'API на EN',
    openNewsBtn: 'Открыть новости',
    openFootballBtn: 'Открыть счёт',
    newsCardDesc: 'Главные новости, категории, фото и видео внутри раздела Обзор.',
    footballCardDesc: 'Матчи онлайн, статистика, события и составы внутри раздела Обзор.',
    tabs: {
      news: { label: 'Новости', placeholder: '' },
      football: { label: 'Счёт', placeholder: '' },
      deezer: { label: 'Deezer', placeholder: 'Поиск трека или артиста...' },
      lastfm: { label: 'Last.fm', placeholder: 'Похожие исполнители...' },
      tvmaze: { label: 'Сериалы', placeholder: 'Поиск сериала на TVmaze...' },
      anilist: { label: 'Аниме', placeholder: 'Поиск аниме (пусто = тренд)...' },
      openf1: { label: 'F1', placeholder: 'Год сезона (напр. 2025)...' },
      games: { label: 'Игры', placeholder: 'free или giveaways' },
      wiki: { label: 'День / Вики', placeholder: 'Поиск в Википедии (RU)...' },
      currency: { label: 'Валюты', placeholder: 'База (USD, EUR, BRL)...' },
    },
  },
  4: {
    section: 'Explorer',
    refresh: 'Actualiser',
    search: 'Chercher',
    retry: 'Réessayer',
    loading: 'Chargement {tab}...',
    empty: 'Aucun résultat trouvé.',
    online: 'En ligne',
    cacheLocal: 'Cache local',
    cacheOffline: 'Cache hors ligne',
    offlineToast: 'Hors ligne · cache affiché',
    networkErr: 'Erreur réseau vers le serveur.',
    genericErr: 'Impossible de charger ce service.',
    lastfmNeedArtist: 'Saisissez un artiste pour trouver des similaires.',
    previewPlay: 'Extrait 30s',
    previewPause: 'Mettre en pause',
    viewArtist: 'Voir l’artiste',
    giveaways: 'Offres gratuites (GamerPower)',
    freeGames: 'Jeux gratuits (FreeToGame)',
    multiLangTag: 'Multi-langue',
    enUpstreamTag: 'API en EN',
    openNewsBtn: 'Ouvrir les actualités',
    openFootballBtn: 'Ouvrir les scores',
    newsCardDesc: 'Titres du jour, catégories, photos et vidéos intégrés à Explorer.',
    footballCardDesc: 'Matchs en direct, stats, événements et compositions dans Explorer.',
    tabs: {
      news: { label: 'Actualités', placeholder: '' },
      football: { label: 'Scores', placeholder: '' },
      deezer: { label: 'Deezer', placeholder: 'Chercher un titre ou artiste...' },
      lastfm: { label: 'Last.fm', placeholder: 'Artistes similaires à...' },
      tvmaze: { label: 'Séries', placeholder: 'Chercher sur TVmaze...' },
      anilist: { label: 'Animes', placeholder: 'Chercher un anime (vide = tendance)...' },
      openf1: { label: 'F1', placeholder: 'Année (ex. 2025)...' },
      games: { label: 'Gratuits', placeholder: 'free ou giveaways' },
      wiki: { label: 'Jour / Wiki', placeholder: 'Chercher sur Wikipédia (FR)...' },
      currency: { label: 'Devises', placeholder: 'Base (USD, EUR, BRL)...' },
    },
  },
  5: {
    section: 'Entdecken',
    refresh: 'Aktualisieren',
    search: 'Suchen',
    retry: 'Erneut versuchen',
    loading: 'Lade {tab}...',
    empty: 'Keine Ergebnisse gefunden.',
    online: 'Online',
    cacheLocal: 'Lokaler Cache',
    cacheOffline: 'Offline-Cache',
    offlineToast: 'Offline · Cache wird angezeigt',
    networkErr: 'Netzwerkfehler zum Server.',
    genericErr: 'Daten konnten nicht geladen werden.',
    lastfmNeedArtist: 'Künstler eingeben, um ähnliche zu finden.',
    previewPlay: '30s-Vorschau',
    previewPause: 'Vorschau pausieren',
    viewArtist: 'Künstler',
    giveaways: 'Gratis-Aktionen (GamerPower)',
    freeGames: 'Free-to-Play (FreeToGame)',
    multiLangTag: 'Mehrsprachig',
    enUpstreamTag: 'API auf EN',
    openNewsBtn: 'Nachrichten öffnen',
    openFootballBtn: 'Spielstände öffnen',
    newsCardDesc: 'Schlagzeilen, Kategorien, Fotos und Videos direkt in Entdecken.',
    footballCardDesc: 'Live-Spiele, Statistiken, Ereignisse und Aufstellungen in Entdecken.',
    tabs: {
      news: { label: 'News', placeholder: '' },
      football: { label: 'Fußball', placeholder: '' },
      deezer: { label: 'Deezer', placeholder: 'Titel oder Künstler suchen...' },
      lastfm: { label: 'Last.fm', placeholder: 'Ähnliche Künstler wie...' },
      tvmaze: { label: 'Serien', placeholder: 'Serie auf TVmaze suchen...' },
      anilist: { label: 'Anime', placeholder: 'Anime suchen (leer = Trend)...' },
      openf1: { label: 'F1', placeholder: 'Saisonjahr (z. B. 2025)...' },
      games: { label: 'Gratis', placeholder: 'free oder giveaways' },
      wiki: { label: 'Heute / Wiki', placeholder: 'Wikipedia durchsuchen (DE)...' },
      currency: { label: 'Währungen', placeholder: 'Basis (USD, EUR, BRL)...' },
    },
  },
};

const TAB_IDS: { id: DiscoverTab; icon: React.ReactNode; multiLang: boolean }[] = [
  { id: 'news', icon: <Newspaper size={13} />, multiLang: true },
  { id: 'football', icon: <Trophy size={13} />, multiLang: true },
  { id: 'deezer', icon: <Music2 size={13} />, multiLang: true },
  { id: 'lastfm', icon: <Music2 size={13} />, multiLang: true },
  { id: 'tvmaze', icon: <Tv size={13} />, multiLang: false },
  { id: 'anilist', icon: <Sparkles size={13} />, multiLang: false },
  { id: 'openf1', icon: <Flag size={13} />, multiLang: true },
  { id: 'games', icon: <Gamepad2 size={13} />, multiLang: false },
  { id: 'wiki', icon: <BookOpen size={13} />, multiLang: true },
  { id: 'currency', icon: <Coins size={13} />, multiLang: true },
];

export const DiscoverHubScreen = forwardRef<DiscoverHubScreenHandle, DiscoverHubScreenProps>(
  function DiscoverHubScreen(
    { theme, locationLabel, language = 0, initialTab, onOpenNews, onOpenFootball, onBack, onNotify },
    ref,
  ) {
    const [tab, setTab] = useState<DiscoverTab>(initialTab ?? 'news');
    useEffect(() => {
      if (initialTab) setTab(initialTab);
    }, [initialTab]);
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
    const [artistProfileName, setArtistProfileName] = useState<string | null>(null);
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

    const t = DISCOVER_I18N[language] ?? DISCOVER_I18N[0];
    const langTag = LANG_TAGS[language] ?? 'pt-BR';

    const fetchTab = useCallback(
      async (activeTab: DiscoverTab, q: string, refresh: boolean) => {
        const id = ++requestId.current;
        setLoading(true);
        setError(null);
        stopPreview();
        setItems([]);
        setSource(null);
        setOfflineFallback(false);
        if (activeTab === 'news' || activeTab === 'football') {
          setLoading(false);
          return;
        }
        if (activeTab === 'lastfm' && !q) {
          setLoading(false);
          setError(t.lastfmNeedArtist);
          return;
        }
        try {
          const params = new URLSearchParams();
          if (q) params.set('q', q);
          params.set('lang', langTag);
          if (refresh) params.set('refresh', '1');
          const res = await fetch(`/api/discover/${activeTab}?${params.toString()}`);
          const body = (await res.json()) as DiscoverResponse;
          if (id !== requestId.current) return;
          if (!res.ok || !body.ok) {
            setItems([]);
            setError(body.error || t.genericErr);
            setSource(null);
            setOfflineFallback(false);
          } else {
            setItems(body.items || []);
            setSource(body.source || 'online');
            setOfflineFallback(Boolean(body.offlineFallback));
            setSelectedIdx(0);
            if (body.offlineFallback) {
              onNotify(t.offlineToast);
            }
          }
        } catch {
          if (id !== requestId.current) return;
          setItems([]);
          setError(t.networkErr);
          setSource(null);
          setOfflineFallback(false);
        } finally {
          if (id === requestId.current) setLoading(false);
        }
      },
      [langTag, onNotify, stopPreview, t.genericErr, t.lastfmNeedArtist, t.networkErr, t.offlineToast],
    );

    useEffect(() => {
      void fetchTab(tab, effectiveQuery(tab, query), false);
      // eslint-disable-next-line react-hooks/exhaustive-deps
    }, [tab, gamesKind, currencyBase, langTag]);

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
        const idx = TAB_IDS.findIndex((x) => x.id === tab);
        if (btn === 'A') {
          stopPreview();
          onBack();
        } else if (btn === 'L1') {
          setQuery('');
          setTab(TAB_IDS[(idx + TAB_IDS.length - 1) % TAB_IDS.length].id);
        } else if (btn === 'R1') {
          setQuery('');
          setTab(TAB_IDS[(idx + 1) % TAB_IDS.length].id);
        } else if (btn === 'UP' && items.length) {
          setSelectedIdx((i) => Math.max(0, i - 1));
        } else if (btn === 'DOWN' && items.length) {
          setSelectedIdx((i) => Math.min(items.length - 1, i + 1));
        } else if (btn === 'Y') {
          if (tab === 'news') onOpenNews?.();
          else if (tab === 'football') onOpenFootball?.();
          else void fetchTab(tab, effectiveQuery(tab, query), true);
        } else if (btn === 'B') {
          if (tab === 'news') onOpenNews?.();
          else if (tab === 'football') onOpenFootball?.();
          else if (items[selectedIdx]) {
            if (tab === 'deezer' && items[selectedIdx].previewUrl) {
              togglePreview(items[selectedIdx]);
            } else if (tab === 'lastfm' && items[selectedIdx].title) {
              setArtistProfileName(items[selectedIdx].title);
            }
          }
        }
      },
    }));

    const accentFg = theme.accentFg ?? theme.bg;
    const activeTabDef = TAB_IDS.find((x) => x.id === tab)!;
    const activeTabMeta = t.tabs[tab];
    const parsedAmount = Number(convertAmount.replace(',', '.')) || 0;
    const showSearch = tab !== 'news' && tab !== 'football' && tab !== 'games' && tab !== 'currency';
    const isEmbeddedSection = tab === 'news' || tab === 'football';

    return (
      <div
        className="flex flex-col h-full min-h-0"
        style={{ backgroundColor: theme.bg, color: theme.text }}
      >
        <HeaderBar theme={theme} section={t.section} location={locationLabel} />

        {/* Tabs */}
        <div
          className="flex items-center gap-1.5 px-3 py-2 overflow-x-auto shrink-0"
          style={{
            backgroundColor: theme.panel,
            borderBottom: `1px solid ${themeHairline(theme)}`,
          }}
        >
          {TAB_IDS.map((item) => {
            const active = item.id === tab;
            return (
              <button
                key={item.id}
                type="button"
                onClick={() => {
                  setQuery('');
                  setTab(item.id);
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
                {item.icon}
                {t.tabs[item.id].label}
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
            title={t.refresh}
          >
            <RefreshCw size={12} className={loading ? 'animate-spin' : ''} />
            {t.refresh}
          </button>
        </div>

        {/* Filter / Search toolbar */}
        {!isEmbeddedSection && (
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
                {t.search}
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
                  {g === 'giveaways' ? t.giveaways : t.freeGames}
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

          <div className="flex items-center gap-1.5 ml-auto">
            <span
              className="text-[10px] font-bold uppercase px-2 py-1 rounded"
              style={{
                backgroundColor: activeTabDef.multiLang ? `${theme.accent}1f` : theme.elevated,
                color: activeTabDef.multiLang ? theme.accent : theme.muted,
              }}
            >
              {activeTabDef.multiLang ? t.multiLangTag : t.enUpstreamTag}
            </span>
            {source && (
              <span
                className="text-[10px] font-bold uppercase px-2 py-1 rounded"
                style={{
                  backgroundColor: source === 'cache' ? theme.elevated : `${theme.accent}24`,
                  color: source === 'cache' ? theme.text : theme.accent,
                }}
              >
                {offlineFallback ? t.cacheOffline : source === 'cache' ? t.cacheLocal : t.online}
              </span>
            )}
          </div>
        </div>
        )}

        {/* Results */}
        <div className="flex-1 min-h-0 overflow-y-auto px-3 pb-3">
          {isEmbeddedSection ? (
            <div className="pt-3 max-w-2xl mx-auto">
              <div
                className="relative overflow-hidden rounded-2xl p-6 min-h-[240px] flex flex-col justify-end gap-3"
                style={{
                  backgroundColor: theme.panel,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
              >
                <img
                  src={tab === 'news' ? '/assets/banners/banner-news.jpg' : '/assets/banners/banner-football.jpg'}
                  alt=""
                  className="absolute inset-0 w-full h-full object-cover opacity-85"
                />
                <div className="absolute inset-0 bg-gradient-to-r from-black/88 via-black/62 to-black/28" />
                <div className="absolute inset-0 bg-gradient-to-t from-black/82 via-black/20 to-transparent" />
                <div className="relative z-10 space-y-2.5">
                  <div className="flex items-center gap-2 text-xs font-bold uppercase tracking-widest" style={{ color: theme.accent }}>
                    {tab === 'news' ? <Newspaper size={15} /> : <Trophy size={15} />}
                    <span>{t.tabs[tab].label}</span>
                  </div>
                  <h2 className="text-xl font-bold text-white leading-tight">
                    {tab === 'news' ? t.openNewsBtn : t.openFootballBtn}
                  </h2>
                  <p className="text-xs text-white/80 max-w-md leading-relaxed">
                    {tab === 'news' ? t.newsCardDesc : t.footballCardDesc}
                  </p>
                  <button
                    type="button"
                    onClick={() => (tab === 'news' ? onOpenNews?.() : onOpenFootball?.())}
                    className="inline-flex items-center gap-2 px-4 py-2 rounded-xl text-xs font-bold cursor-pointer transition-transform hover:brightness-105"
                    style={{ backgroundColor: theme.accent, color: accentFg }}
                  >
                    {tab === 'news' ? <Newspaper size={14} /> : <Trophy size={14} />}
                    {tab === 'news' ? t.openNewsBtn : t.openFootballBtn}
                  </button>
                </div>
              </div>
            </div>
          ) : loading ? (
            <div className="py-12 text-center text-xs" style={{ color: theme.muted }}>
              {t.loading.replace('{tab}', activeTabMeta.label)}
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
                {t.retry}
              </button>
            </div>
          ) : !items.length ? (
            <div className="py-12 text-center text-xs flex flex-col items-center gap-2" style={{ color: theme.muted }}>
              <Compass size={22} />
              <span>{t.empty}</span>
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
                          {isPreviewing ? t.previewPause : t.previewPlay}
                        </button>
                      )}
                      {tab === 'lastfm' && item.title && (
                        <button
                          type="button"
                          onClick={(e) => {
                            e.stopPropagation();
                            setArtistProfileName(item.title);
                          }}
                          className="self-start mt-1 flex items-center gap-1 px-2 py-1 rounded text-[10px] font-bold cursor-pointer"
                          style={{
                            backgroundColor: isSelected ? theme.accent : theme.elevated,
                            color: isSelected ? accentFg : theme.text,
                          }}
                        >
                          <UserRound size={11} />
                          {t.viewArtist}
                        </button>
                      )}
                    </div>
                  </div>
                );
              })}
            </div>
          )}
        </div>

        {artistProfileName && (
          <ArtistProfileModal
            theme={theme}
            language={language}
            artistName={artistProfileName}
            onClose={() => setArtistProfileName(null)}
          />
        )}
      </div>
    );
  },
);
