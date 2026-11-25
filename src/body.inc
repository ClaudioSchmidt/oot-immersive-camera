// body.inc (part of main.cpp, included there in this order; split 1.12.109): his drawn body turned to the view / walk
// direction (RootTurn), the skeleton calc hooks (OnCalc, OnPostCalc)
// 1.12.138: the root turn's write (the normal path and the eased release share it): the local turned by D - f, as above
void RootWrite(float* rl, float face) {
    float d = Wrap(s.drawYaw - face);
    g_tr.rootD = d;
    // 1.10.80 rootHold: turn the local so its x axis lands on D + rootK in the world: model yaw from the last skeleton
    // calc, moved by his facing's step since (the game's flips turn the model with him)
    float turn = d;
    if (g_tune.rootHold != 0 && s.mdlOk) {
        float mdl = Wrap(s.mdlYaw + Wrap(face - s.mdlFace) + g_tune.holdLead * s.faceStep);  // 1.10.86 holdLead
        turn = Wrap(s.drawYaw + g_tune.rootK * PI / 180 - mdl - s.rootAnim);
    } else if (fabsf(d) < 0.01f) { s.drawYaw = face; return; }
    float c = cosf(turn), sn = sinf(turn);
    __builtin_memcpy(s.rootOrig, rl, 64);
    for (int col = 0; col < 4; col++) {  // Ry(d) * local: rotation columns and translation
        float x = rl[4 * col], z = rl[4 * col + 2];
        s.rootNew[4 * col] = c * x + sn * z;
        s.rootNew[4 * col + 1] = rl[4 * col + 1];
        s.rootNew[4 * col + 2] = -sn * x + c * z;
        s.rootNew[4 * col + 3] = rl[4 * col + 3];
    }
    __builtin_memcpy(rl, s.rootNew, 64);
    *P<u16>(s.model + 0x12) |= 0x100;
    s.rootSet = true;
    if (g_tune.log != 0 && s.moves % 10 == 0) FP_LOG("[oot_first_person] rev face %.2f drawn %.2f look %.2f", face, s.drawYaw, s.look);
}

