// head.inc (part of main.cpp, included there in this order; split 1.12.109): his head and neck turned to the view
// (HeadTurn), the bone chain, the turn hold (HeadFull)
// rotation by angle a around unit axis u (3x3, column-major like the bone matrices)
void AxisRot(const float u[3], float a, float r[9]) {
    float c = cosf(a), sn = sinf(a), t = 1 - c;
    r[0] = t * u[0] * u[0] + c;        r[3] = t * u[0] * u[1] - sn * u[2]; r[6] = t * u[0] * u[2] + sn * u[1];
    r[1] = t * u[0] * u[1] + sn * u[2]; r[4] = t * u[1] * u[1] + c;        r[7] = t * u[1] * u[2] - sn * u[0];
    r[2] = t * u[0] * u[2] - sn * u[1]; r[5] = t * u[1] * u[2] + sn * u[0]; r[8] = t * u[2] * u[2] + c;
}

// local of bone i (4x4 column-major at +0x20) turned by world yaw `yaw` (about world up) then pitch `pitch` (up > 0)
// around the axis right of `dirYaw`; parent world rotation from the last calc converts the world axes into local
void TurnBone(int i, int parent, float yaw, float pitch, float dirYaw, const float* orig, float* out) {
    uintptr_t st = Rd<uintptr_t>(s.model + 0xf8);
    float* loc = P<float>(Rd<uintptr_t>(st + 0x18) + 0x60 * i + 0x20);
    const float* pw = P<const float>(Rd<uintptr_t>(st + 0x20) + 0x40 * parent);
    float P[9];  // parent rotation columns, normalised
    for (int c = 0; c < 3; c++) {
        float l = sqrtf(pw[4 * c] * pw[4 * c] + pw[4 * c + 1] * pw[4 * c + 1] + pw[4 * c + 2] * pw[4 * c + 2]);
        float inv = l > 1e-9f ? 1.0f / l : 0.0f;
        for (int k = 0; k < 3; k++) P[3 * c + k] = pw[4 * c + k] * inv;
    }
    // world axes in parent space: P^T a
    float up[3] = {0, 1, 0}, side[3] = {cosf(dirYaw), 0, -sinf(dirYaw)}, a1[3], a2[3];
    for (int c = 0; c < 3; c++) {
        a1[c] = P[3 * c] * up[0] + P[3 * c + 1] * up[1] + P[3 * c + 2] * up[2];
        a2[c] = P[3 * c] * side[0] + P[3 * c + 1] * side[1] + P[3 * c + 2] * side[2];
    }
    float R1[9], R2[9], R[9];
    AxisRot(a1, yaw, R1);
    AxisRot(a2, -pitch, R2);
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++)
        R[3 * c + k] = R2[k] * R1[3 * c] + R2[3 + k] * R1[3 * c + 1] + R2[6 + k] * R1[3 * c + 2];  // R2 * R1
    for (int k = 0; k < 16; k++) out[k] = orig[k];
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++)
        out[4 * c + k] = R[k] * orig[4 * c] + R[3 + k] * orig[4 * c + 1] + R[6 + k] * orig[4 * c + 2];
    for (int k = 0; k < 16; k++) loc[k] = out[k];
}

void HeadFull(float yaw, float pitch, bool base = true);   // 1.10.89, below

