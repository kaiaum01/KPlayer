/* K PLAYER Console Blade UI primitives (GPL-2.0-or-later).
 * Drawn only with SDL2 calls already loaded by dynamic.h. */
static SDL_Color accent_fg = {0, 0, 0, 255};
static SDL_Color elevated = {13, 15, 20, 255}, dim = {142, 150, 166, 255};

static SDL_Color mix(SDL_Color a, SDL_Color b, float t) {
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  return (SDL_Color){(Uint8)(a.r + (b.r - a.r) * t), (Uint8)(a.g + (b.g - a.g) * t),
                     (Uint8)(a.b + (b.b - a.b) * t), (Uint8)(a.a + (b.a - a.a) * t)};
}
static SDL_Color alpha(SDL_Color c, int a) {
  c.a = (Uint8)(a < 0 ? 0 : a > 255 ? 255 : a);
  return c;
}
/* Crisp hairline & specular bevel colors tailored for pure OLED black surfaces. */
static SDL_Color hairline(void) { return mix(panel, textc, 0.14f); }
static SDL_Color hairline_top(void) { return mix(panel, textc, 0.24f); }
static SDL_Color track_color(void) { return mix(elevated, textc, 0.16f); }
static void top_sheen(int x, int y, int w, int r, SDL_Color c) {
  int inset = r > 2 ? r : 2;
  if (w > inset * 2 + 2)
    rect(x + inset, y, w - inset * 2, 1, c);
}

static void fill_circle(int cx, int cy, int radius, SDL_Color c) {
  if (radius <= 0) return;
  color(c);
  for (int y = -radius; y <= radius; y++) {
    int dx = (int)sqrt((double)radius * radius - (double)y * y);
    SDL_RenderDrawLine(renderer, cx - dx, cy + y, cx + dx, cy + y);
  }
}
/* Annulus between inner and outer radius, row by row (no overdraw). */
static void ring(int cx, int cy, int outer, int inner, SDL_Color c) {
  if (outer <= 0) return;
  if (inner < 0) inner = 0;
  color(c);
  for (int y = -outer; y <= outer; y++) {
    int xo = (int)sqrt((double)outer * outer - (double)y * y);
    if (abs(y) >= inner) {
      SDL_RenderDrawLine(renderer, cx - xo, cy + y, cx + xo, cy + y);
      continue;
    }
    int xi = (int)sqrt((double)inner * inner - (double)y * y);
    SDL_RenderDrawLine(renderer, cx - xo, cy + y, cx - xi, cy + y);
    SDL_RenderDrawLine(renderer, cx + xi, cy + y, cx + xo, cy + y);
  }
}
/* Corner inset of a rounded rectangle at row d (0 = top edge). */
static int corner_inset(int r, int d) {
  if (d >= r) return 0;
  return r - (int)sqrt((double)r * r - (r - d - .5) * (r - d - .5));
}
/* Rounded rectangle with a smooth vertical gradient (zero pixel overdraw). */
static void rounded_gradient(int x, int y, int w, int h, int r, SDL_Color top,
                             SDL_Color bottom) {
  if (w <= 0 || h <= 0) return;
  if (r < 0) r = 0;
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  for (int row = 0; row < h; row++) {
    int d = row < r ? row : h - 1 - row < r ? h - 1 - row : r;
    int in = corner_inset(r, d);
    int x0 = x + in;
    int x1 = x + w - 1 - in;
    if (x0 <= x1) {
      color(mix(top, bottom, h > 1 ? (float)row / (h - 1) : 0.0f));
      SDL_RenderDrawLine(renderer, x0, y + row, x1, y + row);
    }
  }
}
/* Crisp 1px rounded outline with zero pixel overdraw (safe for translucent alpha). */
static void rounded_outline(int x, int y, int w, int h, int r, SDL_Color c) {
  if (w <= 0 || h <= 0 || c.a == 0) return;
  if (r < 0) r = 0;
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  color(c);
  if (w == 1 || h == 1) {
    SDL_RenderDrawLine(renderer, x, y, x + w - 1, y + h - 1);
    return;
  }
  if (r == 0) {
    SDL_RenderDrawLine(renderer, x, y, x + w - 1, y);
    SDL_RenderDrawLine(renderer, x, y + h - 1, x + w - 1, y + h - 1);
    if (h > 2) {
      SDL_RenderDrawLine(renderer, x, y + 1, x, y + h - 2);
      SDL_RenderDrawLine(renderer, x + w - 1, y + 1, x + w - 1, y + h - 2);
    }
    return;
  }
  int prev_in = -1;
  for (int d = 0; d < r; d++) {
    int in = corner_inset(r, d);
    int x0 = x + in;
    int x1 = x + w - 1 - in;
    int yt = y + d;
    int yb = y + h - 1 - d;
    if (d == 0) {
      if (x0 <= x1) {
        SDL_RenderDrawLine(renderer, x0, yt, x1, yt);
        if (yb != yt) SDL_RenderDrawLine(renderer, x0, yb, x1, yb);
      }
    } else {
      int span_end_l = (prev_in > in) ? (x + prev_in - 1) : x0;
      int span_start_r = (prev_in > in) ? (x + w - prev_in) : x1;
      if (span_end_l >= x1) {
        SDL_RenderDrawLine(renderer, x0, yt, x1, yt);
        if (yb != yt) SDL_RenderDrawLine(renderer, x0, yb, x1, yb);
      } else {
        SDL_RenderDrawLine(renderer, x0, yt, span_end_l, yt);
        SDL_RenderDrawLine(renderer, span_start_r, yt, x1, yt);
        if (yb != yt) {
          SDL_RenderDrawLine(renderer, x0, yb, span_end_l, yb);
          SDL_RenderDrawLine(renderer, span_start_r, yb, x1, yb);
        }
      }
    }
    prev_in = in;
  }
  int y_top = y + r;
  int y_bot = y + h - 1 - r;
  if (y_top <= y_bot) {
    SDL_RenderDrawLine(renderer, x, y_top, x, y_bot);
    SDL_RenderDrawLine(renderer, x + w - 1, y_top, x + w - 1, y_bot);
  }
}
/* Soft hollow halo around a rounded rectangle: stacked 1px translucent outlines.
 * Never fills the interior, preventing alpha washout or horizontal stripe overdraw. */
