#!/bin/sh
# Build the immersive-camera exlaunch plugin -> out/immersive-camera/exefs/subsdk6. Needs devkitPro (devkitA64).
# Usage: sh build.sh   (from Git Bash; runs make in devkitPro's own msys2 shell)
# Layout: src/main.cpp (+ its src/*.inc parts), src/setting.hpp, and exlaunch in vendor/exlaunch:
#   git clone https://github.com/shadowninja108/exlaunch vendor/exlaunch && git -C vendor/exlaunch checkout f9f4b0d
# The settings page goes into HSML's Mod Menu (../hsml, HSML_DIR to override): this module is a client that carries no
# menu (hsml switch/client/hsml_client.inc; hsml switch/DESIGN.md). Without the HSML module installed it has no menu
# and runs from its settings file.
set -e
cd "$(dirname "$0")"
HSML="${HSML_DIR:-../hsml}"
# exlaunch's Makefile breaks on spaces in the path ("oot remake mods"): then build in a temp folder (BUILD_DIR overrides)
B="${BUILD_DIR:-build}"
case "$PWD" in *" "*) [ -z "$BUILD_DIR" ] && B="$(cygpath -u "${TEMP:-/tmp}")/oot-first-person-build" ;; esac
rm -rf "$B/exl" && mkdir -p "$B" && cp -r vendor/exlaunch "$B/exl" && rm -rf "$B/exl/.git"
P="$B/exl/source/program"
cp src/*.cpp src/*.hpp src/*.inc "$P/"
rm -f "$P/ui_paint.cpp" "$P/ui_paint.hpp"   # (the painter: the offline menu preview's, hookshot/build.sh; the host paints)
# the shipped preset, built in: a first start without OoT-Mods on the SD card takes it (src/hooks_switch.inc)
python - "release/presets/Immersive WiP.txt" "$P/preset_default.inc" <<'PY'
import sys
t = open(sys.argv[1], encoding='utf-8').read()
assert ')FPPRESET"' not in t
open(sys.argv[2], 'w', encoding='utf-8', newline=chr(10)).write('static const char FP_PRESET_TEXT[] = R"FPPRESET(' + t + ')FPPRESET";' + chr(10))
PY
# Dear ImGui v1.91.9 (vendor/imgui, as the Hookshot build: git clone --depth 1 -b v1.91.9
# https://github.com/ocornut/imgui vendor/imgui), its core only, configured by HSML's switch/nx_imconfig.h (the same file
# in every Switch mod: the page draws with this copy into the hosting module's context)
I=vendor/imgui
cp $I/imgui.cpp $I/imgui_draw.cpp $I/imgui_tables.cpp $I/imgui_widgets.cpp $I/imgui_demo.cpp $I/imgui.h $I/imgui_internal.h $I/imstb_rectpack.h $I/imstb_textedit.h $I/imstb_truetype.h "$P/"
cp "$HSML/switch/nx_imconfig.h" "$P/imconfig.h"
# HSML's client side: hsml.h one folder above (hsml_nx.h and hsml_menu.hpp include "../hsml.h"); the menu kit
# (sdk/hsml_kit.hpp, HSML 2.1) that src/menu.inc builds its page from
cp "$HSML/hsml.h" "$B/exl/source/"
cp "$HSML/sdk/hsml_menu.cpp" "$HSML/sdk/hsml_menu.hpp" "$HSML/sdk/hsml_kit.hpp" "$HSML/switch/hsml_nx.h" "$HSML/switch/nx_fs.hpp" "$HSML/switch/client/hsml_client.inc" "$P/"
# 0.9.0 / 1.0.0 release: the build folder's absolute path (with the Windows user name) stays out of the binary's assert texts
MAP="-ffile-prefix-map=$(cygpath -m "$(cd "$B" && pwd)")=build"
/c/devkitPro/msys2/usr/bin/bash.exe -lc "export DEVKITPRO=/opt/devkitpro; cd '$(cygpath -m "$B")/exl' && make -j8 LIBS=-lm CXX_FLAGS=\"$MAP -Wno-non-c-typedef-for-linkage -Wno-unused-function -Wno-error=array-bounds -Wno-error=format-truncation\""
OUT=out/immersive-camera/exefs/subsdk6
mkdir -p "$(dirname "$OUT")"
cp "$B/exl/deploy/subsdk9" "$OUT"
ls -l "$OUT"
