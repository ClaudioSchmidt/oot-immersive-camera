// host_nx.inc (Switch / emulator, included by hooks_switch.inc): what the menu needs from its host (the Host* list in
// platform.hpp) on the SD card, and the test pad. Everything here runs on the game's threads; no Windows, no PC keys.
//   settings        sdmc:/OoT-Mods/oot_immersive_camera.txt       (HostSaveSettings; read at boot by hooks_switch.inc)
//   presets         sdmc:/OoT-Mods/presets/<name>.txt         (HostPreset*)
//   test pad        sdmc:/OoT-Mods/fp_test.txt                (NxTestPad*, only when the file exists at boot)
// sdk functions the module did not import before (delete, rename, directories, touch) are looked up by name at start:
// one that is missing only turns its feature off, the module still loads.

// ---- sdk functions by name: the modules' dynamic symbol tables, read as ELF (no rtld structures) ----
uintptr_t NxSdkSym(const char* name) {
    using exl::util::ModuleIndex;
    for (int i = static_cast<int>(ModuleIndex::Start); i < static_cast<int>(ModuleIndex::End); i++) {
        ModuleIndex idx = static_cast<ModuleIndex>(i);
        if (!exl::util::HasModule(idx)) continue;
        const auto& info = exl::util::GetModuleInfo(idx);
        if (!info.m_Mod || info.m_Total.m_Start == exl::util::modules::GetSelfStart()) continue;
        const Elf_Dyn* dyn = info.m_Mod->GetDynamic();
        if (!dyn) continue;
        uintptr_t base = info.m_Total.m_Start;
        const Elf_Sym* sym = nullptr; const char* str = nullptr; const u32* hash = nullptr; u64 strSize = 0;
        for (const Elf_Dyn* d = dyn; d->d_tag != DT_NULL; d++) {
            if (d->d_tag == DT_SYMTAB) sym = reinterpret_cast<const Elf_Sym*>(base + d->d_un.d_ptr);
            else if (d->d_tag == DT_STRTAB) str = reinterpret_cast<const char*>(base + d->d_un.d_ptr);
            else if (d->d_tag == DT_STRSZ) strSize = d->d_un.d_val;
            else if (d->d_tag == DT_HASH) hash = reinterpret_cast<const u32*>(base + d->d_un.d_ptr);
        }
        if (!sym || !str || !strSize) continue;
        // symbol count: the hash table's chain count, else the room between the two tables (the string table follows)
        u64 count = hash ? hash[1] : reinterpret_cast<uintptr_t>(str) > reinterpret_cast<uintptr_t>(sym)
                                         ? (reinterpret_cast<uintptr_t>(str) - reinterpret_cast<uintptr_t>(sym)) / sizeof(Elf_Sym) : 0;
        if (count > 400000) continue;
        for (u64 k = 1; k < count; k++) {
            const Elf_Sym& s = sym[k];
            if (!s.st_shndx || !s.st_value || s.st_name >= strSize) continue;
            if (__builtin_strcmp(str + s.st_name, name) == 0) return base + s.st_value;
        }
    }
    return 0;
}

