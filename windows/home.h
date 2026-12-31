/* Windows desktop home. Console routes reuse KPlayer's original screens. */
#include <commdlg.h>
#include <shellapi.h>
enum { PC_HOME, PC_MUSIC, PC_VIDEO, PC_FAV, PC_FILES, PC_SETTINGS,
       PC_COLLAPSE, PC_CONSOLE, PC_OPEN, PC_SCAN, PC_FIND, PC_CLEAR,
       PC_PREV, PC_PLAY, PC_NEXT, PC_TRACK, PC_VOLUME, PC_SEEK, PC_LIKE,
       PC_OPT, PC_SOUND, PC_DEVICE, PC_EQ, PC_RESET, PC_FADE, PC_GPU,
       PC_SUB, PC_SUBOFF, PC_PIP, PC_FULL, PC_BACK, PC_RESUME, PC_FOLDERS, PC_ADD, PC_SORT, PC_DIR=40, PC_FILTER=50, PC_PLAY_ALL=55, PC_BAND=60, PC_REMOVE=75, PC_ROW=100 };
static const char *pc_titles[]={"Início","Músicas","Vídeos","Favoritos","Arquivos","Configurações"};
static const SDL_Color pc_bg={12,15,19,255}, pc_base={17,21,26,255},
    pc_panel={26,31,38,255}, pc_hover={38,46,54,255}, pc_border={42,49,57,255},
    pc_white={246,249,251,255}, pc_sub={164,176,190,255}, pc_green={55,230,149,255};
