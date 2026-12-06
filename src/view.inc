// view.inc (part of main.cpp, included there in this order; split 1.12.109): the view each frame (OnView): third
// person camera, the look core, the game's camera, zoom, snap to target, init
// menu v2 step 8 (View Third person): Camera lag and Stop at walls, once per view.
// Lag: the point the camera circles trails his eye (time constant tpLag x 0.5 s, 1 m at most; a 2 m move in one view is taken at
// once); lag gets that shift by the glide's weight. Walls (a guess, not proven): CoreSyncOut asks the game's player
// camera for our distance along about our direction (its yaw = ours); the game places it collision-corrected, its
// distance comes out at CAM+0x698+0xadc. Its share of the asked distance (P+0x1c4) is s.tpK, eased (in fast, out
// slow); trusted only with the game camera following (state 3 / 4) for 0.4 s and its yaw within 30 deg of ours
// (state changes ramp its distance up by itself), else 1. Log (log=1): tpwall every 15th view
// 1.12.120 (user, open item 12: the Ragdoll Button mod throws him at 20-100 m/s, the camera lagged and jumped): the lag
// shrinks with his eye's speed (full from 6 m/s, none from 12 m/s: 1:1), so it never reaches the 2 m snap; while he is
// a ragdoll the game's camera is no wall sensor (it trails the flying body and Ragdoll Button's speed camera moves it:
// k swung 0.05 .. 1 in one flight), so the full distance then
void TpWall(const float* mat, const float* eye, u64 now, float* lag) {
    float dt = s.tpTick ? fminf(static_cast<float>(now - s.tpTick) / static_cast<float>(TickFreq()), 0.1f) : 0.f;
    s.tpTick = now;
    static float lastEye[3], spd;
    static bool lastOk;
    float jump2 = 0;   // his eye's move since the last view, squared (m)
    {
        float m2 = 0;
        for (int k = 0; k < 3; k++) m2 += (eye[k] - lastEye[k]) * (eye[k] - lastEye[k]);
        if (lastOk) jump2 = m2;
        float v = lastOk && dt > 0 ? sqrtf(m2) / dt : 0.f;
        if (v > 300.f) v = spd;   // a warp / load: not a speed
        spd += (v - spd) * fminf(dt / 0.1f, 1.f);
        for (int k = 0; k < 3; k++) lastEye[k] = eye[k];
        lastOk = true;
    }
    bool rag = RagdollState(s.asName);
    if (!s.tpOn) { s.tpK = 1; s.tpLagOk = false; return; }
    float fast = fminf(fmaxf((spd - 6.f) / 6.f, 0.f), 1.f);
    float d2 = 0, tau = fminf(fmaxf(TpUse(TH_LAG), 0.f), 1.f) * 0.5f * (1 - fast);  // (horse camera: TpUse)
    if (tau < 0.005f) tau = 0;
    // 1.12.132 (user rec 1 00:35: Camera lag 100, walking at 5.4 m/s the lag swung 0.1 .. 1.9 m in a saw: its steady
    // trail is speed x tau = 2.7 m, past the 2 m snap, so it grew, snapped onto him, grew again): the snap is only for
    // a warp (his eye moved 2 m or more in one view); the trail is held at LAG_MAX at most (a leash: at full trail the
    // camera moves with him 1:1)
    constexpr float LAG_MAX = 1.f;
    if (!s.tpLagOk || tau <= 0 || jump2 > 4.f) { for (int k = 0; k < 3; k++) s.tpLagEye[k] = eye[k]; s.tpLagOk = true; }
    else for (int k = 0; k < 3; k++) s.tpLagEye[k] += (eye[k] - s.tpLagEye[k]) * (1 - expf(-dt / tau));
    for (int k = 0; k < 3; k++) d2 += (s.tpLagEye[k] - eye[k]) * (s.tpLagEye[k] - eye[k]);
    if (d2 > LAG_MAX * LAG_MAX) {
        float f = LAG_MAX / sqrtf(d2);
        for (int k = 0; k < 3; k++) s.tpLagEye[k] = eye[k] + (s.tpLagEye[k] - eye[k]) * f;
    }
    for (int k = 0; k < 3; k++) lag[k] = (s.tpLagEye[k] - eye[k]) * fminf(s.tpW, 1.f);
    float want = 1, req = 0, gd = 0, dy = 0, held = 0, pd = 0;
    bool ok = false;
    if (g_tune.tpWall != 0 && s.pcam && s.mgr && !rag) {
        u32 st = Rd<u32>(s.pcam + 0x204);
        if (st != s.tpSt || !s.tpStT) { s.tpSt = st; s.tpStT = now; }
        held = static_cast<float>(now - s.tpStT) / static_cast<float>(TickFreq());
        req = Rd<float>(s.pcam + 0x1c4); gd = Rd<float>(s.mgr + 0x698 + 0xadc);
        dy = fabsf(Wrap(Rd<float>(s.mgr + 0x698 + 0xae4) * PI / 180 - atan2f(mat[8], mat[10]))) * 180 / PI;
        // 1.12.96 (user: never moved in at real walls; its distance output never shortened): the game's own view this
        // frame = its hidden camera after its wall check: how far in front of that eye his eyes are, along its view
        if (s.gMatOk) {
            const float* g = s.gMat;
            float ge[3];
            for (int k = 0; k < 3; k++) ge[k] = -(g[k] * g[3] + g[4 + k] * g[7] + g[8 + k] * g[11]);
            for (int k = 0; k < 3; k++) pd -= (eye[k] - ge[k]) * g[8 + k];  // forward = - back axis (row 2)
        }
        ok = (st == 3 || st == 4) && held > 0.4f && req > 0.3f && dy < 30.f && s.gMatOk && pd == pd;
        if (ok) { want = fminf(fmaxf(pd / req, 0.05f), 1.f); if (want > 0.9f) want = 1; }
    }
    if (!(s.tpK > 0)) s.tpK = 1;
    s.tpK += (want - s.tpK) * (1 - expf(-dt / (want < s.tpK ? 0.06f : 0.35f)));
    if (g_tune.log != 0 && s.views % 15 == 0)
        FP_LOG("[oot_first_person] tpwall on %d st %u held %.2f asked %.2f game %.2f view %.2f yaw off %.1f ok %d want %.2f k %.2f lag %.2f rag %d eye %.1f m/s",
               g_tune.tpWall != 0, s.tpSt, held, req, gd, pd, dy, ok, want, s.tpK, sqrtf(lag[0] * lag[0] + lag[1] * lag[1] + lag[2] * lag[2]), rag, spd);
}

