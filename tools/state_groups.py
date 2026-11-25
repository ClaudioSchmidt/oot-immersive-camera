"""Camera group of every body state (A15 catalogue pass, 2026-11-18) -> docs/findings/state-groups.md.

The classification below (PLAN) is the judgement per state; the script checks it against the code: HF_NAMES and
HeldState() in src/main.cpp (first match wins, as HfGroup / HeldState there) and the 469 states with clips in
docs/findings/clips-static.tsv (+ MaskEquip / MaskUnequip, no clip). States not in PLAN keep their existing rule.
Prints mismatches (planned group / held vs what the code does) and exits 1 if there are any.
  python tools/state_groups.py
"""
import collections
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent

# state or prefix* -> (group or "none", held: True / False / None = unchanged, confidence, why)
# group words as HF_GROUP in main.cpp; "none" = no rule (our camera); "slot" = not a slot-0 state (never matched)
H, M, L = "high", "medium", "low"
PLAN = {
    # --- known bugs ---
    "WeaponEquip*": ("(existing)", True, M, "sword draw bug: the stick turned his drawn body while the game held his facing for the draw, so body and sword drifted apart. Held now (the game owns his facing; drawn body eases back onto it). Not held while the clip is a `*_Run` draw (bombs / items drawn on the run): the walk follow stays there. Groups unchanged (slash, hammer, bottle)"),
    "WeaponEmpty*": ("slash", True, M, "`Equip_On_Sword_Empty`: the draw gesture with no sword; same as the sword draw (held)"),
    # --- slash / spin ---
    "ChargeAttackReverse": ("spin", None, H, "the spin attack from the right (`Sword_Attack_Charge_*From_R`); as-names lists it with ChargeAttack"),
    "CutAfterLand": ("spin", None, M, "landing of a jump attack (`*_Attack_Jump_Land`, hammer / stick / long sword): like CutJumpLand"),
    "ChargeWait": ("slash", None, M, "holding B between hits / charging (`Sword_Charge_Wait_*`, `*_Pre` clips); the combo's own state"),
    "ChargeMove": ("slash", None, M, "walking while charging (`Sword_Charge_*_Move_*`)"),
    "CutAfterJumpSt": ("slash", None, L, "slash out of a side hop / back flip (`Sword_Attack_SideStepB_*`); its clips also hold BackFlip / SideStep, roll would be the other choice"),
    "CutReverse": ("slash", None, H, "sword / hammer rebound off a wall (`*_Rebound`)"),
    "CutReverseQuick": ("slash", None, H, "quick rebound (`Sword_Rebound_Quick`)"),
    "StepCut": ("slash", None, H, "step slash (`*_Attack_Left1 / Right1_AdvanceZero`)"),
    "StepCutApproach": ("slash", None, H, "approach slash (`Sword_Attack_StepApproach_*`)"),
    "SwordStopped": ("slash", None, H, "stab stopped by a wall (`Sword_Attack_Stab_Stopped_*`)"),
    # --- damage ---
    "Burning": ("damage", None, H, "`Damage_Burning`"),
    "Freeze": ("damage", None, H, "frozen (`Damage_S/M_*` clips)"),
    "FreezeBreak": ("damage", None, H, "breaking out of the ice"),
    "Knockback": ("damage", None, H, "`Knockback*`"),
    "LandDamage": ("damage", None, M, "fall damage on landing (`Damage_Land`)"),
    "LandDamageStand": ("damage", None, M, "getting up after fall damage; like DamageLStand"),
    "Paralysis": ("damage", None, H, "electric / stun (`Paralysis_St_*`)"),
    "Eaten": ("damage", None, H, "swallowed by a Like Like (`Eaten_F / B`)"),
    "Grab": ("damage", None, M, "grabbed (`Grab_Air_*`: ReDead / Dead Hand hold)"),
    "GrabAway": ("damage", None, M, "carried off (`Grab_Head_Air`: Wallmaster)"),
    "GrabEd": ("damage", None, M, "released from a grab"),
    "GuardBreak": ("damage", None, M, "shield broken through (`Guard_Break*`): a knockback; stays held (Guard*)"),
    "GuardBreakNayru": ("damage", None, M, "Nayru's Love broken; as GuardBreak"),
    "HorseDamage": ("damage", True, M, "hit on the horse; held like every horse state"),
    "Dead": ("damage", True, M, "death (`Die*`): the view follows his head down; held (he can't move)"),
    "DeadRagdoll": ("damage", True, M, "death as ragdoll"),
    "LandDead": ("damage", True, M, "death on landing"),
    "LavaDead": ("damage", True, M, "death in lava"),
    "SandDead": ("damage", True, M, "death in quicksand"),
    "UnderwaterDead": ("damage", True, M, "drowned"),
    "WhirlpoolDead": ("damage", True, M, "death in a whirlpool"),
    "HorseDead": ("damage", True, M, "death on the horse"),
    # --- roll ---
    "WallHit": ("roll", None, M, "bonk after rolling into a wall (`Wall_Hit*`; logged right after Rolling): the roll's head follow carries on"),
    # --- chest / item get ---
    "DemoOpenBoxFront_Mini": ("chest", None, H, "small chest, young (`Demo_Front_OpenTreasureBox_Child_*`)"),
    "DemoOpenBoxWithKick_Mini": ("chest", None, H, "small chest kicked open (`Demo_Get_Kick_TreasureBox_Child_*`)"),
    "DemoShopEd": ("chest", None, L, "end of a shop purchase (`Demo_Shop_Ed`): shows the bought item"),
    "DemoShield-Ed": ("chest", None, L, "`Shield_Ed` in a demo (shield shown / put away after getting it?)"),
    "EvtFishingCatch": ("chest", None, L, "holding up the caught fish, like an item get (`Evt_Fishing_Catch_*`)"),
    "EvtFishingKeep": ("chest", None, L, "keeping the fish"),
    "EvtFishingRelease": ("chest", None, L, "letting the fish go"),
    # --- bottle ---
    "DemoReadLetter": ("bottle", None, M, "Ruto's letter out of the bottle (`Dm_SY_LetterBottle`)"),
    "DemoReadLetter-Ed": ("bottle", None, M, "end of it"),
    # --- lift (objects) ---
    "GrabMovableObj": ("lift", True, M, "grabbing a block (`Movable_St*`): the game holds his facing to the block, so held"),
    "PrePushWait": ("lift", True, M, "standing at a block"),
    "Push": ("lift", True, M, "pushing a block: held so the stick doesn't twist his drawn body off the block"),
    "Pull": ("lift", True, M, "pulling a block"),
    # --- jump ---
    "JumpNearCriff": ("jump", None, H, "auto jump at a ledge (`Jump_NearCliff`)"),
    "JumpSand": ("jump", None, H, "jump in sand (`Jump_Sand`, `Jump_Run_*`)"),
    "JumpStagger": ("jump", None, M, "`Jump_Stagger`"),
    "EvtJumpOut": ("jump", None, M, "event jump (`Jump*` clips); stays held / Evt"),
    "WallOff": ("jump", None, M, "dropping off a wall / ladder end (`Fall_*`, `Land`, `Ladder_Down_Ed_*`)"),
    "FallSpiderWeb": ("jump", None, H, "falling through a web (`Fall_Web`)"),
    "LandSpiderWeb": ("jump", None, H, "landing on a web (`Land_Web*`)"),
    "Slide": ("jump", True, L, "sliding down a steep slope (`Slide_St_*`): the game moves him, so held; mode off like jump. Roll (glued) was the other choice"),
    "SlideLand": ("jump", True, L, "end of the slope slide"),
    "ParasailGlide": ("jump", None, L, "`Float_*` clips; probably unused in OoT (a template leftover)"),
    # --- swim ---
    "WaterDiveJump": ("swim", None, M, "young dive jump into water (`WaterDive_Jump / Fall`); jump was the other choice"),
    "StepSwitchWater": ("swim", None, H, "pressing a switch under water (`StepSwitch_Dive*`)"),
    "EvtSwimTurn": ("swim", None, M, "event turn while swimming (`Evt_Swim_Turn_*`); stays held / Evt"),
    # --- climb ---
    "ClamberJump": ("climb", True, M, "jump up onto a ledge (`Jump_Clamber*`): like HandClamber (climb, held)"),
    "GroundDownToWall": ("climb", True, H, "from the ground onto a wall going down (`Wall_Climb_Down_St`): like ClimbSt"),
    # --- idle ---
    "EvtStretch": ("idle", None, M, "wake-up stretch at the start (`Evt_Wakeup_Stretch`): an idle-like body motion; stays held / Evt"),
    # --- basic movement ---
    "Turn": ("basic", None, H, "turn on the spot (`Move_*_St_*` turn starts): part of walking"),
    "MoveIceEd": ("basic", None, H, "stopping on ice / hover boots (`Hover_Move_*_Ed`): like Brake"),
    "WaitAgainst": ("basic", None, H, "standing against wind / under water (`Wait_Against`, `Wait_Underwater`): like Wait"),
    "WaitUnbalanced": ("basic", None, H, "wobbling at a ledge (`Wait_Unbalanced*`): like Wait"),
    "WaitUnsteady": ("basic", None, H, "unsteady stand (`*_Caution` stops): like Wait"),
    "HoverBounceUp": ("basic", None, M, "hover boots bounce (`Hover_Move_BounceUp_*`)"),
    "StepSwitch": ("basic", None, M, "stepping on a floor switch (`StepSwitch`)"),
    "ResistPressure": ("basic", None, L, "leaning against a push (wind / fan, `ResistPressure*`); damage (glued) was the other choice"),
    "ItemEmpty": ("basic", None, L, "empty-handed gesture (`Empty_*`: item with no ammo?); basic so it never ends first person in Original style"),
    "BootsChange": ("basic", True, M, "iron / hover boots on or off (`Boots_Change`): standing, the game holds him"),
    "EvtSlowMove": ("basic", None, M, "slow walk in an event (`Heavy_Move_Walk_Underwater*`); stays held / Evt"),
    "EvtUnbalance": ("basic", None, M, "`Cliff_Slip` in an event; stays held / Evt"),
    "EvtUnsteady": ("basic", None, M, "`Wait_Unsteady` in an event; stays held / Evt"),
    "FishingWait": ("basic", True, L, "fishing, rod out (`Fishing_ReelIn_* / Wait_*`): the stick works the lure, so held"),
    "FishingCharge": ("basic", None, L, "winding up the cast: not held, his facing follows the view so you aim the cast by looking"),
    "FishingShoot": ("basic", None, L, "the cast"),
    "FishingChangeLure": ("basic", None, L, "changing the lure"),
    # horse (adult): no horse group; basic = our camera, held = the horse owns his facing (no drawn body turn on it)
    "Horse*": ("basic", True, M, "on the horse (gears, jumps, turns, waits): the horse owns his facing; a horse group would be the clean answer"),
    "RideOnDirectHorse": ("basic", True, M, "mounting (`HorseRideOn*`)"),
    "RideonAboveHorse": ("basic", True, M, "mounting from above"),
    "RideonRunHorse": ("basic", True, M, "mounting a running horse"),
    "RideonWaitHorse": ("basic", True, M, "mounting a standing horse"),
    "DismountHorse": ("basic", True, M, "getting off"),
    "BootsChangeForRide": ("basic", True, M, "boots change on the horse"),
    "AimHorse*": ("basic", True, L, "bow on the horse, lower body (`Horse_Bow_Draw_Lower_*`); the upper body plays Bow*Upper. Aiming would add the bow camera offset but its item pose code would pick the hookshot (not a Bow* state)"),
    "EvtHorseWait": ("basic", None, M, "standing horse in an event; stays held / Evt"),
    # --- deliberate none ---
    "Crouch": ("shield", None, H, "crawlspace stop: the crawl camera (s.crawl, A10) handles it"),
    "CrouchLockOnMove": ("shield", None, H, "crawling: crawl camera"),
    "CrouchLockOnMoveEnd": ("shield", None, H, "crawl exit: crawl camera"),
    "CrouchGuard": ("shield", None, H, "crouch with the shield (young): shield code (s.guard)"),
    "CrouchGuardFailHit": ("shield", None, M, "hit while crouch-guarding: the shield stays up, our view stays"),
    "GuardBeam": ("shield", None, H, "mirror shield against a beam: shield code"),
    "GuardBeamHit": ("shield", None, H, "beam hitting the mirror shield"),
    "GuardFailHit": ("shield", None, M, "pushed back while guarding: shield stays up"),
    "GuardNayru": ("shield", None, M, "Nayru's Love blocking a hit"),
    "DemoWaitHalf": ("other", None, M, "cutscene wait: held, cutscene camera"),
    "DemoWaitQuarter": ("other", None, M, "cutscene wait"),
    "DemoWait_FooIKOff": ("other", None, M, "cutscene wait (`Nml_Wait`)"),
    "EvtBeansPlant": ("talk", None, M, "planting beans: event (held, A9 focus)"),
    "EvtCaution": ("talk", None, H, "event: held, A9 focus"),
    "EvtEquipOnShield": ("talk", None, M, "event equip: held"),
    "EvtEscaped": ("talk", None, M, "event"), "EvtFlinch": ("talk", None, M, "event"), "EvtFlinchLong": ("talk", None, M, "event"),
    "EvtLookAround": ("talk", None, M, "event look-around: focus"),
    "EvtLookAroundAttention": ("talk", None, M, "event"), "EvtLookAroundAttentionUnder": ("talk", None, M, "event"),
    "EvtNotice": ("talk", None, M, "event"), "EvtSurprise": ("talk", None, M, "event"), "EvtSurpriseS": ("talk", None, M, "event"),
    "EvtSandStorm": ("talk", None, M, "event"), "EvtStepBack": ("talk", None, H, "sign / check step back: focus"),
    "EvtTalk*": ("talk", None, H, "talking: A9 focus, held, Original-style exit via Evt"),
    "EvtTurn*": ("talk", None, H, "event turn: focus, held"),
    "EvtWait": ("talk", None, H, "event wait: focus, held"),
    "LockOn*": ("ztarget", None, H, "Z-target: A9 focus, held; with a ranged item out the ranged-only rule makes it the last aiming rule (unchanged)"),
}
SLOT = [("Voice", "slot 6 (Mouth): voice clips"), ("Face", "slot 4 (Face)"), ("CommonUpper", "slot 1 (Upper)"),
        ("Mask", "slots 7 / 8 (mask)")]


