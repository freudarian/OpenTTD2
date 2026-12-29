"""Works, farms, harbours and markets."""
from tools import *


def clang(rng, base, long, hard=1.0):
    """Metal: tones that don't fit together."""
    k = rng.uniform(0.95, 1.06)
    return struck(long, [(base * k, 0.6, long / 4), (base * 1.51 * k, 0.5, long / 5), (base * 2.37 * k, 0.45 * hard, long / 7), (base * 3.86 * k, 0.3 * hard, long / 11), (base * 5.9 * k, 0.15 * hard, long / 16)], 0.0006)


def stones(rng, out, at, count, spread, loud, low=350, high=2600):
    for _ in range(count):
        f = np.exp(rng.uniform(np.log(low), np.log(high)))
        put(out, at + abs(rng.normal(0, spread)), struck(0.06, [(f, 1, 0.004), (f * 1.62, 0.6, 0.003)], 0.0005), loud * min(4, rng.lognormal(0, 0.7)))


def mine():
    """The wheel above the shaft turns, wagons are tipped."""
    rng, seconds = dice('mine'), 12.0
    out = noise(rng, seconds, (40, -8), (110, 0), (320, -8), (1100, -20), (4000, -44)) * 0.045 + tone(seconds, 58, 0.02) + tone(seconds, 232, 0.008)
    for i in range(24): put(out, i / 2 + rng.uniform(-0.01, 0.01), struck(0.12, [(410, 0.4, 0.015), (1030, 0.2, 0.01)]), 0.05)
    for at in (2.2, 8.4):
        put(out, at, clang(rng, 210, 0.9), 0.16)
        stones(rng, out, at + 0.25, 170, 0.6, 0.03)
    return room(rng, out, 0.7, 0.4, 2600)


def quarry():
    rng, seconds = dice('quarry'), 12.0
    out = noise(rng, seconds, (45, -6), (120, 0), (400, -8), (1500, -20), (5000, -40)) * slow(rng, seconds, 0.6, 0.02, 0.05)
    for at in (0.8, 4.6, 8.9):
        put(out, at, burst(rng, 0.7, (30, -4), (70, 0), (200, -6), (700, -20), (3000, -40), attack=0.006, fade=0.13), 0.6)
        stones(rng, out, at + 0.1, 260, 0.8, 0.035, 250, 2200)
    for i in range(9): put(out, 2.7 + i * 0.19, clang(rng, 890, 0.25), 0.07)  # A chisel.
    return room(rng, out, 0.9, 0.45, 2400)


def saw():
    """It turns, and sings lower while it goes through a trunk."""
    rng, seconds = dice('saw'), 9.0
    out = noise(rng, seconds, (60, -8), (150, 0), (500, -12), (2000, -30)) * 0.02
    t = np.arange(int(3.6 * RATE)) / RATE
    for at, k in ((0.3, 1.0), (4.7, 0.94)):
        bite = np.interp(t, [0, 0.5, 0.8, 2.5, 2.8, 3.6], [0, 0, 1, 1, 0, 0])
        turn = TAU * np.cumsum(415 * k * (1 - 0.16 * bite)) / RATE
        blade = sum(np.sin(n * turn + n * n) / n ** 0.7 for n in range(1, 9))
        teeth = noise(rng, 3.6, (400, -20), (1500, -3), (3600, 0), (8000, -9), (15000, -30))[:len(t)] * (0.6 + 0.4 * np.sin(turn / 4))
        put(out, at, (blade * (0.016 + 0.02 * bite) + teeth * (0.008 + 0.075 * bite)) * np.interp(t, [0, 0.35, 3.1, 3.6], [0, 1, 1, 0]))
    put(out, 4.1, struck(0.2, [(240, 1, 0.02), (510, 0.7, 0.014), (1150, 0.3, 0.008)]), 0.25)
    return room(rng, out, 0.6, 0.3, 3600)


