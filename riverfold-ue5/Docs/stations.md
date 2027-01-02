# Stations, ratings, loading and travellers

The rules of gameplay file 05 and the rest of file 07. Code: `Sim/include/rv/station.h`, `src/layout.cpp` (where a platform fits), `src/station.cpp` (names, reach, ratings, loading) and `src/travel.cpp` (where people go). All numbers and their reasons are in `tuning.h`. Tests: `rv_station`.

`World` has the stations since 26 December 2026 (`station_world.cpp`, test `service_test`). Vehicles and the picture are not connected yet. This file says how.

## What there is

- **Layout**: every platform and stop. It never changes once it is in the world, like the network, so a thread can keep reading it. `Berth` is a stretch of track or road where vehicles stop. `Slab` is the platform itself, with the numbers that `Art` needs.
- **Stations**: everything that changes: names, ratings, waiting cargo, lines, and the ways of travellers.

## In the world

- Commands: `BuildStation{draft}`, `StationCommand`, and `Remove`, which takes a platform or stop when it is the nearest thing. `Undo` works for all.
- `World::Stops()` gives stations, lines and `Plan()`, the layout. `World::Around()` has the layout as well, so `PlanStation(world.Here(), world.Stops()->Plan(), company, draft, area, around)` is the preview.
- `MakePlan` keeps roads and tracks away from platforms, and gives `Plan::layout` with stops on the new edges. A switch or crossing beside a platform is refused. A track crosses a road at least 20 m from a stop (`STOP_RAILS`, only on the same piece of road: over the joint of two pieces 13 m was possible, enough for every vehicle of now, not for longer ones from an add-on): with less room a truck waits before the rails for ever, or a long tram stands on them. Bridges may cross 9 m above it.
- Houses, industries and headquarters stay away from platforms (`PavedIn`).
- Vehicles belong in `World::Step`, between `stations->Step` and `TellTowns`.
- `GoalRule` is for the host only.

## For trains and other vehicles (game thread)

A vehicle keeps a `Caller` and a list of `Hold` (one for each kind of cargo in each wagon), and saves both.

1. When its list of orders or the number of vehicles changes: `SetLine(line, company, stops, vehicles, speed)`. Stops are station numbers, in order. Out and back is `[a, b, c, b]`. A vehicle without shared orders is a line of its own. Without a line it takes no people or mail with a destination.
2. Fill in `vehicle, company, fleet, line, stop, kmh, age, load, unload`. `stop` is the place in the list of the line.
3. When it stands still at a platform: `Begin(caller, berth, length in decimetres, holds, economy)`.
4. In each tick: `Handle`. It gives true when the vehicle may leave. A vehicle that must go earlier can always go. `caller.why` says why it takes long: "The platform is too short, ...". Then the vehicle is handled in as many parts as have a wagon. A long truck is one part.
5. When it leaves: `Leave`. `caller.total` is for the floating number, `caller.earned` is for the vehicle. A transfer counts in both, and is not paid yet.
6. Sold or crashed: `Vanish`. An accident at a station: set `boost` below 0 and `boost_until`.

`ChooseBerth` chooses between platforms that the train can reach: the way is in metres, and a taken platform counts as 1,500 m more, a short one as 700, turning around as 400. `StopAt` gives the place of the front of a short train: near, middle or far. `FullOf` is the percentage above the vehicle.

Orders to load: what is there, full with all kinds, full with any kind, nothing. To unload: what is accepted, everything, transfer, keep aboard.

**Another cargo on the way.** An order for a station with `refit` changes the vehicle there, after unloading and before loading. Only what is empty changes: single wagons of a train, or the whole of another vehicle. It costs a 120th part of the price of what changes (a 12th in a depot, with `REFIT_STOP` in tuning.h) and 10 seconds. Without money, or when nothing can carry it, the vehicle goes on with what it had, and `Caller::why` tells the reason for its window. Give `refit` to every stop of the list where it matters: coal there, iron ore back.

**Whatever waits.** An order for a station with `any` (and `refit` NOTHING) changes what is empty for the cargo of which most waits there, at the same price.

