#!/usr/bin/env python3
"""Makes the sounds of Riverfold from nothing but arithmetic: no recordings, so there is nobody else's license on them.

    python3 make_sounds.py OUT            the files of the game: OUT/pack/<name>.wav, 48 kHz, mono, 16 bits
    python3 make_sounds.py OUT --listen   also OUT/listen/<scene>.wav, stereo: how they sound together in the game

The names are those of SpecOf(sound).name in Sim/include/rv/sound.h. What goes on is a loop without a seam: everything
is placed on a circle, so that the end runs into the beginning. Needs numpy only."""
import sys, wave, zlib
from pathlib import Path
import numpy as np

RATE = 48000
TAU = 2 * np.pi


def dice(name): return np.random.default_rng(zlib.crc32(name.encode()))


def noise(rng, seconds, *points):
    """Noise that goes around. Points: (hertz, decibels), with straight lines between them on the scale of octaves."""
    n = int(seconds * RATE)
    f = np.fft.rfftfreq(n, 1 / RATE)
    db = np.interp(np.log2(np.maximum(f, 1)), [np.log2(p[0]) for p in points], [p[1] for p in points], left=-90, right=-90)
    x = np.fft.irfft(10 ** (db / 20) * np.exp(1j * rng.uniform(0, TAU, len(f))), n)
    return x / np.sqrt(np.mean(x * x))


def slow(rng, seconds, fastest, low, high):
    """A value that wanders from low to high, and goes around. Fastest: hertz."""
    n, t = int(seconds * RATE), np.arange(int(seconds * RATE)) / RATE
    x = sum(rng.uniform(0.4, 1) * np.cos(TAU * k * t / seconds + rng.uniform(0, TAU)) for k in range(1, max(2, int(seconds * fastest) + 1)))
    return low + (high - low) * (x - x.min()) / (x.max() - x.min())


def put(out, at, grain, loud=1.0):
    """Adds a short sound at a second. It goes around the end."""
    i = (int(at * RATE) + np.arange(len(grain))) % len(out)
    np.add.at(out, i, grain * loud)


def struck(seconds, modes, attack=0.0008):
    """Something hard that is struck. Modes: (hertz, loudness, seconds until it is a third)."""
    t = np.arange(int(seconds * RATE)) / RATE
    return sum(a * np.exp(-t / d) * np.sin(TAU * f * t) for f, a, d in modes) * np.minimum(1, t / attack) * np.minimum(1, (seconds - t) / 0.005)


def room(rng, x, seconds, wet, dull=4000, around=True):
    """The echo of a place. Around: for a loop."""
    n = int(seconds * 3 * RATE)
    t = np.arange(n) / RATE
    echo = rng.standard_normal(n) * np.exp(-t / seconds * 2.3) * np.minimum(1, t / 0.012)
    size = len(x) if around else len(x) + n
    if around and n > size: echo = echo[:size]
    f = np.fft.rfftfreq(size, 1 / RATE)
    y = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(echo, size) / (1 + (f / dull) ** 2), size)
    dry = np.pad(x, (0, size - len(x)))
    return dry + y * wet * np.sqrt(np.mean(dry ** 2) / max(1e-20, np.mean(y ** 2)))


def shaped(x, *points):
    """An equaliser that goes around."""
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    db = np.interp(np.log2(np.maximum(f, 1)), [np.log2(p[0]) for p in points], [p[1] for p in points])
    return np.fft.irfft(np.fft.rfft(x) * 10 ** (db / 20), len(x))


# ---------------------------------------------------------------- A train

def steam():
    """Four beats for each turn of the wheels, at four in a second. The game changes its speed."""
    rng, seconds = dice('steam'), 4.0
    out = noise(rng, seconds, (300, -50), (1500, -12), (5000, 0), (9000, -8), (16000, -40)) * 0.035
    t = np.arange(int(0.24 * RATE)) / RATE
    for i in range(16):
        accent = (1.0, 0.78, 0.9, 0.72)[i % 4] * rng.uniform(0.93, 1.07)
        body = noise(rng, 0.24, (60, -25), (180, -4), (420, 0), (900, -5), (2200, -13), (6000, -26), (14000, -50))
        puff = body * np.minimum(1, t / 0.014) * np.exp(-np.maximum(0, t - 0.03) / 0.052) * np.minimum(1, (0.24 - t) / 0.03)
        thump = np.sin(TAU * (62 * t + 1.1 * (1 - np.exp(-t / 0.02)))) * np.minimum(1, t / 0.006) * np.exp(-t / 0.05) * np.minimum(1, (0.24 - t) / 0.03)
        put(out, i / 4 + rng.uniform(-0.004, 0.004), puff * 0.34 + thump * 0.5, accent)
        put(out, i / 4 + 0.125, struck(0.09, [(310, 0.3, 0.012), (740, 0.16, 0.009), (1630, 0.05, 0.006)]), rng.uniform(0.1, 0.16))  # The rods.
    return room(rng, out, 0.35, 0.25, 2500)


