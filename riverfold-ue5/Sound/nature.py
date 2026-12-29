"""Water, weather, insects and fire."""
from tools import *


def crickets():
    rng, seconds = dice('crickets'), 16.0
    out = noise(rng, seconds, (300, -20), (1500, -4), (4000, 0), (9000, -16)) * 0.0016
    for one in range(7):
        f, each, loud = rng.uniform(3900, 5200), rng.integers(13, 27), rng.uniform(0.15, 1)
        pulse = whisper(rng, [(0, f * 0.985, 0), (0.005, f, 1), (0.012, f * 1.005, 0.8), (0.018, f, 0)])
        song = np.zeros(int(0.12 * RATE))
        for i in range(4): put(song, i * 0.027, pulse, 0.6 + 0.13 * i)
        for i in range(each): put(out, (i + rng.uniform(-0.04, 0.04)) * 16 / each + one, song, 0.03 * loud)
    return room(rng, out, 0.6, 0.35, 6000)


def jungle():
    """Birds with long calls, frogs, and insects without an end."""
    rng, seconds = dice('jungle'), 28.0
    out = noise(rng, seconds, (4200, -50), (5600, 0), (6300, -3), (7800, -50)) * slow(rng, seconds, 0.4, 0.004, 0.011) * (1 + 0.5 * tone(seconds, 31))
    for at in (1.2, 9.5, 19.0): put(out, at, whisper(rng, [(0, 900, 0), (0.1, 1150, 1), (0.6, 1250, 0.9), (0.8, 2300, 1), (1.05, 1100, 0)]), 0.07)
    for at in (4.8, 14.6, 24.5):
        for i in range(8): put(out, at + i * (0.24 - i * 0.012), whisper(rng, [(0, 1500 + 90 * i, 0), (0.02, 1900 + 90 * i, 1), (0.11, 1350 + 90 * i, 0)]), 0.05)
    for start, f in ((2.6, 210), (7.0, 260), (12.0, 205), (17.2, 250), (22.3, 215)):
        for i in range(rng.integers(3, 7)):
            t = np.arange(int(0.16 * RATE)) / RATE
            put(out, start + i * 0.36, np.sin(TAU * f * t * (1 + t)) * (0.5 + 0.5 * np.sin(TAU * 62 * t)) * np.sin(np.pi * t / 0.16), 0.06)
    for _ in range(24): f = rng.uniform(2600, 4300); put(out, rng.uniform(0, 28), whisper(rng, [(0, f, 0), (0.02, f * 1.2, 1), (0.08, f * 0.8, 0.6), (0.11, f, 0)]), rng.uniform(0.008, 0.03))
    return room(rng, out, 1.3, 0.8, 3600)


def bubbles(rng, out, count, loud, low=350, high=1700):
    for _ in range(count):
        f, long = np.exp(rng.uniform(np.log(low), np.log(high))), rng.uniform(0.015, 0.06)
        put(out, rng.uniform(0, len(out) / RATE), whisper(rng, [(0, f, 0), (0.003, f, 1), (long * 0.6, f * 1.2, 0.4), (long, f * 1.45, 0)]), loud * min(4, rng.lognormal(0, 0.7)))


def river():
    rng, seconds = dice('river'), 14.0
    out = noise(rng, seconds, (120, -16), (400, -3), (900, 0), (2600, -7), (7000, -18), (14000, -40)) * slow(rng, seconds, 0.8, 0.03, 0.045)
    bubbles(rng, out, 2300, 0.012)
    return room(rng, out, 0.3, 0.15, 4000)


def waves():
    """Four that roll in, none like the other."""
    rng, seconds = dice('waves'), 26.0
    out = noise(rng, seconds, (40, -6), (110, 0), (350, -8), (1200, -20), (5000, -40)) * 0.022
    for at, loud in ((0.5, 1), (7.2, 0.7), (13.1, 0.9), (20.0, 0.75)):
        t = np.arange(int(8 * RATE)) / RATE
        swell = noise(rng, 8.0, (60, -6), (200, 0), (700, -5), (2200, -18), (7000, -40)) * np.interp(t, [0, 2.2, 2.9, 4.5, 8], [0, 0.6, 1, 0.3, 0])
        foam = noise(rng, 8.0, (500, -18), (1800, -3), (4500, 0), (10000, -8), (16000, -30)) * np.interp(t, [0, 2.4, 3.1, 4.2, 6.5, 8], [0, 0.05, 1, 0.5, 0.18, 0]) ** 1.2
        put(out, at, swell * 0.10 + foam * 0.055, loud)
    return out


def storm():
    """Wind that howls, and rain in gusts."""
    rng, seconds = dice('storm'), 20.0
    gust = slow(rng, seconds, 0.45, 0.2, 1)
    out = noise(rng, seconds, (35, -6), (90, 0), (280, -4), (800, -14), (3000, -36)) * gust * 0.14
    out += noise(rng, seconds, (700, -24), (2200, -5), (5500, 0), (11000, -7), (18000, -40)) * gust ** 1.5 * 0.07
    for f in (330, 465, 640): out += ring(rng, seconds, f, 0.02) * np.roll(gust, f * 60) ** 3 * 0.025
    return out


def fire():
    rng, seconds = dice('fire'), 10.0
    out = noise(rng, seconds, (40, -8), (120, 0), (400, -4), (1200, -14), (5000, -34)) * slow(rng, seconds, 2.5, 0.05, 0.11)
    for _ in range(420): put(out, rng.uniform(0, seconds), burst(rng, 0.02, (900, -8), (2800, 0), (9000, -6), attack=0.0004, fade=0.0025), 0.09 * min(5, rng.lognormal(-0.3, 0.9)))
    for _ in range(9): put(out, rng.uniform(0, seconds), struck(0.09, [(320, 0.8, 0.012), (870, 0.6, 0.007), (2100, 0.4, 0.003)], 0.0005), rng.uniform(0.15, 0.35))
    return room(rng, out, 0.3, 0.15, 4000)


LOOPS = {'crickets': crickets, 'jungle': jungle, 'river': river, 'waves': waves, 'storm': storm, 'fire': fire}
