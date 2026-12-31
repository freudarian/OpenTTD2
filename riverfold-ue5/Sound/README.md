# Sounds of Riverfold

Two kinds of sounds. **Real recordings** by others, 112 files: `recorded/<name>.ogg`, cut by `recordings.py`; who made them is in `CREDITS.md`. **Calculated** by `make_sounds.py`, for the 12 that have no recording: steam, wheels, travellers, churchbell, birds, wind, rain, click (Joris likes these), toys, defect, fanfare and warning.

    python3 make_sounds.py OUT                    # OUT/pack/<name>.wav, all calculated ones: 48 kHz, mono, 16 bits
    python3 recordings.py SOURCES OUT             # the recordings go over them, and OUT/CREDITS.md
    python3 recordings.py SOURCES OUT --listen    # also OUT/listen, stereo: scenes to judge them by

So a recording in `recorded/` always goes before a calculated file with the same name. `SOURCES` holds the previews of Freesound as `<number>.mp3`; they aren't in the repository, only what was cut from them.

**Rules for a new recording:** only CC0 or CC BY, because everybody can download this repository. No "non-commercial", no "share alike", and no libraries that forbid to pass on the file. Read the license on the page of the file itself, add it to `SOURCES` in `recordings.py`, and the script writes the credit.

**Files that may not be passed on** (`licensed/`, git leaves it out): sounds under a licence that allows them in a finished game but not in a public repository, such as Fab's Standard License. They go before the recordings with the same name when the assets are made (`-RvSounds`). Everything works without them; these four are silent then or have an older sound:

| File | Where and when | Without it |
|---|---|---|
| `town`, `town2` | in the streets, as loud as the town is large; the second at night, from about 8 in the evening until 7. `town` also from high above | silent; from above the market |
| `travellers2` | a station with more than about 120 people; below that `travellers` | `travellers` |
| `woods` | among trees, with the wind | silent |

All of them fade between 250 and 1,300 m above the land, as other single sounds do. `licensed.py` cuts them from "Free City & Nature Sounds" by Gregor Quendel; the result lies outside git, in the project files, `riverfold-sounds/fab`: copy the four .ogg files to `Sound/licensed`. The other 43 recordings are not used: rain, streams, thunder and applause are there already, and the park has aircraft in it.

Use recordings without trains, near cars, bells, animals and words that one understands: those have sounds of their own.

The names are those of `SpecOf(sound).name` in `Sim/include/rv/sound.h`. Loops have no seam; let the engine repeat them.

**Several kinds of one sound** have a number: `motor` is a bus, `motor2` a truck, up to `motor8`; all of them stand in Docs/atmosphere.md, "Which vehicle has which sound". `FileOf(sound, timbre)` in the rules gives the name, `Timbre::pitch` the tone of this very vehicle, and `Timbre::start` where in its loop it begins. To add a kind: another line in `recordings.py`, a higher number in `SpecOf`, and a rule in `KindOf`. A sound may have 8 kinds: PlaySounds in RvSound.cpp reads no more ahead.

## Music

`music/*.ogg`: twelve songs by others, all at -18 LUFS. `make_music.py` made the last seven from the originals, which it names; the first five were made in the same way before it existed. `Songs()` in `Sim/include/rv/sound.h` is the list with title, maker, license and length. To add one: only CC0 or CC BY, read on the page of the song itself; a line in `make_music.py`, in `Songs()` and in `CREDITS.md`.

The 24 files that begin with `near_` are animals, small waves, reeds and road works that are heard only close to the camera (`python3 recordings.py SOURCES OUT --only=near_` cuts only these). They are not in the list of sounds of the rules: `Art/include/rvart/nature.h` says who calls and when, `Game/Source/Riverfold/Private/RvNature.cpp` plays them. How loud: SpecOf, LapLoud, ReedsLoud and DigLoud in `Art/src/nature_sound.cpp`.
