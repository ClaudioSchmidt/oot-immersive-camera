# Hookshot source: camera facts for our build (scouted 2026-11-15)

Source: https://git.notrexed.dev/Hookshot/Hookshot (GPL-3.0; facts only, no code copied). Static recompiler of build
E0F3CCFA; its addresses are main + offset with main at 0x80020000 (f_80644c80 = main+0x624c80). Not a mod path:
no code mods, an exlaunch subsdk is not loaded (docs/mods.md).

Confirms ours: camera manager slot main+0x4c86bc0 (count +0x20, cameras +0x28, camera 0's view at camera+0x78);
view-matrix write main+0x4c5068 (in f_804e48c0; view: matrix +0x08, eye +0x60, target +0x78, vtable main+0x4bf8a88);
Link's movement function main+0x2c215e0 (our hooks 0x2c21720 / bbc / bc4 inside it); actor pos +0x31c, components +0x270,
movement component +0x320, player = movement - 0x1d50.

New, for phases 3, 5, 6:
- Player camera update: main+0x624c80 (host/mouse_native.c hooks its head, camera in x0). Camera fields: pitch limits
  +0x178 ({-85, 89}), pitch +0x18c (deg), yaw +0x1a4, state +0x204 (3 follows Link, 4 player-turned; other states:
  lock-on, slingshot first-person aim, shops, climbing, swimming, cutscenes).
- Their yaw follow block (state 3) is skipped in f_80642c80 (main+0x622c80): 0x8064720c..0x806475e4 -> L_80645ad8.
  Turn-speed functions f_80643f10, f_80643b60, f_82ea21f0, f_82ea2220.
- Item first-person aim (slingshot, traced at Hyrule Castle): another camera draws, the player camera keeps updating
  with state 0. OoT aims with the six-axis sensor (GetSixAxisSensorStates, host/nn_hid.c).
- FOV load in the camera update main+0x4c52f8 (nx2/oot_fov.py); ultrawide near 0x4c5334.
- Player forward speed in f_809552f0 (ledge climb ~55 m/s), f_80559df0, f_80964bf0.

Meaning for us: the game's camera state (yaw +0x1a4, pitch +0x18c) is what our overwritten view matrix never moves,
which explains the ranged-aim report (shots and the switch back use the old game camera). Writing our look / pitch
into the player camera at its update (main+0x624c80) instead of only the matrix is the likely fix for phase 5 / 6.

## Z-target / interaction focus (1.10.15-18, 2026-11-15)

- The game camera's target (view+0x78, f64x3) sits on Link (< 1 m from our eye) in `LockOn*`, `Evt*` and item get:
  not usable as the enemy / NPC position.
- No pointer to the Z-target or talk partner in Link's actor or player struct (0x0-0x2000, fields that point to an
  actor with the actor vtable); only one object at position 0 in every state. The target lives elsewhere (camera
  object or a targeting component, not searched).
- The game camera keeps running under ours (we only replace its matrix): in Z-target it frames the target and its
  pitch follows a jumping enemy. A9 uses that pitch (`-mat[9]` before our write) + `focusPitch`, and his facing as
  yaw (the game turns him to the target / the one he talks to). Works for Z-target, NPCs, signs (user, 1.10.18).

## Ranged aim (A7, 1.10.19-21, 2026-11-15)

- Bow / hookshot aim runs through `LockOnTurn` / `LockOnMove` / `LockOnWait` between `BowReLoad` / `BowCharge` /
  `BowShoot` / `HoldItem` / `Hookshot*`; `LockOnWait` lasts ~200 updates after a shot. 1.10.20: with a ranged item out
  those are neither held nor focus (`s.ranged`).
- Camera 0 (`[[mgr+0x28]]`) reads 0 at +0x170..0x1b0 in every state: not the object Hookshot's +0x18c / +0x1a4 / +0x204
  describe.