typedef struct { int id; SDL_Rect r; } PcHit;
static struct {
    bool enabled,collapsed,typing,scanning,dragging;
    int page,filter, mx,my,scroll,focus,slots,w,h,side,nhit,count,counts[4],ids[MAX_FILES];
    float scale;
    char query[128];
    PcHit hits[512];
} pc={.scale=1,.enabled=true,.mx=-1,.my=-1,.focus=-1};
static bool pc_visible(void) {
    return pc.enabled && mode==3 && !chat_open && !home_edit_mode && !kp_pin_modal_mode;
}
static bool pc_inside(SDL_Rect r) {
    return pc.mx>=r.x && pc.mx<r.x+r.w && pc.my>=r.y && pc.my<r.y+r.h;
}
static bool pc_hit(int id,int x,int y,int w,int h) {
    SDL_Rect r={x,y,w,h};
    if(pc.nhit<(int)(sizeof pc.hits/sizeof pc.hits[0])) pc.hits[pc.nhit++]=(PcHit){id,r};
    return pc_inside(r);
}
static void pc_input(bool on) {
    if(pc.typing==on)return;
    pc.typing=on;
    void (*set)(void)=(void*)GetProcAddress(playerSDL,on?"SDL_StartTextInput":"SDL_StopTextInput");
    if(set)set();
}
static void desktop_page(int page) {
    pc_input(false);
    if(page==PC_SOUND)sound_devices();
    else if(pc.page==PC_SOUND)spectrum_close();
    pc.page=page; pc.filter=0; pc.focus=-1; pc.scroll=0; pc.query[0]=0; pc.nhit=0;
}
static void pc_save_layout(void) {
    FILE *f=fopen("desktop.cfg","w");
    if(f){fprintf(f,"%d %d\n",pc.enabled,pc.collapsed);fclose(f);}
}
static bool pc_testing;
static void pc_switch(void) {
    pc_input(false);
    pc.enabled=!pc.enabled;
    pc.nhit=0;
    menu_dirty=true;
    refresh_device_display();
    if(!pc_testing)pc_save_layout();
}
static void pc_init(bool test) {
    pc_testing=test;
    void (*minimum)(SDL_Window*,int,int)=(void*)GetProcAddress(playerSDL,"SDL_SetWindowMinimumSize");
    if(minimum)minimum(window,760,578);
    FILE *f=test?NULL:fopen("desktop.cfg","r");
    if(f){
        int show,small;
        if(fscanf(f,"%d %d",&show,&small)==2){pc.enabled=show!=0;pc.collapsed=small!=0;}
        fclose(f);
    }
}
static bool pc_favorite(const char *path) {
    uint64_t h=media_hash_path(path);
    for(int i=0;i<favorite_count;i++)if(favorites[i]==h)return true;
    return false;
}
static bool pc_match(const char *name) {
    if(!pc.query[0])return true;
    WCHAR a[PATH_MAX],b[128];
    if(!MultiByteToWideChar(CP_UTF8,0,name,-1,a,PATH_MAX) ||
       !MultiByteToWideChar(CP_UTF8,0,pc.query,-1,b,128))return false;
    return FindNLSStringEx(LOCALE_NAME_USER_DEFAULT,FIND_FROMSTART|NORM_IGNORECASE|NORM_IGNORENONSPACE,
                           a,-1,b,-1,NULL,NULL,NULL,0)>=0;
}
/* ids are used only with the matching generation of the media index. */
static unsigned pc_drawn_generation;
static int pc_sort;
enum { PC_ALL, PC_RECENT, PC_POPULAR, PC_UNPLAYED, PC_COPIES };
static PcPlay pc_stats[MAX_FILES];
static bool fixed_order(void){
    return pc.filter==PC_RECENT||pc.filter==PC_POPULAR||pc.filter==PC_COPIES;
}
static const char *pc_order[]={"Nome","Título","Artista","Álbum","Gênero","Ano"};
static int pc_compare(const void *a,const void *b){
    int i=*(const int*)a,j=*(const int*)b;
    if(pc.filter==PC_COPIES){
        int delta=library_tags[i].group-library_tags[j].group;
        return delta?delta:i-j;
    }
    if(pc.filter==PC_RECENT||pc.filter==PC_POPULAR){
        PcPlay a1=pc_stats[i],b1=pc_stats[j];
        if(pc.filter==PC_POPULAR&&a1.plays!=b1.plays)return a1.plays>b1.plays?-1:1;
        return a1.when==b1.when?i-j:a1.when>b1.when?-1:1;
    }
    const char *left=library_tags[i].field[pc_sort-1],*right=library_tags[j].field[pc_sort-1];
    if((*left==0)!=(*right==0))return *left?-1:1;
    int cmp=CompareStringA(LOCALE_USER_DEFAULT,NORM_IGNORECASE,left,-1,right,-1);
    return cmp&&cmp!=CSTR_EQUAL?cmp-CSTR_EQUAL:i-j;
}
static void pc_index(void) {
    static unsigned generation;
    static int page=-1,likes=-1,order=-1;
    static char query[128];
    pc.scanning=media_scan_running;
    static unsigned revision;
    static int filter;
    if(filter==pc.filter && revision==history_revision && order==pc_sort && page==pc.page && likes==favorite_count && generation==pc_generation &&
       !strcmp(query,pc.query))return;
    if(revision!=history_revision&&pc.filter)pc.focus=-1;
    filter=pc.filter;revision=history_revision;
    order=pc_sort;strcpy(query,pc.query);page=pc.page;likes=favorite_count;generation=pc_generation;
    pc.count=0;
    memset(pc.counts,0,sizeof pc.counts);
    pc.scanning=media_scan_running;
    pc_drawn_generation=pc_generation;
    for(int i=0;i<cached_media_total;i++){
        Item *it=cached_media+i;
        int kind=audio_file(it->name)?PC_MUSIC:PC_VIDEO;
        bool fav=pc_favorite(it->path);
        pc.counts[kind]++;pc.counts[PC_FAV]+=fav;
        if((pc.page==PC_MUSIC||pc.page==PC_VIDEO)&&pc.page!=kind)continue;
        if(pc.page==PC_FAV&&!fav)continue;
        if(pc.filter==PC_COPIES){
            if(!library_tags||!library_tags[i].group)continue;
        }else if(pc.filter){
            pc_stats[i]=history_get(it->path);
            if((pc.filter==PC_UNPLAYED)==(pc_stats[i].plays>0))continue;
        }
        bool found=pc_match(it->name);
        for(int k=0;library_tags&&!found&&k<5;k++)found=pc_match(library_tags[i].field[k]);
        if(found)pc.ids[pc.count++]=i;
    }
    if((fixed_order()||(pc_sort&&library_tags))&&pc.count>1)qsort(pc.ids,pc.count,sizeof pc.ids[0],pc_compare);
}
static void pc_play(int row) {
    char path[PATH_MAX]={0};
    pthread_mutex_lock(&media_cache_mutex);
    if(pc_generation==pc_drawn_generation && row>=0 && row<pc.count) {
        clear_queue();
        Item *target=&cached_media[pc.ids[row]];
        snprintf(path,sizeof path,"%s",target->path);
        for(int i=0;i<pc.count;i++){
            Item *it=&cached_media[pc.ids[i]];
            if(audio_file(it->name)!=audio_file(target->name))continue;
            char *copy=strdup(it->path);
            if(!copy)continue;
            if(i==row)queue_index=queue_count;
            queue_paths[queue_count++]=copy;
        }
    }
    pthread_mutex_unlock(&media_cache_mutex);
    if(path[0]){
        play_path(path);
        if(active && playing_audio)mode=3;
    }
}
static void pc_open(void) {
    WCHAR file[PATH_MAX]={0};
    OPENFILENAMEW dlg={0};
    dlg.lStructSize=sizeof dlg;
    dlg.lpstrFile=file;dlg.nMaxFile=PATH_MAX;
    dlg.lpstrFilter=L"Mídia\0*.mp3;*.flac;*.wav;*.aac;*.ogg;*.m4a;*.opus;*.mp4;*.mkv;*.avi;*.mov;*.webm;*.m4v\0Todos os arquivos\0*.*\0";
    dlg.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg))return;
    char path[PATH_MAX];
    if(!WideCharToMultiByte(CP_UTF8,0,file,-1,path,PATH_MAX,NULL,NULL)||!supported(path)){
        notify("Arquivo incompatível");return;
    }
    win_slashes(path);clear_queue();play_path(path);
    if(active && playing_audio)mode=3;
}
static void pc_action(int id,float fraction);
static void pc_button(int id,const char *name,int x,int y,int w,bool primary);
#include "queue.h"
#include "queue_files.h"
#include "controls.h"
#include "frame.h"
#include "background.h"
static void pc_action(int id,float fraction) {
    pc_input(id==PC_FIND);
    if(id<0)return;
    if(id<=PC_SETTINGS){desktop_page(id);return;}
    if(id==PC_BACKGROUND||id>=PC_HIDE){pc_background_action(id);return;}
    if(id==PC_IMPORT||id==PC_EXPORT){pc_queue_dialog(id==PC_EXPORT);return;}
    if(id>=PC_APPEND||(id>=PC_QUEUE&&id<=PC_TRIM)){pc_queue_action(id);return;}
    if(id>=PC_ROW){
        pc.focus=id-PC_ROW;
        pthread_mutex_lock(&media_cache_mutex);
        bool same=active&&pc_drawn_generation==pc_generation&&pc.focus<pc.count&&
            !strcmp(current_path,cached_media[pc.ids[pc.focus]].path);
        pthread_mutex_unlock(&media_cache_mutex);
        if(same)toggle_pause();else pc_play(pc.focus);
        return;
    }
    if(id>=PC_REMOVE){
        if(library_change(NULL,id-PC_REMOVE))pc.nhit=0;
        return;
    }
    if(id>=PC_BAND){
        sound_drag=id;sound_slider(pc.mx,pc.my);return;
    }
    if(id==PC_PLAY_ALL){pc_play(0);return;}
    if(id>=PC_FILTER&&id<PC_PLAY_ALL){
        pc.filter=id-PC_FILTER;pc.focus=-1;pc.scroll=0;pc.nhit=0;
        return;
    }
    if(id>=PC_DIR){
        const char *path=fm_quick_roots[id-PC_DIR].path;
        WCHAR dir[PATH_MAX];
        if(!path[0]||!MultiByteToWideChar(CP_UTF8,0,path,-1,dir,PATH_MAX)||
           (INT_PTR)ShellExecuteW(NULL,L"open",dir,NULL,NULL,SW_SHOWNORMAL)<=32)
            notify("Pasta indisponível");
        return;
    }
    switch(id){
    case PC_FOLDERS:desktop_page(PC_FOLDERS);break;
    case PC_ADD:library_choose();break;
    case PC_SORT:pc_sort=(pc_sort+1)%6;pc.focus=-1;pc.scroll=0;pc.nhit=0;break;
    case PC_COLLAPSE:
        if(pc.w<900){
            if(!pc_testing)notify("Amplie a janela para expandir a barra lateral");
        }else{
            pc.collapsed=!pc.collapsed;
            if(!pc_testing)pc_save_layout();
        }
        break;
    case PC_CONSOLE:pc_switch();break;
    case PC_RESUME:resume_last();break;
    case PC_SOUND:desktop_page(PC_SOUND);break;
    case PC_DEVICE:sound_cycle();break;
    case PC_RESET:
        memset(dsp.gain,0,sizeof dsp.gain);dsp.preamp=0;
        sound_apply();sound_store();break;
    case PC_EQ:dsp.enabled=!dsp.enabled;sound_apply();sound_store();break;
    case PC_FADE:
        crossfade_cancel();
        audio_crossfade_sec=audio_crossfade_sec==0?2:audio_crossfade_sec==2?3:audio_crossfade_sec==3?5:0;
        sound_store();break;
    case PC_GPU:dsp.hw=!dsp.hw;sound_store();notify("Aplicado no próximo vídeo");break;
    case PC_SUB:case PC_SUBOFF:case PC_PIP:case PC_FULL:case PC_BACK:video_action(id);break;
    case PC_OPT:open_options();break;
    case PC_OPEN:pc_open();break;
    case PC_SCAN:media_library_start_async(true);break;
    case PC_FIND:if(pc.page>PC_FAV)pc.page=PC_HOME;break;
    case PC_CLEAR:pc.query[0]=0;pc.scroll=0;pc.focus=-1;break;
    case PC_TRACK:
        if(active&&playing_audio)desktop_page(PC_SOUND);
        else if(active)home_open_active_player();else pc_open();
        break;
    case PC_PREV:case PC_NEXT:
        if(queue_count>0){next_media(id==PC_PREV?-1:1);if(active&&playing_audio)mode=3;}
        break;
    case PC_PLAY:
        if(active)toggle_pause();
        else if(queue_count)pc_queue_action(PC_START+(pc.page==PC_QUEUE&&pc.focus>=0?pc.focus:queue_index));
        else if(pc.page==PC_QUEUE)desktop_page(PC_MUSIC);
        else if(pc.count>0)pc_play(pc.focus>=0?pc.focus:0);
        else pc_open();
        break;
    case PC_LIKE:if(active)toggle_favorite();break;
    case PC_SEEK:if(active&&duration_ms()>0)seek_media((long long)(fraction*duration_ms())-now_ms());break;
    case PC_VOLUME:
        crossfade_volume=(int)(fraction*100+.5f);
        if(player&&p_libvlc_audio_set_volume)libvlc_audio_set_volume(player,crossfade_volume);
        break;
    }
}
static bool pc_event(SDL_Event *e) {
    if(hold_locked||kp_pin_modal_mode||kp_hw_screen_off)return false;
    if(pc_background_key(e))return true;
    if(e->type==SDL_MOUSEMOTION||e->type==SDL_MOUSEBUTTONDOWN||
       e->type==SDL_MOUSEWHEEL||e->type==SDL_KEYDOWN){
        ss_touch_activity();
        ui_anim_kick(160);
    }
    if(e->type==SDL_KEYDOWN && e->key.keysym.sym==SDLK_F9 && mode==3 && !chat_open && !kp_pin_modal_mode){
        if(!e->key.repeat)pc_switch();
        return true;
    }
    if(e->type==SDL_MOUSEBUTTONUP&&sound_drag>=0){sound_drag=-1;sound_store();}
    bool in_video=video_desktop_active();
    if(in_video&&video_event(e))return true;
    if(!in_video&&!pc_visible()){
        pc_input(false);pc.dragging=false;
        if(e->type==SDL_MOUSEBUTTONDOWN&&e->button.button==SDL_BUTTON_RIGHT){
            key(SDLK_BACKSPACE,false);return true;
        }
        if(pc.enabled&&e->type==SDL_MOUSEBUTTONDOWN&&e->button.button==SDL_BUTTON_LEFT&&
           active&&(mode==1||mode==4)){toggle_pause();return true;}
        return false;
    }
    if(e->type==SDL_MOUSEBUTTONUP)pc.dragging=false;
    if(e->type==SDL_WINDOWEVENT){
        if(e->window.event==SDL_WINDOWEVENT_LEAVE)pc.mx=pc.my=-1;
        if(e->window.event==SDL_WINDOWEVENT_SIZE_CHANGED)pc.nhit=0;
        return false;
    }
    if(e->type==SDL_MOUSEMOTION||e->type==SDL_MOUSEBUTTONDOWN){
        bool click=e->type==SDL_MOUSEBUTTONDOWN;
        pc.mx=(int)((long long)(click?e->button.x:e->motion.x)*pc.w/dev_w);
        pc.my=(int)((long long)(click?e->button.y:e->motion.y)*pc.h/dev_h);
        if(!click&&sound_drag>=0){
            if(!(e->motion.state&SDL_BUTTON_LMASK))sound_drag=-1;
            else sound_slider(pc.mx,pc.my);
            return true;
        }
        if(!click&&pc.dragging){
            if(!(e->motion.state&SDL_BUTTON_LMASK))pc.dragging=false;
            else pc_action(PC_VOLUME,SDL_max(0.f,SDL_min(1.f,(pc.mx-pc.w+150)/89.f)));
        }
        if(click && e->button.button==SDL_BUTTON_RIGHT){desktop_page(PC_HOME);return true;}
        if(click && e->button.button==SDL_BUTTON_LEFT){
            for(int i=pc.nhit-1;i>=0;i--){
                SDL_Rect r=pc.hits[i].r;
                if(pc_inside(r)){
                    pc.dragging=pc.hits[i].id==PC_VOLUME;
                    pc_action(pc.hits[i].id,(float)(pc.mx-r.x)/(r.w>1?r.w-1:1));return true;
                }
            }
            if(in_video)toggle_pause();
            pc_input(false);
        }
        return true;
    }
    if(e->type==SDL_MOUSEWHEEL){
        int step=e->wheel.y*(e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1:1);
        pc.scroll-=step*3;pc.focus=-1;return true;
    }
    if(e->type==SDL_TEXTINPUT&&pc.typing){
        if(strlen(pc.query)+strlen(e->text.text)<sizeof pc.query)strcat(pc.query,e->text.text);
        pc.scroll=0;pc.focus=-1;return true;
    }
    if(e->type!=SDL_KEYDOWN)return false;
    SDL_Keycode k=e->key.keysym.sym;
    if(k==SDLK_j&&(e->key.keysym.mod&KMOD_CTRL)){pc_action(PC_QUEUE,0);return true;}
    if(pc.page==PC_QUEUE&&(e->key.keysym.mod&KMOD_CTRL)&&(k==SDLK_s||k==SDLK_o)){
        if(!e->key.repeat)pc_queue_dialog(k==SDLK_s);
        return true;
    }
    if(pc.page==PC_QUEUE&&pc_queue_key(k,e->key.keysym.mod))return true;
    if(k==SDLK_l&&(e->key.keysym.mod&KMOD_CTRL)){desktop_page(PC_FOLDERS);return true;}
    if(k==SDLK_F11){if(!e->key.repeat)video_action(PC_FULL);return true;}
    if(k==SDLK_F4&&!(e->key.keysym.mod&KMOD_ALT)){desktop_page(PC_SOUND);return true;}
    if(k==SDLK_ESCAPE){if(pc.typing||pc.query[0])pc_action(PC_CLEAR,0);else desktop_page(PC_HOME);return true;}
    if(k==SDLK_o&&(e->key.keysym.mod&KMOD_CTRL)){pc_action(PC_OPEN,0);return true;}
    if(k==SDLK_f && (e->key.keysym.mod&KMOD_CTRL)){pc_action(PC_FIND,0);return true;}
    if(pc.typing){
        if(k==SDLK_BACKSPACE && *pc.query){
            size_t i=strlen(pc.query)-1;
            while(i&&((unsigned char)pc.query[i]&192)==128)i--;
            pc.query[i]=0;pc.focus=-1;pc.scroll=0;
        }
        if(k!=SDLK_RETURN&&k!=SDLK_DOWN&&k!=SDLK_UP)return true;
        pc_input(false);
    }
    if((pc.page==PC_MUSIC||pc.page==PC_VIDEO)&&k>=SDLK_1&&k<=SDLK_5){
        pc_action(PC_FILTER+k-SDLK_1,0);return true;
    }
    if(k==SDLK_UP||k==SDLK_DOWN){
        pc.focus+=k==SDLK_UP?-1:1;
        if(pc.focus>=pc.count)pc.focus=pc.count-1;
        if(pc.focus<0&&pc.count)pc.focus=0;
        if(pc.focus<pc.scroll)pc.scroll=pc.focus;
        if(pc.focus>=pc.scroll+pc.slots)pc.scroll=pc.focus-pc.slots+1;
    }else if(k==SDLK_LEFT||k==SDLK_RIGHT)desktop_page((pc.page+(k==SDLK_LEFT?5:1))%6);
    else if(k==SDLK_RETURN||k==SDLK_x){if(pc.page<=PC_FAV)pc_play(pc.focus<0?0:pc.focus);}
    else if(k==SDLK_BACKSPACE||k==SDLK_z)desktop_page(PC_HOME);
    else if(k==SDLK_s||k==SDLK_m)desktop_page(PC_SETTINGS);
    else if(k==SDLK_SPACE||k==SDLK_TAB)pc_action(PC_PLAY,0);
    else if(k==SDLK_q||k==SDLK_e)pc_action(k==SDLK_q?PC_PREV:PC_NEXT,0);
    else if(k==SDLK_F5)pc_action(PC_SCAN,0);

    return true;
}

