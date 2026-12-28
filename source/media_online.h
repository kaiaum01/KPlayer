/* Native podcast browser and nonblocking online media jobs. */
#define PODCAST_MODE 21
#define BLUETOOTH_MODE 25
#define PODCAST_DATA "midias/podcasts/"
#define PODCAST_LIMIT 120

enum { PODCAST_FEEDS, PODCAST_SEARCH, PODCAST_EPISODES, PODCAST_DOWNLOADS, PODCAST_DISCOVER };
enum { ONLINE_IDLE, ONLINE_SEARCH, ONLINE_FEED, ONLINE_DOWNLOAD, ONLINE_METADATA,
       ONLINE_DISCOVER, ONLINE_DISCOVER_OPEN, ONLINE_BT_SCAN, ONLINE_BT_PAIR,
       ONLINE_ARTIST, ONLINE_DISCOVER_API };
static pid_t online_job, radio_record_job;
static int online_action;
static bool radio_record_finishing;
static char metadata_track[PATH_MAX];
static bool metadata_want_lyrics, metadata_want_cover;

typedef struct {
  char name[512], source[2048], id[25], description[512];
} PodcastRow;

static PodcastRow podcast_rows[PODCAST_LIMIT], podcast_feed;
static int podcast_view, podcast_count, podcast_selection;
static int podcast_episode_return;
static int podcast_return_mode = 7;
static bool podcast_player_open = false;
static int podcast_playing_idx = -1;
static bool podcast_typing, podcast_symbols;
static int podcast_keyboard_row, podcast_keyboard_col;
static char podcast_input[512];
static char podcast_art_id[25];
static SDL_Texture *podcast_art;

static bool online_spawn(pid_t *child, char **args) {
  if (posix_spawnp(child, "python3", NULL, NULL, args, environ) == 0)
    return true;
  *child = 0;
  notify("Não foi possível iniciar o serviço de mídia");
  return false;
}

static bool online_start(int action, char **args) {
  if (online_job) {
    notify("Aguarde a operação em andamento");
    return false;
  }
  if (!online_spawn(&online_job, args)) return false;
  online_action = action;
  notify("Operação iniciada");
  return true;
}

static bool online_finished_with_status(pid_t *pid, bool *success, int *exit_code) {
  if (!*pid) return false;
  int status;
  pid_t result = waitpid(*pid, &status, WNOHANG);
  if (!result || (result < 0 && errno == EINTR)) return false;
  *pid = 0;
  int code = result > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : 1;
  *success = code == 0;
  if (exit_code) *exit_code = code;
  return true;
}

static bool online_finished(pid_t *pid, bool *success) {
  return online_finished_with_status(pid, success, NULL);
}

static char bt_addresses[32][18], bt_names[32][96];
static int bt_count, bt_selection;

static void bluetooth_load(void) {
  bt_count = bt_selection = 0;
  FILE *list = fopen("midias/.bluetooth-devices.tsv", "r");
  if (!list) return;
  char line[512];
  while (bt_count < 32 && fgets(line, sizeof(line), list)) {
    char *name = strchr(line, '\t');
    if (!name || name - line != 17) continue;
    *name++ = 0;
    name[strcspn(name, "\r\n")] = 0;
    snprintf(bt_addresses[bt_count], sizeof(bt_addresses[bt_count]), "%.17s", line);
    snprintf(bt_names[bt_count], sizeof(bt_names[bt_count]), "%.95s", name);
    bt_count++;
  }
  fclose(list);
}

static int bluetooth_return_mode = 2;

static void bluetooth_open_from(int ret_mode) {
  bluetooth_return_mode = ret_mode;
  bt_count = bt_selection = 0;
  mode = BLUETOOTH_MODE;
}

static void bluetooth_open(void) {
  bluetooth_open_from(2);
}

static void draw_bluetooth(void) {
  bool busy = (online_action == ONLINE_BT_SCAN || online_action == ONLINE_BT_PAIR);
  backdrop();
  draw_header("Bluetooth");
  label("Parear saída Bluetooth", 24, 52, 22, textc, 592);

  /* Visual action buttons matching KPlayer theme */
  rounded(24, 84, 128, 30, 8, busy ? elevated : accent);
  centered(busy ? "Buscando..." : "X  Buscar", 24, 92, 128, 12, busy ? muted : accent_fg);

  bool can_pair = bt_count > 0 && !busy;
  rounded(162, 84, 168, 30, 8, can_pair ? alpha(accent, 34) : elevated);
  rounded_outline(162, 84, 168, 30, 8, can_pair ? accent : hairline());
  centered(ab_hint("B  Parear / Conectar"), 162, 92, 168, 12, can_pair ? accent : muted);

  rounded(340, 84, 108, 30, 8, elevated);
  rounded_outline(340, 84, 108, 30, 8, hairline());
  centered(ab_hint("A  Voltar"), 340, 92, 108, 12, textc);

  if (busy)
    label("Aguarde o Bluetooth…", 24, 126, 13, accent, 592);
  else if (!bt_count) {
    panel_card(24, 128, 592, 290, 12);
    centered("Coloque o fone ou caixa em modo de pareamento", 40, 228, 560, 16, textc);
    rounded(224, 266, 192, 32, 8, accent);
    centered("X  Buscar dispositivos", 224, 274, 192, 12, accent_fg);
    centered("R36S: usa bluetoothctl + PulseAudio/PipeWire", 40, 316, 560, 11, muted);
  }
  int first = bt_selection >= 6 ? bt_selection - 5 : 0;
  for (int i = first; i < bt_count && i < first + 6; i++) {
    int y = 132 + (i - first) * 48;
    bool sel = (i == bt_selection);
    card(24, y, 592, 42, 8, sel, panel);
    label(bt_names[i], 37, y + 11, 16, sel ? accent : textc, 340);
    label(bt_addresses[i], 386, y + 13, 11, muted, 132);
    if (sel) {
      rounded(522, y + 8, 84, 26, 6, accent);
      centered("Conectar", 522, y + 14, 84, 11, accent_fg);
    }
  }
  const FooterHint hints_list[] = {{"DIR", "Selecionar"}, {"X", "Buscar"}, {"B", "Conectar"}, {"A", "Voltar"}};
  const FooterHint hints_empty[] = {{"X", "Buscar"}, {"A", "Voltar"}};
  footer_hints(bt_count ? hints_list : hints_empty, bt_count ? 4 : 2);
}

