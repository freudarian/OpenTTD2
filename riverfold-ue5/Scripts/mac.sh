#!/bin/bash
# On a Mac, see Docs/mac.md: mac.sh build | play [game options] | test NAME [game options] | package Development|Shipping | rules
set -e
cd "$(dirname "$0")/.."
UE=${UE:-/Users/Shared/Epic Games/UE_5.9/Engine}; P="$PWD/Game/Riverfold.uproject"
[ "$1" = rules ] || [ -d "$UE" ] || { echo "Unreal Engine is not in $UE. Write UE=\"/its/place/Engine\" in front of this command."; exit 1; }
mkdir -p Game/Content/Choices && cp Art/pictures/choices/*.png Art/logo/riverfold-logo.png Game/Content/Choices/
game() { "$UE/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$P" -game "$@"; }
case $1 in
build) "$UE/Build/BatchFiles/Mac/Build.sh" RiverfoldEditor Mac Development -Project="$P" -WaitMutex ;;
play) shift; game "$@" ;;
test) n=$2; shift 2; game -windowed -ResX=1720 -ResY=720 -ForceRes -nosound -unattended -RvTest="$n" "$@"; cat "Game/Saved/Tests/$n.txt" ;;
package) "$UE/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$P" -platform=Mac -clientconfig="$2" -build -cook -stage -pak -package -archive -archivedirectory="$PWD/Packaged/$2" -nop4 -utf8output -unattended -installed ;;
# The rules without Unreal: does this computer get the same world as the others? Needs cmake.
rules) cmake -S Sim -B build/mac-sim && cmake --build build/mac-sim -j 8 && ctest --test-dir build/mac-sim -j 8 --output-on-failure ;;
*) sed -n 2p "$0" ;;
esac