// one drawn-body rule: Skl_Root's local (model space, no parent) is turned about model up by D - f, so he is drawn
// facing our drawn yaw D whatever the game does with his real facing f (eased turns, the skid turn's snap). D eases
// (revEase) toward a target from our own inputs only, capped at bodyRate per update:
//   walking: the walk direction (view yaw - stick angle), turned toward the view by bw * 180 deg (backwards = facing
//   the view); ZL: his facing (the game's targeting); standing: his facing, or held after a stop (settle: ActorHook
//   turns his real facing to it). Special (rolls, flips, ragdoll, spin): the animation as it is.
// As in HeadTurn: if the animation didn't rewrite the local, start from the saved original.
void RootTurnCore(uintptr_t actor) {
    g_tr.rootD = 0;
    s.tgtOk = false;
    s.rootAnim = 999.f;
    if (s.root < 0) return;
    float* rl = P<float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x18) + 0x60 * s.root + 0x20);
    if (s.rootSet) {
        if (!__builtin_memcmp(rl, s.rootNew, 64)) __builtin_memcpy(rl, s.rootOrig, 64);
        s.rootSet = false;
    }
    s.rootAnim = atan2f(rl[0], rl[2]);
    float face = atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
    s.faceStep = s.faceOk ? Wrap(face - s.faceLast) : 0.f;   // 1.10.86 holdLead
    s.faceLast = face; s.faceOk = true;
    // 1.10.36: neck groups (ladder, ledge) from this movement update on: s.special is set one view later, and in between
    // heldDelay held the drawn body against the game's 180 deg turn onto the ladder
    // 1.11.2: a roll / flip whose head follow the chest cut keeps the animation's own body to its end
    // menu v2 step 7: runs for Body follows look or Walk backwards (body off: the walk axis only, not pulled to the view)
    bool body = FeatOn(FT_BODY), back = FeatOn(FT_BACK);
    // 1.12.120 (user, open item 11: ragdolled, the move stick turned his body on the spot about up): not while he is a
    // ragdoll. SlippingDown is a roll rule; with its camera set to normal it was no special and the walk rule (s.moving
    // from his drifting position and the stick) turned the drawn root under the physics body. Nor while he gets up
    // (user, rec 2: wait until he stands)
    // 1.12.126 (user: Stand, walk, run on Steady + some head motion, he no longer walked backwards but turned to the walk
    // direction): head motion added in basic movement keeps the drawn body turn (Special reads his head against the drawn
    // root, g_tr.rootD); other head follow (rolls, glued) still plays the animation's own body
    // 1.12.138 (user: the body snapped when a glued action began): when only the action taking over stops the walk rule,
    // the drawn body's offset from his facing eases out over the action's Glide in instead of dropping in one update
    bool base = Runs() && s.lookOk && s.stale <= STALE_LIMIT && !RagdollOrGetUp(s.asName) && (body || back || s.talkHold);
    bool want = base && (!s.special || AddWalk()) && !s.asNeck && !((s.rolling || s.flip) && s.hfCut);
    if (want) s.rEase = false;
    else if (base && s.drawOk) {
        u64 now = Ticks();
        if (!s.rEase) {
            s.rEaseD0 = Wrap(s.drawYaw - face); s.rEaseTick = now; s.rEase = fabsf(s.rEaseD0) >= 0.01f;
        }
        float in = fmaxf(s.asRule >= 0 ? s.asProf.in : 0.f, 0.01f);
        float t = static_cast<float>(now - s.rEaseTick) / static_cast<float>(TickFreq()) / in;
        float p = s.rEase ? GlideP(t, s.asProf.gS, s.asProf.gE) : 1.f;
        float d = s.rEaseD0 * (1 - p);
        if (!s.rEase || t >= 1 || fabsf(d) < 0.01f) { s.rEase = false; s.drawOk = s.settle = false; return; }
        s.drawYaw = Wrap(face + d);
        s.settle = false; s.tgtOk = false; s.drawVel = 0;
        RootWrite(rl, face);
        return;
    }
    else s.rEase = false;
    if (!want) { s.drawOk = s.settle = false; return; }
    if (!s.drawOk) {
        s.drawYaw = face; s.drawOk = true;
        s.landTick = s.air && s.moving ? Ticks() : 0;  // 1.12.9 landEase: back from the air while walking
    }
    s.air = false;
    if (s.moving) s.settle = false;  // settle starts only at the stop (the standing body turn lags the drawn too)
    else if (s.held) s.settle = false;  // the game turns him (Z-target, talk): no drawn body held off his facing
    else if (s.wasMoving && fabsf(Wrap(s.drawYaw - face)) > 0.5f) s.settle = true;
    else if (fabsf(Wrap(s.drawYaw - face)) < 0.05f) s.settle = false;
    bool walkStart = s.moving && !s.wasMoving;
    if (walkStart) s.walkTick = Ticks();  // 1.11.1 walkEase
    s.wasMoving = s.moving;
    float target = face;
    // 1.12.53: aiming in the air (hop / jump with the aim clip in hand) the game turns his facing toward the hop (~150
    // deg); the drawn body stays on the aim (our view's yaw = the game's aim yaw)
    if (s.airAim && g_tune.aimHopHold != 0) target = s.look;
    if (s.held && !s.wasHeld) s.heldTick = Ticks();
    s.wasHeld = s.held;
    if (s.held && !s.ranged && static_cast<float>(Ticks() - s.heldTick) / TickFreq() < g_tune.heldDelay) target = s.drawYaw;
    if (!s.moving || s.zl) { s.alW = 0; s.alTick = 0; }  // 1.12.35 walkAlign: a new walk starts from the walk rule
    // 1.12.52 (user: aiming in the air, his body turned toward the left stick while the view stayed): with the item's aim
    // clip in his hand in the air, the drawn body stays on his facing (the aim) instead of the walk rule
    if (s.moving && !s.zl && !s.airAim) {  // (1.12.53: airAim keeps the target above)
        {   // 1.12.1: on the walk axis within the neck's reach, a timed swing at the side
            float a = fabsf(s.sa) * 180 / PI, h = fminf(fmaxf(g_tune.bodyHyst, 0.f), 45.f);
            u64 now = Ticks();
            bool start = !s.bodyTick || static_cast<float>(now - s.bodyTick) / TickFreq() > 0.25f || walkStart;
            float bf = fminf(fmaxf(g_tune.backFrom, 90.f), 170.f);  // 1.12.88: Backwards from
            if (start) s.walkBack = a > bf;
            else if (a > bf) s.walkBack = true;
            else if (a < bf - h) s.walkBack = false;
            // menu v2 step 7: Walk backwards off = the back half takes the walk direction (he turns and runs); Body
            // follows look off = no limit from the view (the body on the walk axis)
            bool rev = s.walkBack && back;
            float cap = body && (rev || !s.walkBack) ? fminf(fmaxf(g_tune.bodyPeak, 0.f), 90.f) * PI / 180 : PI;
            float off = rev ? Wrap(s.sa + PI) : s.sa;
            off = fminf(fmaxf(off, -cap), cap);
            float dt = start ? 0.f : static_cast<float>(now - s.bodyTick) / TickFreq(), mx = fmaxf(g_tune.bodySwing, 1.f) * PI / 180 * dt;
            s.bodyOff = start ? off : s.bodyOff + fminf(fmaxf(off - s.bodyOff, -mx), mx);
            s.bodyTick = now;
            target = Wrap(s.look - s.bodyOff);
        }
        {   // 1.12.35 walkAlign: during the walk re-center the drawn body eases onto the view
            u64 now = Ticks();
            float dt = s.alTick ? static_cast<float>(now - s.alTick) / TickFreq() : 0.f;
            s.alTick = now;
            float step = dt / fmaxf(g_tune.walkAlignEase, 0.05f);
            bool on = body && g_tune.walkAlign != 0 && s.walkRc && !s.riding;  // 1.12.137 (user): not on the horse
            s.alW = fminf(fmaxf(s.alW + (on ? step : -step), 0.f), 1.f);
            if (s.alW > 0) {
                float e = s.alW * s.alW * (3 - 2 * s.alW);
                target = Wrap(target + Wrap(s.look - target) * e);
            }
        }
        if (body && g_tune.walkEase > 0 && s.walkTick) {  // a walk start: from the view's direction to the walk direction
            float w = fminf(static_cast<float>(Ticks() - s.walkTick) / TickFreq() / g_tune.walkEase, 1.f);
            w = w * w * (3 - 2 * w);
            target = Wrap(s.look + Wrap(target - s.look) * w);
        }
    }
    else if (!s.moving && s.settle) target = s.drawYaw;
    if (s.landTick && s.moving && g_tune.landEase > 0) {  // 1.12.9: from his landing facing to the walk rule
        float w = static_cast<float>(Ticks() - s.landTick) / TickFreq() / g_tune.landEase;
        if (w >= 1) s.landTick = 0;
        else { w = w * w * (3 - 2 * w); target = Wrap(face + Wrap(target - face) * w); }
    } else s.landTick = 0;
    float rate = g_tune.bodyRate * PI / 180;
    {   // 1.12.88 (user: walking, the body matched a mouse turn at once): Body follow time (bodyLag) = a critically damped
        // spring toward the target (soft start and end, ~bodyLag s to arrive), in steps of at most half its rate
        static u64 lagTick = 0;
        u64 ln = Ticks();
        float ldt = lagTick ? fminf(static_cast<float>(ln - lagTick) / static_cast<float>(TickFreq()), 0.1f) : 0.f;
        lagTick = ln;
        if (s.moving && g_tune.bodyLag > 0.01f && ldt > 0) {
            float om = 4.f / g_tune.bodyLag, err = Wrap(target - s.drawYaw);
            int n = static_cast<int>(om * ldt / 0.5f) + 1;
            float h = ldt / n, mv = 0;
            for (int i = 0; i < n; i++) { s.drawVel += (om * om * (err - mv) - 2 * om * s.drawVel) * h; mv += s.drawVel * h; }
            s.drawYaw = Wrap(s.drawYaw + fminf(fmaxf(mv, -rate), rate));
        } else {
            s.drawVel = 0;
            s.drawYaw = Wrap(s.drawYaw + fminf(fmaxf(Wrap(target - s.drawYaw) * g_tune.revEase, -rate), rate));
        }
    }
    if (s.talkHold) s.drawYaw = s.talkHoldYaw;  // 1.12.93: shop talk, the body stays as it stood
    s.tgtYaw = s.talkHold ? s.drawYaw : target; s.tgtOk = true;  // 1.12.107: for HeadTurn's Past the neck
    RootWrite(rl, face);
}

