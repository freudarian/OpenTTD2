#!/usr/bin/env python3
"""Makes the sounds of Riverfold from nothing but arithmetic: no recordings, so there is nobody else's license on them.

    python3 make_sounds.py OUT            the files of the game: OUT/pack/<name>.wav, 48 kHz, mono, 16 bits
    python3 make_sounds.py OUT --listen   also OUT/listen/<scene>.wav, stereo: how they sound together in the game

The names are those of SpecOf(sound).name in Sim/include/rv/sound.h. What goes on is a loop without a seam: everything
is placed on a circle, so that the end runs into the beginning. Needs numpy only."""
import sys, wave
from pathlib import Path
import numpy as np
import engines, events, first, nature, places
from tools import *

LOOPS = {**{f.__name__: f for f in (first.steam, first.wheels, first.motor, first.traffic, first.travellers, first.birds, first.wind, first.rain)}, **engines.LOOPS, **places.LOOPS, **nature.LOOPS}
ONCE = {**{f.__name__: f for f in (first.whistle, first.churchbell, first.click)}, **events.ONCE}
LOUD = {'steam': -21, 'wheels': -21, 'motor': -20, 'traffic': -23, 'travellers': -24, 'birds': -27, 'wind': -24, 'rain': -24,  # Decibels on average. The rest: the loudest moment at -3.
        'crickets': -29, 'jungle': -26, 'river': -25, 'waves': -23, 'storm': -21, 'animals': -26, 'toys': -25, 'harbour': -24, 'market': -23, 'squeal': -24, 'crossing': -24, 'jet': -19, 'jet2': -19, 'hovercraft': -20}
OTHER = -22


def finished(name, x):
    x = x - (np.mean(x) if name in LOOPS else 0)
    x = x * 10 ** (LOUD.get(name, OTHER) / 20) / np.sqrt(np.mean(x * x)) if name in LOOPS else x / np.max(np.abs(x)) * 0.7
    if name not in LOOPS:
        x = x[:np.flatnonzero(np.abs(x) > 0.0012)[-1] + 1]  # Nothing more to hear after that.
        x = x * np.minimum(1, np.arange(len(x), 0, -1) / (0.01 * RATE))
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


def dull_of(x):
    """What is far has lost its high tones."""
    return shaped(x, (300, 0), (1500, -9), (6000, -30))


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
    place = lambda x, seconds, at, loud, where: (lambda y: (put(y, at, x, loud), sides(y, where))[1])(np.zeros(int(seconds * RATE)))
    def pass_by(names, seconds, middle, speed, far, turn, extra=()):
        t = time(seconds); along = (t - middle) * speed; away = np.sqrt(far ** 2 + along ** 2); near = np.clip(far / away, 0, 1)
        x = sum(dull(play(p[n], (1 - speed * along / away / 340) * k, near ** 0.9 * a), near) for n, k, a in names)
        return sides(x, along / (far * 3)) + sum(place(p[n], seconds, at, a, w) for n, at, a, w in extra)
    def after(*parts):  # One after the other.
        out = []
        for x in parts: i = np.arange(len(x)) / RATE; out.append(x * np.minimum(1, np.minimum(i / 0.5, (len(x) / RATE - i) / 0.7))[:, None] * 0.12 / np.sqrt(np.mean(x ** 2)))
        return np.concatenate(out)
    out['7-more-trains'] = after(*(pass_by([(e, k, 1), ('wheels', w, 0.8)], 9, 4.5, v, 25, 0, [(c, 1.5, 0.3, -0.7)]) for e, k, w, v, c in (('steam2', 1.1, 0.9, 11, 'whistle2'), ('diesel', 1.6, 1.2, 17, 'horn'), ('diesel2', 1.5, 1.5, 24, 'horn'), ('electric', 1.7, 1.2, 18, 'horn2'), ('electric2', 1.8, 1.8, 30, 'horn2'))))
    out['8-more-road'] = after(*(pass_by([(e, k, 1)], 7, 3.5, v, 9, 0) for e, k, v in (('motor3', 1.6, 7), ('motor2', 1.9, 10), ('tram', 1.3, 8), ('tram2', 1.5, 11))))
    out['9-water-and-air'] = after(wide(p['harbour'], 14 * RATE) + pass_by([('steamship', 1, 0.8)], 14, 8, 5, 40, 0, [('shiphorn', 3, 0.35, -0.4)]), wide(p['waves'], 9 * RATE) + pass_by([('motorship2', 1.2, 0.7)], 9, 4, 5, 20, 0),
        *(pass_by([(e, k, 1)], 8, 4, v, f, 0) for e, k, v, f in (('propeller', 1.5, 45, 120), ('propeller2', 1.4, 55, 120), ('jet2', 1.3, 65, 160), ('helicopter', 1.1, 30, 70))))
    out['10-work'] = after(*(wide(p[n], int(s * RATE)) for n, s in (('mine', 8), ('quarry', 8), ('saw', 9), ('mill', 5), ('furnace', 8), ('power', 4), ('pumps', 6), ('workshop', 8), ('toys', 8))))
    out['11-land-and-weather'] = after(wide(p['animals'], 16 * RATE) + wide(p['birds'], 16 * RATE) * 0.5, wide(p['market'], 9 * RATE), wide(p['river'], 7 * RATE), wide(p['crickets'], 8 * RATE), wide(p['jungle'], 14 * RATE), wide(p['storm'], 18 * RATE) + wide(p['rain'], 18 * RATE) * 0.8 + place(p['thunder'], 18, 4, 0.7, 0.3) + place(p['thunder'], 18, 11, 0.4, -0.5))
    said = ['buy', 'sell', 'till', 'laytrack', 'layroad', 'hammer', 'dig', 'splash', 'plant', 'fell', 'demolish', 'applause', 'press', 'warning', 'defect', 'crash', 'fanfare']
    line = np.zeros(int((sum(len(p[n]) for n in said) / RATE + 0.35 * len(said) + 0.2) * RATE)); at = 0.1
    for n in said: put(line, at, p[n], 0.8); at += len(p[n]) / RATE + 0.35
    out['12-building-and-news'] = sides(line, 0)
    for name, x in out.items():
        i = np.arange(len(x)) / RATE
        x = x * (np.minimum(1, np.minimum(i / 0.8, (len(x) / RATE - i) / 1.5))[:, None] if name != '6-click' else 1)
        out[name] = x * (0.8 / np.max(np.abs(x)) if name != '6-click' else 1)
    return out


if __name__ == '__main__':
    out = Path(sys.argv[1])
    pack = {name: finished(name, make()) for name, make in {**LOOPS, **ONCE}.items()}
    for name, x in pack.items(): save(out / 'pack' / f'{name}.wav', x)
    print(len(pack), 'files,', round(sum(len(x) for x in pack.values()) * 2 / 1e6), 'MB')
    if '--listen' in sys.argv:
        for name, x in scenes(pack).items(): save(out / 'listen' / f'{name}.wav', x)
