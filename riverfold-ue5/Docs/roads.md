# Road vehicles and traffic

The rules of gameplay file 10, for everything that drives on roads. Code: `Sim/include/rv/streets.h` with `src/streets.cpp` (lanes, turns, level crossings, depots beside the road, waypoints), `include/rv/traffic.h` with `src/road_models.cpp` (what can be bought), `src/traffic.cpp` (driving) and `src/trips.cpp` (finding the way, stops, depots, commands). Orders, groups, service and replacement are those of trains: `include/rv/dispatch.h`. All numbers and their reasons are in `tuning.h`. Tests: `rv_traffic`.

`World::Roads()` has them in the game, on every new map. Tests of the whole: `street_test` and `roadwork_test`.

## What there is

- **Streets**: depots, waypoints, the rule of a crossing, road works, and the side on which traffic drives. It never changes once it is in the world, like the network.
- **Lanes**: what follows from the network and Streets: lanes, every turn over a crossing with its line and speed, which turns meet, level crossings. Never saved. After a change only the new parts are made again.
- **Traffic**: everything that changes: vehicles, private cars, jams, traffic lights, orders and groups.

## What the lanes need from a road

- `SpecOf(e.road)`: `lanes`, `lane` (width of one), `half`, `side`, `kmh`, `cars`.
- `Edge::one_way`: 1 from a to b, -1 the other way, 0 both. `Edge::tram`: rails.
- The path of the edge is the middle of the road, also on a one-way road.
- `Edge::cut_a` and `cut_b`: vehicles wait there, and turns begin there.
- `Edge::crossings`: where it crosses tracks at the same height. `Network::MeetsOf(edge)` gives these places for tracks too, also where two tracks cross without a switch: distance, the other edge, and the distance there. Never saved. After building, ask it for the new edges: the edges it names must be drawn again. Before taking an edge away, ask it for the same reason.

## Commands

- `BuildRoads{RoadDraft}`: a depot, a waypoint, who goes first at a crossing, or removing them. Houses of a town where the depot would stand: `RoadPlan::houses` holds them, and with `RoadDraft::houses` they are pulled down. Preview: `PlanStreets(world.Here(), Roads()->Map(), stations, company, draft, around)`. `Result::id` is the new depot. `Remove` on a depot does the same, and `FindTarget` gives `Target::yard`.
- `BuildRing{RingDraft}`: a roundabout, see below.
- `TrafficCommand`: buying, selling, orders and groups, as `TrainCommand`. `CarsRule` is only for the host.
- `DriveSide{left}`: only for the host, and only while there are no vehicles. Private cars start again.
- `Build` with `Draft::road`, `one_way` and `tram`: a new road of any kind. `ChangeRoad`: another kind, direction or rails for a road that is there.

## Kinds of roads

`SpecOf(RoadKind)` has everything about a kind: lanes, width, speed, year, price. `RulesOf(edge)` has the widths, slope and radius of this road. Never use the numbers of a street for all roads.

- **Highway**: always one direction, from a to b. When it goes on from another one it takes over its direction. `OtherHalf(plan, left_hand)` gives the draft for the half beside it: build both with one `Build` and `more`. The tools do that unless "One way" is pressed, also for a whole road (`LineWish::both`). Where the first half ends on the side of another road the second one ends on it too, 28 m further along (more at an angle), because two crossings need that room; at the end of a road only one half can join, and the preview says so. A highway goes over the roads in between where it has room to climb. No houses, depots, stops or level crossings.
- **Another kind** (`ChangeRoad`, with a and b on the road, or the same place for one stretch): `PlanRoadChange` gives the preview. When houses stand too close it is refused, and `RoadChange::houses` holds them. Ask the player, and send it again with `houses` set. A town keeps its streets, or gets wider ones, and its council has to agree.
- **Where roads of different width meet** the wider one narrows in the crossing. `RoadSurface::verge` is the grass or gravel beside roads without a pavement: a surface of its own for the picture.
- Changing back needs the old room: undo is refused when somebody has built there.

## How the world keeps them together

