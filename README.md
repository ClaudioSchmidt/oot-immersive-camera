# Immersive Camera

First- and third-person camera mod for The Legend of Zelda: Ocarina of Time (Switch 2). The eye sits on Link's head
bone, so the view follows his animations; his own body stays visible.

| | |
|---|---|
| Version | 0.12.4 |
| Game | OoT (Switch 2) 1.1.1, title 0400486024DEC000 (other builds: the mod stays off) |
| Runs on | Windows and Linux (the PC ports Hookshot, Longshot, Triforce, ReLink, ReKarina), Switch / emulator |
| Needs | [HSML](https://github.com/ClaudioSchmidt/hsml) 2.1.5 on every platform |
| Download | [GameBanana](https://gamebanana.com/mods/740689) |
| License | GPL-2.0 (exlaunch); based on [First Person](https://github.com/Kabosune/oot-remake-modding) 1.2.0 by KaboWabo/Kabosune (MIT) |

## Tested

Immersive Camera 0.11.0 with HSML 2.1.0, 2026-11-26; Hookshot v3.0.2 2026-11-27. Linux: in WSL with a software renderer.

| System | Port | Version | Mod loads | Menu in a save | First person | Third person | Original Style | Default Game Camera |
|---|---|---|---|---|---|---|---|---|
| Windows | Hookshot | v3.0.2 | yes | yes | yes | yes | yes | yes |
| Windows | Hookshot | v2.3.2 | yes | yes | yes | yes | yes | yes |
| Windows | Triforce | v0.8.3 | yes | yes | yes | yes | yes | yes |
| Windows | ReLink | v0.7.9.4 | yes | yes | yes | yes | yes | yes |
| Windows | Longshot | v3.2.0 | yes | yes | yes | yes | yes | yes |
| Windows | Fritchii | v6.5 | yes | yes | yes | yes | not yet | not yet |
| Windows | Lichii | build-410 | yes | yes | yes | yes | not yet | not yet |
| Windows | ReKarina | 2.0.10 | yes | yes | yes | yes | not yet | not yet |
| Linux | Hookshot | v3.0.2 | yes | not yet | not yet | not yet | not yet | not yet |
| Linux | Hookshot | v2.3.2 | yes | not yet | not yet | not yet | not yet | not yet |
| Linux | Triforce | v0.8.3 | yes | not yet | not yet | not yet | not yet | not yet |
| Linux | Longshot | v3.2.0 | yes | not yet | not yet | not yet | not yet | not yet |
| Switch 2 | hardware | | not tested | | | | | |

| With | Result |
|---|---|
| A Hookshot port's mouse camera | recommended: native mouse input, not the mouse as right stick (where the port offers it) |
| A Hookshot port's own sprint button, walk button, camera sensitivity, FOV or invert | can conflict with this mod's; if an input acts oddly, check the port's settings |
| 2D pop-ups on Hookshot ports (speech bubble over an NPC, rupee count after a pickup) | known issue with this mod's camera: they flicker and sit a little offset |

## What it does

| Part | What |
|---|---|
| Views | Immersive Camera: first person, or the mod's third-person camera behind Link; switched by button or by zooming. Original Style: the game's camera, first person while aiming or by button. Default Game Camera: the game's camera, first person by button |
| On horseback | the third-person camera can have its own distance, height, side, tilt and lag (Camera tab, Third person camera, On horse; off by default) |
| Per action | camera mode, head follow and re-centering per animation group, state and clip; young and adult Link apart |
| Aiming | bow, hookshot, slingshot, boomerang aim at the screen centre; arms, item and shield follow the view |
| Movement | walk backwards facing the view, walk speeds, sprint, optional no snap-to-target |
| Mouse (PC) | mouse look through the port's native mouse camera, mouse wheel zoom |
| Menu | a page in HSML's Mod Menu, built from HSML's menu kit; every value works at once; presets |
| Head patch | optional: hides Link's cap, fringe and earrings in first person (below) |

## How it works

| Part | What |
|---|---|
| Eye | each frame, after the game writes the gameplay view matrix, the mod replaces its translation with a point on Link's Head bone (the bone's world matrix from his skeleton) |
| Head and body | hooks around the skeleton's world calc: the head is hidden in first person (`hideHead`), head and neck turn to the view (`src/head.inc`), the drawn body turns to the view or the walk direction (`src/body.inc`) |
| Third person | the mod's own camera: distance, height, side, tilt, lag; the zoom moves between it and first person |
| Rules | a table of the game's animation groups, states and clips decides camera mode, head follow and re-centering for the action that plays (`src/rules.inc`, `src/catalogue.inc`) |
| Input | Switch: a hook in the game's npad read loop. PC: detours on the port's pad reads. The mod's buttons are bindings (`[buttons]` in the settings file) |
| Version check | fingerprints of the hook sites (the instruction word at each); a mismatch keeps the mod off and logs it |
| One source | `src/` builds the Switch module (exlaunch hooks at main + offset) and the PC DLL / `.so` (HSML detours on the same functions) |
| Settings | a readable text file, written with the defaults when missing. One table (`src/registry.inc`) holds every plain value: the file's writer and reader and the menu's Reset buttons go through it |

Findings on the game's camera, player and animations: [docs/findings/](docs/findings/). Development notes:
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Controls (shipped preset)

| Action | Default | Settings line (`[buttons]`) |
|---|---|---|
| Menu | R3 twice / Insert (HSML's binding) | (HSML Settings, Controls) |
| This menu (straight to this page) | none | `menu = none hold 0.2 0` |
| Camera mode (first person on / off) | R3 held 0.8 s | `first_person = R3 hold 0.8 0` |
| Camera distance (all the way in: first person) | R3 held + right stick; mouse wheel | `zoom = R3 hold 0.5 0` |
| Sprint | L3 tap / Ctrl | `sprint = L3 tap 0.35 17` |
| Walk (6 %, again 70 %, again off) | Shift twice | `walk = none double 0.29 16` |

- Line format: `name = buttons trigger seconds pc_key`.
- Buttons: one or two of `A B X Y L3 R3 L R ZL ZR Plus Minus Left Up Right Down` joined by `+`, or `none`.
- Trigger: `tap`, `double`, `hold`.
- pc_key: Windows virtual-key number, 0 = none.
- In the menu: Controls tab, Set records one or two buttons.

## Files

| | Windows | Linux | Switch / emulator |
|---|---|---|---|
| Mod | `mods\Immersive Camera\hsml\immersive-camera.dll` | `mods/Immersive Camera/hsml/immersive-camera.so` | `immersive-camera/exefs/subsdk6` in the game's mod folder |
| Settings | `<game>\oot_immersive_camera.txt` | `<game>/oot_immersive_camera.txt` | `sdmc:/OoT-Mods/oot_immersive_camera.txt` |
| First person on / off, camera distances | `<game>\oot_immersive_camera_state.txt` | the same | `sdmc:/OoT-Mods/oot_immersive_camera_state.txt` |
| Presets | `mods\Immersive Camera\presets\` | `mods/Immersive Camera/presets/` | `sdmc:/OoT-Mods/presets/` |
| Log | `hsfp.log`, `hsml.log` | the same | the emulator's log |
| HSML | `hsml\`, `mfplat.dll` | `hsml/` | the folder `HSML` beside the mod's, enabled |

- First start without a settings file: the preset `Immersive WiP` (`release/presets/`) becomes the settings.
- fritchii's mod folder: `%APPDATA%\fritchii\load\0400486024DEC000\`.

## Head patch (optional)

| | |
|---|---|
| What | `tools/hide_head.py` splits Link's head parts (cap, fringe, earrings) out of the game's own model files, so the mod can hide them |
| Files | Nintendo's files are never shipped: the tool reads the user's game (1.1.1 only) and writes 6 patched files into the mod's `romfs` |
| Needs | Python 3.14 (or 3.8+ with `zstandard`) |
| Undo | `python hide_head.py --undo` |
| In the zips | PC and Switch (`head-patch\`, steps in `HEAD-PATCH.txt`); not in the Linux zip |

## Layout

| Path | What |
|---|---|
| `src/main.cpp`, `src/*.inc` | game logic for every platform, one `.inc` per subject (view, camera, head, body, aim, items, rules, cutscenes, sprint, settings, menu, ...) |
| `src/platform.hpp` | host access: guest memory, guest calls, log, ticks; on PC through `hookshot/platform_hs.hpp` |
| `src/hooks_switch.inc`, `src/host_nx.inc` | Switch: exlaunch hooks at main + offset, SD card files, the HSML client |
| `hookshot/` | PC (Windows and Linux): hook map (`hooks_hs.inc`), detours, PC keys, mouse (`hs_rt.cpp`), offline tests, `mod.txt.in` |
| `src/menu.inc`, `src/registry.inc` | the menu page (Dear ImGui, HSML's kit `sdk/hsml_kit.hpp`) and the table of every setting |
| `tools/` | head patch, model and animation table generators |
| `tests/settings/` | settings files read and written again, compared with golden output |
| `release/` | the zips' texts, the shipped preset, `pack.py` |
| `docs/` | [DEVELOPMENT.md](docs/DEVELOPMENT.md), findings on the game's camera, player and Hookshot |

## Build

HSML's source beside this repo (`../hsml`); tools as in HSML's [CONTRIBUTING](https://github.com/ClaudioSchmidt/hsml/blob/main/docs/CONTRIBUTING.md).

```sh
git clone https://github.com/shadowninja108/exlaunch vendor/exlaunch && git -C vendor/exlaunch checkout f9f4b0d
git clone --depth 1 -b v1.91.9 https://github.com/ocornut/imgui vendor/imgui
sh build.sh                        # Switch (devkitPro devkitA64): out/immersive-camera/exefs/subsdk6
sh hookshot/build.sh               # Windows (msys2 ucrt64 g++): out/hookshot/immersive-camera.dll + mod.txt
sh hookshot/build.sh test          # offline: every hooked / called function against the port's exe
sh hookshot/build.sh settings-test # offline: tests/settings round trips
sh hookshot/build.sh menu-preview  # offline: menu tabs as PNGs (PC and Switch painter)
sh hookshot/build.sh linux         # Linux / WSL: out/linux/immersive-camera.so + mod.txt; linux-test, linux-settings-test as above
python release/pack.py             # release zips: pc and switch; `python release/pack.py linux`: the Linux zip
```

## Credits

- [First Person](https://github.com/Kabosune/oot-remake-modding) by KaboWabo/Kabosune (MIT), the base
- [exlaunch](https://github.com/shadowninja108/exlaunch) by shadowninja108 (GPL-2.0)
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut (MIT)
- Switch menu screen path from [Fast Travel](https://github.com/afiaka87/oots2-release) by HanSoloBlaster and afiaka87 (MIT): in the mod's own Switch menu up to 0.10.2; since then the menu, and that code, is HSML's
- hotoni (L3 Sprint Toggle): where the game reads the sprint bit; sonofsilvanus (No Melee Auto-aim): the auto-aim values

Code written with Claude Opus 5.5 and Claude Fable 5.2 (Anthropic); idea, design, tuning and testing by ClaudioSchmidt.
Breakdown on the [GameBanana page](https://gamebanana.com/mods/740689).
