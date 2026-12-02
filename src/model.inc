// model.inc (part of main.cpp, included there in this order; split 1.12.109): Link's actor and model: bones, head
// parts and hair, shadow-only shapes, the head-slot item, Wrap
bool IsLink(uintptr_t actor) {
    if (Rd<uintptr_t>(actor) != Main() + OFF_VT_ACTOR) return false;
    uintptr_t comps = Rd<uintptr_t>(actor + 0x270);
    uintptr_t move = comps ? Rd<uintptr_t>(comps + 0x320) : 0;
    if (!move || Rd<uintptr_t>(move + 0x18) != actor) return false;
    uintptr_t player = move - 0x1d50;
    if (Rd<uintptr_t>(player) != Main() + OFF_VT_PLAYER) return false;
    uintptr_t res = Rd<uintptr_t>(player + 0x10);
    if (!res) return false;
    const char* name = P<const char>(res + 0x58);
    return name[0] == 'P' && name[1] == 'l' && name[2] == 'a' && name[3] == 'y' && name[4] == 'e' && name[5] == 'r' && !name[6];
}

uintptr_t ModelOf(uintptr_t actor) {
    uintptr_t comps = Rd<uintptr_t>(actor + 0x270);
    uintptr_t mc = comps ? Rd<uintptr_t>(comps + 8) : 0;
    if (!mc || Rd<uintptr_t>(Rd<uintptr_t>(mc) + 0xf8) != Main() + OFF_MODELCOMP_GET) return 0;
    uintptr_t bundle = Rd<uintptr_t>(mc + 0x18);
    if (!bundle || !Rd<u32>(bundle + 0x20)) return 0;
    uintptr_t arr = Rd<uintptr_t>(bundle + 0x28);
    uintptr_t obj = arr ? Rd<uintptr_t>(arr) : 0;
    return obj ? Rd<uintptr_t>(obj) : 0;
}

int FindBone(uintptr_t model, const char* want) {
    uintptr_t res = Rd<uintptr_t>(Rd<uintptr_t>(model + 0xd8) + 0x60);
    uintptr_t dic = Rd<uintptr_t>(Rd<uintptr_t>(Rd<uintptr_t>(res + 0x10) + 0x18) + 8);
    if (!dic) return -1;
    u32 count = Rd<u32>(dic + 4);
    size_t len = __builtin_strlen(want);
    for (u32 e = 1; e <= count; e++) {
        uintptr_t nm = Rd<uintptr_t>(dic + 8 + 0x10 * e + 8);
        if (!nm || Rd<u16>(nm) != len) continue;
        if (!__builtin_memcmp(P<const char>(nm + 2), want, len)) return static_cast<int>(e - 1);
    }
    return -1;
}

int BoneCount(uintptr_t model) {
    uintptr_t res = Rd<uintptr_t>(Rd<uintptr_t>(model + 0xd8) + 0x60);
    uintptr_t dic = res ? Rd<uintptr_t>(Rd<uintptr_t>(Rd<uintptr_t>(res + 0x10) + 0x18) + 8) : 0;
    return dic ? static_cast<int>(Rd<u32>(dic + 4)) : 0;
}

// head physics bones (hair, cap, hat fringe / string, eyebrows, eyelids): world matrices written by the cloth step
// inside the skeleton calc, so the Head scale doesn't reach them
constexpr const char* HAIR_PREFIX[] = {"Ph_FrontHair", "Ph_SideHair", "Ph_HatFringe", "Ph_Eyebrow", "Ph_Eyelid",  // front set
                                       "Teeth", "Tooth", "Tongue", "Eyeball", "Ph_Teeth", "Ph_Tongue", "Ph_Mouth",
                                       "Ph_BackHair", "Ph_Cap_", "Ph_Feather", "Ph_HatString"};
constexpr int HAIR_FRONT = 12;  // these collapse while the head is drawn (inside of the head, seen from the eye)
constexpr int MAX_HAIR = 160;

