# Own models and sounds for add-ons

An add-on can bring models and sounds in files. [add-ons.md](add-ons.md) explains the text around them. The example is [AddOns/toy-box](../AddOns/toy-box/addon.txt): a bus, a cottage, a tower for the landscape and two sounds, made by `Scripts/toy_box.py`. The reader (`Ui/src/own.cpp`) is tested without Unreal. The part that shows and plays them (`RvOwn.cpp`) **was never built in Unreal**.

```
file sound whistle sounds/whistle.ogg        plays instead of the sound `whistle`

change house cottage
	picture models/house.glb

train edelweiss
	like badger                              is shown when the file is missing or wrong
	picture models/edelweiss.glb
```

## A model

- A file `.glb` (glTF 2.0, one file with everything in it). In Blender: File, Export, glTF 2.0, format "glTF Binary", with "+Y up" on and compression off.
- One unit is one metre. The middle of the thing stands at 0, 0, 0, and the ground, the rail or the water is at height 0.
- The front looks along +z of the file. In Blender that is -y, the side which the view "Front" shows.
- It has the size that its numbers say: `length` of a vehicle, `size` of a house, the site of an industry, `height` and `room` of an object. A model that sticks out is refused, because it would stand in its neighbour.
- What can have one: trains and wagons, road vehicles, ships, aircraft, houses, industries and objects in the landscape. All others show what they are `like`.
- An object without a model is drawn as the lighthouse or transmitter that it is `like`, as high as its `height`. With a model it has no turning beam and no blinking lamps, only what the model itself has as `lamp`.

The name of a material says what the game does with it:

| Name begins with | What it does |
| --- | --- |
| `company` | takes the colour of the company. Make it white or grey, because the two colours are multiplied |
| `window` | is glass, and lit in the evening as other windows are |
| `lamp` | shines at night. So does every material that glows (Emission) |
| anything else | keeps its own colour |

The game reads the colour, how rough and how metallic a material is, colours of points, and one picture for the colour (PNG or JPEG, in the file). It does not read pictures for bumps, roughness or light.

| Limit | |
| --- | --- |
| A file | 16 MB |
| Triangles | 8,000 for a house or an object, 12,000 for a train or road vehicle, 40,000 for the others |
| Pictures on a model | 4, each at most 2048 points on a side |
| All add-ons of a game together | 256 models and 256 MB |

What does not work yet: wheels that turn, doors that open, bones, and models for stations, bridges, tracks, cargo and people. The pictures in the windows still show what it is `like`. Beyond 2 km a train or road vehicle also shows that, because it is made for far away.

## A sound

- `.ogg` with Vorbis, or `.wav` with 8, 16, 24 or 32 bits. One or two channels, 8,000 to 96,000 points in a second, at most a minute, and 64 MB together when unpacked.
- `file sound KEY path`. The key is the name of a sound that the game has: a file in [Sound](../Sound) without `.ogg`, such as `whistle`, `horn2`, `motor3` or `click`. When two add-ons bring the same one, the last one plays.
- A sound that goes on, such as `motor`, begins again at its end. Let the end fit the beginning.

## Files of strangers

A guest gets the files from the host, but only after a click on "Get them", which says how many and how large. They are then used at once, while the game goes on.

- Nothing in a file is ever run. A model that names a file or an address outside itself is refused.
- Every number is compared with the size of the file and the limits above before memory is asked for it. `ui_own_looks_wild` damages 20,000 files and looks at what comes out. `RV_WILD=1000000` tries more, best with `g++ -fsanitize=address,undefined`.
- The size of a picture is read before it is unpacked, and a sound may not give more than its last page says.
- A wrong file costs only itself. The log says which one, and why: `Riverfold add-ons, not used: ...`.

## How it works in the game

- `rvui::LoadOwn` looks at `Catalog::from` and reads only what this game uses, on a worker. `ARvWorld::UpdateOwn` then makes one model in each frame. Until then the thing shows what it is `like`.
- `RvOwnPiece(kind, number)` gives the number of the piece, from `art::piece::COUNT` on. The arrays of pieces have `RV_PIECES` places, so own models are drawn with all others.
- The meshes are filled directly (`FStaticMeshRenderData`), without Nanite and without parts of the editor. The material is `M_ArtOwn`, made by `RvMakeAssets`: that of all models, with a picture.
- Unreal unpacks the `.ogg` (`FVorbisAudioInfo`). Without the two lines about Vorbis in `Riverfold.Build.cs` only `.wav` plays.
- `-RvNoOwnLooks` and `-RvNoOwnSounds` turn them off.
