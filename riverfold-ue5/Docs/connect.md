# Connecting the windows to the game

For the thread that builds `Game/Source/Riverfold`. State: the game at c91500633 (9ycqxj), `Ui` at the commit of this file (69k0le). Read by looking at the code; nothing here was tried in Unreal. **Begin with the list below**: most of groups 1 to 5 is written now. Each group is one version for a player, and what shares work stands together. Details are in the guides that are linked.

**What the game has now.** `RvSheets.cpp` draws one window of `Ui` at a time, opened as `Fleet` with F10, and `World->WantSheet` makes it. It draws `Text`, `Facts`, `Buttons`, `Table`, `Strip` and `Graph`, and asks for a text, a number, a choice, or yes and no. All else goes through the game's own windows (`RvMoney` to `RvNew`) and its own order panel for trains.

## What needs a look in the real game

Everything below is on claude/project-thread-69k0le after 0585ce2e1 and b1b79bc77 were joined, and **was never built in Unreal**. It was read by Clang with stand-in headers, so names of our own code are right; names and rules of Unreal are only as sure as Epic's documentation. Most risky first. Take it as one batch: the pieces use each other.

| | What | Where | How it can go wrong | Look at |
|---|---|---|---|---|
| 1 | **The texture of the paper** ([page.md](page.md)). One texture of 2048, or 3072 from about 1570 pixels high or with large texts. New icons and letters go in with `UpdateTextureRegions`, windows are `FCanvasTriangleItem`s that stay from frame to frame. | `RvPaper.cpp` BeginPaper, EndPaper, DrawMesh | Empty or black windows: the texture is not there yet, or the update comes after the drawing. Letters too thin or too thick: gamma of the vertex colours. Fuzzy: not on whole pixels. | Any window in the first second after loading. The same window at 80 and 150 per cent. Press Dark and Light. |
| 2 | **Clicks in the windows.** Every click now comes from the page: `Page.hits` becomes `Buttons`, `UiActs`, `UiNeeds` and `UiSpots`, and the last one that fits counts. | `RvPaper.cpp` DrawPane | A button does the thing of its neighbour, or nothing. | Your click test of the bus line. Then a menu, a field for a name, yes and no, the arrows of a number, a row of a table and the button in that row. |
| 3 | **Bars that are pulled** (volume) and windows that scroll. Pulling sends the value while it goes; what costs money waits until the button is let go. The wheel moves the long list when the mouse is over it, and the window elsewhere. | DrawPane, `UiSlides`; `Play` in `RvPlayer.cpp` | The land turns or a tool builds while a bar is pulled. | Volume in Settings; Settings at 150 per cent; the wheel over the list and over its buttons. |
| 4 | **The time of a frame** with five windows open. A big window is about 2,200 rectangles, so 4,400 triangles through the canvas. When that is too slow: the same triangles in a mesh of Slate, or one render target for each window that is only drawn when it changed. | `stat unit`, 3440 x 1440 | Below 60 fps. | Fleet, orders, graphs, station and the railway bar at once, mouse still and mouse moving. |
| 5 | **The own windows are gone**: company, money, towns, industries, stations, news, vehicles and depots all open in the windows of the library, also from a click on the land. | commits 24c8162b4, 7f5004404 | A click opens nothing, or the wrong thing. | Each button at the top; a click on a town name, station, house, industry, depot, train, bus, ship and aircraft. |
| 6 | **Keys, mouse and dragging** (group 4): one list of keys, own keys, scrolling at the edge, pulling rows. | `RvKeys.cpp`, 709931a80 | Two things on one key, or a key that is dead while a window asks something. | `-RvKeys`. Another key for "Map". Pull a vehicle into a group. Right button: turn; middle button: pull the land. |
| 7 | **The map window** (group 5) with its views. It is made on a worker. It replaced your `DrawChart`; your repair of the mirror image is in it in its own way (e97ff0e57). | `RvMap.cpp`, d26a6a10c | Mirrored again, or its click goes to the land behind it. | `-RvMapLook`; click on a town at the edge; zoom while the game runs four times as fast. |
| 8 | **All other panels of the game on paper**: money, menu, music, keys, new game, saved games, road and station panel, messages, credits. Their texts now use Nunito, through `DrawText` and `GetTextSize` of `ARvHud`, which hide those of `AHUD`. | `GRvInks`; `PaperBox`, `ClayButton` | A text wider than its panel, because Nunito is not as wide as Roboto everywhere. Light text on light paper where I missed a colour. | Each of them once, light and dark. |
| 9 | **Words beside the mouse and marks** (group 3, points 4 and 5): the price before removing, measurements, claimed track, money that floats up. Both `DrawTip` and `DrawSeen` now use the same note. | `RvTips.cpp`, a55077932 | The rules are asked while a step runs: `Glance` waits after one second. | Remove a road; raise land; a signal in the hand; a train that arrives with cargo. |
| 10 | **Faces and pictures of stories**; the best results of all games in `Saved/best.txt`. | `RvFaces.cpp`, 5a2eb0e75 | A face stays empty: it is made on a worker. | Company, Face; a scenario with a picture. |
| 11 | **Choices that stay after a restart**: size, dark, songs, names over the land. | `TextOfLikes` in `RvKeys.cpp` | Not kept, because a test runs: tests never change the settings of the player. | Dark and 125 per cent, then start again. |
| 12 | **Whole lines with the real mouse**: bus, truck, train, tram, ship, aircraft, built with buttons only. The same clicks work without Unreal. | `RvLineTest.cpp`, [bars.md](bars.md) "Whole lines" | The report names the button that is missing or covered. | `-RvKeys -RvLines -RvTest=lines -RvMap=7 -RvSize=8 -RvYear=1960 -RvRivals=0`, then the same with `-RvOnlyBars`. When both pass: `bOldTools` to false. |
| 13 | **The window for a new game** now comes from the shelf too (`Window::NewGame`, `rvui/start.h`), with a small map of the land and all choices for land, water, towns and rivals. The own window `RvNew` and `FRvNewGame` are gone. | `RvShelf.cpp`: `WatchSketch`, `DrawImage`, `StartNew` | The small map stays empty, or stands on its head: north is at the top and the west at the left. The menu becomes slow while it draws (it works in the background). "Start" uses other rules than the windows say. | Main menu, "New game". Change the climate, the size, the number. Start, then compare the coast with the large map. `-RvKeys` looks at it as well. |
| 14 | **Screen and speed**, and what is kept for other games: designs, faces and scenarios. | `RvScreen.cpp`; `KeepUi` in `RvSheets.cpp`; `Saved/Kept`; [likes.md](likes.md) | A choice does nothing, because Unreal sets it back later. The window has a strange size on a second screen. | Settings, "Your choices", down to "Screen and speed". Then "Your face", "For other games", and take it in a new game. |
| 15 | **Typing in a field.** Letters come from the keyboard of the player, with accents and other alphabets, and a held key repeats. Numbers can be typed as well, and Ctrl+V pastes. `URvViewport` takes the place of the viewport of the engine. | `RvViewport.cpp`; `TypeUi` in `RvSheets.cpp`; `DefaultEngine.ini`; the rules are in `rvui/field.h` | Nothing is typed: the line `GameViewportClientClassName` is not read. A letter comes twice. The key that opened the window stands in the field. | A company called "Köln Łódź"; hold the key that takes letters back; type a number of a world; a loan. While a menu is open, click in another window and on the land: the menu closes. |
| 16 | **A world from a picture**, and picking a file inside the game: the folder `Files` beside the program, as `MP3`. A PNG of heights, but also the text of a story and the picture of a page of a story, which could not be chosen at all before. | `LookForFiles`, `GiveUi` in `RvSheets.cpp`; `RvFilesFolder` in `RvShelf.cpp`; `rvui/heights.h`, `rvui/files.h`; [windows.md](windows.md) | The folder does not open, or cannot be made. A very large picture (8,192 points) holds the menu for one to two seconds. | New game, "From a picture": without a file, then put a PNG there while the question is open. Turn it, change the water and the highest place, start. |
| 17 | **Reports** after a bad end, only on the own computer: [reports.md](reports.md). | `RvReports.cpp`; `RvEvening.cpp` | A report after a good end: then `Shutdown` is not reached on some way out. Try the button, the cross of the window, and Alt+F4. A second game at the same time takes the file of the first one. | End the game in the task manager, start again: the window opens once. Type `debug crash` in the console of a Development build, and look for the text of the engine in the report. |
| 18 | **The size and place of windows** are remembered. Pull the corner at the right below, or the head: near an edge or another window it clings. | `DrawPane` in `RvPaper.cpp`; `KeepFrame`, `FramesBack` in `RvSheets.cpp`; [likes.md](likes.md), point 7 | A window jumps in its first picture, or lies outside the screen. The corner does not let go. A window that was pulled small shows nothing. | Pull Fleet wider and lower, close it, open it, start the game again. Another size of the interface, another size of the game window. Settings, "Places of the windows": all back. |
| 19 | **The newspaper** in three prints, with a picture of the place from the air, a portrait or an icon. It uses the lens after those of the small views: `LensFor(RV_PANES + 1, ...)`. | `RvPress.cpp`; [news.md](news.md) | The picture stays empty, black, or is upside down. A jerk when a page opens, because 14 pictures of 840 x 400 are made in a row: then fewer in `PRESS_SHOTS`, or `-RvNoPress`. | A page before 1930, one before 1986 and one after it, with a place, a manager and a new vehicle. `stat unit` while it opens. |
| 20 | **Percentages above vehicles** at a stop, within 900 m. | `RvTips.cpp`, `rvui::Filling` | Too many of them, or far from the vehicle. It asks the rules three times a second (0.04 ms in a large test world). | A busy station from near and far; the switch in Settings, and the key for names. |
| 21 | **Advice** in a small window, and **the yearly books** at New Year. | `WatchWorld` in `RvWindows.cpp`; `NextAdvice` in `RvWorld.cpp` | A window in the way of the hand while building. It comes again although it was closed. | Take a piece out of a road that a bus uses and wait. Run fast over New Year, also with the switch off. |
| 22 | **The face of who refuses** beside the message. | `Tell` in `RvPlayer.cpp`; `rvui::RefusedBy` | The wrong company, or a face where nobody refused. | Build over the track of a rival. Then something without money: no face. |
| 23 | **The land as a picture** (Photo, "Heights"), and how long a tip waits. | `KeepUi` in `RvSheets.cpp`; `RvTips.cpp`, `RvPlayer.cpp` | The game stands still for a moment: 0.15 seconds in a test without Unreal. | Keep the land, then New game, "From a picture": the same hills. |
| 24 | **No long frame at the first road**: a thick line and a picture are drawn once while loading. After version 37 the programs of all our pieces are asked for as well, without drawing them. | `Load` and `DrawAll` in `RvPlayer.cpp`; `AskPrograms` in `RvWorld.cpp` | Any other material than `DefaultLightFunctionMaterial` in the list, or a frame that waited. | `dev.sh first`, see [next-build.md](next-build.md), "The first road". |
| 25 | **Clicks of a guest** wait until the host has answered the one before. | `DoClick`, `DoLater`, `UiMustWait` in `RvSheets.cpp`; `UseHand` for Add stops; [windows.md](windows.md), "Clicks of a guest" | A button that does nothing, or a click that comes seconds later. | The test with two programs: no "There is only one stop." any more. As a guest press "Remove" twice quickly in the orders: both go. |
| 26 | **The console and the inspector for makers**, both behind a switch that is off. | `RvMakers.cpp`; `EndUi`, `DrawPane`; `DefaultInput.ini`; [makers.md](makers.md) | The console of the engine opens as well, or the letter of the key stands in the line. Keys of the game work while somebody types. The wheel also moves the camera. | Switch it on, press the key left of the 1, `help`, `companies`, `go` with the name of a town, `log on`. Ctrl+I over a moving train: the window stays with it. Copy as text, and paste it in another program. |
| 27 | **Choosing in the world**: an outline under the mouse, a click, two clicks, a box, Ctrl and a click. | `RvSelect.cpp`; `UseTool`, `Play`; [windows.md](windows.md), "Choosing in the world" | The outline does not lie around a train on a bridge or an aircraft in the air, or lags behind it. The click opens something other than what had the outline. A pulled box also turns the camera or draws a tool. Flying over a town costs more than 0.3 ms a frame. |
| 28 | **Colours on the land** (see through, "Colours"). First `RvMakeAssets`: `M_Wash` is new. | `RvWash.cpp`; `UpdateWash`, `MakeWash`; [windows.md](windows.md), "Colours on the land" | The colours flicker with the land, lie over houses, or end at a straight edge near the camera. More than 0.5 ms a frame while flying. | Each of the colours over a town and over hills, from 200 m and 3 km. Build a road under them. None again: nothing is left on the land. |
| 29 | **While drawing:** how long the ride takes, and marks on the land. The key "Only show the price" (left Alt) with every tool. | `RvTips.cpp`; `OnlyPrice` in `RvSelect.cpp`, asked in `RvPlayer.cpp`, `RvSheets.cpp`, `RvTrains.cpp` | Alt builds something after all, or the tool stays stuck after it. The time jumps while the mouse moves. | Hold Alt and click with a road, a station, a signal, a bulldozer and trees: a line with the price, and the money stays. |
| 30 | **Drawings for later, own favourites, a house in Creative.** | Only `Ui`: [tools.md](tools.md), "Draw now, build later" and "Own favourites" | A planned line that looks as if it was built. | Plan three pieces, save, load, build them. Keep a station of 8 wagons as a favourite and take it in another game. |
| 31 | **Rolling up and pinning windows.** | `HeadClick`, `CloseUi` in `RvSheets.cpp`; `RvPaper.cpp`; [windows.md](windows.md), "Windows that stay" | Two clicks also move the window. The pin takes the click of the cross. Escape closes a pinned window. | Roll three windows up, pin one, press the key that closes all. |
| 32 | **How long everything takes**, for makers. | `MeasureFrame`, `RvSpent` in `RvWorld.cpp`; [makers.md](makers.md) | Numbers that do not fit `stat unit`. The game is slower with the switch on than off. | Open it beside `stat unit`; fly into a town and see which part the slowest picture names. |
| 33 | **The name of the rules** instead of that of the program, so that the server without a picture can be joined ([server.md](server.md)). | `NameRules` in `Riverfold.Build.cs` writes `Private/RvRulesName.gen.h`; `ProgramName` in `RvEvening.cpp` | The file is not written, or everything is built again each time. | Build twice: the second time nothing is compiled. The number in the file is that of `rules_name Sim HEADER`. Then start `rv_server` and join it. |
| 34 | **Looking after a server from the console**: `server password`, then `server help`. | `EnterConsole`, `SeeMakers` in `RvMakers.cpp`; `Answered` in `RvEvening`; [server.md](server.md), "From inside the game" | The password is readable while typing, or stands in `Saved/Console.txt`. The answer does not come. | Start `rv_server` with `Commands in the game = yes` and `password managers`. Join it, type both, look into the file with `log on`. |

