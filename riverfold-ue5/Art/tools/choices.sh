#!/bin/bash
# Draws the pictures of rvart/choice.h again: choices.sh PROGRAM PYTHON [NAME ...]. Python needs bpy and numpy.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
program=$1; python=$2; shift 2
names=("$@"); [ ${#names[@]} -gt 0 ] || mapfile -t names < <("$program")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
mkdir -p "${OUT:=$here/pictures/choices}"
for name in "${names[@]}"; do
	"$program" "$name" "$work/$name.bin"
	"$python" -I "$here/tools/choices.py" "$work" "$OUT" 360 270 "${SAMPLES:-96}" "$name" > "$work/log" 2>&1 || { tail -5 "$work/log"; exit 1; }
	rm "$work/$name.bin"
done
