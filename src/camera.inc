// camera.inc (part of main.cpp, included there in this order; split 1.12.109): quaternion helpers, the camera in an
// action (Special: glued / head motion added), camera offsets, the eye
bool IsGameplayView(uintptr_t view) {
    if (Rd<uintptr_t>(view) != Main() + OFF_VT_VIEW) return false;
    uintptr_t mgr = Rd<uintptr_t>(Main() + OFF_CAMMGR);
    mgr = mgr ? Rd<uintptr_t>(mgr) : 0;
    if (!mgr || !Rd<u32>(mgr + 0x20)) return false;
    uintptr_t cams = Rd<uintptr_t>(mgr + 0x28);
    uintptr_t cam0 = cams ? Rd<uintptr_t>(cams) : 0;
    return cam0 && Rd<uintptr_t>(cam0 + 0x78) == view;
}

// quaternions (x, y, z, w); rotations given as three world-space columns
void QFromCols(const float* c0, const float* c1, const float* c2, float q[4]) {
    float m00 = c0[0], m10 = c0[1], m20 = c0[2], m01 = c1[0], m11 = c1[1], m21 = c1[2], m02 = c2[0], m12 = c2[1], m22 = c2[2];
    float tr = m00 + m11 + m22;
    if (tr > 0) { float k = 0.5f / sqrtf(tr + 1); q[3] = 0.25f / k; q[0] = (m21 - m12) * k; q[1] = (m02 - m20) * k; q[2] = (m10 - m01) * k; }
    else if (m00 > m11 && m00 > m22) { float k = 2 * sqrtf(1 + m00 - m11 - m22); q[3] = (m21 - m12) / k; q[0] = 0.25f * k; q[1] = (m01 + m10) / k; q[2] = (m02 + m20) / k; }
    else if (m11 > m22) { float k = 2 * sqrtf(1 + m11 - m00 - m22); q[3] = (m02 - m20) / k; q[0] = (m01 + m10) / k; q[1] = 0.25f * k; q[2] = (m12 + m21) / k; }
    else { float k = 2 * sqrtf(1 + m22 - m00 - m11); q[3] = (m10 - m01) / k; q[0] = (m02 + m20) / k; q[1] = (m12 + m21) / k; q[2] = 0.25f * k; }
    float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (int i = 0; i < 4; i++) q[i] /= l;
}
void QMul(const float a[4], const float b[4], float o[4]) {
    float r[4] = {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                  a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
    for (int i = 0; i < 4; i++) o[i] = r[i];
}
void QConj(const float a[4], float o[4]) { o[0] = -a[0]; o[1] = -a[1]; o[2] = -a[2]; o[3] = a[3]; }
void QSlerp(const float a[4], const float b0[4], float t, float o[4]) {
    float b[4] = {b0[0], b0[1], b0[2], b0[3]}, d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (d < 0) { d = -d; for (int i = 0; i < 4; i++) b[i] = -b[i]; }
    float wa = 1 - t, wb = t;
    if (d < 0.9995f) { float th = acosf(d), sn = sinf(th); wa = sinf((1 - t) * th) / sn; wb = sinf(t * th) / sn; }
    float r[4], l = 0;
    for (int i = 0; i < 4; i++) { r[i] = wa * a[i] + wb * b[i]; l += r[i] * r[i]; }
    l = sqrtf(l);
    for (int i = 0; i < 4; i++) o[i] = r[i] / l;
}
// v turned by q
void QRot(const float q[4], const float v[3], float o[3]) {
    float t[3] = {2 * (q[1] * v[2] - q[2] * v[1]), 2 * (q[2] * v[0] - q[0] * v[2]), 2 * (q[0] * v[1] - q[1] * v[0])};
    float r[3] = {v[0] + q[3] * t[0] + q[1] * t[2] - q[2] * t[1], v[1] + q[3] * t[1] + q[2] * t[0] - q[0] * t[2],
                  v[2] + q[3] * t[2] + q[0] * t[1] - q[1] * t[0]};
    o[0] = r[0]; o[1] = r[1]; o[2] = r[2];
}
// 1.12.139: the rotation vector of q (world axis x angle, rad; the short way) and the rotation of a vector (angle = its length)
void QLog(const float q[4], float v[3]) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    if (w < 0) { x = -x; y = -y; z = -z; w = -w; }
    float sn = sqrtf(x * x + y * y + z * z);
    float k = sn < 1e-6f ? 2.f : 2 * atan2f(sn, w) / sn;
    v[0] = x * k; v[1] = y * k; v[2] = z * k;
}
void QFromVec(const float v[3], float q[4]) {
    float a = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (a < 1e-6f) { q[0] = q[1] = q[2] = 0; q[3] = 1; return; }
    float sn = sinf(a / 2) / a;
    q[0] = v[0] * sn; q[1] = v[1] * sn; q[2] = v[2] * sn; q[3] = cosf(a / 2);
}
// our view (yaw, pitch) as a camera-to-world rotation: columns right, up, back (as built in ViewHook)
void ViewQuat(float look, float pitch, float q[4]) {
    float cp = cosf(pitch), f[3] = {cp * sinf(look), sinf(pitch), cp * cosf(look)};
    float b[3] = {-f[0], -f[1], -f[2]}, r[3] = {b[2], 0, -b[0]};
    float rl = sqrtf(r[0] * r[0] + r[2] * r[2]);
    if (rl > 1e-5f) { r[0] /= rl; r[2] /= rl; } else { r[0] = 1; r[2] = 0; }
    float u[3] = {b[1] * r[2] - b[2] * r[1], b[2] * r[0] - b[0] * r[2], b[0] * r[1] - b[1] * r[0]};
    QFromCols(r, u, b, q);
}
// world rotation of bone i (columns normalised)
bool BoneQuat(int i, float q[4]) {
    if (!s.model || i < 0) return false;
    const float* m = P<const float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x20) + 0x40 * i);
    float c[3][3];
    for (int k = 0; k < 3; k++) {
        float l = sqrtf(m[4 * k] * m[4 * k] + m[4 * k + 1] * m[4 * k + 1] + m[4 * k + 2] * m[4 * k + 2]);
        if (l < 1e-9f) return false;
        for (int j = 0; j < 3; j++) c[k][j] = m[4 * k + j] / l;
    }
    QFromCols(c[0], c[1], c[2], q);
    return true;
}

