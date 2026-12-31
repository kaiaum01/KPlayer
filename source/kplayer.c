/* K PLAYER native interface, GPL-2.0-or-later.
 * Uses the public libVLC 3 API from VideoLAN and SDL2.
 * The bundled, rebuilt VLC 3.0.23 engine is loaded at runtime.
 * Decoder/output plugins are supplied by the target Debian 13 system.
 */
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#include <SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <limits.h>
#include <math.h>
#include <netdb.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <vlc/vlc.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "dynamic.h"
#include "vendor/stb_image.h"
#include "vendor/stb_truetype.h"

#include "i18n.h"
#include "version.h"
#include "network_location.h"

#define W 640
#define H 480
#define MAX_FILES 4096
#define CACHE 128
static SDL_Window *window;
static SDL_Renderer *renderer;
static int dev_w = W, dev_h = H;
/* 0 = Auto (Adaptativo sem barras), 1 = Preencher tela, 2 = Clássico 4:3. */
static int display_mode = 0;
static bool display_adaptive_active = false;
static bool display_preview_lock = false;
static int ui_slide_y;
#ifdef _WIN32
static int win_bar;
#else
enum {win_bar=0};
#endif
static void begin_full_screen_pass(void) {
  if (!renderer || !display_adaptive_active) return;
  if (SDL_RenderSetScale) SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  if (SDL_RenderSetViewport) {
    SDL_Rect full = {0, win_bar, dev_w, dev_h};
    SDL_RenderSetViewport(renderer, &full);
  }
}
static void begin_ui_pass(void) {
  if (!renderer || !display_adaptive_active) return;
  if (display_mode == 1) {
    if (SDL_RenderSetViewport) {
      SDL_Rect full = {0, win_bar+(int)lroundf(ui_slide_y * (float)dev_h / H), dev_w, dev_h};
      SDL_RenderSetViewport(renderer, &full);
    }
    if (SDL_RenderSetScale)
      SDL_RenderSetScale(renderer, (float)dev_w / (float)W,
                         (float)dev_h / (float)H);
    return;
  }
  float sx = (float)dev_w / (float)W;
  float sy = (float)dev_h / (float)H;
  float sc = sx < sy ? sx : sy;
  if (sc < 0.25f) sc = 0.25f;
  int uw = (int)lroundf((float)W * sc);
  int uh = (int)lroundf((float)H * sc);
  if (uw > dev_w) uw = dev_w;
  if (uh > dev_h) uh = dev_h;
  if (SDL_RenderSetScale) SDL_RenderSetScale(renderer, sc, sc);
  if (SDL_RenderSetViewport) {
    /* SDL_RenderSetViewport expects logical/scaled units when scale is active. */
    SDL_Rect vp = {(int)lroundf((float)(dev_w - uw) / (2.0f * sc)),
                   (int)lroundf((float)(dev_h - uh + 2*win_bar) / (2.0f * sc)) + ui_slide_y, W, H};
    SDL_RenderSetViewport(renderer, &vp);
  }
}
static void refresh_device_display(void) {
  if (!renderer) return;
  int out_w = 0, out_h = 0;
  if (SDL_GetRendererOutputSize &&
      SDL_GetRendererOutputSize(renderer, &out_w, &out_h) == 0 &&
      out_w >= 240 && out_h >= 240) {
    dev_w = out_w;
    dev_h = out_h;
  } else if (window && SDL_GetWindowSize) {
    SDL_GetWindowSize(window, &out_w, &out_h);
    if (out_w >= 240 && out_h >= 240) {
      dev_w = out_w;
      dev_h = out_h;
    }
  } else {
    const char *ew = getenv("KPLAYER_DISPLAY_W");
    const char *eh = getenv("KPLAYER_DISPLAY_H");
    if (ew && eh) {
      int pw = atoi(ew), ph = atoi(eh);
      if (pw >= 240 && ph >= 240) {
        dev_w = pw;
        dev_h = ph;
      }
    }
  }
#ifdef _WIN32
  Uint32 (*flags)(SDL_Window*)=(void*)GetProcAddress(playerSDL,"SDL_GetWindowFlags");
  win_bar=(!display_preview_lock&&flags&&!(flags(window)&SDL_WINDOW_FULLSCREEN))?38:0;
  dev_h-=win_bar;
#endif
  if (display_preview_lock || (display_mode == 2 && !win_bar) ||
      !SDL_RenderSetScale || !SDL_RenderSetViewport) {
    display_adaptive_active = false;
    if (SDL_RenderSetViewport) SDL_RenderSetViewport(renderer, NULL);
    if (SDL_RenderSetScale) SDL_RenderSetScale(renderer, 1.0f, 1.0f);
    SDL_RenderSetLogicalSize(renderer, W, H);
    return;
  }
  SDL_RenderSetLogicalSize(renderer, 0, 0);
  display_adaptive_active = true;
  begin_ui_pass();
}
static libvlc_instance_t *engine;
static libvlc_media_player_t *player;
/* Optional SDL2 audio output bridge for libVLC amem (Arch R PipeWire fallback) */
static pthread_mutex_t kp_amem_mutex = PTHREAD_MUTEX_INITIALIZER;
static SDL_AudioDeviceID kp_amem_dev = 0;
static bool kp_amem_active = false;
static bool kp_amem_initialized;
static int kp_amem_gain = 100;
static unsigned kp_amem_packets;
static char kp_amem_error[160];

static void kp_amem_open_locked(void) {
  if (kp_amem_dev != 0) return;
  if (!SDL_InitSubSystem || !SDL_OpenAudioDevice || !SDL_QueueAudio ||
      !SDL_PauseAudioDevice || !SDL_CloseAudioDevice)
    return;
  if (!kp_amem_initialized) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;
    kp_amem_initialized = true;
  }
  SDL_AudioSpec want, have;
  memset(&want, 0, sizeof(want));
  want.freq = 44100;
  want.format = AUDIO_S16SYS;
  want.channels = 2;
  want.samples = 1024;
  kp_amem_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  if (kp_amem_dev != 0)
    SDL_PauseAudioDevice(kp_amem_dev, 0);
}

static void kp_amem_play(void *data, const void *samples, unsigned count, int64_t pts) {
  (void)data;
  (void)pts;
  if (!samples || count == 0) return;
  pthread_mutex_lock(&kp_amem_mutex);
  kp_amem_open_locked();
  int rc = -1;
  if (kp_amem_dev && SDL_QueueAudio && count <= UINT32_MAX / 4) {
    if (kp_amem_gain == 100) {
      rc = SDL_QueueAudio(kp_amem_dev, samples, count * 4u);
    } else {
      /* The VLC memory output has no hardware mixer. Scale only this stream. */
      const int16_t *src = samples;
      int16_t block[2048];
      for (unsigned left = count * 2u; left;) {
        unsigned n = left > 2048 ? 2048 : left;
        for (unsigned i = 0; i < n; i++) block[i] = (int16_t)(src[i] * kp_amem_gain / 100);
        rc = SDL_QueueAudio(kp_amem_dev, block, n * sizeof(*block));
        if (rc) break;
        left -= n;
        src += n;
      }
    }
  }
  if (rc == 0) {
    kp_amem_packets++;
    kp_amem_error[0] = 0;
  } else if (SDL_GetError) {
    snprintf(kp_amem_error, sizeof(kp_amem_error), "%.159s", SDL_GetError());
  }
  pthread_mutex_unlock(&kp_amem_mutex);
}

static void kp_amem_pause(void *data, int64_t pts) {
  (void)data;
  (void)pts;
  pthread_mutex_lock(&kp_amem_mutex);
  if (kp_amem_dev != 0 && SDL_PauseAudioDevice)
    SDL_PauseAudioDevice(kp_amem_dev, 1);
  pthread_mutex_unlock(&kp_amem_mutex);
}

static void kp_amem_resume(void *data, int64_t pts) {
  (void)data;
  (void)pts;
  pthread_mutex_lock(&kp_amem_mutex);
  if (kp_amem_dev != 0 && SDL_PauseAudioDevice)
    SDL_PauseAudioDevice(kp_amem_dev, 0);
  pthread_mutex_unlock(&kp_amem_mutex);
}

static void kp_amem_flush(void *data, int64_t pts) {
  (void)data;
  (void)pts;
  pthread_mutex_lock(&kp_amem_mutex);
  if (kp_amem_dev != 0 && SDL_ClearQueuedAudio)
    SDL_ClearQueuedAudio(kp_amem_dev);
  pthread_mutex_unlock(&kp_amem_mutex);
}

static void kp_amem_drain(void *data) {
  (void)data;
}

static void kp_amem_attach(libvlc_media_player_t *mp) {
  libvlc_audio_set_format(mp, "S16N", 44100, 2);
  libvlc_audio_set_callbacks(mp, kp_amem_play, kp_amem_pause,
                            kp_amem_resume, kp_amem_flush, kp_amem_drain, NULL);
  kp_amem_active = true;
}

static void kp_amem_shutdown(void) {
  pthread_mutex_lock(&kp_amem_mutex);
  if (kp_amem_dev != 0) {
    if (SDL_PauseAudioDevice) SDL_PauseAudioDevice(kp_amem_dev, 1);
    if (SDL_ClearQueuedAudio) SDL_ClearQueuedAudio(kp_amem_dev);
    if (SDL_CloseAudioDevice) SDL_CloseAudioDevice(kp_amem_dev);
    kp_amem_dev = 0;
  }
  kp_amem_active = false;
  pthread_mutex_unlock(&kp_amem_mutex);
}
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "running must be safe in the signal handler");
static atomic_int running = 1;
static unsigned char *fontdata;
static stbtt_fontinfo font;
static unsigned char *bolddata;
static stbtt_fontinfo boldfont;
static int category;
static SDL_Color bg = {0, 0, 0, 255}, panel = {5, 6, 9, 255};
static SDL_Color textc = {255, 255, 255, 255}, muted = {198, 205, 218, 255},
                 accent = {29, 215, 96, 255};
static const char *root = "midias";
static char folder[PATH_MAX], media_name[512], status_note[256];
static int selected = 0, offset = 0, total = 0, mode = 3, option = 0;
static bool paused = false, show_osd = true, menu_dirty = true,
            options_from_video = false;
static bool loop_video = false;
static bool favorites_view = false;
static bool is_favorite_path(const char *path);
static void radio_cancel_retries(void);
/* 0 = off, 1 = repeat current item, 2 = repeat queue. */
static int repeat_mode = 0;
static bool shuffle_enabled = false;
static bool playing_iptv = false;
static bool playing_news_video = false;
static long long resume_pending_ms = -1;
static uint32_t resume_deadline;
static uint32_t sleep_end;
static int sleep_choice;
static int eq_choice;
static unsigned (*eq_count_fn)(void);
static const char *(*eq_name_fn)(unsigned);
static libvlc_equalizer_t *(*eq_new_fn)(unsigned);
static void (*eq_release_fn)(libvlc_equalizer_t *);
static int (*eq_apply_fn)(libvlc_media_player_t *, libvlc_equalizer_t *);
static void load_equalizer_api(void) {
  *(void **)(&eq_count_fn) = dlsym(RTLD_DEFAULT, "libvlc_audio_equalizer_get_preset_count");
  *(void **)(&eq_name_fn) = dlsym(RTLD_DEFAULT, "libvlc_audio_equalizer_get_preset_name");
  *(void **)(&eq_new_fn) = dlsym(RTLD_DEFAULT, "libvlc_audio_equalizer_new_from_preset");
  *(void **)(&eq_release_fn) = dlsym(RTLD_DEFAULT, "libvlc_audio_equalizer_release");
  *(void **)(&eq_apply_fn) = dlsym(RTLD_DEFAULT, "libvlc_media_player_set_equalizer");
}
static bool apply_equalizer_to(libvlc_media_player_t *target) {
  if (!target || !eq_apply_fn) return false;
  if (eq_choice == 0) return eq_apply_fn(target, NULL) == 0;
  if (!eq_new_fn || !eq_release_fn || !eq_count_fn || (unsigned)eq_choice > eq_count_fn()) return false;
  libvlc_equalizer_t *eq = eq_new_fn((unsigned)eq_choice - 1);
  if (!eq) return false;
  int rc = eq_apply_fn(target, eq);
  eq_release_fn(eq);
  return rc == 0;
}
static bool apply_equalizer(void) { return apply_equalizer_to(player); }
static uint32_t osd_until = 0, note_until = 0;
static float rate = 1.0f;
static int fit = 0;
static SDL_Texture *video_texture;
static int texture_w = 0, texture_h = 0;
static struct {
  pthread_mutex_t mutex;
  unsigned char *pixels;
  unsigned width, height, pitch;
  bool ready;
} video = {.mutex = PTHREAD_MUTEX_INITIALIZER};

