bool AimFlagOn();  // 1.12.188 (items.inc)
// actor.inc (part of main.cpp, included there in this order; split 1.12.109): Link's movement update (OnActor): what
// he does now, rules, riding, shop talk; the mode classifier
// 1.12.126 (user: Stand, walk, run on Steady + some head motion: he no longer walked backwards, he turned to the walk
// direction): head motion added in basic movement (Stand, walk, run / idle) keeps the drawn body turn and the snap turn
// (Special reads his head against the drawn root, g_tr.rootD); other head follow (rolls, glued) plays the animation's body
bool AddWalk() {
    int g = s.asRule >= 0 ? HF_NAMES[s.asRule].group : -1;
    return s.asSpecial && s.asProf.mode == M_ADD && (g == HF_MOVE || g == HF_IDLE);
}
// 1.12.8 (menu rework phase B): the Animations tab's Recent list: the last grouped body states / clips seen while first
// person is on (member indices, -1 none), a ring; g_recentN counts every push
constexpr int RECENT_N = 20;  // R5 (menu v3): the last 20 (was 16)
struct Recent { s16 st, cl, rule; s8 age; };  // 1.12.15 age: the Link who played it
Recent g_recent[RECENT_N];
volatile int g_recentN;
volatile bool g_recentPaused;  // 1.12.116 (user): the Recent chip's play / pause button (records by default; not saved)
void RecentPush(int st, int cl, int rule) {
    // 1.12.78 (user): cutscenes go into Recent like everything else (no Last cutscene box). A cutscene member not seeded
    // takes the Link age playing now (was CutRecord, 1.12.76)
    if (st >= 0 && g_mem[st].group == HF_CUT && !g_mem[st].ages) g_mem[st].ages = static_cast<u8>(1 << g_age);
    if (cl >= 0 && g_mem[cl].group == HF_CUT && !g_mem[cl].ages) g_mem[cl].ages = static_cast<u8>(1 << g_age);
    // R5 (menu v3): recorded by default; 1.12.116 (user): pause / play on the Recent chip
    if (g_recentPaused) return;
    int n = g_recentN;
    if (n) { const Recent& l = g_recent[(n - 1) % RECENT_N]; if (l.st == st && l.cl == cl && l.age == g_age) return; }
    g_recent[n % RECENT_N] = Recent{static_cast<s16>(st), static_cast<s16>(cl), static_cast<s16>(rule), static_cast<s8>(g_age)};
    g_recentN = n + 1;
}
// the menu's Playing now (copies: the menu draws on the render thread)
void NowCopy(const char* as, const char* c, int rule) {
    int i = 0;
    for (; as && as[i] && i < 63; i++) g_nowAs[i] = as[i];
    g_nowAs[i] = 0;
    for (i = 0; c && c[i] && i < 63; i++) g_nowClip[i] = c[i];
    g_nowClip[i] = 0;
    g_nowRule = rule;
}
void ShieldAim(uintptr_t actor);  // 1.10.77
void PoseLog(uintptr_t actor, const char* as);
const char* SlotAs(uintptr_t actor, int k);
bool StrHas(const char* a, const char* w);
#include "core_mode.inc"  // 1.12.60 phase 14a: mode classifier, read only

// 1.12.101 (user: in a shop talk the game turns him around and hides him; find both to switch them off): log=1, the
// u32 words of his actor (0x800 bytes) and model (0x200) that changed from before a talk start that flipped his facing
// (s.talkHold set) to 30 updates into it, and are back to the old value 30 updates after the talk ended
constexpr int SD_A = 0x1000, SD_M = 0x800;  // 1.12.104: wider (the hiding is not in the first 0x800 / 0x200)
u8 g_sdPrevA[SD_A], g_sdPrevM[SD_M], g_sdA0[SD_A], g_sdM0[SD_M], g_sdA1[SD_A], g_sdM1[SD_M];
int g_sdStage, g_sdCnt; bool g_sdPrevOk; uintptr_t g_sdModel;
void ShopDiffLog(const char* what, const u8* b0, const u8* b1, const u8* b2, int n) {
    int lines = 0;
    for (int o = 0; o < n && lines < 60; o += 4) {
        u32 v0, v1, v2;
        __builtin_memcpy(&v0, b0 + o, 4); __builtin_memcpy(&v1, b1 + o, 4); __builtin_memcpy(&v2, b2 + o, 4);
        if (v0 == v2 && v1 != v0) {
            float f0, f1; __builtin_memcpy(&f0, &v0, 4); __builtin_memcpy(&f1, &v1, 4);
            FP_LOG("[oot_first_person] shopdiff %s +0x%x: %08x -> %08x (float %g -> %g), back after the talk", what, o, v0, v1,
                   static_cast<double>(f0), static_cast<double>(f1));
            lines++;
        }
    }
    FP_LOG("[oot_first_person] shopdiff %s: %d words changed during the talk and came back", what, lines);
}
void ShopDiff(uintptr_t actor) {
    if (g_tune.log == 0 || !actor || !s.model) { g_sdStage = 0; g_sdPrevOk = false; return; }
    const u8* a = P<const u8>(actor); const u8* m = P<const u8>(s.model);
    if (g_sdStage == 0 && s.talkHold && g_sdPrevOk && g_sdModel == s.model) {
        __builtin_memcpy(g_sdA0, g_sdPrevA, SD_A); __builtin_memcpy(g_sdM0, g_sdPrevM, SD_M);
        g_sdStage = 1; g_sdCnt = 0;
        FP_LOG("[oot_first_person] shopdiff: talk start with a facing flip, before taken");
    } else if (g_sdStage == 1 && ++g_sdCnt >= 30) {
        __builtin_memcpy(g_sdA1, a, SD_A); __builtin_memcpy(g_sdM1, m, SD_M);
        g_sdStage = 2;
        FP_LOG("[oot_first_person] shopdiff: during the talk taken");
    } else if (g_sdStage == 2 && !g_core.talkRaw) { g_sdStage = 3; g_sdCnt = 0; }
    else if (g_sdStage == 3 && ++g_sdCnt >= 30) {
        ShopDiffLog("actor", g_sdA0, g_sdA1, a, SD_A);
        if (g_sdModel == s.model) ShopDiffLog("model", g_sdM0, g_sdM1, m, SD_M);
        g_sdStage = 0;
    }
    __builtin_memcpy(g_sdPrevA, a, SD_A); __builtin_memcpy(g_sdPrevM, m, SD_M);
    g_sdPrevOk = true; g_sdModel = s.model;
}