- It only takes what it can carry and what another stop of its orders takes, or where it unloads everything. So nothing stays aboard for ever. People and mail must want to go where it goes.
- Each empty wagon counts what the ones before it already take, so one train can leave with coal and ore. When two cargoes are equal, or nothing waits, it keeps what it has and pays nothing.
- While it waits for a full load, it looks again once in a second: an empty wagon for whose cargo nothing came takes another one.
- Cargo that is made near the station begins to wait there as soon as such a vehicle comes. In the original only the cargo that a vehicle carries at that moment does, so at a new station this order finds nothing else there.
- Only at stations, as in the original: in a depot nothing waits.

## For the picture

- `Slab`: `line` and `At(s)` for the middle at the height of the top, `width` 4 or 7 m, `left` and `right` (not 0: a track on that side), `stairs` (where the stairs of a footbridge begin, the same on all platforms that were built together), `hall` with `HallAt()` and `HallFront()` for the station building. With `hall_way` not 0 the building stands so far to the left (below 0: right) of the platform, beyond the outer track, and its covered bridge comes down at `HallStairs()` on the platform. Left is `Direction.Left()`, so from x towards y. `PlatformSite` in `Art` has x to the right: check the side once on the screen.
- `Station::label_x, label_y, name, style`, `waiting`, and `ReasonsOf` for the window of the ratings.
- `StationPlan`: `area` with `reach` for the served area, which is shown as it is: a distance from the platform, not along streets. `wagons` for how many wagons fit, `slope`, `problem` and `where`.
- `WhoIsServed(layout, station, place, economy, only)` gives the numbers of all buildings, industries and headquarters that a station serves, how many people live and work there, and what the place brings and takes. With `Stops()->Plan()` it is the layer for a station that exists, with `StationPlan::layout` and `StationPlan::station` it is the text beside the mouse while building. For the layer of all stations, ask it for each one near the camera.
- `WishesOf(town)` for the window of a town. `Service::full` and `ride` for lines on the map.

## The tool for a railway station

One click with a fixed length is enough. Dragging still works.

```cpp
const auto around = world.Around(me);
const LayoutPtr stops = world.Stops()->Plan();
StationDraft base;                       // tracks, style, join
StationDraft d = StationAt(world.Here(), stops, me, mouse, length, way, base, around.get());
StationPlan plan = PlanStation(world.Here(), stops, me, d, area, around.get());
if (!plan.ok) {
	StationSpot spot = NearestStation(world.Here(), stops, me, d, area, around.get());
	// spot.found: show spot.plan as a second, pale preview. A click builds spot.draft.
}
world.Do({me, BuildStation{d}});
```

- `StationAt`: within 12 m of a track of the company it is a platform beside that track, with its middle at the mouse and on the side of the mouse. Elsewhere new tracks come with it, in the direction `way`.
- A draft without `along` that lies over a track of the company becomes a platform beside it by itself. `StationPlan::along` tells it.
- `StationPlan::slope` and `limit` are the measured slope and the highest possible one, also when it is refused. `problem` has both in words. `cost` has the earth, the platform and the trees, and is what `BuildStation` takes.
- `NearestStation` looks along the track, up to 1 km in both directions and on both sides, for the same length. `moved` is the distance in metres. When nothing is found, the `problem` of the first plan is the reason.
- For the picture, `fresh` has every track with another height, `joined` the pieces that are gone, with their place in the new one, and `rails` the signals at their new places.
- It works with trains on it. They stay where they are, and undo is possible as soon as no train is on that track.
- Measured in the container: a plan takes 0.5 ms, the search at most 21 ms. Both are safe on any thread, like `PlanStation`.

## Choices, so that they can be changed

