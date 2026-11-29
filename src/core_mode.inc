// ---- 1.12.60 phase 14a: core rework, the mode classifier (read only: nothing here changes what the mod does) ----
// docs/specs/core-rework.md sections 3 + 10. Body state group -> mode (the defaults; per-entry overrides (P8) come in
// 14b). Each mode names who owns the view's yaw / pitch (you or the game) and where "straight ahead" is (the anchor);
// offset = the view shown - the anchor. The Debug tab shows it (Core rework); log=1 writes 'core' lines on each mode
// change and each change of the game camera's state (P+0x204), the cue for "has a target" / shop / cutscene cameras.
enum { CM_FREE, CM_GUARD, CM_TARGET, CM_TALK, CM_AIM, CM_HEADLED, CM_HEADMOTION, CM_GAMECAM, CM_N };
enum { CO_YOU, CO_GAME };
enum { CA_WORLD, CA_FACING, CA_LEVEL, CA_GAMECAM, CA_HEAD };
struct CoreMode { const char* name; u8 yawOwner, pitOwner, yawAnchor, pitAnchor; };
constexpr CoreMode CORE_MODE[CM_N] = {
    {"Free", CO_YOU, CO_YOU, CA_WORLD, CA_WORLD},
    {"Guard", CO_GAME, CO_YOU, CA_FACING, CA_LEVEL},
    {"Target", CO_GAME, CO_GAME, CA_FACING, CA_GAMECAM},       // first version (10.2): his facing + the game camera's pitch
    {"Talk", CO_GAME, CO_GAME, CA_FACING, CA_GAMECAM},
    {"Aim", CO_YOU, CO_YOU, CA_GAMECAM, CA_GAMECAM},           // you through the stick loop (yaw) / AIM+0x194 (pitch)
    {"Head-led", CO_GAME, CO_GAME, CA_HEAD, CA_HEAD},
    {"Head motion", CO_YOU, CO_YOU, CA_WORLD, CA_WORLD},
    {"Game camera", CO_GAME, CO_GAME, CA_GAMECAM, CA_GAMECAM},  // chosen from P+0x204 once its shop / cutscene values are known
};
const char* const CORE_ANCHOR[] = {"world", "his facing", "level", "game camera", "his head"};
// default mode per group, in HF_* order (section 3); no rule = Free
constexpr u8 CORE_GROUP_MODE[] = {
    CM_HEADLED,    // roll
    CM_HEADLED,    // spin
    CM_HEADLED,    // damage
    CM_FREE,       // slash
    CM_HEADLED,    // hammer
    CM_HEADLED,    // magic
    CM_HEADLED,    // bottle
    CM_HEADLED,    // chest
    CM_FREE,       // lift
    CM_FREE,       // throw
    CM_FREE,       // door
    CM_FREE,       // jump
    CM_FREE,       // swim
    CM_HEADLED,    // climb (neck cone)
    CM_HEADLED,    // ocarina (locked)
    CM_FREE,       // ladder
    CM_HEADMOTION, // idle
    CM_FREE,       // basic
    CM_AIM,        // aiming
    CM_GUARD,      // shield (CrouchGuard*, Crouch*, Guard*)
    CM_TALK,       // talk (Evt*)
    CM_TARGET,     // ztarget (LockOn* with ZL, no ranged item)
    CM_FREE,       // cutscene body states (default as today; Game camera / Head-led per entry later)
    CM_FREE,       // other
};
static_assert(sizeof CORE_GROUP_MODE == HF_COUNT, "one mode per group");

