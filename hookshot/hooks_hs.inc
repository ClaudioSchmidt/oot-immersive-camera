// Hookshot: entry points for hs_rt.cpp's detours, included at the end of main.cpp (outside its anonymous namespace).
// Where each Switch hook site went (docs/findings/hookshot.md):
//   ActorHook     main+0x2c21720 (Link update +0x140)  -> entry of f_82c415e0, actor = x0
//   CalcHook      main+0x2c21bbc (bl skeleton calc)     -> entry of f_802cf7f0 when lr = main+0x2c21bc4, actor = x19
//   PostCalcHook  main+0x2c21bc4 (after that call)      -> exit of the same call
//   PlayerCamHook main+0x624c84 (2nd instruction)       -> entry of f_80644c80, camera = x0
//   ViewHook      main+0x4c5068 (after matrix stores)   -> exit of f_804e48c0: mgr = x0 at entry, view = [[mgr+0x18]+8];
//                 the near plane is copied into the projection object there (the game rewrote mgr+0x134 inside)
bool HsFpInit() { return FpInit(); }
void HsOnActor(uintptr_t actor) { OnActor(actor); }
void HsOnCalc(uintptr_t actor) { OnCalc(actor); }
void HsOnPostCalc(uintptr_t x19) { OnPostCalc(x19); }
void HsOnPlayerCam(uintptr_t p) { OnPlayerCam(p); }
// What the game does with the view matrix after main+0x4c5068 (it ran with the game's matrix, ours came after):
// camera actor [mgr+0x10]: +0x31c position = -R^T (t + (0, 0, C)), C = float at main+0x3e40aac; +0x328 rotation = R^T
// (3x3 row-major, built via a quaternion) -- main+0x4c50f8..0x4c5294
void CameraActorPose(uintptr_t mgr, const float* game, const float* ours) {
    uintptr_t actor = Rd<uintptr_t>(mgr + 0x10);
    if (!actor) return;
    float C = Rd<float>(Main() + 0x3e40aac);
    auto pos = [C](const float* m, float* out) {
        float t[3] = {m[3], m[7], m[11] + C};
        for (int i = 0; i < 3; i++) out[i] = -(m[i] * t[0] + m[4 + i] * t[1] + m[8 + i] * t[2]);
    };
    float gp[3], op[3];
    pos(game, gp);
    float* ap = P<float>(actor + 0x31c);
    if (fabsf(ap[0] - gp[0]) + fabsf(ap[1] - gp[1]) + fabsf(ap[2] - gp[2]) > 1e-3f) return;   // not written this update
    pos(ours, op);
    for (int i = 0; i < 3; i++) ap[i] = op[i];
    float* rot = P<float>(actor + 0x328);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) rot[3 * i + j] = ours[4 * j + i];
}
// listener (sound): main+0x4c5350..0x4c53f8 calls main+0x4c5fc0([[[[mgr+0x10]+0x270]+0x258]+0x28], &buf); buf = the
// view matrix (48 bytes), +0x30 / +0x38 from global tables, +0x3c fovy. Called again here with our matrix
void Listener(uintptr_t mgr, const float* ours) {
    uintptr_t a = Rd<uintptr_t>(mgr + 0x10);
    a = a ? Rd<uintptr_t>(a + 0x270) : 0;
    a = a ? Rd<uintptr_t>(a + 0x258) : 0;
    if (!a) return;
    u8 buf[0x40] = {};
    __builtin_memcpy(buf, ours, 48);
    uintptr_t g = Rd<uintptr_t>(Main() + 0x4c7e680);   // adrp 0x84c9e000 + 0x680
    if (g) { *reinterpret_cast<u64*>(buf + 0x30) = Rd<u64>(g); *reinterpret_cast<u32*>(buf + 0x38) = Rd<u32>(g + 8); }
    uintptr_t q = Rd<uintptr_t>(Main() + 0x4c7e740);    // + 0x740
    q = q ? Rd<uintptr_t>(q) : 0;
    q = q ? Rd<uintptr_t>(q + 0x1e8) : 0;
    q = q ? Rd<uintptr_t>(q + 0xb78) : 0;
    if (q) { q = Rd<uintptr_t>(q + 0x10); *reinterpret_cast<u64*>(buf + 0x30) = Rd<u64>(q + 0x10); *reinterpret_cast<u32*>(buf + 0x38) = Rd<u32>(q + 0x18); }
    *reinterpret_cast<float*>(buf + 0x3c) = Rd<float>(mgr + 0x13c);
    CallGuest(Main() + 0x4c5fc0, Rd<uintptr_t>(a + 0x28), ToGuest(buf, sizeof buf));
}

// start of the camera update: our fov / near again (something resets mgr+0x13c between updates; on the Switch the
// hook sits inside the update, after that reset). Projection() keeps g_proj while first person is on
bool HsAiming();
void HsOnViewEnter(uintptr_t mgr) {
    uintptr_t cams = Rd<uintptr_t>(mgr + 0x18);
    uintptr_t view = cams ? Rd<uintptr_t>(cams + 8) : 0;
    if (!g_proj.saved || !view || !IsGameplayView(view)) return;
    *P<float>(mgr + 0x13c) = g_proj.setFov;
    *P<float>(mgr + 0x134) = g_proj.setNear;
}