// rotation matrix rows of q
void QToM(const float q[4], float m[3][3]) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    m[0][0] = 1 - 2 * (y * y + z * z); m[0][1] = 2 * (x * y - z * w); m[0][2] = 2 * (x * z + y * w);
    m[1][0] = 2 * (x * y + z * w); m[1][1] = 1 - 2 * (x * x + z * z); m[1][2] = 2 * (y * z - x * w);
    m[2][0] = 2 * (x * z - y * w); m[2][1] = 2 * (y * z + x * w); m[2][2] = 1 - 2 * (x * x + y * y);
}
// q = Ry(e0) * Rx(e1) * Rz(e2) (yaw, pitch, roll) and back
void QEuler(const float e[3], float q[4]) {
    float qy[4] = {0, sinf(e[0] * 0.5f), 0, cosf(e[0] * 0.5f)}, qx[4] = {sinf(e[1] * 0.5f), 0, 0, cosf(e[1] * 0.5f)};
    float qz[4] = {0, 0, sinf(e[2] * 0.5f), cosf(e[2] * 0.5f)}, t[4];
    QMul(qy, qx, t); QMul(t, qz, q);
}
void EulerOf(const float q[4], float e[3]) {
    float m[3][3]; QToM(q, m);
    e[1] = asinf(fminf(fmaxf(-m[1][2], -1.f), 1.f));
    e[0] = atan2f(m[0][2], m[2][2]);
    e[2] = atan2f(m[1][0], m[1][1]);
}

// 1.10.48 head follow ends: s.exiting while the eye eases off his head over the action's glide back (Eye, offW).
// 1.12.63 (phase 14d): the view's own glide out is the look core's fade (core_look.inc); the exit spring and the keep
// that wrote our look back are gone
void ExitStart() {
    s.special = false;
    s.exiting = true; s.exitTick = Ticks(); s.exitEye = s.sp.eye == E_HEAD;
    FP_LOG("[oot_first_person] head follow off, rule %d mode %d exit %d", s.spRule, s.sp.mode, s.sp.exit);
}

// menu v2 step 4 (General "Camera shake from his head", headFollow 0..1): a glued view (his face, qt) turns only that
// share of the way from where his face was at the start. The turn since the start is kept as a rotation vector that
// stays continuous through whole turns (a roll's 360 deg), so the share never jumps; 1 = qt as is (as before)
void HeadShake(float qt[4], bool start) {
    if (start) { for (int i = 0; i < 4; i++) s.hfQ0[i] = qt[i]; s.hfV[0] = s.hfV[1] = s.hfV[2] = 0; }
    float ic[4], dq[4];
    QConj(s.hfQ0, ic); QMul(qt, ic, dq);  // world turn since the start: qt = dq q0
    if (dq[3] < 0) for (int i = 0; i < 4; i++) dq[i] = -dq[i];
    float vl = sqrtf(dq[0] * dq[0] + dq[1] * dq[1] + dq[2] * dq[2]);
    if (vl > 1e-6f) {  // the angle (0..pi) plus whole turns about this axis, nearest the last vector
        float ang = 2 * atan2f(vl, dq[3]), ax[3] = {dq[0] / vl, dq[1] / vl, dq[2] / vl};
        float t = s.hfV[0] * ax[0] + s.hfV[1] * ax[1] + s.hfV[2] * ax[2];
        float a = ang + 2 * PI * roundf((t - ang) / (2 * PI));
        for (int k = 0; k < 3; k++) s.hfV[k] = ax[k] * a;
    } else {  // no turn, or whole turns: keep the last axis
        float pl = sqrtf(s.hfV[0] * s.hfV[0] + s.hfV[1] * s.hfV[1] + s.hfV[2] * s.hfV[2]);
        float n = pl > 1e-6f ? 2 * PI * roundf(pl / (2 * PI)) / pl : 0.f;
        for (int k = 0; k < 3; k++) s.hfV[k] *= n;
    }
    float hf = fminf(fmaxf(TV(V_SHAKE), 0.f), 1.f);
    if (hf >= 1) return;
    float vn = sqrtf(s.hfV[0] * s.hfV[0] + s.hfV[1] * s.hfV[1] + s.hfV[2] * s.hfV[2]), h = hf * vn * 0.5f;
    float sc = vn > 1e-6f ? sinf(h) / vn : 0.f, d[4] = {s.hfV[0] * sc, s.hfV[1] * sc, s.hfV[2] * sc, cosf(h)};
    QMul(d, s.hfQ0, qt);
}

