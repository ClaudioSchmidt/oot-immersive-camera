# Item + shield bones (phase 10 research, 2026-11-17)

Offline only (no game run): romfs `AS/Player_Adult.root.asb` (= Child graph), `Model/Player_*` bone lists from our
logs (`work/hsfp-1.10.73-hang.log` adult, `work/catalogue.log` young), Hookshot `image.bin` (main at +0x20000),
`clips-static.tsv`, old 1.6.1 blackboard code (commit cbf6c31), `main.cpp`. Scratch scripts not kept.

## Short answer

| Question | Answer |
|---|---|
| Aim pose (bow, slingshot, hookshot, boomerang) | a **clip on the Upper slot** (slot 1), blended over the body by a per-bone weight set (PBB). No up / down aim clips exist: the aim pitch is a **procedural bend** of spine / neck / head (1.10.25: our HeadTurn bent Spine_2 a second time, so the game's bend is already in the bone locals before our CalcHook) |
| Aim pitch inputs | blackboard floats `PitchAngle` (#39), `HookPitchAngle` (#86), `BowBoardLowerAimRate` (#37), `DiffDegActorCameraDir` (#38); bool `IsAiming` |
| Shield on ZL / R | Upper-slot clips `Pose_<Item>[_Caution]_ShieldGuard_{U,D,L,R,UL,UR,DL,DR}` (+ centre), a **2D blend driven by blackboard floats `ShieldAimDirRatioLR` (#65) / `ShieldAimDirRatioUD` (#66)**. The game fills them from its own camera; camSync is off on ZL (`OnPlayerCam` returns on `s.zl`), so the shield follows the game camera, not ours: the "other speed" |
| Where to hook bones | the same place as the head: **CalcHook** (main+0x2c21bbc, right before the skeleton world calc), writing bone locals with `TurnBone` (local 4x4 at `[[model+0xf8]+0x18] + 0x60*i + 0x20`, dirty bit model+0x12 \|= 0x100) |
| Where to hook the shield blend | the blackboard float setter (bool setter is vt+0x88, name -> index vt+0x300; float slot **not found offline**), or write the stored value after the game's set and before the AS update |

## Bones (FindBone by name; indices differ by age)

| Bone | Adult | Young | Role |
|---|---|---|---|
| Spine_1 / Spine_2 | 4 / 6 | 4 / 11 | carry both arms (Spine_2 is the arms' parent chain) |
| Clavicle_L / Arm_1_L / Arm_2_L / Wrist_L | 7 / 8 / 9 / 13 | 12 / 13 / 14 / 19 | left arm: shoulder, upper arm, forearm, hand |
| Weapon_L | 18 | 23 | left hand's item attach point (child of Wrist_L) |
| Clavicle_R / Arm_1_R / Arm_2_R / Wrist_R | 54 / 55 / 56 / 61 | 57 / 58 / 59 / 64 | right arm |
| Weapon_R | 66 | 68 | right hand's item attach point |
| Weapon_Root | 326 | 308 | sheathed weapons on the back |
| Neck / Head | 102 / 103 | 102 / 103 | already hooked (HeadTurn) |
| Ph_Elbow_*, Ph_Wrist_Assist_*, Ph_Sleeve_*, Ph_Kote_* | | | physics / helper bones: written by the cloth step inside the calc, follow their parents |

No bone is named Shield: the shield hangs on the right arm (Weapon_R or the forearm; to confirm in game). Link is
left-handed: sword on Weapon_L, shield on the right arm.

## ASB: slots, masks, per-bone weight sets

Slot bone masks (ASB header section h[23], 16 entries; 1 = from this bone down, 0 = cut):

| Mask | Bones |
|---|---|
| Upper | Root cut, Weapon_Root, Spine_1, Spine_2 in, Face_Root cut |
| RightArm / LeftArm | Clavicle_R / Clavicle_L down |
| Lower | Waist, Leg_1_L, Leg_1_R |

Per-bone blend sets (section h[21], 123 named sets; weight 0 = the Upper clip fully, 1 = the body clip, -1 / -2 =
cut points). The ones the items use:

| # | Name (translated) | Weights |
|---|---|---|
| 14 | bow / slingshot | Spine_1 0, Spine_2 0.05, both clavicles 0, Head 0.2 |
| 78 | bow on horseback | Skl_Root 0.7, Spine_2 0.05, clavicles 0, Head 0.2 |
| 21 | both hands holding (HoldItem) | Spine_1 0, Spine_2 0, clavicles 0, Head 0 |
| 22 | left arm only (HoldItem) | Spine_1 0.1, Spine_2 0.3, Clavicle_L 0, Clavicle_R 1 |
| 70 | left arm only (HookShot) | Spine 0, Clavicle_L 0, Clavicle_R 1, Head 0 |
| 71 | both hands (HookShot) | Spine_1 0.1, Spine_2 0.2, clavicles 0, Head 0 |
| 27 | right arm only, shield guard | Spine_1 0.45, Spine_2 0.25, Clavicle_L 1, Clavicle_R 0, Head 0.3 |
| 66 | both hands, shield guard | Spine_1 0.45, Spine_2 0.25, clavicles 0, Head 0.3 |

Meaning: the aim clip owns both arms and the upper spine (bow / slingshot); the hookshot one owns the left arm
(hookshot in the left hand); the shield guard owns the right arm and about half the spine.

## Aim states and clips (Player graph)

| State | Clips |
|---|---|
| BowCharge / BowChargeUpper | adult `Bow_Attack_Charge[_St][_Center]`, `Bow_Attack_Ignition`; young `Sling_Attack_Charge[_St][_Empty]` |
| BowReLoad[Upper] / BowShoot[Upper] | `Bow_Attack_Load[_Center]`, `Bow_Attack_Shoot[_Center]`, `Bow_Attack_Empty`; young `Sling_Attack_Load / Shoot[_Empty]` |
| HoldItem | adult `Hook_Aim[_St][_Fold][_Shield][_ShieldGuard]`; young `Boomerang_Charge / Boomerang_St [_Shield][_ShieldGuard]` |
| HookshotShoot / HookshotAimEd | `Hook_Shoot[_Fold][_St][_ShieldGuard...]`, `Hook_Aim_Ed[_ShieldGuard]` |
| LockOnTurn | `LockOn_Turn_Caution_{Fast,Slow}_{L,R}[_Bow / _Hook]` (adult) |

Per item there is one aim pose; `_Shield` / `_ShieldGuard` variants exist for the hookshot and the boomerang (aim
with the shield up). Only Center / non-Center and Fold / St, no direction.

## Blackboard

| Item | Value |
|---|---|
| Object | `bb = [[[[actor+0x270]+0x40]+0x18]+0x18]+0x40` (1.6.1, as-names.md) |
| Bools | vt+0x300(bb, const char**) = index by name (main+0x2efceb0), vt+0x88(bb, idx, bool) = set; 70 names at main+0x3ee5400 (offsets at +0x474) |
| Floats | 88 names, string base main+0x3ee5990, u32 offsets at main+0x3ee6030 (same block). Aim / shield ones: 37 BowBoardLowerAimRate, 38 DiffDegActorCameraDir, 39 PitchAngle, 40 RollAngle, 65 ShieldAimDirRatioLR, 66 ShieldAimDirRatioUD, 67 ArrowStringToHandDistance, 80 HookshotHitDistance, 81 HookshotDistanceArmToGround, 86 HookPitchAngle |
| Float setter | **found (later the same day)**: blackboard vtable main+0x4c29818; vt+0x80 = main+0x37b9cc0 `(bb, idx, s0)` stores at `[bb+0x28]+4+4*idx` (u32 count first) and bumps a change counter at `[bb+0x58]`; vt+0x88 = main+0x37ba100 (bool, `[bb+0x30]`). Hookshot: `f_837d9cc0`, prologue hookable |
| Cached indices | the player keeps each float's blackboard index at `X+0x119c+4*enum`, X = `[[actor+0x270]+0x358]` (getters main+0x49be50 etc.): LR `X+0x12a0`, UD `X+0x12a4`, PitchAngle `X+0x1238`, HookPitchAngle `X+0x12f4` |
| Shield writer | main+0xc06b9c..0xc06bd4: `LR = yaw_rad * -57.2958 / limit` (left = negative if yaw + = left), `UD = angle / limit`; limits from PlayerGameParam |
| PlayerGameParam (`Pack/Actor/Player_*.pack.zs`, `Player/PlayerGameParam/Player.game__player__PlayerGameParam.bgyml`) | `MoveShieldLimitAngleLeft / Right / Up / Down` 50, `MoveShieldMaxSpeedNormal` 115 (deg/s: the shield's own speed), `ControlShieldSensitivity` 0.7..1.3, `GuardableAngleMaxDeg` |

## Where we can hook

| What | Hook | How | Notes |
|---|---|---|---|
| Arm turn per item | CalcHook, after HeadTurn | `TurnBone` on Clavicle_* or Arm_1_* (world yaw / pitch into the parent's space), same save / restore of the original locals as HeadTurn | the game's aim bend is already in Spine_2 then; we add on top. HeadTurn fades out while aiming (aimW): arm offsets must not fade |
| Item turn + position | CalcHook | local of Weapon_L / Weapon_R: rotation like TurnBone, plus translation columns (local +0x30..0x38 of the 4x4) | moves only the item, not the hand. Wrist_* moves hand + item |
| Shield, blend way | blackboard float setter (or a write before the AS update) | `ShieldAimDirRatioLR / UD` = our view relative to his facing x share, clamped per direction | the game's own authored poses: no broken wrists; range of the ratios (likely -1..1) to read live |
| Shield, bone way | CalcHook | TurnBone on Clavicle_R / Arm_1_R + offset on Weapon_R, only in ShieldGuard / ZL guard states | free limits and position offset; risk: arm / shield mesh stretching at large angles |
| Gate | AS names | aim: Bow*, HoldItem, Hookshot*, Boomerang*, LockOnTurn with a ranged item (`s.ranged`); shield: `ShieldGuard`, `CrouchGuard`, LockOn* with `_ShieldGuard` clips (needs the Upper slot clip: as-names.md chain, slot 1) | young / adult kept apart (bone indices and per-age settings) |

## Risks

- Shots: the game aims along its camera (hookshot-camera.md), not the bone, so arm / item edits should not move the
  shot direction. The arrow's spawn point may come from Weapon_* or the string hand (`ArrowStringToHandDistance`):
  check that shots still start at the bow (A7).
- Hookshot chain / boomerang throw start from the hand bone: a big item offset may detach the chain visually.
- Physics helper bones (sleeves, Kote) follow the parents inside the calc: should be fine, like the hair after HeadTurn.

## Open (need a run)

| # | Item | How |
|---|---|---|
| 1 | ~~float setter~~ | found offline (Blackboard table) |
| 2 | sign of ShieldAimDirRatioLR / UD (range +-1 = 50 deg is from the code) | 1.10.77 `poseLog 1`: game vs ours while guarding; flip with Tune shieldSignLR / UD |
| 3 | where the aim pitch bend runs (before CalcHook in the locals, as 1.10.25 suggests) and which bones it bends | log Spine_2 / Neck / Head / Clavicle locals at CalcHook while aiming up / down |
| 4 | which bone carries the shield and the bow / slingshot / hookshot / boomerang (Weapon_L vs Weapon_R) | log the world position of Weapon_L / R vs the drawn item, or poke a local and watch |
