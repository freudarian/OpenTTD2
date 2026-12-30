#!/bin/bash
# strict.sh [FILE.cpp ...] : reads the files of the game as strictly as we can without Unreal. Without a name: all of them, in about a minute.
# Every class of Unreal is only known after its own header, two kinds of numbers don't go into one FMath::Max, and texts need their star.
# All files must be clean. When something new of Unreal is missing here, add it to strict/engine.py as Epic's documentation gives it.
R=$(cd "$(dirname "$0")/../.." && pwd); G="$R/Game/Source/Riverfold"; OUT=${OUT:-$(mktemp -d)}
python3 -I "$R/Game/Check/strict/engine.py" "$OUT" && python3 -I "$R/Game/Check/strict/uht.py" "$OUT" || exit 1
[ $# = 0 ] && set -- $(cd "$G/Private" && ls Rv*.cpp Riverfold.cpp | grep -v RvPatch.cpp) # RvPatch: see look.sh.
one() {
	log="$OUT/$(basename "$1").log"
	clang++ -std=c++20 -DWITH_OGGVORBIS=1 -fsyntax-only -fms-extensions -ferror-limit=0 -Wno-everything -Wreturn-type -Wunused-variable -Wuninitialized -I"$OUT" -I"$G/Public" -I"$G/Private" \
		-isystem "$R/Sim/include" -isystem "$R/Art/include" -isystem "$R/Ui/include" "$G/Private/$(basename "$1")" 2>&1 | grep -E "error:|warning:" | cut -c1-300 > "$log"
	echo "$(basename "$1"): $(grep -c error: "$log") errors, $(grep -c warning: "$log") warnings"; cat "$log"
}
export -f one; export OUT R G
printf '%s\n' "$@" | xargs -P "$(nproc)" -I{} bash -c 'one {}'
# Each file of the rules, the models and the windows is compiled by exactly one small file of the game or the editor.
cd "$R"
for F in Sim/src/*.cpp Art/src/*.cpp Ui/src/*.cpp; do
	for M in Riverfold RiverfoldEditor; do
		N=$(grep -lE "^#include \"[./]*$F\"" -r Game/Source/$M --include=*.cpp | wc -l)
		[ "$N" -gt 1 ] && echo "$F stands $N times in $M"
		T=$((${T:-0} + N))
	done
	[ "${T:-0}" = 0 ] && echo "$F is in no module"
	T=0
done