// head follow per action (rule + profile from OnActor): s.special, s.sp, the roll / flip cut, and the head's frame the
// look core anchors on (core_look.inc). full: s.qHead = his face (Head bone: X up the neck, Y face, tilted by faceTilt),
// calmed by the profile's calm. add: s.qAddW = his head's turn since the start in his body-yaw frame (the drawn root's
// turn taken out), scaled per axis, capped, faded in over `in` s, as a world turn. 1.12.63 (14d): the view itself is
// the look core's (no s.qShown here any more)
void Special() {
    float q[4];
    u64 now = Ticks();
    bool ok = TV(V_SHAKE) != 0 && s.spine1 >= 0 && s.head >= 0 && BoneQuat(s.spine1, q);
    if (ok && !s.upOk) {  // the Spine_1-local vector that is world up: fixed (upX/Y/Z) or taken from the pose now
        float qc[4], up[3] = {0, 1, 0}, now[3];
        QConj(q, qc); QRot(qc, up, now);
        FP_LOG("[oot_first_person] spine up %.4f %.4f %.4f", now[0], now[1], now[2]);
        float fx = g_tune.upX, fy = g_tune.upY, fz = g_tune.upZ, fl = sqrtf(fx * fx + fy * fy + fz * fz);
        if (fl > 0.5f) { s.spineUp[0] = fx / fl; s.spineUp[1] = fy / fl; s.spineUp[2] = fz / fl; }
        else for (int k = 0; k < 3; k++) s.spineUp[k] = now[k];
        s.upOk = true;
    }
    float tilt = 0;
    if (ok) { float w[3]; QRot(q, s.spineUp, w); tilt = acosf(fminf(fmaxf(w[1], -1.f), 1.f)) * 180 / PI; }
    s.tilt = tilt;
    if (!s.flip) s.flipCap = false;  // 1.12.178: the next flip takes its head offset anew
    if (ok && s.link) {  // 1.11.2 chest direction (Spine_1 x runs up the spine)
        float sp0[3], sx[3], sy[3], sz[3];
        BoneWorld(s.spine1, sp0, sx, sy);
        sz[0] = sx[1] * sy[2] - sx[2] * sy[1]; sz[1] = sx[2] * sy[0] - sx[0] * sy[2]; sz[2] = sx[0] * sy[1] - sx[1] * sy[0];
        if (tilt < 20 && !s.special) {  // upright: the axis along his drawn facing, and its sign
            float fr = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) + g_tr.rootD;
            float fx = sinf(fr), fz = cosf(fr), dy = sy[0] * fx + sy[2] * fz, dz = sz[0] * fx + sz[2] * fz;
            if (fmaxf(fabsf(dy), fabsf(dz)) > 0.7f) {
                int ax = fabsf(dy) >= fabsf(dz) ? 1 : 2;
                if (ax != s.chestAx) FP_LOG("[oot_first_person] chest axis %d dy %.2f dz %.2f", ax, dy, dz);
                s.chestAx = ax; s.chestSign = (ax == 1 ? dy : dz) > 0 ? 1.f : -1.f;
            }
        }
        const float* ca = s.chestAx == 2 ? sz : sy;
        float cv[3] = {ca[0] * s.chestSign, ca[1] * s.chestSign, ca[2] * s.chestSign};
        s.chestY = s.chestAx ? cv[1] : 0;
        bool rf = s.rolling || s.flip;
        if (s.hfCut && tilt < 25) s.cutUpright = true;
        bool again = s.hfCut && s.cutUpright && tilt > 60;  // the next roll in the same state
        if (again) s.hfCut = s.cutUpright = false;
        {   // 1.11.5: chest angle in the plane of his facing (0 forward, 90 up, 180 back, 270 down)
            float fr = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) + g_tr.rootD;
            float h = cv[0] * sinf(fr) + cv[2] * cosf(fr);
            float ang = atan2f(cv[1], h) * 180 / PI;
            if (ang < 0) ang += 360;
            float prev = s.chestAng;
            s.chestAng = ang;
            if (rf && (!s.rfWas || again)) { s.rfStart = ang; s.rfTurn = 0; s.cutDeg = 999; s.rfAny = true; }
            else if (rf && s.chestAx) {
                float d = ang - prev;
                if (d > 180) d -= 360; else if (d < -180) d += 360;
                s.rfTurn += d;
                float cut = s.rolling ? g_tune.rollCut : g_tune.flipCut, to = cut - prev;  // passed cut on the way prev -> ang?
                while (to > 180) to -= 360;
                while (to < -180) to += 360;
                bool passed = (d > 0 && to > 0 && to <= d) || (d < 0 && to < 0 && to >= d);
                // 1.11.7: armed only once the roll / flip has turned 90 deg (a wobble at the start passed roll 30 at once)
                if (s.special && !s.hfCut && passed && fabsf(s.rfTurn) >= 90) {
                    s.hfCut = true; s.cutDeg = cut;
                    FP_LOG("[oot_first_person] head follow cut: %s chest %.0f -> %.0f deg (start %.0f, turned %.0f) tilt %.0f", s.rolling ? "roll" : "flip", prev, ang, s.rfStart, s.rfTurn, tilt);
                }
            }
        }
        s.rfWas = rf;
    }
    bool was = s.special;
    // 1.12.53 (user: hopping while aiming still turned his body; log aim-rec3: SideStep_L / R / B with head follow on
    // (special) turned the animation's body ~150 deg while our drawn body was off): no head follow while the item's aim
    // clip is in his hand in the air (aimHopHold)
    bool want = ok && s.asSpecial && (s.asProf.mode != M_ADD || s.link) && !((s.rolling || s.flip) && s.hfCut) &&
                !(s.airAim && g_tune.aimHopHold != 0);
    // another rule while following: same mode carries on with its profile, another mode ends this one first
    if (was && want && s.asRule != s.spRule && s.asProf.mode != s.sp.mode) { ExitStart(); was = false; }
    if (was && !want) ExitStart();
    s.special = want;
    bool start = s.special && !was;
    if (s.special) { s.sp = s.asProf; s.spRule = s.asRule; s.spNeck = s.sp.look != L_FREE; s.spLock = s.sp.look == L_LOCK; }
    // the eye's ease off his head after it (also under an add that starts while it runs)
    if (s.exiting && static_cast<float>(now - s.exitTick) / TickFreq() >= fmaxf(s.sp.out, 0.01f)) s.exiting = false;
    if (start) {
        s.startTick = now;
        for (int k = 0; k < 3; k++) s.acc[k] = 0;
        FP_LOG("[oot_first_person] head follow on, rule %d %s mode %d tilt %.0f", s.spRule, s.spRule >= 0 ? HF_NAMES[s.spRule].n : "-", s.sp.mode, tilt);
    }
    // glides: the action's Start / End softness (General's unless its own)
    float tinT = static_cast<float>(now - s.startTick) / TickFreq(), tin = GlideP(tinT / fmaxf(s.sp.in, 0.01f), s.sp.gS, s.sp.gE);
    if (s.special && tin < 1) GlideNote("glide in", tinT, tin, 2);
    if (s.special && s.sp.mode == M_FULL) {
        float hx[3], hy[3], ht[3];
        BoneWorld(s.head, ht, hx, hy);
        // face view: up = head X, forward = head Y (made orthogonal), tilted by faceTilt
        float up[3] = {hx[0], hx[1], hx[2]}, d = hy[0] * up[0] + hy[1] * up[1] + hy[2] * up[2];
        float fw[3] = {hy[0] - d * up[0], hy[1] - d * up[1], hy[2] - d * up[2]};
        float l = sqrtf(fw[0] * fw[0] + fw[1] * fw[1] + fw[2] * fw[2]);
        if (l < 1e-5f) s.special = false;
        else {
            for (int k = 0; k < 3; k++) fw[k] /= l;
            float bk[3] = {-fw[0], -fw[1], -fw[2]};
            float rt[3] = {up[1] * bk[2] - up[2] * bk[1], up[2] * bk[0] - up[0] * bk[2], up[0] * bk[1] - up[1] * bk[0]};
            float qf[4], qp[4], qt[4];
            QFromCols(rt, up, bk, qf);
            float ap = g_tune.faceTilt * PI / 180 * 0.5f;
            qp[0] = sinf(ap); qp[1] = 0; qp[2] = 0; qp[3] = cosf(ap);
            QMul(qf, qp, qt);
            HeadShake(qt, start);
            // 1.12.178 (user rec 2026-11-28 22:58: the backflip went over in a curve, not straight up along the look): his
            // head started 42 deg off his body (ZL's shield pose), and the flip turns his body about its side axis, so the
            // head's path was that circle tilted sideways. At the flip's first view the head's offset from his body (his
            // facing, level) is taken; through the flip the view is the head with that offset taken out = his body's own
            // turn over (plus what the head does in the flip). The view shown fades in from the one before as for any start
            if (s.flip && !s.flipCap) {
                float fe[3] = {Wrap(atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) + PI), 0, 0}, qb[4], ib[4];
                QEuler(fe, qb); QConj(qb, ib); QMul(ib, qt, s.qFlipOff);
                s.flipCap = true;
                if (g_tune.log != 0) {
                    float oe[3]; EulerOf(s.qFlipOff, oe);
                    FP_LOG("[oot_first_person] flip: head off his body by yaw %.1f pitch %.1f roll %.1f, taken out", oe[0] * 180 / PI, oe[1] * 180 / PI, oe[2] * 180 / PI);
                }
            }
            if (s.flipCap) {
                float io[4], r[4];
                QConj(s.qFlipOff, io); QMul(qt, io, r);
                for (int i = 0; i < 4; i++) qt[i] = r[i];
            }
            if (start) {  // the look core fades in from the view shown (the eye's ease off the head ends here)
                for (int i = 0; i < 4; i++) s.qHead[i] = qt[i];
                s.exiting = false;
            }
            QSlerp(s.qHead, qt, fminf(fmaxf(1 - s.sp.calm, 0.01f), 1.f), s.qHead);
            // 1.12.105 log (user: climbing young Link, the glued view not exactly on his head): per view his face's
            // direction, its step since the last view, the view's gap to it (calm) and the head bone's move (m). A step of
            // 0 then twice the size = the bones read before this update's skeleton calc (one view behind)
            if (g_tune.log != 0) {
                static float qPrev[4]; static float hPrev[3]; static bool pOk = false; static u64 pT = 0;
                auto qAng = [](const float* a, const float* b) { float d = fabsf(a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]); return 2 * acosf(fminf(d, 1.f)) * 180 / PI; };
                bool fresh = start || !pOk || now - pT > TickFreq() / 5;
                float step = fresh ? 0 : qAng(qPrev, qt), gap = qAng(s.qHead, qt);
                float mv = fresh ? 0 : sqrtf((ht[0] - hPrev[0]) * (ht[0] - hPrev[0]) + (ht[1] - hPrev[1]) * (ht[1] - hPrev[1]) + (ht[2] - hPrev[2]) * (ht[2] - hPrev[2]));
                FP_LOG("[oot_first_person] glued %s age %d calm %.2f face yaw %.1f pitch %.1f step %.2f gap %.2f head moved %.3f m dt %.1f ms",
                       s.spRule >= 0 ? HF_NAMES[s.spRule].n : "-", g_age, s.sp.calm, atan2f(fw[0], fw[2]) * 180 / PI, asinf(fminf(fmaxf(fw[1], -1.f), 1.f)) * 180 / PI,
                       step, gap, mv, fresh ? 0.f : static_cast<float>(now - pT) * 1000 / TickFreq());
                for (int i = 0; i < 4; i++) qPrev[i] = qt[i];
                for (int k = 0; k < 3; k++) hPrev[k] = ht[k];
                pOk = true; pT = now;
            }
        }
    } else if (s.special) {  // add
        float hq[4];
        if (!BoneQuat(s.head, hq)) s.special = false;
        else {
            float frame = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) + g_tr.rootD;  // as drawn
            float fq[4] = {0, sinf(-frame * 0.5f), 0, cosf(-frame * 0.5f)}, hl[4], nw[4], ic[4], dq[4];
            QMul(fq, hq, hl);
            // 1.12.130 (user rec 17:48: a jitter at each landing while walking, Jump / Land Steady -> Move head motion): at
            // the start his head is still where the head calm / turn hold put it (HeadTurn sees the add one update later, the
            // landing's facing step holds it for hfWin + hfFade updates more); its way back to the animation's pose was
            // counted as head motion and stayed in the view. The reference is taken anew until that is over (2 updates;
            // in basic movement while the hold's window runs, 12 at most)
            if (start) s.addStart = s.moves;
            bool settling = s.moves - s.addStart < 2 || (AddWalk() && s.hfLeft > 0 && s.moves - s.addStart < 12);
            if (start || settling) for (int i = 0; i < 4; i++) s.hlS[i] = hl[i];
            QSlerp(s.hlS, hl, fminf(fmaxf(1 - s.sp.calm, 0.01f), 1.f), nw);
            QConj(s.hlS, ic); QMul(nw, ic, dq);  // this view's turn, his body frame
            for (int i = 0; i < 4; i++) s.hlS[i] = nw[i];
            if (dq[3] < 0) for (int i = 0; i < 4; i++) dq[i] = -dq[i];
            float vl = sqrtf(dq[0] * dq[0] + dq[1] * dq[1] + dq[2] * dq[2]);
            if (vl > 1e-7f) {
                float a = 2 * atan2f(vl, dq[3]) / vl;
                s.acc[0] += dq[1] * a; s.acc[1] += dq[0] * a; s.acc[2] += dq[2] * a;
            }
            float g[3] = {s.sp.yaw, s.sp.pitch, s.sp.roll}, o[3], mx = s.sp.max * PI / 180;
            float hf = fminf(fmaxf(TV(V_SHAKE), 0.f), 1.f);  // menu v2 step 4: Camera shake from his head
            for (int k = 0; k < 3; k++) {
                o[k] = s.acc[k] * g[k];
                if (mx > 0) o[k] = mx * tanhf(o[k] / mx);  // 1.10.51: soft limit
                o[k] *= tin * hf;
            }
            float D[4], B[4] = {0, sinf(frame * 0.5f), 0, cosf(frame * 0.5f)}, t1[4], t2[4];
            QEuler(o, D);
            QMul(B, D, t1); QMul(t1, fq, t2);  // B D B^-1 (fq = B^-1)
            for (int i = 0; i < 4; i++) s.qAddW[i] = t2[i];  // 1.12.61: the head motion as a world turn (the look core's anchor)
        }
    }
    // the action's eye offset weight (Eye): faded in with it, out with the eye's ease off the head
    float exT = static_cast<float>(now - s.exitTick) / TickFreq(), ex = GlideP(exT / fmaxf(s.sp.out, 0.01f), s.sp.gS, s.sp.gE);
    if (!s.special && s.exiting) GlideNote("glide back", exT, ex, 2);
    s.offW = s.special ? tin : s.exiting ? 1 - ex : 0;
}

