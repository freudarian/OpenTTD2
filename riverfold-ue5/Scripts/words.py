#!/usr/bin/env python3
"""Everything that Riverfold says, as the beginning of a translation. For translators.

python3 Scripts/words.py                    all English sentences, each after "en", with an empty "to" as a note
python3 Scripts/words.py nl.txt             only those that nl.txt does not have yet
"""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
# Files that hold keys, letters for networks or sounds, or a test, and nothing that a player reads.
SKIP = {"secret.cpp", "router.cpp", "save.cpp", "gauge.cpp", "sound.cpp", "names.cpp", "shelf.cpp", "UiShelf.cpp", "trial.cpp", "RvChecks.cpp", "RvLineTest.cpp", "RvPairTest.cpp", "RvCosts.cpp"}
# Lines of the game itself that only makers see: the log, the tests, the settings file and the names of files.
MAKERS = re.compile(r"UE_LOG|RvSlowSay|Is\.Lines|FRvSlow |Slow\.Part|GConfig|FParse|Param\(|Check\(|Steps\.Add|KeyReport|ProjectSavedDir|LoadObject|CVar|Report \+=|Text \+=|TEXT\(\"Rv|RvHas\(|Put\(TEXT|TCHAR\* (const )?(Names|Signs)\[|const Signs\[|PictureFolder\(|CreateDefaultSubobject|FPaths::|BCFRVXY|/Game/|/Engine/")

TESTS = re.compile(r" ListCard\(|::(PressKeys|RunTest|FinishTest|Shoot\w*|PlayMusic|UpdateSky)\(|^void RvKeep|Path\(|Places\(")


def for_players(text):
    """What the game itself draws: without its log and its tests, and without the word TEXT."""
    out, skips, before = [], False, ""
    for line in text.split("\n"):
        if line == "{":
            skips = TESTS.search(before) is not None
        out.append("" if skips or MAKERS.search(line) else line)
        if line == "}":
            skips = False
        before = line
    return re.sub(r'\bTEXT\(("(?:[^"\\\n]|\\.)*")\)', r"\1", "\n".join(out))


def rest_of(text, at):
    """The end of an expression that begins here: up to a plus, a comma or a closing bracket on this level."""
    depth, i = 0, at
    while i < len(text):
        c = text[i]
        if c == '"':
            m = LITERAL.match(text, i)
            if not m:
                return i
            i = m.end()
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                return i
            depth -= 1
        elif depth == 0 and c in "+,;?:":
            if text[i:i + 2] != "::":
                return i
            i += 1
        i += 1
    return i


def sentences(text):
    text = "\n".join("" if re.match(r"\s*(//|\*|/\*|#|static_assert)", line) else line for line in text.split("\n"))
    done = 0
    for m in LITERAL.finditer(text):
        if m.start() < done or text[m.start() - 1:m.start()] == "'" or text[:m.start()].endswith("starts_with("):
            continue
        out, gaps, i = "", 0, m.start()
        if re.search(r"[\w\)\]]\s*\+=?\s*$", text[max(0, i - 40):i]):
            out, gaps = "{1}", 1
        while True:
            piece = LITERAL.match(text, i)
            if piece:
                out += piece.group(1)
                i = done = piece.end()
                more = re.compile(r"\s*(?=\")").match(text, i)
                if more:
                    i = more.end()
                    continue
            else:
                gaps += 1
                if not out.endswith("}"):
                    out += "{%d}" % gaps
                i = rest_of(text, i)
            plus = re.compile(r"\s*\+\s*").match(text, i)
            if not plus:
                break
            i = plus.end()
        out = out.replace("%%", "%")
        for sign in re.findall(r"%[-+0-9.]*(?:ll|l|z)?[dsfgu]|@", out):
            gaps += 1
            out = out.replace(sign, "{%d}" % gaps, 1)
        yield out.replace('\\"', '"').replace("\\n", " ")


def wanted(s):
    words = re.sub(r"\{\d\}|%\S*", "", s).strip()
    if len(words) < 3 or re.search(r"\{[1-9]\d|[_<>=\\]|\.(cpp|h|ogg)\b", s):
        return False
    if re.search(r"\{\d\}\{\d\}", s):
        return False  # Two gaps that touch: nobody could tell what stands in which.
    if re.fullmatch(r"\S*[a-z][A-Z]\S*|[A-Z0-9]{4,}", s):
        return False  # The name of an icon, such as DepotRoad, or a word in a file, such as RIFF.
    return words[0].isupper() or (" " in words and re.match(r"[a-z]", words) is not None)


def main():
    have = set()
    for name in sys.argv[1:]:
        have |= {line[3:].strip() for line in open(name, encoding="utf-8") if line.startswith("en ")}
    game = ROOT / "Game" / "Source" / "Riverfold" / "Private"
    for name in ("joints.txt",):
        print("\n# Joints and small words")
        for line in (ROOT / "Languages" / name).read_text(encoding="utf-8").split("\n"):
            if line.startswith("en ") and line[3:].strip() not in have:
                have.add(line[3:].strip())
                print(line.strip() + "\n# to")
    # The rules, the windows, and what the game draws by itself.
    for file in [f for part in ("Sim", "Ui") for kind in ("include/*/*.h", "src/*.h", "src/*.cpp") for f in sorted((ROOT / part).glob(kind))] + sorted(game.glob("Rv*.cpp")):
        if file.name in SKIP:
            continue
        new = []
        text = file.read_text(encoding="utf-8")
        for s in sentences(for_players(text) if file.parent == game else text):
            s = re.sub(r"[\t\n]+", " ", s).strip()
            if wanted(s) and s not in have:
                have.add(s)
                new.append(s)
        if new:
            print("\n# " + file.relative_to(ROOT).parts[0] + " " + file.stem)
            for s in new:
                print("en " + s + "\n# to")


main()
