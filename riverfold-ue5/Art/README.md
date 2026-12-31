# Riverfold art

Houses, gardens and trees made by code, in C++20 without Unreal. Everything here is written new for this folder. No code, lists or textures come from OpenTTD, from the older `riverfold/` folder or from another game.

- **Pieces.** `MakePiece(index)` makes one of the 1192 models: walls, a roof and a foot for each of eleven buildings and a station, and separate windows, doors, chimneys, flower boxes, fences and so on, 14 kinds of trees, six wild plants, three kinds of rocks and a stump. 33 are for stations, see [STATIONS.md](STATIONS.md), and 142 for industries, see [INDUSTRIES.md](INDUSTRIES.md). 72 are for canals, ships and docks, see [WATER.md](WATER.md), and 93 for aircraft, airports and oil rigs, see [AIR.md](AIR.md), and 36 for depots, stops, yards, traffic lights and tram wires, see [ROADSIDE.md](ROADSIDE.md). 39 are for monorail and maglev, see [WAYS.md](WAYS.md), and 21 for bridges that open for ships, see [LEAVES.md](LEAVES.md), and 22 for lighthouses and transmitters, see [LANDMARKS.md](LANDMARKS.md), and 57 for people and animals that move, see [LIFE.md](LIFE.md). 20 are for small boats, jetties and beaches, see [SHORE.md](SHORE.md), and 56 for building sites, road works, feasts, statues, waypoints and goods that wait, see [BUILDING-SITES.md](BUILDING-SITES.md). Walls and steps beside water and hills need no pieces of their own, see [WALLS.md](WALLS.md). Four are for the headquarters of companies, see [HEADQUARTERS.md](HEADQUARTERS.md), and 15 for disasters, see [TROUBLES.md](TROUBLES.md). The faces of company managers are pictures without pieces, see [FACES.md](FACES.md), and so are the icons for buttons, see [ICONS.md](ICONS.md), the pictures of what one can choose, see [CHOICES.md](CHOICES.md), and the look of all windows, see [PANELS.md](PANELS.md). 23 are for signs, tolls, roundabouts, second entrances, halls over yards and lamps of aircraft, see [PLACES.md](PLACES.md), and three for light at night, see [NIGHT.md](NIGHT.md). 58 are for trains, see [TRAINS.md](TRAINS.md), and 64 for signals, depots, level crossings, bridges, tunnels and overhead wires, see [TRACKSIDE.md](TRACKSIDE.md). Walls come in five finishes and roofs in two.
- **Roads.** `PoseRoad(art, holds, travelled, out)` draws buses, trucks and trams, and `PoseCar` private cars, see [ROADS.md](ROADS.md).
- **Towns.** `BuildTown(art)` makes all 32 kinds of buildings in a town, from a cottage to a stadium, see [BUILDINGS.md](BUILDINGS.md).
- **Rules.** `BuildHouse(site)` picks and places pieces, so that each house looks different. It takes the land into account: the foot reaches 3 m down, the door gets as many steps as it needs, and fences follow the ground. The same site and seed always give the same house.

These rules are part of the picture. Nothing in the game may depend on them.

| File | Used by |
| --- | --- |
| `src/shape.cpp`, `src/plans.cpp`, `src/compose.cpp`, `src/platform.cpp`, `src/industry.cpp`, `src/train.cpp`, `src/line.cpp` | The game and the editor |
| `src/bodies.cpp`, `src/fittings.cpp`, `src/garden.cpp`, `src/trees.cpp`, `src/calm.cpp`, `src/nook.cpp`, `src/nature.cpp`, `src/far_trees.cpp`, `src/station.cpp`, `src/works_walls.cpp`, `src/works_parts.cpp`, `src/works_yard.cpp`, `src/train_models.cpp`, `src/line_models.cpp`, `src/village.cpp`, `src/pieces.cpp` | Only the editor, to make the meshes |
| `tools/`, `tests/` | Only here |

## Test and look

```
cmake -S Art -B build-art && cmake --build build-art -j && ctest --test-dir build-art
build-art/rvart_export street.bin 5 7        # houses on each side, seed. 0 houses gives wild land, -1 a station, -2 all trees, -3 to -6 an industry, -7 trains, -8 bridges, -9 a depot and signals, -10 a village
python Art/tools/preview.py street.bin out.png  6.5 -9 8.5  -4 15 2.2  28  1600 900 40   # needs the bpy module
```

## Using it in Unreal

Not tried in Unreal yet. Units are metres, axes are x, y and z up, as in the rules.

### In `RvMakeAssets`

For each index from 0 to `piece::COUNT - 1`, make the mesh `SM_` + `PieceAt(i).name` from `MakePiece(i).triangles`. Each `Triangle` fits `FShape::Tri` as it is: `p` turns from x to y seen from the side of the normal, and `n` is a normal for each corner.

