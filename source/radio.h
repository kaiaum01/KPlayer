/* Radio Browser client and controller-friendly online radio screen.
 * Catalog requests run outside the SDL thread; libVLC plays station streams. */
#define RADIO_MAX_STATIONS 40
static void toggle_pause(void);
typedef struct {
  char uuid[48];
  char name[128];
  char url[1024];
  char tags[128];
  char country[48];
  char codec[24];
  char favicon[1024];
  int bitrate;
  bool is_iptv;
  bool is_news_video;
} RadioStation;

static RadioStation radio_stations[RADIO_MAX_STATIONS];
static pthread_mutex_t radio_mutex = PTHREAD_MUTEX_INITIALIZER;
static int radio_count = 0, radio_selected = 0, radio_filter = 0;
static bool radio_loading = false;
static char radio_error[128];
static char radio_search_query[64] = "";
static bool radio_search_kb = false;
static int radio_skb_row = 1, radio_skb_col = 0;
static const char *radio_filter_names[] = {"Brasil", "Mais ouvidas", "Pop",
                                           "Rock", "Notícias", "Rádio do Usuário", "Favoritas"};

static const char *radio_skb_rows[5][10] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", "-"},
    {"z", "x", "c", "v", "b", "n", "m", " ", NULL, NULL},
    {"BUSCAR", "APAGAR", "LIMPAR", "VOLTAR", NULL, NULL, NULL, NULL, NULL, NULL},
};

static int radio_skb_row_len(int row) {
  if (row < 0 || row >= 5) return 0;
  int n = 0;
  while (n < 10 && radio_skb_rows[row][n]) n++;
  return n;
}

static bool radio_station_matches(const RadioStation *st) {
  if (!radio_search_query[0]) return true;
  if (!st) return false;
  return str_contains_ci(st->name, radio_search_query) ||
         str_contains_ci(st->tags, radio_search_query) ||
         str_contains_ci(st->country, radio_search_query);
}

static int radio_filtered_count_locked(void) {
  if (!radio_search_query[0]) return radio_count;
  int n = 0;
  for (int i = 0; i < radio_count; i++) {
    if (radio_station_matches(&radio_stations[i])) n++;
  }
  return n;
}

static int radio_filtered_index_locked(int vis_pos) {
  if (!radio_search_query[0]) return (vis_pos >= 0 && vis_pos < radio_count) ? vis_pos : -1;
  int cur = 0;
  for (int i = 0; i < radio_count; i++) {
    if (radio_station_matches(&radio_stations[i])) {
      if (cur == vis_pos) return i;
      cur++;
    }
  }
  return -1;
}

/* The favorites file is independent of user-created playlists. */
static int radio_load_favorites(RadioStation *out, int max) {
  FILE *f = fopen("radio-favorites.tsv", "r");
  if (!f) return 0;
  char line[1600];
  int count = 0;
  while (count < max && fgets(line, sizeof(line), f)) {
    if (!strchr(line, '\n') && !feof(f)) {
      int c; while ((c = fgetc(f)) != '\n' && c != EOF) {}
      continue;
    }
    line[strcspn(line, "\r\n")] = 0;
    char *tab = strchr(line, '\t');
    if (!tab) continue;
    *tab++ = 0;
    size_t name_len = strlen(line), url_len = strlen(tab);
    if (!line[0] || strchr(tab, '\t') || name_len >= sizeof(out[0].name) ||
        url_len >= sizeof(out[0].url) ||
        (strncmp(tab, "http://", 7) && strncmp(tab, "https://", 8))) continue;
    memset(&out[count], 0, sizeof(out[count]));
    memcpy(out[count].name, line, name_len + 1);
    memcpy(out[count].url, tab, url_len + 1);
    snprintf(out[count].codec, sizeof(out[count].codec), "STREAM");
    count++;
  }
  fclose(f);
  return count;
}

static bool radio_toggle_favorite(const RadioStation *station) {
  if (!station || !station->name[0] || !station->url[0] ||
      strpbrk(station->url, "\r\n\t")) return false;
  RadioStation list[RADIO_MAX_STATIONS];
  int count = radio_load_favorites(list, RADIO_MAX_STATIONS), index = -1;
  for (int i = 0; i < count; i++) if (!strcmp(list[i].url, station->url)) { index = i; break; }
  if (index >= 0) {
    memmove(&list[index], &list[index + 1], (size_t)(count - index - 1) * sizeof(list[0]));
    count--;
  } else {
    if (count >= RADIO_MAX_STATIONS) return false;
    list[count++] = *station;
  }
  FILE *f = fopen("radio-favorites.tmp", "w");
  if (!f) return false;
  bool ok = true;
  for (int i = 0; i < count; i++) {
    char name[sizeof(list[i].name)];
    snprintf(name, sizeof(name), "%s", list[i].name);
    for (char *s = name; *s; s++) if (*s == '\t' || *s == '\r' || *s == '\n') *s = ' ';
    if (fprintf(f, "%s\t%s\n", name, list[i].url) < 0) ok = false;
  }
  if (fclose(f)) ok = false;
  if (ok && rename("radio-favorites.tmp", "radio-favorites.tsv") == 0) return true;
  return false;
}

/* The optional curl executable downloads one logo at a time off the UI thread.
 * SDL texture creation and destruction remain on the rendering thread. */
extern char **environ;
static pthread_mutex_t radio_art_mutex = PTHREAD_MUTEX_INITIALIZER;
static bool radio_art_busy;
static char radio_art_requested[1024], radio_art_result_url[1024];
static unsigned char *radio_art_bytes;
static size_t radio_art_size;
static SDL_Texture *radio_art_texture;
static SDL_Color radio_tint;
static SDL_Rect radio_src;
static char radio_art_display_url[1024];