// 1.12.78 (user: the walking re-center did not run on the horse): why: every Horse* body state is HeldState (the game owns
// his facing), so OnActor zeroes s.moving and the walk follow's gate (!s.held) is closed; his own speed (+0x388 / +0x390)
// is ~0 too, the horse carries him. Riding = a Horse* body state but not hit / dead / falling off (HorseDamage, HorseDead,
// HorseFall*; mounting RideOn* / Rideon*, DismountHorse and aiming AimHorse* are no Horse* prefix). Moving = his position
// (+0x31c, m) changes faster than 0.5 m/s, or the stick is out in a HorseMove* state; direction = where he moves (eased)
void RideStep(uintptr_t actor, const char* as) {
    bool ride = IsPre(as, "Horse") && !IsPre(as, "HorseDamage") && !IsPre(as, "HorseDead") && !IsPre(as, "HorseFall");
    static float last[3]; static u64 lastT; static bool lastOk;
    float p[3];
    for (int k = 0; k < 3; k++) p[k] = Rd<float>(actor + 0x31c + 4 * k);
    u64 now = Ticks();
    float dt = lastOk ? static_cast<float>(now - lastT) / static_cast<float>(TickFreq()) : 0.f, spd = 0;
    if (lastOk && dt > 0.001f && dt < 0.25f) {  // a pause / load in between: no speed from it
        float dx = p[0] - last[0], dz = p[2] - last[2], d = sqrtf(dx * dx + dz * dz);
        spd = d / dt;
        if (d > 1e-4f && spd < 60.f) {  // (a warp is no movement)
            s.rideVx += (dx / d - s.rideVx) * 0.3f; s.rideVz += (dz / d - s.rideVz) * 0.3f;
        } else if (spd >= 60.f) spd = 0;
    }
    for (int k = 0; k < 3; k++) last[k] = p[k];
    lastT = now; lastOk = true;
    s.rideSpd += (spd - s.rideSpd) * 0.3f;
    bool dirOk = ride && s.rideSpd > 0.5f && s.rideVx * s.rideVx + s.rideVz * s.rideVz > 0.04f;
    if (dirOk) s.rideYaw = atan2f(s.rideVx, s.rideVz);  // as his facing / our look: atan2(x, z)
    bool mv = ride && (s.rideSpd > 0.5f || (IsPre(as, "HorseMove") && s.ls > g_tune.moveDead));
    if (g_tune.log != 0 && (ride != s.riding || mv != s.rideMove || dirOk != s.rideDirOk))
        FP_LOG("[oot_first_person] ride %d moving %d dir %d as %s speed %.2f m/s stick %.2f move %.0f deg view %.0f deg", ride, mv, dirOk,
               as ? as : "-", s.rideSpd, s.ls, s.rideYaw * 180 / PI, g_cl.ok ? Wrap(g_cl.aY + g_cl.uY) * 180 / PI : s.look * 180 / PI);
    s.riding = ride; s.rideMove = mv; s.rideDirOk = dirOk;
}
void SprintStep(uintptr_t actor);  // sprint.inc (1.12.113)
// GameBanana feedback 2026-12-06: Default Game Camera (the mod's view off) with an Aim speed other than 100 %: the aim
// detection runs so the npad hooks can scale the stick while aiming
bool AimSpeedGame() { return g_fpMode == FM_GAME && g_tune.aimSpeed != 1.f; }
void OnActor(uintptr_t actor) {
    if (!IsLink(actor)) return;
    s.link = actor;
    s.moves = s.moves + 1;
    ShieldAim(actor);
    SprintStep(actor);  // 1.12.113: any View, first person on or off
    if (Runs() && s.lookOk) { StickNow(); Trace('A'); }  // this update's stick, before the facing logic here and RootTurn (CalcHook)
    else if (g_fpMode == FM_ORIGINAL || g_fpMode == FM_IMM) StickNow();  // 1.10.63: ZL for the aim switch while first person is off (menu v2 step 6: not in First person / Game's own camera)
    else if (AimSpeedGame()) StickNow();  // GameBanana feedback 2026-12-06: Aim speed in Default Game Camera needs ZL too (the aim detection below)
    {   // 1.12.33 zlFace: ZL down -> his facing and drawn body = the view, so the lock-on starts where you look
        static bool zlWas = false;
        // 1.12.129 (user): also under head motion added in basic movement (AddWalk)
        if (s.on && s.lookOk && s.zl && !zlWas && g_tune.zlFace != 0 && (!s.special || AddWalk()) && !s.ranged && !s.focus) {
            float f = atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
            SetFacing(actor, s.look);
            s.drawYaw = s.look;
            if (g_tune.log != 0) FP_LOG("[oot_first_person] zlface %.0f -> %.0f deg", f * 180 / PI, s.look * 180 / PI);
        }
        zlWas = s.zl;
    }
    // GameBanana feedback 2026-12-06 (Aim speed had no effect): in Default Game Camera with first person off the aim
    // detection below (s.ranged) only ran with log on, so the npad scale (AimStickScale) never saw an aim there; it runs
    // now whenever Aim speed is not 100 % (the same read-only code as in the other Views with first person off)
    if (s.on || s.gcForce || g_tune.log != 0 || g_fpMode == FM_ORIGINAL || g_fpMode == FM_IMM || AimSpeedGame() || MenuOpen()) {  // 1.12.131: gcForce (its end)
        const char* as = BodyState(actor);
        // 1.12.120: s.asName always (the ragdoll checks use it; it was set only with log on, so they worked only while
        // recording); log=1: every change of his body state, first person on or off
        if (as != s.asName) {
            s.asName = as;
            if (g_tune.log != 0) FP_LOG("[oot_first_person] as %u %s on %d special %d hf %d", s.moves, as ? as : "-", s.on, s.special, HfGroup(as));
        }
        if (g_tune.log != 0) LogClips(actor);
        if (g_tune.log == 2) ProbeAs(actor);
        // 1.10.20: bow / hookshot aiming runs through LockOnTurn / LockOnMove / LockOnWait (also ~3 s after a shot):
        // with a ranged item out those are no Z-target, so neither held nor focus. Cleared by any other state.
        // 1.10.63: also while first person is off (Original style / Toggle + aim switch on it)
        bool rgNow = IsPre(as, "Bow") || IsPre(as, "Hookshot") || IsPre(as, "HoldItem") || IsPre(as, "Boomerang");
        // 1.10.29 (user: aiming while walking, aimUp / aimSide came only when he stopped): aiming starts walking as
        // Move -> LockOnMove (~38 updates) -> HoldItem. LockOn* without ZL held is the item aim (Z-target holds ZL)
        // 1.12.14 (user: one slash in Original style zoomed to his head: LockOnWait / LockOn_Wait_Caution_Shield after
        // a slash, sword in hand): only with a ranged item in his hand, upper-body slot Pose_Bow / Sling / Hook /
        // Boomerang (logs: Pose_Hook*, Pose_Bow_Caution; after a slash Pose_LSword_Caution)
        const char* up1 = SlotClip(actor, 1);
        // 1.12.19 (user: aiming while walking the bow sat offset until he stopped, the 1.10.29 bug back): walking aim
        // (LockOnMove / LockOnTurn) plays the item's own clips in slot 1, Bow_Attack_Load / _Charge / _Charge_St /
        // _Shoot (log 2026-11-19), not Pose_Bow*; the other items' aim clips by the catalogue (Sling_Attack*,
        // Hook_Aim* / Hook_Shoot*, Boomerang_St / _Charge / _Throw)
        bool rangedHand = IsPre(up1, "Pose_Bow") || IsPre(up1, "Pose_Sling") || IsPre(up1, "Pose_Hook") || IsPre(up1, "Pose_Boomerang") ||
                          IsPre(up1, "Bow_Attack") || IsPre(up1, "Sling_Attack") || IsPre(up1, "Hook_Aim") || IsPre(up1, "Hook_Shoot") ||
                          IsPre(up1, "Boomerang_St") || IsPre(up1, "Boomerang_Charge") || IsPre(up1, "Boomerang_Throw");
        // 1.12.176 (user, Longshot nightly rec 1 21:08: shot, aim let go, first person stayed 3.3 s until LockOnWait ->
        // Wait): after the shot the game holds LockOnWait with Pose_Bow_Caution in his hand, the item lowered. A fire clip
        // (Bow / Sling _Shoot, Hook_Shoot / Hook_Catch, Boomerang_Throw) marks the aim done; an aim clip again (Load /
        // Charge / Hook_Aim / Boomerang_St / _Charge) or leaving LockOn* starts it anew. Done + a Pose_* clip = no aim
        if (IsPre(up1, "Bow_Attack_Shoot") || IsPre(up1, "Sling_Attack_Shoot") || IsPre(up1, "Hook_Shoot") || IsPre(up1, "Hook_Catch") ||
            IsPre(up1, "Boomerang_Throw")) {
            if (!s.aimFired && g_tune.log != 0) FP_LOG("[oot_first_person] aim fired: %s as %s", up1, as ? as : "-");
            s.aimFired = true;
        } else if (IsPre(up1, "Bow_Attack") || IsPre(up1, "Sling_Attack") || IsPre(up1, "Hook_Aim") || IsPre(up1, "Boomerang_St") ||
                   IsPre(up1, "Boomerang_Charge") || !IsPre(as, "LockOn"))
            s.aimFired = false;
        bool afterShot = s.aimFired && IsPre(up1, "Pose_");
        if (g_tune.aimLock != 0 && IsPre(as, "LockOn") && !s.zl && rangedHand && !afterShot) rgNow = true;
        // 1.12.49 (user: Fall_SideStep / Land_LockOn: the slingshot not where configured until BowCharge): the aim clip
        // plays in his hand during the side step / jump / landing before any aim state; its item applies from there
        // (1.12.66's "a slot-1 clip gap in a hop keeps the item" removed 1.12.107: off in use, not needed since 1.12.72)
        bool hopNow = IsPre(as, "SideStep") || IsPre(as, "Jump") || IsPre(as, "Fall") || IsPre(as, "Land") || IsPre(as, "BackStep");
        s.clipItem = IsPre(up1, "Pose_Bow") || IsPre(up1, "Bow_Attack") || IsPre(up1, "Pose_Sling") || IsPre(up1, "Sling_Attack") ? IT_BOW
                   : IsPre(up1, "Pose_Hook") || IsPre(up1, "Hook_") ? IT_HOOK : IsPre(up1, "Pose_Boomerang") || IsPre(up1, "Boomerang_") ? IT_BOOM : -1;
        {   // 1.12.77 (step 3): the item in his hand (ITEMS)
            const char* c0 = SlotClip(actor, 0);
            const char* by = nullptr;
            int h = HeldItem(g_age, as, c0, up1, &by);
            if (h != s.heldItem && g_tune.log != 0)
                FP_LOG("[oot_first_person] held item %d %s by %s (as %s 0=%s 1=%s)", h, h >= 0 ? ITEMS[h].word : "-", by ? by : "-",
                       as ? as : "-", c0 ? c0 : "-", up1 ? up1 : "-");
            s.heldItem = static_cast<s8>(h);
            if (MenuOpen()) StrCopy(g_heldBy, h >= 0 ? by : nullptr, sizeof g_heldBy);
        }
        s.airAim = rangedHand && !s.zl && s.clipItem >= 0 && hopNow;
        bool wasAim = s.ranged || s.aimAir;
        if (rgNow) s.ranged = true;
        else if (!IsPre(as, "LockOn") || afterShot) {
            if (s.ranged && afterShot && g_tune.log != 0) FP_LOG("[oot_first_person] aim end: after the shot (%s as %s)", up1, as ? as : "-");
            s.ranged = false;
        }
        // 1.12.188 (user 2026-12-02: after the boomerang's throw first person stayed in LockOnWait and came back at the
        // catch; first person only while really aiming): the game's IsAiming bool decides when it is readable
        if (AimFlagOn()) {
            bool a = s.isAim;
            if (a != s.isAimLog && g_tune.log != 0)
                FP_LOG("[oot_first_person] aim flag: IsAiming %d (as %s 0=%s 1=%s, states / clips said %d)", a, as ? as : "-",
                       SlotClip(actor, 0) ? SlotClip(actor, 0) : "-", up1 ? up1 : "-", s.ranged);
            s.isAimLog = a;
            s.ranged = a;
        }
        // 1.10.64 (user: jumping while aiming he keeps the item up; the mode switch must not drop to third person):
        // Jump / Fall / Land straight out of an aim keep the aim switch (a roll ends the aim)
        s.aimAir = !s.ranged && wasAim && (IsAs(as, "Jump") || IsAs(as, "Fall") || IsAs(as, "Land"));
        // 1.10.65 (user): Original style: the button turns first person on; it stays until pressed again or a body
        // state of a ticked group, Z-target (lock-on with ZL) or talking / signs / events (Evt*) (g_exit, 1.10.66)
        if (g_fpMode == FM_ORIGINAL && s.toggled && as) {
            // Phase B: the kind (built-in group) says whether it may end it (basic / aiming never), its action type's tick
            // whether it does; the rule with the clip playing (idle clips: idle), a moved clip / state counts
            const char* xc = SlotClip(actor, 0);
            int xr = RuleOf(as, xc);
            int g = xr >= 0 ? HF_NAMES[xr].group : -1;  // 1.10.66: the menu's ticks (g_exit)
            TyPick k = xr >= 0 ? TypePick(xr, as, xc) : TyPick{-1, -1, -1, false, false};
            int xt = k.t;
            bool zt = IsPre(as, "LockOn") && s.zl && !s.ranged, may = g >= 0 && g != HF_MOVE && g != HF_AIM;
            bool ex = (zt && (g_exit & EXIT_ZT)) || (IsPre(as, "Evt") && (g_exit & EXIT_TALK)) || (may && (g_exit & (1ull << xt)));
            // menu v2 step 5: a custom setting's "In Original style" overrides the tick, the most specific one wins (clip ->
            // state -> action, the levels ProfOf takes); Ends still only where the kind may end it (basic / aiming never)
            // 1.12.131 (user): dropped; the per-action option is Game's camera now (s.gcForce)
            // u8 og = OG_SAME; const int a = g_age; constexpr u32 ob = 1u << PF_OG;
            // if (k.rOn && (g_act[a][xr].mask & ob)) og = g_act[a][xr].p.og;
            // if (k.sOn && (g_mem[k.si].mask[a] & ob)) og = g_mem[k.si].p[a].og;
            // if (k.ci >= 0 && (g_mem[k.ci].mask[a] & ob)) og = g_mem[k.ci].p[a].og;
            // if (og == OG_ENDS) ex = ex || may;
            // else if (og == OG_STAYS) ex = false;
            if (ex) {
                s.toggled = false;
                FP_LOG("[oot_first_person] original style: %s ends first person", as);
                // 1.12.80 (OG glide): the cause for the switch log (OnView takes it; the switch itself is the glide out)
                StrCopy(s.swWhy, "original style exit ", sizeof s.swWhy);
                StrCopy(s.swWhy + 20, as, sizeof s.swWhy - 20);
            }
        }
        {   // 1.12.87 (shop dialog turn, open.md Next 4; 1.12.91: also with the mod off): log=1, his facing jumps > 15 deg in one update, and by whom
            static float faceWas = 0; static bool faceOk = false;
            float fn = atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
            // 1.12.93 (shop, rec 3 with the mod off too: the game flips his facing ~180 deg at the talk start and back at
            // its end; its shop camera hides him): a talk whose start flips it > 150 deg keeps his drawn body and the
            // talk view on the facing before (talkHold) until it flips back or the talk ends
            // 1.12.103 (shopdiff, user rec 1 22:21: the talk start writes his facing matrix (+0x32c.., copy +0x610..) and
            // clears bit 0x400 of actor +0x518 (0x42f -> 0x2f) until it ends): while the mod's view runs, his facing is
            // put back to where he stood and the bit set again (SHOP_SHOW), until the talk ends
            if (!g_core.talkRaw) {  // 1.12.104: the talk group itself (a shop talk keeps the mode before it)
                if (s.talkHold && g_tune.log != 0) FP_LOG("[oot_first_person] talk hold: talk ended, facing %.0f", fn * 180 / PI);
                s.talkHold = false;
            } else if (!s.talkHold && faceOk && fabsf(Wrap(fn - faceWas)) > 150 * PI / 180) {
                s.talkHold = true; s.talkHoldYaw = faceWas;
                if (g_tune.log != 0) FP_LOG("[oot_first_person] talk hold: facing flipped %.0f -> %.0f, kept at %.0f, flags %x", faceWas * 180 / PI, fn * 180 / PI, faceWas * 180 / PI, Rd<u32>(actor + 0x518));
            }
            if (s.talkHold && Runs()) {
                constexpr u32 SHOP_SHOW = 0x400;
                if (fabsf(Wrap(fn - s.talkHoldYaw)) > 0.01f) { SetFacing(actor, s.talkHoldYaw); fn = s.talkHoldYaw; }
                u32 fl = Rd<u32>(actor + 0x518);
                if (!(fl & SHOP_SHOW)) {
                    *P<u32>(actor + 0x518) = fl | SHOP_SHOW;
                    static u32 n = 0;
                    if (g_tune.log != 0 && n++ % 60 == 0) FP_LOG("[oot_first_person] talk hold: flags %x -> %x", fl, fl | SHOP_SHOW);
                }
            }
            if (g_tune.log != 0 && faceOk && fabsf(Wrap(fn - faceWas)) > 15 * PI / 180)
                FP_LOG("[oot_first_person] face jump %.0f -> %.0f (%+.0f) look %.0f view %d on %d tpW %.2f held %d moving %d zl %d mode %s as %s",
                       faceWas * 180 / PI, fn * 180 / PI, Wrap(fn - faceWas) * 180 / PI, s.look * 180 / PI, FeatView(), s.on, s.tpW, s.held,
                       s.moving, s.zl, CORE_MODE[g_core.mode].name, as ? as : "-");
            faceWas = fn; faceOk = true;
            ShopDiff(actor);  // 1.12.101
        }
        // 1.10.70 (user: Playing now didn't change): also with first person off (third person: no group applies)
        // 1.12.134 (user: Game's camera never ended, log 01:05 "game's camera on: StartDinFire" and no off): its own
        // switch-off made Runs() false, so the check below (1.12.131) never ran again. While it holds the mod's view off,
        // its end is checked here: the rule as below (no side effects), then the clip -> state -> action -> group chain
        if (!Runs() && s.gcForce) {
            int r = HfRule(as, actor);
            bool vl = r >= 0 && HF_NAMES[r].ranged;
            if (vl && !s.ranged) { vl = false; r = -1; for (int k = HF_RULES_LISTED; k < HF_RULES; k++) if (HF_NAMES[k].group == HF_ZT) r = k; }
            if (IsPre(as, "LockOn") && !s.zl && !s.ranged && r >= 0 && HF_NAMES[r].group == HF_ZT) r = HfRule("Wait", actor);
            if (vl && s.aimRule >= 0) r = s.aimRule;
            if (!(r >= 0 && ProfOf(r, vl ? nullptr : as, vl ? nullptr : SlotClip(actor, 0)).og == OG_GAME)) {
                s.gcForce = false;
                FP_LOG("[oot_first_person] game's camera off: %s", as ? as : "-");
                StrCopy(s.swWhy, "game's camera end ", sizeof s.swWhy);
                int n = 0; while (s.swWhy[n]) n++;
                StrCopy(s.swWhy + n, as ? as : "-", sizeof s.swWhy - n);
            }
        }
        if (!Runs()) { if (MenuOpen()) NowCopy(as, SlotClip(actor, 0), -1); return; }  // GcOn: the state checks run on
        bool rgLock = s.ranged && IsPre(as, "LockOn");
        // 1.10.48: action rule + profile (idle = clip Wait_Service_* inside AS Wait, 1.10.47)
        int rule = HfRule(as, actor);
        // 1.10.53: a ranged-only rule (LockOn*) counts only with a ranged item out, as the last aiming rule; its states
        // join no member list (they are Z-target too)
        bool viaLock = rule >= 0 && HF_NAMES[rule].ranged;
        // 1.12.13: LockOn* without a ranged item = Z-target (its own group now; was no rule)
        if (viaLock && !s.ranged) { viaLock = false; rule = -1; for (int r = HF_RULES_LISTED; r < HF_RULES; r++) if (HF_NAMES[r].group == HF_ZT) rule = r; }
        // 1.12.41 (user: after a get-up LockOnWait plays LockOn_Wait_Caution, the cautious stance, without ZL: crosshair
        // gone, body held, the Z-target re-center ran): LockOn* is Z-target only while ZL is held (NPC: LockOnWait,
        // enemy: LockOnWaitBattle); without ZL and no ranged item out it plays as Standing
        bool loose = IsPre(as, "LockOn") && !s.zl && !s.ranged;
        if (loose && rule >= 0 && HF_NAMES[rule].group == HF_ZT) rule = HfRule("Wait", actor);
        if (viaLock) rule = s.aimRule >= 0 ? s.aimRule : rule;
        else if (rule >= 0 && HF_NAMES[rule].group == HF_AIM) s.aimRule = rule;
        if (!s.ranged) s.aimRule = -1;
        // 1.12.43 (user: slingshot position changes applied only once he stopped, then kept while walking): an aim
        // started walking goes Move -> LockOnMove and never passes an aiming state, so no aim rule / item was set. Take
        // it from the item's clip in the upper-body slot (bow / slingshot, hookshot, boomerang)
        if (viaLock && s.ranged && s.aimRule < 0) {
            const char* an = IsPre(up1, "Pose_Bow") || IsPre(up1, "Bow_Attack") || IsPre(up1, "Pose_Sling") || IsPre(up1, "Sling_Attack") ? "Bow"
                           : IsPre(up1, "Pose_Hook") || IsPre(up1, "Hook_") ? "Hookshot"
                           : IsPre(up1, "Pose_Boomerang") || IsPre(up1, "Boomerang_") ? "Boomerang" : nullptr;
            for (int r = 0; an && r < HF_RULES; r++)
                if (HF_NAMES[r].group == HF_AIM && !__builtin_strcmp(HF_NAMES[r].n, an)) { s.aimRule = rule = r; break; }
            if (g_tune.log != 0 && s.aimRule >= 0) FP_LOG("[oot_first_person] aim item from clip %s: rule %s", up1 ? up1 : "-", an);
        }
        const char* clip0 = rule >= 0 || MenuOpen() ? SlotClip(actor, 0) : nullptr;
        if (rule >= 0) {  // 1.10.51: state / clip overrides; what plays joins its group's member list
            int g = HF_NAMES[rule].group;
            if (!viaLock) {
                int si = MemberGet(K_STATE, as, nullptr, g), ci = -1;
                if (clip0 && (!HF_NAMES[rule].clip || IsPre(clip0, HF_NAMES[rule].clip))) ci = MemberGet(K_CLIP, clip0, as, g);
                // 1.12.13: a state's first update often has no clip yet (slot 0 empty): no "-" row for it; a state
                // that still has none on its next update is listed without one
                static const char* noClipAs;
                if (clip0 || noClipAs == as) RecentPush(si, ci, rule);  // 1.12.8
                noClipAs = clip0 ? nullptr : as;
            }
            s.asProf = ProfOf(rule, viaLock ? nullptr : as, viaLock ? nullptr : clip0);
        }
        s.asRule = rule;
        {   // 1.12.131 (user): Game's camera on the action playing (clip -> state -> action -> group): the mod's view is off
            // while it plays (OnView's want; its switch glides), in every View
            bool f = rule >= 0 && s.asProf.og == OG_GAME;
            if (f != s.gcForce) {
                s.gcForce = f;
                FP_LOG("[oot_first_person] game's camera %s: %s", f ? "on" : "off", as ? as : "-");
                StrCopy(s.swWhy, f ? "game's camera " : "game's camera end ", sizeof s.swWhy);
                int n = 0; while (s.swWhy[n]) n++;
                StrCopy(s.swWhy + n, as ? as : "-", sizeof s.swWhy - n);
            }
        }
        {  // 1.12.8: re-centering per entry; a change of the lines that apply = a new start (the old one's 'after' begins)
            RcProf er = RC_EDEF;
            u8 em = rule >= 0 ? RcOf(rule, viaLock ? nullptr : as, viaLock ? nullptr : clip0, er) : 0;
            // 1.12.76 (step 2): the situations' re-centers through the entries (the look core reads these): Z-target / talk
            // = this chain in their group, else the group's lines; aiming = the last aim entry (from the group's lines at
            // each aim start); damage: below, at the knock-down
            int rg = rule >= 0 ? HF_NAMES[rule].group : -1;
            // Phase B: rg is the kind; the lines come from the action type (er: TypePick's chain, GroupRc: the type the
            // situation's rule sits in). A type without a Re-center line does not re-center the situation
            RcProf es = er;
            if (!(em & (1u << RE_ON))) es.on = 0;
            s.ztRc = rg == HF_ZT ? es : GroupRc(HF_ZT);
            s.talkRc = rg == HF_TALK ? es : GroupRc(HF_TALK);
            bool aimSit = s.ranged || s.aimAir || s.airAim;
            if (aimSit && !s.aimSitWas) s.aimRc = GroupRc(HF_AIM);
            s.aimSitWas = aimSit;
            if (rg == HF_AIM) s.aimRc = es;
            if (rg == HF_DAMAGE && s.ragSeen) s.ragRc = es;  // knocked down: its last damage entry (get-up: DamageLStand)
            // ... and the situation runs its own lines (Z-target / talk while it plays, aiming / damage after it ends);
            // the entry path (s.entRc) only the other 'when'
            if (rg >= 0 && RcSit(rg) >= 0 && (er.when != 0) == (RcSit(rg) == 1)) em = 0;
            bool act = em != 0 && er.on != 0;
            if (act != s.entAct || (act && __builtin_memcmp(&er, &s.entRc, sizeof er))) {
                if (s.entAct && s.entRc.when != 0) { s.entAfter = s.entRc; s.afterEnt = true; s.entEndTick = Ticks(); }
                if (act && er.when == 0) s.afterEnt = false;
                s.entAct = act; s.entRc = er; s.entTick = Ticks();
            }
        }
        // 1.10.77: the aiming item (HoldItem: adult hookshot, young boomerang) and the shield up (Upper slot / clips)
        if (s.aimRule < 0) s.item = s.airAim ? s.clipItem : -1;  // 1.12.49 airAim
        else {
            const char* an = HF_NAMES[s.aimRule].n;
            s.item = IsPre(an, "Bow") ? IT_BOW : IsPre(an, "Hookshot") ? IT_HOOK : IsPre(an, "Boomerang") ? IT_BOOM
                   : g_age == AGE_ADULT ? IT_HOOK : IT_BOOM;
        }
        {
            const char* up = SlotAs(actor, 1);
            const char* c0 = clip0 ? clip0 : SlotClip(actor, 0);
            s.guard = IsPre(as, "ShieldGuard") || IsPre(as, "CrouchGuard") || IsPre(up, "ShieldGuard") ||
                      StrHas(c0, "ShieldGuard") || StrHas(SlotClip(actor, 1), "ShieldGuard");
        }
        PoseLog(actor, as);
        if (MenuOpen()) NowCopy(as, clip0, rule);  // 1.10.49: what plays now, for the menu
        // 1.12.1 after getting up: a ragdoll (SlippingDown) or big hit (DamageL) ends when he leaves Damage* / SlippingDown*
        if (RagdollState(as)) {
            if (!s.ragSeen) s.ragRc = GroupRc(HF_DAMAGE);  // 1.12.76 (step 2): its re-center = the damage group's lines (then its entry)
            s.ragSeen = true; s.gupDone = false;
        }
        // 1.12.9 getupFace: the stand-up starts: his facing to the view shown (forward of qShown; flat: our look)
        if (s.ragSeen && !s.gupDone && IsPre(as, "DamageLStand") && g_tune.getupFace != 0) {
            s.gupDone = true;
            float f0[3] = {0, 0, -1}, fv[3], to = s.look;
            QRot(s.qShown, f0, fv);
            if (sqrtf(fv[0] * fv[0] + fv[2] * fv[2]) > 0.2f) to = atan2f(fv[0], fv[2]);
            float was = atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
            SetFacing(actor, to);
            s.gupYaw = to; s.gupLog = 3;
            FP_LOG("[oot_first_person] getup face %.0f -> %.0f deg", was * 180 / PI, to * 180 / PI);
        } else if (s.gupLog > 0) {  // did the game take the rotation request in this state?
            s.gupLog--;
            float f = atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
            FP_LOG("[oot_first_person] getup face now %.0f (wanted %.0f) as %s", f * 180 / PI, s.gupYaw * 180 / PI, as ? as : "-");
        }
        else if (s.ragSeen && !IsPre(as, "Damage")) { s.ragSeen = false; s.afterRag = true; s.ragEndTick = Ticks(); }
        if (IsAs(as, "Jump") || IsAs(as, "Fall") || IsPre(as, "Land")) s.air = true;  // 1.12.9 landEase
        s.rolling = IsPre(as, "Rolling");
        s.flip = IsPre(as, "BackFlip");
        if (!s.rolling && !s.flip) s.hfCut = s.cutUpright = false;
        if (s.rolling && rule >= 0 && g_tune.rollMode != 0) s.asProf.mode = M_OFF;  // 1.11.1 Keep view: our view stays
        s.asSpecial = TV(V_SHAKE) != 0 && rule >= 0 && s.asProf.mode != M_OFF;
        s.asNeck = s.asSpecial && s.asProf.mode == M_FULL && s.asProf.look != L_FREE;
        s.asLock = s.asNeck && s.asProf.look == L_LOCK;
        // 1.10.8: playing the ocarina the left stick bends notes: not walking (no walk follow, body turn or snap)
        const char* oc = "DemoOcarina";
        int i = 0;
        while (as && oc[i] && as[i] == oc[i]) i++;
        s.ocarina = as && !oc[i] && !as[i];
        s.cut = CutsceneState(as);  // 1.12.16
        // 1.12.138 (user): Steering per action (asProf.steer, only when a rule matched): Auto = HeldState, You steer = never
        // held, Game steers = held. The ranged aimGame part stays
        const u8 steer = s.asRule >= 0 ? s.asProf.steer : static_cast<u8>(ST_AUTO);
        const bool game0 = steer == ST_GAME || (steer == ST_AUTO && HeldState(as, clip0) && !rgLock && !loose);
        s.held = game0 || (s.ranged && g_tune.aimGame != 0);  // aimGame: the game owns his facing
        if (g_tune.log != 0 && s.steerLog != (s.held ? 1 : 0)) {
            FP_LOG("[oot_first_person] steering %s (%s) as %s", s.held ? "game" : "you", steer == ST_YOU ? "you" : steer == ST_GAME ? "game" : "auto", as ? as : "-");
        }
        s.steerLog = s.held ? 1 : 0;
        RideStep(actor, as);  // 1.12.78: on the horse (held, s.moving 0): riding and moving for the walk re-center
        bool fo = (IsPre(as, "LockOn") && !rgLock && !loose) || IsPre(as, "Evt") || IsPre(as, "DemoOpenTreasureBox") || IsPre(as, "DemoGet");
        s.focus = fo;
        s.evt = IsPre(as, "Evt");
        s.crawl = IsAs(as, "CrouchLockOnMove") || IsAs(as, "Crouch") || IsAs(as, "CrouchLockOnMoveEnd");
        CoreClassify(as, rule);  // 1.12.60 phase 14a (read only)
        if (s.ocarina) { s.moving = s.back = false; s.bw = 0; s.turnVel = 0; return; }
        // 1.10.14: held (talk, sign, Z-target, ...): the game owns his facing; the stick turns neither the drawn body
        // (RootTurn) nor his facing (snapTurn, settle)
        if (s.held) { s.moving = s.back = s.settle = false; s.bw = 0; s.turnVel = 0; return; }
    }
    if (!Runs() || !s.lookOk || s.stale > STALE_LIMIT) return;
    float f = atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
    if (s.drawOk && s.settle && !s.moving) {  // stopped while drawn turned: real facing = drawn, in one step
        if (fabsf(Wrap(s.drawYaw - f)) > 0.05f) { SetFacing(actor, s.drawYaw); return; }
    }
    // walking: a big turn is taken at once (snapTurn); the drawn body (RootTurn) doesn't see it, d = D - f absorbs it
    // 1.12.126: also under head motion added in basic movement (AddWalk: walking backwards as without it)
    if (g_tune.snapTurn != 0 && s.moving && (!s.special || AddWalk()) && !s.zl && s.ls > g_tune.moveDead) {
        float w = Wrap(s.look - s.sa), off = Wrap(w - f);
        if (fabsf(off) > g_tune.snapAngle * PI / 180) {
            SetFacing(actor, w);
            if (g_tune.log != 0) FP_LOG("[oot_first_person] snap %u face %.2f walk %.2f off %.0f", s.moves, f, w, off * 180 / PI);
        }
        return;
    }
    // standing: the body follows the view once it is past the neck's reach (headYaw); walking it is the game's
    // 1.12.128 (user: standing with Steady + some head motion, his body stayed put where the neck stops): also under head
    // motion added in basic movement (AddWalk), as the walking body turn since 1.12.126
    if (s.moving || (s.special && !AddWalk()) || s.zl || !FeatOn(FT_BODY)) return;  // menu v2 step 7: Body follows look
    // 1.12.185 (user, Triforce rec 1 2026-11-29: stopping a backward walk his body flicked ~110 deg to the side): right
    // after a walk (wasMoving, or the drawn body still settling onto his facing) the settle above owns his facing; the
    // hard clamp of 1.12.180 saw him ~180 deg off the look (walking backwards) and turned facing and drawn body at once
    if (s.wasMoving || s.settle) return;
    float d = Wrap(s.look - f), lim = g_tune.headYaw * PI / 180, step = 0;  // past the neck's reach
    if (d > lim) step = d - lim;
    else if (d < -lim) step = d + lim;
    // 1.12.180 (user: turning the view fast, the body lagged and he saw past his own shoulder): a hard clamp to the
    // neck's reach, no bodyRate cap; the drawn body takes the same step (RootTurn's revEase ease would lag behind it)
    if (fabsf(step) >= 0.002f) {
        SetFacing(actor, f + step);
        if (s.drawOk) s.drawYaw = Wrap(s.drawYaw + step);
    }
}
