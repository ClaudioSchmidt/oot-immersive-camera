// state.inc (part of main.cpp, included there in this order; split 1.12.109): camera modes, an action's camera profile
// (Prof), glide curve, re-center lines (RcProf), the mod's state (s)
// how the view follows his head in one action
enum { M_OFF, M_FULL, M_ADD };       // off; full: the view on his face; add: his head's turn since the start added to ours
enum { X_RETURN, X_KEEP };           // exit: back to our view / our view takes where it looks
enum { L_FREE, L_NECK, L_LOCK };     // full: right stick around his face: free / within the ZL neck reach / none
enum { E_HEAD, E_BODY };             // eye on his head's own eye point / the body-anchored eye
// enum { OG_SAME, OG_ENDS, OG_STAYS };  // 1.12.131: the old "In Original style" values (dropped, user)
enum { OG_MOD, OG_GAME };            // 1.12.131 (user): per action: the mod's view / the game's camera while it plays
enum { ST_AUTO, ST_YOU, ST_GAME };        // 1.12.138: per action: Steering (Auto = HeldState decides)
enum { HT_VIEW, HT_ANIM };           // 1.12.106: his head turns to the view / plays as animated (our turn fades out)  // menu v2 step 5: Original style: its action type's end tick / ends / stays first person
// 1.10.53: young / adult Link; g_age = the one playing now, from his skeleton (UpdateModel)
enum { AGE_YOUNG, AGE_ADULT };
const char* const AGE_WORD[2] = {"young", "adult"};
volatile int g_age;
// per material of one model: kind 1 face, 2 hood / hair, 3 split head part; the game's bit 1, ours (-1 none)
struct Shapes { uintptr_t model; int count; u8 kind[64]; s8 orig[64], set[64]; };

struct Prof {
    float yaw, pitch, roll;  // add: share 0..1 of his head's turn per axis of his body frame (left/right, nod, tilt)
    float max;               // add: deg, soft limit per axis (0 = none)
    float in, out;           // s: fade in / glide back
    float up, fwd, side;     // cm: camera offset in his drawn frame (1.10.51: cm, was m)
    float calm;              // 0..1: his head's movement filtered (0 = raw, 1 = calmest; 1.10.51, was smooth = 1 - calm)
    float tilt, turn;        // deg: extra view tilt (+ up) / turn (+ left) during the action (1.10.51)
    float lean;              // 0..1: share of spineShare (Spine_2 takes part of the view's pitch; 1.12.13, cutscenes 0)
    u8 mode, exit, look, eye;
    u8 og;                   // 1.12.131: OG_MOD / OG_GAME (Game's camera); was menu v2 step 5's In Original style
    u8 head = 0;             // 1.12.106 (user: neck breaks in rolls with Camera Normal): HT_*, his head with Follows his head: No
    float gS = -1, gE = -1;  // 0..1: start / end softness of its glides and re-center; < 0 = the General tab's (SoftOf)
    // 1.12.121 (user: neck ranges per action): deg, its Neck range sideways / up / down (Look limit Neck range only);
    // < 0 = the base one (NeckBase: head turn limits and the ZL cone)
    float nY = -1, nU = -1, nD = -1;
    u8 steer = 0;            // 1.12.138: ST_AUTO / ST_YOU / ST_GAME, who turns him in this action (s.held)
    // 1.12.155 (user: four neck sliders): nY is the left side now (file neck_left, old neck_side = both sides), nR the
    // right side (neck_right); < 0 = the base one
    float nR = -1;
};
// 0..1 softness: an own value, else the General tab's (end: the end softness)
float SoftOf(float own, bool end) { return fminf(own >= 0 ? own : end ? TV(V_GE) : TV(V_GS), 1.f); }
// the glide curve: share of the way 0..1 after share t of the time, a / b = start / end softness 0..1. A cubic Bezier
// easing as CSS cubic-bezier(0.75 a, 0, 1 - 0.75 b, 1): monotonic, continuous, 0 -> 0, 1 -> 1; a 0 = full speed at once,
// a > 0 = speed 0 at the start, longer slow for more (b likewise at the end). 0 / 0 = even, 0.44 / 0.44 = smoothstep
// (the old Smooth); 1 / 1 at most 4x the even speed in the middle (the 0.75 keeps it finite). y(u) = smoothstep(u),
// x(u) the Bezier's time: u solved by bisection (x is monotonic for these control points)
float GlideX(float u, float a, float b) {
    float x1 = 0.75f * fminf(fmaxf(a, 0.f), 1.f), x2 = 1 - 0.75f * fminf(fmaxf(b, 0.f), 1.f);
    return (((1 + 3 * x1 - 3 * x2) * u + (3 * x2 - 6 * x1)) * u + 3 * x1) * u;
}
float Glide(float t, float a, float b) {
    t = fminf(fmaxf(t, 0.f), 1.f);
    float lo = 0, hi = 1;
    for (int i = 0; i < 20; i++) { float m = (lo + hi) * 0.5f; if (GlideX(m, a, b) < t) lo = m; else hi = m; }
    float u = (lo + hi) * 0.5f;
    return u * u * (3 - 2 * u);
}
// its inverse: the time share t at which Glide(t, a, b) = y (a glide turned around keeps its place)
float GlideInv(float y, float a, float b) {
    float u = 0.5f - sinf(asinf(1 - 2 * fminf(fmaxf(y, 0.f), 1.f)) / 3);
    return GlideX(u, a, b);
}
// the same with an own softness (< 0 = General)
float GlideP(float t, float gS, float gE) { return Glide(t, SoftOf(gS, false), SoftOf(gE, true)); }
// log (log >= 1): the glide / re-center that runs this view, one line per view (CoreLook's end): the highest prio wins
struct GlideLogT { const char* kind; float el, pr; int prio; } g_glLog;
void GlideNote(const char* kind, float el, float pr, int prio) { if (prio > g_glLog.prio) g_glLog = GlideLogT{kind, el, pr, prio}; }
// 1.12.8 re-centering per entry (see RC_EF below). smooth: no longer used (the softness below shapes the speed)
// gS / gE: the softness of the custom setting it came from (Prof gS / gE; < 0 = General), not file lines
struct RcProf { float on, when, start, again, wait, speed, smooth, level; float gS = -1, gE = -1; };
enum { RE_ON, RE_WHEN, RE_START, RE_AGAIN, RE_WAIT, RE_SPEED, RE_SMOOTH, RE_LEVEL, RE_N };
constexpr RcProf RC_EDEF = {1, 0, 1, 0, 0.5f, 0.10f, 0.3f, 1.f};