// menu v2 step 6: his head drawn while the camera is behind him (View Third person), hidden from Head disappears at of
// the glide to his eyes
bool TpShow() { return s.tpW > 0 && s.tpW >= 1 - g_view.headHide; }

// 1.12.138 (log only): the drawn body's offset from his facing moved by more than 10 deg in one update
void RootTurn(uintptr_t actor) {
    RootTurnCore(actor);
    if (g_tune.log != 0 && fabsf(Wrap(g_tr.rootD - s.rootDLast)) > 10 * PI / 180)
        FP_LOG("[oot_first_person] body jump %.1f deg (drawn offset %.1f -> %.1f) as %s special %d", Wrap(g_tr.rootD - s.rootDLast) * 180 / PI,
               s.rootDLast * 180 / PI, g_tr.rootD * 180 / PI, s.asName ? s.asName : "-", s.special);
    s.rootDLast = g_tr.rootD;
}

void OnCalc(uintptr_t actor) {
    if (actor != s.link || !IsLink(actor)) return;
    UpdateModel(actor);
    if (!s.model || s.head < 0) return;
    bool show = TpShow();  // 1.10.57 watch from behind: head, face and head item drawn (menu v2 step 6: View Third person)
    bool fpShown = s.camW > g_view.headHide || s.camW >= 1;  // 1.10.63 / 1.10.65: head hidden past head_hide of the switch
    bool want = fpShown && g_tune.hideHead != 0 && s.stale <= STALE_LIMIT && !show;
    RootTurn(actor);
    HeadTurn(actor);
    PoseTurn(actor);  // 1.10.77
    if (s.on) Trace('C');
    if (want) { SetHeadScale(HIDE_SCALE); s.scaled = true; }
    else if (s.scaled) { SetHeadScale(1.0f); s.scaled = false; }
    bool hideParts = !show || g_tune.watchHide != 0;  // 1.12.5: watching from behind, the Debug tab's tick decides
    ShapeShadow(s.shBody, fpShown && s.stale <= STALE_LIMIT && hideParts);
    ArmorShapes(fpShown && s.stale <= STALE_LIMIT && hideParts);  // 1.12.32
    HeadItem(fpShown && s.stale <= STALE_LIMIT && hideParts);
}

