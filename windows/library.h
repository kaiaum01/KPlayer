/* Desktop library. The scanner owns the database and publishes a parallel
   metadata array with the same lifetime and order as cached_media. */
typedef struct { char field[5][192]; int group; } LibraryTags;
#include "duplicates.h"
static LibraryTags *library_tags;
static void library_read(const char *path,LibraryTags *tags){
    static const GUID store_id={0x886d8eeb,0x8cf2,0x4446,{0x8d,0x02,0xcd,0xba,0x1d,0xbd,0xcf,0x99}};
    static const GUID music={0x56a3372e,0xce9c,0x11d2,{0x9f,0x0e,0,0x60,0x97,0xc6,0x86,0xf6}};
    static const GUID title={0xf29f85e0,0x4ff9,0x1068,{0xab,0x91,8,0,0x2b,0x27,0xb3,0xd9}};
    const DWORD ids[]={2,2,4,11,5};
    WCHAR wide[PATH_MAX];
    if(!MultiByteToWideChar(CP_UTF8,0,path,-1,wide,PATH_MAX))return;
    for(WCHAR *p=wide;*p;p++)if(*p=='/')*p='\\';
    IPropertyStore *store=NULL;
    if(FAILED(SHGetPropertyStoreFromParsingName(wide,NULL,GPS_HANDLERPROPERTIESONLY,&store_id,(void**)&store)))return;
    for(int i=0;i<5;i++){
        PROPERTYKEY key={i?music:title,ids[i]};
        PROPVARIANT value={0};
        if(SUCCEEDED(store->lpVtbl->GetValue(store,&key,&value))){
            const WCHAR *str=value.vt==VT_LPWSTR?value.pwszVal:NULL;
            if(value.vt==(VT_VECTOR|VT_LPWSTR)&&value.calpwstr.cElems)str=value.calpwstr.pElems[0];
            if(str){
                int len=(int)wcslen(str);
                while(len>0&&WideCharToMultiByte(CP_UTF8,0,str,len,NULL,0,NULL,NULL)>=192)len=SDL_min(len-1,191);
                if(len>0)WideCharToMultiByte(CP_UTF8,0,str,len,tags->field[i],191,NULL,NULL);
            }else if(value.vt==VT_UI4&&value.ulVal)snprintf(tags->field[i],192,"%lu",value.ulVal);
        }
        PropVariantClear(&value);
    }
    store->lpVtbl->Release(store);
}

/* Optional Windows SQLite runtime. Missing or locked cache never blocks playback. */
typedef struct {
    HMODULE dll;
    void *db,*select,*save,*seen;
    int (*open)(const char*,void**);
    int (*close)(void*);
    int (*prepare_v2)(void*,const char*,int,void**,const char**);
    int (*step)(void*),(*reset)(void*),(*finalize)(void*);
    int (*bind_text)(void*,int,const char*,int,void(*)(void*));
    int (*bind_int64)(void*,int,int64_t);
    const unsigned char *(*column_text)(void*,int);
} LibraryDB;
static bool library_sql(LibraryDB *s,const char *sql){
    void *q=NULL;
    if(s->prepare_v2(s->db,sql,-1,&q,NULL))return false;
    int rc=s->step(q);
    s->finalize(q);
    return rc==101; /* SQLITE_DONE */
}
static bool library_open(LibraryDB *s){
    s->dll=LoadLibraryExW(L"winsqlite3.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!s->dll)return false;
#define LIB_SQL(fn) if(!(s->fn=(void*)GetProcAddress(s->dll,"sqlite3_" #fn)))return false
    LIB_SQL(open);LIB_SQL(close);LIB_SQL(prepare_v2);LIB_SQL(step);LIB_SQL(reset);
    LIB_SQL(finalize);LIB_SQL(bind_text);LIB_SQL(bind_int64);LIB_SQL(column_text);
#undef LIB_SQL
    return !s->open("library.sqlite",&s->db)&&
        library_sql(s,"CREATE TABLE IF NOT EXISTS media(path TEXT PRIMARY KEY,stamp INTEGER,bytes INTEGER,title TEXT,artist TEXT,album TEXT,genre TEXT,year TEXT)")&&
        library_sql(s,"BEGIN IMMEDIATE")&&
        library_sql(s,"CREATE TEMP TABLE present(path TEXT PRIMARY KEY)")&&
        !s->prepare_v2(s->db,"INSERT OR IGNORE INTO present VALUES(?)",-1,&s->seen,NULL)&&
        !s->prepare_v2(s->db,"SELECT title,artist,album,genre,year FROM media WHERE path=? AND stamp=? AND bytes=?",-1,&s->select,NULL)&&
        !s->prepare_v2(s->db,"INSERT OR REPLACE INTO media VALUES(?,?,?,?,?,?,?,?)",-1,&s->save,NULL);
}
static LibraryTags *library_index(Item *items,int n){
    LibraryTags *tags=n?calloc(n,sizeof(*tags)):NULL;
    if(n&&!tags)return NULL;
    HRESULT hr=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    LibraryDB db={0};
    bool cache=library_open(&db);
    bool prune=cache;
    for(int i=0;i<n&&!scan_cancelled&&running;i++){
        const char *path=items[i].path;
        if(prune){
            if(db.bind_text(db.seen,1,path,-1,NULL)||db.step(db.seen)!=101)prune=false;
            db.reset(db.seen);
        }
        WIN32_FILE_ATTRIBUTE_DATA attr;
        bool valid=cache&&GetFileAttributesExA(path,GetFileExInfoStandard,&attr);
        if(valid){
            int64_t stamp=((int64_t)attr.ftLastWriteTime.dwHighDateTime<<32)|attr.ftLastWriteTime.dwLowDateTime;
            void *q[]={db.select,db.save};
            for(int j=0;j<2;j++){
                db.bind_text(q[j],1,path,-1,NULL);
                db.bind_int64(q[j],2,stamp);
                db.bind_int64(q[j],3,items[i].size);
            }
            int rc=db.step(db.select);
            if(rc==100)for(int k=0;k<5;k++){
                const char *v=(const char*)db.column_text(db.select,k);
                if(v)snprintf(tags[i].field[k],192,"%s",v);
            }
            db.reset(db.select);
            if(rc==100)continue;
        }
        if(SUCCEEDED(hr))library_read(path,&tags[i]);
        if(valid&&SUCCEEDED(hr)){
            for(int k=0;k<5;k++)db.bind_text(db.save,4+k,tags[i].field[k],-1,NULL);
            db.step(db.save);
            db.reset(db.save);
        }
    }
    if(db.select)db.finalize(db.select);
    if(db.save)db.finalize(db.save);
    if(db.seen)db.finalize(db.seen);
    if(cache&&!scan_cancelled&&running){
        if(prune)library_sql(&db,"DELETE FROM media WHERE path NOT IN (SELECT path FROM present)");
        library_sql(&db,"COMMIT");
    }
    if(db.db)db.close(db.db);
    if(db.dll)FreeLibrary(db.dll);
    if(SUCCEEDED(hr))CoUninitialize();
    library_duplicates(items,tags,n);
    return tags;
}
