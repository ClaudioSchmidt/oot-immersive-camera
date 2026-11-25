# Body states (AS slot 0) by action

From `log=1` "as" lines (1.10.10, 2026-11-15; adult and child, game played mostly in third person). Read with
`BodyState()` in `src/main.cpp`. "Now" = what the camera does today in first person; "Later" = the phase that
decides it (spec phases).

## Adult

| Action | States, in order | Now | Later |
|---|---|---|---|
| Stand / walk / skid | `Wait`, `Move`, `Brake` | walking camera | — |
| Jump / fall / land | `Jump`, `Fall`, `Land` | walking camera | 3 |
| Draw sword | `WeaponEquipOn` (`WeaponEquipOff` sheathe) | walking camera | 3 |
| Slash combo | `ChargeWait` between hits, `CutS1`, `CutS2`, `CutS3` | walking camera | 3 (A15 head weight) |
| Spin attack | `ChargeAttackReverse`, `ChargeAttack` (`ChargeAttackFull` charged) | head follow (`ChargeAttack`) | — |
| Jump attack (ZL + A) | `Jump`, `CutJumpSt`, `CutJumpEd`, `CutJumpLand` | head follow (1.10.11) | — |
| Hammer slash | `CutS1`, `CutHammerAfter` | walking camera | 3 |
| Z-target / ZL | `LockOnWait`, `LockOnTurn`, `LockOnMove` | A9 focus (1.10.15-18), held | — |
| Side hop / back flip | `SideStep`, `SideStepLand`, `BackFlip` | head follow | — |
| Hit | `DamageS` (also `DamageL`, `DamageLStand`) | head follow (`Damage*`) | 3 (A15) |
| Hookshot | `HookshotShoot`, `HookshotReturn`, `HookshotCatch` | walking camera | 5 / 6 |
| Bow | `BowReLoad`, `BowCharge`, `BowShoot` | walking camera | 5 / 6 (A7, A8) |
| Din's Fire | `StartDinFire`, `ShootDinFire`, `EndDinFire` | walking camera | 3 |
| Farore's Wind | `DemoStartFaroreWind`, `DemoFaroreWindCancel` | walking camera | 3 |
| Nayru's Love | `StartNayruLove`, `ShootNayruLove`, `EndNayruLove` | walking camera | 3 |
| Bottle out | `DemoOutBottleBlueFire`, `DemoOutBottleFairy` | walking camera | 3 |
| Lift / put / throw | `LiftPut`, `LiftStand`, `LiftThrow` | walking camera | 3 |
| Deku nut | `DekuNutThrow` | walking camera | 3 |
| Ocarina | `DemoOcarina` | standing, ZL view limits (1.10.9) | — |
| Sign / check | `EvtStepBack`, `EvtWait`, `EvtTurn` | A9 focus, held | — |
| Talk | `EvtTalkTurn`, `EvtTalk` | A9 focus, held | — |
| Door | `DoorPushOpenR` | walking camera | 3 |
| Water | `LandWater`, `SwimMove`, `SwimRiseEnd`, `SwimHangClimb` (climb out) | walking camera | 3 |

## Child

Same names where seen: `Move`, `CutS1`, `LockOnWait`, `LockOnMove`, `DekuNutThrow`, `EvtWait`. Slingshot =
`BowShoot`. Shield crouch = `CrouchGuard`. Drink = `DemoDrinkBottle`, `DemoDrinkBottle-Ed`.

## Not seen in a log yet: names from the game's files

All AS names live in `romfs/AS/Player_Adult.root.asb.zs` / `Player_Child.root.asb.zs` (Hookshot romfs, zstd with
`Pack/ZsDic.pack.zs`, `oot-mod-compat/fmt.Zs`). `as-candidates.txt` = their CamelCase strings (666, parameters
roughly filtered; animation clips have underscores). Candidates for what was tried but not logged as slot 0:

