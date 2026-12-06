// ---- 1.12.61 phase 14b: core rework, the look core (docs/specs/core-rework.md sections 1-5) ----
// 1.12.63 (14d): the only look (the old look paths, the Debug switch and their Tune fields are gone).
// Each view: view = the mode's anchor + your offset + a fade. Your offset: the stick / mouse, within the
// entry's limit, brought back by one re-center stepper. A mode change keeps the view still (offset := view - new
// anchor); what is left over (roll, Look back) glides out as the fade. Sync out (OnPlayerCam): only the axes you own.
// Settings: the mode's preset, then the entry's own (Actions tab: Camera, Stick when glued, After the action, fade in /
// glide back, tilt / turn, re-centering lines) on top (P8, CoreResolve). Body, eye, aim loop: their own code.

// 1.12.76 (step 2): the ZL undecided window as 1.12.73 only while the Z-target entry re-centers (its rc_on, while it
// plays); off = Guard as before 1.12.73 (level anchor, no re-center: no pull)
bool CoreZlWin() { return g_core.zlPending && s.ztRc.on != 0 && s.ztRc.when == 0; }

// the settings that apply now: the mode's preset, the entry's own on top
CoreSet CoreResolve(int mode) {
    CoreSet c{};
    c.src = CS_LOOK; c.limit = CL_FREE; c.keep = true; c.in = 0.3f; c.out = 0.3f; c.rcFrom = "-"; c.gS = c.gE = -1;
    // 1.12.76 (step 2): Guard / Target / Talk: the Look limit of the entry the classifier found (g_core.limit; was the
    // neck cone always), the re-center of the Z-target / talk entry (s.ztRc / s.talkRc; were the Re-center tab's Tune rows)
    if (mode == CM_GUARD || mode == CM_TARGET || mode == CM_TALK) { c.nY = g_core.limN[0]; c.nU = g_core.limN[1]; c.nD = g_core.limN[2]; c.nR = g_core.limN[3]; }  // 1.12.121
    switch (mode) {
        case CM_GUARD:
            c.limit = g_core.limit;  // re-center: none of its own (the Z-target entry's 'while' lines are Target's)
            // 1.12.73 (user: ZL offset came in late): the undecided window (ZL < 0.4 s, no 2/6 yet) re-centers like Target
            // (pitch only, see the stepper below), so a real target's offset arrives from the first frame
            if (CoreZlWin()) { c.rcOn = true; c.rcEntry = true; c.rcFrom = "Z-target"; c.rc = s.ztRc; }
            break;
        case CM_TARGET:
            c.limit = g_core.limit; c.rcOn = s.ztRc.on != 0 && s.ztRc.when == 0; c.rcEntry = true; c.rcFrom = "Z-target"; c.rc = s.ztRc;
            break;
        case CM_TALK:
            c.limit = g_core.limit; c.rcOn = s.talkRc.on != 0 && s.talkRc.when == 0; c.rcEntry = true; c.rcFrom = "talk"; c.rc = s.talkRc;
            break;
        case CM_AIM:  // hop / jump with the aim: your look. 1.12.65 (14e): a target held: the game's lock-on aim (its camera)
            if (g_tune.aimGame != 0 && !s.special) { if (g_core.aimLock) c.src = CS_GAME; else if (s.ranged) c.src = CS_AIM; }
            break;
        case CM_GAMECAM: c.src = CS_GAME; break;
        default: break;  // Free; Head-led / Head motion whose entry's Camera is Normal
    }
    if (s.special && c.src != CS_AIM) {  // head follow runs (the entry's Camera: Glued / View + head motion)
        bool full = s.sp.mode == M_FULL;
        c.src = full ? CS_HEAD : CS_ADD;
        // 1.12.76 (step 2): head motion added: the entry's Look limit when its own entry set the mode (Guard on his facing)
        c.limit = full ? (s.spLock ? CL_LOCK : s.spNeck ? CL_NECK : CL_FREE) : g_core.limOwn ? g_core.limit : static_cast<u8>(CL_FREE);
        if (full) { c.nY = s.sp.nY; c.nU = s.sp.nU; c.nD = s.sp.nD; c.nR = s.sp.nR; }  // 1.12.121: glued: the entry's own Neck range (else g_core's, above)
        c.keep = s.sp.exit == X_KEEP; c.in = s.sp.in; c.out = s.sp.out; c.tilt = s.sp.tilt; c.turn = s.sp.turn; c.gS = s.sp.gS; c.gE = s.sp.gE;
    }
    if (s.entAct && s.entRc.when == 0 && c.src != CS_AIM && !(mode == CM_AIM && c.src == CS_GAME)) {  // the entry's re-centering 'while it plays'
        c.rc = s.entRc; c.rcOn = s.entRc.on != 0; c.rcEntry = false; c.rcFrom = "entry";
    }
    return c;
}

// the re-center on your offset, toward (ty, tp) (glides; was a share of the gap per view, fastest at the start): a
// speed profile. From 0 the speed builds up to the top speed (Speed: r.speed x 1200 deg/s, 10 % = 120) over start
// softness x 0.8 s, and before the target it slows down as a constant braking over end softness x 0.8 s would
// (v <= sqrt(2 a d)); 0 = at once / full speed to the target. Yaw and pitch (scaled by level) as one move: they arrive
// together. Never past the target, at most rcCap per view; a view without it (you look, the gate) starts it from 0
void CoreRcStep(float ty, float tp, const RcProf& r, const char* kind) {
    CoreLookState& c = g_cl;
    float dy = Wrap(ty - c.uY), dp = (tp - c.uP) * fminf(fmaxf(r.level, 0.f), 1.f), d = sqrtf(dy * dy + dp * dp);
    if (!c.rcLast) { c.rcV = 0; c.rcEl = 0; c.rcD0 = d; }
    float top = fminf(fmaxf(r.speed, 0.01f), 1.f) * 1200 * PI / 180, a0 = SoftOf(r.gS, false) * 0.8f, a1 = SoftOf(r.gE, true) * 0.8f;
    float v = a0 > 0 ? fminf(c.rcV + top / a0 * c.dt, top) : top;
    if (a1 > 0) v = fminf(v, sqrtf(2 * top / a1 * d));
    float st = fminf(fminf(v * c.dt, d), fmaxf(g_tune.rcCap, 0.1f) * PI / 180);
    if (d > 1e-6f) { c.uY = Wrap(c.uY + dy * st / d); c.uP += dp * st / d; }
    c.rcV = v; c.rcEl += c.dt;
    c.rcRan = true;
    GlideNote(kind, c.rcEl, c.rcD0 > 1e-6f ? fminf(fmaxf(1 - (d - st) / c.rcD0, 0.f), 1.f) : 1.f, 4);
}
// may a re-center run? Not while you look; the wait counts from t0 and your last look; no look since t0: Start, else Again
bool CoreRcGate(const RcProf& r, u64 t0, u64 now, bool manual, float since) {
    if (manual) return false;
    float t = fminf(since, static_cast<float>(now - t0) / static_cast<float>(TickFreq()));
    return t >= r.wait && (s.manualTick > t0 ? r.again != 0 : r.start != 0);
}

