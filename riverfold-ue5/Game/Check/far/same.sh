#!/bin/bash
# same.sh OLD.cpp [OUT folder] : compares the ground of the materials now with that of an older RvMakeAssetsCommandlet.cpp, for instance from git show.
set -e
D=$(cd "$(dirname "$0")" && pwd); R=$(cd "$D/../../.." && pwd); O=${2:-/tmp/rv-same}; mkdir -p "$O/old" "$O/new"; X="${CXX:-clang++} -std=c++20 -O2 -march=native"
python3 "$D/shaders.py" "$1" "$O/old/shaders.inc"; python3 "$D/shaders.py" "$R/Game/Source/RiverfoldEditor/RvMakeAssetsCommandlet.cpp" "$O/new/shaders.inc"
N=; for n in WeatherPicture ShaderTime WhichWorld Autumn Bare GrassNow Hashes AllLand PlainStreets Grit Reach PlainMeadows Shade; do N="$N -D$n=Old_$n"; done
$X -I"$O/old" $N -c "$D/shade.cpp" -o "$O/old.o" & $X -I"$O/new" -c "$D/shade.cpp" -o "$O/new.o" & $X -c "$D/same.cpp" -o "$O/same.o" & wait
$X "$O"/{old,new,same}.o -o "$O/same"; "$O/same"
