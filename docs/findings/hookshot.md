# Hookshot port: feasibility (2026-11-16)

Hookshot v2.3.1 (`D:\Gaming\EmulationLibrary\Switch 2\Ocarina of Time Remake\windows\ports\Hookshot`) is an ahead-of-time recompiler of the same game
build (main build id `e0f3ccfa...`; our 6 original instruction words match). It loads only `mods\<name>\romfs`
("exefs patches are left out (the code is compiled ahead of time)"), so subsdk6 never runs. A port is a Windows
x64 DLL that hooks the recompiled functions.

## Facts

| Item | Value |
|---|---|
| Guest layout | rtld at `0x80000000`, **main at `0x80020000`** (main+off = `0x80020000+off`; image.bin has main text at 0x20000) |
| Function symbols | COFF symbol table of `bin\hookshot.exe`, 295,270 symbols `f_<guest addr>` = x64 entry of that guest function |
| Calling convention | `void f_X(Ctx* rcx)`: xN at `ctx+N*8`, x29 `+0xe8`, lr `+0xf0`, sp `+0xf8`, NZCV bytes `+0x108..0x10b`; caller writes lr into `+0xf0` before `call` |
| Guest memory | host = guest + `0x100000000000` (fixed, `movabs rdi, 0x100000000000`) |
| DLL load | HSML: `bin\dbghelp.dll` proxy (imported by hookshot.exe), project `../hsml`. Before HSML: an `.asi` through OptiScaler's `bin\OptiScaler\plugins\` |

## Our hook sites

| Hook | Guest | Recompiled | Port |
|---|---|---|---|
| CalcHook / PostCalcHook | main+0x2c21bbc / +0x2c21bc4 (`bl 0x2af7f0`) | `f_802cf7f0` is a real x64 call from `f_82c415e0` (rva 0x1a338d) | detour `f_802cf7f0`, act only when `ctx->lr == 0x82c41bc4`: pre = Calc, post = PostCalc |
| ActorHook | main+0x2c21720 (Link update +0x140) | inside `f_82c415e0`; x0 = actor at entry | detour `f_82c415e0` entry (x0 = x19 there) |
| PlayerCamHook | main+0x624c84 (2nd instruction) | `f_80644c80` | detour entry, x0 = camera |
| shape flag patch | main+0x4f8e00 | `f_80518e00` | detour entry |
| ViewHook | main+0x4c5068, mid `f_804e48c0` right after the view matrix stores | x64 function is 100 KB, blocks reordered; no clean x64 spot | **open**: options below |
| called functions | ROTATE `f_83af0d50`, MODELCOMP_GET `f_809f7160`, NPAD `f_83c62800` | exist | call with a ctx we fill (x0..x7, own guest stack) |

ViewHook options (to test in game):
1. Detour `f_804e48c0` exit, overwrite matrix and target then; near / fovy written at entry (they are read later
   in the same function). Risk: matrices derived inside the function after 0x4c5068 stay stale.
2. Find a call after 0x804e5068 inside `f_804e48c0` that gets the view (lr filter), write the matrix there.
3. Feed our eye / target into the camera's inputs (PlayerCamHook) so the game builds our matrix itself.

## Cost / risk
- Hook layer: new (x64 detour lib, e.g. MinHook; symbol lookup from the exe's COFF table at start-up, so Hookshot
  updates keep working as long as the function stays non-inlined).
- Game logic in main.cpp: ports mostly unchanged; `Rd/Wr` add the 0x100000000000 base; calls into game code need a
  small ctx/stack helper.
- Each Hookshot rebuild can inline a function we hook (check at start: all `f_` names found, else refuse).
- Hookshot's own threads / host-side reads of guest regs held in host registers: entry/exit detours are safe; a
  mid-function patch is not.

## PoC (2026-11-16, history: poc.cpp and the .asi build are gone)
An `.asi` in `<Hookshot>\bin\OptiScaler\plugins\`. Log: `<Hookshot>\hsfp.log`.
Offline check (`-DPOC_TEST`, exe mapped as image): 4 of 4 symbols, RVAs as above, prologues `push r15; push r14;
push r13` (6 bytes stolen, 5-byte jmp to a relay near the exe). Hooks: calc (lr filter), Link update entry,
player camera entry, view exit. F8 = eye on Link's position + 1.4 up (matrix written at view exit), F9 = near 0.05
written at view entry. In game: not run yet.

## Port (2026-11-16)
PoC results (in game): hooks, Link, gameplay view, F8 view matrix at view exit, F10 fov via mgr+0x13c at entry,
F9 near only via the projection object after the update (the game rewrites mgr+0x134 inside; proj+0x98, dirty +8),
guest calls (GetNpadStates x3, R3 read) all work. Port: one `src/main.cpp` for both; `src/platform.hpp` (Switch:
exlaunch as before, `src/hooks_switch.inc`) / `hookshot/platform_hs.hpp` + `hooks_hs.inc` + `hs_rt.cpp` (symbol map of
all 295,270 f_ functions, detours, guest calls with x0..x31 / flags / v0..v7 saved and a scratch area below the guest
sp, log, tune file). Build `sh hookshot/build.sh` (`test`: offline symbol / prologue check). Tuning:
`tools/tune.py --hookshot name=value` -> `<Hookshot>\hsfp_tune.bin`, re-read within 0.5 s.
Known: the camera actor pose and listener (set after the view matrix inside the update) stay the game camera's.

## HSML loader (2026-11-16)
Hookshot has no plugin loader (README: only RomFS mods; PR #2900 merged ExeFS patches at build time; issue #2892
proposes "trusted native modules" later, no maintainer answer). hookshot.exe imports dbghelp.dll (only
MiniDumpWriteDump, not a KnownDLL), so `bin\dbghelp.dll` loads at start. HSML is its own project since 2026-11-16
(`../hsml`: loader, sdk, hsml.h, hsport.py; see its README). The first-person mod refuses to run when the old .asi
is loaded too. Offline check: `sh hookshot/build.sh test`.
