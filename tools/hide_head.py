"""Hide head parts patcher: prepares your own game files so the mod can hide Link's cap, fringe and earrings in first person.

Normal use: double-click "Hide head parts.bat" (or run `python hide_head.py`) from the mod's head-patch folder.
It reads your game's romfs (found by itself, or you drag the folder in) and writes patched copies of 6 files into the
mod's own romfs folder. Your game files are only read, never changed.

  python hide_head.py                      # find the romfs, write into ..\\romfs (next to this folder)
  python hide_head.py --romfs <dir>        # the dumped game's romfs folder (also: drag it onto the .bat)
  python hide_head.py --out <dir>          # write somewhere else
  python hide_head.py --undo               # delete the files this tool wrote
  python hide_head.py --yes                # a .nup game: unpack it without asking
  python hide_head.py --debug              # show the full error trace

The work is done by head_split.py (see docs/findings/head-split.md in the mod's source).
"""
import os, sys

if sys.version_info < (3, 8):
    sys.exit('Python 3.8 or newer is needed (you have %d.%d). Install the current Python 3 from https://www.python.org/downloads/'
             % sys.version_info[:2])

import argparse, hashlib, importlib.util, json, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

# the six files this tool writes, relative to the output romfs folder (what --undo removes)
OUTPUTS = [
    'Model/Player_Adult.Player_Adult.bfres.zs',
    'Model/Player_Child.Player_Child.bfres.zs',
    'Model/Armor_Adult_Goron.Armor_Adult_Goron.bfres.zs',
    'Model/Armor_Adult_Zora.Armor_Adult_Zora.bfres.zs',
    'Pack/Actor/Player_Adult.pack.zs',
    'System/Resource/ResourceSizeTable.Product.111.Nin_Ounce_NVN2.rsizetable.zs',
]
ZSDIC = 'Pack/Actor/../ZsDic.pack.zs'.replace('Actor/../', '')   # Pack/ZsDic.pack.zs
PROMPT = 'Drag your dumped romfs folder here and press Enter: '


class Stop(Exception):
    """An error with a plain-sentence message for the user."""


def p(rel):
    return os.path.join(*rel.split('/'))


def say(text='', end='\n'):
    print(text, end=end, flush=True)


def is_romfs(d):
    return os.path.isfile(os.path.join(d, p(ZSDIC))) and os.path.isdir(os.path.join(d, 'Model'))


def find_romfs_above():
    """Walk up from this script to the port root: the folder whose romfs\\ holds the game (as Hookshot / Triforce unpack it)."""
    d = HERE
    while True:
        if is_romfs(os.path.join(d, 'romfs')):
            return os.path.join(d, 'romfs')
        up = os.path.dirname(d)
        if up == d:
            return None
        d = up


def longshot_version():
    """Longshot's version folder layout (v4 and the nightlies): <version>\\Longshot.exe and the game folder
    <version>\\builds\\<name>, this tool in its mods\\<mod>\\head-patch. -> (version folder, its Longshot.exe or None),
    or None when this tool is not in such a game folder."""
    if os.path.basename(HERE).lower() != 'head-patch':
        return None
    game = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))   # head-patch -> <mod> -> mods -> game folder
    if os.path.basename(os.path.dirname(game)).lower() != 'builds':
        return None
    version = os.path.dirname(os.path.dirname(game))
    exe = next((os.path.join(version, n) for n in ('Longshot.exe', 'Longshot') if os.path.isfile(os.path.join(version, n))),
               None)
    return version, exe


PLAY = []   # launcher_play()'s answer, asked once