static void bluetooth_key(SDL_Keycode keycode, bool repeat) {
  if (bt_count && (keycode == SDLK_UP || keycode == SDLK_DOWN)) {
    bt_selection = (bt_selection + bt_count + (keycode == SDLK_UP ? -1 : 1)) % bt_count;
  } else if (!repeat && keycode == SDLK_BACKSPACE) {
    mode = bluetooth_return_mode;
  } else if (!repeat && keycode == SDLK_SPACE) {
    char *args[] = {"python3", "media_online.py", "bluetooth-scan", NULL};
    if (online_start(ONLINE_BT_SCAN, args)) bt_count = bt_selection = 0;
  } else if (!repeat && keycode == SDLK_RETURN && bt_count) {
    char *args[] = {"python3", "media_online.py", "bluetooth-pair", bt_addresses[bt_selection], NULL};
    online_start(ONLINE_BT_PAIR, args);
  }
}

static bool podcast_feed_auto;

static bool podcast_auto_marker(char *path, size_t size) {
  if (!podcast_feed.id[0]) return false;
  snprintf(path, size, PODCAST_DATA "auto-%s", podcast_feed.id);
  return access(path, F_OK) == 0;
}

static void podcast_load(void) {
  if (podcast_view == PODCAST_EPISODES) {
    char marker[128];
    podcast_feed_auto = podcast_auto_marker(marker, sizeof(marker));
  }
  char file[128];
  if (podcast_view == PODCAST_EPISODES)
    snprintf(file, sizeof(file), PODCAST_DATA "feed-%s.tsv", podcast_feed.id);
  else
    snprintf(file, sizeof(file), PODCAST_DATA "%s.tsv",
             podcast_view == PODCAST_SEARCH ? "search" :
             podcast_view == PODCAST_DOWNLOADS ? "downloads" :
             podcast_view == PODCAST_DISCOVER ? "discover-v2" : "feeds");
  podcast_count = podcast_selection = 0;
  FILE *listing = fopen(file, "r");
  if (!listing) return;
  char line[4096];
  while (podcast_count < PODCAST_LIMIT && fgets(line, sizeof(line), listing)) {
    char *source = strchr(line, '\t');
    if (!source) continue;
    *source++ = 0;
    char *id = strchr(source, '\t');
    if (!id) continue;
    *id++ = 0;
    if (strspn(id, "0123456789abcdef") != 24 ||
        (id[24] != '\n' && id[24] != '\t') || strlen(source) >= sizeof(podcast_rows[0].source))
      continue;
    PodcastRow *row = &podcast_rows[podcast_count++];
    snprintf(row->name, sizeof(row->name), "%.511s", line);
    snprintf(row->source, sizeof(row->source), "%.2047s", source);
    snprintf(row->id, sizeof(row->id), "%.24s", id);
    row->description[0] = 0;
    if (id[24] == '\t')
      snprintf(row->description, sizeof(row->description), "%.*s",
               (int)strcspn(id + 25, "\r\n"), id + 25);
  }
  fclose(listing);
}

static void podcast_discover(void) {
  podcast_view = PODCAST_DISCOVER;
  podcast_load();
  if (!podcast_count && !preview_mode && !online_job) {
    char *args[] = {"python3", "media_online.py", "discover", NULL};
    online_start(ONLINE_DISCOVER, args);
  }
}

static void podcast_open(int return_mode) {
  podcast_return_mode = return_mode;
  podcast_typing = false;
  podcast_player_open = false;
  podcast_discover();
  mode = PODCAST_MODE;
}

static void podcast_add(const char *url, int action) {
  char *args[] = {"python3", "media_online.py", "subscribe", (char *)url, NULL};
  online_start(action, args);
}

static void podcast_toggle_auto(void) {
  char path[128];
  if (!podcast_feed.id[0]) return;
  if (online_job) {
    notify(tr("Aguarde a operação em andamento"));
    return;
  }
  if (podcast_auto_marker(path, sizeof(path))) {
    if (unlink(path) == 0) {
      podcast_feed_auto = false;
      notify(tr("Download automático desativado"));
    } else notify(tr("Não foi possível salvar"));
    return;
  }
  FILE *marker = fopen(path, "w");
  if (!marker || fclose(marker) != 0) {
    notify(tr("Não foi possível salvar"));
    return;
  }
  podcast_feed_auto = true;
  podcast_add(podcast_feed.source, ONLINE_FEED);
}