- Aiming, the right stick turns him (LockOnTurn; facing = our yaw within 3 deg) and moves the game camera's pitch at
  ~0.14 of ours (ours 8 -> 63 deg, game view -1.4 -> 6.4 deg); the game view's yaw stays 60-90 deg off his facing.
- Scan of his actor (0x0-0x2000) and player struct (0x0-0x3000), floats: only his facing moves with the view (rotation
  +0x328..0x348, +0x60c..0x62c, player +0x2f6c); no float follows our pitch. The aim pitch is elsewhere (camera
  objects: 1.10.21 scan) or not a float.
- 1.10.21 run: aiming, the game camera's pitch follows the right stick at ~0.2-0.3 of ours, clamped about -25..+16 deg
  (ours -80..+80); its yaw stays where the third-person camera was (here ~190 deg off his facing, since we turn him to
  our view). R3 off mid-aim: the game turned him to the camera's yaw (face 87 -> -105 = camera yaw) = "facing the
  opposite way". So the game aims along its camera, which we never move. Nothing changed in [[OFF_CAMMGR]] (0x0-0x1000)
  or camera 0 (0x0-0x1000) while the game view moved; 1.10.22 scans the view hook's x19 object instead.

## The player camera object (2026-11-15, session 5, tools/viewwatch.py)

- Write-watch chain from the drawn view back to the state: view+0x60 eye <- `main+0x4c4e58` from CAM+0xe8 (f64; CAM = x19
  at our view hook) <- setter `main+0x4c41e4` from CAM+0x70 <- `main+0x71ad90` from S+0xaa8 (f32 eye, S+0xab4 target;
  S = CAM+0x698) <- memcpy in `main+0x7221d0` from a block built from S+0xa08. S also holds geo outputs: distance +0xadc,
  pitch +0xae0, yaw +0xae4 (deg, eye around target). All of these are outputs: poking the yaw or rotating all 12 eye
  copies in S only shakes the camera for one update.
- Memory scan for the yaw value (deg / rad / s16, +-2 MB around CAM, 6 camera turns): one stored field,
  CAM+0x7cfc. It is Hookshot's player camera: P = CAM+0x7b58 (x19 at its writer `main+0x629c94`, called via
  `main+0x625ad8` inside the player camera update `main+0x624c80`). P+0x178 pitch limits {-85, 89}, P+0x18c pitch (deg,
  = geo pitch), P+0x1a4 yaw (deg, = geo yaw), P+0x1c4 distance (= geo distance).
- Poking P+0x1a4 +90 in third person turns the camera 90 deg and it stays: this is the field to write for "game camera
  on our view" (aim-start swing, ZL while aiming).
- Not checked: whether P is always CAM+0x7b58 (take it from x0 at main+0x624c80 instead), state P+0x204.

## Kabosune's camera docs (oot-remake-modding, read 2026-11-19)

https://github.com/Kabosune/oot-remake-modding `docs/camera.md`, `docs/structures.md` (facts only):
- The gameplay camera is an actor, `PlayerCamera` (`Pack/Actor/PlayerCamera.pack.zs`), behaviour = AINB graph
  `AI/PlayerCamera.root.ainb`, numbers = `.bgyml` files: `Component/PlayerCameraParam/` (variations, Fovy),
  `GameParameter/PlayerCameraParamChase/` (Normal, Normal_Indoor, Normal_Swim, Crawl, ...), `...LockOn/`,
  `...Aiming/` (Bow, Hookshot, Boomerang, FishingRod), `...EventTalkOverShoulder/`, `...Horse/`, `...Tail/`.
- Numbers: follow Radius 4 (adult) / 3.5 (child); Fovy 50 (aiming 40); look-at TargetHeight 1.68 / 1.17 m (from
  Link's `Component/PlayerCameraTargetParam`, not the camera's).
- In memory only the view (f_804e48c0), the camera manager, FOV at camera +0x13C / aspect +0x140. No player camera
  fields, aim camera or collision.
- Leads (2026-11-20): the L3 re-center / ZL lock-on reactions (fog change, open.md) as nodes in the PlayerCamera AINB
  graph; collision settings in the Chase / Aiming parameter files.