void FindHair(uintptr_t model) {
    s.hairCount = 0;
    uintptr_t res = Rd<uintptr_t>(Rd<uintptr_t>(model + 0xd8) + 0x60);
    uintptr_t dic = Rd<uintptr_t>(Rd<uintptr_t>(Rd<uintptr_t>(res + 0x10) + 0x18) + 8);
    if (!dic) return;
    u32 count = Rd<u32>(dic + 4);
    for (u32 e = 1; e <= count && s.hairCount < MAX_HAIR; e++) {
        uintptr_t nm = Rd<uintptr_t>(dic + 8 + 0x10 * e + 8);
        if (!nm) continue;
        u16 len = Rd<u16>(nm);
        const char* str = P<const char>(nm + 2);
        FP_LOG("[oot_first_person] bone %u %.*s", e - 1, static_cast<int>(len), str);
        for (int k = 0; k < static_cast<int>(sizeof(HAIR_PREFIX) / sizeof(HAIR_PREFIX[0])); k++) {
            size_t pl = __builtin_strlen(HAIR_PREFIX[k]);
            if (len >= pl && !__builtin_memcmp(str, HAIR_PREFIX[k], pl)) {
                s.hairFront[s.hairCount] = k < HAIR_FRONT;
                s.hair[s.hairCount++] = static_cast<s16>(e - 1);
                break;
            }
        }
    }
}

// his meshes by name (bfres FMDL: +0x28 shape array, stride 0x60, u16 count +0x6a, u16 material count +0x6c; FSHP +8 name,
// u16 index +0x50, u16 material +0x52). The draw unit's flags are per material (adult: 25 shapes, 24 materials)
constexpr const char* FACE_PREFIX[] = {"Eye", "Face_", "Lower_Eyelid", "Upper_Eyelid", "Teeth", "C_Eye", "Mouth", "Tongue"};
constexpr const char* HOOD_PREFIX[] = {"Feather", "Hair"};  // not Hood_*: those carry the tunic too
// 1.12.3: shapes tools/head_split.py made (<mesh>__<Mt_X>_Head, material Mt_X_Head): kind 3, only with the split models
// 1.12.10: meshes that are all head already (no split needed): young Link's head band (Cloth_Band_Leather, Mt_Band,
// 2121 triangles, every vertex on head bones; docs/findings/head-split.md). Kind 3 too (Hide head parts)
constexpr const char* HEADWHOLE_PREFIX[] = {"Cloth_Band_Leather"};
bool HeadPart(const char* str, u16 len) {
    if (len > 5 && !__builtin_memcmp(str + len - 5, "_Head", 5)) return true;
    for (const char* p : HEADWHOLE_PREFIX) {
        size_t pl = __builtin_strlen(p);
        if (len >= pl && !__builtin_memcmp(str, p, pl)) return true;
    }
    return false;
}
bool HasPrefix(const char* str, u16 len, const char* const* list, int n) {
    for (int k = 0; k < n; k++) {
        size_t pl = __builtin_strlen(list[k]);
        if (len >= pl && !__builtin_memcmp(str, list[k], pl)) return true;
    }
    return false;
}
bool FindShapes(uintptr_t model, Shapes& sh, const char* who) {
    sh.count = 0; sh.model = model;
    uintptr_t res = Rd<uintptr_t>(Rd<uintptr_t>(model + 0xd8) + 0x60), fmdl = 0;
    if (!res) return false;
    if (Rd<u32>(res) == 0x4C444D46) fmdl = res;  // 'FMDL'
    for (int o = 0; !fmdl && o < 0x80; o += 8) {
        uintptr_t p = Rd<uintptr_t>(res + o);
        if (GuestHeapPtr(p) && !(p & 7) && Rd<u32>(p) == 0x4C444D46) fmdl = p;  // [res+0x10] (FindBone)
    }
    uintptr_t unit = Rd<uintptr_t>(model + 0x38);
    if (!fmdl || !unit) { FP_LOG("[oot_first_person] shapes %s: no FMDL (res %lx) or draw unit %lx", who, res, unit); return false; }
    uintptr_t arr = Rd<uintptr_t>(fmdl + 0x28);
    int n = Rd<u16>(fmdl + 0x6a), nm = Rd<u16>(fmdl + 0x6c), nu = Rd<u16>(unit + 0x1c);
    if (!arr || nm != nu || nm > 64) { FP_LOG("[oot_first_person] shapes %s: %d materials in FMDL %lx, %d in draw unit %lx: skipped", who, nm, fmdl, nu, unit); return false; }
    for (int i = 0; i < nm; i++) { sh.kind[i] = 0; sh.orig[i] = sh.set[i] = -1; }
    bool any = false;
    for (int i = 0; i < n; i++) {
        uintptr_t shp = arr + 0x60 * i, name = Rd<uintptr_t>(shp + 8);
        int mat = Rd<u16>(shp + 0x52);
        if (Rd<u32>(shp) != 0x50485346 || Rd<u16>(shp + 0x50) != i || !name || mat >= nm) continue;  // 'FSHP'
        u16 len = Rd<u16>(name);
        const char* str = P<const char>(name + 2);
        int k = HasPrefix(str, len, FACE_PREFIX, sizeof(FACE_PREFIX) / sizeof(FACE_PREFIX[0])) ? 1
              : HasPrefix(str, len, HOOD_PREFIX, sizeof(HOOD_PREFIX) / sizeof(HOOD_PREFIX[0])) ? 2
              : HeadPart(str, len) ? 3 : 0;
        if (k && (!sh.kind[mat] || k < sh.kind[mat])) sh.kind[mat] = static_cast<u8>(k);
        any = any || k;
        FP_LOG("[oot_first_person] shape %s %d %.*s material %d kind %d", who, i, static_cast<int>(len), str, mat, k);
    }
    sh.count = nm;
    return any;
}

