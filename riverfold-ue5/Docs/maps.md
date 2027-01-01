# New maps

`rv::MapPlan` in `Sim/include/rv/map.h` makes a landscape from the choices of a player: land, sea, rivers, lakes, ground, towns and places for industries. It is written new, with well-known methods from the study of landscapes. It never changes after it is made, so every thread can read it.

```cpp
MapChoices choices;                       // seed, size, relief, sea, climate ...
if (choices.Problem().empty()) auto plan = MapPlan::Make(choices, parallel, progress);
```

Making a map of 8 x 8 km takes about 0.15 s and one of 32 x 32 km about 2.5 s on four cores. The picture for the window with choices is therefore the real map: `plan->Picture(...)`. `progress` gets the name of each step, and stops the work when it gives false.

## How it works

1. Broad shapes say where the ground rises (plains, hills, ranges) and where the sea is. The coast moves until the sea has the share that the player chose.
2. Water flows over the land and wears it down, on grids of 128, 64 and 32 m. This makes valleys that all lead to the sea or beyond the edge.
3. Lakes are dug along valleys and fill up to their lowest edge.
4. Rivers follow the most water. They get a smooth line, bends on level land, a level valley floor, and a height that never rises. Near the sea they are wide and level, for ships. One to three large rivers come from beyond the edge.
5. Towns take the best places: beside a river, at a bay, on level land. First cities, then towns, villages and hamlets.
6. Industries get places that suit them. Farms have fields around them, loggers have woods.

## What a map gives

| Question | Call |
| --- | --- |
| Height of the land | `Height(x, y)`, about 0.1 microseconds |
| Height of the water, or none | `Water(x, y)`, or `Water(x, y, ground)` where the land was changed |
| Shapes of rivers and lakes for the picture | `WaterIn(x0, y0, size)`. The sea is a flat sheet at height 0 |
| What covers the land | `GroundAt(x, y, height)`: forest, farm, sand, town, rock, marsh, snow, desert, jungle |
| Towns, with size, people and name | `Towns()` |
| Places for industries | `Sites()`. For new ones during the game: `Suits(use, place)` and `FindSite(...)` |
| Industries at the water | From 40% sea every third place of each kind looks for the coast first, with deep water close by, so that ships have work (`FindSite` with `coast`) |
| Banks | `Terrain::Shape`. Wide ground is made of strips: `SquareEnds` closes their ends, else the bank is a row of round bulges. Where a bridge begins the bank goes down within 5 m, but never into water. Test: `banks` |
| Lighthouses and transmitters | `MarksIn(map, lands, low, high)`, `MarkAt(map, lands, place, room)` in property.h and industry.h: with what was placed, and without what was removed. `MapPlan::Landmarks()` is how the map began |
| Whether a player may build here | `Inside(x, y, margin)`. The land goes on for about 1 km beyond the edge |

A map can also begin with a picture of heights (`MapChoices::picture`), a list of towns (`ReadTowns`) or flat empty land (`empty`). `Heights()` gives the picture back. Reading and writing files is work for the game, not for the rules.

## Names of towns

