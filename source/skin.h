/* 640 x 480 native adaptation of the supplied simulator. */
static void centered(const char *s, int x, int y, int w, int size,
                     SDL_Color c) {
  int n = measure(s, size);
  label(s, x + (n < w ? (w - n) / 2 : 0), y, size, c, w);
}
static void icon(int kind, int x, int y, int size, SDL_Color c) {
  if (kp_sprite(KP_SPR_CATEGORIES, kind == 2 ? 2 : kind == 1 ? 1 : 0,
                x-2, y-2, size+4, size+4)) return;
  if (kind == 2) {
    rounded(x, y + size / 4, size, size * 3 / 5, 3, c);
    rect(x + 2, y + size / 8, size / 2, size / 4, c);
    return;
  }
  if (kind == 1) {
    rounded(x, y, size, size, 4, c);
    rect(x + 4, y + 6, size - 8, size - 12, bg);
    triangle(x + size / 3, y + size / 3, size / 3, c);
    return;
  }
  rounded(x, y, size, size, size / 2, c);
  rounded(x + 4, y + 4, size - 8, size - 8, (size - 8) / 2, panel);
  rect(x, y + size / 2, size, size / 2, panel);
  rounded(x, y + size / 2, 7, size / 2, 3, c);
  rounded(x + size - 7, y + size / 2, 7, size / 2, 3, c);
}
static void play_button(int x, int y, int size) {
  play_disc(x + size / 2, y + size / 2, size / 2, active && !paused);
}
static void transport_icon(int cx, int cy, int kind, SDL_Color tint) {
  if (kind == KP_PAUSE) {
    rounded_outline(cx - 6, cy - 7, 4, 15, 1, tint);
    rounded_outline(cx + 3, cy - 7, 4, 15, 1, tint);
    return;
  }
  color(tint);
  if (kind == KP_FULLSCREEN) {
    SDL_RenderDrawLine(renderer, cx - 6, cy + 6, cx + 6, cy - 6);
    SDL_RenderDrawLine(renderer, cx + 1, cy - 6, cx + 6, cy - 6);
    SDL_RenderDrawLine(renderer, cx + 6, cy - 6, cx + 6, cy - 1);
    SDL_RenderDrawLine(renderer, cx - 6, cy + 1, cx - 6, cy + 6);
    SDL_RenderDrawLine(renderer, cx - 6, cy + 6, cx - 1, cy + 6);
    return;
  }
  int direction = kind == KP_PREV ? -1 : 1;
  int base = cx - direction * 6;
  int tip = cx + direction * (kind == KP_PLAY ? 7 : 3);
  SDL_RenderDrawLine(renderer, base, cy - 7, base, cy + 7);
  SDL_RenderDrawLine(renderer, base, cy - 7, tip, cy);
  SDL_RenderDrawLine(renderer, tip, cy, base, cy + 7);
  if (kind == KP_PREV || kind == KP_NEXT)
    SDL_RenderDrawLine(renderer, cx + direction * 7, cy - 7, cx + direction * 7, cy + 7);
}
/* Album art: the embedded cover when present, otherwise a vinyl disc. */
static void art(int x, int y, int size) {
  if (cover_texture) {
    SDL_Rect r = {x, y, size, size};
    int crop = cover_w < cover_h ? cover_w : cover_h;
    SDL_Rect source = {(cover_w - crop) / 2, (cover_h - crop) / 2, crop, crop};
    glow_rect(x, y, size, size, 10, alpha(accent, 200), 6);
    rounded_image(cover_texture, source, r, size < 64 ? 6 : 10);
  } else
    vinyl(x + size / 2, y + size / 2, size / 2, active && !paused);
}
static bool updater_is_available(char *latest_out, size_t latest_cap);
static void draw_home_weather_widget(void);
static void draw_home_weather_large(void);
static bool weather_home_hero_copy(char *headline, size_t hcap, char *subtitle, size_t scap);
typedef struct {
  char tag[96], heading[224], subtitle[160];
  SDL_Texture *image;
  int image_width, image_height;
  int slide;
  int slide_count;
} HomePoster;
static void home_poster_data(HomePoster *poster);
static void refresh_video_texture(void);
static bool home_layout_inverted;
static int home_top_focus;
static char menu_search[64];
static bool menu_search_kb;
static void draw_menu_search_keyboard(void);
static void draw_header(const char *section) {
  (void)section;
  update_status();
  if (ui_style != KP_STYLE_ORIGINAL) {
    SDL_Color hbg = ui_style == KP_STYLE_BLADE ? bg :
                    ui_style == KP_STYLE_CINEMA ? alpha(panel, 198) : panel;
    rect(0, 0, 640, 38, hbg);
    rect(0, 38, 640, 1, hairline());
    int mr = (ui_style == KP_STYLE_HIFI) ? 4 : 5;
    if (kp_brand_texture) {
      SDL_Rect brand = {13, 7, 24, 24};
      SDL_RenderCopy(renderer, kp_brand_texture, NULL, &brand);
    } else {
      rounded(14, 9, 20, 20, mr, accent);
      ring(24, 19, 7, 5, accent_fg);
      fill_circle(24, 19, 2, accent_fg);
    }
    label("K PLAYER", 42, 11, 13, textc, 320);
    label(kp_output_route, 278, 12, 11, muted, 110);
    char upd_ver[32] = "";
    if (sleep_choice > 0 && sleep_end > 0) {
      uint32_t now_t = SDL_GetTicks();
      uint32_t rem_ms = (int32_t)(sleep_end - now_t) > 0 ? (sleep_end - now_t) : 0;
      unsigned rem_min = (rem_ms + 59999u) / 60000u;
      char sbuf[24];
      snprintf(sbuf, sizeof(sbuf), "ZZZ %um", rem_min);
      label(sbuf, 396, 12, 11, accent, 72);
    } else if (updater_is_available(upd_ver, sizeof(upd_ver))) {
      char badge[40];
      snprintf(badge, sizeof(badge), "v%.24s", upd_ver);
      rounded(410, 9, 58, 20, 4, accent);
      centered(badge, 410, 12, 58, 10, accent_fg);
    }
    color(textc);
    SDL_RenderDrawLine(renderer, 478, 16, 482, 13);
    SDL_RenderDrawLine(renderer, 482, 13, 488, 13);
    SDL_RenderDrawLine(renderer, 488, 13, 492, 16);
    SDL_RenderDrawLine(renderer, 481, 19, 485, 17);
    SDL_RenderDrawLine(renderer, 485, 17, 489, 19);
    fill_circle(485, 22, 1, textc);
    rounded_outline(507, 14, 17, 10, 2, textc);
    rect(524, 17, 2, 4, textc);
    if (battery_percent >= 0) {
      char s[16];
      snprintf(s, sizeof(s), "%d%%", battery_percent);
      rect(509, 16, battery_percent * 13 / 100, 6, accent);
      label(s, 530, 12, 11, textc, 38);
    }
    ring(579, 19, 6, 5, textc);
    color(textc);
    SDL_RenderDrawLine(renderer, 579, 16, 579, 19);
    SDL_RenderDrawLine(renderer, 579, 19, 582, 19);
    label(clock_text, 590, 12, 11, textc, 48);
    return;
  }
  rect(0, 0, 640, 32, alpha(panel, 215));
  rect(0, 32, 640, 1, hairline());
  float dot_p = preview_mode ? 0.5f : (0.5f + 0.5f * sinf((float)SDL_GetTicks() * 0.004f));
  glow_circle(18, 16, 4, alpha(accent, (int)(175.0f + dot_p * 80.0f)), 4 + (int)(dot_p * 2.0f));
  fill_circle(18, 16, 4, accent);
  label("K PLAYER", 30, 8, 15, textc, 85);
  label(KPLAYER_VERSION, 113, 10, 11, dim, 34);
  label(top_location, 152, 10, 11, muted, 108);
  label(kp_output_route, 275, 10, 11, muted, 112);
  char upd_ver[32] = "";
  if (sleep_choice > 0 && sleep_end > 0) {
    uint32_t now_t = SDL_GetTicks();
    uint32_t rem_ms = (int32_t)(sleep_end - now_t) > 0 ? (sleep_end - now_t) : 0;
    unsigned rem_min = (rem_ms + 59999u) / 60000u;
    char sbuf[24];
    snprintf(sbuf, sizeof(sbuf), "ZZZ %um", rem_min);
    rounded(404, 6, 74, 20, 10, alpha(accent, 42));
    centered(sbuf, 404, 9, 74, 10, accent);
  } else if (updater_is_available(upd_ver, sizeof(upd_ver))) {
    char badge[48];
    snprintf(badge, sizeof(badge), "v%.31s • SEL", upd_ver);
    rounded(404, 6, 112, 20, 10, alpha(accent, 44));
    centered(badge, 404, 9, 112, 10, accent);
  }
  label(clock_text, 526, 9, 12, muted, 50);
  if (battery_percent >= 0) {
    char s[16];
    snprintf(s, sizeof(s), "%d%%", battery_percent);
    label(s, 583, 9, 12, accent, 50);
  }
}
/* Word wrapping also keeps translated control hints readable. Returns lines
 * used. */
