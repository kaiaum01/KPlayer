/* R36S YouTube Music & Video player. All network operations run outside SDL's render loop. */
#ifndef KPLAYER_YOUTUBE_MUSIC_H
#define KPLAYER_YOUTUBE_MUSIC_H
#define YOUTUBE_MODE 22
#define YOUTUBE_LIMIT 96
#define YOUTUBE_STREAM_TXT ".youtube-stream.txt"
#define YOUTUBE_ART_JPG ".youtube-art.jpg"
#define YOUTUBE_PLAY_ART_JPG ".youtube-play-art.jpg"
#define YT_RECENT_FILE ".youtube-recent.tsv"
enum { YT_HOME, YT_SEARCH, YT_LIBRARY };
enum { YT_RECENT, YT_LIKED, YT_GROUPS, YT_CONTENT };
enum { YT_IDLE, YT_FEED, YT_FIND, YT_ACCOUNT, YT_LOGIN, YT_LOGOUT, YT_GROUP, YT_PLAY };
typedef struct { char id[132], title[256], channel[128], duration[24]; } YoutubeRow;
static YoutubeRow youtube_rows[YOUTUBE_LIMIT], yt_queue[YOUTUBE_LIMIT], yt_pending[YOUTUBE_LIMIT];
static int youtube_count, youtube_selection, youtube_return_mode = 3, yt_tab, yt_library;
static int yt_queue_count, yt_queue_idx, yt_pending_idx, yt_pending_count, yt_job;
static bool youtube_music_tab = true, youtube_pending_is_music, yt_typing, yt_symbols;
static int yt_row, yt_col;
static char yt_query[256], youtube_playing_id[24], yt_art_id[24], yt_thumb_target[24];
static char yt_play_art_id[24], yt_play_thumb_target[24];
static pid_t youtube_job_pid, youtube_thumb_pid, youtube_play_thumb_pid, yt_relay;
static SDL_Texture *yt_art, *yt_qr;
static SDL_Rect yt_art_src, yt_qr_src;
static char yt_code[32];
static uint32_t yt_thumb_due;

static int yt_queue_size(void) { return yt_queue_count; }
static int yt_queue_index(void) { return yt_queue_idx; }
static const char *yt_queue_title(int idx) {
  return (idx >= 0 && idx < yt_queue_count) ? yt_queue[idx].title : "";
}

