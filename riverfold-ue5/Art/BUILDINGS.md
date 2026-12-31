# List of town buildings

Joris approved the look of the first street on 26 December 2026. All buildings here keep it: warm colours, thick roofs, clear shapes, and small details close by.

The list comes from one question: what does a town need, from a hamlet to a city? The needs are in the project file `riverfold-rules/11-towns.md`. Sizes, years and names are our own choice. All of them are built, with squares and parks. The street was measured in Unreal on 26 December 2026: 1,016 houses with gardens at 86 frames each second.

## How they are made

**Low buildings** are like the first five: walls, roof and foot as pieces, and a plan with places for windows and doors.

**Tall buildings** are stacks: a ground floor, a floor that repeats, a top floor and a roof. One set of pieces then gives buildings of 4 to 12 floors, and a building can grow by adding floors. Separate floors also give better distance fields for Lumen than one tall mesh.

**Rows** have closed side walls, so houses can touch. Three kinds of each: left end, middle, right end. On a bend, a narrow wedge of wall fills the gap.

**Building in steps.** Every building can show four steps: ground, frame, scaffolding, finished. The frame and scaffolding are pieces that fit any plan, so no building needs its own. See [BUILDING-SITES.md](BUILDING-SITES.md).

**Empty houses** need no new models: shutters closed, no flowers, a sign at the door.

## Homes

| Building | Floors | Size (m) | Zone | Years | Special |
| --- | --- | --- | --- | --- | --- |
| Gable house (done) | 2 | 6 x 9 | Middle | All | |
| Cottage (done) | 1 | 10 x 7 | Edge | All | |
| House with a wing (done) | 2 | 9 x 9 | Edge | All | |
| Merchant's house (done) | 3 | 6 x 9 | Centre | Until 1930 | |
| Farmhouse with barn (done) | 1 to 2 | 20 x 10 | Edge | All | Large doors, hay, a yard |
| Workers' row (done) | 2 | 5 x 8 each | Middle | 1870 to 1940 | One long roof, back yards |
| Villa (done) | 2 | 12 x 11 | Edge | From 1890 | Small tower, veranda, large garden |
| Garden house, two under one roof (done) | 2 | 13 x 9 | Edge | From 1920 | Wide eaves, bay windows |
| Town flats (done) | 4 to 5 | 14 x 12 | Centre | From 1880 | Balconies, corner tower, courtyard |
| Modern flats (done) | 4 to 10 | 18 x 12 | Middle | From 1955 | Deep balconies with plants and sunshades |
| Terraced flats (done) | 5 to 8 | 22 x 16 | Middle | From 1995 | Steps with roof gardens |

## Work and shops

| Building | Floors | Size (m) | Zone | Years | Special |
| --- | --- | --- | --- | --- | --- |
| Shop with a home (done) | 2 | 9 x 8 | Centre | All | |
| Inn (done) | 2 to 3 | 14 x 10 | Centre | All | Arch for coaches, tables outside |
| Bakery, forge or joinery (done) | 1 to 2 | 10 x 9 | Middle | Until 1960 | Workshop door that stands open |
| Market hall (done) | 1 | 24 x 16 | Centre | From 1860 | Iron and glass, stalls around it |
| Department store (done) | 4 | 24 x 20 | Centre | From 1890 | Glass front, dome on the corner |
| Offices (done) | 5 to 7 | 18 x 14 | Centre | From 1900 | Stone front, clock |
| Glass tower (done) | 10 to 20 | 22 x 22 | Centre of a city | From 1970 | Rounded corners, outside lift, garden on the roof |
| Supermarket (done) | 1 | 30 x 22 | Edge | From 1965 | Carts, parking |
| Warehouse (done) | 2 to 4 | 16 x 12 | Near stations | All | Hoist, loading doors |

## Once in each town

| Building | Size of town | Size (m) | Special |
| --- | --- | --- | --- |
| Chapel (done) | Hamlet | 7 x 12 | Bell in a small tower |
| Church (done) | Village and larger | 14 x 30 | Tower with clock and cock, coloured glass |
| Town hall (done) | Town | 20 x 16 | Steps, balcony, flag, clock tower |
| School (done) | Village | 22 x 12 | Yard with a tree |
| Post office (done) | Town | 14 x 12 | For the mail of the game |
| Theatre (done) | Town | 24 x 30 | Columns, posters |
| Museum (done) | City | 34 x 22 | Wide steps, statues |
| Hospital (done) | Town | 32 x 16 | Garden |
| Stadium (done) | City | 70 x 90 | Stands and lights |
| Fire station (done) | Town | 18 x 12 | Red doors, hose tower |