// 1.12.11 log=5: in a cutscene state, one "cut" row per movement update after the skeleton calc (our edits included):
// bone world positions minus his physics position (+0x31c) in cm, in his real facing's frame (x left, y up, z forward);
// Spine_2 / Head y axis yaw (vs his facing) and pitch; our view and head turn; which of our writes ran
void CutLog() {
    if (g_tune.log != 5 || !s.link || !s.model || s.root < 0) return;
    const char* as = BodyState(s.link);
    if (!CutsceneState(as)) return;
    static uintptr_t mdl;
    static int bone[9];
    static const char* const names[9] = {"Skl_Root", "Spine_1", "Spine_2", "Neck", "Head", "Wrist_L", "Wrist_R", "Weapon_L", "Weapon_R"};
    if (mdl != s.model) { mdl = s.model; for (int i = 0; i < 9; i++) bone[i] = FindBone(s.model, names[i]); }
    float pos[3];
    for (int k = 0; k < 3; k++) pos[k] = Rd<float>(s.link + 0x31c + 4 * k);
    float f = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)), c = cosf(f), sn = sinf(f);
    char line[640];
    int n = snprintf(line, sizeof line, "[oot_first_person] cut u%u %s face %.1f pos %.3f %.3f %.3f look %.1f pitch %.1f hy %.1f hp %.1f hs %d hf %d rd %.1f rs %d |",
                     s.moves, as ? as : "-", f * 180 / PI, pos[0], pos[1], pos[2], Wrap(s.look - f) * 180 / PI, s.pitch * 180 / PI,
                     s.hy * 180 / PI, s.hp * 180 / PI, s.hStat, s.hfLeft, g_tr.rootD * 180 / PI, s.rootSet ? 1 : 0);
    for (int i = 0; i < 9 && n > 0 && n < (int)sizeof line - 40; i++) {
        if (bone[i] < 0) { n += snprintf(line + n, sizeof line - n, " -"); continue; }
        float p[3], ax[3], ay[3];
        BoneWorld(bone[i], p, ax, ay);
        float d[3] = {p[0] - pos[0], p[1] - pos[1], p[2] - pos[2]};
        float x = c * d[0] - sn * d[2], z = sn * d[0] + c * d[2];   // left (as PoseTurn), forward
        n += snprintf(line + n, sizeof line - n, " %.1f %.1f %.1f", x * 100, d[1] * 100, z * 100);
        if (i == 2 || i == 4) {   // Spine_2, Head: y axis yaw vs his facing, pitch
            float yw = fabsf(ay[1]) < 0.99f ? Wrap(atan2f(ay[0], ay[2]) - f) * 180 / PI : 999.f;
            n += snprintf(line + n, sizeof line - n, " y%.1f p%.1f", yw, asinf(fminf(fmaxf(ay[1], -1.f), 1.f)) * 180 / PI);
        }
    }
    FP_LOG("%s", line);
}