static bool youtube_valid_id(const char *id) {
  return id && strlen(id) == 11 &&
         strspn(id, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == 11;
}

static bool youtube_valid_relay_url(const char *url) {
  if (!url || strncmp(url, "http://127.0.0.1:", 17) != 0) return false;
  char *end = NULL;
  long port = strtol(url + 17, &end, 10);
  if (!end || end == url + 17 || port < 1 || port > 65535 || *end != '/') return false;
  const char *tok = end + 1;
  return strlen(tok) == 40 && strspn(tok, "0123456789abcdef") == 40;
}

static char *yt_split_tab(char **cursor) {
  if (!cursor || !*cursor) return NULL;
  char *start = *cursor;
  char *sep = strchr(start, '\t');
  if (sep) {
    *sep = 0;
    *cursor = sep + 1;
  } else {
    *cursor = NULL;
  }
  return start;
}

static const char *yt_file(void) {
  if (yt_tab == YT_SEARCH) return youtube_music_tab ? ".youtube-search-m.tsv" : ".youtube-search-v.tsv";
  if (yt_tab == YT_LIBRARY) {
    const char *files[] = {YT_RECENT_FILE, ".youtube-liked.tsv", ".youtube-groups.tsv", ".youtube-playlist.tsv"};
    int sec = (yt_library >= 0 && yt_library < 4) ? yt_library : 0;
    return files[sec];
  }
  return youtube_music_tab ? ".youtube-music.tsv" : ".youtube-video.tsv";
}

static void youtube_load_tsv(void) {
  youtube_count = youtube_selection = 0;
  FILE *f = fopen(yt_file(), "r");
  if (!f) return;
  char line[1536];
  while (youtube_count < YOUTUBE_LIMIT && fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    char *cur = line;
    char *id = yt_split_tab(&cur);
    char *name = yt_split_tab(&cur);
    char *by = yt_split_tab(&cur);
    char *col4 = yt_split_tab(&cur);
    if (!id || !name || !by || !id[0] || !name[0]) continue;
    if (yt_tab == YT_LIBRARY && yt_library == YT_GROUPS) {
      if (strncmp(id, "P:", 2) && strncmp(id, "C:", 2)) continue;
    } else if (!youtube_valid_id(id)) {
      continue;
    }
    YoutubeRow *r = &youtube_rows[youtube_count++];
    snprintf(r->id, sizeof(r->id), "%.130s", id);
    snprintf(r->title, sizeof(r->title), "%.255s", name);
    snprintf(r->channel, sizeof(r->channel), "%.127s", by[0] ? by : "YouTube");
    r->duration[0] = 0;
    if (col4 && col4[0] && strncmp(col4, "http", 4) != 0 && strcmp(col4, "-") != 0) {
      snprintf(r->duration, sizeof(r->duration), "%.23s", col4);
    }
  }
  fclose(f);
  yt_thumb_due = SDL_GetTicks() + 180;
}

static void yt_remember(const YoutubeRow *r) {
  if (!r || !youtube_valid_id(r->id)) return;
  FILE *out = fopen(YT_RECENT_FILE ".tmp", "w");
  if (!out) return;
  bool ok = fprintf(out, "%s\t%s\t%s\t%s\n", r->id, r->title, r->channel, r->duration) > 0;
  FILE *in = fopen(YT_RECENT_FILE, "r");
  if (in) {
    char line[1024];
    int count = 1;
    while (count < 48 && fgets(line, sizeof(line), in)) {
      if (!(strncmp(line, r->id, 11) == 0 && line[11] == '\t')) {
        if (fputs(line, out) == EOF) ok = false;
        count++;
      }
    }
    fclose(in);
  }
  if (fflush(out) != 0) ok = false;
  if (fclose(out) != 0) ok = false;
  if (ok) rename(YT_RECENT_FILE ".tmp", YT_RECENT_FILE);
  else unlink(YT_RECENT_FILE ".tmp");
}

/* Bounded non-blocking process termination so SDL never hangs on stuck network calls. */
static void yt_kill(pid_t *pid) {
  if (!pid || *pid <= 0) return;
  pid_t target = *pid;
  kill(-target, SIGTERM);
  for (int i = 0; i < 15; i++) {
    int status = 0;
    pid_t res = waitpid(target, &status, WNOHANG);
    if (res > 0 || (res < 0 && errno != EINTR)) {
      *pid = 0;
      return;
    }
    SDL_Delay(10);
  }
  kill(-target, SIGKILL);
  for (int i = 0; i < 15; i++) {
    int status = 0;
    pid_t res = waitpid(target, &status, WNOHANG);
    if (res > 0 || (res < 0 && errno != EINTR)) {
      *pid = 0;
      return;
    }
    SDL_Delay(10);
  }
  *pid = 0;
}

static void yt_stop_relay(void) { yt_kill(&yt_relay); }

static void yt_close_qr(void) {
  if (yt_qr) SDL_DestroyTexture(yt_qr);
  yt_qr = NULL;
  yt_qr_src = (SDL_Rect){0, 0, 0, 0};
  yt_code[0] = 0;
  unlink(".youtube-code");
  unlink(".youtube-qr.png");
}

static void yt_cancel(void) {
  yt_kill(&youtube_job_pid);
  if (yt_job == YT_LOGIN) yt_close_qr();
  yt_job = YT_IDLE;
  unlink(YOUTUBE_STREAM_TXT);
}

static bool yt_spawn(pid_t *pid, char **args) {
  if (!pid || !args || !args[0]) return false;
  posix_spawnattr_t attr;
  if (posix_spawnattr_init(&attr)) return false;
  int err = posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) ||
            posix_spawnattr_setpgroup(&attr, 0) ||
            posix_spawnp(pid, "python3", NULL, &attr, args, environ);
  posix_spawnattr_destroy(&attr);
  if (err) {
    *pid = 0;
    notify("Falha ao iniciar o YouTube");
  }
  return !err;
}

static void yt_run(int job, const char *option, const char *value, const char *dest, const char *kind) {
  if (preview_mode) return;
  yt_cancel();
  char *args[] = {"python3", "youtube_fetch.py", (char *)option, (char *)value,
                  "--out", (char *)dest, "--kind", (char *)(kind ? kind : "music"), NULL};
  if (yt_spawn(&youtube_job_pid, args)) yt_job = job;
}