// neck + head turn toward the view, before the skeleton calc. If the animation didn't rewrite the locals since our
// last turn (they still hold what we wrote), start from the saved originals so the turn doesn't add up.
void HeadTurn(uintptr_t actor) {
    if (s.neck < 0 || s.head < 0) return;
    uintptr_t st = Rd<uintptr_t>(s.model + 0xf8);
    uintptr_t lb = Rd<uintptr_t>(st + 0x18);
    float* nl = P<float>(lb + 0x60 * s.neck + 0x20);
    float* hl = P<float>(lb + 0x60 * s.head + 0x20);
    float* sl = s.spine >= 0 ? P<float>(lb + 0x60 * s.spine + 0x20) : nullptr;
    bool want = Runs() && s.lookOk && FeatOn(FT_HEAD) && s.stale <= STALE_LIMIT;  // menu v2 step 7: Head follows look
    if (s.turned) {
        if (!__builtin_memcmp(nl, s.neckSet, 64)) __builtin_memcpy(nl, s.neckOrig, 64);
        if (!__builtin_memcmp(hl, s.headSet, 64)) __builtin_memcpy(hl, s.headOrig, 64);
        if (sl && !__builtin_memcmp(sl, s.spSet, 64)) __builtin_memcpy(sl, s.spOrig, 64);
        s.turned = false;
    }
    s.hStat = want ? 1 : 0;
    if (!want) { s.hy = s.hp = 0; s.hyFaceOk = false; s.hcIn = s.hcEx = false; return; }
    float face = s.drawOk ? s.drawYaw : atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));  // as drawn
    float ym = g_tune.headYaw * PI / 180;
    // 1.10.25 (user): aiming (aimW) the game bends spine, neck and head to its aim itself: our turn fades out (it bent
    // Spine_2, which carries the arms, a second time)
    float na = 1 - fminf(fmaxf(s.aimW, 0.f), 1.f);
    // 1.11.7: a roll / flip whose head follow ended early (hfCut) keeps the animation's own head to its end too (the
    // view turn twisted his neck through the rest of the roll)
    // 1.12.106 (user): an action whose His head is As animated (Camera Normal: s.special false) too
    // 1.12.152 (user: his head still followed the camera with As animated; "the game moves it" means the game owns his
    // head): His head = Game moves it wins in every Camera choice, Steady + some head motion too (that held our last
    // turn instead of giving the head back)
    bool own = s.asRule >= 0 && s.asProf.head == HT_ANIM;
    bool anim = s.special || ((s.rolling || s.flip) && s.hfCut) || own;
    bool add = s.special && s.sp.mode == M_ADD && !own;  // 1.10.48 add: our turn held as it was (his head's turn is measured on top)
    {   // 1.12.152 log: who moves his head, on every change (the action group / state it came from)
        static int ownLast = -1, ruleLast = -2;
        int now = anim ? 1 : 0;
        if (g_tune.log != 0 && (now != ownLast || s.asRule != ruleLast))
            FP_LOG("[oot_first_person] head: %s (%s)", own ? "game moves it" : anim ? "as animated (camera mode / roll)" : "follows your look",
                   s.asRule >= 0 ? HF_NAMES[s.asRule].n : "no action");
        ownLast = now; ruleLast = s.asRule;
    }
    // 1.12.87 (user): third person (the mod's camera behind him or the game's), the camera past the neck's reach
    // (Past the neck, headPast): the look's yaw d from his face. Stays turned: clamped as in first person. Forward /
    // At the camera: up to lo = min(neck, 80) the look; from there over the band to hi = 180 - lo linear to forward
    // (Forward: reached at 90, then held) or through forward to the camera's own direction from him (d + 180, pitch
    // negated: the camera above him = he looks up), which is inside the neck's reach from hi on. Continuous: no flip
    // 1.12.107 (user: a fast turn while walking, the head went back to forward while the body caught up): past the neck
    // is measured from where the drawn body is heading (RootTurn's target, base), not from where it is drawn now (Body
    // follow time lets it lag behind the view); the head's direction found there is then taken from the drawn body.
    // Standing (the body stays): base = the drawn yaw, as before
    float lookY = Wrap(s.look - face), lookP = s.pitch;
    int past = static_cast<int>(g_tune.headPast + 0.5f);
    // 1.12.113 (user: with the camera's side offset he looked past it): "at the camera" aims at the camera's real place
    // (its side / height offset and lag included), not straight behind the look: cy / cp = that place's yaw / pitch from
    // his eye minus the straight-behind point's, eased in over the band
    float cy = 0, cp = 0;
    if (past == 2 && s.tpOn) {
        float hr = sqrtf(s.tpOff[0] * s.tpOff[0] + s.tpOff[2] * s.tpOff[2]), hb = sqrtf(s.tpBack[0] * s.tpBack[0] + s.tpBack[2] * s.tpBack[2]);
        if (hr > 0.05f && hb > 0.05f) {
            cy = Wrap(atan2f(s.tpOff[0], s.tpOff[2]) - atan2f(s.tpBack[0], s.tpBack[2]));
            cp = atan2f(s.tpOff[1], hr) - atan2f(s.tpBack[1], hb);
        }
    }
    if (FeatView() == FV_TP && past > 0) {
        float base = s.tgtOk ? s.tgtYaw : face, d = Wrap(s.look - base);
        float a = fabsf(d), sg = d < 0 ? -1.f : 1.f, lo = fminf(ym, 80 * PI / 180), hi = PI - lo;
        if (a > lo) {
            float t = fminf((a - lo) / (hi - lo), 1.f);
            if (past == 1) { t = fminf(t * 2, 1.f); d = sg * lo * (1 - t); lookP *= 1 - t; }
            else if (t < 1) { d = sg * lo * (1 - 2 * t) + cy * t; lookP = lookP * (1 - 2 * t) + cp * t; }
            else { d = Wrap(d + PI + cy); lookP = -lookP + cp; }
            lookY = Wrap(base + d - face);
        }
        static u32 pastN = 0;
        if (g_tune.log != 0 && a > lo && ++pastN % 30 == 0)
            FP_LOG("[oot_first_person] head past the neck (%s): look %.0f -> head %.0f pitch %.0f -> %.0f, camera offset %+.0f / %+.0f deg", past == 1 ? "forward" : "at the camera",
                   sg * a * 180 / PI, lookY * 180 / PI, s.pitch * 180 / PI, lookP * 180 / PI, cy * 180 / PI, cp * 180 / PI);
    }
    float ty = add ? s.hy : anim ? 0 : fminf(fmaxf(lookY, -ym), ym) * na;  // special: the animation's own head
    float tp = add ? s.hp : anim ? 0 : fminf(fmaxf(lookP, -g_tune.headDown * PI / 180), g_tune.headUp * PI / 180) * na;
    // 1.10.82 (A23 run 6: slow walk-back start, the head overshot the view by 23 deg): s.hy is relative to the drawn
    // yaw; when that turns, take its step off s.hy at once so the head stays put in the world, then smooth to the view
    if (s.hyFaceOk && !add && !anim) s.hy = Wrap(s.hy - Wrap(face - s.hyFace));
    s.hyFace = face; s.hyFaceOk = true;
    // 1.12.106 (user: neck breaks on fast camera turns): the eased step at most headRate deg/s
    static u64 hrT = 0;
    u64 hrNow = Ticks();
    float hrDt = hrT ? fminf(static_cast<float>(hrNow - hrT) / static_cast<float>(TickFreq()), 0.1f) : 0.f;
    hrT = hrNow;
    float hy0v = s.hy, hp0v = s.hp;   // 1.12.140: before this update's eased step (the head clock's entry starts there)
    float dy = (ty - s.hy) * g_tune.headSmooth, dp = (tp - s.hp) * g_tune.headSmooth;
    if (g_tune.headRate > 0 && hrDt > 0) {
        float mx = g_tune.headRate * PI / 180 * hrDt;
        dy = fminf(fmaxf(dy, -mx), mx); dp = fminf(fmaxf(dp, -mx), mx);
    }
    s.hy += dy;
    s.hp += dp;
    // 1.12.140 (user: his head and the view on two curves in an action's glide): with the animation's own head (anim, not
    // add) his turn goes 1 -> 0 over the action's Glide in on its glide curve (as the view glides in), and back to the
    // targets over its Glide back (the exit window); same clock as the view. Replaces the eased step there
    if (g_tune.headClock == 0 || add) { s.hcIn = s.hcEx = false; }
    else if (anim) {
        s.hcEx = false;
        if (s.asRule >= 0) { s.hcOut = s.asProf.out; s.hcOutS = s.asProf.gS; s.hcOutE = s.asProf.gE; }
        else { s.hcOut = 0.15f; s.hcOutS = s.hcOutE = -1; }
        if (!s.hcIn) {
            s.hcIn = true; s.hcHy0 = hy0v; s.hcHp0 = hp0v; s.hcInTick = hrNow;
            if (s.asRule >= 0) { s.hcInT = s.asProf.in; s.hcInS = s.asProf.gS; s.hcInE = s.asProf.gE; }
            else { s.hcInT = 0.15f; s.hcInS = s.hcInE = -1; }
            if (g_tune.log != 0)
                FP_LOG("[oot_first_person] head clock in: %.0f / %.0f deg over %.2f s as %s", s.hcHy0 * 180 / PI, s.hcHp0 * 180 / PI, s.hcInT, s.asRule >= 0 ? HF_NAMES[s.asRule].n : "-");
        }
        float t = static_cast<float>(hrNow - s.hcInTick) / static_cast<float>(TickFreq());
        float p = t >= s.hcInT ? 1.f : GlideP(t / fmaxf(s.hcInT, 0.01f), s.hcInS, s.hcInE);
        s.hy = s.hcHy0 * (1 - p); s.hp = s.hcHp0 * (1 - p);
    } else {
        if (s.hcIn) {   // the action ended: the exit window (from where his head is now; 0 once the entry was done)
            s.hcIn = false; s.hcEx = true; s.hcExHy0 = s.hy; s.hcExHp0 = s.hp; s.hcExTick = hrNow;
            if (g_tune.log != 0)
                FP_LOG("[oot_first_person] head clock out: %.0f / %.0f deg over %.2f s as %s", ty * 180 / PI, tp * 180 / PI, s.hcOut, s.asRule >= 0 ? HF_NAMES[s.asRule].n : "-");
        }
        if (s.hcEx) {
            float t = static_cast<float>(hrNow - s.hcExTick) / static_cast<float>(TickFreq());
            if (t >= s.hcOut) s.hcEx = false;   // the eased step above went on from the target
            else {
                float p = GlideP(t / fmaxf(s.hcOut, 0.01f), s.hcOutS, s.hcOutE);
                s.hy = s.hcExHy0 * (1 - p) + ty * p; s.hp = s.hcExHp0 * (1 - p) + tp * p;
            }
        }
    }
    // 1.12.174 (user: third person, a sharp turn of his body, his head dragged far behind): the facing step above keeps
    // the head put in the world, and only the eased, rate-limited step (headRate) brought it back, so a 180 deg body
    // turn left it up to ~180 deg off his drawn forward for a while. Now never past the neck's range from the drawn
    // body on any update: held at the range's edge, then eased back as before. Not in add (the animation's own turn)
    if (!add) {
        float hy0 = s.hy, pd = g_tune.headDown * PI / 180, pu = g_tune.headUp * PI / 180;
        s.hy = fminf(fmaxf(s.hy, -ym), ym);
        s.hp = fminf(fmaxf(s.hp, -pd), pu);
        static u32 ncN = 0;
        if (g_tune.log != 0 && fabsf(hy0 - s.hy) > 0.5f * PI / 180 && ncN++ % 5 == 0)
            FP_LOG("[oot_first_person] head neck range: head %.0f -> %.0f deg from the drawn body (limit %.0f)",
                   hy0 * 180 / PI, s.hy * 180 / PI, g_tune.headYaw);
    }
    // 1.12.105 log (user: his neck breaks in rolls / charge attacks set to Camera Normal, and on fast camera turns): every
    // 5th update while an action runs whose camera is Normal (his head still turned to the view) or the head turn's
    // target is 20+ deg from the head
    if (g_tune.log != 0) {
        static u32 hN = 0;
        bool act = s.asRule >= 0 && (!anim || own) && !add, far = fabsf(ty - s.hy) > 20 * PI / 180;
        if ((act || far) && ++hN % 5 == 0)
            FP_LOG("[oot_first_person] head turn %s mode %d %s roll %d flip %d: look %.0f -> target %.0f, head %.0f pitch %.0f (limit %.0f)%s",
                   s.asRule >= 0 ? HF_NAMES[s.asRule].n : "-", s.asRule >= 0 ? s.asProf.mode : -1, own ? "as animated" : "to view", s.rolling, s.flip, lookY * 180 / PI,
                   ty * 180 / PI, s.hy * 180 / PI, s.hp * 180 / PI, g_tune.headYaw, far ? " far" : "");
    }
    if (s.spine < 0 || s.spine1 < 0) return;
    s.hStat |= (anim ? 16 : 0) | (add ? 32 : 0);
    __builtin_memcpy(s.neckOrig, nl, 64);
    __builtin_memcpy(s.headOrig, hl, 64);
    __builtin_memcpy(s.spOrig, sl, 64);
    float hy = s.hy;
    // 1.12.12 (user, Temple of Time sword pull): in cutscene states no Spine_2 pitch (it carries the arms: the view's
    // pitch moved his hands off what the cutscene has him hold); neck and head take the whole pitch there.
    // 1.12.13: per entry (Lean with view; cutscenes 0 by default, was 1.12.12's fixed rule)
    float lean = s.asRule >= 0 ? fminf(fmaxf(s.asProf.lean, 0.f), 1.f) : 1.f;
    float k = g_tune.neckShare, sp = g_tune.spineShare * lean, dir = face + hy, rest = s.hp * (1 - sp);
    TurnBone(s.spine, s.spine1, 0, s.hp * sp, dir, s.spOrig, s.spSet);
    TurnBone(s.neck, s.spine, hy * k, rest * k, dir, s.neckOrig, s.neckSet);
    TurnBone(s.head, s.neck, hy * (1 - k), rest * (1 - k), dir, s.headOrig, s.headSet);
    // the turn hold / head calm: not while special / add (the animation's own head) or aiming (the game bends to its aim)
    // 1.12.127 (user: walking backwards with Stand, walk, run on Steady + some head motion, his body flipped a bit): head
    // motion added in basic movement (AddWalk) keeps the turn hold's window (backwards start, facing step, stop: waist,
    // spine, arms, legs, head held as without it); only the all-the-time head calm (hfBase) stays off there, so outside
    // the window his head is the animation's (the head motion the camera copies)
    bool addWalk = add && AddWalk();
    bool fullOk = ((!anim && !add) || addWalk) && s.aimW <= 0;
    if (fullOk && (g_tune.headFull > 0 || g_tune.chainFull > 0 || g_tune.waistFull > 0 || g_tune.armFull > 0 || g_tune.legFull > 0 || g_tune.hfBase > 0)) HeadFull(Wrap(face + s.hy), s.hp, !addWalk);  // 1.10.89, 1.10.91 chain
    else s.headCOk = false;
    *P<u16>(s.model + 0x12) |= 0x100;  // dirty, like the game's local setters
    s.turned = true;
}