static void glow_rect(int x, int y, int w, int h, int r, SDL_Color c, int size) {
  if (size <= 0 || c.a == 0) return;
  for (int i = size; i >= 1; i--) {
    float falloff = 1.0f - (float)(i - 1) / (float)size;
    int a = (int)(c.a * 0.28f * falloff * falloff);
    if (a > 0)
      rounded_outline(x - i, y - i, w + 2 * i, h + 2 * i, r + i, alpha(c, a));
  }
}
/* Layers accumulate toward the center; callers draw the solid shape on top. */
static void glow_circle(int cx, int cy, int radius, SDL_Color c, int size) {
  for (int i = size; i >= 1; i--)
    fill_circle(cx, cy, radius + i, alpha(c, (int)(c.a * 0.07f)));
}
/* OLED obsidian panel card with vertical depth gradient and 1px top specular bevel. */
static void panel_card(int x, int y, int w, int h, int r) {
  int rr = r > 12 ? 12 : r;
  int ir = rr > 1 ? rr - 1 : 0;
  SDL_Color top = mix(elevated, panel, 0.35f);
  SDL_Color bot = panel;
  rounded_gradient(x + 1, y + 1, w - 2, h - 2, ir, top, bot);
  rounded_outline(x, y, w, h, rr, hairline());
  top_sheen(x + 1, y + 1, w - 2, rr, alpha(hairline_top(), 175));
}
/* Smooth UI animation & screen-transition state (v2.1.0). */
static uint32_t ui_trans_tick = 0;
static uint32_t ui_anim_active_until = 0;
static int ui_last_mode = -1;
static int ui_previous_mode = -1;
static int ui_slide_direction = 1;

static void ui_anim_kick(uint32_t duration_ms) {
  if (preview_mode) return;
  uint32_t until = SDL_GetTicks() + duration_ms;
  if ((int32_t)(until - ui_anim_active_until) > 0)
    ui_anim_active_until = until;
}

static void ui_trans_start(void) {
  if (preview_mode) return;
  ui_trans_tick = SDL_GetTicks();
  ui_anim_kick(260);
}

static void ui_trans_check_mode(int cur_mode) {
  if (ui_last_mode < 0) {
    ui_last_mode = cur_mode;
    return;
  }
  if (cur_mode != ui_last_mode) {
    ui_slide_direction = cur_mode == 3 || cur_mode == ui_previous_mode ? -1 : 1;
    ui_previous_mode = ui_last_mode;
    ui_last_mode = cur_mode;
    ui_trans_start();
  }
  uint32_t elapsed = SDL_GetTicks() - ui_trans_tick;
  float remaining = ui_trans_tick && elapsed < 150u ? 1.0f - (float)elapsed / 150.0f : 0.0f;
  ui_slide_y = (int)lroundf(24.0f * remaining * remaining) * ui_slide_direction;
}

