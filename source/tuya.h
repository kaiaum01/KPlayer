/* Casa Smart (Smart Life QR Code Login — US Region) for R36S (mode 20). */
#ifndef KPLAYER_TUYA_H
#define KPLAYER_TUYA_H

#define TUYA_MAX_DEVICES 48

typedef struct {
  char id[72];
  char name[96];
  char room[48];
  char kind[24];
  char ip[32];
  bool online;
  bool power_on;
  char power_code[32];
  int brightness;
  int temp_val;
  char source[24];
} TuyaDeviceItem;

static TuyaDeviceItem tuya_devices[TUYA_MAX_DEVICES];
static int tuya_count = 0;
static int tuya_selected = 0;
static int tuya_offset = 0;
static int tuya_filter = 0; /* 0=Todos, 1=Luzes, 2=Tomadas, 3=Clima, 4=Sensores */
static bool tuya_config_open = false;
static int tuya_config_row = 0; /* 0=Power, 1=Brilho/Temp, 2=Cor/Modo, 3=Timer, 4=Mini-Player */
static int tuya_countdown_idx = 0;
static bool tuya_linked = false;
static char tuya_linked_user[48] = "";
static char tuya_cloud_err[128] = "";
static char tuya_mp_hidden[TUYA_MAX_DEVICES][72];
static int tuya_mp_hidden_count = 0;

/* Smart Life QR Code Login + In-App Virtual Keyboard state (no .cfg editing!) */
#define TUYA_QR_MAX_DIM 45
static bool tuya_qr_open = false;
static bool tuya_kbd_open = false;
static bool tuya_kbd_upper = false;
static int tuya_kbd_row = 0;
static int tuya_kbd_col = 0;
static char tuya_qr_token[128] = "";
static char tuya_qr_user_code[40] = "";
static char tuya_qr_matrix[TUYA_QR_MAX_DIM][TUYA_QR_MAX_DIM + 2];
static int tuya_qr_dim = 0;
static uint32_t tuya_qr_next_poll_ms = 0;

static pthread_mutex_t tuya_mutex = PTHREAD_MUTEX_INITIALIZER;
static bool tuya_busy = false;
static bool tuya_done = false;
static bool tuya_ok = false;
static int tuya_last_job = 0; /* 0=scan, 1=set, 2=qr-start, 3=qr-poll, 4=qr-logout */
static char tuya_status_msg[128] = "";

typedef struct {
  int job; /* 0=scan, 1=set dp, 2=qr-start, 3=qr-poll, 4=qr-logout */
  char dev_id[72];
  char code[48];
  char value[128];
  char vtype[12];
} TuyaJobArg;

static TuyaJobArg tuya_pending_job;

static const char *const tuya_kbd_rows_lower[4] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl-",
    "zxcvbnm_",
};

static const char *const tuya_kbd_rows_upper[4] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL-",
    "ZXCVBNM_",
};

static int tuya_run_helper(const char *const argv[]) {
  pid_t pid = fork();
  if (pid == 0) {
    int devnull = open("/dev/null", O_WRONLY);
    if (devnull >= 0) {
      dup2(devnull, STDOUT_FILENO);
      dup2(devnull, STDERR_FILENO);
      close(devnull);
    }
    execvp(argv[0], (char *const *)argv);
    _exit(127);
  }
  if (pid < 0) return -1;
  int st = 0;
  while (waitpid(pid, &st, 0) < 0) {
    if (errno != EINTR) return -1;
  }
  return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
}

static void tuya_load_saved_user_code(void) {
  if (tuya_qr_user_code[0]) return;
  FILE *f = fopen("tuya_user.txt", "r");
  if (!f) return;
  char line[64];
  if (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n \t")] = 0;
    if (line[0]) {
      snprintf(tuya_qr_user_code, sizeof(tuya_qr_user_code), "%.32s", line);
    }
  }
  fclose(f);
}

static void tuya_mp_hidden_load(void) {
  tuya_mp_hidden_count = 0;
  FILE *f = fopen("tuya_miniplayer.cfg", "r");
  if (!f) return;
  char line[128];
  while (tuya_mp_hidden_count < TUYA_MAX_DEVICES && fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n \t")] = 0;
    if (!strncmp(line, "hide:", 5) && line[5]) {
      snprintf(tuya_mp_hidden[tuya_mp_hidden_count++], sizeof(tuya_mp_hidden[0]), "%.71s", line + 5);
    }
  }
  fclose(f);
}

static bool tuya_mp_is_hidden(const char *dev_id) {
  if (!dev_id || !dev_id[0]) return false;
  for (int i = 0; i < tuya_mp_hidden_count; i++) {
    if (!strcmp(tuya_mp_hidden[i], dev_id)) return true;
  }
  return false;
}

