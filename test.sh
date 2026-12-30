#!/usr/bin/env bash
# Builds and runs every suite in tests/, four at a time. None of them needs the game.
# CXX names the compiler, CHECKS its run-time checks, GUARD a library to load into each suite.
set -eu
cd "$(dirname "$0")"
mkdir -p build
python3 tools/make_pages.py build
export TMPDIR="$PWD/build" CXX=${CXX:-g++} CHECKS=${CHECKS:--fsanitize=address,undefined} GUARD=${GUARD:-}
# Compiled anew only when a file it is made of has changed. Every suite runs each time.
is_current() {
    [ -x "build/$1" ] && [ -e "build/$1.d" ] || return 1
    for part in $(sed -e 's/^[^:]*://' -e 's/\\$//' "build/$1.d") test.sh; do
        [ -e "$part" ] && [ ! "$part" -nt "build/$1" ] || return 1
    done
}
suite() {
    is_current "$1" || $CXX -std=c++20 -O0 -Wall -Wextra -Wconversion -Werror $CHECKS -fno-sanitize-recover=all -Isrc -MMD -MF "build/$1.d" -o "build/$1" "tests/$1.cpp" || return 1
    perl -e 'alarm 60; $ENV{DYLD_INSERT_LIBRARIES} = $ENV{GUARD} if $ENV{GUARD}; exec @ARGV' "./build/$1"
}
export -f is_current suite
names=$(basename -s .cpp tests/*_test.cpp)
failed=0
uv run --no-project --with pytest pytest -q tests/test_pages.py > build/test_pages.txt 2>&1 & pages=$!
echo "$names" | xargs -P 4 -I{} bash -c 'suite {} > build/{}.txt 2>&1' || failed=1
wait $pages || failed=1
for name in $names; do
    echo "$name: $(tail -1 "build/$name.txt")"
    grep -E '^FAIL|^  tests/|error' "build/$name.txt" || true
done
echo "test_pages: $(tail -1 build/test_pages.txt)"
grep -E "^FAILED|^E " build/test_pages.txt || true
exit $failed
