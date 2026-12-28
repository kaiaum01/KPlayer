/* R36S Ports Uninstaller (reads ports/ + gamelist.xml, verifies .sh/folder/image, removes safely). */
#ifndef KPLAYER_PORTS_UNINSTALLER_H
#define KPLAYER_PORTS_UNINSTALLER_H

#define PORTS_MODE 23
#define PORTS_MAX 128
#define PORTS_VISIBLE 4
#define PORTS_LIST_TSV ".ports-list.tsv"
#define PORTS_RESULT_JSON ".ports-result.json"

typedef struct {
  char id[128];
  char name[128];
  char desc[256];
  char sh_name[128];
  char folder_name[128];
  char image_path[280];
  char status[28];
  char issues[192];
  bool sh_ok, folder_ok, image_ok, in_gamelist, is_protected;
  long long size_bytes;
  int files_count;
  SDL_Texture *thumb;
  SDL_Rect thumb_src;
  bool thumb_tried;
} PortRow;

static PortRow ports_rows[PORTS_MAX];
static int ports_count, ports_sel, ports_offset, ports_return_mode = 3;
static char ports_dir_label[256];
static bool ports_gamelist_found;
static long long ports_total_bytes;
static bool ports_filter_issues;
static bool ports_confirm_open;
static int ports_confirm_btn; /* 0 = cancel, 1 = confirm */
static int ports_confirm_idx = -1;
static pid_t ports_job_pid;
static int ports_job_kind; /* 0 = idle, 1 = list, 2 = uninstall */
static char ports_confirm_name[128];
static char ports_confirm_sh[128];
static char ports_confirm_folder[128];
static long long ports_confirm_bytes;
static int ports_confirm_files;
static bool ports_confirm_gl;

static void ports_free_thumbs(void) {
  for (int i = 0; i < PORTS_MAX; i++) {
    if (ports_rows[i].thumb) {
      SDL_DestroyTexture(ports_rows[i].thumb);
      ports_rows[i].thumb = NULL;
    }
    ports_rows[i].thumb_tried = false;
  }
}

static void ports_cancel_job(void) {
  if (ports_job_pid > 0) {
    kill(-ports_job_pid, SIGTERM);
    for (int i = 0; i < 12; i++) {
      int st = 0;
      pid_t r = waitpid(ports_job_pid, &st, WNOHANG);
      if (r > 0 || (r < 0 && errno != EINTR)) { ports_job_pid = 0; break; }
      SDL_Delay(10);
    }
    if (ports_job_pid > 0) {
      kill(-ports_job_pid, SIGKILL);
      while (waitpid(ports_job_pid, NULL, 0) < 0 && errno == EINTR) {}
      ports_job_pid = 0;
    }
  }
  ports_job_kind = 0;
}

static void ports_shutdown(void) {
  ports_cancel_job();
  ports_free_thumbs();
  unlink(PORTS_LIST_TSV);
  unlink(PORTS_RESULT_JSON);
}

static bool ports_spawn(char **args, int kind) {
  ports_cancel_job();
  posix_spawnattr_t attr;
  if (posix_spawnattr_init(&attr)) return false;
  int err = posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) ||
            posix_spawnattr_setpgroup(&attr, 0) ||
            posix_spawnp(&ports_job_pid, "python3", NULL, &attr, args, environ);
  posix_spawnattr_destroy(&attr);
  if (err) {
    ports_job_pid = 0;
    ports_job_kind = 0;
    notify("Falha ao iniciar o gerenciador de ports");
    return false;
  }
  ports_job_kind = kind;
  return true;
}

