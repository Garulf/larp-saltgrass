#!/bin/sh
# Builds and runs every suite in tests/ side by side. None of them needs the game.
set -eu
cd "$(dirname "$0")"
mkdir -p build
python3 tools/make_pages.py build
export TMPDIR="$PWD/build"
# Compiled anew only when a file it is made of has changed. Every suite runs each time.
is_current() {
    [ -x "build/$1" ] && [ -e "build/$1.d" ] || return 1
    for part in $(sed -e 's/^[^:]*://' -e 's/\\$//' "build/$1.d") test.sh; do
        [ -e "$part" ] && [ ! "$part" -nt "build/$1" ] || return 1
    done
}
suite() {
    is_current "$1" || g++ -std=c++20 -O0 -Wall -Wextra -Wconversion -Werror -fsanitize=address,undefined -Isrc -MMD -MF "build/$1.d" -o "build/$1" "tests/$1.cpp" || return 1
    "./build/$1"
}
pids=
for file in tests/*_test.cpp; do
    name=$(basename "$file" .cpp)
    suite "$name" > "build/$name.txt" 2>&1 & pids="$pids $!"
done
uv run --no-project --with pytest pytest -q tests/test_pages.py > build/test_pages.txt 2>&1 & pids="$pids $!"
failed=0
for pid in $pids; do wait "$pid" || failed=1; done
for file in tests/*_test.cpp; do
    name=$(basename "$file" .cpp)
    echo "$name: $(tail -1 "build/$name.txt")"
    grep -E '^FAIL|^  tests/|error' "build/$name.txt" || true
done
echo "test_pages: $(tail -1 build/test_pages.txt)"
grep -E "^FAILED|^E " build/test_pages.txt || true
exit $failed
