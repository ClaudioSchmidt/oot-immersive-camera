"""Head split (phase 2): move the head triangles of the tunic meshes into own shapes with own material copies.

Reads the user's own game files (romfs), writes modded files; ships no game data.

  python tools/head_split.py                       # all models, romfs from ROMFS below, output to work/split/
  python tools/head_split.py --romfs D:\\...\\romfs --out work/split Player_Adult Player_Child
  python tools/head_split.py --check work/split/raw/Player_Adult.bfres --orig work/models/Player_Adult.bfres

For each mesh in TARGETS (all LODs) the triangles whose three vertices are fully weighted to head bones move into a
new shape `<mesh>__<Mt_X>_Head` with a new material `<Mt_X>_Head` (copy of Mt_X); seam triangles stay with the tunic,
except in SEAM_TO_HEAD meshes, where any triangle with some head weight goes to the head.

How the file is changed (BFRES 10.4, Switch layout; see docs/findings/head-split.md "The patcher"):
- tunic mesh: its index range is reordered in place (tunic triangles first, head triangles after) and its count cut.
- head mesh: its indices go into new space appended to the memory pool (0x100 aligned, as the game's own).
- new FSHP / FVTX / FMAT entries are appended to copies of the model's shape / vertex / material arrays; FVTX and
  FMAT copies get their own copies of every block only they reach (runtime storage such as gfx buffers / samplers
  included), shared blocks (strings, the model's shader table) stay shared.
- new names go at the end of the string table, dictionaries are rebuilt (checked against the original ones), the
  relocation table (_RLT) is rebuilt from the full pointer set.
"""
import argparse, bisect, hashlib, json, os, re, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROMFS = r'D:\Gaming\EmulationLibrary\Switch 2\Hookshot\romfs'
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

HEAD = re.compile(r'^(Head|Head_2|Ph_Cap_.*|Ph_HatFringe.*|Ph_HatString.*|Ph_Earing.*|Ph_Feather.*|Ear_[LR])$')

# 1.12.8: meshes whose seam triangles (some head weight) go to the head part: the hat string (Belt_Pattrn, brown leather,
# 42 seam triangles on Head_2 / Neck) left a line at the back of the neck with Hide head parts. Not Hood_B / Hood_Base:
# their seam is the tunic collar (Spine_2, Neck, collar bones), moving it would cut a hole into the collar
SEAM_TO_HEAD = {'Belt_Pattrn_low'}


def seam_to_head(shape):
    return shape.split('__')[0] in SEAM_TO_HEAD


# model -> [(mesh, material)] to split (docs/findings/head-split.md tables)
TARGETS = {
    'Player_Adult': [('Hood_A_low', 'Mt_Vest'), ('Hood_B_low', 'Mt_Angin'),
                     ('Hood_Angin_Parts_low', 'Mt_Angin_Acs_AlphaMask'), ('Angin_Shirt_Rope_low', 'Mt_Angin_Acs'),
                     ('Belt_Pattrn_low', 'Mt_Leater_Upper'), ('Belt_Shlder_Metal_Tome_low', 'Mt_Leather_Upper_Metal')],
    'Player_Child': [('Head_Band', 'Mt_Cloth'), ('Angin_Parts_Collar_R', 'Mt_Cloth_Parts'),
                     ('Angin_Knot_Head_Band', 'Mt_Cloth_Parts_AlphaMask'), ('Boots_Cover', 'Mt_Leather')],
    'Armor_Adult_Goron': [('Pg_HoodLether_B_low', 'Mt_Vest'), ('Pg_Hood_low1', 'Mt_Leather'),
                          ('Pg_Buckle_low', 'Mt_HoodAcs'), ('Pg_Hood_Lether_A_low', 'Mt_Beads_A'),
                          ('Pg_Lether_Upper_low', 'Mt_Leather_Upper_Metal')],
    'Armor_Adult_Zora': [('Hood_Paterrm_low', 'Mt_Vest'), ('Hood_Base_low', 'Mt_Angin'),
                         ('Belt_Pattrn_low', 'Mt_Leater_Upper'), ('Angin_Upper_Rope_low1', 'Mt_Angin_Acs'),
                         ('Flake_Parts_low', 'Mt_Parts'), ('Belt_Shlder_Metal_Tome_low', 'Mt_Leather_Upper_Metal')],
}
# decompressed size, sha256 of the game version this was made for (Hookshot romfs, 2026-11)
KNOWN_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'head_split_known.json')
SUFFIX = '_Head'


def romfs_name(model):
    return f'Model/{model}.{model}.bfres.zs'


class Bad(Exception):
    pass


def align(x, a):
    return (x + a - 1) & ~(a - 1)


