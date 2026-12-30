/* R36S YouTube Music & Video player. All network operations run outside SDL's render loop. */
#ifndef KPLAYER_YOUTUBE_MUSIC_H
#define KPLAYER_YOUTUBE_MUSIC_H
#define YOUTUBE_MODE 22
#define YOUTUBE_LIMIT 96
#define YOUTUBE_SB_LIMIT 64
#define YOUTUBE_SB_TSV ".youtube-sb.tsv"
#define YOUTUBE_STREAM_TXT ".youtube-stream.txt"
#define YOUTUBE_ART_JPG ".youtube-art.jpg"
#define YOUTUBE_PLAY_ART_JPG ".youtube-play-art.jpg"
#define YT_RECENT_FILE ".youtube-recent.tsv"
#define YT_FAVORITES_FILE ".youtube-favorites.tsv"
#define YT_SUBS_FILE ".youtube-subs.tsv"
enum { YT_HOME, YT_SEARCH, YT_LIBRARY };
enum { YT_RECENT, YT_FAVORITES, YT_SUBS, YT_LIKED, YT_GROUPS, YT_CONTENT, YT_CHANNELS };
enum { YT_IDLE, YT_FEED, YT_FIND, YT_ACCOUNT, YT_LOGIN, YT_LOGOUT, YT_SWITCH, YT_GROUP, YT_PLAY, YT_FAV_LIST, YT_SUBS_LIST, YT_HIST_LIST, YT_ACTION };
typedef struct {
  char id[132], title[256], channel[128], duration[24], cover[12];
  bool fav, seen, sub;
  long long resume_ms;
} YoutubeRow;
typedef struct {
  long long start_ms, end_ms;
  char category[24];
} YtSkipSeg;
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
static char yt_qr[37][40], yt_verify[256];
static int yt_qr_size;
static uint32_t yt_expires;
static bool yt_setup, yt_connected;
static char yt_code[32];
static uint32_t yt_thumb_due, yt_load_started;

static uint32_t yt_pos_next_save;
static YtSkipSeg yt_sb_segs[YOUTUBE_SB_LIMIT];
static int yt_sb_count;
static bool yt_sb_pending, yt_wait_ready;
static uint32_t yt_play_requested;
static char yt_sb_for_id[24];
static long long yt_sb_last_skip_ms = -1;
static bool yt_prefs_checked;

static pid_t yt_sb_pid, yt_aux_pid, yt_history_pid;
static bool yt_autoplay = true;
static int yt_menu, yt_choice;
static int yt_parent = YT_GROUPS, yt_parent_selection;
static char yt_collection_title[256];
static char yt_profile_name[96];
static int yt_profile_playlists, yt_profile_liked, yt_profile_subs;
static SDL_Texture *yt_avatar_tex;
static SDL_Rect yt_avatar_src;
static bool yt_avatar_loaded;
static YoutubeRow yt_liked_preview[3];
static int yt_liked_preview_count;
static int yt_liked_focus = -1;
static bool yt_collections(void) {
  return yt_tab == YT_LIBRARY && (yt_library == YT_GROUPS || yt_library == YT_CHANNELS);
}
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
    const char *files[] = {
      YT_RECENT_FILE,
      YT_FAVORITES_FILE,
      YT_SUBS_FILE,
      ".youtube-liked.tsv",
      ".youtube-groups.tsv",
      ".youtube-playlist.tsv",
      ".youtube-groups.tsv"
    };
    int sec = (yt_library >= 0 && yt_library <= YT_CHANNELS) ? yt_library : 0;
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
    char *col5 = yt_split_tab(&cur);
    char *col6 = yt_split_tab(&cur);
    char *col7 = yt_split_tab(&cur);

    if (!id || !name || !by || !id[0] || !name[0]) continue;
    if (yt_collections()) {
      if (strncmp(id, yt_library == YT_GROUPS ? "P:" : "C:", 2)) continue;
    } else if (!youtube_valid_id(id)) {
      continue;
    }
    YoutubeRow *r = &youtube_rows[youtube_count++];
    memset(r, 0, sizeof(*r));
    snprintf(r->id, sizeof(r->id), "%.130s", id);
    snprintf(r->title, sizeof(r->title), "%.255s", name);
    snprintf(r->channel, sizeof(r->channel), "%.127s", by[0] ? by : "YouTube");
    if (col4 && col4[0] && strncmp(col4, "http", 4) != 0 && strcmp(col4, "-") != 0) {
      snprintf(r->duration, sizeof(r->duration), "%.23s", col4);
    }
    if (yt_collections()) {
      if (col5 && youtube_valid_id(col5)) snprintf(r->cover,sizeof(r->cover),"%.11s",col5);
      continue;
    }
    if (col6) {
      r->fav = strchr(col6, 'F') != NULL;
      r->seen = strchr(col6, 'V') != NULL;
      r->sub = strchr(col6, 'S') != NULL;
    }
    if (col7 && col7[0]) {
      long long ms = strtoll(col7, NULL, 10);
      if (ms >= 5000 && ms < 86400000LL) r->resume_ms = ms;
    }
  }
  fclose(f);
  yt_thumb_due = SDL_GetTicks() + 180;
}

static void yt_picture(SDL_Texture **dst, SDL_Rect *src, const char *file);

static void yt_load_profile(void) {
  yt_profile_name[0] = 0;
  yt_profile_playlists = yt_profile_liked = yt_profile_subs = 0;
  yt_liked_preview_count = 0;
  yt_liked_focus = -1;
  FILE *pf = fopen(".youtube-profile.tsv", "r");
  if (pf) {
    char line[1280];
    if (fgets(line, sizeof(line), pf)) {
      line[strcspn(line, "\r\n")] = 0;
      char *cur = line;
      char *name = yt_split_tab(&cur);
      char *p_cnt = yt_split_tab(&cur);
      char *l_cnt = yt_split_tab(&cur);
      char *s_cnt = yt_split_tab(&cur);
      if (name && name[0]) snprintf(yt_profile_name, sizeof(yt_profile_name), "%.95s", name);
      if (p_cnt) yt_profile_playlists = atoi(p_cnt);
      if (l_cnt) yt_profile_liked = atoi(l_cnt);
      if (s_cnt) yt_profile_subs = atoi(s_cnt);
    }
    fclose(pf);
  }
  if (!yt_profile_name[0]) snprintf(yt_profile_name, sizeof(yt_profile_name), "Minha conta");
  yt_avatar_loaded = false;
  FILE *lf = fopen(".youtube-liked.tsv", "r");
  if (lf) {
    char line[1536];
    while (yt_liked_preview_count < 3 && fgets(line, sizeof(line), lf)) {
      line[strcspn(line, "\r\n")] = 0;
      char *cur = line;
      char *id = yt_split_tab(&cur);
      char *name = yt_split_tab(&cur);
      char *by = yt_split_tab(&cur);
      char *dur = yt_split_tab(&cur);
      if (!id || !name || !youtube_valid_id(id)) continue;
      YoutubeRow *r = &yt_liked_preview[yt_liked_preview_count++];
      memset(r, 0, sizeof(*r));
      snprintf(r->id, sizeof(r->id), "%.130s", id);
      snprintf(r->title, sizeof(r->title), "%.255s", name);
      snprintf(r->channel, sizeof(r->channel), "%.127s", by && by[0] ? by : "YouTube");
      if (dur && dur[0] && strncmp(dur, "http", 4) != 0 && strcmp(dur, "-") != 0)
        snprintf(r->duration, sizeof(r->duration), "%.23s", dur);
    }
    fclose(lf);
  }
}