// face / hood meshes shadow only while on; the game's own bit back when off (the setter does nothing if unchanged)
void ShapeShadow(Shapes& sh, bool on) {
    uintptr_t unit = sh.model ? Rd<uintptr_t>(sh.model + 0x38) : 0;
    if (!unit || Rd<u16>(unit + 0x1c) != sh.count) return;
    auto set = [](uintptr_t u, int i, int bit, bool on, int view) { CallGuest(Main() + OFF_SHAPE_FLAG, u, i, bit, on, view); };
    uintptr_t flags = Rd<uintptr_t>(unit + 0x10);
    u8 views = Rd<u8>(unit + 0x20);
    for (int i = 0; i < sh.count; i++) {
        int k = sh.kind[i];
        if (!k || !flags || !views) continue;
        bool want = on && (k == 1 ? g_tune.faceShadow : k == 2 ? g_tune.hoodShadow : g_tune.capShadow) != 0;
        if (want) {
            if (sh.set[i] < 0) sh.orig[i] = (Rd<u32>(flags + 0xc * (i * views)) & 2) ? 1 : 0;
            set(unit, i, 1, true, -1);
            sh.set[i] = 1;
        } else if (sh.set[i] >= 0) {
            set(unit, i, 1, sh.orig[i] == 1, -1);
            sh.set[i] = -1;
        }
    }
}

// head slot (masks, Lens of Truth): equipment component [[actor+0x270]+0x200], slots of 0x18 from +0x20, slot 8 = head;
// slot +8 = handle, +0x10 = id; the handle's actor at +0x40 while its id (+0x48) matches (main+0x2dfe260)
constexpr int HEAD_SLOT = 8;
uintptr_t HeadItemModel(uintptr_t actor) {
    uintptr_t comps = Rd<uintptr_t>(actor + 0x270);
    uintptr_t eq = comps ? Rd<uintptr_t>(comps + 0x200) : 0;
    if (!eq) return 0;
    uintptr_t slot = eq + 0x20 + 0x18 * HEAD_SLOT, h = Rd<uintptr_t>(slot + 8);
    s32 id = Rd<s32>(slot + 0x10);
    if (id == -1 || !h || Rd<s32>(h + 0x48) != id) return 0;
    uintptr_t item = Rd<uintptr_t>(h + 0x40);
    return item ? ModelOf(item) : 0;
}
void HeadItem(bool on) {
    uintptr_t m = s.link ? HeadItemModel(s.link) : 0;
    if (m != s.itemModel) {  // swapped or taken off: the old item's actor is gone, nothing to put back
        s.itemModel = m; s.itemSet = false; s.itemOrig = 0;
        if (m) FP_LOG("[oot_first_person] head item model %lx", m);
    }
    uintptr_t unit = m ? Rd<uintptr_t>(m + 0x38) : 0;
    if (!unit) return;
    int n = Rd<u16>(unit + 0x1c);
    uintptr_t flags = Rd<uintptr_t>(unit + 0x10);
    u8 views = Rd<u8>(unit + 0x20);
    if (n > 64 || !flags || !views) return;
    auto set = [](uintptr_t u, int i, int bit, bool on, int view) { CallGuest(Main() + OFF_SHAPE_FLAG, u, i, bit, on, view); };
    bool want = on && g_tune.headItem != 0;
    if (want) {
        if (!s.itemSet)
            for (int i = 0; i < n; i++) if (Rd<u32>(flags + 0xc * (i * views)) & 2) s.itemOrig |= 1ull << i;
        for (int i = 0; i < n; i++) set(unit, i, 1, true, -1);
        s.itemSet = true;
    } else if (s.itemSet) {
        for (int i = 0; i < n; i++) set(unit, i, 1, (s.itemOrig >> i) & 1, -1);
        s.itemSet = false; s.itemOrig = 0;
    }
}

