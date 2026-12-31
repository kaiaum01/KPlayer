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
static void hairline_h(int x, int y, int w, SDL_Color c) {
  if (w <= 0 || c.a == 0) return;
  float eff = ui_scale_f();
  if (!display_adaptive_active || eff <= 1.01f) {
    rect(x, y, w, 1, c);
    return;
  }
  int px = (int)lroundf((float)(ui.vp_x + x) * eff);
  int py = (int)lroundf((float)(ui.vp_y + y) * eff);
  int pw = SDL_max(1, (int)lroundf((float)w * eff));
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  color(c);
  SDL_RenderFillRect(renderer, &(SDL_Rect){px, py, pw, 1});
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
}
static void hairline_v(int x, int y, int h, SDL_Color c) {
  if (h <= 0 || c.a == 0) return;
  float eff = ui_scale_f();
  if (!display_adaptive_active || eff <= 1.01f) {
    rect(x, y, 1, h, c);
    return;
  }
  int px = (int)lroundf((float)(ui.vp_x + x) * eff);
  int py = (int)lroundf((float)(ui.vp_y + y) * eff);
  int ph = SDL_max(1, (int)lroundf((float)h * eff));
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  color(c);
  SDL_RenderFillRect(renderer, &(SDL_Rect){px, py, 1, ph});
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
}
static void top_sheen(int x, int y, int w, int r, SDL_Color c) {
  int inset = r > 2 ? r : 2;
  if (w > inset * 2 + 2)
    hairline_h(x + inset, y, w - inset * 2, c);
}

