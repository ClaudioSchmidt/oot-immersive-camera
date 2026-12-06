// rules.inc (part of main.cpp, included there in this order; split 1.12.109): action rules and groups (HF_*), the
// per-action setting fields (PFIELDS), items, catalogue members, group defaults
// 1.10.48: head follow per action. Rule = his body state (exact name or prefix), optionally with the clip slot 0 plays
// (prefix); first match wins, so the specific names stand before the prefixes they share. Each rule sits in a group;
// the group's profile applies unless the action overrides fields of it. Profiles come from the settings file
// (oot_immersive_camera.txt: Triforce next to hsfp.log, live; Switch sdmc:/OoT-Mods/, at boot), written with the defaults
// when missing. The hf* Tune fields are unused since; headFollow 0 still turns all of it off.
enum { HF_ROLL, HF_SPIN, HF_DAMAGE, HF_SLASH, HF_HAMMER, HF_MAGIC, HF_BOTTLE, HF_CHEST, HF_LIFT, HF_THROW, HF_DOOR,
       HF_JUMP, HF_SWIM, HF_CLIMB, HF_OCARINA, HF_LADDER, HF_IDLE, HF_MOVE, HF_AIM,
       // 1.12.13: every body state configurable: shield / crouch, talk / events, Z-target, cutscenes, the rest (catch-alls)
       HF_SHIELD, HF_TALK, HF_ZT, HF_CUT, HF_OTHER, HF_COUNT };
const char* const HF_GROUP[HF_COUNT] = {"roll", "spin", "damage", "slash", "hammer", "magic", "bottle", "chest", "lift",
    "throw", "door", "jump", "swim", "climb", "ocarina", "ladder", "idle", "basic", "aiming",
    "shield", "talk", "ztarget", "cutscene", "other"};
// 1.10.66: what ends first person in Original style: a bit per group (basic movement / aiming never), plus Z-target
// (lock-on with ZL) and talking / signs / events (Evt*). Default: the user's picks (1.10.65)
// 1.12.80 (menu v2): the menu shows EXIT_ZT / EXIT_TALK as the Z-target / Talk group ticks (on = either bit; a change
// sets both); their file words are the same ("ztarget", "talk"), so a file's word sets both bits
// Phase B (editable action types): a bit per action type (g_ty, up to TY_MAX), so 64 bits; the file words are the types' keys
constexpr u64 EXIT_ZT = 1ull << 62, EXIT_TALK = 1ull << 63;
constexpr u64 EXIT_DEF = (1ull << HF_SLASH) | (1ull << HF_SPIN) | (1ull << HF_HAMMER) | (1ull << HF_ROLL) | (1ull << HF_DAMAGE) |
    (1ull << HF_CLIMB) | (1ull << HF_LADDER) | (1ull << HF_SWIM) | (1ull << HF_CHEST) | EXIT_ZT | EXIT_TALK;