static void tuya_mp_toggle_hidden(const char *dev_id) {
  if (!dev_id || !dev_id[0]) return;
  int found = -1;
  for (int i = 0; i < tuya_mp_hidden_count; i++) {
    if (!strcmp(tuya_mp_hidden[i], dev_id)) {
      found = i;
      break;
    }
  }
  if (found >= 0) {
    memmove(&tuya_mp_hidden[found], &tuya_mp_hidden[found + 1],
            (size_t)(tuya_mp_hidden_count - found - 1) * sizeof(tuya_mp_hidden[0]));
    tuya_mp_hidden_count--;
  } else if (tuya_mp_hidden_count < TUYA_MAX_DEVICES) {
    snprintf(tuya_mp_hidden[tuya_mp_hidden_count++], sizeof(tuya_mp_hidden[0]), "%.71s", dev_id);
  }
  FILE *f = fopen("tuya_miniplayer.tmp", "w");
  if (!f) return;
  for (int i = 0; i < tuya_mp_hidden_count; i++) {
    fprintf(f, "hide:%s\n", tuya_mp_hidden[i]);
  }
  if (fclose(f) == 0) {
    (void)rename("tuya_miniplayer.tmp", "tuya_miniplayer.cfg");
  } else {
    (void)unlink("tuya_miniplayer.tmp");
  }
}

static void tuya_read_status(void) {
  FILE *f = fopen("tuya_status.txt", "r");
  if (!f) return;
  char line[320];
  if (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    char *cols[4] = {0};
    int nc = 0;
    char *p = line;
    while (nc < 4) {
      cols[nc++] = p;
      char *tab = strchr(p, '\t');
      if (!tab) break;
      *tab = 0;
      p = tab + 1;
    }
    if (nc >= 1) tuya_linked = (cols[0][0] == '1');
    if (nc >= 2 && cols[1][0]) {
      snprintf(tuya_qr_user_code, sizeof(tuya_qr_user_code), "%.32s", cols[1]);
    }
    if (nc >= 3) {
      snprintf(tuya_linked_user, sizeof(tuya_linked_user), "%.47s",
               cols[2][0] ? cols[2] : (nc >= 2 ? cols[1] : ""));
    }
    if (nc >= 4) {
      snprintf(tuya_cloud_err, sizeof(tuya_cloud_err), "%.127s", cols[3]);
    } else {
      tuya_cloud_err[0] = 0;
    }
  }
  fclose(f);
}

static void tuya_read_cache(void) {
  tuya_read_status();
  FILE *f = fopen("tuya_cache.tsv", "r");
  if (!f) {
    tuya_count = 0;
    return;
  }
  tuya_count = 0;
  char line[1024];
  while (tuya_count < TUYA_MAX_DEVICES && fgets(line, sizeof(line), f)) {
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
    TuyaDeviceItem *d = &tuya_devices[tuya_count++];
    memset(d, 0, sizeof(*d));
    snprintf(d->id, sizeof(d->id), "%.71s", cols[0]);
    snprintf(d->name, sizeof(d->name), "%.95s", cols[1][0] ? cols[1] : cols[0]);
    snprintf(d->room, sizeof(d->room), "%.47s", cols[2][0] ? cols[2] : "Smart Life");
    snprintf(d->kind, sizeof(d->kind), "%.23s", cols[3][0] ? cols[3] : "plug");
    snprintf(d->ip, sizeof(d->ip), "%.31s", cols[4]);
    d->online = cols[5][0] == '1';
    d->power_on = cols[6][0] == '1';
    snprintf(d->power_code, sizeof(d->power_code), "%.31s", cols[7][0] ? cols[7] : "switch_1");
    d->brightness = (nc > 8 && cols[8][0]) ? atoi(cols[8]) : 700;
    d->temp_val = (nc > 9 && cols[9][0]) ? atoi(cols[9]) : 22;
    snprintf(d->source, sizeof(d->source), "%.23s", (nc > 10 && cols[10][0]) ? cols[10] : "smartlife");
  }
  fclose(f);
}

