# Looking at code for Unreal without Unreal

`unreal/` is a small stand-in for the names of Unreal that our own code uses: arrays, maps, vectors, tasks, components. We wrote it ourselves. It is not a part of the game, and no build of Unreal sees this folder.

- `look.sh ../Source/Riverfold/Private/RvNear.cpp` says whether a file compiles. RvNear, RvNearShow, RvHomes, RvLines and RvPatch are clean. For RvWorld and RvTraffic only look at your own lines: it doesn't know everything they use.
- `build.sh librv.a librvart.a` makes a program that takes a real saved game and runs the code that puts the scene together.
  - `scene SAVE 20` lists what there is on the whole map, looks twice at each place (nothing may change the second time), and gives the longest time. `KIND=0` lists places of a kind of `ERvNear`.
  - `scene SAVE 20 X Y HIGH out.bin 80` writes what stands within 80 m of a place. `Art/tools/preview.py out.bin out.png` with a camera makes a picture of it.
  - `STORM=1` first builds what the save lacks: a statue, roundabouts, a toll, a wall, a hall, an entrance and disasters. `FEAST=6` adds a first arrival at station 6. `LINE="-RvFarTowns"` is the command line of the game. `FAR=1` shows the simple shapes only.
- In the pictures left and right are swapped, because Unreal counts y to the right.
- `FLAGS="-fsanitize=address,undefined"` finds mistakes with memory.

It can't say how the game looks with its materials, nor how fast it is. It found 3 mistakes in the first code that it saw.
