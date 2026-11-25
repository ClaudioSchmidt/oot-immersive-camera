# Immersive Camera

First- and third-person camera mod for The Legend of Zelda: Ocarina of Time (Switch 2). The eye sits on Link's head
bone, so the view follows his animations; his own body stays visible. One source builds an exlaunch module for Switch /
emulators and an [HSML](https://github.com/ClaudioSchmidt/hsml) mod for the Hookshot-based PC ports.

| | |
|---|---|
| Version | 0.10.2 |
| Game | OoT (Switch 2) 1.1.1, title 0400486024DEC000 (other builds: the mod stays off) |
| Runs on | Switch / emulator (`exefs/subsdk6`), PC ports Hookshot, Longshot, Triforce, ReLink (needs HSML 2.0+) |
| Download | [GameBanana](https://gamebanana.com/mods/740689) |
| License | GPL-2.0 (exlaunch); based on [First Person](https://github.com/Kabosune/oot-remake-modding) 1.2.0 by KaboWabo/Kabosune (MIT) |

## What it does

- **Views:** Immersive (first person or the mod's third-person camera behind Link, switched by button or zoom),
  Original Style (game camera, first person while aiming or by button), Default Game Camera (first person by button)
- **Per action:** camera mode, head follow, re-centering, set per animation group / state / clip, young and adult Link
  apart (`[group]`, `[state]`, `[clip]` sections of the settings file)
- **Aiming:** bow, hookshot, slingshot, boomerang aim at the screen centre; arms, item and shield follow the view
- **Movement:** walk backwards facing the view, walk speeds, sprint (the game's sprint bit), optional no snap-to-target
- **PC:** mouse look through the port's native mouse camera, mouse wheel zoom
- **Menu:** a page in HSML's shared menu (PC) or the Mod Menu compiled in (Switch); every value live, presets

## Controls (shipped preset)

| Action | Default | Settings line (`[buttons]`) |
|---|---|---|
| Menu | R3 twice / Insert (HSML's binding) | (HSML: `hsml\hsml.txt`) |
| This menu (straight to this page) | none | `menu = none hold 0.2 0` |
| Camera mode (first person on / off) | R3 held 0.8 s | `first_person = R3 hold 0.8 0` |
| Camera distance | R3 held + right stick; mouse wheel | `zoom = R3 hold 0.5 0` |
| Sprint | L3 tap / Ctrl | `sprint = L3 tap 0.35 17` |
| Walk (6 %, 70 %, off) | Shift twice | `walk = none double 0.29 16` |

Line format: `name = buttons trigger seconds pc_key`. Buttons: one or two of `A B X Y L3 R3 L R ZL ZR Plus Minus Left
Up Right Down` joined by `+`, or `none`; trigger `tap` / `double` / `hold`; pc_key: Windows virtual-key number, 0 = none.
In the menu: Controls tab, Set records one or two buttons.

## Files

| | Switch / emulator | PC |
|---|---|---|
| Mod | `immersive-camera/exefs/subsdk6` in the game's mod folder (fritchii: `%APPDATA%\fritchii\load\0400486024DEC000\`) | `mods\Immersive Camera\hsml\immersive-camera.dll` |
| Settings | `sdmc:/OoT-Mods/oot_immersive_camera.txt` | `<game>\oot_immersive_camera.txt` |
| Presets | `sdmc:/OoT-Mods/presets/` | `mods\Immersive Camera\presets\` |
| Log | emulator log | `hsfp.log`, `hsml.log` |

First start without a settings file: the preset `Immersive WiP` (`release/presets/`) becomes the settings.

## Head patch (optional)

`tools/hide_head.py` splits Link's head parts (cap, fringe, earrings) out of the game's own model files so the mod can
hide them. Nintendo's files are never shipped: the tool reads the user's game (1.1.1 only) and writes 6 patched files
into the mod's `romfs\`. Needs Python 3.8+ and `zstandard`. `--undo` removes them.

## Layout

| Path | What |
|---|---|
| `src/main.cpp`, `src/*.inc` | game logic for both platforms, one `.inc` per subject (view, camera, head, body, aim, items, settings, menu, ...) |
| `src/platform.hpp` | host access: guest memory, guest calls, log, ticks; on PC through `hookshot/platform_hs.hpp` |
| `src/hooks_switch.inc` | exlaunch hooks at main + offset, version fingerprints |
| `hookshot/` | HSML side: hook map (`hooks_hs.inc`), detours, PC keys, mouse (`hs_rt.cpp`), offline tests |
| `src/menu.inc`, `src/registry.inc` | the menu (Dear ImGui) and the table of every setting |
| `tools/` | head patch, model and animation table generators |
| `tests/settings/` | settings files read and written again, compared with golden output |
| `docs/` | [DEVELOPMENT.md](docs/DEVELOPMENT.md), findings on the game's camera, player and Hookshot |

## Build

```sh
git clone https://github.com/shadowninja108/exlaunch vendor/exlaunch && git -C vendor/exlaunch checkout f9f4b0d
git clone --depth 1 -b v1.91.9 https://github.com/ocornut/imgui vendor/imgui
# HSML next to this repo: ../hsml
sh build.sh                        # Switch (devkitPro devkitA64): out/immersive-camera/exefs/subsdk6
sh hookshot/build.sh               # PC (msys2 ucrt64 g++): out/hookshot/immersive-camera.dll + mod.txt
sh hookshot/build.sh test          # offline: every hooked / called function against the port's exe
sh hookshot/build.sh settings-test # offline: tests/settings round trips
sh hookshot/build.sh menu-preview  # offline: menu tabs as PNGs (PC and Switch painter)
python release/pack.py             # release zips (pc, switch)
```

## Credits

- [First Person](https://github.com/Kabosune/oot-remake-modding) by KaboWabo/Kabosune (MIT), the base
- [exlaunch](https://github.com/shadowninja108/exlaunch) by shadowninja108 (GPL-2.0)
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut (MIT)
- Switch menu screen path from [Fast Travel](https://github.com/afiaka87/oots2-release) by HanSoloBlaster and afiaka87 (MIT)
- hotoni (L3 Sprint Toggle): where the game reads the sprint bit; sonofsilvanus (No Melee Auto-aim): the auto-aim values

Code written with Claude Opus 5.5 and Claude Fable 5.2 (Anthropic); idea, design, tuning and testing by Clausioporosis.
Breakdown on the [GameBanana page](https://gamebanana.com/mods/740689).