// level anchor for a look / game camera source, raw (not smoothed), rad
void CoreAnchor(int src, int mode, float gameY, float gameP, float& ay, float& ap) {
    float face = s.link ? atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) : 0.f;
    ay = 0; ap = 0;
    if (src == CS_GAME) { ay = gameY; ap = gameP; return; }
    if (src != CS_LOOK && src != CS_ADD) return;  // 1.12.64: head motion added sits on the mode's anchor too
    switch (mode) {
        case CM_GUARD:  // his real facing: the ZL snap to the view lands in one view (absorbed below)
            ay = face;
            // 1.12.73 (user: ZL offset came in late): undecided window: the pitch anchor is already the Target's
            // 1.12.76 (step 2): only while the Z-target entry re-centers (CoreZlWin)
            if (CoreZlWin()) ap = g_tune.focusGame != 0 ? gameP + g_tune.focusPitch * PI / 180 : g_tune.pitchHome * PI / 180;
            break;
        case CM_TARGET: ay = face; ap = g_tune.focusGame != 0 ? gameP + g_tune.focusPitch * PI / 180 : g_tune.pitchHome * PI / 180; break;
        case CM_TALK: ay = s.talkHold ? s.talkHoldYaw : face; ap = gameP; break;  // 1.12.93: a shop talk's flip kept out
        default: break;  // world
    }
}
bool CoreWorld(int src, int mode) { return (src == CS_LOOK || src == CS_ADD) && mode != CM_GUARD && mode != CM_TARGET && mode != CM_TALK; }

// Free (your look in the world): the walk follow (1.10.x, ported unchanged onto your offset) and the pending
// re-centers after aiming / getting up / an entry (toward his facing / pitchHome)
// the walk follow's yaw (1.12.90: shared by our camera, CoreFree, and the game's camera, GcFollow): s.turnVel (rad per
// view, + = left) eased toward the speed for the stick angle sa (+ = right of the view); w / fade for the pitch part
void WalkFollow(u64 now, float since, bool follow, float sa, float* wOut, float* fadeOut) {
    float w = since < TV(V_WWAIT) ? 0.f : fminf((since - TV(V_WWAIT)) / fmaxf(TV(V_WFADE), 0.01f), 1.f);
    static bool movedLast = false;
    static u64 moveTick = 0;
    // 1.12.78: riding counts as walking (s.rideMove, RideStep: s.moving stays 0 on the horse), the same values
    bool mv = s.moving || s.rideMove;
    if (mv && !movedLast) moveTick = now;
    movedLast = mv;
    float walked = mv ? static_cast<float>(now - moveTick) / static_cast<float>(TickFreq()) : 0.f;
    if (g_tune.walkAgain == 0 && s.manualTick > moveTick) w = 0;
    w = fminf(w, walked < g_tune.moveDelay ? 0.f : fminf((walked - g_tune.moveDelay) / fmaxf(TV(V_WFADE), 0.01f), 1.f));
    float wLin = w;
    w = GlideP(w, -1, -1);  // glides: the speed-up (Speed-up time) on the glide curve, the General tab's softness
    float want = 0, to = fminf(fmaxf(g_tune.followTo, 10.f), 179.f) * PI / 180, as = fabsf(sa);
    float bk = fminf(fmaxf(g_tune.followBack, 10.f), 180.f) * PI / 180;
    float fade = as <= to ? 1.f : (bk > to ? fmaxf((bk - as) / (bk - to), 0.f) : 0.f);
    if (follow) {
        float v = fminf(TV(V_WSPEED), g_tune.rcCap) * PI / 180 * powf(fminf(as, to) / (PI / 2), g_tune.followCurve);
        want = (sa > 0 ? -v : v) * w * fade;
    }
    s.turnVel += (want - s.turnVel) * TV(V_WSMOOTH);
    s.walkRc = follow && fabsf(want) > 1e-4f;
    if (s.walkRc && wLin < 1) GlideNote("walk follow speed-up", walked, w, 1);
    *wOut = w; *fadeOut = fade;
}

// 1.12.144: the horse follow (CoreFree): his heading rad (as look), its turn rate rad/s (+ = left), the stick's look
// offset rad (+ = left, as uY; CoreSyncOut takes it off the game camera, so his steering is as before)
// v: the follow's own speed rad/s (+ = left; 1.12.146: rises over the Start softness)
struct RideLock { float head, rate, off, v; bool on; } g_ride = {0, 0, 0, 0, false};

