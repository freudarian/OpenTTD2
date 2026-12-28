# Canals and locks

The part of gameplay file 14 about canals. Code: `Sim/include/rv/network.h` (`Kind::Canal`, `Lock`, `CanalLevels`), `src/canal.cpp` (levels, locks), `src/network.cpp` (planning), `include/rv/canal.h` (locks at work), `Terrain::Dig` and `Drain`. Tests: `canal_test`. Ships: Docs/ships.md.

## What a canal is

An `Edge` with `Kind::Canal`, drawn with `Build` like a road: with preview, snapping, undo, owner and removal. `Remove` and `Clear` (with `canals`) fill the ditch again.

- 20 m of water, 4 m deep, bends from 120 m (`CANAL_HALF`, `CANAL_DEPTH`, `RulesOf(Kind::Canal)`). The ground beside it is flat, 0.6 m above the water, up to 14 m from its middle.
- `Edge::z` is the height of the **water**, not of the ground. It is level between locks, and changes at once at the upper gate.
- `Edge::bridge` says where it lies: `Bed::Ground`, `Bed::Bridge` (an aqueduct), or `Bed::Water`: in a river, lake or sea that is there already. There it is only made deep enough, and nothing is built.
- Canals meet at nodes, at the same height. A canal that crosses another one makes a node, unless that one is an aqueduct there.
- Its ends may lie in natural water of at least 2 m deep. Then its level is that of the water. On land the level at a free end is a little below the ground, at most 4 m lower. `a_up` and `b_up` change that.

## Levels and locks

`CanalLevels` looks at a place each 10 m and at a level each 0.5 m, and finds the cheapest way from one end to the other: earth, aqueducts and locks together. The preview shows the result in `Plan::locks` and `Plan::line`. A preview takes 2 to 5 ms for 1.5 km.

- A lock rises at most 6 m. It needs 110 m of straight canal, and 40 m of water before and after it, where ships wait. So two locks have at least 80 m between them.
- `Lock`: `s` its middle, `a` and `b` the water before and after it, seen along the edge, `id` for `World::Sluices()`. The number stays the same when the canal is divided.
- The chamber is 90 m long between the gates and 12 m wide. The ground beside the whole lock is as high as the upper bank, and slopes down 1 : 3 beyond the lower end.
- Prices: 1,500 for each metre, earth as everywhere, 450,000 for a lock and 60,000 for each metre that it rises, aqueducts about three times as much as a bridge for an avenue. Upkeep: `CANAL_MONTH`. Everybody may use and join a canal.

## Other things in the way

- **A new road or track over a canal** gets a bridge by itself, 8 m above the water. When there is no room for the climb the player reads why.
- **A new canal** goes under a bridge that is high enough, or over a road on an aqueduct (raise its ends for that). It does not move roads.
- An aqueduct needs `TROUGH`, 5 m, from its water to its lowest beam. Only stone, iron, steel lattice and concrete can carry it.

## Water in the land

`LandTile::water` is the level of water that did not come from the map. `Terrain::Water()` looks there first, so houses, trees, prices and bridges all see it. It is saved, and part of the fingerprint. `BY_MAP` means: as the map says.

## Locks at work

A lock without ships has low water and closed gates, and takes no time. A ship calls `World::UseLock(lock, ship, upper, what)` **in every step** near a lock:

| `what` | When | Yes means |
|---|---|---|
| `Wait` | It lies before the gate | Sail in |
| `Enter` | It sails in | The gate is open |
| `Inside` | It lies still between the gates | Sail out |
| `Leave` | It sails out | The gate is open |

`upper`: the ship came from the side of the high water. It stays the same all the way. After it is out it says nothing more, and five seconds later (`FORGET`) somebody else has the turn. One ship at a time. Who lies where the water stands goes first, until somebody has waited for a minute. A canal with a ship in one of its locks cannot be removed.

## For the picture (game thread)

- Water: a strip along the edge, `CANAL_HALF` wide on each side, at `z`. In a lock `LOCK_HALF`, at `Sluices().Water(lock)`.
- Gates: `Sluices().Find(lock.id)`: `lower_gate` and `upper_gate` from 0 to `Locks::GATE_TICKS`. Null: closed, with low water.
- The walls, the floor and the step below the upper gate are models. The land there has steep sides.
- Previews: `Plan::state` 4 means: in water that is there already.
