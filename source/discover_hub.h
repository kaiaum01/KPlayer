/* Native Explorar hub backed by awesome_apis.py. */
#define DISCOVER_MAX_ITEMS 24

typedef struct {
  char title[104];
  char subtitle[104];
  char badge[44];
  char desc[1204];
} DiscoverItemNative;

enum {
  DISCOVER_LASTFM = 1,
  DISCOVER_NEWS_TAB = 8,
  DISCOVER_FOOTBALL_TAB = 9,
  DISCOVER_TABS = 10,
  DISCOVER_MOVIE = 10,
  DISCOVER_HISTORY,
  DISCOVER_CINEMA
};
static void iptv_catalog_search(const char *title, bool known_title);
static void news_open_from(int return_mode);
static void football_open_from(int return_mode);
static int cinema_parent;
static char discover_artist_name[128], discover_movie_name[512];
static FILE *discover_private;
static SDL_Texture *discover_poster;
static SDL_Rect discover_poster_src;

static void discover_clear_poster(void) {
  if (discover_poster) SDL_DestroyTexture(discover_poster);
  discover_poster = NULL;
}
static const char *const DISCOVER_API_IDS[DISCOVER_TABS] = {
    "deezer", "lastfm", "tvmaze", "anilist", "openf1", "games", "wiki", "currency", "news", "football"};
static const char *const DISCOVER_TAB_LABELS[DISCOVER_TABS] = {
    "Deezer", "Last.fm", "Séries", "Animes", "F1", "Grátis", "Hoje", "Moedas", "Notícias", "Placar"};
static const char *const DISCOVER_DEFAULT_QUERY[DISCOVER_TABS] = {
    "", "", "dark", "", "", "giveaways", "", "USD", "", ""};
static const char *discover_lang_tag(void) {
  static const char *const tags[6] = {"pt-BR", "en-US", "es-ES", "ru-RU", "fr-FR", "de-DE"};
  return (language >= 0 && language < 6) ? tags[language] : "pt-BR";
}

static int discover_return_mode = 3;
static int discover_tab;
static int discover_sel;
static bool discover_loading;
static bool discover_pending;
static char discover_source[20];
static char discover_error[160];
static DiscoverItemNative discover_items[DISCOVER_MAX_ITEMS];
static int discover_count;

static bool discover_load_tsv(void) {
  FILE *fp = discover_private ? discover_private : fopen("midias/.discover/current.tsv", "r");
  if (!fp) return false;
  rewind(fp);
  char line[4096];
  discover_count = 0;
  discover_source[0] = 0;
  while (fgets(line, sizeof(line), fp)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!strncmp(line, "#DISCOVER\t", 10)) {
      char *p = line + 10;
      char *src = strchr(p, '\t');
      if (src) {
        src++;
        char *end = strchr(src, '\t');
        if (end) *end = 0;
        snprintf(discover_source, sizeof(discover_source), "%.19s", src);
      }
      continue;
    }
    if (!line[0] || discover_count >= DISCOVER_MAX_ITEMS) continue;
    char *fields[5] = {0};
    int n = 0;
    char *p = line;
    while (n < 5 && p) {
      fields[n++] = p;
      char *tab = strchr(p, '\t');
      if (!tab) break;
      *tab = 0;
      p = tab + 1;
    }
    if (n >= 1 && fields[0][0]) {
      DiscoverItemNative *it = &discover_items[discover_count++];
      snprintf(it->title, sizeof(it->title), "%.103s", fields[0]);
      snprintf(it->subtitle, sizeof(it->subtitle), "%.103s", n >= 2 && fields[1] ? fields[1] : "");
      snprintf(it->badge, sizeof(it->badge), "%.43s", n >= 3 && fields[2] ? fields[2] : "");
      snprintf(it->desc, sizeof(it->desc), "%.1203s", n >= 4 ? fields[3] : "");
      if (discover_tab == DISCOVER_MOVIE && n == 5 && strlen(fields[4]) == 24 &&
          strspn(fields[4], "0123456789abcdef") == 24) {
        char path[80];
        snprintf(path, sizeof(path), "midias/.discover/%.24s.img", fields[4]);
        discover_poster = profile_texture(path, &discover_poster_src, 512);
      }
    }
  }
  if (!discover_private) fclose(fp);
  discover_sel = 0;
  return discover_count > 0;
}

