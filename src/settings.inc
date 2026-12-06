// settings.inc (part of main.cpp, included there in this order; split 1.12.109): the settings file: write
// (SettingsText) and read (ParseSettings), first person on / off state
// ---- settings text (no libc formatting: the same on Switch and Hookshot) ----
// h: a hash of everything written, kept whether or not it fits b (1.12.119, the unsaved check: SettingsHash writes
// into no buffer at all); sum: hashes of blocks whose place in the text is not fixed, added up
struct Out {
    char* b; size_t cap, n; u64 h = 0xcbf29ce484222325ull, sum = 0;
    bool hash = false;  // 1.12.147: SP_HASH text: the values the state file keeps (camera distances) are left out
    void S(const char* t) { while (*t) { h = (h ^ static_cast<unsigned char>(*t)) * 0x100000001b3ull; if (n + 1 < cap) b[n++] = *t; t++; } }
};
void PutF(Out& o, float v) {  // up to 3 decimals, trailing zeros dropped
    if (v < 0) { o.S("-"); v = -v; }
    int x = static_cast<int>(v * 1000 + 0.5f), ip = x / 1000, fr = x % 1000;
    char t[16]; int k = 0;
    do { t[k++] = static_cast<char>('0' + ip % 10); ip /= 10; } while (ip);
    char u[24]; int j = 0;
    while (k) u[j++] = t[--k];
    if (fr) { u[j++] = '.'; int d = 100; while (fr) { u[j++] = static_cast<char>('0' + fr / d); fr %= d; d /= 10; } }
    u[j] = 0; o.S(u);
}
void PutField(Out& o, const Prof& p, int f) {
    const PField& pf = PFIELDS[f];
    o.S(pf.key); o.S(" = ");
    const u8* a = reinterpret_cast<const u8*>(&p) + pf.off;
    if (pf.kind) { u8 v = *a; o.S(v < 3 && PWORDS[pf.kind][v] ? PWORDS[pf.kind][v] : "?"); }
    else { float v; __builtin_memcpy(&v, a, 4); PutF(o, v * (pf.scale == 100 ? 100 : 1)); }
    o.S("\n");
}
void PutRc(Out& o, const RcProf& r, u8 m) {  // 1.12.8
    for (int i = 0; i < RE_N; i++) {
        if (!(m & (1u << i))) continue;
        o.S(RC_EF[i].key); o.S(" = ");
        float v = RcF(r)[i];
        if (RC_EF[i].kind == 2) o.S(v != 0 ? "after" : "while");
        else PutF(o, RC_EF[i].kind == 1 ? (v != 0 ? 1.f : 0.f) : v * RC_EF[i].scale);
        o.S("\n");
    }
}
#include "registry.inc"  // R3 (1.12.110): the plain settings' table SET (was RC_KEYS / LOOK_KEYS / GEN_KEYS here)
int FeatKey(const char* a, int l) { for (int f = 0; f < FT_N; f++) if (WordEq(a, l, FEAT_KEY[f])) return f; return -1; }  // menu v2 step 7
void BindName(u64 mask, char* out, int cap) {
    Out o{out, static_cast<size_t>(cap), 0};
    for (int k = 0; k < 16; k++) if (mask & (1ull << k)) { o.S(o.n ? " + " : ""); o.S(BTN_NAME[k]); }
    if (!o.n) o.S("none");
    if (cap) out[o.n < static_cast<size_t>(cap) ? o.n : cap - 1] = 0;
}
// 1.10.76 (phase 9 step 7): the file's parts; a preset (presets\<name>.txt) is a settings file with only some of them
// SP_HASH (1.12.119): the text for the unsaved check only. Left out: what follows from what the game has played so far
// and not from a setting (the "# states:" lists, a clip's "# in <state>" note, where a state's / clip's block stands)
enum { SP_CAM = 1, SP_RC = 2, SP_BTN = 4, SP_LOOK = 8, SP_POSE = 16, SP_ALL = 31, SP_STATE = 32, SP_HASH = 64 };  // SP_POSE: items + shield (1.10.77)  // SP_STATE: first_person, main file only (1.12.16)
#include "slots.inc"     // phase 15a (1.12.157): the table's menu rows per Link x camera mode
void PutPose(Out& o, const void* base, const PoseKey* keys, int n) {
    for (int i = 0; i < n; i++) {
        if (StrEq(keys[i].key, "hand")) continue;  // 1.12.78: fixed per item (ITEMS[].hand), only read from old files
        float v; __builtin_memcpy(&v, static_cast<const u8*>(base) + keys[i].off, 4);
        o.S(keys[i].key); o.S(" = ");
        PutF(o, v * keys[i].scale);
        o.S("\n");
    }
}
// Phase B [types]: only what differs from the built-in sorting (none: no section); part of the camera lines
void PutTypes(Out& o) {
    bool any = false;
    auto head = [&]() {
        if (any) return;
        any = true;
        o.S("\n[types]\n# action types, both ages; only what differs from the built-in sorting. type <key> = <name>: an added\n"
            "# type; name <key> = <name>: a built-in renamed; removed = <keys>; action / state / clip <name> = <key>: moved\n"
            "# there (the most specific wins: clip, state, action). Keys as in [group <key>] and exit\n");
    };
    for (int t = HF_COUNT; t < TY_MAX; t++)
        if (g_ty[t].key[0]) { head(); o.S("type "); o.S(g_ty[t].key); o.S(" = "); o.S(g_ty[t].name); o.S("\n"); }
    for (int t = 0; t < HF_COUNT; t++)
        if (g_ty[t].name[0] && !g_ty[t].removed) { head(); o.S("name "); o.S(g_ty[t].key); o.S(" = "); o.S(g_ty[t].name); o.S("\n"); }
    bool rm = false;
    for (int t = 0; t < HF_COUNT; t++)
        if (g_ty[t].removed) { head(); o.S(rm ? " " : "removed = "); o.S(g_ty[t].key); rm = true; }
    if (rm) o.S("\n");
    for (int r = 0; r < HF_RULES; r++)
        if (g_ruleTy[r] >= 0 && TypeLive(g_ruleTy[r]) && HF_NAMES[r].n[0]) {
            head(); o.S("action "); o.S(HF_NAMES[r].clip ? HF_NAMES[r].clip : HF_NAMES[r].n); o.S(" = "); o.S(g_ty[g_ruleTy[r]].key); o.S("\n");
        }
    int n = g_memN;
    for (int i = 0; i < n; i++)
        if (g_mem[i].type >= 0 && TypeLive(g_mem[i].type)) {
            head(); o.S(g_mem[i].kind == K_STATE ? "state " : "clip "); o.S(g_mem[i].name); o.S(" = "); o.S(g_ty[g_mem[i].type].key); o.S("\n");
        }
}
size_t SettingsText(char* buf, size_t cap, int parts = SP_ALL, u64* hash = nullptr) {
    Out o{buf, cap, 0};
    o.hash = (parts & SP_HASH) != 0;
    o.S("# oot-first-person settings v4 (1.12.76). The in-game menu (the Mod Menu, this mod's page) writes this file; it can be\n"
        "# edited by hand too (Triforce reloads it on save). [age young] / [age adult]: the sections after it are for that\n"
        "# Link only (sections before any [age] line count for both). [group <name>] = all actions of a group; [action <name>],\n"
        "# [state <name>] / [clip <name>] = one rule / body state / animation clip, only the lines it lists (the rest comes\n"
        "# from its group).\n"
        "# 1.12.8 re-centering per entry (any of these sections, only the lines set): rc_on 1 / 0, rc_when while / after,\n"
        "# rc_start / rc_again 1 / 0, rc_wait s, rc_speed % per update, rc_smooth 0..0.98, rc_level %\n"
        "# 1.12.76: Z-target / talking / after aiming / after getting up re-center = the rc_* lines of [group ztarget] /\n"
        "# [group talk] / [group aiming] / [group damage] (were ztarget_* / talk_* / aim_* / getup_* in [recenter]);\n"
        "# stick (Look limit) counts with every camera mode (v4; in older files only with glued)\n"
        "# 1.12.157: [slot young] / [slot adult] / [slot young_third] / [slot adult_third] (after [look]): a Start / Camera /\n"
        "# Link setting's value for that Link and camera mode where it differs from its line above (its key); those lines\n"
        "# hold adult Link's first person values (tp_* / third_person_fov: adult third person; *_young: young Link)\n");
    for (int f = 0; f < PF_COUNT; f++) {
        o.S("# "); o.S(PFIELDS[f].key); o.S(": "); o.S(PFIELDS[f].label);
        if (PFIELDS[f].kind) { o.S(" ("); for (int w = 0; w < 3 && PWORDS[PFIELDS[f].kind][w]; w++) { if (w) o.S(" / "); o.S(PWORDS[PFIELDS[f].kind][w]); } o.S(")"); }
        else if (PFIELDS[f].fmt) { o.S(" ["); const char* u = PFIELDS[f].fmt; while (*u && *u != ' ') u++; while (*u == ' ') u++; o.S(*u == '%' ? "%" : u); o.S("]"); }
        o.S("\n");
    }
    if (parts & SP_CAM) PutTypes(o);  // Phase B: first, so a reader meets the types before their words
    if (parts & SP_RC) {
    o.S("\n[recenter]\n# both ages. wait: s; walk_speed / walk_level: deg per update at 90 deg off; other speed: share of the gap per\n"
        "# update (0 = off); smooth 0..1 (0 = none); level 0..1 (how far the pitch goes back to level); start / again 1 = on\n"
        "# *_horse: the same on the horse (a file without them: as on ground); ride_lean: deg the view looks toward the\n"
        "# stick on the horse at full stick (0 = off)\n");
    PutBlock(o, SB_RC);  // (the situations' old keys and walk_on are read only)
    }
    // 1.10.61
    if (parts & SP_BTN) {
    o.S("\n[buttons]\n# both ages. name = buttons trigger seconds pc_key. buttons: one or two of A B X Y L3 R3 L R ZL ZR Plus Minus\n"
        "# Left Up Right Down joined by + (L3+R3); trigger tap / double / hold; seconds: hold time or double-tap window;\n"
        "# pc_key: Windows virtual-key number (36 = Home), 0 = none. walk: buttons may be none; hold = walk while held (seconds\n"
        "# unused), tap / double = off -> [move] walk_speed -> walk_speed_2 (when added) -> off.\n"
        "# sprint: the same (tap / double: on until he stops or does something else); sprint going on ends the walk,\n"
        "# walk pressed during a sprint ends it and walks at walk_speed\n"
        "# zoom: the camera distance, its buttons held + the right stick up / down (buttons may be none; trigger and pc_key\n"
        "# unused); seconds: the stick pushed in that long at the shortest distance goes to first person\n"
        "# recenter: sends the game its own camera re-center (R3); tap = on release, held at most seconds, not when another\n"
        "# binding or the zoom used that press (buttons may be none)\n");
    for (int i = 0; i < B_N; i++) {
        char nm[48]; BindName(g_bind[i].mask, nm, sizeof nm);
        for (char* c = nm; *c; c++) if (*c == ' ') { char* d = c; while (*d) { d[0] = d[1]; d++; } c--; }  // "L3 + R3" -> "L3+R3"
        o.S(BIND_KEY[i]); o.S(" = "); o.S(nm); o.S(" "); o.S(TRIG_WORD[g_bind[i].trig]); o.S(" ");
        PutF(o, g_bind[i].time); o.S(" "); PutF(o, static_cast<float>(g_bind[i].key)); o.S("\n");
    }
    }
    // 1.10.63
    if (parts & SP_LOOK) {
    o.S("\n[view]\n# both ages. mode: immersive (through his eyes or the mod's camera behind him: the button / zoom switch) /\n"
        "# original (the game's camera; first person while aiming or by the button) / game_camera (the mod's first person\n"
        "# only by the button); older files: first_person / third_person / always / toggle_aim. aim_first_person: 1 = aiming\n"
        "# (no ZL) goes to first person in original / immersive. third_person_dist / _height / _side: m behind / above\n"
        "# his eye / right (- left) (adult; _young: young Link's), third_person_fov: deg; third_person_game_eye: 1 = the game hears / places its camera at\n"
        "# his eye in third person (test); third_person_tilt: deg (+ up); third_person_walls / _follow: 1 = stop at walls /\n"
        "# follow behind while walking; third_person_lag: 0..1; third_person_camera: ours (the mod's, behind him) / game (the\n"
        "# game's own, the mod's walk / turns on top); game_camera_dist: m (0 = its own) / _height / _side: m / _tilt: deg /\n"
        "# _fov: deg (0 = its own): the game's camera in third person. crosshair: aiming (the game's) / always (also a dot)\n");
    o.S("# switch_in / switch_out: s (their curve: [look] glide_start / glide_end); head_hide: 0..1 of\n"
        "# the switch where his head disappears; crosshair_size: px; crosshair_color: red green blue opacity 0..255\n");
    o.S("# third_person_horse: 1 = on the horse the camera behind him takes the third_person_*_horse lines (as those without\n"
        "# _horse; *_horse_young: young Link's), 0 = the same as on the ground (a file without them: 0)\n");
    o.S("mode = "); o.S(FM_WORD[g_fpMode]); o.S("\n");
    PutBlock(o, SB_V1);  // menu v2 step 6 / 8: aiming to first person, the third person camera (adult Link's)
    PutBlock(o, SB_V2);  // 1.12.105: young Link's own (an old file's adult lines set both)
    o.S("third_person_camera = "); o.S(g_tune.tpGame != 0 ? "game" : "ours"); o.S("\n");
    PutBlock(o, SB_V3);  // 1.12.97
    PutBlock(o, SB_V4);
    // 1.10.66: what ends Original style's first person: group words, ztarget, talk
    o.S("# exit: what ends first person in Original style (group words as in [group ...], ztarget, talk)\nexit =");
    for (int g = 0; g < TY_MAX; g++) if (TypeLive(g) && (g_exit & (1ull << g))) { o.S(" "); o.S(g_ty[g].key); }  // Phase B: type keys
    // 1.12.80 (menu v2): EXIT_ZT / EXIT_TALK share the words of the ztarget / talk groups (one menu tick each): once
    if ((g_exit & EXIT_ZT) && !(TypeLive(HF_ZT) && (g_exit & (1ull << HF_ZT)))) o.S(" ztarget");
    if ((g_exit & EXIT_TALK) && !(TypeLive(HF_TALK) && (g_exit & (1ull << HF_TALK)))) o.S(" talk");
    o.S("\ncrosshair = "); o.S(CROSS_WORD[g_view.cross]); o.S("\n");
    PutBlock(o, SB_V5);
    // 1.12.128: the camera distance control (its button and push time: [buttons] zoom)
    o.S("# zoom_speed: m/s, the stick changing the camera distance; zoom_wheel: 1 = the mouse wheel changes it, zoom_wheel_step:\n"
        "# m per notch; zoom_first_person: 1 = all the way in goes to first person (out leaves it); zoom_min / zoom_max: m;\n"
        "# zoom_stick: % of the right stick's way down that leaves first person (the zoom itself starts at once)\n"
        "# recenter_time: s, the re-center button turning the mod's view behind him (0 = at once)\n");
    PutBlock(o, SB_V6);
    o.S("crosshair_color =");
    for (int i = 0; i < 4; i++) { o.S(" "); PutF(o, static_cast<float>(static_cast<int>(g_view.crossCol[i] * 255 + 0.5f))); }
    o.S("\n");
    // 1.12.117: the menu's own settings on every platform (the Switch build has the menu too); menu_input and menu_demo
    // only where a mouse can work the menu (HOST_PC), read everywhere
    if (HOST_PC) {
    // 1.10.85: the menu's "Disable input when in menu" (menu_input 1 = the game keeps the controller while it is open)
    o.S("# menu_input: 1 = the controller keeps playing the game while the menu is open, 0 = the game gets no input\n");
    o.S("menu_input = "); o.S(MenuPassPad() ? "1" : "0"); o.S("\n");
    }
    o.S("# menu_advanced: 1 = the menu shows its Advanced rows\nmenu_advanced = "); o.S(g_menuAdv ? "1" : "0"); o.S("\n");  // R4
    // 1.12.148 (user): the header's link of the two views
    // 1.12.160 (15b): both are the menu header's "Apply to both" ticks (Camera Mode / Link) on every settings tab
    o.S("# menu_link_views: 1 = a menu edit sets First and Third Person alike (header: Camera Mode, Apply to both)\nmenu_link_views = ");
    o.S(g_viewLink ? "1" : "0"); o.S("\n");
    // 1.12.153 (user: remembered): the Actions tab's "Same for both Links"
    o.S("# menu_same_links: 1 = a menu edit sets young and adult Link alike (header: Link, Apply to both)\nmenu_same_links = ");
    o.S(g_ageLink ? "1" : "0"); o.S("\n");
    o.S("# menu_debug: 1 = the menu shows its Debug tab\nmenu_debug = "); o.S(g_menuDebug ? "1" : "0"); o.S("\n");  // 1.12.5
    if (HOST_PC) { o.S("# menu_demo: 1 = the Debug tab's ImGui demo window open\nmenu_demo = "); o.S(g_demo ? "1" : "0"); o.S("\n"); }  // 1.12.78
    if (parts & SP_STATE) {  // R6 (1.12.118): the main file only (a preset does not carry the size of somebody's menu)
        o.S("# menu_size: % (75..300), the menu's text and rows; 150 = default\nmenu_size = "); PutF(o, static_cast<float>(g_menuSize)); o.S("\n");
    }
    // 1.10.75 (phase 9 step 6)
    o.S("\n[move]\n# both ages. back_speed: % of the left stick's push in first person while it points back (not ZL / Z-target);\n"
        "# back_angle: deg, the cone around straight back where back_speed applies in full (it fades to 100 % at the side);\n"
        "# walk_speed: % of the push while the walk button ([buttons] walk) is on. 100 = unchanged; walk_speed_2: the\n"
        "# walk button's second speed (tap / double), 0 = not added; walk_speed_3 unused\n"
        "# walk_ease: s, a walk start turns the body from the view to the walk direction\n"
        "# body_turn: deg, how far the walking body turns from the view at most (the neck's reach; 0 = always faces the view)\n"
        "# body_swing: deg/s, how fast the body swings over when the stick passes the side (forward <-> backwards)\n"
        "# body_follow_time: s, walking, his body catches up with a turn of the view (0 = at once); backwards_from: deg of\n"
        "# stick angle from forward where he walks backwards (90 = side)\n");
    PutBlock(o, SB_M1);
    // snap to target (Controls tab)
    o.S("# snap_to_target: 1 = the game's own: his attacks turn him toward a nearby enemy; 0 = off\n");
    PutBlock(o, SB_M2);
    // menu v2 step 7: the Features grid; old files: mouse_aim / edit_head_turn / edit_body_turn ([look]), walk_on ([recenter])
    o.S("# feature_*: the views each one works in: first_person (through his eyes, any View), third_person (camera behind\n"
        "# him), none. walk_backwards: stick back = backwards facing the view; head_turn / body_turn: turn to your look;\n"
        "# recenter: the view follows where he walks; mouse_aim: the mouse turns the aim\n");
    for (int f = 0; f < FT_N; f++) {
        bool a = SlotFeatLine(f, 0) != 0, b = SlotFeatLine(f, 1) != 0;  // 1.12.160: their reference slots (slots.inc)
        o.S(FEAT_KEY[f]); o.S(" ="); o.S(a ? " first_person" : ""); o.S(b ? " third_person" : ""); o.S(!a && !b ? " none\n" : "\n");
    }
    // 1.10.76: the menu's General look values (were only in hsfp_tune.bin)
    o.S("\n[look]\n# both ages. fov: deg; look_x / look_y: right stick speed 1..10 (5 = default); head_follow: 0..1, how much his\n"
        "# head moves the camera (rolls, hits, flips; 0 = never)\n");
    PutBlock(o, SB_L1);
    // menu v2 step 4: the General tab's rows that were Tune values only
    o.S("# look_smoothing %: soft start / stop of the stick's turn (0 = instant); stick_dead_zone %; head_bob % (0 = steady);\n"
        "# level_horizon 1 = the view never tilts sideways; eye_height cm; head_turn_side / _up / _down deg; glide_start /\n"
        "# glide_end %: how slowly every camera glide and re-center starts / how gently it arrives (0 = full speed);\n"
        "# head_past_neck: third person, the camera past his neck's reach: 0 head stays turned, 1 looks forward, 2 looks at it\n"
        "# invert_up_down / invert_left_right: 1 = the right stick and the mouse turn the other way (every camera, aiming too)\n");
    PutBlock(o, SB_L2);
    // 1.12.16 (user 2026-11-19: everything the menu sets is saved): the Debug tab's values; hide_head_parts is gone
    // (always on; an old line is read and ignored)
    o.S("# show_head: 1 = his head drawn in third person; turn_*: the turn hold (Debug tab)\n"
        // 1.12.78
        "# mouse_aim 1 / 0, mouse_aim_sens deg per count, aim_loop_*: the mouse aim loop (Debug); edit_*: the Debug tab's\n"
        "# Body edits (1 on, 0 off); log: 0 off .. 5 (4 = Record trace log, it stays on at the next start)\n");
    PutBlock(o, SB_L3);  // (mouse_aim, edit_body_turn, edit_head_turn = [move] feature_*: read only)
    PutBlock(o, SB_L4);
    if (parts & SP_STATE) {  // the main file only, not presets: first person on at the next start
        // 1.12.78: kept by itself in oot_immersive_camera_state.txt (every change); this line counts only without that file
        o.S("# first_person: 1 = first person on at the start; kept by itself in oot_immersive_camera_state.txt since 1.12.78\n"
            "# (written on every change); this line counts only while that file is missing\nfirst_person = ");
        o.S(s.toggled ? "1" : "0"); o.S("\n");
    }
    }
    PutSlots(o, parts);  // 1.12.157 (phase 15a): the settings' [slot] sections, only values that differ from the lines above
    // 1.12.153: slots 2 / 3 = third person (SLOT_WORD): only their action settings, only when they differ from first person
    // 1.12.160 (15b): and their item / shield sections, only those that differ from first person's
    for (int a = 0; (parts & (SP_CAM | SP_POSE)) && a < SLOT_N; a++) {
      bool acts = (parts & SP_CAM) && (a < 2 || !SlotSame(a, a - 2));
      bool poses = (parts & SP_POSE) && (a < 2 || !PoseSame(a, a - 2));
      if (!acts && !poses) continue;
      o.S("\n\n[age "); o.S(SLOT_WORD[a]); o.S("]\n");
      if (a >= 2) o.S("# third person: the settings that apply while the camera is behind him (Camera Mode: Third Person);\n"
                      "# [item] / [shield] only where they differ from first person (the others: as first person)\n");
      if (poses) {  // 1.10.77
        if (!a) o.S("# [item bow] (young: slingshot) / [item hookshot] / [item boomerang]: arm_turn / arm_tilt deg (bow only: both arms\n"
                    "# about the chest, + left / + up), upper_arm_turn / _tilt and forearm_turn / _tilt deg (the holding arm at the\n"
                    "# shoulder / elbow, + left / + up; written when not 0), item_turn_x / y / z deg and item_shift_x / y / z cm\n"
                    "# (the item's own axes; the hand is fixed per item since 1.12.78, a hand line is ignored). [shield]: follow_x /\n"
                    "# up / down % of the view's angle,\n"
                    "# limit_* deg (<= 50), speed deg/s (0 = at once), shift_up / fwd / side cm (his right arm)\n"
                    // 1.12.77 (step 3)
                    "# Other items (only the ones you added): [item <word>] with item_*, applied while he holds it:\n"
                    "# bottle_drink / _catch / _out / _fill / _show, bottle, deku_stick, sword, biggoron, hammer, fishing_rod,\n"
                    "# bombchu, bomb, ocarina\n");
        for (int i = 0; i < IT_N; i++) {
            // 1.12.77 (step 3): the aiming items always (as before); the others when listed, without the arm keys
            if (a < 2 ? !ITEMS[i].aim && !g_itemOn[a][i] : ItemSlotSame(a, a - 2, i)) continue;
            o.S("[item "); o.S(ITEMS[i].word); o.S("]\n");
            int k0 = i == IT_BOW ? 0 : 2;  // ITEM_KEYS[0..1]: arm_turn / arm_tilt (1.12.188: the bow / slingshot only)
            constexpr int kN = static_cast<int>(sizeof ITEM_KEYS / sizeof ITEM_KEYS[0]);
            PutPose(o, &g_item[a][i], ITEM_KEYS + k0, kN - ITEM_KEYS_ARM - k0);
            // 1.12.187: the holding arm's keys, aiming items only, when not 0
            if (ITEMS[i].aim)
                for (int k = kN - ITEM_KEYS_ARM; k < kN; k++) {
                    float v; __builtin_memcpy(&v, reinterpret_cast<const u8*>(&g_item[a][i]) + ITEM_KEYS[k].off, 4);
                    if (v != 0) PutPose(o, &g_item[a][i], ITEM_KEYS + k, 1);
                }
        }
        if (a < 2 || !ShieldSlotSame(a, a - 2)) {
            o.S("[shield]\n");
            PutPose(o, &g_shield[a], SHIELD_KEYS, sizeof SHIELD_KEYS / sizeof SHIELD_KEYS[0]);
        }
      }
      if (!acts) continue;
      if (g_allMask[a] || g_allRcMask[a]) {  // 1.12.113 All actions (only when set)
          o.S("\n[all]\n# All actions: defaults for every group that keeps its built-in value of a line (its own value wins)\n");
          for (int f = 0; f < PF_COUNT; f++) if (g_allMask[a] & (1u << f)) PutField(o, g_all[a], f);  // 1.12.131: was f < PF_OG
          PutRc(o, g_allRc[a], g_allRcMask[a]);
      }
      // Phase B: one [group <key>] per action type (built-in or added, not removed); every action / state / clip in the
      // type it sits in now, those not placed yet below
      for (int g = 0; g < TY_MAX; g++) {
        if (!TypeLive(g)) continue;
        o.S("\n[group "); o.S(g_ty[g].key); o.S("]\n");
        int n = g_memN;
        if (!a && !(parts & SP_HASH)) {  // the member list once (the same for both)
            o.S("# states:");
            for (int i = 0; i < n; i++) if (g_mem[i].kind == K_STATE && MemType(i) == g) { o.S(" "); o.S(g_mem[i].name); }
            o.S("\n");
        }
        for (int f = 0; f < PF_COUNT; f++) {  // a glide softness of General (< 0): no line (1.12.131: was f < PF_OG)
            const Prof& gp = g_grp[a][g];      // 1.12.121: a Neck range < 0 (the base one) neither
            if (f == PF_OG && gp.og == DefaultProf(g).og) continue;  // 1.12.131: Game's camera only when on; (2026-12-06) only when not the group's default (cutscenes: on)
            if (f == PF_STEER && gp.steer == ST_AUTO) continue;  // 1.12.138: Steering only when set
            if ((f == PF_GS && gp.gS < 0) || (f == PF_GE && gp.gE < 0) || (f == PF_NY && gp.nY < 0) || (f == PF_NU && gp.nU < 0) || (f == PF_ND && gp.nD < 0) || (f == PF_NR && gp.nR < 0)) continue;
            PutField(o, gp, f);
        }
        PutRc(o, g_grpRc[a][g], g_grpRcMask[a][g]);
        for (int r = 0; r < HF_RULES; r++) {
            if (RuleType(r) != g || (!g_act[a][r].mask && !g_act[a][r].rcMask)) continue;
            o.S("[action "); o.S(HF_NAMES[r].clip ? HF_NAMES[r].clip : HF_NAMES[r].n); o.S("]\n");
            for (int f = 0; f < PF_COUNT; f++) if (g_act[a][r].mask & (1u << f)) PutField(o, g_act[a][r].p, f);
            PutRc(o, g_act[a][r].rc, g_act[a][r].rcMask);
        }
        for (int i = 0; i < n && !(parts & SP_HASH); i++) {
            const Member& m = g_mem[i];
            if ((!m.mask[a] && !m.rcMask[a]) || MemType(i) != g) continue;
            o.S(m.kind == K_STATE ? "[state " : "[clip "); o.S(m.name); o.S("]");
            if (m.kind == K_CLIP && m.parent[0]) { o.S("   # in "); o.S(m.parent); }
            o.S("\n");
            for (int f = 0; f < PF_COUNT; f++) if (m.mask[a] & (1u << f)) PutField(o, m.p[a], f);
            PutRc(o, m.rc[a], m.rcMask[a]);
        }
      }
      int n = g_memN;  // overrides of names not placed in a group yet (from the file, not seen yet)
      for (int i = 0; i < n; i++) {
        const Member& m = g_mem[i];
        if (!m.mask[a] && !m.rcMask[a]) continue;
        if (parts & SP_HASH) {  // every state's / clip's own lines, wherever its block stands
            Out t{nullptr, 0, 0};
            t.S(SLOT_WORD[a]); t.S(m.kind == K_STATE ? " state " : " clip "); t.S(m.name); t.S(":");
            for (int f = 0; f < PF_COUNT; f++) if (m.mask[a] & (1u << f)) PutField(t, m.p[a], f);
            PutRc(t, m.rc[a], m.rcMask[a]);
            o.sum += t.h;
            continue;
        }
        if (MemType(i) >= 0) continue;  // Phase B: not placed in a type yet
        o.S(m.kind == K_STATE ? "\n[state " : "\n[clip "); o.S(m.name); o.S("]\n");
        for (int f = 0; f < PF_COUNT; f++) if (m.mask[a] & (1u << f)) PutField(o, m.p[a], f);
        PutRc(o, m.rc[a], m.rcMask[a]);
      }
    }
    if (cap) buf[o.n < cap ? o.n : cap - 1] = 0;
    if (hash) *hash = o.h ^ (o.sum * 0x9E3779B97F4A7C15ull);
    return o.n;
}
// 1.12.119 (user: show that changes are not saved yet): what Save would write now, as a hash, against that hash when
// the settings file was last read or saved. Not in it: first person on / off and (1.12.147) the camera distances (the
// state file keeps those by itself).
// Menu size is (a main-file line outside SP_ALL)
u64 g_savedHash; bool g_savedKnown;
u64 SettingsHash() {
    u64 h = 0;
    SettingsText(nullptr, 0, SP_ALL | SP_HASH, &h);
    return h ^ (static_cast<u64>(g_menuSize) * 0xC2B2AE3D27D4EB4Full);
}
void SettingsMarkSaved() { g_savedHash = SettingsHash(); g_savedKnown = true; }   // after a load or a save of the main file
bool SettingsUnsaved() {
    if (!g_savedKnown) SettingsMarkSaved();   // no file read yet: what runs now is the start
    return SettingsHash() != g_savedHash;
}
bool WordEq(const char* a, int n, const char* w) { int i = 0; while (i < n && w[i] && a[i] == w[i]) i++; return i == n && !w[i]; }
float ParseF(const char* a, int n) {
    float v = 0, sc = 0; bool neg = false;
    for (int i = 0; i < n; i++) {
        char c = a[i];
        if (c == '-') neg = true;
        else if (c == '.') sc = 1;
        else if (c >= '0' && c <= '9') { if (sc > 0) { sc *= 0.1f; v += (c - '0') * sc; } else v = v * 10 + (c - '0'); }
    }
    return neg ? -v : v;
}
// the whole file: what it doesn't name keeps the defaults (overrides it doesn't list are dropped). v1 files (1.10.48-50):
// old keys / words, shares 0..1, smooth = 1 - calm, eye offsets in m
// 1.10.61 [buttons] line: name = buttons trigger seconds pc_key
bool ParseBind(const char* a, const char* z) {
    const char* k = a; while (k < z && *k != ' ' && *k != '=') k++;
    int i = 0; while (i < B_N && !WordEq(a, static_cast<int>(k - a), BIND_KEY[i])) i++;
    if (i == B_N) return false;
    const char* tok[4]; int tl[4], n = 0;
    for (const char* p = k; p < z && n < 4;) {
        while (p < z && (*p == ' ' || *p == '=')) p++;
        if (p >= z || *p == '#' || *p == ';') break;
        tok[n] = p; while (p < z && *p != ' ') p++; tl[n] = static_cast<int>(p - tok[n]); n++;
    }
    if (n < 2) return false;
    Bind b = BIND_DEF[i]; b.mask = 0;
    bool none = WordEq(tok[0], tl[0], "none");  // 1.10.75 walk; 1.12.91 every binding
    for (const char* p = tok[0]; !none && p < tok[0] + tl[0];) {
        const char* q = p; while (q < tok[0] + tl[0] && *q != '+') q++;
        int w = 0; while (w < 16 && !WordEq(p, static_cast<int>(q - p), BTN_NAME[w])) w++;
        if (w == 16) return false;
        b.mask |= 1ull << w;
        p = q + 1;
    }
    int tr = 0; while (tr < 3 && !WordEq(tok[1], tl[1], TRIG_WORD[tr])) tr++;
    if (tr == 3 || (!b.mask && !none)) return false;
    b.trig = tr;
    if (n > 2) b.time = fminf(fmaxf(ParseF(tok[2], tl[2]), 0.1f), 5.f);
    if (n > 3) b.key = static_cast<int>(ParseF(tok[3], tl[3]));
    // 1.12.167 (user): the menu binding may be none (was 1.12.91: kept a way to open it; the shared Mod Menu opens by itself)
    g_bind[i] = b;
    return true;
}
// 1.10.76: which parts a settings / preset text holds (by its section lines)
[[maybe_unused]] int SettingsParts(const char* t) {  // Switch: no presets
    int parts = 0;
    for (const char* q = t; *q; q++) {
        if (*q != '[' || (q > t && q[-1] != '\n')) continue;
        const char* p = q + 1; const char* e = p; while (*e && *e != ' ' && *e != ']' && *e != '\n') e++;
        int l = static_cast<int>(e - p);
        // 1.10.77: [age] alone names no part (an items-only preset has [age] lines too)
        if (WordEq(p, l, "group") || WordEq(p, l, "action") || WordEq(p, l, "state") || WordEq(p, l, "clip") ||
            WordEq(p, l, "types") || WordEq(p, l, "all")) parts |= SP_CAM;  // Phase B: [types] = camera lines too
        else if (WordEq(p, l, "item") || WordEq(p, l, "shield")) parts |= SP_POSE;
        else if (WordEq(p, l, "recenter")) parts |= SP_RC;
        else if (WordEq(p, l, "buttons")) parts |= SP_BTN;
        else if (WordEq(p, l, "view") || WordEq(p, l, "move") || WordEq(p, l, "look")) parts |= SP_LOOK;
    }
    return parts;
}
// Phase B [types] (PutTypes), read before the rest of the file (so [group <key>] and the exit words find added types,
// wherever the section stands): round 0 the types (type / name / removed), round 1 the moves. Returns the lines not
// understood
int ParseTypes(const char* t) {
    int bad = 0;
    for (int round = 0; round < 2; round++) {
        bool in = false;
        for (const char* p = t; *p;) {
            const char* e = p; while (*e && *e != '\n') e++;
            const char* a = p; while (a < e && (*a == ' ' || *a == '\t')) a++;
            const char* z = e; while (z > a && (z[-1] == ' ' || z[-1] == '\t' || z[-1] == '\r')) z--;
            p = *e ? e + 1 : e;
            if (a >= z || *a == '#' || *a == ';') continue;
            if (*a == '[') { in = WordEq(a, static_cast<int>(z - a), "[types]"); continue; }
            if (!in) continue;
            // <word> [<name>] = <value>
            const char* w = a; while (w < z && *w != ' ' && *w != '=') w++;
            const char* n = w; while (n < z && *n == ' ') n++;
            const char* ne = n; while (ne < z && *ne != ' ' && *ne != '=') ne++;
            const char* v = ne; while (v < z && (*v == ' ' || *v == '=')) v++;
            const char* ve = v; while (ve < z && *ve != '#' && *ve != ';') ve++;
            while (ve > v && ve[-1] == ' ') ve--;
            int wl = static_cast<int>(w - a), nl = static_cast<int>(ne - n), vl = static_cast<int>(ve - v);
            bool ok = true, move = WordEq(a, wl, "action") || WordEq(a, wl, "state") || WordEq(a, wl, "clip");
            if (round != (move ? 1 : 0)) continue;  // each line in its round (an unknown word in round 0)
            if (WordEq(a, wl, "type") || WordEq(a, wl, "name") || WordEq(a, wl, "removed")) {
                if (*a == 't') ok = vl > 0 && TypeAddKey(n, nl, v, vl) >= 0;
                else if (*a == 'n') {
                    int ty = TypeByKey(n, nl);
                    ok = ty >= 0 && vl > 0;
                    if (ok) { int k = vl < static_cast<int>(sizeof g_ty[ty].name) ? vl : static_cast<int>(sizeof g_ty[ty].name) - 1; for (int i = 0; i < k; i++) g_ty[ty].name[i] = v[i]; g_ty[ty].name[k] = 0; }
                } else {
                    for (const char* q = v; q < ve;) {  // keys separated by spaces; Other and Cutscenes stay
                        while (q < ve && *q == ' ') q++;
                        const char* qe = q; while (qe < ve && *qe != ' ') qe++;
                        int ty = qe > q ? TypeByKey(q, static_cast<int>(qe - q)) : -1;
                        if (ty >= 0 && ty < HF_COUNT && ty != HF_OTHER && ty != HF_CUT) { g_ty[ty].removed = true; g_exit &= ~TypeExitBits(ty); }
                        else if (qe > q) ok = false;
                        q = qe;
                    }
                }
            } else if (move) {
                int ty = TypeByKey(v, vl);
                ok = TypeLive(ty) && nl > 0 && nl < 56;
                if (ok && *a == 'a') {  // the rule by its key ([action] words); a ranged-only rule never (LockOn: the Z-target one)
                    int r = 0;
                    while (r < HF_RULES && (HF_NAMES[r].ranged || !HF_NAMES[r].n[0] || !WordEq(n, nl, HF_NAMES[r].clip ? HF_NAMES[r].clip : HF_NAMES[r].n))) r++;
                    ok = r < HF_RULES;
                    if (ok) g_ruleTy[r] = static_cast<s8>(ty == HF_NAMES[r].group ? -1 : ty);
                } else if (ok) {
                    char name[56]; for (int i = 0; i < nl; i++) name[i] = n[i]; name[nl] = 0;
                    bool st = *a == 's';
                    int i = MemberGet(st ? K_STATE : K_CLIP, name, nullptr, st ? HfGroup(name) : -1);
                    ok = i >= 0;
                    if (ok) g_mem[i].type = static_cast<s8>(ty);
                }
            } else ok = false;
            if (!ok) {
                bad++;
                FP_LOG("[oot_first_person] settings [types]: not understood: %.*s", static_cast<int>(z - a), a);
            }
        }
    }
    return bad;
}
// parts: what is reset to the defaults first (the main file: all; a preset: the parts it holds, the rest stays)
int g_setBad;  // lines the last ParseSettings did not understand (the offline settings test reads it)
void ParseSettings(const char* t, int parts = SP_ALL) {
    if (parts & SP_CAM) DefaultSettings();
    if (parts & SP_POSE) DefaultPoses();
    if (parts & SP_BTN) for (int i = 0; i < B_N; i++) g_bind[i] = BIND_DEF[i];
    if (parts & SP_LOOK) {
        g_fpMode = FM_IMM; g_view = VIEW_DEF; g_exit = EXIT_DEF;
        SetLoadDefaults();  // R3: every [view] / [move] / [look] value of the table (not the SF_KEEP ones, as before)
        Tune def; g_tune.rollMode = def.rollMode; g_tune.tpGame = def.tpGame;
        for (int f = 0; f < FT_N; f++) for (int v = 0; v < 2; v++) g_tune.*FEAT[f][v] = def.*FEAT[f][v];  // menu v2 step 7
    }
    bool oldTogAim = false;  // menu v2 step 6: mode = toggle_aim (= Original style without exits, aiming to first person)
    bool v1 = true, v4 = false;
    // 1.12.78 (user: settings never lost by a new build): the header's "settings v<N>" counts, any N >= 4 is v4 or newer
    // (was: the first "v2 " .. "v4 " anywhere: a later "v5" header would have run every old-file migration again on each
    // load); files without that header as before
    int ver = 0;
    for (const char* q = t; *q && !ver; q++)
        if (q[0] == 's' && IsPre(q, "settings v") &&q[10] >= '1' && q[10] <= '9')
            for (const char* d = q + 10; *d >= '0' && *d <= '9'; d++) ver = ver * 10 + (*d - '0');
    if (ver) { v1 = ver < 2; v4 = ver >= 4; }
    else for (const char* q = t; *q; q++) if (q[0] == 'v' && q[1] >= '2' && q[1] <= '4' && q[2] == ' ') { v1 = false; v4 = q[1] == '4'; break; }
    FP_LOG("[oot_first_person] settings: file v%d%s (%s)", ver ? ver : v4 ? 4 : v1 ? 1 : 2, ver ? "" : " (no header version)",
           v4 ? "current: no migration" : "older: Look limit / re-center lines brought to v4 below");
    // 1.12.76 (step 2): the group section of each age now (-1 none), groups whose re-center lines the file sets, the
    // situations' old [recenter] keys read
    int curG[SLOT_N] = {-1, -1, -1, -1};
    bool third[2] = {};  // 1.12.153: the file has [age young_third] / [age adult_third]
    u8 rcSet[SLOT_N][TY_MAX] = {}; bool sitKey[HF_COUNT] = {};  // Phase B: rcSet per action type
    // 1.10.53: the section's profile per age; ages = the [age] part now (-1 before any: both, v1 / v2 files)
    Prof* curA[SLOT_N] = {}; u32* maskA[SLOT_N] = {};
    RcProf* curR[SLOT_N] = {}; u8* maskR[SLOT_N] = {};  // 1.12.8 the section's re-center lines
    void* curP[SLOT_N] = {}; const PoseKey* poseKeys = nullptr; int poseN = 0;  // 1.10.77 [item ...] / [shield]
    bool itemRead[SLOT_N][IT_N] = {}, shieldRead[SLOT_N] = {};  // 1.12.160: a third person slot without its section = first person's
    int age = -1;
    int slotSec = -1; g_slotPendN = 0;  // 1.12.157: the [slot <word>] section now (slots.inc), its lines kept for the end
    bool inRc = false, inBtn = false, inView = false;
    int line = 0, bad = 0;
    if (parts & SP_CAM) bad += ParseTypes(t);  // Phase B: the sorting first (after the resets above)
    while (*t) {
        line++;
        const char* e = t;
        while (*e && *e != '\n') e++;
        const char* a = t;
        while (a < e && (*a == ' ' || *a == '\t' || *a == '\r')) a++;
        const char* z = e;
        while (z > a && (z[-1] == ' ' || z[-1] == '\t' || z[-1] == '\r')) z--;
        if (a < z && *a != '#' && *a != ';') {
            if (*a == '[') {
                const char* p = a + 1;
                const char* q = p; while (q < z && *q != ' ' && *q != ']') q++;
                const char* nm = q; while (nm < z && *nm == ' ') nm++;
                const char* ne = nm; while (ne < z && *ne != ']' && *ne != ' ') ne++;
                int nl = static_cast<int>(ne - nm);
                for (int a = 0; a < SLOT_N; a++) { curA[a] = nullptr; maskA[a] = nullptr; curP[a] = nullptr; curR[a] = nullptr; maskR[a] = nullptr; curG[a] = -1; }
                inRc = WordEq(p, static_cast<int>(q - p), "recenter");
                inBtn = WordEq(p, static_cast<int>(q - p), "buttons");
                inView = WordEq(p, static_cast<int>(q - p), "view") || WordEq(p, static_cast<int>(q - p), "move") ||  // 1.10.75: [move] too
                         WordEq(p, static_cast<int>(q - p), "look");  // 1.10.76
                bool ageLine = inRc || inBtn || inView || WordEq(p, static_cast<int>(q - p), "types");  // Phase B: [types] read by ParseTypes
                slotSec = -1;
                if (WordEq(p, static_cast<int>(q - p), "slot"))  // 1.12.157: names no age / group (an unknown word: unknown section)
                    for (int a = 0; a < SLOT_N; a++) if (WordEq(nm, nl, SLOT_WORD[a])) { slotSec = a; ageLine = true; }
                if (WordEq(p, static_cast<int>(q - p), "age")) {
                    for (int a = 0; a < SLOT_N; a++) if (WordEq(nm, nl, SLOT_WORD[a])) { age = a; ageLine = true; }
                }
                // 1.12.160: a third person part holds action settings (then all of them, as written since 1.12.153) only
                // with an action section in it; one with only [item] / [shield] sections leaves them as first person
                if (age >= 2 && (WordEq(p, static_cast<int>(q - p), "group") || WordEq(p, static_cast<int>(q - p), "all") ||
                                 WordEq(p, static_cast<int>(q - p), "action") || WordEq(p, static_cast<int>(q - p), "state") ||
                                 WordEq(p, static_cast<int>(q - p), "clip"))) third[age - 2] = true;
                for (int a = 0; a < SLOT_N && !ageLine; a++) {
                    if (age >= 0 && a != age) continue;
                    if (WordEq(p, static_cast<int>(q - p), "group")) {
                        if (int g = TypeByKey(nm, nl); g >= 0) { curA[a] = &g_grp[a][g]; curR[a] = &g_grpRc[a][g]; maskR[a] = &g_grpRcMask[a][g]; curG[a] = g; }  // Phase B: any type's key
                    } else if (WordEq(p, static_cast<int>(q - p), "all")) {  // 1.12.113 All actions
                        curA[a] = &g_all[a]; maskA[a] = &g_allMask[a]; curR[a] = &g_allRc[a]; maskR[a] = &g_allRcMask[a];
                    } else if (WordEq(p, static_cast<int>(q - p), "item")) {  // 1.10.77
                        // 1.12.77 (step 3): any word of ITEMS; a non-aiming item's section lists its entry
                        for (int i = 0; i < IT_N; i++) if (WordEq(nm, nl, ITEMS[i].word)) { curP[a] = &g_item[a][i]; g_itemOn[a][i] = true; itemRead[a][i] = true; }
                        poseKeys = ITEM_KEYS; poseN = sizeof ITEM_KEYS / sizeof ITEM_KEYS[0];
                    } else if (WordEq(p, static_cast<int>(q - p), "shield")) {
                        curP[a] = &g_shield[a]; shieldRead[a] = true;
                        poseKeys = SHIELD_KEYS; poseN = sizeof SHIELD_KEYS / sizeof SHIELD_KEYS[0];
                    } else if (WordEq(p, static_cast<int>(q - p), "action")) {
                        for (int r = 0; r < HF_RULES; r++)
                            if (WordEq(nm, nl, HF_NAMES[r].clip ? HF_NAMES[r].clip : HF_NAMES[r].n)) { curA[a] = &g_act[a][r].p; maskA[a] = &g_act[a][r].mask; curR[a] = &g_act[a][r].rc; maskR[a] = &g_act[a][r].rcMask; break; }
                    } else if (nl > 0 && nl < 56 && (WordEq(p, static_cast<int>(q - p), "state") || WordEq(p, static_cast<int>(q - p), "clip"))) {
                        char name[56]; for (int i = 0; i < nl; i++) name[i] = nm[i]; name[nl] = 0;
                        bool st = *p == 's';
                        int i = MemberGet(st ? K_STATE : K_CLIP, name, nullptr, st ? HfGroup(name) : -1);
                        if (i >= 0) { curA[a] = &g_mem[i].p[a]; maskA[a] = &g_mem[i].mask[a]; curR[a] = &g_mem[i].rc[a]; maskR[a] = &g_mem[i].rcMask[a]; }
                    }
                    if (curA[a] && maskA[a]) { *curA[a] = Prof{}; *maskA[a] = 0; }
                    if (curR[a]) { *curR[a] = RC_EDEF; *maskR[a] = 0; if (curG[a] >= 0) GroupRcReset(a, curG[a]); }  // 1.12.76: a group from its defaults
                }
                if (!ageLine && !curA[0] && !curA[1] && !curA[2] && !curA[3] && !curP[0] && !curP[1] && !curP[2] && !curP[3]) { bad++; FP_LOG("[oot_first_person] settings line %d: unknown section", line); }
            } else if (slotSec >= 0) {  // 1.12.157: key = value of a slot row (its own key), taken over after the plain lines
                const char* k = a; while (k < z && *k != ' ' && *k != '=') k++;
                const char* v = k; while (v < z && (*v == ' ' || *v == '=')) v++;
                const char* c = v; while (c < z && *c != '#' && *c != ';' && *c != ' ') c++;
                int si = SlotFind(a, static_cast<int>(k - a));
                if (si < 0 || c <= v) { bad++; FP_LOG("[oot_first_person] settings line %d: not understood", line); }
                else if ((parts & SlotPart(SET[si])) && g_slotPendN < SET_N * SLOT_N)  // a part not loaded: read, left alone
                    g_slotPend[g_slotPendN++] = {static_cast<s16>(si), static_cast<u8>(slotSec), SetConv(SET[si], ParseF(v, static_cast<int>(c - v)))};
            } else if (curP[0] || curP[1] || curP[2] || curP[3]) {  // 1.10.77: key = value of ITEM_KEYS / SHIELD_KEYS
                const char* k = a; while (k < z && *k != ' ' && *k != '=') k++;
                const char* v = k; while (v < z && (*v == ' ' || *v == '=')) v++;
                const char* c = v; while (c < z && *c != '#' && *c != ';' && *c != ' ') c++;
                int i = 0;
                while (i < poseN && !WordEq(a, static_cast<int>(k - a), poseKeys[i].key)) i++;
                if (i < poseN && c > v) {
                    const PoseKey& pk = poseKeys[i];
                    // 1.12.78: an item's hand is fixed (ITEMS[].hand): an old file's hand line is read and left unused
                    float x = StrEq(pk.key, "hand") ? 0.f : fminf(fmaxf(ParseF(v, static_cast<int>(c - v)), pk.lo), pk.hi) / pk.scale;
                    for (int a2 = 0; a2 < SLOT_N; a2++) if (curP[a2]) __builtin_memcpy(static_cast<u8*>(curP[a2]) + pk.off, &x, 4);
                } else { bad++; FP_LOG("[oot_first_person] settings line %d: not understood", line); }
            } else if (inView) {  // 1.10.63: mode / switch_time / crosshair
                const char* k = a; while (k < z && *k != ' ' && *k != '=') k++;
                const char* v = k; while (v < z && (*v == ' ' || *v == '=')) v++;
                const char* c = v; while (c < z && *c != '#' && *c != ';' && *c != ' ') c++;
                int kl = static_cast<int>(k - a), vl = static_cast<int>(c - v);
                bool ok = false;
                auto num = [&](float lo, float hi) { return fminf(fmaxf(ParseF(v, vl), lo), hi); };
                if (WordEq(a, kl, "mode")) {
                    for (int i = 0; i < FM_N; i++) if (WordEq(v, vl, FM_WORD[i])) { g_fpMode = i; ok = true; }
                    // menu v2 step 6: older words. always = First person; toggle_aim = Original style, aiming to first
                    // person, no exits (set after the loop: the exit line comes later). 1.12.147: first_person /
                    // third_person (the views before Immersive Camera) / always = Immersive Camera
                    if (WordEq(v, vl, "always") || WordEq(v, vl, "first_person") || WordEq(v, vl, "third_person")) { g_fpMode = FM_IMM; ok = true; }
                    if (WordEq(v, vl, "toggle_aim")) { g_fpMode = FM_ORIGINAL; g_tune.aimToFp = 1; oldTogAim = ok = true; }
                }
                // R3: a plain value of the table (SET, registry.inc); an empty value is not understood
                else if (int si = SetFind(a, kl, false); si >= 0) { if (vl > 0) { SetRead(SET[si], ParseF(v, vl)); ok = true; } }
                else if (SetGone(a, kl)) ok = true;  // lines of older files that mean nothing any more
                else if (WordEq(a, kl, "third_person_camera")) {
                    if (WordEq(v, vl, "ours")) { g_tune.tpGame = 0; ok = true; }
                    else if (WordEq(v, vl, "game")) { g_tune.tpGame = 1; ok = true; }
                }
                // the old third person tick (Debug / View, 1.10.57-1.12.80): m behind, 0 = off; on = View Third person
                else if (WordEq(a, kl, "third_person")) {
                    float d = num(0, 6);
                    if (d > 0) { g_fpMode = FM_IMM; g_tune.tpDist = g_tune.tpDistY = fmaxf(d, 1.f); }
                    ok = true;
                }
                else if (WordEq(a, kl, "crosshair")) { for (int i = 0; i < 2; i++) if (WordEq(v, vl, CROSS_WORD[i])) { g_view.cross = i; ok = true; } }
                // old files: the glide shape -> the softness ([look] glide_start / _end, written after it, win). smooth was the
                // default (in every file): the new defaults; linear = 0 / 0; soft_end (fast start, soft arrival) = 0 / 67 %
                else if (WordEq(a, kl, "curve")) {
                    for (int i = 0; i < 3; i++) if (WordEq(v, vl, CV_WORD[i])) {
                        Tune def; ok = true;
                        g_tune.glideStart = i ? 0.f : def.glideStart; g_tune.glideEnd = i == 1 ? 0.f : i == 2 ? 0.67f : def.glideEnd;
                    }
                }
                else if (vl <= 0) { if (WordEq(a, kl, "exit")) { g_exit = 0; ok = true; } }
                else if (WordEq(a, kl, "switch_time")) { g_view.swIn = g_view.swOut = num(0, 2); ok = true; }  // 1.10.63 files
                else if (WordEq(a, kl, "exit")) {  // 1.10.66: words separated by spaces
                    g_exit = 0; ok = true;
                    for (const char* q = v; q < z && *q != '#' && *q != ';';) {
                        while (q < z && *q == ' ') q++;
                        const char* qe = q; while (qe < z && *qe != ' ' && *qe != '#') qe++;
                        int ql = static_cast<int>(qe - q);
                        if (ql > 0) {
                            bool f = false;
                            if (int g = TypeByKey(q, ql); g >= 0) { g_exit |= 1ull << g; f = true; }  // Phase B: any type's key
                            if (WordEq(q, ql, "ztarget")) { g_exit |= EXIT_ZT; f = true; }
                            if (WordEq(q, ql, "talk")) { g_exit |= EXIT_TALK; f = true; }
                            if (!f) ok = false;
                        }
                        q = qe;
                    }
                }
                else if (WordEq(a, kl, "menu_input")) { MenuSetPassPad(num(0, 1) >= 0.5f); ok = true; }  // 1.10.85
                else if (WordEq(a, kl, "menu_advanced")) { g_menuAdv = num(0, 1) >= 0.5f; ok = true; }  // R4 (1.12.111)
                else if (WordEq(a, kl, "menu_link_views")) { g_viewLink = num(0, 1) >= 0.5f; ok = true; }  // 1.12.148
                else if (WordEq(a, kl, "menu_same_links")) { g_ageLink = num(0, 1) >= 0.5f; ok = true; }  // 1.12.153
                else if (WordEq(a, kl, "menu_debug")) { g_menuDebug = num(0, 1) >= 0.5f; ok = true; }  // 1.12.5
                else if (WordEq(a, kl, "menu_demo")) { g_demo = num(0, 1) >= 0.5f; ok = true; }  // 1.12.78
                else if (WordEq(a, kl, "menu_size")) { g_menuSize = static_cast<int>(num(MENU_SIZE_MIN, MENU_SIZE_MAX) + 0.5f); ok = true; }  // R6 (1.12.118)
                else if (int f = FeatKey(a, kl); f >= 0) {  // menu v2 step 7: words first_person / third_person / none
                    g_tune.*FEAT[f][0] = g_tune.*FEAT[f][1] = 0; ok = true;
                    for (const char* q = v; q < z && *q != '#' && *q != ';';) {
                        while (q < z && *q == ' ') q++;
                        const char* qe = q; while (qe < z && *qe != ' ' && *qe != '#' && *qe != ';') qe++;
                        int ql = static_cast<int>(qe - q);
                        if (WordEq(q, ql, "first_person")) g_tune.*FEAT[f][0] = 1;
                        else if (WordEq(q, ql, "third_person")) g_tune.*FEAT[f][1] = 1;
                        else if (ql > 0 && !WordEq(q, ql, "none") && !WordEq(q, ql, "game_camera")) ok = false;  // game_camera: later
                        q = qe;
                    }
                }
                else if (WordEq(a, kl, "first_person")) { if (parts & SP_STATE) s.toggled = num(0, 1) >= 0.5f; ok = true; }
                else if (WordEq(a, kl, "crosshair_color")) {  // four numbers 0..255
                    const char* q = v; int n = 0;
                    while (q < z && n < 4 && *q != '#' && *q != ';') {
                        while (q < z && *q == ' ') q++;
                        const char* qe = q; while (qe < z && *qe != ' ' && *qe != '#') qe++;
                        if (qe > q) g_view.crossCol[n++] = fminf(fmaxf(ParseF(q, static_cast<int>(qe - q)) / 255.f, 0.f), 1.f);
                        q = qe;
                    }
                    ok = n >= 3;
                }
                if (!ok) { bad++; FP_LOG("[oot_first_person] settings line %d: not understood", line); }
            } else if (inBtn) {
                if (!ParseBind(a, z)) { bad++; FP_LOG("[oot_first_person] settings line %d: not understood", line); }
            } else if (inRc) {  // 1.10.58: key = value
                const char* k = a; while (k < z && *k != ' ' && *k != '=') k++;
                const char* v = k; while (v < z && (*v == ' ' || *v == '=')) v++;
                const char* c = v; while (c < z && *c != '#' && *c != ';') c++;
                while (c > v && c[-1] == ' ') c--;
                // R3: a walking re-center value of the table, or a situation's old key (files before 1.12.76: into g_oldRc,
                // then into its group's lines below)
                int kl = static_cast<int>(k - a), si = SetFind(a, kl, true), oi = si < 0 ? OldRcFind(a, kl) : -1;
                if (si >= 0 && c > v) SetRead(SET[si], ParseF(v, static_cast<int>(c - v)));
                else if (oi >= 0 && c > v) { g_oldRc.*OLD_RC[oi].f = ParseF(v, static_cast<int>(c - v)); sitKey[OLD_RC[oi].grp] = true; }
                else { bad++; FP_LOG("[oot_first_person] settings line %d: not understood", line); }
            } else if (curA[0] || curA[1] || curA[2] || curA[3]) {
                const char* k = a; while (k < z && *k != ' ' && *k != '=') k++;
                const char* v = k; while (v < z && (*v == ' ' || *v == '=')) v++;
                const char* c = v; while (c < z && *c != '#' && *c != ';') c++;
                while (c > v && c[-1] == ' ') c--;
                int kl = static_cast<int>(k - a), f = 0;
                // 1.12.8 rc_* lines
                int rf = 0; while (rf < RE_N && !WordEq(a, kl, RC_EF[rf].key)) rf++;
                if (rf < RE_N) {
                    const RcField& ef = RC_EF[rf];
                    int vl = static_cast<int>(c - v);
                    bool rok = vl > 0;
                    float x = 0;
                    if (ef.kind == 2) { rok = WordEq(v, vl, "while") || WordEq(v, vl, "after"); x = WordEq(v, vl, "after") ? 1.f : 0.f; }
                    else if (ef.kind == 1) x = ParseF(v, vl) >= 0.5f ? 1.f : 0.f;
                    else x = fminf(fmaxf(ParseF(v, vl) / ef.scale, ef.lo), ef.hi);
                    for (int ag = 0; rok && ag < SLOT_N; ag++) if (curR[ag]) {
                        RcF(*curR[ag])[rf] = x; *maskR[ag] |= static_cast<u8>(1u << rf);
                        if (curG[ag] >= 0) rcSet[ag][curG[ag]] |= static_cast<u8>(1u << rf);  // 1.12.76 (step 2)
                    }
                    if (!rok || (!curR[0] && !curR[1] && !curR[2] && !curR[3])) { bad++; FP_LOG("[oot_first_person] settings line %d: not understood", line); }
                    t = *e ? e + 1 : e;
                    continue;
                }
                while (f < PF_COUNT && !WordEq(a, kl, PFIELDS[f].key) && !(PFIELDS[f].old && WordEq(a, kl, PFIELDS[f].old))) f++;
                if (f == PF_COUNT && WordEq(a, kl, "og_style")) { t = *e ? e + 1 : e; continue; }  // 1.12.131: dropped, read and ignored
                bool ok = f < PF_COUNT;
                if (ok) {
                    const PField& pf = PFIELDS[f];
                    bool old = pf.old && WordEq(a, kl, pf.old);
                    u8 w8 = 0; float x = 0;
                    if (pf.kind) {
                        ok = false;
                        for (u8 w = 0; w < 3; w++)
                            if ((PWORDS[pf.kind][w] && WordEq(v, static_cast<int>(c - v), PWORDS[pf.kind][w])) ||
                                (POLDW[pf.kind][w] && WordEq(v, static_cast<int>(c - v), POLDW[pf.kind][w]))) { w8 = w; ok = true; }
                    } else {
                        x = ParseF(v, static_cast<int>(c - v));
                        if (pf.scale == 100 && !(v1 && old)) x /= 100;  // % in v2
                        if (old && pf.off == offsetof(Prof, calm)) x = 1 - x;
                        if (old && (pf.off == offsetof(Prof, up) || pf.off == offsetof(Prof, fwd) || pf.off == offsetof(Prof, side))) x *= 100;
                    }
                    for (int ag = 0; ok && ag < SLOT_N; ag++) {
                        if (!curA[ag]) continue;  // 1.12.131: an action type's Game's camera too (was && f == PF_OG: its exit tick)
                        u8* dst = reinterpret_cast<u8*>(curA[ag]) + pf.off;
                        if (pf.kind) *dst = w8; else __builtin_memcpy(dst, &x, 4);
                        if (maskA[ag]) *maskA[ag] |= 1u << f;
                        if (old && f == PF_NY) {  // 1.12.155: an older file's neck_side = both sides (a neck_right line after it wins)
                            curA[ag]->nR = x;
                            if (maskA[ag]) *maskA[ag] |= 1u << PF_NR;
                        }
                    }
                }
                if (!ok) { bad++; FP_LOG("[oot_first_person] settings line %d: not understood", line); }
            }
        }
        t = *e ? e + 1 : e;
    }
    if (oldTogAim && g_fpMode == FM_ORIGINAL) g_exit = 0;  // menu v2 step 6: toggle_aim had no exits
    // 1.12.76 (step 2): a situation's group without re-center lines in this file takes the Tune values (its old [recenter]
    // keys read just now, else what they hold), so an older file keeps its behaviour; a file that set neither leaves it.
    // An older file's own lines for it (1.12.75 entries) stay, its other lines from the Tune values too
    for (int g = 0; g < HF_COUNT; g++) {
        if (RcSit(g) < 0) continue;
        for (int a = 0; a < SLOT_N; a++) {
            if (rcSet[a][g]) {
                if (v4) continue;
                // 1.12.79 (user): plain defaults: the Tune values only count when the file has this situation's keys
                RcProf tv; u8 tm = sitKey[g] ? GroupRcDef(g, g_oldRc, tv) : GroupRcDefault(g, tv);
                for (int i = 0; i < RE_N; i++) if (!(rcSet[a][g] & (1u << i))) RcF(g_grpRc[a][g])[i] = RcF(tv)[i];
                g_grpRcMask[a][g] |= tm;
                continue;
            }
            if (!sitKey[g] && !(parts & SP_CAM)) continue;
            // 1.12.79 (user): plain defaults: file's [recenter] keys for this group migrate; without them: plain (off)
            g_grpRcMask[a][g] = sitKey[g] ? GroupRcDef(g, g_oldRc, g_grpRc[a][g]) : GroupRcDefault(g, g_grpRc[a][g]);
            if (a == 0) FP_LOG("[oot_first_person] settings: [group %s] re-center from the %s Tune values (on %d, when %s)", HF_GROUP[g],
                               sitKey[g] ? "file's [recenter]" : "current", g_grpRc[a][g].on != 0, g_grpRc[a][g].when != 0 ? "after" : "while");
        }
    }
    // 1.12.76 (step 2): before v4 'stick' (Look limit) counted only with Camera mode glued: where it was not glued the
    // group takes what it had (shield / talk / Z-target: Neck range, the old hard-wired cone; the rest Free) and an
    // action / state / clip line is dropped (it inherits), so the view stays as it was
    if (!v4 && (parts & SP_CAM)) {
        int fl = 0, fm = 0;
        for (int f = 0; f < PF_COUNT; f++) { if (PFIELDS[f].off == offsetof(Prof, look)) fl = f; if (PFIELDS[f].off == offsetof(Prof, mode)) fm = f; }
        int n = 0;
        for (int a = 0; a < SLOT_N; a++) {
            for (int g = 0; g < HF_COUNT; g++) {
                u8 was = g == HF_SHIELD || g == HF_TALK || g == HF_ZT ? L_NECK : L_FREE;
                if (g_grp[a][g].mode != M_FULL && g_grp[a][g].look != was) { g_grp[a][g].look = was; n++; }
            }
            for (int r = 0; r < HF_RULES; r++) {
                auto& x = g_act[a][r];
                u8 md = x.mask & (1u << fm) ? x.p.mode : g_grp[a][HF_NAMES[r].group].mode;
                if ((x.mask & (1u << fl)) && md != M_FULL) { x.mask &= ~(1u << fl); n++; }
            }
            int mn = g_memN;
            for (int i = 0; i < mn; i++) {
                Member& m = g_mem[i];
                if (!(m.mask[a] & (1u << fl))) continue;
                u8 md = m.mask[a] & (1u << fm) ? m.p[a].mode : m.group >= 0 ? g_grp[a][m.group].mode : M_FULL;
                if (md != M_FULL) { m.mask[a] &= ~(1u << fl); n++; }
            }
        }
        if (n) FP_LOG("[oot_first_person] settings: file before v4, %d Look limit line(s) not glued set to the new defaults", n);
    }
    // 1.12.153: a Link without third person settings in the file: third person = its first person ones
    if (parts & SP_CAM) for (int a = 0; a < 2; a++) if (!third[a]) SlotCopy(a, a + 2);
    // 1.12.160 (15b): an item / the shield without a section in its third person part = its first person values
    if (parts & SP_POSE)
        for (int a = 0; a < 2; a++) {
            for (int i = 0; i < IT_N; i++) if (!itemRead[a + 2][i]) { g_item[a + 2][i] = g_item[a][i]; g_itemOn[a + 2][i] = g_itemOn[a][i]; }
            if (!shieldRead[a + 2]) g_shield[a + 2] = g_shield[a];
        }
    // 1.12.157 (phase 15a): the loaded parts' settings into their 4 slots (as the lines above set them), then the [slot] lines
    SlotLoad(parts);
    FP_LOG("[oot_first_person] settings: %d lines read, %d not understood", line, bad);
    g_setBad = bad;
    // 1.12.78: a saved log level is on from the start (Record trace log = 4)
    if (g_tune.log != 0 && (parts & SP_LOOK)) FP_LOG("[oot_first_person] settings: log %d from the file (Debug tab Log / log line)", static_cast<int>(g_tune.log));
}

