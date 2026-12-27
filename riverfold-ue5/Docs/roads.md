# Road vehicles and traffic

The rules of gameplay file 10, for everything that drives on roads. Code: `Sim/include/rv/streets.h` with `src/streets.cpp` (lanes, turns, level crossings, depots beside the road, waypoints), `include/rv/traffic.h` with `src/road_models.cpp` (what can be bought), `src/traffic.cpp` (driving) and `src/trips.cpp` (finding the way, stops, depots, commands). Orders, groups, service and replacement are those of trains: `include/rv/dispatch.h`. All numbers and their reasons are in `tuning.h`. Tests: `rv_traffic`.

`World` does not have them yet.

## What there is

- **Streets**: depots, waypoints, the rule of a crossing, road works, and the side on which traffic drives. It never changes once it is in the world, like the network.
- **Lanes**: what follows from the network and Streets: lanes, every turn over a crossing with its line and speed, which turns meet, level crossings. Never saved. After a change only the new parts are made again.
- **Traffic**: everything that changes: vehicles, private cars, jams, traffic lights, orders and groups.

## What the lanes need from a road

- `SpecOf(e.road)`: `lanes`, `lane` (width of one), `half`, `side`, `kmh`, `cars`.
- `Edge::one_way`: 1 from a to b, -1 the other way, 0 both. `Edge::tram`: rails.
- The path of the edge is the middle of the road, also on a one-way road.
- `Edge::cut_a` and `cut_b`: vehicles wait there, and turns begin there.
- `Edge::crossings`: where it crosses tracks at the same height.

## In the world (maps thread)

- Keep one `Traffic` beside `Railway`. In `World::SetNet` call `traffic.SetStreets(net, streets, split)` after the railway. Vehicles go on where they are, also when a road is divided or becomes another kind.
- **Roads that are divided**: `FollowSplit(streets, after, split)`. Null: refuse the plan, because a new crossing would lie in front of a gate.
- **Another kind, direction or rails**: `traffic.Danger(next network)` says why it must wait. Empty: do it.
- **Taking a road away**: refuse when `traffic.Holds(edge)` or `HoldsStreets(*streets, edge)`. Private cars just disappear.
- **Building** (`RoadDraft`): `PlanStreets(place, traffic.Map(), stops, company, draft, around)`, then `traffic.Danger(plan.streets)`, pay, `SetStreets`, and level the ground of `plan.pads`. A removed depot frees `PadsOf(yard)`. `OnYard` keeps other buildings away from a depot, as `OnDepot` does. Undo: `StreetsWithout(now, before, after)`, and `FitsOn`.
- **Commands** (`TrafficCommand`): `traffic.Do(company, command, scene)`. `CarsRule` only for the host.
- **Each step**, after the trains: `traffic.Step(scene, [&](uint32_t e, double s, double t) { return rail.Coming(e, s, t); })`. A train that finds a vehicle on a crossing destroys it.
- **Companies**: `Merged`, `Closed` and `FactsOf`, as for `Railway`.
- **Road works**: `DigUp(centre, radius, until, seed)` gives the new Streets for `Favour::RoadWorks`. Streets with stops or depots stay open, and nobody can be shut in. They end by themselves.
- **Saving**: `Fields`, then `Loaded(net)`. False: the save is damaged.
- Numbers of road vehicles start at 1 << 28, so orders, lines and news never mix them up with trains.

## For the picture (game thread)

- `Point(vehicle, behind, p)`: a place on its way, so many metres behind its front, on the surface of the road. Ask it for the axles: with a joint, for both halves. False: that part is inside a depot. `HeadOf` for the camera.
- `vehicles` and `cars` both are a `Mover`: `speed`, `travelled` for the wheels, `body` for the length. `Car::look` chooses shape and colour.
- `RoadVehicle::flips`: with an odd number the other end of a tram is in front.
- `LampOf(node, way)`: red, green, or no lights at that crossing. `GateClosed(edge, number)`: the barriers of `Street::gates`.
- `wrecks`: vehicles that were hit by a train, for one minute.
- `JamOf(way)`: seconds that vehicles lose there, for the colours of the traffic picture.
- `Streets::works`: these streets are dug up.
- `Turn::line`: for arrows, stop lines and tram rails over a crossing.
- `StatusOf(vehicle)`: one clear sentence. `RoadModels()`: 17 models, 5 of them trams.