static void *radio_art_worker(void *argument) {
  char *url = argument;
  char path[] = "/tmp/kplayer-radio-art-XXXXXX";
  int fd = mkstemp(path);
  unsigned char *bytes = NULL;
  size_t size = 0;
  if (fd >= 0) {
    close(fd);
    char *args[] = {"curl", "--silent", "--fail", "--location",
                    "--max-time", "10", "--connect-timeout", "4",
                    "--max-redirs", "3", "--max-filesize", "2097152",
                    "--proto", "=http,https", "--proto-redir", "=http,https",
                    "--output", path, "--", url, NULL};
    pid_t child;
    if (posix_spawnp(&child, "curl", NULL, NULL, args, environ) == 0) {
      int status = 0;
      pid_t result;
      do { result = waitpid(child, &status, 0); } while (result < 0 && errno == EINTR);
      struct stat st;
      if (result == child && WIFEXITED(status) && WEXITSTATUS(status) == 0 &&
          stat(path, &st) == 0 && st.st_size > 0 && st.st_size <= 2097152) {
        FILE *file = fopen(path, "rb");
        if (file) {
          bytes = malloc((size_t)st.st_size);
          if (bytes) {
            size = fread(bytes, 1, (size_t)st.st_size, file);
            if (size != (size_t)st.st_size) { free(bytes); bytes = NULL; size = 0; }
          }
          fclose(file);
        }
      }
    }
    unlink(path);
  }
  pthread_mutex_lock(&radio_art_mutex);
  free(radio_art_bytes);
  radio_art_bytes = bytes;
  radio_art_size = size;
  snprintf(radio_art_result_url, sizeof(radio_art_result_url), "%s", url);
  radio_art_busy = false;
  pthread_mutex_unlock(&radio_art_mutex);
  free(url);
  return NULL;
}

static void radio_update_art(const char *raw_url) {
  const char *url = raw_url ? raw_url : "";
  pthread_mutex_lock(&radio_art_mutex);
  if (radio_art_result_url[0]) {
    if (!strcmp(radio_art_result_url, url) && radio_art_bytes && radio_art_size) {
      int w = 0, h = 0, n = 0;
      if (stbi_info_from_memory(radio_art_bytes, (int)radio_art_size, &w, &h, &n) &&
          w > 0 && h > 0 && w <= 2048 && h <= 2048) {
        unsigned char *pixels = stbi_load_from_memory(radio_art_bytes,
            (int)radio_art_size, &w, &h, &n, 4);
        if (pixels) {
          SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                                    SDL_TEXTUREACCESS_STATIC, w, h);
          if (texture) {
            SDL_UpdateTexture(texture, NULL, pixels, w * 4);
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
            if (radio_art_texture) SDL_DestroyTexture(radio_art_texture);
            radio_tint = artwork_color(pixels, w, h);
            radio_src = (SDL_Rect){0, 0, w, h};
            radio_art_texture = texture;
            size_t ulen = strlen(url);
            if (ulen >= sizeof(radio_art_display_url)) ulen = sizeof(radio_art_display_url) - 1;
            memcpy(radio_art_display_url, url, ulen);
            radio_art_display_url[ulen] = 0;
          }
          stbi_image_free(pixels);
        }
      }
    }
    free(radio_art_bytes); radio_art_bytes = NULL; radio_art_size = 0;
    radio_art_result_url[0] = 0;
  }
  if (strcmp(url, radio_art_display_url)) {
    if (radio_art_texture) SDL_DestroyTexture(radio_art_texture);
    radio_art_texture = NULL; radio_art_display_url[0] = 0;
    radio_tint = (SDL_Color){0, 0, 0, 0};
  }
  if (!radio_art_busy && strcmp(url, radio_art_requested)) {
    size_t ulen = strlen(url);
    if (ulen >= sizeof(radio_art_requested)) ulen = sizeof(radio_art_requested) - 1;
    memcpy(radio_art_requested, url, ulen);
    radio_art_requested[ulen] = 0;
    if (!strncmp(url, "http://", 7) || !strncmp(url, "https://", 8)) {
      char *copy = strdup(url);
      pthread_t worker;
      if (copy) {
        radio_art_busy = true;
        if (pthread_create(&worker, NULL, radio_art_worker, copy) == 0)
          pthread_detach(worker);
        else { radio_art_busy = false; free(copy); }
      }
    }
  }
  pthread_mutex_unlock(&radio_art_mutex);
}

static const char *radio_json_value(const char *json, const char *key) {
  char pattern[64];
  if (snprintf(pattern, sizeof(pattern), "\"%s\"", key) >=
      (int)sizeof(pattern))
    return NULL;
  const char *p = strstr(json, pattern);
  if (!p)
    return NULL;
  p += strlen(pattern);
  while (*p == ' ' || *p == '\t')
    p++;
  if (*p++ != ':')
    return NULL;
  while (*p == ' ' || *p == '\t')
    p++;
  return p;
}

static bool radio_json_string(const char *json, const char *key, char *out,
                              size_t size) {
  const char *p = radio_json_value(json, key);
  if (!p || *p++ != '"' || !size)
    return false;
  size_t used = 0;
  while (*p && *p != '"') {
    unsigned char c = (unsigned char)*p++;
    if (c == '\\' && *p) {
      c = (unsigned char)*p++;
      if (c == 'n' || c == 'r' || c == 't')
        c = ' ';
      else if (c == 'u') {
        /* Preserve layout for rare escaped code points. Literal UTF-8 passes
         * through unchanged, which is what the API normally returns. */
        for (int i = 0; i < 4 && *p; i++, p++)
          ;
        c = '?';
      }
    }
    if (used + 1 < size)
      out[used++] = (char)c;
  }
  out[used] = 0;
  return *p == '"';
}

static int radio_json_number(const char *json, const char *key) {
  const char *p = radio_json_value(json, key);
  return p ? atoi(p) : 0;
}

