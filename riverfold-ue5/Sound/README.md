# Sounds of Riverfold

`make_sounds.py` calculates them. There are no recordings and no files of others in it, so nothing here needs a license of somebody else or a credit. Each run gives the same files.

    python3 make_sounds.py OUT            # OUT/pack/<name>.wav, for the game: 48 kHz, mono, 16 bits
    python3 make_sounds.py OUT --listen   # also OUT/listen, stereo: scenes to judge them by

The names are those of `SpecOf(sound).name` in `Sim/include/rv/sound.h`. Loops have no seam; let the engine repeat them.

| File | What | Kind | Source |
|---|---|---|---|
| steam | four beats for each turn of the wheels, 4 in a second at speed 1 | loop, 4 s | own code |
| wheels | rolling, and joints in the rail, one in a second at speed 1 | loop, 4 s | own code |
| whistle | a chord of three pipes, short and long | once | own code |
| motor | six cylinders, slowly turning at speed 1; up to speed 3 on the road | loop, 4 s | own code |
| traffic | cars that pass in streets nearby | loop, 24 s | own code |
| travellers | people who talk, without words | loop, 16 s | own code |
| churchbell | one stroke | once | own code |
| birds | five kinds with songs of their own, and leaves | loop, 30 s | own code |
| wind | between trees and over hills | loop, 24 s | own code |
| rain | drops, and some in a puddle | loop, 16 s | own code |
| click | a small piece of wood on another | once | own code |

**The rest**, all from own code as well: `engines.py` (all other vehicles, squeals, the bell of a level crossing), `places.py` (works, farms, harbours, markets), `nature.py` (insects, jungle, water, storm, fire) and `events.py` (whistles, horns, money, accidents, building). `first.py` holds the first eleven, that Joris has heard and liked. `tools.py` is what they are made of.

**Several kinds of one sound** have a number: `motor` is a bus, `motor2` a truck, `motor3` a vehicle from before 1945. `FileOf(sound, timbre)` in the rules gives the name, `Timbre::pitch` the tone of this very vehicle, and `Timbre::start` where in its loop it begins. To add a kind: another function here, a higher number in `SpecOf`, and a rule in `TimbreOf`.

A file from somebody else must be CC0 or CC BY, and gets a line here with its maker, its address and its license. There are none now. Music does not exist yet.