u64 g_exit = EXIT_DEF;
// the end-tick bits of type t (Z-target / Talk: also the lock-on / Evt* bits, one menu tick each)
u64 TypeExitBits(int t) { return (1ull << t) | (t == HF_ZT ? EXIT_ZT : t == HF_TALK ? EXIT_TALK : 0ull); }
// ranged: the rule counts only while a ranged item is out (s.ranged); it then stands for the last aiming rule
struct HfName { const char* n; bool exact; u8 group; const char* clip; bool ranged; };
constexpr HfName HF_NAMES[] = {
    {"Cliff", false, HF_CLIMB}, {"Climb", false, HF_CLIMB}, {"LadderUp", true, HF_LADDER}, {"LadderDown", true, HF_LADDER}, {"LadderWait", true, HF_LADDER}, {"Ladder", false, HF_CLIMB}, {"HandClamber", true, HF_CLIMB}, {"FootClamber", true, HF_CLIMB}, {"DemoOcarina", false, HF_OCARINA},
    {"Rolling", true, HF_ROLL}, {"BackFlip", true, HF_ROLL}, {"SideStep", true, HF_ROLL}, {"SideStepLand", true, HF_ROLL},
    {"SlippingDown", true, HF_ROLL}, {"SlippingDownLand", true, HF_ROLL},
    {"ChargeAttack", true, HF_SPIN}, {"CutJumpSt", true, HF_SPIN}, {"CutJumpEd", true, HF_SPIN}, {"CutJumpLand", true, HF_SPIN},
    {"Damage", false, HF_DAMAGE},
    {"CutHammer", false, HF_HAMMER}, {"WeaponEquipOnHammer", false, HF_HAMMER},
    {"WeaponEquipOnBottle", false, HF_BOTTLE},
    // 1.12.8: the Biggoron sword's / Giant's knife's standing third slash spins a full circle (clip LSword_*, adult
    // only); the other swords' third slash (Sword_*) and the Biggoron's other third slashes stay slash
    {"CutS3", true, HF_SPIN, "LSword_Attack_Horizontal6"},
    {"CutS", false, HF_SLASH}, {"DekuStick", false, HF_SLASH}, {"WeaponEquip", false, HF_SLASH},
    {"StartDinFire", true, HF_MAGIC}, {"ShootDinFire", true, HF_MAGIC}, {"EndDinFire", true, HF_MAGIC},
    {"StartNayruLove", true, HF_MAGIC}, {"ShootNayruLove", true, HF_MAGIC}, {"EndNayruLove", true, HF_MAGIC},
    {"DemoStartFaroreWind", false, HF_MAGIC}, {"DemoEndFaroreWind", false, HF_MAGIC}, {"DemoFaroreWind", false, HF_MAGIC},
    {"Bottle", false, HF_BOTTLE}, {"DemoOutBottle", false, HF_BOTTLE}, {"DemoDrinkBottle", false, HF_BOTTLE},
    {"DemoInsertBottle", false, HF_BOTTLE}, {"DemoGetBottle", false, HF_BOTTLE}, {"EvtPoseBottle", false, HF_BOTTLE},
    {"DemoOpenTreasureBox", false, HF_CHEST}, {"DemoGet", false, HF_CHEST}, {"FaceDemoGet", false, HF_CHEST},
    {"EvtGet", false, HF_CHEST}, {"EvtShowItem", false, HF_CHEST},
    {"Lift", false, HF_LIFT},
    {"DekuNutThrow", false, HF_THROW},
    {"Door", false, HF_DOOR}, {"BigDoor", false, HF_DOOR}, {"EvtDoor", false, HF_DOOR},
    {"Jump", true, HF_JUMP}, {"Fall", true, HF_JUMP}, {"Land", true, HF_JUMP},
    {"Swim", false, HF_SWIM}, {"HeavySwim", false, HF_SWIM}, {"LandWater", false, HF_SWIM},
    // idle animations play inside AS Wait (docs/findings/clips.md); the action is named by its clip
    {"Wait", true, HF_IDLE, "Wait_Service_"},
    // 1.10.53 (phase 9 step 1): basic movement and aiming. Walk / run by the clip Move plays (Move_Walk_* / the rest:
    // Move_Run_*, Move_Jog, Move_Dash). Aiming: bow (young: slingshot, same states), hookshot, boomerang; LockOn* while
    // a ranged item is out (aiming while walking) counts as the last of these
    {"Wait", true, HF_MOVE}, {"Move", true, HF_MOVE, "Move_Walk"}, {"Move", true, HF_MOVE}, {"Brake", true, HF_MOVE},
    {"Bow", false, HF_AIM}, {"Hookshot", false, HF_AIM}, {"Boomerang", false, HF_AIM}, {"HoldItem", false, HF_AIM},
    {"LockOn", false, HF_AIM, nullptr, true},
    // 1.12.2 (A15 catalogue pass): the body states that had no group; why per state: docs/findings/state-groups.md
    // (tools/state_groups.py checks these against its table). After every older rule, so none of those changes
    {"ChargeAttackReverse", true, HF_SPIN}, {"CutAfterLand", true, HF_SPIN},
    {"ChargeWait", true, HF_SLASH}, {"ChargeMove", true, HF_SLASH}, {"CutAfterJumpSt", true, HF_SLASH},
    {"CutReverse", false, HF_SLASH}, {"StepCut", false, HF_SLASH}, {"SwordStopped", true, HF_SLASH}, {"WeaponEmpty", false, HF_SLASH},
    {"Burning", true, HF_DAMAGE}, {"Freeze", false, HF_DAMAGE}, {"Knockback", true, HF_DAMAGE}, {"LandDamage", false, HF_DAMAGE},
    {"Paralysis", true, HF_DAMAGE}, {"Eaten", true, HF_DAMAGE}, {"Grab", true, HF_DAMAGE}, {"GrabAway", true, HF_DAMAGE},
    {"GrabEd", true, HF_DAMAGE}, {"GuardBreak", false, HF_DAMAGE}, {"HorseDamage", true, HF_DAMAGE}, {"HorseDead", true, HF_DAMAGE},
    {"Dead", false, HF_DAMAGE}, {"LandDead", true, HF_DAMAGE}, {"LavaDead", true, HF_DAMAGE}, {"SandDead", true, HF_DAMAGE},
    {"UnderwaterDead", true, HF_DAMAGE}, {"WhirlpoolDead", true, HF_DAMAGE},
    {"WallHit", true, HF_ROLL},
    {"DemoOpenBox", false, HF_CHEST}, {"DemoShopEd", true, HF_CHEST}, {"DemoShield-Ed", true, HF_CHEST}, {"EvtFishing", false, HF_CHEST},
    {"DemoReadLetter", false, HF_BOTTLE},
    {"GrabMovableObj", true, HF_LIFT}, {"PrePushWait", true, HF_LIFT}, {"Push", true, HF_LIFT}, {"Pull", true, HF_LIFT},
    {"JumpNearCriff", true, HF_JUMP}, {"JumpSand", true, HF_JUMP}, {"JumpStagger", true, HF_JUMP}, {"EvtJumpOut", true, HF_JUMP},
    {"WallOff", true, HF_JUMP}, {"FallSpiderWeb", true, HF_JUMP}, {"LandSpiderWeb", true, HF_JUMP}, {"Slide", false, HF_JUMP},
    {"ParasailGlide", true, HF_JUMP},
    {"WaterDiveJump", true, HF_SWIM}, {"StepSwitchWater", true, HF_SWIM}, {"EvtSwimTurn", true, HF_SWIM},
    {"ClamberJump", true, HF_CLIMB}, {"GroundDownToWall", true, HF_CLIMB},
    {"EvtStretch", true, HF_IDLE},
    {"Turn", true, HF_MOVE}, {"MoveIceEd", true, HF_MOVE}, {"WaitAgainst", true, HF_MOVE}, {"WaitUnbalanced", true, HF_MOVE},
    {"WaitUnsteady", true, HF_MOVE}, {"HoverBounceUp", true, HF_MOVE}, {"StepSwitch", true, HF_MOVE}, {"ResistPressure", true, HF_MOVE},
    {"ItemEmpty", true, HF_MOVE}, {"BootsChange", false, HF_MOVE}, {"EvtSlowMove", true, HF_MOVE}, {"EvtUnbalance", true, HF_MOVE},
    {"EvtUnsteady", true, HF_MOVE}, {"Fishing", false, HF_MOVE}, {"Horse", false, HF_MOVE}, {"RideOn", false, HF_MOVE},
    {"Rideon", false, HF_MOVE}, {"DismountHorse", true, HF_MOVE}, {"AimHorse", false, HF_MOVE}, {"EvtHorseWait", true, HF_MOVE},
    // 1.12.13: the states without a rule before (docs/findings/state-groups.md "none"), last so every rule above wins.
    // Not listed as actions in the menu (RuleListed): their group and their body states / animations are the entries
    {"CrouchGuard", false, HF_SHIELD}, {"Crouch", false, HF_SHIELD}, {"GuardFailHit", true, HF_SHIELD},
    {"GuardNayru", true, HF_SHIELD}, {"GuardBeam", false, HF_SHIELD},
    {"Evt", false, HF_TALK},
    {"LockOn", false, HF_ZT},          // Z-target without a ranged item (the ranged LockOn rule above is aiming)
    {"", false, HF_CUT},               // a cutscene state (CutsceneState: not in the catalogue)
    {"", false, HF_OTHER},             // any other body state (not Face* / Voice* / Mask* / *Upper: no slot-0 states)
};
constexpr int HF_RULES = sizeof HF_NAMES / sizeof HF_NAMES[0];
constexpr int HF_RULES_LISTED = HF_RULES - 9;   // 1.12.13: the rules above the new ones
static_assert(HF_NAMES[HF_RULES_LISTED].group == HF_SHIELD && HF_NAMES[HF_RULES - 1].group == HF_OTHER, "1.12.13 rule block");
[[maybe_unused]] bool RuleListed(int r) { return r >= 0 && r < HF_RULES_LISTED && !HF_NAMES[r].ranged; }
bool CutsceneState(const char* as);
bool NonBody(const char* as) {   // 1.12.13: face / voice / mask / upper-body slot names, never a body state
    if (!as || !as[0]) return true;
    int n = 0; while (as[n]) n++;
    return IsPre(as, "Face") || IsPre(as, "Voice") || IsPre(as, "Mask") || (n >= 5 && IsAs(as + n - 5, "Upper"));
}
// 1.12.13: a catch-all rule (name "") matches only its own kind of state
bool CatchOk(const HfName& h, const char* as) {
    if (h.n[0]) return true;
    if (NonBody(as)) return false;
    return h.group == HF_CUT ? CutsceneState(as) : !CutsceneState(as);
}

