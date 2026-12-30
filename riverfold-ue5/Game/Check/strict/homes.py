"""Where does Unreal really define a type? homes.py OUT [--write]

Our stand-in headers may only define a class, struct or enum whole where Unreal does it too. A header of Unreal often only names a type of another one
("struct FSoundQualityInfo;"), and then our code compiles here and not there. known.txt says for each header which types it defines. What is not in it yet:
look it up in Epic's documentation (the page of the type gives "Header" and "Include"), put it at the right header in engine.py, and add it to known.txt.
Also: a header with [Module] behind it needs that module in the Build.cs of who includes it.
"""
import glob, os, re, sys
here = os.path.dirname(os.path.abspath(__file__)); out = sys.argv[1].rstrip('/') + '/'; source = os.path.join(here, '../../Source/')

def types(text):
	"""The names of all types that a header defines whole, outside other types."""
	text = re.sub(r'/\*.*?\*/|//[^\n]*|"(\\.|[^"\\\n])*"', ' ', text, flags=re.S)
	text = re.sub(r'^[ \t]*#[^\n]*(\\\n[^\n]*)*', ' ', text, flags=re.M)
	found = set(); stack = []; begin = 0
	for i, c in enumerate(text):
		if c == '{':
			head = text[begin:i].strip()
			space = re.search(r'\bnamespace\s*([\w:]*)$', head)
			kind = re.match(r'(?:template\s*<.*?>\s*(?=class|struct))?(?:typedef\s+)?(?:enum\s+class|enum\s+struct|enum|class|struct)\s+(\w+)\s*(<.*>)?\s*(final\s*)?(:[^:].*)?$', head, re.S)
			if kind and all(s is not None for s in stack) and not re.match('[FT]?Rv', kind[1]): found.add('::'.join([s for s in stack if s] + [kind[1]]))
			stack.append(space[1] if space else None); begin = i + 1
		elif c == '}':
			if stack: stack.pop()
			begin = i + 1
		elif c == ';': begin = i + 1
	return {t for t in found if not t.startswith('std::')}

now = {}
for path in glob.glob(out + '**/*.h', recursive=True):
	name = os.path.relpath(path, out)
	if name.endswith('.generated.h') or name.startswith(('editor/', 'Rv/')): continue
	now[name] = types(open(path).read())

known = {}; module = {}; book = os.path.join(here, 'known.txt'); top = []
for line in open(book).read().split('\n') if os.path.exists(book) else []:
	if line.startswith('#'): top.append(line)
	m = re.match(r'(\S+\.h)(?: \[(\w+)\])?:([^#]*)', line)
	if m: known[m[1]] = set(m[3].split()); module[m[1]] = m[2]
if '--write' in sys.argv: # Only after looking everything up.
	lines = ['%s%s: %s' % (n, ' [%s]' % module[n] if module.get(n) else '', ' '.join(sorted(now.get(n, ())))) for n in sorted(set(now) | set(known))]
	open(book, 'w').write('\n'.join(top + [l.rstrip() for l in lines]) + '\n')
	sys.exit()

bad = []; home = {t: n for n in known for t in known[n]}
for name in sorted(now):
	for t in sorted(now[name] - known.get(name, set())):
		bad.append('%s stands whole in our %s, %s' % (t, name, 'but Unreal defines it in ' + home[t] if t in home else 'and known.txt does not say that Unreal defines it there: look it up'))
own = {os.path.basename(p) for p in glob.glob(source + '*/**/*.h', recursive=True)}
for part in sorted(os.listdir(source)):
	rules = glob.glob(source + part + '/*.Build.cs')
	if not rules: continue
	built = re.sub(r'//[^\n]*|/\*.*?\*/', '', open(rules[0]).read(), flags=re.S)
	asked = {}
	for path in glob.glob(source + part + '/**/*.*', recursive=True):
		if path.endswith(('.h', '.cpp')):
			for n in re.findall(r'^\s*#\s*include\s*"([^"]+)"', open(path).read(), re.M): asked.setdefault(n, os.path.basename(path))
	for n, who in sorted(asked.items()):
		if n in own or n.startswith(('..', 'rv/', 'rvui/', 'rvart/')) or n.endswith(('.generated.h', '.gen.h', '.inl')): continue
		if n not in known: bad.append('%s asks for %s, which is not in known.txt: look up where it is and in which module' % (who, n))
		elif module[n] and '"%s"' % module[n] not in built: bad.append('%s asks for %s: the module %s is not in %s' % (who, n, module[n], os.path.basename(rules[0])))
print('\n'.join(['homes: ' + b for b in bad] + ['homes of types: %d headers, %d faults' % (len(now), len(bad))]))
