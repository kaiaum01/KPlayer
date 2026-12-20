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
#define CACHE 96
static SDL_Window *window;
static SDL_Renderer *renderer;
static int dev_w = W, dev_h = H;
/* 0 = Auto (Adaptativo sem barras), 1 = Preencher tela, 2 = Clássico 4:3. */
static int display_mode = 0;
static bool display_adaptive_active = false;
static bool display_preview_lock = false;
static int ui_slide_y;
static void begin_full_screen_pass(void) {
  if (!renderer || !display_adaptive_active) return;
  if (SDL_RenderSetScale) SDL_RenderSetScale(renderer, 1.0f, 1.0f);
  if (SDL_RenderSetViewport) {
    SDL_Rect full = {0, 0, dev_w, dev_h};
    SDL_RenderSetViewport(renderer, &full);
  }
}
static void begin_ui_pass(void) {
  if (!renderer || !display_adaptive_active) return;
  if (display_mode == 1) {
    if (SDL_RenderSetViewport) {
      SDL_Rect full = {0, (int)lroundf(ui_slide_y * (float)dev_h / H), dev_w, dev_h};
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
                   (int)lroundf((float)(dev_h - uh) / (2.0f * sc)) + ui_slide_y, W, H};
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
  if (display_preview_lock || display_mode == 2 ||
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
static SDL_Color bg = {18, 18, 18, 255}, panel = {24, 24, 24, 255};
static SDL_Color textc = {255, 255, 255, 255}, muted = {179, 179, 179, 255},
                 accent = {29, 185, 84, 255};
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
/* Escala global da fonte da interface (mantém measure() e label() juntas). */
#define FONT_SCALE 1.15f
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
static bool kp_font_alpha_lut_ready = false;
static void kp_font_init_lut(void) {
  if (kp_font_alpha_lut_ready) return;
  for (int i = 0; i < 256; i++) {
    float v = (float)i / 255.0f;
    /* Perceptual gamma boost + contrast lift so text reads dense and sharp on R36S LCD. */
    float boosted = powf(v, 0.54f) * 1.12f;
    if (boosted > 1.0f) boosted = 1.0f;
    kp_font_alpha_lut[i] = (unsigned char)lroundf(boosted * 255.0f);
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
  size_t npix = (size_t)t->w * (size_t)t->h;
  unsigned char *alpha_buf = calloc(npix, 1);
  unsigned char *pixels = malloc(npix * 4);
  if (!alpha_buf || !pixels) {
    free(alpha_buf);
    free(pixels);
    return t;
  }
  float scale = stbtt_ScaleForPixelHeight(size >= 17 ? &boldfont : &font,
                                          (float)font_px(size));
  int asc, desc, gap;
  stbtt_GetFontVMetrics(size >= 17 ? &boldfont : &font, &asc, &desc, &gap);
  float pen = 2;
  int baseline = (int)ceil(asc * scale) + 2;
  for (const unsigned char *p = (const unsigned char *)s; *p;) {
    int c, a, b, bw, bh, ox, oy;
    p = decode(p, &c);
    unsigned char *bitmap = stbtt_GetCodepointBitmap(
        size >= 17 ? &boldfont : &font, scale, scale, c, &bw, &bh, &ox, &oy);
    if (bitmap) {
      for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++) {
          int tx = (int)pen + ox + x, ty = baseline + oy + y;
          if (tx >= 0 && tx < t->w && ty >= 0 && ty < t->h) {
            size_t idx = (size_t)ty * (size_t)t->w + (size_t)tx;
            unsigned char ga = bitmap[y * bw + x];
            if (ga > alpha_buf[idx])
              alpha_buf[idx] = ga;
          }
        }
      stbtt_FreeBitmap(bitmap, NULL);
    }
    stbtt_GetCodepointHMetrics(size >= 17 ? &boldfont : &font, c, &a, &b);
    pen += a * scale;
  }
  /* Keep small controls and captions at the regular font weight. */
  float spread = size < 17 ? 0.0f : 0.34f;
  for (int y = 0; y < t->h; y++) {
    for (int x = 0; x < t->w; x++) {
      size_t idx = (size_t)y * (size_t)t->w + (size_t)x;
      int base_a = alpha_buf[idx];
      int neigh = 0;
      if (x > 0 && alpha_buf[idx - 1] > neigh) neigh = alpha_buf[idx - 1];
      if (x + 1 < t->w && alpha_buf[idx + 1] > neigh) neigh = alpha_buf[idx + 1];
      int combined = (int)((float)base_a + (float)neigh * spread * (1.0f - (float)base_a / 255.0f));
      if (combined > 255) combined = 255;
      unsigned char out_a = size < 17 ? (unsigned char)base_a : kp_font_alpha_lut[combined];
      size_t n = idx * 4;
      pixels[n] = pixels[n + 1] = pixels[n + 2] = 255;
      pixels[n + 3] = out_a;
    }
  }
  free(alpha_buf);
  t->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                 SDL_TEXTUREACCESS_STATIC, t->w, t->h);
  if (t->texture) {
    SDL_UpdateTexture(t->texture, NULL, pixels, t->w * 4);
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
static bool home_layout_inverted = false;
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
    if (lstat(path, &st) || S_ISLNK(st.st_mode))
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
  pthread_mutex_lock(&media_cache_mutex);
  if (complete && !scan_cancelled && running) {
    Item *old_items = cached_media;
    int old_total = cached_media_total;
    cached_media = stage;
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
static void media_library_join(void) {
  scan_cancelled = 1;
  pthread_mutex_lock(&media_cache_mutex);
  bool valid = media_scan_thread_valid;
  media_scan_thread_valid = false;
  pthread_mutex_unlock(&media_cache_mutex);
  if (valid)
    pthread_join(media_scan_thread, NULL);
}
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
  if (max_w > 1920) max_w = 1920;
  if (max_h > 1080) max_h = 1080;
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
  free(video.pixels);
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
// Browser uses the media state above.
#include "music_browser.h"

static void save_resume(void);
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
  crossfade_cancel();
  crossfade_attempted = false;
  radio_record_stop();
  playing_podcast = false;
  if (playing_youtube) youtube_save_position_now();
  if (active && !playing_youtube && !preview_mode && resume_pending_ms < 0) save_resume();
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
static int lyric_offset_ms = 0; /* -5000..+5000 */
static bool auto_fetch_lrc = true;
static bool web_remote_enabled = true;
static int r36s_peer_mode = 0; /* 0=off, 1=send, 2=receive */

static void video_show_toast(const char *msg) {
  if (!msg || !msg[0]) return;
  snprintf(video_hud_toast, sizeof(video_hud_toast), "%.63s", msg);
  video_hud_toast_until = SDL_GetTicks() + 1800u;
  ui_anim_kick(400);
}

#include "r36s_hw.h"
#include "playlists.h"

static void play_path_using(const char *path, libvlc_media_player_t *prepared) {
  radio_cancel_retries();
  resume_pending_ms = -1;
  if (!engine || !player) {
    notify(tr("Motor de mídia indisponível neste sistema"));
    return;
  }
  char saved[PATH_MAX];
  snprintf(saved, sizeof(saved), "%s", path);
  libvlc_media_t *m = prepared ? NULL : libvlc_media_new_path(engine, saved);
  if (!prepared && !m) {
    notify(tr("Não foi possível abrir a mídia"));
    return;
  }
  stop_media();
  if (prepared) {
    libvlc_media_player_release(player);
    player = prepared;
    libvlc_audio_set_volume(player, crossfade_volume);
  }
  sfx_release_device();
  snprintf(current_path, sizeof(current_path), "%s", saved);
  const char *name = strrchr(saved, '/');
  name = name ? name + 1 : saved;
  snprintf(media_name, sizeof(media_name), "%.511s", name);
  snprintf(title, sizeof(title), "%.511s", name);
  char *dot = strrchr(title, '.');
  if (dot)
    *dot = 0;
  artist[0] = album[0] = 0;
  playing_audio = audio_file(name);
  media_sample_rate = media_channels = media_bitrate_kbps = 0;
  media_ui_read_file_info(saved);
  load_lyrics(saved);
  load_cover(saved);
  apply_local_metadata(saved);
  plain_scroll = 0;
  queue_selected = queue_index;
  if (!prepared) {
    if (audio_loudness_norm && p_libvlc_media_add_option) {
      p_libvlc_media_add_option(m, ":audio-replay-gain-mode=track");
    }
    libvlc_media_player_set_media(player, m);
    libvlc_media_release(m);
    if (libvlc_media_player_play(player) < 0) {
      notify(tr("Falha ao iniciar. Consulte log.txt"));
      return;
    }
  }
  active = true;
  meta_pending = true;
  meta_deadline = SDL_GetTicks() + 8000;
  meta_next = 0;
  libvlc_media_player_set_rate(player, playing_audio ? 1.0f : rate);
  mode = playing_audio ? 4 : 1;
  if (playing_audio) {
    audio_ab_a = -1;
    audio_ab_b = -1;
    audio_stats_plays++;
  }
  if (!playing_audio) {
    video_osd_row = 0;
    video_dock_idx = 0;
    video_locked = false;
    video_ab_a = -1;
    video_ab_b = -1;
    long long wh_pos = kp_wh_find_ms(saved, NULL);
    if (wh_pos >= 5000) {
      resume_pending_ms = wh_pos;
      resume_deadline = SDL_GetTicks() + 15000;
      char wt[32], msg[64];
      time_string(wh_pos, wt, sizeof(wt));
      snprintf(msg, sizeof(msg), "Continuando de %s", wt);
      video_show_toast(msg);
    }
  }
  osd_until = SDL_GetTicks() + 3500;
  show_osd = true;
}
static void play_path(const char *path) { play_path_using(path, NULL); }

#define CROSSFADE_MS 3000

static bool crossfade_poll(libvlc_state_t state) {
  int cf_ms = audio_crossfade_sec * 1000;
  if (cf_ms <= 0 || kp_amem_active || !p_libvlc_audio_set_volume || !p_libvlc_audio_get_volume ||
      !p_libvlc_media_add_option || !playing_audio || playing_podcast ||
      playing_youtube || playing_radio || paused || repeat_mode == 1 || queue_count < 2 ||
      queue_index < 0 || queue_index >= queue_count ||
      strcmp(current_path, queue_paths[queue_index])) {
    crossfade_cancel();
    return false;
  }
  long long position = now_ms(), remaining = duration_ms() - position;
  if (crossfade_player) {
    libvlc_state_t incoming = libvlc_media_player_get_state(crossfade_player);
    if (queue_index != crossfade_source || crossfade_target >= queue_count ||
        strcmp(queue_paths[crossfade_target], crossfade_path) ||
        repeat_mode != crossfade_repeat || shuffle_enabled != crossfade_shuffle ||
        state == libvlc_Error || incoming == libvlc_Error || incoming == libvlc_Ended ||
        (state == libvlc_Ended && incoming != libvlc_Playing)) {
      crossfade_cancel();
      return false;
    }
    if (state == libvlc_Ended || (remaining <= 100 && incoming == libvlc_Playing)) {
      libvlc_media_player_t *prepared = crossfade_player;
      crossfade_player = NULL;
      queue_index = crossfade_target;
      memcpy(shuffle_seen, crossfade_seen, sizeof(shuffle_seen));
      shuffle_seen_count = crossfade_seen_count;
      int previous_mode = mode;
      play_path_using(crossfade_path, prepared);
      mode = previous_mode;
      return true;
    }
    if (incoming == libvlc_Playing) {
      long long elapsed = position - crossfade_begin_ms;
      if (elapsed > cf_ms) elapsed = cf_ms;
      if (elapsed < 0) elapsed = 0;
      int incoming_volume = (int)(crossfade_volume * elapsed / cf_ms);
      libvlc_audio_set_volume(player, crossfade_volume - incoming_volume);
      libvlc_audio_set_volume(crossfade_player, incoming_volume);
    }
    return false;
  }
  if (crossfade_attempted || state != libvlc_Playing || position < cf_ms || remaining > cf_ms ||
      remaining < 500 || resume_pending_ms >= 0)
    return false;
  crossfade_attempted = true;
  bool previous_seen[MAX_FILES];
  memcpy(previous_seen, shuffle_seen, sizeof(previous_seen));
  int previous_count = shuffle_seen_count;
  crossfade_source = queue_index;
  bool next = queue_advance(1, true);
  crossfade_target = queue_index;
  memcpy(crossfade_seen, shuffle_seen, sizeof(crossfade_seen));
  crossfade_seen_count = shuffle_seen_count;
  memcpy(shuffle_seen, previous_seen, sizeof(shuffle_seen));
  shuffle_seen_count = previous_count;
  queue_index = crossfade_source;
  if (!next || crossfade_target == crossfade_source) return false;
  const char *next_path = queue_paths[crossfade_target];
  if (!audio_file(next_path)) return false;
  libvlc_media_t *media = libvlc_media_new_path(engine, next_path);
  if (!media) return false;
  crossfade_player = libvlc_media_player_new(engine);
  if (!crossfade_player) {
    libvlc_media_release(media);
    return false;
  }
  crossfade_volume = libvlc_audio_get_volume(player);
  if (crossfade_volume < 0) crossfade_volume = 100;
  p_libvlc_media_add_option(media, ":no-video");
  libvlc_video_set_callbacks(crossfade_player, lock_video, unlock_video, NULL, NULL);
  libvlc_video_set_format_callbacks(crossfade_player, format_video, cleanup_video);
  libvlc_media_player_set_media(crossfade_player, media);
  libvlc_media_release(media);
  apply_equalizer_to(crossfade_player);
  if (libvlc_audio_set_volume(crossfade_player, 0) < 0 ||
      libvlc_media_player_play(crossfade_player) < 0) {
    crossfade_cancel();
    return false;
  }
  crossfade_repeat = repeat_mode;
  crossfade_shuffle = shuffle_enabled;
  crossfade_begin_ms = position;
  snprintf(crossfade_path, sizeof(crossfade_path), "%s", next_path);
  return false;
}
static void save_resume(void) {
  if (!active || playing_radio || playing_youtube || !current_path[0] || strchr(current_path, '\n') || strchr(current_path, '\r')) return;
  long long pos = now_ms();
  if (pos < 0) return;
  char full[PATH_MAX];
  if (!realpath(current_path, full)) return;
  if (!playing_audio && !playing_iptv && !playing_news_video) {
    kp_wh_record(full, pos, duration_ms());
  }
  FILE *f = fopen("resume.tmp", "w");
  if (!f) return;
  bool ok = fprintf(f, "%lld\n%s\n", pos, full) > 0;
  if (fclose(f) == 0 && ok) rename("resume.tmp", "resume.cfg");
}
static void resume_last(void) {
  FILE *f = fopen("resume.cfg", "r");
  if (!f) { notify(tr("Nenhuma mídia para retomar")); return; }
  char line[PATH_MAX + 4], position[40], *end;
  bool ok = fgets(position, sizeof(position), f) && fgets(line, sizeof(line), f);
  fclose(f);
  if (!ok || !strchr(position, '\n') || !strchr(line, '\n')) { notify(tr("Nenhuma mídia para retomar")); return; }
  long long ms = strtoll(position, &end, 10);
  if (end == position || *end != '\n' || ms < 0 || ms > 604800000LL) { notify(tr("Nenhuma mídia para retomar")); return; }
  line[strcspn(line, "\r\n")] = 0;
  struct stat st;
  if (line[0] != '/' || !supported(line) || stat(line, &st) || !S_ISREG(st.st_mode)) {
    notify(tr("Nenhuma mídia para retomar")); return;
  }
  char *path = strdup(line);
  if (!path) return;
  clear_queue();
  queue_paths[0] = path;
  queue_count = 1;
  queue_index = queue_selected = 0;
  play_path(path);
  if (active && !strcmp(current_path, path)) {
    resume_pending_ms = ms;
    resume_deadline = SDL_GetTicks() + 15000;
  }
}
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
    mode = 3;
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
#define HOME_HUB_COLUMNS 5
#define HOME_HUB_COUNT (2 * HOME_HUB_COLUMNS)
#define HOME_BLADE_COLUMNS 4
#define HOME_BLADE_PAGE_SIZE (2 * HOME_BLADE_COLUMNS)
#define HOME_PODCAST_ITEM HOME_HUB_COUNT
#define HOME_FOOTBALL_ITEM (HOME_HUB_COUNT + 1)
#define HOME_YOUTUBE_ITEM (HOME_HUB_COUNT + 2)
#define HOME_BLADE_COUNT (HOME_YOUTUBE_ITEM + 1)
#define HOME_ORIGINAL_COLUMNS 5
#define HOME_ORIGINAL_COUNT (2 * HOME_ORIGINAL_COLUMNS)
static int home_top_focus = 0; /* 0 = tiles, 1 = banner, 2 = mini-player, 3 = chat */
static bool home_edit_mode = false;
static bool home_edit_grabbed = false;
static int home_tile_order[HOME_BLADE_COUNT];
static bool home_tile_order_ready = false;

static int default_blade_hub_item(int tile) {
  if (tile == 3) return HOME_PODCAST_ITEM;
  if (tile >= 4 && tile <= 10) return tile - 1;
  if (tile == 11) return HOME_FOOTBALL_ITEM;
  if (tile == 12) return HOME_YOUTUBE_ITEM;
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
  int style;
  SDL_Color fg_on_accent;
} KpTheme;
static const KpTheme themes[] = {
  {"Preto e verde",    {18,18,18,255},   {24,24,24,255},   {36,36,36,255},   {255,255,255,255}, {179,179,179,255}, {29,185,84,255},   {145,145,145,255}, KP_STYLE_ORIGINAL, {18,18,18,255}},
  {"Preto e branco",   {15,15,15,255},   {28,28,28,255},   {45,45,45,255},   {255,255,255,255}, {190,190,190,255}, {245,245,245,255}, {150,150,150,255}, KP_STYLE_ORIGINAL, {15,15,15,255}},
  {"Branco e preto",   {248,248,248,255},{233,233,233,255},{218,218,218,255},{20,20,20,255},    {70,70,70,255},    {25,25,25,255},    {90,90,90,255},    KP_STYLE_ORIGINAL, {248,248,248,255}},
  {"Verde e preto",    {133,218,150,255},{166,231,179,255},{190,239,199,255},{12,35,18,255},    {32,78,43,255},    {10,45,20,255},    {39,91,50,255},    KP_STYLE_ORIGINAL, {133,218,150,255}},
  {"Preto e azul",     {11,17,29,255},   {19,29,46,255},   {31,45,68,255},   {245,249,255,255}, {178,193,212,255}, {102,182,255,255}, {149,165,184,255}, KP_STYLE_ORIGINAL, {11,17,29,255}},
  {"Preto e roxo",     {22,15,30,255},   {35,24,45,255},   {52,38,65,255},   {252,245,255,255}, {204,187,215,255}, {211,153,255,255}, {170,150,184,255}, KP_STYLE_ORIGINAL, {22,15,30,255}},
  {"Preto e vermelho", {24,14,15,255},   {39,23,24,255},   {59,35,36,255},   {255,246,246,255}, {218,185,185,255}, {255,139,139,255}, {185,149,149,255}, KP_STYLE_ORIGINAL, {24,14,15,255}},
  {"Preto e dourado",  {16,14,10,255},   {26,22,15,255},   {40,34,22,255},   {255,250,235,255}, {198,186,156,255}, {245,183,49,255},  {148,136,108,255}, KP_STYLE_ORIGINAL, {16,14,10,255}},
  {"Preto e ciano",    {9,18,22,255},    {15,28,35,255},   {24,43,53,255},   {240,253,255,255}, {162,202,212,255}, {34,211,238,255},  {116,155,166,255}, KP_STYLE_ORIGINAL, {9,18,22,255}},
  {"Preto e laranja",  {22,14,10,255},   {35,22,15,255},   {52,33,22,255},   {255,248,242,255}, {210,182,164,255}, {251,146,60,255},  {166,134,114,255}, KP_STYLE_ORIGINAL, {22,14,10,255}},
  {"Preto e rosa",     {24,13,22,255},   {38,20,34,255},   {56,30,50,255},   {255,244,252,255}, {214,178,205,255}, {244,114,182,255}, {170,132,160,255}, KP_STYLE_ORIGINAL, {24,13,22,255}},
  {"Meia-noite Neon",  {11,11,26,255},   {19,19,42,255},   {31,31,66,255},   {242,248,255,255}, {166,178,214,255}, {45,212,191,255},  {122,134,172,255}, KP_STYLE_ORIGINAL, {11,11,26,255}},
  {"Retrô Game Boy",   {155,188,15,255}, {139,172,15,255}, {122,156,16,255}, {15,56,15,255},    {40,86,36,255},    {15,56,15,255},    {48,98,48,255},    KP_STYLE_ORIGINAL, {155,188,15,255}},
  {"Oceano Profundo",  {7,19,32,255},    {12,31,52,255},   {20,46,74,255},   {240,249,255,255}, {158,192,220,255}, {56,189,248,255},  {114,150,180,255}, KP_STYLE_ORIGINAL, {7,19,32,255}},
  {"Console Blade",    {0,0,0,255},      {8,8,8,255},      {23,23,23,255},   {255,255,255,255}, {186,186,186,255}, {29,185,84,255},   {143,143,143,255}, KP_STYLE_BLADE,    {0,0,0,255}},
  {"Hi-Fi Deck",       {19,18,16,255},   {28,26,23,255},   {37,34,30,255},   {245,239,228,255}, {163,154,140,255}, {245,158,11,255},  {122,113,100,255}, KP_STYLE_HIFI,     {20,13,2,255}},
  {"Editorial Claro",  {243,241,235,255},{255,255,255,255},{233,229,220,255},{18,21,28,255},    {91,98,112,255},   {37,99,235,255},   {120,128,142,255}, KP_STYLE_EDITORIAL,{255,255,255,255}},
  {"Cinema Glass",     {8,8,12,255},     {20,20,28,255},   {32,32,44,255},   {248,247,250,255}, {167,163,180,255}, {225,29,72,255},   {120,116,136,255}, KP_STYLE_CINEMA,   {255,255,255,255}}
};
#define THEME_COUNT ((int)(sizeof(themes) / sizeof(themes[0])))
#define THEME_ORIGINAL 0
#define THEME_CONSOLE_BLADE 14
#define CLASSIC_COLOR_COUNT THEME_CONSOLE_BLADE
#define THEME_GROUP_COUNT 1
static int classic_color;
static int theme_index;
static int theme_group_index(void) {
  return 0;
}
static const char *theme_group_name(int index) {
  (void)index;
  return tr(themes[THEME_CONSOLE_BLADE].name);
}
static void apply_theme(int index) {
  /* v3.0.3: Locked to the single Console Blade theme (v3 default, index 14). */
  (void)index;
  classic_color = THEME_CONSOLE_BLADE;
  theme_index = THEME_CONSOLE_BLADE;
  kp_sprite_palette = THEME_CONSOLE_BLADE;
  const KpTheme *t = &themes[THEME_CONSOLE_BLADE];
  bg = t->background; panel = t->panel_color; elevated = t->raised;
  textc = t->text; muted = t->secondary; accent = t->highlight; dim = t->subdued;
  ui_style = KP_STYLE_BLADE;
  accent_fg = t->fg_on_accent;
}
static void step_theme_group(int step) {
  (void)step;
  apply_theme(THEME_CONSOLE_BLADE);
}
static void step_classic_color(int step) {
  (void)step;
  apply_theme(THEME_CONSOLE_BLADE);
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
#include "iptv.h"
static void football_open(void);
#include "news.h"
#include "football.h"
#include "tuya.h"
#include "file_manager.h"
#include "youtube_music.h"
#include "home_chat.h"
#include "bg_miniplayer.h"
#include "updater.h"
#include "weather.h"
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
      {"MÚSICAS", "Sua biblioteca", "Álbuns, letras e favoritos", "sprites/banner-music.jpg"},
      {"VÍDEOS", "Sessão de cinema", "Assista aos vídeos do cartão", "sprites/banner-video.jpg"},
      {"RÁDIO ONLINE", "Sintonize ao vivo", "Busque estações e salve as favoritas", "sprites/banner-radio.jpg"},
      {"IPTV", "Canais ao vivo", "Saimo TV e IPTV-Org", "sprites/banner-iptv.jpg"},
      {"NOTÍCIAS", "Manchetes do dia", "Confira as últimas notícias", "sprites/banner-news.jpg"},
      {"CASA SMART", "Controle sua casa", "Luzes e tomadas Tuya", "sprites/banner-iptv.jpg"},
      {"ARQUIVOS", "Explore o cartão", "Abra pastas e extraia arquivos", "sprites/banner-options.jpg"},
      {"CLIMA", "Previsão do tempo", "Veja os próximos dias na sua cidade", NULL},
      {"WI-FI", "Transfira arquivos", "Acesse o cartão pelo navegador", "sprites/banner-news.jpg"},
      {"OPÇÕES", "Personalize o K Player", "Ajuste o som e a reprodução", "sprites/banner-options.jpg"},
      {"PODCASTS", "Seus podcasts", "Escolha um programa e ouça os episódios", "sprites/banner-podcasts.jpg"},
      {"PLACAR DA BOLA", "Futebol ao vivo", "Veja o último resultado de cada time", "sprites/banner-football.jpg"},
      {"YOUTUBE MUSIC", "Músicas e vídeos", "Toque direto no player e no miniplayer", "sprites/banner-youtube.jpg"},
  };
  _Static_assert(sizeof(promos) / sizeof(promos[0]) == HOME_BLADE_COUNT, "One banner per app");
  const int promo_count = (int)(sizeof(promos) / sizeof(promos[0]));
  int headlines = !news_stale && !preview_mode ? news_count : 0;
  if (headlines > 4) headlines = 4;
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
  int article_index = slot >= 0 && slot < 2 * headlines && slot % 2 ? slot / 2 : -1;
  int weather_code = have_weather ? today.code : -1;
  bool is_day = have_weather ? today.is_day : local.tm_hour >= 6 && local.tm_hour < 19;
  const char *path = weather_banner(weather_code, is_day, local.tm_hour);
  if (poster->slide >= promos_start) {
    if (article_index >= 0) {
      path = "sprites/banner-news.jpg";
    } else {
      int p = slot < 2 * headlines ? slot / 2 : slot - headlines;
      if (p >= 0 && p < promo_count && promos[p].banner) path = promos[p].banner;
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
    int p = slot < 2 * headlines ? slot / 2 : slot - headlines;
    snprintf(poster->tag, sizeof(poster->tag), "%s", promos[p].tag);
    snprintf(poster->heading, sizeof(poster->heading), "%s", tr(promos[p].heading));
    snprintf(poster->subtitle, sizeof(poster->subtitle), "%s", tr(promos[p].subtitle));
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
    snprintf(poster->subtitle, sizeof(poster->subtitle), "%s", article->source);
  }
}
#include "screensaver.h"
#include "splash.h"
// First-run screens use the skin drawing helpers.
#include "onboarding.h"
#include "wifi_diag.h"
static void track_label(bool subtitle, char *out, size_t n) {
  if (!player) {
    snprintf(out, n, "%s", subtitle ? tr("Desativada") : tr("Padrão"));
    return;
  }
  int id =
      subtitle ? libvlc_video_get_spu(player) : libvlc_audio_get_track(player);
  if (subtitle && id < 0) {
    snprintf(out, n, "%s", tr("Desativada"));
    return;
  }
  libvlc_track_description_t *list =
      subtitle ? libvlc_video_get_spu_description(player)
               : libvlc_audio_get_track_description(player);
  snprintf(out, n, "%s", tr("Padrão"));
  for (libvlc_track_description_t *t = list; t; t = t->p_next)
    if (t->i_id == id) {
      snprintf(out, n, "%s", t->psz_name ? t->psz_name : tr("Faixa"));
      break;
    }
  libvlc_track_description_list_release(list);
}
/* Virtual typing search keyboard for Vídeos & Gerenciador de Arquivos (v2.0.6) */
static const char *menu_kb_rows[4] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL-",
    "ZXCVBNM. _"
};

static void menu_apply_search_now(void) {
  menu_search_kb = false;
  if (automatic_view) populate_automatic_from_cache();
  else scan();
}

static void draw_menu_search_keyboard(void) {
  backdrop();
  draw_header("PESQUISA");
  label("Pesquisar Vídeos e Arquivos", 24, 42, 23, textc, 580);
  label(ab_hint("Digite parte do nome • B digita • A apaga/fecha • X espaço"), 24, 72, 13, muted, 592);

  panel_card(24, 98, 592, 48, 12);
  char shown[80];
  snprintf(shown, sizeof(shown), "%.60s_", menu_search);
  label(shown[0] == '_' ? "Digite para filtrar..._" : shown, 40, 111, 18,
        menu_search[0] ? textc : muted, 560);

  const char *acts[3] = {"Buscar", "Limpar", tr("Voltar")};
  for (int i = 0; i < 3; i++) {
    bool focus = (menu_skb_row == 0 && menu_skb_col == i);
    card(24 + i * 200, 158, 192, 40, 10, focus, panel);
    centered(acts[i], 24 + i * 200, 169, 192, 15, focus ? accent : textc);
  }

  for (int r = 0; r < 4; r++) {
    int y = 212 + r * 58;
    for (int c = 0; c < 10; c++) {
      int x = 24 + c * 60;
      bool focus = (menu_skb_row == r + 1 && menu_skb_col == c);
      card(x, y, 54, 48, 10, focus, panel);
      char ch[4];
      char raw = menu_kb_rows[r][c];
      if (raw == ' ') snprintf(ch, sizeof(ch), "ESP");
      else { ch[0] = raw; ch[1] = 0; }
      centered(ch, x, y + 14, 54, raw == ' ' ? 12 : 17, focus ? accent : textc);
    }
  }
  const FooterHint hints[] = {{"DIR", "Mover"}, {"B", "Digitar"}, {"X", "Espaço"}, {"A", "Apagar"}, {"START", "Buscar"}};
  footer_hints(hints, 5);
}

static void menu_search_kb_key(SDL_Keycode k) {
  size_t len = strlen(menu_search);
  if (k == SDLK_UP) {
    menu_skb_row = (menu_skb_row + 4) % 5;
    if (menu_skb_row == 0 && menu_skb_col > 2) menu_skb_col = 2;
  } else if (k == SDLK_DOWN) {
    menu_skb_row = (menu_skb_row + 1) % 5;
    if (menu_skb_row == 0 && menu_skb_col > 2) menu_skb_col = 2;
  } else if (k == SDLK_LEFT) {
    int cols = menu_skb_row == 0 ? 3 : 10;
    menu_skb_col = (menu_skb_col + cols - 1) % cols;
  } else if (k == SDLK_RIGHT) {
    int cols = menu_skb_row == 0 ? 3 : 10;
    menu_skb_col = (menu_skb_col + 1) % cols;
  } else if (k == SDLK_BACKSPACE) {
    if (len > 0) menu_search[len - 1] = 0;
    else menu_apply_search_now();
  } else if (k == SDLK_SPACE) {
    if (len + 1 < sizeof(menu_search)) {
      menu_search[len] = ' ';
      menu_search[len + 1] = 0;
    }
  } else if (k == SDLK_RETURN) {
    if (menu_skb_row == 0) {
      if (menu_skb_col == 0) menu_apply_search_now();
      else if (menu_skb_col == 1) menu_search[0] = 0;
      else menu_apply_search_now();
    } else {
      char ch = menu_kb_rows[menu_skb_row - 1][menu_skb_col];
      if (len + 1 < sizeof(menu_search)) {
        menu_search[len] = ch;
        menu_search[len + 1] = 0;
      }
    }
  } else if ((k >= SDLK_a && k <= SDLK_z) || (k >= SDLK_0 && k <= SDLK_9) ||
             k == SDLK_MINUS || k == SDLK_PERIOD) {
    if (len + 1 < sizeof(menu_search)) {
      menu_search[len] = (char)k;
      menu_search[len + 1] = 0;
    }
  }
  menu_dirty = true;
}

/* Contextual vertical Options menu (v2.0.6):
 * - General root (OPT_SEC_ROOT): strictly alphabetical (A-Z), no player/TV/radio clutter,
 *   penultimate [A] Verificar atualizacoes, last Sair.
 * - Video player (OPT_SEC_VIDEO), Music player (OPT_SEC_MUSIC),
 *   TV/IPTV (OPT_SEC_IPTV), Radio (OPT_SEC_RADIO): contextual options only! */
enum {
  OPT_SEC_ROOT = 0,
  OPT_SEC_WEATHER = 1,
  OPT_SEC_UPDATE = 2,
  OPT_SEC_VIDEO = 3,
  OPT_SEC_MUSIC = 4,
  OPT_SEC_IPTV = 5,
  OPT_SEC_RADIO = 6,
  OPT_SEC_SCREENSAVER = 7,
  OPT_SEC_THEME = 8
};

static int opt_section = OPT_SEC_ROOT;
static int opt_entry_section = OPT_SEC_ROOT;
static int opt_cursor = 0;
static int opt_scroll = 0;

/* General Root order (strict A-Z, then penultimate [A] Verificar atualizacoes, then last Sair):
 * 80=Ação do timer de sono, 18=Adaptação de tela, 82=Backup e restauração,
 * 81=Brilho da tela, 22=Clima e Localização, 83=Diagnóstico do sistema,
 * 5=Idioma, 24=Layout da tela inicial, 27=Mini-Player no Sistema Inteiro,
 * 25=Protetor de tela, 20=Rever comandos, 26=Sons das teclas, 9=Tema,
 * 6=Termos de uso, 15=Timer de sono, 84=Transferir via Wi-Fi,
 * 19=[A] Verificar atualizações (penultimate), 8=Sair (last). */
enum {
  OPT_SWAP_AB = 90,
  OPT_ORGANIZE_HOME = 91,
  OPT_RESET_HOME = 92,
  OPT_YOUTUBE = 93,
  OPT_MINIMIZE = 94,
  OPT_CROSSFADE = 95,
  OPT_GAPLESS = 96,
  OPT_LOUDNESS = 97,
  OPT_AB_LOOP = 98,
  OPT_SLEEP_FADE = 99,
  OPT_SLEEP_EOT = 100,
  OPT_STATS = 101,
  OPT_GAME_DUCK = 102,
  OPT_GAME_MIX = 103,
  OPT_GAME_GENRE = 104,
  OPT_HOLD_LOCK = 105,
  OPT_HOLD_COMBO = 106,
  OPT_BATTERY_PROFILE = 107,
  OPT_AUTO_ECO = 108,
  OPT_LYRIC_OFFSET = 109,
  OPT_AUTO_LRC = 110,
  OPT_WEB_REMOTE = 111,
  OPT_PEER_R36S = 112,
  OPT_BACKUP_NOW = 113
};
enum { OPT_CAT_ALL = 0, OPT_CAT_CONTROLS = 1, OPT_CAT_AUDIO = 2, OPT_CAT_SYSTEM = 3, OPT_CAT_COUNT = 4 };
static int opt_root_cat = OPT_CAT_ALL;
static bool kp_minimize_on_exit = false;
static bool kp_options_has_underlay = false;
static const int opt_root_ids[] = {80, 18, 82, 81, 22, 83, 5, 24, OPT_ORGANIZE_HOME, OPT_RESET_HOME, 27, 25, 20, 26, 6, 15, OPT_SLEEP_FADE, OPT_SLEEP_EOT, OPT_CROSSFADE, OPT_GAPLESS, OPT_LOUDNESS, OPT_AB_LOOP, OPT_STATS, OPT_AUTO_LRC, OPT_LYRIC_OFFSET, OPT_GAME_DUCK, OPT_GAME_MIX, OPT_GAME_GENRE, OPT_HOLD_LOCK, OPT_HOLD_COMBO, OPT_BATTERY_PROFILE, OPT_AUTO_ECO, OPT_WEB_REMOTE, OPT_PEER_R36S, OPT_BACKUP_NOW, 84, OPT_YOUTUBE, OPT_SWAP_AB, OPT_MINIMIZE, 19, 8};
#define OPT_ROOT_COUNT ((int)(sizeof(opt_root_ids) / sizeof(opt_root_ids[0])))
static const int opt_cat_controls_ids[] = {OPT_SWAP_AB, OPT_HOLD_LOCK, OPT_HOLD_COMBO, 20, 26, 24, OPT_ORGANIZE_HOME, OPT_RESET_HOME, 25, 5};
static const int opt_cat_audio_ids[] = {OPT_MINIMIZE, 27, OPT_GAME_DUCK, OPT_GAME_MIX, OPT_GAME_GENRE, OPT_CROSSFADE, OPT_GAPLESS, OPT_LOUDNESS, OPT_AB_LOOP, OPT_AUTO_LRC, OPT_LYRIC_OFFSET, OPT_STATS, 15, OPT_SLEEP_FADE, OPT_SLEEP_EOT, 80, 81, OPT_YOUTUBE};
static const int opt_cat_system_ids[] = {OPT_WEB_REMOTE, OPT_PEER_R36S, OPT_BACKUP_NOW, OPT_BATTERY_PROFILE, OPT_AUTO_ECO, 84, 83, 82, 22, 18, 6, 19, 8};

static const int opt_weather_ids[] = {30, 31, 32, 11, 33, -99};
#define OPT_WEATHER_COUNT 6

static const int opt_update_ids[] = {40, 41, -99};
#define OPT_UPDATE_COUNT 3

static const int opt_screensaver_ids[] = {70, 71, 72, 73, 74, -99};
#define OPT_SCREENSAVER_COUNT 6

/* Video player contextual options ONLY */
static const int opt_video_ids[] = {0, 1, 2, 3, 81, 88, 4, 14, 15, -98};
#define OPT_VIDEO_COUNT ((int)(sizeof(opt_video_ids) / sizeof(opt_video_ids[0])))

/* Music player contextual options ONLY */
static const int opt_music_ids[] = {12, 89, 16, 7, 13, 85, 86, 87, OPT_CROSSFADE, OPT_GAPLESS, OPT_LOUDNESS, OPT_AB_LOOP, OPT_AUTO_LRC, OPT_LYRIC_OFFSET, OPT_STATS, 81, 4, 14, 0, 25, 15, OPT_SLEEP_FADE, OPT_SLEEP_EOT, -98};
#define OPT_MUSIC_COUNT ((int)(sizeof(opt_music_ids) / sizeof(opt_music_ids[0])))

/* TV / IPTV contextual options ONLY (Seção +18 & PIN live strictly here) */
static const int opt_iptv_ids[] = {50, 51, 52, 53, 54, 28, 29, 6, -98};
#define OPT_IPTV_COUNT ((int)(sizeof(opt_iptv_ids) / sizeof(opt_iptv_ids[0])))

/* Radio contextual options ONLY */
static const int opt_radio_ids[] = {60, 61, 62, 87, 81, 25, 15, 6, -98};
#define OPT_RADIO_COUNT ((int)(sizeof(opt_radio_ids) / sizeof(opt_radio_ids[0])))

typedef struct {
  const char *btn;
  const char *action;
} CommandRow;

static const CommandRow opt_commands[] = {
    {"DIR", "Navegar menus, listas e avançar/voltar 10s"},
    {"B", "Confirmar, abrir item ou pausar/retomar"},
    {"A", "Voltar à tela anterior ou fechar menu"},
    {"X", "Clima (Início), trocar abas ou ocultar OSD"},
    {"Y", "Atualizar listas, trocar cidade ou opções"},
    {"L1 / R1", "Pesquisar (TV/Séries/Vídeos) ou trocar faixa"},
    {"START", "Pausar / retomar reprodução rapidamente"},
    {"SELECT", "Abrir opções da tela atual e atualizações"},
};
#define OPT_COMMANDS_COUNT ((int)(sizeof(opt_commands) / sizeof(opt_commands[0])))

static void draw_tutorial(void) {
  backdrop();
  draw_header("COMANDOS");
  label(tutorial_from_options ? "Comandos do R36S" : "Bem-vindo! Conheça os Comandos",
        24, 42, 23, textc, 592);
  label(tutorial_from_options
            ? "Guia rápido dos botões • Pressione B ou A para voltar"
            : "Tutorial inicial • Você pode rever em Opções › Rever comandos",
        24, 72, 13, muted, 592);

  for (int i = 0; i < OPT_COMMANDS_COUNT; i++) {
    int y = 98 + i * 38;
    panel_card(20, y, 600, 34, 10);
    rounded(30, y + 5, 96, 24, 8, alpha(accent, 40));
    centered(ab_hint(opt_commands[i].btn), 30, y + 10, 96, 12, accent);
    label(opt_commands[i].action, 138, y + 9, 14, textc, 470);
  }

  rounded(20, 416, 600, 48, 12, accent);
  centered(tutorial_from_options
               ? "B ou A  •  Voltar às Opções"
               : ab_hint("B  •  Entendi, começar a usar o K PLAYER"),
           20, 430, 600, 16, bg);
  const FooterHint hints[] = {{"B", "Voltar"}, {"A", "Voltar"}};
  footer_hints(hints, 2);
}

static void opt_enter_section(int sec);

static void tutorial_key(SDL_Keycode k) {
  if (k == SDLK_RETURN || k == SDLK_BACKSPACE || k == SDLK_SPACE || k == SDLK_m) {
    if (tutorial_from_options) {
      tutorial_from_options = false;
      mode = 2;
      opt_enter_section(OPT_SEC_ROOT);
    } else {
      tutorial_done = true;
      save_settings();
      mode = strcmp(seen_version, KPLAYER_VERSION) != 0 ? 14 : 3;
    }
    menu_dirty = true;
  }
}

/* One-time Post-Update Changelog Screen (mode 14) — shown once per new version. */
static char changelog_items[6][160];
static int changelog_count = 0;
static bool changelog_loaded = false;

static void changelog_ensure_loaded(void) {
  if (changelog_loaded) return;
  changelog_loaded = true;
  changelog_count = 0;
  FILE *f = fopen("changelog.txt", "r");
  if (f) {
    char line[256];
    while (changelog_count < 6 && fgets(line, sizeof(line), f)) {
      size_t len = strlen(line);
      while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' '))
        line[--len] = 0;
      char *p = line;
      while (*p == ' ' || *p == '\t' || *p == '-') p++;
      if (*p)
        snprintf(changelog_items[changelog_count++], sizeof(changelog_items[0]), "%.159s", p);
    }
    fclose(f);
  }
  if (changelog_count == 0) {
    static const char *const builtin[] = {
        "Podcasts via RSS, com busca por nome, reprodução por streaming e episódios baixados para ouvir sem Wi-Fi.",
        "Busca opcional de letras sincronizadas no LRCLIB para faixas MP3 e FLAC, com gravação do .lrc ao lado da música.",
        "Crossfade de até três segundos na fila de músicas quando a saída de áudio permite dois players, e nivelamento por tags ReplayGain.",
        "Gravação de trechos de rádios com fluxo de áudio HTTP direto em musicas/Gravacoes.",
    };
    int n = (int)(sizeof(builtin) / sizeof(builtin[0]));
    for (int i = 0; i < n && changelog_count < 6; i++)
      snprintf(changelog_items[changelog_count++], sizeof(changelog_items[0]), "%.159s", builtin[i]);
  }
}

static int changelog_scroll = 0;

static void draw_changelog(void) {
  changelog_ensure_loaded();
  backdrop();
  draw_header("NOVIDADES");
  char heading[96];
  snprintf(heading, sizeof(heading), "Novidades da versão v%s", KPLAYER_VERSION);
  label(heading, 24, 42, 24, textc, 592);
  label("O que mudou nesta atualização • exibido apenas uma vez", 24, 71, 13, muted, 592);

  /* Single unified frame for the entire changelog (v2.1.3) */
  const int bx = 20, by = 94, bw = 600, bh = 312;
  panel_card(bx, by, bw, bh, 14);

  int count = changelog_count;
  int max_visible = 5;
  int max_scroll = count > max_visible ? count - max_visible : 0;
  if (changelog_scroll < 0) changelog_scroll = 0;
  if (changelog_scroll > max_scroll) changelog_scroll = max_scroll;

  int visible = count - changelog_scroll;
  if (visible > max_visible) visible = max_visible;
  int row_h = visible <= 4 ? 72 : 58;
  int y = by + 10;

  for (int i = 0; i < visible; i++) {
    int idx = changelog_scroll + i;
    if (i > 0)
      rect(bx + 18, y - 3, bw - 36, 1, hairline());
    fill_circle(bx + 24, y + 18, 4, accent);
    wrapped(changelog_items[idx], bx + 40, y + 8, bw - 62, 13, 17, 3, textc);
    y += row_h;
  }

  if (max_scroll > 0) {
    char pg[48];
    snprintf(pg, sizeof(pg), "D-Pad rolar (%d/%d)", changelog_scroll + 1, max_scroll + 1);
    int pw = (int)measure(pg, 11);
    label(pg, bx + bw - pw - 14, by + bh - 18, 11, muted, 160);
  }

  rounded(20, 418, 600, 46, 12, accent);
  centered(ab_hint("B  •  Continuar para o K PLAYER"), 20, 431, 600, 16, bg);
  const FooterHint hints[] = {{"DIR", "Rolar"}, {"B", "Continuar"}, {"A", "Fechar"}};
  footer_hints(hints, 3);
}

static void changelog_key(SDL_Keycode k) {
  int max_scroll = changelog_count > 5 ? changelog_count - 5 : 0;
  if (k == SDLK_UP && changelog_scroll > 0) {
    changelog_scroll--;
    return;
  }
  if (k == SDLK_DOWN && changelog_scroll < max_scroll) {
    changelog_scroll++;
    return;
  }
  if (k == SDLK_RETURN || k == SDLK_BACKSPACE || k == SDLK_SPACE || k == SDLK_m) {
    snprintf(seen_version, sizeof(seen_version), "%s", KPLAYER_VERSION);
    save_settings();
    changelog_scroll = 0;
    mode = 3;
    menu_dirty = true;
  }
}

static int opt_current_list(const int **out_ids) {
  switch (opt_section) {
  case OPT_SEC_WEATHER:
    *out_ids = opt_weather_ids;
    return OPT_WEATHER_COUNT;
  case OPT_SEC_UPDATE:
    *out_ids = opt_update_ids;
    return OPT_UPDATE_COUNT;
  case OPT_SEC_VIDEO:
    *out_ids = opt_video_ids;
    return OPT_VIDEO_COUNT;
  case OPT_SEC_MUSIC:
    *out_ids = opt_music_ids;
    return OPT_MUSIC_COUNT;
  case OPT_SEC_IPTV:
    *out_ids = opt_iptv_ids;
    return OPT_IPTV_COUNT;
  case OPT_SEC_RADIO:
    *out_ids = opt_radio_ids;
    return OPT_RADIO_COUNT;
  case OPT_SEC_SCREENSAVER:
    *out_ids = opt_screensaver_ids;
    return OPT_SCREENSAVER_COUNT;
  case OPT_SEC_THEME:
  default:
    if (opt_section == OPT_SEC_ROOT) {
      if (opt_root_cat == OPT_CAT_CONTROLS) {
        *out_ids = opt_cat_controls_ids;
        return (int)(sizeof(opt_cat_controls_ids) / sizeof(opt_cat_controls_ids[0]));
      }
      if (opt_root_cat == OPT_CAT_AUDIO) {
        *out_ids = opt_cat_audio_ids;
        return (int)(sizeof(opt_cat_audio_ids) / sizeof(opt_cat_audio_ids[0]));
      }
      if (opt_root_cat == OPT_CAT_SYSTEM) {
        *out_ids = opt_cat_system_ids;
        return (int)(sizeof(opt_cat_system_ids) / sizeof(opt_cat_system_ids[0]));
      }
    }
    *out_ids = opt_root_ids;
    return OPT_ROOT_COUNT;
  }
}

static void opt_sync_option_id(void) {
  const int *ids = NULL;
  int cnt = opt_current_list(&ids);
  if (cnt <= 0) return;
  if (opt_cursor < 0) opt_cursor = 0;
  if (opt_cursor >= cnt) opt_cursor = cnt - 1;
  option = ids[opt_cursor];
}

static void opt_enter_section(int sec) {
  if (sec == OPT_SEC_THEME) sec = OPT_SEC_ROOT;
  if (opt_section == OPT_SEC_UPDATE && sec != OPT_SEC_UPDATE)
    updater_disarm_reinstall();
  opt_section = sec;
  if (sec == OPT_SEC_ROOT) opt_root_cat = OPT_CAT_ALL;
  opt_cursor = 0;
  opt_scroll = 0;
  opt_sync_option_id();
}

static const char *opt_label_for(int id) {
  if (id >= 1000 && id < 1000 + THEME_COUNT)
    return theme_group_name(id - 1000);
  switch (id) {
  case 0: return tr("Velocidade");
  case 1: return tr("Formato da imagem");
  case 2: return tr("Faixa de áudio");
  case 3: return tr("Legendas");
  case 4: return tr("Modo de repetição");
  case 5: return tr("Idioma");
  case 6: return tr("Termos de uso");
  case 7: return tr("Favoritar faixa");
  case 8: return tr("Sair");
  case 9: return tr("Tema");
  case 11: return tr("Localização na barra");
  case 12: return tr("Aleatório");
  case 13: return tr("Minhas favoritas");
  case 14: return tr("Retomar mídia");
  case 15: return tr("Timer de sono");
  case 16: return tr("Equalizador");
  case 18: return tr("Adaptação de tela");
  case 19: return tr("Verificar atualizações");
  case 20: return tr("Rever comandos");
  case 22: return tr("Clima e Localização");
  case 24: return tr("Layout da tela inicial");
  case OPT_ORGANIZE_HOME: return tr("Organizar blocos da tela inicial");
  case OPT_RESET_HOME: return tr("Restaurar ordem dos blocos");
  case 25: return tr("Protetor de tela");
  case OPT_SWAP_AB: return tr("Trocar A e B");
  case OPT_MINIMIZE: return tr("Minimizar (manter música)");
  case OPT_CROSSFADE: return tr("Crossfade entre faixas");
  case OPT_GAPLESS: return tr("Reprodução contínua (Gapless)");
  case OPT_LOUDNESS: return tr("Volume normalizado (ReplayGain)");
  case OPT_AB_LOOP: return tr("Loop A-B / Marcador");
  case OPT_SLEEP_FADE: return tr("Sono: Fade-out suave (30s)");
  case OPT_SLEEP_EOT: return tr("Sono: Parar no fim da faixa");
  case OPT_STATS: return tr("Retrospectiva K Player");
  case OPT_GAME_DUCK: return tr("Mixer Jogo + Música (reduzir)");
  case OPT_GAME_MIX: return tr("Volume da música no jogo");
  case OPT_GAME_GENRE: return tr("Playlist por jogo / gênero");
  case OPT_HOLD_LOCK: return tr("Modo Bolso / Trava de Botões");
  case OPT_HOLD_COMBO: return tr("Combo para destravar");
  case OPT_BATTERY_PROFILE: return tr("Perfil de economia de bateria");
  case OPT_AUTO_ECO: return tr("Economia automática (<20%)");
  case OPT_LYRIC_OFFSET: return tr("Ajuste de tempo da letra (.lrc)");
  case OPT_AUTO_LRC: return tr("Sincronizar letras (.lrc) auto");
  case OPT_WEB_REMOTE: return tr("Controle remoto pelo celular");
  case OPT_PEER_R36S: return tr("Transferir entre R36S (LAN)");
  case OPT_BACKUP_NOW: return tr("Salvar backup agora");
  case 26: return tr("Sons das teclas");
  case 27: return tr("Mini-Player no Sistema Inteiro");
  case 28: return tr("Seção +18");
  case 29: return tr("PIN da Seção +18 (4 direções)");
  case 30: return tr("Abrir aplicativo de Clima");
  case 31: return tr("Usar localização do meu IP");
  case 32: return tr("Pesquisar cidade manualmente");
  case 33: return tr("Limpar localização salva");
  case 40: return tr("Verificar nova versão agora");
  case 41: {
    pthread_mutex_lock(&kp_upd_mutex);
    bool avail = kp_upd_available;
    bool armed = kp_upd_reinstall_armed;
    pthread_mutex_unlock(&kp_upd_mutex);
    if (avail) return tr("Baixar e atualizar (sem perder dados)");
    if (armed) return tr("CONFIRMAR: Reinstalar mesma versão agora");
    return tr("Reinstalar mesma versão (com aviso)");
  }
  case 50: return tr("Pesquisar canais / séries / filmes");
  case 51: return tr("Limpar pesquisa IPTV");
  case 52: return tr("Alternar aba IPTV");
  case 53: return tr("Atualizar listas e EPG");
  case 54: return tr("Adicionar URL M3U (Usuário)");
  case 60: return tr("Favoritar estação atual");
  case 61: return tr("Categoria de rádio");
  case 62: return tr("Atualizar estações");
  case 70: return tr("Tempo para ativar");
  case 71: return tr("Visualizador (WMP)");
  case 72: return tr("Relógio, data e clima");
  case 73: return tr("Letras sobre visualizador");
  case 74: return tr("Iniciar protetor agora");
  case 80: return tr("Ação do timer de sono");
  case 81: return tr("Brilho da tela");
  case 82: return tr("Backup e restauração (.zip)");
  case 83: return tr("Diagnóstico do sistema");
  case OPT_YOUTUBE: return "YouTube";
  case 84: return tr("Transferir via Wi-Fi");
  case 85: return tr("Salvar fila como playlist (.m3u)");
  case 86: return tr("Carregar playlist salva (.m3u)");
  case 87: return tr("Apagar tela (modo bolso)");
  case 88: return tr("Travar controles do vídeo");
  case 89: return tr("Buscar letra e capa via Wi-Fi");
  case -98: return tr("Configurações gerais ›");
  case -99: return tr("← Voltar às Opções");
  default: return "";
  }
}

static void opt_value_for(int id, char *value, size_t cap) {
  value[0] = 0;
  if (id >= 1000 && id < 1000 + THEME_COUNT) {
    int tidx = id - 1000;
    if (tidx == 0)
      snprintf(value, cap, "‹ %s ›", tr(themes[classic_color].name));
    else if (tidx == theme_index)
      snprintf(value, cap, "%s", "Ativo");
    return;
  }
  switch (id) {
  case 0:
    snprintf(value, cap, "%.2fx", rate);
    break;
  case 1:
    snprintf(value, cap, "%s",
             fit == 0   ? tr("Proporção original")
             : fit == 1 ? tr("Preencher (corte)")
                        : tr("Esticar"));
    break;
  case 2:
  case 3:
    if (options_from_video && !preview_mode)
      track_label(id == 3, value, cap);
    else
      snprintf(value, cap, "%s", tr("Abra uma mídia"));
    break;
  case 4:
    snprintf(value, cap, "%s",
             repeat_mode == 1   ? tr("Repetir faixa")
             : repeat_mode == 2 ? tr("Repetir fila")
                                : tr("Desativada"));
    break;
  case 5:
    snprintf(value, cap, "%s", language_names[language]);
    break;
  case 6:
    snprintf(value, cap, "%s", tr("Abrir"));
    break;
  case 7:
    snprintf(value, cap, "%s",
             active && playing_audio
                 ? (is_favorite() ? tr("Ativada") : tr("Desativada"))
                 : tr("Abra uma mídia"));
    break;
  case 8:
    value[0] = 0; /* Only "Sair", nothing extra */
    break;
  case 9:
    snprintf(value, cap, "%s ›", theme_group_name(theme_index));
    break;
  case 11:
    snprintf(value, cap, "%s", tr(network_location_enabled ? "Ativada" : "Desativada"));
    break;
  case 12:
    snprintf(value, cap, "%s", tr(shuffle_enabled ? "Ativada" : "Desativada"));
    break;
  case 15: {
    const int minutes[] = {0, 15, 30, 45, 60, 90, 120};
    if (sleep_choice > 0 && sleep_choice < 7) snprintf(value, cap, "%d min", minutes[sleep_choice]);
    else snprintf(value, cap, "%s", tr("Desativada"));
    break;
  }
  case 16:
    if (eq_choice && eq_name_fn) {
      const char *name = eq_name_fn((unsigned)eq_choice - 1);
      snprintf(value, cap, "%s", name ? name : "-");
    } else snprintf(value, cap, "%s", tr("Desativada"));
    break;
  case 18:
    if (display_mode == 0)
      snprintf(value, cap, "Auto (%dx%d)", dev_w, dev_h);
    else if (display_mode == 1)
      snprintf(value, cap, "%s", tr("Preencher tela"));
    else
      snprintf(value, cap, "%s", tr("Clássico 4:3"));
    break;
  case 19: {
    char lat[32] = "";
    if (updater_managed_by_system())
      snprintf(value, cap, "%s", tr("Atualizado pelo sistema"));
    else if (updater_is_available(lat, sizeof(lat)))
      snprintf(value, cap, "v%.31s disponível", lat);
    else
      snprintf(value, cap, "v%s", KPLAYER_VERSION);
    break;
  }
  case 20:
    snprintf(value, cap, "%d comandos ›", OPT_COMMANDS_COUNT);
    break;
  case 22: {
    pthread_mutex_lock(&weather_mutex);
    int wm = weather_mode;
    char cname[64];
    snprintf(cname, sizeof(cname), "%.63s", weather_saved_city.name);
    pthread_mutex_unlock(&weather_mutex);
    if (wm == WEATHER_MODE_IP) snprintf(value, cap, "IP: %.48s", cname[0] ? cname : "Auto");
    else if (wm == WEATHER_MODE_MANUAL && cname[0]) snprintf(value, cap, "%.56s", cname);
    else snprintf(value, cap, "Configurar ›");
    break;
  }
  case 24:
    snprintf(value, cap, "%s", home_layout_inverted ? "Invertido (Clima topo)" : "Clima grande embaixo");
    break;
  case OPT_ORGANIZE_HOME:
    snprintf(value, cap, "%s", tr("Mover blocos ›"));
    break;
  case OPT_RESET_HOME:
    snprintf(value, cap, "%s", tr("Padrão"));
    break;
  case 25:
    snprintf(value, cap, "%s ›", ss_timeout_labels[ss_timeout_idx % SS_TIMEOUT_COUNT]);
    break;
  case OPT_SWAP_AB:
    snprintf(value, cap, "%s", tr(swap_ab ? "A confirma • B volta" : "B confirma • A volta"));
    break;
  case OPT_MINIMIZE:
    snprintf(value, cap, "%s", tr("Segundo plano"));
    break;
  case OPT_CROSSFADE:
    if (audio_crossfade_sec > 0) snprintf(value, cap, "%ds", audio_crossfade_sec);
    else snprintf(value, cap, "%s", tr("Desativado"));
    break;
  case OPT_GAPLESS:
    snprintf(value, cap, "%s", tr(audio_gapless ? "Ativada" : "Desativada"));
    break;
  case OPT_LOUDNESS:
    snprintf(value, cap, "%s", tr(audio_loudness_norm ? "Ativado" : "Desativado"));
    break;
  case OPT_AB_LOOP:
    if (audio_ab_a >= 0 && audio_ab_b > audio_ab_a)
      snprintf(value, cap, "%llds → %llds", audio_ab_a / 1000, audio_ab_b / 1000);
    else if (audio_ab_a >= 0)
      snprintf(value, cap, "A: %llds (falta B)", audio_ab_a / 1000);
    else
      snprintf(value, cap, "%s", tr("Marcar A"));
    break;
  case OPT_SLEEP_FADE:
    snprintf(value, cap, "%s", tr(sleep_fade_out ? "Ativo" : "Desativado"));
    break;
  case OPT_SLEEP_EOT:
    snprintf(value, cap, "%s", tr(sleep_end_of_track ? "Ativo" : "Desativado"));
    break;
  case OPT_STATS: {
    unsigned long mins = (unsigned long)(audio_stats_sec / 60ULL);
    snprintf(value, cap, "%lu min · %lux", mins, audio_stats_plays);
    break;
  }
  case OPT_GAME_DUCK:
    snprintf(value, cap, "%s", tr(game_duck_enabled ? "Ativo" : "100% música"));
    break;
  case OPT_GAME_MIX:
    snprintf(value, cap, "%d%%", game_mix_pct);
    break;
  case OPT_GAME_GENRE: {
    static const char *const g_names[] = {"RPG / Lo-Fi", "Corrida / Synth", "Ação / Rock", "Luta / Hip-Hop"};
    snprintf(value, cap, "%s", g_names[game_genre_idx % 4]);
    break;
  }
  case OPT_HOLD_LOCK:
    snprintf(value, cap, "%s", tr(hold_locked ? "Travado" : "Destravado"));
    break;
  case OPT_HOLD_COMBO:
    snprintf(value, cap, "%s", hold_combo_mode ? "FN+SELECT" : "L2+R2");
    break;
  case OPT_BATTERY_PROFILE: {
    static const char *const b_names[] = {"Desempenho", "Equilibrado", "Economia"};
    snprintf(value, cap, "%s", tr(b_names[battery_profile % 3]));
    break;
  }
  case OPT_AUTO_ECO:
    snprintf(value, cap, "%s", tr(auto_eco_below20 ? "Ativada" : "Desativada"));
    break;
  case OPT_LYRIC_OFFSET:
    if (lyric_offset_ms == 0) snprintf(value, cap, "0.0s");
    else snprintf(value, cap, "%+.1fs", lyric_offset_ms / 1000.0);
    break;
  case OPT_AUTO_LRC:
    snprintf(value, cap, "%s", tr(auto_fetch_lrc ? "Ativada" : "Desativada"));
    break;
  case OPT_WEB_REMOTE:
    snprintf(value, cap, "%s", tr(web_remote_enabled ? "Wi-Fi :8088/remote" : "Desativado"));
    break;
  case OPT_PEER_R36S: {
    static const char *const pm[] = {"Desativado", "Enviando", "Recebendo"};
    snprintf(value, cap, "%s", tr(pm[r36s_peer_mode % 3]));
    break;
  }
  case OPT_BACKUP_NOW:
    snprintf(value, cap, "%s", "kplayer-backup.cfg");
    break;
  case 26:
    snprintf(value, cap, "%s", tr(ui_sfx_enabled ? "Ativada" : "Desativada"));
    break;
  case 27:
    snprintf(value, cap, "%s",
             tr(is_archr_system ? "Indisponível no Arch R" :
                system_miniplayer_installed ? "Injetado (R36S)" : "Desativado"));
    break;
  case 28:
    snprintf(value, cap, "%s",
             adult_section_unlocked ? "Desbloqueado" : "Bloqueado");
    break;
  case 29:
    snprintf(value, cap, "%s",
             adult_pin_enabled ? ab_hint("Ativo (B alterar)") : ab_hint("Desativado (B ativar)"));
    break;
  case 80:
    snprintf(value, cap, "%s",
             sleep_action == 1 ? "Desligar console" : "Pausar reprodução");
    break;
  case 81:
    snprintf(value, cap, "%d%%", kp_hw_brightness_pct);
    break;
  case 82:
    snprintf(value, cap, "Abrir ›");
    break;
  case 83:
    snprintf(value, cap, "Hardware & Som ›");
    break;
  case OPT_YOUTUBE:
    snprintf(value, cap, "Música e vídeo ›");
    break;
  case 84:
    snprintf(value, cap, "QR + PIN ›");
    break;
  case 85:
    snprintf(value, cap, "%d faixas", queue_count);
    break;
  case 86:
    snprintf(value, cap, "Abrir ›");
    break;
  case 87:
    snprintf(value, cap, "Economizar bateria");
    break;
  case 88:
    snprintf(value, cap, "%s", video_locked ? "Travados" : "Destravados");
    break;
  case 30:
    snprintf(value, cap, "Open-Meteo ›");
    break;
  case 31:
    snprintf(value, cap, weather_mode == WEATHER_MODE_IP ? "Ativo" : "Detectar");
    break;
  case 32:
    snprintf(value, cap, "Buscar ›");
    break;
  case 33:
    snprintf(value, cap, weather_mode == WEATHER_MODE_UNSET ? "Sem local" : "Remover");
    break;
  case 40:
    snprintf(value, cap, "GitHub updates/");
    break;
  case 41: {
    char lat[32] = "";
    if (updater_is_available(lat, sizeof(lat)))
      snprintf(value, cap, "Instalar v%.31s", lat);
    else
      snprintf(value, cap, "Preserva dados");
    break;
  }
  case 50:
    if (iptv_search_query[0]) snprintf(value, cap, "Filtro: %.40s", iptv_search_query);
    else snprintf(value, cap, "Teclado ›");
    break;
  case 51:
    snprintf(value, cap, iptv_search_query[0] ? "Limpar filtro" : "Sem filtro");
    break;
  case 52:
    snprintf(value, cap, "%s",
             iptv_source == 0 ? "Canais"
             : iptv_source == 1 ? "Filmes"
             : iptv_source == 2 ? "Séries"
                                : "Usuário");
    break;
  case 53:
    snprintf(value, cap, "Atualizar");
    break;
  case 54:
    snprintf(value, cap, "Inserir link ›");
    break;
  case 60:
    snprintf(value, cap, radio_count > 0 ? "Alternar" : "Sem estação");
    break;
  case 61:
    snprintf(value, cap, "%s", tr(radio_filter_names[radio_filter % 7]));
    break;
  case 62:
    snprintf(value, cap, "Recarregar");
    break;
  case 70:
    snprintf(value, cap, "%s", ss_timeout_labels[ss_timeout_idx % SS_TIMEOUT_COUNT]);
    break;
  case 71:
    snprintf(value, cap, "%s", ss_viz_labels[ss_viz_style % SS_VIZ_COUNT]);
    break;
  case 72:
    snprintf(value, cap, "%s", tr(ss_show_clock ? "Ativada" : "Desativada"));
    break;
  case 73:
    snprintf(value, cap, "%s", tr(ss_show_lyrics ? "Ativada" : "Desativada"));
    break;
  case 74:
    snprintf(value, cap, "Testar ›");
    break;
  case -98:
    snprintf(value, cap, "Clima, Update, Idioma");
    break;
  case -99:
    value[0] = 0;
    break;
  default:
    snprintf(value, cap, "%s", tr("Abrir"));
  }
}

static void draw_options(void) {
  if (!kp_options_has_underlay) backdrop();

  /* Dark translucent scrim so the active player remains visible around the popup */
  rounded(0, 0, W, H, 0, (SDL_Color){0, 0, 0, 168});

  const bool is_update = (opt_section == OPT_SEC_UPDATE);
  const bool is_root = (opt_section == OPT_SEC_ROOT);
  const int px = is_update ? 44 : 64;
  const int py = is_update ? 28 : 42;
  const int pw = is_update ? 552 : 512;
  const int ph = is_update ? 424 : 396;

  /* Floating compact popup card */
  rounded(px + 4, py + 6, pw, ph, 16, (SDL_Color){0, 0, 0, 120});
  rounded_gradient(px, py, pw, ph, 15, alpha(panel, 248), alpha(bg, 250));
  rounded_outline(px, py, pw, ph, 15, alpha(accent, 95));

  const char *sec_title = tr("Opções");
  const char *sec_sub = tr("Categorias com L1/R1 • B confirmar • A voltar");
  if (opt_section == OPT_SEC_WEATHER) {
    sec_title = tr("Clima e Localização");
    sec_sub = tr("Open-Meteo • IP automático ou cidade manual");
  } else if (opt_section == OPT_SEC_UPDATE) {
    sec_title = tr("Verificar atualizações");
    sec_sub = tr("Auto-update seguro sem perda de dados");
  } else if (opt_section == OPT_SEC_VIDEO) {
    sec_title = tr("Opções do Vídeo");
    sec_sub = tr("Controles da reprodução de vídeo");
  } else if (opt_section == OPT_SEC_MUSIC) {
    sec_title = tr("Opções de Música");
    sec_sub = tr("Aleatório, equalizador, favoritas e sono");
  } else if (opt_section == OPT_SEC_IPTV) {
    sec_title = tr("Opções de TV / IPTV");
    sec_sub = tr("Pesquisa, abas, atualização e links M3U");
  } else if (opt_section == OPT_SEC_RADIO) {
    sec_title = tr("Opções de Rádio");
    sec_sub = tr("Favoritas, categorias, protetor e sono");
  } else if (opt_section == OPT_SEC_SCREENSAVER) {
    sec_title = tr("Protetor de Tela");
    sec_sub = tr("Visualizadores WMP, relógio e letras (.LRC)");
  } else if (opt_section == OPT_SEC_THEME) {
    sec_title = tr("Tema");
    sec_sub = ab_hint(tr("← → Cor • B aplicar • A voltar"));
  }

  label(sec_title, px + 18, py + 12, 19, textc, pw - 130);
  label("v" KPLAYER_VERSION, px + pw - 96, py + 16, 11, accent, 50);
  rounded(px + pw - 42, py + 12, 26, 22, 6, alpha(track_color(), 220));
  centered("×", px + pw - 42, py + 11, 26, 16, muted);
  label(sec_sub, px + 18, py + 36, 11, muted, pw - 36);

  int list_top = py + 58;
  int row_h = 34;
  int row_step = 39;
  int visible_rows = 7;

  if (is_root) {
    static const char *const cat_names[OPT_CAT_COUNT] = {"Todas", "Comandos", "Áudio", "Sistema"};
    int ty = py + 56;
    media_ui_button_pill("L1", px + 14, ty + 3, 24);
    media_ui_button_pill("R1", px + pw - 38, ty + 3, 24);
    int tx = px + 44;
    int gap = 6;
    int tw = (pw - 88 - gap * (OPT_CAT_COUNT - 1)) / OPT_CAT_COUNT;
    for (int i = 0; i < OPT_CAT_COUNT; i++) {
      bool act = (i == opt_root_cat);
      rounded(tx + i * (tw + gap), ty, tw, 24, 7,
              act ? alpha(accent, 52) : alpha(track_color(), 185));
      rounded_outline(tx + i * (tw + gap), ty, tw, 24, 7,
                      act ? alpha(accent, 210) : hairline());
      centered(tr(cat_names[i]), tx + i * (tw + gap), ty + 5, tw, 11,
               act ? accent : muted);
    }
    list_top = py + 88;
    visible_rows = 7;
  }

  if (is_update) {
    pthread_mutex_lock(&kp_upd_mutex);
    bool avail = kp_upd_available;
    bool checking = kp_upd_checking;
    bool applying = kp_upd_applying;
    bool armed = kp_upd_reinstall_armed;
    int prog = kp_upd_progress;
    char cur[32], lat[32], nxt[32], src[32], msg[192], repo[128];
    char stage[96], detail[128];
    int ncnt = kp_upd_note_count;
    if (ncnt < 0) ncnt = 0;
    if (ncnt > 4) ncnt = 4;
    char notes[4][160];
    snprintf(cur, sizeof(cur), "%.31s", kp_upd_current);
    snprintf(lat, sizeof(lat), "%.31s", kp_upd_latest);
    snprintf(nxt, sizeof(nxt), "%.31s", kp_upd_next);
    snprintf(src, sizeof(src), "%.31s", kp_upd_source);
    snprintf(msg, sizeof(msg), "%.191s", kp_upd_message);
    snprintf(repo, sizeof(repo), "%.127s", kp_upd_repo);
    snprintf(stage, sizeof(stage), "%.95s", kp_upd_stage);
    snprintf(detail, sizeof(detail), "%.127s", kp_upd_detail);
    for (int i = 0; i < ncnt; i++)
      snprintf(notes[i], sizeof(notes[i]), "%.159s", kp_upd_notes[i]);
    pthread_mutex_unlock(&kp_upd_mutex);

    int ux = px + 16, uy = py + 56, uw = pw - 32;
    panel_card(ux, uy, uw, 182, 11);
    char hdr[128];
    if (avail) snprintf(hdr, sizeof(hdr), "Nova versão disponível: v%.31s", lat);
    else snprintf(hdr, sizeof(hdr), "Versão instalada: v%.31s (atualizada)", cur);
    label(hdr, ux + 14, uy + 8, 14, avail ? accent : textc, uw - 125);
    label(!strcmp(src, "github") || !strcmp(src, "github-release") ? "GitHub Online" : "Canal Local",
          ux + uw - 106, uy + 10, 10, avail ? accent : muted, 94);

    if (repo[0]) {
      char rline[192];
      snprintf(rline, sizeof(rline), "Repo: %.127s", repo);
      label(rline, ux + 14, uy + 28, 10, muted, uw - 28);
    } else {
      label("Repo: configurado na build do GitHub (update-repo.txt)",
            ux + 14, uy + 28, 10, muted, uw - 28);
    }

    int bx = ux + 14, by = uy + 48, bw = uw - 28, bh = 14;
    if (prog < 0) prog = 0;
    if (prog > 100) prog = 100;
    const char *bar_stage = stage[0]
                                ? stage
                                : (applying ? "Atualizando KPlayer..."
                                   : checking ? "Verificando atualizações..."
                                   : avail ? "Atualização pronta para baixar"
                                           : "Mesma versão instalada");
    char pct_txt[16];
    snprintf(pct_txt, sizeof(pct_txt), "%d%%", prog);
    label(bar_stage, bx, by, 11, (checking || applying || avail || armed) ? accent : textc, bw - 50);
    label(pct_txt, bx + bw - 44, by, 11, (checking || applying || prog == 100) ? accent : muted, 44);

    int ty = by + 17;
    rounded(bx, ty, bw, bh, 7, track_color());
    int fill_w = (bw * prog) / 100;
    if ((checking || applying) && fill_w < 22) fill_w = 22;
    if (fill_w > bw) fill_w = bw;
    if (fill_w > 0) {
      rounded(bx, ty, fill_w, bh, 7, accent);
      if (checking || applying) {
        uint32_t tk = SDL_GetTicks();
        int sw = 44;
        int sx = bx + (int)((tk / 8u) % (uint32_t)(fill_w + sw)) - sw;
        int clip_x = sx < bx ? bx : sx;
        int clip_r = (sx + sw) > (bx + fill_w) ? (bx + fill_w) : (sx + sw);
        if (clip_r > clip_x + 4)
          rounded(clip_x, ty + 2, clip_r - clip_x, bh - 4, 5, alpha(textc, 95));
      }
    }
    const char *bar_detail = detail[0] ? detail : (msg[0] ? msg : "Preserva favoritos, histórico, listas e ajustes.");
    label(bar_detail, bx, ty + 19, 10, (checking || applying) ? textc : muted, bw);

    if (!avail && !checking && !applying) {
      SDL_Color warn_c = {245, 190, 66, 255};
      rounded_gradient(bx, uy + 106, bw, 44, 8, alpha(warn_c, armed ? 68 : 34), alpha(warn_c, armed ? 36 : 16));
      rounded_outline(bx, uy + 106, bw, 44, 8, alpha(warn_c, armed ? 220 : 135));
      if (armed) {
        char w1[160];
        snprintf(w1, sizeof(w1), "AVISO: Mesma versão (v%.31s)! Pressione %s para confirmar.", cur, ab_hint("B"));
        label(w1, bx + 10, uy + 112, 10, warn_c, bw - 20);
        label("Favoritos, histórico, listas e ajustes serão preservados.",
              bx + 10, uy + 129, 10, textc, bw - 20);
      } else {
        char w1[160];
        snprintf(w1, sizeof(w1), "Você já está na v%.31s (monitorando v%.31s+).", cur, nxt);
        label(w1, bx + 10, uy + 112, 10, warn_c, bw - 20);
        label("Atualizar novamente reinstala esta versão mantendo dados.",
              bx + 10, uy + 129, 10, muted, bw - 20);
      }
    } else {
      for (int i = 0; i < ncnt && i < 2; i++) {
        char nb[176];
        snprintf(nb, sizeof(nb), "• %.159s", notes[i]);
        label(nb, bx, uy + 108 + i * 17, 10, muted, bw);
      }
    }
    label("Preservados: favoritos, histórico, listas, clima, bg-state e ajustes.",
          bx, uy + 158, 9, dim, bw);

    list_top = uy + 194;
    row_h = 36;
    row_step = 42;
    visible_rows = 3;
  }

  const int *ids = NULL;
  int cnt = opt_current_list(&ids);
  if (opt_cursor >= cnt && cnt > 0) opt_cursor = cnt - 1;
  if (opt_cursor < opt_scroll) opt_scroll = opt_cursor;
  if (opt_cursor >= opt_scroll + visible_rows) opt_scroll = opt_cursor - visible_rows + 1;
  if (opt_scroll < 0) opt_scroll = 0;

  int list_x = px + 16;
  int list_w = pw - 32 - (cnt > visible_rows ? 10 : 0);
  for (int row = 0; row < visible_rows && opt_scroll + row < cnt; row++) {
    int idx = opt_scroll + row;
    int id = ids[idx];
    int y = list_top + row * row_step;
    bool focus = (idx == opt_cursor);
    bool is_exit = (id == 8);
    if (is_exit && focus) {
      rounded(list_x, y, list_w, row_h, 9, (SDL_Color){190, 56, 72, 68});
      rounded_outline(list_x, y, list_w, row_h, 9, (SDL_Color){244, 102, 118, 220});
    } else {
      card(list_x, y, list_w, row_h, 9, focus, track_color());
    }

    int text_x = list_x + 12;
    if (id == 19) {
      rounded(list_x + 10, y + 6, 22, 22, 6, focus ? accent : alpha(accent, 42));
      centered(swap_ab ? "A" : "B", list_x + 10, y + 9, 22, 12, focus ? bg : accent);
      text_x = list_x + 38;
    } else if (id >= 1000 && id < 1000 + THEME_COUNT) {
      int tidx = id == 1000 ? classic_color : id - 1000;
      bool is_light = (tidx == 2 || tidx == 3 || tidx == 12 || tidx == 16);
      SDL_Color dot_c = is_light ? themes[tidx].background : themes[tidx].highlight;
      fill_circle(list_x + 20, y + row_h / 2, 7, dot_c);
      ring(list_x + 20, y + row_h / 2, 8, 7, focus ? accent : hairline());
      text_x = list_x + 34;
    }

    SDL_Color lbl_c = is_exit ? (focus ? (SDL_Color){255, 165, 175, 255} : (SDL_Color){236, 132, 144, 255})
                              : (focus ? accent : textc);
    label(opt_label_for(id), text_x, y + 8, 14, lbl_c, list_w - 190);

    char val[160];
    opt_value_for(id, val, sizeof(val));
    if (val[0]) {
      label(val, list_x + list_w - 178, y + 9, 12, focus ? accent : muted, 166);
    }
  }

  /* Compact scrollbar when list overflows */
  if (cnt > visible_rows) {
    int sb_x = px + pw - 20;
    int sb_y = list_top;
    int sb_h = visible_rows * row_step - (row_step - row_h);
    rounded(sb_x, sb_y, 4, sb_h, 2, alpha(muted, 48));
    int thumb_h = (sb_h * visible_rows) / cnt;
    if (thumb_h < 22) thumb_h = 22;
    int max_scroll = cnt - visible_rows;
    int thumb_y = sb_y + (max_scroll > 0 ? ((sb_h - thumb_h) * opt_scroll) / max_scroll : 0);
    rounded(sb_x, thumb_y, 4, thumb_h, 2, alpha(accent, 210));
  }

  /* Inline bottom command bar inside the popup using R36S button icons */
  rounded(px + 12, py + ph - 32, pw - 24, 1, 0, hairline());
  int hy = py + ph - 25;
  if (is_root) {
    int hx = px + 18;
    media_ui_button_pill("DIR", hx, hy, 28);
    label("Nav.", hx + 32, hy + 4, 10, muted, 34);
    hx += 74;
    media_ui_button_pill("L1", hx, hy, 24);
    media_ui_button_pill("R1", hx + 26, hy, 24);
    label("Cat.", hx + 54, hy + 4, 10, muted, 32);
    hx += 96;
    media_ui_button_circle("B", hx + 9, hy + 9);
    label("OK", hx + 22, hy + 4, 10, muted, 26);
    hx += 60;
    media_ui_button_circle("A", hx + 9, hy + 9);
    label("Voltar", hx + 22, hy + 4, 10, muted, 46);
    hx += 82;
    media_ui_button_pill("SELECT", hx, hy, 42);
    label("Fechar", hx + 46, hy + 4, 10, muted, 52);
  } else {
    int hx = px + 36;
    media_ui_button_pill("DIR", hx, hy, 28);
    label("Navegar", hx + 32, hy + 4, 10, muted, 56);
    hx += 108;
    media_ui_button_circle("B", hx + 9, hy + 9);
    label("Aplicar", hx + 22, hy + 4, 10, muted, 48);
    hx += 92;
    media_ui_button_circle("A", hx + 9, hy + 9);
    label("Voltar", hx + 22, hy + 4, 10, muted, 46);
    hx += 88;
    media_ui_button_pill("SELECT", hx, hy, 42);
    label("Fechar", hx + 46, hy + 4, 10, muted, 52);
  }
}

static void cycle_track(bool subtitle, int dir) {
  if (!player) return;
  libvlc_track_description_t *list =
      subtitle ? libvlc_video_get_spu_description(player)
               : libvlc_audio_get_track_description(player);
  int ids[128], count = 0, index = 0,
                current = subtitle ? libvlc_video_get_spu(player)
                                   : libvlc_audio_get_track(player);
  for (libvlc_track_description_t *t = list; t && count < 128; t = t->p_next) {
    if (t->i_id == current)
      index = count;
    ids[count++] = t->i_id;
  }
  if (count) {
    int id = ids[(index + dir + count) % count];
    if (subtitle)
      libvlc_video_set_spu(player, id);
    else
      libvlc_audio_set_track(player, id);
  }
  libvlc_track_description_list_release(list);
}
static void change_option(int dir) {
  if (option >= 1000 && option < 1000 + THEME_COUNT) {
    apply_theme(option == 1000 ? classic_color : option - 1000);
    save_settings();
    return;
  }
  switch (option) {
  case OPT_SWAP_AB:
    swap_ab = !swap_ab;
    save_settings();
    notify(tr(swap_ab ? "A confirma • B volta" : "B confirma • A volta"));
    break;
  case OPT_MINIMIZE:
    kp_minimize_on_exit = true;
    running = false;
    break;
  case OPT_CROSSFADE: {
    static const int cf_steps[] = {0, 2, 3, 4, 6};
    int cur = 0;
    for (int i = 0; i < 5; i++) if (cf_steps[i] == audio_crossfade_sec) cur = i;
    cur = (cur + (dir < 0 ? 4 : 1)) % 5;
    audio_crossfade_sec = cf_steps[cur];
    save_settings();
    if (audio_crossfade_sec > 0) {
      char msg[64];
      snprintf(msg, sizeof(msg), "Crossfade: %ds", audio_crossfade_sec);
      notify(msg);
    } else {
      notify(tr("Crossfade desativado"));
    }
    break;
  }
  case OPT_GAPLESS:
    audio_gapless = !audio_gapless;
    save_settings();
    notify(tr(audio_gapless ? "Gapless ativado" : "Gapless desativado"));
    break;
  case OPT_LOUDNESS:
    audio_loudness_norm = !audio_loudness_norm;
    save_settings();
    notify(tr(audio_loudness_norm ? "Volume normalizado ativado" : "Volume normalizado desativado"));
    break;
  case OPT_AB_LOOP:
    if (!active || !playing_audio) {
      notify(tr("Abra uma música para usar o Loop A-B"));
    } else if (audio_ab_a < 0) {
      audio_ab_a = now_ms();
      audio_ab_b = -1;
      notify(tr("Loop A-B: ponto A marcado"));
    } else if (audio_ab_b < 0) {
      long long cur = now_ms();
      if (cur > audio_ab_a + 500) {
        audio_ab_b = cur;
        notify(tr("Loop A-B ativo"));
      } else {
        notify(tr("Ponto B precisa estar depois de A"));
      }
    } else {
      audio_ab_a = -1;
      audio_ab_b = -1;
      notify(tr("Loop A-B limpo"));
    }
    break;
  case OPT_SLEEP_FADE:
    sleep_fade_out = !sleep_fade_out;
    save_settings();
    notify(tr(sleep_fade_out ? "Fade-out de 30s ativado" : "Fade-out desativado"));
    break;
  case OPT_SLEEP_EOT:
    sleep_end_of_track = !sleep_end_of_track;
    save_settings();
    notify(tr(sleep_end_of_track ? "Sono: parar no fim da faixa" : "Sono: parar no tempo exato"));
    break;
  case OPT_STATS: {
    char msg[96];
    unsigned long hrs = (unsigned long)(audio_stats_sec / 3600ULL);
    unsigned long mins = (unsigned long)((audio_stats_sec % 3600ULL) / 60ULL);
    snprintf(msg, sizeof(msg), "Retrospectiva: %luh %lum ouvidos • %lu faixas", hrs, mins, audio_stats_plays);
    notify(msg);
    break;
  }
  case OPT_GAME_DUCK:
    game_duck_enabled = !game_duck_enabled;
    if (player && p_libvlc_audio_set_volume) {
      libvlc_audio_set_volume(player, game_duck_enabled ? game_mix_pct : crossfade_volume);
    }
    save_settings();
    notify(tr(game_duck_enabled ? "Mixer Jogo+Música reduzido" : "Mixer Jogo+Música 100%"));
    break;
  case OPT_GAME_MIX:
    game_mix_pct += (dir < 0 ? -10 : 10);
    if (game_mix_pct > 100) game_mix_pct = 10;
    if (game_mix_pct < 10) game_mix_pct = 100;
    if (game_duck_enabled && player && p_libvlc_audio_set_volume) {
      libvlc_audio_set_volume(player, game_mix_pct);
    }
    save_settings();
    {
      char msg[64];
      snprintf(msg, sizeof(msg), "Mix música no jogo: %d%%", game_mix_pct);
      notify(msg);
    }
    break;
  case OPT_GAME_GENRE: {
    static const int g_mix[] = {45, 60, 50, 55};
    static const char *const g_names[] = {"RPG / Lo-Fi", "Corrida / Synth", "Ação / Rock", "Luta / Hip-Hop"};
    game_genre_idx = (game_genre_idx + (dir < 0 ? 3 : 1)) % 4;
    game_mix_pct = g_mix[game_genre_idx];
    save_settings();
    char msg[72];
    snprintf(msg, sizeof(msg), "Perfil %s (mix %d%%)", g_names[game_genre_idx], game_mix_pct);
    notify(msg);
    break;
  }
  case OPT_HOLD_LOCK:
    hold_locked = !hold_locked;
    notify(tr(hold_locked ? "Modo Bolso: botões travados" : "Modo Bolso: destravado"));
    break;
  case OPT_HOLD_COMBO:
    hold_combo_mode = hold_combo_mode ? 0 : 1;
    save_settings();
    notify(hold_combo_mode ? "Combo HOLD: FN+SELECT" : "Combo HOLD: L2+R2");
    break;
  case OPT_BATTERY_PROFILE: {
    static const int b_caps[] = {100, 85, 45};
    static const char *const b_names[] = {"Desempenho", "Equilibrado", "Economia"};
    battery_profile = (battery_profile + (dir < 0 ? 2 : 1)) % 3;
    if (kp_hw_brightness_pct > b_caps[battery_profile]) {
      kp_hw_set_brightness_pct(b_caps[battery_profile]);
    }
    save_settings();
    char msg[72];
    snprintf(msg, sizeof(msg), "Bateria: %s (brilho ≤%d%%)", b_names[battery_profile], b_caps[battery_profile]);
    notify(msg);
    break;
  }
  case OPT_AUTO_ECO:
    auto_eco_below20 = !auto_eco_below20;
    save_settings();
    notify(tr(auto_eco_below20 ? "Economia automática <20% ativada" : "Economia automática desativada"));
    break;
  case OPT_LYRIC_OFFSET:
    lyric_offset_ms += (dir < 0 ? -500 : 500);
    if (lyric_offset_ms > 5000) lyric_offset_ms = -5000;
    if (lyric_offset_ms < -5000) lyric_offset_ms = 5000;
    save_settings();
    {
      char msg[64];
      snprintf(msg, sizeof(msg), "Offset da letra: %+.1fs", lyric_offset_ms / 1000.0);
      notify(msg);
    }
    break;
  case OPT_AUTO_LRC:
    auto_fetch_lrc = !auto_fetch_lrc;
    save_settings();
    notify(tr(auto_fetch_lrc ? "Busca automática de .lrc ativada" : "Busca automática de .lrc desativada"));
    break;
  case OPT_WEB_REMOTE:
    web_remote_enabled = !web_remote_enabled;
    save_settings();
    notify(tr(web_remote_enabled ? "Controle remoto Web ativo (:8088/remote)" : "Controle remoto Web desativado"));
    break;
  case OPT_PEER_R36S: {
    static const char *const pm[] = {"Desativado", "Enviando", "Recebendo"};
    r36s_peer_mode = (r36s_peer_mode + (dir < 0 ? 2 : 1)) % 3;
    save_settings();
    char msg[64];
    snprintf(msg, sizeof(msg), "R36S ↔ R36S: %s", pm[r36s_peer_mode]);
    notify(msg);
    break;
  }
  case OPT_BACKUP_NOW: {
    save_settings();
    FILE *src = fopen("settings.cfg", "rb");
    FILE *dst = src ? fopen("kplayer-backup.cfg", "wb") : NULL;
    if (src && dst) {
      char buf[1024];
      size_t n;
      while ((n = fread(buf, 1, sizeof(buf), src)) > 0) fwrite(buf, 1, n, dst);
      fclose(dst);
      fclose(src);
      notify(tr("Backup salvo: kplayer-backup.cfg"));
    } else {
      if (src) fclose(src);
      if (dst) fclose(dst);
      notify(tr("Falha ao criar backup"));
    }
    break;
  }
  case 0: {
    float newrate = rate + dir * .25f;
    if (newrate < .5f)
      newrate = 2;
    if (newrate > 2)
      newrate = .5f;
    if (!options_from_video || playing_audio || !player ||
        libvlc_media_player_set_rate(player, newrate) == 0)
      rate = newrate;
    break;
  }
  case 1:
    fit = (fit + dir + 3) % 3;
    break;
  case 2:
  case 3:
    if (options_from_video)
      cycle_track(option == 3, dir);
    break;
  case 4:
    repeat_mode = (repeat_mode + dir + 3) % 3;
    loop_video = repeat_mode == 1;
    save_settings();
    break;
  case 5: {
    int old = language;
    language = (language + dir + LANGUAGE_COUNT) % LANGUAGE_COUNT;
    if (!save_preferences(onboarding_done)) {
      language = old;
      notify(tr("Não foi possível salvar. Verifique o cartão."));
    }
    status_next = 0;
    break;
  }
  case 6:
    open_terms(2);
    break;
  case 7:
    if (active && playing_audio)
      toggle_favorite();
    else
      notify(tr("Abra uma mídia"));
    break;
  case 8:
    running = 0;
    break;
  case 9: {
    step_theme_group(dir);
    save_settings();
    break;
  }
  case 11:
    network_location_enabled = !network_location_enabled;
    if (network_location_enabled) network_location_start();
    save_settings();
    break;
  case 12:
    shuffle_enabled = !shuffle_enabled;
    memset(shuffle_seen, 0, sizeof(shuffle_seen));
    shuffle_seen_count = 0;
    save_settings();
    break;
  case 13:
    favorites_view = true;
    category = 1;
    scan_automatic_media();
    break;
  case 14:
    resume_last();
    break;
  case 15: {
    const int minutes[] = {0, 15, 30, 45, 60, 90, 120};
    sleep_choice = (sleep_choice + dir + 7) % 7;
    sleep_end = sleep_choice ? SDL_GetTicks() + (uint32_t)minutes[sleep_choice] * 60000u : 0;
    break;
  }
  case 16:
    if (eq_count_fn && eq_new_fn && eq_release_fn && eq_apply_fn && eq_name_fn) {
      unsigned count = eq_count_fn();
      if (count > 100) count = 100;
      int previous = eq_choice;
      eq_choice = (eq_choice + dir + (int)count + 1) % ((int)count + 1);
      if (!apply_equalizer()) { eq_choice = previous; notify(tr("Equalizador indisponível")); }
    } else notify(tr("Equalizador indisponível"));
    break;
  case 18:
    display_mode = (display_mode + dir + 3) % 3;
    refresh_device_display();
    save_settings();
    break;
  case 19:
    if (updater_managed_by_system()) notify(tr("Atualizado pelo sistema"));
    else opt_enter_section(OPT_SEC_UPDATE);
    break;
  case 20:
    tutorial_from_options = true;
    mode = 12;
    break;
  case 22:
    opt_enter_section(OPT_SEC_WEATHER);
    break;
  case 24:
    home_layout_inverted = !home_layout_inverted;
    save_settings();
    notify(home_layout_inverted
               ? "Início invertido: Clima no topo e Player embaixo"
               : "Início padrão: Mini player no topo e Clima grande embaixo");
    break;
  case OPT_ORGANIZE_HOME:
    home_edit_mode = true;
    home_edit_grabbed = false;
    home_top_focus = 0;
    mode = 3;
    notify(ab_hint("Organizar blocos: B segura, DIR move, A conclui"));
    break;
  case OPT_RESET_HOME:
    home_tile_order_reset();
    save_settings();
    notify(tr("Ordem dos blocos restaurada"));
    break;
  case 25:
    opt_enter_section(OPT_SEC_SCREENSAVER);
    break;
  case 26:
    ui_sfx_enabled = !ui_sfx_enabled;
    save_settings();
    if (ui_sfx_enabled) sfx_play(SFX_CONFIRM);
    else sfx_release_device();
    notify(ui_sfx_enabled ? "Sons das teclas ativados" : "Sons das teclas desativados");
    break;
  case 27:
    if (is_archr_system) notify(tr("Indisponível no Arch R"));
    else open_stream_notice(system_miniplayer_installed ? 28 : 27, 2);
    break;
  case 28:
    if (!adult_section_unlocked) {
      open_stream_notice(18, 2);
    } else {
      adult_section_unlocked = false;
      iptv_adult_provider = 0;
      if (iptv_source == IPTV_SOURCE_ADULT) iptv_source = 0;
      save_settings();
      notify("Seção +18 bloqueada e oculta do IPTV");
    }
    break;
  case 29:
    if (dir < 0 && adult_pin_enabled) {
      adult_pin_enabled = false;
      save_settings();
      notify("PIN da Seção +18 desativado");
    } else {
      kp_pin_open_set(2);
    }
    break;
  case 80:
    sleep_action = (sleep_action + 1) % 2;
    save_settings();
    notify(sleep_action == 1 ? "Timer de sono: Desligar console"
                             : "Timer de sono: Pausar reprodução");
    break;
  case 81: {
    int pct = kp_hw_step_brightness(dir >= 0 ? 10 : -10);
    save_settings();
    char bmsg[48];
    snprintf(bmsg, sizeof(bmsg), "Brilho da tela: %d%%", pct);
    notify(bmsg);
    break;
  }
  case 82:
    diag_open(2, 2);
    break;
  case 83:
    diag_open(2, 0);
    break;
  case OPT_YOUTUBE:
    youtube_open(2);
    break;
  case 84:
    wifi_transfer_open(2);
    break;
  case 85: {
    char pname[128] = "";
    if (kp_queue_save_m3u(NULL, pname, sizeof(pname))) {
      char pmsg[192];
      snprintf(pmsg, sizeof(pmsg), "Playlist salva: playlists/%.120s", pname);
      notify(pmsg);
    } else {
      notify("Fila vazia ou erro ao salvar playlist");
    }
    break;
  }
  case 86:
    playlists_picker_open(2);
    break;
  case 87:
    mode = return_mode;
    kp_hw_set_screen_off(true);
    break;
  case 88:
    video_locked = !video_locked;
    mode = return_mode;
    osd_until = SDL_GetTicks() + 2600;
    video_show_toast(video_locked ? "Controles travados" : "Controles destravados");
    break;
  case 89:
    music_metadata_lookup();
    break;
  case 30:
    weather_open(2);
    break;
  case 31:
    weather_start_ip(true);
    weather_open(2);
    break;
  case 32:
    weather_open_manual_search(2);
    break;
  case 33:
    weather_clear_location();
    notify("Localização do clima removida");
    break;
  case 40:
    updater_start_check(true);
    break;
  case 41: {
    pthread_mutex_lock(&kp_upd_mutex);
    bool avail = kp_upd_available;
    bool armed = kp_upd_reinstall_armed;
    bool busy = kp_upd_applying || kp_upd_checking;
    char cur[32];
    snprintf(cur, sizeof(cur), "%.31s", kp_upd_current);
    if (!avail && !busy && !armed) {
      kp_upd_reinstall_armed = true;
    }
    pthread_mutex_unlock(&kp_upd_mutex);
    if (busy) break;
    if (avail) {
      updater_start_apply(false);
    } else if (!armed) {
      char warn_msg[160];
      snprintf(warn_msg, sizeof(warn_msg),
               "Aviso: já está na v%.31s! Pressione %s de novo para reinstalar.", cur, ab_hint("B"));
      notify(warn_msg);
    } else {
      updater_start_apply(true);
    }
    break;
  }
  case 50:
    mode = 8;
    iptv_open_search_kb();
    break;
  case 51:
    iptv_clear_search();
    mode = 8;
    break;
  case 52:
    iptv_search_query[0] = 0;
    iptv_switch_source(dir >= 0 ? 1 : -1);
    break;
  case 53:
    iptv_refresh_current();
    mode = 8;
    break;
  case 54:
    mode = 8;
    iptv_open_add_url_kb();
    break;
  case 60:
    radio_toggle_current_favorite();
    break;
  case 61:
    radio_cycle_filter(dir >= 0 ? 1 : -1);
    break;
  case 62:
    radio_refresh();
    notify("Estações de rádio atualizadas");
    mode = 7;
    break;
  case 70:
    ss_timeout_idx = (ss_timeout_idx + dir + SS_TIMEOUT_COUNT) % SS_TIMEOUT_COUNT;
    ss_touch_activity();
    save_settings();
    break;
  case 71:
    ss_viz_style = (ss_viz_style + dir + SS_VIZ_COUNT) % SS_VIZ_COUNT;
    save_settings();
    break;
  case 72:
    ss_show_clock = !ss_show_clock;
    save_settings();
    break;
  case 73:
    ss_show_lyrics = !ss_show_lyrics;
    save_settings();
    break;
  case 74:
    ss_open(return_mode);
    break;
  case -98:
    opt_enter_section(OPT_SEC_ROOT);
    break;
  case -99:
    if (opt_section == OPT_SEC_SCREENSAVER &&
        (opt_entry_section == OPT_SEC_MUSIC || opt_entry_section == OPT_SEC_RADIO))
      opt_enter_section(opt_entry_section);
    else
      opt_enter_section(OPT_SEC_ROOT);
    break;
  }
  menu_dirty = true;
}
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
      if (opt_section == OPT_SEC_UPDATE)
        updater_disarm_reinstall();
      if (opt_section == opt_entry_section)
        mode = return_mode;
      else if (opt_section == OPT_SEC_SCREENSAVER &&
               (opt_entry_section == OPT_SEC_MUSIC || opt_entry_section == OPT_SEC_RADIO))
        opt_enter_section(opt_entry_section);
      else if (opt_section == OPT_SEC_WEATHER || opt_section == OPT_SEC_UPDATE ||
               opt_section == OPT_SEC_SCREENSAVER || opt_section == OPT_SEC_THEME)
        opt_enter_section(OPT_SEC_ROOT);
      else
        opt_enter_section(opt_entry_section);
    } else if (opt_section == OPT_SEC_ROOT && (k == SDLK_q || k == SDLK_e) && !repeat) {
      opt_root_cat = (opt_root_cat + (k == SDLK_e ? 1 : OPT_CAT_COUNT - 1)) % OPT_CAT_COUNT;
      opt_cursor = 0;
      opt_scroll = 0;
      opt_sync_option_id();
    } else if (k == SDLK_UP && cnt > 0) {
      opt_cursor = (opt_cursor + cnt - 1) % cnt;
      opt_sync_option_id();
    } else if (k == SDLK_DOWN && cnt > 0) {
      opt_cursor = (opt_cursor + 1) % cnt;
      opt_sync_option_id();
    } else if (k == SDLK_LEFT) {
      if (opt_section == OPT_SEC_THEME && option == 1000) {
        step_classic_color(-1);
        save_settings();
      } else if (option == 0 || option == 1 || option == 2 || option == 3 ||
          option == 4 || option == 5 || option == 9 || option == 11 ||
          option == 12 || option == 15 || option == 16 || option == 18 ||
          option == 24 || option == 26 || option == 27 || option == 28 ||
          option == 29 || option == 52 || option == 61 || option == 70 ||
          option == 71 || option == 72 || option == 73 || option == 80 ||
          option == 81 || option == 88)
        change_option(-1);
    } else if (k == SDLK_RIGHT) {
      if (opt_section == OPT_SEC_THEME && option == 1000) {
        step_classic_color(1);
        save_settings();
      } else if (option == 0 || option == 1 || option == 2 || option == 3 ||
          option == 4 || option == 5 || option == 9 || option == 11 ||
          option == 12 || option == 15 || option == 16 || option == 18 ||
          option == 24 || option == 26 || option == 27 || option == 28 ||
          option == 52 || option == 61 || option == 70 || option == 71 ||
          option == 72 || option == 73 || option == 80 || option == 81 ||
          option == 88)
        change_option(1);
    } else if (k == SDLK_RETURN && !repeat) {
      if (opt_section == OPT_SEC_ROOT && option == 9) {
        opt_enter_section(OPT_SEC_THEME);
        opt_cursor = theme_group_index();
        opt_sync_option_id();
      } else {
        change_option(1);
      }
    }
    return;
  }
  if (mode == 11) {
    if (!repeat) weather_key(k);
    return;
  }
  if (mode == 3) {
    if (ui_style != KP_STYLE_ORIGINAL) {
      dash_focus %= ui_style == KP_STYLE_BLADE ? HOME_BLADE_COUNT : HOME_HUB_COUNT;
      if (ui_style == KP_STYLE_BLADE) {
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
      } else if (ui_style == KP_STYLE_HIFI) {
        if (k == SDLK_UP || k == SDLK_LEFT)
          dash_focus = (dash_focus + HOME_HUB_COUNT - 1) % HOME_HUB_COUNT;
        else if (k == SDLK_DOWN || k == SDLK_RIGHT)
          dash_focus = (dash_focus + 1) % HOME_HUB_COUNT;
      } else {
        int column = dash_focus % HOME_HUB_COLUMNS;
        if (k == SDLK_LEFT)
          dash_focus += (column == 0) ? HOME_HUB_COLUMNS - 1 : -1;
        else if (k == SDLK_RIGHT)
          dash_focus += (column == HOME_HUB_COLUMNS - 1) ? 1 - HOME_HUB_COLUMNS : 1;
        else if (k == SDLK_UP || k == SDLK_DOWN)
          dash_focus = (dash_focus + HOME_HUB_COLUMNS) % HOME_HUB_COUNT;
      }
      if (k == SDLK_RETURN && !repeat) {
        int df = ui_style == KP_STYLE_BLADE ? blade_hub_item(dash_focus) : dash_focus;
        favorites_view = false;
        menu_search[0] = 0;
        menu_search_kb = false;
        if (df == 0) {
          category = 1;
          scan_automatic_media();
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
          news_open();
        } else if (df == 5) {
          tuya_open();
        } else if (df == 6) {
          fm_open();
        } else if (df == 7) {
          weather_open(3);
        } else if (df == 8) {
          wifi_transfer_open(3);
        } else if (df == 9) {
          open_options();
        } else if (df == HOME_PODCAST_ITEM) {
          podcast_open(3);
        } else if (df == HOME_FOOTBALL_ITEM) {
          football_open();
        } else if (df == HOME_YOUTUBE_ITEM) {
          youtube_open(3);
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
    dash_focus %= HOME_ORIGINAL_COUNT;
    if (k == SDLK_LEFT)
      dash_focus = (dash_focus + HOME_ORIGINAL_COUNT - 1) % HOME_ORIGINAL_COUNT;
    else if (k == SDLK_RIGHT)
      dash_focus = (dash_focus + 1) % HOME_ORIGINAL_COUNT;
    else if (k == SDLK_UP || k == SDLK_DOWN)
      dash_focus = (dash_focus + HOME_ORIGINAL_COLUMNS) % HOME_ORIGINAL_COUNT;
    else if (k == SDLK_RETURN && !repeat) {
      favorites_view = false;
      menu_search[0] = 0;
      menu_search_kb = false;
      category = 0;
      if (dash_focus == 0)
        scan_automatic_media();
      else if (dash_focus == 1)
        fm_open();
      else if (dash_focus == 2) {
        if (stream_notice_accepted)
          radio_open();
        else
          open_stream_notice(7, 3);
      } else if (dash_focus == 3)
        podcast_open(3);
      else if (dash_focus == 4) {
        if (stream_notice_accepted)
          iptv_open();
        else
          open_stream_notice(8, 3);
      } else if (dash_focus == 5)
        news_open();
      else if (dash_focus == 6)
        tuya_open();
      else if (dash_focus == 7)
        weather_open(3);
      else if (dash_focus == 8)
        wifi_transfer_open(3);
      else if (dash_focus == 9)
        open_options();
    } else if (k == SDLK_SPACE && !repeat) {
      /* Button X on Home opens the Open-Meteo Weather App */
      weather_open(3);
    } else if ((k == SDLK_q || k == SDLK_e) && !repeat && active) {
      home_open_active_player();
    } else if (k == SDLK_m && !repeat)
      open_options();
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
    if (ui_style != KP_STYLE_ORIGINAL && audio_panel == 0 && k == SDLK_m && !repeat) {
      music_control_focus = music_control_focus < 0 ? 2 : -1;
      return;
    }
    if (ui_style != KP_STYLE_ORIGINAL && audio_panel == 0 && music_control_focus >= 0) {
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
        mode = 3;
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
      }
    } else if ((k == SDLK_q || k == SDLK_e) && !repeat) {
      next_media(k == SDLK_q ? -1 : 1);
      queue_selected = queue_index;
    } else if (k == SDLK_LEFT || k == SDLK_RIGHT)
      seek_media(k == SDLK_LEFT ? -10000 : 10000);
    return;
  }
  if (k == SDLK_BACKSPACE && !repeat) {
    if (mode == 1 && active && ui_style == KP_STYLE_BLADE) {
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
static void save_settings(void) {
  FILE *f = fopen("settings.tmp", "w");
  if (!f)
    return;
  fprintf(f,
          "KPLAYER_SETTINGS 2\nfit %d\nloop %d\nrate %.2f\ntheme %d\n"
          "location %d\nrepeat %d\nshuffle %d\ndisplay %d\n"
          "home_inv %d\ntutorial %d\nss_sec %d\nss_viz %d\nss_clock %d\nss_lyrics %d\n"
          "seen_ver %s\nui_sfx %d\nbg_audio %d\nadult_18 %d\n"
          "sleep_act %d\nbrightness %d\nadult_pin_on %d\nadult_pin_h %llu\n"
          "secret_themes %d\nswap_ab %d\n",
          fit, loop_video, rate, theme_index,
          network_location_enabled ? 1 : 0, repeat_mode,
          shuffle_enabled ? 1 : 0, display_mode,
          home_layout_inverted ? 1 : 0, tutorial_done ? 1 : 0,
          ss_timeout_idx, ss_viz_style, ss_show_clock ? 1 : 0, ss_show_lyrics ? 1 : 0,
          seen_version[0] ? seen_version : "-", ui_sfx_enabled ? 1 : 0,
          bg_audio_preview ? 1 : 0, adult_section_unlocked ? 1 : 0,
          sleep_action, kp_hw_brightness_pct, adult_pin_enabled ? 1 : 0,
          (unsigned long long)adult_pin_hash, 0, swap_ab ? 1 : 0);
  if (!home_tile_order_ready) home_tile_order_reset();
  fprintf(f, "home_order ");
  for (int i = 0; i < HOME_BLADE_COUNT; i++) {
    fprintf(f, "%s%d", i == 0 ? "" : ",", home_tile_order[i]);
  }
  fprintf(f, "\n");
  fprintf(f, "audio_cf %d\naudio_gapless %d\naudio_norm %d\nsleep_fade %d\nsleep_eot %d\nstats_sec %llu\nstats_plays %lu\n",
          audio_crossfade_sec, audio_gapless ? 1 : 0, audio_loudness_norm ? 1 : 0,
          sleep_fade_out ? 1 : 0, sleep_end_of_track ? 1 : 0,
          audio_stats_sec, audio_stats_plays);
  fprintf(f, "game_mix %d\ngame_duck %d\ngame_genre %d\nhold_combo %d\nbat_prof %d\nauto_eco %d\n",
          game_mix_pct, game_duck_enabled ? 1 : 0, game_genre_idx,
          hold_combo_mode, battery_profile, auto_eco_below20 ? 1 : 0);
  fprintf(f, "lrc_off %d\nauto_lrc %d\nweb_rem %d\npeer_mode %d\n",
          lyric_offset_ms, auto_fetch_lrc ? 1 : 0, web_remote_enabled ? 1 : 0, r36s_peer_mode);
  if (fclose(f) == 0)
    rename("settings.tmp", "settings.cfg");
}
static void load_settings(void) {
  is_archr_system = kp_detect_archr();
  apply_theme(THEME_CONSOLE_BLADE);
  home_tile_order_reset();
  swap_ab = false;
  FILE *f = fopen("settings.cfg", "r");
  if (!f) return;
  char line[160];
  char saved_seen[32] = "";
  int legacy_setting, ft, loop, saved_theme = THEME_CONSOLE_BLADE, saved_location = 0,
                                saved_repeat = -1, saved_shuffle = 0,
                                saved_display = 0, saved_home_inv = 0,
                                saved_tutorial = 0, saved_ss_sec = 1,
                                saved_ss_viz = 0, saved_ss_clock = 1,
                                saved_ss_lyrics = 1, saved_ui_sfx = 1,
                                saved_bg_audio = 0, saved_adult_18 = 0,
                                saved_sleep_act = 0, saved_brightness = 100,
                                saved_pin_on = 0;
  unsigned long long saved_pin_h = 0;
  float r;
  bool valid = false;
  if (fgets(line, sizeof(line), f)) {
    if (!strcmp(line, "KPLAYER_SETTINGS 2\n")) {
      valid = fscanf(f, "fit %d\nloop %d\nrate %f", &ft, &loop, &r) == 3;
      if (valid && fscanf(f, "\ntheme %d", &saved_theme) != 1)
        saved_theme = THEME_CONSOLE_BLADE;
      if (valid && fscanf(f, "\nlocation %d", &saved_location) != 1) saved_location = 0;
      if (valid && fscanf(f, "\nrepeat %d", &saved_repeat) != 1) saved_repeat = -1;
      if (valid && fscanf(f, "\nshuffle %d", &saved_shuffle) != 1) saved_shuffle = 0;
      if (valid && fscanf(f, "\ndisplay %d", &saved_display) != 1) saved_display = 0;
      if (valid && fscanf(f, "\nhome_inv %d", &saved_home_inv) != 1) saved_home_inv = 0;
      if (valid && fscanf(f, "\ntutorial %d", &saved_tutorial) != 1) saved_tutorial = 0;
      if (valid && fscanf(f, "\nss_sec %d", &saved_ss_sec) != 1) saved_ss_sec = 1;
      if (valid && fscanf(f, "\nss_viz %d", &saved_ss_viz) != 1) saved_ss_viz = 0;
      if (valid && fscanf(f, "\nss_clock %d", &saved_ss_clock) != 1) saved_ss_clock = 1;
      if (valid && fscanf(f, "\nss_lyrics %d", &saved_ss_lyrics) != 1) saved_ss_lyrics = 1;
      if (valid && fscanf(f, "\nseen_ver %31s", saved_seen) != 1) saved_seen[0] = 0;
      if (valid && fscanf(f, "\nui_sfx %d", &saved_ui_sfx) != 1) saved_ui_sfx = 1;
      if (valid && fscanf(f, "\nbg_audio %d", &saved_bg_audio) != 1) saved_bg_audio = 0;
      if (valid && fscanf(f, "\nadult_18 %d", &saved_adult_18) != 1) saved_adult_18 = 0;
      if (valid && fscanf(f, "\nsleep_act %d", &saved_sleep_act) != 1) saved_sleep_act = 0;
      if (valid && fscanf(f, "\nbrightness %d", &saved_brightness) != 1) saved_brightness = 100;
      if (valid && fscanf(f, "\nadult_pin_on %d", &saved_pin_on) != 1) saved_pin_on = 0;
      if (valid && fscanf(f, "\nadult_pin_h %llu", &saved_pin_h) != 1) saved_pin_h = 0;
    } else
      valid = sscanf(line, "%d %d %d %f", &legacy_setting, &ft, &loop, &r) == 4;
  }
  if (valid && ft >= 0 && ft <= 2 && (loop == 0 || loop == 1) && r >= .5f &&
      r <= 2) {
    fit = ft;
    loop_video = loop;
    repeat_mode = saved_repeat >= 0 && saved_repeat <= 2 ? saved_repeat : loop;
    loop_video = repeat_mode == 1;
    shuffle_enabled = saved_shuffle == 1;
    display_mode = saved_display >= 0 && saved_display <= 2 ? saved_display : 0;
    home_layout_inverted = saved_home_inv == 1;
    tutorial_done = saved_tutorial == 1;
    ss_timeout_idx = (saved_ss_sec >= 0 && saved_ss_sec < SS_TIMEOUT_COUNT) ? saved_ss_sec : 1;
    ss_viz_style = (saved_ss_viz >= 0 && saved_ss_viz < SS_VIZ_COUNT) ? saved_ss_viz : 0;
    ss_show_clock = saved_ss_clock != 0;
    ss_show_lyrics = saved_ss_lyrics != 0;
    ui_sfx_enabled = saved_ui_sfx != 0;
    bg_audio_preview = saved_bg_audio == 1;
    adult_section_unlocked = saved_adult_18 == 1;
    sleep_action = saved_sleep_act == 1 ? 1 : 0;
    kp_hw_set_brightness_pct(saved_brightness);
    adult_pin_enabled = saved_pin_on == 1;
    adult_pin_hash = (uint64_t)saved_pin_h;
    swap_ab = read_swap_ab(f);
    read_home_order(f);
    rewind(f);
    while (fgets(line, sizeof(line), f)) {
      int iv = 0;
      unsigned long long uv = 0;
      unsigned long lv = 0;
      if (sscanf(line, "audio_cf %d", &iv) == 1 && iv >= 0 && iv <= 6) audio_crossfade_sec = iv;
      else if (sscanf(line, "audio_gapless %d", &iv) == 1) audio_gapless = iv != 0;
      else if (sscanf(line, "audio_norm %d", &iv) == 1) audio_loudness_norm = iv != 0;
      else if (sscanf(line, "sleep_fade %d", &iv) == 1) sleep_fade_out = iv != 0;
      else if (sscanf(line, "sleep_eot %d", &iv) == 1) sleep_end_of_track = iv != 0;
      else if (sscanf(line, "stats_sec %llu", &uv) == 1) audio_stats_sec = uv;
      else if (sscanf(line, "stats_plays %lu", &lv) == 1) audio_stats_plays = lv;
      else if (sscanf(line, "game_mix %d", &iv) == 1 && iv >= 10 && iv <= 100) game_mix_pct = iv;
      else if (sscanf(line, "game_duck %d", &iv) == 1) game_duck_enabled = iv != 0;
      else if (sscanf(line, "game_genre %d", &iv) == 1 && iv >= 0 && iv < 4) game_genre_idx = iv;
      else if (sscanf(line, "hold_combo %d", &iv) == 1) hold_combo_mode = iv ? 1 : 0;
      else if (sscanf(line, "bat_prof %d", &iv) == 1 && iv >= 0 && iv < 3) battery_profile = iv;
      else if (sscanf(line, "auto_eco %d", &iv) == 1) auto_eco_below20 = iv != 0;
      else if (sscanf(line, "lrc_off %d", &iv) == 1 && iv >= -5000 && iv <= 5000) lyric_offset_ms = iv;
      else if (sscanf(line, "auto_lrc %d", &iv) == 1) auto_fetch_lrc = iv != 0;
      else if (sscanf(line, "web_rem %d", &iv) == 1) web_remote_enabled = iv != 0;
      else if (sscanf(line, "peer_mode %d", &iv) == 1 && iv >= 0 && iv < 3) r36s_peer_mode = iv;
    }
    if (saved_seen[0] && strcmp(saved_seen, "-") != 0)
      snprintf(seen_version, sizeof(seen_version), "%.31s", saved_seen);
    else
      seen_version[0] = 0;
    rate = r;
    (void)saved_theme;
    apply_theme(THEME_CONSOLE_BLADE);
    network_location_enabled = saved_location == 1;
    refresh_device_display();
  }
  fclose(f);
}
static int kp_sys_inject_run(const char *cmd, const char *arg) {
  if (is_archr_system) return -1;
  const char *mock = getenv("KPLAYER_TEST_SYS_INJECT");
  if (mock && !strcmp(mock, "ok")) return 0;
  if (mock && !strcmp(mock, "fail")) return 1;
  if (!cmd || !cmd[0]) return -1;
  if (access("./system_inject.py", R_OK) != 0) return -1;
  extern char **environ;
  char *argv[5];
  int argc = 0;
  argv[argc++] = "python3";
  argv[argc++] = "./system_inject.py";
  argv[argc++] = (char *)cmd;
  if (arg && arg[0]) argv[argc++] = (char *)arg;
  argv[argc] = NULL;
  pid_t pid = 0;
  if (posix_spawnp(&pid, "python3", NULL, NULL, argv, environ) != 0)
    return -1;
  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) return -1;
  }
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  return -1;
}
static void kp_sys_inject_detect(void) {
  if (is_archr_system) {
    system_miniplayer_installed = false;
    return;
  }
  bool state_ok = access(".system-inject-state.json", F_OK) == 0;
  bool so_ok = access("/usr/local/lib/libkp_overlay.so", F_OK) == 0;
  if (state_ok && so_ok) {
    system_miniplayer_installed = true;
    bg_audio_preview = true;
  } else if (!state_ok && !so_ok) {
    system_miniplayer_installed = false;
  } else {
    system_miniplayer_installed = state_ok;
  }
}
static int append_cached_audio_tracks(FmBgTrack *tracks, char titles[][128],
                                      int count, char **owned_uris,
                                      int *owned_count) {
  pthread_mutex_lock(&media_cache_mutex);
  for (int i = 0; i < cached_media_total && count < BG_MP_MAX_TRACKS; i++) {
    const Item *item = &cached_media[i];
    if (!item->path || !audio_file(item->path)) continue;

    bool duplicate = false;
    for (int j = 0; j < count; j++) {
      if (!strcmp(tracks[j].uri, item->path)) {
        duplicate = true;
        break;
      }
    }
    if (duplicate) continue;

    // The scanner can replace the cache as soon as we release its lock.
    char *uri = strdup(item->path);
    if (!uri) break;
    owned_uris[(*owned_count)++] = uri;
    snprintf(titles[count], sizeof(titles[count]), "%.127s",
             item->name ? item->name : item->path);
    tracks[count] = (FmBgTrack){.uri = uri, .title = titles[count], .is_radio = false};
    count++;
  }
  pthread_mutex_unlock(&media_cache_mutex);
  return count;
}

static bool kp_export_audio_payload(const char *out_path, const char *target_path,
                                    bool is_script, bool enable_miniplayer) {
  const char *mtype = "none";
  const char *muri = "";
  const char *mtitle = "";
  long long mpos = 0;
  bool auto_play = false;
  bool keep_bg = false;
  FmBgTrack bg_tracks[BG_MP_MAX_TRACKS];
  char bg_title_buf[BG_MP_MAX_TRACKS][128];
  char *bg_owned_uris[BG_MP_MAX_TRACKS];
  int bg_owned_count = 0;
  int bg_track_count = 0;
  int bg_track_index = 0;

  if (enable_miniplayer && active && playing_radio && radio_current_station.url[0]) {
    mtype = "radio";
    muri = radio_current_station.url;
    mtitle = radio_current_station.name;
    keep_bg = true;
    auto_play = !paused;
    bool found_cur = false;
    for (int i = 0; i < radio_count && bg_track_count < BG_MP_MAX_TRACKS; i++) {
      if (!radio_stations[i].url[0]) continue;
      if (!strcmp(radio_stations[i].url, radio_current_station.url)) {
        bg_track_index = bg_track_count;
        found_cur = true;
      }
      bg_tracks[bg_track_count].uri = radio_stations[i].url;
      bg_tracks[bg_track_count].title = radio_stations[i].name;
      bg_tracks[bg_track_count].is_radio = true;
      bg_track_count++;
    }
    if (!found_cur && bg_track_count < BG_MP_MAX_TRACKS) {
      bg_track_index = bg_track_count;
      bg_tracks[bg_track_count].uri = radio_current_station.url;
      bg_tracks[bg_track_count].title = radio_current_station.name;
      bg_tracks[bg_track_count].is_radio = true;
      bg_track_count++;
    }
  } else if (enable_miniplayer && active && playing_audio && current_path[0]) {
    mtype = "music";
    muri = current_path;
    mtitle = title[0] ? title : media_name;
    keep_bg = true;
    auto_play = !paused;
    if (player) {
      libvlc_time_t cur_t = libvlc_media_player_get_time(player);
      if (cur_t > 0) mpos = (long long)cur_t;
    }
    bool found_cur = false;
    for (int i = 0; i < queue_count && bg_track_count < BG_MP_MAX_TRACKS; i++) {
      if (!queue_paths[i] || !queue_paths[i][0]) continue;
      if (!strcmp(queue_paths[i], current_path)) {
        bg_track_index = bg_track_count;
        found_cur = true;
        snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s", mtitle);
      } else {
        const char *bn = strrchr(queue_paths[i], '/');
        snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s",
                 (bn && bn[1]) ? bn + 1 : queue_paths[i]);
      }
      bg_tracks[bg_track_count].uri = queue_paths[i];
      bg_tracks[bg_track_count].title = bg_title_buf[bg_track_count];
      bg_tracks[bg_track_count].is_radio = false;
      bg_track_count++;
    }
    if (!found_cur && bg_track_count < BG_MP_MAX_TRACKS) {
      bg_track_index = bg_track_count;
      snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s", mtitle);
      bg_tracks[bg_track_count].uri = current_path;
      bg_tracks[bg_track_count].title = bg_title_buf[bg_track_count];
      bg_tracks[bg_track_count].is_radio = false;
      bg_track_count++;
    }
    /* If opened as a single song, scan sibling audio files in the same folder */
    if (bg_track_count <= 1 && current_path[0] == '/') {
      char dir_buf[1024];
      snprintf(dir_buf, sizeof(dir_buf), "%.1023s", current_path);
      char *slash = strrchr(dir_buf, '/');
      if (slash && slash > dir_buf) {
        *slash = 0;
        DIR *d = opendir(dir_buf);
        if (d) {
          char *sibs[BG_MP_MAX_TRACKS];
          int sib_n = 0;
          struct dirent *de;
          while ((de = readdir(d)) != NULL && sib_n < BG_MP_MAX_TRACKS) {
            if (de->d_name[0] == '.' || !audio_file(de->d_name)) continue;
            char full[1024];
            snprintf(full, sizeof(full), "%.700s/%.300s", dir_buf, de->d_name);
            sibs[sib_n++] = strdup(full);
          }
          closedir(d);
          for (int a = 1; a < sib_n; a++) {
            char *key_s = sibs[a];
            int b = a - 1;
            while (b >= 0 && strcasecmp(sibs[b], key_s) > 0) {
              sibs[b + 1] = sibs[b];
              b--;
            }
            sibs[b + 1] = key_s;
          }
          if (sib_n > 1) {
            bg_track_count = 0;
            bg_track_index = 0;
            for (int a = 0; a < sib_n && bg_track_count < BG_MP_MAX_TRACKS; a++) {
              if (!sibs[a]) continue;
              bg_owned_uris[bg_owned_count++] = sibs[a];
              if (!strcmp(sibs[a], current_path)) {
                bg_track_index = bg_track_count;
                snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s", mtitle);
              } else {
                const char *bn = strrchr(sibs[a], '/');
                snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s",
                         (bn && bn[1]) ? bn + 1 : sibs[a]);
              }
              bg_tracks[bg_track_count].uri = sibs[a];
              bg_tracks[bg_track_count].title = bg_title_buf[bg_track_count];
              bg_tracks[bg_track_count].is_radio = false;
              bg_track_count++;
            }
          } else {
            for (int a = 0; a < sib_n; a++) free(sibs[a]);
          }
        }
      }
    }
    if (bg_track_count <= 1) {
      bg_track_count = append_cached_audio_tracks(bg_tracks, bg_title_buf,
                                                  bg_track_count, bg_owned_uris,
                                                  &bg_owned_count);
    }
  } else if (enable_miniplayer) {
    /* Native Mini-Player ready even when paused/idle: export queue, cached audio, or radios */
    for (int i = 0; i < queue_count && bg_track_count < BG_MP_MAX_TRACKS; i++) {
      if (!queue_paths[i] || !queue_paths[i][0]) continue;
      const char *bn = strrchr(queue_paths[i], '/');
      snprintf(bg_title_buf[bg_track_count], sizeof(bg_title_buf[0]), "%.127s",
               (bn && bn[1]) ? bn + 1 : queue_paths[i]);
      bg_tracks[bg_track_count].uri = queue_paths[i];
      bg_tracks[bg_track_count].title = bg_title_buf[bg_track_count];
      bg_tracks[bg_track_count].is_radio = false;
      bg_track_count++;
    }
    if (bg_track_count == 0) {
      bg_track_count = append_cached_audio_tracks(bg_tracks, bg_title_buf,
                                                  bg_track_count, bg_owned_uris,
                                                  &bg_owned_count);
    }
    if (bg_track_count == 0 && radio_count > 0) {
      for (int i = 0; i < radio_count && bg_track_count < BG_MP_MAX_TRACKS; i++) {
        if (!radio_stations[i].url[0]) continue;
        bg_tracks[bg_track_count].uri = radio_stations[i].url;
        bg_tracks[bg_track_count].title = radio_stations[i].name;
        bg_tracks[bg_track_count].is_radio = true;
        bg_track_count++;
      }
    }
    /* Export an idle queue without starting an unrelated track on minimize. */
    keep_bg = true;
    auto_play = false;
    if (bg_track_count > 0) {
      bg_track_index = 0;
      mtype = bg_tracks[0].is_radio ? "radio" : "music";
      muri = bg_tracks[0].uri;
      mtitle = bg_tracks[0].title;
    }
  }

  char accent_hex[16];
  SDL_Color ac = themes[theme_index].highlight;
  snprintf(accent_hex, sizeof(accent_hex), "#%02x%02x%02x", ac.r, ac.g, ac.b);
  int handoff_volume = crossfade_volume;
  if (kp_amem_active) {
    pthread_mutex_lock(&kp_amem_mutex);
    handoff_volume = kp_amem_gain;
    pthread_mutex_unlock(&kp_amem_mutex);
  } else if (player && p_libvlc_audio_get_volume && !crossfade_player) {
    int v = libvlc_audio_get_volume(player);
    if (v >= 0) handoff_volume = v;
  }
  if (handoff_volume > 100) handoff_volume = 100;
  bool ok = fm_write_bg_launch_json_ext(out_path, target_path ? target_path : "",
                                        is_script, keep_bg, auto_play,
                                        mtype, muri, mpos, handoff_volume, mtitle, accent_hex,
                                        bg_tracks, bg_track_count, bg_track_index);
  for (int i = 0; i < bg_owned_count; i++) free(bg_owned_uris[i]);
  return ok;
}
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
int main(int argc, char **argv) {
  int64_t start_ms = kp_ov_now_ms();
  srand((unsigned)time(NULL));
  bool preview = argc > 1 && !strncmp(argv[1], "--preview", 9),
       check = argc > 1 && !strcmp(argv[1], "--check");
  signal(SIGINT, stop_signal);
  signal(SIGTERM, stop_signal);
  signal(SIGPIPE, SIG_IGN);
  if (argc > 2 && !strcmp(argv[1], "--bg-audio")) {
    pid_t gpid = (argc > 3) ? (pid_t)strtol(argv[3], NULL, 10) : 0;
    return bg_miniplayer_main(argv[2], gpid);
  }
  if (argc > 1 && !strcmp(argv[1], "--bg-ctl")) {
    return bg_ctl_main(argc, argv);
  }
  if (!load_sdl())
    return 1;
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
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
  SDL_ShowCursor(SDL_DISABLE);
  display_preview_lock = preview;
  int win_w = W, win_h = H;
  Uint32 win_flags = preview ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP;
  if (!preview && getenv("KPLAYER_WINDOWED")) {
    win_flags = SDL_WINDOW_RESIZABLE;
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
  window = SDL_CreateWindow("K PLAYER", SDL_WINDOWPOS_CENTERED,
                            SDL_WINDOWPOS_CENTERED, win_w, win_h, win_flags);
  if (!window && !preview && (win_flags & SDL_WINDOW_FULLSCREEN_DESKTOP)) {
    window = SDL_CreateWindow("K PLAYER", SDL_WINDOWPOS_CENTERED,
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
  kp_sys_inject_detect();
  mode = !onboarding_done ? 5
       : (!tutorial_done ? 12
       : (strcmp(seen_version, KPLAYER_VERSION) != 0 ? 14 : 3));
  load_favorites();
  run_boot_splash();
  sfx_set_boot_ready(true);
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
  bool first_frame = true;
  ss_touch_activity();
  while (running) {
    int64_t route_now = kp_ov_now_ms();
    if (!preview_mode && route_now >= route_check_ms) {
      route_check_ms = route_now + 500;
      bg_jack_poll_with_reopen(&ui_jack, route_now, "/dev/input");
      kp_output_route = ui_bt.bt_active ? "Bluetooth" :
          ui_jack.fd < 0 ? "Padrão" : ui_jack.headphones_in ? "Fone P2" : "Alto-falante";
    }
    uint32_t frame = SDL_GetTicks();
    sfx_poll(frame, active || radio_play_is_busy());
    media_library_poll();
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
    static uint32_t resume_next_save;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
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
        key(e.key.keysym.sym, e.key.repeat != 0);
      } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        int mx = e.button.x, my = e.button.y;
        if (mode == 3 && ui_style == KP_STYLE_BLADE && !home_edit_mode) {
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
        }
      }
    }
    radio_poll_play();
    online_poll();
    youtube_poll();
    if (chat_open) {
      if (mode != 3) { chat_clear(); chat_open = false; }
      else chat_poll();
    }
    radio_retry_tick();
    if (active && (player || yd.active)) {
      if (playing_radio) radio_update_nowplaying();
      if (resume_pending_ms >= 0) {
        if ((int32_t)(SDL_GetTicks() - resume_deadline) >= 0) resume_pending_ms = -1;
        else if (libvlc_media_player_is_seekable(player)) {
          libvlc_media_player_set_time(player, resume_pending_ms);
          resume_pending_ms = -1;
        }
      }
      if (!playing_radio && resume_pending_ms < 0 && (int32_t)(frame - resume_next_save) >= 0) {
        save_resume();
        resume_next_save = frame + 10000;
      }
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
      if (state == libvlc_Error && !yd.active && !playing_audio && !playing_iptv &&
          !playing_news_video && !playing_radio && !playing_podcast && !playing_youtube &&
          current_path[0] && access(current_path, R_OK) == 0) {
        libvlc_media_player_stop(player);
        resume_pending_ms = -1;
        if (yd_start(current_path, false, 0, 0)) state = libvlc_Playing;
      }
      bool playing_in_home = mode == 3 && ui_style == KP_STYLE_BLADE;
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
          int previous_mode = mode;
          stop_media();
          mode = previous_mode;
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
        } else if (playing_audio && queue_advance(1, true))
          play_path(queue_paths[queue_index]);
        else {
          stop_media();
          mode = 3;
        }
      }
      if (playing_in_home) mode = 3;
    }
    if (kp_hw_screen_off) {
      begin_full_screen_pass();
      color((SDL_Color){0, 0, 0, 255});
      SDL_RenderClear(renderer);
      SDL_RenderPresent(renderer);
      SDL_Delay(120);
      continue;
    }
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
      else if (um == PODCAST_MODE) draw_podcasts();
      else if (um == YOUTUBE_MODE) draw_youtube();
      else draw_menu();
      draw_options();
      kp_options_has_underlay = false;
    }
    else if (mode == 3) {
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
    else if (mode == PODCAST_MODE)
      draw_podcasts();
    else if (mode == YOUTUBE_MODE)
      draw_youtube();
    else
      draw_menu();
    kp_pin_draw_modal();
    ui_trans_overlay();
    SDL_RenderPresent(renderer);
    if (first_frame) {
      first_frame = false;
      struct rusage usage = {0};
      getrusage(RUSAGE_SELF, &usage);
      fprintf(stderr, "KPlayer %s: primeira tela interativa em %lld ms, pico RSS %ld KiB\n",
              KPLAYER_VERSION, (long long)(kp_ov_now_ms() - start_ms), usage.ru_maxrss);
    }
    uint32_t elapsed = SDL_GetTicks() - frame;
    /* Smooth ~35 FPS during animations, transitions, focus glides, playback, and visualizers; 20 FPS calm idle. */
    bool fast_anim = (mode == 5 || mode == 13 ||
                      ui_trans_tick != 0 ||
                      (int32_t)(ui_anim_active_until - frame) > 0 ||
                      (frame < note_until) ||
                      (active && !paused) ||
                      (mode == 16 && fm_is_job_busy()) ||
                      (mode == 2 && opt_section == OPT_SEC_UPDATE &&
                       (kp_upd_checking || kp_upd_applying)));
    uint32_t frame_ms = fast_anim ? 28 : 50;
    if (elapsed < frame_ms)
      SDL_Delay(frame_ms - elapsed);
  }
  wifi_transfer_stop();
  online_shutdown();
  if (playing_youtube) youtube_save_position_now();
  yd_close();
  chat_clear();
  youtube_shutdown();
  kp_hw_set_screen_off(false);
  save_settings();
  save_resume();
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
  stop_media();
  if (player)
    libvlc_media_player_release(player);
  if (engine)
    libvlc_release(engine);
  kp_amem_shutdown();
  free(video.pixels);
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
  clear_cached_media();
  if (cover_texture)
    SDL_DestroyTexture(cover_texture);
  if (podcast_art)
    SDL_DestroyTexture(podcast_art);
  if (radio_art_texture)
    SDL_DestroyTexture(radio_art_texture);
  news_clear_textures();
  fm_free_buffers();
  kp_sprites_free();
  sfx_quit();
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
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
  return kp_upd_exit_code ? kp_upd_exit_code : 0;
}