static int radio_parse_stations(const char *json, RadioStation *stations,
                                int capacity) {
  int count = 0;
  const char *p = json;
  while (count < capacity && (p = strchr(p, '{')) != NULL) {
    const char *start = p++;
    bool quoted = false, escaped = false;
    int depth = 1;
    while (*p && depth) {
      if (escaped)
        escaped = false;
      else if (*p == '\\' && quoted)
        escaped = true;
      else if (*p == '"')
        quoted = !quoted;
      else if (!quoted && *p == '{')
        depth++;
      else if (!quoted && *p == '}')
        depth--;
      p++;
    }
    size_t length = (size_t)(p - start);
    if (depth || length >= 32768)
      break;
    char *object = malloc(length + 1);
    if (!object)
      break;
    memcpy(object, start, length);
    object[length] = 0;
    RadioStation station = {0};
    radio_json_string(object, "stationuuid", station.uuid,
                      sizeof(station.uuid));
    radio_json_string(object, "name", station.name, sizeof(station.name));
    if (!radio_json_string(object, "url_resolved", station.url,
                           sizeof(station.url)) ||
        !station.url[0])
      radio_json_string(object, "url", station.url, sizeof(station.url));
    radio_json_string(object, "tags", station.tags, sizeof(station.tags));
    radio_json_string(object, "country", station.country,
                      sizeof(station.country));
    radio_json_string(object, "codec", station.codec, sizeof(station.codec));
    radio_json_string(object, "favicon", station.favicon, sizeof(station.favicon));
    station.bitrate = radio_json_number(object, "bitrate");
    free(object);
    if (station.name[0] && station.url[0])
      stations[count++] = station;
  }
  return count;
}

static bool radio_http_get(const char *path, char **body_out) {
  const char *hosts[] = {"all.api.radio-browser.info",
                         "de1.api.radio-browser.info",
                         "de2.api.radio-browser.info",
                         "at1.api.radio-browser.info"};
  *body_out = NULL;
  for (size_t host_i = 0; host_i < sizeof(hosts) / sizeof(hosts[0]); host_i++) {
    struct addrinfo hints = {0}, *addresses = NULL;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(hosts[host_i], "80", &hints, &addresses))
      continue;
    int fd = -1;
    for (struct addrinfo *it = addresses; it; it = it->ai_next) {
      fd = socket(it->ai_family, it->ai_socktype, it->ai_protocol);
      if (fd < 0)
        continue;
      struct timeval timeout = {.tv_sec = 7, .tv_usec = 0};
      setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
      setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
      if (!connect(fd, it->ai_addr, it->ai_addrlen))
        break;
      close(fd);
      fd = -1;
    }
    freeaddrinfo(addresses);
    if (fd < 0)
      continue;
    char request[1024];
    int request_size = snprintf(
        request, sizeof(request),
        "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: KPlayer/" KPLAYER_VERSION " "
        "(PortMaster; R36S)\r\nAccept: application/json\r\nConnection: close\r\n\r\n",
        path, hosts[host_i]);
    if (request_size <= 0 || request_size >= (int)sizeof(request)) {
      close(fd);
      continue;
    }
    size_t sent = 0;
    while (sent < (size_t)request_size) {
      ssize_t n = send(fd, request + sent, (size_t)request_size - sent,
                       MSG_NOSIGNAL);
      if (n <= 0)
        break;
      sent += (size_t)n;
    }
    size_t capacity = 65536, used = 0;
    char *response = malloc(capacity);
    if (!response) {
      close(fd);
      return false;
    }
    while (sent == (size_t)request_size && used + 1 < 524288) {
      if (used + 8192 + 1 > capacity) {
        size_t next = capacity * 2;
        char *grown = realloc(response, next);
        if (!grown)
          break;
        response = grown;
        capacity = next;
      }
      ssize_t n = recv(fd, response + used, capacity - used - 1, 0);
      if (n <= 0)
        break;
      used += (size_t)n;
    }
    close(fd);
    response[used] = 0;
    bool ok = (!strncmp(response, "HTTP/1.0 200", 12) ||
               !strncmp(response, "HTTP/1.1 200", 12));
    char *body = ok ? strstr(response, "\r\n\r\n") : NULL;
    if (body) {
      body += 4;
      char *copy = strdup(body);
      free(response);
      if (copy) {
        *body_out = copy;
        return true;
      }
      return false;
    }
    free(response);
  }
  return false;
}

/* One entry is created for each HTTP(S) address in a supported playlist.
 * Files are capped to avoid blocking on huge or non-regular inputs. */
static int radio_read_user_folder(const char *folder_path, RadioStation *out,
                                  int capacity) {
  mkdir(folder_path, 0755);
  DIR *dir = opendir(folder_path);
  if (!dir) return 0;
  int count = 0;
  struct dirent *entry;
  while (count < capacity && (entry = readdir(dir))) {
    const char *ext = strrchr(entry->d_name, '.');
    if (!ext || (strcasecmp(ext, ".pls") && strcasecmp(ext, ".asx") &&
                 strcasecmp(ext, ".m3u") && strcasecmp(ext, ".m3u8"))) continue;
    char path[PATH_MAX];
    if (snprintf(path, sizeof(path), "%s/%s", folder_path, entry->d_name) >= (int)sizeof(path)) continue;
    struct stat st;
    if (lstat(path, &st) || !S_ISREG(st.st_mode) || st.st_size > 65536 || st.st_size <= 0) continue;
    FILE *f = fopen(path, "rb");
    if (!f) continue;
    char line[4096];
    int number = 0;
    while (count < capacity && fgets(line, sizeof(line), f)) {
      char *start = line;
      while (*start && isspace((unsigned char)*start)) start++;
      if (*start == '#' || *start == ';') continue;
      char *http = strstr(start, "http://");
      char *https = strstr(start, "https://");
      if (!http || (https && https < http)) http = https;
      if (!http) continue;
      RadioStation station = {0};
      size_t n = 0;
      while (http[n] && !isspace((unsigned char)http[n]) && http[n] != '\"' &&
             http[n] != '\'' && http[n] != '<' && n + 1 < sizeof(station.url)) {
        station.url[n] = http[n]; n++;
      }
      if (n == 0 || (http[n] && !isspace((unsigned char)http[n]) &&
                     http[n] != '\"' && http[n] != '\'' && http[n] != '<')) continue;
      station.url[n] = 0;
      /* XML escaping is common in ASX query strings. */
      char *amp;
      while ((amp = strstr(station.url, "&amp;"))) memmove(amp + 1, amp + 5, strlen(amp + 5) + 1);
      int name_len = (int)(ext - entry->d_name);
      if (name_len > 100) name_len = 100;
      number++;
      if (number == 1) snprintf(station.name, sizeof(station.name), "%.*s", name_len, entry->d_name);
      else snprintf(station.name, sizeof(station.name), "%.*s (%d)", name_len, entry->d_name, number);
      snprintf(station.tags, sizeof(station.tags), "Rádio do Usuário");
      snprintf(station.codec, sizeof(station.codec), "STREAM");
      out[count++] = station;
    }
    fclose(f);
  }
  closedir(dir);
  return count;
}

