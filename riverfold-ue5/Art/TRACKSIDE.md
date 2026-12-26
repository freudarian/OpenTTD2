# Along the track

`include/rvart/line.h` draws signals, depots, level crossings and bridges. All designs are our own. Everything is in metres, and multiply `scale` and `stretch` as for industries. Moving things always give the same pieces in the same order, so each keeps its instance.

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
- `Best` takes arches of stone when the bridge is more than 4 m high, the bend and slope are gentle, and every pillar is free. Otherwise it takes a steel bridge, whose pillars move aside for what runs below, up to 9 m. `Stone` and `Steel` choose one, but a bridge that is too bent or short for arches gets steel. `stone` tells which it became, and `pillars` where they stand.
- Call it again when the line, the ground or something below changes. Nothing moves.
- A road bridge is 6.78 m to each side and a track bridge 2.62 m. Two tracks beside each other need 5.3 m between them, or else their walls overlap.
- Lamps on road bridges are in `marks`.

## Look at it

`rvart_export bridge.bin -8 7` gives two bridges, and `-9` a depot, all signals and a level crossing.