def wheels():
    """Rolling, and two times two axles over each joint in the rail."""
    rng, seconds = dice('wheels'), 4.0
    out = noise(rng, seconds, (30, -14), (80, 0), (240, -5), (700, -15), (2500, -28), (9000, -50)) * slow(rng, seconds, 3, 0.10, 0.15)
    out += noise(rng, seconds, (900, -40), (2200, -6), (3400, 0), (5200, -14), (9000, -45)) * slow(rng, seconds, 2, 0.002, 0.014)  # It sings a little.
    for joint in range(4):
        for j, late in enumerate((0, 0.115, 0.34, 0.455)):
            k = rng.uniform(0.95, 1.05)
            grain = struck(0.16, [(96 * k, 0.8, 0.035), (215 * k, 0.6, 0.022), (530 * k, 0.32, 0.013), (1240 * k, 0.17, 0.008), (2900 * k, 0.07, 0.004)], 0.0015)
            put(out, joint + late, grain, (0.36, 0.30, 0.33, 0.27)[j] * rng.uniform(0.9, 1.1))
    return room(rng, out, 0.25, 0.2, 2500)


def whistle():
    """Three pipes, a long call after a short one. Its own chord."""
    rng = dice('whistle')
    out = np.zeros(int(3.2 * RATE))
    for at, long in ((0.05, 0.38), (0.62, 1.35)):
        t = np.arange(int((long + 0.25) * RATE)) / RATE
        press = np.minimum(1, t / 0.07) * np.where(t < long, 1, np.exp(-(t - long) / 0.06)) * np.minimum(1, (long + 0.25 - t) / 0.02)
        bend = 1 - 0.06 * np.exp(-t / 0.045) - 0.035 * np.maximum(0, t - long) / 0.25
        phase = np.cumsum(bend) / RATE
        tone = 0
        for f, a in ((392, 1.0), (493, 0.85), (622, 0.75)):
            wave_ = TAU * f * phase + 0.05 * np.sin(TAU * 5.6 * t + f)
            tone = tone + a * (np.sin(wave_) + 0.34 * np.sin(2 * wave_ + 1) + 0.16 * np.sin(3 * wave_ + 2) + 0.05 * np.sin(5 * wave_))
        air = noise(rng, len(t) / RATE + 1e-9, (300, -30), (1200, -4), (3500, 0), (9000, -14), (15000, -40))[:len(t)]
        put(out, at, (tone * 0.2 + air * 0.045) * press)
    return room(rng, out, 1.1, 0.35, 2200, False)[:int(4.5 * RATE)]


# ---------------------------------------------------------------- A bus

def motor():
    """Six cylinders, slowly turning: 12 turns in a second, so 36 strokes. The game makes it faster."""
    rng, seconds, turns = dice('motor'), 4.0, 12
    n = int(seconds * RATE)
    out = np.zeros(n)
    strong = rng.uniform(0.82, 1.12, 6)
    t = np.arange(int(0.11 * RATE)) / RATE
    end = np.minimum(1, (0.11 - t) / 0.01)
    for i in range(int(seconds * turns * 3)):
        k = strong[i % 6] * rng.uniform(0.94, 1.06)
        beat = np.exp(-t / 0.016) * np.sin(TAU * 74 * t) + 0.55 * np.exp(-t / 0.011) * np.sin(TAU * 158 * t + 0.4) + 0.2 * np.exp(-t / 0.006) * np.sin(TAU * 390 * t)
        put(out, i / (turns * 3) + rng.uniform(-0.0006, 0.0006), beat * np.minimum(1, t / 0.0015) * end, 0.42 * k)
        put(out, i / (turns * 3) + 0.004, struck(0.02, [(1450, 0.5, 0.0022), (2700, 0.35, 0.0015), (4100, 0.15, 0.001)]), 0.055 * k * rng.uniform(0.6, 1.3))  # The knock of a diesel.
    s = np.arange(n) / RATE
    out += 0.012 * np.sin(TAU * turns * 17 * s) + 0.007 * np.sin(TAU * turns * 34 * s + 1) + noise(rng, seconds, (150, -10), (600, 0), (1800, -10), (6000, -34)) * 0.014
    out = shaped(out, (30, -8), (80, -3), (160, 0), (400, 7), (900, 12), (2500, 12), (6000, 6), (14000, -10))  # So that it can also be heard on small speakers.
    return room(rng, out, 0.12, 0.2, 2600)