def code_rules():
    t = (ROOT / "src/rules.inc").read_text(encoding="utf-8")  # 1.12.109: main.cpp split by subject
    body = re.search(r"constexpr HfName HF_NAMES\[\] = \{(.*?)\n\};", t, re.S).group(1)
    groups = re.search(r"const char\* const HF_GROUP\[HF_COUNT\] = \{(.*?)\};", t, re.S).group(1)
    words = re.findall(r'"([^"]+)"', groups)
    enum = re.sub(r"//[^\n]*", "", re.search(r"enum \{ (HF_ROLL.*?)HF_COUNT \};", t, re.S).group(1))
    names = [n.strip() for n in enum.replace("\n", " ").split(",") if n.strip()]
    gw = dict(zip(names, words))
    rules = [(m.group(1), m.group(2) == "true", gw[m.group(3)], m.group(4), m.group(5) == "true")
             for m in re.finditer(r'\{"([^"]+)", (true|false), (HF_\w+)(?:, (?:"([^"]+)"|nullptr))?(?:, (true|false))?\}', body)]
    held = re.search(r"bool HeldState.*?PRE\[\] = \{(.*?)\};", t, re.S).group(1)
    return rules, re.findall(r'"([^"]+)"', held)


def group_of(rules, st):  # HfGroup(as, nullptr): clip rules and ranged rules skipped
    for n, ex, g, clip, ranged in rules:
        if ranged or clip:
            continue
        if st == n or (not ex and st.startswith(n)):
            return g
    # 1.12.13: the catch-all rules ("": cutscene / other); these states are all in the catalogue, so never cutscene
    if not (st.startswith(("Face", "Voice", "Mask")) or st.endswith("Upper")):
        return "other"
    return "none"