static void fill_circle_px(int cx, int cy, int radius, SDL_Color c) {
  if (radius <= 0) return;
  color(c);
  for (int y = -radius; y <= radius; y++) {
    int dx = (int)sqrt((double)radius * radius - (double)y * y);
    SDL_RenderDrawLine(renderer, cx - dx, cy + y, cx + dx, cy + y);
  }
}
static void fill_circle(int cx, int cy, int radius, SDL_Color c) {
  float eff = ui_scale_f();
  if (!display_adaptive_active || eff <= 1.01f) {
    fill_circle_px(cx, cy, radius, c);
    return;
  }
  int pcx = (int)lroundf((float)(ui.vp_x + cx) * eff);
  int pcy = (int)lroundf((float)(ui.vp_y + cy) * eff);
  int pr = SDL_max(1, (int)lroundf((float)radius * eff));
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  fill_circle_px(pcx, pcy, pr, c);
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
}
/* Annulus between inner and outer radius, row by row (no overdraw). */
static void ring_px(int cx, int cy, int outer, int inner, SDL_Color c) {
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
static void ring(int cx, int cy, int outer, int inner, SDL_Color c) {
  float eff = ui_scale_f();
  if (!display_adaptive_active || eff <= 1.01f) {
    ring_px(cx, cy, outer, inner, c);
    return;
  }
  int pcx = (int)lroundf((float)(ui.vp_x + cx) * eff);
  int pcy = (int)lroundf((float)(ui.vp_y + cy) * eff);
  int po = SDL_max(1, (int)lroundf((float)outer * eff));
  int pi = SDL_max(0, (int)lroundf((float)inner * eff));
  if (pi >= po) pi = po - 1;
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  ring_px(pcx, pcy, po, pi, c);
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
}
/* Corner inset of a rounded rectangle at row d (0 = top edge). */
static int corner_inset(int r, int d) {
  if (d >= r) return 0;
  return r - (int)sqrt((double)r * r - (r - d - .5) * (r - d - .5));
}
/* Rounded rectangle with a smooth vertical gradient (zero pixel overdraw). */
static void rounded_gradient_px(int x, int y, int w, int h, int r, SDL_Color top,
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
static void rounded_gradient(int x, int y, int w, int h, int r, SDL_Color top,
                             SDL_Color bottom) {
  float eff = ui_scale_f();
  if (!display_adaptive_active || eff <= 1.01f) {
    rounded_gradient_px(x, y, w, h, r, top, bottom);
    return;
  }
  int px = (int)lroundf((float)(ui.vp_x + x) * eff);
  int py = (int)lroundf((float)(ui.vp_y + y) * eff);
  int pw = SDL_max(1, (int)lroundf((float)w * eff));
  int ph = SDL_max(1, (int)lroundf((float)h * eff));
  int pr = (int)lroundf((float)r * eff);
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  rounded_gradient_px(px, py, pw, ph, pr, top, bottom);
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
}
static void rounded_outline_px(int x, int y, int w, int h, int r, SDL_Color c) {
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
/* Crisp rounded outline: 1px native on R36S, hairline physical pixels on HD/1080p+. */
static void rounded_outline(int x, int y, int w, int h, int r, SDL_Color c) {
  float eff = ui_scale_f();
  if (!display_adaptive_active || eff <= 1.01f) {
    rounded_outline_px(x, y, w, h, r, c);
    return;
  }
  int px = (int)lroundf((float)(ui.vp_x + x) * eff);
  int py = (int)lroundf((float)(ui.vp_y + y) * eff);
  int pw = SDL_max(1, (int)lroundf((float)w * eff));
  int ph = SDL_max(1, (int)lroundf((float)h * eff));
  int pr = (int)lroundf((float)r * eff);
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  rounded_outline_px(px, py, pw, ph, pr, c);
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
}
static void rounded_outline_inset(int x, int y, int w, int h, int r, int inset_px, SDL_Color c) {
  float eff = ui_scale_f();
  if (!display_adaptive_active || eff <= 1.01f) {
    int rr = r - inset_px;
    rounded_outline_px(x + inset_px, y + inset_px, w - 2 * inset_px, h - 2 * inset_px,
                       rr > 0 ? rr : 0, c);
    return;
  }
  int px = (int)lroundf((float)(ui.vp_x + x) * eff) + inset_px;
  int py = (int)lroundf((float)(ui.vp_y + y) * eff) + inset_px;
  int pw = SDL_max(1, (int)lroundf((float)w * eff) - 2 * inset_px);
  int ph = SDL_max(1, (int)lroundf((float)h * eff) - 2 * inset_px);
  int pr = SDL_max(0, (int)lroundf((float)r * eff) - inset_px);
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  rounded_outline_px(px, py, pw, ph, pr, c);
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
}
/* Soft hollow halo around a rounded rectangle: stacked 1px translucent outlines.
 * Never fills the interior, preventing alpha washout or horizontal stripe overdraw. */
static void glow_rect(int x, int y, int w, int h, int r, SDL_Color c, int size) {
  if (size <= 0 || c.a == 0) return;
  float eff = ui_scale_f();
  if (!display_adaptive_active || eff <= 1.01f) {
    for (int i = size; i >= 1; i--) {
      float falloff = 1.0f - (float)(i - 1) / (float)size;
      int a = (int)(c.a * 0.28f * falloff * falloff);
      if (a > 0)
        rounded_outline_px(x - i, y - i, w + 2 * i, h + 2 * i, r + i, alpha(c, a));
    }
    return;
  }
  int psize = SDL_max(1, (int)lroundf((float)size * eff));
  int px = (int)lroundf((float)(ui.vp_x + x) * eff);
  int py = (int)lroundf((float)(ui.vp_y + y) * eff);
  int pw = SDL_max(1, (int)lroundf((float)w * eff));
  int ph = SDL_max(1, (int)lroundf((float)h * eff));
  int pr = (int)lroundf((float)r * eff);
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  for (int i = psize; i >= 1; i--) {
    float falloff = 1.0f - (float)(i - 1) / (float)psize;
    int a = (int)(c.a * 0.28f * falloff * falloff);
    if (a > 0)
      rounded_outline_px(px - i, py - i, pw + 2 * i, ph + 2 * i, pr + i, alpha(c, a));
  }
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
}
/* Layers accumulate toward the center; callers draw the solid shape on top. */
static void glow_circle(int cx, int cy, int radius, SDL_Color c, int size) {
  for (int i = size; i >= 1; i--)
    fill_circle(cx, cy, radius + i, alpha(c, (int)(c.a * 0.07f)));
}
/* OLED obsidian panel card with vertical depth gradient and 1px top specular bevel. */
static void panel_card(int x, int y, int w, int h, int r) {
  int rr = r > 12 ? 12 : r;
  SDL_Color top = mix(elevated, panel, 0.35f);
  SDL_Color bot = panel;
  rounded_gradient(x, y, w, h, rr, top, bot);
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
    rounded_gradient(x, y, w, h, rr,
                     mix(elevated, accent, 0.22f), mix(panel, accent, 0.08f));
    rounded_outline(x, y, w, h, rr, accent);
    rounded_outline_inset(x, y, w, h, rr, 1, alpha(mix(accent, textc, 0.30f), 190));
    top_sheen(x + 2, y + 1, w - 4, ir, alpha(mix(accent, textc, 0.55f), 160));
  } else {
    rounded_gradient(x, y, w, h, rr, mix(base, elevated, 0.55f), base);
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
/* Sleek vertical scrollbar for OLED lists & readers. */
static void draw_scrollbar(int x, int y, int h, int offset, int visible, int total) {
  if (total <= visible || visible <= 0 || h <= 16) return;
  rounded(x, y, 3, h, 1, alpha(textc, 28));
  int thumb_h = (h * visible) / total;
  if (thumb_h < 18) thumb_h = 18;
  if (thumb_h > h) thumb_h = h;
  int max_off = total - visible;
  int thumb_y = y + (max_off > 0 ? (int)((long long)(h - thumb_h) * offset / max_off) : 0);
  if (thumb_y < y) thumb_y = y;
  if (thumb_y + thumb_h > y + h) thumb_y = y + h - thumb_h;
  rounded(x, thumb_y, 3, thumb_h, 1, alpha(accent, 215));
  rect(x, thumb_y, 3, 2, alpha(textc, 120));
}
/* Luminous seek/progress bar with obsidian track and specular knob tip. */
static void draw_progress_bar(int x, int y, int w, int h, double pct, bool focused) {
  if (w <= 4 || h <= 1) return;
  if (pct < 0.0) pct = 0.0;
  if (pct > 1.0) pct = 1.0;
  int rr = h / 2;
  if (focused)
    rounded_outline(x - 3, y - 4, w + 6, h + 8, rr + 4, alpha(accent, 110));
  rounded(x, y, w, h, rr, track_color());
  int fill = (int)(w * pct);
  if (fill > 0) {
    int fw = fill > h ? fill : h;
    if (fw > w) fw = w;
    rounded_gradient(x, y, fw, h, rr, mix(accent, textc, 0.22f), accent);
  }
  int kx = x + fill;
  int kr = h >= 5 ? 5 : 4;
  glow_circle(kx, y + h / 2, kr, alpha(accent, 195), 3);
  fill_circle(kx, y + h / 2, kr, textc);
  fill_circle(kx, y + h / 2, kr > 2 ? kr - 2 : 1, accent);
}
/* Obsidian beveled glass button with optional primary accent fill & focus halo. */
static void glass_btn(int x, int y, int w, int h, int r, bool primary, bool focus, bool active_state) {
  int rr = r > 12 ? 12 : r;
  if (primary || focus) {
    glow_rect(x, y, w, h, rr, alpha(accent, focus ? 170 : 120), 2);
    rounded_gradient(x, y, w, h, rr, mix(accent, textc, 0.16f), mix(accent, bg, 0.14f));
    rounded_outline(x, y, w, h, rr, focus ? mix(accent, textc, 0.42f) : mix(accent, textc, 0.18f));
    top_sheen(x + 1, y + 1, w - 2, rr, alpha(textc, 130));
  } else {
    SDL_Color top = active_state ? mix(elevated, accent, 0.20f) : mix(elevated, textc, 0.08f);
    SDL_Color bot = active_state ? mix(panel, accent, 0.08f) : panel;
    rounded_gradient(x, y, w, h, rr, top, bot);
    rounded_outline(x, y, w, h, rr, active_state ? accent : hairline());
    top_sheen(x + 1, y + 1, w - 2, rr, alpha(active_state ? accent : hairline_top(), active_state ? 175 : 135));
  }
}

static bool kp_dyn_accent_active = false;
static SDL_Color kp_dyn_raw_tint = {0, 0, 0, 0};

/* Ambient pure OLED black backdrop with subtle top wash of playing cover color. */
static void backdrop(void) {
  begin_full_screen_pass();
  color(bg);
  SDL_RenderClear(renderer);
  int fw = display_adaptive_active ? dev_w : W;
  int fh = display_adaptive_active ? dev_h : H;
  if (kp_dyn_accent_active && kp_dyn_raw_tint.a) {
    int wash_h = fh * 44 / 100;
    int band = 4;
    for (int y = 0; y < wash_h; y += band) {
      float t = 1.0f - (float)y / (float)(wash_h > 1 ? wash_h : 1);
      int a = (int)(26.0f * t * t);
      if (a > 0) rect(0, y, fw, band, alpha(accent, a));
    }
  }
  begin_ui_pass();
}

/* Sample once on decode. Strongly prefer vivid saturated pixels over white/black borders. */
static SDL_Color artwork_color(const Uint8 *rgba, int w, int h) {
  double sum[3] = {0.0, 0.0, 0.0}, weight = 0.0;
  int sy = h / 32 + 1, sx = w / 32 + 1;
  for (int y = 0; y < h; y += sy) {
    for (int x = 0; x < w; x += sx) {
      const Uint8 *p = rgba + 4 * (y * w + x);
      if (p[3] < 128) continue;
      int mx = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]);
      int mn = p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]);
      int chroma = mx - mn;
      /* Deprioritize near-black / near-white neutral pixels unless whole image is monochrome */
      double k = (chroma > 28 && mx > 36 && mn < 232)
                     ? (12.0 + (double)chroma * (double)chroma / 6.0)
                     : (0.4 + (double)chroma * 0.15);
      sum[0] += p[0] * k;
      sum[1] += p[1] * k;
      sum[2] += p[2] * k;
      weight += k;
    }
  }
  if (weight <= 0.0) return (SDL_Color){0};
  int r = (int)lround(sum[0] / weight);
  int g = (int)lround(sum[1] / weight);
  int b = (int)lround(sum[2] / weight);
  return (SDL_Color){(Uint8)(r < 0 ? 0 : r > 255 ? 255 : r),
                     (Uint8)(g < 0 ? 0 : g > 255 ? 255 : g),
                     (Uint8)(b < 0 ? 0 : b > 255 ? 255 : b), 255};
}