static void ui_trans_overlay(void) {
  if (preview_mode || ui_trans_tick == 0) return;
  uint32_t dt = SDL_GetTicks() - ui_trans_tick;
  if (dt >= 150u) {
    ui_trans_tick = 0;
    return;
  }
  float p = (float)dt / 150.0f;
  float ease = 1.0f - (1.0f - p) * (1.0f - p);
  int a = (int)((1.0f - ease) * 145.0f);
  if (a > 2) {
    begin_full_screen_pass();
    rect(0, 0, display_adaptive_active ? dev_w : W,
         display_adaptive_active ? dev_h : H, alpha(bg, a));
    begin_ui_pass();
  }
}

/* Focusable row/tile for OLED Console Blade with layered gradient & emerald rim halo. */
static void card(int x, int y, int w, int h, int r, bool focus, SDL_Color base) {
  int rr = r > 12 ? 12 : r;
  int ir = rr > 1 ? rr - 1 : 0;
  if (focus) {
    glow_rect(x, y, w, h, rr, alpha(accent, 145), 2);
    rounded_gradient(x + 1, y + 1, w - 2, h - 2, ir,
                     mix(elevated, accent, 0.22f), mix(panel, accent, 0.08f));
    rounded_outline(x, y, w, h, rr, accent);
    rounded_outline(x + 1, y + 1, w - 2, h - 2, ir, alpha(mix(accent, textc, 0.30f), 190));
    top_sheen(x + 2, y + 2, w - 4, ir, alpha(mix(accent, textc, 0.55f), 160));
  } else {
    rounded_gradient(x + 1, y + 1, w - 2, h - 2, ir, mix(base, elevated, 0.55f), base);
    rounded_outline(x, y, w, h, rr, hairline());
    top_sheen(x + 1, y + 1, w - 2, rr, alpha(hairline_top(), 110));
  }
}
/* Glossy pill tab for OLED Console Blade. */
static void pill(int x, int y, int w, int h, bool on) {
  int rr = h >= 22 ? 8 : h / 2;
  if (on) {
    rounded_gradient(x, y, w, h, rr, mix(accent, textc, 0.16f), mix(accent, bg, 0.10f));
    rounded_outline(x, y, w, h, rr, mix(accent, textc, 0.28f));
    top_sheen(x + 1, y + 1, w - 2, rr, alpha(textc, 115));
  } else {
    rounded_gradient(x, y, w, h, rr, mix(elevated, textc, 0.06f), panel);
    rounded_outline(x, y, w, h, rr, hairline());
    top_sheen(x + 1, y + 1, w - 2, rr, alpha(hairline_top(), 100));
  }
}

/* Solid background for Console Blade. */
static void backdrop(void) {
  begin_full_screen_pass();
  color(bg);
  SDL_RenderClear(renderer);
  begin_ui_pass();
}

/* Sample once on decode. Prefer saturated pixels over white logo backgrounds. */
static SDL_Color artwork_color(const Uint8 *rgba, int w, int h) {
  unsigned sum[3] = {0}, weight = 0;
  for (int y = 0; y < h; y += h / 32 + 1)
    for (int x = 0; x < w; x += w / 32 + 1) {
      const Uint8 *p = rgba + 4 * (y * w + x);
      if (p[3] < 128) continue;
      unsigned k = 8 + abs(p[0]-p[1]) + abs(p[1]-p[2]) + abs(p[2]-p[0]);
      for (int c = 0; c < 3; c++) sum[c] += p[c] * k;
      weight += k;
    }
  if (!weight) return (SDL_Color){0};
  return (SDL_Color){sum[0]/weight, sum[1]/weight, sum[2]/weight, 255};
}

static void player_backdrop(SDL_Texture *artwork, SDL_Color tint) {
  if (!artwork || !tint.a) { backdrop(); return; }
  begin_full_screen_pass();
  color(mix(bg, tint, 0.14f));
  SDL_RenderClear(renderer);
  begin_ui_pass();
}

/* Keep the middle in one blit. Only the rounded ends need individual rows. */
static void rounded_image(SDL_Texture *tex, SDL_Rect src, SDL_Rect dst, int r) {
  if (src.w <= 0 || src.h <= 0 || dst.w <= 0 || dst.h <= 0) return;
  if (2*r >= dst.w || 2*r >= dst.h) r = 0;
  for (int y = 0; y < dst.h;) {
    int rows = y == r ? dst.h - 2*r : 1;
    int inset = corner_inset(r, y < r ? y : dst.h - y - 1);
    int sx = inset * src.w / dst.w, sy = y * src.h / dst.h;
    int sh = (y + rows) * src.h / dst.h - sy;
    SDL_Rect from = {src.x + sx, src.y + sy, src.w - 2*sx, sh ? sh : 1};
    SDL_Rect to = {dst.x + inset, dst.y + y, dst.w - 2*inset, rows};
    SDL_RenderCopy(renderer, tex, &from, &to);
    y += rows;
  }
}

