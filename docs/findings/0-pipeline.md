# Phase 0: pipeline audit and target design

Sources: `src/main.cpp` (0.3.1 / 1.9.17), `docs/specs/walking-camera.md` (tests 1-9, turn-case table), `README.md`
(Open), `oot-ragdoll/FINDINGS.md`. Analysis only; line numbers are main.cpp. "N" = the game update of the current
frame, "N-1" = the previous one. D = our drawn facing (`s.drawYaw`), f = his real facing (`atan2(actor+0x330, +0x348)`).

## 1. Pipeline map (one game frame, as the code runs today)

Order inside the frame: Link's movement update (main+0x2c21720 .. 0x2c21bc4) runs first, the camera writes the view
matrix later, then the frame renders. That the view hook sees update N (not N-1) is assumed from the trace design
(E rows carry `upd`); confirm from the 9 existing dumps (E row `upd` == the preceding P row's), no game run needed.

| # | Step | Hook / function (lines) | Reads (from which frame) | Writes |
|---|---|---|---|---|
| 1 | input, left stick | ActorHook 629-635 -> StickNow/StickState 916-938 | pad now (own GetNpadStates sample, can be one sample ahead of the game's read); velocity +0x388 (N-1) | s.moving/back/bw/sa/ls/zl/rev |
| 1b | input, game's pad | InputHook 670-688 (npad loop main+0x3469580) | s.back/rev/turning | ZL bit / stick zeroed in the game's npad states. Dead: `rev` is always 1 (924), `flipTurn` 0 |
| 2 | facing (ours) | ActorHook 637-666: settle 650-653, standing turn 654-665; ShieldBools 499-548 | f (N-1: the game's facing logic of N runs after the hook), s.look (view N-1), D (calc N-1), s.special (view N-1) | rotate request main+0x3ad0d50 (game applies it when standing); ASB bools (dead: needs !rev) |
| 2g | game | physics (pos +0x31c, writer main+0x2c21740 per FINDINGS), facing logic, ASB -> bone locals (N) | | |
| 3 | drawn body | CalcHook 834-848 -> RootTurn 767-807 | f (N), s.look (view N-1), s.sa/bw/moving (step 1), s.settle | Skl_Root local <- R_y(D - f); D eased by revEase; dirty bit model+0x12 |
| 3b | head / neck | HeadTurn 729-762 -> TurnBone 700-725 | s.look/pitch (view N-1), D (N), s.twCancel (step 5 of N-1), s.special (view N-1) | Spine_2 (twist cancel + spineShare pitch), Neck, Head locals; s.hy/hp |
| 3c | head hide | CalcHook 844-847: SetHeadScale 431-435 (hideHead, off), ShapeShadow 339-359, HeadItem 374-398 | model, draw unit [model+0x38] | Head bone scale; material bit 1 "depth shadow only" via main+0x4f8e00 |
| 4 | game | skeleton world calc main+0x2af7f0 (incl. cloth / Ph_* bones) | | world matrices (N) |
| 5 | post | PostCalcHook 852-866: TwistMeasure 811-832, hair collapse 856-864 | Spine_2 world (N), f (N), s.moving/look/sa | s.twCancel, s.twW for N+1; Ph_* world matrices scaled 0.001 onto the Head |
| 6 | game | camera writes the gameplay view matrix (view+0x08) | | |
| 7a | view: toggle, stale, projection | ViewHook 1230-1253, Projection 871-893 | pad now; s.moves; s.fy (view N-1) | s.on; mgr+0x134 near, +0x13c fov |
| 7b | view yaw / pitch, right stick | 1256-1271 | pad.rx/ry; game yaw only on the first view (1259) | s.look, s.pitch (yawVel/pitVel, turnEase) |
| 7c | left stick again | StickState 1272 | pad now | s.moving/back/bw/sa a second time this frame |
| 7d | walk follow, pitch home | 1277-1298 | s.moving/bw/zl (7c), s.manualTick | s.look, s.pitch (turnVel/pitchVel) |
| 7e | spin | SpinFollow 1092-1167 | Spine_1 / Head world yaw (N) vs their last view | s.spinOff, s.spinning, s.facing |
| 7f | rotation | 1322-1330 | look + spinOff, pitch | quaternion qo |
| 7g | head motion | HeadMotion 1170-1195 | Head world (N), D, s.hy/hp; slow avg s.hmSlow | qo turned by a share of the head's fast rotation; **s.act** |
| 7h | special | Special 1012-1088 | Spine_1 tilt vs upX/Y/Z (N), Head world (N), s.offY/offP | s.special, s.qShown (headIn/headOut easing); keepDir -> s.look/pitch |
| 7i | matrix rows | 1333-1342 | qShown if special / exiting / hmOk | view rows; s.fy, s.shownYaw/Pitch |
| 7j | eye | Eye 1197-1222, translation 1348-1351 | Head world (N) + eyeUp/eyeFwd, pos +0x31c (N), D (N), **s.act (7g)**, s.twW (5) | s.rel (avg in the D frame); view translation |

Cross-frame reads that matter:
1. `s.look` is written in 7b/7d/7h (view N) and read in 2, 3, 3b of update N+1: one frame of lag, at most ~7 deg
   (turnSpeed + followMax), harmless.
2. `s.back/bw/sa` are written twice per frame (step 1 and 7c); step 3 reads the step-1 value, 7d the 7c value. Two
   writers for one state; the 1.9.11 fix (StickNow) was needed only because step 3 read a stale 7c value.
3. `s.twCancel` is measured from world matrices in step 5 of N and applied to locals in 3b of N+1, after the
   animation wrote new locals: one update of lag, hence the prediction at 828 and the overshoot (twistCancel 1 -> 0.7).
4. `s.act` is written in 7g and read in 7j of the same view: the order is fine, the effect is not (cause a3 below).
5. `s.special` is decided in 7h (view N) and gates RootTurn / HeadTurn in update N+1.

## 2. DESIGN or COMPENSATION, with the Tune fields each part owns

| Part (lines) | Class | Fields | Why |
|---|---|---|---|
| R3 hold toggle 1231-1246 | DESIGN | toggleHold | |
| Right-stick yaw / pitch 1261-1271 | DESIGN | turnSpeed, pitchSpeed, stickDead, turnEase | |
| Left-stick state 916-938 | DESIGN (classifier) | moveDead, blendFrom, blendTo; reverseWalk (switch, always 1); autoTarget, backAngle (dead branch) | walk direction, strafe / backwards blend |
| StickNow in ActorHook 635 | COMPENSATION of hook order (read 2) | - | becomes the design's single read point |
| Standing body turn 654-665 | DESIGN | bodyOn, bodyTurn, bodyRate | body follows the view past the neck limit |
| Settle SetFacing 650-653 | DESIGN (consistency) | - | at a stop real facing := drawn, else the next action goes the wrong way |
| flipTurn + InputHook stick zeroing 641-642, 673-680 | COMPENSATION | flipTurn | the game walks along the old facing during its turn |
| ZL forcing + ShieldBools + SetBoolHook 449-548, 682-686 | COMPENSATION (old backstep) | autoTarget, noShield, noCaution, noGuard, sheathed, noEquip | dead with reverseWalk 1 |
| RootTurn 767-807 | DESIGN (one drawn body) | revEase | the only body rule that verifiably never jumps |
| HeadTurn 729-762 | DESIGN | headLook, headYaw, headUp, headDown, neckShare, spineShare, headSmooth | neck / head toward the view, shadow turns |
| TwistMeasure + its use in HeadTurn 756, 811-832 | COMPENSATION (turn animation twist) | twistCancel, twistMax, twistAvg | lagged feedback, untested |
| Head scale 844-845 | COMPENSATION (alt. hide) | hideHead | shrinks the head in the shadow too: against the goal; off by default |
| Hair-bone collapse 856-864 | COMPENSATION (materials shared with the tunic) | hideHair | stand-in for the bfres split (README) |
| ShapeShadow, HeadItem 339-398 | DESIGN (head invisible, shadow whole) | faceShadow, hoodShadow, headItem | main+0x4f8e00 bit 1 |
| Projection 871-893 | DESIGN / COMPENSATION | fov, nearClip / nearUp, nearDown | near plane vs the cap when looking up or down |
| Walk follow + pitch home 1277-1298 | DESIGN | followMax, followCurve, followEase, alignDelay, alignFade, pitchHome, pitchMax | view re-centres on the walk direction |
| SpinFollow 1092-1167 | COMPENSATION (detector) for a DESIGN need | spinOn, spinRate, spinTime, spinTurns, spinFollow, spinOnly, spinCatch | spin attack turns him without a facing change; detector = Spine_1 yaw rate |
| HeadMotion 1170-1195 | feel layer + COMPENSATION (act) | headMotion, headMotionMax, headMotionSlow, headMotionAct, actMax, actOn | bob share; "action" switch |
| Special 1012-1088 | DESIGN need, COMPENSATION detector | headFollow, tiltOn, tiltOff, upX, upY, upZ (detector); headIn, headOut, followSmooth, keepDir, faceTilt (transition) | rolls / flips / ragdoll follow the head; detector = Spine_1 tilt |
| Eye 1197-1222 | DESIGN with COMPENSATION layers | eyeUp, eyeFwd, eyeY (design); bob, bobSlow, eyeBody, eyeSlowH (head-anchored eye) | |
| Trace / log | tooling | log, trJump | |
| unused | dead | smooth, headView | |

Of the 82 fields about 35 own a DESIGN part; the other ~47 own a compensation, a detector, a dead branch or tooling
(the exact split is the delete / stay lists in section 4).

## 3. Causes

**(a) Walking twitch (start backwards, slightly left / right).** Four parts, all on the map:

- a1 view yaw jump (dV 41 deg backwards, 177 skid): step 7e adds the Head's world yaw change to the view whenever
  Spine_1's yaw changes faster than spinRate 8 deg/view (1124, 1150) and every game turn steps 16-40 deg per update
  (table). High: measured, and "spinFollow 0 removes most camera turn". 1.9.13 (spinOnly) gates it, untested.
- a2 eye sideways swing (up to 24 cm): step 7j takes the eye from the Head bone (1200, 1205), which leads every
  game turn by 25-86 deg relative to f while RootTurn holds the drawn root. High: measured in all turn cases.
- a3 the 1.9.13 "eye anchored to the body" cannot hold it: HeadMotion 1187-1188 sets `s.act` -> 1 (0.5 per view)
  whenever the head's fast rotation exceeds actOn 20 deg, which every turn's head lead (25-86 deg) does; Eye then
  uses kb = bob + (1-bob)*act = act and kh = kb + (act-kb)*hold = act (1215), so `o = rel` and the eye is 1:1 on
  the head no matter what eyeBody / s.twW say. The hold only slows the average (rh, 1213). High (algebra at the
  default bob 0); magnitude medium (50 % of the swing on the first view, 75 % the second). Confirming trace, only
  if wanted: a 1.9.13 dump of test 1 with E-row `side` > 2 cm while `tw` is non-zero.
- a4 the body itself: the game's turn animation twists the upper body (Spine_1 -30, Head +86 -> -54 backwards;
  Spine_1 -90 in the skid turn) against a root that RootTurn holds (d = D - f cancels the game's root rotation
  exactly, "never jumped"). Seen from the eye the chest / arms jerk by the lead and back within 6 updates, legs
  step a turn that the root does not make. Medium-high: Spine_1 / Head measured, visibility judged. This is the
  game's animation; the locked tests measure the root only, so it is not a test failure. The 1.9.14 twist cancel
  (read 3) would add a new twitch source (prediction overshoot at the start of the lead), untested.

Check against the table: quarter turn dV <= 2 (Spine_1 lead 14 < spinOn pattern, head lead within the head-yaw
frame), backwards dV 41 and skid 177 (a1), slight walk "eye swings up to 24 cm" (a2), "drawn body never jumped"
(root compensation not a cause). Consistent.

**(b) Slow-backward flinch.** Same mechanism as (a), triggered without a walk: at a small backward tilt the game
turns him in place (OoT turns Link toward a slight stick without walking), the 6-update turn plays its twist, a1-a3
jolt view and eye, then nothing moves, so it reads as a single flinch. Medium. Low-probability alternative: the
settle loop, ActorHook 650-652 snaps f 180 deg to D whenever `s.moving` drops while he faces the camera; if the stick
hovers at moveDead 0.05 (919) moving flickers, the game turns him around again each time (twist again). Decides it:
a log=4 dump with trigger `b` at a slow tilt; `trace.py N`: dF rows of ~28-40 deg over 6 updates with spd ~0 = turn
in place (first); repeated single-update 180 deg steps with trigger `f` = settle loop (second).

**(c) 62 deg standing pose.** Special 1026-1031 is a pose detector, not a state detector: tilt = angle between world
up and R(Spine_1) * (upX, upY, upZ), on past tiltOn 60. Any pose with the torso bent more than 60 deg locks the view
to the head for as long as it lasts: shield crouch (R held, stick at rest, lasts as long as the button: the most
likely "standing" one), swim idle at the surface, crawl, ledge actions, a grab by an enemy. Medium that it is a bent
pose; low which. Decides it: the body animation-state name. FINDINGS: AS slots at `[[[[actor+0x270]+0x40]+0x18]+0x18]`,
count +0x18, array +0x20 (stride 0x48), `[elem]+0x10` = current AS name, slot 0 = body (e.g. `DamageL`,
`SlippingDown`). ShieldBools 500-504 already walks to that struct (+0x40 is the blackboard). Logging the slot-0 name
next to "head follow on, tilt" (1053) names the pose; the design below replaces the tilt detector with that name,
which also answers the spec's open question "where is the action state".

## 4. Target design

Stable frame (replaces Eye, HeadMotion, SpinFollow, eyeBody, twist cancel):

```
update N, CalcHook (RootTurn):            # one drawn-body rule, inputs ours only
  W   = look - sa                          # walk direction (world), from step 1's stick
  T   = standing ? D : zl ? f : W + sign(sa) * pi * bw(|sa|)   # bw = smoothstep(blendFrom..blendTo), as 927-931
  D  += clamp(wrap(T - D) * revEase, +-bodyRate)                # ease and cap, never a jump
  Skl_Root local <- R_y(D - f) * local     # RootTurn 795-805 unchanged; special: D := f, no turn
  stop (moving -> false, |D - f| > 0.05): SetFacing(f := D) once (settle, 650-653 unchanged)
view N, ViewHook:
  eye  = pos(+0x31c, N) + up * (H + eyeY) + R_y(D + hy) * fwd(hp) * eyeFwd   # H = Head bone height above pos,
                                                                           # vertical slow average (bobSlow); no horizontal bone input
  ours = quat(look, pitch)                 # right stick + walk follow, as 7b/7d; nothing from bones
  head = face view of the Head bone (Special 1035-1049, with offY/offP)
  view = slerp(ours, head, w);  eye = lerp(eye, Head + offsets, w)
  w: special (AS slot-0 name in the roll / flip / side-hop / spin / damage set) -> 1 over headIn
     idle (no input for idleDelay s)                                            -> 1 slowly
     else                                                                       -> 0 over headOut, keepDir sets look/pitch at the exit
  HeadTurn target yaw = clamp(look - D, +-headYaw), fades out with w (spec phase 4)
```

Rules: the eye and the view read no bone except through w; D is a function of (look, sa, zl) and the cap, so the
game's eased or snapped facing only changes d = D - f, which the root absorbs; the left stick is read once per
frame (step 1); the game's facing is written only by the standing turn and the settle (both via main+0x3ad0d50, as
today). Head hide = the shadow-only material bit (face, hair, head item) + the front hair-bone collapse until the
bfres split; no head scaling. ZL has its branch (T = f) so the later Z-target phase plugs in without a special case.

Delete (code): SpinFollow 1092-1167 and spinOff; HeadMotion 1170-1195 and s.act; TwistMeasure 811-832 and the
Spine_2 cancel call 756-757; InputHook 670-688 and its hook at main+0x3469580 (one fewer hook in the npad loop
shared with Sprint and oot-ragdoll); SetBoolHook / ShieldBools / Forced 449-548 (trace keeps the `asb` columns as 0
so trace.py still parses); the tilt detector 1015-1031 and upX/Y/Z; SetHeadScale 431-435 and 844-845; the second
StickState at 1272; flipTurn / s.turning 641-642; the dead `!rev` branches 932-935, 657.

Delete (fields, 47): eyeUp, smooth, headView, bodyOn, autoTarget, backAngle, hideHead, headLook, neckShare,
spineShare (constants 0.4 / 0.35), headFollow, tiltOn, tiltOff, faceTilt, upX, upY, upZ, noShield, noCaution,
noGuard, sheathed, noEquip, reverseWalk, flipTurn, pitchHome (constant 0), spinOn, spinRate, spinTime, spinTurns,
spinFollow, spinOnly, spinCatch, headMotion, headMotionMax, headMotionSlow, headMotionAct, actMax, actOn, bob,
eyeBody, eyeSlowH, twistCancel, twistMax, twistAvg, faceShadow, hoodShadow, headItem (the last three -> one
`shadowOnly`).

Stay (35) + 2 new: eyeFwd, eyeY, bobSlow | turnSpeed, pitchSpeed, stickDead, turnEase | followMax, followCurve,
followEase, alignDelay, alignFade, pitchMax | bodyTurn, bodyRate, revEase | blendFrom, blendTo, moveDead | headYaw,
headUp, headDown, headSmooth | headIn, headOut, followSmooth, keepDir | fov, nearClip, nearUp, nearDown | hideHair |
toggleHold, log, trJump | new: `shadowOnly` (merges three), `idleDelay` (spec phase 4: nothing in the code holds the
idle delay; it is read in the w rule, written by no step today). Expected count: 37 (from 82). A subtle bob can come
back later as one field (a floor for w) only with a written cause.

Step order for phase 1 (each step builds and is testable alone):
1. Eye: the stable frame in Eye(); delete HeadMotion / act, bob, eyeBody, eyeSlowH; special keeps the eye 1:1 on
   the head. Decides tests 1-4 `side` / max-step columns.
2. View: delete SpinFollow and the twist cancel; view yaw = look only, plus Special; delete the view's StickState.
   Keep the Spine_1 > 180 deg spin detector (1095-1135) as the temporary special trigger until step 4. Decides dV.
3. Drawn body: RootTurn target from (look, sa, zl) with ease + cap (bodyRate); delete InputHook / ShieldBools /
   flipTurn / ZL cluster; settle unchanged. Decides the `body` column and test 4.
4. Head weight: log the slot-0 AS name on change (log=1), collect the names of roll, backflip, side hop, spin,
   damage / ragdoll (`DamageL`, `SlippingDown` known) and the 62 deg pose; replace the tilt detector; add w with
   idleDelay. Decides tests 5, 6, 9 and (c).
5. Head hide: delete the head-scale path, merge the shadow switches, keep the hair collapse. Shadow check + test 9.
Steps 1-3 can go into one build and one game run; 4 needs its own run (name collection first).

Facts kept verbatim: hook offsets and fingerprints 22-46, vtables / skeleton / bone-dictionary walk 13-15 and
242-265, Ph_* and mesh prefix lists 269-301, head slot 361-373, blackboard path 446-447 (now for the AS slots),
player +0x2f6c (621), compat limits (First Person 1.x at 0x4c5068, Sprint / ragdoll in the npad loop, materials
shared with the tunic), the turn-case table.

## 5. Game needed before phase 1?

No. Every cause above is settled on the map or removed by construction (a1-a3 by the stable frame, c by the AS-name
detector), and the design reads only data the hooks already see. Two checks need no new run: (1) the E/P row order
in the existing dumps (section 1 assumption); (2) nothing else. The first in-game run belongs to phase 1 after steps
1-3 (tests 1-4 with `tune.py log=4`), and step 4 collects the AS names in its own run. The (b) and (c) traces in
section 3 are optional confirmations, not blockers.