static bool podcast_offline_path(const PodcastRow *row, char *path) {
  const char *extensions[] = {".mp3", ".aac", ".m4a", ".ogg", ".opus", ".flac", ".wav"};
  char relative[128];
  for (size_t i = 0; i < sizeof(extensions) / sizeof(*extensions); i++) {
    snprintf(relative, sizeof(relative), PODCAST_DATA "episodes/%s%s",
             row->id, extensions[i]);
    if (realpath(relative, path)) return true;
  }
  return false;
}

static void podcast_play(const PodcastRow *row) {
  if (active && playing_podcast && !strcmp(current_path, row->source)) {
    toggle_pause();
    return;
  }
  char local[PATH_MAX];
  if (podcast_offline_path(row, local)) {
    if (active && playing_podcast && !strcmp(current_path, local)) {
      toggle_pause();
      return;
    }
    clear_queue();
    play_path(local);
    if (!active || strcmp(current_path, local)) return;
  } else {
    if (podcast_view == PODCAST_DOWNLOADS) {
      notify("Arquivo baixado não encontrado");
      return;
    }
    if (!engine || !player) {
      notify("Motor de mídia indisponível");
      return;
    }
    libvlc_media_t *media = libvlc_media_new_location(engine, row->source);
    if (!media) return;
    radio_cancel_retries();
    stop_media();
    clear_queue();
    sfx_release_device();
    if (p_libvlc_media_add_option) {
      p_libvlc_media_add_option(media, ":no-video");
      p_libvlc_media_add_option(media, ":network-caching=1500");
      p_libvlc_media_add_option(media, ":http-reconnect");
    }
    libvlc_media_player_set_media(player, media);
    libvlc_media_release(media);
    mode = PODCAST_MODE;
    if (libvlc_media_player_play(player) < 0) {
      notify("Falha ao iniciar o episódio");
      return;
    }
    snprintf(current_path, sizeof(current_path), "%s", row->source);
    snprintf(media_name, sizeof(media_name), "%s", row->name);
    snprintf(media_format, sizeof(media_format), "PODCAST");
    media_size_known = false;
    media_size_bytes = 0;
    media_sample_rate = media_channels = media_bitrate_kbps = 0;
    load_cover("");
    lyric_count = plain_count = 0;
    artist[0] = album[0] = 0;
    meta_pending = false;
    resume_pending_ms = -1;
    paused = false;
    active = playing_audio = true;
  }
  snprintf(title, sizeof(title), "%s", row->name);
  playing_podcast = true;
  mode = PODCAST_MODE;
}

static void podcast_step_episode(int delta) {
  if ((podcast_view != PODCAST_EPISODES && podcast_view != PODCAST_DOWNLOADS) || podcast_count <= 0)
    return;
  int base = podcast_playing_idx >= 0 && podcast_playing_idx < podcast_count
                 ? podcast_playing_idx
                 : podcast_selection;
  int next = (base + delta + podcast_count) % podcast_count;
  podcast_playing_idx = next;
  podcast_selection = next;
  podcast_play(&podcast_rows[next]);
}

static void podcast_mouse_down(int mx, int my) {
  if (podcast_typing) return;
  if (podcast_player_open) {
    /* ← Episódios back button */
    if (mx >= 20 && mx <= 138 && my >= 44 && my <= 70) {
      podcast_player_open = false;
      return;
    }
    /* Seek bar */
    if (mx >= 86 && mx <= 554 && my >= 402 && my <= 428) {
      long long len = duration_ms();
      if (len > 0 && active && player) {
        double ratio = fmax(0.0, fmin(1.0, (double)(mx - 86) / 468.0));
        long long target = (long long)(ratio * (double)len);
        seek_media(target - now_ms());
      }
      return;
    }
    /* Transport row centered at cx=320, cy=445 */
    if (my >= 428 && my <= 468) {
      if (mx >= 202 && mx <= 236) podcast_step_episode(-1);
      else if (mx >= 252 && mx <= 290) seek_media(-10000);
      else if (mx >= 300 && mx <= 340) toggle_pause();
      else if (mx >= 350 && mx <= 388) seek_media(10000);
      else if (mx >= 404 && mx <= 438) podcast_step_episode(1);
    }
    return;
  }
  /* Clicking mini-player bar in episode/show list reopens the full Episode Player */
  if (playing_podcast && mx >= 16 && mx <= 624 && my >= 376 && my <= 466) {
    podcast_player_open = true;
  }
}

static const char *podcast_keys[] = {
    "1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm. _",
    ":/?&=%+#@~", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.,_"};

static SDL_Color podcast_tint;
static SDL_Rect podcast_src;
static void load_podcast_art(const PodcastRow *row) {
  if (strcmp(row->id, podcast_art_id)) {
    if (podcast_art) SDL_DestroyTexture(podcast_art);
    podcast_art = NULL;
    snprintf(podcast_art_id, sizeof(podcast_art_id), "%s", row->id);
    char file[128];
    snprintf(file, sizeof(file), PODCAST_DATA "art-%s", row->id);
    int w, h, channels;
    if (stbi_info(file, &w, &h, &channels) && w > 0 && h > 0 && w <= 512 && h <= 512) {
      unsigned char *pixels = stbi_load(file, &w, &h, &channels, 4);
      if (pixels) {
        podcast_art = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                        SDL_TEXTUREACCESS_STATIC, w, h);
        if (podcast_art) {
          podcast_tint = artwork_color(pixels, w, h);
          podcast_src = (SDL_Rect){0, 0, w, h};
          SDL_SetTextureBlendMode(podcast_art, SDL_BLENDMODE_BLEND);
          SDL_UpdateTexture(podcast_art, NULL, pixels, w * 4);
        }
        stbi_image_free(pixels);
      }
    }
  }
}

