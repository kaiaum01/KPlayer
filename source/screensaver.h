/* Native R36S Screensaver (Protetor de Tela) — Mode 13 (v2.1.0).
 * Activates automatically after configurable idle timeout (30s / 60s / 2m / 5m)
 * while playing Music or Radio, or on-demand from Options -> Protetor de tela.
 *
 * Features (v3.3.1):
 * - 10 hypnotic MilkDrop / Winamp / WMP Alchemy-inspired audio-reactive visualizers + Auto cycle:
 *   1) MilkDrop Plasma    2) Alquimia Fractal     3) Túnel Hiperespaço   4) Nebulosa Líquida   5) Espirógrafo Áureo
 *   6) Vórtice Caleid.    7) Supernova 3D         8) Ondas de Seda       9) Rede Sináptica    10) Corona Solar
 * - Optional Clock (time + formatted date) & live Open-Meteo Weather badge
 * - Optional synchronized Music Lyrics (.LRC / plain) over the live visualizer background
 * - Live in-screensaver controls: L1/R1 switch visualizer, X toggle lyrics, Y toggle clock/weather
 */

static const int ss_timeout_secs[] = {0, 30, 60, 120, 300};
static const char *ss_timeout_labels[] = {
    "Desativado", "30 segundos", "60 segundos", "2 minutos", "5 minutos"
};
#define SS_TIMEOUT_COUNT 5

static const char *ss_viz_labels[] = {
    "Auto (Alternar)",
    "MilkDrop Plasma",
    "Alquimia Fractal",
    "Túnel Hiperespaço",
    "Nebulosa Líquida",
    "Espirógrafo Áureo",
    "Vórtice Caleid.",
    "Supernova 3D",
    "Ondas de Seda",
    "Rede Sináptica",
    "Corona Solar"
};
#define SS_VIZ_COUNT 11

static int ss_timeout_idx = 1;    /* Default: 30 segundos (v2.0.7+) */
static int ss_viz_style = 0;      /* Default: Auto (Alternar) */
static bool ss_show_clock = true; /* Default: Relogio, data e clima ON */
static bool ss_show_lyrics = true;/* Default: Letras sobre visualizador ON */

static int ss_return_mode = 4;
static uint32_t ss_last_input_tick = 0;
static uint32_t ss_entered_tick = 0;
static uint32_t ss_hint_until = 0;
static float ss_bands[32];
static float ss_peaks[32];

static void ss_touch_activity(void) {
  ss_last_input_tick = SDL_GetTicks();
}

static void ss_open(int ret_mode) {
  ss_return_mode = (ret_mode == 13) ? 4 : ret_mode;
  mode = 13;
  ss_entered_tick = SDL_GetTicks();
  ss_hint_until = ss_entered_tick + 4500;
  menu_dirty = true;
}

static void ss_check_idle(uint32_t now) {
  if (ss_timeout_idx <= 0 || ss_timeout_idx >= SS_TIMEOUT_COUNT) return;
  if (mode == 13 || mode == 1 || mode == 5 || mode == 6 || mode == 10 || mode == 12 || mode == 14) return;
  if (kp_upd_applying) return;
  if (!active || paused || (!playing_audio && !playing_radio)) return;
  if (ss_last_input_tick == 0) {
    ss_last_input_tick = now;
    return;
  }
  uint32_t limit_ms = (uint32_t)ss_timeout_secs[ss_timeout_idx] * 1000u;
  if (now - ss_last_input_tick >= limit_ms) {
    ss_open(mode);
  }
}

static SDL_Color ss_hsv_color(float h_deg, float s, float v, Uint8 a) {
  while (h_deg < 0.0f) h_deg += 360.0f;
  while (h_deg >= 360.0f) h_deg -= 360.0f;
  float c = v * s;
  float x = c * (1.0f - fabsf(fmodf(h_deg / 60.0f, 2.0f) - 1.0f));
  float m = v - c;
  float r = 0, g = 0, b = 0;
  if (h_deg < 60.0f)      { r = c; g = x; b = 0; }
  else if (h_deg < 120.0f){ r = x; g = c; b = 0; }
  else if (h_deg < 180.0f){ r = 0; g = c; b = x; }
  else if (h_deg < 240.0f){ r = 0; g = x; b = c; }
  else if (h_deg < 300.0f){ r = x; g = 0; b = c; }
  else                    { r = c; g = 0; b = x; }
  SDL_Color out = {
      (Uint8)fminf(255.0f, (r + m) * 255.0f),
      (Uint8)fminf(255.0f, (g + m) * 255.0f),
      (Uint8)fminf(255.0f, (b + m) * 255.0f),
      a
  };
  return out;
}

