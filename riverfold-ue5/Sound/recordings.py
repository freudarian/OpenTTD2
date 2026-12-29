#!/usr/bin/env python3
"""Cuts real recordings into the sounds of the game, and writes who made them.

    python3 recordings.py SOURCES OUT            OUT/pack/<name>.wav and OUT/CREDITS.md
    python3 recordings.py SOURCES OUT --listen   also OUT/listen/<scene>.wav: how the game plays them

SOURCES holds <number>.mp3, the preview of that sound on Freesound. Only CC0 and CC BY: files that may be passed on. Needs numpy and ffmpeg."""
import subprocess, sys
from pathlib import Path
import numpy as np
from make_sounds import dull_of, save
from tools import *

CC0, BY3, BY4 = 'CC0 1.0', 'CC BY 3.0', 'CC BY 4.0'
LICENSES = {CC0: 'https://creativecommons.org/publicdomain/zero/1.0/', BY3: 'https://creativecommons.org/licenses/by/3.0/', BY4: 'https://creativecommons.org/licenses/by/4.0/'}
# Number: title, author, license as its own page showed it on 2026-12-29.
SOURCES = {
    54909: ('Bus Motor/Engine Sound Loop', 'qubodup', CC0),
    637514: ('engine big truck diesel combine steady or idle.flac', 'kyles', CC0),
    327925: ('Old car, start attempts with a crank, start, idling, motor shut down, Buick, a 1929 model', 'YleArkisto', BY4),
    99637: ('trolley car ride.wav', 'Tomlija', BY3),
    709740: ('tram12', 'wowaka', CC0),
    343424: ('Car passing by.wav', 'dankri2', CC0),
    176215: ('TRANSPORTATION CAR PASS BY 01.wav', 'sengjinn', CC0),
    244407: ('Car passing by.wav', '961_Studios', CC0),
}
# Name: number, first second, seconds. An engine becomes a loop.
ENGINES = {'motor': (54909, 0.8, 9.0), 'motor2': (637514, 7.5, 9.0), 'motor3': (327925, 119.5, 8.0), 'tram': (99637, 72.5, 14.0), 'tram2': (709740, 0.4, 5.2)}
PASSES = [(343424, 9.0, 13.0), (176215, 1.0, 11.5), (244407, 0.1, 7.0)]  # The seconds in which a car comes and goes.


def load(folder, number):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(Path(folder) / f'{number}.mp3'), '-ac', '1', '-ar', str(RATE), '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    return np.frombuffer(raw, '<f4').astype(float)


def calm(x, seconds=0.8):
    """Takes slow changes of loudness away, so that nobody hears a loop come round."""
    n = int(seconds * RATE)
    power = np.convolve(np.pad(x * x, n, mode='reflect'), np.hanning(2 * n + 1) / n, 'same')[n:-n]
    return x * np.clip(np.sqrt(np.mean(x * x) / np.maximum(power, 1e-9)), 0.4, 2.5)


def looped(x, fade=0.6):
    """The end runs into the beginning, where both are most alike."""
    n, reach = int(fade * RATE), int(0.25 * RATE)
    head = x[:n]
    best = max(range(0, reach, 6), key=lambda k: float(head[::6] @ x[len(x) - n - k:len(x) - k][::6]))
    x = x[:len(x) - best]
    t = np.linspace(0, np.pi / 2, n)
    alike = np.clip(np.corrcoef(head, x[-n:])[0, 1], 0, 1)
    a, b = np.sin(t), np.cos(t)
    even = np.sqrt(a * a + b * b + 2 * alike * a * b)
    out = x[:-n].copy()
    out[:n] = (head * a + x[-n:] * b) / even
    return out


def engine(folder, number, at, long):
    x = load(folder, number)[int(at * RATE):int((at + long) * RATE)]
    return looped(calm(shaped(x, (20, -40), (45, -6), (70, 0), (9000, 0), (15000, -12))))


def traffic(folder):
    """Cars that pass one after the other, some of them further away."""
    rng, out = dice('recorded traffic'), np.zeros(int(36 * RATE))
    for i in range(11):
        number, at, long = PASSES[i % 3]
        x = load(folder, number)[int(at * RATE):int((at + long) * RATE)]
        t = np.linspace(0, 1, len(x))
        x = x / np.sqrt(np.mean(x * x)) * np.minimum(1, np.minimum(t, 1 - t) * 5) ** 1.5
        rate, far = rng.uniform(0.9, 1.08), rng.uniform(0, 1)
        x = np.interp(np.arange(0, len(x) - 1, rate), np.arange(len(x)), x)
        put(out, i * 36 / 11 + rng.uniform(-0.8, 0.8), x * (1 - far) + dull_of(x) * far, 1 - 0.65 * far)
    return out


