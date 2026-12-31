/* One cached texture per glyph, generated from the same vector paths as
   the offline PNG exporter. Tint and position never invalidate a texture. */
#include "vector_shapes.h"
enum { KP_SPR_CONTROLS=0, KP_SPR_CATEGORIES=1, KP_SPR_BUTTONS=2 };
enum { KP_PLAY=0, KP_PAUSE=1, KP_PREV=2, KP_REWIND=3, KP_FORWARD=4,
       KP_NEXT=5, KP_SHUFFLE=6, KP_REPEAT=7, KP_HEART=8,
       KP_HEART_ON=9, KP_VOLUME=10, KP_VOLUME_LOW=11,
       KP_VOLUME_HIGH=12, KP_MUTE=13, KP_LIST=14,
       KP_SCREEN=15, KP_FULLSCREEN=16 };
enum { KP_CAT_COUNT = 28 };
enum {
  KP_CAT_MUSIC = 0, KP_CAT_VIDEO = 1, KP_CAT_FOLDER = 2, KP_CAT_RADIO = 3,
  KP_CAT_IPTV = 4, KP_CAT_FOOTBALL = 5, KP_CAT_SMART = 6, KP_CAT_WEATHER = 7,
  KP_CAT_WIFI = 8, KP_CAT_OPTIONS = 9, KP_CAT_PODCAST = 10, KP_CAT_YOUTUBE = 11,
  KP_CAT_PORTS = 12, KP_CAT_DISCOVER = 13, KP_CAT_BLUETOOTH = 14,
  KP_CAT_OPT_CONTROLS = 15, KP_CAT_OPT_AUDIO = 16, KP_CAT_OPT_DISPLAY = 17,
  KP_CAT_OPT_HOME = 18, KP_CAT_OPT_SYSTEM = 19, KP_CAT_OPT_UPDATE = 20,
  KP_CAT_OPT_EXIT = 21, KP_CAT_HDR_HEADSET = 22, KP_CAT_HDR_CLOCK = 23,
  KP_CAT_HDR_WIFI = 24, KP_CAT_SEARCH = 25, KP_CAT_GLOBE = 26, KP_CAT_NEWS = 27
};
typedef struct {
  SDL_Texture *texture;
  SDL_Rect bounds;
  int size;
} KpVectorGlyph;
static KpVectorGlyph kp_glyphs[3][KP_CAT_COUNT];
static unsigned char *kp_brand_raw;
static int kp_brand_raw_w, kp_brand_raw_h;
static SDL_Texture *kp_brand_texture;
static int kp_brand_tex_size;
static SDL_Texture *kp_banner_texture;
static int kp_banner_width, kp_banner_height;
static const char *kp_banner_path;

static const char *weather_banner(int code, bool day, int hour) {
  if (code >= 95) return "sprites/weather-storm.jpg";
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "sprites/weather-snow.jpg";
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return "sprites/weather-rain.jpg";
  if (code == 45 || code == 48) return "sprites/weather-fog.jpg";
  if (code == 2 || code == 3) return "sprites/weather-cloud.jpg";
  if (!day) return "sprites/weather-night.jpg";
  if (hour >= 17 && hour <= 19) return "sprites/weather-sunset.jpg";
  return "sprites/weather-sun.jpg";
}
static const int kp_sprite_cols[3] = {17, KP_CAT_COUNT, 15};