static void discover_fetch(bool force_refresh) {
  if (discover_tab == DISCOVER_NEWS_TAB || discover_tab == DISCOVER_FOOTBALL_TAB) {
    discover_loading = false;
    discover_pending = false;
    discover_count = 0;
    discover_error[0] = 0;
    discover_source[0] = 0;
    return;
  }
  discover_pending = online_job != 0;
  if (discover_pending) {
    discover_loading = true;
    return;
  }
  discover_loading = false;
  if (preview_mode) {
    discover_loading = false;
    snprintf(discover_error, sizeof(discover_error), "Consulta indisponível no modo preview.");
    return;
  }
  const char *api = discover_tab == DISCOVER_MOVIE ? "tmdb" :
                    discover_tab == DISCOVER_HISTORY ? "trakt" :
                    discover_tab == DISCOVER_CINEMA ? "cinema" : DISCOVER_API_IDS[discover_tab];
  const char *q = discover_tab == DISCOVER_MOVIE ? discover_movie_name :
                  discover_tab >= DISCOVER_TABS ? "" : DISCOVER_DEFAULT_QUERY[discover_tab];
  if (discover_artist_name[0]) q = discover_artist_name;
  else if (discover_tab == DISCOVER_LASTFM) {
    if (!active || !playing_audio || playing_radio || playing_podcast || !artist[0]) {
      discover_count = 0;
      snprintf(discover_error, sizeof(discover_error), "%s", tr("Toque uma música com artista e pressione Y."));
      return;
    }
    q = artist;
  }
  char private_path[64], query_arg[544], lang_arg[24];
  if (discover_tab == DISCOVER_HISTORY) {
    discover_private = tmpfile();
    if (!discover_private) { notify(tr("Falha ao abrir histórico privado")); return; }
    snprintf(private_path, sizeof(private_path), "/proc/self/fd/%d", fileno(discover_private));
  }
  snprintf(query_arg, sizeof(query_arg), "--query=%.512s", q);
  snprintf(lang_arg, sizeof(lang_arg), "--lang=%s", discover_lang_tag());
  char *args[10];
  int i = 0;
  args[i++] = "python3";
  args[i++] = "awesome_apis.py";
  args[i++] = (char *)api;
  args[i++] = query_arg;
  args[i++] = lang_arg;
  args[i++] = "--tsv";
  args[i++] = discover_private ? private_path : "midias/.discover/current.tsv";
  if (force_refresh) args[i++] = "--refresh";
  args[i] = NULL;
  if (online_start(ONLINE_DISCOVER_API, args)) {
    discover_loading = true;
    discover_error[0] = 0;
  } else if (discover_private) {
    fclose(discover_private);
    discover_private = NULL;
  }
}

static void discover_local_cinema(void) {
  pthread_mutex_lock(&media_cache_mutex);
  for (int i = 0; i < cached_media_total && discover_count < DISCOVER_MAX_ITEMS; i++) {
    const char *name = cached_media[i].name;
    if (!name || audio_file(name) || playlist_file(name) || !supported(name)) continue;
    DiscoverItemNative *item = &discover_items[discover_count++];
    snprintf(item->title, sizeof(item->title), "%.103s", name);
    char *ext = strrchr(item->title, '.');
    if (ext) *ext = 0;
    for (char *p = item->title; *p; p++) if (*p == '.' || *p == '_') *p = ' ';
    snprintf(item->subtitle, sizeof(item->subtitle), "%s", tr("Biblioteca de vídeos"));
    snprintf(item->badge, sizeof(item->badge), "Local");
    snprintf(item->desc, sizeof(item->desc), "%s", tr("No cartão • B procura no catálogo • X abre a ficha"));
  }
  pthread_mutex_unlock(&media_cache_mutex);
}

