#ifndef KPLAYER_BG_MINIPLAYER_H
#define KPLAYER_BG_MINIPLAYER_H

/*
 * KPlayer R36S Headless Background Audio + Native KPlayer Mini-Player (v2.1.7)
 *
 * Runs as `./kplayer --bg-audio <handoff.json> [game_pid]` without a video window.
 * Uses bundled libVLC via SDL2 audio callbacks, native PulseAudio/PipeWire or
 * ALSA dmix, polls Linux evdev hardware state via EVIOCGKEY/EVIOCGABS
 * (immune to gptokeyb's EVIOCGRAB) using exact SDL_GAMECONTROLLERCONFIG
 * button mappings, and displays the KPlayer Mini-Player via:
 *   1) Shared-memory GLES2/EGL/SDL2 overlay (`libkp_overlay.so`, KMS/DRM safe)
 *   2) Automatic `/dev/fb0` fallback if no GLES/SDL frame is presented in 260ms
 *
 * Controls:
 *   Closed:
 *     L3 + R3            -> Open KPlayer Mini-Player (click both sticks)
 *   Open:
 *     UP / DOWN          -> Move cursor inside current menu / window
 *     LEFT / RIGHT       -> Adjust Player Volume (0..100%), filters, or toggle options
 *     B / START          -> Confirm highlighted menu option (Radio, Tuya Smart, Hide, etc.)
 *     R2 / L2            -> Next / Previous track
 *     A                  -> Back to Player menu (from Radio/Tuya) or Hide Mini-Player
 *     L3 + R3            -> Hide Mini-Player
 */

#include <ctype.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "kp_overlay_shared.h"
#include "bg_audio_hw.h"

#define BG_MP_MAX_TRACKS 128
#define BG_MP_MAX_RADIOS 64
#define BG_MP_MAX_TUYA 32
#define BG_MP_MAX_EVDEV 16
#define BG_MP_MAX_JSON (256 * 1024)
#define BG_MP_MAX_CODES 128
#define BG_MP_DEBOUNCE_MS 180

typedef struct {
  char uri[1024];
  char title[160];
  bool is_radio;
} BgMpTrack;

typedef struct {
  char uri[1024];
  char title[128];
  char tag[24];
  bool is_fav;
  bool is_user;
} BgMpRadioItem;

typedef struct {
  char id[72];
  char name[64];
  char room[32];
  char kind[20];
  char power_code[32];
  bool online;
  bool power_on;
  bool pending;
} BgMpTuyaDev;

typedef struct {
  BgMpTrack tracks[BG_MP_MAX_TRACKS];
  int track_count;
  int current_index;
  long long initial_pos_ms;
  int volume_pct;
  int selected_row;
  int active_pane; /* KP_OV_PANE_PLAYER / RADIO / TUYA */
  bool auto_play;
  bool output_ready, output_failed, playback_failed;
  bool paused;
  bool started;
  bool overlay_open;
  bool shuffle;
  int repeat_mode; /* 0=off, 1=track, 2=queue */
  int battery_pct; /* -1=N/A, 0..100 */
  uint32_t pos_sec;
  uint32_t dur_sec;
  int64_t toast_until_ms;
  char clock_hhmm[8];
  char toast_text[128];
  uint8_t accent_r;
  uint8_t accent_g;
  uint8_t accent_b;

  /* Radio Menu state */
  BgMpRadioItem radios[BG_MP_MAX_RADIOS];
  int radio_count;
  int radio_filter; /* 0=TODAS, 1=FAVORITAS, 2=USUARIO, 3=BRASIL */
  int radio_selected;
  int radio_scroll;
  bool radio_loading;
  bool playing_radio_menu;
  int playing_radio_idx;
  char radio_status[64];

  /* Tuya Smart Side Window state */
  BgMpTuyaDev tuya_devs[BG_MP_MAX_TUYA];
  int tuya_count;
  int tuya_selected; /* 0..tuya_count+1 (devices, Refresh, Hide Tuya) */
  int tuya_scroll;
  bool tuya_window_open; /* Hideable separately ONLY in Mini-Player */
  bool tuya_linked;
  bool tuya_busy;
  int tuya_req_idx;
  char tuya_status[64];

  /* DavMP3-inspired daemon state (v3.2.5) */
  bool mute;
  bool route_is_hp;
  bool bt_active;
  bool quit_requested;
  bool sleep_fading;
  int64_t sleep_end_ms;
  float sleep_fade_gain;
} BgMpState;

typedef enum {
  BG_ACT_NONE = 0,
  BG_ACT_L3_R3,
  BG_ACT_NAV_UP,
  BG_ACT_NAV_DOWN,
  BG_ACT_NAV_LEFT,
  BG_ACT_NAV_RIGHT,
  BG_ACT_CONFIRM,
  BG_ACT_R2,
  BG_ACT_L2,
  BG_ACT_CLOSE
} BgMpAction;

typedef enum {
  BG_RES_NONE = 0,
  BG_RES_OPEN_OVERLAY = 1 << 0,
  BG_RES_CLOSE_OVERLAY = 1 << 1,
  BG_RES_TRACK_CHANGED = 1 << 2,
  BG_RES_PAUSE_TOGGLED = 1 << 3,
  BG_RES_VOLUME_CHANGED = 1 << 4,
  BG_RES_REDRAW = 1 << 5,
  BG_RES_TUYA_TOGGLE = 1 << 6,
  BG_RES_TUYA_SCAN = 1 << 7,
  BG_RES_RADIO_REFRESH = 1 << 8,
  BG_RES_TUYA_VIS_CHANGED = 1 << 9,
  BG_RES_SEEK_REL = 1 << 10,
  BG_RES_QUIT = 1 << 11
} BgMpResultFlags;

typedef struct {
  bool valid;
  int l3_btn;     /* SDL 'leftstick'  (R36S L3 click) */
  int r3_btn;     /* SDL 'rightstick' (R36S R3 click) */
  int back_btn;
  int guide_btn;
  int start_btn;
  int l2_btn;
  int l2_axis;
  int r2_btn;
  int r2_axis;
  int a_btn;      /* SDL 'a' = south button (R36S B = confirm) */
  int b_btn;      /* SDL 'b' = east button  (R36S A = back/close) */
  int dpup_btn;
  int dpdown_btn;
  int dpleft_btn;
  int dpright_btn;
  bool dpad_hat;
} BgSdlMap;

/* ==================== SDL_GAMECONTROLLERCONFIG PARSER ==================== */

static void bg_sdl_map_reset(BgSdlMap *m) {
  if (!m) return;
  m->valid = false;
  m->l3_btn = -1;
  m->r3_btn = -1;
  m->back_btn = -1;
  m->guide_btn = -1;
  m->start_btn = -1;
  m->l2_btn = -1;
  m->l2_axis = -1;
  m->r2_btn = -1;
  m->r2_axis = -1;
  m->a_btn = -1;
  m->b_btn = -1;
  m->dpup_btn = -1;
  m->dpdown_btn = -1;
  m->dpleft_btn = -1;
  m->dpright_btn = -1;
  m->dpad_hat = false;
}

static bool bg_str_icontains(const char *hay, const char *needle) {
  if (!hay || !needle || !needle[0]) return false;
  size_t nlen = strlen(needle);
  for (const char *p = hay; *p; p++) {
    size_t i = 0;
    while (i < nlen && p[i] &&
           tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
      i++;
    }
    if (i == nlen) return true;
  }
  return false;
}

static void bg_sdl_parse_binding(const char *val, int *out_btn, int *out_axis, bool *out_hat) {
  if (!val || !val[0]) return;
  if (val[0] == 'b' && isdigit((unsigned char)val[1])) {
    if (out_btn) *out_btn = atoi(val + 1);
  } else if ((val[0] == 'a' || val[0] == '+' || val[0] == '-') && out_axis) {
    const char *p = (val[0] == '+' || val[0] == '-') ? val + 1 : val;
    if (*p == 'a' && isdigit((unsigned char)p[1])) {
      *out_axis = atoi(p + 1);
    }
  } else if (val[0] == 'h' && out_hat) {
    *out_hat = true;
  }
}

static bool bg_sdl_parse_line(const char *line, size_t len,
                              char *name_out, size_t name_cap, BgSdlMap *m) {
  bg_sdl_map_reset(m);
  if (name_out && name_cap > 0) name_out[0] = 0;
  if (!line || len < 16) return false;

  const char *end = line + len;
  const char *c1 = (const char *)memchr(line, ',', (size_t)(end - line));
  if (!c1 || c1 + 1 >= end) return false;
  const char *c2 = (const char *)memchr(c1 + 1, ',', (size_t)(end - (c1 + 1)));
  if (!c2) return false;

  if (name_out && name_cap > 1) {
    size_t nlen = (size_t)(c2 - (c1 + 1));
    if (nlen >= name_cap) nlen = name_cap - 1;
    memcpy(name_out, c1 + 1, nlen);
    name_out[nlen] = 0;
  }

  const char *p = c2 + 1;
  while (p < end) {
    const char *comma = (const char *)memchr(p, ',', (size_t)(end - p));
    const char *tok_end = comma ? comma : end;
    const char *colon = (const char *)memchr(p, ':', (size_t)(tok_end - p));
    if (colon && colon > p && colon + 1 < tok_end) {
      char key[32], val[32];
      size_t klen = (size_t)(colon - p);
      size_t vlen = (size_t)(tok_end - (colon + 1));
      if (klen < sizeof(key) && vlen < sizeof(val)) {
        memcpy(key, p, klen);
        key[klen] = 0;
        memcpy(val, colon + 1, vlen);
        val[vlen] = 0;
        if (!strcmp(key, "leftstick")) {
          bg_sdl_parse_binding(val, &m->l3_btn, NULL, NULL);
        } else if (!strcmp(key, "rightstick")) {
          bg_sdl_parse_binding(val, &m->r3_btn, NULL, NULL);
        } else if (!strcmp(key, "back")) {
          bg_sdl_parse_binding(val, &m->back_btn, NULL, NULL);
        } else if (!strcmp(key, "guide")) {
          bg_sdl_parse_binding(val, &m->guide_btn, NULL, NULL);
        } else if (!strcmp(key, "start")) {
          bg_sdl_parse_binding(val, &m->start_btn, NULL, NULL);
        } else if (!strcmp(key, "lefttrigger")) {
          bg_sdl_parse_binding(val, &m->l2_btn, &m->l2_axis, NULL);
        } else if (!strcmp(key, "righttrigger")) {
          bg_sdl_parse_binding(val, &m->r2_btn, &m->r2_axis, NULL);
        } else if (!strcmp(key, "a")) {
          bg_sdl_parse_binding(val, &m->a_btn, NULL, NULL);
        } else if (!strcmp(key, "b")) {
          bg_sdl_parse_binding(val, &m->b_btn, NULL, NULL);
        } else if (!strcmp(key, "dpup")) {
          bg_sdl_parse_binding(val, &m->dpup_btn, NULL, &m->dpad_hat);
        } else if (!strcmp(key, "dpdown")) {
          bg_sdl_parse_binding(val, &m->dpdown_btn, NULL, &m->dpad_hat);
        } else if (!strcmp(key, "dpleft")) {
          bg_sdl_parse_binding(val, &m->dpleft_btn, NULL, &m->dpad_hat);
        } else if (!strcmp(key, "dpright")) {
          bg_sdl_parse_binding(val, &m->dpright_btn, NULL, &m->dpad_hat);
        }
      }
    }
    if (!comma) break;
    p = comma + 1;
  }

  m->valid = (m->l3_btn >= 0 || m->r3_btn >= 0 || m->back_btn >= 0 ||
              m->l2_btn >= 0 || m->r2_btn >= 0 || m->l2_axis >= 0 ||
              m->r2_axis >= 0 || m->a_btn >= 0);
  return m->valid;
}

static bool bg_mp_parse_sdl_mapping_ex(const char *cfg, const char *dev_name,
                                       bool require_name_match, BgSdlMap *out) {
  bg_sdl_map_reset(out);
  if (!cfg || !cfg[0] || !out) return false;

  BgSdlMap first_valid;
  bg_sdl_map_reset(&first_valid);
  const char *p = cfg;
  while (*p) {
    while (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t') p++;
    if (!*p) break;
    const char *nl = strpbrk(p, "\r\n");
    size_t len = nl ? (size_t)(nl - p) : strlen(p);
    if (p[0] != '#') {
      char line_name[96];
      BgSdlMap cur;
      if (bg_sdl_parse_line(p, len, line_name, sizeof(line_name), &cur)) {
        if (!first_valid.valid) first_valid = cur;
        if (dev_name && dev_name[0] && line_name[0] &&
            (bg_str_icontains(dev_name, line_name) || bg_str_icontains(line_name, dev_name))) {
          *out = cur;
          return true;
        }
      }
    }
    if (!nl) break;
    p = nl + 1;
  }

  if (!require_name_match && first_valid.valid) {
    *out = first_valid;
    return true;
  }
  return false;
}

static bool bg_mp_parse_sdl_mapping(const char *cfg, const char *dev_name, BgSdlMap *out) {
  return bg_mp_parse_sdl_mapping_ex(cfg, dev_name, false, out);
}

static bool bg_mp_load_sdl_mapping_file(const char *path, const char *dev_name, BgSdlMap *out) {
  bg_sdl_map_reset(out);
  if (!path || !path[0] || !dev_name || !dev_name[0] || !out) return false;
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return false;
  }
  long sz = ftell(f);
  if (sz <= 0 || sz > 2 * 1024 * 1024) {
    fclose(f);
    return false;
  }
  rewind(f);
  char *buf = (char *)malloc((size_t)sz + 1);
  if (!buf) {
    fclose(f);
    return false;
  }
  size_t nr = fread(buf, 1, (size_t)sz, f);
  fclose(f);
  buf[nr] = 0;
  bool ok = bg_mp_parse_sdl_mapping_ex(buf, dev_name, true, out);
  free(buf);
  return ok;
}

/* ==================== SAFE JSON PARSER FOR .bg-launch.json ==================== */

static const char *bg_json_skip_ws(const char *p) {
  while (p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
  return p;
}

static const char *bg_json_read_string(const char *p, char *out, size_t cap) {
  if (out && cap > 0) out[0] = 0;
  p = bg_json_skip_ws(p);
  if (!p || *p != '"') return NULL;
  p++;
  size_t len = 0;
  while (*p && *p != '"') {
    char c = *p++;
    if (c == '\\' && *p) {
      char esc = *p++;
      switch (esc) {
        case '"': c = '"'; break;
        case '\\': c = '\\'; break;
        case '/': c = '/'; break;
        case 'n': c = ' '; break;
        case 'r': c = ' '; break;
        case 't': c = ' '; break;
        case 'u':
          for (int i = 0; i < 4 && *p; i++) p++;
          c = '?';
          break;
        default: c = esc; break;
      }
    }
    if (out && cap > 1 && len + 1 < cap && (unsigned char)c >= 32) {
      out[len++] = c;
    }
  }
  if (out && cap > 0) out[len] = 0;
  if (*p == '"') p++;
  return p;
}

static const char *bg_json_skip_value(const char *p);

static const char *bg_json_skip_container(const char *p, char open_c, char close_c) {
  if (!p || *p != open_c) return p;
  int depth = 0;
  bool in_str = false;
  while (*p) {
    if (in_str) {
      if (*p == '\\' && p[1]) {
        p += 2;
        continue;
      }
      if (*p == '"') in_str = false;
      p++;
      continue;
    }
    if (*p == '"') {
      in_str = true;
    } else if (*p == open_c) {
      depth++;
    } else if (*p == close_c) {
      depth--;
      if (depth == 0) return p + 1;
    }
    p++;
  }
  return p;
}

static const char *bg_json_skip_value(const char *p) {
  p = bg_json_skip_ws(p);
  if (!p || !*p) return p;
  if (*p == '"') return bg_json_read_string(p, NULL, 0);
  if (*p == '{') return bg_json_skip_container(p, '{', '}');
  if (*p == '[') return bg_json_skip_container(p, '[', ']');
  while (*p && *p != ',' && *p != '}' && *p != ']' &&
         *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
    p++;
  }
  return p;
}

static void bg_mp_parse_hex_rgb(const char *hex, uint8_t *r, uint8_t *g, uint8_t *b) {
  if (!hex) return;
  if (*hex == '#') hex++;
  if (strlen(hex) < 6) return;
  unsigned int rv = 0, gv = 0, bv = 0;
  if (sscanf(hex, "%2x%2x%2x", &rv, &gv, &bv) == 3) {
    *r = (uint8_t)rv;
    *g = (uint8_t)gv;
    *b = (uint8_t)bv;
  }
}

static bool bg_mp_uri_valid(const char *uri, bool is_radio) {
  if (!uri || !uri[0]) return false;
  for (const unsigned char *p = (const unsigned char *)uri; *p; p++) {
    if (*p < 32 || *p == 127) return false;
  }
  if (is_radio) {
    return strncasecmp(uri, "http://", 7) == 0 ||
           strncasecmp(uri, "https://", 8) == 0;
  }
  return uri[0] == '/';
}

static const char *bg_json_parse_track_obj(const char *p, BgMpState *st) {
  p = bg_json_skip_ws(p);
  if (!p || *p != '{') return bg_json_skip_value(p);
  p++;
  char uri[1024] = "";
  char title[160] = "";
  char ttype[32] = "music";
  while (p && *p) {
    p = bg_json_skip_ws(p);
    if (*p == '}') { p++; break; }
    if (*p == ',') { p++; continue; }
    char key[64] = "";
    p = bg_json_read_string(p, key, sizeof(key));
    if (!p) break;
    p = bg_json_skip_ws(p);
    if (*p == ':') p++;
    p = bg_json_skip_ws(p);
    if (!strcmp(key, "uri")) {
      p = bg_json_read_string(p, uri, sizeof(uri));
    } else if (!strcmp(key, "title")) {
      p = bg_json_read_string(p, title, sizeof(title));
    } else if (!strcmp(key, "type")) {
      p = bg_json_read_string(p, ttype, sizeof(ttype));
    } else {
      p = bg_json_skip_value(p);
    }
  }
  bool is_radio = (strcasecmp(ttype, "radio") == 0);
  if (st->track_count < BG_MP_MAX_TRACKS && bg_mp_uri_valid(uri, is_radio)) {
    BgMpTrack *tr = &st->tracks[st->track_count++];
    snprintf(tr->uri, sizeof(tr->uri), "%s", uri);
    if (title[0]) {
      snprintf(tr->title, sizeof(tr->title), "%s", title);
    } else {
      const char *sl = strrchr(uri, '/');
      snprintf(tr->title, sizeof(tr->title), "%.159s", (sl && sl[1]) ? sl + 1 : uri);
    }
    tr->is_radio = is_radio;
  }
  return p;
}

static bool bg_mp_parse_json_buf(const char *buf, BgMpState *st) {
  if (!buf || !st) return false;
  memset(st, 0, sizeof(*st));
  st->volume_pct = 85;
  st->auto_play = true;
  st->battery_pct = -1;
  st->playing_radio_idx = -1;
  st->tuya_window_open = true;
  st->tuya_req_idx = -1;
  st->accent_r = 29;
  st->accent_g = 185;
  st->accent_b = 84;

  char fallback_type[32] = "none";
  char fallback_uri[1024] = "";
  char fallback_title[160] = "";
  bool has_auto_play = false;
  bool bg_enabled = false;

  const char *p = bg_json_skip_ws(buf);
  if (!p || *p != '{') return false;
  p++;
  while (p && *p) {
    p = bg_json_skip_ws(p);
    if (*p == '}') { p++; break; }
    if (*p == ',') { p++; continue; }
    char key[64] = "";
    p = bg_json_read_string(p, key, sizeof(key));
    if (!p) break;
    p = bg_json_skip_ws(p);
    if (*p == ':') p++;
    p = bg_json_skip_ws(p);

    if (!strcmp(key, "bg_audio_enabled")) {
      if (!strncmp(p, "true", 4)) {
        bg_enabled = true;
        p += 4;
      } else if (!strncmp(p, "false", 5)) {
        bg_enabled = false;
        p += 5;
      } else {
        p = bg_json_skip_value(p);
      }
    } else if (!strcmp(key, "media_type")) {
      p = bg_json_read_string(p, fallback_type, sizeof(fallback_type));
    } else if (!strcmp(key, "media_uri")) {
      p = bg_json_read_string(p, fallback_uri, sizeof(fallback_uri));
    } else if (!strcmp(key, "title")) {
      p = bg_json_read_string(p, fallback_title, sizeof(fallback_title));
    } else if (!strcmp(key, "theme_accent")) {
      char hex[32] = "";
      p = bg_json_read_string(p, hex, sizeof(hex));
      bg_mp_parse_hex_rgb(hex, &st->accent_r, &st->accent_g, &st->accent_b);
    } else if (!strcmp(key, "media_pos_ms")) {
      char *endp = NULL;
      long long v = strtoll(p, &endp, 10);
      if (endp && endp != p) {
        st->initial_pos_ms = v > 0 ? v : 0;
        p = endp;
      } else {
        p = bg_json_skip_value(p);
      }
    } else if (!strcmp(key, "volume_pct")) {
      char *endp = NULL;
      long v = strtol(p, &endp, 10);
      if (endp && endp != p) {
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        st->volume_pct = (int)v;
        p = endp;
      } else {
        p = bg_json_skip_value(p);
      }
    } else if (!strcmp(key, "shuffle")) {
      st->shuffle = !strncmp(p, "true", 4);
      p = bg_json_skip_value(p);
    } else if (!strcmp(key, "repeat_mode")) {
      st->repeat_mode = (*p == '1' || *p == '2') ? *p - '0' : 0;
      p = bg_json_skip_value(p);
    } else if (!strcmp(key, "track_index")) {
      char *endp = NULL;
      long v = strtol(p, &endp, 10);
      if (endp && endp != p) {
        st->current_index = v >= 0 ? (int)v : 0;
        p = endp;
      } else {
        p = bg_json_skip_value(p);
      }
    } else if (!strcmp(key, "auto_play")) {
      if (!strncmp(p, "true", 4)) {
        st->auto_play = true;
        has_auto_play = true;
        p += 4;
      } else if (!strncmp(p, "false", 5)) {
        st->auto_play = false;
        has_auto_play = true;
        p += 5;
      } else {
        p = bg_json_skip_value(p);
      }
    } else if (!strcmp(key, "tracks") && *p == '[') {
      p++;
      while (p && *p) {
        p = bg_json_skip_ws(p);
        if (*p == ']') { p++; break; }
        if (*p == ',') { p++; continue; }
        p = bg_json_parse_track_obj(p, st);
      }
    } else {
      p = bg_json_skip_value(p);
    }
  }

  if (st->track_count == 0 && fallback_uri[0] && strcasecmp(fallback_type, "none") != 0) {
    bool is_radio = (strcasecmp(fallback_type, "radio") == 0);
    if (bg_mp_uri_valid(fallback_uri, is_radio)) {
      BgMpTrack *tr = &st->tracks[0];
      snprintf(tr->uri, sizeof(tr->uri), "%s", fallback_uri);
      if (fallback_title[0]) {
        snprintf(tr->title, sizeof(tr->title), "%s", fallback_title);
      } else {
        const char *sl = strrchr(fallback_uri, '/');
        snprintf(tr->title, sizeof(tr->title), "%.159s", (sl && sl[1]) ? sl + 1 : fallback_uri);
      }
      tr->is_radio = is_radio;
      st->track_count = 1;
      st->current_index = 0;
    }
  }

  if (st->track_count > 0) {
    if (st->current_index < 0 || st->current_index >= st->track_count) {
      st->current_index = 0;
    }
  } else {
    st->current_index = 0;
    st->auto_play = false;
    (void)has_auto_play;
  }

  return st->track_count > 0 || bg_enabled;
}

static bool bg_mp_load_json_file(const char *path, BgMpState *st) {
  if (!path || !path[0] || !st) return false;
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return false;
  }
  long sz = ftell(f);
  if (sz <= 0 || sz > BG_MP_MAX_JSON) {
    fclose(f);
    return false;
  }
  rewind(f);
  char *buf = (char *)malloc((size_t)sz + 1);
  if (!buf) {
    fclose(f);
    return false;
  }
  size_t nr = fread(buf, 1, (size_t)sz, f);
  fclose(f);
  buf[nr] = 0;
  bool ok = bg_mp_parse_json_buf(buf, st);
  free(buf);
  return ok;
}

