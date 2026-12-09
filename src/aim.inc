// aim.inc (part of main.cpp, included there in this order; split 1.12.109): the view while aiming a ranged item, the
// mouse aim loop
// 1.12.61: the aim view (1.10.23 aimGame, 1.12.57-58 mouse loop), moved out of OurView unchanged; true = the view is the aim
// 1.12.176 (user, Longshot nightly rec 1 21:08: the second aim turned the view 134 deg by itself): AimLook runs only while
// our view is live, and the aim's end switches first person off in the same update, so the loop never saw its end: it
// kept its yaw target (-149 deg) and its stick, and the next aim went on from them. OnView ends them when not live
void AimLoopEnd([[maybe_unused]] u64 now) {
#ifdef HOOKSHOT
    if (s.alOn) { FP_LOG("[oot_first_person] aimloop end after %.2f s (first person off)", static_cast<float>(now - s.alT0) / static_cast<float>(TickFreq())); s.alOn = false; AimStick(0, false); }
#endif
    if (s.apOn) { FP_LOG("[oot_first_person] aimpitch end (first person off)"); s.apOn = false; AimStickY(0, false); }  // 1.12.189: both platforms
    s.apDone = false;
}

bool AimLook(float* mat, const Pad& pad, u64 now, float gameYaw) {
    bool aimed = false;
    static u64 aimT0; static bool aimWas = false;  // 1.12.43 aim entry log
    // 1.12.57 mouse aim, closed loop (Hookshot): our aim yaw follows the mouse; the error to his measured facing becomes
    // the right stick X the game turns him with (PD: stick = sign * (K * err - D * rate)); pitch goes into the aim's store
    bool loopNow = false; [[maybe_unused]] int lmdx = 0, lmdy = 0;
#ifdef HOOKSHOT
    // 1.12.65 (14e): not with a target held (the game's lock-on aim turns him and its camera to the target)
    if (FeatOn(FT_AIM) && g_tune.aimGame != 0 && s.ranged && s.link && !s.special && !g_core.aimLock && AimMouseAvail()) {
        loopNow = true;
        AimMouse(&lmdx, &lmdy);
        if (MenuOpen()) lmdx = lmdy = 0;
        // 1.12.58 (log aimloop-rec1: in BowCharge / BowShoot / LockOnWait the stick turns the aim camera, not his body
        // (body 0-9 deg/s, camera spinning at full stick; only LockOnTurn turns him, up to 630 deg/s); the arrow flies
        // along the aim camera): the loop measures the aim camera's yaw (its matrix before ours), not his facing
        // (aimLoopCam 0 = his facing as in 1.12.57)
        float face = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348));
        float meas = g_tune.aimLoopCam != 0 ? gameYaw : face;
        float ldt = s.alOn ? static_cast<float>(now - s.lpTick) / static_cast<float>(TickFreq()) : 1 / 30.f;
        ldt = fminf(fmaxf(ldt, 1 / 240.f), 0.1f);
        if (!s.alOn) {
            // 1.12.58 (user: aiming pulled the view to his body): the aim starts where you look; the loop turns the aim there
            s.alOn = true; s.alT0 = now; s.alFace = meas; s.alYaw = s.lookOk ? s.look : meas;
            lmdx = lmdy = 0;   // 1.12.150: counts left from before the aim (walking) are not an aim move
            float mY = 0, mP = 0; bool ml = AimMouseScale(&mY, &mP);
            FP_LOG("[oot_first_person] aimloop start face %.1f cam %.1f look %.1f K %.1f D %.3f sign %.0f sens %.3f src %s mouse %s %.4f %.4f deg/count",
                   face * 180 / PI, gameYaw * 180 / PI, s.alYaw * 180 / PI, g_tune.aimLoopK, g_tune.aimLoopD, g_tune.aimLoopSign,
                   g_tune.aimLoopSens, g_tune.aimLoopCam != 0 ? "cam" : "face", ml ? "free look" : "aimLoopSens", mY, mP);
        }
        float rate = Wrap(meas - s.alFace) / ldt;
        // 1.12.65 (14e, A20): the turn per count (and invert) the port's own mouse camera gave in free look; aimLoopSens
        // until the mouse has turned the free look (or in Triforce's mouse-as-stick mode)
        float mY = 0, mP = 0;
        if (AimMouseScale(&mY, &mP)) { s.alMY = mY; s.alMP = mP; s.alML = true; }
        else { s.alMY = -g_tune.aimLoopSens; s.alMP = g_tune.aimLoopSens; s.alML = false; }
        // 1.12.191 Aim speed: the mouse's turn while aiming too
        { float k = fminf(fmaxf(g_tune.aimSpeed, 0.1f), 1.f); s.alMY *= k; s.alMP *= k; }
        s.alYaw = Wrap(s.alYaw + lmdx * s.alMY * PI / 180);   // mouse right = right turn = smaller yaw
        // 1.12.151: the shot offset (right = smaller yaw): the game's aim camera (the shot) goes there, the view stays on s.alYaw
        float offR = g_tune.aimShotRight * PI / 180;
        float stick = 0, err = Wrap(s.alYaw - offR - meas);
        if (fabsf(pad.rx) > g_tune.stickDead) {   // the real stick turns him: no loop, aim follows the measured aim
            s.alYaw = Wrap(meas + offR); err = 0; AimStick(0, false);
        } else {
            float u = g_tune.aimLoopK * err - g_tune.aimLoopD * rate;
            if (fabsf(err) < g_tune.aimLoopDead * PI / 180 && fabsf(rate) < 3.f * PI / 180) u = 0;
            stick = fminf(fmaxf(g_tune.aimLoopSign * u, -1.f), 1.f);
            AimStick(stick, true);
        }
        s.alFace = meas; s.lpTick = now; s.alErr = err; s.alRate = rate; s.alStick = stick;
        if (g_tune.log != 0)
            FP_LOG("[oot_first_person] aimloop t %.3f as %s dx %d dy %d aim %.2f cam %.2f face %.2f err %.2f rate %.1f stick %.3f rx %.2f pitch %.2f gpitch %.2f",
                   static_cast<float>(now - s.alT0) / static_cast<float>(TickFreq()), s.asName ? s.asName : "-", lmdx, lmdy, s.alYaw * 180 / PI,
                   gameYaw * 180 / PI, face * 180 / PI, err * 180 / PI, rate * 180 / PI, stick, pad.rx,
                   s.pcam ? Rd<float>(s.pcam + 0x26a0 + 0x194) : 0.f, asinf(fminf(fmaxf(-mat[9], -1.f), 1.f)) * 180 / PI);
    }
    if (!loopNow) {
        // 1.12.65: with a target held the counts taken while aiming are dropped (the loop would start with them)
        if (g_core.aimLock && AimMouseAvail()) { int dx = 0, dy = 0; AimMouse(&dx, &dy); }
        if (s.alOn) { FP_LOG("[oot_first_person] aimloop end after %.2f s", static_cast<float>(now - s.alT0) / static_cast<float>(TickFreq())); s.alOn = false; }
        AimStick(0, false);
        if (AimMouseAvail()) {   // 1.12.198: without the mouse take (ReKarina) the pitch loop below runs on its own
            if (s.apOn) { FP_LOG("[oot_first_person] aimpitch end (loop off)"); s.apOn = false; }
            AimStickY(0, false);
        }
    }
