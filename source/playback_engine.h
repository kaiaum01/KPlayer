#ifndef KP_PLAYBACK_ENGINE_H
#define KP_PLAYBACK_ENGINE_H

static void play_path_using(const char *path, libvlc_media_player_t *prepared) {
  radio_cancel_retries();
  resume_pending_ms = -1;
  if (!engine || !player) {
    notify(tr("Motor de mídia indisponível neste sistema"));
    return;
  }
  char saved[PATH_MAX];
  snprintf(saved, sizeof(saved), "%s", path);
  libvlc_media_t *m = prepared ? NULL : libvlc_media_new_path(engine, saved);
  if (!prepared && !m) {
    notify(tr("Não foi possível abrir a mídia"));
    return;
  }
  stop_media();
  if (prepared) {
    libvlc_media_player_release(player);
    player = prepared;
    libvlc_audio_set_volume(player, crossfade_volume);
  }
  sfx_release_device();
  snprintf(current_path, sizeof(current_path), "%s", saved);
  const char *name = strrchr(saved, '/');
  name = name ? name + 1 : saved;
  snprintf(media_name, sizeof(media_name), "%.511s", name);
  snprintf(title, sizeof(title), "%.511s", name);
  char *dot = strrchr(title, '.');
  if (dot)
    *dot = 0;
  artist[0] = album[0] = 0;
  playing_audio = audio_file(name);
  media_sample_rate = media_channels = media_bitrate_kbps = 0;
  media_ui_read_file_info(saved);
  load_lyrics(saved);
  load_cover(saved);
  apply_local_metadata(saved);
  plain_scroll = 0;
  queue_selected = queue_index;
  if (!prepared) {
    if (audio_loudness_norm && p_libvlc_media_add_option) {
      p_libvlc_media_add_option(m, ":audio-replay-gain-mode=track");
    }
#ifdef _WIN32
    subtitle_cpu=!dsp.hw;subtitle_pause=false;
    if(!playing_audio && p_libvlc_media_add_option)
      p_libvlc_media_add_option(m,dsp.hw?":avcodec-hw=any":":avcodec-hw=none");
    if(playing_audio && p_libvlc_media_add_option)p_libvlc_media_add_option(m,":no-video");
    sound_eq(player);
    if(dsp.selected[0])sound_output(player);
    if(p_libvlc_audio_set_volume)libvlc_audio_set_volume(player,crossfade_volume);
#endif
    libvlc_media_player_set_media(player, m);
    libvlc_media_release(m);
    if (libvlc_media_player_play(player) < 0) {
      notify(tr("Falha ao iniciar. Consulte log.txt"));
      return;
    }
  }
  active = true;
#ifdef _WIN32
  history_pending=media_hash_path(saved);
#endif
  meta_pending = true;
  meta_deadline = SDL_GetTicks() + 8000;
  meta_next = 0;
  libvlc_media_player_set_rate(player, playing_audio ? 1.0f : rate);
  mode = playing_audio ? 4 : 1;
  if (playing_audio) {
    audio_ab_a = -1;
    audio_ab_b = -1;
    audio_stats_plays++;
  }
  if (!playing_audio) {
    video_osd_row = 0;
    video_dock_idx = 0;
    video_locked = false;
    video_ab_a = -1;
    video_ab_b = -1;
    long long wh_pos = kp_wh_find_ms(saved, NULL);
    if (wh_pos >= 5000) {
      resume_pending_ms = wh_pos;
      resume_deadline = SDL_GetTicks() + 15000;
      char wt[32], msg[64];
      time_string(wh_pos, wt, sizeof(wt));
      snprintf(msg, sizeof(msg), "Continuando de %s", wt);
      video_show_toast(msg);
    }
  }
  osd_until = SDL_GetTicks() + 3500;
  show_osd = true;
}
static void play_path(const char *path) { play_path_using(path, NULL); }

#define CROSSFADE_MS 3000

