# Things near the camera (RvNear)

Building sites, headquarters, signs and so on change more often than houses, so they are not a part of the squares of a town. `FindNear` looks around the camera a few times in a second on a worker, and makes only what is new or has changed. `ARvWorld::UpdateNear` shows it. `TakeMore` copies what it needs from the rules, twice in a second.

**Written without Unreal.** It compiles with a stand-in and ran in a saved game (Game/Check), but nobody has built it in Unreal yet, and nobody has measured it.

| Switch | What it leaves out | Where to look |
|---|---|---|
| `-RvNoNear` | all of the below | |
| `-RvNoSites` | houses in nine steps, with cranes and builders (then the old way comes back) | a growing town |
| `-RvNoWorks` | dug-up streets, with a digger | ask a council for road works |
| `-RvNoHeads` | headquarters in five sizes | rivals have them |
| `-RvNoStatues` | statues on the square | ask a council for a statue |
| `-RvNoPoints` | boards of waypoints, with their name | |
| `-RvNoBanks` | jetties, beach huts, reeds, stones, plants, anglers, small boats | any water, below 380 m |
| `-RvNoFences` | posts and wires (rails in the north and the toy world) on both sides of a track through fields | `FencesOf`, below 420 m |
| `-RvNoTrackSides` | telegraph poles with wires, a fence with gaps, shrubs and tall grass on both sides of a track outside towns | `TrackSides` in RvNear.cpp, `BuildTrackSide` in fence.cpp, below 900 m; grass, wires and fences below 330 m |
| `-RvNoVerges` | hedges, walls, wild flowers and rows of trees along country roads; trees and lamps along avenues outside towns; rails, posts and lamps along highways | `Verges`, below 900 m; any road between two towns |
| `-RvNoDitches` | ditches beside tracks, below 420 m, and beside country roads, avenues and highways, together with their verges. Needs the new material `M_Ditch` (`dev.sh assets`) | `Ditches` and `Verges`; a level road between two towns. One mesh for each piece of line |
| `-RvNoRocks` | loose rocks with small stones and plants | `StonesIn`, below 420 m |
| `-RvNoScrub` | dry grass, gorse and stones on the sand of a desert | `Scrub`, with the rocks, below 420 m |
| `-RvNoGreats` | great works of towns: the marked plot, the building site with the goods that were brought, the finished park, market hall, theatre or stadium, and the board with the name of the sponsor | `World::Homes()` with `great` set, and `TownData::great` in `FRvMore::Greats`; `BuildGreat` of rvart/great.h |
| `-RvNoViews` | lookouts beside beautiful tracks and country roads: a deck with benches, a telescope, a board, a painter, children who wave at whoever drives past. At most one in a square kilometre, 3 to 9 on a map of 14 km | `ViewAt` of rv/scenic.h: only where passengers pay more. `ViewFrom` and `BuildView` of rvart/place.h, below 900 m |
| `-RvNoPaths` | worn paths from a bus stop over open land to houses in other streets | about one in three stops of a grown town: any lawn between two streets near a stop, below 300 m |
| `-RvNoStairs` | a railing where a street runs more than 0.9 m above the land beside it, with a flight of steps in a long row | a street along a river, or at the edge of a town on a slope, below 300 m |
| `-RvNoCorners` | benches, bicycles, planters, a tree and a lamp beside a stop and a depot at a road | a new depot or stop with free ground beside it, below 260 m |
| `-RvNoShores` | wet ground, shallow water, small waves and foam along the line of the water (`M_Shore`) | any river or beach, below 380 m; best from 5 to 60 m |
| `-RvNoLushBanks` | groups of bushes, ferns and tall grass up to 14 m behind the reeds of rivers and lakes (`Bank::Lush`). Counted at a river from 100 m: 250 pieces and 0.2 M triangles more | a river from 10 to 60 m, below 380 m |
| `-RvNoNature` | sounds of animals, small waves, reeds and road works close to the camera | a beach or reeds below 80 m; a farm that works |
| `-RvNoGoods` | crates, sacks and milk cans that wait on platforms | a goods station, below 600 m |
| `-RvNoFeasts` | band, flags and confetti for a minute after a first arrival | |
| `-RvNoWalls` | walls and steps along roads and tracks | |
| `-RvNoTolls` | toll houses with an arm that opens for each vehicle | |
| `-RvNoRings` | the island of a roundabout | any roundabout |
| `-RvNoRoadSigns` | signs, and white lines where vehicles wait, also at traffic lights | |
| `-RvNoWordSigns` | signs of players, with their text | |
| `-RvNoLandPosts` | posts around bought land | |
| `-RvNoClosed` | boards at closed tracks | |
| `-RvNoTroubles` | disasters; the camera trembles a little near them | |
| `-RvNoHalls` | the hall over a yard with bays | |
| `-RvNoDoors` | the tower and bridge of a second entrance | |

`-RvNearLog` writes every 300 frames how many things there are and the longest time in one frame. `-RvFarTowns` is the other way around: it is off until somebody measured it. Beyond 1,300 m it shows one simple mesh for each square of a town instead of its pieces. A very dense town centre has about 1.2 million triangles in one square kilometre that way, so look at the memory too.

`-RvFarWorks` does the same for industries, stations, airports, docks, depots and bridges, and works with or without `-RvFarTowns`. It is also off until it is measured. Pieces made of open bars (headframes, trusses, cranes) stay as they are, because a simple shape would close them. Counted in the rich test save beyond 1,300 m (instances are what costs time, for Nanite keeps the triangles low):

| | pieces before | pieces left | triangles of the simple shapes |
| --- | --- | --- | --- |
| neither switch | 62,350 | 62,350 | 0 |
| `-RvFarWorks` | 62,350 | 51,148 | 0.3 million |
| `-RvFarTowns` | 62,350 | 13,350 | 0.8 million |
| both | 62,350 | 2,148 | 1.1 million |

Making all squares takes 1.0 s on a worker without, and 1.5 s with both. To measure: a flight 200 to 400 m above industries and stations, with and without each switch. To look at: colours and roofs must not jump when a square changes at 1,300 m.

Left and right: Unreal counts y to the right and the models count it to the left. So what a model calls traffic on the left is traffic on the right in the game. The traffic lights had this wrong and stood in the road.

Not in the game yet: smoke of vehicles, trails and lamps of aircraft (`rvart/puff.h`), lamps in windows of these things at night.

## The strip along the water

`M_Shore` is a mesh decal: a net of about 16 m wide along each line of water, one mesh for each square of 128 m, made on a worker by `art::BuildShoreStrip`. It has no shadow and no movement on the processor; the waves follow `View.GameTime`. Run `RvMakeAssets` again: the material and eight models are new. Look at this in Unreal:

- Does the strip show on land and on water? If it does not (decals on our own meshes were not tried), set the material to a translucent surface: domain Surface, the same inputs, lighting mode "Surface ForwardShading".
- Does it flicker or sink into the ground? The offset towards the camera is 15 cm and 0.4% of the distance, and on rivers also that of `M_River`.
- Do the waves run towards the land, and does wet sand end softly?
- Its cost: compare with `-RvNoShores` on a beach at 20 m height. Most of it is the number of pixels, so a camera low over the beach is the worst place.
- Nothing may show at canals, locks, docks and shipyards.

## Sounds of animals and water

`RvNature.cpp` plays 24 real recordings (all CC0, `Sound/CREDITS.md`): gulls, ducks and geese that are shown there (`AddLife`), cows, sheep, hens and a rooster at farms, frogs in reeds at night, small waves at the nearest edge of the water and reeds in the wind. All of it is quiet, stops at 55 to 190 m, and belongs to the group Places in the settings. An idle farm is silent. Run `RvMakeAssets -RvSounds` first. The code checks out against the stand-in only; it wasn't built in Unreal, and nobody has listened to the result yet.

What to check, with `-RvSoundLog` (a line `Riverfold nature:` for each call, `FILE MISSING` when the asset is not there):
- Low over a beach: small waves from the side of the water, gone at 85 m, no click while flying along the shore.
- A farm with transport: a call every 5 to 10 seconds, from different places. A farm without transport: nothing.
- Reeds at night: frogs. By day hardly any.
- Beside a busy road or station the vehicles stay louder. If not, lower the numbers in `Art/src/nature_sound.cpp`.

## Snow

All pieces of `Art` get snow from their material, by the height and place of each point: reeds and leaves for a part, stones, fences, flower boxes and trees on what looks up. New since 2026-12-30:

- `M_Shore` has ice while snow lies: a shelf of 1 to 6 m along calm banks, with loose pieces before it, old snow on top, and open water in the middle. It grows and melts with the snow. By the sea there is hardly any. The wet ground becomes less. It is part of the sum of `ShoreAt`, so it can be drawn without the engine (`SNOW=1 scene`, `SNOW=1 preview.py`).
- People, animals, sails and goods that were just put down keep no snow (`art::KeepsBare`). They got white hair and backs before. Until version 39 with a material of their own, now with the number `Bare` that `AddInstances` gives to `M_Art`.

To look at in Unreal: a river in the north with `-RvSnow=1`; the ice must lie flat on the water, without a hard end between two squares.

## How long a look takes

Things near the camera are found on a worker, about three times in a second. Since 2026-12-30 a look begins nothing new after 8 ms: it shows what is ready, the nearest squares first, and goes on at once. The worker remembers where water is until the land there changes (`FRvNearMemory`), and things that are only seen from close by no longer come in two steps. The things themselves are the same as before, compared over the whole test save.

| Flight over the rich test save, 60 m high, 150 m/s | before | now |
| --- | --- | --- |
| first look at a bend of the river | 163 ms | 16 ms, and the rest in the next looks |
| middle look | 7.5 ms | 0.9 ms |
| one look in 20 takes longer than | 30 ms | 7 ms |
| slowest look | 67 ms | 16 ms |

Measured on Linux with `FLY=150 scene` (see `Game/Check`; `MOST=0` makes everything in one look), not in Unreal. Banks came in at 329 m or further away. `-RvNearAll` does the same in the game, to compare.

## Industries that wake up

An industry without transport stands still. When something is taken there (`LifeOf` above 0), wheels, belts and cranes turn, cows, sheep and hens come out one after the other, chimneys smoke, fields get crops, and more lamps burn.

| Switch | What |
| --- | --- |
| `-RvNoMovers` | wheels, belts, cranes, animals of industries, and flags of towns: below 900 m (towns 600 m) |
| `-RvNoWorksSmoke` | smoke, steam, dust and flames of industries below 1800 m, and the small stoves of docks, depots, locks and airfields below 600 m |
| `-RvNoVaried` | own shapes, colours, trees and small things for each industry, station and platform, that fit the climate |

New here: smoke is also seen where the square is drawn with few details (beyond 1300 m); stoves of docks, depots and locks smoke at all; oil rigs stand in the sea as `BuildRig` makes them (they were drawn as an ordinary industry, without deck and legs); `varied` is on.

Look at this in Unreal: a farm before and after its first truck or train; a coal mine at work from 200 m and from 1500 m; an oil rig with its landings for ships and the pad for helicopters; no tree of an industry on a road or a track. `Game/Check` lists all industries of a save with `WORKS=1`, and `AWAKE=0` or `AWAKE=100` in front of `scene` makes them sleep or work.

## What moves (version 41)

Looked for in the code on 2026-12-31: what stood still although a player often looks at it, most often seen first. No new pieces and no new materials, so no assets need to be made again.

| Stood still | Now | Switch | Expected cost |
|---|---|---|---|
| Trains and buses filled and emptied without anybody getting on or off | one person for each eighth of a wagon or bus: they come out of the door and walk to the station building, up the stairs or off the end; from a bus into a house of the same street. Others walk from the waiting people to the door. Who comes too late turns back. `RvBoarding.cpp`, `WayOffTrain` and `WayToTrain` of rvart/life.h | `-RvNoBoarding` | at most 40 people, about 10 pieces and 16,000 triangles each at full detail; 0.03 ms to work them out (measured here), some 0.1 ms with sending them (a guess) |
| Goods came and went by themselves | somebody with a crate or sack goes to and fro while a wagon or truck loads or unloads, full in the right direction; coal and ore dust | `-RvNoPorters` | at most 13 people |
| Chimneys of homes never smoked | below 13 degrees, more of them in the morning and the evening, within 600 m | `-RvNoHearths` | at most 1,000 small balls together with all other smoke, about 6 for each chimney. So at most about 150 chimneys near the camera burn: in a large town fewer of them, but everywhere |
| Nobody went into a shop | in streets where doors open on the pavement 7 in 10 people walk from door to door (`IsFrontDoor` of rvart/town.h) | `-RvNoFrontDoors` | none in a frame: the same number of people. 0.006 ms for each house within 200 m on a worker (7 to 8 ms in a large town), when the camera has moved 30 m |
| People who wait on a platform or at a bus stop stood like statues | within 120 m they look around and shift their weight, and one in four of them has arms and legs, talks or opens an umbrella in the rain. `PoseWaiters` of rvart/life.h | `-RvNoStir` | they were pieces already, now sent to the card in each frame when near; 5 whole people for each platform or stop, 1 at Medium, none at Low |
| Doors of coaches stayed shut | a dark opening and its leaves, hinged on old coaches and sliding on later ones, on the side of the platform: open just before somebody comes, shut two seconds after the last one. `DoorsOf` and `PoseCarDoors` of rvart/train.h | `-RvNoCoachDoors` | 2 or 3 pieces for each open door, at most 850 triangles; none at Low |
| Nobody got on or off in yards with bays, in bays beside the lane and at ferries | from a bus or tram over the island beside it to the pavement; from a ferry over its gangway and along the free way on the dock to the land. People also wait at a bay beside the lane now | `-RvNoBoarding` | in the 40 and 14 people above |

