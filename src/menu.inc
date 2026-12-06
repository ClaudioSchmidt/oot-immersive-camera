// menu.inc: the in-game menu, the same code on every platform. Included by main.cpp after its anonymous namespace
// (the menu reads and writes the mod's settings directly); built with Dear ImGui (vendor/imgui, v1.91.9).
//   FpMenuPage()                       the menu's contents: tabs, footer, help box. On PC it is a page in HSML's shared
//                                      menu (hookshot/hs_rt.cpp registers it; Save, the unsaved mark, the menu's size
//                                      and who gets the controller are HSML's there: FpMenuDirty / FpMenuSave)
//   FpBuildMenu()                      one frame of the menu in a window of its own (Switch, the offline preview)
//   FpCrosshair() / FpDrawCrosshair()  the centre dot: wanted now / drawn on ImGui's background list
//   FpMenuScale()                      the Menu size setting (1.5 = 150 %): the overlay styles ImGui with it
// What draws ImGui and feeds its input is the shared menu the page is registered in: HSML's on PC (a Vulkan layer;
// mouse, keyboard, pads) and the Mod Menu on Switch / emulator (hsml nx/modmenu_nx.inc: painted on the CPU, copied
// onto the game's screen image; pads, touch). What the menu needs from its host (files, presets, PC keys) is the Host* / Menu* list in
// src/platform.hpp. HOST_PC: the host has a mouse and a keyboard (PC key and mouse rows are shown).
// 1.10.51 menu: plain labels, groups with single actions (body states, animation clips) and "same as group" ticks (overlay.cpp draws it): what plays now, a few live Tune values, the head follow groups. Values
// change at once; Save writes oot_immersive_camera.txt
// HSML 2.1 (Phase 5c): the page is built from HSML's menu kit (hsml sdk/hsml_kit.hpp, namespace hsk; its top comment is
// the rule book), so it looks and behaves as HSML's own pages at every Menu size and window width: section heads
// (hsk::Section), tooltips and the help box (hsk::Tip into g_help, hsk::HelpBox), reset buttons (hsk::Reset), the
// binding table (hsk::BeginBinds ...), buttons that ask first (hsk::Confirm), the tab strip (hsk::BeginTabs, ZL / ZR
// hsk::TabStep), the tools on a group's or an entry's line (hsk::BeginLineTools), choices (hsk::Choice / ChoiceZ), rows
// and pieces that flow when narrow (hsk::Narrow, hsk::SameLineIfFits). What the kit has no pattern
// for stays this file's own (the value columns BeginCols / ColCell / SpanW, the Camera Mode / Link header, the Actions
// and Items lists, the presets list, TextField, the colour row, HelpBackZone's drawing, the walk speed buttons, the
// exits table) and takes its measures, narrow rule and colours from the kit
#include "imgui.h"
#include "hsml_kit.hpp"   // (PC: hsml sdk/ on the include path; Switch: build.sh copies it beside this file)

namespace {  // the menu's own parts; the entry points FpBuildMenu / FpCrosshair / FpDrawCrosshair follow it

// help for the item under the mouse / gamepad cursor: as a tooltip and in the help box at the bottom (hsk::Tip writes
// it here: FpMenuPage sets hsk::helpTo)
const char* g_help;
// an item of this file's own (not a kit control) for HSML's layout probe (hsk::Probed; nothing in a game)
void Pr(int line) { hsk::Probed(line, "menu.inc"); }
// 1.12.9 (open point 2026-11-17, Back angle confused): Back zone width's help with a drawing of the stick circle: up =
// where you look, the dark wedge around straight back = full Back speed, lighter = rising to 100 % at the side line
void HelpBackZone(const char* h) {
    hsk::Probed(__LINE__, "menu.inc");
    if (!(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || ImGui::IsItemFocused())) return;
    g_help = h;
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled) || !ImGui::BeginTooltip()) return;
    float em = hsk::Em();
    ImGui::PushTextWrapPos(em * hsk::TIP_EM);
    ImGui::TextUnformatted(h);
    ImGui::PopTextWrapPos();
    float r = em * 4, m = em * 0.4f;
    ImVec2 p = ImGui::GetCursorScreenPos(), c(p.x + r + m, p.y + r + m);
    ImGui::Dummy(ImVec2(2 * r + 2 * m, 2 * r + 2 * m + em));
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float pi = 3.14159265f;
    float half = fminf(fmaxf(g_tune.backAngle, 0.f), 180.f) * pi / 360;
    // screen angle: 0 = right, pi/2 = down (straight back)
    auto wedge = [&](float a0, float a1, ImU32 col) {
        if (a1 - a0 < 0.001f) return;
        d->PathLineTo(c); d->PathArcTo(c, r, a0, a1, 24); d->PathFillConvex(col);
    };
    float back = pi / 2;
    if (half < pi / 2) {  // rising part between the wedge and the side line, both sides
        wedge(back + half, pi, IM_COL32(90, 140, 220, 110));
        wedge(0, back - half, IM_COL32(90, 140, 220, 110));
    }
    wedge(back - half, back + half, IM_COL32(60, 110, 230, 230));
    d->AddCircle(c, r, IM_COL32(220, 220, 220, 255), 48, 1.5f);
    d->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), IM_COL32(220, 220, 220, 160));  // side line
    d->AddTriangleFilled(ImVec2(c.x, c.y - r - em * 0.3f), ImVec2(c.x - em * 0.25f, c.y - r + em * 0.15f), ImVec2(c.x + em * 0.25f, c.y - r + em * 0.15f), IM_COL32(255, 220, 90, 255));
    d->AddText(ImVec2(c.x + r * 0.15f, c.y - r - em * 0.2f), IM_COL32(255, 220, 90, 255), "view");
    char b[48]; snprintf(b, sizeof b, "%.0f deg zone", g_tune.backAngle);
    d->AddText(ImVec2(c.x - r, c.y + r + em * 0.5f), IM_COL32(220, 220, 220, 255), b);
    ImGui::EndTooltip();
}
// 1.12.117: a text field every host can fill. With a keyboard (HOST_PC): ImGui's own input. Without (Switch): a button
// showing the text; it opens an on-screen keyboard that the pads and the touch screen work. enter: true = returns true
// when the text is confirmed (Enter / OK), false = whenever it changed
bool TextField(const char* id, const char* hint, char* buf, int cap, bool enter = false) {
    if (HOST_PC) { bool r = ImGui::InputTextWithHint(id, hint ? hint : "", buf, static_cast<size_t>(cap), enter ? ImGuiInputTextFlags_EnterReturnsTrue : 0); Pr(__LINE__); return r; }
    bool changed = false, done = false;
    float w = ImGui::CalcItemWidth();
    ImGui::PushID(id);
    char lab[112];
    snprintf(lab, sizeof lab, "%s###field", buf[0] ? buf : hint ? hint : " ");
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0, 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    if (!buf[0]) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    if (ImGui::Button(lab, ImVec2(w, 0))) ImGui::OpenPopup("keys");
    Pr(__LINE__);
    ImGui::PopStyleColor(buf[0] ? 1 : 2);
    ImGui::PopStyleVar();
    if (ImGui::BeginPopup("keys")) {
        static bool caps;
        static const char* const ROWS[4] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_ "};
        int len = static_cast<int>(__builtin_strlen(buf));
        ImGui::Text("%s_", buf);
        float bw = ImGui::GetFrameHeight() * 1.4f;
        for (int r = 0; r < 4; r++)
            for (int c = 0; ROWS[r][c]; c++) {
                char ch = ROWS[r][c];
                if (caps && ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
                char kl[16];
                if (ch == ' ') snprintf(kl, sizeof kl, "space##%d", r * 16 + c); else snprintf(kl, sizeof kl, "%c##%d", ch, r * 16 + c);
                if (c) ImGui::SameLine();
                if (ImGui::Button(kl, ImVec2(ch == ' ' ? bw * 3 + ImGui::GetStyle().ItemSpacing.x * 2 : bw, 0)) && len + 1 < cap) { buf[len++] = ch; buf[len] = 0; changed = true; }
            }
        if (ImGui::Button(caps ? "abc" : "ABC")) caps = !caps;
        ImGui::SameLine(); if (ImGui::Button("Delete") && len) { buf[--len] = 0; changed = true; }
        ImGui::SameLine(); if (ImGui::Button("Clear") && len) { buf[0] = 0; changed = true; }
        ImGui::SameLine(); if (ImGui::Button("OK")) { done = true; ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return enter ? done : changed;
}
// 1.12.13: at most 20 letters (animation names stay readable at a small menu scale); GROUP_HELP says more
const char* const GROUP_LABEL[HF_COUNT] = {"Rolls, flips, hops", "Spin, jump attacks", "Getting hit", "Sword, stick slashes",
    "Hammer", "Magic spells", "Bottles", "Chests and item get", "Lift, carry, throw", "Deku nut throw", "Doors",
    "Jump, fall, land", "Swimming", "Ledges, climbing up", "Ocarina", "Ladder climbing", "Idle animations",
    "Stand, walk, run", "Aiming", "Shield, crouch", "Talk, events", "Z-target", "Cutscenes", "Other"};
const char* const GROUP_HELP[HF_COUNT] = {"Rolls, flips, side hops, slipping down.", "Spin attacks and jump attacks.",
    "Getting hit, knocked down, grabbed, frozen, dying.", "Sword and Deku stick slashes.", "Megaton hammer.",
    "Magic spells.", "Bottles: swinging, drinking, pouring.", "Opening chests, holding up a new item.",
    "Lifting, carrying and throwing.", "Throwing a Deku nut.", "Opening doors.", "Jumping, falling, landing.",
    "Swimming and diving.", "Grabbing ledges, climbing up.", "Playing the ocarina.", "Ladders and vines.",
    "Idle animations (standing still for a while).", "Basic movement: standing, walking, running, stopping, turning.",
    "Aiming bow, slingshot, hookshot, boomerang.", "Shield guard while crouching, blocking hits, crouching and crawling.",
    "Talking, events, looking around, being surprised.", "Locking on with ZL, no aiming item out.",
    "Cutscenes: the game's own camera by default (Game's camera: on); his body follows the cutscene.",
    "Every other action."};  // 1.12.80 (menu v2): plain words
// 1.10.53: menu order: basic movement and aiming first
const int GROUP_ORDER[HF_COUNT] = {HF_MOVE, HF_AIM, HF_ROLL, HF_SPIN, HF_DAMAGE, HF_SLASH, HF_HAMMER, HF_MAGIC, HF_BOTTLE,
    HF_CHEST, HF_LIFT, HF_THROW, HF_DOOR, HF_JUMP, HF_SWIM, HF_CLIMB, HF_OCARINA, HF_LADDER, HF_IDLE,
    HF_SHIELD, HF_TALK, HF_ZT, HF_CUT, HF_OTHER};
// Phase B (editable action types): a type's shown name / help; the list: the built-ins in GROUP_ORDER, then the added
const char* TypeLabel(int t) { return t < 0 || t >= TY_MAX ? "-" : g_ty[t].name[0] ? g_ty[t].name : t < HF_COUNT ? GROUP_LABEL[t] : g_ty[t].key; }
const char* TypeHelp(int t) { return t >= 0 && t < HF_COUNT ? GROUP_HELP[t] : "An action group you added."; }
int TypeList(int* out) {
    int n = 0;
    for (int oi = 0; oi < HF_COUNT; oi++) if (TypeLive(GROUP_ORDER[oi])) out[n++] = GROUP_ORDER[oi];
    for (int t = HF_COUNT; t < TY_MAX; t++) if (TypeLive(t)) out[n++] = t;
    return n;
}
const char* const AGE_LABEL[2] = {"Child Link", "Adult Link"};  // 1.12.163 (user): Child, not Young
// the rules a group lists as its own actions (basic movement, aiming), by name; null = not listed
const char* RuleLabel(int r, int age) {
    const HfName& h = HF_NAMES[r];
    if (h.ranged) return nullptr;
    // 1.12.2: the catalogue pass's basic-movement rules (Turn, horse, ...) are listed as single body states instead
    if (h.group == HF_MOVE) return h.clip ? "Walking" : IsAs(h.n, "Wait") ? "Standing" : IsAs(h.n, "Move") ? "Running"
        : IsAs(h.n, "Brake") ? "Stopping (skid)" : nullptr;
    if (h.group == HF_AIM) return IsAs(h.n, "Bow") ? (age == AGE_YOUNG ? "Slingshot" : "Bow") : IsAs(h.n, "Hookshot") ? "Hookshot / Longshot"
        : IsAs(h.n, "Boomerang") ? "Boomerang" : "Holding the item up (HoldItem)";
    return nullptr;
}
const char* const H_SAME = "Ticked: uses the action group's value. Untick to give this action its own.";  // 1.12.80 (menu v2)

// ---- reset buttons (menu, user 2026-11-20: every setting row has a small reset button at its right end) ----
// HSML 2.1 (5c): the kit's hsk::Reset, right after its control: as wide as an X button, its undo arrow, greyed while
// the value is the default, tooltip "Back to default (<default as shown>)". A control leaves its room with
// hsk::ControlW / SetNextItemWidth(-hsk::ResetSpace()). Short forms (return true when clicked, the value is already
// back at its default):
//   ResetFloat(&v, def, "%.0f deg", scale)   def as the row shows it: fmt gets def * scale
//   ResetTick(&v, def)    ResetBtn(valueIsDefault, "%.0f %%", defaultShown) for the rest (a choice: hsk::Choice has its reset)
// then set the value yourself: if (ResetBtn(a == defA, "%.0f deg", defA)) a = defA;
// An Actions tab line goes back to its action group's value: hsk::Reset's third argument, the tooltip's lead (g_backTxt).
// Defaults: TuneDef() (struct Tune), VIEW_DEF, BIND_DEF, ITEM_DEF, SHIELD_DEF, EXIT_DEF, DefaultProf, RC_EDEF.
const Tune& TuneDef() { static const Tune t; return t; }
bool IsDef(float v, float d) { return __builtin_fabsf(v - d) <= 1e-5f * (1.f + __builtin_fabsf(d)); }
bool ResetBtn(bool atDef, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
bool ResetBtn(bool atDef, const char* fmt, ...) {
    char t[64];
    __builtin_va_list ap; __builtin_va_start(ap, fmt); vsnprintf(t, sizeof t, fmt, ap); __builtin_va_end(ap);
    return hsk::Reset(atDef, t);
}
bool ResetFloat(float* v, float def, const char* fmt, float scale = 1) {
    char t[64]; snprintf(t, sizeof t, fmt, static_cast<double>(def * scale));
    if (!hsk::Reset(IsDef(*v, def), t)) return false;
    *v = def;
    return true;
}
bool ResetTick(float* v, float def) {
    if (!hsk::Reset((*v != 0) == (def != 0), def != 0 ? "on" : "off")) return false;
    *v = def;
    return true;
}
// a label cell of a BeginGrid table (the Debug tab): the label, then the value cell with room for the reset button
void RowLabel(const char* label, const char* help, float indent = 0) {
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    if (indent > 0) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + indent);
    ImGui::TextUnformatted(label);
    hsk::Probed(__LINE__, "menu.inc");
    hsk::Tip(help);
    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-hsk::ResetSpace());  // room for the reset button
}

// 1.12.5 (menu rework): settings two per line (label | control | label | control), one per line in a narrow window
// (HSML 2.1: the kit's narrow rule, hsk::Narrow; was 40 letters). ImGui moves to the next row by itself after the last
// column, so a setting is RowLabel + its control; Skip leaves a cell empty. tick: a 'like the group' tick column in
// front of each label (single actions)
bool BeginGrid(const char* id, bool tick = false) {
    int pairs = hsk::Narrow() ? 1 : 2;
    if (!ImGui::BeginTable(id, pairs * (tick ? 3 : 2), ImGuiTableFlags_SizingFixedFit, ImVec2(hsk::Room(), 0))) return false;
    for (int i = 0; i < pairs; i++) {
        if (tick) ImGui::TableSetupColumn("t", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("l", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthStretch);
    }
    return true;
}
void Skip(bool tick = false) { for (int i = tick ? 3 : 2; i > 0; i--) ImGui::TableNextColumn(); }
// 1.12.154 (user): what changes several settings at once asks first. On a list's line (an entry's Remove, a group's
// back to default) in a small popup: the question, Yes / Cancel; ConfirmAsk: the popup opened with
// ImGui::OpenPopup(id) in the same ID scope; true on Yes. A button of its own (Reset sorting, the footer's resets, a
// preset's Delete / Overwrite) asks with hsk::Confirm (HSML 2.1: the question under the button, as HSML's pages)
bool ConfirmAsk(const char* id, const char* ask) {
    bool yes = false;
    if (ImGui::BeginPopup(id)) {
        ImGui::PushTextWrapPos(hsk::Em() * 24);
        ImGui::TextUnformatted(ask);
        ImGui::PopTextWrapPos();
        hsk::Probed(__LINE__, "menu.inc");
        if (hsk::Button("Yes")) { yes = true; ImGui::CloseCurrentPopup(); }
        hsk::SameLineIfFits(hsk::ButtonW("Cancel"));
        if (hsk::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    return yes;
}
// 1.12.19 (user 2026-11-19: which options work together): an entry's camera settings as options, a main option and the
// sub-options it uses. Each option lists PFIELDS indices: [0] its main field (-1: none), then its sub-options (-1 ends).
// Sub-options the chosen Camera mode doesn't use (PField.show) are hidden; their values stay
// 1.12.75 (user: related options together, named as in modern games; "Timing" was unclear): View (mode, Look limit,
// Camera sits), Head motion (no main field), Transition, Re-center, Camera offset, Body. UI only: file keys unchanged
// menu v2 step 5: In Original style (leaf, like Upper body lean)
enum { OP_VIEW, OP_HEAD, OP_TRANS, OP_RC, OP_OFS, OP_BODY, OP_OG, OP_STEER, OP_N };
// 1.12.80 (menu v2): option names and help per docs/specs/menu-v2.md
const char* const OP_LABEL[OP_N] = {"Camera and head", "Head motion", "Start and end", "Re-center", "Camera position", "Upper body lean",
    "Game's camera", "Steering"};  // 1.12.131, was "In Original style"; 1.12.138: Steering
const char* const OP_HELP[OP_N] = {
    "Whether his head moves your camera, how far you can look around, head bob.",
    "How much of his head motion your camera copies (only with Camera in this action: Steady + some head motion).",
    "How the camera glides in and back, and where you look when it ends.",
    "Turns the view back to where he faces. Only with Camera in this action: Steady.",
    "Moves and tilts the camera while it plays.",
    "How much his upper body leans when you look up or down.",
    "The game's own camera while this plays, in every View; the mod's view comes back when it ends.",  // 1.12.131
    "Who turns him in this action: you with your camera, or the game."};  // 1.12.138
// R5 (menu v3 section 7): two rows' names in the menu. PFIELDS.label stays: the settings file's comment lines show it
static_assert(PFIELDS[0].kind == 1 && PFIELDS[8].kind == 3, "PfLabel: mode, stick");
const char* PfLabel(int f) { return f == 0 ? "Camera in this action" : f == 8 ? "You can look" : PFIELDS[f].label; }
constexpr int OP_FIELDS[OP_N][9] = {{0, 8, PF_NY, PF_NR, PF_NU, PF_ND, 9, 17, -1}, {-1, 1, 2, 3, 4, 15, -1}, {-1, 5, 6, PF_GS, PF_GE, 7, -1}, {-1, -1}, {-1, 10, 11, 12, 13, 14, -1}, {16, -1},
    {PF_OG, -1}, {PF_STEER, -1}};
constexpr u32 OpBitsC(int o) {
    u32 m = 0;
    for (int k = 0; k < 9; k++) if (OP_FIELDS[o][k] >= 0) m |= 1u << OP_FIELDS[o][k]; else if (k) break;
    return m;
}
static_assert((OpBitsC(OP_VIEW) | OpBitsC(OP_HEAD) | OpBitsC(OP_TRANS) | OpBitsC(OP_OFS) | OpBitsC(OP_BODY) | OpBitsC(OP_OG) | OpBitsC(OP_STEER)) == (1u << PF_COUNT) - 1, "OP_FIELDS: every profile field");
// one profile line's control (combo or slider), id ##v; true = changed
bool ProfWidget(Prof& tgt, int f, const char* help) {
    const PField& pf = PFIELDS[f];
    u8* a = reinterpret_cast<u8*>(&tgt) + pf.off;
    bool ch = false;
    if (pf.kind) {
        int v = *a;
        const char* items[3]; int n = 0;
        for (; n < 3 && PLABELS[pf.kind][n]; n++) items[n] = PLABELS[pf.kind][n];
        if (ImGui::Combo("##v", &v, items, n)) { *a = static_cast<u8>(v); ch = true; }
    } else {
        float v; __builtin_memcpy(&v, a, 4);
        float d = PfVal(f, v) * pf.scale;  // glides: a softness of General shows its value
        if (ImGui::SliderFloat("##v", &d, pf.lo, pf.hi, pf.fmt)) { v = d / pf.scale; __builtin_memcpy(a, &v, 4); ch = true; }
    }
    Pr(__LINE__);
    hsk::Tip(help);
    return ch;
}
int OwnLines(u32 m) { int n = 0; for (; m; m &= m - 1) n++; return n; }
// a 0 / 1 Tune value as a tick box (hsk::Tick takes a bool)
bool Tick(const char* id, float* v) {
    bool on = *v != 0;
    if (!hsk::Tick(id, &on)) return false;
    *v = on ? 1.f : 0.f;
    return true;
}

// ---- the tabs' resets (footer "Reset <tab>"; Reset all = every one) ----
// R4 (1.12.111, menu v3): each resets the rows its tab shows, the Advanced ones too: the settings table's rows of that tab
// (SetTabDefaults, with their third person / young Link values) and its hand-written ones. Together the four reset what
// General / View / Movement / Controls did (Reset all: + ResetRc, the entries, the poses, as before)
// 1.12.160 (15b): + SlotTabDefaults: the tab's rows in all 4 slots (Link x camera mode)
void ResetStart() {
    SetTabDefaults(MT_START);  // aiming to first person, field of view, look speed, head bob, camera shake, horizon, dot size
    SlotTabDefaults(MT_START);
    g_fpMode = FM_IMM; s.toggled = true;
    g_view.cross = VIEW_DEF.cross;
    g_menuSize = MENU_SIZE_DEF;
}
void ResetCamera() {
    Tune def;
    SetTabDefaults(MT_CAMERA);  // look smoothing, eye height, glides, the third person camera (ours, the game's), walking re-center
    SlotTabDefaults(MT_CAMERA);  // (its Re-center tick too)
    for (int i = 0; i < 4; i++) g_view.crossCol[i] = VIEW_DEF.crossCol[i];
    g_exit = EXIT_DEF;
    g_tune.capShadow = def.capShadow;  // (no row; the View tab's reset had it)
}
void ResetLink() {
    Tune def;
    SetTabDefaults(MT_LINK);  // snap to target, head turn limits / speed, camera in front of him, walking backwards, body while walking
    SlotTabDefaults(MT_LINK);  // (its head / body / backwards ticks too)
    g_tune.rollMode = def.rollMode;  // (no row since 1.11.8; the Movement tab's reset had it)
}
void ResetCtrl() {
    Tune def;
    g_capBind = -1;
    for (int i = 0; i < B_N; i++) { g_bind[i] = BIND_DEF[i]; g_bindRun[i] = BindRun{}; }
    WalkOff(); g_sprintOn = false;
    SetTabDefaults(MT_CTRL);  // walk button speed, stick dead zone, aim catch-up speed
    for (int v = 0; v < 2; v++) g_tune.*FEAT[FT_AIM][v] = def.*FEAT[FT_AIM][v];
}
void ResetRc() { SetDefaults(SB_RC); SetDefaults(SB_OLD_RC); g_oldRc = OldRc{}; }  // R3
void ResetDebug() {
    Tune def;
    g_tune.watchHide = 0;  // 1.12.80: third person on / distance are the View tab's (R4: Start / Camera)
    g_tune.tpActorEye = def.tpActorEye;  // menu v2 step 6 (A1 test)
    g_tune.tpGame = def.tpGame;  // 1.12.102: the third person camera choice is a Debug test again
}  // R4: the turn hold's values have no rows any more (tools/tune.py)

// ---- menu v3 (R4, 1.12.111; docs/specs/menu-v3.md sections 2-4): Start / Camera / Link / Controls ----
// A section is a title and one table of three columns: label | value | second value. A row with a value per view shows
// two controls under the heads "First person" | "Third person" (SetMenu.tp; was the "Settings for" radio); a per-Link
// row shows "Young Link" | "Adult Link" once "Same for both Links" is off (Setting.p2; was the "For" radio); a row with
// one value uses the first value column (under heads: a slider spans both, a tick gets the note "both views").
// SetRows draws a section's rows of the settings table (src/registry.inc: label, control, help, reset button from
// SetMenu, in the order of SetMenu.pos); the hand-written rows (words, lists, feature ticks) use the same columns
// (VLabel, then a cell per value). Advanced rows (LV_ADV) show only with the footer switch (g_menuAdv)
const char* const H_FP = "Used whenever you see through his eyes, in any View.";
const char* const H_TP = "Used while the camera is behind him (View: Immersive Camera, first person off).";
// 1.12.148 (user: one view at a time instead of First person | Third person side by side): the tabs with per-view
// rows (Start, Camera, Link, PC Controls) get a header that stays on top of the tab (ViewHeader, outside its scroll
// area): First person | Third person (the other one dim) and "Same for both views" (g_viewLink, saved; 1.12.153:
// "Camera Mode: First Person | Third Person, Apply edits to both", on the Actions tab too). The per-view
// rows show the chosen view's value only (g_mv); opening the menu chooses the view you see now (TpShare). Linked, a
// change sets the other view's value too (values that already differ stay apart until changed; the row says the
// other's value). Rows of one view only (MF_FP, the Third person camera) are greyed while the other view is chosen
// 1.12.160 (phase 15b, user: uniform): one header on Start / Camera / Link / Actions / Items (MenuHeader):
// "Camera Mode: [First Person][Third Person] [x] Apply to both" and "Link: [Young][Adult] [x] Apply to both". The rows
// show the chosen slot (Link + camera mode) and an edit goes to it, plus the slots the ticks add (g_viewLink /
// g_ageLink, saved; both on = all 4, as before). Opening the menu chooses what plays. Rows that cannot apply to the
// chosen camera mode are greyed with the reason (RowOwn); they are kept the same in both camera modes
int g_mv;                   // the camera mode the menu shows: 0 first person, 1 third person
int g_ma = AGE_ADULT;       // 1.12.160: the Link the menu shows (AGE_*)
const char* const MV_NAME[2] = {"First Person", "Third Person"};  // 1.12.153 (user): the header's words
const char* const MA_NAME[2] = {"Child", "Adult"};  // 1.12.163 (user): Child, not Young
// 1.12.153 (user): the Actions tab's settings per camera mode: Link age a's slot in the mode the header shows
inline int MS(int a) { return SlotOf(a, g_mv); }
inline int MSel() { return SlotOf(g_ma, g_mv); }  // 1.12.160: the slot the header chose
// the slots an edit goes to (bit s = slot s): the chosen one and what the ticks add; allViews: a row kept the same in
// both camera modes (RowOwn), or one with nothing per mode
unsigned EditMask(bool allViews = false) {
    unsigned m = 0;
    for (int sl = 0; sl < SLOT_N; sl++)
        if ((SlotView(sl) == g_mv || g_viewLink || allViews) && (SlotAge(sl) == g_ma || g_ageLink)) m |= 1u << sl;
    return m;
}
const char* g_both;         // the open table has two value heads: the note of a tick with one value, else null
bool g_colDis[2];           // the open table's value columns greyed (the section's feature is off for that view)
int g_labTab;               // the tab being drawn (MT_*)
float g_labW;               // its label column: its widest label showing
float g_labSeen[MT_CTRL + 1];  // the widest label drawn there last frame (the hand-written rows')
bool LvOn(int lvl) { return lvl == LV_BASIC || g_menuAdv; }
bool SetShown(const SetMenu& m, int tab, int sec) { return m.label && m.tab == tab && m.sec == sec && !(m.fl & MF_CELL) && LvOn(m.lvl) && (HOST_PC || !(m.fl & MF_PC)); }
// HSML 2.1 (5c): the kit's label column (hsk::LabelColumn's rule): the widest label + 1 em, at most hsk::LABEL_MAX of the
// room (a longer label wraps inside it). Called where the tab's rows start (it measures the room there)
void LabBegin(int tab) {
    g_labTab = tab;
    float w = g_labSeen[tab];
    g_labSeen[tab] = 0;
    for (int i = 0; i < SET_N; i++) {
        const SetMenu& m = SET[i].m;
        if (m.label && m.tab == tab && !(m.fl & MF_CELL) && LvOn(m.lvl) && (HOST_PC || !(m.fl & MF_PC))) w = fmaxf(w, ImGui::CalcTextSize(m.label).x);
    }
    g_labW = hsk::Mn(w + hsk::Em(), hsk::Room() * hsk::LABEL_MAX);
}
// the three columns; h1 / h2: heads of the two value columns (none: no head row), both: g_both
// 1.12.113 (user: windows more responsive): too narrow for two value columns, a row's values stack in one column, the
// second below the first, each after its head (First person / Third person, Young / Adult) in small dim letters.
// HSML 2.1 (5c): the kit's rules: "too narrow" is hsk::Narrow (was the label column + 32 letters); and as the kit's
// rows (hsk::Row), when less than hsk::CONTROL_MIN_EM letters are left beside the label column, a row's values go
// below its label at the row's full width (g_below: a table of one column, the values in a row of their own)
bool g_stack, g_below;
bool g_valRow;              // g_below: the row being drawn has its values' row already
const char* g_head[2];
char g_tag[2][16];
float g_tagW;
// the value cell of the row being drawn (column 1; g_below: the row under its label)
void ValCell() {
    if (!g_below) { ImGui::TableSetColumnIndex(1); return; }
    if (!g_valRow) { ImGui::TableNextRow(); g_valRow = true; }
    ImGui::TableSetColumnIndex(0);
}
// a second line of values for the row being drawn (the walk speed's slider under its buttons)
void ValNextRow() {
    ImGui::TableNextRow();
    g_valRow = true;
    ImGui::TableSetColumnIndex(g_below ? 0 : 1);
}
// value k (0, 1) of the row being drawn: its cell (or, stacked, its line in the one value cell)
void ColCell(int k) {
    if (!g_stack) { ImGui::TableSetColumnIndex(1 + k); return; }
    ValCell();
    if (!g_head[0]) return;
    float x0 = ImGui::GetCursorPosX();
    hsk::Label(g_tag[k], hsk::HintCol());
    ImGui::SameLine();
    ImGui::SetCursorPosX(x0 + g_tagW);
}
bool BeginCols(const char* id, const char* h1 = nullptr, const char* h2 = nullptr, const char* both = nullptr,
               const char* help1 = nullptr, const char* help2 = nullptr) {
    g_both = nullptr;
    g_colDis[0] = g_colDis[1] = false;
    g_stack = hsk::Narrow();
    g_below = hsk::Room() - g_labW < hsk::CONTROL_MIN_EM * hsk::Em();
    g_valRow = false;
    g_head[0] = h1; g_head[1] = h2;
    g_tagW = 0;
    for (int k = 0; k < 2 && h1; k++) {  // stacked: each value after its head's first word
        const char* h = k ? h2 : h1;
        int n = 0;
        while (h[n] && h[n] != ' ' && n < 15) { g_tag[k][n] = h[n]; n++; }
        g_tag[k][n] = 0;
        g_tagW = fmaxf(g_tagW, ImGui::CalcTextSize(g_tag[k]).x + ImGui::GetStyle().ItemSpacing.x);
    }
    // NoClip: a control with one value may reach over both value columns (SpanW). The table's width is the room: a
    // control that spans both value columns is counted in the first, so ImGui would think the table wants more
    if (!ImGui::BeginTable(id, g_below ? 1 : g_stack ? 2 : 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoClip, ImVec2(hsk::Room(), 0))) return false;
    if (g_below) ImGui::TableSetupColumn("l", ImGuiTableColumnFlags_WidthStretch);
    else {
        ImGui::TableSetupColumn("l", ImGuiTableColumnFlags_WidthFixed, g_labW);
        ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch);
        if (!g_stack) ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthStretch);
    }
    if (h1 && g_stack) g_both = both;
    else if (h1) {
        g_both = both;
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);   // (as the kit's binding table: the heads are no stop for the pad)
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        ImGui::TableSetColumnIndex(1); ImGui::TableHeader(h1); Pr(__LINE__); hsk::Tip(help1);
        ImGui::TableSetColumnIndex(2); ImGui::TableHeader(h2); Pr(__LINE__); hsk::Tip(help2);
        ImGui::PopItemFlag();
    }
    return true;
}
// 1.12.148: a view table: one value column (the header above chose the view). 1.12.160: no "both views" note any more
bool BeginViewCols(const char* id) { return BeginCols(id); }
void EndCols() { ImGui::EndTable(); g_both = nullptr; g_colDis[0] = g_colDis[1] = false; g_stack = g_below = g_valRow = false; g_head[0] = g_head[1] = nullptr; }
// a row's label (column 0, wrapped inside it); its values follow with ValCell() / ColCell(k)
void VLabel(const char* label, const char* help) {
    ImGui::TableNextRow();
    g_valRow = false;
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(0.f);
    ImGui::TextUnformatted(label);
    ImGui::PopTextWrapPos();
    Pr(__LINE__);
    hsk::Tip(help);
    g_labSeen[g_labTab] = fmaxf(g_labSeen[g_labTab], ImGui::CalcTextSize(label).x);
}
// 1.12.137: a sub-heading row inside a table (its rows below keep the table's columns: "On ground" / "On horse")
void SubHead(const char* t) {
    ImGui::TableNextRow();
    g_valRow = false;
    ImGui::TableSetColumnIndex(0);
    hsk::Label(t, hsk::HintCol());
}
// in value column 1: the width from here to the end of value column 2
float SpanW() {
    if (g_stack) return hsk::Room();
    float x = ImGui::GetCursorScreenPos().x;
    ImGui::TableSetColumnIndex(2);
    float r = ImGui::GetCursorScreenPos().x + hsk::Room();
    ImGui::TableSetColumnIndex(1);
    return r - x;
}
// one value of a table row: its control (slider, tick or choice, by SetMenu) and its reset button, in the cell that is
// open. p: the value (the entry's own, its third person or young Link's). w: the room it takes (0 = the cell's).
// True = changed
bool SetCtlD(const Setting& e, float* p, float def, const char* id, float w = 0, bool dis = false, const char* lead = nullptr);
bool SetCtl(const Setting& e, float* p, const char* id, float w = 0, bool dis = false) { return SetCtlD(e, p, SetDefP(p), id, w, dis); }
// 1.12.160: p may be a copy (a slot's value): def = its field's default. lead: the reset's tooltip when def is no default
// (the horse rows: "Back to the value on the ground")
bool SetCtlD(const Setting& e, float* p, float def, const char* id, float w, bool dis, const char* lead) {
    const SetMenu& m = e.m;
    bool ch = false;
    ImGui::PushID(id);
    if (dis) ImGui::BeginDisabled();
    if (m.opts) {
        // a choice: hsk::ChoiceZ, its names from SetMenu.opts (ImGui's "a\0b\0" list)
        int v = static_cast<int>(*p + 0.5f), d = static_cast<int>(def + 0.5f);
        if (hsk::ChoiceZ("##v", &v, m.opts, m.help, &d, w)) { *p = v == d ? def : static_cast<float>(v); ch = true; }
    } else if (!m.fmt) {
        ch = Tick("##v", p);
        hsk::Tip(m.help);
        if (ResetTick(p, def)) ch = true;
    } else {
        hsk::ControlW(w, true);
        // "none" (SetMenu.zero): the value 0, at the slider's left end (zeroBelow: a file value below it; those rows
        // show the file's unit, mul 1)
        auto none = [&](float v) { return m.zero && (e.zeroBelow > 0 ? v < e.zeroBelow : v == 0); };
        float d = none(*p) && e.zeroBelow > 0 ? m.lo : *p * m.mul + m.add;
        if (ImGui::SliderFloat("##v", &d, m.lo, m.hi, none(*p) ? m.zero : m.fmt, ImGuiSliderFlags_AlwaysClamp)) {
            *p = e.zeroBelow > 0 && d < e.zeroBelow ? 0.f : (d - m.add) / m.mul;
            ch = true;
        }
        if (m.fl & MF_BACKZONE) HelpBackZone(m.help); else { Pr(__LINE__); hsk::Tip(m.help); }
        char t[64];
        if (none(def)) snprintf(t, sizeof t, "%s", m.zero); else snprintf(t, sizeof t, m.fmt, static_cast<double>(def * m.mul + m.add));
        if (hsk::Reset(IsDef(*p, def), t, lead)) { *p = def; ch = true; }
    }
    if (dis) ImGui::EndDisabled();
    ImGui::PopID();
    return ch;
}
// 1.12.160 (phase 15b): the header (MenuHeader) on top of Start / Camera / Link / Actions / Items, outside the tab's
// scroll area: two rows, each a label, two buttons (the chosen one bright, as 1.12.149) and its Apply to both tick.
// HSML 2.1 (5c): the kit's rules: one label column (hsk::LabelColumn); the buttons go under the label when they don't
// fit beside it (as hsk::Row), the second under the first and the tick on the next line when they don't fit
// (hsk::SameLineIfFits)
// (user 2026-11-26: "Apply to both" went below its buttons too soon) the tick as a chain button, a square beside the two
// buttons: two links joined and bright = an edit sets both, apart and dim = only the chosen one. Drawn here: the
// menu's font has no such sign
bool ChainBtn(bool* v, const char* help) {
    const ImGuiStyle& st = ImGui::GetStyle();
    float h = ImGui::GetFrameHeight();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 size(h * 1.5f, h);
    ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[*v ? ImGuiCol_Button : ImGuiCol_FrameBg]);
    bool hit = ImGui::Button("##chain", size);
    ImGui::PopStyleColor();
    Pr(__LINE__);
    hsk::Tip(help);
    if (hit) *v = !*v;
    ImU32 col = ImGui::GetColorU32(*v ? ImGuiCol_Text : ImGuiCol_TextDisabled);
    float lw = h * 0.44f, lh = h * 0.28f, th = fmaxf(1.5f, h * 0.08f);
    float off = *v ? lw * 0.3f : lw * 0.62f;   // joined: the links overlap; apart: a gap between them
    ImVec2 c(p.x + size.x * 0.5f, p.y + size.y * 0.5f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (int k = -1; k <= 1; k += 2) {
        float cx = c.x + static_cast<float>(k) * off;
        dl->AddRect(ImVec2(cx - lw * 0.5f, c.y - lh * 0.5f), ImVec2(cx + lw * 0.5f, c.y + lh * 0.5f), col, lh * 0.5f, 0, th);
    }
    return hit;
}
void HeaderRow(const char* lab, float labW, float bw, const char* const* names, int* cur, bool* link, const char* hSel, const char* hLink, const char* id) {
    const ImGuiStyle& st = ImGui::GetStyle();
    float gap = hsk::Em() * 0.1f;   // (the two buttons stand together)
    ImGui::PushID(id);
    float x0 = ImGui::GetCursorPosX();
    float chainW = ImGui::GetFrameHeight() * 1.5f + ImGui::GetStyle().ItemSpacing.x;
    bool below = hsk::Room() - labW < bw * 2 + gap + chainW;
    hsk::Label(lab); hsk::Tip(hSel);
    if (!below) ImGui::SameLine(x0 + labW);
    for (int v = 0; v < 2; v++) {
        if (v) hsk::SameLineIfFits(bw, gap);
        bool on = *cur == v;
        char b[48];
        snprintf(b, sizeof b, "%s##b%d", names[v], v);
        if (!on) {
            ImGui::PushStyleColor(ImGuiCol_Text, st.Colors[ImGuiCol_TextDisabled]);
            ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[ImGuiCol_FrameBg]);
        } else ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[ImGuiCol_ButtonActive]);
        if (hsk::Button(b, hSel, bw)) *cur = v;
        ImGui::PopStyleColor(on ? 1 : 2);
    }
    ImGui::SameLine();
    ChainBtn(link, hLink);
    ImGui::PopID();
}
void MenuHeader() {
    const char* hV = "Which camera mode the settings below show and change: First Person (through his eyes) or Third Person (the camera behind him). Opening the menu chooses the one you play in.";
    const char* hVL = "Apply to both.\nLinked: an edit sets First and Third Person alike.\nNot linked: an edit sets only the camera mode chosen here.";
    const char* hA = "Which Link the settings below show and change: child or adult. Opening the menu chooses the Link you play.";
    const char* hAL = "Apply to both.\nLinked: an edit sets child and adult Link alike.\nNot linked: an edit sets only the Link chosen here.";
    static const char* const LABS[2] = {"Camera Mode:", "Link:"};
    float labW = hsk::LabelColumn(LABS, 2).labelW;
    float bw = 0;
    for (int v = 0; v < 2; v++) bw = fmaxf(bw, fmaxf(hsk::ButtonW(MV_NAME[v]), hsk::ButtonW(MA_NAME[v])));
    hsk::Section("Edit");
    HeaderRow("Camera Mode:", labW, bw, MV_NAME, &g_mv, &g_viewLink, hV, hVL, "hv");
    HeaderRow("Link:", labW, bw, MA_NAME, &g_ma, &g_ageLink, hA, hAL, "ha");
}
// 1.12.160 (15b): a row only one camera mode uses (or the glide between them): kept the same in both modes (an edit
// sets both, EditMask(true)), greyed with the reason while the other mode is chosen. view -1: a row of both modes
struct RowOwnT { int view; const char* why; };
bool RowTpCam(const SetMenu& m) { return m.tab == MT_CAMERA && (m.sec == MS_TP || m.sec == MS_TPH || m.sec == MS_GCAM); }
RowOwnT RowOwn(const Setting& e) {
    if (e.m.fl & MF_FP) return {0, "Only used through his eyes: choose First Person at the top to change it."};
    if (e.p == &g_view.swIn) return {0, "The glide into his eyes: choose First Person at the top to change it."};
    if (e.p == &g_view.headHide) return {0, "Part of the glide into his eyes (and back out): choose First Person at the top to change it."};
    if (e.p == &g_view.swOut) return {1, "The glide out to the camera behind him: choose Third Person at the top to change it."};
    if (e.p == &g_tune.aimToFp) return {1, "Aiming while the camera is behind him: choose Third Person at the top to change it."};
    if (RowTpCam(e.m)) return {1, "The camera behind him: choose Third Person at the top to change it."};
    return {-1, nullptr};
}
float OwnNoteW() { return ImGui::CalcTextSize("Third Person only").x + ImGui::GetStyle().ItemSpacing.x * 2; }
void OwnNote(const RowOwnT& o) {
    ImGui::SameLine();
    hsk::Label(o.view ? "Third Person only" : "First Person only", hsk::HintCol());
    hsk::Tip(o.why, true);
}
// (user 2026-11-25) the third person camera on the horse: each horse row and its row on the ground
float* const HORSE_ROW[5][2] = {{&g_tune.tpDistH, &g_tune.tpDist}, {&g_tune.tpHeightH, &g_tune.tpHeight},
    {&g_tune.tpSideH, &g_tune.tpSide}, {&g_tune.tpTiltH, &g_tune.tpTilt}, {&g_tune.tpLagH, &g_tune.tpLag}};
