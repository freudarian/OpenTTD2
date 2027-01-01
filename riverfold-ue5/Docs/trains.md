# Trains, signals, orders and timetables

The rules of gameplay files 03, 04 and 06. Code: `Sim/include/rv/rails.h` and `src/rails.cpp` (signals, depots, waypoints), `include/rv/train.h` with `src/models.cpp` (what can be bought), `src/railway.cpp` (finding a way, claiming track, driving, accidents), `src/orders.cpp` (orders, timetables, words) and `src/yard.cpp` (commands, age, service, replacement). All numbers and their reasons are in `tuning.h`. Tests: `rv_railway`.

## What there is

- **Rails**: signals, depots, waypoints and closed track. It never changes once it is in the world, like the network.
- **Tracks**: what follows from the network and the signals: where a train can go on, which pieces of track belong together, where two tracks lie too close together. Never saved.
- **Railway**: everything that changes: trains, lists of orders, groups, rules for replacement, accidents.

## In the world

`World` keeps one `Railway` on a new map; `World::Rail()` shows it. In the test region it is null, and the simple `Train` stays there for the speed test. The code is in `Sim/src/train_world.cpp`.

- **Commands.** `BuildRails{RailDraft}`: signals, a depot, a waypoint, or taking them away. `TrainCommand`: everything that happens in a depot, and orders. The answer has the new number in `Result::id`. `Remove` at a depot takes the depot away.
- **Where a click puts a signal.** Over a platform it goes to the end where these trains leave, when that is within 60 m. A new switch right beside a signal moves it, so that it stands 3 m from the switch (`FollowSplit`); waypoints and depots stay in the way. A track that goes straight on beside another one, with room between them, does not join it (`Planner::FindPath`). Test: `rail_handy`.
- **Before a large station** the tracks of all platforms run into each other, switch after switch. A new track may lie close to the track that it joins, and also to the one that this leads into at the next switch (`Planner::Joined`, test `rail_throat`). Otherwise only the first two of eight platforms could be joined within 180 m.
- **Signals around a junction.** `RailTool::Junction` begins at the switch or crossing nearest to the mouse, within 60 m, and follows every track away from it, over all switches that have no room for a train between them (the longest train of the company, at least 60 m; 160 m before the first train). There it puts a signal for trains that come to the junction, unless one stands within 100 m. A track without another one beside it gets none, because a train that waits there meets the one that wants to leave: `RailPlan::single` counts those. The exception is one such branch at a line whose two tracks have a direction each: it gets a signal, because who waits there leaves on the track of its own direction. Without that signal a train from the branch takes the junction from the other end of the branch on, and stops the line for minutes. With `one_way`, two tracks beside each other each get their own direction, and trains keep right. In the bar for signals: "Around a junction". Test: `rail_junction`.
- **A row of signals or a removal by pulling** stays on its track: another way of about the same length over a crossover does not count (`RailBuilder::Between`).
- **A row for one direction** puts signals for both directions on a track of less than 500 m between two switches with a choice at both ends: trains to or from a branch cross over there (`RailBuilder::BothWays`).
- **A second track at an island platform.** Where the new track would run into a platform, it goes to the free end of a track up to 8 m aside (`Planner::FindBeside`).
- **Closed track.** `RailTool::Close` with `drag` closes the track from a to b, without it the whole stretch between two switches. No train goes in, a train that is in it (its claim ends there) drives out, and then the track can be changed. It works without signals. `RailTool::Open` with `drag` opens a part, one click opens everything that was closed together. For the picture: `Rails::shuts`, each with an edge, `from` and `to`; a barrier at both ends and a colour on the track. A train that finds no other way says "No way to … Some track is closed." A train between two stations that both lie in closed track keeps going there: send it to a depot.
- **Preview.** `PlanRails(world.Here(), rail->Map(), stops->Plan(), company, draft, rail->LongestOf(company), around)`, with `around` from `World::Around(company)`. `FindTarget` gives `Target::depot`.
- **Every change of roads and tracks** goes through `World::SetNet`, so that trains, signals and depots follow. `Plan::rails` holds the signals on the new edges; a plan that would divide a depot from its track is refused.
- A track cannot go or lose its wires while a train has claimed it (`World::InUse`), nor go while it carries a depot or a waypoint. Its signals go with it, and come back with undo.
- Roads, tracks, houses, industries, platforms and trees stay off a depot: `Surroundings::InTheWay`, `PavedIn` and `FreeForTree` know them.
- Undo refuses when the signals were changed later, or when a train is in the way.
- When a company stops, first its trains go, then its depots and tracks. The buyer of a company gets them.
- A save has the section `rail`.
- `PlaceTrain` still works on a map, for as long as the picture uses the simple train. Simple trains and real ones do not see each other.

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
- `StatusOf(train)`: one clear sentence. `QueueText(train)` adds for the window of a waiting train who stands at the front of its queue, and whether that one took the junction from more than 400 m away, because no signal stands closer. When that one is not in the way at all, but no signal stands between the two, it says that. `HoldText(train)` is for the one at the front: which trains of the same company with another goal have stood behind it for a minute (`HOLD_TICKS`), and that a loop before the branch lets them pass. The same comes as advice (`AdviceKind::HoldsUp`). In a line of 10 km with 8 trains and two branches this came once in two years, for the coal train that waited on the main line for its branch. `NameOf(order)`, `OddOf(list)`, `BoardOf(station)`.
- `jams`: trains that wait for each other, with the reason and the way out. The command `SolveJam` does it. The news tells it at once, and then each year again with how long it lasts and how many trains wait behind them.
- `RailPlan`: `problem` and `where`, `cost`, `fresh`, `room` in metres between a signal and the switch behind it, and `tight` when the player's own trains are longer: draw it orange.
- `TrainState::Broken`: dark smoke. `Turning`: the engine changes ends. `Spot` of the driver after passing a red signal: `sight`.
- Doors of a depot open when `HoldsDepot(depot)` and a train is close, or is partly inside.
- Level crossings: `Coming(edge, s, seconds)`. Close them when it is true for 10 seconds.
- A new signal is for trains that have the mouse on their right side. A signal stands 2.6 m beside the track, on the side that is chosen for the whole game. Tracks closer than 5.2 m need a gantry, see `Art/TRACKSIDE.md`.

