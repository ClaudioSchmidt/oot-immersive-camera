# Core audit 2 (2026-11-19, build 1.12.56)

Read: `src/main.cpp` (OnActor, RootTurn, HeadTurn, OnPostCalc, Special, NormalLayer, ExitStart, Eye, OnPlayerCam,
OurView, OnView), `hookshot/hooks_hs.inc` (menu), findings `0-pipeline.md`, `steering.md`, `hookshot-camera.md`,
`docs/open.md`, the spec. No game run. Purpose: what of the mod is the design, what is a workaround, and what a
ground-up core looks like with what we know now.

## 1. Why first person uses its own camera, not the game's

The mod never switches cameras. The game's camera (the `PlayerCamera` actor, AINB graph, states chase / lock-on /
aim / talk / shop / climb / swim / cutscene) keeps running as a third-person camera behind Link. The mod waits until
that camera has written its view matrix (ViewHook `main+0x4c5068`) and overwrites it: rotation from our own look
(`s.look`, `s.pitch`), translation from Link's head (`Eye()`). What you see is ours; everything the game computes
still uses its hidden camera.

Why it was built that way:

| Reason | Still true? |
|---|---|
| Started as a port of First Person 1.2.0 (KaboWabo), which overwrote the matrix | history only |
| The game camera's writable fields were unknown (P yaw / pitch found 1.10.28, aim pitch AIM+0x194 found 1.12.x) | no: both known now |
| The eye must ride the animated head; the game camera can't | yes: the translation stays ours |
| The game camera lags, collides, auto-follows, resets on ZL / L3 | yes for its *motion*; its *angles* can be ours |

What the split costs: two sources of truth. Game logic reads the hidden camera, the player sees ours, and every
state needs its own hand-made sync rule in one direction or the other.

| Game consumer | Reads | Bug / workaround it caused |
|---|---|---|
| Steering (left stick) | P+0x1a4 yaw | camSync; step-up fast turn (look -> P -> steering loop, 1.12.16-18) |
| Aim pitch | AIM+0x194 | aim entry dip, aimIn ease, aimKeepPitch 0.3 s window (1.12.43-52) |
| Aim yaw | Link's facing (physics heading target, store unknown) | mouse aim unsolved (1.12.22-31) |
| Z-target framing pitch | game camera matrix | 5 builds of pitch catch-up / lock / "against" / "crossed" (1.12.44-50) |
| Fog / environment | game camera state, distance, pitch | L3 / ZL fog change; camDist 0.5, camPitchMin (1.12.46-49) |
| Map view cone | game camera | flicked in the mouse-aim tests |
| Shop / dialog cameras | other camera objects, other yaw convention | shop view flips 180 deg (open) |
| Lock-on target framing | game camera | ZL without target treated as Z-target |
| Render, culling, audio | the drawn view (ours) | fine |

**Answer in one line:** it is a separate camera because the mod only repaints the picture; the clean fix is not to
drop our view but to make it the *only* source of truth and write it into the game camera every update (both
angles, in every state where the player owns them), keeping the game camera parked at the eye.

## 2. What runs today, per frame

| # | Hook | Does |
|---|---|---|
| 1 | Npad (Switch) / forwarders (Hookshot) | left stick scaled: back speed, walk button, roll grace |
| 2 | ActorHook (Link update, before his facing logic) | stick read; state classification from AS name + slot clips (~20 flags); facing writes: zlFace, getupFace, settle, standing body turn (snapTurn off) |
| 3 | PlayerCamHook (head of the game camera update) | camSync: yaw + pitch + distance in free states; pitch + distance only in ZL / held / head follow; nothing in aim / focus |
| 4 | CalcHook (before skeleton calc) | RootTurn (drawn body), HeadTurn (spine / neck / head to the view + headHold prediction + turn hold chain / hips / limbs / calm), PoseTurn (arms, item, shield), head scale / shadow flags |
| 5 | PostCalcHook | item pin, model yaw for rootHold, headHold error, hair collapse, logs |
| 6 | ViewHook (after the game wrote the matrix) | bindings + menu input, on / off blend, OurView: look from stick / mouse, then up to 10 mechanisms that move the look (below), Special (head follow + exit spring), NormalLayer (entry tilt / turn / offset), Eye, matrix |

