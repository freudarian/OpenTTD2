# What Riverfold is built on

## Revisions

| Part | Source | Revision | Licence |
| --- | --- | --- | --- |
| OpenTTD | https://github.com/OpenTTD/OpenTTD, through this fork | `37961cadbc` | GPL version 2 |
| Wicked Engine | https://github.com/turanszkij/WickedEngine | `eae0a22315a8b95d7778ebf0d47dc571cb1db8ee` | MIT, with parts under other licences |

`tools/setup.ps1` downloads the engine at this revision. Nothing of the engine is stored in this repository, except for the changes in `patches`.
Riverfold itself is available under the GNU General Public License version 2, like OpenTTD. See `COPYING.md` in the main folder.

## Reuse, adapt or replace

| Subject | Decision | Reason | Test |
| --- | --- | --- | --- |
| Income for cargo (`GetTransportedGoodsIncome`, `src/economy.cpp`) | Adapted as `rf::TransportIncome` | A pure formula that players know. It was tied to global tables | `income` compares it with the original function, which the build takes out of `src/economy.cpp`, on more than 50,000 inputs |
| Checking a command before running it (`src/command.cpp`) | Adapted as one plan for the preview and the construction | The price that you see must be the price that you pay, and a refusal must cost nothing | `world`, and the playthrough |
| Acceleration (`GroundVehicle::GetAcceleration`, `src/ground_vehicle.cpp`) | Adapted: the same balance of forces, in SI units and with exact slopes | The original works with tiles and steps of height | `world` |
| Speed in curves (`Train::GetCurveSpeedLimit`, `src/train_cmd.cpp`) | Replaced by a limit from the true radius | The original counts turns of 45 degrees between vehicles | `geometry`, `world` |
| Tile map, track pieces and viewport | Replaced by a height field, free alignments and a 3D engine | Tracks must run at any angle, with smooth bends and slopes | `geometry`, `world`, and the playthrough |
| Saved games (`src/saveload`) | Replaced by a small format with a checksum and a backup | None of the original data is in the world | `world`, and the playthrough |
| Loading, unloading and full-load orders (`LoadUnloadVehicle`, `src/economy.cpp`) | Adapted in `src/sim/operations.cpp` | Known behaviour: gradual loading, waiting for a full load, a list of orders that repeats | `economy`, and the playthrough |
| Cargo packets and ageing (`src/cargopacket.cpp`, `CargoPayment`, `AgeCargo`) | Adapted: each packet remembers its station, place and age | Cargo must never appear, vanish or be paid twice | `economy` counts all grain every seven steps during four trips |
| Industries that process deliveries (`TriggerIndustryProduction`) | Adapted: the mill keeps a real stock, and grinds faster when it is full | The plan asks for real inventories, but a train must never wait for a mill | `economy` runs an hour and checks the waiting time |
| Months and running costs | Adapted: a month is one minute | Costs must be visible within a short session | `economy` |
| News (`src/news_gui.cpp`) | Adapted: the same groups and ages, links to a train, station, industry or company, and no news about things that are gone. The texts are new | A click on the news must always lead somewhere | `mechanics`, and the playthrough |
| Levelling for stations (autoslope and foundations, `src/autoslope.h`) | Adapted: a platform on a climb of up to 3% is levelled to 1% or less, with ramps of up to 4% beside it | Track is not on tiles, so the rails and the earth change together | `level` checks the rails, the ground, joints, undo and a loaded save |
| Station ratings (`UpdateStationRating`, `MoveGoodsToStation`, `src/station_cmd.cpp`) | Adapted: the same points, steps, sharing and losses, also the longer patience for ships | Good service must pay off. A period is 100 steps instead of 185 ticks, as for the age of cargo | `economy` checks the points, and a farm that loses its train |
| Kinds of cargo (`src/table/cargo_const.h`) | Adapted: `src/sim/cargo.h` has the same payments, weights and effects on towns | Passengers, mail and goods work the same way as grain | `income`, `economy` |
| Industries (`src/table/build_industry.h`) | Adapted: `GetIndustrySpec` is a table of what each kind makes and uses | A new industry is one row. The mill turns grain into food, which towns will want | `economy` counts grain and food |
| Finding a way (YAPF, `src/pathfinder/yapf`) | Adapted in `src/sim/movement.cpp`: the cheapest way, with the same extra costs for stations, busy track, slopes and path signals from behind | Trains must choose by themselves, on tracks of any shape | `rail`, and the playthrough |
| Reservations (`TryPathReserve`, `src/pbs.cpp`) | Adapted: every train holds the track from its tail to the place where it can stop, with switches and crossings | Trains keep apart by construction, also without signals | `rail` measures the space between trains, on loops, double track and a crossing |
| Signals (`src/signal.cpp`) | Adapted: the six kinds, at any place on a track. Block signals need an empty block, entry signals also a green exit, and path signals a free path | Players know how they work | `rail` |
| Turning around (`ReverseTrainDirection`) | Adapted: at stations, in depots, at the end of a line, and after a month of waiting | A train must always be able to get back | `rail`, `economy` |
| Hills and sea (`src/tgp.cpp`) | Adapted in `src/sim/map_plan.cpp`: the same sizes of hills, heights, shares of sea, coasts and regions | The noise has no tiles, so the land has no steps | `generation` checks every setting and size |
| Rivers and lakes (`CreateRivers`, `src/landscape.cpp`) | Adapted: as many springs and the same lengths, but the way down is worked out for the whole map at once | Water must flow down to a sea or lake everywhere, also on land without steps | `generation` follows each river, and looks for water that stands higher than the land beside it |
| Places for towns (`GenerateTowns`, `src/town_cmd.cpp`) | Adapted: the same numbers, distances and cities. New: hamlets, a few very large cities, and a preference for flat land near water | Larger differences between towns | `generation` |
| Names of towns (`src/townname.cpp`, `src/table/townname.h`) | Adapted in `src/sim/town_names.cpp`: 20 of the 21 styles, straight from the tables of OpenTTD. The names of the original game are left out | Every language that players know | `generation` |
| Lists of towns (`LoadTownData`, `src/genworld.cpp`) | Adapted in `src/sim/town_list.cpp`: the same files, see `docs/importing_town_data.md` of OpenTTD. New: the towns come before industries and woods, turn along with a picture, and get no company of random towns | A real region needs its real towns | `generation` grows two towns to their number of people |
| Original and flat land (`GenerateTerrain`, `src/landscape.cpp`, `FlatEmptyWorld`) | Adapted: the same numbers of hills for each climate and sea level. OpenTTD takes the shapes from its graphics, and here dice draw them | Another look for new maps, and flat land to build on | `generation` |
| Wide rivers (`YapfBuildRiver`, `src/pathfinder/yapf/yapf_river_builder.cpp`) | Adapted: a river to the sea gets up to 50 m wide with its length. New: it is level between short falls | Ships need deep and level water | `generation` measures 24 km of maps |
| Places for industries (`GenerateIndustries`, `src/industry_cmd.cpp`) | Adapted: the same numbers, chances and forbidden neighbours. New: out of a few possible places, the best one | Mines belong at hills, power stations near water, farms on gentle land | `generation` |
| Fields and trees (`PlantFarmField`, `src/tree_cmd.cpp`) | Adapted: fields with straight sides at any angle, woods with curved edges, and more trees in the hills | A farm needs farmland, and a forester needs a forest | `generation` counts both |
| Fields that change (`PlantRandomFarmField`, `TileLoop_Clear`) | Adapted in `src/sim/fields.cpp`: the same times and chances, for whole fields. Clearing one costs as much as in OpenTTD | A farm must look alive, and a track over farmland has a price | `mechanics` ripens fields and closes a farm |
| Lighthouses and transmitters (`GenerateObjects`, `src/object_cmd.cpp`) | Adapted: the same numbers and rules. New: they prefer points of land and hilltops | Known landmarks help players to find their way | `generation` |
| Changes, openings and closures of industries (`ChangeIndustryProduction`, `IndustryBuildData`, `src/industry_cmd.cpp`) | Adapted in `src/sim/industry.cpp`, with the smooth, original and frozen economy. Rates are 1.2 times higher, for periods of 100 steps. A closed industry keeps its number | The map must stay alive for many years. Sites can have any place and direction | `mechanics` runs 25 years |
| Companies (`src/economy.cpp`, `src/company_cmd.cpp`, `src/misc_cmd.cpp`) | Adapted in `src/sim/finance.cpp`: loans, interest, inflation, recessions, quarters, performance, headquarters, sale and bankruptcy. Amounts of money are 12 times higher | Known rules that keep the game exciting. The money at the start is the first loan | `mechanics` |
| Subsidies (`src/subsidy.cpp`) | Adapted in `src/sim/subsidy.cpp` for passengers, mail and cargo of industries | Reasons to build somewhere new | `mechanics` compares the income with and without |
| Kinds of bridges (`src/table/bridge_land.h`, `src/tunnelbridge_cmd.cpp`) | Adapted, on free curves: `src/sim/bridge.cpp` | Same years, lengths, prices and highest speeds | `traffic`, `rail` |
| Roads (`src/road_cmd.cpp`) | Replaced by a network of free curves with junctions, bridges, tunnels and level crossings: `src/sim/road.cpp` | Streets must bend with the land. A new road adjusts its height by itself to meet what it crosses | `road` |
| Growth of towns (`GrowTown`, `TryBuildTownHouse`, `src/town_cmd.cpp`) | Adapted in `src/sim/town_builder.cpp`: the same walk along the streets, chances, zones and choice of houses, but with curved streets that follow the slope | Growth must feel familiar, without a grid | `town` |
| Growth rate, opinions and town actions (`src/town_cmd.cpp`) | Adapted in `src/sim/town.cpp`: the same numbers. The unit of growth is 38 steps instead of 70 ticks, the same part of a month | A town grows because stations serve it, or because somebody pays | `town` |
| Houses (`src/table/town_land.h`) | Adapted: people, mail, years, zones and acceptance are the same, and sizes and names are new | These numbers balance the game | `town` |
| Buses and trucks (`src/roadveh_cmd.cpp`, `src/table/engines.h`) | Adapted in `src/sim/road_vehicle.cpp`: queues, overtaking, giving way, breakdowns and accidents at level crossings. The numbers of the models are the same, and the names are new | Vehicles move freely along curved streets, so distances take the place of tiles | `traffic` checks that no two vehicles are in the same place |
| Airports and aircraft (`src/aircraft_cmd.cpp`, `src/airport.cpp`, `src/table/airport_movement.h`, `src/table/engines.h`) | Adapted in `src/sim/aircraft.cpp` and `airport.cpp`. The places, ways and blocks of each airport are the same (`airport_layouts.cpp`), and so are the numbers of the models. The names are new | Airports stand anywhere and in any direction, on ground that is levelled. Aircraft fly curves instead of eight directions. A crash is decided once for each landing, with the same chance | `aircraft` flies between two airports of every kind |
| Finding a way on roads (`src/pathfinder/yapf/yapf_road.cpp`) | Adapted: the cheapest way, with the same extra costs for curves, slopes, crossings and stops on the way | Drivers must choose by themselves | `traffic` |
| Ships, docks, ship depots and buoys (`src/ship_cmd.cpp`, `CmdBuildDock`, `src/table/engines.h`) | Adapted in `src/sim/ship.cpp` and `src/sim/dock.cpp`: orders, buoys, refits, services and fewer breakdowns than on land. The numbers of the models are the same, and the names are new. Docks at oil rigs belong to the company that builds them | Ships turn and sail in any direction | `ship` |
| Finding a way over water (`src/pathfinder/water_regions.cpp`, `yapf_ship.cpp`) | Adapted in `src/sim/water.cpp`: first over blocks of 16 by 16 squares, then over squares of 16 m, and then in straight lines with round corners | A way over a large map must be found within one step | `ship` compares with the shortest way, and measures the time |
| Canals, locks and aqueducts (`src/water_cmd.cpp`) | Replaced by free curves in `src/sim/canal.cpp`. The planner chooses the height of the water, the locks and the aqueducts so that they cost the least. A lock lifts ships by up to 8 m, one level of OpenTTD | A canal must follow the land without single tiles | `ship` sails over a hill |

