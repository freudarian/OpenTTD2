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

A material that lets the sun shine through leaves was tried and taken out for version 40: trees are already the most expensive part.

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

## Ten differences, and the places where things meet (version 36)

The ten pictures of version 33 held beside the chosen look. What a player sees first, without what 34 to 36 had repaired already:

| | Difference | Now | Switch for the old way |
| --- | --- | --- | --- |
| 1 | Harbours had their sheds at the water and their back to the land, and were bare | sheds on the land side, goods in rows, trees, a working edge along the water | `-RvOldDocks`, `-RvPlainDocks` |
| 2 | The sea ended in a dark band | fades into the air | `-RvNoFarSea` |
| 3 | Side walls of tall houses were bare | windows, or a large painting where they rise above the neighbour | `-RvBareSides` |
| 4 | Stations stood alone in the grass; platforms were hollow at their ends | a forecourt with a path to the road; walls, steps and plants at the ends | `-RvNoCourts`, `-RvNoPlatformEnds` |
| 5 | Grass airfields looked like a checkerboard | mown lanes | `-RvNoMownLanes` |
| 6 | Streets were cut off square (almost 300 in a map of 16 km) | round ends with a pavement | `-RvNoRoadEnds` |
| 7 | Smoke of steam trains was a brown pipe | white billows | `-RvNoBillows` |
| 8 | The same yellow tower everywhere | 14 pairs of colours, 7 in the toy world, 5 patterns | `-RvNoTowerTones` |
| 9 | Lone trees stood on the bare lawn | plants at their foot, up to 160 m | `-RvNoTreeFeet` |
| 10 | Land beyond the edge of the map is pulled into stripes | not changed: `Terrain` belongs to the rules | |

| Where things meet | Now | Switch for the old way |
| --- | --- | --- |
| Parking places of supermarkets and yards of warehouses hung in the air on slopes | they stand on a wall, or lie on the ground | `-RvNoSettled` |
| Beams of bridges ended in bare grass | a stone head with loose rocks | `-RvNoBridgeHeads` |
| Tunnel mouths | banks and plants beside them | `-RvNoMouthBanks` |
| Where a road enters a town (72 in a map of 16 km) | two stones with flowers | `-RvNoEntrances` |

Pieces drawn beside version 33, mild world, the same saved game: whole city 290,111 (was 291,215); beside a station 319,133 (307,167); at a bridge 323,961 (324,799); at the edge of a town 125,864 (122,038). The new things themselves are 1 to 2 percent.

What to look for: a street that ends in a slope; a station on a hillside; the stone head of a bridge must not stand in the road below it; plants at tunnel mouths must not hang over the opening. The checker finds the places: `MEETS=1 ENDS=1 LONE=1 DOCKS=1 /tmp/rv-scene/scene SAVE 20`. **Needs all assets.** Picture made with Blender from a saved game, not the game itself: project files `riverfold-art/unreal-meeting/before-after.png`.

## Grass in the wind (version 36)

`M_GrassWind` is `M_Grass` that leans: the wind of the weather, gusts that run over the land, and a small tremble. The foot of a blade stays where it is. Snow holds the grass nearly still.

What keeps it cheap:

- Only squares of grass within 52 m of the camera get it (`ARvWorld::BlowGrass`), and the movement fades out between 32 and 46 m. All other grass has the material of before and costs nothing extra. From higher than about 50 m nothing moves.
- One square changes its material in each frame.
- Grass throws no shadow, so no shadows are made again.

| Switch | |
| --- | --- |
| `-RvNoWind` | grass stands still |
| `-RvTry=still` | the same, by its word in the table |

To measure: **`Scripts/dev.sh cheap wind -RvOnly=still -RvLow`**, about two and a half minutes. `-RvLow` walks through a meadow 3 m above the grass instead of the usual flight, which is too high to see any of it; "flight" in the table is then that walk. The row "grass stands still" is what the wind costs, four times. The aim is below 0.5 ms; if it is more, make 46 and 52 smaller first.

What to look for: no gap or jump where the grass stands still; the first time after new assets grass may appear a moment late; no grey smear behind blades while the camera stands still. **Needs assets**: `M_GrassWind`, the `SM_Grass` meshes (their second coordinate is now a height) and `MPC_Sky` (four new numbers).

## Seen from close by (version 37)

New pieces at the end of the list, so **all assets must be made again**. All of it was written without Unreal; what the checker shows is in the pictures `riverfold-art/unreal-close/` of the project files.

| What | From | Switch for the old way | Row in `dev.sh cheap` |
| --- | --- | --- | --- |
| Windows of large buildings differ: blinds, slats, coloured curtains, nets, plants, a lamp, a window that stands open | 330 m | `-RvNoWindowDress` | `windows` |
| Banks beside tracks and roads outside towns: patches of flowers, brambles, bushes and stones, a low wall at the foot of steep cuttings, steps with a rail for workers beside tracks | 300 m | `-RvNoSlopes` | `slopes` |
| Streets and avenues in towns: repaired patches, filled trenches, cracks with tar, iron covers, drains at the kerb. Drawn by `M_Road`, no new pieces | 55 to 110 m | `-RvNoStreetWear` | `streets` |
| Industries: worn ways from door to door, heap and crane, that follow the land and go around buildings (`Ways()` in Art/src/industry.cpp; one small mesh in `FRvHomes::Bodies`, about 1,500 triangles). By day and while the industry is awake people walk there, some with a wheelbarrow, and others shovel, sweep or show the way (`FRvHands`, posed in `AddLife`, up to 140 m, within the number of people of `-RvPeople=`) | 1,300 m, people 140 m | `-RvNoWorksWays` | none |

To measure: `Scripts/dev.sh cheap close -RvOnly=windows+slopes+streets`, on the usual flight. The row leaves the new things out, so what it wins is what they cost.

What to look for: curtains must lie behind the bars and in front of the glass, without flicker from 100 m; by night a lit window shines through its curtain. Open windows show a dark room.

On the banks: a wall must stand against its bank without a gap behind it, and steps must follow the land. The land in the checker is drawn in coarse triangles, so look at this first. Only the line that is nearest plants a bank between two lines. In open land of a map of 16 km about 250 to 400 pieces stand within 80 m of a deep cutting.