static void yt_edit(void) {
  yt_row = 1;
  yt_col = 0;
  yt_typing = true;
  yt_symbols = false;
}

static void yt_view(int tab, int section) {
  yt_cancel();
  yt_tab = (tab >= 0 && tab < 3) ? tab : YT_HOME;
  yt_library = (section >= 0 && section < 4) ? section : YT_RECENT;
  yt_typing = false;
  youtube_load_tsv();
  const char *kind = youtube_music_tab ? "music" : "video";
  if (yt_tab == YT_HOME && !youtube_count)
    yt_run(YT_FEED, "--mode", kind, yt_file(), kind);
  if (yt_tab == YT_SEARCH && !youtube_count && !yt_query[0]) yt_edit();
}

static void youtube_open(int return_mode) {
  youtube_return_mode = return_mode;
  mode = YOUTUBE_MODE;
  yt_view(YT_HOME, YT_RECENT);
}

static void yt_play(const YoutubeRow *rows, int count, int idx, bool music) {
  if (!rows || count <= 0 || idx < 0 || idx >= count || yt_job == YT_PLAY) return;
  if (count > YOUTUBE_LIMIT) count = YOUTUBE_LIMIT;
  if (idx >= count) return;
  const YoutubeRow *r = &rows[idx];
  if (!youtube_valid_id(r->id)) return;
  if (active && playing_youtube && !strcmp(youtube_playing_id, r->id) &&
      playing_youtube_video == !music && rows == youtube_rows) {
    toggle_pause();
    mode = music ? 4 : 1;
    return;
  }
  if (!engine || !player) {
    notify("Motor de mídia indisponível");
    return;
  }
  memcpy(yt_pending, rows, (size_t)count * sizeof(*rows));
  yt_pending_count = count;
  yt_pending_idx = idx;
  youtube_pending_is_music = music;
  yt_run(YT_PLAY, "--resolve", r->id, YOUTUBE_STREAM_TXT, music ? "music" : "video");
  notify(music ? "Preparando música..." : "Preparando vídeo...");
}

static void youtube_step(int delta) {
  if (yt_queue_count <= 0 || yt_job != YT_IDLE) return;
  int next = (yt_queue_idx + delta + yt_queue_count) % yt_queue_count;
  if (shuffle_enabled && yt_queue_count > 1)
    next = (yt_queue_idx + 1 + rand() % (yt_queue_count - 1)) % yt_queue_count;
  yt_play(yt_queue, yt_queue_count, next, !playing_youtube_video);
}

static bool youtube_start_resolved_stream(void) {
  FILE *f = fopen(YOUTUBE_STREAM_TXT, "r");
  if (!f) return false;
  char url[160] = "";
  if (!fgets(url, sizeof(url), f)) url[0] = 0;
  fclose(f);
  unlink(YOUTUBE_STREAM_TXT);
  url[strcspn(url, "\r\n")] = 0;
  if (!youtube_valid_relay_url(url) || !engine || !player) return false;
  if (yt_pending_count <= 0 || yt_pending_count > YOUTUBE_LIMIT ||
      yt_pending_idx < 0 || yt_pending_idx >= yt_pending_count)
    return false;
  const YoutubeRow *r = &yt_pending[yt_pending_idx];
  if (!youtube_valid_id(r->id)) return false;
  int previous = mode;

  libvlc_media_t *media = libvlc_media_new_location(engine, url);
  if (!media) return false;

  radio_cancel_retries();
  stop_media();
  yt_stop_relay();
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

  snprintf(current_path, sizeof(current_path), "youtube://%.11s", r->id);
  snprintf(youtube_playing_id, sizeof(youtube_playing_id), "%.11s", r->id);
  snprintf(title, sizeof(title), "%.255s", r->title);
  snprintf(media_name, sizeof(media_name), "%.255s", r->title);
  snprintf(artist, sizeof(artist), "%.127s", r->channel);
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
  yt_queue_count = yt_pending_count;
  yt_queue_idx = yt_pending_idx;
  queue_selected = yt_queue_idx;
  memcpy(yt_queue, yt_pending, (size_t)yt_queue_count * sizeof(YoutubeRow));
  yt_remember(r);
  audio_panel = 0;
  music_control_focus = -1;
  if (previous != YOUTUBE_MODE) mode = previous;
  yt_play_art_id[0] = 0;
  if (yt_art && !strcmp(yt_art_id, r->id) && image_at(YOUTUBE_ART_JPG)) {
    snprintf(yt_play_art_id, sizeof(yt_play_art_id), "%.11s", r->id);
  }
  return true;
}

