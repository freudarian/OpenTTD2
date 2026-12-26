# List of town buildings

Joris approved the look of the first street on 26 December 2026. All buildings here keep it: warm colours, thick roofs, clear shapes, and small details close by.

The list comes from one question: what does a town need, from a hamlet to a city? The needs are in the project file `riverfold-rules/11-towns.md`. Sizes, years and names are our own choice. The bodies marked "done" are built: all of step 1, the village. The street was measured in Unreal on 26 December 2026: 1,016 houses with gardens at 86 frames each second.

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
| Villa | 2 | 12 x 11 | Edge | From 1890 | Small tower, veranda, large garden |
| Garden house, two under one roof | 2 | 13 x 9 | Edge | From 1920 | Wide eaves, bay windows |
| Town flats | 4 to 5 | 14 x 12 | Centre | From 1880 | Balconies, corner tower, courtyard |
| Modern flats | 4 to 10 | 18 x 12 | Middle | From 1955 | Deep balconies with plants and sunshades |
| Terraced flats | 5 to 8 | 22 x 16 | Middle | From 1995 | Steps with roof gardens |

## Work and shops

| Building | Floors | Size (m) | Zone | Years | Special |
| --- | --- | --- | --- | --- | --- |
| Shop with a home (done) | 2 | 9 x 8 | Centre | All | |
| Inn (done) | 2 to 3 | 14 x 10 | Centre | All | Arch for coaches, tables outside |
| Bakery, forge or joinery | 1 to 2 | 10 x 9 | Middle | Until 1960 | Workshop door that stands open |
| Market hall | 1 | 24 x 16 | Centre | From 1860 | Iron and glass, stalls around it |
| Department store | 4 | 24 x 20 | Centre | From 1890 | Glass front, dome on the corner |
| Offices | 5 to 7 | 18 x 14 | Centre | From 1900 | Stone front, clock |
| Glass tower | 10 to 20 | 22 x 22 | Centre of a city | From 1970 | Rounded corners, outside lift, garden on the roof |
| Supermarket | 1 | 30 x 22 | Edge | From 1965 | Carts, parking |
| Warehouse | 2 to 4 | 16 x 12 | Near stations | All | Hoist, loading doors |

## Once in each town

| Building | Size of town | Size (m) | Special |
| --- | --- | --- | --- |
| Chapel (done) | Hamlet | 7 x 12 | Bell in a small tower |
| Church (done) | Village and larger | 14 x 30 | Tower with clock and cock, coloured glass |
| Town hall | Town | 20 x 16 | Steps, balcony, flag, clock tower |
| School (done) | Village | 22 x 12 | Yard with a tree |
| Post office | Town | 14 x 12 | For the mail of the game |
| Theatre | Town | 24 x 30 | Columns, posters |
| Museum | City | 34 x 22 | Wide steps, statues |
| Hospital | Town | 32 x 16 | Garden |
| Stadium | City | 70 x 90 | Stands and lights |
| Fire station | Town | 18 x 12 | Red doors, hose tower |

## Between the buildings

- **Squares:** fountain, statue of the owner, bandstand, market stalls, kiosk, large tree with a round bench.
- **Parks:** pond, playground, rose arch, paths.
- **Edges:** sheds, greenhouses, vegetable beds, orchards of apple trees, a windmill.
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

After each step there are pictures first, and a measurement of a town with these buildings.

## In the game

`BuildHouse(site)` makes each of them. The kinds of `rv::BuildingKind` and the bodies here:

| Kind | Body | Kind | Body |
| --- | --- | --- | --- |
| GableHouse | `Gable` | WorkersRow | `Row` |
| Cottage | `Cottage` | Inn | `Inn` |
| WingHouse | `Corner` | Chapel | `Chapel` |
| Merchant | `Merchant` | Church | `Church` |
| Shop | `Shop` | School | `School` |
| Farmhouse | `Farm` | | |

Until the others are built, take `Merchant` for tall kinds and `Corner` for low ones.

- `site.left` and `site.right` say that a neighbour touches: `touches & 1` and `touches & 2`. A `Row` is exactly 5 m wide and closed at its sides, so put the next one 5 m further. Walls rise between the roofs, so houses at different heights on a slope also fit.
- `site.front` is the free depth to the street. An inn puts tables there from 2.2 m, and a school puts its yard there from 6 m, or else behind it.
- The clocks of a church and a school have the pieces `HAND_HOUR` and `HAND_MINUTE`, as at stations. Turn them around their own x.
- Numbers of walls come from `WallPiece(body, finish)`. Not every body has every finish.
- Coloured glass has the surface `Glass`, so that a church can light up at night.
- `rvart_export village.bin -10 7` gives a whole village to look at.

## What the town rules need to give

For each plot: the place, the direction to the street, width and depth, the zone, the size of the town, the year, the climate, whether a neighbour touches on each side, the step of building, and whether it is empty. The town rules decide **what kind** of building stands there, because homes and jobs depend on it. This folder decides only **how it looks**.
