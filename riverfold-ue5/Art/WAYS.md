# Monorail and maglev

`include/rvart/way.h` draws the beam of a monorail (`Way::Beam`) and the guideway of a maglev (`Way::Glide`). The 22 vehicles are in `train.h`: `Car` goes on in the order of `rv::TrainModels()`, 28 to 49, so cast the number. All designs are our own, and everything is in metres. Run `RvMakeAssets` again: 39 pieces are new, all at the end.

`along(s)` is the line at the height of the rules, as for bridges: x forward, y to the left, z up. The place where vehicles have z = 0 is `RAIL_HIGH` = .15 m above it, as for rails. The beam reaches .40 m above that place, and the guideway lies level with it. Trains take the same room as others: 3.0 m wide, and they fit beside platforms, in depots and in tunnels.

## Plain track

For each edge, and each part of it that is no switch, crossing or road:

```cpp
WayArt art;
art.way = Way::Beam; art.along = line; art.from = a; art.to = b;
art.lean = [=](double s) { return LeanAt(way, bend, level, s); };
art.bed = [=](double s) { return WayBed::Ground; }; // Or Bridge or Tunnel.
PaveWay(art, mesh);      // Part of the mesh of the edge, like the rails now.
Take(DressWay(art));     // Pieces: feet, joints and coils.
```

- Keep the bank of stones, also on bridges and in tunnels. Leave out rails, sleepers, masts and wires.
- At an open end: `AddWayEnd(way, frame, out)`, with x to where the track would go on.
- `BuildBridge` and `BuildTunnel` stay as they are.

## Leaning

- `bend(s)` is 1 / radius, more than 0 to the left. It is also asked up to 35 m before and behind a place, so go on into the next edge.
- `level(s)` is the distance to the nearest place that must be level: a platform, the whole of a switch (`SwitchReach`), a crossing, a road, a depot or an end. The lean goes to 0 over 40 m. A beam leans at most 8 degrees and a guideway 16.
- Trains must lean with the track: `PoseCar(car, OnWay(way, along(s + pivot), lean(s + pivot)), OnWay(way, along(s - pivot), lean(s - pivot)), travelled, out)`. `OnWay` also adds `RAIL_HIGH`, and lifts a leaning guideway a little, so that its lower edge stays above the stones.

## Switches

A switch is all legs that leave a node on the same side: two or three. Between the node and `SwitchReach` there is no plain track.

- `PaveSwitch` once for the mesh, and `PoseSwitch(art, reach, from, to, t, out)` for what moves. `t` goes from 0 to 1 in 2 s, before a train comes.
- Beam: the whole beam bends from one leg to the other on rollers. A train that comes from a leg needs the beam there too.
- Guideway: nothing moves. Lamps in the middle light up along the leg `to`.

## Two tracks that cross

Leave out `CrossReach` to both sides of the middle, of both tracks. `PaveCross` once, and `PoseCross(art, turn, out)`: of two beams, the one that a train needs comes up out of the ground and the other goes down. `turn` is 0 for the first track and 1 for the second, in 1.5 s. A guideway needs nothing that moves.

Start a switch or a crossing as soon as a train has claimed the track over it. See `Docs/trains.md`, "Monorail and maglev".

## Roads, depots and platforms

- `CrossingArt::way`: leave out `RoadReach` of the plain beam to both sides of the road. `PoseCrossing` then also gives the beams, after the arms and lamps. They lie in the road while it is open, and come up in the last half of the time in which the arms go down. So a train may only come when `closed` is 1. Arms and beams together may take at most 4 s, because a train that starts close by is there that soon. A guideway goes through the road without a gap.
- `DepotArt::way`: a light hall with a floor and a power house, without smoke, water tower and crane. The track goes in as before.
- Platforms need no other edge or floor.

## Vehicles

`PoseCar` works as for all others, with wheels that turn for monorail and magnets for maglev. `Damselfly` and `Whisper` are pairs like `Breeze`: the second one is `turned`. `BeamHopper` shows its load, and `BeamFlat` and `GlideFlat` use `look`. The other goods wagons are closed. There is no `Smoke` in the marks.

## Look at it

`rvart_export way.bin -1100 7` gives a beam and `-1101` a guideway with a bridge, a switch and a crossing, `-1102` and `-1103` a depot and a road, and `-1104` and `-1105` that road while it is open. `-407` to `-409` are the monorail vehicles, and `-410` to `-412` the maglev ones.