static int wrapped(const char *text, int x, int y, int width, int size,
                   int step, int maxlines, SDL_Color c) {
  char copy[2048];
  snprintf(copy, sizeof(copy), "%s", text);
  char *save = NULL, *word = strtok_r(copy, " ", &save);
  char line[2048] = "";
  int row = 0;
  while (word) {
    char candidate[2048];
    size_t a = strlen(line), b = strlen(word), space = a ? 1 : 0;
    if (a + b + space >= sizeof(candidate))
      return -1;
    memcpy(candidate, line, a);
    if (space)
      candidate[a] = ' ';
    memcpy(candidate + a + space, word, b + 1);
    if (*line && measure(candidate, size) > width) {
      if (row >= maxlines)
        return -1;
      label(line, x, y + row * step, size, c, width);
      row++;
      snprintf(line, sizeof(line), "%s", word);
    } else
      snprintf(line, sizeof(line), "%s", candidate);
    word = strtok_r(NULL, " ", &save);
  }
  if (*line) {
    if (row >= maxlines)
      return -1;
    label(line, x, y + row * step, size, c, width);
    row++;
  }
  return row;
}
/* Same controller badges as the music transport, arranged in equal cells. */
static void media_ui_skip(int cx, int cy, bool next);
static void media_ui_button_circle(const char *name, int cx, int cy);
static void media_ui_button_pill(const char *name, int x, int y, int width);
typedef struct { const char *key; const char *action; } FooterHint;
static void footer_hints(const FooterHint *hints, int count) {
  (void)hints;
  (void)count;
  uint32_t now = SDL_GetTicks();
  if (now < note_until && status_note[0]) {
    uint32_t rem = note_until - now;
    uint32_t age = (rem <= 4000u) ? (4000u - rem) : 4000u;
    float enter = age < 220u ? ((float)age / 220.0f) : 1.0f;
    float leave = rem < 320u ? ((float)rem / 320.0f) : 1.0f;
    float ease_in = 1.0f - (1.0f - enter) * (1.0f - enter);
    float vis = ease_in * leave;
    int ty = 434 + (int)((1.0f - ease_in) * 20.0f) + (int)((1.0f - leave) * 12.0f);
    int ta = (int)(vis * 255.0f);
    if (ta > 8) {
      glow_rect(30, ty, 580, 32, 16, alpha(accent, ta), 4);
      rounded(30, ty, 580, 32, 16, alpha(elevated, ta));
      centered(status_note, 40, ty + 8, 560, 13, alpha(accent, ta));
    }
  }
}
static __attribute__((unused)) void progress(int x, int y, int w) {
  long long len = duration_ms(), t = now_ms();
  double p = len > 0 ? fmax(0, fmin(1, (double)t / len)) : 0;
  rounded(x, y, w, 4, 2, track_color());
  int fill = (int)(w * p);
  if (fill > 0) rounded(x, y, fill > 4 ? fill : 4, 4, 2, accent);
  glow_circle(x + fill, y + 2, 5, alpha(accent, 190), 3);
  fill_circle(x + fill, y + 2, 5, textc);
}
/* Small arrow used on home tiles. */
static void tile_arrow(int x, int y, SDL_Color c) {
  color(c);
  for (int k = 0; k < 2; k++) {
    SDL_RenderDrawLine(renderer, x + k, y + 9, x + 9 + k, y);
    SDL_RenderDrawLine(renderer, x + 3, y + k, x + 9, y + k);
    SDL_RenderDrawLine(renderer, x + 9 - k, y, x + 9 - k, y + 6);
  }
}
/* Compact top-right Mini Player showing only what is currently playing (v2.0.6 default). */
static void draw_home_mini_player(void) {
  int mx = 414, my = 40, mw = 210, mh = 54;
  bool on = active && !paused;
  panel_card(mx, my, mw, mh, 12);
  if (active) {
    art(mx + 8, my + 9, 36);
    rounded(mx + mw - 58, my + 6, 50, 16, 8, alpha(accent, on ? 56 : 30));
    centered(on ? "TOCANDO" : "PAUSADO", mx + mw - 58, my + 8, 50, 9, accent);
    label(title[0] ? title : media_name, mx + 52, my + 12, 13, textc, 96);
    label(artist[0] ? artist : (playing_radio ? "Rádio Online" : (playing_iptv ? "IPTV" : "Reproduzindo")),
          mx + 52, my + 31, 10, muted, 146);
  } else {
    fill_circle(mx + 26, my + 27, 15, mix(elevated, accent, 0.14f));
    triangle(mx + 22, my + 21, 12, muted);
    label("Mini Player", mx + 50, my + 10, 13, textc, 146);
    label(tr("Nada reproduzindo"), mx + 50, my + 30, 10, muted, 146);
  }
}

/* Full Now Playing bottom card (used when Home layout is inverted in Settings). */
static void draw_home_player_large(void) {
  panel_card(16, 330, 608, 114, 16);
  bool on = active && !paused;
  art(30, 345, 84);
  label(active ? (on ? tr("TOCANDO AGORA") : tr("PAUSADO")) : tr("NADA TOCANDO"),
        128, 346, 10, active ? accent : dim, 300);
  label(active ? (title[0] ? title : media_name) : tr("Pronto para dar o play"),
        128, 364, 18, textc, 330);
  label(active ? (artist[0] ? artist : tr("Reprodução local"))
               : tr("Abra Músicas ou Vídeos para começar"),
        128, 391, 12, muted, 330);
  visualizer(128, 416, 200, 12, 34, on);
  fill_circle(500, 387, 14, mix(elevated, textc, 0.05f));
  media_ui_skip(500, 387, false);
  play_button(524, 365, 44);
  fill_circle(592, 387, 14, mix(elevated, textc, 0.05f));
  media_ui_skip(592, 387, true);
}

static void draw_home_poster_text(int x, int y, int w, int h, int radius) {
  HomePoster poster = {0};
  home_poster_data(&poster);
  static int previous_slide = -1;
  static Uint32 slide_started;
  Uint32 now = SDL_GetTicks();
  if (!preview_mode && previous_slide != poster.slide) {
    if (previous_slide >= 0) {
      slide_started = now;
      ui_anim_kick(360);
    }
    previous_slide = poster.slide;
  }
  Uint32 elapsed = now - slide_started;
  float remaining = !preview_mode && slide_started && elapsed < 360
                      ? (360 - elapsed) / 360.0f : 0.0f;
  float ease = remaining * remaining * (3.0f - 2.0f * remaining);
  int shift = (int)(14 * ease);

  if (poster.image) {
    int tw = poster.image_width, th = poster.image_height;
    int cw = tw, ch = th;
    if (tw * h > th * w) cw = th * w / h;
    else ch = tw * h / w;
    if (cw > 0 && ch > 0) {
      SDL_Rect src = {(tw - cw) / 2, (th - ch) / 2, cw, ch};
      SDL_Rect dst = {x, y, w, h};
      rounded_image(poster.image, src, dst, radius);
      rounded(x, y, w, h, radius, (SDL_Color){0, 0, 0, (Uint8)(132 + 100 * ease)});
    }
  }
  int top = y + (h - 116) / 2;
  int tx = x + 16 + shift;
  int text_width = w - 32;
  int tag_offset = 0;
  if (poster.slide == 0) {
    ring(tx + 10, top + 8, 5, 4, accent);
    rounded_outline(tx, top + 8, 15, 7, 3, accent);
    tag_offset = 21;
  }
  label(poster.tag, tx + tag_offset, top, 17, accent, text_width - tag_offset);
  int lines = wrapped(poster.heading, tx, top + 25, text_width, 23, 25, 2, (SDL_Color){244, 246, 250, 255});
  wrapped(poster.subtitle, tx, top + 30 + lines * 25, text_width, 17, 18, 2, (SDL_Color){210, 216, 228, 255});
  if (poster.slide_count > 1) {
    int dots = poster.slide_count;
    int active_dot = poster.slide % dots;
    int dx_start = x + w - 16 - dots * 11;
    int dy = y + h - 14;
    for (int d = 0; d < dots; d++) {
      if (d == active_dot) rounded(dx_start + d * 11, dy - 2, 12, 5, 2, accent);
      else fill_circle(dx_start + d * 11 + (d > active_dot ? 7 : 3), dy, 2, (SDL_Color){255, 255, 255, 130});
    }
  }
}