In the streets: `M_Road` has a new input, the fourth number of each corner, which tells streets apart (`RvLines.cpp`), and `MPC_Sky` a new value `PlainStreets`. Look for a grey road (the material did not compile), shimmering drains at 50 m, and drains in the wrong place where a street widens. Snow melts on the covers.

## Great works and growing industries (after version 37)

Models only: nothing in the game asks for them yet, because the rules come later. All of it was written without Unreal. There were 1331 pieces now, so **all assets must be made again** when this joins. Pictures: `riverfold-art/unreal-great-works/` of the project files.

**Great works** (`rvart/great.h`, `BuildGreat`): park 90 x 70, market hall 56 x 36, theatre 44 x 58, stadium 130 x 100, botanical garden 110 x 80, museum 90 x 60 and observation tower 50 x 50 m (up to 131 m high), each good from 80% to 125%. The **width lies along the street**, and x of the frame points **to the street**. The floor must be as high as the highest land below it, at most 2 m above the street. `step` is 0 to 5, `part` 0 to 1 within a step; 5 is finished. Build it again only when `GreatStage(step, part)` changes. The look follows the world by itself.

While a town only wishes for it, `step` is `GREAT_WISH` (-1): a dotted line around the plot and a small flag. In step 0 the goods that the town asks for lie beside the way in: fill `goods` with one or two kinds, each with the look and colour that waiting goods at stations have, `asked = true` and its own `share` from 0 to 1. Each block grows to 12 heaps, so build it again when `HeapsOf(share)` changes. Without `asked` it shows mixed heaps, as before. Beside the finished door stands a board in the colour of `company`; the game writes the name of the company on it at `GreatBoard(art).At({.07, 0, 1.6})`, 2.2 m wide, as `Property()` in `RvNear.cpp` does for the signs of players.

The last three (48, `Art/src/great_large.cpp`) are not made of bays: each house is one piece for each world, cut at a height of `LARGE_CUTS` into walls and roof, and the tower at three of `TOWER_CUTS`, so that they can rise. Who changes such a house keeps every wall below its cut and every roof above it: the test looks at both. The rules know them as the kinds `Square`, `Museum` and `GlassTower` with `great` set, so code that asks for one of these kinds must also ask for `great`. Largest piece: 80,730 triangles.

**Industries that grow** (`rvart/industry.h`): put each new part at the **end** of the list, in the order in which it came, with `later = true`. While it is being built, `built` goes from 0 to 1; build the look again when `WorksStage(built)` changes. All that stood there stays as it was; only trees and small things on the ground of the new part go away. Worn ways that it lies on go around it from the first day, and a finished part gets a way to its door; all other ways stay. Any kind of part can be drawn in any industry, in about 0.7 to 2 times its usual size, except `Pier`, which has no model. Tanks, silos, chimneys, coolers, towers and pumps are round: they follow the width only. A part needs about 3 m of free ground around it for its building site.

For the game (`FBuilder::AddWorks`): fill in `later`, `built` and `year` when `WorksSite` has them. Not done: oil rigs (`BuildRig` shows a new part at once, without a building site), people on the building sites of industries, and far shapes for the new pieces. A very large hall costs up to 1,730 pieces while it is being built.

### Proposal for the parts of growing industries

Three steps, one part in each, given as width x depth x height in metres. No new pieces. Every step was looked at beside the one before it; on 2026-12-31 the oil field, the spring, the paint spring and the breeze tower got larger parts, because a small pump or a worn yard could hardly be seen from 150 m. In the sample of the spring the second part takes the place of a small pool. Pictures (older than that change): `growing-mild`, `growing-north-and-desert` and `growing-toy-world` (.png) in the folder above. Measured in 16 worlds of 8 km (three to five for each climate, rules as at 14:00 UTC on 2026-12-30), with 3 m between all parts: every part of every industry fitted inside the present site. The slope of the land and water near the site were not part of that. The bank, the water tower and the oil rig don't grow.

| Industry | First | Second | Third |
| --- | --- | --- | --- |
| Coal mine | Shed 18 x 9 x 6 | Hall 20 x 12 x 12 | Headframe 9 x 9 x 21 |
| Power station | Office 16 x 10 x 10 | Chimney 6 x 6 x 60 | Cooler 28 x 28 x 42 |
| Farm | Shed 12 x 8 x 5 | Silo 6 x 6 x 14 | Barn 24 x 12 x 9 |
| Mill | Silo 7 x 7 x 18 | Shed 14 x 9 x 6 | Hall 20 x 12 x 14 |
| Iron ore mine (and copper ore mine) | Shed 16 x 8 x 6 | Heap 18 x 14 x 6 | Headframe 9 x 9 x 18 |
| Quarry | Shed 12 x 8 x 5 | Heap 14 x 14 x 6 | Crane 6 x 6 x 16 |
| Forest | Shed 12 x 8 x 5 | Heap 12 x 6 x 3 | Yard 20 x 14 x 0 |
| Sawmill (and lumber works) | Shed 14 x 9 x 6 | Yard 20 x 14 x 0 | Hall 26 x 14 x 9 |
| Oil field | Pump 9 x 4 x 8 | Tank 12 x 12 x 9 | Tank 12 x 12 x 10 |
| Steelworks (and copper smelter) | Office 18 x 10 x 11 | Chimney 5 x 5 x 44 | Hall 44 x 20 x 17 |
| Factory (and workshop) | Tower 8 x 8 x 24 | Chimney 4 x 4 x 32 | Hall 32 x 18 x 13 |
| Food works | Tank 8 x 8 x 10 | Silo 7 x 7 x 14 | Hall 26 x 15 x 10 |
| Fishing ground | Shed 11 x 8 x 6 | Crane 4 x 4 x 8 | Shed 14 x 8 x 7 |
| Refinery | Tank 12 x 12 x 9 | Tower 7 x 7 x 34 | Tank 18 x 18 x 12 |
| Export port | Shed 14 x 9 x 7 | Silo 8 x 8 x 20 | Hall 32 x 16 x 11 |
| Building yard | Shed 12 x 8 x 6 | Heap 10 x 10 x 4 | Crane 7 x 7 x 22 |
| Paper works | Tank 9 x 9 x 9 | Shed 16 x 9 x 7 | Hall 34 x 16 x 12 |
| Printing works | Shed 14 x 8 x 6 | Tower 7 x 7 x 20 | Hall 22 x 14 x 11 |
| Gold mine | Shed 10 x 7 x 5 | Pond 12 x 9 x 0 | Hall 16 x 11 x 8 |
| Fruit farm | Shed 13 x 9 x 6 | Tank 5 x 5 x 7 | Shed 18 x 10 x 6 |
| Rubber farm | Shed 15 x 9 x 6 | Tank 6 x 6 x 6 | Yard 16 x 12 x 0 |
| Gem mine | Shed 10 x 7 x 5 | Pond 13 x 9 x 0 | Headframe 7 x 7 x 14 |
| Spring | Tank 8 x 8 x 6 | Shed 10 x 7 x 4 | Tower 6 x 6 x 13 |
| Button hill | Shed 12 x 8 x 7 | Heap 12 x 11 x 6 | Headframe 8 x 8 x 14 |
| Yarn meadow | Heap 9 x 9 x 7 | Barn 18 x 11 x 9 | Windmill 8 x 8 x 16 |
| Paint spring | Tank 8 x 8 x 8 | Windmill 7 x 7 x 16 | Pond 12 x 11 x 0 |
| Moonberry grove | Shed 11 x 8 x 7 | Yard 14 x 12 x 0 | Tower 6 x 6 x 14 |
| Kite works | Shed 12 x 8 x 7 | Windmill 7 x 7 x 18 | Hall 24 x 15 x 12 |
| Plush works | Shed 12 x 8 x 7 | Chimney 5 x 5 x 22 | Hall 24 x 15 x 13 |
| Jam kitchen | Tank 9 x 9 x 12 | Shed 12 x 8 x 7 | Hall 20 x 13 x 11 |
| Breeze tower | Shed 9 x 7 x 6 | Windmill 9 x 9 x 22 | Tower 7 x 7 x 18 |