static const char *radio_path_for_filter(int filter) {
  static char region_path[128];
  if (filter <= 0) {
    snprintf(region_path, sizeof(region_path),
             "/json/stations/bycountrycodeexact/%s?hidebroken=true&order=clickcount&reverse=true&limit=40",
             language_region_country_code());
    return region_path;
  }
  static const char *paths[] = {
      "/json/stations/bycountrycodeexact/BR?hidebroken=true&order=clickcount&reverse=true&limit=40",
      "/json/stations/topclick/40?hidebroken=true",
      "/json/stations/bytagexact/pop?hidebroken=true&order=clickcount&reverse=true&limit=40",
      "/json/stations/bytagexact/rock?hidebroken=true&order=clickcount&reverse=true&limit=40",
      "/json/stations/bytagexact/news?hidebroken=true&order=clickcount&reverse=true&limit=40"};
  return paths[filter < 5 ? filter : 0];
}

static void radio_save_cache(const RadioStation *stations, int count) {
  if (!stations || count <= 0) return;
  FILE *f = fopen("radio-cache.tmp", "w");
  if (!f) return;
  bool ok = true;
  for (int i = 0; i < count; i++) {
    if (!stations[i].name[0] || !stations[i].url[0]) continue;
    if (strncmp(stations[i].url, "http://", 7) && strncmp(stations[i].url, "https://", 8)) continue;
    char name[sizeof(stations[i].name)];
    char tag[32];
    snprintf(name, sizeof(name), "%.127s", stations[i].name);
    snprintf(tag, sizeof(tag), "%.23s", stations[i].country[0] ? stations[i].country : "BR");
    for (char *s = name; *s; s++) if (*s == '\t' || *s == '\r' || *s == '\n') *s = ' ';
    for (char *s = tag; *s; s++) if (*s == '\t' || *s == '\r' || *s == '\n') *s = ' ';
    if (fprintf(f, "%s\t%s\t%s\n", name, stations[i].url, tag) < 0) ok = false;
  }
  if (fclose(f)) ok = false;
  if (ok) (void)rename("radio-cache.tmp", "radio-cache.tsv");
  else (void)unlink("radio-cache.tmp");
}

static void *radio_catalog_worker(void *argument) {
  int filter = *(int *)argument;
  free(argument);
  for (;;) {
  char *body = NULL;
  RadioStation found[RADIO_MAX_STATIONS];
  int count = 0;
  if (filter == 6) {
    count = radio_load_favorites(found, RADIO_MAX_STATIONS);
  } else if (filter == 5) {
    count = radio_read_user_folder("radios_usuario", found, RADIO_MAX_STATIONS);
  } else if (radio_http_get(radio_path_for_filter(filter), &body)) {
    count = radio_parse_stations(body, found, RADIO_MAX_STATIONS);
    free(body);
    if (count > 0) radio_save_cache(found, count);
  }
  pthread_mutex_lock(&radio_mutex);
  if (filter == radio_filter) {
    radio_count = count;
    radio_selected = 0;
    if (count)
      memcpy(radio_stations, found, (size_t)count * sizeof(*found));
    snprintf(radio_error, sizeof(radio_error), "%s",
             count ? "" : filter == 6 ? "Nenhuma rádio favorita" : filter == 5 ? "Nenhuma rádio do usuário" : "Sem conexão ou nenhuma estação encontrada");
    radio_loading = false;
    pthread_mutex_unlock(&radio_mutex);
    return NULL;
  }
  /* A categoria mudou enquanto a consulta estava em andamento. Não deixe
   * radio_loading preso nem apresente os resultados da categoria antiga. */
  filter = radio_filter;
  pthread_mutex_unlock(&radio_mutex);
  }
  return NULL;
}

static void radio_refresh(void) {
  pthread_mutex_lock(&radio_mutex);
  if (radio_loading) {
    pthread_mutex_unlock(&radio_mutex);
    return;
  }
  radio_loading = true;
  radio_error[0] = 0;
  int *filter = malloc(sizeof(*filter));
  if (filter)
    *filter = radio_filter;
  pthread_mutex_unlock(&radio_mutex);
  if (!filter) {
    pthread_mutex_lock(&radio_mutex);
    radio_loading = false;
    pthread_mutex_unlock(&radio_mutex);
    return;
  }
  pthread_t worker;
  if (!pthread_create(&worker, NULL, radio_catalog_worker, filter))
    pthread_detach(worker);
  else {
    free(filter);
    pthread_mutex_lock(&radio_mutex);
    radio_loading = false;
    snprintf(radio_error, sizeof(radio_error), "Falha ao iniciar a consulta");
    pthread_mutex_unlock(&radio_mutex);
  }
}

static void radio_open(void) {
  mode = 7;
  mkdir("radios_usuario", 0755);
  if (!radio_count)
    radio_refresh();
}

static void *radio_click_worker(void *argument) {
  char *uuid = argument, path[96], *body = NULL;
  snprintf(path, sizeof(path), "/json/url/%.47s", uuid);
  radio_http_get(path, &body);
  free(body);
  free(uuid);
  return NULL;
}

static void radio_register_click(const char *uuid) {
  if (!uuid || !uuid[0])
    return;
  char *copy = strdup(uuid);
  if (!copy)
    return;
  pthread_t worker;
  if (!pthread_create(&worker, NULL, radio_click_worker, copy))
    pthread_detach(worker);
  else
    free(copy);
}