static void draw_podcast_art(const PodcastRow *row, int x, int y, int size) {
  load_podcast_art(row);
  if (podcast_art) {
    SDL_Rect dst = {x, y, size, size};
    rounded_image(podcast_art, podcast_src, dst, 10);
  } else {
    rounded(x, y, size, size, 8, elevated);
    icon(0, x + size / 4, y + size / 4, size / 2, accent);
  }
}

static void draw_podcasts(void) {
  bool show_player = !podcast_typing && podcast_player_open && (playing_podcast ||
      (podcast_count > 0 && (podcast_view == PODCAST_EPISODES || podcast_view == PODCAST_DOWNLOADS)));
  const PodcastRow *art_row = &podcast_feed;
  if (show_player) {
    if (!podcast_feed.id[0] && podcast_selection >= 0 && podcast_selection < podcast_count)
      art_row = &podcast_rows[podcast_selection];
    load_podcast_art(art_row);
    player_backdrop(podcast_art, podcast_tint);
  } else backdrop();
  draw_header("PODCASTS");
  if (podcast_typing) {
    size_t len = strlen(podcast_input);
    label(tr("Digite o nome do podcast ou a URL do feed RSS"), 24, 49, 17, textc, 590);
    panel_card(24, 79, 592, 48, 10);
    label(podcast_input + (len > 55 ? len - 55 : 0), 38, 92, 18, textc, 562);
    const char *actions[] = {tr("Confirmar"), tr("Símbolos / ABC"), tr("Voltar")};
    for (int c = 0; c < 3; c++) {
      bool focus = podcast_keyboard_row == 0 && podcast_keyboard_col == c;
      card(24 + c * 200, 138, 192, 38, 10, focus, panel);
      centered(actions[c], 24 + c * 200, 147, 192, 14, textc);
    }
    for (int r = 0; r < 4; r++)
      for (int c = 0; c < 10; c++) {
        bool focus = podcast_keyboard_row == r + 1 && podcast_keyboard_col == c;
        char ch[2] = {podcast_keys[r + (podcast_symbols ? 4 : 0)][c], 0};
        int x = 24 + c * 60, y = 190 + r * 58;
        card(x, y, 54, 48, 10, focus, panel);
        centered(ch[0] == ' ' ? "ESP" : ch, x, y + 13, 54, 16, textc);
      }
    const FooterHint hints[] = {{"DIR", "Mover"}, {"B", "Digitar"}, {"X", "Símbolos"}, {"START", "Buscar"}, {"A", "Apagar"}};
    footer_hints(hints, 5);
    return;
  }

  /* Dedicated Music-Player-style Episode Player (v3.0.4 Console Blade) */
  if (show_player) {
    const char *show_lbl = podcast_feed.name[0] ? podcast_feed.name : tr("Episódios baixados");
    bool on_air = playing_podcast && active && !paused;
    long long pos = now_ms(), len = duration_ms();
    double amt = len > 0 ? fmax(0.0, fmin(1.0, (double)pos / (double)len)) : 0.0;
    char cur_s[24], dur_s[24];
    time_string(pos, cur_s, sizeof(cur_s));
    if (len > 0) time_string(len, dur_s, sizeof(dur_s));
    else snprintf(dur_s, sizeof(dur_s), "--:--");

    /* Top bar: back pill + episode index */
    rounded(20, 44, 118, 26, 8, elevated);
    rounded_outline(20, 44, 118, 26, 8, hairline());
    centered("← Episódios", 20, 50, 118, 11, textc);
    if (podcast_count > 0 && podcast_playing_idx >= 0) {
      char ep_tag[40];
      snprintf(ep_tag, sizeof(ep_tag), "EP %d / %d", podcast_playing_idx + 1, podcast_count);
      rounded(522, 44, 98, 26, 8, alpha(accent, 34));
      centered(ep_tag, 522, 50, 98, 11, accent);
    }
    label(show_lbl, 150, 50, 12, muted, 360);

    /* Left artwork hero card */
    rounded(20, 82, 206, 300, 16, mix(panel, bg, 0.22f));
    rounded_outline(20, 82, 206, 300, 16, alpha(accent, 52));
    draw_podcast_art(art_row, 30, 92, 186);
    centered(show_lbl, 30, 286, 186, 13, accent);
    centered(on_air ? "NO AR" : tr("PAUSADO"), 30, 312, 186, 11, on_air ? accent : muted);
    visualizer(46, 338, 154, 24, 18, on_air);

    /* Right episode metadata card */
    rounded(242, 82, 378, 300, 16, mix(panel, bg, 0.22f));
    rounded_outline(242, 82, 378, 300, 16, hairline());
    rounded(260, 100, 118, 22, 6, on_air ? alpha(accent, 40) : elevated);
    centered(on_air ? "REPRODUZINDO" : tr("PAUSADO"), 260, 105, 118, 10, on_air ? accent : muted);
    const char *ep_title = title[0] ? title : (podcast_count ? podcast_rows[podcast_selection].name : show_lbl);
    wrapped(ep_title, 260, 138, 342, 20, 26, 4, textc);
    if (podcast_feed.description[0])
      wrapped(podcast_feed.description, 260, 262, 342, 13, 18, 4, muted);
    label(ab_hint("DIR ←/→ ±10s   •   ↑/↓ Episódio   •   A Voltar"), 260, 352, 10, dim, 342);

    /* Bottom Music-Player-style transport bar */
    rounded(20, 396, 600, 72, 14, mix(panel, bg, 0.14f));
    rounded_outline(20, 396, 600, 72, 14, alpha(accent, 68));
    const int bx = 86, bw = 468, by = 414;
    rounded(bx, by, bw, 5, 3, track_color());
    int fill = (int)(bw * amt);
    if (fill > 0) rounded(bx, by, fill > 5 ? fill : 5, 5, 3, accent);
    media_ui_circle(bx + fill, by + 2, 5, textc);
    label(cur_s, 30, 409, 11, muted, 50);
    label(dur_s, 562, 409, 11, dim, 50);

    int cx = 320, cy = 445;
    /* Prev episode */
    fill_circle(cx - 102, cy, 14, mix(elevated, textc, 0.06f));
    media_ui_skip(cx - 102, cy, false);
    /* -10s */
    rounded(cx - 68, cy - 12, 38, 24, 8, mix(elevated, textc, 0.06f));
    centered("-10s", cx - 68, cy - 6, 38, 10, textc);
    /* Play / Pause glowing disc */
    play_disc(cx, cy, 18, on_air);
    /* +10s */
    rounded(cx + 30, cy - 12, 38, 24, 8, mix(elevated, textc, 0.06f));
    centered("+10s", cx + 30, cy - 6, 38, 10, textc);
    /* Next episode */
    fill_circle(cx + 102, cy, 14, mix(elevated, textc, 0.06f));
    media_ui_skip(cx + 102, cy, true);
    return;
  }

  const char *heading[] = {tr("Feeds salvos"), tr("Resultados da busca"), podcast_feed.name,
                           tr("Episódios baixados"), tr("Em destaque")};
  label(heading[podcast_view], 24, 51, 22, textc, 470);
  label(tr("L2 Rádios"), 525, 55, 13, accent, 92);
  if (playing_podcast)
    label(title, 24, 82, 13, accent, 300);
  else if (!podcast_count)
    label(online_action == ONLINE_DISCOVER ? tr("Carregando...") : tr("Nenhum item nesta lista"),
          24, 82, 14, muted, 300);
  if (podcast_view == PODCAST_EPISODES)
    label(tr(podcast_feed_auto ? "R2 Download automático ligado" : "R2 Ativar download automático"),
          400, 82, 11, accent, 224);
  const char *shortcuts[] = {tr("X Buscar / RSS  •  Y Baixados"),
                             ab_hint(tr("B Adicionar  •  X Nova busca")),
                             ab_hint(tr("B Ouvir  •  X Baixar  •  Y Atualizar")),
                             ab_hint(tr("B Ouvir  •  Y Destaques")),
                             ab_hint(tr("B Abrir  •  X Buscar  •  Y Salvos"))};
  {
    int lx = 16, lw = 372, px = 400, pw = 224;
    panel_card(lx, 105, lw, 339, 12);
    panel_card(px, 105, pw, 339, 12);
    label(shortcuts[podcast_view], lx + 12, 115, 12, muted, lw - 24);
    if (podcast_count) {
      const PodcastRow *featured = podcast_view == PODCAST_EPISODES ? &podcast_feed : &podcast_rows[podcast_selection];
      draw_podcast_art(featured, px + 52, 117, 120);
      label(featured->name, px + 12, 248, 22, textc, pw - 24);
      wrapped(featured->description, px + 12, 280, pw - 24, 14, 17, 3, muted);
    }
    bool on_air = playing_podcast && active && !paused;
    if (playing_podcast) {
      long long pos = now_ms(), len = duration_ms();
      double amt = len > 0 ? fmax(0.0, fmin(1.0, (double)pos / (double)len)) : 0.0;
      char cur_s[24], dur_s[24];
      time_string(pos, cur_s, sizeof(cur_s));
      if (len > 0) time_string(len, dur_s, sizeof(dur_s));
      else snprintf(dur_s, sizeof(dur_s), "--:--");
      label(title[0] ? title : media_name, px + 12, 336, 12, textc, pw - 24);
      const int bx = px + 12, bw = pw - 24, by = 358;
      rounded(bx, by, bw, 4, 2, track_color());
      int fill = (int)(bw * amt);
      if (fill > 0) rounded(bx, by, fill > 4 ? fill : 4, 4, 2, accent);
      media_ui_circle(bx + fill, by + 2, 4, textc);
      label(cur_s, bx, 366, 9, muted, 52);
      label(dur_s, bx + bw - 42, 366, 9, dim, 42);
      visualizer(px + 12, 381, pw - 24, 14, 16, on_air);
      int cx = px + pw / 2, cy = 416;
      fill_circle(cx - 46, cy, 13, mix(elevated, textc, 0.06f));
      media_ui_skip(cx - 46, cy, false);
      fill_circle(cx + 46, cy, 13, mix(elevated, textc, 0.06f));
      media_ui_skip(cx + 46, cy, true);
      play_disc(cx, cy, 17, on_air);
      centered(ab_hint("B  Abrir player completo"), px + 12, 434, pw - 24, 9, accent);
    } else {
      visualizer(px + 12, 367, pw - 24, 19, 16, on_air);
      rounded(px + 12, 397, pw - 24, 32, 6, accent);
      transport_icon(px + 30, 413, KP_PLAY, accent_fg);
      label(podcast_view == PODCAST_EPISODES || podcast_view == PODCAST_DOWNLOADS ? ab_hint(tr("B Ouvir")) : ab_hint(tr("B Abrir")),
            px + 47, 405, 13, accent_fg, pw - 61);
    }

    int first = podcast_selection >= 6 ? podcast_selection - 5 : 0;
    for (int i = first; i < podcast_count && i < first + 6; i++) {
      int y = 138 + (i - first) * 49;
      bool focus = i == podcast_selection;
      card(lx + 12, y, lw - 24, 43, 8, focus, panel);
      label(podcast_rows[i].name, lx + 24, y + 7, 17, focus ? accent : textc, lw - 48);
      label(podcast_rows[i].description, lx + 24, y + 26, 11, muted, lw - 48);
    }
    const FooterHint hints[] = {
        {"DIR", playing_podcast ? "Lista / ±10s" : "Navegar"},
        {"B", podcast_view == PODCAST_EPISODES || podcast_view == PODCAST_DOWNLOADS ? "Ouvir / Pausa" : "Abrir"},
        {"X", podcast_view == PODCAST_EPISODES ? "Baixar" : "Buscar"},
        {"Y", "Salvos / Baix."},
        {"A", "Voltar"}};
    footer_hints(hints, 5);
  }
}

