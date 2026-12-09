// Hookshot runtime for oot-first-person, a HSML mod: <Hookshot>\mods\Immersive Camera\hsml\*.dll, on the
// HSML mod runtime (../../hsml/sdk: guest memory and calls, detours, InHook, log).
// main.cpp's hook bodies are reached through the Hs* entry points of hooks_hs.inc; the detours below call them.
// Log: <Hookshot>\hsfp.log. Live tuning: <Hookshot>\hsfp_tune.bin (struct Tune as is; tools/tune.py --hookshot).
// Linux (HSML 2.1: sh hookshot/build.sh linux -> out/linux/immersive-camera.so, the same folders with / and .so): the
// same file. The Windows calls it makes have Linux bodies in the block below (files, ticks, atomics; key names from a
// small table), so the code after it is shared as it is; FP_SEP is the folder separator in its paths.
#ifdef _WIN32
#include <windows.h>
#define FP_SEP "\\"
#else
#include <dirent.h>
#include <errno.h>
#include <fnmatch.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#define FP_SEP "/"
#define MAX_PATH 4096
typedef int LONG; typedef long long LONG64; typedef unsigned int DWORD; typedef unsigned long long ULONGLONG; typedef void* HANDLE;
#define INVALID_HANDLE_VALUE (reinterpret_cast<HANDLE>(-1))
#define INVALID_FILE_ATTRIBUTES 0xffffffffu
#define FILE_ATTRIBUTE_DIRECTORY 0x10u
#define ERROR_FILE_NOT_FOUND 2u
#define ERROR_PATH_NOT_FOUND 3u
#define MOVEFILE_REPLACE_EXISTING 1u
#define MOVEFILE_WRITE_THROUGH 8u
#define VK_ESCAPE 0x1B
enum { GetFileExInfoStandard };
struct FILETIME { DWORD dwLowDateTime, dwHighDateTime; };
struct WIN32_FILE_ATTRIBUTE_DATA { DWORD dwFileAttributes; FILETIME ftLastWriteTime; };
struct WIN32_FIND_DATAA { DWORD dwFileAttributes; char cFileName[256]; };
namespace {
DWORD g_lastErr;
DWORD ErrOf(int e) { return e == ENOENT ? ERROR_FILE_NOT_FOUND : e == ENOTDIR ? ERROR_PATH_NOT_FOUND : static_cast<DWORD>(e); }
inline DWORD GetLastError() { return g_lastErr; }
inline DWORD GetFileAttributesA(const char* p) {
    struct stat st;
    if (stat(p, &st)) { g_lastErr = ErrOf(errno); return INVALID_FILE_ATTRIBUTES; }
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0;
}
inline bool GetFileAttributesExA(const char* p, int, WIN32_FILE_ATTRIBUTE_DATA* a) {   // the write time in 100 ns, as Windows
    struct stat st;
    if (stat(p, &st)) { g_lastErr = ErrOf(errno); return false; }
    unsigned long long t = static_cast<unsigned long long>(st.st_mtim.tv_sec) * 10000000ull + static_cast<unsigned long long>(st.st_mtim.tv_nsec) / 100;
    a->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0;
    a->ftLastWriteTime = {static_cast<DWORD>(t), static_cast<DWORD>(t >> 32)};
    return true;
}
inline LONG CompareFileTime(const FILETIME* a, const FILETIME* b) {
    unsigned long long x = (static_cast<unsigned long long>(a->dwHighDateTime) << 32) | a->dwLowDateTime;
    unsigned long long y = (static_cast<unsigned long long>(b->dwHighDateTime) << 32) | b->dwLowDateTime;
    return x < y ? -1 : x > y ? 1 : 0;
}
inline ULONGLONG GetTickCount64() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return static_cast<ULONGLONG>(t.tv_sec) * 1000ull + static_cast<ULONGLONG>(t.tv_nsec) / 1000000ull; }
inline DWORD GetTickCount() { return static_cast<DWORD>(GetTickCount64()); }
inline bool MoveFileExA(const char* from, const char* to, DWORD) { if (rename(from, to)) { g_lastErr = ErrOf(errno); return false; } return true; }
inline bool MoveFileA(const char* from, const char* to) {   // (as Windows: never over a file that is there)
    if (GetFileAttributesA(to) != INVALID_FILE_ATTRIBUTES) { g_lastErr = 183; return false; }
    return MoveFileExA(from, to, 0);
}
inline bool DeleteFileA(const char* p) { return unlink(p) == 0; }
inline bool CreateDirectoryA(const char* p, void*) { return mkdir(p, 0755) == 0; }
inline bool RemoveDirectoryA(const char* p) { return rmdir(p) == 0; }
inline void* GetModuleHandleA(const char*) { return nullptr; }   // (the old Windows .asi build: none on Linux)
inline int _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
inline int _strnicmp(const char* a, const char* b, size_t n) { return strncasecmp(a, b, n); }
inline LONG InterlockedExchange(volatile LONG* p, LONG v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
inline LONG InterlockedExchangeAdd(volatile LONG* p, LONG v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
inline LONG64 InterlockedExchange64(volatile LONG64* p, LONG64 v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
// FindFirstFileA("<dir>/<pattern>"): the names that match, without case (as Windows), sorted
struct FindList { std::vector<std::string> names; std::vector<DWORD> attrs; size_t at; };
inline bool FindFill(FindList* l, WIN32_FIND_DATAA* fd) {
    if (l->at >= l->names.size()) return false;
    snprintf(fd->cFileName, sizeof fd->cFileName, "%s", l->names[l->at].c_str());
    fd->dwFileAttributes = l->attrs[l->at++];
    return true;
}
inline HANDLE FindFirstFileA(const char* pattern, WIN32_FIND_DATAA* fd) {
    std::string p = pattern, dir = ".", pat = p;
    size_t sl = p.rfind('/');
    if (sl != std::string::npos) { dir = p.substr(0, sl); pat = p.substr(sl + 1); }
    DIR* d = opendir(dir.c_str());
    if (!d) return INVALID_HANDLE_VALUE;
    std::vector<std::string> names;
    while (dirent* e = readdir(d)) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..") && !fnmatch(pat.c_str(), e->d_name, FNM_CASEFOLD)) names.push_back(e->d_name);
    closedir(d);
    if (names.empty()) return INVALID_HANDLE_VALUE;
    std::sort(names.begin(), names.end());
    FindList* l = new FindList{names, {}, 0};
    for (auto& n : names) l->attrs.push_back(GetFileAttributesA((dir + "/" + n).c_str()) & FILE_ATTRIBUTE_DIRECTORY);
    FindFill(l, fd);
    return l;
}
inline bool FindNextFileA(HANDLE h, WIN32_FIND_DATAA* fd) { return FindFill(static_cast<FindList*>(h), fd); }
inline void FindClose(HANDLE h) { delete static_cast<FindList*>(h); }
}  // namespace
bool g_hsPreviewNx;   // (platform_hs.hpp; menu_preview.cpp has it on Windows: the preview is not built on Linux, so false)
#endif
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>
#include <cstddef>
#include <cmath>
#include "platform_hs.hpp"
#include "hsml_thunk.hpp"

bool HsFpInit();
void HsOnActor(uintptr_t actor);
void HsOnCalc(uintptr_t actor);
void HsOnPostCalc(uintptr_t x19);
void HsOnPlayerCam(uintptr_t p);
void HsOnView(uintptr_t mgr);
void HsOnViewEnter(uintptr_t mgr);
void* HsTune(size_t* size);
size_t HsSettingsText(char* buf, size_t cap);
size_t HsSettingsTextParts(char* buf, size_t cap, int parts);   // 1.10.76
int HsPresetApply(const char* text);
void HsPresetPoll();
void PresetDirInit(const char* modDir);
void HsSettingsParse(const char* text);
extern const char g_fpDefaultPreset[];   // src/main.cpp FP_DEFAULT_PRESET (1.12.136)
extern char g_presetDir[];               // the presets folder (PresetDirInit)
extern const char g_fpVersion[];         // src/main.cpp: FP_RELEASE (build FP_VERSION)
void HsSettingsSaved();   // 1.12.119: the main file was written (the menu's unsaved mark)
void HsFpStateBoot(const char* text);   // 1.12.78: the state file (1.12.147: its text, null = none)
bool HsFpOn();
bool HsAiming();
// 1.12.113 sprint (hooks_hs.inc / sprint.inc)
u64 HsSprintSet(u64 p);
void HsSprintClear(u64 w);
bool HsAimMouseOn();   // 1.12.57
int HsAimDiag();
float HsOnBbFloat(uintptr_t bb, s32 idx, float v);   // 1.10.77
void HsOnBbBool(uintptr_t bb, s32 idx, bool v);      // 1.12.188
float HsAimStickScale();                             // 1.12.191
uintptr_t HsSnapParam(uintptr_t lr, uintptr_t p);   // snap to target
// src/menu.inc: the page in HSML's menu, its Save and unsaved mark, the crosshair dot on the game's picture
void FpMenuPage();
int FpMenuDirty();
void FpMenuSave();
bool FpCrosshair();
void FpDrawCrosshair();

thread_local bool t_ownPad;   // platform_hs.hpp (OwnPad)

namespace {

const u64 F_CALC = HS_MAIN + 0x2af7f0, F_LINK = HS_MAIN + 0x2c215e0, F_VIEW = HS_MAIN + 0x4c48c0, F_PCAM = HS_MAIN + 0x624c80;
const u64 LR_CALC = HS_MAIN + 0x2c21bc4;     // return address of Link's skeleton calc call

volatile LONG g_state;   // 0 not checked yet, 1 running, -1 off (fingerprints)
bool Ready() {
    if (g_state == 0) {
        static volatile LONG once;
        if (!InterlockedExchange(&once, 1)) g_state = HsFpInit() ? 1 : -1;
        else return false;
    }
    return g_state == 1;
}

// ---- tune file -------------------------------------------------------------------------
// 1.10.84: the mod is the authority. On the first poll it writes its running values to the file (whatever the file
// held is dropped); afterwards only the fields that differ from the file as last read / written are taken over, so a
// tune.py write (which rewrites the whole file) no longer undoes what the menu changed meanwhile
char g_tunePath[MAX_PATH];
FILETIME g_tuneTime;
DWORD g_tuneCheck;
std::vector<u8> g_tuneLast;   // the file's bytes as last read / written; empty until the first poll
void TuneWrite(const void* t, size_t size, const char* why) {
    g_tuneLast.assign(static_cast<const u8*>(t), static_cast<const u8*>(t) + size);   // one snapshot: file == last
    if (FILE* f = fopen(g_tunePath, "wb")) { fwrite(g_tuneLast.data(), 1, size, f); fclose(f); }
    else { HsLog("tune: could not write %s", g_tunePath); return; }
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (GetFileAttributesExA(g_tunePath, GetFileExInfoStandard, &a)) g_tuneTime = a.ftLastWriteTime;
    HsLog("tune: wrote %s (%zu values) to %s", why, (size - 4) / 4, g_tunePath);
}
void TunePoll() {
    if (GetTickCount() - g_tuneCheck < 500) return;
    g_tuneCheck = GetTickCount();
    size_t size; void* t = HsTune(&size);
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (g_tuneLast.empty() || !GetFileAttributesExA(g_tunePath, GetFileExInfoStandard, &a)) {
        TuneWrite(t, size, "the running values");
        return;
    }
    if (!CompareFileTime(&a.ftLastWriteTime, &g_tuneTime)) return;
    g_tuneTime = a.ftLastWriteTime;
    std::vector<u8> buf(size);
    FILE* f = fopen(g_tunePath, "rb");
    if (!f) return;
    size_t got = fread(buf.data(), 1, size, f) & ~size_t(3); fclose(f);
    if (got < 8 || memcmp(buf.data(), t, 4)) { HsLog("tune: %s is not a Tune file (%zu bytes)", g_tunePath, got); return; }
    u8* tb = static_cast<u8*>(t);
    int n = 0;
    for (size_t i = 4; i < got; i += 4)
        if (memcmp(buf.data() + i, g_tuneLast.data() + i, 4)) { memcpy(tb + i, buf.data() + i, 4); n++; }
    memcpy(g_tuneLast.data() + 4, buf.data() + 4, got - 4);
    HsLog("tune: %d changed value(s) taken over", n);
    if (got < size) TuneWrite(t, size, "the running values (file was short)");   // tune.py sees every field
}

// ---- settings file (1.10.48): <Hookshot>/oot_immersive_camera.txt, readable text; written with the defaults when
// missing, read again whenever it changes ------------------------------------------------------------
char g_setPath[MAX_PATH];
FILETIME g_setTime;
DWORD g_setCheck;
// 1.12.78 (user: settings never lost by a new build / deploy): a file is written whole or not at all (<path>.tmp, then
// moved over it: a crash or a full disk mid-write leaves the old file), and the settings text gets a buffer big enough
// (64 KB cut a big file off silently: the entries past it were gone at the next start)
bool WriteWhole(const char* path, const char* data, size_t n) {
    char tmp[MAX_PATH + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE* f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    if (ok) ok = MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileA(tmp);
    return ok;
}
std::vector<char> SettingsTextAll(int parts) {  // parts < 0: the main file (HsSettingsText)
    std::vector<char> buf(1 << 17);
    for (;;) {
        size_t n = parts < 0 ? HsSettingsText(buf.data(), buf.size()) : HsSettingsTextParts(buf.data(), buf.size(), parts);
        if (n + 1 < buf.size() || buf.size() >= (1u << 24)) { buf.resize(n < buf.size() ? n : buf.size() - 1); return buf; }
        buf.resize(buf.size() * 2);  // it filled the buffer: maybe cut off, again bigger
    }
}
// 1.12.78: first person on / off (main.cpp FpStateBoot / FpStateStep): <Triforce>\oot_immersive_camera_state.txt
char g_fpPath[MAX_PATH];
bool g_setBooted;  // the settings file was read once (or written when missing) and the state file after it
void FpStateBootFile() {
    char b[256] = {};
    bool have = false;
    if (FILE* f = fopen(g_fpPath, "rb")) {
        size_t got = fread(b, 1, sizeof b - 1, f); fclose(f);
        b[got] = 0;
        have = got > 0;
    }
    HsFpStateBoot(have ? b : nullptr);   // 1.12.147: the whole text (first person + camera distances)
    g_setBooted = true;
}
void SettingsPoll() {
    if (GetTickCount() - g_setCheck < 500) return;
    g_setCheck = GetTickCount();
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(g_setPath, GetFileExInfoStandard, &a)) {
        // 1.12.78: written only when it really is missing (another error, e.g. no access: it stays, tried again)
        DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) {
            static DWORD said;
            if (said != e) { said = e; HsLog("settings: cannot see %s (error %lu): not written, tried again", g_setPath, static_cast<unsigned long>(e)); }
            return;
        }
        // 1.12.136 (user): the first start takes the default preset (<mod>\presets\FP_DEFAULT_PRESET.txt) when it is there
        const char* from = "the defaults";
        char pp[MAX_PATH]; snprintf(pp, sizeof pp, "%s" FP_SEP "%s.txt", g_presetDir, g_fpDefaultPreset);   // (was "\%": no backslash, the preset was never found)
        if (FILE* pf = fopen(pp, "rb")) {
            std::vector<char> pt; char tb[16384]; size_t pg;
            while ((pg = fread(tb, 1, sizeof tb, pf)) > 0) pt.insert(pt.end(), tb, tb + pg);
            fclose(pf); pt.push_back(0);
            HsSettingsParse(pt.data());
            from = g_fpDefaultPreset;
        }
        std::vector<char> buf = SettingsTextAll(-1);
        bool ok = WriteWhole(g_setPath, buf.data(), buf.size());
        if (GetFileAttributesExA(g_setPath, GetFileExInfoStandard, &a)) g_setTime = a.ftLastWriteTime;
        HsLog("settings: %s %s to %s (%zu bytes)", ok ? "wrote" : "could not write", from, g_setPath, buf.size());
        if (ok) HsSettingsSaved();
        if (!g_setBooted) FpStateBootFile();
        return;
    }
    if (!CompareFileTime(&a.ftLastWriteTime, &g_setTime)) return;
    // 1.12.78: the time is taken only once it was read (a file locked by an editor / virus scan was skipped for good
    // before, and a Save then wrote the defaults over it)
    FILE* f = fopen(g_setPath, "rb");
    if (!f) {
        static DWORD said;
        if (GetTickCount() - said > 10000) { said = GetTickCount(); HsLog("settings: cannot read %s yet: tried again", g_setPath); }
        return;
    }
    std::vector<char> buf;
    char tmp[16384]; size_t got;
    while ((got = fread(tmp, 1, sizeof tmp, f)) > 0) buf.insert(buf.end(), tmp, tmp + got);
    fclose(f);
    buf.push_back(0);
    g_setTime = a.ftLastWriteTime;
    HsSettingsParse(buf.data());
    HsLog("settings: loaded %s (%zu bytes)", g_setPath, buf.size() - 1);
    if (!g_setBooted) FpStateBootFile();
    // 1.12.78: the tune file (tune.py) shows the values now running, not the defaults it was written with at the start
    if (!g_tuneLast.empty()) { size_t sz; void* t = HsTune(&sz); TuneWrite(t, sz, "the values after loading the settings"); }
}

// ---- 1.12.57 mouse aim, closed loop (as the 1.12.30 plumbing) ---------------------------------------------------
// While aiming in first person every taker's hos_mouse_take gets no counts (Triforce's mouse stick stays still); the
// counts go to the view update (HsAimMouse), which keeps our aim yaw and turns the error to his facing into a right
// stick X (HsAimStick) that the npad hook gives the game
typedef int (*MouseTakeFn)(int* dx, int* dy);
MouseTakeFn g_take;   // the original hos_mouse_take (behind D_take once hooked)
bool g_takeHooked;
volatile LONG g_amDx, g_amDy;
volatile LONG g_amStick, g_amOn;   // s32 stick X, 1 while it applies
volatile LONG g_amStickY, g_amOnY; // 1.12.69: the hookshot pitch loop's stick Y
// 1.12.65 (14e, A20): the aim's mouse turn = the free look's. While the port's mouse camera runs for the first-person
// view (D_mcam), the counts it takes are summed against the turn it gave; every >= 200 counts: deg per count (sign =
// its invert). Sums over windows, so a smoothed camera (turn after the counts) averages out
volatile u64 g_mouseCamTick;  // 1.12.90
bool g_calOn; int g_calDx, g_calDy;
float g_sumCx, g_sumCy, g_sumDy, g_sumDp, g_rYaw, g_rPit; bool g_rYawOk, g_rPitOk;
// 1.12.158 (user: the mouse dragged while talking, look smoothing only mattered there): in a camera state the port's
// Native mouse camera does not drive (talk; shops, ladders, water ... to be seen) its counts reach Triforce's mouse
// stick (mouse_stick: capped at a full push, eased by our Look smoothing, against the talk re-center). Our view running,
// not aiming, menu closed, deg per count known: a take outside the native camera's own (g_calOn) gets nothing; its
// counts turn our view at the free look's deg per count (HsMouseLook), as the native camera would
volatile LONG g_tkDx, g_tkDy;
volatile u32 g_lastSt; volatile u64 g_lastCam;  // the player camera D_mcam last saw, its state
u64 g_tkSeen;  // camera states (+0x204, < 64) the take ran in, logged once each
// 1.12.166 (user: invert in the mod): the counts the port's native mouse camera takes (inside D_mcam: t_inMcam) and the
// ones we keep for our aim / view are flipped here; a take outside both becomes Triforce's mouse stick, which the npad
// hook flips with the real stick (flipping it here too would undo it)
thread_local int t_inMcam;
int D_take(int* dx, int* dy) {
    int r = g_take(dx, dy);
    int fx = *dx, fy = *dy;
    if (g_state == 1 && !MenuOpen()) { int inv = HsInvert(); if (inv & 1) fx = -fx; if (inv & 2) fy = -fy; }
    if (t_inMcam) { *dx = fx; *dy = fy; }
    if (g_calOn) { g_calDx += *dx; g_calDy += *dy; }
    if (*dx || *dy) g_mouseCamTick = Ticks();  // 1.12.90: the mouse moved (View follows walk waits after you look)
    if (g_state == 1 && HsAimMouseOn() && HsAiming()) {
        if (fx) InterlockedExchangeAdd(&g_amDx, fx);
        if (fy) InterlockedExchangeAdd(&g_amDy, fy);
        *dx = *dy = 0;
    } else if (g_state == 1 && !g_calOn && (*dx || *dy) && g_rYawOk && HsFpOn() && !HsAiming() && !MenuOpen()) {
        InterlockedExchangeAdd(&g_tkDx, fx);
        InterlockedExchangeAdd(&g_tkDy, fy);
        u64 cam = g_lastCam;
        u32 st = cam ? Rd<u32>(cam + 0x204) : 255;  // the player camera's state now (D_mcam may not run in it)
        if (st < 64 && !(g_tkSeen & (1ull << st))) {
            g_tkSeen |= 1ull << st;
            HsLog("mouse: taken for our view in camera state %u (the port would make it the right stick)", st);
        }
        *dx = *dy = 0;
    }
    return r;
}

// ---- test pad (1.12.82, for unattended in-game tests; no window focus needed): <Hookshot>\hsfp_test.txt, read when it
// changes and run once from its first line; while it runs, every npad read (the game's and ours) gets its buttons and
// sticks instead of the real pad's. Lines (# = comment):
//   hold <seconds> [A B X Y LS RS L R ZL ZR PLUS MINUS LEFT UP RIGHT DOWN ...] [lx=<-1..1>] [ly=..] [rx=..] [ry=..]
//   log <text>      (a marker in hsfp.log)
// An empty file ends a running script. Not in the menu, not saved anywhere.
struct TStep { float dur; u64 btn; float st[4]; char log[96]; };
std::vector<TStep> g_ts;
char g_testPath[MAX_PATH];
FILETIME g_testTime;
DWORD g_testCheck;
int g_tsI = -1;
ULONGLONG g_tsT0;
volatile LONG g_tpOn;          // a step is active: the override in D_npad applies
volatile LONG64 g_tpBtn;
volatile LONG g_tpSt[4];       // s32 stick values (lx, ly, rx, ry; up = +)
const char* const TP_BTN[16] = {"A", "B", "X", "Y", "LS", "RS", "L", "R", "ZL", "ZR", "PLUS", "MINUS", "LEFT", "UP", "RIGHT", "DOWN"};
void TestLoad() {
    g_ts.clear(); g_tsI = -1; InterlockedExchange(&g_tpOn, 0);
    FILE* f = fopen(g_testPath, "rb");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char* s = line; while (*s == ' ' || *s == '\t') s++;
        size_t n = strlen(s); while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ')) s[--n] = 0;
        if (!*s || *s == '#') continue;
        TStep st{};
        if (!_strnicmp(s, "log ", 4)) { snprintf(st.log, sizeof st.log, "%s", s + 4); g_ts.push_back(st); continue; }
        if (_strnicmp(s, "hold ", 5)) { HsLog("test: not understood: %s", s); continue; }
        char* tok = strtok(s + 5, " \t");
        if (!tok) continue;
        st.dur = static_cast<float>(atof(tok));
        while ((tok = strtok(nullptr, " \t"))) {
            const char* k[4] = {"lx=", "ly=", "rx=", "ry="};
            bool done = false;
            for (int i = 0; i < 4 && !done; i++) if (!_strnicmp(tok, k[i], 3)) { st.st[i] = static_cast<float>(atof(tok + 3)); done = true; }
            for (int b = 0; b < 16 && !done; b++) if (!_stricmp(tok, TP_BTN[b])) { st.btn |= 1ull << b; done = true; }
            if (!done) HsLog("test: unknown word %s", tok);
        }
        g_ts.push_back(st);
    }
    fclose(f);
    if (!g_ts.empty()) { g_tsI = 0; g_tsT0 = GetTickCount64(); HsLog("test: script of %zu steps starts", g_ts.size()); }
}
volatile LONG g_tpBusy;
void TestPoll() {   // from the npad hook (it runs on the title screen too, the view update doesn't); one caller at a time
    if (InterlockedExchange(&g_tpBusy, 1)) return;
    struct Rel { ~Rel() { InterlockedExchange(&g_tpBusy, 0); } } rel;
    if (GetTickCount() - g_testCheck >= 300) {
        g_testCheck = GetTickCount();
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (GetFileAttributesExA(g_testPath, GetFileExInfoStandard, &a) && CompareFileTime(&a.ftLastWriteTime, &g_testTime)) {
            g_testTime = a.ftLastWriteTime;
            TestLoad();
        }
    }
    if (g_tsI < 0) return;
    ULONGLONG now = GetTickCount64();
    while (g_tsI < static_cast<int>(g_ts.size())) {
        TStep& st = g_ts[g_tsI];
        if (st.log[0]) { HsLog("test: %s", st.log); st.log[0] = 0; }
        if (static_cast<float>(now - g_tsT0) / 1000.f < st.dur) break;
        g_tsT0 += static_cast<ULONGLONG>(st.dur * 1000.f); g_tsI++;
    }
    if (g_tsI >= static_cast<int>(g_ts.size())) { g_tsI = -1; InterlockedExchange(&g_tpOn, 0); HsLog("test: script done"); return; }
    const TStep& st = g_ts[g_tsI];
    InterlockedExchange64(&g_tpBtn, static_cast<LONG64>(st.btn));
    for (int i = 0; i < 4; i++) InterlockedExchange(&g_tpSt[i], static_cast<LONG>(fminf(fmaxf(st.st[i], -1.f), 1.f) * 32767.f));
    InterlockedExchange(&g_tpOn, 1);
}

// ---- npad: the game calls the forwarders behind its GetNpadStates import thunks (f_83c627f0 .. 830, as in oot-ragdoll);
// chained with that mod's hooks and HSML's menu, which hooked them first: while its menu has the pads the states come
// back cleared (1.10.49 did that here), and a mouse click on the menu is held back from them (1.12.6).
// States are 0x28 bytes: sampling s64, buttons u64, sticks s32[4], attributes. Our own reads (OwnPad) are not scaled ---
const u64 F_NPAD[5] = {0x8566b410, 0x8566ac30, 0x8566b500, 0x8566b5f0, 0x8566ad20};
// F_NPAD is in the SDK module: it moves when a build is made from another exefs (Longshot 4.x builds made by players'
// launchers, 2026-12), the thunks in main don't. Install looks each one up through its thunk (hsml_thunk.hpp)
const u64 T_NPAD[5] = {0x83c627f0, 0x83c62800, 0x83c62810, 0x83c62820, 0x83c62830};
GuestFn o_npad[5];
template<int K> u64 D_npad(Ctx* c, u64 a, u64 b, u64 d) {
    u64 out = c->x[0], n = c->x[1];  // GetNpadStates(states, count, const NpadIdType& id)
    u64 r = o_npad[K](c, a, b, d);
    TestPoll();
    if (g_tpOn && !HsmlMenuTakesPad()) {  // 1.12.82 test pad: the script's buttons / sticks in every sample (not past the menu)
        u64 cnt = static_cast<u32>(c->x[0]); if (cnt > n) cnt = n; if (cnt > 16) cnt = 16;
        for (u64 i = 0; i < cnt; i++)
            if (u8* st = P<u8>(out + 0x28 * i)) {
                *reinterpret_cast<u64*>(st + 8) = static_cast<u64>(g_tpBtn);
                for (int k = 0; k < 4; k++) reinterpret_cast<s32*>(st + 0x10)[k] = static_cast<s32>(g_tpSt[k]);
            }
    }
    if (!t_ownPad) {  // 1.10.75 (phase 9 step 6): back speed / walk scale the left stick's push (main.cpp MoveScale)
        u64 cnt = static_cast<u32>(c->x[0]);
        if (cnt > n) cnt = n;
        if (cnt > 16) cnt = 16;
        for (u64 i = 0; i < cnt; i++)
            if (s32* st = P<s32>(out + 0x28 * i + 0x10)) {
                const u64* bp = P<u64>(out + 0x28 * i + 8); u64 bt = bp ? *bp : 0;  // 1.11.1 roll button (MoveScale)
                float f = HsMoveScale(static_cast<float>(st[0]) / 32767.f, static_cast<float>(st[1]) / 32767.f, bt);
                if (f < 1.f) { st[0] = static_cast<s32>(static_cast<float>(st[0]) * f); st[1] = static_cast<s32>(static_cast<float>(st[1]) * f); }
                if (g_state == 1) if (int inv = HsInvert()) {   // 1.12.166: invert (before the zoom / aim loop writes below)
                    if (inv & 1) st[2] = st[2] <= -32767 ? 32767 : -st[2];
                    if (inv & 2) st[3] = st[3] <= -32767 ? 32767 : -st[3];
                }
                if (g_state == 1 && HsZoomStick()) st[2] = st[3] = 0;  // 1.12.91: the zoom's stick turns no camera
                if (g_state == 1) if (u64* bw = P<u64>(out + 0x28 * i + 8)) *bw = (*bw & ~HsGameButtonMask()) | HsGameButtonAdd();  // 1.12.96: R3; 1.12.175 re-center
                if (g_state == 1) if (float k = HsAimStickScale(); k != 1.f)   // 1.12.191 Aim speed (the real stick; the loops' writes below stay)
                    for (int a = 2; a < 4; a++) st[a] = static_cast<s32>(fminf(fmaxf(static_cast<float>(st[a]) * k, -32767.f), 32767.f));
                if (g_amOn && HsAiming()) st[2] = static_cast<s32>(g_amStick);   // 1.12.57: the loop's stick X, only while the aim really is on
                if (g_amOnY && HsAiming()) st[3] = static_cast<s32>(g_amStickY); // 1.12.69: the hookshot pitch loop's stick Y
            }
    }
    return r;
}

// ---- detours -----------------------------------------------------------------------------
GuestFn o_calc, o_link, o_view, o_pcam;
// 1.10.77: the ASB blackboard's float setter (every blackboard, any thread): Link's shield ratios (no init here)
const u64 F_BBF = HS_MAIN + 0x37b9cc0;
GuestFn o_bbf;
u64 D_bbf(Ctx* c, u64 a, u64 b, u64 d) {
    if (g_state == 1) { float& v = c->S(0); v = HsOnBbFloat(c->x[0], static_cast<s32>(c->x[1]), v); }
    return o_bbf(c, a, b, d);
}
// 1.12.188: the blackboard's bool setter (bb, idx, bool): Link's IsAiming read, nothing changed
const u64 F_BBB = HS_MAIN + 0x37ba100;
GuestFn o_bbb;
u64 D_bbb(Ctx* c, u64 a, u64 b, u64 d) {
    if (g_state == 1) HsOnBbBool(c->x[0], static_cast<s32>(c->x[1]), (c->x[2] & 0xff) != 0);
    return o_bbb(c, a, b, d);
}
// snap to target (docs/findings/snap-to-target.md): the PlayerGameParam getters of AutoAimStartDist / AutoAimFromInputDirAngleRad
// (param -> float*); main.cpp SnapParam swaps the result for a pointer to 0.0 in the 3 game calls while the option is off
const u64 F_SNAP_DIST = HS_MAIN + 0xe27130, F_SNAP_ANGLE = HS_MAIN + 0xe1f170;
GuestFn o_snapDist, o_snapAngle;
u64 D_snapDist(Ctx* c, u64 a, u64 b, u64 d) {
    u64 lr = c->lr;
    u64 r = o_snapDist(c, a, b, d);
    if (g_state == 1) c->x[0] = HsSnapParam(lr, c->x[0]);
    return r;
}
u64 D_snapAngle(Ctx* c, u64 a, u64 b, u64 d) {
    u64 lr = c->lr;
    u64 r = o_snapAngle(c, a, b, d);
    if (g_state == 1) c->x[0] = HsSnapParam(lr, c->x[0]);
    return r;
}

// Hookshot's mouse camera (host/mouse_native.c, hos_mouse_camera at the start of f_80644c80): in Native mode it
// turns the third-person camera's yaw (+0x1a4) / pitch (+0x18c), degrees, by 0.1 * sensitivity per count, with its
// invert settings; in As-the-stick mode (or a camera state it doesn't drive) the mouse is the right stick, which first
// person reads anyway. In first person the Native turn goes to our view instead: the camera is set to yaw 0 / mid
// pitch and target_ok cleared (Hookshot re-seeds from it), so what it writes is this frame's turn; then put back.
// Hookshot's Field of view (hos_oot_fov, option 51, %: 100 = off) scales the gameplay camera's projection fovy. In
// first person our fov (tune) is the FOV, so it is skipped then; third person keeps Hookshot's setting.
typedef void (*FovFn)(void* proj, u64 mgr);
FovFn o_fov;
void D_fov(void* proj, u64 mgr) {
    if (g_state == 1 && (HsFpOn() || HsGcFovOn())) {  // 1.12.99: also the game's camera with its own field of view
        static u32 n = 0;
        if (HsGcFovOn() && ++n % 120 == 0) HsLog("[oot_first_person] fov hook: skipped for the game camera's own field of view, mgr fovy %.1f", Rd<float>(mgr + 0x13c) * 57.2958f);
        return;
    }
    o_fov(proj, mgr);
}
// Longshot nightly (seen in nightly-1179; hos_oot_fov and hos_mouse_camera gone): the camera code is Rust. Its names
// carry the crate's hash, so they are looked up exactly and only when the old symbols are missing; a build with another
// hash finds neither and runs as on a port without them (logged).
// Field of view: the lens site (engine::on_camera_lens, the old hos_site_camera_lens) calls lens_by(&ctx, scale,
// picture): scale = the port's Field of view (lens::SCALE, 1 = off) times the gameplay camera's fovy (guest v0, ctx
// +0x110), then a camera API override (fov_hook), then the picture factor (16:9 / window aspect on narrower windows).
// In first person scale 1 goes in: no Field of view scaling, as hos_oot_fov skipped; the override and the picture
// factor stay.
const char* const SYM_LENS_BY = "_RNvNtNtCs9ufMulZCz3R_9game_core6camera4lens7lens_by";
typedef void (*LensFn)(void* site, float scale, float picture);
LensFn o_lens;
void D_lens(void* site, float scale, float picture) {
    if (g_state == 1 && (HsFpOn() || HsGcFovOn())) {
        static u32 n = 0;
        if (HsGcFovOn() && ++n % 120 == 0) {
            u64 ctx = site ? *static_cast<u64*>(site) : 0, mgr = ctx ? *reinterpret_cast<u64*>(ctx + 0x98) : 0;
            HsLog("[oot_first_person] fov hook: lens scale %.2f skipped for the game camera's own field of view, mgr fovy %.1f",
                  scale, mgr ? Rd<float>(mgr + 0x13c) * 57.2958f : 0.f);
        }
        scale = 1.f;
    }
    o_lens(site, scale, picture);
}
typedef void (*MouseCamFn)(u64 cam);
MouseCamFn o_mcam;
volatile int* g_targetOk;   // Hookshot / Longshot re-seed from it; Triforce's mouse camera has none (1.10.71)
// Longshot nightly: game_core::camera::mouse::update(cam) is the old hos_mouse_camera (same yaw / pitch, same target it
// keeps, re-seeded from the camera when its target_ok is clear). target_ok is in a Rust static now; the update clears
// it when hos_mouse_cam_ran(state) answers 1 (camera state 3 / 4, 150 ms without a run). PortReseed makes that call
// answer 1 once, inside the update D_mcam runs (t_reseed)
const char* const SYM_MOUSE_UPDATE = "_RNvNtNtCs9ufMulZCz3R_9game_core6camera5mouse6update";
typedef int (*MouseRanFn)(int state);
MouseRanFn o_camRan;
thread_local bool t_reseed;
int D_camRan(int state) {
    int r = o_camRan(state);
    if (t_reseed) { t_reseed = false; return 1; }
    return r;
}
void PortReseed() { if (g_targetOk) *g_targetOk = 0; else if (o_camRan) t_reseed = true; }
float g_mouseYaw, g_mousePitch;   // rad, gathered for the next view update
// 1.10.71 aim diagnostic (phase 9 step 5): while aiming the ports' mouse camera leaves the aim camera's state alone
// (the mouse becomes the right stick, capped). Log the camera state / yaw / pitch and the mouse counts every 10 calls;
// the counts are taken (hos_mouse_take) and given back unchanged
typedef void (*MouseGiveFn)(int dx, int dy);
MouseGiveFn g_give;
void AimMouse(u64 cam) {
    static u32 n; static int sx, sy, calls;
    int dx = 0, dy = 0, cap = g_take ? g_take(&dx, &dy) : -1;
    float* yaw = P<float>(cam + 0x1a4); float* pit = P<float>(cam + 0x18c);
    sx += dx; sy += dy; calls++;
    if (g_give && (dx || dy)) g_give(dx, dy);
    if (++n % 10 == 0) {
        HsLog("aim pcam: cam %llx st %u yaw %.1f pit %.1f (%.1f..%.1f) counts %d %d in %d calls, captured %d",
              static_cast<unsigned long long>(cam), Rd<u32>(cam + 0x204), *yaw, *pit, Rd<float>(cam + 0x178),
              Rd<float>(cam + 0x17c), sx, sy, calls, cap);
        sx = sy = calls = 0;
    }
}
volatile u32 g_mcamCalls, g_pcamCalls;  // (g_lastSt, g_lastCam: above D_take)
void D_mcam(u64 cam) {
    struct InMcam { InMcam() { t_inMcam++; } ~InMcam() { t_inMcam--; } } inMcam;  // 1.12.166: D_take's invert
    g_mcamCalls++; g_lastCam = cam; if (cam) g_lastSt = Rd<u32>(cam + 0x204);
    // (1.12.7: the mouse working the menu turns no camera: HSML's menu takes its counts in its own hook of this function)
    if (g_state != 1 || !cam) { o_mcam(cam); return; }
    if (HsAiming()) { o_mcam(cam); return; }
    if (!HsFpOn()) {
        // 1.12.95: the walk follow on the game's camera. The port's mouse camera writes the yaw it keeps (rec 2 20:45: out
        // -42.95 every call whatever came in), re-read from the camera only with target_ok cleared (as first person does):
        // its turn goes onto the camera, then target_ok cleared so the port takes it over
        float y0 = Rd<float>(cam + 0x1a4), t = HsGcTurnTake();
        if (t != 0) {
            float y = y0 + t;
            if (y > 180) y -= 360; else if (y < -180) y += 360;
            *P<float>(cam + 0x1a4) = y;
            PortReseed();
        }
        o_mcam(cam);
        t_reseed = false;   // (the update may not have asked: camera state not 3 / 4)
        if (t != 0) {
            static u32 n = 0;
            if (++n % 20 == 0) HsLog("[oot_first_person] gc follow: yaw %.2f + %.2f -> port %.2f st %u", y0, t, Rd<float>(cam + 0x1a4), Rd<u32>(cam + 0x204));
        }
        return;
    }
    // 1.12.93 (rec 4 20:11: leaving first person the game camera jumped to yaw 0 / pitch 2.1 = the 0 / mid it was parked
    // at here; 1.12.92's plain-mode run from 0 / mid made it spin, rec 1 20:19): parked at its own values (our view,
    // the sync wrote them at its update's start), the turn = what it changed. What it keeps from these runs is our view
    float* yaw = P<float>(cam + 0x1a4); float* pit = P<float>(cam + 0x18c);
    float lo = Rd<float>(cam + 0x178), hi = Rd<float>(cam + 0x17c);
    float y0 = *yaw, p0 = *pit;
    PortReseed();
    g_calDx = g_calDy = 0; g_calOn = true;
    o_mcam(cam);
    g_calOn = false; t_reseed = false;
    float dy = *yaw - y0, dp = *pit - p0;
    if (dy > 180) dy -= 360; else if (dy < -180) dy += 360;
    (void)lo; (void)hi;
    *yaw = y0; *pit = p0;
    if (dy == dy && dp == dp && fabsf(dy) < 180 && fabsf(dp) < 180) {
        g_mouseYaw += dy * 0.0174533f;     // camera yaw + = turned left, as our look
        g_mousePitch -= dp * 0.0174533f;   // camera pitch + = from above, looking down
        g_sumCx += g_calDx; g_sumDy += dy; g_sumCy += g_calDy; g_sumDp += dp;
        if (fabsf(g_sumCx) >= 200) {
            float r = g_sumDy / g_sumCx;
            if (fabsf(r) > 0.002f && fabsf(r) < 5.f) {
                g_rYaw = g_rYawOk ? g_rYaw * 0.5f + r * 0.5f : r;
                if (!g_rYawOk) HsLog("aim mouse: free look turns %.4f deg per count left / right (the aim uses it)", r);
                g_rYawOk = true;
            }
            g_sumCx = g_sumDy = 0;
        }
        if (fabsf(g_sumCy) >= 200) {
            float r = g_sumDp / g_sumCy;
            if (fabsf(r) > 0.002f && fabsf(r) < 5.f) {
                g_rPit = g_rPitOk ? g_rPit * 0.5f + r * 0.5f : r;
                if (!g_rPitOk) HsLog("aim mouse: free look turns %.4f deg per count up / down (the aim uses it)", r);
                g_rPitOk = true;
            }
            g_sumCy = g_sumDp = 0;
        }
    }
}

// ReKarina (2.0.10, no hos_mouse_camera): its mouse camera is runtime/mouse_direct.c, oot_camera_input(ctx), a host
// call inside the game's camera update (guest ctx in rcx). When the camera fits the view it turns the camera object
// [x20 + 0xa80] by the mouse's counts, its sensitivity and invert: yaw +0xdb4, pitch +0xd9c, degrees (Hookshot's camera
// +0x1a4 / +0x18c, 0xc10 further in). In first person that turn goes to our view: measured around the original, then
// the camera put back (as D_mcam does). Aiming keeps ReKarina's own; third person runs it untouched
typedef u64 (*RkCamFn)(void* ctx);
RkCamFn o_rkcam;
volatile s64* g_rkTotal[2];   // oot_total.0 / .1: ReKarina's mouse counts so far (the log tells "moved, not turned")
// 1.12.199 (user: the menu's mouse invert did nothing in ReKarina): its camera takes the counts from
// input_direct_mouse_sample(accept, &dx, &dy) (0 / 0 while its own menu is open). Inside oot_camera_input (t_inRk) they
// are flipped as D_take flips the port's on the other ports: third person, first person (D_rkcam measures the turn they
// gave), aiming and its stick emulation alike
typedef u64 (*RkSampleFn)(u32 accept, int* dx, int* dy);
RkSampleFn o_rksample;
thread_local int t_inRk;
u64 D_rksample(u32 accept, int* dx, int* dy) {
    u64 r = o_rksample(accept, dx, dy);
    if (t_inRk && g_state == 1 && !MenuOpen() && dx && dy) {
        int inv = HsInvert();
        if (inv & 1) *dx = -*dx;
        if (inv & 2) *dy = -*dy;
    }
    return r;
}
u64 D_rkcam(void* ctx) {
    struct InRk { InRk() { t_inRk++; } ~InRk() { t_inRk--; } } inRk;
    if (g_state != 1) return o_rkcam(ctx);
    u64 x20 = static_cast<Ctx*>(ctx)->x[20];
    u64 cam = x20 ? Rd<u64>(x20 + 0xa80) : 0;
    s64 c0 = g_rkTotal[0] ? *g_rkTotal[0] : 0, c1 = g_rkTotal[1] ? *g_rkTotal[1] : 0;
    if (!HsFpOn() || HsAiming() || !cam) {
        u64 r = o_rkcam(ctx);
        // 1.12.199: the mouse moved (View follows walk waits after you look, as on the other ports' mouse camera)
        if (g_rkTotal[0] && (*g_rkTotal[0] != c0 || *g_rkTotal[1] != c1)) g_mouseCamTick = Ticks();
        // 1.12.199 (user: View follows walk did nothing in ReKarina): the walk follow's yaw for the game's camera, onto its
        // yaw after ReKarina's own turn (as D_mcam on the other ports; the mouse's turn writes the same field)
        if (!HsFpOn() && cam) {
            float t = HsGcTurnTake();
            if (t != 0) {
                float* yaw = P<float>(cam + 0xdb4);
                float y = *yaw + t;
                if (y > 180) y -= 360; else if (y < -180) y += 360;
                *yaw = y;
                static u32 n = 0;
                if (++n % 20 == 0) HsLog("[oot_first_person] gc follow (ReKarina): yaw + %.2f -> %.2f", t, y);
            }
        }
        return r;
    }
    float* yaw = P<float>(cam + 0xdb4); float* pit = P<float>(cam + 0xd9c);
    float y0 = *yaw, p0 = *pit;
    // 1.12.198 (user, ReKarina 2026-12-09: talking, the mouse looked up / down only): it turns the camera only while the
    // camera fits the view shown (view yaw x20 + 0x52c / pitch + 0x528 against the camera's, within a few deg); else the
    // mouse goes to its stick emulation (oot_inject), which our view never sees (a talk's camera shows another view). In
    // first person the view is ours: the view's pair is the camera's for the call, put back after
    float* vy = P<float>(x20 + 0x52c); float* vp = P<float>(x20 + 0x528);
    float vy0 = *vy, vp0 = *vp;
    *vy = y0; *vp = p0;
    u64 r = o_rkcam(ctx);
    *vy = vy0; *vp = vp0;
    float dy = *yaw - y0, dp = *pit - p0;
    if (dy > 180) dy -= 360; else if (dy < -180) dy += 360;
    *yaw = y0; *pit = p0;
    if (dy == dy && dp == dp && fabsf(dy) < 180 && fabsf(dp) < 180 && (dy != 0 || dp != 0)) {
        g_mouseYaw += dy * 0.0174533f;     // camera yaw + = turned left, as our look
        g_mousePitch -= dp * 0.0174533f;   // camera pitch + = from above, looking down
        g_mouseCamTick = Ticks();
        static bool said;
        if (!said) { said = true; HsLog("mouse: ReKarina's mouse camera turns the first-person view (first turn %.2f / %.2f deg)", dy, dp); }
    } else if (g_rkTotal[0] && (*g_rkTotal[0] != c0 || *g_rkTotal[1] != c1)) {
        static u32 n;
        if (n++ % 600 == 0) HsLog("mouse: moved but ReKarina's camera did not turn in first person (%u times): it took the mouse as the stick (the camera did not fit the view)", n);
    }
    return r;
}

u64 D_link(Ctx* c, u64 a, u64 b, u64 d) {
    if (Ready()) { InHook h(c); HsOnActor(c->x[0]); }
    return o_link(c, a, b, d);
}
u64 D_calc(Ctx* c, u64 a, u64 b, u64 d) {
    if (c->lr != G(LR_CALC) || !Ready()) return o_calc(c, a, b, d);   // (G: the port's address, hsml_mod.hpp)
    u64 x19 = c->x[19];
    { InHook h(c); HsOnCalc(x19); }
    u64 r = o_calc(c, a, b, d);
    { InHook h(c); HsOnPostCalc(x19); }
    return r;
}
u64 D_pcam(Ctx* c, u64 a, u64 b, u64 d) {
    g_pcamCalls++;
    // 1.10.72 aim diagnostic: the camera the player camera update gets while aiming
    if (Ready() && HsAimDiag() & 2 && c->x[0]) AimMouse(c->x[0]);
    if (Ready()) { InHook h(c); HsOnPlayerCam(c->x[0]); }
    return o_pcam(c, a, b, d);
}
u64 D_view(Ctx* c, u64 a, u64 b, u64 d) {
    u64 mgr = c->x[0];
    if (Ready()) { InHook h(c); HsOnViewEnter(mgr); }
    u64 r = o_view(c, a, b, d);
    if (Ready()) { InHook h(c); TunePoll(); SettingsPoll(); HsPresetPoll(); HsOnView(mgr); }
    return r;
}

// ---- 1.12.113 sprint (src/sprint.inc): Link's update f_804caa80; after f_804ca890 returns to main+0x4ae6c0 (just
// before the sprint start read at main+0x4ae7a0) the controlled player's input word gets bit 0x10 until the update
// returns; f_80c225d0 (keep sprinting, its only read of that bit at main+0xc07f40) gets it for its call ----
const u64 F_SPR_UPDATE = HS_MAIN + 0x4aaa80, F_SPR_PRE = HS_MAIN + 0x4aa890, LR_SPR_PRE = HS_MAIN + 0x4ae6c0, F_SPR_KEEP = HS_MAIN + 0xc025d0;
GuestFn o_sprUpd, o_sprPre, o_sprKeep;
thread_local u64 t_sprWord;  // the word whose bit the pre hook set in the update running on this thread
u64 D_sprUpd(Ctx* c, u64 a, u64 b, u64 d) {
    u64 saved = t_sprWord;
    t_sprWord = 0;
    u64 r = o_sprUpd(c, a, b, d);
    HsSprintClear(t_sprWord);
    t_sprWord = saved;
    return r;
}
u64 D_sprPre(Ctx* c, u64 a, u64 b, u64 d) {
    u64 lr = c->lr, p = c->x[19];  // x19 (callee-saved): the update's player
    u64 r = o_sprPre(c, a, b, d);
    if (lr == G(LR_SPR_PRE) && !t_sprWord) t_sprWord = HsSprintSet(p);
    return r;
}
u64 D_sprKeep(Ctx* c, u64 a, u64 b, u64 d) {
    u64 w = HsSprintSet(c->x[0]);
    u64 r = o_sprKeep(c, a, b, d);
    HsSprintClear(w);
    return r;
}

// ---- the page in HSML's menu (hsml_menu.hpp) ----
volatile LONG g_keyCap = -1;   // binding recording its PC key
volatile u64 g_menuPad;        // the buttons held on all pads, as HSML read them
bool g_passPadFile;
void PageDraw(void*) { FpMenuPage(); }
int PageDirty(void*) { return FpMenuDirty(); }
void PageSave(void*) { FpMenuSave(); }
void PageOverlay(void*) { FpDrawCrosshair(); }
int PageOverlayWanted(void*) { return FpCrosshair(); }
// the game window's keys and wheel (window thread) and the pads' buttons (game thread)
int PageInput(void*, int kind, int a, int b) {
    switch (kind) {
        case HSML_IN_KEY_DOWN: {   // the bindings' PC keys (1.10.61; menu default Home)
            LONG cap = g_keyCap;
            if (cap >= 0) { HsBindSetKey(cap, a == VK_ESCAPE ? 0 : a); g_keyCap = -1; return 1; }
            if (a == HsBindKey(1)) { HsmlMenuOpen(); return 1; }
            if (a == HsBindKey(0)) { HsKeyFire(0); return 1; }
            if (a == HsBindKey(2)) { HsKeyFire(2); HsKeyHeld(2, true); return 1; }  // 1.10.75 walk
            if (a == HsBindKey(3)) { HsKeyFire(3); HsKeyHeld(3, true); return 1; }  // 1.12.113 sprint
            if (a == HsBindKey(5)) { HsKeyFire(5); return 1; }  // 1.12.175 re-center
            return 0;
        }
        case HSML_IN_KEY_UP:
            if (a == HsBindKey(2)) { HsKeyHeld(2, false); return 1; }
            if (a == HsBindKey(3)) { HsKeyHeld(3, false); return 1; }
            return 0;
        case HSML_IN_FOCUS_LOST: HsKeyHeld(2, false); HsKeyHeld(3, false); return 0;  // no key-up comes when the window loses focus
        case HSML_IN_WHEEL: HsWheel(a); return 0;  // 1.12.89 zoom (menu closed; the game still gets it)
        case HSML_IN_PAD:
            g_menuPad = static_cast<u32>(a) | (static_cast<u64>(static_cast<u32>(b)) << 32);
            if (!HsmlMenuIsOpen()) g_keyCap = -1;
            return HsmlMenuTakesPad() && HsCapturingPad();   // a binding row records its buttons: not the menu's press
    }
    return 0;
}

bool Init(const char* modDir) {
    snprintf(g_tunePath, sizeof g_tunePath, "%s" FP_SEP "hsfp_tune.bin", GameDir());
    snprintf(g_setPath, sizeof g_setPath, "%s" FP_SEP "oot_immersive_camera.txt", GameDir());
    snprintf(g_testPath, sizeof g_testPath, "%s" FP_SEP "hsfp_test.txt", GameDir());  // 1.12.82 test pad
    { WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExA(g_testPath, GetFileExInfoStandard, &a)) g_testTime = a.ftLastWriteTime; }  // a left-over script doesn't run
    snprintf(g_fpPath, sizeof g_fpPath, "%s" FP_SEP "oot_immersive_camera_state.txt", GameDir());  // 1.12.78
    // HSML 2.1 (Phase 5c): HSML's offline page check (hsml: sh build.sh ui-check-mod) loads this DLL with the port
    // "offline" and no game (every f_ is missing there): the settings file in modDir if there is one (its
    // menu_advanced / menu_debug show the Advanced rows / the Debug tab), else the defaults; the page; no hooks. (A Save
    // on the page writes nothing there: the settings file of the game folder was never read)
    if (!strcmp(PortName(), "offline")) {
        PresetDirInit(modDir);
        std::vector<char> text;
        char sp[MAX_PATH]; snprintf(sp, sizeof sp, "%s" FP_SEP "oot_immersive_camera.txt", modDir);
        if (FILE* f = fopen(sp, "rb")) {
            char chunk[4096]; size_t got;
            while ((got = fread(chunk, 1, sizeof chunk, f)) > 0) text.insert(text.end(), chunk, chunk + got);
            fclose(f);
        }
        text.push_back(0);
        HsSettingsParse(text.data());   // (an empty text: the defaults, the action groups among them)
        static const HsmlMenuExtra extra = {PageOverlay, PageOverlayWanted, PageInput};
        bool menu = HsmlMenuRegister(HsmlApiGet(), "immersive-camera", PageDraw, PageDirty, PageSave, nullptr, &extra);
        HsLog("offline page check: settings %s, page %s", text.size() > 1 ? sp : "the defaults", menu ? "registered" : "NOT registered");
        return menu;
    }
    {   // 0.9.0 (renamed to Immersive Camera): the files of the old name are taken over once (renamed), so settings stay
        const char* olds[2] = {"oot_first_person.txt", "oot_first_person_state.txt"};
        const char* news[2] = {g_setPath, g_fpPath};
        for (int i = 0; i < 2; i++) {
            char o[MAX_PATH]; snprintf(o, sizeof o, "%s" FP_SEP "%s", GameDir(), olds[i]);
            if (GetFileAttributesA(news[i]) == INVALID_FILE_ATTRIBUTES && GetFileAttributesA(o) != INVALID_FILE_ATTRIBUTES)
                HsLog("settings: %s -> %s: %s", olds[i], news[i], MoveFileA(o, news[i]) ? "taken over" : "could not rename");
        }
    }
    HsLog("immersive-camera (HSML mod) from %s", modDir);
    PresetDirInit(modDir);
    for (const char* old : {"immersive-first-person.asi", "hsfp.asi"})   // the early .asi test build (OptiScaler's plugins)
        if (GetModuleHandleA(old)) {
            HsLog("%s is loaded too (bin\\OptiScaler\\plugins): delete it; this copy stays off", old);
            HsmlApiGet()->Log("immersive-camera", "old .asi in bin\\OptiScaler\\plugins is loaded: delete it");
            return false;
        }
    const u64 need[] = {F_CALC, F_LINK, F_VIEW, F_PCAM};
    for (u64 g : need) if (!HostOfGuest(g)) { HsLog("f_%llx missing (Hookshot build changed): not installed", static_cast<unsigned long long>(g)); return false; }
    o_calc = HookGuest("calc", F_CALC, reinterpret_cast<void*>(D_calc));
    o_link = HookGuest("link", F_LINK, reinterpret_cast<void*>(D_link));
    o_pcam = HookGuest("pcam", F_PCAM, reinterpret_cast<void*>(D_pcam));
    o_view = HookGuest("view", F_VIEW, reinterpret_cast<void*>(D_view));
    bool ok = o_calc && o_link && o_pcam && o_view;
    o_bbf = HostOfGuest(F_BBF) ? HookGuest("bbfloat", F_BBF, reinterpret_cast<void*>(D_bbf)) : nullptr;  // 1.10.77
    o_bbb = HostOfGuest(F_BBB) ? HookGuest("bbbool", F_BBB, reinterpret_cast<void*>(D_bbb)) : nullptr;  // 1.12.188
    if (!o_bbb) HsLog("bbbool: f_%llx not hooked: the aim follows the states / clips", static_cast<unsigned long long>(F_BBB));
    if (!o_bbf) HsLog("bbfloat: f_%llx not hooked: the shield follows the game camera", static_cast<unsigned long long>(F_BBF));
    o_snapDist = HostOfGuest(F_SNAP_DIST) ? HookGuest("snapdist", F_SNAP_DIST, reinterpret_cast<void*>(D_snapDist)) : nullptr;
    o_snapAngle = HostOfGuest(F_SNAP_ANGLE) ? HookGuest("snapangle", F_SNAP_ANGLE, reinterpret_cast<void*>(D_snapAngle)) : nullptr;
    HsLog("snap to target: %s", o_snapDist && o_snapAngle ? "getters hooked (the menu's Snap to target works)"
                                                         : "getters not hooked: Snap to target does nothing");
    void* npad[5] = {reinterpret_cast<void*>(D_npad<0>), reinterpret_cast<void*>(D_npad<1>), reinterpret_cast<void*>(D_npad<2>),
                     reinterpret_cast<void*>(D_npad<3>), reinterpret_cast<void*>(D_npad<4>)};
    int nm = 0;
    for (int i = 0; i < 5; i++) {
        bool moved = false;
        bool onThunk;
        u64 g = HsmlBehindThunk(HostOfGuest, T_NPAD[i], F_NPAD[i], &moved, &onThunk);
        if (!g) { HsLog("npad %d: not found in this build (not through its thunk f_%llx, and f_%llx not taken as a guess)", i,
                        static_cast<unsigned long long>(T_NPAD[i]), static_cast<unsigned long long>(F_NPAD[i])); continue; }
        if (onThunk) HsLog("npad %d: on its thunk f_%llx (it looks its target up when it runs)", i, static_cast<unsigned long long>(g));
        else if (moved) HsLog("npad %d: f_%llx in this build (through its thunk f_%llx; f_%llx where this was made)", i,
                         static_cast<unsigned long long>(g), static_cast<unsigned long long>(T_NPAD[i]), static_cast<unsigned long long>(F_NPAD[i]));
        if ((o_npad[i] = HookGuest("npad", g, npad[i]))) nm++;
    }
    if (nm < 5) HsLog("npad: %d of 5 hooked: the game may still see buttons while the menu is open", nm);
    if (ok) {  // 1.12.113 sprint; 1.12.114: always hooked (HsFpInit, which checks the sprint sites, runs later, on the first
        // game frame: the hooks then did nothing). The detours act only once that check passed (SprintWant: g_sprintOk)
        bool have = HostOfGuest(F_SPR_UPDATE) && HostOfGuest(F_SPR_PRE) && HostOfGuest(F_SPR_KEEP);
        if (have) {
            o_sprUpd = HookGuest("sprint update", F_SPR_UPDATE, reinterpret_cast<void*>(D_sprUpd));
            o_sprPre = HookGuest("sprint start", F_SPR_PRE, reinterpret_cast<void*>(D_sprPre));
            o_sprKeep = HookGuest("sprint keep", F_SPR_KEEP, reinterpret_cast<void*>(D_sprKeep));
        }
        HsLog("sprint: %s", o_sprUpd && o_sprPre && o_sprKeep ? "hooked (Controls: Sprint)" : "not hooked: the Sprint binding does nothing");
    }
    const HsmlApi* api = HsmlApiGet();
    static const HsmlMenuExtra extra = {PageOverlay, PageOverlayWanted, PageInput};
    bool menu = HsmlMenuRegister(api, "immersive-camera", PageDraw, PageDirty, PageSave, nullptr, &extra);
    HsLog("settings page: %s", menu ? "in the HSML menu (with the crosshair dot and the bindings' PC keys)"
                                    : "none (no HSML menu here: HSML before 2.0, or hsml-ui.dll missing / off); the settings file works, the PC keys and the crosshair dot don't");
    if (ok && api->size >= offsetof(HsmlApi, HookHost) + sizeof(void*)) {
        u64 mc = api->HostSym("hos_mouse_camera");
        g_targetOk = reinterpret_cast<volatile int*>(api->HostSym("target_ok"));
        g_take = reinterpret_cast<MouseTakeFn>(api->HostSym("hos_mouse_take"));
        g_give = reinterpret_cast<MouseGiveFn>(api->HostSym("hos_mouse_give_back"));
        if (!g_take || !g_give) g_take = nullptr, g_give = nullptr;
        bool rustMouse = false;
        if (!mc) {   // Longshot nightly: its Rust mouse camera, only with the re-seed (without it the update writes the
            // target it kept, and the turn read back would be the gap to our view)
            u64 upd = api->HostSym(SYM_MOUSE_UPDATE), ran = api->HostSym("hos_mouse_cam_ran");
            if (upd && ran) o_camRan = reinterpret_cast<MouseRanFn>(api->HookHost("immersive-camera", ran, reinterpret_cast<void*>(D_camRan)));
            if (o_camRan) { mc = upd; rustMouse = true; }
            else HsLog("mouse: hos_mouse_camera missing; mouse::update %s, hos_mouse_cam_ran %s", upd ? "found" : "not found",
                       ran ? "found but not hooked" : "not found");
        }
        o_mcam = mc ? reinterpret_cast<MouseCamFn>(api->HookHost("immersive-camera", mc, reinterpret_cast<void*>(D_mcam))) : nullptr;
        u64 rk = mc ? 0 : api->HostSym("oot_camera_input");   // ReKarina
        if (rk) {
            g_rkTotal[0] = reinterpret_cast<volatile s64*>(api->HostSym("oot_total.0"));
            g_rkTotal[1] = g_rkTotal[0] ? reinterpret_cast<volatile s64*>(api->HostSym("oot_total.1")) : nullptr;
            if (!g_rkTotal[1]) g_rkTotal[0] = nullptr;
            o_rkcam = reinterpret_cast<RkCamFn>(api->HookHost("immersive-camera", rk, reinterpret_cast<void*>(D_rkcam)));
            u64 smp = o_rkcam ? api->HostSym("input_direct_mouse_sample") : 0;   // 1.12.199: the menu's mouse invert
            o_rksample = smp ? reinterpret_cast<RkSampleFn>(api->HookHost("immersive-camera", smp, reinterpret_cast<void*>(D_rksample))) : nullptr;
            HsLog("mouse: %s (counts %s, invert %s, walk follow on its camera)", o_rkcam ? "ReKarina's mouse camera (oot_camera_input) turns the first-person view"
                                                   : "ReKarina's oot_camera_input not hooked: in first person the mouse does not turn the view",
                  g_rkTotal[0] ? "seen" : "not seen", o_rksample ? "hooked" : "not hooked (the menu's mouse invert does nothing here)");
        } else if (rustMouse)
            HsLog("mouse: %s", o_mcam ? "the port's Native mouse camera turns the first-person view (its Mouse camera option on; Longshot's game_core::camera::mouse::update, re-seed through hos_mouse_cam_ran)"
                                      : "game_core::camera::mouse::update not hooked: in first person the mouse works only as the right stick");
        else
            HsLog("mouse: %s (target_ok %s, mouse take %s)", o_mcam ? "the port's Native mouse camera turns the first-person view (its Mouse camera option on)"
                                      : "hos_mouse_camera not found: in first person the mouse works only as the right stick",
                  g_targetOk ? "yes" : "no", g_take ? "yes" : "no");
        u64 mt = api->HostSym("hos_mouse_take");   // 1.12.57: g_take becomes the original behind D_take
        MouseTakeFn ot = (mt && g_take) ? reinterpret_cast<MouseTakeFn>(api->HookHost("immersive-camera", mt, reinterpret_cast<void*>(D_take))) : nullptr;
        if (ot) { g_take = ot; g_takeHooked = true; }
        HsLog("aim mouse: %s", g_takeHooked ? "aiming in first person: the closed yaw loop (aimLoop), up / down the aim's pitch"
                                            : "hos_mouse_take not hooked: aiming keeps Triforce's mouse stick");
        u64 fv = api->HostSym("hos_oot_fov");
        o_fov = fv ? reinterpret_cast<FovFn>(api->HookHost("immersive-camera", fv, reinterpret_cast<void*>(D_fov))) : nullptr;
        u64 lb = fv ? 0 : api->HostSym(SYM_LENS_BY);   // Longshot nightly: the lens with the port's scale
        o_lens = lb ? reinterpret_cast<LensFn>(api->HookHost("immersive-camera", lb, reinterpret_cast<void*>(D_lens))) : nullptr;
        if (o_fov || fv)
            HsLog("fov: %s", o_fov ? "Hookshot's Field of view applies to third person, fov (tune) to first person"
                                    : "hos_oot_fov not hooked: Hookshot's Field of view also scales first person");
        else
            HsLog("fov: %s", o_lens ? "Longshot's Field of view (camera::lens::lens_by scale) applies to third person, fov (tune) to first person"
                             : lb ? "camera::lens::lens_by not hooked: the port's Field of view also scales first person"
                                  : "neither hos_oot_fov nor camera::lens::lens_by found: the port's Field of view (if any) also scales first person");
    }
    if (!ok) g_state = -1;   // the detours that did install only pass through
    HsLog("%s (Hookshot): %s", g_fpVersion, ok ? "hooks installed" : "HOOKS MISSING: off");
    return ok;
}

}  // namespace