`NameStyle` has two kinds. The first seven are made up from our own syllables, and have not changed. From `England` on there are names of real places in 30 countries: about 600 for each, 338 for Wales and 308 for Catalonia, where the style before goes on when all are used. They come from [GeoNames](https://www.geonames.org) under CC BY 4.0, so the window Credits must name it. `TownName` chooses:

- a large town (`Size::City`) gets the name of one of the 40 largest cities of that country, and no small one does;
- a name that tells of the sea ("-sur-Mer"), a river ("-on-Trent") or a hill only stands at such a place, in about half of the towns there;
- no name comes twice on a map.

`Scripts/place_names.py` makes `Sim/src/place_names.inl`. It leaves out quarters of cities, names of more than 20 letters, and names that hurt or make people blush. All letters are in the font Nunito. Another list gives other names for the same number of a world, so don't make it again without a reason. Test: `map_test names`.

## Lighthouses and transmitters

The map maker puts them down. Companies cannot place or remove them; in Creative anybody can. Add-ons bring more kinds of objects, which can have other rules: see [add-ons.md](add-ons.md). Code: `src/map_marks.cpp`, test: `mark_test`. Maps with `rules` 1 or 2 have none, so older games stay as they were.

- A **lighthouse** stands on dry, level land at the sea, best on a cape: the sea lies in at least 7 of 16 directions at 600 m. Two are at least 2.5 km apart. A map of 8 km has about three.
- A **transmitter** stands on the highest place within 1 km, 18 m or more above the average there. Two are at least 3.5 km apart.
- The ground below them is level, 9 m around. Roads, tracks, houses, stations, industries and trees stay outside (`Surroundings::InTheWay`), tunnels may go below, and no runway points at one. Remove says why it stays.
- **For the picture:** `p`, `turn` (the door), `height` (24 and 95 m), `seed`, `name` ("Lighthouse of Alderbend"). The ground height is `land.Height(p)`. Which model: `LikeOf(kind)`, never `kind` itself. In the dark: a lighthouse has two beams, one opposite the other; `Beam(seconds)` is the direction of the first, and `Light(towards, seconds)` how bright it looks from there. Each has its own rhythm, 9 to 15 seconds for a turn. The lamps of a transmitter are red and go on and off, `Light` gives 1 or 0. `seconds` as in atmosphere.md.

## The River Bend

`TheRiverBend()` gives the choices of the first map and the places of its town, farm, mill and port. The town Alderbend lies in a wide bend, the farm in fields north west of it, the mill at the river, and the port some 23 km away in the opposite corner. Other maps can use `town_wishes` and `site_wishes` in the same way.

## Trees

`rv::Woods` in `woods.h`. Trees follow from the map and the month: they grow, get old after 40 to 130 years, die, and leave a gap for a new one. This costs no memory. Only squares of 72 m where somebody planted or felled something are kept. There, grown trees sow new ones close by, so a felled wood fills up again from its edge, and a planted wood grows a little wider. The setting `spreads` switches sowing off.

- `In(low, high)` gives all trees with kind, size, turn and age, about 2 ms for a square of 512 m. Copies are cheap: give each worker thread and each undo step its own.
- `Plant` and `Fell` are for the tools of the player and for sawmills. `Clear` is for building: it also keeps new trees away at that moment. `NextMonth` belongs in the step of the world, once in each month of the calendar.
- `Free` must say no for roads, tracks, houses and stations. Give the same answer on every computer.

## In the world

`World(NewGame{plan, settings}, parallel)` starts a game on a new map: towns with streets and houses, industries and company 1 are there, but no tracks or trains. `TheFirstGame(parallel)` gives The River Bend with its farm, mill and port. `World(seed, parallel)` is still the test region with its town and railway. It never changes, so speed can be compared.

- `Terrain` reads the map. `land.Reach()` is where players may work, `land.Water(x, y, ground)` the water above a place.
- Roads and tracks become bridges over rivers and lakes at any height, and stay above the water. `MakePlan` gets `World::Around().get()` as its last value: then the preview knows the trees (`Plan::trees`), industries, headquarters and today's prices, just like the building.
- `World::Trees()` gives a copy of the woods that any thread can read. Ask for it on the thread of the game. `World::Bare()` is the bare earth.
- Building fells the trees below it, and undo gives them back. The commands `PlantTrees` and `FellTrees` are for the player.
- `PlantsIn(land, woods, ...)` gives the trees of a square. `SimpleShape(kind)` gives one of the first four shapes, for kinds without a model.

`world_test` plays on new maps, `world_test same` compares a long game with a known number.

## Ground

`GroundCost(ground)` says how much more building costs on rock, marsh, fields and so on, compared with grass. `SnowAt(x, y, height, winter)` moves the snow line with the seasons, for the picture; the rules use the mean of the year: `InSnow(p)` for towns that need food, and the snow in `GroundAt`. `rv::Scars` in `woods.h` keeps bare earth where somebody built: call `Mark` after building, and grass comes back within ten months.

## Beyond the edge

The heights go on for 1,024 m beyond the map. Further out the last ones would repeat as long stripes. For the picture, `Outland(x, y)` gives the height there: first as in a bent mirror, so that there is no seam, and after 1 to 4 km hills of its own, as high and with as much sea as the player chose. Between about 5 and 13 km beyond the map that land ends in a coast of its own, and from `MapPlan::ONLY_SEA` (14 km) on there is only sea. So the picture must draw the land up to `ONLY_SEA` beyond the map, or it ends in a straight line: 30 km from the middle on the largest map. `GroundAt` goes on there too: from 700 m on it has woods, fields, marsh and desert of its own, but no towns and farms. In the map this changes nothing. The rules never ask for it: nobody can build there. Lakes and rivers out there have no water of their own.

## Rules to keep

- The same choices must give the same map on every computer: see [borders.md](borders.md). `map_test same` compares four maps with known numbers. Change those numbers only when all four computers of the test on GitHub agree.
- A saved game keeps the choices, not the land. So a change to these files changes old saved games. As soon as saved games exist, keep a version number in `MapChoices` and the old way beside the new one.

## Look at a map without the game

`rv_map FILE.ppm seed=7 size=8 relief=1 climate=0` draws one. `at=X,Y,METRES` shows a part from near by. `rv_worlds NAME size=8 seeds=8 full=1` measures instead: how far towns lie from each other, how far cargo has to go, and how long the world takes. All words are at the top of `Sim/tools/map_picture.cpp`.

## Chosen by us

- Sizes: 2 to 32 km for each side. On small maps the highest mountains are lower, because they would not fit.
- Large cities have 4,000 people or more at the start, hamlets fewer than 200. An 8 km map has about 13 towns and a 32 km map about 90.
- **Towns in groups** (`MapChoices::spread`, off as standard): one town in about twelve is the middle of a group, the largest ones first and far from each other. The others go round these in turn, within about 4 km and on the same piece of land, and one in eight stays alone. On 32 km half of the towns over 800 people have the next such town within 2.3 km, otherwise 3.8 km. Maps with towns everywhere are made exactly as before, so `rules` stays 9. `town_number` and `site_number` ask for as many as there is room for, up to 400 and 800.
- Snow and desert are shares of the land. The snow line follows from them. Some of the towns with 300 people or more stand there on purpose (half the share of such land), because only they need food and water. Maps with `rules` below 4 have hardly any.
- Since `rules` 9 small woods, lines of trees along old borders and groups on river banks stand in open land (`Woods::Chance`): about a quarter more trees. Older saved games keep their trees.
- Flat worlds have low ridges, larger woods, more small lakes, and mines where the land is highest. The snow on level land has a soft edge. Coasts are smooth, ordinary or ragged, by chance. Towns look for level ground, and villages for land where nobody lives yet. All this since `rules` 7: older saved games keep their land. Measured on 40 worlds of 8 km: 3 of 525 towns with most of their ground steeper than 8% (before: 10 of 538), and flat ones have about 27 industries (before: 23).

## North, east, south and west

North is +y and east is **-x**: in Unreal, who looks along +y has +x at the left. `rv::EAST` in `math.h` decides it for everything: names of new stations ("Alderbend East"), the sides with sea, the sun, and pictures of heights (map rules 6; older maps with a picture stay as they were). Never write "x is east" somewhere else. For the same reason `Vec2::Left()` lies at the right hand of who looks along the vector. Stations keep the names that they have: a name is saved as text.
