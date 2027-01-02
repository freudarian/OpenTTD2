# Industries

`include/rvart/industry.h` puts industries together from pieces. All 37 kinds are finished: `StyleOf(trade)` gives each its own look. The eight kinds of the toy world have bright colours and models of their own: hills of buttons, balls of yarn, ponds of paint, bushes with berries that shine, kites, a large bear, jars of jam and a tower with a pinwheel.

Halls, barns, sheds and offices are built from bays of 4 m, so one kit fits every size in `SpecOf(Works)`. Bays, roofs and rings of chimneys are stretched a little to fit exactly.

## In the game

1. Fill `WorksArt` from `rv::WorksSite`: one `WorksPart` for each part, with the same place, turn and size. `Part` has the order of `rv::PartKind`. `Trade` has the order of `rv::Works`: take `style` from `StyleOf(trade)` and `goods` from `GoodsOf(trade)`. Use `site.seed`.
2. Call `BuildWorks` once, on any thread. It gives three lists:

| List | What to do with it |
| --- | --- |
| `still` | Instances, as for houses. **`Placement::stretch` is new**: the scale of an instance is `scale * stretch`, along its own axes. |
| `moving` | Instances that move. Keep a number `run` for each industry and add `seconds * LifeOf / 100` to it in each frame. `PoseMover(mover, run, out)` adds what it is now. |
| `marks` | Places for smoke, steam, dust, lamps and flames, with their size. `Flame` is new: the burning gas of a refinery, and the glow where iron runs out of a furnace. |

- **Asleep** (`LifeOf` is 0): `run` stops, so everything stands still. Leave out movers with `least` above 0 (cows, hens, the sack on its rope) and all smoke, steam and dust.
- **Awake**: show a mover when `LifeOf >= least`. Cows come out one after the other as the farm gets busier. Let the amount of smoke follow `LifeOf`.
- `run` can be a `double` that never goes back. Only update industries that are near: beyond 600 m nobody sees a wheel turn.
- Moving instances should not share a component with still ones, so that the still ones keep their cached shadows.

| Mover | Motion |
| --- | --- |
| Wheels of the headframe, wheel of the wind pump | Turn around x |
| Coal on belts | Slide along y, and start again out of sight |
| Tubs on the narrow track | Along y and back |
| Sack at the mill | Up and down |
| Cows, sheep, pigs, hens | Only the body is listed, and it keeps still. `PoseStock` adds the head, the tail and a coat, and lets it graze, look around or lie |
| Tops of cranes | Swing around z |
| Beam of an oil pump, and its wheels | Sway around y, and turn around x, in step |
| Wagons that carry ore up the furnace | Along y and back |
| Water wheel at a mine | Turn around x |
| Vents on roofs | Turn around x, which points up there |
| Giant can of a food works | Turns around z |
| Kites | Swing around the place where they are tied |
| Sails and the pinwheel of the toy world | Turn around x |
| Head of the large bear | Sways around y |
| Logs that roll into the sawmill | Slide along y |

## No two the same

Off by default. Set these in `WorksArt` and make the meshes of the new pieces:

| Field | Value |
| --- | --- |
| `varied` | true |
| `clime` | As for towns: `Mild`, `Cold`, `Hot`, `Toy` |
| `dry` | In `Hot`: true in the desert, false in the jungle |
| `ground` | Height of the land at a place in the world, so that trees and small things stand on it. They are left out where it is more than 1.5 m above or below their part |

- Everything follows `seed`, so an industry keeps its look. The places of the parts still come from the rules.
- A hall is plain, has its gable to the front, a lower wing at one side, a high gable between two wings, or a roof like a saw. Walls, roofs, ironwork and chimneys get other colours.
- The north has logs and painted boards under slate or dark wooden shingles, the toy world candy colours, the desert pale walls with flat roofs, domes and round roofs, and the jungle light boards and thatch. A mine has an open or a boarded headframe.
- A farm has cows, sheep or pigs. As before they have `least` above 0, so they only come with transport.
- Yards have other goods in other places, on stones or on worn ground. Trees and small things stand around, never inside a part, up to about 8 m outside it. Leave them out where a road or a track lies: they are the last pieces of `still`, with `DetailOf` 1 (trees) or 3.
- Five that looked bare have surroundings of their own. A bank has a square with flags, a hedge or a clay wall, and strong boxes beside a side door. A water tower has a garden with a fountain, vegetables and palms. Wells have pools with palms and reeds, blue pipes to a white tank, and sheep that come with transport. Paint ponds have splashes, pipes, stepping stones, barrels and parasols in their own colours. A forest camp lies in a clearing: stumps, young trees and then old ones, with a way in, up to about 55 m from its middle, on slopes too. All of this is made of existing pieces.
- The number of pieces is about the same: 5% more over all kinds.

`rvart_export works.bin -(10000 + C * 1000 + S * 100 + W)` writes one: `C` 0 the old look, 1 mild, 2 north, 3 desert, 4 jungle, 5 toy world; `S` a seed from 0 to 9; `W` the number of `SampleWorks`.

## Fields

`BuildField` fills one `rv::Field` with patches of 4 m that follow the land. `Crop` has the order of `rv::FieldLook`. `BuildHedges` makes the hedges and trees around it once. Build a field again only when `LookOf` changes. Use `Crop::Meadow` for a farm that is asleep, so that crops appear when transport starts.

Set `grow` from `GrowOf(trade)`: a fruit farm has orange trees in rows. They stay when the crop changes, with fruit on them for `Crop::Ripe`, and boxes between them for `Crop::Harvested`. A yarn meadow has rows of soft balls in all colours.

A farm has 18 fields of up to 350 patches. Make only those near the camera, and give the land the colour of the crop from about 400 m.

## Things to know

- The floor of each part must be flat, as `PadsOf` makes it. Walls go 1.8 m into the ground.
- Water in a pond lies above the ground inside a ring of stones, so the land needs no hole.
- `Part::Pier` gives nothing yet. A tank, tower or windmill looks different for each style, so draw them with `BuildWorks` and not as a silo.
- The front of a bank is on the side of -y of its part, 3.2 m deep. If the rules turn it another way in a town, turn the part.
- The top of the tower crane of a building yard reaches 17 m, at 23 m high.
- `Worn_Ground` lies on the grass under yards, heaps, cranes and pumps, up to 9 cm high, with a ragged edge. It needs no change to the land.
- The yard of a quarry is a pit: walls of rock stand up to 5.7 m high along three sides, and grass slopes down behind them, up to 3 m outside the part.
- `rvart_export works.bin -30` to `-38` writes an industry, busy, and `-100` to `-132` the same asleep. The order is that of `SampleWorks`.

## Not tried yet

Nothing of this ran in Unreal or on Windows.