// ---- 1.10.77 (phase 10): aiming item pose and the shield (docs/findings/item-bones.md) ----
// column-major 3x3: out = a * b
void Mul3(const float a[9], const float b[9], float out[9]) {
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++)
        out[3 * c + k] = a[k] * b[3 * c] + a[3 + k] * b[3 * c + 1] + a[6 + k] * b[3 * c + 2];
}
// ---- 1.10.83 (phase 11): the head's yaw before the skeleton calc ----
const float* LocalM(int i) { return P<const float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x18) + 0x60 * i + 0x20); }
const float* WorldM(int i) { return P<const float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x20) + 0x40 * i); }
// the rotation of a 4x4 (column-major) as 3x3, columns normalised (scale off)
bool Rot3(const float* m, float r[9]) {
    for (int c = 0; c < 3; c++) {
        float l = sqrtf(m[4 * c] * m[4 * c] + m[4 * c + 1] * m[4 * c + 1] + m[4 * c + 2] * m[4 * c + 2]);
        if (!(l > 1e-6f)) return false;
        for (int k = 0; k < 3; k++) r[3 * c + k] = m[4 * c + k] / l;
    }
    return true;
}
// the parent of bone b: the bone whose world matrix times b's local gives b's world matrix (rotation within 0.02,
// translation the closest, within 2% of the local offset); -1 none, -2 unreadable
int FindParent(int b) {
    int n = BoneCount(s.model);
    const float* lb = LocalM(b); const float* wb = WorldM(b);
    float rl[9], rb[9];
    if (!Rot3(lb, rl) || !Rot3(wb, rb)) return -2;
    float tl = sqrtf(lb[12] * lb[12] + lb[13] * lb[13] + lb[14] * lb[14]);
    int best = -1; float bestT = 1e30f;
    for (int p = 0; p < n; p++) {
        if (p == b) continue;
        const float* wp = WorldM(p);
        float rp[9], pr[9];
        if (!Rot3(wp, rp)) continue;
        Mul3(rp, rl, pr);
        float e = 0;
        for (int i = 0; i < 9; i++) e = fmaxf(e, fabsf(pr[i] - rb[i]));
        if (e > 0.02f) continue;
        float sc = sqrtf(wp[0] * wp[0] + wp[1] * wp[1] + wp[2] * wp[2]), dt = 0;
        for (int j = 0; j < 3; j++) {
            float t = wp[j] * lb[12] + wp[4 + j] * lb[13] + wp[8 + j] * lb[14] + wp[12 + j] - wb[12 + j];
            dt += t * t;
        }
        dt = sqrtf(dt);
        if (dt <= 0.02f * tl * sc + 1e-4f && dt < bestT) { bestT = dt; best = p; }
    }
    return best;
}
// after a skeleton calc: Head's parents up to Skl_Root (1.10.92: and Waist's parent, which must be Skl_Root or a
// chain bone so ChainRot predicts it)
void FindChain() {
    s.chainN = 0;
    int b = s.head, up[12], k = 0;
    while (b != s.root) {
        if (k == 12 || b < 0) { FP_LOG("[oot_first_person] head chain: no Skl_Root within 12 bones"); return; }
        int best = FindParent(b);
        if (best == -2) return;
        if (best < 0) { FP_LOG("[oot_first_person] head chain: no parent found for bone %d", b); return; }
        up[k++] = b; b = best;
    }
    for (int i = 0; i < k; i++) s.chain[i] = up[k - 1 - i];
    s.chainN = k;
    char txt[96]; int o = 0;
    for (int i = 0; i < k && o < 80; i++) o += snprintf(txt + o, sizeof txt - o, " %d", s.chain[i]);
    FP_LOG("[oot_first_person] head chain from Skl_Root %d:%s", s.root, txt);
    s.waistN = -1;
    if (s.waist >= 0) {
        int wp = FindParent(s.waist);
        if (wp == s.root) s.waistN = 0;
        for (int i = 0; i < k; i++) if (wp == s.chain[i]) s.waistN = i + 1;
        FP_LOG("[oot_first_person] waist %d parent %d: %s", s.waist, wp, s.waistN >= 0 ? "held in the turn window" : "not on the chain, not held");
    }
    // 1.10.93: the limbs; each bone's parent must be the one above it, the top bone's Skl_Root, a chain bone or Waist
    static const char* const LIMB[4][4] = {{"Clavicle_L", "Arm_1_L", "Arm_2_L", "Wrist_L"}, {"Clavicle_R", "Arm_1_R", "Arm_2_R", "Wrist_R"},
                                           {"Leg_1_L", "Leg_2_L", "Ankle_L", "Toe_L"}, {"Leg_1_R", "Leg_2_R", "Ankle_R", "Toe_R"}};
    for (int L = 0; L < 4; L++) {
        int n = 0, top = -1;
        for (int j = 0; j < 4; j++) s.limb[L][j] = -1;
        for (int j = 0; j < 4 && LIMB[L][j]; j++) {
            int b = FindBone(s.model, LIMB[L][j]);
            if (b < 0) break;
            int pb = FindParent(b);
            if (j == 0) {
                bool ok = pb == s.root || (pb == s.waist && s.waistN >= 0);
                for (int i = 0; i < k; i++) ok = ok || pb == s.chain[i];
                if (!ok) break;
                top = pb;
            } else if (pb != s.limb[L][j - 1]) break;
            s.limb[L][n++] = b;
        }
        s.limbP[L] = n ? top : -1;
        FP_LOG("[oot_first_person] limb %d: %d bones from parent %d: %d %d %d %d", L, n, top, s.limb[L][0], s.limb[L][1], s.limb[L][2], s.limb[L][3]);
    }
}
// 1.10.89: world rotation of chain bone n-1 (n = 0: Skl_Root) predicted from this update's locals
bool ChainRot(int n, float r[9]) {
    if (s.chainN <= 0 || !s.mdlOk || s.root < 0) return false;
    float f = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348));
    float mdl = Wrap(s.mdlYaw + Wrap(f - s.mdlFace) + g_tune.holdLead * s.faceStep), c = cosf(mdl), sn = sinf(mdl);
    float m[9] = {c, 0, -sn, 0, 1, 0, sn, 0, c}, l[9], t[9];
    if (!Rot3(LocalM(s.root), l)) return false;
    Mul3(m, l, t); __builtin_memcpy(m, t, sizeof m);
    for (int i = 0; i < n && i < s.chainN; i++) {
        if (!Rot3(LocalM(s.chain[i]), l)) return false;
        Mul3(m, l, t); __builtin_memcpy(m, t, sizeof m);
    }
    __builtin_memcpy(r, m, sizeof m);
    return true;
}
// 1.10.93: a near-rotation (columns) back to orthonormal (Gram-Schmidt)
void Ortho3(float m[9]) {
    float* x = m; float* y = m + 3; float* z = m + 6;
    float l = sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]); if (l < 1e-6f) return;
    for (int k = 0; k < 3; k++) x[k] /= l;
    float d = x[0] * y[0] + x[1] * y[1] + x[2] * y[2];
    for (int k = 0; k < 3; k++) y[k] -= d * x[k];
    l = sqrtf(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]); if (l < 1e-6f) return;
    for (int k = 0; k < 3; k++) y[k] /= l;
    z[0] = x[1] * y[2] - x[2] * y[1]; z[1] = x[2] * y[0] - x[0] * y[2]; z[2] = x[0] * y[1] - x[1] * y[0];
}
void Transpose3(const float a[9], float o[9]) { for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) o[3 * c + k] = a[3 * k + c]; }
// 1.10.89 headFull: the view frame (yaw, then pitch about the side axis as TurnBone pitches); calm: the head's rotation
// in it is kept; else the head (last chain bone) is turned onto frame * calm rotation by share headFull
void HeadFull(float yaw, float pitch, bool base) {   // base false (1.12.127): no hfBase head / neck calm outside the window
    if (s.chainN < 2 || s.chain[s.chainN - 1] != s.head) return;
    // 1.10.90: the turn window (a back start or a facing step), then a fade; outside it the rotations are taken as is
    if ((s.back && !s.hfBack) || fabsf(s.faceStep) > g_tune.hfStep * PI / 180 || (g_tune.hfStop != 0 && s.hfMoving && !s.moving))
        s.hfLeft = static_cast<int>(g_tune.hfWin + g_tune.hfFade);
    s.hfBack = s.back; s.hfMoving = s.moving;
    float w = s.hfLeft <= 0 ? 0.f : fminf(1.f, s.hfLeft / fmaxf(g_tune.hfFade, 1.f));
    if (s.hfLeft > 0) s.hfLeft--;
    bool take = !s.headCOk, inWin = w > 0 && !take;   // take: first calm rotations; outside the window: taken as is
    // frames: view (yaw + our pitch about the side axis, as TurnBone pitches) for neck / head, drawn yaw for the rest
    float up[3] = {0, 1, 0}, side[3] = {cosf(yaw), 0, -sinf(yaw)}, r1[9], r2[9], fv[9], fb[9];
    AxisRot(up, yaw, r1); AxisRot(side, -pitch, r2); Mul3(r2, r1, fv);
    AxisRot(up, s.drawOk ? s.drawYaw : yaw, fb);
    uintptr_t lb = Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x18);
    bool applied = false;
    // bone b under world rotation pn: calm rotation C in frame fr; mode 0 = C taken as is, 1 = C eased toward the
    // pose by hfCalm (1.10.93 hfBase), 2 = C kept; then turned toward fr * C by share. off: angle from calm before.
    // out: b's world rotation afterwards. false = unreadable (stop)
    auto hold = [&](int b, const float* pn, float* C, const float* fr, int mode, float share, float* off, float* out) -> bool {
        float l[9], h[9], frT[9], cur[9];
        if (!Rot3(LocalM(b), l)) return false;
        Mul3(pn, l, h);
        if (out) __builtin_memcpy(out, h, sizeof h);
        Transpose3(fr, frT); Mul3(frT, h, cur);
        if (mode == 0) { __builtin_memcpy(C, cur, sizeof cur); return true; }
        if (mode == 1) {
            float a = fminf(fmaxf(g_tune.hfCalm, 0.f), 1.f);
            for (int k = 0; k < 9; k++) C[k] += (cur[k] - C[k]) * a;
            Ortho3(C);
        }
        float tgt[9], hT[9], e[9];
        Mul3(fr, C, tgt); Transpose3(h, hT); Mul3(tgt, hT, e);   // e * h = tgt (world)
        float ang = acosf(fminf(fmaxf((e[0] + e[4] + e[8] - 1) * 0.5f, -1.f), 1.f));
        if (off) *off = ang;
        float ax[3] = {e[5] - e[7], e[6] - e[2], e[1] - e[3]}, al = sqrtf(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
        if (share <= 0 || ang < 1e-4f || al < 1e-6f) return true;
        float pnT[9], axl[3], m[9];
        Transpose3(pn, pnT);
        for (int k = 0; k < 3; k++) axl[k] = (pnT[k] * ax[0] + pnT[3 + k] * ax[1] + pnT[6 + k] * ax[2]) / al;   // parent space
        AxisRot(axl, ang * fminf(share, 1.f), m);
        float* loc = P<float>(lb + 0x60 * b + 0x20), o[12];
        for (int k = 0; k < 12; k++) o[k] = loc[k];
        for (int cc = 0; cc < 3; cc++) for (int k = 0; k < 3; k++)
            loc[4 * cc + k] = m[k] * o[4 * cc] + m[3 + k] * o[4 * cc + 1] + m[6 + k] * o[4 * cc + 2];
        // HeadTurn's restore checks compare against these
        if (b == s.head) for (int k = 0; k < 16; k++) s.headSet[k] = loc[k];
        else if (b == s.neck) for (int k = 0; k < 16; k++) s.neckSet[k] = loc[k];
        else if (b == s.spine) for (int k = 0; k < 16; k++) s.spSet[k] = loc[k];
        if (out) { Mul3(m, l, h); Mul3(pn, h, out); }   // m acts in the parent's space: new local rotation = m * l
        applied = true;
        return true;
    };
    int lower = take ? 0 : inWin ? 2 : 0;   // mode for the bones without hfBase
    float pn[9], waistW[9];
    bool waistOk = false;
    // 1.10.92: Waist first (its parent is Skl_Root, or a chain bone whose predicted rotation is read before the chain
    // edits below); its off-calm angle is traced also with waistFull 0
    s.waistOff = 999.f;
    if (s.waist >= 0 && s.waistN >= 0 && s.waistN <= s.chainN) {
        float off = 0;
        if (!ChainRot(s.waistN, pn) || !hold(s.waist, pn, s.waistC, fb, lower, g_tune.waistFull * w, &off, waistW)) return;
        waistOk = true;
        if (inWin) s.waistOff = off;
    }
    for (int i = 0; i < s.chainN && i < 12; i++) {
        int b = s.chain[i];
        bool isHead = b == s.head, upper = isHead || b == s.neck;
        float full = (isHead ? g_tune.headFull : g_tune.chainFull) * w, share = full;
        int mode = lower;
        if (base && upper && !take && g_tune.hfBase > 0) {   // 1.10.93 hfBase: head / neck held on an eased calm all the time
            if (!inWin) mode = 1;
            share = fmaxf(full, g_tune.hfBase);
        }
        if (mode == 2 && share <= 0) continue;
        if (!ChainRot(i, pn) || !hold(b, pn, isHead ? s.headC : s.chainC[i], upper ? fv : fb, mode, share, nullptr, nullptr)) return;
    }
    // 1.10.93: the limbs, top down from their parent's rotation as edited above; the arms not while guarding (the
    // shield shift edits the right clavicle after this)
    for (int L = 0; L < 4; L++) {
        int pb = s.limbP[L];
        if (pb < 0 || s.limb[L][0] < 0) continue;
        bool arm = L < 2;
        float share = (arm ? g_tune.armFull : g_tune.legFull) * w;
        if (arm && (s.guard || s.shW > 0.001f || g_be[0].on || g_be[1].on)) share = 0;   // PoseTurn owns the clavicles then
        if (lower == 2 && share <= 0) continue;
        float r[9];
        if (pb == s.waist) { if (!waistOk) continue; __builtin_memcpy(r, waistW, sizeof r); }
        else {
            int n = -1;
            if (pb == s.root) n = 0;
            for (int i = 0; i < s.chainN; i++) if (pb == s.chain[i]) n = i + 1;
            if (n < 0 || !ChainRot(n, r)) continue;
        }
        for (int j = 0; j < 4 && s.limb[L][j] >= 0; j++) {
            float o[9];
            if (!hold(s.limb[L][j], r, s.limbC[L][j], fb, lower, share, nullptr, o)) return;
            __builtin_memcpy(r, o, sizeof r);
        }
    }
    if (!inWin) { s.headCOk = true; s.hStat |= 64; }   // calm rotations taken (or eased) this update
    if (applied && inWin) s.hStat |= 128;
}

// world rotation as TurnBone builds it: yaw about world up, then pitch (up > 0) about the side axis of face + yaw
void WorldRot(float face, float yaw, float pitch, float r[9]) {
    float up[3] = {0, 1, 0}, side[3] = {cosf(face + yaw), 0, -sinf(face + yaw)}, r1[9], r2[9];
    AxisRot(up, yaw, r1);
    AxisRot(side, -pitch, r2);
    Mul3(r2, r1, r);
}