static void discover_on_done(int exit_code) {
  discover_loading = false;
  bool relevant = mode == DISCOVER_MODE && !discover_pending;
  bool loaded = false;
  if (relevant && (exit_code == 0 || exit_code == 2)) {
    discover_clear_poster();
    loaded = discover_load_tsv();
  }
  if (discover_private) {
    fclose(discover_private);
    discover_private = NULL;
  }
  if (!relevant) return;
  if (discover_tab == DISCOVER_CINEMA) {
    if (!loaded) {
      discover_count = discover_sel = 0;
      snprintf(discover_source, sizeof(discover_source), "local");
    }
    discover_local_cinema();
    if (discover_count) return;
    snprintf(discover_error, sizeof(discover_error), "%s", tr("Sem destaques. Use a busca da IPTV ou adicione uma lista."));
    return;
  }
  if (exit_code == 3 && discover_tab >= DISCOVER_MOVIE) {
    discover_count = 0;
    snprintf(discover_error, sizeof(discover_error), "%s", discover_tab == DISCOVER_MOVIE ?
             "Configure TMDB_API_KEY." : "Configure TRAKT_CLIENT_ID e TRAKT_ACCESS_TOKEN.");
    return;
  }
  if (exit_code == 0 && !loaded && discover_tab == DISCOVER_HISTORY) {
    snprintf(discover_error, sizeof(discover_error), "%s", tr("Histórico vazio."));
    return;
  }
  if (exit_code == 3 && discover_tab == DISCOVER_LASTFM) {
    discover_count = 0;
    snprintf(discover_error, sizeof(discover_error), "%s", tr("Configure LASTFM_API_KEY para usar o Last.fm."));
    return;
  }
  if (loaded) {
    if (exit_code == 2) notify(tr("Sem conexão • Exibindo cache offline"));
    else notify(!strcmp(discover_source, "cache") ? tr("Carregado do cache offline") :
                tr("Dados atualizados"));
    return;
  }
  discover_count = 0;
  snprintf(discover_error, sizeof(discover_error), "%s",
           tr("Não foi possível consultar este serviço agora."));
  notify(tr("Falha ao consultar API"));
}

static void discover_open_tab(int return_mode, int tab) {
  discover_clear_poster();
  if (return_mode == 3) discover_artist_name[0] = 0;
  discover_tab = (tab >= 0 && tab <= DISCOVER_CINEMA) ? tab : 0;
  discover_return_mode = return_mode;
  discover_sel = 0;
  discover_count = 0;
  discover_error[0] = 0;
  discover_source[0] = 0;
  mode = DISCOVER_MODE;
  discover_fetch(false);
}

static void discover_open(int return_mode) {
  discover_open_tab(return_mode, return_mode == 3 ? 0 : discover_tab);
}

static void discover_artist(const char *name) {
  if (artist_return_mode == DISCOVER_MODE) {
    mode = DISCOVER_MODE;
    return;
  }
  snprintf(discover_artist_name, sizeof(discover_artist_name), "%.127s", name);
  discover_tab = 0;
  discover_open(ARTIST_PROFILE_MODE);
}

static void discover_video(bool history) {
  discover_artist_name[0] = 0;
  discover_tab = history ? DISCOVER_HISTORY : DISCOVER_MOVIE;
  if (!history) snprintf(discover_movie_name, sizeof(discover_movie_name), "%.511s", items[selected].name);
  discover_open(0);
}

static void discover_iptv(int tab) {
  discover_artist_name[0] = 0;
  discover_tab = tab;
  discover_open(8);
}