/* Musical multi-band spectrum + beat generator synchronized to playback clock */
static void ss_update_spectrum(float t, float *out_bass, float *out_mid, float *out_high) {
  bool live = active && !paused;
  float energy_scale = live ? 1.0f : 0.14f;
  unsigned seed = 37u;
  const char *src = title[0] ? title : (media_name[0] ? media_name : "kplayer");
  for (const unsigned char *p = (const unsigned char *)src; *p; p++)
    seed = seed * 31u + *p;
  float bpm_hz = 1.75f + (float)(seed % 55u) * 0.014f; /* ~105-150 BPM */
  float beat_phase = fmodf(t * bpm_hz, 1.0f);
  float kick = powf(fmaxf(0.0f, 1.0f - beat_phase * 2.8f), 2.2f);
  float snare = powf(fmaxf(0.0f, 1.0f - fabsf(beat_phase - 0.5f) * 5.0f), 2.0f);

  float bass_sum = 0.0f, mid_sum = 0.0f, high_sum = 0.0f;
  for (int i = 0; i < 32; i++) {
    float fi = (float)i / 31.0f;
    float w1 = 0.5f + 0.5f * sinf(t * (2.6f + fi * 4.5f) + fi * 9.0f + (float)(seed % 17u));
    float w2 = 0.5f + 0.5f * cosf(t * (4.1f + (1.0f - fi) * 3.8f) - fi * 6.5f);
    float w3 = 0.5f + 0.5f * sinf(t * 7.8f + (float)i * 1.37f);
    float raw = 0.16f + 0.42f * w1 * w2 + 0.20f * w3;
    if (i < 8) raw += kick * (0.58f - fi * 0.8f);
    else if (i < 20) raw += snare * 0.34f + kick * 0.14f;
    else raw += (snare * 0.26f + w3 * 0.24f);
    raw *= energy_scale;
    if (raw > 1.0f) raw = 1.0f;
    if (raw < 0.04f) raw = 0.04f;
    ss_bands[i] = ss_bands[i] * 0.48f + raw * 0.52f;
    if (ss_bands[i] > ss_peaks[i]) ss_peaks[i] = ss_bands[i];
    else {
      ss_peaks[i] -= 0.015f;
      if (ss_peaks[i] < ss_bands[i]) ss_peaks[i] = ss_bands[i];
    }
    if (i < 8) bass_sum += ss_bands[i];
    else if (i < 20) mid_sum += ss_bands[i];
    else high_sum += ss_bands[i];
  }
  *out_bass = bass_sum / 8.0f;
  *out_mid = mid_sum / 12.0f;
  *out_high = high_sum / 12.0f;
}

static void ss_draw_thick_line(int x0, int y0, int x1, int y1, SDL_Color c) {
  color(c);
  SDL_RenderDrawLine(renderer, x0, y0, x1, y1);
  SDL_RenderDrawLine(renderer, x0, y0 + 1, x1, y1 + 1);
  SDL_RenderDrawLine(renderer, x0 + 1, y0, x1 + 1, y1);
}

static void ss_clear_deep_bg(Uint8 r, Uint8 g, Uint8 b) {
  begin_full_screen_pass();
  color((SDL_Color){r, g, b, 255});
  SDL_RenderClear(renderer);
  ui_expand();
}

/* 1. "MilkDrop Plasma" — Lissajous chromatic ribbon + 3 interlaced breathing harmonic rings */
static void ss_viz_milkdrop_plasma(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(4, 3, 12);
  int cx = ui.width / 2, cy = ui.height / 2;
  float hue0 = fmodf(t * 24.0f, 360.0f);

  glow_circle(cx, cy, 62 + (int)(bass * 90.0f),
              ss_hsv_color(hue0 + 160.0f, 0.95f, 1.0f, (Uint8)(46 + bass * 45)), 22);
  glow_circle(cx + (int)(cosf(t * 0.8f) * 68.0f), cy + (int)(sinf(t * 0.6f) * 42.0f),
              48 + (int)(mid * 64.0f), ss_hsv_color(hue0, 0.92f, 0.95f, 40), 16);

  /* 3 interlaced phase-shifted MilkDrop rings */
  for (int layer = 0; layer < 3; layer++) {
    float r_base = 52.0f + (float)layer * 38.0f + bass * 30.0f;
    float phase = t * (1.25f + (float)layer * 0.4f) * (layer % 2 == 0 ? 1.0f : -1.0f);
    SDL_Color col = ss_hsv_color(hue0 + (float)layer * 95.0f, 0.96f, 1.0f, (Uint8)(230 - layer * 28));
    int px = 0, py = 0;
    const int steps = 72;
    for (int i = 0; i <= steps; i++) {
      float u = (float)i / (float)steps;
      float ang = u * 6.283185f + phase;
      int bi = (int)(u * 31.0f) % 32;
      float harm = sinf(ang * (3.0f + layer * 2.0f) + t * 3.0f) * (14.0f + mid * 28.0f)
                 + ss_bands[bi] * 30.0f;
      float rad = r_base + harm;
      int x = cx + (int)(cosf(ang) * rad * 1.18f);
      int y = cy + (int)(sinf(ang) * rad * 0.86f);
      if (i > 0) ss_draw_thick_line(px, py, x, y, col);
      px = x;
      py = y;
    }
  }

  /* Center Lissajous chromatic electric ribbon */
  float a_freq = 3.0f + sinf(t * 0.25f) * 0.5f;
  float b_freq = 4.0f + cosf(t * 0.2f) * 0.5f;
  int lx0 = 0, ly0 = 0;
  for (int i = 0; i <= 96; i++) {
    float u = (float)i / 96.0f * 6.283185f;
    float rx = (118.0f + bass * 46.0f);
    float ry = (90.0f + mid * 38.0f + high * 18.0f);
    int lx = cx + (int)(sinf(u * a_freq + t * 1.8f) * rx);
    int ly = cy + (int)(sinf(u * b_freq - t * 1.3f) * ry);
    if (i > 0) ss_draw_thick_line(lx0, ly0, lx, ly, ss_hsv_color(hue0 + 180.0f + i * 2.2f, 0.95f, 1.0f, 195));
    lx0 = lx;
    ly0 = ly;
  }
}

