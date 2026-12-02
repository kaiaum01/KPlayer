#ifndef KPLAYER_OVERLAY_SHARED_H
#define KPLAYER_OVERLAY_SHARED_H

/*
 * Shared memory contract + KPlayer-styled 5x7 RGBA Dual-Window Mini-Player renderer
 * for KPlayer R36S Native Port & System-Wide Overlay.
 *
 * Left Window  (296x320): KPlayer Mini-Player (PLAYER controls + MENU DE RADIO)
 * Right Window (296x320): Tuya Smart / Smart Life (US) configured devices toggle panel
 * Total Canvas (604x320): 296 + 12px transparent gap + 296 (1:1 crisp on R36S 640x480)
 *
 * Used by:
 *   1) source/bg_miniplayer.h (headless `./kplayer --bg-audio` writer + /dev/fb0 fallback)
 *   2) source/kp_overlay.c    (`libkp_overlay.so` LD_PRELOAD GLES2/EGL/SDL2 overlay reader)
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define KP_OV_MAGIC 0x4B504D50u /* "KPMP" */
#define KP_OV_VERSION 6u
#define KP_OV_PANEL_W 296
#define KP_OV_GAP_W 12
#define KP_OV_RIGHT_X (KP_OV_PANEL_W + KP_OV_GAP_W)
#define KP_OV_CARD_W (KP_OV_PANEL_W * 2 + KP_OV_GAP_W) /* 604 */
#define KP_OV_CARD_H 320
#define KP_OV_ROW_COUNT 8
#define KP_OV_RADIO_VISIBLE 7
#define KP_OV_TUYA_VISIBLE 7
#define KP_OV_PANE_PLAYER 0u
#define KP_OV_PANE_RADIO 1u
#define KP_OV_PANE_TUYA 2u
#define KP_OV_DEFAULT_SHM_PATH "/dev/shm/kplayer-overlay.shm"
#define KP_OV_MAIN_LOCK_PATH "/dev/shm/kplayer-main.lock"

typedef struct {
  char name[48];
  char tag[16];
  uint8_t is_playing;
  uint8_t is_fav;
  uint8_t is_user;
  uint8_t reserved;
} KpOvRadioSlot;

typedef struct {
  char name[40];
  char meta[24];
  uint8_t power_on;
  uint8_t online;
  uint8_t pending;
  uint8_t reserved;
} KpOvTuyaSlot;

typedef struct {
  uint32_t magic;
  uint32_t version;
  volatile uint32_t seq;
  volatile uint32_t overlay_open;
  volatile uint32_t paused;
  volatile uint32_t is_radio;
  volatile uint32_t track_index;
  volatile uint32_t track_count;
  volatile uint32_t volume_pct;
  volatile uint32_t selected_row;
  volatile uint8_t accent_r;
  volatile uint8_t accent_g;
  volatile uint8_t accent_b;
  uint8_t reserved0;
  volatile uint32_t shuffle;
  volatile uint32_t repeat_mode; /* 0=off, 1=track, 2=queue */
  volatile int32_t battery_pct;  /* -1=N/A, 0..100 */
  volatile uint32_t pos_sec;
  volatile uint32_t dur_sec;
  volatile int64_t last_draw_ms;
  volatile int64_t last_hook_ms;
  volatile int64_t last_input_hook_ms;
  volatile int64_t swallow_until_ms;
  volatile int64_t toast_until_ms;
  volatile uint32_t hook_pid;
  volatile uint32_t active_pane; /* 0=PLAYER, 1=RADIO, 2=TUYA */
  volatile uint32_t radio_filter; /* 0=TODAS, 1=FAVORITAS, 2=USUARIO, 3=BRASIL */
  volatile uint32_t radio_total;
  volatile uint32_t radio_selected;
  volatile uint32_t radio_scroll;
  volatile uint32_t radio_visible_count;
  volatile uint32_t radio_loading;
  volatile uint32_t tuya_linked;
  volatile uint32_t tuya_total;
  volatile uint32_t tuya_selected; /* 0..tuya_total (tuya_total = refresh row) */
  volatile uint32_t tuya_scroll;
  volatile uint32_t tuya_visible_count;
  volatile uint32_t tuya_busy;
  volatile uint32_t has_music_tracks;
  volatile uint32_t playing_radio_menu;
  char clock_hhmm[8];
  char title[160];
  char toast_text[128];
  char radio_status[64];
  char tuya_status[64];
  KpOvRadioSlot radio_slots[KP_OV_RADIO_VISIBLE];
  KpOvTuyaSlot tuya_slots[KP_OV_TUYA_VISIBLE];
} KpOverlayShared;

static inline int64_t kp_ov_now_ms(void) {
  struct timespec ts;
  if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
  return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000L);
}

static inline void kp_ov_compute_rect(int sw, int sh, int *rx, int *ry, int *rw, int *rh) {
  int margin_x = sw >= 600 ? 12 : (sw >= 400 ? 8 : 4);
  int margin_y = sh >= 400 ? 14 : (sh >= 300 ? 10 : 6);
  int max_w = sw - margin_x * 2;
  int max_h = (sh * 78) / 100;
  if (max_h < 160) max_h = sh - margin_y * 2;
  if (max_h > sh - margin_y * 2) max_h = sh - margin_y * 2;

  int target_w = KP_OV_CARD_W;
  if (sw >= 960) {
    /* Crisp upscaling on 720p/1080p HDMI displays */
    target_w = (sw * 72) / 100;
    if (target_w > 906) target_w = 906;
  } else if (target_w > max_w) {
    target_w = max_w;
  }
  int target_h = (target_w * KP_OV_CARD_H) / KP_OV_CARD_W;
  if (target_h > max_h) {
    target_h = max_h;
    target_w = (target_h * KP_OV_CARD_W) / KP_OV_CARD_H;
  }
  if (target_w > max_w) target_w = max_w;
  if (target_h > sh - margin_y * 2) target_h = sh - margin_y * 2;
  if (target_w < 200) target_w = sw > 200 ? 200 : sw;
  if (target_h < 104) target_h = sh > 104 ? 104 : sh;

  *rw = target_w;
  *rh = target_h;
  *rx = (sw - target_w) / 2;
  if (*rx < 0) *rx = 0;
  *ry = margin_y;
}

