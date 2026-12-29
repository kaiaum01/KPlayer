import React, {
  forwardRef,
  useCallback,
  useEffect,
  useImperativeHandle,
  useMemo,
  useRef,
  useState,
} from 'react';
import type {
  EpgChannelGuide,
  IptvCategory,
  IptvChannel,
  IptvSourceKey,
  LanguageCode,
  UserPlaylistSource,
} from '../types';
import type { KpTheme } from '../themes';
import { getRegionForLanguage, tr } from '../i18n';
import { HeaderBar } from './HeaderBar';
import {
  FooterBar,
  ModernBackdrop,
  modernCardStyle,
  modernPanelStyle,
  modernPillStyle,
  rgbToRgba,
  themeHairline,
} from './R36SIcons';
import type { R36SButton } from './R36SControls';
import { CinemaModal } from './CinemaModal';

export interface IptvScreenHandle {
  handleButton: (btn: R36SButton) => void;
  focusSearch: () => void;
  cycleSource: () => void;
  refreshCurrent: () => void;
  openAddUrl: () => void;
}

interface IptvScreenProps {
  theme: KpTheme;
  themeIndex: number;
  language: LanguageCode;
  locationLabel: string;
  toast: string | null;
  notify: (msg: string) => void;
  adultSectionUnlocked: boolean;
  onBackHome: () => void;
  onPlayItem: (item: IptvChannel, sourceLabel: string) => void;
}

const BASE_SOURCES: Array<{ key: IptvSourceKey | 'saimo'; label: string; subtitle: string }> = [
  { key: 'saimo', label: 'Saimo TV', subtitle: 'Canais brasileiros por categoria' },
  { key: 'canais', label: 'IPTV-Org', subtitle: 'Canais por idioma' },
  { key: 'filmes', label: 'Filmes', subtitle: 'Gêneros, coleções e destaques' },
  { key: 'series', label: 'Séries', subtitle: 'Temporadas e episódios' },
  { key: 'usuario', label: 'Usuário', subtitle: 'ports/kplayer/iptv_usuario/ • Teclado' },
];

const ADULT_SOURCE: { key: IptvSourceKey; label: string; subtitle: string } = {
  key: 'adult18',
  label: '+18',
  subtitle: 'PornHub & XVideos (Restrito +18)',
};

const ADULT_PROVIDERS: Array<{
  key: 'pornhub' | 'xvideos';
  name: string;
  apiLabel: string;
  description: string;
}> = [
  {
    key: 'pornhub',
    name: 'PornHub',
    apiLabel: 'Derfirm/pornhub-api',
    description: 'Categorias, destaques semanais/mensais e busca de vídeos',
  },
  {
    key: 'xvideos',
    name: 'XVideos',
    apiLabel: 'xvideos_api',
    description: 'Destaques, melhores do mês, tags populares e busca de vídeos',
  },
];

const VIRTUAL_KB_ROWS: string[][] = [
  ['https://', 'http://', '.m3u8', '.m3u', '.txt', '/', ':', '.', '-', '_'],
  ['1', '2', '3', '4', '5', '6', '7', '8', '9', '0'],
  ['q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p'],
  ['a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', '?'],
  ['z', 'x', 'c', 'v', 'b', 'n', 'm', '&', '=', '%'],
];

type IptvView = 'categories' | 'items' | 'episodes';

interface CategoriesPayload {
  source: IptvSourceKey;
  sourceUrl: string;
  totalCount: number;
  categories: IptvCategory[];
  userPlaylists?: UserPlaylistSource[];
}

