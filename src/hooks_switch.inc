// Switch (exlaunch): inline hooks at the original sites, included at the end of main.cpp
namespace {
HOOK_DEFINE_INLINE(ActorHook) { static void Callback(exl::hook::InlineCtx* ctx) { OnActor(ctx->X[19]); } };
HOOK_DEFINE_INLINE(CalcHook) { static void Callback(exl::hook::InlineCtx* ctx) { OnCalc(ctx->X[19]); } };
HOOK_DEFINE_INLINE(PostCalcHook) { static void Callback(exl::hook::InlineCtx* ctx) { OnPostCalc(ctx->X[19]); } };
HOOK_DEFINE_INLINE(PlayerCamHook) { static void Callback(exl::hook::InlineCtx* ctx) { OnPlayerCam(ctx->X[0]); } };
HOOK_DEFINE_INLINE(ViewHook) { static void Callback(exl::hook::InlineCtx* ctx) { OnView(ctx->X[19], ctx->X[20]); } };
// 1.10.77: the ASB blackboard's float setter (vt+0x80 of every blackboard): Link's shield ratios replaced
// 1.12.9: npad read loop after a GetNpadStates stub (slot x22, frame x29): left stick scaled (back speed, walk)
// 1.12.113 sprint (sprint.inc): the two reads of the sprint bit get it in their register while he should sprint
HOOK_DEFINE_INLINE(SprintStartHook) { static void Callback(exl::hook::InlineCtx* ctx) { if (SprintWant(ctx->X[19])) ctx->X[10] |= SPRINT_BIT; } };
HOOK_DEFINE_INLINE(SprintKeepHook) { static void Callback(exl::hook::InlineCtx* ctx) { if (SprintWant(ctx->X[19])) ctx->X[8] |= SPRINT_BIT; } };
HOOK_DEFINE_INLINE(NpadHook) { static void Callback(exl::hook::InlineCtx* ctx) { OnNpadLoop(ctx->X[22], ctx->X[29]); } };
HOOK_DEFINE_TRAMPOLINE(BbBoolHook) { static void Callback(uintptr_t bb, s32 idx, bool v) { OnBbBool(bb, idx, v); Orig(bb, idx, v); } };  // 1.12.188
bool BbBoolHooked() { return true; }
HOOK_DEFINE_TRAMPOLINE(BbFloatHook) { static void Callback(uintptr_t bb, s32 idx, float v) { Orig(bb, idx, OnBbFloat(bb, idx, v)); } };
// snap to target: the PlayerGameParam getters (param -> float*); the hook is a branch at their entry, so the return
// address is the game's call (SnapParam picks the 3 game calls by it)
HOOK_DEFINE_TRAMPOLINE(SnapDistHook) { static uintptr_t Callback(uintptr_t prm) {
    uintptr_t lr = reinterpret_cast<uintptr_t>(__builtin_return_address(0)); return SnapParam(lr, Orig(prm)); } };
HOOK_DEFINE_TRAMPOLINE(SnapAngleHook) { static uintptr_t Callback(uintptr_t prm) {
    uintptr_t lr = reinterpret_cast<uintptr_t>(__builtin_return_address(0)); return SnapParam(lr, Orig(prm)); } };
}  // namespace