static pthread_mutex_t radio_play_mutex = PTHREAD_MUTEX_INITIALIZER;
static bool radio_play_busy, radio_play_finished, radio_play_success;
static bool radio_play_queued;
static RadioStation radio_play_target, radio_play_result, radio_play_next;
static RadioStation radio_current_station;
static bool radio_retry_waiting;
static int radio_retry_count;
static uint32_t radio_retry_at, radio_nowplaying_next, radio_stable_since;
static char radio_nowplaying[256];
static bool radio_play_is_busy(void);
static void radio_cancel_retries(void) {
  radio_retry_waiting = false;
  radio_retry_count = 0;
  radio_stable_since = 0;
}

static void radio_schedule_retry(void) {
  radio_stable_since = 0;
  if (!radio_current_station.url[0] || radio_retry_count >= 3) {
    radio_retry_waiting = false;
    notify(tr("Rádio indisponível"));
    return;
  }
  radio_retry_waiting = true;
  radio_retry_at = SDL_GetTicks() + (uint32_t)(3000u << radio_retry_count);
  radio_retry_count++;
  notify(tr("Tentando reconectar rádio..."));
}
static void radio_note_playing(void) {
  uint32_t now = SDL_GetTicks();
  if (!radio_retry_count) return;
  if (!radio_stable_since) radio_stable_since = now ? now : 1;
  else if ((uint32_t)(now - radio_stable_since) >= 30000u) {
    radio_retry_count = 0;
    radio_stable_since = 0;
  }
}

static void radio_update_nowplaying(void) {
  if (!active || !player || !playing_radio || radio_play_is_busy() ||
      (int32_t)(SDL_GetTicks() - radio_nowplaying_next) < 0) return;
  radio_nowplaying_next = SDL_GetTicks() + 5000;
  libvlc_media_t *media = libvlc_media_player_get_media(player);
  if (!media) return;
  char *value = libvlc_media_get_meta(media, libvlc_meta_NowPlaying);
  snprintf(radio_nowplaying, sizeof(radio_nowplaying), "%s", value ? value : "");
  if (value) libvlc_free(value);
  libvlc_media_release(media);
}

static bool radio_play_is_busy(void) {
  pthread_mutex_lock(&radio_play_mutex);
  bool busy = radio_play_busy || radio_play_finished || radio_play_queued;
  pthread_mutex_unlock(&radio_play_mutex);
  return busy;
}

static void *radio_play_worker(void *unused) {
  (void)unused;
  pthread_mutex_lock(&radio_play_mutex);
  RadioStation station = radio_play_target;
  pthread_mutex_unlock(&radio_play_mutex);
  libvlc_media_t *media = (engine && player) ? libvlc_media_new_location(engine, station.url) : NULL;
  bool success = false;
  if (media) {
    if (p_libvlc_media_add_option) {
      const char *adult_ref = NULL;
      if (strstr(station.url, ".phncdn.com/") || strstr(station.url, ".pornhub.com/")) {
        adult_ref = ":http-referrer=https://www.pornhub.com/";
      } else if (strstr(station.url, ".xvideos-cdn.com/") ||
                 strstr(station.url, ".xvideos.com/") ||
                 strstr(station.url, ".xnxx-cdn.com/")) {
        adult_ref = ":http-referrer=https://www.xvideos.com/";
      }
      if (adult_ref) {
        p_libvlc_media_add_option(media, adult_ref);
        p_libvlc_media_add_option(
            media,
            ":http-user-agent=Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
            "AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36");
        p_libvlc_media_add_option(media, ":network-caching=2500");
      }
    }
    libvlc_media_player_stop(player);
    libvlc_media_player_set_media(player, media);
    libvlc_media_release(media);
    success = libvlc_media_player_play(player) == 0;
  }
  pthread_mutex_lock(&radio_play_mutex);
  radio_play_result = station;
  radio_play_success = success;
  radio_play_busy = false;
  radio_play_finished = true;
  pthread_mutex_unlock(&radio_play_mutex);
  return NULL;
}

/* Called only on the SDL thread. The worker exclusively owns the player
 * while busy; the event loop skips player APIs until it has finished. */
static void radio_start_async(RadioStation station) {
  if (!engine || !player) {
    notify(tr("Motor de mídia indisponível neste sistema"));
    return;
  }
  crossfade_cancel();
  radio_record_stop();
  playing_podcast = false;
  yd_close();
  yt_stop_relay();
  playing_youtube = false;
  playing_youtube_video = false;
  sfx_release_device();
  active = false;
  playing_radio = false;
  playing_iptv = false;
  playing_news_video = false;
  paused = false;
  pthread_mutex_lock(&video.mutex);
  video.ready = false;
  pthread_mutex_unlock(&video.mutex);
  if (video_texture) { SDL_DestroyTexture(video_texture); video_texture = NULL; }
  texture_w = texture_h = 0;
  pthread_mutex_lock(&radio_play_mutex);
  radio_play_target = station;
  radio_play_busy = true;
  pthread_mutex_unlock(&radio_play_mutex);
  pthread_t worker;
  if (pthread_create(&worker, NULL, radio_play_worker, NULL) == 0)
    pthread_detach(worker);
  else {
    pthread_mutex_lock(&radio_play_mutex);
    radio_play_busy = false;
    radio_play_finished = true;
    radio_play_success = false;
    radio_play_result = station;
    pthread_mutex_unlock(&radio_play_mutex);
  }
}

