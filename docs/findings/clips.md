# Clips per body state

## Static catalogue (2026-11-17, tools/asb_catalogue.py)

Full list, adult and young apart: **clips-static.md** (readable) / **clips-static.tsv** (data, read by
tools/gen_catalogue.py for src/catalogue.inc). The log-based tables further down stay as the record of what played.

| Item | Value |
|---|---|
| Source | romfs `AS/Player_Adult.root.asb.zs`, `Player_Child.root.asb.zs` (ASB v0x41b, 2,201,099 bytes each) |
| Adult vs young ASB | same graph: 471 states, same clips per state; only the string pool order differs. The age is in the animation archives: `Model/Player_Child*.anim.bfres` (1,818 of the ASB clips) / `Player_Adult*` (2,889); 1,276 in both, 75 in neither (Dark Link `Dark_*` in Player_Dark, `Damage_Though_*` variants) |
| Result | 471 states, 5,975 state / clip pairs (child links only); 105 cutscene ASBs of Link with their states |
| Check vs log run | every logged state exists; 27 of the logged pairs are not under their state: run / walk stops `Move_*_Ed_*` and `LockOn_*_To_Wait` under `Wait` / `EvtWait` / `LockOnWait` / `LockOnTurn`, `Move_Run*` under `Fall`, `Demo_Get_Child_End` under `Wait`, `Rolling_R_To_Run_*` under `Move`, `Evt_TalkTurn_L045` under `EvtTalk`. Each belongs to the state before (`Move`, `Rolling`, `DemoGet`, `EvtTalkTurn`, ...): the AS name switches while the old clip still plays |
| Idle check | `Wait` holds the GDB nodes 1373 (`Wait`) and 1432 (`Wait_Service_LookAround`): node indices match the live ones |

### ASB format (v0x41b)

| Part | Layout |
|---|---|
| Header (u32s) | [3] command count 471, [4] commands 0x80, [5] node count 20,029, [6] nodes 0x58d0, [7] events 1,944, [9] slots 9, [15] string pool |
| Command 0x30 | +0 name (pool offset), +0x2c root node index; sorted by name |
| Node 0x24 | +0 u16 type, +2 u16 flags, +8 body offset, +0x14 GUID. Type 3 = clip: name = pool + `[body+4]`; type 10 = event (1,944) |
| Child links (end of body) | 8 bytes = 4 x (u8 count, u8 first index) for link groups 0..3, then one u32 offset per link; the child node is the last u32 of a link. Group 0 = own children (selectors: condition values + node; entry 4/8/12/20 bytes by node type), 1 = follow-up node (8 bytes, often in another state's tree, e.g. a clip's end goes back to `Wait`), 2 = events, 3 = parameter nodes. Type 4 has no counts (one child) |
| Walk | from each command's root over group 0; with group 1 it would be 18,233 pairs (every state reaches half the file), with no logged pair more |

### catalogue.inc (regenerated)

590 entries: every state once (`nullptr`) + the 121 clips of rules that name a clip (`Wait` + `Wait_Service_*`: 85,
`Move` + `Move_Walk*`: 36). States in some group: 168; with these clips ~289 members at start, below MEMBERS_MAX 512.
All clips would be ~1,900 members in groups. Dropped against the old file: the logged clips of other states (they
still join the menu when they play). Age is not in CatPair: both ages are seeded alike.

Proposals (main.cpp, not changed here):
- CatPair with an age mask (young / adult / both from clips-static.tsv), so the adult menu lists `Wait_Service_*_Hook /
  _Hammer / _Bow / _LSword` and the young one `_Sling / _Boomerang / _DekuStick`.
- MEMBERS_MAX: what plays joins the member list without limit per state (`Move` alone has 173 clips, `Wait` 243);
  either a higher cap or clips only for rules that name a clip, as the seed does now.

### Master Sword / Temple of Time

Cutscenes play their own ASB on Link (`EventPlayASForTimeline` / `EventPlayerPlayASForFlowchart`); its command is
then the body state, named after the cut, its clip has the same name.

