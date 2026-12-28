/* Standalone 2x HD SDF Vector Sprite Atlas Generator for K Player R36S.
 * Generates raw RGBA atlases for:
 *   controles.png  (17 cols x 7 rows, 96x96 cells  -> 1632x672)
 *   categorias.png ( 6 cols x 7 rows, 152x152 cells ->  912x1064)
 *   botoes.png     (15 cols x 7 rows, 128x128 cells -> 1920x896)
 * Uses 4x analytical SDF anti-aliasing + stb_truetype for keycap glyphs.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include "../source/vendor/stb_truetype.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct { unsigned char r, g, b; } Rgb;

static const Rgb ROW_COLORS[7] = {
    {255, 255, 255}, /* 0: white (color-modulated by SDL_SetTextureColorMod) */
    { 18,  20,  26}, /* 1: obsidian black */
    { 21, 128,  61}, /* 2: dark emerald */
    { 29, 215,  96}, /* 3: bright emerald */
    { 56, 189, 248}, /* 4: electric sky blue */
    {168,  85, 247}, /* 5: vivid purple */
    {239,  68,  68}, /* 6: crisp red */
};

static stbtt_fontinfo g_font;
static unsigned char *g_font_buf = NULL;
static int g_font_ok = 0;

static float clampf(float v, float lo, float hi) {
  return v < lo ? lo : v > hi ? hi : v;
}
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }

static float sd_circle(float px, float py, float cx, float cy, float r) {
  float dx = px - cx, dy = py - cy;
  return sqrtf(dx * dx + dy * dy) - r;
}

static float sd_box(float px, float py, float cx, float cy, float hx, float hy, float r) {
  float dx = fabsf(px - cx) - (hx - r);
  float dy = fabsf(py - cy) - (hy - r);
  float ax = maxf(dx, 0.0f), ay = maxf(dy, 0.0f);
  return sqrtf(ax * ax + ay * ay) + minf(maxf(dx, dy), 0.0f) - r;
}

static float sd_seg(float px, float py, float ax, float ay, float bx, float by, float r) {
  float pax = px - ax, pay = py - ay;
  float bax = bx - ax, bay = by - ay;
  float d = bax * bax + bay * bay;
  float h = d > 1e-6f ? clampf((pax * bax + pay * bay) / d, 0.0f, 1.0f) : 0.0f;
  float dx = pax - bax * h, dy = pay - bay * h;
  return sqrtf(dx * dx + dy * dy) - r;
}

static float sd_tri(float px, float py,
                    float ax, float ay, float bx, float by, float cx, float cy) {
  float e0x = bx - ax, e0y = by - ay;
  float e1x = cx - bx, e1y = cy - by;
  float e2x = ax - cx, e2y = ay - cy;
  float v0x = px - ax, v0y = py - ay;
  float v1x = px - bx, v1y = py - by;
  float v2x = px - cx, v2y = py - cy;
  float t0 = clampf((v0x * e0x + v0y * e0y) / (e0x * e0x + e0y * e0y), 0.0f, 1.0f);
  float t1 = clampf((v1x * e1x + v1y * e1y) / (e1x * e1x + e1y * e1y), 0.0f, 1.0f);
  float t2 = clampf((v2x * e2x + v2y * e2y) / (e2x * e2x + e2y * e2y), 0.0f, 1.0f);
  float p0x = v0x - e0x * t0, p0y = v0y - e0y * t0;
  float p1x = v1x - e1x * t1, p1y = v1y - e1y * t1;
  float p2x = v2x - e2x * t2, p2y = v2y - e2y * t2;
  float s = e0x * e2y - e0y * e2x;
  float d0 = p0x * p0x + p0y * p0y;
  float d1 = p1x * p1x + p1y * p1y;
  float d2 = p2x * p2x + p2y * p2y;
  float s0 = s * (v0x * e0y - v0y * e0x);
  float s1 = s * (v1x * e1y - v1y * e1x);
  float s2 = s * (v2x * e2y - v2y * e2x);
  float d = minf(d0, minf(d1, d2));
  float min_s = minf(s0, minf(s1, s2));
  return -sqrtf(d) * (min_s >= 0.0f ? 1.0f : -1.0f);
}