## Accidents

Trains crash when they touch. The rules prevent that, except for a train that the player sends past a red signal with `PassRed`. It drives at 15 km/h until the next signal. The driver stops for wagons on the same track, but does not see trains from the side or a train that comes closer.

`wrecks` has the event for the picture: place, tick, speed at which they met, both trains, number of vehicles and dead. The trains stay where they are with `TrainState::Crashed` for one minute, and block the track. Then they are gone. Cargo and people are lost, the company gets nothing back, there is a page in the newspaper, and for half a year the ratings of the company's stations are 12 points in a hundred lower. Road vehicles on level crossings come with the roads.

## Choices, so that they can be changed

- A train gets going three times as easily as a real one of the same weight, but hills are as hard. A Kestrel with 8 full wagons needs about a minute and a half to 60 km/h.
- A train that is too heavy for a hill still climbs at walking speed, so no line is blocked for ever. Its window says so.
- Track without any signal is one piece for one train. A piece is a path piece as soon as one path signal leads into it.
- A depot stands at the end of a track, for one track. It has room for any number of trains.
- Trains turn around in stations and at the end of a track when that way is shorter: 3 seconds, and 0.6 more for each wagon, or 0.15 with a cab or engine at both ends. Turning costs as much as a detour of 500 m, a track with another train 600 m. A train in a station decides this while it still stands, so a depot just behind it is reached by turning around, not by way of the other end of the line (test `yard`). A train that leaves a depot turns just outside, behind the switch, when its first station lies the other way and that is shorter. It waits inside until the platform is free too.
- A platform that was chosen by hand is always used. Otherwise the train takes a free one, and one that is long enough.
- Who has waited longest goes first: when a train has stood for a minute (`HOLD_TICKS`), no other one gets the track that it needs, if the train that holds it up now goes on by itself. Without that, a train at a crossing of busy lines waited more than a year (test `signals`: 152 seconds at most, before 845).
- A waypoint counts as reached when the track up to it is claimed.
- Copies of a train need a depot: that of the original, unless another is chosen.
- Service each 200 days, when a depot is at most 4 km away and the orders have no depot. After three times as long (`LONG_DUE`) it goes to the nearest one, however far: on a long line with a depot only at one end a train drove for 18 years without one, and nothing new ever came in its place. The same holds for road vehicles and ships. A Kestrel then breaks down about once in two or three years with "many breakdowns", and the setting "few" makes it a third of that.
- Without breakdowns nobody goes for a service, but a vehicle still goes to a depot after those 200 days when something new waits for it there, by a rule or because of its age (`Dispatch::Stale`). One that finds no depot for six times that long gives advice (`AdviceKind::FarDepot`). These hold for all kinds of vehicles.
- What holds for all vehicles of a model, such as a model that is not for sale any more, is news once in a year, not once for each of them (`Dispatch::Tell`).
- When a rule makes a train longer than the shortest station on its line, its last wagons go. A train that still fits keeps them all.
- Old vehicles are replaced by the same model by themselves when 200,000 stays in the bank.
- `Renewal::months`: that happens so many months after the end of its life, or before it when below 0. At most 24.
- A rule to replace a model holds at once for all of them, or with `ReplaceModel::old` only for each one that is old. The months count there too, also when renewal is off.
- "Replace now" (`GroupRun::Renew`) sends all vehicles of a group for which something new waits to a depot. A train whose depot lies behind it goes on, and turns at the next station or at the end of its way.
- `MoveGroup` puts a group with everything inside it into another one, or with parent 0 out of all.
- `KeepApart`: rules for the whole company don't hold in this group and those inside it. Its own rules, and those of groups around it, do. Renewal by the same model also goes on.
- `Dispatch::ColourOf(vehicle)`: the colour of its group, or of the nearest group around that; -1 is the colours of the company. **For the game:** paint the vehicle with `art::PaintOf` of this number in the place of the first colour of the company.
- `ResetLate`: on time from now on, for one vehicle or for all with the same orders.
- An order can ask for the best reliability that a service still gives the vehicle at its age (`Ask::BestReliability`, in percent). **For the game:** one more line in the list of questions, "Best reliability".
- Timetables count in ticks of 1/20 second. An early train waits, a late one leaves as soon as it is ready.
- Even distances on the first stop of the list. A slot that nobody takes is lost.
- Models: 64, from 1890 on. Three electric ones need wires, 11 are for monorail and 11 for maglev.
- The toy world has its own vehicles, at the end of each list: 14 for trains, 11 for the road, 5 ships and 5 aircraft. `climates` in a model says in which worlds it is sold, for players and rivals. Wires, beams and magnets are for all worlds. Ask `Sells(company, model, year)`, or `OnSale(model, year, climate)`. The numbers balance with the usual ones; the test `toys_list` checks that every toy good can be carried in every year.

