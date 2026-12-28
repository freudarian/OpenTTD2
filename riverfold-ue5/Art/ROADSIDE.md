# Depots, stops and yards beside roads

`include/rvart/roadside.h`, for everything that buses, trucks and trams need beside a road. All of it is written new for Riverfold. `rvart_export x.bin -1000` to `-1004` gives it to look at.

## Depots (`rv::Yard`)

```cpp
rv::art::RoadDepotArt art;
art.tram = yard.tram; art.company = colour; art.seed = yard.id;
rv::art::Frame gate;                       // o = yard.p, x = yard.in, y = {-in.y, in.x, 0}
WorksLook look = BuildRoadDepot(art, gate); // Once.
PoseRoadDepotDoor(art, gate, open, out);    // Two pieces, always in the same order.
```

- It fills the 18 x 16 m of the rules and brings its own floor, which also covers the 2.2 m before the door. Level the land to `yard.p.z`.
- The door is 7 m wide, because long vehicles swing out in the bend: 3.2 m to one side for the longest tram. Open it fully in about 1.5 seconds before a vehicle comes to 12 m from the gate, or before one drives out. Close it when nobody has been there for 3 seconds.
- `Traffic::Point` gives false from 3 m behind the gate. Go on in a straight line along `in` for those places, and hide each half of a vehicle when its last axle is inside. Then nothing comes through the back wall.
- The lamps inside are marks too, for the night.

## Stops at the kerb (`rv::Berth` without `yard`)

- `along(s)`: the edge of the asphalt, `s` metres from the middle of the berth, at the height of the road. x points away from the road, and y along it. For the kerb on the right side of an edge that is `half` metres to the right, with y in the direction of the edge.
- `forward`: whether vehicles drive the way y points. The post stands where their front stops.
- `BuildStop` gives the post, a shelter (wood and tiles, or glass from 1965 on), a bin, benches and flowers. A truck stop has shelves with parcels, a scale and a hand truck. Where the pavement is narrower than 2.2 m, as on country roads, there is only a post and a bench. Give `room` when the land behind it is free.
- `PaintStop` gives the lines on the asphalt as a mesh, 12 mm above the road. A tram stop only gets a line at the kerb.
- `PoseWaiting(stop, count, out)`: 0 to 12 people, or goods at a truck stop. Use for example one for each 8 units that wait there.

## Yards with bays (`rv::Slab` with `bays`)

- `corner`: the edge of the pavement at `Berth::from` when vehicles drive in there (`BaySide().forward`), else at `Berth::to`. Its height is `Slab::z`, x points into the yard, and y to the way out.
- `PaveBayYard` gives the ground as a mesh: asphalt, lawn, lines and arrows. `road(y)` is the height of the edge of the pavement above the yard, for the first metre.
- `BuildBayYard` gives the platforms between the bays with roofs, a waiting hall with a clock or a store with a platform for goods, lamps, trees and a hedge. Everything stays off the ways of `rv::BayLine`; a test checks that for 2 to 10 bays.
