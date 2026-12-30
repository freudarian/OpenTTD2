"""early.py FOLDER : what is made before main() may not ask the command line: there is none yet, and the packaged game ends without a window (version 35). The editor doesn't show it. Clang tells what is made early (strict.sh keeps it in *.early); one call through another function is followed, more are not."""
import glob, os, re, sys
here = os.path.dirname(os.path.abspath(__file__)); bad = set(); early = set()
ASKS = r'\b(?:RvHas|FParse|FCommandLine)\b'
texts = {os.path.realpath(p): open(p, encoding='utf-8').read() for p in glob.glob(os.path.join(here, '../../Source/**/*.*'), recursive=True) if p.endswith(('.cpp', '.h'))}
def Until(text, at, ends):
	"""From here to the first of these signs that stands in no brackets."""
	deep = 0
	for i in range(at, len(text)):
		if deep == 0 and text[i] in ends: return text[at:i + 1]
		deep += (text[i] in '({[') - (text[i] in ')}]')
		if deep == 0 and text[i] == '}' and '}' in ends: return text[at:i + 1]
	return text[at:]
Plain = lambda t: re.sub(r'//[^\n]*|/\*.*?\*/', '', t, flags=re.S)
asking = set() # Functions of the game that ask themselves.
for text in texts.values():
	for m in re.finditer(r'^[\w:<>*&\t ]+?\b((?:\w+::)*\w+)\([^;{}]*\)\s*(?:const\s*)?(?=\{)', text, re.M):
		if re.search(ASKS, Plain(Until(text, m.end(), '}'))): asking.add(m.group(1).split('::')[-1])
asks = re.compile(ASKS + r'|(?<![\w.>])(?:%s)\s*\(' % '|'.join(sorted(asking) or ['-']))
for log in glob.glob(os.path.join(sys.argv[1], '*.early')):
	for path, line in re.findall(r'^(.*?):(\d+):\d+: warning', open(log, encoding='utf-8').read(), re.M):
		path = os.path.realpath(path)
		if path not in texts: continue
		early.add((path, line)); text = texts[path]; at = 0
		for _ in range(int(line) - 1): at = text.index('\n', at) + 1
		if asks.search(Plain(Until(text, at, ';'))): bad.add('%s:%s' % (os.path.relpath(path), line))
print('\n'.join(['error: asks the command line before main(): put it in a function: ' + b for b in sorted(bad)] + ['made before main(): %d, of which ask the command line: %d' % (len(early), len(bad))]))
