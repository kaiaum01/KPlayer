/* Casa Smart (Tuya Smart IoT) — LAN UDP 6666/6667 + Tuya Cloud control for R36S (mode 20). */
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
static int tuya_config_row = 0; /* 0=Power, 1=Brilho/Temp, 2=Cor/Modo, 3=Timer */
static int tuya_countdown_idx = 0;

static pthread_mutex_t tuya_mutex = PTHREAD_MUTEX_INITIALIZER;
static bool tuya_busy = false;
static bool tuya_done = false;
static bool tuya_ok = false;
static char tuya_status_msg[128] = "";

typedef struct {
  int job; /* 0 = scan, 1 = set dp */
  char dev_id[72];
  char code[48];
  char value[64];
  char vtype[12];
} TuyaJobArg;

static TuyaJobArg tuya_pending_job;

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

static void tuya_read_cache(void) {
  FILE *f = fopen("tuya_cache.tsv", "r");
  if (!f) return;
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
    snprintf(d->room, sizeof(d->room), "%.47s", cols[2][0] ? cols[2] : "Casa");
    snprintf(d->kind, sizeof(d->kind), "%.23s", cols[3][0] ? cols[3] : "plug");
    snprintf(d->ip, sizeof(d->ip), "%.31s", cols[4]);
    d->online = cols[5][0] == '1';
    d->power_on = cols[6][0] == '1';
    snprintf(d->power_code, sizeof(d->power_code), "%.31s", cols[7][0] ? cols[7] : "switch_1");
    d->brightness = (nc > 8 && cols[8][0]) ? atoi(cols[8]) : 700;
    d->temp_val = (nc > 9 && cols[9][0]) ? atoi(cols[9]) : 22;
    snprintf(d->source, sizeof(d->source), "%.23s", (nc > 10 && cols[10][0]) ? cols[10] : "lan");
  }
  fclose(f);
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
  } else {
    const char *argv[] = {"python3", "tuya_ctl.py", "--gamedir", ".", "set",
                          "--id", j.dev_id, "--code", j.code, "--value", j.value,
                          "--type", j.vtype, NULL};
    rc = tuya_run_helper(argv);
  }

  pthread_mutex_lock(&tuya_mutex);
  tuya_busy = false;
  tuya_done = true;
  tuya_ok = (rc == 0);
  if (j.job == 0) {
    snprintf(tuya_status_msg, sizeof(tuya_status_msg), "%s",
             tuya_ok ? "Escaneamento Tuya concluído" : "Falha ao escanear dispositivos Tuya");
  } else {
    snprintf(tuya_status_msg, sizeof(tuya_status_msg), "%s",
             tuya_ok ? "Comando enviado ao dispositivo" : "Configure tuya.cfg ou local_key LAN");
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
  snprintf(tuya_pending_job.value, sizeof(tuya_pending_job.value), "%.63s", val ? val : "");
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
  tuya_config_row = 0;
  tuya_filter = 0;
  tuya_read_cache();
  tuya_start_job(0, "", "", "", "bool");
  mode = 20;
}

static void tuya_key(SDL_Keycode k) {
  int vis[TUYA_MAX_DEVICES];
  int n = tuya_visible_indices(vis, TUYA_MAX_DEVICES);

  if (tuya_config_open && n > 0) {
    if (tuya_selected >= n) tuya_selected = n - 1;
    TuyaDeviceItem *d = &tuya_devices[vis[tuya_selected]];
    if (k == SDLK_BACKSPACE) {
      tuya_config_open = false;
      return;
    }
    if (k == SDLK_UP) tuya_config_row = (tuya_config_row + 3) % 4;
    else if (k == SDLK_DOWN) tuya_config_row = (tuya_config_row + 1) % 4;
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
      }
    } else if (k == SDLK_RETURN) {
      if (tuya_config_row == 0) {
        d->power_on = !d->power_on;
        tuya_start_job(1, d->id, d->power_code, d->power_on ? "true" : "false", "bool");
      }
    }
    return;
  }

  if (k == SDLK_BACKSPACE) {
    mode = 3;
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
  } else if (k == SDLK_SPACE && n > 0) {
    tuya_config_open = true;
    tuya_config_row = 0;
  }
}

