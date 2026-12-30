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
        self.kept, self.fonts, self.evening, self.accent, self.quiet = {}, {}, False, PAINT[0], False # Quiet: only measure.

    def ask(self, line):
        if line not in self.kept:
            self.maker.stdin.write((line + '\n').encode()); self.maker.stdin.flush()
            head = self.maker.stdout.readline().split(); w, h = int(head[0]), int(head[1])
            self.kept[line] = Image.frombytes('RGBA', (w, h), self.maker.stdout.read(w * h * 4)), [float(v) for v in head[2:]]
        return self.kept[line]

    def ink(self, name): return '#' + (EVENING if self.evening else DAY).get(name, name)

    def skin(self, name, x, y, w, h, accent=None):
        if self.quiet: return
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
        if self.quiet: return
        if alpha < 1: p = p.copy(); p.putalpha(p.getchannel('A').point(lambda v: int(v * alpha)))
        self.picture.alpha_composite(p, (max(0, x), max(0, y)), (max(0, -x), max(0, -y)))

    def font(self, size, head):
        key = round(size * self.k), head
        if key not in self.fonts: self.fonts[key] = ImageFont.truetype(f'{HERE}/../fonts/Nunito-{"Head" if head else "Text"}.ttf', key[0])
        return self.fonts[key]

    def text(self, t, x, y, size=16, colour='ink', head=False, side='l'):
        """`y` is the middle of the line. `side`: l, m or r."""
        if not self.quiet: ImageDraw.Draw(self.picture).text((x * self.k, y * self.k), t, font=self.font(size, head), fill=self.ink(colour), anchor=side + 'm')
        return self.wide(t, size, head)

    def wide(self, t, size=16, head=False): return self.font(size, head).getlength(t) / self.k

    def icon(self, name, x, y, size=26, badge='None', accent=None, alpha=1.0):
        p, _ = self.ask(f'icon {name} {round(size * self.k)} {BADGES.index(badge)} {accent or self.accent} {int(self.evening)}')
        self.put(p, round(x * self.k), round(y * self.k), alpha)

    def face(self, parts, x, y, w, one, two):
        p, _ = self.ask(f'face {round(w * self.k)} {one} {two} ' + ' '.join(map(str, parts))); self.put(p, round(x * self.k), round(y * self.k))

    def line(self, x, y, w, colour='line'):
        k = self.k
        if not self.quiet: ImageDraw.Draw(self.picture).rectangle((round(x * k), round(y * k), round((x + w) * k), round(y * k)), fill=self.ink(colour))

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

    # A whole window from the text that rvui::Json gives (Ui/include/rvui/sheet.h). The game draws the same parts.
    def sheet(self, s, x, y, w, paint, own=None):
        """`paint`: the two colours of each company, by number. Returns the height."""
        self.paint = {int(k): v for k, v in paint.items()}; c = self.paint.get(s.get('company', own)); kept = self.accent
        if c: self.accent = PAINT[c[0]]
        self.quiet = True; h = self.parts(s, x + 16, y + 56, w - 32) - y + 14
        self.quiet = False; self.window(x, y, w, h, s['title'], s.get('icon'))
        if s.get('back'): self.icon('Back', x + w - 68, y + 8, 26)
        self.parts(s, x + 16, y + 56, w - 32); self.accent = kept
        return h

    def parts(self, s, x, y, w):
        for i, p in enumerate(s['parts']):
            tabs = p['kind'] == 'buttons' and any(b.get('shape') == 'tab' for b in p['buttons'])
            if p.get('title'): self.text(p['title'], x + 2, y + 12, 17, 'ink', True)
            if p['kind'] != 'buttons' and p.get('buttons'): self.row(p['buttons'], x, y - 4, w, right=True); y += 34
            elif p.get('title'): y += 28
            y = getattr(self, 'part_' + p['kind'])(p, x, y, w) + (4 if tabs else 12)
        return y

    def choice(self, b):
        """What a button that chooses shows: the option of now."""
        return next((o for o in b.get('input', {}).get('options', []) if o.get('now')), None)

    def size(self, b, h=36):
        t = b.get('text', ''); field = b.get('shape') == 'field'
        if b.get('shape') == 'slider': return 200
        return (h if b.get('icon') else 0) + ((self.wide(t, 16, True) + (22 if b.get('icon') else 24)) if t else 0) + (60 if field else 0) + (18 if b.get('input', {}).get('need') == 'pick' else 0) or h

    def row(self, buttons, x, y, w, h=36, right=False):
        """Buttons beside each other. Returns where the next line begins."""
        if right: x += w - sum(self.size(b, h) + 6 for b in buttons) + 6
        at, tabs = x, any(b.get('shape') == 'tab' for b in buttons)
        for b in buttons:
            wide = self.size(b, h) + (6 if tabs else 0); off = b.get('off', False)
            if at > x and at + wide > x + w: at = x; y += h + 6
            if tabs:
                on = b.get('pressed'); self.skin('TabOn' if on else 'Tab', at, y, wide, h + 6 if on else h + 4)
                self.icon(b['icon'], at + 9, y + 6, 26); self.text(b['text'], at + 40, y + 20, 16, 'ink' if on else 'soft', True)
            elif b.get('shape') == 'slider':
                i = b['input']; part = (i.get('number', 0) - i.get('least', 0)) / max(1, i.get('most', 1) - i.get('least', 0))
                self.skin('ButtonOff' if off else 'Button', at, y, wide, h); self.icon(b['icon'], at + 6, y + 4, h - 10, alpha=.35 if off else 1)
                self.text(b.get('text', ''), at + h + 2, y + 12, 14, 'soft' if off else 'ink', True); self.bar(at + h + 2, y + 21, wide - h - 14, part, h=8)
            elif b.get('shape') == 'field':
                self.skin('Field', at, y, wide, h); self.icon(b['icon'], at + 6, y + 5, h - 10); self.text(b.get('text', ''), at + h + 4, y + h / 2, 16); self.icon('Edit', at + wide - 30, y + 7, 22, alpha=.6)
            else:
                skin = 'ButtonOff' if off else {'main': 'Main', 'danger': 'Danger'}.get(b.get('shape'), 'ButtonOn' if b.get('pressed') else 'Button'); self.skin(skin, at, y, wide, h)
                a = .35 if off else 1; tx = at + 12
                if b.get('icon'): self.icon(b['icon'], at + 6, y + 4, h - 10, b.get('badge', 'None'), alpha=a); tx = at + h + 2
                self.text(b.get('text', ''), tx, y + h / 2 - 1, 16, 'soft' if off else 'FFFAF0' if skin in ('Main', 'Danger') else '3A2F28' if skin == 'ButtonOn' else 'ink', True)
                if b.get('key'): self.text(b['key'], at + wide - 4, y + 7, 10, 'soft', False, 'r')
                if b.get('input', {}).get('need') == 'pick': self.glyph('Down', at + wide - 22, y + 9, 16, 'soft')
            at += wide + 6 if not tabs else wide + 4
        return y + h + (6 if tabs else 0)

    def tiles(self, buttons, x, y, w):
        """Choices with a picture each: the picture, with its name below it. Where there is no picture yet, its icon."""
        n = max(1, min(4, int((w + 8) / 118))); wide = (w - 8 * (n - 1)) / n; high = 112
        for i, b in enumerate(buttons):
            a, t = x + i % n * (wide + 8), y + i // n * (high + 8); off = b.get('off', False)
            self.skin('ButtonOff' if off else 'ButtonOn' if b.get('pressed') else 'Button', a, t, wide, high)
            file = os.path.join(HERE, '..', 'pictures', 'choices', b.get('picture', '') + '.png'); ph = 68; pw = min(wide - 12, ph * 4 / 3)
            if b.get('picture') and os.path.exists(file): self.put(Image.open(file).convert('RGBA').resize((round(pw * self.k), round(pw * .75 * self.k)), Image.LANCZOS), round((a + (wide - pw) / 2) * self.k), round((t + 6) * self.k), .4 if off else 1)
            else: self.icon(b['icon'], a + wide / 2 - 28, t + 10, 56, alpha=.35 if off else 1)
            words, line, lines = b.get('text', '').split(), '', []
            for word in words:
                if line and self.wide(line + ' ' + word, 13, True) > wide - 10: lines.append(line); line = word
                else: line = (line + ' ' + word).strip()
            lines.append(line)
            for k, one in enumerate(lines[:2]): self.text(one, a + wide / 2, t + (90 if len(lines) == 1 else 83 + 15 * k), 13, 'soft' if off else '3A2F28' if b.get('pressed') else 'ink', True, 'm')
            if b.get('key'): self.text(b['key'], a + wide - 6, t + 10, 11, 'soft', False, 'r')
        return y + (len(buttons) + n - 1) // n * (high + 8)

    def part_buttons(self, p, x, y, w):
        if any(b.get('picture') for b in p['buttons']): return self.tiles(p['buttons'], x, y, w)
        arrows = [b for b in p['buttons'] if b.get('shape') == 'arrows']; rest = [b for b in p['buttons'] if b.get('shape') != 'arrows']
        if rest: y = self.row(rest, x, y, w)
        for b in arrows:
            o = b['input']['options']; n = next(i for i, v in enumerate(o) if v.get('now')); m = len(o); wide = w - 240
            self.text(b['text'], x + 2, y + 17, 16); self.button(x + 130, y, icon='Left', h=32, w=36); self.skin('Track', x + 174, y + 11, wide, 10)
            self.skin('Fill', x + 174 + (wide - wide / m) * n / max(1, m - 1), y + 11, max(10, wide / m), 10); self.button(x + 182 + wide, y, icon='Right', h=32, w=36); y += 36
        return y

    def part_text(self, p, x, y, w):
        for r in p['rows']:
            c = r['cells'][0]; line = ''
            if c.get('picture'): self.skin('Field', x, y, w, 180); self.icon('Camera', x + w / 2 - 20, y + 70, 40); y += 190; continue
            tx = x + (36 if c.get('icon') else 4)
            if c.get('icon'): self.icon(c['icon'], x + 2, y, 26)
            for word in c['text'].split():
                if line and self.wide(line + ' ' + word) > w - (tx - x) - 6: self.text(line, tx, y + 13, 16, self.tone(c)); y += 22; line = word
                else: line = (line + ' ' + word).strip()
            self.text(line, tx, y + 13, 16, self.tone(c)); y += 26
        return y

    def cut(self, t, w, size=16, bold=False):
        """A text that does not fit ends with dots."""
        if self.wide(t, size, bold) <= w: return t
        while t and self.wide(t + '...', size, bold) > w: t = t[:-1]
        return t.rstrip(' ,.') + '...' if t else ''

    def tone(self, c): return {'dim': 'soft', 'good': 'good', 'bad': 'bad', 'warning': 'gold'}.get(c.get('tone'), 'ink')

    def part_facts(self, p, x, y, w):
        faces = [r['cells'][1] for r in p['rows'] if 'face' in r['cells'][1]]; top = y
        if faces: self.skin('Field', x, y, 168, 208); self.face([int(v) for v in faces[0]['face']], x + 4, y + 4, 160, *(PAINT[int(v)] for v in faces[0]['colours'])); x += 184; w -= 184
        for r in p['rows']:
            a, c = r['cells']; self.icon(a['icon'], x, y, 26) if a.get('icon') else None
            if 'face' in c: self.text(c['text'], x + (34 if a.get('icon') else 2), y + 14, 21, 'ink', True)
            else:
                self.text(a['text'], x + (34 if a.get('icon') else 2), y + 14, 16, 'soft'); wide = self.wide(c['text'], 17, True)
                if 'share' in c: self.bar(x + w - wide - 114, y + 8, 100, c['share'])
                if c.get('colour') is not None: self.skin('Fill', x + w - wide - 26, y + 7, 14, 14, PAINT[int(c['colour']) % 16])
                self.text(c['text'], x + w - 4, y + 14, 17, self.tone(c), True, 'r')
            y += 30
        return max(y, top + 212) if faces else y

    def part_table(self, p, x, y, w):
        rows, cols = p.get('rows', []), p['columns']; tall = 58 if any('face' in c for r in rows for c in r['cells']) else 36
        extra = max([sum(self.size(b, 30) + 6 for b in r.get('buttons', [])) for r in rows] + [0]); head = any(c.get('title') for c in cols)
        def need(i, c):
            def cell(r):
                c = r['cells'][i]; d = 12 * r.get('depth', 0) if i == 0 else 0
                return self.wide(c.get('text', ''), 16) + d + (32 if c.get('icon') else 0) + (22 if c.get('colour') is not None else 0) + (52 if 'face' in c else 0) + (90 if 'share' in c else 0)
            return max([self.wide(c.get('title', ''), 15, True), 0 if rows else self.wide(c.get('widest', ''))] + [cell(r) for r in rows]) + 18
        wides = [need(i, c) for i, c in enumerate(cols)]; grow = [i for i, c in enumerate(cols) if c.get('grows')] or [len(cols) - 1]; left = w - 12 - extra - sum(wides)
        for i in grow: wides[i] += left / len(grow)
        h = (30 if head else 4) + max(1, len(rows)) * tall + 6; self.skin('Card', x, y, w, h); at = x + 6
        if head:
            for c, q in zip(cols, wides):
                side = 'r' if c.get('right') else 'l'; self.text(c.get('title', ''), at + (q - 9 if side == 'r' else 9), y + 17, 15, 'soft', True, side); at += q
        yy = y + (30 if head else 4)
        if not rows: self.text(p.get('empty', ''), x + 15, yy + tall / 2, 16, 'soft')
        for n, r in enumerate(rows):
            if r.get('picked'): self.skin('RowOn', x + 5, yy, w - 10, tall)
            elif n: self.line(x + 12, yy, w - 24)
            at = x + 6; mid = yy + tall / 2
            for i, (c, col, q) in enumerate(zip(r['cells'], cols, wides)):
                tx = at + 9 + (12 * r.get('depth', 0) if i == 0 else 0); t = c.get('text', ''); bold = c.get('tone') == 'title'
                if 'face' in c: self.skin('Field', tx - 2, yy + 3, 43, 52); self.face([int(v) for v in c['face']], tx, yy + 5, 39, *(PAINT[int(v)] for v in c['colours'])); tx += 50
                if c.get('icon'): self.icon(c['icon'], tx - 2, mid - 13, 26); tx += 32
                if c.get('colour') is not None: self.skin('Fill', tx, mid - 7, 14, 14, PAINT[int(c['colour']) % 16]); tx += 22
                t = self.cut(t, at + q - 6 - (at + 9 if col.get('right') else tx), 16, bold)
                if col.get('right'):
                    self.text(t, at + q - 9, mid, 16, self.tone(c), bold, 'r')
                    if 'share' in c: self.bar(at + q - 9 - self.wide(t, 16, bold) - 86, mid - 6, 76, c['share'], h=11)
                else: self.text(t, tx, mid, 16, self.tone(c), bold)
                at += q
            if r.get('buttons'): self.row(r['buttons'], at, mid - 15, extra + 1, 30)
            yy += tall
        return y + h

    def part_view(self, p, x, y, w):
        self.skin('Card', x, y, w, w * 9 / 16); self.icon('Camera', x + w / 2 - 24, y + w * 9 / 32 - 24, 48); return y + w * 9 / 16

    def part_graph(self, p, x, y, w):
        lines = p.get('lines', []); h = 300; self.skin('Card', x, y, w, h + 44 if lines else 60)
        if not lines: self.text(p.get('empty', ''), x + 15, y + 30, 16, 'soft'); return y + 60
        colour = lambda l: PAINT[int(l['colour'])] if 'colour' in l else PAINT[self.paint[int(l['company'])][0]]
        chosen = next((i for i, l in enumerate(lines) if l.get('picked')), -1); gx, gw = x + 84, w - 100
        if self.quiet: return y + h + 44
        l, s, t = self.graph([(colour(q), q['values']) for q in lines], gx, y + 12, gw, h, p.get('bars', False), chosen)
        for v, yy in t: self.text(self.short(v / 100, '$ ') if p.get('measure') == 2 else self.short(v), gx - 8, yy, 14, 'soft', side='r')
        for i, a in enumerate(p['along']): self.text(a, gx + l + i * s, y + h + 28, 14, 'soft', side='m') if a else None
        return y + h + 44

    def short(self, v, sign=''):
        a = abs(v); return ('- ' if v < 0 else '') + sign + (f'{a / 1e6:g} m' if a >= 1e6 else f'{a / 1e3:g} k' if a >= 1e4 else f'{a:g}')

    def part_strip(self, p, x, y, w):
        rows = p.get('rows', []); h = max(1, len(rows)) * 62 + 8; self.skin('Card', x, y, w, h); yy = y + 4
        if not rows: self.text(p.get('empty', ''), x + 15, y + 35, 16, 'soft')
        for r in rows:
            if r.get('picked'): self.skin('RowOn', x + 5, yy, w - 10, 62)
            c = r['cells'][0]; self.text(c.get('text', ''), x + 14, yy + 13, 15, self.tone(c), True); at = x + 14
            for c in r['cells'][1:]:
                if c.get('gap'): at += 5; continue
                wide = c['length'] * .3 if 'length' in c else (32 if c.get('icon') else 10) + self.wide(c.get('text', ''), 14)
                self.skin('ButtonOn' if c.get('picked') else 'Button', at, yy + 24, wide, 34)
                if c.get('icon'): self.icon(c['icon'], at + min(5, (wide - 24) / 2), yy + 28, 24)
                if 'length' not in c: self.text(c.get('text', ''), at + (32 if c.get('icon') else 5), yy + 40, 14)
                at += wide + 3
            yy += 62
        return y + h


if __name__ == '__main__':  # python windows.py path/to/rvart_panels window.json picture.png [width] [evening]: one window as rvui::Json wrote it. companies.json beside it holds the colours.
    import json, sys
    folder = os.path.dirname(os.path.abspath(sys.argv[2])); s = json.load(open(sys.argv[2])); w = int(sys.argv[4]) if len(sys.argv) > 4 else 720
    try: paint = json.load(open(folder + '/companies.json'))
    except OSError: paint = {i: [(i * 5) % 16, (i * 5 + 3) % 16] for i in range(1, 256)}
    b = Board(sys.argv[1], int((w + 40) * 2), 2160); b.evening = len(sys.argv) > 5
    h = b.sheet(s, 20, 20, w, paint); b.picture.crop((0, 0, int((w + 40) * 2), int((h + 40) * 2))).convert('RGB').save(sys.argv[3])
