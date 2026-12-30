"""What can throw in the files of the game. Unreal builds without exceptions, so a throw ends the game and says nothing (version 30, a std::function that was empty).

throws.py [FOLDER ...]      without a folder: the game, the rules, the windows and the models. A line that was looked at and is good gets the comment "// throws: no, because ...".
"""
import glob, os, re, sys
here = os.path.dirname(os.path.abspath(__file__)); bad = []
RULES = [
	(r'(?<!\w)std::sto(i|l|ll|ul|ull|f|d|ld)\(', 'throws when it is no number: std::from_chars'),
	(r'\bstd::regex', 'throws when the pattern is wrong or the text is long'),
	(r'\bstd::locale\s*\(\s*"', 'throws when Windows does not know the language'),
	(r'\.value\(\)', 'throws when there is nothing in it: look first, then use *'),
	(r'\bstd::(get|any_cast)<', 'throws when it holds something else: std::get_if'),
	(r'\.(string|generic_string)\(\)', 'of a path throws on Windows for a letter outside the language of the computer: u8string()'),
	(r'\bfor\s*\([^;]*[^:]:[^:][^;]*directory_iterator|\+\+\w+\).*directory_iterator|directory_iterator.*\+\+\w+\)', 'throws while it goes on: use increment(error)'),
	(r'\b(?:fs|filesystem)::(exists|is_directory|is_regular_file|file_size|remove|remove_all|rename|create_directory|create_directories|last_write_time|copy|copy_file|canonical|absolute|space|current_path|temp_directory_path|(?:recursive_)?directory_iterator)\((?!.*\b(\w*[Ee]rror|\w*[Ii]gnored|no|ec|e|gone|more)\s*\))', 'throws when it fails: give it an std::error_code'),
	(r'\bstd::(thread|async)\s*[({]|\bstd::thread\s+\w+\s*[({]', 'throws when there are no threads left: use a task of Unreal'),
	(r'\bdynamic_cast<[^>]*&>', 'throws when it is something else'),
	(r'(^|[^\w])(throw\b(?!:)|try\s*\{|catch\s*\()', 'the game has no exceptions'),
	(r'(\.|->)at\(', 'throws when it is not there: rv::ItemOf(all, key)'),
	(r'\.substr\((?!0\s*[,)])', 'throws behind the end: rv::Cut(text, from, count)'),
	(r'\bu8string\(\)|\bpath\(std::u8string', 'throws for a name that is no text: rv/paths.h'),
]
LIBRARY = [(r'\bstd::function\b', 'throws when it is empty: SafeFunction of rv/safe.h or rvart/safe.h')] # The rules, the windows and the models.
if len(sys.argv) < 2: sys.argv += [os.path.join(here, '../../..', f) for f in ('Game/Source', 'Sim/src', 'Sim/include', 'Ui/src', 'Ui/include', 'Art/src', 'Art/include')]
for folder in sys.argv[1:]:
	for path in sorted(glob.glob(folder + '/**/*.*', recursive=True)):
		if not path.endswith(('.h', '.cpp')): continue
		for n, line in enumerate(open(path, encoding='utf-8'), 1):
			if 'throws: no' in line: continue
			code = re.sub(r'"(\\.|[^"\\])*"', '""', re.sub(r'//.*|/\*.*?(\*/|$)', '', line))
			for rule, why in RULES + ([] if 'Source' in path or path.endswith('/safe.h') else LIBRARY):
				if re.search(rule, code if 'locale' not in rule else line): bad.append('%s:%d: %s' % (os.path.relpath(path), n, why))
print('\n'.join(['throws: ' + b for b in bad] + ['what throws: %d' % len(bad)]))