New wrappers: `UiPage.cpp`, `UiPaint.cpp`, `UiTrial.cpp`, `UiStart.cpp`, `UiKept.cpp`, `UiHeights.cpp`, `UiFiles.cpp`, `UiBlackBox.cpp` and `UiNotes.cpp`. New headers of Unreal since then: `GameFramework/GameUserSettings.h` and `Scalability.h`, both of the module Engine. New headers of Unreal: `CanvasItem.h`, `TextureResource.h`, `Misc/ScopeExit.h`, `Engine/GameViewportClient.h`, `HAL/PlatformApplicationMisc.h`, `RHIGlobals.h`, `CoreGlobals.h`, `Misc/App.h`. One new module, for pasting: `ApplicationCore`.

**Left out on purpose.** `DrawView` in `RvPaper.cpp` is the place for the picture of a camera in a window (group 7): now a dark rectangle. Pictures of saved games come with group 6. Translations: set `say` in `PaperLook`, and all windows follow. The test `ClickBar` looks for its button where it was drawn: a button that a scrolled window hides is not found.

**When something is wrong with the look:** if a picture made by the tests shows it too, it is in `Ui`: send me the window and I repair it. If not, it is in `RvPaper.cpp`.

## Before the first group: wrappers

`ArtFace.cpp` is there since group 2. Files in `Ui/src` that had none: `drag`, `frames`, `keys`, `likes`, `loop`, `measure`, `mouse`, `own_music`, `saves`, `song_file`, `style`. Each like `UiFleet.cpp`. `song_file.cpp` includes `../third/dr_mp3.h`, which needs no wrapper. Saves become version 8 with this join; older ones still load.