static void pc_glyph(int id,int x,int y,SDL_Color c){
    if(id==PC_HOME){
        for(int i=0;i<4;i++)rounded(x+(i%2)*11,y+(i/2)*11,8,8,2,c);
    }else if(id==PC_FAV)kp_sprite_tinted(KP_SPR_CONTROLS,KP_HEART_ON,x-2,y-2,24,24,c);
    else if(id==PC_SETTINGS||id==PC_SOUND){
        for(int i=0;i<3;i++){
            rect(x,y+2+i*7,20,2,c);fill_circle(x+(i==1?14:6),y+3+i*7,3,c);
        }
    }else if(id==PC_CONSOLE){
        rounded_outline(x,y+1,21,15,3,c);rect(x+9,y+16,3,3,c);rect(x+5,y+19,12,2,c);
    }else icon(id==PC_VIDEO?1:id==PC_MUSIC?0:2,x,y,20,c);
}
static void pc_button(int id,const char *name,int x,int y,int w,bool primary){
    bool hot=pc_hit(id,x,y,w,36);
    SDL_Color c=primary?pc_green:pc_panel;
    rounded(x,y,w,36,10,hot?mix(c,pc_white,.14f):c);
    centered(name,x,y+9,w,16,primary?pc_bg:pc_white);
}
static void pc_sidebar(void){
    int w=pc.side;
    bool wide=w>80;
    rect(0,0,w,pc.h,pc_base);
    rect(w-1,0,1,pc.h,pc_border);
    if(wide)label("Menu",24,24,21,pc_white,w-65);
    int hx=wide?w-38:18;
    bool hot=pc_hit(PC_COLLAPSE,hx,19,34,34);
    if(hot)rounded(hx,19,34,34,8,pc_hover);
    for(int i=-1;i<=1;i++)rounded(hx+8,35+i*6,18,2,1,pc_sub);
    if(wide)label("BIBLIOTECA",24,78,13,pc_sub,w-36);
    else rect(20,93,w-40,1,pc_border);
    for(int i=0;i<8;i++){
        int id=i==7?PC_SOUND:i<6?i:PC_CONSOLE;
        if(i==7&&pc.h<590)continue;
        int y=i==7?346:i<5?106+i*48:pc.h-184+(i-5)*46;
        bool hover=pc_hit(id,12,y,w-24,41),on=pc.page==id||((pc.page==PC_FOLDERS||pc.page==PC_BACKGROUND)&&id==PC_SETTINGS);
        if(hover||on)rounded(12,y,w-24,41,9,on?(SDL_Color){23,61,48,255}:pc_hover);
        SDL_Color c=on?pc_green:hover?pc_white:pc_sub;
        pc_glyph(id,wide?25:w/2-10,y+10,c);
        if(wide)label(i==7?"Som e vídeo":i==6?"Modo console":pc_titles[i],57,y+10,18,c,w-68);
    }
}
static void pc_search(int right,int y,int width){
    int x=right-width;
    bool hot=pc_hit(PC_FIND,x,y,width,40);
    rounded(x,y,width,40,12,hot?pc_hover:pc_panel);
    if(pc.typing)rounded_outline(x,y,width,40,12,pc_green);
    ring(x+19,y+18,7,5,pc_sub);
    color(pc_sub);
    for(int i=0;i<2;i++)SDL_RenderDrawLine(renderer,x+24+i,y+23,x+29+i,y+28);
    label(pc.query[0]?pc.query:pc.typing?"Digite para buscar":"Buscar na biblioteca",x+40,y+11,16,
        pc.query[0]?pc_white:pc_sub,width-92);
    if(pc.query[0]){
        bool hover=pc_hit(PC_CLEAR,right-36,y+3,32,34);
        centered("×",right-36,y+6,32,23,hover?pc_green:pc_white);
    }else if(!pc.typing)label("Ctrl F",right-45,y+12,13,pc_sub,42);
}
static void pc_hero(int x,int y,int w,int h){
    SDL_Color top={21,76,67,255},bottom={16,42,46,255};
    rounded_gradient(x,y,w,h,18,top,bottom);
    int r=h*42/100, cx=x+w-w/5,cy=y+h/2;
    for(int j=0;j<30;j++){

        int xp=0,yp=0;
        for(int i=0;i<=86;i++){
            double t=(double)i/86;
            int a=x+w*42/100+(int)((w*.58-2)*t);
            int b=cy+(int)(h*(.16*sin(t*7+j*.042)+.095*cos(t*11+j*.075)+.011*(j-15)));
            if(i){
                color((SDL_Color){80,239,172,(Uint8)((30+j*2)*SDL_min(1.0,SDL_min(t,1-t)*6))});
                SDL_RenderDrawLine(renderer,xp,yp,a,b);
            }
            xp=a;yp=b;
        }
    }
    fill_circle(cx+5,cy+5,r+3,(SDL_Color){5,20,24,155});
    vinyl(cx,cy,r,active&&!paused);
    fill_circle(cx,cy,r/3,pc_green);
    centered("K",cx-r/3,cy-r/5,2*r/3,r*36/100,pc_bg);
    time_t t=time(NULL);struct tm *tm=localtime(&t);
    int hour=tm?tm->tm_hour:12;
    int inset=h<155?18:25;
    label("K PLAYER   /   DESKTOP",x+inset,y+inset-1,14,pc_green,w/2);
    label(hour<12?"Bom dia!":hour<18?"Boa tarde!":"Boa noite!",x+inset,y+inset+20,h<155?32:40,pc_white,w/2);
    if(h>=170)label("Sua biblioteca, no seu computador.",x+inset,y+inset+66,17,pc_sub,w/2);
    pc_button(PC_OPEN,"Abrir arquivo",x+inset,y+h-inset-36,128,true);
    pc_button(PC_SCAN,pc.scanning?"Buscando…":"Atualizar",x+inset+138,y+h-inset-36,106,false);
}
static void pc_cards(int x,int y,int w){
    SDL_Color tones[]={pc_green,{140,176,255,255},{255,148,170,255}};
    int cw=(w-24)/3;
    for(int i=0;i<3;i++){
        int a=x+i*(cw+12);
        bool hot=pc_hit(i+1,a,y,cw,74);
        rounded(a,y,cw,74,12,hot?pc_hover:pc_panel);
        if(hot)rounded_outline(a,y,cw,74,12,tones[i]);
        rounded(a+13,y+16,42,42,11,mix(pc_panel,tones[i],.13f));
        pc_glyph(i+1,a+24,y+27,tones[i]);
        label(pc_titles[i+1],a+68,y+14,19,pc_white,cw-75);
        int n=pc.counts[i+1];char text[48];
        snprintf(text,sizeof text,"%d %s",n,n==1?"arquivo":"arquivos");
        label(text,a+68,y+39,15,pc_sub,cw-75);
    }
}
static void pc_filters(int x,int y,int w){
    bool music=pc.page==PC_MUSIC;
    const char *names[]={music?"Todas":"Todos","Recentes",music?"Mais tocadas":"Mais vistos",
        music?"Não tocadas":"Não vistos","Possíveis cópias"};
    const int edges[]={0,14,32,54,75,100};
    for(int i=0;i<5;i++){
        int left=x+w*edges[i]/100,width=w*edges[i+1]/100+x-left-5;
        bool selected=i==pc.filter,hot=pc_hit(PC_FILTER+i,left,y,width,34);
        rounded(left,y,width,34,10,selected?pc_green:hot?pc_hover:pc_panel);
        centered(names[i],left,y+9,width,w<660?13:15,selected?pc_bg:pc_white);
    }
}
static void pc_rows(int x,int y,int w,int bottom){
    const char *title=pc.query[0]?"Resultados":pc.page==PC_HOME?"Na sua biblioteca":"Arquivos locais";
    label(title,x,y,21,pc_white,w-265);
    bool order_hot=pc_hit(fixed_order()?PC_PLAY_ALL:PC_SORT,x+w-248,y-4,142,30);
    rounded(x+w-248,y-4,142,30,8,order_hot?pc_hover:pc_panel);
    char order[48];snprintf(order,sizeof order,"Ordenar · %s",pc_order[pc_sort]);
    label(fixed_order()?"Tocar tudo":order,x+w-238,y+2,15,pc_green,124);
    char count[48];
    snprintf(count,sizeof count,"%d %s",pc.count,pc.count==1?"item":"itens");
    label(count,x+w-measure(count,15),y+3,15,pc_sub,100);
    y+=34;
    pc.slots=(bottom-y)/50;
    if(pc.slots<1)pc.slots=1;
    int limit=pc.count-pc.slots;
    if(pc.scroll>limit)pc.scroll=limit;
    if(pc.scroll<0)pc.scroll=0;
    if(pc.focus>=pc.count)pc.focus=-1;
    if(!pc.count){
        bool hot=pc_hit(PC_OPEN,x,y,w,bottom-y);
        rounded(x,y,w,bottom-y,13,hot?pc_hover:pc_base);
        int cy=y+(bottom-y)/2;
        const char *msg=pc.scanning?"Buscando arquivos…":pc.query[0]?"Nenhum resultado":pc.filter==PC_COPIES?"Nenhuma possível cópia":pc.filter?"Lista vazia":pc.page==PC_FAV?"Ainda não há favoritos":"Arraste uma música ou um vídeo aqui";
        centered(msg,x,cy-22,w,19,pc_white);
        centered("Abrir arquivo  ·  Ctrl O",x,cy+6,w,16,pc_green);
        return;
    }
    for(int i=0;i<pc.slots && i+pc.scroll<pc.count;i++){
        int k=i+pc.scroll,b=y+i*50;
        Item *it=&cached_media[pc.ids[k]];
        bool audio=audio_file(it->name);
        bool hot=pc_hit(PC_ROW+k,x,b,w-49,47);
        bool add=pc_hit(PC_APPEND+k,x+w-46,b+6,34,34);
        bool playing=active&&!strcmp(current_path,it->path);
        if(hot||k==pc.focus||playing)rounded(x,b,w-8,47,9,playing?(SDL_Color){18,46,40,255}:pc_hover);
        else rect(x+8,b+47,w-20,1,pc_border);
        rounded(x+w-46,b+6,34,34,9,add?pc_green:pc_panel);
        rect(x+w-36,b+22,14,2,add?pc_bg:pc_white);
        rect(x+w-30,b+16,2,14,add?pc_bg:pc_white);
        rounded(x+8,b+5,36,36,8,pc_panel);
        if(hot||playing)transport_icon(x+26,b+23,playing&&!paused?KP_PAUSE:KP_PLAY,pc_green);
        else pc_glyph(audio?PC_MUSIC:PC_VIDEO,x+16,b+13,pc_sub);
        LibraryTags *tags=library_tags?library_tags+pc.ids[k]:NULL;
        char details[840]={0};
        if(tags)for(int j=1;j<5;j++)if(tags->field[j][0]){
            if(*details)strcat(details,"  ·  ");
            strcat(details,tags->field[j]);
        }
        if(pc.filter==PC_COPIES)snprintf(details,sizeof details,"%s",it->path);
        const char *name=pc.filter!=PC_COPIES&&tags&&tags->field[0][0]?tags->field[0]:it->name;
        label(name,x+57,b+(*details?3:12),17,playing?pc_green:pc_white,w-292);
        if(*details)label(details,x+57,b+24,14,pc_sub,w-292);
        if(pc.filter==PC_RECENT||pc.filter==PC_POPULAR){
            PcPlay p=pc_stats[pc.ids[k]];
            FILETIME utc={(DWORD)p.when,(DWORD)(p.when>>32)},local;
            SYSTEMTIME date;
            char info[64];
            snprintf(info,sizeof info,"%u×",p.plays);
            label(info,x+w-220,b+14,15,pc_green,62);
            if(FileTimeToLocalFileTime(&utc,&local)&&FileTimeToSystemTime(&local,&date)){
                snprintf(info,sizeof info,"%02u/%02u %02u:%02u",date.wDay,date.wMonth,date.wHour,date.wMinute);
                label(info,x+w-156,b+14,14,pc_sub,102);
            }
            continue;
        }
        char group[24];
        if(pc.filter==PC_COPIES)snprintf(group,sizeof group,"#%d",tags->group);
        label(pc.filter==PC_COPIES?group:audio?"Áudio":"Vídeo",x+w-220,b+14,15,pc_sub,66);
        char mb[32];snprintf(mb,sizeof mb,"%.1f MB",it->size/(1024.*1024.));
        label(mb,x+w-144,b+14,15,pc_sub,90);
    }
    if(limit>0){
        int h=pc.slots*50-4,thumb=SDL_max(18,h*pc.slots/pc.count);
        rounded(x+w-4,y+(int)((long long)(h-thumb)*pc.scroll/limit),4,thumb,2,pc_sub);
    }
}
static void pc_folders(int x,int y,int w){
    int n=LIB_AUTO+drop_count,slots=SDL_max(1,(pc.h-99-y-58)/54);
    pc.scroll=SDL_max(0,SDL_min(pc.scroll,n-slots));
    char summary[80];
    snprintf(summary,sizeof summary,"%d de %d extras  ·  %s",drop_count,LIB_EXTRA,library_busy()?"Atualizando…":"Arquivos locais");
    label(summary,x,y+9,16,pc_sub,w-190);
    pc_button(PC_ADD,"+ Adicionar pasta",x+w-173,y,173,true);
    y+=54;
    for(int i=pc.scroll;i<n&&i<pc.scroll+slots;i++,y+=54){
        rounded(x,y,w,48,10,pc_panel);
        pc_glyph(PC_FILES,x+14,y+14,pc_green);
        label(library_root(i),x+48,y+14,16,pc_white,w-180);
        if(i<LIB_AUTO)label("Padrão",x+w-95,y+14,15,pc_sub,85);
        else pc_button(PC_REMOVE+i-LIB_AUTO,"Remover",x+w-112,y+6,104,false);
    }
}
static void pc_tools(int x,int y,int w){
    bool files=pc.page==PC_FILES;
    int n=files?FM_QUICK_ROOT_COUNT:8;
    int cw=(w-14)/2;
    const char *labels[]={"Atualizar biblioteca","Abrir arquivo","Opções do player","Modo console  ·  F9","Som e vídeo  ·  F4","Retomar mídia","Pastas da biblioteca","Segundo plano  ·  F6"};
    int actions[]={PC_SCAN,PC_OPEN,PC_OPT,PC_CONSOLE,PC_SOUND,PC_RESUME,PC_FOLDERS,PC_BACKGROUND};
    for(int i=0;i<n;i++){
        int a=x+(i%2)*(cw+14),b=y+(i/2)*83;
        int id=files?PC_DIR+i:actions[i];
        bool hot=pc_hit(id,a,b,cw,70);
        rounded(a,b,cw,70,11,hot?pc_hover:pc_panel);
        pc_glyph(files?PC_FILES:PC_SETTINGS,a+15,b+24,pc_green);
        label(files?fm_quick_roots[i].label:labels[i],a+48,b+(files?12:24),18,pc_white,cw-60);
        if(files)label(fm_quick_roots[i].path,a+48,b+37,14,pc_sub,cw-60);
    }
}
static void pc_footer(void){
    int y=pc.h-84,center=pc.w/2;
    rect(0,y,pc.w,84,pc_base);rect(0,y,pc.w,1,pc_border);
    bool hot=pc_hit(PC_TRACK,12,y+10,pc.w/3-55,64);
    if(active&&cover_texture)SDL_RenderCopy(renderer,cover_texture,NULL,&(SDL_Rect){20,y+17,50,50});
    else vinyl(45,y+42,24,false);
    label(active?media_name:"Nada tocando",82,y+19,17,hot?pc_green:pc_white,pc.w/3-133);
    label(active?(artist[0]?artist:playing_audio?"Áudio":"Vídeo"):"Abrir arquivo",82,y+43,15,pc_sub,pc.w/3-133);
    if(active){
        bool liked=pc_favorite(current_path);
        bool hover=pc_hit(PC_LIKE,pc.w/3-43,y+24,34,36);
        kp_sprite_tinted(KP_SPR_CONTROLS,liked?KP_HEART_ON:KP_HEART,pc.w/3-36,y+32,20,20,
                         liked||hover?pc_green:pc_sub);
    }
    for(int i=-1;i<=1;i++){
        int cx=center+52*i,cy=y+28;
        bool hover=pc_hit(i<0?PC_PREV:i?PC_NEXT:PC_PLAY,cx-20,cy-20,40,40);
        if(!i)fill_circle(cx,cy,hover?20:18,pc_green);
        else if(hover)fill_circle(cx,cy,18,pc_hover);
        transport_icon(cx,cy,i<0?KP_PREV:i?KP_NEXT:active&&!paused?KP_PAUSE:KP_PLAY,i?pc_white:pc_bg);
    }
    long long len=active?duration_ms():0,pos=active?now_ms():0;
    if(pos<0)pos=0;
    int half=pc.w/6-42;
    pc_hit(PC_SEEK,center-half,y+52,2*half,19);
    rounded(center-half,y+60,2*half,4,2,pc_border);
    if(len>0)rounded(center-half,y+60,(int)(2*half*SDL_min(len,pos)/len),4,2,pc_green);
    for(int i=0;i<2;i++){
        long long sec=i?(len>0?len/1000:0):pos/1000;
        char time[32];snprintf(time,sizeof time,"%lld:%02lld",sec/60,sec%60);
        centered(time,i?center+half+4:center-half-52,y+53,48,14,pc_sub);
    }
    int a=pc.w-150;
    int qx=a-111;
    bool qhot=pc_hit(PC_QUEUE,qx,y+24,71,36);
    rounded(qx,y+24,71,36,10,qhot?pc_hover:pc_panel);
    char qtext[24];snprintf(qtext,sizeof qtext,"Fila %d",queue_count);
    centered(qtext,qx,y+33,71,14,pc.page==PC_QUEUE||qhot?pc_green:pc_white);
    kp_sprite_tinted(KP_SPR_CONTROLS,crossfade_volume?KP_VOLUME:KP_MUTE,a-30,y+32,20,20,pc_white);
    bool over=pc_hit(PC_VOLUME,a,y+30,90,24);
    rounded(a,y+40,90,4,2,pc_border);
    int value=SDL_min(100,SDL_max(0,crossfade_volume));
    rounded(a,y+40,90*value/100,4,2,over?pc_green:pc_white);
    fill_circle(a+90*value/100,y+42,5,pc_white);
    char v[12];snprintf(v,sizeof v,"%d",value);
    label(v,a+101,y+33,16,pc_sub,44);
}
#include "player_ui.h"
static void desktop_draw(void) {
    pc.scale=SDL_max(.5f,SDL_min(dev_w/760.f,SDL_min(dev_h/540.f,SDL_max(1.f,SDL_min(dev_w/1120.f,dev_h/720.f)))));
    /* Rasterize on a whole-pixel grid before fitting to a fractional display scale.
       SDL software renderers otherwise leave gaps between one-pixel shape rows. */
    static SDL_Texture *canvas;
    static int cw,ch;
    static int (*target)(SDL_Renderer *,SDL_Texture *);
    if(!target)target=(void*)GetProcAddress(playerSDL,"SDL_SetRenderTarget");
    int scale=(int)ceilf(pc.scale);
    pc.w=(int)(dev_w/pc.scale);pc.h=(int)(dev_h/pc.scale);
    bool offscreen=false;
    SDL_RenderSetLogicalSize(renderer,0,0);
    SDL_RenderSetViewport(renderer,NULL);
    SDL_RenderSetScale(renderer,1,1);
    if(target && (win_bar || fabsf(pc.scale-scale)>.0001f)){
        int width=pc.w*scale,height=pc.h*scale;
        if(!canvas||cw!=width||ch!=height){
            if(canvas)SDL_DestroyTexture(canvas);
            canvas=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,width,height);
            cw=width;ch=height;
        }
        offscreen=canvas&&target(renderer,canvas)==0;
        if(!offscreen){
            scale=SDL_max(1,(int)pc.scale);
            pc.scale=scale;pc.w=dev_w/scale;pc.h=dev_h/scale;
        }
    }
    if(!offscreen && win_bar)SDL_RenderSetViewport(renderer,&(SDL_Rect){0,win_bar,dev_w,dev_h});
    pc.side=pc.collapsed||pc.w<900?72:198;
    pc.nhit=0;
    SDL_RenderSetScale(renderer,scale,scale);
    color(pc_bg);SDL_RenderClear(renderer);
    pc_sidebar();
    int pad=pc.w>1000?32:22,x=pc.side+pad,w=pc.w-x-pad;
    label(pc.page==PC_BACKGROUND?"Segundo plano":pc.page==PC_QUEUE?"Fila de reprodução":pc.page==PC_FOLDERS?"Pastas":pc.page==PC_SOUND?"Som e vídeo":pc_titles[pc.page],x,25,30,pc_white,w/2-10);
    if(pc.page==PC_QUEUE){
        pc_button(PC_IMPORT,"Abrir lista",x+w-252,22,120,false);
        pc_button(PC_EXPORT,"Salvar lista",x+w-124,22,124,queue_count>0);
    }else pc_search(x+w,20,SDL_min(w/2,390));
    int y=81;
    if(pc.page<=PC_FAV){
        pthread_mutex_lock(&media_cache_mutex);
        pc_index();
        pthread_mutex_unlock(&media_cache_mutex);
        if(pc.page==PC_MUSIC||pc.page==PC_VIDEO){pc_filters(x,y,w);y+=52;}
        if(pc.page==PC_HOME && !pc.query[0]){
            int hh=SDL_min(212,SDL_max(134,pc.h/4));
            pc_hero(x,y,w,hh);y+=hh+16;
            pc_cards(x,y,w);y+=96;
        }
        pthread_mutex_lock(&media_cache_mutex);
        if(pc_generation==pc_drawn_generation)pc_rows(x,y,w,pc.h-99);
        pthread_mutex_unlock(&media_cache_mutex);
    }else if(pc.page==PC_BACKGROUND)pc_background_panel(x,y,w);
    else if(pc.page==PC_QUEUE)pc_queue_panel(x,y,w);
    else if(pc.page==PC_SOUND)sound_panel(x,y,w);
    else if(pc.page==PC_FOLDERS)pc_folders(x,y,w);
    else pc_tools(x,y,w);
    pc_footer();
    if(SDL_GetTicks()<note_until&&status_note[0]){
        int width=SDL_min(pc.w-40,measure(status_note,16)+35);
        rounded((pc.w-width)/2,pc.h-138,width,40,10,pc_hover);
        centered(status_note,(pc.w-width)/2,pc.h-127,width,16,pc_white);
    }
    SDL_RenderSetScale(renderer,1,1);
    if(offscreen){
        target(renderer,NULL);
        SDL_RenderSetViewport(renderer,NULL);
        SDL_RenderSetScale(renderer,1,1);
        SDL_RenderCopy(renderer,canvas,NULL,&(SDL_Rect){0,win_bar,dev_w,dev_h});
    }
    if(display_adaptive_active)begin_ui_pass();
    else SDL_RenderSetLogicalSize(renderer,W,H);
}

