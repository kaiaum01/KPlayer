/* Native YouTube Music & Video browser and miniplayer integration for R36S.
 * Uses public official YouTube Atom RSS feeds via youtube_fetch.py (no login
 * or API key required). When yt-dlp is installed on the handheld, streams play
 * directly inside K Player's native Music Player (mode 4), Video Player
 * (mode 1), and Console Blade Home miniplayer (mode 3). Falls back to
 * PilasTube.sh when available. */
#ifndef KPLAYER_YOUTUBE_MUSIC_H
#define KPLAYER_YOUTUBE_MUSIC_H

#define YOUTUBE_MODE 22
#define YOUTUBE_LIMIT 48
#define YOUTUBE_MUSIC_TSV ".youtube-music.tsv"
#define YOUTUBE_VIDEO_TSV ".youtube-video.tsv"
#define YOUTUBE_STREAM_TXT ".youtube-stream.txt"
#define YOUTUBE_ART_JPG ".youtube-art.jpg"

enum {
  YT_JOB_IDLE = 0,
  YT_JOB_FEED_MUSIC,
  YT_JOB_FEED_VIDEO,
  YT_JOB_RESOLVE,
};

typedef struct {
  char id[24];
  char title[256];
  char channel[128];
  char thumb[256];
} YoutubeRow;

static YoutubeRow youtube_rows[YOUTUBE_LIMIT];
static int youtube_count = 0;
static int youtube_selection = 0;
static int youtube_return_mode = 3;
static int youtube_playing_idx = -1;
static bool youtube_music_tab = true;
static bool youtube_loading = false;
static bool youtube_resolving = false;
static int youtube_job_kind = YT_JOB_IDLE;
static pid_t youtube_job_pid = 0;
static pid_t youtube_thumb_pid = 0;
static char youtube_playing_id[24];
static char youtube_thumb_id[24];
static char youtube_pending_id[24];
static char youtube_pending_title[256];
static char youtube_pending_channel[128];
static bool youtube_pending_is_music = true;
static char youtube_status_msg[128];

static bool youtube_valid_id(const char *id) {
  if (!id) return false;
  size_t len = strlen(id);
  if (len < 6 || len > 20) return false;
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)id[i];
    if (!isalnum(c) && c != '_' && c != '-') return false;
  }
  return true;
}

static void open_youtube_addon(void) {
  static const char *const launchers[] = {
    "../PilasTube.sh",
    "/roms/ports/PilasTube.sh",
    "/roms2/ports/PilasTube.sh",
    "/storage/roms/ports/PilasTube.sh",
  };
  char path[PATH_MAX];
  struct stat info;
  for (size_t i = 0; i < sizeof(launchers) / sizeof(launchers[0]); i++) {
    if (!realpath(launchers[i], path) || stat(path, &info) != 0 ||
        !S_ISREG(info.st_mode) || access(path, R_OK) != 0)
      continue;
    snprintf(fm_exec_target_path, sizeof(fm_exec_target_path), "%s", path);
    fm_exec_is_script = true;
    fm_exec_use_handoff = true;
    fm_exec_keep_bg_audio = false;
    running = 0;
    return;
  }
  notify(tr("Instale yt-dlp ou PilasTube para reproduzir"));
}

static void youtube_load_tsv(void) {
  const char *path = youtube_music_tab ? YOUTUBE_MUSIC_TSV : YOUTUBE_VIDEO_TSV;
  youtube_count = 0;
  youtube_selection = 0;
  FILE *f = fopen(path, "r");
  if (!f) return;
  char line[1024];
  while (youtube_count < YOUTUBE_LIMIT && fgets(line, sizeof(line), f)) {
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
    char *t1 = strchr(line, '\t');
    if (!t1) continue;
    *t1++ = 0;
    if (!youtube_valid_id(line)) continue;
    char *t2 = strchr(t1, '\t');
    if (!t2) continue;
    *t2++ = 0;
    char *t3 = strchr(t2, '\t');
    if (t3) *t3++ = 0;

    YoutubeRow *r = &youtube_rows[youtube_count++];
    snprintf(r->id, sizeof(r->id), "%.20s", line);
    snprintf(r->title, sizeof(r->title), "%s", t1);
    snprintf(r->channel, sizeof(r->channel), "%s", t2);
    snprintf(r->thumb, sizeof(r->thumb), "%s", t3 ? t3 : "");
  }
  fclose(f);
}