**Check:** the game builds, F10 works as before, and a saved game of the last version loads.

## First of all: the build bars

Depots, stops and signals had only letter keys, and players did not find them. [bars.md](bars.md) has one bar for each kind of transport with a small window for the choices. New wrappers: `bars`, `draw`, `place`. New names in the rules: `Neighbours` in station.h.

**Check:** a player who knows no keys builds a bus depot, a stop and a railway station, and finds everything on a button.

## 1. One shell for every window

After this every window can open, so do all of it at once. Guides: [windows.md](windows.md) "For the game", [likes.md](likes.md).

| What | How |
|---|---|
| Taste | Before each `Make`: `ask.taste` = a shared copy of `GRvTaste`. In `DoUi`: when `act.taste` is there, take it, and write it to the settings file. Without this, half of `Settings` is missing. |
| The rest of `Act` | `each` is there. Missing: `with_new` (commands with the id of the last result), `quiet`, `look->follow`, `keep`, `next_song`, `last_song`, `pause_song`, `open_music`. `run` and `shoot` come in groups 6 and 7. |
| Questions on the map | `Need::Place`, `Vehicle`, `Station` and `Area`: hide the question, wait for a click in the picture, then `DoUi(UiAsked.Do(given))`. `Vehicle` can also be a click on a row, and can have `options` beside it. Now it says "comes in a later version". |
| `Need::File`, `Need::Key` | The file window of the computer, and `Keyboard::Catch` (group 4). Until then: grey. |
| Letters | A field takes only A to Z, digits, space and hyphen. Use the characters that Windows sends (`InputChar`), so that é, ü and € work. |
| Numbers | `TextOf(input, number)` in place of the own text. A slider: `number` between `least` and `most`. |
| Orders | `DoUi` sends trains to the own panel and refuses the others. Open `Window::Orders` for every kind, and take the own panel away. |
| More than one window | A list of open `Ask`s in place of one, each with its own sheet. `Frames` says where each opens and keeps it: likes.md, point 7. Make the ones for which `Slow(window)` is true on a worker. |
| The look | Written: [page.md](page.md), and the list below. |

