#!/bin/bash
# Builds and tests the rules, all parts at the same time: sim.sh [PART...]. Needs Visual Studio 2026.
cd "$(dirname "$0")/../Sim"
CM=$(command -v cmake || ls -d "/c/Program Files/Microsoft Visual Studio/18/"*/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe | head -1)
[ -d build ] || "$CM" -S . -B build > /dev/null
"$CM" --build build --config Release > build/log.txt 2>&1 || { grep -E "error" build/log.txt | sort -u | head -20; exit 1; }
grep -E "warning C" build/log.txt | sort -u | head
out=$(mktemp -d)
for p in ${@:-math region brushes drawing wild1 wild2 wild3 wild4 wild5 short same}; do (timeout 110 build/Release/rv_test.exe $p > $out/$p 2>&1 || echo "$p FAILED" >> $out/$p) & done; wait
grep -hv "^ok\|^0 failed" $out/*