// 1.12.61: the eye and the view translation, moved out of OurView unchanged
void ViewEye(float* mat, u64 now) {
    float eye[3];
    if (!Eye(eye)) return;
    {   // 1.12.46 log=1 (user: jump, then aim: the view dips down-left and comes back): every view from a jump / side
        // step / fall / land until 1.5 s after it or after an aim entry: the view shown vs our look, the eye, the flags
        // that make the view the shown one (head follow / its exit glide)
        static u64 winT = 0;
        const char* an = s.asName;
        if (an && (IsPre(an, "Jump") || IsPre(an, "Fall") || IsPre(an, "SideStep") || IsPre(an, "Land") || IsPre(an, "BackStep"))) winT = now;
        if (g_cl.aimHold) winT = now;
        if (g_tune.log != 0 && winT && now - winT < TickFreq() * 3 / 2)
            FP_LOG("[oot_first_person] aimeye v%u as %s rg %d in %d sp %d ex %d mode %d shown %.1f %.1f look %.1f %.1f eye %.2f %.2f %.2f",
                   s.views, an ? an : "-", s.ranged, g_cl.aimHold, s.special, s.exiting, s.sp.mode, s.shownYaw * 180 / PI, s.shownPitch * 180 / PI,
                   s.look * 180 / PI, s.pitch * 180 / PI, eye[0], eye[1], eye[2]);
    }
    Trace('E', eye);
    // 1.10.57 debug watch from behind; menu v2 step 6: View Third person, the eye tpDist behind (+ back axis, row 2),
    // tpSide right (row 0) and tpHeight above our eye (world up), all by the glide's weight tpW. Step 8: that offset
    // times the wall factor (TpWall), the lag's shift on top (both in tpOff: hooks_hs takes it off for "Game uses eyes")
    s.tpOn = s.tpW > 0;
    float lag[3] = {0, 0, 0};
    TpWall(mat, eye, now, lag);
    for (int k = 0; k < 3; k++) {
        s.tpOff[k] = s.tpOn ? (mat[8 + k] * TpUse(TA_DIST) + mat[k] * TpUse(TA_SIDE) + (k == 1 ? TpUse(TA_HEIGHT) : 0.f)) * s.tpW * s.tpK + lag[k] : 0.f;
        s.tpBack[k] = s.tpOn ? mat[8 + k] * TpUse(TA_DIST) * s.tpW * s.tpK : 0.f;
    }
    // 1.12.99 (user rec 2 21:04: looking up the camera went down through the ground; the game's hidden camera stays
    // above its pitch floor, so its view never saw the ground): with Stop at walls, the camera stays GROUND_GAP above
    // his feet (flat ground under him): an offset going down is shortened to that height
    // 1.12.120 (user rec 2: ragdolled, lowering the camera, it jumped onto him at the ground): lying, his eye is below
    // that height already, so the shortening went to 0 at once. Ragdolled / getting up: only the height is held (the
    // camera slides along the floor at its distance); and the correction eases (0.12 s) instead of jumping, also
    // between the two rules at the get-up. (rec 3: turned fast, the eased camera dipped below the ground: the height
    // floor itself is never eased, only the way back off it)
    {
        float corr[3] = {0, 0, 0}, floorAt = -1e9f;
        if (s.tpOn && g_tune.tpWall != 0 && s.link && s.tpOff[1] < 0) {
            constexpr float GROUND_GAP = 0.3f;
            float floorY = Rd<float>(s.link + 0x320) + GROUND_GAP, room = floorY - eye[1];
            if (eye[1] + s.tpOff[1] < floorY) {
                floorAt = floorY;
                if (RagdollOrGetUp(s.asName)) corr[1] = floorY - eye[1] - s.tpOff[1];
                else {
                    float g = room >= 0 ? 0.f : fminf(room / s.tpOff[1], 1.f);
                    for (int k = 0; k < 3; k++) corr[k] = s.tpOff[k] * (g - 1);
                }
            }
        }
        static float cs[3];
        static u64 csTick;
        float cdt = csTick ? fminf(static_cast<float>(now - csTick) / static_cast<float>(TickFreq()), 0.1f) : 0.f;
        csTick = now;
        float a = s.tpOn ? fminf(cdt / 0.12f, 1.f) : 1.f;
        for (int k = 0; k < 3; k++) cs[k] += (corr[k] - cs[k]) * a;
        if (eye[1] + s.tpOff[1] + cs[1] < floorAt) cs[1] = floorAt - eye[1] - s.tpOff[1];   // never below the floor height
        for (int k = 0; k < 3; k++) s.tpOff[k] += cs[k];
    }
    for (int k = 0; k < 3; k++) s.eyeAt[k] = eye[k];
    s.eyeView = s.views;
    for (int k = 0; k < 3; k++) eye[k] += s.tpOff[k];
    if (s.tpOn && TpUse(TA_TILT) != 0) {  // menu v2 step 8: Tilt, the view turned up (+) / down about its right axis
        float a = fminf(fmaxf(TpUse(TA_TILT), -20.f), 20.f) * PI / 180 * fminf(s.tpW, 1.f), c = cosf(a), sn = sinf(a);
        for (int k = 0; k < 3; k++) {
            float u = mat[4 + k], b = mat[8 + k];
            mat[4 + k] = u * c + b * sn; mat[8 + k] = b * c - u * sn;
        }
    }
    for (int row = 0; row < 3; row++) {
        float* r = mat + 4 * row;
        r[3] = -(r[0] * eye[0] + r[1] * eye[1] + r[2] * eye[2]);
    }
}

#include "core_look.inc"  // 1.12.61 phase 14b: the look core (anchor + offset); the only look since 1.12.63 (14d)

// 1.10.28 camSync: at the head of the game's player camera update, its yaw / pitch = our view (CoreSyncOut: only the
// axes you own in the mode, 1.12.61).
// Its yaw is the eye's direction around him (eye - target), so ours + 180 deg; its pitch is up for an eye above him,
// so minus ours. Checked live: a +90 poke of P+0x1a4 turns the third-person camera and it stays (2026-11-15).
void OnPlayerCam(uintptr_t p) {
    if (!p || Rd<float>(p + 0x178) != -85.f || Rd<float>(p + 0x17c) != 89.f) return;
    s.pcam = p;
    // 1.12.21 (fog with L3 / ZL, open.md): log=1, every 10th call: the game camera as it starts this update (P state,
    // yaw, pitch, distance) and as it came out of the last one (geo outputs at CAM+0x698: distance, pitch, yaw)
    static u32 fogN = 0;
    // 1.12.46 (user: looking from the ground up, the fog fades in slowly): every 3rd call, with our view's pitch (shown,
    // as camSync writes it negated) to compare with the game camera's pitch and its geo output
    if (g_tune.log != 0 && ++fogN % 3 == 0) {
        uintptr_t g = s.mgr ? s.mgr + 0x698 : 0;
        FP_LOG("[oot_first_person] fogcam zl %d on %d st %u yaw %.1f pit %.1f dist %.2f | geo dist %.2f pit %.1f yaw %.1f | ours pit %.1f look %.1f",
               s.zl, s.on, Rd<u32>(p + 0x204), Rd<float>(p + 0x1a4), Rd<float>(p + 0x18c), Rd<float>(p + 0x1c4),
               g ? Rd<float>(g + 0xadc) : 0.f, g ? Rd<float>(g + 0xae0) : 0.f, g ? Rd<float>(g + 0xae4) : 0.f,
               -s.shownPitch * 180 / PI, Wrap(s.look + PI) * 180 / PI);
    }
    if (!s.on && s.outOk) {  // 1.12.92: over the switch-out glide the game camera holds the view you left first person with
        if (s.fpW > 0 && s.stale <= STALE_LIMIT) {
            float lo = Rd<float>(p + 0x178), hi = Rd<float>(p + 0x17c);
            if (g_tune.log != 0 && s.swDir < 0 && s.fpW > 0.97f)
                FP_LOG("[oot_first_person] sync out: game camera yaw %.1f pit %.1f -> %.1f %.1f", Rd<float>(p + 0x1a4), Rd<float>(p + 0x18c),
                       s.outY, fminf(fmaxf(s.outP, lo), hi));
            *P<float>(p + 0x1a4) = s.outY; *P<float>(p + 0x18c) = fminf(fmaxf(s.outP, lo), hi);
        } else s.outOk = false;
    }
    // 1.12.177 (user rec 1 2026-11-28 22:27: R3 in Original style with Distance 2.71: the camera dipped to 1.6 m twice,
    // a boing): the game's re-center / Z-target blend from the distance they find, so ours written into them made the
    // dip. Written only while it follows (state 3 / 4) and only to move it out; closer than its own is GcView's pull-in
    // (the drawn view only), whatever the game camera does
    const bool gcDistW = g_tune.gcDist >= 1 && (Rd<u32>(p + 0x204) == 3 || Rd<u32>(p + 0x204) == 4) && g_tune.gcDist > Rd<float>(p + 0x1c4);
    if (GcDistOn() && gcDistW) *P<float>(p + 0x1c4) = g_tune.gcDist;  // 1.12.169: zoom in Original Style / Default Game Camera
    if (GcOn()) {  // 1.12.90: the game's camera in third person, the walk follow's yaw (GcLook) on top of its own
        // 1.12.94: the follow's yaw is added in hs_rt's mouse camera hook (HsGcTurnTake), after the port's own write:
        // here at its update's start it was overwritten (rec 2 20:36: 3 deg per view asked, 0.1 deg per 0.1 s got)
        if (gcDistW) *P<float>(p + 0x1c4) = g_tune.gcDist;  // 1.12.91 zoom; 1.12.97 View tab Distance; 1.12.177 see gcDistW
        return;
    }
    g_gcTurn = 0;
    if (g_tune.camSync == 0 || !s.on || s.stale > STALE_LIMIT || !s.lookOk || !s.link) return;
    CoreSyncOut(p);  // 1.12.61 phase 14b, the only sync since 1.12.63: the axes you own in the mode, nothing else
}

