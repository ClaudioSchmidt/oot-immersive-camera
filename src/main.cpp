// oot-first-person: R3 switches the gameplay camera to Link's eyes and back.
// Started as a port of First Person 1.2.0 by KaboWabo/Kabosune (MIT, https://github.com/Kabosune/oot-remake-modding,
// mods/first-person/first_person.S) to an exlaunch module, so it needs no code cave in main and runs next to
// Hero Mode, Ultrawide 43-18 (+ HUD, HUD Edges) and oot-ragdoll. Now the eye sits on Link's animated head bone
// (so it follows walking, rolling, climbing and oot-ragdoll's ragdoll), and only the head is hidden.
// Game: OoT Switch 2 (0400486024DEC000) v1.1.1, main build E0F3CCFA. Offsets are module offsets of main.
//
// Hooks:
//   ActorHook  movement update, x19 = physics actor: Link alive check (stale counter)
//   CalcHook   same function, right before the skeleton world calc main+0x2af7f0: Head bone local scale ~0 while on
//   ViewHook   right after the gameplay view matrix is written, x20 = view: R3 toggle, and when on: yaw offset, a new
//              translation for the matrix from the Head bone's world matrix (rotation stays the game's)
// Skeleton (live 2026-11-13): model = [[[bundle+0x28]]], bundle = [[[actor+0x270]+8]+0x18]; world matrices
// [[model+0xf8]+0x20] + i*0x40 (4x4 column-major, + origin shift model+0x2d0 when model+0x2fc bit 8);
// bone names in the bfres skeleton dict [[[[[model+0xd8]+0x60]+0x10]+0x18]+8]. Head axes: X up the neck, Y face.
// No keys: values in struct Tune, changed live with tools/tune.py.
#define FP_RELEASE "0.12.4"   // the release version: the menu's title, the Mod Menu's mod list (Switch) and mod.txt (PC)
#define FP_DEFAULT_PRESET "Immersive WiP"   // 1.12.136 (user): the first start (no settings file) loads this preset, if there
extern const char g_fpDefaultPreset[] = FP_DEFAULT_PRESET;   // for hookshot/hs_rt.cpp (another file)
#define FP_VERSION "1.12.200"   // the build counter: only in the log line at start (both platforms), after FP_RELEASE
extern const char g_fpVersion[] = FP_RELEASE " (build " FP_VERSION ")";   // for hookshot/hs_rt.cpp
#include "platform.hpp"
#include <cmath>
#include <cstdio>
#include <cstddef>

