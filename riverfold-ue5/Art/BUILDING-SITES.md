# Building sites, road works, feasts and what waits

All of this is off until the game calls it. Nothing here was tried or measured in Unreal. New files need a wrapper in the editor module, and RvMakeAssets must run again: 56 new pieces (`SITE_GROUND` to `STRONG_BOX`).

## A building in steps (`rvart/build.h`)

| `rv::BuildStep` | What to draw |
|---|---|
| Ground, Frame | Only `BuildSite(site)` |
| Scaffolding | `BuildSite(site)`, and the finished building inside it with `front = 0` and `yard = false` |
| Finished | The building, as before |

- `SiteOf(town_art)` fills in the size, walls, neighbours and seed. Then set `step` and `part`, how far the step is.
- Build it again only when the step or `StageOf(part)` changes: three stages in each step, so nine in all.
- Machines appear from 1935, steel poles from 1950. Large buildings get a crane.
- A site has 184 pieces on average, and up to 2,127 for the tallest buildings. Leave scaffolding out far away: `DetailOf` says which pieces.

## Streets that are dug up

`BuildRoadWorks` for a street in `Streets::works`: a mesh of broken asphalt just above the road, fences, lamps and signs. `PoseMachines` moves the digger (always 5 pieces) and the roller (3) while they are in view.

## People at work

`BuildSite`, `BuildRoadWorks` and `BuildFeast` give a list `crew`. `PoseCrew` moves them near the camera, as `PoseLife` does. Use `coats = true` at a site and `false` at a feast. By night nobody works.

## First arrival (`rvart/feast.h`)

`BuildFeast` for `NewsKind::FirstArrival`, for as long as the news is new: strings of flags, an arch with flowers, a small band and cheering people. `PoseConfetti` gives always 60 pieces, for the first seconds. Give `taken`, so that nothing stands inside a building or a post.

## Statues and waypoints

- `StatuePlaces` gives places around the middle of a town square, `BuildStatue` one statue for each company in the `statues` of a town.
- `BuildWaypoint` for `Waypoint`, beside a track (`rails`) or a road. The game writes the name on both sides of the board at `WAY_BOARD_AT`.

## People and goods that wait (`rvart/wait.h`)

    WaitArt place = WaitOn(platform_site);      // Once for each platform.
    Waiting coal{look, colour, UnitsOf(amount)}; // look: SpecOf(kind).look, amount: waiting.Amount(kind).
    BuildWaiting(place, all);                    // Again when a number of units changes.

People stand along the edge, and goods in their own lane: heaps, sacks, crates, barrels, animals in a pen, valuables in a strong box. `UnitsOf` gives 1 to 14, so the picture changes only now and then.

## See it without Unreal

`rvart_export file.bin CODE SECONDS`, then `tools/preview.py`: -30000 a house in steps, -30001 a large building, -30002 a street, -30100 a feast, -30101 statues, -30102 waypoints, -30200 waiting people and goods.
