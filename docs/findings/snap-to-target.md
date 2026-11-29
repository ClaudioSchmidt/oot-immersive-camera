# Snap to target: what the "Disable snap-to-target" mod changes, and our runtime option

2026-11-20. Static analysis only (game files of Hookshot's romfs, `.hookshot_exefs/main`, Triforce.exe's symbols and
the user's triforce_log.*.txt); nothing tried in game yet. Scripts were throw-away (SARC / zstd / RESTBL from
`../oot-mod-compat/fmt.py`, BYML from `tools/byml_rw.py`, `work/tools/a64dis.py`).

## What the mod changes

Third-party romfs mod `Disable snap-to-target` (`romfs/Pack/Actor/Player_{Adult,Base,Child}.pack.zs` and
`romfs/System/Resource/ResourceSizeTable.Product.111.Nin_Ounce_NVN2.rsizetable.zs`).

Packs: same game version as ours (zstd dictionary 4, SARC v0x100, same 502 / 498 / 598 files, every other file
byte-identical). In each of the three packs exactly one file differs, and it is the same file in all three:
`Player/PlayerGameParam/Player.game__player__PlayerGameParam.bgyml` (BYML v7, `$type game__player__PlayerGameParam`,
7840 -> 7908 bytes). Two keys are **added** (the original file has neither, so the game used its built-in defaults /
the parent param):

| Key | Original | Mod |
|---|---|---|
| `AutoAimStartDist` | not in the file (default) | float 0.0 |
| `AutoAimFromInputDirAngleRad` | not in the file (default) | float 0.0 |

Nothing else (no AINB / ASB / other params). The key table and the root dict stay sorted (valid BYML).

Size table: 4 entries changed, all others identical to the game's:

| Entry (crc32 of the path) | Game | Mod |
|---|---|---|
| `Player/PlayerGameParam/Player.game__player__PlayerGameParam.bgyml` (8615cfe8) | 14680 | 31168 |
| `Pack/Actor/Player_Adult.pack` (c0fee730) | 1024440 | 1024536 |
| `Pack/Actor/Player_Base.pack` (062b376d) | 1022008 | 1022104 |
| `Pack/Actor/Player_Child.pack` (0afde2e6) | 1178008 | 1178104 |

## Why a child-Link save crashes

Both mods ship the size table; Triforce takes **ours** (log line 38: `rsizetable.zs <- ...\Immersive First Person\...`),
which has the game's 14680 for the PlayerGameParam bgyml. Our Player_Adult pack also wins over the snap mod's, so adult
Link never loads the edited param (and never crashes); young Link loads the snap mod's Player_Child pack and its
edited param.

The game's entry is the file size + 6840 (7840 + 6840 = 14680). The edited file is 68 bytes longer, so it needs at
least 14748: 68 bytes short. The crash fits that: `GeneralFormatAsync_` writes to guest 0x8 (a null object + 8) while
x6 / x7 hold "Player/P" "layerGam" (the param's path) and x23 = 0x4259 ("YB"). The pack itself is not the problem:
Triforce's size hook gives it 1392640 bytes (log: "gets 1392640 bytes to load in").
So: likely (strong evidence, not proven in game) the param resource gets too little memory from our size table.
Fix if both mods were wanted: our size table would need the snap mod's 4 entries. Not needed with our option: the
snap mod can be removed.

## Where the game reads the two values (main, Switch offsets; Hookshot / Triforce guest = 0x80020000 + offset)

The param object keeps each field plus a "set in this file" flag; a getter walks the parent params until one has
the field set, else returns the default slot:

| Getter | Field | Flag | Game calls (bl at) |
|---|---|---|---|
| main+0xe27130 | AutoAimStartDist, +0x110 | +0x5ba bit 0 | 0xa4097c, 0x2efe19c |
| main+0xe1f170 | AutoAimFromInputDirAngleRad (radians), +0x10c | +0x5bb bit 0 | 0xa40530 |

(main+0xf580a0 returns the angle field's other half at +0x108, probably degrees; only the param's load / visit code calls it, and
calls the two getters above, at 0xe21750 / 0xe21798. The loader itself is around main+0x300baec.)
No other code reads the flags (`ldrb [x, #0x5ba / #0x5bb]` only in these getters), so every read of the two values
goes through them. The 3 game calls (the two distance ones get the param from `main+0xa43560(player)`):

- 0xa4097c: `dist - radius` to the enemy; `> AutoAimStartDist` -> no snap.
- 0x2efe19c: distance to the target; `> AutoAimStartDist` -> no snap.
- 0xa40530: `|angle between stick direction and enemy| > AutoAimFromInputDirAngleRad` -> no snap.

With both 0.0 (the mod) no enemy passes, so the attack keeps the stick direction.

## Our option (runtime, live)

"Snap to target" (menu Controls tab, next to Walk button speed; settings `[move] snap_to_target = 1 / 0`, default 1 =
the game's own; Tune `snapTarget`, the last field). Hooks on the two getters: the original runs, then, while the
option is off and the call returns to one of the 3 game calls (main+0xa40980, 0xa40534, 0x2efe1a0), the result is
replaced by main+0x3e5fd20 (16 zero bytes in main's read-only data) = the game reads 0.0, as with the mod. The param
and its load / copy code are left alone. Takes effect on the next attack (live, no area load).

- Hookshot / Triforce: HSML detours `f_80e47130` / `f_80e3f170` (hs_rt.cpp D_snapDist / D_snapAngle). Checked offline:
  both are in Triforce.exe's symbols with movable prologues, and the recompiled callers call them directly
  (`call` to the f_ start at host +0x877 / +0xb06 / +0x3e6 of f_80a60810 / f_80a602e0 / f_82f1e0b0), so not inlined.
- Switch: exlaunch trampoline hooks at the same offsets (hooks_switch.inc); the return address from
  `__builtin_return_address` (the hook is a plain branch at the entry, so LR is the game's call).
- Fingerprints (SnapInit, main.cpp): the getters' flag loads, the 3 `bl` words, the zero bytes. On a mismatch only the
  option is off (logged), the rest of the mod stays on.

Proven statically: the file diff, the size table diff, the getters / fields / callers above. Not proven: that these
values are all of "snap to target" in play (the mod changes nothing else, so the option does what the mod does), the
crash cause (size table, see above), and the Switch hook (built, not run).

## The fallback that was not needed

Building the change into our romfs: our Player_Adult pack's PlayerGameParam with the two keys, plus Player_Child /
Player_Base packs (whole packs, ~1 MB each unpacked) and our size table with >= 14748 for the bgyml and the packs'
new sizes. Not a live toggle (the pack is read when Link loads) and two more packs to keep in step with game updates.