No code in Riverfold calls into the OpenTTD program, and no graphics, sounds or town names of the original game are used. The tables with town names come from OpenTTD, and are under the same licence as Riverfold. All models, textures and texts are made by the code in `src/app`.

## Licences of the engine parts

OpenTTD can only be used under version 2 of the GPL. That version does not go together with the Apache License 2.0, so parts under that licence are left out:

- Vulkan headers and SPIRV-Reflect: the Vulkan renderer is switched off, and `spirv_reflect.c` is not compiled.
- Gaussian splats, which hold code by NVIDIA: `patches/wiGaussianSplatModel.cpp` takes the place of the original and does nothing. The shaders are removed.

The other parts that are compiled are under the MIT, BSD, zlib, Boost, NCSA, WTFPL or CC0 licence. The notices are in `external/WickedEngine/third_party_software.txt` and in the source files, and must go along with every copy of the game.

`dxcompiler.dll` compiles the shaders while developing. It holds SPIRV-Tools, which is under the Apache License 2.0. **Do not give this file to others together with the game.** A version for players must come with compiled shaders instead. That version is not made yet.

This is a careful reading by a programmer, and not legal advice.

## How the pieces fit together

- `src/sim` holds the world and its rules. It knows nothing about graphics, so the tests run without a graphics card.
- `src/app` draws the world and turns the mouse and keyboard into commands. It never changes the world in any other way.
- The world moves in 20 steps for each second. Positions are in metres, with x to the east, z to the north and y up. Money is a whole number of pounds, and ground heights are whole millimetres.
- A track is a list of handles. The exact line follows from them: straight, easing curve, arc, easing curve, straight. The preview, the construction, the rails and the train all use that same line.

