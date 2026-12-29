# Cameras, seeing through, and photos

`Ui/include/rvui/camera.h` and `Ui/src/camera.cpp`: plain data without Unreal. Nothing is saved or sent, and nothing changes the world. Ask in each picture with real seconds, also while the game is paused. Units are metres, z is up; `Shot::lens` is the width of the picture in degrees.

## The travelling camera

- `Tour tour(seed, company)`, and in each picture `tour.Step(seconds, world, part)`. It gives a `Shot`, the name of what is to be seen, and where the next scene is, so that the game can load that place in time. `part` is how far the picture is between two steps, as for drawing vehicles.
- Vehicles of `company` come first. In the main menu 0. Behind the menu runs a real world: a small one with companies of the computer that was saved with the game.
- In a game: after some minutes without a hand on the mouse (a setting), or on request. `tour.From(shot)` first, so that it leaves from where the player is. Any click or key ends it, and the camera of the player stays where it was.
- Scenes less than 1,800 m apart are joined by a flight, others by darkness: draw `shot.dark` as a black layer over the picture, below the windows.
- It costs about 0.01 ms in a picture.

## Following, and extra views

- `Chaser` keeps one camera to one `Subject`: a vehicle or a place. The large camera can use it for `Act::look` with `follow`.
- `Part::Kind::View` in a window: draw the land there with a `Chaser` of its own, `part.subject` and `part.way`. Open one with `ViewAt(ask, p)` or `ViewOf(ask, kind, id)`; there can be several.
- For `Need::Vehicle` in this window `Given::number` must be the kind of the vehicle, as in `rvui::Kind`, beside `Given::id`.
- **Cost:** every view draws the world once more. Advice, not measured: a scene capture of 480 x 270 points, 15 times in a second, one after another and never two in one picture, without Lumen reflections and with a short distance for shadows; stop it while the window is covered. Measure one view before allowing four.

## Seeing through

- `Fader::Step` gives a `Glass` with six numbers and a place: put them into one parameter collection for all materials. No piece needs a change of its own, so it costs the same for ten houses and ten thousand.
- In the material: `shown` of its kind, and near `mouse` within `radius` also `lerp(inside, 1, distance / radius)` for trees, houses and industries. Take the smaller one. Compare it with a dither pattern and leave the point out (masked), not translucent: translucent things lose their light and sort wrongly.
- Masked materials cost more than solid ones. Switch to them only while `shown` is below 1 or `radius` above 0, and don't draw a kind at all at 0. Not measured.
- `Glass::Catches(thing, p)` says whether a click still means such a thing.
- A key for each `Thing`: as long as it is held, its bit is in `held`. The window `SeeThrough` sets it for good, in `Taste::see`; `Taste::tags` are the names and numbers above the land.

## Photos

- While the window `Photo` is open, use `PhotoOf(ask)`: the hour for `SkyChoices::hold`, `WeatherFor(photo, now)` in the place of `WeatherAt`, the lens, the focus (aperture: from f/16 at blur 1 to f/1.4 at 10), and bars beside the picture for `Shape()`. When it closes, all is as before.
- For the focus the game may put the true distance into `Given::number`. Without it the distance on the map from `ask.eye` counts.
- `Act::shoot`: `Clean` hides windows, names, marks and grids for one picture, at `times` the size of the screen. `Screen` takes everything. `Map` is the whole land from above without perspective, in the pieces of `TilesOf(half, metres)`; put them together on a worker.
- `PictureName(what, day, number)` for the file, in the folder of pictures of the player. Tell the name afterwards, with a button that opens the folder.
- `Settings`, `Photo`, `SeeThrough` and `View` belong in the menu of the camera in the bar at the top.

Tests: `ui_cameras_tour` travels for 24 minutes past a living world and checks that the camera never jerks, turns too fast, or stands in the ground or in a house.