void CoreFree(const Pad& pad, u64 now, bool manual, float since, bool follow) {
    CoreLookState& c = g_cl;
    float sa = s.sa, w, fade;
    // 1.12.78: on the horse toward where he moves (+ = right of the view, as the stick's angle), else the stick
    // 1.12.144 (user: the view on the horse dragged behind the stick; the lean was a fake): riding, the view's target is
    // his body's facing (instant; where he moves, eased, lagged the turn) + the stick's side share x Look into turns
    // (TV(V_LEAN) deg): the head looks where you steer while the horse comes round, straight stick = straight ahead.
    // His facing only while it is within 45 deg of where he moves (else that, e.g. riding back)
    bool ride = s.rideMove && s.rideDirOk;
    float head = s.rideYaw, off = 0, face = 0;
    if (ride) {
        face = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348));
        if (g_tune.rideFace != 0 && fabsf(Wrap(face - s.rideYaw)) < 45 * PI / 180) head = face;
        float lx = fabsf(pad.lx) > g_tune.stickDead ? fminf(fmaxf(pad.lx, -1.f), 1.f) : 0.f;
        off = -lx * fmaxf(TV(V_LEAN), 0.f) * PI / 180;
        sa = Wrap(Wrap(c.aY + c.uY) - Wrap(head + off));
    }
    float tv0 = s.turnVel;
    WalkFollow(now, since, follow, sa, &w, &fade);
    // 1.12.143 (user: the horse view did not stick to his heading): the walk curve slows down as the gap closes, so it
    // never caught a horse that keeps turning. Riding: his own turn rate (feed-forward) + a spring on the gap (Turn speed
    // x rideLock 1/s), eased as the walk follow (Soft start / stop), at most rcCap deg per view; Wait / Speed-up as on ground
    if (ride) {
        float rate = g_ride.on ? Wrap(head - g_ride.head) / c.dt : 0.f;
        g_ride.rate = g_ride.on ? g_ride.rate + (rate - g_ride.rate) * fminf(c.dt / 0.05f, 1.f) : 0.f;
        g_ride.head = head; g_ride.off = off; g_ride.on = true;
        float k = fmaxf(TV(V_WSPEED), 0.f) * fmaxf(g_tune.rideLock, 0.f), cap = fmaxf(g_tune.rcCap, 0.1f) * PI / 180;
        float vt = follow ? fminf(fmaxf((g_ride.rate + k * -sa) * w * fade, -cap / c.dt), cap / c.dt) : 0.f;
        // 1.12.146: speeding up (same side, faster) at most to vt over a0 s (a re-center's start: Start softness x 0.8 s,
        // the speed it heads for / a0 per s, at least 30 deg/s / a0); slowing down or the other side: vt at once / from 0
        float a0 = SoftOf(-1, false) * 0.8f, v = g_ride.v;
        if (g_tune.rideSoft == 0 || a0 <= 0 || !follow) v = vt;
        else {
            if (v * vt < 0) v = 0;
            if (fabsf(vt) <= fabsf(v)) v = vt;
            else {
                float step = fmaxf(fabsf(vt), 30 * PI / 180) / a0 * c.dt;
                v = vt > 0 ? fminf(v + step, vt) : fmaxf(v - step, vt);
            }
        }
        g_ride.v = v;
        float want = v * c.dt;
        s.turnVel = tv0 + (want - tv0) * TV(V_WSMOOTH);
        s.walkRc = follow && fabsf(want) > 1e-4f;
        static u32 rlN = 0;
        if (g_tune.log != 0 && s.moves != rlN && s.moves % 10 == 0) {
            rlN = s.moves;
            FP_LOG("[oot_first_person] ride follow gap %.1f deg his turn %.0f deg/s look %.0f deg facing %.0f moves %.0f w %.2f k %.1f/s speed %.0f -> %.0f deg/s",
                   -sa * 180 / PI, g_ride.rate * 180 / PI, off * 180 / PI, face * 180 / PI, s.rideYaw * 180 / PI, w, k,
                   v * 180 / PI, vt * 180 / PI);
        }
    } else g_ride = {0, 0, 0, 0, false};
    c.uY = Wrap(c.uY + s.turnVel);
    float pd = g_tune.pitchHome * PI / 180 - c.uP, pw = 0;
    if (follow) {
        float v = fminf(TV(V_WLEVEL), g_tune.rcCap) * PI / 180 * powf(fminf(fabsf(pd) / (PI / 2), 1.f), g_tune.followCurve);
        pw = (pd > 0 ? v : -v) * w * fade;
    }
    s.pitchVel += (pw - s.pitchVel) * TV(V_WSMOOTH);
    if (s.pitchVel * pd > 0 && fabsf(s.pitchVel) > fabsf(pd)) s.pitchVel = pd;
    c.uP = fminf(fmaxf(c.uP + s.pitchVel, -1.4f), 1.4f);
    (void)pad;
    // after aiming / getting up / an entry with When = after: as the old paths 3 / 4 / 5
    float f = s.drawOk ? s.drawYaw : atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)), tp = g_tune.pitchHome * PI / 180;
    // 1.12.76 (step 2): after aiming / getting up from the aiming / damage entries' lines (s.aimRc / s.ragRc, When = after)
    const RcProf& ar = s.aimRc;
    if (s.afterAim && !c.rcRan && CoreRcGate(ar, s.aimEndTick, now, manual, since)) {
        CoreRcStep(f, tp, ar, "after aiming");
        if (ar.again == 0 && fabsf(Wrap(f - c.uY)) < 0.02f && (ar.level <= 0 || fabsf(tp - c.uP) < 0.02f)) s.afterAim = false;
    }
    const RcProf& gr = s.ragRc;
    if (s.afterRag && !c.rcRan) {
        if (CoreRcGate(gr, s.ragEndTick, now, manual, since)) {
            CoreRcStep(f, tp, gr, "after getting up");
            if (gr.again == 0 && fabsf(Wrap(f - c.uY)) < 0.02f && (gr.level <= 0 || fabsf(tp - c.uP) < 0.02f)) s.afterRag = false;
        } else if (gr.start == 0 && gr.again == 0) s.afterRag = false;
    }
    if (s.afterEnt && !c.rcRan) {
        const RcProf& e = s.entAfter;
        if (CoreRcGate(e, s.entEndTick, now, manual, since)) {
            CoreRcStep(f, tp, e, "after the action");
            if (e.again == 0 && fabsf(Wrap(f - c.uY)) < 0.02f && (e.level <= 0 || fabsf(tp - c.uP) < 0.02f)) s.afterEnt = false;
        } else if (e.start == 0 && e.again == 0) s.afterEnt = false;
    }
    // 1.12.177: the re-center button with our view on (view.inc rcFire): toward his facing and pitchHome; you looking
    // ends it. GameBanana feedback 2026-12-06 (too slow next to Z-targeting): a glide of Re-center time (rcBtnTime) s
    // whatever the angle, on the General tab's softness, no rcCap (was RC_EDEF: 120 deg/s, at most rcCap per view).
    // Each view moves the share of what is left that the glide curve gives, so a target that moves (he turns) is met
    if (s.rcBtn) {
        if (manual) s.rcBtn = false;
        else if (!c.rcRan) {
            float T = fminf(fmaxf(g_tune.rcBtnTime, 0.f), 2.f), e0 = s.rcBtnEl, e1 = e0 + c.dt;
            float a = SoftOf(-1, false), b = SoftOf(-1, true);
            float p0 = T > 0 ? Glide(e0 / T, a, b) : 0.f, p1 = T > 0 ? Glide(e1 / T, a, b) : 1.f;
            float share = p0 < 1 && p1 < 1 ? (p1 - p0) / (1 - p0) : 1.f;
            c.uY = Wrap(c.uY + Wrap(f - c.uY) * share); c.uP += (tp - c.uP) * share;
            s.rcBtnEl = e1; c.rcRan = true;
            GlideNote("re-center by the button", e1, p1, 4);
            if (share >= 1.f) {
                s.rcBtn = false;
                if (g_tune.log != 0) FP_LOG("[oot_first_person] re-center by the button: done after %.2f s", static_cast<double>(e1));
            }
        }
    }
}

// the fade (yaw, pitch, roll) glides to 0 over fT s on the glide curve (glides; was critically damped): softness fS / fE
// (the action's, else General's). A value set since the last view (a mode change, the aim) glides anew from there;
// yaw / pitch at most rcCap per view
void CoreFade(float dt) {
    CoreLookState& c = g_cl;
    float cap = fmaxf(g_tune.rcCap, 0.1f) * PI / 180, big = 0;
    for (int k = 0; k < 3; k++) {
        if (c.fEl[k] < 0 || c.f[k] != c.fLast[k]) { c.f0[k] = c.f[k]; c.fEl[k] = 0; }
        c.fEl[k] += dt;
        float x = c.f[k], pr = GlideP(c.fEl[k] / fmaxf(c.fT, 0.05f), c.fS, c.fE), nx = c.f0[k] * (1 - pr);
        if (k < 2 && fabsf(nx - x) > cap) nx = x + (nx > x ? cap : -cap);
        c.f[k] = c.fLast[k] = nx;
        if (x != 0 && fabsf(c.f0[k]) > big) { big = fabsf(c.f0[k]); GlideNote("look glide", c.fEl[k], pr, 3); }
    }
}