void HsCaptureKey(int bind) { g_keyCap = bind; }
int HsCapturingKey() { return g_keyCap; }
void HsKeyName(int vk, char* out, int cap) {
    if (!vk) { snprintf(out, cap, "none"); return; }
#ifdef _WIN32
    LONG sc = static_cast<LONG>(MapVirtualKeyA(vk, MAPVK_VK_TO_VSC)) << 16;
    switch (vk) {  // extended keys; else the number pad key on the same scan code is named
        case VK_HOME: case VK_END: case VK_INSERT: case VK_DELETE: case VK_PRIOR: case VK_NEXT: case VK_LEFT: case VK_RIGHT:
        case VK_UP: case VK_DOWN: case VK_DIVIDE: case VK_NUMLOCK: case VK_RCONTROL: case VK_RMENU: sc |= 1 << 24; break;
    }
    if (!GetKeyNameTextA(sc, out, cap)) snprintf(out, cap, "key %d", vk);
#else   // Linux: the keys stay Windows virtual keys (HSML's menu passes them so on every system); their English names
    static const struct { int vk; const char* name; } kNames[] = {
        {0x08, "Backspace"}, {0x09, "Tab"}, {0x0d, "Enter"}, {0x10, "Shift"}, {0x11, "Ctrl"}, {0x12, "Alt"}, {0x13, "Pause"},
        {0x14, "Caps Lock"}, {0x1b, "Esc"}, {0x20, "Space"}, {0x21, "Page Up"}, {0x22, "Page Down"}, {0x23, "End"}, {0x24, "Home"},
        {0x25, "Left"}, {0x26, "Up"}, {0x27, "Right"}, {0x28, "Down"}, {0x2d, "Insert"}, {0x2e, "Delete"}, {0x6a, "Num *"},
        {0x6b, "Num +"}, {0x6d, "Num -"}, {0x6e, "Num Del"}, {0x6f, "Num /"}, {0x90, "Num Lock"}, {0x91, "Scroll Lock"},
        {0xa0, "Shift"}, {0xa1, "Right Shift"}, {0xa2, "Ctrl"}, {0xa3, "Right Ctrl"}, {0xa4, "Alt"}, {0xa5, "Right Alt"},
        {0xba, ";"}, {0xbb, "="}, {0xbc, ","}, {0xbd, "-"}, {0xbe, "."}, {0xbf, "/"}, {0xc0, "`"}, {0xdb, "["}, {0xdc, "\\"},
        {0xdd, "]"}, {0xde, "'"},
    };
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) { snprintf(out, cap, "%c", vk); return; }
    if (vk >= 0x60 && vk <= 0x69) { snprintf(out, cap, "Num %d", vk - 0x60); return; }
    if (vk >= 0x70 && vk <= 0x87) { snprintf(out, cap, "F%d", vk - 0x6f); return; }
    for (auto& k : kNames) if (k.vk == vk) { snprintf(out, cap, "%s", k.name); return; }
    snprintf(out, cap, "key %d", vk);