struct CoreNow {
    u8 mode; s8 group; s16 rule; u32 camState;
    bool talkRaw; u8 talkWait;          // 1.12.104: the talk group's own mode (before the shop wait), updates left to wait
    bool viewLog;                       // log the anchors on the next view (after a mode change)
    float viewY, viewP;                 // the view shown, rad
    float anchorY, anchorP;             // the mode's anchor, rad (world: 0)
    float offY, offP;                   // view - anchor, rad
    float face, gameY, gameP;           // his facing, the game camera's direction (its matrix before ours), rad
    // 1.12.61 14b cues: ZL pressed when (has a target = P+0x204 never 2 / 6 within 0.4 s of the press); the player
    // camera's own direction (P yaw - 180, -P pitch) vs the drawn one: another camera draws (shop, dialog)
    u64 zlT0; bool zlWas, zlSaw26, other; float pcY, pcP;
    bool aimLock;                       // 1.12.65 (14e): aiming with a target held (ZL): the game aims, the view follows it
    // 1.12.73 (user: ZL offset came in late): ZL held < 0.4 s, no 2/6 seen yet = target or not still undecided; Guard in yaw,
    // but the pitch anchor + re-center already are the Z-target's (the offset from the first frame)
    bool zlPending;
    // 1.12.76 (step 2): the Look limit (CL_*) of Guard / Target / Talk and the group whose entry set it (-1 none); own: the
    // rule's own entry (group -> action -> state -> clip), else that group's line; entGuard: a Normal / Head motion added
    // entry with Neck range / Locked made Free / Head-led / Head motion a Guard
    u8 limit; s8 limGrp; bool limOwn, entGuard;
    float limN[4] = {-1, -1, -1, -1};   // 1.12.121: that entry's own Neck range, deg (left / up / down / right (1.12.155); < 0 = the base one)
};
CoreNow g_core = {CM_FREE, -1, -1, 999, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, false, false, false, 0, 0};

// 1.12.61 phase 14b: the look core's settings and state (core_look.inc), here so the classifier / Debug see them
enum { CS_LOOK, CS_HEAD, CS_ADD, CS_AIM, CS_GAME };   // view source (= what the anchor is)
enum { CL_FREE, CL_NECK, CL_LOCK };                   // your offset's limit
const char* const CS_NAME[] = {"your look", "glued to the head", "head motion added", "aim", "game camera"};
const char* const CL_NAME[] = {"free", "neck cone", "locked"};
// P8: what every entry can set (a mode is only its preset): source, limit, Look back / keep, fade in / glide back,
// re-centering (one stepper), tilt / turn
// gS / gE: the glide softness of the entry (its fade in / glide back, tilt / turn; < 0 = General)
// nY / nU / nD (1.12.121): its Neck range, deg (< 0 = the base one, NeckBase)
struct CoreSet { u8 src, limit; bool keep, rcOn, rcEntry; RcProf rc; float in, out, tilt, turn; const char* rcFrom; float gS, gE; float nY = -1, nU = -1, nD = -1, nR = -1; };
struct CoreLookState {
    bool ok; u8 key, src; CoreSet set;
    float aY, aP;                 // level anchor (eased), rad
    float uY, uP;                 // your offset (in a world-anchored mode: your look), rad
    float f[3], fT, fS, fE;       // fade (yaw, pitch, roll) gliding to 0 over fT s with softness fS / fE (< 0 = General)
    float f0[3], fEl[3], fLast[3]; // its glide per axis: start value, s since (< 0: start anew), value left last view
    bool prevOk; float prevY, prevP;  // your look before a head-led action (Look back): its target, world
    float prevFace;                   // 1.12.140: his facing when prevY was taken (Look back turns it by what the game turned him since)
    float hFaceLast, hSteer;          // 1.12.115 / 1.12.123: glued (CS_HEAD): his facing last view, his turn since the start while you steered him
    bool prevAnch; float prevOffY, prevOffP;  // 1.12.64: it was on his facing (Guard / Target / talk): the offset there
    float rcV, rcEl, rcD0; bool rcRan, rcLast;  // the re-center: speed rad/s, s running, distance at its start; ran this / last view
    float dt;                     // this view's time, s
    u64 modeTick, tick; float looked; bool entryTurn;
    bool zlEase;                  // 1.12.73 (user: ZL offset came in late): Guard's pitch anchor still easing after the undecided window
    u8 changeAge;                 // views since the last mode change (255 = long ago)
    bool lastOk; float lastY, lastP;
    u32 jumps; float jumpLast; u8 jumpAge, jumpSrc, jumpMode;   // T1: views changed > 5 deg without your input
    bool t2On, t2Looked, t2Valid; u64 t2T0; float t2Y, t2P, t2Max, t2Last;  // T2: the aim start
    bool aimWas;
    bool aimEntry, aimHold, aimGlide; u64 aimT0; float aimEY, aimEP, aimP0;  // 1.12.65 (14e, T2): the aim start (view shown, pitch held 0.3 s)
    float qBase[4];               // the view as composed last (before a Normal entry's tilt / turn)
    float wAvg[3], cW[3], cT;     // 1.12.139: the view's angular velocity averaged (world rotation vector, rad/s); the carry's start speed and age
    // 1.12.178: Look back after a head-led action as one rotation (view-local, from the look's target to the view at the
    // change), slerped out over fT on the glide curve, at most rcCap per view: qf, its angle rad, the share left, s since
    bool qfOn; float qf[4], qfAng, qfLeft, qfEl, qfT, qfS, qfE;
};
CoreLookState g_cl = {};

