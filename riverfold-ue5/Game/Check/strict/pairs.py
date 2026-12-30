"""A name of [A, B] that is made in a lambda, inside a lambda with a list of what it takes ([this, Check]). The compiler of Microsoft refuses its use (C3493, version 35, MSVC 14.50): use the pair itself."""
import glob, os, re
here = os.path.dirname(os.path.abspath(__file__)); bad = []
TOKEN = re.compile(r'''//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])+'|\bauto\s*(?:const\s*)?&{0,2}\s*\[|(?<![\w\])])\s*\[([^\[\]]*)\]\s*(?:\([^(){}]*(?:\([^()]*\)[^(){}]*)*\))?\s*(?:mutable\s*)?(?:->\s*[\w:<>*&\s]+)?\{|[{}]''', re.S)
for path in sorted(glob.glob(os.path.join(here, '../../Source/**/*.cpp'), recursive=True)):
	text = open(path, encoding='utf-8').read(); open_ = [] # For each { : None, or what the lambda takes.
	for m in TOKEN.finditer(text):
		t = m.group()
		if t[0] in '/"\'': continue
		if t == '}': open_ and open_.pop()
		elif t.startswith('auto'):
			lambdas = [o for o in open_ if o is not None]
			if any(o and not re.match(r'\s*[&=]\s*(,|$)', o) for o in lambdas[:-1]): bad.append('%s:%d' % (os.path.relpath(path), text.count('\n', 0, m.start()) + 1))
		else: open_.append(m.group(1) if t != '{' else None)
print('\n'.join(['a name of [A, B] in a lambda inside a lambda with a list (C3493): ' + b for b in bad] + ['pairs in lambdas: %d' % len(bad)]))