/* ==================== RADIO MENU & TUYA SMART LOADERS ==================== */

static void bg_mp_add_radio_unique(BgMpState *st, const char *uri, const char *title,
                                   const char *tag, bool is_fav, bool is_user) {
  if (!st || !bg_mp_uri_valid(uri, true)) return;
  for (int i = 0; i < st->radio_count; i++) {
    if (!strcmp(st->radios[i].uri, uri)) {
      if (is_fav) {
        st->radios[i].is_fav = true;
        if (!st->radios[i].tag[0] || !strcmp(st->radios[i].tag, "BR") ||
            !strcmp(st->radios[i].tag, "RADIO")) {
          snprintf(st->radios[i].tag, sizeof(st->radios[i].tag), "FAV");
        }
      }
      if (is_user) st->radios[i].is_user = true;
      return;
    }
  }
  if (st->radio_count >= BG_MP_MAX_RADIOS) return;
  BgMpRadioItem *r = &st->radios[st->radio_count++];
  memset(r, 0, sizeof(*r));
  snprintf(r->uri, sizeof(r->uri), "%.1023s", uri);
  snprintf(r->title, sizeof(r->title), "%.127s", (title && title[0]) ? title : uri);
  snprintf(r->tag, sizeof(r->tag), "%.23s", (tag && tag[0]) ? tag : "WEB");
  r->is_fav = is_fav;
  r->is_user = is_user;
}

static bool bg_mp_radio_matches_filter(const BgMpRadioItem *r, int filter) {
  if (!r) return false;
  if (filter == 1) return r->is_fav;
  if (filter == 2) return r->is_user;
  if (filter == 3) return !r->is_fav && !r->is_user;
  return true;
}

static int bg_mp_radio_filtered_count(const BgMpState *st) {
  if (!st) return 0;
  int n = 0;
  for (int i = 0; i < st->radio_count; i++) {
    if (bg_mp_radio_matches_filter(&st->radios[i], st->radio_filter)) n++;
  }
  return n;
}

static int bg_mp_radio_filtered_index(const BgMpState *st, int vis_pos) {
  if (!st || vis_pos < 0) return -1;
  int cur = 0;
  for (int i = 0; i < st->radio_count; i++) {
    if (bg_mp_radio_matches_filter(&st->radios[i], st->radio_filter)) {
      if (cur == vis_pos) return i;
      cur++;
    }
  }
  return -1;
}

static void bg_mp_radio_clamp_scroll(BgMpState *st) {
  if (!st) return;
  int cnt = bg_mp_radio_filtered_count(st);
  int max_sel = cnt + 1; /* 0..cnt-1 = stations, cnt = Refresh, cnt+1 = Back to Player */
  if (st->radio_selected < 0) st->radio_selected = 0;
  if (st->radio_selected > max_sel) st->radio_selected = max_sel;
  if (cnt <= 0) {
    st->radio_scroll = 0;
    return;
  }
  if (st->radio_selected < cnt) {
    if (st->radio_scroll > st->radio_selected) st->radio_scroll = st->radio_selected;
    if (st->radio_selected >= st->radio_scroll + KP_OV_RADIO_VISIBLE) {
      st->radio_scroll = st->radio_selected - KP_OV_RADIO_VISIBLE + 1;
    }
  }
  int max_scroll = cnt > KP_OV_RADIO_VISIBLE ? (cnt - KP_OV_RADIO_VISIBLE) : 0;
  if (st->radio_scroll > max_scroll) st->radio_scroll = max_scroll;
  if (st->radio_scroll < 0) st->radio_scroll = 0;
}

static void bg_mp_tuya_clamp_scroll(BgMpState *st) {
  if (!st) return;
  int max_sel = st->tuya_count + 1; /* 0..tuya_count-1 = devices, tuya_count = Refresh, tuya_count+1 = Hide */
  if (st->tuya_selected < 0) st->tuya_selected = 0;
  if (st->tuya_selected > max_sel) st->tuya_selected = max_sel;
  if (st->tuya_count <= 0) {
    st->tuya_scroll = 0;
    return;
  }
  if (st->tuya_selected < st->tuya_count) {
    if (st->tuya_scroll > st->tuya_selected) st->tuya_scroll = st->tuya_selected;
    if (st->tuya_selected >= st->tuya_scroll + KP_OV_TUYA_VISIBLE) {
      st->tuya_scroll = st->tuya_selected - KP_OV_TUYA_VISIBLE + 1;
    }
  }
  int max_scroll = st->tuya_count > KP_OV_TUYA_VISIBLE ? (st->tuya_count - KP_OV_TUYA_VISIBLE) : 0;
  if (st->tuya_scroll > max_scroll) st->tuya_scroll = max_scroll;
  if (st->tuya_scroll < 0) st->tuya_scroll = 0;
}

static void bg_mp_load_radios_from_dir(BgMpState *st, const char *gamedir) {
  if (!st) return;
  const char *dir = (gamedir && gamedir[0]) ? gamedir : ".";
  char playing_uri[1024] = "";
  if (st->playing_radio_menu && st->playing_radio_idx >= 0 &&
      st->playing_radio_idx < st->radio_count) {
    snprintf(playing_uri, sizeof(playing_uri), "%.1023s", st->radios[st->playing_radio_idx].uri);
  }
  st->radio_count = 0;

  char path[PATH_MAX];
  /* 1. KPlayer Favorite Radio Stations (radio-favorites.tsv) */
  snprintf(path, sizeof(path), "%.900s/radio-favorites.tsv", dir);
  FILE *f = fopen(path, "r");
  if (f) {
    char line[1600];
    while (st->radio_count < BG_MP_MAX_RADIOS && fgets(line, sizeof(line), f)) {
      line[strcspn(line, "\r\n")] = 0;
      char *tab = strchr(line, '\t');
      if (!tab) continue;
      *tab++ = 0;
      if (line[0] && tab[0]) {
        bg_mp_add_radio_unique(st, tab, line, "FAV", true, false);
      }
    }
    fclose(f);
  }

  /* 2. User custom playlists in radios_usuario/ (.pls/.m3u/.m3u8/.asx) */
  snprintf(path, sizeof(path), "%.900s/radios_usuario", dir);
  DIR *ud = opendir(path);
  if (ud) {
    struct dirent *ent;
    while (st->radio_count < BG_MP_MAX_RADIOS && (ent = readdir(ud)) != NULL) {
      const char *ext = strrchr(ent->d_name, '.');
      if (!ext || (strcasecmp(ext, ".pls") && strcasecmp(ext, ".asx") &&
                   strcasecmp(ext, ".m3u") && strcasecmp(ext, ".m3u8"))) {
        continue;
      }
      char fpath[PATH_MAX];
      snprintf(fpath, sizeof(fpath), "%.800s/%.200s", path, ent->d_name);
      FILE *pf = fopen(fpath, "rb");
      if (!pf) continue;
      char line[2048];
      int num = 0;
      char pending_title[128] = "";
      while (st->radio_count < BG_MP_MAX_RADIOS && fgets(line, sizeof(line), pf)) {
        char *s = line;
        while (*s && isspace((unsigned char)*s)) s++;
        if (strncasecmp(s, "Title1=", 7) == 0) {
          char *v = s + 7;
          v[strcspn(v, "\r\n")] = 0;
          snprintf(pending_title, sizeof(pending_title), "%.127s", v);
          continue;
        }
        if (*s == '#' || *s == ';') continue;
        char *http = strstr(s, "http://");
        char *https = strstr(s, "https://");
        if (!http || (https && https < http)) http = https;
        if (!http) continue;
        char url[1024];
        size_t n = 0;
        while (http[n] && !isspace((unsigned char)http[n]) && http[n] != '"' &&
               http[n] != '\'' && http[n] != '<' && n + 1 < sizeof(url)) {
          url[n] = http[n];
          n++;
        }
        url[n] = 0;
        if (!url[0]) continue;
        num++;
        char tbuf[128];
        if (pending_title[0]) {
          snprintf(tbuf, sizeof(tbuf), "%.127s", pending_title);
          pending_title[0] = 0;
        } else {
          int nlen = (int)(ext - ent->d_name);
          if (nlen > 96) nlen = 96;
          if (num == 1) snprintf(tbuf, sizeof(tbuf), "%.*s", nlen, ent->d_name);
          else snprintf(tbuf, sizeof(tbuf), "%.*s (%d)", nlen, ent->d_name, num);
        }
        bg_mp_add_radio_unique(st, url, tbuf, "USR", false, true);
      }
      fclose(pf);
    }
    closedir(ud);
  }

  /* 3. KPlayer cached online catalog (radio-cache.tsv) */
  snprintf(path, sizeof(path), "%.900s/radio-cache.tsv", dir);
  f = fopen(path, "r");
  if (f) {
    char line[1600];
    while (st->radio_count < BG_MP_MAX_RADIOS && fgets(line, sizeof(line), f)) {
      line[strcspn(line, "\r\n")] = 0;
      char *t1 = strchr(line, '\t');
      if (!t1) continue;
      *t1++ = 0;
      char *t2 = strchr(t1, '\t');
      const char *tag = "BR";
      if (t2) {
        *t2++ = 0;
        if (t2[0]) tag = t2;
      }
      if (line[0] && t1[0]) {
        bg_mp_add_radio_unique(st, t1, line, tag, false, false);
      }
    }
    fclose(f);
  }

  /* 4. Any radio tracks already present in system-audio.json / .bg-launch.json */
  for (int i = 0; i < st->track_count && st->radio_count < BG_MP_MAX_RADIOS; i++) {
    if (st->tracks[i].is_radio) {
      bg_mp_add_radio_unique(st, st->tracks[i].uri, st->tracks[i].title, "RADIO", false, false);
    }
  }

  /* Restore active radio index if still present */
  if (st->playing_radio_menu && playing_uri[0]) {
    st->playing_radio_idx = -1;
    for (int i = 0; i < st->radio_count; i++) {
      if (!strcmp(st->radios[i].uri, playing_uri)) {
        st->playing_radio_idx = i;
        break;
      }
    }
    if (st->playing_radio_idx < 0) st->playing_radio_menu = false;
  }
  bg_mp_radio_clamp_scroll(st);
}

static void bg_mp_load_tuya_panel_pref(BgMpState *st, const char *gamedir) {
  if (!st) return;
  const char *dir = (gamedir && gamedir[0]) ? gamedir : ".";
  char path[PATH_MAX];
  snprintf(path, sizeof(path), "%.900s/miniplayer_tuya_panel.cfg", dir);
  FILE *f = fopen(path, "r");
  if (!f) return;
  char line[64];
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n \t")] = 0;
    if (!strncmp(line, "open=", 5)) {
      st->tuya_window_open = (line[5] != '0');
    }
  }
  fclose(f);
  if (!st->tuya_window_open && st->active_pane == (int)KP_OV_PANE_TUYA) {
    st->active_pane = (int)KP_OV_PANE_PLAYER;
  }
}

static void bg_mp_save_tuya_panel_pref(const BgMpState *st, const char *gamedir) {
  if (!st || !gamedir || !gamedir[0]) return;
  char tmp[PATH_MAX];
  char dst[PATH_MAX];
  snprintf(tmp, sizeof(tmp), "%.900s/miniplayer_tuya_panel.cfg.tmp", gamedir);
  snprintf(dst, sizeof(dst), "%.900s/miniplayer_tuya_panel.cfg", gamedir);
  FILE *f = fopen(tmp, "w");
  if (!f) return;
  fprintf(f, "open=%d\n", st->tuya_window_open ? 1 : 0);
  fclose(f);
  (void)rename(tmp, dst);
}

static void bg_mp_load_tuya_from_dir(BgMpState *st, const char *gamedir) {
  if (!st) return;
  const char *dir = (gamedir && gamedir[0]) ? gamedir : ".";
  char path[PATH_MAX];
  bg_mp_load_tuya_panel_pref(st, dir);

  /* Preserve any in-flight pending device status */
  char pending_id[72] = "";
  bool pending_val = false;
  for (int i = 0; i < st->tuya_count; i++) {
    if (st->tuya_devs[i].pending) {
      snprintf(pending_id, sizeof(pending_id), "%.71s", st->tuya_devs[i].id);
      pending_val = st->tuya_devs[i].power_on;
      break;
    }
  }

  /* 1. Read Smart Life connection status */
  st->tuya_linked = false;
  snprintf(path, sizeof(path), "%.900s/tuya_status.txt", dir);
  FILE *sf = fopen(path, "r");
  if (sf) {
    char line[320];
    if (fgets(line, sizeof(line), sf)) {
      st->tuya_linked = (line[0] == '1');
    }
    fclose(sf);
  }

  /* 2. Read optional KPlayer hidden-from-miniplayer device list */
  char hidden_ids[BG_MP_MAX_TUYA * 2][72];
  int hidden_count = 0;
  snprintf(path, sizeof(path), "%.900s/tuya_miniplayer.cfg", dir);
  FILE *hf = fopen(path, "r");
  if (hf) {
    char line[128];
    while (hidden_count < BG_MP_MAX_TUYA * 2 && fgets(line, sizeof(line), hf)) {
      line[strcspn(line, "\r\n \t")] = 0;
      if (!strncmp(line, "hide:", 5) && line[5]) {
        snprintf(hidden_ids[hidden_count++], sizeof(hidden_ids[0]), "%.71s", line + 5);
      }
    }
    fclose(hf);
  }

  /* 3. Read KPlayer configured devices from tuya_cache.tsv */
  st->tuya_count = 0;
  snprintf(path, sizeof(path), "%.900s/tuya_cache.tsv", dir);
  FILE *cf = fopen(path, "r");
  if (cf) {
    char line[1024];
    while (st->tuya_count < BG_MP_MAX_TUYA && fgets(line, sizeof(line), cf)) {
      line[strcspn(line, "\r\n")] = 0;
      if (!line[0]) continue;
      char *cols[11] = {0};
      int nc = 0;
      char *p = line;
      while (nc < 11) {
        cols[nc++] = p;
        char *tab = strchr(p, '\t');
        if (!tab) break;
        *tab = 0;
        p = tab + 1;
      }
      if (nc < 8 || !cols[0][0]) continue;
      bool skip = false;
      for (int h = 0; h < hidden_count; h++) {
        if (!strcmp(hidden_ids[h], cols[0])) {
          skip = true;
          break;
        }
      }
      if (skip) continue;
      BgMpTuyaDev *d = &st->tuya_devs[st->tuya_count++];
      memset(d, 0, sizeof(*d));
      snprintf(d->id, sizeof(d->id), "%.71s", cols[0]);
      snprintf(d->name, sizeof(d->name), "%.63s", cols[1][0] ? cols[1] : cols[0]);
      snprintf(d->room, sizeof(d->room), "%.31s", cols[2][0] ? cols[2] : "Smart Life");
      snprintf(d->kind, sizeof(d->kind), "%.19s", cols[3][0] ? cols[3] : "plug");
      d->online = (cols[5][0] == '1');
      d->power_on = (cols[6][0] == '1');
      snprintf(d->power_code, sizeof(d->power_code), "%.31s", cols[7][0] ? cols[7] : "switch_1");
      if (pending_id[0] && !strcmp(d->id, pending_id)) {
        d->pending = true;
        d->power_on = pending_val;
      }
    }
    fclose(cf);
    if (st->tuya_count > 0) st->tuya_linked = true;
  }

  bg_mp_tuya_clamp_scroll(st);
}

static bool bg_mp_current_media(const BgMpState *st, const char **uri_out,
                                const char **title_out, bool *is_radio_out,
                                int *idx_out, int *cnt_out) {
  if (!st) return false;
  if (st->playing_radio_menu && st->playing_radio_idx >= 0 &&
      st->playing_radio_idx < st->radio_count) {
    const BgMpRadioItem *r = &st->radios[st->playing_radio_idx];
    if (uri_out) *uri_out = r->uri;
    if (title_out) *title_out = r->title;
    if (is_radio_out) *is_radio_out = true;
    if (idx_out) *idx_out = st->playing_radio_idx;
    if (cnt_out) *cnt_out = st->radio_count;
    return true;
  }
  if (st->track_count > 0 && st->current_index >= 0 && st->current_index < st->track_count) {
    const BgMpTrack *tr = &st->tracks[st->current_index];
    if (uri_out) *uri_out = tr->uri;
    if (title_out) *title_out = tr->title;
    if (is_radio_out) *is_radio_out = tr->is_radio;
    if (idx_out) *idx_out = st->current_index;
    if (cnt_out) *cnt_out = st->track_count;
    return true;
  }
  if (uri_out) *uri_out = NULL;
  if (title_out) *title_out = NULL;
  if (is_radio_out) *is_radio_out = false;
  if (idx_out) *idx_out = 0;
  if (cnt_out) *cnt_out = 0;
  return false;
}

static bool bg_mp_skip_media(BgMpState *st, int dir, bool use_shuffle) {
  if (!st) return false;
  if (st->playing_radio_menu && st->radio_count > 0) {
    if (dir > 0) {
      st->playing_radio_idx = (st->playing_radio_idx + 1) % st->radio_count;
    } else {
      st->playing_radio_idx = (st->playing_radio_idx + st->radio_count - 1) % st->radio_count;
    }
    st->started = true;
    st->paused = false;
    snprintf(st->radio_status, sizeof(st->radio_status), "NO AR: %.54s",
             st->radios[st->playing_radio_idx].title);
    return true;
  }
  if (st->track_count > 0) {
    if (dir > 0 && use_shuffle && st->shuffle && st->track_count > 1) {
      int nxt = rand() % st->track_count;
      if (nxt == st->current_index) nxt = (nxt + 1) % st->track_count;
      st->current_index = nxt;
    } else if (dir > 0) {
      st->current_index = (st->current_index + 1) % st->track_count;
    } else {
      st->current_index = (st->current_index + st->track_count - 1) % st->track_count;
    }
    st->started = true;
    st->paused = false;
    return true;
  }
  return false;
}