- All roads and tracks change in `World::SetNet`: first the trains, then the traffic. Vehicles go on where they are, also when a road is divided or becomes another kind.
- A plan that divides a road carries `Plan::streets`. It is refused when a new crossing would lie in front of a gate.
- `Traffic::Danger` says why a change must wait: a depot with vehicles inside, a road on which a vehicle could not go on, a crossing that becomes a roundabout, a yard with bays. Taking a road away asks `Holds` and `HoldsStreets`. Private cars never stand in the way: where a change would push two together, one disappears.
- A road in one direction that goes on as one in both has no crossing, but vehicles change sides there. They get 7 m at both ends for it.
- `Favour::RoadWorks` digs up some streets of the town (`DigUp`). Streets with stops or depots stay open, nobody is shut in, and it ends by itself.
- Saved in the section "road" since version 2. Older games get empty roads.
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
- **Tram rails** lie in the lane at the kerb, on every kind of road: `Lanes::Point(Lane(way, 0), s)`. Over a crossing they follow each `Turn` with `from.index` and `to.index` 0 and without `back`, between two roads that both have rails. `Turn::rails` marks the ones that only trams use, across the oncoming traffic; draw no arrow for those.
- `StatusOf(vehicle)`: one clear sentence. `RoadModels()`: 17 models, 5 of them trams.

## The rules that keep them apart

1. On a lane everybody keeps enough distance to brake for the one in front.
2. A turn over a crossing is given to one vehicle when nobody is on a turn that meets it, and there is room for the whole vehicle behind the crossing. The larger road goes first, then who has waited longest.
3. Who uses a piece of the other lane, to overtake or to cross it, has it alone for that time.
4. Somebody passes only when nobody would meet it on the other side until it is back, counted with the speed that they can reach (`Free`). What its driver can't see is not free (`Sees`): behind a bend, a hilltop, or the next crossing. Until then it stays behind the slow one. Who wants to come into that lane from a crossing, a depot or a yard waits until it has passed (`Meets`).

A test looks at each vehicle on its real place, all the time, and fails when two touch.

## Choices, so that they can be changed

- Traffic drives on the right. `Streets::left_hand` changes it while there are no vehicles.
- Lights come by themselves at a crossing where vehicles wait long, from 1920 on, and go when it is quiet. The player can choose lights or none.
- Two vehicles stand behind each other at a stop that is long enough. The next ones wait on the road, or go to another place of the same stop where fewer are on their way.
- A vehicle without a way drives around, so that it does not block a road.
- After 30 seconds at a crossing somebody goes before the larger road. After 75 seconds it may stand on the crossing, but only when those in front of it wait for each other in a circle. When the first one loads, or is broken down, the crossing stays free for the others. When all in a circle have waited two and a half minutes for each other, one is towed to the nearest own depot, with a message. The same happens to the first of a queue that stands so long although nobody is in its way and no gate is closed (`Jammed`). In such a circle also count: a tram that wants to turn around at the end of its rails, somebody who overtook and can't come back into its lane, and places kept free for others to cross the road. A private car that stands for 80 seconds is taken away; at a crossing it takes any way out before that.
- Whoever waits for a full load comes at once when it is called to its depot. This holds for trains, ships and aircraft too.
- A depot lets out one vehicle at a time. Who has just come in goes to the end of the queue. One that is waited for too long before its gate is passed, and tried again after going around.
- In a queue that creeps along there is never a gap. Who has waited 30 seconds at the gate of a depot or in a bay (`LetIn`) borrows the piece of road in front of it: the next one behind that place stops, and one comes out. Whoever wanted to turn off to the other side then goes along with the queue and turns later. When somebody has waited three months in a depot all the same, the news says it.
- A truck that waits in the road for a full load holds up everybody behind it. When the goods for its load stand in that queue, it waits for ever: in a played world for 30 years. The rules leave it there, because the player asked for it, but after three months the news names it once for the first vehicle that wants to go on to another place (`Keeper`), as with ships and docks.
- Private cars: one for 30 people, from 1905 to 1965 more and more, at most 2,500 on the map. They do not turn on purpose into jams, and stay off highways when they begin.
- A trip begins and ends in the yard of a house (`CoachYardOf`), in its coach house or garage: a bend of 5 m from the lane beside it and then straight to the back wall (`HouseWay`), always forwards, and on the land where that is higher, as the gravel is drawn. One vehicle at a time uses a yard. Who wants to go home takes the next free yard beside its lane that it can still brake for, and drives on until there is one. It is a `Strip` of type In or Out with its `line`, without `yard` and `court`, and with the building in `bay`, so saves did not change.
- Horse carts are private cars too (`Car::Cart()`, known by a body of 6.5 m, so saves did not change): one for 90 people until 1905, then fewer every year until the last one goes in 1940, while cars come as quickly. They trot at 9 to 13 km/h, and stay on the streets of towns and off tram rails where they can. Others pass them, and meanwhile they walk. With a bus or tram of a company within 60 m behind it, a cart ends its trip at the next free yard, because a tram can't pass it and in short streets a bus seldom can. The setting for private cars counts for both. A cart that a train has hit is a `RoadWreck` without a vehicle and with model 1. Measured in 1909, six buses or trams of a player in six (trams: five) towns against the same without any private traffic: buses earn 17% less and trams 14%. With the carts of 1.0, which jumped aside for everybody, it was 11% for both.
- Trams never turn on the road. With two cabs they go back where the rails end, with one they need a loop. Where the rails behind the last stop are shorter than the tram, it goes back before them. They wait there until all lanes beside them are free, and have them for themselves while they go over to the other side.
- Service, breakdowns and age as for trains, but a depot must be within three minutes, except after a long time without one.

