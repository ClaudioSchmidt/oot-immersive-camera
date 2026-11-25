// trace.inc (part of main.cpp, included there in this order; split 1.12.109): log=4 trace rows and the probe helpers
// (diagnostics only)
void StickNow();

// log=4: trace around his turns (twitch hunt). Rows from ActorHook (A, after StickNow), CalcHook (C, after RootTurn /
// HeadTurn), PostCalcHook (P, right after the skeleton calc: bone world yaws of this update), ViewHook (V, before the
// walk follow) and E (end of the view: the eye and the view as shown). A dump starts when s.back goes on (trigger b) or
// his real facing jumps more than trJump deg between two P rows (trigger f): the last TR_PRE rows and the next TR_POST
// are logged as "tr" lines. Angles in deg, absolute world yaw (atan2(x, z)); 999 = none / axis near vertical. Each row
// also carries his physics position, speed, the eye and special / exiting; asb and tw are 0 since 1.10.0 (kept for
// tools/trace.py, which reads them).
struct TraceRow { u32 upd, view; char ev; u8 back, moving, spec; float face, f2, draw, d, root[3], sp1, head, look, sa, bw;
                  float pos[3], spd, eye[3], vyaw, vpitch, sp2, tw, pc, mv, ra, mp; u64 asbLo; u8 asbHi;
                  u8 hs; float aw, se, pr, hpi, hro, rp[3], wa;   // 1.10.88: HeadTurn status bits, aimW; se / pr unused since 1.12.107 (kept for tools/trace.py)
                  float rx, ry, my, yv, tv; u32 cs, mc; };   // 1.12.17: right stick, mouse turn (deg), yawVel / turnVel (deg/view), game camera state, mouse camera calls
constexpr int TR_N = 1024, TR_PRE = 120, TR_POST = 600;   // 1.12.17: 300 -> 600 (the step-up turn comes ~1 s after the exit)
struct { TraceRow r[TR_N]; u32 n, shot; s32 left; bool lastBack, lastSpecial, prevOk, named; float rootD, prevFace; char trig; } g_tr;

float AxisYaw(const float a[3]) { return fabsf(a[1]) > 0.8f ? 999.f : atan2f(a[0], a[2]) * 180 / PI; }

