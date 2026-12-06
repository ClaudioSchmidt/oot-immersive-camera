// input.inc (part of main.cpp, included there in this order; split 1.12.109): field of view / near plane, the pads,
// the left stick's state, walk and backwards speed
// projection: camera mgr +0x134 near, +0x13c fovy (rad), read later in the same function (main+0x4c52d4..). We write
// ours there while first person is on; a value that isn't ours is the game's and is kept to put back when off.
struct { bool saved; float gNear, gFov, setNear, setFov; } g_proj;
void Projection(uintptr_t mgr, bool on) {
    if (!mgr) return;
    float* nearp = P<float>(mgr + 0x134);
    float* fovp = P<float>(mgr + 0x13c);
    if (!on) {
        if (g_proj.saved) {
            if (*nearp == g_proj.setNear) *nearp = g_proj.gNear;
            if (*fovp == g_proj.setFov) *fovp = g_proj.gFov;
            g_proj.saved = false;
        }
        return;
    }
    if (!g_proj.saved || *nearp != g_proj.setNear) g_proj.gNear = *nearp;
    if (!g_proj.saved || *fovp != g_proj.setFov) g_proj.gFov = *fovp;
    g_proj.saved = true;
    float lv = g_tune.nearClip > 0 ? g_tune.nearClip : g_proj.gNear, fy = s.fy;  // view forward y, last view
    g_proj.setNear = fy > 0 ? lv + (fmaxf(g_tune.nearUp, 0.001f) - lv) * fy : lv + (fmaxf(g_tune.nearDown, 0.001f) - lv) * -fy;
    g_proj.setFov = g_tune.fov > 0 ? fminf(g_tune.fov, 150.f) * PI / 180 : g_proj.gFov;
    // menu v2 step 6: View Third person's own field of view, by the glide's weight
    if (s.tpW > 0) g_proj.setFov += (fminf(fmaxf(g_tune.tpFov, 1.f), 150.f) * PI / 180 - g_proj.setFov) * fminf(s.tpW, 1.f);
    float w = fminf(fmaxf(s.camW, 0.f), 1.f);  // 1.10.63: blended in / out with the camera
    // 1.12.190: going in, from the game's fov when the switch started (its aim camera zooms 50 -> 49 meanwhile)
    float gf = g_proj.gFov;
    if (s.on && g_tune.swFreeze != 0 && w < 1.f) { if (!s.swFovOk) { s.swFov = g_proj.gFov; s.swFovOk = true; } gf = s.swFov; }
    g_proj.setFov = gf + (g_proj.setFov - gf) * w;
    if (w < 0.5f) g_proj.setNear = g_proj.gNear + (g_proj.setNear - g_proj.gNear) * w * 2;
    *nearp = g_proj.setNear;
    *fovp = g_proj.setFov;
    if (g_tune.log != 0 && s.views % 60 == 0)
        FP_LOG("[oot_first_person] fov game %.1f ours %.1f near game %.3f ours %.3f", g_proj.gFov * 180 / PI, g_proj.setFov * 180 / PI, g_proj.gNear, g_proj.setNear);
}

struct Pad { u64 buttons; float rx, ry, ls, lx, ly; };  // right stick x (signed), left stick deflection and its y
void ReadPad(uintptr_t off, u32 id, Pad& p) {
    struct { s64 sampling; u64 buttons; s32 stick[4]; u32 attr, pad; } st[1]{};
    uintptr_t gst = ToGuest(st, sizeof st);
    CallGuest(Main() + off, gst, 1, ToGuest(&id, sizeof id));
    FromGuest(st, gst, sizeof st);
    p.buttons |= st[0].buttons;
    float lx = st[0].stick[0] / 32767.0f, ly = st[0].stick[1] / 32767.0f, rx = st[0].stick[2] / 32767.0f, ry = st[0].stick[3] / 32767.0f;
    float l = sqrtf(lx * lx + ly * ly);
    if (l > p.ls) { p.ls = l; p.lx = lx; p.ly = ly; }
    if (fabsf(rx) > fabsf(p.rx)) p.rx = rx;
    if (fabsf(ry) > fabsf(p.ry)) p.ry = ry;
}