// profile fields: settings-file key (older keys accepted too), menu label, help, value range. kind 0 = number, 1..4 =
// a choice (words in PWORDS / PLABELS). show: 0 always, 1 only with mode add, 2 only with mode full, 3 not with mode off.
// scale: value shown = stored * scale (shares as %)
// 1.12.75 (user: names as in modern games): menu labels only; the file keys stay
// 1.12.80 (menu v2): labels and help per docs/specs/menu-v2.md (short names, one-sentence help); file keys unchanged
struct PField { const char* key; const char* old; u8 kind; u16 off; const char* label; const char* help; float lo, hi, scale; const char* fmt; u8 show; };
constexpr PField PFIELDS[] = {
    {"mode", nullptr, 1, offsetof(Prof, mode), "Follows his head",
     "Steady: your own camera, his head does nothing to it.\nThrough his eyes: you see what his eyes see (rolls flip the view).\nSteady + some head motion: you keep control, his head motion is added.", 0, 0, 1, nullptr, 0},
    {"follow_x", "yaw", 0, offsetof(Prof, yaw), "Turning",
     "How much of his head turning left / right moves your camera.", 0, 100, 100, "%.0f %%", 1},
    {"follow_y", "pitch", 0, offsetof(Prof, pitch), "Nodding",
     "How much of his head nodding up / down (flips too) moves your camera.", 0, 100, 100, "%.0f %%", 1},
    {"follow_tilt", "roll", 0, offsetof(Prof, roll), "Tilting",
     "How much of his head tilting sideways tilts your camera.", 0, 100, 100, "%.0f %%", 1},
    {"limit", "max", 0, offsetof(Prof, max), "At most",
     "The copied head motion never turns the camera further than this. 0 = no limit.", 0, 180, 1, "%.0f deg", 1},
    {"fade_in", "in", 0, offsetof(Prof, in), "Glide in",
     "Seconds to glide into this animation's camera. 0 = at once.", 0, 3, 1, "%.2f s", 0},
    {"glide_back", "out", 0, offsetof(Prof, out), "Glide back",
     "Seconds to glide back when it ends.", 0.05f, 3, 1, "%.2f s", 0},
    {"end_look", "exit", 2, offsetof(Prof, exit), "Look afterwards",
     "Where I looked before: the view glides back.\nWhere his head ended: you keep the direction his head ended in.", 0, 0, 1, nullptr, 0},
    {"stick", "look", 3, offsetof(Prof, look), "Look around",
     // 1.12.76 (step 2): every Camera mode (was Glued only, show 2)
     "How far you can look away from where he faces. As far as his neck: 45 degrees to the sides, 40 up and down.", 0, 0, 1, nullptr, 0},
    {"cam_pos", "eye", 4, offsetof(Prof, eye), "Head bob",
     "Bobs with his head: the camera sways with his head.\nSteady: it stays calm above his body.", 0, 0, 1, nullptr, 3},
    {"cam_up", "up", 0, offsetof(Prof, up), "Height", "Moves the camera up (+) or down (-), in cm.", -30, 30, 1, "%.0f cm", 0},
    {"cam_fwd", "fwd", 0, offsetof(Prof, fwd), "Forward", "Moves the camera forward (+) or back (-), in cm.", -30, 30, 1, "%.0f cm", 0},
    {"cam_side", "side", 0, offsetof(Prof, side), "Side", "Moves the camera right (+) or left (-), in cm.", -30, 30, 1, "%.0f cm", 0},
    {"cam_tilt", nullptr, 0, offsetof(Prof, tilt), "Tilt up/down", "Points the camera up (+) or down (-).", -45, 45, 1, "%.0f deg", 0},
    {"cam_turn", nullptr, 0, offsetof(Prof, turn), "Turn left/right", "Turns the camera left (+) or right (-).", -45, 45, 1, "%.0f deg", 0},
    {"calm", "smooth", 0, offsetof(Prof, calm), "Calm motion",
     "Calms his head motion. Higher = steadier, but reacts later.", 0, 99, 100, "%.0f %%", 3},
    {"lean", nullptr, 0, offsetof(Prof, lean), "Upper body lean",
     "How much his upper body leans when you look up or down. 0 = as animated (hands stay on what he holds).", 0, 100, 100, "%.0f %%", 0},
    // 1.12.106 (user): rolls / charge attacks with Camera Normal turned his head to the view through the spin
    {"head_turn", nullptr, 6, offsetof(Prof, head), "His head",
     "Follows your look: his head turns to where you look (and, in third person, the Link tab's Past the neck).\nGame moves it: the game's animation owns his head, nothing of yours turns it (no neck twist in rolls and spins).\nWith Camera in this action: Through his eyes the game always moves it.", 0, 0, 1, nullptr, 0},
    // 1.12.121 (user): its own Neck range (< 0 stored = the base one: shown as that, not written for an action type). show 4:
    // only with You can look: Neck range
    // 1.12.155 (user: four sliders): left (file neck_left; an older file's neck_side sets both sides, see the reader)
    {"neck_left", "neck_side", 0, offsetof(Prof, nY), "Neck range left", "How far you can look to the left with Neck range. 0 = not at all.", 0, 180, 1, "%.0f deg", 4},  // 1.12.122 (user): 0..180 (was 5..120)
    {"neck_up", nullptr, 0, offsetof(Prof, nU), "Neck range up", "How far you can look up with Neck range. 0 = not at all.", 0, 90, 1, "%.0f deg", 4},  // 0..90 (was 5..90)
    {"neck_down", nullptr, 0, offsetof(Prof, nD), "Neck range down", "How far you can look down with Neck range. 0 = not at all.", 0, 90, 1, "%.0f deg", 4},
    // glides: its own start / end softness (< 0 stored = the General tab's: shown as that, not written for an action type)
    {"glide_start", nullptr, 0, offsetof(Prof, gS), "Start softness", "How slowly its glides and re-center start.", 0, 100, 100, "%.0f %%", 0},
    {"glide_end", nullptr, 0, offsetof(Prof, gE), "End softness", "How gently its glides and re-center arrive.", 0, 100, 100, "%.0f %%", 0},
    // menu v2 step 5: finer than the action type's end tick (Camera tab, Original style); never written / read for an action type
    // {"og_style", nullptr, 5, offsetof(Prof, og), "In Original style",
    //  "As action group: its tick on the Camera tab (Original style) decides.", 0, 0, 1, nullptr, 0},
    // 1.12.131 (user): replaced by a force: the game's camera while this plays, in every View; groups too
    {"game_camera", nullptr, 5, offsetof(Prof, og), "Game's camera",
     "On: the game's own camera while this plays (in every View); the mod's view comes back when it ends.", 0, 0, 1, nullptr, 0},
    // 1.12.138: who turns him in this action (kind 7); last, so no earlier field's file / mask bit moves
    {"steer", nullptr, 7, offsetof(Prof, steer), "Steering",
     "Who turns him in this action.\nAuto: you in movement, rolls, jumps, swimming; the game while he is grabbed, frozen, talking or in a cutscene.\nYou steer: your camera turn turns him.\nGame steers: his turns stay in the view, your turn only looks around.", 0, 0, 1, nullptr, 0},
    // 1.12.155 (user: four sliders): the right side; last, so no earlier field's mask bit moves
    {"neck_right", nullptr, 0, offsetof(Prof, nR), "Neck range right", "How far you can look to the right with Neck range. 0 = not at all.", 0, 180, 1, "%.0f deg", 4},
};
constexpr int PF_COUNT = sizeof PFIELDS / sizeof PFIELDS[0];
static_assert(PF_COUNT <= 32, "masks: a u32 bit per PFIELD");
constexpr int PF_NR = PF_COUNT - 1;     // 1.12.155: neck_right
constexpr int PF_STEER = PF_COUNT - 2;  // 1.12.138
constexpr int PF_OG = PF_COUNT - 3;
constexpr int PF_GS = PF_COUNT - 5, PF_GE = PF_COUNT - 4;  // glide_start / glide_end
constexpr int PF_NY = PF_COUNT - 8, PF_NU = PF_COUNT - 7, PF_ND = PF_COUNT - 6;  // 1.12.121: neck_left (was neck_side) / neck_up / neck_down
static_assert(PFIELDS[PF_OG].off == offsetof(Prof, og) && PFIELDS[PF_STEER].off == offsetof(Prof, steer) && PFIELDS[PF_NR].off == offsetof(Prof, nR), "PF_* order");
static_assert(PFIELDS[PF_NY].off == offsetof(Prof, nY) && PFIELDS[PF_ND].off == offsetof(Prof, nD) && PFIELDS[PF_GS].off == offsetof(Prof, gS), "PF_* order");
// 1.12.121: the base Neck range, deg, axis 0 sideways / 1 up / 2 down: the head turn limit within the ZL cone (as before);
// down: glued to his head the head turn limit, else the ZL cone's
float NeckBase(int ax, bool glued) {
    return ax == 0 ? fminf(g_tune.zlYaw, g_tune.headYaw) : ax == 1 ? fminf(g_tune.zlUp, g_tune.headUp) : glued ? g_tune.headDown : g_tune.zlDown;
}
float NeckDeg(float own, int ax, bool glued) { return own >= 0 ? own : NeckBase(ax, glued); }  // an entry's own (< 0: base)
// a field's value as it acts: the glide softness < 0 = the General tab's; a Neck range < 0 = the base one
[[maybe_unused]] float PfVal(int f, float v) {
    if (v >= 0) return v;
    if (f == PF_GS || f == PF_GE) return SoftOf(v, f == PF_GE);
    if (f >= PF_NY && f <= PF_ND) return NeckBase(f - PF_NY, false);
    if (f == PF_NR) return NeckBase(0, false);  // 1.12.155: right = the sideways base too
    return v;
}
const char* const PWORDS[8][3] = {{}, {"normal", "glued", "add"}, {"before", "head"}, {"free", "neck", "off"}, {"head", "body"},
    {"off", "on"}, {"view", "animation"}, {"auto", "you", "game"}};  // 1.12.131: [5] game_camera (was og_style same / ends / stays)