/* ==================== STATE MACHINE (UNIT-TESTABLE) ==================== */

static unsigned int bg_mp_handle_action(BgMpState *st, BgMpAction act) {
  if (!st || act == BG_ACT_NONE) return BG_RES_NONE;
  unsigned int res = BG_RES_NONE;
  st->tuya_req_idx = -1;

  if (act == BG_ACT_L3_R3) {
    if (!st->overlay_open) {
      st->overlay_open = true;
      if (st->selected_row < 0 || st->selected_row >= KP_OV_ROW_COUNT) {
        st->selected_row = 0;
      }
      if (st->active_pane < 0 || st->active_pane > (int)KP_OV_PANE_TUYA ||
          (!st->tuya_window_open && st->active_pane == (int)KP_OV_PANE_TUYA)) {
        st->active_pane = (int)KP_OV_PANE_PLAYER;
      }
      res |= BG_RES_OPEN_OVERLAY | BG_RES_REDRAW;
      if (!st->started && !st->playing_radio_menu && st->track_count > 0) {
        st->started = true;
        st->paused = false;
        res |= BG_RES_TRACK_CHANGED;
      }
    } else {
      st->overlay_open = false;
      res |= BG_RES_CLOSE_OVERLAY;
    }
    return res;
  }

  /* While Mini-Player is closed, ignore all normal gameplay controls */
  if (!st->overlay_open) {
    return BG_RES_NONE;
  }

  /* Back / Close: from Radio or Tuya submenu return to Player menu; from Player hide overlay */
  if (act == BG_ACT_CLOSE) {
    if (st->active_pane == (int)KP_OV_PANE_RADIO ||
        st->active_pane == (int)KP_OV_PANE_TUYA) {
      st->active_pane = (int)KP_OV_PANE_PLAYER;
      return BG_RES_REDRAW;
    }
    st->overlay_open = false;
    return BG_RES_CLOSE_OVERLAY;
  }
  if (act == BG_ACT_R2) {
    if (bg_mp_skip_media(st, 1, true)) {
      if (st->active_pane == (int)KP_OV_PANE_PLAYER) st->selected_row = 1;
      res |= BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
    }
    return res;
  }
  if (act == BG_ACT_L2) {
    if (bg_mp_skip_media(st, -1, false)) {
      if (st->active_pane == (int)KP_OV_PANE_PLAYER) st->selected_row = 2;
      res |= BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
    }
    return res;
  }

  /* ---------- PANE 1: MENU DE RADIO (menu-only navigation, no hardware shortcuts) ---------- */
  if (st->active_pane == (int)KP_OV_PANE_RADIO) {
    int cnt = bg_mp_radio_filtered_count(st);
    int total_rows = cnt + 2; /* 0..cnt-1 stations, cnt = Refresh, cnt+1 = Back to Player */
    switch (act) {
      case BG_ACT_NAV_UP:
        st->radio_selected = (st->radio_selected + total_rows - 1) % total_rows;
        bg_mp_radio_clamp_scroll(st);
        res |= BG_RES_REDRAW;
        break;
      case BG_ACT_NAV_DOWN:
        st->radio_selected = (st->radio_selected + 1) % total_rows;
        bg_mp_radio_clamp_scroll(st);
        res |= BG_RES_REDRAW;
        break;
      case BG_ACT_NAV_LEFT:
        st->radio_filter = (st->radio_filter + 3) % 4;
        st->radio_selected = 0;
        st->radio_scroll = 0;
        bg_mp_radio_clamp_scroll(st);
        res |= BG_RES_REDRAW;
        break;
      case BG_ACT_NAV_RIGHT:
        st->radio_filter = (st->radio_filter + 1) % 4;
        st->radio_selected = 0;
        st->radio_scroll = 0;
        bg_mp_radio_clamp_scroll(st);
        res |= BG_RES_REDRAW;
        break;
      case BG_ACT_CONFIRM:
        if (st->radio_selected >= 0 && st->radio_selected < cnt) {
          int ridx = bg_mp_radio_filtered_index(st, st->radio_selected);
          if (ridx >= 0 && ridx < st->radio_count) {
            st->playing_radio_menu = true;
            st->playing_radio_idx = ridx;
            st->started = true;
            st->paused = false;
            snprintf(st->radio_status, sizeof(st->radio_status), "NO AR: %.54s",
                     st->radios[ridx].title);
            res |= BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
          }
        } else if (st->radio_selected == cnt) {
          if (!st->radio_loading) {
            res |= BG_RES_RADIO_REFRESH | BG_RES_REDRAW;
          }
        } else {
          st->active_pane = (int)KP_OV_PANE_PLAYER;
          res |= BG_RES_REDRAW;
        }
        break;
      default:
        break;
    }
    return res;
  }

  /* ---------- PANE 2: TUYA SMART SIDE WINDOW (hideable separately in Mini-Player) ---------- */
  if (st->active_pane == (int)KP_OV_PANE_TUYA) {
    int total_rows = st->tuya_count + 2; /* 0..tuya_count-1 devices, tuya_count = Refresh, tuya_count+1 = Hide */
    switch (act) {
      case BG_ACT_NAV_UP:
        st->tuya_selected = (st->tuya_selected + total_rows - 1) % total_rows;
        bg_mp_tuya_clamp_scroll(st);
        res |= BG_RES_REDRAW;
        break;
      case BG_ACT_NAV_DOWN:
        st->tuya_selected = (st->tuya_selected + 1) % total_rows;
        bg_mp_tuya_clamp_scroll(st);
        res |= BG_RES_REDRAW;
        break;
      case BG_ACT_NAV_LEFT:
      case BG_ACT_NAV_RIGHT:
      case BG_ACT_CONFIRM:
        if (st->tuya_selected >= 0 && st->tuya_selected < st->tuya_count) {
          if (!st->tuya_devs[st->tuya_selected].pending) {
            st->tuya_req_idx = st->tuya_selected;
            res |= BG_RES_TUYA_TOGGLE | BG_RES_REDRAW;
          }
        } else if (act == BG_ACT_CONFIRM && st->tuya_selected == st->tuya_count) {
          if (!st->tuya_busy) {
            res |= BG_RES_TUYA_SCAN | BG_RES_REDRAW;
          }
        } else if (act == BG_ACT_CONFIRM && st->tuya_selected == st->tuya_count + 1) {
          st->tuya_window_open = false;
          st->active_pane = (int)KP_OV_PANE_PLAYER;
          res |= BG_RES_REDRAW | BG_RES_TUYA_VIS_CHANGED;
        }
        break;
      default:
        break;
    }
    return res;
  }

  /* The two icon rows share the existing action IDs with the renderer. */
  bool has_media = bg_mp_current_media(st, NULL, NULL, NULL, NULL, NULL);
  if (st->selected_row < 0 || st->selected_row >= KP_OV_ROW_COUNT) st->selected_row = 0;
  int id = st->selected_row;
  switch (act) {
    case BG_ACT_NAV_UP:
    case BG_ACT_NAV_DOWN: {
      static const int up[]   = {8,8,8,0,3,3,3,5,7};
      static const int down[] = {3,3,3,5,7,7,7,8,0};
      st->selected_row = act == BG_ACT_NAV_UP ? up[id] : down[id];
      return BG_RES_REDRAW;
    }
    case BG_ACT_NAV_LEFT:
    case BG_ACT_NAV_RIGHT: {
      bool right = act == BG_ACT_NAV_RIGHT;
      if (id == 3) {
        int volume = st->volume_pct + (right ? 10 : -10);
        st->volume_pct = volume < 0 ? 0 : volume > 100 ? 100 : volume;
        return BG_RES_VOLUME_CHANGED | BG_RES_REDRAW;
      }
      if (id == 7) {
        bool changed = !right || !st->tuya_window_open;
        st->tuya_window_open = right || !st->tuya_window_open;
        if (right) {
          st->active_pane = (int)KP_OV_PANE_TUYA;
          bg_mp_tuya_clamp_scroll(st);
        }
        return BG_RES_REDRAW | (changed ? BG_RES_TUYA_VIS_CHANGED : 0);
      }
      if (id == 6 && right && st->playing_radio_menu && st->track_count > 0) {
        st->playing_radio_menu = false;
        st->started = true;
        st->paused = false;
        return BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
      }
      static const int left[]  = {2,0,1,3,6,4,5,7,8};
      static const int next[]  = {1,2,0,3,5,6,4,7,8};
      st->selected_row = right ? next[id] : left[id];
      return BG_RES_REDRAW;
    }
    case BG_ACT_CONFIRM:
      if (st->selected_row == 0) {
        if (has_media) {
          if (!st->started) {
            st->started = true;
            st->paused = false;
            res |= BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
          } else {
            st->paused = !st->paused;
            res |= BG_RES_PAUSE_TOGGLED | BG_RES_REDRAW;
          }
        }
      } else if (st->selected_row == 1) {
        if (bg_mp_skip_media(st, 1, true)) {
          res |= BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
        }
      } else if (st->selected_row == 2) {
        if (bg_mp_skip_media(st, -1, false)) {
          res |= BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
        }
      } else if (st->selected_row == 3) {
        st->volume_pct = (st->volume_pct >= 100) ? 0 : (st->volume_pct + 10);
        if (st->volume_pct > 100) st->volume_pct = 100;
        res |= BG_RES_VOLUME_CHANGED | BG_RES_REDRAW;
      } else if (st->selected_row == 4) {
        st->shuffle = !st->shuffle;
        res |= BG_RES_REDRAW;
      } else if (st->selected_row == 5) {
        st->repeat_mode = (st->repeat_mode + 1) % 3;
        res |= BG_RES_REDRAW;
      } else if (st->selected_row == 6) {
        st->active_pane = (int)KP_OV_PANE_RADIO;
        bg_mp_radio_clamp_scroll(st);
        res |= BG_RES_REDRAW;
        if (st->radio_count == 0 && !st->radio_loading) res |= BG_RES_RADIO_REFRESH;
      } else if (st->selected_row == 7) {
        bool changed = !st->tuya_window_open;
        st->tuya_window_open = true;
        st->active_pane = (int)KP_OV_PANE_TUYA;
        bg_mp_tuya_clamp_scroll(st);
        res |= BG_RES_REDRAW;
        if (changed) res |= BG_RES_TUYA_VIS_CHANGED;
      } else if (st->selected_row == 8) {
        st->overlay_open = false;
        res |= BG_RES_CLOSE_OVERLAY;
      }
      break;
    default:
      break;
  }
  return res;
}

/* Pure, unit-testable IPC command handler (tab-separated protocol matching DavMP3). */
static unsigned int bg_mp_handle_ipc_line(BgMpState *st, const char *line, int64_t now_ms,
                                          long long *seek_delta_out, char *reply, size_t reply_cap) {
  if (!st || !line || !line[0] || !reply || reply_cap == 0) return BG_RES_NONE;
  reply[0] = 0;
  if (seek_delta_out) *seek_delta_out = 0;

  char buf[512];
  snprintf(buf, sizeof(buf), "%s", line);
  char *cmd = buf;
  char *arg1 = strchr(cmd, '\t');
  if (arg1) { *arg1++ = 0; }
  for (char *p = cmd; *p; p++) *p = (char)toupper((unsigned char)*p);

  if (!strcmp(cmd, "DIAG")) {
    const char *state = st->output_failed ? "output_error" : st->playback_failed ? "media_error" :
                        !st->started ? "idle" : st->paused ? "paused" :
                        st->output_ready ? "playing" : "loading";
    snprintf(reply, reply_cap, "OK\t%s\n", state);
    return BG_RES_NONE;
  }
  if (!strcmp(cmd, "READY")) {
    snprintf(reply, reply_cap, "OK\t%s\n",
             !st->auto_play && !st->started ? "idle" :
             st->started && !st->paused && st->output_ready ? "playing" : "waiting");
    return BG_RES_NONE;
  }
  if (!strcmp(cmd, "PING")) {
    snprintf(reply, reply_cap, "OK\tpong\n");
    return BG_RES_NONE;
  }
  if (!strcmp(cmd, "STATUS")) {
    const char *title = "";
    bool is_radio = false;
    int idx = 0, cnt = 0;
    (void)bg_mp_current_media(st, NULL, &title, &is_radio, &idx, &cnt);
    const char *state_s = (!st->started) ? "stopped" : (st->paused ? "paused" : "playing");
    int sleep_sec = 0;
    if (st->sleep_end_ms > now_ms) {
      sleep_sec = (int)((st->sleep_end_ms - now_ms + 999LL) / 1000LL);
    }
    char safe_title[160];
    snprintf(safe_title, sizeof(safe_title), "%.159s", title ? title : "");
    for (char *p = safe_title; *p; p++) {
      if (*p == '\t' || *p == '\r' || *p == '\n') *p = ' ';
    }
    snprintf(reply, reply_cap,
             "OK\tstate=%s\tidx=%d\tcnt=%d\tpos=%u\tdur=%u\tvol=%d\tmute=%d\tshuffle=%d\trepeat=%d\tsleep=%d\troute=%s\tbt=%d\tradio=%d\ttitle=%s\n",
             state_s, idx, cnt, st->pos_sec, st->dur_sec, st->volume_pct,
             st->mute ? 1 : 0, st->shuffle ? 1 : 0, st->repeat_mode, sleep_sec,
             st->route_is_hp ? "hp" : "spk", st->bt_active ? 1 : 0,
             is_radio ? 1 : 0, safe_title);
    return BG_RES_NONE;
  }
  if (!strcmp(cmd, "PLAY")) {
    if (arg1 && arg1[0] && st->track_count > 0) {
      int idx = atoi(arg1);
      if (idx < 0 || idx >= st->track_count) {
        snprintf(reply, reply_cap, "ERR\tbad_index\n");
        return BG_RES_NONE;
      }
      st->playing_radio_menu = false;
      st->current_index = idx;
      st->started = true;
      st->paused = false;
      snprintf(reply, reply_cap, "OK\n");
      return BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
    }
    if (!st->started) {
      st->started = true;
      st->paused = false;
      snprintf(reply, reply_cap, "OK\n");
      return BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
    }
    if (st->paused) {
      st->paused = false;
      snprintf(reply, reply_cap, "OK\n");
      return BG_RES_PAUSE_TOGGLED | BG_RES_REDRAW;
    }
    snprintf(reply, reply_cap, "OK\n");
    return BG_RES_NONE;
  }
  if (!strcmp(cmd, "PAUSE")) {
    if (st->started && !st->paused) {
      st->paused = true;
      snprintf(reply, reply_cap, "OK\n");
      return BG_RES_PAUSE_TOGGLED | BG_RES_REDRAW;
    }
    snprintf(reply, reply_cap, "OK\n");
    return BG_RES_NONE;
  }
  if (!strcmp(cmd, "TOGGLE")) {
    if (!st->started) {
      st->started = true;
      st->paused = false;
      snprintf(reply, reply_cap, "OK\n");
      return BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
    }
    st->paused = !st->paused;
    snprintf(reply, reply_cap, "OK\n");
    return BG_RES_PAUSE_TOGGLED | BG_RES_REDRAW;
  }
  if (!strcmp(cmd, "STOP")) {
    st->started = false;
    st->paused = true;
    snprintf(reply, reply_cap, "OK\n");
    return BG_RES_PAUSE_TOGGLED | BG_RES_REDRAW;
  }
  if (!strcmp(cmd, "NEXT")) {
    if (bg_mp_skip_media(st, 1, true)) {
      snprintf(reply, reply_cap, "OK\n");
      return BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
    }
    snprintf(reply, reply_cap, "ERR\tno_media\n");
    return BG_RES_NONE;
  }
  if (!strcmp(cmd, "PREV")) {
    if (bg_mp_skip_media(st, -1, false)) {
      snprintf(reply, reply_cap, "OK\n");
      return BG_RES_TRACK_CHANGED | BG_RES_REDRAW;
    }
    snprintf(reply, reply_cap, "ERR\tno_media\n");
    return BG_RES_NONE;
  }
  if (!strcmp(cmd, "SEEKREL") && arg1 && arg1[0]) {
    long long delta = strtoll(arg1, NULL, 10);
    if (seek_delta_out) *seek_delta_out = delta;
    snprintf(reply, reply_cap, "OK\n");
    return BG_RES_SEEK_REL | BG_RES_REDRAW;
  }
  if (!strcmp(cmd, "VOL") && arg1 && arg1[0]) {
    int v = atoi(arg1);
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    st->volume_pct = v;
    if (v > 0) st->mute = false;
    snprintf(reply, reply_cap, "OK\tvol=%d\n", st->volume_pct);
    return BG_RES_VOLUME_CHANGED | BG_RES_REDRAW;
  }
  if (!strcmp(cmd, "MUTE")) {
    if (!arg1 || !arg1[0] || !strcasecmp(arg1, "toggle")) {
      st->mute = !st->mute;
    } else {
      st->mute = bg_hw_parse_bool(arg1, st->mute);
    }
    snprintf(reply, reply_cap, "OK\tmute=%d\n", st->mute ? 1 : 0);
    return BG_RES_VOLUME_CHANGED | BG_RES_REDRAW;
  }
  if (!strcmp(cmd, "SHUFFLE")) {
    if (!arg1 || !arg1[0] || !strcasecmp(arg1, "toggle")) {
      st->shuffle = !st->shuffle;
    } else {
      st->shuffle = bg_hw_parse_bool(arg1, st->shuffle);
    }
    snprintf(reply, reply_cap, "OK\tshuffle=%d\n", st->shuffle ? 1 : 0);
    return BG_RES_REDRAW;
  }
  if (!strcmp(cmd, "REPEAT") && arg1 && arg1[0]) {
    if (!strcasecmp(arg1, "off") || !strcmp(arg1, "0")) st->repeat_mode = 0;
    else if (!strcasecmp(arg1, "one") || !strcmp(arg1, "1")) st->repeat_mode = 1;
    else if (!strcasecmp(arg1, "all") || !strcmp(arg1, "2")) st->repeat_mode = 2;
    else {
      snprintf(reply, reply_cap, "ERR\tbad_repeat\n");
      return BG_RES_NONE;
    }
    snprintf(reply, reply_cap, "OK\trepeat=%d\n", st->repeat_mode);
    return BG_RES_REDRAW;
  }
  if (!strcmp(cmd, "SLEEP") && arg1 && arg1[0]) {
    long mins = strtol(arg1, NULL, 10);
    if (mins <= 0) {
      st->sleep_end_ms = 0;
      st->sleep_fading = false;
      st->sleep_fade_gain = 1.0f;
      snprintf(reply, reply_cap, "OK\tsleep=0\n");
    } else {
      if (mins > 1440) mins = 1440;
      st->sleep_end_ms = now_ms + (int64_t)mins * 60000LL;
      st->sleep_fading = false;
      st->sleep_fade_gain = 1.0f;
      snprintf(reply, reply_cap, "OK\tsleep=%ld\n", mins);
    }
    return BG_RES_REDRAW;
  }
  if (!strcmp(cmd, "QUIT")) {
    st->quit_requested = true;
    snprintf(reply, reply_cap, "OK\tquitting\n");
    return BG_RES_QUIT;
  }
  snprintf(reply, reply_cap, "ERR\tunknown_cmd\n");
  return BG_RES_NONE;
}