static bool tuya_read_qr_file(void) {
  FILE *f = fopen("tuya_qr.txt", "r");
  if (!f) return false;
  char line[256];
  if (!fgets(line, sizeof(line), f)) {
    fclose(f);
    return false;
  }
  line[strcspn(line, "\r\n")] = 0;
  char *t1 = strchr(line, '\t');
  if (!t1) {
    fclose(f);
    return false;
  }
  *t1 = 0;
  char *code_s = t1 + 1;
  char *t2 = strchr(code_s, '\t');
  if (t2) *t2 = 0;
  snprintf(tuya_qr_token, sizeof(tuya_qr_token), "%.127s", line);
  snprintf(tuya_qr_user_code, sizeof(tuya_qr_user_code), "%.32s", code_s);
  tuya_qr_dim = 0;
  while (tuya_qr_dim < TUYA_QR_MAX_DIM && fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!line[0]) continue;
    snprintf(tuya_qr_matrix[tuya_qr_dim], sizeof(tuya_qr_matrix[0]), "%.45s", line);
    tuya_qr_dim++;
  }
  fclose(f);
  return tuya_qr_dim >= 21 && tuya_qr_token[0] != 0;
}

static void *tuya_worker(void *arg) {
  (void)arg;
  TuyaJobArg j;
  pthread_mutex_lock(&tuya_mutex);
  j = tuya_pending_job;
  pthread_mutex_unlock(&tuya_mutex);

  int rc = -1;
  if (j.job == 0) {
    const char *argv[] = {"python3", "tuya_ctl.py", "--gamedir", ".", "scan", "--tsv", NULL};
    rc = tuya_run_helper(argv);
  } else if (j.job == 1) {
    const char *argv[] = {"python3", "tuya_ctl.py", "--gamedir", ".", "set",
                          "--id", j.dev_id, "--code", j.code, "--value", j.value,
                          "--type", j.vtype, NULL};
    rc = tuya_run_helper(argv);
  } else if (j.job == 2) {
    const char *argv[] = {"python3", "tuya_ctl.py", "--gamedir", ".", "qr-start",
                          "--user-code", j.code, NULL};
    rc = tuya_run_helper(argv);
  } else if (j.job == 3) {
    const char *argv[] = {"python3", "tuya_ctl.py", "--gamedir", ".", "qr-poll",
                          "--token", j.value, "--user-code", j.code, NULL};
    rc = tuya_run_helper(argv);
  } else if (j.job == 4) {
    const char *argv[] = {"python3", "tuya_ctl.py", "--gamedir", ".", "qr-logout", NULL};
    rc = tuya_run_helper(argv);
  }

  pthread_mutex_lock(&tuya_mutex);
  tuya_busy = false;
  tuya_done = true;
  tuya_ok = (rc == 0);
  tuya_last_job = j.job;
  if (j.job == 0) {
    snprintf(tuya_status_msg, sizeof(tuya_status_msg), "%s",
             tuya_ok ? "Smart Life (US) sincronizado" : "Falha ao sincronizar Smart Life (US)");
  } else if (j.job == 1) {
    snprintf(tuya_status_msg, sizeof(tuya_status_msg), "%s",
             tuya_ok ? "Comando enviado via Smart Life (US)" : "Conecte sua conta Smart Life via QR Code");
  } else if (j.job == 2) {
    snprintf(tuya_status_msg, sizeof(tuya_status_msg), "%s",
             tuya_ok ? "Escaneie o QR Code no app Smart Life" : "Codigo invalido ou sem internet");
  } else if (j.job == 3) {
    snprintf(tuya_status_msg, sizeof(tuya_status_msg), "%s",
             tuya_ok ? "Conta Smart Life (US) conectada!" : "Aguardando leitura no app Smart Life...");
  } else if (j.job == 4) {
    snprintf(tuya_status_msg, sizeof(tuya_status_msg), "%s", "Conta Smart Life desconectada");
  }
  pthread_mutex_unlock(&tuya_mutex);
  return NULL;
}

static void tuya_start_job(int job, const char *dev_id, const char *code, const char *val, const char *vtype) {
  pthread_mutex_lock(&tuya_mutex);
  if (tuya_busy) {
    pthread_mutex_unlock(&tuya_mutex);
    return;
  }
  tuya_busy = true;
  tuya_done = false;
  tuya_pending_job.job = job;
  snprintf(tuya_pending_job.dev_id, sizeof(tuya_pending_job.dev_id), "%.71s", dev_id ? dev_id : "");
  snprintf(tuya_pending_job.code, sizeof(tuya_pending_job.code), "%.47s", code ? code : "");
  snprintf(tuya_pending_job.value, sizeof(tuya_pending_job.value), "%.127s", val ? val : "");
  snprintf(tuya_pending_job.vtype, sizeof(tuya_pending_job.vtype), "%.11s", vtype ? vtype : "bool");
  pthread_mutex_unlock(&tuya_mutex);

  pthread_t t;
  if (!pthread_create(&t, NULL, tuya_worker, NULL)) {
    pthread_detach(t);
  } else {
    pthread_mutex_lock(&tuya_mutex);
    tuya_busy = false;
    tuya_done = true;
    tuya_ok = false;
    pthread_mutex_unlock(&tuya_mutex);
  }
}

