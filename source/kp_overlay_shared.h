#ifndef KPLAYER_OVERLAY_SHARED_H
#define KPLAYER_OVERLAY_SHARED_H

/*
 * Shared memory contract + pure-C dual-window RGBA renderer shared by:
 *   1. source/kp_overlay.c    -> libkp_overlay.so (EGL/GLES2/GLES1/SDL2 preloaded overlay)
 *   2. source/bg_miniplayer.h -> ./kplayer --bg-audio (headless daemon + /dev/fb0 fallback)
 *
 * Dual-Window Canvas: 604 x 348 pixels (1:1 crisp on R36S 640x480!)
 *   - When Tuya Smart side window is OPEN (tuya_window_open == 1):
 *       Left Window  (0..295)   : KPlayer Mini-Player (Player Controls OR Radio Menu)
 *       Transparent Gap         : 12 px (296..307)
 *       Right Window (308..603) : Tuya Smart / Smart Life (US) configured devices
 *   - When Tuya Smart side window is HIDDEN (tuya_window_open == 0):
 *       Left Window ONLY, centered horizontally at x = 154..449 (rest transparent)
 *   - When overlay_open == 0 (Toast Mode):
 *       Discreet 296 x 36 toast bar at top-left (0, 0), transparent everywhere else.
 *
 * Zero external library dependencies (standard C11 headers only).
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define KP_OV_MAGIC 0x4B504F56u /* "KPOV" */
#define KP_OV_VERSION 7u

#define KP_OV_PANEL_W 296
#define KP_OV_GAP_W 12
#define KP_OV_RIGHT_X (KP_OV_PANEL_W + KP_OV_GAP_W) /* 308 */
#define KP_OV_CARD_W (KP_OV_PANEL_W * 2 + KP_OV_GAP_W) /* 604 */
#define KP_OV_CARD_H 348
#define KP_OV_CENTER_LEFT_X ((KP_OV_CARD_W - KP_OV_PANEL_W) / 2) /* 154 */

#define KP_OV_TOAST_W 296
#define KP_OV_TOAST_H 36

#define KP_OV_ROW_COUNT 9
#define KP_OV_RADIO_VISIBLE 7
#define KP_OV_TUYA_VISIBLE 6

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
  uint32_t seq;               /* Incremented by daemon on every visual change */
  uint32_t overlay_open;      /* 0 = closed, 1 = Mini-Player menu visible */
  uint32_t paused;            /* 0 = playing, 1 = paused */
  uint32_t is_radio;          /* 0 = local track, 1 = online radio stream */
  uint32_t track_index;       /* 0-based active track/radio index */
  uint32_t track_count;       /* Total active tracks/radios */
  uint32_t volume_pct;        /* 0..100 (pure player software volume) */
  uint32_t selected_row;      /* 0..(KP_OV_ROW_COUNT-1) */
  uint32_t active_pane;       /* KP_OV_PANE_PLAYER / RADIO / TUYA */
  uint32_t tuya_window_open;  /* 0 = Tuya side window hidden, 1 = visible beside Mini-Player */
  uint32_t shuffle;           /* 0 = off, 1 = on */
  uint32_t repeat_mode;       /* 0 = off, 1 = track, 2 = queue */
  int32_t battery_pct;        /* -1 = unavailable, 0..100 */
  uint32_t pos_sec;           /* Current track position in seconds */
  uint32_t dur_sec;           /* Current track duration in seconds (0 for radio) */
  uint32_t hook_pid;          /* PID of currently attached GLES/SDL host */
  int64_t last_draw_ms;       /* Written by libkp_overlay.so on each presented frame */
  int64_t last_hook_ms;       /* Written by libkp_overlay.so on any EGL/SDL swap */
  int64_t last_input_hook_ms; /* Written by libkp_overlay.so when SDL input hook is alive */
  int64_t swallow_until_ms;   /* Brief grace window after closing menu to absorb key-up bounce */
  int64_t toast_until_ms;     /* Non-zero monotonic ms deadline for discreet track-change toast */
  uint8_t accent_r;
  uint8_t accent_g;
  uint8_t accent_b;
  uint8_t has_music_tracks;   /* 1 if local music queue has >= 1 track */
  uint8_t playing_radio_menu; /* 1 if currently playing from Radio Menu */
  uint8_t reserved[3];
  char clock_hhmm[8];         /* "HH:MM" local time */
  char title[160];            /* Current track or radio station name */
  char toast_text[128];       /* Discreet track-change banner when menu is closed */

  /* Radio Menu visible window */
  uint32_t radio_filter;        /* 0=TODAS, 1=FAVORITAS, 2=USUARIO, 3=BRASIL */
  uint32_t radio_total;         /* Total stations matching filter */
  uint32_t radio_selected;      /* 0..(radio_total + 1): stations + Refresh + Back */
  uint32_t radio_scroll;        /* Top visible station index */
  uint32_t radio_visible_count; /* 0..KP_OV_RADIO_VISIBLE */
  uint32_t radio_loading;       /* 1 while online catalog refresh is running */
  char radio_status[64];
  KpOvRadioSlot radio_slots[KP_OV_RADIO_VISIBLE];

  /* Tuya Smart Side Window visible slice */
  uint32_t tuya_linked;         /* 1 if Smart Life US account is linked */
  uint32_t tuya_total;          /* Total devices configured for Mini-Player */
  uint32_t tuya_selected;       /* 0..(tuya_total + 1): devices + Refresh + Hide */
  uint32_t tuya_scroll;         /* Top visible device index */
  uint32_t tuya_visible_count;  /* 0..KP_OV_TUYA_VISIBLE */
  uint32_t tuya_busy;           /* 1 while scan/sync is running */
  char tuya_status[64];
  KpOvTuyaSlot tuya_slots[KP_OV_TUYA_VISIBLE];
} KpOverlayShared;

static inline int64_t kp_ov_now_ms(void) {
  struct timespec ts;
  if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
  return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
}

static inline uint32_t kp_ov_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

static inline uint8_t kp_ov_lerp8(uint8_t a, uint8_t b, int num, int den) {
  if (den <= 0) return a;
  int v = (int)a + (((int)b - (int)a) * num) / den;
  if (v < 0) v = 0;
  if (v > 255) v = 255;
  return (uint8_t)v;
}

