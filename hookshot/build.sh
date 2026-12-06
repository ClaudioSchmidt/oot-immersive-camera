#!/bin/sh
# Hookshot build (msys2 ucrt64 g++): out/hookshot/immersive-camera.dll = this mod (the same src/main.cpp as the
# Switch build, -DHOOKSHOT); goes to <Hookshot>\mods\Immersive Camera\hsml\. Built on HSML
# (../../hsml, HSML_DIR to override): its loader is bin\dbghelp.dll (sh ../../hsml/build.sh -> hsml/out/).
# Test: sh build.sh test  (offline against hookshot.exe, no game needed: the functions this mod hooks and calls)
# Linux (HSML 2.1; on Linux or in WSL with g++ 12 or newer, HSML's checkout beside this one):
#   sh build.sh linux                  out/linux/immersive-camera.so + out/linux/mod.txt: this mod for a port's Linux
#                                      build, into <game>/mods/Immersive Camera/hsml/ (mod.txt beside hsml/)
#   sh build.sh linux-test             the test list below against the port's ELF (hsml: sh build.sh linux test)
#   sh build.sh linux-settings-test    the settings test below with the .so (the same golden files)
# The page registers with HSML's Linux menu (hsml/libhsml-ui.so) as on Windows; HSML checks it offline with
# `sh build.sh linux ui-check-mod <this .so> <folder>`. Without that menu the mod runs from oot_immersive_camera.txt.
# The previews (menu_preview.cpp, ../src/ui_paint.cpp) are Windows only and not built; -z defs makes anything the mod
# would need from them a build error.
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/ucrt64/bin:$PATH
HSML="${HSML_DIR:-../../hsml}"
FLAGS="-O2 -std=c++17 -Wall -Wno-unused-function -Wno-format"
LINK="-shared -static -static-libgcc -static-libstdc++"
testlist() {   # h = hooked (calc, link, view, pcam: prologue checked), then the game functions main.cpp calls, @ = Hookshot's own
    M=0x80020000
    for o in 0x2af7f0 0x2c215e0 0x4c48c0 0x624c80 0x37b9cc0 0x37ba100 0xe27130 0xe1f170 0x4aaa80 0x4aa890 0xc025d0; do printf 'h%x ' $((M + o)); done
    for o in 0x3ad0d50 0x4f8e00 0x9d7160 0x3c42800 0x3c427f0 0x3c42830 0x4c5fc0; do printf '%x ' $((M + o)); done
    # the port's own functions hs_rt.cpp hooks, as it picks them: the old names first, else Longshot nightly's (Rust names
    # with the crate hash of nightly-1179, see hs_rt.cpp SYM_*); a port with neither runs without (logged), not checked
    S=$(nm "$1" 2>/dev/null | awk '{print $NF}' | grep -xE 'hos_mouse_camera|hos_oot_fov|hos_mouse_take|hos_mouse_cam_ran|_RNvNtNtCs9ufMulZCz3R_9game_core6camera(5mouse6update|4lens7lens_by)')
    has() { echo "$S" | grep -qx "$1"; }
    if has hos_mouse_camera; then printf '@hos_mouse_camera '
    elif has _RNvNtNtCs9ufMulZCz3R_9game_core6camera5mouse6update; then printf '@_RNvNtNtCs9ufMulZCz3R_9game_core6camera5mouse6update @hos_mouse_cam_ran '
    else echo "testlist: no mouse camera to hook in $1 (first person: the mouse is the right stick)" >&2; fi
    if has hos_oot_fov; then printf '@hos_oot_fov '
    elif has _RNvNtNtCs9ufMulZCz3R_9game_core6camera4lens7lens_by; then printf '@_RNvNtNtCs9ufMulZCz3R_9game_core6camera4lens7lens_by '
    else echo "testlist: no field of view hook in $1 (the port's Field of view, if any, also scales first person)" >&2; fi
    if has hos_mouse_take; then printf '@hos_mouse_take'; else echo "testlist: no hos_mouse_take in $1 (no aim mouse loop)" >&2; fi
}
if [ "$1" = test ]; then
    exec sh "$HSML/build.sh" test $(testlist "${HOOKSHOT_EXE:-D:/Gaming/EmulationLibrary/Switch 2/Ocarina of Time Remake/windows/ports/Hookshot/bin/hookshot.exe}")   # (HSML's default exe)
fi
if [ "$1" = linux-test ]; then
    exec sh "$HSML/build.sh" linux test $(testlist "${HOOKSHOT_ELF:-$HOME/hs/out/bin/hookshot}")
