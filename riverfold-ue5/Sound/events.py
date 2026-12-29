"""What happens once: horns, money, accidents, and the sounds of building."""
from tools import *
from places import clang, stones


def empty(seconds): return np.zeros(int(seconds * RATE))


def pipes(name, notes, long, seconds, rise=0.06, harmonics=(1, 0.6, 0.45, 0.3, 0.2, 0.12), wet=0.35, calls=(0.03,)):
    """Air through horns. Notes: hertz."""
    rng, out = dice(name), empty(seconds)
    for at in calls:
        t = np.arange(int((long + 0.2) * RATE)) / RATE
        press = np.minimum(1, t / rise) * np.where(t < long, 1, np.exp(-(t - long) / 0.05)) * np.minimum(1, (long + 0.2 - t) / 0.02)
        turn = np.cumsum(1 - 0.05 * np.exp(-t / 0.03)) / RATE
        put(out, at, sum(a * np.sin(TAU * f * (k + 1) * turn + k) for f in notes for k, a in enumerate(harmonics)) * press + noise(rng, long + 0.2, (300, -10), (1500, 0), (6000, -14))[:len(t)] * 0.12 * press, 1 / len(notes))
    return room(rng, out, 0.9, wet, 2400, False)[:int((seconds + 1) * RATE)]


def whistle2(): return pipes('whistle2', (740, 932), 0.42, 1.6, 0.05, (1, 0.25, 0.1), calls=(0.03, 0.6))   # Small and high.
def whistle3(): return pipes('whistle3', (294, 370, 440, 587), 1.5, 2.0, 0.12, (1, 0.35, 0.18, 0.06))       # Large and deep.
def horn(): return pipes('horn', (311, 370), 0.8, 1.2)
def horn2(): return pipes('horn2', (277, 349, 415), 0.7, 1.9, calls=(0.03, 0.95))
def horn3(): return pipes('horn3', (392,), 0.35, 1.3, 0.03, (1, 0.8, 0.6, 0.5, 0.35, 0.2), calls=(0.03, 0.5))
def shiphorn(): return pipes('shiphorn', (98, 147), 2.2, 2.6, 0.16, (1, 0.8, 0.6, 0.5, 0.35, 0.25, 0.15, 0.1), 0.6)
def shiphorn2(): return pipes('shiphorn2', (185,), 1.0, 1.5, 0.09, (1, 0.7, 0.5, 0.35, 0.2, 0.1), 0.45)


def applause():
    rng, out = dice('applause'), empty(4.5)
    for hand in range(38):
        f, step, at = rng.uniform(900, 1900), rng.uniform(0.17, 0.29), rng.uniform(0, 0.7)
        while at < rng.uniform(2.8, 4.2):
            put(out, at, burst(rng, 0.05, (300, -16), (f, 0), (f * 2.4, -7), (9000, -26), attack=0.0008, fade=0.007), rng.uniform(0.3, 1))
            at += step * rng.uniform(0.92, 1.08)
    t = np.arange(len(out)) / RATE
    return room(rng, out * np.interp(t, [0, 0.5, 2.6, 4.5], [0.4, 1, 0.9, 0]), 0.6, 0.35, 4000, False)


def till():
    """The drawer, and its bell."""
    rng, out = dice('till'), empty(1.3)
    put(out, 0, struck(0.12, [(430, 0.7, 0.012), (1150, 0.5, 0.007), (2600, 0.3, 0.004)]), 0.5)
    put(out, 0.07, struck(0.1, [(620, 0.6, 0.01), (1700, 0.4, 0.005)]), 0.35)
    for at, f in ((0.13, 2093), (0.2, 2637)): put(out, at, struck(1.0, [(f, 0.7, 0.2), (f * 2.76, 0.25, 0.08), (f * 5.4, 0.1, 0.03)]), 0.5)
    for i in range(7): put(out, 0.3 + rng.uniform(0, 0.25), struck(0.1, [(rng.uniform(3500, 6500), 0.5, 0.018)]), 0.12)
    return room(rng, out, 0.25, 0.12, 5000, False)


def press():
    rng, out = dice('press'), empty(2.4)
    for i in range(6):
        put(out, i * 0.3, struck(0.16, [(130, 1, 0.022), (310, 0.6, 0.014), (940, 0.35, 0.006)]), 0.5)
        put(out, i * 0.3 + 0.1, burst(rng, 0.13, (800, -10), (3000, 0), (9000, -5), attack=0.025, fade=0.035), 0.12)
        put(out, i * 0.3 + 0.17, struck(0.07, [(720, 0.6, 0.007), (1900, 0.4, 0.004)]), 0.25)
    return room(rng, out, 0.3, 0.2, 3200, False)


