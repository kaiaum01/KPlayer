/* Secondary podcast menu. The Python worker returns lists, or a paginated text file. */
static const struct { const char *label, *action, *hint; } podcast_tools[] = {
  {"Novos episódios", "news", "Atualizar os programas salvos"},
  {"Para você", "recommend", "Com base no que você ouve e nos programas salvos"},
  {"Categorias", "", "Escolher um tema"},
  {"Estatísticas e ranking", "stats", "Tempo ouvido e seus programas mais ouvidos"},
  {"Ler transcrição", "read", "Episódio atual • texto do RSS ou salvo no cartão"},
  {"Transcrever no aparelho", "local", "Requer download, Whisper e FFmpeg. Pode demorar."},
  {"Resumir com IA", "summary", "Enviar trechos da transcrição para a IA do KPlayer"},
  {"Remover downloads concluídos", "cleanup", "Somente cópias baixadas pelo app, ao terminar"},
  {"Importar OPML", "opml-in", "Ler midias/podcasts/programas.opml"},
  {"Exportar OPML", "opml-out", "Gravar midias/podcasts/programas.opml"},
  {"Receber do KPlayer Web", "sync-in", "Ler midias/podcasts/kplayer-podcasts.json"},
  {"Enviar ao KPlayer Web", "sync-out", "Gravar histórico e posições em kplayer-podcasts.json"}
};
static const char *podcast_categories[] = {"Tecnologia","Ciência","Entrevistas","Atualidades","Histórias","Cultura"};
enum { PC_CLOSED, PC_MENU, PC_GENRES, PC_READ };
static int pc_layer, pc_choice, pc_genre, pc_page, pc_lines;
static bool pc_confirm, pc_cleanup, pc_waiting;
static pid_t pc_check_pid, pc_clean_pid;
static uint32_t pc_next_check;
static char pc_text[14][192], pc_pending_clean[25];
static long long pc_elapsed, pc_saved;
static uint32_t pc_tick;
static long long pc_last_pos;

static void pc_clock_start(void) {
  char path[128];
  snprintf(path, sizeof(path), PODCAST_DATA "time-%s", podcast_current.id);
  FILE *f = fopen(path, "r");
  pc_elapsed = 0;
  if (f) {
    if (fscanf(f, "%lld", &pc_elapsed) != 1 || pc_elapsed < 0 || pc_elapsed > 315360000000LL)
      pc_elapsed = 0;
    fclose(f);
  }
  pc_saved = pc_elapsed;
  pc_tick = SDL_GetTicks();
  pc_last_pos = -1;
}

static void pc_clock_save(void) {
  if (pc_elapsed == pc_saved || !podcast_id_valid(podcast_current.id)) return;
  char path[128];
  snprintf(path, sizeof(path), PODCAST_DATA "time-%s", podcast_current.id);
  const char *tmp = PODCAST_DATA ".time.tmp";
  FILE *f = fopen(tmp, "w");
  if (!f) return;
  fprintf(f, "%lld\n", pc_elapsed);
  if (podcast_commit(f, tmp, path)) pc_saved = pc_elapsed;
}

static void pc_clock_update(uint32_t ticks, long long pos, bool running) {
  uint32_t delta = ticks - pc_tick;
  if (delta < 500) return;
  if (running && delta <= 2500 && pc_last_pos >= 0 && pos > pc_last_pos &&
      pos - pc_last_pos <= (long long)delta * 3 + 500)
    pc_elapsed += delta;
  pc_last_pos = pos;
  pc_tick = ticks;
}

static void pc_check(void) {
  pc_cleanup = access(PODCAST_DATA ".cleanup", F_OK) == 0;
  uint32_t now = SDL_GetTicks();
  if (preview_mode || pc_check_pid || online_job || access(PODCAST_DATA "feeds.tsv", R_OK) ||
      (pc_next_check && (int32_t)(now - pc_next_check) < 0)) return;
  char *args[] = {"python3", "podcast_tools.py", "auto", "", NULL};
  if (online_spawn(&pc_check_pid, args)) pc_next_check = now + 900000;
}

static void pc_poll(void) {
  int result;
  bool ok;
  if (online_finished_with_status(&pc_check_pid, &ok, &result) && result > 0 && result <= 120) {
    char msg[88];
    snprintf(msg, sizeof(msg), "%d novos episódios • Podcasts / Y", result);
    notify(msg);
  }
  if (online_finished(&pc_clean_pid, &ok) && !ok) notify("Falha ao limpar download");
  if (!pc_clean_pid && pc_pending_clean[0] && !online_job) {
    char *args[] = {"python3", "podcast_tools.py", "clean", pc_pending_clean, NULL};
    online_spawn(&pc_clean_pid, args);
    pc_pending_clean[0] = 0;
  }
}

static void pc_read_page(int page) {
  FILE *file = fopen(PODCAST_DATA ".panel", "r");
  if (!file) { notify("Texto indisponível"); return; }
  char line[192];
  for (int i = 0; i < page * 13; i++) if (!fgets(line, sizeof(line), file)) break;
  pc_lines = 0;
  while (pc_lines < 14 && fgets(line, sizeof(line), file)) {
    line[strcspn(line, "\r\n")] = 0;
    snprintf(pc_text[pc_lines++], sizeof(pc_text[0]), "%s", line);
  }
  fclose(file);
  pc_page = page;
  pc_layer = PC_READ;
}

