/* Read-only browsing of local storage; no permission or mount changes. */
static bool locations_view = false;
static bool automatic_view = false;
static int location_selected = 0;
static char location_root[PATH_MAX], folder_error[160];
#ifdef _WIN32
#define LOCATION_COUNT 4
static const char *location_names[]={"Músicas","Vídeos","Downloads","Mídias portáteis"};
static const char *location_paths[]={win_music,win_videos,win_downloads,win_portable};
typedef struct {const char *path;int kind;} AutoMediaRoot;
static AutoMediaRoot automatic_roots[]={{win_music,1},{win_videos,2},{win_portable,0}};
#else
#define LOCATION_COUNT 5
static const char *location_names[] = {"Músicas (SD1)", "Músicas (SD2)",
                                       "Vídeos (SD1)", "Vídeos (SD2)",
                                       "Explorar dispositivo"};
static const char *location_paths[] = {"/roms/bgmusic", "/roms2/bgmusic",
                                       "/roms/videos", "/roms2/videos", "/"};
typedef struct {
  const char *path;
  int kind; /* 1 = audio only, 2 = video only */
} AutoMediaRoot;
static AutoMediaRoot automatic_roots[] = {
    {"/storage/roms/bgmusic", 1},
    {"/storage/roms/music", 1},
    {"/storage/roms/videos", 2},
    {"/storage/roms/mplayer", 2},
    {"/roms/bgmusic", 1},
    {"/roms/music", 1},
    {"/roms2/bgmusic", 1},
    {"/roms/videos", 2},
    {"/roms/mplayer", 2},
    {"/roms2/videos", 2},
};
#endif
static bool location_available[LOCATION_COUNT];
static void scan(void);
static void refresh_locations(void) {
#ifndef _WIN32
  bool p0_default = !strcmp(location_paths[0], "/roms/bgmusic") ||
                    !strcmp(location_paths[0], "/storage/roms/bgmusic") ||
                    !strcmp(location_paths[0], "/storage/roms/music");
  bool p2_default = !strcmp(location_paths[2], "/roms/videos") ||
                    !strcmp(location_paths[2], "/storage/roms/videos") ||
                    !strcmp(location_paths[2], "/storage/roms/mplayer");
  if (is_archr_system ||
      (access("/roms/bgmusic", F_OK) != 0 && access("/storage/roms", F_OK) == 0)) {
    if (p0_default) {
      if (access("/storage/roms/bgmusic", F_OK) == 0)
        location_paths[0] = "/storage/roms/bgmusic";
      else if (access("/storage/roms/music", F_OK) == 0)
        location_paths[0] = "/storage/roms/music";
      else if (is_archr_system)
        location_paths[0] = "/storage/roms/bgmusic";
    }
    if (p2_default) {
      if (access("/storage/roms/videos", F_OK) == 0)
        location_paths[2] = "/storage/roms/videos";
      else if (access("/storage/roms/mplayer", F_OK) == 0)
        location_paths[2] = "/storage/roms/mplayer";
      else if (is_archr_system)
        location_paths[2] = "/storage/roms/videos";
    }
  } else {
    if (p0_default) location_paths[0] = "/roms/bgmusic";
    if (p2_default) location_paths[2] = "/roms/videos";
  }
#endif
  for (int i = 0; i < LOCATION_COUNT; i++) {
    DIR *d = opendir(location_paths[i]);
    location_available[i] = d != NULL;
    if (d)
      closedir(d);
  }
}
static void show_locations(void) {
  clear_items();
  automatic_view = false;
  locations_view = true;
  folder_error[0] = 0;
  selected = offset = 0;
  refresh_locations();
  mode = 0;
}
static void folder_failure(int error) {
  const char *message = error == EACCES || error == EPERM
                            ? tr("Sem permissão de leitura nesta pasta")
                        : error == ENOENT || error == ENODEV
                            ? tr("Pasta ausente ou cartão não montado")
                            : tr("Não foi possível abrir a pasta");
  notify(message);
}
static bool enter_folder(const char *path) {
  char resolved[PATH_MAX];
  if (!realpath(path, resolved)) {
    folder_failure(errno);
    return false;
  }
  DIR *d = opendir(resolved);
  if (!d) {
    folder_failure(errno);
    return false;
  }
  closedir(d);
  snprintf(folder, sizeof(folder), "%s", resolved);
  locations_view = false;
  automatic_view = false;
  scan();
  return true;
}
static void open_location(void) {
  if (enter_folder(location_paths[location_selected]))
    snprintf(location_root, sizeof(location_root), "%s", folder);
  else
    refresh_locations();
}
