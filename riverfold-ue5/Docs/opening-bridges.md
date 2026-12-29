# Bridges that open for ships

After description 14: roads and tracks cross water high enough for ships, or on a bridge that opens. Code: `Sim/include/rv/leaf.h`, `src/leaf.cpp`; planning in `src/network.cpp` (`FindLeaves`); ships ask in `Ships::Leaves` (`src/narrows.cpp`). Numbers with their reasons: `tuning.h`, `LEAF_...`. Test: `bridge_test`, and a boat in a canal in `fleet_test canal`.

## Drawing one

`Draft::opens` with a road, tram track or track. Then the bridge may be low, and `Plan::leaves` holds the parts that open:

- One over each canal, from bank to bank, 26 m or more. None where the bridge is high enough for every boat anyway.
- One over the deepest part of each river or bay below it, up to 70 m long. So the widest ships pass too.
- Such a part needs straight bridge below it and beside it, and 110 m to docks and shipyards, where ships wait. Not at a lock.
- Only bridges of timber, stone, girders, lattice and beams can open (`CanOpen`). An arch, cables or a tube hold a bridge from end to end.
- 120,000 for the machines and 4,000 for each metre that opens.

Without `opens` everything is as before. It is saved in `Edge::leaves` (`id`, `s` its middle, `half` its length, `room` metres of air below it when it is closed). The number stays the same when the road is divided. Nothing can join the road there, and the bridge cannot be cut there.

## At work

A bridge without ships is closed and takes no time. `World::Openings()` holds those at work, saved and part of the fingerprint.

1. A ship that is too high asks some time before it comes, so that it seldom has to slow down. Ships that fit below the closed bridge do not ask.
2. Barriers go down for the road, and trains can claim no track over it. Whoever is on it, or cannot stop any more, or has claimed the track, goes first.
3. Three seconds later, when it is empty, it goes up in eight seconds. Ships pass, also several one after the other, and in both directions.
4. It stays up at most a minute, and as long as a ship is below it. Then it comes down, and ships must wait for at least half a minute.

Choices: a train keeps what it has claimed, so without signals near the bridge ships wait longer. Good players put a signal before it. A train that waits there does not turn around by itself, and cannot be sent past the red signal. People who walk to a station take no notice of it.

## For the picture

- `World::Openings().Sites()`: for each part its middle `p` (height of the road), the direction `along`, `half` and `side` (half the width of the bridge).
- `Openings().Up(id)`: 0 closed, 1 quite open. A part of more than about 30 m looks best as two halves that each turn around their own end; a shorter one as one piece. Quite open is about 75 degrees.
- `Openings().Shut(id)`: barriers down and lamps red, 4 m before each end (`LEAF_BARRIER`). `Street::gates` has them too, with `leaf` set.
- The usual bridge must leave a gap from `s - half` to `s + half`, with a strong pier at each end, and no pillars between them. The preview has `Plan::leaves` with places along `Plan::line`.
- Ships: "Waits for a bridge to open." in `StatusOf`, when the scene holds `leaves`. Trains: "Waiting for a bridge that is open for a ship."