// 1.10.53 (phase 9 step 1): an action whose Camera is Normal (or every action with headFollow 0) still applies its
// camera offset (cm, Eye) and view tilt / turn. Eased toward it over the action's fade in, back to 0 over its glide
// back; a change between two Normal actions eases the same way. 1.12.63: the look core adds the tilt / turn (s.nTT)
void NormalLayer() {
    u64 now = Ticks();
    float dt = s.nTick ? static_cast<float>(now - s.nTick) / TickFreq() : 1 / 30.f;
    s.nTick = now;
    dt = fminf(fmaxf(dt, 1 / 240.f), 0.1f);
    bool act = s.asRule >= 0 && !s.special && (s.asProf.mode == M_OFF || TV(V_SHAKE) == 0);
    // 1.12.72 (user: aiming, the view sits a little higher; a hop / jump with the aim drops it back toward his body, then
    // it rises again): the Aiming group's eye offset (default up 22 / side 10 cm) eased out in the hop's own group (no
    // offset) and back in after it; the item pin held the arms to that moving view. A hop with the aim clip in hand
    // (airAim) keeps the Aiming group's offset
    bool hopAim = s.airAim && !s.special && g_tune.aimHopEye != 0;
    if (hopAim) act = true;
    const Prof p = hopAim ? GroupProf(SlotNow(), SitType(HF_AIM)) : s.asProf;  // Phase B: the aim rule's action type
    float tgt[5] = {0, 0, 0, 0, 0};
    if (act) { tgt[0] = p.side; tgt[1] = p.up; tgt[2] = p.fwd; tgt[3] = p.turn; tgt[4] = p.tilt; s.nOut = p.out; s.nOutS = p.gS; s.nOutE = p.gE; }
    // glides: from where it is to the new target over its fade in / glide back on the glide curve (was an exponential ease)
    float tm = act ? p.in : s.nOut, gs = act ? p.gS : s.nOutS, ge = act ? p.gE : s.nOutE;
    float* cur[5] = {&s.nOff[0], &s.nOff[1], &s.nOff[2], &s.nTT[0], &s.nTT[1]};
    bool ch = false;
    for (int i = 0; i < 5; i++) ch = ch || tgt[i] != s.nTgt[i];
    if (ch) { for (int i = 0; i < 5; i++) { s.nFrom[i] = *cur[i]; s.nTgt[i] = tgt[i]; } s.nEl = 0; }
    else s.nEl += dt;
    float pr = GlideP(s.nEl / fmaxf(tm, 0.01f), gs, ge);
    bool run = false;
    for (int i = 0; i < 5; i++) { run = run || *cur[i] != tgt[i]; *cur[i] = s.nFrom[i] + (tgt[i] - s.nFrom[i]) * pr; }
    if (run) GlideNote(act ? "offset in" : "offset back", s.nEl, pr, 1);
}