static void home_app_icon(int i, int ix, int iy, SDL_Color ic) {
  if (i == 0) {
    /* Music2: two note heads, vertical stems, beamed crossbar */
    fill_circle(ix + 8, iy + 27, 5, ic);
    fill_circle(ix + 25, iy + 24, 5, ic);
    rect(ix + 11, iy + 7, 3, 20, ic);
    rect(ix + 28, iy + 4, 3, 20, ic);
    for (int k = 0; k < 4; k++) {
      SDL_RenderDrawLine(renderer, ix + 11, iy + 7 + k, ix + 30, iy + 4 + k);
    }
  } else if (i == 1) {
    /* Film: rounded filmstrip with sprocket bars */
    rounded_outline(ix + 2, iy + 4, 32, 28, 5, ic);
    rect(ix + 9, iy + 5, 2, 26, ic);
    rect(ix + 25, iy + 5, 2, 26, ic);
    rect(ix + 3, iy + 17, 30, 2, ic);
    rect(ix + 3, iy + 11, 6, 2, ic);
    rect(ix + 3, iy + 23, 6, 2, ic);
    rect(ix + 27, iy + 11, 6, 2, ic);
    rect(ix + 27, iy + 23, 6, 2, ic);
  } else if (i == 2) {
    /* Radio: receiver box + antenna + dial + speaker bars */
    color(ic);
    SDL_RenderDrawLine(renderer, ix + 7, iy + 13, ix + 27, iy + 5);
    SDL_RenderDrawLine(renderer, ix + 7, iy + 14, ix + 27, iy + 6);
    rounded_outline(ix + 2, iy + 13, 32, 19, 5, ic);
    ring(ix + 12, iy + 22, 5, 3, ic);
    rect(ix + 22, iy + 19, 8, 2, ic);
    rect(ix + 22, iy + 24, 8, 2, ic);
  } else if (i == 3) {
    /* Tv: IPTV monitor with bunny-ear antennas */
    color(ic);
    SDL_RenderDrawLine(renderer, ix + 18, iy + 11, ix + 10, iy + 3);
    SDL_RenderDrawLine(renderer, ix + 19, iy + 11, ix + 11, iy + 3);
    SDL_RenderDrawLine(renderer, ix + 18, iy + 11, ix + 26, iy + 3);
    SDL_RenderDrawLine(renderer, ix + 17, iy + 11, ix + 25, iy + 3);
    rounded_outline(ix + 2, iy + 10, 32, 22, 5, ic);
    rect(ix + 12, iy + 33, 12, 2, ic);
  } else if (i == 4) {
    /* Newspaper */
    rounded_outline(ix + 2, iy + 4, 32, 28, 4, ic);
    rect(ix + 7, iy + 9, 10, 10, ic);
    rect(ix + 20, iy + 10, 10, 2, ic);
    rect(ix + 20, iy + 16, 10, 2, ic);
    rect(ix + 7, iy + 23, 23, 2, ic);
    rect(ix + 7, iy + 27, 17, 2, ic);
  } else if (i == 5) {
    /* Lightbulb */
    ring(ix + 18, iy + 13, 10, 8, ic);
    rect(ix + 13, iy + 23, 10, 3, ic);
    rect(ix + 14, iy + 28, 8, 2, ic);
    rect(ix + 15, iy + 32, 6, 2, ic);
  } else if (i == 6) {
    /* FolderOpen */
    rounded(ix + 2, iy + 6, 13, 6, 2, ic);
    rounded_outline(ix + 2, iy + 10, 32, 21, 4, ic);
    rect(ix + 4, iy + 16, 28, 2, ic);
  } else if (i == 7) {
    /* CloudSun */
    ring(ix + 24, iy + 11, 7, 5, ic);
    color(ic);
    SDL_RenderDrawLine(renderer, ix + 24, iy + 1, ix + 24, iy + 3);
    SDL_RenderDrawLine(renderer, ix + 33, iy + 11, ix + 35, iy + 11);
    SDL_RenderDrawLine(renderer, ix + 30, iy + 5, ix + 32, iy + 3);
    rounded(ix + 3, iy + 18, 24, 12, 6, ic);
    fill_circle(ix + 11, iy + 18, 7, ic);
    fill_circle(ix + 19, iy + 20, 6, ic);
  } else if (i == 8) {
    /* Wifi: three clean upward arcs + dot */
    for (int b = 0; b < 3; b++) {
      int rad = 22 - b * 7;
      int cy = iy + 27;
      for (int deg = -132; deg <= -48; deg++) {
        double ang = (double)deg * 3.14159265358979 / 180.0;
        int px = ix + 18 + (int)lround(cos(ang) * rad);
        int py = cy + (int)lround(sin(ang) * rad);
        rect(px, py, 2, 2, ic);
      }
    }
    fill_circle(ix + 18, iy + 28, 3, ic);
  } else if (i == 9) {
    /* Sliders */
    for (int r_i = 0; r_i < 3; r_i++) {
      int sy = iy + 7 + r_i * 10;
      rect(ix + 3, sy, 30, 2, ic);
      fill_circle(ix + (r_i == 1 ? 23 : (r_i == 0 ? 12 : 17)), sy + 1, 4, ic);
    }
  } else if (i == HOME_PODCAST_ITEM) {
    /* Podcast microphone with broadcast arcs */
    rounded(ix + 14, iy + 9, 8, 13, 4, ic);
    rect(ix + 17, iy + 24, 2, 7, ic);
    rect(ix + 12, iy + 30, 12, 2, ic);
    for (int rad = 10; rad <= 16; rad += 6) {
      for (int deg = -155; deg <= -25; deg++) {
        double ang = (double)deg * 3.14159265358979 / 180.0;
        int px = ix + 18 + (int)lround(cos(ang) * rad);
        int py = iy + 16 + (int)lround(sin(ang) * rad);
        rect(px, py, 2, 2, ic);
      }
    }
  } else if (i == HOME_FOOTBALL_ITEM) {
    /* Trophy (Placar da Bola) */
    rounded(ix + 10, iy + 5, 16, 15, 5, ic);
    rect(ix + 10, iy + 5, 16, 6, ic);
    rounded_outline(ix + 4, iy + 7, 7, 9, 3, ic);
    rounded_outline(ix + 25, iy + 7, 7, 9, 3, ic);
    rect(ix + 16, iy + 20, 4, 7, ic);
    rounded(ix + 10, iy + 27, 16, 4, 2, ic);
  } else if (i == HOME_YOUTUBE_ITEM) {
    /* YouTube play badge */
    rounded_outline(ix + 3, iy + 7, 30, 22, 6, ic);
    rounded_outline(ix + 4, iy + 8, 28, 20, 5, ic);
    for (int row = 0; row <= 10; row++) {
      int half = row <= 5 ? row : 10 - row;
      rect(ix + 14 + (5 - half) / 2, iy + 13 + row, 2 + half, 1, ic);
    }
  }
}