export const IptvScreen = forwardRef<IptvScreenHandle, IptvScreenProps>(function IptvScreen(
  {
    theme,
    themeIndex,
    language,
    locationLabel,
    toast,
    notify,
    adultSectionUnlocked,
    onBackHome,
    onPlayItem,
  },
  ref
) {
  const sources = useMemo(
    () => (adultSectionUnlocked ? [...BASE_SOURCES, ADULT_SOURCE] : BASE_SOURCES),
    [adultSectionUnlocked]
  );
  const [sourceIdx, setSourceIdx] = useState<number>(0);
  const [adultProvider, setAdultProvider] = useState<'pornhub' | 'xvideos' | null>(null);
  const [adultProvSelected, setAdultProvSelected] = useState<number>(0);

  useEffect(() => {
    if (!adultSectionUnlocked && sourceIdx >= BASE_SOURCES.length) {
      setSourceIdx(0);
      setAdultProvider(null);
    }
  }, [adultSectionUnlocked, sourceIdx]);

  const activeSource = sources[sourceIdx] ?? sources[0];
  const isAdultChooser = activeSource.key === 'adult18' && adultProvider === null;
  const effectiveSource: IptvSourceKey =
    activeSource.key === 'saimo' ? 'canais' :
      activeSource.key === 'adult18' && adultProvider === 'xvideos' ? 'xvideos' : activeSource.key;

  const [view, setView] = useState<IptvView>('categories');

  // Categories per source+lang (cached client-side to keep tab switches instant)
  const catCacheRef = useRef<Map<string, CategoriesPayload>>(new Map());
  const [allCategories, setCategories] = useState<IptvCategory[]>([]);
  const categories = useMemo(() => effectiveSource === 'canais' ? allCategories.filter((category) => {
    const saimo = category.id.startsWith('br:') || category.id.startsWith('grp:');
    return activeSource.key === 'saimo' ? saimo : !saimo;
  }) : allCategories, [activeSource.key, allCategories, effectiveSource]);
  const [totalSourceCount, setTotalSourceCount] = useState<number>(0);
  const [userPlaylists, setUserPlaylists] = useState<UserPlaylistSource[]>([]);
  const [catSelected, setCatSelected] = useState<number>(0);
  const [catLoading, setCatLoading] = useState<boolean>(false);

  // Active category items (loaded on demand category-by-category, zero cap)
  const itemsCacheRef = useRef<Map<string, IptvChannel[]>>(new Map());
  const [activeCategory, setActiveCategory] = useState<IptvCategory | null>(null);
  const [items, setItems] = useState<IptvChannel[]>([]);
  const [itemSelected, setItemSelected] = useState<number>(0);
  const [itemsLoading, setItemsLoading] = useState<boolean>(false);
  const [itemQuery, setItemQuery] = useState<string>('');
  const [catSearchQuery, setCatSearchQuery] = useState<string>('');
  const [visibleChunk, setVisibleChunk] = useState<number>(120);
  const searchInputRef = useRef<HTMLInputElement | null>(null);
  const catSearchInputRef = useRef<HTMLInputElement | null>(null);

  // Active series episodes (loaded on demand from shard, ALL seasons & ALL episodes)
  const [activeSeries, setActiveSeries] = useState<IptvChannel | null>(null);
  const [episodes, setEpisodes] = useState<IptvChannel[]>([]);
  const [seasons, setSeasons] = useState<number[]>([]);
  const [seasonFilter, setSeasonFilter] = useState<number>(0); // 0 = all seasons
  const [epSelected, setEpSelected] = useState<number>(0);
  const [epLoading, setEpLoading] = useState<boolean>(false);

  // User IPTV keyboard modal & file upload
  const [showKbModal, setShowKbModal] = useState<boolean>(false);
  const [kbName, setKbName] = useState<string>('');
  const [kbUrl, setKbUrl] = useState<string>('https://');
  const [kbSaving, setKbSaving] = useState<boolean>(false);
  const [kbError, setKbError] = useState<string | null>(null);
  const fileUploadRef = useRef<HTMLInputElement | null>(null);

  // Live EPG Guide modal
  const [epgModalChannel, setEpgModalChannel] = useState<IptvChannel | null>(null);
  const [epgGuide, setEpgGuide] = useState<EpgChannelGuide | null>(null);
  const [epgLoading, setEpgLoading] = useState<boolean>(false);

  // Safe in-app embed fallback for +18 videos when direct stream is blocked by browser CORS
  const [adultEmbedModal, setAdultEmbedModal] = useState<{ title: string; embedUrl: string } | null>(null);
  const [adultResolving, setAdultResolving] = useState<boolean>(false);

  // Cinema highlights, TMDB movie sheet & read-only Trakt history (v3.5.2)
  const [cinemaModal, setCinemaModal] = useState<{ mode: 'movie' | 'history'; title?: string } | null>(null);
  const [cinemaHubOpen, setCinemaHubOpen] = useState<boolean>(false);
  const [cinemaItems, setCinemaItems] = useState<Array<{ title: string; subtitle: string; badge: string; desc?: string }>>([]);
  const [cinemaLoading, setCinemaLoading] = useState<boolean>(false);
  const [cinemaError, setCinemaError] = useState<string | null>(null);

  const openCinemaHub = useCallback(async (refresh = false) => {
    setCinemaHubOpen(true);
    setCinemaLoading(true);
    setCinemaError(null);
    try {
      const res = await fetch(`/api/discover/cinema${refresh ? '?refresh=1' : ''}`);
      const data = (await res.json()) as {
        ok?: boolean;
        items?: Array<{ title: string; subtitle: string; badge: string; desc?: string }>;
        error?: string;
      };
      if (!res.ok || !data.ok) {
        setCinemaItems([]);
        setCinemaError(data.error || 'Sem destaques disponíveis no momento.');
      } else {
        setCinemaItems(Array.isArray(data.items) ? data.items : []);
      }
    } catch {
      setCinemaItems([]);
      setCinemaError('Falha de rede ao consultar destaques do Cinema.');
    } finally {
      setCinemaLoading(false);
    }
  }, []);

  // Persistent IPTV Favorites (top-pinned with ★ badge)
  const [iptvFavs, setIptvFavs] = useState<Record<string, boolean>>(() => {
    try {
      const raw = localStorage.getItem('kp_iptv_favs');
      return raw ? (JSON.parse(raw) as Record<string, boolean>) : {};
    } catch {
      return {};
    }
  });

  const favKey = useCallback((ch: IptvChannel) => ch.url || `${ch.group}:${ch.name}`, []);

  const toggleIptvFavorite = useCallback(
    (ch: IptvChannel | undefined) => {
      if (!ch) return;
      const key = favKey(ch);
      setIptvFavs((prev) => {
        const next = { ...prev };
        const added = !next[key];
        if (added) next[key] = true;
        else delete next[key];
        try {
          localStorage.setItem('kp_iptv_favs', JSON.stringify(next));
        } catch {
          // Ignore storage quota errors
        }
        notify(added ? `★ Favoritado: ${ch.name}` : `Removido dos favoritos: ${ch.name}`);
        return next;
      });
    },
    [favKey, notify]
  );

  const openEpgGuide = useCallback(async (ch: IptvChannel) => {
    setEpgModalChannel(ch);
    setEpgGuide(null);
    setEpgLoading(true);
    try {
      const qs = new URLSearchParams({ channel: ch.name });
      if (ch.id) qs.set('tvgId', ch.id);
      const r = await fetch(`/api/iptv/epg?${qs.toString()}`);
      const d = (await r.json()) as EpgChannelGuide;
      setEpgGuide(d);
    } catch {
      setEpgGuide({
        matchedChannel: null,
        now: ch.epgNow ?? null,
        next: ch.epgNext ?? null,
        schedule: [],
      });
    } finally {
      setEpgLoading(false);
    }
  }, []);

  const categoryRequest = useRef(0);
  const loadCategories = useCallback(async (src: IptvSourceKey, force = false) => {
    const request = ++categoryRequest.current;
    const provider = src === 'canais' && activeSource.key === 'saimo' ? 'saimo' : src;
    const apiLang = getRegionForLanguage(language).apiLang;
    const cacheKey = src === 'canais' ? `${provider}:${apiLang}` : src;
    const cached = catCacheRef.current.get(cacheKey);
    if (!force && cached) {
      setCategories(cached.categories);
      setTotalSourceCount(cached.totalCount);
      setUserPlaylists(cached.userPlaylists ?? []);
      setCatLoading(false);
      return;
    }
    setCatLoading(true);
    try {
      const langParam = provider === 'canais' ? `&scope=org&lang=${apiLang}` : '';
      const r = await fetch(`/api/iptv/categories?source=${provider}${langParam}${force ? '&refresh=1' : ''}`);
      const d = (await r.json()) as CategoriesPayload;
      if (request !== categoryRequest.current) return;
      const payload: CategoriesPayload = {
        source: src,
        sourceUrl: d.sourceUrl || '',
        totalCount: Number(d.totalCount ?? 0),
        categories: Array.isArray(d.categories) ? d.categories : [],
        userPlaylists: Array.isArray(d.userPlaylists) ? d.userPlaylists : [],
      };
      catCacheRef.current.set(cacheKey, payload);
      setCategories(payload.categories);
      setTotalSourceCount(payload.totalCount);
      setUserPlaylists(payload.userPlaylists ?? []);
    } catch {
      if (request !== categoryRequest.current) return;
      setCategories([]);
      setTotalSourceCount(0);
    } finally {
      if (request === categoryRequest.current) setCatLoading(false);
    }
  }, [language, activeSource.key]);

  const selectAdultProvider = useCallback((prov: 'pornhub' | 'xvideos') => {
    setAdultProvider(prov);
    setAdultProvSelected(prov === 'xvideos' ? 1 : 0);
    setView('categories');
    setCatSelected(0);
    setActiveCategory(null);
    setActiveSeries(null);
    setItemQuery('');
    setCatSearchQuery('');
  }, []);

  useEffect(() => {
    setView('categories');
    setCatSelected(0);
    setActiveCategory(null);
    setActiveSeries(null);
    setItemQuery('');
    setCatSearchQuery('');
    setAdultProvider(null);
  }, [activeSource.key]);

  useEffect(() => {
    if (activeSource.key === 'adult18' && adultProvider === null) {
      categoryRequest.current++;
      setCategories([]);
      setTotalSourceCount(0);
      setCatLoading(false);
      return;
    }
    setView('categories');
    setCatSelected(0);
    setActiveCategory(null);
    setActiveSeries(null);
    setItemQuery('');
    setCatSearchQuery('');
    loadCategories(effectiveSource, effectiveSource === 'usuario');
  }, [activeSource.key, adultProvider, effectiveSource, loadCategories]);

  const openCategory = useCallback(
    async (cat: IptvCategory, force = false, initialQuery = '') => {
      const cacheKey = `${effectiveSource}:${cat.id}`;
      setActiveCategory(cat);
      setItemSelected(0);
      setItemQuery(initialQuery);
      setVisibleChunk(120);
      setView('items');

      const cached = itemsCacheRef.current.get(cacheKey);
      if (!force && cached) {
        setItems(cached);
        setItemsLoading(false);
        return;
      }
      setItems([]);
      setItemsLoading(true);
      try {
        const r = await fetch(
          `/api/iptv/items?source=${effectiveSource}&category=${encodeURIComponent(cat.id)}${force ? '&refresh=1' : ''}`
        );
        const d = (await r.json()) as { items?: IptvChannel[] };
        const list = Array.isArray(d.items) ? d.items : [];
        itemsCacheRef.current.set(cacheKey, list);
        setItems(list);
      } catch {
        setItems([]);
      } finally {
        setItemsLoading(false);
      }
    },
    [effectiveSource]
  );

  const openSeriesEpisodes = useCallback(async (show: IptvChannel, force = false) => {
    if (!show.letter || !show.shard) return;
    setActiveSeries(show);
    setView('episodes');
    setEpisodes([]);
    setSeasons([]);
    setSeasonFilter(0);
    setEpSelected(0);
    setEpLoading(true);
    try {
      const url =
        `/api/iptv/episodes?letter=${encodeURIComponent(show.letter)}` +
        `&shard=${encodeURIComponent(show.shard)}` +
        `&title=${encodeURIComponent(show.name)}` +
        (force ? '&refresh=1' : '');
      const r = await fetch(url);
      const d = (await r.json()) as { seasons?: number[]; episodes?: IptvChannel[] };
      setSeasons(Array.isArray(d.seasons) ? d.seasons : []);
      setEpisodes(Array.isArray(d.episodes) ? d.episodes : []);
    } catch {
      setEpisodes([]);
      setSeasons([]);
    } finally {
      setEpLoading(false);
    }
  }, []);

  const filteredItems = useMemo(() => {
    const q = itemQuery.trim().toLowerCase();
    const base = !q
      ? items
      : items.filter(
          (it) =>
            it.name.toLowerCase().includes(q) ||
            it.group.toLowerCase().includes(q) ||
            it.id.toLowerCase().includes(q)
        );
    // Top-pin favorited channels while preserving relative order
    const pinned: IptvChannel[] = [];
    const rest: IptvChannel[] = [];
    for (const it of base) {
      if (iptvFavs[favKey(it)]) pinned.push(it);
      else rest.push(it);
    }
    return pinned.length > 0 ? [...pinned, ...rest] : base;
  }, [items, itemQuery, iptvFavs, favKey]);

  const filteredEpisodes = useMemo(() => {
    if (!seasonFilter) return episodes;
    return episodes.filter((ep) => ep.season === seasonFilter);
  }, [episodes, seasonFilter]);

  useEffect(() => {
    if (itemSelected >= filteredItems.length && filteredItems.length > 0) {
      setItemSelected(filteredItems.length - 1);
    }
    if (itemSelected >= visibleChunk - 20) {
      setVisibleChunk((c) => Math.max(c, itemSelected + 80));
    }
  }, [itemSelected, filteredItems.length, visibleChunk]);

  useEffect(() => {
    if (epSelected >= filteredEpisodes.length && filteredEpisodes.length > 0) {
      setEpSelected(filteredEpisodes.length - 1);
    }
  }, [epSelected, filteredEpisodes.length]);

  const activateItem = useCallback(
    async (item: IptvChannel | undefined) => {
      if (!item) return;
      if (item.mediaType === 'series-show') {
        openSeriesEpisodes(item, false);
        return;
      }
      if (!item.url) {
        notify(tr('Nenhum item encontrado', language));
        return;
      }
      if (item.url.startsWith('kplayer-adult://')) {
        const rawSpec = item.url.slice('kplayer-adult://'.length).trim();
        let provider: 'pornhub' | 'xvideos' = adultProvider === 'xvideos' ? 'xvideos' : 'pornhub';
        let videoId = rawSpec;
        if (rawSpec.startsWith('xvideos/') || rawSpec.startsWith('xvideos:')) {
          provider = 'xvideos';
          videoId = rawSpec.slice('xvideos/'.length).trim();
        } else if (rawSpec.startsWith('pornhub/') || rawSpec.startsWith('pornhub:')) {
          provider = 'pornhub';
          videoId = rawSpec.slice('pornhub/'.length).trim();
        }
        if (!/^[a-zA-Z0-9_-]{4,40}$/.test(videoId) || adultResolving) return;
        setAdultResolving(true);
        notify(provider === 'xvideos' ? 'Carregando vídeo XVideos (+18)...' : 'Carregando vídeo PornHub (+18)...');
        try {
          const r = await fetch(
            `/api/iptv/adult/resolve?provider=${provider}&id=${encodeURIComponent(videoId)}`
          );
          const d = (await r.json()) as {
            ok?: boolean;
            streamUrl?: string;
            fallbackUrls?: string[];
            embedUrl?: string;
          };
          if (d.streamUrl && /^https?:\/\//i.test(d.streamUrl)) {
            const fallbackUrls = Array.isArray(d.fallbackUrls)
              ? d.fallbackUrls.filter((u) => typeof u === 'string' && /^https?:\/\//i.test(u))
              : [];
            onPlayItem(
              { ...item, url: d.streamUrl, fallbackUrls },
              provider === 'xvideos' ? '+18 · XVideos' : '+18 · PornHub'
            );
          } else if (d.embedUrl && d.embedUrl.startsWith('https://www.pornhub.com/embed/')) {
            setAdultEmbedModal({ title: item.name, embedUrl: d.embedUrl });
          } else {
            notify('Fluxo +18 indisponível no momento');
          }
        } catch {
          notify('Falha ao resolver vídeo +18');
        } finally {
          setAdultResolving(false);
        }
        return;
      }
      onPlayItem(item, tr(activeSource.label, language));
    },
    [activeSource.label, adultProvider, adultResolving, language, notify, onPlayItem, openSeriesEpisodes]
  );

  // User IPTV URL save via keyboard
  const handleSaveUserUrl = useCallback(async () => {
    const trimmed = kbUrl.trim();
    if (!/^https?:\/\/\S+$/i.test(trimmed)) {
      setKbError('Informe uma URL válida começando com http:// ou https://');
      return;
    }
    setKbSaving(true);
    setKbError(null);
    try {
      const r = await fetch('/api/iptv/user/url', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ name: kbName.trim(), url: trimmed }),
      });
      const d = (await r.json()) as { ok?: boolean; error?: string };
      if (!r.ok || !d.ok) {
        setKbError(d.error || 'Não foi possível salvar a URL.');
        return;
      }
      setShowKbModal(false);
      setKbName('');
      setKbUrl('https://');
      itemsCacheRef.current.clear();
      catCacheRef.current.delete('usuario');
      notify(tr('Lista salva com sucesso', language));
      await loadCategories('usuario', true);
    } catch {
      setKbError('Erro de conexão ao salvar.');
    } finally {
      setKbSaving(false);
    }
  }, [kbName, kbUrl, language, loadCategories, notify]);

  const handleUploadUserFile = useCallback(
    async (files: FileList | null) => {
      if (!files || files.length === 0) return;
      const file = files[0];
      try {
        const content = await file.text();
        const r = await fetch('/api/iptv/user/upload', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ filename: file.name, content }),
        });
        const d = (await r.json()) as { ok?: boolean; error?: string };
        if (!r.ok || !d.ok) {
          notify(d.error || 'Falha ao importar arquivo');
          return;
        }
        itemsCacheRef.current.clear();
        catCacheRef.current.delete('usuario');
        notify(tr('Lista salva com sucesso', language));
        await loadCategories('usuario', true);
      } catch {
        notify('Falha ao ler arquivo');
      } finally {
        if (fileUploadRef.current) fileUploadRef.current.value = '';
      }
    },
    [language, loadCategories, notify]
  );

  const handleRemoveUserPlaylist = useCallback(
    async (pl: UserPlaylistSource) => {
      try {
        const r = await fetch('/api/iptv/user', {
          method: 'DELETE',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ kind: pl.kind, target: pl.target }),
        });
        if (r.ok) {
          itemsCacheRef.current.clear();
          catCacheRef.current.delete('usuario');
          notify(tr('Lista removida', language));
          await loadCategories('usuario', true);
        }
      } catch {
        // Ignore
      }
    },
    [language, loadCategories, notify]
  );

  // R36S D-pad / button navigation handler + contextual Options hooks
  useImperativeHandle(
    ref,
    () => ({
      focusSearch: () => {
        if (isAdultChooser) {
          notify('Escolha PornHub ou XVideos primeiro');
          return;
        }
        if (view === 'items') {
          window.setTimeout(() => searchInputRef.current?.focus(), 60);
        } else if (activeSource.key === 'adult18') {
          window.setTimeout(() => catSearchInputRef.current?.focus(), 60);
        } else {
          const allCat = categories.find((c) => c.id === 'all') ?? categories[0];
          if (allCat) {
            void openCategory(allCat, false, catSearchQuery).then(() => {
              window.setTimeout(() => searchInputRef.current?.focus(), 80);
            });
          } else {
            window.setTimeout(() => catSearchInputRef.current?.focus(), 60);
          }
        }
      },
      cycleSource: () => {
        setSourceIdx((s) => (s + 1) % sources.length);
      },
      refreshCurrent: () => {
        if (isAdultChooser) return;
        if (view === 'episodes' && activeSeries) {
          void openSeriesEpisodes(activeSeries, true);
        } else if (view === 'items' && activeCategory) {
          void openCategory(activeCategory, true, itemQuery);
        } else {
          itemsCacheRef.current.clear();
          void loadCategories(effectiveSource, true);
        }
      },
      openAddUrl: () => {
        setSourceIdx(4);
        setKbError(null);
        setShowKbModal(true);
      },
      handleButton: (btn: R36SButton) => {
        if (cinemaModal) {
          if (btn === 'A') setCinemaModal(null);
          return;
        }
        if (cinemaHubOpen) {
          if (btn === 'A') setCinemaHubOpen(false);
          return;
        }
        if (adultEmbedModal) {
          if (btn === 'A') setAdultEmbedModal(null);
          return;
        }
        if (epgModalChannel) {
          if (btn === 'A') setEpgModalChannel(null);
          return;
        }
        if (showKbModal) {
          if (btn === 'A') setShowKbModal(false);
          return;
        }

        if (btn === 'X') {
          if (view === 'items' && filteredItems[itemSelected]) {
            toggleIptvFavorite(filteredItems[itemSelected]);
          } else {
            setSourceIdx((s) => (s + 1) % sources.length);
          }
          return;
        }

        if (view === 'categories') {
          if (isAdultChooser) {
            if (btn === 'A') {
              onBackHome();
            } else if (btn === 'LEFT') {
              setSourceIdx((s) => (s + sources.length - 1) % sources.length);
            } else if (btn === 'RIGHT') {
              setSourceIdx((s) => (s + 1) % sources.length);
            } else if (btn === 'UP' || btn === 'DOWN') {
              setAdultProvSelected((i) => (i === 0 ? 1 : 0));
            } else if (btn === 'B') {
              selectAdultProvider(adultProvSelected === 1 ? 'xvideos' : 'pornhub');
            }
            return;
          }
          if (btn === 'A') {
            if (activeSource.key === 'adult18' && adultProvider !== null) {
              setAdultProvider(null);
            } else {
              onBackHome();
            }
          } else if (btn === 'LEFT') {
            setSourceIdx((s) => (s + sources.length - 1) % sources.length);
          } else if (btn === 'RIGHT') {
            setSourceIdx((s) => (s + 1) % sources.length);
          } else if (btn === 'UP' && categories.length > 0) {
            setCatSelected((i) => (i + categories.length - 1) % categories.length);
          } else if (btn === 'DOWN' && categories.length > 0) {
            setCatSelected((i) => (i + 1) % categories.length);
          } else if (btn === 'B' && categories[catSelected]) {
            openCategory(categories[catSelected], false);
          } else if (btn === 'Y') {
            itemsCacheRef.current.clear();
            loadCategories(effectiveSource, true);
          }
          return;
        }

        if (view === 'items') {
          const len = filteredItems.length;
          if (btn === 'A') {
            setView('categories');
          } else if (btn === 'LEFT') {
            setSourceIdx((s) => (s + sources.length - 1) % sources.length);
          } else if (btn === 'RIGHT') {
            setSourceIdx((s) => (s + 1) % sources.length);
          } else if (btn === 'UP' && len > 0) {
            setItemSelected((i) => (i + len - 1) % len);
          } else if (btn === 'DOWN' && len > 0) {
            setItemSelected((i) => (i + 1) % len);
          } else if (btn === 'B' && len > 0) {
            void activateItem(filteredItems[itemSelected]);
          } else if (btn === 'Y' && activeCategory) {
            openCategory(activeCategory, true);
          }
          return;
        }

        // view === 'episodes'
        const len = filteredEpisodes.length;
        if (btn === 'A') {
          setView('items');
        } else if (btn === 'LEFT' && seasons.length > 1) {
          const opts = [0, ...seasons];
          const cur = opts.indexOf(seasonFilter);
          setSeasonFilter(opts[(cur + opts.length - 1) % opts.length]);
          setEpSelected(0);
        } else if (btn === 'RIGHT' && seasons.length > 1) {
          const opts = [0, ...seasons];
          const cur = opts.indexOf(seasonFilter);
          setSeasonFilter(opts[(cur + 1) % opts.length]);
          setEpSelected(0);
        } else if (btn === 'UP' && len > 0) {
          setEpSelected((i) => (i + len - 1) % len);
        } else if (btn === 'DOWN' && len > 0) {
          setEpSelected((i) => (i + 1) % len);
        } else if (btn === 'B' && len > 0) {
          const ep = filteredEpisodes[epSelected];
          if (ep) onPlayItem(ep, tr('Séries', language));
        } else if (btn === 'Y' && activeSeries) {
          openSeriesEpisodes(activeSeries, true);
        }
      },
    }),
    [
      adultEmbedModal,
      cinemaModal,
      cinemaHubOpen,
      adultProvider,
      adultProvSelected,
      isAdultChooser,
      effectiveSource,
      epgModalChannel,
      showKbModal,
      view,
      categories,
      catSelected,
      catSearchQuery,
      itemQuery,
      sources.length,
      activeSource.key,
      filteredItems,
      itemSelected,
      activeCategory,
      filteredEpisodes,
      epSelected,
      seasons,
      seasonFilter,
      activeSeries,
      language,
      notify,
      onBackHome,
      openCategory,
      loadCategories,
      selectAdultProvider,
      activateItem,
      onPlayItem,
      openSeriesEpisodes,
      toggleIptvFavorite,
    ]
  );

  const selectedItem = filteredItems[itemSelected];
  const selectedEp = filteredEpisodes[epSelected];
  const visibleItems = filteredItems.slice(0, visibleChunk);

  return (
    <div className="w-full h-full relative overflow-hidden flex flex-col">
      <ModernBackdrop theme={theme} />
      <HeaderBar theme={theme} section={tr('IPTV', language)} location={locationLabel} />

      <input
        ref={fileUploadRef}
        type="file"
        accept=".m3u,.m3u8,.txt"
        className="hidden"
        onChange={(e) => handleUploadUserFile(e.target.files)}
      />

      {/* Responsive Title + Source Tabs Header */}
      <div className="relative z-10 px-4 pt-2 flex flex-wrap items-center justify-between gap-2 shrink-0">
        <div className="flex flex-col leading-tight min-w-0">
          <div className="flex items-baseline gap-2">
            <span style={{ color: theme.text }} className="text-[17px] @min-[520px]:text-[19px] font-extrabold truncate">
              {activeSource.key === 'adult18' && adultProvider
                ? `+18 · ${adultProvider === 'xvideos' ? 'XVideos' : 'PornHub'}`
                : tr(activeSource.label, language)}
            </span>
            {!isAdultChooser && totalSourceCount > 0 && (
              <span style={{ color: theme.accent }} className="text-[11px] font-bold shrink-0">
                {totalSourceCount.toLocaleString('pt-BR')}
              </span>
            )}
          </div>
          <span style={{ color: theme.dim }} className="text-[9.5px] truncate mt-0.5 hidden @min-[480px]:block">
            {activeSource.key === 'adult18'
              ? adultProvider === 'xvideos'
                ? 'xvideos_api (Restrito +18)'
                : adultProvider === 'pornhub'
                ? 'Derfirm/pornhub-api (Restrito +18)'
                : 'Escolha o provedor: PornHub ou XVideos'
              : activeSource.subtitle}
          </span>
        </div>

        {/* Source Tabs: Saimo TV (first) | IPTV-Org | Filmes | Séries | Usuário */}
        <div
          className="flex items-center gap-1 p-1 rounded-xl flex-wrap"
          style={{
            backgroundColor: rgbToRgba(theme.panel, 0.72),
            border: `1px solid ${themeHairline(theme)}`,
          }}
        >
          {sources.map((src, idx) => {
            const active = idx === sourceIdx;
            return (
              <button
                key={src.key}
                type="button"
                onClick={() => setSourceIdx(idx)}
                style={{
                  backgroundColor: active ? theme.accent : 'transparent',
                  color: active ? (theme.accentFg ?? theme.bg) : theme.muted,
                  boxShadow: active ? `0 2px 10px ${rgbToRgba(theme.accent, 0.35)}` : 'none',
                  height: 26,
                  paddingLeft: 11,
                  paddingRight: 11,
                }}
                className="rounded-lg text-[10.5px] @min-[520px]:text-[11px] font-extrabold cursor-pointer transition-all"
              >
                {tr(src.label, language)}
              </button>
            );
          })}
          <button
            type="button"
            onClick={() => void openCinemaHub(false)}
            style={{
              backgroundColor: 'transparent',
              color: theme.accent,
              height: 26,
              paddingLeft: 10,
              paddingRight: 10,
              borderLeft: `1px solid ${themeHairline(theme)}`,
            }}
            className="text-[10.5px] @min-[520px]:text-[11px] font-extrabold cursor-pointer"
          >
            Cinema
          </button>
          <button
            type="button"
            onClick={() => setCinemaModal({ mode: 'history' })}
            style={{
              backgroundColor: 'transparent',
              color: theme.muted,
              height: 26,
              paddingLeft: 10,
              paddingRight: 10,
            }}
            className="text-[10.5px] @min-[520px]:text-[11px] font-extrabold cursor-pointer hover:underline"
          >
            Trakt
          </button>
        </div>
      </div>

      {/* ==================== STEP 1: CATEGORIES VIEW (or +18 PROVIDER CHOOSER) ==================== */}
      {view === 'categories' && (
        <div className="relative z-10 flex-1 min-h-0 px-4 pt-2 pb-3 flex flex-col">
          {isAdultChooser ? (
            <div className="flex-1 min-h-0 flex flex-col justify-center max-w-[660px] w-full mx-auto gap-3">
              <div className="flex items-center justify-between gap-2">
                <div>
                  <div style={{ color: theme.text }} className="text-[16px] font-extrabold">
                    Escolha o catálogo +18
                  </div>
                  <div style={{ color: theme.muted }} className="text-[11.5px] mt-0.5">
                    Selecione PornHub ou XVideos para navegar nas categorias e pesquisar vídeos
                  </div>
                </div>
                <span
                  style={{
                    color: theme.accent,
                    backgroundColor: rgbToRgba(theme.accent, 0.14),
                    border: `1px solid ${rgbToRgba(theme.accent, 0.35)}`,
                  }}
                  className="text-[10.5px] font-extrabold px-2.5 py-1 rounded-md shrink-0"
                >
                  +18
                </span>
              </div>

              <div className="grid grid-cols-1 @min-[480px]:grid-cols-2 gap-3">
                {ADULT_PROVIDERS.map((prov, idx) => {
                  const focus = idx === adultProvSelected;
                  return (
                    <button
                      key={prov.key}
                      type="button"
                      onMouseEnter={() => setAdultProvSelected(idx)}
                      onClick={() => selectAdultProvider(prov.key)}
                      style={{
                        ...modernCardStyle(theme, focus, 14),
                        minHeight: 118,
                      }}
                      className="w-full p-4 flex flex-col justify-between text-left cursor-pointer transition-all"
                    >
                      <div className="flex items-center justify-between gap-2 w-full">
                        <span
                          style={{ color: focus ? theme.accent : theme.text }}
                          className="text-[18px] font-extrabold tracking-tight"
                        >
                          {prov.name}
                        </span>
                        <span
                          style={{
                            color: focus ? theme.bg : theme.accent,
                            backgroundColor: focus ? theme.accent : rgbToRgba(theme.accent, 0.15),
                          }}
                          className="text-[10.5px] font-extrabold px-2.5 py-0.5 rounded-md shrink-0"
                        >
                          Entrar
                        </span>
                      </div>
                      <div className="mt-2 space-y-1">
                        <div style={{ color: theme.muted }} className="text-[11.5px] leading-snug">
                          {prov.description}
                        </div>
                        <div style={{ color: theme.dim }} className="text-[10px] font-semibold">
                          API: {prov.apiLabel}
                        </div>
                      </div>
                    </button>
                  );
                })}
              </div>
            </div>
          ) : (
            <>
              {/* User IPTV actions bar (Keyboard URL + Local folder upload) */}
              {activeSource.key === 'usuario' ? (
                <div className="mb-2 space-y-1.5 shrink-0">
                  <div className="flex flex-wrap items-center gap-2">
                    <button
                      type="button"
                      onClick={() => {
                        setKbError(null);
                        setShowKbModal(true);
                      }}
                      style={{
                        ...modernPillStyle(theme, true),
                        height: 30,
                        paddingLeft: 12,
                        paddingRight: 12,
                      }}
                      className="text-[11px] font-extrabold cursor-pointer shrink-0"
                    >
                      + {tr('Adicionar URL (Teclado)', language)}
                    </button>
                    <button
                      type="button"
                      onClick={() => fileUploadRef.current?.click()}
                      style={{
                        ...modernCardStyle(theme, false, 10),
                        height: 30,
                        paddingLeft: 12,
                        paddingRight: 12,
                        color: theme.text,
                      }}
                      className="text-[11px] font-bold cursor-pointer shrink-0"
                    >
                      + {tr('Arquivo (.m3u)', language)}
                    </button>
                    <div style={{ color: theme.muted }} className="text-[10px] truncate flex-1 text-right hidden @min-[560px]:block">
                      Pasta: ports/kplayer/iptv_usuario/
                    </div>
                  </div>

                  {userPlaylists.length > 0 && (
                    <div className="flex items-center gap-1.5 overflow-x-auto pb-0.5">
                      {userPlaylists.map((pl) => (
                        <div
                          key={`${pl.kind}:${pl.target}`}
                          style={{
                            backgroundColor: rgbToRgba(theme.elevated, 0.9),
                            border: `1px solid ${themeHairline(theme)}`,
                            color: theme.text,
                          }}
                          className="flex items-center gap-1.5 px-2 py-0.5 rounded-md text-[10px] shrink-0"
                        >
                          <span style={{ color: theme.accent }} className="font-bold uppercase text-[9px]">
                            {pl.kind === 'url' ? 'URL' : 'M3U'}
                          </span>
                          <span className="max-w-[140px] truncate">{pl.name}</span>
                          <button
                            type="button"
                            onClick={() => handleRemoveUserPlaylist(pl)}
                            style={{ color: theme.muted }}
                            className="hover:opacity-100 opacity-70 font-bold cursor-pointer pl-0.5"
                            title="Remover"
                          >
                            ×
                          </button>
                        </div>
                      ))}
                    </div>
                  )}
                </div>
              ) : (
                <>
                  {activeSource.key === 'adult18' && adultProvider && (
                    <div className="flex flex-wrap items-center justify-between gap-2 mb-2 shrink-0">
                      <button
                        type="button"
                        onClick={() => setAdultProvider(null)}
                        style={{
                          backgroundColor: rgbToRgba(theme.elevated, 0.9),
                          color: theme.text,
                          border: `1px solid ${themeHairline(theme)}`,
                        }}
                        className="px-2.5 py-1 rounded-lg text-[11.5px] font-bold cursor-pointer shrink-0"
                      >
                        ← Provedores (+18)
                      </button>
                      <div className="flex items-center gap-1.5">
                        {ADULT_PROVIDERS.map((prov) => (
                          <button
                            key={prov.key}
                            type="button"
                            onClick={() => selectAdultProvider(prov.key)}
                            style={{
                              ...modernPillStyle(theme, adultProvider === prov.key),
                              height: 24,
                              paddingLeft: 10,
                              paddingRight: 10,
                            }}
                            className="text-[11px] font-bold cursor-pointer"
                          >
                            {prov.name}
                          </button>
                        ))}
                      </div>
                    </div>
                  )}
                  <form
                    onSubmit={(e) => {
                      e.preventDefault();
                      const q = catSearchQuery.trim();
                      if (activeSource.key === 'adult18' && q) {
                        const provLabel = adultProvider === 'xvideos' ? 'XVideos' : 'PornHub';
                        void openCategory(
                          { id: `search:${q}`, name: `Busca ${provLabel}: ${q}`, count: 30, section: `Busca ${provLabel}` },
                          true,
                          ''
                        );
                        return;
                      }
                      const allCat = categories.find((c) => c.id === 'all') ?? categories[0];
                      if (allCat) void openCategory(allCat, false, q);
                    }}
                    className="flex flex-wrap items-center justify-between mb-2 shrink-0 gap-2"
                  >
                    <span style={{ color: theme.muted }} className="text-[13px] font-bold truncate">
                      {tr('Escolha a categoria', language)} ({categories.length})
                    </span>
                    <div className="flex items-center gap-1.5 w-full @min-[480px]:w-auto">
                      <input
                        ref={catSearchInputRef}
                        type="text"
                        value={catSearchQuery}
                        onChange={(e) => setCatSearchQuery(e.target.value)}
                        placeholder={
                          activeSource.key === 'adult18'
                            ? adultProvider === 'xvideos'
                              ? 'Pesquisar vídeos no XVideos...'
                              : 'Pesquisar vídeos no PornHub...'
                            : activeSource.key === 'series'
                            ? 'Pesquisar série digitando...'
                            : activeSource.key === 'filmes'
                            ? 'Pesquisar filme digitando...'
                            : 'Pesquisar canal de TV digitando...'
                        }
                        style={{
                          backgroundColor: rgbToRgba(theme.elevated, 0.95),
                          color: theme.text,
                          border: `1px solid ${catSearchQuery ? theme.accent : themeHairline(theme)}`,
                        }}
                        className="flex-1 @min-[480px]:w-[220px] @min-[760px]:w-[260px] px-3 py-1.5 rounded-lg text-[12.5px] outline-none"
                      />
                      <button
                        type="submit"
                        style={{ ...modernPillStyle(theme, true), height: 32, paddingLeft: 12, paddingRight: 12 }}
                        className="text-[11.5px] font-extrabold cursor-pointer shrink-0"
                      >
                        Buscar
                      </button>
                    </div>
                  </form>
                </>
              )}

              {catLoading ? (
                <div className="flex-1 flex flex-col items-center justify-center">
                  <div style={{ color: theme.accent }} className="text-[16px] font-bold">
                    {tr('Carregando categorias...', language)}
                  </div>
                </div>
              ) : categories.length === 0 || (activeSource.key === 'usuario' && totalSourceCount === 0) ? (
                <div className="flex-1 flex flex-col items-center justify-center text-center px-6 gap-3">
                  <div>
                    <div style={{ color: theme.text }} className="text-[16px] font-bold">
                      {activeSource.key === 'usuario'
                        ? 'Nenhuma lista do usuário carregada'
                        : tr('Nenhum item encontrado', language)}
                    </div>
                    <div style={{ color: theme.muted }} className="text-[12px] mt-1.5 max-w-[440px]">
                      {activeSource.key === 'usuario'
                        ? 'Adicione uma URL IPTV ou envie um arquivo .m3u / .m3u8.'
                        : tr('Atualize a lista para carregar as categorias disponíveis.', language)}
                    </div>
                  </div>
                  <div className="flex flex-wrap items-center justify-center gap-2">
                    {activeSource.key === 'usuario' ? (
                      <>
                        <button
                          type="button"
                          onClick={() => {
                            setKbError(null);
                            setShowKbModal(true);
                          }}
                          style={{ ...modernPillStyle(theme, true), height: 34, paddingLeft: 14, paddingRight: 14 }}
                          className="text-[12px] font-extrabold cursor-pointer"
                        >
                          + {tr('Adicionar URL (Teclado)', language)}
                        </button>
                        <button
                          type="button"
                          onClick={() => fileUploadRef.current?.click()}
                          style={{
                            ...modernCardStyle(theme, false, 10),
                            height: 34,
                            paddingLeft: 14,
                            paddingRight: 14,
                            color: theme.text,
                          }}
                          className="text-[12px] font-bold cursor-pointer"
                        >
                          + {tr('Arquivo (.m3u)', language)}
                        </button>
                      </>
                    ) : (
                      <button
                        type="button"
                        onClick={() => void loadCategories(effectiveSource, true)}
                        style={{ ...modernPillStyle(theme, true), height: 34, paddingLeft: 16, paddingRight: 16 }}
                        className="text-[12px] font-extrabold cursor-pointer"
                      >
                        {tr('Atualizar lista (Y)', language)}
                      </button>
                    )}
                  </div>
                </div>
              ) : (
                <div className="flex-1 min-h-0 overflow-y-auto kp-scroll pr-1 grid grid-cols-1 @min-[480px]:grid-cols-2 @min-[860px]:grid-cols-3 gap-2 content-start">
                  {categories.map((cat, idx) => {
                    const focus = idx === catSelected;
                    return (
                      <button
                        key={cat.id}
                        type="button"
                        onMouseEnter={() => setCatSelected(idx)}
                        onClick={() => openCategory(cat, false)}
                        style={{
                          ...modernCardStyle(theme, focus, 11),
                          height: 52,
                          borderLeft: focus ? `3px solid ${theme.accent}` : `1px solid ${themeHairline(theme)}`,
                        }}
                        className="w-full px-3.5 flex items-center justify-between text-left cursor-pointer transition-all"
                      >
                        <div className="min-w-0 pr-2">
                          <div
                            style={{ color: focus ? theme.accent : theme.text }}
                            className="text-[14.5px] font-extrabold truncate"
                          >
                            {cat.name}
                          </div>
                          <div style={{ color: theme.muted }} className="text-[10.5px] truncate">
                            {cat.section}
                          </div>
                        </div>
                        <span
                          style={{
                            color: focus ? theme.bg : theme.accent,
                            backgroundColor: focus ? theme.accent : rgbToRgba(theme.accent, 0.14),
                          }}
                          className="text-[12px] font-extrabold px-2.5 py-0.5 rounded-md shrink-0"
                        >
                          {cat.id === 'br:saimo' && !cat.count ? 'Online' : cat.count.toLocaleString('pt-BR')}
                        </span>
                      </button>
                    );
                  })}
                </div>
              )}
            </>
          )}
        </div>
      )}

      {/* ==================== STEP 2: ITEMS IN CATEGORY ==================== */}
      {view === 'items' && (
        <div className="relative z-10 flex-1 min-h-0 px-4 pt-2 pb-3 flex flex-col">
          {/* Breadcrumb + Search bar */}
          <div className="flex flex-wrap items-center justify-between gap-2 mb-2 shrink-0">
            <div className="flex items-center gap-2 min-w-0">
              <button
                type="button"
                onClick={() => setView('categories')}
                style={{
                  backgroundColor: rgbToRgba(theme.elevated, 0.9),
                  color: theme.text,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
                className="px-2.5 py-1 rounded-lg text-[12px] font-bold cursor-pointer shrink-0"
              >
                ← {tr('Categorias', language)}
              </button>
              <span style={{ color: theme.accent }} className="text-[14px] font-extrabold truncate">
                {activeCategory?.name}
              </span>
              <span style={{ color: theme.muted }} className="text-[12px] shrink-0">
                ({filteredItems.length.toLocaleString('pt-BR')})
              </span>
            </div>
            <div className="flex items-center gap-1.5 w-full @min-[480px]:w-auto">
              <input
                ref={searchInputRef}
                type="text"
                value={itemQuery}
                onChange={(e) => {
                  setItemQuery(e.target.value);
                  setItemSelected(0);
                  setVisibleChunk(120);
                }}
                placeholder={
                  activeSource.key === 'adult18'
                    ? 'Filtrar vídeos +18...'
                    : activeSource.key === 'series'
                    ? 'Digite o nome da série...'
                    : activeSource.key === 'filmes'
                    ? 'Digite o nome do filme...'
                    : 'Digite o nome do canal...'
                }
                style={{
                  backgroundColor: rgbToRgba(theme.elevated, 0.95),
                  color: theme.text,
                  border: `1px solid ${itemQuery ? theme.accent : themeHairline(theme)}`,
                }}
                className="flex-1 @min-[480px]:w-[210px] @min-[760px]:w-[260px] px-3 py-1.5 rounded-lg text-[12.5px] outline-none"
              />
              {itemQuery && (
                <button
                  type="button"
                  onClick={() => setItemQuery('')}
                  style={{
                    backgroundColor: rgbToRgba(theme.elevated, 0.9),
                    color: theme.muted,
                    border: `1px solid ${themeHairline(theme)}`,
                  }}
                  className="px-2.5 py-1.5 rounded-lg text-[12px] font-bold cursor-pointer"
                  title="Limpar pesquisa"
                >
                  ×
                </button>
              )}
            </div>
          </div>

          {itemsLoading ? (
            <div className="flex-1 flex flex-col items-center justify-center">
              <div style={{ color: theme.accent }} className="text-[16px] font-bold">
                {tr('Carregando lista...', language)}
              </div>
            </div>
          ) : filteredItems.length === 0 ? (
            <div className="flex-1 flex flex-col items-center justify-center text-center">
              <div style={{ color: theme.muted }} className="text-[16px] font-bold">
                {tr('Nenhum item encontrado', language)}
              </div>
            </div>
          ) : (
            <div className="flex-1 min-h-0 flex flex-col @min-[540px]:flex-row gap-2.5 overflow-hidden">
              {/* Detail Card: compact horizontal bar on narrow screens, sidebar on wider screens */}
              <div
                style={{
                  ...modernPanelStyle(theme, 14),
                }}
                className="p-2.5 @min-[540px]:p-3 flex flex-row @min-[540px]:flex-col items-center gap-2.5 @min-[540px]:gap-0 @min-[540px]:w-[196px] @min-[820px]:w-[230px] @min-[540px]:h-full shrink-0"
              >
                <div
                  style={{ backgroundColor: theme.elevated }}
                  className="w-[62px] h-[48px] @min-[540px]:w-full @min-[540px]:max-w-[164px] @min-[540px]:h-[112px] rounded-lg flex items-center justify-center overflow-hidden p-1 shrink-0"
                >
                  {selectedItem?.logo ? (
                    <img
                      src={selectedItem.logo}
                      alt=""
                      className="max-w-full max-h-full object-contain rounded"
                    />
                  ) : (
                    <span style={{ color: theme.muted }} className="text-[10px] @min-[540px]:text-[12px] text-center">
                      {tr('Sem imagem', language)}
                    </span>
                  )}
                </div>

                <div className="min-w-0 flex-1 @min-[540px]:flex-none @min-[540px]:w-full @min-[540px]:mt-2.5">
                  <div
                    style={{ color: theme.text }}
                    className="text-[12.5px] @min-[540px]:text-[13.5px] font-extrabold @min-[540px]:text-center leading-tight line-clamp-2 @min-[540px]:line-clamp-3 w-full"
                  >
                    {selectedItem?.name}
                  </div>
                  <div style={{ color: theme.accent }} className="text-[10.5px] font-bold truncate @min-[540px]:hidden mt-0.5">
                    {selectedItem?.group || selectedItem?.id || '--'}
                  </div>
                </div>

                <div className="hidden @min-[540px]:block mt-auto w-full space-y-1.5 pt-2">
                  {selectedItem?.epgNow ? (
                    <div
                      style={{
                        backgroundColor: rgbToRgba(theme.elevated, 0.8),
                        border: `1px solid ${themeHairline(theme)}`,
                      }}
                      className="p-2 rounded-lg space-y-1"
                    >
                      <div className="flex items-center justify-between gap-1 text-[9.5px] font-bold">
                        <span style={{ color: theme.accent }}>AGORA</span>
                        <span style={{ color: theme.muted }} className="tabular-nums">
                          {selectedItem.epgNow.startLabel}–{selectedItem.epgNow.stopLabel}
                        </span>
                      </div>
                      <div style={{ color: theme.text }} className="text-[11px] font-bold leading-snug line-clamp-2">
                        {selectedItem.epgNow.title}
                      </div>
                      <div
                        style={{ backgroundColor: rgbToRgba(theme.muted, 0.22) }}
                        className="h-1 rounded-full overflow-hidden"
                      >
                        <div
                          style={{
                            width: `${Math.max(4, Math.min(100, selectedItem.epgNow.progressPct ?? 0))}%`,
                            backgroundColor: theme.accent,
                          }}
                          className="h-full rounded-full"
                        />
                      </div>
                      {selectedItem.epgNext && (
                        <div style={{ color: theme.muted }} className="text-[9.5px] truncate pt-0.5 tabular-nums">
                          A seguir {selectedItem.epgNext.startLabel}: {selectedItem.epgNext.title}
                        </div>
                      )}
                    </div>
                  ) : (
                    <>
                      <div>
                        <div style={{ color: theme.muted }} className="text-[10px]">
                          {tr('Categoria', language)}
                        </div>
                        <div style={{ color: theme.text }} className="text-[11.5px] font-semibold truncate">
                          {selectedItem?.group || '--'}
                        </div>
                      </div>
                      <div>
                        <div style={{ color: theme.muted }} className="text-[10px]">
                          {tr('Detalhes', language)}
                        </div>
                        <div style={{ color: theme.accent }} className="text-[11px] font-bold truncate">
                          {selectedItem?.id || '--'}
                        </div>
                      </div>
                    </>
                  )}
                </div>

                <div className="flex @min-[540px]:flex-col gap-1.5 shrink-0 @min-[540px]:w-full @min-[540px]:mt-2">
                  <button
                    type="button"
                    onClick={() => activateItem(selectedItem)}
                    style={{
                      ...modernPillStyle(theme, true),
                      height: 28,
                    }}
                    className="px-3 @min-[540px]:w-full text-[11px] font-extrabold cursor-pointer shrink-0"
                  >
                    {selectedItem?.mediaType === 'series-show'
                      ? tr('Episódios', language)
                      : tr('Assistir', language)}
                  </button>
                  {selectedItem &&
                    (selectedItem.mediaType === 'live' ||
                      effectiveSource === 'canais' ||
                      activeSource.key === 'usuario') && (
                      <button
                        type="button"
                        onClick={() => openEpgGuide(selectedItem)}
                        style={{
                          ...modernCardStyle(theme, false, 8),
                          height: 26,
                          color: theme.accent,
                        }}
                        className="px-2.5 @min-[540px]:w-full text-[10.5px] font-bold cursor-pointer shrink-0"
                      >
                        Guia EPG
                      </button>
                    )}
                  {selectedItem && activeSource.key === 'filmes' && (
                    <button
                      type="button"
                      onClick={() => setCinemaModal({ mode: 'movie', title: selectedItem.name })}
                      style={{
                        ...modernCardStyle(theme, false, 8),
                        height: 26,
                        color: theme.text,
                      }}
                      className="px-2.5 @min-[540px]:w-full text-[10.5px] font-bold cursor-pointer shrink-0"
                    >
                      Ficha TMDB
                    </button>
                  )}
                </div>
              </div>

              {/* Right Unlimited Scrollable List */}
              <div className="flex-1 min-h-0 overflow-y-auto kp-scroll pr-1 space-y-1.5">
                {visibleItems.map((ch, idx) => {
                  const focus = idx === itemSelected;
                  const canShowEpg =
                    ch.mediaType === 'live' ||
                    effectiveSource === 'canais' ||
                    activeSource.key === 'usuario';
                  return (
                    <div
                      key={`${ch.name}-${idx}`}
                      onMouseEnter={() => setItemSelected(idx)}
                      onClick={() => activateItem(ch)}
                      role="button"
                      tabIndex={0}
                      onKeyDown={(e) => {
                        if (e.key === 'Enter' || e.key === ' ') {
                          e.preventDefault();
                          activateItem(ch);
                        }
                      }}
                      style={{
                        ...modernCardStyle(theme, focus, 10),
                        minHeight: ch.epgNow ? 52 : 42,
                        borderLeft: focus ? `3px solid ${theme.accent}` : `1px solid ${themeHairline(theme)}`,
                      }}
                      className="w-full px-3 py-1.5 flex items-center gap-2.5 text-left cursor-pointer transition-all"
                    >
                      <span
                        style={{ color: focus ? theme.accent : theme.muted }}
                        className="text-[11px] font-bold w-7 shrink-0 tabular-nums"
                      >
                        {idx + 1}
                      </span>
                      <div className="min-w-0 flex-1">
                        <div className="flex items-center justify-between gap-2">
                          <div style={{ color: theme.text }} className="text-[13px] font-bold truncate flex items-center gap-1.5">
                            {iptvFavs[favKey(ch)] && (
                              <span style={{ color: theme.accent }} className="shrink-0" title="Favorito fixado no topo">
                                ★
                              </span>
                            )}
                            <span className="truncate">{ch.name}</span>
                          </div>
                          {ch.epgNow && (
                            <span
                              style={{ color: theme.accent }}
                              className="text-[9.5px] font-bold shrink-0 tabular-nums"
                            >
                              {ch.epgNow.startLabel}–{ch.epgNow.stopLabel}
                            </span>
                          )}
                        </div>
                        {ch.epgNow ? (
                          <div className="mt-0.5 space-y-1">
                            <div style={{ color: theme.muted }} className="text-[10px] truncate">
                              Agora: {ch.epgNow.title}
                            </div>
                            <div
                              style={{ backgroundColor: rgbToRgba(theme.muted, 0.2) }}
                              className="h-[2.5px] rounded-full overflow-hidden"
                            >
                              <div
                                style={{
                                  width: `${Math.max(4, Math.min(100, ch.epgNow.progressPct ?? 0))}%`,
                                  backgroundColor: theme.accent,
                                }}
                                className="h-full rounded-full"
                              />
                            </div>
                          </div>
                        ) : (
                          <div style={{ color: theme.muted }} className="text-[9.5px] truncate">
                            {ch.id || ch.group}
                          </div>
                        )}
                      </div>
                      <button
                        type="button"
                        onClick={(e) => {
                          e.stopPropagation();
                          toggleIptvFavorite(ch);
                        }}
                        style={{
                          color: iptvFavs[favKey(ch)] ? theme.accent : theme.muted,
                        }}
                        className="px-1.5 py-1 text-[13px] leading-none shrink-0 cursor-pointer hover:brightness-125"
                        title={iptvFavs[favKey(ch)] ? 'Remover favorito (X)' : 'Favoritar e fixar no topo (X)'}
                      >
                        {iptvFavs[favKey(ch)] ? '★' : '☆'}
                      </button>
                      {ch.mediaType === 'series-show' ? (
                        <span
                          style={{
                            color: theme.accent,
                            backgroundColor: rgbToRgba(theme.accent, 0.14),
                          }}
                          className="text-[10px] font-bold px-2 py-0.5 rounded shrink-0"
                        >
                          {ch.episodeCount ? `${ch.episodeCount} eps` : 'Ver'}
                        </span>
                      ) : canShowEpg ? (
                        <button
                          type="button"
                          onClick={(e) => {
                            e.stopPropagation();
                            openEpgGuide(ch);
                          }}
                          style={{
                            color: theme.accent,
                            backgroundColor: rgbToRgba(theme.accent, 0.12),
                            border: `1px solid ${rgbToRgba(theme.accent, 0.28)}`,
                          }}
                          className="text-[9.5px] font-bold px-2 py-1 rounded-md shrink-0 cursor-pointer"
                          title="Abrir Guia de Programação (EPG)"
                        >
                          EPG
                        </button>
                      ) : null}
                    </div>
                  );
                })}
                {visibleItems.length < filteredItems.length && (
                  <button
                    type="button"
                    onClick={() => setVisibleChunk((c) => c + 200)}
                    style={{
                      ...modernCardStyle(theme, false, 10),
                      height: 36,
                      color: theme.accent,
                    }}
                    className="w-full text-[11px] font-bold cursor-pointer"
                  >
                    Carregar mais ({visibleItems.length.toLocaleString('pt-BR')} de{' '}
                    {filteredItems.length.toLocaleString('pt-BR')})
                  </button>
                )}
              </div>
            </div>
          )}
        </div>
      )}

      {/* ==================== STEP 3: SERIES EPISODES VIEW ==================== */}
      {view === 'episodes' && (
        <div className="relative z-10 flex-1 min-h-0 px-4 pt-2 pb-3 flex flex-col">
          <div className="flex items-center justify-between gap-2 mb-2 shrink-0">
            <div className="flex items-center gap-2 min-w-0">
              <button
                type="button"
                onClick={() => setView('items')}
                style={{
                  backgroundColor: rgbToRgba(theme.elevated, 0.9),
                  color: theme.text,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
                className="px-2 py-0.5 rounded-md text-[11px] font-bold cursor-pointer shrink-0"
              >
                ← {tr('Séries', language)}
              </button>
              <span style={{ color: theme.accent }} className="text-[13px] font-extrabold truncate">
                {activeSeries?.name}
              </span>
              <span style={{ color: theme.muted }} className="text-[11px] shrink-0">
                ({filteredEpisodes.length} eps)
              </span>
            </div>
          </div>

          {/* Season selector pills */}
          {seasons.length > 0 && (
            <div className="flex items-center gap-1.5 overflow-x-auto pb-1.5 mb-1 shrink-0">
              <button
                type="button"
                onClick={() => {
                  setSeasonFilter(0);
                  setEpSelected(0);
                }}
                style={{
                  ...modernPillStyle(theme, seasonFilter === 0),
                  height: 22,
                  paddingLeft: 10,
                  paddingRight: 10,
                }}
                className="text-[10.5px] font-bold cursor-pointer shrink-0"
              >
                {tr('Todas', language)} ({episodes.length})
              </button>
              {seasons.map((sea) => (
                <button
                  key={sea}
                  type="button"
                  onClick={() => {
                    setSeasonFilter(sea);
                    setEpSelected(0);
                  }}
                  style={{
                    ...modernPillStyle(theme, seasonFilter === sea),
                    height: 22,
                    paddingLeft: 10,
                    paddingRight: 10,
                  }}
                  className="text-[10.5px] font-bold cursor-pointer shrink-0"
                >
                  T{sea}
                </button>
              ))}
            </div>
          )}

          {epLoading ? (
            <div className="flex-1 flex flex-col items-center justify-center">
              <div style={{ color: theme.accent }} className="text-[16px] font-bold">
                {tr('Carregando episódios...', language)}
              </div>
            </div>
          ) : filteredEpisodes.length === 0 ? (
            <div className="flex-1 flex flex-col items-center justify-center">
              <div style={{ color: theme.muted }} className="text-[15px] font-bold">
                {tr('Nenhum episódio encontrado', language)}
              </div>
            </div>
          ) : (
            <div className="flex-1 min-h-0 flex flex-col @min-[540px]:flex-row gap-2.5 overflow-hidden">
              <div
                style={{
                  ...modernPanelStyle(theme, 14),
                }}
                className="p-2.5 @min-[540px]:p-3 flex flex-row @min-[540px]:flex-col items-center gap-2.5 @min-[540px]:gap-0 @min-[540px]:w-[186px] @min-[820px]:w-[220px] @min-[540px]:h-full shrink-0"
              >
                <div
                  style={{ backgroundColor: theme.elevated }}
                  className="w-[56px] h-[44px] @min-[540px]:w-full @min-[540px]:max-w-[152px] @min-[540px]:h-[112px] rounded-lg flex items-center justify-center overflow-hidden p-1 shrink-0"
                >
                  {activeSeries?.logo ? (
                    <img
                      src={activeSeries.logo}
                      alt=""
                      className="max-w-full max-h-full object-contain rounded"
                    />
                  ) : (
                    <span style={{ color: theme.muted }} className="text-[10px] @min-[540px]:text-[12px] text-center">
                      {tr('Sem imagem', language)}
                    </span>
                  )}
                </div>
                <div className="min-w-0 flex-1 @min-[540px]:flex-none @min-[540px]:w-full @min-[540px]:mt-2.5">
                  <div
                    style={{ color: theme.text }}
                    className="text-[12.5px] @min-[540px]:text-[13px] font-extrabold @min-[540px]:text-center line-clamp-2 w-full"
                  >
                    {activeSeries?.name}
                  </div>
                  <div style={{ color: theme.accent }} className="mt-0.5 text-[11px] font-bold @min-[540px]:text-center">
                    {selectedEp?.id || '--'}
                  </div>
                </div>
                <button
                  type="button"
                  onClick={() => selectedEp && onPlayItem(selectedEp, tr('Séries', language))}
                  style={{
                    ...modernPillStyle(theme, true),
                    height: 28,
                  }}
                  className="px-3 @min-[540px]:w-full text-[11px] font-extrabold cursor-pointer shrink-0 @min-[540px]:mt-auto"
                >
                  {tr('Assistir', language)}
                </button>
              </div>

              <div className="flex-1 min-h-0 overflow-y-auto kp-scroll pr-1 space-y-1.5">
                {filteredEpisodes.map((ep, idx) => {
                  const focus = idx === epSelected;
                  return (
                    <button
                      key={`${ep.id}-${idx}`}
                      type="button"
                      onMouseEnter={() => setEpSelected(idx)}
                      onClick={() => onPlayItem(ep, tr('Séries', language))}
                      style={{
                        ...modernCardStyle(theme, focus, 10),
                        height: 38,
                      }}
                      className="w-full px-3 flex items-center justify-between gap-2 text-left cursor-pointer transition-all"
                    >
                      <div className="min-w-0 flex items-center gap-2.5">
                        <span
                          style={{ color: focus ? theme.accent : theme.muted }}
                          className="text-[11px] font-bold w-8 shrink-0"
                        >
                          {idx + 1}
                        </span>
                        <span style={{ color: theme.text }} className="text-[12.5px] font-bold truncate">
                          {ep.name}
                        </span>
                      </div>
                      <span style={{ color: theme.accent }} className="text-[10px] font-bold shrink-0">
                        {ep.id.replace(/^Série\s*•\s*/i, '')}
                      </span>
                    </button>
                  );
                })}
              </div>
            </div>
          )}
        </div>
      )}

      {/* ==================== VIRTUAL KEYBOARD MODAL (IPTV DO USUÁRIO) ==================== */}
      {showKbModal && (
        <div
          style={{ backgroundColor: 'rgba(6, 9, 13, 0.88)' }}
          className="absolute inset-0 z-30 flex items-center justify-center p-3 sm:p-4"
        >
          <div
            style={{
              ...modernPanelStyle(theme, 14),
            }}
            className="w-full max-w-[600px] max-h-full overflow-y-auto p-3.5 flex flex-col gap-2"
          >
            <div className="flex items-center justify-between gap-2">
              <div className="min-w-0">
                <div style={{ color: theme.text }} className="text-[14px] @min-[520px]:text-[15px] font-extrabold truncate">
                  {tr('Teclado IPTV', language)} — {tr('IPTV do Usuário', language)}
                </div>
                <div style={{ color: theme.muted }} className="text-[10.5px]">
                  Digite pelo teclado físico ou clique nas teclas abaixo (salva em iptv_usuario/playlists.txt)
                </div>
              </div>
              <button
                type="button"
                onClick={() => setShowKbModal(false)}
                style={{ color: theme.muted }}
                className="text-[16px] font-bold px-2 cursor-pointer shrink-0"
              >
                ×
              </button>
            </div>

            <div className="grid grid-cols-1 @min-[460px]:grid-cols-3 gap-2">
              <input
                type="text"
                value={kbName}
                onChange={(e) => setKbName(e.target.value)}
                placeholder="Nome (opcional)"
                style={{
                  backgroundColor: theme.elevated,
                  color: theme.text,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
                className="px-2.5 py-1.5 rounded-lg text-[11.5px] outline-none"
              />
              <input
                type="text"
                value={kbUrl}
                onChange={(e) => setKbUrl(e.target.value)}
                placeholder="https://exemplo.com/lista.m3u8"
                autoFocus
                style={{
                  backgroundColor: theme.elevated,
                  color: theme.accent,
                  border: `1px solid ${rgbToRgba(theme.accent, 0.5)}`,
                }}
                className="@min-[460px]:col-span-2 px-2.5 py-1.5 rounded-lg text-[11.5px] font-mono outline-none"
              />
            </div>

            {kbError && <div className="text-[11px] font-semibold text-red-400">{kbError}</div>}

            {/* Interactive Virtual Keyboard */}
            <div className="space-y-1">
              {VIRTUAL_KB_ROWS.map((row, rIdx) => (
                <div key={rIdx} className="grid grid-cols-10 gap-1">
                  {row.map((keyVal) => (
                    <button
                      key={keyVal}
                      type="button"
                      onClick={() => setKbUrl((prev) => prev + keyVal)}
                      style={{
                        backgroundColor: theme.elevated,
                        color: theme.text,
                        border: `1px solid ${themeHairline(theme)}`,
                        height: 27,
                      }}
                      className="rounded-md text-[9.5px] @min-[520px]:text-[10.5px] font-bold cursor-pointer hover:opacity-90 active:scale-95 transition-transform truncate px-0.5"
                    >
                      {keyVal}
                    </button>
                  ))}
                </div>
              ))}
            </div>

            <div className="flex flex-wrap items-center justify-between gap-2 pt-1">
              <div className="flex items-center gap-1.5">
                <button
                  type="button"
                  onClick={() => setKbUrl((prev) => prev.slice(0, -1))}
                  style={{
                    ...modernCardStyle(theme, false, 8),
                    height: 30,
                    color: theme.text,
                  }}
                  className="px-3 text-[11px] font-bold cursor-pointer"
                >
                  ⌫ {tr('Apagar', language)}
                </button>
                <button
                  type="button"
                  onClick={() => setKbUrl('https://')}
                  style={{
                    ...modernCardStyle(theme, false, 8),
                    height: 30,
                    color: theme.muted,
                  }}
                  className="px-3 text-[11px] font-bold cursor-pointer"
                >
                  {tr('Limpar', language)}
                </button>
              </div>
              <div className="flex items-center gap-2">
                <button
                  type="button"
                  onClick={() => setShowKbModal(false)}
                  style={{
                    ...modernCardStyle(theme, false, 8),
                    height: 30,
                    color: theme.muted,
                  }}
                  className="px-3 text-[11px] font-bold cursor-pointer"
                >
                  {tr('Cancelar', language)}
                </button>
                <button
                  type="button"
                  disabled={kbSaving}
                  onClick={handleSaveUserUrl}
                  style={{
                    ...modernPillStyle(theme, true),
                    height: 30,
                  }}
                  className="px-4 text-[11.5px] font-extrabold cursor-pointer disabled:opacity-60"
                >
                  {kbSaving ? '...' : tr('Salvar', language)}
                </button>
              </div>
            </div>
          </div>
        </div>
      )}

      {/* ==================== LIVE EPG GUIDE MODAL ==================== */}
      {epgModalChannel && (
        <div
          style={{ backgroundColor: 'rgba(6, 9, 13, 0.86)' }}
          className="absolute inset-0 z-30 flex items-center justify-center p-3 sm:p-4"
          onClick={() => setEpgModalChannel(null)}
        >
          <div
            onClick={(e) => e.stopPropagation()}
            style={{ ...modernPanelStyle(theme, 14) }}
            className="w-full max-w-[580px] max-h-[86%] flex flex-col overflow-hidden"
          >
            <div
              className="px-3.5 py-2.5 flex items-center justify-between gap-2 shrink-0"
              style={{ borderBottom: `1px solid ${themeHairline(theme)}` }}
            >
              <div className="min-w-0">
                <div style={{ color: theme.accent }} className="text-[10px] font-bold uppercase tracking-wide">
                  Guia de Programação (EPG) · Horário de Brasília
                </div>
                <div style={{ color: theme.text }} className="text-[14px] font-extrabold truncate">
                  {epgModalChannel.name}
                </div>
              </div>
              <div className="flex items-center gap-1.5 shrink-0">
                <button
                  type="button"
                  onClick={() => {
                    const ch = epgModalChannel;
                    setEpgModalChannel(null);
                    activateItem(ch);
                  }}
                  style={{ ...modernPillStyle(theme, true), height: 26, paddingLeft: 10, paddingRight: 10 }}
                  className="text-[10.5px] font-extrabold cursor-pointer"
                >
                  {tr('Assistir', language)}
                </button>
                <button
                  type="button"
                  onClick={() => setEpgModalChannel(null)}
                  style={{ color: theme.muted }}
                  className="text-[17px] font-bold px-2 cursor-pointer"
                >
                  ×
                </button>
              </div>
            </div>

            <div className="flex-1 min-h-0 overflow-y-auto kp-scroll p-3.5 space-y-2.5">
              {epgLoading ? (
                <div className="py-10 text-center text-[12.5px] font-bold" style={{ color: theme.accent }}>
                  Carregando grade ao vivo...
                </div>
              ) : !epgGuide || (!epgGuide.now && epgGuide.schedule.length === 0) ? (
                <div className="py-10 text-center space-y-1">
                  <div style={{ color: theme.text }} className="text-[13px] font-bold">
                    Grade EPG não encontrada para este canal
                  </div>
                  <div style={{ color: theme.muted }} className="text-[11px]">
                    Nem todos os canais regionais ou internacionais possuem guia XMLTV aberto no momento.
                  </div>
                </div>
              ) : (
                <>
                  {epgGuide.now && (
                    <div
                      style={{
                        backgroundColor: rgbToRgba(theme.accent, 0.1),
                        border: `1px solid ${rgbToRgba(theme.accent, 0.35)}`,
                      }}
                      className="p-3 rounded-xl space-y-1.5"
                    >
                      <div className="flex items-center justify-between gap-2 text-[10.5px] font-bold">
                        <span style={{ color: theme.accent }}>NO AR AGORA</span>
                        <span style={{ color: theme.text }} className="tabular-nums">
                          {epgGuide.now.startLabel} – {epgGuide.now.stopLabel}
                        </span>
                      </div>
                      <div style={{ color: theme.text }} className="text-[14px] font-extrabold leading-snug">
                        {epgGuide.now.title}
                      </div>
                      {epgGuide.now.category && (
                        <div style={{ color: theme.accent }} className="text-[10px] font-semibold">
                          {epgGuide.now.category}
                        </div>
                      )}
                      {epgGuide.now.desc && (
                        <p style={{ color: theme.muted }} className="text-[11px] leading-relaxed">
                          {epgGuide.now.desc}
                        </p>
                      )}
                      <div
                        style={{ backgroundColor: rgbToRgba(theme.muted, 0.22) }}
                        className="h-1.5 rounded-full overflow-hidden"
                      >
                        <div
                          style={{
                            width: `${Math.max(4, Math.min(100, epgGuide.now.progressPct ?? 0))}%`,
                            backgroundColor: theme.accent,
                          }}
                          className="h-full rounded-full"
                        />
                      </div>
                    </div>
                  )}

                  {epgGuide.schedule.length > 0 && (
                    <div className="space-y-1.5">
                      <div style={{ color: theme.muted }} className="text-[10.5px] font-bold uppercase tracking-wide">
                        Programação do dia ({epgGuide.schedule.length})
                      </div>
                      {epgGuide.schedule.map((prog, i) => {
                        const isCurrent = epgGuide.now && prog.startMs === epgGuide.now.startMs;
                        return (
                          <div
                            key={`${prog.startMs}-${i}`}
                            style={{
                              backgroundColor: isCurrent
                                ? rgbToRgba(theme.accent, 0.12)
                                : rgbToRgba(theme.elevated, 0.85),
                              border: `1px solid ${isCurrent ? rgbToRgba(theme.accent, 0.35) : themeHairline(theme)}`,
                            }}
                            className="px-3 py-2 rounded-lg flex items-start gap-2.5"
                          >
                            <span
                              style={{ color: isCurrent ? theme.accent : theme.muted }}
                              className="text-[11px] font-bold tabular-nums shrink-0 pt-0.5"
                            >
                              {prog.startLabel}–{prog.stopLabel}
                            </span>
                            <div className="min-w-0 flex-1">
                              <div style={{ color: theme.text }} className="text-[12px] font-bold leading-snug">
                                {prog.title}
                              </div>
                              {prog.desc && (
                                <div style={{ color: theme.muted }} className="text-[10.5px] line-clamp-2 mt-0.5">
                                  {prog.desc}
                                </div>
                              )}
                            </div>
                          </div>
                        );
                      })}
                    </div>
                  )}
                </>
              )}
            </div>
          </div>
        </div>
      )}

      {/* ==================== +18 EMBED FALLBACK MODAL ==================== */}
      {adultEmbedModal &&
        adultEmbedModal.embedUrl.startsWith('https://www.pornhub.com/embed/') && (
          <div
            style={{ backgroundColor: 'rgba(6, 9, 13, 0.9)' }}
            className="absolute inset-0 z-30 flex items-center justify-center p-3 sm:p-4"
            onClick={() => setAdultEmbedModal(null)}
          >
            <div
              onClick={(e) => e.stopPropagation()}
              style={{ ...modernPanelStyle(theme, 14) }}
              className="w-full max-w-[680px] max-h-[90%] flex flex-col overflow-hidden"
            >
              <div
                className="px-3.5 py-2.5 flex items-center justify-between gap-2 shrink-0"
                style={{ borderBottom: `1px solid ${themeHairline(theme)}` }}
              >
                <div className="min-w-0">
                  <div className="text-[10px] font-extrabold uppercase tracking-wide text-rose-400">
                    +18 · Derfirm/pornhub-api
                  </div>
                  <div style={{ color: theme.text }} className="text-[13.5px] font-extrabold truncate">
                    {adultEmbedModal.title}
                  </div>
                </div>
                <button
                  type="button"
                  onClick={() => setAdultEmbedModal(null)}
                  style={{ ...modernPillStyle(theme, true), height: 26, paddingLeft: 10, paddingRight: 10 }}
                  className="text-[10.5px] font-extrabold cursor-pointer shrink-0"
                >
                  A • {tr('Fechar', language)}
                </button>
              </div>
              <div className="relative w-full aspect-video bg-black shrink-0">
                <iframe
                  src={adultEmbedModal.embedUrl}
                  title={adultEmbedModal.title}
                  sandbox="allow-scripts allow-same-origin allow-presentation"
                  allow="autoplay; fullscreen"
                  allowFullScreen
                  referrerPolicy="no-referrer"
                  className="w-full h-full border-0"
                />
              </div>
            </div>
          </div>
        )}

      {cinemaHubOpen && (
        <div
          className="fixed inset-0 z-[85] flex items-center justify-center p-4"
          style={{ backgroundColor: 'rgba(0, 0, 0, 0.72)' }}
          onClick={() => setCinemaHubOpen(false)}
          role="dialog"
          aria-modal="true"
          aria-label="Cinema · Destaques IPTV"
        >
          <div
            className="w-full max-w-[640px] max-h-[85vh] rounded-2xl flex flex-col overflow-hidden"
            style={{ ...modernPanelStyle(theme, 14), color: theme.text }}
            onClick={(e) => e.stopPropagation()}
          >
            <div
              className="px-4 py-3 flex items-center justify-between gap-2 shrink-0"
              style={{ borderBottom: `1px solid ${themeHairline(theme)}` }}
            >
              <div>
                <div style={{ color: theme.accent }} className="text-[10px] font-extrabold uppercase tracking-wider">
                  Cinema
                </div>
                <div className="text-sm font-extrabold">Em destaque no catálogo IPTV</div>
              </div>
              <div className="flex items-center gap-1.5">
                <button
                  type="button"
                  onClick={() => void openCinemaHub(true)}
                  style={{ ...modernCardStyle(theme, false, 8), height: 26, color: theme.text }}
                  className="px-2.5 text-[10.5px] font-bold cursor-pointer"
                >
                  Atualizar
                </button>
                <button
                  type="button"
                  onClick={() => setCinemaHubOpen(false)}
                  style={{ ...modernPillStyle(theme, true), height: 26, paddingLeft: 10, paddingRight: 10 }}
                  className="text-[10.5px] font-extrabold cursor-pointer"
                >
                  A • {tr('Fechar', language)}
                </button>
              </div>
            </div>
            <div className="flex-1 min-h-0 overflow-y-auto p-3 kp-scroll space-y-1.5">
              {cinemaLoading ? (
                <div className="py-10 text-center text-xs" style={{ color: theme.muted }}>
                  Carregando destaques do catálogo...
                </div>
              ) : cinemaError ? (
                <div className="py-10 text-center text-xs" style={{ color: theme.muted }}>
                  {cinemaError}
                </div>
              ) : cinemaItems.length === 0 ? (
                <div className="py-10 text-center text-xs" style={{ color: theme.muted }}>
                  Nenhum destaque encontrado.
                </div>
              ) : (
                cinemaItems.map((movie, idx) => (
                  <div
                    key={`${movie.title}-${idx}`}
                    className="flex items-center justify-between gap-2 px-3 py-2 rounded-xl"
                    style={{ ...modernCardStyle(theme, false, 10) }}
                  >
                    <div className="min-w-0 flex-1">
                      <div className="flex items-center gap-2">
                        <span className="text-xs font-bold truncate">{movie.title}</span>
                        {movie.badge && (
                          <span
                            className="text-[10px] font-bold px-1.5 py-0.5 rounded shrink-0"
                            style={{ backgroundColor: rgbToRgba(theme.accent, 0.16), color: theme.accent }}
                          >
                            {movie.badge}
                          </span>
                        )}
                      </div>
                      <div className="text-[10.5px] truncate" style={{ color: theme.muted }}>
                        {movie.subtitle}
                      </div>
                    </div>
                    <div className="flex items-center gap-1 shrink-0">
                      <button
                        type="button"
                        onClick={() => setCinemaModal({ mode: 'movie', title: movie.title })}
                        style={{ ...modernCardStyle(theme, false, 8), color: theme.text }}
                        className="px-2 py-1 text-[10px] font-bold cursor-pointer"
                      >
                        Ficha
                      </button>
                      <button
                        type="button"
                        onClick={() => {
                          setCinemaHubOpen(false);
                          setSourceIdx(2);
                          setCatSearchQuery(movie.title);
                          setItemQuery(movie.title);
                        }}
                        style={{ ...modernPillStyle(theme, true) }}
                        className="px-2.5 py-1 text-[10px] font-bold cursor-pointer"
                      >
                        Buscar
                      </button>
                    </div>
                  </div>
                ))
              )}
            </div>
          </div>
        </div>
      )}

      {cinemaModal && (
        <CinemaModal
          theme={theme}
          mode={cinemaModal.mode}
          language={language}
          movieTitle={cinemaModal.title}
          onClose={() => setCinemaModal(null)}
          onOpenMovie={(title) => setCinemaModal({ mode: 'movie', title })}
          onSearchCatalog={(title) => {
            setCinemaHubOpen(false);
            setSourceIdx(2);
            setCatSearchQuery(title);
            setItemQuery(title);
          }}
        />
      )}

      <FooterBar
        theme={theme}
        themeIndex={themeIndex}
        toast={toast}
        hints={[
          { key: 'DIR', label: tr('Navegar', language) },
          {
            key: 'B',
            label:
              view === 'categories'
                ? tr('Abrir', language)
                : view === 'items' && activeSource.key === 'series'
                  ? tr('Episódios', language)
                  : tr('Assistir', language),
          },
          { key: 'X', label: tr('Alternar', language) },
          { key: 'Y', label: tr('Atualizar', language) },
          {
            key: 'A',
            label:
              view === 'episodes'
                ? tr('Séries', language)
                : view === 'items'
                  ? tr('Categorias', language)
                  : tr('Voltar', language),
          },
        ]}
      />
    </div>
  );
});
