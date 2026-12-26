# Riverfold art

Sample of the look of towns. Nothing here changes `src/sim`, and the game does not use it yet.

- `textures.py` draws all textures with arithmetic (no photos or work of others). `python textures.py` writes them to `textures/`, which is not in git.
- `kit.py` has the parts: walls with real openings, windows, doors, roofs, chimneys, flower boxes. `Look` has what differs between the looks.
- `cottage.py` has the rules that make a small house with its garden from a seed and a `Place` (ground, neighbours, pavement).
- `models.py` has the larger buildings, trees and street furniture.
- `preview.py` draws the sample with Blender's Cycles: `python preview.py miniature vary out.png 1920 32`. Cameras: `over`, `street`, `close`, `vary`, `vary_hill`. It needs Python 3.13 and `pip install bpy numpy pillow` (tested with bpy 5.3.1).

## Triangles

| | Nearby | Further away | In the distance |
|---|---|---|---|
| Small house with garden, mean of 200 | 4,437 | 1,257 | 122 |
| Row of town houses | 2,417 | 369 | 122 |
| Corner shops | 5,660 | 770 | 254 |
| Flats | 8,018 | 1,090 | 400 |
| Tree | 486 | 126 | 20 |

## Proposal for the game

- Details depend on the ground and the neighbours, so finished files can't hold them. Port `kit.py` and the rules to C++ that knows no engine, next to `BuildHouse` in `town_meshes.cpp`, which already makes a mesh for each part of a town. Use `.glb` files only for things that never change.
- The seed comes from what the save already has (`House::type`, `variant` and place), never from the random numbers of the simulation.
- 1 unit is 1 m. In Blender z is up, the street is at -y, and the origin is the middle of the plot at the floor. In the game: x along the street, y up, z away from the street, as in `HouseSpec::half_size`.
- About 15 materials for the whole town, each with colour, normal (OpenGL, green up) and ORM textures that repeat. The colour of each corner multiplies the texture, in linear light. `window` holds 4 by 4 windows; `leaves` needs alpha test and two sides.
- `foot()` takes the foot of each house down to the lowest ground under it, and `steps()` adds as many steps as the slope needs.

## Known faults

Steps on a steep slope are open below, a cellar window can end up in the corner of a wing, and climbing plants can start above the ground.
