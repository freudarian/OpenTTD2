# Light at night

Files: `include/rvart/night.h`, `src/night.cpp`. Three pieces: `LIGHT_POOL`, `LIGHT_AHEAD` and `HEAD_BEAM`. Pictures: project files `riverfold-art/unreal-night/`. Nothing here was tried in Unreal yet. The pictures use the same sums as the material below, laid over a picture of the models by moonlight, so the shape, colour and strength of the light are those of `M_Pool`; the real lights of the engine are not in them.

## What the game misses now

Read in `9ycqxj` at dd8b7dd1:

1. **Signals are dark and red lamps are white.** The lens of a signal is a lamp with paint of its own (`SIGNAL_LENS`, `SIGNAL_LAMP`, `ROAD_LENS`, `MAST_LAMP`, `GLIDE_STUD`). `RvMakeAssets` and `RvHomes.cpp:753` see the paint first, so it doesn't glow. All other lamps glow in one warm white, also the red tail lamps of cars, the lamps on wings, those along a runway, `GLOW_RED` and `GLOW_GREEN`. This matters most, see "Changes in M_Art".
2. **Only four pieces light the ground.** `FBuilder::Add` knows the street lamp, platform lamp, parapet lamp and wall lamp, and `AddWorks` leaves the lamp marks out. `LampsOf` finds all of them: about 60 kinds of pieces, and marks where there is no piece.
3. **Beyond the 24 nearest lamps the ground is dark.** `PlanNight` gives the others a pool.
4. **Vehicles have no light ahead.** `LightCar`, `LightRoad`, `LightBoat` and `LightPlane`.
5. **Windows of trains, ships and buses go dark when the town goes to bed.** `LitAllNight(piece)`.

Industries got new lamps beside heaps, winding towers, tanks and cranes. They come with `BuildWorks`, there is nothing to do.

## How it works

