# Riverfold art

Houses are made by rules, not loaded from files, because details depend on the ground and the neighbours.
The look is the warm miniature one that Joris chose on 2026-12-26.

- `src/art/parts.*` has the parts: walls with real openings, windows, doors, roofs, chimneys, balconies, plants.
- `src/art/homes.cpp` puts small houses and their gardens together. `src/art/buildings.cpp` has the rules of all other kinds in `HOUSES` (src/sim/town.cpp). A new kind looks like brick offices until it gets its own rule.
- `src/art/industries.cpp` has the rules of all buildings of industries (src/sim/industry_sites.cpp), of headquarters, lighthouses and transmitters. The table of styles gives each kind of industry its walls, roof and colours.
- `src/art/trees.cpp` has the rules of the 13 kinds of tree of the simulation.
- `art/textures.py` draws all textures with arithmetic into `assets/textures`. No photos or work of others are in them.
- `art/preview.py` draws models with Blender's Cycles, without a window: `pip install bpy numpy pillow` with Python 3.13 (tested with bpy 5.3.1). `riverfold_models` writes the models for it.

## Use in the game

    art::Model m = art::BuildHouse(world, house, art::Detail::Near); // Finished houses only.

- `src/art` uses no engine and only reads the world, so any thread can call it while nobody changes the world.
- Axes are those of `BuildHouse` in `src/app/town_meshes.cpp`: x to the street, y up, z along it, in metres. Turn it with `Frame::Upright`. The indices are clockwise seen from outside, in left-handed axes.
- `m.parts` has one list of triangles for each `Material`. Join the parts of all houses in a piece of town by material, so the number of draw calls doesn't grow with the houses.
- Textures: `MaterialName()` + `_color.jpg`, `_normal.jpg` (OpenGL, green is up) and `_orm.jpg` (red occlusion, green roughness, blue metal). They repeat. Exceptions:
  - `window` has only a colour. Roughness 0.08. It can light up later.
  - `leaves` is `leaves_color.png` with alpha test, two-sided, roughness 0.6, no normal map. The normals are bent on purpose, for soft light on the whole crown.
  - `glow` has no texture: lamp glass, for light at night.
- `Vertex::colour` is linear light and multiplies the colour texture.
- `m.anchors` has the places of lamps and of smoke from chimneys, for later.
- The foot of each house and the steps reach the ground by themselves, so `AddFoundation` isn't needed for these.
- A house's model depends on the ground around it and on tall neighbours: make it again when these change.

### Industries

    art::Model m = art::BuildBuilding(world, i, art::Detail::Near); // World::Buildings()[i]

- The same axes, materials and anchors as houses: z along the heading and x to the right of it, so `Frame::Upright(ground, heading)` turns it. For a rig, the origin is on the surface of the sea. The feet reach the ground, so no `AddFoundation`.
- Finished buildings only. `Industry::unfinished` tells which are being built.
- `m.pieces` are the parts that can move: wheels of mines, pumps, saws, fans, sweets that turn. Draw them at rest until transport serves the industry. The place after some seconds: a turn of `Piece::Turned` around `Piece::pivot`, as `Piece::At` does; at time 0 it rests.
- To save draw calls, call `m.Freeze(0)` first: then the pieces are part of the model. Do that at least for Far and for industries that stand still.
- A smoke anchor on a chimney is where smoke starts later.

### Building sites

    art::Model m = art::BuildSite(world, i, art::Detail::Near); // While Industry::unfinished is not 0.

- The walls grow with each period, so make the model again when `unfinished` changes: 12 times in all.
- Use it for all buildings of the industry. The crane and the mixer are pieces that can move.

### Trees

    art::Model m = art::BuildTree(tree.kind, shape, art::Detail::Near, snow); // Once for each kind and shape, not for each tree.

- There are `TREE_SHAPES` shapes of each kind. Choose one from the place of the tree, and turn it by its place too. Multiply it by `Tree::size`.
- Near uses `Leaves` (alpha test) around solid clumps. Middle and Far are solid only, so they need no alpha test.
- Far is for joining all trees of a tile into one mesh: at most 46 triangles, and 26 for most kinds. Without textures, multiply the colours by the average of each texture, as for houses.
- `snow` is for places above `Land::SnowLine()` in the arctic climate.
- The trunk goes 0.8 m below the ground, for slopes.

### Stations, stops, depots and waypoints

    art::Placed p = art::BuildStop(world, facility, paint, art::Detail::Near); // Each of World::Facilities().

- `paint` is the colour of the company in sRGB. The table in `src/app/vehicle_meshes.cpp` is linear, so convert it first.
- Turn `p.model` with `Frame::Upright(p.origin, p.heading)`. Only that: the model already follows the bends and slopes of its track or road.
- It replaces all of `BuildFacilityModel` and `BuildRoadFacilityModel`. People and cargo stay the game's: the middle of the platform is free for them, 2.6 to 5 m from the track.
- More platforms (`Facility::places`) give a larger station building; the fourth adds a clock tower. Only the first platform has the building. So make the model of the first platform again when a platform is added or removed.
- The crane of a truck stop is a piece that swings. Freeze it when nothing is loaded.

## Triangles

| | Near | Middle | Far |
|---|---|---|---|
| Town of 34 houses in `River Bend`, all together | 145,226 | 30,320 | 4,519 |
| 12 buildings of farms and mills in `River Bend`, all together | 52,688 | 9,912 | 1,882 |
| Railway station, at most | 13,000 | 3,100 | 800 |
| Railway depot, at most | 5,500 | 1,400 | 800 |
| Stop or road depot, at most | 2,300 | 1,000 | 300 |
| One tree | 270 to 1,000 | 88 to 232 | 18 to 46 |
| Largest whole industry, at most | 60,000 | 16,000 | 4,500 |

Making all three takes 16 ms on one core of a cloud computer. Suggested: Near up to about 150 m, Middle up to 600 m, and Far after that. Not measured in the game yet.
