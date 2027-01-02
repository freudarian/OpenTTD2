# The view from high up, without Unreal

`far` draws the game from high up: the same squares of land as `MakeLand` and `WantsDetail`, water, roads, towns as one simple mesh, and trees up to `rv.PlantDistance`. The colours come from the text of the materials in `RvMakeAssetsCommandlet.cpp`: `shaders.py` takes the sums out and `shade.cpp` runs them on the processor. So a change to M_Land can be seen after a minute, on any computer.

    build.sh librv.a librvart.a
    echo "out.ppm 0 -3000 3000 90 45 860 540" | /tmp/rv-far/far 0 16 7 170

The words are the climate (0 mild, 1 north, 2 south, 3 toys), kilometres, the number of the map and the day of the year. Each line is a picture: file, place, metres above the ground, turn, degrees down, width and height.

- `SAVE=file` draws a saved game. `WHITE=1` lays snow everywhere. `PLANTS=0` leaves out the trees, `SQUARES=1` lets them end as before.
- `SHIMMER=1` says how much a point changes when the camera moves by less than a pixel. Without the smoothing of Unreal, so only good to compare.
- `AUTUMN=1`, `BARE=1` and `GRASS=0.8`: the year, as the numbers in `MPC_Sky`. Without `GRASS` it follows from the other two.
- `PLAIN=1`: streets without patches, covers and drains, as with `-RvNoStreetWear`.
- `PLAINMEADOWS=1`: meadows without patches, tufts and lanes, as with `-RvNoMeadows`.
- `MEASURE=1` gives the mean colour of woods, with trees and (`PLANTS=0`) without. They must be about the same.

Light, mist and tones are set by eye to look like pictures of the game from Aurora. It doesn't draw clouds, sleepers, single pieces of houses or reflections, and it says nothing about speed. A tree has at most 160 triangles here.

`same.sh OLD.cpp` compares the colours of land, water and verges with those of an older `RvMakeAssetsCommandlet.cpp` (from `git show`), in 600,000 random places, and counts how many random numbers a pixel needs. For a change that must only be quicker.
