#!/bin/bash
# On a Mac, see Docs/mac.md: mac.sh check | rules [all] | build | play [game options] | send | test NAME [game options] | package Development|Shipping
set -e -o pipefail
cd "$(dirname "$0")/.."
P="$PWD/Game/Riverfold.uproject"
# Unreal is where Epic's launcher put it. The new launcher writes that in installations.jsonl, the old one in LauncherInstalled.dat.
if [ -z "$UE" ]; then
	A="$HOME/Library/Application Support"
	while IFS= read -r x; do [ -d "$x/Engine/Build" ] && UE="$x/Engine" && break; done < <(printf '%s\n' "/Users/Shared/Epic Games/UE_5.9" "/Applications/Epic Games/UE_5.9" "$HOME/Epic Games/UE_5.9"
		grep -hoE '"/[^"]*UE_5\.9"' "$A/com.epicgames.eglv2/installations.jsonl" "$A/Epic/UnrealEngineLauncher/LauncherInstalled.dat" 2> /dev/null | tr -d '"'; ls -d /Volumes/*/UE_5.9 /Volumes/*/*/UE_5.9 2> /dev/null) || true
fi
EDITOR="$UE/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
engine() { [ -n "$UE" ] && [ -d "$UE" ] || { echo "Unreal Engine 5.9 was not found. Is it installed with the Epic Games Launcher? When it is in another place: UE=\"/its/place/UE_5.9/Engine\" bash Scripts/mac.sh ..."; exit 1; }; }
game() { mkdir -p Game/Content/Choices && cp Art/pictures/choices/*.png Art/pictures/opening/*.png Art/logo/riverfold-logo.png Game/Content/Choices/; "$EDITOR" "$P" -game "$@"; }
# What is missing, in plain words. Nothing is installed or changed.
check() {
	local bad=0 os xc chip mem free; yes() { echo "  ok    $1"; }; no() { echo "  TO DO $1"; bad=1; }
	os=$(sw_vers -productVersion); chip=$(sysctl -n machdep.cpu.brand_string); mem=$(($(sysctl -n hw.memsize) / 1073741824)); free=$(df -g . | awk 'NR == 2 { print $4 }')
	echo "This Mac: $chip, $mem GB of memory, macOS $os, $free GB free on this disk."
	case $chip in *Intel*) no "This Mac has no Apple chip: the game can't be tried here.";; "Apple M1"*) yes "An M1: the picture will be simpler.";; *) yes "The chip can show the whole picture.";; esac
	[ "$mem" -ge 16 ] && yes "Enough memory." || no "16 GB of memory are needed."
	[ "${os%%.*}" -ge 15 ] && yes "macOS is new enough." || no "Update macOS: System Settings, General, Software Update."
	if [ -n "$UE" ]; then [ "$free" -ge 30 ] && yes "Enough room for the game." || no "Make 30 GB free for what Unreal builds."; else [ "$free" -ge 120 ] && yes "Enough room for Unreal and the game." || no "Make 120 GB free before you install Unreal."; fi
	if xc=$(xcodebuild -version 2> /dev/null); then
		xc=$(echo "$xc" | awk 'NR == 1 { print $2 }')
		# The engine itself takes 15.2 to 27.9 (Engine/Config/Apple/Apple_SDK.json). Epic's page names 26.4 as one that does not work.
		case $xc in 26.4*) no "Xcode $xc doesn't work with Unreal. Update it in the App Store.";; 15.[01]*|[1-9].*|1[0-4].*) no "Xcode $xc is too old. Update it in the App Store.";; 2[0-7].*|15.*|16.*) yes "Xcode $xc.";; *) no "Xcode $xc is newer than Unreal 5.9 knows. Tell us before you go on.";; esac
		xcrun metal --version > /dev/null 2>&1 && yes "The Metal part of Xcode is there." || no "Type: xcodebuild -downloadComponent MetalToolchain"
	elif [ -d /Applications/Xcode.app ]; then no "Xcode is there but not ready. Type: sudo xcode-select -s /Applications/Xcode.app && sudo xcodebuild -license accept && xcodebuild -runFirstLaunch"
	else no "Install Xcode from the App Store."; fi
	if [ -n "$UE" ]; then yes "Unreal Engine: $UE"; [ -d "$UE/Source/Runtime/Core/Public" ] && yes "Its source is there." || no "In the Epic Games Launcher, at Unreal Engine 5.9: three dots, \"Manage modules and plugins\", turn on \"Engine Source\"."; else no "Install Unreal Engine 5.9 with the Epic Games Launcher."; fi
	[ $bad = 0 ] && echo "Everything is there." || { echo "Do the first line with TO DO, then run this again."; return 1; }
}
case $1 in
check) check ;;
build) engine; mkdir -p build; "$UE/Build/BatchFiles/Mac/Build.sh" RiverfoldEditor Mac Development -Project="$P" -WaitMutex 2>&1 | tee build/mac-build.txt
	# The sounds and songs are made once: git has only the recordings. A newer version may bring new ones: then remove that folder first.
	[ -d Game/Content/Generated/Sound ] || "$EDITOR" "$P" -run=RvMakeAssets -RvSounds -unattended -nopause 2>&1 | tee build/mac-sounds.txt | grep -E "SAVED|COULD NOT|Error:" ;;
play) engine; shift; game "$@" ;;
test) engine; n=$2; shift 2; game -windowed -ResX=1720 -ResY=720 -ForceRes -nosound -unattended -RvTest="$n" "$@"; cat "Game/Saved/Tests/$n.txt" ;;
package) engine; "$UE/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$P" -platform=Mac -clientconfig="$2" -build -cook -stage -pak -package -archive -archivedirectory="$PWD/Packaged/$2" -nop4 -utf8output -unattended -installed ;;
# The rules without Unreal: does this computer get the same world as the others? Only Xcode is needed: CMake comes by itself, into the folder build.
rules) command -v cmake > /dev/null || { [ -x build/tools/bin/cmake ] || { python3 -m venv build/tools && build/tools/bin/pip -q install cmake; }; PATH="$PWD/build/tools/bin:$PATH"; }
	only=(-R '_same$'); [ "$2" = all ] && only=() # Those compare a world with the numbers of Windows and Linux. "rules all": every test.
	mkdir -p build; { cmake -S Sim -B build/mac-sim && cmake --build build/mac-sim -j "$(sysctl -n hw.ncpu)" && ctest --test-dir build/mac-sim -j 4 --output-on-failure ${only[@]+"${only[@]}"}; } 2>&1 | tee build/mac-rules.txt && echo "GOOD: this Mac makes the same worlds as the PC." || { echo "NOT GOOD: don't play together yet. bash Scripts/mac.sh send"; exit 1; } ;;
# What we need when something goes wrong: one file on the desktop. Folders of this Mac can stand in it.
send) out="$HOME/Desktop/riverfold-mac.zip"; rm -f "$out"; mkdir -p build; check > build/mac-check.txt 2>&1 || true; cp "$HOME/Library/Logs/DiagnosticReports"/*UnrealEditor*.ips "$HOME/Library/Logs/DiagnosticReports"/*Riverfold*.ips build/ 2> /dev/null || true
	zip -q "$out" build/mac-*.txt build/*.ips Game/Saved/Logs/*.log Game/Saved/Reports/* Game/Saved/Tests/*.txt Game/Saved/slow.txt 2> /dev/null || true; ls -lh "$out"; echo "Send us this file: riverfold-mac.zip, on your desktop." ;;
*) sed -n 2p "$0" ;;
esac