namespace {

const char* const NX_DIR = "fpsd:/OoT-Mods";
const char* const NX_SETTINGS = "fpsd:/OoT-Mods/oot_immersive_camera.txt";
const char* const NX_PRESETS = "fpsd:/OoT-Mods/presets";
const char* const NX_TEST = "fpsd:/OoT-Mods/fp_test.txt";

bool g_nxSd;        // the SD card is mounted (SettingsBoot)
bool g_nxSetRead;   // the settings file was read, or written with the defaults: a Save may replace it
struct {
    u32 (*del)(const char*);
    u32 (*ren)(const char*, const char*);
    u32 (*openDir)(nn::fs::DirectoryHandle*, const char*, s32);
    u32 (*readDir)(s64*, nn::fs::DirectoryEntry*, nn::fs::DirectoryHandle, s64);
    void (*closeDir)(nn::fs::DirectoryHandle);
} g_nxFs;
void NxFsInit() {
    g_nxFs.del = reinterpret_cast<decltype(g_nxFs.del)>(NxSdkSym("_ZN2nn2fs10DeleteFileEPKc"));
    g_nxFs.ren = reinterpret_cast<decltype(g_nxFs.ren)>(NxSdkSym("_ZN2nn2fs10RenameFileEPKcS2_"));
    g_nxFs.openDir = reinterpret_cast<decltype(g_nxFs.openDir)>(NxSdkSym("_ZN2nn2fs13OpenDirectoryEPNS0_15DirectoryHandleEPKci"));
    g_nxFs.readDir = reinterpret_cast<decltype(g_nxFs.readDir)>(NxSdkSym("_ZN2nn2fs13ReadDirectoryEPlPNS0_14DirectoryEntryENS0_15DirectoryHandleEl"));
    g_nxFs.closeDir = reinterpret_cast<decltype(g_nxFs.closeDir)>(NxSdkSym("_ZN2nn2fs14CloseDirectoryENS0_15DirectoryHandleE"));
    FP_LOG("[oot_first_person] files: delete %s, rename %s, directories %s", g_nxFs.del ? "yes" : "no", g_nxFs.ren ? "yes" : "no",
           g_nxFs.openDir && g_nxFs.readDir && g_nxFs.closeDir ? "yes" : "no (the preset list stays empty)");
}

// ---- no file call that fails (1.12.117) ----
// A file call that fails while the module starts ends the game: the sdk then calls its result handler, which is not
// set up yet (2026-11-21, fritchii: OpenFile on the missing state file, a call to address 0 from sdk+0x11922c, result
// 0x202 in x0). So nothing here opens, creates or deletes blindly: each part of a path is looked up in its folder's
// listing first (NxThere). Without the sdk's directory functions the calls are made directly, as before 1.12.117.
bool NxDirHas(const char* dir, const char* name, size_t nameLen) {
    nn::fs::DirectoryHandle h;
    if (g_nxFs.openDir(&h, dir, nn::fs::OpenDirectoryMode_All) != 0) return false;
    nn::fs::DirectoryEntry e;
    bool found = false;
    for (;;) {
        s64 got = 0;
        if (g_nxFs.readDir(&got, &e, h, 1) != 0 || got < 1) break;
        if (__builtin_strlen(e.m_Name) != nameLen) continue;
        size_t i = 0;
        while (i < nameLen && (e.m_Name[i] | 0x20) == (name[i] | 0x20)) i++;   // the SD card's names ignore case
        if (i == nameLen) { found = true; break; }
    }
    g_nxFs.closeDir(h);
    return found;
}
// "fpsd:/a/b/c.txt": every part is there
bool NxThere(const char* path) {
    if (!g_nxFs.openDir || !g_nxFs.readDir || !g_nxFs.closeDir) return true;
    const char* p = __builtin_strchr(path, '/');
    if (!p) return false;
    char dir[200];
    size_t dl = static_cast<size_t>(p - path) + 1;
    if (dl >= sizeof dir) return false;
    __builtin_memcpy(dir, path, dl); dir[dl] = 0;   // the root, "fpsd:/"
    for (const char* part = p + 1; *part;) {
        const char* end = __builtin_strchr(part, '/');
        size_t n = end ? static_cast<size_t>(end - part) : __builtin_strlen(part);
        if (!NxDirHas(dir, part, n)) return false;
        if (dl + n + 2 > sizeof dir) return false;
        if (dir[dl - 1] != '/') dir[dl++] = '/';
        __builtin_memcpy(dir + dl, part, n); dl += n; dir[dl] = 0;
        if (!end) break;
        part = end + 1;
    }
    return true;
}
bool NxWriteAt(const char* path, const char* data, size_t n) {
    nn::fs::FileHandle h;
    if (!NxThere(path) && nn::fs::CreateFile(path, 0) != 0) return false;
    if (nn::fs::OpenFile(&h, path, nn::fs::OpenMode_Write) != 0) return false;
    bool ok = nn::fs::SetFileSize(h, static_cast<s64>(n)) == 0;
    ok = ok && nn::fs::WriteFile(h, 0, data, n, nn::fs::WriteOption::CreateOption(nn::fs::WriteOptionFlag_Flush)) == 0;
    nn::fs::FlushFile(h);
    nn::fs::CloseFile(h);
    return ok;
}
// a file written whole or not at all (as the Hookshot build): <path>.tmp, then moved over it. Without the sdk's
// delete / rename: written in place
bool NxWriteWhole(const char* path, const char* data, size_t n) {
    if (!g_nxFs.del || !g_nxFs.ren) return NxWriteAt(path, data, n);
    char tmp[160];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!NxWriteAt(tmp, data, n)) { if (NxThere(tmp)) g_nxFs.del(tmp); return false; }
    if (NxThere(path)) g_nxFs.del(path);
    if (g_nxFs.ren(tmp, path) == 0) return true;
    return NxWriteAt(path, data, n);  // the move failed: in place after all
}
// reads a text file into buf (0-terminated); -1 = not there
long NxReadText(const char* path, char* buf, size_t cap) {
    nn::fs::FileHandle h;
    if (!NxThere(path) || nn::fs::OpenFile(&h, path, nn::fs::OpenMode_Read) != 0) return -1;
    long size = 0; nn::fs::GetFileSize(&size, h);
    if (size > static_cast<long>(cap) - 1) { FP_LOG("[oot_first_person] %s: %ld bytes, only the first %zu read", path, size, cap - 1); size = static_cast<long>(cap) - 1; }
    if (size > 0 && nn::fs::ReadFile(h, 0, buf, static_cast<ulong>(size)) != 0) size = 0;
    nn::fs::CloseFile(h);
    buf[size] = 0;
    return size;
}

