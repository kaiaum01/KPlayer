/* Isolated YouTube Music / external addon launcher for R36S.
 * Keeping this module separate from kplayer.c keeps the core clean while the
 * web/API client implements Google OAuth 2.0 Device Flow (QR Code) and the
 * YouTube Music queue player. */
#ifndef KPLAYER_YOUTUBE_MUSIC_H
#define KPLAYER_YOUTUBE_MUSIC_H

static void __attribute__((unused)) open_youtube_addon(void) {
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
  notify(tr("Instale o PilasTube na pasta ports."));
}

#endif /* KPLAYER_YOUTUBE_MUSIC_H */