static int tuya_visible_indices(int *out, int cap) {
  static const char *const kmap[] = {"", "light", "plug", "climate", "sensor"};
  int n = 0;
  for (int i = 0; i < tuya_count && n < cap; i++) {
    if (tuya_filter == 0 || !strcmp(tuya_devices[i].kind, kmap[tuya_filter % 5])) {
      out[n++] = i;
    }
  }
  return n;
}

static void tuya_open(void) {
  tuya_config_open = false;
  tuya_qr_open = false;
  tuya_kbd_open = false;
  tuya_qr_dim = 0;
  tuya_config_row = 0;
  tuya_filter = 0;
  tuya_load_saved_user_code();
  tuya_mp_hidden_load();
  tuya_read_cache();
  tuya_start_job(0, "", "", "", "bool");
  mode = 20;
}

static void tuya_open_kbd(void) {
  tuya_config_open = false;
  tuya_qr_open = false;
  tuya_kbd_open = true;
  tuya_kbd_row = 0;
  tuya_kbd_col = 0;
  tuya_load_saved_user_code();
}

static void tuya_start_qr_with_code(void) {
  size_t len = strlen(tuya_qr_user_code);
  if (len < 4) {
    notify("Digite o Codigo do Usuario (min. 4 caracteres)");
    return;
  }
  tuya_kbd_open = false;
  tuya_config_open = false;
  tuya_qr_open = true;
  tuya_qr_dim = 0;
  tuya_qr_token[0] = 0;
  tuya_qr_next_poll_ms = SDL_GetTicks() + 2500u;
  tuya_start_job(2, "", tuya_qr_user_code, "", "str");
}

static int tuya_kbd_row_len(int r) {
  if (r < 0 || r > 4) return 0;
  if (r == 4) return 4; /* 0=Shift, 1=Apagar, 2=Limpar, 3=Gerar QR */
  return (int)strlen(tuya_kbd_rows_lower[r]);
}

static void tuya_kbd_key(SDL_Keycode k) {
  if (k == SDLK_BACKSPACE) {
    tuya_kbd_open = false;
    return;
  }
  if (k == SDLK_q || k == SDLK_e) {
    tuya_kbd_upper = !tuya_kbd_upper;
    return;
  }
  if (k == SDLK_SPACE) {
    size_t len = strlen(tuya_qr_user_code);
    if (len > 0) tuya_qr_user_code[len - 1] = 0;
    return;
  }
  if (k == SDLK_TAB) {
    tuya_start_qr_with_code();
    return;
  }
  if (k == SDLK_UP) {
    tuya_kbd_row = (tuya_kbd_row + 4) % 5;
    int rl = tuya_kbd_row_len(tuya_kbd_row);
    if (tuya_kbd_col >= rl) tuya_kbd_col = rl - 1;
    return;
  }
  if (k == SDLK_DOWN) {
    tuya_kbd_row = (tuya_kbd_row + 1) % 5;
    int rl = tuya_kbd_row_len(tuya_kbd_row);
    if (tuya_kbd_col >= rl) tuya_kbd_col = rl - 1;
    return;
  }
  if (k == SDLK_LEFT) {
    int rl = tuya_kbd_row_len(tuya_kbd_row);
    if (rl > 0) tuya_kbd_col = (tuya_kbd_col + rl - 1) % rl;
    return;
  }
  if (k == SDLK_RIGHT) {
    int rl = tuya_kbd_row_len(tuya_kbd_row);
    if (rl > 0) tuya_kbd_col = (tuya_kbd_col + 1) % rl;
    return;
  }
  if (k == SDLK_RETURN) {
    if (tuya_kbd_row < 4) {
      const char *row_s = tuya_kbd_upper ? tuya_kbd_rows_upper[tuya_kbd_row]
                                         : tuya_kbd_rows_lower[tuya_kbd_row];
      int rl = (int)strlen(row_s);
      size_t cur_len = strlen(tuya_qr_user_code);
      if (tuya_kbd_col >= 0 && tuya_kbd_col < rl && cur_len < 32) {
        tuya_qr_user_code[cur_len] = row_s[tuya_kbd_col];
        tuya_qr_user_code[cur_len + 1] = 0;
      }
    } else {
      if (tuya_kbd_col == 0) {
        tuya_kbd_upper = !tuya_kbd_upper;
      } else if (tuya_kbd_col == 1) {
        size_t len = strlen(tuya_qr_user_code);
        if (len > 0) tuya_qr_user_code[len - 1] = 0;
      } else if (tuya_kbd_col == 2) {
        tuya_qr_user_code[0] = 0;
      } else if (tuya_kbd_col == 3) {
        tuya_start_qr_with_code();
      }
    }
  }
}