#endif
    // 1.12.65 (14e): a target held: the look core shows the game's lock-on aim (CS_GAME), nothing written here
    bool aimNow = g_tune.aimGame != 0 && s.ranged && s.link && !s.special && !g_core.aimLock;
    if (!aimNow) { aimWas = false; g_cl.aimHold = false; s.apDone = false; }
    if (!aimNow && s.apOn) { FP_LOG("[oot_first_person] aimpitch end (no aim)"); s.apOn = false; AimStickY(0, false); }  // 1.12.189 (Switch: no mouse loop block)
    if (aimNow) {
        aimed = true;
        CoreLookState& c = g_cl;
        float gy = gameYaw, ty = loopNow ? s.alYaw : gameYaw, gpi = asinf(fminf(fmaxf(-mat[9], -1.f), 1.f));
        s.yawVel = s.pitVel = s.turnVel = s.pitchVel = 0;
        // 1.12.43 log=1 (user: jump, then aim in the air: the view dips down-left, then comes back): every view while the
        // aim's start holds, and 1 s after it: the game camera's direction vs ours, his state
        {
            if (!aimWas) aimT0 = now;
            aimWas = true;
            float ta = static_cast<float>(now - aimT0) / static_cast<float>(TickFreq());
            if (g_tune.log != 0 && (c.aimHold || ta < 1.f))
                FP_LOG("[oot_first_person] aim entry %.2f s hold %d air %d as %s game %.1f %.1f look %.1f %.1f face %.1f", ta, c.aimHold, s.air,
                       s.asName ? s.asName : "-", gy * 180 / PI, gpi * 180 / PI, s.look * 180 / PI, s.pitch * 180 / PI,
                       atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) * 180 / PI);
        }
        // 1.12.65 (14e, T2): the aim's start is the look core's (it replaces aimIn / aimKeepPitch). At the start (CoreLook)
        // the aim's pitch store (AIM = player camera + 0x26a0, +0x194 = -pitch deg, findings/hookshot-camera.md) holds the
        // pitch shown for 0.3 s, unless you look (1.12.52, log aim-rec2: the game starts its aim at its own pitch, 79 vs
        // our 34); the yaw: the loop starts at your look, else the game turns him to the view. What is left glides out as
        // the core's fade
        uintptr_t aimB = s.pcam ? s.pcam + 0x26a0 : 0;
        float aLo = aimB ? Rd<float>(aimB + 0x224) : 0, aHi = aimB ? Rd<float>(aimB + 0x228) : 0;
        // 1.12.186 (GameBanana reports 2026-12: after one bow / slingshot aim, boomerang and hookshot up / down locked until
        // a restart; Z-target worked): the store's limits stay set after the bow's aim, so they no longer tell whether
        // this aim uses the store. Only the bow / slingshot does: the hookshot and boomerang (HoldItem) aim along a camera
        // that ignores it, and the view showed the store's frozen pitch. For them the view takes the game camera's pitch
        bool storeItem = !(s.item == IT_HOOK || s.item == IT_BOOM || s.clipItem == IT_HOOK || s.clipItem == IT_BOOM ||
                           IsPre(s.asName, "HoldItem"));
        bool aimOk = storeItem && aimB && aLo >= -90.f && aHi <= 90.f && aLo < aHi;
        // 1.12.151: the shot offset up (mouse aim only): the store (the shot, + = down) = the view's - shotUp; the view
        // = the store + shotUp
        float sU = loopNow ? g_tune.aimShotUp : 0.f;
        if (c.aimHold) {
            bool looked = lmdy != 0 || fabsf(pad.ry) > g_tune.stickDead;
            bool over = !aimOk || static_cast<float>(now - c.aimT0) / static_cast<float>(TickFreq()) >= 0.3f;
            // 1.12.150 (rec 1 02:50: walking, mouse moved on the aim's first view: the hold ended before the store got
            // our pitch, so the aim started at the game's parked 25 deg and the view glided 25.7 deg down): you looking
            // ends the hold from the held pitch (the mouse adds to it below), not from the game's
            if (looked && aimOk) {
                float want = fminf(fmaxf(-c.aimP0 * 180 / PI, aLo), aHi);
                *P<float>(aimB + 0x194) = fminf(fmaxf(want - sU, aLo), aHi);
            }
            if (looked || over) { c.aimHold = false; c.aimGlide = !looked; }
        }
        s.look = ty;
        if (c.aimHold) {
            float want = fminf(fmaxf(-c.aimP0 * 180 / PI, aLo), aHi);
            *P<float>(aimB + 0x194) = fminf(fmaxf(want - sU, aLo), aHi);
            s.pitch = -want * PI / 180;
        } else if (aimOk) {
            // 1.12.67 (user: 1.12.66 the hookshot can't pitch): the view's pitch = the aim's pitch store, for every item.
            // The bow / slingshot camera follows it one view later; the hookshot's camera holds its pitch (-11.8 in
            // core14e-rec1) while the store is its aim. 1.12.66 took the camera's: no pitch for the hookshot
            s.pitch = -(fminf(fmaxf(Rd<float>(aimB + 0x194), aLo), aHi) + sU) * PI / 180;
        } else s.pitch = gpi;
        // 1.12.57: the mouse's up / down into the aim's pitch store (+ = down), within its limits
        // 1.12.69 (user: hookshot, first person: the view stuck on its pitch, aiming up pulls back down; logs core14e-rec1 /
        // rec2: its camera holds -11.8 / -20.2 while AIM+0x194 moves or reads 0, no player camera update): the hookshot
        // aims along a camera that ignores the aim store. As the yaw loop: the mouse's up / down sets our aim pitch, the
        // error to that camera's pitch becomes the right stick Y the game gets (PD, aimLoopK / D, sign aimPitchSign);
        // the view shows our aim pitch. The camera at its limit (full stick, no move for 0.25 s): ours back to it
        // 1.12.189 (user 2026-12-02: the boomerang / hookshot aim started level, the view glided from his look to 0 deg;
        // bow / slingshot start at his look through the store): the loop also on the Switch build (stick Y in its npad
        // loop, input.inc; no mouse there), and it starts at the view's pitch at the aim start (core aim start, aimP0)
        // when it starts in the aim's first 0.5 s: the game's camera is turned there, the view stays
        bool hookIt = s.item == IT_HOOK || s.clipItem == IT_HOOK;
        // 1.12.198 (user, ReKarina 2026-12-09: the hookshot aim pulled the view toward the middle, the bow stays where you
        // look; boomerang alike): a port without the mouse take (ReKarina: its own mouse turns the aim camera) had no
        // loop at all. There it runs only at the aim's start, to bring the camera to your look; then (reached, 1.2 s, or
        // you move the stick / mouse) the view follows the camera as before
