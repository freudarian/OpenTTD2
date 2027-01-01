# Own models and sounds for add-ons

An add-on can bring models and sounds in files. [add-ons.md](add-ons.md) explains the text around them. The example is [AddOns/toy-box](../AddOns/toy-box/addon.txt): a bus, a cottage, a tower for the landscape, a station, a bridge, a track and two sounds, made by `Scripts/toy_box.py`. The reader (`Ui/src/own.cpp`) is tested without Unreal. The part that shows and plays them is `RvOwn.cpp`. **Its part for stations, bridges and tracks was never built in Unreal**: see the end.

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
- What can have one: trains and wagons, road vehicles, ships, aircraft, houses, industries, objects in the landscape, stations, bridges and tracks. All others show what they are `like`.
- An object without a model is drawn as the lighthouse or transmitter that it is `like`, as high as its `height`. With a model it has no turning beam and no blinking lamps, only what the model itself has as `lamp`.

### Stations, bridges and tracks

The game keeps what follows the land and carries the traffic. A maker brings the part that gives it its look.

| | What the model is | Room, in metres |
| --- | --- | --- |
| `station` | The building only. The front looks at the street, the back at the platform. Height 0 is the floor of its doors; let the walls go 1.5 m deeper, for land that slopes. The platforms, their roofs and the footbridge stay those of the game | 23 wide, 8 deep, 40 high, and one more on each side |
| `bridge` | One side of one field, seen from outside. The game repeats it along both sides of the bridge. It stands with x = 0 in its middle, its inner side at z = 0, and the road at height 0. The deck, the pillars and both ends stay those of the game. `pillars` in the text says how far pillars stand apart: only where two fields meet | 2 to 50 long. It may stand out 1 more than `beside` in the text, reach 8 down and 60 up. Up to 6.8 above the road it reaches at most 0.3 inwards; above that up to 7, for half a roof |
| `track` | One piece with its sleepers, and what lies between or beside the rails. The game repeats it. The stones, the rails and the wires stay those of the game. The top of the stones lies at -0.12, that of the rails at 0.15 | 0.5 to 6 long, 2.5 to each side, 1 down, 0.6 up. Less than 1.7 from the middle at most 0.1 high |

- In the file, a bridge lies along x and its outside looks along +z. A track runs along z, as a train does.
- The game stretches a field a little, so that a whole number fits. Where a line bends too much for it (more than 0.35 m from its middle), or where something runs below sides that reach deeper than 2 m, the whole bridge looks like what it is `like`. Short fields fit more bends: 12 m from a radius of about 50 m, 24 m from 200 m.
- Half a roof meets the other half above one track. Above a wide road a gap stays open.
- A track that is `like monorail` or `like maglev` cannot have a model.

The name of a material says what the game does with it:

| Name begins with | What it does |
| --- | --- |
| `company` | takes the colour of the company. Make it white or grey, because the two colours are multiplied |
| `company second` | takes the second colour, when a company has chosen another one than its first. Until then it keeps its own. White or cream is best |
| `window` | is glass, and lit in the evening as other windows are |
| `lamp` | shines at night. So does every material that glows (Emission) |
| anything else | keeps its own colour |

**Wheels that turn** (since version 48), for trains and road vehicles. The name of the object says it, in Blender its name in the list at the right: `wheel`, `Wheel.003` or `wheel left`, but not `wheelhouse`. What is below it belongs to it. It turns around the middle of its own size, as fast as its rim rolls over the ground, so make each wheel an object of its own, or two wheels with their axle. Something that is not round stays still. At most 32 wheels of 4 different shapes; copies of one wheel (Alt + D in Blender) count as one shape.

The game reads the colour, how rough and how metallic a material is, colours of points, and one picture for the colour (PNG or JPEG, in the file). It does not read pictures for bumps, roughness or light.

| Limit | |
| --- | --- |
| A file | 16 MB |
| Triangles | 8,000 for a house, a station or an object, 12,000 for a train or road vehicle, 150 for each metre of a bridge or track, 40,000 for the others |
| Pictures on a model | 4, each at most 2048 points on a side |
| All add-ons of a game together | 256 models and 256 MB |

The shop shows a vehicle with a model of its own as it is, in the colours of the company: `DrawRide` in `rvui/ride.h` draws it once, when the files are read.

What does not work yet: wheels that steer, doors that open, bones, clocks that show the time, and models for cargo and people. The cab in the view from the driver's place is that of what it is `like`: it stands a quarter of a metre behind the front of the model, which its driver does not see. Beyond 2 km a train or road vehicle also shows that, because it is made for far away.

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
- `RvOwnDrives` adds a vehicle with its wheels. Each shape of a wheel is a piece of its own, and the body always comes first.
- `RvOwnPiece(kind, number)` gives the number of the piece, from `art::piece::COUNT` on. The arrays of pieces have `RV_PIECES` places, so own models are drawn with all others.
- The meshes are filled directly (`FStaticMeshRenderData`), without Nanite and without parts of the editor. The material is `M_ArtOwn`, made by `RvMakeAssets`: that of all models, with a picture.
- Unreal unpacks the `.ogg` (`FVorbisAudioInfo`). Without the two lines about Vorbis in `Riverfold.Build.cs` only `.wav` plays.
- `-RvNoOwnLooks` and `-RvNoOwnSounds` turn them off.

### Stations, bridges and tracks in the game

Written for version 37, **never built in Unreal**.

- `FBuilder::AddPlatform` puts the own building instead of `BuildStation`, `AddBridges` fills `BridgeArt::own`, and `AddWay` lays the sleepers with `BuildTies`, while `AddTrack` leaves out those of the game. `RvOwnSize` gives the length that is repeated.
- When all models of a game are there, homes are put together again as before, and tracks too when one of the models is a track.
- A part of a bridge that opens for ships keeps the look of the game.
- Own things lower than 0.7 m end between 1.3 and 1.6 km, as the sleepers of the game do.
- `OWN=1` in the scene checker (`Game/Check/build.sh`) shows it with pieces of the game as stand-ins.

To check in Unreal: `AddOns/toy-box` in a new game. Build a station with the style "Station of blocks", its door to the street; a bridge of the kind "Bridge of blocks", straight and in a sharp bend (there it is an iron bridge); and the track "Painted track", with a switch and a level crossing. Then fly low along a long line of that track and compare the frame time with plain track: `-RvNoOwnLooks` shows the same world without them.
