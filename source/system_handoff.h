#ifndef KP_SYSTEM_HANDOFF_H
#define KP_SYSTEM_HANDOFF_H

static int kp_sys_inject_run(const char *cmd, const char *arg) {
  if (is_archr_system) return -1;
  const char *mock = getenv("KPLAYER_TEST_SYS_INJECT");
  if (mock && !strcmp(mock, "ok")) return 0;
  if (mock && !strcmp(mock, "fail")) return 1;
  if (!cmd || !cmd[0]) return -1;
  if (access("./system_inject.py", R_OK) != 0) return -1;
  extern char **environ;
  char *argv[5];
  int argc = 0;
  argv[argc++] = "python3";
  argv[argc++] = "./system_inject.py";
  argv[argc++] = (char *)cmd;
  if (arg && arg[0]) argv[argc++] = (char *)arg;
  argv[argc] = NULL;
  pid_t pid = 0;
  if (posix_spawnp(&pid, "python3", NULL, NULL, argv, environ) != 0)
    return -1;
  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) return -1;
  }
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  return -1;
}
static void kp_sys_inject_detect(void) {
  if (is_archr_system) {
    system_miniplayer_installed = false;
    return;
  }
  bool state_ok = access(".system-inject-state.json", F_OK) == 0;
  bool so_ok = access("/usr/local/lib/libkp_overlay.so", F_OK) == 0;
  if (state_ok && so_ok) {
    system_miniplayer_installed = true;
    bg_audio_preview = true;
  } else if (!state_ok && !so_ok) {
    system_miniplayer_installed = false;
  } else {
    system_miniplayer_installed = state_ok;
  }
}
static int append_cached_audio_tracks(FmBgTrack *tracks, char titles[][128],
                                      int count, char **owned_uris,
                                      int *owned_count) {
  pthread_mutex_lock(&media_cache_mutex);
  for (int i = 0; i < cached_media_total && count < BG_MP_MAX_TRACKS; i++) {
    const Item *item = &cached_media[i];
    if (!item->path || !audio_file(item->path)) continue;

    bool duplicate = false;
    for (int j = 0; j < count; j++) {
      if (!strcmp(tracks[j].uri, item->path)) {
        duplicate = true;
        break;
      }
    }
    if (duplicate) continue;

    // The scanner can replace the cache as soon as we release its lock.
    char *uri = strdup(item->path);
    if (!uri) break;
    owned_uris[(*owned_count)++] = uri;
    snprintf(titles[count], sizeof(titles[count]), "%.127s",
             item->name ? item->name : item->path);
    tracks[count] = (FmBgTrack){.uri = uri, .title = titles[count], .is_radio = false};
    count++;
  }
  pthread_mutex_unlock(&media_cache_mutex);
  return count;
}

