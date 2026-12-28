/* Native Explorar hub backed by awesome_apis.py. */
#define DISCOVER_MODE 27
#define DISCOVER_MAX_ITEMS 24

typedef struct {
  char title[104];
  char subtitle[104];
  char badge[44];
  char desc[248];
} DiscoverItemNative;

enum { DISCOVER_LASTFM = 1, DISCOVER_TABS = 8 };
static const char *const DISCOVER_API_IDS[DISCOVER_TABS] = {
    "deezer", "lastfm", "tvmaze", "anilist", "openf1", "games", "wiki", "currency"};
static const char *const DISCOVER_TAB_LABELS[DISCOVER_TABS] = {
    "Deezer", "Last.fm", "Séries", "Animes", "F1", "Grátis", "Hoje", "Moedas"};
static const char *const DISCOVER_DEFAULT_QUERY[DISCOVER_TABS] = {
    "rock brasil", "", "dark", "", "", "giveaways", "", "USD"};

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
  FILE *fp = fopen("midias/.discover/current.tsv", "r");
  if (!fp) return false;
  char line[1024];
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
    char *fields[4] = {0};
    int n = 0;
    char *p = line;
    while (n < 4 && p) {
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
      snprintf(it->desc, sizeof(it->desc), "%.247s", n >= 4 && fields[3] ? fields[3] : "");
    }
  }
  fclose(fp);
  discover_sel = 0;
  return discover_count > 0;
}

static void discover_fetch(bool force_refresh) {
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
  const char *api = DISCOVER_API_IDS[discover_tab];
  const char *q = DISCOVER_DEFAULT_QUERY[discover_tab];
  if (discover_tab == DISCOVER_LASTFM) {
    if (!active || !playing_audio || playing_radio || playing_podcast || !artist[0]) {
      discover_count = 0;
      snprintf(discover_error, sizeof(discover_error), "%s", tr("Toque uma música com artista e pressione Y."));
      return;
    }
    q = artist;
  }
  char *args[9];
  int i = 0;
  args[i++] = "python3";
  args[i++] = "awesome_apis.py";
  args[i++] = (char *)api;
  args[i++] = "--query";
  args[i++] = (char *)q;
  args[i++] = "--tsv";
  args[i++] = "midias/.discover/current.tsv";
  if (force_refresh) args[i++] = "--refresh";
  args[i] = NULL;
  if (online_start(ONLINE_DISCOVER_API, args)) {
    discover_loading = true;
    discover_error[0] = 0;
  }
}

static void discover_on_done(int exit_code) {
  discover_loading = false;
  if (mode != DISCOVER_MODE || discover_pending) return;
  if (exit_code == 3 && discover_tab == DISCOVER_LASTFM) {
    discover_count = 0;
    snprintf(discover_error, sizeof(discover_error), "%s", tr("Configure LASTFM_API_KEY para usar o Last.fm."));
    return;
  }
  if (exit_code == 0 || exit_code == 2) {
    if (discover_load_tsv()) {
      if (exit_code == 2) notify(tr("Sem conexão • Exibindo cache offline"));
      else notify(!strcmp(discover_source, "cache") ? tr("Carregado do cache offline") :
                  tr("Dados atualizados"));
      return;
    }
  }
  discover_count = 0;
  snprintf(discover_error, sizeof(discover_error), "%s",
           tr("Não foi possível consultar este serviço agora."));
  notify(tr("Falha ao consultar API"));
}

static void discover_open(int return_mode) {
  discover_return_mode = return_mode;
  discover_sel = 0;
  discover_count = 0;
  discover_error[0] = 0;
  discover_source[0] = 0;
  mode = DISCOVER_MODE;
  discover_fetch(false);
}

