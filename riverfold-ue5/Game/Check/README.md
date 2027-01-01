# Looking at code for Unreal without Unreal

**Run `strict.sh` before every hand-over of code that was not built.** It reads all files of the game in about a minute, as strictly as we can: each class of Unreal is only known after its own header, two kinds of numbers don't go into one `FMath::Max`, a text needs its star in `Printf` and `UE_LOG`, and each `UPROPERTY` and `UFUNCTION` is looked at. It also says whether each file of `Sim`, `Art` and `Ui` is in exactly one module. It must find nothing. What is new of Unreal goes into `strict/engine.py`, as Epic's documentation gives it. It does not read `RvPatch.cpp` and the editor module.

It also reads `RvMakeAssetsCommandlet.cpp` of the editor module, and `strict/shaders.py` gives the text of each material to a real shader compiler (`apt-get install glslang-tools`; without it that part is left out). That compiler is not the one of Unreal: a mistake it finds is worth a repair, but only Unreal can say that a material is good.

`mac.sh` does the same with a compiler for a Mac, and builds the rules, the windows, the server and the models with it. See `Docs/mac.md`. `LINUX=1 strict.sh` reads the files of the game as for Linux.

`unreal/` is a small stand-in for the names of Unreal that our own code uses: arrays, maps, vectors, tasks, components. We wrote it ourselves. It is not a part of the game, and no build of Unreal sees this folder.

- `look.sh ../Source/Riverfold/Private/RvNear.cpp` says whether a file compiles. RvNear, RvNearShow, RvHomes and RvLines are clean. For RvWorld and RvTraffic only look at your own lines: it doesn't know everything they use.
- `build.sh librv.a librvart.a` makes a program that takes a real saved game and runs the code that puts the scene together.
  - `scene SAVE 20` lists what there is on the whole map, looks twice at each place (nothing may change the second time), and gives the longest time. `KIND=0` lists places of a kind of `ERvNear`.
  - `scene SAVE 20 X Y HIGH out.bin 80` writes what stands within 80 m of a place. `Art/tools/preview.py out.bin out.png` with a camera makes a picture of it.
  - `STORM=1` first builds what the save lacks: a statue, roundabouts, a toll, a wall, a hall, an entrance and disasters. `FEAST=6` adds a first arrival at station 6. `LINE="-RvFarTowns"` is the command line of the game. `FAR=1` shows the simple shapes only.
  - `COUNT="city 2944 3392;farm -404 3012"` counts what a camera sees at those places from 30, 100, 500 and 3,000 m: parts, pieces, triangles, shadows. `WHO=6` and `AROUND=1` name the pieces. For an older version, copy `count.cpp`, `build.sh` and `unreal/` into its folder, call `CountScene` in its `scene.cpp`, and build with `FLAGS=-DRV_OLD`.
  - `TRADE=80` fills the shops of all towns for 80 per cent, and `GROW=60` gives every industry three more buildings, the last one begun 60 days ago.
  - `CHANGE=300` counts what is sent to the graphics card again after so many steps and after ten roads through woods, as whole kinds and as differences.
  - `BRIDGES=1` lists the signal bridges, and `SIGNALS=1` first builds four tracks with signals. `DOCKS=1` lists the docks.
- In the pictures left and right are swapped, because Unreal counts y to the right.
- `FLAGS="-fsanitize=address,undefined"` finds mistakes with memory.

It can't say how the game looks with its materials, nor how fast it is. It found 3 mistakes in the first code that it saw.

## What stops a package

A cook counts every error and every ensure, also when the editor builds and the game runs in it. `strict/cooks.py` looks for what we know of that: names in `DefaultScalability.ini` that Unreal did not make for quality levels (they need `ECVF_Scalability`), a map, class or model that is not there, and what only the editor has. `strict.sh` runs it, and `dev.sh package` does so before it begins, with Epic's own list of names. Its own list is `LEVELS` in that file.

## Nothing may throw

Unreal builds without exceptions, so a throw ends the game and says nothing. `strict/throws.py` finds the calls that can throw, in the game, the rules, the windows and the models; `strict.sh` runs it. Write in place of them:

| Not | But | When it is not there |
|---|---|---|
| `std::function` | `SafeFunction` (`rv/safe.h`, for the models `rvart/safe.h`) | gives an empty value; `Parallel` does the work one after the other |
| `all.at(key)` | `rv::ItemOf(all, key)` | an empty value; what is written into it is forgotten |
| `text.substr(from, n)` | `rv::Cut(text, from, n)` | an empty text |
| `std::stoi(text)` | `rv::NumberIn(text, none)` | `none` |
| `path.u8string()`, `path(text)` | `TextOfPath`, `NameOfPath`, `PathOfText` (`rv/paths.h`) | false, or empty |
| `std::filesystem` without `std::error_code` | with it | look at the code |

This is a net and no excuse: `rv::Missed()` counts, and every test fails when it is not 0 at the end (`Sim/tests/missed.cpp`). A line that was looked at and is good gets `// throws: no, because ...`.
