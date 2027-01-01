# Aircraft and airports

Rules for gameplay description 15. Files: `airfield.h` (airports), `planes.h` (aircraft), `plane_models.cpp`, `planes.cpp` (the ground), `flights.cpp` (the air), `fleets.cpp` (commands, age, saving). All numbers are in `tuning.h` with a reason, those of the models in `plane_models.cpp`. Tests: `air_test`.

## In the world

`World::Air()` gives the aircraft, `PlaneCommand` goes into a `Command` as for ships, and airports are stations. Aircraft are in saved games (the part `fly `), in undo, in the figures of a company and in `Digest` and `Piece`. `sky_test fly` plays with them, saves and loads in between, and compares both games.

- An airport is a slab of a station: `BuildStation` with `StopKind::Air`, `bays` for the size (1 to 8), and `field` for stands, hangars, runways and length (0: as usual). `along` changes the airport at that place. Its stands are berths.
- Sizes 7 and 8 came with version 48 and stand at the end of the list, so that saves keep their numbers. The Commuter airport (1966, runway 640 m, stands for wings of 30 m) lies between the grass strip and the town airport, the Intercontinental one (1988, 14 to 20 stands, two runways of up to 2,600 m) above the International one. So whoever needs the order of sizes compares `FieldSpec::length`, never the number, and asks `length == 0` for a field for helicopters. Every aircraft has an airport in its first year (test `air_places`).
- An airport lies at the average height of its ground, but higher when a hill before or behind its runway would be in the way, up to `FieldSpec::cut` (16 m, for a City airport 24, for an International one 28) above its lowest ground (`GroundFor`, test `sky_field`). The price of the earth tells what that costs. Measured around 80 towns: 1024 places for a small airport, before 633. Up to 6% of its ground (`BROOK_PART`) may be a brook, which goes through a pipe, or a corner of a beach, which is filled up, both at most 2.5 m deep. That made four times as many places for a town airport.
- A road or track beside the airport that lies higher or lower than it keeps room for its bank: as many metres more as it differs in height, up to 10. Otherwise the level ground of the airport took the land away from below that line.
- Noise: half of it is left `NOISE_FAR` (300 m) further on. With 800 m the villages of a map of 8 km refused 94 of 100 places for a City airport by themselves, and an International airport had no place at all. Counted around 80 towns, City airport / International: 6 and 0 of them had a useful place, now 54 and about 40. More than half of the price is then earth.
- `NearestStation` also works for a new airport: the nearest place around, at most 2 km away, turned as little as possible. `MayLie` sorts out most places first by noise and 45 points of the ground. A tenth of a second on average, at most 1.4, so only on another thread. The tool asks it when the mouse has rested for 0.4 seconds (`Hand::rests`) and the place is refused, and shows "Nearest place", "Price there" and a mark. Beside 66 towns it found a place for a City airport in 256 of 264 tries, on average 800 m away.
- The tool for airports says how far the best aircraft on sale flies ("The longest flight now"), and how far the nearest own airport is, in red when that is too far (`Farthest`). Before, two airports could be paid for which there was no aircraft yet.
- `InTheAir(layout, p, room)` says why something high cannot stand before or behind a runway.
- `Planes` works as `Ships`: `Do`, `Step(scene)` in each tick, `Danger(layout)` before a change of stations, `Merged`, `Closed`, `FactsOf`, `Copy`, `Digest`, `Fields`, `Loaded(layout)`, `Waits` and `Knows`. Numbers of aircraft begin at `3 << 28`.
- Oil rigs have a third berth for helicopters: `WithRigs` adds it. Its slab has 3 `bays` now.
- Settings: `AirPace` (how much slower than on paper), `AirAccidents` (never, rare, real), `AirRange`. Breakdowns, the most aircraft and noise are settings of their own.
- `BuyPlane` needs an airport with a hangar. `CloseAirport` closes it for landings: nobody new comes, and those on the ground may leave. The number of a hangar in orders and in `BuyPlane` is that of the slab.
- `Danger` refuses to change or remove an airport while somebody rolls, stands or takes off there, or while aircraft are in its hangar. An airport that grows needs it empty too. So close it first.
- With `along`, more stands, hangars or runways, or a longer one, are added to the same airport. With the `bays` of one with a longer runway it becomes that kind, when that is built in this year: it keeps its station, its number, its height and the start of its runway, and costs the difference in price. It never shrinks, and a field for helicopters gets no runway (`Grows`).

## For the picture