// our view into the view matrix (first person on). 1.10.63: split out of OnView, which blends it with the game's.
// 1.12.63 (phase 14d): the look core (core_look.inc) is the only look; the old look paths are gone
void OurView(uintptr_t view, const Pad& raw) {
    s.views++;
    // 1.12.166: the look's invert on our own raw read (the game's camera gets it in the npad hooks; the mouse comes
    // already flipped from D_take)
    Pad pad = raw;
    if (int inv = LookInvert()) { if (inv & 1) pad.rx = -pad.rx; if (inv & 2) pad.ry = -pad.ry; }

    float* mat = P<float>(view + 0x08);  // 3 rows of (axis x, y, z, translation)
    float gameYaw = atan2f(-mat[8], -mat[10]);
    if (!s.lookOk) { s.turnVel = s.pitchVel = s.yawVel = s.pitVel = 0; s.look = gameYaw; s.pitch = asinf(fminf(fmaxf(-mat[9], -1.f), 1.f)); s.lookOk = true; g_cl.ok = false; }
    // Hookshot's native mouse camera turns the view directly (MouseLook, 0 on the Switch)
    float mouseY = 0, mouseP = 0;
    MouseLook(&mouseY, &mouseP);
    if (MenuOpen()) mouseY = mouseP = 0;
    s.trRx = pad.rx; s.trRy = pad.ry; s.trMouseY = mouseY;  // 1.12.17 (step-up fast turn): per-view in the trace rows
    if (s.link) { CoreLook(mat, pad, mouseY, mouseP, gameYaw); AimSpeedNote(pad, gameYaw, "ours"); return; }  // (GameBanana feedback 2026-12-06: aim speed log)
    // his actor not known yet (the first views after a load): your look from the stick / mouse alone; the look core
    // starts from it once he is there
    g_cl.ok = false;
    float wy = fabsf(pad.rx) > g_tune.stickDead ? -pad.rx * TV(V_TURN) : 0, wp = fabsf(pad.ry) > g_tune.stickDead ? pad.ry * TV(V_PITCH) : 0;
    s.look = Wrap(s.look + mouseY + wy);
    s.pitch = fminf(fmaxf(s.pitch + mouseP + wp, -1.4f), 1.4f);
    float q[4], ex[3] = {1, 0, 0}, ey[3] = {0, 1, 0}, ez[3] = {0, 0, 1}, r[3], u[3], b[3];
    ViewQuat(s.look, s.pitch, q);
    QRot(q, ex, r); QRot(q, ey, u); QRot(q, ez, b);
    for (int i = 0; i < 4; i++) s.qShown[i] = q[i];
    s.fy = -b[1];
    s.shownYaw = atan2f(-b[0], -b[2]); s.shownPitch = asinf(fminf(fmaxf(-b[1], -1.f), 1.f));
    const float* rows[3] = {r, u, b};
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) mat[4 * i + k] = rows[i][k];
    ViewEye(mat, Ticks());
}

// Third person with the game's camera (GcOn; each view before anything is written): our look = the game camera's
// direction as drawn (its matrix; Link steers by P+0x1a4, logged beside it), the head follow bookkeeping (rolls, flips:
// s.special) and the aiming weight as our view does them, the mouse aim loop on a copy of its matrix (aiming it may set
// the look to the aim). The camera stays the game's: no write, no walking re-center of ours. Log (log=1): gccam every
// 10th movement update while walking
void GcLook(const float* m, const Pad& pad, u64 now) {
    float g[12];
    for (int i = 0; i < 12; i++) g[i] = m[i];
    float gy = atan2f(-g[8], -g[10]), gp = asinf(fminf(fmaxf(-g[9], -1.f), 1.f));
    s.look = s.shownYaw = gy; s.pitch = s.shownPitch = gp; s.fy = -g[9];
    ViewQuat(gy, gp, s.qShown);
    s.lookOk = true;
    if (!s.link || s.stale > STALE_LIMIT) { s.turnVel = 0; s.walkRc = false; return; }
    {   // 1.12.90 (user): View follows walk on the game's camera: the same follow (WalkFollow) as a yaw step for its next
        // update (OnPlayerCam adds g_gcTurn to P+0x1a4). You looking = the right stick or the mouse turning that camera
        bool man = fabsf(pad.rx) > g_tune.stickDead || fabsf(pad.ry) > g_tune.stickDead || MouseCamMoved(now);
        if (man) s.manualTick = now;
        float since = s.manualTick ? static_cast<float>(now - s.manualTick) / static_cast<float>(TickFreq()) : 1e9f, w, fade;
        bool follow = s.moving && !s.held && !s.zl && (!s.special || AddWalk()) && g_core.mode != CM_AIM && !s.ranged && FeatOn(FT_RC);
        WalkFollow(now, since, follow, s.sa, &w, &fade);
        g_gcTurn += s.turnVel;
        static u32 gfN = 0;
        if (g_tune.log != 0 && s.moving && s.moves != gfN && s.moves % 10 == 0) {
            gfN = s.moves;
            FP_LOG("[oot_first_person] walk follow (game camera) on %d since %.2f w %.2f vel %.2f sa %.0f", follow, since, w,
                   s.turnVel * 180 / PI, s.sa * 180 / PI);
        }
    }
    Special();
    s.aimW += ((g_tune.aimGame != 0 && (s.ranged || s.airAim) && !s.special ? 1.f : 0.f) - s.aimW) * 0.2f;  // as Eye
    if (s.aimW < 1e-3f) s.aimW = 0;
    AimLook(g, pad, now, gy);
    static u32 lastM;
    if (g_tune.log != 0 && s.moving && s.moves != lastM && s.moves % 10 == 0) {
        lastM = s.moves;
        FP_LOG("[oot_first_person] gccam cam %.0f pcam %.0f face %.0f drawn %.0f look %.0f walkback %d off %.0f stick %.2f at %.0f sp %d held %d as %s",
               gy * 180 / PI, s.pcam ? Wrap(Rd<float>(s.pcam + 0x1a4) * PI / 180 - PI) * 180 / PI : 999.f,
               atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) * 180 / PI, s.drawOk ? s.drawYaw * 180 / PI : 999.f,
               s.look * 180 / PI, s.walkBack, s.bodyOff * 180 / PI, s.ls, s.sa * 180 / PI, s.special, s.held, s.asName ? s.asName : "-");
    }
}