/* 2. "Alquimia Fractal" — 12-fold kaleidoscope mirrored petal arcs + inner breathing lotus */
static void ss_viz_alchemy_fractal(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(6, 3, 14);
  int cx = ui.width / 2, cy = ui.height / 2;
  float hue0 = fmodf(t * 28.0f, 360.0f);
  glow_circle(cx, cy, 42 + (int)(bass * 58.0f), ss_hsv_color(hue0, 0.95f, 1.0f, 92), 18);

  const int folds = 12;
  for (int f = 0; f < folds; f++) {
    float base_a = (float)f * (6.283185f / (float)folds) + t * 0.24f;
    float sign = (f % 2 == 0) ? 1.0f : -1.0f;
    SDL_Color fc = ss_hsv_color(hue0 + (float)f * 30.0f, 0.96f, 1.0f, 200);
    int px = 0, py = 0;
    for (int s = 0; s <= 12; s++) {
      float u = (float)s / 12.0f;
      float r = 24.0f + u * (190.0f + bass * 44.0f + mid * 28.0f);
      float twist = sinf(u * 4.2f + t * 2.3f) * (0.28f + ss_bands[(f + s) % 32] * 0.35f) * sign;
      int x = cx + (int)(cosf(base_a + twist) * r * 1.15f);
      int y = cy + (int)(sinf(base_a + twist) * r * 0.85f);
      if (s > 0) ss_draw_thick_line(px, py, x, y, fc);
      if (s == 8) fill_circle(x, y, 3 + (int)(high * 3.0f), ss_hsv_color(hue0 + f * 30.0f + 60.0f, 0.85f, 1.0f, 225));
      px = x;
      py = y;
    }
  }

  /* Breathing lotus core */
  int px = 0, py = 0;
  for (int i = 0; i <= 54; i++) {
    float a = (float)i / 54.0f * 6.283185f - t * 0.85f;
    float r = 56.0f + sinf(a * 6.0f + t * 3.2f) * (18.0f + mid * 28.0f) + bass * 20.0f;
    int x = cx + (int)(cosf(a) * r);
    int y = cy + (int)(sinf(a) * r);
    if (i > 0) ss_draw_thick_line(px, py, x, y, ss_hsv_color(hue0 + 155.0f, 0.96f, 1.0f, 232));
    px = x;
    py = y;
  }
}

/* 3. "Túnel Hiperespaço" — curved twisting wormhole + volumetric neon ribs + warp star streaks */
static void ss_viz_hyperspace(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(4, 3, 12);
  int cx = ui.width / 2, cy = ui.height / 2;
  float hue0 = fmodf(t * 32.0f, 360.0f);
  const int rings_n = 18;
  const int sides = 10;
  float speed = 0.52f + bass * 0.45f;

  for (int k = 0; k < rings_n; k++) {
    float z = fmodf((float)k / (float)rings_n + t * speed, 1.0f);
    float p = z * z;
    float rad = p * (360.0f + bass * 56.0f);
    if (rad < 6.0f) continue;
    int vx = cx + (int)(sinf(t * 1.1f + z * 3.5f) * (1.0f - p) * 110.0f);
    int vy = cy + (int)(cosf(t * 0.85f + z * 2.8f) * (1.0f - p) * 72.0f);
    float twist = t * 0.72f + z * 2.2f * sinf(t * 0.35f);
    Uint8 a = (Uint8)fminf(255.0f, p * 280.0f);
    SDL_Color rc = ss_hsv_color(hue0 + z * 210.0f + k * 7.0f, 0.96f, 1.0f, a);
    int px = 0, py = 0;
    for (int s = 0; s <= sides; s++) {
      float ang = twist + (float)s / (float)sides * 6.283185f;
      int bi = (s * 3 + k) % 32;
      float wob = 1.0f + ss_bands[bi] * 0.22f + (s % 2 == 0 ? 0.08f : -0.05f);
      int x = vx + (int)(cosf(ang) * rad * wob * 1.14f);
      int y = vy + (int)(sinf(ang) * rad * wob * 0.86f);
      if (s > 0) ss_draw_thick_line(px, py, x, y, rc);
      px = x;
      py = y;
    }
  }

  for (int s = 0; s < 28; s++) {
    float ang = (float)s * 2.39996f + t * 0.28f;
    float z = fmodf(t * (0.85f + (s % 5) * 0.16f + high * 0.5f) + (float)s * 0.19f, 1.0f);
    float r0 = z * z * 310.0f;
    float r1 = r0 + 16.0f + z * 38.0f + bass * 20.0f;
    color(ss_hsv_color(hue0 + 160.0f + s * 9.0f, 0.85f, 1.0f, (Uint8)(z * 210.0f)));
    SDL_RenderDrawLine(renderer, cx + (int)(cosf(ang) * r0), cy + (int)(sinf(ang) * r0),
                       cx + (int)(cosf(ang) * r1), cy + (int)(sinf(ang) * r1));
  }
  glow_circle(cx, cy, 18 + (int)(mid * 22.0f), ss_hsv_color(hue0 + 170.0f, 0.9f, 1.0f, 145), 10);
}

