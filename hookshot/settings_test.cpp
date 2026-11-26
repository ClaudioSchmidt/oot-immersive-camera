// Offline settings test runner (sh hookshot/build.sh settings-test): loads the built mod DLL without the game and has
// it read one settings file or preset and write it again (HsfpSettingsRoundTrip, hs_rt.cpp). One file per run: the
// settings live in the DLL's globals, a fresh process starts from the defaults.
// 1.12.157: then the slot check (HsfpSlotCheck: each Link x camera mode slot into the game's fields; test A27), its line
// on stdout.
// Usage: settings_test.exe <dll> <in> <out> <0 settings | 1 preset>
// exit code = lines not understood (at most 252), 253 = slot or header check (1.12.160) failed, 255 = error
// Linux (sh build.sh linux-settings-test): the same with the .so, through dlopen
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <cstdio>
typedef void* HMODULE;
inline HMODULE LoadLibraryA(const char* p) { return dlopen(p, RTLD_NOW | RTLD_LOCAL); }
inline void* GetProcAddress(HMODULE m, const char* n) { return dlsym(m, n); }
inline unsigned long GetLastError() { const char* e = dlerror(); if (e) fprintf(stderr, "%s\n", e); return 0; }
#endif
#include <cstdio>
#include <cstdlib>
int main(int argc, char** argv) {
    if (argc != 5) { fprintf(stderr, "usage: settings_test <dll> <in> <out> <0|1>\n"); return 255; }
    HMODULE m = LoadLibraryA(argv[1]);
    if (!m) { fprintf(stderr, "cannot load %s (error %lu)\n", argv[1], GetLastError()); return 255; }
    typedef int (*Fn)(const char*, const char*, int);
    Fn fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(m, "HsfpSettingsRoundTrip")));
    if (!fn) { fprintf(stderr, "HsfpSettingsRoundTrip missing in %s\n", argv[1]); return 255; }
    int bad = fn(argv[2], argv[3], atoi(argv[4]));
    if (bad < 0) { fprintf(stderr, "%s: %s\n", bad == -1 ? "cannot read" : "cannot write", bad == -1 ? argv[2] : argv[3]); return 255; }
    typedef int (*Chk)(char*, int);
    Chk chk = reinterpret_cast<Chk>(reinterpret_cast<void*>(GetProcAddress(m, "HsfpSlotCheck")));
    if (!chk) { fprintf(stderr, "HsfpSlotCheck missing in %s\n", argv[1]); return 255; }
    char rep[256] = {};
    int sbad = chk(rep, sizeof rep);
    printf("  slots: %s\n", rep);
    // 1.12.160: the header check (HsfpHeaderCheck: the menu's edit of one slot only, A26 / A28), its line; 253 too
    Chk hdr = reinterpret_cast<Chk>(reinterpret_cast<void*>(GetProcAddress(m, "HsfpHeaderCheck")));
    if (!hdr) { fprintf(stderr, "HsfpHeaderCheck missing in %s\n", argv[1]); return 255; }
    char rep2[256] = {};
    int hbad = hdr(rep2, sizeof rep2);
    printf("  header: %s\n", rep2);
    if (sbad || hbad) return 253;
    return bad > 252 ? 252 : bad;
}
