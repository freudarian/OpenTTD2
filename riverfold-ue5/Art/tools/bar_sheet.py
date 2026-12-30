"""Riverfold: the bars of the screen with small landscapes. bar_sheet.py rvart_panels picture-of-the-game.png out.png"""
import sys
from PIL import Image
from windows import Board

program, back, out = sys.argv[1:4]
SCENES = ['Land', 'Ways', 'Town', 'Rails', 'Earth', 'Water', 'Air', 'Desk', 'Time', 'Streets']
TOOLS = [('Raise', 0), ('Lower', 0), ('Smooth', 0), ('Flatten', 0), None, ('Street', 1), ('Track', 1), None, ('Station', 2), ('Depot', 2), None, ('Signal', 3), ('Train', 3), None, ('Remove', 4), ('Undo', 4)]
TOP = [('Money', 7), ('Towns', 2), ('Industries', 2), ('Station', 2), ('News', 7), ('Companies', 2), ('Settings', 7), None, ('Pause', 8), ('Play', 8), ('Fast', 8), ('Fastest', 8)]
photo = Image.open(back).convert('RGB')
b = Board(program, 3440, 1440, photo)


def button(icon, scene, press, x, y, size=1, key=None):
    p, m = b.ask(f'barbutton {scene} {press} {b.k} {size} {int(b.evening)} {b.accent}')
    left, top, wide, high, ix, iy, side, kx, ky = m
    X, Y = round(x * b.k - left), round(y * b.k - top)
    b.put(p, X, Y)
    i = b.ask(f'icon {icon} {round(side)} 0 D2503C {int(b.evening)}')[0]
    if press == 4: # Grey, so that it does not look like something to click.
        grey = i.convert('L'); i = Image.merge('RGBA', (grey, grey, grey, i.getchannel('A')))
    b.put(i, X + round(ix), Y + round(iy), .42 if press == 4 else 1)
    if key: b.text(key, (X + kx) / b.k, (Y + ky) / b.k - 2, 10.5, 'ink', True)


def wide(row, size): return sum(14 * size if t is None else 66 * size for t in row) - 4 * size
def bar(row, y, size, state, keys=False, ledge=True):
    w = wide(row, size); x = (1920 * 3440 / 1440 / (1920 / 1080) - w) / 2; n = 0
    if ledge:
        p, m = b.ask(f'ledge {w + 22} {b.k} {int(b.evening)}'); b.put(p, round((x - 11) * b.k) - int(m[0]), round((y + 47 * size) * b.k) - int(m[0]))
    for t in row:
        if t is None: x += 14 * size; continue
        n += 1; button(t[0], t[1], state.get(n, 0), x, y, size, str(n % 10) if keys and n <= 10 else None); x += 66 * size


if __name__ == '__main__':
    bar(TOP, 14, .62, {9: 3, 3: 1})
    bar(TOOLS, 992, 1, {5: 1, 7: 3, 12: 4}, True)
    b.picture.convert('RGB').save(out)