const char* const POLDW[8][3] = {{}, {"off", "full", "add"}, {"return", "keep"}, {"free", "neck", "lock"}, {"head", "body"}, {}, {}, {}};
// 1.12.80 (menu v2): value names. R5 (menu v3 section 7): Camera in this action / You can look words
const char* const PLABELS[8][3] = {{}, {"Steady", "Through his eyes", "Steady + some head motion"}, {"Where I looked before", "Where his head ended"},
    {"All around", "As far as his neck", "Straight ahead only"}, {"Bobs with his head", "Steady"}, {"Off", "On"} /* 1.12.131, was As action group / Ends / Keeps first person */,
    {"Follows your look", "Game moves it"} /* 1.12.152, were Turns to the view / As animated */, {"Auto", "You steer", "Game steers"}};
// why a line is greyed out (PField.show)
const char* const PSHOW_NOTE[4] = {"", "\n(Only with Camera in this action: Steady + some head motion.)", "\n(Only with Camera in this action: Through his eyes.)",
    "\n(Not with Camera in this action: Steady.)"};
// Phase B (editable action types, docs/specs/menu-v2.md Part 5): a rule's built-in group stays its KIND (all behaviour:
// aiming / Z-target / talk / cutscene / damage, CORE_GROUP_MODE, RcSit, basic / aiming never end first person); its
// action TYPE only picks the settings bucket: camera lines (g_grp), re-center lines (g_grpRc), the Original style end
// tick (g_exit bit). Types [0, HF_COUNT) are the built-ins (key HF_GROUP, name "" = the menu's label), after them the
// added ones (key "" = a free slot). Sorting (one for both Links): a move on a rule (g_ruleTy), a body state or a clip
// (Member::type), -1 = the built-in sorting; the most specific wins (clip -> state -> rule). File: [types]
constexpr int TY_MAX = 48;
static_assert(TY_MAX < 62 && HF_COUNT < TY_MAX, "g_exit: a bit per type below EXIT_ZT");
struct TypeDef { char key[24]; char name[32]; bool removed; };
TypeDef g_ty[TY_MAX];
s8 g_ruleTy[HF_RULES];
bool WordEq(const char* a, int n, const char* w);
bool TypeLive(int t) { return t >= 0 && t < TY_MAX && g_ty[t].key[0] && !g_ty[t].removed; }
int TypeOk(int t) { return TypeLive(t) ? t : static_cast<int>(HF_OTHER); }  // removed / unknown: Other (never removed)
int RuleType(int r) { return TypeOk(g_ruleTy[r] >= 0 ? g_ruleTy[r] : HF_NAMES[r].group); }
int TypeByKey(const char* k, int n) { for (int t = 0; t < TY_MAX; t++) if (g_ty[t].key[0] && WordEq(k, n, g_ty[t].key)) return t; return -1; }
// 1.10.53: every camera setting twice, [AGE_YOUNG] and [AGE_ADULT] (body size, animations and items differ); the file
// has an [age young] and an [age adult] part. Phase B: per action type
// 1.12.153 (user: action settings per camera mode): every action setting (groups, All actions, actions, states, clips:
// camera and re-center lines) once per Link and per camera mode: slot = age + 2 * view (0 first person, 1 third person).
// File: [age young_third] / [age adult_third] after the two age parts, written only when they differ from first
// person; a file without them gives third person the first person values. Item poses / shield per Link only until 1.12.160 (now per slot too)
constexpr int SLOT_N = 4;
inline int SlotOf(int age, int view) { return age + 2 * view; }
inline int ViewNow() { return TpShare() >= 0.5f ? 1 : 0; }  // the camera mode the view shows now (the glide's half way)
inline int SlotNow() { return SlotOf(g_age, ViewNow()); }
const char* const SLOT_WORD[SLOT_N] = {"young", "adult", "young_third", "adult_third"};
Prof g_grp[SLOT_N][TY_MAX];
// 1.12.113 (user): "All actions" (Actions tab, [all] in the file): defaults for every action group. A line set there counts
// for each group that keeps its built-in value of it and whose built-in value is the common one (not the per-group head
// defaults); a group's own value wins. Re-center lines: for each group without a line of its own
Prof g_all[SLOT_N]; u32 g_allMask[SLOT_N];
RcProf g_allRc[SLOT_N] = {RC_EDEF, RC_EDEF, RC_EDEF, RC_EDEF}; u8 g_allRcMask[SLOT_N];
bool g_menuDebug;  // 1.12.5: the menu's Debug tab shown (settings menu_debug)
bool g_menuAdv;    // R4 (1.12.111): the menu's Advanced rows shown (footer switch, settings menu_advanced)
bool g_viewLink = true;  // 1.12.148 (user): the menu's "Same for both views": a per-view change sets both (settings menu_link_views)
// 1.12.153: ("Apply edits to both" since then; the Actions tab too). 1.12.160 (15b): the header's Camera Mode "Apply to both"
// on every settings tab; g_ageLink its Link "Apply to both" (was the Actions tab's "Same for both Links", g_actSame;
// settings menu_same_links)
bool g_ageLink = true;
// 1.12.160 (user): each time the menu opens, its header shows what plays (camera mode, Link); set by the view update when
// the menu opens (OnView), taken by the menu's next frame
volatile bool g_menuFresh;
// R6 (1.12.118): Menu size (Start tab, settings menu_size, the main file only): the menu's scale in %, 150 = the size it
// always had. Hookshot: pixels (text 13 px x scale); Switch: the same on a screen of 1080 rows or more, less below
constexpr int MENU_SIZE_MIN = 75, MENU_SIZE_MAX = 300, MENU_SIZE_DEF = 150, MENU_SIZE_STEP = 5;
int g_menuSize = MENU_SIZE_DEF;
bool g_demo;       // 1.12.78: the Debug tab's ImGui demo window (settings menu_demo; was in hooks_hs.inc, not saved)
char g_nowAs[64], g_nowClip[64]; volatile int g_nowRule = -1;  // menu: body state + clip now
char g_heldBy[64];  // 1.12.77 (step 3): menu: the state / clip that told the held item (s.heldItem)
// 1.12.8 (menu rework phase C): re-centering per entry (group / action / body state / clip). Only the lines an entry
// sets count (rcMask bit i = RC_EF[i]); merged like the camera lines: group -> action -> state -> clip. when: 0 = while
// it plays, 1 = after it ends. The view turns to where Link faces / pitchHome, like the other situations (RcStep 5)
// kind 0 slider, 1 tick, 2 while / after; file value = stored * scale
struct RcField { const char* key; const char* label; u8 kind; float lo, hi, scale; const char* fmt; const char* help; };
// 1.12.80 (menu v2): labels and help per docs/specs/menu-v2.md; file keys unchanged
const RcField RC_EF[RE_N] = {
    {"rc_on", "Re-center", 1, 0, 1, 1, nullptr, "Turns the view back to where he faces. Unticked: also turns off its action group's re-center."},
    {"rc_when", "When", 2, 0, 1, 1, nullptr, "While it plays, or once it is over."},
    {"rc_start", "Right at the start", 1, 0, 1, 1, nullptr, "Turns as soon as it starts (after the delay)."},
    {"rc_again", "Again after looking", 1, 0, 1, 1, nullptr, "Turns back again after you looked around, once the delay is over."},
    {"rc_wait", "Delay", 0, 0, 5, 1, "%.1f s", "Seconds before the view turns (also after you looked around)."},
    {"rc_speed", "Speed", 0, 0.01f, 1, 100, "%.0f %%", "Top speed of the turn back (10 % = 120 degrees a second)."},
    {"rc_smooth", "Soft start / stop", 0, 0, 0.98f, 1, "%.2f", "How gently the turn starts and stops. 0 = full speed at once."},
    {"rc_level", "Also level up / down", 0, 0, 1, 100, "%.0f %%", "How far up / down also goes back to level. 0 = it stays."},
};
inline float* RcF(RcProf& r) { return &r.on; }
inline const float* RcF(const RcProf& r) { return &r.on; }
void RcApply(RcProf& d, const RcProf& o, u8 m) { for (int i = 0; i < RE_N; i++) if (m & (1u << i)) RcF(d)[i] = RcF(o)[i]; }
RcProf g_grpRc[SLOT_N][TY_MAX]; u8 g_grpRcMask[SLOT_N][TY_MAX];  // Phase B: per action type
struct { Prof p; u32 mask; RcProf rc; u8 rcMask; } g_act[SLOT_N][HF_RULES];  // rule overrides ([action] in the file): mask bit i = PFIELDS[i] set