// ---- presets (as hookshot/hs_rt.cpp) ----
char g_nxPresetMsg[160];
char g_nxPresetLoad[48];
bool g_nxPresetReq;
bool NxPresetPath(const char* name, char* out, size_t cap) {
    size_t n = __builtin_strlen(name);
    if (!n || n > 40 || name[0] == ' ' || name[n - 1] == ' ') return false;
    for (const char* c = name; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == ' ' || *c == '-' || *c == '_')) return false;
    snprintf(out, cap, "%s/%s.txt", NX_PRESETS, name);
    return true;
}
int NxLower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int NxCmpCi(const char* a, const char* b) {
    for (; *a && *b; a++, b++) if (NxLower(*a) != NxLower(*b)) break;
    return NxLower(*a) - NxLower(*b);
}
void NxPresetPoll() {   // the view update, before the menu's frame: the menu's Load
    if (!g_nxPresetReq) return;
    g_nxPresetReq = false;
    char path[160];
    long n = NxPresetPath(g_nxPresetLoad, path, sizeof path) ? NxReadText(path, g_setBuf, sizeof g_setBuf) : -1;
    if (n < 0) { snprintf(g_nxPresetMsg, sizeof g_nxPresetMsg, "Could not read preset %s.", g_nxPresetLoad); return; }
    int parts = SettingsParts(g_setBuf);
    if (parts) ParseSettings(g_setBuf, parts);
    if (parts) snprintf(g_nxPresetMsg, sizeof g_nxPresetMsg, "Loaded preset %s. Press Save to keep it for the next start.", g_nxPresetLoad);
    else snprintf(g_nxPresetMsg, sizeof g_nxPresetMsg, "Preset %s holds nothing this version knows.", g_nxPresetLoad);
    FP_LOG("[oot_first_person] presets: loaded %s (parts %x)", path, parts);
}

