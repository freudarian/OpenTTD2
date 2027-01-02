#!/bin/bash
# build.sh SIM.a ART.a [OUT folder] : makes `far`. See README.md. librvui.a lies beside SIM.a, as the build of Ui puts it.
set -e
D=$(cd "$(dirname "$0")" && pwd); R=$(cd "$D/../../.." && pwd); O=${3:-/tmp/rv-far}; mkdir -p "$O"; X=${CXX:-clang++}
python3 "$D/shaders.py" "$R/Game/Source/RiverfoldEditor/RvMakeAssetsCommandlet.cpp" "$O/shaders.inc"
$X -std=c++20 -O2 -march=native -ffast-math -I"$O" -c "$D/shade.cpp" -o "$O/shade.o" & P=$!
I="-I$R/Game/Check/unreal -I$R/Game/Source/Riverfold/Public -I$R/Sim/include -I$R/Art/include -I$R/Ui/include -I$D"
for f in "$R"/Game/Source/Riverfold/Private/{RvNear,RvHomes,RvLines}.cpp "$D/far.cpp"; do o="$O/$(basename "$f" .cpp).o"; [ "$o" -nt "$f" ] || $X -std=c++20 -O2 $I -c "$f" -o "$o" & P="$P $!"; done
for p in $P; do wait $p; done
$X "$O"/{shade,RvNear,RvHomes,RvLines,far}.o "$(dirname "$1")/librvui.a" "$1" "$2" -lpthread -o "$O/far"; echo "$O/far"