static void podcast_submit(void) {
  if (!podcast_input[0]) return;
  if (!strncmp(podcast_input, "https://", 8) || !strncmp(podcast_input, "http://", 7)) {
    podcast_add(podcast_input, ONLINE_FEED);
  } else {
    char *args[] = {"python3", "media_online.py", "search", podcast_input, NULL};
    online_start(ONLINE_SEARCH, args);
  }
  podcast_typing = false;
}

static void podcast_key(SDL_Keycode key, bool repeat) {
  if (podcast_typing) {
    size_t len = strlen(podcast_input);
    if (key == SDLK_UP || key == SDLK_DOWN) {
      podcast_keyboard_row = (podcast_keyboard_row + (key == SDLK_UP ? 4 : 1)) % 5;
      if (!podcast_keyboard_row && podcast_keyboard_col > 2) podcast_keyboard_col = 2;
    } else if (key == SDLK_LEFT || key == SDLK_RIGHT) {
      int cols = podcast_keyboard_row ? 10 : 3;
      podcast_keyboard_col = (podcast_keyboard_col + cols + (key == SDLK_LEFT ? -1 : 1)) % cols;
    } else if (!repeat && key == SDLK_BACKSPACE) {
      if (len) podcast_input[len - 1] = 0;
      else podcast_typing = false;
    } else if (!repeat && key == SDLK_SPACE) {
      podcast_symbols = !podcast_symbols;
    } else if (!repeat && key == SDLK_TAB) {
      podcast_submit();
    } else if (!repeat && key == SDLK_RETURN) {
      if (podcast_keyboard_row && len + 1 < sizeof(podcast_input)) {
        int r = podcast_keyboard_row - 1 + (podcast_symbols ? 4 : 0);
        podcast_input[len] = podcast_keys[r][podcast_keyboard_col];
        podcast_input[len + 1] = 0;
      } else if (!podcast_keyboard_row) {
        if (!podcast_keyboard_col) podcast_submit();
        else if (podcast_keyboard_col == 1) podcast_symbols = !podcast_symbols;
        else podcast_typing = false;
      }
    }
    return;
  }
  if (podcast_player_open) {
    if (repeat) {
      if (key == SDLK_LEFT || key == SDLK_RIGHT)
        seek_media(key == SDLK_LEFT ? -10000 : 10000);
      return;
    }
    if (key == SDLK_BACKSPACE) {
      podcast_player_open = false;
    } else if (key == SDLK_RETURN || key == SDLK_TAB) {
      toggle_pause();
    } else if (key == SDLK_LEFT || key == SDLK_RIGHT) {
      seek_media(key == SDLK_LEFT ? -10000 : 10000);
    } else if (key == SDLK_q || key == SDLK_e) {
      seek_media(key == SDLK_q ? -30000 : 30000);
    } else if (key == SDLK_UP || key == SDLK_DOWN) {
      podcast_step_episode(key == SDLK_UP ? -1 : 1);
    }
    return;
  }
  if ((key == SDLK_UP || key == SDLK_DOWN) && podcast_count) {
    podcast_selection = (podcast_selection + podcast_count + (key == SDLK_UP ? -1 : 1)) % podcast_count;
    return;
  }
  if ((key == SDLK_LEFT || key == SDLK_RIGHT) && playing_podcast && active) {
    seek_media(key == SDLK_LEFT ? -10000 : 10000);
    return;
  }
  if ((key == SDLK_q || key == SDLK_e) && playing_podcast && active && !repeat) {
    seek_media(key == SDLK_q ? -30000 : 30000);
    return;
  }
  if (repeat) return;
  PodcastRow *row = podcast_count ? &podcast_rows[podcast_selection] : NULL;
  if (key == SDLK_PAGEUP) {
    mode = 7;
  } else if (key == SDLK_PAGEDOWN && podcast_view == PODCAST_EPISODES) {
    podcast_toggle_auto();
  } else if (key == SDLK_BACKSPACE) {
    if (podcast_view == PODCAST_DISCOVER) mode = podcast_return_mode;
    else if (podcast_view == PODCAST_EPISODES) {
      podcast_view = podcast_episode_return;
      podcast_load();
    }
    else podcast_discover();
  } else if (key == SDLK_TAB && playing_podcast) {
    toggle_pause();
  } else if (key == SDLK_RETURN && row) {
    if (podcast_view == PODCAST_FEEDS) {
      podcast_feed = *row;
      podcast_episode_return = PODCAST_FEEDS;
      podcast_view = PODCAST_EPISODES;
      podcast_load();
      if (!online_job && !preview_mode && podcast_feed_auto)
        podcast_add(podcast_feed.source, ONLINE_FEED);
    } else if (podcast_view == PODCAST_DISCOVER || podcast_view == PODCAST_SEARCH) {
      if (online_job) notify("Aguarde a operação em andamento");
      else {
        podcast_feed = *row;
        podcast_add(row->source, ONLINE_DISCOVER_OPEN);
      }
    } else {
      podcast_playing_idx = podcast_selection;
      podcast_player_open = true;
      podcast_play(row);
    }
  } else if (key == SDLK_SPACE) {
    if (podcast_view == PODCAST_EPISODES && row) {
      char local[PATH_MAX];
      if (podcast_offline_path(row, local)) notify("Episódio já baixado");
      else {
        char *args[] = {"python3", "media_online.py", "download", row->source, row->name, NULL};
        online_start(ONLINE_DOWNLOAD, args);
      }
    } else if (podcast_view != PODCAST_EPISODES) {
      podcast_input[0] = 0;
      podcast_keyboard_row = podcast_keyboard_col = 0;
      podcast_symbols = false;
      podcast_typing = true;
    }
  } else if (key == SDLK_m) {
    if (podcast_view == PODCAST_EPISODES) podcast_add(podcast_feed.source, ONLINE_FEED);
    else if (podcast_view == PODCAST_DOWNLOADS) podcast_discover();
    else {
      podcast_view = podcast_view == PODCAST_DISCOVER ? PODCAST_FEEDS : PODCAST_DOWNLOADS;
      podcast_load();
    }
  }
}