## Vehicles of the toy world

For after version 37, looked at in pictures and tested without Unreal. Not built in Unreal. All shapes and names are our own. 38 new pieces, 1375 in all: run RvMakeAssets for them.

- The numbers are fixed by the order of `Car`, `Road`, `Boat` and `Plane`: trains 50 to 63, road vehicles 17 to 25, ships 12 to 16, aircraft 12 to 16. The rules must have the same order before both are joined.
- Trains: Teapot, Tick-Tock (`TOY_KEY` on its roof turns while it drives), Nutcracker, Zipper; Biscuit coach, Button tub, Toy chest, Tray, Paint pots; Cream coach, Big button tub, Treasure chest, Long tray, Paint barrels.
- Road: Boot, Quack, Roller skate, Envelope, Parcel, Blocks, Crayon, Centipede, Cotton reel. The two trams have no back, so they may be `turned`.
- For version 40, not built in Unreal: the trucks Drum (1942, a drum on its side with a rope around it) and Domino (1985, tiles that fall over on its roof), at the end of `Road`. Two new pieces, `DRUM_TRUCK` and `DOMINO_TRUCK`: all assets again. The rules come from the vehicles thread and must be joined with or after these models. Picture: riverfold-art/unreal-toy-vehicles/drum-and-domino.png.
- For version 44, not built in Unreal: electric trains, monorails and maglevs are the same 25 in all worlds, so the toy world dresses them as what they are called (`CarArt::toy`, `MakeToyDress`): Heron, Peregrine and Whisper are birds with a beak and folded wings, Buffalo has wool and a ring in its nose, Damselfly has wings, Moonbeam sleeps below a nightcap, Glacier carries penguins, Meteor pulls a rainbow, and flowers grow on Bluebell, Thistle and Larkspur. Their coaches and wagons get large buttons. The rules don't change. Switch: `-RvNoToyTrains`. Twelve new pieces (`TOY_BUTTONS` to `TOY_METEOR`), 1527 in all: **all assets again**. To look at: whether eyes and beaks stay in place in a bend and at night. Picture: riverfold-art/unreal-toy-vehicles/electric-monorail-maglev.png.
- Ships: Paper boat, Teacup, Bathtub, Toy crate, Bottle. People step on board of the first two (`BoardAt`).
- Aircraft: Paper dart, Rubber band, Pencil jet, Piggy bank, Whirligig.
- `BodyPiece(boat)` and `BodyPiece(plane)` give the piece of a body, because the new ones do not follow the old ones in the list of pieces.
- Not done: people who look out of the windows, icons of their own, far shapes. To check in the game: lamps and smoke at the right places, and the key.
- Pictures: riverfold-art/unreal-toy-vehicles/.

## Harbours and airports from close by

For after version 37. Not built in Unreal; tried in a saved game with Game/Check. Switch for all of it: `-RvNoPortLife`. Five new pieces, 1380 in all.

- People: `BuildDock`, `BuildShipyard` and `BuildAirport` with `life` give `ways` and `crew`, as industries do. In harbours and airports they come out by day while something or somebody waits at the station (`FRvHands::Station`); at a shipyard every day. Ways stay free of goods.
- Stores: `HARBOUR_SIDE` and `HARBOUR_SIDE_HIGH` on both free sides of a row, with windows, a painted sign, a climbing plant, a bench and a barrel. The corner stones flickered with the side walls: they stand 1.5 cm out now.
- Airports: `WALL_GEAR` between the bays, `HANGAR_WORK` along both walls of a hangar, `TERMINAL_CLOCK` on the roof of a town airport of four bays or more. The concrete has slabs that were made again, cracks, marks of wheels and oil (`PaveAirport`), each kind 2 mm above the other and below the painted lines.
- To check: whether the wear on the concrete flickers from far; whether people on an airfield walk through the vehicles that wait at the wall; how a hangar looks inside, since the pictures made here are dark there.
- People on oil rigs: since version 46, see [near.md](near.md), "What moves (version 41)".

## Footbridges and statues of each world

For version 46, not built in Unreal. 16 pieces; `OfWorld` of street.h chooses them, in the order of `PortLook`. Switch: `-RvNoVaried`. Picture: project file riverfold-art/unreal-worlds/footbridges-and-statues-by-world.png.

| World | Stairs and footbridge | Statue on a square | Statue of a company |
|---|---|---|---|
| cold | boards below a roof of shingles | reindeer on a rock | fur hat and fur coat |
| desert | clay walls with blue tiles | camel on steps of clay | wide hat against the sun |
| rainforest | poles of bamboo below a roof of straw | large bird on a stump, ferns | straw hat |
| toy | sticks with balls, steps in all colours | rocking horse on blocks | painted wood, with a key in its back |