// eye = his physics position + an offset in our drawn frame (yaw D): his head's posture as slow averages (height
// bobSlow, horizontal eyeSlowH ~3 s: lean, crouch) + eyeFwd along our own head turn (hy, hp). The game's turn
// animation leads with the head by 25-86 deg for ~0.2 s and swung a head-anchored eye up to 24 cm; here it reaches
// the eye only through the slow average. Special (rolls, flips, ragdoll, spin): 1:1 on the Head bone; after it the
// offset eases back over headOut.
bool Eye(float eye[3]) {
    if (!s.model || s.head < 0 || s.root < 0) return false;
    float h[3], ax[3], ay[3], base[3];
    BoneWorld(s.head, h, ax, ay);
    if (s.link) for (int k = 0; k < 3; k++) base[k] = Rd<float>(s.link + 0x31c + 4 * k);  // his position (physics)
    else BoneWorld(s.root, base);
    float face = s.drawOk ? s.drawYaw : (s.link ? atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) : 0);
    float c = cosf(face), sn = sinf(face), w[3], rel[3], hd[3];
    for (int k = 0; k < 3; k++) w[k] = h[k] + ax[k] * g_tune.eyeUp - base[k];  // head centre, eye height
    rel[0] = c * w[0] - sn * w[2]; rel[1] = w[1]; rel[2] = sn * w[0] + c * w[2];  // into the drawn frame (turned by -face)
    for (int k = 0; k < 3; k++) w[k] += ay[k] * g_tune.eyeFwd;  // the head's own eye point (special)
    hd[0] = c * w[0] - sn * w[2]; hd[1] = w[1]; hd[2] = sn * w[0] + c * w[2];
    float d2 = 0;
    for (int k = 0; k < 3; k++) d2 += (rel[k] - s.rel[k]) * (rel[k] - s.rel[k]);
    // the posture average holds still in special: the head's path through a roll is no posture (with slow averages it
    // left the eye low / forward for seconds after the roll, inside his torso when running on)
    // 1.12.132 (user rec 1 00:35, Ragdoll Button flight at 28-60 m/s): ragdolled (SlippingDown, not special), his body
    // flies up to 21 m away from his actor's position (base), so the head's offset is no posture: the ~3 s average
    // trailed it and the 1 m reset made the eye (and the third person camera) jump after him in steps. Ragdolled: the
    // offset 1:1, the bob stages too
    bool rag = RagdollState(s.asName);
    // 1.12.145 (user rec 1 00:42, mounting Epona: after he sat and looked forward the eye jumped): the average held still
    // through the glued action at a mid-climb value (0.3 m low, 0.7 m back), and when the action ended the eye slid
    // ~0.5 m from it to his seated head. When an action with the eye on his head ends and his head is more than 0.2 m
    // from the held average (a new posture: on the horse, after a climb; not the end of a roll, back where it began),
    // the average starts where his head is
    bool onHead = s.special && s.sp.eye == E_HEAD;
    static bool wasOnHead = false;
    bool headEnd = wasOnHead && !onHead && d2 > 0.04f;
    wasOnHead = onHead;
    if (headEnd && g_tune.log != 0)
        FP_LOG("[oot_first_person] eye average restarts at his head (%.2f m from the held one) as %s", sqrtf(d2), s.asName ? s.asName : "-");
    if (!s.smoothOk || d2 > 1.0f || rag || headEnd) {
        for (int k = 0; k < 3; k++) s.rel[k] = s.bobA[k] = s.bobB[k] = rel[k];
        s.smoothOk = true;
    }
    else if (!(s.special && s.sp.eye == E_HEAD))
        for (int k = 0; k < 3; k++) s.rel[k] += (rel[k] - s.rel[k]) * (k == 1 ? g_tune.bobSlow : g_tune.eyeSlowH);
    // menu v2 step 4 (General "Head bob", headBob 0..1): the offset above as a calm average too (two stages of 0.25 s:
    // his steps' bob, 2-3 per s, drops to a few %; crouch / lean come through in about 0.5 s); the eye takes the calm
    // one plus headBob of the bob on top (1 = s.rel as is, as before). An action's "Head bob: Steady" uses this eye
    // too; "Bobs with his head" rides his head's own eye point (below, scaled by Camera shake)
    u64 bnow = Ticks();
    float bdt = s.bobTick ? fminf(fmaxf(static_cast<float>(bnow - s.bobTick) / TickFreq(), 1 / 240.f), 0.1f) : 1 / 30.f;
    s.bobTick = bnow;
    float bk = 1 - expf(-bdt / 0.25f), bob = fminf(fmaxf(TV(V_BOB), 0.f), 1.f), rb[3];
    for (int k = 0; k < 3; k++) {
        if (rag) s.bobA[k] = s.bobB[k] = s.rel[k];
        else { s.bobA[k] += (s.rel[k] - s.bobA[k]) * bk; s.bobB[k] += (s.bobA[k] - s.bobB[k]) * bk; }
        rb[k] = bob >= 1 ? s.rel[k] : s.bobB[k] + (s.rel[k] - s.bobB[k]) * bob;
    }
    float cp = cosf(s.hp) * g_tune.eyeFwd, o[3];
    float st[3] = {rb[0] + cp * sinf(s.hy), rb[1] + sinf(s.hp) * g_tune.eyeFwd, rb[2] + cp * cosf(s.hy)};
    float k = 0;  // share of the head's own eye point
    float hf = fminf(fmaxf(TV(V_SHAKE), 0.f), 1.f);  // menu v2 step 4: Camera shake scales the ride on his head
    if (s.special) k = s.sp.eye == E_HEAD ? hf : 0.f;
    else if (s.exiting && s.exitEye) k = s.offW * hf;  // 1.10.48: eases off his head with the exit
    // 1.10.24: aiming eye offset (aimUp / aimFwd / aimSide), eased by aimW. 1.10.25: aiming, the eye rides the head's own
    // eye point 1:1 (the game's aim pose turns the face down the weapon), not the slow posture average
    s.aimW += ((g_tune.aimGame != 0 && (s.ranged || s.airAim) && !s.special ? 1.f : 0.f) - s.aimW) * 0.2f;  // 1.12.49 airAim
    if (s.aimW < 1e-3f) s.aimW = 0;   // 1.10.99 (run 20): the easing stalled at a denormal > 0 after any aim / lock-on, and the
                                      // aimW <= 0 checks kept the turn hold and the head calm off until a restart
    k = fmaxf(k, s.aimW);
    for (int i = 0; i < 3; i++) o[i] = st[i] + (hd[i] - st[i]) * k;
    // 1.10.53: the aim offset (was aimSide / aimUp / aimFwd * aimW) is the Aiming group's camera offset (NormalLayer)
    // 1.12.98 (user): an animation's camera offsets in first person only: faded out by the third person glide's weight
    float fpOnly = 1 - fminf(fmaxf(s.tpW, 0.f), 1.f);
    o[0] += s.nOff[0] * 0.01f * fpOnly; o[1] += s.nOff[1] * 0.01f * fpOnly; o[2] += s.nOff[2] * 0.01f * fpOnly;
    o[0] += s.sp.side * 0.01f * s.offW * fpOnly; o[1] += s.sp.up * 0.01f * s.offW * fpOnly; o[2] += s.sp.fwd * 0.01f * s.offW * fpOnly;  // per-action eye offset, cm
    eye[0] = base[0] + c * o[0] + sn * o[2]; eye[1] = base[1] + o[1] + g_tune.eyeY; eye[2] = base[2] - sn * o[0] + c * o[2];
    if (g_tune.log != 0 && s.views % 30 == 0)
        FP_LOG("[oot_first_person] eye base %.2f %.2f %.2f rel %.2f %.2f %.2f avg %.2f %.2f %.2f", base[0], base[1], base[2],
                    rel[0], rel[1], rel[2], s.rel[0], s.rel[1], s.rel[2]);
    return true;
}