def plan_of(st):
    if st in PLAN:
        return PLAN[st]
    best = None
    for k, v in PLAN.items():
        if k.endswith("*") and st.startswith(k[:-1]) and (best is None or len(k) > len(best[0])):
            best = (k, v)
    return best[1] if best else None


def main():
    rules, heldpre = code_rules()
    states = collections.OrderedDict()
    for line in (ROOT / "docs/findings/clips-static.tsv").read_text(encoding="utf-8").splitlines()[1:]:
        src, st, clip, age = line.split("\t")
        if src == "Player":
            states.setdefault(st, []).append((clip, age))
    states["MaskEquip"] = []
    states["MaskUnequip"] = []
    rows, bad = [], []
    for st, cl in states.items():
        g = group_of(rules, st)
        held = any(st.startswith(p) for p in heldpre)
        ages = "/".join(sorted({a for _, a in cl if a != "-"})) or "-"
        slot = next((w for p, w in SLOT if st.startswith(p) and not st.startswith("FaceDemoGet")), None)
        if slot is None and st.endswith("Upper"):
            slot = "slot 1 (Upper): " + st[:-5] + " plays slot 0"
        p = plan_of(st)
        if p is not None and p[0] != "(existing)":
            want, wheld, conf, why = p
            if want != g:
                bad.append("%s: planned %s, code %s" % (st, want, g))
            if wheld is not None and wheld != held:
                bad.append("%s: planned held %s, code %s" % (st, wheld, held))
            kind = "new" if want != "none" else "none"
        elif p is not None:
            _, wheld, conf, why = p
            kind = "changed"
        elif slot:
            conf, why, kind = H, "not a body (slot 0) state: " + slot + "; rules read slot 0 only", "slot"
            if g != "none":
                why = "existing rule matches the name, but it plays in " + slot
                kind = "existing"
        elif g != "none":
            conf, why, kind = H, "existing rule (unchanged)", "existing"
        else:
            bad.append("%s: not classified" % st)
            conf, why, kind = L, "?", "?"
        rows.append((st, g, held, conf, why, kind, ages))
    t = "