static void ports_format_bytes(long long bytes, char *out, size_t cap) {
  if (bytes <= 0) { snprintf(out, cap, "0 KB"); return; }
  if (bytes >= 1024LL * 1024LL * 1024LL)
    snprintf(out, cap, "%.1f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
  else if (bytes >= 1024LL * 1024LL)
    snprintf(out, cap, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
  else
    snprintf(out, cap, "%lld KB", (bytes + 1023LL) / 1024LL);
}

static char *ports_split_tab(char **cursor) {
  if (!cursor || !*cursor) return NULL;
  char *start = *cursor;
  char *sep = strchr(start, '\t');
  if (sep) { *sep = 0; *cursor = sep + 1; }
  else *cursor = NULL;
  return start;
}

static bool ports_matches_filter(const PortRow *r) {
  if (!ports_filter_issues) return true;
  return !r->is_protected && (!r->sh_ok || !r->folder_ok || !r->in_gamelist || !r->image_ok);
}

static int ports_visible_count(void) {
  int n = 0;
  for (int i = 0; i < ports_count; i++)
    if (ports_matches_filter(&ports_rows[i])) n++;
  return n;
}

static int ports_row_at_filtered(int filtered_idx) {
  int seen = 0;
  for (int i = 0; i < ports_count; i++) {
    if (!ports_matches_filter(&ports_rows[i])) continue;
    if (seen == filtered_idx) return i;
    seen++;
  }
  return -1;
}

static void ports_clamp_selection(void) {
  int total = ports_visible_count();
  if (total <= 0) { ports_sel = ports_offset = 0; return; }
  if (ports_sel >= total) ports_sel = total - 1;
  if (ports_sel < 0) ports_sel = 0;
  if (ports_sel < ports_offset) ports_offset = ports_sel;
  if (ports_sel >= ports_offset + PORTS_VISIBLE) ports_offset = ports_sel - PORTS_VISIBLE + 1;
  if (ports_offset < 0) ports_offset = 0;
}

static void ports_load_tsv(void) {
  ports_free_thumbs();
  ports_count = 0;
  ports_total_bytes = 0;
  ports_gamelist_found = false;
  ports_dir_label[0] = 0;
  FILE *f = fopen(PORTS_LIST_TSV, "r");
  if (!f) return;
  char line[2048];
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!strncmp(line, "#PORTS\t", 7)) {
      char *cur = line + 7;
      char *dir = ports_split_tab(&cur);
      char *gl = ports_split_tab(&cur);
      (void)ports_split_tab(&cur);
      char *tb = ports_split_tab(&cur);
      if (dir) snprintf(ports_dir_label, sizeof(ports_dir_label), "%.255s", dir);
      if (gl) ports_gamelist_found = atoi(gl) != 0;
      if (tb) ports_total_bytes = strtoll(tb, NULL, 10);
      continue;
    }
    if (ports_count >= PORTS_MAX || !line[0]) continue;
    char *cur = line;
    char *id = ports_split_tab(&cur);
    char *name = ports_split_tab(&cur);
    char *desc = ports_split_tab(&cur);
    char *sh_name = ports_split_tab(&cur);
    char *sh_ok = ports_split_tab(&cur);
    char *folder_name = ports_split_tab(&cur);
    char *folder_ok = ports_split_tab(&cur);
    char *img_path = ports_split_tab(&cur);
    char *img_ok = ports_split_tab(&cur);
    char *in_gl = ports_split_tab(&cur);
    char *prot = ports_split_tab(&cur);
    char *sz = ports_split_tab(&cur);
    char *fc = ports_split_tab(&cur);
    char *status = ports_split_tab(&cur);
    char *issues = ports_split_tab(&cur);
    if (!id || !id[0]) continue;
    PortRow *r = &ports_rows[ports_count++];
    memset(r, 0, sizeof(*r));
    snprintf(r->id, sizeof(r->id), "%.127s", id);
    snprintf(r->name, sizeof(r->name), "%.127s", name && name[0] ? name : id);
    snprintf(r->desc, sizeof(r->desc), "%.255s", desc ? desc : "");
    snprintf(r->sh_name, sizeof(r->sh_name), "%.127s", sh_name ? sh_name : "");
    r->sh_ok = sh_ok && atoi(sh_ok) != 0;
    snprintf(r->folder_name, sizeof(r->folder_name), "%.127s", folder_name ? folder_name : "");
    r->folder_ok = folder_ok && atoi(folder_ok) != 0;
    snprintf(r->image_path, sizeof(r->image_path), "%.279s", img_path ? img_path : "");
    r->image_ok = img_ok && atoi(img_ok) != 0;
    r->in_gamelist = in_gl && atoi(in_gl) != 0;
    r->is_protected = prot && atoi(prot) != 0;
    r->size_bytes = sz ? strtoll(sz, NULL, 10) : 0;
    r->files_count = fc ? atoi(fc) : 0;
    snprintf(r->status, sizeof(r->status), "%.27s", status ? status : "");
    snprintf(r->issues, sizeof(r->issues), "%.191s", issues ? issues : "");
  }
  fclose(f);
  ports_clamp_selection();
}