static bool youtube_spawn_job(int kind, char **args) {
  if (youtube_job_pid) {
    notify(tr("Aguarde o carregamento do YouTube"));
    return false;
  }
  if (!online_spawn(&youtube_job_pid, args)) return false;
  youtube_job_kind = kind;
  return true;
}

static void youtube_fetch_feed(bool music_tab) {
  if (preview_mode) return;
  const char *m = music_tab ? "music" : "video";
  const char *out = music_tab ? YOUTUBE_MUSIC_TSV : YOUTUBE_VIDEO_TSV;
  char *args[] = {"python3", "youtube_fetch.py", "--mode", (char *)m, "--out", (char *)out, NULL};
  if (youtube_spawn_job(music_tab ? YT_JOB_FEED_MUSIC : YT_JOB_FEED_VIDEO, args)) {
    youtube_loading = true;
    snprintf(youtube_status_msg, sizeof(youtube_status_msg), "%s",
             music_tab ? tr("Carregando músicas...") : tr("Carregando vídeos..."));
  }
}

static void youtube_switch_tab(bool music_tab) {
  if (youtube_music_tab == music_tab && youtube_count > 0) return;
  youtube_music_tab = music_tab;
  youtube_status_msg[0] = 0;
  youtube_load_tsv();
  if (youtube_count == 0 && !youtube_loading && !youtube_resolving) {
    youtube_fetch_feed(music_tab);
  }
}

static void youtube_open(int return_mode) {
  youtube_return_mode = return_mode;
  youtube_status_msg[0] = 0;
  youtube_load_tsv();
  mode = YOUTUBE_MODE;
  if (youtube_count == 0 && !preview_mode && !youtube_job_pid) {
    youtube_fetch_feed(youtube_music_tab);
  }
}

static void youtube_request_thumb(const char *id) {
  if (preview_mode || youtube_thumb_pid || !youtube_valid_id(id)) return;
  snprintf(youtube_thumb_id, sizeof(youtube_thumb_id), "%s", id);
  char *args[] = {"python3", "youtube_fetch.py", "--thumb", (char *)youtube_thumb_id,
                  "--out", YOUTUBE_ART_JPG, NULL};
  (void)online_spawn(&youtube_thumb_pid, args);
}

static void youtube_play_row(int idx, bool is_music) {
  if (idx < 0 || idx >= youtube_count) return;
  const YoutubeRow *r = &youtube_rows[idx];
  if (!youtube_valid_id(r->id)) return;
  if (active && playing_youtube && !strcmp(youtube_playing_id, r->id) &&
      playing_youtube_video == !is_music) {
    toggle_pause();
    mode = is_music ? 4 : 1;
    return;
  }
  if (!engine || !player) {
    notify(tr("Motor de mídia indisponível"));
    return;
  }
  if (youtube_job_pid) {
    notify(tr("Aguarde a operação em andamento"));
    return;
  }
  snprintf(youtube_pending_id, sizeof(youtube_pending_id), "%s", r->id);
  snprintf(youtube_pending_title, sizeof(youtube_pending_title), "%s", r->title);
  snprintf(youtube_pending_channel, sizeof(youtube_pending_channel), "%s", r->channel);
  youtube_pending_is_music = is_music;
  youtube_playing_idx = idx;
  youtube_selection = idx;

  const char *kind = is_music ? "music" : "video";
  char *args[] = {"python3", "youtube_fetch.py", "--resolve", (char *)youtube_pending_id,
                  "--kind", (char *)kind, "--out", YOUTUBE_STREAM_TXT, NULL};
  if (youtube_spawn_job(YT_JOB_RESOLVE, args)) {
    youtube_resolving = true;
    snprintf(youtube_status_msg, sizeof(youtube_status_msg), "%s",
             is_music ? tr("Preparando música...") : tr("Preparando vídeo..."));
    notify(youtube_status_msg);
  }
}