int HorseGround(const Setting& e) { for (auto& h : HORSE_ROW) if (e.p == h[0]) return SetOf(h[1]); return -1; }
// "Own values on horseback" switched on: the horse rows still at their defaults start from the values on the ground, in
// the slots the edit went to (a value set before stays)
void HorseFromGround(unsigned mask) {
    SlotCapture();
    for (auto& h : HORSE_ROW) {
        int i = SetOf(h[0]), g = SetOf(h[1]);
        if (i < 0 || g < 0) continue;
        for (int sl = 0; sl < SLOT_N; sl++)
            if ((mask >> sl & 1) && g_slot[i][sl] == SetDefP(SlotField(SET[i], sl))) g_slot[i][sl] = g_slot[g][sl];
    }
    SlotApply(SlotNow());
}
// a slot row's control: the chosen slot's value; a change goes to the slots EditMask gives. True = changed. A horse row's
// reset goes back to the chosen slot's value on the ground
bool SlotCtl(const Setting& e, const char* id, float w, bool dis, bool allViews) {
    int i = static_cast<int>(&e - SET), c = MSel(), g = HorseGround(e);
    float v = SlotVal(i, c);
    float def = g >= 0 ? SlotVal(g, c) : SetDefP(SlotField(e, c));
    if (!SetCtlD(e, &v, def, id, w, dis, g >= 0 ? "Back to the value on the ground" : nullptr)) return false;
    SlotSet(i, EditMask(allViews), v);
    return true;
}
// one row of the settings table
// 1.12.160 (15b): a slot row (Start / Camera / Link) shows and edits the slot the header chose (no "1st: ..." notes, no
// per-Link columns any more); the Controls tab's rows have one value
void SetRow(const Setting& e) {
    const SetMenu& m = e.m;
    ImGui::PushID(&e);
    VLabel(m.label, m.help);
    // 1.12.156 (user: Head / Body while walking sliders not the full width): a slider or choice spans both value columns
    bool wide = m.fmt || m.opts;
    ValCell();
    if (e.p == &g_tune.aimToFp && g_fpMode == FM_ORIGINAL) {
        // (user 2026-11-25) Original Style always aims through his eyes: the tick shows on and greyed (a copy: the stored
        // tick, Immersive Camera's, stays as it is)
        float one = 1.f;
        SetCtlD(e, &one, 1.f, "v", 0.f, true);
        hsk::Tip("Always on in Original Style: it always aims through his eyes. For the game's own aiming choose View: Default Game Camera.", true);
    } else if (SlotRow(e)) {
        RowOwnT o = RowOwn(e);
        bool other = o.view >= 0 && o.view != g_mv, note = other && !RowTpCam(m);  // (the Third person camera section says it once)
        bool dis = g_colDis[0] || other;
        int bs = SetOf(&g_tune.backSpeed);  // nothing to fade while Backwards speed is 100 %
        if ((m.fl & MF_BACKZONE) && (bs >= 0 ? SlotVal(bs, MSel()) : g_tune.backSpeed) >= 1.f) dis = true;
        SlotCtl(e, "v", wide ? SpanW() - (note ? OwnNoteW() : 0.f) : 0.f, dis, o.view >= 0);
        if (note) OwnNote(o);
    } else {
        bool dis = g_colDis[0] || ((m.fl & MF_BACKZONE) && g_tune.backSpeed >= 1.f);
        SetCtl(e, e.p, "v", wide ? SpanW() : 0, dis);
    }
    ImGui::PopID();
}
// a section's table rows showing now, in the order of their positions (from .. to: a part of them, around a
// hand-written row)
void SetRows(int tab, int sec, int from = 0, int to = 255) {
    int idx[24], n = 0;
    for (int i = 0; i < SET_N && n < 24; i++) {
        const SetMenu& m = SET[i].m;
        if (!SetShown(m, tab, sec) || m.pos < from || m.pos > to) continue;
        int k = n++;
        for (; k > 0 && SET[idx[k - 1]].m.pos > m.pos; k--) idx[k] = idx[k - 1];
        idx[k] = i;
    }
    for (int k = 0; k < n; k++) SetRow(SET[idx[k]]);
}
// 1.12.141 (user: up to three walk speeds, one by default). 1.12.156 (user: three buttons instead of sliders and "+ Add"):
// line 1 "Walk speeds" = Speed 1 | Speed 2 | Speed 3 side by side (as the header's camera mode buttons: the chosen one
// bright; a speed that is off dim); line 2 = the chosen speed's slider (Speed 2 / 3: an On tick first, the slider greyed
// while off). Speed 1 is always on. Off = 0 in the file (walk_speed_2 / _3); the value comes back when switched on
// 1.12.159 (user: three is too much): Speed 1 | Speed 2 only; walk_speed_3 stays in the file, unused
int g_walkSel;  // the speed whose slider shows (0..1)
void WalkRows() {
    float* sp[3] = {&g_tune.walkSpeed, &g_tune.walkSpeed2, &g_tune.walkSpeed3};
    static float last[3] = {0.5f, 0.75f, 1.f};  // a speed switched off comes back with this value
    const Tune& D = TuneDef();
    const float def[3] = {D.walkSpeed, D.walkSpeed2, D.walkSpeed3};
    const ImGuiStyle& st = ImGui::GetStyle();
    const char* hB = "The Walk button's speeds, as a share of his normal speed. Tap / Double tap: each press goes off -> Speed 1 -> Speed 2 (when on) -> off. Hold uses Speed 1. Pick a speed to set it below.";
    ImGui::PushID("walksp");
    VLabel("Walk speeds", hB);
    ValCell();
    float gap = hsk::Em() * 0.1f;   // (the two buttons stand together)
    float bw = (SpanW() - hsk::ResetSpace() - gap) / 2;  // 1.12.156 (user): the buttons as wide as the slider below
    if (g_walkSel > 1) g_walkSel = 0;
    for (int k = 0; k < 2; k++) {
        if (k) ImGui::SameLine(0, gap);
        bool on = k == 0 || *sp[k] > 0, sel = g_walkSel == k;
        char lab[24]; snprintf(lab, sizeof lab, "Speed %d##ws%d", k + 1, k);
        int pc = 1;
        if (sel) ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[ImGuiCol_ButtonActive]);
        else { ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[ImGuiCol_FrameBg]); if (!on) { ImGui::PushStyleColor(ImGuiCol_Text, st.Colors[ImGuiCol_TextDisabled]); pc = 2; } }
        if (hsk::Button(lab, k == 0 ? "Speed 1: always on (Hold uses it)." : on ? "On: one more press of the Walk button after Speed 1 goes here, the next one walking is off. Pick it to change it below." : "Off: pick it, then tick On below.", bw)) g_walkSel = k;
        ImGui::PopStyleColor(pc);
    }
    int k = g_walkSel;
    bool on = k == 0 || *sp[k] > 0;
    ValNextRow();
    if (k > 0) {
        bool t = on;
        if (hsk::Tick("On##wson", &t, "Switches this walk speed on or off.")) {
            if (t) *sp[k] = last[k] > 0 ? last[k] : 0.75f;
            else { last[k] = *sp[k]; *sp[k] = 0; if (g_walkStep > k) WalkOff(); }
            on = t;
        }
        ImGui::SameLine();
    }
    float d = (on ? *sp[k] : last[k]) * 100;
    float w = SpanW() - hsk::ResetSpace();  // both value columns (the cbtn table has three)
    if (!on) ImGui::BeginDisabled();
    ImGui::SetNextItemWidth(w);
    char fmt[24]; snprintf(fmt, sizeof fmt, "Speed %d: %%.0f %%%%", k + 1);
    if (ImGui::SliderFloat("##wsv", &d, 1, 100, fmt, ImGuiSliderFlags_AlwaysClamp)) { if (on) *sp[k] = d / 100; else last[k] = d / 100; }
    Pr(__LINE__);
    hsk::Tip(hB);
    if (!on) ImGui::EndDisabled();
    char t[32];
    if (def[k] > 0) snprintf(t, sizeof t, "%.0f %%", static_cast<double>(def[k] * 100)); else snprintf(t, sizeof t, "off");
    if (hsk::Reset(IsDef(*sp[k], def[k]), t)) {
        if (*sp[k] > 0) last[k] = *sp[k];
        *sp[k] = def[k];
        if (k > 0 && def[k] <= 0 && g_walkStep > k) WalkOff();
    }
    ImGui::PopID();
}
int SetCount(int tab, int sec) {
    int n = 0;
    for (int i = 0; i < SET_N; i++) if (SetShown(SET[i].m, tab, sec)) n++;
    return n;
}
// a section: its title and table; false (nothing drawn) while it has no row to show. hand: its hand-written rows
// showing now; view: the heads First person | Third person
bool BeginSec(const char* title, int tab, int sec, int hand, bool view) {
    if (SetCount(tab, sec) + hand == 0) return false;
    hsk::Section(title);
    return view ? BeginViewCols(title) : BeginCols(title);
}
// a feature's row (FEAT, [move] feature_*): a tick for first person and one for third person
bool FeatAny(int f) { return g_tune.*FEAT[f][0] != 0 || g_tune.*FEAT[f][1] != 0; }
// 1.12.160 (15b): the feature's tick in the slot the header chose (Camera / Link tabs: registry.inc *_on slot rows)
bool FeatSel(int f) { int i = SlotFeatRow(f); return i >= 0 ? SlotVal(i, MSel()) != 0 : FeatAny(f); }
// its row: on the settings tabs the chosen slot's tick; the Controls tab's mouse aim (no slot row, no header): a tick per
// camera mode under the heads First person | Third person
void FeatRow(int f, const char* label, const char* help) {
    const Tune& D = TuneDef();
    ImGui::PushID(1000 + f);
    VLabel(label, help);
    int i = SlotFeatRow(f);
    if (i >= 0) {
        ValCell();
        float v = SlotVal(i, MSel());
        bool ch = Tick("##t", &v); hsk::Tip(help);
        if (ResetTick(&v, D.*FEAT[f][g_mv])) ch = true;
        if (ch) SlotSet(i, EditMask(), v);
    } else
        for (int v = 0; v < 2; v++) {
            float* p = &(g_tune.*FEAT[f][v]);
            ColCell(v);
            Tick(v ? "##tp" : "##fp", p); hsk::Tip(help);
            ResetTick(p, D.*FEAT[f][v]);
        }
    ImGui::PopID();
}