static bool crossfade_poll(libvlc_state_t state) {
  int cf_ms = audio_crossfade_sec * 1000;
  if (cf_ms <= 0 || kp_amem_active || !p_libvlc_audio_set_volume || !p_libvlc_audio_get_volume ||
      !p_libvlc_media_add_option || !playing_audio || playing_podcast ||
      playing_youtube || playing_radio || paused || repeat_mode == 1 || queue_count < 2 ||
      queue_index < 0 || queue_index >= queue_count ||
      strcmp(current_path, queue_paths[queue_index])) {
    crossfade_cancel();
    return false;
  }
  long long position = now_ms(), remaining = duration_ms() - position;
  if (crossfade_player) {
    libvlc_state_t incoming = libvlc_media_player_get_state(crossfade_player);
    if (queue_index != crossfade_source || crossfade_target >= queue_count ||
        strcmp(queue_paths[crossfade_target], crossfade_path) ||
        repeat_mode != crossfade_repeat || shuffle_enabled != crossfade_shuffle ||
        state == libvlc_Error || incoming == libvlc_Error || incoming == libvlc_Ended ||
        (state == libvlc_Ended && incoming != libvlc_Playing)) {
      crossfade_cancel();
      return false;
    }
    if (state == libvlc_Ended || (remaining <= 100 && incoming == libvlc_Playing)) {
      libvlc_media_player_t *prepared = crossfade_player;
      crossfade_player = NULL;
      queue_index = crossfade_target;
      memcpy(shuffle_seen, crossfade_seen, sizeof(shuffle_seen));
      shuffle_seen_count = crossfade_seen_count;
      int previous_mode = mode;
      play_path_using(crossfade_path, prepared);
      mode = previous_mode;
      return true;
    }
    if (incoming == libvlc_Playing) {
      long long elapsed = position - crossfade_begin_ms;
      if (elapsed > cf_ms) elapsed = cf_ms;
      if (elapsed < 0) elapsed = 0;
      int incoming_volume = (int)(crossfade_volume * elapsed / cf_ms);
      libvlc_audio_set_volume(player, crossfade_volume - incoming_volume);
      libvlc_audio_set_volume(crossfade_player, incoming_volume);
    }
    return false;
  }
  if (crossfade_attempted || state != libvlc_Playing || position < cf_ms || remaining > cf_ms ||
      remaining < 500 || resume_pending_ms >= 0)
    return false;
  crossfade_attempted = true;
  bool previous_seen[MAX_FILES];
  memcpy(previous_seen, shuffle_seen, sizeof(previous_seen));
  int previous_count = shuffle_seen_count;
  crossfade_source = queue_index;
  bool next = queue_advance(1, true);
  crossfade_target = queue_index;
  memcpy(crossfade_seen, shuffle_seen, sizeof(crossfade_seen));
  crossfade_seen_count = shuffle_seen_count;
  memcpy(shuffle_seen, previous_seen, sizeof(shuffle_seen));
  shuffle_seen_count = previous_count;
  queue_index = crossfade_source;
  if (!next || crossfade_target == crossfade_source) return false;
  const char *next_path = queue_paths[crossfade_target];
  if (!audio_file(next_path)) return false;
  libvlc_media_t *media = libvlc_media_new_path(engine, next_path);
  if (!media) return false;
  crossfade_player = libvlc_media_player_new(engine);
  if (!crossfade_player) {
    libvlc_media_release(media);
    return false;
  }
  crossfade_volume = libvlc_audio_get_volume(player);
  if (crossfade_volume < 0) crossfade_volume = 100;
  p_libvlc_media_add_option(media, ":no-video");
  libvlc_video_set_callbacks(crossfade_player, lock_video, unlock_video, NULL, NULL);
  libvlc_video_set_format_callbacks(crossfade_player, format_video, cleanup_video);
  libvlc_media_player_set_media(crossfade_player, media);
  libvlc_media_release(media);
#ifdef _WIN32
  sound_eq(crossfade_player);
  if(dsp.selected[0])sound_output(crossfade_player);
#else
  apply_equalizer_to(crossfade_player);
#endif
  if (libvlc_audio_set_volume(crossfade_player, 0) < 0 ||
      libvlc_media_player_play(crossfade_player) < 0) {
    crossfade_cancel();
    return false;
  }
  crossfade_repeat = repeat_mode;
  crossfade_shuffle = shuffle_enabled;
  crossfade_begin_ms = position;
  snprintf(crossfade_path, sizeof(crossfade_path), "%s", next_path);
  return false;
}

/* During a crossfade, transfer the steady volume instead of a transient gain. */
static int playback_handoff_volume(void) {
  int handoff_volume = crossfade_volume;
  if (kp_amem_active) {
    pthread_mutex_lock(&kp_amem_mutex);
    handoff_volume = kp_amem_gain;
    pthread_mutex_unlock(&kp_amem_mutex);
  } else if (player && p_libvlc_audio_get_volume && !crossfade_player) {
    int v = libvlc_audio_get_volume(player);
    if (v >= 0) handoff_volume = v;
  }
  return handoff_volume < 0 ? 0 : handoff_volume > 100 ? 100 : handoff_volume;
}

#endif /* KP_PLAYBACK_ENGINE_H */