static void music_metadata_lookup(void) {
  if (!active || !playing_audio || playing_radio || playing_podcast) {
    notify("Abra uma música MP3 ou FLAC");
    return;
  }
  const char *extension = strrchr(current_path, '.');
  if (!extension || (strcasecmp(extension, ".mp3") && strcasecmp(extension, ".flac"))) {
    notify("Use uma faixa MP3 ou FLAC");
    return;
  }
  char sibling[PATH_MAX];
  int length = snprintf(sibling, sizeof(sibling), "%.*s.lrc",
                        (int)(extension - current_path), current_path);
  if (length < 4 || (size_t)length >= sizeof(sibling)) return;
  bool exists = access(sibling, F_OK) == 0;
  memcpy(sibling + length - 4, ".LRC", 5);
  bool want_lyrics = !exists && access(sibling, F_OK) != 0;
  bool want_cover = !cover_texture;
  if (!want_lyrics && !want_cover) {
    notify("Esta faixa já tem letra e capa");
    return;
  }
  char seconds[24];
  snprintf(seconds, sizeof(seconds), "%lld", (duration_ms() + 500) / 1000);
  char *args[] = {"python3", "media_online.py", "metadata", current_path,
                  title, artist, album, seconds, want_lyrics ? "1" : "0",
                  want_cover ? "1" : "0", NULL};
  if (online_start(ONLINE_METADATA, args)) {
    snprintf(metadata_track, sizeof(metadata_track), "%s", current_path);
    metadata_want_lyrics = want_lyrics;
    metadata_want_cover = want_cover;
  }
}