static void draw_home_redesigned(void) {
  backdrop();
  draw_header(tr("Início"));

  const char *hub_names[HOME_BLADE_COUNT] = {
      tr("Músicas"),     tr("Vídeos"),   tr("Rádio Online"), "IPTV",
      tr("Notícias"),    tr("Casa Smart"), tr("Arquivos"),   tr("Clima"),
      tr("Transferir via Wi-Fi"), tr("Opções"), tr("Podcasts"), tr("Placar da Bola"),
      "YouTube Music"};
  const char *hub_subs[HOME_BLADE_COUNT] = {
      tr("FLAC • MP3 • Letras"),   tr("MP4 • MKV • Legendas"),
      tr("Estações ao vivo"),      "Saimo TV • IPTV-Org",
      tr("Manchetes do dia"),      tr("Tuya • Luzes & Tomadas"),
      tr("Raiz • Editor • 7-Zip"), "Open-Meteo", tr("Arquivos"), tr("Sistema"),
      tr("Feeds e episódios"),     tr("Jogos ao vivo"),
      tr("Músicas • Vídeos")};

  bool blade = ui_style == KP_STYLE_BLADE;
  int count = blade ? HOME_BLADE_COUNT : HOME_HUB_COUNT;
  int fi = dash_focus % count;
  int r = (ui_style == KP_STYLE_HIFI)        ? 6
          : (ui_style == KP_STYLE_EDITORIAL) ? 8
          : (ui_style == KP_STYLE_CINEMA)    ? 12
                                             : 10;
  bool on = active && !paused;

  if (ui_style == KP_STYLE_HIFI) {
    for (int i = 0; i < HOME_HUB_COUNT; i++) {
      int ry = 50 + i * 39;
      bool foc = (i == fi);
      if (foc) {
        rounded(14, ry, 206, 35, r, accent);
      } else {
        rounded(14, ry, 206, 35, r, panel);
        rounded_outline(14, ry, 206, 35, r, hairline());
      }
      home_app_icon(i, 18, ry - 1, foc ? accent_fg : accent);
      label(i == 8 ? "Wi-Fi" : hub_names[i], 60, ry + 10, 13, foc ? accent_fg : textc, 152);
    }

    /* Right Spotlight Card */
    int sx = 232, sy = 50, sw = 394, sh = 248;
    rounded_gradient(sx, sy, sw, sh, r, mix(elevated, accent, 0.22f), mix(bg, panel, 0.85f));
    draw_home_poster_text(sx, sy, sw, sh, r);
    rounded_outline(sx, sy, sw, sh, r, hairline());

    /* Right Bottom VU-Meter Box */
    int vy = 310, vh = 122;
    panel_card(sx, vy, sw, vh, r);
    const char *nt = active ? (title[0] ? title : media_name) : tr("Deck Pronto");
    label(nt, sx + 14, vy + 12, 13, textc, 224);
    char tcur[24];
    time_string(now_ms(), tcur, sizeof(tcur));
    label(tcur, sx + sw - 88, vy + 14, 10, muted, 42);
    transport_icon(sx + sw - 32, vy + 21, on ? KP_PAUSE : KP_PLAY, accent);
    label(active ? (artist[0] ? artist : media_format) : "FLAC • MP3 • Rádio Online",
          sx + 14, vy + 32, 11, muted, sw - 28);
    visualizer(sx + 14, vy + 64, sw - 28, 42, 26, on);

    const FooterHint home_hints[] = {
        {"DIR", "Navegar"}, {"B", "Abrir"}, {"X", "Clima"}, {"SELECT", "Opções"}};
    footer_hints(home_hints, 4);
    return;
  }

  /* Spotlight and player above the main menu. */
  int hx = 14, hy = 50, hw = blade ? 372 : 408, hh = blade ? 166 : 138;
  SDL_Color hero_top = (ui_style == KP_STYLE_EDITORIAL)
                           ? (SDL_Color){29, 39, 61, 255}
                           : mix(elevated, accent, 0.26f);
  SDL_Color hero_bot = (ui_style == KP_STYLE_EDITORIAL)
                           ? (SDL_Color){18, 22, 32, 255}
                           : mix(bg, panel, 0.90f);
  rounded_gradient(hx, hy, hw, hh, r, hero_top, hero_bot);
  draw_home_poster_text(hx, hy, hw, hh, r);
  if (blade && home_top_focus == 1) {
    rounded_outline(hx, hy, hw, hh, r, accent);
    rounded_outline(hx + 1, hy + 1, hw - 2, hh - 2, r - 1, accent);
  } else {
    rounded_outline(hx, hy, hw, hh, r, hairline());
  }

  /* Right Now Playing Card */
  int nx = hx + hw + 10, ny = hy, nw = W - nx - 14, nh = hh;
  panel_card(nx, ny, nw, nh, r);
  if (blade && home_top_focus == 2) {
    rounded_outline(nx, ny, nw, nh, r, accent);
    rounded_outline(nx + 1, ny + 1, nw - 2, nh - 2, r - 1, accent);
  }
  bool mini_video = blade && active && !playing_audio && !playing_radio;
  if (mini_video) {
    int vx = nx + 8, vy = ny + 8, vw = nw - 16, vh = nh - 48;
    rounded(vx, vy, vw, vh, 8, (SDL_Color){0, 0, 0, 255});
    refresh_video_texture();
    if (video_texture && texture_w > 0 && texture_h > 0) {
      double scale = fmin((double)vw / texture_w, (double)vh / texture_h);
      int w = (int)(texture_w * scale), h = (int)(texture_h * scale);
      SDL_Rect frame = {vx + (vw - w) / 2, vy + (vh - h) / 2, w, h};
      rounded_image(video_texture, (SDL_Rect){0, 0, texture_w, texture_h}, frame, 8);
    }
    const char *vid_lbl = playing_youtube_video ? "YouTube" : playing_iptv ? "IPTV" : tr("Vídeo");
    int lbl_w = playing_youtube_video ? 54 : 45;
    label(vid_lbl, vx + 2, ny + nh - 35, 11, accent, lbl_w);
    label(media_name, vx + lbl_w + 4, ny + nh - 35, 12, textc, vw - lbl_w - 6);
    transport_icon(vx + 10, ny + nh - 12, on ? KP_PAUSE : KP_PLAY, accent);
    transport_icon(vx + vw - 10, ny + nh - 12, KP_FULLSCREEN, textc);
  } else {
    int art_size = blade ? 72 : 48;
    int caption_x = nx + art_size + 20;
    int caption_width = nx + nw - caption_x - 12;
    art(nx + 12, ny + 14, art_size);
    transport_icon(nx + nw - 23, ny + 22, on ? KP_PAUSE : KP_PLAY, accent);
    label(active ? (title[0] ? title : media_name) : tr("Nada tocando"), caption_x,
          ny + (blade ? 42 : 31), blade ? 17 : 13, textc, caption_width);
    char yt_sub[160];
    if (playing_youtube) {
      snprintf(yt_sub, sizeof(yt_sub), "%s%s%.120s", "YouTube Music",
               artist[0] ? " · " : "", artist[0] ? artist : "");
    }
    label(active ? (playing_youtube ? yt_sub :
                    playing_podcast ? "Podcasts" : playing_radio ? tr("Rádio Online") :
                    artist[0] ? artist : "Local") : tr("Pronto"),
          caption_x, ny + (blade ? 66 : 49), blade ? 13 : 10, muted, caption_width);
  }
  /* Progress bar + times */
  int bx = nx + 12, by = ny + nh - 42, bw = nw - 24;
  long long len = duration_ms(), cur = now_ms();
  double pct = (len > 0) ? fmax(0.0, fmin(1.0, (double)cur / (double)len)) : 0.0;
  if (!mini_video) {
    rounded(bx, by, bw, 5, 2, elevated);
    if (pct > 0.01) rounded(bx, by, (int)(bw * pct) > 5 ? (int)(bw * pct) : 5, 5, 2, accent);
  char tc[20], td[20];
  time_string(cur, tc, sizeof(tc));
  time_string(len, td, sizeof(td));
  label(playing_radio ? "AO VIVO" : tc, bx, by + 12, 10, muted, 76);
    label(playing_radio ? "FM" : td, bx + bw - 48, by + 12, 10, muted, 48);
  }

  int tile_top = blade ? hy + hh + 10 : 200;
  if (blade && !home_edit_mode) {
    bool chat_focus = home_top_focus == 3;
    rounded_gradient(14,tile_top,612,42,10,mix(panel,accent,0.16f),panel);
    rounded_outline(14,tile_top,612,42,10,chat_focus ? accent : mix(panel,accent,0.34f));
    if (chat_focus) rounded_outline(13,tile_top-1,614,44,11,accent);
    int cx=39, cy=tile_top+21;
    for (int d=-8;d<=8;d++) {
      int w = (8-abs(d))*(8-abs(d))/10;
      rect(cx-w,cy+d,2*w+1,1,accent);
    }
    fill_circle(cx+8,cy-8,2,accent);
    label("K IA",59,tile_top+12,16,textc,50);
    rect(110,tile_top+11,1,20,muted);
    label("Pergunte sobre músicas, filmes ou qualquer assunto",125,tile_top+14,13,chat_focus?textc:muted,427);
    label("B  Abrir",558,tile_top+13,13,accent,65);
    tile_top += 50;
  }
  int gap = 8;
  int gw = blade ? (W - 28 - (HOME_BLADE_COLUMNS - 1) * gap) / HOME_BLADE_COLUMNS : 116;
  int gh = blade ? (468 - tile_top - gap) / 2 : 112;
  int first = blade ? fi / HOME_BLADE_PAGE_SIZE * HOME_BLADE_PAGE_SIZE : 0;
  int end = blade ? first + HOME_BLADE_PAGE_SIZE : HOME_HUB_COUNT;
  if (end > count) end = count;
  int slide_y = 0;
  if (blade && !preview_mode) {
    static int previous_first = -1, direction;
    static Uint32 slide_started;
    Uint32 ticks = SDL_GetTicks();
    if (first != previous_first) {
      direction = first > previous_first ? 1 : -1;
      if (previous_first >= 0) {
        slide_started = ticks;
        ui_anim_kick(160);
      }
      previous_first = first;
    }
    Uint32 elapsed = ticks - slide_started;
    if (slide_started && elapsed < 160)
      slide_y = direction * (int)(10 * (160 - elapsed) / 160);
  }
  for (int tile = first; tile < end; tile++) {
    int i = blade ? blade_hub_item(tile) : tile;
    int col = blade ? (tile - first) % HOME_BLADE_COLUMNS : tile % HOME_HUB_COLUMNS;
    int row = blade ? (tile - first) / HOME_BLADE_COLUMNS : tile / HOME_HUB_COLUMNS;
    int tx = 14 + col * (gw + gap);
    int ty = tile_top + row * (gh + gap) + slide_y;
    bool foc = (tile == fi) && (!blade || home_top_focus == 0);
    bool editing = blade && home_edit_mode;
    bool grabbed = editing && foc && home_edit_grabbed;
    if (grabbed) {
      rounded(tx, ty, gw, gh, r, accent);
      rounded_outline(tx, ty, gw, gh, r, textc);
      rounded_outline(tx + 1, ty + 1, gw - 2, gh - 2, r - 1, textc);
    } else if (foc && !editing) {
      rounded(tx, ty, gw, gh, r, accent);
    } else {
      panel_card(tx, ty, gw, gh, r);
      if (editing) {
        rounded_outline(tx, ty, gw, gh, r, foc ? accent : alpha(accent, 110));
        if (foc) rounded_outline(tx + 1, ty + 1, gw - 2, gh - 2, r - 1, accent);
      }
    }
    bool is_hid = (i >= 0 && i < 32 && (home_hidden_mask & (1u << i)));
    SDL_Color fg = (grabbed || (foc && !editing)) ? accent_fg : (is_hid ? dim : textc);
    SDL_Color sfg = (grabbed || (foc && !editing)) ? alpha(accent_fg, 200) : (is_hid ? dim : muted);
    SDL_Color ic = (grabbed || (foc && !editing)) ? accent_fg : (is_hid ? dim : accent);
    int ix = tx + 12;
    int iy = ty + 12;
    home_app_icon(i, ix, iy, ic);
    if (editing) {
      label(grabbed ? "MOVER" : (is_hid ? "OCULTO" : "< >"), tx + gw - 52, ty + 12, 9, grabbed ? accent_fg : accent, 44);
    } else if (is_hid) {
      label("OCULTO", tx + gw - 50, ty + 12, 9, dim, 42);
    }
    if (blade) {
      label(i == 8 ? "Wi-Fi" : hub_names[i], tx + 12, ty + gh - 47, 15, fg, gw - 24);
      label(grabbed ? tr("Use DIR para mover") : hub_subs[i], tx + 12, ty + gh - 25, 11, sfg, gw - 24);
    } else {
      label(i == 8 ? "Wi-Fi" : hub_names[i], tx + 12, ty + 62, 13, fg, gw - 24);
      label(hub_subs[i], tx + 12, ty + 84, 10, sfg, gw - 24);
    }
  }

  if (blade && home_edit_mode) {
    const FooterHint edit_hints[] = {
        {"DIR", home_edit_grabbed ? "Mover" : "Escolher"},
        {"B", home_edit_grabbed ? "Soltar" : "Segurar"},
        {"X", "Restaurar"},
        {"A", "Concluir"}};
    footer_hints(edit_hints, 4);
  } else {
    const FooterHint home_hints[] = {
        {"DIR", "Navegar"}, {"B", "Abrir"}, {"X", "Clima"}, {"SELECT", "Blocos / Opções"}};
    footer_hints(home_hints, 4);
  }
}

