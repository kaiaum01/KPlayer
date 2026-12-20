#ifndef KPLAYER_BG_AUDIO_HW_H
#define KPLAYER_BG_AUDIO_HW_H

/*
 * KPlayer v3.2.5 — DavMP3-inspired background audio hardware & IPC helpers
 *
 * Self-contained POSIX C header (zero extra link libs beyond -lpthread -lm -ldl):
 *   1) Unix domain socket IPC server (chmod 0600, tab-separated text lines)
 *      + CLI helper `bg_ctl_main()` (`./kplayer --bg-ctl <CMD> [args...]`)
 *   2) Headphone jack watcher (evdev SW_HEADPHONE_INSERT) with safe
 *      fork/execvp("amixer", ...) Playback Path switching (SPK_HP / HP)
 *   3) AVRCP Bluetooth headset media key watcher (KEY_PLAYPAUSE, NEXT, PREV, etc.)
 *      with 150 ms debounce and hot-plug rescan
 *   4) PulseAudio/PipeWire Bluetooth default-sink watcher (pactl subscribe, no shell)
 *   5) Atomic resume state persistence (bg-state.ini) & optional bg_audio.cfg loader
 */

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/input.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define BG_IPC_MAX_CLIENTS 4
#define BG_IPC_BUF_CAP 2048
#define BG_AVRCP_MAX_FDS 8
#define BG_AVRCP_DEBOUNCE_MS 150

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

static const char *bg_ipc_sock_path(void) {
  const char *env = getenv("KPLAYER_BG_SOCK");
  if (env && env[0] && strlen(env) < 104) return env;
  return "/dev/shm/kplayer-bg.sock";
}

/* ==================== OPTIONAL bg_audio.cfg ==================== */

typedef struct {
  char route_speaker[32];
  char route_headphones[32];
  bool avrcp_enabled;
  bool bt_watch_enabled;
} BgHwConfig;

static void bg_hw_config_defaults(BgHwConfig *cfg) {
  if (!cfg) return;
  snprintf(cfg->route_speaker, sizeof(cfg->route_speaker), "SPK_HP");
  snprintf(cfg->route_headphones, sizeof(cfg->route_headphones), "HP");
  cfg->avrcp_enabled = true;
  cfg->bt_watch_enabled = true;
}

static bool bg_hw_parse_bool(const char *s, bool fallback) {
  if (!s || !s[0]) return fallback;
  if (!strcasecmp(s, "1") || !strcasecmp(s, "true") || !strcasecmp(s, "on") || !strcasecmp(s, "yes"))
    return true;
  if (!strcasecmp(s, "0") || !strcasecmp(s, "false") || !strcasecmp(s, "off") || !strcasecmp(s, "no"))
    return false;
  return fallback;
}

static bool bg_hw_safe_route_token(const char *s) {
  if (!s || !s[0] || strlen(s) > 28) return false;
  for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
    if (!isalnum(*p) && *p != '_' && *p != '-' && *p != ' ') return false;
  }
  return true;
}

static void bg_hw_load_config(const char *gamedir, BgHwConfig *cfg) {
  bg_hw_config_defaults(cfg);
  if (!gamedir || !gamedir[0] || !cfg) return;
  char path[PATH_MAX];
  int n = snprintf(path, sizeof(path), "%s/bg_audio.cfg", gamedir);
  if (n < 0 || (size_t)n >= sizeof(path)) return;
  FILE *f = fopen(path, "r");
  if (!f) return;
  char line[256];
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    char *p = line;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == '#') continue;
    char *eq = strchr(p, '=');
    if (!eq) continue;
    *eq++ = 0;
    while (*eq == ' ' || *eq == '\t') eq++;
    size_t klen = strlen(p);
    while (klen > 0 && (p[klen - 1] == ' ' || p[klen - 1] == '\t')) p[--klen] = 0;
    size_t vlen = strlen(eq);
    while (vlen > 0 && (eq[vlen - 1] == ' ' || eq[vlen - 1] == '\t')) eq[--vlen] = 0;
    if (!strcmp(p, "route_speaker") && bg_hw_safe_route_token(eq)) {
      snprintf(cfg->route_speaker, sizeof(cfg->route_speaker), "%s", eq);
    } else if (!strcmp(p, "route_headphones") && bg_hw_safe_route_token(eq)) {
      snprintf(cfg->route_headphones, sizeof(cfg->route_headphones), "%s", eq);
    } else if (!strcmp(p, "avrcp")) {
      cfg->avrcp_enabled = bg_hw_parse_bool(eq, true);
    } else if (!strcmp(p, "bt_watch")) {
      cfg->bt_watch_enabled = bg_hw_parse_bool(eq, true);
    }
  }
  fclose(f);
}