#ifdef HOOKSHOT
        bool seekOnly = !loopNow && !AimMouseAvail();
        bool loopBase = loopNow || seekOnly;
#else
        bool seekOnly = false;
        bool loopBase = true;
#endif
        bool pLoop = loopBase && g_tune.aimPitchLoop != 0 && (hookIt || !aimOk) && !c.aimHold && !(seekOnly && s.apDone);
        if (pLoop) {
            float tf = static_cast<float>(TickFreq());
            if (!s.apOn) {
                bool early = static_cast<float>(now - c.aimT0) / tf < 0.5f;
                float p0 = early ? fminf(fmaxf(c.aimP0, -70 * PI / 180), 70 * PI / 180) : gpi;
                s.apOn = true; s.apPit = p0; s.apFace = gpi; s.apTick = now; s.apStuck = 0;
#ifdef HOOKSHOT
                if (seekOnly) HsRkMouseMoved();   // its counts from here on
#endif
                FP_LOG("[oot_first_person] aimpitch start as %s item %d clip %d store ok %d cam %.1f from %s %.1f sign %.0f%s", s.asName ? s.asName : "-", s.item,
                       s.clipItem, aimOk, gpi * 180 / PI, early ? "your look" : "the camera", p0 * 180 / PI, g_tune.aimPitchSign,
                       seekOnly ? " (start only)" : "");
            }
            float pdt = fminf(fmaxf(static_cast<float>(now - s.apTick) / tf, 1 / 240.f), 0.1f);
            float prate = (gpi - s.apFace) / pdt;
            s.apPit = fminf(fmaxf(s.apPit - lmdy * s.alMP * PI / 180, -70 * PI / 180), 70 * PI / 180);   // alMP: deg per count, + = down
            float perr = s.apPit - gpi, pst = 0;
            bool moved = fabsf(pad.ry) > g_tune.stickDead;
#ifdef HOOKSHOT
            if (seekOnly && HsRkMouseMoved()) moved = true;
#endif
            if (seekOnly && !moved) {
                const char* why = fabsf(perr) < g_tune.aimLoopDead * PI / 180 && fabsf(prate) < 3.f * PI / 180 ? "reached"
                                : static_cast<float>(now - c.aimT0) / tf > 1.2f ? "1.2 s" : nullptr;
                if (why) { s.apDone = true; FP_LOG("[oot_first_person] aimpitch start only: %s (camera %.1f, yours %.1f)", why, gpi * 180 / PI, s.apPit * 180 / PI); }
            } else if (seekOnly) { s.apDone = true; FP_LOG("[oot_first_person] aimpitch start only: you looked"); }
            if (moved) { s.apPit = gpi; perr = 0; AimStickY(0, false); s.apStuck = 0; }
            else if (s.apDone) { s.apPit = gpi; perr = 0; AimStickY(0, false); }
            else {
                float pu = g_tune.aimLoopK * perr - g_tune.aimLoopD * prate;
                if (fabsf(perr) < g_tune.aimLoopDead * PI / 180 && fabsf(prate) < 3.f * PI / 180) pu = 0;
                pst = fminf(fmaxf(g_tune.aimPitchSign * pu, -1.f), 1.f);
                AimStickY(pst, true);
                if (fabsf(pst) > 0.95f && fabsf(prate) < 3.f * PI / 180) {
                    if (!s.apStuck) s.apStuck = now;
                    else if (static_cast<float>(now - s.apStuck) / tf > 0.25f) {
                        FP_LOG("[oot_first_person] aimpitch limit: camera stays at %.1f (ours %.1f, stick %.2f): ours back to it", gpi * 180 / PI, s.apPit * 180 / PI, pst);
                        s.apPit = gpi; s.apStuck = 0;
                    }
                } else s.apStuck = 0;
            }
            s.apFace = gpi; s.apTick = now;
            s.pitch = s.apPit;
            if (g_tune.log != 0)
                FP_LOG("[oot_first_person] aimpitch as %s dy %d aim %.2f cam %.2f err %.2f rate %.1f stick %.3f ry %.2f store %.2f",
                       s.asName ? s.asName : "-", lmdy, s.apPit * 180 / PI, gpi * 180 / PI, perr * 180 / PI, prate * 180 / PI, pst, pad.ry,
                       aimB ? Rd<float>(aimB + 0x194) : 0.f);
        } else if (s.apOn) { s.apOn = false; AimStickY(0, false); FP_LOG("[oot_first_person] aimpitch end"); }
        if (pLoop) lmdy = 0;   // the aim store is not the hookshot's
        if (loopNow && aimOk && lmdy) {
            float v = fminf(fmaxf(Rd<float>(aimB + 0x194) + lmdy * s.alMP, aLo), aHi);
            *P<float>(aimB + 0x194) = v;
            // 1.12.66 (log core14e-rec1, hookshot flicker: the view took the store in views the mouse moved, the camera's
            // pitch otherwise, which the hookshot holds still: jumps up to 28 deg). 1.12.67: the store in every view
            s.pitch = -(v + sU) * PI / 180;
        }
    }
    return aimed;
}