## From tiles to metres

One OpenTTD tile counts as 16 m, and one step of the world as one OpenTTD tick. Prices are multiplied by 12 to match the cost of land and track here. All these numbers are in `src/sim/economy.h`.

OpenTTD measures the paid distance in tiles along both axes, so a diagonal trip pays up to 41% more than its true length. Riverfold uses the straight line between the two stations, so the direction on the map does not matter. A detour never earns more: in the test, a line of 1,082 m earns £35,364, and a winding line of 1,219 m between the same stations earns £34,884.

## Multiplayer

`src/net` has the server and the clients, adapted from `src/network` of OpenTTD. It works on Windows and Linux and has no graphics. The windows for it are not made yet.

- Every change goes through `World::Execute(command, company)` or `World::Tick()`. Clients ask the server for a command. The server puts everything in order and sends each frame, 20 times per second. A frame has the commands and one step, and everybody does the same.
- `World::QuickHash()` is compared every 100 frames, and `World::Hash()` when `ServerSettings::full_check_every` is set. When a client differs, it gets the world again. OpenTTD sends such a player away, and here that only happens after the third time.
- Somebody can join a running game. The server pauses, sends the saved game, and goes on when the client has loaded it. Nobody can undo what was built before that moment, because a saved game does not have that.
- New players watch first. With `Client::MoveTo()` they join a company or start one. Several players can share a company, and a company can have a password. Passwords of companies are not in the saved game.
- Only the host changes settings and the names of towns and models.
- The first messages exchange keys (X25519, with the password of the game in the mix), and everything after that is encrypted. The code is `src/3rdparty/monocypher` of OpenTTD.
- The network sends the members of each command struct by itself (`src/net/bytes.h`). A new command only has to be a plain struct in `Command`. An enum in it needs `End` as its last value, or a line in `protocol.h`. If a command changes and `SAVE_VERSION` does not, raise `PROTOCOL`.
- In the game: call `Server::Step()` or `Client::Step()` 20 times per second instead of `World::Tick()`, `Execute()` of the server or client instead of that of the world, and show what `TakeEvents()` returns. After `EventKind::NewWorld`, `Client::GetWorld()` is another object.
- `riverfold_server port=3969 name=... password=...` is a server without a screen. It keeps the game in `server.save`.
- All players need the same program. Windows and Linux together are not tested. On Linux, the tests give the same worlds with GCC and with Clang, which work out the parts of an expression in another order. So take only one random number in each expression, and give a sort a complete order.
- The server hears at most 4 KB per frame from each client, with 128 KB saved up, as `network.bytes_per_frame` in OpenTTD. The rest waits. A message from a client is at most 64 KB, a frame holds at most 1 MB of commands, and an address gets 8 wrong passwords per minute.
- `ServerSettings::min_players` pauses the game while fewer people play.
- An enum in a command never holds `End` (except `CargoType` in `BuyShip`): `EnumLimit` in `net/protocol.h`.
- `tools/compare-compilers.sh` plays the same games with GCC and Clang and compares the worlds. Run it after changes to the rules.
- The server can close companies that nobody plays for (`ServerSettings::clean_after` and `clean_empty_after`), as OpenTTD does.
- Not there yet: finding games in the local network, a public list of servers, and connecting without opening a port in the router.
- The standard sine of Windows gives different answers on different processors. That is why `src/sim/vec.cpp` has its own.