static void radio_poll_play(void) {
  pthread_mutex_lock(&radio_play_mutex);
  if (!radio_play_finished) { pthread_mutex_unlock(&radio_play_mutex); return; }
  RadioStation station = radio_play_result;
  bool success = radio_play_success;
  bool queued = radio_play_queued;
  RadioStation next = radio_play_next;
  radio_play_finished = false;
  radio_play_queued = false;
  pthread_mutex_unlock(&radio_play_mutex);
  if (queued) { radio_start_async(next); return; }
  if (!success) {
    if (station.is_news_video) { notify(tr("Não foi possível abrir o vídeo da notícia")); mode = 15; }
    else if (station.is_iptv) { notify(tr("Não foi possível abrir o canal")); mode = 8; }
    else { radio_current_station = station; radio_schedule_retry(); }
    return;
  }
  bool is_video_stream = station.is_iptv || station.is_news_video;
  radio_current_station = station;
  radio_nowplaying[0] = 0;
  radio_nowplaying_next = 0;
  snprintf(current_path, sizeof(current_path), "%s", station.url);
  snprintf(media_name, sizeof(media_name), "%s", station.name);
  snprintf(title, sizeof(title), "%s", station.name);
  snprintf(artist, sizeof(artist), "%s", station.tags[0] ? station.tags : station.country);
  snprintf(album, sizeof(album), "%s", station.is_news_video ? tr("Notícias") : tr("Rádio Online"));
  snprintf(media_format, sizeof(media_format), "%.15s", station.codec[0] ? station.codec : (station.is_news_video ? "VIDEO" : "STREAM"));
  media_size_known = false; media_size_bytes = 0;
  media_sample_rate = media_channels = 0;
  media_bitrate_kbps = station.bitrate > 0 ? (unsigned)station.bitrate : 0;
  lyric_count = plain_count = 0;
  active = true;
  playing_audio = playing_radio = !is_video_stream;
  playing_iptv = station.is_iptv;
  playing_news_video = station.is_news_video;
  if (is_video_stream) { mode = 1; show_osd = true; osd_until = SDL_GetTicks() + 3000; }
  paused = false;
  if (!is_video_stream) radio_register_click(station.uuid);
}

static void radio_play_selected(void) {
  RadioStation station;
  pthread_mutex_lock(&radio_mutex);
  int vis_n = radio_filtered_count_locked();
  int real_i = radio_filtered_index_locked(radio_selected);
  if (!vis_n || real_i < 0) {
    pthread_mutex_unlock(&radio_mutex);
    return;
  }
  station = radio_stations[real_i];
  pthread_mutex_unlock(&radio_mutex);
  radio_cancel_retries();
  pthread_mutex_lock(&radio_play_mutex);
  if (radio_play_busy || radio_play_finished) {
    radio_play_next = station;
    radio_play_queued = true;
    pthread_mutex_unlock(&radio_play_mutex);
    return;
  }
  pthread_mutex_unlock(&radio_play_mutex);
  if (playing_radio && !strcmp(current_path, station.url)) {
    toggle_pause();
    return;
  }
  radio_start_async(station);
  mode = 7;
}

static void radio_retry_tick(void) {
  if (radio_retry_waiting && !radio_play_is_busy() &&
      (int32_t)(SDL_GetTicks() - radio_retry_at) >= 0) {
    radio_retry_waiting = false;
    radio_start_async(radio_current_station);
  }
}

static void draw_radio_search_kb(void) {
  backdrop();
  draw_header(tr("PESQUISAR RÁDIO"));
  label("Pesquisar estações de rádio", 24, 42, 22, textc, 420);
  label("Digite o nome, gênero ou país da estação e selecione BUSCAR", 24, 70, 12, muted, 580);
  card(24, 94, 592, 42, 10, true, elevated);
  char shown[96];
  snprintf(shown, sizeof(shown), "Busca: %.63s_", radio_search_query);
  label(shown, 38, 105, 16, accent, 560);
  for (int r = 0; r < 5; r++) {
    int cols = radio_skb_row_len(r);
    int y = 152 + r * 54;
    if (r == 4) {
      int w = 142;
      for (int c = 0; c < cols; c++) {
        int x = 24 + c * 150;
        bool focus = (r == radio_skb_row && c == radio_skb_col);
        card(x, y, w, 42, 10, focus, panel);
        centered(radio_skb_rows[r][c], x + 4, y + 12, w - 8, 14, focus ? accent : textc);
      }
    } else {
      int w = 55;
      for (int c = 0; c < cols; c++) {
        int x = 24 + c * 59;
        bool focus = (r == radio_skb_row && c == radio_skb_col);
        card(x, y, w, 42, 9, focus, panel);
        const char *lbl = !strcmp(radio_skb_rows[r][c], " ") ? "ESP" : radio_skb_rows[r][c];
        centered(lbl, x + 2, y + 11, w - 4, strlen(lbl) > 2 ? 12 : 16, focus ? accent : textc);
      }
    }
  }
  const FooterHint hints[] = {{"DIR", "Mover"}, {"B", "Digitar"}, {"X", "Apagar"}, {"START", "Buscar"}, {"A", "Voltar"}};
  footer_hints(hints, 5);
}