def launcher_play():
    """The profile Longshot plays and its game copy -> (profile folder, game path or None, Longshot.exe or None), or None.
    There the game reads romfs mods from the profile's mods folder only (HSML still loads the DLLs from the game folder's
    mods). Longshot.exe says itself which profile it plays (`info --output json`): the Longshot launcher's startup,
    current or Default profile (under the launcher's data folder, not beside builds\\), or a standalone copy's
    profile\\. A Longshot.exe without `info`: <version>\\profile\\profile.json."""
    if PLAY:
        return PLAY[0]
    PLAY.append(None)
    found = longshot_version()
    if not found:
        return None
    version, exe = found
    if exe:
        import subprocess
        try:
            r = subprocess.run([exe, 'info', '--output', 'json'], cwd=version, capture_output=True, timeout=120)
            for line in r.stdout.decode('utf-8', 'replace').splitlines():
                try:
                    j = json.loads(line)
                except ValueError:
                    continue
                if not isinstance(j, dict) or j.get('type') != 'info':
                    continue
                d = (j.get('profile') or {}).get('dir')
                if d and os.path.isfile(os.path.join(d, 'profile.json')):
                    PLAY[0] = (d, (j.get('game') or {}).get('path'), exe)
                    return PLAY[0]
        except (OSError, subprocess.SubprocessError):
            pass
    prof = os.path.join(version, 'profile')
    try:
        game = json.load(open(os.path.join(prof, 'profile.json'), encoding='utf-8-sig')).get('game')
    except (OSError, ValueError, AttributeError):
        return None
    if game and not os.path.isabs(game):
        game = os.path.join(prof, game)   # (a relative path is the profile folder's)
    PLAY[0] = (prof, game, exe)
    return PLAY[0]


def launcher_profile():
    play = launcher_play()
    return play[0] if play else None


NUP_TMP = []   # a romfs this run unpacked from a .nup: deleted at the end
YES = False    # --yes: unpack a .nup without asking


def romfs_of_profile(play):
    """The game Longshot builds from (the profile's "game"): a dump folder's romfs, or a .nup unpacked with the version's
    own Longshot.exe extract-romfs into a folder that is deleted again at the end. -> (romfs, how) or None."""
    prof, game, exe = play
    if not game:
        return None
    if os.path.isdir(game):
        for d in (os.path.join(game, 'romfs'), game):
            if is_romfs(d):
                return d, 'the game Longshot builds from (its profile)'
        return None
    if not os.path.isfile(game):
        return None
    import shutil, subprocess
    if not exe:
        raise Stop(f'Your game is the .nup file {game}, and the Longshot.exe that unpacks it was not found. '
                   'Run again with --romfs "<a folder with the game\'s romfs>".')
    base = os.path.dirname(exe)
    tmp = os.path.join(base, 'hide-head-romfs-tmp')
    need = 30 * 1024 ** 3
    free = shutil.disk_usage(base).free
    say(f'Your game is a .nup file:\n  {game}\nThe tool needs a few of its files, and Longshot can only unpack all of them '
        f'(about 26 GB) into\n  {tmp}\nThe folder is deleted again when the tool ends.')
    if free < need:
        raise Stop(f'Only {free / 1024 ** 3:.0f} GB are free on that drive (30 GB needed). Free some space, or unpack it '
                   f'yourself elsewhere:\n    "{exe}" extract-romfs --game "{game}" --out "<folder>"\nthen run again with '
                   '--romfs "<folder>".')
    if not YES:
        if not sys.stdin or not sys.stdin.isatty():
            raise Stop(f'Unpacking needs your OK: run this tool in a window (or add --yes), or unpack it yourself:\n'
                       f'    "{exe}" extract-romfs --game "{game}" --out "<folder>"\nthen run again with --romfs "<folder>".')
        try:
            ok = input('Unpack it now? (y/n): ').strip().lower()
        except EOFError:
            ok = ''
        if ok not in ('y', 'yes', 'j', 'ja'):
            raise Stop('Nothing unpacked, nothing written.')
    if os.path.exists(tmp):
        shutil.rmtree(tmp)
    NUP_TMP.append(tmp)
    os.makedirs(tmp)   # (extract-romfs wants its --out folder to exist: "The system cannot find the file specified")
    say('Unpacking (a few minutes) ...')
    r = subprocess.run([exe, 'extract-romfs', '--game', game, '--out', tmp])
    if r.returncode != 0:
        raise Stop(f'Longshot.exe extract-romfs ended with exit {r.returncode}. Nothing was written.')
    for d in (os.path.join(tmp, 'romfs'), tmp):
        if is_romfs(d):
            return d, 'unpacked from your .nup'
    raise Stop(f'The unpacked folder {tmp} holds no romfs (Model, Pack, System). Nothing was written.')