static void bg_mp_fill_shared(KpOverlayShared *dst, const BgMpState *st) {
  if (!dst || !st) return;
  dst->swap_ab = swap_ab;
  dst->magic = KP_OV_MAGIC;
  dst->version = KP_OV_VERSION;
  const char *cur_uri = NULL;
  const char *cur_title = NULL;
  bool cur_is_radio = false;
  int cur_idx = 0;
  int cur_cnt = 0;
  (void)bg_mp_current_media(st, &cur_uri, &cur_title, &cur_is_radio, &cur_idx, &cur_cnt);

  dst->overlay_open = st->overlay_open ? 1u : 0u;
  dst->paused = (!st->started || st->paused) ? 1u : 0u;
  dst->is_radio = cur_is_radio ? 1u : 0u;
  dst->track_index = (uint32_t)(cur_idx >= 0 ? cur_idx : 0);
  dst->track_count = (uint32_t)(cur_cnt >= 0 ? cur_cnt : 0);
  dst->volume_pct = (uint32_t)(st->volume_pct >= 0 && st->volume_pct <= 100 ? st->volume_pct : 85);
  dst->selected_row = (uint32_t)(st->selected_row >= 0 && st->selected_row < KP_OV_ROW_COUNT
                                     ? st->selected_row
                                     : 0);
  dst->active_pane = (uint32_t)(st->active_pane >= 0 && st->active_pane <= (int)KP_OV_PANE_TUYA
                                    ? st->active_pane
                                    : 0);
  dst->tuya_window_open = st->tuya_window_open ? 1u : 0u;
  dst->shuffle = st->shuffle ? 1u : 0u;
  dst->repeat_mode = (uint32_t)(st->repeat_mode >= 0 && st->repeat_mode <= 2 ? st->repeat_mode : 0);
  dst->battery_pct = st->battery_pct;
  dst->pos_sec = st->pos_sec;
  dst->dur_sec = st->dur_sec;
  dst->toast_until_ms = st->toast_until_ms;
  dst->accent_r = st->accent_r;
  dst->accent_g = st->accent_g;
  dst->accent_b = st->accent_b;
  dst->has_music_tracks = (st->track_count > 0) ? 1u : 0u;
  dst->playing_radio_menu = st->playing_radio_menu ? 1u : 0u;

  snprintf(dst->clock_hhmm, sizeof(dst->clock_hhmm), "%.7s", st->clock_hhmm);
  snprintf(dst->title, sizeof(dst->title), "%.159s",
           (cur_title && cur_title[0]) ? cur_title : "Nenhuma faixa disponivel");
  snprintf(dst->toast_text, sizeof(dst->toast_text), "%.127s", st->toast_text);

  /* Populate Radio Menu visible slice */
  int rcnt = bg_mp_radio_filtered_count(st);
  int rsel = st->radio_selected;
  int rscr = st->radio_scroll;
  if (rsel < 0) rsel = 0;
  if (rsel > rcnt + 1) rsel = rcnt + 1;
  if (rscr < 0) rscr = 0;
  if (rcnt <= 0) {
    rscr = 0;
  } else {
    if (rsel < rcnt && rscr > rsel) rscr = rsel;
    if (rcnt > KP_OV_RADIO_VISIBLE && rscr > rcnt - KP_OV_RADIO_VISIBLE) {
      rscr = rcnt - KP_OV_RADIO_VISIBLE;
    }
  }
  dst->radio_filter = (uint32_t)(st->radio_filter >= 0 && st->radio_filter <= 3 ? st->radio_filter : 0);
  dst->radio_total = (uint32_t)rcnt;
  dst->radio_selected = (uint32_t)rsel;
  dst->radio_scroll = (uint32_t)rscr;
  dst->radio_loading = st->radio_loading ? 1u : 0u;
  snprintf(dst->radio_status, sizeof(dst->radio_status), "%.63s", st->radio_status);

  uint32_t rvis = 0;
  for (int i = 0; i < KP_OV_RADIO_VISIBLE && (rscr + i) < rcnt; i++) {
    int real_i = bg_mp_radio_filtered_index(st, rscr + i);
    if (real_i < 0 || real_i >= st->radio_count) break;
    const BgMpRadioItem *ri = &st->radios[real_i];
    KpOvRadioSlot *sl = &dst->radio_slots[rvis++];
    memset(sl, 0, sizeof(*sl));
    snprintf(sl->name, sizeof(sl->name), "%.47s", ri->title);
    snprintf(sl->tag, sizeof(sl->tag), "%.15s", ri->tag[0] ? ri->tag : "WEB");
    sl->is_playing = (st->started && !st->paused && cur_uri && !strcmp(cur_uri, ri->uri)) ? 1u : 0u;
    sl->is_fav = ri->is_fav ? 1u : 0u;
    sl->is_user = ri->is_user ? 1u : 0u;
  }
  dst->radio_visible_count = rvis;

  /* Populate Tuya Smart side window visible slice */
  int tcnt = st->tuya_count;
  int tsel = st->tuya_selected;
  int tscr = st->tuya_scroll;
  if (tsel < 0) tsel = 0;
  if (tsel > tcnt + 1) tsel = tcnt + 1;
  if (tscr < 0) tscr = 0;
  if (tcnt > KP_OV_TUYA_VISIBLE && tscr > tcnt - KP_OV_TUYA_VISIBLE) {
    tscr = tcnt - KP_OV_TUYA_VISIBLE;
  }
  dst->tuya_linked = st->tuya_linked ? 1u : 0u;
  dst->tuya_total = (uint32_t)tcnt;
  dst->tuya_selected = (uint32_t)tsel;
  dst->tuya_scroll = (uint32_t)tscr;
  dst->tuya_busy = st->tuya_busy ? 1u : 0u;
  snprintf(dst->tuya_status, sizeof(dst->tuya_status), "%.63s", st->tuya_status);

  uint32_t tvis = 0;
  for (int i = 0; i < KP_OV_TUYA_VISIBLE && (tscr + i) < tcnt; i++) {
    const BgMpTuyaDev *td = &st->tuya_devs[tscr + i];
    KpOvTuyaSlot *sl = &dst->tuya_slots[tvis++];
    memset(sl, 0, sizeof(*sl));
    snprintf(sl->name, sizeof(sl->name), "%.39s", td->name);
    snprintf(sl->meta, sizeof(sl->meta), "%.14s %.7s",
             td->room[0] ? td->room : "SMART",
             td->kind[0] ? td->kind : "");
    sl->power_on = td->power_on ? 1u : 0u;
    sl->online = td->online ? 1u : 0u;
    sl->pending = td->pending ? 1u : 0u;
  }
  dst->tuya_visible_count = tvis;

  __atomic_add_fetch(&dst->seq, 1u, __ATOMIC_RELEASE);
}

#ifndef KPLAYER_BG_MINIPLAYER_TEST_ONLY

/* ==================== SHARED MEMORY OVERLAY BRIDGE ==================== */

static int bg_mp_read_battery_pct(void) {
  static const char *const paths[] = {
      "/sys/class/power_supply/battery/capacity",
      "/sys/class/power_supply/BAT0/capacity",
      "/sys/class/power_supply/rk817-battery/capacity",
      "/sys/class/power_supply/axp20x-battery/capacity",
  };
  for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
    FILE *f = fopen(paths[i], "r");
    if (!f) continue;
    int val = -1;
    int ok = fscanf(f, "%d", &val);
    fclose(f);
    if (ok == 1 && val >= 0 && val <= 100) return val;
  }
  return -1;
}

static void bg_mp_update_clock(BgMpState *st) {
  if (!st) return;
  time_t t = time(NULL);
  struct tm tm_buf;
  if (localtime_r(&t, &tm_buf)) {
    snprintf(st->clock_hhmm, sizeof(st->clock_hhmm), "%02d:%02d",
             tm_buf.tm_hour, tm_buf.tm_min);
  }
}

static void bg_mp_trigger_toast(BgMpState *st, const char *text, int64_t now_ms) {
  if (!st || !text || !text[0]) return;
  snprintf(st->toast_text, sizeof(st->toast_text), "%.127s", text);
  st->toast_until_ms = now_ms + 2400;
}

static KpOverlayShared *bg_mp_shm_open(const BgMpState *st) {
  const char *path = getenv("KPLAYER_OVERLAY_SHM");
  if (!path || !path[0]) return NULL;
  int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0666);
  if (fd < 0) {
    (void)unlink(path);
    fd = open(path, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
  }
  if (fd < 0) return NULL;
  /* Ensure non-root EmulationStation / game processes (e.g. user ark) have RW access even under root systemd umask */
  (void)fchmod(fd, 0666);
  if (ftruncate(fd, (off_t)sizeof(KpOverlayShared)) != 0) {
    close(fd);
    return NULL;
  }
  void *m = mmap(NULL, sizeof(KpOverlayShared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  close(fd);
  if (m == MAP_FAILED) return NULL;
  KpOverlayShared *shm = (KpOverlayShared *)m;
  if (shm->magic == KP_OV_MAGIC && shm->version == KP_OV_VERSION) {
    /* Preserve live hook heartbeats on daemon restart so EmulationStation never loses sync */
    shm->swallow_until_ms = 0;
    bg_mp_fill_shared(shm, st);
  } else {
    memset(shm, 0, sizeof(*shm));
    shm->version = KP_OV_VERSION;
    bg_mp_fill_shared(shm, st);
    __atomic_store_n(&shm->magic, KP_OV_MAGIC, __ATOMIC_RELEASE);
  }
  return shm;
}

static void bg_mp_shm_close(KpOverlayShared *shm) {
  if (!shm) return;
  shm->overlay_open = 0;
  shm->swallow_until_ms = 0;
  __atomic_add_fetch(&shm->seq, 1u, __ATOMIC_RELEASE);
  munmap(shm, sizeof(KpOverlayShared));
}

/* ==================== /dev/fb0 FALLBACK RENDERER ==================== */

typedef struct {
  int fd;
  uint8_t *map;
  size_t map_len;
  struct fb_var_screeninfo vinfo;
  struct fb_fix_screeninfo finfo;
  int box_x;
  int box_y;
  int box_w;
  int box_h;
  uint8_t *saved_pixels;
  size_t saved_row_bytes;
  bool has_saved;
} BgFbOverlay;

static void bg_fb_put_pixel(BgFbOverlay *fb, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
  if (!fb || !fb->map) return;
  if (x < 0 || y < 0 || x >= (int)fb->vinfo.xres || y >= (int)fb->vinfo.yres) return;
  size_t bpp = fb->vinfo.bits_per_pixel / 8;
  size_t off = ((size_t)(y + (int)fb->vinfo.yoffset) * fb->finfo.line_length) +
               ((size_t)(x + (int)fb->vinfo.xoffset) * bpp);
  if (off + bpp > fb->map_len) return;
  if (fb->vinfo.bits_per_pixel == 32) {
    uint32_t px = ((uint32_t)r << fb->vinfo.red.offset) |
                  ((uint32_t)g << fb->vinfo.green.offset) |
                  ((uint32_t)b << fb->vinfo.blue.offset);
    if (fb->vinfo.transp.length > 0) px |= (0xFFu << fb->vinfo.transp.offset);
    memcpy(fb->map + off, &px, 4);
  } else if (fb->vinfo.bits_per_pixel == 16) {
    uint16_t px = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
    memcpy(fb->map + off, &px, 2);
  }
}

static bool bg_fb_open(BgFbOverlay *fb) {
  memset(fb, 0, sizeof(*fb));
  fb->fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
  if (fb->fd < 0) return false;
  if (ioctl(fb->fd, FBIOGET_FSCREENINFO, &fb->finfo) < 0 ||
      ioctl(fb->fd, FBIOGET_VSCREENINFO, &fb->vinfo) < 0) {
    close(fb->fd);
    fb->fd = -1;
    return false;
  }
  if ((fb->vinfo.bits_per_pixel != 32 && fb->vinfo.bits_per_pixel != 16) ||
      fb->vinfo.xres < 240 || fb->vinfo.yres < 180) {
    close(fb->fd);
    fb->fd = -1;
    return false;
  }
  fb->map_len = (size_t)fb->finfo.smem_len;
  if (fb->map_len == 0) {
    fb->map_len = (size_t)fb->finfo.line_length * fb->vinfo.yres_virtual;
  }
  fb->map = (uint8_t *)mmap(NULL, fb->map_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb->fd, 0);
  if (fb->map == MAP_FAILED) {
    fb->map = NULL;
    close(fb->fd);
    fb->fd = -1;
    return false;
  }
  int sw = (int)fb->vinfo.xres;
  int sh = (int)fb->vinfo.yres;
  kp_ov_compute_rect(sw, sh, &fb->box_x, &fb->box_y, &fb->box_w, &fb->box_h);

  size_t bpp = fb->vinfo.bits_per_pixel / 8;
  fb->saved_row_bytes = (size_t)fb->box_w * bpp;
  fb->saved_pixels = (uint8_t *)malloc(fb->saved_row_bytes * (size_t)fb->box_h);
  if (fb->saved_pixels) {
    for (int row = 0; row < fb->box_h; row++) {
      size_t off = ((size_t)(fb->box_y + row + (int)fb->vinfo.yoffset) * fb->finfo.line_length) +
                   ((size_t)(fb->box_x + (int)fb->vinfo.xoffset) * bpp);
      if (off + fb->saved_row_bytes <= fb->map_len) {
        memcpy(fb->saved_pixels + (size_t)row * fb->saved_row_bytes,
               fb->map + off, fb->saved_row_bytes);
      }
    }
    fb->has_saved = true;
  }
  return true;
}

static void bg_fb_render(BgFbOverlay *fb, const BgMpState *st) {
  if (!fb || !fb->map || !st) return;
  if (fb->fd >= 0) {
    struct fb_var_screeninfo live_v;
    if (ioctl(fb->fd, FBIOGET_VSCREENINFO, &live_v) == 0 &&
        live_v.xres == fb->vinfo.xres && live_v.yres == fb->vinfo.yres) {
      fb->vinfo.xoffset = live_v.xoffset;
      fb->vinfo.yoffset = live_v.yoffset;
    }
  }
  uint32_t *rgba = (uint32_t *)malloc((size_t)KP_OV_CARD_W * KP_OV_CARD_H * sizeof(uint32_t));
  if (!rgba) return;
  KpOverlayShared tmp;
  memset(&tmp, 0, sizeof(tmp));
  bg_mp_fill_shared(&tmp, st);
  kp_ov_render_rgba(&tmp, rgba);
  size_t bpp = fb->vinfo.bits_per_pixel / 8;
  for (int yy = 0; yy < fb->box_h; yy++) {
    int sy = (yy * KP_OV_CARD_H) / fb->box_h;
    for (int xx = 0; xx < fb->box_w; xx++) {
      int sx = (xx * KP_OV_CARD_W) / fb->box_w;
      uint32_t px = rgba[(size_t)sy * KP_OV_CARD_W + (size_t)sx];
      uint8_t a = (uint8_t)((px >> 24) & 0xFFu);
      if (a == 0) continue; /* Preserve rounded outer corners without painting black squares */
      uint8_t r = (uint8_t)(px & 0xFFu);
      uint8_t g = (uint8_t)((px >> 8) & 0xFFu);
      uint8_t b = (uint8_t)((px >> 16) & 0xFFu);
      if (a < 255 && fb->has_saved && fb->saved_pixels) {
        uint8_t br = 12, bg_c = 15, bb = 20;
        const uint8_t *sp = fb->saved_pixels + (size_t)yy * fb->saved_row_bytes + (size_t)xx * bpp;
        if (fb->vinfo.bits_per_pixel == 32) {
          uint32_t dpx = 0;
          memcpy(&dpx, sp, 4);
          br = (uint8_t)((dpx >> fb->vinfo.red.offset) & 0xFFu);
          bg_c = (uint8_t)((dpx >> fb->vinfo.green.offset) & 0xFFu);
          bb = (uint8_t)((dpx >> fb->vinfo.blue.offset) & 0xFFu);
        } else if (fb->vinfo.bits_per_pixel == 16) {
          uint16_t dpx = 0;
          memcpy(&dpx, sp, 2);
          br = (uint8_t)(((dpx >> 11) & 0x1Fu) << 3);
          bg_c = (uint8_t)(((dpx >> 5) & 0x3Fu) << 2);
          bb = (uint8_t)((dpx & 0x1Fu) << 3);
        }
        int inv = 255 - (int)a;
        r = (uint8_t)(((int)r * a + (int)br * inv) / 255);
        g = (uint8_t)(((int)g * a + (int)bg_c * inv) / 255);
        b = (uint8_t)(((int)b * a + (int)bb * inv) / 255);
      }
      bg_fb_put_pixel(fb, fb->box_x + xx, fb->box_y + yy, r, g, b);
    }
  }
  free(rgba);
}

static void bg_fb_close(BgFbOverlay *fb) {
  if (!fb) return;
  if (fb->map && fb->has_saved && fb->saved_pixels) {
    size_t bpp = fb->vinfo.bits_per_pixel / 8;
    for (int row = 0; row < fb->box_h; row++) {
      size_t off = ((size_t)(fb->box_y + row + (int)fb->vinfo.yoffset) * fb->finfo.line_length) +
                   ((size_t)(fb->box_x + (int)fb->vinfo.xoffset) * bpp);
      if (off + fb->saved_row_bytes <= fb->map_len) {
        memcpy(fb->map + off,
               fb->saved_pixels + (size_t)row * fb->saved_row_bytes,
               fb->saved_row_bytes);
      }
    }
  }
  free(fb->saved_pixels);
  fb->saved_pixels = NULL;
  fb->has_saved = false;
  if (fb->map) {
    munmap(fb->map, fb->map_len);
    fb->map = NULL;
  }
  if (fb->fd >= 0) {
    close(fb->fd);
    fb->fd = -1;
  }
}

/* ==================== EVIOCGKEY / EVIOCGABS R36S INPUT POLLING ==================== */

typedef struct {
  int fd;
  int event_idx;
  bool is_gamepad;
  char name[96];
  int l3_code;
  int r3_code;
  int trainer_key_code;
  int start_code;
  int l2_code;
  int r2_code;
  int l2_axis;
  int r2_axis;
  int l2_axis_thresh;
  int r2_axis_thresh;
  int confirm_code;
  int close_code;
  int up_code;
  int down_code;
  int left_code;
  int right_code;
  bool has_hat0x;
  bool has_hat0y;
} BgEvdevDev;

typedef struct {
  BgEvdevDev devs[BG_MP_MAX_EVDEV];
  int count;
  bool grabbed;
  bool prev_l3_r3;
  bool prev_r2;
  bool prev_l2;
  bool prev_confirm;
  bool prev_close;
  bool prev_up;
  bool prev_down;
  bool prev_left;
  bool prev_right;
  int64_t last_action_ms;
  int64_t last_scan_ms;
} BgEvdevSet;

static bool bg_evdev_test_bit(const unsigned long *bits, int bit) {
  if (bit < 0) return false;
  const int bpl = (int)(8 * sizeof(unsigned long));
  return (bits[bit / bpl] & (1UL << (bit % bpl))) != 0;
}

static bool bg_evdev_has_event_idx(const BgEvdevSet *ev, int idx) {
  for (int i = 0; i < ev->count; i++) {
    if (ev->devs[i].fd >= 0 && ev->devs[i].event_idx == idx) return true;
  }
  return false;
}

static void bg_evdev_configure_device(BgEvdevDev *d) {
  d->l3_code = -1;
  d->r3_code = -1;
  d->trainer_key_code = -1;
  d->start_code = -1;
  d->l2_code = -1;
  d->r2_code = -1;
  d->l2_axis = -1;
  d->r2_axis = -1;
  d->l2_axis_thresh = 64;
  d->r2_axis_thresh = 64;
  d->confirm_code = -1;
  d->close_code = -1;
  d->up_code = -1;
  d->down_code = -1;
  d->left_code = -1;
  d->right_code = -1;
  d->has_hat0x = false;
  d->has_hat0y = false;

  unsigned long keybits[(KEY_MAX / (8 * sizeof(unsigned long))) + 2];
  unsigned long absbits[(ABS_MAX / (8 * sizeof(unsigned long))) + 2];
  memset(keybits, 0, sizeof(keybits));
  memset(absbits, 0, sizeof(absbits));
  (void)ioctl(d->fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits);
  (void)ioctl(d->fd, EVIOCGBIT(EV_ABS, sizeof(absbits)), absbits);

  /* Build exact SDL2 Linux button & axis index tables */
  int btn_codes[BG_MP_MAX_CODES];
  int nbtns = 0;
  for (int c = BTN_JOYSTICK; c < KEY_MAX && nbtns < BG_MP_MAX_CODES; c++) {
    if (bg_evdev_test_bit(keybits, c)) btn_codes[nbtns++] = c;
  }
  for (int c = BTN_MISC; c < BTN_JOYSTICK && nbtns < BG_MP_MAX_CODES; c++) {
    if (bg_evdev_test_bit(keybits, c)) btn_codes[nbtns++] = c;
  }

  int abs_codes[BG_MP_MAX_CODES];
  int nabs = 0;
  for (int a = 0; a < ABS_MAX && nabs < BG_MP_MAX_CODES; a++) {
    if (a >= ABS_HAT0X && a <= ABS_HAT3Y) continue;
    if (bg_evdev_test_bit(absbits, a)) abs_codes[nabs++] = a;
  }

  d->has_hat0x = bg_evdev_test_bit(absbits, ABS_HAT0X);
  d->has_hat0y = bg_evdev_test_bit(absbits, ABS_HAT0Y);
  d->is_gamepad = (nbtns >= 6);

  if (d->is_gamepad) {
    const char *sdl_cfg = getenv("SDL_GAMECONTROLLERCONFIG");
    BgSdlMap sm;
    bg_sdl_map_reset(&sm);
    bool mapped = false;
    if (sdl_cfg && sdl_cfg[0]) {
      mapped = bg_mp_parse_sdl_mapping(sdl_cfg, d->name, &sm) && sm.valid;
    }
    if (!mapped) {
      const char *sdl_file = getenv("SDL_GAMECONTROLLERCONFIG_FILE");
      if (sdl_file && sdl_file[0]) {
        mapped = bg_mp_load_sdl_mapping_file(sdl_file, d->name, &sm) && sm.valid;
      }
    }
    if (!mapped) {
      static const char *const db_paths[] = {
          "/storage/roms/ports/PortMaster/gamecontrollerdb.txt",
          "/roms/ports/PortMaster/gamecontrollerdb.txt",
          "/roms2/ports/PortMaster/gamecontrollerdb.txt",
          "/opt/system/Tools/PortMaster/gamecontrollerdb.txt",
          "/usr/share/sdl2/gamecontrollerdb.txt",
          "/etc/gamecontrollerdb.txt",
      };
      for (size_t i = 0; i < sizeof(db_paths) / sizeof(db_paths[0]) && !mapped; i++) {
        mapped = bg_mp_load_sdl_mapping_file(db_paths[i], d->name, &sm) && sm.valid;
      }
    }
    if (mapped && sm.valid) {
      if (sm.l3_btn >= 0 && sm.l3_btn < nbtns) d->l3_code = btn_codes[sm.l3_btn];
      if (sm.r3_btn >= 0 && sm.r3_btn < nbtns) d->r3_code = btn_codes[sm.r3_btn];
      if (sm.start_btn >= 0 && sm.start_btn < nbtns) d->start_code = btn_codes[sm.start_btn];
      if (sm.l2_btn >= 0 && sm.l2_btn < nbtns) d->l2_code = btn_codes[sm.l2_btn];
      if (sm.r2_btn >= 0 && sm.r2_btn < nbtns) d->r2_code = btn_codes[sm.r2_btn];
      if (sm.l2_axis >= 0 && sm.l2_axis < nabs) d->l2_axis = abs_codes[sm.l2_axis];
      if (sm.r2_axis >= 0 && sm.r2_axis < nabs) d->r2_axis = abs_codes[sm.r2_axis];
      if (sm.a_btn >= 0 && sm.a_btn < nbtns) d->confirm_code = btn_codes[sm.a_btn];
      if (sm.b_btn >= 0 && sm.b_btn < nbtns) d->close_code = btn_codes[sm.b_btn];
      if (sm.dpup_btn >= 0 && sm.dpup_btn < nbtns) d->up_code = btn_codes[sm.dpup_btn];
      if (sm.dpdown_btn >= 0 && sm.dpdown_btn < nbtns) d->down_code = btn_codes[sm.dpdown_btn];
      if (sm.dpleft_btn >= 0 && sm.dpleft_btn < nbtns) d->left_code = btn_codes[sm.dpleft_btn];
      if (sm.dpright_btn >= 0 && sm.dpright_btn < nbtns) d->right_code = btn_codes[sm.dpright_btn];
    }

    /* Hardware-safe fallbacks for R36S / GO-Super / standard Linux gamepads */
    if (d->l3_code < 0) {
      if (bg_evdev_test_bit(keybits, BTN_THUMBL)) d->l3_code = BTN_THUMBL;
      else if (bg_evdev_test_bit(keybits, BTN_TRIGGER_HAPPY3)) d->l3_code = BTN_TRIGGER_HAPPY3;
      else if (bg_evdev_test_bit(keybits, BTN_TRIGGER_HAPPY5)) d->l3_code = BTN_TRIGGER_HAPPY5;
    }
    if (d->r3_code < 0) {
      if (bg_evdev_test_bit(keybits, BTN_THUMBR)) d->r3_code = BTN_THUMBR;
      else if (bg_evdev_test_bit(keybits, BTN_TRIGGER_HAPPY4)) d->r3_code = BTN_TRIGGER_HAPPY4;
      else if (bg_evdev_test_bit(keybits, BTN_TRIGGER_HAPPY6)) d->r3_code = BTN_TRIGGER_HAPPY6;
    }
    if (d->start_code < 0) {
      if (bg_evdev_test_bit(keybits, BTN_START)) d->start_code = BTN_START;
      else if (bg_evdev_test_bit(keybits, BTN_TRIGGER_HAPPY2)) d->start_code = BTN_TRIGGER_HAPPY2;
    }
    if (d->l2_code < 0 && bg_evdev_test_bit(keybits, BTN_TL2)) d->l2_code = BTN_TL2;
    if (d->r2_code < 0 && bg_evdev_test_bit(keybits, BTN_TR2)) d->r2_code = BTN_TR2;
    if (d->l2_code < 0 && d->l2_axis < 0 && bg_evdev_test_bit(absbits, ABS_Z)) d->l2_axis = ABS_Z;
    if (d->r2_code < 0 && d->r2_axis < 0 && bg_evdev_test_bit(absbits, ABS_RZ)) d->r2_axis = ABS_RZ;
    if (d->confirm_code < 0 && bg_evdev_test_bit(keybits, BTN_SOUTH)) d->confirm_code = BTN_SOUTH;
    if (d->close_code < 0 && bg_evdev_test_bit(keybits, BTN_EAST)) d->close_code = BTN_EAST;
    if (d->up_code < 0 && bg_evdev_test_bit(keybits, BTN_DPAD_UP)) d->up_code = BTN_DPAD_UP;
    if (d->down_code < 0 && bg_evdev_test_bit(keybits, BTN_DPAD_DOWN)) d->down_code = BTN_DPAD_DOWN;
    if (d->left_code < 0 && bg_evdev_test_bit(keybits, BTN_DPAD_LEFT)) d->left_code = BTN_DPAD_LEFT;
    if (d->right_code < 0 && bg_evdev_test_bit(keybits, BTN_DPAD_RIGHT)) d->right_code = BTN_DPAD_RIGHT;

    struct input_absinfo ai;
    if (d->l2_axis >= 0 && ioctl(d->fd, EVIOCGABS(d->l2_axis), &ai) == 0) {
      d->l2_axis_thresh = ai.minimum + ((ai.maximum - ai.minimum) / 2);
    }
    if (d->r2_axis >= 0 && ioctl(d->fd, EVIOCGABS(d->r2_axis), &ai) == 0) {
      d->r2_axis_thresh = ai.minimum + ((ai.maximum - ai.minimum) / 2);
    }

    fprintf(stderr,
            "bg_miniplayer: gamepad event%d '%s' (btns=%d, l3=%d, r3=%d, l2=%d/a%d, r2=%d/a%d, ok=%d, close=%d, dpad=%d/%d/%d/%d, hat=%d/%d)\n",
            d->event_idx, d->name, nbtns, d->l3_code, d->r3_code,
            d->l2_code, d->l2_axis, d->r2_code, d->r2_axis,
            d->confirm_code, d->close_code, d->up_code, d->down_code,
            d->left_code, d->right_code, d->has_hat0x ? 1 : 0, d->has_hat0y ? 1 : 0);
  } else {
    /* Keyboard / virtual uinput keyboard fallback */
    d->trainer_key_code = KEY_F8;
    d->start_code = KEY_TAB;
    d->l2_code = KEY_PAGEUP;
    d->r2_code = KEY_PAGEDOWN;
    d->confirm_code = KEY_ENTER;
    d->close_code = KEY_BACKSPACE;
    d->up_code = KEY_UP;
    d->down_code = KEY_DOWN;
    d->left_code = KEY_LEFT;
    d->right_code = KEY_RIGHT;
  }
}

static void bg_evdev_scan_devices(BgEvdevSet *ev) {
  if (!ev) return;
  for (int idx = 0; idx < 24 && ev->count < BG_MP_MAX_EVDEV; idx++) {
    if (bg_evdev_has_event_idx(ev, idx)) continue;
    char path[64];
    snprintf(path, sizeof(path), "/dev/input/event%d", idx);
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) continue;
    unsigned long evbits[4];
    memset(evbits, 0, sizeof(evbits));
    if (ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) < 0 ||
        !bg_evdev_test_bit(evbits, EV_KEY)) {
      close(fd);
      continue;
    }
    char name[96] = "";
    if (ioctl(fd, EVIOCGNAME(sizeof(name)), name) >= 0) {
      if (strstr(name, "Power Button") || strstr(name, "pwrkey") ||
          strstr(name, "rk805") || strstr(name, "Headset")) {
        close(fd);
        continue;
      }
    }
    BgEvdevDev *d = &ev->devs[ev->count++];
    memset(d, 0, sizeof(*d));
    d->fd = fd;
    d->event_idx = idx;
    snprintf(d->name, sizeof(d->name), "%.95s", name[0] ? name : path);
    bg_evdev_configure_device(d);
    if (ev->grabbed) {
      (void)ioctl(d->fd, EVIOCGRAB, 1);
    }
  }
  ev->last_scan_ms = kp_ov_now_ms();
}

