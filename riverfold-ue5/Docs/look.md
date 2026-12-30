# The look of the real game against the chosen pictures

On 2026-12-30 eleven pictures of version 33 were laid beside the pictures that were chosen ("Warm miniature"). None of the repairs was built in Unreal when this was written. **Everything marked (assets) needs a full `dev.sh assets`.** `-RvOldLook` plays with the light and tones of before, to compare; the materials do not change back.

| What differed | Cause | Repair |
| --- | --- | --- |
| Shade nearly black, red roofs orange, walls and paving burnt out | Unreal's film tones are steeper than those of the pictures, and `ExpandGamut` turns red to orange | `SetTones`, `SkyShare`, `DayWarmth`, `DayBias` in `RvWorld.cpp`, by day only |
| Snow grey-brown at noon (139, 133, 121), only while the whole sky is grey | Under such a sky the exposure pulls white down to grey, and the light passes warm air | Exposure rises with the snow and the grey; the sun's light turns white |
| River nearly black in winter (15, 28, 26) | It mirrors a dark sky and has a dark colour of its own | `M_Water` is greyer and lighter where snow lies (assets) |
| Forest floor brown | Colour of `floor3` | Greener, with patches of leaves (assets) |
| Rapeseed glares | Colour of two crops | Calmer (assets) |
| Windows at night lit in cut-off rectangles, all the same | The light was chosen per square of the wall | Chosen per window, each with its own brightness (assets) |
| Harbour stones burnt out | Limestone too light | Darker slabs (assets) |

How the tones were fitted: a street was drawn in Blender as plain light, and Unreal's own sums for film tones were applied to it. That gives the orange roofs and the black shade of the real game. The mean difference to the chosen picture goes from 0.085 to 0.037. It is a calculation, not a picture of the game. 
### Snow, looked at again

`09-snow-noon` was made with `-RvSnow=1`, and that makes the whole sky grey. A photo from the game itself (`09b`) had snow under a sky that was nearly open: there it was fine already, (206, 203, 198). Both have the brightness that the settings of version 33 give once the eye is used to the light, so 09 was not taken too early; it shows what a heavy snowfall looks like in version 33. Calculated for the new values: 09b becomes (213, 212, 211), a little brighter, neutral and not burnt out, and a land of snow under a grey sky becomes about 208. (The first values gave 222 there, and up to 235 above a town: too flat.) `-RvClouds=0.3` beside `-RvSnow=1` shows snow in the sun.

Pictures with `-RvHour=` or `-RvSky` now wait at least 8 seconds, so that nobody has to wonder. The others were made without weather, in a fixed fine light, as on a fine day in the game.

## The red warning about exposure

Development builds showed "Lumen and real-time sky capture lighting is going to be clipped", at exposure 12.3 to 13.9 with a safe range to 12. `r.EyeAdaptation.CachedLightingPreExposure=12` in `DefaultEngine.ini` should move the range to about -4 to 16. If the warning stays and names a **lower** range, the sign is the other way: use 4.

## Pictures to make

| Command | Shows |
| --- | --- |
| `-RvShots -RvTrains -RvAtStation` | picture "6-train": the train stands at its platform |
| the shots of the map | `16-beach` and `17-beach-low`: the shore from near by |
| `-RvShots -RvAir` | `1-grass-low`, `2-town-low`, `3-city-low`, `4-large-low`: airports from near by |
| `-RvSnow=1 -RvHour=12` | snow at noon; it must be white and not brown |

Make the street by day and at night, the snow, the harbour and the station once with and once without `-RvOldLook`.

What to look for: snow above about 200 and equally much red, green and blue, with shapes still in it; shade in which colours can be seen; roofs red; at night no light walls, since the night keeps its old tones. More light from the sky should cost no time.

## Light through leaves

`M_ArtLeafLit` lets the sun shine through leaves. It is **off**, because trees are already the most expensive part. `dev.sh costs` measures it in the row `lit`.

## Lawns, farm yards and roofs (version 35)

- **Lawns in towns.** Free ground between buildings gets a use of its own: a tree with a bench, flowers, a table in the shade, an orchard, a playground, a vegetable garden, washing lines, a paddock with hens, a pond, two goals, a bandstand, or a corner that nobody mows. `art::BuildGreen` (`rvart/yard.h`) makes them, `FBuilder::AddGreens` (`RvHomes.cpp`) finds the room: each square of 32 m has three circles at most, clear of plots, gardens, roads, tracks, stations, water, trees and everything in `Surroundings::InTheWay`. In a city there are more small parks, in a village more vegetables and animals. No new pieces: only `RvHomes` changes. A new road, building or headquarters makes them again. About 4% more pieces in a town.
- **Farm yards.** `FBuilder::AddGround` lays trodden earth around the buildings and grass up to the crop, with weeds along the edge.
- **Moss on roofs.** Tiles with moss had a fixed colour, so on a roof in another colour they were bright spots. Now they are a darker, greener tile of their own roof (assets: bodies of houses, and the roofs of halls).

| Switch | Off |
| --- | --- |
| `-RvNoGreens` | the lawns |
| `-RvNoFarmGround` | the yards of farms |

What to look for: nothing of a lawn may stand on a road, in a garden, in water or in a station; build a road over a lawn and it makes room; the yard of a farm must not flicker against the land from far away (it lies 8 cm above it).

Seen without Unreal in a saved game: `Game/Check/build.sh`, then `TOWNS=1 scene SAVE 20` lists the towns and farms, and `scene SAVE 20 X Y 60 out.bin 150` writes one for `Art/tools/preview.py`. `rvart_export out.bin -30400` has all kinds of lawns in rows.

## The seasons of trees, grass and fields

Until now every tree was green all year, while the rules had `SeasonOf` ready (Docs/atmosphere.md). Picture: project files `riverfold-art/unreal-seasons/seasons.png`. **Needs all assets**: `M_Art` and `M_Land` have new sums, `MPC_Sky` three new numbers (`Autumn`, `Bloom`, `Bare`), and there are ten new meshes `SM_..._Winter`.

- **Colours.** Oaks, beeches, birches, poplars, willows, apple trees and hazels turn, each kind in its own colour and each tree on its own days; firs, palms and hedges stay. Apple trees blossom in spring, and one of eight oaks of a wood is a wild apple. The marks for this lie in the second coordinate of leaves (`SeasonalOf`); the same sum in C++ is `SeasonLeaf`.
- **Bare trees.** From November to March a tree is its model without leaves, with fine twigs. In woods each tree changes at its own moment, in four steps for each square of land (`FRvCell::Leaves`); in gardens and streets a square changes at once.
- **The land from high up** turns with them, and fallen leaves lie under the trees.
- The north has fewer such trees and a longer winter; the south and the toy world stay as they are.

| Switch | |
| --- | --- |
| `-RvNoSeasons` | always summer, as before |
| `-RvNoGrassYear` | only the trees change; grass and fields stay as in summer. `MPC_Sky` has one more number for them, `Grass` |
| `-RvDay=300` | holds a day of the year (0 to 364): 118 blossom, 200 summer, 285 autumn, 20 winter. Also in shots and tests, which else have summer so that they can be compared |

What to look for: with `-RvDay=285` and `-RvDay=20` a wood at 3000 to 4000 m, where the trees end and the land takes over, has no line; when the game runs at its fastest through October and November there is no stutter (the squares are made again four times; `rv` log of slow frames, "plants"); bare trees at 500 m are a brown haze and not black. A game that begins on 1 January begins with bare trees, and leaves come after about four minutes.