/* ==================== PERSISTENT RESUME STATE (bg-state.ini) ==================== */

typedef struct {
  bool valid;
  bool is_radio;
  bool shuffle;
  bool mute;
  int repeat_mode; /* 0=off, 1=track, 2=queue */
  int volume_pct;
  long long pos_ms;
  char uri[1024];
} BgResumeState;

static void bg_state_load(const char *gamedir, BgResumeState *out) {
  if (!out) return;
  memset(out, 0, sizeof(*out));
  out->volume_pct = -1;
  if (!gamedir || !gamedir[0]) return;
  char path[PATH_MAX];
  int n = snprintf(path, sizeof(path), "%s/bg-state.ini", gamedir);
  if (n < 0 || (size_t)n >= sizeof(path)) return;
  FILE *f = fopen(path, "r");
  if (!f) return;
  char line[1280];
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    char *eq = strchr(line, '=');
    if (!eq) continue;
    *eq++ = 0;
    if (!strcmp(line, "uri")) {
      snprintf(out->uri, sizeof(out->uri), "%s", eq);
    } else if (!strcmp(line, "pos_ms")) {
      long long v = strtoll(eq, NULL, 10);
      out->pos_ms = v > 0 ? v : 0;
    } else if (!strcmp(line, "vol")) {
      long v = strtol(eq, NULL, 10);
      if (v >= 0 && v <= 100) out->volume_pct = (int)v;
    } else if (!strcmp(line, "shuffle")) {
      out->shuffle = bg_hw_parse_bool(eq, false);
    } else if (!strcmp(line, "mute")) {
      out->mute = bg_hw_parse_bool(eq, false);
    } else if (!strcmp(line, "repeat")) {
      long v = strtol(eq, NULL, 10);
      out->repeat_mode = (v >= 0 && v <= 2) ? (int)v : 0;
    } else if (!strcmp(line, "is_radio")) {
      out->is_radio = bg_hw_parse_bool(eq, false);
    }
  }
  fclose(f);
  out->valid = (out->uri[0] != 0 || out->volume_pct >= 0);
}

static bool bg_state_save(const char *gamedir, const char *uri, bool is_radio,
                          long long pos_ms, int volume_pct, bool mute,
                          bool shuffle, int repeat_mode) {
  if (!gamedir || !gamedir[0]) return false;
  char tmp[PATH_MAX], dst[PATH_MAX];
  int n1 = snprintf(tmp, sizeof(tmp), "%s/bg-state.ini.tmp", gamedir);
  int n2 = snprintf(dst, sizeof(dst), "%s/bg-state.ini", gamedir);
  if (n1 < 0 || (size_t)n1 >= sizeof(tmp) || n2 < 0 || (size_t)n2 >= sizeof(dst)) return false;
  FILE *f = fopen(tmp, "w");
  if (!f) return false;
  if (uri && uri[0]) {
    fprintf(f, "uri=");
    for (const unsigned char *p = (const unsigned char *)uri; *p; p++) {
      if (*p >= 32 && *p != 127) fputc(*p, f);
    }
    fputc('\n', f);
  }
  fprintf(f, "is_radio=%d\n", is_radio ? 1 : 0);
  fprintf(f, "pos_ms=%lld\n", pos_ms > 0 ? pos_ms : 0);
  if (volume_pct < 0) volume_pct = 0;
  if (volume_pct > 100) volume_pct = 100;
  fprintf(f, "vol=%d\n", volume_pct);
  fprintf(f, "mute=%d\n", mute ? 1 : 0);
  fprintf(f, "shuffle=%d\n", shuffle ? 1 : 0);
  fprintf(f, "repeat=%d\n", (repeat_mode >= 0 && repeat_mode <= 2) ? repeat_mode : 0);
  if (fclose(f) != 0) {
    (void)unlink(tmp);
    return false;
  }
  if (rename(tmp, dst) != 0) {
    (void)unlink(tmp);
    return false;
  }
  return true;
}