To see: two platforms with a footbridge, and a second entrance; whether the roof of the bridge goes through a canopy; the lamp below the roof at night.

## Harbours and airports of each world

For after version 37. Not built in Unreal. Switch: `-RvNoPortWorlds` (all as in the mild world). 24 new pieces (`Art/src/port_worlds.cpp`), 1404 in all: make all assets again.

- `DockArt` and `AirportArt` have `clime` and `dry`; `PortLook()` chooses: north logs, dry south clay with domes, rainforest painted boards with thatch, toy world blocks. The mild world stays as it was.
- Of each: a store and the office of a harbour, the house of a grass airfield, and bay, end and gable of the terminal of a town airport. They take the places of the mild pieces, so lamps, people and clicks stay where they are.
- City and large airports are modern everywhere. Cranes, lighthouses, clock towers, hangars and control towers are the same everywhere too.
- To check: the lamps at doors at night; whether a harbour in a rainforest gets thatch (the ground 15 m inland decides).
- Picture: riverfold-art/unreal-ports/before-after.png.

## Bridges, tunnels and platforms of each world

For after version 37. Not built in Unreal. Switch: `-RvNoStoneWorlds` (bridges and tunnel mouths all as in the mild world). No new pieces and no extra triangles, but the pieces of stone are now painted by the instance: make all assets again.

- `DressStone()` (`Art/src/line.cpp`) gives walls, arches, piers and mouths their colour: grey granite in the north, sandstone in the desert, mossy stone in the rainforest, coloured blocks in the toy world. Rings, copings and posts stay cream. The mild world stays as it was.
- `PlatformBody()` has its own bricks and slabs in each world, with the other varied looks of stations (`-RvNoVaried`).
- Looked at and left as they are: station buildings, airports and harbours (they have their own look already), guideways and bridges of steel, concrete and timber.
- Old assets with the new code show no difference: the stone only takes the colour after the assets are made again.
- To check: whether a bridge that ends in the rainforest and begins in the desert may take the stone of its beginning; whether the toy world is too busy with long walls.
- See a sample: `CLIME=3 rvart_export out.bin -20` (1 north, 2 desert or with WET=1 rainforest, 3 toy world; -8 bridges).
- Picture: riverfold-art/unreal-weakest/before-after.png.

## Version 37 beside the chosen pictures

For version 39. Not built in Unreal. Eleven real pictures of 37 (project files, `real-37-*`) were held beside those of 33 and the chosen look. Shade, snow, the winter river and farm yards are right now. What still differed most:

| Difference | Repair | Switch for the old way |
| --- | --- | --- |
| Sunlit roofs and paving were washed out: the clay of a harbour roof was (237, 186, 141), in the chosen picture (213, 135, 104) | `DayBias` 0.5 to 0.25 and `ColorSaturation` 1.08 to 1.18, by day only; the light of snow is made up for, so snow stays as bright (`RvWorld.cpp`) | `-RvNoDeeperDay` |
| Grass too olive: (140, 162, 84) against (155, 185, 111) | fresher green in `RvMeadow`, so land, blades and ditches change together (assets) | none |
| Fields close by were blurry waves | rows of plants with ragged leaves and dark ground, in `M_Land` within 220 m and in `M_Field` (assets) | none |
| Water in ditches looked like white planks from further away, and their banks like strips of plastic | rougher water from 40 m on, a softer edge, flatter light on the banks | `-RvNoDitches` leaves all ditches out |

What to look for: snow at noon as bright as in 37; shade not too dark again (make `03-station` and `08-airport` once with `-RvNoDeeperDay`); the time of `M_Land` beside a farm: two more noises within 220 m on fields only. The colours were calculated from the pictures, not seen in the game.

**Views that look for their own place.** Towns grow differently with every change of the rules, so `4-street` and `13-city-street` of `-RvShots` now look for the middle of a street with houses on both sides and a free sight (`InStreet` in `RvPlayer.cpp`), and `5` to `10`, `16` and `17` turn aside when a building stands in the way (`TurnFree`). They can stand elsewhere after a change of the rules, so compare them by eye and not point by point.

## Version 38 beside version 37 (small repairs for version 39)

Eleven real pictures of 38 (project files, `real-38-*`) and the same two places at all four levels (`levels-38-*`). What 39 did not repair yet:

| Seen in 38 | Repair | What to check |
| --- | --- | --- |
| The rails stopped before the door of a train depot, and inside grew grass | `PaveDepot` lays the track up to the back wall, `BuildDepot` puts a floor beside it, and stones stand under the front (`AddDepot` in `RvHomes.cpp`) | a depot with open doors, from 40 m. No new assets |
| Fences of gardens leaned like a fan where the land falls steeply, for example at a river | from 11 degrees on, boards, pickets and walls go down in steps; hedges still follow the land (`FenceLine`) | a garden at a river bank. No new assets |
| The irons of platform roofs of cloth came through the cloth (seen in Blender) | the cloth hangs less | needs assets: the cloth roofs of platforms, desert and toy world |

There are no switches: these are faults, not looks.

## Along the streets of each world

For after version 39. Not built in Unreal. Switch: `-RvNoStreetWorlds` (stops, yards, roundabouts, crossings, toy cars and lamps in squares as before; the new cars since 2003 and the lamps along streets of the toy world stay). 15 new pieces (`Art/src/street_worlds.cpp`, `road_cars.cpp`), 1419 in all: make all assets again. Picture: riverfold-art/unreal-streets/streets-of-each-world.png.

- **Stops:** `art::ShelterOf`: logs, clay, palm leaves until 1995, blocks and candy always; our own time gets a slim one from 2008. Truck stops keep their shed.
- **Yards for buses and trucks:** the house and store of the world, from the harbours and grass airfields, with its trees and the colour of its lawn. No new models.
- **Cars:** a high family car (2003), a small one on current (2011), a parcel van (2013) and one that drives itself (2034). Since 2045 no old one is left. The toy world has a tin ladybird, a lorry of bricks and a sweet, in all years. The rules only know that there is a car.
- **Level crossings:** before 1932 white gates that turn away from the track and then stand beside the road, without signs or lamps; candy sticks in the toy world. Only railways: beams and guideways are newer.
- **Roundabouts:** trees, plants and ground of the world (`RoadTree`, `LawnColour`).
- **Lamps:** a candy stick with a sweet that shines, along streets and wherever a square of towns or industries has `STREET_LAMP`. Lookouts, quays and great works near the camera (`RvNear.cpp`) that name `STREET_LAMP` still have the old one.
- **Lighter shapes:** the simple shapes for far away are calculated again with these pieces in them (`far_data.cpp`). Cars have none: their wheels go at 500 m and the cars at 1500 m, as before.