// OnActor, after this update's rule (final, as the old code uses it) and the state flags: mode + entry
void CoreClassify(const char* as, int rule) {
    int g = rule >= 0 ? HF_NAMES[rule].group : -1;
    int m = g >= 0 ? CORE_GROUP_MODE[g] : CM_FREE;
    u32 cs = s.pcam ? Rd<u32>(s.pcam + 0x204) : 999;
    CoreNow& c = g_core;
    // 1.12.61 (14a rec1, design 9b): ZL alone sends P+0x204 0 -> 2 -> 6 within 0.4 s; with a target it stays 0
    if (s.zl && !c.zlWas) { c.zlT0 = Ticks(); c.zlSaw26 = false; }
    c.zlWas = s.zl;
    if (s.zl && (cs == 2 || cs == 6)) c.zlSaw26 = true;
    float zlAge = s.zl ? static_cast<float>(Ticks() - c.zlT0) / static_cast<float>(TickFreq()) : 0.f;
    // 1.12.65 (14e, user: ZL on an enemy, then aim: the crosshair did not settle on it, view / walk stiff): a target held
    // (the same cue as Target: ZL >= 0.4 s and P+0x204 never 2 / 6) while aiming = the game's lock-on aim owns the view
    bool target = s.zl && zlAge >= 0.4f && !c.zlSaw26, lock = false, pend = false;
    // 1.12.76 (step 2): the Look limit comes from an entry (was the cone hard-wired for Guard / Target / Talk): the rule's
    // own (group -> action -> state -> clip), or where the situation is another group's (ZL held in another action:
    // Z-target; shield up / crawl outside the shield group: shield) that group's line. Defaults: shield, talk, Z-target
    // Neck range (as before). Free makes a Guard situation today's free look; Target / Talk keep their anchors
    u8 own = rule >= 0 ? s.asProf.look : static_cast<u8>(L_FREE);
    int lg = g; bool entGuard = false;
    if (s.ranged || s.aimAir || s.airAim) { m = CM_AIM; lock = target && s.ranged; }  // a ranged item out (LockOn* stands for the aim); 1.12.61: side hop / jump with it
    else if (target && m == CM_TARGET && s.clipItem >= 0) { m = CM_AIM; lock = true; }  // LockOn* under ZL with the item's aim clip in hand
    else if (m == CM_TARGET && s.zl && (zlAge < 0.4f || c.zlSaw26)) { m = CM_GUARD; pend = zlAge < 0.4f && !c.zlSaw26; }  // 1.12.61: ZL with no target (yet); 1.12.73: pend = still undecided
    else if (s.guard && m != CM_TARGET) { m = CM_GUARD; if (g != HF_SHIELD) lg = HF_SHIELD; }  // 1.12.61: shield up plays LockOn*
    // 1.12.64 (user: Z-targeting, a side hop / an action with Camera Normal or View + head motion stayed put in the world
    // until it ended): ZL held keeps the ZL mode's anchor for every action that is not glued to the head (CoreResolve)
    else if (s.zl && (m == CM_FREE || m == CM_HEADLED || m == CM_HEADMOTION)) { m = target ? CM_TARGET : CM_GUARD; pend = m == CM_GUARD && zlAge < 0.4f && !c.zlSaw26; lg = HF_ZT; }
    else if (m == CM_FREE && s.crawl) { m = CM_GUARD; if (g != HF_SHIELD) lg = HF_SHIELD; }
    // 1.12.76 (step 2): an entry not glued to the face with Neck range / Locked: the view on his facing (Guard)
    else if ((m == CM_FREE || m == CM_HEADLED || m == CM_HEADMOTION) && rule >= 0 && s.asProf.mode != M_FULL && own != L_FREE &&
             !(s.rolling && g_tune.rollMode != 0)) { m = CM_GUARD; entGuard = true; }  // (a roll's Keep view: its mode forced off)
    u8 lim = CL_FREE;
    float limN[4] = {-1, -1, -1, -1};  // 1.12.121: the Neck range of the same entry as the limit (left / up / down / right)
    if (m == CM_GUARD || m == CM_TARGET || m == CM_TALK) {
        if (lg == g) { lim = own; if (rule >= 0) { limN[0] = s.asProf.nY; limN[1] = s.asProf.nU; limN[2] = s.asProf.nD; limN[3] = s.asProf.nR; } }
        else if (lg >= 0) { const Prof& lp = GroupProf(SlotNow(), SitType(lg)); lim = lp.look; limN[0] = lp.nY; limN[1] = lp.nU; limN[2] = lp.nD; limN[3] = lp.nR; }  // L_* = CL_*; Phase B: the situation's action type
    }
    else lg = -1;
    if (m == CM_GUARD && lim == CL_FREE) { m = CM_FREE; pend = false; }  // Look limit Free: no cone, no anchor on his facing
    {   // 1.12.104 (user: the view moved at a shop talk's start, rec 1 22:25: a 5 deg jump into Talk): a talk start waits
        // TALK_WAIT updates for the shop's facing flip (s.talkHold, OnActor); a shop talk keeps the mode before it
        constexpr u8 TALK_WAIT = 3;
        bool raw = m == CM_TALK;
        if (raw && !c.talkRaw) c.talkWait = TALK_WAIT;
        c.talkRaw = raw;
        if (raw && c.mode != CM_TALK && (s.talkHold || c.talkWait > 0)) {
            if (c.talkWait > 0) c.talkWait--;
            m = c.mode;
        }
    }
    if (g_tune.log != 0 && (lim != c.limit || lg != c.limGrp || (lg >= 0 && (lg == g) != c.limOwn) || entGuard != c.entGuard))
        FP_LOG("[oot_first_person] core limit %s from %s %s%s%s mode %s%s", CL_NAME[lim], lg < 0 ? "-" : lg == g ? "entry of" : "group",
               lg >= 0 ? HF_GROUP[lg] : "(none)", lg >= 0 && lg == g ? " as " : "", lg >= 0 && lg == g && as ? as : "", CORE_MODE[m].name,
               entGuard ? " (Normal / Head motion added entry: on his facing)" : "");
    c.limit = lim; c.limGrp = static_cast<s8>(lg); c.limOwn = lg >= 0 && lg == g; c.entGuard = entGuard;
    if (g_tune.log != 0 && lim == CL_NECK && (limN[0] != c.limN[0] || limN[1] != c.limN[1] || limN[2] != c.limN[2] || limN[3] != c.limN[3]))
        FP_LOG("[oot_first_person] core neck range %.0f / %.0f / %.0f / %.0f deg (left / right / up / down)", static_cast<double>(NeckDeg(limN[0], 0, false)),
               static_cast<double>(NeckDeg(limN[3], 0, false)), static_cast<double>(NeckDeg(limN[1], 1, false)), static_cast<double>(NeckDeg(limN[2], 2, false)));
    for (int i = 0; i < 4; i++) c.limN[i] = limN[i];
    if (g_tune.log != 0 && (m != g_core.mode || g != g_core.group))
        FP_LOG("[oot_first_person] core mode %s <- %s as %s group %s zl %d ranged %d crawl %d cam %u", CORE_MODE[m].name,
               CORE_MODE[g_core.mode].name, as ? as : "-", g >= 0 ? HF_GROUP[g] : "-", s.zl, s.ranged, s.crawl, cs);
    if (g_tune.log != 0 && cs != g_core.camState)
        FP_LOG("[oot_first_person] core cam state %u <- %u as %s mode %s zl %d", cs, g_core.camState, as ? as : "-",
               CORE_MODE[m].name, s.zl);
    if (g_tune.log != 0 && m != g_core.mode && s.zl)
        FP_LOG("[oot_first_person] core zl %.2f s after the press: %s (P+0x204 2/6 seen %d)", zlAge, CORE_MODE[m].name, c.zlSaw26);
    if (g_tune.log != 0 && lock != c.aimLock)
        FP_LOG("[oot_first_person] core aim lock %d as %s zl %.2f s cam %u (P+0x204 2/6 seen %d)", lock, as ? as : "-", zlAge, cs, c.zlSaw26);
    c.aimLock = lock;
    // 1.12.73 (user: ZL offset came in late): the undecided window's start / end with its outcome
    if (g_tune.log != 0 && pend != c.zlPending)
        FP_LOG("[oot_first_person] core zl window %s at %.2f s: %s (P+0x204 2/6 seen %d, cam %u, pitch offset %.1f deg)", pend ? "start" : "end", zlAge,
               // 1.12.76 (step 2): the window acts only while the Z-target entry re-centers (on, while it plays)
               pend ? (s.ztRc.on != 0 && s.ztRc.when == 0 ? "pitch anchor = Target's" : "Z-target re-center off: Guard as is")
                    : (!s.zl ? "released" : c.zlSaw26 ? "no target: Guard, anchor eases back" : "target: Target mode"),
               c.zlSaw26, cs, g_tune.focusPitch);
    c.zlPending = pend;
    if (m != g_core.mode) g_core.viewLog = true;
    g_core.mode = static_cast<u8>(m); g_core.group = static_cast<s8>(g); g_core.rule = static_cast<s16>(rule);
    g_core.camState = cs;
}

