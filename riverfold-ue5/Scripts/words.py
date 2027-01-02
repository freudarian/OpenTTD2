#!/usr/bin/env python3
"""Everything that Riverfold says, as the beginning of a translation. For translators.

python3 Scripts/words.py                    all English sentences, each after "en", with an empty "to" as a note
python3 Scripts/words.py nl.txt             only those that nl.txt does not have yet, without the names in Languages/same.txt
"""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
# Files that hold keys, letters for networks or sounds, or a test, and nothing that a player reads.
SKIP = {"secret.cpp", "router.cpp", "save.cpp", "gauge.cpp", "sound.cpp", "names.cpp", "shelf.cpp", "UiShelf.cpp", "trial.cpp", "RvChecks.cpp", "RvLineTest.cpp", "RvPairTest.cpp", "RvCosts.cpp"}
# Lines of the game itself that only makers see: the log, the tests, the settings file and the names of files.
MAKERS = re.compile(r"UE_LOG|art::Beast::|Fail\(TEXT|RvSlowSay|Is\.Lines|FRvSlow |Slow\.Part|GConfig|FParse|Param\(|Check\(|Steps\.Add|KeyReport|ProjectSavedDir|LoadObject|CVar|Report \+=|Text \+=|TEXT\(\"Rv|RvHas\(|Put\(TEXT|TCHAR\* (const )?(Names|Signs|Who)\[|const Signs\[|PictureFolder\(|CreateDefaultSubobject|FPaths::|BCFRVXY|/Game/|/Engine/")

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


TOKEN = re.compile(r'''"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)+'|[A-Za-z_]\w*|\d[\w.']*|//[^\n]*|/\*.*?\*/|::|->|<<|\+=|\+\+|==|!=|&&|\|\||\S''', re.S)
OPEN, SHUT = "([{", ")]}"
STRINGS, COUNTS = {"string", "FString"}, {"Many", "many"}
FORMAT = re.compile(r"%[-+0-9.]*(?:ll|l|z)?[dsfguic]")
GAP = "\0"


class Code:
    """Finds every text that is put together in the code, with all its ways: a choice between two texts gives two sentences."""

    def __init__(self, text):
        self.t = [m.group() for m in TOKEN.finditer(text) if not m.group().startswith(("//", "/*"))]
        self.pair, stack = {}, []
        for i, t in enumerate(self.t):
            if t in OPEN:
                stack.append(i)
            elif t in SHUT and stack:
                k = stack.pop()
                self.pair[i], self.pair[k] = k, i

    def begin(self, i):
        """Where the whole expression around this text begins."""
        t = self.t
        while True:
            stop = i - 1
            while stop >= 0 and t[stop] not in ("(", "[", "{", "}", ",", ";", "=", "+=", "<<", "return"):
                stop = self.pair.get(stop, stop) - 1 if t[stop] in SHUT else stop - 1
            around = stop
            while around >= 0 and t[around] == ",":
                around -= 1
                while around >= 0 and t[around] not in ("(", "[", "{", ",", ";"):
                    around = self.pair.get(around, around) - 1 if t[around] in SHUT else around - 1
            before = t[around - 1] if around > 0 else ""
            named = re.match(r"\w|[\])>]", before) is not None and before != "return"
            if around < 0 or t[around] != "(" or (named and before not in STRINGS | COUNTS and self.pattern(around) is None):
                return stop + 1
            i = around

    def pattern(self, opened):
        """Which argument of this call holds the signs for the others, such as %s."""
        if opened not in self.pair:
            return None
        args = self.split(opened + 1, self.pair[opened], ",")
        return next((k for k, (a, b) in enumerate(args) if any(x.startswith('"') and FORMAT.search(x.replace("%%", "")) for x in self.own(a, b))), None)

    def own(self, a, b):
        """What stands here itself, or in round brackets without a name, but not in another call."""
        while a < b:
            if self.t[a] in OPEN and re.match(r"[\w\])>]", self.t[a - 1]):
                a = self.pair.get(a, b)
            else:
                yield self.t[a]
            a += 1

    def end(self, i):
        while i < len(self.t) and self.t[i] not in (",", ";", ")", "]", "}"):
            i = self.pair.get(i, len(self.t)) + 1 if self.t[i] in OPEN else i + 1
        return min(i, len(self.t))

    def split(self, a, b, sign):
        out, start = [], a
        while a < b:
            if self.t[a] in OPEN:
                a = self.pair.get(a, b)
            elif self.t[a] == sign:
                out.append((start, a))
                start = a + 1
            a += 1
        return out + [(start, b)]

    def ways(self, a, b):
        """All texts that this part can become. A gap stands for what is only known in the game."""
        t = self.t
        choice = self.split(a, b, "?")
        if len(choice) > 1:
            depth, i = 1, choice[1][0]
            while i < b:
                if t[i] in OPEN:
                    i = self.pair.get(i, b)
                elif t[i] == "?":
                    depth += 1
                elif t[i] == ":":
                    depth -= 1
                    if not depth:
                        break
                i += 1
            return self.ways(choice[1][0], i) + self.ways(i + 1, b)
        parts = self.split(a, b, "+")
        if len(parts) > 1:
            each = [self.ways(*p) for p in parts]
            while max(map(len, each)) > 1 and len(each[0]) * (len(each) > 1 and self.product(each[1:]) or 1) > 32:
                most = max(range(len(each)), key=lambda k: len(each[k]))
                self.loose += each[most]
                each[most] = [GAP]
            out = [""]
            for some in each:
                out = [x + y for x in out for y in some]
            return out
        if a >= b:
            return [GAP]
        if all(x.startswith('"') for x in t[a:b]):
            return ["".join(x[1:-1] for x in t[a:b])]
        opened = next((k for k in range(a, b) if t[k] in "({"), b)
        if opened < b and self.pair.get(opened) == b - 1:
            name = t[opened - 1] if opened > a else ""
            args = self.split(opened + 1, b - 1, ",")
            if (not name or name in STRINGS) and len(args) == 1:
                return self.ways(*args[0])
            if name and (k := self.pattern(opened)) is not None:
                return self.format(args[k:])
            if name in COUNTS and len(args) == 3:
                return [GAP + " " + x for k in (1, 2) for x in self.ways(*args[k])]
        return [GAP]

    @staticmethod
    def product(lists):
        n = 1
        for some in lists:
            n *= len(some)
        return n

    def format(self, args):
        out = []
        for text in self.ways(*args[0]):
            lines, rest = [""], iter(args[1:])
            at = 0
            for m in re.finditer("%%|" + FORMAT.pattern, text):
                values = ["%%"] if m.group() == "%%" else [GAP]
                if m.group() != "%%":
                    arg = next(rest, None)
                    if arg and m.group().endswith("s"):
                        values = self.ways(*arg)
                if len(lines) * len(values) > 32:
                    self.loose += values
                    values = [GAP]
                lines = [x + text[at:m.start()] + y for x in lines for y in values]
                at = m.end()
            out += [x + text[at:] for x in lines]
        return out

    def all(self):
        self.loose, seen = [], set()
        for i, t in enumerate(self.t):
            if not t.startswith('"'):
                continue
            a = self.begin(i)
            if a in seen:
                continue
            seen.add(a)
            b = self.end(a)
            if any(len(self.split(a, b, sign)) > 1 for sign in ("==", "!=", "&&", "||")) and len(self.split(a, b, "?")) == 1:
                continue
            added = a > 0 and self.t[a - 1] == "+="
            for s in self.ways(a, b):
                yield s, added
            while self.loose:
                yield self.loose.pop(0), False