void HsOnView(uintptr_t mgr) {
    uintptr_t cams = Rd<uintptr_t>(mgr + 0x18);
    uintptr_t view = cams ? Rd<uintptr_t>(cams + 8) : 0;
    if (!view) return;
    float game[12];
    __builtin_memcpy(game, P<float>(view + 8), sizeof game);
    OnView(mgr, view);
    const float* ours = P<float>(view + 8);
    if (__builtin_memcmp(game, ours, sizeof game)) {
        // menu v2 step 6 (A1 test, tpActorEye): in third person the camera actor and listener get our view at his eyes
        // (the shift ViewEye added, by the glide's camW, taken off again); the picture keeps the camera behind him
        const float* act = ours;
        float eyeM[12];
        bool atEye = g_tune.tpActorEye != 0 && s.tpOn;
        if (atEye) {
            __builtin_memcpy(eyeM, ours, sizeof eyeM);
            float w = fminf(fmaxf(s.camW, 0.f), 1.f), e[3];
            for (int k = 0; k < 3; k++) e[k] = -(ours[k] * ours[3] + ours[4 + k] * ours[7] + ours[8 + k] * ours[11]) - s.tpOff[k] * w;
            for (int r = 0; r < 3; r++) eyeM[4 * r + 3] = -(eyeM[4 * r] * e[0] + eyeM[4 * r + 1] * e[1] + eyeM[4 * r + 2] * e[2]);
            act = eyeM;
        }
        static int atEyeWas = -1;
        if (g_tune.log != 0 && atEye != (atEyeWas == 1))
            FP_LOG("[oot_first_person] third person: game camera actor / listener at %s", atEye ? "his eyes" : "the camera shown");
        atEyeWas = atEye;
        CameraActorPose(mgr, game, act);
        Listener(mgr, act);
    }
    uintptr_t proj = Rd<uintptr_t>(cams + 0x10);   // +0x98 near (taken from mgr+0x134 at main+0x4c52d4), +8 dirty
    if (proj && IsGameplayView(view) && Rd<float>(proj + 0x98) != Rd<float>(mgr + 0x134)) {
        *P<float>(proj + 0x98) = Rd<float>(mgr + 0x134);
        *P<u8>(proj + 8) = 1;
    }
}
float HsOnBbFloat(uintptr_t bb, s32 idx, float v) { return OnBbFloat(bb, idx, v); }  // 1.10.77
void HsOnBbBool(uintptr_t bb, s32 idx, bool v) { OnBbBool(bb, idx, v); }  // 1.12.188
float HsAimStickScale() { return AimStickScale(); }  // 1.12.191
uintptr_t HsSnapParam(uintptr_t lr, uintptr_t p) { return SnapParam(lr, p); }  // snap to target
void* HsTune(size_t* size) { *size = sizeof g_tune; return &g_tune; }
size_t HsSettingsText(char* buf, size_t cap) { return SettingsText(buf, cap, SP_ALL | SP_STATE); }  // 1.12.16 + first_person
// 1.12.78: first_person from the settings file only until the state file was read (FpStateBoot); a reload keeps it
void HsSettingsParse(const char* text) { ParseSettings(text, SP_ALL | (g_fpState.ready ? 0 : SP_STATE)); SettingsMarkSaved(); }
void HsSettingsSaved() { SettingsMarkSaved(); }  // 1.12.119: hs_rt.cpp wrote the main file (the menu's unsaved mark goes)
void HsFpStateBoot(const char* text) { FpStateBoot(text); }  // 1.12.78 (hs_rt.cpp, after the first settings load); 1.12.147: its text, null = none
// 1.10.76 (phase 9 step 7) presets: text of the chosen parts; apply a preset's text (only its parts), returns them
size_t HsSettingsTextParts(char* buf, size_t cap, int parts) { return SettingsText(buf, cap, parts); }
int HsPresetApply(const char* text) { int p = SettingsParts(text); if (p) ParseSettings(text, p); return p; }
int HsSettingsBad() { return g_setBad; }  // the offline settings test (hs_rt.cpp HsfpSettingsRoundTrip)
int HsSlotCheck(char* rep, int cap) { return SlotCheck(rep, cap); }  // 1.12.157: the offline settings test, A27 (slots.inc)
// 1.12.160 (phase 15b, the offline settings test: A26 / A28 storage half): the menu header with both Apply to both ticks
// off, Third Person + Adult chosen, Field of view changed (SlotCtl's path: SlotSet(EditMask())): in each slot the field
// the game reads holds the new value only in adult_third, the old one in the other three; then the settings file written
// and read again: still so. Returns the mismatches; rep: a line for the test's output
int HsHeaderCheck(char* rep, int cap) {
    int i = SetOf(&g_tune.fov);
    if (i < 0 || !SlotRow(SET[i])) { snprintf(rep, cap, "no Field of view slot row"); return 1; }
    SlotCapture();
    float was[SLOT_N];
    for (int sl = 0; sl < SLOT_N; sl++) was[sl] = SlotVal(i, sl);
    int mv = g_mv, ma = g_ma; bool vl = g_viewLink, al = g_ageLink;
    g_mv = 1; g_ma = AGE_ADULT; g_viewLink = g_ageLink = false;
    unsigned mask = EditMask();
    float v = was[3] + (was[3] < 100 ? 7.f : -7.f);
    SlotSet(i, mask, v);
    int bad = mask == 8u ? 0 : 100;
    auto look = [&](int pass) {
        for (int sl = 0; sl < SLOT_N; sl++) {
            SlotApply(sl);
            if (*SlotField(SET[i], sl) != (sl == 3 ? v : was[sl])) bad += pass;
        }
        SlotApply(SlotNow());
    };
    look(1);
    size_t tc = 1 << 17, n;
    char* t;
    for (;;) {  // (the writer counts only what fits: again bigger while it filled the buffer)
        t = new char[tc];
        n = SettingsText(t, tc, SP_ALL | SP_STATE);
        if (n + 1 < tc || tc >= (1u << 24)) break;
        delete[] t; tc *= 2;
    }
    ParseSettings(t, SP_ALL);
    delete[] t;
    look(10);
    g_mv = mv; g_ma = ma; g_viewLink = vl; g_ageLink = al;
    snprintf(rep, cap, "mask %u, fov %.0f -> %.0f only in adult_third: %d mismatch(es) (1 = in the menu, 10 = after write + read)",
             mask, static_cast<double>(was[3]), static_cast<double>(v), bad);
    return bad;
}
// 1.10.61 PC keys of the bindings (overlay.cpp's window procedure)
// 1.12.113 sprint (sprint.inc): hs_rt.cpp's hooks
u64 HsSprintSet(u64 p) { return SprintSet(p); }
void HsSprintClear(u64 w) { SprintClear(w); }
int HsBindKey(int i) { return i >= 0 && i < B_N ? g_bind[i].key : 0; }
bool HsCapturingPad() { return g_capBind >= 0; }
void HsKeyFire(int i) { __atomic_or_fetch(&g_keyFire, 1 << i, __ATOMIC_ACQ_REL); }
volatile int g_wheelSum;  // 1.12.89 zoom: WHEEL_DELTA units, window thread -> view update
void HsWheel(int delta) { __atomic_add_fetch(&g_wheelSum, delta, __ATOMIC_ACQ_REL); }
bool HsZoomStick() { return g_zoomStick; }
int HsInvert() { return LookInvert(); }  // 1.12.166 (input.inc)
bool HsGcFovOn() { return GcOn() && g_tune.gcFov >= 40; }  // 1.12.99: the game's camera with its own field of view
// 1.12.96 (user): R3 belongs to the mod (first person / menu / walk binding, or the zoom in View Third person): the game
// doesn't get it (its camera re-center)
u64 HsGameButtonMask() { return R3Ours(); }  // 1.12.128: the zoom has its own binding; 1.12.175: + re-center (main.cpp)
u64 HsGameButtonAdd() { return RcBits(); }   // 1.12.175: the re-center binding's R3 for the game
float HsGcTurnTake() {  // 1.12.94: deg (+ = left), the walk follow's yaw for the game's camera since the last call
    float t = GcOn() ? g_gcTurn : 0.f;
    g_gcTurn = 0;
    return fabsf(t) < 0.5f ? t * 180 / PI : 0.f;
}  // 1.12.91: the game doesn't get the right stick while R3 zooms
int HsWheelTake() {
    static int rest = 0;
    rest += __atomic_exchange_n(&g_wheelSum, 0, __ATOMIC_ACQ_REL);
    int n = rest / 120;
    rest -= n * 120;
    return n;
}
void HsKeyHeld(int i, bool down) {  // 1.10.75
    if (down) __atomic_or_fetch(&g_keyHeld, 1 << i, __ATOMIC_ACQ_REL);
    else __atomic_and_fetch(&g_keyHeld, ~(1 << i), __ATOMIC_ACQ_REL);
}
float HsMoveScale(float lx, float ly, u64 buttons) { return MoveScale(lx, ly, buttons); }  // 1.10.75 (hs_rt.cpp's npad hook)
void HsBindSetKey(int i, int vk) { if (i >= 0 && i < B_N) g_bind[i].key = vk; }

bool HsFpOn() { return s.on; }
// 1.10.71: the view shows the game's aim (ranged item out, aimGame): the mouse belongs to the aim, not our look
bool HsAiming() { return Runs() && s.ranged && g_tune.aimGame != 0 && !s.special; }
int HsAimDiag() { return (s.on ? 1 : 0) | (s.ranged ? 2 : 0) | (g_tune.aimGame != 0 ? 4 : 0) | (s.special ? 8 : 0); }
bool HsAimMouseOn() { return FeatOn(FT_AIM); }   // 1.12.57; menu v2 step 7: per view