struct {
    bool on;
    volatile u32 moves;     // Link's movement updates
    u32 movesSeen, stale;
    bool lookOk; float look, pitch;  // our view yaw (atan2(x, z) of the view direction) and pitch, rad
    bool moving, back;      // left stick out of its rest / pointing backwards
    bool zl;                // the player holds ZL: the game's own targeting, we don't turn anything
    bool ocarina;           // AS DemoOcarina: standing, the view kept within zlYaw / zlUp / zlDown like ZL
    bool crawl;             // AS CrouchLockOnMove / Crouch / CrouchLockOnMoveEnd (crawlspace): same view limits (1.10.12)
    bool focus;             // AS LockOn* / Evt* / chest / item get (A9)
    bool evt;               // AS Evt* (talk, sign, item show): focus eases in once on entry, no re-center (1.10.32)
    float aimW;             // share of the aiming eye offset (0..1, eased)
    bool toggled;           // 1.10.63: the first person button's on / off (View First person, Original style, Game's own camera)
    float fpW;              // 1.10.63: progress 0 = the game's camera, 1 = ours (linear; switch in / out time)
    float camW;             // 1.10.65: fpW through the curve: the weight the camera, fov and head hiding use
    float lastOurs[12];     // our last view matrix, blended from when first person ends
    bool lastOk; u64 blendTick;
    // 1.12.80 (OG glide): his position when lastOurs was taken (the glide out moves its eye with him); the switch under
    // way (1 in, -1 out, 0 none), its start and cause (an Original style exit, from OnActor); the game camera's own
    // pitch / yaw / distance at the switch in (CoreSyncOut blends from them to ours with the glide)
    float lastLink[3]; bool lastLinkOk;
    float swGame[12], swLink[3], swFov; bool swGameOk, swFovOk;
    u8 gcShown, gcShownWas;  // 1.12.193: what the last views showed of the game's camera: 2 GcView full (its Distance / height / side / tilt), 1 its distance only, 0 raw  // 1.12.190: the game's camera / fov frozen at a switch in (with his position then)
    s8 swDir; u64 swTick; char swWhy[48];
    bool syncCap; float syncP0, syncY0, syncD0;
    // 1.12.177: the sync pauses while the game camera re-centers / Z-targets (state not 3 / 4) and glides back over
    // SYNC_RESUME s from where the game left it (syncResT: the tick it resumed); rcBtn: the re-center button asked for
    // our own re-center (our view on), CoreFree runs it
    bool syncPaused, rcBtn; u64 syncResT;
    float rcBtnEl;  // (2026-12-06) seconds the button's re-center has run (Re-center time: rcBtnTime)
    // 1.12.178: the backflip's start offset of his head from his body (taken out of the glued view so the flip goes
    // straight over)
    bool flipCap; float qFlipOff[4];
    bool outOk; float outY, outP;  // 1.12.92: the view shown when first person ended (game camera yaw / pitch, deg)
    bool talkHold; float talkHoldYaw;  // 1.12.93: a talk whose start flipped his facing (shop): the facing before it
    // menu v2 step 6, View Third person: the button's first person there (not saved), the glide to the camera behind him
    // (linear / through the glide shape: 1 behind, 0 at his eyes), the eye's shift this view (world, m) and whether it ran
    bool tpOn, tpWas;  /* 1.12.147: tpFp gone (s.toggled) */ float tpLin, tpW, tpOff[3];
    float tpBack[3];  // 1.12.113: tpOff without side, height and lag (straight behind the look): HeadTurn's reference
    // menu v2 step 8: the wall factor (share of the offset kept), the lagged eye, the game camera's state and since when
    float tpK, tpLagEye[3]; bool tpLagOk; u32 tpSt; u64 tpStT, tpTick;
    float gMat[12]; bool gMatOk;  // 1.12.96: the game's own view this frame (its hidden camera after its wall check)
    float eyeAt[3]; u32 eyeView;  // 1.12.173 (view check): his eye point this view before the third person offset; s.views then
    bool airAim; s8 clipItem; float itemW;
    s8 heldItem, heldPose; float heldW;  // 1.12.77 (step 3): the item in his hand (ITEMS, -1 none), the one whose hold pose shows / eases out, its weight
    // (airAim / clipItem, 1.12.49: aim clip in his hand during a jump / side step (no aim state yet), its item)
    bool apOn; float apPit, apFace; u64 apTick, apStuck;  // 1.12.69 hookshot pitch loop: on, our aim pitch (rad, + up), the camera pitch last view, its tick, since when the camera stopped at full stick
    bool apDone;  // 1.12.198: the start-only loop (no mouse take: ReKarina) brought the camera to your look this aim
    uintptr_t aimBb; s32 aimIdx; volatile bool isAim; bool isAimLog;  // 1.12.188: the game's blackboard bool IsAiming (its blackboard, index, value, last logged)
    bool aimAir;            // 1.10.64: jumped out of an aim: still aiming for the first person mode switch
    bool ranged;            // a ranged item is out (Bow* / Hookshot* / HoldItem / Boomerang*, kept through LockOn*) (1.10.20)
    bool aimFired;          // 1.12.176: the aim's shot / throw / catch clip played; the pose after it (LockOnWait + Pose_*_Caution) is no aim
    bool cut;               // 1.12.16 a cutscene state now (CutsceneState): the crosshair dot hides
    bool held;              // AS where the game holds him on the spot or turns him (Z-target, talk, chest, ...): no walk follow (1.10.13)
    // 1.12.78: on the horse (RideStep): riding, riding and moving, his speed (m/s, eased), where he moves (rad, as look),
    // that direction known; the eased move direction (x, z)
    bool riding, rideMove, rideDirOk; float rideSpd, rideYaw, rideVx, rideVz;
    float ls;              // left stick deflection
    float sa, bw;           // left stick angle from up (rad, + right); blend 0 walk-dir facing .. 1 view facing
    bool drawOk; float drawYaw;       // drawn facing (eased), rad
    bool tgtOk; float tgtYaw;         // 1.12.107: where the drawn body is heading this update (RootTurn's target, rad)
    bool rolling;                                 // 1.11.1: AS Rolling
    bool flip;                                    // 1.11.2: AS BackFlip
    bool hfCut, cutUpright;                       // 1.11.2: roll / flip head follow ended by the chest (rollCut / flipCut)
    float chestAng, rfStart, rfTurn, cutDeg;      // 1.11.5: chest angle now (0..360), this roll / flip's start and turn, where it cut (menu)
    bool rfWas, rfAny;
    int chestAx; float chestSign, chestY;         // 1.11.2: Spine_1 axis 1 y / 2 z (x cross y) along his facing, its sign
    u64 walkTick;                                 // 1.11.1: walk start (walkEase)
    bool settle, wasMoving;                      // stopped while drawn turned: drawn held, his real facing set to it
    bool rootSet; float rootOrig[16], rootNew[16];  // Skl_Root local before / after our turn
    // 1.10.80 rootHold: the model's yaw measured after the skeleton calc (root world x yaw - root local x yaw, rad),
    // his facing then; the clip's root local x yaw this update (rad, 999 none)
    bool mdlOk; float mdlYaw, mdlFace, rootAnim;
    float faceLast, faceStep; bool faceOk;
    u8 hStat;   // 1.10.88 trace: HeadTurn 1 want, 16 special, 32 add
    float headC[9]; bool headCOk;   // 1.10.89 headFull: the head's calm rotation in the view frame
    float chainC[12][9];   // 1.10.91 chainFull: each chain bone's calm rotation in its frame
    // 1.10.92 waistFull: Waist bone, ChainRot index of its parent (0 = Skl_Root, -1 none / not found), its calm rotation
    // in the drawn-yaw frame, how far it was off that this update before the hold (rad, 999 none)
    int waist, waistN; float waistC[9], waistOff;
    // 1.10.93: limbs 0 arm L, 1 arm R, 2 leg L, 3 leg R: bones top down (-1 end), the top bone's parent, calm rotations
    int limb[4][4], limbP[4]; float limbC[4][4][9];
    int hfLeft; bool hfBack, hfMoving;   // 1.10.95 hfMoving: last update's moving flag (hfStop)
      // 1.10.90 headFull: updates left in the turn window (+ fade), last update's back flag
      // (faceLast / faceStep, 1.10.86 holdLead: his facing at the last RootTurn, its step this update)
    // 1.10.82: the drawn yaw HeadTurn used last update (s.hy is relative to it)
    bool hyFaceOk; float hyFace;
    // 1.10.83: the bones from Skl_Root's child down to Head (found once per model from the world matrices); -1 not
    // searched yet, 0 not found
    int chain[12], chainN;
    u32 views;
    u64 manualTick;         // system tick of the last right-stick view move (0: none yet)
    float turnVel;          // view turn per view from the walk follow, rad (eased)
    float pitchVel;         // same for the pitch drift back to pitchHome
    bool walkRc; float alW; u64 alTick;  // 1.12.35 walkAlign: walk re-center turning; drawn body's share on the view (0..1); last step
    bool walkBack; float bodyOff; u64 bodyTick; float drawVel;  // 1.12.1: walking backwards side, the body's offset from the view
    bool air; u64 landTick;  // 1.12.9 landEase: Jump / Fall / Land seen, drawn body resumed while walking at
    bool ragSeen, afterRag, gupDone; u64 ragEndTick; float gupYaw; int gupLog;  // 1.12.9 getupFace: turned once, to, log       // 1.12.1 after getting up: a ragdoll / big hit seen, re-center pending
    bool afterAim; u64 aimEndTick;  // aim ended, re-center pending; when the aim ended
    const char* asName;     // his body AS name, last logged (log=1)
    uintptr_t link;        // Link's actor, last movement update
    uintptr_t model; int head, root;  // his model and bone indices (adult / child differ)
    int clavL, clavR, wpnL, wpnR, arm1L, arm2L, arm1R, arm2R;  // 1.12.187: + Arm_1 / Arm_2 (upper arm, forearm)     // 1.10.77: Clavicle_L / _R, Weapon_L / _R (item attach points)
    int item;                         // 1.10.77: aiming item now (IT_*), -1 none
    bool guard;                       // 1.10.77: shield up (ShieldGuard / CrouchGuard / *ShieldGuard* clips)
    float shW;                        // 1.10.77: weight of the shield shift (eased)
    uintptr_t bbLink; s32 idxLR, idxUD, idxPitch, idxHook;  // 1.10.77: his blackboard and float indices (-1 none)
    bool shOk; float shX, shY;        // 1.10.77: shield aim we hand the game (deg left / up, eased)
    float gLR, gUD;                   // 1.10.77: the game's last ratios (before ours)
    bool scaled;            // head bone scaled down by us
    bool smoothOk; float rel[3];      // eye - body, his body frame: slow average
    float yawVel, pitVel;             // right-stick turn speed (eased)
    float trRx, trRy, trMouseY;       // 1.12.17 trace: this view's right stick and native mouse turn (rad)
    int neck, spine, spine1;          // Neck (parent of Head), Spine_2 (parent of Neck), Spine_1 (parent of Spine_2)
    float hy, hp;                     // smoothed head turn: yaw, pitch (rad)
    float neckOrig[16], headOrig[16], neckSet[16], headSet[16], spOrig[16], spSet[16];  // locals before / after our turn
    bool turned;
    bool upOk; float spineUp[3];      // Spine_1-local vector that was world up when first person went on
    u64 inputTick;                    // last view with any input (sticks, buttons, mouse): idle head follow
    bool special; float tilt;         // rolling / flipping / ragdoll, and the Spine_1 tilt (deg, logged only)
    bool asLock;                      // his body AS is the ocarina (head follow without look-around)
    bool asSpecial;                   // his body AS is one where the view follows his head (HeadFollowState)
    bool asNeck, spNeck, spLock;      // ... in a neck group (HfNeck): now (movement update) / of the head follow shown;
                                      // spLock: no look-around at all (ocarina)
    float qHead[4];                   // face view, smoothed
    float qExit[4]; u64 exitTick; bool exiting;
    u64 heldTick; bool wasHeld;  // 1.10.33: start of the current held state (heldDelay)
    float qShown[4]; u64 startTick;   // view shown last; head follow start
    int asRule, spRule;               // 1.10.48: action rule now (movement update) / of the head follow shown, -1 none
    int aimRule = -1;                 // 1.10.53: last aiming rule while a ranged item is out (LockOn* stands for it), -1 none
    float nOff[3], nTT[2], nOut;      // 1.10.53 Normal-mode offsets as shown (side, up, fwd cm; turn, tilt deg), eased; glide back s
    bool alOn; u64 alT0, lpTick; float alYaw, alFace, alErr, alRate, alStick;  // 1.12.57 mouse aim loop (active, start / last view, state)
    float alMY, alMP; bool alML;   // 1.12.65: the loop's mouse turn, deg per count (yaw: + = left; pitch store: + = down); learned from free look
    u64 nTick;                        // last view of that easing
    float nFrom[5], nTgt[5], nEl, nOutS, nOutE;  // glide: start values, targets, s since a target changed, glide back softness
    Prof asProf, sp;                  // their profiles
    bool gcForce;                     // 1.12.131: the action playing has Game's camera on: the mod's view is off
    // 1.12.8 re-centering per entry: the lines that apply now (entAct: some set and on), since when; the last one with
    // When = after, pending since it ended
    bool entAct, afterEnt; RcProf entRc, entAfter; u64 entTick, entEndTick;
    // 1.12.76 (step 2): the situations' re-centers through their entries (were the Re-center tab's Tune rows): Z-target /
    // talk = the rule's chain in that group, else the group's lines; after aiming / getting up = the last aim / damage entry
    RcProf ztRc, talkRc, aimRc, ragRc; bool aimSitWas;
    float hlS[4];                    // add: his head in his body-yaw frame, smoothed
    u32 addStart;                    // 1.12.130: the movement update the add began at (its reference settles after it)
    float qAddW[4];                   // 1.12.61 add: this view's head motion as a world turn (B D B^-1)
    float acc[3];                     // add: his head's turn since the start (yaw, pitch, roll), rad, unwrapped
    bool exitEye; float offW;         // exit: eye leaves his head; eye-offset weight (0..1)
    // menu v2 step 4 (General tab): Head bob's calm eye offset (two stages) and its last view; Camera shake's glued
    // face at the start and its turn since then (rotation vector, kept continuous through whole turns)
    float bobA[3], bobB[3]; u64 bobTick; float hfQ0[4], hfV[3];
    float fy;               // view forward y (up +), last view
    float shownYaw, shownPitch;      // yaw / pitch of the view as shown (after head follow), rad
    uintptr_t mgr;          // camera manager of the gameplay view (x19 at the view hook)
    uintptr_t pcam;         // the game's player camera (x0 at its update, OFF_HOOK_PCAM), 1.10.28
    int hairCount; s16 hair[160]; bool hairFront[160];  // head physics bones, collapsed after the calc
    uintptr_t itemModel; u64 itemOrig; bool itemSet;  // head-slot item: its model, the game's bit 1 per material, ours in
    Shapes shBody;   // his own model (Player_*)
    Shapes shArmor;  // 1.12.32: the Goron / Zora tunic's model (Armor_Adult_*), 0 model without one
    // 1.12.138: the drawn body's offset eased out when an action takes the body (RootTurn): on, start offset (rad), start
    // tick; the last drawn offset (body jump log); who steers (the log line on a change, -1 = none yet)
    bool rEase; float rEaseD0; u64 rEaseTick; float rootDLast; s8 steerLog = -1;
    // 1.12.140: his head on the view's clock (HeadTurn, anim && !add): entry on (start yaw / pitch, tick, in, softness);
    // the action's out / softness kept for the exit; exit window on (start yaw / pitch, tick)
    bool hcIn; float hcHy0, hcHp0, hcInT, hcInS, hcInE; u64 hcInTick;
    float hcOut, hcOutS, hcOutE;
    bool hcEx; float hcExHy0, hcExHp0; u64 hcExTick;
} s;

