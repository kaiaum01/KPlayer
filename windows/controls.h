static struct {bool active,maximized,fullscreen;int x,y,w,h;} pip;
#define PC_SDL(fn) ((__typeof__(&fn))GetProcAddress(playerSDL,#fn))
static void pip_toggle(void){
    __auto_type top=PC_SDL(SDL_SetWindowAlwaysOnTop);
    __auto_type getpos=PC_SDL(SDL_GetWindowPosition);
    __auto_type size=PC_SDL(SDL_SetWindowSize);
    __auto_type pos=PC_SDL(SDL_SetWindowPosition);
    __auto_type minimum=PC_SDL(SDL_SetWindowMinimumSize);
    __auto_type flags=PC_SDL(SDL_GetWindowFlags);
    __auto_type full=PC_SDL(SDL_SetWindowFullscreen);
    __auto_type restore=PC_SDL(SDL_RestoreWindow);
    __auto_type maximize=PC_SDL(SDL_MaximizeWindow);
    if(!top||!getpos||!size||!pos||!minimum||!flags||!full||!restore||!maximize)return;
    if(!pip.active){
        pip.fullscreen=!!(flags(window)&SDL_WINDOW_FULLSCREEN);
        if(pip.fullscreen)full(window,0);
        pip.maximized=!!(flags(window)&SDL_WINDOW_MAXIMIZED);
        if(pip.maximized)restore(window);
        getpos(window,&pip.x,&pip.y);SDL_GetWindowSize(window,&pip.w,&pip.h);
        SDL_Rect area={pip.x,pip.y,pip.w,pip.h};
        __auto_type bounds=PC_SDL(SDL_GetDisplayUsableBounds);
        __auto_type index=PC_SDL(SDL_GetWindowDisplayIndex);
        if(bounds&&index)bounds(index(window),&area);
        minimum(window,360,240);size(window,480,318);
        pos(window,area.x+area.w-510,area.y+area.h-345);
        top(window,SDL_TRUE);
    }else{
        top(window,SDL_FALSE);
        minimum(window,760,578);size(window,pip.w,pip.h);pos(window,pip.x,pip.y);
        if(pip.maximized)maximize(window);
        if(pip.fullscreen)full(window,SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
    pip.active=!pip.active;
    refresh_device_display();
}
static bool desktop_drop(const char *file){
    char path[PATH_MAX];
    if(!realpath(file,path))return false;
    struct stat st;
    if(stat(path,&st))return false;
    if(S_ISDIR(st.st_mode)){
        if(library_change(path,-1))desktop_page(PC_FOLDERS);
        return true;
    }
    const char *ext=strrchr(path,'.');
    if(ext&&(!strcasecmp(ext,".srt")||!strcasecmp(ext,".ass")||!strcasecmp(ext,".ssa"))){
        notify(win_subtitle(path)?"Legenda adicionada":"Abra um vídeo para usar legendas");
        return true;
    }
    return false;
}
static int sound_drag=-1;
static void sound_slider(int x,int y){
    for(int i=0;i<pc.nhit;i++){
        PcHit h=pc.hits[i];
        if(h.id!=sound_drag)continue;
        int value=12-(int)lroundf(24.f*(y-h.r.y)/h.r.h);
        value=SDL_max(-12,SDL_min(12,value));
        int *gain=h.id==PC_BAND+10?&dsp.preamp:&dsp.gain[h.id-PC_BAND];
        if(!dsp.enabled||*gain!=value){
            dsp.enabled=true;*gain=value;sound_apply();
        }
        break;
    }
}
static void sound_cycle(void){
    sound_devices();
    if(dsp.n<=1){notify("Nenhuma outra saída disponível");return;}
    dsp.device=(dsp.device+1)%dsp.n;
    strcpy(dsp.selected,dsp.devices[dsp.device]);
    sound_output(player);sound_output(crossfade_player);
    sound_store();
}
static void video_action(int id){
    if(id==PC_PIP)pip_toggle();
    if(id==PC_SUB)win_subtitle_pick();
    if(id==PC_SUBOFF&&p_libvlc_video_set_spu)libvlc_video_set_spu(player,-1);
    if(id==PC_BACK){if(pip.active)pip_toggle();mode=3;desktop_page(PC_VIDEO);}
    if(id==PC_FULL){
        if(pip.active)pip_toggle();
        __auto_type full=PC_SDL(SDL_SetWindowFullscreen);
        __auto_type flags=PC_SDL(SDL_GetWindowFlags);
        if(full&&flags)full(window,(flags(window)&SDL_WINDOW_FULLSCREEN)?0:SDL_WINDOW_FULLSCREEN_DESKTOP);
        refresh_device_display();
    }
}
static bool video_desktop_active(void){
    return pc.enabled&&active&&mode==1&&!playing_audio&&!kp_pin_modal_mode;
}
static uint32_t hud_until;
static bool video_event(SDL_Event *e){
    if(e->type==SDL_MOUSEMOTION||e->type==SDL_KEYDOWN||e->type==SDL_MOUSEBUTTONDOWN)
        hud_until=SDL_GetTicks()+3000;
    if(e->type==SDL_MOUSEBUTTONDOWN&&e->button.button==SDL_BUTTON_RIGHT){
        video_action(PC_BACK);return true;
    }
    if(e->type==SDL_MOUSEWHEEL){
        int v=crossfade_volume+e->wheel.y*5;
        pc_action(PC_VOLUME,SDL_max(0,SDL_min(100,v))/100.f);
        hud_until=SDL_GetTicks()+3000;return true;
    }
    if(e->type==SDL_KEYDOWN){
        SDL_Keycode k=e->key.keysym.sym;
        if(k==SDLK_LEFT||k==SDLK_RIGHT){seek_media(k==SDLK_LEFT?-10000:10000);return true;}
        if(e->key.repeat)return true;
        if(k==SDLK_p)video_action(PC_PIP);
        else if(k==SDLK_l)video_action(PC_SUB);
        else if(k==SDLK_f||k==SDLK_F11)video_action(PC_FULL);
        else if(k==SDLK_ESCAPE&&pip.active)pip_toggle();
        else if(k==SDLK_ESCAPE||k==SDLK_BACKSPACE||k==SDLK_z)video_action(PC_BACK);
        else if(k==SDLK_SPACE||k==SDLK_RETURN||k==SDLK_x)toggle_pause();
        else if(k==SDLK_q||k==SDLK_e)next_media(k==SDLK_q?-1:1);
        else return false;
        return true;
    }
    return false;
}