# ---------------------------------------------------------------- reading
class Res:
    def __init__(self, d):
        self.d = d = bytes(d)
        if d[:8] != b'FRES    ':
            raise Bad('not a Switch BFRES')
        if d[8:12] != b'\x00\x04\x0a\x00':
            raise Bad(f'BFRES version {d[8:12].hex(" ")}, made for 00 04 0a 00')
        self.rlt = self.u32(0x18)
        if d[self.rlt:self.rlt + 4] != b'_RLT' or self.u32(0x1c) != len(d):
            raise Bad('relocation table / file size do not match')
        n = self.u32(self.rlt + 8)
        self.secs = [list(struct.unpack_from('<QIIII', d, self.rlt + 0x10 + 0x18 * i)) for i in range(n)]
        eo = self.rlt + 0x10 + 0x18 * n
        self.slots = {}  # slot offset -> section
        for si, (_, _, _, ei, ec) in enumerate(self.secs):
            for i in range(ei, ei + ec):
                off, sc, oc, pad = struct.unpack_from('<IHBB', d, eo + 8 * i)
                for a in range(sc):
                    for b in range(oc):
                        self.slots[off + 8 * (a * (oc + pad) + b)] = si
        self.str0 = d.index(b'_STR')
        self.pool_info = self.u64(0xb0)
        self.pool_size, self.pool = self.u32(self.pool_info + 4), self.u32(self.pool_info + 8)
        self.mdl = self.u64(0x28)
        if d[self.mdl:self.mdl + 4] != b'FMDL':
            raise Bad('no FMDL')
        m = self.mdl
        self.vtx, self.shp, self.mat = self.u64(m + 0x20), self.u64(m + 0x28), self.u64(m + 0x38)
        self.nvtx, self.nshp, self.nmat = self.u16(m + 0x68), self.u16(m + 0x6a), self.u16(m + 0x6c)
        self.skl = self.u64(m + 0x18)

    def u8(self, o): return self.d[o]
    def u16(self, o): return struct.unpack_from('<H', self.d, o)[0]
    def u32(self, o): return struct.unpack_from('<I', self.d, o)[0]
    def u64(self, o): return struct.unpack_from('<Q', self.d, o)[0]

    def s(self, o):
        return self.d[o + 2:o + 2 + self.u16(o)].decode() if o else ''

    def dic(self, o):
        return [self.s(self.u64(o + 8 + 0x10 * (i + 1) + 8)) for i in range(self.u32(o + 4))] if o else []

    def shape_names(self): return [self.s(self.u64(self.shp + 0x60 * i + 8)) for i in range(self.nshp)]
    def mat_names(self): return [self.s(self.u64(self.mat + 0xb0 * i + 8)) for i in range(self.nmat)]

    def meshes(self, si):
        o = self.shp + 0x60 * si
        return [self.u64(o + 0x18) + 0x38 * k for k in range(self.u8(o + 0x5b))]

    def indices(self, me):
        if self.u32(me + 0x24) != 3 or self.u32(me + 0x28) != 1:
            raise Bad(f'mesh {me:#x}: not u16 triangles')
        n = self.u32(me + 0x2c)
        return list(struct.unpack_from(f'<{n}H', self.d, self.pool + self.u32(me + 0x20)))

    heads = None   # set of bone names that count as head (wide_head()); None: HEAD

    def under_head(self):
        """names of Head and every bone below it (FSKL bone array +0x10, stride 0x58, parent s16 at +0x22)"""
        names = self.dic(self.u64(self.skl + 8))
        arr = self.u64(self.skl + 0x10)
        if any(self.s(self.u64(arr + 0x58 * i)) != n for i, n in enumerate(names)):
            raise Bad('skeleton bone array not as known')
        par = [struct.unpack_from('<h', self.d, arr + 0x58 * i + 0x22)[0] for i in range(len(names))]
        if 'Head' not in names or par[0] != -1 or any(not -1 <= q < len(names) for q in par):
            raise Bad('skeleton without Head or parents out of range')
        out = set()
        for i in range(len(names)):
            j, seen = i, 0
            while j >= 0 and seen <= len(names):
                if names[j] == 'Head':
                    out.add(names[i])
                    break
                j, seen = par[j], seen + 1
        return out

    def wide_head(self):
        """a model mod's file (Linkle 2026-12-09): her face, eyes, braids and hood are in one mesh (Hood_A, 25551 tri,
        one material) on the face / eye / mouth / hair bones under Head, which Link keeps in meshes of their own (kind 1 /
        2 at runtime). So every bone under Head counts as head there."""
        self.heads = self.under_head()
        return self

    def head_weights(self, vi):
        """head weight 0..1 of every vertex of FVTX vi (only the first `skin count` influences count)."""
        d, v = self.d, self.vtx + 0x58 * vi
        bones = self.dic(self.u64(self.skl + 8))
        m2b = self.u64(self.skl + 0x18)
        ishead = {}
        attrs = {}
        a = self.u64(v + 8)
        for i in range(self.u8(v + 0x4c)):
            o = a + 0x10 * i
            attrs[self.s(self.u64(o))] = (self.u32(o + 8) & 0xffff, self.u16(o + 0xc), self.u16(o + 0xe))
        FMT = {0x1503: '4H', 0x1501: '4H', 0x0b03: '4B', 0x0b01: '4B', 0x0903: '2B', 0x0901: '2B', 0x0203: 'B',
               0x0201: 'B', 0x0a03: 'H', 0x0a01: 'H', 0x1203: '2H', 0x1201: '2H'}
        nskin = self.u8(v + 0x54)
        n = self.u32(v + 0x50)
        strides = self.u64(v + 0x38)
        boff = self.u32(v + 0x48)
        # buffer offsets: buffers follow each other in the pool, each aligned (as written by the game's tools)
        if nskin == 0:
            return [0.0] * n
        out = []
        cols = []
        for ia, wa in (('_i0', '_w0'), ('_i1', '_w1')):
            if ia not in attrs:
                continue
            fi, oi, bi = attrs[ia]
            if bi != 0 or fi not in FMT:
                raise Bad(f'vertex {vi}: attribute {ia} format {fi:#x} buffer {bi}')
            w = attrs.get(wa)
            if w and (w[2] != 0 or w[0] not in FMT):
                raise Bad(f'vertex {vi}: attribute {wa} format {w[0]:#x} buffer {w[2]}')
            cols.append((FMT[fi], oi, w and FMT[w[0]], w and w[1]))
        stride = self.u32(strides)
        base = self.pool + boff
        for k in range(n):
            o = base + k * stride
            ids, ws = [], []
            for fi, oi, fw, ow in cols:
                ix = struct.unpack_from('<' + fi, d, o + oi)
                ids += ix
                if fw:
                    ws += [x / (65535 if fw[-1] == 'H' else 255) for x in struct.unpack_from('<' + fw, d, o + ow)]
                else:
                    ws += [1.0] + [0.0] * (len(ix) - 1)
            ids, ws = ids[:nskin], ws[:nskin]
            hw = 0.0
            for i, w in zip(ids, ws):
                if w:
                    h = ishead.get(i)
                    if h is None:
                        b = bones[self.u16(m2b + 2 * i)]
                        h = ishead[i] = b in self.heads if self.heads is not None else bool(HEAD.match(b))
                    if h:
                        hw += w
            out.append(hw / max(1e-9, sum(ws)))
        return out


# a model mod's seam triangles with at least this much head weight go to the head (Linkle 2026-12-09: her hood is
# skinned half to Head, half to Spine_2; 0.25 takes the hood above the chin, 570 triangles, lowest y 1.313 against the
# chin's 1.36, and leaves the neck and collar ring)
SEAM_CUT_FOREIGN = 0.25


def classify(res, si, seam_head=False):
    """per LOD: (tunic tris, head tris, seam count) as lists of index triples, original order kept.
    seam_head: True: seam triangles (some head weight) go to the head; a number: those with at least that much head
    weight do; seam count = how many moved."""
    vi = res.u16(res.shp + 0x60 * si + 0x56)
    hw = res.head_weights(vi)
    out = []
    for me in res.meshes(si):
        ix, first = res.indices(me), res.u32(me + 0x30)
        tunic, head, seam = [], [], 0
        for t in range(0, len(ix), 3):
            tri = ix[t:t + 3]
            h = [hw[first + j] for j in tri]
            if min(h) >= 0.999:
                head.append(tri)
            elif (seam_head is True and max(h) > 0.001) or (seam_head is not True and seam_head and max(h) >= seam_head):
                head.append(tri)
                seam += 1
            else:
                tunic.append(tri)
                seam += max(h) > 0.001
        out.append((tunic, head, seam))
    return out


# ---------------------------------------------------------------- dictionary (ResDic, patricia trie on bits from the end)
def _bit(key, ref):
    c, b = ref >> 3, ref & 7
    return (key[len(key) - c - 1] >> b) & 1 if c < len(key) else 0