static inline void kp_ov_compute_rect(int sw, int sh, int *rx, int *ry, int *rw, int *rh) {
  int w = KP_OV_CARD_W;
  int h = KP_OV_CARD_H;
  if (sw < w + 8 || sh < h + 8) {
    int max_w = sw - 12;
    int max_h = sh - 12;
    if (max_w < 240) max_w = sw;
    if (max_h < 180) max_h = sh;
    if (w > max_w) {
      h = (h * max_w) / w;
      w = max_w;
    }
    if (h > max_h) {
      w = (w * max_h) / h;
      h = max_h;
    }
  } else if (sw >= 1200 && sh >= 700) {
    w = (KP_OV_CARD_W * 3) / 2;
    h = (KP_OV_CARD_H * 3) / 2;
  }
  *rw = w;
  *rh = h;
  *rx = (sw - w) / 2;
  *ry = (sh - h) / 2;
}

/* Compact 5x7 uppercase/ASCII bitmap font for crisp pixel rendering */
static inline void kp_ov_glyph(char ch, uint8_t rows[7]) {
  unsigned char uc = (unsigned char)ch;
  if (uc >= 'a' && uc <= 'z') uc = (unsigned char)(uc - 'a' + 'A');
  memset(rows, 0, 7);
  switch (uc) {
    case 'A': { static const uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; memcpy(rows,g,7); break; }
    case 'B': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; memcpy(rows,g,7); break; }
    case 'C': { static const uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; memcpy(rows,g,7); break; }
    case 'D': { static const uint8_t g[7]={0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; memcpy(rows,g,7); break; }
    case 'E': { static const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; memcpy(rows,g,7); break; }
    case 'F': { static const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; memcpy(rows,g,7); break; }
    case 'G': { static const uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; memcpy(rows,g,7); break; }
    case 'H': { static const uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; memcpy(rows,g,7); break; }
    case 'I': { static const uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; memcpy(rows,g,7); break; }
    case 'J': { static const uint8_t g[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; memcpy(rows,g,7); break; }
    case 'K': { static const uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; memcpy(rows,g,7); break; }
    case 'L': { static const uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; memcpy(rows,g,7); break; }
    case 'M': { static const uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; memcpy(rows,g,7); break; }
    case 'N': { static const uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; memcpy(rows,g,7); break; }
    case 'O': { static const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; memcpy(rows,g,7); break; }
    case 'P': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; memcpy(rows,g,7); break; }
    case 'Q': { static const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; memcpy(rows,g,7); break; }
    case 'R': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; memcpy(rows,g,7); break; }
    case 'S': { static const uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; memcpy(rows,g,7); break; }
    case 'T': { static const uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; memcpy(rows,g,7); break; }
    case 'U': { static const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; memcpy(rows,g,7); break; }
    case 'V': { static const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; memcpy(rows,g,7); break; }
    case 'W': { static const uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; memcpy(rows,g,7); break; }
    case 'X': { static const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; memcpy(rows,g,7); break; }
    case 'Y': { static const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; memcpy(rows,g,7); break; }
    case 'Z': { static const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; memcpy(rows,g,7); break; }
    case '0': { static const uint8_t g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; memcpy(rows,g,7); break; }
    case '1': { static const uint8_t g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; memcpy(rows,g,7); break; }
    case '2': { static const uint8_t g[7]={0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; memcpy(rows,g,7); break; }
    case '3': { static const uint8_t g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; memcpy(rows,g,7); break; }
    case '4': { static const uint8_t g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; memcpy(rows,g,7); break; }
    case '5': { static const uint8_t g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; memcpy(rows,g,7); break; }
    case '6': { static const uint8_t g[7]={0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; memcpy(rows,g,7); break; }
    case '7': { static const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; memcpy(rows,g,7); break; }
    case '8': { static const uint8_t g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; memcpy(rows,g,7); break; }
    case '9': { static const uint8_t g[7]={0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; memcpy(rows,g,7); break; }
    case '+': { static const uint8_t g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; memcpy(rows,g,7); break; }
    case '-': { static const uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; memcpy(rows,g,7); break; }
    case '/': { static const uint8_t g[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10}; memcpy(rows,g,7); break; }
    case ':': { static const uint8_t g[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00}; memcpy(rows,g,7); break; }
    case '.': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; memcpy(rows,g,7); break; }
    case ',': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x04,0x04,0x08}; memcpy(rows,g,7); break; }
    case '%': { static const uint8_t g[7]={0x19,0x19,0x02,0x04,0x08,0x13,0x13}; memcpy(rows,g,7); break; }
    case '(': { static const uint8_t g[7]={0x02,0x04,0x08,0x08,0x08,0x04,0x02}; memcpy(rows,g,7); break; }
    case ')': { static const uint8_t g[7]={0x08,0x04,0x02,0x02,0x02,0x04,0x08}; memcpy(rows,g,7); break; }
    case '[': { static const uint8_t g[7]={0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}; memcpy(rows,g,7); break; }
    case ']': { static const uint8_t g[7]={0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}; memcpy(rows,g,7); break; }
    case '>': { static const uint8_t g[7]={0x10,0x08,0x04,0x02,0x04,0x08,0x10}; memcpy(rows,g,7); break; }
    case '<': { static const uint8_t g[7]={0x02,0x04,0x08,0x10,0x08,0x04,0x02}; memcpy(rows,g,7); break; }
    case '^': { static const uint8_t g[7]={0x04,0x0A,0x11,0x00,0x00,0x00,0x00}; memcpy(rows,g,7); break; }
    case '|': { static const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x04,0x04}; memcpy(rows,g,7); break; }
    case '!': { static const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x00,0x04}; memcpy(rows,g,7); break; }
    case '?': { static const uint8_t g[7]={0x0E,0x11,0x02,0x04,0x04,0x00,0x04}; memcpy(rows,g,7); break; }
    case '_': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x00,0x1F}; memcpy(rows,g,7); break; }
    case '&': { static const uint8_t g[7]={0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}; memcpy(rows,g,7); break; }
    case '\'': { static const uint8_t g[7]={0x04,0x04,0x08,0x00,0x00,0x00,0x00}; memcpy(rows,g,7); break; }
    case '*': { static const uint8_t g[7]={0x00,0x15,0x0E,0x1F,0x0E,0x15,0x00}; memcpy(rows,g,7); break; }
    case '~': { static const uint8_t g[7]={0x00,0x00,0x08,0x15,0x02,0x00,0x00}; memcpy(rows,g,7); break; }
    case ' ': break;
    default: { static const uint8_t g[7]={0x00,0x00,0x0E,0x0E,0x0E,0x00,0x00}; memcpy(rows,g,7); break; }
  }
}

