// Platform layer: main.cpp's game logic runs on the Switch (exlaunch, Eden) and in Hookshot (a HSML mod DLL).
// Guest addresses stay guest addresses everywhere (uintptr_t); host access only through:
//   Main()                  guest address of main's start
//   P<T>(guest) / Rd<T>()   host pointer to guest memory (0 stays nullptr) / read
//   CallGuest(fn, args...)  call a game function at a guest address (integer / pointer args only)
//   ToGuest / FromGuest     local buffers for pointer args (Switch: the buffer itself; Hookshot: copied to guest stack)
//   GuestHeapPtr(p)         p lies where the game's heap and resources are (a plausible pointer)
//   FP_LOG, Ticks, TickFreq
// The in-game menu (src/menu.inc) and its host, the same list on every platform:
//   MenuOpen / MenuTakesPad / MenuToggle / MenuPad(buttons, lx, ly) / MenuFrame   the menu's host (view update, game
//                           thread). The mod's page in a shared menu: HSML's on PC, the Mod Menu on Switch
//   MenuPassPad / MenuSetPassPad / MenuMouseBlock     the game keeps the pads while it is open (PC: the mouse works it)
//   HOST_PC      mouse and keyboard: PC key column, mouse rows       HOST_PANEL   ImGui's display is the menu's panel
//   HOST_SHARED  the page is in a shared menu (HSML's on PC, the Mod Menu on Switch), which has its own Menu size,
//                Save button and unsaved mark: the page shows none of them
//   HostSaveSettings, HostPresetList / Save / Load / Delete / Msg    the settings file and the presets folder
//   HostKeyName / HostCaptureKey / HostCapturingKey                  PC keys of the bindings
// Hookshot: hookshot/platform_hs.hpp (hs_rt.cpp; HSML's menu). Switch: below (hsml switch/client/hsml_client.inc,
// host_nx.inc).
#pragma once

#ifdef HOOKSHOT
#include "platform_hs.hpp"
#else
#include "lib.hpp"
#include "nn/fs.hpp"
#include <atomic>
namespace nn::fs {  // not declared in exlaunch's nn/fs.hpp (as in oot-ragdoll)
    Result MountSdCard(char const* mount);
    Result GetEntryType(DirectoryEntryType* type, char const* path);
    Result SetFileSize(FileHandle handle, s64 size);
}

inline uintptr_t Main() { return exl::util::modules::GetTargetStart(); }
template<typename T> T* P(uintptr_t a) { return reinterpret_cast<T*>(a); }
template<typename T> T Rd(uintptr_t a) { return *P<T>(a); }
template<typename... A> void CallGuest(uintptr_t fn, A... a) { reinterpret_cast<void (*)(A...)>(fn)(a...); }
inline bool GuestHeapPtr(uintptr_t p) { return p >= 0x800000000 && p < 0x4000000000; }   // game heap / resources
inline uintptr_t ToGuest(const void* p, size_t) { return reinterpret_cast<uintptr_t>(p); }
inline void FromGuest(void*, uintptr_t, size_t) {}
inline u64 Ticks() { u64 t; asm volatile("mrs %0, cntpct_el0" : "=r"(t)); return t; }
inline u64 TickFreq() { u64 f; asm volatile("mrs %0, cntfrq_el0" : "=r"(f)); return f ? f : 19200000; }
// the emulator log as Logging.Log(fmt, ...) writes it, and HSML's Log page while `log` is 0 (hsml
// switch/client/hsml_client.inc; HSML_NX_LOG_FORWARD in hooks_switch.inc)
void HsmlNxLogf(const char* fmt, ...);
#define FP_LOG(...) HsmlNxLogf(__VA_ARGS__)
inline void MouseLook(float* yaw, float* pitch) { *yaw = *pitch = 0; }   // no mouse on the Switch
inline int MouseWheel() { return 0; }
inline bool MouseCamMoved(u64) { return false; }
inline u32 MouseCamCalls() { return 0; }
// in-game menu: a page in HSML's Mod Menu (HSML 2.1: this module carries no menu; hsml switch/client/hsml_client.inc,
// included by hooks_switch.inc: the HSML module, or a released mod that carries the menu, hosts it, CPU painted and
// copied onto the game's screen image; this mod's page is registered there as on PC; without a host there is no menu).
// host_nx.inc keeps this mod's files on the SD card. HOST_SHARED: the shared menu owns Menu size, Save and the unsaved
// mark
constexpr bool HOST_PC = false, HOST_PANEL = true, HOST_SHARED = true;
#include "hsml_menu.hpp"
void NxFpMenuFrame();   // hooks_switch.inc
inline bool MenuOpen() { return HsmlMenuIsOpen(); }
inline bool MenuTakesPad() { return HsmlMenuTakesPad(); }
inline int MenuMouseBlock() { return 0; }
inline void MenuToggle() { HsmlMenuOpen(); }   // this mod's shortcut: the menu at its page, closed when it shows it
inline void MenuPad(u64, float, float) {}      // (the host reads the pads for the menu itself)
inline void MenuFrame() { NxFpMenuFrame(); }
inline bool MenuPassPad() { return false; }
inline void MenuSetPassPad(bool) {}
void HostSaveSettings();
int HostPresetList(char (*names)[48], int max);
bool HostPresetSave(const char* name, int parts);
void HostPresetLoad(const char* name);
bool HostPresetDelete(const char* name);
const char* HostPresetMsg();
inline void HostKeyName(int, char* out, int cap) { if (cap > 4) __builtin_memcpy(out, "none", 5); }
inline void HostCaptureKey(int) {}
inline int HostCapturingKey() { return -1; }
bool NxTestPad(u64* buttons, float* sticks);   // host_nx.inc: the test pad's buttons / sticks while a script runs
void NxTestPadStates(uintptr_t states);        // ... written into the game's 16 npad states
struct OwnPad {};
void SwFpStateWrite(const char* text, size_t n);   // 1.12.78: hooks_switch.inc, first person on / off (1.12.147: + camera distances) to sdmc:/OoT-Mods/oot_immersive_camera_state.txt
inline void FpStateWrite(const char* text, size_t n) { SwFpStateWrite(text, n); }
#endif