/* 4. "Nebulosa Líquida" — orbiting plasma wells + flowing liquid aurora curtains */
static void ss_viz_liquid_nebula(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(4, 5, 16);
  int cx = ui.width / 2, cy = ui.height / 2;
  float hue0 = fmodf(t * 20.0f + 160.0f, 360.0f);

  for (int i = 0; i < 6; i++) {
    float a = t * (0.45f + (float)i * 0.11f) + (float)i * 1.047f;
    int ox = cx + (int)(cosf(a * 1.2f) * (105.0f + 72.0f * sinf(t * 0.5f + i)));
    int oy = cy + (int)(sinf(a * 0.9f) * (76.0f + 48.0f * cosf(t * 0.4f + i)));
    int r = 46 + (int)(ss_bands[(i * 5) % 32] * 78.0f + bass * 42.0f);
    glow_circle(ox, oy, r, ss_hsv_color(hue0 + i * 54.0f, 0.95f, 1.0f, 68), 18);
  }

  for (int s = 0; s < 5; s++) {
    SDL_Color sc = ss_hsv_color(hue0 + 110.0f + s * 38.0f, 0.96f, 1.0f, (Uint8)(165 + high * 65));
    int px = 0, py = cy;
    for (int x = 0; x <= ui.width; x += 10) {
      float nx = (float)x / (float)ui.width;
      int bi = (int)(nx * 31.0f) % 32;
      int y = cy + (s - 2) * 26
            + (int)(sinf(nx * (4.5f + s * 1.1f) + t * (1.4f + s * 0.35f)) * (56.0f + mid * 42.0f))
            + (int)(cosf(nx * 9.5f - t * 2.1f + s * 1.4f) * (18.0f + ss_bands[bi] * 52.0f));
      if (x > 0) ss_draw_thick_line(px, py, x, y, sc);
      px = x;
      py = y;
    }
  }
}

/* 5. "Espirógrafo Áureo" — morphing dual hypotrochoid harmonic rose curves */
static void ss_viz_spirograph(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(5, 3, 12);
  int cx = ui.width / 2, cy = ui.height / 2;
  float hue0 = fmodf(t * 22.0f + 40.0f, 360.0f);
  float R = 148.0f + bass * 40.0f;
  float r = R * (0.27f + 0.14f * sinf(t * 0.31f));
  float d = R * (0.58f + 0.28f * cosf(t * 0.23f) + mid * 0.20f);

  glow_circle(cx, cy, 42 + (int)(bass * 48.0f), ss_hsv_color(hue0 + 180.0f, 0.9f, 1.0f, 52), 16);

  for (int layer = 0; layer < 2; layer++) {
    float mul = (layer == 0) ? 1.0f : -1.0f;
    float k_val = 3.0f + (layer == 0 ? sinf(t * 0.18f) * 1.5f : cosf(t * 0.14f) * 2.0f);
    SDL_Color lc = ss_hsv_color(hue0 + layer * 165.0f, 0.95f, 1.0f, (Uint8)(195 + high * 50));
    int px = 0, py = 0;
    const int steps = 140;
    for (int i = 0; i <= steps; i++) {
      float th = (float)i / (float)steps * 6.283185f * 4.0f + t * 0.4f * mul;
      int x = cx + (int)(((R - r) * cosf(th) + d * cosf(th * k_val + t * 1.1f * mul)) * 0.92f);
      int y = cy + (int)(((R - r) * sinf(th) - d * sinf(th * k_val - t * 0.9f * mul)) * 0.72f);
      if (i > 0) ss_draw_thick_line(px, py, x, y, lc);
      px = x;
      py = y;
    }
  }
}

/* 6. "Vórtice Caleid." — 8-sector symmetrical exploding fractal starburst */
static void ss_viz_kaleidoscope(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(5, 4, 14);
  int cx = ui.width / 2, cy = ui.height / 2;
  float hue0 = fmodf(t * 30.0f, 360.0f);
  const int sectors = 8;

  for (int s = 0; s < sectors; s++) {
    float base_a = (float)s / (float)sectors * 6.283185f + t * 0.36f;
    float flip = (s % 2 == 0) ? 1.0f : -1.0f;
    float ca = cosf(base_a), sa = sinf(base_a);
    for (int j = 0; j < 4; j++) {
      int bi = (s * 4 + j) % 32;
      float ang = t * (0.9f + j * 0.25f) + j * 0.55f;
      float dist = 58.0f + j * 42.0f + ss_bands[bi] * 48.0f + bass * 26.0f;
      float lx = cosf(ang * 0.6f) * dist;
      float ly = sinf(ang * 1.1f) * dist * 0.52f * flip;
      float sz = 12.0f + ss_bands[bi] * 22.0f + high * 10.0f;
      int x0 = cx + (int)((lx * 0.4f) * ca - (ly * 0.4f) * sa);
      int y0 = cy + (int)((lx * 0.4f) * sa + (ly * 0.4f) * ca);
      int x1 = cx + (int)((lx + sz) * ca - (ly - sz * 0.4f) * sa);
      int y1 = cy + (int)((lx + sz) * sa + (ly - sz * 0.4f) * ca);
      int x2 = cx + (int)(lx * ca - (ly + sz * 0.8f) * sa);
      int y2 = cy + (int)(lx * sa + (ly + sz * 0.8f) * ca);
      SDL_Color tc = ss_hsv_color(hue0 + s * 28.0f + j * 45.0f, 0.96f, 1.0f, (Uint8)(175 + mid * 70));
      ss_draw_thick_line(x0, y0, x1, y1, tc);
      ss_draw_thick_line(x1, y1, x2, y2, tc);
      ss_draw_thick_line(x2, y2, x0, y0, tc);
    }
  }
}