static void youtube_step(int delta) {
  if (youtube_count <= 0) return;
  int base = youtube_playing_idx >= 0 && youtube_playing_idx < youtube_count
                 ? youtube_playing_idx
                 : youtube_selection;
  int next = (base + delta + youtube_count) % youtube_count;
  youtube_play_row(next, !playing_youtube_video);
}

static bool youtube_start_resolved_stream(void) {
  FILE *f = fopen(YOUTUBE_STREAM_TXT, "r");
  if (!f) return false;
  char url[4096];
  if (!fgets(url, sizeof(url), f)) {
    fclose(f);
    return false;
  }
  fclose(f);
  size_t len = strlen(url);
  while (len > 0 && (url[len - 1] == '\n' || url[len - 1] == '\r')) url[--len] = 0;
  if (strncmp(url, "https://", 8) != 0) return false;
  if (!engine || !player) return false;

  libvlc_media_t *media = libvlc_media_new_location(engine, url);
  if (!media) return false;

  radio_cancel_retries();
  stop_media();
  clear_queue();
  sfx_release_device();
  if (p_libvlc_media_add_option) {
    if (youtube_pending_is_music) p_libvlc_media_add_option(media, ":no-video");
    p_libvlc_media_add_option(media, ":network-caching=1500");
    p_libvlc_media_add_option(media, ":http-reconnect");
  }
  libvlc_media_player_set_media(player, media);
  libvlc_media_release(media);
  if (libvlc_media_player_play(player) < 0) {
    notify(tr("Falha ao reproduzir do YouTube"));
    mode = YOUTUBE_MODE;
    return false;
  }

  snprintf(current_path, sizeof(current_path), "youtube://%s", youtube_pending_id);
  snprintf(youtube_playing_id, sizeof(youtube_playing_id), "%s", youtube_pending_id);
  snprintf(title, sizeof(title), "%s", youtube_pending_title);
  snprintf(media_name, sizeof(media_name), "%s", youtube_pending_title);
  snprintf(artist, sizeof(artist), "%s", youtube_pending_channel);
  snprintf(album, sizeof(album), "%s", youtube_pending_is_music ? "YouTube Music" : "YouTube");
  snprintf(media_format, sizeof(media_format), "%s", youtube_pending_is_music ? "YT MUSIC" : "YOUTUBE");
  media_size_known = false;
  media_size_bytes = 0;
  media_sample_rate = media_channels = media_bitrate_kbps = 0;
  lyric_count = plain_count = 0;
  load_cover("");
  meta_pending = false;
  resume_pending_ms = -1;
  paused = false;
  active = true;
  playing_audio = youtube_pending_is_music;
  playing_youtube = true;
  playing_youtube_video = !youtube_pending_is_music;
  mode = youtube_pending_is_music ? 4 : 1;
  if (!youtube_pending_is_music) {
    video_osd_row = 0;
    video_dock_idx = 0;
    video_locked = false;
    video_ab_a = -1;
    video_ab_b = -1;
  }
  osd_until = SDL_GetTicks() + 3500;
  show_osd = true;
  youtube_request_thumb(youtube_pending_id);
  return true;
}

static void youtube_poll(void) {
  if (youtube_job_pid) {
    int status = 0;
    pid_t res = waitpid(youtube_job_pid, &status, WNOHANG);
    if (res > 0 || (res < 0 && errno != EINTR)) {
      int code = (res > 0 && WIFEXITED(status)) ? WEXITSTATUS(status) : 1;
      int kind = youtube_job_kind;
      youtube_job_pid = 0;
      youtube_job_kind = YT_JOB_IDLE;

      if (kind == YT_JOB_FEED_MUSIC || kind == YT_JOB_FEED_VIDEO) {
        youtube_loading = false;
        bool for_music = (kind == YT_JOB_FEED_MUSIC);
        if (code == 0) {
          if (youtube_music_tab == for_music) youtube_load_tsv();
          youtube_status_msg[0] = 0;
        } else {
          snprintf(youtube_status_msg, sizeof(youtube_status_msg), "%s",
                   tr("Sem conexão ou feed indisponível"));
          notify(youtube_status_msg);
        }
      } else if (kind == YT_JOB_RESOLVE) {
        youtube_resolving = false;
        youtube_status_msg[0] = 0;
        if (code == 0) {
          if (!youtube_start_resolved_stream()) {
            notify(tr("Falha ao abrir fluxo do YouTube"));
          }
        } else if (code == 2) {
          open_youtube_addon();
        } else {
          notify(tr("Não foi possível carregar este item"));
        }
      }
    }
  }

  bool thumb_ok = false;
  if (online_finished(&youtube_thumb_pid, &thumb_ok)) {
    if (thumb_ok && active && playing_youtube &&
        !strcmp(youtube_playing_id, youtube_thumb_id)) {
      (void)image_at(YOUTUBE_ART_JPG);
    }
  }
}

