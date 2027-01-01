# Riverfold on Unreal Engine 5.9

A map of 32 x 32 km with rivers, lakes, towns, industries and farms, where the player shapes the land and draws roads and curved tracks freely.
Everything in this folder is written new. No code or data from OpenTTD or from the older `riverfold/` folder may be copied here.

- `Sim/`: the rules (land, roads, tracks, trains) in plain C++20, without Unreal. `Scripts/sim.sh [PART...]` builds and tests them.
- `Docs/borders.md`: the borders between rules, picture and controls.
- `Docs/atmosphere.md`: light, weather, seasons, sound and music.
- `Docs/mac.md`: a Mac: what it needs, the steps, and what is not tried yet.
- `Docs/two-computers.md`: an evening with a PC and a Mac together, step by step.
- `Docs/linux.md`: a version for Linux, made on Windows.
- `Docs/scripts.md`: stories and rivals written by players, with examples in `Scripted`.
- `Game/`: the Unreal project. It compiles the same rules. The commandlet `RvMakeAssets` makes all models and materials from code, `-RvArt` only the pieces of `Art/`.
- `Art/`: houses, gardens and trees from pieces, see its own README.
- `Scripts/dev.sh`: `build`, `assets`, `shots NAME`, `package Development|Shipping`, `test NAME [-RvLumen=0|1] [-RvKeys -RvYear=1950] [-RenderOffscreen]` (the click test needs 1950 for its helicopter).
- `Scripts/slow.py TEST.csv`: the slowest frames of a test.

Needs Unreal Engine 5.9 and Visual Studio 2026 with the C++ tools 14.50.

## Controls

W A S D move (Shift: faster), wheel zooms to the mouse, right mouse or Q / E turn, the middle mouse button pulls the land along, T follows the chosen train, H returns to the town, L switches Lumen, Tab looks straight down. F1 opens the help, at the page about the tool in the hand; Shift + F1 opens the window with all keys, where each can be changed; the mouse, the edge of the screen and its speeds are in the settings (Ctrl + comma, or the window Game).

| Key | Tool |
|---|---|
| 1 2 3 4 | Raise, lower, smooth or flatten land. Ctrl + wheel changes the brush |
| 5 6 | Draw a road or a track: click the start, click on. Hold the button on the start and pull to choose the direction to leave in. Hold the button on the end and pull to aim the end: the piece then arrives in that direction, as an S-bend when needed, and is built when you let go. R / F or Ctrl + wheel changes the height of the end, X switches straight and smooth, G lays an even slope with tunnels and bridges, B chooses the kind of bridge, right click or Esc stops. For a road: K chooses the kind (street, country road, avenue, highway, tram track, and after the last one a canal, which gets its locks by itself), O makes it one way, Y gives it tram rails |
| 7 | Station: click one end of the platforms, then the other. R / F changes the number of tracks, X puts it beside an existing track. B changes the kind: a bus stop or a truck stop (click on a road), a yard with bays for buses or trucks (R / F changes the number of bays), a dock for ships in three sizes (click on a shore), or an airport: a grass airstrip, a town, city or international airport, or a field for helicopters without or with a hangar (click on flat, open land; R / F turns the direction of flying, C puts the terminal on the other side). A click on a hangar opens its window: buy an aircraft there and click on its airports |
| 8 | Depot: click on the end of a track. Then choose the vehicles of a train, buy it, and click on its stations. B changes the kind: a depot for buses and trucks or one for trams (click beside a road; a tram depot needs a road with rails), a shipyard (click on a shore) or a buoy (click on open water). Buy a vehicle or a ship there and click on its stops or docks |
| 9 | Signals: click beside a track, or pull along it for a row. V changes the kind, C makes the track one way, X puts one for each direction |
| 0 | Trains: list, orders, start, stop, turn, pass a red signal, sell |
| Delete | Remove a road, track, platform, depot or house |
| Click | On a train, depot or station: its window. On an industry, a town building or the name of a town: its window |
| F2 F3 F4 F6 F7 | Windows for money (with the loan), towns (with what the council does for money), industries, stations and news. The buttons below the money do the same. The wheel moves a long list, Esc closes |
| N | Names of towns and stations on the map, on or off |
| Ctrl + Z | Undo |
| F5, F9 | Save, load. The game also saves itself every ten minutes |

Important news comes as a page of the newspaper at the right, and goes away by itself.

Aircraft roll over the lanes, take off, fly with their shadow, land and stand at their stands, where stairs and trucks come to them; T follows one into the air (`shots NAME -RvAir -RvYear=1975` builds an airport of each size and flies two aircraft and a helicopter, with `-RvAirStand` they wait at a stand). Not there yet: the white line where vehicles wait at traffic lights, a hall over a yard with bays, oil rigs, lamps and white trails of aircraft, changing an airport that stands. Lock gates open and the water rises for a ship, and a canal with raised ends crosses a valley on an aqueduct (`shots NAME -RvCanals -RvAqueduct`, and `-RvLockDemo` for an open lock). For now the company may go below zero (`-RvLimit` switches the limit on).

