# From high up

What was weakest from 500 m to 14 km, in pictures of all four worlds, and what was done:

1. **Trees ended in a straight line** with another colour behind it. Now the ground below and behind the trees has the measured colour of a wood seen from above, and each kind of tree ends at its own distance, 2.8 to 3.6 km from the camera (`SetCullDistances`). That is also fewer trees to draw.
2. **Woods were flat dark blots.** Now groups of one kind have their own colour, crowns have a sunny side, and hills with high trees show.
3. **Open land was the same everywhere.** Regions are drier or greener, open lowland is divided in pastures with hedges that come in between 500 and 1,500 m, some fields are halved, and the grid of the fields has no straight breaks any more. Deserts have dunes and scrub.
4. **The four worlds looked alike.** M_Land, M_Grass and all strips with grass know the world (`World` in MPC_Sky: 0 mild, 1 north, 2 south, 3 toys).
5. **Rivers had no banks.** The second number of UV0 of the land is now how near a river is. The bank is shown from 450 m, below that reeds and stones stand there.

Snow: white stays white. In a world full of snow the mean colour of the land is the same from 60 m to 3 km (236 to 240 of 255) and nothing green appears; higher up only the mist changes it. Woods below snow are a little darker, about 13%.

Not built in Unreal: worked out with `Game/Check/far`. Run `RvMakeAssets` for all materials.

What to check:
- Zoom out slowly over a wood from 300 m to 5 km: nothing should jump. If the trees still end in a square, Nanite doesn't listen to the distances: compare with `-RvTreeSquares`, which is the old way.
- The speed at 1, 3 and 10 km against the version before: M_Land has about a fifth more to work out, and there are fewer trees. When it costs too much, `rv.PlantDistance 2600` should now hardly be seen.
- A new game in the toy world and in the south: the grass near the camera has another green too.

## Measuring it

Two runs of `dev.sh test`, one after the other, and compare the rows "region from above", "down to the town" and "fast flight": without a switch, and with `-RvTreeSquares` (trees end in squares, as before). `rv.PlantDistance 2600` in the console sets how far trees stand. The new colours of the land have no switch: compare with version 30.