static SDL_Texture *kp_brand_for_size(int target_px) {
  if (!kp_brand_raw || kp_brand_raw_w <= 0 || kp_brand_raw_h <= 0) return NULL;
  int sz = SDL_min(256, SDL_max(24, target_px));
  if (kp_brand_texture && kp_brand_tex_size == sz) return kp_brand_texture;
  unsigned char *icon = (unsigned char *)malloc((size_t)sz * (size_t)sz * 4);
  if (!icon) return kp_brand_texture;
  for (int y = 0; y < sz; y++) {
    int sy0 = y * kp_brand_raw_h / sz;
    int sy1 = (y + 1) * kp_brand_raw_h / sz;
    if (sy1 <= sy0) sy1 = sy0 + 1;
    for (int x = 0; x < sz; x++) {
      int sx0 = x * kp_brand_raw_w / sz;
      int sx1 = (x + 1) * kp_brand_raw_w / sz;
      if (sx1 <= sx0) sx1 = sx0 + 1;
      unsigned sum_r = 0, sum_g = 0, sum_b = 0, sum_a = 0, cnt = 0;
      for (int sy = sy0; sy < sy1 && sy < kp_brand_raw_h; sy++) {
        for (int sx = sx0; sx < sx1 && sx < kp_brand_raw_w; sx++) {
          const unsigned char *p = &kp_brand_raw[((size_t)sy * (size_t)kp_brand_raw_w + (size_t)sx) * 4];
          unsigned a = p[3];
          sum_r += p[0] * a;
          sum_g += p[1] * a;
          sum_b += p[2] * a;
          sum_a += a;
          cnt++;
        }
      }
      unsigned char *dst = &icon[((size_t)y * (size_t)sz + (size_t)x) * 4];
      if (sum_a > 0 && cnt > 0) {
        dst[0] = (unsigned char)(sum_r / sum_a);
        dst[1] = (unsigned char)(sum_g / sum_a);
        dst[2] = (unsigned char)(sum_b / sum_a);
        dst[3] = (unsigned char)(sum_a / cnt);
      } else {
        dst[0] = dst[1] = dst[2] = dst[3] = 0;
      }
    }
  }
  SDL_Texture *tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                       SDL_TEXTUREACCESS_STATIC, sz, sz);
  if (tex && SDL_UpdateTexture(tex, NULL, icon, sz * 4) == 0 &&
      SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND) == 0) {
    if (kp_brand_texture) SDL_DestroyTexture(kp_brand_texture);
    kp_brand_texture = tex;
    kp_brand_tex_size = sz;
  } else if (tex) {
    SDL_DestroyTexture(tex);
  }
  free(icon);
  return kp_brand_texture;
}

static void kp_sprites_load(void) {
  int w, h, channels;
  unsigned char *cover = stbi_load("cover.png", &w, &h, &channels, 4);
  if (cover && w > 0 && h > 0) {
    if (kp_brand_raw) stbi_image_free(kp_brand_raw);
    kp_brand_raw = cover;
    kp_brand_raw_w = w;
    kp_brand_raw_h = h;
    kp_brand_tex_size = 0;
    kp_brand_for_size((int)ceilf(24.0f * ui_scale_f()));
  } else if (cover) {
    stbi_image_free(cover);
  }
}

static bool kp_prepare_glyph(KpVectorGlyph *glyph, int kind, int id, int cell) {
  if (glyph->texture && abs(glyph->size - cell) <= 1) return true;
  if (kind == KP_SPR_BUTTONS && !bolddata) return false;
  /* Adaptive supersampling for razor-sharp 1:1 physical-pixel edges without GPU 3x loss. */
  int ss = cell <= 36 ? 4 : cell <= 88 ? 3 : cell <= 180 ? 2 : 1;
  unsigned char *mask = kp_vector_mask(kind, id, cell, ss, &boldfont);
  if (!mask) return false;
  unsigned char *rgba = malloc((size_t)cell * (size_t)cell * 4);
  if (!rgba) { free(mask); return false; }
  int left = cell, top = cell, right = -1, bottom = -1;
  for (int y = 0; y < cell; y++) for (int x = 0; x < cell; x++) {
    int i = y * cell + x;
    rgba[4*i] = rgba[4*i+1] = rgba[4*i+2] = 255;
    rgba[4*i+3] = mask[i];
    if (mask[i] > 8) {
      left = SDL_min(left, x); top = SDL_min(top, y);
      right = SDL_max(right, x); bottom = SDL_max(bottom, y);
    }
  }
  free(mask);
  if (right < left || bottom < top) { free(rgba); return false; }
  /* 1px clean bleed margin prevents linear filtering from clipping tight icon edges. */
  if (left > 0) left--;
  if (top > 0) top--;
  if (right < cell - 1) right++;
  if (bottom < cell - 1) bottom++;
  SDL_Texture *tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                       SDL_TEXTUREACCESS_STATIC, cell, cell);
  bool ok = tex && SDL_UpdateTexture(tex, NULL, rgba, cell * 4) == 0 &&
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND) == 0;
  free(rgba);
  if (!ok) {
    if (tex) SDL_DestroyTexture(tex);
    return glyph->texture != NULL;
  }
  if (glyph->texture) SDL_DestroyTexture(glyph->texture);
  *glyph = (KpVectorGlyph){tex, {left, top, right - left + 1, bottom - top + 1}, cell};
  return true;
}