".join((ROOT / "src" / f).read_text(encoding="utf-8") for f in ("clips.inc", "actor.inc", "body.inc"))  # 1.12.109
    if "WeaponEquip" not in t.split("bool HeldState")[1].split("\n}\n")[0] and "drawRun" not in t:
        bad.append("WeaponEquip*: held not in the code")

    order = {L: 0, M: 1, H: 2}
    cnt = collections.Counter(r[5] for r in rows)
    out = ["# Camera group of every body state (A15 catalogue pass, 2026-11-18)", "",
           "Generated by tools/state_groups.py (the judgement per state is its PLAN table; it checks the code's",
           "HF_NAMES / HeldState against it). Group = what `HfGroup` gives the state now; **none** = no rule: our",
           "normal camera. Held = `HeldState()`: the game owns his facing (no walk follow, no drawn body turn, no",
           "standing body follow). Age = ages of its clips (clips-static.tsv). Uncertain ones first (low, then",
           "medium), then the rest by name.", "",
           "| Item | Count |", "|---|---|",
           "| States | %d (469 with clips + MaskEquip / MaskUnequip) |" % len(rows),
           "| In a group before (existing rules, unchanged) | %d |" % cnt["existing"],
           "| Group given in this pass | %d |" % cnt["new"],
           "| Changed (held) in this pass | %d |" % cnt["changed"],
           "| Deliberate none (slot 0; none since 1.12.13) | %d |" % cnt["none"],
           "| Not slot 0 (Face / Voice / Upper / Mask): never matched | %d |" % cnt["slot"],
           "| Cutscene states (cutscene ASBs, not in this list) | held since 1.12.2; group cutscene since 1.12.13: see below |", "",
           "## Every body state configurable (1.12.13)", "",
           "New groups after all older rules (first match wins): **shield** (CrouchGuard*, Crouch*, GuardFailHit,",
           "GuardNayru, GuardBeam*), **talk** (any other `Evt*`), **ztarget** (`LockOn*` without a ranged item; with",
           "one it stays the last aiming rule), **cutscene** (catch-all: a state not in the catalogue), **other**",
           "(catch-all: anything else except Face* / Voice* / Mask* / *Upper, which never play in slot 0). All start",
           "as the normal camera (mode off), so the camera is unchanged until an entry sets something; the shield,",
           "crawl, talk-focus and aiming code keep running underneath. Cutscene: Lean with view 0 by default (1.12.12",
           "fixed rule before: Spine_2 took part of the view's pitch and moved his hands off the Master Sword). Menu",
           "names (Actions tab) are short labels, max 20 letters; the words below are the settings file's.", "",
           "## What changes in game (1.12.2)", "",
           "| Item | Change |", "|---|---|",
           "| Sword draw (A15) | `WeaponEquip*` / `WeaponEmpty*` held: the stick no longer turns his drawn body during the draw; the drawn body eases onto his real facing, so body and sword stay together. A `*_Run` draw clip (bombs, items drawn running) stays not held |",
           "| Chest / item get | already chest (glued): `DemoOpenTreasureBox*`, `DemoGet*`, `EvtGet`, `EvtShowItem*`; added: the young small chests `DemoOpenBoxFront_Mini` / `DemoOpenBoxWithKick_Mini` (were none: normal camera), shop end, fish shown |",
           "| Mode off groups (slash, lift, jump, swim, basic) | camera as before; only the menu (state listed, own settings possible) and Original style change |",
           "| Glued groups (spin, damage, roll, chest, climb) | the view now follows his head in the added states (deaths, freeze, knockback, grabs, wall bonk, small chests, ledge jump-ups) |",
           "| Original style (exit ticks) | added states of ticked groups now end first person: slash (charging, rebounds, step slashes), spin, roll (wall bonk), damage (freeze, knockback, grabs, deaths), climb (ledge jump-up), swim (dive jump), chest (small chests, shop, fish) |",
           "| Held added | horse, mounting / dismount, deaths, block push / pull / grab, ledge jump-up, ground-to-wall, slope slide, boots change, fishing wait, every cutscene state |",
           "| Menu | basic movement lists the new basic states as single body states (only Standing / Walking / Running / Stopping stay actions); member cap 512 -> 1024 (405 seeded) |", "",
           "## Cutscene states (Master Sword, Temple of Time, ...)", "",
           "Cutscenes play their own ASB on Link (`C01-Player_Child-A-0`, `AS-C07-...`, `Adult_C01`, `Ocarina_St`, ...;",
           "436 states in 105 files, clips-static.md). 1.12.2: any body state that is not one of the 471 below counts as",
           "held: the drawn body follows his real facing, the stick turns nothing, no standing body follow. Group stays",
           "none (our camera). Before, these states were not held: the stick / view could turn his drawn body away from",
           "the cutscene's animation, a likely cause of the wrong head / view in the Master Sword pull. Not confirmed in",
           "game: if the view is still wrong there, log=1 in the temple (which state, `hf`) decides between a group",
           "(chest = glued to his face) and the cutscene camera fighting ours.", "",
           "## Biggoron spin (1.12.8: option a)", "",
           "The Biggoron / Giant's knife standing third slash is `CutS3` like every third slash; its clip is",
           "`LSword_Attack_Horizontal6_From_R*` (adult only; the other swords: `Sword_Attack_Horizontal6_From_R*`, no spin).",
           "1.12.8: clip rule `{\"CutS3\", true, HF_SPIN, \"LSword_Attack_Horizontal6\"}` before `CutS`: that clip is in",
           "the spin group (glued, own menu lines as a clip member), every other third slash stays slash. The table",
           "below lists states only, so `CutS3` shows slash. Works in game 2026-11-18.", "",
           "## Table", "",
           "| State | Group | Held | Confidence | Why | Age |", "|---|---|---|---|---|---|"]
    rows.sort(key=lambda r: (order.get(r[3], 3) if r[5] in ("new", "none", "changed") else 3, r[0]))
    for st, g, held, conf, why, kind, ages in rows:
        tag = {"new": "", "none": "", "changed": " (changed)", "existing": "", "slot": ""}.get(kind, "")
        out.append("| `%s` | %s%s | %s | %s | %s | %s |" % (st, g, tag, "yes" if held else "", conf, why, ages))
    out.append("")
    (ROOT / "docs/findings/state-groups.md").write_text("\n".join(out), encoding="utf-8", newline="\n")
    print("%d states: %s" % (len(rows), dict(cnt)))
    for b in bad:
        print("MISMATCH", b)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