## Monorail and maglev

| | Monorail | Maglev |
|---|---|---|
| From | 1984 | 2010 |
| A metre costs more than plain track (160) | 520 | 1,400 |
| To keep, against plain track | 2 times | 3 times |
| Expresses | Heron 260 km/h, Peregrine 320 (2003) | Moonbeam 430 km/h, Meteor 500 (2029) |
| Fixed set of two coaches | Damselfly 220 km/h (1991) | Whisper 360 km/h (2014) |
| Heavy goods | Buffalo 180 km/h (1988) | Glacier 280 km/h (2016) |
| Wagons | Beam coach, hopper, silo, van, flat, tank, stable | Glide coach, hopper, silo, van, flat, tank, stable |
| In a bend of 800 m | 164 km/h | 209 km/h |
| 18 km with that bend | 340 seconds | 265 seconds |

An express on electric track, Larkspur with Swift coaches at 200 km/h, takes 442 seconds for those 18 km. All choices are Claude's.

- Each kind carries only its own trains (`Carries`), and only its own trains are sold in a depot on it. Tracks, switches, signals, platforms, depots, waypoints, crossings with roads, bridges and tunnels work as for other track. Wagons are at most 20 m long and 3.0 m wide, as all others.
- `RideOf(needs)` gives how trains ride: rolling, bends, getting going, braking. Numbers in tuning.h (`ON_RAILS`, `ON_BEAM`, `ON_MAGNETS`). An add-on's track rides like the built-in one that it is `like`. **For the picture:** the train and its track lean into a bend. The pull to the side is v²/r, up to 2.6 m/s² for monorail and 4.2 m/s² for maglev. Tilting up to 8 and 16 degrees takes away most of it.
- **Beams that move (picture):** start moving a switch or a crossing of two beams as soon as a train has claimed the track over it (`RealTrain::way`). At full speed that is many seconds ahead. A train that starts right before a switch needs about 2 seconds to reach it, as long as the beam takes. A road closes 9 seconds before a train on its way, and about 4 seconds before one that starts 10 m away, so arms and beam together should take at most 4 seconds.
- A rule for replacement never goes to another kind of track. To change a line: sell its trains, change the track, buy new ones.
- `Railway::Changing(edges, to)` before the track is changed. `shut`: trains in a depot there that could never come out, so it must be refused. `lost`: trains with orders there that will not find a way, for a warning. `Names(list, railway)` writes them down.
- A fast train claims up to 6 km of track ahead of it. Signals close together don't change that, so a line that trains share is only quick when it has two tracks.
- Computer companies build and buy only plain track and its trains.

