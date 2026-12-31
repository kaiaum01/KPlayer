/* Keep legacy grids and keyboards intact. Cache only text, since the original
   hint arrays and their captions may live on the draw function's stack. */
static struct {
  int count;
  char keys[6][24], actions[6][96];
} companion;

static void companion_hints(const FooterHint *hints, int count) {
  if (ui.expanded || (!ui.side && !ui.below)) return;
  companion.count = hints ? SDL_min(count,6) : 0;
  for (int i=0; i<companion.count; ++i) {
    snprintf(companion.keys[i], sizeof companion.keys[i], "%.23s",
             ab_hint(hints[i].key ? hints[i].key : ""));
    snprintf(companion.actions[i], sizeof companion.actions[i], "%.95s",
             tr(hints[i].action ? hints[i].action : ""));
  }
}
static void draw_companion(void) {
  if (ui.expanded || (!ui.side && !ui.below)) return;
  ui_expand();
  int x = ui.side ? W+4 : 14, y = ui.side ? 14 : H+2;
  int w = ui.width-x-14, h = ui.height-y-12;
  panel_card(x,y,w,h,12);
  int n=companion.count;
  bool stacked=ui.side || h>=340;
  int art_size=stacked ? SDL_min(168,SDL_min(w-28,h-110-n*30)) : SDL_min(86,h-22);
  art_size=SDL_max(32,art_size);
  int ax=stacked ? x+(w-art_size)/2 : x+12;
  int ay=stacked ? y+18 : y+(h-art_size)/2;
  if (active && playing_audio) art(ax,ay,art_size);
  else vinyl(ax+art_size/2,ay+art_size/2,art_size/2,active && !paused);
  int tx=stacked ? x+12 : ax+art_size+14;
  int ty=stacked ? ay+art_size+14 : y+(h-42)/2;
  int tw=stacked ? w-24 : (n ? 225 : w-art_size-48);
  char info[96];
  if (active) {
    snprintf(info,sizeof info,"%.95s",paused ? tr("Pausado") : tr("Tocando agora"));
  } else {
    pthread_mutex_lock(&media_cache_mutex);
    int files=cached_media_total;
    pthread_mutex_unlock(&media_cache_mutex);
    snprintf(info,sizeof info,"%d %s  ·  %d %s",files,tr("itens"),favorite_count,tr("favoritos"));
  }
  const char *name=active ? (playing_audio && title[0] ? title : media_name) : tr("Sua biblioteca");
  if (stacked) {
    centered(name,tx,ty,tw,16,textc);
    centered(info,tx,ty+24,tw,12,accent);
    if (active && duration_ms()>0) progress(tx+4,ty+48,tw-8);
  } else {
    label(name,tx,ty,16,textc,tw);
    label(info,tx,ty+24,12,accent,tw);
  }
  int rows=stacked ? n : SDL_min(n,(h-8)/25);
  int hx=stacked ? x+10 : tx+tw+12;
  int hy=stacked ? y+h-rows*30-8 : y+(h-rows*25)/2;
  for (int i=0;i<rows;i++) {
    int yy=hy+i*(stacked ? 30 : 25);
    int bid = media_ui_button_id(companion.keys[i]);
    if (bid >= 0) {
      int bh = 22;
      int bw = media_ui_button_natural_w(bid, bh);
      kp_sprite_tinted(KP_SPR_BUTTONS, bid, hx, yy, bw, bh, accent);
      label(companion.actions[i], hx + bw + 8, yy + 3, 12, textc, x + w - hx - bw - 16);
    } else {
      int key_w=SDL_min(58,SDL_max(28,measure(companion.keys[i],11)+12));
      rounded(hx,yy,key_w,21,6,elevated);
      centered(companion.keys[i],hx,yy+4,key_w,11,accent);
      label(companion.actions[i],hx+key_w+8,yy+4,12,textc,x+w-hx-key_w-16);
    }
  }
  begin_ui_pass();
}
