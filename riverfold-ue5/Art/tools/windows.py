"""Riverfold: puts pictures of windows together from the skins, icons, faces and graphs of the game, without Unreal.
Needs rvart_panels (CMake) and Pillow. All sizes are in units: the screen is 1080 units high."""
import os, subprocess
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SKINS = 'Window Title Card Field Button ButtonOver ButtonDown ButtonOn ButtonOff Main MainOver MainDown Danger DangerOver Tab TabOver TabOn RowOver RowOn Track Fill Rail Thumb Tip'.split()
BADGES = 'None Plus Minus Check Cross Arrow Coin Lock Star Gear'.split()
GLYPHS = 'Left Right Up Down Pause Dots'.split()
DAY = dict(ink='3A2F28', soft='75655A', good='2F7343', bad='B03E2A', gold='8F5F0C', line='DCCBAA')
EVENING = dict(ink='F3E8D6', soft='BDAF9F', good='8FCB90', bad='F39A80', gold='F1C267', line='544B4C')
PAINT = '2F6B5E B23A32 2F5F9A C98A16 6A3F75 C4601A 2E8391 748239 B64A76 7A4B2E 4B4E9E 3E8F4A 5E6670 8E2743 9A7AC0 1F3A5C'.split()


class Board:
    def __init__(self, program, width, height, back=None):
        self.k = height / 1080
        self.picture = back.convert('RGBA').resize((width, height)) if back else Image.new('RGBA', (width, height), '#7E9A5B')
        self.maker = subprocess.Popen([program], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.kept, self.fonts, self.evening, self.accent = {}, {}, False, PAINT[0]

    def ask(self, line):
        if line not in self.kept:
            self.maker.stdin.write((line + '\n').encode()); self.maker.stdin.flush()
            head = self.maker.stdout.readline().split(); w, h = int(head[0]), int(head[1])
            self.kept[line] = Image.frombytes('RGBA', (w, h), self.maker.stdout.read(w * h * 4)), [float(v) for v in head[2:]]
        return self.kept[line]

    def ink(self, name): return '#' + (EVENING if self.evening else DAY).get(name, name)

    def skin(self, name, x, y, w, h, accent=None):
        p, (corner, out) = self.ask(f'skin {SKINS.index(name)} {self.k} {int(self.evening)} {accent or self.accent}')
        corner, out = int(corner), int(out)
        x0, y0, x1, y1 = (round(v * self.k) for v in (x, y, x + w, y + h)); x0 -= out; y0 -= out; x1 += out; y1 += out
        W, H, s = x1 - x0, y1 - y0, p.width; cx, cy = min(corner, W // 2), min(corner, H // 2)
        full = Image.new('RGBA', (W, H))
        for sx0, sx1, dx0, dx1 in ((0, cx, 0, cx), (corner, s - corner, cx, W - cx), (s - cx, s, W - cx, W)):
            for sy0, sy1, dy0, dy1 in ((0, cy, 0, cy), (corner, s - corner, cy, H - cy), (s - cy, s, H - cy, H)):
                if dx1 > dx0 and dy1 > dy0: full.paste(p.crop((sx0, sy0, sx1, sy1)).resize((dx1 - dx0, dy1 - dy0)), (dx0, dy0))
        self.put(full, x0, y0)

    def put(self, p, x, y, alpha=1.0):
        if alpha < 1: p = p.copy(); p.putalpha(p.getchannel('A').point(lambda v: int(v * alpha)))
        self.picture.alpha_composite(p, (max(0, x), max(0, y)), (max(0, -x), max(0, -y)))

    def font(self, size, head):
        key = round(size * self.k), head
        if key not in self.fonts: self.fonts[key] = ImageFont.truetype(f'{HERE}/../fonts/Nunito-{"Head" if head else "Text"}.ttf', key[0])
        return self.fonts[key]

    def text(self, t, x, y, size=16, colour='ink', head=False, side='l'):
        """`y` is the middle of the line. `side`: l, m or r."""
        ImageDraw.Draw(self.picture).text((x * self.k, y * self.k), t, font=self.font(size, head), fill=self.ink(colour), anchor=side + 'm')
        return self.wide(t, size, head)

    def wide(self, t, size=16, head=False): return self.font(size, head).getlength(t) / self.k

    def icon(self, name, x, y, size=26, badge='None', accent=None, alpha=1.0):
        p, _ = self.ask(f'icon {name} {round(size * self.k)} {BADGES.index(badge)} {accent or self.accent} {int(self.evening)}')
        self.put(p, round(x * self.k), round(y * self.k), alpha)

    def face(self, parts, x, y, w, one, two):
        p, _ = self.ask(f'face {round(w * self.k)} {one} {two} ' + ' '.join(map(str, parts))); self.put(p, round(x * self.k), round(y * self.k))

    def line(self, x, y, w, colour='line'):
        k = self.k; ImageDraw.Draw(self.picture).rectangle((round(x * k), round(y * k), round((x + w) * k), round(y * k)), fill=self.ink(colour))

    def graph(self, lines, x, y, w, h, bars=False, chosen=-1):
        p, rest = self.ask(f'graph {round(w * self.k)} {round(h * self.k)} {self.k} {int(self.evening)} {int(bars)} {chosen} {len(lines)} ' + ' '.join(f'{c} {len(v)} ' + ' '.join('-' if q is None else repr(float(q)) for q in v) for c, v in lines))
        self.put(p, round(x * self.k), round(y * self.k))
        return rest[0] / self.k, rest[1] / self.k, [(rest[i], y + rest[i + 1] / self.k) for i in range(2, len(rest), 2)]

    def sign(self, number, colour, x, y, size=14): self.put(self.ask(f'sign {number} {colour} {round(size * self.k)}')[0], round(x * self.k), round(y * self.k))

    def glyph(self, name, x, y, size=18, colour='ink'): self.put(self.ask(f'glyph {GLYPHS.index(name)} {self.ink(colour)[1:]} {round(size * self.k)}')[0], round(x * self.k), round(y * self.k))

    # Parts that every window uses.
    def window(self, x, y, w, h, name, icon=None, accent=None):
        a = accent or self.accent
        self.skin('Window', x, y, w, h); self.skin('Title', x + 1, y + 1, w - 2, 40, a)
        tx = x + 14
        if icon: self.icon(icon, x + 10, y + 6, 30, accent=a); tx = x + 48
        self.text(name, tx, y + 21, 19, 'FFFAF0', True)
        self.icon('Close', x + w - 36, y + 8, 26)
        return x + 16, y + 56

    def button(self, x, y, t='', icon=None, badge='None', skin='Button', w=None, h=34, off=False, side=None):
        """Returns its width."""
        size = h - 8 if side is None else side
        need = (size + 8 if icon else 0) + (self.wide(t, 16, True) + (20 if not icon else 14) if t else 0)
        w = w or max(need, h)
        self.skin('ButtonOff' if off else skin, x, y, w, h)
        light = skin[:4] == 'Main' or skin[:6] == 'Danger'
        start = x + (w - need) / 2
        if icon in GLYPHS: self.glyph(icon, x + (w - 18) / 2, y + (h - 18) / 2 - 1, 18, 'soft' if off else 'ink')
        elif icon: self.icon(icon, start + 4, y + (h - size) / 2 - 1, size, badge, alpha=.35 if off else 1); start += size + 8
        if t: self.text(t, start + (0 if icon else 10) + (4 if icon else 0), y + h / 2 - 1, 16, 'soft' if off else 'FFFAF0' if light else '3A2F28' if skin == 'ButtonOn' else 'ink', True)
        return w

    def bar(self, x, y, w, part, accent=None, h=12):
        self.skin('Track', x, y, w, h)
        if part > 0: self.skin('Fill', x, y, max(h, w * min(1, part)), h, accent)