/* 7. "Supernova 3D" — rotating 3D geodesic sphere + latitude/longitude aurora arcs */
static void ss_viz_supernova3d(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(4, 5, 16);
  int cx = ui.width / 2, cy = ui.height / 2;
  float hue0 = fmodf(t * 24.0f + 190.0f, 360.0f);
  float ax = t * 0.52f, ay = t * 0.78f;
  float ca = cosf(ax), sa = sinf(ax), cb = cosf(ay), sb = sinf(ay);
  float rad = 128.0f + bass * 38.0f + mid * 18.0f;

  glow_circle(cx, cy, 42 + (int)(bass * 40.0f + high * 18.0f),
              ss_hsv_color(hue0 + 40.0f, 0.92f, 1.0f, 145), 14);

  /* Latitude rings */
  for (int lat = -3; lat <= 3; lat++) {
    float phi = (float)lat / 4.0f * 1.50f;
    float cr = cosf(phi), sy = sinf(phi);
    SDL_Color lc = ss_hsv_color(hue0 + (lat + 3) * 32.0f, 0.95f, 1.0f, lat == 0 ? 245 : 185);
    int px = 0, py = 0;
    for (int i = 0; i <= 28; i++) {
      float th = (float)i / 28.0f * 6.283185f;
      int bi = (abs(lat) * 4 + i) % 32;
      float disp = 1.0f + ss_bands[bi] * 0.22f * sinf(th * 4.0f + t * 3.5f);
      float x = cosf(th) * cr * disp, y = sy * disp, z = sinf(th) * cr * disp;
      float y1 = y * ca - z * sa, z1 = y * sa + z * ca;
      float x2 = x * cb + z1 * sb, z2 = -x * sb + z1 * cb;
      float persp = 3.2f / (3.2f - z2 * 0.9f);
      int sx = cx + (int)(x2 * rad * persp);
      int sy2 = cy + (int)(y1 * rad * persp);
      if (i > 0) ss_draw_thick_line(px, py, sx, sy2, lc);
      px = sx;
      py = sy2;
    }
  }

  /* Longitude arcs */
  for (int lon = 0; lon < 6; lon++) {
    float th = (float)lon / 6.0f * 6.283185f;
    SDL_Color lc = ss_hsv_color(hue0 + 180.0f + lon * 28.0f, 0.92f, 1.0f, 155);
    color(lc);
    int px = 0, py = 0;
    for (int i = 0; i <= 20; i++) {
      float phi = (float)i / 20.0f * 3.14159f - 1.5708f;
      int bi = (lon * 3 + i) % 32;
      float disp = 1.0f + ss_bands[bi] * 0.16f;
      float x = cosf(phi) * cosf(th) * disp, y = sinf(phi) * disp, z = cosf(phi) * sinf(th) * disp;
      float y1 = y * ca - z * sa, z1 = y * sa + z * ca;
      float x2 = x * cb + z1 * sb, z2 = -x * sb + z1 * cb;
      float persp = 3.2f / (3.2f - z2 * 0.9f);
      int sx = cx + (int)(x2 * rad * persp);
      int sy2 = cy + (int)(y1 * rad * persp);
      if (i > 0) SDL_RenderDrawLine(renderer, px, py, sx, sy2);
      px = sx;
      py = sy2;
    }
  }
}

/* 8. "Ondas de Seda" — 3D perspective undulating silk terrain grid + glowing horizon sun */
static void ss_viz_silk_waves(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(5, 4, 18);
  int cx = ui.width / 2;
  float hue0 = fmodf(t * 20.0f + 260.0f, 360.0f);

  glow_circle(cx, 172, 74 + (int)(bass * 26.0f + high * 12.0f),
              ss_hsv_color(hue0 + 35.0f, 0.95f, 1.0f, 140), 18);
  fill_circle(cx, 172, 62 + (int)(bass * 18.0f), ss_hsv_color(hue0 + 18.0f, 0.9f, 1.0f, 195));

  const int rows = 16;
  const int cols = 26;
  const float horizon = 178.0f;
  for (int r = rows - 1; r >= 0; r--) {
    float z = (float)(r + 1) / (float)rows;
    float persp = powf(z, 1.5f);
    float row_y = horizon + persp * (ui.height-175.0f);
    float spread = (float)ui.width * (0.28f + persp * 1.15f);
    SDL_Color rc = ss_hsv_color(hue0 + (float)r * 13.0f, 0.95f, 0.68f + persp * 0.32f,
                                (Uint8)(70 + persp * 180.0f));
    int px = 0, py = (int)row_y;
    for (int c = 0; c <= cols; c++) {
      float nx = (float)c / (float)cols - 0.5f;
      int bi = ((int)((fabsf(nx * 2.0f) * 0.65f + z * 0.35f) * 31.0f)) % 32;
      float wave_h = (sinf(nx * 10.0f + t * 2.4f + r * 0.45f) * 0.5f
                    + cosf(r * 0.55f - t * 3.8f + nx * 6.0f) * 0.5f)
                    * (22.0f + ss_bands[bi] * 78.0f + bass * 32.0f + mid * 14.0f)
                    * (0.25f + persp * 0.85f);
      int sx = cx + (int)(nx * spread);
      int sy = (int)(row_y - wave_h);
      if (c > 0) ss_draw_thick_line(px, py, sx, sy, rc);
      px = sx;
      py = sy;
    }
  }
}

