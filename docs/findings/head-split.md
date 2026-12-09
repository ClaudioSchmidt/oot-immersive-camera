# Head split (phase 2): what shares meshes / materials with the cap, fringe and earrings

2026-11-17. Read from the game files (romfs of Hookshot), nothing tried in game yet.
Scripts (local, `work/tools/`): `shapes.py <bfres>` (meshes, materials, skin bones), `split_scan.py <bfres> [prefix..]`
(triangles head / tunic / seam per mesh, LOD 0), `byml.py <pack> <name-part>` (dump BYML files from an actor pack).
Unpacked files: `work/models/*.bfres`, `work/models/armor/` (tunic models, actor packs, JSON dumps).

"Head" = vertex weights fully on Head, Head_2, Ph_Cap_*, Ph_HatFringe*, Ph_HatString*, Ph_Earing*, Ph_Feather*, Ear_*.
"Seam" = triangles with some vertices on head bones and some on Neck / Spine_2 / collar: stay with the tunic.

## Which models Link wears

| Model (Model/*.bfres.zs) | What | Head parts in it |
|---|---|---|
| Player_Adult | body + Kokiri tunic | yes (table below) |
| Player_Child | body + tunic (only tunic young Link has) | yes |
| Armor_Adult_Goron | Goron tunic: only clothing, 8 meshes, 168 bones, bound to his skeleton by bone name | yes |
| Armor_Adult_Zora | Zora tunic: same, 8 meshes, 178 bones | yes |
| Armor_Adult_Normal, Armor_Adult/Child_Default_Head | dummies (one `dummy__Mt_Hair` mesh) | no |
| Armor_Child_Mask_* (Keaton, Skull, Bunny, ...), Armor_Adult_GlassTruth | masks / Lens of Truth, whole models | whole model is head: flag all its materials, no split (not in spec yet) |
| Player_Adult_Dark (Dark Link), Player_Child_Op (opening) | not the player | no |

Tunic colour is NOT a material anim on Player_Adult: Goron / Zora are their own models with their own textures
(`Tex/Mt_Angin_Armor_Adult_Goron_Alb` ...).

## Meshes to split (LOD 0 triangles)

Player_Adult (25 meshes, 24 materials, 3 LODs):

| Mesh | Material | head | tunic | seam |
|---|---|---|---|---|
| Hood_A_low | Mt_Vest | 3662 | 10562 | 0 |
| Hood_B_low | Mt_Angin | 1653 | 3444 | 328 |
| Hood_Angin_Parts_low | Mt_Angin_Acs_AlphaMask | 1344 | 1160 | 0 |
| Angin_Shirt_Rope_low (cap tip, Ph_Cap_2-6; missing in the spec's list) | Mt_Angin_Acs | 1294 | 3550 | 0 |
| Belt_Pattrn_low (hat string, feather root) | Mt_Leater_Upper | 1728 | 4342 | 42 |
| Belt_Shlder_Metal_Tome_low (earrings) | Mt_Leather_Upper_Metal | 256 | 260 | 0 |

Player_Child (25 meshes, 25 materials, 3 LODs, no earrings):

| Mesh | Material | head | tunic | seam |
|---|---|---|---|---|
| Head_Band | Mt_Cloth | 1718 | 3586 | 0 |
| Angin_Parts_Collar_R | Mt_Cloth_Parts | 1336 | 3202 | 0 |
| Angin_Knot_Head_Band | Mt_Cloth_Parts_AlphaMask | 1740 | 1428 | 0 |
| Boots_Cover (hat string, feather leather) | Mt_Leather | 1270 | 6738 | 0 |
| Cloth_Band_Leather | Mt_Band | 2121 | 0 | 0: already alone, flag only |

Armor_Adult_Goron (8 meshes, 8 materials, 10 LODs):

| Mesh | Material | head | tunic | seam |
|---|---|---|---|---|
| Pg_HoodLether_B_low | Mt_Vest | 3317 | 9301 | 0 |
| Pg_Hood_low1 | Mt_Leather | 1486 | 6066 | 194 |
| Pg_Buckle_low | Mt_HoodAcs | 1076 | 125 | 0 |
| Pg_Hood_Lether_A_low | Mt_Beads_A | 835 | 1727 | 0 |
| Pg_Lether_Upper_low (earrings) | Mt_Leather_Upper_Metal | 256 | 167 | 0 |
| Pg_Inner_low | Mt_Inner | 0 | 3151 | 655 (neck; no split) |

Armor_Adult_Zora (8 meshes, 8 materials, 9 LODs):

| Mesh | Material | head | tunic | seam |
|---|---|---|---|---|
| Hood_Paterrm_low | Mt_Vest | 5118 | 11816 | 0 |
| Hood_Base_low | Mt_Angin | 1710 | 4022 | 330 |
| Belt_Pattrn_low | Mt_Leater_Upper | 1244 | 4342 | 42 |
| Angin_Upper_Rope_low1 | Mt_Angin_Acs | 940 | 548 | 0 |
| Flake_Parts_low | Mt_Parts | 764 | 2944 | 0 |
| Belt_Shlder_Metal_Tome_low (earrings) | Mt_Leather_Upper_Metal | 256 | 268 | 0 |
| Feather | Mt_Feather | 36 | 0 | 0: alone, flag only |

Already hidden whole today (faceShadow / hoodShadow): face, eyes, eyebrows, lashes, hair, feather of Player_*.

## The game hides Player_Adult material groups under Goron / Zora

`Pack/Actor/Armor_Adult_{Goron,Zora}.pack` -> `Component/ArmorParam/Armor_*.bgyml`:
`HideMaterialGroupNameList: G_Body, G_Angin, G_Angin_Acs, G_Vest, G_Leater_Upper, G_Feather`.
Groups are defined in `Pack/Actor/Player_Adult.pack` -> `Component/EquipmentUserParam/Player_Adult.bgyml`,
`HiddenMaterialGroupList`:

| Group | Materials |
|---|---|
| G_Body | Mt_Inner |
| G_Glove | Mt_Glove, Mt_Glove_Metal |
| G_Boots | Mt_Boots, Mt_Boots_Far, Mt_Boots_Metal, Mt_Boots_Far_AlphaMask |
| G_Angin | Mt_Angin |
| G_Angin_Acs | Mt_Angin_Acs, Mt_Angin_Acs_AlphaMask |
| G_Vest | Mt_Vest |
| G_Leater_Upper | Mt_Leater_Upper, Mt_Leather_Upper_Metal |
| G_Feather | Mt_Feather |

Consequence: every new head material copied from Player_Adult must be added to its group's list here, or the green cap
part shows through the Goron / Zora tunic in third person. Player_Child has no tunic swap (its inherited list is
leftover TotK groups).

## Constraints for the split

| Item | Value |
|---|---|
| BFRES version | `00 04 0a 00` (all of these files) |
| Layout | header / CPU part, then memory pool (adult: offset 0x31000, size 0x839000; `ResFile+0xb0` -> pool info: u32 flags, u32 size, u32 offset), then `_RLT` |
| Structs | FMDL: shapes +0x28, shape dict +0x30, materials +0x38, material dict +0x40, u16 counts +0x68/0x6a/0x6c. FSHP 0x60: name +8, FVTX +0x10, meshes +0x18, skin bones +0x20, u16 material +0x52, vbuf +0x56, skin count +0x58, u8 vertex skin count +0x5a, u8 mesh count +0x5b. FVTX 0x58: attribs +8, strides +0x38, u32 buffer offset +0x48, u8 attr count +0x4c, u32 vertices +0x50, u8 skin count +0x54. Mesh 0x38: u32 index offset (in pool) +0x20, prim +0x24 (3 = tris), index fmt +0x28 (1 = u16), count +0x2c, first vertex +0x30 |
| Vertex weights | `_i0/_i1` index the skeleton's matrix-to-bone list (FSKL +0x18); only the first `skin count` slots count (the 4th slot of a 3-influence vertex is junk) |
| Draw flag | per material (`OFF_SHAPE_FLAG` main+0x4f8e00, bit 1 = depth shadow only), so each head part needs its own material |
| Size table (RSTB, decompressed B) | Player_Adult 9148520 (file 8825424), Player_Child 6014992 (5696128), Goron 8525232 (8377632), Zora 8774872 (8627512), `Pack/Actor/Player_Adult.pack` 1024440 (file 1024128: 312 B left, the group-list edit needs an RSTB entry) |
| Tools on disk | `work/tools/SwitchToolbox` (Syroot.NintenTools.NSW.Bfres): support for version 10.4 not checked |
| Runtime | `FindShapes` only scans the player model; the Goron / Zora model is a separate actor (SameBoneModelBindParam `ArmorWolrdMtxBind`) with its own draw unit: needs finding too |

## Distribution: no game files in the release (user, 2026-11-17)

The split `.bfres` files and the edited `Player_Adult.pack` are full copies of Nintendo's data (adult + child + Goron +
Zora about 31 MB, plus the pack). They must not ship in the mod.

| Option | Ships | Note |
|---|---|---|
| **Patcher at install** (pick) | `pack_model.py split` (+ the group-list edit): reads the user's own romfs, writes the mod files on his PC | no game data shipped; `--remove` undoes; one tool for both targets |
| Binary delta (bsdiff / xdelta) | small patches | still holds changed game bytes; breaks on a game update |
| Patch in memory at load | nothing extra | index reorder easy, new meshes / materials / dict entries in RAM hard |
| Modified files in the mod | game files | copyright problem; GameBanana policy note in `..\` |

The patcher must check the source files (size / hash of the known version) and refuse unknown ones.

## Targets

| Part | Emulator (fritchii) / Switch | Hookshot (recomp) |
|---|---|---|
| Patched model files | same bytes | same bytes (same romfs) |
| Getting them loaded | layered romfs (`load\...\romfs\Model`, Switch `OoT-Mods`) | layered too: `<Hookshot>\mods\<name>\romfs\` (from `bin\hookshot.exe` strings + its log, see "The patcher") |
| Shadow flag (`ShapeShadow`, main+0x4f8e00) | Switch build | same code in the DLL; if face / hair are already shadow-only in first person on Triforce, it works there |

## The patcher (2026-11-18, built and checked offline; nothing run in game)

`tools/head_split.py` (also `tools/pack_model.py --split`) reads the user's romfs and writes `work/split/`:

| Output (`work/split/romfs/...`) | What |
|---|---|
| `Model/{Player_Adult,Player_Child,Armor_Adult_Goron,Armor_Adult_Zora}.*.bfres.zs` | per mesh of the tables above, all LODs: head triangles in a new shape `<mesh>__<Mt_X>_Head` with material `<Mt_X>_Head` (copy of Mt_X) |
| `Pack/Actor/Player_Adult.pack.zs` | `HiddenMaterialGroupList`: G_Vest + Mt_Vest_Head, G_Angin + Mt_Angin_Head, G_Angin_Acs + Mt_Angin_Acs_AlphaMask_Head / Mt_Angin_Acs_Head, G_Leater_Upper + Mt_Leater_Upper_Head / Mt_Leather_Upper_Metal_Head |
| `System/Resource/ResourceSizeTable...rsizetable.zs` | game table with 6 entries raised: old entry + growth rounded up to 4 KiB + room (models 2 MiB, pack 256 KiB, the pack's EquipmentUserParam .bgyml 8 KiB) |

`work/split/raw/` holds the decompressed results, `orig/` the sources (for `tools/verify_split.ps1`), `report.json`
the numbers. Before writing anything it checks size + sha256 of every source (`tools/head_split_known.json`: the 4
models, the pack, the size table of the Hookshot romfs, 2026-11) and stops on any other version; it also refuses a
file that already has a `_Head` material. Distribution rule kept: the repo holds code + hashes only.

Decisions (made unattended, 2026-11-18):
- New shapes / vertex buffers / materials go at the END of their arrays (old indices unchanged); a new shape gets its
  own FVTX (copy of the header + own runtime storage, same vertex data in the pool), so shape i <-> vertex buffer i
  stays 1:1 as in the game's files.
- Tunic mesh: indices reordered in place (tunic triangles first), count, submesh count and index-buffer size cut.
  Head indices are new data at the end of the memory pool, 0x100 aligned like the game's (no unaligned buffer starts).
- A LOD without head triangles (Goron Pg_Lether_Upper LOD 8, Zora Belt_Shlder_Metal_Tome LOD 9) gets one degenerate
  triangle (0,0,0) instead of an empty mesh.
- The head shape keeps the original shape's bounding boxes / radii and skin-bone list (shared, read-only): a bigger
  box only costs culling. Material copies keep the original's name hash in the model's shader table (`FMDL+0x48`).
- Size table: entries raised for all 4 models, the pack and the .bgyml inside it (files in a pack have their own
  entries: 9056 for the 2216 B EquipmentUserParam). The entry is a heap budget, not only the file: Triforce
  2026-11-18 crashed on an empty allocation (0x20 B in the .bgyml parse, 0x588 B at Player_Adult's model load) with
  only the file growth added; with the room above it loads the save. Without our table (another mod's table wins)
  the same crash comes back.

### Format notes (BFRES 10.4 as these files use it)

| Item | Value |
|---|---|
| `_RLT` sections | 6, by the region the pointers point INTO: 0 CPU part `[0, end of strings)`, 1 pool index part, 2 pool vertex part, 3 empty, 4 runtime area after the pool (0x120 B, `gfx::MemoryPool` storage: header `+0xa8`, every mesh `+0x08`, FVTX `+0x18`), 5 `_RLT` (empty). Entry: u32 offset, u16 structs, u8 pointers, u8 skipped words |
| Pool | info at `header+0xb0`: u32 flags, u32 size, u64 pointer (relocated by section 1). Index offsets in meshes / FVTX are pool-relative u32 |
| `_STR` | block header +8 = size up to `_RLT` (covers the pool); +0x10 string count; strings u16 length + text + NUL, 2-aligned. New names are appended after the last string |
| Mesh 0x38 | +0 submesh (u32 offset, u32 count), +8 pool storage ptr, +0x10 `gfx::Buffer` storage (0x48 B, zero in file), +0x18 buffer info (u32 size, ...), +0x20 index offset, +0x2c count, +0x30 first vertex, +0x34 submesh count. The three blocks sit together per mesh (submesh, buffer, info) |
| FMAT 0xb0 | 18 pointer fields +0x08..+0x98 (name, render info, shader assign at +0x20, zero runtime blocks at +0x18 / +0x28 / +0x58, sampler dict +0x38 may be shared), u16 index +0xa0. A material's blocks are not contiguous with its neighbours': copy by reachability (blocks only this material reaches, found through the relocation table) |
| ResDic | patricia trie on bits counted from the END of the name (`ref>>3` = char from the end, `ref&7` = bit); `build_dic` reproduces the game's dictionaries bit for bit (checked on every run) |
| Strings in the files | names are inline (`_STR`); SwitchToolbox additionally needs `romfs/Shader/ExternalBinaryString.bfres` for hashed names (shader tables) |

### Verification (2026-11-18)

Three readers: the writer's own `check()` (re-parse after writing), the scan scripts (`work/tools/split_scan.py`,
`shapes.py`) and SwitchToolbox's `Syroot.NintenTools.NSW.Bfres` (`tools/verify_split.ps1`, with the game's external
string table). All four models pass all three.

| Model | File B (in -> out) | .zs B | New shapes / materials | LODs | LOD 0 per split mesh: tunic (seam) + head = original |
|---|---|---|---|---|---|
| Player_Adult | 8825424 -> 8984752 | 3642132 | 6 / 6 | 3 | Hood_A 10562 (0) + 3662, Hood_B 3772 (328) + 1653, Hood_Angin_Parts 1160 + 1344, Angin_Shirt_Rope 3550 + 1294, Belt_Pattrn 4384 (42) + 1728, Belt_Shlder_Metal_Tome 260 + 256 |
| Player_Child | 5696128 -> 5797864 | 2405181 | 4 / 4 | 3 | Head_Band 3586 + 1718, Angin_Parts_Collar_R 3202 + 1336, Angin_Knot_Head_Band 1428 + 1740, Boots_Cover 6738 + 1270 |
| Armor_Adult_Goron | 8377632 -> 8626064 | 2181841 | 5 / 5 | 9-10 | Pg_HoodLether_B 9301 + 3317, Pg_Hood_low1 6260 (194) + 1486, Pg_Buckle 125 + 1076, Pg_Hood_Lether_A 1727 + 835, Pg_Lether_Upper 167 + 256 |
| Armor_Adult_Zora | 8627512 -> 8941696 | 2394105 | 6 / 6 | 9-10 | Hood_Paterrm 11816 + 5118, Hood_Base 4352 (330) + 1710, Belt_Pattrn 4384 (42) + 1244, Angin_Upper_Rope 548 + 940, Flake_Parts 2944 + 764, Belt_Shlder_Metal_Tome 268 + 256 |

All LOD 0 numbers equal the tables above (which were made before the tool, by `split_scan.py`).

| Check | Result |
|---|---|
| Per mesh and LOD: tunic + head triangles = original (as multisets of index triples) | all 136 LODs, own check + SwitchToolbox |
| Head part: every vertex fully head-weighted; tunic part: no all-head triangle left | all; split_scan on the outputs: new shapes 100 % head, tunic shapes 0 head |
| Untouched shapes: index data byte-identical; all vertex data byte-identical | yes |
| Relocation table: every pointer inside its section; dictionaries found by the game's search for every name; shape / material / vertex indices consecutive | yes |
| Runtime storage (mesh gfx buffers / buffer infos / submeshes, FVTX buffers, FMAT zero blocks) not shared between any two entries | yes |
| Material copy = original (textures, samplers, shader assign / options, render infos, params, param data, volatile flags) | SwitchToolbox, all 21 copies |
| Pack: only the one .bgyml changed, other 501 files byte-identical; BYML writer reproduces all 290 .bgyml of the pack byte-exact before the edit; new list re-read with `work/tools/byml.py` | yes |
| Size table: only the 5 entries changed (219968 entries) | yes |
| Unknown source version refused (one byte changed) | yes |

### How Hookshot loads mod files (from `<Hookshot>\bin\hookshot.exe` strings and `logs\hookshot_log.txt`, nothing run)

- Mods folder `<Hookshot>\mods\<name>\romfs\` layered over the romfs (`mods: %d mods from %s: %zu RomFS entries`,
  `mods: none in %s (a mod: <name>\romfs)`); a folder whose name starts with `_` is off; exefs patches are ignored.
  So `pack_model.py --split --install --hookshot` copies into `mods\Immersive First Person\romfs\` (next to its
  `hookshot\` DLL folder).
- Size table: strings `fs: RomFS resource table %s`, `rsizetable.mod.zs` (in a cache / prompts folder): it may build
  its own merged table. Not known whether a mod's own `System\Resource\ResourceSizeTable*` is used.

### Untested / open

- In game (Triforce v0.4.0, 2026-11-18, adult save, Kokiri tunic): the pack and Player_Adult load, the game runs,
  the mod finds the 6 `_Head` shapes (kind 3). Not yet looked at: the cap in first person / Watch from behind,
  Player_Child, the Goron / Zora tunics, other LODs at distance.
- Triforce logs to stderr when it has a console (`triforce_log.txt` only when started from Explorer); it asks about
  its v0.5.0 update at every start (No = later).
- Material animations that target Mt_X by name do not reach Mt_X_Head (unknown whether the tunic has any).
- Size table conflicts: fritchii takes the first mod folder's table by name (`00-0-Hero-Compat` wins over
  `oot-first-person`), so with the Hero mod the raised entries are lost; Goron / Zora / the pack then exceed the
  game's entries. Fix: merge into build_compat.py's table, or check whether the game really refuses bigger files.
- `--install` (fritchii WMI copy) and `--hookshot` copy paths are written but were not run (out of scope tonight).
- Runtime flagging (`src/main.cpp`): Mt_*_Head of Player_*; Goron / Zora are separate actors (own draw unit).
- Child: Cloth_Band_Leather (Mt_Band) and Zora Feather (Mt_Feather) need no split: flag the existing material. 1.12.10:
  Cloth_Band_Leather is kind 3 at runtime (HEADWHOLE_PREFIX; before it stayed visible, the green band left on young
  Link, user 2026-11-18). Zora Feather: covered by the "Feather" prefix only if the Zora tunic actor is flagged at all.

## Open

- Masks / Lens of Truth: flag whole models in first person? (spec A3 says no own head geometry in view.)
- Seam triangles at the neck: kept with the tunic; check in game whether they reach the near plane.
- 2026-11-18: a brown polygon line at the back of the upper neck stayed with Hide head parts (adult). Cause (split_scan):
  `Belt_Pattrn` (hat string, `Mt_Leater_Upper`) has 42 seam triangles on Head_2 / Neck only. `SEAM_TO_HEAD` in
  head_split.py moves every Belt_Pattrn triangle with some head weight into the head part (adult 1728 -> 1770, Zora
  1244 -> 1286 at LOD 0; both checks OK). Hood_B / Hood_Base seam (328 / 330: Spine_2, Neck, collar bones) stays: it
  is the collar. Goron `Pg_Hood_low1` (`Mt_Leather`, 194 seam) may show the same; untested. In game 2026-11-18: line gone (adult).

## Model mods (Linkle, 2026-12-09; offline only, nothing run in game)

A mod that replaces Link's model (LinkleConversion: Player_Adult, Player_Child, Armor_Adult_Goron = her adult model,
Player_Adult.pack) and IC's patched copies cannot both win: the game takes one copy per file. hide_head.py now starts
from the copy the game would use and patches that one:

- **Which copy**: Longshot: the profile's mods that are on, in its order, the later one wins (`mod.toml` `order`
  schema: "loads after them and wins a file they also have"). Other ports: the folders beside IC's by name, the later
  wins too (Triforce: LinkleConversion's size table over Immersive Camera's, 2026-12-09; Immersive First Person's over
  Disable snap-to-target's, 2026-11-20; Hookshot logs the same loader lines: assumed). (fritchii: first wins, line
  above; its install path is `--install`, not this.)
- **Check**: the game's files stay pinned by sha256 (1.1.1). A mod's model is checked by structure: `targets_in` picks
  the TARGETS list whose shapes are all in it (Linkle's Goron file matches Player_Adult's), then split + check as for
  the game's. Not known -> that model is not patched and any copy of IC's removed (the mod's own model shows).
- **Linkle's files differ from the game writer's**: `_STR` block size stale (0x83c088 in a 1.5 MB file), string table
  end odd (Goron copy), parts taken out as one degenerate triangle (Hood_B, Hood_Angin_Parts, Belt_Pattrn; child
  Head_Band, Angin_Parts_Collar_R): `split(foreign=True)` sets the size again, pads one byte, leaves empty shapes as
  they are. Her meshes also hold a real (0,0,0) triangle; check() no longer takes it for the no-head placeholder.
- **Pack**: pack_edit on her pack, only the materials actually split (3 of 6 adult).
- **Head bones** (user in game 2026-12-09 21:15, Triforce, Hide head preview in third person: only forehead and hair
  hidden; braids, eyes, lower face, hood stayed): her face, eyes, braids and hood are all in Hood_A (25551 triangles,
  one material, Mt_Vest); the other meshes are one-triangle stubs. They hang on 98 bones under Head that HEAD does
  not match (Face_Root, Eyeball_*, Eyelid_*, Lip_*, Cheek_*, Nose, Hair_Root, Ph_FrontHair_*, Ph_BackHair_*,
  Ph_SideHairAdult_*); Link keeps those in meshes of their own (kind 1 / 2). Mod files: every bone under Head counts
  (`Res.wide_head`, skeleton parents from the FSKL bone array, stride 0x58, parent at +0x22). Hood_A: head 5775 ->
  10813, seam 3777 -> 935. Game files: HEAD as before (output byte-identical).
- **Hood** (user 21:25: all hidden but the upper hood; neck staying is fine): her hood is skinned half to Head, half
  to Spine_2 (it does not turn with the head), so its triangles are seam. Mod files: a seam triangle with head weight
  >= 0.25 (`SEAM_CUT_FOREIGN`) goes to the head: +570 (lowest y 1.313; chin 1.36); the neck / collar ring (199 below
  0.1, y 1.24..1.34) stays. Hood_A head 11383. Child: Angin_Knot_Head_Band all head (5978).
- **Other meshes** (user 21:35: adult good; young Linkle kept her cap and braids): hers are in Pants_Stitch_low
  (22152 triangles, 81 % Head_2) and String_Back_1, not in Link's TARGETS. Mod files: `extra_targets` adds every
  other mesh with head triangles, except names the mod hides at runtime anyway (FACE_PREFIX / HOOD_PREFIX of
  src/model.inc). Child: Pants_Stitch_low head 21166, String_Back_1 head 695. pack_edit leaves out a material in no
  group (Player_Adult.pack only).
- **Young Linkle's own model** (user 21:40: no change for young): her Player_Child.pack's ModelInfo names
  Model/Npc_Kokiri_WC_002.Player_Linkle_Child.bfres (in her mod; not in the game), so Player_Child.bfres is not drawn
  (IC log: body shapes Bead, Flower_D, HairBase_Bottom, ...). `extra_sources`: every model a mod's Player_Adult /
  Player_Child pack names besides OUTPUTS, when a mod ships it, is patched too (Flower_D: cap and front braids, head
  21166; Bead head 695; HairBase_Bottom is kind 2, hidden at runtime). Its size table entry: floor; no entry: left
  out. Output / undo: model files in the output not written this run go (the mod ships no romfs).
- **Size table**: the model mod's own when it ships one (the Linkle in Triforce does, 2026-12-09: 103 entries differ
  from the game's; the research copy has none), else the game's. Ours must win, so it carries hers: 102 of the 103
  kept, the 103rd is Player_Adult.pack, raised by us. Entries for her files: at least the new size + the margin.
- **Order**: Longshot puts a newly added mod after IC, so its files would win. hide_head.py moves IC right after the
  last mod it took a file from (`Longshot.exe mod order <id> --to N`, 1-based). Other ports: a warning when that mod
  sorts after IC's folder, with the rename (e.g. `0 LinkleConversion`).
- Triforce 2026-12-09 21:00 (user): crash 3 s after start in nvwgf2umx.dll (NVIDIA D3D12, from dxgi on an nvoglv64
  thread), "while it prepared the shaders". That run used none of IC's patched files: LinkleConversion sorts after
  Immersive Camera, so her models, pack and size table won (log: `rsizetable.zs <- ...\LinkleConversion\...`).
- Offline: without a model mod, output byte-identical to the previous version (6/6). With Linkle: 6 files, check OK
  against her files, pack 502 files with only EquipmentUserParam changed. In game: untested (hair / face of hers may
  need more materials hidden).
