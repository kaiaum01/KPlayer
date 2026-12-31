/* Read only size collisions. A sample is a hint, never proof of equality. */
typedef struct { long long size; uint64_t hash; int index; } PcSample;
static int sample_compare(const void *a,const void *b){
    const PcSample *x=a,*y=b;
    if(x->size!=y->size)return x->size<y->size?-1:1;
    return (x->hash>y->hash)-(x->hash<y->hash);
}
static uint64_t sample_file(const char *path,long long size){
    unsigned char buf[8192];
    if(size<(long long)sizeof buf)return 0;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    uint64_t h=14695981039346656037ULL;
    long long end=size-sizeof buf;
    if(_fseeki64(f,0,SEEK_END)||_ftelli64(f)!=size)h=0;
    for(int k=0;h&&k<3;k++){
        if(_fseeki64(f,k==2?end:k*(end/2),SEEK_SET)||fread(buf,1,sizeof buf,f)!=sizeof buf){
            h=0;break;
        }
        for(size_t j=0;j<sizeof buf;j++)h=(h^buf[j])*1099511628211ULL;
    }
    fclose(f);
    return h;
}
static void library_duplicates(Item *items,LibraryTags *tags,int n){
    if(n<2||scan_cancelled||!running)return;
    PcSample *v=calloc(n,sizeof *v);
    if(!v)return;
    for(int i=0;i<n;i++){v[i].size=items[i].size;v[i].index=i;}
    qsort(v,n,sizeof *v,sample_compare);
    int group=0;
    for(int start=0,stop;start<n&&!scan_cancelled&&running;start=stop){
        stop=start+1;
        while(stop<n&&v[stop].size==v[start].size)stop++;
        if(stop-start<2)continue;
        for(int i=start;i<stop&&!scan_cancelled&&running;i++)
            v[i].hash=sample_file(items[v[i].index].path,v[i].size);
        qsort(v+start,stop-start,sizeof *v,sample_compare);
        for(int i=start+1;i<stop;i++){
            if(!v[i].hash||v[i].hash!=v[i-1].hash)continue;
            if(!tags[v[i-1].index].group)tags[v[i-1].index].group=++group;
            tags[v[i].index].group=group;
        }
    }
    free(v);
}