# ---------------------------------------------------------------- A town

def traffic():
    """Cars and a few heavier ones that pass, in streets a little further on."""
    rng, seconds = dice('traffic'), 24.0
    n = int(seconds * RATE)
    out = noise(rng, seconds, (40, -8), (90, 0), (300, -7), (1000, -17), (3000, -34), (8000, -60)) * slow(rng, seconds, 0.4, 0.018, 0.034)
    for i in range(13):
        long = rng.uniform(4.5, 7)
        t = np.arange(int(long * RATE)) / RATE - long / 2
        far, speed = rng.uniform(9, 22), rng.uniform(8, 13)
        away = np.sqrt(far ** 2 + (speed * t) ** 2)
        near = (9 / away) ** 1.3 * np.cos(np.pi * t / long) ** 2
        tyres = noise(rng, len(t) / RATE + 1e-9, (120, -14), (500, -3), (950, 0), (2000, -9), (6000, -30), (12000, -60))[:len(t)]
        base = rng.uniform(52, 88)
        turn = TAU * np.cumsum(base * (1 - speed * (speed * t / away) / 340)) / RATE
        engine = sum(np.sin(k * turn + rng.uniform(0, TAU)) / k ** 0.9 for k in range(1, 8))
        put(out, i * seconds / 13 + rng.uniform(-0.7, 0.7), (tyres * 0.085 + engine * 0.03) * near)
    return room(rng, out, 0.6, 0.35, 2200)


def travellers():
    """People who talk, all at the same time. No words: only the tones and the rhythm of speech."""
    rng, seconds = dice('travellers'), 16.0
    out = np.zeros(int(seconds * RATE))
    vowels = ((730, 1190, 2500), (530, 1840, 2480), (390, 1990, 2550), (570, 840, 2410), (300, 870, 2240), (640, 1300, 2450))
    for person in range(15):
        pitch, size, loud = rng.choice((112, 128, 190, 215, 235)) * rng.uniform(0.92, 1.08), rng.uniform(0.95, 1.18), rng.uniform(0.3, 1)
        at, stop = rng.uniform(0, 3), rng.uniform(10, 16)
        while at < stop:
            for _ in range(rng.integers(4, 12)):
                long = rng.uniform(0.09, 0.22)
                t = np.arange(int(long * RATE)) / RATE
                p = pitch * rng.uniform(0.9, 1.15) * (1 - 0.12 * t / long)
                turn = TAU * np.cumsum(p) / RATE
                a, b = vowels[rng.integers(6)], vowels[rng.integers(6)]
                mix = t / long
                grain = np.zeros(len(t))
                for k in range(1, int(3200 / pitch)):
                    f = k * p
                    grain += np.sin(k * turn) / k ** 0.8 * sum(g / (1 + ((f - size * (x * (1 - mix) + y * mix)) / w) ** 2) for x, y, w, g in zip(a, b, (75, 100, 150), (1, 0.55, 0.25)))
                put(out, at, grain * np.sin(np.pi * mix) ** 0.7, 0.10 * loud * rng.uniform(0.6, 1))
                if rng.random() < 0.3: put(out, at - 0.05, noise(rng, 0.06, (1500, -20), (3500, 0), (6000, -4), (10000, -30)) * np.hanning(2880), 0.012 * loud)
                at += long * rng.uniform(0.85, 1.25)
            at += rng.uniform(0.3, 1.8)
    out += noise(rng, seconds, (80, -10), (250, 0), (900, -10), (4000, -36)) * 0.006
    return shaped(room(rng, out, 0.8, 0.9, 2600), (90, -20), (200, 0), (2500, 0), (6000, -10), (12000, -30))


