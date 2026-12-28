/* Native Artist Profile page backed by TheAudioDB + smart offline cache. */
#define ARTIST_PROFILE_MODE 26
#define ARTIST_MAX_ALBUMS 16
#define ARTIST_MAX_BIO_LINES 64

typedef struct {
  char year[12];
  char name[144];
} ArtistAlbum;

static int artist_return_mode = 24;
static int artist_tab; /* 0 = Biografia, 1 = Discografia */
static int artist_scroll;
static bool artist_loading;
static bool artist_has_data;
static char artist_query[128];
static char artist_key_hex[28];
static char artist_source[16];
static char artist_name[128];
static char artist_genre[88];
static char artist_style[88];
static char artist_year[16];
static char artist_country[104];
static char artist_bio_lang[12];
static char artist_bio[2048];
static char artist_error[160];
static char artist_bio_lines[ARTIST_MAX_BIO_LINES][96];
static int artist_bio_line_count;
static ArtistAlbum artist_albums[ARTIST_MAX_ALBUMS];
static int artist_album_count;
static SDL_Texture *artist_photo_tex;
static SDL_Rect artist_photo_src;
static char artist_photo_key[28];

static void artist_clear_photo(void) {
  if (artist_photo_tex) {
    SDL_DestroyTexture(artist_photo_tex);
    artist_photo_tex = NULL;
  }
  artist_photo_key[0] = 0;
  artist_photo_src = (SDL_Rect){0, 0, 0, 0};
}

static void artist_shutdown(void) {
  artist_clear_photo();
}

static void artist_wrap_bio(const char *text) {
  artist_bio_line_count = 0;
  if (!text || !text[0]) return;
  const char *p = text;
  while (*p && artist_bio_line_count < ARTIST_MAX_BIO_LINES) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (!*p) break;
    /* Break around 66 UTF-8 bytes without cutting a word in half when possible. */
    size_t len = 0;
    size_t last_space = 0;
    while (p[len] && p[len] != '\n' && len < 66) {
      if (p[len] == ' ') last_space = len;
      len++;
    }
    if (p[len] && p[len] != '\n' && last_space > 24) {
      len = last_space;
    } else if (p[len] && p[len] != '\n') {
      /* Advance to end of UTF-8 continuation bytes */
      while (p[len] && (((unsigned char)p[len] & 0xC0) == 0x80) && len < 92) len++;
    }
    if (len >= sizeof(artist_bio_lines[0])) len = sizeof(artist_bio_lines[0]) - 1;
    memcpy(artist_bio_lines[artist_bio_line_count], p, len);
    artist_bio_lines[artist_bio_line_count][len] = 0;
    artist_bio_line_count++;
    p += len;
  }
}

static SDL_Texture *profile_texture(const char *img_path, SDL_Rect *src, int max_size) {
  int w, h, ch;
  if (!stbi_info(img_path, &w, &h, &ch) || w <= 0 || h <= 0 || w > max_size || h > max_size)
    return NULL;
  unsigned char *pixels = stbi_load(img_path, &w, &h, &ch, 4);
  if (!pixels) return NULL;
  SDL_Texture *tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                       SDL_TEXTUREACCESS_STATIC, w, h);
  if (tex) {
    *src = (SDL_Rect){0, 0, w, h};
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(tex, NULL, pixels, w * 4);
  }
  stbi_image_free(pixels);
  return tex;
}

static void artist_load_photo(bool has_img) {
  if (!has_img || strlen(artist_key_hex) != 24 ||
      strspn(artist_key_hex, "0123456789abcdef") != 24) {
    artist_clear_photo();
    return;
  }
  if (!strcmp(artist_photo_key, artist_key_hex) && artist_photo_tex) return;
  artist_clear_photo();
  char img_path[128];
  snprintf(img_path, sizeof(img_path), "midias/.artists/%s.img", artist_key_hex);
  artist_photo_tex = profile_texture(img_path, &artist_photo_src, 2048);
  if (artist_photo_tex)
    snprintf(artist_photo_key, sizeof(artist_photo_key), "%s", artist_key_hex);
}