People, workers and smoke of homes: none at Low; at Medium 14 people, 4 workers and half of the fires. All of them only below 180 m above the land, and people within 180 m.

Look at this in Unreal: a passenger train at a village station from 60 m, from its arrival until it leaves; a goods train and a truck stop; a bus in a town street (nobody walks through the bus or a shelter); a train with doors on the side of an island platform; a town at 8 in the evening in January; a shopping street at noon; doors of one coach of each kind, by day and by night (the opening is a pane that may shine a little in the dark), also on a train that is turned; a bus in a yard with bays, a tram in one, a ferry at a small dock and at a harbour (nobody walks through goods or beside the gangway). To measure: the first with and without `-RvNoBoarding`, the fifth with and without `-RvNoHearths`.

Still without movement, most often seen first: logs, containers and what flows are loaded without anybody; goods wagons beyond the end of a platform load without anybody; shops have no shutters or awnings that follow the hour.

Since version 46 (not built in Unreal):

- Yards with bays: people wait on the island beside the doors of their bus or tram, and goods stand on the islands of trucks (`WaitOnBays` of rvart/wait.h, `Goods` in RvNear.cpp). What waits at a station is spread over all its places. Islands have little room, so a large heap ends where its island is full. Switch: `-RvNoBayWaits`.
- A train longer than its platform: people of a coach beyond the end use the nearest door of the same kind of coach beside the platform, one after another. Nobody walks in the grass. Switch: `-RvNoBoarding`.
- The biscuit and cream coaches of the toy world have doors that swing open. Switch: `-RvNoCoachDoors`.
- Oil rigs that work have people on the deck, on free ways at least 10 m long (`BuildRig`).

To see: a yard for each of buses, trams and trucks with much waiting, also below a hall; a train of ten coaches at a platform of 60 m; both toy coaches at a platform; an oil rig from 80 m.

## People who fit the place (version 42)

Joris, 2026-12-31: "not to replace, but to add a bit more of these types in certain metropolitan areas", "just to create some diversity for financial districts and small towns". The same number of people as before; only what they wear differs. Not built in Unreal. Switch: `-RvNoFolk`.

| Where (`RvFolkAt`, asked for each square of 64 m) | Who |
|---|---|
| offices: a city of 4000 people or more, with 12 floors of offices or glass towers within 90 m | people in suits, most between 6 and 10 and between 16 and 19 o'clock, few at night; none of them with a pram, a dog or a child |
| village: a town of less than 1000 people, and everything outside towns | straw hats, overalls, baskets, colours of the land; coats instead of straw hats in winter |
| everywhere else | the mix of version 41 |

It counts for people in the street, on squares and benches, on bicycles, at platforms and stops, and for who gets on or off. Before 1965 people of offices wear the bowler hat and coat that were there already. In the south suits are light, and in the toy world all colours stay bright. In a saved game of 2020 (27 cities) the offices were 2 to 4 percent of a city.

Cost, counted in the test for 40 walkers and 30 people on a square: 18,905 pieces before, 17,912 near offices and 18,814 in a village; triangles of the bodies 2 to 3 percent more. Four new pieces, 1442 in all: **all assets again**.

Look at this in Unreal: the middle of the largest city at 9 in the morning and at night, a platform and a bus stop near it, and a village in summer and in winter. `far_data.cpp` did not need to be baked: only its first number changed, because no building has these pieces.

shortcut: the rules know no days of the week, so offices are as busy on every day; people on squares, at platforms and those who walk up and down without a door don't follow the hour. Change this when the calendar gets days of the week.

Picture: project file riverfold-art/unreal-life/people-by-place.png.

Since 43 a street with doors has as many people as one without: most who use a door are inside for more than half of the time, so `AddLife` asks for twice as many (in `look-42-offices` 12 people were within 60 m by the sums, now 35). Near offices there are 12 for each 100 m of pavement instead of 3 to 9. In winter a quarter of those in suits wears a coat with a scarf over it, elsewhere 60%.

When there are more people than the limit in `AddLife` (1000 pieces, 1400 with elbows), all are seen a little less far, so the farthest go one by one (`FRvLife::Far`). Tried in six places near offices of a full world of 2020 without Unreal (project files `riverfold-measure/review-43/cap2.cpp`): 85 to 140 m, and the limit is kept within 2%.

## Birds and deer (version 42)

Joris, 2026-12-31: "maybe some city birds flying and seagulls above the harbors", "maybe we can use a deer in the forrest? make the world more come to life?" Not built in Unreal. Four new pieces, `Deer_Neck`, `Deer_Arm`, `Deer_Thigh` and `Deer_Shin`, and new shapes for the deer: 1449 in all with the three of the lived-in look, **all assets again**. Everything is in `Private/RvAnimals.cpp`; how they move is in `Art/LIFE.md`.

Why hardly anybody saw the animals of version 41: most were shown up to 140 m only, gulls and pigeons were never put at docks and squares, and gulls over water were always left out, because the test for free ground is false on water.

| Now | Seen up to (times Detail, at most 1.2) | Switch |
|---|---|---|
| Deer at the edge of woods run from trains (45 m), vehicles (26 m) and people (20 m), and stay where they ran to. | 800 m since 49, 240 m before | `-RvNoDeer` |
| Gulls circle before each dock, over water at sea and along the coast | 420 m | `-RvNoGulls` |
| Gulls follow every second ship | 420 m | `-RvNoShipGulls` |
| Pigeons on each square; on chimneys above 13 degrees, when no fire burns there | 380 m | `-RvNoPigeons` |

The distances are for Ultra. At Low half of it and at Medium 70%, but deer have their whole distance from High up, and gulls and pigeons keep the 85% of High, so that they are also there from 300 m high. At most 16 animals at Low, 28 at Medium, 40 at High and 60 at Ultra, or `-RvAnimals=` with a number; `-RvAnimals=0` for none. When there are more, all distances shrink together until it fits, so none vanishes at once. Birds go to sleep softly at dusk. Swallows and butterflies are there from April to September, and geese in March, October and November.

**Deer from far away (version 49).** Joris, 2027-01-02, after playing: "I didn't see any deers or something in the forest." They were there, 10 to 11 herds on each square kilometre, but only up to 240 m, and a game begins with the camera at 700 m. Counted in eight new worlds, without roads and houses: of all views of a forest from 200 m 9% had a deer, and from 300 m up none. Now they are drawn up to 800 m at High and Ultra, 660 m at Medium and 470 m at Low, and there are half as many herds (`AnimalsIn`): a deer should be in 67 to 77% of these views from 450 m and in 58 to 66% from 700 m at High and Ultra, and up close there are fewer than before. Herds of deer outside the picture no longer count for the limit above, and nobody moves them. The squares around the camera (`RINGS`) now follow from that distance: 4 rings at Low, 6 at Medium and 7 at High and Ultra, instead of always 5. They are made beside the frames. Beyond 300 m a deer moves in every eighth frame, and beyond 400 m it has no shadow.

Cost, measured on the cloud computer: 65 animals with 200 threats are 219 pieces and 0.05 ms a frame. What it costs to draw them is not measured, and neither is looking for the squares on the worker, which is more work than before where deer live.

### Deer from a pack

Joris, 2026-12-31, after a clip of both: "use the pack it looks much better". So stag, doe and fawn come from "Animals - Low Poly Animated Pack" by ithappy, from Fab. Our own deer are only shown where the pack is missing, as in the cloud. **Its files may never be in git while the repository is public**: `Game/Content/Animals` is ignored.

1. `Scripts/dev.sh animals ["/f/folder of the project with the pack"]` copies the 90 files that the game needs (19 for the deer, 28 for the animals before carts, 43 for those on farms), about 15 MB, and tells whether git ignores them. It must be done once for each folder of the game, before `package`; the package stops with a message without it. Nothing must be imported or converted: the files were saved by Unreal 5.0 and open in 5.9. They keep the folder `/Game/Animals`, because they name each other by it.
2. `build`, then `shots deer- -RvDeer`: 6 pictures from close by while the nearest deer graze and walk, 8 while they run from the camera, one from 90 m. The log must say `Riverfold deer: those of the pack, read in … ms`, and then every 60 frames how many are shown and what they cost. `Riverfold deer: our own, because …` names the file that is missing.
3. `package` cooks the folder (`DirectoriesToAlwaysCook`). The same line stands in the log of the packaged game, but it only says that the files opened: make the pictures with the package too (`-RvShots -RvDeer`), and look whether legs move and colours are right.

