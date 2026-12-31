#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0a00
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <direct.h>
#include <io.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <stdint.h>
#undef ERROR
#undef interface
#undef W
#undef H
#undef near
#undef far
#undef small
#undef DELETE
#undef RGB
#undef PlaySound
#undef LoadImage
#undef GetMessage
#define RTLD_NOW 0
#define RTLD_GLOBAL 0
#define RTLD_DEFAULT NULL
static HMODULE playerVLC,playerSDL;
static void *dlopen(const char *name,int flags){
 if(strstr(name,"SDL2")) return playerSDL=LoadLibraryExW(L"SDL2.dll",NULL,LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(strstr(name,"libvlc.so")) {
  if(!playerVLC)playerVLC=LoadLibraryExW(L"libvlc.dll",NULL,LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
  return playerVLC;
 }
 return NULL;
}
#define dlsym(h,n) ((void*)GetProcAddress((h)?(HMODULE)(h):playerVLC,n))
#define dlerror() "DLL indisponivel"
#define fsync _commit
#define sync() ((void)0)
#define mkdir(path,mode) _mkdir(path)
#define lstat stat
#define S_ISLNK(x) 0
static char *realpath(const char *p,char *r){
 if(!p || !*p || _access(p,0)!=0 || !_fullpath(r,p,260))return NULL;
 for(char *c=r;*c;c++)if(*c=='\\')*c='/';
 return r;
}
#include <xinput.h>
#include <stdbool.h>
#include "paths.h"
#define MSG_NOSIGNAL 0
#define MSG_DONTWAIT 0
#define SHUT_WR SD_SEND
#define SIGKILL 9
#define SIGPIPE 13
#define WNOHANG 1
#define WEXITSTATUS(s) (s)
#define WIFEXITED(s) 0
#define POSIX_SPAWN_SETPGROUP 0
typedef int posix_spawnattr_t,posix_spawn_file_actions_t;
#define posix_spawnattr_init(...) ENOSYS
#define posix_spawnattr_destroy(...) ENOSYS
#define posix_spawnattr_setflags(...) ENOSYS
#define posix_spawnattr_setpgroup(...) ENOSYS
#define posix_spawn_file_actions_init(...) ENOSYS
#define posix_spawn_file_actions_destroy(...) ENOSYS
#define posix_spawn_file_actions_adddup2(...) ENOSYS
#define posix_spawn_file_actions_addclose(...) ENOSYS
#define posix_spawnp(...) ENOSYS
#define posix_spawn(...) ENOSYS
#define pipe(...) (-1)
#define fcntl(...) (-1)
#define socketpair(...) (-1)
#define fork() (-1)
#define kill(...) (-1)
#define unsetenv(k) _putenv_s(k,"")
static int setenv(const char *k,const char *v,int overwrite){return (!overwrite && getenv(k))?0:_putenv_s(k,v);}
static int posix_memalign(void **p,size_t a,size_t n){*p=_aligned_malloc(n,a);return *p?0:ENOMEM;}
struct rusage {long ru_maxrss;};
#define getrusage(...) (-1)
struct statvfs {uint64_t f_bavail,f_frsize;};
static int statvfs(const char *p,struct statvfs *s){ULARGE_INTEGER freebytes;if(!GetDiskFreeSpaceExA(".", &freebytes,NULL,NULL))return -1;s->f_bavail=freebytes.QuadPart;s->f_frsize=1;return 0;}
typedef struct {size_t gl_pathc;char **gl_pathv;} glob_t;
#define glob(...) (-1)
#define globfree(...) ((void)0)
static int64_t kp_ov_now_ms(void){return (int64_t)GetTickCount64();}

#define BG_MP_MAX_TRACKS 4096
#define bg_ctl_send_cmd(...) (-1)
#define waitpid(...) (errno=ECHILD,-1)

/* MSVCRT rename does not replace an existing preference file. */
static int desktop_rename(const char *a, const char *b){
    size_t n=strlen(a);
    if(n>=4 && !strcmp(a+n-4,".tmp") && !strchr(a,'/') && !strchr(a,'\\')
       && !strchr(b,'/') && !strchr(b,'\\') && !strchr(b,':'))
        return MoveFileExA(a,b,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)?0:-1;
    return rename(a,b);
}
#define rename desktop_rename