static float sd_rtri(float px, float py,
                     float ax, float ay, float bx, float by, float cx, float cy, float r) {
  return sd_tri(px, py, ax, ay, bx, by, cx, cy) - r;
}

static float sd_heart(float px, float py) {
  /* Centered normalized heart around (0,0), ~0.72 wide */
  float x = fabsf(px * 1.45f);
  float y = (0.34f - py) * 1.42f;
  if (y + x > 1.0f) {
    float dx = x - 0.25f, dy = y - 0.75f;
    return (sqrtf(dx * dx + dy * dy) - 0.35355339f) / 1.42f;
  }
  float dx1 = x, dy1 = y - 1.0f;
  float c = 0.5f * maxf(x + y, 0.0f);
  float dx2 = x - c, dy2 = y - c;
  float d = sqrtf(minf(dx1 * dx1 + dy1 * dy1, dx2 * dx2 + dy2 * dy2));
  float sign = (x - y < 0.0f) ? -1.0f : 1.0f;
  return (d * sign) / 1.42f;
}

static float sd_control(int id, float x, float y) {
  /* Normalized cell coordinates: x,y in [-1, 1], drawable safe area ~[-0.76, 0.76]. */
  const float sw = 0.068f;
  switch (id) {
    case 0: /* play */
      return sd_rtri(x, y, -0.34f, -0.50f, 0.52f, 0.0f, -0.34f, 0.50f, 0.075f);
    case 1: /* pause */
      return minf(sd_box(x, y, -0.25f, 0.0f, 0.145f, 0.54f, 0.06f),
                  sd_box(x, y,  0.25f, 0.0f, 0.145f, 0.54f, 0.06f));
    case 2: /* prev */
      return minf(sd_box(x, y, -0.44f, 0.0f, 0.095f, 0.50f, 0.045f),
                  sd_rtri(x, y, 0.44f, -0.44f, -0.22f, 0.0f, 0.44f, 0.44f, 0.06f));
    case 3: /* rewind */
      return minf(sd_rtri(x, y, 0.02f, -0.40f, -0.56f, 0.0f, 0.02f, 0.40f, 0.05f),
                  sd_rtri(x, y, 0.60f, -0.40f,  0.02f, 0.0f, 0.60f, 0.40f, 0.05f));
    case 4: /* forward */
      return minf(sd_rtri(x, y, -0.60f, -0.40f, -0.02f, 0.0f, -0.60f, 0.40f, 0.05f),
                  sd_rtri(x, y, -0.02f, -0.40f,  0.56f, 0.0f, -0.02f, 0.40f, 0.05f));
    case 5: /* next */
      return minf(sd_box(x, y, 0.44f, 0.0f, 0.095f, 0.50f, 0.045f),
                  sd_rtri(x, y, -0.44f, -0.44f, 0.22f, 0.0f, -0.44f, 0.44f, 0.06f));
    case 6: { /* shuffle */
      float d = sd_seg(x, y, -0.62f, 0.34f, -0.24f, 0.34f, sw);
      d = minf(d, sd_seg(x, y, -0.24f, 0.34f, 0.24f, -0.34f, sw));
      d = minf(d, sd_seg(x, y, 0.24f, -0.34f, 0.56f, -0.34f, sw));
      d = minf(d, sd_seg(x, y, -0.62f, -0.34f, -0.24f, -0.34f, sw));
      d = minf(d, sd_seg(x, y, -0.24f, -0.34f, -0.08f, -0.12f, sw));
      d = minf(d, sd_seg(x, y, 0.08f, 0.12f, 0.24f, 0.34f, sw));
      d = minf(d, sd_seg(x, y, 0.24f, 0.34f, 0.56f, 0.34f, sw));
      d = minf(d, sd_rtri(x, y, 0.44f, -0.52f, 0.72f, -0.34f, 0.44f, -0.16f, 0.025f));
      d = minf(d, sd_rtri(x, y, 0.44f,  0.16f, 0.72f,  0.34f, 0.44f,  0.52f, 0.025f));
      return d;
    }
    case 7: { /* repeat */
      float top = sd_box(x, y, 0.0f, 0.0f, 0.56f, 0.36f, 0.19f);
      float ring = fabsf(top) - sw;
      float d = maxf(ring, -sd_box(x, y, 0.36f, -0.36f, 0.18f, 0.14f, 0.0f));
      d = maxf(d, -sd_box(x, y, -0.36f, 0.36f, 0.18f, 0.14f, 0.0f));
      d = minf(d, sd_rtri(x, y, 0.16f, -0.54f, 0.44f, -0.36f, 0.16f, -0.18f, 0.025f));
      d = minf(d, sd_rtri(x, y, -0.16f, 0.18f, -0.44f, 0.36f, -0.16f, 0.54f, 0.025f));
      return d;
    }
    case 8: /* heart outline */
      return fabsf(sd_heart(x, y) + 0.03f) - 0.068f;
    case 9: /* heart filled */
      return sd_heart(x, y) - 0.025f;
    case 10: case 11: case 12: case 13: { /* volume variants */
      float d = sd_box(x, y, -0.44f, 0.0f, 0.18f, 0.22f, 0.04f);
      d = minf(d, sd_rtri(x, y, -0.38f, 0.0f, 0.04f, -0.48f, 0.04f, 0.48f, 0.04f));
      if (id == 13) { /* mute X */
        d = minf(d, sd_seg(x, y, 0.24f, -0.22f, 0.64f, 0.22f, 0.06f));
        d = minf(d, sd_seg(x, y, 0.64f, -0.22f, 0.24f, 0.22f, 0.06f));
      } else {
        int waves = id == 11 ? 1 : id == 10 ? 2 : 3;
        for (int w = 0; w < waves; w++) {
          float rad = 0.24f + w * 0.19f;
          float ang = atan2f(y, x - 0.02f);
          float arc = fabsf(sd_circle(x, y, 0.02f, 0.0f, rad)) - 0.048f;
          float lim = w == 0 ? 0.72f : w == 1 ? 0.68f : 0.64f;
          float clip = fabsf(ang) - lim;
          if (clip > 0.0f) {
            float ex = 0.02f + cosf(lim) * rad;
            float ey = (y >= 0.0f ? 1.0f : -1.0f) * sinf(lim) * rad;
            arc = sd_circle(x, y, ex, ey, 0.048f);
          }
          d = minf(d, arc);
        }
      }
      return d;
    }
    case 14: { /* list */
      float d = 1e5f;
      for (int i = -1; i <= 1; i++) {
        float yy = i * 0.34f;
        d = minf(d, sd_circle(x, y, -0.50f, yy, 0.085f));
        d = minf(d, sd_seg(x, y, -0.22f, yy, 0.56f, yy, 0.068f));
      }
      return d;
    }
    case 15: { /* screen / frame */
      float outer = fabsf(sd_box(x, y, 0.0f, -0.06f, 0.62f, 0.42f, 0.10f)) - 0.065f;
      float stand = sd_seg(x, y, -0.28f, 0.52f, 0.28f, 0.52f, 0.06f);
      float neck  = sd_seg(x, y, 0.0f, 0.34f, 0.0f, 0.52f, 0.06f);
      return minf(outer, minf(stand, neck));
    }
    case 16: { /* fullscreen corners */
      float d = 1e5f;
      float s[4][2] = {{-1,-1},{1,-1},{-1,1},{1,1}};
      for (int i = 0; i < 4; i++) {
        float sx = s[i][0], sy = s[i][1];
        d = minf(d, sd_seg(x, y, sx * 0.56f, sy * 0.52f, sx * 0.22f, sy * 0.52f, 0.068f));
        d = minf(d, sd_seg(x, y, sx * 0.56f, sy * 0.52f, sx * 0.56f, sy * 0.18f, 0.068f));
      }
      return d;
    }
  }
  return 1e5f;
}