def crash():
    rng, out = dice('crash'), empty(3.2)
    put(out, 0, burst(rng, 1.2, (30, -2), (80, 0), (300, -3), (1200, -8), (5000, -16), (12000, -34), attack=0.002, fade=0.2), 1.1)
    for i in range(16): put(out, abs(rng.normal(0, 0.45)), clang(rng, rng.uniform(130, 700), rng.uniform(0.3, 1.3)), rng.uniform(0.1, 0.45))
    for _ in range(90): f = rng.uniform(3000, 9000); put(out, 0.1 + abs(rng.normal(0, 0.6)), struck(0.08, [(f, 1, 0.012), (f * 1.4, 0.5, 0.008)]), 0.05 * rng.lognormal(0, 0.5))
    stones(rng, out[:int(3 * RATE)], 0.3, 60, 0.7, 0.08)
    return room(rng, out, 1.0, 0.4, 2600, False)


def thunder():
    rng, out = dice('thunder'), empty(7.5)
    put(out, 0, burst(rng, 0.7, (60, -8), (300, 0), (1200, -4), (5000, -14), (12000, -34), attack=0.003, fade=0.1), 0.6)
    for i in range(15):
        at = rng.uniform(0, 1) ** 1.6 * 4.5
        put(out, at, burst(rng, 2.6, (22, -8), (48, 0), (130, -3), (380, -14), (1500, -36), attack=0.07, fade=0.6), rng.uniform(0.25, 0.8) * np.exp(-at / 3))
    return room(rng, out, 1.6, 0.5, 700, False)


def defect():
    """It sputters, bangs and loses its steam."""
    rng, out = dice('defect'), empty(2.2)
    for at, loud in ((0, 0.4), (0.13, 0.3), (0.3, 0.45), (0.62, 0.9)): put(out, at, burst(rng, 0.25, (50, -8), (130, 0), (500, -3), (1800, -12), (7000, -30), attack=0.002, fade=0.035), loud)
    put(out, 0.7, burst(rng, 1.4, (600, -14), (2500, -1), (6000, 0), (13000, -10), attack=0.04, fade=0.42), 0.22)
    put(out, 0.75, clang(rng, 540, 0.5), 0.16)
    return room(rng, out, 0.4, 0.2, 3000, False)


def rumble():
    rng = dice('rumble')
    t = np.arange(int(5 * RATE)) / RATE
    out = noise(rng, 5.0, (18, -10), (38, 0), (95, -2), (260, -12), (900, -30)) * np.interp(t, [0, 0.5, 2, 5], [0, 1, 0.8, 0]) * slow(rng, 5.0, 5, 0.5, 1) * 0.5
    stones(rng, out[:int(4.4 * RATE)], 0.4, 220, 1.1, 0.03, 200, 1500)
    return room(rng, out, 1.0, 0.3, 1200, False)


def brass(rng, notes, seconds, loud=0.25):
    """Notes: (second, length, hertz)."""
    out = empty(seconds)
    for at, long, f in notes:
        t = np.arange(int((long + 0.12) * RATE)) / RATE
        a = np.minimum(1, t / 0.035) * (0.75 + 0.25 * np.exp(-t / 0.1)) * np.where(t < long, 1, np.exp(-(t - long) / 0.03)) * np.minimum(1, (long + 0.12 - t) / 0.02)
        put(out, at, sum(np.sin(TAU * f * k * t + 0.02 * k * np.sin(TAU * 5.2 * t)) * a ** (1 + k * 0.22) / k ** 1.05 for k in range(1, 12)), loud)
    return room(rng, out, 0.9, 0.35, 3600, False)


def fanfare():  # Its own tune.
    G, C, D, E, A = 392.0, 523.25, 587.33, 659.26, 880.0
    return brass(dice('fanfare'), [(0, 0.16, G), (0.2, 0.16, C), (0.4, 0.3, D), (0.8, 0.14, C), (1.0, 0.95, E), (1.0, 0.95, G), (1.0, 0.95, A / 2)], 2.3)


def warning():
    return brass(dice('warning'), [(0, 0.32, 311.1), (0, 0.32, 233.1), (0.42, 0.75, 246.9), (0.42, 0.75, 185.0)], 1.5, 0.2)


def laytrack():
    rng, out = dice('laytrack'), empty(0.9)
    stones(rng, out[:int(0.8 * RATE)], 0, 60, 0.14, 0.08, 600, 3000)
    put(out, 0.02, clang(rng, 480, 0.6), 0.4)
    put(out, 0.24, clang(rng, 560, 0.55), 0.55)
    return room(rng, out, 0.3, 0.2, 4000, False)