/* Exercise the rendered hit areas at the current window scale, without playing user files. */
static bool desktop_check(int frame){
    SDL_Event e={0};
    if(frame==0){
        SDL_Point drag={90,18},corner={1,1};
        if(win_bar!=38 || !(PC_SDL(SDL_GetWindowFlags)(window)&SDL_WINDOW_BORDERLESS) ||
           frame_test(window,&drag,NULL)!=SDL_HITTEST_DRAGGABLE ||
           frame_test(window,&corner,NULL)!=SDL_HITTEST_RESIZE_TOPLEFT)return false;
        for(int j=0;j<3;j++)
            if(frame_action_at(dev_w-120+j*48,18,dev_w)!=j)return false;
    }
    if(frame==1){
        e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F4;
        return pc_event(&e)&&pc.page==PC_SOUND;
    }
    if(frame==4){
        int bands=0;
        for(int i=0;i<pc.nhit;i++)if(pc.hits[i].id>=PC_BAND&&pc.hits[i].id<=PC_BAND+10)bands++;
        desktop_page(PC_HOME);
        return bands==11;
    }
    if(frame==5||frame==7||frame==11||frame==15){
        int wanted=frame==5?PC_VIDEO:frame==7?PC_FIND:frame==11?PC_HOME:PC_SETTINGS;
        for(int i=0;i<pc.nhit;i++){
            if(pc.hits[i].id!=wanted)continue;
            SDL_Rect r=pc.hits[i].r;
            e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;
            e.button.x=(int)((r.x+r.w/2)*pc.scale);
            e.button.y=(int)((r.y+r.h/2)*pc.scale);
            if(!pc_event(&e))return false;
            return wanted==PC_FIND?pc.typing:pc.page==wanted;
        }
        return false;
    }
    if(frame==6){
        int buttons=0;
        for(int i=0;i<pc.nhit;i++)if(pc.hits[i].id>=PC_FILTER&&pc.hits[i].id<PC_PLAY_ALL)buttons++;
        e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_2;
        return buttons==5&&pc_event(&e)&&pc.filter==PC_RECENT;
    }
    if(frame==8){
        e.type=SDL_TEXTINPUT;strcpy(e.text.text,"video");
        return pc_event(&e)&&pc_match("Vídeo.mp4")&&!pc_match("Faixa.flac");
    }
    if(frame==10){
        e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_j;e.key.keysym.mod=KMOD_CTRL;
        if(!pc_event(&e)||pc.page!=PC_QUEUE||queue_count||active)return false;
        const char *samples[]={"01 - Amanhecer.mp3","02 - Estrada de casa.flac","03 - Horizonte.wav"};
        for(int i=0;i<3;i++){
            char *path=strdup(samples[i]);
            if(!path)return false;
            queue_paths[queue_count++]=path;
        }
        return true;
    }
    if(frame==11){
        int rows=0,buttons=0;
        for(int i=0;i<pc.nhit;i++){
            int id=pc.hits[i].id;
            if(id>=PC_START&&id<PC_RAISE)rows++;
            if(id==PC_IMPORT||id==PC_EXPORT)buttons++;
        }
        if(buttons!=2)return false;
        clear_queue();
        if(rows!=3)return false;
    }
    if(frame==9){
        e.type=SDL_MOUSEWHEEL;e.wheel.y=-1;
        return pc_event(&e)&&pc.scroll==3;
    }
    if(frame==12){
        e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F6;
        return pc_event(&e)&&pc.page==PC_BACKGROUND;
    }
    if(frame==13){
        int controls=0;
        for(int i=0;i<pc.nhit;i++)if(pc.hits[i].id>=PC_HIDE)controls++;
        pc_action(PC_TIMER+2,0);
        return controls==10&&sleep_choice==2;
    }
    if(frame==14){
        pc_action(PC_TIMER,0);desktop_page(PC_HOME);
        return !sleep_choice;
    }
    if(frame==16){
        e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_l;e.key.keysym.mod=KMOD_CTRL;
        return pc_event(&e)&&pc.page==PC_FOLDERS;
    }
    if(frame==17){
        bool add=false;
        for(int i=0;i<pc.nhit;i++)if(pc.hits[i].id==PC_ADD)add=true;
        if(!add)return false;
        desktop_page(PC_HOME);
    }
    if(frame==18||frame==20){
        e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F9;
        return pc_event(&e)&&pc.enabled==(frame==20);
    }
    if(frame==25)key(SDLK_m,false);
    if(frame==35){
        if(mode!=2)return false;
        key(SDLK_BACKSPACE,false);
    }
    if(frame==45){
        if(!pc_visible()||!player)return false;
        running=0;
    }
    return true;
}
