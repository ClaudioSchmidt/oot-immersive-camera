// Hookshot platform (see src/platform.hpp), on the HSML mod runtime (../../hsml/sdk/hsml_mod.hpp: P, Rd, Main,
// GuestHeapPtr, CallGuest, ToGuest, FromGuest, Ticks, HsLog; guest memory at host = guest + 0x100000000000, main at
// guest 0x80020000). This mod's detours, tune file and mouse are in hs_rt.cpp. No windows.h here (main.cpp has names
// like near).
#pragma once
#include "hsml_mod.hpp"
#include "hsml_menu.hpp"

#define FP_LOG(...) HsLog(__VA_ARGS__)
// Hookshot's native mouse camera since the last call, rad (yaw + = left, pitch + = up), with its sensitivity / invert
void HsMouseLook(float* yaw, float* pitch);
inline void MouseLook(float* yaw, float* pitch) { HsMouseLook(yaw, pitch); }
void HsWheel(int delta);   // 1.12.89 (the game window, through HSML's menu: hs_rt.cpp PageInput): wheel turned while the menu is closed (WHEEL_DELTA units)
int HsWheelTake();         // notches since the last call (+ = away from you)
bool HsZoomStick();
int HsInvert();            // 1.12.166: bit 0 = invert left / right, bit 1 = up / down (right stick and mouse)
bool HsGcFovOn();          // 1.12.99: the port's field of view scaling stays off (our value in the camera's projection)
u64 HsGameButtonMask();    // 1.12.96: buttons the game doesn't get (R3 while the mod uses it)
u64 HsGameButtonAdd();     // 1.12.175: buttons the game gets from the mod (R3: the re-center binding)
float HsGcTurnTake();      // 1.12.94: deg, the walk follow's turn for the game's camera (hs_rt's mouse camera hook)        // 1.12.91: R3 zooms now (hs_rt's npad hook gives the game a resting right stick)
inline int MouseWheel() { return HsWheelTake(); }
u64 HsMouseCamTick();      // 1.12.90 (hs_rt.cpp): tick the mouse last turned the game's camera (first person off)
inline bool MouseCamMoved(u64 now) { u64 t = HsMouseCamTick(); return t && now - t < TickFreq() / 10; }
u32 HsMouseCamCalls();   // 1.12.17 trace: calls of the port's mouse camera so far
// 1.12.57 mouse aim loop: the mouse counts taken while aiming (since the last call) / the right stick X the game gets (-1..1)
void HsAimMouse(int* dx, int* dy);
void HsAimStick(float x, bool on);
inline void AimMouse(int* dx, int* dy) { HsAimMouse(dx, dy); }
inline void AimStick(float x, bool on) { HsAimStick(x, on); }
void HsAimStickY(float y, bool on);   // 1.12.69: the right stick Y the game gets (-1..1, + = up)
inline void AimStickY(float y, bool on) { HsAimStickY(y, on); }
bool HsBbBoolHooked();   // 1.12.188
inline bool BbBoolHooked() { return HsBbBoolHooked(); }
bool HsAimMouseAvail();   // the mouse take is hooked
inline bool AimMouseAvail() { return HsAimMouseAvail(); }
bool HsRkMouseMoved();   // 1.12.198: ReKarina's mouse counts changed since the last call (false on other ports)
// 1.12.65: the free look's mouse turn, deg per count (yaw + = left, pitch + = down); false until learned
bool HsAimMouseScale(float* yaw, float* pitch);
inline bool AimMouseScale(float* yaw, float* pitch) { return HsAimMouseScale(yaw, pitch); }
inline u32 MouseCamCalls() { return HsMouseCamCalls(); }
// in-game menu: a page in HSML's shared menu (hsml_menu.hpp; hs_rt.cpp registers src/menu.inc's FpMenuPage). HSML owns
// the window, the pads while it is open (it clears the states before this mod reads them), the mouse over it, the
// menu's size and "the controller works the menu". From the game window through HSML: the bindings' PC keys, the wheel
void HsCaptureKey(int bind);        // 1.10.61: the next key pressed becomes binding bind's PC key (-1: stop)
int HsCapturingKey();
void HsKeyName(int vk, char* out, int cap);   // "none" for 0
u64 HsMenuPadButtons();             // the buttons held on all pads as HSML read them (while its menu has the pads)
bool HsCapturingPad();              // hooks_hs.inc: a binding row records its pad buttons
bool HsPassPadFile();               // menu_input of the settings file: not used any more (HSML's setting), kept as read
void HsSetPassPadFile(bool on);
int HsBindKey(int i);               // hooks_hs.inc: binding i's PC key (0 none); 0 first person, 1 menu
void HsKeyFire(int i);
void HsKeyHeld(int i, bool down);   // 1.10.75: binding i's PC key down / up (walk's Hold)
float HsMoveScale(float lx, float ly, u64 buttons);
// 1.10.76 (phase 9 step 7) presets (hs_rt.cpp): files <mod>\presets\<name>.txt (1.12.135; was <Triforce>\presets\); parts bits: camera 1, re-centering 2,
// buttons 4, general 8. Load is queued and runs in the next view update (game thread)
int HsPresetList(char (*names)[48], int max);
bool HsPresetSave(const char* name, int parts);
void HsPresetLoad(const char* name);
bool HsPresetDelete(const char* name);
const char* HsPresetMsg();   // last result line for the menu  // 1.10.75: share of the left stick's push the game gets (main.cpp MoveScale)
void HsBindSetKey(int i, int vk);
void HsSaveSettings();              // hs_rt.cpp
// ---- what the menu (src/menu.inc) needs from its host: the list in src/platform.hpp ----
// HOST_PC: mouse + keyboard (PC key column, mouse rows, "Game ignores input"). HOST_PANEL: ImGui's display is the menu's
// own panel. Here: PC, a window on the game's picture; the offline preview (menu_preview.cpp) can show the Switch's rows
extern bool g_hsPreviewNx;
#define HOST_PC (!g_hsPreviewNx)
#define HOST_PANEL (g_hsPreviewNx)
constexpr bool HOST_SHARED = true;   // the menu is a page in a shared menu, which owns Menu size, Save and the unsaved mark
inline void HostSaveSettings() { HsSaveSettings(); }
inline int HostPresetList(char (*names)[48], int max) { return HsPresetList(names, max); }
inline bool HostPresetSave(const char* name, int parts) { return HsPresetSave(name, parts); }
inline void HostPresetLoad(const char* name) { HsPresetLoad(name); }
inline bool HostPresetDelete(const char* name) { return HsPresetDelete(name); }
inline const char* HostPresetMsg() { return HsPresetMsg(); }
inline void HostKeyName(int vk, char* out, int cap) { HsKeyName(vk, out, cap); }
inline void HostCaptureKey(int bind) { HsCaptureKey(bind); }
inline int HostCapturingKey() { return HsCapturingKey(); }
inline bool MenuPassPad() { return HsPassPadFile(); }
inline void MenuSetPassPad(bool on) { HsSetPassPadFile(on); }
extern thread_local bool t_ownPad;   // our own pad reads (ReadAllPads): no stick scaling, no test pad
inline bool MenuOpen() { return HsmlMenuIsOpen(); }
inline bool MenuTakesPad() { return HsmlMenuTakesPad(); }
inline int MenuMouseBlock() { return 0; }      // (HSML holds a click on the menu back from the pad states itself)
inline void MenuToggle() { HsmlMenuOpen(); }   // this mod's shortcut: the menu at its page, closed when it shows it
inline void MenuPad(u64, float, float) {}
inline void MenuFrame() {}   // HSML draws the menu at present; the Switch build draws it here
struct OwnPad { OwnPad() { t_ownPad = true; } ~OwnPad() { t_ownPad = false; } };
// 1.12.78 (hs_rt.cpp): first person on / off to <Triforce>\oot_immersive_camera_state.txt (main.cpp FpStateStep, game thread)
void HsFpStateWrite(const char* text, size_t n);   // 1.12.147: + camera distances
inline void FpStateWrite(const char* text, size_t n) { HsFpStateWrite(text, n); }