void Trace(char ev, const float* eye = nullptr) {
    if (g_tune.log != 4 || !s.link) return;
    // 1.12.11: the actor hook's row runs before UpdateModel (calc hook): after a model swap (age change) s.model is the
    // freed old model and its bone reads crashed (2026-11-18, sword back in the Temple of Time)
    if (s.model && ModelOf(s.link) != s.model) return;
    TraceRow& t = g_tr.r[g_tr.n % TR_N];
    g_tr.n++;
    t.upd = s.moves; t.view = s.views; t.ev = ev; t.back = s.back; t.moving = s.moving;
    t.spec = (s.special ? 1 : 0) | (s.exiting ? 2 : 0) | (s.zl ? 8 : 0);
    t.face = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)) * 180 / PI;
    t.f2 = Rd<float>(s.link + 0x2f6c) * 180 / PI;
    t.draw = s.drawOk ? s.drawYaw * 180 / PI : 999.f;
    t.d = g_tr.rootD * 180 / PI;
    t.look = s.look * 180 / PI; t.sa = s.sa * 180 / PI; t.bw = s.bw;
    for (int k = 0; k < 3; k++) t.pos[k] = Rd<float>(s.link + 0x31c + 4 * k);
    float vx = Rd<float>(s.link + 0x388), vz = Rd<float>(s.link + 0x390);
    t.spd = sqrtf(vx * vx + vz * vz);
    // 1.10.79 (A23): the game's player camera yaw (eye around him, deg; camSync writes it) and where he really moves
    t.pc = s.pcam ? Rd<float>(s.pcam + 0x1a4) : 999.f;
    t.mv = t.spd > 0.05f ? atan2f(vx, vz) * 180 / PI : 999.f;
    // 1.10.80: the clip's root local x yaw (model space) and the model's measured yaw (deg)
    t.ra = s.rootAnim != 999.f ? s.rootAnim * 180 / PI : 999.f;
    t.mp = s.mdlOk ? s.mdlYaw * 180 / PI : 999.f;
    t.hs = s.hStat; t.aw = s.aimW; t.se = 0; t.pr = 999.f;   // 1.10.88 (se / pr: spine hold / head hold, removed 1.12.107; columns kept for tools/trace.py)
    t.wa = s.waistOff != 999.f ? s.waistOff * 180 / PI : 999.f;   // 1.10.92: Waist off its calm pose before the hold (deg)
    t.hpi = t.hro = 999.f; t.rp[0] = t.rp[1] = t.rp[2] = 999.f;   // 1.10.90 rp: Skl_Root world position
    if (s.model && s.root >= 0) BoneWorld(s.root, t.rp);   // 1.10.89: head y axis pitch (up +), x axis tilt toward his right (deg)
    if (s.model && s.head >= 0) {
        float p[3], ax[3], ay[3];
        BoneWorld(s.head, p, ax, ay);
        t.hpi = asinf(fminf(fmaxf(ay[1], -1.f), 1.f)) * 180 / PI;
        float yw = atan2f(ay[0], ay[2]), side = ax[0] * cosf(yw) - ax[2] * sinf(yw);
        t.hro = asinf(fminf(fmaxf(side, -1.f), 1.f)) * 180 / PI;
    }
    for (int k = 0; k < 3; k++) t.eye[k] = eye ? eye[k] : 999.f;
    t.vyaw = eye ? s.shownYaw * 180 / PI : 999.f; t.vpitch = eye ? s.shownPitch * 180 / PI : 999.f;
    t.asbLo = 0; t.asbHi = 0;
    t.root[0] = t.root[1] = t.root[2] = t.sp1 = t.head = 999.f;
    if (s.model && s.root >= 0 && s.spine1 >= 0 && s.head >= 0) {
        float p[3], ax[3], ay[3];
        BoneWorld(s.root, p, ax, ay);
        float az[3] = {ax[1] * ay[2] - ax[2] * ay[1], ax[2] * ay[0] - ax[0] * ay[2], ax[0] * ay[1] - ax[1] * ay[0]};
        t.root[0] = AxisYaw(ax); t.root[1] = AxisYaw(ay); t.root[2] = AxisYaw(az);
        BoneWorld(s.spine1, p, ax, ay); t.sp1 = AxisYaw(ay);
        BoneWorld(s.head, p, ax, ay); t.head = AxisYaw(ay);
    }
    t.rx = s.trRx; t.ry = s.trRy; t.my = s.trMouseY * 180 / PI; t.yv = s.yawVel * 180 / PI; t.tv = s.turnVel * 180 / PI;  // 1.12.17
    t.cs = s.pcam ? Rd<u32>(s.pcam + 0x204) : 999; t.mc = MouseCamCalls();
    t.sp2 = 999.f; t.tw = 0;
    if (s.model && s.spine >= 0) { float p[3], ax[3], ay[3]; BoneWorld(s.spine, p, ax, ay); t.sp2 = AxisYaw(ay); }
    if (g_tr.left <= 0) {
        if (s.back && !g_tr.lastBack) { g_tr.left = TR_POST; g_tr.trig = 'b'; }
        else if (ev == 'E' && s.special != g_tr.lastSpecial) { g_tr.left = TR_POST; g_tr.trig = 'h'; }  // 1.12.16 head follow on / off
        else if (ev == 'P' && g_tr.prevOk && g_tune.trJump > 0 &&
                 fabsf(Wrap((t.face - g_tr.prevFace) * PI / 180)) * 180 / PI > g_tune.trJump) { g_tr.left = TR_POST; g_tr.trig = 'f'; }
    }
    if (ev == 'P') { g_tr.prevFace = t.face; g_tr.prevOk = true; }
    g_tr.lastBack = s.back;
    if (ev == 'E') g_tr.lastSpecial = s.special;
    if (g_tr.left > 0 && --g_tr.left == 0) {
        g_tr.shot++;
        u32 k = TR_PRE + TR_POST, from = g_tr.n > k ? g_tr.n - k : 0;
        FP_LOG("[oot_first_person] tr dump %u rows %u trig %c", g_tr.shot, g_tr.n - from, g_tr.trig);
        for (u32 i = from; i < g_tr.n; i++) {
            const TraceRow& r = g_tr.r[i % TR_N];
            FP_LOG("[oot_first_person] tr %u %c u%u v%u b%d m%d face %.1f f2 %.1f draw %.1f d %.1f root %.0f %.0f %.0f sp1 %.1f head %.1f look %.1f sa %.0f bw %.2f"
                        " pos %.3f %.3f %.3f spd %.2f eye %.3f %.3f %.3f vy %.1f vp %.1f sp %d asb %lx %x sp2 %.1f tw %.1f pc %.1f mv %.1f ra %.1f mp %.1f hs %d aw %.2f se %.1f pr %.1f hpi %.1f hro %.1f rp %.3f %.3f %.3f wa %.1f"
                        " rx %.2f ry %.2f my %.2f yv %.2f tv %.2f cs %u mc %u",
                        g_tr.shot, r.ev, r.upd, r.view, r.back, r.moving, r.face, r.f2, r.draw, r.d, r.root[0], r.root[1], r.root[2],
                        r.sp1, r.head, r.look, r.sa, r.bw, r.pos[0], r.pos[1], r.pos[2], r.spd, r.eye[0], r.eye[1], r.eye[2],
                        r.vyaw, r.vpitch, r.spec, r.asbLo, r.asbHi, r.sp2, r.tw, r.pc, r.mv, r.ra, r.mp, r.hs, r.aw, r.se, r.pr, r.hpi, r.hro, r.rp[0], r.rp[1], r.rp[2], r.wa,
                        r.rx, r.ry, r.my, r.yv, r.tv, r.cs, r.mc);
        }
    }
}