typedef struct {
  char *name;
  char *path;
  bool dir;
  long long size;
} Item;
static Item items[MAX_FILES];
typedef struct {
  char *s;
  int size;
  SDL_Texture *texture;
  int w, h;
  unsigned used;
} Text;
static Text cache[CACHE];
static unsigned cache_tick;
static void stop_signal(int sig) {
  (void)sig;
  running = 0;
}
static void color(SDL_Color c) {
  SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
}
static void rect(int x, int y, int w, int h, SDL_Color c) {
  SDL_Rect r = {x, y, w, h};
  color(c);
  SDL_RenderFillRect(renderer, &r);
}
static void rounded(int x, int y, int w, int h, int r, SDL_Color c) {
  if (w <= 0 || h <= 0 || c.a == 0)
    return;
  if (r < 0)
    r = 0;
  if (r * 2 > w)
    r = w / 2;
  if (r * 2 > h)
    r = h / 2;
  if (r == 0) {
    rect(x, y, w, h, c);
    return;
  }
  int mid_h = h - 2 * r;
  if (mid_h > 0)
    rect(x, y + r, w, mid_h, c);
  color(c);
  for (int d = 0; d < r; d++) {
    int dx = (int)sqrt((double)r * r - (r - d - .5) * (r - d - .5));
    int x0 = x + r - dx;
    int x1 = x + w - r + dx - 1;
    if (x0 < x)
      x0 = x;
    if (x1 > x + w - 1)
      x1 = x + w - 1;
    if (x0 <= x1) {
      SDL_RenderDrawLine(renderer, x0, y + d, x1, y + d);
      SDL_RenderDrawLine(renderer, x0, y + h - 1 - d, x1, y + h - 1 - d);
    }
  }
}
static void triangle(int x, int y, int size, SDL_Color c) {
  color(c);
  for (int i = 0; i < size; i++) {
    int half = (size - i) / 2;
    SDL_RenderDrawLine(renderer, x + i, y + size / 2 - half, x + i,
                       y + size / 2 + half);
  }
}
static bool preview_mode;
#include "modern.h"
static const unsigned char *decode(const unsigned char *s, int *cp) {
  unsigned a = *s++;
  if (a < 128) {
    *cp = a;
    return s;
  }
  int n = (a & 0xe0) == 0xc0   ? 1
          : (a & 0xf0) == 0xe0 ? 2
          : (a & 0xf8) == 0xf0 ? 3
                               : 0;
  if (!n) {
    *cp = '?';
    return s;
  }
  int value = a & ((1 << (6 - n)) - 1);
  for (int i = 0; i < n; i++) {
    if ((*s & 0xc0) != 0x80) {
      *cp = '?';
      return s;
    }
    value = (value << 6) | (*s++ & 63);
  }
  *cp = value;
  return s;
}
/* Escala global da fonte da interface + supersampling 2x PPX para alta definição. */
#define FONT_SCALE 1.15f
#define KP_FONT_SS 2
static int font_px(int size) {
  float px = (size < 17 ? (float)size + 2.0f : (float)size + 1.0f) * FONT_SCALE;
  return (int)ceilf(px);
}
static float measure(const char *s, int size) {
  float scale = stbtt_ScaleForPixelHeight(size >= 17 ? &boldfont : &font,
                                          (float)font_px(size)),
        x = 0;
  for (const unsigned char *p = (const unsigned char *)s; *p;) {
    int c, a, b;
    p = decode(p, &c);
    stbtt_GetCodepointHMetrics(size >= 17 ? &boldfont : &font, c, &a, &b);
    x += a * scale;
  }
  return x;
}
static unsigned char kp_font_alpha_lut[256];
static unsigned char kp_font_sm_lut[256];
static bool kp_font_alpha_lut_ready = false;
static void kp_font_init_lut(void) {
  if (kp_font_alpha_lut_ready) return;
  for (int i = 0; i < 256; i++) {
    float v = (float)i / 255.0f;
    /* Perceptual gamma boost + contrast lift so headlines and body text read ultra-crisp on OLED/LCD. */
    float boosted = powf(v, 0.56f) * 1.12f;
    if (boosted > 1.0f) boosted = 1.0f;
    kp_font_alpha_lut[i] = (unsigned char)lroundf(boosted * 255.0f);
    /* Gentler density lift for small labels (9..16px) so strokes stay defined without bloating. */
    float sm = powf(v, 0.72f) * 1.06f;
    if (sm > 1.0f) sm = 1.0f;
    kp_font_sm_lut[i] = (unsigned char)lroundf(sm * 255.0f);
  }
  kp_font_alpha_lut_ready = true;
}
static Text *text_texture(const char *s, int size) {
  kp_font_init_lut();
  cache_tick++;
  int slot = 0;
  for (int i = 0; i < CACHE; i++) {
    if (cache[i].texture && cache[i].s && cache[i].size == size && !strcmp(cache[i].s, s)) {
      cache[i].used = cache_tick;
      return &cache[i];
    }
    if (!cache[i].s || (cache[slot].s && cache[i].used < cache[slot].used))
      slot = i;
  }
  Text *t = &cache[slot];
  free(t->s);
  if (t->texture)
    SDL_DestroyTexture(t->texture);
  memset(t, 0, sizeof(*t));
  t->s = strdup(s);
  t->size = size;
  t->used = cache_tick;
  t->w = (int)ceil(measure(s, size)) + 6;
  t->h = font_px(size) + 8;
  /* Render at 2x PPX resolution so both 640x480 and scaled HiDPI screens stay razor-sharp. */
  int rw = t->w * KP_FONT_SS;
  int rh = t->h * KP_FONT_SS;
  size_t npix = (size_t)rw * (size_t)rh;
  unsigned char *alpha_buf = calloc(npix, 1);
  unsigned char *pixels = malloc(npix * 4);
  if (!alpha_buf || !pixels) {
    free(alpha_buf);
    free(pixels);
    return t;
  }
  const stbtt_fontinfo *face = size >= 17 ? &boldfont : &font;
  float scale = stbtt_ScaleForPixelHeight(face, (float)font_px(size) * (float)KP_FONT_SS);
  int asc, desc, gap;
  stbtt_GetFontVMetrics(face, &asc, &desc, &gap);
  float pen = 2.0f * (float)KP_FONT_SS;
  int baseline = (int)ceil(asc * scale) + 2 * KP_FONT_SS;
  for (const unsigned char *p = (const unsigned char *)s; *p;) {
    int c, a, b, bw, bh, ox, oy;
    p = decode(p, &c);
    unsigned char *bitmap = stbtt_GetCodepointBitmap(
        face, scale, scale, c, &bw, &bh, &ox, &oy);
    if (bitmap) {
      for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++) {
          int tx = (int)lroundf(pen) + ox + x, ty = baseline + oy + y;
          if (tx >= 0 && tx < rw && ty >= 0 && ty < rh) {
            size_t idx = (size_t)ty * (size_t)rw + (size_t)tx;
            unsigned char ga = bitmap[y * bw + x];
            if (ga > alpha_buf[idx])
              alpha_buf[idx] = ga;
          }
        }
      stbtt_FreeBitmap(bitmap, NULL);
    }
    stbtt_GetCodepointHMetrics(face, c, &a, &b);
    pen += a * scale;
  }
  /* Subtle edge-sharpening + tuned perceptual LUT at 2x PPX for crisp OLED typography. */
  const unsigned char *lut = size < 17 ? kp_font_sm_lut : kp_font_alpha_lut;
  float spread = size < 17 ? 0.14f : 0.28f;
  float sharp = size < 17 ? 0.22f : 0.18f;
  for (int y = 0; y < rh; y++) {
    for (int x = 0; x < rw; x++) {
      size_t idx = (size_t)y * (size_t)rw + (size_t)x;
      int base_a = alpha_buf[idx];
      int neigh = 0;
      int sum = base_a * 4;
      int cnt = 4;
      if (x > 0) { int v = alpha_buf[idx - 1]; if (v > neigh) neigh = v; sum += v; cnt++; }
      if (x + 1 < rw) { int v = alpha_buf[idx + 1]; if (v > neigh) neigh = v; sum += v; cnt++; }
      if (y > 0) { sum += alpha_buf[idx - (size_t)rw]; cnt++; }
      if (y + 1 < rh) { sum += alpha_buf[idx + (size_t)rw]; cnt++; }
      float avg = (float)sum / (float)cnt;
      float sharpened = (float)base_a + ((float)base_a - avg) * sharp;
      if (sharpened < 0.0f) sharpened = 0.0f;
      if (sharpened > 255.0f) sharpened = 255.0f;
      int combined = (int)(sharpened + (float)neigh * spread * (1.0f - sharpened / 255.0f));
      if (combined < 0) combined = 0;
      if (combined > 255) combined = 255;
      unsigned char out_a = lut[combined];
      size_t n = idx * 4;
      pixels[n] = pixels[n + 1] = pixels[n + 2] = 255;
      pixels[n + 3] = out_a;
    }
  }
  free(alpha_buf);
  t->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                 SDL_TEXTUREACCESS_STATIC, rw, rh);
  if (t->texture) {
    SDL_UpdateTexture(t->texture, NULL, pixels, rw * 4);
    SDL_SetTextureBlendMode(t->texture, SDL_BLENDMODE_BLEND);
  }
  free(pixels);
  return t;
}
/* Single pass over glyphs. Reserve the ellipsis only when clipping is necessary. */
static void clip_label(char *out, size_t cap, const char *s, int size, int limit) {
  const unsigned char *start = (const unsigned char *)s, *p = start;
  const stbtt_fontinfo *face = size >= 17 ? &boldfont : &font;
  float scale = stbtt_ScaleForPixelHeight(face, (float)font_px(size));
  float width = 0, dots = measure("…", size);
  size_t fit = 0;
  while (*p) {
    int cp, advance, bearing;
    p = decode(p, &cp);
    stbtt_GetCodepointHMetrics(face, cp, &advance, &bearing);
    width += advance * scale;
    size_t bytes = (size_t)(p - start);
    if (bytes >= cap || (limit > 0 && width > limit)) {
      memcpy(out, s, fit);
      if (fit + 4 <= cap && (limit <= 0 || dots <= limit)) memcpy(out + fit, "…", 4);
      else out[fit] = 0;
      return;
    }
    if (bytes + 4 <= cap && (limit <= 0 || width + dots <= limit)) fit = bytes;
  }
  memcpy(out, s, (size_t)(p - start) + 1);
}
static void label(const char *s, int x, int y, int size, SDL_Color c,
                  int limit) {
  char clipped[1024];
  clip_label(clipped, sizeof(clipped), s, size, limit);
  Text *t = text_texture(clipped, size);
  if (!t->texture)
    return;
  SDL_SetTextureColorMod(t->texture, c.r, c.g, c.b);
  SDL_SetTextureAlphaMod(t->texture, c.a);
  SDL_Rect r = {x - 2, y - 2, t->w, t->h};
  SDL_RenderCopy(renderer, t->texture, NULL, &r);
}
static atomic_bool scan_cancelled;
static pthread_mutex_t media_cache_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_t media_scan_thread;
static bool media_scan_thread_valid = false;
static bool media_scan_running = false;
static bool media_scan_pending_refresh = false;
static int media_scan_found_count = 0;
#ifdef _WIN32
static unsigned pc_generation;
static char drop_roots[16][PATH_MAX];
static int drop_count;
#endif
static Item *cached_media;
static int cached_media_total = 0;
static bool media_preloaded = false;
static bool media_cache_capped = false;
static void clear_cached_media(void) {
  pthread_mutex_lock(&media_cache_mutex);
  for (int i = 0; i < cached_media_total; i++) {
    free(cached_media[i].name);
    free(cached_media[i].path);
  }
  free(cached_media);
  cached_media = NULL;
  cached_media_total = 0;
  media_preloaded = false;
  media_cache_capped = false;
  media_scan_found_count = 0;
  pthread_mutex_unlock(&media_cache_mutex);
}
static void notify(const char *message) {
  snprintf(status_note, sizeof(status_note), "%s", message);
  note_until = SDL_GetTicks() + 4000;
  menu_dirty = true;
}
static void time_string(long long ms, char *out, size_t n) {
  long long s = ms > 0 ? ms / 1000 : 0;
  if (s >= 3600)
    snprintf(out, n, "%lld:%02lld:%02lld", s / 3600, s / 60 % 60, s % 60);
  else
    snprintf(out, n, "%02lld:%02lld", s / 60, s % 60);
}
static bool supported(const char *s) {
  const char *p = strrchr(s, '.');
  if (!p)
    return false;
  const char *ext[] = {".mp4", ".mkv", ".avi",  ".mov", ".webm",
                       ".m4v", ".mpg", ".mpeg", ".ts",  ".flv",
                       ".wmv", ".mp3", ".flac", ".ogg", ".wav",
                       ".m4a", ".aac", ".opus", NULL};
  for (int i = 0; ext[i]; i++)
    if (!strcasecmp(p, ext[i]))
      return true;
  return false;
}
static bool audio_file(const char *s) {
  const char *p = strrchr(s, '.');
  return p && (!strcasecmp(p, ".mp3") || !strcasecmp(p, ".flac") ||
               !strcasecmp(p, ".ogg") || !strcasecmp(p, ".wav") ||
               !strcasecmp(p, ".m4a") || !strcasecmp(p, ".aac") ||
               !strcasecmp(p, ".opus"));
}
static bool playlist_file(const char *s) {
  const char *ext = strrchr(s, '.');
  return ext && (!strcasecmp(ext, ".m3u") || !strcasecmp(ext, ".m3u8"));
}
static bool bg_audio_preview = false;
static bool swap_ab;

static bool read_swap_ab(FILE *file) {
  char line[160];
  while (fgets(line, sizeof(line), file)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!strcmp(line, "swap_ab 1")) return true;
  }
  return false;
}

static SDL_Keycode map_ab_key(SDL_Keycode k) {
  if (!swap_ab) return k;
  return k == SDLK_RETURN ? SDLK_BACKSPACE : k == SDLK_BACKSPACE ? SDLK_RETURN : k;
}

/* Only pass UI hints here. Never rewrite filenames, metadata or keyboard keys. */
static const char *ab_hint(const char *text) {
  if (!swap_ab) return text;
  static _Thread_local char slots[8][384];
  static _Thread_local unsigned cursor;
  char *out = slots[cursor++ % 8];
  snprintf(out, sizeof(slots[0]), "%.383s", text);
  for (char *p = out; *p; ++p)
    if ((*p == 'A' || *p == 'B') && (p == out || strchr(" (/", p[-1])) &&
        (!p[1] || strchr(" /)", p[1])))
      *p = *p == 'A' ? 'B' : 'A';
  return out;
}
static bool system_miniplayer_installed = false;
static bool kp_reboot_on_exit = false;
static bool adult_section_unlocked = false;
static bool tutorial_done = false;
static bool tutorial_from_options = false;
static char seen_version[32] = "";
static char menu_search[64] = "";
static bool menu_search_kb = false;
static int menu_skb_row = 1, menu_skb_col = 0;

static bool str_contains_ci(const char *hay, const char *needle) {
  if (!needle || !needle[0]) return true;
  if (!hay) return false;
  size_t nlen = strlen(needle);
  for (const char *p = hay; *p; p++) {
    size_t i = 0;
    while (i < nlen && p[i] &&
           tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
      i++;
    if (i == nlen) return true;
  }
  return false;
}

static int sort_items(const void *a, const void *b) {
  const Item *x = a, *y = b;
  if (x->dir != y->dir)
    return y->dir - x->dir;
  return strcasecmp(x->name, y->name);
}
static void clear_items(void) {
  for (int i = 0; i < total; i++) {
    free(items[i].name);
    free(items[i].path);
  }
  total = 0;
}
static bool is_archr_system = false;
static bool kp_str_matches_archr(const char *s) {
  if (!s || !s[0]) return false;
  for (const char *p = s; *p; p++) {
    if (tolower((unsigned char)p[0]) != 'a' ||
        tolower((unsigned char)p[1]) != 'r' ||
        tolower((unsigned char)p[2]) != 'c' ||
        tolower((unsigned char)p[3]) != 'h')
      continue;
    if (p > s && isalnum((unsigned char)p[-1])) continue;
    const char *q = p + 4;
    if (*q == ' ' || *q == '-' || *q == '_') q++;
    if (tolower((unsigned char)*q) == 'r' && !isalnum((unsigned char)q[1]))
      return true;
  }
  return false;
}
static bool kp_detect_archr(void) {
  const char *cfw = getenv("KPLAYER_CFW");
  if (cfw && cfw[0]) return kp_str_matches_archr(cfw);
  const char *pm_cfw = getenv("CFW_NAME");
  if (pm_cfw && pm_cfw[0] && kp_str_matches_archr(pm_cfw)) return true;
  const char *osr_override = getenv("KPLAYER_OS_RELEASE_PATH");
  const char *osr_path = (osr_override && osr_override[0]) ? osr_override : "/etc/os-release";
  FILE *f = fopen(osr_path, "r");
  if (f) {
    char line[256];
    bool matched = false;
    while (fgets(line, sizeof(line), f)) {
      if (!strncmp(line, "ID=", 3) || !strncmp(line, "NAME=", 5) ||
          !strncmp(line, "PRETTY_NAME=", 12)) {
        if (kp_str_matches_archr(line)) {
          matched = true;
          break;
        }
      }
    }
    fclose(f);
    if (matched) return true;
  }
  if (osr_override && osr_override[0]) return false;
  if (access("/usr/bin/archr-launcher", X_OK) == 0) return true;
  if (access("/storage/roms/ports/PortMaster/mod_ArchR.txt", F_OK) == 0) return true;
  return false;
}
#include "storage.h"
static void scan(void) {
  if (locations_view) {
    refresh_locations();
    return;
  }
  folder_error[0] = 0;
  clear_items();
  selected = offset = 0;
  DIR *d = opendir(folder);
  if (!d) {
    snprintf(folder_error, sizeof(folder_error), "%s",
             errno == EACCES || errno == EPERM
                 ? tr("Sem permissão de leitura nesta pasta")
                 : tr("Pasta indisponível ou cartão removido"));
    notify(folder_error);
    return;
  }
  struct dirent *e;
  bool capped = false;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.')
      continue;
    char path[PATH_MAX];
    if (snprintf(path, sizeof(path), "%s/%s", folder, e->d_name) >=
        (int)sizeof(path))
      continue;
    struct stat st;
    if (stat(path, &st))
      continue;
    bool dir = S_ISDIR(st.st_mode);
    if (!dir && (!S_ISREG(st.st_mode) || (!supported(e->d_name) && !(category == 0 && playlist_file(e->d_name)))))
      continue;
    if (!dir && ((category == 1 && !audio_file(e->d_name)) ||
                 (category == 2 && audio_file(e->d_name))))
      continue;
    if (menu_search[0] && !str_contains_ci(e->d_name, menu_search))
      continue;
    if (total == MAX_FILES) {
      capped = true;
      break;
    }
    char *name = strdup(e->d_name), *stored_path = strdup(path);
    if (!name || !stored_path) {
      free(name);
      free(stored_path);
      break;
    }
    items[total++] = (Item){name, stored_path, dir, st.st_size};
  }
  closedir(d);
  qsort(items, total, sizeof(*items), sort_items);
  if (!total && menu_search[0])
    snprintf(folder_error, sizeof(folder_error), "Nenhum arquivo encontrado para a pesquisa");
  if (capped)
    notify(tr("Limite de 4096 itens: organize em subpastas"));
  menu_dirty = true;
}
/* Index holds item numbers plus one. Even at MAX_FILES at least half the slots are empty. */
#define SCAN_SLOTS (2u * MAX_FILES)
_Static_assert((SCAN_SLOTS & (SCAN_SLOTS - 1)) == 0 && MAX_FILES <= UINT16_MAX, "invalid scan index size");
static unsigned scan_slot(const Item *list, const uint16_t *index, const char *path) {
  uint32_t hash = 2166136261u;
  for (const unsigned char *p = (const unsigned char *)path; *p; p++)
    hash = (hash ^ *p) * 16777619u;
  unsigned slot = hash & (SCAN_SLOTS - 1);
  while (index[slot] && strcmp(list[index[slot] - 1].path, path))
    slot = (slot + 1) & (SCAN_SLOTS - 1);
  return slot;
}
static void boot_scan_tree_into(Item *dst, int *dst_total, uint16_t *index, const char *base,
                                int depth, int media_filter, bool *capped) {
  if (scan_cancelled || !running || depth > 8 || *dst_total >= MAX_FILES) {
    if (*dst_total >= MAX_FILES) *capped = true;
    return;
  }
  DIR *d = opendir(base);
  if (!d)
    return;
  struct dirent *e;
  while ((e = readdir(d)) && *dst_total < MAX_FILES) {
    if (scan_cancelled || !running) break;
    if (e->d_name[0] == '.')
      continue;
    char path[PATH_MAX];
    if (snprintf(path, sizeof(path), "%s/%s", base, e->d_name) >=
        (int)sizeof(path))
      continue;
    struct stat st;
#ifdef _WIN32
    if (win_scan_stat(path, &st))
#else
    if (lstat(path, &st) || S_ISLNK(st.st_mode))
#endif
      continue;
    if (S_ISDIR(st.st_mode)) {
      boot_scan_tree_into(dst, dst_total, index, path, depth + 1, media_filter, capped);
      continue;
    }
    if (!S_ISREG(st.st_mode) || st.st_size < 50 * 1024 ||
        !supported(e->d_name))
      continue;
    if (media_filter == 1 && !audio_file(e->d_name))
      continue;
    if (media_filter == 2 && audio_file(e->d_name))
      continue;
    unsigned slot = scan_slot(dst, index, path);
    if (index[slot]) continue;
    char *name = strdup(e->d_name), *stored_path = strdup(path);
    if (!name || !stored_path) {
      free(name);
      free(stored_path);
      *capped = true;
      break;
    }
    dst[(*dst_total)++] = (Item){name, stored_path, false, st.st_size};
    index[slot] = (uint16_t)*dst_total;
    pthread_mutex_lock(&media_cache_mutex);
    media_scan_found_count = *dst_total;
    pthread_mutex_unlock(&media_cache_mutex);
  }
  if (*dst_total >= MAX_FILES)
    *capped = true;
  closedir(d);
}
#ifdef _WIN32
#include "../windows/library.h"
#endif
static void *media_scan_worker(void *arg) {
  (void)arg;
  Item *stage = (Item *)calloc(MAX_FILES, sizeof(Item));
  int stage_total = 0;
  bool capped = false;
  uint16_t index[SCAN_SLOTS] = {0};
  if (stage) {
    for (size_t i = 0;
         i < sizeof(automatic_roots) / sizeof(*automatic_roots) && !capped &&
         !scan_cancelled && running;
         i++) {
      char resolved[PATH_MAX];
      if (realpath(automatic_roots[i].path, resolved))
        boot_scan_tree_into(stage, &stage_total, index, resolved, 0,
                            automatic_roots[i].kind, &capped);
    }
#ifdef _WIN32
    char roots[sizeof drop_roots/sizeof *drop_roots][PATH_MAX];
    pthread_mutex_lock(&media_cache_mutex);
    int root_count=drop_count;
    memcpy(roots,drop_roots,root_count*sizeof roots[0]);
    pthread_mutex_unlock(&media_cache_mutex);
    for(int i=0;i<root_count&&!capped&&!scan_cancelled&&running;i++)
      boot_scan_tree_into(stage,&stage_total,index,roots[i],0,0,&capped);
#endif
    if (stage_total > 1)
      qsort(stage, (size_t)stage_total, sizeof(*stage), sort_items);
  }

  /* Publish by ownership transfer. Readers copy strings while holding the mutex. */
  bool complete = stage && !scan_cancelled && running;
  if (stage && !stage_total) {
    free(stage);
    stage = NULL;
  } else if (stage && stage_total < MAX_FILES) {
    Item *compact = realloc(stage, sizeof(*stage) * (size_t)stage_total);
    if (compact) stage = compact;
  }
#ifdef _WIN32
  LibraryTags *fresh=complete?library_index(stage,stage_total):NULL;
#endif
  pthread_mutex_lock(&media_cache_mutex);
  if (complete && !scan_cancelled && running) {
    Item *old_items = cached_media;
    int old_total = cached_media_total;
    cached_media = stage;
#ifdef _WIN32
    LibraryTags *previous=library_tags;
    library_tags=fresh;
    fresh=previous;
    pc_generation++;
#endif
    cached_media_total = stage_total;
    media_cache_capped = capped;
    media_preloaded = true;
    media_scan_found_count = stage_total;
    media_scan_pending_refresh = true;
    stage = old_items;
    stage_total = old_total;
  }
  media_scan_running = false;
  pthread_mutex_unlock(&media_cache_mutex);
#ifdef _WIN32
  free(fresh);
#endif
  for (int i = 0; i < stage_total; i++) {
    free(stage[i].name);
    free(stage[i].path);
  }
  free(stage);
  return NULL;
}
static int media_library_found_count(void) {
  pthread_mutex_lock(&media_cache_mutex);
  int c = media_scan_running ? media_scan_found_count : cached_media_total;
  pthread_mutex_unlock(&media_cache_mutex);
  return c;
}
static void media_library_start_async(bool force) {
  pthread_mutex_lock(&media_cache_mutex);
  if (media_scan_running) {
    pthread_mutex_unlock(&media_cache_mutex);
    return;
  }
  if (!force && media_preloaded) {
    pthread_mutex_unlock(&media_cache_mutex);
    return;
  }
  bool need_join = media_scan_thread_valid;
  media_scan_thread_valid = false;
  pthread_mutex_unlock(&media_cache_mutex);

  if (need_join)
    pthread_join(media_scan_thread, NULL);

  scan_cancelled = 0;
  pthread_mutex_lock(&media_cache_mutex);
  media_scan_running = true;
  media_scan_found_count = 0;
  pthread_mutex_unlock(&media_cache_mutex);

  if (pthread_create(&media_scan_thread, NULL, media_scan_worker, NULL) == 0) {
    pthread_mutex_lock(&media_cache_mutex);
    media_scan_thread_valid = true;
    pthread_mutex_unlock(&media_cache_mutex);
  } else {
    pthread_mutex_lock(&media_cache_mutex);
    media_scan_running = false;
    pthread_mutex_unlock(&media_cache_mutex);
  }
}
#ifdef _WIN32
#include "../windows/folders.h"
#endif
static void media_library_join(void) {
  scan_cancelled = 1;
  pthread_mutex_lock(&media_cache_mutex);
  bool valid = media_scan_thread_valid;
  media_scan_thread_valid = false;
  pthread_mutex_unlock(&media_cache_mutex);
  if (valid)
    pthread_join(media_scan_thread, NULL);
}
#define MUSIC_HUB_MODE 24
#define DISCOVER_MODE 27
static bool music_hub_library, music_daily_mix;