// ---- Start: the view and the most used rows (menu-v3.md section 4; Preset, Invert, Menu size: R6) ----
void TabStart() {
    LabBegin(MT_START);
    // (user 2026-11-26) the tab in sections with a keyword each: Mode, Look, Crosshair (not its row's own name)
    hsk::Section("Mode");
    if (BeginCols("sview")) {
        // menu v2 step 6: the views. Picking one starts in it: Immersive Camera with first person on, the others off.
        // 1.12.147 (user): First person + Third person = Immersive Camera
        const char* hM = "Immersive Camera: through his eyes or the mod's camera behind him; the first person button or zooming in / out switches.\nOriginal Style: the game's view, first person when you aim, press the camera mode button or zoom all the way in.\nDefault Game Camera: the mod changes no camera but its distance when you zoom; first person by the camera mode button or zooming all the way in.";
        static const char* const FM_LABEL[FM_N] = {"Immersive Camera", "Original Style", "Default Game Camera"};
        static const char* const FM_HELP[FM_N] = {
            "Immersive Camera: through his eyes or the mod's camera behind him; the first person button or zooming in / out switches.",
            "Original Style: the game's view, first person when you aim, press the camera mode button or zoom all the way in.",
            "Default Game Camera: the mod changes no camera but its distance when you zoom; first person by the camera mode button or zooming all the way in."};
        VLabel("View", hM);
        ValCell();
        const int defM = FM_IMM;   // (its reset: Immersive Camera, first person on, as picking it)
        // (user 2026-11-26: people do not find the dropdown) the views as buttons side by side, as the header's camera
        // mode buttons: the chosen one bright, the others dim; a click applies at once. One name wider than its share
        // of the row: the buttons go below each other at the row's full width. "First person now" is gone (user): the
        // first person button and picking a view set it
        {
            const ImGuiStyle& st = ImGui::GetStyle();
            float gap = hsk::Em() * 0.1f;
            float full = SpanW() - hsk::ResetSpace();
            const int n = FM_N;
            float bw = (full - gap * static_cast<float>(n - 1)) / static_cast<float>(n);
            bool stackV = false;
            for (int i = 0; i < FM_N; i++) stackV = stackV || ImGui::CalcTextSize(FM_LABEL[i]).x + st.FramePadding.x * 2 > bw;
            if (stackV) bw = full;
            for (int i = 0; i < FM_N; i++) {
                if (i && !stackV) ImGui::SameLine(0, gap);
                bool on = g_fpMode == i;
                char b[48];
                snprintf(b, sizeof b, "%s##fm%d", FM_LABEL[i], i);
                if (!on) {
                    ImGui::PushStyleColor(ImGuiCol_Text, st.Colors[ImGuiCol_TextDisabled]);
                    ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[ImGuiCol_FrameBg]);
                } else ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[ImGuiCol_ButtonActive]);
                if (hsk::Button(b, FM_HELP[i], bw) && !on) { g_fpMode = i; s.toggled = i == FM_IMM; }
                ImGui::PopStyleColor(on ? 1 : 2);
            }
            if (ResetBtn(g_fpMode == defM, "%s", FM_LABEL[defM])) { g_fpMode = defM; s.toggled = true; }
        }
        g_colDis[0] = g_colDis[1] = !(g_fpMode == FM_ORIGINAL || g_fpMode == FM_IMM);
        SetRows(MT_START, MS_VIEW);  // Aiming goes to first person
        EndCols();
    }
    hsk::Section("Look");
    if (BeginViewCols("smain")) {
        SetRows(MT_START, MS_MAIN);  // field of view, look speed, head bob, camera shake, horizon
        EndCols();
    }
    hsk::Section("Crosshair");
    if (BeginCols("sdot")) {
        const char* hX = "Off: only the game's own crosshair while you aim.\nAlways: also a dot in the middle of the screen in first person.";
        static const char* const CX_LABEL[2] = {"Off", "Always"};
        VLabel("Centre dot", hX);
        ValCell();
        hsk::Choice("##cx", &g_view.cross, CX_LABEL, 2, hX, &VIEW_DEF.cross);
        ColCell(1);
        int sz = SetOf(&g_view.crossSize);
        hsk::Label("size"); ImGui::SameLine();
        if (sz >= 0) SlotCtl(SET[sz], "sz", hsk::Room(), g_view.cross == 0, false);  // 1.12.160: a slot row
        // (R6, 1.12.118: a Menu size row was here for the menu's own window; HSML 2.1: HSML's menu has the Menu size, and
        // the row only showed in that window, which is gone: menu_size stays in the settings file)
        EndCols();
    }
}