namespace {

constexpr uintptr_t OFF_HOOK_VIEW  = 0x4c5068;   // ldr x8, [x19, #0x20]
constexpr uintptr_t OFF_HOOK_ACTOR = 0x2c21720;  // add x23, x19, #0x328
constexpr uintptr_t OFF_HOOK_CALC  = 0x2c21bbc;  // mov x0, x24 ; bl 0x2af7f0 (skeleton world calc)
constexpr uintptr_t OFF_HOOK_POST  = 0x2c21bc4;  // ldr w8, [x19, #0x6a4], right after that calc
constexpr uintptr_t OFF_HOOK_PCAM  = 0x624c84;   // sub sp, sp, #0x110: 2nd instruction of the player camera update, x0 = camera
                                                 // (Hookshot; P+0x178 pitch limits, +0x18c pitch, +0x1a4 yaw, deg; 2026-11-15)
constexpr uintptr_t OFF_VT_VIEW    = 0x4bf8a88;  // camera view: matrix +0x08 (3x4 f32), target +0x78 (f64x3)
constexpr uintptr_t OFF_VT_ACTOR   = 0x4b25e18;  // physics actor: pos +0x31c
constexpr uintptr_t OFF_VT_PLAYER  = 0x4b4c460;  // player object; resource name at [[obj+0x10]+0x58]
constexpr uintptr_t OFF_MODELCOMP_GET = 0x9d7160;  // model component vt+0xf8 = return [this+0x18]
constexpr uintptr_t OFF_CAMMGR     = 0x4c86bc0;  // [[slot]] = camera manager; +0x20 count, +0x28 cameras
constexpr uintptr_t OFF_NPAD_FULLKEY  = 0x3c42800;  // nn::hid::GetNpadStates(NpadFullKeyState*, int, uint const&)
constexpr uintptr_t OFF_NPAD_JOYDUAL  = 0x3c427f0;
constexpr uintptr_t OFF_NPAD_HANDHELD = 0x3c42830;
constexpr uintptr_t OFF_SHAPE_FLAG = 0x4f8e00;   // (draw unit [model+0x38], shape, bit, on, view -1 = all): per-shape draw flag; bit 1 = depth shadow only
constexpr uintptr_t OFF_ROTATE     = 0x3ad0d50;  // (actor, const Mat33F* row-major, bool 1): rotation request (OneShotRequestRotateActor)
// 1.10.77 (phase 10, docs/findings/item-bones.md): Link's ASB blackboard bb = [[[[actor+0x270]+0x40]+0x18]+0x18]+0x40,
// vtable main+0x4c29818; vt+0x80 = set float (bb, idx, s0), values at [bb+0x28]+4+4*idx. The player's cached float
// indices: [[actor+0x270]+0x358] + 0x119c + 4*enum (65 ShieldAimDirRatioLR, 66 UD, 39 PitchAngle, 86 HookPitchAngle)
constexpr uintptr_t OFF_BB_FLOAT   = 0x37b9cc0;
constexpr uintptr_t OFF_VT_BB      = 0x4c29818;
constexpr uintptr_t OFF_BB_BOOL    = 0x37ba100;   // 1.12.188: the blackboard's bool setter (vt+0x88, findings/item-bones.md)
// 1.12.9 (Switch build parity): the game's npad read loop (f_834893d0), joined after each of its 5 GetNpadStates stub
// calls: states [x29-0x18] (16 x 0x28), slot x22. Sprint hooks 0x3469568, oot-ragdoll 0x346957c (reads the sticks);
// ours is the next instruction, so both still see the raw push. Switch only: Hookshot hooks the forwarders (hs_rt.cpp)
constexpr uintptr_t OFF_HOOK_NPAD  = 0x3469580;  // cmp w8, w9
// snap to target (docs/findings/snap-to-target.md): the player's PlayerGameParam getters (param -> float*, the value
// taken from the param or its parent): AutoAimStartDist (+0x110) and AutoAimFromInputDirAngleRad, radians (+0x10c).
// Only 3 game calls read them (return addresses SNAP_RET); with "Snap to target" off they get main+OFF_SNAP_ZERO
// (16 zero bytes in main's read-only data) instead: the same as the "Disable snap-to-target" romfs mod's 0.0 values
constexpr uintptr_t OFF_SNAP_DIST  = 0xe27130;
constexpr uintptr_t OFF_SNAP_ANGLE = 0xe1f170;
constexpr uintptr_t OFF_SNAP_ZERO  = 0x3e5fd20;
constexpr uintptr_t SNAP_RET[] = {0xa40980, 0xa40534, 0x2efe1a0};

struct Fingerprint { uintptr_t off; u32 word; };
constexpr Fingerprint FINGERPRINTS[] = {
    {OFF_HOOK_VIEW, 0xF9401268},
    {OFF_HOOK_ACTOR, 0x910CA277},
    {OFF_HOOK_CALC, 0xAA1803E0},
    {OFF_HOOK_POST, 0xB946A668},
    {OFF_HOOK_PCAM, 0xD10443FF},
    {OFF_SHAPE_FLAG, 0x3100049F},
    {OFF_BB_FLOAT, 0x37F801A1},   // tbnz w1, #31 (1.10.77)
#ifndef HOOKSHOT
    {OFF_HOOK_NPAD, 0x6B09011F},  // cmp w8, w9 (1.12.9)
#endif
};
constexpr u64 TARGET_BUTTON = 0x100;  // ZL: the game's targeting; the drawn body keeps his facing

// 1.10.61 (phase 9 step 3): first person and the menu each a button or 2-button combo (npad bits 0-15), a trigger and a
// PC key (Windows virtual key, 0 = none; Triforce only). Settings [buttons]; Tune toggleHold is no longer read
// 1.10.75 (phase 9 step 6): B_WALK, the walk binding: Hold = walk while held (no time), Tap / Double tap = walk on / off;
// default none (mask 0 and key 0 are allowed for it)
// 1.12.113: B_SPRINT, the sprint binding (sprint.inc): like walk, Hold = sprint while held, Tap / Double tap = on / off
// 1.12.128: B_ZOOM, the camera distance binding: its button(s) held + the right stick up / down (no trigger, no PC key:
// the wheel); its seconds = how long the stick is pushed in at the shortest distance to go to first person
// 1.12.175 (user: a comment on the page, re-center with the game's camera): B_RECENTER sends the game its own camera
// re-center (R3 pressed for RC_SEND s, view.inc RcSend). Tap fires on release when let go within its seconds and no
// other binding / the zoom used that press (so R3 can tap = re-center, hold = Camera mode, held + stick = zoom); a
// binding on R3 keeps R3 from the game as the others do. Default R3 tap 0.3 s until the user picks the shipped one
enum { B_FP, B_MENU, B_WALK, B_SPRINT, B_ZOOM, B_RECENTER, B_N };
enum { TR_TAP, TR_DOUBLE, TR_HOLD };
struct Bind { u64 mask; int trig; float time; int key; };  // time: hold s / double-tap window s
// 1.12.156 (user: no binding on by default until the shipped defaults are chosen): first person none (hold 0.8 s); menu R3
// twice, Home (kept so the menu always opens: on Switch the only way in); walk none; sprint none (tap = on / off); camera
// distance none (held + right stick, 0.5 s push to first person). Was: first person R3 hold, camera distance R3 held
// 1.12.167 (user: the shipped defaults; the menu binding may be none too, the shared Mod Menu opens by itself): first
// person none; menu none; walk B double tap 0.5 s, Ctrl (17); sprint L3 tap, Shift (16); camera distance R3 (0.5 s)
// 1.12.168 (user: a pad walks with its stick; the keys as in the shipped preset): walk no pad button, Shift (16), double
// tap 0.29 s; sprint L3 tap, Ctrl (17) (were walk Ctrl, sprint Shift)
// 1.12.169 (user): Camera mode (first person) R3 hold 0.8 s by default again (R3 held + right stick still zooms: a stick
// move ends the hold)
constexpr Bind BIND_DEF[B_N] = {{1ull << 5, TR_HOLD, 0.8f, 0}, {0, TR_DOUBLE, 0.35f, 0}, {0, TR_DOUBLE, 0.29f, 16},
                                {1ull << 4, TR_TAP, 0.35f, 17},
                                {1ull << 5, TR_HOLD, 0.5f, 0}, {1ull << 5, TR_TAP, 0.3f, 0}};
Bind g_bind[B_N] = {BIND_DEF[0], BIND_DEF[1], BIND_DEF[2], BIND_DEF[3], BIND_DEF[4], BIND_DEF[5]};
const char* const BIND_KEY[B_N] = {"first_person", "menu", "walk", "sprint", "zoom", "recenter"};
const char* const TRIG_WORD[3] = {"tap", "double", "hold"};
const char* const BTN_NAME[16] = {"A", "B", "X", "Y", "L3", "R3", "L", "R", "ZL", "ZR", "Plus", "Minus", "Left", "Up", "Right", "Down"};
// 1.12.89: pend = a double tap's second press, fired on its release unless cancel (the zoom moved the stick meanwhile)
struct BindRun { bool down, fired; u64 downTick, tapTick; bool pend, cancel; };
BindRun g_bindRun[B_N];
// 1.12.89 zoom (View Third person, our camera): R3 held + right stick up / down changes the distance (camera turning
// off meanwhile), the mouse wheel by notches; at the shortest distance a push held for the binding's seconds (stick) or
// one more notch (wheel) goes to first person, pulling back out returns to third person at the shortest distance
// 1.12.128 (user: all of it in the Controls tab): the button = g_bind[B_ZOOM], the numbers = Tune zoom* (ZoomMin / ZoomMax)
bool g_zoomStick; float g_zoomRy, g_zoomPush; u64 g_zoomTick;
float g_gcTurn;  // 1.12.90: the walk follow's yaw for the game's camera (rad, + = left), taken by its next update
// 1.10.63 (phase 9 step 4): first person mode; switch time = blend between the game's camera and ours; crosshair
// menu v2 step 6: the View choice. 1.12.147 (user): First person and Third person are one View, Immersive Camera (FM_IMM:
// through his eyes or the mod's camera behind him, s.toggled = first person; the button / zoom switch between them),
// FM_ORIGINAL = Original Style, FM_GAME = Default Game Camera (the mod's first person only by the button). Old file
// words: first_person / third_person / always -> immersive, toggle_aim -> original (ParseSettings)
enum { FM_IMM, FM_ORIGINAL, FM_GAME, FM_N };
const char* const FM_WORD[FM_N] = {"immersive", "original", "game_camera"};
int g_fpMode = FM_IMM;
// 1.10.65: the switch's feel: in / out time (s, 0 = cut), head hides at (1.10.66: arc removed, user). Glides: its curve
// is the General tab's Start / End softness now (Glide); an old file's curve = linear / soft_end loads as softness
const char* const CV_WORD[3] = {"smooth", "linear", "soft_end"};
struct ViewSet { float swIn, swOut; float headHide; int cross; float crossSize; float crossCol[4]; };
constexpr ViewSet VIEW_DEF = {0.3f, 0.3f, 0.5f, 0, 4.f, {1.f, 1.f, 1.f, 0.8f}};
ViewSet g_view = VIEW_DEF;
const char* const CROSS_WORD[2] = {"aiming", "always"};
volatile int g_keyFire;   // bit i: PC key of binding i pressed (window thread), taken in the view update
volatile int g_keyHeld;   // 1.10.75: bit i: PC key of binding i is down now (window thread; walk's Hold)
volatile bool g_walkOn;   // 1.10.75: the walk binding is on (view update; read by the npad hook)
volatile int g_walkStep;  // 1.12.141: which walk speed is on (1..3; 0 = off): Tap / Double tap step through the added ones
inline void WalkOff() { g_walkOn = false; g_walkStep = 0; }
int g_capBind = -1;       // binding whose button(s) the menu is recording; -1 none
u64 g_capMask, g_capTick; bool g_capArmed;
// one binding against the pads this view: true once when it triggers
bool BindStep(int i, u64 buttons) {
    const Bind& b = g_bind[i];
    BindRun& r = g_bindRun[i];
    bool now = b.mask && (buttons & b.mask) == b.mask, fire = false;
    u64 t = Ticks();
    float secs = static_cast<float>(t - r.downTick) / static_cast<float>(TickFreq());
    if (now && !r.down) {
        r.downTick = t; r.fired = false; r.cancel = false;
        if (b.trig == TR_TAP) fire = true;
        else if (b.trig == TR_DOUBLE) {
            if (r.tapTick && static_cast<float>(t - r.tapTick) / static_cast<float>(TickFreq()) < b.time) { r.pend = true; r.tapTick = 0; }
            else r.tapTick = t;
        }
    } else if (now && b.trig == TR_HOLD && !r.fired && secs >= b.time) { fire = true; r.fired = true; }
    else if (!now && r.down && r.pend) { r.pend = false; fire = !r.cancel; }  // 1.12.89: on the second release
    r.down = now;
    return fire;
}
// 1.12.175: the re-center binding. Tap: on release, held at most its seconds, not cancelled (another binding fired, the
// zoom moved the stick, the menu took the pads); Double tap / Hold as BindStep
bool RcStep(u64 buttons) {
    const Bind& b = g_bind[B_RECENTER];
    if (b.trig != TR_TAP) return BindStep(B_RECENTER, buttons);
    BindRun& r = g_bindRun[B_RECENTER];
    bool now = b.mask && (buttons & b.mask) == b.mask, fire = false;
    u64 t = Ticks();
    if (now && !r.down) { r.downTick = t; r.cancel = false; }
    else if (!now && r.down) fire = !r.cancel && static_cast<float>(t - r.downTick) / static_cast<float>(TickFreq()) <= b.time;
    r.down = now;
    return fire;
}
// the game gets R3 until this tick (the npad hooks OR it in after taking R3 away); 0.12 s = a few of its pad reads
constexpr float RC_SEND = 0.12f;
volatile u64 g_rcUntil;
void RcSend() { g_rcUntil = Ticks() + static_cast<u64>(RC_SEND * static_cast<float>(TickFreq())); }
u64 RcBits() { return g_rcUntil && Ticks() < g_rcUntil ? 1ull << 5 : 0; }
// the buttons the mod takes from the game: R3 while one of its bindings uses it (1.12.96)
u64 R3Ours() {
    u64 m = 0; for (int i = 0; i < B_N; i++) if (i != B_SPRINT) m |= g_bind[i].mask;
    return m & (1ull << 5);
}
constexpr u32 STALE_LIMIT = 30;     // views without a Link update (pause, loading): the normal camera comes back
constexpr float HIDE_SCALE = 0.001f;
constexpr float PI = 3.14159265f;

#include "tune.inc"
#include "state.inc"
#include "model.inc"
#include "trace.inc"
#include "clips.inc"
#include "rules.inc"
#include "types.inc"
#include "settings.inc"
#include "actor.inc"
#include "head.inc"
#include "items.inc"
#include "body.inc"
#include "input.inc"
#include "camera.inc"
#include "aim.inc"
#include "sprint.inc"
#include "view.inc"

}  // namespace

#include "clip_ages.inc"  // 1.12.161 (phase 15c): the animations one Link only plays (generated: tools/gen_clip_ages.py)
#include "menu.inc"   // the in-game menu (both platforms); drawn by the platform's overlay

#ifdef HOOKSHOT
#include "hooks_hs.inc"
#else
#include "hooks_switch.inc"
#endif
