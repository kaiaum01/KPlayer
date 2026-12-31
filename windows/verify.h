/* Optional local integration test, built with -DKP_PC_VERIFY only. */
static bool verify_caption(void){
    int pixels=0;
    pthread_mutex_lock(&video.mutex);
    if(video.ready&&video.pixels)
        for(unsigned y=video.height*2/3;y<video.height;y++){
            const unsigned char *p=video.pixels+y*video.pitch;
            for(unsigned x=0;x<video.width;x++,p+=4)if(p[0]>210&&p[1]>210&&p[2]>210)pixels++;
        }
    pthread_mutex_unlock(&video.mutex);
    return pixels>10;
}
/* Stage 5 runs only in a fresh fixture directory with .seed.mp3 and .extra/. */
static int verify_library(int *finished){
    static int step;
    static DWORD started;
    if(!started)started=GetTickCount();
    if(GetTickCount()-started>16000)return 80+step;
    if(library_busy())return 0;
    char path[PATH_MAX];
    if(!realpath(".extra",path))return 70;
    if(step==0){
        /* Queue an edit during a simulated scan, then run the normal poll. */
        pthread_mutex_lock(&media_cache_mutex);
        media_scan_running=true;
        pthread_mutex_unlock(&media_cache_mutex);
        if(drop_count||!library_change(path,-1)||!library_due)return 71;
        pthread_mutex_lock(&media_cache_mutex);
        media_scan_running=false;
        pthread_mutex_unlock(&media_cache_mutex);
        step++;
    }else if(step==1){
        if(library_due)return 0;
        library_unwatch();drop_count=0;library_init();
        if(drop_count!=1||strcmp(drop_roots[0],path)||library_change(path,-1))return 72;
        if(!CopyFileA(".seed.mp3",".extra/sample.mp3",TRUE))return 73;
        step++;
    }else if(step==2&&cached_media_total==1){
        if(!library_tags)return 74;
        desktop_page(PC_MUSIC);
        fprintf(stderr,"tags: %s %s %s %s %s\n",library_tags->field[0],library_tags->field[1],
            library_tags->field[2],library_tags->field[3],library_tags->field[4]);
        const char *terms[]={"Faixa","musico","Disco","Jazz","2025"};
        for(int i=0;i<5;i++){
            strcpy(pc.query,terms[i]);pc_sort=i+1;pc_index();
            if(pc.count!=1)return 90+i;
        }
        pc.query[0]=0;
        if(!CopyFileA(".seed.mp3",".extra/second.mp3",TRUE))return 75;
        if(!CopyFileA(".seed.mp3",".extra/other.mp3",TRUE))return 95;
        FILE *other=fopen(".extra/other.mp3","r+b");
        if(!other)return 96;
        int first=fgetc(other);
        rewind(other);fputc(first^1,other);fclose(other);
        step++;
    }else if(step==3&&cached_media_total==3){
        pc_sort=0;
        pc_action(PC_FILTER+PC_COPIES,0);pc_index();
        if(pc.count!=2)return 76;
        pc_action(PC_PLAY_ALL,0);
        if(queue_count!=2||strcmp(queue_paths[0],current_path))return 97;
        step++;
    }else if(step==4){
        if(!pc_log_count)return 0;
        if(!tray.host)return 116;
        pc_timer_set(1);
        pc_timer_tick(sleep_end);
        if(!paused||sleep_choice||!active)return 117;
        SendMessageW(tray.host,WM_HOTKEY,100,0);
        pc_host_poll(SDL_GetTicks());
        if(paused)return 118;
        pc_hide_window();
        if(!tray.hidden||!active||paused)return 119;
        if(!PostMessageW(tray.host,WM_APP+51,1,WM_LBUTTONUP))return 120;
        step=6;
        return 0;
    }else if(step==6){
        if(tray.hidden||!active||paused)return 121;
        fprintf(stderr,"PASS background, notification icon, transport dispatch and timer\n");
        pc_action(PC_APPEND+1,0);
        if(queue_count!=3)return 101;
        pc_action(PC_QUEUE,0);
        pc_action(PC_LOWER,0);
        if(queue_index!=1||!pc_current(1))return 102;
        if(!pc_session_save())return 107;
        pc_action(PC_DELETE+1,0);
        if(queue_count!=3)return 103;
        pc_action(PC_DELETE,0);
        if(queue_count!=2||!pc_current(0))return 104;
        pc_action(PC_RANDOM,0);pc_action(PC_RANDOM,0);
        for(int i=0;i<3;i++)pc_action(PC_REPEAT,0);
        pc_action(PC_TRIM,0);
        if(queue_count!=1||!pc_current(0))return 105;
        stop_media();
        pc_action(PC_TRIM,0);
        if(queue_count)return 106;
        if(!pc_queue_read("desktop-queue.m3u8",true)||queue_count!=3||queue_index!=1||
           active||!strstr(queue_paths[1],"sample.mp3"))return 108;
        if(!pc_queue_write(fopen("test.m3u8","wb"),false))return 109;
        clear_queue();
        if(!pc_queue_read("test.m3u8",false)||queue_count!=3||queue_index!=0)return 110;
        FILE *list=fopen("test.m3u8","wb");
        if(!list)return 111;
        fputs("#EXTM3U\nhttps://example.invalid/audio.mp3\nabsent.mp3\n",list);
        fclose(list);
        if(pc_queue_read("test.m3u8",false)||queue_count!=3)return 112;
        list=fopen("test.m3u8","ab");
        if(!list)return 113;
        fputs(".extra/sample.mp3\n",list);
        fclose(list);
        if(!pc_queue_read("test.m3u8",false)||queue_count!=1)return 114;
        clear_queue();
        if(!pc_session_save()||pc_queue_read("desktop-queue.m3u8",true))return 115;
        fprintf(stderr,"PASS queue restore, M3U8 round trip, relative paths and invalid lists\n");
        fprintf(stderr,"PASS queue edits, current track protection and trim\n");
        desktop_page(PC_MUSIC);
        history_load();
        pc_action(PC_FILTER+PC_RECENT,0);pc_index();
        if(pc.count!=1||pc_stats[pc.ids[0]].plays!=1)return 98;
        pc_action(PC_FILTER+PC_POPULAR,0);pc_index();
        if(pc.count!=1)return 99;
        pc_action(PC_FILTER+PC_UNPLAYED,0);pc_index();
        if(pc.count!=2||!library_change(NULL,0))return 100;
        fprintf(stderr,"PASS smart lists, playback, queue, history reload and sample comparison\n");
        step=5;
    }else if(step==5){
        if(cached_media_total||drop_count||_access(".extra/sample.mp3",0))return 77;
        fprintf(stderr,"PASS library folders, watches, tags, search and non-destructive removal\n");
        *finished=1;
    }
    return 0;
}
static int verify_media(int stage, int *finished){
    if(stage==5)return verify_library(finished);
    static int phase;
    static uint32_t start;
    static char a[PATH_MAX], b[PATH_MAX], v[PATH_MAX], u[PATH_MAX], sub[PATH_MAX], ass[PATH_MAX];
    if(!start) {
        start=SDL_GetTicks();
        if(!realpath("tone.wav",a)||!realpath("tone.flac",b)||!realpath("video.mp4",v)||
           !realpath("uhd.mp4",u)||!realpath("legenda teste.srt",sub)||!realpath("legend.ass",ass))return 31;
        if(stage==2){
            fprintf(stderr,"saved=%lld\n",kp_wh_find_ms(v,NULL));
            if(kp_wh_find_ms(v,NULL)<5000)return 43;
            play_path(v);phase=6;
        }else{
            kp_wh_loaded=true;kp_wh_count=0;
            float levels[32];float max=0;
            if(!desktop_drop("midias"))return 50;
            if(!spectrum_read(a,100,levels))return 32;
            for(int i=0;i<32;i++)max=fmaxf(max,levels[i]);
            if(max<.1f||!spectrum_read(b,200,levels))return 33;
            dsp.gain[4]=3;
            if(!sound_eq(player))return 34;
            fprintf(stderr,"spectrum+eq OK\n");
            audio_crossfade_sec=0;
            clear_queue();queue_paths[0]=strdup(a);queue_paths[1]=strdup(b);queue_count=2;
            play_path(a);mode=3;desktop_page(PC_SOUND);phase=1;
        }
    }
    if(!active){fprintf(stderr,"stopped phase=%d: %s\n",phase,status_note);return 44;}
    if(SDL_GetTicks()-start>21000){fprintf(stderr,"timeout phase %d, state=%d size=%dx%d time=%lld\n",phase,libvlc_media_player_get_state(player),texture_w,texture_h,now_ms());return 35;}
    if(phase==1&&now_ms()>250){
        if(!active||!playing_audio)return 36;
        pc_action(PC_VOLUME,.55f);
        libvlc_media_player_set_time(player,3100);phase=2;
    }else if(phase==2&&queue_index==1&&now_ms()>300){
        fprintf(stderr,"queue OK\n");
        clear_queue();spectrum_close();play_path(u);phase=3;
    }else if(phase==3&&texture_w==3840&&texture_h==2160){
        fprintf(stderr,"4K OK\n");
        play_path(v);phase=4;
    }else if(phase==4&&texture_w==1920&&texture_h>=1080&&texture_h<=1088&&now_ms()>350){
        if(!win_subtitle(sub))return 37;
        phase=7;
    }else if(phase==7&&now_ms()>1200&&verify_caption()){
        fprintf(stderr,"SRT visible OK\n");
        if(!win_subtitle(ass))return 45;
        phase=8;
    }else if(phase==8&&now_ms()>2100&&verify_caption()){
        pip_toggle();if(!pip.active)return 38;
        fprintf(stderr,"1080p+SRT+ASS+PiP OK\n");
        libvlc_media_player_set_time(player,6800);phase=5;
    }else if(phase==5&&now_ms()>6000){
        pip_toggle();if(pip.active)return 39;
        save_resume();save_resume();
        if(kp_wh_find_ms(v,NULL)<5000)return 40;
        *finished=1;
    }else if(phase==6&&now_ms()>5000&&texture_w){
        fprintf(stderr,"resume OK time=%lld\n",now_ms());*finished=1;
    }
    return 0;
}
