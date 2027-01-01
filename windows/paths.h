/* User-specific Windows locations. Keep mutable data outside the program folder. */
#include <shlobj.h>
#include <knownfolders.h>
#include <limits.h>
static char win_base[PATH_MAX], win_data[PATH_MAX], win_portable[PATH_MAX];
static char win_music[PATH_MAX], win_videos[PATH_MAX], win_pictures[PATH_MAX];
static char win_downloads[PATH_MAX], win_documents[PATH_MAX], win_profile[PATH_MAX];

static void win_slashes(char *s) {
    for (; *s; ++s) if (*s == '\\') *s = '/';
}

static bool win_known(const KNOWNFOLDERID *id, char *out) {
    PWSTR wide = NULL;
    HRESULT hr = SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, NULL, &wide);
    int len = SUCCEEDED(hr) && wide ?
        WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, PATH_MAX, NULL, NULL) : 0;
    CoTaskMemFree(wide);
    if (!len) { out[0] = 0; return false; }
    win_slashes(out);
    return true;
}

static bool win_paths(void) {
    DWORD n = GetModuleFileNameA(NULL, win_base, PATH_MAX);
    if (!n || n >= PATH_MAX) return false;
    win_slashes(win_base);
    char *last = strrchr(win_base, '/');
    if (!last) return false;
    *last = 0;
    if (snprintf(win_portable, PATH_MAX, "%s/midias", win_base) >= PATH_MAX) return false;
    if (!win_known(&FOLDERID_LocalAppData, win_data) ||
        strlen(win_data) + sizeof("/KPlayer") > PATH_MAX) return false;
    strcat(win_data, "/KPlayer");
    if (!CreateDirectoryA(win_data, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    if (!SetCurrentDirectoryA(win_data)) return false;
    win_known(&FOLDERID_Profile, win_profile);
    win_known(&FOLDERID_Downloads, win_downloads);
    win_known(&FOLDERID_Documents, win_documents);
    win_known(&FOLDERID_Pictures, win_pictures);
    if (!win_known(&FOLDERID_Music, win_music)) strcpy(win_music, win_portable);
    if (!win_known(&FOLDERID_Videos, win_videos)) strcpy(win_videos, win_portable);
    return true;
}

/* Skip junctions, symbolic links and cloud-only files during initial indexing.
   A redirected known folder is itself a permitted root. */
static int win_scan_stat(const char *path, struct stat *st) {
    DWORD attr = GetFileAttributesA(path);
    if (attr == INVALID_FILE_ATTRIBUTES ||
        (attr & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))) return -1;
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
        WIN32_FIND_DATAA info;
        HANDLE h = FindFirstFileA(path, &info);
        if (h == INVALID_HANDLE_VALUE) return -1;
        FindClose(h);
        if (IsReparseTagNameSurrogate(info.dwReserved0)) return -1;
    }
    return stat(path, st);
}

static FILE *win_open(const char *name, const char *mode) {
    if (*mode == 'r' && (!strncmp(name, "fonts/", 6) || !strncmp(name, "sprites/", 8) ||
        !strcmp(name, "cover.png") || !strcmp(name, "youtube-banner.png") ||
        !strcmp(name, "podcast_catalog.json") || !strcmp(name, "saimo-br.m3u"))) {
        char file[PATH_MAX];
        if (snprintf(file, sizeof(file), "%s/%s", win_base, name) >= sizeof(file)) return NULL;
        return fopen(file, mode);
    }
    return fopen(name, mode);
}
#define fopen win_open