static void radio_record_stop(void) {
  if (!radio_record_job || radio_record_finishing) return;
  radio_record_finishing = true;
  kill(radio_record_job, SIGTERM);
  notify("Finalizando gravação");
}

static void radio_record_toggle(void) {
  if (radio_record_job) {
    radio_record_stop();
    return;
  }
  if (!playing_radio || !active || !radio_current_station.url[0]) {
    notify("Inicie uma estação primeiro");
    return;
  }
  const char *path = is_archr_system ?
                     "/storage/roms/musicas/Gravacoes" : "/roms/musicas/Gravacoes";
  char *args[] = {"python3", "media_online.py", "record", radio_current_station.url,
                  (char *)path, radio_current_station.name, NULL};
  if (online_spawn(&radio_record_job, args)) notify("Gravando trecho • Y encerra");
}

static char metadata_auto_last_path[PATH_MAX];
static uint32_t metadata_auto_ready_at = 0;

static void music_metadata_auto_tick(uint32_t now_ticks) {
  if ((!auto_fetch_cover && !auto_fetch_lrc) || preview_mode || online_job) return;
  if (!active || !playing_audio || playing_radio || playing_podcast || playing_youtube) return;
  if (!current_path[0]) return;
  if (strcmp(metadata_auto_last_path, current_path) != 0) {
    snprintf(metadata_auto_last_path, sizeof(metadata_auto_last_path), "%s", current_path);
    metadata_auto_ready_at = now_ticks + 1500u;
    return;
  }
  if (!metadata_auto_ready_at || (int32_t)(now_ticks - metadata_auto_ready_at) < 0) return;
  metadata_auto_ready_at = 0;
  if (!title[0] && !artist[0]) return;
  const char *extension = strrchr(current_path, '.');
  if (!extension ||
      (strcasecmp(extension, ".mp3") && strcasecmp(extension, ".flac") &&
       strcasecmp(extension, ".m4a") && strcasecmp(extension, ".ogg") &&
       strcasecmp(extension, ".opus") && strcasecmp(extension, ".aac") &&
       strcasecmp(extension, ".wav"))) return;
  bool want_cover = auto_fetch_cover && !cover_texture;
  bool want_lyrics = auto_fetch_lrc && (lyric_count == 0 && plain_count == 0);
  if (!want_cover && !want_lyrics) return;
  char seconds[24];
  snprintf(seconds, sizeof(seconds), "%lld", (duration_ms() + 500) / 1000);
  char *args[] = {"python3", "media_online.py", "metadata", current_path,
                  title, artist, album, seconds, want_lyrics ? "1" : "0",
                  want_cover ? "1" : "0", NULL};
  if (online_start(ONLINE_METADATA, args)) {
    snprintf(metadata_track, sizeof(metadata_track), "%s", current_path);
    metadata_want_lyrics = want_lyrics;
    metadata_want_cover = want_cover;
  }
}

