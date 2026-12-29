# Canals, ships and docks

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
- The model brings the walls, the floor, the step below the upper gate, and longer walls with broad steps at the lower end, where the land comes down 1 m in 3. **The game makes a hole in the land**: 6.7 m to each side up to 52 m from the middle, and then wider, to 10 m at 55 m. The paving hides the edge up to 9 m.
- `BuildCanal` goes on at `LockReach(lock, after)` metres from the middle: 55 at the high end, and at the low end up to 19 m more, until the land is down.
- **The land** (rules): as high as the upper bank along the whole lock. It may only be dug away up to 6.5 m from the middle until 52 m along, then wider, to 10.5 m at 55 m. Beside the steps the ditch is 11.5 m to each side, so that no land comes through the walls. The paving there covers 10 to 13.4 m.
- `LockWater(lock, level)` gives eight flat parts of water: the first two are the chamber at `level`, the others stand still. They end at the closed gates.
- `lower` is always the gate at the lower water, whichever way the lock goes.
- The mast at each end shows green when its gate is open.

## Aqueducts

`BuildAqueduct(AqueductArt)` from edge to edge of the valley. Stone in arches of 16 m, iron in arches of 20 m, a steel lattice of 40 m, and concrete of 25 m.

- Water 20 m wide and 4 m deep, 23 m over all, 5 m from the water to the lowest beam. The arches of stone and iron need 6 m more in their corners.
- **The land below the trough must stay lower than 4.5 m below the water** between `from` and `to`, 12 m to each side, or it shows in the water.
- `free` says where a pillar can stand. One that is in the way moves, and the arches beside it are left out.

## Ships

`include/rvart/ship.h`. `Boat` has the order of `rv::ShipModels()`, so its number can be cast. The names and sizes are the same as in the rules.

- `PoseBoat(BoatArt, frame, out)`: the origin is the middle of the ship at the water, x to the bow. Always the same number of pieces for the same kind of goods; -1 is not there now.
- `look`, `goods` and `fill` show what lies in the holds of cargo ships. Holds fill from the stern on the smaller ships and on the largest one, and from the bow on the Narwhal. Goods that travel closed in lie below hatch covers.
- `travelled` turns the paddles of the Puffin. `time` turns the radar, and the propellers of the Skimmer. With `running` off, the Skimmer sinks on its skirt.
- `cranes`: seconds since the Narwhal began to load. Its cranes swing over the quay at `side`, 1 left and -1 right. They have a hook; the goods between ship and quay are not drawn.
- `MarksOf(boat)`: smoke, lamps (white on the mast, red left, green right), light behind the windows, and where the waves of the bow begin.
- A ship doesn't move with the waves by itself. A slow roll of about one degree on the frame looks good.

## Docks, shipyards and buoys

`include/rvart/harbour.h`.

- `BuildDock(DockArt, frame)`: the origin is the middle of the side where ships lie, at the height of the deck, x to the water. `size` 1 to 3 as in the rules, `deep` is the whole way from the land side to the ships, and `shore` the part of it on land. The deck and its piles stretch to any size. The way in the middle stays free from the land to the quay.
- `PoseDockCranes(dock, frame, work, out)`: only size 3 has cranes. At rest (`work` 0) their arms lie along the quay. Give the seconds since loading began while a ship lies there.
- `PoseGangway(quay, ship, out)`: from the quay to the door of a ferry.
- `BuildShipyard(ShipyardArt, frame)`: the origin is the middle of the front of its hall at the shore. `slip` is the distance to the gate, 32 to 134 m. **The ground in front of the hall slopes down by 16 cm for each metre** between the piers; the slipway lies on it.
- `PoseBuoy(frame, time, out)`: it sways by itself.

## Looking at them

`rvart_export canal.bin -500`: a canal with a lock. `-501` to `-504`: the four aqueducts. `-600` to `-605`: the ships. `-700` to `-702`: the docks. `-703`: a shipyard and a buoy.
