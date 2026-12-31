#!/bin/bash
# build.sh SIM.a ART.a UI.a [OUT folder] : makes `scene`, which runs RvNear, RvHomes and RvLines in a saved game. The libraries come from the usual builds of Sim, Art and Ui (librvui.a).
set -e
R=$(cd "$(dirname "$0")/../.." && pwd); O=${4:-/tmp/rv-scene}; mkdir -p "$O"
for f in "$R"/Game/Source/Riverfold/Private/{RvNear,RvHomes,RvLines}.cpp "$R"/Game/Check/{scene,cases,count}.cpp; do ${CXX:-g++} -std=c++20 -O1 -g $FLAGS -I"$R/Game/Check/unreal" -I"$R/Game/Source/Riverfold/Public" -I"$R/Sim/include" -I"$R/Art/include" -I"$R/Ui/include" -c "$f" -o "$O/$(basename "$f" .cpp).o"; done
${CXX:-g++} $FLAGS "$O"/*.o "$3" "$1" "$2" -lpthread -o "$O/scene"; echo "$O/scene"