static void populate_automatic_from_cache(void) {
  clear_items();
  selected = offset = 0;
  folder_error[0] = 0;
  automatic_view = true;
  locations_view = false;

  pthread_mutex_lock(&media_cache_mutex);
  bool scanning = media_scan_running;
  bool preloaded = media_preloaded;
  bool capped = media_cache_capped;
  for (int i = 0; i < cached_media_total && total < MAX_FILES; i++) {
    const char *nm = cached_media[i].name;
    const char *pt = cached_media[i].path;
    if (!nm || !pt) continue;
    if ((category == 1 && !audio_file(nm)) || (category == 2 && audio_file(nm)))
      continue;
    if (favorites_view && !is_favorite_path(pt))
      continue;
    if (menu_search[0] && !str_contains_ci(nm, menu_search))
      continue;
    char *name = strdup(nm), *stored_path = strdup(pt);
    if (!name || !stored_path) {
      free(name);
      free(stored_path);
      break;
    }
    items[total++] = (Item){name, stored_path, false, cached_media[i].size};
  }
  pthread_mutex_unlock(&media_cache_mutex);

  if (music_daily_mix && category == 1 && total > 1) {
    unsigned seed = (unsigned)(time(NULL) / 86400);
    int keep = total < 25 ? total : 25;
    for (int i = 0; i < keep; i++) {
      seed = seed * 1664525u + 1013904223u;
      int swap = i + (int)(seed % (unsigned)(total - i));
      Item candidate = items[swap];
      items[swap] = items[i];
      items[i] = candidate;
    }
    for (int i = keep; i < total; i++) {
      free(items[i].name);
      free(items[i].path);
    }
    total = keep;
  }

  if (!total) {
    if (scanning && !preloaded)
      snprintf(folder_error, sizeof(folder_error), "%s",
               tr("Carregando biblioteca de mídias em segundo plano..."));
    else if (menu_search[0])
      snprintf(folder_error, sizeof(folder_error), "Nenhum arquivo encontrado para a pesquisa");
    else
      snprintf(folder_error, sizeof(folder_error), "%s",
               tr(favorites_view ? "Nenhuma favorita encontrada" : "Nenhuma mídia acima de 50 KB encontrada"));
  }
  if (capped)
    notify(tr("Limite de 4096 itens: organize em subpastas"));
  mode = 0;
  menu_dirty = true;
}
static void media_library_poll(void) {
  bool should_refresh = false;
  pthread_mutex_lock(&media_cache_mutex);
  if (media_scan_pending_refresh) {
    media_scan_pending_refresh = false;
    should_refresh = true;
  }
  pthread_mutex_unlock(&media_cache_mutex);
  if (should_refresh && mode == 0 && automatic_view) {
    populate_automatic_from_cache();
  }
}
static void scan_automatic_media(void) {
  pthread_mutex_lock(&media_cache_mutex);
  bool need_start = !media_preloaded && !media_scan_running;
  pthread_mutex_unlock(&media_cache_mutex);
  if (need_start)
    media_library_start_async(false);
  populate_automatic_from_cache();
}
static void rescan_automatic_media(void) {
  media_library_start_async(true);
  notify(tr("Atualizando biblioteca em segundo plano..."));
  populate_automatic_from_cache();
}
static unsigned format_video(void **opaque, char *chroma, unsigned *width,
                             unsigned *height, unsigned *pitches,
                             unsigned *lines) {
  (void)opaque;
  unsigned w = *width, h = *height;
  unsigned max_w = (unsigned)(dev_w > W ? dev_w : W);
  unsigned max_h = (unsigned)(dev_h > H ? dev_h : H);
#ifdef _WIN32
  /* Keep the source resolution across window and PiP resizes. */
  max_w = 3840; max_h = 2160;
#else
  if (max_w > 1920) max_w = 1920;
  if (max_h > 1080) max_h = 1080;
#endif
  if (!w || !h) {
    w = max_w;
    h = max_h;
  }
  double factor = fmin((double)max_w / w, (double)max_h / h);
  if (factor > 1)
    factor = 1;
  w = (unsigned)fmax(2, floor(w * factor));
  h = (unsigned)fmax(2, floor(h * factor));
  unsigned pitch = (w * 4 + 31) & ~31u;
  unsigned char *p = NULL;
  if (posix_memalign((void **)&p, 32, (size_t)pitch * h))
    return 0;
  memset(p, 0, (size_t)pitch * h);
  pthread_mutex_lock(&video.mutex);
#ifdef _WIN32
  _aligned_free(video.pixels);
#else
  free(video.pixels);
#endif
  video.pixels = p;
  video.width = w;
  video.height = h;
  video.pitch = pitch;
  video.ready = false;
  pthread_mutex_unlock(&video.mutex);
  memcpy(chroma, "RV32", 4);
  *width = w;
  *height = h;
  *pitches = pitch;
  *lines = h;
  return 1;
}
static void cleanup_video(void *opaque) {
  (void)opaque;
  pthread_mutex_lock(&video.mutex);
  video.ready = false;
  pthread_mutex_unlock(&video.mutex);
}
static void *lock_video(void *opaque, void **planes) {
  (void)opaque;
  pthread_mutex_lock(&video.mutex);
  planes[0] = video.pixels;
  return NULL;
}
static void unlock_video(void *opaque, void *picture, void *const *planes) {
  (void)opaque;
  (void)picture;
  (void)planes;
  video.ready = true;
  pthread_mutex_unlock(&video.mutex);
}
extern char **environ;
#include "yt_decoder.h"
#include "media_ui.h"
#ifdef _WIN32
#include "../windows/history.h"
#endif
// Browser uses the media state above.
#include "music_browser.h"

static void save_resume(void);
static void podcast_save_progress(void);
static void sfx_release_device(void);
static void radio_record_stop(void);
static bool playing_podcast;
static bool playing_youtube;
static bool playing_youtube_video;
static libvlc_media_player_t *crossfade_player;
static int crossfade_volume = 100;
static int crossfade_target, crossfade_source, crossfade_repeat;
static bool crossfade_attempted, crossfade_shuffle, crossfade_seen[MAX_FILES];
static int crossfade_seen_count;
static long long crossfade_begin_ms;
static char crossfade_path[PATH_MAX];

static void crossfade_cancel(void) {
  if (!crossfade_player) return;
  libvlc_media_player_stop(crossfade_player);
  libvlc_media_player_release(crossfade_player);
  crossfade_player = NULL;
  if (player) libvlc_audio_set_volume(player, crossfade_volume);
}

static void yt_stop_relay(void);
static void youtube_save_position_now(void);
static void stop_media(void) {
#ifdef _WIN32
  history_pending=0;
#endif
  crossfade_cancel();
  crossfade_attempted = false;
  radio_record_stop();
  if (playing_youtube) youtube_save_position_now();
  if (active && !playing_youtube && !preview_mode && resume_pending_ms < 0) save_resume();
  if (playing_podcast) resume_pending_ms = -1;
  playing_podcast = false;
  yd_close();
  yt_stop_relay();
  playing_youtube = false;
  playing_youtube_video = false;
  active = false;
  playing_radio = false;
  playing_iptv = false;
  playing_news_video = false;
  if (player)
    libvlc_media_player_stop(player);
  if (kp_amem_active)
    kp_amem_flush(NULL, 0);
  pthread_mutex_lock(&video.mutex);
  video.ready = false;
  pthread_mutex_unlock(&video.mutex);
  if (video_texture) {
    SDL_DestroyTexture(video_texture);
    video_texture = NULL;
  }
  texture_w = texture_h = 0;
  paused = false;
  mode = 0;
  menu_dirty = true;
}
/* Video player HUD state & sleep timer action (v2.1.7+) */
static int video_osd_row = 0;
static int video_dock_idx = 0;
static bool video_locked = false;
static long long video_ab_a = -1;
static long long video_ab_b = -1;
static char video_hud_toast[64] = "";
static uint32_t video_hud_toast_until = 0;
static int sleep_action = 0; /* 0=Pausar reprodução, 1=Desligar console */
/* Stage 1 Audio Lab state (v3.2.6+) */
static int audio_crossfade_sec = 3; /* 0, 2, 3, 4, 6 */
static bool audio_gapless = true;
static bool audio_loudness_norm = false;
static bool sleep_fade_out = true;
static bool sleep_end_of_track = false;
static bool sleep_eot_pending = false;
static unsigned long long audio_stats_sec = 0;
static unsigned long audio_stats_plays = 0;
static uint32_t audio_stats_last_ms = 0;
static long long audio_ab_a = -1;
static long long audio_ab_b = -1;
/* Stage 2 Gamer Mode state (v3.2.6+) */
static int game_mix_pct = 55; /* 10..100 */
static bool game_duck_enabled = false;
static bool hold_locked = false;
static int hold_combo_mode = 0; /* 0=L2+R2, 1=FN+SELECT */
static int battery_profile = 1; /* 0=Desempenho, 1=Equilibrado, 2=Economia */
static bool auto_eco_below20 = true;
static int game_genre_idx = 0; /* 0=RPG, 1=Corrida, 2=Ação, 3=Luta */
/* Stage 3 Connectivity state (v3.2.6+) */
static bool auto_fetch_lrc = true;
static bool auto_fetch_cover = true;
static bool dynamic_cover_theme = true;
static bool web_remote_enabled = true;
static int r36s_peer_mode = 0; /* 0=off, 1=send, 2=receive */
/* Stage 4 Customization state (restored & expanded in v3.3.1+) */
static int remap_x = 0;  /* 0=Padrão, 1=Loop A-B, 2=Visualizador, 3=Favorito, 4=Sem som */
static int remap_y = 0;
static int remap_l2 = 0; /* 0=Padrão (Loop A-B), 1=Vol -10%, 2=Visualizador, 3=Retrospectiva, 4=Brilho -10% */
static int remap_r2 = 0; /* 0=Padrão, 1=Vol +10%, 2=Visualizador, 3=Favorito, 4=Brilho +10% */
static int mini_combo_mode = 0; /* 0=L2+R2, 1=FN+START, 2=SELECT+START */
static uint32_t home_hidden_mask = 0;
static bool auto_eco_triggered = false;
static uint32_t auto_eco_next_check_ms = 0;

static void video_show_toast(const char *msg) {
  if (!msg || !msg[0]) return;
  snprintf(video_hud_toast, sizeof(video_hud_toast), "%.63s", msg);
  video_hud_toast_until = SDL_GetTicks() + 1800u;
  ui_anim_kick(400);
}

#include "r36s_hw.h"
#include "playlists.h"

#ifdef _WIN32
#include "../windows/audio.h"
#endif
#include "playback_engine.h"

#include "playback_resume.h"

/* Local M3U entries only: reject streams and nested playlists. */
static bool load_local_playlist(const char *filename) {
  struct stat st;
  if (stat(filename, &st) || !S_ISREG(st.st_mode) || st.st_size > 1024 * 1024) return false;
  FILE *f = fopen(filename, "rb");
  if (!f) return false;
  char directory[PATH_MAX], line[PATH_MAX + 4], candidate[PATH_MAX], resolved[PATH_MAX];
  if (!realpath(filename, directory)) { fclose(f); return false; }
  char *slash = strrchr(directory, '/');
  if (!slash) { fclose(f); return false; }
  if (slash == directory) slash[1] = 0; else *slash = 0;
  char *paths[MAX_FILES];
  int count = 0;
  while (count < MAX_FILES && fgets(line, sizeof(line), f)) {
    size_t n = strlen(line);
    if (n && line[n - 1] != '\n' && !feof(f)) {
      int ch; while ((ch = fgetc(f)) != '\n' && ch != EOF) {}
      continue;
    }
    while (n && (line[n - 1] == '\r' || line[n - 1] == '\n')) line[--n] = 0;
    char *entry = line;
    if (count == 0 && n >= 3 && !memcmp(entry, "\xef\xbb\xbf", 3)) entry += 3;
    while (*entry == ' ' || *entry == '\t') entry++;
    if (!*entry || *entry == '#' || strstr(entry, "://")) continue;
    int len = entry[0] == '/' ? snprintf(candidate, sizeof(candidate), "%s", entry)
                               : snprintf(candidate, sizeof(candidate), "%s/%s", directory, entry);
    if (len < 0 || len >= (int)sizeof(candidate) || !realpath(candidate, resolved) ||
        !audio_file(resolved) || stat(resolved, &st) || !S_ISREG(st.st_mode)) continue;
    paths[count] = strdup(resolved);
    if (!paths[count]) break;
    count++;
  }
  fclose(f);
  if (!count) return false;
  clear_queue();
  for (int i = 0; i < count; i++) queue_paths[i] = paths[i];
  queue_count = count;
  queue_index = queue_selected = 0;
  return true;
}
static void start_media(void) {
  if (!total)
    return;
  const char *path = items[selected].path;
  if (!path)
    return;
  if (items[selected].dir) {
    enter_folder(path);
    return;
  }
  if (playlist_file(path)) {
    if (load_local_playlist(path)) play_path(queue_paths[0]);
    else notify(tr("Playlist vazia ou inválida"));
    return;
  }
  build_queue();
  play_path(path);
}
static void parent_folder(void) {
  if (automatic_view) {
    automatic_view = false;
    favorites_view = false;
    menu_search[0] = 0;
    menu_search_kb = false;
    mode = music_hub_library ? MUSIC_HUB_MODE : 3;
    music_hub_library = music_daily_mix = false;
    return;
  }
  if (!strcmp(folder, location_root) || !strcmp(folder, "/")) {
    show_locations();
    return;
  }
  char parent[PATH_MAX];
  snprintf(parent, sizeof(parent), "%s", folder);
  char *p = strrchr(parent, '/');
  if (p && p > parent)
    *p = 0;
  else
    snprintf(parent, sizeof(parent), "/");
  enter_folder(parent);
}
static void size_string(long long bytes, char *out, size_t n) {
  if (bytes >= 1024LL * 1024 * 1024)
    snprintf(out, n, "%.1f GB", bytes / (1024.0 * 1024 * 1024));
  else
    snprintf(out, n, "%.1f MB", bytes / (1024.0 * 1024));
}
#include "sprites.h"
#include "sfx.h"
#define HOME_HUB_COLUMNS 4
#define HOME_HUB_COUNT 9
#define HOME_BLADE_COLUMNS 4
#define HOME_BLADE_PAGE_SIZE (2 * HOME_BLADE_COLUMNS)
#define HOME_PODCAST_ITEM HOME_HUB_COUNT
#define HOME_YOUTUBE_ITEM (HOME_HUB_COUNT + 1)
#define HOME_PORTS_ITEM (HOME_HUB_COUNT + 2)
#define HOME_DISCOVER_ITEM (HOME_HUB_COUNT + 3)
#define HOME_BLUETOOTH_ITEM (HOME_HUB_COUNT + 4)
#define HOME_BLADE_COUNT (HOME_BLUETOOTH_ITEM + 1)
static int home_top_focus = 0; /* 0 = tiles, 1 = banner, 2 = mini-player, 3 = chat */
static bool home_edit_mode = false;
static bool home_edit_grabbed = false;
static int home_tile_order[HOME_BLADE_COUNT];
static bool home_tile_order_ready = false;

