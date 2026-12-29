"""Looks through the saved frames of a camera flight for places that flash: a cell that differs much from the frames before and after, while those two agree."""
import sys, glob, struct, os
folder, name = sys.argv[1], sys.argv[2]
files = sorted(glob.glob(os.path.join(folder, name + '_*.bmp')))
def load(path, step=8):
    d = open(path, 'rb').read()
    off, = struct.unpack_from('<I', d, 10); w, h = struct.unpack_from('<ii', d, 18); bpp, = struct.unpack_from('<H', d, 28)
    px = bpp // 8; row = (w * px + 3) & ~3
    out = []
    for y in range(step // 2, abs(h), step):
        r = d[off + y * row: off + y * row + w * px]
        out.append((r[0::px * step], r[1::px * step], r[2::px * step]))
    return out
prev = [load(f) for f in files[:2]]
rows = len(prev[0]); cols = len(prev[0][0][0])
print(len(files), 'frames', cols, 'x', rows)
hits = []
for i in range(2, len(files)):
    cur = load(files[i])
    a, b, c = prev[0], prev[1], cur
    n = 0; cells = []
    for y in range(rows):
        for ch in range(3):
            ra, rb, rc = a[y][ch], b[y][ch], c[y][ch]
            for x in range(cols):
                va, vb, vc = ra[x], rb[x], rc[x]
                if abs(va - vc) < 14 and abs(vb - (va + vc) / 2) > 45: cells.append((x, y))
    cells = set(cells)
    # Only count cells with a neighbour that flashes too: a square, not a single sparkle.
    n = sum(1 for (x, y) in cells if (x + 1, y) in cells and (x, y + 1) in cells and (x + 1, y + 1) in cells)
    if n >= 4:
        xs = [x for x, y in cells]; ys = [y for x, y in cells]
        hits.append((n, i - 1, min(xs) * 8, min(ys) * 8, max(xs) * 8, max(ys) * 8))
    prev = [b, c]
hits.sort(key=lambda h: h[1])
print(len(hits), 'frames with a flash')
for h in hits[:400]: print('frame %d: %d cells, x %d..%d y(from below) %d..%d' % (h[1], h[0], h[2], h[4], h[3], h[5]))