/* ==================== HEADPHONE JACK WATCHER + PLAYBACK PATH ==================== */

static bool bg_hw_has_bit(const unsigned long *bits, int b) {
  const int w = (int)(8 * sizeof(unsigned long));
  return (bits[b / w] & (1UL << (b % w))) != 0;
}

static bool bg_hw_set_playback_path(const char *item) {
  if (!item || !bg_hw_safe_route_token(item)) return false;
  const char *env_no = getenv("KPLAYER_NO_ROUTE");
  if (env_no && env_no[0] && env_no[0] != '0') return false;
  static const char *const cards[] = {"default", "0", NULL};
  for (int i = 0; cards[i]; i++) {
    pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
      int dn = open("/dev/null", O_RDWR);
      if (dn >= 0) {
        (void)dup2(dn, STDIN_FILENO);
        (void)dup2(dn, STDOUT_FILENO);
        (void)dup2(dn, STDERR_FILENO);
        if (dn > 2) close(dn);
      }
      if (i == 0) {
        char *const av[] = {"amixer", "-q", "sset", "Playback Path", (char *)item, NULL};
        execvp("amixer", av);
      } else {
        char *const av[] = {"amixer", "-q", "-c", (char *)cards[i], "sset", "Playback Path", (char *)item, NULL};
        execvp("amixer", av);
      }
      _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
      if (errno != EINTR) return false;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return true;
  }
  return false;
}

typedef struct {
  int fd;
  bool headphones_in;
  int64_t next_reopen_ms;
} BgJackWatcher;

static void bg_jack_init(BgJackWatcher *jw) {
  if (!jw) return;
  jw->fd = -1;
  jw->headphones_in = false;
  jw->next_reopen_ms = 0;
}

static bool bg_jack_open(BgJackWatcher *jw, const char *input_dir) {
  bg_jack_init(jw);
  if (!jw) return false;
  const char *env_no = getenv("KPLAYER_NO_JACK");
  if (env_no && env_no[0] && env_no[0] != '0') return false;
  const char *dir = (input_dir && input_dir[0]) ? input_dir : "/dev/input";
  DIR *d = opendir(dir);
  if (!d) return false;
  struct dirent *e;
  while ((e = readdir(d)) != NULL) {
    if (strncmp(e->d_name, "event", 5) != 0) continue;
    char p[PATH_MAX];
    int n = snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
    if (n < 0 || (size_t)n >= sizeof(p)) continue;
    int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) continue;
    unsigned long sw[(SW_MAX + 8 * sizeof(unsigned long)) / (8 * sizeof(unsigned long)) + 1];
    memset(sw, 0, sizeof(sw));
    if (ioctl(fd, EVIOCGBIT(EV_SW, sizeof(sw)), sw) >= 0 &&
        bg_hw_has_bit(sw, SW_HEADPHONE_INSERT)) {
      unsigned long state[sizeof(sw) / sizeof(unsigned long)];
      memset(state, 0, sizeof(state));
      if (ioctl(fd, EVIOCGSW(sizeof(state)), state) >= 0) {
        jw->headphones_in = bg_hw_has_bit(state, SW_HEADPHONE_INSERT);
      }
      jw->fd = fd;
      closedir(d);
      return true;
    }
    close(fd);
  }
  closedir(d);
  return false;
}