static void draw_home(void) {
  if (ui_style != KP_STYLE_ORIGINAL) {
    draw_home_redesigned();
    return;
  }
  backdrop();
  draw_header(tr("DASHBOARD"));
  /* Hero: weather-reactive greeting + fun suggestion when Weather is ON; default copy when OFF. */
  char w_head[96] = "", w_sub[160] = "";
  if (weather_home_hero_copy(w_head, sizeof(w_head), w_sub, sizeof(w_sub))) {
    label(w_head, 18, 44, 23, textc, 386);
    label(w_sub, 18, 77, 12, muted, 386);
  } else {
    const char *h1 = tr("Seu som."), *h2 = tr("Sua tela.");
    label(h1, 18, 42, 26, textc, 220);
    label(h2, 18 + (int)measure(h1, 26) + 8, 42, 26, muted, 220);
    label(tr("Músicas, vídeos, rádios e TV ao vivo num player só."), 18, 77, 12,
          muted, 386);
  }
  if (home_layout_inverted)
    draw_home_weather_widget();
  else
    draw_home_mini_player();
  const char *names[HOME_ORIGINAL_COUNT] = {
      tr("Músicas e Vídeos"), tr("Arquivos"), tr("Rádio Online"), "Podcasts", "IPTV",
      tr("Notícias"), tr("Casa Smart"), tr("Clima"), tr("Wi-Fi"), tr("Opções")};
  const char *desc[HOME_ORIGINAL_COUNT] = {
      tr("Áudio, vídeo e letras"), tr("Raiz, .sh e 7-Zip"), tr("Estações do mundo"),
      tr("Feeds e episódios"), tr("Canais ao vivo"), tr("Notícias e placar"),
      tr("Luzes e sensores"), "Open-Meteo", tr("Transferência"), tr("Ajustes do app")};
  const char *tags[HOME_ORIGINAL_COUNT] = {
      tr("LRC & TV"), tr("Pastas"), tr("Ao vivo"), "RSS", "IPTV",
      tr("Brasil"), "Tuya", tr("Tempo"), "LAN", tr("Config")};
  static const int tile_sprite_col[HOME_ORIGINAL_COUNT] = {0, 2, 3, -3, 4, -1, -2, -1, -4, -5};
  const int tile_width = 116, tile_step = 124;
  int focused_tile = dash_focus % HOME_ORIGINAL_COUNT;
  static float home_aura_x = -1.0f, home_aura_y = -1.0f;
  float target_ax = (float)(14 + (focused_tile % HOME_ORIGINAL_COLUMNS) * tile_step);
  float target_ay = (float)(102 + (focused_tile / HOME_ORIGINAL_COLUMNS) * 112);
  if (preview_mode || home_aura_x < 0.0f) {
    home_aura_x = target_ax;
    home_aura_y = target_ay;
  } else {
    home_aura_x += (target_ax - home_aura_x) * 0.34f;
    home_aura_y += (target_ay - home_aura_y) * 0.34f;
    if (fabsf(target_ax - home_aura_x) > 0.6f || fabsf(target_ay - home_aura_y) > 0.6f)
      ui_anim_kick(160);
  }
  float home_pulse = preview_mode ? 0.5f : (0.5f + 0.5f * sinf((float)SDL_GetTicks() * 0.0055f));
  glow_rect((int)lroundf(home_aura_x), (int)lroundf(home_aura_y) - 2, tile_width, 102, 15,
            alpha(accent, (int)(185.0f + home_pulse * 70.0f)), 6);
  for (int i = 0; i < HOME_ORIGINAL_COUNT; i++) {
    int x = 14 + (i % HOME_ORIGINAL_COLUMNS) * tile_step;
    bool focus = i == focused_tile;
    int lift = (focus && !preview_mode) ? -2 : 0;
    int y = 102 + (i / HOME_ORIGINAL_COLUMNS) * 112 + lift;
    rounded_gradient(x + (focus ? 2 : 1), y + (focus ? 2 : 1), tile_width - (focus ? 4 : 2),
                     102 - (focus ? 4 : 2), focus ? 13 : 14,
                     mix(elevated, accent, focus ? (0.22f + home_pulse * 0.06f) : 0.10f), panel);
    if (focus) {
      SDL_Color fc = mix(accent, textc, home_pulse * 0.14f);
      rounded_outline(x, y, tile_width, 102, 15, fc);
      rounded_outline(x + 1, y + 1, tile_width - 2, 100, 14, fc);
    } else {
      rounded_outline(x, y, tile_width, 102, 15, hairline());
    }
    rounded(x + 10, y + 12, 34, 34, 10, alpha(bg, 165));
    rounded_outline(x + 9, y + 11, 36, 36, 11, mix(panel, textc, 0.10f));
    if (tile_sprite_col[i] == -3) {
      /* Dedicated Microphone icon for Podcasts */
      int mx = x + 27, my = y + 25;
      rounded(mx - 4, my - 9, 8, 13, 4, accent);
      ring(mx, my + 1, 7, 5, accent);
      rect(mx - 1, my + 7, 2, 4, accent);
      rect(mx - 5, my + 11, 10, 2, accent);
    } else if (tile_sprite_col[i] == -1 && i == 5) {
      /* News icon */
      int ix = x + 16, iy = y + 19;
      rounded_outline(ix, iy, 22, 20, 4, accent);
      rounded_outline(ix + 1, iy + 1, 20, 18, 3, accent);
      rect(ix + 4, iy + 5, 7, 6, accent);
      rect(ix + 13, iy + 5, 5, 2, accent);
      rect(ix + 13, iy + 9, 5, 2, accent);
      rect(ix + 4, iy + 13, 14, 2, mix(accent, textc, 0.25f));
    } else if (tile_sprite_col[i] == -2) {
      /* Smart Home bulb icon */
      int cx = x + 27, cy = y + 26;
      ring(cx, cy, 8, 6, accent);
      rect(cx - 4, cy + 7, 8, 3, accent);
      rect(cx - 3, cy + 11, 6, 2, mix(accent, textc, 0.3f));
      rect(cx - 1, cy - 3, 2, 5, accent);
    } else if (tile_sprite_col[i] == -1 && i == 7) {
      /* Weather cloud/sun icon */
      int wx = x + 15, wy = y + 18;
      ring(wx + 16, wy + 7, 5, 3, accent);
      rounded(wx + 2, wy + 10, 18, 8, 4, accent);
      fill_circle(wx + 8, wy + 10, 5, accent);
    } else if (tile_sprite_col[i] == -4) {
      /* Wi-Fi arcs icon */
      int fx = x + 27, fy = y + 20;
      for (int band = 0; band < 3; band++) {
        int span = 22 - band * 6;
        rounded_outline(fx - span / 2, fy + band * 5, span, 6, 3, accent);
      }
      fill_circle(fx, fy + 16, 2, accent);
    } else if (tile_sprite_col[i] == -5) {
      /* Settings sliders icon */
      for (int r = 0; r < 3; r++) {
        int sy = y + 20 + r * 8;
        rect(x + 17, sy, 20, 2, accent);
        fill_circle(x + (r == 1 ? 30 : 23), sy + 1, 3, accent);
      }
    } else if (tile_sprite_col[i] >= 0 &&
               kp_sprite(KP_SPR_CATEGORIES, tile_sprite_col[i], x + 14, y + 16, 26, 26)) {
      /* sprite drawn */
    } else {
      icon(i == 1 ? 2 : i == 4 ? 1 : 0, x + 15, y + 17, 24, accent);
    }
    label(tags[i], x + 49, y + 15, 9, accent, tile_width - 66);
    int arrow_shift = (focus && !preview_mode) ? (int)(home_pulse * 2.0f) : 0;
    tile_arrow(x + tile_width - 17 + arrow_shift, y + 13 - arrow_shift, focus ? accent : dim);
    label(names[i], x + 9, y + 55, 13, textc, tile_width - 18);
    label(desc[i], x + 9, y + 78, 10, muted, tile_width - 18);
  }
  /* Bottom large section: Weather (default) or Full Player (inverted). */
  if (home_layout_inverted)
    draw_home_player_large();
  else
    draw_home_weather_large();
  const FooterHint hints[] = {{"DIR", "Navegar"}, {"B", "Abrir"}, {"X", "Clima"}, {"SELECT", "Opções"}};
  footer_hints(hints, 4);
}
static void draw_menu(void) {
  if (menu_search_kb) {
    draw_menu_search_keyboard();
    return;
  }
  backdrop();
  draw_header(locations_view ? tr("ARQUIVOS")
              : category == 2 ? tr("VÍDEOS")
              : category == 1 ? tr("MÚSICAS")
                              : tr("MÚSICAS E VÍDEOS"));
  panel_card(14, 38, 612, 66, 14);
  icon(2, 26, 48, 22, accent);
  label(favorites_view   ? tr("Minhas favoritas")
        : locations_view   ? tr("Escolha o local das suas mídias")
        : automatic_view ? (is_archr_system ? "Pastas: /storage/roms/bgmusic e videos"
                                            : tr("Pastas: /roms(2)/bgmusic e /roms(2)/videos"))
                         : folder,
        58, 47, 16, textc, 430);
  if (!locations_view) {
    char count[80];
    snprintf(count, sizeof(count), tr("%d / %d itens"), total ? selected + 1 : 0, total);
    label(count, 496, 50, 12, muted, 118);
  }
  const char *tabs[] = {tr("Todos"), tr("Músicas"), tr("Vídeos")};
  for (int i = 0; i < 3; i++) {
    pill(26 + i * 96, 75, 88, 23, i == category);
    centered(tabs[i], 26 + i * 96, 80, 88, 13, i == category ? bg : muted);
  }
  if (!locations_view) {
    char sbadge[96];
    if (menu_search[0])
      snprintf(sbadge, sizeof(sbadge), "Busca: %.24s  (L1 / R1 limpa)", menu_search);
    else
      snprintf(sbadge, sizeof(sbadge), "L1 • Pesquisar digitando");
    rounded(322, 75, 290, 23, 10, menu_search[0] ? alpha(accent, 42) : elevated);
    centered(sbadge, 326, 80, 282, 11, menu_search[0] ? accent : muted);
  }
  if (locations_view) {
    for (int i = 0; i < LOCATION_COUNT; i++) {
      int y = 112 + i * 59;
      bool focus = i == location_selected;
      card(14, y, 612, 53, 11, focus, panel);
      icon(2, 28, y + 14, 26, focus ? accent : muted);
      label(tr(location_names[i]), 68, y + 7, 19, textc, 410);
      label(location_paths[i], 68, y + 32, 12, muted, 410);
      label(location_available[i] ? tr("Abrir") : tr("Indisponível"), 494,
            y + 18, 13, location_available[i] ? accent : dim, 118);
    }
    const FooterHint hints[] = {{"DIR", "Mover"}, {"B", "Abrir"}, {"A", "Voltar"}, {"Y", "Atualizar"}};
    footer_hints(hints, 4);
    return;
  }
  if (selected < offset)
    offset = selected;
  if (selected >= offset + 7)
    offset = selected - 6;
  for (int row = 0; row < 7 && offset + row < total; row++) {
    int i = offset + row, y = 112 + row * 47;
    Item *it = &items[i];
    bool focus = i == selected;
    card(14, y, 612, 43, 10, focus, panel);
    icon(it->dir                ? 2
         : audio_file(it->name) ? 0
                                : 1,
         28, y + 10, 22,
         it->dir ? accent
         : focus ? accent
                 : muted);
    label(it->name, 64, y + 5, 17, textc, 444);
    char s[48];
    if (it->dir)
      snprintf(s, sizeof(s), "%s", tr("Pasta"));
    else
      size_string(it->size, s, sizeof(s));
    label(s, 520, y + 13, 13, muted, 94);
    if (!it->dir && !audio_file(it->name)) {
      char full_vp[PATH_MAX];
      if (it->path && it->path[0]) snprintf(full_vp, sizeof(full_vp), "%s", it->path);
      else snprintf(full_vp, sizeof(full_vp), "%.2047s/%.2047s", folder, it->name);
      long long wh_pos = kp_wh_find_ms(full_vp, NULL);
      if (wh_pos >= 5000) {
        char wt[32], wlbl[64];
        time_string(wh_pos, wt, sizeof(wt));
        snprintf(wlbl, sizeof(wlbl), "Vídeo  •  Continuar em %s", wt);
        label(wlbl, 64, y + 25, 11, accent, 420);
      } else {
        label(tr("Vídeo"), 64, y + 25, 11, dim, 400);
      }
    } else {
      label(it->dir                ? tr("Explorar pasta")
            : audio_file(it->name) ? tr("Áudio")
                                   : tr("Vídeo"),
            64, y + 25, 11, dim, 400);
    }
  }
  if (!total) {
    centered(menu_search[0] ? "Nenhum item encontrado para a pesquisa"
             : folder_error[0] ? folder_error : tr("Nenhuma mídia neste filtro"),
             14, 224, 612, 22, textc);
    centered(menu_search[0] ? "Pressione R1 para limpar a busca ou L1 para editar."
                            : ab_hint(tr("A volta. Esquerda/direita muda o filtro. Y atualiza.")),
             14, 264, 612, 14, muted);
  }
  const FooterHint hints[] = {{"DIR", "Navegar"}, {"B", "Abrir"}, {"L1", "Buscar"}, {"Y", "Atualizar"}, {"A", "Voltar"}};
  footer_hints(hints, 5);
}
/* Aligned audio screen: one album card, one switchable pane, one transport. */
static void music_lines(const char *text, int x, int y, int width, int size,
                        int step, int maxlines, SDL_Color c, bool center) {
  char copy[2048], line[2048] = "";
  snprintf(copy, sizeof(copy), "%s", text);
  char *save = NULL, *word = strtok_r(copy, " ", &save);
  int row = 0;
  while (word && row < maxlines) {
    char candidate[4096];
    snprintf(candidate, sizeof(candidate), "%s%s%s", line, *line ? " " : "",
             word);
    if (*line && measure(candidate, size) > width) {
      if (row == maxlines - 1) {
        size_t n = strlen(line);
        if (n + 5 < sizeof(line))
          memcpy(line + n, " …", 5);
        word = NULL;
      }
      if (center)
        centered(line, x, y + row * step, width, size, c);
      else
        label(line, x, y + row * step, size, c, width);
      row++;
      if (!word)
        return;
      snprintf(line, sizeof(line), "%s", word);
    } else
      snprintf(line, sizeof(line), "%.2047s", candidate);
    word = strtok_r(NULL, " ", &save);
  }
  if (*line && row < maxlines) {
    if (center)
      centered(line, x, y + row * step, width, size, c);
    else
      label(line, x, y + row * step, size, c, width);
  }
}
static int queue_offset = 0;
static void draw_audio_rows(bool files) {
  int count = files ? music_total : queue_count;
  int *cursor = files ? &music_selected : &queue_selected;
  int *scroll = files ? &music_offset : &queue_offset;
  if (count && *cursor >= count)
    *cursor = count - 1;
  if (*cursor < *scroll)
    *scroll = *cursor;
  if (*cursor >= *scroll + 5)
    *scroll = *cursor - 4;
  if (!count) {
    centered(tr(files ? "Pasta sem músicas" : "Fila vazia"), 274, 204, 336, 18,
             textc);
    return;
  }
  for (int row = 0; row < 5 && *scroll + row < count; row++) {
    int i = *scroll + row, y = 126 + row * 46;
    bool focus = i == *cursor;
    const char *path = files ? music_entries[i].name : queue_paths[i];
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    bool dir = files && music_entries[i].dir;
    char full[PATH_MAX];
    if (files) {
      if (snprintf(full, sizeof(full), "%s/%s", music_folder, path) >=
          (int)sizeof(full))
        full[0] = 0;
    } else
      snprintf(full, sizeof(full), "%s", path);
    bool playing = !dir && !strcmp(full, current_path);
    card(272, y, 340, 41, 8, focus, panel);
    if (dir)
      icon(2, 282, y + 12, 18, accent);
    else if (playing) {
      float et = preview_mode ? 0.5f : (float)SDL_GetTicks() * 0.008f;
      int h1 = 6 + (int)(fabsf(sinf(et * 1.1f)) * 12.0f);
      int h2 = 6 + (int)(fabsf(sinf(et * 1.7f + 1.3f)) * 14.0f);
      int h3 = 6 + (int)(fabsf(sinf(et * 1.4f + 2.6f)) * 11.0f);
      rect(284, y + 29 - h1, 3, h1, accent);
      rect(289, y + 29 - h2, 3, h2, accent);
      rect(294, y + 29 - h3, 3, h3, accent);
    } else
      triangle(285, y + 12, 14, muted);
    label(playing ? title : base, 310, y + 6, 14, playing ? accent : textc,
          284);
    label(dir       ? tr("Pasta")
          : playing ? tr("Em reprodução")
                    : ab_hint(tr("B  Reproduzir")),
          310, y + 25, 10, muted, 280);
  }
}
#include "transport.h"
static void draw_music_redesigned(void) {
  player_backdrop(cover_texture, cover_tint);
  draw_header(tr("Músicas"));
  int r = (ui_style == KP_STYLE_HIFI) ? 6 : (ui_style == KP_STYLE_EDITORIAL) ? 8 : (ui_style == KP_STYLE_CINEMA) ? 12 : 10;
  bool on = active && !paused;

  /* Artwork and track details share the width of the next-track card. */
  panel_card(14, 52, 236, 236, r);
  art(19, 57, 226);
  char spec_l[48], spec_r[32];
  int display_qcount = playing_youtube ? yt_queue_size() : queue_count;
  int display_qsel = playing_youtube ? yt_queue_index() : queue_selected;
  snprintf(spec_l, sizeof(spec_l), "Faixa %d/%d", display_qcount > 0 ? (display_qsel + 1) : 0, display_qcount);
  if (media_bitrate_kbps)
    snprintf(spec_r, sizeof(spec_r), "%u kbps", media_bitrate_kbps);
  else
    snprintf(spec_r, sizeof(spec_r), "%.16s", media_format[0] ? media_format : "AUDIO");
  label(spec_l, 20, 312, 13, muted, 130);
  label(spec_r, 158, 312, 13, muted, 90);
  const int controls_top = 361, controls_bottom = 468;
  panel_card(14, controls_top, 236, controls_bottom - controls_top, r);
  label(tr("Próxima música"), 30, controls_top + 11, 13, accent, 204);
  const char *next_song = tr("Fim da fila");
  if (active && repeat_mode == 1) {
    next_song = title[0] ? title : media_name;
  } else if (playing_youtube && yt_queue_size() > 1 && yt_queue_index() >= 0 && yt_queue_index() < yt_queue_size()) {
    next_song = shuffle_enabled ? tr("Faixa aleatória") : yt_queue_title((yt_queue_index() + 1) % yt_queue_size());
  } else if (queue_index >= 0 && queue_index < queue_count) {
    if (shuffle_enabled && (queue_count > 1 || repeat_mode == 2)) {
      next_song = tr("Faixa aleatória");
    } else if (queue_index + 1 < queue_count || repeat_mode == 2) {
      const char *path = queue_paths[(queue_index + 1) % queue_count];
      const char *name = strrchr(path, '/');
      next_song = name ? name + 1 : path;
    }
  }
  label(next_song, 30, controls_top + 34, 17, textc, 204);
  visualizer(30, controls_bottom - 40, 204, 26, 16, on);

  /* Right Info + Lyrics/Queue + Progress + Transport */
  int rx = 258, rw = 360;
  char kicker[96];
  if (media_bitrate_kbps)
    snprintf(kicker, sizeof(kicker), "%s • %u kbps • %.36s", media_format, media_bitrate_kbps,
             album[0] ? album : tr("Áudio local"));
  else
    snprintf(kicker, sizeof(kicker), "%s • %.40s", media_format, album[0] ? album : tr("Áudio local"));
  label(kicker, rx, 62, 10, accent, 210);

  /* Compact top-right tabs (Letras / Fila / Pasta) */
  const char *tabs[] = {tr("Letras"), tr("Fila"), tr("Pasta")};
  for (int i = 0; i < 3; i++) {
    int tx = rx + 216 + i * 48;
    bool at = (i == audio_panel);
    rounded(tx, 58, 44, 20, 4, at ? accent : elevated);
    if (!at) rounded_outline(tx, 58, 44, 20, 4, hairline());
    centered(tabs[i], tx, 62, 44, 9, at ? accent_fg : muted);
  }

  label(title[0] ? title : tr("Pronto para dar o play"), rx, 80, 27, textc, rw);
  label(artist[0] ? artist : tr("Artista não informado"), rx, 111, 17, muted, rw);

  /* Center Lyrics / Queue Pane bounded by crisp hairlines */
  rect(rx, 138, rw, 1, hairline());
  rect(rx, 294, rw, 1, hairline());
  if (audio_panel == 0) {
    if (lyric_count) {
      int i = current_lyric();
      if (i < 0) {
        label(tr("Aguardando a letra..."), rx, 206, 15, textc, rw);
      } else {
        if (i > 0) label(lyrics[i - 1].text, rx, 160, 12, muted, rw);
        music_lines(lyrics[i].text, rx, 196, rw, 19, 23, 2, textc, false);
        if (i + 1 < lyric_count) label(lyrics[i + 1].text, rx, 254, 12, muted, rw);
      }
    } else if (plain_count) {
      for (int row = 0; row < 4 && plain_scroll + row < plain_count; row++)
        label(plain_lyrics[plain_scroll + row], rx, 152 + row * 34, 13, textc, rw);
    } else {
      label(tr("Letras sincronizadas (.lrc) prontas"), rx, 196, 15, textc, rw);
      label(tr("Use um .lrc com o mesmo nome do áudio."), rx, 224, 11, muted, rw);
    }
  } else {
    bool yt_q = (audio_panel == 1 && playing_youtube && yt_queue_size() > 0);
    int count = (audio_panel == 2) ? music_total : yt_q ? yt_queue_size() : queue_count;
    int *cursor = (audio_panel == 2) ? &music_selected : &queue_selected;
    int *scroll = (audio_panel == 2) ? &music_offset : &queue_offset;
    if (count && *cursor >= count) *cursor = count - 1;
    if (*cursor < *scroll) *scroll = *cursor;
    if (*cursor >= *scroll + 4) *scroll = *cursor - 3;
    for (int row = 0; row < 4 && *scroll + row < count; row++) {
      int idx = *scroll + row;
      int ry = 148 + row * 34;
      bool foc = (idx == *cursor);
      const char *base;
      if (yt_q) {
        base = yt_queue_title(idx);
      } else {
        const char *p = (audio_panel == 2) ? music_entries[idx].name : queue_paths[idx];
        base = strrchr(p, '/');
        base = base ? base + 1 : p;
      }
      if (foc) rounded(rx, ry, rw, 28, 5, accent);
      char rowbuf[128];
      snprintf(rowbuf, sizeof(rowbuf), "%02d • %.80s", idx + 1, base);
      label(rowbuf, rx + 10, ry + 7, 12, foc ? accent_fg : textc, rw - 20);
    }
  }

  /* Progress bar + times */
  long long len = duration_ms(), cur = now_ms();
  double pct = (len > 0) ? fmax(0.0, fmin(1.0, (double)cur / (double)len)) : 0.0;
  rounded(rx, 317, rw, 5, 2, elevated);
  if (pct > 0.01) rounded(rx, 317, (int)(rw * pct) > 5 ? (int)(rw * pct) : 5, 5, 2, accent);
  char tc[20], td[20];
  time_string(cur, tc, sizeof(tc));
  time_string(len, td, sizeof(td));
  label(tc, rx, 330, 12, muted, 64);
  label(td, rx + rw - 44, 330, 12, muted, 44);

  int transport_w = (rw - 12) / 3;
  for (int i = 0; i < 3; i++) {
    int x = rx + i * (transport_w + 6);
    bool primary = i == 1;
    rounded(x, controls_top, transport_w, 52, 9, primary ? accent : elevated);
    if (!primary) rounded_outline(x, controls_top, transport_w, 52, 9, hairline());
    transport_icon(x + transport_w / 2, controls_top + 26,
                   i == 0 ? KP_PREV : i == 2 ? KP_NEXT : on ? KP_PAUSE : KP_PLAY,
                   primary ? accent_fg : textc);
  }

  const char *controls[] = {"−10 s", "+10 s", tr("Aleatório"),
                            repeat_mode == 1 ? tr("Faixa") : repeat_mode == 2 ? tr("Fila") : tr("Repetir"),
                            tr("Favorito")};
  for (int i = 0; i < 5; i++) {
    int x = rx + i * 73;
    bool focus = audio_panel == 0 && music_control_focus == i;
    bool selected = (i == 2 && shuffle_enabled) || (i == 3 && repeat_mode) ||
                    (i == 4 && active && is_favorite_path(current_path));
    rounded(x, controls_bottom - 45, 68, 45, 8, focus ? accent : elevated);
    if (selected && !focus) rounded_outline(x, controls_bottom - 45, 68, 45, 8, accent);
    centered(controls[i], x, controls_bottom - 30, 68, 13, focus ? accent_fg : selected ? accent : textc);
  }
  if (audio_panel == 0 && music_control_focus >= 0) {
    const FooterHint music_hints[] = {
        {"DIR", "Selecionar"}, {"B", "Aplicar"}, {"A", "Voltar"}};
    footer_hints(music_hints, 3);
  } else {
    const FooterHint music_hints[] = {
        {"B", "Tocar"}, {"X", "Aba"}, {"L2", "Loop A-B"}, {"FN", "Visualiz."}, {"Y", "Controles"}};
    footer_hints(music_hints, 5);
  }
}

