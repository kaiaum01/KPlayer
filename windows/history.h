/* UI thread only. Separate from the disposable metadata cache. */
typedef struct { unsigned long long key,when; unsigned plays; } PcPlay;
static PcPlay pc_log[MAX_FILES*2];
static int pc_log_count;
static unsigned history_revision;
static uint64_t history_pending;

static int history_pos(uint64_t key){
    int lo=0,hi=pc_log_count;
    while(lo<hi){
        int mid=(lo+hi)/2;
        if(pc_log[mid].key<key)lo=mid+1;else hi=mid;
    }
    return lo;
}
static PcPlay history_get(const char *path){
    uint64_t key=media_hash_path(path);
    int i=history_pos(key);
    return i<pc_log_count&&pc_log[i].key==key?pc_log[i]:(PcPlay){0};
}
static void history_load(void){
    pc_log_count=0;
    history_revision++;
    FILE *f=fopen("desktop-history.tsv","rb");
    if(!f)return;
    char line[128];
    PcPlay p;
    while(pc_log_count<MAX_FILES*2 && fgets(line,sizeof line,f)){
        if(sscanf(line,"%16llx %20llu %10u",&p.key,&p.when,&p.plays)==3 &&
           p.plays && p.when && (!pc_log_count||p.key>pc_log[pc_log_count-1].key))
            pc_log[pc_log_count++]=p;
    }
    fclose(f);
}
static bool history_save(void){
    FILE *f=fopen("desktop-history.tmp","wb");
    if(!f)return false;
    for(int i=0;i<pc_log_count;i++)
        fprintf(f,"%016llx\t%llu\t%u\n",pc_log[i].key,pc_log[i].when,pc_log[i].plays);
    bool ok=!ferror(f);
    if(fclose(f)||!ok)return false;
    return rename("desktop-history.tmp","desktop-history.tsv")==0;
}
static void history_confirm(void){
    uint64_t key=history_pending;
    history_pending=0;
    if(!key||media_hash_path(current_path)!=key)return;
    int i=history_pos(key);
    if(i==pc_log_count||pc_log[i].key!=key){
        if(pc_log_count==MAX_FILES*2){
            int oldest=0;
            for(int j=1;j<pc_log_count;j++)
                if(pc_log[j].when<pc_log[oldest].when)oldest=j;
            pc_log_count--;
            memmove(pc_log+oldest,pc_log+oldest+1,(pc_log_count-oldest)*sizeof(PcPlay));
            i=history_pos(key);
        }
        memmove(pc_log+i+1,pc_log+i,(pc_log_count-i)*sizeof(PcPlay));
        pc_log_count++;
        pc_log[i]=(PcPlay){.key=key};
    }
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    pc_log[i].when=((uint64_t)now.dwHighDateTime<<32)|now.dwLowDateTime;
    if(pc_log[i].plays<UINT_MAX)pc_log[i].plays++;
    history_revision++;
    if(!history_save())notify("Não foi possível salvar o histórico");
}
