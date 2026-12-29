"""Makes the songs of others ready for the game: silence at both ends off, equally loud, saved as Ogg Vorbis.

    python3 make_music.py FOLDER_WITH_THE_ORIGINALS

Needs ffmpeg. The originals are named in SONGS, with the place where they come from. Credits: CREDITS.md.
"""
import os, re, subprocess, sys

LOUDNESS = -18.0   # LUFS (EBU R128), over the whole song. Below the sounds of the game, with room for peaks.
PEAK = 0.84        # -1.5 dB. Softly limited above this.
SHAW = "https://archive.org/download/Audionautix_Acoustic-9870/"
MACLEOD = "https://archive.org/download/KevinMacLeod_2019-04_Discography/Kevin MacLeod/"
SONGS = {  # File in the game: (original, where it comes from).
    "one-fine-day": ("js_ONE_FINE_DAY.mp3", SHAW + "Jason_Shaw_-_ONE_FINE_DAY.mp3"),
    "twelve-mornings": ("js_12_MORNINGS.mp3", SHAW + "Jason_Shaw_-_12_MORNINGS.mp3"),
    "porch-swing-days": ("km_Porch_Swing_Days.mp3", MACLEOD + "Reunited/Kevin MacLeod - 14 - Porch Swing Days.mp3"),
    "backbay-lounge": ("km_Backbay_Lounge.mp3", MACLEOD + "Teh Jazzes/Kevin MacLeod - 01 - Backbay Lounge.mp3"),
    "george-street-shuffle": ("km_George_Street_Shuffle.mp3", MACLEOD + "Disco Ultralounge/Kevin MacLeod - 11 - George Street Shuffle.mp3"),
    "laid-back-guitars": ("km_Laid_Back_Guitars.mp3", MACLEOD + "Latinesque/Kevin MacLeod - 09 - Laid Back Guitars.mp3"),
    "meditation-impromptu": ("km_Meditation_Impromptu_01.mp3", MACLEOD + "Calming/Kevin MacLeod - 12 - Meditation Impromptu 01.mp3"),
}


def loudness(path, chain="anull"):
    said = subprocess.run(["ffmpeg", "-nostats", "-i", path, "-af", chain + ",ebur128=peak=true", "-f", "null", "-"], capture_output=True, text=True).stderr
    return float(re.findall(r"I:\s+(-?[\d.]+) LUFS", said)[-1]), float(re.findall(r"Peak:\s+(-?[\d.]+) dBFS", said)[-1])


def main():
    source, target = sys.argv[1], os.path.join(os.path.dirname(os.path.abspath(__file__)), "music")
    os.makedirs(target, exist_ok=True)
    cut = "silenceremove=start_periods=1:start_threshold=-60dB:start_silence=0.05"
    trim = f"aresample=44100,{cut},areverse,{cut},areverse"
    for name, (original, _) in SONGS.items():
        path, out = os.path.join(source, original), os.path.join(target, name + ".ogg")
        gain = LOUDNESS - loudness(path, trim)[0]
        for _ in range(3):  # The limiter takes a little away, so once more with what is missing.
            chain = f"{trim},volume={gain:.2f}dB,alimiter=limit={PEAK}:level=disabled:attack=5:release=120"
            now, peak = loudness(path, chain)
            if abs(now - LOUDNESS) < 0.1:
                break
            gain += LOUDNESS - now
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", path, "-map", "a:0", "-map_metadata", "-1", "-af", chain, "-ac", "2", "-c:a", "libvorbis", "-q:a", "4", out], check=True)
        now, peak = loudness(out)
        print(f"{name}: gain {gain:+.1f} dB, {now:.1f} LUFS, peak {peak:.1f} dB, {os.path.getsize(out) / 1e6:.1f} MB")


main()