- Platforms are always level. The land may slope up to 3% in any direction. The earth is 7 m high or deep at most.
- A stop on the road, and a depot beside it, need a road of 8% at most (`STOP_SLOPE`). A road that a player draws over hills climbs 7.7% nearly everywhere: with 4.5%, as before, 3 of 8 first truck lines had no place for a stop at all.
- Tracks and platforms alternate: track, platform of 7 m, track, then the next pair. The last one of an odd number gets a platform of 4 m, with the station building behind it. With an even number all platforms lie between tracks: the building then stands 9 m beyond the outer track, where there is room, on the side with the nearer road. Up to 12 tracks, 20 to 450 m long.
- In front of a station building lies a square (`Slab::square`, `SQUARES`, `Slab::OnSquare`), from 4.4 m before the middle of the building: 1 is 8 x 21 m, 2 is 16 x 32 m (from 1,000 people a month and a town of 2,000), 3 is 26 x 46 m (from 4,000 people a month and a town of 10,000). `World::MonthOfSquare` looks once a year whether a larger one fits on free and nearly flat land; the land is not levelled, and a new station gets its first one within a month. No house or works is built on it, but roads and tracks of players go first: then it becomes smaller. The streets of towns go around it. 0 means no room. It is renewed every 25 years (`square_year`), a station that 200 people a month use after 32 to 39 years (`renewed`; `year` stays the year in which it was built). Both are only for the look and cost nothing.
- A platform beside a track that exists makes that part level, and the climb before and after it stays at 2.8% at most. The ramps are as short as possible. A track that was drawn in pieces counts as one track, from switch to switch (`rv::Run`, run.h). When the platform lies beside more than one piece, they become one piece, and trains, signals, waypoints and closed parts go along. A second track close beside it goes up and down with it where it can. Only bridges, tunnels, crossings, switches, depots and other platforms keep their height.
- Reach: railway 420 m, bus 170 m, truck stop 200 m. Docks 450, 500 and 550 m (`DockOf`): half of what is around them is water. Airports: `FieldOf`.
- A new part joins an own station within 70 m by itself (`StationDraft::join`: `JOIN_NONE` keeps it apart). A station is at most 900 m wide. Harbours and airports count with all their ground, also their yard, so a bus stop behind a harbour belongs to it however far its ships lie from the land. `StationPlan::fresh_station` and `station` tell before the click what it will be.
- A road that is clicked on, or close to, an own harbour, airport or railway station ends at its forecourt (`ForecourtAt`): behind the yard, before the terminal or before the hall, and at a harbour at the height of its quay. Dry ground counts as land for every road of a company, however low it is, so none ends as a bridge over a beach; only roads to a harbour come down as low as its quay. Nothing comes by itself: the player still builds the stop.
- **Two stations become one** with `StationCommand{JoinStations{into, from}}`. `into` keeps its name, place and number. Both are of the same company, at most 70 m apart and together at most 900 m. Lines, orders, vehicles on their way, waiting people and goods, ratings (by how much came to each), what guests have there, and lines of rivals go along; who wanted to travel from one to the other is there. Refused while one line of anybody stops at both, because it would stop twice at the same place. It costs nothing and can't be undone. The window of a station has the button "Join with" while another own station stands near enough; it uses `World::CannotJoin(company, into, from)`, which is empty when it is possible, and otherwise says why not. Saves are as before. Tests: `street_test joined`, `place_test hubs`.
- **People and mail already wait at a new stop** when the first line sets out for it (`Stations::Opens`): as many as usually come in the first month, so it depends on the homes around the stop and on other stops that share them, and never more than 60 of each (`FIRST_WAIT`). In one town a company gets 240 of them in a year (`FIRST_YEAR`, `Stations::early`), because 60 people are worth more than a stop when they go far: so removing and opening again earns nothing. Only who really waits counts: people who find no goal stay at home and take nobody's place. Once for each stop: a second line, or stopping and starting, brings nobody. Not where another company has the rights, and not for the cargo of works: that still comes when the first vehicle loads. The stop counts as served from that moment.
- Ratings start at 55% when the first vehicle comes, for people and mail when it sets out. A line of 5 km with three trains at 60 km/h reaches about 70%. One month without a train costs about 5 to 10 points in a hundred, half a year brings it below 30%. After a year without vehicles nothing is collected.
- People choose by time: half the time between two vehicles, the ride, 30 seconds for each change, and up to 30% more for a full vehicle. They take the vehicle that stands there when it is at most 20% slower than the best way.
- Large and near places attract more. A place that takes five minutes attracts half as much. Everybody who went somewhere goes home again.
- Not everybody travels: more and better destinations bring more travellers.
- Where ships come, people wait eight times as long before they go home (`DOCK_PATIENCE`).
- When a line closes, people on the platform look for another way. Without one they go home. Those aboard leave at the next stop and pay nothing.
- Letters come from the houses, like people, and wait at the same stops. So a mail van halts at bus stops and can share the orders of a bus (`KerbFor`). Trucks halt at truck stops. A van needs no bus: letters wait wherever it has been, also when nobody takes people there.
- Mail also has a destination. All other cargo goes to anybody who takes it. The setting can be changed for each kind.
- The setting "Share cargo": vehicles that wait for the same thing take turns of a second, so all fill up together. Normally the first is filled first.
- Industries are served straight ahead: their goods come by carts and pipes, also over a river.