static float sd_category(int id, float x, float y) {
  switch (id) {
    case 0: { /* Músicas: beamed eighth notes */
      float n1 = sd_circle(x * 0.90f, y, -0.32f, 0.38f, 0.18f);
      float n2 = sd_circle(x * 0.90f, y,  0.30f, 0.27f, 0.18f);
      float s1 = sd_seg(x, y, -0.19f, 0.36f, -0.19f, -0.44f, 0.055f);
      float s2 = sd_seg(x, y,  0.43f, 0.25f,  0.43f, -0.55f, 0.055f);
      float b1 = sd_seg(x, y, -0.19f, -0.44f, 0.43f, -0.55f, 0.075f);
      float b2 = sd_seg(x, y, -0.19f, -0.24f, 0.43f, -0.35f, 0.055f);
      return minf(minf(n1, n2), minf(minf(s1, s2), minf(b1, b2)));
    }
    case 1: { /* Vídeos: rounded cinema frame + play triangle */
      float frame = sd_box(x, y, 0.0f, 0.0f, 0.68f, 0.50f, 0.14f);
      float rim = fabsf(frame) - 0.060f;
      float tri = sd_rtri(x, y, -0.16f, -0.24f, 0.26f, 0.0f, -0.16f, 0.24f, 0.045f);
      return minf(rim, tri);
    }
    case 2: { /* Pastas: sleek folder silhouette */
      float tab = sd_box(x, y, -0.30f, -0.34f, 0.30f, 0.14f, 0.07f);
      float body = sd_box(x, y, 0.0f, 0.08f, 0.66f, 0.44f, 0.10f);
      float outer = minf(tab, body);
      float inner = sd_box(x, y, 0.0f, 0.12f, 0.53f, 0.31f, 0.05f);
      return maxf(outer, -inner);
    }
    case 3: { /* Rádio: receiver body + antenna + speaker dial + bars */
      float body = fabsf(sd_box(x, y, 0.0f, 0.14f, 0.66f, 0.42f, 0.10f)) - 0.055f;
      float ant = sd_seg(x, y, -0.36f, -0.26f, 0.34f, -0.58f, 0.048f);
      float dial = fabsf(sd_circle(x, y, -0.26f, 0.14f, 0.18f)) - 0.05f;
      float bar1 = sd_seg(x, y, 0.12f, 0.02f, 0.46f, 0.02f, 0.045f);
      float bar2 = sd_seg(x, y, 0.12f, 0.24f, 0.46f, 0.24f, 0.045f);
      return minf(minf(body, ant), minf(dial, minf(bar1, bar2)));
    }
    case 4: { /* IPTV: widescreen TV + bunny ears + stand */
      float tv = fabsf(sd_box(x, y, 0.0f, 0.06f, 0.66f, 0.42f, 0.10f)) - 0.058f;
      float ear1 = sd_seg(x, y, -0.02f, -0.36f, -0.32f, -0.64f, 0.048f);
      float ear2 = sd_seg(x, y,  0.02f, -0.36f,  0.32f, -0.64f, 0.048f);
      float base = sd_seg(x, y, -0.28f, 0.58f, 0.28f, 0.58f, 0.052f);
      float live = sd_circle(x, y, 0.0f, 0.06f, 0.13f);
      return minf(minf(tv, base), minf(minf(ear1, ear2), live));
    }
    case 5: { /* Futebol: crisp soccer ball with pentagon center + outer seams */
      float outer = fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.62f)) - 0.056f;
      /* Pentagon center approximated from 5 inward half-planes */
      float pent = -1e5f;
      for (int i = 0; i < 5; i++) {
        float ang = -0.5f * (float)M_PI + (float)i * (2.0f * (float)M_PI / 5.0f);
        float proj = x * cosf(ang) + y * sinf(ang) - 0.21f;
        if (proj > pent) pent = proj;
      }
      pent -= 0.02f;
      float seams = 1e5f;
      for (int i = 0; i < 5; i++) {
        float ang = -0.5f * (float)M_PI + (float)i * (2.0f * (float)M_PI / 5.0f) + (float)M_PI / 5.0f;
        float r0 = 0.24f, r1 = 0.51f;
        seams = minf(seams, sd_seg(x, y, cosf(ang)*r0, sinf(ang)*r0,
                                         cosf(ang)*r1, sinf(ang)*r1, 0.036f));
        float aL = ang - 0.34f, aR = ang + 0.34f;
        seams = minf(seams, sd_seg(x, y, cosf(ang)*r1, sinf(ang)*r1,
                                         cosf(aL)*0.60f, sinf(aL)*0.60f, 0.032f));
        seams = minf(seams, sd_seg(x, y, cosf(ang)*r1, sinf(ang)*r1,
                                         cosf(aR)*0.60f, sinf(aR)*0.60f, 0.032f));
      }
      return minf(outer, minf(pent, seams));
    }
  }
  return 1e5f;
}