// 1.12.89 zoom: each view, the stick's push (g_zoomStick / g_zoomRy) and the wheel's notches (+ = toward the screen = in)
void ZoomStep() {
    u64 now = Ticks();
    float dt = g_zoomTick ? fminf(static_cast<float>(now - g_zoomTick) / static_cast<float>(TickFreq()), 0.1f) : 0.f;
    g_zoomTick = now;
    int wheel = MouseWheel();
    if (MenuOpen()) { g_zoomPush = 0; return; }
    // 1.12.128 (user: the control's numbers in the Controls tab): were the constants ZOOM_MIN / _MAX / _SPEED / _NOTCH / _PUSH
    const float ZOOM_MIN = ZoomMin(), ZOOM_MAX = ZoomMax(), ZOOM_SPEED = fmaxf(g_tune.zoomSpeed, 0.1f), ZOOM_NOTCH = fmaxf(g_tune.zoomNotch, 0.01f);
    const float ZOOM_PUSH = g_bind[B_ZOOM].time, outAt = -ZoomStickAt();
    const bool toFp = g_tune.zoomFp != 0;  // off: the distance only, no change of view
    if (g_tune.zoomWheel == 0) wheel = 0;
    // 1.12.169 (user: the camera distance in every View, as Immersive): Original Style / Default Game Camera zoom the game's
    // camera (gcDist) and go to first person past the shortest distance; was (1.12.113) the switch only, no distance
    // 1.12.91: with the game's camera (tpGame) its distance (g_gcDist, from where its camera is at the first zoom)
    bool gc = g_fpMode != FM_IMM || g_tune.tpGame != 0;
    float d = gc ? (g_tune.gcDist >= 1 ? g_tune.gcDist : s.pcam ? fminf(fmaxf(Rd<float>(s.pcam + 0x1c4), ZOOM_MIN), ZOOM_MAX) : 4.f) : TpZoomDist(), d0 = d;
    bool fp0 = s.toggled, stick = g_zoomStick && fabsf(g_zoomRy) > 0.2f;
    if (!s.toggled) {
        if (stick) {
            bool push = toFp && g_zoomRy > 0 && d <= ZOOM_MIN + 1e-3f;
            g_zoomPush = push ? g_zoomPush + dt : 0.f;
            if (push && g_zoomPush >= ZOOM_PUSH) { s.toggled = true; g_zoomPush = 0; }
            else d = fminf(fmaxf(d - g_zoomRy * ZOOM_SPEED * dt, ZOOM_MIN), ZOOM_MAX);
        } else g_zoomPush = 0;
        for (; wheel > 0 && !s.toggled; wheel--) {
            if (d <= ZOOM_MIN + 1e-3f) { if (toFp) s.toggled = true; else break; }
            else d = fmaxf(d - ZOOM_NOTCH, ZOOM_MIN);
        }
        for (; wheel < 0; wheel++) d = fminf(d + ZOOM_NOTCH, ZOOM_MAX);
    } else if ((stick && g_zoomRy < outAt) || wheel < 0) {
        s.toggled = false; d = ZOOM_MIN; g_zoomPush = 0;
    }
    if (d != d0 || s.toggled != fp0) { if (gc) g_tune.gcDist = d; else TpZoomDist() = d; }  // (on the horse with its own values: its distance)
    if (g_tune.log != 0 && (s.toggled != fp0 || d != d0))
        FP_LOG("[oot_first_person] zoom: %s %s distance %.2f%s", gc ? "game camera" : "ours", g_zoomStick ? "stick" : "wheel", d,
               s.toggled != fp0 ? (s.toggled ? ", first person" : ", third person") : "");
}

// 1.12.97: the game's camera in third person (GcOn), the View tab's values for it: its view moved up / right and turned
// up (Tilt) before anything reads it this frame
void GcView(float* m, bool full = true) {  // 1.12.169: full = false: the distance only (GcDistOn)
    // 1.12.99 (user rec 3 21:07: the game's camera keeps ~2 m however close its Distance is set): below the distance it
    // really has (its output, mgr +0x698 +0xadc) the view moves in along its forward axis by the difference
    float in = 0;
    if (g_tune.gcDist >= 1 && s.mgr) { float gd = Rd<float>(s.mgr + 0x698 + 0xadc); if (gd == gd && gd > g_tune.gcDist) in = gd - g_tune.gcDist; }
    const float hgt = full ? g_tune.gcHeight : 0.f, side = full ? g_tune.gcSide : 0.f, tilt = full ? g_tune.gcTilt : 0.f;
    if (hgt == 0 && side == 0 && tilt == 0 && in == 0) return;
    float e[3];
    for (int k = 0; k < 3; k++) e[k] = -(m[k] * m[3] + m[4 + k] * m[7] + m[8 + k] * m[11]);
    for (int k = 0; k < 3; k++) e[k] -= m[8 + k] * in;  // forward = - back axis
    if (tilt != 0) {
        float a = fminf(fmaxf(tilt, -20.f), 20.f) * PI / 180, c = cosf(a), sn = sinf(a);
        for (int k = 0; k < 3; k++) {
            float u = m[4 + k], b = m[8 + k];
            m[4 + k] = u * c + b * sn; m[8 + k] = b * c - u * sn;
        }
    }
    for (int k = 0; k < 3; k++) e[k] += m[k] * side + (k == 1 ? hgt : 0.f);
    for (int row = 0; row < 3; row++) {
        float* r = m + 4 * row;
        r[3] = -(r[0] * e[0] + r[1] * e[1] + r[2] * e[2]);
    }
}
// 1.12.97: its own field of view (View tab, gcFov >= 40 deg; else the game's): written while it shows, the game's value
// put back after (a value that isn't ours is the game's, as Projection)
void GcFov(uintptr_t mgr, bool on) {
    static bool saved; static float gF, setF;
    if (!mgr) return;
    float* fovp = P<float>(mgr + 0x13c);
    if (!on || g_tune.gcFov < 40) { if (saved && *fovp == setF) *fovp = gF; saved = false; return; }
    float before = *fovp;
    if (!saved || *fovp != setF) gF = *fovp;
    saved = true; setF = fminf(g_tune.gcFov, 150.f) * PI / 180;
    *fovp = setF;
    static u32 n = 0;  // 1.12.100 (user: its Field of view doesn't apply): log=1, every 60th view: the value found / written
    if (g_tune.log != 0 && ++n % 60 == 0)
        FP_LOG("[oot_first_person] gcfov found %.1f (game %.1f) wrote %.1f", before * 180 / PI, gF * 180 / PI, setF * 180 / PI);
}

// 1.12.173 view check (user 2026-11-26: Switch 0.11.0 showed the third person camera inside his head and every test
// passed): once our view has settled (first person or the camera behind him, no glide, the same for 30 views) one line
// at the default log level: which view, how far the camera is from his eyes, the distance set (distance, height, side)
// and the wall factor. hsml-ci's run-tests judges it (third person: at least half the set distance; first person: within
// 0.25 m). Again after the game's camera showed (a load, a cutscene) or the view changed
void ViewCheck(const float* m, bool live) {
    static int last = -1, cand = -1, n = 0;
    if (!live) { last = cand = -1; n = 0; return; }   // the game's camera shows: the next settled view is logged again
    int v = s.tpW >= 0.999f ? 1 : s.tpW <= 0.001f ? 0 : -1;   // 1 the camera behind him, 0 first person, -1 gliding
    if (!(s.fpW >= 1 && s.swDir == 0 && s.stale == 0 && s.link && s.eyeView == s.views) || v < 0) { cand = -1; n = 0; return; }
    if (v != cand) { cand = v; n = 0; }
    if (++n < 30 || v == last) return;
    last = v;
    float d2 = 0;
    for (int k = 0; k < 3; k++) {
        float e = -(m[k] * m[3] + m[4 + k] * m[7] + m[8 + k] * m[11]) - s.eyeAt[k];
        d2 += e * e;
    }
    float D = TpUse(TA_DIST), H = TpUse(TA_HEIGHT), S = TpUse(TA_SIDE);
    FP_LOG("[oot_first_person] view check: %s, camera %.2f m from his eyes (set %.2f m, wall factor %.2f)",
           v ? "third person" : "first person", sqrtf(d2), v ? sqrtf(D * D + H * H + S * S) : 0.f, s.tpK);
}