Numbers: 186 Tune fields (69 never read; A13 asks < 82), 66 bool flags in the state struct, 25 writes to
`s.look` / `s.pitch`, 13 function-static variables inside OurView, 137 version tags in comments.

### Things that move the look, in OurView order

| # | Mechanism | Own knobs | Note |
|---|---|---|---|
| 1 | stick / mouse | turnSpeed, pitchSpeed, turnEase, stickDead | design |
| 2 | walk follow + pitch home | followMax/Curve/To/Back/Ease, alignDelay, alignFade, moveDelay, walkAgain, pitchHome, pitchMax, rcWalkOn | design (re-center) |
| 3 | end look "head" (elOn) | entry glide back | transition |
| 4 | aim mirror + aimIn ease + aimKeepPitch | aimGame, aimKeepPitch | game leads |
| 5 | focus entry turn (focusIn, focusLooked, rcCancel, entryFollow) | focusStart/Ease/Smooth/Level, talk* (7) | transition |
| 6 | focus gate re-center (RcGate) | focusAgain, focusDelay | re-center |
| 7 | Z-target pitch lock (ztLive, ztFollow, ztLocked, against, crossed, fGp, gpMoving) | focusPitch | game leads, 5 builds |
| 8 | ZL / held / crawl / ocarina cone | zlYaw, zlUp, zlDown, headYaw, headUp | limits; ZL re-center dead code (`if (false && ...)`) |
| 9 | after aiming | aim* (7) | re-center |
| 10 | after getting up | rag* (7) | re-center |
| 11 | per-entry re-center (during / after) | rc_* per entry (8) | re-center |
| 12 | Special: glued (offY / offP) or add, exit spring, exit keep | per entry in / out / calm / stick / exit | head follow + transition |
| 13 | NormalLayer tilt / turn | per entry | offset |

Thirteen layers, each with its own easing (share per view, exp, smoothstep, critically damped spring, 0.3 lerp,
0.12 catch-up with 2.5 deg cap, rcCap 5 deg) and its own cancel rules. Most bugs since 1.12.30 sit at the seams:
which layer runs this view, which ended, which one the next starts from.

## 3. Part by part: design, workaround, dead

| Part | Verdict | Why |
|---|---|---|
| View overwrite (rotation + eye) | **keep** | the eye must be on the head |
| Eye: physics pos + slow posture avg, head bone in special / aim | **keep** | phase 0 design, works |
| camSync, field set chosen per state | **replace** | becomes "write the owned axes every update" (section 4) |
| camDist 0.5, camPitchMin | **keep as design** | hidden camera parked at the eye, always; menu rows go |
| Aim view = mirror of the game camera; aimIn; aimKeepPitch 0.3 s | **replace** | pitch is writable (AIM+0x194): player owns aim pitch all the time; yaw stays the game's until the heading target is found |
| Z-target pitch chain (1.12.44-50) | **replace** | look = game pitch + your offset; the offset alone eases (no lock / catch-up logic) |
| 6 re-center paths + exit spring + end look + focus entry turn | **replace** | one transition rule + one re-center stepper (section 4) |
| Head follow glued / add | **keep idea, re-home** | becomes an anchor (head bone) plus your offset |
| NormalLayer tilt / turn / offset per entry | **keep** | per-entry feel |
| RootTurn drawn body (bodyMap 2) | **keep** | signed off (phase 13) |
| heldDelay, landEase, walkEase, walkAlign, airAim hold | **merge** | one drawn-body ease on mode change |
| Turn hold stack (rootHold, headHold + prediction, headFull, chain / hips / arms / legs, hfBase) | **keep, isolate** | compensates the turn animation under a drawn body that differs from the real facing; A23 signed off. Lives in a body module, never touches the camera |
| Item pose, shield, item pin | **keep** (pin = airAim compensation) | A22 |
| Facing writers: standing turn, settle, zlFace, getupFace | **keep as policy** | one "facing policy" per mode + "on entry" action; getupFace never logged a result |
| Classification (rangedHand prefix list, aimLock, loose LockOn, viaLock, HF_ZT substitution, Wait substitution, airAim / aimAir) | **replace** | one table: AS / clip prefix + ZL + item in hand + game camera state -> mode + entry |
| snapTurn, bodyMap 0 / 1, rollMode 1, spineHold, ZL re-center | **drop** | off by default or dead code |
| 69 unused Tune fields, `_r1`, focusGain, hfGap remnants | **drop** | file order only matters to tune.py |

