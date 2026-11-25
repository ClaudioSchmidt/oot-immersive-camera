# The menu on Switch / emulator (1.12.117 / 1.12.118, 2026-11-21; shared Mod Menu 2026-11-21)

**Since hsml spec Phase S2 (2026-11-21) the Switch menu is the shared Mod Menu from the HSML repo** (`hsml/nx/`,
design and as-built notes: `hsml/nx/DESIGN.md`). `src/overlay_nx.inc` is gone: its screen path, images, touch and
paint loop live in `hsml/nx/modmenu_nx.inc`, which every Switch mod with a settings page builds in. The sections
below still describe that code; what changed is in "Shared Mod Menu: runs" right here.

## Shared Mod Menu: runs (hsml spec Phase S2, 2026-11-21)

fritchii v6.1, his save, 2560 x 1440 guest picture. Builds: First Person 1.12.122 + shared menu (bss 5.48 MB),
Ragdoll 0.10.1 + shared menu (bss 0.32 MB; file 137 KB -> 587 KB). Logs and pictures: `work/nx-test/s2/`
(`runA` .. `runE` logs, `a*` .. `e*` pictures, `step.sh` = one scripted step).

| Run | Modules | Result | Evidence |
|---|---|---|---|
| A | First Person + Ragdoll, menu version 1 each | First Person hosts (lowest address on the tie). One panel "Mod Menu 1": Menu, Immersive First Person, Ragdoll Button. R3 twice opens at First Person's page, L3 + R3 at Ragdoll's. A change in each mod: both show "unsaved changes". Save on First Person writes only `oot_first_person.txt`, Ragdoll keeps its mark; Save on Ragdoll writes only `oot_ragdoll.txt`. 10 openings in a row: 0 errors, 0 ImGui asserts. 59 to 61 fps | `a1` .. `a10`, `runA-both.log` |
| B | First Person alone (Ragdoll's module file renamed) | hosts, 1 mod in the list, its page. Menu size set to 98 % in run A is read back from `mod_menu.txt` | `b1-fp-alone.png`, `runB` |
| C | Ragdoll alone (First Person's module file renamed) | hosts, the frame runs from its npad hook, its page shows, `mod_menu.txt` read through its own SD mount | `c1-rd-alone.png`, `runC` |
| D | First Person (menu 1) + Ragdoll built with menu version 2 | Ragdoll hosts ("Mod Menu 2"), First Person is the client: its page is drawn in Ragdoll's menu, its shortcut opens and closes it, its centre dot is drawn by Ragdoll's module | `d1`, `d2-dot-zoom.png`, `runD` |
| E | new First Person + released Ragdoll 0.10.1 (no menu) | boots, First Person's menu with 1 mod, Ragdoll runs with its file | `e1`, `runE` |

| Finding | Detail |
|---|---|
| The emulator reads the real controller in the background | while the user played Triforce, his pad opened and closed the menu and moved the camera in fritchii. First Person's test pad (`fp_test.txt`) replaces the real pad for First Person and the game while a script runs (end each script with a long `hold`); Ragdoll reads the pad itself and still sees the real one |
| Test pad's touch | `tx= ty=` reaches the menu only while First Person hosts (its `HSML_NX_TEST_TOUCH`) |
| One mod off without the emulator's Add-Ons list | rename its `exefs\subsdkN` (WMI, `work/nx-test/emuren.ps1`); renamed back after the run |
| Pixel memory | 25,165,824 bytes from the game's heap at the first opening in every run, by whichever module hosts; ImGui's memory from the game's `malloc` (found in main in every run). This froze the game seconds later: replaced 2026-11-21 by the process heap's new end, see Freeze after the first opening |
| Dot | its own 64 KB pool in bss: shows without the 24 MB, also when another module hosts (`HsmlNxHost::Dot`) |

Not run: Graphics-Menu enabled too (needs the emulator's Add-Ons list changed); a 720-row screen (`hsui::ScreenScale`);
real hardware; the pad recording a binding row with the other module hosting; Fast Travel / Mirror Mode.

## Freeze after the first opening (2026-11-21)

fritchii v6.1, 2560 x 1440 guest picture. The user's play test: once the Mod Menu had been opened, the game froze
seconds later. His two frozen runs: guest null-pointer reads in game code 20 s and 10 s after the menu closed (run 2:
`main+0x42dafc`, right after `nvnBufferMap` returned null, game thread 180). The crash dump of 18:55:45 was a separate
host crash in `vulkan-1.dll` at a restart. Logs: `work/nx-test/freeze/` (`pulse.py <log>` = frames per second by menu state).

| Cause | Detail |
|---|---|
| The menu's 24 MB came from the game's heap | the game's `malloc` heap had 24 to 28 MB free in play; `aligned_alloc(65536, 24 MB)` at the first opening left 0 MB, and the game's next allocation got null: null-pointer reads in game code seconds later |
| ImGui's memory from the game's `malloc` too | in R3 ImGui's request of 32768 bytes already got null |

| Run | Build | What | Result |
|---|---|---|---|
| R1 `r1-repro.log` | First Person 1.12.131 + Ragdoll 0.10.1 as committed (hsml b85f47e) | menu open 5 s, closed, walk + toggle first person | frozen 43 s after closing (null reads at 0x0, 0x10, 0x20 ...) |
| R2 `r2-nomenu.log` | same | same activity, menu never opened, 123 s | no freeze; then the menu opened once and the game froze 15 ms later |
| R3 `r3-probe.log` | test build: logs the largest block the game's `malloc` gives | walk, open menu | largest free block 28 -> 25 -> 24 MB before; 0 MB after the menu's `aligned_alloc(65536, 24 MB)`; ImGui's 32768 bytes got null; frozen |
| R4 `r4-probe2.log` | test build: the 24 MB by `svcSetHeapSize` (process heap 6852 -> 6876 MB) | open 12 s, close, toggle 8 times | 150 s, no freeze, 60.8 fps, the game's heap stays at 23 to 24 MB free. Main's nothrow `operator new` gave 0 MB; the process 9809 MB in all, 9678 used |
| F1 `f1-long.log` | the fix | 796 s, menu open 165 s (a real-controller press had opened the menu early: the scripted open / close ran inverted) | no freeze, 59 to 61 fps at every check |
| F2 `f2-long.log` | the fix | 880 s, menu open 760 s and in use (pad moves, tab and mod changes, sliders), 3 play parts | no freeze. Menu open: frames per second min 57, median 60; longest frame per second median 17.6 ms, 95 % 33.9 ms, max 50.2 ms; 45 of 760 s had a frame over 33 ms. "memory: 27262976 bytes at 0x22b2e00000, the process's heap made longer (6852 -> 6878 MB; the process had 9680 of 9809 MB in use)"; ImGui 107216 of 2097152 bytes at the first frame; paints 8 to 15 ms |
| P `p-passthrough.log`, `p2` .. `p9` | the fix | controller pass-through | see below |
| F3 `f3-old.log` | 1.12.120 (own menu, before S2), for the stutter | stopped early by the user | partial: the menu opened at 41 s before the save loaded, about 6 s logged (longest frame per second 60, 17, 20, 18, 38, 18 ms); `pulse.py` counts no seconds (no load mark). Not a comparison |

| Fix (hsml `nx/modmenu_nx.inc`, `ui/menu.cpp`, `ui/menu.hpp`) | Detail |
|---|---|
| Memory | at the first opening the process's heap is made 26 MB longer (`svcSetHeapSize`; its size now found with `svcQueryMemory`); the new end is the menu's: 24 MB pixels + a 2 MB arena with a first-fit allocator for ImGui. Nothing from the game's `malloc` (only if the arena is full, logged). Refused: no menu, logged, settings files work |
| Controller pass-through (user 2026-11-21; replaces "the pads always work the menu on Switch") | the "The controller works the menu" box shows where `Host::pc` or the new `Host::touch`. Off (`pass_input`, kept in `mod_menu.txt`): the game keeps the pads, they are not fed to ImGui, touch works the menu; hint "Touch works the menu; the game keeps the controller" |
| Mods | no source change; both Switch modules rebuilt from that tree and deployed to fritchii on the user's word. The user played them: "it worked so far" |

| Pass-through (run P) | Result |
|---|---|
| Box on Switch | shows; turned off by touch, `mod_menu.txt` saved |
| Off | Link walked and the camera turned with the menu open; Down x3 did not move the menu's focus; "Keep the horizon level" changed by touch while walking; R3 twice closed and opened the menu |
| On again (by touch) | Down moves the focus, the game gets nothing |

Not done / not verified: real Switch 2 hardware (whether the heap can grow there); the game calling
`nn::os::SetMemoryHeapSize` later (would cut the menu's memory off; not seen); Ragdoll's L3 + R3 shortcut with the box
off (the test pad does not reach Ragdoll); the stutter the user reported: with the fix 45 of 760 menu-open seconds had
a frame over 33 ms (paints of 8 to 15 ms run on the game's thread), not compared with the old own-menu build (F3 too
short). No proposal for the stutter yet: open.


How the in-game menu reaches the screen in the Switch build, what was measured in fritchii, and what bit on the way.
Code: `hsml/nx/modmenu_nx.inc` (was `src/overlay_nx.inc`), `src/host_nx.inc`, `src/ui_paint.cpp`, `src/menu.inc`, `src/menu_host.hpp`.

## Parts

| Part | Hookshot | Switch / emulator |
|---|---|---|
| Menu rows | `src/menu.inc` | `src/menu.inc` (the same file) |
| Draws ImGui | Vulkan layer, at present (`hookshot/overlay.cpp`) | CPU painter into an image, copied onto the screen image (`hsml/nx/modmenu_nx.inc`) |
| Where the frame runs | render thread | game thread, view update (`MenuFrame` in `OnView`) |
| Input | pads, mouse, keyboard | pads, touch screen (emulator: a mouse click in its window) |
| Text fields | keyboard | on-screen keyboard (`TextField` in menu.inc) |
| Files | `<game folder>\` | `sdmc:/OoT-Mods/` |
| Rows hidden | none | PC key column, Mouse section, Mouse aim loop, "Game ignores input", ImGui demo (`HOST_PC`) |
| Window | free window on the picture | fills its panel (`HOST_PANEL`) |

## Screen path (Fast Travel's, HanSoloBlaster + afiaka87, MIT)

| Step | Where | Note |
|---|---|---|
| Graphics table load | main+0x129E290 `(device, lookup)`, trampoline hook | our lookup wraps `nvnCommandBufferSetRenderTargets`; the other NVN functions are resolved by name through it |
| Layer draw | main+0x4CD60 `(display, layer, key)`, trampoline hook | layer name at +0xE0; "UI 2D" and "UI_2D_Overlay" mark the drawing thread (thread key = `tpidrro_el0`) |
| Copy | inside the wrapped bind, HUD layers only | `nvnCommandBufferCopyTextureToTexture`, 2D engine, a barrier before and after |
| Images | one memory pool in the module's bss | 2 images of the panel's largest size (8,192,000 bytes each; 3 of 4,980,736 in 1.12.117) + a 64 x 64 dot image; a repaint goes to the other image, copies switch when it is done. The panel is the part of them Menu size asks for |
| Format | the screen image's | fritchii: 2560 x 1440, format 63 (R11G11B10F, linear light: display bytes go through a gamma table); RGBA8 / sRGB taken as they are |

Both sites are checked by their first four words; a `b` on the first word (another mod's hook, e.g. Graphics-Menu or
Fast Travel) is accepted and chained. Not tested with Fast Travel or Mirror Mode installed.

## Sizes and cost (fritchii v6.1, 2560 x 1440 guest picture)

| What | Value |
|---|---|
| Menu scale (1.12.118) | Menu size (75..300 %, default 150) x min(1, screen rows / 1080); here 1.5 at 150 % |
| Panel (1.12.118) | 768 x 667 px per 100 % of scale, at most 60 % x 92 % of the screen and 1536 x 1328 px. Here: 150 % = 1152 x 1000 at (76, 220) (as 1.12.117), 200 % = 1536 x 1324 at (76, 58), 95 % = 728 x 634 at (76, 403) |
| At 200 % | 12 ms per changed frame (6.6 painting, 164 of 1324 rows converted), a tab change 28 ms; 60 fps held |
| ImGui frames | at most 70 / s, in the view update |
| Paint | only when ImGui's draw data changed (hash); idle menu = 0 |
| First paint | 9.5 ms (5.6 painting, 1000 rows converted) |
| While moving the cursor | 6.0 ms (3.75 painting, 88 of 1000 rows converted); 60 fps held |
| PC, same painter | about 1 ms (`sh hookshot/build.sh menu-preview`) |
| Heap (ImGui) | 0.36 MB used of 4 MB (`exl::setting::HeapSize`; 6 MB in 1.12.117) |
| Module bss | 30.2 MB (pool 16.4, one work picture 8.2, heap 4, settings buffer); about 32 MB in 1.12.117 |
| Rows written per paint | a row is converted when its 64-bit hash differs from the paint before (1.12.117: a second work picture, compared) |

## What bit

| Finding | Detail |
|---|---|
| The module's memory has a ceiling | 1.12.118, first build: 47 MB of bss (3 images + 2 work pictures at 1536 x 1328) and the game ended at start: `SetTerminateResult 0x2a2`, then `Userspace PANIC` from sdk+0x1a5564 (lr sdk+0xbc03c), 0.3 s after exl_main, with Graphics-Menu, Sprint-Button and ragdoll loaded too. 30.2 MB boots (32 MB did in 1.12.117). Measured 2026-11-21 (below): the bss of all mod modules together may be 36.9 MB, 40.9 MB ends the game |
| Writes into an image the emulator has shown | cost about 25 us per row (its texture cache guards the pages): a partial repaint costs more per row than the first full one. An emulator cost, not the painter's |
| A failing file call at module start ends the game | `nn::fs::OpenFile` on the missing state file: the sdk calls address 0 from sdk+0x11922c with the result (0x202) in x0. In every Switch build since 1.12.78 (the state file); the emulator had not run one of them. Fix: no call that can fail. `NxThere` looks each part of a path up in its folder's listing before open / create / delete (`host_nx.inc`). Successful calls at start are fine |
| New sdk imports are a risk | a symbol the sdk lacks would stop the module loading. Delete, rename, directory and touch functions are looked up by name at start (`NxSdkSym`, the modules' dynamic symbol tables); all found in this sdk |
| The emulator process | `lichii.exe` starts `fritchii.exe`; kill and window search go by `fritchii` |
| GDB watchdog | `gdbwatch.py` continues the boot halts by itself; a crash loop (pc walking up from 0) is not reported as a crash, the log just grows |
| Test pad timer | the script's start tick must be the poll's own tick (a later one made every step end at once) |
| Touch | `nn::hid::InitializeTouchScreen` + `GetTouchScreenState<1>`: 1280 x 720 units, mapped to the screen image, then into the panel. Verified with real clicks (emulator: `mousePressEvent` reads the real cursor's place) |
| No hover | a touch has a place only while it is down: help texts show for the pad cursor's row |

## One menu for several mod modules: proofs (hsml spec Phase S, 2026-11-21)

Test builds: `NX_PROBE=1 sh build.sh` in oot-first-person and oot-ragdoll (`src/nx_probe.inc` in each; outputs in
`work/nx-probe/`, never in `out/`). fritchii v6.1, his save, enabled mods: First Person (subsdk6), Ragdoll (subsdk7),
Sprint-Button (subsdk8); the game's own subsdk0. Logs and pictures of every run: `work/nx-probe/*.log`, `*.png`.

| # | Point | Result | Evidence |
|---|---|---|---|
| 1 | A module finds what another exports, and starts without it | yes | Ragdoll exports the data symbol `hsml_nx_probe_v1` (`visibility("default")`, exlaunch links with `--export-dynamic`); First Person finds it in the modules' dynamic symbols and calls its `hello()`. Both directions of "absent" boot and play: probe First Person + released Ragdoll ("0 other than this one", its menu works), released First Person + probe Ragdoll |
| 2 | ImGui calls from one module draw into another's context | yes | Ragdoll's own copy of Dear ImGui 1.91.9 (same imconfig, the 8 struct sizes equal) draws its real page `RdMenuPage` into First Person's context with First Person's allocator: `p2-menu.png`, 60 fps, no ImGui assert |
| 3 | Modules boot together; bss | yes, with a ceiling on the sum | table below. With Graphics-Menu (subsdk9) enabled too: boots, menu draws |
| 4 | A free subsdk slot | 3, 4, 5 | a third module in subsdk3 loads, exports, is found (3 exporters). Used here: 0 the game itself, 1 Hero Mode, 2 Mouse Grab, 6, 7, 8 Sprint-Button, 9 Graphics-Menu |
| 5 | The pixel memory at run time | yes, from the game's heap | `aligned_alloc(65536, 24 MB)` found by name in main, called at the menu's first opening: pool, images and work picture live in it, menu drawn, 60 fps. First Person's bss: 28.84 -> 5.28 MB. `nn::os::AllocateMemoryBlock` refuses (result 0x1003: the game has taken the whole memory heap) (replaced 2026-11-21, see Freeze after the first opening) |

bss of the module files (NSO header) and what booted:

| First Person | Ragdoll | Sum (+ Sprint 0.03) | Result |
|---|---|---|---|
| 28.84 | 0.05 | 28.9 | boots (today's builds) |
| 32.84 | 0.05 | 32.9 | boots |
| 36.84 | 0.05 | 36.9 | boots |
| 40.84 | 0.05 | 40.9 | ends at start: `SetTerminateResult 0x2a2`, Userspace PANIC |
| 44.84 | 0.05 | 44.9 | ends at start |
| 28.84 | 16.05 | 44.9 | ends at start: the ceiling counts all modules together |
| 5.28 (pixels at run time) | 16.05 | 21.4 | boots |

What bit:

| Finding | Detail |
|---|---|
| Two mods with the pixel memory in bss can't boot together | 2 x 24.6 MB passes the ceiling. Every mod carrying the menu needs the run-time memory (point 5) |
| The process's memory | 9809 MB in all; 7006 MB used at exl_main, 9680 MB once the game runs (128 MB free): the game sizes its heap from what is left. The run-time 24 MB comes out of that heap; whether it is there in every scene, and on real hardware, is not known (replaced 2026-11-21, see Freeze after the first opening) |
| exlaunch's "self" is the first exlaunch module | with a module in subsdk3, First Person's `exl::util::modules::GetSelfStart()` named subsdk3. A module must find itself by one of its own addresses, never by GetSelfStart, when it compares modules |
| Order at start | all modules are mapped before the first exl_main: First Person sees Ragdoll's export in its exl_main, though Ragdoll's exl_main runs later (the exported pointer is set by relocation, not by code) |
| fritchii starts a new mod folder disabled | `Mods: new mod zz-slot-probe ... starts disabled; enable it in the game's Add-Ons`. A separate menu module would be a second folder the player has to enable |
| An unused array is not bss | the first padding builds had no extra bss (the compiler dropped the array): check the NSO header (offset 0x3c), not the source |
| ImGui in Ragdoll's Switch module | file 137 KB -> 421 KB; needs `-Wno-error=array-bounds -Wno-error=format-truncation` |

## Npad read loop (main+0x34693d0, live disassembly 2026-11-21)

- One loop over the controllers; slot in w22 (8 = handheld, id 0x20), object = base + slot * 0xec0.
- `GetNpadStyleSet` picks one of the five `GetNpadStates(object, 16, id)` calls; all five join at main+0x3469564.
- Hooks there: Sprint-Button 0x3469568, ragdoll 0x346957c, ours 0x3469580 (`cmp w8, w9`). The 16 states are at the
  object's start (0x28 each: sample, buttons, sticks, attributes); what we write there is what the game uses.
- Verified: with the menu open the game gets nothing (Plus does not pause); the test pad's buttons reach the game.

## Not done / not verified

- Real Switch 2 hardware: nothing here ran on it (memory, page size, pool flags, NVN object sizes).
- Fast Travel / Mirror Mode at the same time (same two hook sites).
- A screen format other than 63 (the RGBA8 paths are Fast Travel's, not seen here).
- Menu size (1.12.118): a 720-row screen (handheld) in game; a finger dragging the slider; sizes above 200 % at 1440
  rows keep the 1536 x 1324 panel (the images' size), the text grows inside it.
- The font is the built-in 13 px one, scaled: soft at sizes other than 100 / 200 / 300 %. A font built at the menu's
  size would fix it on both platforms (not done).
- Sprint on Switch: `main+0x4ae798 is 15993620, expected f940014a` in this session's log (another mod's hook sits
  there: Sprint-Button is installed). Unchanged by this work.

## Size check 1.12.162 (phase 15d, 2026-11-24)

subsdk6 1 067 852 bytes (1.12.159 build: 1 021 000), module bss 7.10 MB (NSO header 0x3c; 1.12.153: 7.3 MB). Phase 15
adds the 4 slots (a few KB) and the clip age table (rodata, +45 KB in the file); the bss stays far below the 36.9 MB
that all modules together may have.
