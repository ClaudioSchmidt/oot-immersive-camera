// slots.inc (part of settings.inc, included after registry.inc; phase 15 step a, 1.12.157): every setting with a menu row
// on the Start / Camera / Link tabs (SlotRow) is kept 4 times, one per slot = Link age + 2 * camera mode (rules.inc SlotOf,
// as the Actions tab since 1.12.153): young, adult, young_third, adult_third. Not slotted: the Controls tab, the menu's
// own lines, Debug, Tune-only values (no row). 1.12.160 (15b): + the Camera / Link feature ticks (registry.inc *_on rows);
// the menu edits the slots directly (SlotSet), the header choosing which.
// The game keeps reading the same fields of g_tune / g_view. A row's fields per slot (SlotField): its first person value
// (e.p); its third person twin (SetMenu.tp: fov / tpFov ...) in slots 2 / 3; a per-Link row (the third person camera:
// Setting.p2 without a twin, as menu.inc SetRow) has young Link's value in p2. So a twin row keeps both views of the Link
// playing in its fields (TV()'s glide blend stays), a per-Link row both Links.
// SlotSync (OnView, every update): a field changed by anybody (menu, zoom, Tune file, a load) goes into the slots that
// share it (step a: the menu edits all of them, as before); the slot playing changed (age, or the view at the glide's
// half way, ViewNow) -> its values into the fields.
// The settings file: the [recenter] / [view] / [move] / [look] lines as before hold the reference slot of their field
// (adult first person; a twin's line adult third person; a young line young first person), and an older file fills the
// slots exactly as its fields were read. [slot <word>] sections hold only the values of that slot that differ from what
// those lines give it, under the row's own key (fov = 80 in [slot adult_third] is adult third person's field of view).
inline bool SlotRow(const Setting& e) { return e.m.label && (e.m.tab == MT_START || e.m.tab == MT_CAMERA || e.m.tab == MT_LINK); }
inline bool SlotPerLink(const Setting& e) { return e.p2 && !e.m.tp; }
inline int SlotAge(int s) { return s & 1; }
inline int SlotView(int s) { return s >> 1; }
// the field the game reads for slot s of row e
float* SlotField(const Setting& e, int s) {
    if (SlotView(s) && e.m.tp) return e.m.tp;
    if (SlotAge(s) == AGE_YOUNG && SlotPerLink(e)) return e.p2;
    return e.p;
}
// a field's reference slot in the file's plain lines: adult first person, else adult third, young first, young third
const u8 SLOT_REF[SLOT_N] = {1, 3, 0, 2};
int SlotRef(const Setting& e, const float* f) {
    for (int k = 0; k < SLOT_N; k++) if (SlotField(e, SLOT_REF[k]) == f) return SLOT_REF[k];
    return -1;
}
float g_slot[SET_N][SLOT_N];      // the values
float g_slotSeen[SET_N][SLOT_N];  // the field's value as last written / taken over (a field != it: changed by somebody)
bool g_slotInit;                  // false: no slot holds anything yet (the fields are the truth)
int g_slotNow = -1;               // the slot whose values the fields hold
inline int SlotPart(const Setting& e) { return SetRc(e) ? SP_RC : SP_LOOK; }
// every slot of row i from its fields
void SlotTake(int i) {
    for (int s = 0; s < SLOT_N; s++) g_slot[i][s] = g_slotSeen[i][s] = *SlotField(SET[i], s);
}
void SlotEnsure() {
    if (g_slotInit) return;
    for (int i = 0; i < SET_N; i++) if (SlotRow(SET[i])) SlotTake(i);
    g_slotInit = true;
}
// a slot's value, read only: a field changed but not taken over yet counts (the writer may run before SlotSync)
float SlotVal(int i, int s) {
    float* f = SlotField(SET[i], s);
    return !g_slotInit || *f != g_slotSeen[i][s] ? *f : g_slot[i][s];
}
// the value the file's plain lines give slot s of row i (its field's reference slot)
float SlotBaseOf(int i, int s) { return SlotVal(i, SlotRef(SET[i], SlotField(SET[i], s))); }
// the value a plain line of entry e writes: its reference slot when it is a slot field, else the field
s16 g_slotLine[SET_N]; bool g_slotLineKnown;  // per entry: the slot row whose field its line holds (-1 none), its slot
s8 g_slotLineS[SET_N];
float SlotLineVal(const Setting& e) {
    if (!g_slotLineKnown) {
        for (int j = 0; j < SET_N; j++) {
            g_slotLine[j] = -1; g_slotLineS[j] = -1;
            for (int i = 0; i < SET_N && g_slotLine[j] < 0; i++) {
                if (!SlotRow(SET[i])) continue;
                int r = SlotRef(SET[i], SET[j].p);
                if (r >= 0) { g_slotLine[j] = static_cast<s16>(i); g_slotLineS[j] = static_cast<s8>(r); }
            }
        }
        g_slotLineKnown = true;
    }
    int j = static_cast<int>(&e - SET);
    return g_slotLine[j] >= 0 ? SlotVal(g_slotLine[j], g_slotLineS[j]) : *e.p;
}
// fields changed since the last look: into every slot that shares them
void SlotCapture() {
    SlotEnsure();
    for (int i = 0; i < SET_N; i++) {
        if (!SlotRow(SET[i])) continue;
        for (int s = 0; s < SLOT_N; s++) {
            float* f = SlotField(SET[i], s);
            float v = *f;
            if (v == g_slotSeen[i][s] || v != v) continue;
            for (int s2 = 0; s2 < SLOT_N; s2++) if (SlotField(SET[i], s2) == f) { g_slot[i][s2] = v; g_slotSeen[i][s2] = v; }
        }
    }
}
// slot `now`'s values into the fields; a field shared by several slots gets the one nearest to `now` (same Link and
// camera mode, then one of the two)
void SlotApply(int now) {
    SlotEnsure();
    auto score = [now](int s) { return (SlotAge(s) == SlotAge(now)) + (SlotView(s) == SlotView(now)); };
    for (int i = 0; i < SET_N; i++) {
        if (!SlotRow(SET[i])) continue;
        for (int s = 0; s < SLOT_N; s++) {
            float* f = SlotField(SET[i], s);
            int best = s;
            for (int s2 = 0; s2 < SLOT_N; s2++) if (SlotField(SET[i], s2) == f && score(s2) > score(best)) best = s2;
            if (best != s) continue;   // written by its best slot
            *f = g_slot[i][s];
            for (int s2 = 0; s2 < SLOT_N; s2++) if (SlotField(SET[i], s2) == f) g_slotSeen[i][s2] = *f;
        }
    }
    g_slotNow = now;
}
// every update (OnView): changed fields taken over, then the slot playing
void SlotSync() {
    SlotCapture();
    int now = SlotNow();
    if (now != g_slotNow) {
        SlotApply(now);
        if (g_tune.log != 0) FP_LOG("[oot_first_person] settings slot: %s", SLOT_WORD[now]);
    }
}
// ---- 1.12.160 (phase 15b): the menu edits the slots the header chose (Camera Mode x Link, + its Apply to both ticks) ----
// row i's value v into the slots of mask (bit s = slot s), then the slot playing into the fields: a field that slots
// share takes the playing one's value, so SlotCapture finds nothing new and fans nothing out
void SlotSet(int i, unsigned mask, float v) {
    SlotCapture();
    for (int s = 0; s < SLOT_N; s++) if (mask >> s & 1) g_slot[i][s] = v;
    SlotApply(SlotNow());
}
// the menu's "Reset <tab>": the tab's slot rows back to their defaults in all 4 slots (setting the fields alone misses a
// slot whose field is not playing)
void SlotTabDefaults(int tab) {
    SlotCapture();
    for (int i = 0; i < SET_N; i++) {
        const Setting& e = SET[i];
        if (!SlotRow(e) || e.m.tab != tab) continue;
        for (int s = 0; s < SLOT_N; s++) g_slot[i][s] = SetDefP(SlotField(e, s));
    }
    SlotApply(SlotNow());
}
// the slot row of feature f (registry.inc *_on rows; -1: none, the Controls tab's mouse aim)
int SlotFeatRow(int f) {
    for (int i = 0; i < SET_N; i++) if (SlotRow(SET[i]) && SET[i].p == &(g_tune.*FEAT[f][0])) return i;
    return -1;
}
// a [move] feature_* line's word for view v: its reference slot (adult first / third person), as the plain lines
float SlotFeatLine(int f, int v) {
    int i = SlotFeatRow(f);
    return i < 0 ? g_tune.*FEAT[f][v] : SlotVal(i, v ? 3 : 1);
}
// the row of a [slot] line's key (only slot rows: walk_speed is the re-center's turn speed, not the walk button's), -1 none
int SlotFind(const char* a, int l) {
    for (int i = 0; i < SET_N; i++) if (SlotRow(SET[i]) && WordEq(a, l, SET[i].key)) return i;
    return -1;
}
// the [slot] lines of a load, applied after its plain lines (wherever the sections stand)
struct SlotLine { s16 row; u8 slot; float v; };
SlotLine g_slotPend[SET_N * SLOT_N]; int g_slotPendN;
bool g_slotLines;  // the last load had [slot] lines
#ifdef HOOKSHOT
Tune g_slotBaseT; ViewSet g_slotBaseV;  // the offline check (SlotCheck): the fields as the plain lines left them
#endif
// ParseSettings, after the plain lines: the loaded parts' rows from their fields, then the [slot] lines, then the slot
// playing into the fields
void SlotLoad(int parts) {
    SlotCapture();  // a change not taken over yet (a row this load leaves alone keeps it)
#ifdef HOOKSHOT
    g_slotBaseT = g_tune; g_slotBaseV = g_view;
#endif
    for (int i = 0; i < SET_N; i++) if (SlotRow(SET[i]) && (parts & SlotPart(SET[i]))) SlotTake(i);
    for (int k = 0; k < g_slotPendN; k++) g_slot[g_slotPend[k].row][g_slotPend[k].slot] = g_slotPend[k].v;
    g_slotLines = g_slotPendN > 0;
    g_slotPendN = 0;
    SlotApply(SlotNow());
}
// SettingsText: the [slot] sections of the parts written, only values that differ from the plain lines
void PutSlots(Out& o, int parts) {
    for (int s = 0; s < SLOT_N; s++) {
        bool head = false;
        for (int i = 0; i < SET_N; i++) {
            const Setting& e = SET[i];
            if (!SlotRow(e) || !(parts & SlotPart(e)) || (o.hash && SetKept(e))) continue;
            float v = SlotVal(i, s);
            if (v == SlotBaseOf(i, s)) continue;
            if (!head) {
                o.S("\n[slot "); o.S(SLOT_WORD[s]); o.S("]\n");
                head = true;
            }
            PutSetV(o, e, v);
        }
    }
}
#ifdef HOOKSHOT
// the offline settings test (A27): after a load, each slot in turn into the fields: they must hold that slot's values;
// a file without [slot] lines must play as before in every slot (g_tune / g_view as its plain lines left them). Returns
// the mismatches; rep: what differs, how many slot values differ from the plain lines
int SlotCheck(char* rep, int cap) {
    SlotCapture();
    Tune t0 = g_tune; ViewSet v0 = g_view;
    int bad = 0, n = 0, diff = 0;
    const char* first = nullptr; int firstS = 0;
    for (int s = 0; s < SLOT_N; s++) {
        SlotApply(s);
        for (int i = 0; i < SET_N; i++) {
            if (!SlotRow(SET[i])) continue;
            if (*SlotField(SET[i], s) != g_slot[i][s]) { bad++; if (!first) { first = SET[i].key; firstS = s; } }
            if (g_slot[i][s] != SlotBaseOf(i, s)) diff++;
            if (!g_slotLines) {  // A27: the slot holds what the old reader put into the field the game reads in that slot
                const u8* f = reinterpret_cast<const u8*>(SlotField(SET[i], s));
                const u8* t = reinterpret_cast<const u8*>(&g_tune);
                const u8* v = reinterpret_cast<const u8*>(&g_view);
                float old;
                __builtin_memcpy(&old, f >= t && f < t + sizeof g_tune ? reinterpret_cast<const u8*>(&g_slotBaseT) + (f - t)
                                                                        : reinterpret_cast<const u8*>(&g_slotBaseV) + (f - v), 4);
                if (old != g_slot[i][s]) { bad++; if (!first) { first = SET[i].key; firstS = s; } }
            }
        }
        if (!g_slotLines && (__builtin_memcmp(&g_tune, &g_slotBaseT, sizeof g_tune) || __builtin_memcmp(&g_view, &g_slotBaseV, sizeof g_view))) {
            bad++;
            if (!first) { first = "(fields differ from the plain lines)"; firstS = s; }
        }
        n++;
    }
    g_tune = t0; g_view = v0; SlotApply(SlotNow());
    snprintf(rep, cap, "%d slots, %d value(s) differ from the plain lines, %d mismatch(es)%s%s%s%s", n, diff, bad,
             first ? ": " : "", first ? first : "", first ? " in " : "", first ? SLOT_WORD[firstS] : "");
    return bad;
}
#endif
