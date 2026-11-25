// sprint.inc (part of main.cpp, included there in this order; 1.12.113, user 2026-11-21): the Sprint binding (Controls).
// The game starts Link's sprint when bit 0x10 of the player's input word [[player+0x50]] is set where Link's update reads
// it (main+0x4ae7a0, tbnz w10, #4) and keeps it going while f_80c225d0 sees it (main+0xc07f40, tbnz w8, #4). These read
// sites were found by hotoni (Sprint-Button); the code is ours. Switch: the two reads' registers get the bit (inline
// hooks, hooks_switch.inc); Hookshot: the bit is set in the word itself for that window (hs_rt.cpp) and taken out again.
// Tap / Double tap: on / off, ending by itself when he does something else than walk / run / jump (a roll, an attack,
// Z-target, swimming, climbing, an item, a cutscene) or stands still after running (1.5 s to start running after it was
// pressed while standing). Hold: sprints while held, in the same actions
constexpr uintptr_t OFF_SPRINT_START = 0x4ae7a0;  // tbnz w10, #4 (Link's update f_804caa80, x19 = the player)
constexpr uintptr_t OFF_SPRINT_KEEP  = 0xc07f40;  // tbnz w8, #4 (f_80c225d0, x19 = the player)
constexpr uintptr_t OFF_VT_LINKPL    = 0x4b4dfc0; // the player object in those two functions
constexpr uintptr_t OFF_CTRL         = 0x4c7e0d0; // [[G]] (vtable OFF_VT_CTRL) +0x470 -> (vtable OFF_VT_CTRLT) +0x18
constexpr uintptr_t OFF_VT_CTRL      = 0x4bdfe68, OFF_VT_CTRLT = 0x4b49698;
constexpr u64 SPRINT_BIT = 0x10;
bool g_sprintOk;
volatile bool g_sprintOn;   // the binding is on (view update: Tap / Double tap toggles, Hold while held)
volatile bool g_sprintAct;  // he sprints now: the binding on and he walks / runs / jumps (Link's update)
bool SprintInit() {
    constexpr Fingerprint SPRINT_FP[] = {
        {0x4aaac4, 0xaa0003f3},  // mov x19, x0 (Link's update: x19 = the player)
        {0x4ae790, 0xf9402a6a},  // ldr x10, [x19, #0x50]
        {0x4ae798, 0xf940014a},  // ldr x10, [x10]
        {OFF_SPRINT_START, 0x37202d8a},
        {0xc0260c, 0xaa0003f3},  // mov x19, x0
        {0xc07f38, 0xf9402a68},  // ldr x8, [x19, #0x50]
        {0xc07f3c, 0x39400108},  // ldrb w8, [x8]
        {OFF_SPRINT_KEEP, 0x372000a8},
    };
    for (auto& f : SPRINT_FP) {
        u32 w = Rd<u32>(Main() + f.off);
        if (w != f.word) {
            FP_LOG("[oot_first_person] sprint: main+0x%lx is %08x, expected %08x: the Sprint binding does nothing", f.off, w, f.word);
            return g_sprintOk = false;
        }
    }
    return g_sprintOk = true;
}
// p is Link's player object and the game controls him (not another target)
bool SprintPlayer(uintptr_t p) {
    if (!p || Rd<uintptr_t>(p) != Main() + OFF_VT_LINKPL) return false;
    uintptr_t g = Rd<uintptr_t>(Main() + OFF_CTRL);
    if (!g || !(g = Rd<uintptr_t>(g)) || Rd<uintptr_t>(g) != Main() + OFF_VT_CTRL) return true;
    uintptr_t t = Rd<uintptr_t>(g + 0x470);
    if (!t || Rd<uintptr_t>(t) != Main() + OFF_VT_CTRLT) return true;
    return Rd<uintptr_t>(t + 0x18) == Rd<uintptr_t>(p + 0x18);
}
bool SprintWant(uintptr_t p) { return g_sprintOk && g_sprintAct && SprintPlayer(p); }
// once per Link update (OnActor, any View): whether he may sprint now; a toggle ends by itself
void SprintStep(uintptr_t actor) {
    static bool ran;
    static int stand;
    const Bind& b = g_bind[B_SPRINT];
    const char* as = BodyState(actor);
    int grp = as ? HfGroup(as) : -1;
    bool runs = as && !IsPre(as, "LockOn") && (grp == HF_MOVE || grp == HF_JUMP), wait = IsPre(as, "Wait");
    if (b.trig != TR_HOLD && g_sprintOn) {
        bool was = g_sprintOn;
        if (!runs) g_sprintOn = false;
        else if (!wait) { ran = true; stand = 0; }
        else if (++stand > (ran ? 4 : 90)) g_sprintOn = false;
        if (was && !g_sprintOn) FP_LOG("[oot_first_person] sprint: off (%s)", as ? as : "-");
    }
    if (!g_sprintOn) { ran = false; stand = 0; }
    g_sprintAct = g_sprintOk && g_sprintOn && runs && !MenuOpen();
}
#ifdef HOOKSHOT
// Hookshot (hs_rt.cpp): the bit set in p's input word while it was clear; returns the word to clear afterwards (0: none)
uintptr_t SprintSet(uintptr_t p) {
    if (!SprintWant(p)) return 0;
    uintptr_t w = Rd<uintptr_t>(p + 0x50);
    if (!w || (Rd<u64>(w) & SPRINT_BIT)) return 0;
    *P<u64>(w) |= SPRINT_BIT;
    return w;
}
void SprintClear(uintptr_t w) { if (w) *P<u64>(w) &= ~SPRINT_BIT; }
#endif