// ---- Camera: looking around, switching views, the third person camera, re-center while walking, Original style ----
void DotColourRow() {
    const char* h = "Colour and opacity of the centre dot (Start tab, Centre dot: Always). Click the square to pick one.";
    bool noDot = g_view.cross == 0;
    VLabel("Dot colour", h);
    ValCell();
    if (noDot) ImGui::BeginDisabled();
    hsk::ControlW(0.f, true);
    ImGui::ColorEdit4("##xc", g_view.crossCol, ImGuiColorEditFlags_AlphaBar); Pr(__LINE__); hsk::Tip(h);
    bool same = true;
    for (int i = 0; i < 4; i++) same = same && IsDef(g_view.crossCol[i], VIEW_DEF.crossCol[i]);
    if (ResetBtn(same, "white, %.0f %% opaque", VIEW_DEF.crossCol[3] * 100)) for (int i = 0; i < 4; i++) g_view.crossCol[i] = VIEW_DEF.crossCol[i];
    if (noDot) ImGui::EndDisabled();
}
void TabCamera() {
    LabBegin(MT_CAMERA);
    if (BeginSec("Looking around", MT_CAMERA, MS_LOOK, g_menuAdv ? 1 : 0, true)) {
        SetRows(MT_CAMERA, MS_LOOK, 0, 1);    // look smoothing
        if (g_menuAdv) DotColourRow();        // position 2
        SetRows(MT_CAMERA, MS_LOOK, 3);       // eye height
        EndCols();
    }
    if (BeginSec("Switching views", MT_CAMERA, MS_SWITCH, 0, true)) {
        SetRows(MT_CAMERA, MS_SWITCH);
        EndCols();
    }
    // 1.12.80 (menu v2): out of Debug; menu v2 step 6: on / off is View = Third person. 1.12.97 / 1.12.102: with the
    // Debug choice "Third person camera: the game's" its own values show instead (MS_GCAM)
    hsk::Section("Third person camera");
    {
        // 1.12.160 (15b): per Link by the header like every row (its "Apply to both Links" tick and Young | Adult columns gone)
        // (user 2026-12-06, GameBanana feedback): Original Style / Default Game Camera: the game's camera's own rows
        // (distance, height, side, tilt; its field of view not yet), as the Debug choice "the game's" in Immersive Camera
        bool og = g_fpMode != FM_IMM, tp = g_mv == 1, gcam = og || g_tune.tpGame != 0;  // 1.12.148: + Third person chosen above
        if (!g_mv) hsk::Tip("Third Person only: choose Third Person at the top.");   // (user 2026-11-26: the head's tooltip, no text line)
        else if (og) hsk::Tip("Original Style / Default Game Camera: these move the game's own camera.");
        if (!tp) ImGui::BeginDisabled();
        if (!og && gcam) hsk::Hint("Debug: Third person camera = the game's.");
        if (BeginCols("tpc")) {
            if (og) SetRows(MT_CAMERA, MS_GCAM, 0, 4);   // field of view: proposed (Hookshot's own FOV hook, hs_rt D_fov)
            else if (gcam) SetRows(MT_CAMERA, MS_GCAM);
            else {
                // (user 2026-11-25) "On ground" and, below it in the same columns, "On horse": its tick and its own values
                // (greyed while the tick is off: on the horse the camera is then the same as on the ground)
                SubHead(s.riding ? "On ground" : "On ground (now)");
                SetRows(MT_CAMERA, MS_TP);
                SubHead(s.riding ? "On horse (now)" : "On horse");
                int hi = SetOf(&g_tune.tpHorse);
                bool was = hi >= 0 && SlotVal(hi, MSel()) != 0;
                SetRows(MT_CAMERA, MS_TPH, 0, 0);   // Own values on horseback
                bool own = hi >= 0 && SlotVal(hi, MSel()) != 0;
                if (own && !was) HorseFromGround(EditMask(true));
                g_colDis[0] = g_colDis[1] = !own;
                SetRows(MT_CAMERA, MS_TPH, 1);
                g_colDis[0] = g_colDis[1] = false;
            }
            EndCols();
        }
        if (!tp) ImGui::EndDisabled();
    }
    // 1.12.76 (step 2): the walking re-center ([recenter] walk_*); 1.12.78: riding uses the same values. Its on / off
    // per view = the feature (was Movement "View follows walk" and View "Follow behind": the same value)
    if (BeginSec("Re-center while walking", MT_CAMERA, MS_RC, 1, true)) {
        FeatRow(FT_RC, "Re-center", "While he walks or rides, the view turns back by itself to where he is going.");
        g_colDis[0] = g_colDis[1] = !FeatSel(FT_RC);  // 1.12.160: the chosen slot's
        // 1.12.137 (user): "On ground" and, aligned below it in the same columns, "On horse" (its own values, the lean);
        // the body rows stay on the ground (body.inc: no walk align while riding)
        SubHead(s.riding ? "On ground" : "On ground (now)");
        SetRows(MT_CAMERA, MS_RC);
        SubHead(s.riding ? "On horse (now)" : "On horse");
        SetRows(MT_CAMERA, MS_RCH, 0, 7);
        g_colDis[0] = g_colDis[1] = false;  // the lean is not the re-center: its own 0 is its off
        SetRows(MT_CAMERA, MS_RCH, 8);
        EndCols();
    }
    // 1.10.66: what ends first person in Original style
    // 1.12.80 (menu v2): one tick per action type; Z-target / Talk also stand for EXIT_ZT / EXIT_TALK (were two extra ticks)
    // R4 (menu v3): the only home of these ticks (the action groups' own "In Original style" option is gone)
    hsk::Section("Original Style");
    if (g_fpMode != FM_ORIGINAL) hsk::Tip("Used with View: Original Style.");
    if (g_fpMode != FM_ORIGINAL) ImGui::BeginDisabled();
    // Phase B: one tick per action type (added ones too); basic movement / aiming never end it (by what he does, not the type)
    int tl[TY_MAX], tn = TypeList(tl);
    int nEx = 0, nAll = 0;
    for (int k = 0; k < tn; k++) if (tl[k] != HF_MOVE && tl[k] != HF_AIM) { nAll++; if (g_exit & TypeExitBits(tl[k])) nEx++; }
    char cnt[24]; snprintf(cnt, sizeof cnt, "%d of %d", nEx, nAll);
    bool exOpen = ImGui::TreeNode("exits", "These action groups end first person");
    hsk::ProbedTree(__LINE__, "menu.inc");   // (a tree line: the check also tries A on it)
    hsk::Tip("Ticked action groups switch back to the game's view.");
    hsk::SameLineIfFits(ImGui::CalcTextSize(cnt).x); ImGui::TextDisabled("%s", cnt);  // (after the label; HSML 2.1: below it when it doesn't fit)
    if (exOpen) {
        if (ImGui::BeginTable("exitt", hsk::Narrow() ? 1 : 2, ImGuiTableFlags_SizingStretchSame, ImVec2(hsk::Room(), 0))) {   // (HSML 2.1: the kit's narrow rule; was 40 letters)
            for (int k = 0; k < tn; k++) {
                int g = tl[k];
                if (g == HF_MOVE || g == HF_AIM) continue;
                ImGui::PushID(g);
                ImGui::TableNextColumn();
                u64 bits = TypeExitBits(g);
                bool on = (g_exit & bits) != 0;
                if (ImGui::Checkbox(TypeLabel(g), &on)) g_exit = on ? g_exit | bits : g_exit & ~bits;
                Pr(__LINE__);
                hsk::Tip("Doing this ends first person.");
                if (ResetBtn((g_exit & bits) == (EXIT_DEF & bits), "%s", (EXIT_DEF & bits) ? "on" : "off")) g_exit = (g_exit & ~bits) | (EXIT_DEF & bits);
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (hsk::Button("Defaults", "Back to the default ticks.")) g_exit = EXIT_DEF;
        ImGui::TreePop();
    }
    if (g_fpMode != FM_ORIGINAL) ImGui::EndDisabled();
}

// ---- Link: his head and body following your look, walking backwards, his body while walking ----
void TabLink() {
    LabBegin(MT_LINK);
    if (BeginSec("Following your look", MT_LINK, MS_FOLLOW, 2, true)) {
        FeatRow(FT_HEAD, "His head follows your look", "His head turns to where you look.");
        FeatRow(FT_BODY, "His body follows your look", "His body turns toward where you look.");
        SetRows(MT_LINK, MS_FOLLOW);  // attacks turn to a near enemy
        EndCols();
    }
    if (BeginSec("Head", MT_LINK, MS_HEAD, 0, false)) {
        SetRows(MT_LINK, MS_HEAD);
        EndCols();
    }
    if (BeginSec("Walking backwards", MT_LINK, MS_BACK, 1, true)) {
        FeatRow(FT_BACK, "Walk backwards (stick back)", "Stick back: he walks backwards facing the view instead of turning round.");
        g_colDis[0] = g_colDis[1] = !FeatSel(FT_BACK);  // 1.12.160: the chosen slot's
        SetRows(MT_LINK, MS_BACK);
        EndCols();
    }
    // 1.11.8 (user): no Roll mode row, Turn to stick fixed (Keep view still in the code: tune.py rollMode=1)
    if (BeginSec("Body while walking", MT_LINK, MS_BODY, 0, false)) {
        SetRows(MT_LINK, MS_BODY);
        EndCols();
    }
}

// ---- Controls: menu, buttons, sticks, mouse (1.12.80, menu v2: the Mouse sensitivity row removed (Decision 9):
// mouse_aim_sens still loads and stays the fallback until the free look moved once) ----
void TabCtrl() {
    LabBegin(MT_CTRL);
    hsk::Section("Buttons");
    const char* const BL[B_N] = {"Camera mode", "This menu", "Walk", "Sprint", "Camera distance", "Re-center"};
    const char* const BH[B_N] = {"Goes into first person in any View; pressed again, back to the View's camera.", "Opens / closes this menu.", "Walks instead of running (Walk button speed below).",
                                 "Sprints. Tap / Double tap: on until he stops or does something else; Hold: while held.",
                                 "Held, the right stick up / down moves the camera in / out; all the way in = first person (Camera distance below).",
                                 "The game's own camera re-center (its R3 tap): the camera turns behind him. Tap: on release, when let go within the time and no other button used that press, so it can share R3 with Camera mode (hold) and Camera distance (held + stick)."};
    // 1.12.128 (user): the camera distance control's button; its Time = the push at the shortest distance that goes to first person
    const char* hZT = "Hold the button and move the right stick up (in) / down (out): it zooms at once, however long you hold. The camera does not turn meanwhile.";
    const char* hZS = "Only for going into first person: at the shortest distance, how long the stick must stay pushed in before the view goes to first person. The zoom itself has no wait.";
    const char* const TRIG_LABEL[3] = {"Tap", "Double tap", "Hold"};
    const char* const WALK_TRIG[3] = {"Tap (speeds / off)", "Double tap (speeds / off)", "Hold (walk while held)"};
    const char* const SPRINT_TRIG[3] = {"Tap (on / off)", "Double tap (on / off)", "Hold (sprint while held)"};
    const char* hB = "One button or two together. Press Set, then the button(s), then let go.";
    const char* hT = "Tap: on press. Double tap: two quick presses. Hold: held for the time.\nWalk: Hold = walks while held (first speed); Tap / Double tap = the next walk speed, after the last one off.";
    const char* hS = "Double tap: most time between the presses. Hold: how long to hold. Re-center Tap: the longest press that still counts.";
    const char* hK = "A keyboard key that does the same. Press Set, then the key; Esc = none.";
    // 1.12.113 (user: more responsive): too narrow for the five columns, each binding is a block: its name, then
    // Button / Trigger / Time / PC key one per line. HSML 2.1 (5c): the kit's binding table (hsk::BeginBinds): blocks
    // when the page is narrow or its columns don't fit (this table's trigger names are long: "Double tap (speeds /
    // off)"), Set / X / reset, "Cancel" while recording (after the text when it is longer than the slot), X and the reset
    // greyed when there is nothing to clear / at the default
    const char* const HDRH[5] = {"", hB, hT, hS, hK};
    const char* const ALL_TRIG[9] = {TRIG_LABEL[0], TRIG_LABEL[1], TRIG_LABEL[2], WALK_TRIG[0], WALK_TRIG[1], WALK_TRIG[2], SPRINT_TRIG[0], SPRINT_TRIG[1], SPRINT_TRIG[2]};
    // 1.12.113 (user: the buttons were not in line): every name gets the widest name's room (the kit: at least "ZL + R3")
    float nameW = 0, keyW = 0, recW = 0;
    for (int i = 0; i < B_N; i++) {
        char t[48];
        BindName(g_bind[i].mask, t, sizeof t); nameW = fmaxf(nameW, ImGui::CalcTextSize(t).x);
        HostKeyName(g_bind[i].key, t, sizeof t); keyW = fmaxf(keyW, ImGui::CalcTextSize(t).x);
    }
    for (int k = 0; k <= 6; k++) { char t[48]; snprintf(t, sizeof t, "Press, let go (%d s)", k); recW = fmaxf(recW, ImGui::CalcTextSize(t).x); }
    if (HOST_PC) keyW = fmaxf(keyW, ImGui::CalcTextSize("Press a key").x);   // (the key cell's slot holds its recording text)
    hsk::Binds bt;
    if (hsk::BeginBinds(bt, "binds", HOST_PC, nameW, keyW, HDRH, BL, B_N, recW, ALL_TRIG, 9)) {   // (no PC key column without a keyboard)
    for (int i = 0; i < B_N; i++) {
        Bind& b = g_bind[i];
        char nm[48], dn[48], rec[48];
        ImGui::PushID(i);
        hsk::BindCell(bt, 0); hsk::BindAction(BL[i], BH[i]);
        hsk::BindCell(bt, 1);
        {
            float left = 6.f - static_cast<float>(Ticks() - g_capTick) / static_cast<float>(TickFreq());
            snprintf(rec, sizeof rec, "Press, let go (%.0f s)", static_cast<double>(left > 0 ? left : 0));
            BindName(b.mask, nm, sizeof nm);
            BindName(BIND_DEF[i].mask, dn, sizeof dn);
            // 1.12.91 (user): every binding can be cleared (X, greyed when empty); 1.12.167 (user): the menu's too (the
            // shared Mod Menu opens without it)
            switch (hsk::BindSet(bt, 1, nm, g_capBind == i, rec, b.mask != 0, b.mask == BIND_DEF[i].mask, dn, hB)) {
                case hsk::BIND_SET: g_capMask = 0; g_capArmed = false; g_capTick = Ticks(); g_capBind = i; break;
                case hsk::BIND_CANCEL: g_capBind = -1; break;
                case hsk::BIND_CLEAR: b.mask = 0; g_bindRun[i] = BindRun{}; if (i == B_WALK) WalkOff(); break;
                case hsk::BIND_RESET: b.mask = BIND_DEF[i].mask; g_bindRun[i] = BindRun{}; if (i == B_WALK) WalkOff(); break;
            }
        }
        if (i == B_ZOOM) {  // no trigger (held + stick), Time = the push to first person, no PC key (the wheel)
            hsk::BindCell(bt, 2); hsk::Label("Held + right stick", hsk::HintCol()); hsk::Tip(hZT);
            hsk::BindCell(bt, 3);
            ImGui::BeginDisabled(g_tune.zoomFp == 0);   // (its reset stays live)
            hsk::SliderF("##s", &b.time, 0.1f, 3.f, "%.1f s", hZS, nullptr, ImGuiSliderFlags_AlwaysClamp, hsk::Room() - hsk::ResetSpace());
            ImGui::EndDisabled();
            ResetFloat(&b.time, BIND_DEF[i].time, "%.1f s");
            if (HOST_PC) { hsk::BindCell(bt, 4); hsk::Label(g_tune.zoomWheel != 0 ? "Mouse wheel" : "None", hsk::HintCol()); hsk::Tip("The mouse wheel: Camera distance below."); }
            ImGui::PopID();
            continue;
        }
        hsk::BindCell(bt, 2);
        const char* const* trigL = i == B_WALK ? WALK_TRIG : i == B_SPRINT ? SPRINT_TRIG : TRIG_LABEL;
        if (hsk::Choice("##t", &b.trig, trigL, 3, hT, &BIND_DEF[i].trig)) {   // (changed or reset: the same follows)
            g_bindRun[i] = BindRun{}; if (b.trig == TR_DOUBLE && b.time > 0.8f) b.time = 0.35f;
            if (i == B_WALK) WalkOff();
        }
        hsk::BindCell(bt, 3);
        bool noTime = (b.trig == TR_TAP && i != B_RECENTER) || ((i == B_WALK || i == B_SPRINT) && b.trig == TR_HOLD);  // 1.12.175: re-center Tap has a time
        ImGui::BeginDisabled(noTime);   // (its reset stays live)
        float tw = hsk::Room() - hsk::ResetSpace();
        if (b.trig == TR_DOUBLE || (b.trig == TR_TAP && i == B_RECENTER)) hsk::SliderF("##s", &b.time, 0.1f, 0.8f, "%.2f s", hS, nullptr, ImGuiSliderFlags_AlwaysClamp, tw);
        else hsk::SliderF("##s", &b.time, 0.2f, 3.f, "%.1f s", hS, nullptr, ImGuiSliderFlags_AlwaysClamp, tw);
        ImGui::EndDisabled();
        ResetFloat(&b.time, BIND_DEF[i].time, b.trig == TR_DOUBLE || (b.trig == TR_TAP && i == B_RECENTER) ? "%.2f s" : "%.1f s");
        if (!HOST_PC) { ImGui::PopID(); continue; }
        hsk::BindCell(bt, 4);
        HostKeyName(b.key, nm, sizeof nm);
        char dk[32]; HostKeyName(BIND_DEF[i].key, dk, sizeof dk);
        switch (hsk::BindSet(bt, 4, nm, HostCapturingKey() == i, "Press a key", b.key != 0, b.key == BIND_DEF[i].key, dk, hK)) {   // 1.12.91: X clears the key
            case hsk::BIND_SET: HostCaptureKey(i); break;
            case hsk::BIND_CANCEL: HostCaptureKey(-1); break;
            case hsk::BIND_CLEAR: b.key = 0; break;
            case hsk::BIND_RESET: b.key = BIND_DEF[i].key; break;
        }
        ImGui::PopID();
    }
    hsk::EndBinds();
    }
    // 1.12.156 (user): nothing bound by default except the menu. 1.12.167 (user): the shipped defaults
    if (!g_sprintOk) hsk::Hint("Sprint: not found in this game build, the binding does nothing.");
    if (BeginCols("cbtn")) {
        WalkRows();                // 1.12.141 / 1.12.156: the three walk speeds
        SetRows(MT_CTRL, MS_BTN);  // (2026-12-06) Re-center time (the walk speeds are cells: WalkRows)
        EndCols();
    }
    if (BeginSec("Sticks", MT_CTRL, MS_STICK, 0, false)) {
        SetRows(MT_CTRL, MS_STICK);
        EndCols();
    }
    // 1.12.128 (user): the camera distance control (its button and push time: the Camera distance row above)
    if (BeginSec("Camera distance", MT_CTRL, MS_ZOOM, 0, false)) {
        SetRows(MT_CTRL, MS_ZOOM);
        EndCols();
    }
    // 1.12.65 (14e): the mouse while aiming (gain / damping / dead zone / flip / steer: Debug); its on / off per view
    // = the feature. 1.12.73 (user): Aim catch-up speed = the loop gain K (6.0 = 100 %)
    // 1.12.160 (15b): no header on Controls: Mouse aim's two ticks under the heads First person | Third person
    if (HOST_PC && (hsk::Section("Mouse"), BeginCols("Mouse", "First person", "Third person"))) {
        FeatRow(FT_AIM, "Mouse aim", "Aiming: the mouse turns the aim like the free look.");
        SetRows(MT_CTRL, MS_MOUSE);
        EndCols();
    }
}

// 1.12.76 (step 2): the Re-center tab (TabRc) is gone: Walking -> Movement tab, Z-target / Talking / After aiming / After
// getting up -> the Re-center lines of the ztarget / talk / aiming / damage groups (Actions)

// ---- Actions (1.12.8, menu rework phase B): only your entries. An entry = a group, an action (rule), a body state or
// an animation with lines of its own (camera and / or re-centering); everything else keeps the defaults. Add one from
// what plays now, the Recent list or Search. Lookup as before: group -> action -> body state -> animation ----
enum { EK_GROUP, EK_ACT, EK_STATE, EK_CLIP, EK_ALL };  // EK_ALL (1.12.113): All actions
struct EntRef { u8 k; s16 i; };
bool EntEq(EntRef a, EntRef b) { return a.k == b.k && a.i == b.i; }
// menu-side only: entries added this session (shown with no line yet), per age (1.12.13: an entry set per Link, no
// Both scope; the file always had both ages apart), one to open next frame
struct PinRef { EntRef e; s8 a; };
PinRef g_pin[192]; int g_pinN;
EntRef g_openNext = {255, -1};
bool Pinned(EntRef e, int a) { for (int i = 0; i < g_pinN; i++) if (EntEq(g_pin[i].e, e) && g_pin[i].a == a) return true; return false; }
void Pin(EntRef e, int a) { if (!Pinned(e, a) && g_pinN < 192) g_pin[g_pinN++] = PinRef{e, static_cast<s8>(a)}; g_openNext = e; }
void Unpin(EntRef e, int a) { for (int i = 0; i < g_pinN; i++) if (EntEq(g_pin[i].e, e) && g_pin[i].a == a) { g_pin[i] = g_pin[--g_pinN]; return; } }
// Phase B: an entry's kind (built-in group: cutscene ages, ...) and its action type (whose settings it uses, where it is listed)
int EntKind(EntRef e) { return e.k == EK_ALL ? -1 : e.k == EK_GROUP ? (e.i < HF_COUNT ? e.i : -1) : e.k == EK_ACT ? HF_NAMES[e.i].group : g_mem[e.i].group; }
int EntType(EntRef e) {
    if (e.k == EK_ALL) return HF_OTHER;  // (its defaults: the common ones)
    if (e.k == EK_GROUP) return e.i;
    if (e.k == EK_ACT) return RuleType(e.i);
    int t = MemType(e.i);
    return t >= 0 ? t : static_cast<int>(HF_OTHER);
}
// moved by the player (one sorting for both Links)
bool EntMoved(EntRef e) { return e.k == EK_ALL ? false : e.k == EK_ACT ? g_ruleTy[e.i] >= 0 : e.k != EK_GROUP && g_mem[e.i].type >= 0; }
// moves it to type t (-1 or its own type: back to the built-in sorting)
void EntMove(EntRef e, int t) {
    if (e.k == EK_ACT) { g_ruleTy[e.i] = static_cast<s8>(t < 0 || t == HF_NAMES[e.i].group ? -1 : t); return; }
    if (e.k == EK_GROUP || e.k == EK_ALL) return;
    Member& m = g_mem[e.i];
    m.type = -1;
    if (t >= 0 && t != MemType(e.i)) m.type = static_cast<s8>(t);  // its own type (rule / parent's): no move
}
int g_nowType = -1;  // the action type playing now (TabEntries, each frame)
const char* EntName(EntRef e, int age) {
    if (e.k == EK_ALL) return "All actions";
    if (e.k == EK_GROUP) return TypeLabel(e.i);
    if (e.k == EK_ACT) { const char* rl = RuleLabel(e.i, age); return rl ? rl : HF_NAMES[e.i].clip ? HF_NAMES[e.i].clip : HF_NAMES[e.i].n; }
    return g_mem[e.i].name;
}
// the entry's own data for one age (mask null: a group, every camera line is its own)
struct EntData { Prof* p; u32* mask; RcProf* rc; u8* rcMask; };
EntData EntAt(EntRef e, int a) {
    a = MS(a);  // 1.12.153: the camera mode the header shows
    if (e.k == EK_ALL) return {&g_all[a], &g_allMask[a], &g_allRc[a], &g_allRcMask[a]};
    if (e.k == EK_GROUP) return {&g_grp[a][e.i], nullptr, &g_grpRc[a][e.i], &g_grpRcMask[a][e.i]};
    if (e.k == EK_ACT) return {&g_act[a][e.i].p, &g_act[a][e.i].mask, &g_act[a][e.i].rc, &g_act[a][e.i].rcMask};
    Member& m = g_mem[e.i];
    return {&m.p[a], &m.mask[a], &m.rc[a], &m.rcMask[a]};
}
// what it inherits (group: the defaults; clip: its group + its body state's lines)
// Phase B: from its action type; a clip's body state counts when it sits in the same kind and type
void EntBase(EntRef e, int a, Prof& p, RcProf& r) {
    int g = EntType(e);
    r = RC_EDEF;
    if (e.k == EK_GROUP || e.k == EK_ALL) { p = DefaultProf(g); return; }
    a = MS(a);  // 1.12.153: the camera mode the header shows
    p = GroupProf(a, g);  // 1.12.113: with All actions
    RcApply(r, g_grpRc[a][g], g_grpRcMask[a][g]);
    RcApply(r, g_allRc[a], AllRcFor(a, g));
    if (e.k == EK_CLIP) {
        int si = MemParent(e.i);
        if (si >= 0 && g_mem[si].group == g_mem[e.i].group && MemType(si) == g) { ApplyMask(p, g_mem[si].p[a], g_mem[si].mask[a]); RcApply(r, g_mem[si].rc[a], g_mem[si].rcMask[a]); }
    }
}
int CamLines(EntRef e, int a) {  // a group counts the lines that differ from its default
    EntData d = EntAt(e, a);
    if (d.mask) return OwnLines(*d.mask);
    Prof def = DefaultProf(e.i); int n = 0;
    for (int f = 0; f < PF_COUNT; f++) {
        u8 sz = PFIELDS[f].kind ? 1 : 4;
        if (__builtin_memcmp(reinterpret_cast<u8*>(d.p) + PFIELDS[f].off, reinterpret_cast<u8*>(&def) + PFIELDS[f].off, sz)) n++;
    }
    return n;
}
bool EntRcOwn(EntRef e, int a);
bool EntHas1(EntRef e, int a) {  // 1.12.76 (step 2): a group's re-center vs its defaults
    // 1.12.80 (menu v2): the Z-target action type also with its Look higher / lower changed (shown in its box)
    // Phase B: or moved (listed in its new action type, both Links)
    return CamLines(e, a) > 0 || EntRcOwn(e, a) || (e.k == EK_GROUP && e.i == HF_ZT && g_tune.focusPitch != Tune{}.focusPitch) || EntMoved(e);
}
// 1.12.153: own settings in either camera mode (listed, Changed) whichever mode the header shows
bool EntHas(EntRef e, int a) {
    int mv = g_mv; bool h = false;
    for (int v = 0; v < 2 && !h; v++) { g_mv = v; h = EntHas1(e, a); }
    g_mv = mv;
    return h;
}
void EntCopyAge(EntRef e, int from) {  // the other Link takes this one's lines (Copy to ...)
    EntData s0 = EntAt(e, from), d = EntAt(e, 1 - from);
    *d.p = *s0.p; *d.rc = *s0.rc; *d.rcMask = *s0.rcMask;
    if (d.mask) *d.mask = *s0.mask;
}
void EntClear(EntRef e, int a) {
    EntData d = EntAt(e, a);
    if (d.mask) *d.mask = 0; else *d.p = DefaultProf(e.i);
    if (d.mask) *d.rcMask = 0; else GroupRcReset(MS(a), e.i);  // 1.12.76 (step 2): a group's default re-center lines
    if (!d.mask && e.i == HF_ZT) g_tune.focusPitch = Tune{}.focusPitch;  // 1.12.80 (menu v2): its Look higher / lower (both Links)
}
// what plays now uses this entry (only entries of the group playing; the age playing). Phase B: of the action type playing
bool EntNow(EntRef e, int nr, int a) {
    if (e.k == EK_ALL) return false;
    if (nr < 0 || a != g_age || EntType(e) != g_nowType) return false;
    if (e.k == EK_GROUP) return true;
    if (e.k == EK_ACT) return e.i == nr;
    return g_mem[e.i].group == HF_NAMES[nr].group && StrEq(g_mem[e.i].name, e.k == EK_STATE ? g_nowAs : g_nowClip);
}
bool ContainsCi(const char* s, const char* q) {
    if (!s) return false;
    for (; *s; s++) {
        int i = 0;
        while (q[i] && s[i] && ((s[i] | 32) == (q[i] | 32) || s[i] == q[i])) i++;
        if (!q[i]) return true;
    }
    return false;
}

// options added from "+ option" with nothing changed yet: listed until their x, Remove entry or the next game start
struct OpOpen { EntRef e; s8 a; s8 o; };
OpOpen g_opOpen[64]; int g_opOpenN;
int OpOpenAt(EntRef e, int a, int o) {
    for (int i = 0; i < g_opOpenN; i++) if (EntEq(g_opOpen[i].e, e) && g_opOpen[i].a == a && g_opOpen[i].o == o) return i;
    return -1;
}
void OpClose(EntRef e, int a, int o) {  // o < 0: every option of the entry
    for (int i = g_opOpenN - 1; i >= 0; i--)
        if (EntEq(g_opOpen[i].e, e) && g_opOpen[i].a == a && (o < 0 || g_opOpen[i].o == o)) g_opOpen[i] = g_opOpen[--g_opOpenN];
}
bool PfUsed(const PField& pf, const Prof& eff) {
    u8 mode = eff.mode;  // 1.12.121: show 4 = only with You can look: Neck range
    return !((pf.show == 1 && mode != M_ADD) || (pf.show == 2 && mode != M_FULL) || (pf.show == 3 && mode == M_OFF) || (pf.show == 4 && eff.look != L_NECK));
}
bool PfDiff(const Prof& a, const Prof& b, int f) {
    return __builtin_memcmp(reinterpret_cast<const u8*>(&a) + PFIELDS[f].off, reinterpret_cast<const u8*>(&b) + PFIELDS[f].off, PFIELDS[f].kind ? 1 : 4) != 0;
}
// the camera lines of one entry: p its own values, m its mask (null: a group, every line its own, def its default),
// eff what plays (inherited + own)
struct CamEd { Prof* p; u32* m; Prof eff; Prof def; };
Prof g_camInh;  // what the entry being drawn inherits (its action type, ...): its reset buttons' target (EditEntry)
RcProf g_rcInh;
bool CamOwn(const CamEd& c, int f) { return c.m ? (*c.m & (1u << f)) != 0 : PfDiff(*c.p, c.def, f); }
void CamReset(CamEd& c, int f) { if (c.m) *c.m &= ~(1u << f); else ApplyMask(*c.p, c.def, 1u << f); }
// a line's control: the inherited value until changed; a change makes it the entry's own
// what a profile line shows for p's value
void PfText(const PField& pf, const Prof& p, char* out, int cap) {
    const u8* a = reinterpret_cast<const u8*>(&p) + pf.off;
    if (pf.kind) { snprintf(out, static_cast<size_t>(cap), "%s", PLABELS[pf.kind][*a]); return; }
    float v; __builtin_memcpy(&v, a, 4);
    v = PfVal(static_cast<int>(&pf - PFIELDS), v);  // glides: a softness of General: its value
    snprintf(out, static_cast<size_t>(cap), pf.fmt, static_cast<double>(v * pf.scale));
}
// the control + its reset button: a custom setting goes back to its action type's value (= unticking it), an action type to the default
const char* g_backTxt = "Back to the action group's value";  // reset tooltip of an entry's line (All actions: default)
void CamCtl(CamEd& c, int f) {
    Prof tmp = CamOwn(c, f) ? *c.p : c.eff;  // 1.12.113: a group's line it keeps at its default shows All actions' value
    if (ProfWidget(tmp, f, PFIELDS[f].help)) { ApplyMask(*c.p, tmp, 1u << f); if (c.m) *c.m |= 1u << f; }
    char t[48]; PfText(PFIELDS[f], c.m ? g_camInh : c.def, t, sizeof t);
    if (hsk::Reset(!CamOwn(c, f), t, c.m ? g_backTxt : nullptr)) CamReset(c, f);
}
// re-center lines (every entry has a mask; base: what it inherits)
// 1.12.76 (step 2): a group has default lines (Z-target / talk / aiming / damage: GroupRcDefault): changed (*) = differs
// from them, x = back to them (set in EditOption)
struct RcEd { RcProf* rc; u8* m; RcProf eff; bool grp = false; RcProf def = RC_EDEF; u8 defM = 0; };
bool RcOwn(const RcEd& r, int i) {
    bool b = (*r.m >> i) & 1;
    if (!r.grp) return b;
    return b != (((r.defM >> i) & 1) != 0) || (b && RcF(*r.rc)[i] != RcF(r.def)[i]);
}
void RcReset(RcEd& r, int i) {
    if (r.grp) { RcF(*r.rc)[i] = RcF(r.def)[i]; *r.m = static_cast<u8>((*r.m & ~(1u << i)) | (r.defM & (1u << i))); }
    else *r.m &= static_cast<u8>(~(1u << i));
}
// the group's lines differ from its defaults (an entry: it has any)
bool EntRcOwn(EntRef e, int a) {
    EntData d = EntAt(e, a);
    if (e.k != EK_GROUP) return *d.rcMask != 0;
    RcEd r{d.rc, d.rcMask, RC_EDEF, true};
    r.defM = GroupRcDefault(e.i, r.def);
    for (int i = 0; i < RE_N; i++) if (RcOwn(r, i)) return true;
    return false;
}
void RcCtl(RcEd& r, int i) {
    const RcField& ef = RC_EF[i];
    bool own = (*r.m >> i) & 1;
    float v = own ? RcF(*r.rc)[i] : RcF(r.eff)[i];
    bool ch = false;
    if (ef.kind == 1) ch = Tick("##v", &v);
    else if (ef.kind == 2) {
        int w = v != 0 ? 1 : 0;
        const char* items[2] = {"While it plays", "After it ends"};
        if (ImGui::Combo("##v", &w, items, 2)) { v = static_cast<float>(w); ch = true; }
    } else {
        float d = v * ef.scale;
        if (ImGui::SliderFloat("##v", &d, ef.lo * ef.scale, ef.hi * ef.scale, ef.fmt, ImGuiSliderFlags_AlwaysClamp)) { v = d / ef.scale; ch = true; }
    }
    if (ef.kind != 1) Pr(__LINE__);   // (a tick: the kit's, probed)
    hsk::Tip(ef.help);
    if (ch) { RcF(*r.rc)[i] = v; *r.m |= static_cast<u8>(1u << i); }
    float dv = RcF(r.grp ? r.def : g_rcInh)[i];
    char t[48];
    if (ef.kind == 1) snprintf(t, sizeof t, "%s", dv != 0 ? "on" : "off");
    else if (ef.kind == 2) snprintf(t, sizeof t, "%s", dv != 0 ? "After it ends" : "While it plays");
    else snprintf(t, sizeof t, ef.fmt, static_cast<double>(dv * ef.scale));
    if (hsk::Reset(!RcOwn(r, i), t, r.grp ? nullptr : g_backTxt)) RcReset(r, i);
}
bool OpOwn(const CamEd& c, const RcEd& r, int o) {
    if (o == OP_RC) { for (int i = 0; i < RE_N; i++) if (RcOwn(r, i)) return true; return false; }  // 1.12.76 (step 2)
    for (int k = 0; k < 9; k++) { int f = OP_FIELDS[o][k]; if (f >= 0) { if (CamOwn(c, f)) return true; } else if (k) break; }
    return false;
}
void OpReset(CamEd& c, RcEd& r, int o) {
    if (o == OP_RC) { for (int i = 0; i < RE_N; i++) RcReset(r, i); return; }  // 1.12.76 (step 2): a group to its defaults
    for (int k = 0; k < 9; k++) { int f = OP_FIELDS[o][k]; if (f >= 0) CamReset(c, f); else if (k) break; }
}
bool Listed(EntRef e, int a) { return Pinned(e, a) || EntHas(e, a); }
// the small dim age tag of a cutscene row
void AgeTag(u8 a) {
    if (!a) return;
    ImGui::SameLine();
    ImGui::TextDisabled("%s", a == 3 ? "(both)" : a == 1 ? "(child)" : "(adult)");
}
// ---- R5 (1.12.112, menu v3, docs/specs/menu-v3.md section 5): an entry's box and its options for the Link(s) shown:
// one value column (Same for both Links: an edit writes both) or two, Young | Adult. 1.12.37: options and their
// sub-options are tables of the same fixed widths (x | label | control per Link) in every entry, so labels and controls
// line up across options and entries; with one column two pairs per line when the window is wide enough
struct EntW { float x, l, v; int pairs, n; };
EntW EntWidths(int n) {
    static float l1;  // widest label / font size, measured once
    const ImGuiStyle& st = ImGui::GetStyle();
    float fs = hsk::Em();
    if (!l1) {
        float star = ImGui::CalcTextSize(" *").x, m = 0;
        auto see = [&](const char* s) { float w = ImGui::CalcTextSize(s).x + star; if (w > m) m = w; };
        for (int f = 0; f < PF_COUNT; f++) see(PfLabel(f));
        for (int i = 0; i < RE_N; i++) see(RC_EF[i].label);
        for (int o = 0; o < OP_N; o++) see(OP_LABEL[o]);
        l1 = (m + ImGui::GetTreeNodeToLabelSpacing() + st.ItemInnerSpacing.x) / fs;
    }
    EntW w;
    w.n = n;
    w.x = ImGui::CalcTextSize("x").x + st.FramePadding.x * 2;
    w.l = l1 * fs;
    w.v = fs * 12 + hsk::ResetSpace();  // control + its reset button
    float avail = hsk::Room(), pad = st.CellPadding.x * 2;
    float pair = w.x + w.l + w.v * static_cast<float>(n) + pad * static_cast<float>(2 + n);
    w.pairs = n == 1 && avail >= pair * 2 ? 2 : 1;
    if (avail < pair) {  // narrow: the value columns give way (not below 6 letters)
        float v = (avail - w.x - w.l - pad * static_cast<float>(2 + n)) / static_cast<float>(n);
        w.v = v > fs * 6 ? v : fs * 6;
    }
    return w;
}
bool BeginEntGrid(const char* id, const EntW& w) {
    if (!ImGui::BeginTable(id, w.pairs * (2 + w.n), ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoHostExtendX)) return false;
    for (int i = 0; i < w.pairs; i++) {
        ImGui::TableSetupColumn("x", ImGuiTableColumnFlags_WidthFixed, w.x);
        ImGui::TableSetupColumn("l", ImGuiTableColumnFlags_WidthFixed, w.l);
        for (int k = 0; k < w.n; k++) ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthFixed, w.v);
    }
    return true;
}
// the Link(s) an entry is edited for: cutscene ones belong to their age; else one column (Same for both Links, both
// Links' values equal: the playing Link's, copied to the other) or Young | Adult
// a cutscene entry's Link age(s) (Member::ages: 1 young, 2 adult; not known yet: the Link playing), else both
// 1.12.161 (phase 15c): an animation one Link only plays (clip_ages.inc, from the game's animation archives): that Link
u8 EntAgeMask(EntRef e) {
    if (e.k == EK_CLIP) { u8 c = ClipAgeMask(g_mem[e.i].name); if (c != 3) return c; }
    if (EntKind(e) != HF_CUT || e.k == EK_GROUP || e.k == EK_ACT) return 3;
    u8 a = g_mem[e.i].ages;
    return a ? a : static_cast<u8>(1 << g_age);
}
// both Links' own lines are the same
bool EntSameAges(EntRef e) {
    EntData y = EntAt(e, AGE_YOUNG), d = EntAt(e, AGE_ADULT);
    if (y.mask && *y.mask != *d.mask) return false;
    u32 m = y.mask ? *y.mask : (1u << PF_COUNT) - 1;
    for (int f = 0; f < PF_COUNT; f++) if ((m >> f & 1) && PfDiff(*y.p, *d.p, f)) return false;
    if (*y.rcMask != *d.rcMask) return false;
    for (int i = 0; i < RE_N; i++) if ((*y.rcMask >> i & 1) && RcF(*y.rc)[i] != RcF(*d.rc)[i]) return false;
    return true;
}
struct EdAges { int n; int a[2]; };
EdAges EntEdAges(EntRef e) {
    u8 m = EntAgeMask(e);
    (void)m;
    return {1, {g_ma, 0}};  // 1.12.160 (15b): the Link the header chose (its Apply to both: the tab passes the change on)
}
// an entry's lines per column: CamEd / RcEd and what each Link's inherits (its reset buttons' target)
struct EntCols { int n; int age[2]; CamEd c[2]; RcEd r[2]; Prof inh[2]; RcProf rinh[2]; };
EntCols EntColsOf(EntRef e, const EdAges& ea) {
    EntCols ec;
    ec.n = ea.n;
    for (int k = 0; k < ea.n; k++) {
        int a = ea.a[k];
        ec.age[k] = a;
        EntData d = EntAt(e, a);
        EntBase(e, a, ec.inh[k], ec.rinh[k]);
        ec.c[k] = CamEd{d.p, d.mask, ec.inh[k], DefaultProf(EntType(e))};
        if (d.mask) ApplyMask(ec.c[k].eff, *d.p, *d.mask); else ec.c[k].eff = GroupProf(MS(a), e.i);  // 1.12.113: with All actions
        ec.r[k] = RcEd{d.rc, d.rcMask, ec.rinh[k]};
        if (e.k == EK_GROUP) RcApply(ec.r[k].eff, g_allRc[MS(a)], AllRcFor(MS(a), e.i));
        RcApply(ec.r[k].eff, *d.rc, *d.rcMask);
        if (e.k == EK_GROUP) { ec.r[k].grp = true; ec.r[k].defM = GroupRcDefault(e.i, ec.r[k].def); }  // 1.12.76 (step 2): its default lines
    }
    return ec;
}
void ColInh(const EntCols& ec, int k) { g_camInh = ec.inh[k]; g_rcInh = ec.rinh[k]; }
// a sub-option's label cell (under its option's name)
void EntLabel(const char* lab, const char* help) {
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetTreeNodeToLabelSpacing());
    ImGui::TextUnformatted(lab);
    hsk::Tip(help);
}
// one sub-option row: x column | label (* changed) | a control per Link (use: the Camera mode of that Link uses it)
void CamRow(EntCols& ec, int f, const bool* use) {
    bool own = false;
    for (int k = 0; k < ec.n; k++) own |= CamOwn(ec.c[k], f);
    ImGui::PushID(f);
    ImGui::TableNextColumn();
    char lab[64]; snprintf(lab, sizeof lab, own ? "%s *" : "%s", PfLabel(f));
    EntLabel(lab, PFIELDS[f].help);
    for (int k = 0; k < ec.n; k++) {
        ImGui::TableNextColumn();
        ImGui::PushID(k);
        if (!use[k]) ImGui::BeginDisabled();
        ImGui::SetNextItemWidth(-hsk::ResetSpace());
        ColInh(ec, k); CamCtl(ec.c[k], f);
        if (!use[k]) ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::PopID();
}
void RcRow(EntCols& ec, int i, const bool* use) {
    bool own = false;  // 1.12.76 (step 2): a group: vs its defaults
    for (int k = 0; k < ec.n; k++) own |= RcOwn(ec.r[k], i);
    ImGui::PushID(100 + i);
    ImGui::TableNextColumn();
    char lab[64]; snprintf(lab, sizeof lab, own ? "%s *" : "%s", RC_EF[i].label);
    EntLabel(lab, RC_EF[i].help);
    for (int k = 0; k < ec.n; k++) {
        ImGui::TableNextColumn();
        ImGui::PushID(k);
        if (!use[k]) ImGui::BeginDisabled();
        ImGui::SetNextItemWidth(-hsk::ResetSpace());
        ColInh(ec, k); RcCtl(ec.r[k], i);
        if (!use[k]) ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::PopID();
}
// one option: its row (x, name, main control per Link) and, open, its sub-options the mode uses, in the same columns
// 1.12.154 (user): each option of an entry in its own box (a bit lighter than the entry's, the full width), so the
// options and their dropdowns stand apart; the options without one (Body, Game's camera, Steering) too
void OptBoxBegin() {
    float fs = hsk::Em();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(1, 1, 1, 0.05f));
    ImVec4 bd = ImGui::GetStyleColorVec4(ImGuiCol_Border); bd.w *= 0.6f;
    ImGui::PushStyleColor(ImGuiCol_Border, bd);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, fs * 0.25f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(fs * 0.25f, fs * 0.15f));
    ImGui::BeginChild("obox", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
}
void OptBoxEnd() {
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}
void EditOption(EntRef e, EntCols& ec, int o, bool justAdded, const EntW& w) {
    ImGui::PushID(o);
    OptBoxBegin();
    int mf = OP_FIELDS[o][0];
    bool mainOwn = false, any = false;
    for (int k = 0; k < ec.n; k++) {
        mainOwn |= o == OP_RC ? RcOwn(ec.r[k], 0) : mf >= 0 && CamOwn(ec.c[k], mf);
        any |= OpOwn(ec.c[k], ec.r[k], o);
    }
    bool leaf = o == OP_BODY || o == OP_OG || o == OP_STEER;
    char lab[48]; snprintf(lab, sizeof lab, mainOwn ? "%s *" : "%s", OP_LABEL[o]);
    bool rows = false, open = false;
    if (BeginEntGrid("opt", w)) {
        ImGui::TableNextColumn();
        if (ec.c[0].m || any) {
            if (ImGui::SmallButton("x")) for (int k = 0; k < ec.n; k++) { OpReset(ec.c[k], ec.r[k], o); OpClose(e, ec.age[k], o); }
            Pr(__LINE__);
            hsk::Tip(ec.c[0].m ? "Removes this option; its settings follow the action group again."
                           : "Sets all its settings back to the defaults.");
        }
        ImGui::TableNextColumn();
        if (justAdded) ImGui::SetNextItemOpen(true);
        open = ImGui::TreeNodeEx("op", ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth |  /* 1.12.78 (user) */ (leaf ? ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_Bullet : 0), "%s", lab);
        hsk::ProbedTree(__LINE__, "menu.inc");   // (a tree line: the check also tries A on it)
        if (leaf) open = false;
        hsk::Tip(OP_HELP[o]);
        for (int k = 0; k < ec.n; k++) {
            ImGui::TableNextColumn();
            if (mf < 0 && o != OP_RC) continue;
            ImGui::SetNextItemWidth(-hsk::ResetSpace());
            ImGui::PushID(k);
            ColInh(ec, k);
            if (o == OP_RC) RcCtl(ec.r[k], 0);
            else CamCtl(ec.c[k], mf);
            ImGui::PopID();
        }
        if (w.pairs == 2) Skip(true);  // sub-options start on the next line
        if (open) {
            bool use[2] = {true, true};
            if (o == OP_RC) {
                bool on = false;
                for (int k = 0; k < ec.n; k++) { use[k] = RcF((*ec.r[k].m & 1) ? *ec.r[k].rc : ec.r[k].eff)[0] != 0; on |= use[k]; }
                // glides: no Soft start / stop row (the start / end softness shapes the re-center now; its line stays in files)
                if (on) for (int i = 1; i < RE_N; i++) if (i != RE_SMOOTH) { RcRow(ec, i, use); rows = true; }
            } else {
                for (int k = 1; k < 9 && OP_FIELDS[o][k] >= 0; k++) {
                    int f = OP_FIELDS[o][k];
                    bool anyUse = false;
                    for (int c = 0; c < ec.n; c++) { use[c] = PfUsed(PFIELDS[f], ec.c[c].eff); anyUse |= use[c]; }
                    if (!anyUse) continue;
                    CamRow(ec, f, use); rows = true;
                }
            }
        }
        ImGui::EndTable();
    }
    if (open && !rows) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + w.x + ImGui::GetStyle().CellPadding.x * 2 + ImGui::GetTreeNodeToLabelSpacing());
        ImGui::TextDisabled(o == OP_RC ? "Tick Re-center to set it up." : "Nothing more with Camera in this action: Steady.");  // 1.12.75; R5 names
    }
    OptBoxEnd();
    ImGui::PopID();
}
// step 5: not for basic movement / aiming (they never end first person). R4 (menu v3, decision 8): not for an action
// group either: its tick is on the Camera tab (Original style); single actions / animations keep the option
// bool OpShown(EntRef e, int o) { int k = EntKind(e); return o != OP_OG || (e.k != EK_ALL && (e.k != EK_GROUP && k != HF_MOVE && k != HF_AIM)); }
// 1.12.131 (user): Game's camera for every action, animation and group (was: not groups / basic movement / aiming)
bool OpShown(EntRef, int) { return true; }
// Phase B: an action / animation's action group: "Group" (one sorting for both Links) + Back to default
void MoveRow(EntRef e) {
    int tl[TY_MAX], tn = TypeList(tl), cur = EntType(e), at = 0;
    const char* items[TY_MAX];
    for (int k = 0; k < tn; k++) { items[k] = TypeLabel(tl[k]); if (tl[k] == cur) at = k; }
    const char* h = "The action group whose settings it uses, for both Links.";
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Group");
    hsk::Tip(h);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(hsk::Em() * 12);
    if (ImGui::Combo("##mvto", &at, items, tn)) EntMove(e, tl[at]);
    Pr(__LINE__);
    hsk::Tip(h);
    if (EntMoved(e)) {
        ImGui::SameLine();
        if (ImGui::SmallButton("Back to default")) EntMove(e, -1);
        Pr(__LINE__);
        hsk::Tip("Back to its own action group.");
    }
}
// the options of an entry for the Link(s) in ec: a group has every option, an action / animation the ones it has + option
void EntOptions(EntRef e, EntCols& ec, bool extras = true) {
    EntW w = EntWidths(ec.n);
    g_backTxt = e.k == EK_ALL ? "Back to default" : "Back to the action group's value";
    if (ec.n == 2 && w.v < hsk::Em() * 10) {  // 1.12.113: too narrow for two columns: Young, then Adult below
        for (int k = 0; k < 2; k++) {
            EntCols one = ec;
            one.n = 1; one.age[0] = ec.age[k]; one.c[0] = ec.c[k]; one.r[0] = ec.r[k]; one.inh[0] = ec.inh[k]; one.rinh[0] = ec.rinh[k];
            ImGui::PushID(100 + k);
            ImGui::TextDisabled("%s%s", AGE_LABEL[ec.age[k]], ec.age[k] == g_age ? " (playing)" : "");
            EntOptions(e, one, k == 0);
            ImGui::PopID();
        }
        return;
    }
    bool mask = ec.c[0].m != nullptr;
    auto has = [&](int o) {
        if (!mask) return true;
        for (int k = 0; k < ec.n; k++) if (OpOwn(ec.c[k], ec.r[k], o) || OpOpenAt(e, ec.age[k], o) >= 0) return true;
        return false;
    };
    bool anyOp = false;
    for (int o = 0; o < OP_N; o++) anyOp |= OpShown(e, o) && has(o);
    if (ec.n == 2 && anyOp && BeginEntGrid("hd", w)) {  // the column heads
        ImGui::TableNextColumn(); ImGui::TableNextColumn();
        for (int k = 0; k < 2; k++) { ImGui::TableNextColumn(); ImGui::TextDisabled("%s%s", AGE_LABEL[ec.age[k]], ec.age[k] == g_age ? " (playing)" : ""); }
        ImGui::EndTable();
    }
    static EntRef addE = {255, -1}; static int addO = -1;  // the option just added: opens once
    int shown = 0, can = 0;
    for (int o = 0; o < OP_N; o++) {
        if (!OpShown(e, o)) continue;  // step 5
        can++;
        if (!has(o)) continue;
        bool just = EntEq(addE, e) && addO == o;
        if (just) addO = -1;
        EditOption(e, ec, o, just, w);
        shown++;
    }
    if (mask) {
        if (!shown) ImGui::TextDisabled(e.k == EK_ALL ? "No options: every group uses its own values." : e.k == EK_CLIP ? "No options: as its action / action group." : "No options: as its action group.");
        if (shown < can) {
            const char* items[OP_N + 1]; int idx[OP_N + 1], n = 0;
            items[n] = "+ option"; idx[n++] = -1;
            for (int o = 0; o < OP_N; o++) if (OpShown(e, o) && !has(o)) { items[n] = OP_LABEL[o]; idx[n++] = o; }
            int pick = 0;
            ImGui::SetNextItemWidth(hsk::Em() * 14);
            if (ImGui::Combo("##addop", &pick, items, n) && pick > 0) {
                for (int k = 0; k < ec.n && g_opOpenN < 64; k++) g_opOpen[g_opOpenN++] = OpOpen{e, static_cast<s8>(ec.age[k]), static_cast<s8>(idx[pick])};
                addE = e; addO = idx[pick];
            }
            Pr(__LINE__);
            hsk::Tip("Adds an option to its own settings. Only what you change (*) counts.");
        }
    } else if (e.i == HF_ZT && extras) {
        // 1.12.80 (menu v2): the Z-target pitch offset (was Movement) in the Z-target action group: one global value
        // for both Links (focusPitch, [recenter] ztarget_pitch_offset), reset with the Actions tab
        EntW w1 = EntWidths(1);
        if (BeginEntGrid("ztpo", w1)) {
            const float def = Tune{}.focusPitch;
            bool own = g_tune.focusPitch != def;
            const char* h = "Looks a bit higher (+) or lower (-) while locked on. Same for both Links.";
            ImGui::TableNextColumn();
            EntLabel(own ? "Look higher / lower *" : "Look higher / lower", h);
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-hsk::ResetSpace());
            ImGui::SliderFloat("##zpo", &g_tune.focusPitch, -30, 30, "%.0f deg", ImGuiSliderFlags_AlwaysClamp); Pr(__LINE__); hsk::Tip(h); ResetFloat(&g_tune.focusPitch, def, "%.0f deg");
            ImGui::EndTable();
        }
    }
}
// a raw copy of one Link's lines (Same for both Links: did this frame's controls change them?)
struct EntSnap { Prof p; RcProf rc; u32 m; u8 rm; };
EntSnap EntSnapOf(EntRef e, int a) {
    EntData d = EntAt(e, a);
    EntSnap v;
    __builtin_memcpy(&v.p, d.p, sizeof(Prof)); __builtin_memcpy(&v.rc, d.rc, sizeof(RcProf));
    v.m = d.mask ? *d.mask : 0; v.rm = *d.rcMask;
    return v;
}
bool EntSnapEq(const EntSnap& x, const EntSnap& y) {
    return !__builtin_memcmp(&x.p, &y.p, sizeof(Prof)) && !__builtin_memcmp(&x.rc, &y.rc, sizeof(RcProf)) && x.m == y.m && x.rm == y.rm;
}
// the entry's options for the Link the header chose (1.12.160: one column; the Actions tab passes a change on to the
// slots the header's ticks add). An entry of the other Link only (a cutscene's): greyed with the reason
void EntEditAll(EntRef e) {
    u8 m = EntAgeMask(e);
    bool other = !(m >> g_ma & 1);
    if (other) {
        const char* w = m == 1 ? "Child" : "Adult";
        ImGui::TextDisabled("%s Link only: choose %s at the top to change it.", w, w);
        ImGui::BeginDisabled();
    }
    EntCols ec = EntColsOf(e, EntEdAges(e));
    EntOptions(e, ec);
    if (other) ImGui::EndDisabled();
}