static void draw_discover_hub(void) {
  backdrop();
  draw_header(tr("Explorar"));

  for (int i = 0; i < DISCOVER_TABS; i++) {
    int tx = 20 + i * 75;
    bool active_tab = i == discover_tab;
    rounded(tx, 48, 72, 26, 7, active_tab ? accent : elevated);
    centered(DISCOVER_TAB_LABELS[i], tx, 54, 72, 11, active_tab ? accent_fg : muted);
  }

  /* Main list panel */
  panel_card(20, 82, 600, 260, 12);
  if (discover_loading && !discover_count) {
    centered(tr("Consultando serviço..."), 40, 200, 560, 15, muted);
  } else if (!discover_count) {
    centered(discover_error[0] ? discover_error : tr("Nenhum resultado disponível."),
             40, 190, 560, 14, textc);
    centered(tr("Pressione Y para atualizar"), 40, 222, 560, 12, muted);
  } else {
    const int visible = 5;
    int start = discover_sel >= visible ? discover_sel - visible + 1 : 0;
    for (int r = 0; r < visible && start + r < discover_count; r++) {
      int idx = start + r;
      int y = 92 + r * 49;
      bool focused = idx == discover_sel;
      card(30, y, 580, 44, 8, focused, panel);
      label(discover_items[idx].title, 42, y + 6, 14, focused ? accent : textc, 420);
      label(discover_items[idx].subtitle, 42, y + 24, 11, muted, 420);
      if (discover_items[idx].badge[0]) {
        rounded(472, y + 11, 126, 22, 6, focused ? alpha(accent, 42) : elevated);
        centered(discover_items[idx].badge, 472, y + 16, 126, 10, focused ? accent : textc);
      }
    }
  }

  /* Bottom detail preview card */
  panel_card(20, 350, 600, 86, 12);
  if (discover_count > 0 && discover_sel < discover_count) {
    const DiscoverItemNative *cur = &discover_items[discover_sel];
    label(cur->title, 34, 358, 13, accent, 450);
    if (discover_source[0]) {
      bool from_cache = !strcmp(discover_source, "cache");
      rounded(496, 356, 110, 20, 6, from_cache ? elevated : alpha(accent, 34));
      centered(from_cache ? "CACHE OFFLINE" : "ONLINE", 496, 360, 110, 9, from_cache ? textc : accent);
    }
    wrapped(cur->desc[0] ? cur->desc : cur->subtitle, 34, 380, 572, 12, 16, 3, textc);
  } else {
    centered(tr("Deezer • Last.fm • TVmaze • AniList • OpenF1 • Jogos • Wikipédia • Moedas"),
             34, 384, 572, 11, muted);
  }

  const FooterHint hints[] = {
      {"L1/R1", "Aba"},
      {discover_tab == DISCOVER_LASTFM ? "B" : "DIR",
       discover_tab == DISCOVER_LASTFM ? "Perfil" : "Lista"},
      {"Y", "Atualizar"},
      {"A", "Voltar"}};
  footer_hints(hints, 4);
}

static void discover_key(SDL_Keycode keycode, bool repeat) {
  if (!repeat && keycode == SDLK_RETURN && discover_tab == DISCOVER_LASTFM &&
      discover_sel < discover_count && !online_job) {
    artist_profile_open(discover_items[discover_sel].title, DISCOVER_MODE);
    return;
  }
  if (!repeat && keycode == SDLK_BACKSPACE) {
    mode = discover_return_mode;
    return;
  }
  if (!repeat && (keycode == SDLK_PAGEUP || keycode == SDLK_PAGEDOWN)) {
    int delta = keycode == SDLK_PAGEUP ? -1 : 1;
    discover_tab = (discover_tab + DISCOVER_TABS + delta) % DISCOVER_TABS;
    discover_sel = 0;
    discover_count = 0;
    discover_error[0] = 0;
    discover_fetch(false);
    return;
  }
  if (!repeat && keycode == SDLK_m) {
    if (!online_job) discover_fetch(true);
    return;
  }
  if ((keycode == SDLK_UP || keycode == SDLK_DOWN) && discover_count > 0) {
    int delta = keycode == SDLK_UP ? -1 : 1;
    discover_sel = (discover_sel + discover_count + delta) % discover_count;
  }
}
