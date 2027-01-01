"""Writes the recordings and songs that must be named in the game, from Sound/CREDITS.md, for Ui/src/credits.cpp. Run it from riverfold-ue5 when that file changes."""
import re
LINK = re.compile(r'\[(.*?)\]\((.*?)\)')
rows, music = [], False
for line in open('Sound/CREDITS.md', encoding='utf8'):
    if line.startswith('#'): music = line.startswith('# Music')
    cells = [c.strip() for c in line.strip().strip('|').split('|')]
    if len(cells) < 5 or 'CC BY' not in cells[3]: continue
    licence, terms = LINK.match(cells[3]).groups()
    source = LINK.match(cells[4])
    texts = [cells[1], cells[2], licence, terms, *(source.groups() if source else ('', cells[4]))]
    rows.append('\t{%s, %s},' % (', '.join('"%s"' % t.replace('\\', '\\\\').replace('"', '\\"') for t in texts), 'true' if music else 'false'))
out = '/* Made by Scripts/credits.py from Sound/CREDITS.md. Do not change it by hand. */\n' + '\n'.join(rows) + '\n'
open('Ui/src/credits.inl', 'w', encoding='utf8', newline='\n').write(out)
print(len(rows), 'recordings and songs')
