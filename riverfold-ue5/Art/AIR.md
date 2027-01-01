# Aircraft, airports and oil rigs

Everything here is written new for Riverfold. The sizes are agreed with the thread that writes the rules.

## Aircraft

`include/rvart/plane.h`. `Plane` has the order that the rules use, so its number can be cast.

- `PosePlane(PlaneArt, frame, out)`: x to the nose, wheels on z = 0, the origin in the middle of its length. Always the same number of pieces in the same order; -1 is not there now.
- `turns`: propellers and rotors. Let it grow by about 25 in a second in flight, and slowly at the start.
- `gear`: 1 out, 0 away. The Dandelion, the Lapwing and the helicopters keep their wheels out.
- `ground`: 1 while it stands or rolls, 0 in flight. The Dandelion and the Lapwing then sit on their tail wheel. Let it change slowly at takeoff and landing. `Stance` gives the frame that belongs to it.
- `open`: the ramp of the Stork and the noses of the Mastodon, the Pelican and the Dove, for loading.
- `MarksOf`: lamps, the light inside, the hot air behind each engine (white trails begin there), and the sill of the door.
- Lean the frame in curves and at takeoff. The model does not do that by itself.

| | Length x span x height | |
|-|-|-|
| Dandelion | 12 x 15 x 4.5 | Biplane |
| Lapwing | 19 x 25 x 6 | Three propellers |
| Curlew | 24 x 30 x 8 | Two propellers |
| Stork | 32 x 40 x 11 | Cargo, ramp at the back |
| Goldfinch | 30 x 27 x 9 | Small jet |
| Swan | 46 x 43 x 13 | Four jets |
| Arrowtail | 60 x 26 x 12 | Very fast |
| Wren | 38 x 34 x 12 | Two jets |
| Oriole | 62 x 58 x 17 | Three jets |
| Mastodon | 66 x 60 x 18 | Cargo, nose that opens |
| Bumblebee, Hoverfly | 12 x 11 x 4, 19 x 17 x 5.5 | Helicopters |
| 25 more, from the Sparrow to the Snowy owl | as the rules say | Most are a line of the table in `plane_table.cpp`: body, wing, tail, engines, wheels and painting. Jets, propellers and wheels are pieces that all share, and the Marabou is the Condor with other windows and doors |

## Airports

`include/rvart/airport.h`. Fill one `AirportArt` with the lines and places of the rules, and use it for these two:

- `PaveAirport(airport)` gives the ground as a mesh, as for roads: runways with their numbers, taxiways, concrete, all lines. Make it again when the airport changes. A runway of 1650 m with three stands has a few thousand triangles. Layers lie 1 to 12 cm above the points that you give, so level the land to those points.
- `BuildAirport(airport)` gives buildings, lamps and signs, the turning radar and the windsocks. Those two always move, also when nobody flies.

From `rv::FieldPlan`:

| Rules | Here |
|-|-|
| Size 1, 2, 3, 4 | `Field::Grass`, `Town`, `City`, `Large` |
| Size 7, 8 | `Field::Commuter`, `Hub` |
| Size 5 and 6 | `Field::Town` with only `pads`, and a hangar of size 0 |
| Start and end of each runway | `runways` |
| Links `Clear`, `Wait`, `Cross`, `Join`, `Outer`, `Turn`, `Row`, `Hold`, with `lane` | `taxiways`. Join links that follow each other into one line where you can, or the marks for waiting come more than once. |
| Links `Slot` to stands | `guides` |
| Stands | `stands`, at the place where the **nose** stops, 12 m before the wall. For a short aircraft give `PoseStand` the same place, and put the aircraft half its length behind it. |
| `wall` minus the edge of the row lane | `deep` |
| Hangars | `hangars`, at the middle of the **door**, looking out: half its depth before the place where the aircraft stops. Size 0 is 36 x 30 m, 1 is 50 x 50 and 2 is 68 x 72. Add a `ramps` from the door to the lane. |
| `wall`, and the length of the row of stands | `terminals`. 20 m deep, in bays of about 12 m. At a grass strip a hut of 8 x 12 m. |

`radars`, `fuel` and more `socks` are only for the looks. Put them behind the hangars where the ground of the airport has room.

What moves:

- `PoseHangar(spot, open, company, out)`: six leaves of a door, 0 to 1.
- `PoseStand(StandArt, out)`: with an aircraft on it, let `served` go from 0 to 1 in about 15 seconds, and back before it leaves. Stairs on a truck or a bridge for people come to the door, a fuel truck to the wing and carts with luggage to the back. Small old ones get a wooden step and barrels. A man with two boards stands in front until the vehicles come.
- `bridge`: from 1965 on, on stands of size 1 and 2. A bridge keeps its place when the stand is empty.
- `PosePush(plane, frame, out)`: the truck in front of the nose wheel while it goes back.

A field for helicopters is 30 x 30 m, with a circle of 24 m, a hut in a corner and a windsock.

## Oil rigs

`RigArt` in `include/rvart/harbour.h`. Give the parts of the site as they are, and the depth of the water.

- `BuildRig(rig, frame)`: the origin is the middle of the deck, on its top, 14 m above the water. It brings the deck, four legs down to the bed, both landings of 160 m and the stairs to them. **Do not draw the docks of its berths as well.**
- The crane, the block in the tower and the windsock are among `moving`, and the flame among `marks`.
- `RigPad` gives the place for helicopters: 43.5 m from the middle on the end that is further from the flame, 6 m above the deck, over the open water.