// right after the skeleton calc: head physics bones shrunk into the (hidden) head
void OnPostCalc(uintptr_t x19) {
    // 1.12.54 log=1 (user: during side hops / air aims the slingshot sits in the animation's own spot, our item pose
    // shows only on the ground; log aim-rec4: aw 1 throughout): did our arm / item edits survive until this calc, and
    // where are the weapon bones (cm from his position, his facing's frame)
    if (x19 == s.link && s.model && g_tune.log != 0 && s.item >= 0 && s.wpnL >= 0 && s.wpnR >= 0) {
        static u32 pc = 0;
        if (++pc % 3 == 0) {
            uintptr_t lb = Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x18);
            int on = 0, kept = 0;
            for (auto& e : g_be) if (e.on) { on++; if (!__builtin_memcmp(P<float>(lb + 0x60 * e.bone + 0x20), e.set, 64)) kept++; }
            float pl[3], pr[3], pos[3];
            BoneWorld(s.wpnL, pl); BoneWorld(s.wpnR, pr);
            for (int k = 0; k < 3; k++) pos[k] = Rd<float>(s.link + 0x31c + 4 * k);
            float f = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348)), c = cosf(f), sn = sinf(f);
            auto lx = [&](const float* q) { float dx = q[0] - pos[0], dz = q[2] - pos[2]; return (c * dx - sn * dz) * 100; };
            auto lz = [&](const float* q) { float dx = q[0] - pos[0], dz = q[2] - pos[2]; return (sn * dx + c * dz) * 100; };
            FP_LOG("[oot_first_person] itempost as %s c0 %s c1 %s edits %d kept %d wpnL %.1f %.1f %.1f wpnR %.1f %.1f %.1f draw %.1f face %.1f",
                   s.asName ? s.asName : "-", SlotClip(x19, 0) ? SlotClip(x19, 0) : "-", SlotClip(x19, 1) ? SlotClip(x19, 1) : "-", on, kept,
                   lx(pl), (pl[1] - pos[1]) * 100, lz(pl), lx(pr), (pr[1] - pos[1]) * 100, lz(pr), s.drawYaw * 180 / PI, f * 180 / PI);
        }
    }
    // 1.10.80 rootHold: the model's yaw = root world x yaw - the local x yaw it was calculated from
    if (x19 == s.link && s.model && s.root >= 0) {
        float p[3], ax[3];
        BoneWorld(s.root, p, ax);
        const float* rl = P<const float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x18) + 0x60 * s.root + 0x20);
        if (fabsf(ax[1]) < 0.8f && fabsf(rl[1]) < 0.8f) {
            s.mdlYaw = Wrap(atan2f(ax[0], ax[2]) - atan2f(rl[0], rl[2]));
            s.mdlFace = atan2f(Rd<float>(s.link + 0x330), Rd<float>(s.link + 0x348));
            s.mdlOk = true;
        }
        // menu v2 step 6 (A1, log=1): stick back, every 10th update: his root's world yaw after the calc (minus rootK) vs
        // the drawn yaw RootTurn aimed for, with the third person state. root = drawn: our turn reached the picture
        if (g_tune.log != 0 && s.on && s.back && s.moves % 10 == 5)
            FP_LOG("[oot_first_person] tpback view %s tp %.2f game_eye %d walkback %d off %.0f face %.0f drawn %.0f look %.0f root %.0f set %d sp %d neck %d held %d as %s",
                   FM_WORD[g_fpMode], s.tpW, g_tune.tpActorEye != 0, s.walkBack, s.bodyOff * 180 / PI, s.mdlFace * 180 / PI,
                   s.drawYaw * 180 / PI, s.look * 180 / PI, fabsf(ax[1]) < 0.8f ? Wrap(atan2f(ax[0], ax[2]) - g_tune.rootK * PI / 180) * 180 / PI : 999.f,
                   s.rootSet, s.special, s.asNeck, s.held, s.asName ? s.asName : "-");
    }
    if (x19 == s.link && s.model && s.head >= 0 && s.root >= 0 && s.chainN < 0) FindChain();  // 1.10.83
    if (x19 == s.link && s.model && s.on) Trace('P');
    if (x19 == s.link) CutLog();   // 1.12.11 log=5
    if (!(s.camW > g_view.headHide || s.camW >= 1) || s.stale > STALE_LIMIT || g_tune.hideHair == 0 || TpShow() || x19 != s.link || !s.model || s.head < 0) return;
    float* w = P<float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x20));
    if (!w) return;
    const float* h = w + 16 * s.head;
    for (int i = 0; i < s.hairCount; i++) {
        if (!s.scaled && !s.hairFront[i]) continue;
        float* m = w + 16 * s.hair[i];
        for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) m[4 * c + k] *= HIDE_SCALE;
        for (int k = 0; k < 3; k++) m[12 + k] = h[12 + k];
    }
}
