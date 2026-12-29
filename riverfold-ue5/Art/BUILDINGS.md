# List of town buildings

Joris approved the look of the first street on 26 December 2026. All buildings here keep it: warm colours, thick roofs, clear shapes, and small details close by.

The list comes from one question: what does a town need, from a hamlet to a city? The needs are in the project file `riverfold-rules/11-towns.md`. Sizes, years and names are our own choice. All of them are built, with squares and parks. The street was measured in Unreal on 26 December 2026: 1,016 houses with gardens at 86 frames each second.

## How they are made

**Low buildings** are like the first five: walls, roof and foot as pieces, and a plan with places for windows and doors.

**Tall buildings** are stacks: a ground floor, a floor that repeats, a top floor and a roof. One set of pieces then gives buildings of 4 to 12 floors, and a building can grow by adding floors. Separate floors also give better distance fields for Lumen than one tall mesh.

**Rows** have closed side walls, so houses can touch. Three kinds of each: left end, middle, right end. On a bend, a narrow wedge of wall fills the gap.

**Building in steps.** Every building can show four steps: ground, frame, scaffolding, finished. The frame and scaffolding are pieces that fit any plan, so no building needs its own.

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

## Gardens, courts, pavements and roofs (first set, waits for Joris)

`rvart/yard.h`. Picture: project file `riverfold-art/unreal-gardens/before-after.png`. Everything is off until the game asks for it, so houses look as before.

- **Behind a building:** `YardOf(lot, near, taken)` finds the room, `BuildYard` fills it. `near` are all other buildings within 45 m and `taken(x, y)` says whether a road, track, water or industry is there. The answer does not depend on the order of the buildings, and yards never overlap (tested). Fill in `seed`, `year` and `ground`. Build it again when a building, road or track within 45 m changes. `YardUseOf(kind)`: houses have gardens, shops and flats a court, all others nothing. Leave it out for buildings that are not finished or stand empty.
- **`TownArt::yard = true`** when the building has one: its washing hangs there. Leave out the tree that the game puts behind houses.
- **`TownArt::varied = true`** gives roofs in seven colours of tiles and six of slate, four kinds of awnings, and roses and fruit trees on bare walls. `TownArt::town` is a number for the quarter: roofs there look alike. The roofs are paint that is tinted, through `Placement::tint`.
- **Along a street:** `BuildPavement` for each side between two crossings puts trees, lamps, flower boxes and bins within .85 m of the asphalt, where nobody walks (LIFE.md). `taken` keeps stops, depot doors and crossings free. Trees of one street are all the same kind.
- **Cost:** in the sample 1,646 pieces become 2,524 for 27 houses. Of the new ones 82 count as outline, 482 as things on walls and 314 as small things (`DetailOf`). Not measured in Unreal.