Repaired with it: houses and stores of harbours of the other worlds had their windows lit all night (`LitAllNight`), because that test counted every piece after the toy vehicles.

What to look for: an open gate may stand in a hedge or fence beside the road; the shelter of palm leaves reaches 1.2 m over the pavement; four kinds of cars more in the same street cost four more draws; a yard on the edge of desert and rainforest takes the world of its own corner.

## Version 39 beside version 38 (repairs for version 40)

Fourteen pictures of 39 (project files, `look-39-*`). Right now: rows on the fields, deeper sun, fresher grass, land that goes on beyond the map, the toy bridge and the airport. Repaired for 40, not built in Unreal:

| Seen in 39 | Cause and repair | Switch for the old way |
| --- | --- | --- |
| A straight dark blue band between sea and sky, over the whole width | The sea ended 40 km from the middle of the map, and below the horizon Unreal's air is dark blue. One more sheet of water reaches 360 km (`BuildWater`), one draw | `-RvNoWideSea` |
| Seen from low down, a soft dark blue stripe above the far land (`beach-low`, `desert-near`, already in 38) | The mist took its colour from the high blue air. It is as pale as the sky above it by day (`SetSkyAtmosphereAmbientContributionColorScale`) | `-RvDarkMist` |
| Marshes looked like camouflage from above | softer and greener spots from 150 m on, in `M_Land` (materials again) | none |
| The desert was bare between the cacti | groups of dry grass, gorse and stones within 420 m (`Scrub` in `RvNear.cpp`), no new models | `-RvNoScrub` |
| Flower beds on slopes in the toy world stuck out | they lie along the slope (`BuildSlope`) | none |
| Rows on fields were wide torn stripes | narrower strips of ground between the rows, nearly closed in ripe grain (`M_Land`, `M_Field`; picture riverfold-art/unreal-look/rows-39-to-40.png, left 39, right 40) | none |
| Houses beside a square had walled-up windows on that side (`01-town-street-day`) | a square or park counts no longer as a neighbour with walls (`AddBuilding`) | none |
| At Low a dark triangle stood in the bushes before the town hall (`level0-city-street`) | probably Nanite, which keeps the area of leaves and so blew up the small closed body of a calm bush; `SM_Bush_Calm` and `SM_Bramble_Calm` are made without that (all assets again). A guess: look there again | none |

What to look for: `edge-small-low` and `edge-large-low` show sea up to the sky, without a line at 40 km; far land in `beach-low` a little hazier but not white; a misty morning and rain are paler, not glaring, and a night is as before (`-RvMist=1`). The colours of the mist were calculated from the pictures, not seen in the game.

Not repaired here: at Low the spire of the church and some slate roofs still have streaks of shadow, less than in 38 (speed thread, `r.Shadow.Virtual.NormalBias`). No strip of light between house and shadow any more. The ribs in steep slopes (`beach-low`, the right bank of `toy-bridge`) are gone since 40, see "Banks" in [maps.md](maps.md). What is left beside a line that climbs 6%: ripples of at most 9 cm.

## Version 40 beside the chosen pictures (repairs for version 42)

All `look-40-*`, `real-40-*` and `levels-40-level0-city-street` (project files). Not built in Unreal. Right now: shipyards, headquarters and shelters of each world, bushes at Low, squares, farm yards, snow, night.

| Seen in 40 | Cause and repair | Switch for the old way |
| --- | --- | --- |
| The dark blue band between sea and sky is still there, in the same colour as in 39 | It is not the end of the sea but the height fog, which is opaque within a degree of the horizon and gets the light of the high blue air. The repair for 40 sat in `UpdateSky` after the line where a test with a fixed sky (`-RvTest`, `-RvShots`) returns, so no picture had it. And it was too weak: the band and the sky above it, both turned back through the tones of the film, differ by 4.6, 3.7 and 2.25 (red, green, blue), not 2.6, 2 and 1.5. Now `SetMist`, also in tests | `-RvDarkMist` |
| Strong even stripes on the green land around the station (`real-40-03-station`, `03b`) | They are rows of a field, but young corn is as green as grass, and the fields of grass had rows too. No rows in grass now; in other fields about half as dark, stronger in some places than in others, and gone at 160 m instead of 220 (`M_Land`, materials again) | none |
| `look-40-mist` had no mist | The same line: the test asked for mist, and the fixed sky never looked | none |

Around the station (`dev.sh shots`, the third picture) soft rows that come and go, and none in grass.

What to look for: `dev.sh look 40-sea`, `look 40-mist` and `look 39-edge-large-low`: no dark line at the horizon, and in the mist far land as pale as the sky, not brighter than it. Then one evening and one night in the game itself (`-RvHour=20`, `-RvHour=0`): no glowing stripe. If the band is as pale as snow, the three numbers in `SetMist` are too high; they change nothing else.

A check that asks for an hour (`41-smoke`, `41-shops`) got the light of the fixed sky, and its 15 degrees, so no chimney smoked in it. Now the sky wakes up for it (`bAwake`). Pictures after it in the same game stay at ten o'clock in fine weather, where the sun stands as in the fixed sky (41 degrees high), but snow lies where the rules want it.

## Stations, truck stops and headquarters of each world

For after version 39. Not built in Unreal. 16 new pieces, so **all assets again**, with one new wrapper in RiverfoldEditor (`ArtToyStation.cpp`). Picture: riverfold-art/unreal-streets/stops-and-headquarters.png.

- **Truck stops** follow the freight that comes in most at their station (`FRvStationInfo::Load`): boxes with a heap and a funnel, a rack for logs, planks and steel, a tank with a pump, a pen, a small vault, and the old shed for all others. What waits at the kerb is that freight too. A stop without freight keeps the shed.
- **Traffic lights:** green cast iron before 1960, slim and dark from 2005, of candy in the toy world.
- **Stations of the toy world:** a castle of blocks with a key, and three globes of glass. The small halt stays.
- **Headquarters** of the first sizes: logs, clay with a dome, palm leaves, blocks. The large ones: see below. Trees and hedges fit too.
- **Locks and canals** have the stone of their world, and the keeper lives in a house like the office of the harbour there (`DressStone`).

