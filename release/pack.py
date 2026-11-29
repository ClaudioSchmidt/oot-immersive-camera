"""Pack the release zips (run after the builds): python release/pack.py [pc|switch|all|linux]   (default all)

  pc      release/v<V>/immersive-camera-windows-v<V>.zip   after: sh hookshot/build.sh   (out/hookshot/)
  switch  release/v<V>/immersive-camera-switch-v<V>.zip     after: sh build.sh            (out/immersive-camera/exefs/subsdk6)
  linux   release/v<V>/immersive-camera-linux-v<V>.zip      after: sh hookshot/build.sh linux   (out/linux/; on Linux or WSL)

<V> is FP_RELEASE in src/main.cpp. Both zips carry the head patcher (head-patch\\ and HEAD-PATCH.txt), the presets in
release/presets/ (if any), the licence notices and release/texts/README.txt. 0.10.2: no source in the zips; it is on GitHub
(https://github.com/ClaudioSchmidt/oot-immersive-camera, tag v<V>; source() below lists what it needs).
Never packed: anything under out/**/romfs (patched copies of Nintendo's model files: each user makes their own).
0.11.0: the Switch zip has no Fast Travel notice: the Switch build is a client of HSML's Mod Menu (hsml
switch/client/hsml_client.inc) and carries no menu, so none of switch/modmenu_nx.inc is in it; the menu needs HSML 2.1.
"""
import os, re, sys, zipfile
root = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
hsml = os.path.abspath(os.path.join(root, '..', 'hsml'))
VERSION = re.search(r'#define FP_RELEASE "([^"]+)"', open(os.path.join(root, 'src', 'main.cpp'), encoding='utf-8').read()).group(1)

HEAD_PATCH = ['hide_head.py', 'Hide head parts.bat', 'head_split.py', 'head_split_known.json', 'hsfmt.py', 'byml_rw.py']
LICENCES = {
    'LICENSE': 'vendor/exlaunch/LICENSE',                       # GPL-2.0, this mod's licence (and exlaunch's)
    'LICENSE-first-person-MIT.txt': 'release/texts/LICENSE-first-person-MIT.txt',  # KaboWabo / Kabosune's First Person
    'LICENSE-HSML-MIT.txt': 'hsml:LICENSE',                     # the SDK and the menu kit (PC); Switch: HSML's client, page SDK and kit
    'LICENSE-imgui-MIT.txt': 'vendor/imgui/LICENSE.txt',        # Dear ImGui, Omar Cornut
}


def tree(base, rel, keep=lambda f: True):
    """Files under base/rel (relative paths, sorted), skipping caches."""
    out = []
    for d, dirs, fs in os.walk(os.path.join(base, rel)):
        dirs[:] = sorted(x for x in dirs if x not in ('__pycache__', '.git'))
        out += [os.path.relpath(os.path.join(d, f), base).replace('\\', '/') for f in sorted(fs) if keep(f)]
    return out


def source():
    """The source copy: what both builds need (exlaunch and Dear ImGui are cloned as build.sh says)."""
    files = {}
    own = ['build.sh', 'README.md'] + tree(root, 'src') + \
          tree(root, 'hookshot', lambda f: re.search(r'\.(cpp|hpp|inc|sh|in)$', f)) + \
          ['tools/' + f for f in HEAD_PATCH + ['pack_model.py']]   # not tune.py: a dev tool with a path on my PC
    for f in own:
        files['source/oot-first-person/' + f] = f
    for f in ['hsml.h', 'LICENSE'] + tree(hsml, 'sdk') + tree(hsml, 'ui') + tree(hsml, 'switch'):
        files['source/hsml/' + f] = 'hsml:' + f
    return files


def presets(dest):
    d = os.path.join(root, 'release', 'presets')
    return {dest + f: 'release/presets/' + f for f in sorted(os.listdir(d)) if f.endswith('.txt')} if os.path.isdir(d) else {}


