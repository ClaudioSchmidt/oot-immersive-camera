// registry.inc (part of settings.inc, included there; rework R3, 1.12.110): one table for every plain value of the
// settings file's [recenter] / [view] / [move] / [look] sections. The file writer (SettingsText), the reader
// (ParseSettings), a load's "back to the defaults first" and the menu's Reset buttons all go through it; a new plain
// setting is one line here. Not here (their own code in settings.inc): words (mode, third_person_camera, crosshair),
// lists (exit, feature_*), crosshair_color, the menu_* lines, first_person, [buttons], and everything per Link / per
// action (PFIELDS, RC_EF, the pose keys).
// Before R3 these were RC_KEYS + LOOK_KEYS + GEN_KEYS and about 40 hand-written lines each in the writer and the reader.
// R4 (1.12.111, docs/specs/menu-v3.md section 4): a setting's menu row is here too (SetMenu: label, help, tab, section,
// position, level, the control's range and text, its third person twin); hooks_hs.inc draws the tabs Start / Camera /
// Link / Controls from it (SetRows) and resets a tab by it (SetTabDefaults). Entries without a label have no row.

// write blocks: SettingsText writes a block's entries in table order, with its comments and the special lines between
enum { SB_RC,        // [recenter]: the walking re-center, Z-target look offset
       SB_V1,        // [view]: aiming to first person, the third person camera (adult Link's = both when read)
       SB_V2,        // [view]: young Link's third person camera
       SB_V3,        // [view]: the game's camera in third person
       SB_V4,        // [view]: the first <-> third person glide
       SB_V5,        // [view]: crosshair size
       SB_V6,        // [view]: the camera distance control (1.12.128)
       SB_M1,        // [move]: walking backwards, body while walking
       SB_M2,        // [move]: snap to target
       SB_L1,        // [look]: field of view, look speed, camera shake (first person)
       SB_L2,        // [look]: the General tab's other values (were GEN_KEYS)
       SB_L3,        // [look]: the Debug tab's values (were LOOK_KEYS)
       SB_L4,        // [look]: show_head
       SB_OLD,       // [view] / [move] / [look] keys of older files: read, never written
       SB_OLD_RC };  // [recenter] keys of older files: read, never written
enum { SF_ONOFF = 1,     // read: 1 from 0.5 on, else 0
       SF_DIV = 2,       // file = value / mul (else value * mul + add)
       SF_KEEP = 4,      // a load does not put it back to its default first (so before R3 too: a file without the line
                         // keeps the running value)
       SF_TEXT01 = 8,    // written "1" / "0" (value != 0)
       SF_NOT = 16,      // with SF_ONOFF / SF_TEXT01: the file holds the opposite (show_head = his head not hidden)
       SF_NOCLAMP = 32 };// read as written (no lo / hi)
// ---- the menu row of a setting (R4). Tabs, their sections (the order they show in), levels ----
enum { MT_NONE, MT_START, MT_CAMERA, MT_LINK, MT_CTRL };
enum { MS_NONE,
       MS_VIEW, MS_MAIN, MS_DOT,                        // Start: view choice, the most used rows, centre dot
       MS_LOOK, MS_SWITCH, MS_TP, MS_GCAM, MS_RC, MS_RCH, // Camera: looking around, switching views, third person camera
                                                        // (ours / the game's, Debug choice), re-center while walking (MS_RCH: on the horse)
       MS_FOLLOW, MS_HEAD, MS_BACK, MS_BODY,            // Link: following your look, head, walking backwards, body
       MS_BTN, MS_STICK, MS_MOUSE, MS_ZOOM,             // Controls: buttons, sticks, mouse, camera distance
       MS_TPH };                                        // Camera: the third person camera on the horse (below MS_TP)
enum { LV_BASIC, LV_ADV };                              // LV_ADV: shown only with the footer switch "Advanced"
enum { MF_BACKZONE = 1,   // its help draws the stick circle (HelpBackZone); greyed while Backwards speed is 100 %
       MF_CELL = 2,       // no row of its own: a hand-written row draws its control (SetCtl)
       MF_FP = 4,         // first person's only: under the heads First person | Third person it stays in the first column
       MF_PC = 8 };       // only where the host has a mouse and keyboard (HOST_PC)
struct SetMenu {
    const char* label;   // null: no menu row (a twin's value, a Debug value, an older key)
    const char* help;
    u8 tab, sec, pos, lvl;   // MT_*, MS_*, position in its section (hand-written rows take the free numbers), LV_*
    float lo, hi;        // the control's range, in the menu's unit
    const char* fmt;     // a slider's text; null = a tick (or a choice: opts)
    float mul, add;      // menu = value * mul + add
    const char* opts;    // a choice: its values "a\0b\0c\0" (the value is the index)
    float* tp;           // its third person value: the row shows two controls, First person | Third person (was VSPLIT's
                         // "Settings for" radio). Young Link's value of a per-Link row is Setting.p2 (was TPAGE's "For")
    const char* zero;    // the slider's text at "none" (value 0: below zeroBelow, or 0 itself)
    u8 fl;               // MF_*
};
constexpr SetMenu Sl(const char* label, const char* help, int tab, int sec, int pos, int lvl, float lo, float hi,
                     const char* fmt, float mul = 1, float add = 0) {
    return {label, help, static_cast<u8>(tab), static_cast<u8>(sec), static_cast<u8>(pos), static_cast<u8>(lvl), lo, hi, fmt, mul, add,
            nullptr, nullptr, nullptr, 0};
}
constexpr SetMenu Pct(const char* label, const char* help, int tab, int sec, int pos, int lvl, float lo = 0, float hi = 100) {
    return Sl(label, help, tab, sec, pos, lvl, lo, hi, "%.0f %%", 100);
}
constexpr SetMenu Tk(const char* label, const char* help, int tab, int sec, int pos, int lvl) {
    return Sl(label, help, tab, sec, pos, lvl, 0, 1, nullptr);
}
constexpr SetMenu Ch(const char* label, const char* help, int tab, int sec, int pos, int lvl, const char* opts, int n) {
    SetMenu m = Sl(label, help, tab, sec, pos, lvl, 0, static_cast<float>(n - 1), nullptr);
    m.opts = opts;
    return m;
}
constexpr SetMenu Tp(SetMenu m, float* tp) { m.tp = tp; return m; }             // + its third person value
constexpr SetMenu Zero(SetMenu m, const char* zero) { m.zero = zero; return m; }  // + the text at "none"
constexpr SetMenu Fl(SetMenu m, int fl) { m.fl = static_cast<u8>(fl); return m; }

