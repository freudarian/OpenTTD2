"""The other engines. A number behind a name is another kind of the same: see SoundSpec::kinds in the rules."""
from tools import *


def pistons(name, rate, cylinders, low, knock, whine=(), hiss=0.012, seconds=4.0, even=0.06, eq=None, wet=0.2):
    """Low: (hertz, loudness, seconds) of each stroke. Knock: the same for its hard, high part. Whine: (hertz, loudness)."""
    rng, n = dice(name), int(seconds * RATE)
    out, strong = np.zeros(n), rng.uniform(0.8, 1.15, cylinders)
    long = min(0.4, max(d for _, _, d in low) * 7)
    count = round(seconds * rate / cylinders) * cylinders
    for i in range(count):
        k = strong[i % cylinders] * rng.uniform(1 - even, 1 + even)
        at = i * seconds / count + rng.uniform(-0.02, 0.02) / rate
        put(out, at, struck(long, low, 0.0015), 0.4 * k)
        if knock: put(out, at + 0.003, struck(0.03, knock), 0.06 * k * rng.uniform(0.6, 1.3))
    for f, a in whine: out += ring(rng, seconds, f) * a
    out += noise(rng, seconds, (150, -10), (600, 0), (1800, -8), (6000, -28)) * hiss
    if eq: out = shaped(out, *eq)
    return room(rng, out, 0.15, wet, 2600)


BRIGHT = ((30, -8), (80, -3), (160, 0), (400, 6), (900, 10), (2500, 10), (6000, 4), (14000, -10))  # Also for small speakers.


def steam2():
    """A small one: quick, light beats and a rattle."""
    rng, seconds = dice('steam2'), 4.0
    out = noise(rng, seconds, (500, -40), (2500, -8), (6500, 0), (12000, -14), (18000, -40)) * 0.02
    for i in range(20):
        puff = burst(rng, 0.17, (90, -25), (300, -4), (750, 0), (1700, -6), (4000, -16), (12000, -45), attack=0.008, fade=0.036)
        put(out, i / 5 + rng.uniform(-0.004, 0.004), puff * 0.4, (1.0, 0.7, 0.85, 0.65)[i % 4] * rng.uniform(0.92, 1.08))
        put(out, i / 5 + 0.09, struck(0.07, [(520, 0.3, 0.01), (1240, 0.2, 0.007), (2650, 0.08, 0.004)]), rng.uniform(0.14, 0.24))
    return room(rng, out, 0.3, 0.22, 3200)


def diesel(): return pistons('diesel', 24, 12, [(47, 1, 0.03), (94, 0.7, 0.022), (205, 0.35, 0.012), (430, 0.15, 0.007)], [(980, 0.6, 0.004), (1900, 0.3, 0.002)], [(610, 0.010), (1220, 0.006)], 0.016, eq=BRIGHT)
def diesel2(): return pistons('diesel2', 40, 16, [(61, 0.8, 0.02), (122, 0.6, 0.014), (260, 0.25, 0.008)], [(1500, 0.4, 0.002)], [(1480, 0.022), (2960, 0.010), (740, 0.012)], 0.024, even=0.03, eq=BRIGHT)
def motor2(): return pistons('motor2', 30, 6, [(56, 1, 0.022), (118, 0.65, 0.015), (290, 0.3, 0.008)], [(1150, 0.7, 0.003), (2300, 0.5, 0.002), (3600, 0.2, 0.001)], [(1900, 0.012)], 0.02, eq=BRIGHT)
def motor3(): return pistons('motor3', 26, 4, [(104, 0.9, 0.014), (212, 0.6, 0.009), (470, 0.3, 0.005)], [(820, 0.3, 0.005)], [(385, 0.02), (770, 0.012)], 0.012, even=0.14, eq=BRIGHT)
def motorship(): return pistons('motorship', 7, 7, [(44, 1, 0.055), (83, 0.8, 0.04), (170, 0.4, 0.02)], [(520, 0.6, 0.008), (1100, 0.3, 0.004)], [(236, 0.008)], 0.03, eq=BRIGHT, wet=0.4)
def motorship2(): return pistons('motorship2', 11, 2, [(92, 1, 0.026), (188, 0.7, 0.016), (410, 0.4, 0.009)], [(900, 0.5, 0.005)], (), 0.02, even=0.12, eq=BRIGHT, wet=0.3)


