// clips.inc (part of main.cpp, included there in this order; split 1.12.109): what plays now: an animation slot's
// clip, clip logging, states where the game holds him
// 1.10.45: the clip an AS slot plays (docs/findings/as-names.md "Playing clip", GDB 2026-11-17). Slot element e:
// a = [e+0x40], X = [[a+0x80]] = node instances of the active command (0x20 each); X[0] = root node: +8 index<<16|type,
// +0x10 R (ASB resource), +0x18 node data. Type 3 = clip node, name = pool + [data+4], pool = H + [H+0x3c], H = [R+8]
// ('ASB '). Every pointer is checked against a known-good anchor before it is read: heap ones near Link's actor, ASB
// ones against the slot's AS name N = [e+0x10] (lies in H's string pool). nullptr: no clip node at the root
static bool Near(uintptr_t q, uintptr_t to, uintptr_t span) {
    if (!q || (q & 7) || !to) return false;
    return (q > to ? q - to : to - q) < span;
}
uintptr_t g_clipWhy[4];  // 1.10.46: last rejection of slot 0: step, value, AS name, actor
const char* SlotClip(uintptr_t actor, int k) {
#define CLIP_NO(st, v) do { if (k == 0) { g_clipWhy[0] = st; g_clipWhy[1] = v; } return nullptr; } while (0)
    uintptr_t p = Rd<uintptr_t>(actor + 0x270);
    p = p ? Rd<uintptr_t>(p + 0x40) : 0;
    p = p ? Rd<uintptr_t>(p + 0x18) : 0;
    p = p ? Rd<uintptr_t>(p + 0x18) : 0;
    if (!p || k < 0 || k >= Rd<s32>(p + 0x18) || k >= 16) return nullptr;
    const uintptr_t HEAP = 0x400000000ull, RES = 0x10000000ull, ASB = 0x400000ull;  // 16 GB, 256 MB, 4 MB
    uintptr_t arr = Rd<uintptr_t>(p + 0x20);
    if (!Near(arr, actor, HEAP)) CLIP_NO(1, arr);
    uintptr_t e = Rd<uintptr_t>(arr + 0x48 * k);
    if (!Near(e, actor, HEAP)) CLIP_NO(2, e);
    uintptr_t n = Rd<uintptr_t>(e + 0x10), a = Rd<uintptr_t>(e + 0x40);
    if (k == 0) { g_clipWhy[2] = n; g_clipWhy[3] = actor; }
    if (!n || !Near(a, actor, HEAP)) CLIP_NO(3, a);
    uintptr_t b = Rd<uintptr_t>(a + 0x80);
    if (!Near(b, actor, HEAP) && !Near(b, n, RES)) CLIP_NO(4, b);
    uintptr_t x = Rd<uintptr_t>(b);
    if (!Near(x, actor, HEAP) && !Near(x, n, RES)) CLIP_NO(5, x);
    uintptr_t r = Rd<uintptr_t>(x + 0x10);
    if (!Near(r, n, RES)) CLIP_NO(6, r);
    uintptr_t h = Rd<uintptr_t>(r + 8);
    if (!h || (h & 3) || h > n || n - h >= ASB || Rd<u32>(h) != 0x20425341u) CLIP_NO(7, h);  // 'ASB '
    if ((Rd<u32>(x + 8) & 0xffff) != 3) CLIP_NO(8, Rd<u32>(x + 8));
    uintptr_t nd = Rd<uintptr_t>(x + 0x18);
    if (nd <= h || nd >= n || (nd & 3)) CLIP_NO(9, nd);
    uintptr_t name = h + Rd<u32>(h + 0x3c) + Rd<u32>(nd + 4);
    if (name > n + ASB || name - h >= 2 * ASB) CLIP_NO(10, name);
    for (int i = 0; i < 64; i++) {  // printable, terminated
        char c = Rd<char>(name + i);
        if (!c) return i >= 3 ? P<const char>(name) : nullptr;
        if (c < 32 || c > 126) return nullptr;
    }
    return nullptr;
}
#undef CLIP_NO

