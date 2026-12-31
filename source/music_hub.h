/* Music landing page using the existing library and queue. */
static int music_hub_focus;
typedef struct { char name[128], singer[128], source[16]; } MusicPick;
static MusicPick music_picks[12];
static int music_pick_count, music_pick;
static pid_t music_pick_pid;
static char music_seed[512];
static bool music_pick_ready;
static bool music_pick_cache;
#define MUSIC_PICKS_FILE "midias/.discover/music.tsv"

static void music_pick_poll(void) {
  bool ok;
  int status;
  if (!online_finished_with_status(&music_pick_pid, &ok, &status)) return;
  FILE *fp = ok || status == 2 ? fopen(MUSIC_PICKS_FILE, "r") : NULL;
  if (!fp) return;
  char line[1024];
  music_pick_count = music_pick = 0;
  while (music_pick_count < 12 && fgets(line, sizeof(line), fp)) {
    if (!strncmp(line, "#DISCOVER\t", 10)) {
      music_pick_cache = strstr(line, "\tcache\t") != NULL;
      continue;
    }
    char *p = strchr(line, '\t');
    if (!p) continue;
    *p++ = 0;
    char *s = strchr(p, '\t');
    if (!s || !*line || s == p) continue;
    *s++ = 0;
    s[strcspn(s, "\t\r\n")] = 0;
    MusicPick *pick = &music_picks[music_pick_count++];
    snprintf(pick->name, sizeof(pick->name), "%.127s", line);
    snprintf(pick->singer, sizeof(pick->singer), "%.127s", p);
    snprintf(pick->source, sizeof(pick->source), "%.15s", s);
  }
  fclose(fp);
}

static void music_pick_fetch(bool refresh) {
  if (preview_mode || music_pick_pid) return;
  char seed[512] = "--query=";
  if (active && playing_audio && !playing_radio && !playing_podcast && artist[0])
    snprintf(seed, sizeof(seed), "--query=%.240s\t%.240s", artist, title);
  bool same = !strcmp(seed, music_seed);
  if (!refresh && same && music_pick_ready) return;
  if (!same) music_pick_count = music_pick = 0;
  snprintf(music_seed, sizeof(music_seed), "%s", seed);
  char *args[] = {"python3", "awesome_apis.py", "mix", seed, "--tsv", MUSIC_PICKS_FILE,
                  refresh ? "--refresh" : NULL, NULL};
  music_pick_ready = true;
  online_spawn(&music_pick_pid, args);
}

static void music_pick_search(void) {
  if (!music_pick_count) { music_pick_fetch(true); return; }
  if (yt_job == YT_PLAY || yt_job == YT_LOGIN) { notify(tr("Aguarde o YouTube")); return; }
  const MusicPick *pick = &music_picks[music_pick];
  snprintf(yt_query, sizeof(yt_query), "%.124s %.124s", pick->name, pick->singer);
  youtube_return_mode = MUSIC_HUB_MODE;
  youtube_music_tab = true;
  yt_setup = yt_typing = false;
  yt_menu = yt_bar = youtube_selection = youtube_count = 0;
  mode = YOUTUBE_MODE;
  yt_start_search(false);
}

