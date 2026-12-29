# Bridges that open for ships

`include/rvart/leaf.h` draws a part of a bridge that opens (`rv::Leaf`, see `Docs/opening-bridges.md`): the part itself, its two piers, the house of the bridge keeper, barriers, and lamps for the road and for ships. All designs are our own. Run `RvMakeAssets` again: 21 pieces are new, all at the end. `leaf.cpp` runs in the game, and `leaf_models.cpp` only makes the meshes.

## Use

```cpp
LeafArt art;
art.road = edge.kind == Kind::Road; art.style = style; art.along = line; // The same as for BridgeArt.
art.s = leaf.s; art.half = leaf.half;
art.asphalt = spec.half; art.side = spec.side; art.kerb = spec.kerb;     // rv::RoadSpec. Only for a road.
art.water = water; art.ground = ground;

bridge.half = art.Side();                      // Roads differ in width.
bridge.gaps.push_back({leaf.s, leaf.half});    // BuildBridge leaves room for the piers too.

WorksLook still = BuildLeaf(art);              // Once.
PoseLeaf(art, Up(id), closed, seconds, out);   // While it moves.
```

- Leave the road, its lines, rails, ballast, sleepers and wires out from `s - half` to `s + half`. The part that opens brings its own, at the same height. Everything else goes on as on any bridge, also over the piers.
- `BridgeArt::half` is new and also good for bridges that never open: before, each road got a bridge as wide as that of a town street. Give it `RoadSpec::half + side + .38`.
- `PoseLeaf` always gives the same pieces in the same order. Call it again only while `Up` or the barriers change, and twice a second while the barriers are shut, because the red lamps blink.
- `closed` is yours to move: from 0 to 1 in 2 s after `Shut(id)` becomes true, and back. `Up` moves softly at both ends by itself.
- Up to 30 m (`LEAF_SINGLE`) it is one piece, which turns around the end at `s - half`. Longer ones are two halves.
- Lamps for ships are green only when it is quite open. Each pier has one to each side along the water.

## Lines, trams and tracks

- `dashes` and `lines` are places of white lines across the road. A street has `dashes = {0}`. An avenue looks right with `lines = {-.12, .12}` and `dashes = {-3.5, 3.5}`, and a one-way highway with `dashes = {0}`. A path has none.
- `rails`: the middle of each lane with tram rails, as in `TramPostArt::tracks`.
- `way`: `Beam` and `Glide` for monorail and maglev. `PaveWay` then stops at both ends of the gap, and starts again behind it. Keep the track level there.
- A wire can't go over it: end `BuildWires` and `HangTramWire` at the gap, and start again behind it. Real bridges have the same gap.

## Beside it

- The house needs 5 m beside the bridge (`LEAF_ROOM`), to the right of the line, and the other side 1.3 m. Where a second track lies closer than that, set `left` or `right` to false. The house then moves to the free side, and with none there is no house.
- `marks` has the lamp in the house, the one at its door, and the lanterns of the piers.

## Look at it

`rvart_export leaf.bin -1200` is a closed bridge for a street and one for a track. `-1201` shows them half open and `-1202` open, `-1203` an avenue with trams and a footpath, and `-1204` a country road, a monorail and a maglev.
