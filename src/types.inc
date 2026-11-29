// types.inc (part of main.cpp, included there in this order; split 1.12.109): editable action types, default settings,
// which rule / profile / re-center lines apply to what plays
// ---- Phase B: the type table ----
void TypeDefaults(int t) { for (int a = 0; a < SLOT_N; a++) { g_grp[a][t] = DefaultProf(t); GroupRcReset(a, t); } }
// the built-in sorting: the 24 built-ins as they come, no added types, no moves
void TypesReset() {
    for (int t = 0; t < TY_MAX; t++) {
        TypeDef& d = g_ty[t];
        if (t >= HF_COUNT && d.key[0]) g_exit &= ~(1ull << t);                         // an added type's end tick goes with it
        if (t < HF_COUNT && d.removed) g_exit |= EXIT_DEF & TypeExitBits(t);           // a removed one comes back with its default
        StrCopy(d.key, t < HF_COUNT ? HF_GROUP[t] : nullptr, sizeof d.key);
        d.name[0] = 0; d.removed = false;
    }
    for (auto& r : g_ruleTy) r = -1;
    int n = g_memN;
    for (int i = 0; i < n; i++) g_mem[i].type = -1;
}
// an added type with this key (a word) and shown name; -1: no free slot or the key is taken
int TypeAddKey(const char* key, int kl, const char* name, int nl) {
    if (kl <= 0 || kl >= static_cast<int>(sizeof g_ty[0].key) || TypeByKey(key, kl) >= 0) return -1;
    for (int t = HF_COUNT; t < TY_MAX; t++) {
        TypeDef& d = g_ty[t];
        if (d.key[0]) continue;
        for (int i = 0; i < kl; i++) d.key[i] = key[i];
        d.key[kl] = 0;
        int n = nl < static_cast<int>(sizeof d.name) ? nl : static_cast<int>(sizeof d.name) - 1;
        for (int i = 0; i < n; i++) d.name[i] = name[i];
        d.name[n] = 0;
        d.removed = false;
        g_exit &= ~(1ull << t);
        TypeDefaults(t);
        return t;
    }
    return -1;
}
void DefaultSettings() {
    TypesReset();  // Phase B: the built-in sorting
    for (int a = 0; a < SLOT_N; a++) {  // 1.12.153: both camera modes
        for (int g = 0; g < TY_MAX; g++) { g_grp[a][g] = DefaultProf(g); GroupRcReset(a, g); }
        for (auto& r : g_act[a]) { r.mask = 0; r.rcMask = 0; }
        g_all[a] = Prof{}; g_allMask[a] = 0; g_allRc[a] = RC_EDEF; g_allRcMask[a] = 0;  // 1.12.113
    }
    int n = g_memN;
    for (int i = 0; i < n; i++) for (int a = 0; a < SLOT_N; a++) g_mem[i].mask[a] = g_mem[i].rcMask[a] = 0;
    static bool seeded;
    if (!seeded) {
        seeded = true;
        for (const CatPair& c : CATALOGUE) {
            int g = HfGroup(c.state, c.clip);
            if (g < 0) continue;
            if (c.clip) MemberGet(K_CLIP, c.clip, c.state, g);
            else MemberGet(K_STATE, c.state, nullptr, g);
        }
        // 1.12.73 (user: cutscenes listed from the start): group HF_CUT set directly (no HfGroup: a name like Evt* must not
        // land elsewhere). A clip shared by several states keeps the first state as parent.
        for (const CutPair& c : CUTSCENES) {
            int mi = c.clip ? MemberGet(K_CLIP, c.clip, c.state, HF_CUT) : MemberGet(K_STATE, c.state, nullptr, HF_CUT);
            if (mi >= 0) g_mem[mi].ages |= c.ages;  // 1.12.76 (user): the age(s) it belongs to (generated)
        }
    }
}

