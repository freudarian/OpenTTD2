# Light at night in the game

How it works and why: `Art/NIGHT.md`. The code is `Private/RvNight.cpp`. Written without Unreal: **not built and not measured there**. Checked with `Game/Check` (it compiles against the stand-in, and `NIGHT=1` makes a night picture of a saved game with the same sums as the material).

| What | Where | Switch to compare |
| --- | --- | --- |
| Street lamps, trees, flower boxes and bins along the streets of towns. Before, streets had no lamps at all | `FBuilder::AddKerbsides` in RvHomes.cpp | `-RvNoKerbsides`; only the trees: `-RvNoStreetTrees` |
| Every lamp gives light, with its own colour and reach; also light out of shops. An industry that sleeps keeps 3 of 10 lamps | `FRvHomes::Lights`, `FRvThing::Lights` | |
| The 24 nearest lamps are real lights and keep their light while they move through the list | `ARvWorld::UpdateNight`, chosen by a worker every 0.4 s | `-RvLamps=24`, `-RvLampLight=9000` |
| All others lay light on the ground with M_Pool | one component, `PoolPart` | `-RvNoPools`, `-RvPools=1500`, `-RvPoolFar=1800` |
| Headlights of trains, buses, trucks, trams and cars; windows of ships on the water | RvTraffic.cpp, `ShowNight` | `-RvNoHeadlights` |
| Lamps on the wings and tail of aircraft, also by day | RvTraffic.cpp | `-RvNoPlaneLamps` |

**Needs new assets:** run RvMakeAssets for `M_Pool`, `M_PoolAhead`, `SM_` of `LIGHT_POOL`, `LIGHT_AHEAD` and `HEAD_BEAM` (materials first). New file in the game module: `ArtNight.cpp`.

## Look at

1. `-RvNightLog` writes lamps, real lights, pools and the time of the worker.
2. The materials compile. `M_Pool` reads SceneTexture BaseColor and WorldNormal and goes from world to instance space (`TransformPosition` with `TRANSFORMPOSSOURCE_Instance`). If BaseColor is black, for example with Substrate, use .18 in its place.
3. A round spot below each street lamp, on roads and walls alike, that stays in place when the camera turns. Nothing jumps when flying along a street.
4. Headlights point forward, also those of a tram that has turned around.
5. `stat gpu`, row Translucency, at 3440 x 1440 low over a large town, with and without `-RvNoPools`. Too slow: `-RvPools=800 -RvPoolFar=1000`.
6. Towns by day with and without `-RvNoKerbsides`: about 1 lamp for each 20 to 25 m, and a tree or flower box between them.
