/* Only the UI thread changes watches. The scanner snapshots roots under media_cache_mutex. */
enum { LIB_AUTO=sizeof automatic_roots/sizeof *automatic_roots,
       LIB_EXTRA=sizeof drop_roots/sizeof *drop_roots };
static HANDLE library_watch[LIB_AUTO+LIB_EXTRA];
static ULONGLONG library_due;
static const char *library_root(int i){
    return i<LIB_AUTO?automatic_roots[i].path:drop_roots[i-LIB_AUTO];
}
static void library_unwatch(void){
    for(unsigned i=0;i<LIB_AUTO+LIB_EXTRA;i++){
        if(library_watch[i])FindCloseChangeNotification(library_watch[i]);
        library_watch[i]=NULL;
    }
}
static bool library_connect(int i){
    HANDLE h=FindFirstChangeNotificationA(library_root(i),TRUE,
        FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_SIZE);
    if(h==INVALID_HANDLE_VALUE)return false;
    library_watch[i]=h;
    return true;
}
static void library_watch_all(void){
    library_unwatch();
    for(int i=0;i<LIB_AUTO+drop_count;i++)library_connect(i);
}
static bool library_busy(void){
    pthread_mutex_lock(&media_cache_mutex);
    bool busy=media_scan_running;
    pthread_mutex_unlock(&media_cache_mutex);
    return busy;
}
static void library_tick(void){
    static ULONGLONG next,retry;
    ULONGLONG now=GetTickCount64();
    if(now<next)return;
    next=now+250;
    for(int i=0;i<LIB_AUTO+drop_count;i++){
        HANDLE h=library_watch[i];
        if(!h){
            if(now>=retry&&library_connect(i))library_due=now+1000;
            continue;
        }
        DWORD result=WaitForSingleObject(h,0);
        if(result==WAIT_TIMEOUT)continue;
        library_due=now+1000;
        if(result!=WAIT_OBJECT_0||!FindNextChangeNotification(h)){
            FindCloseChangeNotification(h);
            library_watch[i]=NULL;
        }
    }
    if(now>=retry)retry=now+15000;
    if(library_due&&now>=library_due&&!library_busy()){
        library_due=0;
        media_library_start_async(true);
    }
}
static bool library_allowed(const char *path){
    size_t len=strlen(path);
    if(len<3||len>=PATH_MAX||path[1]!=':'||path[2]!='/')return false;
    if(!strncasecmp(win_data,path,len)&&(path[len-1]=='/'||!win_data[len]||win_data[len]=='/'))return false;
    for(int i=0;i<LIB_AUTO+drop_count;i++)if(!strcasecmp(library_root(i),path))return false;
    return true;
}
static void library_init(void){
    FILE *f=fopen("folders.txt","r");
    if(f){
        char line[PATH_MAX+4];
        while(drop_count<LIB_EXTRA&&fgets(line,sizeof line,f)){
            line[strcspn(line,"\r\n")]=0;
            if(library_allowed(line))strcpy(drop_roots[drop_count++],line);
        }
        fclose(f);
    }
    library_watch_all();
}
static bool library_change(const char *add,int remove_index){
    if(add){
        if(drop_count>=LIB_EXTRA){notify("Limite de 16 pastas");return false;}
        if(!library_allowed(add)){notify("Escolha outra pasta local, fora dos dados do KPlayer");return false;}
    }else if(remove_index<0||remove_index>=drop_count)return false;
    FILE *f=fopen("folders.txt.tmp","w");
    bool ok=f!=NULL;
    if(f){
        for(int i=0;i<drop_count;i++)if(i!=remove_index&&fprintf(f,"%s\n",drop_roots[i])<0)ok=false;
        if(add&&fprintf(f,"%s\n",add)<0)ok=false;
        if(fclose(f))ok=false;
    }
    if(!ok||rename("folders.txt.tmp","folders.txt")){
        notify("Falha ao salvar as pastas");return false;
    }
    pthread_mutex_lock(&media_cache_mutex);
    if(add)strcpy(drop_roots[drop_count++],add);
    else{
        drop_count--;
        memmove(drop_roots[remove_index],drop_roots+remove_index+1,(drop_count-remove_index)*sizeof drop_roots[0]);
    }
    bool busy=media_scan_running;
    pthread_mutex_unlock(&media_cache_mutex);
    library_watch_all();
    if(busy)library_due=GetTickCount64()+250;
    else media_library_start_async(true);
    notify(add?"Pasta salva na biblioteca":"Pasta removida da biblioteca");
    return true;
}
static void library_choose(void){
    HRESULT hr=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    BROWSEINFOW bi={0};
    bi.hwndOwner=GetActiveWindow();
    bi.lpszTitle=L"Escolha uma pasta de músicas ou vídeos";
    bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NONEWFOLDERBUTTON|(SUCCEEDED(hr)?BIF_NEWDIALOGSTYLE:0);
    LPITEMIDLIST pidl=SHBrowseForFolderW(&bi);
    if(pidl){
        WCHAR wide[MAX_PATH];
        char utf8[PATH_MAX],path[PATH_MAX];
        if(SHGetPathFromIDListW(pidl,wide)&&WideCharToMultiByte(CP_UTF8,0,wide,-1,utf8,PATH_MAX,NULL,NULL)&&realpath(utf8,path))
            library_change(path,-1);
        else notify("Não foi possível abrir esta pasta");
        CoTaskMemFree(pidl);
    }
    if(SUCCEEDED(hr))CoUninitialize();
}
