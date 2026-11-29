"""Pack an edited model back into the mod: .bfres -> .bfres.zs (zstd, the game's dictionary) -> mod romfs.

Usage:
  python tools/pack_model.py work/models/Player_Adult.bfres            # name from the file name
  python tools/pack_model.py edited.bfres --name Player_Adult
  python tools/pack_model.py --remove Player_Adult                     # take the model out of the mod again
  python tools/pack_model.py --unpack                                  # (re)write work/models/Player_{Adult,Child}.bfres
  python tools/pack_model.py --split                                   # phase 2 head split: build work/split/ only
  python tools/pack_model.py --split --install                         # ... and copy it into fritchii's load folder
  python tools/pack_model.py --split --install --hookshot              # ... into <Hookshot>/mods/Immersive Camera/romfs
  python tools/pack_model.py --split --install --triforce              # ... into <Triforce>/mods/Immersive Camera/romfs
  python tools/pack_model.py --remove-split [--hookshot | --triforce]  # take the split files out again

--split runs tools/head_split.py on the user's own romfs (models with the head parts as own shapes / materials, the
Player_Adult.pack group-list edit, the size table entries) and, with --install, copies its romfs/ tree. The size table
is a full copy of the game's: another mod with its own table must be merged (oot-mod-compat build_compat.py).

The packed file is staged in out/oot-first-person/romfs/Model/ (so deploy.py's robocopy /MIR keeps it) and copied
into fritchii's load folder through WMI Win32_Process Create: files this app writes under %APPDATA% would otherwise
land in its private MSIX folder, invisible to the emulator.

Size: the game's resource size table (RSTB) reserves 9148520 B for Player_Adult, 6014992 B for Player_Child
(decompressed). A bigger file needs an RSTB entry (oot-mod-compat build_compat.py merges those); this script warns.
"""
import argparse, os, shutil, subprocess, sys, time

# oot-mod-compat sits next to this repo (projects\oot remake mods\oot-mod-compat)
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
                                'oot-mod-compat'))
from fmt import Zs, rstb_read, rstb_get  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROMFS = r'D:\Gaming\EmulationLibrary\Switch 2\Ocarina of Time Remake\windows\ports\Hookshot\romfs'
RSTB = 'System/Resource/ResourceSizeTable.Product.111.Nin_Ounce_NVN2.rsizetable.zs'
STAGE = os.path.join(ROOT, 'out', 'oot-first-person', 'romfs', 'Model')
LOAD = os.path.join(os.environ['USERPROFILE'], r'AppData\Roaming\fritchii\load\0400486024DEC000\oot-first-person')
DST = os.path.join(LOAD, 'romfs', 'Model')
MODELS = os.path.join(ROOT, 'work', 'models')
SPLIT = os.path.join(ROOT, 'work', 'split', 'romfs')
HOOKSHOT_MOD = os.path.join(os.path.dirname(ROMFS), 'mods', 'Immersive Camera', 'romfs')
# Triforce: its own install next to Hookshot, same mods/<name>/romfs loader (triforce_log 2026-11-18)
TRIFORCE_MOD = os.path.join(os.path.dirname(os.path.dirname(ROMFS)), 'Triforce', 'mods', 'Immersive Camera', 'romfs')


def fname(name):
    return f'{name}.{name}.bfres.zs'


def wmi(cmd):
    """Run cmd /c <cmd> outside the app's MSIX virtualization; wait for it to finish."""
    ps = ("$r = Invoke-CimMethod -ClassName Win32_Process -MethodName Create -Arguments @{CommandLine='cmd /c "
          + cmd.replace("'", "''") + "'}; $r.ReturnValue; $p = $r.ProcessId; "
          "while (Get-Process -Id $p -ErrorAction SilentlyContinue) { Start-Sleep -Milliseconds 200 }")
    r = subprocess.run(['powershell', '-NoProfile', '-Command', ps], capture_output=True, text=True)
    return (r.stdout + r.stderr).strip()


def show_dst():
    r = subprocess.run(['powershell', '-NoProfile', '-Command',
                        f'if (Test-Path "{DST}") {{ Get-ChildItem "{DST}" | Select Name,Length,LastWriteTime | '
                        'Format-Table -AutoSize | Out-String -Width 200 } else { "(no romfs\\Model in the mod)" }'],
                       capture_output=True, text=True)
    print(r.stdout.strip())


def unpack(zs):
    os.makedirs(MODELS, exist_ok=True)
    for n in ('Player_Adult', 'Player_Child'):
        d = zs.dec(open(os.path.join(ROMFS, 'Model', fname(n)), 'rb').read())
        open(os.path.join(MODELS, n + '.bfres'), 'wb').write(d)
        print(f'{n}.bfres  {len(d)} B  version {d[8:12].hex(" ")}')