def churchbell():
    """One stroke. The game strikes as often as the hour asks."""
    rng, f = dice('churchbell'), 294
    modes = [(0.5, 0.5, 3.2), (1.0, 0.8, 2.3), (1.19, 0.65, 1.7), (1.5, 0.3, 1.2), (2.0, 0.75, 1.3), (2.52, 0.25, 0.7), (2.67, 0.2, 0.6), (3.01, 0.3, 0.55), (4.12, 0.2, 0.35), (5.43, 0.12, 0.2), (6.8, 0.07, 0.12)]
    pairs = [(f * r * (1 + s * 0.0007), a / 2, d) for r, a, d in modes for s in (-1, 1)]  # Each a little double: so it beats.
    out = struck(6.5, pairs, 0.002)
    t = np.arange(len(out)) / RATE
    return room(rng, out * np.minimum(1, (6.5 - t) / 2), 0.9, 0.18, 3000, False)[:int(7.5 * RATE)]


# ---------------------------------------------------------------- A wood

def whisper(rng, points):
    """A whistled tone. Points: (second, hertz, loudness)."""
    at, f, a = (np.array(x, float) for x in zip(*points))
    t = np.arange(int(at[-1] * RATE)) / RATE
    turn = TAU * np.cumsum(np.interp(t, at, f)) / RATE
    return (np.sin(turn) + 0.09 * np.sin(2 * turn)) * np.interp(t, at, a)


def birds():
    """Five kinds of birds with songs of their own, each from its own distance."""
    rng, seconds = dice('birds'), 30.0
    near, far = np.zeros(int(seconds * RATE)), np.zeros(int(seconds * RATE))

    def singer(times, song, loud, close):
        for at in times: put(near if close else far, at + rng.uniform(-0.5, 0.5), song(), loud * rng.uniform(0.75, 1))

    def join(notes):
        out = np.zeros(int((max(at + len(g) / RATE for at, g in notes) + 0.01) * RATE))
        for at, g in notes: out[int(at * RATE):int(at * RATE) + len(g)] += g
        return out

    def two():  # High, low, high, low.
        return join([(i * 0.36 + j * 0.17, whisper(rng, [(0, f * 1.03, 0), (0.015, f, 1), (0.09, f * 0.985, 0.8), (0.13, f * 0.97, 0)])) for i in range(rng.integers(3, 6)) for j, f in enumerate((4650, 3550))])

    def fall():  # A trill that comes down, and a turn at its end.
        notes, at, f, step = [], 0, 5600, 0.15
        for _ in range(13):
            notes.append((at, whisper(rng, [(0, f * 1.18, 0), (0.012, f * 1.1, 1), (step * 0.45, f * 0.86, 0.7), (step * 0.62, f * 0.8, 0)])))
            at += step; step *= 0.945; f *= 0.957
        return join(notes + [(at + 0.02, whisper(rng, [(0, 3100, 0), (0.04, 4700, 1), (0.13, 4300, 0.9), (0.24, 2900, 0)]))])

    def flute():  # Slow and low, never the same.
        notes, at = [], 0
        for _ in range(rng.integers(4, 7)):
            f, g, long = rng.choice((1720, 1930, 2170, 2440, 2580)), rng.choice((1720, 1930, 2170, 2440)), rng.uniform(0.13, 0.32)
            notes.append((at, whisper(rng, [(0, f * 0.97, 0), (0.03, f, 1), (long * 0.6, (f + g) / 2, 0.95), (long, g, 0)])))
            at += long * rng.uniform(1.0, 1.4)
        return join(notes + [(at, whisper(rng, [(i * 0.012, 5200 + 900 * (i % 2), 0.22 * min(1, i, 14 - i)) for i in range(15)]))])

    def coo():
        return join([(at, whisper(rng, [(0, 455, 0), (0.06, f, 1), (long * 0.7, f, 0.9), (long, 440, 0)])) for at, long, f in ((0, 0.24, 480), (0.34, 0.5, 540), (0.92, 0.3, 495), (1.36, 0.22, 480), (1.66, 0.26, 475))])

    def chip():
        return join([(i * 0.115, whisper(rng, [(0, 6900, 0), (0.008, 6300, 1), (0.034, 4500, 0.5), (0.045, 4300, 0)])) for i in range(rng.integers(2, 6))])

    singer((1.5, 9.5, 17, 25), two, 0.11, True)
    singer((5, 14, 22.5), fall, 0.10, True)
    singer((3, 7.5, 12, 19.5, 27), flute, 0.13, False)
    singer((10.5, 23.5), coo, 0.055, False)
    singer((0.5, 4, 8, 11.5, 16, 20.5, 26, 28.5), chip, 0.05, False)
    singer((6.5, 18.5, 28), two, 0.035, False)
    leaves = noise(rng, seconds, (200, -30), (900, -10), (2600, 0), (5200, -4), (10000, -20), (16000, -45)) * slow(rng, seconds, 0.35, 0.3, 1) * 0.011
    return room(rng, near, 0.7, 0.35, 5000) + room(rng, far, 1.3, 1.3, 3800) + leaves