#endif
}
u64 HsMenuPadButtons() { return g_menuPad; }
bool HsPassPadFile() { return g_passPadFile; }
void HsSetPassPadFile(bool on) { g_passPadFile = on; }

// ---- menu: save the settings file (no reload of our own write) ----
void HsSaveSettings() {
    // 1.12.78: never before the file was read once (it would write the defaults over it), whole or not at all, any size
    if (!g_setBooted) { HsLog("settings: not saved, %s not read yet", g_setPath); return; }
    std::vector<char> buf = SettingsTextAll(-1);
    if (!WriteWhole(g_setPath, buf.data(), buf.size())) { HsLog("settings: could not write %s (the old file stays)", g_setPath); return; }
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (GetFileAttributesExA(g_setPath, GetFileExInfoStandard, &a)) g_setTime = a.ftLastWriteTime;
    HsSettingsSaved();
    HsLog("settings: saved %s (%zu bytes)", g_setPath, buf.size());
}
// 1.12.78: first person on / off on every change (main.cpp FpStateStep, game thread)
void HsFpStateWrite(const char* text, size_t n) {   // 1.12.147: + camera distances
    if (!WriteWhole(g_fpPath, text, n)) HsLog("state file: could not write %s", g_fpPath);
}

// ---- presets (1.10.76, phase 9 step 7): <mod>\presets\<name>.txt (1.12.135; was <Triforce>\presets\), settings text with only some parts ----
char g_presetDir[MAX_PATH];  // set by PresetDirInit (Init)
namespace {
char g_presetMsg[160];
char g_presetLoad[48];
volatile LONG g_presetReq;
const char* const PART_NAME[5] = {"camera", "re-centering", "buttons", "general", "items + shield"};  // 1.10.77: 5th
void PartList(int parts, char* out, size_t cap) {
    out[0] = 0;
    for (int i = 0; i < 5; i++)
        if (parts & (1 << i)) { size_t l = strlen(out); snprintf(out + l, cap - l, "%s%s", l ? ", " : "", PART_NAME[i]); }
}
bool PresetPath(const char* name, char* out, size_t cap, bool mkdir) {
    size_t n = strlen(name);
    if (!n || n > 40 || name[0] == ' ' || name[n - 1] == ' ') return false;
    for (const char* c = name; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == ' ' || *c == '-' || *c == '_')) return false;
    if (mkdir) CreateDirectoryA(g_presetDir, nullptr);
    snprintf(out, cap, "%s" FP_SEP "%s.txt", g_presetDir, name);
    return true;
}
}  // namespace
// 1.12.135 (user): the presets live in the mod's own folder (<mod>\presets\, one folder to install / remove; was
// <Triforce>\presets\). The old folder's .txt files are moved over once (a name already there stays in the old folder),
// the old folder goes if that left it empty
void PresetDirInit(const char* modDir) {
    snprintf(g_presetDir, sizeof g_presetDir, "%s" FP_SEP "presets", modDir);
    char old[MAX_PATH]; snprintf(old, sizeof old, "%s" FP_SEP "presets", GameDir());
    if (!_stricmp(old, g_presetDir)) return;
    char pat[MAX_PATH]; snprintf(pat, sizeof pat, "%s" FP_SEP "*.txt", old);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    CreateDirectoryA(g_presetDir, nullptr);
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char from[MAX_PATH], to[MAX_PATH];
        snprintf(from, sizeof from, "%s" FP_SEP "%s", old, fd.cFileName);
        snprintf(to, sizeof to, "%s" FP_SEP "%s", g_presetDir, fd.cFileName);
        bool ok = GetFileAttributesA(to) == INVALID_FILE_ATTRIBUTES && MoveFileA(from, to);
        HsLog("presets: %s -> %s: %s", from, to, ok ? "moved" : "kept (a preset of that name is there already, or could not move)");
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    RemoveDirectoryA(old);  // only when empty
}
int HsPresetList(char (*names)[48], int max) {
    char pat[MAX_PATH]; snprintf(pat, sizeof pat, "%s" FP_SEP "*.txt", g_presetDir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        size_t l = strlen(fd.cFileName);
        if (l < 5 || l - 4 >= 48) continue;
        memcpy(names[n], fd.cFileName, l - 4); names[n][l - 4] = 0;
        n++;
    } while (n < max && FindNextFileA(h, &fd));
    FindClose(h);
    for (int i = 1; i < n; i++)   // by name, case-insensitive
        for (int j = i; j > 0 && _stricmp(names[j - 1], names[j]) > 0; j--) { char t[48]; memcpy(t, names[j], 48); memcpy(names[j], names[j - 1], 48); memcpy(names[j - 1], t, 48); }
    return n;
}
bool HsPresetSave(const char* name, int parts) {
    char path[MAX_PATH];
    if (!PresetPath(name, path, sizeof path, true)) { snprintf(g_presetMsg, sizeof g_presetMsg, "Not saved: use 1-40 letters, digits, spaces, - or _."); return false; }
    std::vector<char> buf = SettingsTextAll(parts);  // 1.12.78: any size, whole or not at all
    size_t n = buf.size();
    if (!WriteWhole(path, buf.data(), n)) { snprintf(g_presetMsg, sizeof g_presetMsg, "Could not write %s", path); HsLog("presets: could not write %s", path); return false; }
    char pl[80]; PartList(parts, pl, sizeof pl);
    snprintf(g_presetMsg, sizeof g_presetMsg, "Saved preset %s (%s).", name, pl);
    HsLog("presets: saved %s (%s, %zu bytes)", path, pl, n);
    return true;
}
void HsPresetLoad(const char* name) {
    snprintf(g_presetLoad, sizeof g_presetLoad, "%s", name);
    InterlockedExchange(&g_presetReq, 1);
}
bool HsPresetDelete(const char* name) {
    char path[MAX_PATH];
    if (!PresetPath(name, path, sizeof path, false)) return false;
    bool ok = DeleteFileA(path) != 0;
    snprintf(g_presetMsg, sizeof g_presetMsg, ok ? "Deleted preset %s." : "Could not delete preset %s.", name);
    HsLog("presets: %s %s", ok ? "deleted" : "could not delete", path);
    return ok;
}
const char* HsPresetMsg() { return g_presetMsg; }
void HsPresetPoll() {   // view update (game thread): the menu's Load
    if (!InterlockedExchange(&g_presetReq, 0)) return;
    char name[48]; snprintf(name, sizeof name, "%s", g_presetLoad);
    char path[MAX_PATH];
    FILE* f = PresetPath(name, path, sizeof path, false) ? fopen(path, "rb") : nullptr;
    if (!f) { snprintf(g_presetMsg, sizeof g_presetMsg, "Could not read preset %s.", name); return; }
    std::vector<char> buf;
    char tmp[4096]; size_t got;
    while ((got = fread(tmp, 1, sizeof tmp, f)) > 0) buf.insert(buf.end(), tmp, tmp + got);
    fclose(f);
    buf.push_back(0);
    int parts = HsPresetApply(buf.data());
    char pl[80]; PartList(parts, pl, sizeof pl);
    if (parts) snprintf(g_presetMsg, sizeof g_presetMsg, "Loaded preset %s (%s). Press Save to keep it for the next start.", name, pl);
    else snprintf(g_presetMsg, sizeof g_presetMsg, "Preset %s holds nothing this version knows.", name);
    HsLog("presets: loaded %s (%s)", path, parts ? pl : "nothing");
}

