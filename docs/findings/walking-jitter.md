# Walking jitter (phase 11, A23)

## Run 1 (2026-11-17 19:51-19:57, Triforce, Hookshot DLL 1.10.78, log=4, first person on)

Free walk, not the T0-T6 steps. Log: `work/a23-free1.log`, summary `work/a23-free1-summary.txt`
(`trace.py --hookshot` with the copy as hsfp.log).

What you saw:
1. When you tilt the stick straight right or left from walking forward, he walks oddly, his whole body leaning right.
2. Walking back a little, several times fast: his body jitters.
3. Circling fast past the point where he turns around: he flickers with an odd turn.

| Item | Count |
|---|---|
| Trace dumps | 62 (trig f 44, b 18) |
| snapTurn snaps | 436 |
| Snap on the very next update after another snap | 215 (49%) |
| Snap within 8 updates of another snap | 309 (71%) |
| Snap angle 90-119 / 120-149 / 150-179 / 180+ deg | 302 / 46 / 17 / 71 |

## Patterns

| Pattern | Dumps | Facing steps (deg per update) | Reading |
|---|---|---|---|
| A: circling | 19-33, 37-39 | +12 x8, then -96 to -107, repeating | The game turns him 12 deg/update *away* from our walk direction w = look - sa; after 8 updates (96 deg > snapAngle 90) snapTurn puts him back. A loop that never settles |
| B: walking back from standing | 40-62 (incl. 50) | -180, +29 +38 +40 +36, -117, -16 | Snap sets facing to w (stick back = 180). The game turns him back toward his old facing at 30-40 deg/update for 4 updates (spine / sp1 twist up to -30 deg, head 16), then a second snap. That is the jitter |
| C: starting sideways | 5, 7, 10, 44 | +12, then +77 to +168 | The game starts its own turn (12 deg), then the snap. Dump 7: body / sp1 twist 58 / 68 deg = the lean |

Dump 50 detail: from standing at face 101.8, stick back. u9652 snap to -78.2; u9653-9656 the game turns to +65.0;
u9657 snap to -51.6; u9658 -67.9, back off. It ends 10 deg from w.

## Conclusion

snapTurn sets only his facing (Link +0x330 / +0x348). The game keeps its own target direction and turns him back
toward it, so the two fight. Half the snaps are re-snaps one update later. The game's target is
>= 90 deg from w while circling, so its stick-to-world direction (game camera yaw + stick) does not match our
look. To check: the game's target yaw and its camera yaw in a P row, next to w.

## Run 2 (2026-11-17 20:03-20:05, 1.10.79, T2 fast circles + T4 walk back)

Log `work/a23-run2.log`, summary `work/a23-run2-summary.txt`. 13 dumps, 101 snaps, 49 of them on the next update.

**cam-w = 0-3 deg in every dump**: the game camera's walk direction matches ours (camSync works). The stale-camera
guess is out.

Walk back from standing (dump 8):

| upd | face | dF | w-f | mv-f | |
|---|---|---|---|---|---|
| 2353 | 79.4 | 0 | 180 | - | stick back |
| 2354 | -100.8 | 180 | 0 | - | snapTurn: facing = w |
| 2355-2358 | -72 .. 42 | +29 +38 +40 +36 | -29 .. -143 | -43 .. -56 | the game still plays its own 180 turn, added on top of ours |
| 2359 | -74.5 | -117 | -26 | 143 | second snap, he moves the old way for one update |
| 2360 | -90.7 | -16 | -10 | 16 | settled |

Fast circles (dump 3): the game turns him 2-9 deg per update toward w, the stick runs ahead faster, past 90 deg the
snap (-104). That update mv-f = 104: he keeps moving the old way (sideways slide), then the game catches up.

## Conclusion (run 2)

1. **Double turn**: from standing (and in the skid), the game's turn is relative: it turns him by its own amount
   from where he stood, whatever our snap did. Snap + game turn = 180 + 143, then a second snap = the walk-back jitter.
