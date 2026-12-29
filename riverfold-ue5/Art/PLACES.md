# Signs, roundabouts, second entrances, halls, trails and sparks

`rvart/place.h` and `rvart/puff.h`. Run `RvMakeAssets` again: 23 pieces are new (1003 in all), from `Sign_Give_Way` to `Glow_Green`. All designs are our own. `place.cpp` and `puff.cpp` run in the game, `place_models.cpp` only makes the meshes. `rvart_export x.bin -1900` to `-1907` shows them.

## Signs

- **A player's sign** (`rv::Sign`): `PutWordSign(place, yaw, colour)`. Its empty face is 2.3 x 0.7 m on both sides, with its middle 1.6 m high and 0.065 m from the middle of the board. Write `Sign::text` there, in two lines from about 22 letters on. Turn it to the camera when it is put up, or keep a yaw from its number. Don't show signs with `own` to others.
- **Road signs:** `PutRoadSign(sign, edge, kerb, left_hand)`. `edge` is the frame of the traffic lights. Place them from the network, there is no rule behind them: `GiveWay` on the smaller roads of a crossing without lights and at each way into a roundabout, `First` on the larger road when a player chose `Rule::Priority`, `Ring` 14 m before a roundabout, `OneWay` and `NoEntry` at the two ends of a one-way road, and none on the ring itself. Leave them out where houses or stops are closer than 2 m. The white line is `PaintWait` in `roadside.h`.
- **Bought land** (`BuyLand`): `BuildLandPosts(squares, 16, origin, colour, ground)` gives posts along the border only. `squares` are x and y of `rv::Lands`, and `origin` the corner of square 0, 0: `MiddleOf` minus 8 m. Build it for each part of the map, but give it all squares that touch that part.
- **A closed track:** `PutClosedBoard(frame)` at both ends of the closed piece.

## Tolls (`Edge::toll`)

`BuildToll` once for each direction, in the middle of a road between two crossings, and `PoseTollArm(toll, open, out)`. Open it in half a second when a vehicle comes within 15 m, and close it 1 second after it has passed. The traffic does not stop for it, so it must be open in time. Not on bridges.

## Roundabouts (`OnRing`)

- `RingArt::inner` is the radius of the ring minus `RoadSpec::half`; `arms` are the directions of the roads that come in. `PaveRingIsland` is one mesh for each roundabout, `BuildRingIsland` the pieces. Take the seed from the place, so that it stays the same after a save.
- In the middle stands a fountain, a statue or the wheel of an old locomotive, with flowers. Trees and lamps come with the size, and never stand before the boards with arrows.
- Put the land below at least 0.3 m under the road there, so that no grass of the land comes through.

## A second entrance (`Slab::door`)

```cpp
AddDoorStairs(site, slab.door);                     // Before BuildPlatform: it leaves room and places the stairs.
WorksLook look = BuildDoor(site, slab.door, slab.door_way, height);
```

The stairs end exactly at `door`, a bridge goes over the tracks, and a tower of 4.2 x 4.2 m stands at `DoorAt()`. It takes the height of the land there. `door_way` is to the left as in the rules, and `PlatformSite` has x to the right: `BuildDoor` turns that around. With wires over the tracks its deck is 6.4 m above the rails, like the footbridge. The stairs may meet those of a footbridge on a very short platform. The clock on the tower always shows ten past ten.

## A hall over a yard (`Slab::cover`)

`HallArt` takes `HallOver(...)` as it is: `frame.o = p`, `frame.x = front`, and length, depth and height. Set `BayYardArt::hall`, so that the small roofs are left out. It works for buses, trucks and trams. The columns stand on the places of the rules. The wires of trams go below the beams.

## Trails, smoke and sparks

These are soft balls (`Puff`) for the material and the mesh that the game has for smoke: place `SM_Puff` with x along `way`, scaled by `size`, and give `colour` and `thick` as its four numbers. The functions keep nothing: the same moment gives the same picture, also after a pause. They can fill the same list as the game's own puffs, before it is sorted.

- `path(ago)` says where the source was. Keep the last places of each vehicle near the camera, one each 0.25 s, and take a straight line between them. `at - speed * ago` is good enough for a ship.
- **Trails:** when `LeavesTrail(plane, metres above the land)`, call `PoseTrail` for each mark `Engine`. `began` and `ended` make it start and stop softly. One aircraft with two engines has about 100 balls, so do it for the nearest 10.
- **Smoke:** `PoseSmoke` with the marks `Smoke` of trains, ships and road vehicles. `work` is about 1 when they pull away or climb, .3 at an even speed and 0 when they stand. `ShipCoal` for the steamers Otter and Puffin, `ShipDiesel` for the others, `Trouble` for a breakdown. Steam from the cylinders is `Steam`, for 2 seconds when a train leaves.
- **Sparks:** at the marks `Spark` with strength .3, at the wheels of a train that brakes hard .6, and 1 for the first second of a crash.
- **Lamps of aircraft:** `PosePlaneLamps` gives small lamps that also show by day: red left, green right, white at the tail, a red one that blinks, and a strong one while landing. They keep the same number of pieces.
- **Headlight beams** need no new piece: `LIGHT_BEAM` with `M_Beam` ([LANDMARKS.md](LANDMARKS.md)), at each mark `Front`, tipped down by 0.04, with a stretch of {.25, .35, .35} for a car, {.45, .5, .5} for a train and {.6, .6, .6} for an aircraft that lands. Only when it is dark. That belongs to the night lights at the end.