static float sd_font_glyph_alpha(const char *text, float px, float py, float cell_w, float cell_h, float cap_h) {
  if (!g_font_ok || !text || !text[0]) return 0.0f;
  float scale = stbtt_ScaleForPixelHeight(&g_font, cap_h);
  int asc, desc, gap;
  stbtt_GetFontVMetrics(&g_font, &asc, &desc, &gap);
  float total_w = 0.0f;
  for (const char *p = text; *p; p++) {
    int a, b;
    stbtt_GetCodepointHMetrics(&g_font, (unsigned char)*p, &a, &b);
    total_w += (float)a * scale;
  }
  float pen_x = (cell_w - total_w) * 0.5f;
  float baseline = (cell_h + (float)(asc + desc) * scale) * 0.5f - (float)desc * scale * 0.14f;
  /* Simple glyph lookup rendered per-cell in render_button_cell instead for speed. */
  (void)px; (void)py; (void)pen_x; (void)baseline;
  return 0.0f;
}

static void stamp_text(unsigned char *alpha_buf, int cw, int ch, const char *text, float cap_h, int subtract) {
  if (!g_font_ok || !text || !text[0]) return;
  float scale = stbtt_ScaleForPixelHeight(&g_font, cap_h);
  int asc, desc, gap;
  stbtt_GetFontVMetrics(&g_font, &asc, &desc, &gap);
  float total_w = 0.0f;
  for (const char *p = text; *p; p++) {
    int a, b;
    stbtt_GetCodepointHMetrics(&g_font, (unsigned char)*p, &a, &b);
    total_w += (float)a * scale;
  }
  float pen_x = ((float)cw - total_w) * 0.5f;
  /* Optical vertical centering using 'H' bbox */
  int bx0, by0, bx1, by1;
  stbtt_GetCodepointBitmapBox(&g_font, 'H', scale, scale, &bx0, &by0, &bx1, &by1);
  float baseline = ((float)ch - (float)(by0 + by1)) * 0.5f;

  for (const char *p = text; *p; p++) {
    int bw, bh, ox, oy, a, b;
    unsigned char *bmp = stbtt_GetCodepointBitmap(&g_font, scale, scale, (unsigned char)*p, &bw, &bh, &ox, &oy);
    if (bmp) {
      for (int y = 0; y < bh; y++) {
        for (int x = 0; x < bw; x++) {
          int tx = (int)lroundf(pen_x) + ox + x;
          int ty = (int)lroundf(baseline) + oy + y;
          if (tx >= 0 && tx < cw && ty >= 0 && ty < ch) {
            size_t idx = (size_t)ty * (size_t)cw + (size_t)tx;
            int ga = bmp[y * bw + x];
            if (subtract) {
              int nv = (int)alpha_buf[idx] - ga;
              alpha_buf[idx] = (unsigned char)(nv < 0 ? 0 : nv);
            } else {
              if (ga > alpha_buf[idx]) alpha_buf[idx] = (unsigned char)ga;
            }
          }
        }
      }
      stbtt_FreeBitmap(bmp, NULL);
    }
    stbtt_GetCodepointHMetrics(&g_font, (unsigned char)*p, &a, &b);
    pen_x += (float)a * scale;
  }
}

