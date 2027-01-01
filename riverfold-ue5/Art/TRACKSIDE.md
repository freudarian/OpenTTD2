# Along the track

`include/rvart/line.h` draws signals, depots, level crossings, bridges, tunnels and overhead wires. All designs are our own. Everything is in metres, and multiply `scale` and `stretch` as for industries. Moving things always give the same pieces in the same order, so each keeps its instance.

## Signals

```cpp
out.clear();
rv::art::PoseSignal({Kind::Path, Look::Arms, clear, hanging}, frame, out);
```

- x of the frame points to the train that reads the signal, and z = 0 is the ground beside the track. The post stands `SIGNAL_BESIDE` = 2.6 m from the middle of the track. The next track must be at least 5.2 m away for a signal between them, or else use a gantry.
- A signal for both directions is two signals with their backs to each other, 2.4 m apart along the track, because of their ladders.
- `clear` goes from 0 (red) to 1 (green). Let it move in about .6 s. The arm goes up, the glasses turn with it, and the lamp changes at .5.

| `Kind` | Arms | Lights |
| --- | --- | --- |
| `Path` | Red with a white band | Nothing extra |
| `OneWay` | The same, with a blue arrow | Blue arrow |
| `Block` | Red with a notch | White square |
| `Entrance` | Yellow with a notch | Yellow square |
| `Exit` | Red with a white ring | Red square |
| `Combined` | An exit arm above an entrance arm | Orange square |

The plate below a light signal tells its kind by its shape and its colour: block a square, entrance a diamond, exit a narrow bar, combined the diamond above the bar.

`LightsOf` gives where the light is and its colour, for a glow at night. `BuildGantry(a, b)` makes a bridge over the tracks between the feet of its two legs. Signals on it are `hanging` and stand `GANTRY_HIGH` = 6.6 m above the higher foot. Its legs need 2.5 m from the middle of a track.

## Depots

`BuildDepot` makes a depot for 1 to 6 tracks, 6.5 m apart (`DEPOT_TRACK`), 24 m long unless you choose another length. x points out of the doors, x = 0 is the front wall, the first track lies at y = 0 and the others to its left. z = 0 is the height of the track, .15 m below the top of the rails. The game draws the track, also inside.

- Level the ground from x = -25 to 8, and from y = -4.5 to `(tracks - 1) * 6.5 + 10`. A water tower stands on the left, and a water crane at x = 6.5, y = -2.8.
- `PoseDoors(depot, frame, track, open, out)` gives the two leaves for one track. Open them in about 2 s before a train comes or goes. They need 2.1 m before the front.
- The board above each door is empty: write the name of the depot on it, at x = .1, z = 5.62, 2.7 m wide and .3 m high.
- Lamps and smoke are in `marks`.

## Level crossings

`BuildCrossing` gives posts, signs and planks between the rails, and `PoseCrossing(crossing, closed, time, out)` gives four arms and eight lamps.

- `road(s)` gives the road at a distance along it from the middle of the crossing, `angle` goes from the road to the track, and `tracks` holds where each track lies across them. Tracks next to each other share one crossing.
- The arms stop 2.2 m or more before the tracks, at all angles from 35 to 145 degrees. Together they close the whole road, 4.0 m to each side, and the pavements.
- `closed` goes from 0 to 1 in about 4 s. The lamps blink as soon as it is above .01, so wait at .02 for some seconds before the arms go down. `time` is in seconds.
- Planks lie .01 m above the road and .01 m below the top of the rails, when the road lies at `LEVEL_CROSSING`.

## Bridges

`BuildBridge` replaces the sides and pillars that the game draws now. Keep the deck of the road and the bed, sleepers and rails of the track, but leave out the plain walls, sides and undersides.