static void youtube_shutdown(void) {
  pid_t jobs[] = {youtube_job_pid, youtube_thumb_pid};
  for (size_t i = 0; i < sizeof(jobs) / sizeof(*jobs); i++) {
    pid_t pid = jobs[i];
    if (!pid) continue;
    kill(pid, SIGTERM);
    for (int tries = 0; tries < 40 && pid; tries++) {
      bool ok = false;
      online_finished(&pid, &ok);
      if (pid) SDL_Delay(25);
    }
    if (pid) {
      kill(pid, SIGKILL);
      while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
    }
  }
  youtube_job_pid = 0;
  youtube_thumb_pid = 0;
  youtube_job_kind = YT_JOB_IDLE;
  youtube_loading = false;
  youtube_resolving = false;
}

static void youtube_key(SDL_Keycode k, bool repeat) {
  if ((k == SDLK_UP || k == SDLK_DOWN) && youtube_count > 0) {
    int delta = (k == SDLK_UP) ? -1 : 1;
    youtube_selection = (youtube_selection + youtube_count + delta) % youtube_count;
    return;
  }
  if ((k == SDLK_LEFT || k == SDLK_RIGHT) && !repeat) {
    youtube_switch_tab(k == SDLK_LEFT);
    return;
  }
  if (repeat) return;
  if (k == SDLK_BACKSPACE) {
    mode = youtube_return_mode;
  } else if (k == SDLK_SPACE) {
    youtube_switch_tab(!youtube_music_tab);
  } else if (k == SDLK_m) {
    youtube_fetch_feed(youtube_music_tab);
  } else if (k == SDLK_RETURN && youtube_count > 0) {
    youtube_play_row(youtube_selection, youtube_music_tab);
  } else if ((k == SDLK_q || k == SDLK_e) && playing_youtube && active) {
    youtube_step(k == SDLK_q ? -1 : 1);
  }
}

static void youtube_mouse_down(int mx, int my) {
  /* Mode tabs: Músicas / Vídeos */
  if (my >= 50 && my <= 82) {
    if (mx >= 20 && mx <= 132) { youtube_switch_tab(true); return; }
    if (mx >= 140 && mx <= 252) { youtube_switch_tab(false); return; }
  }
  /* List rows in left panel (x: 20..380, y: 108..434) */
  if (mx >= 20 && mx <= 380 && my >= 108 && my <= 434 && youtube_count > 0) {
    int visible = 6;
    int first = youtube_selection >= visible ? youtube_selection - (visible - 1) : 0;
    int idx = first + (my - 108) / 53;
    if (idx >= first && idx < youtube_count && idx < first + visible) {
      if (idx == youtube_selection) youtube_play_row(idx, youtube_music_tab);
      else youtube_selection = idx;
    }
    return;
  }
  /* Right card primary CTA / mini-player click */
  if (mx >= 404 && mx <= 616 && my >= 364 && my <= 424) {
    if (youtube_count > 0) youtube_play_row(youtube_selection, youtube_music_tab);
    return;
  }
  if (playing_youtube && active && mx >= 404 && mx <= 616 && my >= 108 && my <= 350) {
    mode = playing_youtube_video ? 1 : 4;
  }
}