/* Returns true if headphone state changed. Closes fd on fatal read error (e.g. ENODEV). */
static bool bg_jack_poll(BgJackWatcher *jw) {
  if (!jw || jw->fd < 0) return false;
  bool changed = false;
  struct input_event ev;
  ssize_t r;
  while ((r = read(jw->fd, &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
    if (ev.type == EV_SW && ev.code == SW_HEADPHONE_INSERT) {
      bool now_hp = (ev.value != 0);
      if (now_hp != jw->headphones_in) {
        jw->headphones_in = now_hp;
        changed = true;
      }
    }
  }
  if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
    close(jw->fd);
    jw->fd = -1;
    jw->next_reopen_ms = 0;
  }
  return changed;
}

/* Reopens the headphone jack evdev node if disconnected, throttled every 5 seconds. */
static bool bg_jack_poll_with_reopen(BgJackWatcher *jw, int64_t now_ms, const char *input_dir) {
  if (!jw) return false;
  if (jw->fd < 0) {
    if (now_ms < jw->next_reopen_ms) return false;
    bool prev_hp = jw->headphones_in;
    bool opened = bg_jack_open(jw, input_dir);
    /* bg_jack_open initializes the watcher even when no node was found. */
    jw->next_reopen_ms = now_ms + 5000;
    if (!opened) jw->headphones_in = prev_hp;
    return opened && jw->headphones_in != prev_hp;
  }
  return bg_jack_poll(jw);
}

static void bg_jack_close(BgJackWatcher *jw) {
  if (!jw) return;
  if (jw->fd >= 0) close(jw->fd);
  jw->fd = -1;
  jw->next_reopen_ms = 0;
}

/* ==================== AVRCP BLUETOOTH MEDIA BUTTON WATCHER ==================== */

static const char *bg_avrcp_cmd_for_key(int code) {
  switch (code) {
    case KEY_PLAYPAUSE: return "TOGGLE";
    case KEY_PLAYCD: return "PLAY";
    case KEY_PAUSECD: return "PAUSE";
    case KEY_NEXTSONG: return "NEXT";
    case KEY_PREVIOUSSONG: return "PREV";
    case KEY_STOPCD: return "STOP";
    case KEY_FASTFORWARD: return "SEEKREL\t10000";
    case KEY_REWIND: return "SEEKREL\t-10000";
    default: return NULL;
  }
}

typedef struct {
  int fds[BG_AVRCP_MAX_FDS];
  char paths[BG_AVRCP_MAX_FDS][128];
  int count;
  int64_t next_scan_ms;
  int last_code;
  int64_t last_at_ms;
} BgAvrcpWatcher;

static void bg_avrcp_init(BgAvrcpWatcher *aw) {
  if (!aw) return;
  memset(aw, 0, sizeof(*aw));
  for (int i = 0; i < BG_AVRCP_MAX_FDS; i++) aw->fds[i] = -1;
  aw->last_code = -1;
}

static void bg_avrcp_close(BgAvrcpWatcher *aw) {
  if (!aw) return;
  for (int i = 0; i < aw->count; i++) {
    if (aw->fds[i] >= 0) close(aw->fds[i]);
    aw->fds[i] = -1;
  }
  aw->count = 0;
}

static bool bg_avrcp_has_path(const BgAvrcpWatcher *aw, const char *p) {
  for (int i = 0; i < aw->count; i++) {
    if (!strcmp(aw->paths[i], p)) return true;
  }
  return false;
}

static bool bg_hw_icontains(const char *hay, const char *needle) {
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

static bool bg_avrcp_is_media_device(int fd) {
  char name[256];
  memset(name, 0, sizeof(name));
  if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) >= 0 && bg_hw_icontains(name, "AVRCP")) {
    return true;
  }
  /* Fallback for Bluetooth headsets that omit "AVRCP" from their input device name.
   * Exclude gamepads (BTN_SOUTH) and full keyboards (KEY_A) to avoid false grabs. */
  const int w = (int)(8 * sizeof(unsigned long));
  unsigned long keys[(KEY_MAX + 8 * sizeof(unsigned long)) / (8 * sizeof(unsigned long)) + 1];
  memset(keys, 0, sizeof(keys));
  if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0) return false;
  (void)w;
  bool has_media = bg_hw_has_bit(keys, KEY_PLAYPAUSE) ||
                   (bg_hw_has_bit(keys, KEY_NEXTSONG) && bg_hw_has_bit(keys, KEY_PREVIOUSSONG));
  bool is_pad_or_kbd = bg_hw_has_bit(keys, BTN_SOUTH) || bg_hw_has_bit(keys, KEY_A);
  return has_media && !is_pad_or_kbd;
}