def clean_path(s):
    return s.strip().strip('"').strip("'").strip()


def resolve_romfs(arg):
    """-> (romfs dir, how it was found)."""
    if arg:
        d = clean_path(arg)
        how = 'given'
    else:
        d = find_romfs_above()
        how = 'found next to the mods folder'
        play = None if d else launcher_play()
        if play:
            found = romfs_of_profile(play)
            if found:
                d, how = found
        if not d:
            if not sys.stdin or not sys.stdin.isatty():
                raise Stop('Could not find the game files by itself. Run again and add --romfs "<your romfs folder>".')
            say('The game files were not found next to this folder.')
            try:
                d = clean_path(input(PROMPT))
            except EOFError:
                d = ''
            how = 'dragged in'
            if not d:
                raise Stop('No folder given. Run again and drag the folder with the game files (Model, Pack, System) into the window.')
    d = os.path.abspath(d)
    if not os.path.isdir(d):
        raise Stop(f'This folder does not exist: {d}')
    if not is_romfs(d) and is_romfs(os.path.join(d, 'romfs')):
        d = os.path.join(d, 'romfs')
    if not is_romfs(d):
        raise Stop(f'This does not look like the game romfs folder (it should contain Model, Pack and System): {d}')
    return d, how


def under(child, parent):
    c, q = os.path.normcase(os.path.realpath(child)), os.path.normcase(os.path.realpath(parent))
    return c == q or c.startswith(q + os.sep)


def default_out():
    prof = launcher_profile()
    if prof:   # the launcher's game reads romfs mods from profile\mods\<mod>\romfs only
        return os.path.join(prof, 'mods', os.path.basename(os.path.dirname(HERE)), 'romfs')
    if os.path.basename(HERE).lower() == 'head-patch':
        return os.path.join(os.path.dirname(HERE), 'romfs')
    return os.path.join(HERE, 'output', 'romfs')


