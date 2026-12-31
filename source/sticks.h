/* GPTOKEYB continues handling the buttons. Read only analog axes here. */
typedef struct {
  int direction;
  Uint32 next;
} StickMotion;
static int stick_step(StickMotion *s, int x, int y, Uint32 now, bool fast) {
  int ax=abs(x), ay=abs(y);
  if (SDL_max(ax,ay)<8500) { s->direction=0; return 0; }
  if (SDL_max(ax,ay)<14000) return 0;
  bool horizontal = ax>ay;
  if (s->direction && abs(ax-ay)<3300) horizontal=abs(s->direction)==1;
  int dir = horizontal ? (x<0 ? -1 : 1) : (y<0 ? -2 : 2);
  if (dir==s->direction && (Sint32)(now-s->next)<0) return 0;
  s->next=now+(dir!=s->direction ? 320 : fast ? 95 : 165);
  s->direction=dir;
  return dir;
}
static struct {
  __typeof__(SDL_NumJoysticks) *count;
  __typeof__(SDL_GameControllerOpen) *open;
  __typeof__(SDL_GameControllerClose) *close;
  __typeof__(SDL_GameControllerGetAttached) *connected;
  __typeof__(SDL_GameControllerGetAxis) *axis;
  __typeof__(SDL_JoystickOpen) *raw_open;
  __typeof__(SDL_JoystickClose) *raw_close;
  __typeof__(SDL_JoystickGetAxis) *raw_axis;
  __typeof__(SDL_JoystickNumAxes) *axes;
  __typeof__(SDL_JoystickGetAttached) *attached;
  SDL_GameController *pad;
  SDL_Joystick *raw;
  int right;
  StickMotion motion[2];
  bool ready, scan, neutral;
} sticks;

static void sticks_close(void) {
  if (sticks.pad) sticks.close(sticks.pad);
  if (sticks.raw) sticks.raw_close(sticks.raw);
  sticks.pad=NULL;
  sticks.raw=NULL;
  sticks.neutral=false;
  memset(sticks.motion,0,sizeof sticks.motion);
}
static void sticks_init(void) {
  if (!kp_sdl_handle) return;
#define STICK_API(field,sym) do { \
  *(void **)(&sticks.field)=dlsym(kp_sdl_handle,"SDL_" #sym); \
  if (!sticks.field) return; \
} while (0)
  STICK_API(count,NumJoysticks);
  STICK_API(open,GameControllerOpen);
  STICK_API(close,GameControllerClose);
  STICK_API(connected,GameControllerGetAttached);
  STICK_API(axis,GameControllerGetAxis);
  STICK_API(raw_open,JoystickOpen);
  STICK_API(raw_close,JoystickClose);
  STICK_API(raw_axis,JoystickGetAxis);
  STICK_API(axes,JoystickNumAxes);
  STICK_API(attached,JoystickGetAttached);
#undef STICK_API
  sticks.ready=SDL_InitSubSystem && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)==0;
  sticks.scan=sticks.ready;
}
static void sticks_poll(Uint32 now) {
  if (!sticks.ready) return;
  if ((sticks.pad && !sticks.connected(sticks.pad)) ||
      (sticks.raw && !sticks.attached(sticks.raw))) {
    sticks_close();
    sticks.scan=true;
  }
  if (!sticks.pad && !sticks.raw && sticks.scan) {
    sticks.scan=false;
    int count=sticks.count();
    for (int i=0;i<count && !sticks.pad;i++) sticks.pad=sticks.open(i);
    for (int i=0;!sticks.pad && i<count;i++) {
      SDL_Joystick *raw=sticks.raw_open(i);
      if (!raw) continue;
      int n=sticks.axes(raw);
      if (n<2) { sticks.raw_close(raw); continue; }
      sticks.raw=raw;
      sticks.right=n>=6 ? 3 : n>=4 ? 2 : -1;
      break;
    }
  }
  if (!sticks.pad && !sticks.raw) return;
  int axes[4]={0};
  for (int i=0;i<4;i++) {
    if (sticks.pad) axes[i]=sticks.axis(sticks.pad,(SDL_GameControllerAxis)i);
    else if (i<2 || sticks.right>=0)
      axes[i]=sticks.raw_axis(sticks.raw,i<2 ? i : sticks.right+i-2);
  }
  if (hold_locked) { sticks.neutral=false; return; }
  if (!sticks.neutral) {
    for (int i=0;i<4;i++) if (abs(axes[i])>=14000) return;
    sticks.neutral=true;
  }
  for (int i=0;i<2;i++) {
    int dir=stick_step(&sticks.motion[i],axes[2*i],axes[2*i+1],now,i==1);
    if (!dir) continue;
    if (i && abs(dir)==1 && active && !kp_hw_screen_off && !video_locked &&
        kp_pin_modal_mode==KP_PIN_MODE_NONE && (mode==1 || mode==4) &&
        !playing_radio && !playing_iptv) {
      ss_touch_activity();
      seek_media(dir*10000LL);
      sticks.motion[i].next=now+360;
    } else {
      key(dir==-1 ? SDLK_LEFT : dir==1 ? SDLK_RIGHT : dir==-2 ? SDLK_UP : SDLK_DOWN,false);
    }
    break;
  }
}