How: `ReadPack` reads all bones of all frames once. `PoseAnimals` tells what each deer does (`art::Deer`), and `ShowPack` mixes standing, grazing, walking and running, and sets the bones of a `UPoseableMeshComponent` itself. There is no animation blueprint. The files are read behind the loading picture (370 ms on Joris's PC), and one of each kind is drawn there, so that nothing stops when the first deer come: in the log the line of the pack must stand before "loading is done". Where they stand and what frightens them is the same for both. Far away the legs move in every second or fourth frame, and at Low in half as many; at Low they have no shadow. A deer is 1,300 to 1,900 triangles.

`-RvNoPack` shows our own deer, to compare. Not built in Unreal yet, and what it costs there is not measured. Look at: colours beside our trees and houses at noon, at dusk and in snow; feet on slopes; deer that come and go at 800 m; frame time with `-RvNoDeer` and without.

The first pictures from Unreal (2026-12-31, version 42): size, colours and stance fit, and hooves stand on the grass. Two deer of a herd stood in each other in 13% of all moments, so now each has a round piece of the meadow of its own (`PoseAnimals`).

shortcut: the pack's fawn doesn't lower its head to the grass, and the pack's deer don't turn their heads to what comes. Both need bones moved by hand; do it when somebody misses it.

The underside of a gull's wing is white since 44: in the shade it was a dark blue shape before the snow (look-42-gulls).

Look at this in Unreal: a harbour from 200 m with a ship that arrives and leaves (gulls must not fly through its masts or the cranes); a square of a town with the camera low, until the pigeons fly and come down on chimneys; the same places at dusk; frame time with `-RvAnimals=0` and without.

Since version 43 the pigeons of a square live on its largest free spot (`FlockSpot` in `town.h`): not in a stall, a bench or the bandstand, and not close to the street. The people of the square choose no place there, so they chase the birds up less often: measured without Unreal, the birds sit 71% of the day instead of 61%. Pigeons and people on a square stand on its paving, which follows the land; until 42 they floated up to 70 cm above it.

The picture `42-pigeons` of version 42 showed no bird, and its check said that all was well, because it did not look for birds. Very likely they were flying, above the camera. Now `birds NAME HOUR NUMBER METRES` in `looks.cpp` keeps them on the ground (`ARvWorld::bTame`), waits until so many pieces of that name are given to the graphics card there, looks at their middle, and fails when too few are in the picture, or none. A bird behind a tree still counts.

shortcut: no pigeons on a square where a house within 45 m stands higher than 39 m above it, because they would have to fly between towers. Gulls and deer don't look out for other ships or single trees.

Picture: project file riverfold-art/unreal-animals/birds-and-deer.jpg.

## A lived-in look (version 42)

Joris, 2026-12-31: "the sidewalks where the houses touch the street are super clean.. like playmobile, maybe a little bit more dust and fading paint here and there? not too much", "some grass growing against walls, some vines". And "yes" to: old districts look more worn than new ones. Not built in Unreal when this was written.

| What | How | Switch |
|---|---|---|
| Dust and splashes at the foot of walls, green where it stays damp, thin lines of rain, soot, bleached paint, and in old houses a few flakes that are gone | `M_Art`, up to 140 m away, not on glass, metal, lamps, leaves and roofs | `-RvNoWear` (also takes the grass and vines away) |
| Dust on pavements at the side of the houses and in the gutter, stains, a few darker slabs, moss in the joints | `M_Pavement`, up to 140 m away | `-RvNoStreetWear`, with the repairs in the asphalt |
| Grass and weeds along walls | `art::Overgrow` in `yard.h`, never before a door | `-RvNoWallGrass` |
| Vines that turn red in autumn and are bare in winter, and ivy | the same, never before a window or a door | `-RvNoVines` |

How worn a building is, 0 to 7, comes from its age, its seed and its place (`FBuilder::WearOf`): nothing in the first three years, most after 70 years, a bit less in the middle of a town. More grass and vines come with it, and what was there stays. The toy world has none of this, and the desert has no grass and no vines. Since version 44 houses on posts in the rainforest have both too: grass along the edge and below the veranda, vines from the ground up the sides and the back.

The wear needs no memory of its own. It travels in the fourth number of each instance, together with the kind of thing (`FBuilder::Add`): 3 bits for the kind, 3 for the wear, 14 for the height of the foot, and since version 43 2 for a town or a city. **Whoever reads that number must take `% 8` for the kind**, as `M_ArtGlass` does. The width of a pavement is the red of its corners (`RvLines.cpp`).

Cost, counted in the oldest district of a large map (year 2020): 13 percent more pieces within a view from 100 m, 0.5 percent more triangles drawn, no shadows of grass; a square of 256 m takes 75.5 instead of 72.3 ms to put together in the background. The materials were not measured: compare a street from 10 m with and without `-RvNoWear` at Low and Medium. Grass at walls goes away with the smallest things, vines with the middle ones (`DetailOf`).

Three new pieces, `WALL_GRASS`, `WALL_WEEDS` and `VINE`, 1449 in all with the four of the deer: **all assets again**, also the winter shapes. Only the first number of `far_data.cpp` changed.

Look at this in Unreal: an old street from 5 m at noon and after rain, the same in snow, a wall with a vine in summer, autumn and winter, a new district, and the toy world, which must be as clean as before. If dirt begins too high or too low on walls at a slope, the height of the foot in `FBuilder::Add` is the place.

**Stronger since version 43.** The first real picture (look-42-worn) showed much less of it than the chosen one (lived-in.png). Everything was there, but at noon the sun is so bright that the film shows only half of each difference: a slab that is 20 percent darker went from 215 to 206 of 255, and in the chosen picture from 180 to 163. So dirt and dust are 1.4 times as strong (the number 1.4 in `M_Art` and in `M_Pavement`; 1 is as before), and the stones of pavements and kerbs are 14 percent darker, because in the sun they were nearly white. Materials again. Look at the same place, and at a city towards evening, where it must not be too much. When noon itself becomes darker, go back to about 1.2.

shortcut: a pavement does not know the age of its street, so it is equally dusty in old and new districts. Change this when streets keep the year they were built.

Picture: project file riverfold-art/unreal-life/lived-in.png. It was drawn in Blender from a saved game, with the same sums as the materials.

## More dust and rougher surfaces in cities (version 43)

Joris, 2026-12-31: "the dust and textures of a city can be a bit more". The lived-in look above, stronger where more people live. Not built in Unreal when this was written. Only materials and code: **materials again**, no new pieces.

| What | Where | At Low and Medium |
|---|---|---|
| Wider and darker dust at the foot of walls and houses, more soot, lines of rain, stains, dark slabs, dirty kerbs, cracks and repairs | `M_Art`, `M_Pavement`, `M_Road`, up to 110 or 140 m away | yes: only other factors in sums that were made already |
| Grain of plaster, brick and stone, spots and cracked slabs, up to 40 m away; small stones, dust and dark stains on asphalt and paint, up to 110 m | the same, behind the number `Grit` | no: `Grit` is 0 there, and the branch is skipped |

`RvDustAt` says how much: nothing in villages (less than 1000 people) and outside towns, half in towns, all of it in cities (4000 or more). Nothing in the toy world. It travels in the fourth number of each house (`FBuilder::Add`), in the green of the corners of a pavement and in the last two bits of the fourth number of asphalt (`RvLines.cpp`). `-RvNoCityDust` gives version 42.

How strong a city is: the 0.25 behind `city` in the three materials, which makes 0.5 for a city. For "clearly more" in the picture, write 0.5 there in all three.

Look at this in Unreal: a street in a city from 3 m and from 30 m, whether the grain flickers when the camera moves, the same street after rain and in snow, a village and the toy world, which must be as before, and the frame time in a city from 10 m at Low, Medium and Ultra with and without `-RvNoCityDust`. The materials were compiled as HLSL with glslang, and the numbers that they get were counted in a village, a town and a city; the cost on a graphics card was not measured.

When a village becomes a town, or a town a city, its streets, houses and lawns are made again in the background (`ARvWorld::UpdateLines`). A town that shrinks keeps what it has until something else changes there or the game is loaded.

Picture: project file riverfold-art/unreal-life/city-dust.png, drawn in Blender with the same sums.

**After the real pictures of 43** (look-43-city, look-43-village-near). Materials again, no new pieces:

- A village street (`busy` 0 in `M_Road`) has a quarter as many repairs, a third as strong, no filled trench and hardly a crack. They were there since version 37, only never looked at from so near. `-RvNoCityDust` now makes cities as quiet as that.
- In towns and cities a dark, uneven line of dirt lies where the wall meets the pavement, 6 to 36 cm wide, with a paler one before it, and the foot of the wall is darker. The brown of before was there, but at noon it was hardly seen on pale stone. Compare `look 43-city` again.

## Houses that show their decade (version 44)

Until version 43 a shop, a block of flats or an office of 2020 looked like one of 1880. Now `TownArt::periods` lets them follow the year in which they were built (`PeriodOf` in `town.cpp`): until 1920 as before, until 1960 brick with stepped upper edges, and after that light walls with large windows, some offices of glass since 1985. Of the shops 40 and 30 percent are still built in the old way, so that streets keep their steep roofs. Not in the toy world; in the hot world only flats and offices, as its shops are of clay. Switch: `-RvNoPeriods`.

**No new pieces and no new assets**: the fronts are made of walls and edges that were there. In a saved game most shops, flats and offices of a city change their look at once, because most were built after 1960. Not built in Unreal when this was written.

Look at this in Unreal: a street with old and new houses side by side, their yards and doors, a slope, and the frame time in the middle of the largest city with and without `-RvNoPeriods`.

**Homes** follow the year in the mild world (`HomePeriodOf`, `FlatHome`): gable, wing and garden houses, cottages, rows, villas, inns and workshops. The other worlds keep the homes of their own.

- 1920 to 1960: the same houses in plain brick or plaster, mostly with tiles, few shutters and flower boxes.
- Since 1960: every villa and a third of the other homes get a flat roof, large windows and often a terrace, and many a garage with a drive of slabs to the street (`FlatHouse`). They stand on the plot of the old house, so gardens and fences fit. The others keep their steep roof, with light walls and no shutters. Solar panels on some since 2005.

In Unreal, look at a door above a slope (its steps begin before the porch), a garage on a slope, a row between two others, and a village from 1 km: a third of its new homes no longer have a red roof (the picture still shows half). To change that part: the 1 / 3. in `FlatHome`. Picture: homes-in-three-periods.png.

**Shops of villages** (less than 1000 people, `TownArt::village`): three of four are now one floor high, below a steep roof, instead of the shop of a city (`RuralOf`, `VillageShop`). A baker with a wide chimney and tables; a general store of boards with its gable to the street, barrels and sacks; and a smithy with large doors, that is a garage with a petrol pump and tyres when it was built since 1925, with roller doors since 1960. In the cold world they are of logs. Not in the hot and the toy world. Built from the parts of stations and industries, so no new assets. Switch: `-RvNoVillageShops`. Picture: village-shops.png.

Gardens behind houses now also keep away from industries inside a town, such as the water towers of the desert (`YardFor`).

When a village grows past 1000 people, the day its streets are made again (24baaf1bf) these shops become shops of a town, all at once.

**People and doors**: `RvTraffic.cpp` and the building sites asked for a building without its period, so since the first step above people would have walked into walls beside the new doors. `RvTownArt` now sets the period and the village itself, for all who ask. In Unreal, look at people who go into a new shop.

**Towers** have four designs instead of one (`Builder::Tower`): the glass tower with a lift, a coloured one that gets narrower twice, two slim ones with the door between them, and since 1995 one with gardens before its windows. The same switch, and again no new pieces. The toy world keeps the first one. A city still builds few towers: that is a rule of `town_plots.cpp`, not of the picture. In Unreal, look at the skyline from 1 km too, where the last design is the heaviest: 446,000 triangles with 15 floors, the old glass one 397,000 (it had 794,000 before most balconies were left out). Picture: towers.png.

**The skyline from far** (`TownArt::panels`, `JoinPanels`). Nanite draws a far tower with few triangles, but with at least one packet of about 128 for each piece, and each bay was a piece. A house or shop has about 11 pieces beyond 1.3 km. Counted with 15 floors:

| Tower | pieces beyond 1.3 km, before | now | least triangles, before | now |
|---|---|---|---|---|
| glass | 428 | 176 | 53,000 | 21,000 |
| stepped | 556 | 253 | 63,000 | 29,000 |
| twin | 456 | 214 | 57,000 | 26,000 |
| gardens | 476 | 260 | 54,000 | 31,000 |

So 100 towers in one view go from about 48,000 pieces to 23,000. Bays that are alike are now one piece of 3 x 4 or 1 x 2, plain edges of flat roofs run over some bays, and roofs lie in larger slabs. It is the same picture from close by and from far, so nothing changes with the distance. **Five new pieces** (`GLASS_PANEL` and after): 1515 in all, **all assets again**. The triangle numbers are an estimate from the size of a Nanite packet; nothing was measured on a graphics card. To measure: a flight 1 to 3 km from the largest city, with and without `-RvNoPanels`. The simple far shapes of `-RvFarTowns` stay off, and the large pieces have none.

One thing does change: at night a glass tower lights three bays of a floor together where they are one large piece, because their glass touches (`ShapeOf` counts that as one window). Windows with frames keep a light of their own.

**The rest of the town in large pieces** (`PanelKinds`, the same switch `-RvNoPanels`). Flat houses since 1960 are built of bays as flats are, so they had about 60 pieces from far away where the old ones have 11, and the whole city needed a quarter more than in 42. Now bays that are alike are one piece for flats, shops, flat houses and brick works too: three beside each other, or two or four above each other, with their foundations and flat roofs. Foundations and the edges of flat roofs end at 3,500 m (1,750 m at Low), where they are smaller than three pixels (`-RvFarSmall` brings them back). A foundation that shows more than 1.3 m above the land, on a slope or under the end of a bridge, is a `TALL_FOOT` and never ends. To look at: a town on a slope and the end of a bridge from 2 km at Low, with and without `-RvFarSmall`. **Twenty-one new pieces, 1548 in all, all assets again.** The same picture to the eye: a flat, a villa and brick works rendered with and without differ by 0.03 of 255. Each kind of piece is a component in each square of 256 m, so eight more shapes that seldom fit were left out: they saved 5 pieces for each component. A building takes 0.025 instead of 0.009 ms to put together, on a worker.

**Cities of the other worlds** (`RvRegions`, `-RvNoRegions`; 1576 pieces in all). The largest city of nfull-2020 as it would be in the cold, the desert and the rainforest (`WORLD=1` or `2` for Game/Check/scene), at Ultra, without | with the buildings of the region. Counted, not measured:

| World, height | M triangles drawn | pieces in view | components in view | pieces around the camera |
|---|---|---|---|---|
| cold, 500 m | 12.9, 13.5 | 45,900, 39,600 | 1,370, 570 | 1.11, 1.19 M |
| cold, 3 km | 5.0, 5.1 | 273,600, 307,200 | 8,160, 4,160 | 1.03, 1.23 M |
| desert, 500 m | 5.9, 5.2 | 38,900, 34,400 | 780, 420 | 1.43, 1.36 M |
| desert, 3 km | 3.7, 3.7 | 355,700, 337,400 | 5,290, 2,840 | 1.48, 1.49 M |
| rainforest, 500 m | 9.3, 7.9 | 50,500, 38,300 | 870, 560 | 1.15, 1.07 M |
| rainforest, 3 km | 3.8, 3.3 | 277,500, 244,700 | 4,950, 3,350 | 1.04, 1.05 M |

The first count said 40% more for the cold world. That was the count: it took a roof that is stretched in one direction as stretched in all (`Wide` in Game/Check/count.cpp now looks at each axis), so numbers of stretched pieces in older tables are too high. Slates have lost their sides, which stand 8 mm from the next slate: a slate roof has a quarter fewer triangles, in all worlds.

The cold world is the heaviest, because its steep roofs are large and made of slates: still below a wood of beeches (7.5 M at 100 m) and not far above the mild city (14.8 M at 500 m).

Counted in nfull-2020 at Ultra (Game/Check/count.cpp), 42 | 44 before | 44 now. An estimate of what is drawn, not measured on a graphics card:

| Place, height | M triangles | pieces in view | components in view | shadow casters | pieces around the camera |
|---|---|---|---|---|---|
| largest city, 100 m | 6.5, 6.5, 6.7 | 3,500, 3,700, 3,400 | 278, 290, 304 | 2,700, 2,700, 2,500 | 1.26, 1.56, 1.10 M |
| largest city, 500 m | 15.2, 14.7, 14.8 | 56,700, 55,200, 46,300 | 1,370, 1,290, 1,450 | 53,100, 50,300, 41,400 | 1.25, 1.55, 1.09 M |
| skyline, 3 km | 6.1, 6.3, 5.7 | 303,800, 384,300, 254,700 | 8,590, 6,710, 8,390 | 302,100, 382,700, 253,100 | 1.15, 1.56, 0.99 M |
| station, 100 m | 0.8, 1.0, 1.0 | 450, 490, 490 | 71, 75, 75 | 320, 360, 360 | 0.62, 0.80, 0.50 M |
| wood, 100 m | 7.5, 7.5, 7.5 | 334 in all three | 13 | 330 | 1.33, 1.79, 1.07 M |
| wood, 3 km (towns behind it) | 2.4, 2.5, 2.3 | 78,000, 91,500, 66,100 | 2,350, 2,000, 2,400 | 77,900, 91,400, 66,100 | 0.90, 1.24, 0.77 M |

Stations in that world have one platform. A built sample of a large one has about 450 to 630 pieces and 1.0 to 1.3 M triangles, a third of them trees and the canopy; nothing there is new since 42.

The heaviest, most first: **wood** beeches (two thirds), oaks, birches. **City from 100 m** oaks, brick windows, paving of squares, foundations and roofs of shops, balconies. **From 500 m** terraces in gardens, flat roofs, foundations, brick and plaster windows, oaks. **Skyline** beeches and oaks, edges of flat roofs, foundations, balconies, windows. **Station** field hedges, beeches, roofs of works, platform edges.

Looked at and left alone: faces that nobody can ever see, such as the backs of stones in a foundation. They are 15 percent of the 15.9 million triangles of hard pieces (half in foundations). Taking them out would save about 34 MB on disk and hardly any time in the picture, and costs half an hour of one processor for each `dev.sh assets`. Trees: fewer leaves would be seen.

**To measure for 44, the most expensive first** (full-2020, Medium and Ultra, the same kind of build, in turns):

1. `-RvNoPanels`: a flight at 1 to 3 km over the largest city (7744, 8192). The drawing thread and the shadows should win; memory in the log too.
2. `-RvNoWear` and `-RvNoStreetWear`, then `-RvNoCityDust`: a street from 10 m. Only the materials cost here, and it was never measured.
3. A wood from 100 m (1800, 5400) at Medium and High: 7.5 million triangles, as much as a city. No switch: compare with the calm trees of Low.
4. `-RvNoLimbs`: a crowded platform from 15 m, at High and Ultra only.
5. `-RvNoPeriods`: the skyline once more. It says what all new buildings cost together.
6. `-RvNoHedges`: fields from 100 m. `-RvNoBaskets`, `-RvNoAerials` and `-RvNoToyTrains` only when something is left over: each is a few pieces.

Picture: project file riverfold-art/unreal-life/houses-in-three-periods.png. What stood where before: houses-by-place-and-decade.png.

**Homes of the other worlds** (`WorldPeriodOf`, `NorthHome`, `DesertHome` and `RainHome` in town.cpp, same switch). Joris, 2027-01-01: "both yes", about the picture homes-by-decade-other-worlds.png. Since 1950 seven of ten new homes look like their time, the .7 in `WorldPeriodOf`: long and low wooden houses in the north, white ones with shades in the desert, larger windows below tin in the rainforest. Since 1985: a dark barn beside a room of glass, blocks of clay that cross each other, and houses of brown wood high on posts, where the garden has room for the steps. They stand on the plots of the old ones, with their gardens and drives in the north. The toy world stays as it is, and rows of workers' houses too, because nobody builds them after 1940. No new pieces. Houses on high posts have no grass and no vines, and nobody walks in at their door. To look at: a town of each world that grew after 1985, from a street and from 300 m, and one of the rainforest on a slope.

**Stations and factories** (`NewStation` and `Plant` in town.cpp, `ModernOf` in industry.h, same switch). Joris, 2027-01-01: "both yes". The player still chooses the style of a station; the year in which it was built gives its form: until 1950 as before, until 1985 flat roofs, wide windows and a plain tower with clocks, and after that glass, light wood and bicycles, in the colours of each world. The small stop, the village and the town station have it. The glass hall and the toy world stay as they are. `rv::Slab::year` keeps the year since saves version 16, and platforms of older saves got the year of that save: in `full-2020` all stations look like 2020. `AddPlatform` in RvHomes.cpp hands it on (`-RvNoPeriods`).

Factories, food works, paper works, printers and ports follow the year too: painted halls with roofs like the teeth of a saw since 1950, pale halls with panels for the sun and offices of glass since 1985. Steelworks, power stations and refineries only have new offices. Parts that came later have the year in which they came. Industries that the world began with are 10 to 70 years older than it (`RvOpened`), so a world that begins before 1960 has only old ones. Counted in the full world of 2020, without Unreal: 8 factories take 5692 pieces before and 4172 after, because their walls are made of large panels. No new pieces. To look at: a factory on a slope (its gates and the stones before them), one that grew, and its offices at night. Pictures: riverfold-art/unreal-life/stations-by-year-built.png and factories-by-year-built.png.

**The other worlds** (`Builder::Recolour`, same switch `-RvNoPeriods`): flats, offices, department stores, supermarkets and towers were the grey and brown ones of the mild world in every world. Now each has one of six pairs of colours of its world: painted walls and dark roofs in the north, sand in the desert, bright paint in the rainforest, sweets in the toy world, where flats, offices and towers follow the decades too. The south builds no steep roofs of slate, offices there and in the north have painted walls instead of glass, and spruces, palms or lollies stand before towers instead of birches. Shops and rows of the north get painted boards where their body has them. Steep roofs can be coloured now, so **assets again**. The far shapes of `-RvFarTowns`, which are off, were not made again and keep slate roofs. To look at: a city of the toy world from 1 km, and roofs of the north in snow. Not done: homes of the other worlds look the same in all decades. Pictures: riverfold-art/unreal-worlds/streets-north.png, -desert, -rainforest and -toy.

## Streets that fit the place (after version 42)

Joris, 2026-12-31: "just to create some diversity for financial districts and small towns". The people came first (above); this is the street itself. The places are the same three, `RvFolkAt`, asked once for each square of 64 m. Not built in Unreal when this was written. Switch: `-RvNoDistricts`; `-RvNoFolk` takes it away too.

| Where | What | In |
|---|---|---|
| offices | lawns become paved squares with a fountain, a statue or a tree in the middle, benches, planters and tables; no goals, washing or vegetables | `Green::Plaza` in `yard.cpp` |
| offices | stone planters, benches, bicycles, and at one of four sides of a street a clock on a post | `BuildPavement` |
| village | a green with a pump, a tree with a bench around it, a notice board and tubs with flowers | `Green::Pump` |
| village | tubs with flowers, benches, milk cans until 1970, now and then a notice board | `BuildPavement` |
| village | more gardens with vegetables and a wheelbarrow, fewer trampolines and pools | `Gardener::Garden` |
| everywhere else | as in version 42 | |

On a pavement these take the place of some street trees: about half of every third place. Houses of the desert keep their own gardens.

Five new pieces, `STREET_CLOCK`, `BOX_PLANTER`, `FLOWER_TUB`, `MILK_CANS` and `NOTICE_BOARD`, after `VINE`: 1451 in all, **all assets again**. Only the first number of `far_data.cpp` changed. They go away with the smallest things, the clock with the middle ones (`DetailOf`).

Cost, counted in a saved game of 2020: 2 percent more pieces around the offices of a large city, the same number in a village, and no more time to put a square of the map together (128.5 beside 128.1 ms).

Look at this in Unreal: the middle of the largest city from 100 m and from the street, a paved square on a slope (its slabs must lie on the grass without gaps), and a village of less than 1000 people.

Since version 43 a town that passes 1000 or 4000 people changes its lawns on that day.

Picture: project file riverfold-art/unreal-life/streets-by-place.png.

**After the real pictures of 43** (look-43-offices, look-43-village, look-43-city). Code only, no new assets, not built in Unreal when this was written:

- A paved square now lies beside a street: less than `PLAZA_NEAR` (3 m) from its pavement, with a paved way to it and a hedge on the other three sides. Farther away a lawn stays a lawn with trees, flowers or a place to rest.
- Street trees are never poplars any more: their leaves begin at the ground, before doors and shop windows.
- The street in the middle of a village had no lamps, trees, baskets or benches. Its middle lay exactly on the line between two squares of 256 m, and `FBox2D::IsInside` says no for both. `Within` (RvHomes.cpp) gives it to one of them; the same for field entrances and landmarks. Look for streets without lamps in `look 43-village`.
- The walled garden below a water tower in the desert, with its small house, belongs to the tower itself (`WaterGarden` in industry.cpp).

## Baskets on lamps, aerials on roofs (after version 42)

Three new models, so all assets again: `Flower_Baskets`, `Roof_Aerial`, `Roof_Dish`. Only close by (`DetailOf` 3). Not built in Unreal.

| What | Where | Switch |
| --- | --- | --- |
| Two baskets with flowers on a lamp post | six in ten streets of villages, less than half between offices, three in ten elsewhere; not on oil lamps, and not in the toy world, where the lamps have no room | `-RvNoBaskets` |
| An aerial or a dish on a chimney | homes and shops (`DressChimneys`). Aerials from 1952, most from 1975 to 1995, a third of that in 2020; dishes from 1986. In a town all look the same way. None in the toy world | `-RvNoAerials` |

Covers and drains needed nothing: `M_Road` draws them since version 37.

To check in Unreal: baskets hang on the post and not beside it; aerials don't shimmer at 50 m; no aerial in 1950. A house gets its aerial when its square is made again, not on 1 January.

Picture: project file riverfold-art/unreal-life/baskets-and-aerials.png.

## Hedges between painted fields (after version 42)

The land between farms is painted as fields by `M_Land`, and their edges were flat dark strips of 6 m, also up close. Now something stands on them up to 420 m away: hedges with a tree here and there, low walls of stone and wild strips, a kind for each border and other shares in each world, with a gap now and then. No new models; `M_Land` changed, so materials again. Not built in Unreal.

`PaintedField` (Art/src/fence.cpp) is the same sum as in `M_Land`, with the same noise (`LandNoise`), so both lie on each other: change them together. `BuildFieldEdges` makes a square of 128 m, `Hedges()` in RvNear.cpp asks for it and keeps free of roads, tracks, houses, industries, water and the farms' own fields. Below 260 m the painted strip is 2 m wide, from 430 m on 6 m as before. Switch: `-RvNoHedges` (the strip stays narrow then).

In nfull-2020, one look every 1.5 km: 2,133 squares with 48,500 pieces, about 23 in a square; at a busy place 800 within 230 m.

To check in Unreal: hedges stand on the painted strips, also 15 km from the middle of the map; none on a road, a track or in a farm's field; no jump at 420 m (210 m at Low, 294 m at Medium) that catches the eye; speed of the low flight with and without `-RvNoHedges`.

Picture: project file riverfold-art/unreal-life/hedges.png. Its ground is coloured by hand, not by the material.

## Smoke and trails

`Private/RvTrails.cpp`, with the sums of `rvart/puff.h`. They are drawn with the balls that chimneys and trains use, sorted together, and stand still in a pause.

| Switch | What |
| --- | --- |
| `-RvNoShipSmoke` | smoke of ships below 2000 m: dark while they leave, light on their way, none when moored |
| `-RvNoRoadSmoke` | exhaust of buses and trucks below 350 m, and black smoke of a breakdown below 900 m |
| `-RvNoTrouble` | dark smoke of a train (below 1600 m) or ship (below 2000 m) that has broken down |
| `-RvNoSparks` | now and then a spark at the wire of a tram, below 250 m |
| `-RvNoTrails` | white trails behind jets that fly higher than 180 m above the land: the nearest 10, below 7000 m |

Look at this in Unreal: trails must begin and end softly, follow a turn, and not jump when the game goes faster; `-RvSlow` names the part "smoke" when it takes long. A frame has at most about 6000 balls of trails; a jet has about 100.

## Version 35 beside version 33

Counted without Unreal, with `COUNT=` of `Game/Check` (see `count.cpp`), in two worlds of 16 km that computer companies played for 30 years. A piece is one instance; a part is one component, all instances of one piece in one square. "All around" is everything that is shown up to 9 km, also behind the camera: that is what the shadows, the light and the processor see. Pieces of the woods, vehicles and people are not in it; the woods did not change.

| All around the camera at 500 m | parts 33 | 35 before | 35 now | pieces 33 | 35 before | 35 now |
| --- | --- | --- | --- | --- | --- | --- |
| mild, city of 16,000 | 13,153 | 13,789 | 12,828 | 269,000 | 287,000 | 270,000 |
| mild, village | 11,524 | 12,017 | 10,964 | 227,000 | 241,000 | 222,000 |
| mild, farms | 14,569 | 15,204 | 14,007 | 286,000 | 305,000 | 282,000 |
| mild, harbour | 7,036 | 7,337 | 6,641 | 116,000 | 124,000 | 112,000 |
| south, city | 5,584 | 5,794 | 5,420 | 291,000 | 348,000 | 295,000 |
| south, village | 6,011 | 5,952 | 5,517 | 307,000 | 364,000 | 290,000 |
| south, farms | 6,973 | 6,611 | 6,056 | 341,000 | 395,000 | 319,000 |
| south, harbour | 4,778 | 4,550 | 4,174 | 232,000 | 268,000 | 219,000 |
| north, city | 11,217 | 11,760 | 10,922 | 255,000 | 273,000 | 256,000 |
| north, village | 13,197 | 13,734 | 12,560 | 281,000 | 300,000 | 276,000 |
| north, farms | 10,915 | 11,372 | 10,412 | 227,000 | 243,000 | 225,000 |
| north, harbour | 6,126 | 6,374 | 5,616 | 115,000 | 123,000 | 108,000 |
| toy world, city | 11,585 | 12,230 | 11,274 | 272,000 | 292,000 | 278,000 |
| toy world, village | 14,808 | 15,463 | 14,040 | 333,000 | 354,000 | 331,000 |

In the picture itself (60 degrees, 3440 x 1440) a mild city has 3% more pieces at 30 and 100 m, and 3 to 7% more triangles that are large enough to be drawn. In the south a village has 40 to 60% more pieces up to 500 m, because its houses stand on posts and have galleries, but never more than 2,200. The north and the toy world were not counted. All of it is an estimate of work, not of milliseconds.

What grew: trees and paths on lawns, hedges beside roads, and the posts of wooden houses. What was made cheaper:

| Change | What it takes away | To get it back |
| --- | --- | --- |
| Chimneys, dormers, sheds, railings and corners of cornices end at 3,500 m, where they are smaller than three pixels (`art::SmallFromAfar`) | 700 to 1,200 parts and 12,000 to 23,000 pieces in the mild worlds, 250 parts and 3,000 pieces or more in the south | `-RvFarSmall` |
| Slabs, paths, terraces, painted lines, furrows and wild verges throw no shadow (`art::LiesFlat`) | half of all shadow casters at 30 m in a mild town, a third at 500 m over farms | `-RvFlatShades` |
| Posts below wooden houses and on roofs of clay end at 1,300 m | 45,000 to 75,000 pieces in the south | |

`-RvTry=before` plays with the first two as before, and `before` is a row of `dev.sh cheap`. To look at: roofs at 3,500 to 4,000 m must not flicker while the camera goes to and fro, and paths in gardens must not seem to float at 10 m.

Materials: nearly everything has `M_Art`; 35 has no new material for pieces. Memory: the 1,250 pieces have 13.96 million triangles, against 13.68 million of the 1,204 of version 33, and at most 0.36 million more for trees without leaves. With the 14.4 bytes for each triangle that Epic gives for Nanite ([Nanite technical details](https://dev.epicgames.com/documentation/unreal-engine/nanite-technical-details)) that is about 206 MB on disk instead of 197. On the graphics card Nanite streams them through a pool of a fixed size. Distance fields and fallback meshes are not in these numbers: `stat Nanite`, `stat DistanceField` and `memreport` in the game tell more.

### What the models weigh (for version 40, counted without Unreal)

`rvart_weigh` (Art/tools/weigh.cpp) counts it again in 12 seconds. All numbers are estimates before packing; the package of 38 takes 1.2 GB on disk.

| | 39 | 40 |
| --- | --- | --- |
| Triangles of the 1435 pieces and the other models of trees, million (plus the trees `_One`, which were not counted) | 17.8 | 17.5 |
| The same on disk at 14.4 bytes each, MB. On the card they come through a pool of a fixed size | 257 | 252 |
| **Shapes for the soft light** (mesh distance fields), all steps, MB | **1444** | **592** |
| Of these always on the card, MB. The finer ones come and go in a store that the engine wants to keep near 256 MB | 57 | 21 |
| Materials that a usual game loads for models of Nanite: M_Art, M_Grass, M_GrassWind, and until 39 M_ArtBare and M_Model | 5 | 3 |
| Materials made for tests only: M_ArtLeaf, M_ArtLeafLit | 2 | 0 |

- **The shapes for the soft light were the largest part by far**, and nobody sees them: only the light that bounces and the shade below things use them, not the shadow of the sun. Every hard piece had them at 1.5 times Unreal's usual fineness, which is also the border from 128 to 256 steps along a side. So a house of 10 m had steps of 4 cm. Now each piece has the usual fineness (8 cm for that house), unless more than a fifth of its surface would then lie on something thinner than a step ([Unreal: thin walls need finer ones](https://dev.epicgames.com/documentation/unreal-engine/mesh-distance-fields-in-unreal-engine)): 278 pieces, such as roofs with tiles and huts on posts, stay as they were. So do pieces longer than 25 m. The rule is `art::LightScale`.
- **To look at in Unreal:** the same places in 39 and 40, inside the shade: below eaves, station roofs, porches and bridges. Nothing there may be lighter, and no wall may get spots of light at its foot. `dev.sh assets -RvFineLight` makes the shapes of 39 again.
- **`dev.sh assets` empties `Game/Content/Generated` first**, except the sounds, which only `-RvSounds` makes: old files that nothing makes any more (`SM_House0` to `3`, `SM_Pier`, `SM_..._One`, `SM_..._Light`, `M_Model`, `M_ArtBare`, `M_ArtLeaf`, `M_ArtLeafLit`) otherwise go into the package, because the whole folder does.
- `M_Model` was only left for sleepers, for the train of the test worlds and for the four old trees there. They have `M_Art` now, a little less bright in colour (16% less strong).
- **Left as it is:** textures (the game has one small one); equal pieces (15 sets have the same triangles in other colours; the largest are the snowy trees, at most 4 MB together); triangles, because fewer would save disk but not the card, and bricks are what one sees close by.
- **For the speed thread to measure:** the simple mesh that Unreal keeps in memory beside each Nanite model all the time (`bGenerateNaniteFallbackMeshes`), and how many programs each material costs. If it is worth it, M_Road, M_Pavement, M_Ballast, M_Shoulder and M_Rail can become one.

### Worth measuring first

1. `Scripts/dev.sh cheap first -RvOnly=before+bushes`: what the cheaper things above win.
2. The low flight with and without `-RvNoVerges`.
3. The same with and without `-RvNoGreens`: most of the new trees stand on lawns.
4. The same with and without `-RvNearSlots`: away from water there are now 900 to 3,500 pieces near the camera, where there were often about 100, and without this switch all instances of a piece are sent again when one thing comes or goes. Look at frames longer than 20 ms, not at the mean.
5. A flight over a town of the rainforest with and without `-RvFarTowns`. It won nothing in the mild world of version 30, but the south has the most pieces, and nobody has flown there yet. If it wins less than 0.5 ms there too, the far shapes can go.

## Speed of a low flight

Version 30 has 80 fps on average and 67 in the low flight, version 28 had 81 and 66. Written without Unreal, so nothing here is known to be faster yet: these are the savings that are worth a measurement, each with its own switch and off by default.

Counted with the stand-in at 160 m over the largest town of the rich save. An "object" is one component with instances of one piece:

| What is shown | objects | instances |
| --- | --- | --- |
| squares within 330 m, with all details | 1,193 | 40,518 |
| squares up to 1,300 m | 353 | 11,978 (14,144 before) |
| squares up to 9,000 m | 2,298 | 29,759 |
| things of `RvNear` | | up to 3,067 |

Already saved, without a switch: hedges around fields are laid in pieces of 6 m where the land is straight. The same hedge, 722 + 188 pieces instead of 3,076.

| Switch | What it does | What it takes away in that place | What may be seen |
| --- | --- | --- | --- |
| `-RvFarTowns -RvFarWorks` | one simple mesh for each square beyond 1,300 m | 2,193 objects and 28,332 instances | colours or roofs that jump at 1,300 m |
| `-RvLightFrom=1.5` | things with a radius below 1.5 m stay out of the distance fields, so out of the light that Lumen bounces. Epic advises this for instances that matter little | about 10,100 of the 40,518 near ones | slightly lighter corners behind small things |
| `-RvShadowFrom=0.75` | things with a radius below 0.75 m throw no shadow, also the arms and legs of people | about 1,900 near ones, and shadows that are drawn anew each frame because they move | flower boxes and lamps on walls without a shadow, from close by |
| `-RvNearSlots` | when one thing comes or goes, only its own instances are sent, not all instances of the same piece. Each instance that is put again also makes its part of the shadows new | about 80 instances in each look instead of 520, three looks in a second | nothing; look for things that stay behind or are missing |
| `-RvNoFarRails` | railings of bridges and stones on the edge of flat roofs end at 1,300 m | 3,864 instances and 35 objects (most of it is also saved by the far meshes) | bridges without a railing from afar |
| `-RvDetail=0.7` | details end at 230 and 910 m instead of 330 and 1,300 | 396 objects and 4,399 instances near, a third of what `RvNear` puts again | windows and flowers that appear closer to the camera |
| `-RvCropsNear` | crops end at 330 m; the ground keeps their colour | 4,684 instances | fields that turn smooth |

Shadows of Nanite are always drawn, however far away: a cull distance for shadows does nothing for our pieces, so leaving out the shadow by size is what remains.

### What costs what, in one run

`Scripts/dev.sh costs NAME` (a test with `-RvCosts`, about 20 minutes) flies the low flight again and again, each time without one part of the picture (trees, grass, houses, only the far houses, shadows, clouds, the sun, Lumen) or with another setting, and stands still over the town for two seconds. The usual picture comes back after every fourth. The table in `Saved/Tests/NAME.txt` gives what each saves; the first line says below which number a saving means nothing. The code is `RvCosts.cpp`; a part can be added there with one line. The numbers to keep are those of a Development package, compared only with each other.

This run comes before the twelve below, and says which of them are still worth doing.

- **The low flight does not pass over a town.** It crosses open land 1.5 km from the middle of the town, so houses count little there and trees, land, shadows and light count most. The counts above are of another place.
- **The sun stands still in all tests, but not in play.** Epic says that a light that turns makes all its shadows new. So a flight in play can be slower than every number in the README. The rows "the sun moves" show how much. If much is lost, and the rows with steps win it back, `-RvSunStep=0.1` turns the light a tenth of a degree at a time, about twice in a second. Look then for a jerk in the frames and for shadows that jump, most of all when the sun is low. Epic also says that such steps make some frames slower than others; the column "99% below" tells.
- **The far shapes** (`-RvFarTowns -RvFarWorks`) can never save more than the row "the same, only the far squares", because that leaves these squares out altogether. Measured in version 30: they win nothing over the usual test world. The only place where they could win is an old game with many large towns in view: run `costs` there once, with `-RvOpen=NAME` for a saved game of the test folder. When that row stays below 0.5 ms, they are taken out of the game, with `Art/src/far_data.cpp` and `rvart_bake_far`.
- A setting "one step lower" that saves more than 0.5 ms and that nobody sees in a picture side by side is the cheapest gain of all: it goes to `RvScreen.cpp` or `DefaultEngine.ini`.

### What can become cheaper, for version 34

The low flight went from 14.0 to 14.3 and 14.9 ms of the graphics card in versions 30, 31 and 32. The code between them was compared: the land, trees, houses, materials and settings are drawn the same, and the test world is the same (288,903 trees, 16,736 houses, 166 industries). New in the picture of the test are only the line with news (`-RvNoTicker`) and the kinds that are drawn once while loading (`-RvNoWarm`). Measured on Aurora in turns, 32 and 33 are equal (60 to 63 fps): the loss was a difference between sessions.

The first `costs` run (version 33): trees cost about 5 ms in the flight, of which about 3 ms are their shadows, and nothing over the town; the sun with its shadows 5 ms; a sun that turns 2 ms more, and nothing more when it turns in steps of 0.1 degree. The usual pictures differed by up to 3.6 ms, so all smaller numbers of that run say little.

`Scripts/dev.sh cheap NAME` (a test with `-RvCosts=cheap`, about half an hour) measures only the settings below, each beside a usual picture, and all of it twice; "All rounds together" at the end gives the mean and how far the two rounds differ. The numbers are of the middle half of the frames, so that another program that wakes up counts less. It keeps a picture of each, always from the same place at the end of the flight: `Saved/Tests/NAME-02-....png`, beside the usual ones (`-as-usual`). The whole run, `dev.sh costs`, has the same rows at its end, and pictures too. The table first says what each variable was: when it already had the cheaper value, that row does nothing. In play: `-RvTry=history` or several, `-RvTry=history+rays+leaves`.

| Word | What changes | Where it could be seen |
| --- | --- | --- |
| `history` | the picture that smooths the edges is kept at the size of the screen, not at twice that size ([Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/temporal-super-resolution-frequently-asked-questions-for-unreal-engine): the highest step uses 200%, and that is expensive) | wires, rails and fences while the camera moves |
| `rays` | half the rays and half the steps for the soft edge of shadows ([Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine): 4 to 8) | grain at the edge of long shadows |
| `coarse` | no coarse shadow pages for smoke and fog | smoke in the shadow of a hill |
| `shapes` | shapes are exact to 1.5 pixels, not 1; also in shadows | crowns of trees half way |
| `leaves` | no reflections on leaves ([Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine): hard to see) | trees against a low sun |
| `places` | light from around is measured every 24 pixels, not 16 | dark corners, under eaves |
| `beside` | the same picture, but the card does the light beside other work | nowhere |
| `soft` | shadows a little less sharp (a bias of -0.5; the table says what it was) | edges of shadows close by |
| `keep` | the engine keeps the shadows of what moves too, and doesn't draw only what is seen ([Epic](https://forums.unrealengine.com/t/constant-invalidation-of-vsm-dynamic-shadows-in-5-7-0/2686534): since 5.7 it draws them again in every frame, which is cheaper in most games) | nowhere |
| `close` | the finest map of shadows begins 2.5 m from the camera, not 0.6 m | only on the street, right before the camera |
| `reach` | shadows end 10 km from the camera, not 40 km | hills on the horizon under a low sun |
| `budget` | shadows get softer by itself when there is much to draw ([Epic](https://forums.unrealengine.com/t/vsm-cached-page-mode-in-5-8/2843727): made for a demo, and not finished) | edges of shadows that go sharp and soft in turns |
| `glide` | the sun moves as in play; while it does, shadows are less sharp. Compare with `steps`, not with the usual picture | edges of shadows that go sharp and soft in turns |
| `one` | the sun moves as in play; the engine keeps one store of shadows and not two ([forum](https://forums.unrealengine.com/t/virtual-shadows-and-dynamic-time-of-day/2509500): it saves memory when the sun always moves). Compare with `steps` | nowhere |
| `sky` | the light of the sky is not measured again in each frame. Only for the table: in play the sky changes | the whole picture may get dark: then the row says nothing |
| `sun`, `steps` | the sun turns in every frame, or in the steps of the game. Only for the table | see below |
| `shade` | trees beyond 1200 m throw no shadow | woods far away get lighter: look at this one with care |
| `bushes` | hazel and gorse beyond 600 m throw no shadow | nowhere |
| `fine` | shadows use the same shapes as the picture, not one step coarser. Sounds dearer, but [a measurement at Epic's forum](https://forums.unrealengine.com/t/ue-5-7-2-vsm-performance-with-nanite-voxelize-and-r-shadow-nanitelodbias/2706943) of crowns that are cubes from far away, as ours, was cheapest that way | nowhere, or sharper |
| `seen` | no shadow is drawn where nothing receives it. Should be on already: the table then says so | nowhere |
| `distant` | new and still a trial at Epic: far shadows without a store of older ones, which with a turning sun is empty anyway. The table says when our Unreal does not have it | shadows of hills and woods far away |
| `five` | history, rays, coarse, shapes and leaves together | |

Until version 39 there were rows for trees with other leaves (`single`, `lit`, `light`, `lighter`, `trees`). In 38 lighter far trees saved 0.03 ms in the town and cost 1.48 ms in the low flight, so they are gone, with their models. Only Low has simpler trees, and then all of them.

**Two repairs for all assets (Art), always on.** Plants no longer read their roughness from the fourth number of a colour: from far away Nanite makes cubes of them and [keeps the spread of directions there](https://dev.epicgames.com/documentation/unreal-engine/nanite-foliage?lang=en-US), so far woods could shine. And Nanite no longer takes the mean of our texture coordinates (`bLerpUVs`), which are numbers of a kind of paint: a mean of lamp and wall was something else. To check: a wood at 500 m against a low sun has no shine, and windows and lamps of a town at 300 m at night stay whole.

**The steps of the sun are on in play.** `ARvWorld::SunStepFor`: the light waits until the shadow of the top of a tree of 10 m would move by most of a pixel, seen from as near as the camera is to the ground. That is 0.1 degree at most (twice in a second), and at least what passes in a twentieth of a second. `-RvSunStep=0` turns it in every frame, `-RvSunStep=0.1` always by so much. To check: stand low beside a tree at noon and in the evening and look at the edge of its shadow; it must glide. Epic also lowers the sharpness of shadows of a light that moves and brings it back when it rests (`r.Shadow.Virtual.ResolutionLodBiasDirectionalMoving`): when shadows go sharp and soft in turns, set that variable to the value of `ResolutionLodBiasDirectional`.

**Half an hour is long, so measure in two parts.** `-RvOnly=` takes some of the words, about a minute each. The table is written after every row, so a run that is stopped tells something too.

- `Scripts/dev.sh cheap trees -RvOnly=bushes+fine` for the woods.
- `Scripts/dev.sh cheap sun -RvOnly=steps+glide+one+keep+distant+close+reach+rays+coarse` for the sun and its shadows. The sun stands still in the rows without `steps`, `glide` or `one`; whoever wins there is measured once more with a sun that moves, by `dev.sh test NAME -RvTry=WORD`.

**What the 5 ms of the sun are.** The full run has two new rows for that: "the land without shadow" and "all that drives and moves, without shadow", beside those for trees and houses. What is left of "no sun at all" after these four is the work on each pixel: `rays` is the row for that. The land is not made of Nanite, so its shadows may cost more than its size suggests. When it saves more than 0.5 ms, only its large pieces (or those within some kilometres) should throw one.

The full run has one more new row, "the land in one colour": what the colours of the land (`M_Land`) cost at most. Above 0.5 ms it is worth to make that material cheaper; that can be done without changing a pixel.

A word that saves at least 0.3 ms, more than the first line of the table calls noise, and that nobody sees in the pictures becomes the standard in `DefaultEngine.ini` or `RvScreen.cpp`. None of this was built or measured in Unreal when it was written.

### Work that nobody sees, for version 36

The same picture with less work: no fewer trees, no lower sharpness, no weaker light or shadows. All of it is on, and each has a switch for the way of version 35. None of it was measured in Unreal when it was written.

| Word in the table, switch | What version 35 did | Now |
| --- | --- | --- |
| `ground`, `-RvAllLand` | every pixel of the land worked out fields, pastures, marsh, rock and fine blades, and the sea its waves, also where none of it shows | only what shows. The colours are the same to the last digit in 600,000 places (`Game/Check/far/same.sh`), with half the random numbers for land beyond 300 m (197 to 100 a pixel), and 36 instead of 68 for the far sea. Lamps and windows are left out where there are none, and windows by day |
| `again`, `-RvSendAll` | when one house changed, all pieces of its square were put again; when one wagon moved, all pieces of its kind; and a square of trees that was asked again sent every tree; and when any station changed, every square with a platform or yard was worked out again. What is put again gets a new shadow | only pieces that changed or moved, and only squares with a platform of a station that changed or within 60 m of the change |
| `hidden`, `-RvAllDrawn` | platforms, bodies of halls and the sea were drawn behind hills | the engine leaves out what is hidden. Roads, rivers and other things that move towards the camera are still always drawn |
| `deck`, `-RvDeckAnew` | the material of bridges and high pavements moves a little towards the camera, so the engine drew their shadow anew in each frame | the shadow stands still and is kept ([Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine): "Rigid") |
| `unseen` | all four together | |

**After version 37: one tree or one house** (not built or measured in Unreal). In 36 a square kept the *kinds* of pieces that stayed the same, but a kind in which one thing came or went was cleared and put again as a whole: with one felled tree all spruces of 512 by 512 m, and their shadows. `ARvWorld::OnlyChanges` now takes away and adds only what differs (`RvDiffer`), for houses, trees and sleepers. The finished squares of houses are also taken over for at most 1.5 ms in one frame; before, up to eight came at once. `-RvNoOnlyChanges` puts whole kinds again.

| Counted without Unreal, `CHANGE=300` of Game/Check | things sent as whole kinds | only what differs |
| --- | --- | --- |
| the towns of a full world, 15 seconds of play | 15,210 | 1,507 |
| trees, ten roads through woods in that world | 26,758 | 5,278 |

This is the likeliest cause we know of the freeze while drawing a road, but nobody has seen it in a measurement. The rules are not it: with the rules of 37 a road takes at most 7 ms, looking ahead at most 4 ms, and a step that a click may have to wait for is 1 to 3 ms, at most 44 ms in 400 steps of a world of 2020. The squares of all stations are already made again only where a station changed (d347b341, in 36).

To check: fell trees with a road, let a town grow, build a station beside houses, lay a track beside a track. Nothing may stay behind, stand twice or have the colour of another house. In `slow.txt`: "homes" and "plants" in "slow parts", with and without the switch.

Three trials, off in play:

| Word | What changes | What to look at |
| --- | --- | --- |
| `store` | `r.Shadow.Virtual.UseReceiverMaskDirectional=0`. Since 5.7 Unreal draws the moving part of the shadows anew in each frame and only where somebody sees it; before, it kept them. [Epic's forum](https://forums.unrealengine.com/t/constant-invalidation-of-vsm-dynamic-shadows-in-5-7-0/2686534) names this variable. It is the opposite of the row `seen` | nothing should differ |
| `fixed` | tells the engine that trees never move ("Static"). My guess: a new square of trees then goes into the store of shadows at once | shadows that stay where a tree was, after a square changed or was cut |
| `both` | the two together | as above |

To measure: **`Scripts/dev.sh cheap unseen -RvOnly=ground+again+hidden+deck+unseen+store+fixed+both`**, about 17 minutes. In the first five rows a negative saving is good: that is what version 36 wins. The summer, the sun and most of the world stand still in this flight, so `again` helps play more than this number. `-RvNearLog` writes how many things a frame were sent again and how many were spared.

Also worth a run, with the switch that is there since version 30: `-RvNearSlots`, the same idea for the small things near the camera.

What to look for: shadows below bridges near and at 1 km; a platform or the sea that comes a frame late from behind a hill; wagons and cars without a smear when they stop; one new house in a town changes only itself; a station of another company has the right colour and style after a few seconds; a footbridge gets longer when a platform is added.

Looked at and left alone: the search for squares of trees takes 3 millionths of a second (it now visits only the edge, as tidying); roads and tracks, the year and the seeing through do nothing when nothing changes.

### Everything of 35, 36 and 37 beside version 33

Counted like the table of version 35 above, with all models up to the great works, and after the savings below. Triangles are only those large enough to be drawn (an estimate), in the picture; shadow casters too. Parts and pieces are everything around the camera. The things of `RvNear` (banks, fences, shores) are not in it.

| Place, height | M triangles 33 | now | shadow casters 33 | now | parts 33 | now | pieces 33 | now | |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| mild, city, 100 m | 5.40 | 5.81 | 2,800 | 2,400 | 13,900 | 14,000 | 310,300 | 331,200 | +7% |
| mild, city, 500 m | 14.34 | 14.98 | 49,800 | 47,600 | 13,400 | 13,400 | 298,900 | 310,800 | +4% |
| mild, village, 100 m | 7.52 | 8.09 | 2,200 | 2,100 | 6,400 | 6,300 | 121,000 | 122,300 | +1% |
| mild, village, 500 m | 5.06 | 5.55 | 10,900 | 11,400 | 6,600 | 6,400 | 122,100 | 121,600 | -0% |
| mild, farm, 100 m | 1.09 | 1.19 | 420 | 390 | 14,300 | 13,900 | 285,700 | 289,800 | +1% |
| mild, farm, 500 m | 1.76 | 1.87 | 4,300 | 4,200 | 13,700 | 13,300 | 272,200 | 274,300 | +1% |
| north, city, 100 m | 5.13 | 5.38 | 2,800 | 2,400 | 11,900 | 12,000 | 281,400 | 303,400 | +8% |
| north, city, 500 m | 14.17 | 14.61 | 49,400 | 47,100 | 11,600 | 11,600 | 272,000 | 284,800 | +5% |
| north, village, 100 m | 7.02 | 7.42 | 2,200 | 2,100 | 5,200 | 5,100 | 105,500 | 107,200 | +2% |
| north, village, 500 m | 5.07 | 5.41 | 11,400 | 11,900 | 5,500 | 5,200 | 107,700 | 107,200 | -0% |
| north, farm, 100 m | 1.54 | 1.58 | 500 | 410 | 11,900 | 11,300 | 266,900 | 265,600 | -0% |
| north, farm, 500 m | 1.98 | 1.97 | 5,000 | 3,300 | 11,700 | 11,200 | 257,000 | 257,500 | +0% |
| south, city, 100 m | 2.38 | 1.64 | 2,300 | 2,000 | 5,800 | 5,700 | 300,600 | 279,300 | -7% |
| south, city, 500 m | 3.76 | 5.21 | 36,800 | 40,300 | 5,600 | 5,300 | 291,000 | 265,900 | -9% |
| south, village, 100 m | 2.41 | 1.77 | 2,500 | 2,300 | 4,000 | 3,500 | 197,100 | 168,200 | -15% |
| south, village, 500 m | 1.19 | 1.17 | 10,800 | 11,500 | 4,200 | 3,700 | 216,300 | 182,500 | -16% |
| south, farm, 100 m | 0.15 | 0.31 | 170 | 380 | 3,800 | 3,300 | 177,200 | 146,300 | -17% |
| south, farm, 500 m | 0.91 | 0.91 | 3,400 | 3,400 | 4,000 | 3,400 | 182,800 | 151,200 | -17% |
| toy world, city, 100 m | 4.85 | 4.93 | 2,700 | 2,500 | 12,900 | 13,200 | 332,900 | 360,900 | +8% |
| toy world, city, 500 m | 13.55 | 13.87 | 49,200 | 47,500 | 12,600 | 12,800 | 318,500 | 336,400 | +6% |
| toy world, village, 100 m | 6.71 | 6.94 | 2,400 | 2,300 | 13,500 | 12,900 | 290,300 | 292,400 | +1% |
| toy world, village, 500 m | 4.53 | 4.78 | 11,400 | 11,300 | 13,900 | 13,100 | 304,000 | 304,000 | +0% |
| toy world, farm, 100 m | 0.88 | 0.97 | 290 | 290 | 11,600 | 11,100 | 266,900 | 272,700 | +2% |
| toy world, farm, 500 m | 0.37 | 0.37 | 840 | 950 | 11,200 | 10,700 | 254,000 | 257,900 | +2% |

What was made cheaper in 37, all without a difference that can be seen:

| Change | What it takes away |
| --- | --- |
| Closed parts of a wooden wall beside each other are one piece | 9 to 13% of all pieces in the south |
| The foundation between two houses is one piece for two or three bays | about 1,000 pieces for each city |
| Curtains and plants behind glass, paintings on walls and the ground of building sites cast no shadow (`-RvFlatShades` brings it back) | 11% of the shadow casters in a city at 100 m |
| Galleries of wooden houses end at 3,500 m (`-RvFarSmall` brings them back) | 2 to 4% of what is seen in the south from high up |

What is left of the growth is nearly all trees, paths and hedges on lawns and trees in streets: without them (`-RvNoGreens -RvNoStreetTrees`) there would be 7 to 11% fewer pieces, and 3 to 20% fewer triangles at 100 m. That can be seen, so it stays. Looked at and left alone: all these pieces share one material (`M_Art`); street wear is only worked out below 110 m; the foundations of cities are the most numerous piece, but without them houses on slopes would float.

**37 beside 35 alone** (35 is 39659041; 37 with the great works, lookouts, windows, streets, slopes and ways in industries; same twelve places, counted 2026-12-31): in towns at most 1% more triangles and, within a kilometre, 5% more pieces around the camera; in the south 9 to 12% fewer. The farms of the mild world were the exception: 14 to 21% more triangles at 30 and 100 m, where the low flight is, nearly all worn ground of the new ways. After the two changes below that is at most 5%. Not in these numbers: what M_Art costs for the varied windows and M_Land for the streets, people at work, and the lookouts (at most one for each km2). They must be measured: the rows `windows`, `streets` and `slopes` of `dev.sh cheap`.

| Change in 37 | What it takes away |
| --- | --- |
| Patches on the ways of industries every 4 m instead of 2; the ribbon below them has no gap | up to 14% of the triangles at a farm from 100 m |
| Walls below the gates of industries on slopes end at 1,300 m | up to 3,600 pieces and 40 parts around the camera |

**What came after 37** (counted 2026-12-31 in `version9_rich.save`): people at work, dressed walls and wear add 31 pieces and 11 parts around the camera at an airport, of 73,800. Dressed walls of stores now end at 1,300 m and tools in hangars at 330 m. Of the houses for other worlds, stores, offices and terminals of the north, the desert and the rainforest have 5 to 78% of the triangles of the mild ones (only the ends of terminals about as many, 2,000 to 2,800); those of the toy world 14% fewer to twice as many, and the end of a terminal seven times (15,800). Toy vehicles have at most 66,500 triangles, the largest ship has 118,000. Nothing here is worth a switch for speed.

**When the speed drops, switch off in this order**, and stop as soon as it is enough. Play one step for ten minutes before the next. First what nobody sees, then what is only seen close by, last what gives the towns their look.

| Step | Switch | What one loses | Row to measure |
| --- | --- | --- | --- |
| 1 | `-RvTry=five` | a little sharpness of shadows and edges | `five` |
| 2 | `-RvNoWind` | grass stands still | `still` |
| 3 | `-RvNoStreetWear` | patches, covers and drains in streets, below 110 m | `streets` |
| | `-RvNoMeadows` | patches, tufts and lanes of a mower on grass between 70 m and 5 km | `meadows` |
| 4 | `-RvNoSlopes` | brambles, walls and steps on banks | `slopes` |
| 5 | `-RvNoWindowDress` | curtains and plants in large buildings: 3% of the pieces of a city | `windows` |
| 6 | `-RvNoVerges`, `-RvNoDitches` | wild grass and ditches beside roads | two flights |
| 7 | `-RvNoStreetTrees` | trees in streets | two flights |
| 8 | `-RvNoGreens` | trees, paths and hedges on lawns: the largest saving, and the largest loss | two flights |

For steps 1 to 6 one run is enough: `Scripts/dev.sh cheap order -RvOnly=five+still+streets+slopes+windows`. A step that wins less than 0.2 ms is not worth its loss: skip it.

### One session on Aurora

No other game or compiler may run, always 3440 x 1440, with the same saved game. Each run is `-RvTest=NAME` with the switch; the file in `Saved/Tests` has the row "low flight". Run the first line again at the end: when it differs by more than 2%, the numbers are not good enough.

| Run | Switches | Compare with |
| --- | --- | --- |
| 1 | none | |
| 2 | `-RvNoNear` | 1: what all things near the camera cost together |
| 3 | `-RvNoShores` | 1: the strip along the water, mostly pixels |
| 4 | `-RvNoFences -RvNoRocks -RvNoVaried` | 1: what version 29 added on land |
| 5 | `-RvNoShipSmoke -RvNoRoadSmoke -RvNoTrouble -RvNoTrails -RvNoWorksSmoke` | 1: smoke |
| 6 | `-RvFarTowns -RvFarWorks` | 1 |
| 7 | `-RvLightFrom=1.5` | 1 |
| 8 | `-RvShadowFrom=0.75` | 1 |
| 9 | `-RvNearSlots` | 1: also the column "longest" and 95% |
| 10 | `-RvFarTowns -RvFarWorks -RvLightFrom=1.5 -RvShadowFrom=0.75 -RvNearSlots` | 1: all that costs little to the eye |
| 11 | the same with `-RvDetail=0.7` | 10 |
| 12 | none | 1 |

Runs 6 to 9 are the ones to keep when time is short. `-RvNoFarRails` and `-RvCropsNear` are only worth a run when 10 is still below 72 fps. At night the lamps count too: two runs with the night switches of `night.md` are enough there.

Where the time goes, in one extra run without switches: `ProfileGPU` once in the middle of the low flight (look at Shadow Depths, Lumen Scene Update, Nanite and Translucency), and `r.Shadow.Virtual.Stats 1` (the number of invalidated pages should be near zero when nothing but people moves). When Shadow Depths is the largest, 8 and 9 matter most; when it is Lumen Scene Update, 7; when the row "render ms" is above "GPU ms", the number of objects does, so 6 and 11.

After that, a switch that wins at least 0.3 ms and that nobody can see becomes the standard, and gets a `-RvNo...` name instead.

What Epic says about this: [Lumen performance](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine), [virtual shadow maps](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine).

## Broken trains and ships, and the sound of road works

- `SmokeTrouble` (`RvTrails.cpp`): dark smoke from the first engine of a train, or the first funnel of a ship, as long as its state is `Broken`. An electric engine smokes from its roof. It comes and goes in about 2.5 seconds. Off: `-RvNoTrouble`. Road vehicles had it already (`SmokeRoad`).
- Road works: a digger that goes on (`near_digger`, up to 160 m) and now and then a pneumatic drill (`near_drill`, `near_drill2`, up to 170 m), at the nearest machine. Silent in the dark, when the machines stand still, and before 1935, when people dig by hand. How loud: `DigLoud` and the row `drill` in `Art/src/nature_sound.cpp`. Run `RvMakeAssets -RvSounds` for the three new files.
- To check: wait for a breakdown (or set breakdowns to many) and fly to it; the smoke stands above the engine, not beside it. Dig up a street in a town by day and come closer than 100 m; with `-RvSoundLog` the drill writes a line. Not built in Unreal, and nobody has listened to it there.

Gardens, courts and shop windows of towns: off with `-RvNoYards`, to compare.

## Lighter shapes for slower computers

The player chooses "Small things" and "Shadows" (Docs/likes.md); `FRvRichness::Of` in RvHomes.h holds what they mean here, and `ARvWorld::TakeRichness` follows a change in play, a few squares in each frame. High differs from Ultra only in how far small things are seen. Written without Unreal: not built, not measured.

| | Low | Medium | High, Ultra |
| --- | --- | --- | --- |
| Trees and bushes | `SM_..._Calm`: a closed soft crown with 420 leaves (`CalmTree`, Art/src/calm.cpp) | full (until version 38 `SM_..._Light` from 250 m) | full |
| An oak | 4,800 triangles | 57,000 | 57,000 |
| Trees end at | 2,400 m | 3,000 m | 3,600 m |
| Shadows of trees, of bushes | up to 500 m, none | all | all |
| Small things | half as far | 0.7 | 0.85, 1 |
| Grass in the wind | no | yes | yes |
| Far towns, industries, stations | as they are (until version 38 one simple shape for each square) | the same | as they are |

What changed in 39, and why, stands in [quality.md](quality.md), "The numbers of version 38".

Counted with `RICH=0..3 COUNT=...` (Game/Check/count.cpp) in the town and the village of nfull-2020, all beside Ultra: parts around the camera 0.05 to 0.16 at Low and 0.05 to 0.19 at Medium; triangles in view 0.6 (close by), 0.2 to 0.5 (500 m) and 0.01 (3 km) at Low, and 1, 0.3 to 0.6 and 0.04 at Medium. Close by, Medium is the same picture as Ultra.

To check in Unreal: all assets again (`-RvThin` makes only the calm and winter models of the trees); `-RvQuality=0` to `3`; change the level in play and see that trees, towns and shadows follow within some seconds without a long frame; calm crowns are closed and don't vanish from far (they share their points, unlike leaves); far towns have the colours of near ones. A measurement of `-RvFarTowns` won nothing on Aurora in version 30, because its processor was not the limit: older ones have to show it.

shortcut: a level change loads the simpler models when they are first needed; ask for them in RvModelsToRead when that shows as a long frame.

## Paths, steps and corners that come by themselves

For the version after 37, all with models that exist: no new assets. `rvart/nook.h` holds the shapes, and `Stops()` and `Stairs()` of RvNear.cpp ask for them. Written without Unreal: not built, not measured.

- **Paths.** `art::FindTrails` looks for the shortest way from a stop to the doors within 140 m, on a grid of 3 m: over pavements, or over open land around houses with their gardens, trees, water, tracks and country roads. Only where that saves more than a quarter of the way and 8 m is there a path, and paths join. They get steps where the land is steep. Of two stops across a street only the older one has them. `RvPaths` gives the same lines each time, so the lawns of `FBuilder::AddGreens` leave room for them; a new stop makes the lawns within 110 m again.
- **Steps and railings.** Iron in the middle of a town and in the toy world, wood elsewhere. They leave a gap before houses, stops, crossings and trees.
- **Corners.** Two at most, at the nearest free places along the street. In a dense town there is often none.

| Save | Paths | Stairs | Corners |
| --- | --- | --- | --- |
| nfull-2020, one look every 1.5 km | 98 stops | 571 streets, 5,900 pieces | 58 stops and depots, 216 pieces |
| bays (1960), the same way | 64 stops | 96 streets, 1,100 pieces | 40, 179 pieces |

Counted at four places of nfull-2020 at 30, 100 and 500 m: at most 12 parts and 61 pieces more in view, and less than 2% more triangles, because lawns get smaller. The near search takes as long as before (slowest step 16 ms). A square of a large town takes 13 to 18 ms longer to put together (70 to 84 ms, and 108 to 126), on a worker.

To check in Unreal: build a bus stop between two streets with a lawn behind it, and see that a path comes and the lawn moves aside; the ground of a path does not flicker with the grass; railings stand on the pavement on a street that climbs; lamps of corners shine by night.

shortcut: a house or road that comes later changes the path at once, but a lawn in the next square only when that square is made again; ask for those squares too when a path is seen through a flower bed.

Picture: project file riverfold-art/unreal-details/before-after.png.

## People up close (after version 42)

Joris, 2026-12-31, asked for people that look more real, without a large change of their style. All of them are our own shapes: nothing of City Sample is used. **All assets again**: 1510 pieces, 53 more. Not built in Unreal.

| What | How | Switch |
| --- | --- | --- |
| Feet slid over the street, 8 mm in each frame | a foot that carries stays where it landed, in bends and on slopes too. The knee follows from the hip and that foot (`Steps` and `Doll::Leg` in Art/src/life.cpp). At the end of a way both feet come together, and somebody who turns on the spot takes small steps | none: the old walk is gone |
| Arms and feet were stiff | within 45 m, at High and up: elbows, feet that roll from heel to toe, shoulders against the hips, a head that turns and nods | `-RvNoLimbs`: as at Low and Medium |
| People who stand | they shift their weight from one leg to the other, look around with the head first, look at a watch, a telephone (since 2005) or a newspaper (until 2010), or put a hand at their side | also `-RvNoLimbs` |
| Clothes were the same in each season and nearly each decade | long dresses until 1920, brown and orange from 1966 to 1979; T-shirts, summer dresses and short sleeves in summer; coats with a scarf in winter, and quilted jackets with a woollen hat since 1980 | `-RvNoWardrobe` |
| Proportions | shoulders that slope, a waist, coats and skirts with room for the knees | none |

Season: `LifeView::warm` beside `cold`, by the calendar. In the south it is always warm; the toy world has no seasons.

New pieces, after `ROOF_DISH`: five bodies (`BODY_LONG` to `BODY_SCARF`), nine limbs, a telephone, and all 19 bodies in two, `BODY_CHEST` and `BODY_HEAD`. The last ones make themselves from the whole bodies, so a change of a coat counts for both.

Cost, counted without Unreal: at Low and Medium not one piece more, a platform with 200 people is 206 as before. At High 13 pieces instead of 7 for a person within 45 m; the same platform is 257. The sums for 50 walkers take 0.11 ms instead of 0.05. The most that people in the streets may take together went from 1000 to 1400 pieces at High.

To check in Unreal: the walk from the side at 5 m; the step at 45 m where elbows go away; people in the first and the last days of summer; a full station at Low, Medium and High beside version 42.

shortcut: whoever goes around the outside of a bend by somebody's hand drags a foot a little, change this if it is seen. From further away short sleeves look long, and children have no winter clothes.

Clip: project file riverfold-art/unreal-life/people-up-close.mp4.

## Soft people (version 49)

A person was 7 to 13 stiff pieces, so legs went through coats and everybody looked like a toy. Now a body is one piece that bends: `rvart/soft.h`.

- **The body**: the chest and head of before, with trousers and sleeves without joints. Each corner follows one to three of 23 bones; eight of them are strips of the coat, which give way for a knee and fall back a moment later.
- **The walk** is that of real people. `Art/src/walk_data.cpp` has the averaged steps of ten walks from the CMU Graphics Lab Motion Capture Database (104_19, 82_08, 91_22, 113_25, 82_12, 16_15, 39_01, 91_29, 82_11, 120_20), as a mean and six waves for each of 28 movements. CMU says: "free for all uses", also in products that are sold, but the data may not be resold directly, even converted; so the recordings are not here. It asks for the line above in that file and in the credits. `GaitOf` says who walks like whom, easy and brisk. Feet on the ground stay where they came down, as before. 26 clips of 32 frames (walking with a bag, an umbrella, a pram, a dog; standing, talking, reading; sitting, cycling, and the work of `WorkOf`) stand in the texture `T_People`, made by `RvMakeAssets`.
- **The drawing**: an ordinary instance with Nanite. `M_ArtSoft` is `M_Art` and moves the corners with that texture. The instance carries six numbers: two colours in the first three, its motion in the last three (`SoftNumbers`).
- All 19 bodies are soft, as 34 pieces: four more with short sleeves, and eleven with another head (hat, hair, beard, glasses, skin). `LookOf` is the list, and `SoftOf` chooses by the person. All heads of a body share its rows in `T_People` (19 x 832 rows, 8.7 MB; 16,384 rows is the most, so there is no room for another clip or body without a wider table). `-RvNoSoft`: nobody.
- `GaitOf`: each body has its own step (0.46 m for an old lady, 0.67 m for most), its own bend of the back and its own two recorded walks. Skirts are made of the same eight strips as coats.
- What lies on a chest (shirt, tie, lapels, buttons, scarf) follows its shape (`OnChest`). Until then it floated up to 4 cm before it, which one saw from the side.
- `rvart_export` bends them too (`Bend`), with the same sum as the material.
- Left out on purpose: feet slide a little in a bend and in the half second of starting and stopping, and somebody who waits has one habit (a telephone, a hand at the side) instead of several. Who drums or blows a trumpet at a feast is still stiff, and who looks at something turns only their feet.
- Who sits has the coat or skirt on their thighs, and behind them it is drawn together so that it ends on the seat. So people in skirts may sit too, but for those to the shoes.

## Everybody who waits (version 49)

Until 48 nobody stood at a harbour or an airport (`PlatformsOf` left them out), and a bus stop drew one person for each eight units of anything that waited, goods too.

- One rule for every station (`CrowdOf`, rvart/wait.h): all up to 100, then one more for each 10, at most 150. They are spread over its platforms, yards for buses, bus stops, docks and airports (`FRvCrowd` in RvNear.h). Goods are never counted as people, and a truck stop counts goods only.
- Each place knows where 150 people can stand, the first ones nearest to its middle (`CrowdOn`, `BuildWaiting`, `PoseWaiting`), and draws the first so many. So nobody moves when another one comes, and nothing is made again. `InGroups` puts them: alone and in groups of two to five, the first ones with more than two metres between them, and closer only when there is no more room. On a narrow strip there are only pairs. One of five has a suitcase or a bag beside them, seen within 120 m.
- Harbour: below the roof and around it, off the ways of who carries goods. Where no cranes stand, on both sides of the way along the quay. Airport: along the wall before the red line, on grass in the garden, at a pad for helicopters in the corners beyond the blades. When the wall is full, before the doors at the side of the road.
- Room, counted in the tests: harbours 150; airports 100 to 150; a bus stop about 70 on a pavement of 1.6 m, 100 on 2.4 m; a platform of 40 m and 4 m wide only 31, of 70 m 71. Where there is no room fewer are drawn.
- Still nobody: oil rigs and landings on roofs.
- `-RvNoCrowds`: nobody at harbours and airports.

## Who is on board (version 49)

Until 48 a few people were part of the models of ferries, of the first bus and of the shelter at a harbour, and never more or fewer. Now the seats are empty, and `PoseAboard` (rvart/board.h) fills as many places as the vehicle is full: none at 0, and the same ones as long as the number stays.

- On open decks they are the people of `PoseSitter`: they move within 120 m and sit still in one piece (`SITTER_HAT`, `SITTER_CAP`) up to 420 m.
- Behind windows one sees a flat shape of head and shoulders on the glass (`WINDOW_FOLK`), up to 180 m and only on the side of the camera.
- The places come from the models themselves. `rvart_bake_board Art/src/board_data.cpp` notes each `OpenSeat` and looks for all glass at the sides that is large enough, without the front, which the driver has alone. It takes 15 seconds. The test `Boards` says when a vehicle has changed since. 3,800 places in 105 bodies.
- A vehicle shows at most as many people as it has places to see them: an airliner with 300 seats and 50 windows shows 50 when it is full.
- Only with people as cargo, never with mail. Nobody in a vehicle with a model from an add-on, and nobody in a wreck.

## Coach houses and garages (version 49)

`BuildCoach` (rvart/yard.h; models in port_worlds.cpp): beside a house from before 1925 a coach house, later a garage, one of each for the mild world, the north, the desert, the rainforest and the toy world. 3.6 m wide and 8 m deep, the gate 2.9 x 2.8 m and always open, and free inside up to the back wall, where shelves, a wheel or a tyre hang. The test `Coaches` drives a box as large as the largest cart through all ten.

The way is made of pieces of about 1.2 m (`COACH_WAY`) that go down 1.4 m, so that they close the ground on a slope. Measured in three regions with 697 of them: the land rises more than 11 cm above the line of the way at one in four and more than 39 cm at one in fifty. So the floor and the way rise with it, up to 35 cm.

## Sides of tracks (version 47)

Joris chose it on 2027-01-01 from riverfold-art/unreal-life/track-sides-idea.png in the project files. Measured from the middle of the track: ditch at 4.15 m, grass from 3.3 to 6.4 m, poles at 5.75 m, fence at 6.6 m, shrubs from 7.6 to 11 m. No fence where a field of a farm has one already, none in the south. Nothing stands at a platform, on a road, in water, in a town (three buildings within 45 m) or where the land is more than 1.4 m above or below the track: `Full` and `Slopes` decide there.

The poles keep to one side of the whole line, also where its pieces run the other way, and two tracks beside each other have one line of poles, at their outer side. Monorails and maglevs have none. The wires end where a line turns through the angle in `Art.poles`, at a station and at a junction.

Cost, counted in the full world from 30, 100 and 500 m above a line: 156, 430 and 580 more pieces in the picture, about 0.25, 0.25 and 0.05 M more triangles drawn. Not measured on a graphics card.

## Horses and carts (version 47)

`PoseCart` in rvart/road.h (cart.cpp, models in cart_models.cpp), beside `PoseCar`. 6.5 m from nose to tail, `CART_HOLDS`. Horses in the mild and the cold world with a baker's van, a carriage for people or an open wagon with eight loads; donkeys with a shade cloth in the desert; oxen with a roof of palm leaves in the rainforest; a wooden horse on wheels with balls in the toy world. Kind, load, coat and paint follow from `look`. Picture: riverfold-art/unreal-life/horses-and-carts.png in the project files.

An animal walks up to 1.7 m/s and trots above that, except the ox. A hoof on the ground stands still within 0.4 mm for each centimetre (test `Carts`). In a bend the feet slide a little to the side, and for half a second between a walk and a trot. Drivers and passengers are the people of `PoseSitter`, so they follow the decade and are only there within its distance.

Cost, counted: at most 101,000 triangles for a cart with its people and load up close, all in pieces that the far shapes cover. Not measured on a graphics card.

### Horses, donkeys and oxen from the pack

The pack of the deer also has a horse in five coats, a donkey in two and a bull. With its files on the computer they go before the carts within 160 m of the camera; further away, and where the files are missing, ours do. `-RvNoPackCarts` always shows ours. The toy world keeps its horse of wood. Carts, loads, people and the sound of hooves stay as they are.

`PoseCart` lists the animal in `pack` (`art::Deer` with a `Beast`) instead of giving its pieces, and gives a harness that fits it: three pieces, `SM_Harness`, `SM_Harness_Small` for the donkey and `SM_Yoke`. `PACK_BEASTS` in road.h holds sizes, metres of one round of the legs, and how the back goes up and down, so that the harness stays on it. `ReadPack` and `ShowPack` do the rest.

The pack has no trot, but the run of its horse is one: the legs go in pairs, 2.5 m a round. Its donkey gallops above 1.7 m/s, and the ox only walks. In the clips of the pack the hooves slide, on average 2 to 4 cm in a frame at 24 frames a second, and sink up to 4 cm. `PlantHooves` corrects that once, while the clips are read: now 0.5 to 1 cm, mostly when a hoof comes down. Between a walk and a trot they still slide for half a second. Its result was compared outside Unreal with the one in the clip for Joris: the same within 0.03 mm.

shortcut: the pack's animals wear no bridle, and the reins end at the saddle. Hang a bridle on the bone `scull` when somebody misses it.

Look at in Unreal: a town of 1930 from 15 m in the mild, desert and rainforest world, standing at a crossing, walking and trotting; the log line `Riverfold deer: those of the pack, and its horses, donkeys and oxen before carts, and its farm animals`, and how much longer the reading takes (370 ms before, behind the loading picture); what a full street costs with and without `-RvNoPackCarts`.

### Cows, pigs, sheep, goats and hens from the pack (version 49)

Joris, 2027-01-02, after playing: "there is this white lump of meat", "maybe you should use an animal here from the pack". The lump was our own lying cow on a village green (`Green::Paddock`): only its body, without a head, a tail or a colour.

- **Who lists a farm animal only lists its body**: `COW`, `COW_LYING`, `SHEEP`, `PIG` or `HEN`. `PoseStock` (industry.h) gives it a head, a tail and a coat, so nobody can forget those again. Farms, village greens and gardens all go through it. Test: `Whole`.
- The game moves them in `ARvWorld::UpdateMovers`. Hens and cows of gardens and greens are no longer still pieces, so they peck and look around too.
- Up to 130 m from the camera (times Detail, at most 1.2) the animals of the pack are shown, the nearest first: 12 at Low, 20 at Medium, 30 at High and 40 at Ultra. Further away, for more than these, without the files, as cargo and in the toy world ours are shown. Each keeps its place and its colour when it changes: the coat of ours chooses the one of the pack.
- The pack has more than we do: about a third of the sheep are goats. From far away those are sheep.
- In the clips in which cows and sheep graze, their front sinks 25 cm into the ground. `PlantHooves` keeps the hooves where they are, and the knees bend.
- **None lies down.** In the first pictures from the game a lying cow looked from behind like the lump again, and a pig on its side as if it had fallen. `COW_LYING`, `Deer::lies` and the clips "Lying" are still there for a better pose, but nobody lists such an animal (test: `Whole`).
- A green of a village that is too small for a cow, or in the north, has two sheep.

`-RvNoPackFarm` always shows ours. When one of these files is missing, the deer and the horses of the pack are still shown, and the log names the file.

shortcut: they stand where they are, and don't walk. Give them a way on their meadow (`Roam` in life.cpp, and the pack's walk) when somebody misses it.

Checked without Unreal: the movements were calculated from the files of the pack with the same sums, and drawn outside the game (project files `riverfold-plan-49/animals/`). Not measured: what they cost on a graphics card. One is 1,000 to 1,900 triangles, a cow of ours with head and tail more.

Look at: `Scripts/dev.sh look 49-farm` and `look 49-forest`, then a village from 15 m.