- **Near:** a real light of the engine, as now, for at most 24 lamps.
- **Farther:** a pool. That is a simple closed shape around the lamp (`LIGHT_POOL`, 120 triangles) that adds light to what already is in the picture. The material reads how far away the ground is at that pixel and works out how much light of the lamp gets there. So it lies on roads, slopes, walls and trees alike, never flickers against the ground, and all pools together are one draw. Epic used the same idea in its Bullet Train demo ([forum](https://forums.unrealengine.com/t/faking-dynamic-lighting-in-bullet-train-infos-about-world-position-behind-translucency-node/54963)).
- **Between them** a lamp gives its light over from one to the other bit by bit: `Real::share` for the real light, the rest for its pool. Nothing jumps.
- **From very far** pools fade, and the lamps themselves still glow.

Connected in `Private/RvNight.cpp`: see Docs/night.md.

## In the game

```cpp
/* While building a cell, for each thing on the map. Keep the list with the cell instead of Content.Lamps. */
art::LampsOf(Look.still, Look.marks, Out.Lights, bAwake ? 1 : .3);   // .3: a sleeping industry keeps some lamps on.
art::SpillOf(Look.still, Out.Lights);                                 // Town buildings only: light from shops on the pavement.

/* Every .4 s, or when the camera has moved 5 m: */
const art::NightPlan Plan = art::PlanNight(Lights, Eye, {On / 64.0, LitWindows});
for (const auto& R : Plan.real)  // Light i: at Lights[R.light].at, colour .colour,
	// intensity CandelaOf(light) * R.share, attenuation radius RadiusOf(light) * 100.
/* Plan.pools: one InstancedStaticMeshComponent for LIGHT_POOL, one for LIGHT_AHEAD. The tint goes into the custom data as usual. */

/* Each frame, when it is dark, for vehicles within about 600 m: */
art::NightPose Pose;
art::LightCar(Car.car, Body, Way, bFirst, bLast, Pose);               // Trains, for every vehicle.
art::LightRoad(Bus, Holds, bBackwards, Pose);                         // Buses, trucks and trams.
art::LightCar(Holds, Pose);                                           // Private cars.
art::LightBoat(Boat, Frame, Pose);  art::LightPlane(Plane, Frame, bLanding, Pose);
/* Pose.parts like other loose pieces (-1 is not there). Pose.lights: PoolOf(light, 1) each. */
```

The colours of `NightLight` are linear. `Plan.real` can change its order: keep a real light with the number of its lamp if it is still in the list.

Things to set: `Movable`, no shadows, no collision, Nanite off, and not visible for ray tracing and Lumen, for the three new pieces. Hide them by day, then they cost nothing.

## M_Pool

Additive, Unlit, `Disable Depth Test` on, one-sided, usable with instanced meshes. The faces look inwards, so it also works when the camera stands in the light.

```hlsl
/* Spot: the place of the scene behind this pixel = CameraPosition + (WorldPosition - CameraPosition) * SceneDepth / PixelDepth,
   then TransformPosition from world to instance space, divided by 100.
   Nor: SceneTexture WorldNormal, TransformVector from world to instance space, normalised.
   Base: SceneTexture BaseColor. Tint: custom data 0 to 2. Ahead: 0 for LIGHT_POOL, 1 for LIGHT_AHEAD (a static switch and two instances). */
float d2 = dot(Spot, Spot);
if (d2 >= 1) return 0;
float w = 1 - d2 * d2; w *= w;
float lean = saturate(-dot(normalize(Spot), Nor)), lux;
if (Ahead > 0.5)
{
	if (Spot.x <= 0) return 0;
	float2 side = Spot.yz / Spot.x / float2(0.24, 0.13);
	lux = 220 * w * (0.3 + 0.7 * lean) * exp(-dot(side, side)) / (d2 + 0.02);
}
else lux = 29 * w * lean * smoothstep(0.5, 0.12, Spot.z) / (d2 + 0.0008);
return Base * Tint * lux / 3.14159;
```

`PoolAt` is the same sum in C++; a test checks that all of the light lies within the shape. 29 fits 9,000 candela for a street lamp (`RvLampLight`): change both together. If the engine does not give `BaseColor` to a translucent material with your settings, use .18 for it: then snow and asphalt get equally bright, and the rest stays right.

## Changes in M_Art

When making the assets: `UV.y` = 3 for a lamp that is also tinted, and 3 for panes of a piece with `LitAllNight(i)`.

```hlsl
Metal = saturate(UV.y) * step(UV.y, 1.5);
float marked = saturate(UV.y - 2);
float3 own = pow(max(RGB, 0), 2.2);
float high = max(own.r, max(own.g, own.b)), low = min(own.r, min(own.g, own.b));
float coloured = step(low * 6, high);                                    /* Red, green and blue lamps. */
float3 white = float3(1, 0.80, 0.52), always = step(0.001, Lamps);
Glow = lamp * LampGlow * lerp(step(Random * 0.98 + 0.01, Lamps) * white, always * own / max(high, 0.01), coloured);
Glow += marked * saturate(UV.x) * max(always, 0.4) * LampGlow * own * Tint;  /* Signals: also by day. A lens that is off has a dark tint. */
/* Panes, as now, but with this in place of Windows: */ lerp(Windows, 0.9 * always, marked)
```

## Cost

- At most 24 real lights without shadows, as now.
- At most 1,500 pools in one or two draws. A pixel within a pool costs three texture reads and about 30 simple steps; outside of the light it stops early. From above, a street lamp covers little of the picture. The worst view is low over a large town, where many overlap. If that is too much, lower `NightBudget::pools` to 800 and `far` to 1,000.
- One pool and one thin cone for each vehicle within 600 m.

Measure on Aurora with `stat gpu`, row Translucency, at 3440 x 1440: over a large town, at street level, and from high above, with and without pools.

**MegaLights** of Unreal could one day replace pools: many real lights for a nearly fixed price. According to [Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/megalights-in-unreal-engine) it needs hardware ray tracing and does not do water, and overlapping lights lower its quality. It has a price of its own at this size of picture that nobody has measured for Riverfold, so begin with pools.

## Look at it

`rvart_export night.bin -2000` is a street with traffic and `-2001` two trains. With `NIGHT=1`, `tools/preview.py` makes a night picture of any sample (it needs the Python package `OpenEXR`). `WINDOWS=.2` is late in the evening.