## The rules that keep them apart

1. On a lane everybody keeps enough distance to brake for the one in front.
2. A turn over a crossing is given to one vehicle when nobody is on a turn that meets it, and there is room for the whole vehicle behind the crossing. The larger road goes first, then who has waited longest.
3. Who uses a piece of the other lane, to overtake or to cross it, has it alone for that time.

A test looks at each vehicle on its real place, all the time, and fails when two touch.

## Choices, so that they can be changed

- Traffic drives on the right. `Streets::left_hand` changes it while there are no vehicles.
- Lights come by themselves at a crossing where vehicles wait long, from 1920 on, and go when it is quiet. The player can choose lights or none.
- Two vehicles stand behind each other at a stop that is long enough. The next ones wait on the road, or go to another place of the same stop where fewer are on their way.
- A vehicle without a way drives around, so that it does not block a road.
- After 30 seconds at a crossing somebody goes before the larger road. After 75 seconds it may stand on the crossing. When all in a circle have waited two and a half minutes for each other, one is towed to the nearest own depot, with a message.
- A depot lets out one vehicle at a time. One that is waited for too long before its gate is passed, and tried again after going around.
- Private cars: one for 30 people, from 1905 to 1965 more and more, at most 2,500 on the map. They come out of driveways and go into them, do not turn on purpose into jams, and stay off highways when they begin.
- Trams never turn on the road. With two cabs they go back where the rails end, with one they need a loop.
- Service, breakdowns and age as for trains, but a depot must be within three minutes.

## Roundabouts

`PlanRing` (rv/ring.h) turns a crossing of three or more roads into a roundabout. It is a circle of ordinary one-way streets, so the picture and the traffic need nothing new; `OnRing(edge)` tells which ones.

1. `Traffic::Danger(plan)`: why it must wait, for the player. Empty when it can be built now.
2. `SetStreets(plan.divided, plan.streets, plan.split)`: the roads cut at the circle.
3. `SetStreets(plan.after, plan.streets)`, with `plan.layout` for the stations: the middle is gone and the ring is there. `plan.fresh` and `plan.touched` are for `FitLand`.

Choices: 28 m to the middle of the road if there is room, else 24, 20 or 16 m; the player can choose 16 to 40 m. Small ones cost speed: in a busy town with one at each second crossing, buses drove 5.2 m/s with ordinary crossings, 4.9 to 5.3 with 28 m, 4.3 with 20 m and 2.5 with 16 m. Who is on the ring goes first, there are never lights, and vehicles enter while it is less than half full. No trams, highways, bridges, stops or depots on it.

## Yards with bays

For busy stops of buses or trucks (rv/bays.h). `BuildStation` makes one when `StationDraft::bays` is 2 to 10; the mouse gives the road and its side. It joins a station like any other stop, also one with trains.

- In the layout it is a `Slab` with `bays` above 0 (no platform: `z` is its ground, `line` its middle along the road, `width` how deep it is), and one `Berth` for each bay with `yard` and `bay`. So houses, roads, clearing, undo and removal treat it as they treat a platform, and it goes as a whole.
- World, before a yard is removed or cleared, also by undo: `Traffic::Danger(next layout)`. Empty when nobody is inside. `Stations::Busy` only knows those who stand in a bay.
- For the picture: `BayLine(lanes, berth, slab.z, part)` gives the ways, `Traffic::Point` the vehicles as everywhere. The ground is level inside, but the first metre beside the pavement follows the road, up to 0.8 m higher or lower: the asphalt should hide that.

Vehicles come in at one end, drive around the back into a bay, and leave along the front at the other end. They follow each other at a distance, and who passes in front of a bay goes first. Whoever comes to a full yard waits on the road for 30 seconds, and then drives around once.

Choices: 60,000 and 30,000 for each bay, plus earth. 55 m of straight road without a crossing for 2 bays, and 5 m more for each further one; 38 m deep. The road may climb 1.2 m along it. Only from the lane beside it: who comes from the other side turns around at the next crossing. No trams.

## Not there yet

- Footpaths and cycle paths, tolls. A yard cannot be reached across the road.
- Drive-in stops at a station building.