## 4. Target core: one look, anchors, offsets

**One look** (yaw, pitch) is what you see and what the game gets. Each update:

1. **Classify** -> one mode (table below) + the active entry.
2. **Anchor** of that mode: where "straight ahead" is (world, his facing, the target pitch, his head, the aim).
3. **Your offset** from the anchor: stick / mouse add to it; the mode's limits clamp it (neck cone); the mode's
   re-center lets it decay back to 0 (wait, time, pitch too or not).
4. **View** = anchor + offset (+ entry tilt / turn), eye from the eye rule.
5. **Sync**: every axis the player owns is written into the game (P yaw / pitch, AIM pitch); every axis the game
   owns is read from it. One place, both directions.

Mode change = the offset is re-expressed against the new anchor so the view doesn't move, then the new mode's
re-center decays it. That one rule replaces the exit spring, exit keep, end look, focus entry turn, after aiming,
after getting up and per-entry "after" re-centering. Z-target pitch needs no lock logic: the anchor moves with the
game camera, your offset eases on its own.

### Mode table (draft: your game knowledge goes here)

| Mode | Examples (AS) | Yaw anchor | Pitch anchor | Offset limit | Re-center default | His facing (physics) | Drawn body | Eye |
|---|---|---|---|---|---|---|---|---|
| Free, standing | Wait, idle | world | world | none | off | turns past the neck (bodyRate) | = facing, settle | posture |
| Free, moving | Move, Run, Swim | world, pulled to walk dir | level | none | walk follow | game (steers by P yaw = look) | walk-axis map <= 70 deg | posture |
| Guard (ZL, no target) | ShieldGuard, LockOn* + ZL, no target | facing | level | neck cone | optional | snapped to view on ZL press, then game | = facing | posture |
| Target | LockOnWaitBattle, LockOnWait + ZL | facing (game turns him) | game camera pitch | neck cone | after wait | game | = facing | posture |
| Talk / chest / item get | Evt*, DemoOpenTreasureBox*, DemoGet* | facing or game camera | game camera pitch | neck cone | once on entry | game | = facing | posture |
| Aim | Bow*, Hookshot*, HoldItem, LockOn* + ranged in hand | facing (game aim turn) | **yours, written to AIM+0x194** | 0 | - | game (stick) | aim pose | head 1:1 + aim offset |
| Head-led | Climb*, Cliff*, ladder, roll, flip, ragdoll, ocarina | head bone | head bone | per entry (free / neck / locked) | spring out on exit | game | animation | head |
| Head motion (add) | slashes, idle, item use | world + share of head motion | same | soft limit | - | per base mode | per base mode | posture |
| Game camera | shop dialog, cutscene camera, other camera objects | game camera's real direction | same | per entry | - | game | animation | head |

Open in this table: which states are Guard vs Target (needs "has a target": leads = the target cues below, and
the game camera state P+0x204, which Hookshot lists as follow / player-turned / lock-on / aim / shop / climb / swim /
cutscene). Game camera mode: decided below (first person stays, exits configurable).

### User input (2026-11-19)

- Target vs no target: a real target shows a gradient + depth-of-field effect; an NPC target sends Navi to it
  (tinted a little red); an enemy target gets a spinning reticle around it. ZL without a target shows none of these.
  Leads for "has a target" and for the target's position: Navi's actor (target / position), the reticle actor, the
  DOF effect's on flag and focus distance. With the target's position the Target anchor can be the direction eye ->
  target, instead of his facing + the game camera's pitch.
- Game camera mode (shops, dialog cameras, cutscene cameras): first person stays, eye in his head; per mode
  configurable "this ends first person", like Original style's exits.
- The remake has no first-person view of its own (no C-Up look mode).
- Menu: not redesigned here; the user arranges the remaining options after the rework.

### Mouse aim: yaw

The new core alone does not make the aim yaw mouse-driven. It fixes the pitch (AIM+0x194 is ours all the time) and
decouples the view from his physics facing, so a lagging body no longer shakes the camera. The yaw still needs the
game's own setpoint.