fi
if [ "$1" = linux ]; then
    L=../out/linux; OBJ=../build/linux-imgui; mkdir -p $L $OBJ
    COMPAT="-include $HSML/loader/linux/glibc_compat.h"   # (what glibc 2.35 has: see there)
    LFLAGS="-O2 -std=c++17 -Wall -Wno-unused-function -Wno-format -fPIC -fvisibility=hidden $COMPAT"
    LSO="-shared -static-libstdc++ -static-libgcc -Wl,-z,defs -Wl,-z,noexecstack"
    IMGUI=../vendor/imgui
    IMFLAGS="-include $HSML/sdk/hsml_imconfig.h -I$IMGUI"
    for f in imgui imgui_draw imgui_tables imgui_widgets; do
        o=$OBJ/$f.o
        [ -f $o ] && [ $o -nt $IMGUI/$f.cpp ] && [ $o -nt "$HSML/sdk/hsml_imconfig.h" ] && [ $o -nt "$HSML/loader/linux/glibc_compat.h" ] || g++ -O2 -std=c++17 -fPIC -fvisibility=hidden $COMPAT $IMFLAGS -c $IMGUI/$f.cpp -o $o
    done
    g++ $LFLAGS $IMFLAGS -DHOOKSHOT -I. -I../src -I"$HSML/sdk" $LSO -o $L/immersive-camera.so ../src/main.cpp hs_rt.cpp "$HSML/sdk/hsml_mod.cpp" "$HSML/sdk/hsml_menu.cpp" $OBJ/*.o
    sed "s/@VERSION@/$(sed -n 's/^#define FP_RELEASE "\([^"]*\)".*/\1/p' ../src/main.cpp)/" mod.txt.in > $L/mod.txt
    echo built $L/immersive-camera.so
    exit 0