def mill():
    """Stones and belts, three beats in a second."""
    rng, seconds = dice('mill'), 6.0
    out = noise(rng, seconds, (50, -8), (140, 0), (420, -5), (1400, -14), (5000, -30)) * 0.05 * (1 + 0.35 * tone(seconds, 1.5))
    for i in range(18):
        put(out, i / 3, struck(0.12, [(265, 0.8, 0.014), (620, 0.5, 0.009), (1480, 0.2, 0.005)]), (0.15, 0.09, 0.11)[i % 3] * rng.uniform(0.9, 1.1))
        put(out, i / 3 + 0.17, burst(rng, 0.14, (900, -10), (3000, 0), (8000, -10), attack=0.03, fade=0.04), 0.035)
    return room(rng, out, 0.35, 0.3, 3000)


def furnace():
    rng, seconds = dice('furnace'), 12.0
    out = noise(rng, seconds, (35, -6), (90, 0), (260, -4), (800, -13), (3000, -28), (9000, -48)) * slow(rng, seconds, 1.2, 0.10, 0.16)
    for _ in range(90): put(out, rng.uniform(0, seconds), burst(rng, 0.03, (1200, -8), (3500, 0), (9000, -8), attack=0.0005, fade=0.004), 0.05 * rng.lognormal(0, 0.6))
    for at, base in ((1.7, 170), (5.2, 240), (5.6, 230), (9.8, 150)): put(out, at, clang(rng, base, 1.6), 0.13)
    put(out, 7.3, burst(rng, 1.9, (400, -16), (1800, -2), (4500, 0), (11000, -10), attack=0.12, fade=0.6), 0.11)
    return room(rng, out, 1.2, 0.5, 2200)


def power():
    """Transformers hum, and a turbine far inside."""
    rng, seconds = dice('power'), 8.0
    out = noise(rng, seconds, (60, -8), (200, -2), (700, 0), (2200, -9), (7000, -28)) * slow(rng, seconds, 0.6, 0.026, 0.036)
    for k, a in ((1, 0.045), (2, 0.05), (3, 0.018), (4, 0.022), (6, 0.012), (8, 0.006)): out += tone(seconds, 100 * k, a, k)
    return out + ring(rng, seconds, 1510) * 0.006


def pumps():
    """A beam goes up and down."""
    rng, seconds = dice('pumps'), 8.0
    out = noise(rng, seconds, (60, -5), (150, 0), (500, -10), (2000, -26)) * 0.022
    for i in range(4):
        at = i * 2
        put(out, at, struck(0.35, [(74, 1, 0.06), (160, 0.6, 0.035), (390, 0.25, 0.015)], 0.003), 0.28)
        put(out, at + 0.5, whisper(rng, [(0, 780, 0), (0.08, 860, 0.8), (0.3, 1010, 1), (0.42, 940, 0)]), 0.022 * rng.uniform(0.7, 1.2))
        put(out, at + 1.0, burst(rng, 0.7, (200, -12), (900, 0), (3000, -6), (8000, -24), attack=0.15, fade=0.25), 0.07)
        for j in range(5): f = rng.uniform(280, 520); put(out, at + 1.2 + j * 0.09, whisper(rng, [(0, f, 0), (0.01, f, 1), (0.06, f * 1.5, 0)]), 0.04)
    return room(rng, out, 0.4, 0.3, 3000)


def workshop():
    rng, seconds = dice('workshop'), 10.0
    out = noise(rng, seconds, (60, -4), (180, 0), (600, -7), (2000, -18), (6000, -38)) * 0.028 + tone(seconds, 148, 0.012) + tone(seconds, 296, 0.008)
    for start, count, base in ((0.6, 6, 620), (6.1, 4, 480)):
        for i in range(count): put(out, start + i * 0.42 + rng.uniform(-0.015, 0.015), clang(rng, base, 0.5), 0.12 * rng.uniform(0.8, 1.1))
    for i in range(26): put(out, 4.0 + i * 0.045, burst(rng, 0.04, (500, -8), (1800, 0), (6000, -6), attack=0.001, fade=0.009), 0.09)  # A wrench on air.
    put(out, 8.6, burst(rng, 0.6, (900, -10), (3500, 0), (9000, -5), attack=0.01, fade=0.16), 0.06)
    return room(rng, out, 0.6, 0.4, 3200)