static void draw_youtube(void) {
  backdrop();
  draw_header(youtube_music_tab ? "YouTube Music" : "YouTube Vídeos");

  /* Top mode tabs */
  rounded(20, 52, 112, 28, 8, youtube_music_tab ? accent : elevated);
  centered(tr("Músicas"), 20, 58, 112, 12, youtube_music_tab ? accent_fg : muted);
  rounded(140, 52, 112, 28, 8, !youtube_music_tab ? accent : elevated);
  centered(tr("Vídeos"), 140, 58, 112, 12, !youtube_music_tab ? accent_fg : muted);

  const char *status = youtube_status_msg[0]
                           ? youtube_status_msg
                           : (youtube_music_tab ? tr("Toque no player de música e miniplayer")
                                                : tr("Toque no player de vídeo e miniplayer"));
  label(status, 268, 59, 11, (youtube_loading || youtube_resolving) ? accent : muted, 352);

  /* Left list panel */
  int lx = 16, lw = 372, px = 400, pw = 224;
  panel_card(lx, 94, lw, 348, 12);
  panel_card(px, 94, pw, 348, 12);

  if (youtube_count == 0) {
    centered(youtube_loading ? tr("Carregando...") : tr("Nenhum item disponível"),
             lx + 16, 240, lw - 32, 14, muted);
    centered(tr("Y para atualizar"), lx + 16, 266, lw - 32, 11, dim);
  } else {
    int visible = 6;
    int first = youtube_selection >= visible ? youtube_selection - (visible - 1) : 0;
    for (int i = first; i < youtube_count && i < first + visible; i++) {
      int ry = 108 + (i - first) * 53;
      bool foc = (i == youtube_selection);
      bool is_cur = active && playing_youtube && !strcmp(youtube_playing_id, youtube_rows[i].id);
      card(lx + 10, ry, lw - 20, 47, 8, foc, panel);
      if (is_cur) rounded(lx + 10, ry + 8, 4, 31, 2, accent);
      label(youtube_rows[i].title, lx + 22, ry + 7, 14, foc ? accent : textc, lw - 42);
      label(youtube_rows[i].channel, lx + 22, ry + 27, 11, is_cur ? accent : muted, lw - 42);
    }
  }

  /* Right preview / active miniplayer panel */
  if (youtube_count > 0) {
    const YoutubeRow *cur = &youtube_rows[youtube_selection];
    rounded(px + 12, 108, pw - 24, 124, 10, (SDL_Color){24, 12, 14, 255});
    if (active && playing_youtube && !strcmp(youtube_playing_id, cur->id) && cover_texture) {
      rounded_image(cover_texture, (SDL_Rect){0, 0, cover_w, cover_h},
                    (SDL_Rect){px + 12, 108, pw - 24, 124}, 10);
    } else {
      rounded(px + 82, 144, 60, 44, 10, (SDL_Color){230, 33, 23, 255});
      transport_icon(px + 112, 166, KP_PLAY, (SDL_Color){255, 255, 255, 255});
    }
    rounded(px + 12, 244, 84, 20, 6, alpha(accent, 34));
    centered(youtube_music_tab ? "YT MUSIC" : "YOUTUBE", px + 12, 248, 84, 9, accent);
    wrapped(cur->title, px + 12, 272, pw - 24, 14, 18, 3, textc);
    label(cur->channel, px + 12, 332, 11, muted, pw - 24);
  }

  bool is_playing_here = active && playing_youtube && !paused;
  rounded(px + 12, 368, pw - 24, 34, 8, accent);
  transport_icon(px + 30, 385, is_playing_here ? KP_PAUSE : KP_PLAY, accent_fg);
  label(youtube_resolving ? tr("Abrindo...")
                          : youtube_music_tab ? ab_hint(tr("B Ouvir música"))
                                              : ab_hint(tr("B Ver vídeo")),
        px + 46, 377, 12, accent_fg, pw - 60);

  if (active && playing_youtube) {
    char playing_lbl[96];
    snprintf(playing_lbl, sizeof(playing_lbl), "%s: %.48s",
             playing_youtube_video ? "YT" : "YTM", title[0] ? title : media_name);
    label(playing_lbl, px + 12, 412, 10, muted, pw - 24);
  } else {
    centered(tr("Sem login • Feed oficial"), px + 12, 412, pw - 24, 10, dim);
  }

  const FooterHint hints[] = {
      {"DIR", "Navegar"},
      {"B", "Tocar"},
      {"X", "Músicas / Vídeos"},
      {"Y", "Atualizar"},
      {"A", "Voltar"}};
  footer_hints(hints, 5);
}

#endif /* KPLAYER_YOUTUBE_MUSIC_H */