2. **Snap vs. momentum**: while circling, each snap turns his facing but not his velocity, so for an update he slides
   sideways (mv-f 104). Fast circles keep the stick > 90 deg ahead, so this repeats = the circle flicker and the lean.

## Run 3 (2026-11-17 20:09-20:10, 1.10.79, snapTurn 0 + snapAngle 150 from 20:09:10)

Log `work/a23-run3.log` (lines from 25629 = after the tune), summary `work/a23-run3-nosnap-summary.txt`. No snaps;
19 dumps, 10 with a drawn body twist of 134-180 deg (dumps 51-54, 56, 60-64). You: the issue remains.

Dump 52: stick to the side (sa -90), almost opposite his facing (w-f 169). He stands (spd 0) while the game plays its
turn-around clip; the drawn body is already 136-146 deg off (body column). At u20942 the game flips his facing 180 at
once; d = D - f follows (78 -> -100), but the body column jumps 146 -> -29: the clip's own root yaw resets with the
flip. Root bone x-axis yaw minus (D + 90): about +146 before the flip, about +27 after.

## Conclusion (run 3)

The turn-around clip turns the root bone itself (about 150 deg) while his facing stays, then the game flips his facing
and the clip ends. RootTurn only adds D - f on top of the clip's root, so the clip's yaw shows in full. snapTurn
(1.10.6) hid this by never letting the clip play, at the cost of the snap problems from runs 1 and 2. Fix direction:
hold the root's yaw absolutely (cancel the clip's own yaw), then snapTurn can stay off.

## Run 4 (2026-11-17 20:19-20:22, 1.10.80) - not a rootHold test

The tune file was still the 1.10.79 size (152 values); `tune.py log=4` padded the new fields with zeros, so the
"rootHold on" part ran with rootHold 0, rootK 0 (the file after the run: rootHold 0, rootK 0). Both parts = the old rule.
Still useful: **mdl-f = 0 in every row** (model yaw = his facing): explanation A, the turn-around clip turns the root
local itself (dump 10: anim 0 -> -111 over 6 updates, then +55 when the game flips his facing 180). tune.py now
refuses a file shorter than its NAMES instead of padding zeros.

## Run 5 (2026-11-17 20:24-20:25, 1.10.80, rootHold 1, rootK 90 set explicitly)

Log `work/a23-run5.log` (from line 25665), summary `work/a23-run5-summary.txt`. 29 dumps (51-79), no snaps.

| Column (max per dump) | Run 3 (old rule) | Run 5 (rootHold) |
|---|---|---|
| body | 134-180 at the flips | **0-1 everywhere** |
| sp1 / sp2 | up to 143 / 167 | 6-33 / 9-55 |
| head | up to 180 | 60-180 |

Dump 66 (walk back, look = drawn yaw 153.5): our head turn is about 0 (look - D), yet the head column runs 84 -> 145
-> 51 while the clip's root turn (anim) goes 18 -> 111, flips to -55 and back to 0. The turn-around clip turns neck and
head ahead of the body; the eye (head world + eyeUp / eyeFwd) swings with it (eye side up to 17 cm in dump 66, 77 cm in
dump 74). The old twist cancel (s.twCancel, docs/findings/0-pipeline.md) is gone from the code; only the Tune field is left.

Next: hold the head's yaw too (HeadTurn adds our turn on top of the clip's head, as RootTurn did before rootHold).

## Run 6 (2026-11-17 20:29-20:33, 1.10.81)

Log `work/a23-run6.log`: headHold 1 from line 8739 (dumps 18-40), headHold 0 from line 19763 (dumps 41-66).
You: walking looks fine, the body is no longer locked to the twist. Left: a turn of about 30 deg when slowly starting
to walk back.

| Head column, max | headHold 1 | headHold 0 |
|---|---|---|
| Walk-back flips (-180 in one update) | 34-64 (dumps 23-28) | 78-85 (dumps 48-52) |
| Slow walk-back start (6-update turn, ~110 deg) | 70-76 (dumps 18, 20) | 72-82 (dumps 42, 44, 46) |