**Check:** in `Fleet` choose a vehicle and open it, rename it with "é", copy it with a click on another vehicle in the land, open its orders (also of a ship), move one up, close all, load the game: the windows open where they were.

**Own MP3s** can go into any version, because they touch only `RvSound.cpp`. Joris asked for them, so I advise to take them along here: [atmosphere.md](atmosphere.md), "The player's own music". One `OwnMusic`, `Look()` on a worker, `taste.mine`, `Take(taste)`, `OwnOf`, `Feed`. The buttons are in `Window::Music`. **Check:** copy a song into `MP3` while the game runs, choose "My music", hear it, delete the file, hear the next one.

## 2. The windows in the place of the own ones

**Written on 2026-12-30 on claude/project-thread-69k0le, but never built in Unreal.** Only what the table says about `RvGame` is still partly to do: its list of saved games waits for group 6, and `RvNew` stays until then too. What is different from the table, and why:

- After building a depot nothing opens. A message says to click on it.
- The button for trains opens the list of vehicles. Only the test region still has the old train tool.
- Escape closes the window on top before it opens the main menu.
- Faces, pictures of stories and the list of best results are in `RvFaces.cpp`. A face is made on another thread and shows an empty frame until then. A story's picture must be a PNG of at most 4096 by 4096. The best results are in `Saved/best.txt`, at most 200 of them are read.