## Aim camera yaw / pitch (GDB, fritchii, 2026-11-19, first person off, bow drawn)

Tools: `work/tools/aimscan.py` (now / scan / auto rescan / poke with view sampling), `tools/viewwatch.py`. Addresses
below are one game run (CAM 0x2147a03a20, main 0x80a4e000); offsets are what carries over.

- Aiming draws through the same camera object as third person (x19 at the view writer `main+0x4c4e58`); camera 0's
  view pointer switches to that object's view (CAM+0x61a0). P (CAM+0x7b58) stays frozen while aiming (state 4, yaw /
  pitch not following): writing P+0x1a4 / +0x18c can't aim.
- Aim block AIM = CAM+0xa1f8, updated in `main+0x27a0xxx` under the PlayerCamera graph call `main+0x71870c` (same call
  site as the player camera update):
  - **Pitch: AIM+0x194 (CAM+0xa38c), f32 deg, view pitch = -value.** Poke +30 -> view pitch 26.32 -> -3.68 and it
    stays. Writable store. AIM+0x18c (CAM+0xa384) is its clamped copy (rebuilt each frame; limits AIM+0x224 / +0x228 =
    -85 / 70, written at `main+0x279fd44`).
  - Yaw: AIM+0x220 (CAM+0xa418), f32 deg, written at `main+0x27a08ec` from `atan2(M[2], M[10])` of the camera's
    copy of its owner's transform (CAM+0xc58, copied by `main+0x2bc670` from `[CAM+0x698+0xfe0]+0x20`). Output only.
- The chain ends at Link: `[CAM+0x698+0xfe0]` = a component A of Link's actor (`[A+0x18]` = actor, vtable
  main+0x4b25e18, pos +0x31c, rotation +0x328). A's matrix is rebuilt from the actor by `main+0x2b897c0` (called at
  `main+0x2e827c0`, under Link's code `main+0x2c21148`) whenever it differs. **Aim yaw = Link's facing,
  atan2(actor+0x330, +0x348), exactly (111.66 = 111.66).**
- Poking Link's rotation matrix (+0x328) +30 reverts within 0.1 s too: the facing is rebuilt from his heading state
  (facing writer `main+0x1377ec`, steering.md). So the yaw input while aiming is "turn Link", which our mod already
  does through the rotate request `main+0x3ad0d50`. Not tested: that request during LockOn* / Bow* states.
- Geo outputs CAM+0x1174 / +0x1178 / +0x117c (distance / pitch / yaw, S = CAM+0x698) also follow the aim: outputs.
- AIM+0x190 (CAM+0xa388) = aim yaw + 180 deg (between the two pitch fields): poked +30, rebuilt every frame, gone
  within 0.1 s, view unmoved: output (added 2026-11-19 from that session's chat; the yaw scan around CAM kept 3
  candidates: CAM+0x117c, AIM+0x190, AIM+0x220, all outputs).
- Aim parameters (`PlayerCamera.pack`, read 2026-11-19, docs/findings/core-audit-2.md): Bow / Hookshot / Boomerang
  LngStickScale 0.7, LatStickScale 1, Gyro 2, LngGyroScale 1.5, LatMin / LatMax -85 / 70 (= AIM+0x224 / +0x228); no
  yaw speed cap in them. Triforce's Camera speed scales only `PlayerCameraParam` StickSensitivity (1.2 / 1.6 / 2 / 2.4
  / 3, the game's 5 sensitivity steps).

Meaning for the mouse-aim fix (open.md): pitch = add the mouse's vertical turn into AIM+0x194 (clamp to AIM+0x224 /
+0x228); yaw = turn Link by the mouse's horizontal turn via the rotate request. AIM base from code: CAM (x19 at the
view hook) + 0xa1f8; check that it holds across area loads and for hookshot / slingshot / boomerang.

### Link's heading hunt (GDB, fritchii, 2026-11-19 04:15-05:30, adult, bow drawn, first person off)