// ---- the list (R5): names, small dim game names ----
// an entry's plain name (null: none) and game name (null: none)
void EntNames(EntRef e, int a, const char** plain, const char** game) {
    *plain = nullptr; *game = nullptr;
    if (e.k == EK_ALL) { *plain = "All actions"; return; }
    if (e.k == EK_GROUP) { *plain = TypeLabel(e.i); return; }
    if (e.k == EK_ACT) { *plain = RuleLabel(e.i, a); *game = HF_NAMES[e.i].clip ? HF_NAMES[e.i].clip : HF_NAMES[e.i].n; return; }
    *game = g_mem[e.i].name;
}
// its line: the plain name (else the game name) and, small and dim after it, the game name / what it is (rule 7)
void EntTitle(EntRef e, int a, char* name, int nc, char* dim, int dc) {
    const char *pl, *gm;
    EntNames(e, a, &pl, &gm);
    char g[80] = "";
    if (gm) snprintf(g, sizeof g, "%s%s", gm, e.k == EK_ACT && !HF_NAMES[e.i].clip && !HF_NAMES[e.i].exact ? "*" : "");
    snprintf(name, static_cast<size_t>(nc), "%s", pl ? pl : g);
    u8 am = EntAgeMask(e);
    const char* age = am == 1 ? "child" : am == 2 ? "adult" : "";
    const char* kind = e.k == EK_CLIP ? "animation" : e.k == EK_ACT && !HF_NAMES[e.i].clip && !HF_NAMES[e.i].exact ? "every action starting so" : "";
    snprintf(dim, static_cast<size_t>(dc), "%s%s%s%s%s", pl ? g : "", pl && (kind[0] || age[0]) ? ", " : "", kind, kind[0] && age[0] ? ", " : "", age);
}
// small dim text right after the last item (game names, counts)
void SmallDim(const char* t) {
    if (!t || !t[0]) return;
    ImGui::SameLine();
    ImFont* f = ImGui::GetFont();
    float sz = hsk::Em() * 0.85f, h = ImGui::GetFrameHeight();
    ImVec2 ts = f->CalcTextSizeA(sz, FLT_MAX, 0, t), p = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddText(f, sz, ImVec2(p.x, p.y + (h - ts.y) * 0.5f), ImGui::GetColorU32(ImGuiCol_TextDisabled), t);
    ImGui::Dummy(ImVec2(ts.x, h));
}
// small dim text inside the last item (a tree line): after its label (right: at its right end)
// (1.12.163: endX > 0: right-aligned to end there, left of the line's tools)
void DimIn(const char* lab, const char* t, bool right = false, float endX = 0) {
    if (!t || !t[0]) return;
    ImFont* f = ImGui::GetFont();
    float sz = hsk::Em() * 0.85f;
    ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), ts = f->CalcTextSizeA(sz, FLT_MAX, 0, t);
    float x = right ? (endX > 0 ? endX : b.x - ImGui::GetStyle().FramePadding.x) - ts.x : a.x + ImGui::GetTreeNodeToLabelSpacing() + ImGui::CalcTextSize(lab).x + hsk::Em() * 0.6f;
    ImGui::GetWindowDrawList()->AddText(f, sz, ImVec2(x, (a.y + b.y - ts.y) * 0.5f), ImGui::GetColorU32(ImGuiCol_TextDisabled), t);
}
bool ListedIn(EntRef e) {  // listed for a Link it belongs to
    u8 m = EntAgeMask(e);
    for (int a = 0; a < 2; a++) if ((m >> a & 1) && Listed(e, a)) return true;
    return false;
}
bool EntHasIn(EntRef e) {
    u8 m = EntAgeMask(e);
    for (int a = 0; a < 2; a++) if ((m >> a & 1) && EntHas(e, a)) return true;
    return false;
}
// 1.12.153: its First and Third Person lines differ (for a Link it has)
bool EntViewDiff(EntRef e) {
    u8 m = EntAgeMask(e);
    int mv = g_mv; bool d = false;
    for (int a = 0; a < 2 && !d; a++) {
        if (!(m >> a & 1)) continue;
        g_mv = 0; EntData x = EntAt(e, a);
        g_mv = 1; EntData y = EntAt(e, a);
        d = !RecEq(*x.p, x.mask, *x.rc, *x.rcMask, *y.p, y.mask, *y.rc, *y.rcMask);
    }
    g_mv = mv;
    return d;
}
const char* const VIEW_DIFF = "1st / 3rd differ";
// removes its own settings (both Links, both camera modes): it uses its action group's again
void EntRemove(EntRef e) {
    int mv = g_mv;
    for (int v = 0; v < 2; v++) { g_mv = v; for (int a = 0; a < 2; a++) EntClear(e, a); }  // 1.12.160: all 4 slots
    g_mv = mv;
    for (int a = 0; a < 2; a++) { Unpin(e, a); OpClose(e, a, -1); }
    if (EntMoved(e)) EntMove(e, -1);
}
// ---- the filter (one list, menu-v3.md section 5) ----
enum { CH_ALL, CH_CHANGED, CH_RECENT, CH_PLAYING, CH_N };
const char* const CH_LABEL[CH_N] = {"All groups", "Changed", "Recent", "Playing"};
const char* const CH_HELP[CH_N] = {"Every action group (and clears the filter).", "Only what differs from the defaults.",
    "What played lately (the last 20, first person on), newest first.", "What plays now."};
