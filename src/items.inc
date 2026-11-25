// items.inc (part of main.cpp, included there in this order; split 1.12.109): arm / item pose while aiming or holding
// (PoseTurn), the shield following the view (ShieldAim)
// bone i's local (parent known): turned by world rotation rw about world point piv, then moved by world offset add.
// The parent's world matrix from the last calc converts both into its space. A second edit in the same update starts
// from the first one's result
void EditBone(BoneEdit& e, uintptr_t lb, int i, int parent, const float rw[9], const float piv[3], const float add[3]) {
    float* loc = P<float>(lb + 0x60 * i + 0x20);
    const float* pw = P<const float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x20) + 0x40 * parent);
    float pm[9], sc = 1;
    for (int c = 0; c < 3; c++) {
        float l = sqrtf(pw[4 * c] * pw[4 * c] + pw[4 * c + 1] * pw[4 * c + 1] + pw[4 * c + 2] * pw[4 * c + 2]);
        if (l < 1e-6f) return;
        if (!c) sc = l;
        for (int k = 0; k < 3; k++) pm[3 * c + k] = pw[4 * c + k] / l;
    }
    if (!e.on || e.bone != i) { __builtin_memcpy(e.orig, loc, 64); e.bone = i; }
    float base[16];
    __builtin_memcpy(base, e.on ? e.set : e.orig, 64);
    float a[9], rl[9], pt[9];
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) pt[3 * c + k] = pm[3 * k + c];  // P^T
    Mul3(rw, pm, a);
    Mul3(pt, a, rl);  // P^T rw P: the world rotation in the parent's space
    float out[16];
    __builtin_memcpy(out, base, 64);
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++)
        out[4 * c + k] = rl[k] * base[4 * c] + rl[3 + k] * base[4 * c + 1] + rl[6 + k] * base[4 * c + 2];
    float tw[3], d[3];
    for (int k = 0; k < 3; k++) tw[k] = pw[12 + k] + pw[k] * base[12] + pw[4 + k] * base[13] + pw[8 + k] * base[14];
    for (int k = 0; k < 3; k++)
        d[k] = piv[k] - tw[k] + add[k] + rw[k] * (tw[0] - piv[0]) + rw[3 + k] * (tw[1] - piv[1]) + rw[6 + k] * (tw[2] - piv[2]);
    for (int k = 0; k < 3; k++) out[12 + k] = base[12 + k] + (pm[3 * k] * d[0] + pm[3 * k + 1] * d[1] + pm[3 * k + 2] * d[2]) / sc;
    __builtin_memcpy(loc, out, 64);
    __builtin_memcpy(e.set, out, 64);
    e.on = true;
}
// bone i's local turned about its own X, Y, Z (deg) and moved along them (cm): the item on its Weapon bone
void EditOwn(BoneEdit& e, uintptr_t lb, int i, const float rot[3], const float sh[3]) {
    float* loc = P<float>(lb + 0x60 * i + 0x20);
    if (!e.on || e.bone != i) { __builtin_memcpy(e.orig, loc, 64); e.bone = i; }
    float base[16];
    __builtin_memcpy(base, e.on ? e.set : e.orig, 64);
    const float ax[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    float rx[9], ry[9], rz[9], t[9], r[9];
    AxisRot(ax[0], rot[0] * PI / 180, rx); AxisRot(ax[1], rot[1] * PI / 180, ry); AxisRot(ax[2], rot[2] * PI / 180, rz);
    Mul3(rx, ry, t); Mul3(t, rz, r);
    float out[16];
    __builtin_memcpy(out, base, 64);
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++)
        out[4 * c + k] = base[k] * r[3 * c] + base[4 + k] * r[3 * c + 1] + base[8 + k] * r[3 * c + 2];  // L * r
    for (int j = 0; j < 3; j++) {
        float l = sqrtf(base[4 * j] * base[4 * j] + base[4 * j + 1] * base[4 * j + 1] + base[4 * j + 2] * base[4 * j + 2]);
        if (l < 1e-6f) continue;
        for (int k = 0; k < 3; k++) out[12 + k] += base[4 * j + k] / l * sh[j] / 100;
    }
    __builtin_memcpy(loc, out, 64);
    __builtin_memcpy(e.set, out, 64);
    e.on = true;
}

