#!/bin/bash
# mac.sh: does everything still build for a Mac with an Apple chip? Without a Mac and without Unreal. About ten minutes the first time; with the same W= again only what changed.
# Zig brings a compiler for it, with the standard library that a Mac has: python3 -m venv ZIGHOME && ZIGHOME/bin/pip install ziglang, then ZIG=ZIGHOME/bin/python mac.sh
R=$(cd "$(dirname "$0")/../.." && pwd); ZIG=${ZIG:-python3}; W=${W:-$(mktemp -d)}; mkdir -p "$W"
"$ZIG" -m ziglang version > /dev/null || exit 1
# With only -fsyntax-only there is no result to put in its place, and it says so as a fault.
printf '#!/bin/bash\nset -o pipefail\n"%s" -m ziglang c++ -target aarch64-macos.14.0 "$@" 2> >(grep -v "failed to rename" >&2)\n' "$ZIG" > "$W/c++"
printf '#!/bin/bash\nexec "%s" -m ziglang ar "$@"\n' "$ZIG" > "$W/ar"; chmod +x "$W/c++" "$W/ar"
printf 'set(CMAKE_SYSTEM_NAME Darwin)\nset(CMAKE_SYSTEM_PROCESSOR arm64)\nset(CMAKE_CXX_COMPILER "%s/c++")\nset(CMAKE_AR "%s/ar")\nset(CMAKE_RANLIB true)\nset(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)\n' "$W" "$W" > "$W/mac.cmake"
for T in "Server server_test" "Art rvart_test"; do # server_test holds the rules and the windows too.
	set -- $T
	cmake -S "$R/$1" -B "$W/$1" -DCMAKE_TOOLCHAIN_FILE="$W/mac.cmake" > "$W/$1.log" 2>&1 && cmake --build "$W/$1" -j "$(nproc)" --target "$2" >> "$W/$1.log" 2>&1 && echo "$1: builds" || { echo "$1: FAILED, see $W/$1.log"; grep "error:" "$W/$1.log" | sort -u | head -20; }
done
MAC=1 CXX="$W/c++" bash "$R/Game/Check/strict.sh"