Pad ReadAllPads() {
    Pad pad{};
    [[maybe_unused]] OwnPad own;  // Triforce: not masked by the menu (hs_rt.cpp)
    ReadPad(OFF_NPAD_FULLKEY, 0, pad); ReadPad(OFF_NPAD_JOYDUAL, 0, pad); ReadPad(OFF_NPAD_HANDHELD, 0x20, pad);
#ifdef HOOKSHOT
    // HSML's menu has the pads (it clears the states before any mod reads them): the buttons as HSML read them, for
    // the menu binding and for a binding row that records its buttons (view.inc)
    if (MenuTakesPad()) pad.buttons |= HsMenuPadButtons();
#endif
#ifndef HOOKSHOT
    {   // 1.12.117 test pad (host_nx.inc): a running script's buttons / sticks instead of the real pad's
        u64 b; float k[4];
        if (NxTestPad(&b, k)) { pad.buttons = b; pad.lx = k[0]; pad.ly = k[1]; pad.rx = k[2]; pad.ry = k[3]; pad.ls = sqrtf(k[0] * k[0] + k[1] * k[1]); }
    }
#endif
    return pad;
}

// left stick -> moving / back / blend, once per update in his movement update (StickNow, before RootTurn); the view
// reads the same values
void StickState(const Pad& pad) {
    {   // walking: stick past moveDead or he really moves (below the threshold my standing body turn would fight the walk)
        float vx = s.link ? Rd<float>(s.link + 0x388) : 0, vz = s.link ? Rd<float>(s.link + 0x390) : 0;
        s.moving = pad.ls > g_tune.moveDead || vx * vx + vz * vz > 0.09f;
    }
    float stickDeg = fabsf(atan2f(pad.lx, pad.ly)) * 180 / PI;  // 0 = stick up, 180 = down
    bool zlNow = (pad.buttons & TARGET_BUTTON) != 0;
    s.zl = zlNow;
    s.sa = atan2f(pad.lx, pad.ly);
    s.ls = pad.ls;
    // smooth blend over the stick angle (smoothstep between blendFrom and blendTo): 0 facing the walk direction, 1 the view
    float bt = (stickDeg - g_tune.blendFrom) / fmaxf(g_tune.blendTo - g_tune.blendFrom, 1.f);
    bt = fminf(fmaxf(bt, 0.f), 1.f);
    s.bw = s.moving && !s.zl ? bt * bt * (3 - 2 * bt) : 0;
    s.back = s.bw > 0;
}

void StickNow() { StickState(MenuTakesPad() ? Pad{} : ReadAllPads()); }

