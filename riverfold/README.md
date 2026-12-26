# Riverfold

A 3D railway and town builder. You shape the land, draw tracks at any angle, and watch trains run on exactly what you drew.
The rules of money and movement come from OpenTTD. The world, the tracks and the graphics are new.

Milestone 3, "Networks and towns", is being built now. A new game starts on a new map of 2 to 32 km, with growing towns, streets, farms, forests, mines, factories, lakes, rivers and seas. You build tracks, stations and a depot, buy trains, give them orders and earn money with cargo and passengers. Tracks can branch, join and cross, and signals let several trains share a line. You can also build roads (R), borrow money, and deal with the council of a town. The first map, the River Bend, is still a choice under "New game". Buses and trucks drive on the roads, trams on tracks in the streets, and new maps can be temperate, arctic with snow, sub-tropical with desert and rainforest, or toyland. You can play with others over a network (U), against each other or in one company. Ships, aircraft and sound are not in the game yet.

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
| Tools | 1 to 9 and 0, or the bar at the bottom |
| Look at a train, station, depot or track | 1, then click it |
| Build a station or depot | 3 or 4, then point at a track and click. The orange ring shows what the station serves |
| Buy a train | Click the depot, choose the number of wagons, and press Buy train |
| Build a bus stop, truck stop or road depot | B, V or C, then point at a road and click |
| Lay tram tracks | R, then "Tracks in a street", and drag along the streets. Hold Ctrl to take them out. "With tram tracks" builds a new road with them. A road depot beside the tracks sells trams |
| Build a waypoint | 3, then "Waypoint", and click a track. Add it to the orders of a train to choose its way |
| Play with others | U. Enter opens the chat |
| Buy a bus or truck | Click the road depot, choose a model, and press Buy |
| Give orders | Click the vehicle and add stops, or press "Point at a stop" and click them in the world. Click an order to move it, to jump to it, or to change how it unloads |
| Buy a copy of a vehicle | The two buttons with papers and with a list in its window. The second one shares the orders |
| Company: money, graphs, score, subsidies, names, colours, headquarters | M |
| List of vehicles and groups | O. The window of a vehicle has pages for its orders, its timetable and its details |
| News, towns, settings of the game | I, P, K |
| Plant trees, buy land, place signs, build industries, towns and houses | J, then choose and click on the land. Trees and land: drag. Ctrl and drag sells land |
| One-way road | 1, then click the road |
| New game | The button at the top. It lets you choose the size and the land, or takes the hills from a PNG or BMP picture |
| Draw a track | 2, then click for each handle. Enter or right click ends the drawing. Enter again builds it |
| Change the height | Shift and wheel, or Q and E. You can also type the height in the panel |
| Change a drawing | Drag a handle. Ctrl and click adds one, Backspace removes one |
| Continue an existing track | Start or end in a green ring. Hold Alt to switch snapping off |
| Make a switch or a passing loop | Start or end a track anywhere on another track. At the same height, tracks can also cross |
| Place signals | G, then click beside a track. The signal is for trains that have the mouse on their right. Right click removes it |
| Compare versions | "Compare" keeps this version and lets you change a copy |
| Brush size | Shift and wheel |
| Let time run, follow the train | Space, F. Press F again to stand beside the track |
| Test train | T, only in a Creative game |
| Undo, redo | Ctrl Z, Ctrl Y. Undo works until time runs |
| Save, load | F5, F9. The game is in `Saved Games\Riverfold`, in your user folder |
| Hide the panels, frame times | F2, F3 |
| Help | H. Every button shows its name and key when the mouse is on it |

## A short playtest

1. Press 2. Click a few times from the fields south-west of Hill Farm, over the river, to the south bank opposite the old mill. Press Enter. Keep the first 170 m and the last 150 m straight, and stay within 200 m of the farm and of the mill.
2. Red stretches are too steep or bend too sharply, and the panel says how to fix them. Set the heights a little lower with each handle toward the river. Press Enter to build.
3. Press 3. Build a station near the farm and one opposite the mill. On a climb of up to 3%, the track and the earth under the platform are levelled for you, and the panel shows what that costs. Press 4 and build a depot at the end of the line near the farm.
4. Press Buy train. Add Hill Farm and Old Mill to the orders, and press Go and then Space.
5. The train waits for a full load, crosses the bridge and unloads. The mill pays when the grain has been unloaded. Open the ledger and the news.
6. Press F5 while the train is on the bridge. Wait for the payment, press F9, and see the same payment again.

### A bus line

1. Start a new map and go to a large town. Press B and click on two streets that are connected, a few hundred metres apart.
2. Press C and click beside a street to build a depot. Buy a bus there.
3. Add both stops to its orders, press Go, and then Space. People come to a stop once a bus has called there.

### Two trains on one line

1. Pause with Space. Press 2, click on the track, click twice beside it, about 10 m away, and end on the same track further along. Press Enter. The loop must be longer than your trains, and the switches cannot be on a bridge.
2. Press G and place a one-way path signal near the end of each side of the loop, one for each direction.
3. Click the depot, buy a second train, and give it the same orders. The trains wait for each other in the loop. Blue lines show the track that is kept free for a train.

## Tests

`build\bin\riverfold_tests.exe geometry`, `map`, `generation`, `world`, `income`, `economy`, `level` and `rail` test the rules without a graphics card.
`tools\playtest.cmd` starts the real game and plays the acceptance tests with a simulated mouse and keyboard. It takes about seven minutes, and puts reports and pictures in `screenshots`.

See [docs/FOUNDATION.md](docs/FOUNDATION.md) for what comes from OpenTTD, which revisions are used, and the licences.