def layroad():
    rng, out = dice('layroad'), empty(0.9)
    put(out, 0, burst(rng, 0.6, (300, -12), (1100, 0), (3200, -2), (9000, -12), attack=0.09, fade=0.14), 0.35)
    stones(rng, out[:int(0.8 * RATE)], 0.05, 90, 0.16, 0.05, 700, 3400)
    put(out, 0.36, struck(0.25, [(82, 1, 0.045), (170, 0.5, 0.025)], 0.003), 0.6)
    return room(rng, out, 0.25, 0.15, 3000, False)


def hammer():
    rng, out = dice('hammer'), empty(0.75)
    for at, loud in ((0, 0.7), (0.17, 0.85), (0.34, 1)): put(out, at, struck(0.15, [(290, 0.7, 0.014), (710, 0.7, 0.01), (1680, 0.45, 0.005), (3500, 0.2, 0.002)], 0.0005), 0.6 * loud)
    return room(rng, out, 0.3, 0.2, 3600, False)


def dig():
    rng, out = dice('dig'), empty(0.8)
    put(out, 0, burst(rng, 0.35, (200, -10), (800, 0), (2600, -3), (8000, -16), attack=0.05, fade=0.08), 0.45)
    put(out, 0.27, struck(0.2, [(95, 1, 0.035), (210, 0.5, 0.02)], 0.004), 0.5)
    stones(rng, out[:int(0.7 * RATE)], 0.27, 45, 0.1, 0.06, 300, 1500)
    return room(rng, out, 0.2, 0.12, 2600, False)


def splash():
    from nature import bubbles
    rng, out = dice('splash'), empty(1.2)
    put(out, 0, burst(rng, 0.9, (150, -8), (600, 0), (2000, -3), (6000, -12), (14000, -34), attack=0.008, fade=0.13), 0.7)
    late = empty(0.8); bubbles(rng, late, 60, 0.1); put(out, 0.12, late * np.linspace(1, 0, len(late)))
    return room(rng, out, 0.3, 0.15, 4000, False)


def demolish():
    rng, out = dice('demolish'), empty(1.9)
    put(out, 0, burst(rng, 0.9, (35, -3), (90, 0), (350, -4), (1500, -12), (6000, -26), attack=0.004, fade=0.16), 0.9)
    stones(rng, out[:int(1.7 * RATE)], 0.05, 260, 0.38, 0.08, 220, 2400)
    for _ in range(5): put(out, rng.uniform(0.05, 0.6), struck(0.14, [(rng.uniform(220, 480), 1, 0.014), (rng.uniform(700, 1300), 0.6, 0.008)]), 0.25)
    return room(rng, out, 0.6, 0.3, 2400, False)


def plant():
    rng, out = dice('plant'), empty(0.7)
    for i in range(16): put(out, abs(rng.normal(0.12, 0.09)), burst(rng, 0.07, (900, -14), (3200, 0), (8000, -4), (15000, -24), attack=0.008, fade=0.016), rng.uniform(0.1, 0.35))
    for at in (0.33, 0.46): put(out, at, struck(0.12, [(130, 1, 0.02), (290, 0.4, 0.012)], 0.004), 0.3)
    return room(rng, out, 0.2, 0.1, 4000, False)


def fell():
    """The tree creaks, and comes down."""
    rng, out = dice('fell'), empty(2.0)
    at = 0.0
    while at < 0.62: put(out, at, struck(0.05, [(430, 0.6, 0.006), (980, 0.5, 0.004), (2200, 0.3, 0.002)], 0.0004), 0.12 + 0.3 * at); at += 0.075 * (1 - at) + 0.008
    put(out, 0.6, burst(rng, 0.8, (500, -10), (2400, 0), (7000, -4), (14000, -20), attack=0.3, fade=0.3), 0.3)
    put(out, 1.05, burst(rng, 0.6, (40, -4), (95, 0), (330, -6), (1300, -16), (5000, -30), attack=0.004, fade=0.1), 0.9)
    return room(rng, out, 0.6, 0.3, 3000, False)


def chime(name, notes):
    rng, out = dice(name), empty(0.9)
    for i, f in enumerate(notes): put(out, i * 0.09, struck(0.6, [(f, 0.8, 0.12), (f * 3.0, 0.2, 0.05), (f * 5.1, 0.08, 0.02)], 0.002), 0.5)
    for i in range(4): put(out, 0.12 + i * 0.05, struck(0.09, [(rng.uniform(4200, 6800), 0.5, 0.014)]), 0.12)
    return room(rng, out, 0.25, 0.15, 5000, False)


def buy(): return chime('buy', (659.26, 987.77))
def sell(): return chime('sell', (880.0, 587.33))


ONCE = {f.__name__: f for f in (whistle2, whistle3, horn, horn2, horn3, shiphorn, shiphorn2, applause, till, press, crash, thunder, defect, rumble, fanfare, warning, laytrack, layroad, hammer, dig, splash, demolish, plant, fell, buy, sell)}