static void yt_picture(SDL_Texture **dst, SDL_Rect *src, const char *file) {
  if (!renderer || !dst || !src || !file || !file[0]) return;
  int w, h, n;
  if (!stbi_info(file, &w, &h, &n) || w < 1 || h < 1 || w > 1024 || h > 1024) return;
  unsigned char *pixels = stbi_load(file, &w, &h, &n, 4);
  if (!pixels) return;
  if (*dst) SDL_DestroyTexture(*dst);
  *dst = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
  if (*dst) {
    SDL_UpdateTexture(*dst, NULL, pixels, w * 4);
    *src = (SDL_Rect){0, 0, w, h};
  }
  stbi_image_free(pixels);
}

static void yt_clear_library(void) {
  unlink(".youtube-liked.tsv");
  unlink(".youtube-groups.tsv");
  unlink(".youtube-playlist.tsv");
  yt_view(YT_LIBRARY, YT_RECENT);
}

static void youtube_poll(void) {
  bool ok = false;
  online_finished(&yt_relay, &ok);
  if (yt_job == YT_PLAY && access(YOUTUBE_STREAM_TXT, R_OK) == 0) {
    if (youtube_start_resolved_stream()) {
      yt_stop_relay();
      yt_relay = youtube_job_pid;
      youtube_job_pid = 0;
      yt_job = YT_IDLE;
    } else {
      yt_cancel();
      notify("Não foi possível iniciar o player");
    }
  }
  if (yt_job == YT_LOGIN && !yt_code[0]) {
    FILE *f = fopen(".youtube-code", "r");
    if (f) {
      if (fgets(yt_code, sizeof(yt_code), f)) {
        yt_code[strcspn(yt_code, "\r\n")] = 0;
        yt_picture(&yt_qr, &yt_qr_src, ".youtube-qr.png");
      }
      fclose(f);
    }
  }
  if (youtube_job_pid) {
    int status = 0;
    pid_t result = waitpid(youtube_job_pid, &status, WNOHANG);
    if (result > 0 || (result < 0 && errno != EINTR)) {
      int code = result > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : 1;
      int job = yt_job;
      youtube_job_pid = 0;
      yt_job = YT_IDLE;
      if (job == YT_LOGIN) yt_close_qr();
      if (job == YT_LOGOUT) {
        yt_clear_library();
        notify("Sessão local encerrada");
      } else if (code == 4 && job == YT_ACCOUNT) {
        yt_clear_library();
        yt_close_qr();
        yt_run(YT_LOGIN, "--account", "login", yt_file(), youtube_music_tab ? "music" : "video");
      } else if (code) {
        if (code == 3) notify("Configure youtube-server.txt para conectar a conta");
        else if (code == 2) notify("Instale yt-dlp/qjs no pacote para tocar este stream");
        else if (job == YT_PLAY) notify("Vídeo indisponível ou conexão interrompida");
        else notify("Falha no YouTube. Verifique o Wi-Fi");
      } else if (job == YT_LOGIN) {
        yt_run(YT_ACCOUNT, "--account", "library", ".youtube-liked.tsv", youtube_music_tab ? "music" : "video");
      } else {
        if (job == YT_ACCOUNT) yt_library = YT_LIKED;
        if (job == YT_GROUP) yt_library = YT_CONTENT;
        youtube_load_tsv();
      }
    }
  }
  if (online_finished(&youtube_thumb_pid, &ok)) {
    snprintf(yt_art_id, sizeof(yt_art_id), "%.11s", yt_thumb_target);
    if (yt_art) SDL_DestroyTexture(yt_art);
    yt_art = NULL;
    if (ok) {
      yt_picture(&yt_art, &yt_art_src, YOUTUBE_ART_JPG);
      if (active && playing_youtube && !strcmp(youtube_playing_id, yt_art_id) &&
          image_at(YOUTUBE_ART_JPG)) {
        snprintf(yt_play_art_id, sizeof(yt_play_art_id), "%.11s", yt_art_id);
      }
    }
  }
  if (online_finished(&youtube_play_thumb_pid, &ok)) {
    if (ok && active && playing_youtube && !strcmp(youtube_playing_id, yt_play_thumb_target)) {
      if (image_at(YOUTUBE_PLAY_ART_JPG))
        snprintf(yt_play_art_id, sizeof(yt_play_art_id), "%.11s", yt_play_thumb_target);
    }
  }
  if (preview_mode || yt_typing || yt_job == YT_LOGIN) return;
  if (!youtube_thumb_pid && mode == YOUTUBE_MODE && youtube_count > 0 && youtube_selection < youtube_count) {
    const char *id = youtube_rows[youtube_selection].id;
    if (youtube_valid_id(id) && strcmp(id, yt_art_id) && (int32_t)(SDL_GetTicks() - yt_thumb_due) >= 0) {
      snprintf(yt_thumb_target, sizeof(yt_thumb_target), "%.11s", id);
      char *args[] = {"python3", "youtube_fetch.py", "--thumb", yt_thumb_target, "--out", YOUTUBE_ART_JPG, NULL};
      yt_spawn(&youtube_thumb_pid, args);
    }
  }
  if (!youtube_play_thumb_pid && active && playing_youtube &&
      youtube_valid_id(youtube_playing_id) && strcmp(youtube_playing_id, yt_play_art_id)) {
    snprintf(yt_play_thumb_target, sizeof(yt_play_thumb_target), "%.11s", youtube_playing_id);
    char *args[] = {"python3", "youtube_fetch.py", "--thumb", yt_play_thumb_target, "--out", YOUTUBE_PLAY_ART_JPG, NULL};
    yt_spawn(&youtube_play_thumb_pid, args);
  }
}

