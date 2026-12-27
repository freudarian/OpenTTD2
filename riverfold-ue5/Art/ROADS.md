# Buses, trucks, trams and cars

`include/rvart/road.h` draws everything that drives on roads. All shapes are our own, and the names are those of `rv::RoadModels()`.

| `Road` | What it is | Special |
| --- | --- | --- |
| `Cricket` | Bus of 1904, 6.8 m | Open deck with passengers, stairs that bend |
| `Ladybird` | Bus of 1928, 8.8 m | Round, with dots and trunks on its roof |
| `Dragonfly` | Bus of 1955, 11 m | Windows in the edge of the roof |
| `Swallowtail` | Bus of 1979, 17.8 m | A joint with bellows |
| `Firefly` | Bus of 1996, 12 m | Low, with dots of light |
| `Magpie`, `Wagtail`, `Swift` | Mail vans | A letter on both sides |
| `Donkey`, `Ox`, `Bison`, `Mammoth` | Trucks | A body for each kind of goods. The Mammoth has a trailer |
| `Hazel` | Tram of 1892, 9.2 m | Open ends, pole with a wheel |
| `Linden` | Tram of 1926, 14 m | Doors on both sides |
| `Maple` | Tram of 1954, 19.6 m | A joint, one cab |
| `SilverBirch` | Tram of 1990, 27 m | Two equal halves |
| `Oak` | Goods tram, 13 m | A deck between two cabs, with the same bodies as the trucks |

## In the game

`Road` has the order of `rv::RoadModels()`, and `Goods` that of `rv::CargoLook`, so a cast is enough. For each vehicle, in each frame:

```cpp
rv::art::RoadArt art;
art.road = static_cast<rv::art::Road>(vehicle.model);
art.goods = static_cast<rv::art::Goods>(rv::SpecOf(vehicle.kind).look);
std::vector<rv::art::V3> holds;
for (double behind : rv::art::HoldsOf(art.road)) holds.push_back(place of traffic.Point(vehicle, behind));
out.clear();
rv::art::PoseRoad(art, holds, vehicle.travelled, out);
```

- `HoldsOf` tells which places it needs: the nose, the axles or bogies, and for trams the tail. The front wheels steer by themselves, and bogies follow the rails.
- For the same `road` and `goods` it always gives the same number of pieces in the same order. **A piece of -1 is not there now.** Multiply `scale` and `stretch`.
- `fill` goes from 0 to 1. Heaps rise, and logs, boards, sacks, crates, rolls and animals come one after the other. Tanks, closed boxes and safes look the same when they are empty.
- `colour` is the colour of the goods, such as nearly black for coal. `company` colours the vehicle.
- `doors` goes from 0 to 1 at a stop: the leaves slide open beside the body. Doors of buses are on the right side, because traffic drives on the right.
- `turned`: `flips` is odd. The places stay as they are, counted from the end that is in front now.
- When a part is still inside a depot, hide the vehicle, or let the depot hide it.

**Trams** take their current at `TRAM_WIRE`, 5.2 m above the road. Rails lie 1.5 m apart, and as high as the road; the edges of the wheels go 3 cm deeper, into the groove.

**Private cars:** `PoseCar(car.look, year, holds, car.travelled, out)`, with `CAR_HOLDS` for the places. It gives five pieces. The year decides which of the eight kinds are seen, and each has twelve colours.

## Marks

`MarksOf(art)` gives places in the frames of `FramesOf(art, holds)`; `part` says in which of the two. For cars there are `CarMarksOf()` and `CarFrame(holds)`.

| Kind | Use |
| --- | --- |
| `Front`, `Rear` | White and red lamps at night. A tram with two cabs has both kinds at each end: take the front ones that point the way it goes |
| `Inside` | Warm light behind the windows |
| `Smoke` | From the exhaust: a little when it starts, much for a breakdown |
| `Spark` | Where a tram touches its wire, now and then at night |

Lamps have the surface `Lamp` and windows `Glass`.

## Good to know

- The bodies of trucks are parts of 1.2 m that stretch a little, so one set fits all lengths. A long trailer has about 45 instances. Beyond about 300 m the vehicle and its body are enough.
- The heaviest vehicle is a trailer with animals, with 0.3 million triangles in full.
- Vehicles are 2.5 m wide without their mirrors, and open doors reach 10 cm further.
- `rvart_export road.bin -300` to `-306` gives them to look at.
- Nothing of this ran in Unreal or on Windows yet.
