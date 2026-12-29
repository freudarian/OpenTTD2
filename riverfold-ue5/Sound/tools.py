"""What all sounds are made of: noise, struck things, whistled tones and echoes. Everything goes around, for loops."""
import zlib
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


def tone(seconds, hertz, loud=1.0, start=0.0):
    """A steady tone that fits into its loop a whole number of times."""
    t = np.arange(int(seconds * RATE)) / RATE
    return loud * np.sin(TAU * round(hertz * seconds) / seconds * t + start)


def ring(rng, seconds, hertz, width=0.004):
    """A tone that is a little alive: very narrow noise. It goes around."""
    return noise(rng, seconds, (hertz * (1 - width * 4), -60), (hertz * (1 - width), 0), (hertz * (1 + width), 0), (hertz * (1 + width * 4), -60))


def burst(rng, seconds, *points, attack=0.004, fade=0.1):
    """A short noise that dies away."""
    t = np.arange(int(seconds * RATE)) / RATE
    return noise(rng, seconds, *points)[:len(t)] * np.minimum(1, t / attack) * np.exp(-t / fade) * np.minimum(1, (seconds - t) / min(0.02, seconds / 4))


def whisper(rng, points):
    """A whistled tone. Points: (second, hertz, loudness)."""
    at, f, a = (np.array(x, float) for x in zip(*points))
    t = np.arange(int(at[-1] * RATE)) / RATE
    turn = TAU * np.cumsum(np.interp(t, at, f)) / RATE
    return (np.sin(turn) + 0.09 * np.sin(2 * turn)) * np.interp(t, at, a)
