"""Writes the list of recordings that must be named in the game, from Sound/CREDITS.md. Run it from riverfold-ue5 when that file changes."""
import re
rows = []
for line in open('Sound/CREDITS.md', encoding='utf8'):
    cells = [c.strip() for c in line.strip().strip('|').split('|')]
    if len(cells) < 5 or 'CC BY' not in cells[3]: continue
    licence = re.match(r'\[(.*?)\]', cells[3]).group(1)
    text = '"%s" by %s, %s, %s' % (cells[1], cells[2], licence, cells[4])
    rows.append('\tTEXT("%s"),' % text.replace('\\', '\\\\').replace('"', '\\"'))
out = '/* Made by Scripts/credits.py from Sound/CREDITS.md. Do not change it by hand. */\n' + '\n'.join(rows) + '\n'
open('Game/Source/Riverfold/Private/RvCredits.inl', 'w', encoding='utf8', newline='\n').write(out)
print(len(rows), 'recordings')