def build_dic(names):
    """-> list of (refbit, left, right) for root + names (root refbit 0xffffffff)."""
    keys = [b''] + [n.encode() for n in names]
    ent = [[-1, 0, 0]]  # ref (signed), children

    def find(key):
        node, child = 0, ent[0][1]
        while ent[node][0] < ent[child][0]:
            node, child = child, ent[child][1 + _bit(key, ent[child][0])]
        return child

    for i in range(1, len(keys)):
        k = keys[i]
        other = keys[find(k)]
        if other == k:
            raise Bad(f'duplicate dictionary name {k}')
        ref = 0
        while _bit(k, ref) == _bit(other, ref):
            ref += 1
        node, child = 0, ent[0][1]
        while ent[node][0] < ent[child][0] < ref:
            node, child = child, ent[child][1 + _bit(k, ent[child][0])]
        e = [ref, 0, 0]
        e[1 + _bit(k, ref)] = i
        e[2 - _bit(k, ref)] = child
        ent.append(e)
        if node == 0:
            ent[0][1] = i
        else:
            ent[node][1 + _bit(k, ent[node][0])] = i
    return [(r & 0xffffffff, l, rr) for r, l, rr in ent]


def dic_lookup(d, o, name, s):
    """search a written dictionary like the game does -> index or -1."""
    u16 = lambda x: struct.unpack_from('<H', d, x)[0]
    u32 = lambda x: struct.unpack_from('<i', d, x)[0]
    e = lambda i: o + 8 + 0x10 * i
    key = name.encode()
    node, child = 0, u16(e(0) + 4)
    while u32(e(node)) < u32(e(child)):
        node, child = child, u16(e(child) + 4 + 2 * _bit(key, u32(e(child))))
    return child - 1 if s(struct.unpack_from('<Q', d, e(child) + 8)[0]) == name else -1


# ---------------------------------------------------------------- relocation table
def rlt_encode(sl):
    """sorted slot offsets -> entries (offset, structs, ptrs, pad), each slot exactly once."""
    out, i, n = [], 0, len(sl)
    while i < n:
        off, oc = sl[i], 1
        while i + oc < n and oc < 255 and sl[i + oc] == off + 8 * oc:
            oc += 1
        sc, pad, j = 1, 0, i + oc
        while j + oc <= n and sc < 0xffff:
            p = pad
            if sc == 1:
                if (sl[j] - off) % 8:
                    break
                p = (sl[j] - off) // 8 - oc
                if not 0 <= p <= 255:
                    break
            start = off + 8 * sc * (oc + p)
            if any(sl[j + k] != start + 8 * k for k in range(oc)):
                break
            pad, sc, j = p, sc + 1, j + oc
        out.append((off, sc, oc, pad))
        i = j
    return out


def rlt_decode(entries):
    r = []
    for off, sc, oc, pad in entries:
        for a in range(sc):
            for b in range(oc):
                r.append(off + 8 * (a * (oc + pad) + b))
    return r


# ---------------------------------------------------------------- the split
def targets_in(src, model):
    """The (mesh, material) pairs to split in this file: the model's own list when all its shapes are there, else the
    first other list whose shapes all are (a model mod may ship a copy of another model under this name: Linkle's
    Armor_Adult_Goron is her adult model). -> (list, the model the list is from) or (None, None)."""
    names = set(Res(src).shape_names())
    for m in ([model] if model in TARGETS else []) + [k for k in TARGETS if k != model]:
        if all(f'{mesh}__{mat}' in names for mesh, mat in TARGETS[m]):
            return TARGETS[m], m
    return None, None


# shapes the mod hides at runtime by name anyway (src/model.inc FACE_PREFIX, HOOD_PREFIX: kind 1 / 2)
RUNTIME_PREFIX = ('Eye', 'Face_', 'Lower_Eyelid', 'Upper_Eyelid', 'Teeth', 'C_Eye', 'Mouth', 'Tongue', 'Feather', 'Hair')


def extra_targets(src, have):
    """a model mod's other meshes with head triangles (wide_head, SEAM_CUT_FOREIGN), as (mesh, material) pairs, not in
    `have` and not hidden at runtime by name (Linkle 2026-12-09: young Linkle's braids and cap are in Pants_Stitch_low,
    22152 triangles, 81 % Head_2)"""
    res = Res(src).wide_head()
    names, mats = res.shape_names(), res.mat_names()
    done = {f'{m}__{t}' for m, t in have}
    out = []
    for si, n in enumerate(names):
        if n in done or n.endswith(SUFFIX) or n.startswith(RUNTIME_PREFIX) or '__' not in n:
            continue
        mesh, mat = n.rsplit('__', 1)
        if mats[res.u16(res.shp + 0x60 * si + 0x52)] != mat:
            continue
        if res.u16(res.shp + 0x60 * si + 0x58 + 4) != 0 or any(res.u16(me + 0x34) != 1 for me in res.meshes(si)):
            continue   # key shapes / several submeshes: not handled by split
        if any(head for _, head, _ in classify(res, si, SEAM_CUT_FOREIGN)):
            out.append((mesh, mat))
    return out