Almost only opening them. For each: the button on the bar, the key, and the click in the picture.

| Now | Then |
|---|---|
| `RvMoney`, `RvFirms` | `Company`, `Books`, `League`, `Graphs`, `Subsidies` |
| `RvTowns`, `RvOneTown` | `Towns`, `Town`; a click on a house: `AboutBuilding` |
| `RvWorksList`, `RvOneWorks` | `Industries`, `Industry` |
| `RvStations` | `Stations`, `Station`; a click on a sign: `Station` |
| `RvNews` | `News`; the newspaper itself stays. After each click `WishOf(ask, group)` to `NewsDesk::choice` |
| `RvGame` | `Settings`, `Story`, `Rivals`, `Creative`, `Scenario`, `Scripts`. The list of saved games stays until group 6: `Window::Saves` needs the `GameLoop` |
| depots, vehicles | `Shed`, `Shop`, `Vehicle`, `Groups`, `Replace`, `Times`, `Models` |
| nothing | `Here` with "What is here" (`HereAt(ask, p)`), `Waypoint`, `Page` when `Tale().careers` has an open one, `Final` after `NewsKind::Final` or `GameOver` |

In the main menu there is no world: `Make(shelf, ask)` and `Do(shelf, command)`, see windows.md, "The game itself".

Faces and pictures of stories come here: `Cell::face` with `DrawFace`, `Cell::picture` as a PNG.