static void youtube_shutdown(void) {
  yt_cancel();
  yt_stop_relay();
  yt_kill(&youtube_thumb_pid);
  yt_kill(&youtube_play_thumb_pid);
  yt_close_qr();
  if (yt_art) SDL_DestroyTexture(yt_art);
  yt_art = NULL;
  unlink(YOUTUBE_ART_JPG);
  unlink(YOUTUBE_PLAY_ART_JPG);
}

static void yt_start_search(void) {
  if (!yt_query[0]) return;
  yt_typing = false;
  yt_tab = YT_SEARCH;
  const char *kind = youtube_music_tab ? "music" : "video";
  yt_run(YT_FIND, "--search", yt_query, yt_file(), kind);
}

static void yt_keyboard(SDL_Keycode k) {
  int cols = yt_row ? 10 : 3;
  size_t len = strlen(yt_query);
  if (k == SDLK_UP || k == SDLK_DOWN) {
    yt_row = (yt_row + (k == SDLK_UP ? 4 : 1)) % 5;
    if (!yt_row && yt_col > 2) yt_col = 2;
  } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    yt_col = (yt_col + cols + (k == SDLK_LEFT ? -1 : 1)) % cols;
  } else if (k == SDLK_BACKSPACE) {
    if (len) yt_query[len - 1] = 0;
    else yt_typing = false;
  } else if (k == SDLK_m || (k == SDLK_RETURN && !yt_row && !yt_col)) {
    yt_start_search();
  } else if (k == SDLK_SPACE) {
    yt_symbols = !yt_symbols;
  } else if (k == SDLK_RETURN && !yt_row) {
    if (yt_col == 1) yt_query[0] = 0;
    else yt_typing = false;
  } else if (k == SDLK_RETURN && len + 1 < sizeof(yt_query)) {
    yt_query[len] = podcast_keys[yt_row - 1 + (yt_symbols ? 4 : 0)][yt_col];
    yt_query[len + 1] = 0;
  }
}

