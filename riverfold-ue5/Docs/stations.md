# Stations, ratings, loading and travellers

The rules of gameplay file 05 and the rest of file 07. Code: `Sim/include/rv/station.h`, `src/layout.cpp` (where a platform fits), `src/station.cpp` (names, reach, ratings, loading) and `src/travel.cpp` (where people go). All numbers and their reasons are in `tuning.h`. Tests: `rv_station`.

Nothing here is connected to `World` or to the game yet. This file says how.

## What there is

- **Layout**: every platform and stop. It never changes once it is in the world, like the network, so a thread can keep reading it. `Berth` is a stretch of track or road where vehicles stop. `Slab` is the platform itself, with the numbers that `Art` needs.
- **Stations**: everything that changes: names, ratings, waiting cargo, lines, and the ways of travellers.

## For the world (maps thread)

1. Hold a `Stations`. Give `Economy` an `Outside` that calls it: `Claims` and `Arrive` go to the functions with the same names, `FactsOf` uses `Parts` and `Served`, `Merged` calls `Merged`. In `Closed`, take the parts of that company out of the layout and call `SetLayout`.
2. In each step: `economy.Step`, then `stations.Step`, then the vehicles.
3. A command "build a station" holds a `StationDraft`. It calls `PlanStation` with `Around()`, as for `MakePlan`, checks `CannotPay(plan.cost)`, pays, fells the trees (`ClearAlong` with each line in `plan.felling` and `plan.clear`), puts `plan.after` into the world as the network when it is there, shapes the land with `CorridorOf` each edge in `plan.fresh` and with `plan.pads`, and calls `SetLayout(plan.layout, ..., plan.style)`. The preview uses the same plan on another thread.
4. Removing: `PlanRemoval`. Refuse when `Busy(berth)` is true for a berth that is missing in the new layout.
5. Undo keeps the layout beside the network. A station that comes back starts without cargo and ratings.
6. Other building commands need three questions. All are cheap.
   - After `MakePlan` divided tracks or roads: `FollowSplit(layout, before, after, plan.split)`. Null means a switch or crossing inside a platform: refuse it. Otherwise it is the new layout.
   - Before removing an edge: `HoldsStop(layout, edge)`.
   - For new roads, tracks, houses and industries: `OnPlatform(layout, point, room)`.
7. Add `Stations::Digest`, `Save` and `Restore` to those of the world. `GoalRule` is for the host only.
8. Towns with houses of their own can replace `LifeOf(House)`: people, jobs and shops for each house.

## For trains and other vehicles (game thread)

A vehicle keeps a `Caller` and a list of `Hold` (one for each kind of cargo in each wagon), and saves both.

1. When its list of orders or the number of vehicles changes: `SetLine(line, company, stops, vehicles, speed)`. Stops are station numbers, in order. Out and back is `[a, b, c, b]`. A vehicle without shared orders is a line of its own. Without a line it takes no people or mail with a destination.
2. Fill in `vehicle, company, fleet, line, stop, kmh, age, load, unload`. `stop` is the place in the list of the line.
3. When it stands still at a platform: `Begin(caller, berth, length in decimetres, holds, economy)`.
4. In each tick: `Handle`. It gives true when the vehicle may leave. A vehicle that must go earlier can always go. `caller.why` says why it takes long: "The platform is too short, ...".
5. When it leaves: `Leave`. `caller.total` is for the floating number, `caller.earned` is for the vehicle. A transfer counts in both, and is not paid yet.
6. Sold or crashed: `Vanish`. An accident at a station: set `boost` below 0 and `boost_until`.

`ChooseBerth` chooses between platforms that the train can reach: the way is in metres, and a taken platform counts as 1,500 m more, a short one as 700, turning around as 400. `StopAt` gives the place of the front of a short train: near, middle or far. `FullOf` is the percentage above the vehicle.

Orders to load: what is there, full with all kinds, full with any kind, nothing. To unload: what is accepted, everything, transfer, keep aboard.

## For the picture

- `Slab`: `line` and `At(s)` for the middle at the height of the top, `width` 4 or 7 m, `left` and `right` (not 0: a track on that side), `stairs` (where the stairs of a footbridge begin, the same on all platforms that were built together), `hall` with `HallAt()` and `HallFront()` for the station building. Left is `Direction.Left()`, so from x towards y. `PlatformSite` in `Art` has x to the right: check the side once on the screen.
- `Station::label_x, label_y, name, style`, `waiting`, and `ReasonsOf` for the window of the ratings.
- `StationPlan`: `area` with `reach` for the served area, which is shown as it is: a distance from the platform, not along streets. `wagons` for how many wagons fit, `slope`, `problem` and `where`.
- `WishesOf(town)` for the window of a town. `Service::full` and `ride` for lines on the map.

## Choices, so that they can be changed

- Platforms are always level. The land may slope up to 3% in any direction. The earth is 7 m high or deep at most.
- Tracks and platforms alternate: track, platform of 7 m, track, then the next pair. The last one of an odd number gets a platform of 4 m. Up to 12 tracks, 20 to 450 m long.
- A platform beside a track that exists makes that part level, and the climb before and after it stays at 2.8% at most. When there is no room for that, it is refused with the reason.
- Reach: railway 420 m, bus 170 m, truck stop 200 m. Docks and airports come with ships and aircraft.
- A new part joins an own station within 70 m by itself. A station is at most 900 m wide.
- Ratings start at 55% when the first vehicle comes. A line of 5 km with three trains at 60 km/h reaches about 70%. One month without a train costs about 5 to 10 points in a hundred, half a year brings it below 30%. After a year without vehicles nothing is collected.
- People choose by time: half the time between two vehicles, the ride, 30 seconds for each change, and up to 30% more for a full vehicle. They take the vehicle that stands there when it is at most 20% slower than the best way.
- Large and near places attract more. A place that takes five minutes attracts half as much. Everybody who went somewhere goes home again.
- Not everybody travels: more and better destinations bring more travellers.
- When a line closes, people on the platform look for another way. Without one they go home. Those aboard leave at the next stop and pay nothing.
- Mail also has a destination. All other cargo goes to anybody who takes it. The setting can be changed for each kind.
- Not there yet: walking along streets and over bridges, entrances, own platforms for a line, sharing cargo between waiting vehicles in place of first come first served.