static void draw_music(void) {
  if (ui_style != KP_STYLE_ORIGINAL) {
    draw_music_redesigned();
    return;
  }
  player_backdrop(cover_texture, cover_tint);
  draw_header(tr("MÚSICAS"));
  panel_card(16, 46, 232, 320, 16);
  art(70, 58, 124);
  music_lines(title, 28, 192, 208, 17, 20, 2, textc, true);
  centered(artist[0] ? artist : tr("Artista não informado"), 28, 236, 208, 12,
           accent);
  centered(album[0] ? album : tr("Áudio local"), 28, 253, 208, 11, muted);
  visualizer(36, 272, 192, 18, 30, active && !paused);
  rect(28, 298, 208, 1, hairline());
  char size[40], duration[32], detail[128];
  media_ui_format_filesize(media_size_bytes, media_size_known, size,
                           sizeof(size));
  time_string(duration_ms(), duration, sizeof(duration));
  snprintf(detail, sizeof(detail), "%s  •  %s  •  %s", media_format, size,
           duration);
  label(detail, 28, 307, 11, textc, 208);
  if (media_sample_rate || media_channels || media_bitrate_kbps) {
    char rate_text[32], channel_text[32], bitrate_text[32];
    snprintf(rate_text, sizeof(rate_text), media_sample_rate
                                                ? "%.1f kHz"
                                                : "-- kHz",
             media_sample_rate / 1000.0);
    snprintf(channel_text, sizeof(channel_text), "%u %s",
             media_channels, tr("canais"));
    snprintf(bitrate_text, sizeof(bitrate_text), "%u kbps",
             media_bitrate_kbps);
    snprintf(detail, sizeof(detail), "%s  •  %s", rate_text, channel_text);
    label(detail, 28, 329, 11, muted, 208);
    label(bitrate_text, 28, 348, 11, accent, 208);
  } else
    label(tr("Analisando dados técnicos..."), 28, 330, 11, muted, 208);
  panel_card(260, 46, 364, 320, 16);
  const char *tabs[] = {tr("Letras"), tr("Fila"), tr("Pasta")};
  for (int i = 0; i < 3; i++) {
    int x = 272 + i * 114;
    pill(x, 58, 108, 28, i == audio_panel);
    centered(tabs[i], x + 4, 65, 100, 14, i == audio_panel ? bg : muted);
  }
  if (audio_panel == 0) {
    label(lyric_count   ? tr("LETRAS SINCRONIZADAS")
          : plain_count ? tr("LETRAS EMBUTIDAS")
                        : tr("LETRAS"),
          276, 101, 10, accent, 328);
    if (lyric_count) {
      int i = current_lyric();
      if (i < 0)
        centered(tr("Aguardando a letra..."), 278, 209, 328, 17, muted);
      else {
        if (i > 0)
          music_lines(lyrics[i - 1].text, 278, 139, 328, 14, 20, 2, muted,
                      true);
        music_lines(lyrics[i].text, 278, 204, 328, 20, 25, 2, textc, true);
        if (i + 1 < lyric_count)
          music_lines(lyrics[i + 1].text, 278, 281, 328, 14, 20, 2, muted,
                      true);
      }
    } else if (plain_count) {
      for (int row = 0; row < 5 && plain_scroll + row < plain_count; row++)
        label(plain_lyrics[plain_scroll + row], 278, 133 + row * 42, 14, textc,
              328);
    } else {
      centered(tr("Letras indisponíveis"), 278, 194, 328, 18, textc);
      music_lines(tr("Use um .lrc com o mesmo nome do áudio."), 278, 237, 328,
                  13, 21, 2, muted, true);
    }
  } else {
    if (audio_panel == 2)
      label(music_folder, 276, 101, 12, muted, 328);
    else {
      char s[96];
      snprintf(s, sizeof(s), "%d faixas  •  Y Remover  •  L2/R2 Mover", queue_count);
      label(s, 276, 101, 11, muted, 340);
    }
    draw_audio_rows(audio_panel == 2);
  }
  draw_music_transport();
}