static void draw_discover_hub(void) {
  backdrop();
  draw_header(discover_tab == DISCOVER_MOVIE || discover_tab == DISCOVER_CINEMA ? tr("Cinema") :
              discover_tab == DISCOVER_HISTORY ? tr("Histórico") : tr("Explorar"));

  if (discover_tab == DISCOVER_MOVIE) {
    panel_card(20, 52, 600, 326, 14);
    if (discover_count) {
      const DiscoverItemNative *movie = discover_items;
      if (discover_poster)
        rounded_image(discover_poster, discover_poster_src, (SDL_Rect){34, 72, 180, 270}, 12);
      else
        icon(1, 84, 166, 76, accent);
      label(movie->title, 232, 74, 20, textc, 370);
      label(movie->subtitle, 232, 109, 14, muted, 120);
      label(movie->badge, 372, 109, 14, accent, 150);
      wrapped(movie->desc, 232, 145, 368, 14, 20, 10, textc);
    } else {
      centered(discover_loading ? tr("Consultando TMDB...") : discover_error,
               32, 196, 576, 15, textc);
    }
    label(discover_movie_name, 24, 386, 13, muted, 590);
    centered("This product uses the TMDB API but is not endorsed or certified by TMDB.",
             20, 415, 600, 11, muted);
    const FooterHint hints[] = {{"B", discover_return_mode == 8 ? "Buscar na IPTV" : "Reproduzir"},
                                {"Y", "Atualizar"}, {"A", "Voltar"}};
    footer_hints(hints, 3);
    return;
  }
  if (discover_tab == DISCOVER_HISTORY)
    label(tr("Trakt  •  Assistidos recentemente"), 24, 49, 17, accent, 580);
  if (discover_tab == DISCOVER_CINEMA)
    label(tr("Em destaque no catálogo IPTV"), 24, 49, 17, accent, 580);
  if (discover_artist_name[0]) label(discover_artist_name, 185, 53, 15, accent, 420);
  int tabs = discover_tab >= DISCOVER_TABS ? 0 : discover_artist_name[0] ? 2 : DISCOVER_TABS;
  if (tabs > 0) {
    int vis_tabs = tabs < 6 ? tabs : 6;
    int start_tab = discover_tab >= vis_tabs ? discover_tab - vis_tabs + 1 : 0;
    if (start_tab + vis_tabs > tabs) start_tab = tabs - vis_tabs;
    int tw = (600 - (vis_tabs - 1) * 4) / vis_tabs;
    for (int i = 0; i < vis_tabs; i++) {
      int ti = start_tab + i;
      int tx = 20 + i * (tw + 4);
      bool active_tab = ti == discover_tab;
      pill(tx, 48, tw, 26, active_tab);
      centered(tr(DISCOVER_TAB_LABELS[ti]), tx + 2, 54, tw - 4, 11, active_tab ? accent_fg : muted);
    }
  }

  /* Main list panel */
  panel_card(20, 82, 600, 260, 12);
  if (discover_tab == DISCOVER_NEWS_TAB || discover_tab == DISCOVER_FOOTBALL_TAB) {
    bool is_news = discover_tab == DISCOVER_NEWS_TAB;
    if (is_news) {
      rounded_gradient(298, 98, 44, 44, 12, mix(elevated, accent, 0.22f), panel);
      rounded_outline(298, 98, 44, 44, 12, alpha(accent, 140));
      top_sheen(300, 99, 40, 10, alpha(accent, 130));
      rounded_outline(308, 108, 24, 24, 3, accent);
      rect(312, 113, 16, 3, accent);
      rect(312, 119, 12, 2, muted);
      rect(312, 124, 14, 2, muted);
    } else {
      glow_circle(320, 120, 22, alpha(accent, 110), 4);
      kp_sprite_tinted(KP_SPR_CATEGORIES, 5, 298, 98, 44, 44, accent);
    }
    centered(is_news ? tr("Notícias") : tr("Placar da Bola"), 40, 152, 560, 22, textc);
    centered(is_news ? tr("Manchetes do dia, fotos e vídeos integrados ao Explorar.")
                     : tr("Placares ao vivo, estatísticas, eventos e escalações."),
             50, 184, 540, 13, muted);
    glass_btn(200, 226, 240, 36, 9, true, false, false);
    centered(is_news ? tr("B  Abrir Notícias") : tr("B  Abrir Placar da Bola"),
             200, 235, 240, 13, accent_fg);
  } else if (discover_loading && !discover_count) {
    centered(tr("Consultando serviço..."), 40, 200, 560, 15, muted);
  } else if (!discover_count) {
    centered(discover_error[0] ? discover_error : tr("Nenhum resultado disponível."),
             40, 184, 560, 14, textc);
    glass_btn(242, 218, 156, 28, 8, true, false, false);
    centered(tr("Y  Atualizar"), 242, 225, 156, 12, accent_fg);
  } else {
    const int visible = 5;
    int start = discover_sel >= visible ? discover_sel - visible + 1 : 0;
    int row_w = discover_count > visible ? 572 : 580;
    for (int r = 0; r < visible && start + r < discover_count; r++) {
      int idx = start + r;
      int y = 92 + r * 49;
      bool focused = idx == discover_sel;
      card(30, y, row_w, 44, 8, focused, panel);
      label(discover_items[idx].title, 42, y + 6, 14, focused ? accent : textc, row_w - 160);
      label(discover_items[idx].subtitle, 42, y + 24, 11, muted, row_w - 160);
      if (discover_items[idx].badge[0]) {
        rounded_gradient(30 + row_w - 134, y + 11, 126, 22, 6,
                         focused ? mix(elevated, accent, 0.25f) : elevated, panel);
        rounded_outline(30 + row_w - 134, y + 11, 126, 22, 6,
                        focused ? alpha(accent, 145) : hairline());
        centered(discover_items[idx].badge, 30 + row_w - 134, y + 16, 126, 10, focused ? accent : textc);
      }
    }
    draw_scrollbar(609, 94, 240, start, visible, discover_count);
  }

  /* Bottom detail preview card */
  panel_card(20, 350, 600, 86, 12);
  if (discover_count > 0 && discover_sel < discover_count) {
    const DiscoverItemNative *cur = &discover_items[discover_sel];
    label(cur->title, 34, 358, 13, accent, 450);
    if (discover_source[0]) {
      bool from_cache = !strcmp(discover_source, "cache");
      rounded_gradient(496, 356, 110, 20, 6,
                       from_cache ? elevated : mix(elevated, accent, 0.24f), panel);
      rounded_outline(496, 356, 110, 20, 6,
                      from_cache ? hairline() : alpha(accent, 140));
      centered(!strcmp(cur->badge, "Local") ? "NO CARTÃO" : from_cache ? "CACHE OFFLINE" : "ONLINE",
               496, 360, 110, 9, from_cache ? textc : accent);
    }
    wrapped(cur->desc[0] ? cur->desc : cur->subtitle, 34, 380, 572, 12, 16, 3, textc);
  } else {
    centered(discover_tab == DISCOVER_HISTORY ? tr("Somente leitura • Nenhum vídeo é enviado ao Trakt") :
             tr("Notícias • Placar • Deezer • Last.fm • Séries • Animes • F1 • Grátis • Hoje • Moedas"),
             34, 384, 572, 11, muted);
  }

  const bool is_integrated = discover_tab == DISCOVER_NEWS_TAB || discover_tab == DISCOVER_FOOTBALL_TAB;
  const FooterHint hints[] = {
      {"L1/R1", "Aba"},
      {is_integrated ? "B" : discover_tab == DISCOVER_LASTFM ? "B" : "DIR",
       is_integrated ? "Abrir" : discover_tab == DISCOVER_LASTFM ? "Perfil" : "Lista"},
      {"Y", "Atualizar"},
      {"A", "Voltar"}};
  if (discover_tab == DISCOVER_CINEMA || discover_tab == DISCOVER_HISTORY) {
    const FooterHint cinema_hints[] = {{"B", "Buscar na IPTV"}, {"X", "Ficha"}, {"Y", "Atualizar"}, {"A", "Voltar"}};
    footer_hints(cinema_hints, 4);
  }
  else footer_hints(hints, 4);
}