- `along(s)` gives the line at each distance: for a road the height of its surface, for a track its height as in the rules. `from` and `to` are where the bridge starts and ends. Pieces are short and stretched to fit, so they follow bends and slopes without gaps.
- `ground` gives the height of the land, so that pillars reach it. `free(s)` says whether a pillar may stand there: false above a road, a track or its free room.
- `style` has the same order as `rv::BridgeKind`, so cast one to the other. `Auto` takes arches of stone when the bridge is more than 4 m high, the bend and slope are gentle, and every pillar is free. Otherwise it takes iron beams, whose pillars move aside for what runs below, up to 9 m. `Stone` gives iron too when the bridge is too bent or short for arches. `stone` tells which it became, and `pillars` where they stand.
- Call it again when the line, the ground or something below changes. Nothing moves.
- A road bridge is 6.78 m to each side and a track bridge 2.62 m. Two tracks beside each other need 5.3 m between them, or else their walls overlap. Some kinds need more room: steel lattice 0.5 m more, timber up to 1 m, steel arch 1 m, hanging and cables 2 m, and tube 0.6 m.

| Kind | What it looks like | Pillars |
|---|---|---|
| Timber | Frames of beams that stand on each other, with plank floor | Every 8 m |
| Stone | Arches | Every 12 m |
| Iron | Beams with rivets below the edge | Every 20 m |
| Steel | Red lattice sides 7.5 m high, traffic goes through | Every 40 m |
| Concrete | Slim hollow beam, white rail | Every 25 m |
| SteelArch | Blue arches above the deck with hangers | One arch for each 120 m |
| Hanging | Red towers and hanging cables, blocks of stone at the ends | Two towers, or one for each 400 m |
| Cables | White towers with a fan of straight cables. In a bend the towers stand closer and are lower | One tower for each 250 m |
| Tube | White hoops with glass, lines of light on the floor | Every 60 m |

- `roof` is true for steel lattice and tube: they hold the overhead wire, so give that to `WireArt::roof`.
- Lamps on road bridges are in `marks`.

## Tunnels

`BuildTunnel` gives a mouth of stone at each end, walls that hold the hill beside the cutting, and the inside for 48 m behind each mouth.

- `along`, `from` and `to` are as for a bridge: the tunnel starts where the rules' part `2` starts. Set `first` or `last` to false when the tunnel goes on in the next edge.
- `kind` is `Track`, `Road` or `Double`. `Double` is one tunnel for two tracks 4.5 to 6.5 m apart: `along` is the line in the middle between them, and `between` their distance. Its mouth is 8.5 m to each side and 9.7 m high, and the hole 5.5 m to each side and 7.6 m high. Use it when both tracks go into the hill at nearly the same place, and give each track its own wire.
- The land needs a hole between the mouth and the place where the hill is above the inside: 3 m to each side and 7.2 m high for a track, 7.3 m and 7 m for a road. Its steep face must stay behind the wall, which is 1.2 m thick, 5.9 m to each side and 9.3 m high for a track, and 10.4 m and 9.1 m for a road.
- The side walls come 9.6 m out of the hill and spread 3 m. Tracks and roads with separate mouths need these walls to stay apart: 13 m between two tracks.
- Lamps are in `marks`. Hide trains and cars deeper than 48 m from both mouths.

## Overhead wire

`BuildWires` gives masts and wires for a track with `Rail::Electric`.

- Masts stand 2.95 m from the middle, up to 48 m apart, and closer in bends, so that the wire is never more than 0.55 m beside the middle of the track. They are on the right, or with `side` = 1 on the left. For two tracks, put them on the outer sides.
- `free` tells where a mast can stand: return false on roads, crossings, switches, and within 1.5 m of a signal. Between platforms, choose the side without one.
- `roof` is true in tunnels and on lattice and tube bridges. The wire hangs from above there.
- Wires start and end above the middle of the track, so the next edge goes on without a gap. The wire is 5.45 m above the track.
- `Wire_Span` is stretched up to 48 times along y. Keep it out of ray tracing shadows if thin shadows flicker.

## Look at it

`rvart_export bridge.bin -8 7` gives two bridges, `-9` a depot, all signals and a level crossing, `-11` and `-12` the other kinds of bridges, and `-20` two tunnels with an overhead wire.

## Improved on 2026-12-30

Bridges of concrete have a band of tiles, struts at tall pillars (at most 5.6 m below the deck and 4.6 m from the pillar) and flowers along a road. Bridges with cables have ropes from orange to gold, beams of another colour, and lamps along a road.