In the track tool, K chooses the kind of track that exists in that year: plain, electric with masts and wires, monorail (from 1984) on a beam, and maglev (from 2010) on a guideway. Each kind carries only its own trains, which lean into the bends with their track. A switch of a monorail bends its whole beam to the leg that a train has claimed, where two beams cross the one that is needed comes up, and at a road the beam lies in the asphalt until the arms are down (`shots NAME -RvWays -RvYear=2015` builds each kind with a depot, a road, a crossing and a switch, and runs a train on it; with `-RvWaysStill` the trains stay inside).

Sound, the hour and the weather come from the rules in `Sim` (`rv/sound.h`, `rv/weather.h`). The game plays the voices near the camera, turns the sun and the moon, and shows clouds, rain, snow, mist and lightning. Streets get wet, snow stays on the ground, and lamps and windows go on in the dark; the 24 lamps nearest to the camera also shine on the ground. F8 lists the recordings by others that must be named (`Scripts/credits.py` makes that list from `Sound/CREDITS.md`). `Scripts/dev.sh assets -RvSounds` brings in the sounds, which are not in git. Tests and pictures keep a fixed sky unless they get `-RvSky`; then `-RvHour=21`, `-RvFine`, `-RvRain=0.8`, `-RvSnow=0.7`, `-RvMist=1` and `-RvWhite=0` choose the hour and the weather. `Scripts/dev.sh listen NAME` takes pictures with sound, very soft, and writes what plays to the log.

`shots NAME -RvTrains` builds two lines that cross, lets two trains collide and takes pictures of it.

`shots NAME -RvSpans -RvYear=2010` shows all bridges and some tunnels.

`shots NAME -RvGround` looks at grass, track and road from eleven fixed places, to compare before and after a change: also a track from far away and a crossroads. `shots NAME -RvRoads -RvYear=1975` looks at the traffic on a street, a country road and an avenue, and builds a depot, two bus stops, a yard with bays, a bus that drives between the stops, tram rails and traffic lights. `shots NAME -RvShips` builds two docks and a shipyard at the nearest shores and lets a ship sail between the docks. `shots NAME -RvCanals` digs canals near the home town until one has a lock and looks at them. `film NAME` flies and zooms the camera for 44 seconds, saves every frame and lists the frames in which a square flashes: a frame with more than 60 cells is a real fault, fewer is a forest that moves fast. `test NAME -RvSlow` writes every long frame in the log, with the part that took long. `shots NAME -RvSheets` shows every window.

Options for the start: `-RvYear=1850..2100`, `-RvRegion` for the old test region, `-RvMap=SEED -RvClimate=0..3 -RvRelief=0..3` for another map.

More tools since the fourteenth version: J in the road and track tools asks for a bridge that opens for ships where the line crosses water. V chooses what lies beside a new road or track: rows of trees, paths, a tramway, or building plots where the town builds first. In the station tool R and F go down to one bay, which is a bay beside the lane, and Y gives a yard with more bays its tram rails. While giving orders to an aircraft, Ctrl and a click makes a point to fly over. A click on the train or ship that is already chosen sounds its whistle or horn. M or the button with the map opens the map window: eight views with a legend, the wheel zooms, pulling moves the land or (at its head) the window, and a click goes there and opens the window of what is there. The button Companies lists the other companies, with switches for their trains on your tracks and their vehicles at your stations, and a button to buy one. New maps have lighthouses and transmitters, and at night the nearest lighthouse sweeps two beams over the land. Test switches: `-RvLay`, `-RvPlots=N`, `-RvLeaf`, `-RvLeafUp=0.7`, `-RvAirPoint`, `-RvMark`. Pictures of the map window: `-RvShots -RvMapWindow`.

## Measured on 2026-12-26

RTX 5060 Ti, i9-12900, 3440 x 1440 (drawn at 67% and scaled up by TSR), test of 80 seconds that also shapes land and draws roads and tracks, with nothing else running.