## Map sizes

Players choose 2, 4, 8, 16 or 32 km for each side. The default is 8 km. OpenTTD goes up to 4096 tiles, which is 64 km at our scale. The land code can do that size too, but it is not tested in the game.

- `Land` works out every height, river and tree from the number of the land and a place, so nothing has to be stored. `Terrain` makes blocks of 128 m when somebody needs them, and only keeps the ones that were changed. A saved game holds just those changes.
- The land around the map comes from the same rules, up to 16 km away.
- The game draws the ground in square tiles. A tile near the camera is 128 m wide, and one in the distance up to 16 km, with the same number of triangles. Other threads make the tiles.
- `Land::VERSION` must go up when the rules for the land change, because an older save would no longer fit. Saves of versions 1 to 3, with one map of 2 km, still open.

### New maps

`Land` can make two kinds of map. `Land(seed, size)` is the River Bend, for older saves and the lessons. `Land(seed, size, MapSettings)` is a new map by the rules of OpenTTD. The settings are those of OpenTTD's window for a new world: height, roughness, sea, rivers, towns, industries, trees and more. They are in the save, after the size.

- `MapPlan` looks at the whole map once, with a point every 32 m: 20 ms for 2 km and about 1.2 s for 32 km on one processor core. The streets and houses of all towns then take about 0.5 s for 8 km and 7 s for 32 km on four cores. Heights between the points follow from the plan and a place, so blocks are still made when somebody needs them, in about 0.3 ms.
- `Land::WaterAt()` gives the height of water. The sea is at `WATER_LEVEL`. Lakes are higher and flat, and rivers go down to the sea.
- Two in three larger lakes are wetlands: pools between rough land, half of them with trees (`MapPlan::WetlandAt`). `MapSettings::wetlands`, `river_length` and `river_bends` change this. Maps from before number 1005 have no wetlands.
- `Land::Towns()`, `Industries()` and `Fields()` tell what is where. `Land::CoverAt()` tells what the ground looks like.
- Fields change during the game, so draw `World::Fields()` or `GroundView::fields`, and use `GroundView::CoverAt()` and `FieldAt()` instead of those of `Land`. `World::FieldRevision()` goes up when a field changes. A field with `gone` is grass.
- `riverfold_map FILE.ppm seed=5 width=8 terrain=3` draws a map as a picture.
- `MapSettings::climate` chooses the temperate, arctic or sub-tropical climate. In the arctic one, `Land::SnowLine()` is the height above which `snow_percent` of the land has snow, and `Land::SnowAt()` tells how much snow lies at a place. Forests stand above the line and farms below it. Trees of kind 3 (pine) and 4 (spruce) only grow there. `IndustryPlacement` has the chances of each industry for each climate, and `HouseSpec::places` tells where a house can stand.
- In the sub-tropical climate, `Land::ZoneAt()` tells whether a place is desert, rainforest or neither, and `Land::DesertAt()` how much sand lies there. `desert_percent` of the land is desert: the lowest ground that is about 100 m from water. Rivers keep a green strip. Trees of kinds 5 to 9 only grow there.
- Towns on the snow with more than 90 people only grow in a month after food arrived. Towns in the desert with more than 60 people need food and water (`World::NeedsFood` and `World::NeedsWater`). Water goes to a water tower.
- Toyland (`Climate::Toyland`) has eleven industries, ten cargoes and eighteen houses of its own. Its trees have kinds 10 to 12, and it has no groves, lighthouses or transmitters. Houses there take sweets instead of goods, and shops fizzy drinks. It has five locomotives, three buses, and wagons and trucks for all its cargoes.
- `MapSettings::rules` holds the number of the rules that a map was made with. A saved game keeps it.
- A lumber mill (`IndustrySpec::cuts_trees`) makes wood from the trees around it, and closes some years after the last one. Only companies build it.
- Gold banks, diamond banks and water towers need a house in a town, so `World::FoundTowns` opens them after the towns are built (`MapPlan::TownIndustries`).
- A map can take its hills from a height picture, as in OpenTTD's scenario tools. `ReadHeightPicture` reads a PNG or BMP file, and `UsePicture` puts a copy that fits the map in `MapSettings::picture`. Black is sea and white is the highest land. `MapSettings::terrain` and `highest_level` choose how high that is. The picture is part of the saved game, so the file is not needed later. Rivers, towns and industries come as on every new map. To try one: `riverfold_map FILE.ppm width=8 picture=hills.png turns=1`.
- `MapPlan::VERSION` must go up when the same settings give another map. The `generation` test has a fingerprint that fails then.