static void bg_avrcp_scan(BgAvrcpWatcher *aw, const char *input_dir) {
  if (!aw) return;
  const char *dir = (input_dir && input_dir[0]) ? input_dir : "/dev/input";
  DIR *d = opendir(dir);
  if (!d) return;
  struct dirent *e;
  while (aw->count < BG_AVRCP_MAX_FDS && (e = readdir(d)) != NULL) {
    if (strncmp(e->d_name, "event", 5) != 0) continue;
    char p[128];
    int n = snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
    if (n < 0 || (size_t)n >= sizeof(p)) continue;
    if (bg_avrcp_has_path(aw, p)) continue;
    int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) continue;
    if (!bg_avrcp_is_media_device(fd)) {
      close(fd);
      continue;
    }
    aw->fds[aw->count] = fd;
    snprintf(aw->paths[aw->count], sizeof(aw->paths[0]), "%s", p);
    aw->count++;
  }
  closedir(d);
}

/* Returns a static command string (e.g. "TOGGLE") if a debounced media key was pressed. */
static const char *bg_avrcp_poll(BgAvrcpWatcher *aw, bool enabled, int64_t now_ms,
                                 const char *input_dir) {
  if (!aw) return NULL;
  const char *env_no = getenv("KPLAYER_NO_AVRCP");
  if (!enabled || (env_no && env_no[0] && env_no[0] != '0')) {
    if (aw->count > 0) bg_avrcp_close(aw);
    return NULL;
  }
  if (now_ms >= aw->next_scan_ms) {
    aw->next_scan_ms = now_ms + 2000;
    bg_avrcp_scan(aw, input_dir);
  }
  const char *emit = NULL;
  for (int i = 0; i < aw->count; ) {
    int fd = aw->fds[i];
    struct input_event ev;
    ssize_t r;
    bool drop = false;
    while ((r = read(fd, &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
      if (ev.type == EV_KEY && ev.value == 1) {
        const char *cmd = bg_avrcp_cmd_for_key(ev.code);
        if (cmd && !(ev.code == aw->last_code && (now_ms - aw->last_at_ms) < BG_AVRCP_DEBOUNCE_MS)) {
          aw->last_code = ev.code;
          aw->last_at_ms = now_ms;
          emit = cmd;
        }
      }
    }
    if (r < 0 && errno != EAGAIN && errno != EINTR) drop = true;
    if (drop) {
      close(fd);
      aw->count--;
      aw->fds[i] = aw->fds[aw->count];
      memcpy(aw->paths[i], aw->paths[aw->count], sizeof(aw->paths[0]));
      aw->fds[aw->count] = -1;
      continue;
    }
    i++;
  }
  return emit;
}

/* ==================== PULSEAUDIO BLUETOOTH SINK WATCHER ==================== */

typedef struct {
  pthread_t thread;
  pthread_mutex_t pid_mu;
  bool mu_init;
  bool started;
  _Atomic int stop;
  _Atomic int bt_active;
  volatile sig_atomic_t child_pid;
} BgBtWatcher;

static bool bg_bt_probe_default_sink(bool *out_missing) {
  if (out_missing) *out_missing = false;
  int pfd[2];
  if (pipe(pfd) != 0) return false;
  pid_t pid = fork();
  if (pid < 0) {
    close(pfd[0]);
    close(pfd[1]);
    return false;
  }
  if (pid == 0) {
    (void)dup2(pfd[1], STDOUT_FILENO);
    close(pfd[0]);
    close(pfd[1]);
    int dn = open("/dev/null", O_WRONLY);
    if (dn >= 0) {
      (void)dup2(dn, STDERR_FILENO);
      if (dn > 2) close(dn);
    }
    const char *ps = getenv("PULSE_SERVER");
    if (ps && ps[0]) {
      char srv[256];
      snprintf(srv, sizeof(srv), "--server=%s", ps);
      char *const av[] = {"pactl", srv, "get-default-sink", NULL};
      execvp("pactl", av);
    } else {
      char *const av[] = {"pactl", "get-default-sink", NULL};
      execvp("pactl", av);
    }
    _exit(127);
  }
  close(pfd[1]);
  char buf[256];
  memset(buf, 0, sizeof(buf));
  struct pollfd watch = { .fd = pfd[0], .events = POLLIN };
  ssize_t nr = -1;
  if (poll(&watch, 1, 1200) > 0) nr = read(pfd[0], buf, sizeof(buf) - 1);
  else (void)kill(pid, SIGKILL);
  close(pfd[0]);
  int status = 0;
  while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
  if (WIFEXITED(status) && WEXITSTATUS(status) == 127) {
    if (out_missing) *out_missing = true;
    return false;
  }
  return nr > 0 && strncmp(buf, "bluez", 5) == 0;
}

static void *bg_bt_thread_main(void *arg) {
  BgBtWatcher *bw = (BgBtWatcher *)arg;
  bool missing = false;
  bool initial = bg_bt_probe_default_sink(&missing);
  bw->bt_active = initial ? 1 : 0;
  if (missing) return NULL;
  while (!bw->stop) {
    int pfd[2];
    if (pipe(pfd) != 0) break;
    pthread_mutex_lock(&bw->pid_mu);
    if (bw->stop) {
      pthread_mutex_unlock(&bw->pid_mu);
      close(pfd[0]);
      close(pfd[1]);
      break;
    }
    pid_t pid = fork();
    if (pid < 0) {
      pthread_mutex_unlock(&bw->pid_mu);
      close(pfd[0]);
      close(pfd[1]);
      break;
    }
    if (pid == 0) {
      (void)dup2(pfd[1], STDOUT_FILENO);
      close(pfd[0]);
      close(pfd[1]);
      int dn = open("/dev/null", O_WRONLY);
      if (dn >= 0) {
        (void)dup2(dn, STDERR_FILENO);
        if (dn > 2) close(dn);
      }
      const char *ps = getenv("PULSE_SERVER");
      if (ps && ps[0]) {
        char srv[256];
        snprintf(srv, sizeof(srv), "--server=%s", ps);
        char *const av[] = {"pactl", srv, "subscribe", NULL};
        execvp("pactl", av);
      } else {
        char *const av[] = {"pactl", "subscribe", NULL};
        execvp("pactl", av);
      }
      _exit(127);
    }
    bw->child_pid = (sig_atomic_t)pid;
    pthread_mutex_unlock(&bw->pid_mu);
    close(pfd[1]);
    FILE *f = fdopen(pfd[0], "r");
    char line[512];
    while (!bw->stop && f && fgets(line, sizeof(line), f)) {
      if (!strstr(line, " on sink ") && !strstr(line, " on server")) continue;
      struct timespec db = {0, 250000000L};
      nanosleep(&db, NULL);
      if (bw->stop) break;
      bool probe_missing = false;
      int now_bt = bg_bt_probe_default_sink(&probe_missing) ? 1 : 0;
      if (probe_missing) {
        bw->stop = 1;
        break;
      }
      if (now_bt != bw->bt_active) {
        bw->bt_active = now_bt;
      }
    }
    if (f) fclose(f);
    else close(pfd[0]);
    pthread_mutex_lock(&bw->pid_mu);
    bw->child_pid = 0;
    pthread_mutex_unlock(&bw->pid_mu);
    (void)kill(pid, SIGTERM);
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    if (WIFEXITED(st) && WEXITSTATUS(st) == 127) break;
    for (int i = 0; i < 50 && !bw->stop; i++) {
      struct timespec wt = {0, 100000000L};
      nanosleep(&wt, NULL);
    }
  }
  return NULL;
}

static void bg_bt_init(BgBtWatcher *bw) {
  if (!bw) return;
  memset(bw, 0, sizeof(*bw));
}

static void bg_bt_start(BgBtWatcher *bw, bool pulse_mode, bool enabled) {
  bg_bt_init(bw);
  if (!bw || !pulse_mode || !enabled) return;
  const char *env_no = getenv("KPLAYER_NO_BT_WATCH");
  if (env_no && env_no[0] && env_no[0] != '0') return;
  if (pthread_mutex_init(&bw->pid_mu, NULL) != 0) return;
  bw->mu_init = true;
  bw->stop = 0;
  if (pthread_create(&bw->thread, NULL, bg_bt_thread_main, bw) == 0) {
    bw->started = true;
  } else {
    pthread_mutex_destroy(&bw->pid_mu);
    bw->mu_init = false;
  }
}

static void bg_bt_stop(BgBtWatcher *bw) {
  if (!bw) return;
  if (bw->started) {
    if (bw->mu_init) pthread_mutex_lock(&bw->pid_mu);
    bw->stop = 1;
    pid_t cp = (pid_t)bw->child_pid;
    if (cp > 1) (void)kill(cp, SIGTERM);
    if (bw->mu_init) pthread_mutex_unlock(&bw->pid_mu);
    pthread_join(bw->thread, NULL);
    bw->started = false;
  }
  if (bw->mu_init) {
    pthread_mutex_destroy(&bw->pid_mu);
    bw->mu_init = false;
  }
}

/* ==================== UNIX SOCKET IPC SERVER ==================== */

typedef struct {
  int fd;
  char buf[BG_IPC_BUF_CAP];
  size_t len;
} BgIpcClient;

typedef struct {
  int listen_fd;
  char sock_path[128];
  BgIpcClient clients[BG_IPC_MAX_CLIENTS];
} BgIpcServer;

static void bg_ipc_init(BgIpcServer *srv) {
  if (!srv) return;
  srv->listen_fd = -1;
  srv->sock_path[0] = 0;
  for (int i = 0; i < BG_IPC_MAX_CLIENTS; i++) {
    srv->clients[i].fd = -1;
    srv->clients[i].len = 0;
    srv->clients[i].buf[0] = 0;
  }
}

static bool bg_ipc_open(BgIpcServer *srv, const char *path) {
  bg_ipc_init(srv);
  if (!srv || !path || !path[0] || strlen(path) >= sizeof(((struct sockaddr_un *)0)->sun_path))
    return false;
  int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if (fd < 0) return false;
  struct sockaddr_un addr;
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);
  (void)unlink(path);
  if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(fd, 4) != 0) {
    close(fd);
    return false;
  }
  (void)chmod(path, 0600);
  srv->listen_fd = fd;
  snprintf(srv->sock_path, sizeof(srv->sock_path), "%s", path);
  return true;
}

