// tune.inc (part of main.cpp, included there in this order; split 1.12.109): struct Tune: every tunable value and its
// default; the per-view / per-Link field tables
// live tuning: address logged as "fp tune @ 0x...", tools/tune.py writes it over the GDB stub (Hookshot: hsfp_tune.bin,
// rewritten from the running values at every start). 1.12.63 (phase 14d): the 69 fields nothing read any more removed;
// the order here = NAMES in tools/tune.py
struct Tune {
    u32 magic = 0x55545046;  // 'FPTU'
    float eyeUp = 0.05f;    // eyes from the Head bone, along its X (up the neck), m (0.05: user, 1.9.11)
    float eyeFwd = 0.09f;    // along its Y (face), m (0.08 sat over the chest when looking down)
    float turnSpeed = 0.06f; // rad per view at full right-stick deflection (negative flips the direction)
    float pitchSpeed = 0.04f; // same for up / down
    float stickDead = 0.15f; // stick deflection (0..1) below which a stick counts as resting
    float bodyRate = 12.0f;  // deg per movement update the body may turn at most
    float followMax = 3.0f;  // walking: view turn, deg per view, with the stick at the side (90 deg from up)
    float followCurve = 1.6f; // turn = followMax * (angle / 90)^curve: >1 = fine near up, fast further out
    float followEase = 0.25f; // per view: share of the change in turn speed taken (no snaps)
    float backAngle = 90.0f;  // deg: 1.10.75 back speed's cone, this wide around straight back (90 = 45 deg each side)
    float eyeY = 0.0f;       // extra eye height, m
    float hideHead = 0.0f;   // 1: head shrunk (also in his shadow); 0: drawn, the eye sits in front of the face so
                             // the camera sees almost none of it (back faces), the shadow keeps head + hat
    float log = 0.0f;        // 1: log yaw values every 30 views, AS names, clips (1.10.45); 2: also the AS probe (ProbeAs, 1.10.40); 3: also bone yaws every view (spin); 4: turn trace (Trace); 5: as 1 + cutscene bone rows (CutLog, 1.12.11)
    float headLook = 1.0f;   // 1: neck + head turn toward the view (bone rotation before the skeleton calc)
    float headYaw = 70.0f;   // deg: most the head turns sideways from his facing (the body turns past bodyTurn)
    float headUp = 85.0f;    // deg up (exaggerated past the game's: the upper torso leans back, see spineShare)
    float headDown = 40.0f;  // deg down
    float neckShare = 0.4f;  // part of the turn done by the neck, the rest by the head
    float spineShare = 0.35f; // part of the up / down turn done by the upper torso (Spine_2) before neck + head
    float headSmooth = 0.3f; // per movement update: share of the target turn taken
    float alignDelay = 1.3f; // s after a right-stick view move before the side zones follow again
    float alignFade = 1.0f;  // s over which that follow fades back in
    float hideHair = 1.0f;   // 1: head shrunk -> all hair, cap, feather shrunk too; head drawn -> only the front set
                             // (bangs, side hair, hat fringe, eyebrows, eyelids) that shows when looking up
    float fov = 70.0f;       // vertical field of view in first person, deg (0: the game's, 50)
    float nearClip = 0.01f;  // near plane in first person, m (0: the game's, 0.1); 0.04 user 1.9.17 (cap / fringe / earrings in turns); <0.075 needs faceShadow
    float headFollow = 1.0f; // 1: rolls, flips, ragdoll (lower spine tilted): the view turns with his Head bone (0..1: that share)
    float faceTilt = 0.0f;   // deg: view pitch relative to the Head bone's face axis (+ up)
    float nearUp = 0.25f;    // near plane looking straight up, m (nearClip = level): cuts the hair / hat above
    float nearDown = 0.04f;  // near plane looking straight down, m: keeps chest and legs
    float revEase = 0.3f;    // per movement update: share of the drawn turn's change taken (no snaps)
    float blendFrom = 45.0f; // deg stick angle from up where the drawn body starts turning from the walk direction
    float blendTo = 135.0f;  // ... to the view (backwards walk); halfway (side) he strafes facing the view
    float moveDead = 0.05f;  // left stick deflection above which he counts as walking (or his speed > 0.3 m/s)
    // head follow's "upright": the Spine_1-local vector that is world up when he stands (logged as "spine up" at R3).
    // All 0: taken from his pose at R3 as before 1.9.4 (wrong if he lies then, e.g. ragdolled: head follow stays on)
    float upX = 0.995f, upY = -0.1f, upZ = 0.0043f;  // measured standing, 1.9.4
    // walking: the view pitch drifts back to pitchHome like the side follow: speed = pitchMax * (off / 90)^followCurve,
    // eased by followEase, paused by alignDelay / alignFade after a right-stick move
    float pitchHome = 0.0f;  // deg (+ up)
    float pitchMax = 1.5f;   // deg per view at 90 deg off (0: off)
    float turnEase = 0.25f;  // per view: share of the right stick's turn speed change taken (eases in / out; 1 = instant)
    // eye position: his body (physics position, smooth) + the eye's offset from it in his body frame, as a slow average
    // (posture, lean). 1:1 on the head in rolls, flips, spin (head follow)
    float bobSlow = 1.0f;    // per view: share the average moves toward the eye (1: on his head, 1.10.3 user; lower = steadier, lags)
    // his meshes drawn only into the shadow while first person is on (the game's per-shape "depth shadow only" flag):
    // not in our view, still in his shadow. Lets nearClip go down to ~0.01 without his own face showing
    float faceShadow = 1.0f; // face, eyes, brows, lashes, lids, teeth
    float hoodShadow = 1.0f; // feather, hair (meshes, not the hair bones of hideHair). Cap, earrings, fringe share meshes
                             // with tunic / belts (Hood_A/B, Belt_*): not separable by material, see README
    float headItem = 1.0f;   // 1: what he wears in the head slot (masks, Lens of Truth) shadow only too
    // log=4 trace: a dump also starts when his real facing jumps more than this between two movement updates (deg; 0:
    // only on the start of a backwards walk, as before 1.9.12)
    float trJump = 8.0f;
    float eyeSlowH = 1.0f;   // per view: share the horizontal average moves toward the eye (1: on his head, 1.10.3 user)
    // 1.10.4 (user): ZL keeps the view (and with it his head) within zlYaw of his facing; walking, the view's turn
    // toward the walk direction grows with the stick angle up to followTo deg (90 = side, 180 = straight back), then
    // fades out to 0 at straight back
    float zlYaw = 45.0f;
    float followTo = 110.0f;  // 110 user (1.10.9)
    // 1.10.5 (user): ZL also keeps the view pitch within zlUp deg above / zlDown deg below level (up also within the head's reach; 1.10.31: down not)
    float zlUp = 40.0f;
    float zlDown = 80.0f;  // 1.10.32 (user): 80 (was 40)
    // 1.10.6: walking, stick more than snapAngle deg off his real facing: his real facing is set to the walk direction
    // at once, so the game plays no turn / skid animation (its spine + head twist inside the root we hold). 0: off
    float snapTurn = 0.0f;   // 1.10.80: off by default (rootHold holds the drawn body; snaps fought the game, A23 runs 1-2)
    float snapAngle = 90.0f;
    // 1.10.7 (user: the view still turned with the stick far back): the walk follow fades out from followTo to 0 at
    // followBack deg stick angle (was 180), none beyond
    float followBack = 150.0f;
    // 1.10.15 (A9): Z-target / talk / sign / chest: the view eases toward the game camera's target (share per view) on
    // entry and again after focusDelay s without the right stick; the stick looks around it within zlYaw / zlUp / zlDown
    // 1.10.18: focus pitch = the game camera's pitch (it frames the Z-target, follows its jumps) + focusPitch deg;
    // focusGame 0: pitchHome instead
    float focusPitch = 0.0f;
    float focusGame = 1.0f;
    // 1.10.22 (user): the walk follow starts moveDelay s after he starts walking, then fades in over alignFade s
    float moveDelay = 1.5f;
    // 1.10.23 (A7): with a ranged item out the view shows the game's aim (its camera, which the shot follows): the
    // right stick moves the game's aim, the game turns him. 0: our free look as before
    float aimGame = 1.0f;
    // 1.10.28: the game's player camera (yaw P+0x1a4 / pitch P+0x18c, deg) is set to our view at each of its updates,
    // so it never trails behind him and aiming starts where we look (no swing). Not while the game drives the camera:
    // ranged aim (aimGame), Z-target / talk focus, ZL, face-locked. 0: off
    float camSync = 1.0f;
    // 1.10.29: LockOn* without ZL held counts as ranged aim (aiming while walking starts in LockOnMove). 0: off
    float aimLock = 1.0f;
    // 1.10.33 (user: walking backwards, a short LockOnWait turned his drawn body ~320 deg round and back): in held states
    // (not ranged aim) the drawn body turns to his real facing only after the state lasted heldDelay s. 0: at once
    float heldDelay = 0.3f;
    // 1.10.58 (phase 9 step 2): re-centering per situation (menu "Re-centering", settings [recenter]). After aiming:
    // after aimRcWait s without the right stick (and since the aim ended) the view eases to his facing, the pitch to
    // pitchHome scaled by aimRcLevel (0..1); speed = share of the gap per view (0: off); smooth = how slowly that speed
    // changes (0: at once). Z-target: focusDelay / focusEase + focusSmooth / focusLevel. Every re-center (walking too)
    // moves at most rcCap deg per view. (1.12.110: the situations' values are OldRc in rules.inc, read from old files only)
    float rcCap = 5.0f;
    // 1.10.60 (user: turning once vs again, both optional): per situation, Start = turn when it begins (and keep on it
    // until you look away), Again = turn back after you looked away and the wait ran out. Talking / signs (Evt*) get
    // their own values (were Z-target's, start only). Walking: walkAgain 0 = after a look the follow waits for his next walk
    float walkAgain = 1.0f;
    // 1.10.75 (phase 9 step 6): share of the left stick's push the game gets. backSpeed: in first person (not ZL /
    // Z-target) with the stick inside the backAngle cone around straight back, fading to full at the side (90 deg);
    // walkSpeed: while the walk binding is on (first person on or off). 1 = unchanged. Hookshot builds (npad hook)
    float backSpeed = 1.0f;
    float walkSpeed = 0.5f;
    // 1.10.77 (phase 10): shield blend sign per axis (the game's ratio vs our left / up; -1 if the shield goes the wrong
    // way); poseLog 1: every 30 updates while aiming or guarding, the blackboard values and item bones (diagnostic)
    float shieldSignLR = 1.0f, shieldSignUD = 1.0f;
    float poseLog = 0.0f;
    // 1.10.80 (phase 11, A23): rootHold 1 = the root bone's world yaw is held at our drawn yaw D + rootK, whatever turns
    // it (the turn-around clip's own root yaw or a model yaw apart from his facing); 0 = D - f added on top (as before).
    // rootK: the root's x axis yaw against his facing in a plain walk / stand (deg; trace runs 1-3: about 84-90)
    float rootHold = 1.0f;
    float rootK = 90.0f;
    // 1.10.86 (A23 diagnostic): rootHold compensates a model yaw this many facing steps ahead (the step his
    // facing took this update; 1 = one update ahead, -1 = one behind, 0 = as before). If the picture is drawn with a
    // facing from another update than the one we compensate for, the body shows the game's turn step (30-40 deg)
    float holdLead = 0.0f;
    // 1.10.89 (A23 run 12): headFull = share of the head's whole rotation (yaw, pitch, tilt) held on the view: while
    // calm (standing, his facing still) the head's rotation in the view frame (view yaw + our pitch) is taken as is;
    // otherwise the head is turned onto that frame times the calm rotation, in the same update (the turn-around clip
    // nodded / tilted it about 40 deg with the yaw held). 0 = yaw only
    float headFull = 1.0f;   // 1.10.90: on by default (in the turn window only)
    // 1.10.90 (run 13: held all the time the head looked static): headFull only in a turn window: from a backwards
    // start or a facing step > hfStep deg until hfWin updates after the last one, then faded out over hfFade updates;
    // outside it the head is the animation's and its rotation in the view frame is taken every update
    float hfWin = 2.0f;    // 1.10.98: 2 (user; 1.10.95: 4, before 12)
    float hfFade = 6.0f;   // 1.10.98: 6 (user)
    float hfStep = 25.0f;  // 1.10.95: 25 (the turn-around's steps are 28-40, running turns <= 10; was 2)
    // 1.10.91 (run 14: in the turn the upper body leaned and swung the eye 12 cm sideways against the hips, head
    // rotation held): chainFull = share of the full rotation hold (as headFull, same window) for the spine and neck
    // bones too (frame: the drawn yaw for the spine, the view frame for the neck); 0 = head only
    float chainFull = 1.0f;
    // 1.10.92 (user, run 16: in the turn-around the hips twist on their own under the held torso): waistFull = share
    // of the same window's full rotation hold for Waist (hips, both legs hang from it; frame: the drawn yaw); 0 = off
    float waistFull = 1.0f;
    // 1.10.93 (user: also the arms and legs, to set to taste): armFull / legFull = share of the window's full rotation
    // hold for Clavicle, Arm_1, Arm_2, Wrist (both sides; 1.10.94: from the clavicle, Arm_1 hangs from it; not while guarding / aim-edited) and Leg_1, Leg_2, Ankle, Toe (frame: drawn yaw)
    float armFull = 1.0f;
    float legFull = 1.0f;
    // 1.10.93 (runs 16-17: running tilts the head 48 deg side to side every stride, outside the window): hfBase = share
    // of the head / neck hold all the time; outside the window their calm rotation follows the animation's by hfCalm
    // of the gap per update (so the stride's swing is held, slow changes come through)
    float hfBase = 0.6f;
    float hfCalm = 0.15f;
    // 1.10.95 (run 18: the run / walk stop clips Move_*_Ed_* swing the head 20-70 deg over ~25 updates while he
    // stands still): hfStop 1 = a stop (stick back to rest) opens the same window
    float hfStop = 1.0f;
    // 1.11.1 (phase 12) rollMode: 0 Turn to stick (the roll's camera as its group: Rolls, flips, side hops), 1 Keep view
    // (AS Rolling: our view stays, the drawn body takes the walking rule, so a roll back is drawn facing the view)
    float rollMode = 0.0f;
    // rollGrace s: after the roll button (rollBtn: npad bits, A = 1) goes down with the stick out, and while AS Rolling
    // plays, the game gets the full stick push (walk / back speed off), so he can roll from a slow walk
    float rollGrace = 0.3f;
    float rollBtn = 1.0f;
    // 1.11.1 walkEase s: a walk start eases the drawn body from the view's direction to the walk direction (0 = off)
    float walkEase = 0.4f;
    // 1.11.2 (user): a roll's / back flip's head follow ends by his chest, not when the game leaves the state (a roll
    // that ends standing plays ~1 s more of its stand-up). 1.11.5 (user): the chest's angle on a full circle in the
    // plane of his facing: 0 forward, 90 up, 180 back (upside down), 270 down; the follow ends when the chest passes
    // this angle during the roll / flip (a flip runs 90 -> 180 -> 270, a roll 270 -> 180 -> 90), so a lean at the start
    // (ZL guard) can't set it off. Chest = the Spine_1 axis that points along his drawn facing while he stands upright.
    // 1.11.6 (user, tuned in the menu): roll 30, flip 270, fixed (menu rows and settings keys dropped; tune.py still sets them)
    float rollCut = 30.0f;
    float flipCut = 270.0f;
    // 1.12.1 (phase 13, user) walking body turn: the drawn body on the walk axis, at most bodyPeak deg from the view
    // (the neck's reach): stick in the front half = walking forward (body = walk direction), back half = walking
    // backwards (body = walk direction + 180); the switch at the side has bodyHyst deg of hysteresis and the body swings
    // across at bodySwing deg/s. (The two older rules, bodyMap 0 / 1, removed 1.12.108)
    float bodyPeak = 70.0f;  // deg
    float bodySwing = 360.0f;  // 1.12.1 deg/s: most the body's offset from the view changes (the swing at the side)
    float bodyHyst = 10.0f;    // 1.12.1 deg past the side before forward / backwards switches
    // 1.12.1 (user): an On tick per re-centering situation (0 = that situation never moves the view)
    float rcWalkOn = 1.0f;  // (the situations' own ticks and values: OldRc in rules.inc since 1.12.110, old files only)
    // 1.12.1 (user): after getting up from a ragdoll / big hit (DamageL / SlippingDown, then the get-up): the view turns
    // to where he faces, as after aiming
    // 1.12.3 (phase 2, user): 1 = the head parts split off the tunic by tools/head_split.py (materials Mt_*_Head: cap,
    // fringe, hat string, earrings) shadow only in first person; with Watch from behind on, 1 also hides face, hair and
    // head item there (to see from outside what first person hides). Saved as [look] hide_head_parts
    float capShadow = 1.0f;
    // 1.12.5 (menu rework): Watch from behind's "Show what first person hides" (Debug tab; was capShadow's second job).
    // 1 = face, hair, head item and the split head parts hidden while watching, as in first person. Not saved
    float watchHide = 0.0f;
    // 1.12.9 (open point 2026-11-18): the ragdoll / big hit doesn't turn his facing, so the stand-up played toward the
    // pre-fall facing and Keep head's view kept that. 1 = when the get-up (DamageLStand*) starts after SlippingDown /
    // DamageL, his facing turns to the view shown, so he gets up looking where you look. 0 = as 1.12.8
    float getupFace = 1.0f;
    // 1.12.9 (open point 2026-11-17): walk, jump and fall with the stick away from the view: in the air the game turns him
    // to the stick (Jump group follows his head); on landing the drawn body went back to the walk rule at bodyRate
    // (12 deg per update: a visible jump). s after the landing over which the drawn body eases from his facing to the
    // walk rule (smoothstep); 0 = as 1.12.8
    float landEase = 0.4f;
    // 1.12.32 (user: talk / Z-target / ZL sometimes centred only after ~1 s): any mouse or stick input, even a twitch of
    // the resting hand, dropped the turn on entry, which then waited ztarget_wait / talk_wait after the last look. Now
    // the entry turn ends only once the looks since entry add up to more than this, deg (0 = any input, as 1.12.31)
    float rcCancel = 3.0f;
    // 1.12.33 / 1.12.35 (user: the walk re-center turned the view, but body and head stayed at the stick's angle to
    // it): 1 = while the walk re-center turns the view, the drawn body eases onto the view's direction over walkAlignEase
    // s (the head with it, it turns toward the view from the body) and stays there while it keeps turning; when it stops
    // (stick look, ZL, stop) the body eases back to the walk rule over the same time. His steering is the game's as before
    // (1.12.33's held walk direction removed: unreliable)
    float walkAlign = 1.0f, walkAlignEase = 0.5f;
    // 1.12.33 (user: walking backwards, ZL spun the view 180 deg to his facing): 1 = ZL pressed without a ranged item turns
    // his facing (and drawn body) to the view, so the lock-on starts where you look; a Z-target then turns him as before
    float zlFace = 1.0f;
    // 1.12.47 (user: looking up in first person, the synced third-person camera dives under him, hits the ground and
    // moves in, so the ground ahead leaves its view and the fog fades): camSync never writes a game camera pitch below
    // this (deg, + = eye above him looking down; 0 = level behind him at most). -85 = as before (follows our pitch fully)
    float camPitchMin = 25.0f;  // 1.12.49: -85 (full pitch) with camDist; 0 = 1.12.47's floor. 1.12.62 (14c): the user's tuned value, 25 (it looked better than 0)
    // 1.12.49 (user: bring the game camera close to the first-person eye, so it can follow our pitch and sees what we
    // see): camSync writes this distance (P+0x1c4, the log's dist; 0 = the game's own)
    float camDist = 2.05f;  // 1.12.62 (14c): the user's tuned value (was 0.5; the game resets it in its follow state 3, log core14c-zl)
    // 1.12.53: 1 = hopping / jumping with the aim clip in hand: no head follow, the drawn body stays on the aim
    float aimHopHold = 1.0f;
    // 1.12.57 (test) mouse aim, closed loop (Hookshot, aiming in first person): the mouse turns our aim yaw; a feedback
    // loop turns the error to his facing into the right stick X the game turns him with (findings/core-audit-2.md, B').
    // aimLoopSens deg per mouse count (also up / down: the aim's pitch store), aimLoopK stick per rad of error, aimLoopD
    // stick per rad/s of his turn rate, aimLoopDead deg, aimLoopSign +1 / -1 (stick > 0 turns him toward smaller yaw, so
    // a positive error needs -1)
    float aimLoop = 1.0f;
    float aimLoopSens = 0.08f;
    float aimLoopK = 6.0f;
    float aimLoopD = 0.03f;
    float aimLoopDead = 0.3f;
    float aimLoopSign = -1.0f;
    float aimLoopCam = 1.0f;   // 1.12.58: the loop measures the aim camera's yaw (1) or his facing (0, 1.12.57)
    float aimPitchLoop = 1.0f; // 1.12.69: hookshot (no aim pitch store): the mouse's up / down turns its camera through right stick Y
    float aimPitchSign = 1.0f; // 1.12.69: stick Y sign for aiming up
    // 1.12.70 debug (user: toggle each body edit on its own, Debug tab "Body edits"); 1 = on
    float bodyTurn = 1.0f;     // RootTurn: his drawn body turned to the view
    float itemPose = 1.0f;     // the aiming arm turn (armYaw / armPitch) and the item's own turn / shift
    float shieldPose = 1.0f;   // the shield arm's shift while guarding
    float aimHopEye = 1.0f;    // 1.12.72: a hop with the aim keeps the Aiming group's eye offset
    // menu v2 step 4 (General tab; headFollow is now 0..1 too: share of his head's motion the camera takes)
    float headBob = 1.0f;      // share of his steps' bob the body-anchored eye keeps (1 = as before, 0 = a calm average)
    float noRoll = 0.0f;       // 1 = the view shown never rolls (level horizon)
    // menu v2 step 6 (View tab): View = Third person: the camera tpDist m behind the view (along its back axis), tpHeight m
    // above and tpSide m to the right (- left) of our eye, field of view tpFov deg. aimToFp 1 = aiming (no ZL) goes to
    // first person in Original style and Third person. tpActorEye (A1 test, Hookshot): 1 = in third person the game's
    // camera actor and sound listener get the first-person eye, 0 = the camera behind him (as before)
    float tpDist = 2.5f, tpHeight = 0.6f, tpSide = 0.0f, tpFov = 50.0f;
    float aimToFp = 1.0f;
    float tpActorEye = 0.0f;  // 1.12.82: off by default (A1 no longer happens with it off: test pad run 2026-11-20)
    // menu v2 step 8 (View tab, third person): tpTilt deg (+ looks up); tpWall 1 = the camera moves in when the game's own
    // camera (asked for our distance) got less of it (the walking re-center in third person: tpRc);
    // tpLag 0..1 = the point the camera circles trails his eye (1 = 0.5 s)
    float tpTilt = 0.0f, tpWall = 1.0f, tpLag = 0.0f;
    // menu v2 step 7 (Movement tab, Features grid, FEAT below): fpBack 1 = stick back walks him backwards facing the view
    // (0: the drawn body takes the walk direction, no back speed); the Third person column of the grid
    float fpBack = 1.0f;
    float tpBack = 1.0f, tpHead = 1.0f, tpBody = 0.0f, tpRc = 1.0f, tpAim = 1.0f;
    // snap to target (Controls tab, [move] snap_to_target; docs/findings/snap-to-target.md): 1 = the game's own (attacks
    // turn him toward a nearby enemy), 0 = off: the game reads its AutoAimStartDist / AutoAimFromInputDirAngleRad as 0
    float snapTarget = 1.0f;
    // Debug "Third person camera" ([view] third_person_camera): 0 = ours (the mod's camera behind him), 1 = the game's
    // (View Third person: the mod draws no camera, its features run on the game camera's direction: GcOn, GcLook)
    float tpGame = 0.0f;
    // glides (General tab, [look] glide_start / glide_end %): the softness of every camera glide's start / end (Glide) and
    // of the re-centers' speed-up / slow-down (CoreRcStep); 0 = full speed at once / to the end. A custom setting may
    // override them (Prof gS / gE)
    float glideStart = 0.7f, glideEnd = 0.5f;
    // 1.12.87 (user): third person, the camera past his neck's reach (General "Past the neck", [look] head_past_neck):
    // 0 = his head stays turned at the limit, 1 = it eases back to forward, 2 = it turns to look at the camera
    float headPast = 1.0f;
    // 1.12.88 (user): walking, the drawn body catches up with a turn of the view over bodyLag s (a spring, soft start and
    // end; 0 = at once as before, revEase); walking backwards from backFrom deg of stick angle (0 = forward), forward
    // again below backFrom - bodyHyst (was: past 90 + / - bodyHyst, so a pure side step after backwards stayed backwards)
    float bodyLag = 0.3f, backFrom = 105.0f;
    // 1.12.97 (user: the game's camera as configurable as ours, View tab): with Third person camera = the game's, its
    // distance (m, 0 = its own), its view moved up (m) / right (m), turned up (deg) and its field of view (deg, 0 = its own)
    float gcDist = 0.0f, gcHeight = 0.0f, gcSide = 0.0f, gcTilt = 0.0f, gcFov = 0.0f;
    // 1.12.105 (user: third person's own settings, like a second preset): the camera behind him has its own look speed,
    // smoothing, head bob, camera shake, level horizon, glides and walk follow (VSPLIT below; General / Movement tab
    // "Settings for First person | Third person"). Same defaults as first person's
    float t3TurnSpeed = 0.06f, t3PitchSpeed = 0.04f, t3TurnEase = 0.25f, t3HeadBob = 1.0f, t3HeadFollow = 1.0f, t3NoRoll = 0.0f;
    float t3GlideStart = 0.7f, t3GlideEnd = 0.5f;
    float t3AlignDelay = 1.3f, t3AlignFade = 1.0f, t3FollowMax = 3.0f, t3FollowEase = 0.25f, t3PitchMax = 1.5f;
    // 1.12.105 (user: young / adult differ in height): the mod's third person camera for young Link (tpDist / tpHeight /
    // tpSide / tpTilt are adult Link's; TPAGE below)
    float tpDistY = 2.5f, tpHeightY = 0.6f, tpSideY = 0.0f, tpTiltY = 0.0f;
    // 1.12.106 (user: his neck breaks on fast camera turns): the most his head turn (neck + head toward the view) moves,
    // deg/s (0 = no limit; headSmooth still eases it). His facing's own turn is not limited (the head stays put in the world)
    float headRate = 360.0f;
    // 1.12.128 (user: the camera distance control's numbers in the Controls tab; were constants): zoomSpeed m/s at full
    // stick; zoomWheel 1 = the mouse wheel changes the distance, zoomNotch m per notch; zoomFp 1 = all the way in goes to
    // first person (and out of it again); zoomMin / zoomMax m; zoomStick = share of the right stick's way that starts it
    float zoomSpeed = 3.0f, zoomWheel = 1.0f, zoomNotch = 0.3f, zoomFp = 1.0f, zoomMin = 1.0f, zoomMax = 6.0f, zoomStick = 0.5f;
    // 1.12.137 (user: the walking re-center on the horse its own, "On horse" below "On ground"): the five view values of
    // the re-center while riding, first person / third person (VSPLIT_H below; TV picks them while s.riding). Same
    // defaults as on ground; a file's ground line sets these too (Setting.p2), its _horse line follows
    float hAlignDelay = 1.3f, hAlignFade = 1.0f, hFollowMax = 3.0f, hFollowEase = 0.25f, hPitchMax = 1.5f;
    float t3hAlignDelay = 1.3f, t3hAlignFade = 1.0f, t3hFollowMax = 3.0f, t3hFollowEase = 0.25f, t3hPitchMax = 1.5f;
    // 1.12.137 (user: a fake lean on the horse). 1.12.144 (user): Look into turns: riding, the view's target is his facing
    // + the stick's side share x leanYaw deg (first person / third person; 0 = off), CoreFree. leanEase: not used any more
    float leanYaw = 45.0f, t3LeanYaw = 0.0f, leanEase = 0.4f;
    // 1.12.139 (user: the view's speed jumps at a mode change): carry = share of the view's speed difference between the
    // old and the new mode that is carried through the change (0 = off), carryTau s = how fast the extra speed brakes out,
    // carryMax deg/s = the most it adds. Debug (tools/tune.py), no menu row
    float carry = 1.0f, carryTau = 0.08f, carryMax = 360.0f;
    // 1.12.140 (user: the view swung back to a world direction now behind him; head and view on two curves): backBody = Look
    // back out of a head-led action ends at the same angle from his body as before it (0 = the old world direction);
    // headClock = in an action with the animation's own head, his head turn follows the action's glide (in / out) like the
    // view (0 = the old easing). Debug (tools/tune.py), no menu row
    float backBody = 1.0f, headClock = 1.0f;
    // 1.12.141 (user: up to three walk speeds, the Walk button steps through them): walkSpeed2 / walkSpeed3 as walkSpeed,
    // 0 = not added (the menu's "+ Add a walk speed"). Tap / Double tap: off -> walkSpeed -> 2 -> 3 -> off; Hold: walkSpeed.
    // 1.12.159 / 1.12.164: off -> walkSpeed -> walkSpeed2 -> off; walkSpeed3 unused
    float walkSpeed2 = 0.0f, walkSpeed3 = 0.0f;
    // 1.12.143 / 1.12.144 (user: on the horse the view did not stick to where he rides): riding, the view follows its
    // target (CoreFree) with his own turn rate + a spring of rideLock 1/s per Turn speed unit on the gap (Turn speed 3 =
    // 6/s). rideFace 1 = his heading is his body's facing (0 = where he moves, eased). Debug (tools/tune.py), no menu row
    float rideLock = 2.0f, rideFace = 1.0f;
    // 1.12.146 (user: on the horse the view sped up at once, should start slowly as the other glides): the horse follow's
    // speed rises from 0 over the view's Start softness (as a re-center: SoftOf x 0.8 s to its speed), slowing down
    // follows the spring at once. rideSoft 0 = the old (full speed at once). Debug (tools/tune.py), no menu row
    float rideSoft = 1.0f;
    // 1.12.151 (user: shots land a little left / up of the crosshair): mouse aim only (the loop): the shot goes this many
    // deg right (aimShotRight) / up (aimShotUp) of where you look; the view stays where you look (the game's aim camera
    // and pitch store get the offset, the view takes it back out). Menu: Controls > Mouse (Advanced)
    float aimShotRight = 0.0f, aimShotUp = 0.0f;
    // 1.12.166 (user: the invert in the mod itself, not the port's options): 1 = the right stick's Y (invertY) / X (invertX)
    // and the mouse's turn the other way, for every camera: flipped where the game reads the pad (npad hooks) and where the
    // port's mouse camera takes its counts (D_take, Hookshot); our view flips its own raw reads the same (OurView).
    // Menu: Controls > Sticks
    float invertY = 0.0f, invertX = 0.0f;
    // (user 2026-11-25: the third person camera on the horse its own) tpHorse 1 = while he rides (s.riding) the camera
    // behind him takes tpDistH / tpHeightH / tpSideH / tpTiltH (adult; *HY young Link's) and tpLagH instead of the values
    // on the ground, glided in and out (camera.inc TpUse); 0 = the same as on the ground (default). Same defaults as those
    float tpHorse = 0.0f, tpDistH = 2.5f, tpHeightH = 0.6f, tpSideH = 0.0f, tpTiltH = 0.0f, tpLagH = 0.0f;
    float tpDistHY = 2.5f, tpHeightHY = 0.6f, tpSideHY = 0.0f, tpTiltHY = 0.0f;
    float aimFlag = 1.0f;      // 1.12.188: the aim (and Aiming goes to first person) follows the game's IsAiming bool; 0 = the states / clips as before
    float swFreeze = 1.0f;     // 1.12.190: a switch in glides from the game's camera and fov as they were when it started (moved with him); 0 = from the live ones
    float aimSpeed = 1.0f;     // 1.12.191 (GameBanana request): right stick (and mouse) turn while aiming, share of the normal (0.1..1; 2026-12-06: capped, a stick cannot go past full)
    // GameBanana feedback 2026-12-06 (re-center too slow, "make it the speed of Z-targeting"): the re-center button with
    // the mod's view on turns the view behind him in this many seconds whatever the angle (was 120 deg/s, rcCap per view:
    // ~1.5 s for a turn around). 0.25 s ~ the ZL swing (the game's camera: ZL alone state 2 after 0.25 s; ours: ZL turns
    // him to the view at once, the pitch eases in ~0.25 s). 0 = at once
    float rcBtnTime = 0.25f;
} g_tune;
inline float ZoomMin() { return fminf(fmaxf(g_tune.zoomMin, 1.f), 3.f); }
inline float ZoomMax() { return fminf(fmaxf(g_tune.zoomMax, 3.f), 6.f); }
inline float ZoomStickAt() { return fminf(fmaxf(g_tune.zoomStick, 0.2f), 0.9f); }