Switches: `-RvNoStreetWorlds` for truck stops, lights and headquarters, `-RvNoStoneWorlds` for locks and canals.

What to look for: a truck stop at a mine must change within two seconds after its first freight came in, and then stay (`art::NextLoad`: another kind must bring half as much again for 90 days, and a year must have passed); the funnel may not hang over the road; lamps at the stops and at the doors of the toy stations by night; the keeper's house stands on its ground.

## Aqueducts, shipyards and large headquarters of each world

For version 40. Not built in Unreal. One new piece (`SHIP_SHOP`), no new materials and no new wrapper, but **all assets again**: the stones of aqueducts can now be coloured, and what is inside a shipyard left the mild hall. Picture: riverfold-art/unreal-streets/aqueducts-shipyards-headquarters.png.

- **Aqueducts** have the stone of the locks and canals of their world (`DressStone`). In the toy world each block has its own colour, and iron, steel and concrete are a blue trough on yellow legs.
- **Shipyards** in the other worlds get a hall from the parts of the great works (`GREAT_BAY`, `GREAT_ROOF`, `GREAT_FACE`): boards below slate, plaster with small domes, painted wood below palm leaves, and blocks with a striped roof. Ship, scaffolds and crane inside are the same everywhere.
- **Headquarters** of the three largest sizes (`HeadSeat` in town.cpp) are made of those parts too, and grow by themselves: in the north a hall that gets one tower and then two, in the desert terraces with gardens and a dome, in the rainforest four wings around a middle that rises, with pavilions, and in the toy world a castle with more towers and a tent that climbs. With a landing on the roof they are two floors high with towers at the corners. The glass tower since 1955 stays in the mild world only.

Switches: `-RvNoStoneWorlds` aqueducts, `-RvNoPortWorlds` shipyards. `-RvNoStreetWorlds` headquarters.

What to look for: the gap between the roof and the front beam of a shipyard, from the water; a headquarters on a slope, where the stones below its walls must reach the land; and the largest one with helicopters landing beside its towers.

## Noon in version 42

In the first real pictures of 42 the pavement in the sun reads 204 to 220 of 255 at eleven (`look-42-village`, `look-42-worn`) and 139 to 157 at nine (`look-42-offices`). All of these pictures are equally bright as a whole, so the eye works as it should: with a high sun the level stones just get far more light than walls and grass, and up there the film shows only half of each difference. `NoonLess()` in `RvWorld.cpp` takes a third of a stop away while the sun is high (from about nine to three it comes and goes softly), and the light of the sky rises by as much, so that the shade stays. Not under a grey sky and not on snow. By Unreal's published sums for film tones, together with the darker stones of 43, 216 becomes about 203. Calculated, not seen in the game. `-RvNoon=0` is as in 42; any other number is in stops.

### Midnight in 42

`night-look-40-sea-low` and `night-look-39-edge-large-low` (`-RvHour=0`) show two faults of the game, not of the pictures.

- The dark band at the horizon was back. Turned back through the tones of the film, the sky above it is 5.0, 3.2 and 1.9 times as bright as the band, nearly the 4.6, 3.7 and 2.25 of the day: the light of the moon goes the same way as that of the sun. But `SetMist` let its colour go back to white by night. Now only while the sun is low, where the evening pictures were right, and not once the moon has its light. `-RvDarkMist` takes the repair away.
- The second picture looked like day. Both are exposed as `AutoExposureBias` asks, but there the dark sea fills the picture, and with a third to a half of the sky in clouds the eye could open up to 2.5 stops more than in a clear night. By night clouds now open it by at most 2 stops instead of 5, so such a picture gets up to about a stop darker. A clear night stays as it was. To look at: a street under a grey sky at night, which must not get too dark.

Scenes of `dev.sh look` now also wait 8 seconds for the eye when an hour is asked for.

People far off looked pale in `look-42-village`, but they are solid: three of them are old men with white hair seen from behind, and one has a light coat on light stone. Thin legs also get soft there, because the picture is smoothed over several frames.

## The ten weakest places that a player sees often (after version 42)

The real pictures of 39 to 42 held beside the chosen ones ("Warm miniature", riverfold-art/miniature-street.png). In the chosen picture nothing is empty: every house stands between trees and gardens, and no large surface has one pale colour.

| | What | Where seen | State |
|---|---|---|---|
| 1 | Lakes have straight, square shores from a few hundred metres on, and farms beside them seem to stand in the water | look-42-whole-line | repaired for 44, -RvNoLakeShores |
| 2 | Villages and towns end at once in an empty meadow, also at the end of a street | look-42-village, look-41-shops | repaired for 44, -RvNoOutskirts |
| 3 | A quay is one large pale empty floor | real-40-04 | repaired for 44 |
| 4 | Dust and dirt too weak, pavements too clean | look-42-worn | in 43 |
| 5 | Dark blue band at the horizon | look-40-sea-low | in 42 |
| 6 | Fields without hedges, rows too wide and straight | real-40-03, real-40-07 | in 42 and 43 |
| 7 | Tracks lie in the land like a ruler: no fence, no shrubs, no poles beside them | real-40-03, real-40-03b | open: a matter of taste, for Joris |
| 8 | River banks are bare behind the strip of reeds and stones | real-40-05, real-40-04 | built for 44, `-RvNoLushBanks`; the trees by the maps thread |
| 9 | From 300 m and higher the land is large even green with few trees | real-40-06, look-42-whole-line | for 44: small woods and lines of trees, by the maps thread |
| 10 | Ribs in steep slopes at an angle to the grid | look-39 | maps thread |

**The lakes** (`BuildWater`, `PullForward(true)` of M_River). Narrow water moves a little towards the camera in the material, 0.6% of the distance, so that coarse land never covers it. The water of a lake is made of whole squares of 32 m that go on below its banks, so the same step lifted their edges above a shore that is only one or two metres high. Lakes now have black points and stay where they are; rivers, canals and floods have white ones and move as before. The materials must be made again, together with the code. To look at: a lake from 300 m, 1 km and 5 km, with and without the switch, and a river that flows into it.