static float kp_hue_to_rgb(float p, float q, float t) {
  if (t < 0.0f) t += 1.0f;
  if (t > 1.0f) t -= 1.0f;
  if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
  if (t < 0.5f) return q;
  if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
  return p;
}

static SDL_Color kp_accent_fg_for(SDL_Color c) {
  float lum = 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
  return lum > 142.0f ? (SDL_Color){0, 0, 0, 255} : (SDL_Color){255, 255, 255, 255};
}

/* Clamp extracted artwork RGB in HSL space so every cover gives a vivid, high-contrast OLED accent. */
static SDL_Color kp_normalize_accent(SDL_Color raw, SDL_Color fallback) {
  if (!raw.a) return fallback;
  float r = raw.r / 255.0f, g = raw.g / 255.0f, b = raw.b / 255.0f;
  float mx = fmaxf(r, fmaxf(g, b)), mn = fminf(r, fminf(g, b));
  float d = mx - mn;
  float l = (mx + mn) * 0.5f;
  float s = 0.0f;
  if (d > 0.0001f) s = l > 0.5f ? d / (2.0f - mx - mn) : d / (mx + mn);
  if (s < 0.14f) return mix(fallback, raw, 0.22f);
  float h = 0.0f;
  if (mx == r) h = (g - b) / d + (g < b ? 6.0f : 0.0f);
  else if (mx == g) h = (b - r) / d + 2.0f;
  else h = (r - g) / d + 4.0f;
  h /= 6.0f;
  /* Keep vivid jewel saturation and bright OLED legibility */
  if (s < 0.62f) s = 0.62f;
  if (s > 0.92f) s = 0.92f;
  if (l < 0.54f) l = 0.54f;
  if (l > 0.66f) l = 0.66f;
  float q = l < 0.5f ? l * (1.0f + s) : l + s - l * s;
  float p = 2.0f * l - q;
  return (SDL_Color){
      (Uint8)lroundf(kp_hue_to_rgb(p, q, h + 1.0f / 3.0f) * 255.0f),
      (Uint8)lroundf(kp_hue_to_rgb(p, q, h) * 255.0f),
      (Uint8)lroundf(kp_hue_to_rgb(p, q, h - 1.0f / 3.0f) * 255.0f), 255};
}

