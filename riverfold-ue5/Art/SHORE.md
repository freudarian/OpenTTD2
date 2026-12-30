# Life along the water

Small boats that move, and jetties, boat huts, beaches, anglers, reeds and herons along the banks. All in `rvart/shore.h`. Only a picture: nothing in the game may depend on it, and nothing is saved. Ducks, swans and gulls are in [LIFE.md](LIFE.md), docks, canals and buoys in [WATER.md](WATER.md).

Not tried or measured in Unreal yet.

## Along the bank

`BuildBank(BankArt)` for a stretch of shore, once, on a worker, when its square comes near the camera. Keep the result until the land or something of the game there changes.

- `along(s)`: the line between water and land. Origin on the water's height, x to the water, z up.
- `height(s, x)`: the land and the bottom above the water. Jetties become as long as the depth asks, and are left out where it is too steep or shallow.
- `taken(x, y)`: true for tracks, roads, houses, docks, canals with walls, and water where ships of the game sail.
- `houses`: 0 to 1, for example 1 within 200 m of a town and 0 at 800 m. Near a town come jetties, huts and people; far away mostly plants.
- Stretches of about 100 m are good. 100 m has about 20 to 200 pieces; most are reeds, which are light.

Skip banks inside stations, docks and industries. Leave `people` off at night, in winter and in heavy rain.

## Boats

1. `PlanBoats(Pond)` once for a square of water near the camera, on a worker. It asks `free(x, y)` a few hundred times for rounds with room. `free` must be false within 4 m of the shore, within 5 m of every `JETTY`, `JETTY_HEAD` and `BOAT_HUT` that `BuildBank` gave (they reach up to about 19 m from the shore), and where ships of the game sail, wait or lie. Keep the courses.
2. `PoseBoats(courses, view, wind, out)` each frame, with the `LifeView` that people and animals use. Places follow from the time alone, so pausing and speeding up just work. `wind` may turn slowly; the sails follow.

Leave boats out at night, in storms and on frozen water. 2 or 3 boats in 200 x 200 m is enough.
When the player builds something in the water, plan again.

`PoseFish(...)` each frame: every nine seconds a fish jumps somewhere in the circle.

## How far

Boats, people, birds and plants have detail 3 (to 330 m), jetties, boat huts and beach huts detail 2. Boats should cast shadows only near the camera.

The hulls have a closed floor above the water, so the game's flat water doesn't show inside. Waves higher than 5 cm near the shore would come through: lift the boats with the waves in that case.

## Pictures

`rvart_export out.bin -2200 1` a lake near a town, `-2201` a river, `-2202` a beach, `-2203` the toy world, `-2204` all boats.
`-2205` all stones and plants of the banks.

## Stones, plants, and the strip along the water

`BuildBank` also gives pebbles, stones, boulders, bulrushes, sedge and irises on rivers and lakes, and on beaches dune grass, stones and the line of weed that the last high water left. They come in groups, with quiet places between them.

`BuildShoreStrip(bank, there)` gives a net along the line: from 5.5 m on land to 11 m into the water. `there(x, y)` is false where the water ends at something built, or where another square has the strip. Set `sandy(x, y)` so that beaches get sand and rivers dark earth. `ShoreAt(point, seconds)` is what a material must show there: colour, roughness and opacity. `M_Shore` in `RvMakeAssetsCommandlet.cpp` has the same sum; change both together.