// his facing at once (rotation request; the game takes it while he stands). Player +0x2f6c follows his yaw (rad, found
// live 2026-11-14); writing it while walking made it worse, so it isn't touched.
void QRot(const float q[4], const float v[3], float o[3]);  // below
void SetFacing(uintptr_t actor, float yaw) {
    float c = cosf(yaw), sn = sinf(yaw);
    float m[9] = {c, 0, sn, 0, 1, 0, -sn, 0, c};
    CallGuest(Main() + OFF_ROTATE, actor, ToGuest(m, sizeof m), true);
}

// his body animation state (AS slot 0, oot-ragdoll FINDINGS): slots = [[[[actor+0x270]+0x40]+0x18]+0x18], count
// +0x18, array +0x20 (stride 0x48), [elem]+0x10 = the current AS name (e.g. DamageL, SlippingDown). nullptr: none
const char* BodyState(uintptr_t actor) {
    uintptr_t p = Rd<uintptr_t>(actor + 0x270);
    p = p ? Rd<uintptr_t>(p + 0x40) : 0;
    p = p ? Rd<uintptr_t>(p + 0x18) : 0;
    p = p ? Rd<uintptr_t>(p + 0x18) : 0;
    if (!p || Rd<s32>(p + 0x18) <= 0) return nullptr;
    uintptr_t arr = Rd<uintptr_t>(p + 0x20), e = arr ? Rd<uintptr_t>(arr) : 0;
    return e ? P<const char>(Rd<uintptr_t>(e + 0x10)) : nullptr;
}