### River Bend

| Size | Farms and mills | Time to open | Frame from above | Memory |
| --- | --- | --- | --- | --- |
| 2 km | 1 and 1 | 1.8 s | 13 ms | 1.2 GB |
| 8 km | 9 and 4 | 1.8 s | 7 ms | 1.2 GB |
| 32 km | 207 and 105 | 1.9 s | 7 ms | 1.2 GB |

These were measured with an RTX 5060 Ti and a picture of 2560 by 1440. During a fast flight, single frames can take up to 0.1 s.

## Sound packs

There is no sound yet. The plan:

- A pack is a folder in `soundpacks` with sound files and a text file that names its author and licence, and links events such as "train leaves" or "grain is loaded" to files. Players choose a pack in the game. A missing sound falls back to the next pack, or to silence.
- The first pack will hold sounds from OpenSFX. That collection is under the Creative Commons Attribution-ShareAlike 3.0 licence, and `src/opensfx.psfo` in its repository lists the author and licence of each file. It stays a separate pack with its own licence and credits, and is not mixed into the program. The licence of each file must be checked before it goes in.
- The sounds of the original Transport Tycoon Deluxe are not free, so they are never included.

## Known limits

- Trains cannot crash into each other yet, because nothing lets them pass a red signal. Breakdowns, and ignoring signals, come later.
- On a single track without a loop, trains that come from both sides wait for each other until the player helps.
- A station has one platform.
- The playthrough replaces the mouse and keyboard inside the program. The physical devices are not part of that test.
- Hardware ray tracing is not used and not tested. That is part of milestone 4.
- A switch cannot stand on a bridge or in a tunnel. Slip switches do not exist.
- The game with 1440p graphics is measured by `tools/playtest.cmd`. On an RTX 5060 Ti, the overview of the whole valley took 12 ms for each frame, and a view near the ground 8 ms.