def split(src, model, log, targets=None, foreign=False):
    """foreign: a file from another mod (not the game's own, which head_split_known.json pins): checks that only hold
    for the game's writer are relaxed where the patcher rewrites the field anyway"""
    res = Res(src)
    if foreign:
        res.wide_head()
    d = res.d
    targets = targets or TARGETS[model]
    snames, mnames = res.shape_names(), res.mat_names()
    if res.dic(res.u64(res.mdl + 0x30)) != snames or res.dic(res.u64(res.mdl + 0x40)) != mnames:
        raise Bad('dictionaries not in array order')
    # self-check of the dictionary builder on the game's own dictionaries
    for dic_o, names in ((res.u64(res.mdl + 0x30), snames), (res.u64(res.mdl + 0x40), mnames)):
        mine = build_dic(names)
        theirs = [(res.u32(dic_o + 8 + 0x10 * i), res.u16(dic_o + 12 + 0x10 * i), res.u16(dic_o + 14 + 0x10 * i))
                  for i in range(len(names) + 1)]
        if mine != theirs:
            raise Bad('dictionary builder does not reproduce the game dictionary')
    # self-check of the relocation encoder
    for si in range(len(res.secs)):
        ss = sorted(k for k, v in res.slots.items() if v == si)
        if rlt_decode(rlt_encode(ss)) != ss:
            raise Bad('relocation encoder round trip failed')
    sec_of = lambda v: next(i for i, (_, o, sz, _, _) in enumerate(res.secs) if o <= v < o + sz)
    for k, si in res.slots.items():
        v = res.u64(k)
        if v and sec_of(v) != si:
            raise Bad(f'slot {k:#x} -> {v:#x} not in its section {si}')
    cpu_end = res.secs[0][1] + res.secs[0][2]
    rt0, rt_size = res.secs[4][1], res.secs[4][2]
    if not (res.secs[1][1] == res.pool and res.secs[2][1] + res.secs[2][2] == res.pool + res.pool_size == rt0
            and res.secs[5][1] == res.rlt == rt0 + rt_size and res.secs[3][2] == 0 and res.secs[5][2] == 0):
        raise Bad('section layout differs from the known one: ' + str([(hex(s[1]), hex(s[2])) for s in res.secs]))
    if res.u32(res.str0 + 8) != res.rlt - res.str0:
        # (Linkle 2026-12: her models keep the game's _STR size, 0x83c088, in a smaller file; the game does not read it,
        # the writer below sets it again)
        if not foreign:
            raise Bad('_STR block size does not reach _RLT')
        log(f'  _STR block size {res.u32(res.str0 + 8):#x} stale (another tool wrote the file): set again')

    # arrays referenced only from the model
    arrays = {'vtx': (res.vtx, 0x58, res.nvtx), 'shp': (res.shp, 0x60, res.nshp), 'mat': (res.mat, 0xb0, res.nmat)}
    allowed = {res.mdl + 0x20, res.mdl + 0x28, res.mdl + 0x38}
    for k in res.slots:
        v = res.u64(k)
        for name, (b, st, n) in arrays.items():
            if b <= v < b + st * n and k not in allowed and not (name == 'vtx' and res.shp <= k < res.shp + 0x60 * res.nshp):
                if b <= k < b + st * n and v == k:
                    continue
                raise Bad(f'pointer {k:#x} into the {name} array ({v:#x}): not handled')

    # ---- block graph for private copies
    slots_sorted = sorted(res.slots)
    targets_all = sorted({res.u64(k) for k in res.slots if res.u64(k) and res.u64(k) < cpu_end} | {0})
    blocked = [(b, b + st * n) for b, st, n in arrays.values()]

    def block_end(t):
        i = bisect.bisect_right(targets_all, t)
        return targets_all[i] if i < len(targets_all) else cpu_end

    def reach(ranges):
        seen, todo = set(), list(ranges)
        while todo:
            a, e = todo.pop()
            for k in slots_sorted[bisect.bisect_left(slots_sorted, a):bisect.bisect_left(slots_sorted, e)]:
                if any(x <= k < y for x, y in blocked) and (a, e) not in ranges:
                    continue
                v = res.u64(k)
                if not v or v >= res.str0 or any(x <= v < y for x, y in blocked) or v in seen:
                    continue
                seen.add(v)
                todo.append((v, block_end(v)))
        return seen

    item_reach = {}
    for name, (b, st, n) in arrays.items():
        for i in range(n):
            item_reach[(name, i)] = reach([(b + st * i, b + st * (i + 1))])
    root_reach = reach([(0, targets_all[1])])

    def private_runs(name, i):
        mine = item_reach[(name, i)] - root_reach
        for key, r in item_reach.items():
            if key != (name, i):
                mine -= r
        runs = []
        for t in sorted(mine):
            e = block_end(t)
            if runs and runs[-1][1] == t:
                runs[-1][1] = e
            else:
                runs.append([t, e])
        return runs

    # ---- output buffers
    out = bytearray(d[:cpu_end])
    new_slots = set(k for k in res.slots if k < cpu_end)  # slot offsets in out (CPU part)

    def alloc(n, al=8, data=None):
        p = align(len(out), al)
        out.extend(b'\0' * (p - len(out)))
        out.extend(data if data is not None else b'\0' * n)
        return p

    def w64(o, v): struct.pack_into('<Q', out, o, v)
    def w32(o, v): struct.pack_into('<I', out, o, v)
    def w16(o, v): struct.pack_into('<H', out, o, v)

    def ptr(o, v):
        w64(o, v)
        if v:
            new_slots.add(o)
        else:
            new_slots.discard(o)

    # strings: appended to the string table
    nstr = res.u32(res.str0 + 0x10)
    if cpu_end % 2:
        if not foreign:
            raise Bad('string table end not 2-aligned')
        out.append(0)   # (another tool's file: the strings appended below start 2-aligned)
        log('  string table end not 2-aligned (another tool wrote the file): one pad byte')
    strings = {}

    def add_str(s):
        b = s.encode()
        p = len(out)
        out.extend(struct.pack('<H', len(b)) + b + b'\0')
        if len(out) % 2:
            out.extend(b'\0')
        strings[s] = p
        return p

    split_plan = []
    for mesh, mat in targets:
        sname = f'{mesh}__{mat}'
        if sname not in snames:
            raise Bad(f'shape {sname} not in {model}')
        si = snames.index(sname)
        mi = res.u16(res.shp + 0x60 * si + 0x52)
        if mnames[mi] != mat:
            raise Bad(f'{sname}: material {mnames[mi]}, expected {mat}')
        if res.u16(res.shp + 0x60 * si + 0x58 + 4) != 0:  # key shapes
            raise Bad(f'{sname}: has key shapes')
        if foreign and all(all(ix[t] == ix[t + 1] == ix[t + 2] for t in range(0, len(ix), 3))
                           for ix in (res.indices(me) for me in res.meshes(si))):
            # (Linkle 2026-12: Hood_B, Head_Band ... are one degenerate triangle: the mod took the part out)
            log(f'  {sname}: empty (degenerate triangles only): left as it is')
            continue
        lods = classify(res, si, seam_to_head(sname) or (SEAM_CUT_FOREIGN if foreign else False))
        for me in res.meshes(si):
            if res.u16(me + 0x34) != 1:
                raise Bad(f'{sname}: {res.u16(me + 0x34)} submeshes')
        split_plan.append((si, mi, sname, mat, lods))
    for si, mi, sname, mat, lods in split_plan:
        add_str(f'{sname}{SUFFIX}')
        if f'{mat}{SUFFIX}' not in strings:
            if f'{mat}{SUFFIX}' in mnames:
                raise Bad(f'{mat}{SUFFIX} already in the file: already split?')
            add_str(f'{mat}{SUFFIX}')
    struct.pack_into('<I', out, res.str0 + 0x10, nstr + len(strings))
    str_end = len(out)

    # ---- pool: head indices appended
    pool = bytearray(d[res.pool:res.pool + res.pool_size])
    pool_add = bytearray()

    def pool_put(data):
        nonlocal pool_add
        p = align(len(pool) + len(pool_add), 0x100)
        pool_add.extend(b'\0' * (p - len(pool) - len(pool_add)))
        pool_add.extend(data)
        return p

    # ---- private copy of an array item (FVTX / FMAT): returns the new item bytes position
    def clone_item(name, i, dst):
        b, st, n = arrays[name]
        src0 = b + st * i
        runs = private_runs(name, i)
        newpos = []
        for a, e in runs:
            al = 0x100
            while a % al:
                al >>= 1
            newpos.append(alloc(e - a, al, d[a:e]))

        def mapv(v):
            for (a, e), p in zip(runs, newpos):
                if a <= v < e:
                    return v - a + p
            if src0 <= v < src0 + st:
                return v - src0 + dst
            return v
        for (a, e), p in zip(runs, newpos):
            for k in slots_sorted[bisect.bisect_left(slots_sorted, a):bisect.bisect_left(slots_sorted, e)]:
                if res.slots[k] in (1, 2):
                    raise Bad(f'{name} {i}: pool pointer in a copied block')
                ptr(k - a + p, mapv(res.u64(k)))
        out[dst:dst + st] = d[src0:src0 + st]
        for k in slots_sorted[bisect.bisect_left(slots_sorted, src0):bisect.bisect_left(slots_sorted, src0 + st)]:
            ptr(k - src0 + dst, mapv(res.u64(k)))
        return sum(e - a for a, e in runs), runs

    # new arrays (old entries copied as they are, pointers unchanged)
    nnew = len(split_plan)
    new_mats = []
    for _, mi, _, mat, _ in split_plan:
        if mat not in [m for m, _ in new_mats]:
            new_mats.append((mat, mi))
    nv, ns, nm = res.nvtx + nnew, res.nshp + nnew, res.nmat + len(new_mats)
    va, sa, ma = alloc(0x58 * nv, 8), alloc(0x60 * ns, 8), alloc(0xb0 * nm, 8)
    for base, st, cnt, dst in ((res.vtx, 0x58, res.nvtx, va), (res.shp, 0x60, res.nshp, sa), (res.mat, 0xb0, res.nmat, ma)):
        out[dst:dst + st * cnt] = d[base:base + st * cnt]
        for k in slots_sorted[bisect.bisect_left(slots_sorted, base):bisect.bisect_left(slots_sorted, base + st * cnt)]:
            v = res.u64(k)
            if res.vtx <= v < res.vtx + 0x58 * res.nvtx:
                v = v - res.vtx + va
            ptr(k - base + dst, v)
    ptr(res.mdl + 0x20, va)
    ptr(res.mdl + 0x28, sa)
    ptr(res.mdl + 0x38, ma)
    w16(res.mdl + 0x68, nv)
    w16(res.mdl + 0x6a, ns)
    w16(res.mdl + 0x6c, nm)

    report = {'model': model, 'shapes': [], 'materials': []}
    mat_index = {}
    for j, (mat, mi) in enumerate(new_mats):
        dst = ma + 0xb0 * (res.nmat + j)
        size, runs = clone_item('mat', mi, dst)
        ptr(dst + 8, strings[f'{mat}{SUFFIX}'])
        w16(dst + 0xa0, res.nmat + j)
        mat_index[mat] = res.nmat + j
        report['materials'].append({'name': f'{mat}{SUFFIX}', 'from': mat, 'index': res.nmat + j,
                                    'private_bytes_copied': size, 'blocks': len(runs)})
        log(f'  material {mat}{SUFFIX} = copy of {mat} (#{mi}), {len(runs)} private block runs, {size} B copied')

    rt_ptr = None
    for j, (si, mi, sname, mat, lods) in enumerate(split_plan):
        so = res.shp + 0x60 * si
        vi = res.u16(so + 0x56)
        nvi = res.nvtx + j
        vdst = va + 0x58 * nvi
        clone_item('vtx', vi, vdst)
        w16(vdst + 0x4e, nvi)
        sdst = sa + 0x60 * (res.nshp + j)
        out[sdst:sdst + 0x60] = d[so:so + 0x60]
        for k in range(so, so + 0x60, 8):
            if k in res.slots:
                ptr(k - so + sdst, res.u64(k))
        ptr(sdst + 8, strings[f'{sname}{SUFFIX}'])
        ptr(sdst + 0x10, vdst)
        ptr(sdst + 0x48, 0)
        w16(sdst + 0x50, res.nshp + j)
        w16(sdst + 0x52, mat_index[mat])
        w16(sdst + 0x56, nvi)
        old_meshes = res.meshes(si)
        marr = alloc(0x38 * len(old_meshes), 8)
        ptr(sdst + 0x18, marr)
        lod_rep = []
        for k, (me, (tunic, head, seam)) in enumerate(zip(old_meshes, lods)):
            n_orig = res.u32(me + 0x2c)
            # tunic: reorder in place, cut the count
            ioff = res.u32(me + 0x20)
            flat = [x for t in tunic + head for x in t]
            assert len(flat) == n_orig
            struct.pack_into(f'<{n_orig}H', pool, ioff, *flat)
            hcount = len(head) * 3
            tn = len(tunic) * 3
            if not tunic:
                # (Linkle 2026-12: her Hood_B / Head_Band are all on head bones) the whole mesh is head: one degenerate
                # triangle stays as the tunic part, as an empty head part gets one below
                struct.pack_into('<3H', pool, ioff, head[0][0], head[0][0], head[0][0])
                tn = 3
                log(f'  {sname} LOD {k}: all head: one degenerate triangle stays')
            w32(me + 0x2c, tn)
            if res.u32(res.u64(me + 0x18)) != n_orig * 2:
                raise Bad(f'{sname} LOD {k}: buffer size {res.u32(res.u64(me + 0x18))} != {n_orig * 2}')
            w32(res.u64(me + 0x18), tn * 2)   # buffer size too (readers take the count from it)
            sub = res.u64(me)
            w32(sub + 4, tn)
            if res.u32(sub) != 0:
                raise Bad(f'{sname} LOD {k}: submesh offset {res.u32(sub)}')
            # head mesh
            hidx = [x for t in head for x in t] or [0, 0, 0]
            if not head:
                log(f'  {sname} LOD {k}: no head triangles: one degenerate triangle')
            hoff = pool_put(struct.pack(f'<{len(hidx)}H', *hidx))
            blob = alloc(0x60, 0x10)   # submesh 8, gfx buffer storage 0x48, buffer info 0x10 (as the game's)
            w32(blob, 0)
            w32(blob + 4, len(hidx))
            binfo = d[res.u64(me + 0x18):res.u64(me + 0x18) + 0x10]
            out[blob + 0x50:blob + 0x60] = binfo
            w32(blob + 0x50, len(hidx) * 2)   # size (u32; rest kept from the original)
            mo = marr + 0x38 * k
            out[mo:mo + 0x38] = d[me:me + 0x38]
            ptr(mo, blob)
            rt_ptr = res.u64(me + 8)
            ptr(mo + 8, rt_ptr)
            ptr(mo + 0x10, blob + 8)
            ptr(mo + 0x18, blob + 0x50)
            w32(mo + 0x20, hoff)
            w32(mo + 0x2c, len(hidx))
            lod_rep.append({'lod': k, 'orig': n_orig // 3, 'tunic': len(tunic), 'head': len(head), 'seam': seam})
        report['shapes'].append({'name': f'{sname}{SUFFIX}', 'from': sname, 'index': res.nshp + j,
                                 'material': f'{mat}{SUFFIX}', 'lods': lod_rep})
        log(f'  {sname}: ' + ', '.join(f'LOD{x["lod"]} {x["orig"]} = tunic {x["tunic"]} (seam {x["seam"]}) + head {x["head"]}'
                                       for x in lod_rep))

    # dictionaries
    for field, names in ((0x30, snames + [f'{s}{SUFFIX}' for _, _, s, _, _ in split_plan]),
                         (0x40, mnames + [f'{m}{SUFFIX}' for m, _ in new_mats])):
        old = res.u64(res.mdl + field)
        ent = build_dic(names)
        do = alloc(8 + 0x10 * len(ent), 8)
        out[do:do + 8] = d[old:old + 4] + struct.pack('<I', len(names))
        root_key = res.u64(old + 8 + 8)
        for i, (r, l, rr) in enumerate(ent):
            e = do + 8 + 0x10 * i
            struct.pack_into('<IHH', out, e, r, l, rr)
            ptr(e + 8, root_key if i == 0 else strings.get(names[i - 1]) or res.u64(old + 8 + 0x10 * i + 8))
        ptr(res.mdl + field, do)

    # ---- layout: CPU part, pool, runtime area, _RLT
    cpu_new_end = len(out)
    new_pool = align(cpu_new_end, 0x1000)
    pool += pool_add
    new_pool_size = align(len(pool), 0x1000)
    pool += b'\0' * (new_pool_size - len(pool))
    out.extend(b'\0' * (new_pool - len(out)))
    out += pool
    new_rt = len(out)
    out += d[rt0:rt0 + rt_size]
    new_rlt = len(out)
    dpool, drt = new_pool - res.pool, new_rt - rt0
    # fix pointers into pool / runtime area
    sec_slots = [[] for _ in res.secs]
    pool_slots = {k for k, si in res.slots.items() if si in (1, 2)}
    for k in sorted(new_slots):
        v = struct.unpack_from('<Q', out, k)[0]
        if k in pool_slots:   # (new CPU data overlaps the old pool's offsets: decide by slot, not by value)
            v += dpool
            si = 1 if v < new_pool + res.secs[1][2] else 2
        elif rt0 <= v < rt0 + rt_size:
            v += drt
            si = 4
        elif v < cpu_new_end:
            si = 0
        else:
            raise Bad(f'slot {k:#x}: pointer {v:#x} outside every section')
        w64(k, v)
        sec_slots[si].append(k)
    w32(res.pool_info + 4, new_pool_size)
    w32(res.pool_info + 8, new_pool)
    secs = [(0, cpu_new_end), (new_pool, res.secs[1][2]), (new_pool + res.secs[1][2], new_pool_size - res.secs[1][2]),
            (new_rt, 0), (new_rt, rt_size), (new_rlt, 0)]
    ents, sec_rows = [], []
    for (o, sz), sl in zip(secs, sec_slots):
        e = rlt_encode(sl)
        sec_rows.append((0, o, sz, len(ents), len(e)))
        ents += e
    rlt = bytearray(b'_RLT' + struct.pack('<III', new_rlt, len(secs), 0))
    for r in sec_rows:
        rlt += struct.pack('<QIIII', *r)
    for e in ents:
        rlt += struct.pack('<IHBB', *e)
    out += rlt
    w32(0x18, new_rlt)
    w32(0x1c, len(out))
    w32(res.str0 + 8, new_rlt - res.str0)
    report.update({'size_in': len(d), 'size_out': len(out), 'pool_add': len(pool_add), 'cpu_add': cpu_new_end - cpu_end,
                   'strings_add': str_end - cpu_end})
    log(f'  size {len(d)} -> {len(out)} B (CPU +{cpu_new_end - cpu_end}, pool +{new_pool_size - res.pool_size})')
    return bytes(out), report


# ---------------------------------------------------------------- verification (independent of the writer's state)
def check(new, orig, model, log, foreign=False):
    """re-parse the written file and compare with the original; raises Bad on any mismatch."""
    a, b = Res(orig), Res(new)
    if foreign:
        a.wide_head(); b.wide_head()
    problems = []
    # relocation slots inside their sections, pointers inside the file
    for k, si in b.slots.items():
        v = b.u64(k)
        o, sz = b.secs[si][1], b.secs[si][2]
        if v and not (o <= v < o + sz) and not (sz == 0 and v == o):
            problems.append(f'slot {k:#x} -> {v:#x} outside section {si}')
    # everything of the original still reachable by name, same bytes for untouched shapes
    sn, mn = b.shape_names(), b.mat_names()
    if b.dic(b.u64(b.mdl + 0x30)) != sn or b.dic(b.u64(b.mdl + 0x40)) != mn:
        problems.append('dictionary order != array order')
    for i, n in enumerate(sn):
        if dic_lookup(b.d, b.u64(b.mdl + 0x30), n, b.s) != i:
            problems.append(f'shape dict lookup {n}')
    for i, n in enumerate(mn):
        if dic_lookup(b.d, b.u64(b.mdl + 0x40), n, b.s) != i:
            problems.append(f'material dict lookup {n}')
    for i in range(b.nshp):
        o = b.shp + 0x60 * i
        if b.u16(o + 0x50) != i or b.u16(o + 0x52) >= b.nmat or b.u16(o + 0x56) >= b.nvtx:
            problems.append(f'shape {i} indices')
    for i in range(b.nmat):
        if b.u16(b.mat + 0xb0 * i + 0xa0) != i:
            problems.append(f'material {i} index')
    for i in range(b.nvtx):
        if b.u16(b.vtx + 0x58 * i + 0x4e) != i:
            problems.append(f'vertex {i} index')
    # vertex data identical (pool part of the original unchanged except index reorders)
    for i in range(b.nvtx):
        vo = b.vtx + 0x58 * i
        src = a.vtx + 0x58 * (i if i < a.nvtx else a.u16(a.shp + 0x60 * a.shape_names().index(
            sn[i - a.nvtx + a.nshp][:-len(SUFFIX)]) + 0x56))
        n, st, off = b.u32(vo + 0x50), b.u32(b.u64(vo + 0x38)), b.u32(vo + 0x48)
        if (n, st, off) != (a.u32(src + 0x50), a.u32(a.u64(src + 0x38)), a.u32(src + 0x48)):
            problems.append(f'vertex {i} header')
        elif b.d[b.pool + off:b.pool + off + n * st] != a.d[a.pool + off:a.pool + off + n * st]:
            problems.append(f'vertex {i} data')
    # triangles: per original shape and LOD, tunic + head == original (as multisets of vertex triples)
    rows = []
    an = a.shape_names()
    for i, n in enumerate(an):
        hn = n + SUFFIX
        mb = b.meshes(i)
        hb = b.meshes(sn.index(hn)) if hn in sn else None
        for k, me in enumerate(a.meshes(i)):
            ia = a.indices(me)
            ib = b.indices(mb[k])
            first = a.u32(me + 0x30)
            if b.u32(mb[k] + 0x30) != first:
                problems.append(f'{n} LOD {k} first vertex')
            tri = lambda ix: sorted(tuple(ix[t:t + 3]) for t in range(0, len(ix), 3))
            if hb is None:
                if ia != ib:
                    problems.append(f'{n} LOD {k}: indices changed')
                continue
            ih_raw = b.indices(hb[k])
            # placeholder: LOD without head triangles (the tunic kept all; Linkle's meshes hold a real (0, 0, 0) one)
            ih = [] if ih_raw == [0, 0, 0] and len(ib) == len(ia) else ih_raw
            ib_raw = ib
            if len(ib) == 3 and ib[0] == ib[1] == ib[2] and ih and len(ih) == len(ia):
                ib = []   # placeholder: the whole mesh is head (a model mod's, see split)
            if b.u32(hb[k] + 0x30) != first:
                problems.append(f'{hn} LOD {k} first vertex')
            if tri(ia) != sorted(tri(ib) + tri(ih)):
                problems.append(f'{n} LOD {k}: tunic + head != original')
            # head weights of the written file
            vb = b.head_weights(b.u16(b.shp + 0x60 * sn.index(hn) + 0x56))
            vt = b.head_weights(b.u16(b.shp + 0x60 * i + 0x56))
            if seam_to_head(n):  # head part: every triangle touches the head; tunic part: none does
                hfull = all(max(vb[first + j] for j in ih[t:t + 3]) > 0.001 for t in range(0, len(ih), 3))
                tleft = sum(max(vt[first + j] for j in ib[t:t + 3]) > 0.001 for t in range(0, len(ib), 3))
            elif foreign:   # head part: all head or at least SEAM_CUT_FOREIGN; tunic part: neither
                cut = lambda w, t: min(w[first + j] for j in t) >= 0.999 or max(w[first + j] for j in t) >= SEAM_CUT_FOREIGN
                hfull = all(cut(vb, ih[t:t + 3]) for t in range(0, len(ih), 3))
                tleft = sum(cut(vt, ib[t:t + 3]) for t in range(0, len(ib), 3))
            else:
                hfull = all(min(vb[first + j] for j in ih[t:t + 3]) >= 0.999 for t in range(0, len(ih), 3))
                tleft = sum(min(vt[first + j] for j in ib[t:t + 3]) >= 0.999 for t in range(0, len(ib), 3))
            seam = sum(0.001 < max(vt[first + j] for j in ib[t:t + 3]) for t in range(0, len(ib), 3))
            if not hfull or tleft:
                problems.append(f'{n} LOD {k}: head part not all head ({hfull}) or head left in tunic ({tleft})')
            sub_t, sub_h = b.u64(mb[k]), b.u64(hb[k])
            if b.u32(sub_t + 4) != len(ib_raw) or b.u32(sub_h + 4) != len(ih_raw):
                problems.append(f'{n} LOD {k}: submesh counts')
            if b.u32(b.u64(mb[k] + 0x18)) != len(ib_raw) * 2 or b.u32(b.u64(hb[k] + 0x18)) != len(ih_raw) * 2 or b.u32(hb[k] + 0x20) % 0x100:
                problems.append(f'{n} LOD {k}: head buffer size / alignment')
            if b.u32(hb[k] + 0x20) + len(ih_raw) * 2 > b.pool_size:
                problems.append(f'{n} LOD {k}: head indices outside pool')
            rows.append((n, k, len(ia) // 3, len(ib) // 3 - seam, seam, len(ih) // 3))
    # runtime storage of new meshes / vertices not shared with any other
    stor = {}
    for i in range(b.nshp):
        for me in b.meshes(i):
            for f in (0x10, 0x18, 0):
                p = b.u64(me + f)
                if p in stor:
                    problems.append(f'mesh storage {p:#x} shared ({stor[p]} / shape {i})')
                stor[p] = f'shape {i}'
    for i in range(b.nvtx):
        for f in (0x20, 0x28, 0x30):
            p = b.u64(b.vtx + 0x58 * i + f)
            if p and p in stor:
                problems.append(f'vertex storage {p:#x} shared')
            stor[p] = f'vertex {i}'
    for i in range(b.nmat):
        for f in (0x18, 0x28, 0x58):
            p = b.u64(b.mat + 0xb0 * i + f)
            if p and p in stor:
                problems.append(f'material {i} storage +{f:#x} shared with {stor[p]}')
            stor[p] = f'material {i}'
    if problems:
        raise Bad(f'{model}: check failed:\n  ' + '\n  '.join(problems[:40]))
    log(f'  check {model}: OK ({len(b.slots)} relocations, {b.nshp} shapes, {b.nmat} materials, {b.nvtx} vertex buffers)')
    return rows


# ---------------------------------------------------------------- Player_Adult.pack: HiddenMaterialGroupList
PACK = 'Pack/Actor/Player_Adult.pack'
EQUIP = 'Component/EquipmentUserParam/Player_Adult.game__component__EquipmentUserParam.bgyml'
# room for the runtime objects of the new shapes / materials (Triforce 2026-11-18: file growth alone ran his heap out)
RSTB_EXTRA_MODEL, RSTB_EXTRA_PACK, RSTB_EXTRA_BGYML = 0x200000, 0x40000, 0x2000
# (the .bgyml inside the pack has its own entry: 9056 for 2216 B; not raising it crashed the parse)
RSTB = 'System/Resource/ResourceSizeTable.Product.111.Nin_Ounce_NVN2.rsizetable'


def sarc_replace(p, name, new):
    """replace one file of a SARC; header / SFAT / SFNT bytes and every other file's alignment stay as they are."""
    if p[:4] != b'SARC':
        raise Bad('not a SARC')
    doff = struct.unpack_from('<I', p, 0xc)[0]
    n = struct.unpack_from('<H', p, 0x1a)[0]
    names = 0x20 + n * 16 + 8
    ents = []
    for i in range(n):
        h, attr, st, en = struct.unpack_from('<IIII', p, 0x20 + i * 16)
        nm = p[names + (attr & 0xffffff) * 4:].split(b'\0')[0].decode()
        ents.append([i, nm, st, en])
    if name not in [e[1] for e in ents]:
        raise Bad(f'{name} not in the pack')
    out = bytearray(p[:doff])
    for i, nm, st, en in sorted(ents, key=lambda e: e[2]):
        al = 1
        while al < 0x2000 and (doff + st) % (al * 2) == 0:
            al *= 2
        out += b'\0' * (-len(out) % al)
        blob = new if nm == name else p[doff + st:doff + en]
        ns = len(out) - doff
        out += blob
        struct.pack_into('<II', out, 0x20 + i * 16 + 8, ns, ns + len(blob))
    struct.pack_into('<I', out, 8, len(out))
    return bytes(out)


def pack_edit(src, log, mats=None):   # (mats given: a material in no group is left out)
    """-> new Player_Adult.pack: each <Mt_X>_Head of Player_Adult goes into the group that holds Mt_X. mats: the
    materials split (split()'s report; default every one of TARGETS['Player_Adult'])"""
    from hsfmt import sarc_read
    import byml_rw
    files, _ = sarc_read(src)
    raw = files[EQUIP]
    ver, root = byml_rw.read(raw)
    if byml_rw.write(ver, root) != raw:
        raise Bad('BYML writer does not reproduce the game file')
    groups = root['HiddenMaterialGroupList']
    added = []
    for mat in (mats if mats is not None else [m for _, m in TARGETS['Player_Adult']]):
        g = [x for x in groups if mat in x['MaterialNameList']]
        if not g and mats is not None:
            log(f'  {mat}: in no material group: left out')
            continue
        if len(g) != 1:
            raise Bad(f'{mat}: in {len(g)} material groups')
        if mat + SUFFIX in g[0]['MaterialNameList']:
            raise Bad(f'{mat}{SUFFIX} already in {g[0]["GroupName"]}: already edited?')
        g[0]['MaterialNameList'].append(mat + SUFFIX)
        added.append((g[0]['GroupName'], mat + SUFFIX))
        log(f'  {g[0]["GroupName"]}: + {mat}{SUFFIX}')
    new = byml_rw.write(ver, root)
    if byml_rw.read(new) != (ver, root):
        raise Bad('BYML re-read differs')
    out = sarc_replace(src, EQUIP, new)
    f2, _ = sarc_read(out)
    if set(f2) != set(files) or any(f2[k] != files[k] for k in files if k != EQUIP) or f2[EQUIP] != new:
        raise Bad('pack re-read differs')
    log(f'  {EQUIP.split("/")[-1]}: {len(raw)} -> {len(new)} B; pack {len(src)} -> {len(out)} B')
    return out, added, (len(raw), len(new))


def rstb_edit(zs, romfs, sizes, log, comp=None, floor=()):
    """sizes: path (decompressed, as in the table) -> (old file size, new file size). New entry = old entry + growth
    rounded up to 4 KiB (the game's entries are file size + a margin; the margin is kept). comp: another mod's table
    (.zs) to start from instead of the game's. floor: paths whose file is another mod's: the entry is at least the new
    size rounded up (its table entry may not fit what that mod ships)."""
    from hsfmt import rstb_read, rstb_write, rstb_get, rstb_set
    if comp is None:
        comp = open(os.path.join(romfs, *(RSTB + '.zs').split('/')), 'rb').read()
    raw = zs.dec(comp)
    t = rstb_read(raw)
    if rstb_write(t) != raw:
        raise Bad('size table writer does not reproduce the game file')
    rows = []
    for path, (old, new) in sizes.items():
        cur = rstb_get(t, path)
        if cur is None and path in floor and path.startswith('Model/'):
            log(f'  {path}: not in the size table: left out')   # (a mod's own model the table has no entry for)
            continue
        if cur is None:
            raise Bad(f'{path} not in the size table')
        extra = (RSTB_EXTRA_PACK if path.endswith(".pack") else RSTB_EXTRA_BGYML if path.endswith(".bgyml")
                 else RSTB_EXTRA_MODEL)
        val = cur + align(max(0, new - old), 0x1000) + extra
        if path in floor:
            val = max(val, align(new, 0x1000) + extra)
        rstb_set(t, path, val)
        rows.append((path, old, new, cur, val))
        log(f'  {path}: file {old} -> {new} B, table {cur} -> {val}')
    out = rstb_write(t)
    return zs.enc(out, zs.dict_id(comp)), rows


# ---------------------------------------------------------------- main
def load_known():
    return json.load(open(KNOWN_PATH)) if os.path.exists(KNOWN_PATH) else {}


def known_ok(known, key, data, record):
    h = hashlib.sha256(data).hexdigest()
    if record:
        known[key] = {'size': len(data), 'sha256': h}
        return
    if known.get(key) != {'size': len(data), 'sha256': h}:
        raise Bad(f'{key}: size {len(data)} sha256 {h[:16]}.. is not the known game version; nothing written')
    print(f'{key}: {len(data)} B, sha256 {h[:16]}.. (known version)')


def main():
    from hsfmt import Zs
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('models', nargs='*', default=list(TARGETS))
    ap.add_argument('--romfs', default=ROMFS)
    ap.add_argument('--out', default=os.path.join(ROOT, 'work', 'split'))
    ap.add_argument('--record-known', action='store_true', help='write size/sha256 of the sources to head_split_known.json')
    o = ap.parse_args()
    for m in o.models:
        if m not in TARGETS:
            sys.exit(f'unknown model {m}; known: {", ".join(TARGETS)}')
    zs = Zs(os.path.join(o.romfs, 'Pack', 'ZsDic.pack.zs'))
    known = load_known()
    # read and check every source before writing anything
    srcs = {}
    for m in o.models:
        comp = open(os.path.join(o.romfs, *romfs_name(m).split('/')), 'rb').read()
        srcs[m] = (comp, zs.dec(comp))
        known_ok(known, romfs_name(m)[:-3], srcs[m][1], o.record_known)
    pack_src = None
    if 'Player_Adult' in o.models:
        pc = open(os.path.join(o.romfs, *(PACK + '.zs').split('/')), 'rb').read()
        pack_src = (pc, zs.dec(pc))
        known_ok(known, PACK, pack_src[1], o.record_known)
    rc = zs.dec(open(os.path.join(o.romfs, *(RSTB + '.zs').split('/')), 'rb').read())
    known_ok(known, RSTB, rc, o.record_known)
    if o.record_known:
        json.dump(known, open(KNOWN_PATH, 'w'), indent=1)

    for sub in ('raw', 'orig', 'romfs/Model', 'romfs/Pack/Actor', 'romfs/System/Resource'):
        os.makedirs(os.path.join(o.out, *sub.split('/')), exist_ok=True)
    ebs = os.path.join(o.romfs, 'Shader', 'ExternalBinaryString.bfres.zs')
    if os.path.exists(ebs):   # name table SwitchToolbox needs to read these files (verify_split.ps1)
        open(os.path.join(o.out, 'ExternalBinaryString.bfres'), 'wb').write(zs.dec(open(ebs, 'rb').read()))
    reports, sizes = [], {}
    for m in o.models:
        comp, src = srcs[m]
        print(m)
        new, rep = split(src, m, print)
        rep['check'] = check(new, src, m, print)
        open(os.path.join(o.out, 'raw', f'{m}.bfres'), 'wb').write(new)
        open(os.path.join(o.out, 'orig', f'{m}.bfres'), 'wb').write(src)   # for tools/verify_split.ps1
        packed = zs.enc(new, zs.dict_id(comp))
        if zs.dec(packed) != new:
            raise Bad('zstd round trip failed')
        open(os.path.join(o.out, 'romfs', *romfs_name(m).split('/')), 'wb').write(packed)
        rep['size_zs'] = len(packed)
        sizes[romfs_name(m)[:-3]] = (len(src), len(new))
        print(f'  wrote romfs/{romfs_name(m)} ({len(packed)} B)')
        reports.append(rep)
    if pack_src:
        print(PACK)
        new, added, bg = pack_edit(pack_src[1], print)
        packed = zs.enc(new, zs.dict_id(pack_src[0]))
        if zs.dec(packed) != new:
            raise Bad('zstd round trip failed')
        open(os.path.join(o.out, 'romfs', *(PACK + '.zs').split('/')), 'wb').write(packed)
        open(os.path.join(o.out, 'raw', 'Player_Adult.pack'), 'wb').write(new)
        sizes[PACK] = (len(pack_src[1]), len(new))
        sizes[EQUIP] = bg
        reports.append({'pack': PACK, 'added': added, 'size_in': len(pack_src[1]), 'size_out': len(new)})
        print(f'  wrote romfs/{PACK}.zs ({len(packed)} B)')
    print(RSTB)
    rz, rows = rstb_edit(zs, o.romfs, sizes, print)
    open(os.path.join(o.out, 'romfs', *(RSTB + '.zs').split('/')), 'wb').write(rz)
    reports.append({'rstb': rows})
    print(f'  wrote romfs/{RSTB}.zs ({len(rz)} B)')
    json.dump(reports, open(os.path.join(o.out, 'report.json'), 'w'), indent=1)


if __name__ == '__main__':
    try:
        main()
    except Bad as e:
        sys.exit(f'STOP: {e}')
