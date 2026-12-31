/* The helper window lives on SDL's UI thread. Consume commands outside its callback. */
enum { PC_BACKGROUND=58, PC_HIDE=PC_DELETE+MAX_FILES, PC_KEYS, PC_FADE_TIMER,
       PC_TIMER, PC_SHOW=PC_TIMER+7, PC_STOP, PC_EXIT, PC_TRAY_MENU };
static struct {
    HWND host;
    NOTIFYICONDATAW icon;
    UINT restart;
    bool hidden,keys;
    int pending;
    uint32_t last_tip;
} tray;
static const int pc_minutes[]={0,15,30,45,60,90,120};
static const int pc_transport[]={PC_PLAY,PC_PREV,PC_NEXT,PC_STOP};
static const UINT pc_vk[]={VK_MEDIA_PLAY_PAUSE,VK_MEDIA_PREV_TRACK,VK_MEDIA_NEXT_TRACK,VK_MEDIA_STOP};

static void pc_timer_set(int i){
    if(player&&p_libvlc_audio_set_volume&&sleep_choice)libvlc_audio_set_volume(player,crossfade_volume);
    if(sleep_choice)crossfade_attempted=false;
    sleep_choice=i;
    sleep_end=i?SDL_GetTicks()+pc_minutes[i]*60000u:0;
    sleep_eot_pending=false;
}
static void pc_timer_tick(uint32_t now){
    if(!sleep_choice)return;
    int32_t left=(int32_t)(sleep_end-now);
    if(left<=0){
        if(active&&!paused)toggle_pause();
        pc_timer_set(0);
        notify("Temporizador concluído");
    }else if(sleep_fade_out&&left<=30000&&active&&player&&p_libvlc_audio_set_volume){
        crossfade_cancel();
        crossfade_attempted=true;
        libvlc_audio_set_volume(player,crossfade_volume*left/30000);
    }
}
static bool pc_keys_set(bool enable){
    if(!tray.host)return false;
    if(tray.keys==enable)return true;
    for(int i=0;i<4;i++){
        if(!enable)UnregisterHotKey(tray.host,100+i);
        else if(!RegisterHotKey(tray.host,100+i,MOD_NOREPEAT,pc_vk[i])){
            for(int j=0;j<i;j++)UnregisterHotKey(tray.host,100+j);
            return false;
        }
    }
    tray.keys=enable;
    return true;
}
static LRESULT CALLBACK pc_host_proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_APP+51){
        if(l==WM_LBUTTONUP)tray.pending=PC_SHOW;
        if(l==WM_RBUTTONUP)tray.pending=PC_TRAY_MENU;
        return 0;
    }
    if(msg==WM_HOTKEY&&w>=100&&w<104){
        tray.pending=pc_transport[w-100];
        return 0;
    }
    if(tray.restart&&msg==tray.restart&&tray.hidden){
        if(!Shell_NotifyIconW(NIM_ADD,&tray.icon))tray.pending=PC_SHOW;
        return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
static void pc_host_init(void){
    WNDCLASSW wc={0};
    wc.lpfnWndProc=pc_host_proc;
    wc.hInstance=GetModuleHandleW(NULL);
    wc.lpszClassName=L"KPlayerDesktopControls";
    if(!RegisterClassW(&wc))return;
    tray.host=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"",WS_POPUP,
        0,0,0,0,NULL,NULL,wc.hInstance,NULL);
    if(!tray.host)return;
    tray.restart=RegisterWindowMessageW(L"TaskbarCreated");
    tray.icon.cbSize=sizeof tray.icon;
    tray.icon.hWnd=tray.host;tray.icon.uID=1;
    tray.icon.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    tray.icon.uCallbackMessage=WM_APP+51;
    DWORD pixels[32*32]={0};
    BYTE mask[128]={0};
    for(int y=0;y<32;y++)for(int x=0;x<32;x++){
        int dx=x-16,dy=y-16;
        if(dx*dx+dy*dy>225){mask[y*4+x/8]|=128>>(x%8);continue;}
        bool k=abs(dy)<=9&&((x>=9&&x<=12)||abs(x-13-abs(dy))<=2);
        pixels[y*32+x]=k?0xff0c1014:0xff37e695;
    }
    tray.icon.hIcon=CreateIcon(wc.hInstance,32,32,1,32,mask,(BYTE*)pixels);
    wcscpy(tray.icon.szTip,L"K PLAYER");
}
static void pc_host_close(void){
    if(tray.hidden)Shell_NotifyIconW(NIM_DELETE,&tray.icon);
    pc_keys_set(false);
    if(tray.icon.hIcon)DestroyIcon(tray.icon.hIcon);
    if(tray.host)DestroyWindow(tray.host);
    UnregisterClassW(L"KPlayerDesktopControls",GetModuleHandleW(NULL));
}
static void pc_show_window(void){
    PC_SDL(SDL_ShowWindow)(window);
    PC_SDL(SDL_RaiseWindow)(window);
    Shell_NotifyIconW(NIM_DELETE,&tray.icon);
    tray.hidden=false;
    refresh_device_display();
}
static void pc_hide_window(void){
    if(tray.hidden)return;
    if(!tray.host||!tray.icon.hIcon||!Shell_NotifyIconW(NIM_ADD,&tray.icon)){
        notify("Bandeja indisponível no Windows");return;
    }
    tray.hidden=true;
    pc_input(false);
    PC_SDL(SDL_HideWindow)(window);
}
static int pc_tray_menu(void){
    HMENU menu=CreatePopupMenu();
    if(!menu)return PC_SHOW;
    AppendMenuW(menu,MF_STRING,PC_SHOW,L"Abrir KPlayer");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,active||queue_count?MF_STRING:MF_GRAYED,PC_PLAY,active&&!paused?L"Pausar":L"Reproduzir");
    AppendMenuW(menu,queue_count?MF_STRING:MF_GRAYED,PC_PREV,L"Anterior");
    AppendMenuW(menu,queue_count?MF_STRING:MF_GRAYED,PC_NEXT,L"Próxima");
    AppendMenuW(menu,active?MF_STRING:MF_GRAYED,PC_STOP,L"Parar");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING,PC_EXIT,L"Sair do KPlayer");
    POINT p={0};GetCursorPos(&p);
    SetForegroundWindow(tray.host);
    int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,tray.host,NULL);
    PostMessageW(tray.host,WM_NULL,0,0);
    DestroyMenu(menu);
    return id;
}
static void pc_transport_action(int id){
    if(id==PC_SHOW)pc_show_window();
    else if(id==PC_EXIT)running=0;
    else if(id==PC_STOP){
        if(active){save_resume();stop_media();mode=3;}
    }else if(id==PC_PLAY){
        if(active)toggle_pause();
        else if(queue_count)pc_queue_action(PC_START+queue_index);
    }else if(id==PC_PREV||id==PC_NEXT)pc_action(id,0);
}
static void pc_host_poll(uint32_t now){
    int id=tray.pending;
    tray.pending=0;
    if(id==PC_TRAY_MENU)id=pc_tray_menu();
    if(id)pc_transport_action(id);
    if(tray.hidden&&now-tray.last_tip>=1000){
        tray.last_tip=now;
        WCHAR name[96]={0};
        if(active)MultiByteToWideChar(CP_UTF8,0,media_name,-1,name,96);
        WCHAR tip[128];
        swprintf(tip,128,L"K PLAYER · %ls%ls",active?(paused?L"Pausado · ":L""):L"Pronto",name);
        if(wcscmp(tip,tray.icon.szTip)){
            wcscpy(tray.icon.szTip,tip);
            Shell_NotifyIconW(NIM_MODIFY,&tray.icon);
        }
    }
}
static bool pc_background_key(SDL_Event *e){
    if(e->type!=SDL_KEYDOWN)return false;
    SDL_Keycode key=e->key.keysym.sym;
    const SDL_Keycode keys[]={SDLK_AUDIOPLAY,SDLK_AUDIOPREV,SDLK_AUDIONEXT,SDLK_AUDIOSTOP};
    for(int i=0;i<4;i++)if(key==keys[i]){
        if(!tray.keys&&!e->key.repeat)pc_transport_action(pc_transport[i]);
        return true;
    }
    if(!pc_visible()||tray.hidden)return false;
    if(key==SDLK_F6){desktop_page(PC_BACKGROUND);return true;}
    if(key==SDLK_b&&(e->key.keysym.mod&KMOD_CTRL)){
        if(!e->key.repeat)pc_hide_window();
        return true;
    }
    return false;
}
static void pc_background_action(int id){
    if(id==PC_BACKGROUND)desktop_page(id);
    else if(id==PC_HIDE)pc_hide_window();
    else if(id==PC_KEYS){
        if(!pc_keys_set(!tray.keys))notify("Teclas indisponíveis. Verifique outros players.");
    }else if(id==PC_FADE_TIMER){
        sleep_fade_out=!sleep_fade_out;
        if(!sleep_fade_out)crossfade_attempted=false;
        if(!sleep_fade_out&&player&&p_libvlc_audio_set_volume)libvlc_audio_set_volume(player,crossfade_volume);
        if(!pc_testing)save_settings();
    }else if(id>=PC_TIMER&&id<PC_TIMER+7)pc_timer_set(id-PC_TIMER);
}
static void pc_background_panel(int x,int y,int w){
    int col=(w-16)/2;
    label("Bandeja do Windows",x,y,20,pc_white,col);
    label("Teclas multimídia",x+col+16,y,20,pc_white,col);
    pc_button(PC_HIDE,"Enviar à bandeja   ·   Ctrl B",x,y+36,col,true);
    pc_button(PC_KEYS,tray.keys?"Globais nesta sessão":"Só com a janela ativa",x+col+16,y+36,col,tray.keys);
    label("Clique no ícone K para voltar. Use o botão direito para controlar a reprodução.",x,y+89,15,pc_sub,w);
    y+=132;
    rect(x,y,w,1,pc_border);
    label("Pausar reprodução",x,y+22,21,pc_white,w-160);
    int32_t ms=(int32_t)(sleep_end-SDL_GetTicks());
    int seconds=SDL_max(0,ms/1000);
    char clock[48]="Desativado";
    if(sleep_choice)snprintf(clock,sizeof clock,"%02d:%02d",seconds/60,seconds%60);
    label(clock,x+w-measure(clock,18),y+24,18,pc_green,140);
    const char *names[]={"Off","15 min","30 min","45 min","60 min","90 min","120 min"};
    for(int i=0;i<7;i++){
        int a=i*w/7;
        pc_button(PC_TIMER+i,names[i],x+a,y+63,(i+1)*w/7-a-5,sleep_choice==i);
    }
    pc_button(PC_FADE_TIMER,sleep_fade_out?"Redução gradual ligada":"Redução gradual desligada",x,y+124,col,sleep_fade_out);
    label("Reduz o volume nos últimos 30 segundos.",x+col+16,y+133,15,pc_sub,col);
    label("O temporizador pausa a reprodução sem desligar o PC.",x,y+185,15,pc_sub,w);
}
