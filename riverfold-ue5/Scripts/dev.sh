#!/bin/bash
# For development: dev.sh build | assets [-RvArt] | shots NAME [game options] | package Development|Shipping | test NAME [game options] | costs NAME [game options] | cheap NAME [game options] | checks [NAME] [game options] | together [game options] | first [game options] | film NAME
cd "$(dirname "$0")/.."
# The pictures of what a player can choose: the game reads them from its Content folder.
mkdir -p Game/Content/Choices && cp -u Art/pictures/choices/*.png Game/Content/Choices/ 2>/dev/null
UE=${UE:-/f/Engines/Unreal/UE_5.9/Engine}; P="$(cygpath -m "$PWD")/Game/Riverfold.uproject"
# run SECONDS PROGRAM OPTIONS: starts a packaged game, waits, and tells how it ended. Git Bash shows only the lowest byte of the exit code (43 is 777003), so Windows itself is asked for the whole number.
run() {
	local s=$1 e c d="Packaged/Development/Windows/Riverfold/Saved"; e=$(cygpath -wa "$2"); shift 2
	c=$(powershell.exe -NoProfile -Command "\$p = Start-Process -FilePath '$e' -ArgumentList '$*' -PassThru; \$null = \$p.Handle; if (\$p.WaitForExit($s * 1000)) { \$p.ExitCode } else { \$p.Kill(); 'none: stopped after $s seconds' }" | tr -d '\r')
	[ "$c" = 0 ] && return
	echo "It ended with exit code $c. The last part of the end that began: $(tail -n 1 "$d/Tests/end.txt" 2>/dev/null)"
	[ "$c" = 777003 ] && echo "777003: the game broke, and then the crash reporter of the engine broke too (ECrashExitCodes)."
	echo "The end of the log:"; tail -n 15 "$d/Logs/Riverfold.log" 2>/dev/null | cut -c1-240
}
case $1 in
build) "$UE/Build/BatchFiles/Build.bat" RiverfoldEditor Win64 Development -Project="$P" -WaitMutex 2>&1 | grep -E "error|warning C|Result|executor:" ;;
assets) shift; "$UE/Binaries/Win64/UnrealEditor-Cmd.exe" "$P" -run=RvMakeAssets "$@" -unattended -nopause -nosplash 2>&1 | grep -E "SAVE|Error:|Fatal|Assert|Success" | cut -c1-300 ;;
shots) n=$2; shift 2; timeout 400 "$UE/Binaries/Win64/UnrealEditor-Cmd.exe" "$P" -game -RenderOffscreen -ResX=1720 -ResY=720 -ForceRes -unattended -nosplash -nosound -RvShots -RvTest=$n "$@" -stdout 2>&1 | grep -E "error:|Fatal|Assertion|Failed to compile|Ensure" | cut -c1-260 | sort | uniq -c | head -30 ;;
# As shots, but with sound, so softly that nobody hears it. The log tells what plays.
listen) n=$2; shift 2; timeout 400 "$UE/Binaries/Win64/UnrealEditor-Cmd.exe" "$P" -game -RenderOffscreen -ResX=1720 -ResY=720 -ForceRes -unattended -nosplash -RvSoundQuiet -RvSoundLog -RvShots -RvTest=$n "$@" -stdout 2>&1 | grep -E "error:|Fatal|Assertion|Failed to compile|Ensure" | cut -c1-260 | sort | uniq -c | head -30 ;;
# The folder MP3 beside Riverfold.exe holds the player's own songs. It is set aside while the package is made, and put back: no song in it is ever removed or replaced. The same for the folder AddOns.
package) m="Packaged/$2/Windows/MP3"; k="Packaged/MP3-kept-$2"; a="Packaged/$2/Windows/AddOns"; b="Packaged/AddOns-kept-$2"
	if [ -d "$m" ] && [ ! -e "$k" ]; then mv "$m" "$k"; fi
	if [ -d "$a" ] && [ ! -e "$b" ]; then mv "$a" "$b"; fi
	"$UE/Build/BatchFiles/RunUAT.bat" BuildCookRun -project="$P" -platform=Win64 -clientconfig=$2 -build -cook -stage -pak -package -archive -archivedirectory="$(cygpath -m "$PWD")/Packaged/$2" -nop4 -utf8output -unattended -installed -NoCompileUAT -WaitForUATMutex -UbtArgs=-WaitMutex 2>&1 | grep -E "error|Error:|BUILD|AutomationTool exiting|COMMAND time|warning C" | cut -c1-260
	if [ -d "$k" ] && [ ! -e "$m" ] && [ -d "Packaged/$2/Windows" ]; then mv "$k" "$m"; fi
	if [ -d "$b" ] && [ ! -e "$a" ] && [ -d "Packaged/$2/Windows" ]; then mv "$b" "$a"; fi
	if [ -d "Packaged/$2/Windows" ]; then mkdir -p "$a"; for x in alpine-valley toy-box; do [ -e "$a/$x" ] || cp -r "AddOns/$x" "$a/"; done; fi
	if [ -d "Packaged/$2/Windows" ]; then mkdir -p "$m"; [ -e "$m/Read me.txt" ] || cp Scripts/mp3-readme.txt "$m/Read me.txt"; fi ;;
test) n=$2; shift 2; run ${SECONDS_MOST:-240} Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvTest=$n "$@"; cat Packaged/Development/Windows/Riverfold/Saved/Tests/$n.txt ;;
# What each part of the picture costs, in one run of about 11 minutes: Docs/near.md, "What costs what".
costs) n=$2; shift 2; SECONDS_MOST=${SECONDS_MOST:-1200} bash Scripts/dev.sh test "$n" -RvCosts "$@" ;;
# Only what could become cheaper, with a picture of each, all of it twice: about 15 minutes.
cheap) n=$2; shift 2; SECONDS_MOST=${SECONDS_MOST:-1500} bash Scripts/dev.sh test "$n" -RvCosts=cheap "$@" ;;
# What a person would try after a new build, with the real mouse and keys: see RvChecks.cpp. Without a name all of them, and a second start for the changed key.
checks) n=${2:-all}; shift; shift; f=Packaged/Development/Windows/Riverfold/Saved/Tests; w="-windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvKeys -RvMap=5 -RvSize=8 -RvRivals=0 -RvYear=1960"
	one() { rm -f "$f/$1.txt"; run 900 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe $w -RvTest=$1 "${@:2}"; cat "$f/$1.txt"; }
	if [ "$n" = all ]; then one checks -RvChecks "$@"; else one checks -RvChecks=$n "$@"; fi
	case $n in all|keys) one checks-restart -RvChecks=restart "$@";; esac ;;
# Two programs beside each other play together, with the one mouse in turns: the parts host and guest of RvChecks.cpp. Only the host has the add-on Toy box. Don't touch the mouse meanwhile.
together) shift; f=Packaged/Development/Windows/Riverfold/Saved/Tests; mkdir -p "$f"; r=$(cygpath -m "$PWD")
	rm -f "$f"/together-turn-*.txt "$f/togetherhost.txt" "$f/togetherguest.txt"; rm -rf "$f/guest-addons"; mkdir -p "$f/guest-addons"
	w="-windowed -ResX=1720 -ResY=1300 -ForceRes -WinY=40 -nosound -unattended -RvKeys -RvMap=7 -RvSize=5 -RvRivals=0 -RvYear=1960"; e=Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe
	run 1800 $e $w -WinX=0 -RvChecks=host -RvTest=togetherhost -RvFresh -RvUse=toy-box -RvAddOns=$r/AddOns "$@" &
	run 1800 $e $w -WinX=1720 -RvChecks=guest -RvTest=togetherguest -RvAddOns=$r/$f/guest-addons "$@"
	wait; cat "$f/togetherhost.txt" "$f/togetherguest.txt" ;;
# Which materials the graphics card still has to make ready while somebody builds. Never add -clearPSODriverCache: the engine then empties a folder of the graphics driver, which very likely holds the files of all games on this computer. Only DefaultLightFunctionMaterial listed: good. Compare with -RvWarm.
first) f=Packaged/Development/Windows/Riverfold/Saved
	run 900 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvKeys -RvLines -RvTest=lines -RvMap=7 -RvSize=8 -RvRivals=0 -RvYear=1960 -dpcvars=r.PSOPrecache.Validation=2 "${@:2}"
	grep -n -A 8 "PSO PRECACHING MISS" "$f/Logs/Riverfold.log" | grep -E "Material|VertexFactoryType|MeshPassName" | sed 's/^[0-9]*[-:]//; s/^\[[^]]*\]\[[^]]*\]//' | sort | uniq -c | sort -rn | head -40
	grep -n "loading is done\|Waited for PSO\|long frame" "$f/Logs/Riverfold.log" | head -40 ;;
# Films camera flights and zooms and looks for squares that flash. The frames take 4 GB for a moment.
film) n=$2; f=Packaged/Development/Windows/Riverfold/Saved/Film; timeout 400 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=1720 -ResY=720 -ForceRes -nosound -unattended -RvTest=$n -RvFilm -RenderOffscreen > /dev/null 2>&1; python Scripts/flash.py $f $n; rm -f $f/${n}_*.bmp ;;
esac