## Icons

The icons in `src/app/icons.cpp` are new drawings, made by the game for the pixels of the screen. The subjects follow the toolbars of OpenTTD, but no pictures of OpenTTD, OpenGFX or Transport Tycoon are used.

## Vehicles

- `vehicle_models.h` has the table of everything that can be bought, and `VehicleModel`: how far a model is in this game, and how reliable. The numbers follow `src/table/engines.h` and `src/engine.cpp` of OpenTTD. The Kestrel and all wagons are always for sale. Electric locomotives wait for overhead wires (`VehicleSpec::HasTrack`). Each climate has its own locomotives, and wagons and trucks for the cargo that it has (`VehicleSpec::IsSoldIn`, `ClimatesWith`).
- `vehicle_life.h` has the rules for one vehicle: ageing, wear, breakdowns and services. Trains and road vehicles share them.
- A train is changed in a depot, where it also gets its service, renewal and replacement (`World::EnterDepot`). A train that needs a service goes to a depot when it leaves a station, if that is not far out of its way. The later the service is, the further it goes.

## Orders

- `orders.h` has all kinds of orders. The numbers and rules follow `src/order_cmd.cpp`, `src/timetable_cmd.cpp` and `src/group_cmd.cpp` of OpenTTD. Every train has its own copy of its list. Trains with the same `Train::sharing` get every change at the same time, which `World::SharersOf` takes care of.
- `World::ProcessOrders` follows conditions, and skips a depot that is not needed. `World::UpdateTimetable` runs at each arrival and departure.
- Cargo that a train leaves for another one keeps its origin and age. The company is paid at the end. `CargoPacket::earned` is the part that earlier trains count as theirs.
- `Order::via` lets a train pass a station. It only stops there when it has to turn around. With `Order::calls`, it stops at every station of its company on the way. Both follow the flags in `OrderNonStopFlag` of OpenTTD.
- Not there yet: where to stop along a platform, waypoints without a platform, and changing what a wagon carries.

## Stations

- A platform that touches a station of the same company joins it, up to a box of 192 m. `FacilityDraft` can also name a station to join, or keep a platform alone. Every platform is a `Facility` with its own number. The first one stands for the station: it has the name, the cargo and the orders, and `Facility::main` of the others points to it.
- When the first platform is demolished, another one takes its number, so orders and cargo stay.
- A train takes the platform that costs the least to reach, and a free one is cheaper. Cargo first goes to the train that waited longest for a full load (`World::ReservedCargo`).

