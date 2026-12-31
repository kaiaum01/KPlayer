/* 640 x 480 native adaptation of the supplied simulator. */
static void centered(const char *s, int x, int y, int w, int size,
                     SDL_Color c) {
  int n = measure(s, size);
  label(s, x + (n < w ? (w - n) / 2 : 0), y, size, c, w);
}
static void icon(int kind, int x, int y, int size, SDL_Color c) {
  if (kp_sprite_tinted(KP_SPR_CATEGORIES, kind == 2 ? 2 : kind == 1 ? 1 : 0,
                       x-2, y-2, size+4, size+4, c)) return;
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
static void transport_icon(int cx, int cy, int kind, SDL_Color tint) {
  int sz = (kind == KP_PLAY || kind == KP_PAUSE) ? 18 : 16;
  if (kp_sprite_tinted(KP_SPR_CONTROLS, kind, cx - sz / 2, cy - sz / 2, sz, sz, tint))
    return;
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
static void refresh_video_texture(void);
static int home_top_focus;
static char menu_search[64];
static bool menu_search_kb;
static void draw_menu_search_keyboard(void);
static void draw_header_width(const char *section, int width) {
  (void)section;
  update_status();
  rect(0, 0, width, 38, bg);
  rect(0, 38, width, 1, hairline());
  rect(14, 37, 26, 2, accent);
  if (kp_brand_texture) {
    SDL_Rect brand = {13, 7, 24, 24};
    SDL_RenderCopy(renderer, kp_brand_texture, NULL, &brand);
    rounded_outline(13, 7, 24, 24, 5, alpha(textc, 36));
  } else {
    rounded_gradient(14, 9, 20, 20, 5, mix(accent, textc, 0.16f), mix(accent, bg, 0.12f));
    ring(24, 19, 7, 5, accent_fg);
    fill_circle(24, 19, 2, accent_fg);
  }
  label("K PLAYER", 42, 11, 13, textc, 320);
  if (width > W)
    SDL_RenderSetViewport(renderer, &(SDL_Rect){width-W,ui_slide_y,W,H});
  char upd_ver[32] = "";
  if (sleep_choice > 0 && sleep_end > 0) {
    uint32_t now_t = SDL_GetTicks();
    uint32_t rem_ms = (int32_t)(sleep_end - now_t) > 0 ? (sleep_end - now_t) : 0;
    unsigned rem_min = (rem_ms + 59999u) / 60000u;
    char sbuf[24];
    snprintf(sbuf, sizeof(sbuf), "ZZZ %um", rem_min);
    rounded_gradient(366, 9, 76, 20, 6, mix(elevated, accent, 0.22f), panel);
    rounded_outline(366, 9, 76, 20, 6, alpha(accent, 110));
    centered(sbuf, 366, 12, 76, 10, accent);
  } else if (updater_is_available(upd_ver, sizeof(upd_ver))) {
    char badge[40];
    snprintf(badge, sizeof(badge), "v%.24s", upd_ver);
    rounded_gradient(384, 9, 58, 20, 5, mix(accent, textc, 0.14f), mix(accent, bg, 0.10f));
    top_sheen(385, 10, 56, 4, alpha(textc, 110));
    centered(badge, 384, 12, 58, 10, accent_fg);
  }
  /* Active audio route, grouped with Wi-Fi, battery and clock. */
  color(textc);
  if (!strcmp(kp_output_route, "Fone P2")) {
    SDL_RenderDrawLine(renderer, 454, 20, 454, 16);
    SDL_RenderDrawLine(renderer, 454, 16, 457, 13);
    SDL_RenderDrawLine(renderer, 457, 13, 463, 13);
    SDL_RenderDrawLine(renderer, 463, 13, 466, 16);
    SDL_RenderDrawLine(renderer, 466, 16, 466, 20);
    SDL_RenderDrawLine(renderer, 455, 16, 458, 14);
    SDL_RenderDrawLine(renderer, 458, 14, 462, 14);
    SDL_RenderDrawLine(renderer, 462, 14, 465, 16);
    rounded(452, 18, 5, 6, 2, accent);
    rounded(464, 18, 5, 6, 2, accent);
  } else if (!strcmp(kp_output_route, "Bluetooth")) {
    color(accent);
    SDL_RenderDrawLine(renderer, 460, 11, 460, 26);
    SDL_RenderDrawLine(renderer, 461, 11, 461, 26);
    SDL_RenderDrawLine(renderer, 460, 11, 465, 15);
    SDL_RenderDrawLine(renderer, 465, 15, 455, 23);
    SDL_RenderDrawLine(renderer, 460, 26, 465, 22);
    SDL_RenderDrawLine(renderer, 465, 22, 455, 14);
  } else {
    rect(453, 17, 4, 4, textc);
    color(textc);
    SDL_RenderDrawLine(renderer, 457, 17, 461, 13);
    SDL_RenderDrawLine(renderer, 461, 13, 461, 25);
    SDL_RenderDrawLine(renderer, 461, 25, 457, 21);
    SDL_RenderDrawLine(renderer, 464, 16, 467, 19);
    SDL_RenderDrawLine(renderer, 467, 19, 464, 22);
    color(alpha(textc, 155));
    SDL_RenderDrawLine(renderer, 466, 13, 470, 19);
    SDL_RenderDrawLine(renderer, 470, 19, 466, 25);
  }
  color(textc);
  SDL_RenderDrawLine(renderer, 478, 16, 482, 13);
  SDL_RenderDrawLine(renderer, 482, 13, 488, 13);
  SDL_RenderDrawLine(renderer, 488, 13, 492, 16);
  SDL_RenderDrawLine(renderer, 479, 17, 482, 14);
  SDL_RenderDrawLine(renderer, 482, 14, 488, 14);
  SDL_RenderDrawLine(renderer, 488, 14, 491, 17);
  SDL_RenderDrawLine(renderer, 481, 19, 485, 17);
  SDL_RenderDrawLine(renderer, 485, 17, 489, 19);
  fill_circle(485, 22, 2, textc);
  rounded_outline(507, 14, 17, 10, 2, textc);
  rect(524, 17, 2, 4, textc);
  if (battery_percent >= 0) {
    char s[16];
    snprintf(s, sizeof(s), "%d%%", battery_percent);
    SDL_Color bat_col = battery_percent <= 20 ? (SDL_Color){248, 113, 113, 255} : accent;
    int bw_fill = battery_percent * 13 / 100;
    if (bw_fill > 0) rounded(509, 16, bw_fill, 6, 1, bat_col);
    label(s, 530, 12, 11, battery_percent <= 20 ? bat_col : textc, 38);
  }
  ring(579, 19, 6, 5, textc);
  color(textc);
  SDL_RenderDrawLine(renderer, 579, 15, 579, 19);
  SDL_RenderDrawLine(renderer, 579, 19, 583, 19);
  label(clock_text, 590, 12, 11, textc, 48);
}
static void draw_header(const char *section) {
  draw_header_width(section, ui.expanded ? ui.width : W);
  if (ui.expanded && ui.width > W) ui_expand();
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
static void progress(int x, int y, int w);
#include "screen_companion.h"
static void footer_hints(const FooterHint *hints, int count) {
  companion_hints(hints,count);
  uint32_t now = SDL_GetTicks();
  if (now < note_until && status_note[0]) {
    uint32_t rem = note_until - now;
    uint32_t age = (rem <= 4000u) ? (4000u - rem) : 4000u;
    float enter = age < 220u ? ((float)age / 220.0f) : 1.0f;
    float leave = rem < 320u ? ((float)rem / 320.0f) : 1.0f;
    float ease_in = 1.0f - (1.0f - enter) * (1.0f - enter);
    float vis = ease_in * leave;
    int ty = (ui.expanded ? ui.height : H) - 46 + (int)((1.0f - ease_in) * 20.0f) + (int)((1.0f - leave) * 12.0f);
    int ta = (int)(vis * 255.0f);
    if (ta > 8) {
      glow_rect(30, ty, 580, 32, 16, alpha(accent, ta), 4);
      rounded_gradient(30, ty, 580, 32, 16, alpha(elevated, ta), alpha(panel, ta));
      rounded_outline(30, ty, 580, 32, 16, alpha(accent, (int)(ta * 0.75f)));
      top_sheen(32, ty + 1, 576, 14, alpha(hairline_top(), (int)(ta * 0.55f)));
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
typedef struct {
  char tag[96], heading[224], subtitle[160];
  SDL_Texture *image;
  int image_width, image_height;
  int slide;
  int slide_count;
  bool explore;
} HomePoster;
static void home_poster_data(HomePoster *poster);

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
  bool shortcut = poster.explore && home_top_focus == 1;
  label(poster.tag, tx + tag_offset, top, 17, accent, text_width - tag_offset - (shortcut ? 70 : 0));
  if (shortcut) {
    rounded(tx + text_width - 64, top, 64, 20, 6, accent);
    centered(tr("X Abrir"), tx + text_width - 64, top + 3, 64, 11, accent_fg);
  }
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
  if (i == 0 && kp_sprite_tinted(KP_SPR_CATEGORIES, 0, ix + 1, iy + 1, 34, 34, ic)) return;
  if (i == 1 && kp_sprite_tinted(KP_SPR_CATEGORIES, 1, ix + 1, iy + 1, 34, 34, ic)) return;
  if (i == 2 && kp_sprite_tinted(KP_SPR_CATEGORIES, 3, ix + 1, iy + 1, 34, 34, ic)) return;
  if (i == 3 && kp_sprite_tinted(KP_SPR_CATEGORIES, 4, ix + 1, iy + 1, 34, 34, ic)) return;
  if (i == 5 && kp_sprite_tinted(KP_SPR_CATEGORIES, 2, ix + 1, iy + 1, 34, 34, ic)) return;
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
    /* Lightbulb */
    ring(ix + 18, iy + 13, 10, 8, ic);
    rect(ix + 13, iy + 23, 10, 3, ic);
    rect(ix + 14, iy + 28, 8, 2, ic);
    rect(ix + 15, iy + 32, 6, 2, ic);
  } else if (i == 5) {
    /* FolderOpen */
    rounded(ix + 2, iy + 6, 13, 6, 2, ic);
    rounded_outline(ix + 2, iy + 10, 32, 21, 4, ic);
    rect(ix + 4, iy + 16, 28, 2, ic);
  } else if (i == 6) {
    /* CloudSun */
    ring(ix + 24, iy + 11, 7, 5, ic);
    color(ic);
    SDL_RenderDrawLine(renderer, ix + 24, iy + 1, ix + 24, iy + 3);
    SDL_RenderDrawLine(renderer, ix + 33, iy + 11, ix + 35, iy + 11);
    SDL_RenderDrawLine(renderer, ix + 30, iy + 5, ix + 32, iy + 3);
    rounded(ix + 3, iy + 18, 24, 12, 6, ic);
    fill_circle(ix + 11, iy + 18, 7, ic);
    fill_circle(ix + 19, iy + 20, 6, ic);
  } else if (i == 7) {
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
  } else if (i == 8) {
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
  } else if (i == HOME_YOUTUBE_ITEM) {
    /* YouTube play badge */
    rounded_outline(ix + 3, iy + 7, 30, 22, 6, ic);
    rounded_outline(ix + 4, iy + 8, 28, 20, 5, ic);
    for (int row = 0; row <= 10; row++) {
      int half = row <= 5 ? row : 10 - row;
      rect(ix + 14 + (5 - half) / 2, iy + 13 + row, 2 + half, 1, ic);
    }
  } else if (i == HOME_PORTS_ITEM) {
    /* Ports uninstaller trash/box icon */
    rect(ix + 7, iy + 8, 22, 2, ic);
    rounded_outline(ix + 13, iy + 4, 10, 5, 2, ic);
    rounded_outline(ix + 10, iy + 10, 16, 20, 3, ic);
    rect(ix + 15, iy + 15, 2, 10, ic);
    rect(ix + 19, iy + 15, 2, 10, ic);
  } else if (i == HOME_DISCOVER_ITEM) {
    /* Compass icon (Explorar) */
    rounded_outline(ix + 4, iy + 4, 28, 28, 14, ic);
    rounded_outline(ix + 5, iy + 5, 26, 26, 13, ic);
    fill_circle(ix + 18, iy + 18, 3, ic);
    for (int s = 0; s < 8; s++) {
      rect(ix + 18 + s, iy + 17 - s, 2, 2, ic);
      rect(ix + 16 - s, iy + 17 + s, 2, 2, ic);
    }
  } else if (i == HOME_BLUETOOTH_ITEM) {
    /* Crisp geometric Bluetooth rune icon */
    rect(ix + 17, iy + 3, 2, 30, ic);
    for (int s = 0; s < 8; s++) {
      rect(ix + 18 + s, iy + 4 + s, 2, 2, ic);
      rect(ix + 25 - s, iy + 11 + s, 2, 2, ic);
      rect(ix + 18 + s, iy + 18 + s, 2, 2, ic);
      rect(ix + 25 - s, iy + 25 + s, 2, 2, ic);
      rect(ix + 10 + s, iy + 11 + s, 2, 2, ic);
      rect(ix + 10 + s, iy + 24 - s, 2, 2, ic);
    }
  }
}

#include "desktop_home.h"

static int console_banner_width(void) { return 372 + (ui.width-W)*3/5; }
static int console_banner_height(void) { return 166 + SDL_min(110,(ui.height-H)/4); }
static void draw_home(void) {
  backdrop();

  const char *hub_names[HOME_BLADE_COUNT] = {
      tr("Músicas"),     tr("Vídeos"),   tr("Rádio Online"), "IPTV",
      tr("Casa Smart"),  tr("Arquivos"), tr("Clima"),        tr("Transferir via Wi-Fi"),
      tr("Opções"),      tr("Podcasts"), "YouTube Music",    "Desinstalador de Ports",
      tr("Explorar"),    "Bluetooth"};
  const char *hub_subs[HOME_BLADE_COUNT] = {
      tr("FLAC • MP3 • Letras"),   tr("MP4 • MKV • Legendas"),
      tr("Estações ao vivo"),      "Saimo TV • IPTV-Org",
      tr("Tuya • Luzes & Tomadas"), tr("Raiz • Editor • 7-Zip"),
      "Open-Meteo",                tr("Arquivos"),
      tr("Sistema"),               tr("Feeds e episódios"),
      tr("Músicas • Vídeos"),      "gamelist.xml • .sh • pasta",
      tr("Notícias • Placar • APIs"), tr("Parear fones • Saída")};

  if (desktop_home && !home_edit_mode) {
    draw_desktop_home(hub_names, hub_subs);
    return;
  }
  ui_expand();
  draw_header(tr("Início"));
  int count = HOME_BLADE_COUNT;
  int fi = dash_focus % count;
  const int r = 10;
  bool on = active && !paused;

  /* Spotlight and player above the main menu. */
  int hx = 14, hy = 50, hw = console_banner_width(), hh = console_banner_height();
  rounded_gradient(hx, hy, hw, hh, r, mix(elevated, accent, 0.26f), mix(bg, panel, 0.90f));
  draw_home_poster_text(hx, hy, hw, hh, r);
  if (home_top_focus == 1) {
    glow_rect(hx, hy, hw, hh, r, alpha(accent, 145), 2);
    rounded_outline(hx, hy, hw, hh, r, accent);
    rounded_outline(hx + 1, hy + 1, hw - 2, hh - 2, r - 1, alpha(mix(accent, textc, 0.35f), 200));
  } else {
    rounded_outline(hx, hy, hw, hh, r, hairline());
    top_sheen(hx + 1, hy + 1, hw - 2, r, alpha(hairline_top(), 145));
  }

  /* Right Now Playing Card */
  int nx = hx + hw + 10, ny = hy, nw = ui.width - nx - 14, nh = hh;
  panel_card(nx, ny, nw, nh, r);
  if (home_top_focus == 2) {
    glow_rect(nx, ny, nw, nh, r, alpha(accent, 145), 2);
    rounded_outline(nx, ny, nw, nh, r, accent);
    rounded_outline(nx + 1, ny + 1, nw - 2, nh - 2, r - 1, alpha(mix(accent, textc, 0.35f), 200));
  }
  bool mini_video = active && !playing_audio && !playing_radio;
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
    int art_size = 72;
    int caption_x = nx + art_size + 20;
    int caption_width = nx + nw - caption_x - 12;
    art(nx + 12, ny + 14, art_size);
    transport_icon(nx + nw - 23, ny + 22, on ? KP_PAUSE : KP_PLAY, accent);
    label(active ? (title[0] ? title : media_name) : tr("Nada tocando"), caption_x,
          ny + 42, 17, textc, caption_width);
    char yt_sub[160];
    if (playing_youtube) {
      snprintf(yt_sub, sizeof(yt_sub), "%s%s%.120s", "YouTube Music",
               artist[0] ? " · " : "", artist[0] ? artist : "");
    }
    label(active ? (playing_youtube ? yt_sub :
                    playing_podcast ? "Podcasts" : playing_radio ? tr("Rádio Online") :
                    artist[0] ? artist : "Local") : tr("Pronto"),
          caption_x, ny + 66, 13, muted, caption_width);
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

  int tile_top = hy + hh + 10;
  if (!home_edit_mode) {
    bool chat_focus = home_top_focus == 3;
    if (chat_focus) glow_rect(14, tile_top, ui.width-28, 42, 10, alpha(accent, 145), 2);
    rounded_gradient(14,tile_top,ui.width-28,42,10,mix(elevated,accent,0.20f),panel);
    rounded_outline(14,tile_top,ui.width-28,42,10,chat_focus ? accent : mix(panel,accent,0.38f));
    top_sheen(16, tile_top + 1, ui.width-32, 9, alpha(chat_focus ? mix(accent, textc, 0.45f) : hairline_top(), 150));
    if (chat_focus) rounded_outline(13,tile_top-1,ui.width-26,44,11,accent);
    int cx=39, cy=tile_top+21;
    for (int d=-8;d<=8;d++) {
      int w = (8-abs(d))*(8-abs(d))/10;
      rect(cx-w,cy+d,2*w+1,1,accent);
    }
    fill_circle(cx+8,cy-8,2,accent);
    label("K IA",59,tile_top+12,16,textc,50);
    rect(110,tile_top+11,1,20,alpha(muted, 160));
    label("Pergunte sobre músicas, filmes ou qualquer assunto",125,tile_top+14,13,chat_focus?textc:muted,ui.width-213);
    label("B  Abrir",ui.width-82,tile_top+13,13,accent,65);
    tile_top += 50;
  }
  int gap = 8;
  int gw = (ui.width - 28 - (HOME_BLADE_COLUMNS - 1) * gap) / HOME_BLADE_COLUMNS;
  int rows = SDL_min((count+HOME_BLADE_COLUMNS-1)/HOME_BLADE_COLUMNS,
                     SDL_max(2, (ui.height-4-tile_top)/100));
  int page_size = rows * HOME_BLADE_COLUMNS;
  int gh = (ui.height-12-tile_top-gap*(rows-1))/rows;
  int first = fi / page_size * page_size;
  int end = first + page_size;
  if (end > count) end = count;
  int slide_y = 0;
  if (!preview_mode) {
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
    int i = blade_hub_item(tile);
    int col = (tile - first) % HOME_BLADE_COLUMNS;
    int row = (tile - first) / HOME_BLADE_COLUMNS;
    int tx = 14 + col * (gw + gap);
    int ty = tile_top + row * (gh + gap) + slide_y;
    bool foc = (tile == fi) && (home_top_focus == 0);
    bool editing = home_edit_mode;
    bool grabbed = editing && foc && home_edit_grabbed;
    if (grabbed) {
      glow_rect(tx, ty, gw, gh, r, alpha(accent, 175), 2);
      rounded_gradient(tx, ty, gw, gh, r, mix(accent, textc, 0.16f), mix(accent, bg, 0.14f));
      rounded_outline(tx, ty, gw, gh, r, textc);
      rounded_outline(tx + 1, ty + 1, gw - 2, gh - 2, r - 1, textc);
      top_sheen(tx + 2, ty + 2, gw - 4, r - 1, alpha(textc, 130));
    } else if (foc && !editing) {
      glow_rect(tx, ty, gw, gh, r, alpha(accent, 160), 2);
      rounded_gradient(tx, ty, gw, gh, r, mix(accent, textc, 0.18f), mix(accent, bg, 0.14f));
      rounded_outline(tx, ty, gw, gh, r, mix(accent, textc, 0.35f));
      top_sheen(tx + 1, ty + 1, gw - 2, r, alpha(textc, 135));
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
    label(hub_names[i], tx + 12, ty + gh - 47, 15, fg, gw - 24);
    label(grabbed ? tr("Use DIR para mover") : hub_subs[i], tx + 12, ty + gh - 25, 11, sfg, gw - 24);
  }
  int pages = (count + page_size - 1) / page_size;
  if (pages > 1) {
    int cur_page = first / page_size;
    int dot_w = pages * 12 + 4;
    int dx0 = (ui.width - dot_w) / 2;
    for (int p = 0; p < pages; p++) {
      if (p == cur_page) rounded(dx0 + p * 12, ui.height-9, 10, 4, 2, accent);
      else fill_circle(dx0 + p * 12 + (p > cur_page ? 6 : 3), ui.height-7, 2, alpha(muted, 130));
    }
  }

  if (home_edit_mode) {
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
static void draw_menu(void) {
  if (menu_search_kb) {
    draw_menu_search_keyboard();
    return;
  }
  backdrop();
  ui_expand();
  int extra = ui.width-W, rows = 7+(ui.height-H)/47;
  draw_header(locations_view ? tr("ARQUIVOS")
              : category == 2 ? tr("VÍDEOS")
              : category == 1 ? tr("MÚSICAS")
                              : tr("MÚSICAS E VÍDEOS"));
  panel_card(14, 38, ui.width-28, 66, 14);
  icon(2, 26, 48, 22, accent);
  label(favorites_view   ? tr("Minhas favoritas")
        : locations_view   ? tr("Escolha o local das suas mídias")
        : automatic_view ? (is_archr_system ? "Pastas: /storage/roms/bgmusic e videos"
                                            : tr("Pastas: /roms(2)/bgmusic e /roms(2)/videos"))
                         : folder,
        58, 47, 16, textc, 430+extra);
  if (!locations_view) {
    char count[80];
    snprintf(count, sizeof(count), tr("%d / %d itens"), total ? selected + 1 : 0, total);
    label(count, 496+extra, 50, 12, muted, 118);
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
    rounded(322+extra, 75, 290, 23, 10, menu_search[0] ? alpha(accent, 42) : elevated);
    centered(sbadge, 326+extra, 80, 282, 11, menu_search[0] ? accent : muted);
  }
  if (locations_view) {
    for (int i = 0; i < LOCATION_COUNT; i++) {
      int y = 112 + i * 59;
      bool focus = i == location_selected;
      card(14, y, ui.width-28, 53, 11, focus, panel);
      icon(2, 28, y + 14, 26, focus ? accent : muted);
      label(tr(location_names[i]), 68, y + 7, 19, textc, 410+extra);
      label(location_paths[i], 68, y + 32, 12, muted, 410+extra);
      label(location_available[i] ? tr("Abrir") : tr("Indisponível"), 494+extra,
            y + 18, 13, location_available[i] ? accent : dim, 118);
    }
    const FooterHint hints[] = {{"DIR", "Mover"}, {"B", "Abrir"}, {"A", "Voltar"}, {"Y", "Atualizar"}};
    footer_hints(hints, 4);
    return;
  }
  if (selected < offset)
    offset = selected;
  if (selected >= offset + rows)
    offset = selected - rows + 1;
  offset = SDL_max(0,SDL_min(offset,total-rows));
  for (int row = 0; row < rows && offset + row < total; row++) {
    int i = offset + row, y = 112 + row * 47;
    Item *it = &items[i];
    bool focus = i == selected;
    card(14, y, ui.width-28, 43, 10, focus, panel);
    icon(it->dir                ? 2
         : audio_file(it->name) ? 0
                                : 1,
         28, y + 10, 22,
         it->dir ? accent
         : focus ? accent
                 : muted);
    label(it->name, 64, y + 5, 17, textc, 444+extra);
    char s[48];
    if (it->dir)
      snprintf(s, sizeof(s), "%s", tr("Pasta"));
    else
      size_string(it->size, s, sizeof(s));
    label(s, 520+extra, y + 13, 13, muted, 94);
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
             14, ui.height/2-16, ui.width-28, 22, textc);
    centered(menu_search[0] ? "Pressione R1 para limpar a busca ou L1 para editar."
                            : ab_hint(tr("A volta. Esquerda/direita muda o filtro. Y atualiza.")),
             14, ui.height/2+24, ui.width-28, 14, muted);
  }
  if (category == 2 && !locations_view) {
    const FooterHint video_hints[] = {{"B", "Abrir"}, {"L1", "Buscar"}, {"L2", "Trakt"}, {"R2", "Cinema"}, {"A", "Voltar"}};
    footer_hints(video_hints, 5);
    return;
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

#include "transport.h"
static int queue_offset = 0;
static void draw_music(void) {
  player_backdrop(cover_texture, cover_tint);
  ui_expand();
  int extra_h = ui.height-H, extra_w = ui.width-W;
  int grow = SDL_min(100,SDL_min(extra_h+36,extra_h/3+extra_w/5));
  int cover = 236 + grow;
  int rows = 4 + extra_h/34;
  draw_header(tr("Músicas"));
  const int r = 10;
  bool on = active && !paused;

  /* Artwork and track details share the width of the next-track card. */
  panel_card(14, 52, cover, cover, r);
  SDL_Color art_rim = (cover_texture && cover_tint.a) ? cover_tint : accent;
  rounded_outline(14, 52, cover, cover, r, alpha(art_rim, 125));
  art(19, 57, cover-10);
  char spec_l[48], spec_r[32];
  int display_qcount = playing_youtube ? yt_queue_size() : queue_count;
  int display_qsel = playing_youtube ? yt_queue_index() : queue_selected;
  snprintf(spec_l, sizeof(spec_l), "Faixa %d/%d", display_qcount > 0 ? (display_qsel + 1) : 0, display_qcount);
  if (media_bitrate_kbps)
    snprintf(spec_r, sizeof(spec_r), "%u kbps", media_bitrate_kbps);
  else
    snprintf(spec_r, sizeof(spec_r), "%.16s", media_format[0] ? media_format : "AUDIO");
  int spec_y = (288+grow+361+extra_h)/2-7;
  label(spec_l, 20, spec_y, 13, muted, 130);
  label(spec_r, 158+grow, spec_y, 13, muted, 90);
  const int controls_top = 361+extra_h, controls_bottom = 468+extra_h;
  panel_card(14, controls_top, cover, controls_bottom - controls_top, r);
  label(tr("Próxima música"), 30, controls_top + 11, 13, accent, cover-32);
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
  label(next_song, 30, controls_top + 34, 17, textc, cover-32);
  visualizer(30, controls_bottom - 40, cover-32, 26, 16, on);

  /* Right Info + Lyrics/Queue + Progress + Transport */
  int rx = 258+grow, rw = ui.width-rx-22;
  char kicker[96];
  if (media_bitrate_kbps)
    snprintf(kicker, sizeof(kicker), "%s • %u kbps • %.36s", media_format, media_bitrate_kbps,
             album[0] ? album : tr("Áudio local"));
  else
    snprintf(kicker, sizeof(kicker), "%s • %.40s", media_format, album[0] ? album : tr("Áudio local"));
  label(kicker, rx, 62, 10, accent, rw-150);

  /* Compact top-right tabs (Letras / Fila / Pasta) */
  const char *tabs[] = {tr("Letras"), tr("Fila"), tr("Pasta")};
  for (int i = 0; i < 3; i++) {
    int tx = rx + rw-144 + i * 48;
    bool at = (i == audio_panel);
    pill(tx, 58, 44, 20, at);
    centered(tabs[i], tx, 62, 44, 9, at ? accent_fg : muted);
  }

  label(title[0] ? title : tr("Pronto para dar o play"), rx, 80, 27, textc, rw);
  label(artist[0] ? artist : tr("Artista não informado"), rx, 111, 17, muted, rw);

  /* Center Lyrics / Queue Pane bounded by crisp hairlines */
  rect(rx, 138, rw, 1, hairline());
  rect(rx, 294+extra_h, rw, 1, hairline());
  if (audio_panel == 0) {
    if (lyric_count) {
      int i = current_lyric();
      if (i < 0) {
        label(tr("Aguardando a letra..."), rx, 206+extra_h/2, 15, textc, rw);
      } else {
        if (i > 0) label(lyrics[i - 1].text, rx, 160+extra_h/2, 12, muted, rw);
        music_lines(lyrics[i].text, rx, 196+extra_h/2, rw, 19, 23, 2, textc, false);
        if (i + 1 < lyric_count) label(lyrics[i + 1].text, rx, 254+extra_h/2, 12, muted, rw);
      }
    } else if (plain_count) {
      for (int row = 0; row < rows && plain_scroll + row < plain_count; row++)
        label(plain_lyrics[plain_scroll + row], rx, 152 + row * 34, 13, textc, rw);
    } else {
      label(tr("Letras sincronizadas (.lrc) prontas"), rx, 196+extra_h/2, 15, textc, rw);
      label(tr("Use um .lrc com o mesmo nome do áudio."), rx, 224+extra_h/2, 11, muted, rw);
    }
  } else {
    bool yt_q = (audio_panel == 1 && playing_youtube && yt_queue_size() > 0);
    int count = (audio_panel == 2) ? music_total : yt_q ? yt_queue_size() : queue_count;
    int *cursor = (audio_panel == 2) ? &music_selected : &queue_selected;
    int *scroll = (audio_panel == 2) ? &music_offset : &queue_offset;
    if (count && *cursor >= count) *cursor = count - 1;
    *scroll = SDL_max(0,SDL_min(*scroll,count-rows));
    if (*cursor < *scroll) *scroll = *cursor;
    if (*cursor >= *scroll + rows) *scroll = *cursor - rows + 1;
    for (int row = 0; row < rows && *scroll + row < count; row++) {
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
      int list_w = count > rows ? rw - 8 : rw;
      if (foc) {
        glow_rect(rx, ry, list_w, 28, 6, alpha(accent, 110), 1);
        rounded_gradient(rx, ry, list_w, 28, 6, mix(accent, textc, 0.14f), mix(accent, bg, 0.10f));
      } else {
        rounded(rx, ry, list_w, 28, 6, alpha(elevated, 130));
      }
      char rowbuf[128];
      snprintf(rowbuf, sizeof(rowbuf), "%02d • %.80s", idx + 1, base);
      label(rowbuf, rx + 10, ry + 7, 12, foc ? accent_fg : textc, list_w - 20);
    }
    draw_scrollbar(rx + rw - 4, 148, 34*rows, *scroll, rows, count);
  }

  /* Progress bar + times */
  long long len = duration_ms(), cur = now_ms();
  double pct = (len > 0) ? fmax(0.0, fmin(1.0, (double)cur / (double)len)) : 0.0;
  draw_progress_bar(rx, 317+extra_h, rw, 5, pct, false);
  char tc[20], td[20];
  time_string(cur, tc, sizeof(tc));
  time_string(len, td, sizeof(td));
  label(tc, rx, 330+extra_h, 12, muted, 64);
  label(td, rx + rw - 44, 330+extra_h, 12, muted, 44);

  int transport_w = (rw - 12) / 3;
  for (int i = 0; i < 3; i++) {
    int x = rx + i * (transport_w + 6);
    bool primary = i == 1;
    glass_btn(x, controls_top, transport_w, 52, 9, primary, false, false);
    transport_icon(x + transport_w / 2, controls_top + 26,
                   i == 0 ? KP_PREV : i == 2 ? KP_NEXT : on ? KP_PAUSE : KP_PLAY,
                   primary ? accent_fg : textc);
  }

  const char *controls[] = {"−10 s", "+10 s", tr("Aleatório"),
                            repeat_mode == 1 ? tr("Faixa") : repeat_mode == 2 ? tr("Fila") : tr("Repetir"),
                            tr("Favorito")};
  const int ctrl_spr[5] = {KP_REWIND, KP_FORWARD, KP_SHUFFLE, KP_REPEAT,
                           (active && is_favorite_path(current_path)) ? KP_HEART_ON : KP_HEART};
  for (int i = 0; i < 5; i++) {
    int btn_w = (rw-20)/5;
    int x = rx + i * (btn_w+5);
    bool focus = audio_panel == 0 && music_control_focus == i;
    bool selected = (i == 2 && shuffle_enabled) || (i == 3 && repeat_mode) ||
                    (i == 4 && active && is_favorite_path(current_path));
    glass_btn(x, controls_bottom - 45, btn_w, 45, 8, false, focus, selected);
    SDL_Color fg_c = focus ? accent_fg : selected ? accent : textc;
    kp_sprite_tinted(KP_SPR_CONTROLS, ctrl_spr[i], x + btn_w/2-10, controls_bottom - 41, 20, 20, fg_c);
    centered(controls[i], x + 2, controls_bottom - 19, btn_w-4, 10, fg_c);
  }
  if (audio_panel == 0 && music_control_focus >= 0) {
    const FooterHint music_hints[] = {
        {"DIR", "Selecionar"}, {"B", "Aplicar"}, {"A", "Voltar"}};
    footer_hints(music_hints, 3);
  } else {
    const FooterHint music_hints[] = {
        {"B", "Tocar"}, {"X", "Aba"}, {"L2", remap_l2==5 ? "Repetir" : "Atalho"}, {"R2", remap_r2==3 ? "Favorito" : "Atalho"}, {"Y", "Controles"}};
    footer_hints(music_hints, 5);
  }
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
    SDL_Rect r = video_bounds(vw,vh,texture_w,texture_h,fit == 1);
    SDL_RenderCopy(renderer, video_texture, NULL, &r);
  }
  ui_expand();
  int dx_screen = ui.width-W, dy_screen = ui.height-H;
  uint32_t now_t = SDL_GetTicks();
  if (!video_texture) {
    centered(preview_mode ? tr("PRÉVIA DA INTERFACE")
                          : (playing_youtube_video ? "Conectando ao YouTube..." :
                             playing_iptv ? "Conectando transmissão..." : tr("Carregando vídeo...")),
             16, 210+dy_screen/2, ui.width-32, 22, (SDL_Color){225, 230, 240, 255});
    if (!preview_mode) {
      centered(media_name, 40, 246+dy_screen/2, ui.width-80, 14, muted);
    }
  }

  /* Center auto-fading HUD action toast (seek, speed, fit, brightness, A-B loop, lock) */
  if (video_hud_toast[0] && now_t < video_hud_toast_until) {
    uint32_t rem = video_hud_toast_until - now_t;
    int a_val = rem < 300u ? (int)((rem * 235u) / 300u) : 235;
    if (a_val > 12) {
      rounded(180+dx_screen/2, 184+dy_screen/2, 280, 48, 16, (SDL_Color){10, 14, 22, (Uint8)a_val});
      rounded_outline(180+dx_screen/2, 184+dy_screen/2, 280, 48, 16, alpha(accent, a_val));
      centered(video_hud_toast, 192+dx_screen/2, 198+dy_screen/2, 264, 17, alpha(textc, a_val));
    }
  }

  /* Control Lock minimal banner */
  if (video_locked) {
    if (now_t < osd_until) {
      glow_rect(152+dx_screen/2, 22, 336, 34, 14, alpha(accent, 130), 2);
      rounded_gradient(152+dx_screen/2, 22, 336, 34, 14, (SDL_Color){14, 17, 23, 235}, (SDL_Color){4, 5, 8, 235});
      rounded_outline(152+dx_screen/2, 22, 336, 34, 14, accent);
      top_sheen(156+dx_screen/2, 23, 328, 10, alpha(hairline_top(), 120));
      centered("CONTROLES TRAVADOS  •  X ou SELECT destrava", 160+dx_screen/2, 31, 320, 12, accent);
    }
    return;
  }

  if (show_osd && (now_t < osd_until || paused || preview_mode)) {
    update_status();
    /* Top pure OLED cinematic gradient scrim */
    for (int s = 0; s < 14; s++) {
      int sa = 228 - s * 16;
      if (sa < 0) sa = 0;
      rect(0, s * 6, ui.width, 6, (SDL_Color){0, 0, 0, (Uint8)sa});
    }
    /* Source badge + Title + Resolution + Clock/Battery/Sleep */
    const char *src_tag = playing_news_video ? "NOTÍCIAS"
                        : playing_iptv       ? "IPTV"
                                             : "VÍDEO";
    pill(16, 12, 74, 22, true);
    centered(src_tag, 16, 16, 74, 10, accent_fg);
    label(media_name[0] ? media_name : tr("Vídeo"), 100, 12, 17, textc, 332+dx_screen);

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
      rounded_gradient(446+dx_screen, 12, 68, 22, 9, mix(elevated, accent, 0.22f), panel);
      rounded_outline(446+dx_screen, 12, 68, 22, 9, alpha(accent, 110));
      centered(sbuf, 446+dx_screen, 16, 68, 10, accent);
    }
    label(clock_text, 524+dx_screen, 15, 13, textc, 50);
    if (battery_percent >= 0) {
      char bat_s[16];
      snprintf(bat_s, sizeof(bat_s), "%d%%", battery_percent);
      label(bat_s, 580+dx_screen, 15, 13, battery_percent <= 20 ? (SDL_Color){248, 113, 113, 255} : accent, 48);
    }

    /* Bottom pure OLED cinematic gradient scrim */
    for (int s = 0; s < 30; s++) {
      int sa = (s * 245) / 29;
      rect(0, ui.height-180 + s * 6, ui.width, 6, (SDL_Color){0, 0, 0, (Uint8)sa});
    }

    /* Slim Quick-Action strip above the Music-Player-style transport card */
    const char *dock_top[8] = {
        paused ? "Tocar" : "Pausa", "Vel.", "Tela", "Áudio",
        "Legenda", "Brilho", "Loop A-B", "Travar"};
    char dock_sub[8][20];
    snprintf(dock_sub[0], sizeof(dock_sub[0]), "%s", paused ? "PAUSA" : "PLAY");
    snprintf(dock_sub[1], sizeof(dock_sub[1]), "%.2fx", rate);
    snprintf(dock_sub[2], sizeof(dock_sub[2]), "%s", fit ? "Cheia" : "Orig.");
    snprintf(dock_sub[3], sizeof(dock_sub[3]), "Faixa");
    snprintf(dock_sub[4], sizeof(dock_sub[4]), "Sub");
    snprintf(dock_sub[5], sizeof(dock_sub[5]), "%d%%", kp_hw_brightness_pct);
    snprintf(dock_sub[6], sizeof(dock_sub[6]), "%s",
             video_ab_b > video_ab_a ? "ON" : (video_ab_a >= 0 ? "A ✓" : "Off"));
    snprintf(dock_sub[7], sizeof(dock_sub[7]), "Lock");
    /* Modern Console Blade quick-action dock above transport deck */
    const int dock_w = (ui.width-72)/8, dock_gap = 4, dock_x0 = (ui.width-8*dock_w-28)/2, dock_y = ui.height-130;
    for (int i = 0; i < 8; i++) {
      int dx = dock_x0 + i * (dock_w + dock_gap);
      bool focus = (video_osd_row == 1 && video_dock_idx == i);
      bool active_btn = (i == 6 && video_ab_a >= 0) || (i == 0 && paused);
      glass_btn(dx, dock_y, dock_w, 34, 9, false, focus, active_btn);
      if (active_btn && !focus) fill_circle(dx + dock_w - 8, dock_y + 8, 2, accent);
      centered(dock_top[i], dx + 2, dock_y + 4, dock_w - 4, 10,
               focus ? accent_fg : active_btn ? accent : textc);
      centered(dock_sub[i], dx + 2, dock_y + 18, dock_w - 4, 9,
               focus ? alpha(accent_fg, 210) : muted);
    }

    /* Modern Console Blade 3-column Transport Card (no bottom shortcut bar) */
    const int tx = 16, ty = ui.height-86, tw = ui.width-32, th = 72, left_w = 186+dx_screen/3, center_w = tw-2*left_w;
    rounded_gradient(tx, ty, tw, th, 14, (SDL_Color){16, 19, 25, 240}, (SDL_Color){4, 5, 8, 240});
    rounded_outline(tx, ty, tw, th, 14, alpha(accent, 88));
    top_sheen(tx + 2, ty + 1, tw - 4, 12, alpha(hairline_top(), 155));
    rect(tx + left_w, ty + 14, 1, th - 28, hairline());
    rect(tx + left_w + center_w, ty + 14, 1, th - 28, hairline());

    /* Left column: Video accent icon + Title */
    rounded_gradient(tx + 12, ty + 15, 42, 42, 11, mix(elevated, accent, 0.24f), panel);
    rounded_outline(tx + 12, ty + 15, 42, 42, 11, alpha(accent, 115));
    top_sheen(tx + 14, ty + 16, 38, 9, alpha(accent, 130));
    transport_icon(tx + 33, ty + 36, KP_PLAY, accent);
    const int info_x = tx + 64, info_w = left_w - 72;
    label(src_tag, info_x, ty + 17, 9, accent, info_w);
    label(media_name[0] ? media_name : tr("Vídeo"), info_x, ty + 33, 13, textc, info_w);

    /* Center column: Prev / Play-Pause Disc / Next + Seek Progress Bar */
    int cx = tx + left_w + center_w / 2, cy = ty + 26;
    fill_circle(cx - 44, cy, 13, elevated);
    ring(cx - 44, cy, 13, 12, hairline());
    transport_icon(cx - 44, cy, KP_PREV, textc);
    fill_circle(cx + 44, cy, 13, elevated);
    ring(cx + 44, cy, 13, 12, hairline());
    transport_icon(cx + 44, cy, KP_NEXT, textc);
    play_disc(cx, cy, 16, active && !paused);

    long long len = duration_ms(), cur = now_ms();
    double amount = len > 0 ? fmax(0.0, fmin(1.0, (double)cur / (double)len)) : (playing_iptv ? 1.0 : 0.0);
    const int barw = center_w-96, barx = cx - barw / 2, bary = ty + 54;
    if (video_osd_row == 0)
      rounded_outline(barx - 3, bary - 4, barw + 6, 12, 6, alpha(accent, 115));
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
    if (fill > 0) rounded_gradient(barx, bary, fill > 4 ? fill : 4, 4, 2, mix(accent, textc, 0.22f), accent);
    glow_circle(barx + fill, bary + 2, 4, alpha(accent, 190), 3);
    fill_circle(barx + fill, bary + 2, 4, textc);
    fill_circle(barx + fill, bary + 2, 2, accent);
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