## Between the buildings

- **Squares:** fountain, statue of the owner, bandstand, market stalls, kiosk, large tree with a round bench.
- **Parks:** pond, playground, rose arch, paths.
- **Edges (later):** sheds, greenhouses, vegetable beds, orchards of apple trees, a windmill.
- **Street:** benches, post box, bicycle stand, notice board, round advertising column, bins.

## Climates

| Climate | What changes |
| --- | --- |
| Mild | As in the first street |
| North | Steep roofs, more wood, red, ochre and blue boards, stacked logs. Snow is a separate thin piece on each roof, so that the snow line can move |
| South, desert | Thick pale walls, flat roofs with a parapet, small windows, shaded arcades, water tanks |
| South, forest | Wide roofs, verandas, raised floors, bright shutters |

The desert needs bodies of its own: four for homes, one shop and one landmark. The others use the same bodies with other pieces.

## Movement and light, later

Flags, the hands of clocks, the outside lift, washing and the sails of the windmill are pieces of their own with a turning point. Windows, lamps and shop signs already have their own surface, for lights at night.

## Order

1. **Village (done):** farmhouse, workers' row, inn, chapel, church, school. This also tests rows and large roofs.
2. **Town:** town flats, offices, town hall, market hall, warehouse, square. This tests stacks of floors.
3. **City:** department store, modern flats, glass tower, theatre, museum, stadium.
4. **Edges and the rest**, then the climates.

Steps 1 to 3 and the buildings of step 4 are done. Still to make: the pieces for other climates, the steps of building, and the edges.

## In the game

`BuildTown(art)` in `include/rvart/town.h` makes every kind. `Town` has the same order as `rv::BuildingKind`, so a cast is enough.

| Field of `TownArt` | Take it from the rules |
| --- | --- |
| `frame` | Middle of the building at the height of its ground floor, with x to the street and z up |
| `width`, `depth`, `floors` | The same as in the building. Bays stretch a little, so sizes close to the table all fit |
| `base` | How far the walls must reach below the ground floor. On a slope no edge floats |
| `front` | Free depth between the building and the pavement |
| `left`, `right` | `touches & 1` and `touches & 2` |
| `year` | The year in which it was built |
| `ground` | Height of the land, seen from `frame`, for gardens, squares and parks. Leave it empty on flat land |
| `seed` | Anything that stays the same for this building, such as its number |

It returns three lists:

- `still`: instances, as with `BuildHouse`. Mind `stretch`, a scale along each axis.
- `moving`: flags, the lift of a glass tower, the hoist of a warehouse, the jet of a fountain. Give `MovedAt` the time in seconds. Far away they can stand still.
- `marks`: lamps, for the night. A stadium has four strong ones.

The same `TownArt` always gives the same building, and it is safe on any thread. The heaviest one is a stadium, with 2.0 million triangles in full; Nanite draws far fewer. The game can stop calling `BuildHouse` for towns, because `BuildTown` calls it for the village kinds.

`rvart_export town.bin -200` to `-216` gives each larger building to look at.

- A `Row` is exactly 5 m wide and closed at its sides, so put the next one 5 m further. Walls rise between the roofs, so houses at different heights on a slope also fit.
- An inn puts tables there from 2.2 m, and a school puts its yard there from 6 m, or else behind it.
- The clocks of a church, a school, a town hall, offices, a hospital and a post office have the pieces `HAND_HOUR` and `HAND_MINUTE`, as at stations. Turn them around their own x.
- Numbers of walls come from `WallPiece(body, finish)`. Not every body has every finish.
- Coloured glass has the surface `Glass`, so that a church can light up at night.
- `rvart_export village.bin -10 7` gives a whole village to look at.

## What the town rules need to give

For each plot: the place, the direction to the street, width and depth, the zone, the size of the town, the year, the climate, whether a neighbour touches on each side, the step of building, and whether it is empty. The town rules decide **what kind** of building stands there, because homes and jobs depend on it. This folder decides only **how it looks**.

## Gardens, courts, pavements, corners and roofs

`rvart/yard.h`. Joris, 2026-12-29: "Yeah, it looks cool. You can implement it." Pictures: project files `riverfold-art/unreal-gardens/before-after.png`, `climates.png`. Everything is off until the game asks for it.