static inline char kp_ov_utf8_ascii(const char **pp) {
  const unsigned char *s = (const unsigned char *)(*pp);
  unsigned char c = s[0];
  if (c == 0) return 0;
  if (c < 0x80) {
    (*pp) += 1;
    return (char)c;
  }
  if (c == 0xC3 && s[1]) {
    unsigned char d = s[1];
    (*pp) += 2;
    switch (d) {
      case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85:
      case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: case 0xA5: return 'A';
      case 0x87: case 0xA7: return 'C';
      case 0x88: case 0x89: case 0x8A: case 0x8B:
      case 0xA8: case 0xA9: case 0xAA: case 0xAB: return 'E';
      case 0x8C: case 0x8D: case 0x8E: case 0x8F:
      case 0xAC: case 0xAD: case 0xAE: case 0xAF: return 'I';
      case 0x91: case 0xB1: return 'N';
      case 0x92: case 0x93: case 0x94: case 0x95: case 0x96:
      case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: return 'O';
      case 0x99: case 0x9A: case 0x9B: case 0x9C:
      case 0xB9: case 0xBA: case 0xBB: case 0xBC: return 'U';
      default: return ' ';
    }
  }
  if (c == 0xE2 && s[1] == 0x80 && (s[2] == 0x93 || s[2] == 0x94)) {
    (*pp) += 3;
    return '-';
  }
  if (c == 0xE2 && s[1] == 0x80 && s[2] == 0xA2) {
    (*pp) += 3;
    return '.';
  }
  if ((c & 0xE0) == 0xC0 && s[1]) (*pp) += 2;
  else if ((c & 0xF0) == 0xE0 && s[1] && s[2]) (*pp) += 3;
  else if ((c & 0xF8) == 0xF0 && s[1] && s[2] && s[3]) (*pp) += 4;
  else (*pp) += 1;
  return ' ';
}

static inline int kp_ov_text_width(const char *text, int scale) {
  if (!text || !text[0]) return 0;
  int chars = 0;
  const char *p = text;
  while (*p) {
    (void)kp_ov_utf8_ascii(&p);
    chars++;
  }
  if (chars <= 0) return 0;
  return chars * (6 * scale) - scale;
}

static inline void kp_ov_fill_rect(uint32_t *buf, int w, int h, int x, int y,
                                   int rw, int rh, uint32_t col) {
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + rw;
  int y1 = y + rh;
  if (x1 > w) x1 = w;
  if (y1 > h) y1 = h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = buf + (size_t)yy * (size_t)w;
    for (int xx = x0; xx < x1; xx++) row[xx] = col;
  }
}

static inline bool kp_ov_in_rounded(int px, int py, int rw, int rh, int r) {
  if (px < 0 || py < 0 || px >= rw || py >= rh) return false;
  if (r <= 0) return true;
  int dx = 0, dy = 0;
  if (px < r) dx = r - px;
  else if (px >= rw - r) dx = px - (rw - r - 1);
  if (py < r) dy = r - py;
  else if (py >= rh - r) dy = py - (rh - r - 1);
  if (dx == 0 || dy == 0) return true;
  return (dx * dx + dy * dy) <= (r * r);
}

static inline void kp_ov_fill_rounded_grad(uint32_t *buf, int w, int h,
                                           int x, int y, int rw, int rh, int r,
                                           uint8_t r0, uint8_t g0, uint8_t b0,
                                           uint8_t r1, uint8_t g1, uint8_t b1,
                                           uint8_t a) {
  if (rw <= 0 || rh <= 0) return;
  for (int py = 0; py < rh; py++) {
    int yy = y + py;
    if (yy < 0 || yy >= h) continue;
    uint32_t col = kp_ov_rgba(
        kp_ov_lerp8(r0, r1, py, rh > 1 ? rh - 1 : 1),
        kp_ov_lerp8(g0, g1, py, rh > 1 ? rh - 1 : 1),
        kp_ov_lerp8(b0, b1, py, rh > 1 ? rh - 1 : 1),
        a);
    uint32_t *row = buf + (size_t)yy * (size_t)w;
    for (int px = 0; px < rw; px++) {
      int xx = x + px;
      if (xx < 0 || xx >= w) continue;
      if (kp_ov_in_rounded(px, py, rw, rh, r)) row[xx] = col;
    }
  }
}

static inline void kp_ov_stroke_rounded(uint32_t *buf, int w, int h,
                                        int x, int y, int rw, int rh, int r,
                                        uint32_t col) {
  if (rw <= 2 || rh <= 2) return;
  for (int py = 0; py < rh; py++) {
    int yy = y + py;
    if (yy < 0 || yy >= h) continue;
    uint32_t *row = buf + (size_t)yy * (size_t)w;
    for (int px = 0; px < rw; px++) {
      int xx = x + px;
      if (xx < 0 || xx >= w) continue;
      if (!kp_ov_in_rounded(px, py, rw, rh, r)) continue;
      bool inner = kp_ov_in_rounded(px - 1, py - 1, rw - 2, rh - 2, r > 1 ? r - 1 : 0);
      if (!inner) row[xx] = col;
    }
  }
}

static inline void kp_ov_draw_text(uint32_t *buf, int w, int h, int x, int y,
                                   int scale, int max_w, const char *text, uint32_t col) {
  if (!text) return;
  int cx = x;
  int limit_x = (max_w > 0) ? (x + max_w) : w;
  const char *p = text;
  while (*p) {
    char ch = kp_ov_utf8_ascii(&p);
    if (cx + 5 * scale > limit_x) break;
    uint8_t rows[7];
    kp_ov_glyph(ch, rows);
    for (int gy = 0; gy < 7; gy++) {
      uint8_t bits = rows[gy];
      for (int gx = 0; gx < 5; gx++) {
        if (bits & (1u << (4 - gx))) {
          kp_ov_fill_rect(buf, w, h, cx + gx * scale, y + gy * scale, scale, scale, col);
        }
      }
    }
    cx += 6 * scale;
  }
}

static inline void kp_ov_draw_text_right(uint32_t *buf, int w, int h, int right_x,
                                         int y, int scale, const char *text, uint32_t col) {
  int tw = kp_ov_text_width(text, scale);
  kp_ov_draw_text(buf, w, h, right_x - tw, y, scale, tw + 2, text, col);
}

static inline void kp_ov_draw_text_centered(uint32_t *buf, int w, int h, int box_x,
                                            int y, int box_w, int scale,
                                            const char *text, uint32_t col) {
  int tw = kp_ov_text_width(text, scale);
  int tx = box_x + (box_w - tw) / 2;
  if (tx < box_x) tx = box_x;
  kp_ov_draw_text(buf, w, h, tx, y, scale, box_w, text, col);
}

