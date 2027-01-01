# The map window

`Ui/include/rvui/map.h`. The map itself is a class with pictures, because the shared form has no pixels. The buttons, the legend and the switches beside it are an ordinary sheet, `Window::Map`.

```cpp
MapWindow map([](const Company &c) { return PaintRgb(c.colours[0]); });   // Lives as long as the game.
// Each frame while it is open:
map.Take(ask);                       // The ask of Window::Map: the view and the switches.
map.Resize(width, height);           // Pixels of the map on the screen.
map.Update(world, seconds, parallel);
```

Then draw, in this order:

1. `Land()` and `Over()`. Make a texture again when `number` has changed. Each knows its own corners `low` and `high`: draw it from `PixelOf({low.x, high.y})` to `PixelOf({high.x, low.y})`. So while somebody drags or zooms, the old picture moves along until the new one is ready. Nearest or linear, both are good.
2. `Marks()`: a spot of about 4 units in `colour`, with a thin dark edge. `Trouble` gets a red ring, `Stands` can be a little paler.
3. `View(corners)`: what the camera sees, as white lines.
4. `Names()`: they never cover each other. Give the usual width of a letter. Cities bold.
5. `Ruler(most, pixels)`: the scale in a corner.

The mouse: `Zoom(1, x, y)` for one step of the wheel, `Drag(dx, dy)`, `GoTo(place)`. `At(world, x, y)` tells what is there, with two lines for a tip. A click moves the camera to `place`; for a vehicle, station, industry or town it can also open that window, with `AboutHit(ask, hit)`.

`ShowWater(&size, &dock)` shows where a ship can go, for as long as somebody chooses a ship, a dock or a canal. The colours are explained by `KeysOfWater()`.

`MapHit::means` is what the colour there says, in the words of the legend. With `Taste::clear` the view has the colours and patterns for who is colour-blind: see [windows.md](windows.md).

## Switches in the legend

In `Owners`, `Industries` and `Flows` each company, kind of industry or cargo is a row with an `act`: a click hides it, or shows it again. `picked` rows are shown, the others are dim. The choice lives in the Ask, so `Take(ask)` is enough. A hidden company also hides its vehicles, in every view.

`Ask::about` is a town: the map goes there once, close enough to see the area of its council. The window of a town opens it this way ("Council area").

## Good to know

- Pictures are made in strips, at most about 4 ms in a frame with 4 cores (7 ms was the longest at 700 x 500). Call it on the thread of the game, between two steps.
- A view is made again after 1 to 6 seconds, `Traffic` most often.
- Below every view except `Network` the land is pale, so that the colours of the view stand out.
- A spot in a legend has an exact colour: `Cell::rgb`. For companies it is `Cell::colour`, a number in the palette.
- In the game: `Private/RvMap.cpp`. `ARvWorld::WhenStill` gives it the world once in a frame, between two steps; drawing and the mouse need only the window itself.
