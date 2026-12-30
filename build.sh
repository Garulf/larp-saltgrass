#!/bin/sh
# build/Saltgrass.asi and build/Probe.asi, with mingw-w64. The SDK's headers are compiled once.
set -eu
cd "$(dirname "$0")"
mkdir -p build/ready
export TMPDIR="$PWD/build"
python3 tools/make_pages.py build
CXX="x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -Wno-class-memaccess -isystem $PWD/build/ready -I$PWD -I$PWD/src"
if [ ! -e build/ready/game.h.gch ] || [ sdk/inc/natives.h -nt build/ready/game.h.gch ]; then
    printf '#include <windows.h>\n#include "sdk/inc/natives.h"\n' > build/ready/game.h
    $CXX -x c++-header -o build/ready/game.h.gch build/ready/game.h
fi
$CXX -shared -static -s -include game.h -o build/Probe.asi probe/probe.cpp sdk/lib/ViceHook.lib & probe=$!
$CXX -shared -static -s -include game.h -o build/Saltgrass.asi src/plugin.cpp sdk/lib/ViceHook.lib
wait $probe
