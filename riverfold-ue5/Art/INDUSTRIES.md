# Industries

`include/rvart/industry.h` puts industries together from pieces. The first four are done: coal mine, power station, farm with fields, and mill. The other kinds follow after the measurements in Unreal.

Halls, barns, sheds and offices are built from bays of 4 m, so one kit fits every size in `SpecOf(Works)`. Bays, roofs and rings of chimneys are stretched a little to fit exactly.

## In the game

1. Fill `WorksArt` from `rv::WorksSite`: one `WorksPart` for each part, with the same place, turn and size. `Part` has the order of `rv::PartKind`. Use `site.seed`, and the colour of the cargo for `goods`.
2. Call `BuildWorks` once, on any thread. It gives three lists:

| List | What to do with it |
| --- | --- |
| `still` | Instances, as for houses. **`Placement::stretch` is new**: the scale of an instance is `scale * stretch`, along its own axes. |
| `moving` | Instances that move. Keep a number `run` for each industry and add `seconds * LifeOf / 100` to it in each frame. The place is `MovedAt(mover, run)`. |
| `marks` | Places for smoke, steam, dust and lamps, with their size. |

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

## Fields

`BuildField` fills one `rv::Field` with patches of 4 m that follow the land. `Crop` has the order of `rv::FieldLook`. `BuildHedges` makes the hedges and trees around it once. Build a field again only when `LookOf` changes. Use `Crop::Meadow` for a farm that is asleep, so that crops appear when transport starts.

A farm has 18 fields of up to 350 patches. Make only those near the camera, and give the land the colour of the crop from about 400 m.

## Things to know

- The floor of each part must be flat, as `PadsOf` makes it. Walls go 1.8 m into the ground.
- `Style` chooses walls, roofs and colours. For now: `Mine`, `Power`, `Farm` and `Mill`. Pits, tanks, cranes, pumps, piers and windmills come with the other kinds, and give nothing yet.
- The land under yards and around buildings looks better with worn earth than with grass. That is up to the material of the land.
- `rvart_export works.bin -3` to `-6` writes one of the four, busy. `-13` to `-16` writes it asleep.

## Not tried yet

Nothing of this ran in Unreal or on Windows.