static void bg_ipc_close(BgIpcServer *srv) {
  if (!srv) return;
  for (int i = 0; i < BG_IPC_MAX_CLIENTS; i++) {
    if (srv->clients[i].fd >= 0) close(srv->clients[i].fd);
    srv->clients[i].fd = -1;
    srv->clients[i].len = 0;
  }
  if (srv->listen_fd >= 0) {
    close(srv->listen_fd);
    srv->listen_fd = -1;
  }
  if (srv->sock_path[0]) {
    (void)unlink(srv->sock_path);
    srv->sock_path[0] = 0;
  }
}

static void bg_ipc_send_all(int fd, const char *msg) {
  if (fd < 0 || !msg) return;
  size_t left = strlen(msg);
  const char *p = msg;
  while (left > 0) {
    ssize_t w = send(fd, p, left, MSG_NOSIGNAL);
    if (w <= 0) break;
    p += w;
    left -= (size_t)w;
  }
}

typedef void (*BgIpcHandlerFn)(const char *line, char *reply, size_t reply_cap, void *ctx);

static void bg_ipc_poll(BgIpcServer *srv, BgIpcHandlerFn handler, void *ctx) {
  if (!srv || srv->listen_fd < 0 || !handler) return;
  for (;;) {
    int cfd = accept(srv->listen_fd, NULL, NULL);
    if (cfd < 0) break;
    int fl = fcntl(cfd, F_GETFL, 0);
    if (fl >= 0) (void)fcntl(cfd, F_SETFL, fl | O_NONBLOCK);
    (void)fcntl(cfd, F_SETFD, FD_CLOEXEC);
    int slot = -1;
    for (int i = 0; i < BG_IPC_MAX_CLIENTS; i++) {
      if (srv->clients[i].fd < 0) { slot = i; break; }
    }
    if (slot < 0) {
      bg_ipc_send_all(cfd, "ERR\tbusy\n");
      close(cfd);
      continue;
    }
    srv->clients[slot].fd = cfd;
    srv->clients[slot].len = 0;
    srv->clients[slot].buf[0] = 0;
  }

  for (int i = 0; i < BG_IPC_MAX_CLIENTS; i++) {
    BgIpcClient *cl = &srv->clients[i];
    if (cl->fd < 0) continue;
    char tmp[512];
    ssize_t n = recv(cl->fd, tmp, sizeof(tmp), 0);
    if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
      close(cl->fd);
      cl->fd = -1;
      cl->len = 0;
      continue;
    }
    if (n <= 0) continue;
    if (cl->len + (size_t)n >= BG_IPC_BUF_CAP) {
      bg_ipc_send_all(cl->fd, "ERR\tline_too_long\n");
      close(cl->fd);
      cl->fd = -1;
      cl->len = 0;
      continue;
    }
    memcpy(cl->buf + cl->len, tmp, (size_t)n);
    cl->len += (size_t)n;
    cl->buf[cl->len] = 0;

    char *nl;
    while ((nl = strchr(cl->buf, '\n')) != NULL) {
      *nl = 0;
      if (nl > cl->buf && nl[-1] == '\r') nl[-1] = 0;
      char reply[1024];
      reply[0] = 0;
      if (cl->buf[0]) {
        handler(cl->buf, reply, sizeof(reply), ctx);
        if (reply[0]) bg_ipc_send_all(cl->fd, reply);
      }
      size_t rem = cl->len - (size_t)((nl + 1) - cl->buf);
      memmove(cl->buf, nl + 1, rem);
      cl->len = rem;
      cl->buf[cl->len] = 0;
    }
  }
}