def write_file(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + '.tmp'
    with open(tmp, 'wb') as f:
        f.write(data)
    os.replace(tmp, path)


def other_mods(out):
    """Other mod folders beside ours that carry a size table or the player pack (only one mod's copy wins)."""
    mod = os.path.dirname(os.path.abspath(out))
    top = os.path.dirname(mod)
    found = []
    try:
        names = sorted(os.listdir(top))
    except OSError:
        return found
    for n in names:
        d = os.path.join(top, n)
        if os.path.normcase(d) == os.path.normcase(mod) or not os.path.isdir(d) or n.startswith('_'):
            continue
        hits = []
        res = os.path.join(d, 'romfs', 'System', 'Resource')
        if os.path.isdir(res):
            hits += [f for f in sorted(os.listdir(res)) if f.startswith('ResourceSizeTable') and f.endswith('.rsizetable.zs')]
        if os.path.isfile(os.path.join(d, 'romfs', 'Pack', 'Actor', 'Player_Adult.pack.zs')):
            hits.append('Player_Adult.pack.zs')
        if hits:
            found.append((n, hits))
    return found


# files a model mod (Linkle 2026-12) may replace: the patch then starts from the mod's copy, so both changes are kept
# (its size table too: ours wins over it, so it must carry the mod's entries)
MOD_SOURCES = OUTPUTS


def mod_path(prof, entry):
    return os.path.join(prof, p((entry.get('path') or '').replace('\\', '/')))


def mod_dirs(out_dir):
    """The other mods the game reads romfs files from, in load order -> (list of (name, folder), rule, the profile's mod
    entries or None). Longshot (the output in a profile's mods folder): the profile's mods that are on, in its order;
    the later one wins a file. Other ports: the folders beside ours by name (case ignored), without _-prefixed ones;
    the later one wins too (Triforce 2026-12-09: LinkleConversion's size table over Immersive Camera's; 2026-11-20:
    Immersive First Person's over Disable snap-to-target's. Hookshot has the same loader's log lines: assumed)."""
    mod = os.path.dirname(os.path.abspath(out_dir))
    top = os.path.dirname(mod)
    play = launcher_play()
    if play and under(mod, os.path.join(play[0], 'mods')):
        try:
            ents = json.load(open(os.path.join(play[0], 'profile.json'), encoding='utf-8-sig')).get('mods') or []
        except (OSError, ValueError, AttributeError):
            ents = []
        ents = [m for m in ents if isinstance(m, dict)]
        found = []
        for m in ents:
            d = mod_path(play[0], m)
            if m.get('on', True) is not False and os.path.isdir(d) and not under(d, mod):
                found.append((os.path.basename(os.path.normpath(d)), d))
        return found, 'last', ents
    try:
        names = sorted(os.listdir(top), key=lambda n: (n.casefold(), n))
    except OSError:
        return [], 'name', None
    return ([(n, os.path.join(top, n)) for n in names if not n.startswith('_') and os.path.isdir(os.path.join(top, n))
             and os.path.normcase(os.path.join(top, n)) != os.path.normcase(mod)], 'name', None)


def mod_sources(out_dir):
    """-> {romfs path: (mod name, file)} for each of MOD_SOURCES another mod replaces (the copy the game would use)."""
    dirs, _, _ = mod_dirs(out_dir)
    found = {}
    for rel in MOD_SOURCES:
        hits = [(n, os.path.join(d, 'romfs', p(rel))) for n, d in dirs if os.path.isfile(os.path.join(d, 'romfs', p(rel)))]
        if hits:
            found[rel] = hits[-1]   # (the later mod wins)
    return found


PLAYER_PACKS = ['Pack/Actor/Player_Adult.pack.zs', 'Pack/Actor/Player_Child.pack.zs']


def extra_sources(out_dir, romfs):
    """Models a mod's Player pack names (its ModelInfo) besides the ones in OUTPUTS, when a mod ships them (Linkle
    2026-12-09: young Linkle is Model/Npc_Kokiri_WC_002.Player_Linkle_Child, named in her Player_Child.pack)
    -> {romfs path: (mod name, file)}, the later mod's copy."""
    from hsfmt import Zs, sarc_read
    import byml_rw
    dirs, _, _ = mod_dirs(out_dir)

    def last(rel):
        hits = [(n, os.path.join(d, 'romfs', p(rel))) for n, d in dirs if os.path.isfile(os.path.join(d, 'romfs', p(rel)))]
        return hits[-1] if hits else None

    zs, found = None, {}
    for pk in PLAYER_PACKS:
        hit = last(pk)
        if not hit:
            continue
        zs = zs or Zs(os.path.join(romfs, p(ZSDIC)))
        try:
            files = sarc_read(zs.dec(open(hit[1], 'rb').read()))[0]
        except Exception:   # noqa: BLE001  (a pack we cannot read: its models are not looked for)
            continue
        for n, d in sorted(files.items()):
            if not n.startswith('Component/ModelInfo/'):
                continue
            try:
                info = byml_rw.read(d)[1]
            except Exception:   # noqa: BLE001
                continue
            if not isinstance(info, dict) or not info.get('ModelProjectName') or not info.get('FmdbName'):
                continue
            rel = f'Model/{info["ModelProjectName"]}.{info["FmdbName"]}.bfres.zs'
            if rel not in OUTPUTS and rel not in found and last(rel):
                found[rel] = last(rel)
    return found


def stale_models(out_dir, out):
    """model files in the output that this run does not write (a mod's own model from an earlier run; this tool's
    output folder holds nothing else: the mod ships no romfs files)"""
    d = os.path.join(out_dir, 'Model')
    try:
        names = os.listdir(d)
    except OSError:
        return []
    return ['Model/' + n for n in sorted(names) if n.endswith('.bfres.zs') and 'Model/' + n not in OUTPUTS
            and out.get('Model/' + n) is None]


def order_after(out_dir, names):
    """Longshot: our mod moved right after the last of the mods named (the later mod wins a file). Other ports: a
    warning when one of them sorts after ours (the later folder by name wins there too). -> a line or None."""
    if not names:
        return None
    mod = os.path.dirname(os.path.abspath(out_dir))
    me = os.path.basename(mod)
    dirs, rule, ents = mod_dirs(out_dir)
    if rule == 'name':
        after = [n for n, _ in dirs if n in names and (n.casefold(), n) > (me.casefold(), me)]
        if after:
            return (f'WARNING: the game takes a file from the last mod folder by name, so "{after[-1]}" wins over "{me}": '
                    f'the head parts will not hide. Rename the folder "{after[-1]}" so it sorts before "{me}" (for example '
                    f'"0 {after[-1]}"), then start the game.')
        return None
    play = launcher_play()
    paths = [os.path.normcase(os.path.normpath(mod_path(play[0], m))) for m in ents]
    mine = os.path.normcase(os.path.normpath(mod))
    if mine not in paths:
        return None
    want = max(i for i, x in enumerate(paths) if os.path.basename(x) in [os.path.normcase(n) for n in names]) + 1
    have = paths.index(mine) + 1
    if have > want:
        return f'Longshot: "{me}" already loads after {", ".join(names)}.'
    exe, mod_id = play[2], ents[have - 1].get('id') or 'local/' + me
    if exe:
        import subprocess
        try:
            subprocess.run([exe, '--profile', play[0], 'mod', 'order', mod_id, '--to', str(want)],
                           cwd=os.path.dirname(exe), capture_output=True, timeout=120)
            now = json.load(open(os.path.join(play[0], 'profile.json'), encoding='utf-8-sig')).get('mods') or []
            if [m.get('path') for m in now].index(ents[have - 1].get('path')) + 1 == want:
                return f'Longshot: "{me}" moved after {", ".join(names)} in the load order (its files win).'
        except (OSError, ValueError, AttributeError, subprocess.SubprocessError):
            pass
    return (f'Longshot: move "{me}" below {", ".join(names)} in the Mods tab (Insert menu), or run:\n'
            f'    "{exe}" --profile "{play[0]}" mod order "{mod_id}" --to {want}')


def check_tools():
    # Python 3.14+ has zstd built in (compression.zstd); older ones need the package "zstandard"
    if importlib.util.find_spec('zstandard') is None and sys.version_info < (3, 14):
        raise Stop(f'Python {sys.version_info[0]}.{sys.version_info[1]} needs the package "zstandard". Either install\n'
                   'Python 3.14 or newer from https://www.python.org/downloads/ (no package needed), or run this\n'
                   'one line in PowerShell, then run again:\n'
                   f'    & "{sys.executable}" -m pip install zstandard')
    for f in ('head_split.py', 'head_split_known.json', 'hsfmt.py', 'byml_rw.py'):
        if not os.path.isfile(os.path.join(HERE, f)):
            raise Stop(f'The patcher file {f} is missing from {HERE}. Unpack the whole mod zip again.')


def read_sources(hs, zs, romfs, targets, step):
    known = json.load(open(hs.KNOWN_PATH))
    srcs, pack_src = {}, None

    def need(rel):
        path = os.path.join(romfs, p(rel))
        if not os.path.isfile(path):
            raise Stop(f'The game file {rel} is missing in {romfs}. Use the romfs folder of the dumped game (version 1.1.1).')
        return path

    def verify(key, data):
        h = hashlib.sha256(data).hexdigest()
        if known.get(key) != {'size': len(data), 'sha256': h}:
            raise Stop(f'This tool supports game 1.1.1 files only; found a different version of {key.split("/")[-1]} '
                       f'(size {len(data)}, sha256 {h[:12]}...). Nothing was written.')

    for m in targets:
        comp = open(need(hs.romfs_name(m)), 'rb').read()
        srcs[m] = (comp, zs.dec(comp))
        verify(hs.romfs_name(m)[:-3], srcs[m][1])
        step(f'  {m} ... ok (game 1.1.1)')
    pc = open(need(hs.PACK + '.zs'), 'rb').read()
    pack_src = (pc, zs.dec(pc))
    verify(hs.PACK, pack_src[1])
    step('  Player_Adult.pack ... ok (game 1.1.1)')
    rc = zs.dec(open(need(hs.RSTB + '.zs'), 'rb').read())
    verify(hs.RSTB, rc)
    step('  size table ... ok (game 1.1.1)')
    return srcs, pack_src


def build(romfs, debug, mods=None):
    """-> ({output path: bytes, or None: not patched (any copy of ours there goes)}, {output path: mod name} of the
    files patched from another mod's copy). mods: mod_sources(). The game's files are checked (1.1.1) in any case; the
    size table always starts from the game's."""
    import head_split as hs
    from hsfmt import Zs, sarc_read
    log = print if debug else (lambda *a, **k: None)
    targets = list(hs.TARGETS)
    mods = mods or {}
    say('1/4 Checking your game files')
    zs = Zs(os.path.join(romfs, p(ZSDIC)))
    srcs, pack_src = read_sources(hs, zs, romfs, targets, say)

    def from_mod(rel):
        name, f = mods[rel]
        try:
            comp = open(f, 'rb').read()
            return comp, zs.dec(comp)
        except Exception as e:   # noqa: BLE001
            raise Stop(f'Could not read {rel.split("/")[-1]} of the mod "{name}" ({type(e).__name__}: {e}). '
                       'Nothing was written.')

    say('2/4 Patching the models (a minute or so)')
    out, sizes, used, mats = {}, {}, {}, None
    base = mods[hs.RSTB + '.zs'][0] if hs.RSTB + '.zs' in mods else None   # whose size table we start from
    floor = set()   # entries for another mod's file: at least its new size
    extra = [(r.split('/')[-1][:-len('.bfres.zs')], r) for r in mods if r.startswith('Model/') and r not in OUTPUTS]
    for m, rel in [(m, hs.romfs_name(m)) for m in targets] + extra:
        foreign = rel in mods
        comp, src = from_mod(rel) if foreign else srcs[m]
        say(f'  {m}{" (from " + mods[rel][0] + ")" if foreign else ""} ... ', end='')
        tg = None
        if foreign:
            tg, _ = hs.targets_in(src, m)
            tg = (tg or []) + hs.extra_targets(src, tg or [])
            if not tg:   # none of the known part lists in the mod's model: its own copy stays in use
                out[rel] = None
                say('skipped (parts not known)')
                continue
        try:
            new, rep = hs.split(src, m, log, targets=tg, foreign=foreign)
            hs.check(new, src, m, log, foreign=foreign)
        except hs.Bad as e:
            if not foreign:
                raise
            raise Stop(f'The model {m} of the mod "{mods[rel][0]}" could not be patched ({e}). Nothing was written.')
        packed = zs.enc(new, zs.dict_id(comp))
        if zs.dec(packed) != new:
            raise Stop('Internal check failed (compression round trip). Nothing was written.')
        out[rel] = packed
        # (old: the file the table's entry was made for: the mod's own when the table is the mod's too, else the game's)
        sizes[rel[:-3]] = (len(src) if foreign and (mods[rel][0] == base or m not in srcs) else len(srcs[m][1]), len(new))
        if foreign:
            floor.add(rel[:-3])
        if foreign:
            used[rel] = mods[rel][0]
            if m == 'Player_Adult':
                mats = list(dict.fromkeys(x['material'][:-len(hs.SUFFIX)] for x in rep['shapes']))
        say('ok')
    say('3/4 Patching Player_Adult.pack and the size table ... ', end='')
    rel = hs.PACK + '.zs'
    psrc = from_mod(rel) if rel in mods else pack_src
    try:
        new, added, bg = hs.pack_edit(psrc[1], log, mats)
    except hs.Bad as e:
        if rel not in mods:
            raise
        raise Stop(f'Player_Adult.pack of the mod "{mods[rel][0]}" could not be patched ({e}). Nothing was written.')
    packed = zs.enc(new, zs.dict_id(psrc[0]))
    if zs.dec(packed) != new:
        raise Stop('Internal check failed (compression round trip). Nothing was written.')
    out[rel] = packed
    if rel in mods:
        used[rel] = mods[rel][0]
    own = rel in mods and mods[rel][0] == base
    sizes[hs.PACK] = (len((psrc if own else pack_src)[1]), len(new))
    sizes[hs.EQUIP] = (bg[0] if own else len(sarc_read(pack_src[1])[0][hs.EQUIP]), bg[1])
    if rel in mods:
        floor |= {hs.PACK, hs.EQUIP}
    rtab = None
    if base:
        rtab = from_mod(hs.RSTB + '.zs')[0]
        used[hs.RSTB + '.zs'] = base
    try:
        rz, _ = hs.rstb_edit(zs, romfs, sizes, log, comp=rtab, floor=floor)
    except hs.Bad as e:
        if not base:
            raise
        raise Stop(f'The size table of the mod "{base}" could not be read ({e}). Nothing was written.')
    out[hs.RSTB + '.zs'] = rz
    say('ok')
    return out, used


def switch_on_in_profile(out_dir):
    """Longshot v4: a mod folder new to a profile that was built or played starts off ("on": false, "copied": true in
    profile.json). Switch this mod's folder on with Longshot.exe's own `mod enable` (it records the folder first).
    -> a line for the user, or None when the output is not a Longshot profile's mods folder."""
    play = launcher_play()
    if not play or not play[2]:
        return None
    prof, _, exe = play
    mod_dir = os.path.dirname(out_dir)   # <profile>\mods\<name>\romfs -> <profile>\mods\<name>
    if not under(mod_dir, os.path.join(prof, 'mods')):
        return None
    name = os.path.basename(mod_dir)
    import re, subprocess
    ids = ['local/' + name, 'local/' + re.sub(r'[^a-z0-9]+', '-', name.lower()).strip('-')]

    def state():
        try:
            mods = json.load(open(os.path.join(prof, 'profile.json'), encoding='utf-8-sig')).get('mods') or []
        except (OSError, ValueError, AttributeError):
            return None
        for m in mods:
            if isinstance(m, dict) and (m.get('path') or '').replace('\\', '/').rstrip('/') == 'mods/' + name:
                return m
        return None

    m = state()
    if m and m.get('on', True) is not False:
        return f'Longshot: "{name}" is on in the profile.'
    for mod_id in dict.fromkeys(ids):
        m = state()
        if m and m.get('on', True) is not False:
            break
        try:
            subprocess.run([exe, '--profile', prof, 'mod', 'enable', (m or {}).get('id') or mod_id],
                           cwd=os.path.dirname(exe), capture_output=True, timeout=120)
        except (OSError, subprocess.SubprocessError):
            break
    m = state()
    if m and m.get('on', True) is not False:
        return f'Longshot: "{name}" switched on in the profile.'
    return (f'Longshot: switch "{name}" on in the game\'s Mods tab (Insert menu), or run:\n'
            f'    "{exe}" --profile "{prof}" mod enable "{ids[0]}"')


def warn_others(out_dir, used=None):
    merged = set((used or {}).values())
    for n, hits in other_mods(out_dir):
        if n in merged:   # its pack / size table is the one patched
            hits = [h for h in hits if h != 'Player_Adult.pack.zs' and not h.startswith('ResourceSizeTable')]
        if not hits:
            continue
        say(f'WARNING: the mod folder "{n}" also has {", ".join(hits)}. Only one mod\'s copy of a file is used, '
            'so the head parts may not hide (or the other mod may lose its change). Turn one of the two off.')


def do_undo(out_dir):
    say('Hide head parts: undo')
    removed = []
    for rel in OUTPUTS + stale_models(out_dir, {}):
        f = os.path.join(out_dir, p(rel))
        if os.path.isfile(f):
            os.remove(f)
            removed.append(rel)
    for sub in ('Model', 'Pack/Actor', 'Pack', 'System/Resource', 'System', ''):   # only folders left empty
        d = os.path.join(out_dir, p(sub)) if sub else out_dir
        try:
            os.rmdir(d)
        except OSError:
            pass
    say()
    if not removed:
        say(f'Nothing to undo: none of the patched files is in {out_dir}.')
        return
    say(f'Removed {len(removed)} file(s) from {out_dir}:')
    for r in removed:
        say('  ' + r)
    say('The head parts show in first person again after the next start of the game.')


def main():
    ap = argparse.ArgumentParser(description='Hide head parts patcher: prepares your game files so the mod can hide Link\'s '
                                 'cap, fringe and earrings in first person.')
    ap.add_argument('romfs_pos', nargs='?', metavar='ROMFS', help='same as --romfs (so a folder can be dropped on the .bat)')
    ap.add_argument('--romfs', help='romfs folder of your dumped game (default: found by itself)')
    ap.add_argument('--out', help='where to write (default: the mod\'s romfs folder next to head-patch)')
    ap.add_argument('--undo', action='store_true', help='delete the files this tool wrote')
    ap.add_argument('--yes', action='store_true', help='unpack a .nup game (about 26 GB, deleted again) without asking')
    ap.add_argument('--debug', action='store_true', help='show the full error trace')
    o = ap.parse_args()
    global YES
    YES = o.yes
    out_dir = os.path.abspath(o.out) if o.out else default_out()
    try:
        if o.undo:
            return do_undo(out_dir)
        say('Hide head parts for Immersive Camera (game version 1.1.1)')
        say()
        check_tools()
        romfs, how = resolve_romfs(o.romfs or o.romfs_pos)
        if under(out_dir, romfs):
            raise Stop('The output folder is inside your game files; your game files are never changed. Use --out with another folder.')
        say(f'Game files: {romfs} ({how})')
        say(f'Output:     {out_dir}')
        say()
        mods = mod_sources(out_dir)
        extra = extra_sources(out_dir, romfs)
        mods.update(extra)
        for rel, (n, _) in mods.items():
            say(f'Mod file:   {rel.split("/")[-1]} from "{n}" '
                f'({"its own model for Link, " if rel in extra else ""}patched, its changes kept)')
        if mods:
            say()
        out, used = build(romfs, o.debug, mods)
        say('4/4 Writing the patched files ... ', end='')
        assert set(OUTPUTS) <= set(out), 'file list differs'
        gone = [rel for rel in OUTPUTS if out[rel] is None and os.path.isfile(os.path.join(out_dir, p(rel)))]
        gone += stale_models(out_dir, out)
        for rel in gone:   # (the mod's own copy is used instead)
            os.remove(os.path.join(out_dir, p(rel)))
        todo = [rel for rel in out if out[rel] is not None and not (
            os.path.isfile(os.path.join(out_dir, p(rel))) and open(os.path.join(out_dir, p(rel)), 'rb').read() == out[rel])]
        for rel in todo:
            write_file(os.path.join(out_dir, p(rel)), out[rel])
        say('ok' if todo else 'nothing to write')
        say()
        say('=' * 60)
        if todo:
            say(f'Done. {len(todo)} file(s) written to:\n  {out_dir}')
            for rel in todo:
                say(f'  {rel}')
        else:
            say(f'Already patched, nothing to do. All {sum(v is not None for v in out.values())} files in {out_dir} '
                'are current.')
        for rel in [r for r in out if out[r] is None]:
            say(f'Not patched: {rel.split("/")[-1]} of "{mods[rel][0]}" (its parts are not known); '
                f'{"our copy removed, " if rel in gone else ""}the mod\'s own copy is used.')
        if used:
            say(f'Patched from the copies of {", ".join(sorted(set(used.values())))}. Run this tool again after adding, '
                'removing or updating a mod that changes Link\'s model.')
        say()
        on = switch_on_in_profile(out_dir)
        if on:
            say(on)
            say()
        order = order_after(out_dir, sorted(set(n for n, _ in mods.values())))
        if order:
            say(order)
            say()
        say('Next:  start the game. First person now hides the cap, fringe and earrings.')
        say('Undo:  run this tool again with --undo (or delete the files listed above).')
        warn_others(out_dir, used)
        say('=' * 60)
    except Stop as e:
        if o.debug:
            raise
        say()
        say('STOP: ' + str(e))
        return 1
    except Exception as e:   # noqa: BLE001
        if o.debug:
            raise
        say()
        say(f'STOP: something unexpected went wrong ({type(e).__name__}: {e}). Nothing in your game files was changed. '
            'Run again with --debug and send the output to the mod author.')
        return 1
    except KeyboardInterrupt:
        say('\nStopped.')
        return 1
    finally:
        for tmp in NUP_TMP:   # the romfs unpacked from a .nup (about 26 GB)
            import shutil
            shutil.rmtree(tmp, ignore_errors=True)
            say(f'Deleted the unpacked copy {tmp}' if not os.path.exists(tmp) else f'Could not delete {tmp}: delete it yourself.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