// (user 2026-11-25: the third person camera on the horse its own; menu Camera > Third person camera > On horse) with
// "Own values on horseback" (tpHorse; per Link by the settings slots) the camera behind him takes the horse's distance,
// height, side, tilt and lag while he rides (s.riding, RideStep: a Horse* body state; mounting, getting off and falling
// off are not). Getting on and off glides between the two sets as the glide out to the camera behind him does (View
// "Glide back out" seconds, third person's start / end softness; turned around midway it keeps its place: GlideInv).
// Off (the default), or on the ground: the ground's values exactly, as before. The camera behind him reads its values
// here (TpUse: view.inc ViewEye / TpWall, core_look.inc CoreSyncOut); the zoom moves the distance in use (TpZoomDist)
enum { TH_LAG = TA_N };  // TpUse's index of the camera lag (one field for both Links, no TPAGE pair)
float Tune::* const TPH[TA_N][2] = {{&Tune::tpDistHY, &Tune::tpDistH}, {&Tune::tpHeightHY, &Tune::tpHeightH},
    {&Tune::tpSideHY, &Tune::tpSideH}, {&Tune::tpTiltHY, &Tune::tpTiltH}};
struct HorseGlide { float lin, w; bool want; u64 tick; } g_hg;  // linear progress (1 = the horse's), its share, toward, last call
bool HorseOwn() { return s.riding && g_tune.tpHorse != 0; }
// the horse values' share now (0 = the ground's, 1 = the horse's). Every call moves the glide on by the time since the
// last one (several calls in one view add up to that view's time), at most 0.1 s per call as the other glides
float HorseW() {
    u64 now = Ticks();
    float dt = g_hg.tick ? fminf(static_cast<float>(now - g_hg.tick) / static_cast<float>(TickFreq()), 0.1f) : 0.f;
    g_hg.tick = now;
    bool want = HorseOwn();
    float t = g_view.swOut, gS = g_tune.t3GlideStart, gE = g_tune.t3GlideEnd;
    if (want != g_hg.want) {
        if (g_hg.lin > 0 && g_hg.lin < 1) g_hg.lin = want ? GlideInv(g_hg.w, gS, gE) : 1 - GlideInv(1 - g_hg.w, gS, gE);
        if (g_tune.log != 0) FP_LOG("[oot_first_person] horse camera %s: glide %.2f s from %.2f", want ? "in" : "out", t, g_hg.w);
        g_hg.want = want;
    }
    if (t <= 0) g_hg.lin = want ? 1.f : 0.f;
    else g_hg.lin = fminf(fmaxf(g_hg.lin + (want ? dt : -dt) / t, 0.f), 1.f);
    float e = Glide(want ? g_hg.lin : 1 - g_hg.lin, gS, gE);
    g_hg.w = g_hg.lin <= 0 ? 0.f : g_hg.lin >= 1 ? 1.f : want ? e : 1 - e;  // the ends exact (0: the ground's values as they are)
    return g_hg.w;
}
// the value in use of the camera behind him: f = TA_DIST .. TA_TILT (the playing Link's, as TpA) or TH_LAG
float TpUse(int f) {
    float g = f < TA_N ? TpA(f) : g_tune.tpLag, w = HorseW();
    if (w <= 0) return g;
    float h = f < TA_N ? g_tune.*TPH[f][g_age == AGE_YOUNG ? 0 : 1] : g_tune.tpLagH;
    return w >= 1 ? h : g + (h - g) * w;
}
// the distance the zoom moves: the horse's while he rides with its own values, else the ground's (as before)
float& TpZoomDist() { return HorseOwn() ? g_tune.*TPH[TA_DIST][g_age == AGE_YOUNG ? 0 : 1] : TpA(TA_DIST); }
#ifdef HOOKSHOT
// offline check of the above (no game: a test program loads the DLL, reads a settings file with HsfpSettingsRoundTrip,
// then steps): riding / own values / young Link set as given, one step; out[15]: the 5 values in use (TA_DIST ..
// TA_TILT, TH_LAG), the ground's 5, the horse's 5. Returns the horse values' share
extern "C" __declspec(dllexport) float HsfpHorseStep(int riding, int own, int young, float* out) {
    s.riding = riding != 0; g_tune.tpHorse = own ? 1.f : 0.f; g_age = young ? AGE_YOUNG : AGE_ADULT;
    for (int f = 0; f <= TH_LAG; f++) {
        out[f] = TpUse(f);
        out[5 + f] = f < TA_N ? TpA(f) : g_tune.tpLag;
        out[10 + f] = f < TA_N ? g_tune.*TPH[f][young ? 0 : 1] : g_tune.tpLagH;
    }
    return g_hg.w;
}
#endif