static void youtube_key(SDL_Keycode k, bool repeat) {
  bool dir = k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN;
  if (repeat && !dir) return;
  if (yt_typing) { yt_keyboard(k); return; }
  if (k == SDLK_BACKSPACE) {
    if (yt_job != YT_IDLE) yt_cancel();
    else if (yt_tab == YT_LIBRARY && yt_library == YT_CONTENT) yt_view(YT_LIBRARY, YT_GROUPS);
    else mode = youtube_return_mode;
    return;
  }
  if (yt_job == YT_LOGIN || yt_job == YT_PLAY) return;
  const char *kind = youtube_music_tab ? "music" : "video";
  if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    if (!repeat) yt_view((yt_tab + (k == SDLK_LEFT ? 2 : 1)) % 3, YT_RECENT);
  } else if ((k == SDLK_UP || k == SDLK_DOWN) && youtube_count) {
    youtube_selection = (youtube_selection + youtube_count + (k == SDLK_UP ? -1 : 1)) % youtube_count;
    yt_thumb_due = SDL_GetTicks() + 180;
  } else if (k == SDLK_SPACE) {
    youtube_music_tab = !youtube_music_tab;
    kind = youtube_music_tab ? "music" : "video";
    if (yt_tab != YT_LIBRARY) {
      yt_cancel();
      youtube_load_tsv();
      if (yt_tab == YT_SEARCH && yt_query[0]) yt_run(YT_FIND, "--search", yt_query, yt_file(), kind);
      else if (!youtube_count) yt_view(yt_tab, YT_RECENT);
    }
  } else if (k == SDLK_m) {
    if (yt_tab == YT_HOME || yt_tab == YT_SEARCH) {
      yt_cancel();
      yt_tab = YT_SEARCH;
      yt_edit();
    } else if (yt_library == YT_RECENT) {
      yt_run(YT_ACCOUNT, "--account", "library", ".youtube-liked.tsv", kind);
    } else {
      yt_view(YT_LIBRARY, yt_library == YT_LIKED ? YT_GROUPS : YT_RECENT);
    }
  } else if (k == SDLK_TAB) {
    if (yt_tab == YT_LIBRARY && yt_library != YT_RECENT) {
      yt_run(YT_LOGOUT, "--account", "logout", yt_file(), kind);
    } else if (yt_tab == YT_HOME) {
      yt_run(YT_FEED, "--mode", kind, yt_file(), kind);
    } else if (youtube_count > 0 && !(yt_tab == YT_LIBRARY && yt_library == YT_GROUPS)) {
      yt_play(youtube_rows, youtube_count, 0, youtube_music_tab);
    }
  } else if (k == SDLK_RETURN && youtube_count) {
    if (yt_tab == YT_LIBRARY && yt_library == YT_GROUPS)
      yt_run(YT_GROUP, "--group", youtube_rows[youtube_selection].id, ".youtube-playlist.tsv", kind);
    else
      yt_play(youtube_rows, youtube_count, youtube_selection, youtube_music_tab);
  } else if (k == SDLK_RETURN && yt_tab == YT_SEARCH) {
    yt_edit();
  } else if ((k == SDLK_q || k == SDLK_e) && playing_youtube && active) {
    youtube_step(k == SDLK_q ? -1 : 1);
  }
}

static void youtube_mouse_down(int mx, int my) {
  if (yt_typing || yt_job == YT_LOGIN || yt_job == YT_PLAY) return;
  if (my >= 50 && my <= 82 && mx >= 16 && mx < 624) {
    if (mx >= 400) youtube_key(SDLK_SPACE, false);
    else yt_view((mx - 16) / 128, YT_RECENT);
  } else if (mx >= 16 && mx <= 388 && my >= 90 && my <= 122) {
    youtube_key(SDLK_m, false);
  } else if (mx >= 16 && mx <= 388 && my >= 126 && my < 438) {
    int visible = 6;
    int first = youtube_selection >= visible ? youtube_selection - (visible - 1) : 0;
    int idx = first + (my - 126) / 51;
    if (idx >= 0 && idx < youtube_count) {
      if (idx == youtube_selection) youtube_key(SDLK_RETURN, false);
      else {
        youtube_selection = idx;
        yt_thumb_due = SDL_GetTicks() + 180;
      }
    }
  } else if (mx >= 408 && mx <= 616 && my >= 352 && my <= 390) {
    youtube_key(SDLK_RETURN, false);
  } else if (active && playing_youtube && mx >= 408 && mx <= 616 && my >= 398 && my <= 438) {
    mode = playing_youtube_video ? 1 : 4;
  }
}

