/* Home owns its worker and result file. Browsing Explorar must not wait on it. */
typedef struct {
  char title[224], detail[140], query[512];
  int lang;
  Uint32 due;
  bool stale, requested;
} BannerHighlight;

static BannerHighlight banner_items[DISCOVER_NEWS_TAB];
static pid_t banner_pid;
static int banner_request_tab, banner_visible_tab = -1;
static Uint32 banner_visible_since;

static bool banner_read(FILE *file, int tab, BannerHighlight *item) {
  char line[512];
  if (!file || !fgets(line, sizeof(line), file) || !strchr(line, '\n')) return false;
  line[strcspn(line, "\r\n")] = 0;
  char *heading = strchr(line, '\t');
  if (!heading) return false;
  *heading++ = 0;
  if (strcmp(line, DISCOVER_API_IDS[tab])) return false;
  char *detail = strchr(heading, '\t');
  if (!detail) return false;
  *detail++ = 0;
  if (!*heading || strlen(heading) >= sizeof(item->title) || strlen(detail) >= sizeof(item->detail)) return false;
  memcpy(item->title, heading, strlen(heading) + 1);
  memcpy(item->detail, detail, strlen(detail) + 1);
  return true;
}

static void banner_poll(void) {
  bool ok;
  int code;
  if (!online_finished_with_status(&banner_pid, &ok, &code)) return;
  BannerHighlight *item = &banner_items[banner_request_tab];
  FILE *file = ok || code == 2 ? fopen("midias/.discover/banner.tsv", "r") : NULL;
  bool loaded = banner_read(file, banner_request_tab, item);
  if (file) fclose(file);
  item->stale = !loaded || !ok;
  item->due = SDL_GetTicks() + (loaded ? 300000u : 60000u);
}

static void banner_api(HomePoster *poster, int tab, Uint32 now) {
  BannerHighlight *item = &banner_items[tab];
  const char *query = DISCOVER_DEFAULT_QUERY[tab];
  if (tab == DISCOVER_LASTFM) {
    if (!active || !playing_audio || playing_radio || playing_podcast || !artist[0]) return;
    query = artist;
  }
  bool same = item->requested && item->lang == language && !strcmp(item->query, query);
  if (same && item->title[0]) {
    snprintf(poster->heading, sizeof(poster->heading), "%s", item->title);
    snprintf(poster->subtitle, sizeof(poster->subtitle), "%s%s", item->stale ? "Cache · " : "", item->detail);
  }
  /* Skip intermediate cards when the user is paging quickly. */
  if (preview_mode || banner_pid || now - banner_visible_since < 350u ||
      (same && (int32_t)(now - item->due) < 0)) return;
  if (!same) memset(item, 0, sizeof(*item));
  item->lang = language;
  item->requested = true;
  item->due = now + 60000u;
  snprintf(item->query, sizeof(item->query), "%s", query);
  char param[528], lang[24];
  snprintf(param, sizeof(param), "--query=%s", item->query);
  snprintf(lang, sizeof(lang), "--lang=%s", discover_lang_tag());
  char *args[] = {"python3", "awesome_apis.py", (char *)DISCOVER_API_IDS[tab], param, lang, "--banner", NULL};
  banner_request_tab = tab;
  if (posix_spawnp(&banner_pid, "python3", NULL, NULL, args, environ) != 0) banner_pid = 0;
}

static void banner_football(HomePoster *poster, Uint32 now) {
  static Uint32 next_check;
  if (!preview_mode) {
    pthread_mutex_lock(&football_mutex);
    bool done = football_done && football_job == 0;
    bool ok = football_ok;
    if (done) football_done = false;
    pthread_mutex_unlock(&football_mutex);
    if (done) {
      football_stale = !ok;
      if (ok) football_read();
    }
    if (now - banner_visible_since >= 350u && (!next_check || (int32_t)(now - next_check) >= 0)) {
      if (!football_count) { football_read(); football_stale = true; }
      football_refresh();
      next_check = now + 120000u;
    }
  }
  if (!football_count) return;
  const FootballMatch *pick = &football_matches[0];
  for (int i = 0; i < football_count; ++i) {
    const FootballMatch *m = &football_matches[i];
    if (!strcmp(m->state, "in")) { pick = m; break; }
    if (!strcmp(m->state, "post") && strcmp(pick->state, "post")) pick = m;
  }
  snprintf(poster->heading, sizeof(poster->heading), "%s  %s  %s", pick->home, pick->score, pick->away);
  snprintf(poster->subtitle, sizeof(poster->subtitle), "%s%s · %s",
           football_stale ? "Cache · " : "", pick->status, pick->league);
}

static void banner_open_section(void) {
  if (banner_visible_tab == DISCOVER_NEWS_TAB) news_open_from(3);
  else if (banner_visible_tab == DISCOVER_FOOTBALL_TAB) football_open_from(3);
  else if (banner_visible_tab >= 0) discover_open_tab(3, banner_visible_tab);
  else weather_open(3);
}
