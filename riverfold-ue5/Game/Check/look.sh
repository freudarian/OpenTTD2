#!/bin/bash
# look.sh FILE.cpp : whether a file of the game compiles, without Unreal. A few seconds.
# What it says about names of Unreal that the stand-in doesn't have means nothing; look at the lines that you changed.
R=$(cd "$(dirname "$0")/../.." && pwd)
clang++ -std=c++20 -fsyntax-only -ferror-limit=0 -Wall -Wshadow-all -Wno-unused-private-field -I"$R/Game/Check/unreal" -I"$R/Game/Source/Riverfold/Public" -isystem "$R/Sim/include" -isystem "$R/Art/include" -isystem "$R/Ui/include" "$1" 2>&1 | grep -E "error|warning" -A3