## Names, offers, guests and platforms for one line

- **Own names, hiding:** `NameModel` and `HideModel`, for each company and kind of vehicle. Show `ModelName(company, model)` in windows, and leave out what is `Hidden`. The number of a model is its place in the list.
- **Offers:** a maker offers half of the new models a year early to one company that has such vehicles. `OfferFor(company)`: ask the player, the answer is `AnswerOffer`. It stands 60 days, then another company is asked. `Sells(company, model, year)` says what can be bought, in place of `OnSale`. News: `VehicleOffer`, with the number of the model as in `VehicleNew`.
- **Old wagons:** the setting "Old wagons slow engines".
- **Three more settings:** "Longest train" (450 m, as the longest platform), "Weight of trains" and "Hills for trains" (per cent, for all trains; easy 80 and 70, hard 130). Trains that are longer than a new limit stay as they are.
- **Forecast:** `FreeIn(train, scene)` gives seconds, or -1 when nobody can know, for instance behind a train that waits for a full load. It is in the sentence of `StatusOf` too. In the test it said 52 seconds, and it took 52.
- **Signals in tunnels** are possible. For the picture: a lamp on the wall.
- **When a company ends:** its property goes away with it. Only track that a guest's train stands on, or has claimed, stays: it belongs to nobody then, costs nothing, and anybody can take it away or join it. When a company is bought, its guests lose their leave, because the buyer decides anew.
- **A platform for one line:** `KeepPlatform{berth, train}`; train 0 gives it back. Other trains then never stop there, unless their order names that platform.
- **Tracks of others:** `LetIn{company, on}` opens the tracks of a company to the trains of another one. They pay 60% of their running costs to the owner while they are there. Without permission they drive out, and no further. **World:** two companies can only use this when their tracks are joined, so a company with `Welcome(owner, company)` should be allowed to join its track to that of the owner. Stations and depots stay closed to others.

## Changing the kind of a track

`ChangeRail` refuses when trains stand in a depot there and could not come out again, and names them. When trains that cannot use the new track have orders there, it is done, and `Result::message` names them although `ok` is true: show it as a warning. `Plan::speed` and the information about a track use `TrackSpeed(rail, curve)`. At `NO_LIMIT` write nothing, because then only the train counts.

## Why it is lost

`WhyLost(world, train)` and `WhyLost(world, road vehicle)` in `lost.h` answer the question that a player asks when a vehicle finds no way: what is in the way, and where. It looks through the same roads or tracks again, but what the rules forbid (a signal for one direction, a closed track, another owner or kind of track, missing wires, a train that is too long, turning around, road works, a one-way road) is now only expensive. The way with the fewest of such places shows what is in the way, and the first of them is the place that the player sees. When nothing helps, it looks for the smallest gap between what the vehicle reaches and its goal, and tells the metres.

It only reads the world and is not part of the rules of the game. It takes a few milliseconds in a large world, so the window of a vehicle asks it only while the vehicle is lost. "Where" in the window of the vehicle, and in the advice about lost vehicles, moves the camera to the place. That advice names the vehicle it speaks of, when there are several.