struct Setting {
    const char* key;   // the line's name in the file
    float* p;          // the value: a field of g_tune or g_view
    u8 blk;            // SB_*
    float mul, add;    // file = value * mul + add (SF_DIV: value / mul)
    float lo, hi;      // the file value is read clamped to this
    u8 fl;             // SF_*
    float* p2;         // set to the same on read (adult Link's third person line sets young Link's too; his own line follows)
    float zeroBelow;   // read: a file value below this = 0 ("the game's own")
    SetMenu m;         // its menu row (R4)
};
#define TN(f) &g_tune.f
constexpr float NOLIM = 1e30f;
const Setting SET[] = {
    // ---- [recenter] (no limits: read as written, as before; never reset by a load) ----
    {"walk_wait", TN(alignDelay), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(hAlignDelay), 0,
     Tp(Sl("Wait after I looked around", "Seconds after you last looked around before the view turns back again.", MT_CAMERA, MS_RC, 2, LV_BASIC, 0, 5, "%.1f s"), TN(t3AlignDelay))},
    {"walk_start_wait", TN(moveDelay), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Sl("Wait after he starts walking", "Seconds after he starts walking before the view turns.", MT_CAMERA, MS_RC, 4, LV_ADV, 0, 5, "%.1f s")},
    {"walk_fade", TN(alignFade), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(hAlignFade), 0,
     Tp(Sl("Speed-up time", "Seconds to reach the full turn speed after a wait.", MT_CAMERA, MS_RC, 5, LV_ADV, 0, 3, "%.1f s"), TN(t3AlignFade))},
    {"walk_speed", TN(followMax), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(hFollowMax), 0,
     Tp(Sl("Turn speed", "How fast the view turns toward where he walks. 0 = off.", MT_CAMERA, MS_RC, 1, LV_BASIC, 0, 5, "%.1f"), TN(t3FollowMax))},
    {"walk_smooth", TN(followEase), SB_RC, -1, 1, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(hFollowEase), 0,
     Tp(Sl("Soft start / stop", "How gently the turn starts and stops. 0 = full speed at once.", MT_CAMERA, MS_RC, 6, LV_ADV, 0, 0.98f, "%.2f", -1, 1), TN(t3FollowEase))},   // file = 1 - followEase
    {"walk_level", TN(pitchMax), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(hPitchMax), 0,
     Tp(Sl("Also level up / down", "How fast up / down goes back to level while walking. 0 = off.", MT_CAMERA, MS_RC, 7, LV_ADV, 0, 5, "%.1f"), TN(t3PitchMax))},
    {"tp_walk_wait", TN(t3AlignDelay), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(t3hAlignDelay)},  // 1.12.105: third person's
    {"tp_walk_fade", TN(t3AlignFade), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(t3hAlignFade)},
    {"tp_walk_speed", TN(t3FollowMax), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(t3hFollowMax)},
    {"tp_walk_smooth", TN(t3FollowEase), SB_RC, -1, 1, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(t3hFollowEase)},
    {"tp_walk_level", TN(t3PitchMax), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, TN(t3hPitchMax)},
    {"walk_again", TN(walkAgain), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Tk("Again after I looked around", "The view turns back again after you looked around, once the wait is over. Off: not until his next walk.", MT_CAMERA, MS_RC, 3, LV_ADV)},
    {"entry_cancel", TN(rcCancel), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},      // 1.12.32
    {"walk_align", TN(walkAlign), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Tk("Body and head turn with it", "His body and head turn onto the view as well, so all three look the same way.", MT_CAMERA, MS_RC, 8, LV_ADV)},       // 1.12.33
    {"walk_align_ease", TN(walkAlignEase), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Sl("Body and head turn in", "Seconds his body and head take to turn onto the view, and back.", MT_CAMERA, MS_RC, 9, LV_ADV, 0.05f, 3, "%.2f s")},
    // 1.12.137 (user): on the horse its own values ("On horse" below "On ground"); after the ground lines, which set them
    // too (p2: files before 1.12.137 keep riding as on ground)
    {"walk_wait_horse", TN(hAlignDelay), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Tp(Sl("Wait after I looked around", "On the horse: seconds after you last looked around before the view turns back again.", MT_CAMERA, MS_RCH, 2, LV_BASIC, 0, 5, "%.1f s"), TN(t3hAlignDelay))},
    {"walk_fade_horse", TN(hAlignFade), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Tp(Sl("Speed-up time", "On the horse: seconds to reach the full turn speed after a wait.", MT_CAMERA, MS_RCH, 5, LV_ADV, 0, 3, "%.1f s"), TN(t3hAlignFade))},
    {"walk_speed_horse", TN(hFollowMax), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Tp(Sl("Turn speed", "On the horse: how fast the view turns toward where he rides. 0 = off.", MT_CAMERA, MS_RCH, 1, LV_BASIC, 0, 5, "%.1f"), TN(t3hFollowMax))},
    {"walk_smooth_horse", TN(hFollowEase), SB_RC, -1, 1, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Tp(Sl("Soft start / stop", "On the horse: how gently the turn starts and stops. 0 = full speed at once.", MT_CAMERA, MS_RCH, 6, LV_ADV, 0, 0.98f, "%.2f", -1, 1), TN(t3hFollowEase))},
    {"walk_level_horse", TN(hPitchMax), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Tp(Sl("Also level up / down", "On the horse: how fast up / down goes back to level while riding. 0 = off.", MT_CAMERA, MS_RCH, 7, LV_ADV, 0, 5, "%.1f"), TN(t3hPitchMax))},
    {"tp_walk_wait_horse", TN(t3hAlignDelay), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},
    {"tp_walk_fade_horse", TN(t3hAlignFade), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},
    {"tp_walk_speed_horse", TN(t3hFollowMax), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},
    {"tp_walk_smooth_horse", TN(t3hFollowEase), SB_RC, -1, 1, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},
    {"tp_walk_level_horse", TN(t3hPitchMax), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},
    // 1.12.137 (user): the riding lean (the view only, not the re-center: menu.inc shows its columns even with it off)
    {"ride_lean", TN(leanYaw), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP, nullptr, 0,
     Tp(Sl("Look into turns", "On the horse the view looks toward the side you steer, this far at full stick, while he comes round. 0 = off.", MT_CAMERA, MS_RCH, 8, LV_BASIC, 0, 90, "%.0f deg"), TN(t3LeanYaw))},
    {"tp_ride_lean", TN(t3LeanYaw), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},
    {"ride_lean_ease", TN(leanEase), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},  // 1.12.144: not used, read only
    {"zl_face", TN(zlFace), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},
    {"ztarget_pitch_offset", TN(focusPitch), SB_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},  // 1.12.46
    {"walk_on", TN(rcWalkOn), SB_OLD_RC, 1, 0, -NOLIM, NOLIM, SF_KEEP | SF_NOCLAMP},       // now [move] feature_recenter
    // ---- [view] ----
    {"aim_first_person", TN(aimToFp), SB_V1, 1, 0, 0, 1, SF_ONOFF, nullptr, 0,
     Tk("Aiming goes to first person", "Bow, slingshot, hookshot and boomerang aim through his eyes (View: Immersive Camera with first person off; always on in Original Style).", MT_START, MS_VIEW, 3, LV_BASIC)},                         // menu v2 step 6
    {"third_person_dist", TN(tpDist), SB_V1, 1, 0, 1, 6, 0, TN(tpDistY), 0,
     Sl("Distance", "How far behind him.", MT_CAMERA, MS_TP, 1, LV_BASIC, 1, 6, "%.1f m")},
    {"third_person_height", TN(tpHeight), SB_V1, 1, 0, 0, 3, 0, TN(tpHeightY), 0,
     Sl("Height", "How far above his eyes.", MT_CAMERA, MS_TP, 2, LV_BASIC, 0, 3, "%.2f m")},
    {"third_person_side", TN(tpSide), SB_V1, 1, 0, -1, 1, 0, TN(tpSideY), 0,
     Sl("Side", "Over the left (-) or right (+) shoulder.", MT_CAMERA, MS_TP, 3, LV_BASIC, -1, 1, "%+.2f m")},
    {"third_person_fov", TN(tpFov), SB_V1, 1, 0, 40, 110},   // menu: the third person column of "fov"
    {"third_person_game_eye", TN(tpActorEye), SB_V1, 1, 0, 0, 1, SF_ONOFF},
    {"third_person_tilt", TN(tpTilt), SB_V1, 1, 0, -20, 20, 0, TN(tpTiltY), 0,
     Sl("Tilt", "The camera looks a bit up (+) or down (-).", MT_CAMERA, MS_TP, 5, LV_ADV, -20, 20, "%+.0f deg")},                // menu v2 step 8
    {"third_person_walls", TN(tpWall), SB_V1, 1, 0, 0, 1, SF_ONOFF, nullptr, 0,
     Tk("Don't go through walls", "The camera moves closer instead of going through walls.", MT_CAMERA, MS_TP, 4, LV_BASIC)},
    {"third_person_lag", TN(tpLag), SB_V1, 1, 0, 0, 1, 0, nullptr, 0,
     Pct("Camera lag", "How softly the camera follows his position. 0 = at once.", MT_CAMERA, MS_TP, 6, LV_ADV)},
    // (user 2026-11-25) on the horse its own values ("On horse" below the rows above): off = the same as on the ground; the
    // values as the ground's (adult; the young lines follow below), files without these lines: off
    {"third_person_horse", TN(tpHorse), SB_V1, 1, 0, 0, 1, SF_ONOFF, nullptr, 0,
     Tk("Own values on horseback", "Off: on the horse the camera is the same as on the ground. On: it uses the values below while he rides, gliding over when he gets on and back when he gets off.", MT_CAMERA, MS_TPH, 0, LV_BASIC)},
    {"third_person_dist_horse", TN(tpDistH), SB_V1, 1, 0, 1, 6, 0, TN(tpDistHY), 0,
     Sl("Distance", "On the horse: how far behind him.", MT_CAMERA, MS_TPH, 1, LV_BASIC, 1, 6, "%.1f m")},
    {"third_person_height_horse", TN(tpHeightH), SB_V1, 1, 0, 0, 3, 0, TN(tpHeightHY), 0,
     Sl("Height", "On the horse: how far above his eyes.", MT_CAMERA, MS_TPH, 2, LV_BASIC, 0, 3, "%.2f m")},
    {"third_person_side_horse", TN(tpSideH), SB_V1, 1, 0, -1, 1, 0, TN(tpSideHY), 0,
     Sl("Side", "On the horse: over the left (-) or right (+) shoulder.", MT_CAMERA, MS_TPH, 3, LV_BASIC, -1, 1, "%+.2f m")},
    {"third_person_tilt_horse", TN(tpTiltH), SB_V1, 1, 0, -20, 20, 0, TN(tpTiltHY), 0,
     Sl("Tilt", "On the horse: the camera looks a bit up (+) or down (-).", MT_CAMERA, MS_TPH, 5, LV_ADV, -20, 20, "%+.0f deg")},
    {"third_person_lag_horse", TN(tpLagH), SB_V1, 1, 0, 0, 1, 0, nullptr, 0,
     Pct("Camera lag", "On the horse: how softly the camera follows his position. 0 = at once.", MT_CAMERA, MS_TPH, 6, LV_ADV)},
    {"third_person_dist_young", TN(tpDistY), SB_V2, 1, 0, 1, 6},                            // 1.12.105
    {"third_person_height_young", TN(tpHeightY), SB_V2, 1, 0, 0, 3},
    {"third_person_side_young", TN(tpSideY), SB_V2, 1, 0, -1, 1},
    {"third_person_tilt_young", TN(tpTiltY), SB_V2, 1, 0, -20, 20},
    {"third_person_dist_horse_young", TN(tpDistHY), SB_V2, 1, 0, 1, 6},                      // (horse, as above)
    {"third_person_height_horse_young", TN(tpHeightHY), SB_V2, 1, 0, 0, 3},
    {"third_person_side_horse_young", TN(tpSideHY), SB_V2, 1, 0, -1, 1},
    {"third_person_tilt_horse_young", TN(tpTiltHY), SB_V2, 1, 0, -20, 20},
    {"game_camera_dist", TN(gcDist), SB_V3, 1, 0, 0, 6, 0, nullptr, 1,
     Zero(Sl("Distance", "How far behind him. Left end: the game's own distance.", MT_CAMERA, MS_GCAM, 1, LV_BASIC, 0.9f, 6, "%.1f m"), "game's own")},                     // 1.12.97; below 1 m = its own
    {"game_camera_height", TN(gcHeight), SB_V3, 1, 0, -1, 2, 0, nullptr, 0,
     Sl("Height", "Moves the camera up (+) or down (-).", MT_CAMERA, MS_GCAM, 2, LV_BASIC, -1, 2, "%+.2f m")},
    {"game_camera_side", TN(gcSide), SB_V3, 1, 0, -1, 1, 0, nullptr, 0,
     Sl("Side", "Over the left (-) or right (+) shoulder.", MT_CAMERA, MS_GCAM, 3, LV_BASIC, -1, 1, "%+.2f m")},
    {"game_camera_tilt", TN(gcTilt), SB_V3, 1, 0, -20, 20, 0, nullptr, 0,
     Sl("Tilt", "The camera looks a bit up (+) or down (-).", MT_CAMERA, MS_GCAM, 4, LV_BASIC, -20, 20, "%+.0f deg")},
    {"game_camera_fov", TN(gcFov), SB_V3, 1, 0, 0, 110, 0, nullptr, 40,
     Zero(Sl("Field of view", "The game's camera's own value. Left end: the game's own.", MT_CAMERA, MS_GCAM, 5, LV_BASIC, 39, 110, "%.0f deg"), "game's own")},                    // below 40 deg = its own
    {"switch_in", &g_view.swIn, SB_V4, 1, 0, 0, 2, 0, nullptr, 0,
     Sl("Glide into first person", "Seconds to glide from third into first person. 0 = cut.", MT_CAMERA, MS_SWITCH, 1, LV_ADV, 0, 1.5f, "%.2f s")},
    {"switch_out", &g_view.swOut, SB_V4, 1, 0, 0, 2, 0, nullptr, 0,
     Sl("Glide back out", "Seconds to glide back out to third person. 0 = cut.", MT_CAMERA, MS_SWITCH, 2, LV_ADV, 0, 1.5f, "%.2f s")},
    {"head_hide", &g_view.headHide, SB_V4, 1, 0, 0, 1, 0, nullptr, 0,
     Pct("His head disappears at", "Point of the glide where his head disappears (and comes back going out).", MT_CAMERA, MS_SWITCH, 3, LV_ADV)},
    {"crosshair_size", &g_view.crossSize, SB_V5, 1, 0, 1, 30, 0, nullptr, 0,
     Fl(Sl("Dot size", "Size of the centre dot (Centre dot: Always).", MT_START, MS_DOT, 1, LV_BASIC, 1, 30, "%.0f px"), MF_CELL)},
    // 1.12.128 (user): the camera distance control (Controls tab; its button and push time: [buttons] zoom)
    {"zoom_speed", TN(zoomSpeed), SB_V6, 1, 0, 0.5f, 10, 0, nullptr, 0,
     Sl("Distance change speed", "How fast the stick moves the camera in / out (zoom button held, right stick up / down).", MT_CTRL, MS_ZOOM, 1, LV_BASIC, 0.5f, 10, "%.1f m/s")},
    {"zoom_wheel", TN(zoomWheel), SB_V6, 1, 0, 0, 1, SF_ONOFF, nullptr, 0,
     Fl(Tk("Mouse wheel changes the distance", "The mouse wheel moves the camera in / out.", MT_CTRL, MS_ZOOM, 2, LV_BASIC), MF_PC)},
    {"zoom_first_person", TN(zoomFp), SB_V6, 1, 0, 0, 1, SF_ONOFF, nullptr, 0,
     Tk("All the way in = first person", "Zooming in past the shortest distance goes to first person, zooming out leaves it again. Off: the distance only.", MT_CTRL, MS_ZOOM, 3, LV_ADV)},
    {"zoom_wheel_step", TN(zoomNotch), SB_V6, 1, 0, 0.05f, 1, 0, nullptr, 0,
     Fl(Sl("Wheel step", "How far one notch of the mouse wheel moves the camera.", MT_CTRL, MS_ZOOM, 4, LV_ADV, 0.05f, 1, "%.2f m"), MF_PC)},
    {"zoom_min", TN(zoomMin), SB_V6, 1, 0, 1, 3, 0, nullptr, 0,
     Sl("Shortest distance", "The closest the stick / wheel brings the camera; past it comes first person.", MT_CTRL, MS_ZOOM, 5, LV_ADV, 1, 3, "%.1f m")},
    {"zoom_max", TN(zoomMax), SB_V6, 1, 0, 3, 6, 0, nullptr, 0,
     Sl("Longest distance", "The farthest the stick / wheel moves the camera out.", MT_CTRL, MS_ZOOM, 6, LV_ADV, 3, 6, "%.1f m")},
    {"zoom_stick", TN(zoomStick), SB_V6, 100, 0, 20, 90, 0, nullptr, 0,
     Pct("Stick push to leave first person", "Zoom button held in first person: how far the right stick must go down before the view leaves first person. The zoom itself starts at once.", MT_CTRL, MS_ZOOM, 7, LV_ADV, 20, 90)},
    // GameBanana feedback 2026-12-06: the re-center button's time with the mod's view (Controls > Buttons, under the walk speeds)
    {"recenter_time", TN(rcBtnTime), SB_V6, 1, 0, 0, 1.5f, 0, nullptr, 0,
     Sl("Re-center time", "Re-center button with the mod's camera: seconds to turn the view behind him, about as fast as Z-targeting. 0 = at once. The game's own camera re-centers at its own speed.", MT_CTRL, MS_BTN, 4, LV_BASIC, 0, 1.5f, "%.2f s")},
    {"third_person_follow", TN(tpRc), SB_OLD, 1, 0, 0, 1, SF_ONOFF},                        // now [move] feature_recenter
    // ---- [move] ----
    {"back_speed", TN(backSpeed), SB_M1, 100, 0, 10, 100, 0, nullptr, 0,
     Pct("Backwards speed", "How fast he walks backwards when you push the stick back.", MT_LINK, MS_BACK, 1, LV_BASIC, 10, 100)},                                  // 1.10.75, %
    {"back_angle", TN(backAngle), SB_M1, 1, 0, 0, 180, 0, nullptr, 0,
     Fl(Sl("\"Back\" zone on the stick", "How much of the stick counts as back. Dark: full Backwards speed; light: fades out toward the side.", MT_LINK, MS_BACK, 2, LV_ADV, 0, 180, "%.0f deg"), MF_BACKZONE)},
    {"walk_speed", TN(walkSpeed), SB_M1, 100, 0, 1, 100, 0, nullptr, 0,
     Fl(Pct("Walk button speed", "How fast he moves while the Walk button is on. Low = he walks. Hold uses this one.", MT_CTRL, MS_BTN, 1, LV_BASIC, 1, 100), MF_CELL)},  // 1.12.156: drawn by hand (WalkRows)
    // 1.12.141: the 2nd / 3rd walk speed (0 = not added); drawn by hand under Walk button speed (menu.inc WalkRows)
    {"walk_speed_2", TN(walkSpeed2), SB_M1, 100, 0, 0, 100, 0, nullptr, 0,
     Fl(Pct("Walk speed 2", "The Walk button's next speed: one more press after the first speed.", MT_CTRL, MS_BTN, 2, LV_BASIC, 1, 100), MF_CELL)},
    {"walk_speed_3", TN(walkSpeed3), SB_M1, 100, 0, 0, 100, 0, nullptr, 0,
     Fl(Pct("Walk speed 3", "The Walk button's third speed: one more press after speed 2.", MT_CTRL, MS_BTN, 3, LV_BASIC, 1, 100), MF_CELL)},
    {"walk_ease", TN(walkEase), SB_M1, 1, 0, 0, 1.5f, 0, nullptr, 0,
     Sl("Body turn time at walk start", "Seconds his body takes to turn from your view into the walk direction at a start. 0 = at once.", MT_LINK, MS_BODY, 2, LV_ADV, 0, 1.5f, "%.2f s")},                                      // 1.11.1
    {"body_turn", TN(bodyPeak), SB_M1, 1, 0, 0, 90, 0, nullptr, 0,
     Sl("Body may turn away from view by", "How far his body may turn away from your view while walking. 0 = always faces it.", MT_LINK, MS_BODY, 3, LV_ADV, 0, 90, "%.0f deg")},                                        // 1.12.0
    {"body_swing", TN(bodySwing), SB_M1, 1, 0, 30, 1440, 0, nullptr, 0,
     Sl("Body swing speed", "How fast his body swings over when you change between forward and backwards.", MT_LINK, MS_BODY, 4, LV_ADV, 30, 1440, "%.0f deg/s")},                                   // 1.12.1
    {"body_follow_time", TN(bodyLag), SB_M1, 1, 0, 0, 1, SF_KEEP, nullptr, 0,
     Sl("Body catches up in", "Seconds his body takes to catch up when you turn while walking. 0 = at once.", MT_LINK, MS_BODY, 1, LV_ADV, 0, 1, "%.2f s")},                          // 1.12.88
    {"backwards_from", TN(backFrom), SB_M1, 1, 0, 90, 170, SF_KEEP, nullptr, 0,
     Sl("Backwards from", "From this stick angle on he walks backwards. 90 = straight to the side.", MT_LINK, MS_BACK, 3, LV_ADV, 90, 170, "%.0f deg")},
    {"snap_to_target", TN(snapTarget), SB_M2, 1, 0, 0, 1, SF_ONOFF | SF_TEXT01, nullptr, 0,
     Tk("Attacks turn to a near enemy", "On: his attacks turn him toward a nearby enemy, as in the game.", MT_LINK, MS_FOLLOW, 3, LV_BASIC)},
    // ---- [look] ----
    {"fov", TN(fov), SB_L1, 1, 0, 40, 110, SF_KEEP, nullptr, 0,
     Tp(Sl("Field of view", "How wide you see. Higher shows more, things look smaller.", MT_START, MS_MAIN, 1, LV_BASIC, 40, 110, "%.0f deg"), TN(tpFov))},                                        // 1.10.76
    {"look_x", TN(turnSpeed), SB_L1, 0.012f, 0, 1, 10, SF_DIV | SF_KEEP, nullptr, 0,
     Tp(Sl("Look speed left / right", "How fast the right stick turns the view left / right. 5 = default.", MT_START, MS_MAIN, 2, LV_BASIC, 1, 10, "%.1f", 1 / 0.012f), TN(t3TurnSpeed))},                   // 1..10, 5 = default
    {"look_y", TN(pitchSpeed), SB_L1, 0.008f, 0, 1, 10, SF_DIV | SF_KEEP, nullptr, 0,
     Tp(Sl("Look speed up / down", "How fast the right stick turns the view up / down. 5 = default.", MT_START, MS_MAIN, 3, LV_BASIC, 1, 10, "%.1f", 1 / 0.008f), TN(t3PitchSpeed))},
    {"head_follow", TN(headFollow), SB_L1, 1, 0, 0, 1, SF_KEEP, nullptr, 0,
     Tp(Pct("Camera shake in actions", "How much rolls, hits and flips move your camera. 0 = never.", MT_START, MS_MAIN, 6, LV_BASIC), TN(t3HeadFollow))},
    // menu v2 step 4: the General tab's rows in the menu's units (R4: on Start / Camera / Link / Controls)
    {"look_smoothing", TN(turnEase), SB_L2, -100, 100, 0, 100, 0, nullptr, 0,
     Tp(Sl("Look smoothing", "How softly a turn of the view starts and stops. 0 = instant.", MT_CAMERA, MS_LOOK, 1, LV_BASIC, 0, 100, "%.0f %%", -100, 100), TN(t3TurnEase))},                             // % = 100 - turnEase in %
    {"stick_dead_zone", TN(stickDead), SB_L2, 100, 0, 5, 40, 0, nullptr, 0,
     Pct("Stick dead zone", "Stick movement below this is ignored.", MT_CTRL, MS_STICK, 1, LV_ADV, 5, 40)},                               // %
    // 1.12.166 (user: invert in the mod, not in the port's options): one value for every camera (ours, the game's, aiming)
    {"invert_up_down", TN(invertY), SB_L2, 1, 0, 0, 1, SF_ONOFF, nullptr, 0,
     Tk("Invert up / down", "Right stick and mouse: up looks down, down looks up. Every camera: first person, third person, the game's, aiming. Leave the port's own invert off, or the two cancel out.", MT_CTRL, MS_STICK, 2, LV_BASIC)},
    {"invert_left_right", TN(invertX), SB_L2, 1, 0, 0, 1, SF_ONOFF, nullptr, 0,
     Tk("Invert left / right", "Right stick and mouse: right turns left, left turns right. Every camera, as Invert up / down.", MT_CTRL, MS_STICK, 3, LV_BASIC)},
    // 1.12.191 (GameBanana request: looking fast, aiming slow): every aim (bow, slingshot, hookshot, boomerang)
    {"aim_speed", TN(aimSpeed), SB_L2, 100, 0, 10, 100, 0, nullptr, 0,
     Pct("Aim speed", "How fast the right stick and the mouse turn while aiming, in % of the normal speed. Lower = finer aiming; 100 % = the game's own aim speed (its top). Looking around (Look speed, the C-up view) stays as it is.", MT_START, MS_MAIN, 4, LV_BASIC, 10, 100)},
    {"head_bob", TN(headBob), SB_L2, 100, 0, 0, 100, 0, nullptr, 0,
     Tp(Pct("Head bob", "How much the camera bobs with his steps. 0 = steady.", MT_START, MS_MAIN, 5, LV_BASIC), TN(t3HeadBob))},                                       // %
    {"level_horizon", TN(noRoll), SB_L2, 1, 0, 0, 1, 0, nullptr, 0,
     Tp(Tk("Keep the horizon level", "The camera never tilts sideways, whatever an animation does.", MT_START, MS_MAIN, 7, LV_BASIC), TN(t3NoRoll))},
    {"eye_height", TN(eyeY), SB_L2, 100, 0, -10, 10, 0, nullptr, 0,
     Fl(Sl("Eye height", "Moves the first person camera up or down.", MT_CAMERA, MS_LOOK, 3, LV_ADV, -10, 10, "%.1f cm", 100), MF_FP)},                                       // cm
    {"head_turn_side", TN(headYaw), SB_L2, 1, 0, 20, 120, 0, nullptr, 0,
     Sl("Head turn limit sideways", "How far his head (and your look past his body) turns.", MT_LINK, MS_HEAD, 1, LV_ADV, 20, 120, "%.0f deg")},                                  // deg
    {"head_turn_up", TN(headUp), SB_L2, 1, 0, 10, 90, 0, nullptr, 0,
     Sl("Head turn limit up", "How far his head (and your look past his body) turns.", MT_LINK, MS_HEAD, 2, LV_ADV, 10, 90, "%.0f deg")},
    {"head_turn_down", TN(headDown), SB_L2, 1, 0, 10, 90, 0, nullptr, 0,
     Sl("Head turn limit down", "How far his head (and your look past his body) turns.", MT_LINK, MS_HEAD, 3, LV_ADV, 10, 90, "%.0f deg")},
    {"glide_start", TN(glideStart), SB_L2, 100, 0, 0, 100, 0, nullptr, 0,
     Tp(Pct("Glide start softness", "How slowly the camera starts when it glides or turns back. 0 = full speed at once.\nThe glide between first and third person uses the values of the view it goes to.", MT_CAMERA, MS_SWITCH, 4, LV_ADV), TN(t3GlideStart))},                                 // % (Glides)
    {"glide_end", TN(glideEnd), SB_L2, 100, 0, 0, 100, 0, nullptr, 0,
     Tp(Pct("Glide end softness", "How gently a glide arrives. 0 = full speed to the end.", MT_CAMERA, MS_SWITCH, 5, LV_ADV), TN(t3GlideEnd))},
    {"head_past_neck", TN(headPast), SB_L2, 1, 0, 0, 2, 0, nullptr, 0,
     Ch("Camera in front of him", "Third person: what his head does once the camera is past his neck's reach.", MT_LINK, MS_HEAD, 5, LV_ADV, "Head stays turned\0Head looks forward\0Head looks at you\0", 3)},                                    // 1.12.87: 0 stays turned / 1 forward / 2 at the camera
    {"tp_look_x", TN(t3TurnSpeed), SB_L2, 1 / 0.012f, 0, 1, 10},                            // 1.12.105: third person's own
    {"tp_look_y", TN(t3PitchSpeed), SB_L2, 1 / 0.008f, 0, 1, 10},
    {"tp_look_smoothing", TN(t3TurnEase), SB_L2, -100, 100, 0, 100},
    {"tp_head_bob", TN(t3HeadBob), SB_L2, 100, 0, 0, 100},
    {"tp_camera_shake", TN(t3HeadFollow), SB_L2, 100, 0, 0, 100},
    {"tp_level_horizon", TN(t3NoRoll), SB_L2, 1, 0, 0, 1},
    {"tp_glide_start", TN(t3GlideStart), SB_L2, 100, 0, 0, 100},
    {"tp_glide_end", TN(t3GlideEnd), SB_L2, 100, 0, 0, 100},
    {"head_turn_speed", TN(headRate), SB_L2, 1, 0, 0, 1440, 0, nullptr, 0,
     Zero(Sl("Head turn speed", "How fast his head may turn toward where you look. 0 = no limit.", MT_LINK, MS_HEAD, 4, LV_ADV, 0, 1440, "%.0f deg/s"), "no limit")},                                // 1.12.106: deg/s, 0 = no limit
    // 1.12.16 / 1.12.78: the Debug tab's values
    {"game_cam_dist", TN(camDist), SB_L3, 1, 0, 0, 6},                                      // 1.12.51
    {"game_cam_pitch_min", TN(camPitchMin), SB_L3, 1, 0, -85, 89},
    {"turn_time", TN(hfWin), SB_L3, 1, 0, 0, 30},
    {"turn_fade", TN(hfFade), SB_L3, 1, 0, 0, 30},
    {"turn_step", TN(hfStep), SB_L3, 1, 0, 0, 90},
    {"turn_stop", TN(hfStop), SB_L3, 1, 0, 0, 1},
    {"turn_head", TN(headFull), SB_L3, 1, 0, 0, 1},
    {"turn_chain", TN(chainFull), SB_L3, 1, 0, 0, 1},
    {"turn_waist", TN(waistFull), SB_L3, 1, 0, 0, 1},
    {"turn_arms", TN(armFull), SB_L3, 1, 0, 0, 1},
    {"turn_legs", TN(legFull), SB_L3, 1, 0, 0, 1},
    {"turn_calm", TN(hfBase), SB_L3, 1, 0, 0, 1},
    {"aim_turn_speed", TN(aimLoopK), SB_L3, 1, 0, 1, 30, 0, nullptr, 0,
     Sl("Aim catch-up speed", "Raise it if the aim lags behind the mouse; too high and it wobbles.", MT_CTRL, MS_MOUSE, 2, LV_ADV, 25, 300, "%.0f %%", 100 / 6.0f)},                                   // 1.12.73 (the menu: % of 6.0)
    {"aim_shot_right", TN(aimShotRight), SB_L3, 1, 0, -5, 5, 0, nullptr, 0,
     Sl("Shot offset right", "Moves where shots go, not the view: + = right, - = left. For shots that land beside the crosshair.", MT_CTRL, MS_MOUSE, 3, LV_ADV, -5, 5, "%.1f deg")},   // 1.12.151
    {"aim_shot_up", TN(aimShotUp), SB_L3, 1, 0, -5, 5, 0, nullptr, 0,
     Sl("Shot offset up", "Moves where shots go, not the view: + = up, - = down. For shots that land above or below the crosshair.", MT_CTRL, MS_MOUSE, 4, LV_ADV, -5, 5, "%.1f deg")},   // 1.12.151
    {"mouse_aim_sens", TN(aimLoopSens), SB_L3, 1, 0, 0.01f, 0.5f},
    {"aim_loop_damping", TN(aimLoopD), SB_L3, 1, 0, 0, 0.2f},
    {"aim_loop_dead", TN(aimLoopDead), SB_L3, 1, 0, 0, 2},
    {"aim_loop_sign", TN(aimLoopSign), SB_L3, 1, 0, -1, 1},
    {"aim_loop_cam", TN(aimLoopCam), SB_L3, 1, 0, 0, 1},
    {"edit_root_hold", TN(rootHold), SB_L3, 1, 0, 0, 1},
    {"edit_hop_body", TN(aimHopHold), SB_L3, 1, 0, 0, 1},
    {"edit_hop_eye", TN(aimHopEye), SB_L3, 1, 0, 0, 1},
    {"edit_item_pose", TN(itemPose), SB_L3, 1, 0, 0, 1},
    {"edit_shield_shift", TN(shieldPose), SB_L3, 1, 0, 0, 1},
    {"log", TN(log), SB_L3, 1, 0, 0, 5},
    {"show_head", TN(watchHide), SB_L4, 1, 0, 0, 1, SF_ONOFF | SF_TEXT01 | SF_NOT},          // 1.12.16
    // older files: now the [move] feature_* lines
    {"mouse_aim", TN(aimLoop), SB_OLD, 1, 0, 0, 1},
    {"edit_body_turn", TN(bodyTurn), SB_OLD, 1, 0, 0, 1},
    {"edit_head_turn", TN(headLook), SB_OLD, 1, 0, 0, 1},
    // 1.12.160 (phase 15b, user: every setting with a menu row per camera mode x Link): the Camera / Link tabs' feature
    // ticks as slot rows (slots.inc; drawn by the menu's FeatRow, MF_CELL). Their plain lines stay [move] feature_* (the
    // reference slots); these keys appear only in [slot] sections (never written as plain lines: SB_OLD)
    {"walk_backwards_on", TN(fpBack), SB_OLD, 1, 0, 0, 1, SF_ONOFF | SF_TEXT01 | SF_KEEP, nullptr, 0,
     Fl(Tp(Tk("Walk backwards (stick back)", "Stick back: he walks backwards facing the view instead of turning round.", MT_LINK, MS_BACK, 0, LV_BASIC), TN(tpBack)), MF_CELL)},
    {"head_turn_on", TN(headLook), SB_OLD, 1, 0, 0, 1, SF_ONOFF | SF_TEXT01 | SF_KEEP, nullptr, 0,
     Fl(Tp(Tk("His head follows your look", "His head turns to where you look.", MT_LINK, MS_FOLLOW, 0, LV_BASIC), TN(tpHead)), MF_CELL)},
    {"body_turn_on", TN(bodyTurn), SB_OLD, 1, 0, 0, 1, SF_ONOFF | SF_TEXT01 | SF_KEEP, nullptr, 0,
     Fl(Tp(Tk("His body follows your look", "His body turns toward where you look.", MT_LINK, MS_FOLLOW, 0, LV_BASIC), TN(tpBody)), MF_CELL)},
    {"recenter_on", TN(rcWalkOn), SB_OLD, 1, 0, 0, 1, SF_ONOFF | SF_TEXT01 | SF_KEEP, nullptr, 0,
     Fl(Tp(Tk("Re-center", "While he walks or rides, the view turns back by itself to where he is going.", MT_CAMERA, MS_RC, 0, LV_BASIC), TN(tpRc)), MF_CELL)},
};
#undef TN
const int SET_N = sizeof SET / sizeof SET[0];
inline bool SetRc(const Setting& e) { return e.blk == SB_RC || e.blk == SB_OLD_RC; }
// lines of older files that mean nothing any more: read and left unused ([view] / [move] / [look])
const char* const SET_GONE[] = {"arc", "hide_head_parts", "legs_step_back", "edit_head_hold", "edit_spine_hold", "edit_hop_gap",
                                "edit_keep_pose", "edit_item_pin", "edit_arm_freeze"};

