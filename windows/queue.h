/* Desktop actions share the transport queue and keep shuffle flags with each file. */
enum { PC_QUEUE=35, PC_RANDOM, PC_REPEAT, PC_TRIM,
       PC_APPEND=PC_ROW+MAX_FILES, PC_START=PC_APPEND+MAX_FILES,
       PC_RAISE=PC_START+MAX_FILES, PC_LOWER=PC_RAISE+MAX_FILES,
       PC_DELETE=PC_LOWER+MAX_FILES };
static bool pc_current(int i){
    return active&&i>=0&&i<queue_count&&i==queue_index&&!strcmp(queue_paths[i],current_path);
}
static void pc_queue_edit(void){
    crossfade_cancel();
    crossfade_attempted=false;
    pc.nhit=0;
}
static void pc_append(int row){
    if(queue_count>=MAX_FILES){notify("Fila cheia");return;}
    char *copy=NULL;
    pthread_mutex_lock(&media_cache_mutex);
    if(pc_generation==pc_drawn_generation&&row>=0&&row<pc.count)
        copy=strdup(cached_media[pc.ids[row]].path);
    pthread_mutex_unlock(&media_cache_mutex);
    if(!copy)return;
    if(queue_count&&audio_file(queue_paths[0])!=audio_file(copy)){
        free(copy);notify("Separe músicas e vídeos em filas diferentes");return;
    }
    pc_queue_edit();
    if(!queue_count)queue_index=queue_selected=0;
    shuffle_seen[queue_count]=false;
    queue_paths[queue_count++]=copy;
    notify("Adicionado à fila");
}
static void pc_queue_move(int i,int delta){
    int j=i+delta;
    if(i<0||i>=queue_count||j<0||j>=queue_count)return;
    pc_queue_edit();
    char *path=queue_paths[i];queue_paths[i]=queue_paths[j];queue_paths[j]=path;
    bool seen=shuffle_seen[i];shuffle_seen[i]=shuffle_seen[j];shuffle_seen[j]=seen;
    if(queue_index==i)queue_index=j;
    else if(queue_index==j)queue_index=i;
    queue_selected=queue_index;
    pc.focus=j;
}
static void pc_queue_remove(int i){
    if(i<0||i>=queue_count||pc_current(i))return;
    pc_queue_edit();
    free(queue_paths[i]);
    if(shuffle_seen[i])shuffle_seen_count--;
    queue_count--;
    memmove(queue_paths+i,queue_paths+i+1,(queue_count-i)*sizeof *queue_paths);
    memmove(shuffle_seen+i,shuffle_seen+i+1,(queue_count-i)*sizeof *shuffle_seen);
    queue_paths[queue_count]=NULL;shuffle_seen[queue_count]=false;
    if(queue_index>i||queue_index>=queue_count)queue_index=SDL_max(0,queue_index-1);
    queue_selected=queue_index;
    pc.focus=SDL_min(queue_count-1,i);
}
static void pc_queue_action(int id){
    if(id>=PC_DELETE){pc_queue_remove(id-PC_DELETE);return;}
    if(id>=PC_LOWER){pc_queue_move(id-PC_LOWER,1);return;}
    if(id>=PC_RAISE){pc_queue_move(id-PC_RAISE,-1);return;}
    if(id>=PC_START){
        int i=id-PC_START;
        if(i>=queue_count)return;
        pc.focus=i;
        if(pc_current(i)){toggle_pause();return;}
        queue_index=i;
        play_path(queue_paths[i]);
        if(active&&playing_audio)mode=3;
        return;
    }
    if(id>=PC_APPEND){pc_append(id-PC_APPEND);return;}
    if(id==PC_QUEUE){
        desktop_page(PC_QUEUE);
        pc.focus=queue_count?queue_index:-1;
        pc.scroll=SDL_max(0,pc.focus-2);
        return;
    }
    pc_queue_edit();
    if(id==PC_TRIM){
        char *keep=pc_current(queue_index)?queue_paths[queue_index]:NULL;
        if(keep)queue_paths[queue_index]=NULL;
        clear_queue();
        if(keep)queue_paths[queue_count++]=keep;
        pc.focus=keep?0:-1;
        queue_selected=pc.scroll=0;
        return;
    }
    if(id==PC_RANDOM){
        shuffle_enabled=!shuffle_enabled;
        memset(shuffle_seen,0,sizeof shuffle_seen);shuffle_seen_count=0;
    }else if(id==PC_REPEAT){
        repeat_mode=(repeat_mode+1)%3;
        loop_video=repeat_mode==1;
    }
    save_settings();
}
static bool pc_queue_key(SDL_Keycode k,Uint16 mod){
    int i=pc.focus>=0?pc.focus:queue_index;
    if(k==SDLK_UP||k==SDLK_DOWN){
        int d=k==SDLK_UP?-1:1;
        if(mod&KMOD_CTRL)pc_queue_move(i,d);
        else pc.focus=SDL_min(queue_count-1,SDL_max(0,i+d));
    }else if(k==SDLK_DELETE)pc_queue_remove(i);
    else if(k==SDLK_RETURN)pc_queue_action(PC_START+i);
    else return false;
    return true;
}
static void pc_queue_panel(int x,int y,int w){
    const char *repeat[]={"Repetir · não","Repetir · item","Repetir · fila"};
    bool music=!queue_count||audio_file(queue_paths[0]);
    if(music)pc_button(PC_RANDOM,"Aleatório",x,y,114,shuffle_enabled);
    pc_button(PC_REPEAT,repeat[repeat_mode],x+(music?124:0),y,148,repeat_mode!=0);
    if(queue_count)pc_button(PC_TRIM,pc_current(queue_index)?"Manter só atual":"Limpar fila",x+w-158,y,158,false);
    y+=54;
    if(!queue_count){
        centered("Use + em Músicas ou Vídeos para montar a fila",x,y+42,w,18,pc_sub);
        return;
    }
    char summary[96];
    snprintf(summary,sizeof summary,"%d %s   ·   Ctrl + setas para mover",queue_count,queue_count==1?"item":"itens");
    label(summary,x,y,16,pc_sub,w);
    y+=32;
    pc.slots=SDL_max(1,(pc.h-98-y)/52);
    if(pc.focus>=queue_count)pc.focus=queue_count-1;
    if(pc.focus>=0)pc.scroll=SDL_min(pc.focus,SDL_max(pc.scroll,pc.focus-pc.slots+1));
    pc.scroll=SDL_max(0,SDL_min(pc.scroll,queue_count-pc.slots));
    for(int i=pc.scroll;i<queue_count&&i<pc.scroll+pc.slots;i++,y+=52){
        bool current=pc_current(i),hot=pc_hit(PC_START+i,x,y,w-144,46);
        if(hot||current||i==pc.focus)rounded(x,y,w-144,46,9,current?(SDL_Color){18,46,40,255}:pc_hover);
        const char *name=queue_paths[i];
        for(const char *p=name;*p;p++)if(*p=='/'||*p=='\\')name=p+1;
        char num[16];snprintf(num,sizeof num,"%d",i+1);
        if(current)transport_icon(x+23,y+23,paused?KP_PLAY:KP_PAUSE,pc_green);
        else centered(num,x,y+14,46,15,pc_sub);
        label(name,x+48,y+13,17,current?pc_green:pc_white,w-200);
        for(int j=0;j<3;j++){
            if((j==0&&!i)||(j==1&&i==queue_count-1)||(j==2&&current))continue;
            int a=x+w-135+j*46;
            bool over=pc_hit((j==0?PC_RAISE:j==1?PC_LOWER:PC_DELETE)+i,a,y+5,40,36);
            rounded(a,y+5,40,36,9,over?pc_hover:pc_panel);
            SDL_Color c=over?pc_green:pc_white;
            if(j==2)centered("×",a,y+10,40,22,c);
            else for(int k=0;k<7;k++){
                int b=y+20+(j?6-k:k);
                rect(a+19-k,b,3,2,c);rect(a+19+k,b,3,2,c);
            }
        }
    }
}