static void draw_radio(void) {
  if (radio_search_kb) {
    draw_radio_search_kb();
    return;
  }
  pthread_mutex_lock(&radio_mutex);
  bool loading = radio_loading;
  int count = radio_filtered_count_locked();
  if (count > 0 && radio_selected >= count) radio_selected = count - 1;
  if (radio_selected < 0) radio_selected = 0;
  int selected_station = radio_selected;
  char error[128];
  snprintf(error, sizeof(error), "%s", radio_error);
  int rows = SDL_min(16,6+(ui.height-H)/58);
  RadioStation visible[16];
  int offset_station = SDL_max(0,SDL_min(selected_station-rows+2,count-rows));
  int visible_count = 0;
  for (int i = offset_station; i < count && visible_count < rows; i++) {
    int ri = radio_filtered_index_locked(i);
    if (ri >= 0) visible[visible_count++] = radio_stations[ri];
  }
  RadioStation featured = {0};
  if (count) {
    int rsel = radio_filtered_index_locked(selected_station);
    if (rsel >= 0) featured = radio_stations[rsel];
    if (playing_radio)
      for (int i = 0; i < radio_count; i++)
        if (!strcmp(current_path, radio_stations[i].url)) {
          featured = radio_stations[i];
          break;
        }
  }
  pthread_mutex_unlock(&radio_mutex);

  int extra=ui.width-W, shift=ui.height-H;
  int player_x = 400+extra;
  int list_x = 16;
  int center_x = player_x + 112;
  radio_update_art(featured.favicon);
  player_backdrop(radio_art_texture, radio_tint);
  ui_expand();
  draw_header(tr("RÁDIO ONLINE"));
  panel_card(player_x, 42, 224, 426+shift, 16);
  bool on_air = playing_radio && active && !paused;
  pulse(center_x, 128, 62, on_air);
  vinyl(center_x, 128, 62, on_air);
  if (radio_art_texture) {
    fill_circle(center_x, 128, 32, mix(elevated, textc, 0.20f));
    ring(center_x, 128, 33, 31, alpha(accent, on_air ? 210 : 120));
    fill_circle(center_x, 128, 29, textc);
    SDL_Rect logo = {center_x - 20, 108, 40, 40};
    rounded_image(radio_art_texture, radio_src, logo, 7);
  }
  pill(center_x - 54, 199, 108, 22, on_air);
  if (on_air) fill_circle(center_x - 41, 210, 3, accent_fg);
  centered(playing_radio ? tr("AO VIVO") : tr("RÁDIO ONLINE"),
           center_x - (on_air ? 42 : 54), 204, on_air ? 94 : 108, 10, on_air ? accent_fg : muted);
  if (featured.name[0]) {
    centered(featured.name, player_x + 10, 230, 204, 22, textc);
    centered(playing_radio && radio_nowplaying[0] ? radio_nowplaying :
             (featured.tags[0] ? featured.tags : tr("Estação online")), player_x + 10,
             258, 204, 12, muted);
    centered(featured.country[0] ? featured.country : tr("Internet"), player_x + 10, 280,
             204, 12, muted);
    char technical[96];
    snprintf(technical, sizeof(technical), "%.31s  •  %d kbps",
             featured.codec[0] ? featured.codec : "STREAM", featured.bitrate);
    rounded_gradient(player_x + 30, 304, 164, 25, 12, mix(elevated, accent, 0.20f), mix(panel, accent, 0.08f));
    rounded_outline(player_x + 30, 304, 164, 25, 12, alpha(accent, 95));
    top_sheen(player_x + 31, 305, 162, 11, alpha(accent, 130));
    centered(technical, player_x + 34, 310, 156, 12, accent);
    visualizer(player_x + 24, 340, 176, 21+shift, 16, on_air);
  } else
    centered(loading ? tr("Buscando estações...")
                     : tr("Nenhuma estação encontrada"),
             player_x + 10, 256, 204, 14, muted);
  int control_y = 395+shift;
  for (int i = 0; i < 3; i++) {
    int x = player_x + 12 + i * 68;
    bool primary = i == 1;
    glass_btn(x, control_y - 21, 64, 42, 8, primary, false, false);
    transport_icon(x + 32, control_y,
                   i == 0 ? KP_PREV : i == 2 ? KP_NEXT : on_air ? KP_PAUSE : KP_PLAY,
                   primary ? accent_fg : textc);
  }
  rounded_gradient(player_x + 28, 430+shift, 168, 26, 12, mix(elevated, textc, 0.06f), panel);
  rounded_outline(player_x + 28, 430+shift, 168, 26, 12, playing_radio ? alpha(accent, 110) : hairline());
  top_sheen(player_x + 29, 431+shift, 166, 11, alpha(hairline_top(), 110));
  const char *play_status = ab_hint(tr("B  Ouvir estação"));
  if (radio_retry_waiting) play_status = tr("Reconectando...");
  if (radio_play_is_busy()) play_status = tr("Conectando...");
  else if (playing_radio && active && player) {
    libvlc_state_t state = libvlc_media_player_get_state(player);
    play_status = state == libvlc_Playing ? tr("Transmitindo agora") : tr("Conectando...");
  }
  centered(play_status, player_x + 32, 436+shift, 160, 12, playing_radio ? accent : muted);

  panel_card(list_x, 42, 372+extra, 426+shift, 16);
  label(tr(radio_filter == 5 ? "Rádio do Usuário" : radio_filter == 6 ? "Favoritas" : "Estações"), list_x + 12, 52, 18, textc, 180);
  rounded(list_x + 192+extra, 49, 168, 22, 9, radio_search_query[0] ? alpha(accent, 42) : elevated);
  char sbadge[72];
  if (radio_search_query[0]) snprintf(sbadge, sizeof(sbadge), "Busca: %.10s (R1)", radio_search_query);
  else snprintf(sbadge, sizeof(sbadge), tr("L1 • Buscar (%d)"), count);
  centered(sbadge, list_x + 196+extra, 54, 160, 10, radio_search_query[0] ? accent : muted);
  for (int i = 0; i < 7; i++) {
    int tab_width = (343+extra)/7;
    int x = list_x + 12 + i * tab_width;
    pill(x, 80, tab_width-3, 24, i == radio_filter);
    centered(i == 0 ? language_region_radio_label() : tr(radio_filter_names[i]),
             x + 1, 86, tab_width-5, i == 5 ? 7 : 9,
             i == radio_filter ? bg : muted);
  }
  if (loading) {
    centered(tr("Buscando estações..."), list_x + 12, 250, 348, 18, accent);
  } else if (!count) {
    centered(tr(error[0] ? error : "Nenhuma estação encontrada"), list_x + 12,
             226, 348, 15, textc);
    rounded(list_x + 96, 258, 180, 28, 8, accent);
    centered(tr("Y  Tentar novamente"), list_x + 96, 265, 180, 11, accent_fg);
    if (radio_filter == 5)
      centered("ports/kplayer/radios_usuario", list_x + 12, 296, 348, 12, muted);
  } else {
    for (int row = 0; row < visible_count; row++) {
      int actual = offset_station + row, y = 112 + row * 58;
      bool focus = actual == selected_station;
      int list_w = extra+(count>rows ? 340 : 348);
      card(list_x + 12, y, list_w, 52, 10, focus, elevated);
      bool is_cur = playing_radio && !strcmp(current_path, visible[row].url);
      rounded(list_x + 22, y + 14, 22, 22, 11, is_cur ? accent : elevated);
      if (is_cur) {
        transport_icon(list_x + 33, y + 25, on_air ? KP_PAUSE : KP_PLAY, accent_fg);
      } else {
        kp_sprite_tinted(KP_SPR_CATEGORIES, 3, list_x + 25, y + 17, 16, 16, focus ? accent : muted);
      }
      label(visible[row].name, list_x + 52, y + 6, 15, textc, list_w - 148);
      label(visible[row].tags[0] ? visible[row].tags : visible[row].country,
            list_x + 52, y + 29, 11, muted, list_w - 148);
      label(visible[row].codec[0] ? visible[row].codec : "STREAM", list_x + list_w - 78, y + 8,
            11, focus ? accent : muted, 80);
      char bitrate[32];
      snprintf(bitrate, sizeof(bitrate), "%d kbps", visible[row].bitrate);
      label(bitrate, list_x + list_w - 78, y + 29, 11, muted, 80);
    }
    draw_scrollbar(list_x + 357+extra, 114, rows*58-6, offset_station, rows, count);
  }
  const FooterHint hints[] = {
      {"B", "Ouvir"},
      {"X", "Favoritar"},
      {"Y", "Gravar"},
      {"L1", "Buscar"},
      {"L2", "Podcasts"},
      {"A", "Voltar"}};
  footer_hints(hints, 6);
}

