# Trains, signals, orders and timetables

The rules of gameplay files 03, 04 and 06. Code: `Sim/include/rv/rails.h` and `src/rails.cpp` (signals, depots, waypoints), `include/rv/train.h` with `src/models.cpp` (what can be bought), `src/railway.cpp` (finding a way, claiming track, driving, accidents), `src/orders.cpp` (orders, timetables, words) and `src/yard.cpp` (commands, age, service, replacement). All numbers and their reasons are in `tuning.h`. Tests: `rv_railway`.

`World` does not have them yet. The simple `rv::Train` in `world.h` can go when this is connected.

## What there is

- **Rails**: signals, depots and waypoints. It never changes once it is in the world, like the network.
- **Tracks**: what follows from the network and the signals: where a train can go on, which pieces of track belong together, where two tracks lie too close together. Never saved.
- **Railway**: everything that changes: trains, lists of orders, groups, rules for replacement, accidents.

## In the world (maps thread)

1. Keep one `Railway`. Seed it from the map, like `Stations`. Save it as one block through `Fields`. After reading call `Loaded(net)`, which finds the rest again and gives false when something does not fit. All fields are numbers.
2. In `Step`, between `stations->Step` and `TellTowns`: `Railway::Scene s{*economy, *stations, place}; railway->Step(s);`
3. **After every change of the network**: `SetRails(net, rails, split)`. `split` is that of `Plan`. Before that, `FollowSplit(rails, after, split)` gives the signals on the new edges. Null means that the plan must be refused: "There is a signal, a waypoint or a depot in the way."
4. Commands: `BuildRails{RailDraft}` makes `PlanRails(place, railway->Map(), layout, company, draft, railway->LongestOf(company), around)`. When it is `ok`, ask `Danger(plan.rails)`; when that is empty, pay `cost`, shape the land for `pads` (only a depot has them), and call `SetRails`. `TrainCommand` goes to `Do(company, command, scene)`, which pays by itself. `ChooseTurning` is for the host only.
5. An edge cannot be removed, changed or lifted while `Holds(edge)`: a train has claimed it. Also not while `HoldsRails(rails, net, edge)`: a depot or waypoint would lose its track. Signals on an edge that is removed go with it: `WithoutEdge`.
6. Roads, tracks, houses, industries and platforms stay off a depot: `OnDepot(rails, p, room)`, next to `OnStation`. `PadsOf(depot)` is its ground.
7. Undo: `RailsWithout(now, before, after)`, and `Danger` and `FitsOn` before it is used.
8. `Merged` and `Closed` as for the stations. In `Closed`, first the trains, then the tracks. `FactsOf(company, day)` gives vehicles, property and signals for the value and performance of a company: add the numbers of the stations and lines to it.
9. A platform cannot be removed while `Stations::Busy(berth)`. That is so already.

`Find` leaves out tracks of other companies, and plain tracks for electric engines.

## The one rule

A train claims track before it drives there, and gives it back behind its last wagon. Claims are exact lengths of track, not pieces: two trains can stand one behind the other on the same track. `Blocker` refuses a claim when

- another train has claimed the same track, or track so close beside it that wagons would touch;
- its own wagons are in the way;
- the claim begins at a block, entrance or exit signal, or lies in a piece without any path signal, and another train is in that piece.

So signals only decide where trains wait and how careful they are. Removing or changing a signal can never bring two trains together, and nothing about that has to be refused.

A train claims up to the next signal in its direction, its platform, a depot, or the end of the track. It asks when it would have to brake soon, not earlier. When it does not get the track it brakes. Whoever has waited longest asks first.

## For the picture (game thread)

- `Pose(train, car, behind, front, back)` gives the two pivots of a car at the top of the rails, for `PoseCar`. False: it is in a depot, so hide it. `behind` is the distance back from the place in this step, for drawing between two steps: `(1 - part) * speed * STEP`. `Turned` is `turned`, `travelled` turns the wheels. `RailCar::model` is the place in `TrainModels()`, with the names of `Art`: Kestrel, Coach, Coal wagon, Grain wagon. Others take the nearest shape for now.
- `train.holds` with `hold_car`: what each wagon carries. `made` has the length, weight and power.
- `LightOf(signal)`: green or red, and for whom or because of whom. `ClaimOf(train)`: claimed track. `train.want`, `block_x`, `block_y` and `blocker`: the way that a waiting train wants and where it is blocked.
- `StatusOf(train)`: one clear sentence. `NameOf(order)`, `OddOf(list)`, `BoardOf(station)`.
- `jams`: trains that wait for each other, with the reason and the way out. The command `SolveJam` does it.
- `RailPlan`: `problem` and `where`, `cost`, `fresh`, `room` in metres between a signal and the switch behind it, and `tight` when the player's own trains are longer: draw it orange.
- `TrainState::Broken`: dark smoke. `Turning`: the engine changes ends. `Spot` of the driver after passing a red signal: `sight`.
- Doors of a depot open when `HoldsDepot(depot)` and a train is close, or is partly inside.
- Level crossings: `Coming(edge, s, seconds)`. Close them when it is true for 10 seconds.
- A signal stands 2.6 m beside the track, on the side that is chosen for the whole game. Tracks closer than 5.2 m need a gantry, see `Art/TRACKSIDE.md`.

## Accidents

Trains crash when they touch. The rules prevent that, except for a train that the player sends past a red signal with `PassRed`. It drives at 15 km/h until the next signal. The driver stops for wagons on the same track, but does not see trains from the side or a train that comes closer.

`wrecks` has the event for the picture: place, tick, speed at which they met, both trains, number of vehicles and dead. The trains stay where they are with `TrainState::Crashed` for one minute, and block the track. Then they are gone. Cargo and people are lost, the company gets nothing back, there is a page in the newspaper, and for half a year the ratings of the company's stations are 12 points in a hundred lower. Road vehicles on level crossings come with the roads.

## Choices, so that they can be changed

- A train gets going three times as easily as a real one of the same weight, but hills are as hard. A Kestrel with 8 full wagons needs about a minute and a half to 60 km/h.
- A train that is too heavy for a hill still climbs at walking speed, so no line is blocked for ever. Its window says so.
- Track without any signal is one piece for one train. A piece is a path piece as soon as one path signal leads into it.
- A depot stands at the end of a track, for one track. It has room for any number of trains.
- Trains turn around in stations and at the end of a track when that way is shorter: 3 seconds, and 0.6 more for each wagon, or 0.15 with a cab or engine at both ends. Turning costs as much as a detour of 500 m, a track with another train 600 m.
- A platform that was chosen by hand is always used. Otherwise the train takes a free one, and one that is long enough.
- A waypoint counts as reached when the track up to it is claimed.
- Copies of a train need a depot: that of the original, unless another is chosen.
- Service each 200 days, when a depot is at most 4 km away and the orders have no depot. A Kestrel then breaks down about once in two or three years with "many breakdowns", and the setting "few" makes it a third of that.
- Old vehicles are replaced by the same model by themselves when 200,000 stays in the bank.
- Timetables count in ticks of 1/20 second. An early train waits, a late one leaves as soon as it is ready.
- Even distances on the first stop of the list. A slot that nobody takes is lost.
- Models: 28 for now, from 1890 on. Three electric ones need wires.

## Not there yet

- Offers of a new model to one company before the others, own names for models, and hiding models.
- The setting that old wagons do not limit fast engines.
- A forecast of when a way will be free.
- Signals in tunnels.
- Trains on the tracks of other companies.
