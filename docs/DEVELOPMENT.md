# Immersive Camera (oot-first-person)

A first-person view for Ocarina of Time (Switch 2, game 1.1.1). The eye sits on Link's Head bone, so it follows
animations and oot-ragdoll, and only his head is hidden. Hold R3 for 0.8 s to switch first person on or off
(`toggleHold`; 0 = tap R3).

It runs in two places from one source:
- Switch / emulator: an exlaunch module (`exefs/subsdk6`), so it needs no code cave in main. The reason for that:
  Ultrawide 43-18 HUD Edges writes the same bytes First Person 1.x uses.
- Hookshot: a HSML mod.

Based on First Person 1.2.0 by KaboWabo/Kabosune (MIT, https://github.com/Kabosune/oot-remake-modding); GPL-2.0 like
exlaunch.

Open work: [docs/open.md](docs/open.md). Technical facts: [docs/findings/](docs/findings/) (Hookshot:
`hookshot.md`, `hookshot-camera.md`).

## Users

**Switch / emulator**
- Install: copy `immersive-camera` into the game's mod folder (fritchii:
  `%APPDATA%\fritchii\load\0400486024DEC000\immersive-camera\exefs\subsdk6`).
- Turn off or uninstall: delete that folder.
- Log: the emulator's log (`[oot_first_person]` lines).
- Menu (1.12.117): R3 twice. D-pad / left stick move, A = change, B = back, ZL / ZR = tabs; in an emulator the mouse
  works it too (a click is a touch). Save keeps the settings in `sdmc:/OoT-Mods/oot_immersive_camera.txt`.
- The menu's screen path is Fast Travel's (HanSoloBlaster, afiaka87; MIT). Not tested together with Fast Travel or Mirror
  Mode (the same hook sites).
- Conflicts: First Person 1.x hooks the same spot (main+0x4C5068); this module then refuses to install, so turn
  1.x off.

**Hookshot** (v2.3.1)
- Requires HSML, its own download (`bin\dbghelp.dll`, see `../hsml`).
- Install: extract the zip into the Hookshot folder. That gives
  `mods\Immersive Camera\hsml\immersive-camera.dll`.
- Turn off: rename the folder to `_Immersive Camera`.
- Uninstall: delete `mods\Immersive Camera`.
- Logs (next to hookshot.exe): `hsml.log` should say `running`, `hsfp.log` should say `hooks installed`. If there is
  no `hsml.log` at all, HSML is missing.
- Settings: `hsfp_tune.bin` (written at first start), changed live with `python tools/tune.py --hookshot name=value`.
- Conflicts:
  - Delete the old test build's `.asi` (`bin\OptiScaler\plugins\immersive-camera.asi`); this version stays off while it
    is loaded.
  - ReShade as `bin\dxgi.dll` crashes Hookshot on NVIDIA, and as `bin\dbghelp.dll` it would replace HSML.
  - OptiScaler is fine.

## Developers

**Architecture**
- `src/main.cpp` and the `src/*.inc` files it includes (one per subject: tune, state, model, settings, head, body,
  items, camera, aim, view, ...) are the game logic for both platforms; hook bodies are `On*` functions.
- `src/platform.hpp` is all host access: guest memory `P` / `Rd`, `CallGuest`, `ToGuest`, log, ticks. On Hookshot
  it pulls in `hookshot/platform_hs.hpp`, which is built on `../hsml/sdk`.
- Where the hooks sit:
  - Switch: `src/hooks_switch.inc` (exlaunch hooks at main+offset).
  - Hookshot: `hookshot/hooks_hs.inc` (the hook map, the `Hs*` entry points and the Hookshot-only fixes) and
    `hookshot/hs_rt.cpp` (detours, tune file, mouse, Field of view).