- `Out(plane)`: visible. Its place is `p`, `z` (its wheels), `dir`, `BankOf` and `PitchOf`. Between two ticks take the middle of both, as for ships. The shadow falls on the land below `p`.
- `PlanOf(slab)` gives every line on the ground: runways, lanes, stands and hangars. `phase` says what it does: wheels go in when `Flying`, and out when `Landing`. The propeller of a helicopter turns from `Rising` to `Sinking` and while it rolls.
- A wreck: `wrecks`, with its place and direction, until the runway is cleared after a minute.
- Windows: `StatusOf`, `ReportOf(airport)` (how busy each part is, and a sentence on what holds things up), and `WarningsOf(model, orders)` for the buying window. `OddOf` has the same warnings for the order list.

## How it works

**At a stand** stairs and trucks come, stay, and go before the aircraft leaves, also when there is nothing to load. `ServeTicks(model)` is how long they take to come, and as long again to go: 4 seconds, and up to 9 for an aircraft of 50 m. Between that lie at least 2 seconds. So the smallest stands for about 12 seconds and the largest for 20. **For the picture:** `Planes::Served(plane, tick)` goes from 0 to 1 and back to 0 in that time. Give it to `served` of `PoseStand`, instead of a time of your own. With 20 aircraft on three stands, 8% fewer land than without this time; with enough stands, nearly none.

**On the ground** an airport is cut into pieces. An aircraft takes the next piece before its nose comes in, and gives it back when its tail is out. Who waits longest goes first, except when that one waits for the other. A few pieces of the circle past the stands always stay free, so that it never fills up.

**In the air** it follows straight lines and circles. Its height depends on the distance, the hills and its direction. Two that would meet pass above and below each other. The straight line before the runway lasts 15 seconds (`FinalOf`): 1 km for the heaviest and 430 m for the lightest, so that a short flight of a small aircraft is not mostly landing. On ten short flights of 1925 and 1960 this made each one about a fifth shorter, and the longest took 3,020 steps instead of 4,233.

**Landing** needs a free stand, a gap behind the one before, and a way out of the runway. Until then it circles beside the airport. Every aircraft has its own height there, 80 m apart, and when the lowest one lands the others step down. Helicopters have their own circles on the side of the terminal. If the runway is not free at the last moment, it goes up again and keeps its turn. Two whose circles overlap and that would have to pass through each other's height take each other's place, also when their airport has just been closed (`StepDown`). Whoever comes down stays above those who wait until it has left their circles.

**A busy runway:** the next one lines up while the one before it still rolls away, and may land behind one that has just left the ground. Aircraft stay at their stands while many stand in the row before the runway, or those who landed would have to stand behind them. One runway of a large airport takes a landing or a start each 45 seconds or so (test `air_busy`).

**With two runways** the second one is for landings and the first one for starts. Those who have landed cross the first one, and starts wait for them. They may cross right behind one that starts.

**Over a point:** `PutPoint{x, y}` makes a point anywhere on the map, and the `id` of the answer goes into an order `OrderKind::Waypoint`. `DropPoint` takes it away, `NameMark` renames it, and `Planes::points` has all of them. An aircraft flies exactly over it, without slowing down, and goes on to the next order. The points count for its range, so an order that is too far says so. An order list with one airport and a point is a round trip. Nothing stands at a point, it costs nothing, and only the company that made it can use it: at most 500, and 100 m apart. **For the picture:** show the names only while the player chooses orders.

## Choices that players may notice

- Speeds above 150 km/h count for a third in the world, so a jet does about 400 km/h: twice a fast train. Windows and ratings use the speed in the world.
- Aircraft roll faster than real ones, because a year takes 15 minutes. A round trip takes 5 to 14 minutes with everything.
- "Stop" works at a stand or in a hangar. In the air an aircraft always goes on.
- An order that is out of range, or for an airport whose stands are too small, is refused at once. A runway that is too short is allowed with a warning.
- A crash happens only at a landing. Rare: only on a runway that is too short, up to 12% of the landings when it is half as long as needed. Real: up to 40%, and very rarely with a worn aircraft on a good runway. Stations of the company within 6 km lose their good name for half a year.
- A defect makes it fly slowly for a minute.
- When an airport is closed, aircraft take their next order. If no airport is left, they circle where they are.
- A helicopter lands on any stand. On an oil rig there is room for one. It leaves after two minutes when another company waits.

## Not made

- Fuel. An aircraft can circle for ever.

## Known

In 24 long test flights with up to 40 aircraft between two airports that are far too small, two aircraft came through each other in the air once, for a moment, and a few passed within 20 m of height. That has no effect in the rules: a crash happens only at a landing.
