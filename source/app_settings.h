#ifndef KP_APP_SETTINGS_H
#define KP_APP_SETTINGS_H

static void save_settings(void) {
  FILE *f = fopen("settings.tmp", "w");
  if (!f)
    return;
  fprintf(f,
          "KPLAYER_SETTINGS 2\nfit %d\nloop %d\nrate %.2f\ntheme %d\n"
          "location %d\nrepeat %d\nshuffle %d\ndisplay %d\n"
          "home_inv %d\ntutorial %d\nss_sec %d\nss_viz %d\nss_clock %d\nss_lyrics %d\n"
          "seen_ver %s\nui_sfx %d\nbg_audio %d\nadult_18 %d\n"
          "sleep_act %d\nbrightness %d\nadult_pin_on %d\nadult_pin_h %llu\n"
          "swap_ab %d\n",
          fit, loop_video, rate, theme_index,
          network_location_enabled ? 1 : 0, repeat_mode,
          shuffle_enabled ? 1 : 0, 0,
          0, tutorial_done ? 1 : 0,
          ss_timeout_idx, ss_viz_style, ss_show_clock ? 1 : 0, ss_show_lyrics ? 1 : 0,
          seen_version[0] ? seen_version : "-", ui_sfx_enabled ? 1 : 0,
          bg_audio_preview ? 1 : 0, adult_section_unlocked ? 1 : 0,
          sleep_action, kp_hw_brightness_pct, adult_pin_enabled ? 1 : 0,
          (unsigned long long)adult_pin_hash, swap_ab ? 1 : 0);
  if (!home_tile_order_ready) home_tile_order_reset();
  fprintf(f, "home_order ");
  for (int i = 0; i < HOME_BLADE_COUNT; i++) {
    fprintf(f, "%s%d", i == 0 ? "" : ",", home_tile_order[i]);
  }
  fprintf(f, "\n");
  fprintf(f, "audio_cf %d\naudio_gapless %d\naudio_norm %d\nsleep_fade %d\nsleep_eot %d\nstats_sec %llu\nstats_plays %lu\n",
          audio_crossfade_sec, audio_gapless ? 1 : 0, audio_loudness_norm ? 1 : 0,
          sleep_fade_out ? 1 : 0, sleep_end_of_track ? 1 : 0,
          audio_stats_sec, audio_stats_plays);
  fprintf(f, "game_mix %d\ngame_duck %d\ngame_genre %d\nhold_combo %d\nbat_prof %d\nauto_eco %d\n",
          game_mix_pct, game_duck_enabled ? 1 : 0, game_genre_idx,
          hold_combo_mode, battery_profile, auto_eco_below20 ? 1 : 0);
  fprintf(f, "lrc_off %d\nauto_lrc %d\nauto_cover %d\nweb_rem %d\npeer_mode %d\n",
          lyric_offset_ms, auto_fetch_lrc ? 1 : 0, auto_fetch_cover ? 1 : 0,
          web_remote_enabled ? 1 : 0, r36s_peer_mode);
  fprintf(f, "remap_x %d\nremap_y %d\nremap_l2 %d\nremap_r2 %d\nmini_combo %d\nhome_mask %u\ndyn_cover %d\n",
          remap_x, remap_y, remap_l2, remap_r2, mini_combo_mode, (unsigned)home_hidden_mask,
          dynamic_cover_theme ? 1 : 0);
  fprintf(f, "music_triggers 1\ndesktop_home %d\n", desktop_home ? 1 : 0);
  if (fclose(f) == 0)
    rename("settings.tmp", "settings.cfg");
}
static void load_settings(void) {
  is_archr_system = kp_detect_archr();
  apply_theme(THEME_CONSOLE_BLADE);
  home_tile_order_reset();
  remap_l2 = 5;
  remap_r2 = 3;
  desktop_home = false;
  swap_ab = false;
  FILE *f = fopen("settings.cfg", "r");
  if (!f) return;
  char line[160];
  char saved_seen[32] = "";
  int legacy_setting, ft, loop, saved_theme = THEME_CONSOLE_BLADE, saved_location = 0,
                                saved_repeat = -1, saved_shuffle = 0,
                                saved_display = 0, saved_home_inv = 0,
                                saved_tutorial = 0, saved_ss_sec = 1,
                                saved_ss_viz = 0, saved_ss_clock = 1,
                                saved_ss_lyrics = 1, saved_ui_sfx = 1,
                                saved_bg_audio = 0, saved_adult_18 = 0,
                                saved_sleep_act = 0, saved_brightness = 100,
                                saved_pin_on = 0;
  unsigned long long saved_pin_h = 0;
  float r;
  bool valid = false;
  if (fgets(line, sizeof(line), f)) {
    if (!strcmp(line, "KPLAYER_SETTINGS 2\n")) {
      valid = fscanf(f, "fit %d\nloop %d\nrate %f", &ft, &loop, &r) == 3;
      if (valid && fscanf(f, "\ntheme %d", &saved_theme) != 1)
        saved_theme = THEME_CONSOLE_BLADE;
      if (valid && fscanf(f, "\nlocation %d", &saved_location) != 1) saved_location = 0;
      if (valid && fscanf(f, "\nrepeat %d", &saved_repeat) != 1) saved_repeat = -1;
      if (valid && fscanf(f, "\nshuffle %d", &saved_shuffle) != 1) saved_shuffle = 0;
      if (valid && fscanf(f, "\ndisplay %d", &saved_display) != 1) saved_display = 0;
      if (valid && fscanf(f, "\nhome_inv %d", &saved_home_inv) != 1) saved_home_inv = 0;
      if (valid && fscanf(f, "\ntutorial %d", &saved_tutorial) != 1) saved_tutorial = 0;
      if (valid && fscanf(f, "\nss_sec %d", &saved_ss_sec) != 1) saved_ss_sec = 1;
      if (valid && fscanf(f, "\nss_viz %d", &saved_ss_viz) != 1) saved_ss_viz = 0;
      if (valid && fscanf(f, "\nss_clock %d", &saved_ss_clock) != 1) saved_ss_clock = 1;
      if (valid && fscanf(f, "\nss_lyrics %d", &saved_ss_lyrics) != 1) saved_ss_lyrics = 1;
      if (valid && fscanf(f, "\nseen_ver %31s", saved_seen) != 1) saved_seen[0] = 0;
      if (valid && fscanf(f, "\nui_sfx %d", &saved_ui_sfx) != 1) saved_ui_sfx = 1;
      if (valid && fscanf(f, "\nbg_audio %d", &saved_bg_audio) != 1) saved_bg_audio = 0;
      if (valid && fscanf(f, "\nadult_18 %d", &saved_adult_18) != 1) saved_adult_18 = 0;
      if (valid && fscanf(f, "\nsleep_act %d", &saved_sleep_act) != 1) saved_sleep_act = 0;
      if (valid && fscanf(f, "\nbrightness %d", &saved_brightness) != 1) saved_brightness = 100;
      if (valid && fscanf(f, "\nadult_pin_on %d", &saved_pin_on) != 1) saved_pin_on = 0;
      if (valid && fscanf(f, "\nadult_pin_h %llu", &saved_pin_h) != 1) saved_pin_h = 0;
    } else
      valid = sscanf(line, "%d %d %d %f", &legacy_setting, &ft, &loop, &r) == 4;
  }
  if (valid && ft >= 0 && ft <= 2 && (loop == 0 || loop == 1) && r >= .5f &&
      r <= 2) {
    fit = ft == 1;
    loop_video = loop;
    repeat_mode = saved_repeat >= 0 && saved_repeat <= 2 ? saved_repeat : loop;
    loop_video = repeat_mode == 1;
    shuffle_enabled = saved_shuffle == 1;
    /* Legacy display preference is ignored. Geometry follows the SDL output. */
    (void)saved_home_inv;
    tutorial_done = saved_tutorial == 1;
    ss_timeout_idx = (saved_ss_sec >= 0 && saved_ss_sec < SS_TIMEOUT_COUNT) ? saved_ss_sec : 1;
    ss_viz_style = (saved_ss_viz >= 0 && saved_ss_viz < SS_VIZ_COUNT) ? saved_ss_viz : 0;
    ss_show_clock = saved_ss_clock != 0;
    ss_show_lyrics = saved_ss_lyrics != 0;
    ui_sfx_enabled = saved_ui_sfx != 0;
    bg_audio_preview = saved_bg_audio == 1;
    adult_section_unlocked = saved_adult_18 == 1;
    sleep_action = saved_sleep_act == 1 ? 1 : 0;
    kp_hw_set_brightness_pct(saved_brightness);
    adult_pin_enabled = saved_pin_on == 1;
    adult_pin_hash = (uint64_t)saved_pin_h;
    swap_ab = read_swap_ab(f);
    read_home_order(f);
    bool saved_triggers = false;
    rewind(f);
    while (fgets(line, sizeof(line), f)) {
      int iv = 0;
      unsigned long long uv = 0;
      unsigned long lv = 0;
      if (sscanf(line, "audio_cf %d", &iv) == 1 && iv >= 0 && iv <= 6) audio_crossfade_sec = iv;
      else if (sscanf(line, "audio_gapless %d", &iv) == 1) audio_gapless = iv != 0;
      else if (sscanf(line, "audio_norm %d", &iv) == 1) audio_loudness_norm = iv != 0;
      else if (sscanf(line, "sleep_fade %d", &iv) == 1) sleep_fade_out = iv != 0;
      else if (sscanf(line, "sleep_eot %d", &iv) == 1) sleep_end_of_track = iv != 0;
      else if (sscanf(line, "stats_sec %llu", &uv) == 1) audio_stats_sec = uv;
      else if (sscanf(line, "stats_plays %lu", &lv) == 1) audio_stats_plays = lv;
      else if (sscanf(line, "game_mix %d", &iv) == 1 && iv >= 10 && iv <= 100) game_mix_pct = iv;
      else if (sscanf(line, "game_duck %d", &iv) == 1) game_duck_enabled = iv != 0;
      else if (sscanf(line, "game_genre %d", &iv) == 1 && iv >= 0 && iv < 4) game_genre_idx = iv;
      else if (sscanf(line, "hold_combo %d", &iv) == 1) hold_combo_mode = iv ? 1 : 0;
      else if (sscanf(line, "bat_prof %d", &iv) == 1 && iv >= 0 && iv < 3) battery_profile = iv;
      else if (sscanf(line, "auto_eco %d", &iv) == 1) auto_eco_below20 = iv != 0;
      else if (sscanf(line, "lrc_off %d", &iv) == 1 && iv >= -5000 && iv <= 5000) lyric_offset_ms = iv;
      else if (sscanf(line, "auto_lrc %d", &iv) == 1) auto_fetch_lrc = iv != 0;
      else if (sscanf(line, "auto_cover %d", &iv) == 1) auto_fetch_cover = iv != 0;
      else if (sscanf(line, "web_rem %d", &iv) == 1) web_remote_enabled = iv != 0;
      else if (sscanf(line, "peer_mode %d", &iv) == 1 && iv >= 0 && iv < 3) r36s_peer_mode = iv;
      else if (sscanf(line, "remap_x %d", &iv) == 1 && iv >= 0 && iv < 5) remap_x = iv;
      else if (sscanf(line, "remap_y %d", &iv) == 1 && iv >= 0 && iv < 5) remap_y = iv;
      else if (sscanf(line, "remap_l2 %d", &iv) == 1 && iv >= 0 && iv < 6) remap_l2 = iv;
      else if (sscanf(line, "remap_r2 %d", &iv) == 1 && iv >= 0 && iv < 6) remap_r2 = iv;
      else if (sscanf(line, "mini_combo %d", &iv) == 1 && iv >= 0 && iv < 3) mini_combo_mode = iv;
      else if (sscanf(line, "home_mask %lu", &lv) == 1) home_hidden_mask = (uint32_t)lv;
      else if (sscanf(line, "music_triggers %d", &iv) == 1) saved_triggers = iv == 1;
      else if (sscanf(line, "desktop_home %d", &iv) == 1) desktop_home = iv == 1;
      else if (sscanf(line, "dyn_cover %d", &iv) == 1) dynamic_cover_theme = iv != 0;
    }
    /* Upgrade only the old defaults. Explicit remaps survive updates. */
    if (!saved_triggers) {
      if (!remap_l2) remap_l2 = 5;
      if (!remap_r2) remap_r2 = 3;
    }
    if (saved_seen[0] && strcmp(saved_seen, "-") != 0)
      snprintf(seen_version, sizeof(seen_version), "%.31s", saved_seen);
    else
      seen_version[0] = 0;
    rate = r;
    (void)saved_theme;
    apply_theme(THEME_CONSOLE_BLADE);
    network_location_enabled = saved_location == 1;
    refresh_device_display();
  }
  fclose(f);
}

#endif /* KP_APP_SETTINGS_H */
