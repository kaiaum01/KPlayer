/* All UI sizes are logical. Shapes, text and textures share one pixel scale.
   A fixed-size view may use the remaining space for media and its own hints. */
typedef struct {
  int width, height;
  float scale;
  int x, y;
  bool side, below, expanded;
} UiLayout;
static UiLayout ui = {.width=W, .height=H, .scale=1};

static UiLayout ui_geometry(int width, int height) {
  UiLayout g = {.width=W, .height=H, .scale=1};
  if (width <= 0 || height <= 0) return g;
  g.scale = fminf((float)width/W, (float)height/H);
  g.width = SDL_max(W, (int)lroundf(width/g.scale));
  g.height = SDL_max(H, (int)lroundf(height/g.scale));
  g.side = g.width-W >= 132;
  g.below = g.height-H >= 76;
  g.x = g.side ? 0 : (int)lroundf((width/g.scale-W)/2);
  g.y = g.below ? 0 : (int)lroundf((height/g.scale-H)/2);
  return g;
}
static void ui_viewport(bool expand) {
  ui.expanded = expand;
  if (!renderer || !display_adaptive_active) return;
  SDL_RenderSetScale(renderer, ui.scale, ui.scale);
  SDL_Rect vp = {ui.x,ui.y+ui_slide_y,W,H};
  if (expand)
    vp = (SDL_Rect){0,ui_slide_y,ui.width,ui.height};
  SDL_RenderSetViewport(renderer,&vp);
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
