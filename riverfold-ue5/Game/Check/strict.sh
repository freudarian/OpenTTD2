#!/bin/bash
# strict.sh [FILE.cpp ...] : reads the files of the game as strictly as we can without Unreal. Without a name: all of them, in about a minute.
# Every class of Unreal is only known after its own header, two kinds of numbers don't go into one FMath::Max, and texts need their star.
# All files must be clean. When something new of Unreal is missing here, add it to strict/engine.py as Epic's documentation gives it.
R=$(cd "$(dirname "$0")/../.." && pwd); G="$R/Game/Source/Riverfold"; OUT=${OUT:-$(mktemp -d)}
python3 -I "$R/Game/Check/strict/engine.py" "$OUT" && python3 -I "$R/Game/Check/strict/uht.py" "$OUT" || exit 1
E="$R/Game/Source/RiverfoldEditor"; mkdir -p "$OUT/editor"; python3 -I "$R/Game/Check/strict/uht.py" "$OUT/editor" "$E" "$E" || exit 1
[ -n "$MAC" ] && sed -i -E 's/\bwchar_t\b/char16_t/g; s/\bL##/u##/g; s/\bL(["'"'"'])/u\1/g' "$OUT"/*.h "$OUT"/*/*.h && MACS="-DPLATFORM_MAC=1" # See mac.sh: there letters of Unreal are 16 bits, and those of the system 32.
python3 -I "$R/Game/Check/strict/homes.py" "$OUT" # Is each type of Unreal defined where our stand-in says so?
python3 -I "$R/Game/Check/strict/throws.py" # Without exceptions a throw ends the game.
python3 -I "$R/Game/Check/strict/windows.py" # A name that windows.h has taken stops the build on Windows, as SHORT did.
[ $# = 0 ] && set -- $(cd "$G/Private" && ls Rv*.cpp Riverfold.cpp | grep -v RvPatch.cpp) RvMakeAssetsCommandlet.cpp # RvPatch: see look.sh.
[ -f "$G/Private/RvRulesName.gen.h" ] || echo '#define RV_RULES_NAME "check"' > "$OUT/RvRulesName.gen.h" # Riverfold.Build.cs writes it when the game is built.
one() {
	log="$OUT/$(basename "$1").log"; SRC="$G/Private"; MORE="-I$G/Public"
	[ -f "$E/$(basename "$1")" ] && { SRC=$E; MORE="-I$OUT/editor -DRV_EDITOR"; }
	${CXX:-clang++} $MACS -std=c++20 -DWITH_OGGVORBIS=1 -fsyntax-only -fms-extensions -ferror-limit=0 -Wno-everything -Wreturn-type -Wunused-variable -Wuninitialized -I"$OUT" $MORE -I"$SRC" \
		-isystem "$R/Sim/include" -isystem "$R/Art/include" -isystem "$R/Ui/include" "$SRC/$(basename "$1")" 2>&1 | grep -E "error:|warning:" | cut -c1-300 > "$log"
	echo "$(basename "$1"): $(grep -c error: "$log") errors, $(grep -c warning: "$log") warnings"; cat "$log"
}
export -f one; export OUT R G E MACS
printf '%s\n' "$@" | xargs -P "$(nproc)" -I{} bash -c 'one {}'
case " $* " in *RvMakeAssetsCommandlet.cpp*) python3 -I "$R/Game/Check/strict/shaders.py";; esac # The texts of the materials.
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