// the view: mode + source, anchor, offset, re-center, fade -> the view matrix rows, then the eye (ViewEye)
float LinkFace() { return s.link ? atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) : 0.f; }  // his facing
void CoreLook(float* mat, const Pad& pad, float mouseY, float mouseP, float gameYaw) {
    CoreLookState& c = g_cl;
    u64 now = Ticks();
    float dtRaw = c.tick ? static_cast<float>(now - c.tick) / static_cast<float>(TickFreq()) : 0.f;
    float dt = c.tick ? fminf(fmaxf(dtRaw, 1 / 240.f), 0.1f) : 1 / 30.f;
    bool hitch = !c.tick || dtRaw >= 0.1f;  // 1.12.139: a long view: no velocity measured
    bool firstView = !c.ok, modeChg = false;
    int prevSrc = -1;
    c.tick = now; c.dt = dt;
    g_glLog = GlideLogT{nullptr, 0, 0, 0};  // glides: this view's line (end of CoreLook)
    float gameP = asinf(fminf(fmaxf(-mat[9], -1.f), 1.f));
    if (!c.ok) {  // first view (first person on): from the game's view (OurView set s.look / s.pitch from it)
        float q[4];
        ViewQuat(s.look, s.pitch, q);
        for (int i = 0; i < 4; i++) c.qBase[i] = q[i];
        c.key = 255; c.src = CS_LOOK; c.set = CoreResolve(CM_FREE); c.prevOk = false;
        c.uY = c.uP = 0; for (int k = 0; k < 3; k++) { c.f[k] = 0; c.fEl[k] = -1; }
        c.rcV = 0; c.lastOk = false; c.t2On = false;
        for (int k = 0; k < 3; k++) { c.wAvg[k] = 0; c.cW[k] = 0; } c.cT = 0;
        c.ok = true;
    }
    // input (as the old free look: stick eased by turnEase, mouse direct)
    bool manual = fabsf(pad.rx) > g_tune.stickDead || fabsf(pad.ry) > g_tune.stickDead || mouseY != 0 || mouseP != 0;
    if (manual || pad.ls > g_tune.stickDead || (pad.buttons & 0xffff) || !s.inputTick) s.inputTick = now;
    if (manual) s.manualTick = now;
    float since = s.manualTick ? static_cast<float>(now - s.manualTick) / static_cast<float>(TickFreq()) : 1e9f;
    Trace('V');
    // head follow bookkeeping (s.special, s.sp, roll / flip cut, the head's frame) for the view, the eye and the body
    Special();
    int mode = g_core.mode;
    CoreSet set = CoreResolve(mode);
    int src = set.src;
    bool lockAim = mode == CM_AIM && src == CS_GAME;  // 1.12.65 (14e): aiming with a target held: the view = the game's aim
    // after aiming (as the old path: the aim ended, its re-center pending)
    bool aimNow = mode == CM_AIM && g_tune.aimGame != 0;
    if (c.aimWas && !aimNow) { s.afterAim = true; s.aimEndTick = now; }
    c.aimWas = aimNow;
    bool focusNow = mode == CM_TARGET || mode == CM_TALK;
    // 1.12.76 (step 2): on / When / Again of the aiming / damage entries (were rcAimOn + aimRcSpeed 0 / ragOn, aimAgain / ragAgain)
    if (aimNow || s.zl || focusNow || (s.special && !AddWalk()) || s.aimRc.on == 0 || s.aimRc.when == 0 || (s.aimRc.again != 0 && s.moving)) s.afterAim = false;
    if (aimNow || s.zl || focusNow || s.ragRc.on == 0 || s.ragRc.when == 0 || (s.ragRc.again != 0 && s.moving)) s.afterRag = false;
    if (aimNow || s.zl || focusNow || (s.afterEnt && s.entAfter.again != 0 && s.moving)) s.afterEnt = false;

    // 1.12.64: head motion added carries the mode too (it sits on the mode's anchor: Target / Guard under ZL)
    // 1.12.76 (step 2, user: shield + ZL pulled the view): the ZL window counts as a mode (+8): from Guard (shield up,
    // crawl) its Target pitch anchor came in without the view held, the view rode the game camera's pitch. Its end with
    // no target stays as 1.12.73 (the anchor eases back to level, zlEase)
    bool zlWin = CoreZlWin() && mode == CM_GUARD;
    u8 key = static_cast<u8>(src * 16 + (src == CS_LOOK || src == CS_GAME || src == CS_ADD ? mode + (zlWin ? 8 : 0) : 0));
    float ay, ap;
    CoreAnchor(src, mode, gameYaw, gameP, ay, ap);
    if (key != c.key && c.key != 255 && (c.key ^ key) == 8 && (c.key & 8)) c.key = key;  // the window's end, same mode
    if (key != c.key) {  // mode change: the view stays where it is
        c.qfOn = false;  // 1.12.178: what is left of a Look back rotation is in the view shown (qBase), taken from there
        modeChg = c.key != 255 && src != CS_AIM && !lockAim; prevSrc = c.key == 255 ? -1 : c.src;  // 1.12.139: a velocity carry is due (not the first view, not an aim entry)
        int psrc = c.key == 255 ? -1 : c.src, pmode = c.key == 255 ? CM_FREE : c.key % 8;
        const CoreSet& ps = c.set;
        bool pHead = psrc == CS_HEAD || psrc == CS_ADD;
        float e[3];
        // your look before a head-led action (Look back): its target (anchor + offset, no fade, world) and, for a mode
        // anchored on his facing, the offset itself. 1.12.64: also from an anchored mode (Guard / Target / talk), and
        // taken over from head motion added (your look is live there, CS_ADD below keeps it current)
        if ((src == CS_HEAD || src == CS_ADD) && psrc >= 0 && !pHead) {
            c.prevY = Wrap(c.aY + c.uY); c.prevP = c.aP + c.uP; c.prevOffY = c.uY; c.prevOffP = c.uP; c.prevFace = LinkFace();
            c.prevAnch = psrc != CS_AIM && !CoreWorld(psrc, pmode); c.prevOk = true;
        }
        bool back = false;
        if (psrc == CS_HEAD && g_tune.log != 0) FP_LOG("[oot_first_person] glued: his turn kept out %.0f deg as %s", c.hSteer * 180 / PI, s.asName ? s.asName : "-");
        if (src == CS_HEAD) {
            c.hFaceLast = LinkFace(); c.hSteer = 0;  // 1.12.115 / 1.12.123
            float ic[4], r[4]; QConj(s.qHead, ic); QMul(ic, c.qBase, r); EulerOf(r, e);
            c.uY = c.uP = 0; c.f[0] = e[0]; c.f[1] = e[1]; c.f[2] = e[2]; c.fEl[0] = c.fEl[1] = c.fEl[2] = -1; c.fT = set.in; c.fS = set.gS; c.fE = set.gE;
        } else {
            float qb[4], ic[4];
            if (src == CS_ADD) { QConj(s.qAddW, ic); QMul(ic, c.qBase, qb); } else for (int i = 0; i < 4; i++) qb[i] = c.qBase[i];
            EulerOf(qb, e);
            float vy = Wrap(e[0] - PI), vp = e[1];
            // the aim starts at the view shown (T2); 1.12.65: its pitch store holds that pitch 0.3 s (AimLook), what is
            // left between the view and the aim glides out (after AimLook below)
            c.aimEntry = src == CS_AIM;
            if (src == CS_AIM) {
                s.look = vy; s.pitch = vp; ay = vy; ap = vp;
                c.aimEY = vy; c.aimEP = vp; c.aimP0 = vp; c.aimT0 = now; c.aimHold = true; c.aimGlide = false;
            }
            // 1.12.115 (user: walking glued, a small turn ran away): your turn during the glued view steered him (prevY +
            // uY): Look back returns to that
            if (psrc == CS_HEAD && c.prevOk) { c.prevY = Wrap(c.prevY + c.uY); c.prevOffY += c.uY; }
            back = pHead && !ps.keep && c.prevOk;
            if (back) {  // Look back: your look before the action; the rest glides out over its Glide back
                if (c.prevAnch && !CoreWorld(src, mode)) { c.uY = c.prevOffY; c.uP = c.prevOffP; }  // both on his facing: the offset
                else {
                    // 1.12.140 (user: a grab turned him 180 deg, the view swung back to a direction now behind him): the look ends
                    // at the same angle from his body as before: the old target turned by what the game turned him meanwhile (not
                    // the turn he made while you steered him, a glued view's c.hSteer: prevY already carries it)
                    float ty = c.prevY, gt = 0;
                    if (g_tune.backBody != 0) {
                        float fNow = LinkFace();
                        gt = Wrap(fNow - c.prevFace);
                        if (psrc == CS_HEAD) gt = Wrap(gt - c.hSteer);
                        if (fabsf(gt) < 3 * PI / 180) gt = 0;
                        ty = Wrap(c.prevY + gt);
                        if (gt != 0 && g_tune.log != 0)
                            FP_LOG("[oot_first_person] core look back: the game turned him %.0f deg (facing %.0f -> %.0f, steered %.0f): look %.0f -> %.0f as %s",
                                   gt * 180 / PI, c.prevFace * 180 / PI, fNow * 180 / PI, (psrc == CS_HEAD ? c.hSteer : 0.f) * 180 / PI, c.prevY * 180 / PI, ty * 180 / PI, CS_NAME[psrc]);
                    }
                    c.uY = Wrap(ty - ay); c.uP = c.prevP - ap;
                }
                c.f[0] = Wrap(vy - ay - c.uY); c.f[1] = vp - ap - c.uP; c.f[2] = e[2]; c.fEl[0] = c.fEl[1] = c.fEl[2] = -1; c.fT = ps.out; c.fS = ps.gS; c.fE = ps.gE;
                // 1.12.178 (user rec 2026-11-28 22:58, backflip: the view came back in a sideways arc): the glide back as one
                // rotation instead of yaw / pitch / roll each on its own (yaw -115 / pitch -67 / roll 176 at the flip's cut
                // swept 174 deg sideways, the last 59 deg after the pitch was level). From the look's target to the view
                // shown, view-local (the anchor may move meanwhile), slerped out
                if (src != CS_ADD) {
                    float et[3] = {Wrap(ay + c.uY + PI), fminf(fmaxf(ap + c.uP, -1.45f), 1.45f), 0}, qt[4], it[4];
                    QEuler(et, qt); QConj(qt, it); QMul(it, c.qBase, c.qf);
                    if (c.qf[3] < 0) for (int i = 0; i < 4; i++) c.qf[i] = -c.qf[i];
                    c.qfAng = 2 * acosf(fminf(c.qf[3], 1.f));
                    c.f[0] = c.f[1] = c.f[2] = 0;
                    c.qfOn = c.qfAng > 1e-4f; c.qfLeft = 1; c.qfEl = 0; c.qfT = ps.out; c.qfS = ps.gS; c.qfE = ps.gE;
                    if (g_tune.log != 0) FP_LOG("[oot_first_person] core look back as one rotation: %.1f deg over %.2f s", c.qfAng * 180 / PI, c.qfT);
                }
            } else if (pHead || psrc < 0) {  // keep where the head looked / first view: the view stays, no fade
                c.uY = Wrap(vy - ay); c.uP = vp - ap;
                c.f[0] = c.f[1] = 0; c.f[2] = e[2]; c.fEl[0] = c.fEl[1] = c.fEl[2] = -1; c.fT = pHead ? ps.out : 0.3f;
                c.fS = pHead ? ps.gS : -1; c.fE = pHead ? ps.gE : -1;
            } else {  // 1.12.64 look -> look: your look's target carries over; what is left of a fade keeps gliding
                c.uY = Wrap(c.aY + c.uY - ay); c.uP = c.aP + c.uP - ap;
            }
            c.aY = ay; c.aP = ap;
            if (src == CS_AIM) { c.uY = c.uP = 0; c.f[0] = c.f[1] = 0; }
            // 1.12.65: into the lock-on aim the view stays, then glides onto the game's aim (the target) over 0.3 s
            if (lockAim) { c.uY = c.uP = 0; c.f[0] = Wrap(vy - ay); c.f[1] = vp - ap; c.fEl[0] = c.fEl[1] = -1; c.fT = 0.3f; c.fS = c.fE = -1; }
        }
        c.rcV = 0; c.modeTick = now; c.looked = 0;
        c.entryTurn = set.rcOn && set.rcEntry && set.rc.start != 0;
        if (g_tune.log != 0)
            FP_LOG("[oot_first_person] core look %s%s src %s <- %s anchor %.1f %.1f off %.1f %.1f fade %.1f %.1f %.1f over %.2f s back %d limit %s rc %s %d",
                   CORE_MODE[mode].name, zlWin ? " (zl window)" : "", CS_NAME[src], psrc >= 0 ? CS_NAME[psrc] : "-", ay * 180 / PI, ap * 180 / PI, c.uY * 180 / PI,
                   c.uP * 180 / PI, c.f[0] * 180 / PI, c.f[1] * 180 / PI, c.f[2] * 180 / PI, c.fT, (int)back,
                   CL_NAME[set.limit], set.rcFrom, (int)set.rcOn);  // 1.12.76 (step 2): limit + re-center in force
        if (src == CS_AIM) { c.t2On = true; c.t2T0 = now; c.t2Y = c.lastY; c.t2P = c.lastP; c.t2Max = 0; }
        c.key = key; c.src = static_cast<u8>(src); c.changeAge = 0;
    } else if (c.changeAge < 255) c.changeAge++;
    c.set = set;
    c.rcRan = false;

    // the aim (old code, unchanged): also ends the mouse loop when not aiming
    bool aimed = AimLook(mat, pad, now, gameYaw);
    if (src == CS_AIM && aimed) {
        // 1.12.65 (14e, T2): the aim's start: what is left between the view shown and the aim glides out over the entry's
        // fade in; the hold's end (0.3 s, not your look) hands the pitch to the game's, the step glides too
        if (c.aimEntry) {
            c.f[0] = Wrap(c.aimEY - s.look); c.f[1] = c.aimEP - s.pitch; c.fEl[0] = c.fEl[1] = -1; c.fT = fmaxf(set.in, 0.05f); c.fS = set.gS; c.fE = set.gE;
            c.aimEntry = false;
            if (g_tune.log != 0)
                FP_LOG("[oot_first_person] core aim start view %.1f %.1f aim %.1f %.1f glide %.1f %.1f over %.2f s", c.aimEY * 180 / PI,
                       c.aimEP * 180 / PI, s.look * 180 / PI, s.pitch * 180 / PI, c.f[0] * 180 / PI, c.f[1] * 180 / PI, c.fT);
        } else if (c.aimGlide) {
            c.f[1] += c.aP - s.pitch; c.aimGlide = false;
            if (g_tune.log != 0) FP_LOG("[oot_first_person] core aim hold end: pitch %.1f -> game %.1f, glides", c.aP * 180 / PI, s.pitch * 180 / PI);
        }
        c.aY = s.look; c.aP = s.pitch; c.uY = c.uP = 0;
    }

    // anchors that move: Target / talk / game camera eased (share 0.25 per view, at most rcCap); Guard follows his
    // facing 1:1 but a jump (> 10 deg in one view: the ZL snap to the view) stays in your offset (the view holds)
    if (src == CS_LOOK || src == CS_GAME || src == CS_ADD) {
        float cap = fmaxf(g_tune.rcCap, 0.1f) * PI / 180;
        if (lockAim) { c.aY = ay; c.aP = ap; }  // 1.12.65: 1:1 on the game's aim (the crosshair on the target); the entry glides
        else if (src == CS_GAME || mode == CM_TARGET || mode == CM_TALK) {
            float dy = Wrap(ay - c.aY), dp = ap - c.aP;
            c.aY = Wrap(c.aY + fminf(fmaxf(dy * 0.25f, -cap), cap)); c.aP += fminf(fmaxf(dp * 0.25f, -cap), cap);
        } else if (mode == CM_GUARD) {
            float dy = Wrap(ay - c.aY);
            if (fabsf(dy) > 10.f * PI / 180) c.uY = Wrap(c.uY - dy);
            c.aY = ay;
            // 1.12.73 (user: ZL offset came in late): in the undecided window the pitch anchor eases like Target's; after a
            // 'no target' it eases back to level (no 1:1 jump) until it is there
            if (zlWin || c.zlEase) {
                float dp = ap - c.aP;
                c.aP += fminf(fmaxf(dp * 0.25f, -cap), cap);
                c.zlEase = zlWin || fabsf(ap - c.aP) > 0.002f;
            } else c.aP = ap;
        } else { c.aY = ay; c.aP = ap; }
    }

    // your offset: stick / mouse (not while aiming: the aim takes them; 1.12.65: the lock-on aim is the game's)
    // 1.12.76 (step 2): Look limit Locked with your look / head motion added: no input (the view eases onto his facing)
    bool lockIn = set.limit == CL_LOCK && (src == CS_LOOK || src == CS_ADD);
    if (lockIn) s.yawVel = s.pitVel = 0;
    float preY = c.uY, preP = c.uP;  // 1.12.155: before your input (the neck limit stops your look at its edge)
    if (src != CS_AIM && !lockAim && !lockIn) {
        float wy = fabsf(pad.rx) > g_tune.stickDead ? -pad.rx * TV(V_TURN) : 0;
        float wp = fabsf(pad.ry) > g_tune.stickDead ? pad.ry * TV(V_PITCH) : 0;
        float te = fminf(fmaxf(TV(V_EASE), 0.01f), 1.f);
        s.yawVel += (wy - s.yawVel) * te; s.pitVel += (wp - s.pitVel) * te;
        float dY = mouseY + s.yawVel, dP = mouseP + s.pitVel;
        c.uY = Wrap(c.uY + dY); c.uP += dP;
        if (manual) c.looked += fabsf(dY) + fabsf(dP);
    }
    // limits: free / neck cone / locked. Glued: hard (it starts at 0); look modes: eased back to the edge (at most
    // rcCap per view), as the old ZL / Z-target cone
    {
        float cap = fmaxf(g_tune.rcCap, 0.1f) * PI / 180;
        if (src == CS_HEAD) {
            float ym = 2.f, yr = 2.f, pu = 1.4f, pdn = 1.4f;
            if (set.limit == CL_NECK) { ym = NeckDeg(set.nY, 0, true) * PI / 180; yr = NeckDeg(set.nR, 0, true) * PI / 180; pu = NeckDeg(set.nU, 1, true) * PI / 180; pdn = NeckDeg(set.nD, 2, true) * PI / 180; }  // 1.12.121: the entry's own; 1.12.155: left / right
            if (set.limit == CL_LOCK) ym = yr = pu = pdn = 0;
            c.uY = fminf(fmaxf(c.uY, -yr), ym); c.uP = fminf(fmaxf(c.uP, -pdn), pu);
        } else if ((src == CS_LOOK || src == CS_ADD) && set.limit != CL_FREE) {  // 1.12.76 (step 2): + head motion added, Locked
            float ym = 0, yr = 0, pu = 0, pdn = 0;
            if (set.limit == CL_NECK) { ym = NeckDeg(set.nY, 0, false) * PI / 180; yr = NeckDeg(set.nR, 0, false) * PI / 180; pu = NeckDeg(set.nU, 1, false) * PI / 180; pdn = NeckDeg(set.nD, 2, false) * PI / 180; }  // 1.12.121: the entry's own; 1.12.155: left (+) / right
            // 1.12.155 (user: the neck sliders felt off): your own look stops at the edge (was: pushed past it, then eased
            // back = rubbery); what lies past it without your input (a mode change keeps the view, the anchor moved) still
            // eases back below. Yaw (+ = left): at most what it was before your input when that was already past
            if (c.uY > ym && c.uY > preY) c.uY = fmaxf(Wrap(preY), ym);
            if (c.uY < -yr && c.uY < preY) c.uY = fminf(Wrap(preY), -yr);
            if (c.uP > pu && c.uP > preP) c.uP = fmaxf(preP, pu);
            if (c.uP < -pdn && c.uP < preP) c.uP = fminf(preP, -pdn);
            float ex = c.uY > ym ? c.uY - ym : (c.uY < -yr ? c.uY + yr : 0);
            c.uY = Wrap(c.uY - fminf(fmaxf(ex * 0.3f, -cap), cap));
            if (ex * s.yawVel > 0) s.yawVel = 0;
            float ep = c.uP > pu ? c.uP - pu : (c.uP < -pdn ? c.uP + pdn : 0);
            c.uP -= fminf(fmaxf(ep * 0.3f, -cap), cap);
            if (ep * s.pitVel > 0) s.pitVel = 0;
        }
        if (src != CS_HEAD && src != CS_AIM) c.uP = fminf(fmaxf(c.uP, -1.4f - c.aP), 1.4f - c.aP);
    }

    // 1.12.64: under head motion added your look is live: Look back after it (or a glued action from it) = your look now
    if (src == CS_ADD) {
        c.prevY = Wrap(c.aY + c.uY); c.prevP = c.aP + c.uP; c.prevOffY = c.uY; c.prevOffP = c.uP; c.prevFace = LinkFace();
        c.prevAnch = !CoreWorld(src, mode); c.prevOk = true;
    }
    // the re-center stepper
    bool world = CoreWorld(src, mode);
    if (src != CS_AIM && !lockAim && set.rcOn) {
        float face = s.drawOk ? s.drawYaw : atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348));
        float ty = world ? face : 0.f, tp = world ? g_tune.pitchHome * PI / 180 : 0.f;
        if (zlWin) ty = c.uY;  // 1.12.73 (user: ZL offset came in late): undecided window: pitch only, yaw stays Guard's
        if (c.entryTurn && c.looked > fmaxf(g_tune.rcCancel, 0.f) * PI / 180) c.entryTurn = false;
        u64 t0 = set.rcFrom[0] == 'e' ? s.entTick : c.modeTick;
        if (c.entryTurn || CoreRcGate(set.rc, t0, now, manual, since)) {
            CoreRcStep(ty, tp, set.rc, set.rcFrom);
            if (fabsf(Wrap(ty - c.uY)) < 0.02f && (set.rc.level <= 0 || fabsf(tp - c.uP) < 0.02f)) c.entryTurn = false;
        }
    }
    // 1.12.78: or riding and moving (held on the horse: RideStep). Menu v2 step 7 / 8: the grid's View follows walk
    // (third person: the View tab's Follow behind is the same value, tpRc)
    {   // 1.12.87 (user: View follows walk not working in third person): log=1, every 10th movement update while walking
        static u32 fwN = 0;
        if (g_tune.log != 0 && s.moving && s.moves != fwN && s.moves % 10 == 0) {
            fwN = s.moves;
            FP_LOG("[oot_first_person] walk follow view %d world %d src %s mode %s held %d zl %d special %d feat %d since %.2f vel %.2f sa %.0f",
                   FeatView(), world, CS_NAME[src], CORE_MODE[mode].name, s.held, s.zl, s.special, FeatOn(FT_RC), since,
                   s.turnVel * 180 / PI, s.sa * 180 / PI);
        }
    }
    // 1.12.129 (user: Steady + some head motion in Stand, walk, run had no walking re-center): head motion added in basic
    // movement (AddWalk) gets the walk follow and the pending re-centers (after aiming / getting up / an action) as Steady
    bool addWalk = src == CS_ADD && AddWalk();
    if (!(world && (src == CS_LOOK || addWalk))) s.rcBtn = false;  // 1.12.177: a button re-center ends with its mode
    if (world && (src == CS_LOOK || addWalk)) CoreFree(pad, now, manual, since, ((s.moving && !s.held) || s.rideMove) && !s.zl && (!s.special || addWalk) && mode != CM_AIM && FeatOn(FT_RC));
    else { s.walkRc = false; s.turnVel = s.pitchVel = 0; g_ride = {0, 0, 0, 0, false}; }
    if (!c.rcRan) c.rcV = 0;
    c.rcLast = c.rcRan;
    CoreFade(dt);

    // compose
    float q[4];
    float oy = c.uY + c.f[0], op = c.uP + c.f[1], orl = c.f[2];
    if (src == CS_HEAD) {
        // 1.12.115: your turn minus his own turn since the glued view began: walking, he turns to where you steer and the
        // view settles on his eyes; standing, your turn looks around as before (was: your turn on top of his, which the
        // game camera's own steering turned again). 1.12.123 (user: climbing down a ledge, ClimbWait -> GroundDownToWall,
        // the view did not turn with his head): only his turn while you steer him counts (stick / moving, not on a wall or
        // ladder); a turn the game makes by itself (the 180 deg onto the wall / ladder) stays in the view with his head
        float fNow = LinkFace(), fStep = Wrap(fNow - c.hFaceLast);
        c.hFaceLast = fNow;
        int hg = s.spRule >= 0 ? HF_NAMES[s.spRule].group : -1;
        // 1.12.179 (user rec 23:13, ragdolled: the view twisted on his head): only while you steer him (stick out), never a
        // ragdoll or its get-up: the physics' jumps of his facing (up to 38 deg per update) with his drift speed (s.moving)
        // added up here and were taken out as a yaw in the head's frame
        if (s.moving && !s.held && s.ls > g_tune.moveDead && !RagdollOrGetUp(s.asName) && hg != HF_CLIMB && hg != HF_LADDER)
            c.hSteer = Wrap(c.hSteer + fStep);
        float e[3] = {Wrap(oy - c.hSteer), op, orl}, qo[4];
        QEuler(e, qo); QMul(s.qHead, qo, q);
    } else {
        float e[3] = {Wrap(c.aY + oy + PI), fminf(fmaxf(c.aP + op, -1.45f), 1.45f), orl}, qv[4];
        QEuler(e, qv);
        if (src == CS_ADD) QMul(s.qAddW, qv, q); else for (int i = 0; i < 4; i++) q[i] = qv[i];
        if (c.qfOn) {  // 1.12.178: the Look back rotation, slerped out (at most rcCap per view)
            c.qfEl += dt;
            float left = 1 - GlideP(c.qfEl / fmaxf(c.qfT, 0.05f), c.qfS, c.qfE), cap = fmaxf(g_tune.rcCap, 0.1f) * PI / 180;
            if ((c.qfLeft - left) * c.qfAng > cap) left = c.qfLeft - cap / c.qfAng;
            c.qfLeft = fmaxf(left, 0.f);
            if (c.qfLeft <= 1e-4f) c.qfOn = false;
            else {
                const float id[4] = {0, 0, 0, 1};
                float qd[4], r[4];
                QSlerp(id, c.qf, c.qfLeft, qd); QMul(q, qd, r);
                for (int i = 0; i < 4; i++) q[i] = r[i];
                GlideNote("look back", c.qfEl, 1 - c.qfLeft, 3);
            }
        }
    }
    if ((src == CS_HEAD || src == CS_ADD) && (set.tilt != 0 || set.turn != 0)) {  // the entry's tilt / turn, faded in with it
        float pr = GlideP(static_cast<float>(now - c.modeTick) / static_cast<float>(TickFreq()) / fmaxf(set.in, 0.01f), set.gS, set.gE);
        float v[3] = {set.turn * PI / 180 * pr, set.tilt * PI / 180 * pr, 0}, qv[4], r[4];
        QEuler(v, qv); QMul(q, qv, r);
        for (int i = 0; i < 4; i++) q[i] = r[i];
    }
    // 1.12.139 (user: the camera's speed jumps at a mode change): the view's speed carries through a mode change. A small
    // extra turn (cW * t * exp(-t / tau), world frame) is added for ~6 tau; at the change it starts at the difference
    // between the speed before (wAvg: the shown view's, averaged) and the new mode's own speed this view, so the view
    // keeps its speed, the extra brakes out and the fade still does the positional glide. Quaternions: no Euler rates
    {
        float ic[4], dq[4], wNew[3];
        QConj(c.qBase, ic); QMul(q, ic, dq); QLog(dq, wNew);  // the raw view's step since the last one shown
        for (int k = 0; k < 3; k++) wNew[k] /= dt;
        float cr = fminf(fmaxf(g_tune.carry, 0.f), 1.f), tau = fminf(fmaxf(g_tune.carryTau, 0.02f), 0.5f), cmax = fminf(fmaxf(g_tune.carryMax, 0.f), 1080.f) * PI / 180;
        if (modeChg && !hitch && cr > 0) {
            float w[3], l = 0;
            for (int k = 0; k < 3; k++) { w[k] = (c.wAvg[k] - wNew[k]) * cr; l += w[k] * w[k]; }
            l = sqrtf(l);
            if (l > cmax) { for (int k = 0; k < 3; k++) w[k] *= cmax / l; l = cmax; }
            if (l < 20 * PI / 180) { for (int k = 0; k < 3; k++) w[k] = 0; l = 0; }
            for (int k = 0; k < 3; k++) c.cW[k] = w[k];
            c.cT = 0;
            if (l > 0 && g_tune.log != 0) {
                float b0 = sqrtf(c.wAvg[0] * c.wAvg[0] + c.wAvg[1] * c.wAvg[1] + c.wAvg[2] * c.wAvg[2]);
                float n0 = sqrtf(wNew[0] * wNew[0] + wNew[1] * wNew[1] + wNew[2] * wNew[2]);
                FP_LOG("[oot_first_person] core carry %.0f deg/s (before %.0f, new %.0f) tau %.2f s mode %s src %s <- %s as %s",
                       l * 180 / PI, b0 * 180 / PI, n0 * 180 / PI, tau, CORE_MODE[mode].name, CS_NAME[src],
                       prevSrc >= 0 ? CS_NAME[prevSrc] : "-", s.asName ? s.asName : "-");
            }
        } else if (modeChg || (prevSrc >= 0 && (src == CS_AIM || lockAim))) { for (int k = 0; k < 3; k++) c.cW[k] = 0; c.cT = 0; }  // a hitch / off / an aim entry (T2: the aim starts at the view shown): no carry; the old one ends
        if (c.cW[0] != 0 || c.cW[1] != 0 || c.cW[2] != 0) {
            c.cT += dt;
            if (c.cT > 6 * tau) { for (int k = 0; k < 3; k++) c.cW[k] = 0; }
            else {
                float f = c.cT * expf(-c.cT / tau), b[3] = {c.cW[0] * f, c.cW[1] * f, c.cW[2] * f}, qb[4], r[4];
                QFromVec(b, qb); QMul(qb, q, r);
                for (int i = 0; i < 4; i++) q[i] = r[i];
            }
        }
        // the shown view's speed (with the carry), averaged: "the velocity before" at the next change
        QConj(c.qBase, ic); QMul(q, ic, dq); QLog(dq, wNew);
        for (int k = 0; k < 3; k++) c.wAvg[k] = (firstView || hitch) ? 0.f : 0.5f * c.wAvg[k] + 0.5f * wNew[k] / dt;
    }
    for (int i = 0; i < 4; i++) c.qBase[i] = q[i];
    NormalLayer();  // Normal entries: its eased camera offset (the eye) and tilt / turn (added here)
    if ((s.nTT[0] != 0 || s.nTT[1] != 0) && s.tpW < 1) {  // 1.12.98 (user): an animation's tilt / turn in first person only
        float fo = 1 - fmaxf(s.tpW, 0.f);
        float v[3] = {s.nTT[0] * fo * PI / 180, s.nTT[1] * fo * PI / 180, 0}, qv[4], r[4];
        QEuler(v, qv); QMul(q, qv, r);
        for (int i = 0; i < 4; i++) q[i] = r[i];
    }
    if (TV(V_NOROLL) >= 0.5f) {  // menu v2 step 4 (General "Never tilt the horizon"): the view shown keeps its yaw / pitch, no roll
        float e[3];
        EulerOf(q, e); e[2] = 0; QEuler(e, q);
    }
    for (int i = 0; i < 4; i++) s.qShown[i] = q[i];
    float ex[3] = {1, 0, 0}, ey[3] = {0, 1, 0}, ez[3] = {0, 0, 1}, r[3], u[3], b[3];
    QRot(q, ex, r); QRot(q, ey, u); QRot(q, ez, b);
    s.fy = -b[1];
    s.shownYaw = atan2f(-b[0], -b[2]); s.shownPitch = asinf(fminf(fmaxf(-b[1], -1.f), 1.f));
    const float* rows[3] = {r, u, b};
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) mat[4 * i + k] = rows[i][k];
    // your look for the rest of the mod (body turn, camSync's yaw = his steering): Free = your offset (no fade, no head
    // motion: 1.12.18); Guard / Target / talk / game camera = the view shown; glued = your look before the action
    if (src == CS_HEAD) { if (c.prevOk) { s.look = Wrap(c.prevY + c.uY); s.pitch = c.prevP; } }  // 1.12.115: + your turn since (steers him)
    else if (src == CS_AIM) {}
    else if (world) { s.look = c.uY; s.pitch = c.uP; }
    else { s.look = s.shownYaw; s.pitch = s.shownPitch; }

    // checks: T1 (a view change > 5 deg in one view without your input), T2 (aim start: how far the view moves)
    if (c.lastOk) {
        float d = fmaxf(fabsf(Wrap(s.shownYaw - c.lastY)), fabsf(s.shownPitch - c.lastP)) * 180 / PI;
        if (d > 5.f && !manual) {
            c.jumps++; c.jumpLast = d; c.jumpAge = c.changeAge; c.jumpSrc = static_cast<u8>(src); c.jumpMode = static_cast<u8>(mode);
            if (g_tune.log != 0)
                FP_LOG("[oot_first_person] core jump %.1f deg mode %s src %s %u views after a mode change fade %.1f %.1f %.1f as %s",
                       d, CORE_MODE[mode].name, CS_NAME[src], c.changeAge, c.f[0] * 180 / PI, c.f[1] * 180 / PI, c.f[2] * 180 / PI,
                       s.asName ? s.asName : "-");
        }
    }
    if (c.t2On) {
        float cp = cosf(c.t2P), cq = cosf(s.shownPitch);
        float f0[3] = {cp * sinf(c.t2Y), sinf(c.t2P), cp * cosf(c.t2Y)}, f1[3] = {cq * sinf(s.shownYaw), sinf(s.shownPitch), cq * cosf(s.shownYaw)};
        float dd = fminf(fmaxf(f0[0] * f1[0] + f0[1] * f1[1] + f0[2] * f1[2], -1.f), 1.f);
        c.t2Max = fmaxf(c.t2Max, acosf(dd) * 180 / PI);
        if (manual) c.t2Looked = true;
        if (static_cast<float>(now - c.t2T0) / static_cast<float>(TickFreq()) > 0.5f || src != CS_AIM) {
            c.t2On = false; c.t2Last = c.t2Max; c.t2Valid = !c.t2Looked; c.t2Looked = false;
            if (g_tune.log != 0) FP_LOG("[oot_first_person] core T2 aim start: the view moved up to %.1f deg in 0.5 s%s", c.t2Max, c.t2Valid ? "" : " (you looked meanwhile)");
        }
    }
    // glides (log): one line per view while a glide or re-center runs: kind, s since its start, progress 0..1, the view
    // (yaw, pitch deg) and its change this view
    if (g_tune.log != 0 && g_glLog.prio > 0 && c.lastOk)
        FP_LOG("[oot_first_person] glide %s%s t %.2f p %.3f view %.1f %.1f step %+.2f %+.2f", g_glLog.prio == 4 ? "re-center " : "",
               g_glLog.kind, g_glLog.el, g_glLog.pr, s.shownYaw * 180 / PI, s.shownPitch * 180 / PI,
               Wrap(s.shownYaw - c.lastY) * 180 / PI, (s.shownPitch - c.lastP) * 180 / PI);
    c.lastY = s.shownYaw; c.lastP = s.shownPitch; c.lastOk = true;
    ViewEye(mat, now);
}

