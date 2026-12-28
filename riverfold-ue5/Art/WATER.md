# Canals, locks and aqueducts

`include/rvart/canal.h`. The rules say where they are and how high the water stands. The game draws the water. Everything here is written new for Riverfold.

## Canals

`BuildCanal(CanalArt)` for each stretch between locks, aqueducts and natural water. `along` gives the middle **at the height of the water**.

- 20 m of water, and the ground on both sides .6 m above it, flat up to 14 m from the middle. The stones start at 10 m and the path ends at 13.4 m.
- Runs of new and old stones, steps to the water, posts, lilies, reeds, ducks, benches and milestones come from `seed`. Take the seed from the place of the first point.
- `busy`: 0 far from everything, 1 in a town. Lamps come above .4.
- `ground`: gives trees at 15 to 19 m. Leave it out where something is built beside the canal.
- Nothing stands within 6 m of the middle.
- The wall goes 1.4 m below the water. Below that is the ground of the map, 4 m deep.

## Locks

`BuildLock(LockArt)` once, and `PoseLock(lock, lower, upper, out)` for the gates, 0 closed to 1 open. It is always the same number of pieces in the same order. `before` and `after` may go up or down.

- 110 m long, 12 m wide between the gates, straight.
- The model brings the walls, the floor, the step below the upper gate, stairs, and the wall that holds the land at the lower end. **The game makes a hole in the land**: 6.7 m to each side up to 52 m from the middle, and then wider, to 10 m at 55 m. The paving hides the edge up to 9 m.
- `LockWater(lock, level)` gives eight flat parts of water: the first two are the chamber at `level`, the others stand still. They end at the closed gates.
- `lower` is always the gate at the lower water, whichever way the lock goes.
- The mast at each end shows green when its gate is open.

## Aqueducts

`BuildAqueduct(AqueductArt)` from edge to edge of the valley. Stone in arches of 16 m, iron in arches of 20 m, a steel lattice of 40 m, and concrete of 25 m.

- Water 20 m wide and 4 m deep, 23 m over all, 5 m from the water to the lowest beam. The arches of stone and iron need 6 m more in their corners.
- **The land below the trough must stay lower than 4.5 m below the water** between `from` and `to`, 12 m to each side, or it shows in the water.
- `free` says where a pillar can stand. One that is in the way moves, and the arches beside it are left out.

## Looking at them

`rvart_export canal.bin -500`: a canal with a lock. `-501` to `-504`: the four aqueducts.
