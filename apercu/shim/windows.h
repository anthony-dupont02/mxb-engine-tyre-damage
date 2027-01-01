#pragma once
#include <cstdio>
#include <cstring>
#ifndef _MSC_VER
#include <strings.h>
#endif
#include <cstdint>
#ifndef _MSC_VER
#define __declspec(x)
#endif
#define MAX_PATH 260
typedef int BOOL;
#ifndef TRUE
#define TRUE 1
#endif
typedef unsigned long DWORD; typedef unsigned long long ULONGLONG; typedef unsigned int UINT; typedef long LONG;
typedef void* HWND; typedef void* HMODULE; typedef void* HANDLE;
struct POINT { long x, y; }; struct RECT { long left, top, right, bottom; };
struct SYSTEMTIME { int wHour, wMinute, wSecond, wYear, wMonth, wDay; };
struct SRWLOCK { int x; };
#define SRWLOCK_INIT {0}
inline void AcquireSRWLockExclusive(SRWLOCK*) {} inline void ReleaseSRWLockExclusive(SRWLOCK*) {}
inline void AcquireSRWLockShared(SRWLOCK*) {} inline void ReleaseSRWLockShared(SRWLOCK*) {}
extern ULONGLONG g_fakeTick; inline ULONGLONG GetTickCount64() { return g_fakeTick; }
union LARGE_INTEGER { long long QuadPart; };
inline int QueryPerformanceFrequency(LARGE_INTEGER* f) { f->QuadPart = 1000; return 1; }
inline int QueryPerformanceCounter(LARGE_INTEGER* t) { t->QuadPart = (long long)g_fakeTick; return 1; }
inline void GetLocalTime(SYSTEMTIME* s) { *s = {0, 0, 0, 2026, 12, 8}; }
#ifdef MXB_SHIM_INI_TEST
#include <map>
#include <string>
#include <cstdlib>
inline std::map<std::string,std::string> mxb_test_ini;
inline std::string iniKey(const char* section, const char* key, const char* path) { return std::string(path)+"|"+section+"|"+key; }
inline std::string mxb_test_ini_ecriture_en_echec;
inline int WritePrivateProfileStringA(const char* section, const char* key, const char* value, const char* path) {
    const auto adresse = iniKey(section, key, path);
    if (adresse == mxb_test_ini_ecriture_en_echec) return 0;
    if (!value) { mxb_test_ini.erase(adresse); return 1; }   // valeur nulle : la clé est effacée (comme Windows)
    mxb_test_ini[adresse] = value;
    return 1;
}
inline UINT GetPrivateProfileIntA(const char* section,const char* key,int d,const char* path) { auto i=mxb_test_ini.find(iniKey(section,key,path)); return i==mxb_test_ini.end()?UINT(d):UINT(std::strtoul(i->second.c_str(),nullptr,0)); }
inline DWORD GetPrivateProfileStringA(const char* section,const char* key,const char* d,char* b,DWORD n,const char* path) { auto i=mxb_test_ini.find(iniKey(section,key,path)); snprintf(b,n,"%s",i==mxb_test_ini.end()?d:i->second.c_str()); return strlen(b); }
inline DWORD GetPrivateProfileSectionA(const char* section, char* b, DWORD n, const char* path) {   // 3.1 : lignes « clé=valeur », double zéro final
    const std::string pre = std::string(path) + "|" + section + "|"; DWORD k = 0;
    for (auto& [cle, val] : mxb_test_ini) if (cle.compare(0, pre.size(), pre) == 0) {
        const std::string l = cle.substr(pre.size()) + "=" + val;
        if (k + l.size() + 2 >= n) { b[k] = 0; return n - 2; }
        memcpy(b + k, l.c_str(), l.size() + 1); k += DWORD(l.size() + 1);
    }
    b[k] = 0; return k;
}
inline int WritePrivateProfileSectionA(const char* section, const char* txt, const char* path) {
    const std::string pre = std::string(path) + "|" + section + "|";
    for (auto i = mxb_test_ini.begin(); i != mxb_test_ini.end();) i = i->first.compare(0, pre.size(), pre) == 0 ? mxb_test_ini.erase(i) : std::next(i);
    for (const char* p = txt; *p; p += strlen(p) + 1) { const char* e = strchr(p, '='); if (e) mxb_test_ini[pre + std::string(p, e)] = e + 1; }
    return 1;
}
#else
inline int WritePrivateProfileStringA(const char*, const char*, const char*, const char*) { return 1; }
inline UINT GetPrivateProfileIntA(const char*, const char*, int d, const char*) { return d; }
inline DWORD GetPrivateProfileStringA(const char*, const char*, const char* d, char* b, DWORD n, const char*) { snprintf(b, n, "%s", d); return 0; }
inline DWORD GetPrivateProfileSectionA(const char*, char* b, DWORD, const char*) { b[0] = b[1] = 0; return 0; }
inline int WritePrivateProfileSectionA(const char*, const char*, const char*) { return 1; }
#endif
#ifndef _MSC_VER
inline int _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
inline int _strnicmp(const char* a, const char* b, size_t n) { return strncasecmp(a, b, n); }
// 3.0 RC6 : lecture partagée d'un fichier (rapport de bug) : FILE* déguisé en HANDLE
#define GENERIC_READ 0x80000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4
#define OPEN_EXISTING 3
#define FILE_ATTRIBUTE_NORMAL 0x80
inline HANDLE CreateFileA(const char* chemin, unsigned, unsigned, void*, unsigned, unsigned, void*) { FILE* f = fopen(chemin, "rb"); return f ? (HANDLE)f : (HANDLE)(intptr_t)-1; }
inline int ReadFile(HANDLE h, void* buf, DWORD n, DWORD* lu, void*) { *lu = (DWORD)fread(buf, 1, n, (FILE*)h); return 1; }
#endif
inline HWND GetForegroundWindow() { return (HWND)1; }
// 3.1 : liste d'un dossier (pistes du calendrier) avec dirent
#ifndef _MSC_VER
#include <dirent.h>
#include <sys/stat.h>
#include <string>
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#ifndef INVALID_HANDLE_VALUE
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#endif
inline int CreateDirectoryA(const char* d, void*) { std::string s(d); for (char& c : s) if (c == '\\') c = '/'; return mkdir(s.c_str(), 0755) == 0; }   // 3.1
struct WIN32_FIND_DATAA { DWORD dwFileAttributes; char cFileName[MAX_PATH]; };
struct ShimRecherche { DIR* d; std::string dossier; };
inline int shimSuivant(ShimRecherche* r, WIN32_FIND_DATAA* f) {
    for (dirent* e; (e = readdir(r->d));) {
        snprintf(f->cFileName, MAX_PATH, "%s", e->d_name);
        struct stat st; std::string c = r->dossier + "/" + e->d_name;
        f->dwFileAttributes = (stat(c.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) ? FILE_ATTRIBUTE_DIRECTORY : 0;
        return 1;
    }
    return 0;
}
inline HANDLE FindFirstFileA(const char* motif, WIN32_FIND_DATAA* f) {
    std::string d = motif; for (char& ch : d) if (ch == '\\') ch = '/';
    if (d.size() >= 2 && d.substr(d.size() - 2) == "/*") d.resize(d.size() - 2);
    DIR* dir = opendir(d.c_str()); if (!dir) return INVALID_HANDLE_VALUE;
    auto* r = new ShimRecherche{dir, d};
    if (!shimSuivant(r, f)) { closedir(dir); delete r; return INVALID_HANDLE_VALUE; }
    return (HANDLE)r;
}
inline int FindNextFileA(HANDLE h, WIN32_FIND_DATAA* f) { return shimSuivant((ShimRecherche*)h, f); }
inline int FindClose(HANDLE h) { auto* r = (ShimRecherche*)h; closedir(r->d); delete r; return 1; }
#endif
inline DWORD GetCurrentProcessId() { return 1; }
inline DWORD GetWindowThreadProcessId(HWND, DWORD* p) { *p = 1; return 1; }
extern bool g_keys[256]; inline short GetAsyncKeyState(int vk) { return g_keys[vk] ? (short)0x8000 : 0; }
inline UINT MapVirtualKeyA(UINT vk, UINT) { return vk; }
inline int GetKeyNameTextA(LONG lp, char* b, int n) { int vk = (lp >> 16) & 0xFF; if (vk >= 0x70 && vk <= 0x7B) return snprintf(b, n, "F%d", vk - 0x6F); return snprintf(b, n, "K%d", vk); }
extern float g_mx, g_my; inline int GetCursorPos(POINT* p) { p->x = (long)(g_mx * 1920); p->y = (long)(g_my * 1080); return 1; }
inline int ScreenToClient(HWND, POINT*) { return 1; }
inline int GetClientRect(HWND, RECT* r) { r->left = r->top = 0; r->right = 1920; r->bottom = 1080; return 1; }
using PSECURITY_DESCRIPTOR = void*;
struct SECURITY_ATTRIBUTES { DWORD nLength; void* lpSecurityDescriptor; int bInheritHandle; };
#define FALSE 0
#define ERROR_ALREADY_EXISTS 183
inline void* LocalFree(void*) { return nullptr; }
// 3.2 : presse-papiers (aperçu : jamais disponible)
using HGLOBAL = void*;
#define CF_TEXT 1
#define GMEM_MOVEABLE 2
inline int OpenClipboard(HWND) { return 0; }
inline int CloseClipboard() { return 1; }
inline int EmptyClipboard() { return 1; }
inline HGLOBAL GlobalAlloc(unsigned, size_t) { return nullptr; }
inline void* GlobalLock(HGLOBAL) { return nullptr; }
inline int GlobalUnlock(HGLOBAL) { return 1; }
inline HGLOBAL GlobalFree(HGLOBAL) { return nullptr; }
inline HANDLE SetClipboardData(unsigned, HANDLE) { return nullptr; }
inline HANDLE GetClipboardData(unsigned) { return nullptr; }
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define PAGE_READWRITE 4
#define FILE_MAP_WRITE 2
inline HANDLE CreateFileMappingA(HANDLE, void*, DWORD, DWORD, DWORD, const char*) { return (HANDLE)1; }
inline void* MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, size_t) { static unsigned char mem[4096]{}; return mem; }
inline int UnmapViewOfFile(void*) { return 1; }
inline int CloseHandle(HANDLE) { return 1; }
inline DWORD GetLastError() { return 0; }
inline void MemoryBarrier() {}
inline int shim_fopen_s(FILE** f, const char*, const char*) { *f = nullptr; return 1; }
#define fopen_s shim_fopen_s
#define MAPVK_VK_TO_VSC 0
enum { VK_LBUTTON=1, VK_RBUTTON=2, VK_MBUTTON=4, VK_XBUTTON1=5, VK_XBUTTON2=6, VK_RETURN=0x0D, VK_SHIFT=0x10, VK_CONTROL=0x11, VK_MENU=0x12, VK_ESCAPE=0x1B, VK_NUMPAD5=0x65, VK_NUMPAD6=0x66,
 VK_PRIOR=0x21, VK_NEXT, VK_END, VK_HOME, VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN, VK_INSERT=0x2D, VK_DELETE=0x2E, VK_LWIN=0x5B, VK_RWIN=0x5C,
 VK_DIVIDE=0x6F, VK_F3=0x72, VK_F4=0x73, VK_F5=0x74, VK_F6=0x75, VK_F7=0x76, VK_F8=0x77, VK_F9, VK_F10, VK_F11, VK_F12, VK_NUMLOCK=0x90, VK_LSHIFT=0xA0, VK_RMENU=0xA5 };
#include "../shim_extra.h"

#define VK_BACK 0x08
