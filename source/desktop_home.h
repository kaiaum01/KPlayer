/* Two presentations of the same launcher. Only the home screen owns this
   viewport. Navigation and activation use the console's original tile ids. */
enum { HOME_TABS = 4, HOME_TAB_X = 136, HOME_TAB_W = 92 };
static bool home_tab_target;

static void home_tabs(void) {
  bool focused = home_top_focus == HOME_TABS;
  for (int i = 0; i < 2; i++) {
    int x = HOME_TAB_X + i * HOME_TAB_W;
    bool selected_tab = i == desktop_home;
    bool cursor = focused && i == home_tab_target;
    rounded(x, 5, HOME_TAB_W - 4, 28, 8, selected_tab ? accent : elevated);
    centered(i ? "Desktop" : "Console", x, 12, HOME_TAB_W - 4, 13,
             selected_tab ? accent_fg : textc);
    if (cursor) {
      rounded_outline(x - 2, 3, HOME_TAB_W, 32, 10, textc);
      rounded_outline(x - 1, 4, HOME_TAB_W - 2, 30, 9, textc);
    }
  }
}
static void home_choose_layout(bool desktop) {
  home_top_focus = 0;
  if (desktop_home != desktop) {
    desktop_home = desktop;
    save_settings();
  }
}
static void home_focus_tabs(void) {
  home_top_focus = HOME_TABS;
  home_tab_target = !desktop_home;
}

typedef struct {
  int width, height, rail, first, rows, step, footer, hero;
  float scale;
} DesktopHome;
static DesktopHome desktop_geometry(int width, int height, int focus) {
  DesktopHome d = {0};
  d.scale = fminf((float)width / W, (float)height / H);
  if (d.scale <= 0) d.scale = 1;
  d.width = SDL_max(W, (int)lroundf(width / d.scale));
  d.height = SDL_max(H, (int)lroundf(height / d.scale));
  d.rail = SDL_min(286, d.width * 32 / 100);
  d.footer = d.height - 86;
  d.step = 46;
  d.rows = SDL_min(HOME_BLADE_COUNT, (d.footer - 78) / d.step);
  d.first = SDL_max(0, SDL_min(focus - d.rows / 2, HOME_BLADE_COUNT - d.rows));
  d.hero = SDL_min(272, 164 + (d.height - H) / 3);
  return d;
}
static void desktop_focus_box(int x, int y, int w, int h, int id) {
  bool selected_box = home_top_focus == id;
  rounded_outline(x, y, w, h, 12, selected_box ? accent : hairline());
  if (selected_box) rounded_outline(x+1, y+1, w-2, h-2, 11, accent);
}

static void desktop_now_playing(DesktopHome d) {
  int y = d.footer, cx = d.width / 2;
  rect(0, y, d.width, 86, panel);
  rect(0, y, d.width, 1, hairline());
  if (home_top_focus == 2) rounded_outline(3, y+2, d.width-6, 81, 10, accent);
  bool video = active && !playing_audio && !playing_radio;
  int tx = video ? 124 : 84;
  if (video) {
    refresh_video_texture();
    if (video_texture && texture_w > 0 && texture_h > 0) {
      double ratio = fmin(100.0 / texture_w, 62.0 / texture_h);
      int w = SDL_max(1, (int)(texture_w * ratio)), h = SDL_max(1, (int)(texture_h * ratio));
      rounded_image(video_texture, (SDL_Rect){0,0,texture_w,texture_h},
                    (SDL_Rect){64-w/2,y+43-h/2,w,h}, SDL_min(7, SDL_min(w,h)/2));
    }
  } else art(14, y+14, 58);
  const char *source = playing_youtube ? "YouTube" : playing_iptv ? "IPTV" :
      playing_radio ? tr("Rádio Online") : playing_podcast ? "Podcasts" :
      video ? tr("Vídeo") : artist[0] ? artist : tr("Músicas");
  label(active ? (title[0] ? title : media_name) : tr("Nada tocando"),
        tx, y+23, 16, textc, cx-tx-94);
  label(active ? source : tr("Pronto"), tx, y+47, 13, muted, cx-tx-94);
  fill_circle(cx, y+31, 19, accent);
  transport_icon(cx, y+31, active && !paused ? KP_PAUSE : KP_PLAY, accent_fg);
  if (!playing_radio && !playing_podcast) {
    transport_icon(cx-46, y+31, KP_PREV, muted);
    transport_icon(cx+46, y+31, KP_NEXT, muted);
  }
  long long len = duration_ms(), cur = now_ms();
  int half = d.width / 7;
  rounded(cx-half, y+63, half*2, 4, 2, elevated);
  if (len > 0) {
    int filled = (int)(half*2*fmax(0, fmin(1, (double)cur / len)));
    if (filled >= 4) rounded(cx-half, y+63, filled, 4, 2, accent);
  }
  char tc[20], td[20];
  time_string(cur, tc, sizeof tc);
  time_string(len, td, sizeof td);
  label(playing_radio ? "AO VIVO" : tc, cx+half+24, y+24, 15, textc, 100);
  label(playing_radio ? tr("Rádio Online") : td, cx+half+24, y+47, 13, muted, 105);
  if (active) transport_icon(d.width-32, y+41, KP_FULLSCREEN, accent);
}