// sync out, at the start of the game camera's update: the axes you own (1.12.61 phase 14b). Free / head motion: yaw
// (your look, his steering) + pitch; Guard and glued: pitch (as the old ZL / head follow); Target / talk / aim / game
// camera: nothing (read from the game). Pitch floor and distance as camSync (camPitchMin, camDist)
void CoreSyncOut(uintptr_t p) {
    const CoreLookState& c = g_cl;
    if (!c.ok) return;
    int src = c.src, mode = g_core.mode;
    float pt = fminf(fmaxf(-s.shownPitch * 180 / PI, fmaxf(g_tune.camPitchMin, -85.f)), 89.f);
    // 1.12.177 (user rec 2 2026-11-28 22:38, R3 / ZL with our third person): the game's re-center (state 0) and Z-target
    // (state 2) run their own blend from the values they find; our yaw / pitch / distance written into it every update
    // collapsed its camera to 0.01 m (inside him: he faded out, the fog changed) and turned its re-center back at once.
    // Any state but following (3 / 4): nothing written, the game camera is the game's. Back to following: the writes
    // glide from where the game left it to ours over SYNC_RESUME s (as the switch in, syncP0 / Y0 / D0)
    constexpr float SYNC_RESUME = 0.3f;
    u32 st = Rd<u32>(p + 0x204);
    u64 now = Ticks();
    if (st != 3 && st != 4) {
        if (!s.syncPaused && g_tune.log != 0) FP_LOG("[oot_first_person] sync paused: game camera state %u", st);
        s.syncPaused = true;
        return;
    }
    if (s.syncPaused) {
        s.syncPaused = false; s.syncResT = now;
        s.syncP0 = Rd<float>(p + 0x18c); s.syncY0 = Rd<float>(p + 0x1a4) * PI / 180; s.syncD0 = Rd<float>(p + 0x1c4);
        if (g_tune.log != 0) FP_LOG("[oot_first_person] sync resumes from game camera pitch %.1f yaw %.1f dist %.2f", s.syncP0, s.syncY0 * 180 / PI, s.syncD0);
    }
    // 1.12.115: glued (CS_HEAD) too: the game camera (his steering) on your look, not left to turn on its own
    bool yaw = (CoreWorld(src, mode) || (src == CS_HEAD && c.prevOk)) && !s.zl && !s.held, pitch = yaw || src == CS_HEAD || (src == CS_LOOK && mode == CM_GUARD);
    // 1.12.80 (OG glide): the switch in drew the game camera, then this sync moved it at once to the pitch floor
    // (camPitchMin 25, third person ~5) and camDist (2.05, third person ~4.5): at the glide's start, where the view is
    // still the game's, that lurch up and in was the cut. From its own values at the switch to ours with the glide
    // (camW); from the end of the switch in (camW 1) exactly as before
    if (!s.syncCap) {
        s.syncP0 = Rd<float>(p + 0x18c); s.syncY0 = Rd<float>(p + 0x1a4) * PI / 180; s.syncD0 = Rd<float>(p + 0x1c4);
        s.syncCap = true;
        if (g_tune.log != 0)
            FP_LOG("[oot_first_person] switch in: game camera pitch %.1f yaw %.1f dist %.2f, sync glides to pitch %.1f dist %.2f", s.syncP0,
                   s.syncY0 * 180 / PI, s.syncD0, pt, g_tune.camDist);
    }
    float w = fminf(fmaxf(s.camW, 0.f), 1.f);
    if (s.syncResT) {
        float rw = static_cast<float>(now - s.syncResT) / static_cast<float>(TickFreq()) / SYNC_RESUME;
        if (rw >= 1) s.syncResT = 0;
        else w = fminf(w, GlideP(fmaxf(rw, 0.f), -1, -1));
    }
    if (pitch) {
        *P<float>(p + 0x18c) = w >= 1 ? pt : s.syncP0 + (pt - s.syncP0) * w;
        // menu v2 step 8 (Stop at walls): in third person the game's camera is asked for our distance (TpWall reads how far it got)
        float cd = g_tune.camDist;
        if (g_tune.tpWall != 0 && s.tpW > 0) cd += (TpUse(TA_DIST) - cd) * fminf(s.tpW, 1.f);  // (horse camera: TpUse)
        if (cd > 0) *P<float>(p + 0x1c4) = w >= 1 ? cd : s.syncD0 + (cd - s.syncD0) * w;
    }
    if (yaw) {
        // 1.12.144: riding, without the stick's look into the turn (g_ride.off): his steering as before it
        float ty = Wrap(s.look - (s.riding && g_ride.on && CoreWorld(src, mode) ? g_ride.off : 0.f) + PI);
        *P<float>(p + 0x1a4) = (w >= 1 ? ty : Wrap(s.syncY0 + Wrap(ty - s.syncY0) * w)) * 180 / PI;
    }
}