// 1.10.75 (phase 9 step 6): share of the left stick's push (lx, ly: -1..1, up = + y) the game gets; the npad hook
// (Hookshot builds) scales its states by it, our own reads (ReadAllPads) stay unscaled. The game reads the stick
// relative to its camera, which in first person is our view: straight down = back from where you look.
// 1.11.1: buttons = the same npad state's: the roll button going down with the stick out gives rollGrace s of full push
u64 g_rollTick;
// 1.12.141: walk speed i (1..3) as a share of the push; 0 = speed 2 / 3 not added
float WalkSpeedRaw(int i) { return i == 3 ? g_tune.walkSpeed3 : i == 2 ? g_tune.walkSpeed2 : g_tune.walkSpeed; }
// 1.12.142 (user): down to 1 % (was 10 %)
float WalkSpeedOf(int i) { return fminf(fmaxf(WalkSpeedRaw(i), 0.01f), 1.f); }
// the step after step (0 = off): 1.12.164 (user: two speeds, then off): off -> 1 -> 2 (when added) -> off; speed 3
// (walk_speed_3) stays in the file but is not used (1.12.159)
int WalkNext(int step) { return step == 0 ? 1 : step == 1 && WalkSpeedRaw(2) > 0 ? 2 : 0; }
extern volatile bool g_sprintOn;  // sprint.inc (1.12.155: MoveScale)
// 1.12.166 (user: invert in the mod itself): bit 0 = left / right, bit 1 = up / down (Controls > Sticks). Applied where
// the game reads the right stick (npad hooks: its camera, aiming) and where the port's mouse camera takes its counts
// (D_take); our view flips its own raw reads (OurView). Flipped first, before the zoom / aim loop writes
inline int LookInvert() { return (g_tune.invertX != 0 ? 1 : 0) | (g_tune.invertY != 0 ? 2 : 0); }
inline s32 NegStick(s32 v) { return v <= -32767 ? 32767 : -v; }
// 1.12.191: Aim speed: the right stick's share the game gets while aiming (1 = as it is)
inline float AimStickScale() { return s.ranged && s.link ? fminf(fmaxf(g_tune.aimSpeed, 0.1f), 1.f) : 1.f; }
inline s32 ScaleStick(s32 v, float k) { float f = static_cast<float>(v) * k; return static_cast<s32>(fminf(fmaxf(f, -32767.f), 32767.f)); }
[[maybe_unused]] float MoveScale(float lx, float ly, u64 buttons) {  // Switch: OnNpadLoop (1.12.9)
    static bool rollWas;
    float l = sqrtf(lx * lx + ly * ly), f = 1.f;
    u64 rb = static_cast<u64>(g_tune.rollBtn);
    bool rollNow = rb && (buttons & rb) == rb;
    if (rollNow && !rollWas && l >= g_tune.stickDead) g_rollTick = Ticks();
    rollWas = rollNow;
    if (l < g_tune.stickDead) return f;
    if (s.rolling || (g_rollTick && static_cast<float>(Ticks() - g_rollTick) / TickFreq() < g_tune.rollGrace)) return f;
    if (g_walkOn && !g_sprintOn) f = fminf(f, WalkSpeedOf(g_walkStep < 1 ? 1 : g_walkStep));  // 1.12.155: never while sprinting
    float b = fminf(fmaxf(g_tune.backSpeed, 0.1f), 1.f);
    if (b < 1.f && FeatOn(FT_BACK) && s.lookOk && s.link && s.stale <= STALE_LIMIT && !s.zl && !s.focus) {
        float a = PI - fabsf(atan2f(lx, ly));                                       // from straight back, 0..pi
        float half = fminf(fmaxf(g_tune.backAngle, 0.f), 180.f) * PI / 360, side = PI / 2;
        float k = a <= half ? b : (half < side && a < side ? b + (1.f - b) * (a - half) / (side - half) : 1.f);
        f = fminf(f, k);
    }
    // 1.11.0: a push past full (keyboard diagonal: 1, 1 = 1.41; square stick gates) is full for the game, so the
    // scale aims at f of full, not f of the raw length (WASD diagonal walked at 71 % with walk speed 50 %)
    if (f < 1.f && l > 1.f) f /= l;
    return f;
}
#ifndef HOOKSHOT
// 1.12.189: the aim pitch loop's right stick Y for the game (aim.inc), as the Hookshot build's HsAimStickY: written in
// the npad loop below while the aim runs; our own reads (GetNpadStates direct) stay the real stick
volatile s32 g_amStickY; volatile bool g_amOnY;
void AimStickY(float y, bool on) {
    y = fminf(fmaxf(y, -1.f), 1.f);
    g_amStickY = static_cast<s32>(lroundf(y * 32767.f));
    g_amOnY = on;
}
// 1.12.9: Switch build: back speed / walk / roll grace scale the left stick in the game's npad loop (as the Hookshot
// forwarder hook). All 16 states (the loop doesn't keep the stub's count; unused ones are zero and stay zero)
void OnNpadLoop(u64 slot, uintptr_t fp) {
    if (slot > 8) return;
    uintptr_t st = Rd<uintptr_t>(fp - 0x18);
    if (!st) return;
    NxTestPadStates(st);  // 1.12.117 test pad: a running script's buttons / sticks in every state
    // 1.12.117, as the Hookshot build's npad hook: the game gets no buttons / sticks while the menu is open (1.10.49),
    // no right stick while R3 zooms (1.12.91), no R3 while the mod uses it (1.12.96)
    bool menu = MenuTakesPad();
    u64 r3 = R3Ours(), rc = RcBits();  // 1.12.128: the zoom's own binding; 1.12.175: + re-center, which sends R3 (rc)
    for (int i = 0; i < 16; i++) {
        uintptr_t e = st + 0x28 * i;
        s32* sk = P<s32>(e + 0x10);
        if (menu) { *P<u64>(e + 8) = 0; sk[0] = sk[1] = sk[2] = sk[3] = 0; continue; }
        if (int inv = LookInvert()) { if (inv & 1) sk[2] = NegStick(sk[2]); if (inv & 2) sk[3] = NegStick(sk[3]); }  // 1.12.166
        if (g_zoomStick) sk[2] = sk[3] = 0;
        if (float k = AimStickScale(); k != 1.f) { sk[2] = ScaleStick(sk[2], k); sk[3] = ScaleStick(sk[3], k); }  // 1.12.191
        if (g_amOnY && Runs() && s.ranged && g_tune.aimGame != 0 && !s.special) sk[3] = g_amStickY;  // 1.12.189 aim pitch loop
        *P<u64>(e + 8) = (*P<u64>(e + 8) & ~r3) | rc;
        if (!sk[0] && !sk[1]) continue;
        float f = MoveScale(static_cast<float>(sk[0]) / 32767.f, static_cast<float>(sk[1]) / 32767.f, Rd<u64>(e + 8));
        if (f < 1.f) { sk[0] = static_cast<s32>(static_cast<float>(sk[0]) * f); sk[1] = static_cast<s32>(static_cast<float>(sk[1]) * f); }
    }
}
#endif