// ---- test pad (as hookshot/hs_rt.cpp 1.12.82, for unattended tests in the emulator): sdmc:/OoT-Mods/fp_test.txt, read
// when its text changes and run once from its first line; while it runs, every pad read (the game's and ours) gets its
// buttons and sticks instead of the real pad's. Only when the file exists at boot (else it is never looked at). Lines:
//   hold <seconds> [A B X Y LS RS L R ZL ZR PLUS MINUS LEFT UP RIGHT DOWN ...] [lx=<-1..1>] [ly=..] [rx=..] [ry=..] [tx=<0..1279> ty=<0..719>]
//   log <text>      (a marker in the emulator's log)
// tx / ty: a finger on the touch screen there (read only by a build that carried the menu; since HSML 2.1 the menu is
// the HSML module's and does not see it: touch in tests is emuwin.ps1 click). An empty file ends a running script.
struct NxTStep { float dur; u64 btn; float st[4]; int tx, ty; char log[80]; };
constexpr int NX_TSTEPS = 96;
NxTStep g_nts[NX_TSTEPS];
int g_ntsN, g_ntsI = -1;
u64 g_ntsT0, g_ntCheck, g_ntHash;
bool g_ntEnabled;
char g_ntBuf[8192];
std::atomic<bool> g_ntOn{false}, g_ntBusy{false};
std::atomic<u64> g_ntBtn{0};
std::atomic<s32> g_ntSt[4], g_ntTx{-1}, g_ntTy{-1};
const char* const NX_TP_BTN[16] = {"A", "B", "X", "Y", "LS", "RS", "L", "R", "ZL", "ZR", "PLUS", "MINUS", "LEFT", "UP", "RIGHT", "DOWN"};
u64 NxTextHash(const char* t) { u64 h = 0xcbf29ce484222325ull; for (; *t; t++) h = (h ^ static_cast<u8>(*t)) * 0x100000001b3ull; return h; }
bool NxWordIs(const char* w, size_t n, const char* k) {   // case-insensitive
    for (size_t i = 0; i < n; i++) if (!k[i] || NxLower(w[i]) != NxLower(k[i])) return false;
    return !k[n];
}
void NxTestLoad(char* text, u64 now) {   // now: the poll's tick (a later one would be past it: every step over at once)
    g_ntsN = 0; g_ntsI = -1; g_ntOn = false;
    for (char* line = text; *line && g_ntsN < NX_TSTEPS;) {
        char* end = line; while (*end && *end != '\n') end++;
        char* next = *end ? end + 1 : end;
        while (end > line && (end[-1] == '\r' || end[-1] == ' ' || end[-1] == '\t')) end--;
        *end = 0;
        while (*line == ' ' || *line == '\t') line++;
        NxTStep st{}; st.tx = st.ty = -1;
        if (NxWordIs(line, 4, "log ")) { snprintf(st.log, sizeof st.log, "%s", line + 4); g_nts[g_ntsN++] = st; }
        else if (NxWordIs(line, 5, "hold ")) {
            char* p = line + 5;
            st.dur = strtof(p, &p);
            while (*p) {
                while (*p == ' ' || *p == '\t') p++;
                char* w = p; while (*p && *p != ' ' && *p != '\t') p++;
                size_t n = static_cast<size_t>(p - w);
                if (!n) break;
                bool done = false;
                const char* k[4] = {"lx=", "ly=", "rx=", "ry="};
                for (int i = 0; i < 4 && !done; i++) if (n > 3 && NxWordIs(w, 3, k[i])) { st.st[i] = strtof(w + 3, nullptr); done = true; }
                if (!done && n > 3 && NxWordIs(w, 3, "tx=")) { st.tx = static_cast<int>(strtof(w + 3, nullptr)); done = true; }
                if (!done && n > 3 && NxWordIs(w, 3, "ty=")) { st.ty = static_cast<int>(strtof(w + 3, nullptr)); done = true; }
                for (int b = 0; b < 16 && !done; b++) if (NxWordIs(w, n, NX_TP_BTN[b])) { st.btn |= 1ull << b; done = true; }
                if (!done) FP_LOG("[oot_first_person] test: unknown word in: %s", line);
            }
            g_nts[g_ntsN++] = st;
        } else if (*line && *line != '#') FP_LOG("[oot_first_person] test: not understood: %s", line);
        line = next;
    }
    if (g_ntsN) { g_ntsI = 0; g_ntsT0 = now; FP_LOG("[oot_first_person] test: script of %d steps starts", g_ntsN); }
}
void NxTestBoot() {   // after the SD card is mounted: a script left over from the last run doesn't start
    long n = g_nxSd ? NxReadText(NX_TEST, g_ntBuf, sizeof g_ntBuf) : -1;
    g_ntEnabled = n >= 0;
    if (g_ntEnabled) { g_ntHash = NxTextHash(g_ntBuf); FP_LOG("[oot_first_person] test pad: on (%s is there)", NX_TEST); }
}
void NxTestPoll() {   // from the npad hook (it runs on the title screen too); one caller at a time
    if (!g_ntEnabled || g_ntBusy.exchange(true)) return;
    u64 now = Ticks(), fr = TickFreq();
    if (now - g_ntCheck >= fr / 3) {
        g_ntCheck = now;
        if (NxReadText(NX_TEST, g_ntBuf, sizeof g_ntBuf) >= 0) {
            u64 h = NxTextHash(g_ntBuf);
            if (h != g_ntHash) { g_ntHash = h; NxTestLoad(g_ntBuf, now); }
        }
    }
    if (g_ntsI >= 0) {
        while (g_ntsI < g_ntsN) {
            NxTStep& st = g_nts[g_ntsI];
            if (st.log[0]) { FP_LOG("[oot_first_person] test: %s", st.log); st.log[0] = 0; }
            if (static_cast<float>(now - g_ntsT0) / static_cast<float>(fr) < st.dur) break;
            g_ntsT0 += static_cast<u64>(st.dur * static_cast<float>(fr)); g_ntsI++;
        }
        if (g_ntsI >= g_ntsN) { g_ntsI = -1; g_ntOn = false; g_ntTx = -1; FP_LOG("[oot_first_person] test: script done"); }
        else {
            const NxTStep& st = g_nts[g_ntsI];
            g_ntBtn = st.btn;
            for (int i = 0; i < 4; i++) g_ntSt[i] = static_cast<s32>(fminf(fmaxf(st.st[i], -1.f), 1.f) * 32767.f);
            g_ntTx = st.tx; g_ntTy = st.ty;
            g_ntOn = true;
        }
    }
    g_ntBusy = false;
}

}  // namespace

