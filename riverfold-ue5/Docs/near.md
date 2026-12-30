# Things near the camera (RvNear)

Building sites, headquarters, signs and so on change more often than houses, so they are not a part of the squares of a town. `FindNear` looks around the camera a few times in a second on a worker, and makes only what is new or has changed. `ARvWorld::UpdateNear` shows it. `TakeMore` copies what it needs from the rules, twice in a second.

**Written without Unreal.** It compiles with a stand-in and ran in a saved game (Game/Check), but nobody has built it in Unreal yet, and nobody has measured it.

| Switch | What it leaves out | Where to look |
|---|---|---|
| `-RvNoNear` | all of the below | |
| `-RvNoSites` | houses in nine steps, with cranes and builders (then the old way comes back) | a growing town |
| `-RvNoWorks` | dug-up streets, with a digger | ask a council for road works |
| `-RvNoHeads` | headquarters in five sizes | rivals have them |
| `-RvNoStatues` | statues on the square | ask a council for a statue |
| `-RvNoPoints` | boards of waypoints, with their name | |
| `-RvNoBanks` | jetties, beach huts, reeds, anglers, small boats | any water, below 380 m |
| `-RvNoGoods` | crates, sacks and milk cans that wait on platforms | a goods station, below 600 m |
| `-RvNoFeasts` | band, flags and confetti for a minute after a first arrival | |
| `-RvNoWalls` | walls and steps along roads and tracks | |
| `-RvNoTolls` | toll houses with an arm that opens for each vehicle | |
| `-RvNoRings` | the island of a roundabout | any roundabout |
| `-RvNoRoadSigns` | signs, and white lines where vehicles wait, also at traffic lights | |
| `-RvNoWordSigns` | signs of players, with their text | |
| `-RvNoLandPosts` | posts around bought land | |
| `-RvNoClosed` | boards at closed tracks | |
| `-RvNoTroubles` | disasters; the camera trembles a little near them | |
| `-RvNoHalls` | the hall over a yard with bays | |
| `-RvNoDoors` | the tower and bridge of a second entrance | |

`-RvNearLog` writes every 300 frames how many things there are and the longest time in one frame. `-RvFarTowns` is the other way around: it is off until somebody measured it. Beyond 1,300 m it shows one simple mesh for each square of a town instead of its pieces. A very dense town centre has about 1.2 million triangles in one square kilometre that way, so look at the memory too.

Left and right: Unreal counts y to the right and the models count it to the left. So what a model calls traffic on the left is traffic on the right in the game. The traffic lights had this wrong and stood in the road.

Not in the game yet: smoke of vehicles, trails and lamps of aircraft (`rvart/puff.h`), lamps in windows of these things at night.