// 1.10.40 probe (log=2): every AS slot's name, logged when the line changes
// plausible pointer for the probe: 8-aligned and within 16 GB of Link's actor (HSML's GuestHeapPtr range is the
// Switch's heap; in Hookshot / Triforce the game's objects lie elsewhere: the 1.10.40 probe logged nothing)
uintptr_t g_probeNear, g_probeStr;  // Link's actor; the body AS name (strings lie in another region, 1.10.42 found none)
bool ProbePtr(uintptr_t q) {
    if (!q || (q & 7)) return false;
    uintptr_t d = q > g_probeNear ? q - g_probeNear : g_probeNear - q;
    return d < 0x400000000ull;
}
bool ProbeStr(uintptr_t q, char* out, int n) {  // q points to >= 3 printable chars: copied (cut at n - 1)
    if (!q) return false;
    uintptr_t d1 = q > g_probeNear ? q - g_probeNear : g_probeNear - q, d2 = q > g_probeStr ? q - g_probeStr : g_probeStr - q;
    if (d1 >= 0x400000000ull && (!g_probeStr || d2 >= 0x400000000ull)) return false;
    int i = 0;
    for (; i < n - 1; i++) {
        char c = Rd<char>(q + i);
        if (!c) break;
        if (c < 32 || c > 126) return false;
        out[i] = c;
    }
    out[i] = 0;
    return i >= 3;
}
void ProbeAdd(char* line, int& len, int cap, const char* s) {
    while (*s && len < cap - 1) line[len++] = *s++;
    line[len] = 0;
}
void ProbeAs(uintptr_t actor) {
    static char last[4000];
    char line[4000];
    int len = 0;
    line[0] = 0;
    g_probeNear = actor;
    uintptr_t p0 = Rd<uintptr_t>(actor + 0x270), p1 = ProbePtr(p0) ? Rd<uintptr_t>(p0 + 0x40) : 0;
    uintptr_t p2 = ProbePtr(p1) ? Rd<uintptr_t>(p1 + 0x18) : 0, p = ProbePtr(p2) ? Rd<uintptr_t>(p2 + 0x18) : 0;
    s32 n = ProbePtr(p) ? Rd<s32>(p + 0x18) : -1;
    uintptr_t arr = ProbePtr(p) ? Rd<uintptr_t>(p + 0x20) : 0;
    static bool said = false;
    if (!said) { said = true; FP_LOG("[oot_first_person] asp chain actor %lx %lx %lx %lx %lx n %d arr %lx", actor, p0, p1, p2, p, n, arr); }
    if (n <= 0 || n > 16 || !ProbePtr(arr)) return;  // 9 slots in Triforce (1.10.41)
    uintptr_t e0 = Rd<uintptr_t>(arr);
    g_probeStr = e0 ? Rd<uintptr_t>(e0 + 0x10) : 0;  // what BodyState reads every update
    static bool said2 = false;
    if (!said2 && g_probeStr) { said2 = true; FP_LOG("[oot_first_person] asp name at %lx", g_probeStr); }
    // 1.10.44: only each slot's AS name ([elem]+0x10, as BodyState); the two-level scan of 1.10.43 crashed the game
    // (unmapped memory) ~3 s into idle. Found: slot 0 body, 4 face, 8 mask; the idle clips (Wait_Service_*) aren't here
    for (int k = 0; k < n; k++) {
        uintptr_t e = Rd<uintptr_t>(arr + 0x48 * k);
        char str[40], m[56];
        if (!ProbePtr(e) || !ProbeStr(Rd<uintptr_t>(e + 0x10), str, sizeof str)) continue;
        snprintf(m, sizeof m, " %d=%s", k, str);
        ProbeAdd(line, len, sizeof line, m);
    }
    if (__builtin_strcmp(line, last)) {
        __builtin_memcpy(last, line, sizeof last);
        FP_LOG("[oot_first_person] asp %u%s", s.moves, line);
    }
}