// menu v2 step 7: features per view (Movement tab grid). Which column applies = what shows: through his eyes (any View:
// First person, Original style / Game's own camera while first person is on, Third person's button / aim) = FV_FP; the
// mod's camera behind him = FV_TP; the game's camera (the mod's camera off, s.on false) = FV_GAME: not built, all off
enum { FT_BACK, FT_HEAD, FT_BODY, FT_RC, FT_AIM, FT_N };
enum { FV_FP, FV_TP, FV_GAME };
float Tune::* const FEAT[FT_N][2] = {{&Tune::fpBack, &Tune::tpBack}, {&Tune::headLook, &Tune::tpHead},
    {&Tune::bodyTurn, &Tune::tpBody}, {&Tune::rcWalkOn, &Tune::tpRc}, {&Tune::aimLoop, &Tune::tpAim}};
const char* const FEAT_KEY[FT_N] = {"feature_walk_backwards", "feature_head_turn", "feature_body_turn", "feature_recenter", "feature_mouse_aim"};
// Debug "Third person camera" = the game's (tpGame): View Third person with first person not on = the game's camera
// shows (s.on false: its matrix, state, distance and pitch untouched); the body / head / stick logic runs on (Runs) by
// the grid's Third person column, its look = the game camera's direction (GcLook)
bool GcOn() { return g_fpMode == FM_IMM && g_tune.tpGame != 0 && !s.on; }
// 1.12.169 (user: the camera distance in every View): Original Style / Default Game Camera with first person off = the
// game's camera, its distance from the zoom (gcDist, 0 = its own until you zoom); nothing else of it changes
bool GcDistOn() { return g_fpMode != FM_IMM && !s.on; }
bool Runs() { return s.on || GcOn(); }
int FeatView() { return !s.on ? (GcOn() ? FV_TP : FV_GAME) : s.tpW >= 0.5f ? FV_TP : FV_FP; }
bool FeatOn(int f) { int v = FeatView(); return v != FV_GAME && g_tune.*FEAT[f][v] != 0; }
// 1.12.105: third person's share of the view shown: our view (on, or still gliding out) = the glide to the camera behind
// him (tpW); the game's camera (behind him) = 1
float TpShare() { return s.on || s.camW > 0 ? fminf(fmaxf(s.tpW, 0.f), 1.f) : 1.f; }
float TV(int i) {
    // 1.12.137: the walking re-center's values on the horse are their own
    float Tune::* const* v = s.riding && i >= V_WWAIT && i <= V_WLEVEL ? VSPLIT_H[i - V_WWAIT] : VSPLIT[i];
    float a = g_tune.*v[0];
    return a + (g_tune.*v[1] - a) * TpShare();
}
float& TpA(int f) { return g_tune.*TPAGE[f][g_age == AGE_YOUNG ? 0 : 1]; }
