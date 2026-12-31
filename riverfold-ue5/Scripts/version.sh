#!/bin/bash
# All checks of a version, one after the other, without anybody and without the mouse: Scripts/dev.sh version [build] [long]
#   build   first makes everything: the editor's part, all models, and both packages. Without it both packages must be there, and never started.
#   long    also what each part of the picture costs, and the search for squares that flash: about half an hour more
# It goes on after a failure. What needs a step that failed is not run, so nothing old is measured. At the end, and after each step, Packaged/version/summary.txt has it all in one page.
# Not here, because they take the mouse or a second player: checks, newcomer, together, server, first, programs.
# It never removes anything of the graphics driver, and never closes a game that somebody else has open.
cd "$(dirname "$0")/.."
build= long=
for w in "$@"; do case $w in build) build=1;; long) long=1;; *) echo "FAILED version: \"$w\" is unknown. Only the words build and long."; exit 1;; esac; done

commit=$(git rev-parse --short HEAD 2>/dev/null || echo unknown); [ -n "$(git status --porcelain --untracked-files=no . 2>/dev/null)" ] && commit="$commit, with changes that are in no commit"
top=Packaged/version; out="$top/$(date +%Y%m%d-%H%M%S)-${commit%%,*}"; sum="$top/summary.txt"; mkdir -p "$out"
[ -e "$top/numbers.tsv" ] && cp "$top/numbers.tsv" "$out/before.tsv"
: > "$out/steps.tsv"; : > "$out/numbers.tsv"; : > "$out/notes.txt"
dev=Packaged/Development/Windows/Riverfold; saved="$dev/Saved"; began=$(date '+%d %B %Y, %H:%M'); t0=$(date +%s)

