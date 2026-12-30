#!/bin/bash
# Builds and tests the rules, all parts at the same time: sim.sh [PART...]. Needs Visual Studio 2026.
# It ends with 0 when all parts are good, and with 1 when one is not. All tests of the rules, not only these of the land: ctest, see Docs/next-build.md.
cd "$(dirname "$0")/../Sim" || exit 1
CM=$(command -v cmake || ls -d "/c/Program Files/Microsoft Visual Studio/18/"*/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe | head -1)
[ -d build ] || "$CM" -S . -B build > /dev/null || exit 1
"$CM" --build build --config Release > build/log.txt 2>&1 || { grep -E "error" build/log.txt | sort -u | head -20; exit 1; }
grep -E "warning C" build/log.txt | sort -u | head
test=build/Release/rv_test.exe; [ -x "$test" ] || test=build/rv_test
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
parts=(${@:-math region brushes drawing wild1 wild2 wild3 wild4 wild5 short same})
# A part is good only when it says so: an unknown name checks nothing, and a program that ends early says nothing.
for p in "${parts[@]}"; do (timeout 110 "$test" "$p" > "$out/$p" 2>&1 && grep -q "^ok" "$out/$p" && touch "$out/$p.good") & done; wait
bad=0
for p in "${parts[@]}"; do [ -e "$out/$p.good" ] && continue; bad=$((bad + 1)); grep -v "^ok\|^0 failed" "$out/$p"; echo "$p FAILED"; done
[ $bad = 0 ] || { echo "$bad of ${#parts[@]} parts failed"; exit 1; }
echo "All ${#parts[@]} parts are good."