## Walking

People walk around what is in their way (`rv/walk.h`). The setting "Walking to stations" chooses:

- 0: straight ahead, as before.
- 1, the usual one: water keeps them away, as wide as a boat needs it, and canals. A bridge of a street, footpath or cycle path leads over it.
- 2, strict: tracks too. A station with a building is only served on the side of the building, on others only through level crossings, bridges, or a second entrance.

**For the picture:** `Walk(place, layout, stops, barrier)` with `Reaches(p, cargo)` and `Metres(p)`, in squares of 20 m. Use it with `StationPlan::layout` for the served area in the preview, or the player sees a circle that is not true. When `Open()`, the circle is right. It takes about 0.15 ms.

**A second entrance:** `StationDraft::door` with the mouse in `a`. In the layout it is `Slab::door` and `door_way`, and `DoorAt()` is where it comes out. For the picture: stairs on the platform, a bridge or tunnel, and a small porch. It costs 25,000 and 900 for each metre. World needs nothing new for it.

**On a roof:** `StationDraft::roof` with kind `Air` puts a landing for helicopters on the own headquarters, 11 m above its floor (`Slab::roof`). World: call `WithRoofs(layout, heads)` in `SiteChanged` when a headquarters is built, moved or gone.

## Sharing stations with another company

`ShareStations{company, on}` lets the vehicles of another company stop at all stations of the one that gives the command. It works for buses, trucks, trams, ships and aircraft. Trains also need leave for the tracks, see `LetIn` in trains.md. `Stations::guests` has the lists, and `MayStop(station, company)` answers for one station.

- The guest gets a part of its own in the station (`Station::part_of`), as at an oil rig: its own rating, passengers and cargo. The people around are divided by the ratings of all who stop there, so two companies do not bring twice as many.
- **People and mail change between the companies.** They take the way that is fastest, and each company is paid for its part of the trip. `WayOn` gives the time with all companies, `WayFrom` only with those of one part.
- What a guest unloads with "Transfer" goes to the owner's vehicles, unless another line of the guest takes it on from there.
- The other company reads in its news (`NewsKind::CompanyShares`) when somebody shares, stops sharing, gives money, or asks for it with `AskToShare{company, stations}`. The same words come once a month at most.
- It is free: friends may agree on a loan or a gift. Only the owner can rename, change or remove the station.
- When the owner closes its stations again, orders to them stay, but vehicles do nothing there and travellers no longer count on them. The part goes when nothing is left in it.
- **For the picture:** show parts (`part_of` set) in the window of the station, one tab for each company, and not as signs of their own. In the window of a company: one switch for the stations and one for the tracks.

## Before it is built
Every plan of a building (`StationPlan`, `HarbourPlan`, `SitePlan`, `HeadPlan`, and those of depots) has an `Outline`: the corners of its ground, the middle of its front and the direction out of it, also when the plan is refused but the place is known. With `show` the first three also have what would be built then. Always look at `ok` first. The rules never ask for `show`: it only costs time. `FoundIndustry` and `PlaceHead` have a turn, and -1 lets the place decide. `GroundOf` gives the corners of a station that stands. Test: `place_test shown` and `turned`.

**What is in the way** stands in `Outline::blocked`, when a plan is refused and was asked with `show`: areas with a reason (`Hindrance::Why`), and a height for what stands there. Stations, stops, yards with bays, docks, airports and shipyards have that already with `show`. `PlanRails`, `PlanStreets`, `PlanHead` and `PlanMark` got `show` as their last argument, and `MarkPlan` an outline. Each plan asks the same questions as always; with `show` it goes on after the first answer (`Reds` in hinder.h), and the reason that is told stays the first one. Without `show` nothing changes. At most 200 areas, the largest ones. When the reason lies somewhere else than at the mouse and has no area of its own, a square of 6 m marks that place. Empty: the reason has no place, such as money, the year or a siting ("needs hills"). Above a slope that is too steep as a whole, the whole ground is one area. Where there is water, nothing is said about heights. A refused airport takes 2.5 ms on average, 10.7 ms when it is shown and 23 ms at most; one that is allowed takes 9.1 ms. Test: `place_test red`.