static void tuya_key(SDL_Keycode k) {
  if (tuya_kbd_open) {
    tuya_kbd_key(k);
    return;
  }
  if (tuya_qr_open) {
    if (k == SDLK_BACKSPACE) {
      tuya_qr_open = false;
      return;
    }
    if (k == SDLK_SPACE) {
      tuya_open_kbd();
      return;
    }
    if (k == SDLK_m || k == SDLK_RETURN) {
      tuya_start_qr_with_code();
      return;
    }
    return;
  }

  int vis[TUYA_MAX_DEVICES];
  int n = tuya_visible_indices(vis, TUYA_MAX_DEVICES);

  if (tuya_config_open && n > 0) {
    if (tuya_selected >= n) tuya_selected = n - 1;
    TuyaDeviceItem *d = &tuya_devices[vis[tuya_selected]];
    if (k == SDLK_BACKSPACE) {
      tuya_config_open = false;
      return;
    }
    if (k == SDLK_UP) tuya_config_row = (tuya_config_row + 4) % 5;
    else if (k == SDLK_DOWN) tuya_config_row = (tuya_config_row + 1) % 5;
    else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
      int dir = (k == SDLK_RIGHT) ? 1 : -1;
      if (tuya_config_row == 0) {
        d->power_on = !d->power_on;
        tuya_start_job(1, d->id, d->power_code, d->power_on ? "true" : "false", "bool");
      } else if (tuya_config_row == 1) {
        if (!strcmp(d->kind, "climate")) {
          d->temp_val += dir;
          if (d->temp_val < 16) d->temp_val = 16;
          if (d->temp_val > 30) d->temp_val = 30;
          char vbuf[16];
          snprintf(vbuf, sizeof(vbuf), "%d", d->temp_val);
          tuya_start_job(1, d->id, "temp_set", vbuf, "int");
        } else {
          d->brightness += dir * 100;
          if (d->brightness < 100) d->brightness = 100;
          if (d->brightness > 1000) d->brightness = 1000;
          char vbuf[16];
          snprintf(vbuf, sizeof(vbuf), "%d", d->brightness);
          tuya_start_job(1, d->id, "bright_value_v2", vbuf, "int");
        }
      } else if (tuya_config_row == 2) {
        d->temp_val += dir * 100;
        if (d->temp_val < 0) d->temp_val = 0;
        if (d->temp_val > 1000) d->temp_val = 1000;
        char vbuf[16];
        snprintf(vbuf, sizeof(vbuf), "%d", d->temp_val);
        tuya_start_job(1, d->id, "temp_value_v2", vbuf, "int");
      } else if (tuya_config_row == 3) {
        static const int cd_vals[5] = {0, 900, 1800, 3600, 7200};
        tuya_countdown_idx = (tuya_countdown_idx + 5 + dir) % 5;
        char vbuf[16];
        snprintf(vbuf, sizeof(vbuf), "%d", cd_vals[tuya_countdown_idx]);
        tuya_start_job(1, d->id, "countdown_1", vbuf, "int");
      } else if (tuya_config_row == 4) {
        tuya_mp_toggle_hidden(d->id);
        notify(tuya_mp_is_hidden(d->id) ? "Oculto no Mini-Player" : "Visivel no Mini-Player");
      }
    } else if (k == SDLK_RETURN) {
      if (tuya_config_row == 0) {
        d->power_on = !d->power_on;
        tuya_start_job(1, d->id, d->power_code, d->power_on ? "true" : "false", "bool");
      } else if (tuya_config_row == 4) {
        tuya_mp_toggle_hidden(d->id);
        notify(tuya_mp_is_hidden(d->id) ? "Oculto no Mini-Player" : "Visivel no Mini-Player");
      }
    }
    return;
  }

  if (k == SDLK_BACKSPACE) {
    mode = 3;
    return;
  }
  if (k == SDLK_l || k == SDLK_PAGEUP) {
    tuya_open_kbd();
    return;
  }
  if (k == SDLK_PAGEDOWN && tuya_linked) {
    tuya_start_job(4, "", "", "", "str");
    return;
  }
  if (k == SDLK_m) {
    tuya_start_job(0, "", "", "", "bool");
  } else if (k == SDLK_LEFT || k == SDLK_q) {
    tuya_filter = (tuya_filter + 4) % 5;
    tuya_selected = tuya_offset = 0;
  } else if (k == SDLK_RIGHT || k == SDLK_e) {
    tuya_filter = (tuya_filter + 1) % 5;
    tuya_selected = tuya_offset = 0;
  } else if (k == SDLK_UP && n > 0) {
    tuya_selected = (tuya_selected + n - 1) % n;
  } else if (k == SDLK_DOWN && n > 0) {
    tuya_selected = (tuya_selected + 1) % n;
  } else if (k == SDLK_RETURN && n > 0) {
    if (tuya_selected >= n) tuya_selected = n - 1;
    TuyaDeviceItem *d = &tuya_devices[vis[tuya_selected]];
    d->power_on = !d->power_on;
    tuya_start_job(1, d->id, d->power_code, d->power_on ? "true" : "false", "bool");
    notify(d->power_on ? "Ligando dispositivo..." : "Desligando dispositivo...");
  } else if (k == SDLK_SPACE) {
    if (n > 0) {
      tuya_config_open = true;
      tuya_config_row = 0;
    } else {
      tuya_open_kbd();
    }
  }
}