- The in-game menu (1.12.117: both platforms):
  - `src/menu.inc`: every tab and row, written once with Dear ImGui (`vendor/imgui`, v1.91.9). Entry points
    `FpBuildMenu`, `FpCrosshair`, `FpDrawCrosshair`.
  - `src/menu_host.hpp`: what every overlay does the same way (ImGui style, pads as ImGui's navigation).
  - What the menu needs from its host is the `Host*` / `Menu*` list at the top of `src/platform.hpp` (settings file,
    presets, PC keys, `HOST_PC`, `HOST_PANEL`). A new platform implements that list and an overlay.
  - Overlays: `hookshot/overlay.cpp` (a Vulkan layer; mouse, keyboard, pads) and `src/overlay_nx.inc` (Switch: ImGui
    painted on the CPU by `src/ui_paint.cpp`, copied onto the game's screen image; pads, touch). Switch files and the
    test pad: `src/host_nx.inc`. Facts: `docs/findings/switch-menu.md`.
  - A row that only makes sense with a mouse or a keyboard goes inside `if (HOST_PC)`; a text field is `TextField(...)`
    (keyboard on PC, on-screen keyboard elsewhere).

**Build**
- Switch: `sh build.sh`. Needs devkitPro, exlaunch in `vendor/exlaunch` (commit f9f4b0d, the same as oot-ragdoll) and
  Dear ImGui in `vendor/imgui` (v1.91.9, the Hookshot build's copy; its configuration is `src/fp_imconfig.h`).
  Output: `out/immersive-camera/exefs/subsdk6`. Copy it into the emulator's mod folder (fritchii: `load/0400486024DEC000/immersive-camera/exefs/`).
- Hookshot: needs msys2 ucrt64 g++ and `../hsml` next to this repo.
  - `sh ../hsml/build.sh` builds the loader.
  - `sh hookshot/build.sh` builds the mod: `out/hookshot/immersive-camera.dll`.
  - Release zip: `python release/hookshot/pack.py` (overwrites the 0.6.0 zip). It holds the mod and the source;
    the loader ships as HSML's own zip.

**Porting a hook**: see "Porting a Switch hook" in `../hsml/README.md` (`hsport.py`, lr filters, import thunks). Put
the new site into the map at the top of `hookshot/hooks_hs.inc` and into the list in `hookshot/build.sh test`.

**Testing**
- Offline: `sh hookshot/build.sh test` checks every hooked and called function against hookshot.exe.
- Offline: `sh hookshot/build.sh settings-test` (settings files read and written again, compared with known output).
- Offline: `sh hookshot/build.sh menu-preview` draws the Switch menu's tabs with the Switch build's CPU painter and
  writes them to `build/menu-preview/nx-<tab>.png` (`menu-preview 0` = the PC rows). A menu change is visible without a game.
- In game, Hookshot: copy the two DLLs into the Hookshot folder as above and read both logs. Unattended:
  `tools/gamewin.ps1` and the test pad (`<Triforce>\hsfp_test.txt`), see CLAUDE.md.
- In game, Switch: `python deploy.py`, then `tools/emuwin.ps1 launch` (fritchii, no focus kept), `python tools/nxpad.py
  load menu ZR Down A` (pads through the emulator's debug server), `tools/emuwin.ps1 shot <png>` / `click <x> <y>` (a
  touch) / `log`. The mod's own test pad: `sdmc:/OoT-Mods/fp_test.txt` (same lines as hsfp_test.txt, plus `tx= ty=` for
  a finger; only looked at when the file exists at start). `python tools/nxdis.py <main offset>` disassembles the
  running game.
- A Hookshot-only change must leave the Switch build byte-for-byte the same: compare `sha256sum` of `subsdk6` before
  and after.
- Switch: no `nn::fs` call that can fail (a failing one at module start ends the game): go through `NxReadText`,
  `NxWriteAt`, `NxThere` in `src/host_nx.inc`. New sdk functions: look them up by name (`NxSdkSym`), never import them.
- Switch: keep the module near 30 MB of bss (`aarch64-none-elf-size` on the build's `exl.elf`): 47 MB ended the game at
  start (1.12.118, the menu's images).

## Platform differences

| Feature | Switch / emulator | Hookshot | Note |
|---|---|---|---|
| Loading | exlaunch module `subsdk6` | HSML mod DLL | |
| In-game menu | the same menu, painted on the CPU and copied onto the screen image; opens at the left | Vulkan layer | `src/menu.inc`; Switch since 1.12.117 |
| Menu input | pads, touch screen (emulator: mouse click in its window), on-screen keyboard | pads, mouse, keyboard | no hover with touch |
| Menu size (1.12.118) | scale x min(1, screen rows / 1080); the panel grows with it, up to 60 % x 92 % of the screen | scale in pixels; the window grows with it | Start tab, `menu_size` 75..300 %, default 150; set when the slider is let go |
| Module memory | 30 MB of bss; 47 MB ended the game at start | - | `docs/findings/switch-menu.md` |
| Settings, presets | `sdmc:/OoT-Mods/oot_immersive_camera.txt`, `presets/` | `<game folder>\oot_immersive_camera.txt`, `<mod folder>\presets\` (1.12.135) | Save in the menu; unsaved changes are shown (amber "Save *", 1.12.119) |
| Test pad | `sdmc:/OoT-Mods/fp_test.txt` | `<game folder>\hsfp_test.txt` | for unattended tests |
| Hook sites | inline hooks, also mid-function (view at main+0x4c5068) | detours at function starts; mid-function sites as lr-filtered calls or at the function's exit | map: `hookshot/hooks_hs.inc` |
| Version check | fingerprints of the hook sites | the same fingerprints (read from guest memory at the first hook), plus every `f_` function must exist | off cleanly otherwise |
| Mouse | none (right stick) | Hookshot's Native mouse camera turns the first-person view (`hos_mouse_camera` detour); As-the-stick mode goes through the stick | |
| Field of view | `fov` (tune) | first person: `fov` (tune); Hookshot's Field of view slider applies to third person only (`hos_oot_fov` skipped in first person) | |
| fov / near written | inside the camera update | at the camera update's entry (the game resets mgr+0x13c between updates); near copied into the projection object after it | |
| Camera actor pose, sound listener | follow our view (hook is before them) | redone after our view matrix | hook at the update's exit |
| Tuning | `tools/tune.py` over GDB | `tools/tune.py --hookshot` → `hsfp_tune.bin`, picked up within 0.5 s | |
| Log | emulator log | `hsfp.log`, `hsml.log` | |
| Walking mode (`walk_mode` in `hookshot_options.ini`) | - | **Known issue**: the body keeps facing forward instead of turning relative to the stick. So the head doesn't move on its own and the whole body turns with the view; walking backwards still turns the body a bit, as expected | not fixed yet |
| Aiming, Z-targeting, head follow | tested | less tested (quick port) | |

## What breaks when

| Change | Switch / emulator | Hookshot |
|---|---|---|
| Game update | fingerprints fail: the module refuses to install; needs new offsets | needs a new Hookshot build anyway; the fingerprints turn the mod off; needs new offsets |
| Hookshot update, same game | nothing | `f_` names usually stay. If one is gone, `hsfp.log` says `f_... missing` and the mod stays off. If `hos_mouse_camera` / `hos_oot_fov` are renamed, the mod still runs: the mouse only works in As-the-stick mode, and the Field of view slider also scales first person (logged) |
