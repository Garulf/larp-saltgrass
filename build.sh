#!/bin/sh
# build/Saltgrass.asi and build/Probe.asi, with mingw-w64 or the C++ compiler for Windows named in CROSS. mingw compiles the SDK's headers once.
set -eu
cd "$(dirname "$0")"
mkdir -p build/ready
export TMPDIR="$PWD/build"
python3 tools/make_pages.py build
CXX="${CROSS:-x86_64-w64-mingw32-g++} -std=c++20 -O2 -Wall -Wextra -Wno-class-memaccess -Wno-format-security -isystem $PWD/build/ready -I$PWD -I$PWD/src"
if [ ! -e build/ready/game.h.gch ] || [ sdk/inc/natives.h -nt build/ready/game.h.gch ]; then
    printf '#include <windows.h>\n#include "sdk/inc/natives.h"\n' > build/ready/game.h
    [ -n "${CROSS:-}" ] || $CXX -x c++-header -o build/ready/game.h.gch build/ready/game.h
fi
# Made anew only when a file it is made of has changed.
is_current() {
    [ -e "build/$1.asi" ] && [ -e "build/$1.d" ] || return 1
    for part in $(sed -e 's/^[^:]*://' -e 's/\\$//' "build/$1.d") build.sh; do
        [ -e "$part" ] && [ ! "$part" -nt "build/$1.asi" ] || return 1
    done
}
plugin() {
    is_current "$1" || $CXX -shared -static -s -include game.h -MMD -MF "build/$1.d" -o "build/$1.asi" "$2" sdk/lib/ViceHook.lib
}
plugin Probe probe/probe.cpp
plugin Saltgrass src/plugin.cpp