static int default_blade_hub_item(int tile) {
  if (tile == 3) return HOME_PODCAST_ITEM;
  if (tile >= 4 && tile <= 9) return tile - 1;
  if (tile == 10) return HOME_YOUTUBE_ITEM;
  if (tile == 11) return HOME_PORTS_ITEM;
  if (tile == 12) return HOME_DISCOVER_ITEM;
  if (tile == 13) return HOME_BLUETOOTH_ITEM;
  return tile;
}

static void home_tile_order_reset(void) {
  for (int i = 0; i < HOME_BLADE_COUNT; i++) {
    home_tile_order[i] = default_blade_hub_item(i);
  }
  home_tile_order_ready = true;
}

static bool home_tile_order_valid(const int *arr) {
  bool seen[HOME_BLADE_COUNT] = {false};
  for (int i = 0; i < HOME_BLADE_COUNT; i++) {
    int v = arr[i];
    if (v < 0 || v >= HOME_BLADE_COUNT || seen[v]) return false;
    seen[v] = true;
  }
  return true;
}

static int blade_hub_item(int tile) {
  if (!home_tile_order_ready) home_tile_order_reset();
  if (tile < 0 || tile >= HOME_BLADE_COUNT) return default_blade_hub_item(tile);
  return home_tile_order[tile];
}

static void save_settings(void);

static void home_tile_swap(int a, int b) {
  if (!home_tile_order_ready) home_tile_order_reset();
  if (a == b || a < 0 || b < 0 || a >= HOME_BLADE_COUNT || b >= HOME_BLADE_COUNT) return;
  int tmp = home_tile_order[a];
  home_tile_order[a] = home_tile_order[b];
  home_tile_order[b] = tmp;
  save_settings();
  if (ui_sfx_enabled) sfx_play(SFX_MOVE);
}

static void read_home_order(FILE *file) {
  char line[256];
  rewind(file);
  while (fgets(line, sizeof(line), file)) {
    if (strncmp(line, "home_order ", 11) != 0) continue;
    int parsed[HOME_BLADE_COUNT];
    char *p = line + 11;
    int count = 0;
    while (count < HOME_BLADE_COUNT && *p) {
      char *end = NULL;
      long v = strtol(p, &end, 10);
      if (end == p) break;
      parsed[count++] = (int)v;
      p = end;
      while (*p == ',' || *p == ' ' || *p == '\t') p++;
    }
    if (count == HOME_BLADE_COUNT && home_tile_order_valid(parsed)) {
      memcpy(home_tile_order, parsed, sizeof(home_tile_order));
      home_tile_order_ready = true;
    }
    return;
  }
}
static int yt_queue_size(void);
static int yt_queue_index(void);
static const char *yt_queue_title(int idx);
static const char *kp_output_route = "Padrão";
#include "skin.h"
typedef struct {
  const char *name;
  SDL_Color background, panel_color, raised, text, secondary, highlight, subdued;
  SDL_Color fg_on_accent;
} KpTheme;
static const KpTheme themes[] = {
  {"Console Blade", {0,0,0,255}, {5,6,9,255}, {13,15,20,255}, {255,255,255,255}, {198,205,218,255}, {29,215,96,255}, {142,150,166,255}, {0,0,0,255}}
};
#define THEME_COUNT ((int)(sizeof(themes) / sizeof(themes[0])))
#define THEME_CONSOLE_BLADE 0
static int theme_index;
static void apply_theme(int index) {
  (void)index;
  theme_index = THEME_CONSOLE_BLADE;
  const KpTheme *t = &themes[THEME_CONSOLE_BLADE];
  bg = t->background; panel = t->panel_color; elevated = t->raised;
  textc = t->text; muted = t->secondary; accent = t->highlight; dim = t->subdued;
  accent_fg = t->fg_on_accent;
}
static void save_settings(void);
static int kp_sys_inject_run(const char *cmd, const char *arg);
static bool kp_export_audio_payload(const char *out_path, const char *target_path,
                                    bool is_script, bool enable_miniplayer);
extern char **environ;
// Online radio uses the same skin primitives and libVLC player.
#include "radio.h"
static void toggle_pause(void);
static void seek_media(long long delta);
#include "media_online.h"
#include "artist_profile.h"
#include "discover_hub.h"
#include "iptv.h"
#include "news.h"
#include "football.h"
#include "tuya.h"
#include "file_manager.h"
#include "youtube_music.h"
#include "ports_uninstaller.h"
#include "home_chat.h"
#ifdef _WIN32

#else
#include "bg_miniplayer.h"
#endif
#include "updater.h"
#include "weather.h"
#include "home_discover.h"
static void kp_sync_cover_accent(void) {
  const KpTheme *t = &themes[THEME_CONSOLE_BLADE];
  SDL_Color raw = {0, 0, 0, 0};
  bool has_art = false;
  if (active) {
    if (playing_radio && radio_art_texture && radio_tint.a) {
      raw = radio_tint;
      has_art = true;
    } else if (playing_podcast && podcast_art && podcast_tint.a) {
      raw = podcast_tint;
      has_art = true;
    } else if (cover_texture && cover_tint.a) {
      raw = cover_tint;
      has_art = true;
    }
  }
  kp_step_dynamic_accent(dynamic_cover_theme, raw, has_art, t->highlight, t->fg_on_accent);
}
static int home_poster_manual_offset = 0;
static int home_poster_slide_count = 4;
static void home_poster_next_slide(void) {
  int total = home_poster_slide_count > 0 ? home_poster_slide_count : 1;
  home_poster_manual_offset = (home_poster_manual_offset + 1) % total;
  if (ui_sfx_enabled) sfx_play(SFX_MOVE);
  ui_anim_kick(360);
}
static void home_open_active_player(void) {
  if (active) {
    if (playing_podcast) {
      podcast_player_open = true;
      mode = PODCAST_MODE;
    } else if (playing_youtube) {
      mode = playing_youtube_video ? 1 : 4;
    } else if (playing_radio) {
      mode = 7;
    } else {
      mode = playing_audio ? 4 : 1;
    }
  } else {
    favorites_view = false;
    menu_search[0] = 0;
    menu_search_kb = false;
    category = 1;
    scan_automatic_media();
  }
}
static void home_poster_data(HomePoster *poster) {
  const Uint32 rotation_ms = 300000u;
  static Uint32 refreshed_at, entered_at;
  Uint32 ticks = SDL_GetTicks();
  if (!entered_at) entered_at = ticks ? ticks : 1;
  if (!preview_mode) {
    news_poll(false);
    if (!refreshed_at || ticks - refreshed_at >= rotation_ms) {
      if (!refreshed_at && !news_count) {
        news_read();
        news_stale = true;
      }
      if (refreshed_at) weather_refresh_configured();
      refreshed_at = ticks ? ticks : 1;
      news_refresh_cat("all");
    }
  }

  time_t now = time(NULL);
  struct tm local = {0};
  localtime_r(&now, &local);
  const char *greeting = local.tm_hour < 12 ? tr("Bom dia") :
                         local.tm_hour < 18 ? tr("Boa tarde") : tr("Boa noite");
  char weather_title[96] = "", weather_sub[160] = "";
  bool have_weather = weather_home_hero_copy(weather_title, sizeof(weather_title),
                                              weather_sub, sizeof(weather_sub));
  static const struct {
    const char *tag;
    const char *heading;
    const char *subtitle;
    const char *banner;
  } promos[] = {
      /* All Explorar sections right after Clima (Slide 0) with new cohesive theme banners */
      {"EXPLORAR · NOTÍCIAS", "Manchetes do dia", "Fotos, categorias e vídeos direto no Explorar", "sprites/banner-news.jpg"},
      {"EXPLORAR · PLACAR", "Placar da Bola", "Jogos, estatísticas, eventos e escalações", "sprites/banner-football.jpg"},
      {"EXPLORAR · DEEZER", "Paradas e prévias", "Explore músicas em alta e ouça prévias", "sprites/banner-music.jpg"},
      {"EXPLORAR · LAST.FM", "Artistas semelhantes", "Descubra novas vozes pelo seu gosto", "sprites/banner-lastfm.jpg"},
      {"EXPLORAR · SÉRIES", "Guia TVmaze", "Sinopses, episódios e tendências da TV", "sprites/banner-series.jpg"},
      {"EXPLORAR · ANIMES", "Em alta no AniList", "Temporadas, notas e novidades de anime", "sprites/banner-anime.jpg"},
      {"EXPLORAR · FÓRMULA 1", "Calendário OpenF1", "Sessões, pistas e datas da temporada", "sprites/banner-f1.jpg"},
      {"EXPLORAR · JOGOS", "Grátis e brindes", "Promoções ativas e títulos Free-to-Play", "sprites/banner-games.jpg"},
      {"EXPLORAR · HOJE", "Wikipédia do dia", "Fatos históricos no idioma do player", "sprites/banner-wiki.jpg"},
      {"EXPLORAR · MOEDAS", "Câmbio e conversão", "Consulte USD, EUR, BRL e outras moedas", "sprites/banner-currency.jpg"},
      /* Core player apps */
      {"MÚSICAS", "Sua biblioteca", "Álbuns, letras e favoritos", "sprites/banner-music.jpg"},
      {"VÍDEOS", "Sessão de cinema", "Assista aos vídeos do cartão", "sprites/banner-video.jpg"},
      {"RÁDIO ONLINE", "Sintonize ao vivo", "Busque estações e salve as favoritas", "sprites/banner-radio.jpg"},
      {"PODCASTS", "Seus podcasts", "Escolha um programa e ouça os episódios", "sprites/banner-podcasts.jpg"},
      {"IPTV", "Canais ao vivo", "Saimo TV e IPTV-Org", "sprites/banner-iptv.jpg"},
      {"YOUTUBE MUSIC", "Músicas e vídeos", "Toque direto no player e no miniplayer", "sprites/banner-youtube.jpg"},
      {"BLUETOOTH", "Parear fones e caixas", "Conecte saída de áudio sem fio", "sprites/banner-options.jpg"},
  };
  const int promo_count = (int)(sizeof(promos) / sizeof(promos[0]));
  int headlines = !news_stale && !preview_mode ? news_count : 0;
  if (headlines > 4) headlines = 4;
  /* The first headline replaces the generic news promo. */
  if (headlines > 0) headlines--;
  pthread_mutex_lock(&weather_mutex);
  WeatherState today = weather_data;
  pthread_mutex_unlock(&weather_mutex);
  int promos_start = have_weather && today.valid ? 2 : 1;
  int total_slides = promos_start + promo_count + headlines;
  home_poster_slide_count = total_slides;
  int auto_step = preview_mode ? 0 : (int)((ticks - entered_at) / rotation_ms);
  poster->slide = (auto_step + home_poster_manual_offset) % total_slides;
  /* Alternate headlines with app banners while headlines are available. */
  int slot = poster->slide - promos_start;
  int article_index = slot >= 0 && slot < 2 * headlines && slot % 2 ? 1 + slot / 2 : -1;
  int promo = slot < 0 || article_index >= 0 ? -1 :
              slot < 2 * headlines ? slot / 2 : slot - headlines;
  static const int tabs[] = {DISCOVER_NEWS_TAB, DISCOVER_FOOTBALL_TAB, 0, DISCOVER_LASTFM, 2, 3, 4, 5, 6, 7};
  int tab = article_index >= 0 ? DISCOVER_NEWS_TAB :
            promo >= 0 && promo < (int)(sizeof(tabs) / sizeof(tabs[0])) ? tabs[promo] : -1;
  if (tab != banner_visible_tab) {
    banner_visible_tab = tab;
    banner_visible_since = ticks;
  }
  poster->explore = tab >= 0;
  if (promo == 0 && news_count && !preview_mode) article_index = 0;
  int weather_code = have_weather ? today.code : -1;
  bool is_day = have_weather ? today.is_day : local.tm_hour >= 6 && local.tm_hour < 19;
  const char *path = weather_banner(weather_code, is_day, local.tm_hour);
  if (poster->slide >= promos_start) {
    if (article_index >= 0) {
      path = "sprites/banner-news.jpg";
    } else {
      if (promo >= 0 && promo < promo_count && promos[promo].banner) path = promos[promo].banner;
    }
  }
  kp_load_banner(path);
  poster->image = kp_banner_texture;
  poster->image_width = kp_banner_width;
  poster->image_height = kp_banner_height;
  poster->slide_count = total_slides;
  if (poster->slide == 0) {
    snprintf(poster->tag, sizeof(poster->tag), "%s", have_weather ? weather_title : "K PLAYER");
    snprintf(poster->heading, sizeof(poster->heading), "%s", greeting);
    if (have_weather) snprintf(poster->subtitle, sizeof(poster->subtitle), "%s", weather_sub);
    else snprintf(poster->subtitle, sizeof(poster->subtitle), "%s %s", tr("Seu som."), tr("Sua tela."));
  } else if (poster->slide < promos_start) {
    snprintf(poster->tag, sizeof(poster->tag), "CLIMA HOJE • %.63s", today.city.name);
    snprintf(poster->heading, sizeof(poster->heading), "Mín %.15s°   Máx %.15s°", today.tmin, today.tmax);
    if (today.day_count)
      snprintf(poster->subtitle, sizeof(poster->subtitle), "Umidade %d%%  •  Chuva %d%%",
               today.humidity, today.days[0].rain_prob);
    else
      snprintf(poster->subtitle, sizeof(poster->subtitle), "Umidade %d%%  •  Vento %.15s km/h",
               today.humidity, today.wind);
  } else if (article_index < 0) {
    int p = promo;
    snprintf(poster->tag, sizeof(poster->tag), "%s", promos[p].tag);
    snprintf(poster->heading, sizeof(poster->heading), "%s", tr(promos[p].heading));
    snprintf(poster->subtitle, sizeof(poster->subtitle), "%s", tr(promos[p].subtitle));
    if (tab == DISCOVER_FOOTBALL_TAB) banner_football(poster, ticks);
    else if (tab >= 0 && tab < DISCOVER_NEWS_TAB) banner_api(poster, tab, ticks);
  } else {
    const NewsArticle *article = &news_articles[article_index];
    news_tex_frame_budget = 1;
    NewsTexSlot *thumb = news_get_thumb(article->image_path);
    if (thumb) {
      poster->image = thumb->tex;
      poster->image_width = thumb->w;
      poster->image_height = thumb->h;
    }
    snprintf(poster->tag, sizeof(poster->tag), "%s", tr("Notícias"));
    snprintf(poster->heading, sizeof(poster->heading), "%s", article->title);
    snprintf(poster->subtitle, sizeof(poster->subtitle), "%s%.140s", news_stale ? "Cache · " : "", article->source);
  }
}
#include "screensaver.h"
#include "splash.h"
// First-run screens use the skin drawing helpers.
#include "onboarding.h"
#include "wifi_diag.h"
#include "music_hub.h"
#include "ui_options.h"

static void toggle_pause(void) {
  if (yd.active) { paused = !paused; yd_pause(paused); return; }
  if (!active || !player)
    return;
  crossfade_cancel();
  paused = !paused;
  libvlc_media_player_set_pause(player, paused);
}
static void seek_media(long long delta) {
  if (yd.active) {
    long long t = yd_clock() + delta;
    if (yd.duration > 0 && t >= yd.duration) t = yd.duration - 500;
    if (!yd_start_pair(yd.input, yd.audio_input, yd.music, t < 0 ? 0 : t, yd.duration)) {
      stop_media();
      mode = YOUTUBE_MODE;
      notify("Falha ao buscar posição");
    } else yd_pause(paused);
    return;
  }
  if (!active || !player || !libvlc_media_player_is_seekable(player))
    return;
  long long t = now_ms() + delta, len = duration_ms();
  if (t < 0)
    t = 0;
  if (len > 0 && t >= len)
    t = len - 1;
  crossfade_cancel();
  libvlc_media_player_set_time(player, t);
}
static void open_options(void) {
  return_mode = mode;
  mode = 2;
  options_from_video = (return_mode == 1) || active;
  if (return_mode == 1)
    opt_entry_section = OPT_SEC_VIDEO;
  else if (return_mode == 3)
    opt_entry_section = OPT_SEC_HOME;
  else if (return_mode == 4)
    opt_entry_section = OPT_SEC_MUSIC;
  else if (return_mode == 8)
    opt_entry_section = OPT_SEC_IPTV;
  else if (return_mode == 7)
    opt_entry_section = OPT_SEC_RADIO;
  else
    opt_entry_section = OPT_SEC_ROOT;
  opt_enter_section(opt_entry_section);
}
static void video_exec_dock_action(void) {
  char msg[64] = "";
  if (yd.active && (video_dock_idx == 1 || video_dock_idx == 3 || video_dock_idx == 4)) {
    video_show_toast("Indisponível neste vídeo");
    return;
  }
  switch (video_dock_idx) {
  case 0: /* Pause / Play */
    toggle_pause();
    video_show_toast(paused ? "Pausado" : "Reproduzindo");
    break;
  case 1: { /* Playback speed */
    float nr = rate + 0.25f;
    if (nr > 2.01f) nr = 0.5f;
    if (!player || libvlc_media_player_set_rate(player, nr) == 0 || preview_mode) rate = nr;
    save_settings();
    snprintf(msg, sizeof(msg), "Velocidade: %.2fx", rate);
    video_show_toast(msg);
    break;
  }
  case 2: /* Aspect / Fit */
    fit = (fit + 1) % 3;
    save_settings();
    snprintf(msg, sizeof(msg), "Tela: %s",
             fit == 0 ? "Proporção original" : fit == 1 ? "Preencher (corte)" : "Esticar");
    video_show_toast(msg);
    break;
  case 3: /* Audio track */
    cycle_track(false, 1);
    track_label(false, msg, sizeof(msg));
    {
      char amsg[96];
      snprintf(amsg, sizeof(amsg), "Áudio: %.48s", msg[0] ? msg : "Padrão");
      video_show_toast(amsg);
    }
    break;
  case 4: /* Subtitle track */
    cycle_track(true, 1);
    track_label(true, msg, sizeof(msg));
    {
      char smsg[96];
      snprintf(smsg, sizeof(smsg), "Legenda: %.48s", msg[0] ? msg : "Desativada");
      video_show_toast(smsg);
    }
    break;
  case 5: { /* LCD Backlight Brightness */
    int next_b = kp_hw_brightness_pct + 20;
    if (next_b > 100) next_b = 20;
    kp_hw_set_brightness_pct(next_b);
    save_settings();
    snprintf(msg, sizeof(msg), "Brilho: %d%%", kp_hw_brightness_pct);
    video_show_toast(msg);
    break;
  }
  case 6: { /* A-B Loop */
    long long cur = now_ms();
    if (video_ab_a < 0) {
      video_ab_a = cur;
      video_ab_b = -1;
      char ta[24];
      time_string(video_ab_a, ta, sizeof(ta));
      snprintf(msg, sizeof(msg), "Ponto A marcado (%s)", ta);
    } else if (video_ab_b <= video_ab_a) {
      if (cur > video_ab_a + 500) {
        video_ab_b = cur;
        char ta[24], tb[24];
        time_string(video_ab_a, ta, sizeof(ta));
        time_string(video_ab_b, tb, sizeof(tb));
        snprintf(msg, sizeof(msg), "Loop A-B: %s → %s", ta, tb);
      } else {
        video_ab_a = video_ab_b = -1;
        snprintf(msg, sizeof(msg), "Loop A-B cancelado");
      }
    } else {
      video_ab_a = video_ab_b = -1;
      snprintf(msg, sizeof(msg), "Loop A-B desativado");
    }
    video_show_toast(msg);
    break;
  }
  case 7: /* Lock controls */
    video_locked = true;
    video_show_toast("Controles travados");
    break;
  }
}