static void draw_desktop_home(const char **names, const char **subs) {
  bool custom = SDL_RenderSetScale && SDL_RenderSetViewport && !display_preview_lock;
  DesktopHome d = desktop_geometry(custom ? dev_w : W, custom ? dev_h : H, dash_focus);
  if (custom) {
    if (!display_adaptive_active) SDL_RenderSetLogicalSize(renderer, 0, 0);
    SDL_RenderSetScale(renderer, d.scale, d.scale);
    SDL_RenderSetViewport(renderer, &(SDL_Rect){0,ui_slide_y,d.width,d.height});
  }
  SDL_Color side = {16,20,26,255};
  rect(0,0,d.width,38,bg);
  rect(0,38,d.width,1,hairline());
  draw_header_width(tr("Início"), d.width);
  if (d.width > W)
    SDL_RenderSetViewport(renderer, &(SDL_Rect){0,ui_slide_y,d.width,d.height});
  home_tabs();
  rect(0,39,d.rail,d.footer-39,side);
  rect(d.rail,39,1,d.footer-39,hairline());
  label("Menu", 16, 48, 18, textc, 100);
  char count[32];
  snprintf(count,sizeof count,"%d / %d",dash_focus+1,HOME_BLADE_COUNT);
  label(count,d.rail-72,51,13,muted,69);
  for (int j=0; j<d.rows; j++) {
    int slot=d.first+j, item=blade_hub_item(slot), y=76+j*d.step;
    bool current=slot==dash_focus;
    bool hidden=(home_hidden_mask & (1u<<item))!=0;
    SDL_Color ink=current ? accent : hidden ? dim : muted;
    if (current) {
      rounded(8,y,d.rail-16,43,9,mix(side,accent,0.20f));
      if (!home_top_focus) rounded_outline(8,y,d.rail-16,43,9,accent);
    }
    home_app_icon(item,14,y+3,ink);
    label(names[item],58,y+13,15,ink,d.rail-74);
  }
  if (d.rows<HOME_BLADE_COUNT) {
    int track=d.rows*d.step;
    rounded(d.rail-5,76+track*d.first/HOME_BLADE_COUNT,3,track*d.rows/HOME_BLADE_COUNT,1,muted);
  }
  int x=d.rail+14,w=d.width-x-14,y=51;
  rounded_gradient(x,y,w,d.hero,12,mix(elevated,accent,0.26f),panel);
  draw_home_poster_text(x,y,w,d.hero,12);
  desktop_focus_box(x,y,w,d.hero,1);
  y+=d.hero+12;
  rounded(x,y,w,50,12,panel);
  desktop_focus_box(x,y,w,50,3);
  label("K IA",x+16,y+15,17,accent,55);
  label(w<480 ? tr("Pergunte sobre músicas e filmes") : tr("Pergunte sobre músicas, filmes ou qualquer assunto"),x+76,y+17,14,muted,w-92);
  y+=62;
  int item=blade_hub_item(dash_focus),h=d.footer-y-12,cy=y+h/2;
  rounded(x,y,w,h,12,panel);
  rounded(x+14,cy-27,54,54,12,mix(panel,accent,0.14f));
  home_app_icon(item,x+23,cy-18,accent);
  label(names[item],x+82,cy-23,19,textc,w-100);
  label((home_hidden_mask & (1u<<item)) ? tr("Oculto") : subs[item],
        x+82,cy+5,14,muted,w-100);
  desktop_now_playing(d);
  if (custom) {
    if (display_adaptive_active) begin_ui_pass();
    else {
      SDL_RenderSetViewport(renderer,NULL);
      SDL_RenderSetLogicalSize(renderer,W,H);
    }
  }
}
