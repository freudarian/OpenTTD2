# Borders between rules, picture and controls

Riverfold has three parts. Each can be changed without touching the others.

| Part | Folder | Knows about | Never does |
| --- | --- | --- | --- |
| Rules | `Sim/` | Nothing but C++20 | Use Unreal, the clock, files, the network or the camera |
| Picture | `Game/Source/Riverfold`: `RvWorld`, `RvPatch` | Rules (reading only) | Change the world, or decide anything that matters to the game |
| Controls | `Game/Source/Riverfold`: `RvPlayer` | Rules and picture | Change the world in any other way than with a command |

`Game/Source/RiverfoldEditor` makes the models and materials. `Art/` holds new shapes, also without Unreal.

## Rules

`rv::World` in `Sim/include/rv/world.h` is the whole state of a game. Only two calls change it:

- `Do(command)` runs one action of a player. It gives a `Result`: whether it worked, and otherwise a sentence for the player. A refused command changes nothing at all.
- `Step()` lets 1/20 of a second pass.

The same start, the same commands and the same steps give the same world, to the last bit, on every computer. Multiplayer, replays and saved games depend on this. `Digest()` gives a fingerprint to compare worlds.

### To keep every computer the same

1. Commands hold whole numbers only: millimetres, cents, microseconds.
2. Use `rv::Sin`, `Cos`, `Tan`, `Atan2`, `Acos` and `Exp` from `math.h`. Those of `std` differ between computers. `std::sqrt`, `floor`, `ceil`, `abs`, `fmod` and `lround` are fine. Don't use `pow`, `log` or `hypot`.
3. Use `rv::Random` with its state in the world, one number per statement. C++ doesn't fix the order within one statement.
4. Never let the order of `unordered_map`, of pointers or of threads decide anything. `std::sort` needs a clear order for equal values, for example by id.
5. Work on several threads only when each part writes its own result.
6. Never read the time, the frame rate or the camera.
7. Money is a whole number of cents.

`TestSame` in `Sim/tests/test.cpp` plays a long game and compares its fingerprint. GitHub does this with four different compilers and computers at each push. When a rule changes on purpose, put the new number there. Do that only after all four give the same new number.

### Files

| File | What it does |
| --- | --- |
| `math.h` | Vectors, exact functions, random numbers |
| `path.h` | Lines made of arcs, and heights along them |
| `terrain.h` | Land of 32 x 32 km, brushes, land that follows roads and tracks |
| `network.h` | Roads, tracks, crossings and switches, and `MakePlan` |
| `surface.h` | The exact shape of roads, crossings and bridges |
| `world.h` | Commands, steps, undo, trains, trees |
| `map.h`, `woods.h` | New maps, and trees that grow: see [maps.md](maps.md) |

New subjects get their own files: `station.h`, `signal.h`, `cargo.h`, `town.h`, `company.h`. Each adds its own state to `World`, its own commands to `Command`, its own part of `Step()` and `Digest()`, and its own part in the tests. Agree on changes in `network.h` and `world.h` before two people edit them at the same time.

### Reading from other threads

- `World::Net()` and `World::Houses()` give a pointer to something that never changes. Copy the pointer on the game thread and use it anywhere. After a change the world has a new one, and all parts that did not change are shared. To see what changed, compare the pointers in the old and the new list. This also works for undo.
- Heights of the land (`Sample`, `Height`, `CoverAt`, `Kept`) can be read on any thread. After an edit, `Result::tiles` says where to look again.
- Everything else belongs to the game thread.

### Ids

The id of a road, track or node is its place in the list. Ids are never used again. A road that gets a crossing in the middle becomes two new roads with new ids.

## Preview

The controls make a `Draft`: what the player draws, in whole numbers. `MakePlan` works out everything: the line, the bridges, the price, or the reason and the place of a problem. The preview shows that plan, and the command `Build` makes the same plan again and carries it out. So the preview can never promise something else than what gets built. Never check a rule in the picture or the controls.

## Picture

- Metres in the rules, centimetres in Unreal: convert once, with `Cm()`. The axes are the same: x, y, and z up.
- What moves is shown between the last two steps, so it is smooth at every frame rate.
- Shapes are made on worker threads, and at most a few are put on the graphics card in each frame.
- A piece stays visible until everything that takes its place is ready.

## Speed