def tyres(folder):
    """The loudest moment of a passing car, made longer from many short pieces: rubber on asphalt."""
    rng, x = dice('tyres'), load(folder, 343424)
    middle = int(np.argmax(np.convolve(x * x, np.ones(4800), 'same')))
    x = calm(x[middle - int(0.9 * RATE):middle + int(0.9 * RATE)], 0.2)
    out, n = np.zeros(int(8 * RATE)), int(0.5 * RATE)
    for i in range(64): at = rng.integers(0, len(x) - n); put(out, i / 8, x[at:at + n] * np.hanning(n))
    return out


def credits(path, used):
    lines = ['# Recordings by others', '', 'Changed for the game: cut, made even in loudness, turned into loops, and mixed. Those under CC BY must be named in the credits of the game.', '', '| Used for | Title | Author | License | Link |', '|---|---|---|---|---|']
    for number, names in used.items():
        title, author, license_ = SOURCES[number]
        lines.append(f'| {", ".join(names)} | {title} | {author} | [{license_}]({LICENSES[license_]}) | https://freesound.org/s/{number}/ |')
    path.write_text('\n'.join(lines) + '\n')


if __name__ == '__main__':
    folder, out = sys.argv[1], Path(sys.argv[2])
    pack = {name: engine(folder, *what) for name, what in ENGINES.items()}
    pack['traffic'], pack['tyres'] = traffic(folder), tyres(folder)
    for name, x in pack.items():
        x = x * 10 ** (-21 / 20) / np.sqrt(np.mean(x * x))
        most = np.max(np.abs(x))
        pack[name] = x if most < 0.89 else 0.89 * np.tanh(x / 0.89) / np.tanh(most / 0.89)
        save(out / 'pack' / f'{name}.wav', pack[name])
    used = {}
    for name, what in ENGINES.items(): used.setdefault(what[0], []).append(name)
    for number, _, _ in PASSES: used.setdefault(number, []).append('traffic')
    used[343424].append('tyres')
    credits(out / 'CREDITS.md', used)
    if '--listen' in sys.argv:
        def stop_and_go(name, top, far=9, rolling=0.55):
            """It comes, stops, and drives away. The pitch of the engine never goes above 1.45."""
            t = np.arange(20 * RATE) / RATE
            v = np.interp(t, [0, 4, 7, 11, 16, 20], [1, 0.85, 0, 0, 0.8, 1]) * top
            gears = np.interp(t, [0, 4, 7, 11, 11.5, 13.3, 13.7, 15.8, 16.2, 20], [1.25, 1.15, 1, 1, 1.12, 1.42, 1.18, 1.42, 1.2, 1.4]) if name[0] == 'm' else 0.92 + 0.3 * v / top
            gas = np.interp(t, [0, 4, 5, 11, 11.6, 16, 20], [0.8, 0.5, 0.35, 0.4, 1, 1, 0.85])
            if name[0] == 't': gas = np.interp(v / top, [0, 0.1, 1], [0.12, 0.6, 1])
            where = np.cumsum(v) / RATE; where -= where[9 * RATE]
            away = np.sqrt(far ** 2 + where ** 2); near = np.clip(far / away, 0, 1) ** 0.9
            def go(x, speed): at = np.cumsum(np.ones(len(t)) * speed); i = at.astype(int); return x[i % len(x)] * (1 - at % 1) + x[(i + 1) % len(x)] * (at % 1)
            x = go(pack[name], gears) * gas + go(pack['tyres'], 0.9 + 0.2 * v / top) * rolling * (v / top) ** 1.4
            x = (x * near + dull_of(x) * (1 - near)) * near
            side = (np.clip(where / 40, -1, 1) + 1) * np.pi / 4
            x = np.stack([x * np.cos(side), x * np.sin(side)], 1) * np.minimum(1, np.minimum(t / 0.8, (20 - t) / 1.2))[:, None]
            return x * 0.75 / np.max(np.abs(x))
        for scene, what in {'road-1-bus': ('motor', 11), 'road-2-truck': ('motor2', 11), 'road-3-vehicle-from-1929': ('motor3', 8), 'road-4-old-tram': ('tram', 9), 'road-5-new-tram': ('tram2', 12)}.items():
            save(out / 'listen' / f'{scene}.wav', stop_and_go(*what, rolling=0.0 if what[0][0] == 't' else 0.5))
        x = pack['traffic'][:30 * RATE]; x = np.stack([x, np.roll(pack['traffic'], 9 * RATE)[:30 * RATE]], 1); i = np.arange(len(x)) / RATE
        x = x * np.minimum(1, np.minimum(i, (30 - i)))[:, None]
        save(out / 'listen' / 'road-6-cars.wav', x * 0.75 / np.max(np.abs(x)))