// 1.10.77 (phase 10, docs/findings/item-bones.md): aiming item pose and the shield, per age; file [item <name>] /
// [shield] inside each [age] part. Item: bow (young: slingshot), hookshot / longshot, boomerang. Arm turn / tilt: both
// arms (clavicles) turned together about his chest, deg (+ left / + up); item turn: its hand's Weapon bone about its
// own X / Y / Z, deg; item shift: along them, cm. Shield: the game blends 8 guard poses by ShieldAimDirRatioLR / UD
// (ratio = angle / 50 deg, its MoveShieldLimitAngle*); we hand it our view: share of the view's angle per direction,
// limit per direction (deg, at most 50), speed deg/s (0 = at once); shift: his right arm (Clavicle_R), drawn frame, cm
// 1.12.77 (step 3): an item table: any item he holds, told apart by the clips of slots 0 / 1 (Pose_<item>* = holding it,
// <item>_* its actions; docs/findings/clips-static.tsv) or the body state. The first three are the aiming items as before
// (same ids and file words): their pose applies while aiming. The others: hand + item turn / shift while he holds it.
// Detection in table order (specific before general: the bottle's actions before the bottle, bombchu before bomb)
enum { IT_BOW, IT_HOOK, IT_BOOM, IT_BTL_DRINK, IT_BTL_CATCH, IT_BTL_OUT, IT_BTL_FILL, IT_BTL_SHOW, IT_BOTTLE, IT_STICK,
       IT_SWORD, IT_LSWORD, IT_HAMMER, IT_FISH, IT_CHU, IT_BOMB, IT_OCARINA, IT_N };