// ---- platform API ------------------------------------------------------------------------
u32 HsMouseCamCalls() { return g_mcamCalls; }
void HsAimMouse(int* dx, int* dy) {   // 1.12.57 (view update): counts since the last call, plus what is still pending
    if (g_takeHooked && g_take) { int x = 0, y = 0; g_take(&x, &y); InterlockedExchangeAdd(&g_amDx, x); InterlockedExchangeAdd(&g_amDy, y); }
    *dx = InterlockedExchange(&g_amDx, 0); *dy = InterlockedExchange(&g_amDy, 0);
}
bool HsAimMouseAvail() { return g_takeHooked; }
bool HsRkMouseMoved() {   // 1.12.198: the aim's start-only pitch loop ends when you move the mouse (aim.inc)
    static s64 l0, l1;
    if (!g_rkTotal[0] || !g_rkTotal[1]) return false;
    s64 a = *g_rkTotal[0], b = *g_rkTotal[1];
    bool m = a != l0 || b != l1;
    l0 = a; l1 = b;
    return m;
}
bool HsAimMouseScale(float* yaw, float* pitch) {   // 1.12.65: deg per count as the free look turns (yaw + = left, pitch + = down)
    if (!g_rYawOk) return false;
    *yaw = g_rYaw; *pitch = g_rPitOk ? g_rPit : fabsf(g_rYaw);
    return true;
}
void HsAimStickY(float y, bool on) {
    y = fminf(fmaxf(y, -1.f), 1.f);
    InterlockedExchange(&g_amStickY, static_cast<LONG>(lroundf(y * 32767.f)));
    InterlockedExchange(&g_amOnY, on ? 1 : 0);
}
void HsAimStick(float x, bool on) {
    x = fminf(fmaxf(x, -1.f), 1.f);
    InterlockedExchange(&g_amStick, static_cast<LONG>(lroundf(x * 32767.f)));
    InterlockedExchange(&g_amOn, on ? 1 : 0);
}
u64 HsMouseCamTick() { return g_mouseCamTick; }  // 1.12.90
bool HsBbBoolHooked() { return o_bbb != nullptr; }  // 1.12.188
void HsMouseLook(float* yaw, float* pitch) {   // called from the view update (same game thread as the camera's)
    static u32 n, m0, p0;
    int d = HsAimDiag();
    if (d & 2 && ++n % 30 == 0) {   // 1.10.72: aiming: who runs (mouse camera / player camera calls since), last mouse camera
        HsLog("aim view: on %d ranged %d aimGame %d special %d; mcam %u calls (last %llx st %u), pcam %u calls",
              d & 1, (d >> 1) & 1, (d >> 2) & 1, (d >> 3) & 1, g_mcamCalls - m0, static_cast<unsigned long long>(g_lastCam),
              g_lastSt, g_pcamCalls - p0);
        m0 = g_mcamCalls; p0 = g_pcamCalls;
    }
    *yaw = g_mouseYaw; *pitch = g_mousePitch;
    g_mouseYaw = g_mousePitch = 0;
    // 1.12.158: counts D_take kept from the port's mouse stick, at the free look's deg per count (yaw + = left; the camera's
    // pitch + = down, our pitch the other way), as D_mcam turns them
    int tx = InterlockedExchange(&g_tkDx, 0), ty = InterlockedExchange(&g_tkDy, 0);
    if ((tx || ty) && g_rYawOk) {
        float rp = g_rPitOk ? g_rPit : fabsf(g_rYaw);
        *yaw += tx * g_rYaw * 0.0174533f;
        *pitch -= ty * rp * 0.0174533f;
    }
}