## Roundabouts

`PlanRing` (rv/ring.h) turns a crossing of three or more roads into a roundabout. It is a circle of ordinary one-way streets, so the picture and the traffic need nothing new; `OnRing(edge)` tells which ones.

`BuildRing` builds it. In a town there are nearly always houses in the way: then it is refused, `RingPlan::houses` holds them, and with `RingDraft::houses` they are pulled down. Without a chosen size it takes the one that costs the fewest houses. All of it is one step for undo.

Choices: 28 m to the middle of the road if there is room, else 24, 20 or 16 m; the player can choose 16 to 40 m. Small ones cost speed: in a busy town with one at each second crossing, buses drove 5.2 m/s with ordinary crossings, 4.9 to 5.3 with 28 m, 4.3 with 20 m and 2.5 with 16 m. Who is on the ring goes first, there are never lights, and vehicles enter while it is less than half full. No trams, highways, bridges, stops or depots on it.

## Junctions on a bridge

Since version 46 roads and tracks join, split and cross on a bridge, with level decks and with ramps. Code: `CheckDeck` and `ShareDeck` in `src/network.cpp`, the deck in `AddCrossing` (`src/surface.cpp`). Saves did not change: a bridge is still a property of each metre of a line.

- All arms of a road junction begin on a bridge, or all on the ground (`OneBed`), because the picture of a junction is one piece.
- A new line stays on the bridge until it is clear of the other one (`ShareDeck`), and takes the same kind of bridge where it can.
- Refused, each with its own sentence: a road and a track that would cross on a bridge; a bridge with an arch, a truss or cables beside the deck (`BridgeSpec::room`); a part that opens for ships; towns, which never join bridges by themselves; canals; and everything in a tunnel. A junction just outside the mouth does the same as one in a tunnel, and can be seen.
- Two tracks that cross have no node, as on the ground.
- What goes on from the end of a bridge with an arch or cables does not stand beside it (`RoomBeside`), so an arch can be followed by girders.
- After 1935 a bridge longer than 1000 m gets cables, which leave no room for a junction. So a long elevated line is built in pieces of at most 1000 m; the refusals say so.
- From one of two tracks beside each other a branch crosses the other one at 12 degrees or more: that needs a bend narrower than about 230 m, and the refusal says to turn off more sharply.
- Another kind of bridge can be undone while trains are on it, just as it can be built then.

**The tool Bridge** goes over the roads and tracks between its two clicks and never makes a crossing (`Planner::Leaps`: steady, and `Wish::Structures`), except from one deck to another of the same height. Where there is no room it says how far before and behind, or how high above the ground, the bridge must begin and end, each end with its own height. Played on hills at 180 places: 22 fitted at once, of 129 that were given distances 111 fitted with these, and of 144 that were given heights 136; in most of the others a house or an industry was in the way. It takes the kind of road that was being drawn, and its window shows that kind.

For the picture: below a road junction the rules make walls, an underside and pillars, not where something runs below (`RoadSurface::deck`), and the bridges of the arms begin behind it. Two tracks beside a switch lie on two decks that overlap: `SharedSide(net, edge, s, left)` tells where no railing may stand. **When a track is built or taken away on a bridge, draw the other bridges near it again too**: a track that is only crossed does not change itself.

Checked with `bridge_test deck`, `leap`, `deck_wild1` to `3`, `decked_road`, `decked_rail` and `elevated`: a railway of two tracks on a bridge with crossovers, a branch from both, a line across and a depot, where four trains drive while things are built below them and undone.

## Yards with bays

For busy stops of buses or trucks (rv/bays.h). `BuildStation` makes one when `StationDraft::bays` is 2 to 10; the mouse gives the road and its side. It joins a station like any other stop, also one with trains.