static void render_sdf_cell(unsigned char *atlas, int atlas_w, int row, int col, int cell,
                            int kind, int id) {
  int ss = 4;
  float aa = 1.6f / (float)cell;
  unsigned char *alpha_buf = (unsigned char *)calloc((size_t)cell * (size_t)cell, 1);
  if (!alpha_buf) return;

  for (int py = 0; py < cell; py++) {
    for (int px = 0; px < cell; px++) {
      float cov = 0.0f;
      for (int sy = 0; sy < ss; sy++) {
        float y = (((float)py + ((float)sy + 0.5f) / (float)ss) / (float)cell) * 2.0f - 1.0f;
        for (int sx = 0; sx < ss; sx++) {
          float x = (((float)px + ((float)sx + 0.5f) / (float)ss) / (float)cell) * 2.0f - 1.0f;
          float d = 1e5f;
          if (kind == 0) d = sd_control(id, x, y);
          else if (kind == 1) d = sd_category(id, x, y);
          else {
            /* Buttons (botoes.png) */
            switch (id) {
              case 0: { /* D-Pad cross with center dimple and 4 directional arrow cutouts */
                float vbar = sd_box(x, y, 0.0f, 0.0f, 0.24f, 0.72f, 0.08f);
                float hbar = sd_box(x, y, 0.0f, 0.0f, 0.72f, 0.24f, 0.08f);
                float cross = minf(vbar, hbar);
                float dot = sd_circle(x, y, 0.0f, 0.0f, 0.10f);
                float up = sd_tri(x, y, 0.0f, -0.57f, -0.10f, -0.40f, 0.10f, -0.40f);
                float dn = sd_tri(x, y, 0.0f,  0.57f,  0.10f,  0.40f, -0.10f,  0.40f);
                float lf = sd_tri(x, y, -0.57f, 0.0f, -0.40f,  0.10f, -0.40f, -0.10f);
                float rt = sd_tri(x, y,  0.57f, 0.0f,  0.40f, -0.10f,  0.40f,  0.10f);
                float cut = minf(dot, minf(minf(up, dn), minf(lf, rt)));
                d = maxf(cross, -cut);
                break;
              }
              case 1: case 2: case 3: case 4: /* A, B, X, Y circular keycap */
                d = sd_circle(x, y, 0.0f, 0.0f, 0.72f);
                break;
              case 5: /* FN compact rounded keycap */
                d = sd_box(x, y, 0.0f, 0.0f, 0.74f, 0.50f, 0.22f);
                break;
              case 6: case 7: /* SELECT / START pill keycap */
                d = sd_box(x, y, 0.0f, 0.0f, 0.86f, 0.34f, 0.30f);
                break;
              case 8: case 9: /* L3 / R3 analog click badge */
                d = minf(fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.76f)) - 0.075f,
                         sd_circle(x, y, 0.0f, 0.0f, 0.59f));
                break;
              case 10: case 11: case 12: case 13: /* L1, L2, R1, R2 bumper keycaps */
                d = sd_box(x, y, 0.0f, 0.0f, 0.80f, 0.50f, 0.18f);
                break;
              case 14: { /* Analog thumbstick */
                float outer = fabsf(sd_circle(x, y, 0.0f, 0.0f, 0.74f)) - 0.08f;
                float inner = sd_circle(x, y, 0.0f, 0.0f, 0.42f);
                d = minf(outer, inner);
                break;
              }
            }
          }
          cov += clampf(0.5f - d / aa, 0.0f, 1.0f);
        }
      }
      cov /= (float)(ss * ss);
      alpha_buf[py * cell + px] = (unsigned char)lroundf(clampf(cov, 0.0f, 1.0f) * 255.0f);
    }
  }

  /* Cut out crisp bold vector typography for button keycaps */
  if (kind == 2) {
    static const char *labels[15] = {
        NULL, "A", "B", "X", "Y", "FN", "SELECT", "START",
        "L3", "R3", "L1", "L2", "R1", "R2", NULL
    };
    if (labels[id]) {
      float cap = (id >= 1 && id <= 4) ? (cell * 0.52f)
                : (id == 5)            ? (cell * 0.34f)
                : (id == 6 || id == 7) ? (cell * 0.21f)
                : (id == 8 || id == 9) ? (cell * 0.33f)
                                       : (cell * 0.36f);
      stamp_text(alpha_buf, cell, cell, labels[id], cap, 1);
    }
  }

  Rgb rgb = ROW_COLORS[row];
  int ox = col * cell, oy = row * cell;
  for (int py = 0; py < cell; py++) {
    for (int px = 0; px < cell; px++) {
      unsigned char a = alpha_buf[py * cell + px];
      size_t idx = ((size_t)(oy + py) * (size_t)atlas_w + (size_t)(ox + px)) * 4;
      atlas[idx + 0] = rgb.r;
      atlas[idx + 1] = rgb.g;
      atlas[idx + 2] = rgb.b;
      atlas[idx + 3] = a;
    }
  }
  free(alpha_buf);
}