```cpp
TownArt art = ...;                       // As now, and also:
art.varied = true;                       // Roof colours, four awnings, five shop windows with goods outside, plants on bare walls.
art.town = quarter;                      // A number for the town or its quarter: roofs there look alike.
art.clime = Clime(climate);              // The order of rv::Climate. Hot gives homes and shops with flat roofs (adobe.h).
const Lot lot = LotOf(art);              // The real walls. Often smaller than the plot.
YardArt yard = YardOf(lot, near, taken); // near: LotOf of all other buildings within 45 m. taken(x, y): roads with pavement, tracks, water, industries.
yard.seed = art.seed; yard.year = year; yard.clime = art.clime;
yard.ground = ...;                       // Height of the land, seen from yard.frame, which is not art.frame.
art.yard = yard.use != YardUse::None;    // Then its washing hangs in the yard. Leave out the tree that the game puts behind houses.
Add(BuildTown(art)); Add(BuildYard(yard));
```

- **Yards** never overlap and do not depend on the order of the buildings (tested). Build one again when a building, road or track within 45 m changes. Leave it out for buildings that are not finished or stand empty. Houses have gardens, shops and flats a court, all others nothing.
- **What grows and stands there** follows the climate and the year: vegetables, swings, roses and washing; from 1965 also grills, trampolines and paddling pools; logs, spruces and sleds in the cold; shade, palms, tiles and jars in the south.
- **Along a street:** `BuildPavement` for each side between two crossings puts trees, lamps, flower boxes and bins within .85 m of the asphalt, where nobody walks (LIFE.md). `taken` keeps stops, depot doors and crossings free.
- **Corners and gaps:** `PatchRoom(at, taken)` says how much room a place has and `BuildPatch` fills it: flowers, a post box, a pump, a kiosk, a tree with a bench around it, or a small square with a fountain. Good places are the four corners of a crossing, 2 to 6 m behind the pavement.
- **Full shops:** `TownArt::trade`, 0 to 1, opens more stalls on squares (one to nine) and at market halls. Give `TradeOf(share)` and count it in the state of the square, so it is made again at five steps only. -1, as now: nothing changes.
- **A baker has tables outside** when `TownArt::front` is above 1.
- **Fences** use parts of 6 m where the land is straight (`FenceLine`).
- **The north and the toy world** have homes of their own (`BodyOf` in `src/town.cpp`), on the same plots. North: `Cabin`, `Loft` and `Lodge`, of logs or boards, with dark wooden shingles or slate. Grass roofs are off: `GRASS_ROOFS` in `rvart/street.h` is the share of cabins that have one. Toy world: `ToyCake`, `ToyBlocks` and `ToyTower`, of gingerbread or blocks, with scales or icing, and every other house gets the colours of sweets (`Site::toy`). `BuildTown` chooses them by `clime`; a call of `BuildHouse` with a body must ask for them itself. They are bodies like the others, so numbers of pieces have moved: run RvMakeAssets again.
- **Cost,** in the sample with 27 houses: 1,646 pieces before, 1,545 now without the new things, and with all of them 2,113 (mild), 1,945 (north), 1,573 (south) and 1,948 (toy world). About a third are small things (`DetailOf` 3). Not measured in Unreal. If a large town gets too slow, let pieces of `DetailOf` 3 disappear earlier.

## Towns from far away

`rvart/far.h`. Beyond 1,300 m the game still places every house, chimney and garden tree as its own instance, up to 9 km, each made of up to 100,000 triangles, and in every square a component for each kind of piece. `JoinFar` makes one simple shape of a whole square instead:

```cpp
const FarTown far = JoinFar(placements, {.origin = middle, .openings = away < 3000, .smallest = away < 3000 ? 0 : 1.5});
// far.shape: one mesh, not Nanite, with ArtMaterial, as for airports. Its paint is already tinted.
// far.rest:  pieces with DetailOf 0 and 1 that have no simple shape, such as those of industries. Place them as now.
```

- Give it all placements of the square, of all levels. It takes what belongs far away. It keeps windows and doors, which the game now drops at 1,300 m, as dark sides.
- **Cost,** in the sample with 27 houses and everything on: 206 instances of 48 kinds with about 5.6 million triangles become 1 mesh with 7,700 triangles, or about 6,500 without openings. In the south 1,232 instances of 15 kinds become 21,400 triangles. Making it takes 1 to 3 ms on a worker. Not measured in Unreal.
- Show it where the level is 1 now, and let both be there for a moment while they change places. Turn off its shadow in the distance if that costs much.
- The shapes come from `tools/bake_far.cpp`, which writes `src/far_data.cpp` (2 minutes): run `rvart_bake_far` again when a piece of a town is new or changed. A piece without a shape goes to `rest`, and when numbers of pieces have moved all of them do, so nothing disappears when somebody forgets it. The test then fails. Compile `far.cpp` and `far_data.cpp` into the game.