def throat(rng, long, pitch, formants, rough=0.0):
    """A voice. Pitch and formants: lists of (part of its length, hertz). Formants: three of them."""
    t = np.arange(int(long * RATE)) / RATE
    u = t / long
    p = np.interp(u, *zip(*pitch)) * (1 + rough * np.interp(t, np.arange(0, long + 0.02, 0.01), rng.uniform(-1, 1, int(long * 100) + 3)[:len(np.arange(0, long + 0.02, 0.01))]))
    turn, out = TAU * np.cumsum(p) / RATE, np.zeros(len(t))
    ways = [np.interp(u, *zip(*f)) for f in formants]
    for k in range(1, int(4200 / p.min())):
        f = k * p
        out += np.sin(k * turn) / k ** 0.7 * sum(g / (1 + ((f - w) / b) ** 2) for w, b, g in zip(ways, (90, 130, 200), (1, 0.6, 0.35))) * (f < 9000)
    return out * np.sin(np.pi * u) ** 0.5


def animals():
    """A farm: cows, sheep and hens."""
    rng, seconds = dice('animals'), 24.0
    out = np.zeros(int(seconds * RATE))
    for at, k, loud in ((1.0, 1, 0.10), (8.8, 0.88, 0.06), (17.5, 1.08, 0.09)):
        put(out, at, throat(rng, rng.uniform(1.3, 1.9), [(0, 105 * k), (0.25, 150 * k), (0.7, 142 * k), (1, 95 * k)], [[(0, 260), (0.3, 520), (0.8, 480), (1, 300)], [(0, 700), (0.4, 1050), (1, 760)], [(0, 2300), (1, 2300)]], 0.02), loud)
    for at, k, loud in ((4.6, 1, 0.07), (5.7, 1.25, 0.04), (13.4, 0.94, 0.06), (21.2, 1.2, 0.05)):
        cry = throat(rng, rng.uniform(0.6, 0.9), [(0, 300 * k), (0.2, 345 * k), (1, 285 * k)], [[(0, 620), (1, 700)], [(0, 1500), (1, 1300)], [(0, 2700), (1, 2600)]], 0.03)
        put(out, at, cry * (0.65 + 0.35 * np.sin(TAU * 8.5 * np.arange(len(cry)) / RATE)), loud)
    for start in (2.9, 7.2, 11.2, 15.9, 19.4, 22.6):
        at = start
        for i in range(rng.integers(3, 8)):
            f = rng.uniform(480, 620)
            put(out, at, throat(rng, 0.09 if i % 4 else 0.24, [(0, f), (0.4, f * 1.5), (1, f * 1.1)], [[(0, 900), (1, 1200)], [(0, 1900), (1, 2100)], [(0, 3200), (1, 3200)]], 0.04), 0.03)
            at += rng.uniform(0.16, 0.34)
    out += noise(rng, seconds, (200, -20), (900, -4), (2600, 0), (7000, -10), (14000, -40)) * slow(rng, seconds, 0.3, 0.002, 0.006)
    return room(rng, out, 0.5, 0.25, 3000)