// word: file key ([item <word>]); label per age (young, adult); ages bit 1 young, 2 adult; aim: an aiming item (arms
// while aiming); clip / state: '|'-separated name prefixes
// 1.12.78 (user: Hand Right moved the shield, not the bottle): hand = the Weapon bone that carries the item, fixed per item
// (was a menu / file setting). Link is left-handed: every item of the table hangs on Weapon_L (his left hand); Weapon_R
// carries the shield (docs/findings/item-bones.md), so an item pose never edits it (ItemBone, static_assert below)
enum { HAND_L, HAND_R };
struct ItemDef { const char* word; const char* label[2]; u8 ages; bool aim; const char* clip; const char* state; u8 hand; };
constexpr ItemDef ITEMS[IT_N] = {
    {"bow", {"Slingshot", "Bow"}, 3, true, "Pose_Bow|Bow_Attack|Pose_Sling|Sling_Attack|Pose_Crouch_Sling", nullptr, HAND_L},
    {"hookshot", {nullptr, "Hookshot / Longshot"}, 2, true, "Pose_Hook|Hook_", nullptr, HAND_L},
    {"boomerang", {"Boomerang", nullptr}, 1, true, "Pose_Boomerang|Boomerang_|Pose_Crouch_Boomerang", nullptr, HAND_L},
    {"bottle_drink", {"Bottle: drinking", "Bottle: drinking"}, 3, false, "Bottle_Drink", "DemoDrinkBottle", HAND_L},
    {"bottle_catch", {"Bottle: catching", "Bottle: catching"}, 3, false, "Bottle_Catch", "BottleCatchSquat", HAND_L},
    {"bottle_out", {"Bottle: pouring / letting out", "Bottle: pouring / letting out"}, 3, false, "Bottle_Out", "DemoOutBottle", HAND_L},
    {"bottle_fill", {"Bottle: filling", "Bottle: filling"}, 3, false, "Bottle_Insert", "DemoInsertBottle|DemoGetBottleContent", HAND_L},
    {"bottle_show", {"Bottle: showing", "Bottle: showing"}, 3, false, nullptr, "EvtPoseBottle", HAND_L},
    {"bottle", {"Bottle (held)", "Bottle (held)"}, 3, false, "Pose_Bottle|Wait_Bottle|Pose_Crouch_Bottle", nullptr, HAND_L},
    {"deku_stick", {"Deku Stick", nullptr}, 1, false, "Pose_DekuStick|DekuStick_|Wait_DekuStick|Pose_Crouch_DekuStick", nullptr, HAND_L},
    {"sword", {"Kokiri Sword", "Master Sword"}, 3, false, "Pose_Sword|Pose_MasterSword|Sword_|Wait_Sword|Pose_Crouch_Sword", nullptr, HAND_L},
    {"biggoron", {nullptr, "Giant's Knife / Biggoron's Sword"}, 2, false, "Pose_LSword|LSword_|Wait_LSword", nullptr, HAND_L},
    {"hammer", {nullptr, "Megaton Hammer"}, 2, false, "Pose_Hammer|Hammer_|Wait_Hammer", nullptr, HAND_L},
    {"fishing_rod", {"Fishing rod", "Fishing rod"}, 3, false, "Pose_Fishing|Fishing_|Wait_Fishing|Pose_Crouch_Fishing", nullptr, HAND_L},
    {"bombchu", {"Bombchu", "Bombchu"}, 3, false, "Pose_BombChu", nullptr, HAND_L},
    {"bomb", {"Bomb", "Bomb"}, 3, false, "Pose_Bomb", nullptr, HAND_L},
    {"ocarina", {"Ocarina", "Ocarina"}, 3, false, "Ocarina_", "Ocarina_|DemoOcarina", HAND_L},
};
constexpr bool NoItemOnShieldHand() { for (const ItemDef& d : ITEMS) if (d.hand != HAND_L) return false; return true; }
static_assert(NoItemOnShieldHand(), "1.12.78: Weapon_R carries the shield: no item pose may edit it");
constexpr float SHIELD_RANGE = 50.f;
// 1.12.78: hand is no longer used (ITEMS[].hand); an old file's 'hand' line is still read into it, harmlessly
struct ItemPose { float armYaw, armPitch, rx, ry, rz, tx, ty, tz, hand, upYaw, upPitch, foreYaw, forePitch; };  // 1.12.187: + the holding arm (upper arm / forearm)
struct ShieldSet { float shareX, shareUp, shareDown, limL, limR, limUp, limDown, speed, up, fwd, side; };
constexpr ItemPose ITEM_DEF = {0, 0, 0, 0, 0, 0, 0, 0, 0};
constexpr ShieldSet SHIELD_DEF = {1, 1, 1, 50, 50, 50, 50, 0, 0, 0, 0};
// 1.12.160 (15b, user: the Items tab per camera mode too): per slot = Link age + 2 * camera mode (was per Link)
ItemPose g_item[SLOT_N][IT_N];
bool g_itemOn[SLOT_N][IT_N];  // 1.12.77 (step 3): a non-aiming item's entry is listed (Add / its file section); aiming items always
ShieldSet g_shield[SLOT_N];
void DefaultPoses() {
    for (int a = 0; a < SLOT_N; a++) {
        for (auto& p : g_item[a]) p = ITEM_DEF;
        for (auto& o : g_itemOn[a]) o = false;  // 1.12.77 (step 3)
        g_shield[a] = SHIELD_DEF;
    }
}
// 1.12.160: item i / the shield the same in slots a and b (an item not listed in either: the same)
bool ItemSlotSame(int a, int b, int i) {
    if (!ITEMS[i].aim && !g_itemOn[a][i] && !g_itemOn[b][i]) return true;
    return g_itemOn[a][i] == g_itemOn[b][i] && !__builtin_memcmp(&g_item[a][i], &g_item[b][i], sizeof(ItemPose));
}
bool ShieldSlotSame(int a, int b) { return !__builtin_memcmp(&g_shield[a], &g_shield[b], sizeof(ShieldSet)); }
bool PoseSame(int a, int b) {
    for (int i = 0; i < IT_N; i++) if (!ItemSlotSame(a, b, i)) return false;
    return ShieldSlotSame(a, b);
}
// 1.12.77 (step 3): a name starts with one of the '|'-separated prefixes
bool PreAny(const char* n, const char* list) {
    if (!n || !n[0] || !list) return false;
    for (const char* p = list; *p;) {
        int i = 0;
        while (p[i] && p[i] != '|' && n[i] == p[i]) i++;
        if (!p[i] || p[i] == '|') return true;
        while (*p && *p != '|') p++;
        if (*p) p++;
    }
    return false;
}
// the item in his hand (-1 none): the first entry of age a whose state or clip prefix matches; *by = the name that told it
int HeldItem(int a, const char* as, const char* c0, const char* c1, const char** by) {
    for (int i = 0; i < IT_N; i++) {
        const ItemDef& d = ITEMS[i];
        if (!(d.ages >> a & 1)) continue;
        const char* hit = PreAny(as, d.state) ? as : PreAny(c0, d.clip) ? c0 : PreAny(c1, d.clip) ? c1 : nullptr;
        if (hit) { if (by) *by = hit; return i; }
    }
    return -1;
}
[[maybe_unused]] const char* ItemLabel(int i, int a) { return ITEMS[i].label[a] ? ITEMS[i].label[a] : ITEMS[i].label[1 - a]; }
// file keys: value in the file = stored * scale
struct PoseKey { const char* key; u16 off; float lo, hi, scale; };
constexpr PoseKey ITEM_KEYS[] = {
    {"arm_turn", offsetof(ItemPose, armYaw), -90, 90, 1}, {"arm_tilt", offsetof(ItemPose, armPitch), -90, 90, 1},
    {"item_turn_x", offsetof(ItemPose, rx), -180, 180, 1}, {"item_turn_y", offsetof(ItemPose, ry), -180, 180, 1},
    {"item_turn_z", offsetof(ItemPose, rz), -180, 180, 1}, {"item_shift_x", offsetof(ItemPose, tx), -30, 30, 1},
    {"item_shift_y", offsetof(ItemPose, ty), -30, 30, 1}, {"item_shift_z", offsetof(ItemPose, tz), -30, 30, 1},
    {"hand", offsetof(ItemPose, hand), 0, 1, 1},
    // 1.12.187 (aiming items only, written when not 0): the holding arm, turned at the shoulder / elbow
    {"upper_arm_turn", offsetof(ItemPose, upYaw), -150, 150, 1}, {"upper_arm_tilt", offsetof(ItemPose, upPitch), -150, 150, 1},
    {"forearm_turn", offsetof(ItemPose, foreYaw), -150, 150, 1}, {"forearm_tilt", offsetof(ItemPose, forePitch), -150, 150, 1},
};
constexpr int ITEM_KEYS_ARM = 4;  // the last 4 of ITEM_KEYS
constexpr PoseKey SHIELD_KEYS[] = {
    {"follow_x", offsetof(ShieldSet, shareX), 0, 200, 100}, {"follow_up", offsetof(ShieldSet, shareUp), 0, 200, 100},
    {"follow_down", offsetof(ShieldSet, shareDown), 0, 200, 100}, {"limit_left", offsetof(ShieldSet, limL), 0, 50, 1},
    {"limit_right", offsetof(ShieldSet, limR), 0, 50, 1}, {"limit_up", offsetof(ShieldSet, limUp), 0, 50, 1},
    {"limit_down", offsetof(ShieldSet, limDown), 0, 50, 1}, {"speed", offsetof(ShieldSet, speed), 0, 1000, 1},
    {"shift_up", offsetof(ShieldSet, up), -30, 30, 1}, {"shift_fwd", offsetof(ShieldSet, fwd), -30, 30, 1},
    {"shift_side", offsetof(ShieldSet, side), -30, 30, 1},
};

