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

#include "../source/vector_shapes.h"

static void render_sdf_cell(unsigned char *atlas, int atlas_w, int row, int col, int cell,
                            int kind, int id) {
  unsigned char *alpha_buf=kp_vector_mask(kind,id,cell,4,g_font_ok ? &g_font : NULL);
  if (!alpha_buf) return;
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
