# Depots, stops, yards, traffic lights and tram rails

`include/rvart/roadside.h`, for everything that buses, trucks and trams need beside a road. All of it is written new for Riverfold. `rvart_export x.bin -1000` to `-1006` gives it to look at.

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

### For trams (`Slab::rails`)

Set `BayYardArt::tram`. The yard is then 60 m deep, with bays of 28.5 m, two platforms with roofs beside each other along each bay, and posts with wires across all bays. `BayYardLong(bays, true)` is as long as `rv::BaysLong(bays, true)`. Rails and the wires along them are not in it, because they follow the rules: call `PaveTramRails(line, TramBed::None, mesh)` and `HangTramWire(line, out)` for `rv::BayLine` with `In` and `Out` of each bay and `Join` once, and with `far` where `BayFar` says so. A second line on the same place is not needed for the lanes at the front and the back, but does no harm. `rvart_export x.bin -1006` shows one.

### One bay beside the lane (`BaysLong(1)`)

`LayArt` is for a slab with one bay. It has no new pieces.

- `along(s)` is the edge of the asphalt as for a stop, but `s` is counted from the middle of the 54.2 m, not from where the bus stands. `half`, `side` and `kerb` come from `RoadSpec`, and `lane` is how far the middle of the lane beside the kerb lies from the middle of the road, always positive. With them the same functions fit a street, a country road and an avenue.
- `PaveLay` gives the ground as a mesh for each bay: asphalt with slanted ends along `In` and `Join` of `BayLine`, lines, kerb, the pavement around it and grass in the two corners. It covers everything from `half` to `half + side + 3.4`. **Leave out the road's own kerb and pavement on that side over the 54.2 m.** Both ends are as wide and as high as the pavement of the road, so they join.
- `BuildLay` gives the post, shelter, bench, lamp and bushes. The strip behind the bay is as wide as the pavement. On a country road that is only 1.2 m, so the shelter stands 9 m further on, where the bay gets narrow again. There the kerb rises from 2 to 14 cm along the bay, for people who get in.
- `PoseWaiting(StopOf(lay), count, out)` gives the people or goods.
- Tests check for the three roads, with traffic on the right and on the left, that nothing stands within 1.3 m of the way of a vehicle, and that the ground has no holes. `rvart_export x.bin -1007` shows a street, `-1008` a country road and `-1009` an avenue.

## Traffic lights (`Traffic::LampOf`)

For each arm where `LampOf` is not `None`, once per arm:

- The frame: the edge of the asphalt at `Lanes::End(way)` minus .8 m, on the side where vehicles drive, at the height of the road. x points back to who is waiting.
- `PoseRoadLight(light, frame, out)` gives 5 pieces, or 10 when `wide` is set, for roads with more than one lane in this direction. Only the tint of the lenses changes.
- `ShowOf(green, seconds)` adds amber for 1.3 seconds after a change. The rules only know red and green.
- `PaintWait` gives the white line, `width` metres of lanes.

## Tram rails and wires (`Edge::tram`)

- `PaveTramRails(line, bed, shape)` for each lane of a road with rails, with `TramBed::Setts` for stones between the rails. The line lies in the middle of the lane, on the road. For a road of the kind `Tramway` use `None`: its tracks lie in grass.
- Over a crossing, call it with `None` for each `Turn::line` whose two roads both have rails, and which does not turn around. Rails may cross each other there. Take each line once.
- `HangTramWire` with the same lines gives the wire. Its pieces are stretched along x.
- `BuildTramPosts` for each road, from crossing to crossing. `tracks` are the offsets of the lanes. Use `free` to keep posts away from gates and stops.
- `TramDepotLine` gives the bend into a depot, for both functions. The floor of the depot has its own rails from there.