static void ports_refresh(void) {
  if (preview_mode) return;
  unlink(PORTS_LIST_TSV);
  char *args[] = {"python3", "ports_manager.py", "list", "--tsv", PORTS_LIST_TSV, NULL};
  ports_spawn(args, 1);
}

static void ports_open(int ret_mode) {
  ports_return_mode = ret_mode;
  ports_confirm_open = false;
  ports_confirm_idx = -1;
  ports_confirm_btn = 0;
  ports_filter_issues = false;
  ports_sel = ports_offset = 0;
  mode = PORTS_MODE;
  ports_refresh();
}

static void ports_ensure_thumb(PortRow *r) {
  if (!renderer || !r || r->thumb || r->thumb_tried || !r->image_ok || !r->image_path[0]) return;
  r->thumb_tried = true;
  int w = 0, h = 0, n = 0;
  if (!stbi_info(r->image_path, &w, &h, &n) || w < 1 || h < 1 || w > 1024 || h > 1024) return;
  unsigned char *pixels = stbi_load(r->image_path, &w, &h, &n, 4);
  if (!pixels) return;
  r->thumb = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
  if (r->thumb) {
    SDL_UpdateTexture(r->thumb, NULL, pixels, w * 4);
    r->thumb_src = (SDL_Rect){0, 0, w, h};
  }
  stbi_image_free(pixels);
}

static void ports_poll(void) {
  if (ports_job_pid <= 0) return;
  int status = 0;
  pid_t res = waitpid(ports_job_pid, &status, WNOHANG);
  if (res <= 0) return;
  int code = WIFEXITED(status) ? WEXITSTATUS(status) : 1;
  int kind = ports_job_kind;
  ports_job_pid = 0;
  ports_job_kind = 0;
  if (kind == 1) {
    ports_load_tsv();
    if (code != 0) notify("Falha ao ler a pasta ports");
  } else if (kind == 2) {
    unlink(PORTS_RESULT_JSON);
    if (code == 0) {
      char sz[32], msg[128];
      ports_format_bytes(ports_confirm_bytes, sz, sizeof(sz));
      snprintf(msg, sizeof(msg), "Port removido • %s liberados", sz);
      notify(msg);
      ports_refresh();
    } else if (code == 3) {
      notify("Port protegido não pode ser removido");
    } else {
      notify("Não foi possível desinstalar este port");
    }
  }
}

static void ports_start_uninstall(int row_idx) {
  if (row_idx < 0 || row_idx >= ports_count) return;
  const PortRow *r = &ports_rows[row_idx];
  if (r->is_protected) {
    notify("Port protegido do sistema");
    return;
  }
  snprintf(ports_confirm_name, sizeof(ports_confirm_name), "%.127s", r->name);
  snprintf(ports_confirm_sh, sizeof(ports_confirm_sh), "%.127s", r->sh_name);
  snprintf(ports_confirm_folder, sizeof(ports_confirm_folder), "%.127s", r->folder_name);
  ports_confirm_bytes = r->size_bytes;
  ports_confirm_files = r->files_count;
  ports_confirm_gl = r->in_gamelist;
  unlink(PORTS_RESULT_JSON);
  char *args[] = {"python3", "ports_manager.py", "uninstall", "--id", (char *)r->id, "--out", PORTS_RESULT_JSON, NULL};
  ports_spawn(args, 2);
}

