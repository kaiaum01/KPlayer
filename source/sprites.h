/* Optional player art atlases. Runtime requires only SDL2 and stb_image,
 * both already used by the native KPlayer. Falls back to vector UI if absent.
 * Grid sizes and glyph indices are documented in ports/kplayer/sprites/README.txt.
 */
enum { KP_SPR_CONTROLS=0, KP_SPR_CATEGORIES=1, KP_SPR_BUTTONS=2 };
enum { KP_PLAY=0, KP_PAUSE=1, KP_PREV=2, KP_REWIND=3, KP_FORWARD=4,
       KP_NEXT=5, KP_SHUFFLE=6, KP_REPEAT=7, KP_HEART=8,
       KP_HEART_ON=9, KP_VOLUME=10, KP_VOLUME_LOW=11,
       KP_VOLUME_HIGH=12, KP_MUTE=13, KP_LIST=14,
       KP_SCREEN=15, KP_FULLSCREEN=16 };
static SDL_Texture *kp_atlases[3];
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
static SDL_Rect kp_sprite_bounds[3][7][17];
static int kp_sprite_palette = 0;
static const int kp_sprite_cols[3] = {17, 6, 15};
static const int kp_sprite_cell[3] = {48, 76, 64};
/* Theme order: green Spotify, white, black, dark green, blue, purple, red. */
static const int kp_sprite_theme_rows[7] = {3, 0, 1, 2, 4, 5, 6};
static void kp_sprites_load(void) {
  static const char *names[3] = {
    "sprites/controles.png", "sprites/categorias.png", "sprites/botoes.png"
  };
  for (int i=0;i<3;i++) {
    int w=0, h=0, channels=0;
    unsigned char *pixels=stbi_load(names[i], &w, &h, &channels, 4);
    int cell=kp_sprite_cell[i];
    if (!pixels) continue;
    if (w==kp_sprite_cols[i]*cell && h==7*cell) {
      int cols = kp_sprite_cols[i];
      for (int row = 0; row < 7; row++) for (int col = 0; col < cols; col++) {
        int minx=cell, miny=cell, maxx=-1, maxy=-1;
        for (int py=0; py<cell; py++) for (int px=0; px<cell; px++) {
          if (pixels[((row*cell+py)*w+col*cell+px)*4+3] > 28) {
            if (px<minx) minx=px;
            if (px>maxx) maxx=px;
            if (py<miny) miny=py;
            if (py>maxy) maxy=py;
          }
        }
        if (maxx>=minx && maxy>=miny)
          kp_sprite_bounds[i][row][col]=(SDL_Rect){col*cell+minx,row*cell+miny,maxx-minx+1,maxy-miny+1};
      }
      SDL_Texture *tex=SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                         SDL_TEXTUREACCESS_STATIC, w, h);
      if (tex) {
        if (SDL_UpdateTexture(tex, NULL, pixels, w*4)==0) {
          SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
          kp_atlases[i]=tex;
        } else SDL_DestroyTexture(tex);
      }
    }
    stbi_image_free(pixels);
  }
  int w, h, channels;
  unsigned char *cover = stbi_load("cover.png", &w, &h, &channels, 4);
  if (cover) {
    enum { BRAND_SIZE = 32 };
    unsigned char icon[BRAND_SIZE * BRAND_SIZE * 4];
    for (int y = 0; y < BRAND_SIZE; y++) {
      for (int x = 0; x < BRAND_SIZE; x++) {
        size_t source = ((size_t)(y * h / BRAND_SIZE) * w + x * w / BRAND_SIZE) * 4;
        memcpy(&icon[(y * BRAND_SIZE + x) * 4], &cover[source], 4);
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
  }
}
static bool kp_sprite(int atlas, int id, int x, int y, int w, int h) {
  if (atlas<0 || atlas>=3 || id<0 || id>=kp_sprite_cols[atlas] ||
      w<=0 || h<=0 || !kp_atlases[atlas]) return false;
  int cell=kp_sprite_cell[atlas];
  int palette=kp_sprite_palette;
  int row=0;
  if (palette>=0 && palette<7) {
    row=kp_sprite_theme_rows[palette];
    SDL_SetTextureColorMod(kp_atlases[atlas], 255, 255, 255);
  } else {
    /* For v2.1.0+ extended themes (7..13), tint the white icon row with active accent */
    row=0;
    SDL_SetTextureColorMod(kp_atlases[atlas], accent.r, accent.g, accent.b);
  }
  SDL_Rect source={id*cell,row*cell,cell,cell};
  SDL_Rect dest={x,y,w,h};
  SDL_Rect bounds=kp_sprite_bounds[atlas][row][id];
  if (bounds.w > 0 && bounds.h > 0) {
    source=bounds;
    if ((long long)w*bounds.h > (long long)h*bounds.w) dest.w=h*bounds.w/bounds.h;
    else dest.h=w*bounds.h/bounds.w;
    if (dest.w < 1) dest.w = 1;
    if (dest.h < 1) dest.h = 1;
    dest.x=x+(w-dest.w)/2; dest.y=y+(h-dest.h)/2;
  }
  SDL_RenderCopy(renderer,kp_atlases[atlas],&source,&dest);
  if (palette < 0 || palette >= 7)
    SDL_SetTextureColorMod(kp_atlases[atlas], 255, 255, 255);
  return true;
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
    if (kp_atlases[i]) SDL_DestroyTexture(kp_atlases[i]);
    kp_atlases[i]=NULL;
  }
}