**The edge of towns** (`AddGreens`, `Green::Grove`). Squares of 32 m up to 160 m from a building get a grove, an orchard, a vegetable garden, a paddock, a pond or wild flowers, fewer with each step away from the last house, and never on painted fields, in woods, on sand, rock or marsh. They follow the rules of the lawns in towns: nothing where something is built, and made again when a road or a building comes. Counted in the full world of 2020: 36,000 parts and 738,000 pieces around a village become 37,000 and 778,000; from 3 km the largest city takes 3% more triangles. Not measured.

**A large station** (project files riverfold-measure/large-station, made with `LARGE=FILE scene full-2020.riverfold 0`, see `LargeStation` in Game/Check/cases.cpp). Full world of 2020, twelve tracks of 320 m with twelve trains beside Kinghaven, at 5760 -9642. Counted without the trains: from 100 m 1,400 pieces and 1.6 M triangles, from 500 m 4,500 pieces and 0.3 M; so a small part of what a street of houses costs. Most pieces are edges of platforms (3,700 from 500 m). Not measured on a graphics card.

Seen there: **a station that is built with an even number of tracks gets no building.** All its platforms then lie between two tracks, and `AddHall` in the rules (Sim/src/layout.cpp) wants a platform with a free side. Two tracks is what the station tool begins with. This belongs to the maps thread.

## Buildings that belong to their region (for 44, off with -RvNoRegions)

Joris, 1 January 2027: buildings may be "a little bit more characteristic for the climate area", "all of it, what really distinguishes the architecture for the area". Pictures: project files riverfold-art/unreal-worlds/streets-by-region-1930.png, -1965, -2005 and -grey. The test: in grey, without trees, one must still know the world. Joris, 02:39 UTC the same day: "Yes to all".

Code: `Art/src/local.cpp` (rules), `Art/src/local_models.cpp` (15 pieces, and 13 large ones in `PanelKinds`), on with `local` in `TownArt`, `StationArt`, `PlantArt` and `WorksArt`, which `RvRegions()` sets. The mild and the toy world do not change.

| | Cold | Desert | Rainforest |
|---|---|---|---|
| 1 | steep gables to the street, the roof is a third to half of the height | thick closed walls, few small openings | wide hipped roofs above each other, air between them |
| 2 | wood above a ground floor or plinth of stone | arches with shade along the street | raised on posts, or the upper floors on posts above a covered way |
| 3 | carved galleries below the eaves | flat roofs with parapets, vaults, domes | galleries on every floor |
| 4 | small windows in groups | towers that catch the wind | shutters and slats over the full width |
| 5 | porches with steps, chimneys, pointed towers | wall to wall, terraces on stepped blocks, courts | open and planted |
| 1965 | one large roof down to the ground, glass gables | white rows of vaults, boxes of concrete against the sun | blades and blocks with holes, a thin roof that floats |
| 2005 | rows of slim gables, wood and glass | blocks of clay with patterned screens | slats of wood, planted edges, floating roofs |

Sources: Wikipedia, "Loft (building)" (logs, outer galleries); RIBA Journal on the hotel in Borgafjall, 1950 (long roofs that become part of the land); arXiv 2507.09365 on passive cooling in dry cities (thick walls, courts, wind towers, screens, arcades); parametric-architecture.com on Hassan Fathy (vaults, domes, lattices); festival.si.edu on houses of the Emirates; V&A, "What is Tropical Modernism?" (sun breakers, wide eaves, slats); tatlerasia.com on shophouses (covered way, shutters); geographyworlds.com and MDPI Sustainability 6/9/6278 on houses of the tropics. For windows, porches and plinths of the cold world no good source was found: that is general knowledge. No real building was copied.

**What was needed to switch it on.** `TopOf` measures the real walls (`LocalTop`, 5 microseconds), so a house has windows above a lower neighbour and none behind it. Every building has a door that `IsFrontDoor` knows: many of the cold world had a porch before a closed wall. Upper floors of wood have boards without the low wall of stones. Windows of buildings of more than three floors stand above each other, so closed walls and equal bays become one piece. **1576 pieces in all, all assets again.** The counts are in Docs/near.md, "Cities of the other worlds".

To look at in Unreal: a street of each of the three worlds from 30 m, a city from 500 m and 3 km, people who go into a shop, a building site, a station and a factory, and the walls between two neighbours of different heights.

## Depots, hangars and terminals of a region (on since 47)

All other buildings were set beside each other in grey for the three worlds (depots, garages, docks, shipyards, airports, headquarters, great works, industries). Docks, shipyards, headquarters, great works, industries and small airports already differ. The same everywhere were: depots and garages of steel (since about 1985), hangars, and the terminals of city and large airports. Picture: project files riverfold-art/unreal-worlds/depots-and-airports-by-region.png.