static void artist_profile_on_done(int exit_code);
static void discover_on_done(int exit_code);

static void online_poll(void) {
  bool ok;
  int exit_code;
  if (online_finished_with_status(&online_job, &ok, &exit_code)) {
    int action = online_action;
    online_action = ONLINE_IDLE;
    if (action == ONLINE_ARTIST) {
      artist_profile_on_done(exit_code);
      return;
    }
    if (action == ONLINE_DISCOVER_API) {
      discover_on_done(exit_code);
      return;
    }
    if (action == ONLINE_BT_SCAN) {
      if (ok) bluetooth_load();
      notify(exit_code == 2 ? "Nenhum adaptador Bluetooth disponível" :
             !ok ? "Falha na busca Bluetooth • Consulte log.txt" :
             bt_count ? "Selecione um dispositivo" : "Nenhum dispositivo encontrado");
      return;
    }
    if (action == ONLINE_BT_PAIR) {
      const char *backend = getenv("KPLAYER_AOUT");
      notify(ok ? (!backend || !strcmp(backend, "alsa") ?
                   "Saída Bluetooth selecionada • Reabra o KPlayer" : "Saída Bluetooth selecionada") :
             exit_code == 3 ? "Conectado • Saída de áudio indisponível" :
                              "Falha ao parear • Ative o modo de pareamento");
      return;
    }
    if (action == ONLINE_METADATA) {
      if (ok && active && !strcmp(current_path, metadata_track)) {
        if (metadata_want_cover && !cover_texture) load_cover(current_path);
        if (metadata_want_lyrics) load_lyrics(current_path);
        bool got_lyrics = metadata_want_lyrics && (lyric_count > 0 || plain_count > 0);
        bool got_cover = metadata_want_cover && cover_texture;
        if (metadata_want_lyrics && !got_lyrics) apply_local_metadata(current_path);
        notify(got_lyrics && got_cover ? "Capa e letra salvas na música (offline)" :
               got_lyrics ? "Letra salva na música e .lrc (offline)" :
               got_cover ? "Capa salva na música (offline)" : "Dados da faixa conferidos");
      } else if (!ok && active && !strcmp(current_path, metadata_track)) {
        /* Silent on background misses unless user triggered manually */
      } else {
        notify(ok ? "Dados da faixa anterior salvos" : "Não foi possível obter letra ou capa");
      }
      return;
    }
    if (ok && mode == PODCAST_MODE && (action == ONLINE_SEARCH || action == ONLINE_FEED)) {
      if (action == ONLINE_SEARCH) podcast_view = PODCAST_SEARCH;
      else if (podcast_view != PODCAST_EPISODES) podcast_view = PODCAST_FEEDS;
      podcast_load();
    }
    if (ok && mode == PODCAST_MODE && action == ONLINE_DISCOVER && podcast_view == PODCAST_DISCOVER)
      podcast_load();
    if (ok && mode == PODCAST_MODE && action == ONLINE_DISCOVER_OPEN &&
        (podcast_view == PODCAST_DISCOVER || podcast_view == PODCAST_SEARCH)) {
      podcast_episode_return = podcast_view;
      podcast_view = PODCAST_EPISODES;
      podcast_load();
    }
    if (ok && mode == PODCAST_MODE && action == ONLINE_DOWNLOAD && podcast_view == PODCAST_DOWNLOADS)
      podcast_load();
    notify(!ok ? "Falha na operação • Consulte log.txt" :
           action == ONLINE_DOWNLOAD ? "Episódio disponível offline" : "Lista atualizada");
  }
  if (online_finished(&radio_record_job, &ok)) {
    radio_record_finishing = false;
    notify(ok ? "Trecho salvo em músicas/Gravacoes" : "Falha ao gravar • Consulte log.txt");
  }
}

static void online_shutdown(void) {
  pid_t jobs[] = {online_job, radio_record_job};
  for (size_t i = 0; i < sizeof(jobs) / sizeof(*jobs); i++) {
    pid_t pid = jobs[i];
    if (!pid) continue;
    kill(pid, SIGTERM);
    for (int tries = 0; tries < 120 && pid; tries++) {
      bool ok;
      online_finished(&pid, &ok);
      if (pid) SDL_Delay(50);
    }
    if (pid) {
      kill(pid, SIGKILL);
      while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
    }
  }
  online_job = radio_record_job = 0;
}