Why the old tries failed: they wrote the *output* (his facing, via the rotate request) while the game's controller
steered the physics body back to its own target heading (angular velocity up to 9.7 rad/s, the swing), or fed the
stick into a path with a speed cap and momentum (1.12.30).

New evidence (2026-11-19, `PlayerCamera.pack`, Triforce `prompts/` copy):

| File / key | Value | Meaning |
|---|---|---|
| `PlayerCameraParamAiming/Bow` LngStickScale | 0.7 | right stick X -> aim longitude (yaw) |
| ... LatStickScale | 1 | right stick Y -> aim latitude (pitch) |
| ... Gyro / LngGyroScale / LatGyroScale | 2 / 1.5 / 1 | the aim takes gyro input natively |
| ... LatMin / LatMax | -85 / 70 | = AIM+0x224 / +0x228 (matches the GDB find) |
| `PlayerCameraAIParam` keys | LngMaxSpeedDpf, LngApproachDeltaMaxDps, HandlingRateReturnSpeed, ... | max yaw speed per frame, approach rates: the cap + momentum seen in 1.12.30 |

Correction (same day): the aim session of 2026-11-19 03:00 did scan around the camera object for fields equal to
the aim yaw: 3 survived (CAM+0x117c geo output, CAM+0xa388 = AIM+0x190 yaw + 180, AIM+0x220). AIM+0x190 was poked:
rebuilt every frame, gone within 0.1 s, view unmoved (noted only in that session's chat; now in
`hookshot-camera.md`). The aim parameter files keep no speed cap for the bow / hookshot / boomerang aim (the
LngMaxSpeedDpf keys belong to the lock-on variants only).

What Triforce's Camera speed changes (diff of its `prompts/PlayerCamera.pack.zs` at camera_speed 200 vs the
romfs): only `PlayerCameraParam` StickSensitivity, the game's 5 sensitivity steps, 1.2 / 1.6 / 2 / 2.4 / 3 -> x2.
So the aim's yaw speed = right stick x StickSensitivity[setting] x LngStickScale 0.7: a plain gain. At 300 % it got
faster, so there is no hard cap at least up to 3x of the default top step. The 0.3-0.5 s momentum of 1.12.30 is not
in these values.

Routes:

| Route | What | Needs | Risk |
|---|---|---|---|
| **B'** closed loop through the stick | mouse -> our aim yaw (the view); each update the right stick X sent to the game = clamp(k x (our yaw - his facing) - d x his turn rate); pitch -> AIM+0x194 | the stick channel (works, 1.12.30), his facing (exact), enough gain (StickSensitivity higher, by Triforce's Camera speed or in memory) | whatever the game's momentum is, the loop corrects it from the measured facing; fast flicks: his body (and the shot) trail the view by the turn time |
| A | find a writable aim heading in the camera | another GDB hunt | the one field found there is rebuilt every frame |
| C | virtual gyro (1.12.27-29) | the game's gyro aim on at all | never checked with a real gyro |
| D | shot direction set to the view at spawn | the projectile's direction in memory | 4 items, each its own projectile |

Why B' is not the old attempts again: 1.12.22-25 wrote his facing (the output) and fought the game's own steering;
1.12.30 sent mouse counts as stick open loop (counts x gain), so the momentum showed as coasting and late reversals.
B' gives the game only its own input and measures the result every update; nothing else writes his facing.

First test without GDB: build B' with the gain from the existing Camera speed (300 %) and game sensitivity at max;
log our yaw, his facing, the stick sent, per update. Pass = facing within 2 deg of the view 0.15 s after the mouse
stops, no overshoot, shots on the crosshair. Only if the gain is too low: one exact-value memory scan for the
StickSensitivity row (1.2 1.6 2 2.4 3) to raise it while aiming.

## 5. Proposed order

1. Agree the mode table (states per mode, Guard vs Target via the target cues).
2. Build the core behind the old one (new file, a Debug switch old / new), body module untouched.
3. Tests per mode: A1, A2, A8, A9, A10, A15, A17, A23 (no regression), A24; then delete the old paths and the dead
   Tune fields (A13).
4. Mouse aim route B' (independent of 2-3; no GDB for the first test).