static void draw_tuya(void) {
  pthread_mutex_lock(&tuya_mutex);
  bool busy = tuya_busy;
  bool done = tuya_done;
  char st_msg[128];
  snprintf(st_msg, sizeof(st_msg), "%s", tuya_status_msg);
  if (done) tuya_done = false;
  pthread_mutex_unlock(&tuya_mutex);

  if (done) tuya_read_cache();

  backdrop();
  draw_header(tr("CASA SMART"));

  int vis[TUYA_MAX_DEVICES];
  int n = tuya_visible_indices(vis, TUYA_MAX_DEVICES);

  if (tuya_config_open && n > 0) {
    if (tuya_selected >= n) tuya_selected = n - 1;
    TuyaDeviceItem *d = &tuya_devices[vis[tuya_selected]];
    panel_card(16, 44, 608, 72, 14);
    label(d->name, 30, 54, 19, textc, 420);
    char meta[128];
    snprintf(meta, sizeof(meta), "%s  •  %s  •  %s", d->room, d->ip[0] ? d->ip : "Tuya Cloud", d->source);
    label(meta, 30, 84, 12, muted, 460);
    pill(500, 62, 108, 28, d->power_on);
    centered(d->power_on ? "LIGADO" : "DESLIGADO", 502, 69, 104, 12, d->power_on ? bg : muted);

    static const char *const cd_lbls[5] = {"Off", "15 min", "30 min", "1 hora", "2 horas"};
    const char *rlabels[4] = {
        "Energia (Ligar / Desligar)",
        !strcmp(d->kind, "climate") ? "Temperatura Alvo (16-30°C)" : "Brilho (10% - 100%)",
        "Temperatura de Cor (Quente / Frio)",
        "Timer de Desligamento",
    };
    char rvals[4][48];
    snprintf(rvals[0], sizeof(rvals[0]), "%s", d->power_on ? "Ligado" : "Desligado");
    if (!strcmp(d->kind, "climate"))
      snprintf(rvals[1], sizeof(rvals[1]), "%d°C", d->temp_val > 0 ? d->temp_val : 22);
    else
      snprintf(rvals[1], sizeof(rvals[1]), "%d%%", d->brightness / 10);
    snprintf(rvals[2], sizeof(rvals[2]), "%d%%", d->temp_val / 10);
    snprintf(rvals[3], sizeof(rvals[3]), "%s", cd_lbls[tuya_countdown_idx % 5]);

    for (int i = 0; i < 4; i++) {
      int ry = 132 + i * 68;
      bool foc = (i == tuya_config_row);
      card(16, ry, 608, 58, 12, foc, panel);
      label(rlabels[i], 30, ry + 19, 15, textc, 380);
      label(rvals[i], 430, ry + 19, 15, foc ? accent : muted, 180);
    }

    if (st_msg[0]) label(st_msg, 18, 434, 11, accent, 580);
    label("Esq/Dir: Ajustar  •  B: Alternar  •  A: Voltar", 18, 456, 11, muted, 580);
    footer_hints(NULL, 0);
    return;
  }

  label("Casa Smart (Tuya)", 18, 40, 21, textc, 220);
  const char *fnames[] = {"Todos", "Luzes", "Tomadas", "Clima", "Sensores"};
  for (int i = 0; i < 5; i++) {
    int x = 236 + i * 78;
    pill(x, 42, 74, 24, i == tuya_filter);
    centered(fnames[i], x + 2, 48, 70, 11, i == tuya_filter ? bg : muted);
  }

  if (!n) {
    panel_card(24, 112, 592, 240, 16);
    centered(busy ? "Escaneando rede Wi-Fi (UDP 6666/6667) e Tuya Cloud..."
                  : "Nenhum dispositivo Tuya encontrado",
             36, 168, 568, 17, busy ? accent : textc);
    centered("Configure ports/kplayer/tuya.cfg para Tuya Cloud ou conecte no mesmo Wi-Fi.",
             36, 208, 568, 12, muted);
    centered("Y: Escanear agora   •   Esq/Dir: Filtro   •   A: Voltar",
             36, 250, 568, 12, accent);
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
      snprintf(sub, sizeof(sub), "%s  •  %s  •  %s", d->room, d->kind, d->ip[0] ? d->ip : d->source);
      label(sub, 30, y + 38, 11, muted, 420);
      pill(504, y + 18, 104, 28, d->power_on);
      centered(d->power_on ? "LIGADO" : "DESLIGADO", 506, y + 25, 100, 11, d->power_on ? bg : muted);
    }
  }

  if (busy) label("Escaneando dispositivos Tuya...", 18, 434, 11, accent, 420);
  else if (st_msg[0]) label(st_msg, 18, 434, 11, accent, 580);
  label("B: Ligar/Desligar  •  X: Configurar  •  Y: Escanear  •  A: Voltar", 18, 456, 11, muted, 600);
  footer_hints(NULL, 0);
}

#endif /* KPLAYER_TUYA_H */