- In the layout it is a `Slab` with `bays` above 0 (no platform: `z` is its ground, `line` its middle along the road, `width` how deep it is), and one `Berth` for each bay with `yard` and `bay`. So houses, roads, clearing, undo and removal treat it as they treat a platform, and it goes as a whole.
- World, before a yard is removed or cleared, also by undo: `Traffic::Danger(next layout)`. Empty when nobody is inside. `Stations::Busy` only knows those who stand in a bay.
- For the picture: `BayLine(lanes, berth, slab.z, part)` gives the ways, `Traffic::Point` the vehicles as everywhere. The ground is level inside, but the first metre beside the pavement follows the road, up to 0.8 m higher or lower: the asphalt should hide that.

Vehicles come in at one end, drive around the back into a bay, and leave along the front at the other end. They follow each other at a distance, and who passes in front of a bay goes first. Whoever comes to a full yard waits on the road for 30 seconds, and then drives around once.

Choices: 60,000 and 30,000 for each bay, plus earth. 55 m of straight road without a crossing for 2 bays, and 5 m more for each further one; 38 m deep. The road may climb 1.2 m along it.

On a road with one lane for each direction they also come in and leave across the other lane, alone and when there is a gap in both directions. It counts as 5 seconds in the choice of the way, so with much traffic many still go around. After 30 seconds without a gap a vehicle leaves along its own side. On avenues and one-way streets only the lane beside the yard counts.

**One bay beside the lane:** `bays` 1 makes a bay for one bus or truck in the place of the pavement, which moves back by 3.4 m. Others drive past while it stands there; the next one for this stop waits in the lane. On a ring with 8 buses the others made 45 stops in 15 minutes, and 37 when the same stop lay in the street. It costs 22,000 and needs 54 m of straight road without a crossing. Not for trams, and no building over it. It is a `Slab` with `bays` 1 and one `Berth` with `Lay()`. **For the picture:** the asphalt of the bay lies between the edge of the road (`RoadSpec::half`) and 3.4 m beyond it, slanted at both ends along the `In` and `Join` ways of `BayLine`, and the kerb and the pavement go around it. Its height follows the road. The slab is the strip that the pavement needs behind it.

**One-way roads:** vehicles only reach the side of the kerb. A stop, a yard or a depot on the other side is refused, and a stop for both sides gets only the right one. A road can't get a direction in which a depot or a yard beside it would be out of reach.

**A building over the bays:** `StationDraft::cover`, with `bays` for a new yard, or with `bays` 0 and the mouse on a yard that exists; the traffic goes on meanwhile. 40,000 and 15,000 for each bay. In the layout it is `Slab::cover`. Like other styles of a station it changes the look only. For the picture: `HallOver(lanes, layout, slab)` in bays.h gives its middle, the direction of its front, its size, and places for columns where nobody drives; the front and the back stay open, because vehicles drive in at the back and out at the front. World needs nothing new.

**For trams:** `StationDraft::rails` with `bays`, beside a road with rails, or beside a track that is only for trams (there every yard is for trams). `Berth::rails` and `Slab::rails` tell it. Trams and vehicles with wheels never share a yard, but both yards can belong to one station. It is longer and deeper, because the longest tram is 27 m and rails need wider bends (10 m): 79 m along the road for 2 bays, 5 m more for each further one, and 60 m deep. A bay costs 15,000 more. The measures are in `ShapeOf(rails)`.

Trams leave towards both sides also beside a track that is only for trams. So a yard is a place to turn around for trams with one cab, at the end of a line or in the middle. Such a tram waits for a gap as long as it takes, unless its way also goes on along the lane beside the yard. The rails can't be taken out of the road while the yard stands.

For the picture: rails follow the same `BayLine` ways, `In` and `Out` for each bay and `Join` once, also with `far` where `BayFar` says so, with wires above them. The rails of all bays lie on each other in the lane at the back and the lane along the front.

## Paths and tolls

`RoadKind::Lane` is a street of 8 m in all (6 m and 1 m on each side), for all vehicles in both directions at 30 km/h. Towns in the desert build it as their side streets, and players find it in the road window.

`RoadKind::Footpath` and `RoadKind::Cyclepath` are drawn like every road, but no vehicle comes there (`RoadSpec::path`). They are narrow, cheap and may be steep or bend sharply. They join streets and cross tracks, but not highways: there they need a bridge. No stops, depots or houses stand beside them (`HasDoors`). For vehicles the crossing with a path does not exist, so traffic never waits there. A rule about how far people walk can use them as edges of the network.

