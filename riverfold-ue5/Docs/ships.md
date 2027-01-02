# Ships and water

Rules for ships, docks, shipyards and buoys, after description 14. Code: `water.h` (where ships can go), `harbour.h` (what stands at the shore), `ships.h` (ships). Numbers with their reasons: `tuning.h` and `ship_models.cpp`. Tests: `ship_test`.

## In the world

`World::Fleet()` gives the ships, `Fleet()->Harbour()` the shipyards and buoys, `Fleet()->Water()` the chart. Code: `src/ship_world.cpp`. Test: `fleet_test`.

- Commands: `BuildStation` with `StopKind::Dock`, `BuildHarbour` (shipyard, buoy, taking away) and `ShipCommand` (buy, orders and so on). Undo, redo, `Remove` and `Clear` work for them. `Target::harbour` is what the mouse finds.
- The chart follows by itself: each command and each step ends with `World::FollowWater`, which looks only at tiles with water and at bridges that changed. The test compares it with a new one.
- Nobody can make land under a ship, also not with undo.
- In front of a shipyard the ground goes down 16 cm for each metre, 28 m far and 12 m to each side, for the slipway of the model.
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
- `World::ShipsCutOff(*plan.after)` names the ships that could not reach a goal any more below a new low bridge. The water right in front of the dock counts too. A computer company asks it for each part of a plan, and its own ships count as well: one had built a railway past its own dock, and its ferries earned nothing after that. Show it as a warning beside the preview (of several plans, ask with the last one). On a large map it takes some tens of milliseconds, so ask when the pointer rests, not for every picture. Building is only refused when a ship of another company is among them. The same holds for land that is raised, walls and undo.
- A dock is a `Slab` with `dock` 1 to 3: the part up to `shore` metres from its back stands on land, the rest on piles. The quay is the line of its `Berth`.
- `StationPlan::depth` and `HarbourPlan::depth`: decimetres of water, for the preview.
- A shipyard: `p` and `out` for the hall, `slip` metres to the gate. News about new models have number 2000 + model.

- A bridge can open for ships: Docs/opening-bridges.md. For the chart the water below that part is free.

## Choices

- Five sizes of ships only: river, coast, sea, ocean and air cushion. So players learn quickly what fits where.
- Nobody, not even the owner, can raise the ground under water up to 90 m in front of a dock or a shipyard (`World::QuaysNear`).
- A dock looks for the best place at the shore near the mouse, and reaches out up to 110 m to deep water. It may be shallower than it wants. Then only smaller ships come, and the preview shows the depth.
- Docks and their sizes: Landing (60 m of quay), Quay (130 m), Harbour with cranes (240 m, from 1905, loads twice as fast and serves the widest area). A ship must not be longer than the quay.
- Several ships lie at one quay when they fit behind each other. Two places beside each other are used by one ship at a time, and those that leave go first. The next ship sets off as soon as the one before it leaves the quay.
- Ships without a place wait at anchor at least 170 m away, not before a dock or shipyard, and go in the order in which they came. When two wait there already, and one more for each 80 m of quay, the others anchor outside on open water, each a little further back, and come closer when their turn is near. Else all of them would push into a narrow way in (test `ship_harbour`).
- A ship that waits for a full load keeps its dock. A refinery with one dock can stop for ever that way: the fuel ship waits for fuel, and the oil waits at anchor behind it. `StatusOf` names the ship that keeps the dock (`Ships::Keeper`), and after three months the news says it, with what helps.
- Many bays and lakes of a map are not joined. So the tool for docks names the nearest towns on the same water, and works there that take what this dock brings or send what it takes, also oil rigs (`AddShores`), before the first dock is paid.
- `Ships::Refuses`: no orders for docks where the ship can never lie (too short, too shallow) or that no water joins, also not from its shipyard. A list that had such a problem already may still be changed. While a dock or shipyard is placed, the tool names the ships that can't come there and says when no water leads to the company's other docks.
- A ship is often paid once in one or two years. So `Unit::losing` counts this year and the last together, and for a ship only from its second birthday.
- Ships keep to starboard. Two that meet pass on the port side. Where the ways cross, the one that has the other on its starboard side waits. They sail around ships that lie still.
- After a minute without a way out a ship goes on very slowly, even if it touches another. Nobody blocks the water for ever. There are no collisions with damage.
- Buoys belong to nobody. Everybody may use, rename and remove them.
- Ships do not take fuel, and waves, wind and tides do not change their speed.