def current(name, tones, hiss, roll, seconds=4.0, beat=0):
    """Something that turns with electricity. Tones: (hertz, loudness)."""
    rng = dice(name)
    out = noise(rng, seconds, (300, -16), (900, 0), (2600, -5), (7000, -22), (14000, -50)) * hiss
    out += noise(rng, seconds, (35, -10), (90, 0), (260, -8), (800, -26)) * roll * slow(rng, seconds, 2, 0.8, 1.1)
    for f, a in tones: out += tone(seconds, f, a, rng.uniform(0, TAU)) * slow(rng, seconds, 2.5, 0.75, 1.05) + ring(rng, seconds, f) * a * 0.25
    if beat: out *= 1 + 0.12 * np.sin(TAU * beat * np.arange(len(out)) / RATE)
    return room(rng, out, 0.15, 0.2, 4000)


def electric(): return current('electric', [(150, 0.03), (300, 0.035), (455, 0.03), (910, 0.016), (1365, 0.008)], 0.035, 0.05, beat=5)
def electric2(): return current('electric2', [(196, 0.02), (588, 0.026), (784, 0.022), (1176, 0.014), (2350, 0.005)], 0.045, 0.035)
def monorail(): return current('monorail', [(110, 0.035), (165, 0.022), (330, 0.016), (880, 0.004)], 0.06, 0.02)
def tram2(): return current('tram2', [(262, 0.02), (524, 0.026), (1048, 0.012)], 0.03, 0.04)


def tram():
    """An old one: gears that growl, and rails in the street."""
    rng = dice('tram')
    out = current('tram-gears', [(118, 0.03), (236, 0.036), (354, 0.026), (708, 0.012)], 0.02, 0.07, beat=9)
    for at in (0.2, 0.45, 2.3, 2.55): put(out, at, struck(0.14, [(180, 0.8, 0.02), (460, 0.4, 0.012), (1350, 0.15, 0.007)], 0.001), rng.uniform(0.10, 0.15))
    return out


def steamship():
    """Slow strokes below deck, and water along the side."""
    rng, seconds = dice('steamship'), 6.0
    out = noise(rng, seconds, (120, -14), (450, -2), (1100, 0), (3200, -12), (9000, -36)) * slow(rng, seconds, 0.6, 0.03, 0.055)
    for i in range(9):
        put(out, i * 2 / 3, burst(rng, 0.5, (40, -12), (90, 0), (260, -5), (900, -18), (3000, -34), attack=0.05, fade=0.13), (0.32, 0.24, 0.27)[i % 3])
        put(out, i * 2 / 3 + 0.33, struck(0.2, [(140, 0.5, 0.03), (330, 0.3, 0.02), (770, 0.12, 0.01)], 0.003), 0.1)
    return room(rng, out, 0.5, 0.4, 2000)


def hovercraft():
    rng, seconds = dice('hovercraft'), 4.0
    out = noise(rng, seconds, (50, -10), (160, -1), (500, 0), (1500, -5), (4500, -14), (12000, -34)) * slow(rng, seconds, 2, 0.13, 0.16)
    for k in range(1, 12): out += tone(seconds, 92 * k, 0.06 / k ** 0.8, k * k)
    return room(rng, out * (1 + 0.15 * tone(seconds, 15)), 0.2, 0.2, 3000)


def propeller():
    """An old one with cylinders in a star, and blades that cut the air."""
    out = pistons('propeller', 48, 9, [(78, 1, 0.016), (156, 0.8, 0.011), (330, 0.4, 0.007)], [(760, 0.5, 0.004)], (), 0.03, even=0.1, eq=BRIGHT)
    return out * (1 + 0.25 * tone(4.0, 16))