// 1.10.51: named overrides below the group: a body state (exact name) or a clip slot 0 plays. Members are listed in the
// menu under their group: seeded from the catalogue (src/catalogue.inc, docs/findings/clips.md), extended by what plays
// and by the file. Lookup: group -> rule ([action]) -> state -> clip, each only for the fields it sets
enum { K_STATE, K_CLIP };
// 1.12.76 (user): ages = the Link ages a cutscene (HF_CUT) member belongs to (bit 1 young, 2 adult; 0 = not known yet)
// Phase B: type = its move (-1 none); rule = the rule it sits under by default (-1 none); pi = its parent state's member (MemParent)
struct Member { char name[56]; char parent[56]; u8 kind; s8 group; u8 ages; u32 mask[SLOT_N]; Prof p[SLOT_N]; RcProf rc[SLOT_N]; u8 rcMask[SLOT_N]; s8 type; s16 rule, pi; };  // [slot] (1.12.153: was [age])
constexpr int MEMBERS_MAX = 2048;  // 1.12.13: 1024 -> 2048 (cutscene / other states join too)
//  // 1.12.2: 512 -> 1024 (catalogue pass: 405 seeded, ~290 before; what plays joins too)
Member g_mem[MEMBERS_MAX];
volatile int g_memN;
struct CatPair { const char* state; const char* clip; };
constexpr CatPair CATALOGUE[] = {
#include "catalogue.inc"
};
// 1.12.73 (user: cutscenes listed from the start) Link's cutscene body states and clips (tools/gen_cutscenes.py). Not in
// CATALOGUE on purpose: CutsceneState = "not in CATALOGUE" must keep treating them as cutscenes. Seeded as HF_CUT below.
// Members seeded: catalogue ~405 + 253 states + 272 clips = ~930 of MEMBERS_MAX 2048, the rest is for what plays.
// 1.12.75 (user): + the cutscene file (ASB) of each pair, for the Animations tab's Browse (a state name in several files:
// one entry per file here, one member as before)
struct CutPair { const char* state; const char* clip; const char* file; u8 ages; };
constexpr CutPair CUTSCENES[] = {
#include "cutscenes.inc"
};

