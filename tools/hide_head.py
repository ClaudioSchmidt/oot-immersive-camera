"""Hide head parts patcher: prepares your own game files so the mod can hide Link's cap, fringe and earrings in first person.

Normal use: double-click "Hide head parts.bat" (or run `python hide_head.py`) from the mod's head-patch folder.
It reads your game's romfs (found by itself, or you drag the folder in) and writes patched copies of 6 files into the
mod's own romfs folder. Your game files are only read, never changed.

  python hide_head.py                      # find the romfs, write into ..\\romfs (next to this folder)
  python hide_head.py --romfs <dir>        # the dumped game's romfs folder (also: drag it onto the .bat)
  python hide_head.py --out <dir>          # write somewhere else
  python hide_head.py --undo               # delete the files this tool wrote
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


def launcher_profile():
    """Longshot's launcher layout (nightlies, 2026-12): <version>\\Longshot.exe, <version>\\profile\\profile.json and the
    game folder <version>\\builds\\<name>. There the game reads romfs mods from profile\\mods only (HSML still loads the
    DLLs from the game folder's mods). -> the profile folder when this tool runs in such a game folder, else None."""
    if os.path.basename(HERE).lower() != 'head-patch':
        return None
    game = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))   # head-patch -> <mod> -> mods -> game folder
    if os.path.basename(os.path.dirname(game)).lower() != 'builds':
        return None
    prof = os.path.join(os.path.dirname(os.path.dirname(game)), 'profile')
    return prof if os.path.isfile(os.path.join(prof, 'profile.json')) else None


NUP_TMP = []   # a romfs this run unpacked from a .nup: deleted at the end


def romfs_of_profile(prof):
    """The game the launcher built from (profile.json's "game"): a dump folder's romfs, or a .nup unpacked with the
    version's own Longshot.exe extract-romfs into a folder that is deleted again at the end. -> (romfs, how) or None."""
    try:
        game = json.load(open(os.path.join(prof, 'profile.json'), encoding='utf-8')).get('game')
    except (OSError, ValueError):
        return None
    if not game:
        return None
    if os.path.isdir(game):
        for d in (os.path.join(game, 'romfs'), game):
            if is_romfs(d):
                return d, "the launcher's game folder (profile.json)"
        return None
    if not os.path.isfile(game):
        return None
    import shutil, subprocess
    exe = os.path.join(os.path.dirname(prof), 'Longshot.exe')
    if not os.path.isfile(exe):
        raise Stop(f'Your game is the .nup file {game}, and the Longshot.exe that unpacks it was not found in '
                   f'{os.path.dirname(prof)}. Run again with --romfs "<a folder with the game\'s romfs>".')
    tmp = os.path.join(os.path.dirname(prof), 'hide-head-romfs-tmp')
    need = 30 * 1024 ** 3
    free = shutil.disk_usage(os.path.dirname(prof)).free
    say(f'Your game is a .nup file:\n  {game}\nThe tool needs a few of its files, and Longshot can only unpack all of them '
        f'(about 26 GB) into\n  {tmp}\nThe folder is deleted again when the tool ends.')
    if free < need:
        raise Stop(f'Only {free / 1024 ** 3:.0f} GB are free on that drive (30 GB needed). Free some space, or unpack it '
                   f'yourself elsewhere:\n    "{exe}" extract-romfs --game "{game}" --out "<folder>"\nthen run again with '
                   '--romfs "<folder>".')
    if not sys.stdin or not sys.stdin.isatty():
        raise Stop(f'Unpacking needs your OK: run this tool in a window, or unpack it yourself:\n    "{exe}" extract-romfs '
                   f'--game "{game}" --out "<folder>"\nthen run again with --romfs "<folder>".')
    try:
        ok = input('Unpack it now? (y/n): ').strip().lower()
    except EOFError:
        ok = ''
    if ok not in ('y', 'yes', 'j', 'ja'):
        raise Stop('Nothing unpacked, nothing written.')
    if os.path.exists(tmp):
        shutil.rmtree(tmp)
    NUP_TMP.append(tmp)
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
        prof = None if d else launcher_profile()
        if prof:
            found = romfs_of_profile(prof)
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


def build(romfs, debug):
    import head_split as hs
    from hsfmt import Zs
    log = print if debug else (lambda *a, **k: None)
    targets = list(hs.TARGETS)
    say('1/4 Checking your game files')
    zs = Zs(os.path.join(romfs, p(ZSDIC)))
    srcs, pack_src = read_sources(hs, zs, romfs, targets, say)
    say('2/4 Patching the models (a minute or so)')
    out, sizes = {}, {}
    for m in targets:
        comp, src = srcs[m]
        say(f'  {m} ... ', end='')
        new, rep = hs.split(src, m, log)
        hs.check(new, src, m, log)
        packed = zs.enc(new, zs.dict_id(comp))
        if zs.dec(packed) != new:
            raise Stop('Internal check failed (compression round trip). Nothing was written.')
        out[hs.romfs_name(m)] = packed
        sizes[hs.romfs_name(m)[:-3]] = (len(src), len(new))
        say('ok')
    say('3/4 Patching Player_Adult.pack and the size table ... ', end='')
    new, added, bg = hs.pack_edit(pack_src[1], log)
    packed = zs.enc(new, zs.dict_id(pack_src[0]))
    if zs.dec(packed) != new:
        raise Stop('Internal check failed (compression round trip). Nothing was written.')
    out[hs.PACK + '.zs'] = packed
    sizes[hs.PACK] = (len(pack_src[1]), len(new))
    sizes[hs.EQUIP] = bg
    rz, _ = hs.rstb_edit(zs, romfs, sizes, log)
    out[hs.RSTB + '.zs'] = rz
    say('ok')
    return out


def warn_others(out_dir):
    for n, hits in other_mods(out_dir):
        say(f'WARNING: the mod folder "{n}" also has {", ".join(hits)}. Only one mod\'s copy of a file is used, '
            'so the head parts may not hide (or the other mod may lose its change). Turn one of the two off.')


def do_undo(out_dir):
    say('Hide head parts: undo')
    removed = []
    for rel in OUTPUTS:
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
    ap.add_argument('--debug', action='store_true', help='show the full error trace')
    o = ap.parse_args()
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
        out = build(romfs, o.debug)
        say('4/4 Writing the patched files ... ', end='')
        todo = [rel for rel in OUTPUTS if not (os.path.isfile(os.path.join(out_dir, p(rel))) and
                                              open(os.path.join(out_dir, p(rel)), 'rb').read() == out[rel])]
        assert set(out) == set(OUTPUTS), 'file list differs'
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
            say(f'Already patched, nothing to do. All {len(OUTPUTS)} files in {out_dir} are current.')
        say()
        say('Next:  start the game. First person now hides the cap, fringe and earrings.')
        say('Undo:  run this tool again with --undo (or delete the files listed above).')
        warn_others(out_dir)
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