| Event (EventFlow) | What (from its actors / strings) | Link's states (ASB) |
|---|---|---|
| Dm_TimeTemple_0010 | Door of Time opens (spiritual stones, Door_A), young | no Player ASB: C01-C04 clips run from the timeline; his slot state then is not known statically |
| Dm_TimeTemple_0020 | Navi at the pedestal, young | no Player ASB (C01, C02, C05) |
| **Dm_TimeTemple_0030** | **first Master Sword pull** (`Weapon_Sword_Master`, shine effects), young | `C01-Player_Child-A-0` ... `C12-Player_Child-A-0_Loop` (14 states, clip = state, `C03` / `C08` with a loop) |
| Dm_TimeTemple_0040 | Ganondorf, Chamber of Sages, young | `AS-C02_00-Player_Child-A-0` ... `AS-C13_00-...` (9) |
| Dm_TimeTemple_0050 | wakes up adult (Rauru, Sheik) | `AS-C07-Player_Adult-A-0`, `AS-C08-...` |
| Dm_TimeTemple_0070 | adult puts the sword back (`StabSword`) | `C01-Player_Adult-A-0`, `C02-...` |
| Dm_TimeTemple_0075 / 0080 | young, at the pedestal (`Land_HrlCity_MasterSword`); 0080 = pulls it again (`C01_Player_Trans`) | `C01-Player_Child-A-0`, `C02-...` |
| Dm_TimeTemple_0085 / 0088 | adult, sword swap (Biggoron) / Master Sword equipped | `C01-Player_Adult-A-0` / `C01` |

None of these states falls into any group of HF_NAMES (no rule starts with `C0`, `C1` or `AS-`): HfRule = -1, so the
camera is the normal first-person one and an action that ran before glides back. So the head follow does not come from
these states. Likely causes, to check with log=1 in the temple (not seen yet): in 0010 / 0020 the timeline moves
Link's model while his slot keeps a normal state (`Wait` / `EvtWait` / `Move`), and the camera follows a head that the
cutscene animates; or the cutscene camera and ours fight.

Proposal: a `cutscene` group (or rule) for states starting with `C0`, `C1`, `C2` or `AS-C` (no Player_*.asb state
starts like that), default mode normal or off, so cutscenes can be set apart from walking; for 0010 / 0020 a check
whether an event is running (Player_Event) is needed, the state name is not enough.

# Clips per body state, log run (young Link, Triforce 1.10.46, 2026-11-17)

How: log=1 `clip` lines (`SlotClip`, docs/findings/as-names.md "Playing clip") next to the `as` lines, one ~30 min
run as young Link (log: work/catalogue.log, summary script work/cat.py). Counts = how often the clip started.
Clip = the root clip node of the slot's active command; a selector root (no clip) logs nothing.

## Findings

| Item | Value |
|---|---|
| Idle animations | only inside AS `Wait`, clip prefix **`Wait_Service_`** (seen: LookAroundWide, Stretch, RetightBelt, TapFloor_DekuStick, LookAroundWide_Bottle; earlier GDB run also TapFloor, LookAround). Item variants end in `_<Item>` |
| Not idle, also inside `Wait` | `Wait`, `Wait_<Item>` (DekuStick, Sling, Bottle), `Wait_Narrow_R_St`, run / walk stops `Move_Run_Ed_*`, `Move_Walk_Ed_*`, `LockOn_To_Wait`, `LockOn_Caution_To_Wait`, `Evt_Wait_To_Talk`, `Demo_Get_Child_End` |
| Wake-up stretch | AS `EvtStretch`, clip `Evt_Wakeup_Stretch` (not a `Wait_Service_*`) |
| Slot 4 (Face) | mostly the body clip; own face clips `Face_Default`, `Face_Move`, `Face_Move_Fast`, `Face_Move_Dash`, `Face_Damage_L`, `Face_Down`, `Face_Serious`, `Face_Battle`, `Face_Talk`, `Face_Talk_Joy` |
| Slot 1 (Upper) | held items: `Pose_<Item>[_Run / _Caution / _ShieldGuard[_U/_D/_L/_UR/_DL]]`, `Equip_On_*`, `Equip_Off_*`, `Equip_On_To_ShieldGuard[_Caution]`, `Sling_Attack_*`, `Demo_Get_Child[_Loop]` |
| Slot 6 (Mouth) | `Voice_A / A_Small / I / U / N / Attack_A / Attack_E`, and the idle clip itself during `Wait_Service_*` |
| Not seen | adult Link, swimming, ocarina, hookshot / bow / boomerang, magic, horse |

## Slot 0 (body) clips per AS