int g_chip = CH_ALL;
char g_flt[48];
const EntRef NO_ENT = {255, -1};
EntRef g_focus = NO_ENT;  // Edit: the one entry the list shows
bool g_fltNew;            // the filter changed this frame: the groups it shows open once
int g_setAll = -1;        // 1.12.113: the arrow button: 1 opens, 0 closes every group this frame
bool g_entClose;          // 1.12.124 / 1.12.127 (user): the Actions tab shows for the first time: every entry box starts closed
bool g_actAllOpen;        // the arrow button's state (was a static in TabEntries)
bool FocusOn() { return g_focus.k != 255; }
// an action (body state) and a rule of exactly its name (Rolling, BackFlip, ...) in the same group are one row: the one
// with own settings stands for both (else the action); the rule's lines apply to the same action
int ExactRule(int st) {
    for (int r = 0; r < HF_RULES; r++) {
        const HfName& h = HF_NAMES[r];
        if (RuleListed(r) && h.exact && !h.clip && StrEq(h.n, g_mem[st].name)) return RuleType(r) == MemType(st) ? r : -1;
    }
    return -1;
}
int TwinState(int r) {
    const HfName& h = HF_NAMES[r];
    if (!h.exact || h.clip) return -1;
    int st = MemberFind(K_STATE, h.n);
    return st >= 0 && MemType(st) == RuleType(r) ? st : -1;
}
EntRef StateEnt(int st) {
    EntRef es{EK_STATE, static_cast<s16>(st)};
    int r = ExactRule(st);
    return r >= 0 && !ListedIn(es) && ListedIn(EntRef{EK_ACT, static_cast<s16>(r)}) ? EntRef{EK_ACT, static_cast<s16>(r)} : es;
}
// Edit / add: the filter shows only this entry, opened; it gets its own settings (listed for its Link(s))
void EntEdit(EntRef e) {
    if (e.k == EK_STATE) e = StateEnt(e.i);
    u8 m = EntAgeMask(e);
    if (e.k != EK_GROUP) for (int a = 0; a < 2; a++) if (m >> a & 1) Pin(e, a);  // 1.12.153: a group is always listed
    g_openNext = e;
    g_focus = e; g_chip = CH_ALL;
    char nm[96], dm[96]; EntTitle(e, g_age, nm, sizeof nm, dm, sizeof dm);
    StrCopy(g_flt, nm, sizeof g_flt);
}
// an added entry with nothing changed leaves the list when the filter changes (and its added options)
void DropUnused() {
    for (int i = g_pinN - 1; i >= 0; i--) {
        PinRef p = g_pin[i];
        if (EntEq(p.e, g_focus) || EntHas(p.e, p.a)) continue;
        OpClose(p.e, p.a, -1);
        g_pin[i] = g_pin[--g_pinN];
    }
}
bool EntMatch(EntRef e, const char* q) {
    for (int a = 0; a < 2; a++) {
        const char *pl, *gm;
        EntNames(e, a, &pl, &gm);
        if (ContainsCi(pl, q) || ContainsCi(gm, q)) return true;
    }
    return false;
}
// one entry of the list (an action / animation with own settings): a box, its line, open: Remove, Group, its options
void EditEntry(EntRef e, int nr) {
    char id[24]; snprintf(id, sizeof id, "e%d_%d", e.k, e.i);
    ImGui::PushID(id);
    bool now = EntNow(e, nr, g_age), own = EntHasIn(e);
    char nm[96], dm[96]; EntTitle(e, g_age, nm, sizeof nm, dm, sizeof dm);
    char lab[120]; snprintf(lab, sizeof lab, "%s%s%s", now ? "> " : "", nm, own ? " *" : "");
    // 1.12.37: every entry is a box across the full width, its name line inside. The open state lives in this window's
    // storage (the box is a child window with its own), the tree line only shows / toggles it
    ImGuiStorage* stg = ImGui::GetStateStorage();
    ImGuiID key = ImGui::GetID("isopen");
    bool isOpen = stg->GetBool(key);
    if (g_entClose && isOpen) { isOpen = false; stg->SetBool(key, false); }  // 1.12.124
    if (EntEq(g_openNext, e)) { isOpen = true; g_openNext = NO_ENT; stg->SetBool(key, true); }
    {
        // R5 (menu v3): closed and open the same fill; open only gets the stronger border
        float fs = hsk::Em();
        ImVec4 bg = ImGui::GetStyleColorVec4(ImGuiCol_Header); bg.w *= 0.22f;  // 1.12.113 (user): more contrast
        ImVec4 bd = ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive); bd.w *= isOpen ? 1.f : 0.5f;
        ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
        ImGui::PushStyleColor(ImGuiCol_Border, bd);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, fs * 0.3f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, isOpen ? 2.f : 1.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(fs * 0.4f, isOpen ? fs * 0.3f : fs * 0.1f));
        ImGui::BeginChild("box", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollWithMouse);  // 1.12.78 (user): the wheel scrolls the tab
        ImGui::PopStyleVar(2);  // the padding / border are taken at BeginChild
    }
    ImGui::SetNextItemOpen(isOpen, ImGuiCond_Always);
    bool otherLink = !(EntAgeMask(e) >> g_ma & 1);  // 1.12.161 (15c): not played by the Link the header chose: its line dim
    if (otherLink) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    // 1.12.163: AllowOverlap: its Remove sits on the line (as a group's tools)
    bool nowOpen = ImGui::TreeNodeEx("ent", ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_AllowOverlap, "%s", lab);  // 1.12.78 (user): the whole line opens
    hsk::ProbedTree(__LINE__, "menu.inc");   // (a tree line: the check also tries A on it)
    if (otherLink) ImGui::PopStyleColor();
    DimIn(lab, dm);
    const ImGuiStyle& esy = ImGui::GetStyle();
    float rmX = ImGui::GetItemRectMax().x - esy.FramePadding.x - hsk::ToolW("Remove");   // (where Remove starts)
    if (EntViewDiff(e)) DimIn(lab, VIEW_DIFF, true, rmX - esy.ItemSpacing.x);  // 1.12.153
    // 1.12.75 (user): a cutscene action / animation is one entry by name, whatever cutscene file plays it
    if (EntKind(e) == HF_CUT && e.k == EK_STATE)
        hsk::Tip(now ? "Plays now and uses this. Counts for every cutscene with this action." : "Open to change it. Counts for every cutscene with this action.");
    else if (EntKind(e) == HF_CUT && e.k == EK_CLIP)
        hsk::Tip(now ? "Plays now and uses this. Counts for every cutscene with this animation." : "Open to change it. Counts for every cutscene with this animation.");
    else hsk::Tip(now ? "Plays now and uses its own settings." : "Open to change it.");
    // 1.12.163 (user): Remove on the entry's line, right-aligned like a group's tools (was the first line inside), asking first
    // (HSML 2.1, 5c: the kit's tools on a line; where it would cover the name, a narrow page, under the line at its
    // right end)
    hsk::LineTools lt;
    hsk::BeginLineTools(lt, lab, hsk::ToolW("Remove"));
    if (hsk::LineTool(lt, "Remove###rmb", "Removes its own settings, both Links and both camera modes: it uses its action group's again.")) ImGui::OpenPopup("rm");
    if (ConfirmAsk("rm", "Remove its own settings (both Links, both camera modes)? It uses its action group's again.")) EntRemove(e);
    if (nowOpen != isOpen) stg->SetBool(key, nowOpen);
    if (isOpen && nowOpen) {
        MoveRow(e);  // Phase B
        EntEditAll(e);
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::Dummy(ImVec2(0, isOpen ? ImGui::GetStyle().ItemSpacing.y : 0));  // a gap after an open entry
    ImGui::PopID();
}
// a match without own settings: dim, with "add" (= Edit)
void DimRow(EntRef e) {
    char nm[96], dm[96]; EntTitle(e, g_age, nm, sizeof nm, dm, sizeof dm);
    char id[24]; snprintf(id, sizeof id, "d%d_%d", e.k, e.i);
    ImGui::PushID(id);
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", nm);
    SmallDim(dm);
    ImGui::SameLine();
    if (ImGui::SmallButton("add")) EntEdit(e);
    Pr(__LINE__);
    hsk::Tip("Gives it its own settings: the list shows only it, opened (\"All groups\" brings the list back).");
    ImGui::PopID();
}
// the add row's list: "add" for one without own settings (= Edit; closes the list)
void AddBtn(EntRef e, const char* id) {
    ImGui::SameLine();
    if (e.k == EK_STATE) e = StateEnt(e.i);
    if (ListedIn(e)) { ImGui::TextDisabled("(own settings)"); return; }
    ImGui::PushID(id);
    if (ImGui::SmallButton("add")) { EntEdit(e); ImGui::CloseCurrentPopup(); }
    hsk::Tip(EntKind(e) == HF_CUT ? "Gives it its own settings, for the Link it belongs to. Counts for every cutscene with it."
                              : "Gives it its own settings.");
    ImGui::PopID();
}
// 1.12.75 (user): Browse's Cutscenes group by cutscene file (ASB): file -> its states -> their clips (CUTSCENES, the
// entries of a file stand together). A state name in several files is one entry, listed under each; last the cutscene
// states / clips that played but are in no file
void BrowseCutFiles() {
    constexpr int NC = sizeof CUTSCENES / sizeof CUTSCENES[0], NF = 192;
    static s16 fAt[NF + 1], fSt[NF];  // a file's first entry, its state count
    static int nf = -1;
    if (nf < 0) {
        nf = 0;
        int i = 0;
        for (; i < NC; i++) {
            bool nu = !i || !StrEq(CUTSCENES[i].file, CUTSCENES[i - 1].file);
            if (nu && nf == NF) break;
            if (nu) { fAt[nf] = static_cast<s16>(i); fSt[nf++] = 0; }
            if (!CUTSCENES[i].clip) fSt[nf - 1]++;
        }
        fAt[nf] = static_cast<s16>(i);
    }
    // 1.12.76 (user): the group's own Add is on the Cutscenes line of Browse; the age tags are the cutscene data's (cutscenes.inc)
    for (int f = 0; f < nf; f++) {
        ImGui::PushID(f);
        bool open = ImGui::TreeNode("f", "%s (%d)", CUTSCENES[fAt[f]].file, fSt[f]);
        hsk::Tip("A cutscene file and Link's actions in it.");
        if (open) {
            for (int i = fAt[f]; i < fAt[f + 1]; i++) {
                if (CUTSCENES[i].clip) continue;
                const char* st = CUTSCENES[i].state;
                int si = MemberFind(K_STATE, st), cn = 0;
                for (int j = fAt[f]; j < fAt[f + 1]; j++) if (CUTSCENES[j].clip && StrEq(CUTSCENES[j].state, st)) cn++;
                ImGui::PushID(i);
                bool so = false;
                if (!cn) { ImGui::Bullet(); ImGui::TextUnformatted(st); }
                else so = ImGui::TreeNode("s", "%s (%d)", st, cn);
                AgeTag(CUTSCENES[i].ages);
                if (si >= 0) AddBtn(EntRef{EK_STATE, static_cast<s16>(si)}, "sa");
                if (so) {
                    for (int j = fAt[f]; j < fAt[f + 1]; j++) {
                        if (!CUTSCENES[j].clip || !StrEq(CUTSCENES[j].state, st)) continue;
                        ImGui::PushID(j);
                        ImGui::Bullet(); ImGui::TextUnformatted(CUTSCENES[j].clip);
                        AgeTag(CUTSCENES[j].ages);
                        int ci = MemberFind(K_CLIP, CUTSCENES[j].clip);
                        if (ci >= 0) AddBtn(EntRef{EK_CLIP, static_cast<s16>(ci)}, "ca");
                        ImGui::PopID();
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    static s16 oth[256];
    static int on, seenN = -1;
    int n = g_memN;
    if (n != seenN) {  // only when members joined
        seenN = n; on = 0;
        for (int m = 0; m < n && on < 256; m++) {
            if (g_mem[m].group != HF_CUT) continue;
            bool isSt = g_mem[m].kind == K_STATE, known = false;
            for (int i = 0; i < NC && !known; i++)
                known = isSt ? !CUTSCENES[i].clip && StrEq(CUTSCENES[i].state, g_mem[m].name) : CUTSCENES[i].clip && StrEq(CUTSCENES[i].clip, g_mem[m].name);
            if (!known) oth[on++] = static_cast<s16>(m);
        }
    }
    if (on && ImGui::TreeNode("other", "Played, in no file (%d)", on)) {
        for (int k = 0; k < on; k++) {
            const Member& m = g_mem[oth[k]];
            ImGui::PushID(k);
            ImGui::Bullet(); ImGui::Text("%s%s", m.name, m.kind == K_CLIP ? "  (animation)" : "");
            AgeTag(m.ages);
            AddBtn(EntRef{m.kind == K_STATE ? static_cast<u8>(EK_STATE) : static_cast<u8>(EK_CLIP), oth[k]}, "oa");
            ImGui::PopID();
        }
        ImGui::TreePop();
    }
}
// 1.12.76 (user): Reset Animations: every entry of the tab (all groups, cutscenes too), both ages
void ResetEntries() {
    for (int a = 0; a < SLOT_N; a++) {  // 1.12.153: both camera modes
        for (int g = 0; g < TY_MAX; g++) { g_grp[a][g] = DefaultProf(g); GroupRcReset(a, g); }  // 1.12.76: default re-center lines; Phase B: every type
        for (int r = 0; r < HF_RULES; r++) { g_act[a][r].mask = 0; g_act[a][r].rcMask = 0; }
        g_all[a] = Prof{}; g_allMask[a] = 0; g_allRc[a] = RC_EDEF; g_allRcMask[a] = 0;  // 1.12.113 All actions
    }
    int n = g_memN;
    for (int i = 0; i < n; i++) for (int a = 0; a < SLOT_N; a++) g_mem[i].mask[a] = g_mem[i].rcMask[a] = 0;
    g_pinN = 0;
    g_tune.focusPitch = Tune{}.focusPitch;  // 1.12.80 (menu v2): Z-target's Look higher / lower (was Movement)
}
// ---- Phase B: editing the action types (Animations tab, Browse) ----
// a name as typed, cleaned: printable, no # ; [ ] = (file syntax), single spaces, at most cap - 1 letters
void TypeNameClean(const char* in, char* out, int cap) {
    int n = 0; bool sp = false;
    for (const char* p = in; *p && n < cap - 1; p++) {
        char c = *p;
        if (c < 32 || c > 126 || c == '#' || c == ';' || c == '[' || c == ']' || c == '=') continue;
        if (c == ' ') { sp = n > 0; continue; }
        if (sp && n < cap - 2) out[n++] = ' ';
        sp = false;
        out[n++] = c;
    }
    out[n] = 0;
}
// a new type named nm; its file key from the name (lowercase letters / digits, _ between words), 2, 3, ... on a clash
int TypeAddName(const char* nm) {
    char c[25]; TypeNameClean(nm, c, sizeof c);
    if (!c[0]) return -1;
    char k[20]; int kl = 0; bool us = false;
    for (const char* p = c; *p && kl < 16; p++) {
        char ch = *p >= 'A' && *p <= 'Z' ? static_cast<char>(*p + 32) : *p;
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) { if (us && kl) k[kl++] = '_'; us = false; k[kl++] = ch; }
        else us = true;
    }
    k[kl] = 0;
    if (!kl) StrCopy(k, "type", sizeof k);
    for (int i = 1; i < 100; i++) {
        char key[24];
        if (i == 1) StrCopy(key, k, sizeof key); else snprintf(key, sizeof key, "%s%d", k, i);
        int l = static_cast<int>(strlen(key));
        if (TypeByKey(key, l) < 0) return TypeAddKey(key, l, c, static_cast<int>(strlen(c)));
    }
    return -1;
}
void TypeRename(int t, const char* nm) {
    char c[25]; TypeNameClean(nm, c, sizeof c);
    if (!c[0] && t >= HF_COUNT) return;  // an added type keeps a name
    if (!c[0] || (t < HF_COUNT && StrEq(c, GROUP_LABEL[t]))) { g_ty[t].name[0] = 0; return; }  // a built-in: its own name
    StrCopy(g_ty[t].name, c, sizeof g_ty[t].name);
}
// removes type t: its whole actions, actions and animations go to type to (-1: back to their own types); its own
// settings and end tick are dropped; custom settings of its actions / animations stay (they belong to them)
void TypeRemove(int t, int to) {
    if (!TypeLive(t) || t == HF_OTHER || t == HF_CUT || to == t || (to >= 0 && !TypeLive(to))) return;
    for (int r = 0; r < HF_RULES; r++)
        if (HF_NAMES[r].n[0] && RuleType(r) == t) g_ruleTy[r] = static_cast<s8>(to < 0 || to == HF_NAMES[r].group ? -1 : to);
    int n = g_memN;
    for (int i = 0; i < n; i++) {
        Member& m = g_mem[i];
        if (m.type == t) { m.type = -1; if (to >= 0 && MemType(i) != to) m.type = static_cast<s8>(to); }
        else if (m.type < 0 && m.rule < 0 && m.group == t && to >= 0) m.type = static_cast<s8>(to);  // placed by its group alone
    }
    if (t < HF_COUNT) g_ty[t].removed = true; else g_ty[t].key[0] = 0;
    g_ty[t].name[0] = 0;
    g_exit &= ~TypeExitBits(t);
    TypeDefaults(t);
    for (int a = 0; a < 2; a++) { Unpin(EntRef{EK_GROUP, static_cast<s16>(t)}, a); OpClose(EntRef{EK_GROUP, static_cast<s16>(t)}, a, -1); }
}
// every action back to its own action type, the added types gone, removed ones back (with default settings)
void SortingReset() {
    for (int t = 0; t < TY_MAX; t++) {
        if (t < HF_COUNT ? !g_ty[t].removed : !g_ty[t].key[0]) continue;
        TypeDefaults(t);
        for (int a = 0; a < 2; a++) { Unpin(EntRef{EK_GROUP, static_cast<s16>(t)}, a); OpClose(EntRef{EK_GROUP, static_cast<s16>(t)}, a, -1); }
    }
    TypesReset();
}
// 1.12.154 (user): Rename, Remove and back to default (an undo arrow) at the right end of a group's line, each asking in
// a popup (Rename: the new name; Remove: where its actions go; back to default: Yes / Cancel). Other / Cutscenes stay
bool GroupCanRemove(int t) { return t != HF_OTHER && t != HF_CUT; }
float GroupToolsW(int t) {  // the tools' width (Rename, Remove, back to default)
    float w = hsk::ToolW("Rename") + hsk::ToolGap() + hsk::ToolResetW();
    if (GroupCanRemove(t)) w += hsk::ToolW("Remove") + hsk::ToolGap();
    return w;
}
float GroupLineX(int t) { return ImGui::GetItemRectMax().x - ImGui::GetStyle().FramePadding.x - GroupToolsW(t); }  // where they start
// lab: the line's name. HSML 2.1 (5c): the kit's tools on a line (hsk::BeginLineTools: at its right end, on the line;
// where they would cover its name, a narrow page, under the line at the row's right end)
void GroupLineTools(int t, EntRef ge, bool own, const char* lab) {
    static int remAt = 0;
    static char nm[32];
    float fs = hsk::Em();
    ImGui::PushID("tools");
    hsk::LineTools lt;
    hsk::BeginLineTools(lt, lab, GroupToolsW(t));
    if (hsk::LineTool(lt, "Rename", "Gives this action group another name.")) { StrCopy(nm, TypeLabel(t), sizeof nm); ImGui::OpenPopup("ren"); }
    if (GroupCanRemove(t)) {
        if (hsk::LineTool(lt, "Remove", "Removes this action group; you choose where its actions go.")) {
            remAt = 0;
            if (t < HF_COUNT) {  // Other's place in the list
                int tl[TY_MAX], tn = TypeList(tl);
                for (int k = 0, i = 0; k < tn; k++) if (tl[k] != t) { if (tl[k] == HF_OTHER) remAt = i; i++; }
            }
            ImGui::OpenPopup("rem");
        }
    }
    if (hsk::LineToolReset(lt, !own, own ? "This group's options back to the defaults, both Links and both camera modes." : "This group uses the defaults."))
        ImGui::OpenPopup("grst");
    if (ConfirmAsk("grst", "This group's options back to the defaults (both Links, both camera modes)?")) {  // 1.12.163: all 4 slots
        int mv = g_mv;
        for (int v = 0; v < 2; v++) { g_mv = v; for (int k = 0; k < 2; k++) EntClear(ge, k); }
        g_mv = mv;
    }
    if (ImGui::BeginPopup("ren")) {
        ImGui::TextUnformatted("New name");
        ImGui::SetNextItemWidth(fs * 12);
        bool go = TextField("##tyname", nullptr, nm, sizeof nm, true);
        go |= ImGui::Button("OK");
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        if (go) { TypeRename(t, nm); ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("rem")) {
        // an added type: back to their own types first (the default); a built-in one: Other by default
        int tl[TY_MAX], tn = TypeList(tl), to[TY_MAX + 1], n = 0;
        const char* items[TY_MAX + 1];
        if (t >= HF_COUNT) { to[n] = -1; items[n++] = "Their own groups"; }
        for (int k = 0; k < tn; k++) if (tl[k] != t) { to[n] = tl[k]; items[n++] = TypeLabel(tl[k]); }
        if (remAt < 0 || remAt >= n) remAt = 0;
        ImGui::TextUnformatted("Remove this action group and its own settings?");
        ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Its actions go to");
        ImGui::SameLine(); ImGui::SetNextItemWidth(fs * 12); ImGui::Combo("##remto", &remAt, items, n);
        hsk::Tip("Where its actions and animations go.");
        if (ImGui::Button("Remove")) { TypeRemove(t, to[remAt]); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopID();
}
// the end of the type list: Add action type (name field), Reset sorting (asks: hsk::Confirm)
int g_askSort;   // Reset sorting's question shows
int g_askTab, g_askAll, g_askFor = -1;   // the footer's Reset <tab> (for tab g_askFor) / Reset all question shows (FpMenuPage)
void TypesFoot() {
    static char nn[32];
    static bool fail;
    ImGui::SetNextItemWidth(hsk::Em() * 12);
    bool go = TextField("##tyadd", "name", nn, sizeof nn, true);
    hsk::Tip("The new action group's name.");
    ImGui::SameLine();
    go |= ImGui::SmallButton("Add action group");
    Pr(__LINE__);
    hsk::Tip("Adds an action group; move actions into it with Group.");
    if (go) { fail = TypeAddName(nn) < 0; if (!fail) nn[0] = 0; }
    if (fail) { hsk::SameLineIfFits(ImGui::CalcTextSize("Not added: no name, or 24 added already.").x); hsk::Label("Not added: no name, or 24 added already.", hsk::HintCol()); }
    if (hsk::Confirm("Reset sorting", "Reset sorting?", &g_askSort, "Yes", "Every action back to its own action group; added ones go.")) SortingReset();
}
bool ItemHas(int i, int a) { return (ITEMS[i].ages >> a & 1) != 0; }
bool ItemListed(int i, int sl) { return ItemHas(i, SlotAge(sl)) && (ITEMS[i].aim || g_itemOn[sl][i]); }  // 1.12.160: sl = slot
// what he does with it now (the playing Link): aiming with an aiming item, holding any
bool ItemNow(int i, int a) { return a == g_age && (ITEMS[i].aim ? s.item == i : s.heldItem == i); }
// 1.12.78 (user): items grouped like the Animations tab's groups (a dim label above each)
struct ItemGrp { const char* label; int n; int it[6]; };
const ItemGrp ITEM_GRP[5] = {
    {"Aiming", 3, {IT_BOW, IT_HOOK, IT_BOOM}}, {"Swords", 2, {IT_SWORD, IT_LSWORD}},
    {"Tools", 4, {IT_STICK, IT_HAMMER, IT_FISH, IT_OCARINA}}, {"Explosives", 2, {IT_BOMB, IT_CHU}},
    {"Bottle", 6, {IT_BOTTLE, IT_BTL_DRINK, IT_BTL_CATCH, IT_BTL_OUT, IT_BTL_FILL, IT_BTL_SHOW}}};
int g_itemOpen = -1;  // the entry just added: opens once
// the actions starting with a name in group t (Bottle*: all bottle actions); moving one moves all
void BrowseRules(int t) {
    int nr = 0;
    for (int r = 0; r < HF_RULES; r++) if (RuleListed(r) && RuleType(r) == t) nr++;
    if (!nr) return;
    bool open = ImGui::TreeNode("rules", "Actions starting with ... (%d)", nr);
    hsk::Tip("Actions by the start of their game name; moving one moves them all.");
    if (!open) return;
    for (int r = 0; r < HF_RULES; r++) {
        if (!RuleListed(r) || RuleType(r) != t) continue;
        const HfName& h = HF_NAMES[r];
        const char* rl = RuleLabel(r, g_age);
        ImGui::PushID(r);
        ImGui::Bullet();
        ImGui::Text("%s%s", h.clip ? h.clip : h.n, h.clip || !h.exact ? "*" : "");
        if (rl) SmallDim(rl);
        AddBtn(EntRef{EK_ACT, static_cast<s16>(r)}, "ra");
        ImGui::PopID();
    }
    ImGui::TreePop();
}
// the add row's list of group g (was Browse): its actions starting with ..., its actions and their animations
// 1.12.161 (15c): a clip's name in the browse list; one Link only plays it: "young only" / "adult only" after it, and
// the name dim while the header chose the other Link
void ClipName(int i) {
    u8 m = ClipAgeMask(g_mem[i].name);
    if (m != 3 && !(m >> g_ma & 1)) ImGui::TextDisabled("%s", g_mem[i].name); else ImGui::TextUnformatted(g_mem[i].name);
    if (m != 3) SmallDim(m == 1 ? "child only" : "adult only");
}
void GroupBrowse(int g) {
    BrowseRules(g);
    if (g == HF_CUT) { BrowseCutFiles(); return; }
    int n = g_memN;
    static s16 clips[MEMBERS_MAX]; int nc = 0, ns = 0;
    for (int i = 0; i < n; i++) if (g_mem[i].kind == K_CLIP && MemType(i) == g) clips[nc++] = static_cast<s16>(i);
    static bool used[MEMBERS_MAX];
    for (int c = 0; c < nc; c++) used[c] = false;
    for (int i = 0; i < n; i++) {
        if (g_mem[i].kind != K_STATE || MemType(i) != g) continue;
        ns++;
        int cn = 0;
        for (int c = 0; c < nc; c++) if (StrEq(g_mem[clips[c]].parent, g_mem[i].name)) { cn++; used[c] = true; }
        ImGui::PushID(i);
        EntRef es{EK_STATE, static_cast<s16>(i)};
        if (!cn) { ImGui::Bullet(); ImGui::TextUnformatted(g_mem[i].name); AddBtn(es, "sa"); }
        else {
            bool so = ImGui::TreeNode("s", "%s (%d)", g_mem[i].name, cn);
            AddBtn(es, "sa");
            if (so) {
                for (int c = 0; c < nc; c++) {
                    if (!StrEq(g_mem[clips[c]].parent, g_mem[i].name)) continue;
                    ImGui::PushID(clips[c]);
                    ImGui::Bullet(); ClipName(clips[c]);
                    AddBtn(EntRef{EK_CLIP, clips[c]}, "ca");
                    ImGui::PopID();
                }
                ImGui::TreePop();
            }
        }
        ImGui::PopID();
    }
    int left = 0;
    for (int c = 0; c < nc; c++) if (!used[c]) left++;
    if (left && ImGui::TreeNode("other", "Other animations (%d)", left)) {
        for (int c = 0; c < nc; c++) {
            if (used[c]) continue;
            ImGui::PushID(clips[c]);
            ImGui::Bullet(); ClipName(clips[c]);
            AddBtn(EntRef{EK_CLIP, clips[c]}, "ca");
            ImGui::PopID();
        }
        ImGui::TreePop();
    }
    if (!ns && !nc) ImGui::TextDisabled("Nothing known yet: its actions show once played.");
}
// 1.12.154: Playing now says "Quick edit:"
// 1.12.153 (user): "Edit:" (dim) and Action | Animation | Group, the order of the Recent table's columns. Playing now:
// at the line's right end; Recent: in the table's last column (its head is the "Edit:")
const char* const EB_LAB[3] = {"Action", "Animation", "Group"};
float EditBtnsW(bool lab) {
    const ImGuiStyle& sy = ImGui::GetStyle();
    float w = sy.ItemSpacing.x * 2;
    for (const char* l : EB_LAB) w += ImGui::CalcTextSize(l).x + sy.FramePadding.x * 2;
    if (lab) w += ImGui::CalcTextSize("Quick edit:").x + sy.ItemSpacing.x;
    return w;
}
void EditBtns(int st, int cl, int ty, const char* id, bool inTable = false) {
    if (st >= 0 && g_mem[st].group < 0) st = -1;
    if (cl >= 0 && g_mem[cl].group < 0) cl = -1;
    if (!TypeLive(ty)) ty = -1;
    ImGui::PushID(id);
    if (!inTable) {
        // 1.12.154 (user): "Quick edit:" at the line's right end; when it does not fit there, on the next line (HSML
        // 2.1: hsk::SameLineRight, at that line's right end too)
        hsk::SameLineRight(EditBtnsW(true));
        hsk::Label("Quick edit:", hsk::HintCol());
        hsk::SameLineIfFits(hsk::ButtonW(EB_LAB[0]));
    }
    const char* h = "Shows only this in the list below, opened, with its own settings (made if it has none). \"All groups\" brings the list back.";
    ImGui::BeginDisabled(st < 0);
    if (ImGui::SmallButton(EB_LAB[0])) EntEdit(StateEnt(st));
    Pr(__LINE__);
    ImGui::EndDisabled();
    hsk::Tip(h);
    hsk::SameLineIfFits(hsk::ButtonW(EB_LAB[1]));   // (HSML 2.1: a button that doesn't fit goes to the next line)
    ImGui::BeginDisabled(cl < 0);
    if (ImGui::SmallButton(EB_LAB[1])) EntEdit(EntRef{EK_CLIP, static_cast<s16>(cl)});
    Pr(__LINE__);
    ImGui::EndDisabled();
    hsk::Tip(h);
    hsk::SameLineIfFits(hsk::ButtonW(EB_LAB[2]));
    ImGui::BeginDisabled(ty < 0);
    if (ImGui::SmallButton(EB_LAB[2])) EntEdit(EntRef{EK_GROUP, static_cast<s16>(ty)});
    Pr(__LINE__);
    ImGui::EndDisabled();
    hsk::Tip("Shows only its action group in the list below, opened, with the group's settings. \"All groups\" brings the list back.");
    ImGui::PopID();
}
// 1.12.116 (user): recording play / pause and clear; 1.12.154: in the Recent table's "Edit:" head, right-aligned (h: size)
void RecButtons(float h) {
    bool hit = ImGui::Button("##rec", ImVec2(h, h));
    Pr(__LINE__);
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
        float r = h * 0.26f;
        ImU32 col = ImGui::GetColorU32(ImGuiCol_Text);
        // play. 1.12.156 (user: not centred next to the clear button): the triangle's weight on the middle (its centroid
        // was 0.2 r left of it); between centroid and box centre
        if (g_recentPaused) dl->AddTriangleFilled(ImVec2(c.x - r * 0.75f, c.y - r), ImVec2(c.x - r * 0.75f, c.y + r), ImVec2(c.x + r * 1.05f, c.y), col);
        else {  // pause
            dl->AddRectFilled(ImVec2(c.x - r * 0.9f, c.y - r), ImVec2(c.x - r * 0.25f, c.y + r), col);
            dl->AddRectFilled(ImVec2(c.x + r * 0.25f, c.y - r), ImVec2(c.x + r * 0.9f, c.y + r), col);
        }
    }
    if (hit) g_recentPaused = !g_recentPaused;
    hsk::Tip(g_recentPaused ? "Recording paused: press to record what plays again." : "Recording what plays (first person on): press to pause; the list stays.");
    ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
    if (ImGui::Button("##rclr", ImVec2(h, h))) g_recentN = 0;
    hsk::ResetGlyph(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_Text));   // (the kit's reset arrow)
    Pr(__LINE__);
    hsk::Tip("Clears the Recent list.");
}
// Recent (always recorded while first person is on, the last 20): newest first, each pair once; q filters by name / group
// 1.12.153 (user): a table, heads Action | Animation | Group | Edit:. Narrow: no Group column (its button stays); a name
// longer than its column is cut there
void RecentList(const char* q) {
    int n = g_recentN, rk[RECENT_N], rt[RECENT_N], rn = 0;
    for (int k = n - 1; k >= 0 && k >= n - RECENT_N; k--) {
        Recent r = g_recent[k % RECENT_N];
        bool dup = false;  // the same pair listed already (newer)
        for (int j = n - 1; j > k; j--) { Recent o = g_recent[j % RECENT_N]; if (o.st == r.st && o.cl == r.cl) { dup = true; break; } }
        if (dup || r.st < 0) continue;  // 1.12.78 (user): cutscenes are listed too
        int t = r.rule >= 0 ? TypePick(r.rule, g_mem[r.st].name, r.cl >= 0 ? g_mem[r.cl].name : nullptr).t : MemType(r.st);
        const char* gl = TypeLabel(t);
        if (q && !(ContainsCi(g_mem[r.st].name, q) || (r.cl >= 0 && ContainsCi(g_mem[r.cl].name, q)) || ContainsCi(gl, q))) continue;
        if (rn < RECENT_N) { rk[rn] = k; rt[rn] = t; rn++; }
    }
    float bw = EditBtnsW(false);
    bool grp = hsk::Room() >= bw + hsk::Em() * 24;
    int nc = grp ? 4 : 3;
    if (!ImGui::BeginTable("recent", nc, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) return;
    ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Animation", ImGuiTableColumnFlags_WidthStretch, 1.2f);
    if (grp) ImGui::TableSetupColumn("Group", ImGuiTableColumnFlags_WidthStretch, 0.8f);
    ImGui::TableSetupColumn("Edit:", ImGuiTableColumnFlags_WidthFixed, bw);
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    const char* hh[4] = {"The action (body state) that played.", "The animation that played with it.", "The action group whose settings it uses.", "Shows that one in the list below, opened, with its settings."};
    for (int c = 0; c < nc; c++) {
        ImGui::TableSetColumnIndex(c);
        bool last = c == nc - 1;
        if (last) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TableHeader(ImGui::TableGetColumnName(c));
        Pr(__LINE__);
        if (last) ImGui::PopStyleColor();
        hsk::Tip(hh[last ? 3 : c]);
        if (last) {  // 1.12.154 (user): play / pause and clear at the head's right end
            const ImGuiStyle& sy = ImGui::GetStyle();
            float h = hsk::Em(), x1 = ImGui::GetItemRectMax().x;
            ImGui::SameLine();
            ImGui::SetCursorScreenPos(ImVec2(x1 - h * 2 - sy.ItemInnerSpacing.x, ImGui::GetItemRectMin().y));
            RecButtons(h);
        }
    }
    for (int i = 0; i < rn; i++) {
        Recent r = g_recent[rk[i] % RECENT_N];
        ImGui::PushID(rk[i]);
        ImGui::TableNextRow();
        ImGui::TableNextColumn(); ImGui::TextUnformatted(g_mem[r.st].name);
        ImGui::TableNextColumn(); if (r.cl >= 0) ImGui::TextUnformatted(g_mem[r.cl].name); else ImGui::TextDisabled("-");
        if (grp) { ImGui::TableNextColumn(); ImGui::TextUnformatted(TypeLabel(rt[i])); }
        ImGui::TableNextColumn(); EditBtns(r.st, r.cl, rt[i], "rb", true);
        ImGui::PopID();
    }
    ImGui::EndTable();
    if (!rn) ImGui::TextDisabled(n ? "No match." : g_recentPaused ? "Nothing yet: recording is paused (button at the right)." : "Nothing yet: play a bit with first person on.");
}
// a chip: a small button, drawn pressed while on
bool Chip(const char* label, bool on, const char* help) {
    if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    bool hit = ImGui::SmallButton(label);
    Pr(__LINE__);
    if (on) ImGui::PopStyleColor();
    hsk::Tip(help);
    return hit;
}
float ChipsW(const char* const* labels, int n) {
    const ImGuiStyle& sy = ImGui::GetStyle();
    float w = 0;
    for (int c = 0; c < n; c++) w += ImGui::CalcTextSize(labels[c]).x + sy.FramePadding.x * 2 + sy.ItemSpacing.x;
    return w;
}
// 1.12.113 (user: settings that belong together): an open group's body in a box, lighter than the window
void GroupBoxBegin(const char* id) {
    float fs = hsk::Em();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(1, 1, 1, 0.04f));
    ImVec4 bd = ImGui::GetStyleColorVec4(ImGuiCol_Border); bd.w *= 0.8f;
    ImGui::PushStyleColor(ImGuiCol_Border, bd);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, fs * 0.3f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(fs * 0.4f, fs * 0.3f));
    ImGui::BeginChild(id, ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
}
void GroupBoxEnd() {
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::Dummy(ImVec2(0, ImGui::GetStyle().ItemSpacing.y * 0.5f));
}
// "N changed", dim at the right end of the tree line just drawn
void ChangedNote(const char* lab, int n, bool vd = false, float stop = 0) {  // vd (1.12.153): its 1st / 3rd lines differ; stop: not past x
    if (!n && !vd) return;
    char t[48];
    if (n && vd) snprintf(t, sizeof t, "%d changed, %s", n, VIEW_DIFF);
    else if (n) snprintf(t, sizeof t, "%d changed", n);
    else snprintf(t, sizeof t, "%s", VIEW_DIFF);
    // 1.12.154 (user): after the name (the right end has the group's buttons); left out where they would meet
    if (stop > 0) {
        float x = ImGui::GetItemRectMin().x + ImGui::GetTreeNodeToLabelSpacing() + ImGui::CalcTextSize(lab).x + hsk::Em() * 0.6f;
        if (x + ImGui::GetFont()->CalcTextSizeA(hsk::Em() * 0.85f, FLT_MAX, 0, t).x > stop) return;
    }
    DimIn(lab, t, stop <= 0);
}
// one action group of the list: its options (when shown), its actions / animations with own settings, dim matches, add row
void GroupList(int nr, int nowSt, int nowCl, const char* q, int& shownG) {
    int tl[TY_MAX], tn = TypeList(tl), dimN = 0;
    {   // 1.12.113 (user): All actions, above the groups: defaults for every group
        EntRef ea{EK_ALL, 0};
        int lines = OwnLines(g_allMask[MS(g_age)]) + OwnLines(g_allRcMask[MS(g_age)]);
        bool show = !FocusOn() && g_chip != CH_PLAYING && (q ? ContainsCi("All actions", q) : g_chip != CH_CHANGED || EntHasIn(ea));
        if (show) {
            shownG++;
            ImGui::PushID("allact");
            if (g_setAll >= 0) ImGui::SetNextItemOpen(g_setAll == 1);
            else if (g_fltNew && q) ImGui::SetNextItemOpen(true);
            bool open = ImGui::TreeNodeEx("g", ImGuiTreeNodeFlags_SpanFullWidth, "%s", "All actions");
            hsk::ProbedTree(__LINE__, "menu.inc");   // (a tree line: the check also tries A on it)
            ChangedNote("All actions", lines);
            hsk::Tip("Defaults for every action group: an option set here counts for each group that keeps its own default of it. Groups, actions and animations can still set their own.");
            if (open) {
                GroupBoxBegin("gbox");
                ImGui::TextDisabled("Counts for every group that has not changed the line itself (*).");
                EntEditAll(ea);
                GroupBoxEnd();
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }
    static EntRef list[512];
    for (int oi = 0; oi < tn; oi++) {
        int g = tl[oi];
        if (FocusOn() && EntType(g_focus) != g) continue;
        if (g_chip == CH_PLAYING && g != g_nowType) continue;
        EntRef ge{EK_GROUP, static_cast<s16>(g)};
        bool gm = q && (ContainsCi(TypeLabel(g), q) || ContainsCi(g_ty[g].key, q));
        bool gOwn = EntHasIn(ge);
        int ln = 0, changed = gOwn ? 1 : 0;
        EntRef dim[40]; int dn = 0;
        auto consider = [&](EntRef e) {
            bool listed = ListedIn(e), has = listed && EntHasIn(e);
            if (has) changed++;
            bool want, nowMem = (nowSt >= 0 && EntEq(e, StateEnt(nowSt))) || (e.k == EK_CLIP && e.i == nowCl);
            if (FocusOn()) want = EntEq(e, g_focus);
            else if (g_chip == CH_PLAYING) want = (listed && EntNow(e, nr, g_age)) || nowMem;
            else {
                want = !q || gm || EntMatch(e, q);
                if (want && g_chip == CH_CHANGED) want = has;
            }
            if (!want) return;
            if (listed || FocusOn()) { if (ln < 512) list[ln++] = e; }
            else if (e.k == EK_STATE ? StateEnt(e.i).k == EK_ACT : e.k == EK_ACT && TwinState(e.i) >= 0) return;  // its twin's row stands for it
            else if ((q && EntMatch(e, q)) || g_chip == CH_PLAYING) { if (dn < 40 && dimN < 80) { dim[dn++] = e; dimN++; } }
        };
        for (int r = 0; r < HF_RULES; r++) if (RuleListed(r) && RuleType(r) == g) consider(EntRef{EK_ACT, static_cast<s16>(r)});
        int n = g_memN;
        for (int i = 0; i < n; i++) if (g_mem[i].kind == K_STATE && MemType(i) == g) consider(EntRef{EK_STATE, static_cast<s16>(i)});
        for (int i = 0; i < n; i++) if (g_mem[i].kind == K_CLIP && MemType(i) == g) consider(EntRef{EK_CLIP, static_cast<s16>(i)});
        bool opts;  // the group's own options show
        if (FocusOn()) opts = g_focus.k == EK_GROUP;  // 1.12.153: Edit > Group shows the group's own options
        else if (g_chip == CH_CHANGED) opts = gOwn && (!q || gm);
        else if (g_chip == CH_PLAYING) opts = true;
        else opts = !q || gm;
        if (!FocusOn() && g_chip != CH_PLAYING && !ln && !dn && !opts) continue;
        shownG++;
        ImGui::PushID(g);
        if (g_setAll >= 0) ImGui::SetNextItemOpen(g_setAll == 1);
        // 1.12.128 (user: the Changed chip opened every group each time): only a typed filter, Edit or Playing opens them
        else if (g_fltNew && (FocusOn() || q || g_chip == CH_PLAYING)) ImGui::SetNextItemOpen(true);
        char gl[64]; snprintf(gl, sizeof gl, "%s%s", g == g_nowType ? "> " : "", TypeLabel(g));
        bool open = ImGui::TreeNodeEx("g", ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_AllowOverlap, "%s", gl);
        hsk::ProbedTree(__LINE__, "menu.inc");   // (a tree line: the check also tries A on it)
        hsk::Tip(TypeHelp(g));
        ChangedNote(gl, changed, EntViewDiff(ge), GroupLineX(g));
        GroupLineTools(g, ge, gOwn, gl);  // 1.12.154 (user): Rename / Remove / back to default on the group's line
        if (open) {
            GroupBoxBegin("gbox");
            if (opts) {
                EntEditAll(ge);
            }
            if (ln) {
                ImGui::TextDisabled("Actions with own settings:");
                ImGui::Indent();
                for (int k = 0; k < ln; k++) EditEntry(list[k], nr);
                ImGui::Unindent();
            }
            if (dn) {
                ImGui::Indent();
                for (int k = 0; k < dn; k++) DimRow(dim[k]);
                ImGui::Unindent();
            }
            if (!FocusOn()) {
                ImGui::Indent();
                const char* pv = "+ add an action or animation ...";
                ImGui::SetNextItemWidth(ImGui::CalcTextSize(pv).x + ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 3);
                ImGui::SetNextWindowSizeConstraints(ImVec2(hsk::Em() * 26, 0), ImVec2(FLT_MAX, hsk::Em() * 30));
                if (ImGui::BeginCombo("##add", pv, ImGuiComboFlags_HeightLargest)) {
                    GroupBrowse(g);
                    ImGui::EndCombo();
                }
                Pr(__LINE__);
                hsk::Tip("Every action and animation of this group; \"add\" gives one its own settings.");
                ImGui::Unindent();
            }
            GroupBoxEnd();
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    if (dimN >= 80) ImGui::TextDisabled("First 80 matches without own settings shown: type more.");
    g_setAll = -1;
}
void TabEntries(int nr) {
    {   // 1.12.127 (user): all groups and entries closed only the first time the tab shows after the game's start; after
        // that what was opened stays open over tab changes and closing the menu, and the list keeps its scroll place
        // (1.12.124 closed them at every opening of the tab)
        static bool first = true;
        g_entClose = first;
        first = false;
        if (g_entClose && !FocusOn()) { g_setAll = 0; g_actAllOpen = false; }  // Edit (one entry shown) keeps its group open
    }
    g_nowType = nr >= 0 ? TypePick(nr, g_nowAs, g_nowClip).t : -1;  // Phase B: the action group playing now
    int nowSt = g_nowAs[0] ? MemberFind(K_STATE, g_nowAs) : -1, nowCl = g_nowClip[0] ? MemberFind(K_CLIP, g_nowClip) : -1;
    // ---- Playing now: what plays, Edit action / Edit animation ----
    hsk::Label("Playing now:");
    hsk::Tip("What he does now: the action, the animation, its action group.");
    ImGui::SameLine();
    if (!g_nowAs[0] && !g_nowClip[0]) ImGui::TextDisabled("-");
    else {
        const char* rl = nr >= 0 ? RuleLabel(nr, g_age) : nullptr;
        ImGui::TextUnformatted(rl ? rl : g_nowAs[0] ? g_nowAs : "-");
        if (rl && g_nowAs[0]) SmallDim(g_nowAs);
        if (g_nowClip[0]) { ImGui::SameLine(); ImGui::TextDisabled("/"); ImGui::SameLine(); ImGui::TextUnformatted(g_nowClip); }
        if (g_nowType >= 0) { char t[64]; snprintf(t, sizeof t, "(%s)", TypeLabel(g_nowType)); SmallDim(t); }
        // 1.12.153 (user): who steers is not shown here any more (the log keeps it)
    }
    EditBtns(nowSt, nowCl, g_nowType, "now");
    ImGui::Spacing();
    // ---- one filter box, the chips ----
    const ImGuiStyle& sy = ImGui::GetStyle();
    float fw = hsk::Room() - ChipsW(CH_LABEL, CH_N) - sy.ItemSpacing.x;
    if (g_chip != CH_RECENT) fw -= ImGui::GetFrameHeight() + hsk::WideGap();  // 1.12.154: the open / close arrow (HSML 2.1: at the right end, hsk::SameLineRight)
    bool chipLine = fw < hsk::Em() * 14;  // 1.12.113: narrow: the chips on their own line
    ImGui::SetNextItemWidth(chipLine ? -FLT_MIN : fw);
    if (TextField("##flt", "filter: name, group or game name", g_flt, sizeof g_flt)) g_focus = NO_ENT;
    hsk::Tip("Shows only what matches: an action group, an action or an animation, by its name or game name. Matches without own settings show dim, with \"add\".");
    for (int c = 0; c < CH_N; c++) {
        if (c) hsk::SameLineIfFits(hsk::ButtonW(CH_LABEL[c])); else if (!chipLine) ImGui::SameLine();   // (HSML 2.1: a chip that doesn't fit goes to the next line)
        if (Chip(CH_LABEL[c], g_chip == c, CH_HELP[c])) { if (FocusOn() || c == CH_ALL) g_flt[0] = 0; g_focus = NO_ENT; g_chip = c; }
    }
    // 1.12.153 (user): "Same for both Links" moved into each entry window; 1.12.160: the header's Link, Apply to both
    // 1.12.154 (user): Recent's play / pause and clear sit in its table's "Edit:" head (RecentList)
    if (g_chip != CH_RECENT) {   // 1.12.113 (user): one arrow opens / closes every group
        bool& allOpen = g_actAllOpen;
        hsk::SameLineRight(ImGui::GetFrameHeight());
        if (ImGui::ArrowButton("##all", allOpen ? ImGuiDir_Up : ImGuiDir_Down)) { allOpen = !allOpen; g_setAll = allOpen ? 1 : 0; }
        Pr(__LINE__);
        hsk::Tip(allOpen ? "Closes every group." : "Opens every group.");
    }
    // the filter changed: an added entry with nothing changed leaves the list; the groups it shows open once
    {
        static unsigned keyWas = 1;
        unsigned key = 2166136261u;
        for (const char* p = g_flt; *p; p++) key = (key ^ static_cast<u8>(*p)) * 16777619u;
        key ^= static_cast<unsigned>(g_chip) * 2654435761u ^ (static_cast<unsigned>(g_focus.k) << 16 | static_cast<u16>(g_focus.i)) * 40503u;
        g_fltNew = key != keyWas;
        if (g_fltNew) { keyWas = key; DropUnused(); }
    }
    ImGui::Separator();
    // 1.12.125 (user): everything above stays put, only the list below scrolls (its own child filling the tab's body)
    ImGui::BeginChild("list", ImVec2(0, 0), ImGuiChildFlags_NavFlattened);
    const char* q = !FocusOn() && g_flt[0] ? g_flt : nullptr;
    if (g_chip == CH_RECENT) RecentList(q);
    else if (g_chip == CH_PLAYING && g_nowType < 0) ImGui::TextDisabled("Nothing plays now (first person off?).");
    else {
        int shownG = 0;
        GroupList(nr, nowSt, nowCl, q, shownG);
        if (!shownG) ImGui::TextDisabled(g_chip == CH_CHANGED && !q ? "Nothing changed: all use the defaults." : "No match.");
        if (g_chip == CH_ALL && !q && !FocusOn()) { ImGui::Spacing(); TypesFoot(); }  // Phase B: Add action group, Reset sorting
    }
    ImGui::EndChild();
}

// ---- Items (R5, menu v3): the Actions tab's list: item groups always listed, inside the items with own settings and an
// add row; one filter box (All / Changed); "Holding now: [Edit]". The aiming items are always listed (arms while aiming);
// the others once added. 1.12.160 (15b, user: per camera mode too): the header's Link and camera mode choose the slot
// shown (one column); an edit goes to the slots its ticks add that have the item (Slingshot / Bow, Kokiri / Master
// Sword: never to the other Link's item). An item of the other Link only: greyed with the reason ----
char g_iflt[32];
int g_ichip;             // 0 All, 1 Changed
int g_ifocus = -1;       // Edit: the one item the list shows
const char* const ICH_LABEL[2] = {"All", "Changed"};
bool ItemChanged(int i, int sl) {
    const ItemPose& p = g_item[sl][i]; const ItemPose& d = ITEM_DEF;
    return p.armYaw != d.armYaw || p.armPitch != d.armPitch || p.rx != d.rx || p.ry != d.ry || p.rz != d.rz || p.tx != d.tx || p.ty != d.ty || p.tz != d.tz ||
           p.upYaw != d.upYaw || p.upPitch != d.upPitch || p.foreYaw != d.foreYaw || p.forePitch != d.forePitch;
}
bool ItemChangedIn(int i) { for (int sl = 0; sl < SLOT_N; sl++) if (ItemHas(i, SlotAge(sl)) && ItemChanged(i, sl)) return true; return false; }
// one slot, two items (Slingshot / Bow, Kokiri / Master Sword): never copied to the other Link
bool ItemTwo(int i) { const ItemDef& d = ITEMS[i]; return d.ages == 3 && d.label[0] && d.label[1] && !StrEq(d.label[0], d.label[1]); }
bool ShieldChanged(int sl) { return __builtin_memcmp(&g_shield[sl], &SHIELD_DEF, sizeof(ShieldSet)) != 0; }
bool ShieldChangedIn() { for (int sl = 0; sl < SLOT_N; sl++) if (ShieldChanged(sl)) return true; return false; }
// the slots an edit of item i goes to (the header's choice and ticks, only Links that have it)
unsigned ItemMask(int i) {
    unsigned m = 0, e = EditMask();
    for (int sl = 0; sl < SLOT_N; sl++)
        if ((e >> sl & 1) && ItemHas(i, SlotAge(sl)) && (!ItemTwo(i) || SlotAge(sl) == g_ma)) m |= 1u << sl;
    return m;
}
// the values of v that differ from slot c's (dst[c]) into every slot of mask (each float on its own: the other values of
// those slots stay)
template <class T> void PassFloats(const T& v, T* dst, int c, unsigned mask) {
    const float* nv = reinterpret_cast<const float*>(&v);
    const float* was = reinterpret_cast<const float*>(&dst[c]);
    for (int k = 0; k < static_cast<int>(sizeof(T) / sizeof(float)); k++) {
        if (nv[k] == was[k]) continue;
        float x = nv[k];
        for (int sl = 0; sl < SLOT_N; sl++) if (mask >> sl & 1) reinterpret_cast<float*>(&dst[sl])[k] = x;
    }
}
// label | value (two pairs per line when the window is wide enough)
bool BeginItemGrid(const char* id, int n) {
    int pairs = n == 1 && !hsk::Narrow() ? 2 : 1;   // (HSML 2.1: the kit's narrow rule; was 44 letters)
    if (!ImGui::BeginTable(id, pairs * (1 + n), ImGuiTableFlags_SizingFixedFit, ImVec2(hsk::Room(), 0))) return false;
    for (int i = 0; i < pairs; i++) {
        ImGui::TableSetupColumn("l", ImGuiTableColumnFlags_WidthFixed, hsk::Em() * 12);
        for (int k = 0; k < n; k++) ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthStretch);
    }
    return true;
}
// one row: label (* changed), a slider (p: the value)
void ItemRow(const char* label, const char* help, float* p, float def, float lo, float hi, const char* fmt, float scale = 1) {
    char lab[64]; snprintf(lab, sizeof lab, !IsDef(*p, def) ? "%s *" : "%s", label);
    ImGui::PushID(label);
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(lab); hsk::Tip(help);
    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-hsk::ResetSpace());
    float d = *p * scale;
    if (ImGui::SliderFloat("##v", &d, lo, hi, fmt, ImGuiSliderFlags_AlwaysClamp)) *p = d / scale;
    Pr(__LINE__);
    hsk::Tip(help);
    ResetFloat(p, def, fmt, scale);
    ImGui::PopID();
}
// an entry's box (the Actions tab's): open -> body(); its open state in this window's storage
template <class F> void ItemBox(const char* id, const char* lab, const char* dim, bool openNext, const char* help, F body) {
    ImGui::PushID(id);
    ImGuiStorage* stg = ImGui::GetStateStorage();
    ImGuiID key = ImGui::GetID("isopen");
    bool isOpen = stg->GetBool(key);
    if (openNext) { isOpen = true; stg->SetBool(key, true); }
    float fs = hsk::Em();
    ImVec4 bg = ImGui::GetStyleColorVec4(ImGuiCol_Header); bg.w *= 0.22f;  // R5: the same fill closed and open; 1.12.113: more
    ImVec4 bd = ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive); bd.w *= isOpen ? 1.f : 0.5f;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg);
    ImGui::PushStyleColor(ImGuiCol_Border, bd);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, fs * 0.3f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, isOpen ? 2.f : 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(fs * 0.4f, isOpen ? fs * 0.3f : fs * 0.1f));
    ImGui::BeginChild("box", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollWithMouse);  // 1.12.78 (user): the wheel scrolls the tab
    ImGui::PopStyleVar(2);
    ImGui::SetNextItemOpen(isOpen, ImGuiCond_Always);
    bool nowOpen = ImGui::TreeNodeEx("ent", ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanFullWidth, "%s", lab);  // 1.12.78 (user): the whole line opens
    hsk::ProbedTree(__LINE__, "menu.inc");   // (a tree line: the check also tries A on it)
    DimIn(lab, dim);
    hsk::Tip(help);
    if (nowOpen != isOpen) stg->SetBool(key, nowOpen);
    if (isOpen && nowOpen) body();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::Dummy(ImVec2(0, isOpen ? ImGui::GetStyle().ItemSpacing.y : 0));
    ImGui::PopID();
}
void EditItem(int i) {
    const ItemDef& d = ITEMS[i];
    int c = MSel();
    bool has = ItemHas(i, g_ma);
    bool now = ItemNow(i, g_age), own = ItemChangedIn(i);
    bool two = ItemTwo(i);
    char nm[80]; if (two) snprintf(nm, sizeof nm, "%s / %s", d.label[0], d.label[1]); else snprintf(nm, sizeof nm, "%s", ItemLabel(i, has ? g_ma : 1 - g_ma));
    char lab[96]; snprintf(lab, sizeof lab, "%s%s%s", now ? "> " : "", nm, own ? " *" : "");
    bool openNext = g_itemOpen == i;
    if (openNext) g_itemOpen = -1;
    char id[16]; snprintf(id, sizeof id, "it%d", i);
    ItemBox(id, lab, d.aim ? "aiming item" : "", openNext,
            d.aim ? (now ? "Aiming with it now. Its pose applies while aiming with it." : "Its pose applies while aiming with it.")
                  : (now ? "In his hand now. Its pose applies whenever he holds it (first person on)." : "Its pose applies whenever he holds it (first person on)."),
            [&] {
        if (hsk::Button("Reset this item", d.aim ? "This item's settings back to default, both Links and both camera modes." : "This item's settings back to default, both Links and both camera modes: the game's pose again."))
            for (int sl = 0; sl < SLOT_N; sl++) { g_item[sl][i] = ITEM_DEF; if (!d.aim) g_itemOn[sl][i] = false; }
        if (!has) {
            const char* w = d.ages == 1 ? "Child" : "Adult";
            ImGui::TextDisabled("%s Link only: choose %s at the top to change it.", w, w);
            ImGui::BeginDisabled();
        } else if (two) ImGui::TextDisabled("%s (%s Link)", d.label[g_ma], g_ma == AGE_YOUNG ? "child" : "adult");
        ItemPose v = g_item[c][i];
        auto row = [&](const char* l, float ItemPose::*m, float lo, float hi, const char* fmt, const char* h) {
            ItemRow(l, h, &(v.*m), ITEM_DEF.*m, lo, hi, fmt);
        };
        // 1.12.80 (menu v2): short help; item axes 1 / 2 / 3 (were X / Y / Z: the item's own, not the world's)
        const char* const H_ARMY = "Turns both arms and the item left (+) or right (-) while aiming. Shots still go to the crosshair.";
        const char* const H_ARMP = "Turns both arms and the item up (+) or down (-) while aiming.";
        const char* const H_ITR = "Turns the item in his hand. Try each: 1, 2, 3 are the item's own axes.";
        const char* const H_ITS = "Moves the item in his hand, in cm. Try each.";
        // 1.12.188 (user 2026-12-02): both arms only for the two-handed bow / slingshot; hookshot / boomerang: the holding arm
        if (d.aim && i == IT_BOW) {
            hsk::Section("Arms while aiming");
            hsk::Tip("Both arms and the item, only while aiming with it.");
            if (BeginItemGrid("arm", 1)) {
                row("Arm turn left/right", &ItemPose::armYaw, -45, 45, "%.0f deg", H_ARMY);
                row("Arm turn up/down", &ItemPose::armPitch, -45, 45, "%.0f deg", H_ARMP);
                ImGui::EndTable();
            }
        }
        if (d.aim) {
            // 1.12.187 (user: the boomerang behind his head could not be brought in front of his face): the holding arm alone
            hsk::Section("Holding arm while aiming");
            hsk::Tip("Only the arm that holds the item, turned where Link faces. Upper arm first, then the forearm.");
            if (BeginItemGrid("harm", 1)) {
                row("Upper arm left/right", &ItemPose::upYaw, -150, 150, "%.0f deg", "Turns the holding arm at the shoulder, left (+) or right (-).");
                row("Upper arm up/down", &ItemPose::upPitch, -150, 150, "%.0f deg", "Turns the holding arm at the shoulder, up (+) or down (-).");
                row("Forearm left/right", &ItemPose::foreYaw, -150, 150, "%.0f deg", "Turns the forearm (and hand, item) at the elbow, left (+) or right (-).");
                row("Forearm up/down", &ItemPose::forePitch, -150, 150, "%.0f deg", "Turns the forearm (and hand, item) at the elbow, up (+) or down (-).");
                ImGui::EndTable();
            }
        }
        hsk::Section("Item pose");
        hsk::Tip(d.aim ? "The item in his hand while aiming with it." : "The item in his hand whenever he holds it.");
        if (BeginItemGrid("itr", 1)) {
            // 1.12.78 (user): no Hand row: the hand is fixed per item (ITEMS)
            row("Item turn 1", &ItemPose::rx, -90, 90, "%.0f deg", H_ITR);
            row("Item shift 1", &ItemPose::tx, -20, 20, "%.1f cm", H_ITS);
            row("Item turn 2", &ItemPose::ry, -90, 90, "%.0f deg", H_ITR);
            row("Item shift 2", &ItemPose::ty, -20, 20, "%.1f cm", H_ITS);
            row("Item turn 3", &ItemPose::rz, -90, 90, "%.0f deg", H_ITR);
            row("Item shift 3", &ItemPose::tz, -20, 20, "%.1f cm", H_ITS);
            ImGui::EndTable();
        }
        if (!has) ImGui::EndDisabled();
        if (has && __builtin_memcmp(&v, &g_item[c][i], sizeof(ItemPose))) {
            ItemPose col[SLOT_N];
            for (int sl = 0; sl < SLOT_N; sl++) col[sl] = g_item[sl][i];
            PassFloats(v, col, c, ItemMask(i));
            for (int sl = 0; sl < SLOT_N; sl++) g_item[sl][i] = col[sl];
        }
        for (int sl = 0; sl < SLOT_N; sl++) if (!d.aim && ItemHas(i, SlotAge(sl)) && ItemChanged(i, sl)) g_itemOn[sl][i] = true;  // 1.12.114: saved once changed
    });
}
void EditShield() {
    bool cur = s.guard, own = ShieldChangedIn();
    int c = MSel();
    char lab[48]; snprintf(lab, sizeof lab, "%sShield%s", cur ? "> " : "", own ? " *" : "");
    ItemBox("shield", lab, "", false, cur ? "Shield up now." : "How the raised shield follows your view (first person).", [&] {
        if (hsk::Button("Reset shield", "The shield's settings back to default, both Links and both camera modes.")) for (int sl = 0; sl < SLOT_N; sl++) g_shield[sl] = SHIELD_DEF;
        ShieldSet v = g_shield[c];
        auto row = [&](const char* l, float ShieldSet::*m, float lo, float hi, const char* fmt, const char* h, float scale = 1) {
            ItemRow(l, h, &(v.*m), SHIELD_DEF.*m, lo, hi, fmt, scale);
        };
        if (BeginItemGrid("shr", 1)) {
            row("Follow left/right", &ShieldSet::shareX, 0, 200, "%.0f %%", "How much of your view's turn left or right (from where Link faces) the shield follows. 100% = all of it, 0% = it stays in front.", 100);
            row("Speed", &ShieldSet::speed, 0, 600, "%.0f deg/s", "How fast the shield follows your view. 0 = at once. (The game's own: 115 deg/s.)");
            row("Follow up", &ShieldSet::shareUp, 0, 200, "%.0f %%", "How much of looking up the shield follows.", 100);
            row("Follow down", &ShieldSet::shareDown, 0, 200, "%.0f %%", "How much of looking down the shield follows.", 100);
            row("Limit left", &ShieldSet::limL, 0, 50, "%.0f deg", "The shield turns at most this far to the left (the game's own poses end at 50 deg).");
            row("Limit right", &ShieldSet::limR, 0, 50, "%.0f deg", "The shield turns at most this far to the right.");
            row("Limit up", &ShieldSet::limUp, 0, 50, "%.0f deg", "The shield rises at most this far (lower it if his head clips into the shield looking up).");
            row("Limit down", &ShieldSet::limDown, 0, 50, "%.0f deg", "The shield lowers at most this far.");
            row("Shift up/down", &ShieldSet::up, -20, 20, "%.1f cm", "Moves his shield arm up (+) or down (-) while the shield is up, in cm.");
            row("Shift forward/back", &ShieldSet::fwd, -20, 20, "%.1f cm", "Moves his shield arm forward (+) or back (-), in cm: away from his head.");
            row("Shift left/right", &ShieldSet::side, -20, 20, "%.1f cm", "Moves his shield arm to the right (+) or left (-), in cm.");
            ImGui::EndTable();
        }
        if (__builtin_memcmp(&v, &g_shield[c], sizeof(ShieldSet))) PassFloats(v, g_shield, c, EditMask());
    });
}
// Edit / add: the list shows only this item, opened; it gets its own settings (both Links that have it)
void ItemEdit(int i) {
    g_itemOpen = i; g_ifocus = i; g_ichip = 0;
    StrCopy(g_iflt, ItemLabel(i, g_age), sizeof g_iflt);
}
void TabItems() {
    // ---- Holding now: [Edit] (the Link playing) ----
    int hn = s.heldItem;
    if (hn >= IT_N) hn = -1;
    hsk::Label("Holding now:");
    hsk::Tip("The item in his hand now.");
    ImGui::SameLine();
    if (hn >= 0) {
        ImGui::TextUnformatted(ItemLabel(hn, g_age));
        if (g_heldBy[0]) { char t[96]; snprintf(t, sizeof t, "recognised by %s", g_heldBy); SmallDim(t); }  // 1.12.77: the state / clip that told it
    } else ImGui::TextDisabled("-");
    {
        hsk::SameLineRight(hsk::ButtonW("Edit"));
        ImGui::BeginDisabled(hn < 0);
        if (ImGui::SmallButton("Edit")) ItemEdit(hn);
        Pr(__LINE__);
        ImGui::EndDisabled();
        hsk::Tip("Shows only this item in the list below, opened, with its own settings (made if it has none). \"All groups\" brings the list back.");
    }
    ImGui::Spacing();
    // ---- filter, chips, Same for both Links ----
    const ImGuiStyle& sy = ImGui::GetStyle();
    float fw = hsk::Room() - ChipsW(ICH_LABEL, 2) - sy.ItemSpacing.x;
    bool chipLine = fw < hsk::Em() * 14;  // 1.12.113: narrow: the chips on their own line
    ImGui::SetNextItemWidth(chipLine ? -FLT_MIN : fw);
    if (TextField("##iflt", "filter: item or group", g_iflt, sizeof g_iflt)) g_ifocus = -1;
    hsk::Tip("Shows only the items that match.");
    const char* const ICH_HELP[2] = {"Every item group (and clears the filter).", "Only what differs from the defaults."};
    for (int c = 0; c < 2; c++) {
        if (c) hsk::SameLineIfFits(hsk::ButtonW(ICH_LABEL[c])); else if (!chipLine) ImGui::SameLine();
        if (Chip(ICH_LABEL[c], g_ichip == c, ICH_HELP[c])) { if (g_ifocus >= 0 || c == 0) g_iflt[0] = 0; g_ifocus = -1; g_ichip = c; }
    }
    bool fltNew;
    {
        static unsigned keyWas = 1;
        unsigned key = 2166136261u;
        for (const char* p = g_iflt; *p; p++) key = (key ^ static_cast<u8>(*p)) * 16777619u;
        key ^= static_cast<unsigned>(g_ichip) * 2654435761u ^ static_cast<unsigned>(g_ifocus + 1) * 40503u;
        fltNew = key != keyWas;
        if (fltNew) keyWas = key;
    }
    ImGui::Separator();
    const char* q = g_ifocus < 0 && g_iflt[0] ? g_iflt : nullptr;
    int shownG = 0;
    for (const ItemGrp& g : ITEM_GRP) {
        bool gm = q && ContainsCi(g.label, q);
        // 1.12.114 (user: an added item left the list again): every item of the group is listed (the filter narrows it);
        // an item is saved as soon as one of its values differs from the default (g_itemOn, EditItem)
        int list[6], ln = 0, changed = 0;
        for (int k = 0; k < g.n; k++) {
            int i = g.it[k];
            bool ch = ItemChangedIn(i);
            if (ch) changed++;
            bool want = g_ifocus >= 0 ? i == g_ifocus : !q || gm || ContainsCi(ItemLabel(i, AGE_YOUNG), q) || ContainsCi(ItemLabel(i, AGE_ADULT), q) || ContainsCi(ITEMS[i].word, q);
            if (want && g_ifocus < 0 && g_ichip == 1) want = ch;
            if (want) list[ln++] = i;
        }
        if (!ln) continue;
        shownG++;
        ImGui::PushID(g.label);
        if (fltNew && (g_ifocus >= 0 || q || g_ichip)) ImGui::SetNextItemOpen(true);
        bool open = ImGui::TreeNodeEx("g", ImGuiTreeNodeFlags_SpanFullWidth, "%s", g.label);
        hsk::ProbedTree(__LINE__, "menu.inc");   // (a tree line: the check also tries A on it)
        ChangedNote(g.label, changed);
        if (open) {
            GroupBoxBegin("gbox");
            for (int k = 0; k < ln; k++) EditItem(list[k]);
            GroupBoxEnd();
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    // the shield (1.12.77: its own group)
    bool shCh = ShieldChangedIn();
    if (g_ifocus < 0 && (!q || ContainsCi("Shield", q)) && (g_ichip == 0 || shCh)) {
        shownG++;
        if (fltNew && (q || g_ichip)) ImGui::SetNextItemOpen(true);
        bool open = ImGui::TreeNodeEx("shg", ImGuiTreeNodeFlags_SpanFullWidth, "%s", "Shield");
        hsk::ProbedTree(__LINE__, "menu.inc");   // (a tree line: the check also tries A on it)
        ChangedNote("Shield", shCh ? 1 : 0);
        if (open) { GroupBoxBegin("gbox"); EditShield(); GroupBoxEnd(); ImGui::TreePop(); }
    }
    if (!shownG) ImGui::TextDisabled(g_ichip == 1 && !q ? "Nothing changed: all use the defaults." : "No match.");
}

// ---- Presets: files in presets\ next to Triforce.exe (1.10.76); 1.12.16: always every setting (user: no parts) ----
void TabPresets() {
    static char names[64][48];
    static int count = -1, sel = -1, delAsk, ovAsk;   // delAsk / ovAsk: Delete's / Overwrite's question shows (hsk::Confirm)
    static double listT;
    if (count < 0 || ImGui::GetTime() - listT > 2) { count = HostPresetList(names, 64); listT = ImGui::GetTime(); if (sel >= count) sel = -1; }
    static char nm[41];
    if (!count) hsk::Hint("No presets yet. Save one below.");
    else if (ImGui::BeginListBox("##pl", ImVec2(-FLT_MIN, ImGui::GetTextLineHeightWithSpacing() * (count < 6 ? count : 6) + ImGui::GetStyle().FramePadding.y * 2))) {
        for (int i = 0; i < count; i++) {
            if (ImGui::Selectable(names[i], sel == i)) { sel = i; delAsk = 0; int k = 0; for (; names[i][k] && k < 40; k++) nm[k] = names[i][k]; nm[k] = 0; }
            Pr(__LINE__);
        }
        ImGui::EndListBox();
        Pr(__LINE__);
    }
    if (sel < 0) delAsk = 0;
    bool noSel = sel < 0;  // 1.12.117: kept for the EndDisabled below (Delete sets sel = -1 in between: one EndDisabled too many)
    if (noSel) ImGui::BeginDisabled();
    if (!delAsk) {
        if (hsk::Button("Load", "Loads the chosen preset. Press Save (bottom) to keep it for the next start.")) HostPresetLoad(names[sel]);  // 1.12.80 (menu v2)
        hsk::SameLineIfFits(hsk::ButtonW("Delete"));
    }
    // HSML 2.1 (5c): Delete and Overwrite ask with the kit's hsk::Confirm (were: press twice within 4 s)
    if (hsk::Confirm("Delete", "Delete the chosen preset?", &delAsk, "Delete", "Deletes the chosen preset (asks first).")) { HostPresetDelete(names[sel]); sel = -1; count = -1; }
    if (noSel) ImGui::EndDisabled();
    hsk::Section("Save as");
    ImGui::SetNextItemWidth(-FLT_MIN);
    TextField("##pn", "name (letters, digits, space - _)", nm, sizeof nm);
    hsk::Tip(HOST_PC ? "The preset's name; it becomes presets\\<name>.txt in the mod's folder (mods\\Immersive Camera)." : "The preset's name; it becomes OoT-Mods/presets/<name>.txt on the SD card.");
    const int parts = SP_ALL;
    bool exists = false;
    for (int i = 0; i < count; i++) { int k = 0; while (nm[k] && names[i][k] == nm[k]) k++; if (!nm[k] && !names[i][k]) exists = true; }
    if (!exists) ovAsk = 0;
    if (!parts || !nm[0]) ImGui::BeginDisabled();
    // 1.12.162 (phase 15d): a preset is every setting, so all 4 slots (both Links, both camera modes; test preset-slots)
    if (exists) {
        if (hsk::Confirm("Overwrite", "A preset with this name exists. Replace it?", &ovAsk, "Overwrite", "A preset with this name exists: replaces it (asks first).")) { HostPresetSave(nm, parts); count = -1; }
    } else if (hsk::Button("Save preset", "Saves every setting as it is now: both Links and both camera modes.")) { HostPresetSave(nm, parts); count = -1; }
    if (!parts || !nm[0]) ImGui::EndDisabled();
    if (const char* m = HostPresetMsg()) if (*m) hsk::Para(m);
}

// ---- Debug: third person, the hidden game camera, what plays, the mouse aim loop, the trace log (1.12.16: saved;
// 1.12.78: the rest too) ----
// 1.12.78: g_demo (ImGui demo) is in main.cpp now, saved as menu_demo
void TabDebug(int nr) {
    const Tune& D = TuneDef();
    // 1.12.80 (menu v2): third person on / Distance moved to the View tab; Show head stays here as a test tick
    hsk::Section("Third person");
    if (BeginGrid("watch")) {
        bool watch = g_fpMode == FM_IMM;  // menu v2 step 6: View = Third person
        if (!watch) ImGui::BeginDisabled();
        const char* hS = "On: his whole head is drawn in third person (View: Immersive Camera, first person off). Off: hidden as in first person.";
        bool showHead = g_tune.watchHide == 0;
        RowLabel("Show head", hS);
        if (ImGui::Checkbox("##whead", &showHead)) g_tune.watchHide = showHead ? 0.f : 1.f;
        Pr(__LINE__);
        hsk::Tip(hS);
        if (ResetBtn(showHead, "on")) g_tune.watchHide = 0.f;
        // menu v2 step 6 (A1 test: backwards walk in third person)
        const char* hE = "On: the game places its camera and hears at his eyes. Off: at the camera behind him.";
        RowLabel("Game uses eyes", hE); Tick("##tpeye", &g_tune.tpActorEye); hsk::Tip(hE); ResetTick(&g_tune.tpActorEye, D.tpActorEye);
        // 1.12.102 (user): the game's camera in third person back here as a test (its values: Camera tab while chosen)
        const char* hC = "Ours: the mod's camera. The game's: its own camera, his walk and turns still the mod's (test).\nIts distance, height, side, tilt and field of view then show on the Camera tab.";
        static const char* const GC_LABEL[2] = {"Ours", "The game's"};
        int gcI = g_tune.tpGame != 0 ? 1 : 0;
        RowLabel("Third person camera", hC);
        const int gcDef = D.tpGame != 0 ? 1 : 0;
        if (hsk::Choice("##tpgc", &gcI, GC_LABEL, 2, hC, &gcDef)) g_tune.tpGame = static_cast<float>(gcI);
        if (!watch) ImGui::EndDisabled();
        ImGui::EndTable();
    }
    // R4 (menu v3, decision 7): the Body edits ticks (1.12.70) and the Turn hold sliders (1.10.93) left the menu; their
    // values stay in struct Tune and the settings file ([look] edit_* / turn_*), set with tools/tune.py
    // 1.12.51 (user): the hidden game camera (fog, culling and his steering follow it) behind the first-person view
    hsk::Section("Game camera (hidden)");
    if (BeginGrid("gcam")) {
        const char* hG = "How far the game's own camera sits from Link while first person shows. It is hidden, but the fog and what gets drawn follow it: close to his eye it sees what you see. 0 = the game's own distance.";
        RowLabel("Distance", hG); ImGui::SliderFloat("##gcd", &g_tune.camDist, 0, 6, g_tune.camDist > 0 ? "%.2f m" : "game's own", ImGuiSliderFlags_AlwaysClamp); Pr(__LINE__); hsk::Tip(hG);
        ResetFloat(&g_tune.camDist, D.camDist, D.camDist > 0 ? "%.2f m" : "game's own");
        const char* hP = "Lowest pitch the game camera is given (deg, + = above him looking down). -85 = it follows your view fully; 0 = it never goes below level (keeps it out of the ground when far away). High values (up to 89 = straight down) keep it looking down whatever you look at: the ground fog stays.";
        RowLabel("Lowest pitch", hP); ImGui::SliderFloat("##gcp", &g_tune.camPitchMin, -85, 89, "%.0f deg", ImGuiSliderFlags_AlwaysClamp); Pr(__LINE__); hsk::Tip(hP); ResetFloat(&g_tune.camPitchMin, D.camPitchMin, "%.0f deg");
        ImGui::EndTable();
    }
    hsk::Section("Now");
    if (BeginGrid("now")) {
        RowLabel("Body state", "The game's body state (as name) now."); ImGui::TextUnformatted(g_nowAs[0] ? g_nowAs : "-");
        RowLabel("Animation", "The animation clip playing now (slot 0)."); ImGui::TextUnformatted(g_nowClip[0] ? g_nowClip : "-");
        RowLabel("Group", "The action group of what plays now (Actions tab)."); ImGui::TextUnformatted(nr >= 0 ? GROUP_LABEL[HF_NAMES[nr].group] : "none (normal camera)");
        RowLabel("Rule", "The HF_NAMES rule that matched (body state prefix, or clip)."); ImGui::TextUnformatted(nr >= 0 ? (HF_NAMES[nr].clip ? HF_NAMES[nr].clip : HF_NAMES[nr].n) : "-");
        RowLabel("Chest angle", "His chest's angle now, 0..360 deg (rolls and flips)."); ImGui::Text("%.0f deg", s.chestAng);
        RowLabel("Roll / flip", "This roll / flip: where the chest started, how far it turned, where the head follow cut (999 = no cut)."); ImGui::Text("start %.0f  turn %.0f  cut %.0f", s.rfStart, s.rfTurn, s.cutDeg);
        ImGui::EndTable();
    }
    // 1.12.60 phase 14a: the core rework's mode classifier (read only: shows what the new core would do, changes nothing)
    // 1.12.61 phase 14b: the look core; 1.12.63 (14d): the only one (its test switch removed)
    hsk::Section("Core rework");
    if (BeginGrid("core")) {
        const CoreNow c = g_core;
        const CoreMode& d = CORE_MODE[c.mode < CM_N ? c.mode : 0];
        const float D = 180 / PI;
        RowLabel("Mode", "The core rework's mode for what plays now (docs/specs/core-rework.md section 3)."); ImGui::TextUnformatted(d.name);
        RowLabel("Yaw", "Who owns left / right in this mode, and where straight ahead is (the anchor)."); ImGui::Text("%s, anchor %s", d.yawOwner == CO_YOU ? "you" : "game", CORE_ANCHOR[d.yawAnchor]);
        RowLabel("Pitch", "Who owns up / down in this mode, and its anchor."); ImGui::Text("%s, anchor %s", d.pitOwner == CO_YOU ? "you" : "game", CORE_ANCHOR[d.pitAnchor]);
        RowLabel("View", "The view shown now: yaw / pitch, deg."); ImGui::Text("%.0f / %.0f deg", c.viewY * D, c.viewP * D);
        RowLabel("Anchor", "The anchor now: yaw / pitch, deg (world = 0)."); ImGui::Text("%.0f / %.0f deg", c.anchorY * D, c.anchorP * D);
        RowLabel("Offset", "View minus anchor: yaw / pitch, deg. In the new core only this part is yours and re-centers back to 0."); ImGui::Text("%.0f / %.0f deg", c.offY * D, c.offP * D);
        RowLabel("His facing", "His real (physics) facing, deg."); ImGui::Text("%.0f deg", c.face * D);
        RowLabel("Game camera", "The hidden game camera: its direction yaw / pitch (deg) and its state P+0x204 (3 follows Link, 4 player-turned; 0 held after ZL = a target, 2 / 6 = ZL alone)."); ImGui::Text("%.0f / %.0f deg, state %u", c.gameY * D, c.gameP * D, c.camState);
        RowLabel("Player camera", "The player camera's own direction (yaw - 180, pitch). Far from the drawn one = another camera draws (shop, dialog): the Game camera cue."); ImGui::Text("%.0f / %.0f deg%s", c.pcY * D, c.pcP * D, c.other ? "  (another camera draws)" : "");
        if (g_cl.ok) {
            const CoreLookState& l = g_cl;
            const CoreSet& st = l.set;
            RowLabel("Source", "What the view is built on now, and the limit of your offset."); ImGui::Text("%s, %s", CS_NAME[l.src < 5 ? l.src : 0], CL_NAME[st.limit < 3 ? st.limit : 0]);
            RowLabel("Settings", "Applied now (the mode's preset, the entry's own on top): On exit (keep head's view / return), Blend in, Blend out, re-centering from."); ImGui::Text("%s, in %.2f s, out %.2f s, re-center %s%s", st.keep ? "keep" : "look back", st.in, st.out, st.rcOn ? st.rcFrom : "off", l.entryTurn ? " (turning)" : "");
            RowLabel("Fade", "What is left of the last mode change, gliding out: yaw / pitch / roll, deg."); ImGui::Text("%.1f / %.1f / %.1f deg", l.f[0] * D, l.f[1] * D, l.f[2] * D);
            RowLabel("Jumps (T1)", "Views that moved more than 5 deg without your input since the start; the last one: size, views after a mode change, mode."); ImGui::Text("%u, last %.1f deg %u views after a change (%s)", l.jumps, l.jumpLast, l.jumpAge, CORE_MODE[l.jumpMode < CM_N ? l.jumpMode : 0].name);
            RowLabel("Aim start (T2)", "How far the view moved in the first 0.5 s of the last aim (pass: < 2 deg, hands off the mouse / stick)."); ImGui::Text("%.1f deg%s", l.t2Last, l.t2Valid ? "" : " (you looked)");
        }
        ImGui::EndTable();
    }
    // 1.12.57: the mouse while aiming, our aim yaw + a feedback loop on the game's right stick. 1.12.65: On / sensitivity
    // moved to Aiming items
    if (HOST_PC) hsk::Section("Mouse aim loop");
    if (HOST_PC && BeginGrid("amouse")) {
        const char* h;
        // 1.12.80 (menu v2): Loop gain removed here: it is Controls' Aim catch-up speed (aimLoopK, 6.0 = 100 %)
        h = "Stick per radian / s of his own turn rate: brakes the loop (less overshoot).";
        RowLabel("Damping", h); ImGui::SliderFloat("##amd", &g_tune.aimLoopD, 0.f, 0.2f, "%.3f", ImGuiSliderFlags_AlwaysClamp); Pr(__LINE__); hsk::Tip(h); ResetFloat(&g_tune.aimLoopD, D.aimLoopD, "%.3f");
        h = "Error (deg) below which the stick is released.";
        RowLabel("Dead zone", h); ImGui::SliderFloat("##amz", &g_tune.aimLoopDead, 0.f, 2.f, "%.2f deg", ImGuiSliderFlags_AlwaysClamp); Pr(__LINE__); hsk::Tip(h); ResetFloat(&g_tune.aimLoopDead, D.aimLoopDead, "%.2f deg");
        bool fl = g_tune.aimLoopSign > 0;
        h = "Flip the stick's direction if he turns away from the aim instead of toward it.";
        RowLabel("Flip direction", h); if (ImGui::Checkbox("##amf", &fl)) g_tune.aimLoopSign = fl ? 1.f : -1.f; Pr(__LINE__); hsk::Tip(h);
        if (ResetBtn(fl == (D.aimLoopSign > 0), "%s", D.aimLoopSign > 0 ? "on" : "off")) g_tune.aimLoopSign = D.aimLoopSign;
        h = "1.12.58: what the loop steers: ticked = the game's aim camera (where the arrow flies), unticked = his body's facing (1.12.57).";
        RowLabel("Steer the aim camera", h); Tick("##amc", &g_tune.aimLoopCam); hsk::Tip(h); ResetTick(&g_tune.aimLoopCam, D.aimLoopCam);
        RowLabel("Now", "Whether the loop runs, the error between the aim and his facing, his turn rate and the stick the game gets.");
        if (s.alOn) ImGui::Text("active  err %.2f deg  rate %.1f deg/s  stick %.3f", s.alErr * 180 / PI, s.alRate * 180 / PI, s.alStick);
        else ImGui::TextDisabled("not active");
        ImGui::EndTable();
    }
    // 1.10.95: a focused trace log: on for one test, off after; numbered markers in hsfp.log
    hsk::Section("Log");
    if (BeginGrid("log")) {
        static int recN = 0;
        const char* h = "Writes the detailed trace (log 4) to hsfp.log while ticked, between numbered markers 'rec N start' / 'rec N stop'. Tick it right before a test, untick it after. Saved like every setting: ticked at Save, it records from the next start.";  // 1.12.78
        RowLabel("Record trace log", h);
        bool on = g_tune.log == 4;
        if (ImGui::Checkbox("##rec", &on)) {
            if (on) { recN++; g_tune.log = 4; FP_LOG("[oot_first_person] === rec %d start ===", recN); }
            else { g_tune.log = 0; FP_LOG("[oot_first_person] === rec %d stop ===", recN); }
        }
        Pr(__LINE__);
        hsk::Tip(h);
        if (on) { ImGui::SameLine(); ImGui::Text("rec %d", recN); }
        ImGui::EndTable();
    }
}

}  // namespace

// R6 (1.12.118): the Menu size setting as ImGui's scale (150 % = 1.5). An overlay gives it to FpMenuStyle
// (src/menu_host.hpp) before a frame, whenever it changed (never inside a frame)
float FpMenuScale() { return static_cast<float>(g_menuSize) * 0.01f; }
static bool g_dirtyNow; static u64 g_dirtyAt;   // FpMenuDirty

void FpMenuPage();
int FpMenuDirty() {   // (SettingsUnsaved writes the whole settings text into a hash: looked at four times a second)
    u64 now = Ticks();
    if (!g_dirtyAt || now - g_dirtyAt > TickFreq() / 4) { g_dirtyNow = SettingsUnsaved(); g_dirtyAt = now ? now : 1; }
    return g_dirtyNow;
}
void FpMenuSave() { HostSaveSettings(); g_dirtyAt = 0; }

// a window of its own around the page: the Switch build and the offline preview. On PC the page is drawn into HSML's
// menu window
// 1.12.154: the offline preview's states (hookshot/menu_preview.cpp, env HSFP_PREVIEW): "groups" = every action group
// open, "recent" = the Recent chip with a few rows; called before each frame
void FpMenuPreviewState(const char* k) {
    static bool seeded;
    if (!seeded) { seeded = true; DefaultSettings(); }  // the groups and the catalogue's members (no settings file offline)
    if (!__builtin_strcmp(k, "groups")) g_setAll = 1;
    if (!__builtin_strcmp(k, "adv")) g_menuAdv = true;
    if (!__builtin_strcmp(k, "ask")) { g_menuAdv = true; if (!g_askAll) g_askAll = 2; g_capBind = B_WALK; }   // HSML 2.1: Reset all's question, the Walk binding recording
    if (!__builtin_strcmp(k, "clip")) {  // 1.12.161: an adult only animation opened (the preview plays young Link: greyed)
        static bool done;
        for (int i = 0; i < g_memN && !done; i++)
            if (g_mem[i].kind == K_CLIP && g_mem[i].group >= 0 && ClipAgeMask(g_mem[i].name) == 2) { EntEdit(EntRef{EK_CLIP, static_cast<s16>(i)}); done = true; }
    }  // 1.12.160: the Advanced rows (greyed ones with their reason)
    if (!__builtin_strcmp(k, "recent")) {
        g_chip = CH_RECENT;
        if (!g_recentN) {
            const char* st[3] = {"Rolling", "SideStepLand", "Wait"};
            const char* cl[3] = {nullptr, "Land_LockOn", nullptr};
            for (int i = 0; i < 3; i++) g_recent[i] = Recent{static_cast<s16>(MemberFind(K_STATE, st[i])), static_cast<s16>(cl[i] ? MemberFind(K_CLIP, cl[i]) : -1), -1, 1};
            g_recentN = 3;
        }
    }
}
void FpBuildMenu() {
    // HOST_PANEL: ImGui's display is the menu's own panel (Switch: the image copied onto the screen), the window fills it
    ImGuiWindowFlags wf = 0;
    static float winScale; static ImVec2 winPos, winSize;  // the free window last frame, and the scale it was drawn at
    float scale = FpMenuScale();
    if (HOST_PANEL) {
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        wf = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
    } else if (winScale > 0 && winScale != scale && winSize.x > 0) {
        // Menu size changed: the window grows / shrinks with its content and stays on the picture
        ImVec2 ds = ImGui::GetIO().DisplaySize;
        ImVec2 sz(fminf(winSize.x * scale / winScale, ds.x), fminf(winSize.y * scale / winScale, ds.y));
        ImGui::SetNextWindowSize(sz);
        ImGui::SetNextWindowPos(ImVec2(fmaxf(fminf(winPos.x, ds.x - sz.x), 0.f), fmaxf(fminf(winPos.y, ds.y - sz.y), 0.f)));
    } else {
        ImGui::SetNextWindowPos(ImVec2(60, 60), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(1100 * scale / 1.5f, 1000 * scale / 1.5f), ImGuiCond_FirstUseEver);  // 1100 x 1000 at 150 %
    }
    ImGui::Begin("Immersive Camera " FP_RELEASE, nullptr, wf);
    if (!HOST_PANEL) { winScale = scale; winPos = ImGui::GetWindowPos(); winSize = ImGui::GetWindowSize(); }
    FpMenuPage();
    ImGui::End();
}

void FpMenuPage() {
    hsk::helpTo = &g_help;   // (every hsk::Tip writes the help box's text here)
    g_help = nullptr;
    // (user 2026-11-26: no plain text lines on the page) the "this page | ZL / ZR: tabs" line is gone
    // 1.12.119 (user: show that changes are not saved yet): looked at four times a second (SettingsUnsaved writes the
    // whole settings text into a hash), for the log line. (HSML 2.1: the shared menu's head shows the unsaved mark and
    // has Save; this page's own "changes not saved yet" and Save button, for a window of its own, are gone)
    static bool unsavedNow; static double unsavedAt = -1;
    if (ImGui::GetTime() >= unsavedAt) {
        bool u = SettingsUnsaved();
        if (u != unsavedNow) FP_LOG("[oot_first_person] menu: %s", u ? "changes not saved yet" : "no unsaved changes");
        unsavedNow = u; unsavedAt = ImGui::GetTime() + 0.25;
    }
    // 1.12.5 (menu rework): tabs by use; ZL / ZR switch them on the controller (L / R are ImGui's own navigation)
    // 1.12.76 (user): one Animations tab (was Actions + Cutscenes); (step 2): Re-centering tab removed (Movement tab + the groups' Re-center lines)
    // 1.12.80 (menu v2): General first (comfort settings for every view)
    // R4 (menu v3, section 3): Start / Camera / Link (were General / View / Movement), Actions (was Animations), Items,
    // Controls, Presets. HSML 2.1 (5c): the kit's tab strip (it scrolls when the tabs don't fit; hsk::TabStep: ZL / ZR)
    enum { T_START, T_CAM, T_LINK, T_ACT, T_ITEMS, T_CTRL, T_PRESETS, T_DEBUG, T_N };
    static const char* const TAB[T_N] = {"Start", "Camera", "Link", "Actions", "Items", "Controls", "Presets", "Debug"};
    static int tab = T_START;
    int nTabs = g_menuDebug ? T_N : T_DEBUG;
    if (tab >= nTabs) tab = T_START;
    int want = -1;
    if (int step = hsk::TabStep()) want = (tab + step + nTabs) % nTabs;
    int nr = g_nowRule;
    // the footer's height last frame (it wraps in a narrow window, a question of a reset adds lines); the first frame:
    // one line of buttons and the help box
    static float footH;
    const ImGuiStyle& st = ImGui::GetStyle();
    float foot = footH > 0 ? footH : ImGui::GetFrameHeight() + hsk::HelpBoxH() + st.ItemSpacing.y * 4 + 2;
    float bodyEnd = -1;
    // (user 2026-11-26) the header ("Edit": camera mode x Link) above the tabs, on every tab; greyed on the tabs whose
    // rows it does not choose (Controls, Presets, Debug)
    {
        static int seenFrame = -10;
        // 1.12.160 (user): every opening (g_menuFresh: the view update saw the menu open; the frame gap: the offline
        // preview, or the page shown again) chooses the camera mode and the Link playing; while open the header keeps
        // what you pick
        if (g_menuFresh || ImGui::GetFrameCount() > seenFrame + 1) { g_mv = TpShare() >= 0.5f ? 1 : 0; g_ma = g_age; g_menuFresh = false; }
        seenFrame = ImGui::GetFrameCount();
        int shown = want >= 0 ? want : tab;
        bool used = shown == T_START || shown == T_CAM || shown == T_LINK || shown == T_ACT || shown == T_ITEMS;
        if (!used) ImGui::BeginDisabled();
        MenuHeader();
        if (!used) ImGui::EndDisabled();
        ImGui::Spacing();
    }
    if (hsk::BeginTabs("tabs")) {
        for (int i = 0; i < nTabs; i++) {
            if (!hsk::Tab(TAB[i], want == i)) continue;
            tab = i;
            ImGui::BeginChild("body", ImVec2(0, -foot), ImGuiChildFlags_NavFlattened);
            switch (i) {
                case T_START: TabStart(); break;
                case T_CAM: TabCamera(); break;
                case T_LINK: TabLink(); break;
                case T_ACT: {
                    // 1.12.153 (user): the Actions tab per camera mode. 1.12.160 (15b): the header's slot; each line changed
                    // there goes to the slots its Apply to both ticks add (lines that differ already and were not touched stay)
                    alignas(SlotSnap) static unsigned char snapMem[sizeof(SlotSnap)];   // 1.12.168: no guarded static (types.inc SlotSame)
                    SlotSnap& snap = *reinterpret_cast<SlotSnap*>(snapMem);
                    int c = MSel();
                    unsigned more = EditMask() & ~(1u << c);
                    if (more) SlotSnapTake(snap, c);
                    TabEntries(nr);
                    if (more) for (int sl = 0; sl < SLOT_N; sl++) if (more >> sl & 1) SlotSnapPass(snap, c, sl);
                    break;
                }
                case T_ITEMS: TabItems(); break;
                case T_CTRL: TabCtrl(); break;
                case T_PRESETS: TabPresets(); break;
                case T_DEBUG: TabDebug(nr); break;
            }
            ImGui::EndChild();
            bodyEnd = ImGui::GetItemRectMax().y;
            hsk::EndTab();
        }
        hsk::EndTabs();
    }

    // footer, the same on every tab: Reset <tab> and Reset all (they ask first: hsk::Confirm, the question under the
    // button; 1.12.154 asked in a popup), the Advanced and Debug tab ticks (1.12.113: a piece that no longer fits goes
    // to the next line), then the help box
    if (g_askFor != tab) { g_askTab = 0; g_askFor = tab; }   // (another tab: its question goes)
    ImGui::Separator();
    if (!g_askAll) {
        char lab[48], q[56];
        snprintf(lab, sizeof lab, "Reset %s", TAB[tab]); snprintf(q, sizeof q, "%s?", lab);
        bool none = tab == T_PRESETS;
        if (none) ImGui::BeginDisabled();
        if (hsk::Confirm(lab, q, &g_askTab, "Yes",
                         tab == T_ACT ? "Removes the own settings of every action group, action and animation, both Links, both camera modes. Save afterwards to keep it."  // 1.12.80 (menu v2)
                         : tab <= T_LINK || tab == T_CTRL ? "This tab's settings back to default, its Advanced rows too. Save afterwards to keep it."
                         : "This tab's settings back to default. Save afterwards to keep it.")) {
            switch (tab) {
                case T_START: ResetStart(); break;
                case T_CAM: ResetCamera(); break;
                case T_LINK: ResetLink(); break;
                case T_ACT: ResetEntries(); break;  // 1.12.76 (user): one Reset for the tab
                case T_ITEMS: DefaultPoses(); break;
                case T_CTRL: ResetCtrl(); break;
                case T_DEBUG: ResetDebug(); break;
            }
        }
        if (none) ImGui::EndDisabled();
    }
    if (!g_askTab) {
        if (!g_askAll) hsk::SameLineIfFits(hsk::ButtonW("Reset all"));
        if (hsk::Confirm("Reset all", "Every setting back to default?", &g_askAll, "Yes", "Everything back to default. Save afterwards to keep it.")) {
            ResetStart(); ResetCamera(); ResetLink(); ResetCtrl(); ResetRc(); DefaultSettings(); DefaultPoses(); g_pinN = 0;
        }
    }
    hsk::SameLineIfFits(hsk::TickW("Advanced"));
    hsk::Tick("Advanced", &g_menuAdv, "Shows the expert rows on Start, Camera, Link and Controls. Saved.");  // R4 (menu v3 rule 2)
    hsk::SameLineIfFits(hsk::TickW("Debug tab"));
    hsk::Tick("Debug tab", &g_menuDebug, "Shows the Debug tab (test tools). Saved.");
    ImGui::Separator();
    hsk::HelpBox(g_help);
    if (bodyEnd >= 0) footH = ImGui::GetCursorScreenPos().y - st.ItemSpacing.y - bodyEnd;
}
// 1.10.63: crosshair dot (Crosshair Always): first person fully in, not aiming (the game draws its own then)
// 1.10.67 (user: the dot stayed while reading in the church): also hidden while talking / reading / events, Z-target,
// chests / item get (s.focus), the game holding him (s.held) and the ocarina
// 1.12.16 (user: it vanished in every climb): s.held (climbs, doors, lifting, ...: the game owns his facing) no longer
// hides it, only cutscenes (s.cut)
bool FpCrosshair() { return g_view.cross == 1 && s.on && s.fpW >= 1 && s.tpW <= 0 && !s.ranged && !s.focus && !s.cut && !s.ocarina && s.stale <= STALE_LIMIT; }  // menu v2 step 6: tpW, no dot in third person
void FpDrawCrosshair() {
    if (!FpCrosshair()) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImVec2 c(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f);
    float r = g_view.crossSize * 0.5f * ImGui::GetIO().DisplaySize.y / 1080.f;  // size in px at 1080p
    if (r < 1) r = 1;
    const float* k = g_view.crossCol;
    dl->AddCircleFilled(c, r + 1.5f, IM_COL32(0, 0, 0, static_cast<int>(110 * k[3])));
    dl->AddCircleFilled(c, r, ImGui::ColorConvertFloat4ToU32(ImVec4(k[0], k[1], k[2], k[3])));
}