// rule of his body state now, -1 none (the clip is read only for rules that name one)
int HfRule(const char* as, uintptr_t actor) {
    if (!as) return -1;
    for (int r = 0; r < HF_RULES; r++) {
        const HfName& h = HF_NAMES[r];
        int i = 0;
        while (h.n[i] && as[i] == h.n[i]) i++;
        if (h.n[i] || (h.exact && as[i]) || !CatchOk(h, as)) continue;
        if (h.clip) {
            const char* c = SlotClip(actor, 0);
            int k = 0;
            while (c && h.clip[k] && c[k] == h.clip[k]) k++;
            if (!c || h.clip[k]) continue;
        }
        return r;
    }
    return -1;
}
// group by name (and clip, if known): a clip rule needs its clip; without one, the state's plain rule. Ranged-only
// rules (LockOn*) place nothing: those states are Z-target too
// Phase B: the rule itself (-1 none)
int RuleOf(const char* as, const char* clip) {
    for (int r = 0; r < HF_RULES; r++) {
        const HfName& h = HF_NAMES[r];
        if (h.ranged || (h.clip && !IsPre(clip, h.clip))) continue;
        int i = 0;
        while (as && h.n[i] && as[i] == h.n[i]) i++;
        if (as && !h.n[i] && (!h.exact || !as[i]) && CatchOk(h, as)) return r;
    }
    return -1;
}
int HfGroup(const char* as, const char* clip) { int r = RuleOf(as, clip); return r >= 0 ? HF_NAMES[r].group : -1; }
void ApplyMask(Prof& p, const Prof& o, u32 mask) {
    for (int f = 0; f < PF_COUNT; f++)
        if (mask & (1u << f)) {
            u8 n = PFIELDS[f].kind ? 1 : 4;
            __builtin_memcpy(reinterpret_cast<u8*>(&p) + PFIELDS[f].off, reinterpret_cast<const u8*>(&o) + PFIELDS[f].off, n);
        }
}
// ---- 1.12.153 (user): action settings per camera mode: one slot's data against another's ----
// f(Prof*, u32* mask (null: a group, every line), RcProf*, u8* rcMask) for every entry of slot a, the same order for
// every slot (members up to n)
template <class F> void SlotEach(int a, int n, F f) {
    f(&g_all[a], &g_allMask[a], &g_allRc[a], &g_allRcMask[a]);
    for (int g = 0; g < TY_MAX; g++) f(&g_grp[a][g], static_cast<u32*>(nullptr), &g_grpRc[a][g], &g_grpRcMask[a][g]);
    for (int r = 0; r < HF_RULES; r++) f(&g_act[a][r].p, &g_act[a][r].mask, &g_act[a][r].rc, &g_act[a][r].rcMask);
    for (int i = 0; i < n; i++) f(&g_mem[i].p[a], &g_mem[i].mask[a], &g_mem[i].rc[a], &g_mem[i].rcMask[a]);
}
constexpr int SLOT_ENT = 1 + TY_MAX + HF_RULES + MEMBERS_MAX;
struct SlotRec { Prof p; u32 m; RcProf r; u8 rm; };
bool PfEq(const Prof& x, const Prof& y, int f) {
    return !__builtin_memcmp(reinterpret_cast<const u8*>(&x) + PFIELDS[f].off, reinterpret_cast<const u8*>(&y) + PFIELDS[f].off, PFIELDS[f].kind ? 1 : 4);
}
// an entry's lines equal (only the lines set count; mask null = every line)
bool RecEq(const Prof& p, const u32* m, const RcProf& r, u8 rm, const Prof& p2, const u32* m2, const RcProf& r2, u8 rm2) {
    u32 a = m ? *m : (1u << PF_COUNT) - 1, b = m2 ? *m2 : (1u << PF_COUNT) - 1;
    if (a != b || rm != rm2) return false;
    for (int f = 0; f < PF_COUNT; f++) if ((a >> f & 1) && !PfEq(p, p2, f)) return false;
    for (int i = 0; i < RE_N; i++) if ((rm >> i & 1) && RcF(r)[i] != RcF(r2)[i]) return false;
    return true;
}
// slot a's data as slot b's (every entry)
bool SlotSame(int a, int b) {
    // 1.12.168: plain zeroed bytes, not "static SlotRec rb[]": SlotRec has default values, so that static needed a
    // first-use guard (__cxa_guard_acquire), which never returns in the Switch module's start (the game hung at
    // "Almost ready", the first settings hash). PC was not affected
    alignas(SlotRec) static unsigned char rbMem[sizeof(SlotRec) * SLOT_ENT];
    SlotRec* rb = reinterpret_cast<SlotRec*>(rbMem);
    int n = g_memN, k = 0;
    SlotEach(b, n, [&](Prof* p, u32* m, RcProf* r, u8* rm) { rb[k++] = SlotRec{*p, m ? *m : (1u << PF_COUNT) - 1, *r, *rm}; });
    bool same = true; k = 0;
    SlotEach(a, n, [&](Prof* p, u32* m, RcProf* r, u8* rm) {
        const SlotRec& o = rb[k++];
        if (same && !RecEq(*p, m, *r, *rm, o.p, &o.m, o.r, o.rm)) same = false;
    });
    return same;
}
// slot to := slot from (every entry)
void SlotCopy(int from, int to) {
    int n = g_memN;
    for (int i = 0; i < n; i++) { g_mem[i].p[to] = g_mem[i].p[from]; g_mem[i].mask[to] = g_mem[i].mask[from]; g_mem[i].rc[to] = g_mem[i].rc[from]; g_mem[i].rcMask[to] = g_mem[i].rcMask[from]; }
    for (int g = 0; g < TY_MAX; g++) { g_grp[to][g] = g_grp[from][g]; g_grpRc[to][g] = g_grpRc[from][g]; g_grpRcMask[to][g] = g_grpRcMask[from][g]; }
    for (int r = 0; r < HF_RULES; r++) g_act[to][r] = g_act[from][r];
    g_all[to] = g_all[from]; g_allMask[to] = g_allMask[from]; g_allRc[to] = g_allRc[from]; g_allRcMask[to] = g_allRcMask[from];
}
// the menu's "Apply edits to both" (Actions tab): a snapshot of slot a before the tab is drawn; after it, each line that
// changed in slot a since (value or set / not set) goes to slot b too. Lines that differ already and were not touched stay
struct SlotSnap { SlotRec rec[SLOT_ENT]; int n; };
void SlotSnapTake(SlotSnap& sn, int a) {
    int k = 0; sn.n = g_memN;
    SlotEach(a, sn.n, [&](Prof* p, u32* m, RcProf* r, u8* rm) { sn.rec[k++] = SlotRec{*p, m ? *m : (1u << PF_COUNT) - 1, *r, *rm}; });
}
void SlotSnapPass(const SlotSnap& sn, int a, int b) {
    struct Ptr { Prof* p; u32* m; RcProf* r; u8* rm; };
    static Ptr pb[SLOT_ENT];
    int k = 0;
    SlotEach(b, sn.n, [&](Prof* p, u32* m, RcProf* r, u8* rm) { pb[k++] = Ptr{p, m, r, rm}; });
    k = 0;
    SlotEach(a, sn.n, [&](Prof* p, u32* m, RcProf* r, u8* rm) {
        const SlotRec& o = sn.rec[k]; const Ptr& d = pb[k++];
        u32 mn = m ? *m : (1u << PF_COUNT) - 1;
        for (int f = 0; f < PF_COUNT; f++) {
            u32 bit = 1u << f;
            if ((mn & bit) == (o.m & bit) && (!(mn & bit) || PfEq(*p, o.p, f))) continue;
            __builtin_memcpy(reinterpret_cast<u8*>(d.p) + PFIELDS[f].off, reinterpret_cast<const u8*>(p) + PFIELDS[f].off, PFIELDS[f].kind ? 1 : 4);
            if (d.m) *d.m = (*d.m & ~bit) | (mn & bit);
        }
        for (int i = 0; i < RE_N; i++) {
            u8 bit = static_cast<u8>(1u << i);
            if ((*rm & bit) == (o.rm & bit) && (!(*rm & bit) || RcF(*r)[i] == RcF(o.r)[i])) continue;
            RcF(*d.r)[i] = RcF(*r)[i];
            *d.rm = static_cast<u8>((*d.rm & ~bit) | (*rm & bit));
        }
    });
}
// Phase B: the action type of rule r with body state as / clip (may be null): the clip's move, else the state's, else
// the rule's type. Only members of the rule's own kind count (state Wait sits in basic movement, its idle clips in
// idle). t = the type; si / ci = the state / clip members that count (-1 none); rOn / sOn: the rule's / state's own lines
// sit in t (a level's lines apply only there; the clip's always, its type is t)
struct TyPick { int t, si, ci; bool rOn, sOn; };
TyPick TypePick(int r, const char* as, const char* clip) {
    int g = HF_NAMES[r].group, rt = RuleType(r);
    int si = as ? MemberFind(K_STATE, as) : -1, ci = clip ? MemberFind(K_CLIP, clip) : -1;
    if (si >= 0 && g_mem[si].group != g) si = -1;
    if (ci >= 0 && g_mem[ci].group != g) ci = -1;
    int st = si >= 0 && g_mem[si].type >= 0 ? TypeOk(g_mem[si].type) : rt;
    int t = ci >= 0 && g_mem[ci].type >= 0 ? TypeOk(g_mem[ci].type) : st;
    return TyPick{t, si, ci, rt == t, si >= 0 && st == t};
}
// the profile of rule r with the state / clip overrides that apply (as / clip may be null)
// (age a; only members of the rule's own group: state Wait sits in basic movement, its idle clips in idle)
// Phase B: from its action type (TypePick)
Prof ProfOf(int r, const char* as = nullptr, const char* clip = nullptr, int a = SlotNow()) {  // 1.12.153: a = slot
    TyPick k = TypePick(r, as, clip);
    Prof p = GroupProf(a, k.t);  // 1.12.113: with All actions
    if (k.rOn) ApplyMask(p, g_act[a][r].p, g_act[a][r].mask);
    if (k.sOn) ApplyMask(p, g_mem[k.si].p[a], g_mem[k.si].mask[a]);
    if (k.ci >= 0) ApplyMask(p, g_mem[k.ci].p[a], g_mem[k.ci].mask[a]);
    return p;
}
// 1.12.8: the re-center lines of rule r with its state / clip entries (same chain as ProfOf); returns the lines set
u8 RcOf(int r, const char* as, const char* clip, RcProf& out, int a = SlotNow()) {
    TyPick k = TypePick(r, as, clip);
    out = RC_EDEF;
    u8 m = g_grpRcMask[a][k.t];
    RcApply(out, g_grpRc[a][k.t], g_grpRcMask[a][k.t]);
    { u8 am = AllRcFor(a, k.t); RcApply(out, g_allRc[a], am); m |= am; }  // 1.12.113 All actions
    if (k.rOn) { RcApply(out, g_act[a][r].rc, g_act[a][r].rcMask); m |= g_act[a][r].rcMask; }
    if (k.sOn) { RcApply(out, g_mem[k.si].rc[a], g_mem[k.si].rcMask[a]); m |= g_mem[k.si].rcMask[a]; }
    if (k.ci >= 0) { RcApply(out, g_mem[k.ci].rc[a], g_mem[k.ci].rcMask[a]); m |= g_mem[k.ci].rcMask[a]; }
    Prof p = ProfOf(r, as, clip, a);  // the glide softness of the same chain
    out.gS = p.gS; out.gE = p.gE;
    return m;
}