- Vertex colour: `paint.rgb` (linear, as `MakeMesh` takes it now), and `paint.rough` in alpha. Clamp to 1.
- UV0: `x = paint.tinted ? 1 : 0` and `y = paint.surface`. The meaning of `x` differs from `M_Model`, so this needs a material of its own, `M_Art`.
- `M_Art`: colour = vertex colour, times the colour of the instance where `x` is 1. That colour is linear and comes from three floats of custom data for each instance. Metallic is 1 for `Surface::Metal`. `Surface::Lamp` is for lights at night, later. No textures and no transparency. If there is time left over, add fine grain by surface.
- Triangles of `Surface::Leaf` are flat leaves with one side. Add them twice, the second time turned around with the same normals, and with `bLoose`, as `FShape::Crown` does.
- `MakeMesh(..., PieceAt(i).leaves)` for the setting of the distance field.
- Nanite on. All pieces together have about 12.3 million triangles.

### In the game

```cpp
rv::art::Site site;
site.body = ...;                 // One of the first HOUSES bodies.
site.seed = ...;                 // From the place of the house.
site.frame.o = {x, y, height of the land there};
site.frame = site.frame.Turned(way to the street, in radians);
site.left = site.right = false;  // True when a neighbour is closer than about 1.5 m, on the side of -y or y.
site.front = 3;                  // Metres of garden to the pavement, 0 for none.
site.ground = ...;               // Height at x, y of the frame, minus frame.o.z.
for (const rv::art::Placement &p : rv::art::BuildHouse(site)) { ... }
```

Each `Placement` becomes one instance of the mesh of `p.piece`. Its matrix has the axes `p.frame.x`, `y` and `z` times `p.scale` and `p.stretch`, and the origin `p.frame.o` in centimetres. `p.tint` goes into the custom data. `BuildHouse` can run on a worker thread. Without `site.ground` the land counts as flat.

Use one instanced component for each piece in each patch of land. A house has about 70 instances. `DetailOf(piece)` says what can be left out far away. To start with, show 3 up to 300 m, 2 up to 1,200 m, and 0 and 1 always. These distances are guesses, to be measured.

Room for each house, in metres. Depth is counted from the middle to the front and to the back, without the roof edge of about half a metre:

| Body | Wide | Front | Back |
| --- | --- | --- | --- |
| Gable | 6.0 | 4.4 | 4.2 |
| Cottage | 9.8 | 3.3 | 3.3 |
| Merchant | 6.4 | 4.4 | 4.4 |
| Shop | 8.6 | 4.1 | 4.1 |
| Corner | 9.4 | 4.3 | 4.5 |

### Wild land

Trees, plants and rocks stand on their own: one instance each, turned at random, scaled between about 0.8 and 1.2, with the origin on the ground. They may stay upright on slopes. Rocks reach into the ground. `SampleWoods(seed)` shows how they go together. Grass and flowers are for close by only, up to about 100 m to start with.

| Piece | Grows |
| --- | --- |
| Oak, birch, hazel, fern | Mild, lower land |
| Spruce, pine, gorse | Higher or poorer land. Pine and gorse also on sand |
| Poplar | In rows along roads and fields |
| Willow, reeds | Beside water |
| Apple | In gardens and orchards |

#### Trees of the maps

`TreePiece(kind, snow, dying, pick)` gives the piece for a tree of `rv::Woods`. `Wild` has the same order as `rv::TreeKind`, so a number can be turned into the other. `dying` is that of the tree, `pick` any number that stays the same for this tree, and `snow` is true where the picture has snow on the ground.

| `rv::TreeKind` | Piece | With snow | Dying |
| --- | --- | --- | --- |
| Round | `Tree_Oak` | same | `Tree_Bare` |
| Tall | `Tree_Beech` | same | `Tree_Bare` |
| Pine | `Tree_Pine` | `Tree_Pine_Snow` | `Tree_Bare_Spruce` |
| Bush | `Plant_Hazel`, one in four `Plant_Gorse` | `Plant_Hazel_Snow` | same |
| Willow | `Tree_Willow` | `Tree_Willow_Snow` | `Tree_Bare` |
| Spruce | `Tree_Spruce` | `Tree_Spruce_Snow` | `Tree_Bare_Spruce` |
| Birch | `Tree_Birch` | `Tree_Birch_Snow` | `Tree_Bare` |
| Palm | `Tree_Palm` | same | same |
| Acacia | `Tree_Acacia` | same | `Tree_Bare` |
| Cactus | `Tree_Cactus` | same | same |
| Jungle | `Tree_Jungle` | same | `Tree_Bare` |
| Lolly | `Tree_Lolly` | same | same |
| Cone | `Tree_Cone` | same | same |

Use the size of the tree as the scale: 1 is a grown one of 7 to 11 m, a cactus 5 m and a bush 2 m. `Tree_Poplar` and `Tree_Apple` are not in the woods. They are for roads, gardens and orchards. `SampleTrees()` shows all kinds in rows.

### To measure

`SampleStreet(10, 7)` gives a street of 20 houses with trees and lamps, and `SampleGround(x, y)` its land. It has about 1,400 instances and 5.9 million triangles if all were drawn in full. Placing it many times over gives a town.

### Good to know

- Walls are 30 cm thick and glass is not see-through, for Lumen. Only the shop window is open, with a small room behind it.
- Walls and roofs are separate meshes, for better distance fields. If a tall house still gets a blurred one, `DistanceFieldResolutionScale` of its walls is the first thing to raise.
- For later: windows, lamps and lamp glass have their own surface, for lights at night.