// 1.10.48: settings file sdmc:/OoT-Mods/oot_immersive_camera.txt, read at boot; written with the defaults when missing
// 1.12.78 (user: settings never lost): 256 KB (64 KB cut a big file off: the entries past it were dropped)
char g_setBuf[262144];
#include "host_nx.inc"      // 1.12.117: the menu's files on the SD card (Save, presets), the test pad
// HSML 2.1: this module carries no menu. Its page goes into HSML's Mod Menu (hsml switch/client/hsml_client.inc,
// build.sh copies it), hosted by the HSML module or by a released mod that carries the menu; it is registered as on PC
// (HsmlMenuRegister, exl_main) and the centre dot is the host's (HsmlNxDot). Without a host: one log line, no menu, the
// settings file works as before.
#define HSML_NX_LOG(...) Logging.Log(__VA_ARGS__)   // (the client's own lines: the emulator log; it forwards them itself)
#define HSML_NX_LOG_FORWARD (g_tune.log == 0)     // FP_LOG's lines on HSML's Log page only at the default log level
#define HSML_NX_TAG "[oot_first_person]"
#define HSML_NX_SD "fpsd"
#define HSML_NX_SD_OK g_nxSd
#define HSML_NX_NAME "Immersive Camera"
#define HSML_NX_VERSION FP_RELEASE
#define HSML_NX_AUTHOR "ClaudioSchmidt"
#define HSML_NX_META "link = GameBanana | https://gamebanana.com/mods/740689\nlink = GitHub | https://github.com/ClaudioSchmidt/oot-immersive-camera\nlicense = GPL-2.0\n"   // more info rows (hsml switch/hsml_nx.h)
#define HSML_NX_ABOUT "First person view with Link's own body, head and animations: walking, aiming, items, cutscenes. Every part can be set per action in its settings."
#include "hsml_client.inc"
namespace {
void NxFpPageDraw(void*) { FpMenuPage(); }
int NxFpPageDirty(void*) { return FpMenuDirty(); }
void NxFpPageSave(void*) { FpMenuSave(); }
// the pads' buttons on every change, from the hosting module: a binding row that records its buttons (view.inc reads
// them itself) keeps the press from the menu
int NxFpPageInput(void*, int kind, int, int) { return kind == HSML_IN_PAD && MenuTakesPad() && g_capBind >= 0; }
}  // namespace
// once per gameplay view update (MenuFrame): a preset's load and the centre dot (the host reads the pads and makes the
// menu's frames itself)
void NxFpMenuFrame() {
    NxPresetPoll();
    HsmlNxDot(FpCrosshair(), g_view.crossSize, g_view.crossCol);
}
// 1.12.78 (user: first person on / off kept by itself): sdmc:/OoT-Mods/oot_immersive_camera_state.txt, "first_person = 1 / 0",
// read at boot after the settings file, written on every change (main.cpp FpStateStep, game thread: a few bytes)
const char* const FP_STATE_PATH = "fpsd:/OoT-Mods/oot_immersive_camera_state.txt";
const char* const FP_STATE_OLD = "fpsd:/OoT-Mods/oot_first_person_state.txt";   // 0.9.0: before the rename (read only)
const char* const NX_SETTINGS_OLD = "fpsd:/OoT-Mods/oot_first_person.txt";       // 0.9.0: before the rename (read only)
// 1.12.117: every file call through host_nx.inc's NxReadText / NxWriteAt (a call that fails at this point of the start
// ends the game: the state file missing did, in every build since 1.12.78)
void SwFpStateBoot() {
    char b[256] = {};
    bool got = NxReadText(FP_STATE_PATH, b, sizeof b) > 0 || NxReadText(FP_STATE_OLD, b, sizeof b) > 0;   // 0.9.0: or the old name's
    FpStateBoot(got ? b : nullptr);   // 1.12.147: the whole text (first person + camera distances)
}
void SwFpStateWrite(const char* text, size_t n) {
    if (!g_nxSd || !NxWriteAt(FP_STATE_PATH, text, n)) FP_LOG("[oot_first_person] could not write the state file");
}
#include "preset_default.inc"   // FP_PRESET_TEXT (generated by build.sh)
void SettingsBoot() {
    if (nn::fs::MountSdCard("fpsd") != 0 && nn::fs::MountSdCardForDebug("fpsd") != 0) { FP_LOG("[oot_first_person] SD not available, settings = defaults"); return; }
    g_nxSd = true;
    NxFsInit();
    NxTestBoot();
    // 0.9.0 (renamed to Immersive Camera): no file of the new name yet -> the old name's is read and written under the
    // new name (NxReadText / NxWriteAt only: no new fs call), so settings stay; the old file is left as it is
    if (NxReadText(NX_SETTINGS, g_setBuf, sizeof g_setBuf) < 0 && NxReadText(NX_SETTINGS_OLD, g_setBuf, sizeof g_setBuf) >= 0) {
        size_t m = 0; while (m < sizeof g_setBuf - 1 && g_setBuf[m]) m++;
        FP_LOG("[oot_first_person] settings: took over oot_first_person.txt: %s", NxWriteAt(NX_SETTINGS, g_setBuf, m) ? "ok" : "could not write");
    }
    if (NxReadText(NX_SETTINGS, g_setBuf, sizeof g_setBuf) >= 0) {
        ParseSettings(g_setBuf, SP_ALL | SP_STATE);  // 1.12.78: first_person too (until the state file exists)
        SettingsMarkSaved();   // 1.12.119
        g_nxSetRead = true;
        SwFpStateBoot();
        return;
    }
    // 1.12.136 (user): the first start takes the default preset (OoT-Mods/presets/FP_DEFAULT_PRESET.txt) when it is there
    const char* from = "the defaults";
    bool builtIn = false;
    {
        char pp[96];
        if (NxPresetPath(FP_DEFAULT_PRESET, pp, sizeof pp) && NxReadText(pp, g_setBuf, sizeof g_setBuf) >= 0) {
            ParseSettings(g_setBuf, SP_ALL | SP_STATE);
            from = "preset " FP_DEFAULT_PRESET;
        } else {
            // 0.11.0 (user 2026-11-26): no preset file on the SD card (OoT-Mods not copied before the first start): the
            // preset built into the module (build.sh: preset_default.inc from release/presets/) becomes the settings
            size_t k = sizeof FP_PRESET_TEXT - 1;
            if (k > sizeof g_setBuf - 1) k = sizeof g_setBuf - 1;
            __builtin_memcpy(g_setBuf, FP_PRESET_TEXT, k); g_setBuf[k] = 0;
            ParseSettings(g_setBuf, SP_ALL | SP_STATE);
            from = "the built-in preset " FP_DEFAULT_PRESET;
            builtIn = true;
        }
    }
    size_t n = SettingsText(g_setBuf, sizeof g_setBuf);
    if (n > sizeof g_setBuf - 1) n = sizeof g_setBuf - 1;
    if (!NxThere(NX_DIR)) nn::fs::CreateDirectory(NX_DIR);
    if (builtIn && NxThere(NX_DIR)) {   // ... and is written as a preset file, so the Presets tab lists it
        char pp[96];
        if (!NxThere(NX_PRESETS)) nn::fs::CreateDirectory(NX_PRESETS);
        if (NxThere(NX_PRESETS) && NxPresetPath(FP_DEFAULT_PRESET, pp, sizeof pp))
            FP_LOG("[oot_first_person] presets: wrote the built-in %s: %s", pp, NxWriteAt(pp, FP_PRESET_TEXT, sizeof FP_PRESET_TEXT - 1) ? "ok" : "could not write");
    }
    if (!NxWriteAt(NX_SETTINGS, g_setBuf, n)) { FP_LOG("[oot_first_person] could not write the settings file"); return; }
    FP_LOG("[oot_first_person] settings: wrote %s", from);
    SettingsMarkSaved();   // 1.12.119
    g_nxSetRead = true;
    SwFpStateBoot();  // 1.12.78
}