/* Vinyl disc artwork. spin animates a light sweep across the grooves. */
static void vinyl(int cx, int cy, int radius, bool spin) {
  float glow_p = (spin && !preview_mode)
                     ? (0.75f + 0.25f * sinf((float)SDL_GetTicks() * 0.005f))
                     : 1.0f;
  glow_circle(cx, cy, radius, alpha(accent, (int)(255.0f * glow_p)), 6);
  fill_circle(cx, cy, radius, mix(bg, panel, 0.6f));
  SDL_Color groove = mix(bg, textc, 0.09f);
  for (int r = radius - 3; r > radius * 34 / 100; r -= 4)
    ring(cx, cy, r, r - 1, groove);
  /* Light reflection: two opposite wedges of faint lines. */
  double base = spin ? SDL_GetTicks() / 900.0 : 0.6;
  color(alpha(textc, 16));
  for (int k = 0; k < 2; k++)
    for (int i = 0; i < 18; i++) {
      double a = base + k * M_PI + i * 0.022;
      int r0 = radius * 36 / 100, r1 = radius - 2;
      SDL_RenderDrawLine(renderer, cx + (int)(cos(a) * r0), cy + (int)(sin(a) * r0),
                         cx + (int)(cos(a) * r1), cy + (int)(sin(a) * r1));
    }
  int label_r = radius * 32 / 100;
  fill_circle(cx, cy, label_r, accent);
  ring(cx, cy, label_r, label_r - 2, mix(accent, textc, 0.25f));
  fill_circle(cx, cy, label_r / 4 > 2 ? label_r / 4 : 2, bg);
}
/* Expanding rings for live radio. */
static void pulse(int cx, int cy, int radius, bool on) {
  if (!on) return;
  for (int k = 0; k < 3; k++) {
    float t = (float)((SDL_GetTicks() + k * 600) % 1800) / 1800.0f;
    int r = radius + 2 + (int)(t * 18);
    ring(cx, cy, r, r - 2, alpha(accent, (int)(155 * (1 - t))));
  }
}
/* Synthetic spectrum bars with glowing tips; follows playback state smoothly. */
static void visualizer(int x, int y, int w, int h, int bars, bool on) {
  int gap = 2, bw = (w - gap * (bars - 1)) / bars;
  if (bw < 2) bw = 2;
  double t = SDL_GetTicks() / 1000.0;
  for (int i = 0; i < bars; i++) {
    double v = 0.08;
    if (on) {
      v = 0.22 + 0.5 * fabs(sin(t * 2.4 + i * 0.55)) * (0.6 + 0.4 * sin(t * 1.1 + i * 0.13));
      v += 0.18 * fabs(sin(t * 5.3 + i * 1.7));
      if (v > 1) v = 1;
    }
    int bh = (int)(v * h);
    if (bh < 2) bh = 2;
    int bx = x + i * (bw + gap);
    rounded(bx, y + h - bh, bw, bh, bw >= 4 ? 2 : 0,
            alpha(accent, (int)(90 + v * 165)));
    if (on && bh >= 5)
      rect(bx, y + h - bh, bw, 2, alpha(textc, (int)(85 + v * 140)));
  }
}
/* Accent play/pause button with halo, icon drawn in background color. */
static void play_disc(int cx, int cy, int radius, bool pause_icon) {
  int halo = radius >= 18 ? 6 : 4;
  glow_circle(cx, cy, radius, alpha(accent, 255), halo);
  fill_circle(cx, cy, radius, accent);
  if (pause_icon) {
    int h = (radius * 9) / 10;
    if (h < 8) h = 8;
    int bw = (radius * 26) / 100;
    if (bw < 2) bw = 2;
    int gap = bw;
    int top = cy - h / 2;
    int left_x = cx - (gap / 2) - bw;
    int right_x = cx + ((gap + 1) / 2);
    rounded(left_x, top, bw, h, bw / 2, bg);
    rounded(right_x, top, bw, h, bw / 2, bg);
  } else {
    int s = ((radius * 9) / 10) | 1;
    if (s < 9) s = 9;
    triangle(cx - s / 3, cy - s / 2, s, bg);
  }
}
