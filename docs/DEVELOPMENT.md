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
  works it too (a click is a touch). Save keeps the settings in `sdmc:/OoT-Mods/oot_immersive_camera.txt`. (HSML 2.1:
  this module carries no menu; its page is in HSML's Mod Menu, so HSML must be installed. Without it the log says
  `no Mod Menu: HSML not installed` and the mod runs from its settings file.)
- The menu's screen path is Fast Travel's (HanSoloBlaster, afiaka87; MIT), in HSML's module since 2.1. Not tested
  together with Fast Travel or Mirror Mode (the same hook sites).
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
- The third person camera's values in use come from `TpUse` (`src/camera.inc`): the ground's, or while Link rides with
  "Own values on horseback" the horse's, glided in and out (the zoom moves `TpZoomDist`; offline: export `HsfpHorseStep`).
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
  - Overlays: `hookshot/overlay.cpp` (a Vulkan layer; mouse, keyboard, pads) and on Switch the HSML module (HSML 2.1:
    `../hsml/switch/`; ImGui painted on the CPU, copied onto the game's screen image; pads, touch). This module is its
    client (`../hsml/switch/client/hsml_client.inc`, included by `src/hooks_switch.inc`). Switch files and the test
    pad: `src/host_nx.inc`. Facts: `docs/findings/switch-menu.md`.
  - A row that only makes sense with a mouse or a keyboard goes inside `if (HOST_PC)`; a text field is `TextField(...)`
    (keyboard on PC, on-screen keyboard elsewhere).
  - HSML 2.1: the page is built from HSML's menu kit (`../hsml/sdk/hsml_kit.hpp`, namespace `hsk`; the Switch build
    copies it): section heads, tooltips and the help box (`hsk::Tip` into `g_help`), resets (an Actions line's says
    "Back to the action group's value": `hsk::Reset`'s lead), choices (`hsk::Choice`, `hsk::ChoiceZ` for a `"a\0b\0"`
    list), the binding table (blocks when the page is narrow or its columns don't fit; the recording text with Cancel),
    a group's and an entry's tools on their line (`hsk::BeginLineTools` / `LineTool`), buttons that ask first, the tab
    strip, and its narrow rule (48 letters; a row's value goes under its label when less than 10 letters are left beside
    it). What the kit has no pattern for (the value columns, the Camera Mode / Link header, the Actions and Items lists)
    stays in `menu.inc` with the kit's measures and colours. A new row: a `SET[]` entry (`src/registry.inc`) shows
    through `SetRows`; a hand-written one is `VLabel` + `ValCell()` + a control + its reset. An item of its own reports
    itself to HSML's layout check with `Pr(__LINE__)` (`hsk::Probed`), a tree line with `hsk::ProbedTree`; the check:
    in `../hsml`, `sh build.sh ui-check-mod ../oot-first-person/out/hookshot/immersive-camera.dll <folder>` with a
    folder that holds `mod.txt` and a settings file (`work/phase5c/check/Immersive Camera`, `... adv` for Advanced and
    the Debug tab).

**Build**
- Switch: `sh build.sh`. Needs devkitPro, exlaunch in `vendor/exlaunch` (commit f9f4b0d, the same as oot-ragdoll) and
  Dear ImGui in `vendor/imgui` (v1.91.9, the Hookshot build's copy; its configuration is `../hsml/switch/nx_imconfig.h`).
  Output: `out/immersive-camera/exefs/subsdk6`. Copy it into the emulator's mod folder (fritchii: `load/0400486024DEC000/immersive-camera/exefs/`).
- Hookshot: needs msys2 ucrt64 g++ and `../hsml` next to this repo.
  - `sh ../hsml/build.sh` builds the loader.
  - `sh hookshot/build.sh` builds the mod: `out/hookshot/immersive-camera.dll`.
  - Linux (HSML 2.1, on Linux or in WSL): `sh hookshot/build.sh linux` -> `out/linux/immersive-camera.so`; `linux-test`
    (the test list against the port's ELF), `linux-settings-test` (the same golden files). `hookshot/hs_rt.cpp` has the
    OS block at its top; `src/` is the same for both.
  - Release zip: `python release/hookshot/pack.py` (overwrites the 0.6.0 zip). It holds the mod and the source;
    the loader ships as HSML's own zip.

**Porting a hook**: see "Porting a Switch hook" in `../hsml/README.md` (`hsport.py`, lr filters, import thunks). Put
the new site into the map at the top of `hookshot/hooks_hs.inc` and into the list in `hookshot/build.sh test`.

**Testing**
- Offline: `sh hookshot/build.sh test` checks every hooked and called function against hookshot.exe.
- Offline: `sh hookshot/build.sh settings-test` (settings files read and written again, compared with known output).
- Offline: `sh hookshot/build.sh menu-preview` draws the Switch menu's tabs with the Switch build's CPU painter and
  writes them to `build/menu-preview/nx-<tab>.png` (`menu-preview 0` = the PC rows). A menu change is visible without a game.
  `sh hookshot/build.sh menu-text <file> [nx] [w] [h] [scale] [settings file]` writes every tab's labels and values as
  text (a before / after inventory of a menu change).
- In game, Hookshot: copy the two DLLs into the Hookshot folder as above and read both logs. Unattended:
  `tools/gamewin.ps1` and the test pad (`<Triforce>\hsfp_test.txt`), see CLAUDE.md.
- In game, Switch: `python deploy.py`, then `tools/emuwin.ps1 launch` (fritchii, no focus kept), `python tools/nxpad.py
  load menu ZR Down A` (pads through the emulator's debug server), `tools/emuwin.ps1 shot <png>` / `click <x> <y>` (a
  touch) / `log`. The mod's own test pad: `sdmc:/OoT-Mods/fp_test.txt` (same lines as hsfp_test.txt; its `tx= ty=`
  finger no longer reaches the menu since HSML 2.1; only looked at when the file exists at start). `python tools/nxdis.py <main offset>` disassembles the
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
| In-game menu | the same menu, painted on the CPU and copied onto the screen image; opens at the left (HSML 2.1: by the HSML module; none without it) | Vulkan layer | `src/menu.inc`; Switch since 1.12.117 |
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