fi
# Settings test: sh build.sh settings-test [update]   (offline, the DLL must be built: no game needed)
# Each file in ../tests/settings/in (settings files; preset-*.txt = presets) is read by the built DLL and written again
# (pass 1), that output read and written twice more (pass 2, 3). Checks: no line "not understood" in its own output,
# pass 3 = pass 2 (a Save changes nothing; an old file's first save may still reorder a list), pass 1 =
# ../tests/settings/golden/<file> (the output a known-good build gave). 1.12.157 (phase 15a, test A27): after each read
# every Link x camera mode slot goes into the game's values once: they hold that slot's values, and a file without
# [slot] sections plays as its plain lines say in all four (the "slots:" line of pass 1; exit 253 = failed). 1.12.160: then the header check (A26 / A28: the menu edits
# adult_third only; its "header:" line, 253 too).
# "update" writes the golden files instead of comparing (only after a change that is meant to change the file).
if [ "$1" = settings-test ] || [ "$1" = linux-settings-test ]; then
    T=../tests/settings; O=../build/settings-test; DLL=../out/hookshot/immersive-camera.dll; X=../build/settings_test.exe
    if [ "$1" = linux-settings-test ]; then   # (Linux: the .so, a runner of its own; "update" is Windows only)
        O=../build/linux-settings-test; DLL=../out/linux/immersive-camera.so; X=../build/linux-settings-test.bin; set -- "$1"
    fi
    rm -rf $O; mkdir -p $O $T/golden
    if [ "$X" = ../build/settings_test.exe ]; then g++ -O1 -std=c++17 -static -o $X settings_test.cpp
    else g++ -O1 -std=c++17 -o $X settings_test.cpp; fi
    fail=0; n=0
    for f in $T/in/*.txt; do
        b=$(basename "$f"); n=$((n + 1))
        case "$b" in preset-*) pre=1 ;; *) pre=0 ;; esac
        set +e
        $X $DLL "$f" "$O/1-$b" $pre; bad1=$?
        $X $DLL "$O/1-$b" "$O/2-$b" $pre > /dev/null; bad2=$?
        $X $DLL "$O/2-$b" "$O/3-$b" $pre > /dev/null; bad3=$?
        set -e
        [ $bad1 -lt 255 ] && [ $bad2 -lt 255 ] && [ $bad3 -lt 255 ] || { echo "FAIL $b: could not run"; fail=1; continue; }
        [ $bad1 -ne 253 ] && [ $bad2 -ne 253 ] && [ $bad3 -ne 253 ] || { echo "FAIL $b: slot check (pass 1 / 2 / 3: $bad1 $bad2 $bad3)"; fail=1; }
        [ $bad1 -eq 253 ] && bad1=0; [ $bad2 -eq 253 ] && bad2=0; [ $bad3 -eq 253 ] && bad3=0
        [ $bad2 -eq 0 ] && [ $bad3 -eq 0 ] || { echo "FAIL $b: $bad2 line(s) of its own output not understood"; fail=1; }
        cmp -s "$O/2-$b" "$O/3-$b" || { echo "FAIL $b: another save changes the file (diff $O/2-$b $O/3-$b)"; fail=1; }
        if [ "$2" = update ]; then cp "$O/1-$b" "$T/golden/$b"
        elif ! cmp -s "$O/1-$b" "$T/golden/$b"; then echo "FAIL $b: differs from golden (diff $T/golden/$b $O/1-$b)"; fail=1; fi
        echo "$b: in $bad1 not understood, out $(wc -c < "$O/1-$b") bytes"
    done
    [ $fail -eq 0 ] && echo "settings test: $n files ok" || echo "settings test: FAILED"
    exit $fail
fi
# Menu preview: sh build.sh menu-preview [nx 0|1] [w] [h] [scale]   (offline, the DLL must be built: no game needed)
# The built DLL draws the menu's tabs and paints them with the CPU painter of the Switch build (src/ui_paint.cpp):
# ../build/menu-preview/nx-<tab>.png (nx 1, default: the Switch menu, a 1152 x 994 panel) or pc-<tab>.png.
if [ "$1" = menu-preview ]; then
    O=../build/menu-preview; mkdir -p $O
    g++ -O1 -std=c++17 -static -o ../build/menu_preview.exe menu_preview_test.cpp
    exec ../build/menu_preview.exe ../out/hookshot/immersive-camera.dll $O "${2:-1}" "${3:-1152}" "${4:-994}" "${5:-1.5}"
fi
# Menu as text: sh build.sh menu-text <out file> [nx 0|1] [w] [h] [scale] [settings file]   (offline, the DLL must be built)
# The 8 tabs' labels and values as Dear ImGui's log writes them (tree nodes opened; h tall, e.g. 60000, draws every row):
# a before / after inventory of the menu (HSML 2.1 Phase 5c). The settings file (menu_advanced = 1, menu_debug = 1:
# every row and tab) is read after the first frame. Paths: from the repo's top folder
if [ "$1" = menu-text ]; then
    g++ -O1 -std=c++17 -static -o ../build/menu_preview.exe menu_preview_test.cpp
    cd ..
    exec build/menu_preview.exe out/hookshot/immersive-camera.dll "$2" text "${3:-1}" "${4:-1152}" "${5:-60000}" "${6:-1.5}" ${7:+"$7"}
fi
mkdir -p ../out/hookshot
# The menu (src/menu.inc) is a page in HSML's shared menu (HSML 2.0, hsml-ui.dll): this DLL links Dear ImGui itself,
# the version and settings HSML's menu was built with (v1.91.9 in ../vendor/imgui: git clone --depth 1 -b v1.91.9
# https://github.com/ocornut/imgui ../vendor/imgui; HSML's sdk/hsml_imconfig.h), and draws into the menu's context.
# No Vulkan layer and no window of its own any more (1.10.49's overlay.cpp).
IMGUI=../vendor/imgui
IMFLAGS="-include $HSML/sdk/hsml_imconfig.h -I$IMGUI"
OBJ=../build/hsml-imgui; mkdir -p $OBJ
for f in imgui imgui_draw imgui_tables imgui_widgets; do
    o=$OBJ/$f.o
    [ -f $o ] && [ $o -nt $IMGUI/$f.cpp ] && [ $o -nt "$HSML/sdk/hsml_imconfig.h" ] || g++ -O2 -std=c++17 $IMFLAGS -c $IMGUI/$f.cpp -o $o
done
g++ $FLAGS $IMFLAGS -DHOOKSHOT -I. -I../src -I"$HSML/sdk" $LINK -o ../out/hookshot/immersive-camera.dll ../src/main.cpp hs_rt.cpp menu_preview.cpp ../src/ui_paint.cpp "$HSML/sdk/hsml_mod.cpp" "$HSML/sdk/hsml_menu.cpp" $OBJ/*.o
# what HSML's mod list shows (mods\Immersive Camera\mod.txt), with this build's version
sed "s/@VERSION@/$(sed -n 's/^#define FP_RELEASE "\([^"]*\)".*/\1/p' ../src/main.cpp)/" mod.txt.in > ../out/hookshot/mod.txt
echo built ../out/hookshot/immersive-camera.dll
# this PC only: the fresh build into every port it is installed in (replaces files, see the script; not part of the repo)
[ -f ../../deploy-ports.py ] && python ../../deploy-ports.py immersive-camera || true