void OnView(uintptr_t mgr, uintptr_t view) {
    if (!IsGameplayView(view)) return;
    s.mgr = mgr;

    Pad pad = ReadAllPads();
    bool swBtn = false;  // 1.12.80 (OG glide): the button turned first person on / off in this view (switch log)
    {   // 1.10.61 (phase 9 step 3): first person / menu by their bindings (g_bind); while open the pads go to the menu, not to us
        int kf = __atomic_exchange_n(&g_keyFire, 0, __ATOMIC_ACQ_REL);  // PC keys (Triforce window thread)
        bool fpFire = (kf >> B_FP) & 1, walkFire = (kf >> B_WALK) & 1, sprintFire = (kf >> B_SPRINT) & 1, rcFire = (kf >> B_RECENTER) & 1;
        if (g_capBind >= 0) {  // the menu records a binding: the pads drive nothing else meanwhile
            u64 b = pad.buttons & 0xffff;
            if (!g_capArmed) { if (!b) g_capArmed = true; }       // wait until everything is let go
            else if (b) g_capMask |= b;
            else if (g_capMask) {                                     // let go again: done (first two buttons)
                u64 m = 0; int n = 0;
                for (int k = 0; k < 16 && n < 2; k++) if (g_capMask & (1ull << k)) { m |= 1ull << k; n++; }
                g_bind[g_capBind].mask = m; g_bindRun[g_capBind] = BindRun{};
                FP_LOG("[oot_first_person] binding %s = %llx", BIND_KEY[g_capBind], static_cast<unsigned long long>(m));
                g_capBind = -1;
            }
            if (g_capBind >= 0 && static_cast<float>(Ticks() - g_capTick) / static_cast<float>(TickFreq()) > 6.f) g_capBind = -1;  // gave up
            if (MenuTakesPad()) MenuPad(0, 0, 0);
            pad = Pad{};
        } else {
            {   // 1.12.89 zoom: R3 held and the right stick pushed up / down = the zoom, not the first person hold or the menu
                bool zv = !MenuOpen();  // 1.12.91: our camera or the game's; 1.12.113 (user): every View
                const u64 zm = g_bind[B_ZOOM].mask;  // 1.12.128: its own binding (was R3), the stick's start from Controls
                // 1.12.133 (user: the zoom must work the moment R3 is held; the Controls time only for the push into first
                // person): held = the zoom is on at once, the right stick zooms from its dead zone (ZoomStep: 0.2) and turns
                // no camera; was: on only after the stick passed Stick push to start. A stick move (past 0.2) ends the
                // first person hold and the menu's double tap; R3 alone still does them
                if (!zm || (pad.buttons & zm) != zm || !zv) g_zoomStick = false;
                else if (!g_zoomStick) { g_zoomStick = true; if (g_tune.log != 0) FP_LOG("[oot_first_person] zoom: held"); }
                if (g_zoomStick) {
                    if (fabsf(pad.ry) > 0.2f || fabsf(pad.rx) > 0.2f) { g_bindRun[B_FP].fired = true; g_bindRun[B_MENU].cancel = true; g_bindRun[B_MENU].tapTick = 0; g_bindRun[B_RECENTER].cancel = true; }
                    g_zoomRy = pad.ry; pad.rx = pad.ry = 0;  // the camera doesn't turn while R3 zooms
                }
            }
            if (BindStep(B_MENU, pad.buttons)) { MenuToggle(); g_bindRun[B_RECENTER].cancel = true; }
            if (MenuTakesPad()) { MenuPad(pad.buttons, pad.lx, pad.ly); pad = Pad{}; g_bindRun[B_RECENTER].cancel = true; }
            if (BindStep(B_FP, pad.buttons)) { fpFire = true; g_bindRun[B_MENU].cancel = true; g_bindRun[B_RECENTER].cancel = true; }  // as before: not while the menu takes the pads (1.12.89: a hold is no double tap)
            if (g_bind[B_WALK].trig != TR_HOLD && BindStep(B_WALK, pad.buttons)) walkFire = true;
            if (g_bind[B_SPRINT].trig != TR_HOLD && BindStep(B_SPRINT, pad.buttons)) sprintFire = true;  // 1.12.113
            if (RcStep(pad.buttons)) rcFire = true;  // 1.12.175
        }
        // 1.12.177 (user rec 2 22:38): with our view on, the game's re-center only moved its hidden camera (the sync wrote
        // our yaw back the next update): our own re-center toward his facing instead (CoreFree, the "after" lines' glide);
        // in Guard / Target / talk the view is anchored on him already: nothing to do. Our view off: the game's (R3 sent)
        if (rcFire) {
            if (!s.on) { RcSend(); FP_LOG("[oot_first_person] re-center: the game's camera (R3 sent)"); }
            else if (g_cl.ok && CoreWorld(g_cl.src, g_core.mode)) { s.rcBtn = true; s.rcBtnEl = 0; FP_LOG("[oot_first_person] re-center: ours, toward his facing in %.2f s", static_cast<double>(fmaxf(g_tune.rcBtnTime, 0.f))); }
            else FP_LOG("[oot_first_person] re-center: not now (the view follows him already in this mode)");
        }
        MenuFrame();  // 1.12.117: Switch: the menu's frame (its input, ImGui, the painter); Hookshot draws at present
        // 1.10.55: the mouse working the menu (the port feeds it into the pad): its moves / clicks don't reach us either
        int mb = MenuMouseBlock();
        if (mb & 2) pad.buttons &= g_bind[B_FP].mask | g_bind[B_MENU].mask | g_bind[B_WALK].mask | g_bind[B_SPRINT].mask | g_bind[B_ZOOM].mask | g_bind[B_RECENTER].mask;
        // 1.12.147: every View: the button switches first person on / off (s.toggled, kept by the state file; Immersive
        // Camera: first person <-> the camera behind him; was s.toggled there, not kept)
        if (fpFire) { s.toggled = !s.toggled; swBtn = true; FP_LOG("[oot_first_person] button: %s", s.toggled ? "on" : "off"); }
        {   // 1.10.75 (phase 9 step 6): walk binding. Hold: while its buttons / key are down; Tap / Double tap: on / off
            // 1.12.141: Tap / Double tap step through the added walk speeds; Hold = speed 1, not while sprinting
            // 1.12.159 (user: 4 steps felt, he ran by himself): two speeds; a sprint pauses the walk (MoveScale) instead of
            // ending it, so the speed comes back when the sprint ends; a Walk press during a tapped sprint ends the sprint
            // and keeps the speed. 1.12.164 (user): Tap / Double tap = off -> 1 -> 2 -> off. 1.12.165 (user): a sprint going
            // on ends the walk again (off afterwards: the player turns it on again); Walk pressed during a tapped sprint
            // ends the sprint and goes to speed 1, whatever was before
            const Bind& wb = g_bind[B_WALK];
            int was = g_walkStep;
            if (wb.trig == TR_HOLD) {
                g_walkOn = !g_sprintOn && (((g_keyHeld >> B_WALK) & 1) || (wb.mask && (pad.buttons & wb.mask) == wb.mask));
                g_walkStep = g_walkOn ? 1 : 0;
            } else {
                bool bound = wb.mask || wb.key;
                bool fromSprint = walkFire && g_sprintOn;  // 1.12.165 (user): Walk while sprinting = speed 1, whatever was before
                if (fromSprint && g_bind[B_SPRINT].trig != TR_HOLD) { g_sprintOn = false; FP_LOG("[oot_first_person] sprint: off (walk)"); }
                if (!bound) g_walkStep = 0;
                else if (fromSprint) g_walkStep = 1;
                else if (walkFire) g_walkStep = WalkNext(g_walkStep);
                else if (g_walkStep > 2 || (g_walkStep == 2 && WalkSpeedRaw(2) <= 0)) g_walkStep = 0;
                g_walkOn = g_walkStep > 0;
            }
            if (g_walkStep != was && wb.trig != TR_HOLD) {
                if (g_walkStep) FP_LOG("[oot_first_person] walk: speed %d (%.0f %%)", g_walkStep, static_cast<double>(WalkSpeedOf(g_walkStep) * 100));
                else FP_LOG("[oot_first_person] walk: off");
            }
        }
        {   // 1.12.113 sprint binding (sprint.inc): Hold: while its buttons / key are down; Tap / Double tap: on / off
            const Bind& sb = g_bind[B_SPRINT];
            bool was = g_sprintOn;
            if (sb.trig == TR_HOLD) g_sprintOn = ((g_keyHeld >> B_SPRINT) & 1) || (sb.mask && (pad.buttons & sb.mask) == sb.mask);
            else if (sprintFire) g_sprintOn = !g_sprintOn;
            if (g_sprintOn != was && sb.trig != TR_HOLD) FP_LOG("[oot_first_person] sprint: %s", g_sprintOn ? "on" : "off");
            // 1.12.165 (user): sprinting ends the walk (as 1.12.141; 1.12.159-164 paused it)
            if (g_sprintOn && !was && g_walkOn) { WalkOff(); FP_LOG("[oot_first_person] walk: off (sprint)"); }
        }
    }
    ZoomStep();  // 1.12.89
    FpStateStep();  // 1.12.78: first person on / off to its state file on every change
    { static bool open; bool o = MenuOpen(); if (o && !open) g_menuFresh = true; open = o; }  // 1.12.160: the header's reset
    SlotSync();  // 1.12.157 (phase 15a): settings changed by anybody into their slots, the slot playing (Link, camera mode) into the game
    // 1.10.63 (phase 9 step 4): first person mode. 1.10.65: Original style = Toggle + aim whose toggle some actions end (OnActor)
    // menu v2 step 6: View. First person / Game's own camera: the button; Original style: the button or an aim (Aiming
    // goes to first person); Third person: always ours (the camera behind him, first person by the button or an aim)
    // (user 2026-11-25) Original Style always aims through his eyes (the tick only counts in Immersive Camera; Default
    // Game Camera is the game's own aiming); the stored tick is left as it is
    // 1.12.187 (user 2026-12-02, Original style: a hop while aiming (item up, crosshair on) switched first person off and
    // on again): aimAir only counts states named Jump / Fall / Land; the aim's hops are SideStep / BackStep / Fall_* /
    // Land_*. An aim already in first person stays there while the aim clip is in his hand in a hop (airAim); a hop alone
    // never starts it
    static bool aimFpWas = false;
    bool aimFp = (g_tune.aimToFp != 0 || g_fpMode == FM_ORIGINAL) && (s.ranged || s.aimAir || (s.airAim && aimFpWas)) && !s.zl && s.link;
    if (aimFp && !aimFpWas && g_tune.log != 0) FP_LOG("[oot_first_person] aim first person: on (as %s)", s.asName ? s.asName : "-");
    if (!aimFp && aimFpWas && g_tune.log != 0) FP_LOG("[oot_first_person] aim first person: off (as %s airAim %d)", s.asName ? s.asName : "-", s.airAim);
    aimFpWas = aimFp;
    // Third person with the game's camera (tpGame): ours only for first person (the button, an aim), as Original style
    bool want = g_fpMode == FM_IMM ? g_tune.tpGame == 0 || s.toggled || aimFp : g_fpMode == FM_ORIGINAL ? s.toggled || aimFp : s.toggled;
    if (s.gcForce) want = false;  // 1.12.131 (user): the action playing has Game's camera on
    static bool togWas = false;  // 1.12.80 (OG glide): s.toggled as the last view saw it (cause: tick / state file)
    if (want != s.on) {
        s.on = want;
        s.stale = 0; s.smoothOk = false; s.lookOk = false;
        s.upOk = false; s.special = s.exiting = false; s.asRule = s.spRule = -1;
        FP_LOG("[oot_first_person] %s, model %lx head %d", s.on ? "on" : "off", s.model, s.head);
        // 1.12.80 (OG glide): every switch (button, Original style exit, aim start / end, tick) is the one glide below
        // (fpW over Switch in / out with its curve); the game camera's values are taken at the next sync (CoreSyncOut)
        if (s.on) { s.syncCap = false; s.swGameOk = s.swFovOk = false; }  // 1.12.190: the frozen start taken at the first glide view
        // 1.12.92 (rec 4): leaving first person from a look of yours (the axes the sync writes), the game camera gets the
        // view shown at the end (OnPlayerCam, over the switch-out glide): yaw and its pitch without the floor
        s.outOk = !s.on && g_cl.ok && s.syncCap && CoreWorld(g_cl.src, g_core.mode) && !s.zl && !s.held;
        if (s.outOk) { s.outY = Wrap(s.shownYaw + PI) * 180 / PI; s.outP = -s.shownPitch * 180 / PI; }
        s.swDir = s.on ? 1 : -1; s.swTick = Ticks();
        if (g_tune.log != 0)
            FP_LOG("[oot_first_person] switch %s start: %s, glide %.2f s softness %.0f / %.0f %% from %.2f", s.on ? "in" : "out",
                   swBtn ? "button" : s.swWhy[0] ? s.swWhy : s.toggled != togWas ? "first person tick / state file" : s.on ? "aim start" : "aim end",
                   s.on ? g_view.swIn : g_view.swOut, g_tune.glideStart * 100, g_tune.glideEnd * 100, s.fpW);
    }
    s.swWhy[0] = 0; togWas = s.toggled;
    u32 m = s.moves;
    s.stale = m != s.movesSeen ? 0 : s.stale + 1;
    s.movesSeen = m;
    // the blend weight: toward 1 while on, 0 while off; a pause / loading (stale) cuts to the game's camera
    u64 now = Ticks();
    float dt = s.blendTick ? fminf(static_cast<float>(now - s.blendTick) / static_cast<float>(TickFreq()), 0.1f) : 0.f;
    s.blendTick = now;
    bool live = s.on && s.stale <= STALE_LIMIT;
    if (!s.on && !GcOn()) AimLoopEnd(now);  // 1.12.176: the mouse aim loop ends with first person (AimLook only runs while live; GcLook runs its own)
    float swT = live ? g_view.swIn : g_view.swOut;
    // glides: the General tab's softness over the switch's own direction (start = where it leaves, end = where it arrives).
    // Turned around midway: the time share is moved so the blend stays where it is (GlideInv; the curve is not symmetric)
    float gS = g_tune.glideStart, gE = g_tune.glideEnd, camW0 = s.camW;
    static bool liveWas = false;
    if (live != liveWas && s.fpW > 0 && s.fpW < 1) s.fpW = live ? GlideInv(s.camW, gS, gE) : 1 - GlideInv(1 - s.camW, gS, gE);
    liveWas = live;
    if (s.stale > STALE_LIMIT) { s.fpW = 0; s.lastOk = false; }
    else if (swT <= 0) s.fpW = live ? 1.f : 0.f;
    else s.fpW = fminf(fmaxf(s.fpW + (live ? dt : -dt) / swT, 0.f), 1.f);
    {
        float pr = live ? s.fpW : 1 - s.fpW, e = Glide(pr, gS, gE);
        s.camW = live ? e : 1 - e;
    }
    {   // menu v2 step 6: View Third person: the eye behind him (tpW 1) or at his eyes (0: the button, an aim), gliding
        // over Glide in (to his eyes) / Glide out with the glide shape; while the game's camera shows, no glide
        bool tw = g_fpMode == FM_IMM && g_tune.tpGame == 0 && !s.toggled && !aimFp;
        float t = tw ? g_view.swOut : g_view.swIn, tpW0 = s.tpW;
        static u64 tpTick = 0;
        if (tw != s.tpWas) tpTick = now;
        // 1.12.105: with the softness of where it glides to (third person's / first person's)
        float tS = g_tune.*VSPLIT[V_GS][tw ? 1 : 0], tE = g_tune.*VSPLIT[V_GE][tw ? 1 : 0];
        if (tw != s.tpWas && s.tpLin > 0 && s.tpLin < 1) s.tpLin = tw ? GlideInv(s.tpW, tS, tE) : 1 - GlideInv(1 - s.tpW, tS, tE);
        if (s.fpW <= 0 || t <= 0) s.tpLin = tw ? 1.f : 0.f;
        else s.tpLin = fminf(fmaxf(s.tpLin + (tw ? dt : -dt) / t, 0.f), 1.f);
        float pr = tw ? s.tpLin : 1 - s.tpLin, e = Glide(pr, tS, tE);
        s.tpW = tw ? e : 1 - e;
        // log: one line per view while the first <-> third person glide runs (blend share w and its change this view)
        if (g_tune.log != 0 && (s.camW != camW0 || s.tpW != tpW0)) {
            bool sw = s.camW != camW0;
            FP_LOG("[oot_first_person] glide %s t %.2f p %.3f view %.1f %.1f w %.3f dw %+.4f", sw ? (live ? "switch in" : "switch out")
                   : tw ? "to third person" : "to his eyes", static_cast<float>(now - (sw ? s.swTick : tpTick)) / static_cast<float>(TickFreq()),
                   sw ? (live ? s.camW : 1 - s.camW) : (tw ? s.tpW : 1 - s.tpW), s.shownYaw * 180 / PI, s.shownPitch * 180 / PI,
                   sw ? s.camW : s.tpW, sw ? s.camW - camW0 : s.tpW - tpW0);
        }
        if (tw != s.tpWas && g_tune.log != 0)
            FP_LOG("[oot_first_person] third person %s: %s, glide %.2f s from %.2f", tw ? "start" : "end",
                   g_fpMode != FM_IMM ? "view changed" : g_tune.tpGame != 0 ? "the game's camera" : s.toggled ? "button" : aimFp ? "aim" : "button off / aim end", t, s.tpLin);
        s.tpWas = tw;
    }
    if (s.swDir != 0 && g_tune.log != 0) {  // 1.12.80 (OG glide): the switch's end (or a pause / loading cutting it)
        float t = static_cast<float>(now - s.swTick) / static_cast<float>(TickFreq());
        if (s.stale > STALE_LIMIT) FP_LOG("[oot_first_person] switch %s cut after %.2f s: pause / loading", s.swDir > 0 ? "in" : "out", t);
        else if (s.swDir > 0 && s.fpW >= 1) FP_LOG("[oot_first_person] switch in end after %.2f s", t);
        else if (s.swDir < 0 && s.fpW <= 0) FP_LOG("[oot_first_person] switch out end after %.2f s", t);
    }
    if (s.stale > STALE_LIMIT || (s.swDir > 0 && s.fpW >= 1) || (s.swDir < 0 && s.fpW <= 0)) s.swDir = 0;
    {   // the game's camera in third person: start / end log, the look from its view (GcLook)
        static bool gcWas = false;
        bool gc = GcOn();
        if (gc != gcWas && g_tune.log != 0)
            FP_LOG("[oot_first_person] game camera third person %s: %s", gc ? "start" : "end", gc ? (s.fpW > 0 ? "first person off, glide out" : "chosen")
                   : s.on ? (swBtn ? "button" : "aim") : "view / camera choice changed");
        gcWas = gc;
        // (user 2026-12-06, GameBanana feedback): Original Style / Default Game Camera take the Third person camera's height,
        // side and tilt too (were: the zoom's distance only, GcView full = false)
        s.gcShownWas = s.gcShown; s.gcShown = gc || GcDistOn() ? 2 : 0;  // 1.12.193
        if (gc) { GcLook(P<const float>(view + 0x08), pad, now); AimSpeedNote(pad, s.look, "game camera"); GcView(P<float>(view + 0x08)); }
        else if (GcDistOn()) GcView(P<float>(view + 0x08));  // 1.12.169: the zoom's distance below the game's ~2 m
        if (!gc && !s.on) { const float* gm = P<const float>(view + 0x08); AimSpeedNote(pad, atan2f(-gm[8], -gm[10]), "game camera (mod view off)"); }
    }
    if (s.talkHold && Runs() && s.link) {  // 1.12.104: the shop's hide bit again, later in the frame (its talk clears it each update)
        u32 fl = Rd<u32>(s.link + 0x518);
        if (!(fl & 0x400)) *P<u32>(s.link + 0x518) = fl | 0x400;
    }
    if (!Runs() || s.stale > STALE_LIMIT) { s.moving = s.back = s.rideMove = false; s.turnVel = s.pitchVel = s.yawVel = s.pitVel = 0; }  // 1.12.78: rideMove
    if (s.stale > STALE_LIMIT) s.smoothOk = false;
    if (s.fpW <= 0) { Projection(s.mgr, false); GcFov(s.mgr, GcOn()); ViewCheck(nullptr, false); return; }
    GcFov(s.mgr, false);
    Projection(s.mgr, true);

    float* mat = P<float>(view + 0x08);
    float game[12];
    for (int i = 0; i < 12; i++) game[i] = mat[i];
    for (int i = 0; i < 12; i++) s.gMat[i] = game[i];  // 1.12.96 (Stop at walls)
    s.gMatOk = true;
    if (live) {
        OurView(view, pad);
        CoreView(game);  // 1.12.60 phase 14a (read only)
        bool wrote = false;
        for (int i = 0; i < 12; i++) if (mat[i] != game[i]) wrote = true;
        if (wrote) {
            for (int i = 0; i < 12; i++) s.lastOurs[i] = mat[i];
            s.lastOk = true;
            s.lastLinkOk = s.link != 0;  // 1.12.80 (OG glide)
            if (s.lastLinkOk) for (int k = 0; k < 3; k++) s.lastLink[k] = Rd<float>(s.link + 0x31c + 4 * k);
        }
    }
    ViewCheck(mat, live);  // 1.12.173
    if (s.fpW >= 1 || !s.lastOk) { if (!live) Projection(s.mgr, false); return; }
    // between the game's camera and ours (going in: ours now; going out: our last): rotation slerped, eye lerped
    float w = s.camW;
    // 1.12.190 (user, Triforce rec 2026-12-02 17:26, Original style, bow: a small jitter on the switch to first person):
    // the glide in started from the game's live camera, which at an aim start moves on its own into its aim camera
    // (over the shoulder, its fov 49): two motions mixed. Going in, the game's camera at the switch's first view is the
    // start, moved with him (as our last eye going out)
    if (live && g_tune.swFreeze != 0) {
        if (!s.swGameOk) {
            for (int i = 0; i < 12; i++) s.swGame[i] = game[i];
            // 1.12.193 (user, Triforce rec 2026-12-02 17:44, walking: an offset where the ease to his head starts; glidecam:
            // the start eye 4.9 m from him, his game camera showed 1 m): the views before showed the game's camera through
            // GcView (game_camera_dist 1: pulled in 3.5 m), but with first person on GcView no longer runs, so the start
            // was its raw camera. The start is what was shown
            if (s.gcShownWas) GcView(s.swGame, s.gcShownWas == 2);
            for (int k = 0; k < 3; k++) s.swLink[k] = s.link ? Rd<float>(s.link + 0x31c + 4 * k) : 0;
            s.swGameOk = true;
            if (g_tune.log != 0) FP_LOG("[oot_first_person] switch in: the game's camera frozen as its start (w %.3f, as shown: %s)", w,
                                        s.gcShownWas == 2 ? "its Distance / height / side / tilt" : s.gcShownWas == 1 ? "its distance" : "raw");
        }
        for (int i = 0; i < 12; i++) game[i] = s.swGame[i];
        if (s.link) {   // his move since: the frozen eye moves with him (view matrix: t = -R * eye)
            float d[3];
            for (int k = 0; k < 3; k++) d[k] = Rd<float>(s.link + 0x31c + 4 * k) - s.swLink[k];
            for (int i = 0; i < 3; i++) game[4 * i + 3] -= game[4 * i] * d[0] + game[4 * i + 1] * d[1] + game[4 * i + 2] * d[2];
        }
    }
    const float* o = live ? mat : s.lastOurs;
    float ours[12];
    for (int i = 0; i < 12; i++) ours[i] = o[i];
    auto eyeOf = [](const float* v, float* e) { for (int k = 0; k < 3; k++) e[k] = -(v[k] * v[3] + v[4 + k] * v[7] + v[8 + k] * v[11]); };
    float eg[3], eo[3], qg[4], qo[4], q[4];
    eyeOf(game, eg); eyeOf(ours, eo);
    // 1.12.80 (OG glide): going out, our last eye moves with him (it stayed where first person ended: an exit by a roll,
    // slash or damage left it behind while he moved on, and the glide pulled through him)
    if (!live && s.lastLinkOk && s.link)
        for (int k = 0; k < 3; k++) eo[k] += Rd<float>(s.link + 0x31c + 4 * k) - s.lastLink[k];
    QFromCols(game, game + 4, game + 8, qg);
    QFromCols(ours, ours + 4, ours + 8, qo);
    QSlerp(qg, qo, w, q);
    float ex[3] = {1, 0, 0}, ey[3] = {0, 1, 0}, ez[3] = {0, 0, 1}, r[3][3];
    QRot(q, ex, r[0]); QRot(q, ey, r[1]); QRot(q, ez, r[2]);
    float e[3];
    for (int k = 0; k < 3; k++) e[k] = eg[k] + (eo[k] - eg[k]) * w;
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++) mat[4 * i + k] = r[i][k];
        mat[4 * i + 3] = -(r[i][0] * e[0] + r[i][1] * e[1] + r[i][2] * e[2]);
    }
    // 1.12.192 (user: still a jitter / lag on the switch in; rec 17:36 showed every input smooth): what is drawn, per
    // view of the glide: the blended eye and forward, the start (game, frozen) and the end (ours) eyes, his position,
    // the fov / near, the view object, his head hidden, the live game eye (to compare with the frozen one)
    if (g_tune.log != 0) {
        float lg[3]; eyeOf(s.gMat, lg);  // (s.gMat: the game's matrix this view, before the freeze)
        FP_LOG("[oot_first_person] glidecam %s w %.3f eye %.3f %.3f %.3f fwd %.3f %.3f %.3f | start %.3f %.3f %.3f end %.3f %.3f %.3f live %.3f %.3f %.3f | link %.3f %.3f %.3f | fov %.1f near %.3f view %lx head %d",
               live ? "in" : "out", w, e[0], e[1], e[2], r[2][0], r[2][1], r[2][2], eg[0], eg[1], eg[2], eo[0], eo[1], eo[2], lg[0], lg[1], lg[2],
               s.link ? Rd<float>(s.link + 0x31c) : 0.f, s.link ? Rd<float>(s.link + 0x320) : 0.f, s.link ? Rd<float>(s.link + 0x324) : 0.f,
               g_proj.setFov * 180 / PI, g_proj.setNear, view, s.scaled);
    }
}