`ChangeRoad::What::Toll` asks a toll on a road of one's own: 0 none, 1 low, 2 normal, 3 high (`tune::TOLL`, cents for a metre). Vehicles of other companies and people's cars pay when they reach the end of the piece. The money comes in the row of tracks and roads, and the driver's company pays it as a running cost of that vehicle. Vehicles of others count the toll as time (`TOLL_HASTE`) and take another way when that is quicker, and some cars turn off. `Edge::toll` is there for the picture: a small gate or a sign.

## One line, many layers

The player draws one line and chooses what lies beside it. `layers.h` has it all.

1. A `Design` has layers to the left and to the right, from the middle outwards: grass, trees, a road or path of any kind but a highway, or a track. Grass and trees have a width of their own. `OwnDesigns()` gives four to begin with. Players keep theirs under a name, as a file or in their settings: `Design` has `Fields` like everything else that is saved.
2. Plan the line itself with `MakePlan`, and give the plan to `LayOut(net, plan, design)`. It answers with drafts and rows of trees, or a `problem`. `left` and `right` say where each layer lies, for a cross-section in the window.
3. Put them in one command: `Build{line, beside.more, beside.rows, beside.walls, beside.plots}`. `World::Try(build)` is the preview of all of it: a plan for each line, the number of new trees and the whole price. When a layer does not fit, `problem` and `where` tell which bend is too tight. To make only that part narrower, end the line before it and go on with a narrower design.

Everything is built or nothing, and one undo takes it all back. When the next line goes on from the end of the first, with the same design, all layers join. Where a line begins at the side of a road or at a crossing, the layers begin a little further on, so that they don't lie on that road.

Everything lies within 60 m of the line. After building, each layer is an ordinary road, track or tree, so each can be changed or taken away by itself. A track can follow a road and a road a track: `Draft::other`.

Trees in a row stand 10 m apart and are all of one kind. A strip of 18 m has two rows, one of 27 m three. They don't sow, and an old one is replaced by a young one of the same kind. `Woods::In` gives them with all other trees, so the picture needs nothing new.

### Walls and steps

`Layer::What::Wall` and `Steps` end a side: at the water, or against a hill. Only the last layer of a side can be one. `LayOut` gives them as `LayerPlan::walls`, for `Build::walls`.

- The land between the line and the wall gets the height of the line, also where it was water, so paths and trees stand on it. In front the land stays as it was before. Steps go down with a slope of one to two until the ground, or just above the water.
- At the ends the land goes down like any bank, and the wall with it (`wing_a`, `wing_b`). When the next line goes on with the same design, those ends go away and the walls join. There is a gap at bridges, tunnels, roads, tracks and canals.
- At most 15 m high (`WALL_HIGH`). Not where ships need their water in front of a dock or a shipyard.
- **For the picture:** `World::Around()->lands->walls` has all of them, `FacesOf(land, wall)` gives for each point the top, the foot, the direction to the front and how far steps go out. Ask again whenever the land there has changed: a wall never holds anything back by itself, so it always fits, whatever is built or dug beside it. Where there is nothing to hold back, `seen` is false. The land itself has a slope of one metre wide there, just below the model. `Preview::walls` has the same walls before they are built, with their greatest height, and `beds` with the heights behind them.
- `FindTarget` gives `Target::wall` when the mouse is on it. `Remove` takes the whole wall, `Clear` with roads only the part in the rectangle. The land stays.

### Building plots

`Layer::What::Plots` is a strip where the town builds first: 14 to 60 m deep, with a wish (homes, shops, workshops, offices, a mix, a park), a number of floors and how dense. `LayOut` gives them as `LayerPlan::plots`, for `Build::plots`. `World::Preview::plots` has the areas, to draw them before building.

- The middle of the line or one of its ends must lie within 400 m of a town. That town builds there as fast as it grows; the plots do not make it grow faster.
- Houses stay whole within the strip. With trees or a path between the road and the plots, that land stays free, and the houses stand behind it. Their doors are at the nearest street within 60 m.
- They cost nothing, and one undo takes them away with the road. Houses that already stand there stay.
- They are districts with `District::plots` set, so `DrawDistrict` with their number changes the wish or removes them. When the street is gone, they go within a month.

Towns also put houses beside ordinary streets by themselves.

## Coach houses beside houses
`CoachYardOf(place, around, building)` in coach.h tells whether a house has a way to a coach house (later a garage) beside it, and where: at a right angle to the street, 3 m wide, and a house of 3.6 m with 7.5 m inside. It is not saved. It follows from the house, the street and what stands around it, so a new neighbour, stop or depot can take it away. About one house in nine has the room: most houses in the middle of a town touch each other. `Covers` is for everything that must leave the ground free, such as gardens. Of two that would touch, the one of the older house is there. Test: `place_test yards`.