def pack(zs, src, name):
    data = open(src, 'rb').read()
    if data[:4] != b'FRES':
        sys.exit(f'{src}: not a BFRES (magic {data[:4]!r})')
    orig = open(os.path.join(ROMFS, 'Model', fname(name)), 'rb').read()
    od = zs.dec(orig)
    if data[8:12] != od[8:12]:
        print(f'WARNING: version {data[8:12].hex(" ")} != game {od[8:12].hex(" ")}')
    print('identical to the game file' if data == od else f'differs from the game file ({len(od)} -> {len(data)} B)')
    limit = rstb_get(rstb_read(zs.dec(open(os.path.join(ROMFS, RSTB), 'rb').read())), f'Model/{name}.{name}.bfres')
    if limit and len(data) > limit:
        print(f'WARNING: {len(data)} B > size table {limit} B: the game may refuse or crash; needs an RSTB entry')
    else:
        print(f'size {len(data)} B <= size table {limit} B')
    packed = zs.enc(data, zs.dict_id(orig))
    assert zs.dec(packed) == data, 'round trip through zstd failed'
    os.makedirs(STAGE, exist_ok=True)
    open(os.path.join(STAGE, fname(name)), 'wb').write(packed)
    print(f'staged {fname(name)}  {len(packed)} B (dict {zs.dict_id(orig)})')
    print('copy:', wmi(f'robocopy "{STAGE}" "{DST}" "{fname(name)}" /R:1 /W:1 /NJH /NJS /NP'))


def remove(name):
    p = os.path.join(STAGE, fname(name))
    if os.path.exists(p):
        os.remove(p)
    print('remove:', wmi(f'del /q "{os.path.join(DST, fname(name))}"'))


def split_files():
    out = []
    for d, _, fs in os.walk(SPLIT):
        out += [os.path.relpath(os.path.join(d, f), SPLIT) for f in fs]
    return sorted(out)


def split(install, hookshot):
    r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'head_split.py'), '--romfs', ROMFS])
    if r.returncode:
        sys.exit('head_split.py stopped: nothing installed')
    files = split_files()
    print('built in work/split/romfs:', *files, sep='\n  ')
    if not install:
        print('not installed (add --install)')
        return
    if hookshot:   # Hookshot reads mods/<name>/romfs itself; the folder is outside %APPDATA%: plain copy
        for f in files:
            os.makedirs(os.path.dirname(os.path.join(HOOKSHOT_MOD, f)), exist_ok=True)
            shutil.copyfile(os.path.join(SPLIT, f), os.path.join(HOOKSHOT_MOD, f))
        print('copied to', HOOKSHOT_MOD)
        return
    stage = os.path.dirname(STAGE)   # out/oot-first-person/romfs
    for f in files:
        os.makedirs(os.path.dirname(os.path.join(stage, f)), exist_ok=True)
        shutil.copyfile(os.path.join(SPLIT, f), os.path.join(stage, f))
    for d in sorted({os.path.dirname(f) for f in files}):
        names = ' '.join(f'"{os.path.basename(f)}"' for f in files if os.path.dirname(f) == d)
        print('copy:', wmi(f'robocopy "{os.path.join(stage, d)}" "{os.path.join(LOAD, "romfs", d)}" {names} '
                           '/R:1 /W:1 /NJH /NJS /NP'))


def remove_split(hookshot):
    files = split_files()
    if not files:
        sys.exit('no work/split/romfs: run --split once (it gives the list of files to remove)')
    for f in files:
        if hookshot:
            p = os.path.join(HOOKSHOT_MOD, f)
            if os.path.exists(p):
                os.remove(p)
            continue
        p = os.path.join(os.path.dirname(STAGE), f)
        if os.path.exists(p):
            os.remove(p)
        print('remove:', f, wmi(f'del /q "{os.path.join(LOAD, "romfs", f)}"'))
    print('removed', len(files), 'files', 'from ' + HOOKSHOT_MOD if hookshot else '')


def main():
    a = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    a.add_argument('bfres', nargs='?')
    a.add_argument('--name', help='Player_Adult / Player_Child (default: from the file name)')
    a.add_argument('--remove', metavar='NAME')
    a.add_argument('--unpack', action='store_true')
    a.add_argument('--split', action='store_true', help='phase 2 head split (tools/head_split.py)')
    a.add_argument('--install', action='store_true', help='with --split: copy the result into the mod')
    a.add_argument('--hookshot', action='store_true', help='--install / --remove-split for Hookshot, not fritchii')
    a.add_argument('--triforce', action='store_true', help='--install / --remove-split for Triforce, not fritchii')
    a.add_argument('--remove-split', action='store_true')
    o = a.parse_args()
    zs = Zs(os.path.join(ROMFS, 'Pack', 'ZsDic.pack.zs'))
    global HOOKSHOT_MOD
    if o.triforce:
        HOOKSHOT_MOD, o.hookshot = TRIFORCE_MOD, True
    if o.split or o.remove_split:
        split(o.install, o.hookshot) if o.split else remove_split(o.hookshot)
        if o.hookshot or not (o.install or o.remove_split):
            return
    elif o.unpack:
        unpack(zs)
    elif o.remove:
        remove(o.remove)
    elif o.bfres:
        name = o.name or os.path.basename(o.bfres).split('.')[0]
        pack(zs, o.bfres, name)
    else:
        a.error('give a .bfres, --remove NAME, --unpack, --split or --remove-split')
    time.sleep(1)
    show_dst()


if __name__ == '__main__':
    main()
