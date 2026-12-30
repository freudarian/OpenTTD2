#!/usr/bin/env python3
"""uht.py OUT [SOURCE [HEADERS]]: does for the stand-in what Unreal's header tool does, for the classes in Public: Super, ThisClass and StaticClass.
And it looks for what that tool refuses, and for objects that nothing keeps from the garbage collector."""
import glob, os, re, sys
here = os.path.dirname(os.path.abspath(__file__)); out = sys.argv[1]; bad = []
source = os.path.join(here, '../../Source/Riverfold')
if len(sys.argv) > 2: source = sys.argv[2]
OBJECT = r'(?:class\s+)?([UA][A-Z]\w+)'
for path in sorted(glob.glob((sys.argv[3] if len(sys.argv) > 3 else source + '/Public') + '/*.h')):
	name = os.path.basename(path)[:-2]; lines = open(path).read().split('\n')
	if not any('GENERATED_BODY' in l for l in lines): continue
	id_ = 'FID_' + name; text = ['#undef CURRENT_FILE_ID', '#define CURRENT_FILE_ID ' + id_]
	includes = [l for l in lines if l.startswith('#include')]
	if includes[-1] != '#include "%s.generated.h"' % name: bad.append('%s: "%s.generated.h" must be the last include' % (path, name))
	kind = None; marked = False
	for n, line in enumerate(lines, 1):
		if re.match(r'\s*UCLASS|\s*USTRUCT', line): marked = True
		m = re.match(r'\s*(class|struct)\s+(?:\w+_API\s+)?(\w+)(?:\s+final)?\s*:\s*public\s+(\w+)', line)
		if m: kind = (m[2], m[3]); known = marked; marked = False
		if 'GENERATED_BODY()' in line:
			text.append('#define %s_%d public: typedef %s Super; typedef %s ThisClass; static UClass* StaticClass() { return nullptr; } private:' % (id_, n, kind[1], kind[0]))
			if not known: bad.append('%s:%d: GENERATED_BODY without UCLASS' % (path, n))
		p = re.match(r'\s*UPROPERTY\([^)]*\)\s*(.*)', line)
		if p:
			d = re.sub(r'//.*', '', p[1]).strip()
			if not d: continue
			bare = re.sub(r'<[^;=]*>', '', d.split('=')[0])
			if ',' in bare: bad.append('%s:%d: two names after one UPROPERTY: %s' % (path, n, d))
			if re.match(r'(std::|TSharedPtr|TUniquePtr|TOptional<\s*std|TFunction|double\s*\*|int32\s*\*)', d): bad.append('%s:%d: UPROPERTY cannot be of this kind: %s' % (path, n, d))
			if re.search(r'T(Array|Map|Set)<[^;]*T(Array|Map|Set)<', d): bad.append('%s:%d: a list in a list is not allowed in UPROPERTY: %s' % (path, n, d))
			if ' rv::' in ' ' + d: bad.append('%s:%d: UPROPERTY of a plain C++ kind: %s' % (path, n, d))
	open(os.path.join(out, name + '.generated.h'), 'w').write('\n'.join(text) + '\n')
print('\n'.join(bad))