// before the skeleton calc, after HeadTurn: arms + item while aiming (aimW), the shield arm's shift while guarding
void PoseTurn(uintptr_t actor) {
    if (s.clavL < 0 || s.clavR < 0 || s.spine < 0 || s.wpnL < 0 || s.wpnR < 0) return;
    uintptr_t lb = Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x18);
    for (BoneEdit& e : g_be) {  // last update's edits off again, unless the animation rewrote them
        if (!e.on) continue;
        float* loc = P<float>(lb + 0x60 * e.bone + 0x20);
        if (!__builtin_memcmp(loc, e.set, 64)) __builtin_memcpy(loc, e.orig, 64);
        e.on = false;
    }
    bool ok = Runs() && s.lookOk && s.stale <= STALE_LIMIT && !s.special;
    s.shW += ((ok && s.guard ? 1.f : 0.f) - s.shW) * 0.2f;
    // 1.12.50 (user: side step / Land_LockOn: the slingshot not where configured until BowCharge; log 1.12.48: special 1
    // in SideStepLand / LockOnTurn): the item and arm pose has its own weight, not tied to the view's head follow
    bool okItem = Runs() && s.lookOk && s.stale <= STALE_LIMIT;
    // 1.12.53 (user: the weapon realigned to its configured spot over a few frames at the aim start, a small jitter): the
    // pose is at full weight from the first update; it only eases out
    float itT = okItem && s.item >= 0 && g_tune.aimGame != 0 && (s.ranged || s.airAim) ? 1.f : 0.f;
    s.itemW = itT >= s.itemW ? itT : s.itemW + (itT - s.itemW) * 0.2f;
    float aw = okItem && s.item >= 0 ? fminf(fmaxf(s.itemW, 0.f), 1.f) : 0.f;
    {
        static u32 pn = 0;
        if (g_tune.log != 0 && (s.ranged || s.airAim || s.item >= 0) && ++pn % 3 == 0)
            FP_LOG("[oot_first_person] itempose as %s up %s item %d rule %d air %d ranged %d special %d aimW %.2f itemW %.2f aw %.2f",
                   s.asName ? s.asName : "-", SlotClip(actor, 1) ? SlotClip(actor, 1) : "-", s.item, s.aimRule, s.airAim, s.ranged, s.special,
                   s.aimW, s.itemW, aw);
    }
    const ItemPose& ip = g_item[SlotNow()][s.item >= 0 ? s.item : 0];  // 1.12.160 (15b): per Link x camera mode
    const ShieldSet& sh = g_shield[SlotNow()];
    float face = s.drawOk ? s.drawYaw : atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
    const float* w = P<const float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x20));
    const float id[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, zero[3] = {0, 0, 0};
    bool any = false;
    bool ipOn = g_tune.itemPose != 0;   // 1.12.70 toggle
    if (aw > 0.001f && (ip.armYaw != 0 || ip.armPitch != 0) && ipOn) {  // both arms about the chest (between the clavicles)
        float rw[9], piv[3];
        WorldRot(face, ip.armYaw * aw * PI / 180, ip.armPitch * aw * PI / 180, rw);
        for (int k = 0; k < 3; k++) piv[k] = (w[16 * s.clavL + 12 + k] + w[16 * s.clavR + 12 + k]) / 2;
        for (int a = 0; a < 2; a++) EditBone(g_be[a], lb, a ? s.clavR : s.clavL, s.spine, rw, piv, zero);
        any = true;
    }
    if (g_tune.shieldPose != 0 && s.shW > 0.001f && (sh.up != 0 || sh.fwd != 0 || sh.side != 0)) {  // shield arm, his drawn frame (side + = right)
        float k = s.shW / 100, add[3];
        float fx = sinf(face), fz = cosf(face), lx = cosf(face), lz = -sinf(face);  // forward, left
        add[0] = (sh.fwd * fx - sh.side * lx) * k; add[1] = sh.up * k; add[2] = (sh.fwd * fz - sh.side * lz) * k;
        EditBone(g_be[1], lb, s.clavR, s.spine, id, zero, add);
        any = true;
    }
    // 1.12.78: the item's own Weapon bone from the table (Weapon_L), never the shield's Weapon_R (was ItemPose.hand)
    if (ipOn && aw > 0.001f && (ip.rx != 0 || ip.ry != 0 || ip.rz != 0 || ip.tx != 0 || ip.ty != 0 || ip.tz != 0)) {
        float rot[3] = {ip.rx * aw, ip.ry * aw, ip.rz * aw}, shf[3] = {ip.tx * aw, ip.ty * aw, ip.tz * aw};
        EditOwn(g_be[2], lb, s.wpnL, rot, shf);
        any = true;
    }
    // 1.12.77 (step 3): a held item that is no aiming item: its hand + item turn / shift whenever he holds it (not while
    // an aiming pose is on). Full at once, eases out with the item it had (as itemW, 1.12.53)
    {
        int hi = okItem && s.heldItem >= 0 && !ITEMS[s.heldItem].aim && aw <= 0.001f ? s.heldItem : -1;
        if (hi >= 0) s.heldPose = static_cast<s8>(hi);
        float hT = hi >= 0 ? 1.f : 0.f;
        s.heldW = hT >= s.heldW ? hT : s.heldW + (hT - s.heldW) * 0.2f;
        if (aw > 0.001f) s.heldW = 0;
        float hw = fminf(fmaxf(s.heldW, 0.f), 1.f);
        if (ipOn && hw > 0.001f && s.heldPose >= 0) {
            const ItemPose& hp = g_item[SlotNow()][s.heldPose];
            if (hp.rx != 0 || hp.ry != 0 || hp.rz != 0 || hp.tx != 0 || hp.ty != 0 || hp.tz != 0) {
                float rot[3] = {hp.rx * hw, hp.ry * hw, hp.rz * hw}, shf[3] = {hp.tx * hw, hp.ty * hw, hp.tz * hw};
                EditOwn(g_be[2], lb, s.wpnL, rot, shf);  // 1.12.78: Weapon_L (ITEMS[].hand), never the shield's Weapon_R
                any = true;
            }
        }
    }
    if (any) *P<u16>(s.model + 0x12) |= 0x100;
}