Dump 20 (slow back start, headHold 1): standing with the body 70 deg off the view (look 82.9, D 12.3), stick back.
D eases to the view at 12 deg/update; our head turn s.hy (look - D) is smoothed (headSmooth), so it lags behind D's
change and the head overshoots: head world yaw 92 -> 106 -> 86 against look 82.9 (up to +23 deg), eye side -14 cm.
headHold holds the head on D + s.hy, the lagging target, so it can't help there. Fix: when D moves, take D's step off
s.hy at once (the head stays put in the world), then smooth toward the view.

## Run 7 (2026-11-17 20:39-20:41, 1.10.82, headHold 1)

Log `work/a23-run7.log` (from line 368), summary `work/a23-run7-summary.txt`. You: his head is itching to look back
sometimes. Measure from now on: head yaw minus the view (not the head column: that is against the drawn body, which
now turns away from a head held still on purpose).

Slow back start (dump 6): standing body 70 deg off the view, head on the view (0) for 17 updates while D turns: the
1.10.82 fix works there. Then a spike when the game starts its turn (facing +23.5 deg/update from u2520): head - view
+15, **+41**, -16, -19, -8, then 0 (about 5 updates, 0.17 s); Spine_2 leads too (+14 over the body). Same at the 180
flips (dumps 17-25): head - view 36-46 deg, the update the clip's root jumps (anim +-48..54).

Cause: headHold corrects one update late; the game's turn moves the head 40 deg within one update and back, so the
late correction first misses, then overshoots the other way. Next: correct in the same update: compose the clip's
locals root -> ... -> head before the calc (bone parents found at runtime: the parent p of bone b is the one with
world_p * local_b = world_b) and hold the head on the result.

## Run 8 (2026-11-17 20:47-20:49, 1.10.83, headHold 1, rootHold 1, snapTurn 0)

Log `work/a23-run8.log` (from line 367), summary `work/a23-run8-summary.txt`. Slow back starts, T4, T6 (no T2
circles). Head chain found: Skl_Root 3 -> 4 -> 6 -> 102 -> 103 (Head).

| Measure | Result |
|---|---|
| Drawn body (root world yaw) step per update | max 12.0 deg (bodyRate), 0 steps > 15 of 3131 |
| Head step per update | max 15.9 deg, 2 steps > 15 of 3131 (dump 2) |
| Head - view, max per dump | <= 12 deg in 37 of 38 dumps; 17 in dump 2 |
| snapTurn snaps | 0 |

A23's trace criteria hold for these moves. Still to run for A23: 10 full stick circles fast and slow, sideways walk;
then your sign-off.

## Run 9 (2026-11-17 20:56-20:58, 1.10.84, headHold 1, rootHold 1, snapTurn 0)

Log `work/a23-run9.log`, summary `work/a23-run9-summary.txt`. A23's remaining moves: fast circles, slow circles,
stick-back starts, sideways. 21 dumps, 1595 update steps (dumps cover about a third of the run; steps split by
update gaps / speed / stick angle).

| Step | Updates | Body max / >15 | Head step max / >15 | Head - view max / >15 |
|---|---|---|---|---|
| 1 fast circles | 329 | 12.0 / 0 | 5.3 / 0 | 5.8 / 0 |
| 2 slow circles | 332 | 12.0 / 0 | 3.6 / 0 | 8.3 / 0 |
| 3 stick back | 393 | 12.0 / 0 | 9.5 / 0 | 19.2 / 27 |
| 4 sideways | 249 | 3.0 / 0 | 3.9 / 0 | 7.1 / 0 |
| unassigned (standing, stick taps) | 292 | 2.0 / 0 | 5.4 / 0 | 2.9 / 0 |

snapTurn snaps: 0. Head - view 19.2 (u4019-4045): standing, the view swinging about 200 deg/s; the head follows
smoothly (step <= 3.4) and lags, no jump. Stick-back turn-arounds still move the head 5-9 deg on their first update.
A23's trace criteria hold.

## Runs 10-15 (2026-11-17 21:22-22:30, 1.10.86-1.10.91, light stick-back taps from standing, Watch from behind / first person looking down)