## Buses and trucks

- `RoadVehicle` and `Train` are both a `Carrier`, with the same orders, cargo, income, life and groups. Commands for trains also work with the number of a bus or truck. `World::Carriers()` lists them all.
- A vehicle is at a distance along a lane (`RoadLane`: a road and a direction), and keeps the lanes behind and ahead of it. `PoseOf` gives the place of its axles, also in a turn, while it overtakes and in the door of a depot.
- Stops and road depots are facilities that hold on to a road. When a road is cut or joined, `World::FollowRoads` moves them and the vehicles along, so nobody notices.
- `World::CrossingStates` follows the trains. A crossing closes 10 seconds before a train arrives. A vehicle that stands on it is hit.
- Houses take passengers, mail, goods and food. Food counts for the town of the station (`Facility::town`), and towns on the snow need it to grow.
- Bus stops only take passengers, and truck stops everything else. Both sides of the road are served.
- A stop with vehicles in it costs a path more, up to 128 m when it is full, so vehicles choose the least busy stop of a station.

A road can be one-way (`Road::one_way`, set with `SetRoadDirection`). Vehicles only turn around against that direction at a dead end. `DriveLeft` moves all traffic to the other side of the road, while there are no vehicles.

Tram tracks lie in a road (`Road::tram`), and stops and depots beside it then also serve trams. `SetTramTracks` lays or removes them, also in the streets of a town, and `RoadDraft::tram` builds a road with them. A tram is a `RoadVehicle` with `IsTram()`: it stays on the tracks, does not overtake, and only turns around where the tracks end. Long vehicles consist of parts that bend, and `PartsOf` gives the place of each. OpenTTD only has trams in add-ons, so the models and their values are our own.

## Kinds of bridges

- `src/sim/bridge.h` has the 13 kinds of `src/table/bridge_land.h`, with the same years, lengths, prices and highest speeds. A price of 192 is the usual one. The two ends of a bridge take a tile (16 m) each, as in OpenTTD, so a bridge of 64 m has a length of two.
- `StructureSpan::bridge` holds the kind. Bridges from saves before version 33 are `BridgeKind::Any`, and so are aqueducts. These have no highest speed.
- `TrackDraft::bridge` and `RoadDraft::bridge` hold the player's wish. Where that kind does not fit, or without a wish, tracks get the fastest kind and roads the cheapest one of at least 112 km/h. Where nothing is that fast, a road gets the fastest. `BridgesFor` lists what fits a length, for a window. The spans of a plan hold the kinds that would be built.
- `ReplaceBridge` builds another kind in the same place, while vehicles are on it. A bridge of a town cannot become slower.
- Trains slow down before a slow bridge, and keep to its speed until the last wagon is off it. Buses and trucks do the same.
- Towns take any kind that fits, by chance.
- Settings: `LongestBridge`, `LongestTunnel` and `HighestBridge` (in tiles and levels of OpenTTD), `TrainSlopes` and `RoadSlopes` (how much hills slow vehicles down), and `LongerLife` (years added to the life of new vehicles).

## Ships and canals

- `World::Water()` knows where ships fit: natural water with 9 m free at each side, in squares of 16 m. `World::FindWaterPath` gives the way as points. Two points above each other are a lock. Water that falls more than 0.3 m from one square to the next stops ships, so rapids do.
- `BuildFacility` builds docks, ship depots and buoys, with only `FacilityDraft::kind` and `pos`. `Facility::berth` is where the ship lies. A dock joins a station like a platform does, and takes every cargo from 250 m around. Nobody owns a buoy.
- `BuyShip`, `RefitShip` and the commands for all vehicles control ships. `World::Ships()` has their place, heading and way, and `DescribeShip` says what they do. `Ship::place.level` is the height of the water below them, also in a lock.
- `BuildCanal` takes the points of a curve. Its ends connect to water within 40 m, or to a canal within 24 m. `PlanCanal` shows it before. In `Canal::shape`, a bridge is an aqueduct. `Canal::locks` has the place of each lock, with the level at both sides. `World::WaterHeight` and `World::IsRiver` know canals too.
- Canals may be used by all companies. A road or track crosses one on a bridge, 4 m above the water. An aqueduct leads over a road or track only where the land at both sides is high enough, as in OpenTTD.
- Left out: water that floods low land, because players cannot dig below the sea.