bool WordEq(const char* a, int n, const char* w);
float ParseF(const char* a, int n);
// the entry of a [recenter] line (rc) or a [view] / [move] / [look] line, -1 none
int SetFind(const char* a, int l, bool rc) {
    for (int i = 0; i < SET_N; i++) if (SetRc(SET[i]) == rc && WordEq(a, l, SET[i].key)) return i;
    return -1;
}
bool SetGone(const char* a, int l) { for (const char* k : SET_GONE) if (WordEq(a, l, k)) return true; return false; }
// a value's default: the field's value in a fresh Tune / VIEW_DEF
float SetDefP(const float* fp) {
    const u8* p = reinterpret_cast<const u8*>(fp);
    const u8* t = reinterpret_cast<const u8*>(&g_tune);
    const u8* v = reinterpret_cast<const u8*>(&g_view);
    float d = 0;
    if (p >= t && p < t + sizeof g_tune) { Tune def; __builtin_memcpy(&d, reinterpret_cast<const u8*>(&def) + (p - t), 4); }
    else if (p >= v && p < v + sizeof g_view) { ViewSet def = VIEW_DEF; __builtin_memcpy(&d, reinterpret_cast<const u8*>(&def) + (p - v), 4); }
    return d;
}
float SetDef(const Setting& e) { return SetDefP(e.p); }
// R4: the entry of a value (the table has two walk_speed keys: by its field, not its key); -1 none
[[maybe_unused]] int SetOf(const float* p) { for (int i = 0; i < SET_N; i++) if (SET[i].p == p) return i; return -1; }
// R4 (the menu's "Reset <tab>"): every row of a tab back to its default, with its third person / young Link value
[[maybe_unused]] void SetTabDefaults(int tab) {
    for (int i = 0; i < SET_N; i++) {
        const Setting& e = SET[i];
        if (!e.m.label || e.m.tab != tab) continue;
        *e.p = SetDefP(e.p);
        if (e.m.tp) *e.m.tp = SetDefP(e.m.tp);
        if (e.p2) *e.p2 = SetDefP(e.p2);
    }
}
// a block's values back to their defaults (the menu's Reset buttons)
[[maybe_unused]] void SetDefaults(int blk) { for (int i = 0; i < SET_N; i++) if (SET[i].blk == blk) *SET[i].p = SetDef(SET[i]); }
// a load of the [view] / [move] / [look] part: every value of those sections back to its default first, except SF_KEEP
void SetLoadDefaults() { for (int i = 0; i < SET_N; i++) if (!SetRc(SET[i]) && !(SET[i].fl & SF_KEEP)) *SET[i].p = SetDef(SET[i]); }
// the file value x of entry e as its field's value (1.12.157: also a [slot] line's, slots.inc)
float SetConv(const Setting& e, float x) {
    if (!(e.fl & SF_NOCLAMP)) x = fminf(fmaxf(x, e.lo), e.hi);
    float v;
    if (e.fl & SF_ONOFF) v = (x >= 0.5f) != ((e.fl & SF_NOT) != 0) ? 1.f : 0.f;
    else if (e.fl & SF_DIV) v = x * e.mul;
    else v = (x - e.add) / e.mul;
    if (e.zeroBelow > 0 && x < e.zeroBelow) v = 0;
    return v;
}
// the file value x of entry e taken over
void SetRead(const Setting& e, float x) {
    float v = SetConv(e, x);
    *e.p = v;
    if (e.p2) *e.p2 = v;
}
// entry e's line with the value v
void PutSetV(Out& o, const Setting& e, float v) {
    o.S(e.key); o.S(" = ");
    if (e.fl & SF_TEXT01) o.S((v != 0) != ((e.fl & SF_NOT) != 0) ? "1" : "0");
    else PutF(o, e.fl & SF_DIV ? v / e.mul : v * e.mul + e.add);
    o.S("\n");
}
float SlotLineVal(const Setting& e);  // slots.inc (1.12.157): a slot field's line holds its reference slot's value
void PutSet(Out& o, const Setting& e) { PutSetV(o, e, SlotLineVal(e)); }
// 1.12.147: the unsaved check (o.hash) leaves out the camera distances (the state file keeps them: a zoom is no change)
bool SetKept(const Setting& e) { return e.p == &g_tune.tpDist || e.p == &g_tune.tpDistY || e.p == &g_tune.gcDist; }
void PutBlock(Out& o, int blk) { for (int i = 0; i < SET_N; i++) if (SET[i].blk == blk && !(o.hash && SetKept(SET[i]))) PutSet(o, SET[i]); }