static bool kp_sprite_tinted(int atlas, int id, int x, int y, int w, int h, SDL_Color tint) {
  if (atlas < 0 || atlas >= 3 || id < 0 || id >= kp_sprite_cols[atlas] || w <= 0 || h <= 0) return false;
  KpVectorGlyph *glyph = &kp_glyphs[atlas][id];
  float eff = ui_scale_f();
  /* Shapes span ~74% of [-1,1] cell, so 1.35x yields ~1.00:1 cropped physical pixel mapping. */
  int cell = SDL_min(256, SDL_max(16, (int)ceilf((float)SDL_max(w, h) * eff * 1.35f)));
  if (!kp_prepare_glyph(glyph, atlas, id, cell)) return false;
  SDL_Rect src = glyph->bounds;
  SDL_Rect dst = video_bounds(w, h, src.w, src.h, false);
  dst.x += x; dst.y += y;
  SDL_SetTextureColorMod(glyph->texture, tint.r, tint.g, tint.b);
  SDL_SetTextureAlphaMod(glyph->texture, tint.a);
  if (!display_adaptive_active || eff <= 1.01f)
    return SDL_RenderCopy(renderer, glyph->texture, &src, &dst) == 0;
  /* Snap glyph blit to exact integer physical pixels on HD/widescreen consoles. */
  SDL_Rect pdst = {
    (int)lroundf((float)(ui.vp_x + dst.x) * eff),
    (int)lroundf((float)(ui.vp_y + dst.y) * eff),
    SDL_max(1, (int)lroundf((float)dst.w * eff)),
    SDL_max(1, (int)lroundf((float)dst.h * eff))
  };
  SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  SDL_RenderSetViewport(renderer, NULL);
  int rc = SDL_RenderCopy(renderer, glyph->texture, &src, &pdst);
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vpr = {ui.vp_x, ui.vp_y, ui.vp_w, ui.vp_h};
  SDL_RenderSetViewport(renderer, &vpr);
  return rc == 0;
}
static bool kp_sprite(int atlas, int id, int x, int y, int w, int h) {
  return kp_sprite_tinted(atlas, id, x, y, w, h, accent);
}
static void kp_load_banner(const char *path) {
  if (kp_banner_path && !strcmp(path, kp_banner_path)) return;
  kp_banner_path = path;
  if (kp_banner_texture) SDL_DestroyTexture(kp_banner_texture);
  kp_banner_texture = NULL;
  int channels;
  unsigned char *pixels = stbi_load(path, &kp_banner_width, &kp_banner_height, &channels, 4);
  if (!pixels && strcmp(path, "sprites/banner.jpg"))
    pixels = stbi_load("sprites/banner.jpg", &kp_banner_width, &kp_banner_height, &channels, 4);
  if (!pixels)
    pixels = stbi_load("../../public/assets/previews/cinema_still.jpg", &kp_banner_width, &kp_banner_height, &channels, 4);
  if (!pixels) return;
  kp_banner_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                       kp_banner_width, kp_banner_height);
  if (kp_banner_texture && SDL_UpdateTexture(kp_banner_texture, NULL, pixels, kp_banner_width * 4) != 0) {
    SDL_DestroyTexture(kp_banner_texture);
    kp_banner_texture = NULL;
  }
  stbi_image_free(pixels);
}

static void kp_sprites_free(void) {
  if (kp_banner_texture) SDL_DestroyTexture(kp_banner_texture);
  kp_banner_texture = NULL;
  kp_banner_path = NULL;
  if (kp_brand_texture) SDL_DestroyTexture(kp_brand_texture);
  kp_brand_texture = NULL;
  kp_brand_tex_size = 0;
  if (kp_brand_raw) stbi_image_free(kp_brand_raw);
  kp_brand_raw = NULL;
  kp_brand_raw_w = kp_brand_raw_h = 0;
  for (int i = 0; i < 3; i++) {
    for (int j = 0; j < kp_sprite_cols[i]; j++) {
      KpVectorGlyph *glyph = &kp_glyphs[i][j];
      if (glyph->texture) SDL_DestroyTexture(glyph->texture);
      *glyph = (KpVectorGlyph){0};
    }
  }
}