| Action | Candidates | Note |
|---|---|---|
| Chest | `DemoOpenTreasureBox`, `DemoOpenTreasureBoxFront`, `DemoOpenTreasureBoxWithKick` | |
| Item get | `DemoGet`, `DemoGetLoop`, `EvtShowItemSuccess`, `EvtShowItemFailure` | |
| Shield (R) | `ShieldGuard`, `GuardHit`, `GuardBreak`, `CrouchLockOnMove` | adult R not in the slot-0 log: likely an upper-body slot |
| Bomb / Bombchu | `WeaponEquipOnBombSelf`, `WeaponEquipOnBombChuSelf`; carry = `LiftStand` / `LiftThrow`? | the run's Lift* block may be the bomb |
| Z-target battle | `LockOnWaitBattle`, `LockOnWaitCaution`, `LockOnMoveRun`, `LockOnBrake` | enemy lock-on in the run logged only `LockOnWait` / `LockOnMove` |
| Ledge / ladder | `ClimbSt`, `ClimbWait`, `ClimbMove`, `ClimbEd`, `ClimbLadderDownEd`, `ClimbWallDownEd` | ladder report (open question) |
| Ocarina | `DemoOcarina` + `DemoOcarinaEnd`, `DemoOcarinaMelodyGet` | only `DemoOcarina` is handled |

Crawlspace (child, logged 2026-11-15, first person on): `CrouchLockOnMove` (enter, crawling), `Crouch` (stopped
inside), `CrouchLockOnMoveEnd` (exit), then `Move`. Phase 3 (A10: first person stays in the crawlspace).

Held states (1.10.13, `HeldState()`: no walk follow, snapTurn or drawn body turn): prefixes `LockOn`, `Evt`, `Demo`,
`Door`, `Crouch`, `Climb`, `ShieldGuard`, `Guard`, the Din's Fire / Nayru's Love states, `LiftPut`, `LiftThrow`.
Biggoron sword: the standing third slash spins but is `CutS3` like every sword's third slash (log 2026-11-15).
Every state's group and held flag since 1.12.2 (catalogue pass, A15): **state-groups.md** (tools/state_groups.py).

## Head follow groups (1.10.35)

One Tune switch per group (`tune.py hfBottle=0`): 1 = the view follows his Head bone in those states, 0 = normal
camera. Table `HF_NAMES` in `src/main.cpp`; first match wins; `=` exact name, else prefix. `log=1` "as" lines show
`hf <group index>` (-1 none).

| # | Switch | States | Default |
|---|---|---|---|
| 0 | `hfRoll` | =Rolling, =BackFlip, =SideStep, =SideStepLand, =SlippingDown, =SlippingDownLand | 1 |
| 1 | `hfSpin` | =ChargeAttack, =CutJumpSt, =CutJumpEd, =CutJumpLand | 1 |
| 2 | `hfDamage` | Damage | 1 |
| 3 | `hfSlash` | CutS, DekuStick, WeaponEquip (after the hammer / bottle ones) | 0 |
| 4 | `hfHammer` | CutHammer, WeaponEquipOnHammer | 1 |
| 5 | `hfMagic` | Din's Fire / Nayru's Love states (=), DemoStartFaroreWind, DemoEndFaroreWind, DemoFaroreWind | 1 |
| 6 | `hfBottle` | WeaponEquipOnBottle, Bottle, DemoOutBottle, DemoDrinkBottle, DemoInsertBottle, DemoGetBottle, EvtPoseBottle | 1 |
| 7 | `hfChest` | DemoOpenTreasureBox, DemoGet, FaceDemoGet, EvtGet, EvtShowItem | 1 |
| 8 | `hfLift` | Lift | 0 |
| 9 | `hfThrow` | DekuNutThrow | 1 |
| 10 | `hfDoor` | Door, BigDoor, EvtDoor | 0 |
| 11 | `hfJump` | =Jump, =Fall, =Land | 0 |
| 12 | `hfSwim` | Swim, HeavySwim, LandWater | 0 |

Deku stick slashes are likely `CutS*` like the sword (not logged): then they follow `hfSlash`. Names from
`as-candidates.txt` not yet seen in a log may never be slot 0 (upper-body slot).

## AS slots and idle animations (2026-11-17, Triforce, 1.10.41-1.10.44 probe)

