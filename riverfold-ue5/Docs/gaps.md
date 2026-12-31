# What has no model yet, or looks the same everywhere

Compared with the 20 descriptions of the rules, 2026-12-30. Most visible first. Nothing here was built in Unreal by the one who wrote it.

## Done

| Gap | What there is now | Switch | What to look at in Unreal |
|---|---|---|---|
| Trees were the same all year | blossom, autumn colours, bare in winter (Docs/look.md) | `-RvNoSeasons` | `-RvDay=118`, `285` and `20` |
| Roads between towns were bare | `art::BuildVerge`: country road, avenue and highway, for each world and year. | `-RvNoVerges` | a road between two towns; nothing may stand on asphalt, at a crossing or in front of a gate; its cost (`-RvNoVerges` against without) |
| No ditches beside tracks and roads | `art::BuildDitch`, material `M_Ditch`: two low banks of about 20 cm with mud or still water between them, only where the land is flat and free. The land and the rules stay as they are. Not in deserts | `-RvNoDitches` | the banks end softly in the grass and in the worn strip beside the ballast; nothing flickers from 300 m; no grass far too high in the water; none in front of stations, crossings or buildings |
| Rainforest towns had the clay houses of the desert | `art::BuildHut`: painted wood on posts, verandas, roofs of palm leaves, later more tin | `-RvNoHuts` | a town in the green part of the south; no roof may cut into the next house |
| One street lamp for all years | five: oil until 1885, then the old double one, a swan's neck from 1935, slim from 1972, flat from 2008 (`art::LampOf`). A street changes when its square is made again | none | a town in 1870, 1950, 1990 and 2010, also at night |
| Large harbours had rails for cranes and no cranes | cranes work while a cargo ship lies there, and come to rest slowly; ships with own cranes use them at small docks; people get a gangway | `-RvNoCranes` | a dock of size 3 with a cargo ship; a ferry at a dock: the gangway ends at its deck |
| Depots looked the same in all years and worlds | `art::DepotLookOf` (rvart/line.h), for trains, buses and trams: boards until about 1912 to 1935, then bricks, halls of steel from about 1972 to 1987; logs in the north, clay with domes in the desert, painted boards with palm leaves in the rainforest (steel twelve years later there), blocks and stripes in the toy world. Each depot changes in a year of its own. After steam a tank and a pump stand there instead of the water tower. Doors, places and sizes are as before | `-RvNoDepotLooks` | a depot in each world, `-RvYear` 1900, 1950 and 2010; the leaves of the doors have the look of the hall; a depot gets its new look when its square is made again, its doors at once |
| Public buildings of the south were those of the mild world | `art::BuildSouthHall` (rvart/adobe.h), eleven kinds: church, chapel, town hall, school, post office, theatre, museum, hospital, fire station, market, warehouse. In the desert pale blocks with towers and domes, in the rainforest painted wood on posts with roofs above each other. Offices, department stores, towers, supermarkets and stadiums stay as they are | `-RvNoSouthHalls` | a town of 1500 people in the south; no roof in the next house; the church on its place |
| Grass and fields were the same all year (only woods and trees changed) | one more number in `MPC_Sky`, `Grass`: fresh in spring, dull from autumn on; young corn, stubble, ploughed land and winter corn. In `RvMeadow`, so land, blades, verges and ballast agree | `-RvNoGrassYear` | `-RvDay=118`, `200`, `285` and `20`, close by and from high up: blades and land must have the same colour |
| Nobody sat on a bench, no fish jumped | people on some benches of squares and parks; fish in deep water near the camera | `-RvNoSitters`, `-RvNoFish` | a park at noon; a lake from 40 m, half a minute. People must sit on the bench and look away from its back |
| Signals on tracks beside each other each had a post, often in the narrow space between two tracks | one bridge over all of them (`art::BridgesOver`, rvart/line.h; room for the legs: `RvFitBridge`). Only the picture: rules, clicks and saves stay as they are. Tracks at most 11 m apart, signals at most 4 m before or behind each other, plain rails only (wires and beams are in the way). No bridge where a leg finds no room or a road or track crosses over | `-RvNoSignalBridges` | two or more tracks with signals beside each other: every head right above its own track and towards its trains; build a road or another track beside it: a leg moves or the posts come back, without flicker |
| Ten vehicles had large empty sides | more detail on Buffalo, Comet, the tank wagon, Wagtail, Swift, Skimmer, Blue Whale, Sturgeon, Stork and Mastodon: the animal of their name painted on them (`Painting`, Art/src/hull.h), seams, rivets, parcels, rafts, depth marks. Picture: riverfold-art/unreal-vehicles/ten-weakest.png | none: other shapes of the same pieces | the paint lies 1 to 3 cm above the skin (up to 9 cm on ships): it must not flicker from 300 m |
| The toy world had no vehicles of its own | 33 of them, `Art/src/toy_vehicles.cpp`, in the order of the rules: Docs/look.md, "Vehicles of the toy world" | none | lamps, smoke, the key of the Tick-Tock |
| Harbours and airports had nobody at work and bare walls | Docs/look.md, "Harbours and airports from close by" | `-RvNoPortLife` | a harbour and an airport by day with something waiting |
| Harbours and airports looked the same in all worlds | Docs/look.md, "Harbours and airports of each world" | `-RvNoPortWorlds` | a harbour and a town airport in each of the four other worlds, by day and night |
| Every car after 2006 was the same one, and the toy world drove ordinary cars | four more kinds (2003, 2011, 2013, 2034) and three toys: Docs/look.md, "Along the streets of each world" | `-RvNoStreetWorlds` | a busy street in 2020; a street of the toy world |
| Stops, bus and truck yards, roundabouts and level crossings were the same in all worlds and years, and the toy world borrowed our street lamp | the same part of Docs/look.md | `-RvNoStreetWorlds` | a stop and a yard in each world; a crossing in 1910, open and shut |
| Truck stops had one shed with parcels for every cargo; traffic lights, headquarters, locks and canals were the same everywhere, and so were two stations of the toy world | Docs/look.md, "Stations, truck stops and headquarters of each world" | `-RvNoStreetWorlds`; locks and canals `-RvNoStoneWorlds`; stations `-RvNoVaried` | a truck stop at a coal mine; a headquarters and a lock in each world |

## Not done

Looked for again on 2026-12-31, in the descriptions 01 to 19, the pictures of version 37 and samples of the models. Most often met first.

| Gap | Why it waits |
|---|---|
| No traffic of horses before 1905 | needs the rules: towns have no private traffic before `CARS_FROM` |
| Footbridges, waypoints and statues are the same in all years and worlds; the sheds of truck stops differ by cargo, but not by world | plain, but small |
| Shipyards are the same in all worlds, and so are aqueducts | seen by few |
| Hedges, bay roofs and kiosks of yards are the same in all worlds | seen beside the new houses |
| People on oil rigs | small, seen by few |