static void refresh_video_texture(void) {
  pthread_mutex_lock(&video.mutex);
  if (video.ready && video.pixels) {
    if (!video_texture || texture_w != (int)video.width ||
        texture_h != (int)video.height) {
      if (video_texture)
        SDL_DestroyTexture(video_texture);
      texture_w = video.width;
      texture_h = video.height;
      video_texture =
          SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB888,
                            SDL_TEXTUREACCESS_STREAMING, texture_w, texture_h);
    }
    if (video_texture)
      SDL_UpdateTexture(video_texture, NULL, video.pixels, video.pitch);
  }
  pthread_mutex_unlock(&video.mutex);
}

static void draw_video(void) {
  begin_full_screen_pass();
  color((SDL_Color){0, 0, 0, 255});
  SDL_RenderClear(renderer);
  refresh_video_texture();
  int vw = display_adaptive_active ? dev_w : W;
  int vh = display_adaptive_active ? dev_h : H;
  if (video_texture) {
    double scale = fit == 1
                       ? fmax((double)vw / texture_w, (double)vh / texture_h)
                       : fmin((double)vw / texture_w, (double)vh / texture_h);
    SDL_Rect r = {(vw - (int)(texture_w * scale)) / 2,
                  (vh - (int)(texture_h * scale)) / 2, (int)(texture_w * scale),
                  (int)(texture_h * scale)};
    if (fit == 2)
      r = (SDL_Rect){0, 0, vw, vh};
    SDL_RenderCopy(renderer, video_texture, NULL, &r);
  }
  begin_ui_pass();
  uint32_t now_t = SDL_GetTicks();
  if (!video_texture) {
    centered(preview_mode ? tr("PRÉVIA DA INTERFACE")
                          : (playing_youtube_video ? "Conectando ao YouTube..." :
                             playing_iptv ? "Conectando transmissão..." : tr("Carregando vídeo...")),
             16, 210, 608, 22, (SDL_Color){225, 230, 240, 255});
    if (!preview_mode) {
      centered(media_name, 40, 246, 560, 14, muted);
    }
  }

  /* Center auto-fading HUD action toast (seek, speed, fit, brightness, A-B loop, lock) */
  if (video_hud_toast[0] && now_t < video_hud_toast_until) {
    uint32_t rem = video_hud_toast_until - now_t;
    int a_val = rem < 300u ? (int)((rem * 235u) / 300u) : 235;
    if (a_val > 12) {
      rounded(180, 184, 280, 48, 16, (SDL_Color){10, 14, 22, (Uint8)a_val});
      rounded_outline(180, 184, 280, 48, 16, alpha(accent, a_val));
      centered(video_hud_toast, 192, 198, 264, 17, alpha(textc, a_val));
    }
  }

  /* Control Lock minimal banner */
  if (video_locked) {
    if (now_t < osd_until) {
      rounded(152, 22, 336, 34, 14, (SDL_Color){10, 14, 22, 220});
      rounded_outline(152, 22, 336, 34, 14, accent);
      centered("CONTROLES TRAVADOS  •  X ou SELECT destrava", 160, 31, 320, 12, accent);
    }
    return;
  }

  if (show_osd && (now_t < osd_until || paused || preview_mode)) {
    update_status();
    /* Top cinematic gradient scrim */
    for (int s = 0; s < 14; s++) {
      int sa = 215 - s * 15;
      if (sa < 0) sa = 0;
      rect(0, s * 6, 640, 6, (SDL_Color){4, 7, 12, (Uint8)sa});
    }
    /* Source badge + Title + Resolution + Clock/Battery/Sleep */
    const char *src_tag = playing_news_video ? "NOTÍCIAS"
                        : playing_iptv       ? "IPTV"
                                             : "VÍDEO";
    rounded(16, 12, 74, 22, 9, accent);
    centered(src_tag, 16, 16, 74, 10, bg);
    label(media_name[0] ? media_name : tr("Vídeo"), 100, 12, 17, textc, 332);

    char meta_right[96];
    if (texture_w > 0 && texture_h > 0) {
      snprintf(meta_right, sizeof(meta_right), "%dx%d  •  %.2fx", texture_w, texture_h, rate);
    } else {
      snprintf(meta_right, sizeof(meta_right), "%.2fx  •  Brilho %d%%", rate, kp_hw_brightness_pct);
    }
    label(meta_right, 100, 36, 11, muted, 260);

    if (sleep_choice > 0 && sleep_end > 0) {
      uint32_t srem = (int32_t)(sleep_end - now_t) > 0 ? (sleep_end - now_t) : 0;
      char sbuf[24];
      snprintf(sbuf, sizeof(sbuf), "ZZZ %um", (srem + 59999u) / 60000u);
      rounded(446, 12, 68, 22, 9, alpha(accent, 48));
      centered(sbuf, 446, 16, 68, 10, accent);
    }
    label(clock_text, 524, 15, 13, textc, 50);
    if (battery_percent >= 0) {
      char bat_s[16];
      snprintf(bat_s, sizeof(bat_s), "%d%%", battery_percent);
      label(bat_s, 580, 15, 13, accent, 48);
    }

    /* Bottom cinematic gradient scrim */
    for (int s = 0; s < 30; s++) {
      int sa = (s * 235) / 29;
      rect(0, 300 + s * 6, 640, 6, (SDL_Color){4, 7, 12, (Uint8)sa});
    }

    /* Slim Quick-Action strip above the Music-Player-style transport card */
    const char *dock_top[8] = {
        paused ? "Tocar" : "Pausa", "Vel.", "Tela", "Áudio",
        "Legenda", "Brilho", "Loop A-B", "Travar"};
    char dock_sub[8][20];
    snprintf(dock_sub[0], sizeof(dock_sub[0]), "%s", paused ? "PAUSA" : "PLAY");
    snprintf(dock_sub[1], sizeof(dock_sub[1]), "%.2fx", rate);
    snprintf(dock_sub[2], sizeof(dock_sub[2]), "%s", fit == 0 ? "Orig." : fit == 1 ? "Cheia" : "Estic.");
    snprintf(dock_sub[3], sizeof(dock_sub[3]), "Faixa");
    snprintf(dock_sub[4], sizeof(dock_sub[4]), "Sub");
    snprintf(dock_sub[5], sizeof(dock_sub[5]), "%d%%", kp_hw_brightness_pct);
    snprintf(dock_sub[6], sizeof(dock_sub[6]), "%s",
             video_ab_b > video_ab_a ? "ON" : (video_ab_a >= 0 ? "A ✓" : "Off"));
    snprintf(dock_sub[7], sizeof(dock_sub[7]), "Lock");
    /* Modern Console Blade quick-action dock above transport deck */
    const int dock_w = 71, dock_gap = 4, dock_x0 = 22, dock_y = 350;
    for (int i = 0; i < 8; i++) {
      int dx = dock_x0 + i * (dock_w + dock_gap);
      bool focus = (video_osd_row == 1 && video_dock_idx == i);
      bool active_btn = (i == 6 && video_ab_a >= 0) || (i == 0 && paused);
      rounded(dx, dock_y, dock_w, 34, 10,
              focus ? alpha(accent, 64)
                    : (active_btn ? alpha(elevated, 232) : (SDL_Color){16, 20, 29, 218}));
      rounded_outline(dx, dock_y, dock_w, 34, 10,
                      focus ? accent : (active_btn ? alpha(accent, 155) : alpha(textc, 28)));
      centered(dock_top[i], dx + 2, dock_y + 4, dock_w - 4, 10, focus ? accent : textc);
      centered(dock_sub[i], dx + 2, dock_y + 18, dock_w - 4, 9, focus ? textc : muted);
    }

    /* Modern Console Blade 3-column Transport Card (no bottom shortcut bar) */
    const int tx = 16, ty = 394, tw = 608, th = 72, left_w = 186, center_w = 236;
    rounded(tx, ty, tw, th, 16, (SDL_Color){15, 19, 27, 236});
    rounded_outline(tx, ty, tw, th, 16, alpha(accent, 52));
    rect(tx + left_w, ty + 14, 1, th - 28, hairline());
    rect(tx + left_w + center_w, ty + 14, 1, th - 28, hairline());

    /* Left column: Video accent icon + Title */
    rounded(tx + 12, ty + 15, 42, 42, 12, mix(elevated, accent, 0.18f));
    rounded_outline(tx + 12, ty + 15, 42, 42, 12, alpha(accent, 80));
    triangle(tx + 28, ty + 29, 14, accent);
    const int info_x = tx + 64, info_w = left_w - 72;
    label(src_tag, info_x, ty + 17, 9, accent, info_w);
    label(media_name[0] ? media_name : tr("Vídeo"), info_x, ty + 33, 13, textc, info_w);

    /* Center column: Prev / Play-Pause Disc / Next + Seek Progress Bar */
    int cx = tx + left_w + center_w / 2, cy = ty + 26;
    fill_circle(cx - 44, cy, 13, mix(elevated, textc, 0.06f));
    media_ui_skip(cx - 44, cy, false);
    fill_circle(cx + 44, cy, 13, mix(elevated, textc, 0.06f));
    media_ui_skip(cx + 44, cy, true);
    play_disc(cx, cy, 16, active && !paused);

    long long len = duration_ms(), cur = now_ms();
    double amount = len > 0 ? fmax(0.0, fmin(1.0, (double)cur / (double)len)) : (playing_iptv ? 1.0 : 0.0);
    const int barw = 140, barx = cx - barw / 2, bary = ty + 54;
    if (video_osd_row == 0)
      rounded_outline(barx - 3, bary - 4, barw + 6, 12, 6, alpha(accent, 90));
    rounded(barx, bary, barw, 4, 2, track_color());
    if (len > 0 && video_ab_a >= 0) {
      int ax = barx + (int)(barw * fmax(0.0, fmin(1.0, (double)video_ab_a / (double)len)));
      if (video_ab_b > video_ab_a) {
        int bpx = barx + (int)(barw * fmax(0.0, fmin(1.0, (double)video_ab_b / (double)len)));
        rounded(ax, bary, (bpx - ax) > 3 ? (bpx - ax) : 3, 4, 2, (SDL_Color){250, 204, 21, 180});
      }
      rect(ax, bary - 2, 2, 8, accent);
    }
    int fill = (int)(barw * amount);
    if (fill > 0) rounded(barx, bary, fill > 4 ? fill : 4, 4, 2, accent);
    media_ui_circle(barx + fill, bary + 2, 4, textc);
    char cur_s[32], dur_s[32];
    time_string(cur, cur_s, sizeof(cur_s));
    if (len > 0) time_string(len, dur_s, sizeof(dur_s));
    else snprintf(dur_s, sizeof(dur_s), playing_iptv ? "LIVE" : "--:--");
    label(cur_s, barx - (int)ceil(measure(cur_s, 10)) - 6, ty + 48, 10, video_osd_row == 0 ? accent : muted, 44);
    label(dur_s, barx + barw + 6, ty + 48, 10, muted, 44);

    /* Right column: Format/Tag badge + Resolution or Speed */
    char right_meta[32];
    if (texture_w > 0 && texture_h > 0) snprintf(right_meta, sizeof(right_meta), "%dp", texture_h);
    else snprintf(right_meta, sizeof(right_meta), "%.2fx", rate);
    int edge = tx + tw - 14, r_w = (int)ceil(measure(right_meta, 12));
    int b_w = (int)ceil(measure(src_tag, 10)) + 16;
    int rx = edge - r_w, bx_pill = rx - b_w - 10;
    rounded(bx_pill, ty + 24, b_w, 24, 12, alpha(accent, 42));
    rounded_outline(bx_pill, ty + 24, b_w, 24, 12, alpha(accent, 110));
    centered(src_tag, bx_pill, ty + 29, b_w, 10, accent);
    label(right_meta, rx, ty + 28, 12, textc, r_w);
  }
}
