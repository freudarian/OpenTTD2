"""Makes the small pictures of this folder: every kind of PNG, with all five filters. Light = 3 * x + 5 * y, black where x < 4. Needs nothing but Python."""
import struct, zlib, pathlib
W, H = 48, 24
HERE = pathlib.Path(__file__).parent
MOST = 3 * (W - 1) + 5 * (H - 1)
def value(x, y): return 0 if x < 4 else (3 * x + 5 * y) / MOST
def chunk(name, data): return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
def png(name, depth, colour, pixel, more=b"", interlace=0, level=9, pieces=1):
    parts = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[colour]
    step = max(1, parts * depth // 8)
    raw, above = b"", None
    for y in range(H):
        if depth == 16: row = b"".join(struct.pack(">H", v) for x in range(W) for v in pixel(x, y))
        elif depth == 8: row = bytes(v for x in range(W) for v in pixel(x, y))
        else:
            bits = "".join(format(v, "0%db" % depth) for x in range(W) for v in pixel(x, y)); bits += "0" * (-len(bits) % 8)
            row = bytes(int(bits[i:i + 8], 2) for i in range(0, len(bits), 8))
        above = above or bytes(len(row)); out = bytearray([y % 5])
        for i, v in enumerate(row):
            a = row[i - step] if i >= step else 0; b = above[i]; c = above[i - step] if i >= step else 0
            p = a + b - c; near = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            out.append((v - [0, a, b, (a + b) // 2, near][y % 5]) & 255)
        raw += out; above = row
    data = zlib.compress(raw, level)
    cut = len(data) // pieces + 1
    idat = b"".join(chunk(b"IDAT", data[i:i + cut]) for i in range(0, len(data), cut))
    (HERE / (name + ".png")).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, depth, colour, 0, 0, interlace)) + more + idat + chunk(b"IEND", b""))
g8 = lambda x, y: round(value(x, y) * 255); g16 = lambda x, y: round(value(x, y) * 65535)
png("grey8", 8, 0, lambda x, y: [g8(x, y)])
png("grey16", 16, 0, lambda x, y: [g16(x, y)], pieces=7)
png("stored16", 16, 0, lambda x, y: [g16(x, y)], level=0)
png("grey4", 4, 0, lambda x, y: [round(value(x, y) * 15)])
png("grey1", 1, 0, lambda x, y: [round(value(x, y))])
png("alpha8", 8, 4, lambda x, y: [g8(x, y), 255 - x])
png("colour8", 8, 2, lambda x, y: [g8(x, y)] * 3, more=chunk(b"tEXt", b"Comment\0made for a test"))
png("colour16", 16, 6, lambda x, y: [g16(x, y)] * 3 + [y * 99])
png("palette4", 4, 3, lambda x, y: [15 - round(value(x, y) * 15)], more=chunk(b"PLTE", bytes(v for i in range(16) for v in [(15 - i) * 17] * 3)))
png("interlaced", 8, 0, lambda x, y: [g8(x, y)], interlace=1)
