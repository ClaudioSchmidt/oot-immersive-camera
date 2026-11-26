"""Static clip catalogue: every AS state (command) of Link's ASB files and the clips it can play, per age.

Reads the game's romfs (zstd + ZsDic), parses the ASB node graph (format: docs/findings/clips-static.md, top) and
writes docs/findings/clips-static.tsv (source, state, clip, age) and docs/findings/clips-static.md (the same, readable).
Ages come from the animation archives: a clip counts for young / adult Link if Model/Player_Child*.anim.bfres /
Player_Adult*.anim.bfres hold an animation of that name (Player_Adult.root.asb and Player_Child.root.asb have the same
graph). Then run tools/gen_catalogue.py for src/catalogue.inc.

  python tools/asb_catalogue.py [--romfs D:\\...\\Hookshot\\romfs]
Needs: pip install zstandard
"""
import argparse
import bisect
import collections
import pathlib
import re
import struct
import sys

import zstandard

ROOT = pathlib.Path(__file__).resolve().parent.parent
ROMFS = r"D:\Gaming\EmulationLibrary\Switch 2\Ocarina of Time Remake\windows\ports\Hookshot\romfs"
CLIP_NODE = 3  # node type of a skeletal animation clip: clip name = string pool + [body + 4]


# ---------- zstd with the game's dictionaries (as oot-mod-compat/fmt.py) ----------
def sarc_files(d):
    assert d[:4] == b"SARC"
    doff = struct.unpack_from("<I", d, 0x0C)[0]
    n = struct.unpack_from("<H", d, 0x1A)[0]
    names = 0x20 + n * 16 + 8
    out = {}
    for i in range(n):
        _, attr, s, e = struct.unpack_from("<IIII", d, 0x20 + i * 16)
        out[d[names + (attr & 0xFFFFFF) * 4:].split(b"\0")[0].decode()] = d[doff + s:doff + e]
    return out


class Zs:
    def __init__(self, romfs):
        raw = zstandard.ZstdDecompressor().decompress((romfs / "Pack/ZsDic.pack.zs").read_bytes(), max_output_size=1 << 26)
        self.dicts = {}
        for data in sarc_files(raw).values():
            dd = zstandard.ZstdCompressionDict(data)
            self.dicts[dd.dict_id()] = dd

    def read(self, path):
        data = path.read_bytes()
        i = zstandard.get_frame_parameters(data).dict_id
        z = zstandard.ZstdDecompressor(dict_data=self.dicts[i]) if i else zstandard.ZstdDecompressor()
        return z.decompress(data, max_output_size=1 << 28)


# ---------- ASB (version 0x41b) ----------
G0_ENTRY = {1: 20, 2: 12, 4: 4, 6: 20, 7: 4, 8: 12, 9: 4, 14: 12, 16: 8, 17: 20, 20: 4, 21: 4, 23: 4, 26: 4, 27: 4}


class Asb:
    """Header u32s: [3] command count, [4] commands (0x30 each: +0 name, +0x2c root node), [5] node count,
    [6] nodes (0x24 each: +0 u16 type, +8 body offset), [15] string pool. A node body ends in its child links:
    8 bytes = 4 x (u8 count, u8 first index) for link groups 0..3, then one u32 offset per link. The child node index
    is the last u32 of a link: group 0 = the node's own children (size per node type, G0_ENTRY), group 1 = 8 bytes
    (?, node; a follow-up node, often in another state's tree), group 2 = event nodes (type 10), group 3 = parameter
    nodes (types 12 / 19). Only group 0 is followed: what the state itself can play."""

    def __init__(self, a):
        assert a[:4] == b"ASB ", a[:4]
        self.a = a
        h = self.h = struct.unpack_from("<32I", a, 0)
        self.version = h[1]
        n = h[5]
        self.nodes = [struct.unpack_from("<HHII", a, h[6] + 0x24 * i) for i in range(n)]
        self.cmds = []
        for i in range(h[3]):
            w = struct.unpack_from("<12I", a, h[4] + 0x30 * i)
            self.cmds.append((self.s(w[0]), w[11]))
        starts = sorted({nd[3] for nd in self.nodes})
        self.kids = [self._kids(i, starts) for i in range(n)]

    def s(self, off):
        p = self.h[15] + off
        return self.a[p:self.a.index(b"\0", p)].decode("utf-8", "replace")

    def _kids(self, i, starts):
        a, typ, st = self.a, self.nodes[i][0], self.nodes[i][3]
        j = bisect.bisect_right(starts, st)
        en = starts[j] if j < len(starts) else self.h[17]
        m = (en - st) // 4
        if m <= 0:
            return []
        w = struct.unpack_from("<%dI" % m, a, st)
        for k in range(2, m):
            b = w[k - 2].to_bytes(4, "little") + w[k - 1].to_bytes(4, "little")
            cnt = [b[0], b[2], b[4], b[6]]
            tot = sum(cnt)
            if tot == 0 or k + tot > m:
                continue
            offs = w[k:k + tot]
            if offs[0] != st + 4 * (k + tot) or any(not st <= o < en or o % 4 for o in offs) or \
                    any(offs[x] >= offs[x + 1] for x in range(tot - 1)):
                continue
            out, idx = [], 0
            for g in range(4):
                for _ in range(cnt[g]):
                    o = offs[idx]
                    if g == 0:
                        end = offs[idx + 1] if idx + 1 < tot else o + G0_ENTRY[typ]
                        out.append((0, struct.unpack_from("<I", a, end - 4)[0]))
                    else:
                        out.append((g, struct.unpack_from("<I", a, o + (4 if g == 1 else 0))[0]))
                    idx += 1
            return out
        if typ == 4:  # one child, no counts: [.., offset, child]
            for k in range(3, m):
                if st <= w[k] < en:
                    return [(0, struct.unpack_from("<I", a, w[k])[0])]
        return []

    def clips(self, root):
        seen, stack, out = set(), [root], []
        while stack:
            i = stack.pop()
            if i in seen:
                continue
            seen.add(i)
            if self.nodes[i][0] == CLIP_NODE:
                c = self.s(struct.unpack_from("<I", self.a, self.nodes[i][3] + 4)[0])
                if c not in out:
                    out.append(c)
            stack.extend(c for g, c in reversed(self.kids[i]) if g == 0)
        return out

    def catalogue(self):
        return [(name, self.clips(root)) for name, root in self.cmds]