**Check:** every button on the bar opens something, every click on a house, station, vehicle, depot and industry opens the right one, and the own windows are gone. Then remove their code.

## 3. Tools, orders on the map, and words beside the mouse

One loop for all tools, so take them together. Guide: [tools.md](tools.md).

1. `Hand`, `Use` in each frame, `Think` on the worker of `MakePlan`, `Panel()` beside the mouse, `marks` over the land, `Cancel`, `Wheel`. With `hand.ask.taste`.
2. `Window::Tools` on the bar gives all of 301 to 316: changing tracks, roads and bridges, clearing, crossings, slopes, trees, land, signs, rivers, airports, waypoints.
3. `AddOrders` (318) is such a tool too: the button "Add stops" in the order window. Route and numbers come as marks.
4. **The same words for the own tools**: `TipOf(plan)`, `TipOf(station plan)` and `TipOf("Depot", ok, problem, where, cost)` give a `Preview`. Show its `Panel()` beside the mouse in place of the help line of the station tool, the problem text of a road, and the rows of numbers at the right side. The drawing of the heights can stay. For the brushes to raise, lower, smooth and flatten: `AtBrush(land, p, radius).Rows()`. Tools.md, "Measurements".
5. In the own tools: `Removal` for the price before removing, `Served` for who a new station serves, `Claimed` while a signal is in the hand, `Till` for money that floats up, and `Beside` with `DesignOf` in the place of the V key.

