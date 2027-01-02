#!/bin/bash
# For development: dev.sh build | animals [FOLDER] | assets [-RvArt] | shots NAME [game options] | package Development|Shipping | linux [check|Development|Shipping] | test NAME [game options] | costs NAME [game options] | cheap NAME [game options] | levels [game options] | draws [game options] | checks [NAME] [game options] | look [WORDS] [game options] | together [game options] | server [game options] | newcomer [game options] | public [game options] | first [game options] | firststart [Development|Shipping] [game options] | programs | film NAME | version [build] [long]
cd "$(dirname "$0")/.."
# The pictures of what a player can choose, and the logo: the game reads them from its Content folder.
mkdir -p Game/Content/Choices && cp -u Art/pictures/choices/*.png Art/pictures/opening/*.png Art/logo/riverfold-logo.png Game/Content/Choices/ 2>/dev/null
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
# Where the pictures are made: in the package, or in the editor when there is no package of the code that dev.sh build made last. Gives $d, $e and $p: the folder, the program and its first options.
Game() {
	d=Packaged/Development/Windows/Riverfold; e=$d/Binaries/Win64/Riverfold.exe; p=
	[ "$e" -nt Game/Binaries/Win64/built.txt ] || { d=Game; e="$UE/Binaries/Win64/UnrealEditor-Cmd.exe"; p="$P -game"; echo "In the editor: the package is older than the last build."; }
}
# Whether dev.sh build has made our editor from the code as it is now. The build itself writes *.gen.h.
Built() { local b=Game/Binaries/Win64; [ -f "$b/UnrealEditor-Riverfold.dll" ] && [ -f "$b/UnrealEditor-RiverfoldEditor.dll" ] && [ -f "$b/built.txt" ] && [ -z "$(find Game/Source Game/Riverfold.uproject {Sim,Art,Ui}/{include,src} -newer "$b/built.txt" ! -name "*.gen.h" -print -quit)" ]; }
case $1 in
build) s=Game/Binaries/Win64/built.txt; mkdir -p Game/Binaries/Win64; rm -f "$s"; date > "$s.new" # Its time is that of the start: what changes meanwhile counts as not built.
	"$UE/Build/BatchFiles/Build.bat" RiverfoldEditor Win64 Development -Project="$P" -WaitMutex 2>&1 | grep --line-buffered -E "error|warning C|Result|executor:|Live Coding" | tee "$s.log"
	if grep -q "Result: Succeeded" "$s.log"; then mv "$s.new" "$s"; fi ;;
# All assets: the old ones go first, or models that nothing makes any more stay in the package. Never the folder Sound: only -RvSounds makes that, and git does not have it.
assets) shift; g=Game/Content/Generated; e="$UE/Binaries/Win64/UnrealEditor-Cmd.exe"
	case " $* " in *RvArt*|*RvOnly*|*RvFrom*|*RvThin*|*RvSounds*) ;; *) if [ -x "$e" ] && [ -d "$g" ]; then
		find "$g" -mindepth 1 -maxdepth 1 ! -name Sound -exec rm -rf {} + || { echo "error: $g could not be emptied. Is the editor open? Nothing was made. git checkout -- $g brings the old ones back."; exit 1; }
		echo "$g was emptied, except its sounds. If this fails, git checkout -- $g brings the old ones back."; fi ;; esac
	"$e" "$P" -run=RvMakeAssets "$@" -unattended -nopause -nosplash 2>&1 | grep -E "SAVE|Error:|Fatal|Assert|Success" | cut -c1-300 ;;
# The deer, horses, donkeys, oxen and farm animals of the pack from Fab: only the files that the game asks for, from the folder of an Unreal project that has the whole pack. git must never have them. Docs/near.md, "Deer from a pack".
animals) o="${2:-/f/Epic Games/animal temo/MyProject}/Content/Animals"; t=Game/Content/Animals; k=Forest_Animals; h=Domestic_Animals; b=Savanna_Animals
	git check-ignore -q "$t/x.uasset" || { echo "error: git does not ignore $t. Nothing was copied."; exit 1; }
	for x in Materials/M_Color Textures/T_ColorPalette_1 {Skeletal_Meshes/$k/SKM_,Skeletons/$k/SKEL_,Physics_Assets/$k/PHYS_}{Deer_01,Deer_Female_01,Deer_Cub_01} Animations/$k/ANIM_{Deer_01_Anim_Deer,Deer_Cub_01_Anim_Deer_Cub}_{Idle,Gesture,Walk,Run} \
		{Skeletal_Meshes/$h/SKM_,Physics_Assets/$h/PHYS_}{Horse_01,Horse_02,Horse_03,Horse_04,Horse_05,Donkey_01,Donkey_02} Skeletons/$h/SKEL_{Horse,Donkey}_01 Animations/$h/ANIM_{Horse_01_Anim_Horse,Donkey_01_Anim_Donkey}_{Idle,Walk,Run} \
		{Skeletal_Meshes/$b/SKM_,Skeletons/$b/SKEL_,Physics_Assets/$b/PHYS_}Bull_01 Animations/$b/ANIM_Bull_01_Anim_Bull_{Idle,Walk,Run} \
		{Skeletal_Meshes/$h/SKM_,Physics_Assets/$h/PHYS_}{Cow_01,Cow_02,Pig_01,Pig_02,Pig_03,Sheep_01,Sheep_02,Sheep_03,Goat_01,Goat_02,Chicken_01,Chicken_02,Chicken_03} Skeletons/$h/SKEL_{Cow,Pig,Sheep,Goat,Chicken}_01 \
		Animations/$h/ANIM_{Cow_01_Anim_Cow,Pig_01_Anim_Pig}_{Idle,Eat,Lying} Animations/$h/ANIM_{Sheep_01_Anim_Sheep,Chicken_01_Anim_Chicken}_{Idle,Eat} Animations/$h/ANIM_Goat_01_Anim_Goat_{Idle,Gesture}; do
		case $x in Skeletons*) x=${x}_Skeleton ;; Physics*) x=${x}_PhysicsAsset ;; esac
		mkdir -p "$t/$(dirname "$x")"; cp "$o/$x.uasset" "$t/$x.uasset" || { echo "error: $x is missing, so the game will show its own animals."; exit 1; }
	done; echo "$(find "$t" -name "*.uasset" | wc -l) of 90 files are in $t, and git sees $(git status --porcelain "$t" | wc -l) of them (it must be 0)" ;;
shots) n=$2; shift 2; timeout 400 "$UE/Binaries/Win64/UnrealEditor-Cmd.exe" "$P" -game -RenderOffscreen -ResX=1720 -ResY=720 -ForceRes -unattended -nosplash -nosound -RvShots -RvTest=$n "$@" -stdout 2>&1 | grep -E "error:|Fatal|Assertion|Failed to compile|Ensure" | cut -c1-260 | sort | uniq -c | head -30 ;;
# As shots, but with sound, so softly that nobody hears it. The log tells what plays.
listen) n=$2; shift 2; timeout 400 "$UE/Binaries/Win64/UnrealEditor-Cmd.exe" "$P" -game -RenderOffscreen -ResX=1720 -ResY=720 -ForceRes -unattended -nosplash -RvSoundQuiet -RvSoundLog -RvShots -RvTest=$n "$@" -stdout 2>&1 | grep -E "error:|Fatal|Assertion|Failed to compile|Ensure" | cut -c1-260 | sort | uniq -c | head -30 ;;
# The folder MP3 beside Riverfold.exe holds the player's own songs. It is set aside while the package is made, and put back: no song in it is ever removed or replaced. The same for the folder AddOns.
package) m="Packaged/$2/Windows/MP3"; k="Packaged/MP3-kept-$2"; a="Packaged/$2/Windows/AddOns"; b="Packaged/AddOns-kept-$2"
	# Never while that game runs: its files would go away under it.
	if powershell.exe -NoProfile -Command "(Get-Process Riverfold* -ErrorAction SilentlyContinue).Path" | tr '\\' / | grep -qiF "/Packaged/$2/"; then echo "error: the game in Packaged/$2 is running. Close it first: nothing was packaged."; exit 1; fi
	# In a second, what else stops the cook after many minutes. Names for quality levels are compared with Epic's own.
	y="$UE/Binaries/ThirdParty/Python3/Win64/python.exe"; [ -x "$y" ] || y=python3; y=$("$y" -I Game/Check/strict/cooks.py "$UE" 2>&1 | tr -d '\r'); echo "$y"
	if echo "$y" | grep -q "what stops a package: [1-9]" && [ "$COOKS" != no ]; then echo "error: nothing was packaged. With COOKS=no before the command it packages all the same."; exit 1; fi
	for x in MP3 AddOns; do [ -e "Packaged/$2/Windows/$x" ] && [ -e "Packaged/$x-kept-$2" ] && { echo "error: Packaged/$x-kept-$2 is still there from an earlier time. Put what is in it back into Packaged/$2/Windows/$x first: nothing was packaged."; exit 1; }; done
	# The package builds our editor too, and that stops while any Unreal editor is open, also one of another project. An editor from exactly this code needs no second build.
	e=; if Built; then e=-nocompileeditor; echo "The editor is built from this code already: only the game is built."; fi
	if [ -d "$m" ] && [ ! -e "$k" ]; then mv "$m" "$k"; fi
	if [ -d "$a" ] && [ ! -e "$b" ]; then mv "$a" "$b"; fi
	"$UE/Build/BatchFiles/RunUAT.bat" BuildCookRun -project="$P" -platform=Win64 -clientconfig=$2 -build -cook -stage -pak -package -archive -archivedirectory="$(cygpath -m "$PWD")/Packaged/$2" -nop4 -utf8output -unattended -installed -NoCompileUAT $e -WaitForUATMutex -UbtArgs=-WaitMutex 2>&1 | grep -E "error|Error:|BUILD|AutomationTool exiting|COMMAND time|warning C|Live Coding" | cut -c1-260 |
		awk '{ print } /Live Coding is active/ { l = 1 } END { if (l) print "error: an Unreal editor is open, perhaps of another project, so nothing could be built. Close it and package again. Or run dev.sh build once while none is open: after that a package needs no closed editor, until the code changes." }'
	if [ -d "$k" ] && [ -d "Packaged/$2/Windows" ]; then mkdir -p "$m"; mv -n "$k"/* "$m"/; rmdir "$k" 2>/dev/null || echo "Some files stay in $k: put them into $m by hand."; fi
	if [ -d "$b" ] && [ -d "Packaged/$2/Windows" ]; then mkdir -p "$a"; mv -n "$b"/* "$a"/; rmdir "$b" 2>/dev/null || echo "Some files stay in $b: put them into $a by hand."; fi
	if [ -d "Packaged/$2/Windows" ]; then mkdir -p "$a"; for x in alpine-valley toy-box; do rm -rf "$a/$x"; cp -r "AddOns/$x" "$a/"; done; fi # The two examples are ours and always those of this version; all other add-ons stay.
	if [ -d "Packaged/$2/Windows" ]; then mkdir -p "$m"; [ -e "$m/Read me.txt" ] || cp Scripts/mp3-readme.txt "$m/Read me.txt"; fi ;;
# The game for Linux, made on Windows: Docs/linux.md says what has to be installed for it. One file comes out, because a zip made on Windows forgets which files are programs.
linux) c=${2:-Shipping}; t=v26_clang-20.1.8-rockylinux8; l=$(cygpath -u "${LINUX_MULTIARCH_ROOT:-C:/UnrealToolchains/$t}"); n=
	[ -d "$l/x86_64-unknown-linux-gnu" ] || { echo "TO DO: the compiler for Linux, $t. It is not in $l"; n=1; }
	case $l in *"$t"*) ;; *) echo "TO DO: Unreal 5.9 takes only $t, and this is $l"; n=1;; esac
	[ -d "$UE/Binaries/Linux" ] || { echo "TO DO: in the Epic launcher, Unreal 5.9, Options: tick Linux. There is no $UE/Binaries/Linux"; n=1; }
	[ "$(df -Pk . | awk 'END { print int($4 / 1048576) }')" -ge 30 ] || { echo "TO DO: 30 GB free on this disk: $(df -Ph . | awk 'END { print $4 }') now"; n=1; }
	[ -n "$n" ] && exit 1; [ "$c" = check ] && { echo "All is there for Linux."; exit; }
	export LINUX_MULTIARCH_ROOT; LINUX_MULTIARCH_ROOT=$(cygpath -w "$l"); e=; Built && e=-nocompileeditor
	"$UE/Build/BatchFiles/RunUAT.bat" BuildCookRun -project="$P" -platform=Linux -clientconfig=$c -build -cook -stage -pak -package -archive -archivedirectory="$(cygpath -m "$PWD")/Packaged/Linux-$c" -nop4 -utf8output -unattended -installed -NoCompileUAT $e -WaitForUATMutex -UbtArgs=-WaitMutex 2>&1 | grep -E "error|Error:|BUILD|AutomationTool exiting|COMMAND time|warning:" | cut -c1-260
	d=Packaged/Linux-$c/Linux; [ -f "$d/Riverfold.sh" ] || { echo "error: nothing was packaged for Linux."; exit 1; }
	mkdir -p "$d/AddOns" "$d/MP3"; cp -r AddOns/alpine-valley AddOns/toy-box "$d/AddOns/"; cp Scripts/mp3-readme.txt "$d/MP3/Read me.txt"
	tar --mode=a+rx -czf "Packaged/riverfold-linux-$c.tar.gz" -C "Packaged/Linux-$c" --transform 's,^Linux,Riverfold,' Linux && ls -lh "Packaged/riverfold-linux-$c.tar.gz" ;;
test) n=$2; shift 2; run ${SECONDS_MOST:-240} Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvTest=$n "$@"; cat Packaged/Development/Windows/Riverfold/Saved/Tests/$n.txt ;;
# What each part of the picture costs, in one run of about 11 minutes: Docs/near.md, "What costs what".
costs) n=$2; shift 2; SECONDS_MOST=${SECONDS_MOST:-2400} bash Scripts/dev.sh test "$n" -RvCosts "$@" ;;
# Only what could become cheaper, with a picture of each, all of it twice: about half an hour. With -RvOnly=soft+fine only these words, one minute for each.
cheap) n=$2; shift 2; SECONDS_MOST=${SECONDS_MOST:-3600} bash Scripts/dev.sh test "$n" -RvCosts=cheap "$@" ;;
# What each quality of the picture gives, on a wide and on an ordinary screen, with pictures and the memory of the graphics card, and last what the game chooses by itself: Docs/quality.md. No mouse. About 25 minutes (a guess). LEVELS="0 3" SIZES=1920x1080 does only those.
levels) shift; d=Packaged/Development/Windows/Riverfold; e=$d/Binaries/Win64/Riverfold.exe; f=$d/Saved/Tests
	one() { local n=$1 x=$2 g p; shift 2; g="$f/$n-card.txt"; mkdir -p "$f"; rm -f "$f/$n.txt" "$g"
		nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits -l 2 > "$g" 2> /dev/null & p=$!
		run 300 $e -windowed -ResX=${x%x*} -ResY=${x#*x} -ForceRes -nosound -unattended -RvTest=$n "$@"
		kill $p 2> /dev/null; wait $p 2> /dev/null
		echo "== $n"; [ -e "$f/$n.txt" ] || { echo "FAILED $n: the test did not come to its end"; return; }
		grep -E "^(test|part|all|street level|low flight) " "$f/$n.txt"; sort -n "$g" | awk 'NR == 1 { a = $1 } { b = $1 } END { if (NR) print "memory of the card: " b " MB, of which " a " MB before or beside the game" }'; }
	# CARD="free 5000": only the flights, as if the card had so many MB for the game. The rest of it is filled by -RvFillCard.
	if [ -n "$CARD" ]; then for x in ${SIZES:-1920x1080}; do for q in ${LEVELS:-0 1 2 3}; do for c in $CARD; do
		sleep 5; n=0; [ $c = free ] || n=$(nvidia-smi --query-gpu=memory.total,memory.used --format=csv,noheader,nounits | tr -d '\r' | awk -F, -v c=$c 'NR == 1 { n = $1 - $2 - c; print (n > 0 ? int(n) : 0) }')
		echo "card $c: $n MB filled"; one card$c-level$q-${x%x*} $x -RvQuality=$q -RvFillCard=$n "$@"; done; done; done; exit; fi
	for x in ${SIZES:-3440x1440 1920x1080}; do for q in ${LEVELS:-0 1 2 3}; do one level$q-${x%x*} $x -RvQuality=$q "$@"; done; done
	for q in ${LEVELS:-0 1 2 3}; do run 400 $e -RenderOffscreen -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvShots -RvTest=level$q- -RvQuality=$q "$@"; done; echo "Pictures: $(ls $d/Saved/Shots/level* 2> /dev/null | wc -l) in $d/Saved/Shots"
	one level-chosen 3440x1440 -RvChoose "$@"; grep -o "Riverfold quality: .*" $d/Saved/Logs/Riverfold.log ;;
# What a person would try after a new build, with the real mouse and keys: see RvChecks.cpp. Without a name all of them, and a second start for the changed key.
checks) n=${2:-all}; shift; shift; f=Packaged/Development/Windows/Riverfold/Saved/Tests; w="-windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvKeys -RvMap=5 -RvSize=8 -RvRivals=0 -RvYear=1960"
	[ "$n" = tunnel ] && w="${w/-RvMap=5/-RvMap=7} -RvRelief=2" # A land where a town soon digs one.
	one() { rm -f "$f/$1.txt"; run 1500 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe $w -RvTest=$1 "${@:2}"; cat "$f/$1.txt"; }
	if [ "$n" = scenes ]; then
		rm -f "$f"/SaveGames/scene*; mkdir -p "$f/SaveGames"
		cmake -S Sim -B Sim/build > /dev/null && cmake --build Sim/build --config Release --parallel --target rv_scenes 2>&1 | grep -E "error|FAILED"
		s=$(ls Sim/build/Release/rv_scenes.exe Sim/build/rv_scenes.exe Sim/build/rv_scenes 2>/dev/null | head -n 1); [ -n "$s" ] && "$s" "$f/SaveGames" | grep "FAIL" && echo "FAILED scenes: not all of them could be made"
		one scenes -RvChecks=scenes "$@"; exit
	fi
	if [ "$n" = all ]; then one checks -RvChecks "$@"; else one checks -RvChecks=$n "$@"; fi
	case $n in all|keys) one checks-restart -RvChecks=restart "$@";; esac
	[ "$n" = all ] && { bash Scripts/dev.sh checks tunnel "$@"; bash Scripts/dev.sh checks scenes "$@"; } ;;
# Pictures of all that is new, without the mouse and without a window on the screen: rv_looks builds the situations (Ui/tools/looks.cpp), the game places the camera, draws or opens a window. In Packaged/Look, with list.txt: what each should show. "look 39" makes only those with 39 in the name; also a part of a name, as "look edge". With -RvHold=20 each scene then stands for 20 seconds while the world goes on, and the report says how fast that was: look 42-offices -RvHold=20 -ResX=3440 -ResY=1440. With -RvHoldMoves as well the mouse goes round in it, not the real one.
look) n=$2; shift; shift; Game; f=$d/Saved/Tests; o=Packaged/Look
	rm -f "$f"/SaveGames/look-*.riverfold "$f"/SaveGames/scenes.txt "$f"/SaveGames/list.txt "$f"/look-*.png "$f/look.txt" "$o"/look-*.png "$o/list.txt"; mkdir -p "$f/SaveGames" "$o"
	cmake -S Ui -B Ui/build > /dev/null && cmake --build Ui/build --config Release --parallel --target rv_looks 2>&1 | grep -E "error|FAILED"
	s=$(ls Ui/build/Release/rv_looks.exe Ui/build/rv_looks.exe Ui/build/rv_looks 2>/dev/null | head -n 1); [ -n "$s" ] || { echo "FAILED look: rv_looks was not built"; exit 1; }
	"$s" "$f/SaveGames" $n | grep FAIL && echo "FAILED look: not every situation could be made"
	[ -s "$f/SaveGames/list.txt" ] || { echo "FAILED look: no picture has $n in its name"; exit 1; }
	run 3000 "$e" $p "$@" -RenderOffscreen -ResX=1920 -ResY=1080 -ForceRes -nosound -unattended -RvKeys -RvOnlyBars -RvChecks=scenes -RvTest=look # Without the old tools, which only tests still have. What was asked for comes first, because the first of two sizes counts.
	cat "$f/look.txt"; cp "$f"/look-*.png "$o/" 2>/dev/null
	# What did not come stands in the list, so that nobody judges an empty picture.
	while IFS= read -r l; do x=${l%%:*}; w=$(sed -n "s/^FAILED scenes: $x: //p" "$f/look.txt" 2>/dev/null | paste -sd ';'); [ -e "$o/look-$x.png" ] || w="there is no picture"
		echo "look-$x:${w:+ DO NOT JUDGE THIS ONE, failed: $w. It should show:}${l#*:}"; done < "$f/SaveGames/list.txt" | tr -d '\r' > "$o/list.txt"
	grep "DO NOT JUDGE" "$o/list.txt" | cut -c1-200; echo "Pictures: $(ls "$o"/look-*.png 2>/dev/null | wc -l) of $(wc -l < "$o/list.txt") in $o, and $(grep -c "DO NOT JUDGE" "$o/list.txt") failed" ;;
# What a player sees before the game, in English and Dutch: the loading picture, the main menu and its windows, then Continue into a saved game with the longest frame, the first lesson, and the achievements and the history book of an old company. No mouse. NAME is a saved game of the test folder, such as full-2020. With -RvSlow after NAME it also tells what the long frames after Continue were waiting for.
screens) n=${2:-full-2020}; shift; shift 2>/dev/null; Game; f=$d/Saved/Tests; o=Packaged/Look
	[ -f "$f/SaveGames/$n.riverfold" ] || { echo "FAILED screens: there is no $f/SaveGames/$n.riverfold"; exit 1; }
	# The game for the history book and the achievements. In a folder of its own, so that the list of "look" stays.
	rm -rf "$f/book"; mkdir -p "$f/book"; rm -f "$f/SaveGames/look-book.riverfold"
	cmake -S Ui -B Ui/build > /dev/null && cmake --build Ui/build --config Release --parallel --target rv_looks 2>&1 | grep -E "error|FAILED"
	s=$(ls Ui/build/Release/rv_looks.exe Ui/build/rv_looks.exe Ui/build/rv_looks 2>/dev/null | head -n 1); [ -n "$s" ] && "$s" "$f/book" 48-book | grep FAIL
	cp "$f/book/look-book.riverfold" "$f/SaveGames/" || { echo "FAILED screens: the game look-book could not be made"; exit 1; }
	touch "$f/SaveGames/$n.riverfold" # The newest lies behind the menu.
	rm -f "$f"/screens-*.png "$f/screens.txt" "$o"/screens-*.png "$d/Saved/slow.txt"; mkdir -p "$o"
	run 900 "$e" $p "$@" -RenderOffscreen -ResX=1920 -ResY=1080 -ForceRes -nosound -unattended -RvKeys -RvOnlyBars -RvChecks=screens -RvTest=screens -RvMenu=$n
	cat "$f/screens.txt"; cp "$f"/screens-*.png "$o/" 2>/dev/null; echo "Pictures: $(ls "$o"/screens-*.png 2>/dev/null | wc -l) of 46 in $o"
	[ ! -f "$d/Saved/slow.txt" ] || sed -n '/the click on Continue/,/start: /p' "$d/Saved/slow.txt" | grep "the click on\|the quick save\|a picture of the test\|the test begins\|long frame\|pause in\|reads at once\|waits for everything" | cut -c1-900 | head -60 ;;
# One try with Epic's real list of games: signs in, puts a test game on it, finds it, takes it off. Only after a yes of Joris. Docs/connection.md, "One try with Epic". What is printed has no long codes and no addresses in it.
public) shift; Game; f=$d/Saved/Tests; s=../Secrets/epic-relay.txt; l=$d/Saved/Logs/Riverfold.log
	[ -s "$s" ] || { echo "FAILED public: there is no $s"; exit 1; }
	rm -f "$f/public.txt"; hide() { sed -E 's/[0-9A-Za-z_+\/=-]{30,}/(long)/g; s/([0-9]{1,3}\.){3}[0-9]{1,3}/(address)/g'; }
	run 420 "$e" $p "$@" -RenderOffscreen -ResX=1280 -ResY=720 -ForceRes -nosound -unattended -RvKeys -RvMap=5 -RvSize=5 -RvRivals=0 -RvYear=1960 -RvChecks=list -RvTest=public 2>&1 | hide
	cat "$f/public.txt" | hide; grep "Riverfold: Epic" "$l" | hide
	while IFS== read -r n v; do v=${v%$'\r'}; [ -z "$v" ] || echo "$n in the log: $(grep -cF -- "$v" "$l")"; done < "$s"
	e=$(grep -iE "EOS|Epic|Riverfold" "$l"); echo "Names of 32 letters in the log: $(echo "$e" | grep -cE '(^|[^0-9a-f])[0-9a-f]{32}([^0-9a-f]|$)')"
	echo "Addresses outside the home in the log: $(echo "$e" | grep -oE '(^|[^0-9.])([0-9]{1,3}\.){3}[0-9]{1,3}' | grep -oE '[0-9.]+$' | grep -cvE '^(0|10|127|169\.254|192\.168|172\.(1[6-9]|2[0-9]|3[01]))\.')" ;;
# A new player who only does what the line of help says, with the money of a new company: a whole bus line. See Docs/first-minutes.md.
newcomer) shift; f=Packaged/Development/Windows/Riverfold/Saved/Tests; rm -f "$f/newcomer.txt"
	run 900 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvKeys -RvLines=bus -RvByHelp -RvLimit -RvTest=newcomer -RvMap=5 -RvSize=8 -RvRivals=0 -RvYear=1960 "$@"
	cat "$f/newcomer.txt" ;;
# Two programs beside each other play together, with the one mouse in turns: the parts host and guest of RvChecks.cpp. Only the host has the add-on Toy box. Don't touch the mouse meanwhile.
together) shift; f=Packaged/Development/Windows/Riverfold/Saved/Tests; mkdir -p "$f"; r=$(cygpath -m "$PWD")
	rm -f "$f"/together-turn-*.txt "$f/togetherhost.txt" "$f/togetherguest.txt"; rm -rf "$f/guest-addons"; mkdir -p "$f/guest-addons"
	w="-windowed -ResX=1720 -ResY=1300 -ForceRes -WinY=40 -nosound -unattended -RvKeys -RvMap=7 -RvSize=5 -RvRivals=0 -RvYear=1960"; e=Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe
	run 1800 $e $w -WinX=0 -RvChecks=host -RvTest=togetherhost -RvFresh -RvUse=toy-box -RvAddOns=$r/AddOns "$@" &
	run 1800 $e $w -WinX=1720 -RvChecks=guest -RvTest=togetherguest -RvAddOns=$r/$f/guest-addons "$@"
	wait; cat "$f/togetherhost.txt" "$f/togetherguest.txt" ;;
# The game joins the server without a picture on this computer: the part server of RvChecks.cpp. The server gets a folder and a password of its own, and stops when "stop" is typed at it: when the game asks for that, or when the game has ended.
server) shift; f=Packaged/Development/Windows/Riverfold/Saved/Tests; d="$f/server"; b=${SERVER_BUILD:-Packaged/Server}; mkdir -p "$f"
	cmake -S Server -B "$b" > /dev/null && cmake --build "$b" --config Release --parallel 2>&1 | grep -E "error|FAILED"
	s=$(ls "$b/Release/rv_server.exe" "$b/rv_server.exe" "$b/rv_server" 2>/dev/null | head -n 1); [ -n "$s" ] || { echo "FAILED server: rv_server was not built"; exit 1; }
	rm -rf "$d"; rm -f "$f"/together-turn-*.txt "$f/server-over.txt" "$f/joinserver.txt"; mkdir -p "$d"
	"$s" settings "$d" > /dev/null; sed -i 's/^World = .*/World = 7/; s/^Log = .*/Log = yes/; s/^From west to east = .*/From west to east = 4 km/; s/^From south to north = .*/From south to north = 4 km/' "$d/server.txt"
	printf 'sesame\nsesame\n' | "$s" password game "$d" > /dev/null; echo 'tell {player} Welcome, {name}' > "$d/joins.txt"
	(for i in $(seq 1200); do [ -e "$f/together-turn-6.txt" ] || [ -e "$f/server-over.txt" ] && break; sleep 1; done; echo stop) | "$s" "$d" > "$d/told.txt" 2>&1 &
	for i in $(seq 120); do grep -q "Type help" "$d/told.txt" && break; sleep 1; done
	if ! grep -q "Type help" "$d/told.txt"; then echo "FAILED server: it does not start"; elif [ -n "$SERVER_ONLY" ]; then $SERVER_ONLY; else
		run 1200 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=1720 -ResY=1300 -ForceRes -nosound -unattended -RvKeys -RvMap=7 -RvSize=5 -RvRivals=0 -RvYear=1960 -RvChecks=server -RvTest=joinserver "$@"; fi
	touch "$f/server-over.txt"; wait; cat "$f/joinserver.txt" 2>/dev/null
	grep -q "hello server" "$d/log.txt" 2>/dev/null && echo "ok     server: it heard what the player wrote" || echo "FAILED server: it heard nothing from the player"
	grep -q "The world is saved. Goodbye." "$d/told.txt" && echo "ok     server: it saved its world and stopped" || { echo "FAILED server: it did not stop well"; tail -n 5 "$d/told.txt"; } ;;