## Oil rigs

`Works::OilRig`, an industry in deep water (`Siting::Offshore`). It makes oil, stands on legs, and changes no land. New ones come from 1950 to 2035 (`InTime`).

- **World:** `SiteChanged` puts the landings of a rig in the layout (`WithRigs`), and the chart closes the water below it.
- Its deck is a `Slab` with `rig` set to the industry, and it has two berths of 160 m, one on each side. The station belongs to nobody (company 0). Orders of every company may name it.
- **Shares:** a company gets its own part when it first comes: a `Station` with `part_of`. It has its own rating and its own waiting oil, so industries divide the oil between companies as they do between two stations. `Stations::PartFor(station, company)` finds it. It disappears when the company has no line there and nothing is left. Windows and lists should show the part, with the name of the rig.
- 90 people live there (`RIG_CREW`). They travel, and get visitors, when the other end is in a town.
- After two minutes at the landing a ship leaves, full or not, when a ship of another company waits.
- **Picture:** the parts of the site stand at the height of the deck, 14 m above the water. The legs, and the piles of both landings (`Berth::line`), are for the models. The landing for helicopters comes with the aircraft.

## Canals and locks

Canals are too narrow for the chart, so they are a second kind of way beside it (`fairway.h`, `narrows.cpp`). A voyage goes over open water and through canals, whichever is shortest. Test: `ship_canal`.

- **World:** `FollowWater` calls `Ships::SetCanals(net)` when a canal has changed, and `Ships::Loaded` gets the network. The locks are in `Scene::locks`. Without them ships pass locks without waiting for the water.
- Ask `Danger(next network)` before a canal is removed: a ship may be in it. `CutOff(chart, layout, &next)` names the ships that would lose their way.
- Only river boats fit: at most 6 m wide and 7.5 m high. The buying window should say so. Larger ships go around, or cannot get there.
- Boats keep 5.5 m to the right of the middle and pass each other without waiting. A lock, and a place where canals meet, takes one boat at a time.
- A boat enters a lock only when there is room for it behind it. Gates that stand close together are taken together, always in the same order, so that boats never block each other from both sides.
- Before a full canal boats wait at anchor and go in the order in which they came.
- **Picture:** `StatusOf` says "In a lock.", "Waits for its turn at a lock.", "Waits for its turn where canals meet." or "Waits at anchor before a full canal."

The same in the whole world: `fleet_test canal`.

Known: the first search for a long way over water takes about 10 ms, and up to 40 ms for 50 km on a large map. The result is kept. When land, a road or a bridge changes, `Sea::After` renews only what changed around it (`Sea::Make` looks at the whole map, 25 ms at 32 km).

## Depth, and making water deeper
`ShipsAt` tells for every ship on sale how much water it needs, how much there is at the docks of a station, and whether it fits. A shore where only the water is too shallow has a plan with its outline and the reason in numbers. `StationDraft::deepen` and `HarbourDraft::deepen` (decimetres) build and dig in one click for one price, and the command `Deepen` does it for docks and shipyards that stand. It digs the whole quay and 40 m before it, or further until the water is deep enough, at most 200 m (`DIG_FAR`). Of a river or a bay beyond that the player uses the tool for rivers. It is refused when no ship could leave then: on a small river, or where land lies in the water that must be deep (`LeadsAway`, `DIG_LAND`, `DIG_REACH`). The tools only offer a depth that the rules accept (`OfferDigging`, `DeepenFor`). Undo fills it again. Test: `place_test ships` and `deepen`.