// the situations' re-center keys of files older than 1.12.76 ([recenter] ztarget_* / talk_* / aim_* / getup_*): read into
// g_oldRc (rules.inc), then into their group's lines when the file has none for it (ParseSettings). Never written
struct OldRcKey { const char* key; float OldRc::* f; s8 grp; };
const OldRcKey OLD_RC[] = {
    {"ztarget_wait", &OldRc::focusDelay, HF_ZT}, {"ztarget_speed", &OldRc::focusEase, HF_ZT}, {"ztarget_smooth", &OldRc::focusSmooth, HF_ZT},
    {"ztarget_level", &OldRc::focusLevel, HF_ZT}, {"ztarget_start", &OldRc::focusStart, HF_ZT}, {"ztarget_again", &OldRc::focusAgain, HF_ZT},
    {"ztarget_on", &OldRc::rcFocusOn, HF_ZT},
    {"talk_wait", &OldRc::talkWait, HF_TALK}, {"talk_speed", &OldRc::talkSpeed, HF_TALK}, {"talk_smooth", &OldRc::talkSmooth, HF_TALK},
    {"talk_level", &OldRc::talkLevel, HF_TALK}, {"talk_start", &OldRc::talkStart, HF_TALK}, {"talk_again", &OldRc::talkAgain, HF_TALK},
    {"talk_on", &OldRc::rcTalkOn, HF_TALK},
    {"aim_start", &OldRc::aimStart, HF_AIM}, {"aim_again", &OldRc::aimAgain, HF_AIM}, {"aim_wait", &OldRc::aimRcWait, HF_AIM},
    {"aim_speed", &OldRc::aimRcSpeed, HF_AIM}, {"aim_smooth", &OldRc::aimRcSmooth, HF_AIM}, {"aim_level", &OldRc::aimRcLevel, HF_AIM},
    {"aim_on", &OldRc::rcAimOn, HF_AIM},
    {"getup_on", &OldRc::ragOn, HF_DAMAGE}, {"getup_start", &OldRc::ragStart, HF_DAMAGE}, {"getup_again", &OldRc::ragAgain, HF_DAMAGE},
    {"getup_wait", &OldRc::ragWait, HF_DAMAGE}, {"getup_speed", &OldRc::ragSpeed, HF_DAMAGE}, {"getup_smooth", &OldRc::ragSmooth, HF_DAMAGE},
    {"getup_level", &OldRc::ragLevel, HF_DAMAGE},
};
const int OLD_RC_N = sizeof OLD_RC / sizeof OLD_RC[0];
int OldRcFind(const char* a, int l) { for (int i = 0; i < OLD_RC_N; i++) if (WordEq(a, l, OLD_RC[i].key)) return i; return -1; }