def toys():
    """A music box that never plays the same, and springs."""
    rng, seconds = dice('toys'), 12.0
    out = np.zeros(int(seconds * RATE))
    scale = [523.25, 587.33, 659.26, 783.99, 880.0, 1046.5, 1174.66, 1318.51]
    at = 2
    for i in range(48):
        at = int(np.clip(at + rng.integers(-2, 3), 0, 7))
        if rng.random() < 0.82: put(out, i / 4, struck(1.1, [(scale[at] * 2, 0.6, 0.22), (scale[at] * 4.02, 0.2, 0.1), (scale[at] * 8.1, 0.08, 0.04)]), 0.10 * (1.2 if i % 4 == 0 else 0.8))
        put(out, i / 4, struck(0.03, [(2100, 0.5, 0.003), (3300, 0.3, 0.002)]), 0.02)
    for at in (3.1, 9.4):
        t = np.arange(int(0.7 * RATE)) / RATE
        put(out, at, np.sin(TAU * np.cumsum(260 + 160 * np.exp(-t * 3) * np.sin(TAU * 13 * t)) / RATE) * np.exp(-t / 0.2) * np.minimum(1, t / 0.004) * np.minimum(1, (0.7 - t) / 0.05), 0.07)
    return room(rng, out, 0.5, 0.3, 5000)


def harbour():
    """Water against the quay, a crane, chains, and gulls."""
    rng, seconds = dice('harbour'), 20.0
    out = noise(rng, seconds, (150, -14), (500, 0), (1300, -4), (4000, -18), (10000, -40)) * slow(rng, seconds, 0.7, 0.008, 0.035)
    for at in np.arange(0.4, 20, 1.55): put(out, at + rng.uniform(-0.3, 0.3), burst(rng, 0.6, (120, -8), (380, 0), (1100, -7), (4000, -22), attack=0.06, fade=0.12), rng.uniform(0.05, 0.12))
    long = np.arange(int(5 * RATE)) / RATE
    crane = sum(np.sin(TAU * 96 * k * long + k) / k for k in range(1, 9)) * np.interp(long, [0, 0.6, 4.3, 5], [0, 1, 1, 0])
    put(out, 6.0, crane, 0.022)
    for i in range(14): put(out, 11.4 + i * 0.07 + rng.uniform(-0.01, 0.01), clang(rng, 1350, 0.16), 0.035)
    put(out, 12.6, clang(rng, 190, 1.4), 0.11)
    for start, k, loud in ((1.5, 1, 0.05), (9.3, 1.12, 0.03), (15.8, 0.94, 0.045)):
        for i in range(rng.integers(3, 6)): put(out, start + i * 0.42, throat(rng, 0.34, [(0, 1050 * k), (0.25, 1500 * k), (1, 1080 * k)], [[(0, 1500), (1, 1400)], [(0, 2700), (1, 2500)], [(0, 4000), (1, 3800)]], 0.03), loud * (1 - 0.12 * i))
    return room(rng, out, 0.9, 0.4, 3200)


def market():
    """More people than at a stop, somebody who calls, and cups."""
    from first import travellers
    rng = dice('market')
    out = travellers() * 0.9
    out = np.roll(out, int(5.3 * RATE)) + 0.5 * np.roll(out, int(11.9 * RATE))
    loud = np.sqrt(np.mean(out ** 2))
    for at, k in ((2.0, 1), (7.4, 1.5), (12.8, 0.95)):
        for i, (long, p) in enumerate(((0.28, 170), (0.22, 205), (0.6, 185))):
            call = throat(rng, long, [(0, p * k), (0.4, p * 1.12 * k), (1, p * 0.9 * k)], [[(0, 700), (1, 560)], [(0, 1200), (1, 1700)], [(0, 2500), (1, 2500)]], 0.01)
            put(out, at + i * 0.31, call / np.sqrt(np.mean(call ** 2)), loud * 0.9)
    for _ in range(22): put(out, rng.uniform(0, 16), struck(0.25, [(f := rng.uniform(1900, 3600), 0.5, 0.04), (f * 2.7, 0.3, 0.02)]), loud * rng.uniform(0.3, 1))
    return out


LOOPS = {'mine': mine, 'quarry': quarry, 'saw': saw, 'mill': mill, 'furnace': furnace, 'power': power, 'pumps': pumps, 'workshop': workshop, 'animals': animals, 'toys': toys, 'harbour': harbour, 'market': market}