static void ports_key(SDL_Keycode k, bool repeat) {
  bool dir = k == SDLK_UP || k == SDLK_DOWN || k == SDLK_LEFT || k == SDLK_RIGHT;
  if (repeat && !dir) return;
  if (ports_confirm_open) {
    if (k == SDLK_BACKSPACE) {
      ports_confirm_open = false;
      ports_confirm_idx = -1;
    } else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
      ports_confirm_btn = ports_confirm_btn ? 0 : 1;
    } else if (k == SDLK_RETURN) {
      int idx = ports_confirm_idx;
      bool do_del = ports_confirm_btn == 1;
      ports_confirm_open = false;
      ports_confirm_idx = -1;
      if (do_del && idx >= 0) ports_start_uninstall(idx);
    }
    return;
  }
  if (k == SDLK_BACKSPACE) {
    mode = ports_return_mode;
    return;
  }
  if (ports_job_kind != 0) return;
  int total = ports_visible_count();
  if (k == SDLK_UP && total > 0) {
    ports_sel = (ports_sel + total - 1) % total;
    ports_clamp_selection();
  } else if (k == SDLK_DOWN && total > 0) {
    ports_sel = (ports_sel + 1) % total;
    ports_clamp_selection();
  } else if (k == SDLK_m) {
    ports_refresh();
    notify("Verificando arquivos dos ports...");
  } else if (k == SDLK_SPACE) {
    ports_filter_issues = !ports_filter_issues;
    ports_sel = ports_offset = 0;
    ports_clamp_selection();
  } else if (k == SDLK_RETURN && total > 0) {
    int idx = ports_row_at_filtered(ports_sel);
    if (idx < 0) return;
    const PortRow *r = &ports_rows[idx];
    if (r->is_protected) {
      notify("KPlayer e PortMaster são protegidos");
      return;
    }
    ports_confirm_idx = idx;
    ports_confirm_btn = 1;
    ports_confirm_open = true;
    snprintf(ports_confirm_name, sizeof(ports_confirm_name), "%.127s", r->name);
    snprintf(ports_confirm_sh, sizeof(ports_confirm_sh), "%.127s", r->sh_name);
    snprintf(ports_confirm_folder, sizeof(ports_confirm_folder), "%.127s", r->folder_name);
    ports_confirm_bytes = r->size_bytes;
    ports_confirm_files = r->files_count;
    ports_confirm_gl = r->in_gamelist;
  }
}

static void ports_mouse_down(int x, int y) {
  if (ports_confirm_open) {
    if (y >= 306 && y <= 346) {
      if (x >= 110 && x <= 305) { ports_confirm_btn = 0; ports_key(SDLK_RETURN, false); }
      else if (x >= 335 && x <= 530) { ports_confirm_btn = 1; ports_key(SDLK_RETURN, false); }
    }
    return;
  }
  if (ports_job_kind != 0) return;
  if (x >= 14 && x <= 626 && y >= 92 && y <= 418) {
    int slot = (y - 92) / 82;
    int target = ports_offset + slot;
    if (slot >= 0 && slot < PORTS_VISIBLE && target < ports_visible_count()) {
      ports_sel = target;
      ports_key(SDLK_RETURN, false);
    }
  }
}