**Points 4 and 5 were written on 2026-12-30 on claude/project-thread-69k0le, but never built in Unreal**, in `RvTips.cpp`:

- Roads, tracks, canals and the brushes tell their measurements beside the mouse. The panel at the right keeps the choices, the heights from the side, and what only it knows: how fast trains can go, or the number of new crossings.
- The remove tool tells what goes away and the price before the click. It asks the rules ten times in a second.
- Claimed track is drawn while a signal is in the hand, also with the tool from the bar (`PlaceSignals`).
- Money floats up from each vehicle that was just paid, for 2.6 seconds and up to 3 km away. The names over the land have a switch for it (`Tag::Money`).
- `ARvWorld::Glance` looks at the world only when no step is running, so the picture does not wait for the rules. After 0.4 to 1 second it waits after all.
- `Served` is left out on purpose: the station tools of the bars tell it already, and the old station tool goes away.
- The seam for the tools in the hand: `DrawTip(preview, S)` and `DrawMark(player, mark, S)` take what those tools give. Keep one drawing for both, whichever is better.

**Check:** the price beside the mouse is the price that is paid; Escape puts a tool away in two steps; a brush of 200 m keeps the picture smooth; add three stops with three clicks; undo each tool once.

## 4. Keys, mouse and dragging

Guides: [keys.md](keys.md), [likes.md](likes.md) points 1, 5 and 6.

1. One `Keyboard` in the place of all `Hit(EKeys::...)` and `Down(EKeys::...)`. First `ActOf(deed, ask)`, then the game's own deeds. The list behind F1: `KeyHelp`.
2. `PullOf`, `SpeedsOf` and `EdgeScroll` for the camera. Now the right and the middle button both turn; then one of them pulls the land along, which is new.
3. `Lift` and `Over` for dragging in windows. This needs two windows beside each other (group 1).
4. `TextOfKeys` and `TextOfLikes` in the settings file.

**Check:** give "Map" another key, and the old one does nothing; the edge moves the view only after it is switched on; pull a vehicle into a group, and a wagon to another train; miles in every window and beside the mouse.

## 5. The map window

`MapWindow` in the place of `DrawChart`: [map-window.md](map-window.md). Two textures, the marks, the frame of the camera, `Ruler(most, pixels, &taste)`, and `Window::Map` beside it.

**Check:** all views on the 32 km map, zoom while the game runs four times as fast, and a click on a vehicle in the map opens it.

## 6. The whole evening: saved games and playing together

**The part for one player was written on 2026-12-30 on claude/project-thread-0hgo8s, but never built in Unreal**: `RvEvening.h` (the game instance, set in `DefaultEngine.ini`), the menu, "Continue", new games, `Window::Saves` with pictures, F5, F9, saving by itself, the loading screen, and quitting. How it works: "In Unreal" in [loop.md](loop.md). New in the build: the wrapper `UiTongue.cpp` and the module `ImageCore`.

**Playing together was written after it, in a commit of its own, also never built.** What is new for whoever writes Unreal code:

- Never 1 for the company or the player: `RvMe()` (0 for somebody who only watches) and `RvSeat()`, from any thread.
- `ARvWorld::Do` gives an `FRvDone`. As a guest `bSent` is true: the host has the command, `ok` is true, and there is no number of a new thing yet. The answer comes a moment later to `ARvPlayer::HearHost`, which tells what went wrong. A click of a window waits there and goes on by itself, so windows need nothing special.
- In the menu: "Play together", and for a guest "Leave this game". Enter opens the chat. A sign in the corner tells why the time stands still and how many new lines the chat has.
- `Saved/player.dat` keeps the name, choices and lasting key of the player. `together.show_file` opens its folder, for the advice to keep a copy.
- What a guest builds with a tool of the bars stays on the land as marks (`FUiWork::Marks`) until the host has answered. The old tools don't do that.
- Files of an add-on that a host gave (`together.files`): the shelf is read again, so its languages can be chosen. Its pictures and sounds are kept in the folder but not shown, because the game does not load those of any add-on yet, not even of the player's own: see [looks.md](looks.md).

