# Lighthouses and transmitters

`include/rvart/landmark.h` draws `rv::Landmark` (see `Docs/maps.md`). All designs are our own. Run `RvMakeAssets` again: 22 pieces are new, all at the end. `landmark.cpp` runs in the game, and `landmark_models.cpp` only makes the meshes.

## Use

```cpp
LandmarkArt art;
art.kind = ...; art.land = ...;                  // The same order as in the rules. land is the climate.
art.frame.o = {p.x, p.y, land.Height(p)};        // Then art.frame = art.frame.Turned(landmark.turn).
art.seed = landmark.seed;

WorksLook still = BuildLandmark(art);            // Once. `moving` has the flag, as for industries.
PoseLandmark(art, landmark.Beam(seconds), light, out);
```

- `PoseLandmark` always gives the same pieces in the same order: one for a lighthouse, the lens with its two beams, and six for a transmitter, the red lamps. Call it each frame for a lighthouse that is near, and only when the lamps change for a transmitter.
- `light` is how bright the lamp itself looks, 0 to 1. For a transmitter it is `Landmark::Light`. For a lighthouse it is 1 while the lamp burns, because you see it from all sides; `Landmark::Light(towards, seconds)` is only for how it shines on something.
- `LightsOf` gives the places for real lights: the middle of the lens (21 m high), or the top of the mast and 48 m. The beams start there, along `Beam` and opposite to it, level.
- `marks` has the lamps at the doors.
- Everything stands within 9 m, from the ground at `frame.o.z`; walls, posts and feet go .3 to 1 m into it. The way to the door along x is free. Tests check both, for all climates.

## Looks

- A lighthouse is white, has coloured bands, is of brick with corners of pale stone, or has a foot of rough stone. The colour is red, blue or green, and brighter in the toy world, where all have bands. The keeper's house is to the left or the right.
- Plants follow the climate: hazels with snow, cacti, bushes and flowers.
- A transmitter is eight times the same part, each .8 of the size of the one below, in red and white. `MAST_PART` is used for all of them.
- The lamp room has no panes, only thin bars. So nothing lies before the lens, and the beam needs no exception for glass.

## Look at it

`rvart_export l.bin -1300` shows the four lighthouses, `-1301` one from close by and `-1302` a transmitter.