// OnView, after OurView: anchor and offset of the view shown. gm = the game's view matrix before ours
void CoreView(const float* gm) {
    CoreNow& c = g_core;
    const CoreMode& d = CORE_MODE[c.mode];
    c.gameY = atan2f(-gm[8], -gm[10]);
    c.gameP = asinf(fminf(fmaxf(-gm[9], -1.f), 1.f));
    c.face = s.link ? atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) : 0.f;
    c.viewY = s.shownYaw; c.viewP = s.shownPitch;
    float headY = c.viewY, headP = c.viewP;  // replaced below by the look core's own anchor
    switch (d.yawAnchor) {
        case CA_FACING: c.anchorY = c.face; break;
        case CA_GAMECAM: c.anchorY = c.gameY; break;
        case CA_HEAD: c.anchorY = headY; break;
        default: c.anchorY = 0;
    }
    switch (d.pitAnchor) {
        case CA_GAMECAM: c.anchorP = c.gameP; break;
        case CA_HEAD: c.anchorP = headP; break;
        default: c.anchorP = 0;  // world / level
    }
    c.offY = Wrap(c.viewY - c.anchorY); c.offP = c.viewP - c.anchorP;
    if (g_cl.ok) {  // 1.12.61: the look core's own anchor and offset
        const CoreLookState& l = g_cl;
        if (l.src == CS_HEAD) { c.anchorY = Wrap(c.viewY - l.uY); c.anchorP = c.viewP - l.uP; }
        else { c.anchorY = l.aY; c.anchorP = l.aP; }
        c.offY = l.uY; c.offP = l.uP;
    }
    // 1.12.61 (design 9b, Game camera cue): the player camera's own direction vs the drawn one (its matrix before ours);
    // another camera drawing (shop, dialog) = they differ. Logged on each change (> 20 deg on, < 10 deg off)
    if (s.pcam) {
        c.pcY = Wrap(Rd<float>(s.pcam + 0x1a4) * PI / 180 - PI); c.pcP = -Rd<float>(s.pcam + 0x18c) * PI / 180;
        float dd = fmaxf(fabsf(Wrap(c.gameY - c.pcY)), fabsf(c.gameP - c.pcP)) * 180 / PI;
        bool other = c.other ? dd > 10.f : dd > 20.f;
        if (other != c.other && g_tune.log != 0)
            FP_LOG("[oot_first_person] core gcam %s drawn %.1f %.1f pcam %.1f %.1f (%.0f deg) state %u mode %s as %s", other ? "other" : "player",
                   c.gameY * 180 / PI, c.gameP * 180 / PI, c.pcY * 180 / PI, c.pcP * 180 / PI, dd, c.camState, d.name, s.asName ? s.asName : "-");
        c.other = other;
    }
    if (c.viewLog && g_tune.log != 0) {
        c.viewLog = false;
        FP_LOG("[oot_first_person] core view mode %s view %.1f %.1f anchor %.1f %.1f off %.1f %.1f face %.1f game %.1f %.1f",
               d.name, c.viewY * 180 / PI, c.viewP * 180 / PI, c.anchorY * 180 / PI, c.anchorP * 180 / PI,
               c.offY * 180 / PI, c.offP * 180 / PI, c.face * 180 / PI, c.gameY * 180 / PI, c.gameP * 180 / PI);
    }
}