One `rvui::GameLoop` in the game instance, which holds the one `Together`: [loop.md](loop.md), with an example, a table of buttons and four small steps. After it: [together.md](together.md), [connection.md](connection.md). `World::Do` becomes `loop.Do`, `World::Step` becomes `loop.Update`, and `Make(world, ask)` becomes `loop.Make(ask)`, which also gives the windows about playing together and `Saves`. The own code for "Continue the last save", F5, F9, saving by itself and the list of ten saves goes away; the files and folders stay the same.

1. `loop.Likes(taste)` at the start and after each `Act::taste`: how often it saves by itself, and how many it keeps.
2. `Ask{Window::Saves}` behind "Load" and "Save" in the menu and in the game. A `Cell` with `picture` in this window is `*loop.PictureOf(cell.key)`, a PNG.
3. `loop.Take(ask)` each frame: windows that must open by themselves, such as a password.

 This is the only step that changes how the game works inside. Do it alone, after a version that Joris likes. Then `Act::run`, `Play`, `Players`, `Chat`, `HouseRules`, and add-ons from a host.

**Check:** "Continue" does not load twice; a game alone is as fast as before; save, rename, load and delete in the new window; the program closes only after saving; two copies on one computer; then two computers, with Joris.

## 7. Cameras and photos

[cameras.md](cameras.md). `Tour` behind the menu, `Chaser` for following and for `Part::Kind::View`, `Fader` and one parameter collection for see-through, `Photo` with `Act::shoot`.

**Check:** the time of a frame with one and with three extra views; a photo of four times the size.

## 8. Languages and add-ons

`Languages` and `AddOns` from the `Shelf`: windows.md and [add-ons.md](add-ons.md). For every text: `Language::Say`, with `Finish` for the style, or `Written(style, text)` in English. An answer that the player typed is never translated.

**Written on 2026-12-30 on claude/project-thread-ofuxlb, but never built in Unreal:** [shelf.md](shelf.md). There are no translations of the game yet, only the few words of the example. Not done: models and sounds of add-ons.

**Check:** a language chosen in the menu is still there after a restart; a new game with the example add-on, then "New game" again without it; a saved game with add-ons; the buttons are wide enough in Dutch.

## 9. The running line of news

[ticker.md](ticker.md). `Ticker` takes the place of the box with the newest line. It needs nothing else, so it can go along with any other group.

## 10. Objects of add-ons

Written for version 32, **never built in Unreal**. [add-ons.md](add-ons.md), "Objects in the landscape". `FRvMoment::Lands` is `world.Bought()`, and the picture reads `MarksIn(*Map, Lands.get(), low, high)` everywhere:

1. `RvHomes.cpp`, `MakeHomes`: which ones stand in the square. A model of an add-on (`RvOwnPiece(Good::Object, kind)`) comes first. Without one, `RvLandmarkSize` makes the built-in one as high as `Mark.height`. A tall one on little ground loses its fence and garden.
2. `RvWorld.cpp`, `FollowNetwork`: only the squares where an object came or went.
3. `RvTraffic.cpp`: the lamps, in the same size. An own model has only its own lamps.
4. `Objects` 337 on the bar for land comes by itself from `Bars()`, and its tool goes through `UseHand` as all others.

**Check:** in Creative, place a lighthouse and take it away again, undo and redo; its light in the dark; a new game with the example add-on has summit crosses.

## In every group

- Commands for the company and player of the `Ask`: now both are fixed at 1. That is right until group 6.
- Compare `stamp`: draw a window again only when it changed.
- When a window is wrong and the text of the button is right, the fault is in `Ui`: write the window, its `Ask` and the button to the coordinator, and I repair it.