| AS (slot 0) | Clips (x = starts) |
|---|---|
| `Wait` | Wait_Narrow_R_St, Wait x33, Wait_Service_LookAroundWide x2, Wait_Service_Stretch x3, Wait_Service_RetightBelt x2, LockOn_Caution_To_Wait x4, Wait_DekuStick x3, Wait_Service_TapFloor_DekuStick x4, Wait_Sling x3, Wait_Bottle, Wait_Service_LookAroundWide_Bottle x2, Move_Run_Ed_FootL x7, Move_Walk_Ed_250_Cba x2, LockOn_To_Wait x2, Move_Run_Ed_FootR_Item x6, Move_Walk_Ed_500_Cba x5, Move_Run_Ed_FootR x9, Move_Walk_Ed_FootR x2, Move_Walk_Ed_FootL x5, Demo_Get_Child_End, Move_Run_Ed_FootL_Item x3, Evt_Wait_To_Talk, Move_Walk_Ed_750_Cba |
| `EvtWait` | Wait x9, Move_Walk_Ed_000_Cba, Move_Run_Ed_FootR, Move_Walk_Ed_250_Cba, Move_Run_Ed_FootL |
| `WeaponEquipOn` | Equip_On_DekuStick, Equip_On_Sling, Equip_On_Bottle_Full, Equip_On_Sword |
| `CutS1` | DekuStick_Attack_Vertical1_AdvanceZero x2, Sword_Attack_Horizontal1_From_L x6, Sword_Attack_Vertical1_From_L x6, Sword_Attack_Vertical1_From_L_AdvanceZero x3 |
| `LockOnWait` | LockOn_Wait_Caution x7, LockOn_Run_Ed_L, Wait_To_LockOn, Wait_To_LockOn_ShieldGuard, LockOn_Wait_ShieldGuard x9, LockOn_Run_Ed_R x3, LockOn_Walk_F_Ed_500_Cba x4, LockOn_Caution_To_LockOn_ShieldGuard, LockOn_Wait x4, Move_Walk_Ed_Caution_FootR, Move_Run_Ed_Caution_FootR |
| `DekuNutThrow` | DekuNut_Throw x2 |
| `DemoDrinkBottle` | Bottle_Drink |
| `DemoDrinkBottle-Ed` | Bottle_Drink_Milk-Ed |
| `Move` | Move_Walk_St_L090 x16, Move_Jog x7, Move_Run x98, Rolling_R_To_Run_FR020_U30 x2, Move_Run_U30 x8, Move_Run_D30 x5, Rolling_R_To_Run_FR020 x3, Move_Run_St_L090 x8, Move_Walk_Curve_R180 x5, Move_Walk_St_L020 x9, Move_Run_Curve_R180 x49, Move_Walk x7, Move_Run_Curve_L180 x5, Move_Dash_U30 x2, Move_Run_St_L180, Move_Walk_St_R180 x7, Move_Walk_St_L180 x2, Move_Run_St_R090 x2, Move_Run_St_R180 x3, Move_Walk_St_R090 x7, Move_Run_St_L020 x2, Move_Walk_St_FR020 x11, Move_Run_St_FR020 x6, Move_Jog_Curve_R180 x7, Move_Walk_LU30, Move_Walk_U30, Move_Run_St_R020, Move_Dash x2, Move_Dash_LU30 x4, Move_Run_LU30 x2 |
| `Rolling` | Rolling_R_Long x8, Rolling_Long x3, Rolling_R_Long_U30 x2 |
| `CrouchGuard` | Guard_Crouch_St x3, Guard_Crouch x3 |
| `LockOnMove` | LockOn_Walk_R x7, LockOn_Run_R x7, LockOn_Walk_R_180_fromR_Cba x3, LockOn_Walk_F x10, LockOn_Run_FL x3, LockOn_Run_BR x3, LockOn_Run_LF x12, LockOn_Run_L x8, LockOn_Run_FR, LockOn_Walk_L_045_fromF_Cba x4, LockOn_Walk_L x3, LockOn_Run_BL x5, LockOn_Walk_R_135_fromR_Cba x2, LockOn_Run_LB x2, LockOn_Walk_R_045_fromF_Cba x2, LockOn_Run_RF, LockOn_Run_RB x2 |
| `LockOnBrake` | LockOn_Run_Brake_R |
| `BackFlip` | BackFlip x9 |
| `SideStepLand` | Land_LockOn_Run_B x10, Land_LockOn x7, Land_LockOn_Run_F, Land_LockOn_Run_R x2 |
| `SideStep` | SideStep_L x6, SideStep_R x8, SideStep_F x4 |
| `ChargeWait` | Sword_Attack_Horizontal1_From_L_Pre x3, Sword_Attack_Vertical1_From_L_Pre x4, Sword_Attack_Vertical2_From_R_Pre x2, Sword_Charge_St_L_From_Vertical1_Cba |
| `CutS2` | Sword_Attack_Vertical2_From_R x2 |
| `ChargeAttack` | Sword_Attack_Charge_From_L x8 |
| `Jump` | Jump x18, Jump_Run_FootL x18, Jump_Run_R90_FootR x5, Jump_Run_R90_FootL x2, Jump_Run_FootR x12 |
| `Land` | Land x14, Land_Run_F_FootR x6, Land_Run_L_FootL, Land_Run_F_FootL x3, Land_Run_R_FootL |
| `CutJumpSt` | Sword_Attack_Jump_Pre x2 |
| `CutJumpEd` | Sword_Attack_Jump_St x3 |
| `CutJumpLand` | Sword_Attack_Jump_Land x2 |
| `LockOnTurn` | LockOn_Run_Ed_Caution x6, LockOn_Turn_Caution_Fast_R x5, LockOn_Turn_R, LockOn_Run_Ed_R |
| `BowCharge` | Sling_Attack_Charge |
| `BowShoot` | Sling_Attack_Shoot |
| `LadderDownSt` | Ladder_Down_St x2 |
| `LadderDown` | Ladder_Down_FootR x7, Ladder_Down_FootL x5 |
| `LadderDownEd` | Ladder_Down_Ed_FootL, Ladder_Down_Ed_FootR |
| `Fall` | Fall_Ladder x3, Move_Run_Curve_R180, Fall_St_FootL x3, Fall_FootL x3, Fall_St_FootR, Fall_FootR, Move_Run x2, Move_Run_D30, Fall_Danger |
| `LadderUpReadySt` | Ladder_Up_Ready_Side_L, Ladder_Up_Ready_R |
| `LadderWait` | Ladder_Wait_FootR |
| `LadderUp` | Ladder_Up_FootL x6, Ladder_Up_FootR x6 |
| `LadderJump` | Ladder_Jump_FootL x6, Ladder_Jump_FootR x2 |
| `LadderUpEd` | Ladder_Up_Ed_Jump x6 |
| `CliffHoldBackFall` | Cliff_HoldBack_Fall x3 |
| `CliffHoldBack` | Cliff_HoldBack_St x6, Cliff_HoldBack x2 |
| `ClimbEd` | Cliff_ClimbBack_Ed x3, Cliff_Climb_Ed x3 |
| `WallOff` | Fall_FootR |
| `DamageM` | Damage_M_F x3 |
| `DamageL` | Damage_L_B_Random_A, Damage_L_B_Random_B |
| `SlippingDown` | Slipping_Down_L x69, Slipping_Down_B x89, Slipping_Down_R x40, Slipping_Down_F x52 |
| `SlippingDownLand` | Slipping_DownLand x62 |
| `DamageLStand` | Damage_Down_F_StandUp x9, Damage_Down_Half_StandUp x4, Damage_Down_B_StandUp_U30 x3, Damage_Down_B_StandUp x6, Damage_Down_R_StandUp x3 |
| `GrabMovableObj` | Movable_St |
| `Pull` | Movable_Pull x2 |
| `Push` | Movable_Push |
| `HandClamber` | Stair_HandClimb_60cm x10 |
| `LiftReady` | Lift_Ready_Pod, Lift_Ready_Bomb |
| `LiftUp` | Lift_Up_Pod x2, Lift_Up_Bomb x2 |
| `Brake` | Move_Walk_Brake_L180 x3, Move_Run_Brake_R180 x3, Move_Run_Brake_L180 x2 |
| `LiftThrow` | Lift_Throw_Pod x2 |
| `FootClamber` | Stair_Run_30cm_FootR, Stair_Walk_30cm_FootR, Stair_Run_30cm_FootL x2, Stair_Walk_30cm_FootL |
| `DemoOpenTreasureBoxFront` | Demo_Front_OpenTreasureBox_Child_StepMiddle_Ang90Minus x3 |
| `EvtTurn` | Evt_Turn_L090 x2, Evt_Turn_R045 |
| `DemoGetLoop` | Demo_Get_Child_Loop |
| `CliffHoldFall` | Cliff_Hold_Fall |
| `CliffHold` | Cliff_Hold_St |
| `LiftPut` | Lift_Put_Bomb |
| `LiftStand` | Lift_Put_Stand_Bomb |
| `WallHit` | Wall_Hit x2 |
| `EvtTalkTurn` | Evt_Talk, Evt_TalkTurn_L045 |
| `EvtTalk` | Evt_Talk x8, Evt_TalkTurn_L045 |
| `DamageLStandStartPose` | Damage_Down_Half_StandUp x2 |
| `CrouchLockOnMove` | Tunnel_St x9, Tunnel_Move_F x18 |
| `CrouchLockOnMoveEnd` | Tunnel_Ed x6, Tunnel_Ed_B x3 |
| `EvtStretch` | Evt_Wakeup_Stretch x5 |