// ---- the Host* list (platform.hpp) ----
void HostSaveSettings() {
    // never before the file was read once (it would write the defaults over it), whole or not at all
    if (!g_nxSetRead) { FP_LOG("[oot_first_person] settings: not saved, the SD card's file was not read"); return; }
    size_t n = SettingsText(g_setBuf, sizeof g_setBuf, SP_ALL | SP_STATE);
    if (n + 1 >= sizeof g_setBuf) { FP_LOG("[oot_first_person] settings: not saved, %zu bytes do not fit", n); return; }
    bool ok = NxWriteWhole(NX_SETTINGS, g_setBuf, n);
    if (ok) SettingsMarkSaved();   // 1.12.119: the menu's unsaved mark goes
    FP_LOG("[oot_first_person] settings: %s %s (%zu bytes)", ok ? "saved" : "could not write", NX_SETTINGS, n);
}
int HostPresetList(char (*names)[48], int max) {
    if (!g_nxSd || !g_nxFs.openDir || !g_nxFs.readDir || !g_nxFs.closeDir || !NxThere(NX_PRESETS)) return 0;
    nn::fs::DirectoryHandle h;
    if (g_nxFs.openDir(&h, NX_PRESETS, nn::fs::OpenDirectoryMode_File) != 0) return 0;
    static nn::fs::DirectoryEntry e;
    int n = 0;
    for (;;) {
        s64 got = 0;
        if (n >= max || g_nxFs.readDir(&got, &e, h, 1) != 0 || got < 1) break;
        size_t l = __builtin_strlen(e.m_Name);
        if (l < 5 || l - 4 >= 48 || NxCmpCi(e.m_Name + l - 4, ".txt") != 0) continue;
        __builtin_memcpy(names[n], e.m_Name, l - 4); names[n][l - 4] = 0;
        n++;
    }
    g_nxFs.closeDir(h);
    for (int i = 1; i < n; i++)   // by name, case-insensitive
        for (int j = i; j > 0 && NxCmpCi(names[j - 1], names[j]) > 0; j--) {
            char t[48]; __builtin_memcpy(t, names[j], 48); __builtin_memcpy(names[j], names[j - 1], 48); __builtin_memcpy(names[j - 1], t, 48);
        }
    return n;
}
bool HostPresetSave(const char* name, int parts) {
    char path[160];
    if (!g_nxSd || !NxPresetPath(name, path, sizeof path)) { snprintf(g_nxPresetMsg, sizeof g_nxPresetMsg, "Not saved: use 1-40 letters, digits, spaces, - or _."); return false; }
    if (!NxThere(NX_DIR)) nn::fs::CreateDirectory(NX_DIR);
    if (!NxThere(NX_PRESETS)) nn::fs::CreateDirectory(NX_PRESETS);
    size_t n = SettingsText(g_setBuf, sizeof g_setBuf, parts);
    if (n + 1 >= sizeof g_setBuf || !NxWriteWhole(path, g_setBuf, n)) {
        snprintf(g_nxPresetMsg, sizeof g_nxPresetMsg, "Could not write preset %s.", name);
        FP_LOG("[oot_first_person] presets: could not write %s", path);
        return false;
    }
    snprintf(g_nxPresetMsg, sizeof g_nxPresetMsg, "Saved preset %s.", name);
    FP_LOG("[oot_first_person] presets: saved %s (%zu bytes)", path, n);
    return true;
}
void HostPresetLoad(const char* name) { snprintf(g_nxPresetLoad, sizeof g_nxPresetLoad, "%s", name); g_nxPresetReq = true; }
bool HostPresetDelete(const char* name) {
    char path[160];
    bool ok = g_nxFs.del && NxPresetPath(name, path, sizeof path) && NxThere(path) && g_nxFs.del(path) == 0;
    snprintf(g_nxPresetMsg, sizeof g_nxPresetMsg, ok ? "Deleted preset %s." : "Could not delete preset %s.", name);
    return ok;
}
const char* HostPresetMsg() { return g_nxPresetMsg; }