def sentences(text):
    text = "\n".join("" if re.match(r"\s*(//|\*|/\*|#|static_assert)", line) else line for line in text.split("\n"))
    text = re.sub(r'starts_with\("(?:[^"\\\n]|\\.)*"', 'starts_with(""', text)  # It only looks for these words.
    lines = []
    for s, added in Code(text).all():
        lines += [(x, added) for x in s.replace("%%", "%").replace('\\"', '"').replace("@", GAP).split("\\n")]  # Each line is said by itself.
    for s, added in lines:
        # What is put behind something else: the end of a sentence, or one more.
        if re.match(r" ?[a-z][^\0]* .*\.$", s) or re.match(r"[ ,.:;]\s*\w", s) or (added and s.startswith(" ")):
            s = GAP + ("" if re.match(r"[ ,.:;]", s) else " ") + s
        s = re.sub(r"\0+", GAP, s).strip()
        n = [0]

        def number(_):
            n[0] += 1
            return "{%d}" % n[0]
        s = re.sub(GAP, number, s)
        if n[0] <= 9:
            yield s


GAP_SIGN = re.compile(r"\{\d\}")


def wanted(s):
    words = re.sub(r"\{\d\}|%\S*", "", s).strip(" ,.:;()?!\"")
    if len(words) < 3 or re.search(r"\{[1-9]\d|[_<>=\\]|\.(cpp|h|ogg)\b", s):
        return False
    if re.search(r"\{\d\}\{\d\}", s):
        return False  # Two gaps that touch: nobody could tell what stands in which.
    if re.fullmatch(r"\S*[a-z][A-Z]\S*|[A-Z0-9]{4,}", s):
        return False  # The name of an icon, such as DepotRoad, or a word in a file, such as RIFF.
    return words[0].isupper() or ((" " in words or GAP_SIGN.search(s) is not None) and re.match(r"[a-z]", words) is not None)


def main():
    have = set()
    same = [ROOT / "Languages" / "same.txt"] if sys.argv[1:] else []  # Names, the same everywhere.
    for name in sys.argv[1:] + same:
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