Limits on Joris's computer at 3440 x 1440: 95% of frames within 18 ms, 99% within 25 ms, and none over 50 ms. Run `Scripts/dev.sh test NAME -RenderOffscreen` before and after adding something big, with nothing else running, and report the longest frame too.

## Tests

`Scripts/sim.sh` builds the rules and runs all tests at the same time in about a minute. `Scripts/sim.sh drawing` runs one part. On Linux: `cmake -S Sim -B build && cmake --build build -j && ctest --test-dir build -j 8`.

`TestWild` draws and removes thousands of random things and checks the whole network after each one. Add new kinds of commands to `Wild`, and new things that must always hold to `Healthy`.

## Property, prices and undo

- `Edge::owner` is a company, or 0 for a town or nobody. New lines belong to `Surroundings::company`, so ask `World::Around(company)` with the company that draws. Others cannot remove a line, join a track or cross it at the same height. When a company is bought its lines go along. When it closes, its tracks disappear and its roads are for everybody.
- A brush costs `EARTH_PRICE` (0.30) for each cubic metre near the land as the map was made, twice as much 15 m above or below that, five times at 30 m, and three times as much in water. With the starting loan of 9 million: a round hill of 20 m costs 7,000, one of 35 m 72,000, and a mountain of 110 m 1.2 million. Tracks, roads and stations pay the same for their earth. `Result::cost` gives the price of each command, so add them up for the running price of a stroke. Without money the command is refused, and the land stays.
- `Undo` works for `World::UNDO_STEPS`, a minute of play. Pausing does not count.
- The test region has no companies: digging is free there, and undo has no end.

## Bridges, tunnels and wires

- `Edge::bridge` holds a `Bed` for each point: 0 ground, 1 bridge, 2 tunnel. `OnBridge(s)` and `InTunnel(s)` ask for one place. `Plan::state` is 0 ground, 1 bridge, 2 wrong, 3 tunnel.
- A line becomes a tunnel where it lies 13 m below the ground, up to the places where it is `TUNNEL_DEPTH` (8 m) deep. There the picture puts a mouth. The land before it is a cutting with a steep face. The land above stays, and brushes stop before they reach the tunnel. The picture must not draw walls, pillars or a deck there.
- `Draft::has_dir` with dx, dy: leave a towards that point. `Draft::has_end` with ex, ey: arrive at b as if the line went on towards that point. Both work for roads, tracks and canals, and give one piece without a node in the middle. What an end joins comes first: there the line goes on from what is there. With a direction at both ends the line is two arcs. Where those are too tight it becomes two bends of the smallest radius with a straight part between them (`Path::Round`).
- A road or track that is drawn over the track of another company climbs over it by itself, with a bridge, when there is room for the climb on both sides. Otherwise the plan says so. At a sharp angle the bridge is longer: it reaches as far as the line still lies above the edge of the lower one, because no land can be raised there (test `roadwork_sharp`). A canal does the same with everything that crosses it.
- The same holds for a road or track that would cross another one at too sharp an angle (`Planner::Sharp`): a bridge where there is room for the climb, else the plan refuses it.
- `Draft::steady` gives one even slope from a to b, right through hills. `Draft::wish` prefers bridges and tunnels, or banks and cuttings. `Draft::a_up` below -8,000 lets a part end in a tunnel, so that the next part goes on from there, for instance below a lake.
- `Draft::bridge` chooses a `BridgeKind`. `SpecOf(kind)` has the name, first year, price, greatest length and height, speed, and distance of the pillars. Auto takes the cheapest one that does not hold up the traffic of its time. For the list in the window: plan once with Auto, then ask `Unfit(kind, year, plan.bridge_length, plan.bridge_height)` for each kind.
- `Edge::bridge_kind` is the kind for all bridges of that line. `NewBridge` replaces it while traffic goes on.
- `Edge::BedSpeed(s)` is the limit for vehicles, in metres each second, and 1e9 where there is none.
- `Edge::rail` is the kind of track. `Draft::rail` builds electric track, and `ChangeRail` changes one stretch or a rectangle. Wires can go up above running trains. They only come down where no train is.
- `Network::Nearest` passes over tunnels, unless its last value is true.

Some bridges stand out beyond their deck (`BridgeSpec::room`): a steel arch 1 m on each side, a hanging or cable bridge 2 m. `RoomBeside` tells how much room there is, and `Unfit(..., room)` why a kind does not fit there.

