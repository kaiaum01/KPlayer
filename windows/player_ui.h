static void sound_panel(int x,int y,int w){
    int bottom=pc.h-100;
    int h=SDL_min(244,bottom-y-274);
    rounded(x,y,w,h+108,16,pc_panel);
    label("Equalizador",x+18,y+13,22,pc_white,190);
    pc_button(PC_EQ,dsp.enabled?"Ativado":"Desativado",x+w-238,y+9,110,dsp.enabled);
    pc_button(PC_RESET,"Restaurar",x+w-118,y+9,104,false);
    static const char *labels[]={"60","170","310","600","1k","3k","6k","12k","14k","16k","Pré"};
    int top=y+58;
    for(int i=0;i<11;i++){
        int cx=x+14+(w-28)*(2*i+1)/22;
        int g=i==10?dsp.preamp:dsp.gain[i];
        int b=top+(12-g)*h/24;
        bool hot=pc_hit(PC_BAND+i,cx-19,top,38,h);
        rounded(cx-2,top,4,h,2,pc_border);
        int zero=top+h/2;
        rect(cx-9,zero,18,1,pc_sub);
        if(g)rect(cx-2,SDL_min(b,zero),4,abs(zero-b),pc_green);
        fill_circle(cx,b,hot||sound_drag==PC_BAND+i?9:7,dsp.enabled?pc_green:pc_sub);
        char txt[16];snprintf(txt,sizeof txt,"%+d",g);
        centered(labels[i],cx-23,top+h+9,46,14,pc_white);
        centered(txt,cx-23,top+h+26,46,13,pc_sub);
    }
    y+=h+116;
    bool hover=pc_hit(PC_DEVICE,x,y,w,46);
    rounded(x,y,w,46,10,hover?pc_hover:pc_panel);
    label("Saída",x+15,y+12,17,pc_sub,64);
    label(dsp.names[dsp.device],x+88,y+12,17,pc_white,w-208);
    label("Alternar  ›",x+w-100,y+12,16,pc_green,95);
    y+=56;
    char fade[64];
    snprintf(fade,sizeof fade,"Transição  ·  %d s",audio_crossfade_sec);
    pc_button(PC_FADE,fade,x,y,(w-12)/2,false);
    pc_button(PC_GPU,dsp.hw?"GPU automática":"Decodificação por CPU",x+(w+12)/2,y,(w-12)/2,false);
    if(y+78<bottom){
        static float bars[32];
        static uint32_t next;
        static bool valid;
        if(!active||!playing_audio)valid=false;
        if(active&&playing_audio&&!paused&&SDL_GetTicks()>=next){
            next=SDL_GetTicks()+80;
            float levels[32];
            valid=spectrum_read(current_path,now_ms(),levels);
            if(valid)for(int i=0;i<32;i++)bars[i]=SDL_max(levels[i],bars[i]*.84f);
        }
        if(active&&playing_audio&&valid){
            int available=bottom-y-56;
            for(int i=0;i<32;i++){
                int bh=SDL_max(3,(int)(bars[i]*available));
                rounded(x+i*w/32,bottom-bh,w/32-4,bh,3,mix(pc_green,pc_white,.35f*i/32));
            }
        }else centered("Espectro disponível para MP3, FLAC e WAV",x,y+60,w,16,pc_sub);
    }
}
static void desktop_video(void){
    pc.w=dev_w;pc.h=dev_h;pc.scale=1;pc.nhit=0;
    SDL_RenderSetLogicalSize(renderer,0,0);
    SDL_RenderSetScale(renderer,1,1);SDL_RenderSetViewport(renderer,&(SDL_Rect){0,win_bar,dev_w,dev_h});
    color((SDL_Color){0,0,0,255});SDL_RenderClear(renderer);
    refresh_video_texture();
    if(video_texture&&texture_w&&texture_h){
        SDL_Rect src={0,0,texture_w,texture_h};
        unsigned visible_w=0,visible_h=0;
        __auto_type getsize=WIN_VLC(libvlc_video_get_size);
        if(getsize&&!getsize(player,0,&visible_w,&visible_h)&&visible_w&&visible_h&&
            visible_w<=texture_w&&visible_h<=texture_h){
            src.w=visible_w;src.h=visible_h;
        }
        double s=fmin((double)dev_w/src.w,(double)dev_h/src.h);
        int w=(int)(src.w*s),h=(int)(src.h*s);
        SDL_Rect dst={(dev_w-w)/2,(dev_h-h)/2,w,h};
        SDL_RenderCopy(renderer,video_texture,&src,&dst);
    }else centered("Carregando vídeo…",0,dev_h/2,dev_w,20,pc_white);
    if(paused||SDL_GetTicks()<hud_until||SDL_GetTicks()<osd_until){
        rect(0,0,dev_w,60,(SDL_Color){10,13,18,218});
        pc_button(PC_BACK,"‹  Voltar",12,12,90,false);
        if(!pip.active&&dev_w>=700){
            label(media_name,120,19,18,pc_white,dev_w-610);
            pc_button(PC_SUB,"Legenda",dev_w-474,12,106,false);
            pc_button(PC_SUBOFF,"Sem legenda",dev_w-359,12,119,false);
            pc_button(PC_FULL,"Tela cheia",dev_w-232,12,104,false);
            pc_button(PC_PIP,"Flutuar  ·  P",dev_w-120,12,112,false);
            pc_footer();
        }else{
            pc_button(PC_PLAY,paused?"Tocar":"Pausar",110,12,90,true);
            pc_button(PC_PIP,"Restaurar",dev_w-123,12,110,false);
        }
    }
    if(SDL_GetTicks()<note_until&&status_note[0])centered(status_note,0,72,dev_w,18,pc_white);
    else if(SDL_GetTicks()<video_hud_toast_until)centered(video_hud_toast,0,72,dev_w,18,pc_white);
    if(display_adaptive_active)begin_ui_pass();
    else SDL_RenderSetLogicalSize(renderer,W,H);
}