static void kp_step_dynamic_accent(bool enabled, SDL_Color target_raw, bool has_art,
                                   SDL_Color base_accent, SDL_Color base_fg) {
  static bool initialized = false;
  static float cur_r = 29.0f, cur_g = 215.0f, cur_b = 96.0f;
  static Uint32 last_ms = 0;

  bool use_art = enabled && has_art && target_raw.a > 0;
  SDL_Color target = use_art ? kp_normalize_accent(target_raw, base_accent) : base_accent;
  kp_dyn_accent_active = use_art;
  kp_dyn_raw_tint = use_art ? target_raw : (SDL_Color){0, 0, 0, 0};

  Uint32 now = SDL_GetTicks();
  if (!initialized || preview_mode) {
    cur_r = target.r;
    cur_g = target.g;
    cur_b = target.b;
    initialized = true;
  } else {
    float dt = last_ms ? fminf(0.10f, (float)(now - last_ms) / 1000.0f) : 0.016f;
    float k = 1.0f - expf(-dt * 7.5f);
    cur_r += (target.r - cur_r) * k;
    cur_g += (target.g - cur_g) * k;
    cur_b += (target.b - cur_b) * k;
    float err = fabsf(target.r - cur_r) + fabsf(target.g - cur_g) + fabsf(target.b - cur_b);
    if (err < 2.0f) {
      cur_r = target.r;
      cur_g = target.g;
      cur_b = target.b;
    } else {
      ui_anim_kick(220);
    }
  }
  last_ms = now;

  accent = (SDL_Color){(Uint8)lroundf(cur_r), (Uint8)lroundf(cur_g), (Uint8)lroundf(cur_b), 255};
  accent_fg = use_art ? kp_accent_fg_for(accent) : base_fg;
}