| Item | Value |
|---|---|
| AS slots | 9 in Triforce: 0 = body (`Wait`, `EvtWait`, ...), 4 = face (`Wait`, `FaceEvtDefault`), 8 = mask (`MaskUnequip`); 1-3, 5-7 no name |
| Idle animations | `Wait_Service_*` clips (LookAround, LookAroundWide, Stretch, TapFloor, Hot, Cold, Rain, Storm, SwordSpin, ShieldSpin, RetightBelt; per held item) inside AS `Wait`; ASB also names `WaitService`, `ServiceWait`, `WaitServiceType` |
| Not a signal | slot 0 stays `Wait` during them; the 2-level string scan of the slot elements crashed the game (unmapped memory) |
| Next | find the animation player's current clip (Hookshot disassembly, `f_<addr>` symbols only) or the `WaitServiceType` value |

## Clip hunt, static part (2026-11-17, image.bin + Player_Child.root.asb)

| Item | Value |
|---|---|
| Slot names (ASB header +0x28 table, 16-byte entries) | 0 Lower, 1 Upper, 2 RightArm, 3 LeftArm, 4 Face, 5 Finger, 6 Mouth, 7 MaskChange, 8 MaskEquip |
| Slot holder `p` | `[[[[actor+0x270]+0x40]+0x18]+0x18]`: +0x18 count, +0x20 slot array, +0x40 blackboard (ShieldBools 1.6.1: vt+0x300 name -> index, vt+0x88 bool setter), +0x48 -> X, `[X+0x10]` = resource R, `[R+8]` = ASB file image (count at +0x24 = 9 slots, string pool via +0x3c) |
| `QueryASIsPlayingSpecifySkeletalAnimation` (AINB, execute main+0x29a2760) | maps a slot name to its index via R; it does not read the clip |
| `QueryASIsPlayingSame` | execute main+0x29a2060 |
| ASB (v0x41b, 2.2 MB, Child = Adult file) | string pool at +0x1fd384; each `Wait_Service_*` clip name is referenced once from the node data (0xc9f28-0xce764) and from events (0x18xxxx); a WaitServiceType value table at 0x1fd1c8 lists the 11 base names (LookAround, Rain, Storm, LookAroundWide, Hot, Cold, TapFloor, Stretch, SwordSpin, ShieldSpin, RetightBelt) |
| Blackboard enum params (table at +0x1f4144) | WaitServiceType, UpperWeaponEpuipType, PostureType, ForwardGroundMaterial, EnvState, ... |
| Next | live: `tools/clipscan.py` walks pointers from each slot element (GDB, read-only) and records paths ending at strings |

## Playing clip (2026-11-17, fritchii GDB, tools/clipscan.py + tools/clipcap.py)

Chain from a slot element `e = [arr + 0x48*k]` (arr = slot holder +0x20):

| Step | Value |
|---|---|
| `a = [e+0x40]` | the slot's AS instance |
| `X = [[a+0x80]+0]` | node instances of the active command, 0x20 each: +0 vtable (main), +8 `index<<16 \| type`, +0x10 R (ASB resource), +0x18 node data in the ASB image |
| `X[0]` | root node; type 3 = clip node: clip name = pool + `[data+4]`; pool = H + `[H+0x3c]`, H = `[R+8]` = ASB file image ('ASB ', version 0x41b) |
| Slots | 0 (Lower) and 4 (Face) share one `[a+0x80]` object; slot 1 (Upper) has none while idle |
| Anchor for checks | the slot's AS name `[e+0x10]` lies in the same pool (H < name < H + 4 MB) |

Idle run (150 s, child, nothing held): slot 0 stays `Wait` (`X[0]` = clip `Wait`, node 1373, 10 nodes); the idle
animations switch `X[0]` to `Wait_Service_TapFloor` (node 1642), `Wait_Service_LookAround` (1432),
`Wait_Service_LookAroundWide` (1544), `Wait_Service_Stretch` (1666) for 4-11 s each, then back to `Wait`. During
one, slot 6 (Mouth) plays `VoiceServicTapFloor`, and `[e+0x68]` (transition history) shows `Wait -> WaitService`.