static void draw_ports_uninstaller(void) {
  backdrop();
  draw_header(tr("Desinstalador de Ports"));

  char total_sz[32], summary[128];
  ports_format_bytes(ports_total_bytes, total_sz, sizeof(total_sz));
  int vis_count = ports_visible_count();
  snprintf(summary, sizeof(summary), "%d %s  •  %s  •  %s",
           vis_count, vis_count == 1 ? "port" : "ports", total_sz,
           ports_gamelist_found ? "gamelist.xml OK" : "sem gamelist.xml");
  label("Desinstalador de Ports", 16, 48, 18, textc, 340);
  label(summary, 16, 70, 11, muted, 460);

  rounded(496, 52, 130, 26, 6, ports_filter_issues ? accent : elevated);
  centered(ports_filter_issues ? "Com problemas" : "Todos", 496, 58, 130, 11,
           ports_filter_issues ? accent_fg : textc);

  if (ports_job_kind == 1) {
    panel_card(16, 112, 608, 286, 10);
    centered("Verificando pasta ports e gamelist.xml...", 16, 236, 608, 15, textc);
    centered("Analisando scripts .sh, pastas e capas", 16, 262, 608, 12, muted);
  } else if (ports_job_kind == 2) {
    panel_card(16, 112, 608, 286, 10);
    centered("Desinstalando port...", 16, 236, 608, 15, textc);
    centered("Removendo .sh, pasta e entrada do gamelist.xml", 16, 262, 608, 12, muted);
  } else if (vis_count == 0) {
    panel_card(16, 112, 608, 286, 10);
    centered(ports_filter_issues ? "Nenhum port com pendências" : "Nenhum port encontrado na pasta ports",
             16, 218, 608, 15, textc);
    if (ports_dir_label[0])
      centered(ports_dir_label, 16, 244, 608, 11, muted);
    rounded(224, 268, 192, 30, 8, accent);
    centered("Y  Verificar novamente", 224, 276, 192, 12, accent_fg);
  } else {
    for (int slot = 0; slot < PORTS_VISIBLE; slot++) {
      int fidx = ports_offset + slot;
      if (fidx >= vis_count) break;
      int ridx = ports_row_at_filtered(fidx);
      if (ridx < 0) break;
      PortRow *r = &ports_rows[ridx];
      ports_ensure_thumb(r);
      int y = 94 + slot * 81;
      bool foc = (fidx == ports_sel) && !ports_confirm_open;
      rounded(14, y, 612, 74, 10, foc ? mix(elevated, accent, 0.16f) : panel);
      rounded_outline(14, y, 612, 74, 10, foc ? accent : hairline());
      if (foc) rounded_outline(15, y + 1, 610, 72, 9, accent);

      /* Photo thumbnail on the left */
      SDL_Rect img_dst = {22, y + 9, 80, 56};
      if (r->thumb) {
        rounded_image(r->thumb, r->thumb_src, img_dst, 7);
      } else {
        rounded(img_dst.x, img_dst.y, img_dst.w, img_dst.h, 7, elevated);
        rounded_outline(img_dst.x + 26, img_dst.y + 14, 28, 28, 6, muted);
        rect(img_dst.x + 33, img_dst.y + 24, 14, 8, muted);
      }

      /* Title, caption and file check tags on the right */
      int tx = 114;
      label(r->name, tx, y + 8, 15, foc ? accent : textc, 372);
      char szbuf[24];
      ports_format_bytes(r->size_bytes, szbuf, sizeof(szbuf));
      if (r->is_protected) {
        rounded(514, y + 9, 100, 20, 4, elevated);
        centered("PROTEGIDO", 514, y + 13, 100, 10, muted);
      } else {
        centered(szbuf, 502, y + 10, 112, 12, foc ? accent : textc);
      }
      label(r->desc[0] ? r->desc : "Sem descrição", tx, y + 29, 11, muted, 498);

      char tags[160];
      snprintf(tags, sizeof(tags), ".sh %s  •  Pasta %s  •  XML %s  •  Capa %s  •  %d arq",
               r->sh_ok ? "OK" : "X",
               r->folder_ok ? "OK" : "X",
               r->in_gamelist ? "OK" : "-",
               r->image_ok ? "OK" : "-",
               r->files_count);
      SDL_Color tag_col = r->is_protected ? dim : ((r->sh_ok && r->folder_ok) ? accent : (SDL_Color){245, 185, 70, 255});
      label(tags, tx, y + 49, 10, tag_col, 498);
    }
  }

  const FooterHint hints[] = {
      {"DIR", "Lista"}, {"B", "Desinstalar"}, {"Y", "Verificar"}, {"X", "Filtro"}, {"A", "Voltar"}};
  footer_hints(hints, 5);

  if (ports_confirm_open) {
    rect(0, 0, W, H, (SDL_Color){0, 0, 0, 195});
    rounded(76, 122, 488, 240, 12, panel);
    rounded_outline(76, 122, 488, 240, 12, accent);
    label("Confirmar desinstalação", 102, 144, 17, textc, 436);
    label(ports_confirm_name, 102, 172, 15, accent, 436);

    char line1[180], line2[180], szbuf[32];
    ports_format_bytes(ports_confirm_bytes, szbuf, sizeof(szbuf));
    snprintf(line1, sizeof(line1), "Script .sh: %s", ports_confirm_sh[0] ? ports_confirm_sh : "(ausente)");
    snprintf(line2, sizeof(line2), "Pasta: %s", ports_confirm_folder[0] ? ports_confirm_folder : "(ausente)");
    label(line1, 102, 206, 12, textc, 436);
    label(line2, 102, 226, 12, textc, 436);
    char line3[180];
    snprintf(line3, sizeof(line3), "%d arquivo(s) • %s liberados%s",
             ports_confirm_files, szbuf,
             ports_confirm_gl ? " • Remove do gamelist.xml" : "");
    label(line3, 102, 250, 11, muted, 436);

    rounded(108, 298, 200, 40, 8, ports_confirm_btn == 0 ? elevated : (SDL_Color){28, 28, 30, 255});
    rounded_outline(108, 298, 200, 40, 8, ports_confirm_btn == 0 ? textc : hairline());
    centered("Cancelar", 108, 310, 200, 13, textc);

    rounded(332, 298, 200, 40, 8, ports_confirm_btn == 1 ? (SDL_Color){210, 56, 56, 255} : elevated);
    rounded_outline(332, 298, 200, 40, 8, ports_confirm_btn == 1 ? (SDL_Color){255, 130, 130, 255} : hairline());
    centered("Excluir port", 332, 310, 200, 13, (SDL_Color){255, 255, 255, 255});
  }
}

#endif