- Code: local.h, by the table above for 2005. Depots and garages (`BuildLocalHall`) stand in the pieces of the houses. Hangars, bays and ends of terminals are 22 pieces of their own, `LOCAL_HANGAR` to `LOCAL_LAST`, put together from those same pieces by `PartsOfLocal`: **1600 pieces in all, all assets again.**
- On with `local` in `DepotArt`, `RoadDepotArt` and `AirportArt`. `AddDepot`, `AddYard` and `AddAirport` (RvHomes.cpp) set it since 47: Joris, 2027-01-01, "Yes, all as in the picture". Off with -RvNoRegions, as the other buildings of a region.
- Cost, counted: a depot with two tracks 87 to 102 pieces and 55,000 to 69,000 triangles, before 69 and 70,000. A city or large airport with three stands 77 to 117 pieces, before 77 to 98, and 0.34 to 0.69 M triangles, before 0.25 to 0.35 M. The desert has the most, because of its screens.
- Left as they are: bus yards (their house already differs, the small roofs over the bays don't), control towers and cranes.

## Stations that become modern (for 44)

Joris, 2027-01-01: squares grow and become modern, also where there is no free room; stations "hyper modern", but also "keep the old basics and add modern things to it". Picture: project files, `riverfold-art/unreal-life/station-square-through-the-years.png`, drawn with the code in `prototype-station-squares/` beside it.

- The rules keep when a station was built (`Slab.year`), when it was modernised (`renewed`), the size of its square (`square`) and when that was paved (`square_year`). The models only draw what these say.
- `KeepsOldStation(id)`: about half become all new, the others keep their old building and get a part of concrete (until 1985), of glass (until 2010) or below a roof like a wave. That part takes the place of the lower wing (`RenewedStation`). One number decides the share: the `.5` in `KeepsOldStation`.
- Since 2010 new town and village stations have the roof like a wave; in the cold, the desert and the rainforest half of them, the other half stays in the way of its region.
- Squares (`CourtArt::size`, `year`): small stones, trees with round seats and a fountain or statue until 1950; large slabs in two tones, rows of trees and a clock until 1985; then long strips, hills of grass with a rim to sit on, tables, water jets and stands for bicycles.
- Switches: `-RvNoRenewals` (buildings), `-RvNoSquares` (only the small square of before). `-RvNoCourts` leaves out all squares.
- The game: `CourtOf` and `AddPlatform` in RvHomes.cpp, people on the squares in `AddLife`, no grass on them in `GrowGrass` and the block of `StationsChanged` in RvWorld.cpp.
- To look at in Unreal: a station with each size of square on a slope (no grass or land through the paving), a station before and after its renewal, its doors and steps, people who walk around the fountain, lamps at night, and the frame time beside a square of size 3 with and without `-RvNoSquares`.
- Cost, counted: a square of size 1 is 13 to 20 pieces and 0.1 to 0.2 M triangles, size 2 is 41 to 50 and 0.2 to 0.4 M, size 3 is 58 to 99 and 0.3 to 0.6 M, all before Nanite leaves out what is small. The hall with the roof like a wave has 9,900 triangles.

## Narrow lanes in the desert (version 45)

Side streets of desert towns are lanes: `RoadKind::Lane`, by the maps thread. 6 m to drive on, 1 m on each side, and the walls 0.3 m behind that. Not built in Unreal when this was written. **All assets again**: 1602 pieces, two of them new, one icon (`Lane`) and one picture (`RoadLane`). Materials again.

| What | How | Switch |
|---|---|---|
| One surface of sand-coloured stones from wall to wall, two rows of long stones as a gutter in the middle, sand at the walls. No kerb, no lines, no repairs | `RvLaneStones` in `M_Road` and `M_Pavement`. `RvLines.cpp` marks a lane: 120 in the green of the asphalt, 255 in the blue of the pavement. A crossing of lanes only has stones too; where a lane meets a street there is asphalt | none |
| Cloth for shade on four poles, in groups; in half of the lanes above 30 m one arch in the colour of a house; lamps on the walls, left and right in turn; jars | `art::BuildLane` (yard.h), `FBuilder::AddLanes` (RvHomes.cpp), pieces `LANE_CLOTH` and `LANE_ARCH` | `-RvNoLaneLife` |
| People walk along the walls | `RvTraffic.cpp` | as on pavements |

- 4.5 m stay free over the 6 m where buses and trucks drive, and no pole or pier stands before a door (`Lanes()` in the tests).
- The stones cost nine cells of noise for each pixel, only on lanes and below 60 m. Not measured: compare a lane from 5 m with a street at Low and Medium.
- shortcut: the houses at a lane are put together once more to find their doors. When making squares takes too long there, keep the doors of `AddBuilding` instead.

Look at this in Unreal: a lane from 2 m and from 60 m at noon and at night, in rain, a bus below a cloth, the place where a lane meets a street, and the lamps on the walls, which must not hang in the air. Picture: project file riverfold-art/unreal-worlds/desert-lanes.png.

## What the pictures of 44 showed (repairs for 45)

Not built in Unreal when this was written. Assets again: `ADOBE_BLANK` and `ADOBE_SCREEN`, and the materials `M_Land` and `M_Road`. No new pieces.

| In 44 | Cause | Now |
|---|---|---|
| Thin stepped lines on blank desert walls, like the height lines of a map (v44-south4-street, v44-south13-city-street) | The blank wall was modelled 3 cm wavy with bent normals, stretched over large walls. No other wall is. Which part of the light shows the steps was not found out: shadow maps, distance fields and the 10 bits of a normal all can | The wall is flat. **Look at it first**: when lines are still there, the cause is another one |
| Green lawn between the houses of desert towns | `M_Land` painted every town as lawn | Trodden sand, gravel and a little scrub where `town` is high and there is no rainforest; green within about 40 m of a river. No blades of grass there (`UpdateGrass`), more dune grass, gorse, pebbles and cactus, clay walls instead of hedges around allotments |
| Oaks and beeches on the squares and in the gardens of the cold, desert and rainforest worlds | `Square`, `Park` and `Gardener` asked for trees of the mild world | `PlantOf` (roadside.h): one table with what grows there instead |
| Repairs in city asphalt with an outline as from a pen | The seam was 5 cm wide and half as dark as the road | 3 cm, and a quarter darker |

Look at these in Unreal: v44-south4-street and v44-south13-city-street from the same place, the edge where the sand of a town meets the land around it, a desert town at a river, and a square in each world. Picture: project file riverfold-art/unreal-worlds/desert-town-ground.png.

### After the pictures of 45

Code and two materials only: `M_Land` and `M_Art` (with its sisters `M_ArtOwn` and `M_ArtGlass`, made by the same code). No pieces. Not built in Unreal when this was written.

- **Lawn in desert towns near a river.** The river was not the cause: the map only knows a town as large as it began, so the newer parts of a grown town had no sand. `ARvWorld::PaintTowns` keeps middle and radius of each town in the south, `MakeLand` paints sand that far, and the land is made again when a town grew by a tenth. Green stays in a strip of about 25 m along the water. Grass blades and hedges of painted fields follow the same circle. The rainforest keeps its lawn.
- **Grey streaks on white walls.** In the desert the dirt is a tenth to a third as strong and yellow: `dirt` in `M_Art` is the one number to change. `RvDustAt` gives 3 more for a building in the desert.
- Look at: v45-south4-street and v45-south3-town from the same places, the edge of a town against its fields from 300 m, and a white wall from 20 m. Measure: a year in a late world of the south with `-RvSlow`, because land is made again there.
- **The green in v45b-south3-town was the picture, not the game.** With `-RvShots` the sky is fixed, `UpdateSky` returned before it told the materials which world it is, and they drew the ground of the mild world. Calculated for `-RvMap=7 -RvClimate=2`: in that town (8512, -12672) town is 1, jungle 0 and the river far away, so `M_Land` gives sand as soon as `World` is 2; look-44-street-desert, which asks for an hour, always had sand. `World` is now set before that return. Older pictures of `-RvShots` from the cold, desert, rainforest and toy worlds show wrong colours of ground, grass and woods: do not compare with them.