// the test pad's buttons and sticks (lx, ly, rx, ry: -1..1) while a script runs: for our own pad reads (input.inc)
bool NxTestPad(u64* buttons, float* sticks) {
    if (!g_ntOn) return false;
    *buttons = g_ntBtn;
    for (int i = 0; i < 4; i++) sticks[i] = static_cast<float>(g_ntSt[i].load()) / 32767.f;
    return true;
}
// ... and for the game's reads: the npad loop's states (OnNpadLoop)
void NxTestPadStates(uintptr_t st) {
    NxTestPoll();
    if (!g_ntOn) return;
    {   // one line per step: where its buttons go and what the pad itself gave
        static u64 said = ~0ull;
        u64 key = g_ntBtn.load() ^ (static_cast<u64>(g_ntsI) << 48);
        if (said != key) {
            said = key;
            FP_LOG("[oot_first_person] test: states %p get buttons %llx (pad: sample %lld buttons %llx, sample %lld buttons %llx)", reinterpret_cast<void*>(st),
                   static_cast<unsigned long long>(g_ntBtn.load()), static_cast<long long>(Rd<s64>(st)), static_cast<unsigned long long>(Rd<u64>(st + 8)),
                   static_cast<long long>(Rd<s64>(st + 0x28)), static_cast<unsigned long long>(Rd<u64>(st + 0x30)));
        }
    }
    for (int i = 0; i < 16; i++) {
        uintptr_t e = st + 0x28 * i;
        *P<u64>(e + 8) = g_ntBtn;
        for (int k = 0; k < 4; k++) P<s32>(e + 0x10)[k] = g_ntSt[k];
    }
}