// ---- offline settings test (sh hookshot/build.sh settings-test; settings_test.cpp loads this DLL without the game) ----
// Reads a settings file (preset 0) or a preset (1) as the game would, writes what a Save / Save preset would write to
// out. Returns the lines not understood, -1 = in not read, -2 = out not written. Touches only the settings globals
int HsSettingsBad();
extern "C" __declspec(dllexport) int HsfpSettingsRoundTrip(const char* in, const char* out, int preset) {
    FILE* f = fopen(in, "rb");
    if (!f) return -1;
    std::vector<char> text;
    char chunk[4096]; size_t got;
    while ((got = fread(chunk, 1, sizeof chunk, f)) > 0) text.insert(text.end(), chunk, chunk + got);
    fclose(f);
    text.push_back(0);
    int parts = -1;
    if (preset) parts = HsPresetApply(text.data()); else HsSettingsParse(text.data());
    int bad = HsSettingsBad();
    std::vector<char> buf = SettingsTextAll(preset ? parts : -1);
    f = fopen(out, "wb");
    if (!f) return -2;
    bool ok = fwrite(buf.data(), 1, buf.size(), f) == buf.size();
    return fclose(f) == 0 && ok ? bad : -2;
}
// 1.12.157 (phase 15a, test A27): after HsfpSettingsRoundTrip, each of the 4 slots (Link x camera mode) into the fields:
// they hold that slot's values, and a file without [slot] lines plays as its plain lines say in every slot. Returns the
// mismatches; rep: a line for the test's output
int HsSlotCheck(char* rep, int cap);
extern "C" __declspec(dllexport) int HsfpSlotCheck(char* rep, int cap) { return HsSlotCheck(rep, cap); }
// 1.12.160 (phase 15b, A26 / A28 storage half): after the slot check, the menu header's edit of one slot (hooks_hs.inc)
int HsHeaderCheck(char* rep, int cap);
extern "C" __declspec(dllexport) int HsfpHeaderCheck(char* rep, int cap) { return HsHeaderCheck(rep, cap); }

extern "C" __declspec(dllexport) int HsmlInit(const HsmlApi* api, const char* modDir) {
    if (!HsmlModStart(api, "immersive-camera", "hsfp.log")) return 0;
    return Init(modDir) ? 1 : 0;
}