extern "C" void exl_main(void* x0, void* x1) {
    exl::hook::Initialize();
    if (!FpInit()) return;
    SettingsBoot();
    ActorHook::InstallAtOffset(OFF_HOOK_ACTOR);
    CalcHook::InstallAtOffset(OFF_HOOK_CALC);
    PostCalcHook::InstallAtOffset(OFF_HOOK_POST);
    ViewHook::InstallAtOffset(OFF_HOOK_VIEW);
    PlayerCamHook::InstallAtOffset(OFF_HOOK_PCAM);
    BbFloatHook::InstallAtOffset(OFF_BB_FLOAT);  // 1.10.77
    BbBoolHook::InstallAtOffset(OFF_BB_BOOL);    // 1.12.188 IsAiming
    NpadHook::InstallAtOffset(OFF_HOOK_NPAD);    // 1.12.9
    if (g_snapOk) { SnapDistHook::InstallAtOffset(OFF_SNAP_DIST); SnapAngleHook::InstallAtOffset(OFF_SNAP_ANGLE); }  // snap to target
    if (g_sprintOk) { SprintStartHook::InstallAtOffset(OFF_SPRINT_START); SprintKeepHook::InstallAtOffset(OFF_SPRINT_KEEP); }  // 1.12.113
    // the Mod Menu: the module that hosts it (HSML's), then this mod's page
    const HsmlApi* api = HsmlNxInstall();
    static const HsmlMenuExtra extra = {nullptr, nullptr, NxFpPageInput};
    bool menu = HsmlMenuRegister(api, "immersive-camera", NxFpPageDraw, NxFpPageDirty, NxFpPageSave, nullptr, &extra);
    FP_LOG("[oot_first_person] " FP_RELEASE " (build " FP_VERSION "): hooks installed; settings page %s%s%s",
           menu ? "registered (the Mod Menu is hosted by " : "not registered (no Mod Menu)", menu ? HsmlNxHostName() : "", menu ? ")" : "");
}

extern "C" NORETURN void exl_exception_entry() {
    EXL_ABORT("Default exception handler called!");
}