## Airports and aircraft

- An airport is a `Facility` of kind `Airport` without a track or road. `FacilityDraft` gives its `airport` (the kind), `pos` (the middle) and `heading`, and `PlanFacility` levels the ground. `AirportSpec` has its size and a picture in letters (`tiles`), along `heading` first and then to `LeftOf(heading)`. A tile of an airport is 32 m, twice as large as elsewhere, so that aircraft look right on it. An airport can join a station, which can then be twice as large.
- `Aircraft` is a `Carrier` too, in `World::Planes()`, with its place in `pos` and `heading`. `vehicles[0]` is the cabin and `vehicles[1]` a hold for mail (`VehicleKind::MailHold`), so orders and cargo work as for trains. `BuyAircraft` buys one in a hangar, and the commands for trains do the rest. `DescribeAircraft` says what it does.
- `Aircraft::goal` is what it wants to do, and `place` the point that it moves to. `Facility::blocks` has a bit for each part of an airport that is taken, as in OpenTTD. The runway stays closed as long as a wreck lies on it.
- `GameSettings::plane_speed` makes aircraft move up to four times slower than the speed that players see, as in OpenTTD. Limits for taxiing, landing and waiting in the air hold for the real movement. Aircraft speed up more gently than in OpenTTD, because the runways are longer.
- A council allows two airports for each town, or as much noise as the town has people for (`noise_levels`). Kinds of airports appear and disappear with the years. The models of OpenTTD can fly everywhere. Ours also have a range, which only counts with `aircraft_range`.
- `SettingID::StartYear` sets the first year, before the first step of a game. Set it before `World::FoundTowns`, so that the houses fit.
- Oil rigs with a heliport are not there yet.

## Town tools and settings

`town_commands.cpp` has the names of towns, single houses, growing and removing whole towns in Creative mode, one-way roads and planting trees. What towns and companies may do follows `GameSettings`: the growth speed, the mood of councils, streets and level crossings by towns, founding towns, placing houses, and what companies can ask of a council. The defaults are those of OpenTTD.

`PlaceHouse` can take the place of the house that stands there, and `PlaceHouses` fills a box with small houses. OpenTTD also limits planting and house placing over time, but its limit is full again after two seconds. Here only the size of one command is limited.

Planted trees are in `World::planted`. Their numbers follow those of the trees of the land in the same block, so `ForTreesIn()` and `GroundView::TreesIn()` give both. They are fully grown after six months. Each month, planted trees may die or get young ones beside them, and felled trees of the land come back where others stand close by. The woods of the land itself do not change, because in OpenTTD as many trees come as go there.

A town with road works closes streets for a while (`World::RoadWorks()`). OpenTTD does this for each tile. Here it is a whole street between two junctions, and only while nobody is on it, so vehicles find another way before they get there.

A stop can be a platform of a station (`Facility::main`), also of a railway station. `Has()` tells which parts a station has, `Handles()` what cargo it takes, `Fits()` who can use one stop, and `PlatformsFor()` gives the platforms for a vehicle.

## Disasters, land and signs

- `disaster.h` has the visitors: airships, UFOs, aircraft that attack an industry, and submarines. The years, times and speeds follow `src/disaster_vehicle.cpp` of OpenTTD, and so does the setting, which is off at first. The game draws what is in `World::Visitors()`.
- An airship that comes above an airport burns, falls and closes the runway for half a year (`block::Airship`). A small UFO chases a bus or a truck.
- `World::DestroyGround` takes away tracks, houses and trees in a box. A track with a train on it stays, and so do stations, depots, bridges, tunnels and roads.
- A new industry takes 12 periods to build, and so does one that was attacked. Until then, no cargo leaves it (`Industry::unfinished`).
- Companies buy land in squares of 16 m (`World::Plots()`). Nobody else, and no town or new industry, can build on the ground there. Bridges and tunnels may cross it. Unlike in OpenTTD, the land stays theirs when they build on it.
- With `GameSettings::costly_networks`, each piece of track, road and station costs more when a company has more of them, as in OpenTTD. `World::GetNetworkCosts` gives the parts.
- When the year `GameSettings::end_year` begins, the best company makes the news. `World::Ranking` and `PerformanceTitle` are for the list of high scores. The game goes on.