// 1.12.105: per value [first person, third person]; TV(i) = the value for the view shown (blended over the glide)
enum { V_TURN, V_PITCH, V_EASE, V_BOB, V_SHAKE, V_NOROLL, V_GS, V_GE, V_WWAIT, V_WFADE, V_WSPEED, V_WSMOOTH, V_WLEVEL, V_LEAN, V_N };
float Tune::* const VSPLIT[V_N][2] = {
    {&Tune::turnSpeed, &Tune::t3TurnSpeed}, {&Tune::pitchSpeed, &Tune::t3PitchSpeed}, {&Tune::turnEase, &Tune::t3TurnEase},
    {&Tune::headBob, &Tune::t3HeadBob}, {&Tune::headFollow, &Tune::t3HeadFollow}, {&Tune::noRoll, &Tune::t3NoRoll},
    {&Tune::glideStart, &Tune::t3GlideStart}, {&Tune::glideEnd, &Tune::t3GlideEnd},
    {&Tune::alignDelay, &Tune::t3AlignDelay}, {&Tune::alignFade, &Tune::t3AlignFade}, {&Tune::followMax, &Tune::t3FollowMax},
    {&Tune::followEase, &Tune::t3FollowEase}, {&Tune::pitchMax, &Tune::t3PitchMax}, {&Tune::leanYaw, &Tune::t3LeanYaw}};
// 1.12.137: V_WWAIT .. V_WLEVEL on the horse
float Tune::* const VSPLIT_H[V_WLEVEL - V_WWAIT + 1][2] = {
    {&Tune::hAlignDelay, &Tune::t3hAlignDelay}, {&Tune::hAlignFade, &Tune::t3hAlignFade}, {&Tune::hFollowMax, &Tune::t3hFollowMax},
    {&Tune::hFollowEase, &Tune::t3hFollowEase}, {&Tune::hPitchMax, &Tune::t3hPitchMax}};
float TV(int i);  // below the state s
// the third person camera per age: [field][AGE_YOUNG, AGE_ADULT]
enum { TA_DIST, TA_HEIGHT, TA_SIDE, TA_TILT, TA_N };
float Tune::* const TPAGE[TA_N][2] = {{&Tune::tpDistY, &Tune::tpDist}, {&Tune::tpHeightY, &Tune::tpHeight},
    {&Tune::tpSideY, &Tune::tpSide}, {&Tune::tpTiltY, &Tune::tpTilt}};
const char* const TPAGE_KEY[TA_N] = {"third_person_dist", "third_person_height", "third_person_side", "third_person_tilt"};
float& TpA(int f);  // the playing age's (below g_age)