// 1.12.32: the Goron / Zora tunic (Armor_Adult_*) is its own model, bound to his skeleton by bone name, so FindShapes
// on his model never saw its split head parts (cap, fringe, earrings stayed drawn in first person). Assumed to sit in
// an equipment slot like the head item (slot unknown): every slot but the head's whose model has head shapes. Pointers
// must lie near his actor (8-aligned, within 16 GB) before they are read through. Logged once per model found
constexpr int EQUIP_SLOTS = 12;
bool NearLink(uintptr_t p) {
    if (!p || (p & 7) || !s.link) return false;
    uintptr_t d = p > s.link ? p - s.link : s.link - p;
    return d < 0x400000000ull;
}
uintptr_t SlotModel(uintptr_t eq, int k) {
    uintptr_t slot = eq + 0x20 + 0x18 * k, h = Rd<uintptr_t>(slot + 8);
    s32 id = Rd<s32>(slot + 0x10);
    if (id == -1 || !NearLink(h) || Rd<s32>(h + 0x48) != id) return 0;
    uintptr_t item = Rd<uintptr_t>(h + 0x40);
    return NearLink(item) ? ModelOf(item) : 0;
}
void ArmorShapes(bool on) {
    static uintptr_t seen[EQUIP_SLOTS];  // last model per slot: rescan only when one changes
    uintptr_t comps = s.link ? Rd<uintptr_t>(s.link + 0x270) : 0;
    uintptr_t eq = NearLink(comps) ? Rd<uintptr_t>(comps + 0x200) : 0;
    if (!NearLink(eq)) return;
    bool changed = false;
    uintptr_t m[EQUIP_SLOTS];
    for (int k = 0; k < EQUIP_SLOTS; k++) {
        m[k] = k == HEAD_SLOT ? 0 : SlotModel(eq, k);
        if (m[k] != seen[k]) { seen[k] = m[k]; changed = true; }
    }
    if (changed) {
        // the old tunic's actor may be gone: nothing to put back (as HeadItem)
        s.shArmor.model = 0; s.shArmor.count = 0;
        for (int k = 0; k < EQUIP_SLOTS; k++) {
            if (!m[k] || m[k] == s.model) continue;
            Shapes t;
            if (FindShapes(m[k], t, "armor")) {
                s.shArmor = t;
                FP_LOG("[oot_first_person] armor model %lx in equipment slot %d, %d materials", m[k], k, t.count);
                break;
            }
        }
    }
    ShapeShadow(s.shArmor, on);
}

// 1.10.77: one bone local we change before the skeleton calc (arms, item, shield arm): as in HeadTurn, if the animation
// didn't rewrite it since our write, the next update starts from the saved original
struct BoneEdit { int bone; bool on; float orig[16], set[16]; };
BoneEdit g_be[6];  // 0 Clavicle_L, 1 Clavicle_R, 2 Weapon_L, 3 Weapon_R, 4 the holding upper arm, 5 its forearm (1.12.187)