/* ==================== CLI CLIENT (`./kplayer --bg-ctl <CMD> [args...]`) ==================== */

static int bg_ctl_send_cmd(const char *sock_path, const char *line, char *out, size_t out_cap) {
  if (!sock_path || !sock_path[0] || !line || !line[0]) return 1;
  int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (fd < 0) return 1;
  struct sockaddr_un addr;
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  if (strlen(sock_path) >= sizeof(addr.sun_path)) {
    close(fd);
    return 1;
  }
  snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", sock_path);
  if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
    close(fd);
    return 1;
  }
  char msg[1024];
  int mlen = snprintf(msg, sizeof(msg), "%s\n", line);
  if (mlen <= 0 || (size_t)mlen >= sizeof(msg)) {
    close(fd);
    return 1;
  }
  bg_ipc_send_all(fd, msg);
  struct pollfd pfd;
  pfd.fd = fd;
  pfd.events = POLLIN;
  pfd.revents = 0;
  size_t total = 0;
  if (out && out_cap > 0) out[0] = 0;
  while (poll(&pfd, 1, 2000) > 0) {
    char tmp[512];
    ssize_t nr = recv(fd, tmp, sizeof(tmp) - 1, 0);
    if (nr <= 0) break;
    tmp[nr] = 0;
    if (out && out_cap > 1) {
      size_t space = out_cap - 1 - total;
      size_t copy = (size_t)nr < space ? (size_t)nr : space;
      memcpy(out + total, tmp, copy);
      total += copy;
      out[total] = 0;
    }
    if (strchr(tmp, '\n')) break;
  }
  close(fd);
  if (!out || !out[0]) return 1;
  return (strncmp(out, "OK", 2) == 0) ? 0 : 1;
}

static int bg_ctl_main(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr, "uso: %s --bg-ctl <COMANDO> [args...]\n", argv[0]);
    return 2;
  }
  char line[1024];
  size_t off = 0;
  line[0] = 0;
  for (int i = 2; i < argc; i++) {
    int w = snprintf(line + off, sizeof(line) - off, "%s%s", i > 2 ? "\t" : "", argv[i]);
    if (w < 0 || (size_t)w >= sizeof(line) - off) {
      fprintf(stderr, "comando longo demais\n");
      return 2;
    }
    off += (size_t)w;
  }
  char reply[1024] = {0};
  int rc = bg_ctl_send_cmd(bg_ipc_sock_path(), line, reply, sizeof(reply));
  if (!reply[0]) {
    fprintf(stderr, "bg-audio nao esta ativo (%s)\n", bg_ipc_sock_path());
    return 1;
  }
  fputs(reply, stdout);
  return rc;
}

#endif /* KPLAYER_BG_AUDIO_HW_H */