static bool artist_profile_load(void) {
  FILE *fp = fopen("midias/.artists/current.tsv", "r");
  if (!fp) return false;
  char line[4096];
  bool found = false;
  bool has_img = false;
  artist_album_count = 0;
  while (fgets(line, sizeof(line), fp)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!strncmp(line, "ARTIST\t", 7)) {
      char *fields[11] = {0};
      int n = 0;
      char *p = line;
      while (n < 11 && p) {
        fields[n++] = p;
        char *tab = strchr(p, '\t');
        if (!tab) break;
        *tab = 0;
        p = tab + 1;
      }
      if (n >= 10) {
        snprintf(artist_key_hex, sizeof(artist_key_hex), "%.24s", fields[1]);
        snprintf(artist_source, sizeof(artist_source), "%.15s", fields[2]);
        snprintf(artist_name, sizeof(artist_name), "%.127s", fields[3]);
        snprintf(artist_genre, sizeof(artist_genre), "%.87s", fields[4]);
        snprintf(artist_style, sizeof(artist_style), "%.87s", fields[5]);
        snprintf(artist_year, sizeof(artist_year), "%.15s", fields[6]);
        snprintf(artist_country, sizeof(artist_country), "%.103s", fields[7]);
        has_img = fields[8][0] == '1';
        snprintf(artist_bio_lang, sizeof(artist_bio_lang), "%.11s", fields[9]);
        snprintf(artist_bio, sizeof(artist_bio), "%.2047s", n >= 11 && fields[10] ? fields[10] : "");
        artist_wrap_bio(artist_bio);
        found = artist_name[0] != 0;
      }
    } else if (!strncmp(line, "ALBUM\t", 6) && artist_album_count < ARTIST_MAX_ALBUMS) {
      char *year = line + 6;
      char *name = strchr(year, '\t');
      if (name) {
        *name++ = 0;
        ArtistAlbum *alb = &artist_albums[artist_album_count++];
        snprintf(alb->year, sizeof(alb->year), "%.11s", year);
        snprintf(alb->name, sizeof(alb->name), "%.143s", name);
      }
    }
  }
  fclose(fp);
  if (found) {
    artist_has_data = true;
    artist_error[0] = 0;
    artist_scroll = 0;
    artist_load_photo(has_img);
  }
  return found;
}

static void artist_fetch_start(bool force_refresh) {
  if (!artist_query[0]) return;
  if (preview_mode) {
    artist_loading = false;
    snprintf(artist_error, sizeof(artist_error), "Consulta indisponível no modo preview.");
    return;
  }
  char *args[] = {"python3", "media_online.py", "artist", artist_query,
                  force_refresh ? "1" : "0", NULL};
  if (online_start(ONLINE_ARTIST, args)) {
    artist_loading = true;
    artist_error[0] = 0;
  }
}

static void artist_profile_on_done(int exit_code) {
  artist_loading = false;
  if (exit_code == 0 || exit_code == 2) {
    if (artist_profile_load()) {
      if (exit_code == 2)
        notify(tr("Sem conexão • Exibindo cache offline"));
      else
        notify(!strcmp(artist_source, "cache") ? tr("Perfil carregado do cache") :
               tr("Perfil do artista salvo (offline)"));
      return;
    }
  }
  snprintf(artist_error, sizeof(artist_error), "%s",
           tr("Artista não encontrado ou sem conexão no momento."));
  notify(tr("Não foi possível carregar o perfil"));
}