static bool kp_export_audio_payload(const char *out_path, const char *target_path,
                                    bool is_script, bool enable_miniplayer) {
  const char *mtype = "none";
  const char *muri = "";
  const char *mtitle = "";
  long long mpos = 0;
  bool auto_play = false;
  bool keep_bg = false;
  FmBgTrack bg_tracks[BG_MP_MAX_TRACKS];
  char bg_title_buf[BG_MP_MAX_TRACKS][128];
  char *bg_owned_uris[BG_MP_MAX_TRACKS];
  int bg_owned_count = 0;
  int bg_track_count = 0;
  int bg_track_index = 0;

  if (enable_miniplayer && active && playing_radio && radio_current_station.url[0]) {
    mtype = "radio";
    muri = radio_current_station.url;
    mtitle = radio_current_station.name;
    keep_bg = true;
    auto_play = !paused;
    bool found_cur = false;
    for (int i = 0; i < radio_count && bg_track_count < BG_MP_MAX_TRACKS; i++) {
      if (!radio_stations[i].url[0]) continue;
      if (!strcmp(radio_stations[i].url, radio_current_station.url)) {
        bg_track_index = bg_track_count;
        found_cur = true;
      }
      bg_tracks[bg_track_count].uri = radio_stations[i].url;
      bg_tracks[bg_track_count].title = radio_stations[i].name;
      bg_tracks[bg_track_count].is_radio = true;
      bg_track_count++;
    }
    if (!found_cur && bg_track_count < BG_MP_MAX_TRACKS) {
      bg_track_index = bg_track_count;
      bg_tracks[bg_track_count].uri = radio_current_station.url;
      bg_tracks[bg_track_count].title = radio_current_station.name;
      bg_tracks[bg_track_count].is_radio = true;
      bg_track_count++;
    }
  } else if (enable_miniplayer && active && playing_audio && current_path[0]) {
    mtype = "music";
    muri = current_path;
    mtitle = title[0] ? title : media_name;
    keep_bg = true;
    auto_play = !paused;
    if (player) {
      libvlc_time_t cur_t = libvlc_media_player_get_time(player);
      if (cur_t > 0) mpos = (long long)cur_t;
    }
    bool found_cur = false;
    for (int i = 0; i < queue_count && bg_track_count < BG_MP_MAX_TRACKS; i++) {
      if (!queue_paths[i] || !queue_paths[i][0]) continue;
      if (!strcmp(queue_paths[i], current_path)) {
        bg_track_index = bg_track_count;
        found_cur = true;
        snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s", mtitle);
      } else {
        const char *bn = strrchr(queue_paths[i], '/');
        snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s",
                 (bn && bn[1]) ? bn + 1 : queue_paths[i]);
      }
      bg_tracks[bg_track_count].uri = queue_paths[i];
      bg_tracks[bg_track_count].title = bg_title_buf[bg_track_count];
      bg_tracks[bg_track_count].is_radio = false;
      bg_track_count++;
    }
    if (!found_cur && bg_track_count < BG_MP_MAX_TRACKS) {
      bg_track_index = bg_track_count;
      snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s", mtitle);
      bg_tracks[bg_track_count].uri = current_path;
      bg_tracks[bg_track_count].title = bg_title_buf[bg_track_count];
      bg_tracks[bg_track_count].is_radio = false;
      bg_track_count++;
    }
    /* If opened as a single song, scan sibling audio files in the same folder */
    if (bg_track_count <= 1 && current_path[0] == '/') {
      char dir_buf[1024];
      snprintf(dir_buf, sizeof(dir_buf), "%.1023s", current_path);
      char *slash = strrchr(dir_buf, '/');
      if (slash && slash > dir_buf) {
        *slash = 0;
        DIR *d = opendir(dir_buf);
        if (d) {
          char *sibs[BG_MP_MAX_TRACKS];
          int sib_n = 0;
          struct dirent *de;
          while ((de = readdir(d)) != NULL && sib_n < BG_MP_MAX_TRACKS) {
            if (de->d_name[0] == '.' || !audio_file(de->d_name)) continue;
            char full[1024];
            snprintf(full, sizeof(full), "%.700s/%.300s", dir_buf, de->d_name);
            sibs[sib_n++] = strdup(full);
          }
          closedir(d);
          for (int a = 1; a < sib_n; a++) {
            char *key_s = sibs[a];
            int b = a - 1;
            while (b >= 0 && strcasecmp(sibs[b], key_s) > 0) {
              sibs[b + 1] = sibs[b];
              b--;
            }
            sibs[b + 1] = key_s;
          }
          if (sib_n > 1) {
            bg_track_count = 0;
            bg_track_index = 0;
            for (int a = 0; a < sib_n && bg_track_count < BG_MP_MAX_TRACKS; a++) {
              if (!sibs[a]) continue;
              bg_owned_uris[bg_owned_count++] = sibs[a];
              if (!strcmp(sibs[a], current_path)) {
                bg_track_index = bg_track_count;
                snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s", mtitle);
              } else {
                const char *bn = strrchr(sibs[a], '/');
                snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s",
                         (bn && bn[1]) ? bn + 1 : sibs[a]);
              }
              bg_tracks[bg_track_count].uri = sibs[a];
              bg_tracks[bg_track_count].title = bg_title_buf[bg_track_count];
              bg_tracks[bg_track_count].is_radio = false;
              bg_track_count++;
            }
          } else {
            for (int a = 0; a < sib_n; a++) free(sibs[a]);
          }
        }
      }
    }
    if (bg_track_count <= 1) {
      bg_track_count = append_cached_audio_tracks(bg_tracks, bg_title_buf,
                                                  bg_track_count, bg_owned_uris,
                                                  &bg_owned_count);
    }
  } else if (enable_miniplayer) {
    /* Native Mini-Player ready even when paused/idle: export queue, cached audio, or radios */
    for (int i = 0; i < queue_count && bg_track_count < BG_MP_MAX_TRACKS; i++) {
      if (!queue_paths[i] || !queue_paths[i][0]) continue;
      const char *bn = strrchr(queue_paths[i], '/');
      snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s",
               (bn && bn[1]) ? bn + 1 : queue_paths[i]);
      bg_tracks[bg_track_count].uri = queue_paths[i];
      bg_tracks[bg_track_count].title = bg_title_buf[bg_track_count];
      bg_tracks[bg_track_count].is_radio = false;
      bg_track_count++;
    }
    if (bg_track_count == 0) {
      bg_track_count = append_cached_audio_tracks(bg_tracks, bg_title_buf,
                                                  bg_track_count, bg_owned_uris,
                                                  &bg_owned_count);
    }
    if (bg_track_count == 0 && radio_count > 0) {
      for (int i = 0; i < radio_count && bg_track_count < BG_MP_MAX_TRACKS; i++) {
        if (!radio_stations[i].url[0]) continue;
        bg_tracks[bg_track_count].uri = radio_stations[i].url;
        bg_tracks[bg_track_count].title = radio_stations[i].name;
        bg_tracks[bg_track_count].is_radio = true;
        bg_track_count++;
      }
    }
    /* Export an idle queue without starting an unrelated track on minimize. */
    keep_bg = true;
    auto_play = false;
    if (bg_track_count > 0) {
      bg_track_index = 0;
      mtype = bg_tracks[0].is_radio ? "radio" : "music";
      muri = bg_tracks[0].uri;
      mtitle = bg_tracks[0].title;
    }
  }

  char accent_hex[16];
  SDL_Color ac = themes[theme_index].highlight;
  snprintf(accent_hex, sizeof(accent_hex), "#%02x%02x%02x", ac.r, ac.g, ac.b);
  int handoff_volume = crossfade_volume;
  if (kp_amem_active) {
    pthread_mutex_lock(&kp_amem_mutex);
    handoff_volume = kp_amem_gain;
    pthread_mutex_unlock(&kp_amem_mutex);
  } else if (player && p_libvlc_audio_get_volume && !crossfade_player) {
    int v = libvlc_audio_get_volume(player);
    if (v >= 0) handoff_volume = v;
  }
  if (handoff_volume > 100) handoff_volume = 100;
  bool ok = fm_write_bg_launch_json_ext(out_path, target_path ? target_path : "",
                                        is_script, keep_bg, auto_play,
                                        mtype, muri, mpos, handoff_volume, mtitle, accent_hex,
                                        bg_tracks, bg_track_count, bg_track_index);
  for (int i = 0; i < bg_owned_count; i++) free(bg_owned_uris[i]);
  return ok;
}

#endif /* KP_SYSTEM_HANDOFF_H */
