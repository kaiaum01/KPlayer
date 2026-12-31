#ifndef KP_PLAYBACK_RESUME_H
#define KP_PLAYBACK_RESUME_H

static void save_resume(void) {
  if (playing_podcast) { podcast_save_progress(); return; }
  if (!active || playing_radio || playing_youtube || !current_path[0] || strchr(current_path, '\n') || strchr(current_path, '\r')) return;
  long long pos = now_ms();
  if (pos < 0) return;
  char full[PATH_MAX];
  if (!realpath(current_path, full)) return;
  if (!playing_audio && !playing_iptv && !playing_news_video) {
    kp_wh_record(full, pos, duration_ms());
  }
  FILE *f = fopen("resume.tmp", "w");
  if (!f) return;
  bool ok = fprintf(f, "%lld\n%s\n", pos, full) > 0;
  if (fclose(f) == 0 && ok) rename("resume.tmp", "resume.cfg");
}
static void resume_last(void) {
  FILE *f = fopen("resume.cfg", "r");
  if (!f) { notify(tr("Nenhuma mídia para retomar")); return; }
  char line[PATH_MAX + 4], position[40], *end;
  bool ok = fgets(position, sizeof(position), f) && fgets(line, sizeof(line), f);
  fclose(f);
  if (!ok || !strchr(position, '\n') || !strchr(line, '\n')) { notify(tr("Nenhuma mídia para retomar")); return; }
  long long ms = strtoll(position, &end, 10);
  if (end == position || *end != '\n' || ms < 0 || ms > 604800000LL) { notify(tr("Nenhuma mídia para retomar")); return; }
  line[strcspn(line, "\r\n")] = 0;
  struct stat st;
  if (!kp_absolute_path(line) || !supported(line) || stat(line, &st) || !S_ISREG(st.st_mode)) {
    notify(tr("Nenhuma mídia para retomar")); return;
  }
  char *path = strdup(line);
  if (!path) return;
  clear_queue();
  queue_paths[0] = path;
  queue_count = 1;
  queue_index = queue_selected = 0;
  play_path(path);
  if (active && !strcmp(current_path, path)) {
    resume_pending_ms = ms;
    resume_deadline = SDL_GetTicks() + 15000;
  }
}
static void playback_resume_tick(uint32_t frame) {
  static uint32_t resume_next_save;
  if (resume_pending_ms >= 0) {
    if ((int32_t)(SDL_GetTicks() - resume_deadline) >= 0) resume_pending_ms = -1;
    else if (player && libvlc_media_player_is_seekable(player)) {
      libvlc_media_player_set_time(player, resume_pending_ms);
      resume_pending_ms = -1;
    }
  }
  if (!playing_radio && resume_pending_ms < 0 && (int32_t)(frame - resume_next_save) >= 0) {
    save_resume();
    resume_next_save = frame + 10000;
  }
}

#endif /* KP_PLAYBACK_RESUME_H */