def wind():
    """Between the trees and over the hills."""
    rng, seconds = dice('wind'), 24.0
    gust = slow(rng, seconds, 0.3, 0.25, 1)
    out = noise(rng, seconds, (40, -8), (120, 0), (350, -6), (900, -18), (3000, -40)) * gust * 0.10
    out += noise(rng, seconds, (300, -30), (900, -8), (2300, 0), (4500, -6), (9000, -24), (15000, -50)) * gust ** 2.2 * 0.05
    for f, at in ((410, 0), (560, 1), (735, 2)):  # It whistles very softly.
        out += noise(rng, seconds, (f * 0.88, -60), (f, 0), (f * 1.13, -60)) * np.roll(gust, at * 9000) ** 3 * 0.012
    return out


# ---------------------------------------------------------------- Rain, and a button

def rain():
    rng, seconds = dice('rain'), 16.0
    out = noise(rng, seconds, (150, -34), (500, -20), (1500, -9), (4500, 0), (9000, -3), (15000, -14), (20000, -40)) * slow(rng, seconds, 0.5, 0.030, 0.038)
    out += noise(rng, seconds, (60, -20), (180, 0), (450, -8), (1200, -30)) * 0.012
    for _ in range(5200):  # Each drop for itself.
        f, loud = np.exp(rng.uniform(np.log(1500), np.log(8500))), min(6, rng.lognormal(0, 0.85))
        d = 6 / f + rng.uniform(0.0005, 0.002)
        put(out, rng.uniform(0, seconds), struck(d * 5 + 0.006, [(f, 1, d), (f * 1.73, 0.4, d * 0.6)], 0.0003), 0.011 * loud)
    for _ in range(130):  # Into a puddle: its tone goes up.
        f, long = rng.uniform(650, 1500), rng.uniform(0.03, 0.06)
        put(out, rng.uniform(0, seconds), whisper(rng, [(0, f, 0), (0.003, f, 1), (long * 0.6, f * 1.3, 0.35), (long, f * 1.6, 0)]), rng.uniform(0.01, 0.045))
    return room(rng, out, 0.3, 0.12, 6000)


def click():
    """A small piece of wood on another."""
    return struck(0.09, [(920, 0.55, 0.009), (1480, 0.8, 0.007), (2650, 0.4, 0.004), (4300, 0.18, 0.002)], 0.0005)


LOOPS = {'steam': steam, 'wheels': wheels, 'motor': motor, 'traffic': traffic, 'travellers': travellers, 'birds': birds, 'wind': wind, 'rain': rain}
ONCE = {'whistle': whistle, 'churchbell': churchbell, 'click': click}
LOUD = {'steam': -21, 'wheels': -21, 'motor': -20, 'traffic': -23, 'travellers': -24, 'birds': -27, 'wind': -24, 'rain': -24}  # Decibels on average. The rest: the loudest moment at -3.


def finished(name, x):
    x = x - (np.mean(x) if name in LOOPS else 0)
    x = x * 10 ** (LOUD[name] / 20) / np.sqrt(np.mean(x * x)) if name in LOOPS else x / np.max(np.abs(x)) * 0.7
    if name not in LOOPS: x = x * np.minimum(1, np.arange(len(x), 0, -1) / (0.01 * RATE))
    most = np.max(np.abs(x))
    return x if most <= 0.89 else 0.89 * np.tanh(x / 0.89) / np.tanh(most / 0.89)


def save(path, x):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), 'wb') as f:
        f.setnchannels(1 if x.ndim == 1 else 2); f.setsampwidth(2); f.setframerate(RATE)
        f.writeframes((np.clip(x, -1, 1) * 32767).round().astype('<i2').tobytes())