def pc():
    m = 'mods/Immersive Camera/'
    files = {
        m + 'hsml/immersive-camera.dll': 'out/hookshot/immersive-camera.dll',
        m + 'mod.txt': 'out/hookshot/mod.txt',   # what HSML's mod list shows (written by hookshot/build.sh)
        'README.txt': 'release/texts/README.txt',
        'HEAD-PATCH.txt': 'release/texts/HEAD-PATCH.txt',
    }
    files.update(LICENCES)
    for f in HEAD_PATCH:
        files[m + 'head-patch/' + f] = 'tools/' + f
    for f in sorted(os.listdir(os.path.join(root, 'hookshot'))):   # the images of its info in HSML's menu (banner, banner2 ..)
        if re.fullmatch(r'banner\d?\.(png|jpg|jpeg)', f): files[m + f] = 'hookshot/' + f
    files.update(presets(m + 'presets/'))   # 1.12.135: the mod's own presets\, where the menu's Presets tab looks (was the port folder's)
    return 'immersive-camera-windows-v%s.zip' % VERSION, files


def linux():
    """HSML 2.1, Linux (not released before a run on Linux): pc()'s layout with the .so of sh hookshot/build.sh linux
    and release/texts/README-linux.txt as README.txt (README.txt stays the PC and Switch zips'). No head patch: its tools
    are tried on Windows only."""
    m = 'mods/Immersive Camera/'
    so = os.path.join(root, 'out', 'linux', 'immersive-camera.so')
    if not os.path.exists(so) or os.path.getmtime(so) < os.path.getmtime(os.path.join(root, 'src', 'main.cpp')):
        sys.exit('out/linux/immersive-camera.so missing or older than src/main.cpp: run sh hookshot/build.sh linux (on Linux or in WSL)')
    files = {
        m + 'hsml/immersive-camera.so': 'out/linux/immersive-camera.so',
        m + 'mod.txt': 'out/linux/mod.txt',
        'README.txt': 'release/texts/README-linux.txt',
    }
    files.update(LICENCES)
    for f in sorted(os.listdir(os.path.join(root, 'hookshot'))):
        if re.fullmatch(r'banner\d?\.(png|jpg|jpeg)', f): files[m + f] = 'hookshot/' + f
    files.update(presets(m + 'presets/'))
    return 'immersive-camera-linux-v%s.zip' % VERSION, files


def switch():
    m = 'immersive-camera/'
    files = {
        m + 'exefs/subsdk6': 'out/immersive-camera/exefs/subsdk6',
        'README.txt': 'release/texts/README.txt',
        'HEAD-PATCH.txt': 'release/texts/HEAD-PATCH.txt',
    }
    files.update(LICENCES)
    for f in HEAD_PATCH:   # it writes into immersive-camera\romfs (next to head-patch\)
        files[m + 'head-patch/' + f] = 'tools/' + f
    files.update(presets('OoT-Mods/presets/'))   # the SD card's OoT-Mods/presets/, where the menu's Presets tab looks
    return 'immersive-camera-switch-v%s.zip' % VERSION, files


def release_dir(name):
    """release/v<V>/ for a zip named ...-v<V>.zip: the current version's folder (what goes on GameBanana). A version
    folder of an older version moves to release/old/ when a newer one is packed (2026-11-27: release/ sorted into
    v<V>/, old/, texts/, gamebanana/)"""
    ver = re.search(r'-v(\d+\.\d+\.\d+)\.zip$', name).group(1)
    rel = os.path.join(root, 'release')
    for d in os.listdir(rel):
        if re.fullmatch(r'v\d+\.\d+\.\d+', d) and d != 'v' + ver and os.path.isdir(os.path.join(rel, d)):
            os.makedirs(os.path.join(rel, 'old'), exist_ok=True)
            os.replace(os.path.join(rel, d), os.path.join(rel, 'old', d))
            print('release/%s -> release/old/%s' % (d, d))
    out = os.path.join(rel, 'v' + ver)
    os.makedirs(out, exist_ok=True)
    return out


def pack(name, files):
    out = os.path.join(release_dir(name), name)
    for arc, src in files.items():
        assert '/romfs/' not in src, src
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for arc, src in files.items():
            z.write(os.path.join(hsml, src[5:]) if src.startswith('hsml:') else os.path.join(root, src), arc)
    print(out, os.path.getsize(out), 'bytes,', len(files), 'files')


if __name__ == '__main__':
    what = sys.argv[1] if len(sys.argv) > 1 else 'all'   # (all: pc and switch; linux only when named)
    for t in (['pc', 'switch'] if what == 'all' else [what]):
        pack(*{'pc': pc, 'switch': switch, 'linux': linux}[t]())