static void artist_profile_open(const char *query, int return_mode) {
  if (!query || !query[0]) {
    notify(tr("Esta música não possui nome de artista"));
    return;
  }
  artist_return_mode = return_mode;
  artist_tab = 0;
  artist_scroll = 0;
  artist_has_data = false;
  artist_loading = false;
  artist_error[0] = 0;
  artist_name[0] = artist_genre[0] = artist_style[0] = 0;
  artist_year[0] = artist_country[0] = artist_bio[0] = artist_bio_lang[0] = 0;
  artist_bio_line_count = artist_album_count = 0;
  artist_clear_photo();
  snprintf(artist_query, sizeof(artist_query), "%.127s", query);
  mode = ARTIST_PROFILE_MODE;
  artist_fetch_start(false);
}

static void draw_artist_profile(void) {
  backdrop();
  draw_header(tr("Artista"));

  /* Top Hero Card */
  panel_card(24, 52, 592, 146, 12);
  if (artist_photo_tex) {
    SDL_Rect dst = {36, 63, 124, 124};
    rounded_image(artist_photo_tex, artist_photo_src, dst, 12);
  } else {
    rounded(36, 63, 124, 124, 12, elevated);
    rounded_outline(36, 63, 124, 124, 12, hairline());
    char initials[4] = {'?', 0};
    const char *src = artist_name[0] ? artist_name : artist_query;
    if (src[0]) {
      initials[0] = (char)((src[0] >= 'a' && src[0] <= 'z') ? src[0] - 32 : src[0]);
      initials[1] = 0;
    }
    centered(initials, 36, 98, 124, 42, accent);
  }

  const char *display_name = artist_name[0] ? artist_name : artist_query;
  label(display_name, 176, 66, 24, textc, 424);

  char meta1[192] = "";
  if (artist_genre[0] && artist_style[0] && strcmp(artist_genre, artist_style))
    snprintf(meta1, sizeof(meta1), "%s • %s", artist_genre, artist_style);
  else if (artist_genre[0])
    snprintf(meta1, sizeof(meta1), "%s", artist_genre);
  else if (artist_style[0])
    snprintf(meta1, sizeof(meta1), "%s", artist_style);
  if (meta1[0]) label(meta1, 176, 102, 13, accent, 424);

  char meta2[192] = "";
  if (artist_country[0] && artist_year[0])
    snprintf(meta2, sizeof(meta2), "%s • %s %s", artist_country, tr("Desde"), artist_year);
  else if (artist_country[0])
    snprintf(meta2, sizeof(meta2), "%s", artist_country);
  else if (artist_year[0])
    snprintf(meta2, sizeof(meta2), "%s %s", tr("Desde"), artist_year);
  if (meta2[0]) label(meta2, 176, 124, 12, muted, 424);

  /* Source / Language badges */
  if (artist_has_data) {
    bool from_cache = !strcmp(artist_source, "cache");
    rounded(176, 156, 122, 22, 6, from_cache ? elevated : alpha(accent, 34));
    centered(from_cache ? "CACHE OFFLINE" : "THEAUDIODB", 176, 161, 122, 10,
             from_cache ? textc : accent);
    if (artist_bio_lang[0]) {
      char lang_tag[24];
      snprintf(lang_tag, sizeof(lang_tag), "BIO %s", artist_bio_lang);
      rounded(306, 156, 68, 22, 6, elevated);
      centered(lang_tag, 306, 161, 68, 10, muted);
    }
  } else if (artist_loading) {
    label(tr("Consultando TheAudioDB..."), 176, 158, 12, accent, 424);
  }

  /* Tabs */
  char disc_label[48];
  snprintf(disc_label, sizeof(disc_label), "%s (%d)", tr("Discografia"), artist_album_count);
  rounded(24, 208, 148, 28, 8, artist_tab == 0 ? accent : elevated);
  centered(tr("Biografia"), 24, 215, 148, 12, artist_tab == 0 ? accent_fg : muted);
  rounded(180, 208, 176, 28, 8, artist_tab == 1 ? accent : elevated);
  centered(disc_label, 180, 215, 176, 12, artist_tab == 1 ? accent_fg : muted);

  /* Body Panel */
  panel_card(24, 244, 592, 192, 12);
  if (artist_loading && !artist_has_data) {
    centered(tr("Buscando foto, biografia e discografia..."), 40, 326, 560, 15, muted);
  } else if (!artist_has_data) {
    centered(artist_error[0] ? artist_error : tr("Nenhum dado carregado."), 40, 304, 560, 15, textc);
    rounded(224, 338, 192, 28, 8, accent);
    centered(tr("Y  Tentar novamente"), 224, 345, 192, 12, accent_fg);
  } else if (artist_tab == 0) {
    if (!artist_bio_line_count) {
      centered(tr("Biografia não disponível para este artista."), 40, 326, 560, 14, muted);
    } else {
      const int visible = 8;
      int max_scroll = artist_bio_line_count > visible ? artist_bio_line_count - visible : 0;
      if (artist_scroll > max_scroll) artist_scroll = max_scroll;
      for (int i = 0; i < visible && artist_scroll + i < artist_bio_line_count; i++) {
        label(artist_bio_lines[artist_scroll + i], 40, 260 + i * 21, 13, textc, 558);
      }
      if (max_scroll > 0) {
        int bar_h = 160 * visible / artist_bio_line_count;
        if (bar_h < 24) bar_h = 24;
        int bar_y = 260 + (160 - bar_h) * artist_scroll / max_scroll;
        rounded(604, 260, 4, 160, 2, elevated);
        rounded(604, bar_y, 4, bar_h, 2, accent);
      }
    }
  } else {
    if (!artist_album_count) {
      centered(tr("Discografia não disponível no momento."), 40, 326, 560, 14, muted);
    } else {
      const int visible = 5;
      int max_scroll = artist_album_count > visible ? artist_album_count - visible : 0;
      if (artist_scroll > max_scroll) artist_scroll = max_scroll;
      for (int i = 0; i < visible && artist_scroll + i < artist_album_count; i++) {
        int idx = artist_scroll + i;
        int y = 256 + i * 34;
        rounded(36, y, 568, 29, 7, i % 2 == 0 ? elevated : mix(panel, bg, 0.2f));
        label(artist_albums[idx].name, 48, y + 7, 13, textc, 470);
        if (artist_albums[idx].year[0])
          label(artist_albums[idx].year, 540, y + 7, 12, accent, 54);
      }
    }
  }

  const FooterHint hints[] = {
      {"B", artist_return_mode == DISCOVER_MODE ? "Sugestões" : "Descobrir"},
      {"X", "Aba"},
      {"Y", "Atualizar"},
      {"A", "Voltar"}};
  footer_hints(hints, 4);
}