static void player_backdrop(SDL_Texture *artwork, SDL_Color tint) {
  if (!artwork || !tint.a) { backdrop(); return; }
  begin_full_screen_pass();
  color(bg);
  SDL_RenderClear(renderer);
  int fw = display_adaptive_active ? dev_w : W;
  int fh = display_adaptive_active ? dev_h : H;
  SDL_Color wash = kp_normalize_accent(tint, accent);
  int band = 4;
  for (int y = 0; y < fh; y += band) {
    float t = 1.0f - (float)y / (float)(fh > 1 ? fh : 1);
    int a = (int)(58.0f * t * t);
    if (a > 0) rect(0, y, fw, band, alpha(wash, a));
  }
  begin_ui_pass();
}

/* Keep the middle in one blit. Only the rounded ends need individual physical-pixel rows. */
static void rounded_image(SDL_Texture *tex, SDL_Rect src, SDL_Rect dst, int r) {
  if (src.w <= 0 || src.h <= 0 || dst.w <= 0 || dst.h <= 0) return;
  float eff = ui_scale_f();
  bool hi = display_adaptive_active && eff > 1.01f;
  SDL_Rect pdst = dst;
  int pr = r;
  if (hi) {
    pdst = (SDL_Rect){
      (int)lroundf((float)(ui.vp_x + dst.x) * eff),
      (int)lroundf((float)(ui.vp_y + dst.y) * eff),
      SDL_max(1, (int)lroundf((float)dst.w * eff)),
      SDL_max(1, (int)lroundf((float)dst.h * eff))
    };
    pr = (int)lroundf((float)r * eff);
    SDL_RenderSetScale(renderer, 1.0f, 1.0f);
    SDL_RenderSetViewport(renderer, NULL);
  }
  if (2 * pr >= pdst.w || 2 * pr >= pdst.h) pr = 0;
  for (int y = 0; y < pdst.h;) {
    int rows = y == pr ? pdst.h - 2 * pr : 1;
    int inset = corner_inset(pr, y < pr ? y : pdst.h - y - 1);
    int sx = inset * src.w / pdst.w, sy = y * src.h / pdst.h;
    int sh = (y + rows) * src.h / pdst.h - sy;
    SDL_Rect from = {src.x + sx, src.y + sy, src.w - 2 * sx, sh ? sh : 1};
    SDL_Rect to = {pdst.x + inset, pdst.y + y, pdst.w - 2 * inset, rows};
    SDL_RenderCopy(renderer, tex, &from, &to);
    y += rows;
  }
  if (hi) {
    SDL_RenderSetScale(renderer, ui.scale, ui.scale);
    SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
    SDL_RenderSetViewport(renderer, &vpr);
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
/* Synthetic spectrum bars with smooth peak-hold caps; follows playback state. */
static void visualizer(int x, int y, int w, int h, int bars, bool on) {
  static double peaks[32];
  static Uint32 last_tick = 0;
  Uint32 now_t = SDL_GetTicks();
  double dt = last_tick ? fmin(0.12, (double)(now_t - last_tick) / 1000.0) : 0.016;
  last_tick = now_t;
  if (bars > 32) bars = 32;
  int gap = 2, bw = (w - gap * (bars - 1)) / bars;
  if (bw < 2) bw = 2;
  double t = now_t / 1000.0;
  for (int i = 0; i < bars; i++) {
    double v = 0.08;
    if (on) {
      v = 0.22 + 0.5 * fabs(sin(t * 2.4 + i * 0.55)) * (0.6 + 0.4 * sin(t * 1.1 + i * 0.13));
      v += 0.18 * fabs(sin(t * 5.3 + i * 1.7));
      if (v > 1) v = 1;
    }
    if (v >= peaks[i]) peaks[i] = v;
    else peaks[i] = fmax(0.08, peaks[i] - dt * (on ? 0.42 : 0.85));
    int bh = (int)(v * h);
    if (bh < 2) bh = 2;
    int bx = x + i * (bw + gap);
    rounded(bx, y + h - bh, bw, bh, bw >= 4 ? 2 : 0,
            alpha(accent, (int)(92 + v * 163)));
    if (on && bh >= 5)
      rect(bx, y + h - bh, bw, 2, alpha(textc, (int)(95 + v * 140)));
    int ph = (int)(peaks[i] * h);
    if (ph < 2) ph = 2;
    if (ph > bh + 1)
      rect(bx, y + h - ph, bw, 2, alpha(mix(accent, textc, 0.55f), on ? 225 : 90));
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