void UpdateModel(uintptr_t actor) {
    uintptr_t m = ModelOf(actor);
    if (m == s.model) return;
    s.model = m; s.scaled = false; s.smoothOk = false;
    s.head = m ? FindBone(m, "Head") : -1;
    s.root = m ? FindBone(m, "Skl_Root") : -1;
    s.neck = m ? FindBone(m, "Neck") : -1;
    s.spine = m ? FindBone(m, "Spine_2") : -1;
    s.spine1 = m ? FindBone(m, "Spine_1") : -1;
    s.clavL = m ? FindBone(m, "Clavicle_L") : -1;
    s.clavR = m ? FindBone(m, "Clavicle_R") : -1;
    s.wpnL = m ? FindBone(m, "Weapon_L") : -1;
    s.wpnR = m ? FindBone(m, "Weapon_R") : -1;
    s.arm1L = m ? FindBone(m, "Arm_1_L") : -1; s.arm2L = m ? FindBone(m, "Arm_2_L") : -1;  // 1.12.187
    s.arm1R = m ? FindBone(m, "Arm_1_R") : -1; s.arm2R = m ? FindBone(m, "Arm_2_R") : -1;
    s.waist = m ? FindBone(m, "Waist") : -1; s.waistN = -1;   // 1.10.92
    for (auto& e : g_be) e.on = false;
    s.turned = false; s.hy = s.hp = 0; s.rootSet = false;
    s.chainN = -1; s.mdlOk = false;  // 1.10.83
    if (m) FindHair(m); else s.hairCount = 0;
    if (m) FindShapes(m, s.shBody, "body"); else s.shBody.count = 0, s.shBody.model = 0;
    // 1.10.53: his age from the skeleton: Player_Adult has 327 bones, Player_Child 309 (logs 2026-11-16/17)
    int bones = m ? BoneCount(m) : 0;
    if (bones) g_age = bones > 318 ? AGE_ADULT : AGE_YOUNG;
    FP_LOG("[oot_first_person] model %lx head %d root %d hair %d bones %d age %s", m, s.head, s.root, s.hairCount, bones, AGE_WORD[g_age]);
    FP_LOG("[oot_first_person] arm bones: clavicle L %d R %d, weapon L %d R %d, arm L %d %d R %d %d", s.clavL, s.clavR, s.wpnL, s.wpnR, s.arm1L, s.arm2L, s.arm1R, s.arm2R);
}

// world translation of bone i, and optionally its X / Y axes normalised
void BoneWorld(int i, float t[3], float x[3] = nullptr, float y[3] = nullptr) {
    const float* m = P<const float>(Rd<uintptr_t>(Rd<uintptr_t>(s.model + 0xf8) + 0x20) + 0x40 * i);
    float sh[3] = {0, 0, 0};
    if (Rd<u16>(s.model + 0x2fc) & 0x100) for (int k = 0; k < 3; k++) sh[k] = Rd<float>(s.model + 0x2d0 + 4 * k);
    for (int k = 0; k < 3; k++) t[k] = m[12 + k] + sh[k];
    float* out[2] = {x, y};
    for (int c = 0; c < 2; c++) {
        if (!out[c]) continue;
        const float* a = m + 4 * c;
        float l = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        float inv = l > 1e-9f ? 1.0f / l : 0.0f;
        for (int k = 0; k < 3; k++) out[c][k] = a[k] * inv;
    }
}

void SetHeadScale(float v) {
    float sc[3] = {v, v, v};
    CallGuest(Rd<uintptr_t>(Rd<uintptr_t>(s.model) + 0x60), s.model, ToGuest(sc, sizeof sc), s.head);
}


float Wrap(float a) {
    // 1.10.74: an infinite / huge angle looped here forever (Triforce hung entering first person while aiming)
    if (!(fabsf(a) < 1000.f)) {
        static bool said;
        if (!said) { said = true; FP_LOG("[oot_first_person] Wrap: angle %f is not finite / too large: 0 used", static_cast<double>(a)); }
        return a == a && fabsf(a) < 1e30f ? remainderf(a, 2 * PI) : 0.f;
    }
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}