// log=1: "clip" line whenever a slot's clip changes (slots 0..8; 0 Lower, 4 Face share one)
void LogClips(uintptr_t actor) {
    static char last[512];
    char line[512];
    int len = 0;
    line[0] = 0;
    for (int k = 0; k < 9; k++) {
        const char* c = SlotClip(actor, k);
        if (!c) continue;
        char m[80];
        snprintf(m, sizeof m, " %d=%.60s", k, c);
        ProbeAdd(line, len, sizeof line, m);
    }
    if (__builtin_strcmp(line, last)) {
        __builtin_memcpy(last, line, sizeof last);
        FP_LOG("[oot_first_person] clip %u%s", s.moves, line);
    }
    static uintptr_t saidWhy;
    if (g_clipWhy[0] && g_clipWhy[0] != saidWhy) {  // each rejection step once
        saidWhy = g_clipWhy[0];
        FP_LOG("[oot_first_person] clip slot 0 rejected at step %lu: %lx (AS name %lx, actor %lx)", g_clipWhy[0], g_clipWhy[1], g_clipWhy[2], g_clipWhy[3]);
    }
}

// body AS names (log=1 "as" lines, 2026-11-15 run) in which the view follows his head: rolls, flips, side hops, the
// spin attack, oot-ragdoll's fall and get-up. Replaces the Spine_1 tilt and spin detectors (late: the tilt passed 60 deg
// mid-roll, the view then caught up in two big steps; they also fired on the title screen)
bool IsAs(const char* as, const char* n) {  // as == n
    if (!as) return false;
    int i = 0;
    while (n[i] && as[i] == n[i]) i++;
    return !n[i] && !as[i];
}

bool IsPre(const char* as, const char* n) {  // as starts with n
    if (!as) return false;
    int i = 0;
    while (n[i] && as[i] == n[i]) i++;
    return !n[i];
}

// 1.12.120: he is a ragdoll (the Ragdoll Button mod's, or a big hit): SlippingDown* or DamageL*, not the get-up
// DamageLStand*. Whatever the action's camera profile says (special or not), his drawn body is the physics' then
bool RagdollState(const char* as) {
    return IsPre(as, "SlippingDown") || (IsPre(as, "DamageL") && !IsPre(as, "DamageLStand"));
}
// ... or getting up from it (DamageLStand*: ~1.3 s, then Move / Wait)
bool RagdollOrGetUp(const char* as) { return RagdollState(as) || IsPre(as, "DamageLStand"); }

// 1.10.13 (user): the walk follow stops only where he can't move freely: held on the spot or turned by the game
// (Z-target, talk / sign, chest / item get, door, shield, spells, ladder, crawl). Walking, jumping, swimming and any
// weapon out (melee or ranged) keep it. Prefixes from docs/findings/as-names.md
// 1.12.138 (user: wiggling the stick while an enemy held him left the glued view off his head): also every grab by an
// enemy (Grab, GrabAway, GrabEd, and GrabMovableObj as before), Eaten, Paralysis and Freeze*: the game turns him there
// 1.12.2 (A15 catalogue pass, docs/findings/state-groups.md): also the draw (WeaponEquip* / WeaponEmpty*, not a *_Run
// clip: the stick turned his drawn body away from the sword), the horse, deaths, block push / pull, ledge jump-ups,
// the slope slide, boots change, fishing with the rod out, and every cutscene state (not one of Link's 471: CATALOGUE)
bool StrHas(const char* a, const char* w);
bool CutsceneState(const char* as);
bool HeldState(const char* as, const char* clip = nullptr) {
    static const char* const PRE[] = {"LockOn", "Evt", "Demo", "Door", "Crouch", "Climb", "Cliff", "Ladder", "HandClamber", "FootClamber", "ShieldGuard", "Guard",
                                      "StartDinFire", "ShootDinFire", "EndDinFire", "StartNayruLove", "ShootNayruLove",
                                      "EndNayruLove", "LiftPut", "LiftThrow",
                                      "WeaponEquip", "WeaponEmpty", "Horse", "RideOn", "Rideon", "DismountHorse", "AimHorse",
                                      "BootsChange", "Dead", "LandDead", "LavaDead", "SandDead", "UnderwaterDead",
                                      "WhirlpoolDead", "Grab", "Eaten", "Paralysis", "Freeze", "PrePushWait", "Push", "Pull", "ClamberJump",
                                      "GroundDownToWall", "Slide", "FishingWait"};
    if (!as) return false;
    if (IsPre(as, "WeaponEquip") && StrHas(clip, "_Run")) return false;  // an item drawn on the run: the walk goes on
    if (CutsceneState(as)) return true;
    for (const char* n : PRE) {
        int i = 0;
        while (n[i] && as[i] == n[i]) i++;
        if (!n[i]) return true;
    }
    return false;
}