open=$(tasklist.exe //FI "IMAGENAME eq Riverfold*" 2>/dev/null | grep -i "^Riverfold" | head -n 1)
[ -n "$open" ] && { echo "FAILED version: Riverfold is open. Close it first: a second game would spoil the numbers, and this one may be somebody's."; exit 1; }

# number NAME VALUE UNIT: kept to compare with the run before.
number() { printf '%s\t%s\t%s\n' "$1" "$2" "$3" >> "$out/numbers.tsv"; }
note() { printf '%s\n' "$*" >> "$out/notes.txt"; }
was() { [ -e "$out/before.tsv" ] && awk -F'\t' -v n="$1" '$1 == n { v = $2 } END { if (v != "") print v }' "$out/before.tsv"; }
state() { awk -F'\t' -v n="$1" '$2 == n { v = $1 } END { print v }' "$out/steps.tsv"; }

summary() {
	local good bad not
	good=$(grep -c '^ok' "$out/steps.tsv"); bad=$(grep -c '^FAILED' "$out/steps.tsv"); not=$(grep -c '^not run' "$out/steps.tsv")
	{
		echo "Riverfold $commit"
		echo "$began, $(( ($(date +%s) - t0) / 60 )) minutes. ${1:-Still running: this is not the end.}"
		echo "$good passed, $bad failed, $not not run"
		if [ $((bad + not)) -gt 0 ]; then echo; awk -F'\t' '$1 != "ok" { printf "%-8s%s: %s\n", $1, $2, $4 }' "$out/steps.tsv"; fi
		if [ -s "$out/numbers.tsv" ]; then
			echo; echo "Numbers (in brackets: the run before)"
			while IFS=$'\t' read -r n v u; do b=$(was "$n"); printf '  %-46s %s %s%s\n' "$n" "$v" "$u" "${b:+  ($b)}"; done < "$out/numbers.tsv"
		fi
		if [ -s "$out/notes.txt" ]; then echo; echo "Long frames, start and loading"; cut -c1-230 "$out/notes.txt" | sed 's/^/  /'; fi
		echo; echo "Passed: $(awk -F'\t' '$1 == "ok" { printf "%s%s (%d s)", s, $2, $3; s = ", " }' "$out/steps.tsv")"
		echo "Everything that each step said: $out"
	} > "$sum.new"; mv -f "$sum.new" "$sum"; cp "$sum" "$out/summary.txt"
}

# step NAME NEEDS SECONDS EXPECTED COMMAND...: runs it and judges what it says. NEEDS: steps that must not have failed, or -. EXPECTED: a line that a good run has.
step() {
	local n=$1 needs=$2 most=$3 want=$4 b e c why f="$out/$1.txt"; shift 4
	if [ "$needs" != - ]; then for x in ${needs//,/ }; do case $(state "$x") in FAILED|"not run") printf 'not run\t%s\t0\tit needs "%s"\n' "$n" "$x" >> "$out/steps.tsv"; echo "-- $n: not run, it needs $x"; summary; return 1;; esac; done; fi
	echo "-- $n ($(date +%H:%M))"
	b=$(date +%s); timeout -k 20 "$most" "$@" > "$f" 2>&1 < /dev/null; c=$?; e=$(( $(date +%s) - b ))
	why=$(grep -m 1 -E "FAILED|It ended with exit code|BROKEN|Fatal error|Assertion failed|error [CL][0-9]+|error:|tests failed out of" "$f" | grep -v " 0 tests failed" | tr '\t\r' '  ' | cut -c1-200)
	[ $c = 124 ] || [ $c = 137 ] && why="stopped after $most seconds${why:+. $why}"
	[ -z "$why" ] && ! grep -qE "$want" "$f" && why="its report has no line with \"$want\". The last line: $(tail -n 1 "$f" | tr '\t\r' '  ' | cut -c1-160)"
	if grep -q "was started before" "$f"; then printf 'not run\t%s\t%s\tthe package was started before, so there is no first start to measure\n' "$n" "$e" >> "$out/steps.tsv"
	elif [ -n "$why" ]; then printf 'FAILED\t%s\t%s\t%s\n' "$n" "$e" "$why" >> "$out/steps.tsv"
	else printf 'ok\t%s\t%s\t\n' "$n" "$e" >> "$out/steps.tsv"; fi
	echo "   $(tail -n 1 "$out/steps.tsv" | cut -f1,4 | tr '\t' ' ') ($e s)"; summary
	[ -z "$why" ]
}
# Speed says nothing while another program works. Waits five minutes at most, and tells when it was busy all the same.
quiet() {
	local p i
	for i in 1 2 3 4 5 6 7 8 9 10; do
		p=$(powershell.exe -NoProfile -Command "[int](Get-CimInstance Win32_Processor | Measure-Object LoadPercentage -Average).Average" 2>/dev/null | tr -dc 0-9); [ "${p:-0}" -le 20 ] && return
		sleep "${QUIET_WAIT:-30}"
	done
	note "$1: the computer was busy with something else ($p%), so its speed is not fair"
}
# speed STEP NAME: the table of a flight.
speed() {
	awk -F' *[|] *' -v n="$2" -v OFS='\t' '
		$1 == "all" { print n ", all", $2, "fps"; print n ", 99% of the frames within", $5, "ms"; print n ", longest frame", $6, "ms"; print n ", frames over 50 ms", $8, "" }
		NF > 9 && $1 != "all" && $1 != "part" && $2 + 0 > 0 && (low == "" || $2 + 0 < low) { low = $2 + 0; at = $1 }
		END { if (low != "") print n ", slowest part (" at ")", low, "fps" }' "$out/$1.txt" >> "$out/numbers.tsv"
}
# digest NAME: what the lines of -RvSlow say about one start, in one or two lines: reads them from its input.
digest() {
	sed 's/^[^:]*: //; s/\r$//' | awk -v n="$1" -v out="$out/numbers.tsv" '
		/^start: the models of the world/ && models == "" { for (i = 1; i <= NF; i++) if ($i == "ms") { models = $(i - 1); break } }
		/^start: the world is there/ && world == "" { world = $7 }
		/^loading, view/ && !done && $6 + 0 > view { view = $6 + 0; which = $0 }
		/^loading is done/ { if (!done) { done = 1; load = $5 }; next }
		/^long frame/ && done { long++; for (i = 1; i <= NF; i++) if ($i == "ms,") { if ($(i - 1) + 0 > most) { most = $(i - 1) + 0; frame = $0 }; break } }
		END {
			if (load != "") printf "%s, loading\t%s\ts\n", n, load >> out
			if (models != "" || world != "") printf "%s: models %s ms, world %s ms%s\n", n, models, world, which == "" ? "" : "; slowest " substr(which, 10)
			if (long) printf "%s: %d long frames after the loading, the longest %s\n", n, long, substr(frame, 12)
		}' >> "$out/notes.txt"
}
# slow NAME: the same from the file that the last run with -RvSlow has left.
slow() { [ -s "$saved/slow.txt" ] || return; cp "$saved/slow.txt" "$out/$1-slow.txt"; digest "$1" < "$saved/slow.txt"; }
starts() { local k; for k in new again; do sed -n "/^== first-$k/,/^== /{/^== /d;p}" "$out/$1.txt" 2>/dev/null | digest "$2$([ $k = again ] && echo ", second time")"; done; }
fly() { local n=$1; shift; rm -f "$saved/Tests/$n.txt" "$saved/slow.txt"; bash Scripts/dev.sh test "$n" "$@"; } # Never the report of an older run.
export -f fly; export saved

if [ -n "$build" ]; then
	step build - 7200 "Result: Succeeded" bash Scripts/dev.sh build
	step assets build 7200 "Success" bash Scripts/dev.sh assets
	step package assets 10800 "BUILD SUCCESSFUL" bash Scripts/dev.sh package Development
	step shipping assets 10800 "BUILD SUCCESSFUL" bash Scripts/dev.sh package Shipping
fi
[ -n "$(state package)" ] || [ -e "$dev/Binaries/Win64/Riverfold.exe" ] || printf 'FAILED\tpackage\t0\tthere is no package in %s\n' "$dev" >> "$out/steps.tsv"

# The first start comes first: after any other test there is none any more.
quiet "first start, Shipping"
step first-shipping shipping 1500 "== first-again" bash Scripts/dev.sh firststart Shipping
quiet "first start"
step first-start package 1500 "== first-again" bash Scripts/dev.sh firststart Development
starts first-shipping "first start, Shipping"; starts first-start "first start"

quiet "usual world"
step flight package 420 "^all [|]" bash -c "SECONDS_MOST=360 fly version-flight" && speed flight "usual world"
mkdir -p "$saved/Tests/SaveGames"; cp Sim/tests/data/version8_rich.save "$saved/Tests/SaveGames/rich.riverfold"
quiet "late world"
step late package 540 "^all [|]" bash -c "SECONDS_MOST=480 fly version-late -RvOpen=rich -RvSlow" && speed late "late world"
[ "$(state late)" = "not run" ] || slow "late world"
step worlds package 1900 "checks are ok" bash -c "SECONDS_MOST=1800 fly worlds -RvWorlds=10 -RvOpen=rich -RvSlow"
[ "$(state worlds)" = "not run" ] || slow "ten worlds"
step scenes package 1200 "checks are ok" bash Scripts/dev.sh checks scenes
sed -nE 's/^worlds: ([0-9]+), mean ([0-9.]+) s, longest ([0-9.]+) s.*/ten worlds in a row, mean\t\2\ts\nten worlds in a row, longest\t\3\ts/p; s/.*no old world is kept: .*, (-?[0-9.]+) MB more for each.*/memory that each world keeps\t\1\tMB/p' "$out/worlds.txt" 2>/dev/null >> "$out/numbers.tsv"
if [ -n "$long" ]; then
	quiet "costs"
	step costs package 2500 "[|]" bash Scripts/dev.sh costs version-costs
	step film package 600 "." bash Scripts/dev.sh film version-film
fi
# Pictures of the usual places, with the program of the editor: it says more when something is wrong with a model or a material.
shots() { rm -f Game/Saved/Shots/version-*.png; bash Scripts/dev.sh shots version- ; echo "$(ls Game/Saved/Shots/version-*.png 2>/dev/null | wc -l) pictures in Game/Saved/Shots"; }
export -f shots; step shots assets 480 "^[1-9][0-9]* pictures" bash -c shots
# Last, because they use the whole computer. The same numbers as on the other computers, saved games of all versions, the line between two programs, and the server.
rules() { cmake -S "$1" -B "$2" > /dev/null && cmake --build "$2" --config Release --parallel 2>&1 | grep -E "error|FAILED"; ctest --test-dir "$2" -C Release -j "$3" --output-on-failure "${@:4}"; }
export -f rules
step rules - 5400 "100% tests passed" bash -c 'rules Sim Sim/build 8 -R "same|online|save_"'
step server - 3600 "100% tests passed" bash -c 'rules Server Packaged/Server 4'

summary "Finished."
cp "$out/numbers.tsv" "$top/numbers.tsv"
echo; cat "$sum"
! grep -q '^FAILED' "$out/steps.tsv"