// 1.12.78 (user: first person on / off kept by itself): s.toggled goes to its own small file (oot_immersive_camera_state.txt
// next to the settings file) on every change, whatever changed it (menu, button / key, Original style's exits), and is
// read at the start after the settings file. Presets never touch it; the settings file's first_person line counts only
// while there is no state file yet (the first start with 1.12.78), later reloads of the settings file leave it alone.
// 1.12.147 (user: the zoomed distance and first person kept after a change): the camera distances too (adult, young,
// the game's camera's), whatever changed them (zoom, menu, preset); written 1 s after the last change (a zoom moves
// them every frame), first person at once. The settings file's lines still hold them; the state file's win at the start.
// An older build reads the file's first line (first_person) only
struct FpState { bool ready; s8 saved; float d[3]; u64 dAt; };  // saved: first person in the file (-1 none / not known)
FpState g_fpState = {false, -1, {-1, -1, -1}, 0};
float* const FPST_D[3] = {&g_tune.tpDist, &g_tune.tpDistY, &g_tune.gcDist};
const char* const FPST_KEY[3] = {"camera_distance", "camera_distance_young", "game_camera_distance"};
size_t FpStateText(char* buf, size_t cap) {
    Out o{buf, cap, 0};
    o.S("first_person = "); o.S(s.toggled ? "1" : "0"); o.S("\n");
    for (int i = 0; i < 3; i++) { o.S(FPST_KEY[i]); o.S(" = "); PutF(o, *FPST_D[i]); o.S("\n"); }
    if (cap) buf[o.n < cap ? o.n : cap - 1] = 0;
    return o.n;
}
void FpStateBoot(const char* text) {  // text: the state file, null = none
    int v = -1, nd = 0;
    for (const char* a = text; a && *a;) {
        const char* z = a; while (*z && *z != '\n') z++;
        const char* k = a; while (k < z && *k != ' ' && *k != '=') k++;
        const char* e = k; while (e < z && *e != '=') e++;
        int kl = static_cast<int>(k - a);
        if (e < z) {
            const char* x = e + 1; while (x < z && *x == ' ') x++;
            const char* y = x; while (y < z && *y != ' ' && *y != '\r' && *y != '#') y++;
            int vl = static_cast<int>(y - x);
            if (WordEq(a, kl, "first_person") && vl > 0) v = ParseF(x, vl) >= 0.5f ? 1 : 0;
            for (int i = 0; i < 3; i++) if (WordEq(a, kl, FPST_KEY[i]) && vl > 0) {
                float d = ParseF(x, vl);
                if (d >= 0 && d <= 6) { *FPST_D[i] = d; nd++; }
            }
        }
        a = *z ? z + 1 : z;
    }
    if (v >= 0) s.toggled = v != 0;
    g_fpState.saved = static_cast<s8>(v);  // none: written at the first step
    for (int i = 0; i < 3; i++) g_fpState.d[i] = nd ? *FPST_D[i] : -1;  // no distances in it (older file): written soon
    g_fpState.dAt = 0;
    g_fpState.ready = true;
    FP_LOG("[oot_first_person] first person state: %s (%s), camera distance %.2f / young %.2f / game's %.2f m (%s)",
           s.toggled ? "on" : "off", v >= 0 ? "state file" : "no state file yet: the settings file's first_person, written now",
           g_tune.tpDist, g_tune.tpDistY, g_tune.gcDist, nd ? "state file" : "settings file");
}
void FpStateStep() {  // OnView: first person at once, a distance 1 s after its last change
    if (!g_fpState.ready) return;
    s8 now = s.toggled ? 1 : 0;
    bool dNew = false;
    for (int i = 0; i < 3; i++) if (*FPST_D[i] != g_fpState.d[i]) dNew = true;
    u64 t = Ticks();
    if (dNew && !g_fpState.dAt) g_fpState.dAt = t;
    if (!dNew) g_fpState.dAt = 0;
    static float dLast[3];
    bool moving = false;
    for (int i = 0; i < 3; i++) { if (*FPST_D[i] != dLast[i]) moving = true; dLast[i] = *FPST_D[i]; }
    if (moving && dNew) g_fpState.dAt = t;  // still changing: 1 s from the last change
    bool dDue = dNew && t - g_fpState.dAt >= TickFreq();
    if (g_fpState.saved == now && !dDue) return;
    g_fpState.saved = now;
    for (int i = 0; i < 3; i++) g_fpState.d[i] = *FPST_D[i];
    g_fpState.dAt = 0;
    char b[160];
    size_t n = FpStateText(b, sizeof b);
    FpStateWrite(b, n);
    if (g_tune.log != 0) FP_LOG("[oot_first_person] state saved: first person %s, camera distance %.2f / young %.2f / game's %.2f m",
                                s.toggled ? "on" : "off", g_tune.tpDist, g_tune.tpDistY, g_tune.gcDist);
}