static void bg_evdev_open_all(BgEvdevSet *ev) {
  memset(ev, 0, sizeof(*ev));
  for (int i = 0; i < BG_MP_MAX_EVDEV; i++) ev->devs[i].fd = -1;
  bg_evdev_scan_devices(ev);
}

static void bg_evdev_set_grab(BgEvdevSet *ev, bool grab) {
  if (!ev || ev->grabbed == grab) return;
  for (int i = 0; i < ev->count; i++) {
    if (ev->devs[i].fd >= 0) {
      (void)ioctl(ev->devs[i].fd, EVIOCGRAB, grab ? 1 : 0);
    }
  }
  ev->grabbed = grab;
}

static bool bg_evdev_any_button_down(const BgEvdevSet *ev) {
  if (!ev) return false;
  return ev->prev_l3_r3 || ev->prev_r2 || ev->prev_l2 ||
         ev->prev_confirm || ev->prev_close || ev->prev_up || ev->prev_down ||
         ev->prev_left || ev->prev_right;
}

static void bg_evdev_close_all(BgEvdevSet *ev) {
  if (!ev) return;
  bg_evdev_set_grab(ev, false);
  for (int i = 0; i < ev->count; i++) {
    if (ev->devs[i].fd >= 0) {
      close(ev->devs[i].fd);
      ev->devs[i].fd = -1;
    }
  }
  ev->count = 0;
}

static bool bg_evdev_key_down(const unsigned long *state, int code) {
  return code >= 0 && code < KEY_MAX && bg_evdev_test_bit(state, code);
}

static BgMpAction bg_evdev_poll_action(BgEvdevSet *ev) {
  if (!ev) return BG_ACT_NONE;
  int64_t now = kp_ov_now_ms();
  if (now - ev->last_scan_ms >= 2000) {
    bg_evdev_scan_devices(ev);
  }

  bool cur_l3 = false;
  bool cur_r3 = false;
  bool cur_trainer_key = false;
  bool cur_r2 = false;
  bool cur_l2 = false;
  bool cur_confirm = false;
  bool cur_close = false;
  bool cur_up = false;
  bool cur_down = false;
  bool cur_left = false;
  bool cur_right = false;

  unsigned long kstate[(KEY_MAX / (8 * sizeof(unsigned long))) + 2];
  struct input_event drain[16];

  for (int i = 0; i < ev->count; i++) {
    BgEvdevDev *d = &ev->devs[i];
    if (d->fd < 0) continue;

    /* Drain any non-grabbed unread events to keep kernel queue empty */
    while (read(d->fd, drain, sizeof(drain)) > 0) {
    }

    /* Live kernel hardware key bitmap: bypasses EVIOCGRAB from gptokeyb! */
    memset(kstate, 0, sizeof(kstate));
    if (ioctl(d->fd, EVIOCGKEY(sizeof(kstate)), kstate) < 0) {
      if (errno == ENODEV) {
        close(d->fd);
        d->fd = -1;
      }
      continue;
    }

    if (bg_evdev_key_down(kstate, d->l3_code)) cur_l3 = true;
    if (bg_evdev_key_down(kstate, d->r3_code)) cur_r3 = true;
    if (bg_evdev_key_down(kstate, d->trainer_key_code)) cur_trainer_key = true;
    if (bg_evdev_key_down(kstate, d->r2_code)) cur_r2 = true;
    if (bg_evdev_key_down(kstate, d->l2_code)) cur_l2 = true;
    if (bg_evdev_key_down(kstate, swap_ab ? d->close_code : d->confirm_code) ||
        bg_evdev_key_down(kstate, d->start_code)) {
      cur_confirm = true;
    }
    if (bg_evdev_key_down(kstate, swap_ab ? d->confirm_code : d->close_code) ||
        (!d->is_gamepad && bg_evdev_key_down(kstate, KEY_ESC))) {
      cur_close = true;
    }
    if (bg_evdev_key_down(kstate, d->up_code)) cur_up = true;
    if (bg_evdev_key_down(kstate, d->down_code)) cur_down = true;
    if (bg_evdev_key_down(kstate, d->left_code)) cur_left = true;
    if (bg_evdev_key_down(kstate, d->right_code)) cur_right = true;

    struct input_absinfo ai;
    if (d->r2_axis >= 0 && ioctl(d->fd, EVIOCGABS(d->r2_axis), &ai) == 0) {
      if (ai.value > d->r2_axis_thresh) cur_r2 = true;
    }
    if (d->l2_axis >= 0 && ioctl(d->fd, EVIOCGABS(d->l2_axis), &ai) == 0) {
      if (ai.value > d->l2_axis_thresh) cur_l2 = true;
    }
    if (d->has_hat0y && ioctl(d->fd, EVIOCGABS(ABS_HAT0Y), &ai) == 0) {
      if (ai.value < 0) cur_up = true;
      else if (ai.value > 0) cur_down = true;
    }
    if (d->has_hat0x && ioctl(d->fd, EVIOCGABS(ABS_HAT0X), &ai) == 0) {
      if (ai.value < 0) cur_left = true;
      else if (ai.value > 0) cur_right = true;
    }
  }

  bool cur_l3_r3 = (cur_l3 && cur_r3) || cur_trainer_key;

  BgMpAction act = BG_ACT_NONE;
  if (cur_l3_r3 && !ev->prev_l3_r3) {
    act = BG_ACT_L3_R3;
  } else if (cur_r2 && !ev->prev_r2) {
    act = BG_ACT_R2;
  } else if (cur_l2 && !ev->prev_l2) {
    act = BG_ACT_L2;
  } else if (cur_confirm && !ev->prev_confirm) {
    act = BG_ACT_CONFIRM;
  } else if (cur_close && !ev->prev_close) {
    act = BG_ACT_CLOSE;
  } else if (cur_up && !ev->prev_up) {
    act = BG_ACT_NAV_UP;
  } else if (cur_down && !ev->prev_down) {
    act = BG_ACT_NAV_DOWN;
  } else if (cur_left && !ev->prev_left) {
    act = BG_ACT_NAV_LEFT;
  } else if (cur_right && !ev->prev_right) {
    act = BG_ACT_NAV_RIGHT;
  }

  ev->prev_l3_r3 = cur_l3_r3;
  ev->prev_r2 = cur_r2;
  ev->prev_l2 = cur_l2;
  ev->prev_confirm = cur_confirm;
  ev->prev_close = cur_close;
  ev->prev_up = cur_up;
  ev->prev_down = cur_down;
  ev->prev_left = cur_left;
  ev->prev_right = cur_right;

  if (act != BG_ACT_NONE) {
    if ((act == BG_ACT_L3_R3 || act == BG_ACT_R2 || act == BG_ACT_L2 || act == BG_ACT_CONFIRM) &&
        (now - ev->last_action_ms) < BG_MP_DEBOUNCE_MS) {
      return BG_ACT_NONE;
    }
    ev->last_action_ms = now;
  }
  return act;
}

/* ==================== HEADLESS LIBVLC DAEMON ENTRY POINT ==================== */

static volatile sig_atomic_t bg_mp_running = 1;

static void bg_mp_on_signal(int sig) {
  (void)sig;
  bg_mp_running = 0;
}

static void bg_mp_signal_game(pid_t game_pid, int sig) {
  if (game_pid <= 1) return;
  if (kill(-game_pid, sig) != 0) {
    (void)kill(game_pid, sig);
  }
}

static bool bg_mp_game_alive(pid_t game_pid) {
  if (game_pid <= 1) return true;
  if (kill(game_pid, 0) == 0) return true;
  return errno != ESRCH;
}

static bool bg_mp_main_lock_active(void) {
  FILE *f = fopen(KP_OV_MAIN_LOCK_PATH, "r");
  if (!f) return false;
  long pid_val = 0;
  int ok = fscanf(f, "%ld", &pid_val);
  fclose(f);
  if (ok != 1 || pid_val <= 1) return false;
  pid_t p = (pid_t)pid_val;
  if (p == getpid()) return false;
  if (kill(p, 0) == 0) return true;
  return errno != ESRCH;
}

static FILE *bg_mp_log_fp = NULL;

static void bg_mp_log_open(void) {
  if (bg_mp_log_fp) return;
  const char *gdir = getenv("KPLAYER_GAMEDIR");
  if (!gdir || !gdir[0]) return;
  char path[PATH_MAX];
  snprintf(path, sizeof(path), "%.900s/miniplayer.log", gdir);
  bg_mp_log_fp = fopen(path, "w");
  if (bg_mp_log_fp) {
    setvbuf(bg_mp_log_fp, NULL, _IOLBF, 0);
  }
}

static void bg_mp_log_close(void) {
  if (bg_mp_log_fp) {
    fclose(bg_mp_log_fp);
    bg_mp_log_fp = NULL;
  }
}

static void bg_mp_log(const char *fmt, ...) {
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  fprintf(stderr, "%s\n", buf);
  if (bg_mp_log_fp) {
    fprintf(bg_mp_log_fp, "%s\n", buf);
    fflush(bg_mp_log_fp);
  }
}

/* Probe shared-mixing ALSA playback devices FIRST (default / plug:kp_dmix / pipewire /
 * pulse / plug:dmix) so game + Mini-Player mix simultaneously. Fall back to sysdefault /
 * plughw:0,0 ONLY if every shared mixer fails to open so the player never stays silent. */
static const char *bg_mp_probe_alsa_device(void) {
  static const char *const candidates[] = {
      "default",
      "plug:kp_dmix",
      "pipewire",
      "pulse",
      "plug:dmix",
      "sysdefault",
      "plughw:0,0",
  };
  void *h = dlopen("libasound.so.2", RTLD_LAZY | RTLD_LOCAL);
  if (!h) h = dlopen("libasound.so", RTLD_LAZY | RTLD_LOCAL);
  if (!h) return "default";

  typedef int (*fn_open_t)(void **, const char *, int, int);
  typedef int (*fn_close_t)(void *);
  fn_open_t fn_open = NULL;
  fn_close_t fn_close = NULL;
  *(void **)(&fn_open) = dlsym(h, "snd_pcm_open");
  *(void **)(&fn_close) = dlsym(h, "snd_pcm_close");
  if (!fn_open || !fn_close) {
    dlclose(h);
    return "default";
  }

  const char *chosen = "default";
  for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
    void *pcm = NULL;
    /* SND_PCM_STREAM_PLAYBACK = 0, SND_PCM_NONBLOCK = 1 */
    int rc = fn_open(&pcm, candidates[i], 0, 1);
    if (rc == 0 && pcm) {
      fn_close(pcm);
      chosen = candidates[i];
      bg_mp_log("bg_miniplayer: ALSA probe OK (%s) -> %s",
                i < 5 ? "compartilhado" : "fallback", chosen);
      dlclose(h);
      return chosen;
    }
    bg_mp_log("bg_miniplayer: ALSA probe falhou (%s, rc=%d)", candidates[i], rc);
  }
  dlclose(h);
  return chosen;
}

static void bg_mp_pick_fallback_aout(bool started_pulse, int stage,
                                     const char **out_aout, const char **out_dev) {
  if (started_pulse) {
    if (stage == 0) {
      *out_aout = "alsa";
      *out_dev = bg_mp_probe_alsa_device();
    } else if (stage == 1) {
      *out_aout = "alsa";
      *out_dev = "plug:kp_dmix";
    } else if (stage == 2) {
      *out_aout = "alsa";
      *out_dev = "plug:dmix";
    } else if (stage == 3) {
      *out_aout = "auto";
      *out_dev = "";
    } else {
      *out_aout = "alsa";
      *out_dev = "plughw:0,0";
    }
  } else {
    if (stage == 0) {
      *out_aout = "pulse";
      *out_dev = "";
    } else if (stage == 1) {
      *out_aout = "alsa";
      *out_dev = "plug:kp_dmix";
    } else if (stage == 2) {
      *out_aout = "alsa";
      *out_dev = "plug:dmix";
    } else if (stage == 3) {
      *out_aout = "auto";
      *out_dev = "";
    } else {
      *out_aout = "alsa";
      *out_dev = "plughw:0,0";
    }
  }
}

/* Strictly controls ONLY Mini-Player internal software volume (0..100%).
 * Never calls amixer/pactl/wpctl or alters system/game master volume. */
static void bg_mp_apply_volume(libvlc_media_player_t *mp, int volume_pct) {
  if (!mp) return;
  if (volume_pct < 0) volume_pct = 0;
  if (volume_pct > 100) volume_pct = 100;
  if (kp_amem_active) {
    pthread_mutex_lock(&kp_amem_mutex);
    kp_amem_gain = volume_pct;
    pthread_mutex_unlock(&kp_amem_mutex);
    return;
  }
  if (volume_pct == 0) {
    if (p_libvlc_audio_set_mute) {
      (void)libvlc_audio_set_mute(mp, 1);
    }
    if (p_libvlc_audio_set_volume) {
      (void)libvlc_audio_set_volume(mp, 0);
    }
    return;
  }
  if (p_libvlc_audio_set_mute) {
    (void)libvlc_audio_set_mute(mp, 0);
  }
  if (p_libvlc_audio_set_volume) {
    (void)libvlc_audio_set_volume(mp, volume_pct);
  }
}