/* 9. "Rede Sináptica" — drifting neural constellation graph + electric beat arcs */
static void ss_viz_synaptic(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(3, 4, 14);
  float hue0 = fmodf(t * 22.0f + 170.0f, 360.0f);
  const int n = 24;
  int nx[24], ny[24];
  for (int i = 0; i < n; i++) {
    float fi = (float)i;
    float fx = fmodf(0.1f + fi * 0.371f + sinf(t * (0.35f + (i % 5) * 0.08f) + fi) * 0.24f + 2.0f, 1.0f);
    float fy = fmodf(0.1f + fi * 0.619f + cosf(t * (0.29f + (i % 4) * 0.09f) + fi * 1.4f) * 0.24f + 2.0f, 1.0f);
    nx[i] = (int)(fx * (float)ui.width);
    ny[i] = (int)(fy * (float)ui.height);
  }
  float max_d = 126.0f + bass * 58.0f;
  for (int i = 0; i < n; i++) {
    for (int j = i + 1; j < n; j++) {
      float dx = (float)(nx[j] - nx[i]);
      float dy = (float)(ny[j] - ny[i]);
      float d = sqrtf(dx * dx + dy * dy);
      if (d < max_d) {
        float st = 1.0f - d / max_d;
        Uint8 a = (Uint8)(st * (145.0f + high * 105.0f));
        color(ss_hsv_color(hue0 + (i + j) * 8.0f, 0.96f, 1.0f, a));
        SDL_RenderDrawLine(renderer, nx[i], ny[i], nx[j], ny[j]);
        if (st > 0.62f && bass > 0.55f) {
          int mx = (nx[i] + nx[j]) / 2 + (int)(sinf(t * 24.0f + i) * 10.0f);
          int my = (ny[i] + ny[j]) / 2 + (int)(cosf(t * 20.0f + j) * 10.0f);
          SDL_RenderDrawLine(renderer, nx[i], ny[i], mx, my);
          SDL_RenderDrawLine(renderer, mx, my, nx[j], ny[j]);
        }
      }
    }
    int r = 3 + (int)(ss_bands[i % 32] * 6.0f + mid * 2.0f);
    SDL_Color nc = ss_hsv_color(hue0 + i * 14.0f, 0.95f, 1.0f, 230);
    glow_circle(nx[i], ny[i], r + 3, nc, 4);
    fill_circle(nx[i], ny[i], r, (SDL_Color){255, 255, 255, 240});
  }
}

/* 10. "Corona Solar" — blazing star sphere + magnetic plasma loops + swirling dust */
static void ss_viz_solar_corona(float t, float bass, float mid, float high) {
  ss_clear_deep_bg(10, 4, 4);
  int cx = ui.width / 2, cy = ui.height / 2;
  float sun_r = 68.0f + bass * 24.0f;

  /* Magnetic plasma coronal loops */
  for (int l = 0; l < 12; l++) {
    float ba = (float)l / 12.0f * 6.283185f + t * 0.28f;
    float span = 0.28f + 0.10f * sinf(t * 1.4f + l);
    float lh = sun_r * (1.42f + ss_bands[(l * 2) % 32] * 1.05f + mid * 0.35f);
    SDL_Color lc = ss_hsv_color(12.0f + (float)l * 4.0f, 0.98f, 1.0f, 210);
    int px = 0, py = 0;
    for (int s = 0; s <= 16; s++) {
      float u = (float)s / 16.0f;
      float ang = (ba - span) + u * (span * 2.0f);
      float rr = sun_r + sinf(u * 3.14159f) * (lh - sun_r);
      int x = cx + (int)(cosf(ang) * rr);
      int y = cy + (int)(sinf(ang) * rr);
      if (s > 0) ss_draw_thick_line(px, py, x, y, lc);
      px = x;
      py = y;
    }
  }

  /* Swirling solar wind dust */
  for (int i = 0; i < 36; i++) {
    float u = (float)i / 36.0f;
    float ang = u * 12.56637f + t * (0.7f + (i % 4) * 0.18f);
    float rr = sun_r * (1.45f + (i % 5) * 0.34f) + sinf(t * 3.0f + i) * 16.0f;
    int px = cx + (int)(cosf(ang) * rr * 1.24f);
    int py = cy + (int)(sinf(ang) * rr * 0.78f);
    fill_circle(px, py, (i % 3 == 0) ? 3 : 2, ss_hsv_color(34.0f + (i % 5) * 8.0f, 0.95f, 1.0f, (Uint8)(140 + high * 105)));
  }

  glow_circle(cx, cy, (int)(sun_r * 1.35f), ss_hsv_color(24.0f, 0.98f, 1.0f, 165), 22);
  fill_circle(cx, cy, (int)sun_r, (SDL_Color){255, 195, 72, 245});
  fill_circle(cx, cy, (int)(sun_r * 0.62f), (SDL_Color){255, 248, 215, 250});
}

