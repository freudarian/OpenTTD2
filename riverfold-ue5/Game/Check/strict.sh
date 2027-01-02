#!/bin/bash
# strict.sh [FILE.cpp ...] : reads the files of the game as strictly as we can without Unreal. Without a name: all of them, in about three minutes.
# Every class of Unreal is only known after its own header, two kinds of numbers don't go into one FMath::Max, and texts need their star.
# All files must be clean. When something new of Unreal is missing here, add it to strict/engine.py as Epic's documentation gives it.
R=$(cd "$(dirname "$0")/../.." && pwd); G="$R/Game/Source/Riverfold"; OUT=${OUT:-$(mktemp -d)}
python3 -I "$R/Game/Check/strict/engine.py" "$OUT" && python3 -I "$R/Game/Check/strict/uht.py" "$OUT" || exit 1
E="$R/Game/Source/RiverfoldEditor"; mkdir -p "$OUT/editor"; python3 -I "$R/Game/Check/strict/uht.py" "$OUT/editor" "$E" "$E" || exit 1
[ -n "$MAC$LINUX" ] && sed -i -E 's/\bwchar_t\b/char16_t/g; s/\bL##/u##/g; s/\bL(["'"'"'])/u\1/g' "$OUT"/*.h "$OUT"/*/*.h && MACS="-DPLATFORM_${MAC:+MAC}${LINUX:+LINUX}=1" # MAC=1 (see mac.sh) or LINUX=1: there letters of Unreal are 16 bits, and those of the system 32.
python3 -I "$R/Game/Check/strict/homes.py" "$OUT" # Is each type of Unreal defined where our stand-in says so?
python3 -I "$R/Game/Check/strict/throws.py" # Without exceptions a throw ends the game.
python3 -I "$R/Game/Check/strict/windows.py" # A name that windows.h has taken stops the build on Windows, as SHORT did.
python3 -I "$R/Game/Check/strict/cooks.py" # What stops the package although the editor builds, as a name in DefaultScalability.ini did in 38.
python3 -I "$R/Game/Check/strict/pairs.py" # A name of [A, B] that the compiler of Microsoft refuses.
[ $# = 0 ] && ALL=1 && set -- $(cd "$G/Private" && ls Rv*.cpp Riverfold.cpp | grep -v RvPatch.cpp) RvMakeAssetsCommandlet.cpp # RvPatch: see look.sh.
[ -f "$G/Private/RvRulesName.gen.h" ] || echo '#define RV_RULES_NAME "check"' > "$OUT/RvRulesName.gen.h" # Riverfold.Build.cs writes it when the game is built.
one() {
	log="$OUT/$(basename "$1").log"; SRC="$G/Private"; MORE="-I$G/Public"
	[ -f "$E/$(basename "$1")" ] && { SRC=$E; MORE="-I$OUT/editor -DRV_EDITOR"; }
	${CXX:-clang++} $MACS -std=c++20 -DWITH_OGGVORBIS=1 -DRV_RELAY=1 -c -O0 -o "$OUT/$(basename "$1" .cpp).o" -fms-extensions -ferror-limit=0 -Wno-everything -Wreturn-type -Wunused-variable -Wuninitialized -Wglobal-constructors -I"$OUT" $MORE -I"$SRC" \
		-isystem "$R/Sim/include" -isystem "$R/Art/include" -isystem "$R/Ui/include" "$SRC/$(basename "$1")" 2>&1 | grep -E "error:|warning:" | cut -c1-300 > "$log"
	grep Wglobal-constructors "$log" > "${log%.log}.early"; sed -i '/Wglobal-constructors/d' "$log"
	echo "$(basename "$1"): $(grep -c error: "$log") errors, $(grep -c warning: "$log") warnings"; cat "$log"
}
export -f one; export OUT R G E MACS
printf '%s\n' "$@" | xargs -P "$(nproc)" -I{} bash -c 'one {}'
python3 -I "$R/Game/Check/strict/early.py" "$OUT"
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
[ -z "$ALL" ] && exit
# The game may call no function of the models that only the editor builds: that stops at linking.
grep -rhoE '^#include "[./]*Art/src/\w+\.cpp' Game/Source/Riverfold | sed 's/.*Art/Art/' | xargs -P "$(nproc)" -I{} sh -c '${CXX:-clang++} -std=c++20 -O0 -c -w -IArt/include -ISim/include {} -o "$OUT/$(basename {} .cpp)_art.o"'
if [ -z "$MAC" ]; then # nm cannot read files for a Mac.
rm -f "$OUT/RvMakeAssetsCommandlet.o"; nm -C --defined-only "$OUT"/*.o | sed -n 's/^\w* [A-Za-z] //p' | sort -u > "$OUT/there"
nm -C -u "$OUT"/*.o | sed -n 's/^ *U \(rv::art::\)/\1/p' | sort -u | comm -23 - "$OUT/there" | sed 's/^/only the editor builds: /'
# What another file calls and no file defines, or only inside a nameless namespace, stops at linking too, as RvPortCrowd did in 49. The patches of land are not built here.
nm -C -u "$OUT"/*.o | sed -nE 's/^ *U ([UAFS]?Rv\w*(::|\().*)/\1/p' | sort -u | comm -23 - "$OUT/there" | grep -vE "^(FRvGpuMesh|FRvTriangles|URvPatchComponent|RvVec3)" | sed 's/^/defined nowhere: /'
fi
# C4800: a number becomes a bool by itself. The small files of the rules and the windows turn it off, the models have to be clean. In a template clang-tidy doesn't see it.
grep -rlE '^#include "[./]*(Sim|Ui)/src/' Game/Source | xargs grep -L "disable:.*4800" | sed 's/$/: has no line "disable: 4800"/'
grep -nE '\bbool \w+ = [^;=<>!?]*[^&][%&] \w+;' Art/src/*.cpp Art/include/rvart/*.h | sed 's/$/   a number becomes a bool: != 0/'
command -v clang-tidy > /dev/null || { echo "no clang-tidy here: apt-get install clang-tidy"; exit; }
ls Art/src/*.cpp | xargs -P "$(nproc)" -I{} clang-tidy --quiet --checks='-*,readability-implicit-bool-conversion' --header-filter='rvart' \
	--config='{CheckOptions: {readability-implicit-bool-conversion.AllowIntegerConditions: true, readability-implicit-bool-conversion.AllowPointerConditions: true}}' {} -- -std=c++20 -IArt/include -ISim/include 2> /dev/null \
	| grep "warning:.*-> 'bool'" | sort -u
