#!/usr/bin/env python3
"""Cuts the sounds that may be in the game, but not in a public repository. Never commit what it writes.

    python3 licensed.py SOURCES OUT              OUT/<name>.ogg: copy them to Sound/licensed
    python3 licensed.py SOURCES OUT --listen     also OUT/listen.wav: how the game plays them

SOURCES holds three recordings of "Free City & Nature Sounds" by Gregor Quendel (fab.com), as mono files with these names:
    mall     WAV_Crowd_Mall_ambience, from 2 s
    leaves   WAV_Wind_Autumn_wind_with_leaves_rustling, from 4 s
    bridge   WAV_City_Ambience_Traffic_Bridge_Tram_train_cars_pedestrians, from 175 s
Needs numpy and ffmpeg."""
import subprocess, sys
from pathlib import Path
import numpy as np
from make_sounds import save
from recordings import calm, looped
from tools import *

# Name: file, from, seconds, its lowest tone, loudness in decibels, whether it is evened out. The quietest and most even parts, without steps, bells or engines close by.
CUTS = {'travellers2': ('mall', 1, 36, 110, -23, True), 'town': ('bridge', 46, 40, 70, -26, True), 'town2': ('bridge', 93, 40, 60, -29, True), 'woods': ('leaves', 13, 28, 160, -26, False)}


def load(folder, name):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(Path(folder) / f'{name}.flac'), '-ac', '1', '-ar', str(RATE), '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    return np.frombuffer(raw, '<f4').astype(float)


def cut(folder, name, at, long, low, loud, even):
    x = shaped(load(folder, name)[int(at * RATE):int((at + long) * RATE)], (low * 0.4, -40), (low * 0.75, -8), (low, 0), (11000, 0), (17000, -15))
    x = looped(calm(x, 1.5) if even else x, 1.5)
    x = x * 10 ** (loud / 20) / np.sqrt(np.mean(x * x))
    return 0.89 * np.tanh(x / 0.89)


if __name__ == '__main__':
    folder, out = sys.argv[1], Path(sys.argv[2])
    pack = {name: cut(folder, *what) for name, what in CUTS.items()}
    for name, x in pack.items():
        save(out / f'{name}.wav', x)
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', str(out / f'{name}.wav'), '-c:a', 'libvorbis', '-q:a', '4', str(out / f'{name}.ogg')], check=True)
        (out / f'{name}.wav').unlink()
    if '--listen' in sys.argv:
        def old(name):
            raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(next(p for p in (Path(__file__).parent / 'recorded' / f'{name}.ogg', Path(__file__).parent / 'calculated' / f'{name}.ogg') if p.exists())), '-ac', '1', '-ar', str(RATE), '-f', 'f32le', '-'], capture_output=True, check=True).stdout
            return np.frombuffer(raw, '<f4').astype(float)
        def wide(x, seconds): x = np.resize(x, int(seconds * RATE)); return np.stack([x, np.roll(x, 7919)], 1) * 0.7
        def fade(x): i = np.arange(len(x)) / RATE; return x * np.minimum(1, np.minimum(i, len(x) / RATE - i))[:, None]
        t = np.linspace(0, 1, int(16 * RATE))[:, None]; more = np.clip((t - 0.3) / 0.4, 0, 1); more = more * more * (3 - 2 * more)
        scenes = [wide(old('travellers'), 16) * (0.35 + 0.4 * t) * (1 - more) + wide(pack['travellers2'], 16) * (0.35 + 0.4 * t) * more,
                  wide(pack['town'], 14) + wide(old('traffic'), 14) * 0.35, wide(pack['town2'], 12) + wide(old('crickets'), 12) * 0.15, wide(pack['woods'], 14) + wide(old('birds'), 14) * 0.5]
        x = np.concatenate([fade(s) * 0.09 / np.sqrt(np.mean(s ** 2)) for s in scenes])
        save(out / 'listen.wav', x * min(1, 0.9 / np.max(np.abs(x))))