static void bg_mp_resolve_gamedir(const char *json_path, char *out, size_t cap) {
  if (!out || cap == 0) return;
  out[0] = 0;
  const char *env = getenv("KPLAYER_GAMEDIR");
  if (env && env[0]) {
    snprintf(out, cap, "%s", env);
    return;
  }
  if (json_path && json_path[0]) {
    const char *slash = strrchr(json_path, '/');
    if (slash && slash > json_path) {
      size_t len = (size_t)(slash - json_path);
      if (len >= cap) len = cap - 1;
      memcpy(out, json_path, len);
      out[len] = 0;
      return;
    }
  }
  snprintf(out, cap, ".");
}

/* Safe non-shell subprocess helper used by Tuya Smart async worker */
static int bg_mp_run_cmd_quiet(char *const argv[]) {
  pid_t pid = fork();
  if (pid < 0) return -1;
  if (pid == 0) {
    int dn = open("/dev/null", O_RDWR);
    if (dn >= 0) {
      (void)dup2(dn, STDIN_FILENO);
      (void)dup2(dn, STDOUT_FILENO);
      (void)dup2(dn, STDERR_FILENO);
      if (dn > 2) close(dn);
    }
    execvp(argv[0], argv);
    _exit(127);
  }
  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) return -1;
  }
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  return -1;
}

/* ==================== ASYNC TUYA SMART WORKER ==================== */

typedef struct {
  pthread_mutex_t mu;
  bool running;
  bool done;
  bool is_scan;
  bool ok;
  char dev_id[72];
  char dev_name[64];
  bool target_on;
  bool prev_on;
} BgMpTuyaAsync;

static BgMpTuyaAsync bg_tuya_async = {PTHREAD_MUTEX_INITIALIZER, false, false, false, false, "", "", false, false};

typedef struct {
  bool is_scan;
  char gamedir[PATH_MAX];
  char dev_id[72];
  char dev_name[64];
  char power_code[32];
  bool target_on;
  bool prev_on;
} BgMpTuyaTask;

static void *bg_mp_tuya_worker(void *arg) {
  BgMpTuyaTask *t = (BgMpTuyaTask *)arg;
  if (!t) return NULL;
  char script[PATH_MAX];
  snprintf(script, sizeof(script), "%.900s/tuya_ctl.py", t->gamedir);
  int rc = -1;
  if (access(script, R_OK) == 0) {
    if (t->is_scan) {
      char *argv[] = {"python3", script, "--gamedir", t->gamedir, "scan", "--tsv", NULL};
      rc = bg_mp_run_cmd_quiet(argv);
    } else {
      const char *val_str = t->target_on ? "true" : "false";
      char *argv[] = {
          "python3", script, "--gamedir", t->gamedir, "set",
          "--id", t->dev_id, "--code", t->power_code,
          "--value", (char *)val_str, "--type", "bool", NULL};
      rc = bg_mp_run_cmd_quiet(argv);
    }
  }
  pthread_mutex_lock(&bg_tuya_async.mu);
  bg_tuya_async.running = false;
  bg_tuya_async.done = true;
  bg_tuya_async.is_scan = t->is_scan;
  bg_tuya_async.ok = (rc == 0);
  snprintf(bg_tuya_async.dev_id, sizeof(bg_tuya_async.dev_id), "%.71s", t->dev_id);
  snprintf(bg_tuya_async.dev_name, sizeof(bg_tuya_async.dev_name), "%.63s", t->dev_name);
  bg_tuya_async.target_on = t->target_on;
  bg_tuya_async.prev_on = t->prev_on;
  pthread_mutex_unlock(&bg_tuya_async.mu);
  free(t);
  return NULL;
}

static bool bg_mp_tuya_start_toggle(BgMpState *st, const char *gamedir, int idx) {
  if (!st || !gamedir || idx < 0 || idx >= st->tuya_count) return false;
  BgMpTuyaDev *d = &st->tuya_devs[idx];
  if (d->pending) return false;

  pthread_mutex_lock(&bg_tuya_async.mu);
  if (bg_tuya_async.running) {
    pthread_mutex_unlock(&bg_tuya_async.mu);
    snprintf(st->tuya_status, sizeof(st->tuya_status), "AGUARDE COMANDO ANTERIOR...");
    return false;
  }
  bg_tuya_async.running = true;
  bg_tuya_async.done = false;
  pthread_mutex_unlock(&bg_tuya_async.mu);

  BgMpTuyaTask *t = (BgMpTuyaTask *)calloc(1, sizeof(*t));
  if (!t) {
    pthread_mutex_lock(&bg_tuya_async.mu);
    bg_tuya_async.running = false;
    pthread_mutex_unlock(&bg_tuya_async.mu);
    return false;
  }
  t->is_scan = false;
  snprintf(t->gamedir, sizeof(t->gamedir), "%.900s", gamedir);
  snprintf(t->dev_id, sizeof(t->dev_id), "%.71s", d->id);
  snprintf(t->dev_name, sizeof(t->dev_name), "%.63s", d->name);
  snprintf(t->power_code, sizeof(t->power_code), "%.31s",
           d->power_code[0] ? d->power_code : "switch_1");
  t->prev_on = d->power_on;
  t->target_on = !d->power_on;

  d->power_on = t->target_on;
  d->pending = true;
  snprintf(st->tuya_status, sizeof(st->tuya_status), "ENVIANDO: %.48s...", d->name);

  pthread_t th;
  if (pthread_create(&th, NULL, bg_mp_tuya_worker, t) != 0) {
    d->power_on = t->prev_on;
    d->pending = false;
    free(t);
    pthread_mutex_lock(&bg_tuya_async.mu);
    bg_tuya_async.running = false;
    pthread_mutex_unlock(&bg_tuya_async.mu);
    snprintf(st->tuya_status, sizeof(st->tuya_status), "ERRO AO INICIAR COMANDO");
    return false;
  }
  pthread_detach(th);
  bg_mp_log("bg_miniplayer: tuya set %s (%s) -> %s", d->name, d->id,
            t->target_on ? "LIGADO" : "DESLIGADO");
  return true;
}

static bool bg_mp_tuya_start_scan(BgMpState *st, const char *gamedir) {
  if (!st || !gamedir) return false;
  pthread_mutex_lock(&bg_tuya_async.mu);
  if (bg_tuya_async.running) {
    pthread_mutex_unlock(&bg_tuya_async.mu);
    return false;
  }
  bg_tuya_async.running = true;
  bg_tuya_async.done = false;
  pthread_mutex_unlock(&bg_tuya_async.mu);

  BgMpTuyaTask *t = (BgMpTuyaTask *)calloc(1, sizeof(*t));
  if (!t) {
    pthread_mutex_lock(&bg_tuya_async.mu);
    bg_tuya_async.running = false;
    pthread_mutex_unlock(&bg_tuya_async.mu);
    return false;
  }
  t->is_scan = true;
  snprintf(t->gamedir, sizeof(t->gamedir), "%.900s", gamedir);

  st->tuya_busy = true;
  snprintf(st->tuya_status, sizeof(st->tuya_status), "SINCRONIZANDO SMART LIFE...");

  pthread_t th;
  if (pthread_create(&th, NULL, bg_mp_tuya_worker, t) != 0) {
    st->tuya_busy = false;
    free(t);
    pthread_mutex_lock(&bg_tuya_async.mu);
    bg_tuya_async.running = false;
    pthread_mutex_unlock(&bg_tuya_async.mu);
    snprintf(st->tuya_status, sizeof(st->tuya_status), "ERRO AO SINCRONIZAR");
    return false;
  }
  pthread_detach(th);
  bg_mp_log("bg_miniplayer: tuya scan iniciado");
  return true;
}

static bool bg_mp_tuya_poll(BgMpState *st, const char *gamedir) {
  if (!st) return false;
  pthread_mutex_lock(&bg_tuya_async.mu);
  if (!bg_tuya_async.done) {
    pthread_mutex_unlock(&bg_tuya_async.mu);
    return false;
  }
  bool is_scan = bg_tuya_async.is_scan;
  bool ok = bg_tuya_async.ok;
  char dev_id[72];
  char dev_name[64];
  snprintf(dev_id, sizeof(dev_id), "%.71s", bg_tuya_async.dev_id);
  snprintf(dev_name, sizeof(dev_name), "%.63s", bg_tuya_async.dev_name);
  bool target_on = bg_tuya_async.target_on;
  bool prev_on = bg_tuya_async.prev_on;
  bg_tuya_async.done = false;
  pthread_mutex_unlock(&bg_tuya_async.mu);

  if (is_scan) {
    st->tuya_busy = false;
    bg_mp_load_tuya_from_dir(st, gamedir);
    if (ok) {
      snprintf(st->tuya_status, sizeof(st->tuya_status),
               st->tuya_count > 0 ? "ATUALIZADO (%d DISP.)" : "NENHUM DISPOSITIVO",
               st->tuya_count);
    } else {
      snprintf(st->tuya_status, sizeof(st->tuya_status), "SEM CONEXAO SMART LIFE");
    }
    bg_mp_log("bg_miniplayer: tuya scan concluido (ok=%d, devs=%d)", ok ? 1 : 0, st->tuya_count);
  } else {
    for (int i = 0; i < st->tuya_count; i++) {
      if (!strcmp(st->tuya_devs[i].id, dev_id)) {
        st->tuya_devs[i].pending = false;
        st->tuya_devs[i].power_on = ok ? target_on : prev_on;
        break;
      }
    }
    if (ok) {
      snprintf(st->tuya_status, sizeof(st->tuya_status), "%.44s: %s",
               dev_name, target_on ? "LIGADO" : "DESLIGADO");
    } else {
      snprintf(st->tuya_status, sizeof(st->tuya_status), "FALHA: %.50s", dev_name);
    }
    bg_mp_log("bg_miniplayer: tuya set concluido (%s, ok=%d)", dev_name, ok ? 1 : 0);
  }
  return true;
}

/* ==================== ASYNC RADIO BROWSER WORKER ==================== */

typedef struct {
  pthread_mutex_t mu;
  bool running;
  bool done;
  bool ok;
  int fetched;
} BgMpRadioAsync;

static BgMpRadioAsync bg_radio_async = {PTHREAD_MUTEX_INITIALIZER, false, false, false, 0};

static void *bg_mp_radio_worker(void *arg) {
  char *gamedir = (char *)arg;
  if (!gamedir) return NULL;
  char *body = NULL;
  bool ok = false;
  int count = 0;
  if (radio_http_get("/json/stations/bycountrycodeexact/BR?hidebroken=true&order=clickcount&reverse=true&limit=30",
                     &body) &&
      body) {
    RadioStation *tmp = (RadioStation *)calloc(32, sizeof(RadioStation));
    if (tmp) {
      count = radio_parse_stations(body, tmp, 30);
      if (count > 0) {
        char tmp_path[PATH_MAX];
        char dst_path[PATH_MAX];
        snprintf(tmp_path, sizeof(tmp_path), "%.900s/radio-cache.tmp", gamedir);
        snprintf(dst_path, sizeof(dst_path), "%.900s/radio-cache.tsv", gamedir);
        FILE *f = fopen(tmp_path, "w");
        if (f) {
          for (int i = 0; i < count; i++) {
            if (!tmp[i].name[0] || !tmp[i].url[0]) continue;
            char nm[128];
            snprintf(nm, sizeof(nm), "%.127s", tmp[i].name);
            for (char *s = nm; *s; s++) {
              if (*s == '\t' || *s == '\r' || *s == '\n') *s = ' ';
            }
            const char *tag = tmp[i].codec[0] ? tmp[i].codec : "BR";
            fprintf(f, "%s\t%s\t%s\n", nm, tmp[i].url, tag);
          }
          if (fclose(f) == 0 && rename(tmp_path, dst_path) == 0) {
            ok = true;
          } else {
            unlink(tmp_path);
          }
        }
      }
      free(tmp);
    }
    free(body);
  }
  pthread_mutex_lock(&bg_radio_async.mu);
  bg_radio_async.running = false;
  bg_radio_async.done = true;
  bg_radio_async.ok = ok;
  bg_radio_async.fetched = count;
  pthread_mutex_unlock(&bg_radio_async.mu);
  free(gamedir);
  return NULL;
}

static bool bg_mp_radio_start_fetch(BgMpState *st, const char *gamedir) {
  if (!st || !gamedir) return false;
  pthread_mutex_lock(&bg_radio_async.mu);
  if (bg_radio_async.running) {
    pthread_mutex_unlock(&bg_radio_async.mu);
    return false;
  }
  bg_radio_async.running = true;
  bg_radio_async.done = false;
  pthread_mutex_unlock(&bg_radio_async.mu);

  char *gcopy = strdup(gamedir);
  if (!gcopy) {
    pthread_mutex_lock(&bg_radio_async.mu);
    bg_radio_async.running = false;
    pthread_mutex_unlock(&bg_radio_async.mu);
    return false;
  }

  st->radio_loading = true;
  snprintf(st->radio_status, sizeof(st->radio_status), "BUSCANDO ESTACOES BRASIL...");
  pthread_t th;
  if (pthread_create(&th, NULL, bg_mp_radio_worker, gcopy) != 0) {
    st->radio_loading = false;
    free(gcopy);
    pthread_mutex_lock(&bg_radio_async.mu);
    bg_radio_async.running = false;
    pthread_mutex_unlock(&bg_radio_async.mu);
    snprintf(st->radio_status, sizeof(st->radio_status), "ERRO AO BUSCAR RADIOS");
    return false;
  }
  pthread_detach(th);
  bg_mp_log("bg_miniplayer: busca de radios online iniciada");
  return true;
}

static bool bg_mp_radio_poll(BgMpState *st, const char *gamedir) {
  if (!st) return false;
  pthread_mutex_lock(&bg_radio_async.mu);
  if (!bg_radio_async.done) {
    pthread_mutex_unlock(&bg_radio_async.mu);
    return false;
  }
  bool ok = bg_radio_async.ok;
  int fetched = bg_radio_async.fetched;
  bg_radio_async.done = false;
  pthread_mutex_unlock(&bg_radio_async.mu);

  st->radio_loading = false;
  bg_mp_load_radios_from_dir(st, gamedir);
  if (ok && fetched > 0) {
    snprintf(st->radio_status, sizeof(st->radio_status), "%d ESTACOES CARREGADAS", st->radio_count);
  } else if (st->radio_count > 0) {
    snprintf(st->radio_status, sizeof(st->radio_status), "OFFLINE (%d EM CACHE)", st->radio_count);
  } else {
    snprintf(st->radio_status, sizeof(st->radio_status), "SEM INTERNET PARA RADIOS");
  }
  bg_mp_log("bg_miniplayer: busca de radios concluida (ok=%d, total=%d)", ok ? 1 : 0, st->radio_count);
  return true;
}

#include "bg_decoder.h"

static int bg_mp_effective_volume(const BgMpState *st);

static void bg_mp_play_current(libvlc_instance_t *inst, libvlc_media_player_t *mp,
                               BgMpState *st, long long seek_ms) {
  const char *uri = NULL;
  const char *title = NULL;
  bool is_radio = false;
  int idx = 0;
  int cnt = 0;
  if (!inst || !mp || !bg_mp_current_media(st, &uri, &title, &is_radio, &idx, &cnt) || !uri) {
    return;
  }
  st->started = false;
  st->output_ready = st->output_failed = st->playback_failed = false;
  st->paused = true;
  bg_local_close();
  libvlc_media_player_stop(mp);
  if (kp_amem_active) {
    kp_amem_flush(NULL, 0);
    kp_amem_resume(NULL, 0);
    bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
    pthread_mutex_lock(&kp_amem_mutex);
    kp_amem_packets = 0;
    kp_amem_error[0] = 0;
    pthread_mutex_unlock(&kp_amem_mutex);
  }
  for (int n = 1; n < cnt && !is_radio && access(uri, R_OK) != 0; ++n) {
    st->current_index = (st->current_index + 1) % cnt;
    if (!bg_mp_current_media(st, &uri, &title, &is_radio, &idx, NULL)) return;
    seek_ms = 0;
  }
  if (!is_radio && access(uri, R_OK) != 0) {
    bg_mp_log("bg_miniplayer: arquivo inacessivel (%s): %s", strerror(errno), uri);
    return;
  }
  if (!is_radio && kp_amem_active && SDL_GetQueuedAudioSize && bg_local_open(uri, seek_ms)) {
    st->started = true;
    st->paused = false;
    st->pos_sec = bg_local_seconds();
    st->dur_sec = 0;
    bg_mp_log("bg_miniplayer: decoder local SDL2 [%d/%d] %s", idx + 1, cnt, title ? title : "");
    return;
  }
  libvlc_media_t *m = is_radio
                          ? libvlc_media_new_location(inst, uri)
                          : libvlc_media_new_path(inst, uri);
  if (!m) {
    bg_mp_log("bg_miniplayer: falha ao abrir midia: %s", uri);
    return;
  }
  libvlc_media_player_set_media(mp, m);
  libvlc_media_release(m);
  if (libvlc_media_player_play(mp) != 0) {
    bg_mp_log("bg_miniplayer: libvlc_media_player_play falhou (%s)",
              libvlc_errmsg() ? libvlc_errmsg() : "erro");
    return;
  }
  st->started = true;
  st->paused = false;
  if (!is_radio && seek_ms > 0) {
    libvlc_media_player_set_time(mp, (libvlc_time_t)seek_ms);
  }
  bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
  bg_mp_log("bg_miniplayer: tocando %s [%d/%d] %s",
            is_radio ? "RADIO" : "MUSICA", idx + 1, cnt, title ? title : "");
}

/* Older installed launchers request ALSA even when only amem is packaged. */
static bool bg_mp_needs_bridge(const char *plugins, const char *requested) {
  if (!strcmp(requested, "amem")) return true;
  if (!plugins || !*plugins) plugins = "./lib/vlc/plugins";
  char file[PATH_MAX];
  int n = snprintf(file, sizeof(file), "%s/audio_output/libamem_plugin.so", plugins);
  if (n < 0 || (size_t)n >= sizeof(file) || access(file, R_OK)) return false;
  const char *module = !strcmp(requested, "pulse") ? "pulse" : "alsa";
  n = snprintf(file, sizeof(file), "%s/audio_output/lib%s_plugin.so", plugins, module);
  return n > 0 && (size_t)n < sizeof(file) && access(file, R_OK) != 0;
}

static libvlc_instance_t *bg_mp_create_vlc_for(const char *aout, const char *alsa_dev_override) {
  libvlc_instance_t *inst = NULL;
  if (aout && !strcmp(aout, "amem")) {
    const char *args[] = {"--no-video", "--no-xlib", "--aout=amem",
                          "--network-caching=1500", "--file-caching=500"};
    return libvlc_new((int)(sizeof(args) / sizeof(args[0])), args);
  }
  if (aout && !strcmp(aout, "auto")) {
    const char *args[] = {
        "--no-video",
        "--no-xlib",
        "--network-caching=1500",
        "--file-caching=500",
    };
    return libvlc_new((int)(sizeof(args) / sizeof(args[0])), args);
  }
  if (aout && !strcmp(aout, "pulse")) {
    const char *args[] = {
        "--no-video",
        "--no-xlib",
        "--aout=pulse",
        "--network-caching=1500",
        "--file-caching=500",
    };
    inst = libvlc_new((int)(sizeof(args) / sizeof(args[0])), args);
  } else {
    const char *alsa_dev = alsa_dev_override;
    if (!alsa_dev || !alsa_dev[0]) {
      alsa_dev = getenv("KPLAYER_BG_ALSA_DEV");
    }
    if (alsa_dev && alsa_dev[0] && strcmp(alsa_dev, "default") != 0) {
      char dev_arg[128];
      snprintf(dev_arg, sizeof(dev_arg), "--alsa-audio-device=%.96s", alsa_dev);
      const char *args[] = {
          "--no-video",
          "--no-xlib",
          "--aout=alsa",
          dev_arg,
          "--network-caching=1500",
          "--file-caching=500",
      };
      inst = libvlc_new((int)(sizeof(args) / sizeof(args[0])), args);
    }
    if (!inst) {
      /* Exact match with KPlayer main player (source/kplayer.c --aout=alsa) */
      const char *simple_args[] = {
          "--no-video",
          "--no-xlib",
          "--aout=alsa",
          "--network-caching=1500",
          "--file-caching=500",
      };
      inst = libvlc_new((int)(sizeof(simple_args) / sizeof(simple_args[0])),
                        simple_args);
    }
  }

  if (!inst) {
    const char *fallback_args[] = {
        "--no-video",
        "--no-xlib",
        "--network-caching=1500",
        "--file-caching=500",
    };
    inst = libvlc_new((int)(sizeof(fallback_args) / sizeof(fallback_args[0])),
                      fallback_args);
  }
  return inst;
}