static void pc_done(int code) {
  if (!pc_waiting || mode != PODCAST_MODE || !pc_layer) return;
  pc_waiting = false;
  if (code == 200 || code == 201) {
    podcast_view = code == 200 ? PODCAST_SUGGESTED : PODCAST_NEW;
    pc_layer = PC_CLOSED;
    podcast_player_open = false;
    podcast_load();
  } else if (!code) pc_read_page(0);
  else notify("Operação indisponível");
}

static void pc_draw(void) {
  backdrop();
  draw_header("PODCASTS");
  if (pc_layer == PC_READ) {
    label(podcast_tools[pc_choice].label, 24, 54, 20, textc, 550);
    panel_card(20, 94, 600, 334, 12);
    for (int i = 0; i < pc_lines && i < 13; i++)
      label(pc_text[i], 34, 106 + i * 24, 15, textc, 570);
    char nav[100];
    snprintf(nav, sizeof(nav), "Página %d   %s    A Voltar", pc_page + 1, pc_lines > 13 ? "↓ Próxima" : "Fim");
    label(ab_hint(nav), 24, 440, 13, muted, 588);
    return;
  }
  bool genres = pc_layer == PC_GENRES;
  int count = genres ? 6 : (int)(sizeof(podcast_tools) / sizeof(*podcast_tools));
  int at = genres ? pc_genre : pc_choice;
  int first = at > 5 ? at - 5 : 0;
  label(genres ? "Categorias" : "Biblioteca e ferramentas", 24, 50, 20, textc, 580);
  for (int i = first; i < count && i < first + 6; i++) {
    int y = 90 + (i - first) * 50;
    card(20, y, 600, 44, 10, i == at, panel);
    label(genres ? podcast_categories[i] : podcast_tools[i].label, 34, y + 11, 16, i == at ? accent : textc, 465);
    if (!genres && i == 7) label(pc_cleanup ? "Ligado" : "Desligado", 510, y + 13, 13, accent, 104);
  }
  label(genres ? "B Abrir categoria" : podcast_tools[at].hint, 24, 394, 13, muted, 590);
  label(ab_hint(online_action == ONLINE_PODCAST_TOOLS ? "Processando…" :
                pc_confirm ? "B Confirmar operação    A Cancelar" : "↑/↓ Navegar    B Abrir    A Voltar"),
        24, 432, 14, accent, 590);
}

static void pc_key(SDL_Keycode key, bool repeat) {
  if (key == SDLK_BACKSPACE && !repeat) {
    pc_waiting = false;
    if (pc_confirm) pc_confirm = false;
    else pc_layer = pc_layer == PC_MENU ? PC_CLOSED : PC_MENU;
    return;
  }
  if (online_action == ONLINE_PODCAST_TOOLS) return;
  if (pc_layer == PC_READ) {
    if (key == SDLK_DOWN && pc_lines > 13) pc_read_page(pc_page + 1);
    if (key == SDLK_UP && pc_page) pc_read_page(pc_page - 1);
    return;
  }
  bool genres = pc_layer == PC_GENRES;
  if (key == SDLK_UP || key == SDLK_DOWN) {
    int count = genres ? 6 : (int)(sizeof(podcast_tools) / sizeof(*podcast_tools));
    int *at = genres ? &pc_genre : &pc_choice;
    *at = (*at + count + (key == SDLK_DOWN ? 1 : -1)) % count;
    pc_confirm = false;
    return;
  }
  if (key != SDLK_RETURN || repeat || preview_mode) return;
  char genre[20];
  snprintf(genre, sizeof(genre), "genre-%d", pc_genre);
  const char *action = genres ? genre : podcast_tools[pc_choice].action;
  if (!*action) { pc_layer = PC_GENRES; return; }
  if (!strcmp(action, "news") && pc_check_pid) { notify("Verificando novidades…"); return; }
  if (!strcmp(action, "sync-in") && playing_podcast) { notify("Encerre o episódio antes de importar"); return; }
  if ((!strcmp(action, "summary") || !strcmp(action, "cleanup") || !strcmp(action, "local") ||
       strstr(action, "-in") || strstr(action, "-out")) && !pc_confirm) {
    pc_confirm = true;
    return;
  }
  pc_confirm = false;
  if (!strcmp(action, "cleanup")) {
    const char *path = PODCAST_DATA ".cleanup";
    if (pc_cleanup) {
      if (!unlink(path)) pc_cleanup = false;
    } else {
      FILE *f = fopen(path, "w");
      if (f && !fclose(f)) pc_cleanup = true;
    }
    return;
  }
  podcast_save_progress();
  char *args[] = {"python3", "podcast_tools.py", (char *)action,
                  playing_podcast ? podcast_current.id : "", NULL};
  pc_waiting = online_start(ONLINE_PODCAST_TOOLS, args);
}
