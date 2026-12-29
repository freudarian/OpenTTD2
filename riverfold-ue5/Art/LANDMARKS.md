# Lighthouses and transmitters

`include/rvart/landmark.h` draws `rv::Landmark` (see `Docs/maps.md`). All designs are our own. Run `RvMakeAssets` again: 22 pieces and `Light_Beam` are new. `landmark.cpp` runs in the game, and `landmark_models.cpp` only makes the meshes.

## Use

```cpp
LandmarkArt art;
art.kind = ...; art.land = ...;                  // The same order as in the rules. land is the climate.
art.frame.o = {p.x, p.y, land.Height(p)};        // Then art.frame = art.frame.Turned(landmark.turn).
art.seed = landmark.seed;

WorksLook still = BuildLandmark(art);            // Once. `moving` has the flag, as for industries.
PoseLandmark(art, landmark.Beam(seconds), light, out);
```

- `PoseLandmark` always gives the same pieces in the same order: three for a lighthouse, the lens and its two beams, and six for a transmitter, the red lamps. Call it each frame for a lighthouse that is near, and only when the lamps change for a transmitter.
- `light` is how bright the lamp itself looks, 0 to 1. For a transmitter it is `Landmark::Light`. For a lighthouse it is 1 while the lamp burns, because you see it from all sides; `Landmark::Light(towards, seconds)` is only for how it shines on something.
- `LightsOf` gives the places for real lights: the middle of the lens (21 m high), or the top of the mast and 48 m. The beams start there, along `Beam` and opposite to it, level.
- `marks` has the lamps at the doors.
- Everything stands within 9 m, from the ground at `frame.o.z`; walls, posts and feet go .3 to 1 m into it. The way to the door along x is free. Tests check both, for all climates.

## The lens and the beams at night

- The lamp in `LIGHT_LENS` has a glowing surface now (U = -1) and no tint. It follows `Lamps` in `M_Art`, like all other lamps.
- `LIGHT_BEAM` is one smooth cone of 90 m along x, without ends. **It needs a material of its own, `M_Beam`**, because `M_Art` has no transparency: there it would be a solid bar. Give it that material by its name in `MakePieces`, and switch Nanite off for it, as for `M_Smoke`. Don't place it before that. It casts no shadow.
- `M_Beam` is unlit and additive, with one side, and writes no depth. Light that is added needs no sorting. Its colour is that of the corners, which fades to black at the far end:

```hlsl
// Emissive. RGB: the vertex colour; N: PixelNormalWS; V: CameraVectorWS; Lamps: as in M_Art.
return RGB * RGB * pow(saturate(dot(N, V)), 2.5) * Lamps * BeamGlow;
```

  The power makes the edges soft. Start with a `BeamGlow` of a quarter of `LampGlow`, and look at it: this was only tried in Blender. If the ends show where a beam goes through a hill, multiply with a `DepthFade` of 200.
- Without `light` the beams are so small that they lie in the lens. With light between 0 and 1 they are shorter.

## Looks

- A lighthouse is white, has coloured bands, is of brick with corners of pale stone, or has a foot of rough stone. The colour is red, blue or green, and brighter in the toy world, where all have bands. The keeper's house is to the left or the right.
- Plants follow the climate: hazels with snow, cacti, bushes and flowers.
- A transmitter is eight times the same part, each .8 of the size of the one below, in red and white. `MAST_PART` is used for all of them.
- The lamp room has no panes, only thin bars. So nothing lies before the lens, and the beam needs no exception for glass.

## Look at it

`rvart_export l.bin -1300` shows the four lighthouses, `-1301` one from close by and `-1302` a transmitter.
