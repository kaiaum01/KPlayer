/* Shared media UI helpers, drawn with native SDL primitives. */
static __attribute__((unused)) void media_ui_format_filesize(uint64_t bytes, bool known, char *out,
                                                             size_t n) {
  if (!known)
    snprintf(out, n, "-- MB");
  else if (bytes >= 1024u * 1024u)
    snprintf(out, n, "%.1f MB", (double)bytes / (1024. * 1024.));
  else
    snprintf(out, n, "%llu KB",
             (unsigned long long)(bytes ? ((bytes - 1) / 1024 + 1) : 0));
}
static void media_ui_circle(int cx, int cy, int radius, SDL_Color c) {
  fill_circle(cx, cy, radius, c);
}
static __attribute__((unused)) void media_ui_skip(int cx, int cy, bool next) {
  if (kp_sprite(KP_SPR_CONTROLS, next ? KP_NEXT : KP_PREV,
                cx - 8, cy - 8, 16, 16))
    return;
  color(muted);
  int dir = next ? 1 : -1;
  rect(cx + dir * 5 - 1, cy - 5, 2, 11, muted);
  for (int i = 0; i < 8; i++) {
    int x = cx - dir * 5 + dir * i, half = (7 - i) * 5 / 7;
    SDL_RenderDrawLine(renderer, x, cy - half, x, cy + half);
  }
}
static int media_ui_button_id(const char *name) {
  if (!name) return -1;
  if (!strcmp(name, "DIR") || !strcmp(name, "DPAD")) return 0;
  if (!strcmp(name, "A")) return 1;
  if (!strcmp(name, "B")) return 2;
  if (!strcmp(name, "X")) return 3;
  if (!strcmp(name, "Y")) return 4;
  if (!strcmp(name, "FN")) return 5;
  if (!strcmp(name, "SELECT")) return 6;
  if (!strcmp(name, "START")) return 7;
  if (!strcmp(name, "L3")) return 8;
  if (!strcmp(name, "R3")) return 9;
  if (!strcmp(name, "L1")) return 10;
  if (!strcmp(name, "L2")) return 11;
  if (!strcmp(name, "R1")) return 12;
  if (!strcmp(name, "R2")) return 13;
  return -1;
}
static int media_ui_button_natural_w(int id, int h) {
  if (id == 6 || id == 7) return h * 2;        /* SELECT / START wide pill */
  if (id == 5 || (id >= 10 && id <= 13)) return (h * 3) / 2; /* FN, L1/L2/R1/R2 */
  return h;                                    /* DIR, A, B, X, Y, L3, R3 */
}
static void media_ui_button_circle(const char *name, int cx, int cy) {
  name = ab_hint(name);
  int id = media_ui_button_id(name);
  const int sz = 24;
  if (id >= 0 && kp_sprite(KP_SPR_BUTTONS, id, cx - sz / 2, cy - sz / 2, sz, sz)) return;
  media_ui_circle(cx, cy, 11, elevated);
  centered(name, cx - 9, cy - 6, 18, 11, textc);
}
static void media_ui_button_pill(const char *name, int x, int y, int width) {
  int id = media_ui_button_id(name);
  if (id >= 0) {
    const int bh = 24;
    int nat_w = media_ui_button_natural_w(id, bh);
    int draw_w = width > nat_w ? width : nat_w;
    int draw_x = x + (width - draw_w) / 2;
    int draw_y = y + 9 - bh / 2;
    if (kp_sprite(KP_SPR_BUTTONS, id, draw_x, draw_y, draw_w, bh)) return;
  }
  rounded(x, y - 1, width, 20, 7, elevated);
  centered(name, x + 2, y + 3, width - 4, 10, textc);
}