static bool bg_mp_rebuild_vlc(libvlc_instance_t **inst_io, libvlc_media_player_t **mp_io,
                              const char *aout, const char *alsa_dev) {
  libvlc_instance_t *new_inst = bg_mp_create_vlc_for(aout, alsa_dev);
  if (!new_inst) return false;
  libvlc_set_user_agent(new_inst, "KPlayer/" KPLAYER_VERSION " (R36S Background)", "KPlayer/" KPLAYER_VERSION);
  libvlc_media_player_t *new_mp = libvlc_media_player_new(new_inst);
  if (!new_mp) {
    libvlc_release(new_inst);
    return false;
  }
  if (*mp_io) {
    libvlc_media_player_stop(*mp_io);
    libvlc_media_player_release(*mp_io);
  }
  if (*inst_io) {
    libvlc_release(*inst_io);
  }
  if (kp_amem_active) kp_amem_shutdown();
  if (!strcmp(aout, "amem")) kp_amem_attach(new_mp);
  *inst_io = new_inst;
  *mp_io = new_mp;
  bg_mp_log("bg_miniplayer: motor de audio trocado para aout=%s dev=%s",
            aout ? aout : "alsa", (alsa_dev && alsa_dev[0]) ? alsa_dev : "default");
  return true;
}

static void bg_read_buttons(const char *gamedir) {
  char path[PATH_MAX];
  int len = snprintf(path, sizeof(path), "%s/settings.cfg", gamedir);
  if (len < 0 || (size_t)len >= sizeof(path)) return;
  FILE *f = fopen(path, "r");
  swap_ab = f && read_swap_ab(f);
  if (f) fclose(f);
}

typedef struct {
  BgMpState *st;
  unsigned int pending_flags;
  long long pending_seek_ms;
  int64_t now_ms;
} BgMpIpcCtx;

static void bg_mp_ipc_dispatch(const char *line, char *reply, size_t reply_cap, void *ctx_ptr) {
  BgMpIpcCtx *ctx = (BgMpIpcCtx *)ctx_ptr;
  if (!ctx || !ctx->st) return;
  long long seek_ms = 0;
  unsigned int flags = bg_mp_handle_ipc_line(ctx->st, line, ctx->now_ms, &seek_ms, reply, reply_cap);
  ctx->pending_flags |= flags;
  if (flags & BG_RES_SEEK_REL) {
    ctx->pending_seek_ms += seek_ms;
  }
}

static long long bg_mp_current_pos_ms(libvlc_media_player_t *mp, const BgMpState *st) {
  if (!st || !st->started) return 0;
  if (bg_local_active) return bg_local_pos_ms();
  if (mp) {
    libvlc_time_t pt = libvlc_media_player_get_time(mp);
    if (pt > 0) return (long long)pt;
  }
  return (long long)st->pos_sec * 1000LL;
}

static void bg_mp_save_resume_now(const char *gamedir, libvlc_media_player_t *mp,
                                  const BgMpState *st) {
  if (!gamedir || !gamedir[0] || !st) return;
  const char *uri = NULL;
  bool is_radio = false;
  if (!bg_mp_current_media(st, &uri, NULL, &is_radio, NULL, NULL)) uri = NULL;
  long long pos_ms = is_radio ? 0 : bg_mp_current_pos_ms(mp, st);
  (void)bg_state_save(gamedir, uri, is_radio, pos_ms, st->volume_pct, st->mute,
                      st->shuffle, st->repeat_mode);
}

static int bg_mp_effective_volume(const BgMpState *st) {
  if (!st || st->mute) return 0;
  float gain = st->sleep_fading ? st->sleep_fade_gain : 1.0f;
  if (gain < 0.0f) gain = 0.0f;
  if (gain > 1.0f) gain = 1.0f;
  int v = (int)((float)st->volume_pct * gain + 0.5f);
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  return v;
}

static int bg_retry_delay_ms(bool radio_stream, int failures) {
  if (!radio_stream || failures <= 0) return 1500;
  return failures >= 4 ? 24000 : 1500 << failures;
}