static inline uint32_t kp_ov_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  /* Packed little-endian ABGR32 = byte order [R, G, B, A] (GL_RGBA / SDL_PIXELFORMAT_ABGR8888) */
  return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

static inline uint8_t kp_ov_lerp8(uint8_t a, uint8_t b, int num, int den) {
  if (den <= 0) return a;
  int v = (int)a + (((int)b - (int)a) * num) / den;
  if (v < 0) v = 0;
  if (v > 255) v = 255;
  return (uint8_t)v;
}

static inline void kp_ov_font_rows(unsigned char ch, uint8_t rows[7]) {
  static const struct {
    char c;
    uint8_t r[7];
  } tbl[] = {
      {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
      {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
      {'%', {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13}},
      {'&', {0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}},
      {'\'', {0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00}},
      {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
      {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
      {'*', {0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00}},
      {'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
      {',', {0x00, 0x00, 0x00, 0x00, 0x06, 0x04, 0x08}},
      {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
      {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x06}},
      {'/', {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}},
      {':', {0x00, 0x06, 0x06, 0x00, 0x06, 0x06, 0x00}},
      {'[', {0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E}},
      {']', {0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E}},
      {'|', {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
      {'~', {0x00, 0x00, 0x08, 0x15, 0x02, 0x00, 0x00}},
      {'^', {0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00}},
      {'v', {0x00, 0x00, 0x00, 0x00, 0x11, 0x0A, 0x04}},
      {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
      {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
      {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}},
      {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
      {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
      {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
      {'3', {0x1F, 0x02, 0x04, 0x06, 0x01, 0x11, 0x0E}},
      {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
      {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
      {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
      {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
      {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
      {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
      {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
      {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
      {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
      {'D', {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}},
      {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
      {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
      {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
      {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
      {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
      {'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
      {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
      {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
      {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
      {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
      {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
      {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
      {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
      {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
      {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
      {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
      {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
      {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
      {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
      {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
      {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
      {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
  };
  char up = (ch >= 'a' && ch <= 'z' && ch != 'v') ? (char)(ch - 32) : (char)ch;
  for (size_t i = 0; i < sizeof(tbl) / sizeof(tbl[0]); i++) {
    if (tbl[i].c == up) {
      memcpy(rows, tbl[i].r, 7);
      return;
    }
  }
  static const uint8_t fallback[7] = {0x0E, 0x11, 0x02, 0x04, 0x04, 0x00, 0x04};
  memcpy(rows, fallback, 7);
}

static inline void kp_ov_utf8_to_ascii(const char *src, char *dst, size_t cap) {
  if (!dst || cap == 0) return;
  size_t out = 0;
  for (size_t i = 0; src && src[i] && out + 1 < cap; i++) {
    unsigned char c = (unsigned char)src[i];
    if (c < 0x80) {
      dst[out++] = (c >= 32) ? (char)c : ' ';
    } else if (c == 0xC3 && src[i + 1]) {
      unsigned char n = (unsigned char)src[++i];
      char mapped = ' ';
      if ((n >= 0x80 && n <= 0x85) || (n >= 0xA0 && n <= 0xA5)) mapped = 'A';
      else if (n == 0x87 || n == 0xA7) mapped = 'C';
      else if ((n >= 0x88 && n <= 0x8B) || (n >= 0xA8 && n <= 0xAB)) mapped = 'E';
      else if ((n >= 0x8C && n <= 0x8F) || (n >= 0xAC && n <= 0xAF)) mapped = 'I';
      else if (n == 0x91 || n == 0xB1) mapped = 'N';
      else if ((n >= 0x92 && n <= 0x96) || (n >= 0xB2 && n <= 0xB6)) mapped = 'O';
      else if ((n >= 0x99 && n <= 0x9C) || (n >= 0xB9 && n <= 0xBC)) mapped = 'U';
      else if (n == 0x9D || n == 0xBD || n == 0xBF) mapped = 'Y';
      dst[out++] = mapped;
    } else if (c == 0xE2 && src[i + 1] && src[i + 2]) {
      i += 2;
      dst[out++] = '-';
    }
  }
  dst[out] = 0;
}

static inline void kp_ov_fill_rect(uint32_t *buf, int bw, int bh,
                                   int x, int y, int w, int h, uint32_t col) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > bw) w = bw - x;
  if (y + h > bh) h = bh - y;
  if (w <= 0 || h <= 0) return;
  for (int yy = y; yy < y + h; yy++) {
    uint32_t *row = buf + (size_t)yy * (size_t)bw + x;
    for (int xx = 0; xx < w; xx++) row[xx] = col;
  }
}

static inline bool kp_ov_inside_rounded(int px, int py, int x, int y, int w, int h, int r) {
  if (px < x || py < y || px >= x + w || py >= y + h) return false;
  if (r <= 0) return true;
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  int lx = px - x;
  int ly = py - y;
  int dx = 0, dy = 0;
  if (lx < r && ly < r) { dx = r - lx - 1; dy = r - ly - 1; }
  else if (lx >= w - r && ly < r) { dx = lx - (w - r); dy = r - ly - 1; }
  else if (lx < r && ly >= h - r) { dx = r - lx - 1; dy = ly - (h - r); }
  else if (lx >= w - r && ly >= h - r) { dx = lx - (w - r); dy = ly - (h - r); }
  else return true;
  return (dx * dx + dy * dy) < (r * r);
}

static inline void kp_ov_fill_rounded_grad(uint32_t *buf, int bw, int bh,
                                           int x, int y, int w, int h, int r,
                                           uint8_t r0, uint8_t g0, uint8_t b0,
                                           uint8_t r1, uint8_t g1, uint8_t b1,
                                           uint8_t alpha) {
  int y0 = y < 0 ? 0 : y;
  int y1 = (y + h > bh) ? bh : (y + h);
  int x0 = x < 0 ? 0 : x;
  int x1 = (x + w > bw) ? bw : (x + w);
  int span = h > 1 ? (h - 1) : 1;
  for (int yy = y0; yy < y1; yy++) {
    int dy = yy - y;
    uint32_t col = kp_ov_rgba(
        kp_ov_lerp8(r0, r1, dy, span),
        kp_ov_lerp8(g0, g1, dy, span),
        kp_ov_lerp8(b0, b1, dy, span),
        alpha);
    uint32_t *row = buf + (size_t)yy * (size_t)bw;
    for (int xx = x0; xx < x1; xx++) {
      if (kp_ov_inside_rounded(xx, yy, x, y, w, h, r)) row[xx] = col;
    }
  }
}

static inline void kp_ov_stroke_rounded(uint32_t *buf, int bw, int bh,
                                        int x, int y, int w, int h, int r,
                                        uint32_t col) {
  int y0 = y < 0 ? 0 : y;
  int y1 = (y + h > bh) ? bh : (y + h);
  int x0 = x < 0 ? 0 : x;
  int x1 = (x + w > bw) ? bw : (x + w);
  int ir = r > 1 ? r - 1 : 0;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = buf + (size_t)yy * (size_t)bw;
    for (int xx = x0; xx < x1; xx++) {
      if (kp_ov_inside_rounded(xx, yy, x, y, w, h, r) &&
          !kp_ov_inside_rounded(xx, yy, x + 1, y + 1, w - 2, h - 2, ir)) {
        row[xx] = col;
      }
    }
  }
}

static inline void kp_ov_fill_circle(uint32_t *buf, int bw, int bh,
                                     int cx, int cy, int rad, uint32_t col) {
  int rr = rad * rad;
  for (int dy = -rad; dy <= rad; dy++) {
    int yy = cy + dy;
    if (yy < 0 || yy >= bh) continue;
    uint32_t *row = buf + (size_t)yy * (size_t)bw;
    for (int dx = -rad; dx <= rad; dx++) {
      int xx = cx + dx;
      if (xx < 0 || xx >= bw) continue;
      if (dx * dx + dy * dy <= rr) row[xx] = col;
    }
  }
}

static inline void kp_ov_draw_text(uint32_t *buf, int bw, int bh,
                                   int x, int y, int scale, int max_w,
                                   const char *utf8_text, uint32_t col) {
  char asc[192];
  kp_ov_utf8_to_ascii(utf8_text, asc, sizeof(asc));
  int step = 6 * scale;
  int cx = x;
  for (size_t i = 0; asc[i]; i++) {
    if (max_w > 0 && (cx - x) + step > max_w) break;
    uint8_t rows[7];
    kp_ov_font_rows((unsigned char)asc[i], rows);
    for (int ry = 0; ry < 7; ry++) {
      for (int rx = 0; rx < 5; rx++) {
        if (rows[ry] & (1u << (4 - rx))) {
          kp_ov_fill_rect(buf, bw, bh, cx + rx * scale, y + ry * scale, scale, scale, col);
        }
      }
    }
    cx += step;
  }
}

static inline void kp_ov_draw_text_right(uint32_t *buf, int bw, int bh,
                                         int right_x, int y, int scale,
                                         const char *utf8_text, uint32_t col) {
  char asc[192];
  kp_ov_utf8_to_ascii(utf8_text, asc, sizeof(asc));
  int len = (int)strlen(asc);
  int tw = len * 6 * scale;
  int x = right_x - tw;
  if (x < 4) x = 4;
  kp_ov_draw_text(buf, bw, bh, x, y, scale, right_x - x + 6 * scale, asc, col);
}

static inline void kp_ov_draw_text_centered(uint32_t *buf, int bw, int bh,
                                            int box_x, int y, int box_w, int scale,
                                            const char *utf8_text, uint32_t col) {
  char asc[192];
  kp_ov_utf8_to_ascii(utf8_text, asc, sizeof(asc));
  int len = (int)strlen(asc);
  int tw = len * 6 * scale;
  if (tw > box_w) tw = box_w;
  int x = box_x + (box_w - tw) / 2;
  kp_ov_draw_text(buf, bw, bh, x, y, scale, box_w, asc, col);
}

static inline void kp_ov_fmt_time(uint32_t secs, char *out, size_t cap) {
  uint32_t m = secs / 60u;
  uint32_t s = secs % 60u;
  if (m >= 60u) {
    uint32_t h = m / 60u;
    snprintf(out, cap, "%u:%02u:%02u", h, m % 60u, s);
  } else {
    snprintf(out, cap, "%02u:%02u", m, s);
  }
}

static inline void kp_ov_render_rgba(const KpOverlayShared *st, uint32_t *rgba_out) {
  if (!st || !rgba_out) return;
  const int w = KP_OV_CARD_W;
  const int h = KP_OV_CARD_H;
  const int pw = KP_OV_PANEL_W;
  const int rx0 = KP_OV_RIGHT_X;

  /* Clear buffer fully transparent so rounded outer corners, center gap & toast blend seamlessly */
  memset(rgba_out, 0, (size_t)w * (size_t)h * sizeof(uint32_t));

  uint8_t ar = st->accent_r ? st->accent_r : 29;
  uint8_t ag = st->accent_g ? st->accent_g : 185;
  uint8_t ab = st->accent_b ? st->accent_b : 84;

  uint32_t acc = kp_ov_rgba(ar, ag, ab, 255);
  uint32_t border_soft = kp_ov_rgba(
      kp_ov_lerp8(36, ar, 45, 100),
      kp_ov_lerp8(42, ag, 45, 100),
      kp_ov_lerp8(54, ab, 45, 100),
      255);
  uint32_t card_border = kp_ov_rgba(38, 46, 58, 255);
  uint32_t white = kp_ov_rgba(244, 247, 252, 255);
  uint32_t light = kp_ov_rgba(216, 224, 236, 255);
  uint32_t muted = kp_ov_rgba(154, 168, 186, 255);
  uint32_t dark_fg = kp_ov_rgba(12, 16, 22, 255);
  uint32_t disc_dark = kp_ov_rgba(16, 21, 28, 255);
  uint32_t disc_groove = kp_ov_rgba(40, 48, 60, 255);

  /* Mode A: Discreet slim top track-change toast when full Mini-Player is closed */
  if (!st->overlay_open) {
    int th = 36;
    kp_ov_fill_rounded_grad(
        rgba_out, w, h, 0, 0, pw, th, 9,
        kp_ov_lerp8(18, ar, 14, 100), kp_ov_lerp8(22, ag, 14, 100), kp_ov_lerp8(30, ab, 14, 100),
        10, 13, 18, 236);
    kp_ov_stroke_rounded(rgba_out, w, h, 0, 0, pw, th, 9, border_soft);
    kp_ov_fill_rect(rgba_out, w, h, 4, 7, 3, th - 14, acc);
    kp_ov_draw_text(rgba_out, w, h, 14, 7, 1, 140,
                    st->is_radio ? "RADIO KPLAYER" : "TOCANDO AGORA", acc);
    if (st->clock_hhmm[0]) {
      kp_ov_draw_text_right(rgba_out, w, h, pw - 10, 7, 1, st->clock_hhmm, muted);
    }
    char toast_copy[128];
    memcpy(toast_copy, st->toast_text, sizeof(toast_copy));
    toast_copy[sizeof(toast_copy) - 1] = 0;
    const char *line = toast_copy[0] ? toast_copy : st->title;
    kp_ov_draw_text(rgba_out, w, h, 14, 20, 1, pw - 24, line, white);
    return;
  }

  unsigned int pane = (unsigned int)st->active_pane;
  if (pane > KP_OV_PANE_TUYA) pane = KP_OV_PANE_PLAYER;
  bool left_focused = (pane != KP_OV_PANE_TUYA);
  bool right_focused = (pane == KP_OV_PANE_TUYA);
  unsigned int sel = (unsigned int)st->selected_row;
  if (sel >= KP_OV_ROW_COUNT) sel = 0;

  /* ==================== LEFT WINDOW: KPLAYER MINI-PLAYER + RADIO MENU ==================== */
  kp_ov_fill_rounded_grad(
      rgba_out, w, h, 0, 0, pw, h, 12,
      kp_ov_lerp8(18, ar, left_focused ? 14 : 6, 100),
      kp_ov_lerp8(22, ag, left_focused ? 14 : 6, 100),
      kp_ov_lerp8(30, ab, left_focused ? 14 : 6, 100),
      10, 13, 18,
      left_focused ? 244 : 230);
  kp_ov_stroke_rounded(rgba_out, w, h, 0, 0, pw, h, 12, left_focused ? acc : border_soft);
  kp_ov_fill_rect(rgba_out, w, h, 14, 1, pw - 28, 2, left_focused ? acc : card_border);

  /* Header: Vinyl Disc Emblem + "K PLAYER" + Clock & Battery */
  kp_ov_fill_circle(rgba_out, w, h, 22, 21, 10, acc);
  kp_ov_fill_circle(rgba_out, w, h, 22, 21, 8, disc_dark);
  kp_ov_fill_circle(rgba_out, w, h, 22, 21, 6, disc_groove);
  kp_ov_fill_circle(rgba_out, w, h, 22, 21, 5, disc_dark);
  kp_ov_fill_circle(rgba_out, w, h, 22, 21, 3, acc);
  kp_ov_fill_circle(rgba_out, w, h, 22, 21, 1, disc_dark);

  kp_ov_draw_text(rgba_out, w, h, 38, 9, 2, 136, "K PLAYER", white);
  kp_ov_draw_text(rgba_out, w, h, 39, 26, 1, 126, "MINI-PLAYER", acc);

  char sys_top[32];
  if (st->battery_pct >= 0 && st->clock_hhmm[0]) {
    snprintf(sys_top, sizeof(sys_top), "%s %d%%", st->clock_hhmm, (int)st->battery_pct);
  } else if (st->battery_pct >= 0) {
    snprintf(sys_top, sizeof(sys_top), "BAT %d%%", (int)st->battery_pct);
  } else if (st->clock_hhmm[0]) {
    snprintf(sys_top, sizeof(sys_top), "%s", st->clock_hhmm);
  } else {
    snprintf(sys_top, sizeof(sys_top), "%u/%u", sel + 1u, (unsigned int)KP_OV_ROW_COUNT);
  }
  uint32_t bat_col = (st->battery_pct >= 0 && st->battery_pct <= 15)
                         ? kp_ov_rgba(248, 113, 113, 255)
                         : white;
  kp_ov_draw_text_right(rgba_out, w, h, pw - 12, 10, 1, sys_top, bat_col);
  kp_ov_draw_text_right(rgba_out, w, h, pw - 12, 24, 1, "L1/R1 ABAS", muted);

  /* Tab Strip: [ PLAYER ] [ RADIO ]  |  [ TUYA > ] */
  bool tab_player = (pane == KP_OV_PANE_PLAYER);
  bool tab_radio = (pane == KP_OV_PANE_RADIO);

  if (tab_player) {
    kp_ov_fill_rounded_grad(rgba_out, w, h, 8, 39, 84, 16, 5, ar, ag, ab, ar, ag, ab, 255);
    kp_ov_draw_text_centered(rgba_out, w, h, 8, 44, 84, 1, "PLAYER", dark_fg);
  } else {
    kp_ov_fill_rounded_grad(rgba_out, w, h, 8, 39, 84, 16, 5, 22, 27, 36, 18, 22, 30, 240);
    kp_ov_stroke_rounded(rgba_out, w, h, 8, 39, 84, 16, 5, card_border);
    kp_ov_draw_text_centered(rgba_out, w, h, 8, 44, 84, 1, "PLAYER", muted);
  }

  char rtab_lbl[24];
  if (st->radio_total > 0) {
    snprintf(rtab_lbl, sizeof(rtab_lbl), "RADIO(%u)", (unsigned)st->radio_total);
  } else {
    snprintf(rtab_lbl, sizeof(rtab_lbl), "RADIO");
  }
  if (tab_radio) {
    kp_ov_fill_rounded_grad(rgba_out, w, h, 96, 39, 96, 16, 5, ar, ag, ab, ar, ag, ab, 255);
    kp_ov_draw_text_centered(rgba_out, w, h, 96, 44, 96, 1, rtab_lbl, dark_fg);
  } else {
    kp_ov_fill_rounded_grad(rgba_out, w, h, 96, 39, 96, 16, 5, 22, 27, 36, 18, 22, 30, 240);
    kp_ov_stroke_rounded(rgba_out, w, h, 96, 39, 96, 16, 5, card_border);
    kp_ov_draw_text_centered(rgba_out, w, h, 96, 44, 96, 1, rtab_lbl, muted);
  }

  kp_ov_fill_rounded_grad(rgba_out, w, h, 196, 39, 92, 16, 5,
                          right_focused ? ar : 20, right_focused ? ag : 25,
                          right_focused ? ab : 34,
                          right_focused ? ar : 16, right_focused ? ag : 20,
                          right_focused ? ab : 28, 240);
  if (!right_focused) kp_ov_stroke_rounded(rgba_out, w, h, 196, 39, 92, 16, 5, card_border);
  kp_ov_draw_text_centered(rgba_out, w, h, 196, 44, 92, 1,
                           right_focused ? "TUYA ATIVO" : "TUYA >",
                           right_focused ? dark_fg : acc);

  if (tab_radio) {
    /* ---------- LEFT WINDOW CONTENT: RADIO MENU ---------- */
    static const char *const rfilters[4] = {
        "< TODAS >", "< FAVORITAS >", "< USUARIO >", "< BRASIL >"};
    unsigned int rf = (unsigned int)st->radio_filter;
    if (rf > 3u) rf = 0u;

    kp_ov_fill_rounded_grad(rgba_out, w, h, 8, 59, pw - 16, 18, 5, 19, 24, 33, 14, 18, 26, 246);
    kp_ov_stroke_rounded(rgba_out, w, h, 8, 59, pw - 16, 18, 5, card_border);
    kp_ov_draw_text(rgba_out, w, h, 15, 65, 1, 140, rfilters[rf], acc);
    char rcnt[28];
    if (st->radio_loading) {
      snprintf(rcnt, sizeof(rcnt), "BUSCANDO...");
    } else if (st->radio_total > 0) {
      snprintf(rcnt, sizeof(rcnt), "%u/%u EST.",
               (unsigned)(st->radio_selected + 1u), (unsigned)st->radio_total);
    } else {
      snprintf(rcnt, sizeof(rcnt), "0 EST.");
    }
    kp_ov_draw_text_right(rgba_out, w, h, pw - 15, 65, 1, rcnt, st->radio_loading ? acc : muted);

    unsigned int rvis = (unsigned int)st->radio_visible_count;
    if (rvis > KP_OV_RADIO_VISIBLE) rvis = KP_OV_RADIO_VISIBLE;

    if (rvis == 0u) {
      kp_ov_fill_rounded_grad(rgba_out, w, h, 8, 84, pw - 16, 178, 7,
                              18, 22, 31, 13, 16, 23, 240);
      kp_ov_stroke_rounded(rgba_out, w, h, 8, 84, pw - 16, 178, 7, card_border);
      if (st->radio_loading) {
        kp_ov_draw_text_centered(rgba_out, w, h, 12, 138, pw - 24, 1,
                                 "BUSCANDO ESTACOES ONLINE...", acc);
        kp_ov_draw_text_centered(rgba_out, w, h, 12, 158, pw - 24, 1,
                                 "AGUARDE UM INSTANTE", muted);
      } else {
        kp_ov_draw_text_centered(rgba_out, w, h, 12, 118, pw - 24, 1,
                                 "NENHUMA RADIO NESTA ABA", white);
        kp_ov_draw_text_centered(rgba_out, w, h, 12, 140, pw - 24, 1,
                                 "APERTE Y P/ BUSCAR ONLINE", acc);
        kp_ov_draw_text_centered(rgba_out, w, h, 12, 160, pw - 24, 1,
                                 "USE <> P/ TROCAR FILTRO", muted);
        kp_ov_draw_text_centered(rgba_out, w, h, 12, 180, pw - 24, 1,
                                 "OU FAVORITE NO APP KPLAYER", muted);
      }
    } else {
      for (unsigned int i = 0; i < rvis; i++) {
        int ry = 81 + (int)i * 27;
        int rh = 24;
        unsigned int abs_idx = (unsigned int)st->radio_scroll + i;
        bool active = (abs_idx == (unsigned int)st->radio_selected);
        const KpOvRadioSlot *rs = &st->radio_slots[i];

        if (active) {
          kp_ov_fill_rounded_grad(
              rgba_out, w, h, 8, ry, pw - 16, rh, 6,
              kp_ov_lerp8(24, ar, 30, 100), kp_ov_lerp8(30, ag, 30, 100), kp_ov_lerp8(40, ab, 30, 100),
              kp_ov_lerp8(16, ar, 18, 100), kp_ov_lerp8(21, ag, 18, 100), kp_ov_lerp8(29, ab, 18, 100),
              252);
          kp_ov_stroke_rounded(rgba_out, w, h, 8, ry, pw - 16, rh, 6, acc);
          kp_ov_fill_rect(rgba_out, w, h, 10, ry + 4, 3, rh - 8, acc);
        } else {
          uint8_t br = (i & 1u) ? 17 : 14;
          uint8_t bg = (i & 1u) ? 21 : 18;
          uint8_t bb = (i & 1u) ? 29 : 25;
          kp_ov_fill_rounded_grad(rgba_out, w, h, 8, ry, pw - 16, rh, 6,
                                  br, bg, bb, br, bg, bb, 232);
        }

        kp_ov_draw_text(rgba_out, w, h, 17, ry + 9, 1, 10,
                        rs->is_playing ? ">" : "~",
                        rs->is_playing ? acc : (active ? white : muted));

        char rname[48];
        memcpy(rname, rs->name, sizeof(rname));
        rname[sizeof(rname) - 1] = 0;
        kp_ov_draw_text(rgba_out, w, h, 27, ry + 9, 1, 198, rname,
                        active ? white : (rs->is_playing ? acc : light));

        char rtag[16];
        if (rs->is_playing) {
          snprintf(rtag, sizeof(rtag), "NO AR");
        } else {
          memcpy(rtag, rs->tag, sizeof(rtag));
          rtag[sizeof(rtag) - 1] = 0;
        }
        kp_ov_draw_text_right(rgba_out, w, h, pw - 15, ry + 9, 1,
                              rtag[0] ? rtag : "WEB",
                              (rs->is_playing || active) ? acc : muted);
      }
    }

    char rstat[64];
    memcpy(rstat, st->radio_status, sizeof(rstat));
    rstat[sizeof(rstat) - 1] = 0;
    kp_ov_draw_text(rgba_out, w, h, 12, 276, 1, pw - 24,
                    rstat[0] ? rstat : "SELECIONE UMA RADIO E APERTE B",
                    rstat[0] ? acc : muted);

    kp_ov_fill_rect(rgba_out, w, h, 12, 294, pw - 24, 1, card_border);
    kp_ov_draw_text(rgba_out, w, h, 12, 299, 1, pw - 24, "^v RADIO   <> FILTRO   B OUVIR", muted);
    kp_ov_draw_text(rgba_out, w, h, 12, 309, 1, pw - 24, "Y BUSCAR   R1 TUYA   A SAIR", acc);
  } else {
    /* ---------- LEFT WINDOW CONTENT: PLAYER CONTROLS ---------- */
    kp_ov_fill_rounded_grad(rgba_out, w, h, 8, 59, pw - 16, 45, 7,
                            19, 24, 33, 13, 17, 24, 246);
    kp_ov_stroke_rounded(rgba_out, w, h, 8, 59, pw - 16, 45, 7, card_border);

    if (!st->paused) {
      kp_ov_fill_rect(rgba_out, w, h, 15, 73, 3, 10, acc);
      kp_ov_fill_rect(rgba_out, w, h, 20, 67, 3, 16, acc);
      kp_ov_fill_rect(rgba_out, w, h, 25, 71, 3, 12, acc);
    } else {
      kp_ov_fill_rect(rgba_out, w, h, 16, 68, 4, 14, muted);
      kp_ov_fill_rect(rgba_out, w, h, 23, 68, 4, 14, muted);
    }

    unsigned int tc = (unsigned int)st->track_count;
    unsigned int ti = (tc > 0) ? ((unsigned int)st->track_index + 1u) : 0u;
    char status_left[64], status_right[32];
    snprintf(status_left, sizeof(status_left), "%s",
             st->paused ? "PAUSADO" : "TOCANDO AGORA");
    snprintf(status_right, sizeof(status_right), "%s %u/%u",
             st->is_radio ? "RADIO" : "FAIXA", ti, tc);
    kp_ov_draw_text(rgba_out, w, h, 35, 64, 1, 140, status_left, st->paused ? muted : acc);
    kp_ov_draw_text_right(rgba_out, w, h, pw - 15, 64, 1, status_right, muted);

    char title_copy[160];
    memcpy(title_copy, st->title, sizeof(title_copy));
    title_copy[sizeof(title_copy) - 1] = 0;
    const char *tname = title_copy[0] ? title_copy : "Nenhuma faixa disponivel";
    kp_ov_draw_text(rgba_out, w, h, 35, 75, 1, pw - 50, tname, white);

    int pbar_x = 16;
    int pbar_y = 90;
    int pbar_w = pw - 108;
    kp_ov_fill_rect(rgba_out, w, h, pbar_x, pbar_y + 2, pbar_w, 4, kp_ov_rgba(36, 44, 58, 255));
    if (st->is_radio) {
      kp_ov_fill_rect(rgba_out, w, h, pbar_x, pbar_y + 2, pbar_w, 4, acc);
      kp_ov_draw_text_right(rgba_out, w, h, pw - 15, pbar_y, 1, "AO VIVO", acc);
    } else {
      uint32_t ps = st->pos_sec;
      uint32_t ds = st->dur_sec;
      int fill_w = (ds > 0u) ? (int)(((uint64_t)pbar_w * (ps > ds ? ds : ps)) / ds) : 0;
      if (fill_w > 0) kp_ov_fill_rect(rgba_out, w, h, pbar_x, pbar_y + 2, fill_w, 4, acc);
      char t1[16], t2[16], tpair[36];
      kp_ov_fmt_time(ps, t1, sizeof(t1));
      kp_ov_fmt_time(ds, t2, sizeof(t2));
      snprintf(tpair, sizeof(tpair), "%s/%s", t1, t2);
      kp_ov_draw_text_right(rgba_out, w, h, pw - 15, pbar_y, 1, tpair, muted);
    }

    int vol = (int)st->volume_pct;
    if (vol < 0) vol = 0;
    if (vol > 100) vol = 100;

    char vol_val[24];
    snprintf(vol_val, sizeof(vol_val), "< %d%% >", vol);
    const char *rep_val = st->repeat_mode == 1 ? "FAIXA"
                          : st->repeat_mode == 2 ? "FILA"
                                                 : "OFF";
    char radio_row_val[28];
    if (st->playing_radio_menu && st->has_music_tracks) {
      snprintf(radio_row_val, sizeof(radio_row_val), "< MUSICA");
    } else if (st->radio_total > 0) {
      snprintf(radio_row_val, sizeof(radio_row_val), "%u EST. >", (unsigned)st->radio_total);
    } else {
      snprintf(radio_row_val, sizeof(radio_row_val), "ABRIR >");
    }

    const char *row_labels[KP_OV_ROW_COUNT] = {
        "TOCAR / PAUSAR",
        st->is_radio ? "PROXIMA RADIO" : "PROXIMA MUSICA",
        st->is_radio ? "VOLTAR RADIO" : "VOLTAR MUSICA",
        "VOLUME DO AUDIO",
        "MODO ALEATORIO",
        "REPETIR",
        "MENU DE RADIO",
        "OCULTAR MENU",
    };
    const char *row_vals[KP_OV_ROW_COUNT] = {
        st->paused ? "PAUSADO" : "TOCANDO",
        "R2",
        "L2",
        vol_val,
        st->shuffle ? "ATIVO" : "OFF",
        rep_val,
        radio_row_val,
        "L3+R3",
    };

    for (unsigned int i = 0; i < KP_OV_ROW_COUNT; i++) {
      int ry = 109 + (int)i * 23;
      int rh = 20;
      bool active = (tab_player && i == sel);

      if (active) {
        kp_ov_fill_rounded_grad(
            rgba_out, w, h, 8, ry, pw - 16, rh, 6,
            kp_ov_lerp8(24, ar, 30, 100), kp_ov_lerp8(30, ag, 30, 100), kp_ov_lerp8(40, ab, 30, 100),
            kp_ov_lerp8(16, ar, 18, 100), kp_ov_lerp8(21, ag, 18, 100), kp_ov_lerp8(29, ab, 18, 100),
            252);
        kp_ov_stroke_rounded(rgba_out, w, h, 8, ry, pw - 16, rh, 6, acc);
        kp_ov_fill_rect(rgba_out, w, h, 10, ry + 4, 3, rh - 8, acc);
      } else {
        uint8_t br = (i & 1u) ? 17 : 14;
        uint8_t bg = (i & 1u) ? 21 : 18;
        uint8_t bb = (i & 1u) ? 29 : 25;
        kp_ov_fill_rounded_grad(rgba_out, w, h, 8, ry, pw - 16, rh, 6,
                                br, bg, bb, br, bg, bb, 232);
      }

      bool highlight_val = active ||
                           (i == 0 && !st->paused) ||
                           (i == 4 && st->shuffle) ||
                           (i == 5 && st->repeat_mode != 0) ||
                           (i == 6 && st->playing_radio_menu);
      uint32_t fg = active ? white : light;
      uint32_t vcol = highlight_val ? acc : muted;

      kp_ov_draw_text(rgba_out, w, h, 18, ry + (i == 3 ? 4 : 6), 1, 175, row_labels[i], fg);
      kp_ov_draw_text_right(rgba_out, w, h, pw - 15, ry + (i == 3 ? 4 : 6), 1, row_vals[i], vcol);

      if (i == 3) {
        int bar_x = 18;
        int bar_w = pw - 34;
        int fill_w = (bar_w * vol) / 100;
        kp_ov_fill_rect(rgba_out, w, h, bar_x, ry + 14, bar_w, 3, kp_ov_rgba(36, 44, 58, 255));
        if (fill_w > 0) {
          kp_ov_fill_rect(rgba_out, w, h, bar_x, ry + 14, fill_w, 3, acc);
        }
      }
    }

    kp_ov_fill_rect(rgba_out, w, h, 12, 294, pw - 24, 1, card_border);
    kp_ov_draw_text(rgba_out, w, h, 12, 299, 1, pw - 24, "^v MENU   <> AJUSTE   B OK", muted);
    kp_ov_draw_text(rgba_out, w, h, 12, 309, 1, pw - 24, "R1 RADIO   L1 TUYA   A SAIR", acc);
  }

  /* ==================== RIGHT WINDOW: TUYA SMART SIDE PANEL ==================== */
  kp_ov_fill_rounded_grad(
      rgba_out, w, h, rx0, 0, pw, h, 12,
      kp_ov_lerp8(18, ar, right_focused ? 14 : 6, 100),
      kp_ov_lerp8(22, ag, right_focused ? 14 : 6, 100),
      kp_ov_lerp8(30, ab, right_focused ? 14 : 6, 100),
      10, 13, 18,
      right_focused ? 244 : 230);
  kp_ov_stroke_rounded(rgba_out, w, h, rx0, 0, pw, h, 12, right_focused ? acc : border_soft);
  kp_ov_fill_rect(rgba_out, w, h, rx0 + 14, 1, pw - 28, 2, right_focused ? acc : card_border);

  /* Tuya Smart Header: Smart Power Emblem + "TUYA SMART" + Connection Status */
  kp_ov_fill_circle(rgba_out, w, h, rx0 + 22, 21, 10, right_focused ? acc : border_soft);
  kp_ov_fill_circle(rgba_out, w, h, rx0 + 22, 21, 8, disc_dark);
  kp_ov_fill_circle(rgba_out, w, h, rx0 + 22, 22, 5, acc);
  kp_ov_fill_circle(rgba_out, w, h, rx0 + 22, 22, 3, disc_dark);
  kp_ov_fill_rect(rgba_out, w, h, rx0 + 21, 14, 2, 7, acc);

  kp_ov_draw_text(rgba_out, w, h, rx0 + 38, 9, 2, 132, "TUYA SMART", white);
  kp_ov_draw_text(rgba_out, w, h, rx0 + 39, 26, 1, 132, "SMART LIFE (US)", acc);

  const char *tconn = st->tuya_busy ? "SYNC..."
                                    : (st->tuya_linked ? "CONECTADO" : "SEM CONTA");
  kp_ov_draw_text_right(rgba_out, w, h, rx0 + pw - 12, 10, 1, tconn,
                        (st->tuya_busy || st->tuya_linked) ? acc : muted);
  char tcnt_lbl[24];
  snprintf(tcnt_lbl, sizeof(tcnt_lbl), "%u DISP.", (unsigned)st->tuya_total);
  kp_ov_draw_text_right(rgba_out, w, h, rx0 + pw - 12, 24, 1, tcnt_lbl, muted);

  /* Tuya Status Strip */
  kp_ov_fill_rounded_grad(rgba_out, w, h, rx0 + 8, 39, pw - 16, 17, 5,
                          19, 24, 33, 14, 18, 26, 246);
  kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, 39, pw - 16, 17, 5, card_border);
  char tstat[64];
  memcpy(tstat, st->tuya_status, sizeof(tstat));
  tstat[sizeof(tstat) - 1] = 0;
  const char *tbanner = tstat[0] ? tstat
                                 : (right_focused ? "B/<>: LIGAR OU DESLIGAR"
                                                  : "APERTE L1 PARA CONTROLAR");
  kp_ov_draw_text(rgba_out, w, h, rx0 + 14, 44, 1, pw - 28, tbanner,
                  (tstat[0] || right_focused) ? acc : muted);

  /* Tuya Device Rows (up to 7 visible) */
  unsigned int tvis = (unsigned int)st->tuya_visible_count;
  if (tvis > KP_OV_TUYA_VISIBLE) tvis = KP_OV_TUYA_VISIBLE;

  if (st->tuya_total == 0u || tvis == 0u) {
    kp_ov_fill_rounded_grad(rgba_out, w, h, rx0 + 8, 63, pw - 16, 200, 7,
                            18, 22, 31, 13, 16, 23, 240);
    kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, 63, pw - 16, 200, 7, card_border);
    if (!st->tuya_linked) {
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 108, pw - 24, 1,
                               "SMART LIFE NAO CONECTADO", white);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 132, pw - 24, 1,
                               "CONFIGURE NO APP KPLAYER:", acc);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 152, pw - 24, 1,
                               "CASA SMART -> LOGIN QR (US)", muted);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 174, pw - 24, 1,
                               "SEUS DISPOSITIVOS APARECERAO", muted);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 190, pw - 24, 1,
                               "AQUI AUTOMATICAMENTE", muted);
    } else {
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 124, pw - 24, 1,
                               "NENHUM DISPOSITIVO SALVO", white);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 148, pw - 24, 1,
                               "APERTE B EM ATUALIZAR ABAIXO", acc);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 168, pw - 24, 1,
                               "OU ABRA CASA SMART NO KPLAYER", muted);
    }
  } else {
    for (unsigned int i = 0; i < tvis; i++) {
      int ry = 61 + (int)i * 30;
      int rh = 27;
      unsigned int abs_idx = (unsigned int)st->tuya_scroll + i;
      bool active = (right_focused && abs_idx == (unsigned int)st->tuya_selected);
      const KpOvTuyaSlot *td = &st->tuya_slots[i];

      if (active) {
        kp_ov_fill_rounded_grad(
            rgba_out, w, h, rx0 + 8, ry, pw - 16, rh, 6,
            kp_ov_lerp8(24, ar, 30, 100), kp_ov_lerp8(30, ag, 30, 100), kp_ov_lerp8(40, ab, 30, 100),
            kp_ov_lerp8(16, ar, 18, 100), kp_ov_lerp8(21, ag, 18, 100), kp_ov_lerp8(29, ab, 18, 100),
            252);
        kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, ry, pw - 16, rh, 6, acc);
        kp_ov_fill_rect(rgba_out, w, h, rx0 + 10, ry + 4, 3, rh - 8, acc);
      } else {
        uint8_t br = (i & 1u) ? 17 : 14;
        uint8_t bg = (i & 1u) ? 21 : 18;
        uint8_t bb = (i & 1u) ? 29 : 25;
        kp_ov_fill_rounded_grad(rgba_out, w, h, rx0 + 8, ry, pw - 16, rh, 6,
                                br, bg, bb, br, bg, bb, 232);
      }

      /* Device status dot */
      uint32_t dot_col = !td->online ? kp_ov_rgba(220, 82, 82, 255)
                                     : (td->power_on ? acc : kp_ov_rgba(84, 96, 114, 255));
      kp_ov_fill_circle(rgba_out, w, h, rx0 + 22, ry + 13, 4, dot_col);

      char dname[40], dmeta[24];
      memcpy(dname, td->name, sizeof(dname));
      dname[sizeof(dname) - 1] = 0;
      memcpy(dmeta, td->meta, sizeof(dmeta));
      dmeta[sizeof(dmeta) - 1] = 0;

      kp_ov_draw_text(rgba_out, w, h, rx0 + 32, ry + 4, 1, 184, dname, active ? white : light);
      kp_ov_draw_text(rgba_out, w, h, rx0 + 32, ry + 15, 1, 184,
                      dmeta[0] ? dmeta : (td->online ? "ONLINE" : "OFFLINE"), muted);

      /* Right ON / OFF toggle pill */
      int pill_x = rx0 + pw - 74;
      int pill_y = ry + 5;
      int pill_w = 60;
      int pill_h = 17;
      if (td->pending) {
        kp_ov_fill_rounded_grad(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5,
                                42, 50, 64, 32, 38, 50, 250);
        kp_ov_stroke_rounded(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5, acc);
        kp_ov_draw_text_centered(rgba_out, w, h, pill_x, pill_y + 5, pill_w, 1, "...", acc);
      } else if (td->power_on) {
        kp_ov_fill_rounded_grad(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5,
                                ar, ag, ab, ar, ag, ab, 255);
        kp_ov_draw_text_centered(rgba_out, w, h, pill_x, pill_y + 5, pill_w, 1, "LIGADO", dark_fg);
      } else {
        kp_ov_fill_rounded_grad(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5,
                                26, 32, 44, 20, 25, 35, 245);
        kp_ov_stroke_rounded(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5, card_border);
        kp_ov_draw_text_centered(rgba_out, w, h, pill_x, pill_y + 5, pill_w, 1, "DESLIG", muted);
      }
    }
  }

  /* Bottom Sync / Refresh Action Row in Tuya Window */
  bool sync_sel = (right_focused && st->tuya_selected == st->tuya_total);
  if (sync_sel) {
    kp_ov_fill_rounded_grad(
        rgba_out, w, h, rx0 + 8, 272, pw - 16, 19, 5,
        kp_ov_lerp8(24, ar, 30, 100), kp_ov_lerp8(30, ag, 30, 100), kp_ov_lerp8(40, ab, 30, 100),
        kp_ov_lerp8(16, ar, 18, 100), kp_ov_lerp8(21, ag, 18, 100), kp_ov_lerp8(29, ab, 18, 100),
        252);
    kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, 272, pw - 16, 19, 5, acc);
    kp_ov_fill_rect(rgba_out, w, h, rx0 + 10, 275, 3, 13, acc);
  } else {
    kp_ov_fill_rounded_grad(rgba_out, w, h, rx0 + 8, 272, pw - 16, 19, 5,
                            20, 25, 34, 15, 19, 27, 238);
    kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, 272, pw - 16, 19, 5, card_border);
  }
  kp_ov_draw_text(rgba_out, w, h, rx0 + 18, 278, 1, 185,
                  st->tuya_busy ? "SINCRONIZANDO..." : "ATUALIZAR DISPOSITIVOS",
                  sync_sel ? white : light);
  kp_ov_draw_text_right(rgba_out, w, h, rx0 + pw - 15, 278, 1,
                        st->tuya_busy ? "..." : "Y / B",
                        (sync_sel || st->tuya_busy) ? acc : muted);

  /* Right Window Footer */
  kp_ov_fill_rect(rgba_out, w, h, rx0 + 12, 294, pw - 24, 1, card_border);
  kp_ov_draw_text(rgba_out, w, h, rx0 + 12, 299, 1, pw - 24, "^v DISP   B/<> LIGAR/DESLIG", muted);
  kp_ov_draw_text(rgba_out, w, h, rx0 + 12, 309, 1, pw - 24, "Y SYNC   L1/R1 ABAS   A SAIR", acc);
}

#endif /* KPLAYER_OVERLAY_SHARED_H */