// snap to target (docs/findings/snap-to-target.md): the getters, their 3 game calls and the zero bytes checked once;
// on a mismatch the option does nothing (the rest of the mod stays on)
bool g_snapOk;
bool SnapInit() {
    constexpr Fingerprint SNAP_FP[] = {
        {OFF_SNAP_DIST + 0x24, 0x3956E808},   // ldrb w8, [x0, #0x5ba]: AutoAimStartDist set in this param?
        {OFF_SNAP_ANGLE + 0x24, 0x3956EC08},  // ldrb w8, [x0, #0x5bb]: AutoAimFromInputDirAngleRad set?
        {0xa4097c, 0x940F99ED}, {0xa40530, 0x940F7B10}, {0x2efe19c, 0x977CA3E5},  // bl the getters (SNAP_RET - 4)
        {OFF_SNAP_ZERO, 0}, {OFF_SNAP_ZERO + 4, 0}, {OFF_SNAP_ZERO + 8, 0}, {OFF_SNAP_ZERO + 12, 0},
    };
    for (auto& f : SNAP_FP) {
        u32 w = Rd<u32>(Main() + f.off);
        if (w != f.word) {
            FP_LOG("[oot_first_person] snap to target: main+0x%lx is %08x, expected %08x: the option does nothing", f.off, w, f.word);
            return g_snapOk = false;
        }
    }
    FP_LOG("[oot_first_person] snap to target: getters and their game calls found");
    return g_snapOk = true;
}
// a getter's result (p = guest float*) for the call returning to lr: main+OFF_SNAP_ZERO while Snap to target is off
// (only the 3 game calls; the param's own load / copy code keeps the real field). Compared in 32 bits: no PAC bits
uintptr_t SnapParam(uintptr_t lr, uintptr_t p) {
    if (!g_snapOk || g_tune.snapTarget != 0) return p;
    for (uintptr_t r : SNAP_RET) if (static_cast<u32>(lr - Main()) == r) return Main() + OFF_SNAP_ZERO;
    return p;
}

// fingerprints of the hook sites (the same main on Switch and in Hookshot), state reset; false: not installed
bool FpInit() {
    for (auto& f : FINGERPRINTS) {
        u32 w = Rd<u32>(Main() + f.off);
        if (w != f.word) {
            FP_LOG("[oot_first_person] main+0x%lx is %08x, expected %08x (other build, or First Person 1.x still on): not installed", f.off, w, f.word);
            return false;
        }
    }
    s.head = s.root = s.neck = s.spine = s.spine1 = -1;
    s.clavL = s.clavR = s.wpnL = s.wpnR = s.item = -1;
    s.heldItem = s.heldPose = -1;  // 1.12.77 (step 3)
    s.idxLR = s.idxUD = s.idxPitch = s.idxHook = -1;
    s.asRule = s.spRule = -1;
    DefaultSettings();
    DefaultPoses();
    SnapInit();
    SprintInit();  // 1.12.113
    FP_LOG("[oot_first_person] fp tune @ %p", &g_tune);
    return true;
}