// his blackboard and float indices (movement update), and the shield aim we hand the game: our view relative to his
// drawn facing, share and limit per direction, eased by speed. Off: the game's own values pass
void ShieldAim(uintptr_t actor) {
    s.bbLink = 0;
    uintptr_t p = Rd<uintptr_t>(actor + 0x270);
    if (!GuestHeapPtr(p)) return;
    uintptr_t x = Rd<uintptr_t>(p + 0x358), q = Rd<uintptr_t>(p + 0x40);
    q = GuestHeapPtr(q) ? Rd<uintptr_t>(q + 0x18) : 0;
    q = GuestHeapPtr(q) ? Rd<uintptr_t>(q + 0x18) : 0;
    uintptr_t bb = GuestHeapPtr(q) ? Rd<uintptr_t>(q + 0x40) : 0;
    if (!GuestHeapPtr(x) || !GuestHeapPtr(bb)) return;
    if (Rd<uintptr_t>(bb) != Main() + OFF_VT_BB) {
        static bool said;
        if (!said) { said = true; FP_LOG("[oot_first_person] blackboard vtable main+%lx, not main+%lx: shield aim off", Rd<uintptr_t>(bb) - Main(), OFF_VT_BB); }
        return;
    }
    s.idxLR = Rd<s32>(x + 0x119c + 4 * 65); s.idxUD = Rd<s32>(x + 0x119c + 4 * 66);
    s.idxPitch = Rd<s32>(x + 0x119c + 4 * 39); s.idxHook = Rd<s32>(x + 0x119c + 4 * 86);
    s.bbLink = bb;
    static u64 last;
    u64 now = Ticks();
    float dt = last ? fminf(static_cast<float>(now - last) / TickFreq(), 0.1f) : 0.f;
    last = now;
    if (!Runs() || !s.lookOk || s.stale > STALE_LIMIT || s.special) { s.shOk = false; return; }
    const ShieldSet& sh = g_shield[SlotNow()];
    float face = s.drawOk ? s.drawYaw : atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
    float rel = Wrap(s.look - face) * 180 / PI, pt = s.pitch * 180 / PI;
    float tx = fminf(fmaxf(rel * sh.shareX, -sh.limR), sh.limL);
    float ty = fminf(fmaxf(pt >= 0 ? pt * sh.shareUp : pt * sh.shareDown, -sh.limDown), sh.limUp);
    if (!s.shOk || sh.speed <= 0) { s.shX = tx; s.shY = ty; s.shOk = true; return; }
    float st = sh.speed * dt;
    s.shX += fminf(fmaxf(tx - s.shX, -st), st);
    s.shY += fminf(fmaxf(ty - s.shY, -st), st);
}
// the game's write of a blackboard float (every blackboard, any thread): Link's two shield ratios replaced by ours
float OnBbFloat(uintptr_t bb, s32 idx, float v) {
    if (!bb || bb != s.bbLink || idx < 0 || (idx != s.idxLR && idx != s.idxUD)) return v;
    bool lr = idx == s.idxLR;
    if (lr) s.gLR = v; else s.gUD = v;
    if (!s.shOk) return v;
    // ratio = angle / 50 deg; LR: the game's yaw (+ left) times -57.3 / limit, so left is negative (findings)
    float r = lr ? -g_tune.shieldSignLR * s.shX / SHIELD_RANGE : g_tune.shieldSignUD * s.shY / SHIELD_RANGE;
    return fminf(fmaxf(r, -1.f), 1.f);
}
// a slot's AS name (slot 1 = Upper: held items, the shield) or null
const char* SlotAs(uintptr_t actor, int k) {
    uintptr_t p = Rd<uintptr_t>(actor + 0x270);
    p = GuestHeapPtr(p) ? Rd<uintptr_t>(p + 0x40) : 0;
    p = GuestHeapPtr(p) ? Rd<uintptr_t>(p + 0x18) : 0;
    p = GuestHeapPtr(p) ? Rd<uintptr_t>(p + 0x18) : 0;
    if (!GuestHeapPtr(p) || k < 0 || k >= Rd<s32>(p + 0x18) || k >= 16) return nullptr;
    uintptr_t arr = Rd<uintptr_t>(p + 0x20);
    uintptr_t e = GuestHeapPtr(arr) ? Rd<uintptr_t>(arr + 0x48 * k) : 0;
    uintptr_t n = GuestHeapPtr(e) ? Rd<uintptr_t>(e + 0x10) : 0;
    if (!n) return nullptr;
    for (int i = 0; i < 64; i++) {
        char c = Rd<char>(n + i);
        if (!c) return i ? P<const char>(n) : nullptr;
        if (c < 32 || c > 126) return nullptr;
    }
    return nullptr;
}
bool StrHas(const char* a, const char* w) {
    if (!a) return false;
    for (; *a; a++) { int i = 0; while (w[i] && a[i] == w[i]) i++; if (!w[i]) return true; }
    return false;
}
// poseLog 1: every 30 movement updates while aiming or guarding (open points 1-4 of the findings)
void PoseLog(uintptr_t actor, const char* as) {
    static u32 n;
    if (g_tune.poseLog == 0 || (s.item < 0 && !s.guard) || ++n % 30) return;
    float lr = 0, ud = 0, pa = 0, hp = 0;
    if (s.bbLink) {
        uintptr_t f = Rd<uintptr_t>(s.bbLink + 0x28);
        u32 cnt = f ? Rd<u32>(f) : 0;
        auto val = [&](s32 i) { return f && i >= 0 && static_cast<u32>(i) < cnt ? Rd<float>(f + 4 + 4 * i) : -999.f; };
        lr = val(s.idxLR); ud = val(s.idxUD); pa = val(s.idxPitch); hp = val(s.idxHook);
    }
    float face = s.drawOk ? s.drawYaw : atan2f(Rd<float>(actor + 0x330), Rd<float>(actor + 0x348));
    FP_LOG("[oot_first_person] pose as %s up %s item %d guard %d | bb LR %.3f UD %.3f (game %.3f %.3f, ours %.1f %.1f deg) pitchAngle %.2f hookPitch %.2f idx %d %d %d %d | view rel %.1f pitch %.1f pcam yaw %.1f pit %.1f",
           as ? as : "-", SlotAs(actor, 1) ? SlotAs(actor, 1) : "-", s.item, s.guard, lr, ud, s.gLR, s.gUD, s.shX, s.shY, pa, hp,
           s.idxLR, s.idxUD, s.idxPitch, s.idxHook, Wrap(s.look - face) * 180 / PI, s.pitch * 180 / PI,
           s.pcam ? Rd<float>(s.pcam + 0x1a4) : 0.f, s.pcam ? Rd<float>(s.pcam + 0x18c) : 0.f);
    if (!s.model || s.wpnL < 0 || s.wpnR < 0) return;
    float r[3], wl[3], wr[3], xl[3], xr[3], yl[3], yr[3];
    BoneWorld(s.root, r); BoneWorld(s.wpnL, wl, xl, yl); BoneWorld(s.wpnR, wr, xr, yr);
    FP_LOG("[oot_first_person] pose bones weapon L %.2f %.2f %.2f (x %.2f %.2f %.2f y %.2f %.2f %.2f) R %.2f %.2f %.2f (x %.2f %.2f %.2f y %.2f %.2f %.2f) from root",
           wl[0] - r[0], wl[1] - r[1], wl[2] - r[2], xl[0], xl[1], xl[2], yl[0], yl[1], yl[2],
           wr[0] - r[0], wr[1] - r[1], wr[2] - r[2], xr[0], xr[1], xr[2], yr[0], yr[1], yr[2]);
}