def propeller2():
    """Blades before a turbine."""
    rng, seconds = dice('propeller2'), 4.0
    out = noise(rng, seconds, (100, -12), (500, -2), (1500, 0), (5000, -12), (12000, -34)) * 0.05
    for k in range(1, 14): out += tone(seconds, 102 * k, 0.075 / k ** 0.75, 1.7 * k) * slow(rng, seconds, 1.5, 0.8, 1.05)
    return room(rng, out + ring(rng, seconds, 3150) * 0.012 + ring(rng, seconds, 4700) * 0.005, 0.2, 0.2, 4000)


def jet():
    """An early one: hard and sharp."""
    rng, seconds = dice('jet'), 6.0
    out = noise(rng, seconds, (40, -10), (130, 0), (400, -1), (1300, -4), (3500, -9), (9000, -22), (16000, -45)) * slow(rng, seconds, 3, 0.12, 0.18)
    return out + ring(rng, seconds, 2600, 0.003) * 0.016 + ring(rng, seconds, 3900, 0.003) * 0.010


def jet2():
    """A big fan: deep and round."""
    rng, seconds = dice('jet2'), 6.0
    out = noise(rng, seconds, (35, -6), (90, 0), (260, -2), (800, -10), (2500, -19), (8000, -38)) * slow(rng, seconds, 2, 0.13, 0.17)
    for k in range(1, 9): out += tone(seconds, 124 * k, 0.012 / k ** 0.4, k * 2.1)
    return out + ring(rng, seconds, 1840, 0.004) * 0.012


def helicopter():
    rng, seconds = dice('helicopter'), 4.0
    out = noise(rng, seconds, (200, -14), (700, 0), (2200, -6), (7000, -24)) * 0.03 + ring(rng, seconds, 2250) * 0.010
    for k in range(1, 8): out += tone(seconds, 86 * k, 0.02 / k ** 0.6, k)
    for i in range(44): put(out, i / 11, burst(rng, 0.09, (35, -8), (80, 0), (230, -3), (700, -11), (2500, -26), attack=0.012, fade=0.022), 0.5 * (1 if i % 2 else 0.88))
    return room(rng, out, 0.25, 0.2, 2600)


def squeal():
    """A flange against the rail."""
    rng, seconds = dice('squeal'), 5.0
    out = noise(rng, seconds, (900, -30), (2500, 0), (6000, -6), (12000, -30)) * 0.012
    for f, a in ((1870, 0.05), (2790, 0.07), (4130, 0.035), (5600, 0.012)): out += ring(rng, seconds, f, 0.0025) * a * slow(rng, seconds, 1.6, 0.05, 1) ** 1.6
    return room(rng, out, 0.4, 0.35, 5000)


def crossing():
    """The bell of a level crossing."""
    rng = dice('crossing')
    out = np.zeros(int(4 * RATE))
    for i in range(8): put(out, i / 2, struck(1.0, [(f * k, a, d) for f in ((1180,) if i % 2 else (1050,)) for k, a, d in ((1, 0.8, 0.22), (2.01, 0.4, 0.14), (2.76, 0.35, 0.09), (5.4, 0.15, 0.04))]), 0.35)
    return room(rng, out, 0.4, 0.2, 4000)


LOOPS = {'steam2': steam2, 'diesel': diesel, 'diesel2': diesel2, 'electric': electric, 'electric2': electric2, 'monorail': monorail, 'motor2': motor2, 'motor3': motor3, 'tram': tram, 'tram2': tram2,
         'steamship': steamship, 'motorship': motorship, 'motorship2': motorship2, 'hovercraft': hovercraft, 'propeller': propeller, 'propeller2': propeller2, 'jet': jet, 'jet2': jet2, 'helicopter': helicopter,
         'squeal': squeal, 'crossing': crossing}
