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
static char yt_query[256], youtube_playing_id[24];
static char yt_play_art_id[24], yt_play_thumb_target[24];
static pid_t youtube_job_pid, youtube_thumb_pid, youtube_play_thumb_pid, yt_relay;
typedef struct { char id[12]; SDL_Texture *texture; SDL_Rect src; } YtCard;
static YtCard yt_cards[6];
static int yt_bar,yt_button;
static bool yt_mix, yt_play_all;
static SDL_Texture *yt_qr;
static SDL_Rect yt_qr_src;
static char yt_code[32];
static uint32_t yt_thumb_due, yt_load_started;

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
  yt_bar = 0;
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
  char *args[9] = {"python3", "youtube_fetch.py", (char *)option};
  int n = 3;
  if (value) args[n++] = (char *)value;
  args[n++] = "--out";
  args[n++] = (char *)dest;
  args[n++] = "--kind";
  args[n++] = (char *)(kind ? kind : "music");
  if (job == YT_FEED || job == YT_FIND) yd_event(job == YT_FEED ? "FEED" : "SEARCH", 0, false);
  if (yt_spawn(&youtube_job_pid, args)) yt_job = job;
  else yd_event("FAILED", job, false);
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

  memcpy(yt_pending, rows, (size_t)count * sizeof(*rows));
  yt_pending_count = count;
  yt_pending_idx = idx;
  youtube_pending_is_music = music;
  yt_load_started = SDL_GetTicks();
  yd_event(music ? "MUSIC" : "VIDEO", 0, true);
  char request[32];
  snprintf(request, sizeof(request), "--resolve=%.11s", r->id);
  yt_run(YT_PLAY, request, NULL, YOUTUBE_STREAM_TXT, music ? "music" : "video");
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
  char duration[32] = "";
  if (!fgets(duration, sizeof(duration), f)) duration[0] = 0;
  char second[160] = "";
  if (fgets(second, sizeof(second), f)) second[strcspn(second, "\r\n")] = 0;
  fclose(f);
  unlink(YOUTUBE_STREAM_TXT);
  if (second[0] && (youtube_pending_is_music || !youtube_valid_relay_url(second))) return false;
  url[strcspn(url, "\r\n")] = 0;
  if (!youtube_valid_relay_url(url)) return false;
  if (yt_pending_count <= 0 || yt_pending_count > YOUTUBE_LIMIT ||
      yt_pending_idx < 0 || yt_pending_idx >= yt_pending_count)
    return false;
  const YoutubeRow *r = &yt_pending[yt_pending_idx];
  if (!youtube_valid_id(r->id)) return false;
  int previous = mode;

  radio_cancel_retries();
  stop_media();
  clear_queue();
  sfx_release_device();
  if (!yd_start_pair(url, second, youtube_pending_is_music, 0, atoll(duration))) {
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

static void yt_update_cards(void) {
  bool ok=false;
  if (online_finished(&youtube_thumb_pid,&ok)) {
    for (int i=0;i<6;i++) {
      YtCard *a=&yt_cards[i];
      if (!a->id[0] || a->texture) continue;
      char file[64];
      snprintf(file,sizeof(file),".youtube-card-%.11s.jpg",a->id);
      yt_picture(&a->texture,&a->src,file);
      unlink(file);
    }
  }
  if (youtube_thumb_pid || preview_mode || mode!=YOUTUBE_MODE || yt_typing ||
      yt_job==YT_LOGIN || yt_job==YT_PLAY || (int32_t)(SDL_GetTicks()-yt_thumb_due)<0) return;
  char ids[96]="";
  int first=youtube_selection/3*3;
  for (int i=0;i<6 && first+i<youtube_count;i++) {
    const char *id=youtube_rows[first+i].id;
    YtCard *a=&yt_cards[i];
    if (!youtube_valid_id(id) || !strcmp(a->id,id)) continue;
    if (a->texture) SDL_DestroyTexture(a->texture);
    a->texture=NULL;
    snprintf(a->id,sizeof(a->id),"%.11s",id);
    if (ids[0]) strcat(ids,",");
    strcat(ids,a->id);
  }
  if (ids[0]) {
    char *args[]={"python3","youtube_fetch.py","--cards",ids,NULL};
    yt_spawn(&youtube_thumb_pid,args);
  }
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
        yd_event("FAILED", code, false);
        if (code == 3) notify("Configure youtube-server.txt para conectar a conta");
        else if (code == 2) notify("Reinstale o pacote completo do K Player");
        else if (job == YT_PLAY) notify("YouTube falhou. Veja o diagnóstico via Wi-Fi");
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
  yt_update_cards();
  if (online_finished(&youtube_play_thumb_pid, &ok)) {
    if (!ok) snprintf(yt_play_art_id, sizeof(yt_play_art_id), "%.11s", yt_play_thumb_target);
    if (ok && active && playing_youtube && !strcmp(youtube_playing_id, yt_play_thumb_target)) {
      if (image_at(YOUTUBE_PLAY_ART_JPG))
        snprintf(yt_play_art_id, sizeof(yt_play_art_id), "%.11s", yt_play_thumb_target);
    }
  }
  if (preview_mode || yt_typing || yt_job == YT_LOGIN) return;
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
  for (int i=0;i<6;i++) if (yt_cards[i].texture) SDL_DestroyTexture(yt_cards[i].texture);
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

static void youtube_key(SDL_Keycode k, bool repeat);
/* Focus travels from the cards up through actions, search, mode and navigation. */
static void yt_activate_bar(void) {
  int row = yt_bar, col = yt_button;
  yt_bar = 0;
  const char *kind = youtube_music_tab ? "music" : "video";
  if (row == 4) {
    if (col < 3) yt_view(col, YT_RECENT);
    else {
      yt_view(YT_LIBRARY, YT_RECENT);
      yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",kind);
    }
  } else if (row == 3) {
    if (youtube_music_tab != (col == 0)) youtube_key(SDLK_SPACE,false);
  } else if (row == 2) {
    yt_cancel();
    yt_tab = YT_SEARCH;
    yt_edit();
  } else if (yt_tab == YT_LIBRARY && yt_library == YT_GROUPS) {
    youtube_key(SDLK_m,false);
  } else if (youtube_count) {
    yt_play_all = true;
    yt_mix = col != 0;
    youtube_selection = yt_mix ? rand() % youtube_count : 0;
    yt_play(youtube_rows,youtube_count,youtube_selection,youtube_music_tab);
  }
}

static void youtube_key(SDL_Keycode k, bool repeat) {
  bool dir = k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN;
  if (repeat && !dir) return;
  if (yt_typing) { yt_keyboard(k); return; }
  if (k == SDLK_BACKSPACE) {
    if (yt_job != YT_IDLE) yt_cancel();
    else if (yt_bar) yt_bar = 0;
    else if (yt_tab == YT_LIBRARY && yt_library == YT_CONTENT) yt_view(YT_LIBRARY,YT_GROUPS);
    else mode = youtube_return_mode;
    return;
  }
  if (yt_job == YT_LOGIN || yt_job == YT_PLAY) return;
  const char *kind = youtube_music_tab ? "music" : "video";
  if (k == SDLK_q || k == SDLK_e) {
    yt_view((yt_tab + (k == SDLK_q ? 2 : 1)) % 3,YT_RECENT);
  } else if (k == SDLK_UP || k == SDLK_DOWN) {
    if (yt_bar || (k == SDLK_UP && youtube_selection < 3)) {
      yt_bar += k == SDLK_UP ? 1 : -1;
      if (yt_bar > 4) yt_bar = 4;
      yt_button = yt_bar == 4 ? yt_tab : yt_bar == 3 && !youtube_music_tab ? 1 : 0;
    } else if (youtube_count) {
      int next = youtube_selection + (k == SDLK_UP ? -3 : 3);
      if (next >= youtube_count) next = youtube_count-1;
      youtube_selection = next;
    }
  } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    int step = k == SDLK_LEFT ? -1 : 1;
    if (yt_bar) {
      int count = yt_bar == 4 ? 4 : yt_bar == 2 ? 1 : 2;
      yt_button = (yt_button+step+count)%count;
    } else if (youtube_count) {
      youtube_selection = (youtube_selection+step+youtube_count)%youtube_count;
    } else if (!repeat) yt_view((yt_tab+3+step)%3,YT_RECENT);
  } else if (k == SDLK_RETURN && yt_bar) {
    yt_activate_bar();
  } else if (k == SDLK_SPACE) {
    youtube_music_tab = !youtube_music_tab;
    kind = youtube_music_tab ? "music" : "video";
    if (yt_tab != YT_LIBRARY) {
      yt_cancel();
      youtube_load_tsv();
      if (yt_tab == YT_SEARCH && yt_query[0]) yt_run(YT_FIND,"--search",yt_query,yt_file(),kind);
      else if (!youtube_count) yt_view(yt_tab,YT_RECENT);
    }
  } else if (k == SDLK_m) {
    yt_bar = 0;
    if (yt_tab != YT_LIBRARY) { yt_cancel(); yt_tab = YT_SEARCH; yt_edit(); }
    else if (yt_library == YT_RECENT) yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",kind);
    else yt_view(YT_LIBRARY,yt_library == YT_LIKED ? YT_GROUPS : YT_RECENT);
  } else if (k == SDLK_TAB) {
    if (yt_tab == YT_LIBRARY && yt_library != YT_RECENT)
      yt_run(YT_LOGOUT,"--account","logout",yt_file(),kind);
    else if (yt_tab == YT_HOME)
      yt_run(YT_FEED,"--mode",kind,yt_file(),kind);
    else if (youtube_count) { yt_bar=1; yt_button=0; yt_activate_bar(); }
  } else if (k == SDLK_RETURN && youtube_count) {
    if (yt_tab == YT_LIBRARY && yt_library == YT_GROUPS)
      yt_run(YT_GROUP,"--group",youtube_rows[youtube_selection].id,".youtube-playlist.tsv",kind);
    else {
      yt_play_all = yt_mix = false;
      yt_play(youtube_rows,youtube_count,youtube_selection,youtube_music_tab);
    }
  } else if (k == SDLK_RETURN && yt_tab == YT_SEARCH) yt_edit();
  if (dir) yt_thumb_due = SDL_GetTicks()+160;
}

static void youtube_mouse_down(int x, int y) {
  if (yt_job == YT_LOGIN || yt_job == YT_PLAY) return;
  if (yt_typing) {
    if (y >= 155 && y < 430 && x >= 20 && x < 620) {
      yt_row = (y-155)/55;
      yt_col = (x-20)/(yt_row ? 60 : 200);
      yt_keyboard(SDLK_RETURN);
    }
    return;
  }
  if (x < 10 || x >= 630 || y < 44) return;
  if (y < 82) {
    if (x > 400 && x < 481) return;
    yt_bar=4;
    yt_button=x<160?0:x<310?1:x<482?2:3;
  } else if (y < 125 && x < 240) { yt_bar=3; yt_button=x<124?0:1; }
  else if (y >= 128 && y < 166) { yt_bar=2; yt_button=0; }
  else if (y >= 171 && y < 211 && x >= 452) { yt_bar=1; yt_button=x>586; }
  else if (y >= 220 && y < 447) {
    int idx = youtube_selection/3*3 + (x-10)/209 + (y>=406 ? 3 : 0);
    if (idx >= youtube_count) return;
    yt_bar = 0;
    youtube_selection=idx;
  } else return;
  youtube_key(SDLK_RETURN,false);
}

static SDL_Color yt_green, yt_ink, yt_panel, yt_white, yt_grey;
static void yt_chip(int x,int y,int w,const char *name,bool on,int row,int col) {
  rounded(x,y,w,32,8,on ? yt_green : yt_panel);
  if (yt_bar==row && yt_button==col) rounded_outline(x-2,y-2,w+4,36,10,yt_white);
  centered(name,x,y+8,w,14,on ? yt_ink : yt_white);
}

static void draw_youtube(void) {
  rect(0,0,640,480,bg);
  yt_green = accent;
  yt_ink = accent_fg;
  yt_panel = elevated;
  yt_white = textc;
  yt_grey = muted;
  draw_header("YouTube");
  if (yt_job == YT_PLAY) {
    const YoutubeRow *r = &yt_pending[yt_pending_idx];
    uint32_t elapsed = SDL_GetTicks() - yt_load_started;
    char status[72];
    snprintf(status, sizeof(status), "Abrindo %s no YouTube   %us",
             youtube_pending_is_music ? "música" : "vídeo", (unsigned)(elapsed / 1000));
    rounded(160,80,320,180,14,panel);
    transport_icon(320,170,KP_PLAY,accent);
    for (int i = 0; i < 6; i++) {
      YtCard *art = &yt_cards[i];
      if (art->texture && !strcmp(art->id, r->id)) {
        SDL_Rect crop = art->src;
        if (crop.h*16 > crop.w*9) { crop.h = crop.w*9/16; crop.y = (art->src.h-crop.h)/2; }
        rounded_image(art->texture,crop,(SDL_Rect){160,80,320,180},14);
        break;
      }
    }
    label(r->title,60,282,21,textc,520);
    label(r->channel,60,314,16,muted,520);
    rounded(60,354,520,6,3,elevated);
    rounded(60+abs((int)((elapsed/3)%880)-440),354,80,6,3,accent);
    centered(status,10,380,620,16,textc);
    centered(ab_hint("A Cancelar"),10,426,620,14,muted);
    return;
  }
  if (yt_typing) {
    panel_card(20, 94, 600, 46, 10);
    size_t len = strlen(yt_query);
    label(len ? yt_query + (len > 45 ? len - 45 : 0) : "Digite música, artista ou vídeo",
          34, 106, 17, len ? textc : muted, 568);
    const char *buttons[] = {"Buscar", "Limpar", "Cancelar"};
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
  const char *sections[]={"Recentes","Músicas curtidas","Playlists e canais","Faixas"};
  bool groups=yt_tab==YT_LIBRARY && yt_library==YT_GROUPS;
  rect(0,39,640,43,yt_panel);
  yt_chip(10,44,144,"Início",yt_tab==YT_HOME,4,0);
  yt_chip(160,44,144,"Buscar",yt_tab==YT_SEARCH,4,1);
  yt_chip(310,44,164,"Biblioteca",yt_tab==YT_LIBRARY,4,2);
  yt_chip(482,44,148,"    Entrar com QR",true,4,3);
  for (int i=0;i<4;i++) {
    int x=493+i%2*8, y=53+i/2*8;
    if (i==3) { rect(x,y,3,3,yt_ink); rect(x+3,y+3,3,3,yt_ink); }
    else rounded_outline(x,y,6,6,1,yt_ink);
  }
  yt_chip(10,89,112,"   Músicas",youtube_music_tab,3,0);
  yt_chip(126,89,108,"    Vídeos",!youtube_music_tab,3,1);
  SDL_Color note=youtube_music_tab ? yt_ink : yt_grey;
  fill_circle(28,110,3,note); rect(30,99,2,12,note); rect(30,99,6,2,note);
  rounded_outline(140,100,14,10,2,youtube_music_tab ? yt_grey : yt_ink);
  if (active && playing_youtube) {
    transport_icon(266,105,paused?KP_PAUSE:KP_PLAY,yt_green);
    label(title,283,97,13,yt_white,340);
  }
  rounded(10,129,513,36,9,yt_panel);
  if (yt_bar==2) rounded_outline(10,129,513,36,9,yt_green);
  label(yt_query[0] ? yt_query : "Buscar música, artista ou vídeo...",24,139,14,
        yt_query[0] ? yt_white : yt_grey,482);
  yt_chip(530,131,100,"   Buscar",true,2,0);
  ring(548,145,6,4,yt_ink);
  color(yt_ink); SDL_RenderDrawLine(renderer,552,149,557,154);
  const char *heading = yt_tab==YT_LIBRARY ? sections[yt_library] :
                        yt_tab==YT_SEARCH ? "Resultados da busca" :
                        youtube_music_tab ? "Músicas em destaque" : "Vídeos em destaque";
  label(heading,11,173,20,yt_white,425);
  const char *sub = yt_job!=YT_IDLE ? "Carregando YouTube..." :
                    yt_tab==YT_LIBRARY && yt_library!=YT_RECENT ? "START para sair da conta" :
                    youtube_music_tab ? "Abre no player de música do K Player" :
                    "Abre no player de vídeo do K Player";
  label(sub,12,197,12,yt_job ? yt_green : yt_grey,428);
  yt_chip(452,176,128,groups?"Recentes":"   Tocar tudo",false,1,0);
  if (!groups) triangle(465,185,12,yt_green);
  yt_chip(588,176,42,"",false,1,1);
  color(yt_green);
  for (int d=-1;d<=1;d+=2) {
    int y=192+5*d;
    SDL_RenderDrawLine(renderer,600,192-5*d,614,y);
    SDL_RenderDrawLine(renderer,614,y,618,y);
    SDL_RenderDrawLine(renderer,615,y-3,618,y);
    SDL_RenderDrawLine(renderer,615,y+3,618,y);
  }
  int first=youtube_selection/3*3;
  if (!youtube_count) {
    centered(yt_job ? "Carregando..." : yt_tab==YT_LIBRARY ? "Sua biblioteca está vazia" :
             "Nenhum resultado",10,285,620,18,yt_white);
    centered(yt_tab==YT_LIBRARY ? "Y para entrar na conta" : "Y para pesquisar",10,315,620,14,yt_grey);
  }
  for (int slot=0;slot<6 && first+slot<youtube_count;slot++) {
    int idx=first+slot,x=10+(slot%3)*209,y=220+(slot/3)*186;
    YoutubeRow *r=&youtube_rows[idx];
    bool focus=!yt_bar && idx==youtube_selection;
    rounded(x,y,201,178,11,yt_panel);
    if (focus) {
      rounded_outline(x,y,201,178,11,yt_green);
      rounded_outline(x+1,y+1,199,176,10,yt_green);
    }
    SDL_Rect target={x+8,y+8,185,103};
    YtCard *a=&yt_cards[slot];
    if (a->texture && !strcmp(a->id,r->id)) {
      SDL_Rect crop=a->src;
      if (crop.h*16>crop.w*9) { crop.h=crop.w*9/16; crop.y=(a->src.h-crop.h)/2; }
      rounded_image(a->texture,crop,target,8);
    } else {
      rounded(x+8,y+8,185,103,8,(SDL_Color){32,39,49,255});
      transport_icon(x+100,y+59,KP_PLAY,yt_green);
    }
    if (r->duration[0]) {
      rounded(x+128,y+86,60,20,5,(SDL_Color){5,7,9,220});
      centered(r->duration,x+128,y+89,60,12,yt_white);
    }
    wrapped(r->title,x+10,y+115,154,14,17,2,yt_white);
    label(r->channel,x+10,y+153,12,yt_grey,178);
    rounded(x+165,y+117,27,26,6,(SDL_Color){30,42,45,255});
    transport_icon(x+178,y+130,active && playing_youtube && !paused &&
                   !strcmp(r->id,youtube_playing_id) ? KP_PAUSE : KP_PLAY,yt_green);
  }
  rect(0,445,640,35,bg);
  const FooterHint hints[]={{"DIR","Navegar"},{"B","Abrir"},{"X","Modo"},
      {"Y",yt_tab == YT_LIBRARY ? (yt_library==YT_RECENT?"Conta":yt_library==YT_LIKED?"Playlists":"Recentes"):"Buscar"},
      {"L/R","Abas"}};
  footer_hints(hints,5);
}
#endif