static void draw_youtube(void) {
  backdrop();
  draw_header(youtube_music_tab ? "YouTube Music" : "YouTube");
  const char *tabs[] = {"Início", "Buscar", "Biblioteca"};
  for (int i = 0; i < 3; i++) {
    rounded(16 + i * 128, 52, 120, 28, 8, i == yt_tab ? accent : elevated);
    centered(tabs[i], 16 + i * 128, 58, 120, 13, i == yt_tab ? accent_fg : muted);
  }
  rounded(400, 52, 224, 28, 8, elevated);
  rounded(youtube_music_tab ? 400 : 512, 52, 112, 28, 8, (SDL_Color){192, 25, 42, 255});
  centered("Música", 400, 58, 112, 12, youtube_music_tab ? textc : muted);
  centered("Vídeo", 512, 58, 112, 12, youtube_music_tab ? muted : textc);
  if (yt_typing) {
    panel_card(20, 94, 600, 46, 10);
    size_t len = strlen(yt_query);
    label(len ? yt_query + (len > 45 ? len - 45 : 0) : "Digite música, artista ou vídeo",
          34, 106, 17, len ? textc : muted, 568);
    const char *buttons[] = {"Buscar", "Limpar", "Voltar"};
    for (int r = 0; r < 5; r++) for (int c = 0; c < (r ? 10 : 3); c++) {
      int w = r ? 60 : 200, x = 20 + c * w, y = 155 + r * 55;
      bool focus = yt_row == r && yt_col == c;
      char ch[2] = {r ? podcast_keys[r - 1 + (yt_symbols ? 4 : 0)][c] : 0, 0};
      card(x, y, w - 5, 46, 9, focus, panel);
      centered(r ? (ch[0] == ' ' ? "_" : ch) : buttons[c], x, y + 13, w - 5, 16, focus ? accent : textc);
    }
    label(ab_hint("B Digitar     A Apagar     X Símbolos     Y Buscar"), 28, 440, 14, muted, 580);
    return;
  }
  if (yt_job == YT_LOGIN) {
    centered("Conectar ao YouTube", 20, 94, 600, 20, textc);
    if (yt_qr) rounded_image(yt_qr, yt_qr_src, (SDL_Rect){208, 128, 224, 224}, 0);
    centered(yt_code[0] ? yt_code : "Gerando código...", 20, 358, 600, 24, accent);
    centered("Leia o QR e confirme o código na página do Google.", 20, 398, 600, 13, muted);
    centered(ab_hint("A Cancelar"), 20, 430, 600, 13, muted);
    return;
  }
  const char *sections[] = {"Recentes", "Curtidas", "Playlists e canais", "Faixas"};
  bool group = yt_tab == YT_LIBRARY && yt_library == YT_GROUPS;
  bool youtube_loading = yt_job != YT_IDLE;
  bool youtube_resolving = yt_job == YT_PLAY;

  /* Left column: search bar + track list (matches Web player flow) */
  int lx = 16, lw = 372, px = 400, pw = 224;
  panel_card(lx, 90, lw, 30, 8);
  const char *bar_text = yt_query[0] ? yt_query :
      (youtube_music_tab ? "Buscar música ou artista (Y)" : "Buscar vídeo ou canal (Y)");
  label(bar_text, lx + 12, 97, 12, yt_query[0] ? textc : muted, lw - 24);

  panel_card(lx, 126, lw, 316, 12);
  panel_card(px, 90, pw, 352, 12);

  if (youtube_count == 0) {
    centered(youtube_loading ? (yt_job == YT_FIND ? "Buscando no YouTube..." : tr("Carregando..."))
                             : tr("Nenhum item disponível"),
             lx + 16, 254, lw - 32, 14, muted);
    centered(yt_tab == YT_LIBRARY ? "Y para conectar ou alternar"
                                  : "Y para buscar por nome",
             lx + 16, 280, lw - 32, 11, dim);
  } else {
    int visible = 6;
    int first = youtube_selection >= visible ? youtube_selection - (visible - 1) : 0;
    for (int i = first; i < youtube_count && i < first + visible; i++) {
      int ry = 132 + (i - first) * 51;
      bool foc = (i == youtube_selection);
      bool is_cur = active && playing_youtube && !strcmp(youtube_playing_id, youtube_rows[i].id);
      bool has_dur = youtube_rows[i].duration[0] != 0;
      int tw = has_dur ? lw - 86 : lw - 42;
      card(lx + 8, ry, lw - 16, 46, 8, foc, panel);
      if (is_cur) rounded(lx + 8, ry + 8, 4, 30, 2, accent);
      label(youtube_rows[i].title, lx + 20, ry + 6, 13, foc ? accent : textc, tw);
      label(youtube_rows[i].channel, lx + 20, ry + 26, 11, is_cur ? accent : muted, lw - 44);
      if (has_dur) {
        label(youtube_rows[i].duration, lx + lw - 62, ry + 7, 11, foc ? accent : muted, 46);
      }
    }
  }

  /* Right preview / active miniplayer panel */
  if (youtube_count > 0 && youtube_selection < youtube_count) {
    const YoutubeRow *cur = &youtube_rows[youtube_selection];
    rounded(px + 12, 102, pw - 24, 120, 10, (SDL_Color){24, 12, 14, 255});
    if (yt_art && !strcmp(yt_art_id, cur->id)) {
      rounded_image(yt_art, yt_art_src, (SDL_Rect){px + 12, 102, pw - 24, 120}, 10);
    } else if (active && playing_youtube && !strcmp(youtube_playing_id, cur->id) && cover_texture) {
      rounded_image(cover_texture, (SDL_Rect){0, 0, cover_w, cover_h},
                    (SDL_Rect){px + 12, 102, pw - 24, 120}, 10);
    } else {
      rounded(px + 82, 138, 60, 44, 10, (SDL_Color){230, 33, 23, 255});
      transport_icon(px + 112, 160, KP_PLAY, (SDL_Color){255, 255, 255, 255});
    }
    rounded(px + 12, 232, 84, 20, 6, alpha(accent, 34));
    centered(youtube_music_tab ? "YT MUSIC" : "YOUTUBE", px + 12, 236, 84, 9, accent);
    if (cur->duration[0]) {
      rounded(px + pw - 62, 232, 50, 20, 6, elevated);
      centered(cur->duration, px + pw - 62, 236, 50, 9, muted);
    }
    wrapped(cur->title, px + 12, 260, pw - 24, 13, 17, 3, textc);
    label(cur->channel, px + 12, 316, 11, muted, pw - 24);
  }

  bool is_playing_here = active && playing_youtube && !paused && youtube_count > 0 &&
                         !strcmp(youtube_playing_id, youtube_rows[youtube_selection].id) &&
                         youtube_music_tab == !playing_youtube_video;
  rounded(px + 12, 348, pw - 24, 34, 8, accent);
  transport_icon(px + 30, 365, is_playing_here ? KP_PAUSE : KP_PLAY, accent_fg);
  label(youtube_resolving ? tr("Abrindo...")
                          : youtube_loading ? "Carregando..."
                          : group ? ab_hint("B Abrir")
                          : is_playing_here ? ab_hint("B Pausar")
                          : youtube_music_tab ? ab_hint(tr("B Ouvir música"))
                          : ab_hint(tr("B Ver vídeo")),
        px + 46, 357, 12, accent_fg, pw - 60);

  if (active && playing_youtube) {
    rounded(px + 12, 390, pw - 24, 42, 8, elevated);
    rounded_outline(px + 12, 390, pw - 24, 42, 8, alpha(accent, 90));
    transport_icon(px + 28, 411, paused ? KP_PLAY : KP_PAUSE, accent);
    label(title[0] ? title : media_name, px + 44, 397, 11, textc, pw - 64);
    label(playing_youtube_video ? "YouTube · L1/R1 faixa" : "YT Music · L1/R1 faixa",
          px + 44, 414, 9, accent, pw - 64);
  } else {
    const char *details = yt_tab == YT_LIBRARY ? sections[yt_library] :
                          yt_tab == YT_SEARCH ? (yt_query[0] ? yt_query : "Busca") :
                          "START Atualizar lista";
    centered(yt_tab == YT_LIBRARY && yt_library != YT_RECENT ? "START Sair da conta" : details,
             px + 10, 404, pw - 20, 11, muted);
  }
  const FooterHint hints[] = {
      {"DIR", "Navegar"},
      {"B", "Tocar"},
      {"X", "Modo"},
      {"Y", yt_tab == YT_LIBRARY
                ? (yt_library == YT_RECENT ? "Conta" : yt_library == YT_LIKED ? "Playlists" : "Recentes")
                : "Buscar"},
      {"A", "Voltar"}};
  footer_hints(hints, 5);
}

#endif /* KPLAYER_YOUTUBE_MUSIC_H */