static int bg_miniplayer_main(const char *json_path, pid_t game_pid) {
  bg_mp_running = 1;
  signal(SIGINT, bg_mp_on_signal);
  signal(SIGTERM, bg_mp_on_signal);
  signal(SIGPIPE, SIG_IGN);
  bg_mp_log_open();

  BgMpState *st = (BgMpState *)calloc(1, sizeof(*st));
  if (!st) {
    bg_mp_log_close();
    return 1;
  }
  if (!bg_mp_load_json_file(json_path, st)) {
    bg_mp_log("bg_miniplayer: nenhuma faixa valida em %s",
              json_path ? json_path : "(nulo)");
    free(st);
    bg_mp_log_close();
    return 1;
  }
  st->sleep_fade_gain = 1.0f;

  char gamedir[PATH_MAX];
  bg_mp_resolve_gamedir(json_path, gamedir, sizeof(gamedir));
  BgHwConfig hw_cfg;
  bg_hw_load_config(gamedir, &hw_cfg);
  BgResumeState rstate;
  bg_state_load(gamedir, &rstate);
  /* A fresh handoff at 0 ms (including radio) must beat an older saved URI. */
  const char *slash = strrchr(json_path, '/');
  bool minimized = !strcmp(slash ? slash + 1 : json_path, ".bg-minimize.json");
  if (rstate.valid && game_pid <= 0 && !minimized) {
    if (rstate.volume_pct >= 0) st->volume_pct = rstate.volume_pct;
    st->shuffle = rstate.shuffle;
    st->repeat_mode = rstate.repeat_mode;
    st->mute = rstate.mute;
    if (st->initial_pos_ms == 0 && rstate.uri[0]) {
      for (int i = 0; i < st->track_count; i++) {
        if (!strcmp(st->tracks[i].uri, rstate.uri)) {
          st->current_index = i;
          if (!rstate.is_radio && rstate.pos_ms > 0) st->initial_pos_ms = rstate.pos_ms;
          break;
        }
      }
    }
  }
  struct stat json_st;
  struct timespec last_json_mtime = {0};
  ino_t last_json_inode = 0;
  if (json_path && stat(json_path, &json_st) == 0) {
    last_json_mtime = json_st.st_mtim;
    last_json_inode = json_st.st_ino;
  }
  bg_read_buttons(gamedir);
  bg_mp_load_radios_from_dir(st, gamedir);
  bg_mp_load_tuya_from_dir(st, gamedir);

  if (!load_vlc()) {
    bg_mp_log("bg_miniplayer: falha ao carregar libvlc.so.5");
    free(st);
    bg_mp_log_close();
    return 1;
  }

  const char *env_aout = getenv("KPLAYER_BG_AOUT");
  const char *init_aout = (env_aout && env_aout[0]) ? env_aout : "alsa";
  bool bridge = bg_mp_needs_bridge(getenv("VLC_PLUGIN_PATH"), init_aout);
  if (bridge) {
    if (!p_libvlc_audio_set_callbacks || !p_libvlc_audio_set_format || !load_sdl() ||
        !SDL_InitSubSystem || !SDL_OpenAudioDevice || !SDL_QueueAudio ||
        !SDL_PauseAudioDevice || !SDL_CloseAudioDevice || !SDL_ClearQueuedAudio) {
      bg_mp_log("bg_miniplayer: ponte VLC/SDL2 indisponível");
      free(st);
      bg_mp_log_close();
      return 1;
    }
    bg_mp_log("bg_miniplayer: saída %s via VLC amem e SDL2", init_aout);
    init_aout = "amem";
  }
  const char *probed_alsa = "default";
  if (!bridge && strcmp(init_aout, "pulse") != 0) {
    probed_alsa = bg_mp_probe_alsa_device();
  }
  libvlc_instance_t *inst = bg_mp_create_vlc_for(init_aout, probed_alsa);
  if (!inst) {
    bg_mp_log("bg_miniplayer: libvlc_new falhou: %s",
              libvlc_errmsg() ? libvlc_errmsg() : "erro desconhecido");
    free(st);
    bg_mp_log_close();
    return 1;
  }
  libvlc_set_user_agent(inst, "KPlayer/" KPLAYER_VERSION " (R36S Background)", "KPlayer/" KPLAYER_VERSION);
  libvlc_media_player_t *mp = libvlc_media_player_new(inst);
  if (!mp) {
    libvlc_release(inst);
    free(st);
    bg_mp_log_close();
    return 1;
  }

  if (bridge) kp_amem_attach(mp);
  KpOverlayShared *shm = bg_mp_shm_open(st);
  BgEvdevSet ev;
  bg_evdev_open_all(&ev);
  BgFbOverlay fb;
  memset(&fb, 0, sizeof(fb));
  fb.fd = -1;
  bool game_stopped = false;
  bool fb_fallback_pending = false;
  bool system_mode = (game_pid <= 0);
  bool yielded_to_kplayer = false;
  bool pending_ungrab = false;
  int64_t pending_ungrab_deadline_ms = 0;
  int64_t fb_open_start_ms = 0;
  int64_t fb_open_prev_draw_ms = 0;
  int64_t fb_last_blit_ms = 0;
  int64_t last_err_retry_ms = 0;
  int64_t last_telemetry_ms = 0;
  int64_t last_bat_ms = 0;
  int64_t last_state_save_ms = 0;
  int64_t playing_since_ms = 0;
  bool playing_vol_applied = false;
  bool aout_health_checked = false;
  bool started_pulse = (strcmp(init_aout, "pulse") == 0);
  int aout_fail_stage = 0;
  int err_retry_count = 0;
  int vol_sync_ticks = 0;

  BgIpcServer ipc;
  /* A launched game must never unlink the resident system player's socket. */
  bg_ipc_init(&ipc);
  bool ipc_ok = system_mode && bg_ipc_open(&ipc, bg_ipc_sock_path());
  BgJackWatcher jack;
  bool jack_ok = bg_jack_open(&jack, "/dev/input");
  st->route_is_hp = jack_ok ? jack.headphones_in : false;
  if (jack_ok) {
    const char *path_item = st->route_is_hp ? hw_cfg.route_headphones : hw_cfg.route_speaker;
    (void)bg_hw_set_playback_path(path_item);
  }
  BgAvrcpWatcher avrcp;
  bg_avrcp_init(&avrcp);
  BgBtWatcher bt_watch;
  bool pulse_route = started_pulse || (bridge && (getenv("PULSE_SERVER") ||
                     (getenv("SDL_AUDIODRIVER") && !strcmp(getenv("SDL_AUDIODRIVER"), "pulseaudio"))));
  bg_bt_start(&bt_watch, pulse_route, hw_cfg.bt_watch_enabled);

  st->battery_pct = bg_mp_read_battery_pct();
  bg_mp_update_clock(st);

  if (st->auto_play && st->track_count > 0 && !(system_mode && bg_mp_main_lock_active())) {
    st->started = true;
    st->paused = false;
    playing_since_ms = 0;
    playing_vol_applied = false;
    aout_health_checked = false;
    bg_mp_play_current(inst, mp, st, st->initial_pos_ms);
    if (st->started) bg_mp_trigger_toast(st, st->tracks[st->current_index].title, kp_ov_now_ms());
    vol_sync_ticks = 30;
    if (shm) bg_mp_fill_shared(shm, st);
  }

  bg_mp_log(
      "bg_miniplayer: pronto (%d faixa(s), %d radio(s), %d tuya, vol=%d%%, aout=%s, alsa_dev=%s, uid=%u, evdev=%d, shm=%d, ipc=%d, jack=%d, route=%s, game_pid=%ld, sys=%d, auto=%d)",
      st->track_count, st->radio_count, st->tuya_count, st->volume_pct, init_aout, probed_alsa,
      (unsigned)getuid(), ev.count, shm ? 1 : 0, ipc_ok ? 1 : 0, jack_ok ? 1 : 0,
      st->route_is_hp ? "hp" : "spk", (long)game_pid,
      system_mode ? 1 : 0, st->auto_play ? 1 : 0);

  struct timespec ts = {0, 20000000L}; /* 20ms = 50Hz responsive polling */
  const struct timespec idle_poll = {0, 60000000L};
  int64_t sample_start = kp_ov_now_ms();
  clock_t cpu_start = clock();
  while (bg_mp_running && !st->quit_requested) {
    if (!bg_mp_game_alive(game_pid)) break;
    int64_t loop_now = kp_ov_now_ms();

    if (loop_now - sample_start >= 60000) {
      struct rusage usage = {0};
      clock_t cpu_now = clock();
      getrusage(RUSAGE_SELF, &usage);
      if (cpu_now >= cpu_start && cpu_start >= 0)
        bg_mp_log("desempenho: CPU %.1f%% de um núcleo, pico RSS %ld KiB, estado=%s",
                  (double)(cpu_now - cpu_start) * 100000.0 / CLOCKS_PER_SEC / (loop_now - sample_start),
                  usage.ru_maxrss, yielded_to_kplayer ? "app" : st->paused || !st->started ? "ocioso" : "tocando");
      sample_start = loop_now;
      cpu_start = cpu_now;
    }

    /* Poll DavMP3-inspired hardware watchers & Unix socket IPC */
    unsigned int ext_flags = BG_RES_NONE;
    long long ext_seek_ms = 0;
    if (bg_jack_poll_with_reopen(&jack, loop_now, "/dev/input")) {
      st->route_is_hp = jack.headphones_in;
      const char *path_item = st->route_is_hp ? hw_cfg.route_headphones : hw_cfg.route_speaker;
      (void)bg_hw_set_playback_path(path_item);
      bg_mp_log("bg_miniplayer: saida trocada para %s (%s)",
                st->route_is_hp ? "fone" : "alto-falante", path_item);
      ext_flags |= BG_RES_REDRAW;
    }
    bool was_bt = st->bt_active;
    st->bt_active = bt_watch.bt_active != 0;
    if (was_bt != st->bt_active) {
      bg_mp_log("bg_miniplayer: Bluetooth default sink=%d", st->bt_active ? 1 : 0);
      ext_flags |= BG_RES_REDRAW;
      /* Reopen a stale Pulse/SDL stream after unplug, preserving playback and pause. */
      if (was_bt && !st->bt_active && st->started && !st->paused &&
          !yielded_to_kplayer && !(system_mode && bg_mp_main_lock_active())) {
        long long resume_at = bg_mp_current_pos_ms(mp, st);
        if (bridge) {
          bg_local_close();
          libvlc_media_player_stop(mp);
          kp_amem_shutdown();
          kp_amem_active = true;
        }
        bg_mp_play_current(inst, mp, st, resume_at);
        playing_since_ms = 0;
        playing_vol_applied = aout_health_checked = false;
        aout_fail_stage = err_retry_count = 0;
      }
    }
    const char *avrcp_cmd = bg_avrcp_poll(&avrcp, hw_cfg.avrcp_enabled, loop_now, "/dev/input");
    if (avrcp_cmd) {
      char dummy_reply[256];
      long long sd = 0;
      unsigned int af = bg_mp_handle_ipc_line(st, avrcp_cmd, loop_now, &sd, dummy_reply, sizeof(dummy_reply));
      ext_flags |= af;
      if (af & BG_RES_SEEK_REL) ext_seek_ms += sd;
      bg_mp_log("bg_miniplayer: AVRCP -> %s", avrcp_cmd);
    }
    if (ipc_ok) {
      BgMpIpcCtx ictx = {st, BG_RES_NONE, 0, loop_now};
      bg_ipc_poll(&ipc, bg_mp_ipc_dispatch, &ictx);
      ext_flags |= ictx.pending_flags;
      ext_seek_ms += ictx.pending_seek_ms;
    }
    if (ext_flags != BG_RES_NONE) {
      if (ext_flags & BG_RES_QUIT) {
        st->quit_requested = true;
        break;
      }
      if (ext_flags & BG_RES_TRACK_CHANGED) {
        err_retry_count = 0;
        playing_since_ms = 0;
        playing_vol_applied = false;
        aout_health_checked = false;
        st->sleep_fading = false;
        st->sleep_fade_gain = 1.0f;
        bg_mp_play_current(inst, mp, st, 0);
        vol_sync_ticks = 30;
        bg_mp_save_resume_now(gamedir, mp, st);
      }
      if (ext_flags & BG_RES_PAUSE_TOGGLED) {
        if (bg_local_active) {
          bg_local_set_soft_paused(st->paused);
        } else if (st->started) {
          libvlc_media_player_set_pause(mp, st->paused ? 1 : 0);
          if (!st->paused) bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
        }
        bg_mp_save_resume_now(gamedir, mp, st);
      }
      if (ext_flags & BG_RES_SEEK_REL && ext_seek_ms != 0 && st->started) {
        if (bg_local_active) {
          (void)bg_local_seek_rel(ext_seek_ms);
        } else if (mp) {
          libvlc_time_t pt = libvlc_media_player_get_time(mp);
          libvlc_time_t nt = (pt > 0 ? pt : 0) + (libvlc_time_t)ext_seek_ms;
          if (nt < 0) nt = 0;
          libvlc_media_player_set_time(mp, nt);
        }
      }
      if (ext_flags & BG_RES_VOLUME_CHANGED) {
        bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
        bg_mp_save_resume_now(gamedir, mp, st);
      }
      if (shm) bg_mp_fill_shared(shm, st);
    }

    /* Sleep timer with smooth 5-second fade-out (keeps track position for resume) */
    if (st->sleep_end_ms > 0) {
      int64_t rem_ms = st->sleep_end_ms - loop_now;
      if (rem_ms <= 0) {
        st->sleep_end_ms = 0;
        st->sleep_fading = false;
        st->sleep_fade_gain = 1.0f;
        if (st->started && !st->paused) {
          st->paused = true;
          if (bg_local_active) {
            bg_local_set_fade_gain(1.0f);
            bg_local_set_soft_paused(true);
          } else {
            libvlc_media_player_set_pause(mp, 1);
            bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
          }
          bg_mp_save_resume_now(gamedir, mp, st);
          bg_mp_trigger_toast(st, "Timer de sono concluido", loop_now);
        }
      } else if (rem_ms <= 5000 && st->started && !st->paused) {
        st->sleep_fading = true;
        st->sleep_fade_gain = (float)rem_ms / 5000.0f;
        if (bg_local_active) bg_local_set_fade_gain(st->sleep_fade_gain);
        else bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
      }
    }

    /* Poll non-blocking Tuya Smart & Radio Browser background jobs */
    bool async_dirty = false;
    if (bg_mp_tuya_poll(st, gamedir)) async_dirty = true;
    if (bg_mp_radio_poll(st, gamedir)) async_dirty = true;
    if (async_dirty) {
      if (shm) bg_mp_fill_shared(shm, st);
      if (st->overlay_open && fb.map) {
        bg_fb_render(&fb, st);
        fb_last_blit_ms = loop_now;
      }
    }

    /* Periodic telemetry: battery every 15s, clock & VLC track progress every 1s */
    if (loop_now - last_bat_ms >= 15000) {
      last_bat_ms = loop_now;
      st->battery_pct = bg_mp_read_battery_pct();
    }
    if (loop_now - last_telemetry_ms >= 1000) {
      last_telemetry_ms = loop_now;
      char prev_clock[8];
      memcpy(prev_clock, st->clock_hhmm, sizeof(prev_clock));
      uint32_t prev_pos = st->pos_sec;
      uint32_t prev_dur = st->dur_sec;
      bg_mp_update_clock(st);
      if (bg_local_active && !st->paused) {
        st->pos_sec = bg_local_seconds();
      } else if (st->started && !st->paused) {
        libvlc_time_t pt = libvlc_media_player_get_time(mp);
        libvlc_time_t dt = libvlc_media_player_get_length(mp);
        st->pos_sec = (pt > 0) ? (uint32_t)(pt / 1000) : 0u;
        st->dur_sec = (dt > 0) ? (uint32_t)(dt / 1000) : 0u;
      }
      if (shm && st->overlay_open &&
          (prev_pos != st->pos_sec || prev_dur != st->dur_sec ||
           strcmp(prev_clock, st->clock_hhmm) != 0)) {
        bg_mp_fill_shared(shm, st);
      }
      if (st->started && !st->paused && (loop_now - last_state_save_ms) >= 15000) {
        last_state_save_ms = loop_now;
        bg_mp_save_resume_now(gamedir, mp, st);
      }
    }

    /* In system-wide mode, stop VLC completely while KPlayer UI or a port handoff owns the lock */
    if (system_mode) {
      bool lock_now = bg_mp_main_lock_active();
      if (lock_now && !yielded_to_kplayer) {
        yielded_to_kplayer = true;
        st->output_ready = false;
        st->toast_until_ms = 0;
        if (st->overlay_open) {
          st->overlay_open = false;
          fb_fallback_pending = false;
          pending_ungrab = false;
          bg_fb_close(&fb);
          bg_evdev_set_grab(&ev, false);
          if (shm) {
            shm->swallow_until_ms = 0;
            bg_mp_fill_shared(shm, st);
          }
        }
        /* Save real playback position before yielding so resume continues accurately */
        if (st->started) {
          bg_mp_save_resume_now(gamedir, mp, st);
          st->initial_pos_ms = bg_mp_current_pos_ms(mp, st);
          libvlc_media_player_stop(mp);
          st->started = false;
          st->paused = false;
        }
        bg_local_close();
        if (bridge) kp_amem_shutdown();
        fprintf(stderr, "bg_miniplayer: pausado enquanto o app KPlayer esta aberto\n");
      } else if (!lock_now && yielded_to_kplayer) {
        yielded_to_kplayer = false;
        /* Brief settle so KPlayer's VLC/ALSA teardown releases the device cleanly */
        struct timespec settle = {0, 150000000L};
        nanosleep(&settle, NULL);
        if (bridge) kp_amem_active = true; /* callbacks remain registered */
        bg_read_buttons(gamedir);
        /* Only replace active track/radio state if KPlayer wrote a newer payload JSON */
        struct stat st_now;
        bool json_changed = (json_path && stat(json_path, &st_now) == 0 && (st_now.st_ino != last_json_inode ||
                             st_now.st_mtim.tv_sec != last_json_mtime.tv_sec ||
                             st_now.st_mtim.tv_nsec != last_json_mtime.tv_nsec));
        if (json_changed) {
          last_json_mtime = st_now.st_mtim;
          last_json_inode = st_now.st_ino;
          BgMpState *reloaded = (BgMpState *)calloc(1, sizeof(*reloaded));
          if (reloaded && bg_mp_load_json_file(json_path, reloaded)) {
            reloaded->overlay_open = false;
            reloaded->battery_pct = st->battery_pct;
            reloaded->route_is_hp = st->route_is_hp;
            reloaded->bt_active = st->bt_active;
            reloaded->sleep_end_ms = st->sleep_end_ms;
            reloaded->sleep_fade_gain = 1.0f;
            reloaded->mute = st->mute;
            memcpy(reloaded->clock_hhmm, st->clock_hhmm, sizeof(reloaded->clock_hhmm));
            *st = *reloaded;
          }
          free(reloaded);
        }
        bg_mp_load_radios_from_dir(st, gamedir);
        bg_mp_load_tuya_from_dir(st, gamedir);
        if (shm) {
          shm->swallow_until_ms = 0;
          bg_mp_fill_shared(shm, st);
        }
        err_retry_count = 0;
        if (st->auto_play && st->track_count > 0) {
          st->started = true;
          st->paused = false;
          playing_since_ms = 0;
          playing_vol_applied = false;
          aout_health_checked = false;
          bg_mp_play_current(inst, mp, st, st->initial_pos_ms);
          if (st->started && st->current_index >= 0 && st->current_index < st->track_count) {
            const char *t = NULL;
            (void)bg_mp_current_media(st, NULL, &t, NULL, NULL, NULL);
            if (t) bg_mp_trigger_toast(st, t, kp_ov_now_ms());
          }
          vol_sync_ticks = 30;
          if (shm) bg_mp_fill_shared(shm, st);
        }
        fprintf(stderr, "bg_miniplayer: retomado no sistema (%d faixa(s), %d radio(s), %d tuya, auto=%d, pos=%lldms)\n",
                st->track_count, st->radio_count, st->tuya_count, st->auto_play ? 1 : 0, st->initial_pos_ms);
      }
      if (yielded_to_kplayer) {
        const struct timespec idle = {0, 100000000L};
        nanosleep(&idle, NULL);
        continue;
      }
    }

    if (vol_sync_ticks > 0) {
      vol_sync_ticks--;
      if (vol_sync_ticks == 28 || vol_sync_ticks == 20 ||
          vol_sync_ticks == 10 || vol_sync_ticks == 0) {
        bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
      }
    }

    /*
     * Arbitrate GLES/SDL overlay vs /dev/fb0 fallback cleanly:
     * - Whenever libkp_overlay.so is actively drawing via GLES/SDL (gl_hook_alive or
     *   shm->last_draw_ms advances), NEVER touch /dev/fb0 so there is zero KMS flicker.
     * - If libkp_overlay.so is NOT attached to the active foreground process, allow an
     *   event-driven /dev/fb0 fallback after 350ms so L3+R3 ALWAYS shows the Mini-Player.
     */
    bool gl_hook_alive = (shm && shm->last_hook_ms > 0 && (loop_now - shm->last_hook_ms) < 2500);
    bool input_hook_alive =
        (shm && shm->last_input_hook_ms > 0 && (loop_now - shm->last_input_hook_ms) < 2500);
    if (st->overlay_open && fb.map &&
        (gl_hook_alive || (shm && shm->last_draw_ms > fb_open_prev_draw_ms))) {
      bg_fb_close(&fb);
      fb_fallback_pending = false;
      if (game_stopped) {
        bg_mp_signal_game(game_pid, SIGCONT);
        game_stopped = false;
      }
      fprintf(stderr, "bg_miniplayer: overlay GLES/SDL assumiu, /dev/fb0 liberado\n");
    } else if (st->overlay_open && fb_fallback_pending) {
      if (shm && shm->last_draw_ms > fb_open_prev_draw_ms) {
        fb_fallback_pending = false;
        fprintf(stderr, "bg_miniplayer: overlay GLES/SDL ativo\n");
      } else if (!gl_hook_alive && (loop_now - fb_open_start_ms) >= 350) {
        fb_fallback_pending = false;
        if (!system_mode && game_pid > 1 && !game_stopped) {
          bg_mp_signal_game(game_pid, SIGSTOP);
          game_stopped = true;
        }
        if (bg_fb_open(&fb)) {
          if (!input_hook_alive) {
            bg_evdev_set_grab(&ev, true);
          }
          bg_fb_render(&fb, st);
          fb_last_blit_ms = loop_now;
          fprintf(stderr, "bg_miniplayer: overlay fallback /dev/fb0 ativo\n");
        }
      } else if (gl_hook_alive && (loop_now - fb_open_start_ms) >= 1200) {
        fb_fallback_pending = false;
      }
    }
    (void)fb_last_blit_ms;

    /* Auto-advance + Silent-AOUT watchdog (handles both Music Queue and Radio Menu) */
    const char *cur_title = NULL;
    bool cur_is_radio = false;
    int cur_cnt = 0;
    bool has_media = bg_mp_current_media(st, NULL, &cur_title, &cur_is_radio, NULL, &cur_cnt);
    if (st->started && st->paused && bg_local_active && bg_local_cur_gain > 0.0005f) {
      (void)bg_local_pump();
    }
    if (st->started && !st->paused && has_media) {
      libvlc_state_t vstate = bg_local_active ? bg_local_pump() : libvlc_media_player_get_state(mp);
      if (vstate == libvlc_Error || vstate == libvlc_Ended) st->output_ready = false;
      if (vstate == libvlc_Playing) {
        err_retry_count = 0;
        if (bg_local_active && bg_local_frames > 0 && bg_local_queued() > 0) st->output_ready = true;
        if (playing_since_ms == 0) playing_since_ms = loop_now;
        if (!playing_vol_applied) {
          playing_vol_applied = true;
          bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
        }
        int64_t check_delay = cur_is_radio ? 2600 : 1800;
        if (!bg_local_active && !aout_health_checked && (loop_now - playing_since_ms) >= check_delay) {
          aout_health_checked = true;
          int cur_vol = p_libvlc_audio_get_volume ? libvlc_audio_get_volume(mp) : st->volume_pct;
          int dec_audio = 0;
          int played_abuf = -1;
          int lost_abuf = 0;
          if (p_libvlc_media_player_get_media && p_libvlc_media_get_stats) {
            libvlc_media_t *cur_m = libvlc_media_player_get_media(mp);
            if (cur_m) {
              libvlc_media_stats_t mstats;
              memset(&mstats, 0, sizeof(mstats));
              if (libvlc_media_get_stats(cur_m, &mstats)) {
                dec_audio = mstats.i_decoded_audio;
                played_abuf = mstats.i_played_abuffers;
                lost_abuf = mstats.i_lost_abuffers;
              }
              libvlc_media_release(cur_m);
            }
          }
          bool silent_aout = (st->volume_pct > 0 && cur_vol < 0) ||
                             (dec_audio >= 8 && played_abuf == 0);
          if (bridge) {
            pthread_mutex_lock(&kp_amem_mutex);
            silent_aout = !kp_amem_packets || kp_amem_error[0];
            if (silent_aout) bg_mp_log("bg_miniplayer: SDL2 sem áudio: %s",
                kp_amem_error[0] ? kp_amem_error : "nenhum bloco PCM recebido");
            else bg_mp_log("bg_miniplayer: SDL2 recebeu %u blocos PCM", kp_amem_packets);
            pthread_mutex_unlock(&kp_amem_mutex);
          }
          st->output_ready = !silent_aout && (bridge || played_abuf > 0 || libvlc_media_player_get_time(mp) > 0);
          if (silent_aout && aout_fail_stage >= 5) {
            st->output_failed = true;
            bg_mp_log("bg_miniplayer: saída indisponível, confirme para tentar novamente");
            libvlc_media_player_stop(mp);
            st->started = false;
            st->paused = true;
            aout_fail_stage = 0;
            if (shm) bg_mp_fill_shared(shm, st);
          } else if (silent_aout) {
            long long resume_ms = cur_is_radio ? 0 : (long long)libvlc_media_player_get_time(mp);
            if (resume_ms < 0) resume_ms = 0;
            bg_mp_log("bg_miniplayer: audio silencioso detectado (vol=%d, dec=%d, played=%d, lost=%d, stage=%d), trocando saida...",
                      cur_vol, dec_audio, played_abuf, lost_abuf, aout_fail_stage);
            const char *next_aout = "alsa";
            const char *next_dev = "default";
            if (bridge) next_aout = "amem";
            else bg_mp_pick_fallback_aout(started_pulse, aout_fail_stage, &next_aout, &next_dev);
            aout_fail_stage++;
            if (bg_mp_rebuild_vlc(&inst, &mp, next_aout, next_dev)) {
              playing_since_ms = 0;
              playing_vol_applied = false;
              aout_health_checked = false;
              bg_mp_play_current(inst, mp, st, resume_ms);
              vol_sync_ticks = 30;
            }
          } else {
            if (!st->output_ready) aout_health_checked = false;
            aout_fail_stage = 0;
            if (st->output_ready) bg_mp_log("bg_miniplayer: audio ativo verificado (vol=%d%%, dec=%d, played=%d)",
                      cur_vol, dec_audio, played_abuf);
          }
        }
      } else if (vstate == libvlc_Ended && !cur_is_radio) {
        err_retry_count = 0;
        playing_since_ms = 0;
        playing_vol_applied = false;
        aout_health_checked = false;
        if (!st->playing_radio_menu) {
          if (st->repeat_mode == 1) {
            /* Repeat current track */
          } else {
            bg_mp_skip_media(st, +1, true);
          }
        }
        st->pos_sec = 0;
        st->dur_sec = 0;
        bg_mp_play_current(inst, mp, st, 0);
        if (st->started && !st->overlay_open && bg_mp_current_media(st, NULL, &cur_title, NULL, NULL, NULL) && cur_title) {
          bg_mp_trigger_toast(st, cur_title, loop_now);
        }
        vol_sync_ticks = 30;
        if (shm) bg_mp_fill_shared(shm, st);
        if (st->overlay_open && fb.map) {
          bg_fb_render(&fb, st);
          fb_last_blit_ms = loop_now;
        }
      } else if ((vstate == libvlc_Error || (cur_is_radio && vstate == libvlc_Ended)) &&
                 loop_now - last_err_retry_ms >= bg_retry_delay_ms(cur_is_radio, err_retry_count)) {
        last_err_retry_ms = loop_now;
        playing_since_ms = 0;
        playing_vol_applied = false;
        aout_health_checked = false;
        err_retry_count++;
        bg_mp_log("bg_miniplayer: erro de audio %s (tentativa %d, stage=%d): %s",
                  bg_local_active ? "local" : "VLC", err_retry_count, aout_fail_stage,
                  bg_local_active ? kp_amem_error : "falha de reproducao");
        if (bg_local_active && kp_amem_error[0]) {
          /* Device may still be starting. Retry without skipping the selected song. */
          kp_amem_shutdown();
          kp_amem_active = true;
          bg_mp_play_current(inst, mp, st, (long long)st->pos_sec * 1000);
          continue;
        }
        if (!cur_is_radio && !bg_local_active && aout_fail_stage < 5) {
          const char *next_aout = "alsa";
          const char *next_dev = "default";
          if (bridge) next_aout = "amem";
          else bg_mp_pick_fallback_aout(started_pulse, aout_fail_stage, &next_aout, &next_dev);
          aout_fail_stage++;
          if (bg_mp_rebuild_vlc(&inst, &mp, next_aout, next_dev)) {
            err_retry_count = 0;
          }
        }
        if (!cur_is_radio && err_retry_count >= 2 && cur_cnt > 1) {
          bg_mp_skip_media(st, +1, false);
          err_retry_count = 0;
        }
        if (err_retry_count <= 4) {
          bg_mp_play_current(inst, mp, st, 0);
          vol_sync_ticks = 30;
        } else {
          st->started = false;
          st->paused = true;
          aout_fail_stage = 0;
          st->playback_failed = true;
          bg_mp_log("bg_miniplayer: reprodução interrompida após falhas do VLC");
        }
        if (shm) bg_mp_fill_shared(shm, st);
      }
    }

    BgMpAction act = bg_evdev_poll_action(&ev);

    /* Release legacy EVIOCGRAB only once buttons are released so zero stuck keys occur */
    if (pending_ungrab && (!bg_evdev_any_button_down(&ev) || loop_now >= pending_ungrab_deadline_ms)) {
      bg_evdev_set_grab(&ev, false);
      pending_ungrab = false;
    }

    if (act != BG_ACT_NONE) {
      if (st->track_count == 0 && !st->playing_radio_menu &&
          (act == BG_ACT_L3_R3 || act == BG_ACT_CONFIRM || act == BG_ACT_R2 || act == BG_ACT_L2)) {
        BgMpState *reloaded = (BgMpState *)calloc(1, sizeof(*reloaded));
        if (reloaded && bg_mp_load_json_file(json_path, reloaded) && reloaded->track_count > 0) {
          bool was_open = st->overlay_open;
          int prev_pane = st->active_pane;
          reloaded->overlay_open = was_open;
          reloaded->active_pane = prev_pane;
          reloaded->battery_pct = st->battery_pct;
          memcpy(reloaded->clock_hhmm, st->clock_hhmm, sizeof(reloaded->clock_hhmm));
          *st = *reloaded;
          bg_mp_load_radios_from_dir(st, gamedir);
          bg_mp_load_tuya_from_dir(st, gamedir);
        }
        free(reloaded);
      }
      unsigned int flags = bg_mp_handle_action(st, act);
      if (flags != BG_RES_NONE) {
        if (flags & BG_RES_OPEN_OVERLAY) {
          fprintf(stderr, "bg_miniplayer: abrindo Mini-Player KPlayer (L3+R3)\n");
          /* Refresh KPlayer configured radios & Tuya Smart devices on open */
          bg_mp_load_radios_from_dir(st, gamedir);
          if (!st->tuya_busy) {
            bg_mp_load_tuya_from_dir(st, gamedir);
          }
          if (st->active_pane == (int)KP_OV_PANE_RADIO && st->radio_count == 0 && !st->radio_loading) {
            flags |= BG_RES_RADIO_REFRESH;
          }
          pending_ungrab = false;
          /* Wait briefly for GLES/SDL hook; only fall back to /dev/fb0 if unhooked */
          fb_fallback_pending = true;
          fb_open_start_ms = loop_now;
          fb_open_prev_draw_ms = shm ? shm->last_draw_ms : 0;
          if (!system_mode && game_pid > 1) {
            if (!input_hook_alive && !gl_hook_alive) {
              bg_evdev_set_grab(&ev, true);
            }
            if (!shm) {
              fb_fallback_pending = false;
              if (!game_stopped) {
                bg_mp_signal_game(game_pid, SIGSTOP);
                game_stopped = true;
              }
              if (bg_fb_open(&fb)) {
                bg_fb_render(&fb, st);
                fb_last_blit_ms = loop_now;
              }
            }
          } else if (!shm) {
            fb_fallback_pending = false;
            if (bg_fb_open(&fb)) {
              if (!input_hook_alive) bg_evdev_set_grab(&ev, true);
              bg_fb_render(&fb, st);
              fb_last_blit_ms = loop_now;
            }
          }
        }
        if (flags & BG_RES_TRACK_CHANGED) {
          err_retry_count = 0;
          playing_since_ms = 0;
          playing_vol_applied = false;
          aout_health_checked = false;
          bg_mp_play_current(inst, mp, st, 0);
          if (st->started && !st->overlay_open && bg_mp_current_media(st, NULL, &cur_title, NULL, NULL, NULL) && cur_title) {
            bg_mp_trigger_toast(st, cur_title, loop_now);
          }
          vol_sync_ticks = 30;
        }
        if (flags & BG_RES_PAUSE_TOGGLED) {
          if (bg_local_active) {
            bg_local_set_soft_paused(st->paused);
          } else if (!st->paused) {
            libvlc_state_t cur_vs = libvlc_media_player_get_state(mp);
            if (cur_vs == libvlc_NothingSpecial || cur_vs == libvlc_Stopped ||
                cur_vs == libvlc_Ended || cur_vs == libvlc_Error) {
              err_retry_count = 0;
              playing_since_ms = 0;
              playing_vol_applied = false;
              aout_health_checked = false;
              bg_mp_play_current(inst, mp, st, 0);
              vol_sync_ticks = 30;
            } else {
              libvlc_media_player_set_pause(mp, 0);
              bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
            }
          } else {
            libvlc_media_player_set_pause(mp, 1);
          }
          bg_mp_save_resume_now(gamedir, mp, st);
        }
        if (flags & BG_RES_VOLUME_CHANGED) {
          st->mute = false;
          bg_mp_apply_volume(mp, bg_mp_effective_volume(st));
          bg_mp_save_resume_now(gamedir, mp, st);
        }
        if (flags & BG_RES_TUYA_TOGGLE) {
          if (st->tuya_req_idx >= 0 && st->tuya_req_idx < st->tuya_count) {
            bg_mp_tuya_start_toggle(st, gamedir, st->tuya_req_idx);
          }
        }
        if (flags & BG_RES_TUYA_SCAN) {
          bg_mp_tuya_start_scan(st, gamedir);
        }
        if (flags & BG_RES_RADIO_REFRESH) {
          bg_mp_radio_start_fetch(st, gamedir);
        }
        if (flags & BG_RES_TUYA_VIS_CHANGED) {
          bg_mp_save_tuya_panel_pref(st, gamedir);
        }
        if (flags & BG_RES_CLOSE_OVERLAY) {
          fprintf(stderr, "bg_miniplayer: ocultando Mini-Player KPlayer\n");
          fb_fallback_pending = false;
          if (shm) {
            /* Briefly swallow closing key-up/bounce events so EmulationStation/game never triggers A/B */
            shm->swallow_until_ms = loop_now + 260;
          }
          bg_fb_close(&fb);
          if (ev.grabbed) {
            pending_ungrab = true;
            pending_ungrab_deadline_ms = loop_now + 240;
          }
          if (game_stopped) {
            bg_mp_signal_game(game_pid, SIGCONT);
            game_stopped = false;
          }
        }
        if (shm) {
          bg_mp_fill_shared(shm, st);
        }
        if ((flags & (BG_RES_REDRAW | BG_RES_TUYA_TOGGLE | BG_RES_TUYA_SCAN | BG_RES_RADIO_REFRESH)) &&
            st->overlay_open && fb.map) {
          bg_fb_render(&fb, st);
          fb_last_blit_ms = loop_now;
        }
      }
    }

    bool idle_player = (!st->started || st->paused) && !st->overlay_open &&
                       !pending_ungrab && !fb_fallback_pending && !st->sleep_fading;
    nanosleep(idle_player ? &idle_poll : &ts, NULL);
  }

  /* Guaranteed safe teardown: persist resume state, close IPC/hardware watchers, never freeze game */
  bg_mp_save_resume_now(gamedir, mp, st);
  bg_bt_stop(&bt_watch);
  bg_avrcp_close(&avrcp);
  bg_jack_close(&jack);
  bg_ipc_close(&ipc);
  bg_mp_shm_close(shm);
  bg_fb_close(&fb);
  bg_evdev_close_all(&ev);
  if (game_stopped) {
    bg_mp_signal_game(game_pid, SIGCONT);
    game_stopped = false;
  }
  bg_local_close();
  libvlc_media_player_stop(mp);
  libvlc_media_player_release(mp);
  libvlc_release(inst);
  if (bridge) kp_amem_shutdown();
  free(st);
  bg_mp_log_close();
  return 0;
}

#endif /* KPLAYER_BG_MINIPLAYER_TEST_ONLY */
#endif /* KPLAYER_BG_MINIPLAYER_H */