// GameBanana feedback 2026-12-06 (Aim speed seemed to do nothing, Look speed changed the aim instead): what the aim
// speed does while an aiming item is out. The scale only applies while the mod counts it as aiming (s.ranged); the view
// then shows the game's aim (src aim) and Look speed plays no part. If the view is your look (src your look / glued),
// Look speed turns it. A line at each change of that state (always), then every 30th view while it holds (log=1).
// Stick values: what the game gets (k x the stick, capped at full: above 100 % only a part push turns faster)
void AimSpeedNote(const Pad& pad, float gameYaw, const char* cam) {
    static int keyWas = -1; static u32 n; static float gyWas, vyWas; static u64 tWas;
    bool itemOut = s.ranged || s.aimAir || s.airAim || g_core.mode == CM_AIM || (s.clipItem >= 0 && !s.zl);
    u64 now = Ticks();
    float dt = tWas ? static_cast<float>(now - tWas) / static_cast<float>(TickFreq()) : 0.f;
    float gRate = dt > 0 ? Wrap(gameYaw - gyWas) / dt : 0.f, vRate = dt > 0 ? Wrap(s.shownYaw - vyWas) / dt : 0.f;
    gyWas = gameYaw; vyWas = s.shownYaw; tWas = now;
    if (!itemOut) {
        if (keyWas > 0) FP_LOG("[oot_first_person] aim speed: no aiming item out (as %s)", s.asName ? s.asName : "-");
        keyWas = 0; return;
    }
    float k = AimStickScale(), kSet = fminf(fmaxf(g_tune.aimSpeed, 0.1f), 1.f);
    int src = g_cl.ok ? g_cl.src : -1;
    int key = 1 + (s.ranged ? 2 : 0) + (k != 1.f ? 4 : 0) + (src + 1) * 8 + (s.special ? 64 : 0);
    bool change = key != keyWas;
    keyWas = key;
    if (!change && (g_tune.log == 0 || ++n % 30 != 0)) return;
    float gx = fminf(fmaxf(pad.rx * k, -1.f), 1.f), gy = fminf(fmaxf(pad.ry * k, -1.f), 1.f);
    FP_LOG("[oot_first_person] aim speed%s: %s %.0f %% (set %.0f %%) | ranged %d flag %d/%d airAim %d special %d aimGame %d item %d clip %d "
           "| mode %s src %s cam %s as %s | stick %.2f %.2f -> game %.2f %.2f%s | game yaw %.0f deg/s view %.0f deg/s | look speed %.3f %.3f rad",
           change ? " (change)" : "", k != 1.f ? "applied" : s.ranged ? "100 %, nothing to scale" : "NOT applied (not aiming for the mod)",
           k * 100, kSet * 100, s.ranged, AimFlagOn(), s.isAim, s.airAim, s.special, g_tune.aimGame != 0, s.item, s.clipItem,
           CORE_MODE[g_core.mode].name, src >= 0 ? CS_NAME[src] : "-", cam, s.asName ? s.asName : "-", pad.rx, pad.ry, gx, gy,
           fabsf(pad.rx * k) > 1.f || fabsf(pad.ry * k) > 1.f ? " (capped at full)" : "", gRate * 180 / PI, vRate * 180 / PI,
           TV(V_TURN), TV(V_PITCH));
}