static void discover_key(SDL_Keycode keycode, bool repeat) {
  if (!repeat && (discover_tab == DISCOVER_CINEMA || discover_tab == DISCOVER_HISTORY) &&
      discover_sel < discover_count && (keycode == SDLK_RETURN || keycode == SDLK_SPACE)) {
    const DiscoverItemNative *row = &discover_items[discover_sel];
    if (keycode == SDLK_RETURN) {
      iptv_catalog_search(row->title, true);
    } else if (!strcmp(row->badge, "Série")) {
      notify(tr("Use B para procurar os episódios na IPTV"));
    } else {
      cinema_parent = discover_tab;
      snprintf(discover_movie_name, sizeof(discover_movie_name), "%s", row->title);
      discover_iptv(DISCOVER_MOVIE);
    }
    return;
  }
  if (!repeat && keycode == SDLK_RETURN && discover_tab == DISCOVER_MOVIE) {
    if (discover_return_mode == 8) {
      iptv_catalog_search(discover_count ? discover_items[0].title : discover_movie_name, true);
      return;
    }
    discover_clear_poster();
    mode = 0;
    if (selected < total && !strcmp(discover_movie_name, items[selected].name)) start_media();
    return;
  }
  if (!repeat && keycode == SDLK_RETURN && discover_tab == DISCOVER_NEWS_TAB) {
    news_open_from(DISCOVER_MODE);
    return;
  }
  if (!repeat && keycode == SDLK_RETURN && discover_tab == DISCOVER_FOOTBALL_TAB) {
    football_open_from(DISCOVER_MODE);
    return;
  }
  if (!repeat && keycode == SDLK_RETURN && discover_tab == DISCOVER_LASTFM &&
      discover_sel < discover_count && !online_job) {
    artist_profile_open(discover_items[discover_sel].title, DISCOVER_MODE);
    return;
  }
  if (!repeat && keycode == SDLK_BACKSPACE) {
    discover_clear_poster();
    if (discover_tab == DISCOVER_MOVIE && discover_return_mode == 8) {
      discover_iptv(cinema_parent);
      return;
    }
    if (discover_tab == DISCOVER_HISTORY) {
      memset(discover_items, 0, sizeof(discover_items));
      discover_count = 0;
    }
    if (discover_return_mode == ARTIST_PROFILE_MODE && artist_return_mode == DISCOVER_MODE)
      mode = MUSIC_HUB_MODE;
    else
      mode = discover_return_mode;
    return;
  }
  if (!repeat && discover_tab < DISCOVER_TABS &&
      (keycode == SDLK_PAGEUP || keycode == SDLK_PAGEDOWN || keycode == SDLK_q || keycode == SDLK_e ||
       ((discover_tab == DISCOVER_NEWS_TAB || discover_tab == DISCOVER_FOOTBALL_TAB) &&
        (keycode == SDLK_LEFT || keycode == SDLK_RIGHT)))) {
    int delta = (keycode == SDLK_PAGEUP || keycode == SDLK_q || keycode == SDLK_LEFT) ? -1 : 1;
    int tabs = discover_artist_name[0] ? 2 : DISCOVER_TABS;
    discover_tab = (discover_tab + tabs + delta) % tabs;
    discover_sel = 0;
    discover_count = 0;
    discover_error[0] = 0;
    discover_fetch(false);
    return;
  }
  if (!repeat && keycode == SDLK_m) {
    if (discover_tab == DISCOVER_NEWS_TAB) news_open_from(DISCOVER_MODE);
    else if (discover_tab == DISCOVER_FOOTBALL_TAB) football_open_from(DISCOVER_MODE);
    else if (!online_job) discover_fetch(true);
    return;
  }
  if ((keycode == SDLK_UP || keycode == SDLK_DOWN) && discover_count > 0) {
    int delta = keycode == SDLK_UP ? -1 : 1;
    discover_sel = (discover_sel + discover_count + delta) % discover_count;
  }
}