Tunnel mouths: `MouthsIn(net, low, high)` gives each end of a tunnel in the open air. Mouths with the same `group` need one wall together (tracks up to 7.5 m apart). From 13 m each has its own wall. In between it is refused.

## Tracks beside each other, slips and redo

- `Draft::beside = Parallel` follows the tracks from the place nearest to a to the place nearest to b, through all bends and switches, at the distance `apart` (millimetres to the right, less than 0 to the left). When it begins where an earlier parallel track ended, it goes on from there. For a third track, draw beside the second one.
- `Beside::Loop` also leaves the track at a and joins it again at b: a passing loop. It needs about 160 m.
- From one track to the other: an ordinary draft from a point on the first to a point on the second, about 60 m further on.
- `SlipsAt(net, place, both)` gives the drafts for a single or a double slip where two tracks cross. Build them with one command. The button "Slip" on the railway bar (`BarItem::Slip`) does that: one click where two tracks cross, with both curves, or the one or the other.
- `Build::more` holds drafts that belong together: all of them are built, or nothing. One `Undo` takes them all back, or nothing when something stands in the way: the pieces are one entry in `past`. `MakePlans` makes the preview.
- Undoing a road or track that joins a busy one leaves everybody on the old one in place (`Past::joined`, `Rejoin` in traffic.cpp). It is refused while a vehicle is on the new piece, or has its way there already.
- `Redo` does again what `Undo` took back, for the same minute of play. After something new it is empty.

## Stricter limits, drafts for later

- `Draft::own_radius` (metres) and `own_grade` (thousandths) are limits of the player for a main line: tighter or steeper parts turn red, as with the limits of the game. 0: none. Keep the last values in the controls, and offer them with a switch.
- **`KeepDrafts`** keeps drafts with a name, for the whole company and in the saved game. `World::Drafts()` is the list: show only those of the own company, thin and in its colour. Several can lie side by side, to compare them. To build a part, `Build` it and give `KeepDrafts` the drafts that are left. Without drafts it is thrown away.
- What a line will be worth: length, tightest bend, slope and price are in `Plan`, and travel time in [survey.md](survey.md).

## Clearing an area, land, signs, even slopes

- **`Clear`** takes away everything in a rectangle: platforms, stops and depots, houses, roads and tracks (cut at its sides) and, when asked, trees. Whatever cannot go stays, and `Result::message` tells how many things and the first reason. `PlanClear(net, around, draft)` gives the same for the preview: pieces of edges, platforms, depots, houses and the price. It is one step for undo. A cut never lies on a bridge, in a tunnel, in a crossing, beside a platform or at a signal: it moves outwards until there is room.
- **`Clear::along`** takes away a part of one road, track or canal instead: click at the beginning (a) and at the end (b). It follows the shortest way between them, over crossings, for at most 10 km. Platforms, depots and houses stay, and so does the line below them.
- **`BuyLand`** buys all empty squares of 16 m in a rectangle, or as many as there is money for, and sells them for half the price. `World::Bought()` shows who owns what. Others may only cross such land with bridges and tunnels, and towns and industries stay away. `Surroundings::ForeignLand` is the check for whoever builds.
- **`PutSign`** makes, moves, changes and removes a sign. `World::Signs()` is the list. Don't show signs with `own` to other companies. `colour` is 0 for the colour of the company, or one more than a number of the palette (`art::PaintOf`).
- **`Brush::Slope`** makes an even slope from `level` at (`from_x`, `from_y`) to `to_level` at (`to_x`, `to_y`), as far as the brush reaches.
- **`Brush::Terrace`** makes level steps, each `level` high (1 to 40 m), counted from the height of the sea, so that terraces on two hills fit together. **`Brush::Cliff`** does the same with steep walls of rock between them, up to 70 degrees. **`Brush::Beach`** lets the ground near the water slide into a gentle shore. For this one `level` is the height of the water there: 0 for the sea, or what `Terrain::Water` says.
- **`Setting::LevelCrossings`** 0: new roads and tracks never cross at the same height.
- **`Setting::Flooding`** 0: water never runs into low land (Docs/canals.md). **`MostTrains`, `MostRoadVehicles`, `MostShips`, `MostAircraft`**: for each company. **`StopsForAll`** 1: stops, and yards with bays, may stand on roads of other companies. The owner cannot remove that piece of road then. **`AirportRule`** and **`AirportsPerTown`**: how towns limit airports.