# Ten roads and tracks beside the houses of a town and through its woods in the full world, without the mouse: as usual, and with -RvNoOnlyChanges as until version 37. About three minutes (a guess). The files stay in Saved/Tests.
draws) shift; d=Packaged/Development/Windows/Riverfold/Saved
	for x in new old; do w=; [ $x = old ] && w=-RvNoOnlyChanges; rm -f "$d/Tests/draws-$x.txt" "$d/slow.txt"
		run 300 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvSlow -RvDraws -RvOpen=full-2020 -RvTest=draws-$x $w "$@"
		echo "== $x"; [ -e "$d/Tests/draws-$x.txt" ] || { echo "FAILED draws: the test did not come to its end"; continue; }
		cp "$d/slow.txt" "$d/Tests/draws-$x-slow.txt"; cat "$d/Tests/draws-$x.txt"; sed '1,/loading is done/d' "$d/slow.txt" | grep "of the test\|long frame\|pause in" | cut -c1-600; done ;;
# The long frame of a first start: the test flight as the very first start of a new package, and again right after it. Nothing may have started the package before. Shipping writes its files elsewhere. It deletes nothing of the graphics driver: that folder belongs to all games on the computer.
firststart) b=${2:-Development}; shift; shift; p="Packaged/$b/Windows/Riverfold"; s="$p/Saved"; e="$p/Binaries/Win64/Riverfold.exe"
	[ "$b" = Shipping ] && { s="$(cygpath -u "$LOCALAPPDATA")/Riverfold/Saved"; e="$p/Binaries/Win64/Riverfold-Win64-Shipping.exe"; }
	new=$(ls -t "$p"/Content/Paks/* 2>/dev/null | head -n 1); [ -n "$new" ] || { echo "FAILED firststart: there is no package in $p"; exit 1; }
	old=$(find "$s" -type f -newer "$new" 2>/dev/null | head -n 1); [ -n "$old" ] && { echo "FAILED firststart: this package was started before, see $old. Package again, and run this first."; exit 1; }
	one() { rm -f "$s/Tests/$1.txt" "$s/Tests/$1-slow.txt" "$s/slow.txt"; run 600 "$e" -windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvSlow -RvTest=$1 "${@:2}"
		echo "== $1"; [ -e "$s/Tests/$1.txt" ] || echo "FAILED $1: the test did not come to its end"; grep "fast flight" "$s/Tests/$1.txt"; grep "start: \|loading is done" "$s/slow.txt"; sed '1,/loading is done/d' "$s/slow.txt" | grep "long frame" | head -20; cp "$s/slow.txt" "$s/Tests/$1-slow.txt"; } # The next flight writes a new slow.txt.
	one first-new "$@"; one first-again "$@" ;;
# Records which programs of the graphics card the engine did not make early by itself, and makes the list that goes into the next package: Docs/next-build.md. Right after "package Development", because both must come from the same package. About 50 minutes, with the real mouse.
programs) w=Packaged/Programs; d=Packaged/Development/Windows/Riverfold; k=Game/Saved/Cooked/Windows/Riverfold/Metadata/PipelineCaches; o=Game/Build/Windows/PipelineCaches
	ls "$k"/*.shk > /dev/null 2>&1 || { echo "FAILED programs: no .shk files in $k. Is NeedsShaderStableKeys in Game/Config/Windows/WindowsEngine.ini, and was the game packaged after that?"; exit 1; }
	rm -rf "$w" "$d/Saved/CollectedPSOs"; rm -f "$d"/Saved/*.upipelinecache; mkdir -p "$w" "$o"; cp "$k"/*.shk "$w/"
	x="-logPSO -dpcvars=r.PSOPrecache.Validation=2,r.ShaderPipelineCache.ExcludePrecachePSO=1"; [ -n "$ALL" ] && x="-logPSO"
	SECONDS_MOST=600 bash Scripts/dev.sh test programs-flight $x | grep -i "fail"
	for q in 0 1 2; do SECONDS_MOST=600 bash Scripts/dev.sh test programs-level$q -RvQuality=$q $x | grep -i "fail"; done # Light and shadows of the lower levels have programs of their own. The flight above is Ultra.
	run 1800 "$d/Binaries/Win64/Riverfold.exe" -windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvKeys -RvLines -RvTest=programs-lines -RvMap=7 -RvSize=8 -RvRivals=0 -RvYear=1960 $x
	bash Scripts/dev.sh checks all $x | grep "FAILED"
	cp "$d"/Saved/CollectedPSOs/*.upipelinecache "$w/" 2>/dev/null || { echo "FAILED programs: nothing was recorded in $d/Saved/CollectedPSOs"; exit 1; }
	n=Riverfold_PCD3D_SM6.spc; m=$(cygpath -m "$PWD/$w")
	"$UE/Binaries/Win64/UnrealEditor-Cmd.exe" "$P" -run=ShaderPipelineCacheTools expand "$m/*.upipelinecache" "$m/*.shk" "$m/$n" -unattended -nopause -nosplash > "$w/expand.log" 2>&1
	[ -s "$w/$n" ] || { echo "FAILED programs: no list was made"; grep -E "Error|Warning" "$w/expand.log" | head -20; exit 1; }
	cp "$w/$n" "$o/$n"; ls -l "$o/$n"; grep -iE "PSOs?\b" "$w/expand.log" | tail -n 8 | cut -c1-240; echo "Package again: then this list is in the game." ;;
# Which materials the graphics card still has to make ready while somebody builds. Never add -clearPSODriverCache: the engine then empties a folder of the graphics driver, which very likely holds the files of all games on this computer. Only DefaultLightFunctionMaterial listed: good.
first) f=Packaged/Development/Windows/Riverfold/Saved
	run 900 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=3440 -ResY=1440 -ForceRes -nosound -unattended -RvKeys -RvLines -RvTest=lines -RvMap=7 -RvSize=8 -RvRivals=0 -RvYear=1960 -dpcvars=r.PSOPrecache.Validation=2 "${@:2}"
	grep -n -A 8 "PSO PRECACHING MISS" "$f/Logs/Riverfold.log" | grep -E "Material|VertexFactoryType|MeshPassName" | sed 's/^[0-9]*[-:]//; s/^\[[^]]*\]\[[^]]*\]//' | sort | uniq -c | sort -rn | head -40
	grep -n "loading is done\|Waited for PSO\|long frame" "$f/Logs/Riverfold.log" | head -40 ;;
# All checks of a version by themselves, without the mouse, with one short summary at the end: Packaged/version/summary.txt.
version) shift; bash Scripts/version.sh "$@" ;;
# Films camera flights and zooms and looks for squares that flash. The frames take 4 GB for a moment.
film) n=$2; f=Packaged/Development/Windows/Riverfold/Saved/Film; timeout 400 Packaged/Development/Windows/Riverfold/Binaries/Win64/Riverfold.exe -windowed -ResX=1720 -ResY=720 -ForceRes -nosound -unattended -RvTest=$n -RvFilm -RenderOffscreen > /dev/null 2>&1; python Scripts/flash.py $f $n; rm -f $f/${n}_*.bmp ;;
esac