bool StrEq(const char* a, const char* b) { int i = 0; while (a[i] && a[i] == b[i]) i++; return a[i] == b[i]; }
void StrCopy(char* d, const char* s, int cap) { int i = 0; for (; s && s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
// 1.12.2: a body state that is none of Link's own (Player_*.root.asb, every state has a CATALOGUE entry) comes from a
// cutscene ASB (C01-Player_Child-A-0, AS-C07-..., Adult_C01, Ocarina_St, ...: clips-static.md); cached per name
bool CutsceneState(const char* as) {
    static char last[64];
    static bool cut;
    if (!as || !as[0]) return false;
    if (StrEq(last, as)) return cut;
    bool known = false;
    for (const CatPair& c : CATALOGUE) if (StrEq(c.state, as)) { known = true; break; }
    StrCopy(last, as, sizeof last);
    cut = !known;
    return cut;
}
int MemberFind(u8 kind, const char* name) {
    int n = g_memN;
    for (int i = 0; i < n; i++) if (g_mem[i].kind == kind && StrEq(g_mem[i].name, name)) return i;
    return -1;
}
int HfGroup(const char* as, const char* clip = nullptr);
int RuleOf(const char* as, const char* clip);
// Phase B: the rule a member sits under by default (its sorting follows that rule's), -1 none
s16 MemberRule(const Member& m) {
    if (m.group < 0) return -1;
    int r = m.kind == K_STATE ? RuleOf(m.name, nullptr) : m.parent[0] ? RuleOf(m.parent, m.name) : -1;
    return static_cast<s16>(r >= 0 && HF_NAMES[r].group == m.group ? r : -1);
}
// find or add; group of a state from its rule; a clip takes its parent state's group when known
int MemberGet(u8 kind, const char* name, const char* parent, int group) {
    if (!name || !name[0]) return -1;
    int i = MemberFind(kind, name);
    if (i < 0) {
        if (g_memN >= MEMBERS_MAX) return -1;
        i = g_memN;
        Member& m = g_mem[i];
        StrCopy(m.name, name, sizeof m.name); StrCopy(m.parent, parent, sizeof m.parent);
        m.kind = kind; m.ages = 0; for (int a = 0; a < SLOT_N; a++) { m.mask[a] = 0; m.rcMask[a] = 0; } m.group = static_cast<s8>(group);
        m.type = -1; m.pi = -1; m.rule = MemberRule(m);  // Phase B
        if (kind == K_STATE) for (int j = 0; j < i; j++) if (g_mem[j].pi == -2) g_mem[j].pi = -1;  // Phase B: look for parents again
        g_memN = i + 1;
    } else if (g_mem[i].group < 0 && group >= 0) {
        g_mem[i].group = static_cast<s8>(group);
        if (parent && !g_mem[i].parent[0]) StrCopy(g_mem[i].parent, parent, sizeof g_mem[i].parent);
        g_mem[i].rule = MemberRule(g_mem[i]);  // Phase B
    }
    return i;
}
// Phase B: a clip's parent state member, -1 none (cached; -2 = not there, looked for again when a state joins)
int MemParent(int i) {
    Member& m = g_mem[i];
    if (m.pi == -1 && m.kind == K_CLIP && m.parent[0]) { int f = MemberFind(K_STATE, m.parent); m.pi = static_cast<s16>(f >= 0 ? f : -2); }
    return m.pi >= 0 ? m.pi : -1;
}
// Phase B: a member's action type in the lists (menu, file): its move, else (a clip) its parent state's move, else its
// rule's type, else its group's; -1: not placed yet. Same chain as TypePick, with the member's own rule / parent
int MemType(int i) {
    const Member& m = g_mem[i];
    if (m.type >= 0) return TypeOk(m.type);
    if (m.kind == K_CLIP) { int p = MemParent(i); if (p >= 0 && g_mem[p].group == m.group && g_mem[p].type >= 0) return TypeOk(g_mem[p].type); }
    if (m.rule >= 0) return RuleType(m.rule);
    return m.group >= 0 ? TypeOk(m.group) : -1;
}

// 1.12.79 (user): plain defaults: every group starts from the same plain Prof (Camera Normal, Look limit Free, Camera sits
// at the head, no offsets, lean 100 %, exit = return); the user tunes the groups himself. g stays for the callers
Prof DefaultProf(int g) {
    Prof p{1, 1, 1, 0, 0.15f, 0.4f, 0, 0, 0, 0.5f, 0, 0, 1, M_OFF, X_RETURN, L_FREE, E_HEAD, OG_MOD};
    // 1.12.106 (user): fast whole-body actions keep the animation's own head
    p.head = g == HF_ROLL || g == HF_SPIN || g == HF_SLASH || g == HF_DAMAGE || g == HF_JUMP || g == HF_CLIMB || g == HF_SWIM ? HT_ANIM : HT_VIEW;
    // GameBanana feedback 2026-12-06 ("leave the cinematic scenes vanilla"): cutscenes play on the game's own camera by
    // default (Game's camera on; Animations > Cutscenes turns it off: the file then says game_camera = off)
    if (g == HF_CUT) p.og = OG_GAME;
    return p;
}
// 1.12.113: group t's lines as they act: its own, else All actions' where that applies (see g_all)
Prof GroupProf(int a, int t) {
    Prof p = g_grp[a][t];
    u32 m = g_allMask[a];  // 1.12.131: Game's camera too (was & ~(1u << PF_OG))
    if (!m || t < 0) return p;
    Prof d = DefaultProf(t), base = DefaultProf(HF_OTHER);
    auto same = [](const Prof& x, const Prof& y, int f) {
        return !__builtin_memcmp(reinterpret_cast<const u8*>(&x) + PFIELDS[f].off, reinterpret_cast<const u8*>(&y) + PFIELDS[f].off, PFIELDS[f].kind ? 1 : 4);
    };
    for (int f = 0; f < PF_COUNT; f++)
        if ((m >> f & 1) && same(p, d, f) && same(d, base, f)) __builtin_memcpy(reinterpret_cast<u8*>(&p) + PFIELDS[f].off, reinterpret_cast<const u8*>(&g_all[a]) + PFIELDS[f].off, PFIELDS[f].kind ? 1 : 4);
    return p;
}
// the All actions re-center lines group t takes (those it has none of its own)
u8 AllRcFor(int a, int t) { return static_cast<u8>(g_allRcMask[a] & ~g_grpRcMask[a][t]); }
// 1.12.76 (step 2): the Re-center tab's situations as their groups' re-center lines. When the situation re-centers by
// itself: 0 = while it plays (Z-target, talk: the look core's Target / Talk modes), 1 = after it ends (aiming: the aim
// ended; damage: he got up from a ragdoll / big hit, DamageL* / SlippingDown), -1 = no situation (the entry lines only)
int RcSit(int g) { return g == HF_ZT || g == HF_TALK ? 0 : g == HF_AIM || g == HF_DAMAGE ? 1 : -1; }
// R3 (1.12.110): the situations' re-center values of files older than 1.12.76 (were struct Tune fields; keys: OLD_RC,
// registry.inc). Only the old-file migration reads them (GroupRcDef); they keep what the last old file set
struct OldRc {
    float focusEase = 0.10f, focusDelay = 1.0f, focusSmooth = 0.0f, focusLevel = 1.0f, focusStart = 1.0f, focusAgain = 1.0f, rcFocusOn = 1.0f;
    float talkWait = 1.0f, talkSpeed = 0.10f, talkSmooth = 0.0f, talkLevel = 1.0f, talkStart = 1.0f, talkAgain = 0.0f, rcTalkOn = 1.0f;
    float aimStart = 1.0f, aimAgain = 0.0f, aimRcWait = 0.5f, aimRcSpeed = 0.0f, aimRcSmooth = 0.5f, aimRcLevel = 1.0f, rcAimOn = 1.0f;
    float ragOn = 1.0f, ragStart = 1.0f, ragAgain = 0.0f, ragWait = 0.3f, ragSpeed = 0.10f, ragSmooth = 0.3f, ragLevel = 1.0f;
} g_oldRc;
// the group's lines from an old file's values t
u8 GroupRcDef(int g, const OldRc& t, RcProf& r) {
    auto on = [](float v) { return v != 0 ? 1.f : 0.f; };
    auto sm = [](float v) { return fminf(fmaxf(v, 0.f), 0.98f); };
    auto sp = [](float v) { return fminf(fmaxf(v, 0.01f), 1.f); };
    r = RC_EDEF;
    switch (g) {
        case HF_ZT: r = RcProf{on(t.rcFocusOn), 0, on(t.focusStart), on(t.focusAgain), t.focusDelay, sp(t.focusEase), sm(t.focusSmooth), t.focusLevel}; break;
        case HF_TALK: r = RcProf{on(t.rcTalkOn), 0, on(t.talkStart), on(t.talkAgain), t.talkWait, sp(t.talkSpeed), sm(t.talkSmooth), t.talkLevel}; break;
        // after aiming: speed 0 was 'off' (the default): off here, the speed as a usable start value
        case HF_AIM: r = RcProf{t.rcAimOn != 0 && t.aimRcSpeed > 0 ? 1.f : 0.f, 1, on(t.aimStart), on(t.aimAgain), t.aimRcWait,
                                t.aimRcSpeed > 0 ? sp(t.aimRcSpeed) : RC_EDEF.speed, sm(t.aimRcSmooth), t.aimRcLevel}; break;
        case HF_DAMAGE: r = RcProf{on(t.ragOn), 1, on(t.ragStart), on(t.ragAgain), t.ragWait, sp(t.ragSpeed), sm(t.ragSmooth), t.ragLevel}; break;
        default: return 0;
    }
    r.wait = fminf(fmaxf(r.wait, 0.f), 5.f); r.level = fminf(fmaxf(r.level, 0.f), 1.f);
    return static_cast<u8>((1u << RE_N) - 1);
}
// 1.12.79 (user): plain defaults: no group re-centers by default (RC_EDEF with on = 0); the Tune values only migrate from a file
u8 GroupRcDefault(int g, RcProf& r) {
    if (RcSit(g) < 0) { r = RC_EDEF; return 0; }
    r = RC_EDEF; r.on = 0;
    return static_cast<u8>((1u << RE_N) - 1);
}
void GroupRcReset(int a, int g) { g_grpRcMask[a][g] = GroupRcDefault(g, g_grpRc[a][g]); }
// Phase B: the action type a situation of kind g (Z-target, talk, aiming, damage, shield) reads its lines from: the type
// its built-in rule sits in (aiming: the aim rule in use, else the first)
int SitType(int g) {
    int r = g == HF_AIM && s.aimRule >= 0 ? s.aimRule : -1;
    for (int k = 0; r < 0 && k < HF_RULES; k++) if (HF_NAMES[k].group == g && !HF_NAMES[k].ranged) r = k;
    return r >= 0 ? RuleType(r) : TypeOk(g);
}
// the situation's own lines alone (no action / state / clip). Phase B: of the type its rule sits in; a type without a
// Re-center line (an added one) does not re-center (the built-in situations always have every line)
RcProf GroupRc(int g, int a = SlotNow()) {  // 1.12.153: a = slot
    int t = SitType(g); RcProf r = RC_EDEF; r.on = 0; RcApply(r, g_grpRc[a][t], g_grpRcMask[a][t]);
    RcApply(r, g_allRc[a], AllRcFor(a, t));  // 1.12.113 All actions
    Prof gp = GroupProf(a, t);
    r.gS = gp.gS; r.gE = gp.gE;  // its action type's glide softness
    return r;
}