static void ss_format_date_pt(char *out, size_t cap) {
  static const char *wdays[] = {
      "Domingo", "Segunda", "Terça", "Quarta", "Quinta", "Sexta", "Sábado"
  };
  static const char *months[] = {
      "jan", "fev", "mar", "abr", "mai", "jun",
      "jul", "ago", "set", "out", "nov", "dez"
  };
  time_t now = time(NULL);
  struct tm tmv;
  if (!localtime_r(&now, &tmv)) {
    snprintf(out, cap, "K PLAYER");
    return;
  }
  int wd = (tmv.tm_wday >= 0 && tmv.tm_wday < 7) ? tmv.tm_wday : 0;
  int mo = (tmv.tm_mon >= 0 && tmv.tm_mon < 12) ? tmv.tm_mon : 0;
  snprintf(out, cap, "%s, %02d de %s", wdays[wd], tmv.tm_mday, months[mo]);
}

static void ss_draw_clock_and_weather(float t) {
  /* Gentle anti-burn-in drift */
  int dx = (int)(sinf(t * 0.17f) * 10.0f);
  int dy = (int)(cosf(t * 0.13f) * 5.0f);

  time_t now = time(NULL);
  struct tm tmv;
  char hm[16] = "00:00";
  char sec[8] = ":00";
  if (localtime_r(&now, &tmv)) {
    snprintf(hm, sizeof(hm), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
    snprintf(sec, sizeof(sec), ":%02d", tmv.tm_sec);
  }
  char date_str[64];
  ss_format_date_pt(date_str, sizeof(date_str));

  WeatherState w;
  pthread_mutex_lock(&weather_mutex);
  w = weather_data;
  pthread_mutex_unlock(&weather_mutex);

  int bx = (ui.width-592)/2 + dx, by = 18 + dy, bw = 592, bh = 96;
  glow_rect(bx, by, bw, bh, 16, alpha(accent, 115), 3);
  rounded_gradient(bx, by, bw, bh, 16,
                   alpha(mix(elevated, accent, 0.10f), 198),
                   alpha(mix(bg, panel, 0.72f), 184));
  rounded_outline(bx, by, bw, bh, 16, alpha(mix(accent, textc, 0.25f), 115));

  label(hm, bx + 20, by + 10, 44, textc, 165);
  label(sec, bx + 156, by + 30, 18, accent, 52);
  label(date_str, bx + 22, by + 64, 15, muted, 240);

  rect(bx + 292, by + 16, 1, bh - 32, alpha(textc, 35));

  if (w.valid) {
    char tline[32];
    snprintf(tline, sizeof(tline), "%.12s°C", w.temp[0] ? w.temp : "--");
    label(tline, bx + 312, by + 12, 34, accent, 140);
    label(w.desc[0] ? w.desc : "Clima ao vivo", bx + 444, by + 18, 15, textc, 138);
    char meta[128];
    snprintf(meta, sizeof(meta), "%.28s • Min %.6s° / Máx %.6s°",
             w.city.name[0] ? w.city.name : "Local", w.tmin, w.tmax);
    label(meta, bx + 312, by + 62, 13, muted, 268);
  } else {
    label("Clima Open-Meteo", bx + 312, by + 20, 17, textc, 260);
    label("Configure cidade em Clima (botão X)", bx + 312, by + 48, 13, muted, 264);
  }
}

static void ss_draw_lyrics_overlay(void) {
  if (!playing_audio) return;
  if (lyric_count <= 0 && plain_count <= 0) return;

  int ly = (ss_show_clock ? 156 : 108) + (ui.height-H)/2;
  int lh = ss_show_clock ? 210 : 258;
  glow_rect(28, ly, ui.width - 56, lh, 18, alpha(accent, 65), 2);
  rounded_gradient(28, ly, ui.width - 56, lh, 18,
                   alpha(mix(panel, accent, 0.07f), 174),
                   alpha(bg, 158));
  rounded_outline(28, ly, ui.width - 56, lh, 18, alpha(textc, 48));

  if (lyric_count > 0) {
    int cur = current_lyric();
    int mid_y = ly + lh / 2 - 22;
    if (cur < 0) {
      centered(tr("Aguardando a letra..."), 44, mid_y + 4, ui.width - 88, 18, muted);
    } else {
      if (cur > 0) {
        centered(lyrics[cur - 1].text, 44, mid_y - 46, ui.width - 88, 15, alpha(muted, 210));
      }
      rounded(40, mid_y - 8, ui.width - 80, 44, 12, alpha(accent, 42));
      centered(lyrics[cur].text, 44, mid_y + 2, ui.width - 88, 21, textc);
      if (cur + 1 < lyric_count) {
        centered(lyrics[cur + 1].text, 44, mid_y + 52, ui.width - 88, 15, alpha(muted, 210));
      }
    }
  } else if (plain_count > 0) {
    int start = plain_scroll;
    if (start < 0) start = 0;
    for (int row = 0; row < 4 && start + row < plain_count; row++) {
      centered(plain_lyrics[start + row], 44, ly + 28 + row * 42, ui.width - 88,
               row == 1 ? 19 : 14, row == 1 ? textc : muted);
    }
  }
}

static void draw_screensaver(void) {
  uint32_t ticks = SDL_GetTicks();
  float t = (float)ticks / 1000.0f;
  float bass = 0.0f, mid = 0.0f, high = 0.0f;
  ss_update_spectrum(t, &bass, &mid, &high);

  int active_viz = ss_viz_style;
  if (active_viz <= 0 || active_viz >= SS_VIZ_COUNT) {
    /* Auto cycle every 18 seconds through all 10 visualizers (1..10) */
    active_viz = 1 + (int)((ticks / 18000u) % 10u);
  }

  switch (active_viz) {
  case 1: ss_viz_milkdrop_plasma(t, bass, mid, high); break;
  case 2: ss_viz_alchemy_fractal(t, bass, mid, high); break;
  case 3: ss_viz_hyperspace(t, bass, mid, high); break;
  case 4: ss_viz_liquid_nebula(t, bass, mid, high); break;
  case 5: ss_viz_spirograph(t, bass, mid, high); break;
  case 6: ss_viz_kaleidoscope(t, bass, mid, high); break;
  case 7: ss_viz_supernova3d(t, bass, mid, high); break;
  case 8: ss_viz_silk_waves(t, bass, mid, high); break;
  case 9: ss_viz_synaptic(t, bass, mid, high); break;
  default: ss_viz_solar_corona(t, bass, mid, high); break;
  }

  if (ss_show_clock)
    ss_draw_clock_and_weather(t);

  if (ss_show_lyrics)
    ss_draw_lyrics_overlay();

  /* Bottom Now-Playing & Visualizer Badge Strip */
  int ny = ui.height-72;
  glow_rect(24, ny, ui.width-48, 54, 14, alpha(accent, 105), 3);
  rounded_gradient(24, ny, ui.width-48, 54, 14,
                   alpha(mix(elevated, accent, 0.10f), 208),
                   alpha(mix(bg, panel, 0.76f), 194));
  rounded_outline(24, ny, ui.width-48, 54, 14, alpha(mix(accent, textc, 0.25f), 108));

  for (int i = 0; i < 4; i++) {
    int bh = 6 + (int)(ss_bands[i * 5] * 22.0f);
    rounded(40 + i * 7, ny + 38 - bh, 4, bh, 2, accent);
  }

  const char *main_t = title[0] ? title : (media_name[0] ? media_name : "Protetor de tela K PLAYER");
  const char *sub_t = playing_radio
                          ? "Rádio Online • Ao vivo"
                          : (artist[0] ? artist : (active ? "Tocando música" : "Modo visualização WMP"));
  label(main_t, 76, ny + 9, 16, textc, ui.width-280);
  label(sub_t, 76, ny + 30, 12, muted, ui.width-280);

  char vtag[56];
  snprintf(vtag, sizeof(vtag), "%d/10 • %.24s", active_viz, ss_viz_labels[active_viz]);
  rounded_gradient(ui.width-200, ny + 14, 164, 26, 10, alpha(accent, 52), alpha(accent, 22));
  rounded_outline(ui.width-200, ny + 14, 164, 26, 10, alpha(accent, 118));
  centered(vtag, ui.width-200, ny + 20, 164, 11, accent);

  if (ticks < ss_hint_until) {
    rounded_gradient(50, ny-32, ui.width-100, 24, 10, alpha(elevated, 220), alpha(panel, 206));
    rounded_outline(50, ny-32, ui.width-100, 24, 10, alpha(textc, 42));
    centered("L1/R1 Trocar efeito (10+)  •  X Letras  •  Y Relógio/Clima  •  Qualquer botão: Sair",
             50, ny-26, ui.width-100, 11, muted);
  }
}

static void screensaver_key(SDL_Keycode k) {
  ss_touch_activity();
  if (k == SDLK_q) {
    ss_viz_style = (ss_viz_style + SS_VIZ_COUNT - 1) % SS_VIZ_COUNT;
    ss_hint_until = SDL_GetTicks() + 3500;
    save_settings();
    return;
  }
  if (k == SDLK_e) {
    ss_viz_style = (ss_viz_style + 1) % SS_VIZ_COUNT;
    ss_hint_until = SDL_GetTicks() + 3500;
    save_settings();
    return;
  }
  if (k == SDLK_x || k == SDLK_SPACE) {
    ss_show_lyrics = !ss_show_lyrics;
    ss_hint_until = SDL_GetTicks() + 3500;
    save_settings();
    return;
  }
  if (k == SDLK_y || k == SDLK_m) {
    ss_show_clock = !ss_show_clock;
    ss_hint_until = SDL_GetTicks() + 3500;
    save_settings();
    return;
  }
  if (k == SDLK_TAB) {
    toggle_pause();
    return;
  }
  mode = ss_return_mode;
  menu_dirty = true;
}
