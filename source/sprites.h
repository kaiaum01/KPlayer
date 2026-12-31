/* One cached texture per glyph, generated from the same vector paths as
   the offline PNG exporter. Tint and position never invalidate a texture. */
#include "vector_shapes.h"
enum { KP_SPR_CONTROLS=0, KP_SPR_CATEGORIES=1, KP_SPR_BUTTONS=2 };
enum { KP_PLAY=0, KP_PAUSE=1, KP_PREV=2, KP_REWIND=3, KP_FORWARD=4,
       KP_NEXT=5, KP_SHUFFLE=6, KP_REPEAT=7, KP_HEART=8,
       KP_HEART_ON=9, KP_VOLUME=10, KP_VOLUME_LOW=11,
       KP_VOLUME_HIGH=12, KP_MUTE=13, KP_LIST=14,
       KP_SCREEN=15, KP_FULLSCREEN=16 };
typedef struct {
  SDL_Texture *texture;
  SDL_Rect bounds;
  int size;
} KpVectorGlyph;
static KpVectorGlyph kp_glyphs[3][17];
static SDL_Texture *kp_brand_texture;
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
static const int kp_sprite_cols[3] = {17, 6, 15};
static void kp_sprites_load(void) {
  int w, h, channels;
  unsigned char *cover = stbi_load("cover.png", &w, &h, &channels, 4);
  if (cover && w > 0 && h > 0) {
    enum { BRAND_SIZE = 64 };
    unsigned char icon[BRAND_SIZE * BRAND_SIZE * 4];
    for (int y = 0; y < BRAND_SIZE; y++) {
      int sy0 = y * h / BRAND_SIZE;
      int sy1 = (y + 1) * h / BRAND_SIZE;
      if (sy1 <= sy0) sy1 = sy0 + 1;
      for (int x = 0; x < BRAND_SIZE; x++) {
        int sx0 = x * w / BRAND_SIZE;
        int sx1 = (x + 1) * w / BRAND_SIZE;
        if (sx1 <= sx0) sx1 = sx0 + 1;
        unsigned sum_r = 0, sum_g = 0, sum_b = 0, sum_a = 0, cnt = 0;
        for (int sy = sy0; sy < sy1 && sy < h; sy++) {
          for (int sx = sx0; sx < sx1 && sx < w; sx++) {
            const unsigned char *p = &cover[((size_t)sy * (size_t)w + (size_t)sx) * 4];
            unsigned a = p[3];
            sum_r += p[0] * a;
            sum_g += p[1] * a;
            sum_b += p[2] * a;
            sum_a += a;
            cnt++;
          }
        }
        unsigned char *dst = &icon[(y * BRAND_SIZE + x) * 4];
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
    kp_brand_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                         SDL_TEXTUREACCESS_STATIC, BRAND_SIZE, BRAND_SIZE);
    if (kp_brand_texture && SDL_UpdateTexture(kp_brand_texture, NULL, icon, BRAND_SIZE * 4) != 0) {
      SDL_DestroyTexture(kp_brand_texture);
      kp_brand_texture = NULL;
    }
    if (kp_brand_texture) SDL_SetTextureBlendMode(kp_brand_texture, SDL_BLENDMODE_BLEND);
    stbi_image_free(cover);
  } else if (cover) {
    stbi_image_free(cover);
  }
}
static bool kp_prepare_glyph(KpVectorGlyph *glyph, int kind, int id, int cell) {
  if (glyph->texture && glyph->size >= cell) return true;
  if (kind == KP_SPR_BUTTONS && !bolddata) return false;
  unsigned char *mask = kp_vector_mask(kind,id,cell,cell<=64 ? 2 : 1,&boldfont);
  if (!mask) return false;
  unsigned char *rgba = malloc((size_t)cell*cell*4);
  if (!rgba) { free(mask); return false; }
  int left=cell,top=cell,right=-1,bottom=-1;
  for (int y=0;y<cell;y++) for (int x=0;x<cell;x++) {
    int i=y*cell+x;
    rgba[4*i]=rgba[4*i+1]=rgba[4*i+2]=255;
    rgba[4*i+3]=mask[i];
    if (mask[i]>10) {
      left=SDL_min(left,x); top=SDL_min(top,y);
      right=SDL_max(right,x); bottom=SDL_max(bottom,y);
    }
  }
  free(mask);
  if (right<left || bottom<top) { free(rgba); return false; }
  SDL_Texture *tex=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,
                                     SDL_TEXTUREACCESS_STATIC,cell,cell);
  bool ok=tex && SDL_UpdateTexture(tex,NULL,rgba,cell*4)==0 &&
          SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND)==0;
  free(rgba);
  if (!ok) {
    if (tex) SDL_DestroyTexture(tex);
    return glyph->texture!=NULL;
  }
  if (glyph->texture) SDL_DestroyTexture(glyph->texture);
  *glyph=(KpVectorGlyph){tex,{left,top,right-left+1,bottom-top+1},cell};
  return true;
}
static bool kp_sprite_tinted(int atlas, int id, int x, int y, int w, int h, SDL_Color tint) {
  if (atlas<0 || atlas>=3 || id<0 || id>=kp_sprite_cols[atlas] || w<=0 || h<=0) return false;
  KpVectorGlyph *glyph=&kp_glyphs[atlas][id];
  /* Two samples per screen pixel plus padding. Limit GPU memory on handhelds. */
  int cell=SDL_min(192,SDL_max(48,(int)ceilf(SDL_max(w,h)*ui.scale*3)));
  if (!kp_prepare_glyph(glyph,atlas,id,cell)) return false;
  SDL_Rect src=glyph->bounds;
  SDL_Rect dst=video_bounds(w,h,src.w,src.h,false);
  dst.x+=x; dst.y+=y;
  SDL_SetTextureColorMod(glyph->texture,tint.r,tint.g,tint.b);
  SDL_SetTextureAlphaMod(glyph->texture,tint.a);
  return SDL_RenderCopy(renderer,glyph->texture,&src,&dst)==0;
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
  for (int i=0;i<3;i++) {
    for (int j=0;j<kp_sprite_cols[i];j++) {
      KpVectorGlyph *glyph=&kp_glyphs[i][j];
      if (glyph->texture) SDL_DestroyTexture(glyph->texture);
      *glyph=(KpVectorGlyph){0};
    }
  }
}