| | fps | 95% of frames | 99% of frames | longest frame |
|---|---|---|---|---|
| Lumen on, new town buildings, real trains and a burning wreck (2026-12-27) | 80 | 16.0 ms | 18.0 ms | 22.5 ms |
| The same with windows for money and towns, new grass, the round track bed and the worn strips beside lines (2026-12-28, version to play). The version before it gave 77 fps in the same minutes | 78 | 17.2 ms | 19.0 ms | 24.7 ms |
| The same with cars on the roads, painted lanes and the three repairs of 2026-12-29 (version to play) | 75 | 16.5 ms | 20.5 ms | 24.0 ms |
| The same with depots, stops, yards, traffic lights and tram rails (2026-12-29, version to play) | 74 | 17.1 ms | 20.4 ms | 25.6 ms |
| The same with ships, locks, aqueducts, airports and aircraft (2026-12-29, version to play) | 79 | 15.7 ms | 19.2 ms | 23.2 ms |
| The same with the build bars, several windows, own MP3s and the buildings of the worlds (2026-12-30, version 28) | 81 | 15.2 ms | 17.9 ms | 22.5 ms |
| The same with the paper windows, the evening, near things, night lights and shores (2026-12-30, version 29) | 79 | 15.8 ms | 18.4 ms | 22.4 ms |
| The same with playing together and only the build bars (2026-12-30, version 30) | 80 | 15.3 ms | 17.8 ms | 167.5 ms, once: the first piece of road waits for a pipeline of the graphics card; else 21.2 ms |
| The same with the crash report of its own and the first road made ready (2026-12-30, version 31) | 79 | 15.5 ms | 19.8 ms | 397.8 ms, once in the fast flight of the first run; the second run 22.6 ms |
| The same with the first part of the balance and loading for rivals (2026-12-30, version 32) | 77 | 16.7 ms | 19.6 ms | 404.6 ms, once in the fast flight of the first run after packaging |
| The same with choosing vehicles on the land and the second part of the balance (2026-12-30, version 33) | 75 | 16.4 ms | 19.4 ms | 24.1 ms. The second and third start stuttered in the first minute (56 and 59 fps, 99% 104 and 79 ms), the first, fourth and fifth did not; the cause is not known |
| The same with the wind in the grass, the banks, the great works and the lookouts (2026-12-31, version 37; 35 and 36 were not measured) | 85 | 15.1 ms | 17.9 ms | 21.7 ms. In turns with version 33 on the same morning: 33 had 77 and 76 fps. The very first start after packaging: 73 fps, 42 s of loading for 2786 programs of the graphics card, and one frame of 958 ms while a road was drawn |
| The same with four levels of quality, growing industries and only the changed tree or house sent to the graphics card (2026-12-31, version 38, its second start) | 80 | 16.0 ms | 18.8 ms | 22.5 ms. The very first start after packaging: 81 fps, 28 s of loading for 2944 programs of the graphics card, one frame of 418 ms after loading. A full world of 2020 at the highest level: 69 fps, 95% 20.2 ms, longest 58.9 ms |
| The same with land beyond the edge of the map, deeper daylight and a Medium level that flies smoothly (2026-12-31, version 39, its second start) | 81 | 15.6 ms | 20.0 ms | 23.7 ms. The very first start after packaging: 81 fps, 28 s of loading for 2736 programs of the graphics card, one frame of 412 ms after loading. A full world of 2020: 70 fps at the highest level (95% 20.2 ms, longest 66.1 ms), 98 fps at Medium, 141 fps at the lowest |
| The same with the buildings, stops and shipyards of each world, and a sea that goes on to the horizon (2026-12-31, version 40, its second start, with another program on the graphics card) | 82 | 15.6 ms | 18.7 ms | 23.3 ms. The very first start after packaging: 81 fps, 41 s of loading for 3357 programs of the graphics card, no long frame after loading. A full world of 2020 with the Development package: 66 fps at the highest level (95% 21.2 ms, longest 42.9 ms). The Shipping package at the lower levels, measured in turns with version 39: 137 fps at Medium (39: 140), 195 fps at the lowest (39: 195) |
| The same with people who get on and off, worn walls, vines, birds and deer (2027-01-01, version 42, its second start) | 86 | 14.7 ms | 17.8 ms | 21.7 ms. The very first start after packaging: 80 fps, 28 s of loading for 2679 programs of the graphics card, one frame of 406 ms after loading. A full world of 2020 with the Shipping package, measured in turns with version 40: 80 fps at the highest level (95% 18.2 ms; 40: 80), 138 fps at Medium (40: 136), 197 fps at the lowest (40: 197) |
| The same with buildings of each world and decade, station squares and a quarter more trees (2027-01-01, version 44, its second start) | 77 | 16.4 ms | 19.5 ms | 24.1 ms. The very first start after packaging: 77 fps, 30 s of loading for 3043 programs of the graphics card, one frame of 405 ms after loading. A full world of 2020 with the Shipping package, measured in turns with versions 42 and 43, twice: 74 to 75 fps at the highest level in all three (95% 19.0 to 19.4 ms), 125 to 128 fps at Medium in all three; in 44 the fewest frames over 25 ms. With 2 GB of the graphics card for the game at the lowest level: 131 fps, but nine frames over 50 ms; with 5 GB nothing is lost |
| Lumen on, first real map (The River Bend) | 84 | 15.6 ms | 17.6 ms | 26.9 ms |
| Lumen off, first real map | 99 | 13.1 ms | 14.3 ms | 18.7 ms |
| Lumen on, town of 336 houses | 85 | 14.6 ms | 16.3 ms | 21.2 ms |
| Lumen on, 1,016 houses (`-RvStreets=34`) | 86 | 14.5 ms | 15.8 ms | 22.3 ms |
| Lumen off, 1,016 houses | 98 | 12.8 ms | 13.9 ms | 21.2 ms |

Look for `Ensure condition failed` in the log after a test: each one freezes the game for half a second.