static void draw_tuya_kbd(void) {
  panel_card(18, 42, 604, 396, 16);
  label("Entrar no Smart Life (QR Code · Regiao US)", 34, 52, 18, textc, 570);
  label("Smart Life -> Eu -> Configuracoes -> Conta e Seguranca -> Codigo do Usuario",
        34, 78, 11, muted, 570);

  /* Input box */
  card(34, 102, 572, 42, 10, true, bg);
  char disp[64];
  snprintf(disp, sizeof(disp), "%s_", tuya_qr_user_code);
  label(tuya_qr_user_code[0] ? disp : "Digite seu Codigo do Usuario...", 48, 113, 17,
        tuya_qr_user_code[0] ? accent : muted, 540);

  /* 4 character rows */
  for (int r = 0; r < 4; r++) {
    const char *row_s = tuya_kbd_upper ? tuya_kbd_rows_upper[r] : tuya_kbd_rows_lower[r];
    int rl = (int)strlen(row_s);
    int kw = 52;
    int gap = 5;
    int total_w = rl * kw + (rl - 1) * gap;
    int sx = 320 - total_w / 2;
    int ky = 158 + r * 50;
    for (int c = 0; c < rl; c++) {
      bool foc = (tuya_kbd_row == r && tuya_kbd_col == c);
      int kx = sx + c * (kw + gap);
      card(kx, ky, kw, 42, 9, foc, foc ? accent : panel);
      char chs[2] = {row_s[c], 0};
      centered(chs, kx, ky + 11, kw, 17, foc ? bg : textc);
    }
  }

  /* Action row (row 4) */
  static const char *const act_lbls[4] = {"ABC/abc", "Apagar", "Limpar", "Gerar QR Code"};
  static const int act_w[4] = {112, 112, 112, 200};
  int ax = 34;
  int ay = 366;
  for (int c = 0; c < 4; c++) {
    bool foc = (tuya_kbd_row == 4 && tuya_kbd_col == c);
    SDL_Color fill = (c == 3 && !foc) ? elevated : (foc ? accent : panel);
    card(ax, ay, act_w[c], 44, 10, foc, fill);
    centered(c == 0 ? (tuya_kbd_upper ? "MAIUSC" : "minusc") : act_lbls[c],
             ax + 2, ay + 13, act_w[c] - 4, 14, foc ? bg : (c == 3 ? accent : textc));
    ax += act_w[c] + 12;
  }

  const FooterHint hints[] = {{"DIR", "Mover"}, {"B", "Inserir"}, {"X", "Apagar"}, {"L1", "Maiúsc."}, {"START", "Gerar QR"}, {"A", "Voltar"}};
  footer_hints(hints, 6);
}