# ---------------------------------------------------------------- To listen to

def play(x, speed, loud, again=True):
    """As the game does: at another speed and loudness at each moment."""
    at = np.cumsum(speed) - speed[0]
    n = len(x)
    if again: i = np.floor(at).astype(int); y = x[i % n] * (1 - at % 1) + x[(i + 1) % n] * (at % 1)
    else: y = np.interp(at, np.arange(n), x, right=0)
    return y * loud


def scenes(p):
    def time(seconds): return np.arange(int(seconds * RATE)) / RATE
    def sides(x, where):  # From -1, left, to 1, right.
        angle = (np.clip(where, -1, 1) + 1) * np.pi / 4
        return np.stack([x * np.cos(angle), x * np.sin(angle)], 1)
    def wide(x, n): x = np.resize(x, n); return np.stack([x, np.roll(x, 7919)], 1) * 0.7
    def dull(x, near):  # What is far has lost its high tones.
        y, a = np.copy(x), shaped(x, (300, 0), (1500, -9), (6000, -30))
        return y * near + a * (1 - near)

    t = time(24); along = (t - 11) * 13; away = np.sqrt(28 ** 2 + along ** 2)
    pitch, near = 1 - 13 * along / away / 340, np.clip(30 / away, 0, 1)
    train = dull(play(p['steam'], pitch * 1.25, near ** 0.9), near) + dull(play(p['wheels'], pitch * 1.1, near ** 1.2 * 1.1), near)
    call = np.zeros(len(t)); w = p['whistle'] * 0.35; call[int(3.5 * RATE):int(3.5 * RATE) + len(w)] = w
    out = {'1-train': sides(train + call, along / 90) + wide(p['birds'], len(t)) * 0.35}

    t = time(20); v = np.interp(t, [0, 5, 7.5, 11, 13, 17, 20], [11, 9, 0, 0, 4, 11, 13]); gas = np.interp(t, [0, 4.5, 5, 11, 11.6, 14.4, 14.7, 15.2, 20], [0.5, 0.45, 0.15, 0.15, 1, 1, 0.3, 1, 0.8])
    turns = np.interp(t, [0, 5, 7.3, 11, 11.6, 14.4, 14.9, 17.5, 20], [2.2, 1.9, 1, 1, 1.5, 2.9, 1.9, 2.8, 3.0]); where = np.cumsum(v) / RATE; where -= where[int(9 * RATE)]
    away = np.sqrt(9 ** 2 + where ** 2); near = np.clip(9 / away, 0, 1)
    out['2-bus'] = sides(dull(play(p['motor'], turns, near ** 0.9 * (0.45 + 0.75 * gas)), near), where / 30) + wide(p['traffic'], len(t)) * 0.3

    t = time(24); n = len(t); town = wide(p['traffic'], n) + wide(p['travellers'], n) * 0.6
    for i in range(3): b = p['churchbell'] * 0.22; at = int((6 + i * 2.6) * RATE); town[at:at + len(b)] += sides(b, 0.45)
    out['3-town'] = town
    n = len(time(30)); out['4-wood'] = wide(p['birds'], n) * 1.3 + wide(p['wind'], n) * 0.35
    n = len(time(16)); out['5-rain'] = wide(p['rain'], n) * 1.2
    clicks = np.zeros(int(3 * RATE))
    for at in (0.3, 0.9, 1.5, 1.7, 2.3): i = int(at * RATE); clicks[i:i + len(p['click'])] += p['click'] * 0.7
    out['6-click'] = sides(clicks, 0)
    for name, x in out.items():
        i = np.arange(len(x)) / RATE
        x = x * (np.minimum(1, np.minimum(i / 0.8, (len(x) / RATE - i) / 1.5))[:, None] if name != '6-click' else 1)
        out[name] = x * (0.8 / np.max(np.abs(x)) if name != '6-click' else 1)
    return out


if __name__ == '__main__':
    out = Path(sys.argv[1])
    pack = {name: finished(name, make()) for name, make in {**LOOPS, **ONCE}.items()}
    for name, x in pack.items(): save(out / 'pack' / f'{name}.wav', x)
    if '--listen' in sys.argv:
        for name, x in scenes(pack).items(): save(out / 'listen' / f'{name}.wav', x)