static void draw_music_hub(void) {
  static const char *names[] = {"Favoritas", "Mix do dia", "Músicas", "Playlists salvas"};
  static const char *details[] = {"Faixas que você curtiu", "Até 25 faixas da biblioteca",
                                  "Todas as faixas locais", "Suas listas M3U"};
  const SDL_Color colors[] = {{140, 78, 126, 255}, {38, 128, 118, 255},
                              {69, 102, 156, 255}, {154, 98, 58, 255}};
  bool has_now = active && playing_audio && !playing_radio && !playing_podcast;
  if (!has_now && music_hub_focus == 4) music_hub_focus = 2;
  backdrop();
  ui_expand();
  int dx = ui.width-W, dy = ui.height-H;
  int column = 290+dx/2, pick_w = 192+dx/3;
  int gap_y = dy/4;
  draw_header(tr("Músicas"));
  label(tr("Sua biblioteca"), 24, 46, 20, textc, 592);
  for (int i = 0; i < 4; i++) {
    int x = 24 + (i % 2) * (column+12), y = 78 + (i / 2) * (72+gap_y);
    bool focused = i == music_hub_focus;
    card(x, y, column, 64+gap_y, 12, focused, panel);
    rounded(x + 8, y + 8+gap_y/2, 48, 48, 8, colors[i]);
    vinyl(x + 32, y + 32+gap_y/2, 17, false);
    label(tr(names[i]), x + 66, y + 9+gap_y/2, 16, focused ? accent : textc, column-74);
    label(tr(details[i]), x + 66, y + 36+gap_y/2, 12, muted, column-74);
  }
  label(music_seed[8] ? tr("Recomendadas para você") : tr("Descubra músicas"), 24, 224+2*gap_y, 17, textc, 310);
  if (music_pick_count) {
    char page[48];
    snprintf(page, sizeof(page), "%s%d / %d", music_pick_cache ? "Cache  •  " : "",
             music_pick / 3 + 1, (music_pick_count + 2) / 3);
    label(page, 350+dx, 227+2*gap_y, 12, muted, 150);
  }
  rounded(498+dx, 221+2*gap_y, 118, 24, 7, music_pick_pid ? elevated : alpha(accent, 34));
  rounded_outline(498+dx, 221+2*gap_y, 118, 24, 7, music_pick_pid ? hairline() : accent);
  centered(music_pick_pid ? tr("Buscando...") : tr("Y  Atualizar"), 498+dx, 227+2*gap_y, 118, 11,
           music_pick_pid ? muted : accent);
  if (!music_pick_count) {
    card(24, 252+2*gap_y, 592+dx, 80+gap_y, 12, music_hub_focus == 5, panel);
    if (music_pick_pid) {
      centered(tr("Procurando músicas..."), 24, 284+2*gap_y, 592+dx, 14, muted);
    } else {
      centered(tr("Sem sugestões no momento"), 24, 266+2*gap_y, 592+dx, 14, textc);
      rounded(232+dx/2, 294+2*gap_y, 176, 26, 7, accent);
      centered(tr("Y  Tentar novamente"), 232+dx/2, 300+2*gap_y, 176, 11, accent_fg);
    }
  }
  for (int i = 0; i < 3 && i < music_pick_count; i++) {
    int idx = (music_pick / 3) * 3 + i;
    if (idx >= music_pick_count) break;
    int x = 24 + (pick_w+8) * i;
    const MusicPick *pick = &music_picks[idx];
    bool focus = music_hub_focus == 5 && idx == music_pick;
    card(x, 252+2*gap_y, pick_w, 80+gap_y, 11, focus, panel);
    label(pick->source, x + 10, 260+2*gap_y, 11, accent, pick_w-20);
    label(pick->name, x + 10, 280+2*gap_y+gap_y/2, 15, focus ? accent : textc, pick_w-20);
    label(pick->singer, x + 10, 305+3*gap_y, 12, muted, pick_w-20);
  }
  if (has_now) {
    bool np_focus = music_hub_focus == 4;
    card(24, 342+3*gap_y, 592+dx, 64+gap_y, 12, np_focus, panel);
    label(title, 39, 351+3*gap_y, 16, np_focus ? accent : textc, 410);
    label(artist[0] ? artist : tr("Tocando agora"), 39, 378+3*gap_y, 12, muted, 410);
    rounded(466+dx, 361+3*gap_y, 134, 26, 7, np_focus ? accent : elevated);
    centered(tr("Ver artista"), 466+dx, 367+3*gap_y, 134, 11, np_focus ? accent_fg : textc);
  }
  label(ab_hint(music_hub_focus == 5 ? tr("B Buscar no YouTube Music  •  A Voltar") :
                 music_hub_focus == 4 ? tr("B Perfil do artista  •  A Voltar")
                                     : tr("B Abrir  •  A Voltar")),
        24, 416+dy, 13, muted, 592+dx);
  footer_hints(NULL, 0);
}

static void music_hub_key(SDL_Keycode keycode, bool repeat) {
  bool has_now = active && playing_audio && !playing_radio && !playing_podcast;
  if (!has_now && music_hub_focus == 4) music_hub_focus = 2;
  if (!repeat && keycode == SDLK_m) { music_pick_fetch(true); return; }
  if (keycode == SDLK_LEFT || keycode == SDLK_RIGHT) {
    if (music_hub_focus == 5 && music_pick_count)
      music_pick = (music_pick + music_pick_count + (keycode == SDLK_RIGHT ? 1 : -1)) % music_pick_count;
    if (music_hub_focus < 4) music_hub_focus ^= 1;
  } else if (keycode == SDLK_UP) {
    if (music_hub_focus == 4) music_hub_focus = 5;
    else if (music_hub_focus == 5) music_hub_focus = 2;
    else if (music_hub_focus >= 2) music_hub_focus -= 2;
  } else if (keycode == SDLK_DOWN) {
    if (music_hub_focus < 2) music_hub_focus += 2;
    else if (music_hub_focus < 4) music_hub_focus = 5;
    else if (has_now) music_hub_focus = 4;
  } else if (keycode == SDLK_BACKSPACE && !repeat) {
    music_hub_library = music_daily_mix = false;
    mode = 3;
  } else if (keycode == SDLK_RETURN && !repeat) {
    if (music_hub_focus == 5) { music_pick_search(); return; }
    if (music_hub_focus == 4 && has_now) {
      artist_profile_open(artist, MUSIC_HUB_MODE);
      return;
    }
    music_hub_library = true;
    if (music_hub_focus == 3) {
      playlists_picker_open(MUSIC_HUB_MODE);
      return;
    }
    category = 1;
    favorites_view = music_hub_focus == 0;
    music_daily_mix = music_hub_focus == 1;
    menu_search[0] = 0;
    menu_search_kb = false;
    scan_automatic_media();
  }
}
