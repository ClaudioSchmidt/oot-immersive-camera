# What Link steers the left stick by (GDB, fritchii, 2026-11-19, 1.12.17)

Switch build in fritchii, GDB stub port 6543, read watches (`tools/viewwatch.py read`, `Z3`). Walking with first
person on, stick held, turning with the mouse.

## Facts

- Link's own update: the actor update function holding our ActorHook (main+0x2c21720) runs his behaviour graph at
  call site main+0x2c21e18. main+0x2c21318 is another actor's graph (not his): filter chains on 0x2c21e18.
- His graph contains the npad read (node main+0x5767d8 -> npad loop main+0x3469580, our NpadHook) and the player
  camera update (main+0x624c80, called via main+0x71870c).
- No game logic reads the drawn view (camera 0's view: matrix +0x08..+0x38, eye +0x60, target +0x78). All readers:
  render / culling / audio systems (main+0x60c7c, 0x61268, 0x61358 roots) and two behaviour-graph helpers under
  another actor's graph (main+0x179a18, main+0x6048e0: camera world position = -R^T t into a graph port).
- The only camera value read in his graph: the player camera P (CAM+0x7b58), yaw P+0x1a4, read by the camera
  update itself at main+0x625af4 and main+0x629c68. P+0x1a4 = our look + 180 deg (eye around him), as camSync
  writes it.
- His facing (actor +0x328..0x348) is written by the game: main+0x1377ec / 0x1377f4 (generic transform update,
  called from main+0x2c21740 right after our ActorHook).
- Tool notes: fritchii's stub honours read watches only 8-byte aligned (an unaligned address never traps); up to 6
  watches at once worked.

## The step-up fast turn (open.md, 2026-11-19)

- Cause: the 1.12.16 hfGap hold (climb-group head follow kept on for hfGap s after the climb ends). In Move_Run
  his head turns into the curve with the run animation; with the follow glued, that turn became our look, the look
  went into P (camSync after the hold, the exit's "keep head's view") and so into his steering: a loop. The turn
  lasted exactly hfGap (user: longer hfGap = longer turn, 0 = gone).
- camSync writing `s.look` instead of the shown view (1.12.18) alone did not change it: the look itself turned.
- Fix 1.12.18: hfGap default 0. camSync writes our look (`s.look`), not the view shown.
- Open: does the climb flicker that hfGap fixed come back (chained step-ups)?

## Tools (work/tools, not in git)

`a64dis.py` (capstone on Hookshot's `.hookshot_exefs/main`), `bpwatch.py` (break, then read-watch an address from a
register), `bpmulti.py`, `stickwatch.py` (npad state readers), `bbdump.py` (Link's blackboard scan for the look).
Our state struct `s` is at subsdk6+0x13ebf0 in the 1.12.17 build (link +0x728, look +0x14, bbLink +0x760, mgr
+0xb48, pcam +0xb50; offsets from `aarch64-none-elf-gdb ptype/o` on the build's exl.elf, they move with the code).
