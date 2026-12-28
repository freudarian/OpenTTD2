# Ships and water

Rules for ships, docks, shipyards and buoys, after description 14. Code: `water.h` (where ships can go), `harbour.h` (what stands at the shore), `ships.h` (ships). Numbers with their reasons: `tuning.h` and `ship_models.cpp`. Tests: `ship_test`.

## In the world

`World::Fleet()` gives the ships, `Fleet()->Harbour()` the shipyards and buoys, `Fleet()->Water()` the chart. Code: `src/ship_world.cpp`. Test: `fleet_test`.

- Commands: `BuildStation` with `StopKind::Dock`, `BuildHarbour` (shipyard, buoy, taking away) and `ShipCommand` (buy, orders and so on). Undo, redo, `Remove` and `Clear` work for them. `Target::harbour` is what the mouse finds.
- The chart follows by itself: each command and each step ends with `World::FollowWater`, which looks only at tiles with water and at bridges that changed. The test compares it with a new one.
- Nobody can make land under a ship, also not with undo.
- `World::Here()` has the chart, so `PlanStation` and `PlanHarbours` can use it for previews.

## What the world does for them

1. Keep a `ChartPtr`: `Chart::Make(place, land.Reach(), parallel)` for a new or loaded map, and `chart->Changed(place, areas)` after every change of land, water, roads or tracks (null: nothing changed for ships). Then `Ships::SetWater(chart)`. The chart is not saved.
2. Give `Place::chart` this chart. Without it no dock, shipyard or buoy can be planned.
3. Docks are built with `BuildStation`: `StationDraft::kind` is `StopKind::Dock`, `bays` is the size (1 to 3), a is a point at the shore, and with `has_dir` the player pulls towards the water. The rest is as for platforms: `StationPlan::pads` is ground to level.
4. Shipyards and buoys: `PlanHarbours(place, ships.Harbour(), company, draft, around)`, then `Ships::SetHarbours(plan.harbours)`. For undo: the old pointer.
5. Ask before a change: `Danger(layout)`, `Danger(harbours)` and `Danger(chart)`. An answer that is not empty is for the player.
6. `OnHarbour(harbours, p, room)` for everything that may not come through a shipyard.
7. Each step, after the stations: `Ships::Step(scene)`. Commands: `Ships::Do(company, ShipCommand, scene)`.
8. Add `FactsOf`, `Merged` and `Closed` as for the other vehicles. Save with `Fields`, then `Loaded(chart)`.
9. New maps have deeper water at the coast (`MapChoices::rules` 2). Older saves keep their land.

## For the picture

- Ships: `ships.ships`, only those with `Afloat`. `p` is the middle, `dir` the bow, `speed` for the waves, `Phase::Moored` for the gangway. The height is that of the water.
- `StatusOf` is the line in the window of a ship.
- While the player chooses a ship or a dock: `SeaFor(size)` tells where that ship can go (`room` above 0). `DockFits` tells it for a dock.
- `CutOff(chart, layout)` names the ships that could not reach a goal any more. Call it with the chart of a preview, when a bridge or land comes into the water.
- A dock is a `Slab` with `dock` 1 to 3: the part up to `shore` metres from its back stands on land, the rest on piles. The quay is the line of its `Berth`.
- `StationPlan::depth` and `HarbourPlan::depth`: decimetres of water, for the preview.
- A shipyard: `p` and `out` for the hall, `slip` metres to the gate. News about new models have number 2000 + model.

## Choices

- Five sizes of ships only: river, coast, sea, ocean and air cushion. So players learn quickly what fits where.
- A dock looks for the best place at the shore near the mouse, and reaches out up to 110 m to deep water. It may be shallower than it wants. Then only smaller ships come, and the preview shows the depth.
- Docks and their sizes: Landing (60 m of quay), Quay (130 m), Harbour with cranes (240 m, from 1905, loads twice as fast and serves the widest area). A ship must not be longer than the quay.
- Several ships lie at one quay when they fit behind each other. One at a time comes or leaves, and those that leave go first.
- Ships without a place wait at anchor at least 170 m away, not before a dock or shipyard, and go in the order in which they came.
- Ships keep to starboard. Two that meet pass on the port side. Where the ways cross, the one that has the other on its starboard side waits. They sail around ships that lie still.
- After a minute without a way out a ship goes on very slowly, even if it touches another. Nobody blocks the water for ever. There are no collisions with damage.
- Buoys belong to nobody. Everybody may use, rename and remove them.
- Ships do not take fuel, and waves, wind and tides do not change their speed.

## Not made yet

Ships do not go through canals, locks and aqueducts yet: a canal is narrower than two squares of the chart (Docs/canals.md). Oil rigs.