static void radio_cycle_filter(int dir) {
  pthread_mutex_lock(&radio_mutex);
  radio_filter = (radio_filter + (dir < 0 ? 6 : 1)) % 7;
  radio_count = radio_selected = 0;
  pthread_mutex_unlock(&radio_mutex);
  radio_refresh();
}

static void radio_toggle_current_favorite(void) {
  pthread_mutex_lock(&radio_mutex);
  int vis_n = radio_filtered_count_locked();
  int real_i = radio_filtered_index_locked(radio_selected);
  RadioStation station = {0};
  if (vis_n > 0 && real_i >= 0) station = radio_stations[real_i];
  pthread_mutex_unlock(&radio_mutex);
  if (!vis_n || !station.url[0]) {
    notify("Selecione uma estação primeiro");
    return;
  }
  if (radio_toggle_favorite(&station)) {
    notify(tr("Favorita atualizada"));
    if (radio_filter == 6) radio_refresh();
  } else {
    notify(tr("Não foi possível salvar. Verifique o cartão."));
  }
}

static void radio_key(SDL_Keycode key, bool repeat) {
  if (radio_search_kb) {
    int rlen = radio_skb_row_len(radio_skb_row);
    if (key == SDLK_UP) {
      radio_skb_row = (radio_skb_row + 4) % 5;
      int nl = radio_skb_row_len(radio_skb_row);
      if (radio_skb_col >= nl) radio_skb_col = nl - 1;
    } else if (key == SDLK_DOWN) {
      radio_skb_row = (radio_skb_row + 1) % 5;
      int nl = radio_skb_row_len(radio_skb_row);
      if (radio_skb_col >= nl) radio_skb_col = nl - 1;
    } else if (key == SDLK_LEFT && rlen > 0) {
      radio_skb_col = (radio_skb_col + rlen - 1) % rlen;
    } else if (key == SDLK_RIGHT && rlen > 0) {
      radio_skb_col = (radio_skb_col + 1) % rlen;
    } else if (key == SDLK_SPACE) {
      size_t len = strlen(radio_search_query);
      if (len > 0) radio_search_query[len - 1] = 0;
    } else if (key == SDLK_BACKSPACE && !repeat) {
      radio_search_kb = false;
    } else if (key == SDLK_RETURN && !repeat) {
      const char *tok = radio_skb_rows[radio_skb_row][radio_skb_col];
      if (!tok) return;
      if (!strcmp(tok, "APAGAR")) {
        size_t len = strlen(radio_search_query);
        if (len > 0) radio_search_query[len - 1] = 0;
      } else if (!strcmp(tok, "LIMPAR")) {
        radio_search_query[0] = 0;
      } else if (!strcmp(tok, "BUSCAR") || !strcmp(tok, "VOLTAR")) {
        radio_selected = 0;
        radio_search_kb = false;
      } else {
        size_t len = strlen(radio_search_query);
        size_t add = strlen(tok);
        if (len + add + 1 < sizeof(radio_search_query))
          memcpy(radio_search_query + len, tok, add + 1);
      }
    }
    return;
  }
  if (key == SDLK_BACKSPACE && !repeat) {
    if (radio_search_query[0]) {
      radio_search_query[0] = 0;
      radio_selected = 0;
      notify("Pesquisa limpa");
      return;
    }
    radio_cancel_retries();
    mode = 3;
    return;
  }
  if (key == SDLK_q && !repeat) {
    radio_search_kb = true;
    radio_skb_row = 1;
    radio_skb_col = 0;
    return;
  }
  if (key == SDLK_e && !repeat && radio_search_query[0]) {
    radio_search_query[0] = 0;
    radio_selected = 0;
    notify("Pesquisa limpa");
    return;
  }
  pthread_mutex_lock(&radio_mutex);
  int count = radio_filtered_count_locked();
  if (key == SDLK_UP && count)
    radio_selected = (radio_selected + count - 1) % count;
  else if (key == SDLK_DOWN && count)
    radio_selected = (radio_selected + 1) % count;
  pthread_mutex_unlock(&radio_mutex);
  if ((key == SDLK_LEFT || key == SDLK_RIGHT) && !repeat) {
    radio_search_query[0] = 0;
    radio_cycle_filter(key == SDLK_LEFT ? -1 : 1);
  } else if (key == SDLK_SPACE && !repeat && count) {
    radio_toggle_current_favorite();
  } else if (key == SDLK_RETURN && !repeat)
    radio_play_selected();
  else if (key == SDLK_m && !repeat)
    radio_refresh();
  else if ((key == SDLK_PAGEDOWN || key == SDLK_e) && !repeat && count) {
    pthread_mutex_lock(&radio_mutex);
    radio_selected = (radio_selected + 1) % count;
    pthread_mutex_unlock(&radio_mutex);
    radio_play_selected();
  }
}