Tools: `work/tools/hscan.py` (find Link / differential scan / poke), `heading.py`, `_ww.py` (multi write-watch with
chains), `_m2.py` (sample blocks during a turn). His facing is the orientation of his physics body, and the game turns him
through physics velocity toward a target heading whose store is not found (see the bullets below). The chain:

| Step | Where | Writer | Role |
|---|---|---|---|
| actor +0x328..0x348 | actor | `main+0x1377ec` (from Link's update `main+0x2c21740`), only when it differs | copy of W+0x80 |
| W+0x80 3x4 pose, row-major (W+0xb0 = previous step) | W = Link's physics wrapper, [B+0x190], B = [[[actor+0x270]+0x50]+0x20] | `main+0x2a804` (physics step: prev <- cur, then vcall world vt+0x180 -> engine transform) | copy of E |
| E body transform (4x4, column-major) | physics engine heap (~370 MB from the player object) | `main+0x17b9f9c`, only while the body is awake | built from the motion |
| motion +0x20 quaternion (x, y, z, w), y = -sin(psi/2); +0x30 position (3 x f64); +0x48 angular velocity (y at +0x4c, rad/s; +0x64 previous) | engine motion (0x80 bytes) | `main+0x180ea30` / `main+0x180e8f4` (integrator, from the solver's velocities) | the real orientation state |
| W+0xf0, +0x1f4..+0x208 | W | `main+0x2a8dc` (copy back) and `main+0x21c820` (Link's update `main+0x2c1eef8`: (W+0x80 vs W+0xb0) / dt) | measured velocities, outputs |

- While he stands still the body sleeps: E and the motion are not written, so pokes there do nothing until he moves.
- Everything else that tracks his facing is an output, rewritten within 0.05 s when poked: player+0x2f6c (rad, writer
  `main+0xc03678`), player+0x3804 (rad, `main+0x60a5e8`), a degree copy at player-0x832688, the forward vectors at
  player+0xf9f0 / +0xfdb8 / +0xfe98 / +0x107a0 / +0x10178, and 4 quaternions near the player object. Scan: +-64 MB
  around the player object and around E, forms deg / rad / s16 / sin / cos / quaternion, 2 turns + still.
- The game's stick turn while aiming does not call the rotate request (`main+0x3ad0d50` / `0x4c6630` / `0x4c6870`
  never fire for Link's body during a turn). Its input to the solver is not found: no game code writes the motion's
  orientation or angular velocity (only the integrator), and nothing writes W+0x80 except the physics copy.
- Not safe: writing W+0x80 / +0xb0 directly (+30 deg) made him fall through the floor; the next step derives a
  velocity from the jump.
- **A target heading does exist** (05:50 test, first person off, mod idle): the rotate request's pending mode
  (bool false: B+0x1d0 = 3x4 pose, B+0x228 |= 3, [B+0x1c8]+0x1f2 |= 0x80) turned him 55.9 -> 70.5 deg, then the
  game spun the body back (angular velocity -6.6 rad/s) to exactly 55.91 within 0.3 s. Same in first person: after a
  ~90 deg turn the view returns to the old direction (user). The target is not any value tracking his facing within
  +-64 MB of the player object or the physics heap (forms deg / rad / s16 / sin / cos / quaternion).
- 1.12.24 measured (first person on, right stick, GDB 30 Hz): body angular velocity up to 9.7 rad/s while our look
  turns (the game's own aim turn: 0.41 rad/s), and after the look stops it doesn't settle: facing jitters 2-5 deg
  with -2.4..+5.7 rad/s. The game steering back to its target vs SetFacing every update = the swing.

**Status: UNSOLVED (2026-11-19, paused by the user).** The game keeps a target heading and steers his physics body
back to it (angular velocity, not a teleport); `SetFacing` every update fights it (the 1.12.24 swing). The target's
location is not found. Mouse aim 1.12.22-24 reverted to 1.12.21 (the older, slower aim); the code is kept in
`work/mouse-aim-1.12.22-24.patch` (git apply).

Next steps when resumed:
1. Paused wide scan: push him off with the pending mode (`work/tools/_tgt2.py DEG WAIT SPAN_MB`, first person off),
   pause at ~0.08 s, scan for values still at the OLD heading; +-256 MB around the player object was started and
   stopped. Then filter with stick turns (`hscan.py rescan`, HQUAT=1). Also try forms not scanned yet (f64, an angle
   relative to the camera P+0x1a4 / AIM+0x220, a target as a 3x3 / 3x4 matrix).
2. Or by code: during the pull-back (angular velocity -6.6 rad/s), break in the physics step
   (`main+0x2b694 -> 0x19997ac -> 0x180f958`) on Link's motion and follow where the solver's velocity input comes from.
3. Then: write the target (or turn it by the mouse delta) instead of `SetFacing`, so the game's own steering turns him.

Tools (work/, ignored): `hscan.py` (find Link, scan, rescan, poke), `_pend.py` (pending-mode turn + sampling),
`_tgt.py` / `_tgt2.py` (old-heading checks), `_f.py` (facing + angular velocity at 30 Hz), `_ww.py` (write watches),
`_m2.py` (block sampling), `_q.py` (quaternion poke). Addresses differ per game start: run `hscan.py find` first.

## Mouse aim attempts (2026-11-19, 1.12.22-1.12.30, all reverted in 1.12.31)

| Build | How | Result (user / log) |
|---|---|---|
| 1.12.22-24 | mouse -> our look; pitch into AIM+0x194; `SetFacing(look)` (rotate request, bool true) in Link's update, from 1.12.24 every update | pitch fine; yaw swings 2-5 deg, body up to 9.7 rad/s: our request vs the game's pull back to its heading |
| 1.12.25 Facing mode Off | no facing request | no jitter, responsive view, but the arrow flies where his body faces (off by the mouse's turn) |
| 1.12.25 Input updates | request only on updates with mouse input | swings while the mouse moves, calm when still; arrow still off |
| 1.12.27-29 | mouse -> a virtual controller handed out by a hook on Triforce's `hos_sdl_motion_history` (+ `hos_mouse_take` hooked so the stick gets nothing) | the controller turned up to 205 deg, the game's aim did not move (facing constant). Not checked: whether a real gyro aims at all with the mod (test never run) |
| 1.12.30 | `hos_mouse_take` hooked; counts per view x gain = right stick X in the npad read; pitch into AIM+0x194; view = his facing | turns, but the game's stick turn is ~45-60 deg/s near full and has 0.3-0.5 s momentum (keeps turning after the stick is 0, reacts late to a reversal); the map's view cone flicked while aiming |

- Triforce's own mouse-to-stick (`host/nn_hid.c` mouse_stick): counts x mouse sensitivity x 0.03, decaying back to 0,
  divided by Camera speed; Camera speed scales the game's camera rates in `PlayerCamera.pack` (`host/prompts.c`).
  User test: Camera speed 300 % also makes the aim turn faster.
- `hos_mouse_take`, `hos_mouse_give_back`, `hos_sdl_motion_history`, `hos_camera_speed` are in Triforce.exe's symbols
  (HSML `HostSym` / `HookHost` work on them).

## Third person wall stop (menu v2 step 8, 2026-11-20, guess, not run)

- Old logs (fogcam, 1.12.4x-1.12.6x): the geo distance (CAM+0x698+0xadc) mostly equals the asked one (P+0x1c4); it drops
  to 0.01-0.5 when the camera dips under him (pitch below level: the ground) and after a camera state change it ramps
  back up from ~1 m over ~0.3 s by itself. Read as: the game places its camera collision-corrected there.
- Use (TpWall, main.cpp): in third person camSync asks for our distance; our offset keeps geo / asked (state 3 / 4 for
  0.4 s, yaw within 30 deg, above 0.9 = 1). No line / sphere check of the game found; Havok / bgcheck not searched.
