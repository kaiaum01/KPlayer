#include <commdlg.h>
/* Win64 media preferences shared by the active player and the crossfade player. */
#define WIN_VLC(fn) ((__typeof__(&fn))GetProcAddress(playerVLC,#fn))
static struct {
    int gain[10],preamp,device,n;
    char devices[32][512],names[32][160],selected[512];
    bool enabled,hw;
} dsp={.hw=true,.enabled=true};
void spectrum_close(void);
int spectrum_read(const char *,long long,float *);

static void sound_store(void) {
    FILE *f=fopen("desktop-audio.tmp","w");
    if(!f)return;
    fprintf(f,"%d %d %d %d %d\n",dsp.enabled,dsp.hw,crossfade_volume,audio_crossfade_sec,dsp.preamp);
    for(int i=0;i<10;i++)fprintf(f,"%d ",dsp.gain[i]);
    fprintf(f,"\n%s\n",dsp.selected);
    if(!fclose(f))MoveFileExA("desktop-audio.tmp","desktop-audio.cfg",MOVEFILE_REPLACE_EXISTING);
}
static void sound_load(void) {
    FILE *f=fopen("desktop-audio.cfg","r");
    if(!f)return;
    int on,hw,vol,fade,pre,values[10];
    bool ok=fscanf(f,"%d%d%d%d%d",&on,&hw,&vol,&fade,&pre)==5;
    for(int i=0;i<10&&ok;i++)
        ok=fscanf(f,"%d",values+i)==1&&values[i]>=-12&&values[i]<=12;
    if(ok&&vol>=0&&vol<=100&&fade>=0&&fade<=10&&pre>=-12&&pre<=12){
        dsp.enabled=on!=0;dsp.hw=hw!=0;crossfade_volume=vol;
        audio_crossfade_sec=fade;dsp.preamp=pre;
        memcpy(dsp.gain,values,sizeof values);
        char line[32];if(fgets(line,sizeof line,f)&&fgets(dsp.selected,sizeof dsp.selected,f))
            dsp.selected[strcspn(dsp.selected,"\r\n")]=0;
    }
    fclose(f);
}
static void sound_devices(void) {
    dsp.n=1;dsp.device=0;
    strcpy(dsp.names[0],"Padrão do Windows");
    if(!player||!playerVLC)return;
    __auto_type enumerate=WIN_VLC(libvlc_audio_output_device_enum);
    __auto_type release=WIN_VLC(libvlc_audio_output_device_list_release);
    if(!enumerate||!release)return;
    libvlc_audio_output_device_t *list=enumerate(player);
    for(libvlc_audio_output_device_t *d=list;d&&dsp.n<32;d=d->p_next){
        if(!d->psz_device||!*d->psz_device||strlen(d->psz_device)>=512)continue;
        int i=dsp.n++;
        strcpy(dsp.devices[i],d->psz_device);
        snprintf(dsp.names[i],160,"%s",d->psz_description?d->psz_description:d->psz_device);
        if(!strcmp(dsp.selected,d->psz_device))dsp.device=i;
    }
    if(list)release(list);
}
static void sound_output(libvlc_media_player_t *mp) {
    if(!mp||!playerVLC)return;
    __auto_type set=WIN_VLC(libvlc_audio_output_device_set);
    if(set)set(mp,NULL,dsp.selected);
}
static bool sound_eq(libvlc_media_player_t *mp) {
    if(!mp||!eq_apply_fn||!eq_release_fn)return false;
    if(!dsp.enabled)return eq_apply_fn(mp,NULL)==0;
    __auto_type make=WIN_VLC(libvlc_audio_equalizer_new);
    __auto_type set=WIN_VLC(libvlc_audio_equalizer_set_amp_at_index);
    __auto_type pre=WIN_VLC(libvlc_audio_equalizer_set_preamp);
    if(!make||!set||!pre)return false;
    libvlc_equalizer_t *eq=make();
    if(!eq)return false;
    bool ok=pre(eq,dsp.preamp)==0;
    for(unsigned i=0;i<10;i++)ok=ok&&set(eq,dsp.gain[i],i)==0;
    ok=ok&&eq_apply_fn(mp,eq)==0;
    eq_release_fn(eq);
    return ok;
}
static void sound_apply(void) {
    if(!sound_eq(player))notify("Equalizador indisponível");
    if(crossfade_player)sound_eq(crossfade_player);
}
static bool subtitle_cpu,subtitle_pause;
static bool win_subtitle(const char *path){
    if(!active||playing_audio||!player||!path||!*path)return false;
    __auto_type add=WIN_VLC(libvlc_media_player_add_slave);
    if(!add)return false;
    char uri[3*PATH_MAX+16];
    strcpy(uri,path[0]=='/'?"file:":"file:///");
    char *out=uri+strlen(uri);
    for(const unsigned char *p=(const unsigned char*)path;*p;p++){
        if(out-uri>(int)sizeof(uri)-4)return false;
        if(*p=='\\')*out++='/';
        else if((*p<128&&isalnum(*p))||strchr("/-._~:",*p))*out++=(char)*p;
        else {snprintf(out,4,"%%%02X",*p);out+=3;}
    }
    *out=0;
    /* VLC 3 cannot blend RGBA onto DX11 vmem frames. Switch only this video. */
    if(!subtitle_cpu && !playing_iptv && !playing_youtube && !playing_news_video){
        if(!p_libvlc_media_player_get_media||!p_libvlc_media_add_option)return false;
        libvlc_media_t *media=p_libvlc_media_player_get_media(player);
        if(!media)return false;
        long long pos=resume_pending_ms>=0?resume_pending_ms:now_ms();
        subtitle_pause=paused;
        libvlc_media_player_stop(player);
        p_libvlc_media_add_option(media,":avcodec-hw=none");
        libvlc_media_player_set_media(player,media);
        libvlc_media_release(media);
        if(libvlc_media_player_play(player)<0){subtitle_pause=false;return false;}
        if(pos>0){resume_pending_ms=pos;resume_deadline=SDL_GetTicks()+15000;}
        libvlc_media_player_set_rate(player,rate);
        subtitle_cpu=true;
    }
    return add(player,libvlc_media_slave_type_subtitle,uri,true)==0;
}
static void win_subtitle_pick(void){
    WCHAR file[PATH_MAX]={0};
    OPENFILENAMEW dlg={0};
    dlg.lStructSize=sizeof dlg;dlg.lpstrFile=file;dlg.nMaxFile=PATH_MAX;
    dlg.lpstrFilter=L"Legendas SRT, ASS e SSA\0*.srt;*.ass;*.ssa\0";
    dlg.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg))return;
    char path[PATH_MAX];
    bool ok=WideCharToMultiByte(CP_UTF8,0,file,-1,path,PATH_MAX,NULL,NULL)&&win_subtitle(path);
    notify(ok?"Legenda adicionada":"Não foi possível adicionar a legenda");
}

/* KPlayer indexes with forward slashes. VLC's Windows path parser needs backslashes. */
static libvlc_media_t *desktop_media_path(libvlc_instance_t *instance,const char *path) {
    char native[PATH_MAX];
    if(!path || strlen(path)>=sizeof native)return NULL;
    strcpy(native,path);
    for(char *p=native;*p;p++)if(*p=='/')*p='\\';
    return p_libvlc_media_new_path(instance,native);
}
#undef libvlc_media_new_path
#define libvlc_media_new_path desktop_media_path
