inline int GetFileAttributesA(const char*) { return -1; }
#define INVALID_FILE_ATTRIBUTES (-1)
inline int CopyFileA(const char*, const char*, int) { return 0; }
inline unsigned short GetUserDefaultUILanguage() { return 0x040C; }
#define TRUE 1
inline HMODULE GetModuleHandleA(const char*) { return nullptr; }
inline int PlaySoundA(const void*, void*, unsigned) { return 1; }
#define SND_MEMORY 4
#define SND_ASYNC 1
#define SND_NODEFAULT 2
inline DWORD GetModuleFileNameA(HMODULE, char* b, DWORD n) { snprintf(b, n, "../data/x.dlo"); return 1; }
enum { VK_TAB = 0x09 };
