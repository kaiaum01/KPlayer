/* UTF-8 playlists for local files. Only replace the active queue after parsing. */
enum { PC_IMPORT=56, PC_EXPORT };
static bool pc_queue_write(FILE *f,bool session){
    if(!f)return false;
    fputs("#EXTM3U\n",f);
    for(int i=0;i<queue_count;i++){
        if(session&&i==queue_index)fputs("#KPLAYER-CURRENT\n",f);
        fprintf(f,"%s\n",queue_paths[i]);
    }
    bool ok=!ferror(f);
    return fclose(f)==0&&ok;
}
static bool pc_session_save(void){
    if(!pc_queue_write(fopen("desktop-queue.tmp","wb"),true))return false;
    return rename("desktop-queue.tmp","desktop-queue.m3u8")==0;
}
static bool pc_queue_read(const char *filename,bool session){
    FILE *f=fopen(filename,"rb");
    if(!f)return false;
    char base[PATH_MAX],line[PATH_MAX+4],full[PATH_MAX];
    DWORD needed=GetFullPathNameA(filename,sizeof base,base,NULL);
    if(!needed||needed>=sizeof base){
        fclose(f);return false;
    }
    win_slashes(base);
    char *slash=strrchr(base,'/');
    if(!slash){fclose(f);return false;}
    slash[1]=0;
    char *paths[MAX_FILES];
    int n=0,index=0,skipped=0;
    bool failed=false;
    long long size=_fseeki64(f,0,SEEK_END)?-1:_ftelli64(f);
    if(size<0||size>(long long)MAX_FILES*(PATH_MAX+64)){fclose(f);return false;}
    rewind(f);
    while(n<MAX_FILES&&fgets(line,sizeof line,f)){
        if(!strchr(line,'\n')&&!feof(f)){
            int c;while((c=fgetc(f))!=EOF&&c!='\n'){}
            skipped++;continue;
        }
        line[strcspn(line,"\r\n")]=0;
        char *p=line;
        if(!strncmp(p,"\xef\xbb\xbf",3))p+=3;
        while(*p==' '||*p=='\t')p++;
        if(session&&!strcmp(p,"#KPLAYER-CURRENT"))index=n;
        if(!*p||*p=='#')continue;
        win_slashes(p);
        bool absolute=isalpha((unsigned char)p[0])&&p[1]==':'&&p[2]=='/';
        if(*p=='/'||strchr(p+(absolute?2:0),':')||!supported(p)||
           (n&&audio_file(paths[0])!=audio_file(p))){skipped++;continue;}
        char candidate[PATH_MAX];
        int len=snprintf(candidate,sizeof candidate,"%s%s",absolute?"":base,p);
        if(len<0||len>=(int)sizeof candidate){skipped++;continue;}
        DWORD length=GetFullPathNameA(candidate,sizeof full,full,NULL);
        if(!length||length>=sizeof full){skipped++;continue;}
        DWORD attr=GetFileAttributesA(full);
        if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_DIRECTORY)){skipped++;continue;}
        win_slashes(full);
        paths[n]=strdup(full);
        if(!paths[n]){failed=true;break;}
        n++;
    }
    failed=failed||ferror(f);
    fclose(f);
    if(failed||!n){
        for(int i=0;i<n;i++)free(paths[i]);
        return false;
    }
    if(!session&&active)stop_media();
    clear_queue();
    memcpy(queue_paths,paths,n*sizeof *paths);
    queue_count=n;
    queue_selected=queue_index=SDL_min(index,n-1);
    if(skipped)notify("Itens indisponíveis ou incompatíveis foram ignorados");
    return true;
}
static void pc_queue_dialog(bool save){
    if(save&&!queue_count){notify("Adicione itens à fila antes de salvar");return;}
    WCHAR file[PATH_MAX]={0};
    OPENFILENAMEW dlg={0};
    dlg.lStructSize=sizeof dlg;
    dlg.lpstrFile=file;dlg.nMaxFile=PATH_MAX;
    dlg.lpstrFilter=save?L"Playlist UTF-8\0*.m3u8\0":L"Playlists locais\0*.m3u8;*.m3u\0";
    dlg.lpstrDefExt=L"m3u8";
    dlg.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(!(save?GetSaveFileNameW(&dlg):GetOpenFileNameW(&dlg)))return;
    char path[PATH_MAX];
    if(!WideCharToMultiByte(CP_UTF8,0,file,-1,path,sizeof path,NULL,NULL)||!playlist_file(path)){
        notify("Selecione uma playlist M3U ou M3U8");return;
    }
    if(save){
        notify(pc_queue_write(fopen(path,"wb"),false)?"Playlist salva":"Erro ao salvar a playlist");
    }else if(pc_queue_read(path,false)){
        pc_queue_action(PC_QUEUE);
    }else notify("Nenhum arquivo local compatível na playlist");
}
