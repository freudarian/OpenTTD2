#!/bin/sh
# Players with programs from different compilers must get exactly the same world.
# Builds the rules with GCC and with Clang, plays the same games with both, and compares. Needs Linux.
set -e
source="$(cd "$(dirname "$0")/.." && pwd)"
build="${1:-/tmp/riverfold-compilers}"
for compiler in g++ clang++; do
	cmake -S "$source" -B "$build/$compiler" -DRIVERFOLD_APP=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER="$compiler" > /dev/null
	cmake --build "$build/$compiler" --target riverfold_fingerprints -j "$(nproc)" > /dev/null 2>&1
	"$build/$compiler/bin/riverfold_fingerprints" > "$build/$compiler.txt" &
done
wait
cat "$build/g++.txt"
diff "$build/g++.txt" "$build/clang++.txt" && echo "Both compilers make the same worlds."