static void draw_tuya(void) {
  pthread_mutex_lock(&tuya_mutex);
  bool busy = tuya_busy;
  bool done = tuya_done;
  bool ok = tuya_ok;
  int last_job = tuya_last_job;
  char st_msg[128];
  snprintf(st_msg, sizeof(st_msg), "%s", tuya_status_msg);
  if (done) tuya_done = false;
  pthread_mutex_unlock(&tuya_mutex);

  if (done) {
    if (last_job == 0) {
      tuya_read_cache();
    } else if (last_job == 2 && ok) {
      tuya_read_qr_file();
      tuya_qr_next_poll_ms = SDL_GetTicks() + 2500u;
    } else if (last_job == 3 && ok) {
      tuya_qr_open = false;
      tuya_qr_dim = 0;
      tuya_linked = true;
      notify("Smart Life (US) conectado!");
      tuya_start_job(0, "", "", "", "bool");
    } else if (last_job == 4) {
      tuya_linked = false;
      tuya_count = 0;
      tuya_cloud_err[0] = 0;
      notify("Conta Smart Life desconectada");
    }
  }

  /* Auto-poll QR login confirmation every 2.8 seconds while QR screen is active */
  if (tuya_qr_open && !busy && tuya_qr_dim >= 21 && tuya_qr_token[0]) {
    uint32_t now = SDL_GetTicks();
    if ((int32_t)(now - tuya_qr_next_poll_ms) >= 0) {
      tuya_qr_next_poll_ms = now + 2800u;
      tuya_start_job(3, "", tuya_qr_user_code, tuya_qr_token, "str");
    }
  }

  backdrop();
  draw_header(tr("CASA SMART"));

  if (tuya_kbd_open) {
    draw_tuya_kbd();
    return;
  }

  if (tuya_qr_open) {
    panel_card(20, 44, 600, 382, 16);
    label("Conectar Smart Life (QR Code · US)", 38, 56, 20, textc, 560);
    if (tuya_qr_dim >= 21) {
      int cell = 216 / tuya_qr_dim;
      if (cell < 4) cell = 4;
      int qr_px = cell * tuya_qr_dim;
      int pad = 12;
      int qx = 46;
      int qy = 104;
      SDL_Color white = {255, 255, 255, 255};
      SDL_Color black = {12, 14, 20, 255};
      rounded(qx - pad, qy - pad, qr_px + pad * 2, qr_px + pad * 2, 10, white);
      for (int r = 0; r < tuya_qr_dim; r++) {
        for (int c = 0; c < tuya_qr_dim && tuya_qr_matrix[r][c]; c++) {
          if (tuya_qr_matrix[r][c] == '#') {
            rect(qx + c * cell, qy + r * cell, cell, cell, black);
          }
        }
      }
      int tx = qx + qr_px + pad + 20;
      int tw = 600 - (tx - 20) - 18;
      char cbuf[80];
      snprintf(cbuf, sizeof(cbuf), "Codigo: %s (US)", tuya_qr_user_code);
      label(cbuf, tx, 114, 15, accent, tw);
      wrapped("1. Abra o app Smart Life no celular.", tx, 146, tw, 13, 18, 2, textc);
      wrapped("2. Toque no botao '+' no topo e escolha 'Escanear'.", tx, 186, tw, 13, 18, 3, textc);
      wrapped("3. Aponte a camera para este QR Code e confirme.", tx, 236, tw, 13, 18, 3, textc);
      label(st_msg[0] ? st_msg : "Aguardando leitura no app...", tx, 304, 12, accent, tw);
    } else {
      centered(busy ? "Gerando QR Code oficial no servidor Smart Life (US)..."
                    : "Nao foi possivel gerar o QR Code",
               36, 174, 568, 17, busy ? accent : textc);
      if (!busy) {
        rounded(146, 216, 170, 30, 8, accent);
        centered("X  Editar código", 146, 224, 170, 12, accent_fg);
        rounded(328, 216, 166, 30, 8, elevated);
        rounded_outline(328, 216, 166, 30, 8, hairline());
        centered(ab_hint("B  Tentar novamente"), 328, 224, 166, 12, textc);
      }
      if (st_msg[0]) centered(st_msg, 36, 264, 568, 12, accent);
    }
    const FooterHint hints[] = {{"B", "Novo QR"}, {"Y", "Atualizar"}, {"X", "Trocar código"}, {"A", "Voltar"}};
    footer_hints(hints, 4);
    return;
  }

  int vis[TUYA_MAX_DEVICES];
  int n = tuya_visible_indices(vis, TUYA_MAX_DEVICES);

  if (tuya_config_open && n > 0) {
    if (tuya_selected >= n) tuya_selected = n - 1;
    TuyaDeviceItem *d = &tuya_devices[vis[tuya_selected]];
    panel_card(16, 44, 608, 72, 14);
    label(d->name, 30, 54, 19, textc, 420);
    char meta[128];
    snprintf(meta, sizeof(meta), "%s  •  Smart Life (US)", d->room);
    label(meta, 30, 84, 12, muted, 460);
    pill(500, 62, 108, 28, d->power_on);
    centered(d->power_on ? "LIGADO" : "DESLIGADO", 502, 69, 104, 12, d->power_on ? bg : muted);

    static const char *const cd_lbls[5] = {"Off", "15 min", "30 min", "1 hora", "2 horas"};
    const char *rlabels[5] = {
        "Energia (Ligar / Desligar)",
        !strcmp(d->kind, "climate") ? "Temperatura Alvo (16-30°C)" : "Brilho (10% - 100%)",
        "Temperatura de Cor (Quente / Frio)",
        "Timer de Desligamento",
        "Exibir no Mini-Player",
    };
    char rvals[5][48];
    snprintf(rvals[0], sizeof(rvals[0]), "%s", d->power_on ? "Ligado" : "Desligado");
    if (!strcmp(d->kind, "climate"))
      snprintf(rvals[1], sizeof(rvals[1]), "%d°C", d->temp_val > 0 ? d->temp_val : 22);
    else
      snprintf(rvals[1], sizeof(rvals[1]), "%d%%", d->brightness / 10);
    snprintf(rvals[2], sizeof(rvals[2]), "%d%%", d->temp_val / 10);
    snprintf(rvals[3], sizeof(rvals[3]), "%s", cd_lbls[tuya_countdown_idx % 5]);
    snprintf(rvals[4], sizeof(rvals[4]), "%s", tuya_mp_is_hidden(d->id) ? "Nao (Oculto)" : "Sim (Ativo)");

    for (int i = 0; i < 5; i++) {
      int ry = 128 + i * 58;
      bool foc = (i == tuya_config_row);
      card(16, ry, 608, 50, 11, foc, panel);
      label(rlabels[i], 30, ry + 15, 14, textc, 380);
      label(rvals[i], 430, ry + 15, 14, foc ? accent : muted, 180);
    }

    if (st_msg[0]) label(st_msg, 18, 428, 11, accent, 580);
    const FooterHint hints[] = {{"DIR", "Ajustar"}, {"B", "Alternar"}, {"A", "Voltar"}};
    footer_hints(hints, 3);
    return;
  }

  label("Smart Life (US)", 18, 40, 21, textc, 210);
  const char *fnames[] = {"Todos", "Luzes", "Tomadas", "Clima", "Sensores"};
  for (int i = 0; i < 5; i++) {
    int x = 236 + i * 78;
    pill(x, 42, 74, 24, i == tuya_filter);
    centered(fnames[i], x + 2, 48, 70, 11, i == tuya_filter ? bg : muted);
  }

  if (!n) {
    panel_card(24, 108, 592, 248, 16);
    centered(busy ? "Sincronizando dispositivos Smart Life (Regiao US)..."
                  : (tuya_linked ? "Conta Smart Life (US) conectada — nenhum aparelho encontrado"
                                 : "Conecte sua conta Smart Life por QR Code (Regiao US)"),
             36, 160, 568, 16, busy ? accent : textc);
    centered("Digite seu Código do Usuário e gere o QR Code:",
             36, 200, 568, 12, muted);
    if (tuya_cloud_err[0]) {
      centered(tuya_cloud_err, 36, 228, 568, 11, accent);
    }
    rounded(104, 266, 204, 32, 8, accent);
    centered("X / L2  Entrar com QR", 104, 274, 204, 12, accent_fg);
    rounded(320, 266, 114, 32, 8, elevated);
    rounded_outline(320, 266, 114, 32, 8, hairline());
    centered("Y  Atualizar", 320, 274, 114, 12, textc);
    rounded(446, 266, 90, 32, 8, elevated);
    rounded_outline(446, 266, 90, 32, 8, hairline());
    centered(ab_hint("A  Voltar"), 446, 274, 90, 12, textc);
  } else {
    if (tuya_selected >= n) tuya_selected = n - 1;
    if (tuya_selected < tuya_offset) tuya_offset = tuya_selected;
    if (tuya_selected >= tuya_offset + 5) tuya_offset = tuya_selected - 4;
    for (int row = 0; row < 5 && tuya_offset + row < n; row++) {
      int actual = tuya_offset + row;
      int y = 78 + row * 74;
      TuyaDeviceItem *d = &tuya_devices[vis[actual]];
      bool focus = actual == tuya_selected;
      card(16, y, 608, 66, 13, focus, panel);
      label(d->name, 30, y + 11, 16, textc, 360);
      char sub[128];
      snprintf(sub, sizeof(sub), "%s  •  %s  •  %s",
               d->room, d->kind, d->online ? "Online (US)" : "Offline");
      label(sub, 30, y + 38, 11, muted, 420);
      pill(504, y + 18, 104, 28, d->power_on);
      centered(d->power_on ? "LIGADO" : "DESLIGADO", 506, y + 25, 100, 11, d->power_on ? bg : muted);
    }
  }

  if (busy) label("Sincronizando Smart Life (US)...", 18, 430, 11, accent, 420);
  else if (tuya_cloud_err[0]) label(tuya_cloud_err, 18, 430, 11, accent, 580);
  else if (st_msg[0]) label(st_msg, 18, 430, 11, accent, 580);
  const FooterHint hints[] = {{"B", "Ligar/Desl."}, {"X", "Config/QR"}, {"L2", "QR"}, {"Y", "Atualizar"}, {"R2", "Sair"}};
  footer_hints(hints, 5);
}

#endif /* KPLAYER_TUYA_H */
