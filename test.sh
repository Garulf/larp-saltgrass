#!/bin/sh
# Builds and runs every suite in tests/ side by side. None of them needs the game.
set -eu
cd "$(dirname "$0")"
mkdir -p build
export TMPDIR="$PWD/build"
suite() {
    g++ -std=c++20 -O0 -Wall -Wextra -Wconversion -Werror -fsanitize=address,undefined -Isrc -o "build/$1" "tests/$1.cpp" && "./build/$1"
}
pids=
for file in tests/*_test.cpp; do
    name=$(basename "$file" .cpp)
    suite "$name" > "build/$name.txt" 2>&1 & pids="$pids $!"
done
failed=0
for pid in $pids; do wait "$pid" || failed=1; done
for file in tests/*_test.cpp; do
    name=$(basename "$file" .cpp)
    echo "$name: $(tail -1 "build/$name.txt")"
    grep -E '^FAIL|^  tests/|error' "build/$name.txt" || true
done
exit $failed
