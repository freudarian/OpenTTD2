# Riverfold

A 3D railway and town builder. You shape the land, draw tracks at any angle, and watch trains run on exactly what you drew.
The rules of money and movement come from OpenTTD. The world, the tracks and the graphics are new.

This is milestone 1, "Draw and drive". There is one map, the River Bend, with a test train. Stations, cargo, income and towns are not in the game yet.

## Build and start

You need Windows 11, Visual Studio with the C++ desktop tools, Git, and a graphics card with Direct3D 12. Run these in this folder:

```
powershell -ExecutionPolicy Bypass -File tools\setup.ps1
tools\build.cmd
build\bin\riverfold.exe
```

The first command downloads the engine at a fixed revision. The first start takes longer than later ones, because the shaders are compiled then. Keep the folder path short: in a very long path, Windows refuses some file names of the engine.

## Controls

| Action | Control |
| --- | --- |
| Turn, move, zoom | Right mouse button, middle mouse button or W A S D, wheel |
| Plan view, evening light | N, L |
| Tools | 1 to 8, or the bar at the bottom |
| Draw a track | 2, then click for each handle. Enter or right click ends the drawing. Enter again builds it |
| Change the height | Shift and wheel, or Q and E. You can also type the height in the panel |
| Change a drawing | Drag a handle. Ctrl and click adds one, Backspace removes one |
| Continue an existing track | Start or end in a green ring. Hold Alt to switch snapping off |
| Compare versions | "Compare" keeps this version and lets you change a copy |
| Brush size | Shift and wheel |
| Test train | T places it, Space lets time run, F follows it. Press F again to stand beside the track |
| Undo, redo | Ctrl Z, Ctrl Y. Undo works until time runs |
| Save, load | F5, F9. The game is in `Documents\Riverfold` |
| Hide the panels, frame times | F2, F3 |

## A short playtest

1. Press 3 and drag over the grass to raise an embankment. Press Ctrl Z to undo it.
2. Press 2. Click twice south of the river, and twice north of it, so that the track bends both ways. Press Enter.
3. Click the third handle, click its height in the panel, type 32 and press Enter. The steep stretches turn red, and the panel says how to fix them.
4. Set the height to 17. The track crosses the river on a bridge. Press Enter to build it.
5. Press T, Space and F, and ride along.
6. Press F5, change something, and press F9.

## Tests

`build\bin\riverfold_tests.exe geometry`, `world` and `income` test the rules without a graphics card.
`tools\playtest.cmd` starts the real game and plays the acceptance tests with a simulated mouse and keyboard. It takes about two minutes, and puts reports and pictures in `screenshots`.

See [docs/FOUNDATION.md](docs/FOUNDATION.md) for what comes from OpenTTD, which revisions are used, and the licences.