static void key(SDL_Keycode k, bool repeat) {
  k = map_ab_key(k);
  if (kp_hw_screen_off) {
    if (!repeat) {
      kp_hw_set_screen_off(false);
      notify("Tela reativada");
    }
    return;
  }
  ui_anim_kick(320);
  if (kp_pin_modal_mode != KP_PIN_MODE_NONE) {
    if (!repeat) {
      sfx_play_for_key(k);
      kp_pin_handle_key(k);
    }
    return;
  }
  if (!repeat || k == SDLK_UP || k == SDLK_DOWN || k == SDLK_LEFT || k == SDLK_RIGHT)
    sfx_play_for_key(k);
  if (mode == BLUETOOTH_MODE && k != SDLK_ESCAPE) { bluetooth_key(k, repeat); return; }
  if (mode == ARTIST_PROFILE_MODE && k != SDLK_ESCAPE && k != SDLK_F1) { artist_profile_key(k, repeat); return; }
  if (mode == DISCOVER_MODE && k != SDLK_ESCAPE && k != SDLK_F1) { discover_key(k, repeat); return; }
  if (mode == MUSIC_HUB_MODE && k != SDLK_ESCAPE && k != SDLK_F1) { music_hub_key(k, repeat); return; }
  if (mode == 3 && chat_open) { chat_key(k, repeat); return; }
  if (radio_play_is_busy()) {
    if (mode == 8 && !repeat) { iptv_key(k); return; }
    if (mode == 7 && k != SDLK_ESCAPE && k != SDLK_F1 && k != SDLK_TAB)
      radio_key(k, repeat);
    else if (!repeat)
      notify("Aguarde a conexão da rádio");
    return;
  }
  if (k == SDLK_ESCAPE) {
    running = 0;
    return;
  }
  if (mode == 1 && video_locked) {
    osd_until = SDL_GetTicks() + 2500;
    if ((k == SDLK_SPACE || k == SDLK_F1) && !repeat) {
      video_locked = false;
      show_osd = true;
      video_show_toast("Controles destravados");
    }
    return;
  }
  if (k == SDLK_F12 && !repeat) {
    if (mode == 4) {
      ss_open(4);
      return;
    }
    if (mode == 13) {
      mode = ss_return_mode;
      menu_dirty = true;
      return;
    }
  }
  if (k == SDLK_F1 && !repeat) {
    if (mode == YOUTUBE_MODE) {
      youtube_key(k, false);
      return;
    }
    if (mode == 2)
      mode = return_mode;
    else
      open_options();
    return;
  }
  if (mode == 5) {
    welcome_focus = 0;
    if (k == SDLK_LEFT)
      language = (language + LANGUAGE_COUNT - 1) % LANGUAGE_COUNT;
    else if (k == SDLK_RIGHT)
      language = (language + 1) % LANGUAGE_COUNT;
    else if (k == SDLK_UP)
      language = (language + LANGUAGE_COUNT - 3) % LANGUAGE_COUNT;
    else if (k == SDLK_DOWN)
      language = (language + 3) % LANGUAGE_COUNT;
    else if (k == SDLK_m && !repeat)
      open_terms(5);
    else if ((k == SDLK_RETURN || k == SDLK_SPACE) && !repeat)
      finish_onboarding();
    return;
  }
  if (mode == 6) {
    if ((k == SDLK_BACKSPACE || k == SDLK_m) && !repeat)
      mode = terms_return;
    else if (k == SDLK_LEFT || k == SDLK_UP)
      terms_page = (terms_page + TERMS_COUNT - 1) % TERMS_COUNT;
    else if (k == SDLK_RIGHT || k == SDLK_DOWN)
      terms_page = (terms_page + 1) % TERMS_COUNT;
    return;
  }
  if (mode == 10) {
    if (k == SDLK_RETURN && !repeat) {
      if (stream_notice_target == 18) {
        if (adult_pin_enabled) {
          kp_pin_open_unlock(stream_notice_return);
        } else {
          adult_section_unlocked = true;
          save_settings();
          mode = stream_notice_return;
          notify("Seção +18 desbloqueada no serviço de IPTV");
        }
      } else if (stream_notice_target == 27) {
        kp_export_audio_payload("system-audio.json", "", false, true);
        int rc = kp_sys_inject_run("install", "system-audio.json");
        mode = stream_notice_return;
        if (rc == 0) {
          system_miniplayer_installed = true;
          bg_audio_preview = true;
          save_settings();
          kp_reboot_on_exit = true;
          notify("Mini-Player injetado! Reiniciando o aparelho com Mini-Player ativado...");
          if (!preview_mode && !getenv("KPLAYER_TEST_SYS_INJECT") && !getenv("KPLAYER_NO_REBOOT")) {
            running = 0;
          }
        } else {
          notify("Falha ao injetar no sistema (requer R36S root e libkp_overlay.so)");
        }
      } else if (stream_notice_target == 28) {
        int rc = kp_sys_inject_run("uninstall", NULL);
        mode = stream_notice_return;
        if (rc == 0) {
          system_miniplayer_installed = false;
          bg_audio_preview = false;
          save_settings();
          kp_reboot_on_exit = true;
          notify("Mini-Player desativado! Reiniciando o aparelho...");
          if (!preview_mode && !getenv("KPLAYER_TEST_SYS_INJECT") && !getenv("KPLAYER_NO_REBOOT")) {
            running = 0;
          }
        } else {
          notify("Falha ao remover injeção do sistema");
        }
      } else {
        stream_notice_accepted = true;
        if (stream_notice_target == 7)
          radio_open();
        else
          iptv_open();
      }
    } else if (k == SDLK_m && !repeat && stream_notice_target != 27 && stream_notice_target != 28) {
      open_terms(10);
      terms_page = (stream_notice_target == 18) ? 4 : 1;
    } else if (k == SDLK_BACKSPACE && !repeat) {
      mode = stream_notice_return;
    }
    return;
  }
  osd_until = SDL_GetTicks() + 3000;
  ss_touch_activity();
  if (mode == 13) {
    if (!repeat) screensaver_key(k);
    return;
  }
  if (mode == PODCAST_MODE) {
    podcast_key(k, repeat);
    return;
  }
  if (mode == YOUTUBE_MODE) {
    youtube_key(k, repeat);
    return;
  }
  if (mode == PORTS_MODE) {
    ports_key(k, repeat);
    return;
  }
  if (k == SDLK_TAB && !repeat) {
    toggle_pause();
    show_osd = true;
    return;
  }
  if (mode == 12) {
    if (!repeat) tutorial_key(k);
    return;
  }
  if (mode == 14) {
    if (!repeat) changelog_key(k);
    return;
  }
  if (mode == 2) {
    const int *ids = NULL;
    int cnt = opt_current_list(&ids);
    if (option == OPT_SWAP_AB && (k == SDLK_LEFT || k == SDLK_RIGHT)) {
      if (!repeat) change_option(1);
      return;
    }
    if ((k == SDLK_BACKSPACE || k == SDLK_m) && !repeat) {
      opt_go_back();
    } else if (opt_section == OPT_SEC_ROOT && cnt == OPT_ROOT_GRID_COUNT) {
      /* 3x2 category grid (0..5) + bottom row of 2 tiles (6..7) */
      if (k == SDLK_LEFT) {
        if (opt_cursor < 6) {
          int row = opt_cursor / 3;
          opt_cursor = row * 3 + ((opt_cursor % 3) + 2) % 3;
        } else {
          opt_cursor = (opt_cursor == 6) ? 7 : 6;
        }
        opt_sync_option_id();
      } else if (k == SDLK_RIGHT) {
        if (opt_cursor < 6) {
          int row = opt_cursor / 3;
          opt_cursor = row * 3 + ((opt_cursor % 3) + 1) % 3;
        } else {
          opt_cursor = (opt_cursor == 6) ? 7 : 6;
        }
        opt_sync_option_id();
      } else if (k == SDLK_UP) {
        if (opt_cursor < 3) opt_cursor = (opt_cursor == 2) ? 7 : 6;
        else if (opt_cursor < 6) opt_cursor -= 3;
        else opt_cursor = (opt_cursor == 6) ? 3 : 5;
        opt_sync_option_id();
      } else if (k == SDLK_DOWN) {
        if (opt_cursor < 3) opt_cursor += 3;
        else if (opt_cursor < 6) opt_cursor = (opt_cursor >= 5) ? 7 : 6;
        else opt_cursor = (opt_cursor == 6) ? 0 : 2;
        opt_sync_option_id();
      } else if (k == SDLK_RETURN && !repeat) {
        change_option(1);
      }
    } else if (k == SDLK_UP && cnt > 0) {
      opt_cursor = (opt_cursor + cnt - 1) % cnt;
      opt_sync_option_id();
    } else if (k == SDLK_DOWN && cnt > 0) {
      opt_cursor = (opt_cursor + 1) % cnt;
      opt_sync_option_id();
    } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
      int dir = (k == SDLK_LEFT) ? -1 : 1;
      if (option == 0 || option == 1 || option == 2 || option == 3 ||
          option == 4 || option == 5 || option == 11 ||
          option == 12 || option == 15 || option == 16 || option == 18 ||
          option == 26 || option == 27 || option == 28 ||
          (option == 29 && dir < 0) ||
          option == 52 || option == 61 || option == 70 ||
          option == 71 || option == 72 || option == 73 || option == 80 ||
          option == 81 || option == 88 ||
          option == OPT_DYNAMIC_COVER || option == OPT_AUTO_COVER ||
          option == OPT_AUTO_LRC || option == OPT_LYRIC_OFFSET ||
          option == OPT_CROSSFADE || option == OPT_GAPLESS ||
          option == OPT_LOUDNESS || option == OPT_SLEEP_FADE ||
          option == OPT_SLEEP_EOT || option == OPT_GAME_DUCK ||
          option == OPT_GAME_MIX || option == OPT_GAME_GENRE ||
          option == OPT_HOLD_LOCK || option == OPT_HOLD_COMBO ||
          option == OPT_BATTERY_PROFILE || option == OPT_AUTO_ECO ||
          option == OPT_REMAP_X || option == OPT_REMAP_Y ||
          option == OPT_REMAP_L2 || option == OPT_REMAP_R2 ||
          option == OPT_MINI_COMBO || option == OPT_PEER_R36S)
        change_option(dir);
    } else if (k == SDLK_RETURN && !repeat) {
      change_option(1);
    }
    return;
  }
  if (mode == 11) {
    if (!repeat) weather_key(k);
    return;
  }
  if (mode == 3) {
    dash_focus %= HOME_BLADE_COUNT;
    if (home_edit_mode) {
      home_top_focus = 0;
      if (k == SDLK_BACKSPACE && !repeat) {
        home_edit_mode = false;
        home_edit_grabbed = false;
        save_settings();
        notify(tr("Ordem dos blocos salva"));
        return;
      }
      if (k == SDLK_SPACE && !repeat) {
        home_tile_order_reset();
        home_edit_grabbed = false;
        save_settings();
        notify(tr("Ordem dos blocos restaurada"));
        return;
      }
      if (k == SDLK_RETURN && !repeat) {
        home_edit_grabbed = !home_edit_grabbed;
        if (ui_sfx_enabled) sfx_play(SFX_CONFIRM);
        return;
      }
      int row = dash_focus / HOME_BLADE_COLUMNS;
      int column = dash_focus % HOME_BLADE_COLUMNS;
      int target = dash_focus;
      if (k == SDLK_LEFT || k == SDLK_RIGHT) {
        int step = k == SDLK_LEFT ? -1 : 1;
        int row_start = row * HOME_BLADE_COLUMNS;
        int row_size = HOME_BLADE_COUNT - row_start;
        if (row_size > HOME_BLADE_COLUMNS) row_size = HOME_BLADE_COLUMNS;
        target = row_start + (column + step + row_size) % row_size;
      } else if (k == SDLK_UP || k == SDLK_DOWN) {
        int step = k == SDLK_UP ? -1 : 1;
        int row_count = (HOME_BLADE_COUNT + HOME_BLADE_COLUMNS - 1) / HOME_BLADE_COLUMNS;
        int next_row = (row + step + row_count) % row_count;
        int next = next_row * HOME_BLADE_COLUMNS + column;
        target = next < HOME_BLADE_COUNT ? next : HOME_BLADE_COUNT - 1;
      }
      if (target != dash_focus) {
        if (home_edit_grabbed) home_tile_swap(dash_focus, target);
        dash_focus = target;
      }
      return;
    }
    if (home_top_focus == 3) {
      if (k == SDLK_UP) home_top_focus = dash_focus % HOME_BLADE_COLUMNS < 2 ? 1 : 2;
      else if (k == SDLK_DOWN || k == SDLK_BACKSPACE) home_top_focus = 0;
      else if (k == SDLK_RETURN && !repeat) chat_enter();
      return;
    }
    if (home_top_focus == 1 || home_top_focus == 2) {
      if (k == SDLK_LEFT || k == SDLK_RIGHT) {
        home_top_focus = (home_top_focus == 1) ? 2 : 1;
      } else if (k == SDLK_DOWN) {
        home_top_focus = 3;
      } else if (k == SDLK_RETURN && !repeat) {
        if (home_top_focus == 1) home_poster_next_slide();
        else home_open_active_player();
      } else if (k == SDLK_SPACE && !repeat) {
        if (home_top_focus == 1) banner_open_section();
        else weather_open(3);
      } else if (k == SDLK_TAB && !repeat && active) {
        toggle_pause();
      } else if ((k == SDLK_q || k == SDLK_e) && !repeat && active) {
        home_open_active_player();
      } else if (k == SDLK_m && !repeat) {
        open_options();
      }
      return;
    }
    int row = dash_focus / HOME_BLADE_COLUMNS;
    int column = dash_focus % HOME_BLADE_COLUMNS;
    if (k == SDLK_LEFT || k == SDLK_RIGHT) {
      int step = k == SDLK_LEFT ? -1 : 1;
      int row_start = row * HOME_BLADE_COLUMNS;
      int row_size = HOME_BLADE_COUNT - row_start;
      if (row_size > HOME_BLADE_COLUMNS) row_size = HOME_BLADE_COLUMNS;
      dash_focus = row_start + (column + step + row_size) % row_size;
    } else if (k == SDLK_UP) {
      if (row == 0) {
        home_top_focus = 3;
        return;
      }
      int row_count = (HOME_BLADE_COUNT + HOME_BLADE_COLUMNS - 1) / HOME_BLADE_COLUMNS;
      int next_row = (row - 1 + row_count) % row_count;
      int next = next_row * HOME_BLADE_COLUMNS + column;
      dash_focus = next < HOME_BLADE_COUNT ? next : HOME_BLADE_COUNT - 1;
    } else if (k == SDLK_DOWN) {
      int row_count = (HOME_BLADE_COUNT + HOME_BLADE_COLUMNS - 1) / HOME_BLADE_COLUMNS;
      int next_row = (row + 1) % row_count;
      int next = next_row * HOME_BLADE_COLUMNS + column;
      dash_focus = next < HOME_BLADE_COUNT ? next : HOME_BLADE_COUNT - 1;
    }
    if (k == SDLK_RETURN && !repeat) {
      int df = blade_hub_item(dash_focus);
      favorites_view = false;
      menu_search[0] = 0;
      menu_search_kb = false;
      music_hub_library = music_daily_mix = false;
      if (df == 0) {
        mode = MUSIC_HUB_MODE;
      } else if (df == 1) {
        category = 2;
        scan_automatic_media();
      } else if (df == 2) {
        if (stream_notice_accepted)
          radio_open();
        else
          open_stream_notice(7, 3);
      } else if (df == 3) {
        if (stream_notice_accepted)
          iptv_open();
        else
          open_stream_notice(8, 3);
      } else if (df == 4) {
        tuya_open();
      } else if (df == 5) {
        fm_open();
      } else if (df == 6) {
        weather_open(3);
      } else if (df == 7) {
        wifi_transfer_open(3);
      } else if (df == 8) {
        open_options();
      } else if (df == HOME_PODCAST_ITEM) {
        podcast_open(3);
      } else if (df == HOME_YOUTUBE_ITEM) {
        youtube_open(3);
      } else if (df == HOME_PORTS_ITEM) {
        ports_open(3);
      } else if (df == HOME_DISCOVER_ITEM) {
        discover_open(3);
      } else if (df == HOME_BLUETOOTH_ITEM) {
        bluetooth_open_from(3);
      }
    } else if (k == SDLK_SPACE && !repeat) {
      weather_open(3);
    } else if (k == SDLK_TAB && !repeat && active) {
      toggle_pause();
    } else if ((k == SDLK_q || k == SDLK_e) && !repeat && active) {
      home_open_active_player();
    } else if (k == SDLK_m && !repeat) {
      open_options();
    }
    return;
  }
  if (mode == 7) {
    if (k == SDLK_PAGEUP && !repeat && !radio_search_kb)
      podcast_open(7);
    else if (k == SDLK_m && !repeat && !radio_search_kb && (playing_radio || radio_record_job))
      radio_record_toggle();
    else
      radio_key(k, repeat);
    return;
  }
  if (mode == 8) {
    if (!repeat) iptv_key(k);
    return;
  }
  if (mode == 9) {
    if (!repeat) football_key(k);
    return;
  }
  if (mode == 15) {
    if (!repeat) news_key(k);
    return;
  }
  if (mode == 16) {
    fm_key(k, repeat);
    return;
  }
  if (mode == 17) {
    if (!repeat) wifi_transfer_key(k);
    return;
  }
  if (mode == 18) {
    if (!repeat) diagnostics_key(k);
    return;
  }
  if (mode == 19) {
    if (!repeat) playlists_picker_key(k);
    return;
  }
  if (mode == 20) {
    if (!repeat) tuya_key(k);
    return;
  }
  if (mode == 0) {
    if (locations_view) {
      if (k == SDLK_UP)
        location_selected = (location_selected + LOCATION_COUNT - 1) % LOCATION_COUNT;
      else if (k == SDLK_DOWN)
        location_selected = (location_selected + 1) % LOCATION_COUNT;
      else if (k == SDLK_RETURN && !repeat)
        open_location();
      else if (k == SDLK_BACKSPACE && !repeat)
        mode = 3;
      else if (k == SDLK_LEFT || k == SDLK_RIGHT)
        category = (category + (k == SDLK_LEFT ? 2 : 1)) % 3;
      else if (k == SDLK_m && !repeat)
        refresh_locations();
      else if (k == SDLK_SPACE && !repeat && active)
        mode = playing_audio ? 4 : 1;
      return;
    }
    if (menu_search_kb) {
      if (!repeat) menu_search_kb_key(k);
      return;
    }
    if (!repeat && k == SDLK_PAGEUP && category == 2) {
      discover_video(true);
      return;
    }
    if (!repeat && k == SDLK_PAGEDOWN && selected < total && !items[selected].dir &&
        !audio_file(items[selected].name) && !playlist_file(items[selected].name)) {
      discover_video(false);
      return;
    }
    if (k == SDLK_q && !repeat) {
      menu_search_kb = true;
      menu_skb_row = 1;
      menu_skb_col = 0;
      return;
    }
    if (k == SDLK_e && !repeat && menu_search[0]) {
      menu_search[0] = 0;
      if (automatic_view) populate_automatic_from_cache();
      else scan();
      notify("Pesquisa limpa");
      return;
    }
    if (k == SDLK_UP && total)
      selected = (selected + total - 1) % total;
    else if (k == SDLK_DOWN && total)
      selected = (selected + 1) % total;
    else if (k == SDLK_RETURN && !repeat)
      start_media();
    else if (k == SDLK_BACKSPACE && !repeat) {
      parent_folder();
    } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
      favorites_view = false;
      music_daily_mix = false;
      category = (category + (k == SDLK_LEFT ? 2 : 1)) % 3;
      if (automatic_view)
        scan_automatic_media();
      else
        scan();
    } else if (k == SDLK_m && !repeat) {
      if (automatic_view)
        rescan_automatic_media();
      else
        scan();
      notify(tr("Biblioteca atualizada"));
    } else if (k == SDLK_SPACE && !repeat && active)
      mode = playing_audio ? 4 : 1;
    return;
  }
  if (playing_youtube && (mode == 4 || mode == 1) && !repeat) {
    if (k == SDLK_q || k == SDLK_e) { youtube_step(k == SDLK_q ? -1 : 1); return; }
    if (k == SDLK_BACKSPACE && (mode == 1 || music_control_focus < 0)) { mode = YOUTUBE_MODE; return; }
  }
  if (mode == 4) {
    if (audio_panel == 0 && k == SDLK_m && !repeat) {
      music_control_focus = music_control_focus < 0 ? 2 : -1;
      return;
    }
    if (audio_panel == 0 && music_control_focus >= 0) {
      if (k == SDLK_BACKSPACE || k == SDLK_SPACE) {
        music_control_focus = -1;
        return;
      }
      if (k == SDLK_LEFT || k == SDLK_RIGHT) {
        music_control_focus = (music_control_focus + (k == SDLK_LEFT ? 4 : 1)) % 5;
        return;
      }
      if (k == SDLK_RETURN && !repeat) {
        switch (music_control_focus) {
        case 0: seek_media(-10000); break;
        case 1: seek_media(10000); break;
        case 2:
          shuffle_enabled = !shuffle_enabled;
          memset(shuffle_seen, 0, sizeof(shuffle_seen));
          shuffle_seen_count = 0;
          save_settings();
          break;
        case 3:
          repeat_mode = (repeat_mode + 1) % 3;
          loop_video = repeat_mode == 1;
          save_settings();
          break;
        case 4: if (active) toggle_favorite(); break;
        }
        return;
      }
    }
    if (k == SDLK_BACKSPACE && !repeat) {
      if (audio_panel == 2 && parent_music_folder())
        return;
      if (fm_return_on_exit) {
        fm_return_on_exit = false;
        mode = 16;
      } else {
        mode = music_hub_library ? MUSIC_HUB_MODE : 3;
        music_hub_library = music_daily_mix = false;
      }
      return;
    }
    if (k == SDLK_SPACE && !repeat)
      switch_audio_panel();
    else if (k == SDLK_RETURN && !repeat) {
      if (audio_panel == 1 && playing_youtube && yt_queue_count > 0) {
        yt_play(yt_queue, yt_queue_count, queue_selected, !playing_youtube_video);
      } else if (audio_panel == 1 && queue_count) {
        queue_index = queue_selected;
        memset(shuffle_seen, 0, sizeof(shuffle_seen));
        shuffle_seen_count = 0;
        play_path(queue_paths[queue_index]);
      } else if (audio_panel == 2)
        play_music_entry();
      else
        toggle_pause();
    } else if (k == SDLK_UP || k == SDLK_DOWN) {
      int d = k == SDLK_UP ? -1 : 1;
      if (audio_panel == 1 && playing_youtube && yt_queue_count > 0)
        queue_selected = (queue_selected + d + yt_queue_count) % yt_queue_count;
      else if (audio_panel == 1 && queue_count)
        queue_selected = (queue_selected + d + queue_count) % queue_count;
      else if (audio_panel == 2 && music_total)
        music_selected = (music_selected + d + music_total) % music_total;
      else if (audio_panel == 0 && plain_count) {
        plain_scroll += d;
        if (plain_scroll < 0)
          plain_scroll = 0;
        if (plain_scroll >= plain_count)
          plain_scroll = plain_count - 1;
      }
    } else if (k == SDLK_m && !repeat) {
      if (audio_panel == 1 && queue_count > 1) {
        if (kp_queue_remove_at(queue_selected))
          notify("Faixa removida da fila");
      } else {
        audio_panel = 0;
        plain_scroll = 0;
      }
    } else if ((k == SDLK_PAGEUP || k == SDLK_PAGEDOWN) && !repeat) {
      if (audio_panel == 1 && queue_count > 1) {
        if (kp_queue_move_at(queue_selected, k == SDLK_PAGEUP ? -1 : 1))
          notify("Ordem da fila atualizada");
      } else if (k == SDLK_PAGEUP) {
        /* Quick L2 action in Music: custom remap or A-B Loop mark/clear */
        if (remap_l2 == 2) {
          ss_open(4);
        } else if (remap_l2 == 3) {
          char smsg[96];
          snprintf(smsg, sizeof(smsg), "Retrospectiva: %lu min • %lu reproduções",
                   (unsigned long)(audio_stats_sec / 60ULL), audio_stats_plays);
          notify(smsg);
        } else if (remap_l2 == 4) {
          int pct = kp_hw_step_brightness(-10);
          save_settings();
          char bmsg[48];
          snprintf(bmsg, sizeof(bmsg), "Brilho: %d%%", pct);
          notify(bmsg);
        } else if (active && !playing_radio) {
          long long pos = now_ms();
          if (audio_ab_a < 0) {
            audio_ab_a = pos;
            audio_ab_b = -1;
            char amsg[64];
            snprintf(amsg, sizeof(amsg), "Loop A marcado em %llds (L2 p/ B)", pos / 1000);
            notify(amsg);
          } else if (audio_ab_b < 0 && pos > audio_ab_a + 500) {
            audio_ab_b = pos;
            char bmsg[64];
            snprintf(bmsg, sizeof(bmsg), "Loop A-B ativo: %llds → %llds", audio_ab_a / 1000, audio_ab_b / 1000);
            notify(bmsg);
          } else {
            audio_ab_a = audio_ab_b = -1;
            notify("Loop A-B limpo");
          }
        }
      } else if (k == SDLK_PAGEDOWN) {
        if (remap_r2 == 2) {
          ss_open(4);
        } else if (remap_r2 == 3 && active) {
          toggle_favorite();
          notify(is_favorite() ? "Adicionada às favoritas" : "Removida das favoritas");
        } else if (remap_r2 == 4) {
          int pct = kp_hw_step_brightness(10);
          save_settings();
          char bmsg[48];
          snprintf(bmsg, sizeof(bmsg), "Brilho: %d%%", pct);
          notify(bmsg);
        } else {
          seek_media(30000);
          notify("+30s");
        }
      }
    } else if ((k == SDLK_q || k == SDLK_e) && !repeat) {
      next_media(k == SDLK_q ? -1 : 1);
      queue_selected = queue_index;
    } else if (k == SDLK_LEFT || k == SDLK_RIGHT)
      seek_media(k == SDLK_LEFT ? -10000 : 10000);
    return;
  }
  if (k == SDLK_BACKSPACE && !repeat) {
    if (mode == 1 && active) {
      mode = 3;
      return;
    }
    bool was_iptv = playing_iptv;
    bool was_news = playing_news_video;
    bool was_youtube = playing_youtube;
    bool was_fm = fm_return_on_exit;
    fm_return_on_exit = false;
    if (mode == 1)
      stop_media();
    mode = was_fm ? 16 : was_news ? 15 : was_iptv ? 8 : was_youtube ? YOUTUBE_MODE : 3;
    return;
  }
  bool osd_vis = show_osd && (SDL_GetTicks() < osd_until || paused || preview_mode);
  if (k == SDLK_RETURN && !repeat) {
    if (mode == 1 && osd_vis && video_osd_row == 1) {
      video_exec_dock_action();
    } else {
      toggle_pause();
      if (mode == 1) video_show_toast(paused ? "Pausado" : "Reproduzindo");
    }
  } else if (k == SDLK_SPACE && !repeat) {
    show_osd = !show_osd;
    if (show_osd) osd_until = SDL_GetTicks() + 3800;
    return;
  } else if (k == SDLK_m && !repeat) {
    if (mode == 4)
      toggle_favorite();
    else
      open_options();
  } else if ((k == SDLK_q || k == SDLK_e) && !repeat) {
    if (playing_iptv)
      iptv_step_channel(k == SDLK_q ? -1 : 1);
    else if (playing_youtube)
      youtube_step(k == SDLK_q ? -1 : 1);
    else
      next_media(k == SDLK_q ? -1 : 1);
  } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    if (mode == 1 && osd_vis && video_osd_row == 1) {
      video_dock_idx = (video_dock_idx + (k == SDLK_LEFT ? 7 : 1)) % 8;
    } else {
      seek_media(k == SDLK_LEFT ? -10000 : 10000);
      if (mode == 1) video_show_toast(k == SDLK_LEFT ? "-10s" : "+10s");
    }
  } else if (k == SDLK_PAGEUP || k == SDLK_PAGEDOWN) {
    seek_media(k == SDLK_PAGEUP ? -30000 : 30000);
    if (mode == 1) video_show_toast(k == SDLK_PAGEUP ? "-30s" : "+30s");
  } else if (k == SDLK_UP || k == SDLK_DOWN) {
    if (mode == 1) {
      if (!osd_vis) {
        show_osd = true;
        video_osd_row = 1;
      } else {
        video_osd_row = (k == SDLK_DOWN) ? 1 : 0;
      }
    }
  }
  show_osd = true;
  osd_until = SDL_GetTicks() + 3800;
}
static bool read_font(const char *path, unsigned char **data,
                      stbtt_fontinfo *info) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return false;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  rewind(f);
  if (n <= 0 || n > 20000000) {
    fclose(f);
    return false;
  }
  *data = malloc(n);
  if (!*data) {
    fclose(f);
    return false;
  }
  bool ok = fread(*data, 1, n, f) == (size_t)n;
  fclose(f);
  return ok &&
         stbtt_InitFont(info, *data, stbtt_GetFontOffsetForIndex(*data, 0));
}
static bool load_font(void) {
  return read_font("fonts/Interface.ttf", &fontdata, &font) &&
         read_font("fonts/Bold.ttf", &bolddata, &boldfont);
}
#include "app_settings.h"

