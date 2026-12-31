/* All UI sizes are logical. Shapes, text and textures share one pixel scale.
   A fixed-size view may use the remaining space for media and its own hints. */
typedef struct {
  int width, height;
  float scale;
  int x, y;
  int vp_x, vp_y, vp_w, vp_h;
  bool side, below, expanded;
} UiLayout;
static UiLayout ui = {.width=W, .height=H, .scale=1, .vp_w=W, .vp_h=H};

static float ui_scale_f(void) {
  return display_adaptive_active && ui.scale > 0.01f ? ui.scale : 1.0f;
}
static UiLayout ui_geometry(int width, int height) {
  UiLayout g = {.width=W, .height=H, .scale=1, .vp_w=W, .vp_h=H};
  if (width <= 0 || height <= 0) return g;
  g.scale = fminf((float)width/W, (float)height/H);
  g.width = SDL_max(W, (int)lroundf(width/g.scale));
  g.height = SDL_max(H, (int)lroundf(height/g.scale));
  g.side = g.width-W >= 132;
  g.below = g.height-H >= 76;
  g.x = g.side ? 0 : (int)lroundf((width/g.scale-W)/2);
  g.y = g.below ? 0 : (int)lroundf((height/g.scale-H)/2);
  g.vp_x = g.x;
  g.vp_y = g.y;
  g.vp_w = W;
  g.vp_h = H;
  return g;
}
static void ui_set_viewport_logical(int vx, int vy, int vw, int vh) {
  ui.vp_x = vx;
  ui.vp_y = vy;
  ui.vp_w = vw;
  ui.vp_h = vh;
  if (!renderer || !display_adaptive_active) return;
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vp = {vx, vy, vw, vh};
  SDL_RenderSetViewport(renderer, &vp);
}
static void ui_viewport(bool expand) {
  ui.expanded = expand;
  if (!renderer || !display_adaptive_active) {
    ui.vp_x = 0;
    ui.vp_y = ui_slide_y;
    ui.vp_w = W;
    ui.vp_h = H;
    return;
  }
  if (expand) ui_set_viewport_logical(0, ui_slide_y, ui.width, ui.height);
  else ui_set_viewport_logical(ui.x, ui.y + ui_slide_y, W, H);
}
static void begin_ui_pass(void) { ui_viewport(false); }
static void ui_expand(void) { ui_viewport(true); }

static SDL_Rect video_bounds(int width, int height, int src_w, int src_h, bool crop) {
  if (src_w <= 0 || src_h <= 0) return (SDL_Rect){0,0,0,0};
  double sx=(double)width/src_w, sy=(double)height/src_h;
  double scale=crop ? fmax(sx,sy) : fmin(sx,sy);
  int w=SDL_max(1,(int)lround(src_w*scale)), h=SDL_max(1,(int)lround(src_h*scale));
  return (SDL_Rect){(width-w)/2,(height-h)/2,w,h};
}