static inline void kp_ov_fmt_time(uint32_t sec, char *out, size_t cap) {
  uint32_t m = sec / 60u;
  uint32_t s = sec % 60u;
  if (m > 99u) m = 99u;
  snprintf(out, cap, "%u:%02u", (unsigned)m, (unsigned)s);
}

/* Render Toast OR Single-Window (Tuya hidden) OR Dual-Window (Player/Radio + Tuya Smart) */
static inline void kp_ov_render_rgba(const KpOverlayShared *st, uint32_t *rgba_out) {
  if (!st || !rgba_out) return;
  const int w = KP_OV_CARD_W;
  const int h = KP_OV_CARD_H;
  const int pw = KP_OV_PANEL_W;
  memset(rgba_out, 0, (size_t)w * (size_t)h * sizeof(uint32_t));

  uint8_t ar = st->accent_r;
  uint8_t ag = st->accent_g;
  uint8_t ab = st->accent_b;
  if (ar == 0 && ag == 0 && ab == 0) {
    ar = 0x1d;
    ag = 0xb9;
    ab = 0x54;
  }

  uint32_t acc = kp_ov_rgba(ar, ag, ab, 255);
  uint32_t acc_dim = kp_ov_rgba(kp_ov_lerp8(24, ar, 45, 100),
                                kp_ov_lerp8(30, ag, 45, 100),
                                kp_ov_lerp8(40, ab, 45, 100), 255);
  uint32_t white = kp_ov_rgba(244, 248, 255, 255);
  uint32_t light = kp_ov_rgba(204, 214, 228, 255);
  uint32_t muted = kp_ov_rgba(126, 140, 160, 255);
  uint32_t border = kp_ov_rgba(58, 70, 90, 255);
  uint32_t card_border = kp_ov_rgba(40, 48, 64, 255);
  uint32_t dark_fg = kp_ov_rgba(10, 14, 18, 255);
  uint32_t on_green = kp_ov_rgba(34, 197, 94, 255);
  uint32_t off_pill = kp_ov_rgba(42, 50, 66, 255);
  uint32_t warn_col = kp_ov_rgba(245, 158, 11, 255);

  /* ==================== TOAST MODE (Menu closed, brief track banner) ==================== */
  if (!st->overlay_open) {
    const int tw = KP_OV_TOAST_W;
    const int th = KP_OV_TOAST_H;
    kp_ov_fill_rounded_grad(rgba_out, w, h, 0, 0, tw, th, 9,
                            16, 20, 29, 10, 13, 19, 240);
    kp_ov_stroke_rounded(rgba_out, w, h, 0, 0, tw, th, 9, acc);
    kp_ov_fill_rect(rgba_out, w, h, 8, 8, 3, th - 16, acc);

    char tbuf[128];
    memcpy(tbuf, st->toast_text, sizeof(tbuf));
    tbuf[sizeof(tbuf) - 1] = 0;
    if (!tbuf[0]) {
      memcpy(tbuf, st->title, sizeof(tbuf) - 1);
      tbuf[sizeof(tbuf) - 1] = 0;
    }
    kp_ov_draw_text(rgba_out, w, h, 17, 7, 1, tw - 76,
                    st->is_radio ? "KPLAYER RADIO" : "KPLAYER TOCANDO", acc);
    char vbuf[16];
    snprintf(vbuf, sizeof(vbuf), "VOL %u%%", (unsigned)st->volume_pct);
    kp_ov_draw_text_right(rgba_out, w, h, tw - 10, 7, 1, vbuf, muted);
    kp_ov_draw_text(rgba_out, w, h, 17, 20, 1, tw - 26,
                    tbuf[0] ? tbuf : "KPlayer Mini-Player", white);
    return;
  }

  unsigned int pane = (unsigned int)st->active_pane;
  if (pane > KP_OV_PANE_TUYA) pane = KP_OV_PANE_PLAYER;
  bool tuya_open = (st->tuya_window_open != 0u);
  if (!tuya_open && pane == KP_OV_PANE_TUYA) {
    pane = KP_OV_PANE_PLAYER;
  }
  bool left_focused = (pane != KP_OV_PANE_TUYA);
  bool right_focused = (tuya_open && pane == KP_OV_PANE_TUYA);
  bool in_radio = (pane == KP_OV_PANE_RADIO);

  /* Center left window cleanly when Tuya Smart side window is hidden */
  const int lx = tuya_open ? 0 : KP_OV_CENTER_LEFT_X;

  unsigned int sel = (unsigned int)st->selected_row;
  if (sel >= KP_OV_ROW_COUNT) sel = 0;

  /* ==================== LEFT WINDOW: MINI-PLAYER (PLAYER / RADIO) ==================== */
  kp_ov_fill_rounded_grad(rgba_out, w, h, lx, 0, pw, h, 12,
                          16, 20, 29, 9, 12, 18, 244);
  kp_ov_stroke_rounded(rgba_out, w, h, lx, 0, pw, h, 12, left_focused ? acc : border);

  /* Left window header */
  kp_ov_fill_rounded_grad(rgba_out, w, h, lx + 1, 1, pw - 2, 33, 11,
                          24, 30, 42, 16, 20, 29, 250);
  kp_ov_fill_rect(rgba_out, w, h, lx + 12, 1, pw - 24, 3, left_focused ? acc : acc_dim);
  kp_ov_fill_rect(rgba_out, w, h, lx + 1, 33, pw - 2, 1, card_border);

  /* Left brand badge */
  kp_ov_fill_rounded_grad(rgba_out, w, h, lx + 10, 8, 19, 19, 5, ar, ag, ab, ar, ag, ab, 255);
  kp_ov_draw_text(rgba_out, w, h, lx + 17, 14, 1, 10, in_radio ? "R" : "K", dark_fg);
  kp_ov_draw_text(rgba_out, w, h, lx + 35, 9, 1, 155,
                  in_radio ? "MENU DE RADIO" : "KPLAYER", white);
  kp_ov_draw_text(rgba_out, w, h, lx + 35, 20, 1, 155,
                  in_radio ? "ESTACOES ONLINE" : "MINI-PLAYER", acc);

  /* Telemetry right side (clock + battery) */
  char tele[32] = "";
  char clk[8];
  memcpy(clk, st->clock_hhmm, sizeof(clk));
  clk[sizeof(clk) - 1] = 0;
  if (clk[0] && st->battery_pct >= 0) {
    snprintf(tele, sizeof(tele), "%s %d%%", clk, (int)st->battery_pct);
  } else if (clk[0]) {
    snprintf(tele, sizeof(tele), "%s", clk);
  } else if (st->battery_pct >= 0) {
    snprintf(tele, sizeof(tele), "BAT %d%%", (int)st->battery_pct);
  }
  if (tele[0]) {
    kp_ov_draw_text_right(rgba_out, w, h, lx + pw - 11, 14, 1, tele, muted);
  }

  if (in_radio) {
    /* ---------- LEFT WINDOW CONTENT: RADIO SUBMENU (MENU-ONLY) ---------- */
    static const char *const rfilters[4] = {
        "< TODAS >", "< FAVORITAS >", "< USUARIO >", "< BRASIL >"};
    unsigned int rf = (unsigned int)st->radio_filter;
    if (rf > 3u) rf = 0u;

    kp_ov_fill_rounded_grad(rgba_out, w, h, lx + 8, 40, pw - 16, 20, 6,
                            19, 24, 33, 14, 18, 26, 246);
    kp_ov_stroke_rounded(rgba_out, w, h, lx + 8, 40, pw - 16, 20, 6, card_border);
    kp_ov_draw_text(rgba_out, w, h, lx + 15, 47, 1, 145, rfilters[rf], acc);
    char rcnt[28];
    unsigned int rtot = (unsigned int)st->radio_total;
    unsigned int rsel = (unsigned int)st->radio_selected;
    if (st->radio_loading) {
      snprintf(rcnt, sizeof(rcnt), "BUSCANDO...");
    } else if (rtot > 0u) {
      unsigned int disp_i = (rsel < rtot) ? (rsel + 1u) : rtot;
      snprintf(rcnt, sizeof(rcnt), "%u/%u EST.", disp_i, rtot);
    } else {
      snprintf(rcnt, sizeof(rcnt), "0 EST.");
    }
    kp_ov_draw_text_right(rgba_out, w, h, lx + pw - 15, 47, 1, rcnt,
                          st->radio_loading ? acc : muted);

    unsigned int rvis = (unsigned int)st->radio_visible_count;
    if (rvis > KP_OV_RADIO_VISIBLE) rvis = KP_OV_RADIO_VISIBLE;

    if (rvis == 0u) {
      kp_ov_fill_rounded_grad(rgba_out, w, h, lx + 8, 66, pw - 16, 178, 7,
                              18, 22, 31, 13, 16, 23, 240);
      kp_ov_stroke_rounded(rgba_out, w, h, lx + 8, 66, pw - 16, 178, 7, card_border);
      if (st->radio_loading) {
        kp_ov_draw_text_centered(rgba_out, w, h, lx + 12, 132, pw - 24, 1,
                                 "BUSCANDO ESTACOES ONLINE...", acc);
        kp_ov_draw_text_centered(rgba_out, w, h, lx + 12, 152, pw - 24, 1,
                                 "AGUARDE UM INSTANTE", muted);
      } else {
        kp_ov_draw_text_centered(rgba_out, w, h, lx + 12, 114, pw - 24, 1,
                                 "NENHUMA RADIO NESTA ABA", white);
        kp_ov_draw_text_centered(rgba_out, w, h, lx + 12, 136, pw - 24, 1,
                                 "SELECIONE ATUALIZAR ABAIXO", acc);
        kp_ov_draw_text_centered(rgba_out, w, h, lx + 12, 156, pw - 24, 1,
                                 "USE <> P/ TROCAR O FILTRO", muted);
        kp_ov_draw_text_centered(rgba_out, w, h, lx + 12, 176, pw - 24, 1,
                                 "OU FAVORITE NO APP KPLAYER", muted);
      }
    } else {
      for (unsigned int i = 0; i < rvis; i++) {
        int ry = 65 + (int)i * 26;
        int rh = 23;
        unsigned int abs_idx = (unsigned int)st->radio_scroll + i;
        bool active = (abs_idx == rsel);
        const KpOvRadioSlot *rs = &st->radio_slots[i];

        if (active) {
          kp_ov_fill_rounded_grad(
              rgba_out, w, h, lx + 8, ry, pw - 16, rh, 6,
              kp_ov_lerp8(24, ar, 30, 100), kp_ov_lerp8(30, ag, 30, 100), kp_ov_lerp8(40, ab, 30, 100),
              kp_ov_lerp8(16, ar, 18, 100), kp_ov_lerp8(21, ag, 18, 100), kp_ov_lerp8(29, ab, 18, 100),
              252);
          kp_ov_stroke_rounded(rgba_out, w, h, lx + 8, ry, pw - 16, rh, 6, acc);
          kp_ov_fill_rect(rgba_out, w, h, lx + 10, ry + 4, 3, rh - 8, acc);
        } else {
          uint8_t br = (i & 1u) ? 17 : 14;
          uint8_t bg = (i & 1u) ? 21 : 18;
          uint8_t bb = (i & 1u) ? 29 : 25;
          kp_ov_fill_rounded_grad(rgba_out, w, h, lx + 8, ry, pw - 16, rh, 6,
                                  br, bg, bb, br, bg, bb, 232);
        }

        kp_ov_draw_text(rgba_out, w, h, lx + 17, ry + 8, 1, 10,
                        rs->is_playing ? ">" : "~",
                        rs->is_playing ? acc : (active ? white : muted));

        char rname[48];
        memcpy(rname, rs->name, sizeof(rname));
        rname[sizeof(rname) - 1] = 0;
        kp_ov_draw_text(rgba_out, w, h, lx + 27, ry + 8, 1, 198, rname,
                        active ? white : (rs->is_playing ? acc : light));

        char rtag[16];
        if (rs->is_playing) {
          snprintf(rtag, sizeof(rtag), "NO AR");
        } else {
          memcpy(rtag, rs->tag, sizeof(rtag));
          rtag[sizeof(rtag) - 1] = 0;
        }
        kp_ov_draw_text_right(rgba_out, w, h, lx + pw - 15, ry + 8, 1,
                              rtag[0] ? rtag : "WEB",
                              (rs->is_playing || active) ? acc : muted);
      }
    }

    /* Action Row 1: Refresh online stations */
    bool ref_sel = (rsel == rtot);
    int ract1_y = 250;
    kp_ov_fill_rounded_grad(
        rgba_out, w, h, lx + 8, ract1_y, pw - 16, 22, 6,
        ref_sel ? kp_ov_lerp8(24, ar, 30, 100) : 18,
        ref_sel ? kp_ov_lerp8(30, ag, 30, 100) : 23,
        ref_sel ? kp_ov_lerp8(40, ab, 30, 100) : 32,
        ref_sel ? kp_ov_lerp8(16, ar, 18, 100) : 14,
        ref_sel ? kp_ov_lerp8(21, ag, 18, 100) : 18,
        ref_sel ? kp_ov_lerp8(29, ab, 18, 100) : 26,
        246);
    kp_ov_stroke_rounded(rgba_out, w, h, lx + 8, ract1_y, pw - 16, 22, 6,
                         ref_sel ? acc : card_border);
    if (ref_sel) kp_ov_fill_rect(rgba_out, w, h, lx + 10, ract1_y + 4, 3, 14, acc);
    kp_ov_draw_text_centered(rgba_out, w, h, lx + 12, ract1_y + 7, pw - 24, 1,
                             st->radio_loading ? "BUSCANDO ESTACOES..." : "ATUALIZAR RADIOS ONLINE",
                             ref_sel ? white : acc);

    /* Action Row 2: Back to Player menu */
    bool back_sel = (rsel == rtot + 1u);
    int ract2_y = 276;
    kp_ov_fill_rounded_grad(
        rgba_out, w, h, lx + 8, ract2_y, pw - 16, 22, 6,
        back_sel ? kp_ov_lerp8(24, ar, 30, 100) : 15,
        back_sel ? kp_ov_lerp8(30, ag, 30, 100) : 19,
        back_sel ? kp_ov_lerp8(40, ab, 30, 100) : 27,
        back_sel ? kp_ov_lerp8(16, ar, 18, 100) : 12,
        back_sel ? kp_ov_lerp8(21, ag, 18, 100) : 15,
        back_sel ? kp_ov_lerp8(29, ab, 18, 100) : 22,
        246);
    kp_ov_stroke_rounded(rgba_out, w, h, lx + 8, ract2_y, pw - 16, 22, 6,
                         back_sel ? acc : card_border);
    if (back_sel) kp_ov_fill_rect(rgba_out, w, h, lx + 10, ract2_y + 4, 3, 14, acc);
    kp_ov_draw_text_centered(rgba_out, w, h, lx + 12, ract2_y + 7, pw - 24, 1,
                             "< VOLTAR AO PLAYER", back_sel ? white : light);

    char rstat[64];
    memcpy(rstat, st->radio_status, sizeof(rstat));
    rstat[sizeof(rstat) - 1] = 0;
    kp_ov_draw_text(rgba_out, w, h, lx + 12, 303, 1, pw - 24,
                    rstat[0] ? rstat : "ESCOLHA UMA ESTACAO E APERTE B",
                    rstat[0] ? acc : muted);

    kp_ov_fill_rect(rgba_out, w, h, lx + 12, 316, pw - 24, 1, card_border);
    kp_ov_draw_text(rgba_out, w, h, lx + 12, 322, 1, pw - 24, "^v RADIO   <> FILTRO   B OUVIR", muted);
    kp_ov_draw_text(rgba_out, w, h, lx + 12, 334, 1, pw - 24, "A VOLTAR AO PLAYER   L3+R3 FECHAR", acc);
  } else {
    /* ---------- LEFT WINDOW CONTENT: PLAYER CONTROLS (9 MENU ROWS) ---------- */
    kp_ov_fill_rounded_grad(rgba_out, w, h, lx + 8, 40, pw - 16, 46, 7,
                            19, 24, 33, 13, 17, 24, 246);
    kp_ov_stroke_rounded(rgba_out, w, h, lx + 8, 40, pw - 16, 46, 7, card_border);

    if (!st->paused) {
      kp_ov_fill_rect(rgba_out, w, h, lx + 15, 55, 3, 10, acc);
      kp_ov_fill_rect(rgba_out, w, h, lx + 20, 49, 3, 16, acc);
      kp_ov_fill_rect(rgba_out, w, h, lx + 25, 53, 3, 12, acc);
    } else {
      kp_ov_fill_rect(rgba_out, w, h, lx + 16, 50, 4, 14, muted);
      kp_ov_fill_rect(rgba_out, w, h, lx + 23, 50, 4, 14, muted);
    }

    unsigned int tc = (unsigned int)st->track_count;
    unsigned int ti = (tc > 0) ? ((unsigned int)st->track_index + 1u) : 0u;
    char status_left[64], status_right[32];
    snprintf(status_left, sizeof(status_left), "%s",
             st->paused ? "PAUSADO" : "TOCANDO AGORA");
    snprintf(status_right, sizeof(status_right), "%s %u/%u",
             st->is_radio ? "RADIO" : "FAIXA", ti, tc);
    kp_ov_draw_text(rgba_out, w, h, lx + 35, 45, 1, 140, status_left, st->paused ? muted : acc);
    kp_ov_draw_text_right(rgba_out, w, h, lx + pw - 15, 45, 1, status_right, muted);

    char title_copy[160];
    memcpy(title_copy, st->title, sizeof(title_copy));
    title_copy[sizeof(title_copy) - 1] = 0;
    const char *tname = title_copy[0] ? title_copy : "Nenhuma faixa disponivel";
    kp_ov_draw_text(rgba_out, w, h, lx + 35, 57, 1, pw - 50, tname, white);

    int pbar_x = lx + 16;
    int pbar_y = 72;
    int pbar_w = pw - 108;
    kp_ov_fill_rect(rgba_out, w, h, pbar_x, pbar_y + 2, pbar_w, 4, kp_ov_rgba(36, 44, 58, 255));
    if (st->is_radio) {
      kp_ov_fill_rect(rgba_out, w, h, pbar_x, pbar_y + 2, pbar_w, 4, acc);
      kp_ov_draw_text_right(rgba_out, w, h, lx + pw - 15, pbar_y, 1, "AO VIVO", acc);
    } else {
      uint32_t ps = st->pos_sec;
      uint32_t ds = st->dur_sec;
      int fill_w = (ds > 0u) ? (int)(((uint64_t)pbar_w * (ps > ds ? ds : ps)) / ds) : 0;
      if (fill_w > 0) kp_ov_fill_rect(rgba_out, w, h, pbar_x, pbar_y + 2, fill_w, 4, acc);
      char t1[16], t2[16], tpair[36];
      kp_ov_fmt_time(ps, t1, sizeof(t1));
      kp_ov_fmt_time(ds, t2, sizeof(t2));
      snprintf(tpair, sizeof(tpair), "%s/%s", t1, t2);
      kp_ov_draw_text_right(rgba_out, w, h, lx + pw - 15, pbar_y, 1, tpair, muted);
    }

    int vol = (int)st->volume_pct;
    if (vol < 0) vol = 0;
    if (vol > 100) vol = 100;

    char vol_val[24];
    if (vol == 0) {
      snprintf(vol_val, sizeof(vol_val), "< MUDO >");
    } else {
      snprintf(vol_val, sizeof(vol_val), "< %d%% >", vol);
    }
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

    const char *tuya_row_val = tuya_open ? "ABERTO >" : "OCULTO >";

    const char *row_labels[KP_OV_ROW_COUNT] = {
        "TOCAR / PAUSAR",
        st->is_radio ? "PROXIMA RADIO" : "PROXIMA MUSICA",
        st->is_radio ? "VOLTAR RADIO" : "VOLTAR MUSICA",
        "VOLUME DO PLAYER",
        "MODO ALEATORIO",
        "REPETIR",
        "MENU DE RADIO",
        "TUYA SMART",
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
        tuya_row_val,
        "L3+R3",
    };

    for (unsigned int i = 0; i < KP_OV_ROW_COUNT; i++) {
      int ry = 92 + (int)i * 24;
      int rh = 21;
      bool active = (left_focused && i == sel);

      if (active) {
        kp_ov_fill_rounded_grad(
            rgba_out, w, h, lx + 8, ry, pw - 16, rh, 6,
            kp_ov_lerp8(24, ar, 30, 100), kp_ov_lerp8(30, ag, 30, 100), kp_ov_lerp8(40, ab, 30, 100),
            kp_ov_lerp8(16, ar, 18, 100), kp_ov_lerp8(21, ag, 18, 100), kp_ov_lerp8(29, ab, 18, 100),
            252);
        kp_ov_stroke_rounded(rgba_out, w, h, lx + 8, ry, pw - 16, rh, 6, acc);
        kp_ov_fill_rect(rgba_out, w, h, lx + 10, ry + 4, 3, rh - 8, acc);
      } else {
        uint8_t br = (i & 1u) ? 17 : 14;
        uint8_t bg = (i & 1u) ? 21 : 18;
        uint8_t bb = (i & 1u) ? 29 : 25;
        kp_ov_fill_rounded_grad(rgba_out, w, h, lx + 8, ry, pw - 16, rh, 6,
                                br, bg, bb, br, bg, bb, 232);
      }

      bool highlight_val = active ||
                           (i == 0 && !st->paused) ||
                           (i == 4 && st->shuffle) ||
                           (i == 5 && st->repeat_mode != 0) ||
                           (i == 6 && st->playing_radio_menu) ||
                           (i == 7 && tuya_open);
      uint32_t fg = active ? white : light;
      uint32_t vcol = highlight_val ? acc : muted;

      kp_ov_draw_text(rgba_out, w, h, lx + 18, ry + (i == 3 ? 4 : 7), 1, 175, row_labels[i], fg);
      kp_ov_draw_text_right(rgba_out, w, h, lx + pw - 15, ry + (i == 3 ? 4 : 7), 1, row_vals[i], vcol);

      if (i == 3) {
        int bx = lx + 18;
        int by = ry + 15;
        int bw = pw - 36;
        int fill = (bw * vol) / 100;
        kp_ov_fill_rect(rgba_out, w, h, bx, by, bw, 3, kp_ov_rgba(38, 46, 62, 255));
        if (fill > 0) kp_ov_fill_rect(rgba_out, w, h, bx, by, fill, 3, acc);
      }
    }

    kp_ov_fill_rect(rgba_out, w, h, lx + 12, 313, pw - 24, 1, card_border);
    kp_ov_draw_text(rgba_out, w, h, lx + 12, 320, 1, pw - 24, "^v MENU   <> AJUSTAR   B OK", muted);
    kp_ov_draw_text(rgba_out, w, h, lx + 12, 333, 1, pw - 24, "A OCULTAR   L3+R3 FECHAR", acc);
  }

  /* ==================== RIGHT WINDOW: TUYA SMART SIDE WINDOW ==================== */
  if (!tuya_open) {
    return;
  }

  const int rx0 = KP_OV_RIGHT_X;
  kp_ov_fill_rounded_grad(rgba_out, w, h, rx0, 0, pw, h, 12,
                          16, 20, 29, 9, 12, 18, 244);
  kp_ov_stroke_rounded(rgba_out, w, h, rx0, 0, pw, h, 12, right_focused ? acc : border);

  /* Right window header */
  kp_ov_fill_rounded_grad(rgba_out, w, h, rx0 + 1, 1, pw - 2, 33, 11,
                          24, 30, 42, 16, 20, 29, 250);
  kp_ov_fill_rect(rgba_out, w, h, rx0 + 12, 1, pw - 24, 3, right_focused ? acc : acc_dim);
  kp_ov_fill_rect(rgba_out, w, h, rx0 + 1, 33, pw - 2, 1, card_border);

  kp_ov_fill_rounded_grad(rgba_out, w, h, rx0 + 10, 8, 19, 19, 5,
                          right_focused ? ar : 36, right_focused ? ag : 44, right_focused ? ab : 60,
                          right_focused ? ar : 28, right_focused ? ag : 34, right_focused ? ab : 48,
                          255);
  kp_ov_draw_text(rgba_out, w, h, rx0 + 17, 14, 1, 10, "T", right_focused ? dark_fg : acc);
  kp_ov_draw_text(rgba_out, w, h, rx0 + 35, 9, 1, 150, "TUYA SMART", white);
  kp_ov_draw_text(rgba_out, w, h, rx0 + 35, 20, 1, 160, "SMART LIFE (US)",
                  right_focused ? acc : muted);

  char tcnt_lbl[20];
  unsigned int ttot = (unsigned int)st->tuya_total;
  snprintf(tcnt_lbl, sizeof(tcnt_lbl), "%u DISP.", ttot);
  kp_ov_draw_text_right(rgba_out, w, h, rx0 + pw - 11, 14, 1, tcnt_lbl,
                        st->tuya_linked ? acc : muted);

  /* Status banner */
  kp_ov_fill_rounded_grad(rgba_out, w, h, rx0 + 8, 40, pw - 16, 20, 6,
                          19, 24, 33, 14, 18, 26, 246);
  kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, 40, pw - 16, 20, 6, card_border);
  char tstat[64];
  memcpy(tstat, st->tuya_status, sizeof(tstat));
  tstat[sizeof(tstat) - 1] = 0;
  const char *tstat_msg = tstat[0] ? tstat
                          : st->tuya_busy ? "SINCRONIZANDO SMART LIFE..."
                          : !st->tuya_linked ? "CONECTE NO KPLAYER > CASA SMART"
                          : ttot > 0u ? "B LIGAR/DESLIGAR DISPOSITIVO"
                          : "NENHUM DISPOSITIVO CONFIGURADO";
  kp_ov_draw_text(rgba_out, w, h, rx0 + 15, 47, 1, pw - 30, tstat_msg,
                  st->tuya_busy ? warn_col : (st->tuya_linked ? acc : muted));

  unsigned int tvis = (unsigned int)st->tuya_visible_count;
  if (tvis > KP_OV_TUYA_VISIBLE) tvis = KP_OV_TUYA_VISIBLE;
  unsigned int tsel = (unsigned int)st->tuya_selected;

  if (tvis == 0u) {
    kp_ov_fill_rounded_grad(rgba_out, w, h, rx0 + 8, 66, pw - 16, 170, 7,
                            18, 22, 31, 13, 16, 23, 240);
    kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, 66, pw - 16, 170, 7, card_border);
    if (!st->tuya_linked) {
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 108, pw - 24, 1,
                               "CONTA SMART LIFE NAO CONECTADA", white);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 130, pw - 24, 1,
                               "ABRA KPLAYER > CASA SMART", acc);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 150, pw - 24, 1,
                               "E FACA LOGIN POR QR CODE (US)", muted);
    } else {
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 114, pw - 24, 1,
                               "NENHUM DISPOSITIVO VISIVEL", white);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 136, pw - 24, 1,
                               "SELECIONE ATUALIZAR ABAIXO", acc);
      kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, 156, pw - 24, 1,
                               "OU ATIVE EM CASA SMART", muted);
    }
  } else {
    for (unsigned int i = 0; i < tvis; i++) {
      int ry = 65 + (int)i * 28;
      int rh = 25;
      unsigned int abs_idx = (unsigned int)st->tuya_scroll + i;
      bool active = (right_focused && abs_idx == tsel);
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

      /* Power status indicator bar */
      uint32_t dot_col = td->pending ? warn_col : (td->power_on ? on_green : muted);
      kp_ov_fill_rect(rgba_out, w, h, rx0 + 17, ry + 7, 4, 11, dot_col);

      char dname[40];
      memcpy(dname, td->name, sizeof(dname));
      dname[sizeof(dname) - 1] = 0;
      kp_ov_draw_text(rgba_out, w, h, rx0 + 26, ry + 5, 1, 186, dname, active ? white : light);

      char dmeta[24];
      memcpy(dmeta, td->meta, sizeof(dmeta));
      dmeta[sizeof(dmeta) - 1] = 0;
      kp_ov_draw_text(rgba_out, w, h, rx0 + 26, ry + 15, 1, 180,
                      dmeta[0] ? dmeta : (td->online ? "ONLINE" : "OFFLINE"), muted);

      /* ON / OFF pill */
      int pill_w = 56;
      int pill_x = rx0 + pw - 14 - pill_w;
      int pill_y = ry + 5;
      int pill_h = 15;
      if (td->pending) {
        kp_ov_fill_rounded_grad(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5,
                                217, 119, 6, 180, 83, 9, 255);
        kp_ov_draw_text_centered(rgba_out, w, h, pill_x, pill_y + 4, pill_w, 1, "...", white);
      } else if (td->power_on) {
        kp_ov_fill_rounded_grad(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5,
                                22, 163, 74, 21, 128, 61, 255);
        kp_ov_draw_text_centered(rgba_out, w, h, pill_x, pill_y + 4, pill_w, 1, "LIGADO", white);
      } else {
        kp_ov_fill_rounded_grad(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5,
                                36, 44, 58, 28, 34, 46, 255);
        kp_ov_stroke_rounded(rgba_out, w, h, pill_x, pill_y, pill_w, pill_h, 5, off_pill);
        kp_ov_draw_text_centered(rgba_out, w, h, pill_x, pill_y + 4, pill_w, 1, "DESLIG", muted);
      }
    }
  }

  /* Tuya Action Row 1: Refresh devices */
  bool ref_active = (right_focused && tsel == ttot);
  int tact1_y = 246;
  kp_ov_fill_rounded_grad(
      rgba_out, w, h, rx0 + 8, tact1_y, pw - 16, 24, 6,
      ref_active ? kp_ov_lerp8(24, ar, 30, 100) : 18,
      ref_active ? kp_ov_lerp8(30, ag, 30, 100) : 23,
      ref_active ? kp_ov_lerp8(40, ab, 30, 100) : 32,
      ref_active ? kp_ov_lerp8(16, ar, 18, 100) : 14,
      ref_active ? kp_ov_lerp8(21, ag, 18, 100) : 18,
      ref_active ? kp_ov_lerp8(29, ab, 18, 100) : 26,
      246);
  kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, tact1_y, pw - 16, 24, 6,
                       ref_active ? acc : card_border);
  if (ref_active) kp_ov_fill_rect(rgba_out, w, h, rx0 + 10, tact1_y + 4, 3, 16, acc);
  kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, tact1_y + 8, pw - 24, 1,
                           st->tuya_busy ? "ATUALIZANDO..." : "ATUALIZAR DISPOSITIVOS",
                           ref_active ? white : acc);

  /* Tuya Action Row 2: Hide Tuya Smart side window separately (Mini-Player only) */
  bool hide_active = (right_focused && tsel == ttot + 1u);
  int tact2_y = 276;
  kp_ov_fill_rounded_grad(
      rgba_out, w, h, rx0 + 8, tact2_y, pw - 16, 24, 6,
      hide_active ? kp_ov_lerp8(24, ar, 30, 100) : 15,
      hide_active ? kp_ov_lerp8(30, ag, 30, 100) : 19,
      hide_active ? kp_ov_lerp8(40, ab, 30, 100) : 27,
      hide_active ? kp_ov_lerp8(16, ar, 18, 100) : 12,
      hide_active ? kp_ov_lerp8(21, ag, 18, 100) : 15,
      hide_active ? kp_ov_lerp8(29, ab, 18, 100) : 22,
      246);
  kp_ov_stroke_rounded(rgba_out, w, h, rx0 + 8, tact2_y, pw - 16, 24, 6,
                       hide_active ? acc : card_border);
  if (hide_active) kp_ov_fill_rect(rgba_out, w, h, rx0 + 10, tact2_y + 4, 3, 16, acc);
  kp_ov_draw_text_centered(rgba_out, w, h, rx0 + 12, tact2_y + 8, pw - 24, 1,
                           "OCULTAR TUYA SMART", hide_active ? white : light);

  kp_ov_fill_rect(rgba_out, w, h, rx0 + 12, 313, pw - 24, 1, card_border);
  kp_ov_draw_text(rgba_out, w, h, rx0 + 12, 320, 1, pw - 24, "^v DISP.   B LIGAR / DESLIGAR", muted);
  kp_ov_draw_text(rgba_out, w, h, rx0 + 12, 333, 1, pw - 24, "A VOLTAR AO PLAYER", acc);
}

#endif /* KPLAYER_OVERLAY_SHARED_H */