#include "system_handoff.h"

static bool screenshot(const char *path) {
  SDL_Surface *s =
      SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
  if (!s)
    return false;
  bool ok = SDL_RenderReadPixels(renderer, NULL, s->format->format, s->pixels,
                                 s->pitch) == 0 &&
            SDL_SaveBMP(s, path) == 0;
  SDL_FreeSurface(s);
  return ok;
}
#ifdef _WIN32
#include "../windows/home.h"
#ifdef KP_PC_VERIFY
#include "../windows/verify.h"
#endif
#endif
int main(int argc, char **argv) {
  int64_t start_ms = kp_ov_now_ms();
  srand((unsigned)time(NULL));
  bool preview = argc > 1 && !strncmp(argv[1], "--preview", 9),
       check = argc > 1 && !strcmp(argv[1], "--check");
  signal(SIGINT, stop_signal);
  signal(SIGTERM, stop_signal);
#ifdef _WIN32
  char opened[MAX_PATH]={0};
#ifdef KP_PC_VERIFY
  char verify_dir[PATH_MAX];
  if(!realpath(".",verify_dir))return 28;
  int verify_stage=argc>1?atoi(argv[1]):1;
#endif
  int smoke=argc>1 && !strcmp(argv[1],"--desktop-test");
  if(argc>1 && argv[1][0]!='-' && supported(argv[1]))realpath(argv[1],opened);
  if (!win_paths()) {
    MessageBoxA(NULL, "Falha ao abrir a pasta local do KPlayer.", "K PLAYER", MB_ICONERROR);
    return 1;
#else
  signal(SIGPIPE, SIG_IGN);
  if (argc > 2 && !strcmp(argv[1], "--bg-audio")) {
    pid_t gpid = (argc > 3) ? (pid_t)strtol(argv[3], NULL, 10) : 0;
    return bg_miniplayer_main(argv[2], gpid);
#endif
  }
#ifdef _WIN32
#ifdef KP_PC_VERIFY
  if(!SetCurrentDirectoryA(verify_dir))return 29;
  strcpy(win_music,verify_dir);strcpy(win_videos,verify_dir);strcpy(win_portable,verify_dir);
#endif
  if(argc>1 && !strcmp(argv[1],"--check-folders")) {
    printf("Music=%s\nVideos=%s\nDownloads=%s\nDocuments=%s\nPictures=%s\nData=%s\n",
           win_music,win_videos,win_downloads,win_documents,win_pictures,win_data);
    return 0;
#else
  if (argc > 1 && !strcmp(argv[1], "--bg-ctl")) {
    return bg_ctl_main(argc, argv);
#endif
  }
#ifdef _WIN32
  SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
  setenv("KPLAYER_WINDOWED","1",1);
  setenv("KPLAYER_NO_REBOOT","1",1);
  setenv("KPLAYER_NO_POWEROFF","1",1);
  setenv("KPLAYER_CFW","Windows",1);
  setenv("KPLAYER_DISPLAY_W","1120",0);
  setenv("KPLAYER_DISPLAY_H","720",0);
#endif
  if (!load_sdl())
    return 1;
#ifdef _WIN32
  ((void (*)(void))GetProcAddress(playerSDL,"SDL_SetMainReady"))();
#endif
  bool vlc_loaded = false;
  if (!preview)
    vlc_loaded = (load_vlc() != 0);
  if (check) {
    printf("K PLAYER %s | SDL2 carregada | VLC %s\n", KPLAYER_VERSION,
           (vlc_loaded && p_libvlc_get_version) ? libvlc_get_version() : "indisponível");
    return 0;
  }
  /* Wayland / Sway (Arch R) app_id & borderless hints before SDL_Init / SDL_CreateWindow */
  if (!preview) {
    setenv("SDL_VIDEO_WAYLAND_WMCLASS", "kplayer", 0);
    SDL_SetHint("SDL_APP_ID", "kplayer");
    SDL_SetHint("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR", "0");
  }
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) < 0) {
    fprintf(stderr, "SDL: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "2");
#ifdef _WIN32
  SDL_ShowCursor(SDL_ENABLE);
#else
  SDL_ShowCursor(SDL_DISABLE);
#endif
  display_preview_lock = preview;
  int win_w = W, win_h = H;
  Uint32 win_flags = preview ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP;
  if (!preview && getenv("KPLAYER_WINDOWED")) {
    win_flags = SDL_WINDOW_RESIZABLE;
#ifdef _WIN32
    win_flags |= SDL_WINDOW_BORDERLESS;
#endif
    const char *ew = getenv("KPLAYER_DISPLAY_W");
    const char *eh = getenv("KPLAYER_DISPLAY_H");
    if (ew && eh) {
      int pw = atoi(ew), ph = atoi(eh);
      if (pw >= 320 && ph >= 240) { win_w = pw; win_h = ph; }
    }
  } else if (!preview && SDL_GetCurrentDisplayMode) {
    SDL_DisplayMode dm;
    if (SDL_GetCurrentDisplayMode(0, &dm) == 0 && dm.w >= 240 && dm.h >= 240) {
      win_w = dm.w;
      win_h = dm.h;
    }
  }
#ifdef _WIN32
  window = SDL_CreateWindow("K PLAYER | Windows Global " KPLAYER_VERSION, SDL_WINDOWPOS_CENTERED,
#else
  window = SDL_CreateWindow("K PLAYER", SDL_WINDOWPOS_CENTERED,
#endif
                            SDL_WINDOWPOS_CENTERED, win_w, win_h, win_flags);
  if (!window && !preview && (win_flags & SDL_WINDOW_FULLSCREEN_DESKTOP)) {
#ifdef _WIN32
    window = SDL_CreateWindow("K PLAYER | Windows Global " KPLAYER_VERSION, SDL_WINDOWPOS_CENTERED,
#else
    window = SDL_CreateWindow("K PLAYER", SDL_WINDOWPOS_CENTERED,
#endif
                              SDL_WINDOWPOS_CENTERED, win_w, win_h,
                              SDL_WINDOW_SHOWN | SDL_WINDOW_BORDERLESS);
  }
  if (!window) {
    fprintf(stderr, "Janela SDL: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }
  renderer = SDL_CreateRenderer(
      window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!renderer)
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
  if (!renderer) {
    fprintf(stderr, "Renderizador SDL: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  refresh_device_display();
  SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
  kp_sprites_load();
  if (!load_font()) {
    fprintf(stderr, "Fonte fonts/Interface.ttf ausente ou inválida\n");
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  if (preview) {
    preview_mode = true;
    if (argc > 3) {
      int l = atoi(argv[3]);
      if (l >= 0 && l < LANGUAGE_COUNT)
        language = l;
    }
    snprintf(folder, sizeof(folder), "midias");
    const char *names[] = {"Minhas músicas", "Meus vídeos",
                           "Noite tranquila.flac", "Viagem.mp4",
                           "Horizonte.mp3"};
    for (int i = 0; i < 5; i++)
      items[total++] =
          (Item){strdup(names[i]), strdup(names[i]), i < 2, 32500000};
    if (!strcmp(argv[1], "--preview-splash")) {
      splash_visual_progress = 0.72f;
      draw_boot_splash_frame(0.72f, "Preparando rádios, IPTV e Placar da Bola", 42, 0.0f);
    } else if (!strcmp(argv[1], "--preview-welcome"))
      draw_welcome();
    else if (!strcmp(argv[1], "--preview-terms")) {
      if (argc > 4)
        terms_page = atoi(argv[4]) % TERMS_COUNT;
      draw_terms();
    } else if (!strcmp(argv[1], "--preview-notice")) {
      stream_notice_target = 8;
      draw_stream_notice();
    } else if (!strcmp(argv[1], "--preview-audio")) {
      active = true;
      playing_audio = true;
      snprintf(title, sizeof(title), "Noite tranquila");
      snprintf(artist, sizeof(artist), "Faixa demonstrativa");
      lyrics[0] = (Lyric){0, "O dia vai ficando para trás"};
      lyrics[1] = (Lyric){30000, "E a música encontra seu lugar"};
      lyrics[2] = (Lyric){60000, "Um novo caminho para seguir"};
      lyric_count = 3;
      if (argc > 4) {
        char path[PATH_MAX];
        if (realpath(argv[4], path)) {
          snprintf(current_path, sizeof(current_path), "%s", path);
          media_ui_read_file_info(path);
          load_lyrics(path);
          load_cover(path);
          apply_local_metadata(path);
          queue_paths[0] = strdup(path);
          queue_count = 1;
          queue_index = queue_selected = 0;
          open_current_music_folder();
        }
      }
      if (argc > 5)
        audio_panel = atoi(argv[5]) % 3;
      if (argc > 6)
        preview_duration = atoll(argv[6]);
      kp_sync_cover_accent();
      draw_music();
    } else if (!strcmp(argv[1], "--preview-video")) {
      active = true;
      snprintf(media_name, sizeof(media_name), "Viagem.mp4");
      draw_video();
    } else if (!strcmp(argv[1], "--preview-options")) {
      if (argc > 4) apply_theme(atoi(argv[4]));
      option = 9;
      kp_options_has_underlay = true;
      draw_home();
      draw_options();
      kp_options_has_underlay = false;
    } else if (!strcmp(argv[1], "--preview-radio")) {
      radio_count = 3;
      snprintf(radio_stations[0].name, sizeof(radio_stations[0].name), "Rádio Ilha 107.1");
      snprintf(radio_stations[1].name, sizeof(radio_stations[1].name), "Rádio Massa");
      snprintf(radio_stations[2].name, sizeof(radio_stations[2].name), "Aline FM");
      for (int i = 0; i < radio_count; i++)
        snprintf(radio_stations[i].codec, sizeof(radio_stations[i].codec), "STREAM");
      radio_filter = 5;
      draw_radio();
    } else if (!strcmp(argv[1], "--preview-iptv")) {
      iptv_source = 0;
      iptv_view = IPTV_VIEW_CATS;
      if (iptv_ensure_cats_cap(3)) {
        iptv_cat_count = 3;
        snprintf(iptv_cats[0].id, sizeof(iptv_cats[0].id), "all");
        snprintf(iptv_cats[0].name, sizeof(iptv_cats[0].name), "Todos os canais");
        iptv_cats[0].count = 8;
        snprintf(iptv_cats[1].id, sizeof(iptv_cats[1].id), "grp:ESPORTES");
        snprintf(iptv_cats[1].name, sizeof(iptv_cats[1].name), "ESPORTES");
        iptv_cats[1].count = 4;
        snprintf(iptv_cats[2].id, sizeof(iptv_cats[2].id), "grp:FILMES");
        snprintf(iptv_cats[2].name, sizeof(iptv_cats[2].name), "FILMES E SÉRIES");
        iptv_cats[2].count = 3;
      }
      draw_iptv();
    } else if (!strcmp(argv[1], "--preview-news")) {
      news_count = 1;
      snprintf(news_articles[0].category, sizeof(news_articles[0].category), "breaking");
      snprintf(news_articles[0].cat_label, sizeof(news_articles[0].cat_label), "Urgente");
      snprintf(news_articles[0].title, sizeof(news_articles[0].title), "Manchete demonstrativa do Brasil");
      snprintf(news_articles[0].source, sizeof(news_articles[0].source), "Notícias BR");
      snprintf(news_articles[0].date, sizeof(news_articles[0].date), "Hoje");
      snprintf(news_articles[0].summary, sizeof(news_articles[0].summary), "Resumo das últimas notícias do Brasil e do mundo.");
      draw_news();
    } else if (!strcmp(argv[1], "--preview-football")) {
      football_count = 1;
      snprintf(football_matches[0].league, sizeof(football_matches[0].league), "Campeonato exemplo");
      snprintf(football_matches[0].home, sizeof(football_matches[0].home), "Time A");
      snprintf(football_matches[0].away, sizeof(football_matches[0].away), "Time B");
      snprintf(football_matches[0].score, sizeof(football_matches[0].score), "1 - 0");
      snprintf(football_matches[0].status, sizeof(football_matches[0].status), "45'");
      draw_football();
    } else if (!strcmp(argv[1], "--preview-weather")) {
      weather_view = WEATHER_VIEW_SETUP;
      draw_weather();
    } else if (!strcmp(argv[1], "--preview-tutorial")) {
      tutorial_from_options = false;
      draw_tutorial();
    } else if (!strcmp(argv[1], "--preview-changelog")) {
      draw_changelog();
    } else if (!strcmp(argv[1], "--preview-screensaver")) {
      active = true;
      playing_audio = true;
      snprintf(title, sizeof(title), "Noite tranquila");
      snprintf(artist, sizeof(artist), "K PLAYER R36S");
      lyrics[0] = (Lyric){0, "O dia vai ficando para trás"};
      lyrics[1] = (Lyric){30000, "E a música encontra seu lugar"};
      lyrics[2] = (Lyric){60000, "Um novo caminho para seguir"};
      lyric_count = 3;
      draw_screensaver();
    } else if (!strcmp(argv[1], "--preview-locations")) {
      show_locations();
      draw_menu();
    } else if (!strcmp(argv[1], "--preview-files")) {
      fm_open();
      draw_file_manager();
    } else if (!strcmp(argv[1], "--preview-library"))
      draw_menu();
    else {
      apply_theme(THEME_CONSOLE_BLADE);
      draw_home();
    }
    bool ok = screenshot(argc > 2 ? argv[2] : "preview.bmp");
    SDL_RenderPresent(renderer);
    kp_sprites_free();
    SDL_Quit();
    return ok ? 0 : 1;
  }
  if (vlc_loaded) {
#ifdef _WIN32
    bool use_amem=false;
    const char *args[]={"--no-video-title-show","--quiet","--ignore-config","--no-media-library","--no-plugins-cache"};
#ifdef KP_PC_VERIFY
    args[3]="--aout=dummy";args[1]="--verbose=2";
#endif
    engine=libvlc_new(5,args);
#else
    const char *env_aout = getenv("KPLAYER_AOUT");
    const char *aout_arg = "--aout=alsa";
    bool use_amem = false;
    if (env_aout && !strcmp(env_aout, "pulse"))
      aout_arg = "--aout=pulse";
    else if (env_aout && !strcmp(env_aout, "amem")) {
      aout_arg = "--aout=amem";
      use_amem = true;
    }
    const char *args[] = {"--no-xlib", "--no-video-title-show", "--quiet",
                          "--audio-replay-gain-mode=track",
                          "--audio-replay-gain-default=0", aout_arg};
    engine = libvlc_new(6, args);
    if (!engine && strcmp(aout_arg, "--aout=alsa") != 0) {
      args[5] = "--aout=alsa";
      use_amem = false;
      engine = libvlc_new(6, args);
    }
    if (!engine) {
      args[5] = "--aout=amem";
      use_amem = true;
      engine = libvlc_new(6, args);
    }
    if (!engine) {
      use_amem = false;
      engine = libvlc_new(5, args);
    }
#endif
    if (!engine) {
      const char *err = p_libvlc_errmsg ? libvlc_errmsg() : NULL;
      fprintf(stderr, "Aviso libvlc_new: %s (iniciando interface sem motor de mídia)\n",
              err ? err : "plugins VLC ausentes");
    } else {
      libvlc_set_user_agent(engine, "K PLAYER " KPLAYER_VERSION, "KPLAYER/" KPLAYER_VERSION);
      player = libvlc_media_player_new(engine);
      if (!player) {
        fprintf(stderr, "Aviso: libvlc_media_player_new falhou (iniciando interface sem motor de mídia)\n");
        libvlc_release(engine);
        engine = NULL;
      } else {
        load_equalizer_api();
        libvlc_video_set_callbacks(player, lock_video, unlock_video, NULL, NULL);
        libvlc_video_set_format_callbacks(player, format_video, cleanup_video);
        if (use_amem && p_libvlc_audio_set_callbacks && p_libvlc_audio_set_format) {
          kp_amem_attach(player);
        }
      }
    }
  } else {
    fprintf(stderr, "Aviso: libvlc.so.5 indisponível (iniciando interface sem motor de mídia)\n");
  }
  load_preferences();
  load_settings();
#ifdef _WIN32
  mode = 3;
  pc_init(smoke);
  frame_install();
  if(!smoke)pc_host_init();
  sound_load();
  library_init();
  history_load();
  if(!smoke&&!queue_count&&!active)pc_queue_read("desktop-queue.m3u8",true);
#else
  kp_sys_inject_detect();
  mode = !onboarding_done ? 5
       : (!tutorial_done ? 12
       : (strcmp(seen_version, KPLAYER_VERSION) != 0 ? 14 : 3));
#endif
  load_favorites();
  run_boot_splash();
  sfx_set_boot_ready(true);
#ifndef _WIN32
  weather_boot_refresh();
  updater_start_check(false);
  BgJackWatcher ui_jack;
  BgBtWatcher ui_bt;
  BgHwConfig ui_audio_cfg;
  bg_hw_load_config(".", &ui_audio_cfg);
  bg_jack_init(&ui_jack);
  const char *ui_backend = getenv("KPLAYER_AOUT");
  bg_bt_start(&ui_bt, !preview_mode && (getenv("PULSE_SERVER") ||
              (ui_backend && !strcmp(ui_backend, "pulse"))), ui_audio_cfg.bt_watch_enabled);
  int64_t route_check_ms = 0;
#endif
  bool first_frame = true;
#ifdef _WIN32
  if(opened[0]){clear_queue();play_path(opened);}
  unsigned smoke_frames=0;
  WORD previous=0;
  uint32_t pad_next=0;
  HMODULE xi=LoadLibraryExW(L"xinput1_4.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
  DWORD (WINAPI *pollpad)(DWORD,XINPUT_STATE*)=xi?(void*)GetProcAddress(xi,"XInputGetState"):NULL;

#endif
  ss_touch_activity();
  while (running) {
#ifndef _WIN32
    int64_t route_now = kp_ov_now_ms();
    if (!preview_mode && route_now >= route_check_ms) {
      route_check_ms = route_now + 500;
      bg_jack_poll_with_reopen(&ui_jack, route_now, "/dev/input");
      kp_output_route = ui_bt.bt_active ? "Bluetooth" :
          ui_jack.fd < 0 ? "Padrão" : ui_jack.headphones_in ? "Fone P2" : "Alto-falante";
    }
#endif
    uint32_t frame = SDL_GetTicks();
    sfx_poll(frame, active || radio_play_is_busy());
    media_library_poll();
#ifdef _WIN32
    library_tick();
    pc_host_poll(frame);
#endif
    fm_poll_main_thread();
    updater_poll_main_thread();
    if (!running) break;
    ss_check_idle(frame);
    /* Stage 1: accumulate listening stats & enforce A-B loop */
    if (active && playing_audio && !paused) {
      if (audio_stats_last_ms == 0) audio_stats_last_ms = frame;
      if (frame - audio_stats_last_ms >= 5000u) {
        audio_stats_sec += (unsigned long long)((frame - audio_stats_last_ms) / 1000u);
        audio_stats_last_ms = frame;
      }
      if (audio_ab_a >= 0 && audio_ab_b > audio_ab_a + 500 && player && now_ms() >= audio_ab_b) {
        libvlc_media_player_set_time(player, audio_ab_a);
      }
    } else {
      audio_stats_last_ms = 0;
    }
    /* Stage 2: automatic battery-saver profile below 20% */
    if (!preview_mode && auto_eco_below20 &&
        (auto_eco_next_check_ms == 0 || (int32_t)(frame - auto_eco_next_check_ms) >= 0)) {
      auto_eco_next_check_ms = frame + 30000u;
      int bpct = kp_hw_battery_pct(frame);
      if (bpct >= 0 && bpct < 20 && !auto_eco_triggered) {
        auto_eco_triggered = true;
        if (battery_profile != 2) {
          battery_profile = 2;
          if (kp_hw_brightness_pct > 45) kp_hw_set_brightness_pct(45);
          save_settings();
          notify("Bateria <20%: Economia automática ativada (brilho ≤45%)");
        }
      } else if (bpct >= 25) {
        auto_eco_triggered = false;
      }
    }
#ifdef _WIN32
    pc_timer_tick(frame);
#else
    if (sleep_choice && sleep_fade_out && active && player && p_libvlc_audio_set_volume) {
      int32_t left_ms = (int32_t)(sleep_end - frame);
      if (left_ms > 0 && left_ms <= 30000) {
        int v = (int)((long long)crossfade_volume * left_ms / 30000);
        if (v < 5) v = 5;
        libvlc_audio_set_volume(player, v);
      }
    }
    if (sleep_eot_pending && !active) {
      sleep_eot_pending = false;
      save_settings();
      notify("Timer de sono concluído no fim da faixa");
    }
    if (sleep_choice && (int32_t)(frame - sleep_end) >= 0) {
      sleep_choice = 0;
      sleep_end = 0;
      if (sleep_end_of_track && active && playing_audio && !playing_radio) {
        sleep_eot_pending = true;
        notify("Timer de sono: vai pausar no fim desta faixa");
      } else {
        if (active) { save_resume(); stop_media(); mode = 3; }
        if (player && p_libvlc_audio_set_volume) libvlc_audio_set_volume(player, crossfade_volume);
        save_settings();
        if (sleep_action == 1 && !preview_mode && !getenv("KPLAYER_NO_POWEROFF")) {
          char *p_argv[] = {"poweroff", NULL};
          pid_t pp = 0;
          if (posix_spawnp(&pp, "poweroff", NULL, NULL, p_argv, environ) != 0) {
            char *s_argv[] = {"systemctl", "poweroff", NULL};
            (void)posix_spawnp(&pp, "systemctl", NULL, NULL, s_argv, environ);
          }
          running = 0;
        } else {
          notify("Timer de sono concluído: reprodução pausada");
        }
      }
    }
#endif
#ifdef _WIN32
    if(pollpad && SDL_GetTicks()>=pad_next){
      XINPUT_STATE pad={0};
      if(!pollpad(0,&pad)){
        WORD buttons=pad.Gamepad.wButtons;
        SDL_Keycode keys[16]={SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT,SDLK_TAB,SDLK_F1,0,0,SDLK_q,SDLK_e,0,0,SDLK_RETURN,SDLK_BACKSPACE,SDLK_SPACE,SDLK_m};
        for(int i=0;i<16;i++)if(keys[i] && ((buttons&~previous)&(1<<i))){
          SDL_Event press={0};press.type=SDL_KEYDOWN;press.key.keysym.sym=keys[i];
          if(!pc_event(&press))key(keys[i],false);
        }
        previous=buttons;
      }else{previous=0;pad_next=SDL_GetTicks()+1200;}
    }
#endif
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
#ifdef _WIN32
      if(frame_event(&e)||pc_event(&e))continue;
      if(e.type==SDL_DROPFILE && e.drop.file){
        char path[PATH_MAX];
        if(desktop_drop(e.drop.file)) { /* folder or subtitle */ }
        else if(supported(e.drop.file) && realpath(e.drop.file,path)){
          bool home=pc_visible();
          clear_queue();play_path(path);
          if(home&&active&&playing_audio)mode=3;
        }
        else notify("Arquivo incompatível");
        ((void (*)(void*))GetProcAddress(playerSDL,"SDL_free"))(e.drop.file);
        continue;
      }
#endif
      if (e.type == SDL_QUIT) {
        if (!radio_play_is_busy()) running = 0;
      } else if (e.type == SDL_WINDOWEVENT &&
                 (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                  e.window.event == SDL_WINDOWEVENT_RESIZED)) {
        refresh_device_display();
      } else if (e.type == SDL_KEYDOWN) {
        if (hold_locked && !e.key.repeat) {
          SDL_Keycode sym = e.key.keysym.sym;
          if (sym == SDLK_TAB || sym == SDLK_ESCAPE || sym == SDLK_F12) {
            hold_locked = false;
            notify(tr("Modo Bolso: destravado"));
          } else {
            notify(tr("Modo Bolso ativo — pressione SELECT para destravar"));
          }
          continue;
        }
#ifdef _WIN32
        SDL_Keycode sym=e.key.keysym.sym;
        if(sym==SDLK_F11){
          video_action(PC_FULL); continue;
        }
        if(sym==SDLK_z || sym==SDLK_ESCAPE) sym=SDLK_BACKSPACE;
        else if(sym==SDLK_x) sym=SDLK_RETURN;
        else if(sym==SDLK_a) sym=SDLK_SPACE;
        else if(sym==SDLK_s) sym=SDLK_m;
        key(sym, e.key.repeat != 0);
#else
        key(e.key.keysym.sym, e.key.repeat != 0);
#endif
      } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        int mx = e.button.x, my = e.button.y;
        if (mode == 3 && !home_edit_mode) {
          if (chat_open) {
            if (my>=306 && my<450 && mx>=16 && mx<626) {
              chat_col=(mx-16)/61; chat_row=(my-306)/36;
              chat_key(SDLK_RETURN,false);
            } else if (my>=232 && my<277 && mx>=500) chat_key(SDLK_m,false);
            else if (my<46 && mx>=490) chat_key(SDLK_F1,false);
          } else if (mx>=14 && mx<=626 && my>=226 && my<268) {
            home_top_focus = 3;
            chat_enter();
          } else if (mx >= 14 && mx <= 386 && my >= 50 && my <= 216) {
            home_top_focus = 1;
            home_poster_next_slide();
          } else if (mx >= 396 && mx <= 626 && my >= 50 && my <= 216) {
            home_top_focus = 2;
            home_open_active_player();
          }
        } else if (mode == PODCAST_MODE) {
          podcast_mouse_down(mx, my);
        } else if (mode == YOUTUBE_MODE) {
          youtube_mouse_down(mx, my);
        } else if (mode == PORTS_MODE) {
          ports_mouse_down(mx, my);
        }
      }
    }
    radio_poll_play();
    online_poll();
    banner_poll();
    music_pick_poll();
    if (mode == MUSIC_HUB_MODE) music_pick_fetch(false);
    if (mode == DISCOVER_MODE && discover_pending && !online_job) discover_fetch(false);
    music_metadata_auto_tick(frame);
    youtube_poll();
    ports_poll();
    if (chat_open) {
      if (mode != 3) { chat_clear(); chat_open = false; }
      else chat_poll();
    }
    radio_retry_tick();
    if (active && (player || yd.active)) {
      if (playing_radio) radio_update_nowplaying();
      playback_resume_tick(frame);
#ifdef _WIN32
      if(subtitle_pause && resume_pending_ms<0 && player && libvlc_media_player_get_state(player)==libvlc_Playing){
          libvlc_media_player_set_pause(player,1);subtitle_pause=false;
      }
#endif
      if (playing_podcast) pc_clock_update(frame, now_ms(), !paused && resume_pending_ms < 0);
      if (mode == 1 && !paused && video_ab_a >= 0 && video_ab_b > video_ab_a) {
        long long cpos = now_ms();
        if (cpos >= video_ab_b) {
          if (yd.active) seek_media(video_ab_a - cpos);
          else libvlc_media_player_set_time(player, video_ab_a);
        }
      }
      if (playing_youtube) youtube_playback_tick(frame);
      if (!yd.active) update_metadata();
      libvlc_state_t state = yd.active ? yd_state() : libvlc_media_player_get_state(player);
#ifdef _WIN32
      if(history_pending && !yd.active && state==libvlc_Playing)history_confirm();
#endif
      if (state == libvlc_Error && !yd.active && !playing_audio && !playing_iptv &&
          !playing_news_video && !playing_radio && !playing_podcast && !playing_youtube &&
          current_path[0] && access(current_path, R_OK) == 0) {
        libvlc_media_player_stop(player);
        resume_pending_ms = -1;
        if (yd_start(current_path, false, 0, 0)) state = libvlc_Playing;
      }
      bool playing_in_home = mode == 3;
      if (playing_radio && state == libvlc_Playing) radio_note_playing();
      else if (playing_radio) radio_stable_since = 0;
      if (!yd.active && crossfade_poll(state)) {
        state = libvlc_Playing;
      }
      if (state == libvlc_Error) {
        bool was_podcast = playing_podcast;
        bool was_youtube = playing_youtube;
        bool was_iptv = playing_iptv;
        bool was_news = playing_news_video;
        bool was_radio = playing_radio;
        if (was_radio) { radio_record_stop(); active = false; playing_radio = false; paused = false; radio_schedule_retry(); }
        else stop_media();
        if (was_youtube) {
          yd_event("FAILED", -1, false);
          notify("YouTube falhou. Veja o diagnóstico via Wi-Fi");
        } else notify(tr("Falha na reprodução. Consulte log.txt"));
        if (was_radio)
          mode = 7;
        else if (was_news) mode = 15;
        else if (was_iptv) mode = 8;
        else if (was_podcast) mode = PODCAST_MODE;
        else if (was_youtube) mode = YOUTUBE_MODE;
      } else if (state == libvlc_Ended) {
        if (playing_podcast) {
          podcast_finish();
        } else if (playing_youtube) {
          bool yt_audio = !playing_youtube_video;
          int prev_mode = mode;
          bool repeat_current = repeat_mode == 1;
          bool advance = ((yt_audio && yt_autoplay) || yt_play_all) && yt_queue_count > 1;
          stop_media();
          mode = prev_mode;
          if (repeat_current || advance) {
            int next = repeat_current ? yt_queue_idx : (yt_queue_idx + 1) % yt_queue_count;
            if (!repeat_current && (shuffle_enabled || yt_mix)) next = (yt_queue_idx + 1 + rand() % (yt_queue_count - 1)) % yt_queue_count;
            if (!yt_job) yt_play(yt_queue, yt_queue_count, next, yt_audio);
          } else {
            mode = (prev_mode == 3) ? 3 : YOUTUBE_MODE;
          }
        } else if (playing_radio) {
          radio_record_stop();
          active = false;
          playing_radio = false;
          paused = false;
          radio_schedule_retry();
          mode = 7;
        } else if (playing_news_video) {
          stop_media();
          mode = 15;
        } else if (playing_iptv) {
          stop_media();
          mode = 8;
        } else if (repeat_mode == 1) {
          play_path(current_path);
#ifdef _WIN32
        } else if (!playing_audio && queue_index>=0 && queue_index<queue_count &&
                   !strcmp(current_path,queue_paths[queue_index]) && queue_advance(1,true))
          play_path(queue_paths[queue_index]);
        else if (playing_audio && queue_advance(1, true))
#else
        } else if (playing_audio && queue_advance(1, true))
#endif
          play_path(queue_paths[queue_index]);
        else {
          stop_media();
          mode = 3;
        }
      }
#ifdef _WIN32
      if(playing_in_home && playing_audio)mode=3;
#else
      if (playing_in_home) mode = 3;
#endif
    }
#ifdef _WIN32
    if(tray.hidden){
#ifdef KP_PC_VERIFY
      if(verify_stage==5&&SDL_GetTicks()>90000)return 122;
#endif
      SDL_Delay(40);continue;
    }
#endif
    if (kp_hw_screen_off) {
      begin_full_screen_pass();
      color((SDL_Color){0, 0, 0, 255});
      SDL_RenderClear(renderer);
#ifdef _WIN32
      frame_draw();
#endif
      SDL_RenderPresent(renderer);
      SDL_Delay(120);
      continue;
    }
    kp_sync_cover_accent();
#ifdef _WIN32
    if(pip.active && (!active||mode!=1||playing_audio))pip_toggle();
    if(pc.enabled && mode==1 && active && !playing_audio && !kp_pin_modal_mode)
      desktop_video();
    else
#endif
    {
    ui_trans_check_mode(mode);
    if (mode == 1)
      draw_video();
    else if (mode == 2) {
      /* Render the underlying active screen behind the compact Options popup */
      kp_options_has_underlay = true;
      int um = return_mode;
      if (um == 1) draw_video();
      else if (um == 3) { if (chat_open) draw_chat(); else draw_home(); }
      else if (um == 4) draw_music();
      else if (um == 7) draw_radio();
      else if (um == 8) draw_iptv();
      else if (um == 9) draw_football();
      else if (um == 11) draw_weather();
      else if (um == 15) draw_news();
      else if (um == 16) draw_file_manager();
      else if (um == 17) draw_wifi_transfer();
      else if (um == 18) draw_diagnostics();
      else if (um == 19) draw_playlists_picker();
      else if (um == 20) draw_tuya();
      else if (um == BLUETOOTH_MODE) draw_bluetooth();
      else if (um == MUSIC_HUB_MODE) draw_music_hub();
      else if (um == PODCAST_MODE) draw_podcasts();
      else if (um == YOUTUBE_MODE) draw_youtube();
      else if (um == PORTS_MODE) draw_ports_uninstaller();
      else if (um == ARTIST_PROFILE_MODE) draw_artist_profile();
      else if (um == DISCOVER_MODE) draw_discover_hub();
      else draw_menu();
      draw_options();
      kp_options_has_underlay = false;
    }
    else if (mode == 3) {
#ifdef _WIN32
      if (pc_visible()) desktop_draw();
      else
#endif
      if (chat_open) draw_chat();
      else draw_home();
    }
    else if (mode == 4)
      draw_music();
    else if (mode == 5)
      draw_welcome();
    else if (mode == 6)
      draw_terms();
    else if (mode == 7)
      draw_radio();
    else if (mode == 9)
      draw_football();
    else if (mode == 8)
      draw_iptv();
    else if (mode == 10)
      draw_stream_notice();
    else if (mode == 11)
      draw_weather();
    else if (mode == 12)
      draw_tutorial();
    else if (mode == 13)
      draw_screensaver();
    else if (mode == 14)
      draw_changelog();
    else if (mode == 15)
      draw_news();
    else if (mode == 16)
      draw_file_manager();
    else if (mode == 17)
      draw_wifi_transfer();
    else if (mode == 18)
      draw_diagnostics();
    else if (mode == 19)
      draw_playlists_picker();
    else if (mode == 20)
      draw_tuya();
    else if (mode == BLUETOOTH_MODE)
      draw_bluetooth();
    else if (mode == MUSIC_HUB_MODE)
      draw_music_hub();
    else if (mode == PODCAST_MODE)
      draw_podcasts();
    else if (mode == YOUTUBE_MODE)
      draw_youtube();
    else if (mode == PORTS_MODE)
      draw_ports_uninstaller();
    else if (mode == ARTIST_PROFILE_MODE)
      draw_artist_profile();
    else if (mode == DISCOVER_MODE)
      draw_discover_hub();
    else
      draw_menu();
    kp_pin_draw_modal();
    ui_trans_overlay();
    }
#ifdef _WIN32
#ifdef KP_PC_VERIFY
    int finished=0;
    int code=verify_media(verify_stage,&finished);
    if(code)return code;
    if(finished)running=0;
#endif
    frame_draw();
    if(smoke){
      if(smoke_frames==14 && getenv("KPLAYER_PC_CAPTURE")){
        int ww=0,hh=0;
        SDL_GetRendererOutputSize(renderer,&ww,&hh);
        SDL_RenderSetScale(renderer,1,1);SDL_RenderSetViewport(renderer,NULL);
        SDL_Surface *snap=SDL_CreateRGBSurfaceWithFormat(0,ww,hh,32,SDL_PIXELFORMAT_ARGB8888);
        if(snap && !SDL_RenderReadPixels(renderer,NULL,snap->format->format,snap->pixels,snap->pitch))
          SDL_SaveBMP(snap,getenv("KPLAYER_PC_CAPTURE"));
        if(snap)SDL_FreeSurface(snap);
        refresh_device_display();
      }
      if(!desktop_check(smoke_frames))return 6;
      smoke_frames++;
    }
#endif
    SDL_RenderPresent(renderer);
    if (first_frame) {
      first_frame = false;
      struct rusage usage = {0};
      getrusage(RUSAGE_SELF, &usage);
      fprintf(stderr, "KPlayer %s: primeira tela interativa em %lld ms, pico RSS %ld KiB\n",
              KPLAYER_VERSION, (long long)(kp_ov_now_ms() - start_ms), usage.ru_maxrss);
    }
    uint32_t elapsed = SDL_GetTicks() - frame;
    /* Smooth ~30 FPS during animations, transitions, focus glides, playback, and visualizers;
     * calm ~12.5 FPS idle to preserve R36S battery and reduce CPU redraws. */
    bool fast_anim = (mode == 5 || mode == 13 ||
                      ui_trans_tick != 0 ||
                      (int32_t)(ui_anim_active_until - frame) > 0 ||
                      (frame < note_until) ||
                      (active && !paused) ||
                      (mode == 16 && fm_is_job_busy()) ||
                      (mode == 2 && opt_section == OPT_SEC_UPDATE &&
                       (kp_upd_checking || kp_upd_applying)));
#ifdef _WIN32
    uint32_t frame_ms = mode==1 && !paused ? 15 : fast_anim ? 24 : 60;
#else
    uint32_t frame_ms = fast_anim ? 33 : (battery_profile == 2 ? 100 : 80);
#endif
    if (elapsed < frame_ms)
      SDL_Delay(frame_ms - elapsed);
  }
  wifi_transfer_stop();
  online_shutdown();
  if (banner_pid > 0) {
    kill(banner_pid, SIGTERM);
    while (waitpid(banner_pid, NULL, 0) < 0 && errno == EINTR) {}
  }
  if (playing_youtube) youtube_save_position_now();
  yd_close();
  chat_clear();
  youtube_shutdown();
  if (music_pick_pid > 0) {
    kill(music_pick_pid, SIGTERM);
    while (waitpid(music_pick_pid, NULL, 0) < 0 && errno == EINTR) {}
  }
  ports_shutdown();
  artist_shutdown();
  kp_hw_set_screen_off(false);
#ifdef _WIN32
  if(!smoke){
    pc_host_close();
    sound_store();
    if(!pc_session_save())fprintf(stderr,"Erro ao salvar a fila local\n");
  }
  spectrum_close();
#endif
  save_settings();
  save_resume();
#ifndef _WIN32
  bool handoff_ready = false;
  bg_bt_stop(&ui_bt);
  bg_jack_close(&ui_jack);
  bool minimize_ready = false;
  if (fm_exec_target_path[0] && fm_exec_use_handoff) {
    handoff_ready = kp_export_audio_payload(".bg-launch.json", fm_exec_target_path,
                                            fm_exec_is_script, fm_exec_keep_bg_audio);
  } else if (kp_minimize_on_exit && !kp_reboot_on_exit) {
    minimize_ready = kp_export_audio_payload(".bg-minimize.json", "", false, true);
  } else if (!fm_exec_target_path[0] && system_miniplayer_installed && !kp_reboot_on_exit) {
    if (kp_export_audio_payload("system-audio.json", "", false, true)) {
      (void)kp_sys_inject_run("sync-audio", "system-audio.json");
    }
  }
#endif
  stop_media();
  if (player)
    libvlc_media_player_release(player);
  if (engine)
    libvlc_release(engine);
  kp_amem_shutdown();
#ifdef _WIN32
  _aligned_free(video.pixels);
#else
  free(video.pixels);
#endif
  clear_items();
  for (int i = 0; i < CACHE; i++) {
    free(cache[i].s);
    if (cache[i].texture)
      SDL_DestroyTexture(cache[i].texture);
  }
  free(fontdata);
  free(bolddata);
  clear_queue();
  clear_music_entries();
  media_library_join();
#ifdef _WIN32
  library_unwatch();
  free(library_tags);
#endif
  clear_cached_media();
  if (cover_texture)
    SDL_DestroyTexture(cover_texture);
  if (podcast_art)
    SDL_DestroyTexture(podcast_art);
  artist_clear_photo();
  discover_clear_poster();
  if (discover_private) fclose(discover_private);
  if (radio_art_texture)
    SDL_DestroyTexture(radio_art_texture);
  news_clear_textures();
  fm_free_buffers();
  kp_sprites_free();
  sfx_quit();
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
#ifndef _WIN32
  if (handoff_ready) {
    return 43;
  }
  if (minimize_ready) {
    return 44;
  }
  if (fm_exec_target_path[0]) {
    if (!fm_exec_keep_bg_audio) {
      setenv("KPLAYER_DISABLE_OVERLAY", "1", 1);
    } else {
      unsetenv("KPLAYER_DISABLE_OVERLAY");
    }
    char exec_dir[PATH_MAX];
    snprintf(exec_dir, sizeof(exec_dir), "%s", fm_exec_target_path);
    char *sl = strrchr(exec_dir, '/');
    if (sl && sl > exec_dir) {
      *sl = 0;
      if (chdir(exec_dir) != 0) {
        /* continue even if chdir fails */
      }
    }
    if (fm_exec_is_script) {
      char *const bash_argv[] = {"/bin/bash", fm_exec_target_path, NULL};
      execv("/bin/bash", bash_argv);
      char *const sh_argv[] = {"/bin/sh", fm_exec_target_path, NULL};
      execv("/bin/sh", sh_argv);
    } else {
      char *const bin_argv[] = {fm_exec_target_path, NULL};
      execv(fm_exec_target_path, bin_argv);
    }
    _exit(127);
  }
  if (kp_reboot_on_exit && !preview_mode && !getenv("KPLAYER_NO_REBOOT") &&
      !getenv("KPLAYER_TEST_SYS_INJECT")) {
    sync();
    if (kp_sys_inject_run("reboot", NULL) != 0) {
      extern char **environ;
      char *r_argv[] = {"systemctl", "reboot", NULL};
      pid_t rp = 0;
      if (posix_spawnp(&rp, "systemctl", NULL, NULL, r_argv, environ) != 0) {
        char *fb_argv[] = {"reboot", NULL};
        (void)posix_spawnp(&rp, "reboot", NULL, NULL, fb_argv, environ);
      }
    }
    return 0;
  }
#endif
  return kp_upd_exit_code ? kp_upd_exit_code : 0;
}
