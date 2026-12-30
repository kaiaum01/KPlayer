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
  color(c);
  for (int y = -radius; y <= radius; y++) {
    int dx = (int)sqrt((double)radius * radius - y * y);
    SDL_RenderDrawLine(renderer, cx - dx, cy + y, cx + dx, cy + y);
  }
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
static void media_ui_button_circle(const char *name, int cx, int cy) {
  name = ab_hint(name);
  int id = !strcmp(name,"A") ? 1 : !strcmp(name,"B") ? 2 :
           !strcmp(name,"X") ? 3 : !strcmp(name,"Y") ? 4 :
           !strcmp(name,"FN") ? 5 : -1;
  if (id>=0 && kp_sprite(KP_SPR_BUTTONS,id,cx-10,cy-10,20,20)) return;
  media_ui_circle(cx, cy, 9, elevated);
  centered(name, cx - 8, cy - 5, 16, 10, textc);
}
static void media_ui_button_pill(const char *name, int x, int y, int width) {
  int id = !strcmp(name,"DIR") ? 0 : !strcmp(name,"SELECT") ? 6 :
           !strcmp(name,"START") ? 7 : !strcmp(name,"L1") ? 10 :
           !strcmp(name,"L2") ? 11 : !strcmp(name,"R1") ? 12 :
           !strcmp(name,"R2") ? 13 : -1;
  if (id>=0 && kp_sprite(KP_SPR_BUTTONS,id,x+(width-22)/2,y-2,22,22)) return;
  rounded(x, y, width, 18, 7, elevated);
  centered(name, x + 2, y + 4, width - 4, 9, textc);
}