static void yt_load_sponsorblock(void) {
  yt_sb_count = 0;
  yt_sb_last_skip_ms = -1;
  FILE *f = fopen(YOUTUBE_SB_TSV, "r");
  if (!f) return;
  char line[128];
  while (yt_sb_count < YOUTUBE_SB_LIMIT && fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    char *cur = line;
    char *s_str = yt_split_tab(&cur);
    char *e_str = yt_split_tab(&cur);
    char *cat = yt_split_tab(&cur);
    if (!s_str || !e_str) continue;
    long long s_ms = strtoll(s_str, NULL, 10);
    long long e_ms = strtoll(e_str, NULL, 10);
    if (s_ms < 0 || e_ms < s_ms || e_ms > 86400000 || e_ms - s_ms < 800) continue;
    YtSkipSeg *seg = &yt_sb_segs[yt_sb_count++];
    seg->start_ms = s_ms;
    seg->end_ms = e_ms;
    snprintf(seg->category, sizeof(seg->category), "%.23s", cat && cat[0] ? cat : "sponsor");
  }
  fclose(f);
}

static void yt_remember(const YoutubeRow *r) {
  if (!r || !youtube_valid_id(r->id)) return;
  FILE *out = fopen(YT_RECENT_FILE ".tmp", "w");
  if (!out) return;
  char flags[4] = "";
  int fi = 0;
  if (r->fav) flags[fi++] = 'F';
  if (r->seen) flags[fi++] = 'V';
  if (r->sub) flags[fi++] = 'S';
  flags[fi] = 0;
  bool ok = fprintf(out, "%s\t%s\t%s\t%s\t-\t%s\t%lld\n",
                    r->id, r->title, r->channel, r->duration, flags, r->resume_ms) > 0;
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
  yt_qr_size = 0;
  yt_verify[0] = yt_code[0] = 0;
  unlink(".youtube-code.tmp");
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

static void yt_reap_aux(void) {
  bool ok = false;
  online_finished(&yt_aux_pid, &ok);
  online_finished(&yt_history_pid, &ok);
}

static void yt_bg_save_pos(const char *id, long long pos_ms, long long dur_ms) {
  if (preview_mode || !youtube_valid_id(id) || pos_ms < 0) return;
  yt_reap_aux();
  if (yt_aux_pid) return;
  char pbuf[32], dbuf[32];
  snprintf(pbuf, sizeof(pbuf), "%lld", pos_ms);
  snprintf(dbuf, sizeof(dbuf), "%lld", dur_ms > 0 ? dur_ms : 0);
  char arg[32];
  snprintf(arg,sizeof(arg),"--save-pos=%.11s",id);
  char *args[] = {"python3", "youtube_fetch.py", arg,
                  "--pos-ms", pbuf, "--dur-ms", dbuf, NULL};
  yt_spawn(&yt_aux_pid, args);
}

static void yt_bg_record_history(const YoutubeRow *r) {
  if (preview_mode || !r || !youtube_valid_id(r->id)) return;
  yt_reap_aux();
  if (yt_history_pid) return;
  char id[40], name[270], by[150];
  snprintf(id,sizeof(id),"--record-history=%.11s",r->id);
  snprintf(name,sizeof(name),"--title=%.255s",r->title);
  snprintf(by,sizeof(by),"--channel=%.127s",r->channel);
  char *args[] = {"python3", "youtube_fetch.py", id, name, by, "--duration", (char *)r->duration, NULL};
  yt_spawn(&yt_history_pid, args);
}

static void yt_bg_fetch_sponsorblock(const char *id) {
  if (preview_mode || !youtube_valid_id(id)) return;
  snprintf(yt_sb_for_id, sizeof(yt_sb_for_id), "%.11s", id);
  unlink(YOUTUBE_SB_TSV);
  char arg[40];
  snprintf(arg,sizeof(arg),"--sponsorblock=%.11s",id);
  char *args[] = {"python3", "youtube_fetch.py", arg,
                  "--out", YOUTUBE_SB_TSV, NULL};
  yt_spawn(&yt_sb_pid, args);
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
  if (job == YT_LOGIN) yt_close_qr();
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
  yt_library = (section >= 0 && section <= YT_CHANNELS) ? section : YT_RECENT;
  yt_typing = false;
  youtube_load_tsv();
  const char *kind = youtube_music_tab ? "music" : "video";
  if (yt_tab == YT_HOME && !youtube_count)
    yt_run(YT_FEED, "--mode", kind, yt_file(), kind);
  if (yt_tab == YT_SEARCH && !youtube_count && !yt_query[0]) yt_edit();
  if (yt_tab == YT_LIBRARY) {
    if (yt_library == YT_FAVORITES) yt_run(YT_FAV_LIST, "--favorites", NULL, YT_FAVORITES_FILE, kind);
    else if (yt_library == YT_SUBS) yt_run(YT_SUBS_LIST, "--subs-feed", NULL, YT_SUBS_FILE, kind);
    else if (yt_library == YT_RECENT) yt_run(YT_HIST_LIST, "--history", NULL, YT_RECENT_FILE, kind);
  }
}

static void youtube_open(int return_mode) {
  yt_menu = 0;
  yt_setup = false;
  youtube_return_mode = return_mode;
  mode = YOUTUBE_MODE;
  if (!preview_mode && !yt_prefs_checked) {
    yt_prefs_checked = true;
    if (access("u_preferences.txt", F_OK) != 0 && !yt_aux_pid) {
      char *args[] = {"python3", "youtube_fetch.py", "--prefs-init", NULL};
      yt_spawn(&yt_aux_pid, args);
    }
  }
  if (!preview_mode && access(".youtube-groups.tsv", R_OK) == 0) {
    yt_connected = true;
    yt_load_profile();
    yt_tab = YT_HOME;
    yt_library = YT_RECENT;
    yt_typing = false;
    youtube_load_tsv();
    yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",youtube_music_tab ? "music" : "video");
  } else yt_view(YT_HOME, YT_RECENT);
}

static void youtube_save_position_now(void) {
  if (!playing_youtube || !yd.active || !yd.samples || !youtube_valid_id(youtube_playing_id)) return;
  long long pos = now_ms();
  long long dur = duration_ms();
  if (pos >= 0) yt_bg_save_pos(youtube_playing_id, pos, dur);
}

static void youtube_playback_tick(uint32_t frame) {
  if (!active || !playing_youtube || !yd.active || !yd.samples) return;
  if (!paused && yt_sb_count > 0 && !strcmp(yt_sb_for_id, youtube_playing_id)) {
    long long pos = now_ms();
    if (pos >= 0 && (yt_sb_last_skip_ms < 0 || llabs(pos - yt_sb_last_skip_ms) > 1500)) {
      for (int i = 0; i < yt_sb_count; i++) {
        if (pos >= yt_sb_segs[i].start_ms && pos < yt_sb_segs[i].end_ms - 500) {
          seek_media(yt_sb_segs[i].end_ms - pos);
          yt_sb_last_skip_ms = yt_sb_segs[i].end_ms;
          notify("SponsorBlock: trecho pulado");
          break;
        }
      }
    }
  }
  if (resume_pending_ms < 0 && (int32_t)(frame - yt_pos_next_save) >= 0) {
    youtube_save_position_now();
    yt_pos_next_save = frame + 10000;
  }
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
  char line[32];
  long long resume = fgets(line, sizeof(line), f) ? atoll(line) : 0;
  long long length = atoll(duration);
  if (resume < 5000 || resume > 86400000 || (length > 0 && resume >= length * 0.95)) resume = 0;
  yt_autoplay = !fgets(line, sizeof(line), f) || atoi(line) != 0;
  bool sponsorblock = fgets(line, sizeof(line), f) && atoi(line) == 1;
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
  if (!yd_start_pair(url, second, youtube_pending_is_music, resume, length)) {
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
  yt_kill(&yt_sb_pid);
  yt_sb_count = 0;
  yt_sb_last_skip_ms = -1;
  yt_sb_pending = sponsorblock;
  yt_wait_ready = true;
  yt_play_requested = yt_load_started;
  yt_pos_next_save = SDL_GetTicks() + 10000;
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
  if (yt_connected) {
    if (playing_youtube) stop_media();
    yt_queue_count = yt_pending_count = 0;
    yt_mix = yt_play_all = false;
  }
  yt_connected = false;
  yt_collection_title[0] = 0;
  yt_profile_name[0] = 0;
  yt_profile_playlists = yt_profile_liked = yt_profile_subs = 0;
  yt_liked_preview_count = 0;
  yt_liked_focus = -1;
  if (yt_avatar_tex) { SDL_DestroyTexture(yt_avatar_tex); yt_avatar_tex = NULL; }
  yt_avatar_loaded = false;
  yt_kill(&youtube_thumb_pid);
  for (int i=0;i<6;i++) {
    if (yt_cards[i].texture) SDL_DestroyTexture(yt_cards[i].texture);
    if (youtube_valid_id(yt_cards[i].id)) {
      char file[64];
      snprintf(file,sizeof(file),".youtube-card-%.11s.jpg",yt_cards[i].id);
      unlink(file);
    }
    yt_cards[i] = (YtCard){0};
  }
  unlink(".youtube-liked.tsv");
  unlink(".youtube-groups.tsv");
  unlink(".youtube-playlist.tsv");
  unlink(".youtube-profile.tsv");
  unlink(".youtube-avatar.jpg");
  yt_view(YT_LIBRARY, YT_RECENT);
}

static void yt_update_cards(void) {
  bool ok=false;
  static uint32_t poll_due;
  bool finished = online_finished(&youtube_thumb_pid,&ok);
  uint32_t now = SDL_GetTicks();
  /* Files are published with rename. Show completed covers while others load. */
  if (finished || (youtube_thumb_pid && mode == YOUTUBE_MODE && (int32_t)(now-poll_due) >= 0)) {
    poll_due = now + 100;
    for (int i=0;i<6;i++) {
      YtCard *a=&yt_cards[i];
      if (!a->id[0] || a->texture) continue;
      char file[64];
      snprintf(file,sizeof(file),".youtube-card-%.11s.jpg",a->id);
      if (access(file, R_OK) == 0) {
        yt_picture(&a->texture,&a->src,file);
        unlink(file);
      }
    }
  }
  if (youtube_thumb_pid || preview_mode || mode!=YOUTUBE_MODE || yt_typing ||
      yt_job==YT_LOGIN || yt_job==YT_PLAY || (int32_t)(SDL_GetTicks()-yt_thumb_due)<0) return;
  char ids[96]="";
  int first=youtube_selection/3*3;
  bool groups = yt_collections();
  /* Adjacent pages overlap by three cards. Move their textures before eviction. */
  for (int i=0;i<(groups ? 3 : 6) && first+i<youtube_count;i++) {
    const char *id=groups ? youtube_rows[first+i].cover : youtube_rows[first+i].id;
    if (!youtube_valid_id(id) || !strcmp(yt_cards[i].id,id)) continue;
    for (int j=0;j<6;j++) {
      if (i==j || !yt_cards[j].texture || strcmp(yt_cards[j].id,id)) continue;
      if (j<i && !strcmp(groups ? youtube_rows[first+j].cover : youtube_rows[first+j].id,id)) continue;
      YtCard swap=yt_cards[i];
      yt_cards[i]=yt_cards[j];
      yt_cards[j]=swap;
      break;
    }
  }
  for (int i=0;i<(groups ? 3 : 6) && first+i<youtube_count;i++) {
    const char *id=groups ? youtube_rows[first+i].cover : youtube_rows[first+i].id;
    YtCard *a=&yt_cards[i];
    if (!youtube_valid_id(id) || !strcmp(a->id,id)) continue;
    if (a->texture) SDL_DestroyTexture(a->texture);
    a->texture=NULL;
    snprintf(a->id,sizeof(a->id),"%.11s",id);
    if (ids[0]) strcat(ids,",");
    strcat(ids,a->id);
  }
  if (ids[0]) {
    char request[112];
    snprintf(request,sizeof(request),"%s=%s",groups ? "--covers" : "--cards",ids);
    char *args[]={"python3","youtube_fetch.py",request,NULL};
    yt_spawn(&youtube_thumb_pid,args);
  }
}


#define YT_ACTIONS_FILE ".youtube-actions.tsv"
typedef struct { char key[32], label[256]; } YtAction;
static YtAction yt_actions[200];
static int yt_action_count;

static void yt_request_actions(const char *action, const char *value) {
  if (preview_mode || yt_job == YT_PLAY) return;
  yt_cancel();
  char arg[280];
  snprintf(arg,sizeof(arg),"--title=%.255s",value);
  char *args[] = {"python3","youtube_fetch.py","--local",(char *)action,arg,
                  "--catalog",(char *)yt_file(),"--out",YT_ACTIONS_FILE,NULL};
  if (yt_spawn(&youtube_job_pid,args)) yt_job = YT_ACTION;
}

static void yt_read_actions(void) {
  FILE *f = fopen(YT_ACTIONS_FILE,"r");
  if (!f) return;
  char line[1100];
  yt_action_count = 0;
  while (yt_action_count < 200 && fgets(line,sizeof(line),f)) {
    line[strcspn(line,"\r\n")] = 0;
    char *value = strchr(line,'\t');
    if (!value || !value[1]) continue;
    *value++ = 0;
    YtAction *entry = &yt_actions[yt_action_count++];
    snprintf(entry->key,sizeof(entry->key),"%.31s",line);
    snprintf(entry->label,sizeof(entry->label),"%.255s",value);
  }
  fclose(f);
  unlink(YT_ACTIONS_FILE);
  if (!yt_action_count) {
    if (yt_menu) {
      int idx = youtube_selection;
      youtube_load_tsv();
      if (idx < youtube_count) youtube_selection = idx;
      notify("Biblioteca atualizada");
    } else notify("Lista vazia");
    yt_menu = 0;
    return;
  }
  yt_menu = 1;
  if (yt_choice >= yt_action_count) yt_choice = 0;
}

static void youtube_poll(void) {
  bool ok = false;
  online_finished(&yt_relay, &ok);
  yt_reap_aux();
  if (yt_wait_ready && active && playing_youtube && yd.reported) {
    yt_wait_ready = false;
    yd_event("PLAY_MS", SDL_GetTicks() - yt_play_requested, false);
    if (yt_queue_idx >= 0 && yt_queue_idx < yt_queue_count &&
        !strcmp(yt_queue[yt_queue_idx].id, youtube_playing_id))
      yt_bg_record_history(&yt_queue[yt_queue_idx]);
    if (yt_sb_pending) yt_bg_fetch_sponsorblock(youtube_playing_id);
    yt_sb_pending = false;
  }
  if (online_finished(&yt_sb_pid, &ok)) {
    if (ok && active && playing_youtube && !strcmp(youtube_playing_id, yt_sb_for_id)) {
      yt_load_sponsorblock();
    }
  }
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
        char ttl[32];
        if (fgets(yt_verify,sizeof(yt_verify),f) && fgets(ttl,sizeof(ttl),f)) {
          yt_verify[strcspn(yt_verify,"\r\n")] = 0;
          yt_expires = SDL_GetTicks() + (uint32_t)atoi(ttl)*1000u;
          int rows = 0, cols = 0;
          while (rows < 37 && fgets(yt_qr[rows],sizeof(yt_qr[rows]),f)) {
            int width = (int)strspn(yt_qr[rows],"#.");
            if (!rows) cols = width;
            if (cols != width) break;
            rows++;
          }
          yt_qr_size = rows == cols && rows >= 21 ? rows : 0;
        }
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
      if (job == YT_FIND && code == 9) {
        notify("IA indisponível. Busca normal concluída.");
        code = 0;
      }
      if (job == YT_LOGIN) yt_close_qr();
      if (job == YT_LOGOUT || job == YT_SWITCH) {
        yt_clear_library();
        if (job == YT_SWITCH && !code)
          yt_run(YT_LOGIN,"--account","login",yt_file(),youtube_music_tab ? "music" : "video");
        else notify(code ? "Confira o acesso à conta" : "Sessão local encerrada");
      } else if (code == 4 && (job == YT_ACCOUNT || job == YT_GROUP)) {
        yt_clear_library();
        yt_close_qr();
        yt_run(YT_LOGIN, "--account", "login", yt_file(), youtube_music_tab ? "music" : "video");
      } else if (code) {
        yd_event("FAILED", code, false);
        if (code == 3) { yt_clear_library(); yt_setup = true; }
        else if (code == 5) notify("Código expirado. Entre novamente.");
        else if (code == 6) notify("Acesso negado na conta Google");
        else if (code == 7) notify("Confira a API YouTube Data v3 e a permissão");
        else if (code == 8) notify("Confira o cliente OAuth de TV do Google");
        else if (code == 2) notify("Reinstale o pacote completo do K Player");
        else if (job == YT_PLAY) notify("YouTube falhou. Veja o diagnóstico via Wi-Fi");
        else notify("Falha no YouTube. Verifique o Wi-Fi");
      } else if (job == YT_ACTION) {
        yt_read_actions();
      } else if (job == YT_LOGIN) {
        yt_run(YT_ACCOUNT, "--account", "library", ".youtube-liked.tsv", youtube_music_tab ? "music" : "video");
      } else {
        if (job == YT_ACCOUNT) {
          yt_connected = true;
          yt_tab = YT_LIBRARY;
          yt_library = YT_GROUPS;
          youtube_music_tab = true;
          unlink(".youtube-playlist.tsv");
          yt_load_profile();
        }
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
  if (!yt_wait_ready && !youtube_play_thumb_pid && active && playing_youtube &&
      youtube_valid_id(youtube_playing_id) && strcmp(youtube_playing_id, yt_play_art_id)) {
    snprintf(yt_play_thumb_target, sizeof(yt_play_thumb_target), "%.11s", youtube_playing_id);
    char *args[] = {"python3", "youtube_fetch.py", "--thumb", yt_play_thumb_target, "--out", YOUTUBE_PLAY_ART_JPG, NULL};
    yt_spawn(&youtube_play_thumb_pid, args);
  }
}

static SDL_Texture *yt_banner;
static bool yt_banner_loaded;

static void youtube_shutdown(void) {
  if (yt_banner) SDL_DestroyTexture(yt_banner);
  yt_banner = NULL;
  yt_banner_loaded = false;
  if (yt_avatar_tex) SDL_DestroyTexture(yt_avatar_tex);
  yt_avatar_tex = NULL;
  yt_avatar_loaded = false;
  yt_cancel();
  yt_stop_relay();
  yt_kill(&youtube_thumb_pid);
  yt_kill(&youtube_play_thumb_pid);
  yt_kill(&yt_sb_pid);
  unlink(YOUTUBE_SB_TSV);
  yt_close_qr();
  for (int i=0;i<6;i++) if (yt_cards[i].texture) SDL_DestroyTexture(yt_cards[i].texture);
  unlink(YOUTUBE_ART_JPG);
  unlink(YOUTUBE_PLAY_ART_JPG);
}

static void yt_start_search(bool ai) {
  if (!yt_query[0]) return;
  yt_typing = false;
  yt_tab = YT_SEARCH;
  const char *kind = youtube_music_tab ? "music" : "video";
  yt_run(YT_FIND, ai ? "--ai-search" : "--search", yt_query, yt_file(), kind);
}

static void yt_keyboard(SDL_Keycode k) {
  int cols = yt_row ? 10 : 4;
  size_t len = strlen(yt_query);
  if (k == SDLK_UP || k == SDLK_DOWN) {
    yt_row = (yt_row + (k == SDLK_UP ? 4 : 1)) % 5;
    if (!yt_row && yt_col > 3) yt_col = 3;
  } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    yt_col = (yt_col + cols + (k == SDLK_LEFT ? -1 : 1)) % cols;
  } else if (k == SDLK_BACKSPACE) {
    if (len) yt_query[len - 1] = 0;
    else yt_typing = false;
  } else if (k == SDLK_m || (k == SDLK_RETURN && !yt_row && yt_col < 2)) {
    yt_start_search(k == SDLK_RETURN && yt_col == 1);
  } else if (k == SDLK_SPACE) {
    yt_symbols = !yt_symbols;
  } else if (k == SDLK_RETURN && !yt_row) {
    if (yt_col == 2) yt_query[0] = 0;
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
    if (col == 0) yt_view(YT_HOME, YT_RECENT);
    else if (col == 1) yt_view(YT_LIBRARY, yt_connected ? YT_GROUPS : YT_RECENT);
    else yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",kind);
  } else if (row == 3) {
    if (youtube_music_tab != (col == 0)) youtube_key(SDLK_SPACE,false);
  } else if (row == 2) {
    yt_cancel();
    yt_tab = YT_SEARCH;
    yt_edit();
  } else if (yt_collections()) {
    const int sections[] = {YT_GROUPS, YT_LIKED, YT_CHANNELS, YT_RECENT};
    yt_view(YT_LIBRARY, sections[col]);
  } else if (youtube_count) {
    yt_play_all = true;
    yt_mix = col != 0;
    youtube_selection = yt_mix ? rand() % youtube_count : 0;
    yt_play(youtube_rows,youtube_count,youtube_selection,youtube_music_tab);
  }
}

static void wifi_transfer_open(int ret_mode);
static void open_options(void);

static void youtube_key(SDL_Keycode k, bool repeat) {
  bool dir = k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN;
  if (repeat && !dir) return;
  if (yt_job == YT_SWITCH || yt_job == YT_LOGOUT) return;
  if (yt_setup) {
    if (k == SDLK_BACKSPACE) yt_setup = false;
    else if (k == SDLK_F1) {
      yt_setup = false;
      open_options();
    } else if (k == SDLK_m) {
      yt_setup = false;
      wifi_transfer_open(YOUTUBE_MODE);
    } else if (k == SDLK_RETURN) {
      yt_setup = false;
      yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",youtube_music_tab ? "music" : "video");
    }
    return;
  }
  if (yt_menu || yt_job == YT_ACTION) {
    if (k == SDLK_BACKSPACE || k == SDLK_TAB || k == SDLK_F1) { yt_cancel(); yt_menu = 0; return; }
    if (yt_job == YT_ACTION) return;
    if (k == SDLK_UP || k == SDLK_DOWN)
      yt_choice = (yt_choice + (k == SDLK_UP ? yt_action_count-1 : 1)) % yt_action_count;
    if (k != SDLK_RETURN) return;
    const YtAction *a = &yt_actions[yt_choice];
    const char *id = youtube_count ? youtube_rows[youtube_selection].id : "";
    const char *kind = youtube_music_tab ? "music" : "video";
    if (!strcmp(a->key,"account")) {
      yt_menu = 0;
      yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",kind);
    } else if (!strcmp(a->key,"wifi_setup")) {
      yt_menu = 0;
      wifi_transfer_open(YOUTUBE_MODE);
    } else if (!strcmp(a->key,"kplayer_options")) {
      yt_menu = 0;
      yt_cancel();
      open_options();
    } else if (!strcmp(a->key,"find")) {
      yt_menu = 0;
      snprintf(yt_query,sizeof(yt_query),"%s",a->label);
      yt_start_search(false);
    } else if (!strcmp(a->key,"refresh")) {
      yt_menu = 0;
      if (yt_tab == YT_HOME) yt_run(YT_FEED,"--mode",kind,yt_file(),kind);
      else if (yt_tab == YT_SEARCH) yt_start_search(false);
      else if (yt_library >= YT_LIKED) yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",kind);
      else yt_view(yt_tab,yt_library);
    } else if (!strcmp(a->key,"logout") || !strcmp(a->key,"switch")) {
      yt_menu = 0;
      yt_run(!strcmp(a->key,"switch") ? YT_SWITCH : YT_LOGOUT,"--account","logout",yt_file(),kind);
    } else {
      if (!strcmp(a->key,"settings") || !strcmp(a->key,"recent") || !strcmp(a->key,"blocked")) {
        yt_menu = 0;
        yt_choice = 0;
      }
      yt_request_actions(a->key,!strcmp(a->key,"unblock") ? a->label : id);
    }
    return;
  }
  if (yt_typing) { yt_keyboard(k); return; }
  if (k == SDLK_BACKSPACE) {
    if (yt_job != YT_IDLE) yt_cancel();
    else if (yt_bar) yt_bar = 0;
    else if (yt_tab == YT_LIBRARY && yt_library == YT_CONTENT) {
      yt_view(YT_LIBRARY,yt_parent);
      if (yt_parent_selection < youtube_count) youtube_selection = yt_parent_selection;
    } else if (yt_tab == YT_SEARCH && youtube_return_mode == MUSIC_HUB_MODE) {
      mode = MUSIC_HUB_MODE;
    } else if (yt_tab == YT_SEARCH) {
      yt_view(YT_HOME, YT_RECENT);
    } else mode = youtube_return_mode;
    return;
  }
  if (k == SDLK_F1 || k == SDLK_TAB) {
    if (yt_job == YT_LOGIN) { yt_cancel(); yt_close_qr(); return; }
    if (yt_job == YT_PLAY) return;
    yt_choice = 0;
    yt_request_actions("menu",youtube_count ? youtube_rows[youtube_selection].id : "");
    return;
  }
  if (yt_job == YT_LOGIN || yt_job == YT_PLAY) return;
  const char *kind = youtube_music_tab ? "music" : "video";
  if (k == SDLK_q || k == SDLK_e) {
    int next_tab = yt_tab == YT_LIBRARY ? YT_HOME : YT_LIBRARY;
    yt_view(next_tab, next_tab == YT_LIBRARY && yt_connected ? YT_GROUPS : YT_RECENT);
  } else if (k == SDLK_UP || k == SDLK_DOWN) {
    if (yt_collections() && yt_library == YT_GROUPS && !yt_bar && yt_liked_preview_count > 0) {
      if (k == SDLK_DOWN && yt_liked_focus < 0) {
        yt_liked_focus = 0;
      } else if (k == SDLK_UP && yt_liked_focus >= 0) {
        yt_liked_focus = -1;
      } else if (k == SDLK_UP) {
        yt_bar = 1;
        yt_button = 0;
      }
    } else if (yt_bar || (k == SDLK_UP && youtube_selection < 3)) {
      yt_bar += k == SDLK_UP ? 1 : -1;
      if (yt_collections() && (yt_bar==2 || yt_bar==3)) yt_bar = k==SDLK_UP ? 4 : 1;
      if (yt_bar > 4) yt_bar = 4;
      yt_button = yt_bar == 4 ? (yt_tab == YT_LIBRARY ? 1 : 0) : yt_bar == 3 && !youtube_music_tab ? 1 : 0;
      if (yt_bar == 0) yt_liked_focus = -1;
    } else if (youtube_count) {
      int next = youtube_selection + (k == SDLK_UP ? -3 : 3);
      if (next >= youtube_count) next = youtube_count-1;
      youtube_selection = next;
    }
  } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    int step = k == SDLK_LEFT ? -1 : 1;
    if (yt_bar) {
      int count = yt_bar == 4 ? 3 : yt_collections() ? 4 : yt_bar == 2 ? 1 : 2;
      yt_button = (yt_button+step+count)%count;
    } else if (yt_collections() && yt_library == YT_GROUPS && yt_liked_focus >= 0 && yt_liked_preview_count > 0) {
      yt_liked_focus = (yt_liked_focus + step + yt_liked_preview_count) % yt_liked_preview_count;
    } else if (youtube_count) {
      youtube_selection = (youtube_selection+step+youtube_count)%youtube_count;
    } else if (!repeat) {
      int next_tab = yt_tab == YT_LIBRARY ? YT_HOME : YT_LIBRARY;
      yt_view(next_tab, next_tab == YT_LIBRARY && yt_connected ? YT_GROUPS : YT_RECENT);
    }
  } else if (k == SDLK_RETURN && yt_bar) {
    yt_liked_focus = -1;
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
    yt_liked_focus = -1;
    if (yt_tab != YT_LIBRARY) { yt_cancel(); yt_tab = YT_SEARCH; yt_edit(); }
    else if (yt_library == YT_GROUPS) yt_view(YT_LIBRARY,YT_LIKED);
    else if (yt_library == YT_LIKED) yt_view(YT_LIBRARY,YT_CHANNELS);
    else if (yt_library == YT_SUBS)
      yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",kind);
    else yt_view(YT_LIBRARY, yt_library == YT_RECENT ? YT_FAVORITES :
                 yt_library == YT_FAVORITES ? YT_SUBS : YT_RECENT);
  } else if (k == SDLK_RETURN && yt_collections() && yt_library == YT_GROUPS && yt_liked_focus >= 0 && yt_liked_focus < yt_liked_preview_count) {
    yt_play_all = yt_mix = false;
    yt_play(yt_liked_preview, yt_liked_preview_count, yt_liked_focus, youtube_music_tab);
  } else if (k == SDLK_RETURN && youtube_count) {
    if (yt_collections()) {
      yt_parent = yt_library;
      yt_parent_selection = youtube_selection;
      snprintf(yt_collection_title,sizeof(yt_collection_title),"%s",youtube_rows[youtube_selection].title);
      yt_run(YT_GROUP,"--group",youtube_rows[youtube_selection].id,".youtube-playlist.tsv",kind);
    } else {
      yt_play_all = yt_mix = false;
      yt_play(youtube_rows,youtube_count,youtube_selection,youtube_music_tab);
    }
  } else if (k == SDLK_RETURN && yt_tab == YT_SEARCH) yt_edit();
  if (dir) yt_thumb_due = SDL_GetTicks()+160;
}

static void youtube_mouse_down(int x, int y) {
  if (yt_job == YT_SWITCH || yt_job == YT_LOGOUT) return;
  if (yt_setup) {
    if (x >= 76 && x < 564 && y >= 236 && y < 286) {
      yt_setup = false;
      wifi_transfer_open(YOUTUBE_MODE);
    } else if (y >= 400 && y < 448) {
      if (x >= 20 && x < 220) {
        yt_setup = false;
        wifi_transfer_open(YOUTUBE_MODE);
      } else if (x >= 220 && x < 440) {
        yt_setup = false;
        yt_run(YT_ACCOUNT,"--account","library",".youtube-liked.tsv",youtube_music_tab ? "music" : "video");
      } else if (x >= 440 && x < 620) {
        yt_setup = false;
      }
    }
    return;
  }
  if (yt_job == YT_LOGIN || yt_job == YT_PLAY || yt_menu || yt_job == YT_ACTION) return;
  if (yt_typing) {
    if (y >= 155 && y < 430 && x >= 20 && x < 620) {
      yt_row = (y-155)/55;
      yt_col = (x-20)/(yt_row ? 60 : 150);
      yt_keyboard(SDLK_RETURN);
    }
    return;
  }
  if (x < 10 || x >= 630 || y < 48) return;
  if (y < 86) {
    yt_bar = 4;
    yt_button = x < 186 ? 0 : x < 372 ? 1 : 2;
  } else if (yt_collections()) {
    bool overview = yt_library == YT_GROUPS && yt_liked_preview_count > 0;
    if (y >= 138 && y < 170) { yt_bar=1; yt_button=(x-10)/156; yt_liked_focus=-1; }
    else if (overview && y >= 372 && y < 436) {
      int idx = (x - 10) / 209;
      if (idx < 0 || idx >= yt_liked_preview_count) return;
      yt_bar = 0;
      yt_liked_focus = idx;
    } else if (y >= 192 && y < (overview ? 348 : 432)) {
      int idx = youtube_selection/3*3 + (x-10)/209;
      if (idx>=youtube_count) return;
      yt_bar=0;
      yt_liked_focus=-1;
      youtube_selection=idx;
    } else return;
  } else if (y >= 90 && y < 128) {
    if (x < 212) { yt_bar=3; yt_button=x<108?0:1; }
    else { yt_bar=2; yt_button=0; }
  } else if (y >= 134 && y < 172 && x >= 456) { yt_bar=1; yt_button=x>586; }
  else if (y >= 176 && y < 358) {
    int idx = youtube_selection/3*3 + (x-10)/209;
    if (idx >= youtube_count) return;
    yt_bar = 0;
    youtube_selection=idx;
  } else if (y >= 364 && y < 438) {
    int idx = youtube_selection/3*3 + 3 + (x-10)/209;
    if (idx >= youtube_count) return;
    yt_bar = 0;
    youtube_selection=idx;
  } else return;
  youtube_key(SDLK_RETURN,false);
}

static SDL_Color yt_green, yt_ink, yt_panel, yt_white, yt_grey;
static void yt_chip(int x,int y,int w,const char *name,bool on,int row,int col) {
  rounded(x,y,w,30,8,on ? yt_green : yt_panel);
  if (yt_bar==row && yt_button==col) {
    rounded_outline(x-2,y-2,w+4,34,10,yt_white);
    rounded_outline(x-1,y-1,w+2,32,9,yt_white);
  }
  centered(name,x,y+7,w,13,on ? yt_ink : yt_white);
}

static void yt_draw_collections(void) {
  const bool channels = yt_library == YT_CHANNELS;
  const bool show_liked = !channels && yt_liked_preview_count > 0;
  if (!yt_avatar_loaded && renderer) {
    yt_picture(&yt_avatar_tex, &yt_avatar_src, ".youtube-avatar.jpg");
    yt_avatar_loaded = true;
  }
  /* Account hero bar */
  rounded(10,91,620,42,10,panel);
  rounded_outline(10,91,620,42,10,elevated);
  if (yt_avatar_tex) {
    SDL_Rect src = yt_avatar_src;
    int side = src.w < src.h ? src.w : src.h;
    src.x += (src.w-side)/2;
    src.y += (src.h-side)/2;
    src.w = src.h = side;
    rounded_image(yt_avatar_tex,src,(SDL_Rect){18,97,30,30},15);
  } else {
    fill_circle(33,112,15,accent);
    char initial[2] = {yt_profile_name[0] ? yt_profile_name[0] : 'Y', 0};
    centered(initial,18,103,30,15,accent_fg);
  }
  label(yt_profile_name[0] ? yt_profile_name : "Minha conta",56,97,15,textc,330);
  char stats[96];
  snprintf(stats,sizeof(stats),"%d playlists  ·  %d curtidas  ·  %d canais",
           yt_profile_playlists,yt_profile_liked,yt_profile_subs);
  label(stats,56,115,12,muted,390);
  centered(yt_job == YT_GROUP ? "Abrindo..." : yt_job ? "Sincronizando..." : "SELECT  Opções",
           468,104,152,12,yt_job ? accent : muted);

  /* Section sub-tabs */
  const char *tabs[] = {"Playlists", "Curtidas", "Canais", "Neste console"};
  int active_tab = yt_library == YT_LIKED ? 1 : channels ? 2 : yt_library < YT_LIKED ? 3 : 0;
  for (int i=0; i<4; i++) yt_chip(10+i*156,139,150,tabs[i],i==active_tab,1,i);

  label(channels ? "Suas inscrições" : "Suas playlists",14,175,14,textc,405);
  char status[48] = "";
  if (youtube_count) snprintf(status,sizeof(status),"%d / %d",youtube_selection+1,youtube_count);
  centered(status,498,176,130,12,muted);

  int card_h = show_liked ? 152 : 234;
  int img_h = show_liked ? 92 : 164;
  int card_y = 195;
  if (!youtube_count) {
    centered(channels ? "Nenhuma inscrição encontrada" : "Nenhuma playlist nesta conta",10,256,620,17,textc);
    centered("Y para trocar de seção",10,284,620,13,muted);
  }
  int first = youtube_selection/3*3;
  for (int i=0; i<3 && first+i<youtube_count; i++) {
    const YoutubeRow *row = &youtube_rows[first+i];
    const YtCard *a = &yt_cards[i];
    int x = 10+i*209;
    bool focus = !yt_bar && yt_liked_focus < 0 && first+i==youtube_selection;
    rounded(x,card_y,201,card_h,12,panel);
    if (focus) {
      rounded_outline(x,card_y,201,card_h,12,accent);
      rounded_outline(x+1,card_y+1,199,card_h-2,11,accent);
    } else rounded_outline(x,card_y,201,card_h,12,elevated);
    SDL_Rect dst = {x+8,card_y+8,185,img_h};
    if (a->texture && !strcmp(a->id,row->cover)) {
      SDL_Rect src = a->src;
      int tw = channels ? img_h : 185;
      if (!channels && src.h*185 > src.w*img_h) { src.h = src.w*img_h/185; src.y = (a->src.h-src.h)/2; }
      else if (channels) {
        int side = src.w < src.h ? src.w : src.h;
        src.x += (src.w-side)/2; src.y += (src.h-side)/2; src.w = src.h = side;
        dst = (SDL_Rect){x+(201-tw)/2,card_y+8,tw,tw};
      }
      rounded_image(a->texture,src,dst,channels ? tw/2 : 8);
    } else {
      rounded(dst.x,dst.y,dst.w,dst.h,10,elevated);
      fill_circle(x+100,card_y+8+img_h/2,show_liked ? 20 : 28,accent);
      transport_icon(x+100,card_y+8+img_h/2,KP_PLAY,accent_fg);
    }
    if (row->duration[0]) {
      char count[48];
      snprintf(count,sizeof(count),"%.12s %s",row->duration,!strcmp(row->duration,"1")?"vídeo":"vídeos");
      rounded(x+104,card_y+img_h-18,84,21,5,(SDL_Color){8,10,14,225});
      centered(count,x+104,card_y+img_h-14,84,11,textc);
    }
    label(row->title,x+10,card_y+img_h+14,14,focus?accent:textc,181);
    label(row->channel,x+10,card_y+img_h+34,11,muted,181);
  }

  /* Liked videos preview shelf right on the logged-in page */
  if (show_liked) {
    label("Vídeos e músicas curtidas",14,354,13,textc,380);
    label("Baixo para selecionar",460,355,11,muted,168);
    for (int i=0; i<yt_liked_preview_count; i++) {
      const YoutubeRow *v = &yt_liked_preview[i];
      int x = 10+i*209;
      bool vfocus = !yt_bar && yt_liked_focus == i;
      rounded(x,374,201,60,9,panel);
      if (vfocus) {
        rounded_outline(x,374,201,60,9,accent);
        rounded_outline(x+1,375,199,58,8,accent);
      } else rounded_outline(x,374,201,60,9,elevated);
      rounded(x+8,386,34,34,7,elevated);
      transport_icon(x+25,403,KP_PLAY,accent);
      wrapped(v->title,x+48,382,144,12,15,2,vfocus?accent:textc);
      label(v->channel,x+48,415,10,muted,144);
    }
  }
  const FooterHint hints[]={{"DIR","Navegar"},{"B","Abrir"},{"Y","Seções"},{"SELECT","Opções"}};
  footer_hints(hints,4);
}

static void draw_youtube(void) {
  rect(0,0,640,480,bg);
  yt_green = accent;
  yt_ink = accent_fg;
  yt_panel = elevated;
  yt_white = textc;
  yt_grey = muted;
  if (yt_menu || yt_job == YT_ACTION) {
    rect(0,0,640,480,bg);
    panel_card(24,22,592,414,16);
    label("Opções do YouTube",44,38,20,textc,430);
    if (yt_action_count > 0 && yt_job != YT_ACTION) {
      char pos[32];
      snprintf(pos,sizeof(pos),"%d / %d",yt_choice+1,yt_action_count);
      centered(pos,506,43,92,13,muted);
    }
    rect(44,70,552,1,hairline());
    if (yt_job == YT_ACTION) centered("Carregando opções...",20,218,600,17,accent);
    else for (int i = 0, first = yt_choice/8*8; i < 8 && first+i < yt_action_count; i++) {
      int y = 84+i*42;
      bool focus = first+i == yt_choice;
      card(42,y,556,36,9,focus,panel);
      label(yt_actions[first+i].label,58,y+9,15,focus ? accent : textc,524);
    }
    centered(ab_hint("B Selecionar     SELECT / A Fechar"),10,448,620,13,muted);
    return;
  }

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
    const char *buttons[] = {"Buscar", "Buscar com IA", "Limpar", "Cancelar"};
    for (int r = 0; r < 5; r++) for (int c = 0; c < (r ? 10 : 4); c++) {
      int w = r ? 60 : 150, x = 20 + c * w, y = 155 + r * 55;
      bool focus = yt_row == r && yt_col == c;
      char ch[2] = {r ? podcast_keys[r - 1 + (yt_symbols ? 4 : 0)][c] : 0, 0};
      card(x, y, w - 5, 46, 9, focus, panel);
      centered(r ? (ch[0] == ' ' ? "_" : ch) : buttons[c], x, y + 13, w - 5, 16, focus ? accent : textc);
    }
    if (!yt_row && yt_col == 1)
      centered("Envia o texto à NVIDIA. Ex.: rock para treinar", 20, 440, 600, 14, accent);
    else label(ab_hint("B Digitar     A Apagar     X Símbolos     Y Buscar"), 28, 440, 14, muted, 580);
    return;
  }
  if (yt_setup) {
    centered("Entrar no YouTube",20,66,600,24,textc);
    panel_card(28,114,584,274,16);
    centered("O QR Code e o código do Google aparecem aqui",40,138,560,16,textc);
    centered("assim que o acesso for ativado uma única vez.",40,162,560,15,muted);
    centered("Envie o JSON OAuth (TV) ou a URL HTTPS pelo celular:",40,202,560,14,muted);
    glass_btn(76,236,488,50,12,true,false,false);
    centered("Y   Abrir QR Code Wi-Fi (celular)",76,250,488,17,accent_fg);
    centered("Ou copie direto para o cartão SD:",40,312,560,13,muted);
    centered("ports/kplayer/youtube-client.json",40,336,560,16,accent);
    centered(ab_hint("Y Abrir QR Wi-Fi     B Tentar novamente     A Fechar"),20,412,600,14,muted);
    return;
  }
  if (yt_job == YT_LOGIN) {
    centered("Entrar no YouTube",20,52,600,21,textc);
    if (!yt_code[0]) {
      centered("Solicitando código ao Google...",20,220,600,18,accent);
    } else {
      centered(yt_qr_size ? "Leia o QR ou abra no celular" : "Abra no celular",10,90,620,15,muted);
      centered(yt_verify,6,114,628,16,textc);
      if (yt_qr_size) {
        int cell = 188/(yt_qr_size+8);
        int size = cell*(yt_qr_size+8);
        int x = 320-size/2, y = 236-size/2;
        rect(x,y,size,size,(SDL_Color){255,255,255,255});
        for (int r=0;r<yt_qr_size;r++)
          for (int c=0;c<yt_qr_size;c++)
            if (yt_qr[r][c]=='#') rect(x+(c+4)*cell,y+(r+4)*cell,cell,cell,(SDL_Color){0,0,0,255});
      } else centered("Digite o endereço acima no navegador",10,222,620,17,textc);
      centered("Digite o código e confirme o acesso",10,335,620,15,muted);
      centered(yt_code,10,358,620,28,accent);
      int left = (int32_t)(yt_expires-SDL_GetTicks())/1000;
      char status[80];
      if (left > 0) snprintf(status,sizeof(status),"Aguardando confirmação   %d:%02d",left/60,left%60);
      else snprintf(status,sizeof(status),"Verificando autorização...");
      centered(status,10,405,620,15,textc);
    }
    centered(ab_hint("A Cancelar"),10,442,620,14,muted);
    return;
  }
  const char *sections[]={"Recentes","Favoritos","Inscrições","Músicas curtidas","Playlists","Faixas","Canais"};

  if (!yt_banner_loaded && renderer) {
    SDL_Rect src;
    yt_picture(&yt_banner, &src, "youtube-banner.png");
    yt_banner_loaded = true;
  }
  rect(0,0,640,46,bg);
  if (yt_banner) {
    SDL_Rect dst = {197,0,246,46};
    SDL_RenderCopy(renderer,yt_banner,NULL,&dst);
  } else {
    centered("K Player YouTube",20,12,600,20,textc);
  }
  rect(0,46,640,1,hairline());

  /* Clean 3-item top navigation bar (no duplicate Buscar tab) */
  rect(0,47,640,39,panel);
  yt_chip(10,51,170,"Início",yt_tab==YT_HOME,4,0);
  yt_chip(188,51,176,"Biblioteca",yt_tab==YT_LIBRARY,4,1);
  yt_chip(372,51,258,yt_job==YT_ACCOUNT ? "Conectando..." :
          yt_connected ? "Minha conta" : "Entrar no YouTube",yt_connected,4,2);
  rect(0,85,640,1,hairline());

  if (yt_collections()) { yt_draw_collections(); return; }

  /* Single unified toolbar: Mode switch + ONE Search bar */
  rounded_gradient(10,93,198,32,9,mix(elevated,panel,0.35f),panel);
  rounded_outline(10,93,198,32,9,hairline());
  if (youtube_music_tab) {
    rounded_gradient(12,95,94,28,7,mix(yt_green,textc,0.16f),mix(yt_green,bg,0.10f));
    top_sheen(13,96,92,6,alpha(textc,115));
  }
  if (yt_bar==3 && yt_button==0) rounded_outline(10,93,98,32,8,yt_white);
  centered("  Músicas",12,102,94,12,youtube_music_tab ? yt_ink : yt_grey);
  if (!youtube_music_tab) {
    rounded_gradient(110,95,96,28,7,mix(yt_green,textc,0.16f),mix(yt_green,bg,0.10f));
    top_sheen(111,96,94,6,alpha(textc,115));
  }
  if (yt_bar==3 && yt_button==1) rounded_outline(108,93,100,32,8,yt_white);
  centered("   Vídeos",110,102,96,12,!youtube_music_tab ? yt_ink : yt_grey);
  SDL_Color note=youtube_music_tab ? yt_ink : yt_grey;
  fill_circle(25,112,2,note); rect(27,104,2,9,note); rect(27,104,5,2,note);
  rounded_outline(122,105,12,8,2,youtube_music_tab ? yt_grey : yt_ink);

  rounded(216,93,414,32,9,panel);
  rounded_outline(216,93,414,32,9,yt_bar==2 ? yt_green : elevated);
  if (yt_bar==2) rounded_outline(215,92,416,34,10,yt_white);
  ring(233,108,5,3,yt_bar==2 ? yt_green : yt_grey);
  color(yt_bar==2 ? yt_green : yt_grey);
  SDL_RenderDrawLine(renderer,236,111,241,116);
  label(yt_query[0] ? yt_query : "Buscar música, artista ou vídeo...  (Y)",248,101,13,
        yt_query[0] ? yt_white : yt_grey,370);

  /* Section heading + controls */
  const char *heading = yt_tab==YT_LIBRARY && yt_library==YT_CONTENT ? yt_collection_title :
                        yt_tab==YT_LIBRARY ? sections[yt_library] :
                        yt_tab==YT_SEARCH ? "Resultados da busca" :
                        youtube_music_tab ? "Músicas em destaque" : "Vídeos em destaque";
  label(heading,12,135,17,yt_white,428);
  if (yt_job!=YT_IDLE) {
    label("Carregando YouTube...",12,156,11,yt_green,428);
  } else if (active && playing_youtube) {
    transport_icon(18,162,paused?KP_PAUSE:KP_PLAY,yt_green);
    label(title,30,155,11,yt_green,410);
  } else if (youtube_count) {
    char meta[96];
    snprintf(meta,sizeof(meta),"%d / %d  ·  SELECT Opções do YouTube",youtube_selection+1,youtube_count);
    label(meta,12,156,11,yt_grey,428);
  } else {
    label("SELECT  Opções do YouTube",12,156,11,yt_grey,428);
  }
  yt_chip(456,138,126,"   Tocar tudo",false,1,0);
  triangle(470,147,11,yt_green);
  yt_chip(588,138,42,"",false,1,1);
  color(yt_green);
  for (int d=-1;d<=1;d+=2) {
    int y=153+4*d;
    SDL_RenderDrawLine(renderer,600,153-4*d,614,y);
    SDL_RenderDrawLine(renderer,614,y,618,y);
    SDL_RenderDrawLine(renderer,615,y-3,618,y);
    SDL_RenderDrawLine(renderer,615,y+3,618,y);
  }

  int first=youtube_selection/3*3;
  if (!youtube_count) {
    centered(yt_job ? "Carregando..." : yt_tab==YT_LIBRARY ? "Sua biblioteca está vazia" :
             "Nenhum resultado",10,258,620,18,yt_white);
    centered(yt_tab==YT_LIBRARY ? "Y para trocar de seção" : "Y para pesquisar",10,286,620,13,yt_grey);
  }

  /* Row 1: 3 full 16:9 hero cards (zero clipping) */
  for (int slot=0;slot<3 && first+slot<youtube_count;slot++) {
    int idx=first+slot,x=10+slot*209,y=178;
    YoutubeRow *r=&youtube_rows[idx];
    bool focus=!yt_bar && idx==youtube_selection;
    bool playing_this=active && playing_youtube && !paused && !strcmp(r->id,youtube_playing_id);
    rounded(x,y,201,176,12,panel);
    if (focus) {
      rounded_outline(x,y,201,176,12,yt_green);
      rounded_outline(x+1,y+1,199,174,11,yt_green);
    } else rounded_outline(x,y,201,176,12,elevated);
    SDL_Rect target={x+8,y+8,185,104};
    YtCard *a=&yt_cards[slot];
    if (a->texture && !strcmp(a->id,r->id)) {
      SDL_Rect crop=a->src;
      if (crop.h*16>crop.w*9) { crop.h=crop.w*9/16; crop.y=(a->src.h-crop.h)/2; }
      rounded_image(a->texture,crop,target,8);
    } else {
      rounded(x+8,y+8,185,104,8,bg);
      transport_icon(x+100,y+60,KP_PLAY,yt_green);
    }
    if (r->fav || r->seen || r->sub || r->resume_ms) {
      const char *badge = r->resume_ms ? "Retomar" : r->fav ? "Favorito" : r->seen ? "Visto" : "Inscrito";
      rounded(x+12,y+12,68,18,5,(SDL_Color){8,10,14,225});
      centered(badge,x+12,y+14,68,11,r->seen && !r->resume_ms && !r->fav ? yt_white : accent);
    }
    if (r->duration[0]) {
      rounded(x+131,y+87,58,19,5,(SDL_Color){5,7,9,225});
      centered(r->duration,x+131,y+90,58,11,yt_white);
    }
    wrapped(r->title,x+10,y+117,154,13,16,2,focus?yt_green:yt_white);
    label(r->channel,x+10,y+153,11,yt_grey,178);
    rounded(x+167,y+119,25,25,6,playing_this ? yt_green : elevated);
    transport_icon(x+179,y+131,playing_this ? KP_PAUSE : KP_PLAY,playing_this ? yt_ink : yt_green);
  }

  /* Row 2: 3 compact horizontal cards (fully visible above footer) */
  for (int slot=3;slot<6 && first+slot<youtube_count;slot++) {
    int idx=first+slot,x=10+(slot-3)*209,y=366;
    YoutubeRow *r=&youtube_rows[idx];
    bool focus=!yt_bar && idx==youtube_selection;
    rounded(x,y,201,68,10,panel);
    if (focus) {
      rounded_outline(x,y,201,68,10,yt_green);
      rounded_outline(x+1,y+1,199,66,9,yt_green);
    } else rounded_outline(x,y,201,68,10,elevated);
    SDL_Rect target={x+8,y+11,76,44};
    YtCard *a=&yt_cards[slot];
    if (a->texture && !strcmp(a->id,r->id)) {
      SDL_Rect crop=a->src;
      if (crop.h*16>crop.w*9) { crop.h=crop.w*9/16; crop.y=(a->src.h-crop.h)/2; }
      rounded_image(a->texture,crop,target,6);
    } else {
      rounded(target.x,target.y,target.w,target.h,6,bg);
      transport_icon(x+46,y+33,KP_PLAY,yt_green);
    }
    wrapped(r->title,x+90,y+10,102,11,14,2,focus?yt_green:yt_white);
    label(r->channel,x+90,y+43,10,yt_grey,102);
  }

  rect(0,444,640,36,bg);
  rect(0,444,640,1,elevated);
  const FooterHint hints[]={{"DIR","Navegar"},{"B","Abrir"},{"X","Modo"},
      {"Y",yt_tab == YT_LIBRARY ? "Seções":"Buscar"},
      {"SELECT","Opções"}};
  footer_hints(hints,5);
}
#endif