static int generate_atlas(const char *raw_path, int kind, int cols, int cell) {
  int w = cols * cell, h = 7 * cell;
  unsigned char *buf = (unsigned char *)calloc((size_t)w * (size_t)h * 4, 1);
  if (!buf) return 1;
  for (int row = 0; row < 7; row++) {
    for (int col = 0; col < cols; col++) {
      render_sdf_cell(buf, w, row, col, cell, kind, col);
    }
  }
  FILE *f = fopen(raw_path, "wb");
  if (!f) { free(buf); return 1; }
  fwrite(buf, 1, (size_t)w * (size_t)h * 4, f);
  fclose(f);
  free(buf);
  printf("Wrote %s (%dx%d, cell=%d)\n", raw_path, w, h, cell);
  return 0;
}

int main(void) {
  (void)sd_font_glyph_alpha;
  FILE *ff = fopen("ports/kplayer/fonts/Bold.ttf", "rb");
  if (ff) {
    fseek(ff, 0, SEEK_END);
    long sz = ftell(ff);
    fseek(ff, 0, SEEK_SET);
    if (sz > 0 && sz < 16 * 1024 * 1024) {
      g_font_buf = (unsigned char *)malloc((size_t)sz);
      if (g_font_buf && fread(g_font_buf, 1, (size_t)sz, ff) == (size_t)sz) {
        g_font_ok = stbtt_InitFont(&g_font, g_font_buf, stbtt_GetFontOffsetForIndex(g_font_buf, 0));
      }
    }
    fclose(ff);
  }
  if (!g_font_ok) fprintf(stderr, "Warning: could not load Bold.ttf\n");

  int rc = 0;
  rc |= generate_atlas("/tmp/controles.rgba",  0, 17, 96);
  rc |= generate_atlas("/tmp/categorias.rgba", 1,  6, 152);
  rc |= generate_atlas("/tmp/botoes.rgba",     2, 15, 128);
  free(g_font_buf);
  return rc;
}
