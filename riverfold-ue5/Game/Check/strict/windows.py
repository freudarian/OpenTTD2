#!/usr/bin/env python3
"""Names that windows.h has taken already, such as SHORT: in the game they stand beside ours, and then the Windows compiler stops. Found in version 33.

python3 windows.py                 looks at all of our files, and tells each such name in a file where it did not pass a Windows build before
python3 windows.py --names         makes windows_names.txt again. Needs clang and the headers of MinGW (apt install g++-mingw-w64-x86-64-posix)

A name that is told: give ours another one. Only when Windows itself is meant, or when the file did build on Windows with it, add it to PASSED.
"""
import collections, pathlib, re, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent.parent
FOLDERS = ("Sim/src", "Sim/include", "Ui/src", "Ui/include", "Art/src", "Art/include", "Server/src", "Server/include", "Game/Source")
# Windows itself is meant here.
OWN = {"Sim/src/wire.cpp", "Sim/src/sockets.h", "Sim/src/router.cpp", "Sim/src/bridge.cpp", "Game/Source/Riverfold/Private/RvEnd.cpp"}
# These passed the Windows build of version 33 (6e9abfd59). Everywhere: Unreal or C++ means the same, or Unreal takes the name back (near, far, IN, OUT).
EVERYWHERE = set("far near IN OUT TEXT TCHAR SIZE_T SIZE_MAX UpdateResource DrawText RGB size_t ptrdiff_t uintptr_t time_t va_list va_start va_end".split())
PASSED = {
    "CY": "Game/Source/Riverfold/Private/RvWorld.cpp",
    "FAR": "Sim/src/layout.cpp Sim/src/rival_world.cpp Sim/src/walk.cpp Sim/include/rv/walk.h Ui/src/notes.cpp",
    "LONG": "Sim/src/rival_world.cpp Ui/src/heights.cpp Art/src/bodies.cpp Art/src/clime_walls.cpp Art/src/landmark_models.cpp Art/src/line_models.cpp Art/src/platform.cpp Art/src/spans.cpp Art/src/works_walls.cpp Game/Source/Riverfold/Private/RvHomes.cpp",
    "NEAR": "Sim/src/industry.cpp",
    "SIZE": "Ui/src/console.cpp Art/src/yard.cpp",
    "byte": "Art/src/shape.cpp",
    "errno": "Sim/src/save.cpp",
}


def ours():
    for folder in FOLDERS:
        for f in sorted((ROOT / folder).rglob("*")):
            name = f.relative_to(ROOT).as_posix()
            if f.suffix in (".h", ".cpp") and name not in OWN and not name.endswith(".gen.h"):
                yield name, f.read_text(encoding="utf-8", errors="replace")


def words(text):
    """Each name with the first line where it stands, without remarks and texts."""
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), text, flags=re.S)
    text = re.sub(r'"(?:[^"\\\n]|\\.)*"', '""', text)
    out = {}
    for n, line in enumerate(text.split("\n"), 1):
        line = re.sub(r"//.*", "", line)
        if re.match(r"\s*#\s*(include|if|ifdef|ifndef|elif|define NOMINMAX)", line):
            continue
        for w in re.findall(r"(?<!\w)[A-Za-z_]\w*", line):
            out.setdefault(w, n)
    return out


def make():
    source = "#define NOMINMAX\n#include <winsock2.h>\n#include <ws2tcpip.h>\n#include <windows.h>\n"
    with tempfile.TemporaryDirectory() as d:
        f = pathlib.Path(d) / "w.cpp"
        f.write_text(source)
        def macros(*what):
            text = subprocess.run(["clang++", "--target=x86_64-w64-mingw32", "-std=c++20", "-dM", "-E", "-x", "c++", *what], capture_output=True, text=True, check=True).stdout
            return {re.match(r"#define (\w+)", l)[1] for l in text.split("\n") if l.startswith("#define ")}
        names = macros(str(f)) - macros("/dev/null")
        tree = subprocess.run(["clang++", "--target=x86_64-w64-mingw32", "-std=c++20", "-fsyntax-only", "-fno-color-diagnostics", "-Xclang", "-ast-dump", str(f)], capture_output=True, text=True, check=True).stdout
    above = []
    for line in tree.split("\n"):
        m = re.match(r"^((?:[| ] )*)[|`]-(\w+) (.*)$", line)
        if not m:
            continue
        deep, kind, rest = len(m[1]) // 2, m[2], m[3]
        del above[deep:]
        inside = any(x not in ("LinkageSpecDecl", "EnumDecl") for x in above)
        above.append(kind)
        if inside:
            continue
        n = None
        if kind in ("TypedefDecl", "VarDecl", "EnumConstantDecl"):
            n = re.search(r"([A-Za-z_]\w*) '", rest)
        elif kind in ("CXXRecordDecl", "EnumDecl"):
            n = re.search(r"(?:struct|class|union|enum|col:\d+|line:\d+:\d+)(?: referenced)?(?: struct| union| class)? ([A-Za-z_]\w*)(?: definition)?(?: '.*)?$", rest)
        if n:
            names.add(n[1])
    # With two lines below in it nobody chooses the same name by chance, and the list stays small.
    names = sorted(n for n in names if not n.startswith("_") and n.count("_") <= 1)
    assert {"SHORT", "POINT", "near", "ERROR_SUCCESS"} <= set(names)
    out, row = ["# Types, constants and macros of windows.h, winsock2.h and ws2tcpip.h. Made by windows.py --names."], ""
    for n in names:
        if len(row) + len(n) > 200:
            out.append(row.strip())
            row = ""
        row += " " + n
    (HERE / "windows_names.txt").write_text("\n".join(out + [row.strip()]) + "\n", newline="\n")
    print(len(names), "names")


def look():
    taken = {w for l in (HERE / "windows_names.txt").read_text().split("\n") if not l.startswith("#") for w in l.split()} - EVERYWHERE
    bad = 0
    for name, text in ours():
        for w, n in sorted(words(text).items()):
            if w in taken and name not in PASSED.get(w, "").split():
                print(f"{name}:{n}: {w} is a name of Windows already: give ours another one (strict/windows.py)")
                bad += 1
    print(f"names of Windows: {bad}")


if __name__ == "__main__":
    make() if "--names" in sys.argv else look()