Logs `work/a23-run10-*.log` .. `work/a23-run15.log` (no summaries; numbers below from E rows).

| Run | Build / setting | Finding |
|---|---|---|
| 10 | 1.10.86 holdLead 0 / 1 / -1 | No visible difference: the drawn picture isn't offset by a facing step. Bones re-read at view time (V/E rows) are held too. twistCancel=0 tried: unused since 1.10.0, no effect |
| 10 | same | Chest (Spine_1 / Spine_2 y axis) swings +50 -> -29 deg against the held hips in 5 updates; head yaw held; eye moves 7 cm sideways |
| 11 | 1.10.87 spineHold 1 / 0 | Identical numbers with 1 and 0, head 60-84 deg off the view: unexplained (same logic as 1.10.86 with 0) |
| 12 | 1.10.88 (status columns) | All held: hs 15 (want, hold, pred ok, spineHold ran), Spine_1 / _2 - hips 0.0, head - view <= 1.6, spineHold corrects up to 28 deg/update. User: the head still twitches up/left |
| 13 | 1.10.89 headFull 0 / 1 | headFull 0: in 2 updates the head nods +46 deg (pitch -41 -> +5) and tilts 56 deg, back over ~8. headFull 1 (held always): twitch gone, head looks static |
| 13-14 | 1.10.89-90, look fully down, walk back | Hips move <= 3 cm, eye vs hips 12 cm sideways / 6 cm back in one update at the turn start (upper body leans), back over ~6 updates |
| 15 | 1.10.91 chainFull 1 (window 12 + 6 updates, opens on every facing step > 2 deg) | User: body turn fine at the very start (torso briefly stiff, no jitter), but running looks exaggerated and the head bobs left / right; after a restart "the chain fix didn't apply" (log=4 not set then, no numbers) |

Next: open the window only for the turn-around (back start or facing step > ~25 deg; turn-around steps are 28-40,
running turns smaller) and keep it short (hfWin ~4, hfFade ~3 = ~0.2 s); check with log=4 that chainFull acts
(hs bit 128) after a fresh start.

## Runs 16-20 (2026-11-17 23:05 - 2026-11-18 00:55, 1.10.91-1.10.99, Triforce)

Logs `work/a23-run16.log` .. `work/a23-run20.log` (Sonnet summaries, numbers from E rows; ~60 updates/s).

| Run | Build / setting | Finding |
|---|---|---|
| 16 | 1.10.91, hfStep 25, hfWin 4, hfFade 3 | Window opened 131 times (7 updates); chest - hips <= 0.7 deg. Running outside the window: head tilt 46 deg p-p every 4 updates (stride); 16-21 deg jumps at the window end. User: the hips twist on their own under the held torso |
| 17 | 1.10.92 waistFull | Hips would twist up to 35 deg per turn (median 8.7) without the hold; running head tilt unchanged (48 deg p-p) |
| 18 | 1.10.94 arms (from Clavicle: Arm_1 hangs from it) / legs, hfBase 0.6 | Camera never wobbles; the drawn head swings 20-70 deg over ~25 updates after the stop clips Move_*_Ed_* -> hfStop (1.10.95) |
| 19 | 1.10.95 | Looking down while running: eye 12-20 cm sideways per stride (head roll 18-45 deg; eye on the head bone 1:1); level 4-9 cm. After a stop: head / eye ring ~21 updates period, x0.6 per period, starting 4-6 updates after the hold lets go. User test: headHold 0 removed it (in 1.10.95 that also switched the hold off) |
| 19b | live, user | spineHold 0 (1.10.97 default): "perfect"; hold 2 + let go 6 (1.10.98 defaults) |
| 20 | 1.10.98 | After one Goron sword slash: hs 71 -> 1, no window, head jumps 97 deg, chest swings. aimW (eased x0.8 per update after lock-on / ranged) stalled at a denormal > 0; every `aimW <= 0` check failed until a restart. 1.10.99 snaps it to 0 below 1e-3. A23 signed off |

Not done: the ring after the let-go (headHold vs head calm vs the game's stop clip) was not separated; accepted as is.