## Play record: the clip's frame (2026-11-20, static + the 1.10.45 GDB capture work/cap.jsonl)

From the idle capture (`Wait`, 6 samples 0.5 s apart) and the game's files; nothing written in game yet.

| Item | Value | Status |
|---|---|---|
| AS instance | `a = [elem + 0x40]` (slot element as in "Playing clip"); `[a+0]` = 0x852011a0 (Triforce, not in main: not a main vtable) | proven |
| Two copies of the play list | copy 0: `[a+8]` list, `a+0x20` u32 count, `a+0x24` u32 update stamp; copy 1: `[a+0x28]`, `a+0x40`, `a+0x44`. Copy 0's list lies inline at `a+0x58`. One copy is rewritten each update (stamps step by 1 alternately; the newer one is 1 frame ahead) | proven (capture) |
| List | +0 u64 0x40, entries from +8, 0x48 each; count 1 while idle, 0 on an empty slot (Upper idle) | proven (capture) |
| Entry +2 | u16 command index (457 = `Wait`, commands sorted by name) | proven |
| Entry +4 | f32 1.0 (weight?) | guess |
| Entry +8 | f32 frame / length (0.6072 = 364.3 / 600) | proven |
| Entry +0xc | f32 +1/1800 per frame (0.5357 = (364.3 + 600) / 1800) | unknown |
| Entry +0x10 | f32 **frame** (+60 per s, inside 0..length) | proven |
| Entry +0x20 / +0x28 | command object (= SlotClip's `[a+0x80]`) / ASB resource R | proven |
| Entry +0x38 | f32 **length**: the clip's frame count (Wait 600 = FSKA 0x258 in Player_Child_04_Animation; Move_Walk 42, Move_Run 26, Move_Walk_St_L090 12; FSKA flag 0x4 = loop on Wait / Walk / Run, not on St_) | proven |
| Entry +0x3c / +0x40 / +0x44 | 1.0 / 1.0 / -1.0 (rate?) | guess |
| Who advances it | not found statically (no store of frame + length + frame/length in one function of main); likely a copy of the playing state | open |
| FrameController-like ASB node | type 12 parameter nodes on U30 / D30 clips: word 1 = 1.0 (rate?), -1 end values | guess |

Legs step back (RevLegs, src/main.cpp) builds on this: each update it measures the game's advance d (newer copy's frame
minus what we wrote last), writes `r + k d` (k 1 -> -1 over 0.15 s) into both copies' frame and frame / length; only in
`Move` with a looping Move_Walk / Run / Jog / Dash clip (not `_St_` / `_Ed_` / Brake / `_To_`), count 1 in both copies.
If the game keeps its own frame elsewhere, d grows and it logs `rev legs lost` and stops for that clip. `revScan` (with
log >= 1) logs both copies every 0.1 s in Move / Wait (`revscan` lines; 2 = also the command object's first 0x80 bytes).

## Play record writes (test runs 2026-11-20, 1.12.85, test pad)

- Walking blends 2-4 entries in slot 0's play list (cnt 2..4; Move_Walk weight 0.2-0.6), all on one normalized time.
- Writing every entry's +0x10 (frame), +8 and +0xc (normalized, equal when untouched) in both copies: the next update
  the game's own time is back (d ~18 frames: `rev legs lost`). So the record is an output copy; the clip time lives
  elsewhere (the AS node / blend state). The command object ([a+0x80], first 0x80 bytes) holds no advancing value either.
- Next: an in-mod scan of the memory around the slot instance for a float that matches the record's frame /
  normalized time every update (then write that one), or GDB on the write to +0x10.