static void discover_artist(const char *name);
static void artist_profile_key(SDL_Keycode keycode, bool repeat) {
  if (!repeat && keycode == SDLK_RETURN && !online_job) {
    discover_artist(artist_name[0] ? artist_name : artist_query);
    return;
  }
  if (!repeat && keycode == SDLK_BACKSPACE) {
    mode = artist_return_mode;
    return;
  }
  if (!repeat && (keycode == SDLK_SPACE || keycode == SDLK_PAGEUP || keycode == SDLK_PAGEDOWN)) {
    artist_tab ^= 1;
    artist_scroll = 0;
    return;
  }
  if (!repeat && keycode == SDLK_m) {
    if (!online_job) artist_fetch_start(true);
    return;
  }
  if (keycode == SDLK_UP || keycode == SDLK_DOWN) {
    int delta = keycode == SDLK_UP ? -1 : 1;
    int max_scroll = 0;
    if (artist_tab == 0)
      max_scroll = artist_bio_line_count > 8 ? artist_bio_line_count - 8 : 0;
    else
      max_scroll = artist_album_count > 5 ? artist_album_count - 5 : 0;
    artist_scroll += delta;
    if (artist_scroll < 0) artist_scroll = 0;
    if (artist_scroll > max_scroll) artist_scroll = max_scroll;
  }
}
