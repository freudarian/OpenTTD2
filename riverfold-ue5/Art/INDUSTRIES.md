# Industries

`include/rvart/industry.h` puts industries together from pieces. `IsDone(trade)` tells which kinds are finished: coal, iron and copper mine, power station, farm with fields, mill, quarry, forest, sawmill, lumber works, oil field, steelworks, copper smelter, factory, workshop, food works, fishing ground, refinery, export port, building yard, bank, paper works, printing works, gold mine, gem mine, fruit farm, rubber farm, spring and water tower. The eight of the toy world are left. The others already work, with the nearest style, but miss some parts.

Halls, barns, sheds and offices are built from bays of 4 m, so one kit fits every size in `SpecOf(Works)`. Bays, roofs and rings of chimneys are stretched a little to fit exactly.

## In the game

1. Fill `WorksArt` from `rv::WorksSite`: one `WorksPart` for each part, with the same place, turn and size. `Part` has the order of `rv::PartKind`. `Trade` has the order of `rv::Works`: take `style` from `StyleOf(trade)` and `goods` from `GoodsOf(trade)`. Use `site.seed`.
2. Call `BuildWorks` once, on any thread. It gives three lists:

| List | What to do with it |
| --- | --- |
| `still` | Instances, as for houses. **`Placement::stretch` is new**: the scale of an instance is `scale * stretch`, along its own axes. |
| `moving` | Instances that move. Keep a number `run` for each industry and add `seconds * LifeOf / 100` to it in each frame. The place is `MovedAt(mover, run)`. |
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
| Heads and tails of cows, hens | Sway around y |
| Tops of cranes | Swing around z |
| Beam of an oil pump, and its wheels | Sway around y, and turn around x, in step |
| Wagons that carry ore up the furnace | Along y and back |
| Water wheel at a mine | Turn around x |
| Vents on roofs | Turn around x, which points up there |
| Giant can of a food works | Turns around z |
| Logs that roll into the sawmill | Slide along y |

## Fields

`BuildField` fills one `rv::Field` with patches of 4 m that follow the land. `Crop` has the order of `rv::FieldLook`. `BuildHedges` makes the hedges and trees around it once. Build a field again only when `LookOf` changes. Use `Crop::Meadow` for a farm that is asleep, so that crops appear when transport starts.

Set `grow` from `GrowOf(trade)`: a fruit farm has orange trees in rows. They stay when the crop changes, with fruit on them for `Crop::Ripe`, and boxes between them for `Crop::Harvested`.

A farm has 18 fields of up to 350 patches. Make only those near the camera, and give the land the colour of the crop from about 400 m.

## Things to know

- The floor of each part must be flat, as `PadsOf` makes it. Walls go 1.8 m into the ground.
- Water in a pond lies above the ground inside a ring of stones, so the land needs no hole.
- Windmills and piers come with the other kinds, and give nothing yet.
- The front of a bank is on the side of -y of its part, 3.2 m deep. If the rules turn it another way in a town, turn the part.
- The top of the tower crane of a building yard reaches 17 m, at 23 m high.
- `Worn_Ground` lies on the grass under yards, heaps, cranes and pumps, up to 9 cm high, with a ragged edge. It needs no change to the land.
- The yard of a quarry is a pit: walls of rock stand up to 5.7 m high along three sides, and grass slopes down behind them, up to 3 m outside the part.
- `rvart_export works.bin -30` to `-38` writes an industry, busy, and `-60` to `-84` the same asleep. The order is that of `SampleWorks`.

## Not tried yet

Nothing of this ran in Unreal or on Windows.