def anim_names(zs, romfs, prefix):
    names = set()
    for f in sorted((romfs / "Model").glob(prefix + "*.anim.bfres.zs")):
        names |= {m.decode() for m in re.findall(rb"([A-Za-z0-9_\-]{2,})\x00", zs.read(f))}
    return names


def age_of(clip, young, adult):
    return {(True, True): "both", (True, False): "young", (False, True): "adult"}.get((clip in young, clip in adult), "-")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--romfs", default=ROMFS)
    args = ap.parse_args()
    romfs = pathlib.Path(args.romfs)
    zs = Zs(romfs)
    young, adult = anim_names(zs, romfs, "Player_Child"), anim_names(zs, romfs, "Player_Adult")

    main_cat = {}
    for age in ("Adult", "Child"):
        asb = Asb(zs.read(romfs / "AS" / ("Player_%s.root.asb.zs" % age)))
        main_cat[age] = asb.catalogue()
    same = main_cat["Adult"] == main_cat["Child"]
    rows = [("Player", st, c, age_of(c, young, adult)) for st, cl in main_cat["Child"] for c in cl]
    states = [(st, cl) for st, cl in main_cat["Child"]]
    if not same:
        print("warning: Player_Adult and Player_Child graphs differ; rows use Player_Child", file=sys.stderr)

    # cutscene ASBs of Link (EventPlayASForTimeline / EventPlayerPlayASForFlowchart): their commands become the
    # slot's state while they play; age from the file name
    demo = []
    for f in sorted((romfs / "AS").glob("*.root.asb.zs")):
        stem = f.name[:-len(".root.asb.zs")]
        if stem.startswith("Player_") or not re.search(r"(^|_)(Player(_Adult|_Child)?|Link)$", stem):
            continue
        for st, cl in Asb(zs.read(f)).catalogue():
            names = stem + " " + " ".join(cl)  # file name, else the clip names (C01-Player_Child-A-0)
            age = "adult" if "Adult" in names and "Child" not in names else \
                "young" if "Child" in names and "Adult" not in names else "-"
            demo.append((stem, st, cl, age))
            rows += [(stem, st, c, age) for c in cl]

    out = ROOT / "docs/findings"
    with open(out / "clips-static.tsv", "w", encoding="utf-8", newline="\n") as t:
        t.write("source\tstate\tclip\tage\n")
        for r in rows:
            t.write("\t".join(r) + "\n")

    L = ["# Clips per body state, static (generated by tools/asb_catalogue.py, do not edit)", "",
         "Source: romfs `AS/Player_Adult.root.asb` / `Player_Child.root.asb` (ASB v0x%x; the two graphs are %s)."
         % (Asb(zs.read(romfs / "AS/Player_Child.root.asb.zs")).version, "identical" if same else "DIFFERENT"),
         "Clips = clip nodes reachable from the state's root through child links (no follow-up links). Age from the "
         "animation archives (`Model/Player_Child*` / `Player_Adult*.anim.bfres`): **both**, **adult only**, "
         "**young only**; *none* = in neither archive (Dark Link, missing). Data: clips-static.tsv. Findings: clips.md.",
         "", "| Item | Value |", "|---|---|",
         "| States | %d |" % len(states),
         "| State / clip pairs | %d |" % sum(len(c) for _, c in states),
         "| Distinct clips | %d (both %d, adult only %d, young only %d, none %d) |" % ((len({c for _, cl in states for c in cl}),) + tuple(
             len({c for _, cl in states for c in cl if age_of(c, young, adult) == k}) for k in ("both", "adult", "young", "-"))),
         "| Cutscene ASBs of Link | %d files, %d states |" % (len({d[0] for d in demo}), len(demo)), "",
         "## Player states", ""]
    for st, cl in states:
        by = collections.defaultdict(list)
        for c in cl:
            by[age_of(c, young, adult)].append(c)
        L.append("### `%s` (%d)" % (st, len(cl)))
        for k, lab in (("both", "both"), ("adult", "adult only"), ("young", "young only"), ("-", "none")):
            if by[k]:
                L.append("- **%s**: %s" % (lab, ", ".join(by[k])))
        if not cl:
            L.append("- (no clip: selector / blend over other slots, or parameters only)")
        L.append("")
    L += ["## Cutscene ASBs of Link", "", "| File | Age | State: clips |", "|---|---|---|"]
    byf = collections.defaultdict(list)
    for stem, st, cl, age in demo:
        byf[(stem, age)].append("`%s`: %s" % (st, ", ".join(cl)))
    for (stem, age), items in byf.items():
        L.append("| %s | %s | %s |" % (stem, age, "; ".join(items)))
    (out / "clips-static.md").write_text("\n".join(L) + "\n", encoding="utf-8", newline="\n")
    print("states %d, pairs %d, cutscene files %d, rows %d, graphs identical: %s"
          % (len(states), sum(len(c) for _, c in states), len({d[0] for d in demo}), len(rows), same))


if __name__ == "__main__":
    main()
