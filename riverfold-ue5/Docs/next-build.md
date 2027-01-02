# The next build in Unreal (version 29)

Branch `claude/project-thread-ofuxlb`. Joined in it: 9ycqxj d49d7387d (the build bars, all of version 28, the buildings of the worlds), 0hgo8s 255eb5f54 (the whole evening, and which side is east) with fdeb9532d (connections on Windows), 69k0le a7a734e30 (paper windows, the ribbon of a new line) and xop689 1012030b8 (near things, fences, smoke, closed straw roofs). Playing together (f2221e22d) waits for version 30. **Nothing that was added after b1b79bc77 was ever built in Unreal**, except d49d7387d. `Game/Check/strict.sh` reads all of it without a fault, but that is our own stand-in and not Unreal.

## The order

1. **Copy the saved games of Joris first**, the whole folder `Saved/SaveGames`: of the project (`Game/Saved`), of the packages (`Packaged/*/Windows/Riverfold/Saved`), and for a Shipping package also `%LOCALAPPDATA%/Riverfold/Saved`. The code that saves, loads, renames and deletes is new.
2. Merge this branch. It already contains 9ycqxj, so without newer commits there it is a fast forward.
3. `Scripts/dev.sh build`. The assets need the new editor module, so the build comes first.
4. `Scripts/dev.sh assets`: everything, not only a part. New are about 1,200 pieces, `M_Shore`, `M_ArtGlass`, `MPC_Glass`, and other models for `Thatch_*`, `Canopy_*Thatch` and `Flower_Arch`. The pictures for the choices are copied too. Look in the output for a material that failed.
5. `Scripts/dev.sh shots all -RvFresh`: does it start, and is the log clean?
6. `Scripts/dev.sh package Development`, then the checks below from top to bottom, then speed, then Shipping.

When the build finds a fault in one file, look for the same fault in the others at once: these files were written by the same hands. New files: `RvEvening`, `RvMap`, `RvKeys`, `RvEyes`, `RvShelf`, `RvTips`, `RvFaces`, `RvTrails`, `RvNight`, `RvNear`, `RvNearShow`, `RvPaper`.

## If it goes wrong: everything off, then half of it on

Start with all that has a switch off. If that works, take half of the switches away, and so on. So a fault is found in about five starts, without a build.

```
-RvNoNear -RvNoPools -RvLamps=0 -RvNoHeadlights -RvNoPlaneLamps -RvNoKerbsides -RvNoMovers -RvNoWorksSmoke -RvNoVaried -RvNoShipSmoke -RvNoRoadSmoke -RvNoSparks -RvNoTrails -RvNoHalls -RvNoDoors -RvNoTroubles -RvNoEyes -RvNoGlass -RvNoTips -RvNoPaper
```

A part that does not work and cannot be repaired quickly: turn it off in the code and give the version out without it. For a switch that is `RvHas(TEXT("Pools"))`: write `false` in that place, and tell the coordinator.

`-RvSlow` names the part of a frame that took long: trains, sounds, land, lines, homes, near, movers, traffic, smoke, loose, preview, plants, glass, grass. From version 33 on the same lines also stand in `Saved/slow.txt`, in Shipping too (there it is `%LOCALAPPDATA%/Riverfold/Saved/slow.txt`). Each start begins a new file.

## The checks, most risky first

### 1. The evening: menu, saving and loading (`RvEvening`, `RvWorld`)

It has no switch, because it holds the world. `-RvNoMenu` goes straight into a new game, past the menu. If the evening cannot be repaired, do not give this version out: tell the coordinator. Tests keep their games in `Saved/Tests/SaveGames`, never beside those of the player.

- Older saved games: `Ui/tests/evening.cpp older` opens games of versions 3, 5, 6, 7 and 8 through the same code, by "Continue" and from the list, plays on, saves in every way, and finds their files unchanged. Only the game's own files (`autosave-1` to `-3`, `quick`, `last game`) are replaced in turn, as before, with one older copy kept beside each. In Unreal, open one of Joris's own games once.
- "Continue" does not load twice, and is quick when the game already lies behind the menu.
- Speed alone is as before.
- Save, rename, load and delete in the window "Saved games". Each game has a picture, and saving makes no hitch.
- F5 and F9. Saving by itself.
- Escape stops loading.
- The program closes only after saving is done.
- Load three games after each other, then new game, then the menu. Memory does not keep growing (`stat memory`), nothing of the old world stays, and there is no crash: the level opens again for each world.
- `-RvShots`, `-RvKeys` and `-RvTest=` still run. `Scripts/dev.sh test evening -RvKeys -RvYear=1950` is the click test. Its last part is F9, after which the test goes on in the new level and writes its report.

### 2. The paper windows: `-RvNoPaper`, [page.md](page.md)

`-RvNoPaper` draws the same windows plainly: flat panels and the engine's own letters, at the same places, so every click still works. The game does this by itself, with one line in the log, when the texture cannot be made. The fonts are compiled into the program and no material is used, so nothing else can fail to load. Every text in the game goes through this, so look at both in the first minute. The switch is there to find faults and to be able to play on, not to give out. The list with what can go wrong, and where, is at the top of [connect.md](connect.md). In short:

- Letters and icons are sharp in the first second after loading, light and dark, at 80 and 150 per cent.
- A click does what the button says, also in a window that is scrolled.
- Pulling the volume does not turn the land.
- Five windows open at once, `stat unit`.
- New in the join: a small view of a camera inside a window, the pictures in "Saved games", and "Languages" over the main menu are drawn on paper too.

### 3. The strip along the water (`M_Shore`): `-RvNoShores`

A mesh decal on our own patch component. Nobody has tried that before.

- Does it show on land and water? If not: [near.md](near.md), "The strip along the water", has the way out (a translucent surface). That needs `dev.sh assets` again.
- Measure it 20 m above a beach, with and without `-RvNoShores`. That is the dearest place.

### 4. Things near the camera: `-RvNoNear`

- A single kind has its own switch: the table in [near.md](near.md). New in this build are `-RvNoFences` and `-RvNoRocks`.
- The search goes in steps of 8 ms on a worker (`-RvNearAll`: the old way, all at once, up to 155 ms). Fly fast and low over a large town and along a river with `-RvNearLog`: things may come a little late, but without gaps, and the picture must not wait.
- Fences: none across a road, a station or a crossing.

### 5. Seeing through things: `-RvNoGlass`

- Hold C (see through all) in a town: houses and trees fade and come back. Without `M_ArtGlass` they only hide.
- When nothing fades it costs nothing: compare a town with and without the switch.

### 6. Cameras and photos: `-RvNoEyes`

Turns off the journey, the small view, riding along, photos and also seeing through.

- F12 makes a picture in `Saved/Pictures`. The large ones, and the picture of the whole map: the world stands still for it and goes on afterwards.
- The small view: speed with it open and after it is closed.

### 7. Night: [night.md](night.md)

- `-RvLamps=0` (no real lights), `-RvNoPools`, `-RvNoHeadlights`, `-RvNoPlaneLamps`, `-RvNoKerbsides`, `-RvNoStreetTrees`.
- `-RvHour=23` (since version 30 also in a test without `-RvSky`) over a large town, with `stat gpu`. Too slow: `-RvPools=800 -RvPoolFar=1000`, or `-RvLamps=12`.

### 8. Smoke, trails and industries that wake up: [near.md](near.md)

- `-RvNoShipSmoke`, `-RvNoRoadSmoke`, `-RvNoSparks`, `-RvNoTrails`, `-RvNoMovers`, `-RvNoWorksSmoke`, `-RvNoVaried`.
- `-RvNoVaried` is the only switch for varied looks. `-RvNoWorlds` is gone. The jungle has its own buildings again, because the straw roofs are closed now.
- A farm before and after its first truck. An oil rig stands on its legs in the sea.
- Trails begin and end softly, and do not jump at four times the speed.

### 9. The map window (`RvMap`)

It has no switch, but does nothing while it is closed. Key M, or its button.

- `-RvMapLook` shows the land from above, to compare. **The map must be turned over once.** The land has +x, the west, at the left when +y is up, and so has the map: put the camera above a coast and compare it with the window. A click on the map brings the camera to that very place. The same for the picture of the whole map. The map drawn by 9ycqxj was taken out, so nothing turns it a second time.
- All views on 32 km while the game runs four times as fast.

### 10. Keys, mouse and the build bars (`RvKeys`, `RvSheets`)

- No switch. Kept from 9ycqxj: the drawing of the marks, `Panel()` beside the mouse and the click test of a bus line.
- The new road or track itself lies on the land before the click, with its bridges.
- At the buttons: the key small in the corner, badges, and the year on what cannot be built yet. The letters belong to the bar that is open, such as T for a track.
- Give "Map" another key: the old one does nothing. Close the game: the choice is still there.
- Pull a vehicle into a group, and a wagon to another train.
- Escape: first the question, then the tool, then the window, then the menu. One step each time.

### 11. Words beside the mouse, prices and money that floats up: `-RvNoTips`

- The price beside the mouse is the price that is paid. There is never a second panel over the first.

### 12. Languages and add-ons (`RvShelf`): [shelf.md](shelf.md)

- No switch, but in English nothing is translated. If a text is wrong, compare with `-RvLanguage=en`.
- `-RvLanguage=nl` starts, in Dutch. `-RvFresh -RvUse=alpine-valley` begins with an add-on, and its buses are drawn.
- "Languages" opens over the main menu and closes again.

## Speed, before it goes to Joris

Compare with version 28 on the same map, with no other game or compiler running: `Scripts/dev.sh test speed`. Then once with the whole line of switches above. The difference is what the new things cost together. If it is too much, begin with the pools at night, the shores and the near things.

## Not in this version

- Playing together. The company and the player are 1.
- The journey in the game by itself when nobody touches anything (behind the main menu it does begin), models and sounds of add-ons, and translations: 6,000 sentences are ready in `Languages/english.txt`.
- `SAVE_VERSION` is still 8. Raise it before the next new field once version 28 is packaged.

# The build after it (version 30)

This branch goes on after 5d3044780, the commit of version 29. Repairs for 29 are small commits of their own that can be taken alone. Joined for 30: playing together (0hgo8s 55714f9cb), the newest models (xop689 a9f79020b) and the whole lines with the real mouse, `-RvLines`, see [bars.md](bars.md) (69k0le 28fce174a). Never built in Unreal.

`Scripts/dev.sh assets` for everything again: `M_ArtBare` is new (no snow on people, animals and goods), `M_Art` is made anew and `M_Shore` changed. There are no new pieces.

## The checks

1. **Alone, everything is as in 29.** Every click now goes through `ARvPlayer::GoOnUi`: buy a vehicle, give it orders, start all trains, change a setting in the menu for the next game, and build a line with a bar.
2. **Two programs on one computer.** Both write in the same `Saved` folder, so start the second one from a copy of the package. In the first: the menu, "Play together", open the game. In the second: "Play together", join 127.0.0.1. Then in the second:
   - Start a company: all open windows show it, and the top bar shows its money.
   - Build a road of three pieces, a stop, a depot, and buy a bus and give it orders, all with the bar. Each click waits for the host, so watch for a step that is lost or done twice.
   - Shape land with the brush.
   - Enter opens the chat. Alone it does nothing.
   - The picture of the whole map: the world goes on, because others are playing.
   - "Leave this game" brings back the own world, and the host goes on.
   - Close the first program: the second says so in words, and does not hang.
3. **Two computers**, later: nobody has tried this yet. The firewall of Windows asks once.
4. **Far shapes**: `-RvFarTowns` and `-RvFarWorks` are both off. Measure them each alone, and together, above a large town and above a large industry. If they win and look the same from 1,300 m, turn them on.
5. **Snow**: people, cows and goods have no white backs. Calm banks have ice while snow lies.
6. **Saved games of version 28** stand in the new list and open. The folder is the same, `Saved/SaveGames/*.riverfold`.
7. **Own models and sounds of add-ons** ([own-looks.md](own-looks.md)). First `Scripts/dev.sh assets`: `M_ArtOwn` is new, and `M_Art`, `M_ArtBare` and `M_ArtGlass` are made from the same text. Then start with `-RvFresh -RvUse=toy-box`, or choose "Toy box" at "Add-ons" before a new game:
   - The log says `Riverfold add-ons: 2 models, 2 sounds, 0 files not used`.
   - Cottages look like a box of blocks with a red roof, and stand with the door to the street. Buses of the model Ladybird look like a toy, in the colour of the company, and drive with their windscreen in front. Both throw a shadow, and their windows are lit in the evening.
   - A click on a button sounds like wood. That one is a `.wav`. The whistle of a train is the `.ogg`.
   - Without a picture, but with sound: `-RvNoOwnLooks`. The other way around: `-RvNoOwnSounds`.
   - Compiler: the risky files are `RvOwn.cpp` (buffers of a mesh, `VorbisAudioInfo.h`) and the lines about Vorbis in `Riverfold.Build.cs`. If only those lines fail, take them away: the game then plays `.wav` only.
   - Two programs: the host with the toy box, the guest without it (take it out of the folder of the second copy). The guest first sees the usual cottages. At "Play together" it can get the files, and then the cottages change.

8. **From high up** ([high.md](high.md), joined from the models thread at eea31ef7): zoom out slowly over a wood from 300 m to 5 km, and measure the speed at 1, 3 and 10 km. `RvMakeAssets` for all materials. `-RvTreeSquares` is the old way.
9. **The screen and typing** (joined from the vehicles thread at 53b639829): rows 13 to 15 of [connect.md](connect.md). When nothing can be typed, look first at `GameViewportClientClassName` in `DefaultEngine.ini`.
10. **Credits** have a button now, in the main menu beside "Language" and in the window "Game" beside the music. Before, only F8 opened them. Every name must be there as a whole.
11. **Two pictures shortly after each other** with the camera window, four times as large: both must be in the folder. Before, the second one took the name of the first.

# The build after that (version 31)

This branch joins 9ycqxj b9c62b198 (version 30, which builds on Windows, with only the build bars), 0hgo8s ed26e859a (rivals with trains, no world lost, the running news), 69k0le dbdbb9a68 (a world from a picture of heights, files picked inside the game, a report after a bad end, and rows 18 to 23 of [connect.md](connect.md)) and xop689 23c491d1 (smoke of what has broken down, the sound of road works). Never built in Unreal.

`RvMakeAssets -RvSounds` once: `near_digger`, `near_drill` and `near_drill2` are new. No new pieces and no new materials. New files that must be compiled: `RvTicker`, `RvReports`, `RvPress`, `RvWarm`, `UiNotes`, `UiTicker`, `UiHeights`, `UiFiles`, `UiBlackBox`.

If the Windows compiler refuses something in `rv/safe.h`, `rv/paths.h` or `rvart/safe.h` (functions that may be called when they are empty): those templates are new in 31, and only GCC and Clang have seen them. The message goes to the vehicles thread.

If `RvReports.cpp` does not compile: `GRHIAdapterName` and `GRHIAdapterUserDriverVersion` are the only names of Unreal, new in 31, that the documentation of 5.9 does not show by themselves, with `GErrorHist`. For the first two write `GRHIGlobals.GpuInfo.AdapterName` and `GRHIGlobals.GpuInfo.AdapterUserDriverVersion`.

| Look at | Switch |
| --- | --- |
| **Small news** runs by at the lower edge, at the left of the bars, evenly and without jerks. Under the mouse it stands still, with a line below it. A click on an accident flies there, a click on news without a place opens the list of news. F5: "Saving" at its left end. The pause key: "Paused", not in the main menu. Without news there is no line. "Your choices", "Windows and news": without "Running news" each line stands for a moment. Look at 3440 x 1440 and at a small window; and a window laid over it must take the click. [ticker.md](ticker.md) | `-RvNoTicker` |
| **Rivals build railways**: a new game with two rivals, two years at the highest speed. Their stations, tracks and trains look as those of the player, and `-RvSlow` names no longer steps than before. [rivals.md](rivals.md) | the rivals in the rules of a new game: 0 |
| **No world is lost**: play without saving, then load another game or begin a new one. The world that was left stands in the list of saved games. [loop.md](loop.md) | - |
| **A world from a picture of heights**: "New game", choose a PNG from the folder that the game opens. The preview shows it, and the hills stand where they are white, not turned or mirrored: north is up. [windows.md](windows.md) | - |
| **A report after a bad end**, on the own computer only. [reports.md](reports.md). It says goodbye when the world goes, so a break later, while the program itself ends, makes no report. Start and quit once: the next start must not say that something went wrong. | - |
| **Rows 18 to 23 of [connect.md](connect.md)**: percentages above vehicles, advice, yearly books, size and place of windows, the face of who refuses, the newspaper in three prints with pictures, the land as a picture. Most risky: 18 (sizes and places) and 19 (the picture in the newspaper, which may cost a jerk). | 19: `-RvNoPress` |
| **Broken trains and ships** smoke darkly above the engine or the funnel, and stop when they go on. [near.md](near.md) | `-RvNoTrouble` |
| **Road works** can be heard: ask a council for them, and stand beside the digger by day. | `-RvNoNature` |

# Version 32, so far

Joined: version 31 (9ycqxj 82e43ae0c), 0hgo8s ab13175c9 (objects in add-ons, saves of version 9, rivals that borrow only what their lines can bear) and xop689 85b21f82 (`Scripts/dev.sh costs NAME`: what each part of the picture costs, see [near.md](near.md)). Saves of version 9 may not go into 31. And 69k0le 56d064156 (a guest's quick clicks wait for the host, console and inspector for makers: [makers.md](makers.md), damaged files refused). New files that must be compiled: `SimMarks`, `RvCosts`, `RvMakers`, `UiConsole`, `UiInspect`, `UiLater`. Never built in Unreal.

| Look at | Switch |
| --- | --- |
| **Objects in the landscape**: in Creative, "Objects" on the bar for land. Place a lighthouse, take it away, undo and redo: it comes and goes at once. After dark its beams turn, and no beam stays where it stood. A new game with the add-on Toy box: "Tower of blocks", 10 m high, with a lamp on top. One with Alpine valley: small masts of 6 m on the summits. [connect.md](connect.md), 10 | the add-ons not chosen |

# Version 33, so far

Never built in Unreal. Joined: version 32 (9ycqxj 3109e2b7a), 69k0le 4ce46eb01 (rows 27 to 32 of [connect.md](connect.md): choosing vehicles on the land, the wash of colour, how long everything takes, settings for the screen and typing; roads no longer hang in the air; a save with the shipyard of a rival opens) and 0hgo8s c1e1a5ce7 (rivals see that a works needs two things, [balance.md](balance.md)).

- **`Scripts/dev.sh assets` must run again**: `M_Wash` is new.
- Saved games stay version 9.
- **The second part of the balance** (0hgo8s c1e1a5ce7): payments a third higher, ships and docks twice as dear, farms and sheds where a town ends, and towns that dig a tunnel for a street now and then. Read for the picture: a tunnel of a town goes the same way as one of the player (hole in the land, walls, inside, no lamps and trees along that street), and the farms and sheds are kinds of buildings that were there. One line changed: `RvTownArt` allows a garden of 15 m before a house, because out there it can be 14 m, and its gate would have stood two metres short of the pavement. Look at both: a town of more than 800 people at a hill, a few years on, and the last houses along a street.
- **The server without a picture** (69k0le 0ee4a9ed8, [server.md](server.md)) came with it. For the build it means one thing: `Riverfold.Build.cs` now writes `Private/RvRulesName.gen.h` (row 33 of [connect.md](connect.md)). If that fails, put a file there with the line `#define RV_RULES_NAME "test"`, and take the call of `NameRules()` out.
- New files: `RvSelect`, `RvWash`, and the wrappers `UiSelect`, `UiWash`, `UiPace`.

Two answers to findings of version 31:

- **"Ensure condition failed: OriginX <= OriginMax" (DoubleFloat.cpp), once while loading.** Likely cause, read and not proven: `RvWarm.cpp`, new in 31, moved whole components with instances along with the camera, and the views behind the loading picture are many kilometres apart. No other component with instances ever moves. Now they stay in the middle of the world and only their instance moves. To compare on 31: `-RvNoWarm` should take the fault away. The drawing of `RvWarm.cpp` is off in 33 anyway (see "The first road"), so the fault should not come at all now.
- **`RvCheckPlaces`** (RvWorld.h, not in Shipping) looks at the places of the instanced models before they go to the engine: near things, traffic, smoke, rain, night, plants, grass, buildings, and those of `RvWarm.cpp`. One that is not a number, more than 60 km away, or enormous gives an error in the log: "Riverfold: a broken place: COMPONENT with MODEL, instance N of M: ...". At most 20 lines. Also when the component itself is not in the middle.
- **One frame of 398 ms in Shipping.** With `-RvSlow` all its lines also go to `Saved/slow.txt`, with the second and the frame. "long frame" now also says how long the engine threw things away (garbage collection) in the frame before, how many pipelines were under way (since 34 the number of the loading picture, with the recorded list), and where the camera was.

## Version 34, so far

Not built in Unreal yet.

| What | Where | How to see it |
| --- | --- | --- |
| `strict.sh` also finds names that Windows has taken, as `SHORT` was in 33 | `Game/Check/strict/windows.py` | nothing to do in the game |
| Checks for what is new in 33 | `RvChecks.cpp`, `Scripts/dev.sh` | `Scripts/dev.sh checks`, and `server` and `newcomer` |
| A first bus line takes 15 clicks and not 19 | see `Docs/first-minutes.md`, "Fewer clicks" | `Scripts/dev.sh newcomer` |
| The loading picture waits for the graphics card at every view | `ARvPlayer::WaitForPrograms`; `-RvNoWait`: as before | `Scripts/dev.sh firststart`, see below |
| About thirty cheaper settings for the low flight, all off | `RvCosts.cpp`, `ARvWorld::ShadeTrees` | `Scripts/dev.sh cheap NAME`, see [near.md](near.md) |
| The owner of a server types its commands in the console of the game (from the vehicles thread) | `RvMakers.cpp`, [server.md](server.md), "From inside the game" | row 34 of [connect.md](connect.md) |
| The land changes its pieces within 3 ms of a frame | `ARvWorld::UpdateLand`, `LandMs`; `-RvNoLandLimit`: as before | the rows "fast flight" and "jump to the far corner"; see below |
| Light, snow and colours nearer to the chosen pictures, by day (from the models thread) | [look.md](look.md); `-RvOldLook`: the tones of 33 (the materials stay new) | **needs a full `dev.sh assets`**; pictures with `-RvHour`, `-RvSky`, `-RvClouds` |
| The sun turns in steps smaller than a pixel (from the models thread) | `ARvWorld::SunStepFor`; `-RvSunStep=0`: in every frame, as before | the rows "sun" and "steps" of `dev.sh costs` |
| A bus or truck whose other stop is gone lets the others in (from the vehicles thread) | rules, `trips.cpp` | the test `traffic` |
| Eleven tests and tools ran only outside Windows: a line buffer of size 0 | `setvbuf` in the tests | `havoc_wild1` to `8` pass on Windows |
| A recorded list of programs for the graphics card, if it is still needed | `Game/Config/Windows/WindowsEngine.ini`, `Scripts/dev.sh programs` | see below |

### The long frame of a first start

Versions 31 and 32 had one frame of about 400 ms in "fast flight over 32 km", only in the first run of Shipping after a new package. What that was is **not proven**. Version 33 was measured with `-RvSlow`:

- **It is not the programs of the graphics card** (pipeline states, PSOs): none were under way in any long frame.
- **The longest one, 712 ms, was very likely the measuring itself.** The game's own thread wrote `slow.txt`, inside the part called "trains", two seconds after the last time to a hundredth of a second. From 34 on another thread writes it. Such a frame does not exist without `-RvSlow`, so it does not explain 31 and 32. It does tell that adding a few hundred bytes to a file can take 0.7 s on that computer during a first run: a busy disk, or a virus scanner that looks at the new package.
- **The land took 28, 54 and 79 ms** where the camera came down from 1100 m: a frame could change any number of pieces. From 34 on it has 3 ms for that (`ARvWorld::LandMs`, 30 behind the loading picture), and pieces that don't fit wait for the next frames, without a hole. `-RvNoLandLimit`: as before.

In 34 the line "long frame" is by the clock (the engine stops counting at 400 ms) and tells what was made **in that frame**; the numbers of 33 were totals since the start. "of that the world" is our own `ARvWorld::Tick`: when game is long and the world is short, look in `ARvPlayer::Tick` or in the engine. New lines: "waited N ms for a step", "slow land" with its two halves, "slow turn without a step", and "these lines" for the writing.

**Versions 38, 39 and 42: one frame of 406 to 418 ms, 52.4 seconds after the program began** (40 did not have it, and no second start has).

- It is not a place of the flight and no part of the game: the moment is the same to 0.05 seconds after the program began, the loading picture ended at different times, the game had worked 1 ms, nothing was made or shown, and no program was under way.
- `slow.txt` shows everybody waiting: the game for the drawing thread, that one for the card's answer what is hidden, and the thread that talks to the card for the end of an earlier picture. All threads that help are idle. The card itself needed 11 ms. What is left are the two threads of the engine that send work to the card and hear when it is done, and nobody had looked at those. From 43 on `-RvSlow` does ("RHISubmissionThread", "RHIInterruptThread").
- **Likely: Unreal throws away programs of the card that it made early and nobody used lately**, about 2,700 after a first start, and the driver is slow at that. [Somebody had the same in 5.5](https://forums.unrealengine.com/t/windows-pso/2669919): 500 ms, once, two minutes after the start of a package. With `r.pso.evictiontime=10` in place of 60 it came after 20 seconds, and it went away with a change of Epic that spreads the throwing away. Epic also [speaks of more than 100 ms](https://forums.unrealengine.com/t/knowledge-base-tech-note-fix-for-pso-management-issue-on-nvidia-hardware-in-unreal-engine-5-5/2524561) for it.
- **Tried with 42 and not confirmed:** two fresh copies of the package waited 23 and 24 seconds for their programs, as a first start does, and neither had the long frame (longest 22 ms), one of them with `-dpcvars=r.pso.evictiontime=10`. A compiler ran beside both. So it may belong to the very first run of a build on a computer. It comes once for each new version and lasts under half a second: wait for the first start of 43 with `-RvSlow`, which also looks at those two threads, and change nothing before that.
- **1.0.1 (2 January 2027) had it again, 416 ms, and for the first time the thread that sends work was seen:** it stood in Windows (`win32u.dll < dxgi.dll < D3DX12Residency ... ExecuteSubset`). Microsoft's public [d3dx12Residency.h](https://github.com/microsoft/DirectX-Graphics-Samples/blob/master/Libraries/D3DX12Residency/d3dx12Residency.h) asks Windows at that place how much memory of the card the game may use (`QueryVideoMemoryInfo`). So very likely Windows or the driver is busy for 0.4 s and the game waits for its answer. That is one sample, and what keeps them busy is not proven. Nobody was seen throwing programs away. Advice: leave it, and no more views behind the loading picture for it.

**What the frames over 25 ms while building are (1.0.1, full-2050):** the flight clicks 12 times in "drawing roads and tracks", and 11 or 12 frames are over 25 ms, so very likely one for each click. The click takes up to 27 to 36 ms in the thread of the game (High: 66 in 1.0, 29 now). In a small world it takes 3 or 4, and no frame is over 25. The next step would be the rules of a click on a helper thread, as a step has it: then every tool that waits for the answer changes too.

What still reads or writes a file on the thread of the game, looked up on 2026-12-30:

| What | When | |
| --- | --- | --- |
| The settings (`RvKeepLoud`, `KeepNews`: `GConfig->Flush`) | from 35 on 1.5 seconds after the last change (`RvKeepSoon`), and when the game closes. `slow.txt` names it "writing of the settings" | one file instead of many; if it still shows up, another thread |
| The list of saved games (`GameLoop`, reads the folder) | before 35 after each save, also the one of every ten minutes. Now the thread that saves reads the list as well; only deleting and renaming in the window with saved games still wait for it | done |
| A song of the game (`LoadObject`) | when it begins; `slow.txt` names it "beginning of a song" | first look whether it ever shows up: the test flights run with `-nosound` |
| The report file (`BlackBox`) | each click that builds, and once in a minute. The file stays open, so a line costs little. On purpose at once: the last line must be there after a crash | stays |
| Best results of the games with faces, a player's name, `Console.txt` | rarely, or only with the tools for makers | stays |

All sounds, models and materials are read behind the loading picture. The game itself (saves), photos, own songs and add-ons are written and read on other threads.

What Epic says for 5.9 ([which way to choose](https://dev.epicgames.com/documentation/unreal-engine/avoiding-runtime-shader-compilation-in-unreal-engine), [precaching](https://dev.epicgames.com/documentation/unreal-engine/pso-precaching-for-unreal-engine), [recorded list](https://dev.epicgames.com/documentation/unreal-engine/manually-creating-bundled-pso-caches-in-unreal-engine)):

1. Begin with precaching: the engine makes the programs early by itself. It is on in Riverfold.
2. Keep the loading picture until `FShaderPipelineCache::NumPrecompilesRemaining()` is zero. With an empty driver this should take less than a minute.
3. Only when there are still long frames: add a recorded list. It can hold only what the engine missed. Some steps that finish the picture are missed in 5.6 and 5.7, at 100 to 300 ms each ([forum, with an answer of Epic](https://forums.unrealengine.com/t/pso-precaching-misses/2686523)). Whether 5.9 still misses them was not found.

**What was wrong with the loading here:** each view behind the loading picture stayed for at most 4 seconds, and only the last one waited for the programs, at most 20 seconds. Things without their programs are not drawn, so on a first start a view could go by without them, and what the engine misses was then made in the middle of the game. Now every view waits, and is drawn after that. The number need not come to zero ([Epic](https://forums.unrealengine.com/t/pso-precache-loading-screen/2658405)), so waiting ends when it stands still for 6 seconds, and after 5 minutes in all (2 until version 37). After 2 seconds a sentence below the bar tells the player why. This draws nothing new: it is not the warm-up of `RvWarm.cpp`, which stays off.

**Steps for the build:**

1. `package Shipping`, and then before anything else starts that package: `bash Scripts/dev.sh firststart Shipping`. Two flights: `first-new`, and `first-again` right after it. Of each it shows the row "fast flight", how long the loading waited, and the long frames after it. The whole `slow.txt` of each stays as `Tests/first-new-slow.txt` and `Tests/first-again-slow.txt`: keep both with the reports. The script stops when the package was started before. Whether a flight of Development before it already counts for the driver is not known, so do this before those tests if that is possible.

Compare with the first run of Shipping of version 33 (its `slow.txt`), which still waited in the old way:

| `first-new` | `first-again` | Then |
| --- | --- | --- |
| no long frame, and the loading waited longer | no long frame | Waiting is very likely enough. Leave out step 2 |
| a long frame | no long frame, and the loading waited shorter | The engine likely misses some programs. Do step 2 |
| a long frame | no long frame, and the loading waited as short | Not the programs: they were all known. Likely the disk, which reads the package for the first time |
| a long frame | a long frame | Not a matter of the first start. The lines around it in `slow.txt` tell more |

When neither loading waited, the driver knew this package already, because no material changed since the last one. Then the test says nothing, and the next version that changes materials counts. To see the old way on a new package: `firststart Shipping -RvNoWait`.

2. `package Development`, then `bash Scripts/dev.sh programs`, before any other package. It records a flight, the six lines and all checks, about 40 minutes with the real mouse, and makes `Game/Build/Windows/PipelineCaches/Riverfold_PCD3D_SM6.spc`. Commit that file (`.gitignore` lets it through), package again, and `Game/Saved/Cooked/Windows/Riverfold/Content/PipelineCaches/Windows` must have a `.stable.upipelinecache`. Then step 1 again. `ALL=1` records everything and not only what the engine missed.

- Epic tests a first start with `-clearPSODriverCache`. Not here: see "The first road" below.
- The list gets old when materials change much. An old one does no harm, it only helps less. Record it again for a version that goes out, when `first-new` has a long frame.
- If the package stops at `PipelineFileCache.cpp` (`checkNoEntry`): a fault of 5.8 with some lists, whose repair Epic [announced for 5.8.2](https://forums.unrealengine.com/t/ue-5-7-3-d3d12-sm6-pso-cache-pipeline-compute-pso-bundling-and-late-pso-hitches-on-pc/2745197). Take the `.spc` away and make it again.
- Don't set `r.PSOPrecache.KeepInMemoryUntilUsed`. Epic advises it for some pauses with NVIDIA cards, but somebody [reports](https://forums.unrealengine.com/t/guaranteed-startup-crash-in-packaged-builds-when-the-pso-precache-option-keepinmemoryuntilused-is-enabled-on-nvidia-qualcomm-gpus/2742282) that a package of 5.8.1 then ends at its start.
- Programs that a store delivers ready made (Advanced Shader Delivery) need the Microsoft Store and an engine built from source, so not now.

### The first start of version 37

Read from `Packaged/Kept/first-run-37` on 2026-12-31. The first start loaded for 42.3 s, of which 37.8 s for 2786 programs. Repairs are in the version after 37, not built or measured yet.

- **The recorded list is not the cause.** There never was one: no `.spc`, no `Packaged/Programs`, nothing in the package. The 2786 are what the engine makes early by itself, for all materials and all its own steps. A list only holds what the engine **misses**, so it makes long frames rarer and not this wait shorter.
- **Version 35 is no fair comparison.** It had 9 programs left to wait for, very likely because the driver knew its materials from earlier runs. 37 has new materials. Epic calls less than a minute on an ordinary processor [normal for a new driver](https://dev.epicgames.com/documentation/unreal-engine/pso-precaching-for-unreal-engine). So each new player waits like this once, and after an update with new materials or a new driver again. A processor of 2023 with 6 cores may well need twice as long as Aurora (a guess).
- **What the player sees meanwhile:** until 37 a bar that stood at nothing for 36 seconds. Now it goes with the programs (`rvui::LoadedPart`), above the sentence that was there already. The game rests 25 ms in each frame while it waits, so the processor is free for the programs.
- **The four levels** draw with the same programs for all materials, because no level changes `r.MaterialQualityLevel` or `r.DetailMode`. Light, shadows and edges differ. Of those the engine makes the ones that compute early (`r.PSOPrecache.GlobalShaders` is 1 in the log). What it misses comes into the list: `dev.sh programs` now also flies at Low, Medium and High.
- **The frame of 958 ms** came three frames after a click that built a road, while one program was under way. The engine does not draw its own models before their programs are ready, but `URvPatchComponent` drew its pieces at once, so the whole picture waited. The second start had a frame of 138 ms at the same place and the same moment of the test, a few frames after the third piece of road, with the same three waiting threads. Then the driver knows the program, but still has to fetch it, and Epic says the first time can take long. Two later flights of 37 had none. So it is very likely one and the same program. That this is the cause is very likely and not proven; which material it was is not in the files. Now `AddPatch` asks for the programs, `CreateSceneProxy` waits, and `AskPrograms` asks for all kinds behind the loading picture. With `-RvSlow` the line "a piece waits for its programs: M_..." names each that still comes late. `-RvNoPatchWait`: as before.
- **Not drawn is better than standing still**, but look whether a new road ever stays away. If one does, the engine does not call again when the programs are ready: turn it off with `-RvNoPatchWait` and tell the thread "Make Riverfold run on every PC".
- **The small view in the window of a vehicle** has programs of its own: in version 33 (Development) 25 were missed in one frame, very likely when the first such window opened. `ARvPlayer::TryLens` now takes one such picture behind the loading picture.
- **The frame of 406 ms** came behind the loading picture with no program under way, so it was something the engine misses. Nobody sees it but in the bar. Only the list helps there.
- **The world after 9.8 s**, against 6.8 in 35: very likely because it was made while the engine made its programs on the same cores. The second start confirms it: 4.8 s, and 5.8 s of loading, of which 1.4 s for at most 18 programs.

**To measure in the next first start** (`dev.sh firststart Shipping`, nothing extra): "loading is done", "start: the world is there", every "a piece waits for its programs" and the long frames after loading, of both flights. If a frame while drawing roads is still long and no piece waited just before it, the engine misses that program: then `dev.sh first` names it, and the recorded list is the remedy.


## Version 49: lighter clicks in a full world

No new assets, saves of 48, the same worlds: after 2,500 steps of a full world of 2050 the saved game is the same to the last byte as with 1.0.

- **The woods lie in pages** (`Woods::patches`, as the network does). Until now each line that was built, each brush and each road of a rival copied all trees that somebody ever planted or felled: 7 ms in 2050, now less than 0.1.
- **The arms of crossings with lights** come from the rules (`Lanes::Arms`), and after a change only from roads that changed: 0.4 ms instead of 9. `FRvLampArm` is gone.
- In the cloud a click that builds takes 16 ms of rules and copies instead of 32, a step of 2050 7 ms instead of 10, and its slowest 1% 24 instead of 35.
- Look at: traffic lights at a crossing, before and after a road is built on to it, and after driving on the left is chosen in a new game.
- Measure: the flight of `full-2050` in Shipping, the row "drawing roads and tracks", longest (1.0: 67.9 ms at Ultra, 74.6 at High, 49.4 at Medium).

**What drives and walks stays out of the soft light below Ultra** (`FRvRichness::bLooseLit`, by the setting for soft light). Unreal sent every moving thing to Lumen anew in each picture, on the drawing thread. In 1.0 (test build, `full-2050`, whole frame of the flight) leaving it out took Medium from 18.2 to 11.6 ms. The players' package of 1.0 with `-RvTry=moving`, two flights each in turns at Medium: 111 and 110 pictures a second instead of 79 and 83, the slowest 1% 19 ms instead of 23. Ultra is as it was. Shadows of the sun stay. `-RvLooseLit`: as in 1.0, at every level.

- Measure: `full-2050` in Shipping at `-RvQuality=1` and 2, with and without `-RvLooseLit`, in turns (1.0: 80 and 74 pictures a second). In `dev.sh costs` below Ultra the row `moving` only says something with `-RvLooseLit`.
- **Thin dark lines across the bonnet in `47-driver-train` are no fault**: the sun shadow of the arm of an overhead line mast, which comes with and without this when the mast is about 7.5 m ahead. Calculated from the same models: project files, `riverfold-measure/moving-49/streaks.jpg`.
- `Scripts/dev.sh look 49-mast -RvQuality=1` settles it in one run: the world stops when an engine is 7 to 8 m before a mast, and is taken with and without the soft light from the same place, from the seat and from outside. The thin lines must lie in `-seat-lit` and in `-seat-unlit`.
- `Scripts/dev.sh look 49-lights`: traffic lights at a crossing, `49-lights-1` before and `49-lights-2` after a street is built onto it with its tool (the lighter clicks of d764caa23 only look again at the lights of roads that changed). Three lights must become four, all at the edge of the asphalt, and those of the crossing behind it stay where they are.
- Look at, with and without `-RvLooseLit`, at Medium: below a bus and a train by day on light ground, a street at night, a tunnel mouth, people at a stop. If something looks as if it floats, leave this out again: that one line in `RvShowScreen`.

## Version 49: a building is seen before it is placed

What it is: [tools.md](tools.md), "What one sees before the click". Written without Unreal. **Materials again** (`M_ArtGlass` has the new number "Ghost" in custom primitive data 1; without that the building is drawn solid). New files `RvGhost.cpp`, `UiFound.cpp`.

- `Scripts/dev.sh look 49-place`: harbour (also one that is too shallow for some ships, and one that is dug deeper), headquarters, industry, large airport, railway station and a place that is refused. Nothing is built in them, the mouse is not used. Each must show the building about half clear, a line around its ground, a white arrow and the two buttons at the bottom; the harbour also the colours and numbers on the water.
- **Speed with a large airport that follows the pointer**: `Scripts/dev.sh look 49-place-airport -RvHold=20 -RvHoldMoves -ResX=3440 -ResY=1440`, and once more with `-RvNoGhost`. Limits as always: 95% at most 18 ms, 99% at most 25 ms, none over 50. The building is made on the worker that already thinks about the tool; only giving its pieces to the engine is on the thread of the game (`UpdateGhost`).
- **Repairs after the first pictures** (`49-pm-place-*`), not built in Unreal yet. **Materials again**: `M_ArtGlass` has four more numbers, "GhostRed", "GhostGreen", "GhostBlue" and "GhostStripe" (custom primitive data 2 to 5). Look at the same scenes again:
  - every building has pale stripes in the colour of its outline and reads at once as a plan, also the headquarters, the sawmill and the airport;
  - the panel stands beside the building, and covers neither the arrow nor the two buttons; an arrow is in view in every scene;
  - the very first scene is not dark grey: the material is drawn once behind the loading picture (`ARvWorld::TryGhost`);
  - "Colours on the water" has its three colours, and its first line is whole; no line runs over the bar at the top;
  - no numbers of the depth where the building itself stands;
  - `-deepened` no longer lies across a small river: that is refused now, so the scene looks for another place.
- **Red places in the way**: the game can draw them (`Preview::blocked`, `MakeBlocked`), and the rules fill them in a later commit. Until then a refused building is red as a whole.
- **Two stations become one**: the window of a station has the button "Join with" while another own station is near enough.
- If it is too noisy or too pale: `GHOST_LEFT` in `RvGhost.cpp`, no new assets.
- If the points of it crawl with the upscaler: in `M_ArtGlass` the noise of "Ghost" moves each picture, as that of the glass houses; take `View.StateFrameIndexMod8` out of that one line.

## Version 49: everybody is soft

2043 pieces in all. The first body was measured on the PC on 2 January 2027 (3440 x 1440, 400 people): 0.9 ms at Medium, where stiff ones cost 0.27, and about 2.6 ms at Ultra, where stiff ones cost the same. Now all 19 are made, in 34 pieces. Not built in Unreal since. What it is: [near.md](near.md), "Soft people". To make, as all people got a smile, and ties and buttons that lie on their clothes:

```
Scripts/dev.sh build
Scripts/dev.sh assets "-RvOnly=T_People+M_ArtSoft+SM_Body_Gent_Chest+SM_Body_Gent_Head+SM_Body_Lady_Chest+SM_Body_Lady_Head+SM_Body_Elder_Chest+SM_Body_Elder_Head+SM_Body_Granny_Chest+SM_Body_Granny_Head+SM_Body_Worker_Chest+SM_Body_Worker_Head+SM_Body_Casual_Chest+SM_Body_Casual_Head+SM_Body_Pack_Chest+SM_Body_Pack_Head+SM_Body_Coat_Chest+SM_Body_Coat_Head+SM_Body_Boy_Chest+SM_Body_Boy_Head+SM_Body_Girl_Chest+SM_Body_Girl_Head+SM_Body_Suit_A_Chest+SM_Body_Suit_A_Head+SM_Body_Suit_B_Chest+SM_Body_Suit_B_Head+SM_Body_Smart_Chest+SM_Body_Smart_Head+SM_Body_Straw_Chest+SM_Body_Straw_Head+SM_Body_Long_Chest+SM_Body_Long_Head+SM_Body_Tee_Chest+SM_Body_Tee_Head+SM_Body_Summer_Chest+SM_Body_Summer_Head+SM_Body_Puffer_Chest+SM_Body_Puffer_Head+SM_Body_Scarf_Chest+SM_Body_Scarf_Head+SM_Soft_Gent+SM_Soft_Lady+SM_Soft_Elder+SM_Soft_Granny+SM_Soft_Worker+SM_Soft_Casual+SM_Soft_Pack+SM_Soft_Coat+SM_Soft_Boy+SM_Soft_Girl+SM_Soft_Suit_A+SM_Soft_Suit_B+SM_Soft_Smart+SM_Soft_Straw+SM_Soft_Long+SM_Soft_Tee+SM_Soft_Summer+SM_Soft_Puffer+SM_Soft_Scarf+SM_Soft_Worker_Bare+SM_Soft_Straw_Bare+SM_Soft_Boy_Bare+SM_Soft_Girl_Bare+SM_Soft_Gent_1+SM_Soft_Gent_2+SM_Soft_Lady_3+SM_Soft_Lady_4+SM_Soft_Long_5+SM_Soft_Casual_6+SM_Soft_Casual_7+SM_Soft_Coat_8+SM_Soft_Suit_A_9+SM_Soft_Smart_10+SM_Soft_Scarf_11"
Scripts/dev.sh package Development
Scripts/dev.sh cheap crowd-medium -RvCrowd=400 -RvOnly=stiff+nobody -RvQuality=1
```

The 400 people are now all 19 bodies in turns, so this also says what 34 kinds cost in place of one.

- Who waits stands in loose groups (code only, no assets): at a harbour nobody stands in a row along the rail any more, and the way along the quay is free.
- People now walk like ten real ones (recordings, [near.md](near.md)). Only `T_People` changes for it, and two new files must compile: `ArtWalkData.cpp` in both modules. Look whether feet stay in place and arms hang naturally.
- Look at the pictures of `soft-near` again: arms and shoulders swing as recorded, only a small tie is seen on the chest, and hats, hair and faces differ. Skirts give way for the legs and don't tear.
- In a street in winter, in summer and of offices: everybody is there, those with short sleeves have bare arms of the colour of their face.
- Who sits (benches, open decks of a ferry), rides a bicycle, and works at a building site: hands on the handlebars, tools in their hands, feet on the pedals, nobody sunk into a seat. Until now these were stiff.
- `M_ArtSoft` now lets corners go 1.3 m in place of 0.9 (raised arms). Should people cost clearly more than in the last measurement, this is the first suspect: `SOFT_REACH`.
- All stand stiffly in one pose, or somebody walks with the legs of another: `T_People` is still the one of a single body (it is 69 x 15808 now).

## Version 49: everybody who waits

Code only, no new assets, not built in Unreal yet; strict check clean. What it is: [near.md](near.md), "Everybody who waits". Switch `-RvNoCrowds`.

- Look at: a harbour and an airport with some 70 people waiting, a bus stop with 40, all three from about 30 m. The pictures they should be like: project files, `riverfold-plan-49/people/made/`.
- Look at a stop where only mail or goods wait: nobody. And at a truck stop where only people wait: no boxes.
- Planters on platforms now stand along the platform; they stood across it.
- Speed: a large station with 150 people at Medium and Ultra, beside the same with `-RvNoCrowds`. At most five (one at Medium) of each place have arms and legs, as before.

## Version 49: who is on board

Not built in Unreal yet; strict check clean. No materials. What it is: [near.md](near.md), "Who is on board". Switch `-RvNoAboard`: nobody on board and empty seats. Only these need making:

```
Scripts/dev.sh assets "-RvOnly=SM_Cricket+SM_Duckling+SM_Puffin+SM_Gannet+SM_Albatross+SM_Petrel+SM_Paper_Boat+SM_Teacup_Ferry+SM_Hood_Cricket+SM_Hood_Duckling+SM_Hood_Puffin+SM_Hood_Gannet+SM_Hood_Albatross+SM_Hood_Petrel+SM_Hood_Paper_Boat+SM_Hood_Teacup_Ferry+SM_Dock_Shelter+SM_Sitter_Hat+SM_Sitter_Cap+SM_Window_Folk+SM_Window_Folk_Cap"
```

- Look at: a Cricket, a ferry with an open deck, a coach of a train, a modern bus and an aircraft, each empty, half full and full. What they should be like: project files, `riverfold-plan-49/people/made/board-*.png`. A bus with nobody on board has only its driver, and a ferry that carries mail shows nobody.
- The shapes lie 12 mm before the glass. From 100 m and more they must not flicker.
- From the driver's place nobody may sit in the way, with a full Cricket and a full Duckling.
- Speed: a main station with five long full trains at Medium and Ultra, beside the same with `-RvNoAboard`.

## Version 49: coach houses and garages

Not built in Unreal yet; strict check clean. 2010 pieces in all, no materials. Where they stand comes from the rules (`CoachYardOf`, [roads.md](roads.md)). Switch `-RvNoCoachHouses`. Only these need making:

```
Scripts/dev.sh assets "-RvOnly=SM_Coach_House+SM_Coach_House_Log+SM_Coach_House_Clay+SM_Coach_House_Hut+SM_Coach_House_Toy+SM_Garage+SM_Garage_Log+SM_Garage_Clay+SM_Garage_Hut+SM_Garage_Toy+SM_Coach_Way"
```

- Look at a village street in each world, in 1900 and in 1960: about one house in seven has one beside it, with its gate to the street and a way of gravel. What they should be like: project files, `riverfold-plan-49/traffic/coach-houses-and-garages.png`.
- No lamp, tree or bench may stand on the pavement before such a way, no garden fence across it, and no grass may come through the floor.
- When the vehicles drive in: the floor lies 3 cm above the line that they follow, and up to 35 cm where the land rises more. Wheels that sink deeper than a few centimetres are a fault.

## Version 49: hedges on a large airport

What lies more than 480 m from one end of an airport counted as open land (`OnSlab`, `PavedIn` in layout.cpp measured with the longest platform). So hedges, a tree and wild strips grew on its apron, and houses, roads, industries and marks could be put there too. Platforms, docks and yards are never that long. Now each part is as long as it is (`LongOf`); test `air_places`. Nothing that stands already is taken away.

- Look again at the place of `riverfold-plan-49-real-06-airport-hedges-on-apron.png` in the project files. Also gone must be the thin green wedges across the taxiway in front: if they stay, they are something else.

## Version 49, so far

On top of 1.0 (8ff1d657b). Joris chose eight points and the hedges on airports, all in one update. Saves are version 19 and games of 1.0 (version 18) open: `save_rich` plays on in one.

What only tests ask stands in `Sim/include/rv/test` and is left out of the name of the rules, which players compare before they play together (`Riverfold.Build.cs`, `Sim/tools/rules_name.cpp`).

### First compile

Since the last compile of 1.0 these came in: animals, the driver's view, placing, waiting people, people on board, coach houses, the traffic and 19 soft people. Still to come: hubs and the joining of stations. That changes rules, windows and a little of Unreal, but no assets.

1. New files of code (`RvGhost.cpp`, `ArtBoard.cpp`, `ArtBoardData.cpp`, `ArtBoardFind.cpp`, `ArtSoft.cpp` and others), so the project files have to be made again.
2. `Scripts/dev.sh animals`: 90 of 90 files, and git sees 0 of them.
3. The materials and **all assets again**: `Scripts/dev.sh assets`. 2043 pieces; the last line must say "SAVED all 2174 files" (calculated, never run). The short lists with `-RvOnly` in the parts above are for one part alone.
4. Then what the parts above ask to look at. Tests of the rules whose name ends with `_same` fail until the hubs are in: their numbers are renewed once.

### Farm animals and deer

Joris, after playing 1.0: farms had "this white lump of meat", and no deer were seen. What was wrong, and how it works now: [near.md](near.md), "Deer from far away" and "Cows, pigs, sheep, goats and hens from the pack". No new pieces and no materials, and no rules or saves change. Not built in Unreal.

1. **First `Scripts/dev.sh animals`, which must now end with "90 of 90 files"**, and git must see 0 of them. Without it the package stops.
2. The log must say `Riverfold deer: those of the pack, and its horses, donkeys and oxen before carts, and its farm animals, read in … ms`, before "loading is done" (370 ms in 42 for the deer alone).
3. `Scripts/dev.sh look 49-farm`: three meadows from close by, and one from 210 m. Look: every animal has a head, a tail and a coat, stands on the grass, and none is smeared, upside down or lying there. The wind pump stands free of the fence. The same with `-RvNoPackFarm`: our own.
4. `Scripts/dev.sh look 49-forest`: woods from 700 and 250 m, with deer.
5. **To measure**, both in Shipping or both in the test build, in turns, at 3440 x 1440 at Low, Medium and Ultra (`-RvQuality=0`, `1`, `3`):
   - farm: `look 49-farm-1-near -RvHold=20`, with and without `-RvNoPackFarm`;
   - forest: `look 49-forest-700 -RvHold=20`, with and without `-RvNoDeer`; `-RvDeer` beside it writes how many of the pack are shown, and their milliseconds on the thread of the game.
   If it costs too much: fewer animals in `UpdateMovers` (the numbers 12 to 40), or a smaller number for deer in `SeenTo`.

**The driver no longer looks back into an unfinished vehicle**, and every cab has a floor. Ten pieces again: `CAB_BRASS` to `CAB_TOY` (`dev.sh assets`). Everything about it: [driver-view.md](driver-view.md). Look: `Scripts/dev.sh look 49-back`, 16 pictures without the mouse. With the mouse: the head slows down at the end of its turn and comes back at once.

## Version 48

This is 1.0. On top of 47, compiled on the PC in steps. Saves are version 18 (towns in groups); games of 46 and 47 still open.

Tested without Unreal: 343 rules with Clang and with GCC, 7 of the server, 148 of 149 of the windows. The last one, `ui_vehicles_large`, measures time: a depot with 4,000 vehicles takes 4.1 ms in the cloud and 4.4 on the PC, with a limit of 4. No player has such a depot, and the window is made beside the game, so it is left.

**First on the PC:**

1. `Scripts/dev.sh animals`, which must end with all of its files (47 of 47 in 48, 90 of 90 in 49), or the package stops.
2. The materials and all assets again: `Scripts/dev.sh assets`. 1994 pieces; the last line must say "SAVED all 2123 files" (calculated, never run). Without the materials everything of a company is white.
3. `RvMakeAssets -RvSounds`, 125 sounds.

4. New files of code since the first test compile (Ui/src/UiOpening.cpp and others), so the project files have to be made again.

**What a player sees before the game**: `Scripts/dev.sh screens full-2020`, without mouse. 46 pictures in English and Dutch, 51 checks (both counted from the code): the loading picture, the main menu, the credits with their pages for music and sounds, "Before you play", New game, Scenarios, Lessons, Help, Language, Saved games, Play together, High scores, Achievements, Settings, and the first lesson. Then `look-book`, a game that rv_looks makes for it, with a company of seventy years: the card of a medal, the achievements, and the history book with a brown photo (1925), a grey one (1958) and one in colour (1995). In between it presses Continue, and the report says how long the longest frame of that was. Look: no text is cut off or stands over another, and nothing is English in Dutch. When a frame after Continue takes more than 50 ms: `Scripts/dev.sh screens full-2020 -RvSlow`. It ends with the long frames after that click; each has lines "pause in frame" with the function that the game, the drawing or the card was in. The lines "the click on" and "a picture of the test" say when those came: after such a picture the engine packs the whole screen, about 0.2 s, and that never happens to a player. It also makes one quick save in the test folder, never in that of the player, shows it in the list (`screens-quicksave`) and takes it away again. Look at the small picture there: the land as the player saw it, without windows, and about as bright as `screens-continued`. Shaded walls in it must not be black, and the same goes for the photos in the history book, the newspaper and the small views in windows: they all have the same kind of camera.

**Playing over the internet**: [two-homes.md](two-homes.md) is the plan for the first try. Riverfold.Build.cs names a new library of Windows, iphlpapi.lib.

**Epic's relay** (`RvEpic.cpp`, compiled and signed in on the PC with 48; [connection.md](connection.md), "The codes for Epic"). The codes are in `Secrets/epic-relay.txt` on the PC. New: the plugin EOSShared, so the project files have to be made again. Then start once with `-RvTryRelay` and look for codes in the logs, as that page says. Above all in the line "[Boot] EOSSDK Platform Properties" of Riverfold.log: `LogEOSSDK=Warning` in DefaultEngine.ini has to keep it away, and nobody has seen yet whether that setting comes early enough.

**The public list of games** ([connection.md](connection.md), "The public list"). `RvEpic.cpp` uses more of Epic's library (`eos_sessions.h`), no new module or plugin. To look at without signing in: "Play together" has "Show public games" at the bottom and, with a game loaded, "Open to everybody"; both ask first, and "No" must leave everything as it was. **Don't press "Yes" before Joris has agreed to a try with Epic.**

**Carts, and depots and airports of a region**: `look 48-cart` shows a cart from close by and fails when none is drawn. In 1925 there is one cart for about two hundred people, so a picture of any street seldom has one. `look 48-depot`, `look 48-airport`: a rail depot, a road depot and an international airport, each in the cold, the desert and the rainforest.

**Colour-blind mode** ([windows.md](windows.md), "For who is colour-blind"; not built in Unreal). No assets and no materials. To look at, with the switch in the settings on: the map with Traffic and Towns, with the legend beside it; "See through" with Speed limits, where the pattern must be seen from near and from far; then the switch off again, and everything must look as before. Always there: pale crosses on a road that can't be built (they must lie on the red and not tremble), and light signals of four kinds, where the plates of entrance and combined stand on a corner.

**The colours of a company** (asked for after the pictures of 47): `look 48-colours`. Three pictures of the same place, with a bus, a mail van and the window: another first colour for all, another one for buses alone, another second colour for all.

**From the driver's place, second part** (branch 35n5rn, joined with 39bbd824c, not built in Unreal; all about it: [driver-view.md](driver-view.md)).

No new pieces and no materials. The hoods (`DRIVER_HOOD` and the 85 behind it) have to be made again: their fixed wipers are gone. Without that, a wiper that stands still is seen beside one that moves, and nothing else is wrong.

| What | How to see it |
| --- | --- |
| Wipers that move in rain and snow | `look 48-driver-rain` |
| A cab for vehicles with a model from an add-on | `look 48-box-driver` |
| Sounds from outside are muffled in a cab, and more in a tunnel. It uses the low-pass filter of each `UAudioComponent` (`SetLowPassFilterEnabled`, `SetLowPassFilterFrequency`) | listen: the list in driver-view.md |
| Horns of buses and trucks, six recordings that Joris chose by listening: `RvMakeAssets -RvSounds` again, 125 sounds in the log | the button in the bar of the driver, or a second click on a bus or truck whose window is open |

Off: `-RvNoHush` (all sounds as before), `-RvNoCabs` (no cab, no wipers).

**From the driver's place, third part** (after the first pictures of 47 from the game; not built in Unreal).

53 new hoods, 1994 pieces in all with the great works: **all assets again**, because the numbers behind them move. `far_data.cpp` needed only its first number, since nothing that has a shape for far away stands behind the hoods.

| What | How to see it |
| --- | --- |
| The bars for building, and the button that takes back, are away while one rides along: they covered the steering wheel. Messages stand lower then | `look 47-driver`: nothing at the bottom. `look 48-ride-depot` fails when a bar is there |
| The instrument with sky and land was a brown box. Now it is round, and two yellow wings in it lean as the aircraft does | `look 47-driver-plane`, in a bend |
| Rides through a tunnel, into depots and out, and a train at the end of its line | `look 48-ride`, 13 pictures |
| In a tunnel one looked below the land through a gap of 2.2 m between a country road and the wall: now there is a raised walk on both sides. Names of towns and stations are away while the camera is below the land | `look 48-ride-tunnel`: a walk of grey slabs up to the wall, no water, no grass, no names. From outside the walk ends at the mouth. No assets again |
| Seats, cabs and hoods for all new vehicles of 48. The ones without a driver are seen from their front, and the Beluga from its mast | get in, in a game of 1960 (Stag beetle: half a cab beside its bonnet), 1930 (Sparrow: open, behind two wings) and 2035 (Flying fish: the view rises with it) |

**The world lives behind the main menu** (branch 35n5rn, not built in Unreal; how: [loop.md](loop.md), "The show behind the menu"). The camera travelled there since 30, but the world stood still, so no vehicle ever drove and every scene with one broke off after nine seconds. Now a copy of the saved game goes on, with longer scenes and slow flights. No assets.

What to look at, with a saved game that has vehicles and without touching the mouse:

1. Start the game and wait three minutes in the menu: vehicles drive, and the camera follows some of them. The log says "behind the menu a copy of the world goes on".
2. Press Continue. The view must be at the place of the saved game at once, with its date and money, and the log says "the show is over, N pieces of land differ". Look with `-RvSlow` how long that one frame is: it looks at the whole world anew. If it is long, tell the thread "Design first person vehicle view".
3. Wait ten minutes in the menu, then Continue: no house, street or vehicle of the show may be left behind.
4. From the menu: a new game, loading another game, and Quit.

Off: `-RvNoShow`.

## Version 48, models

Not built in Unreal. No change of saves or rules, no new sounds, 1832 pieces. **The materials and all assets again**: all vehicles have a place for the second colour, and M_Art, M_ArtGlass and M_ArtOwn read two colours from one tint. With only one of the two made again, vehicles have wrong colours.

| New | To look at |
|---|---|
| Wheels of add-on vehicles turn ([own-looks.md](own-looks.md)) | a game with `AddOns/toy-box`: the Ladybird is a round tin bus with a key on its back. The dark holes in its wheels go round, forwards, and stand still at a stop. The log must not say that `models/bus.glb` is not used |
| Everything of a company has the colour that it chose. Until 47 vehicles, stations and depots took a colour from the number of the company, and the choice in the company window only changed windows and faces | Company window, Colours: another first colour for the whole company. Vehicles change at once, stations, depots, airports, shipyards, headquarters, signs and the map within a second or two. Then another one for buses only: only buses change. Company 1 of an older save may look different from before: it has the colour of its windows now. |
| The second colour of a company is on all its vehicles: roofs, lines, bridges of ships, bodies of aircraft. While both colours are the same, as in a new game, those parts stay ivory and nothing looks different from before. `Second()` in `Art/src/kit.h`, `BothPaints` in `shape.h`, `RvPaints` in `RvHomes.h` | First a game with one colour: everything as in 47, no white or black parts. Then Company window, Colours, a second colour: blue and orange must look like `riverfold-art/unreal-life/two-company-colours.png`. Also from far away, and a bus behind glass at night |
| The shop shows each vehicle, small in the list and large above its facts, in the colours of the company. 151 new files in `Content/Choices`, copied by `dev.sh`. `RidePicture` in `RvFaces.cpp`, `rvui/ride.h`, pictures by `Art/tools/vehicles.py` | the shop of each kind of depot: pictures come within a moment, all with colour. Other company colours: other pictures. In the toy world electric trains wear their toy look. With `AddOns/toy-box`: the round tin bus, also in the shop |
| Models of 26 aircraft (17 to 42 of `Plane`), and two airports: `Field::Commuter` (7) and `Field::Hub` (8), with the choices AirportCommuter and AirportVast. New files with a wrapper: `plane_new.cpp`, `plane_table.cpp`. Nothing shows them until the rules know these numbers | Pictures `riverfold-art/unreal-aircraft/`. Rotors, propellers and the tilting rotors of the Hummingbird turn; each stands on its wheels at the gate; lights at night |
| Models of 18 road vehicles (28 to 45 of `Road`), wrapper `ArtRoadNew.cpp` | `riverfold-art/unreal-vehicles/new-road-vehicles.png`. Two bodies stay together in a bend (Silkworm, trucks with a trailer, trams); wheels turn |
| Models of 11 ships (17 to 27 of `Boat`), wrapper `ArtShipNew.cpp` | `riverfold-art/unreal-vehicles/new-ships.png`. The Flying fish rises on its foils when it leaves and lies down in the harbour; cylinders of the Marlin and sails of the Bowhead turn at sea and stand still at a dock; gangways at the Petrel, Kittiwake and Flying fish |
| Models of 13 trains and wagons (64 to 76 of `Car`), wrapper `ArtTrainNew.cpp`. Primrose and Clover are sold as two coaches, as Breeze | `riverfold-art/unreal-vehicles/new-trains.png`. Of two Primroses only the one behind reaches the wire; doors open at a platform; the Quick hopper fills, and the Quick flat carries containers, wood and steel |
| The smallest dock is a quay along the ships, a pier 9 m wide and a yard on the shore, with water between them, instead of one deck of 60 x 40 m. Small boats float at narrow side bridges, and none lies on the planks. Same length, same place, same rules. Code only (`BuildDock` in `Art/src/harbour.cpp`). A landing closer than 32 m to deep water stays one deck | `riverfold-art/unreal-life/landing-with-piers.png`. A landing on a flat shore and one on a steep shore: nobody walks on the water, and no boat lies on dry land |
| Three larger great works in all five worlds, with their building steps: a botanical garden, a museum and an observation tower. 106 new pieces, wrapper `ArtGreatLarge.cpp`. They only come with the rules 4ed1ccad2 of the maps thread and `GREATS_ASKED = GREATS` | `riverfold-art/unreal-great-works/larger-great-works.png` and `larger-great-works-as-parts.png`. Each of the six steps: no gap between walls and roof, the crane stands beside the tower and not in it. Finished: people stand on the paving and not in a wall, pigeons on the path of the garden, the tower is there from 5 km. Far away the whole garden must keep its glass. Off with -RvNoGreats |
| Meadows from a middle height: soft patches, tufts, and on some pastures the lanes of a mower, from 70 m to 5 km (to 2.5 km or so at the lower levels, with `Reach`). In `M_Land`, with the new number PlainMeadows in MPC_Sky: **M_Land and MPC_Sky again**, and then every material that reads MPC_Sky as usual | `riverfold-art/unreal-look/meadows-before-after.png`, and `look 48-meadow` for the same in the game. The first try (397622d2f) was too weak there and is 1.6 times as strong now: the film and the haze leave about two thirds. An open meadow from 150 and 400 m: nothing shimmers while the camera moves, no jump where the blades end. Approved by Joris on 2027-01-02. Cost, measured with the first try: 0.37 ms at the normal level, nothing at Low (row `meadows`); the stronger one does the same work. Counted, a pixel of land needs 11 to 14% more random numbers between 70 m and 3 km, and none closer. Off with -RvNoMeadows |

## Version 48, the animals of the pack before carts

Chosen by Joris. Not built in Unreal.

| New | To look at |
|---|---|
| The pack's horses, donkeys and oxen go before carts up to 160 m from the camera ([near.md](near.md), "Horses, donkeys and oxen from the pack") | a town of 1930 from 15 m in the mild, desert and rainforest world: collar, straps and yoke lie on the animal, hooves stand still on the road, nobody is upside down or smeared. Off with -RvNoPackCarts. To measure: a full street with and without it |

## Version 48, the help window

Not built in Unreal. One new file, `UiHelp.cpp`; seven pictures for `Game/Content/Choices`, copied by `dev.sh` as all others; no assets. [help.md](help.md).

| What | How to see it |
| --- | --- |
| The help: 20 pages with a picture each, a search and links | the question mark at the top left, "Help" in the main menu, F1. Every picture is there, and nothing is cut off at 100 and 150 per cent |
| A question mark in the title of most windows | open Towns and click on it: the page about towns. A click on the title beside it still pulls the window along |
| "Show me" | the page "Your first bus line", Bus stop: the bar of the roads opens, and a gold frame stands around the button for ten seconds. Also while the strip for the first line is there: then only this frame |
| A "?" beside a refusal | with the tool Station on a steep slope, click: the question mark stands at the right of the words and opens the page about stations. The tool stays in the hand |
| F1 was the list of keys, and is the help now. The list has Shift + F1, and a button on the page "Mouse and keys" | `-RvTest=keys` |
| The row of small buttons at the top left is one longer | it does not touch the left edge at 1440 x 1080 |

## Version 48, the loading picture

Not built in Unreal. One new file, `UiOpening.cpp`; seven pictures `opening-*.png` for `Game/Content/Choices`, copied by `dev.sh`; another `Splash.bmp`. No assets, materials or sounds. [opening.md](opening.md).

| What | How to see it |
| --- | --- |
| The train drives to its station while the game gets ready | start the packaged game: first the small picture with the logo, then the same landscape on the whole screen. The train comes from the left, drives once over the whole bridge, never jumps back, and stands in the station when the picture fades |
| No jump of brightness | the change from the picture to the world, by day and with dark windows: about one second, and the menu can be clicked during it |
| A strip with a tip and the percentage | nothing is cut off at 100 and 150 per cent, in English and Dutch. Another tip after ten seconds |
| Loading from the menu | Continue, a new game, a lesson: the picture comes softly over the world, Escape stops it. What is seen in the quarter of a second before it covers all is the world without windows |
| Time stands still behind it | a new game begins on its first day, also after a long first start |

To measure: a first start with and without this change takes as long. The picture of the landscape takes 20 MB of the graphics card.

## Version 48, the main menu

Not built in Unreal. No new files of the game, no assets. Another font inside the program (`bevan.inl`), and five new skins in the atlas. [opening.md](opening.md).

| What | How to see it |
| --- | --- |
| Station signs with the logo above them | start the game: the logo glides up from the loading picture and gets smaller without a jump or a blink, the signs appear below it |
| All situations | without saved games "New game" is the large sign; with one "Continue" with the company and the date; Escape in a game brings "Back to the game" and two signs to leave; as a guest "Leave this game" |
| "Before you play", once | the first start of a player: the sheet stands below the logo, and no key, no click elsewhere and no window works before "I agree". "Quit" closes the program, and the next start asks again. After "I agree" the signs come, and the next start goes straight to them. The last page of the credits shows it again. To see it once more: take the line `Agreed` out of `GameUserSettings.ini` |
| The strip with seven pictures | the words appear above a picture at the mouse; each window takes the place of the whole menu, and closing it brings the menu back |
| No bars, names or money behind the menu, also with "Saved games" open | a click on the land behind it does nothing. Closing the window brings the signs back |
| The credits are a window now, with the new file `UiCredits.cpp` | the heart in the strip, and F8 in a game: four pages, title and cross always in sight, the wheel goes through the recordings, and a click on a license or source opens the browser. In Dutch the titles of songs and recordings stay as their makers wrote them |
| The speed in the corner is off for a new player | delete `GameUserSettings.ini`, start and begin a game: no speed in the corner; "Show the speed" in Settings brings it back. With settings of 47 or older, and never switched off: it stays |
| Sizes | 3440 x 1440, 1920 x 1080 and 1280 x 720, with 100, 150 and 200 per cent: nothing is cut off, the logo gets smaller and then goes |

## Version 48, one window follows

Not built in Unreal. One new file of the game, `UiFollow.cpp`, no assets. The rules, saved games and digests are untouched. "One window follows" in [windows.md](windows.md).

| What | How to see it |
| --- | --- |
| A click goes on in the same window | vehicles, one of them, its orders, its timetable: one window at the same place, and the arrow goes back through all of them, to the same page and the same place in the list |
| The pin | it is always in the title. Pin a town, click on a station in it: that opens beside it. Take the pin out, and the next click takes its place |
| Side by side | list of vehicles and groups, depot and shop. Cameras, chat, help, advice and the music player stay when something else opens |
| What comes by itself | the books at New Year and the page of a story open beside what is being read |
| The main menu | settings, keys, language, credits: one window in the middle, without a jump up or down when another one takes its place |
| Something wider takes the place at the right edge of the screen | the window moves to the left, so that all of it is seen |
| Tests | `dev.sh` keys and checks: the list of vehicles is pinned before the orders open; everything else stays as it was |

## Version 48, pages in one window, and the build bar as a row

Not built in Unreal. Pictures without the mouse: `Scripts/dev.sh look 48-windows` makes eight (one window after three steps, a pinned one beside another, pages, company, game, bar, bar with its tool, camera). No new files of the game, no assets, no rules. "Pages in one window" in [windows.md](windows.md), and [bars.md](bars.md). The panel "Game" that the game drew itself is gone (`DrawSheet`, `RvGame`): the window `Game` of the library does all of it.

| What | How to see it |
| --- | --- |
| Eight buttons at the top | map, vehicles, places, company, news, what is here, game, help. Each is lit while a page of it is open. On 1280 x 720 they stay beside the money |
| Pages | towns, industries, stations, waypoints: one click on an icon at the left side of the window, which stays where it is. The same with the company, one vehicle, and the game. In a pinned window too |
| The window "Game" | save now, all saved games, new game, main menu, goals, rivals, play together, more tools, creative, scenario editor, scripts, add-ons. With "For makers" in the settings: console and inspector. Escape closes it |
| Volume of everything | Settings, Sounds, the first slider. It was only in the old panel. Move it, start the game again: it is as it was |
| The main menu | "Sound, music and choices" opens the settings, with pages for language, keys, add-ons, high scores, achievements, credits and help |
| The build bar | a row of icons above the buttons at the bottom, in the middle. The title names the icon below the mouse. "Plain track" opens its choices above the row, and the row stays where it is. Another bar takes the same place. Pull it away: it comes back there, whichever bar is opened |
| What stood there before | the strip with help for a new player, refusals, the newspaper, the music player and other windows stay above the row. Close the bar: they come down again |
| The window of a tool | at the right side, where the bar was |
| The newspaper | at the right. With a window there it stands beside the windows, and in `look 48-windows-pinned` behind them, because nothing is free |
| Turning pages | from towns to industries: the window keeps its place, also when the next page is long |
| Narrow and large | 1280 x 720 with 150 per cent: the row has two lines, and nothing is cut off |
| Tests that changed | keys: industries, stations and the history book are found as pages. checks: `language`, `stocks`, `host` and `guest` press buttons of the window "Game". Clicks on the land of the tests that build may now lie below the row: then move the camera there |

## Version 48, lessons and scenarios

Not built in Unreal. New files `UiLessons.cpp` and `UiTales.cpp`; `SimTales.cpp` of the maps thread; five pictures `Tale*.png` for `Game/Content/Choices`, copied by `dev.sh`. [lessons.md](lessons.md), [scenarios.md](scenarios.md).

| What | How to see it |
| --- | --- |
| "Scenarios" and "Lessons" in the main menu | they open, and closing them brings the menu back |
| Six lessons | "Lessons", "Two trains on one track", "Begin this lesson": the camera stands above the track, one train drives, and the strip says "Click on Railway". Do what it says: after about four minutes both trains have passed each other. The pin in the strip goes to the light, and the arrow at the end to the list, where the lesson has a tick |
| The light of a lesson stands on the land | "Your first railway": two places far apart, each with a gold ring when it is their turn |
| A lesson from a game | F1, "Your first bus line", "Lesson": it asks before it leaves the game |
| The scenarios of the game | each of the five: its picture, its text, and after "Begin this scenario" the window with the goals |
| The player's own | Goals, Editor, save one: it stands in the list, with its picture |

## For version 48: a new window for a new game

On claude/project-thread-4idv8z, not built in Unreal. Saves are version 18. No new assets.

| What | Where | How to see it |
| --- | --- | --- |
| The window New game is 1,180 units wide: the choices at the left, a large map with the names of the towns at the right. Ten ready-made lands, towns in groups, exact numbers of towns and industries | [windows.md](windows.md), "A new game"; `Ui/src/start.cpp` | "New game": the map comes first, and some seconds later the icons on the ten lands become pictures. Click each land, and turn each choice: the map follows. At 1920 x 1080 and with windows at 150% |
| A window may have several pictures of its own: three textures, found again by the key of the picture | `DrawImage` and `WatchSketch` in `RvShelf.cpp` | the map and the ten pictures stand still together. If they flicker or change places, look at `ImageShown` |
| Names of real places from 30 countries | [maps.md](maps.md), "Names of towns" | a new game in "Fjords": Norwegian names |
| GeoNames in the credits | `Ui/src/credits.cpp` | F8, the first page |
| "Share" and "From a friend" | `TextOfWorld`, `ReadWorld` | Share, choose another land, From a friend, Ctrl + V, Ready: the first land is back |

`-RvKeys` looks at the window as well, and now also waits for the pictures of the lands.

## Version 48, first money, currencies, switches for the host, and playing as another company

Not built in Unreal. Saves are version 18; older ones open, with everything allowed. No assets.

| What | Where | How to see it |
| --- | --- | --- |
| People and mail already wait at a new stop when its first line sets out. The first bus money comes after about 3 minutes instead of 8 | [stations.md](stations.md), "Choices"; [first-minutes.md](first-minutes.md) | build a first bus line: press Start, and people stand at both stops before the bus is there |
| Amounts change with the chosen money. Every sentence of the rules now writes "$ " before an amount (`Dollars`), and the windows change it | [likes.md](likes.md), "Choices" | Settings, "Your choices", Money: Yen. The money above the land, prices beside the mouse, the newspaper, graphs, and a field such as the loan all change; "For 100 dollars" stands beside "Own sign" |
| The host can forbid bribes, exclusive rights and giving money | Settings, Towns and Money | turn "Bribes" off: the button in the window of a town is grey and says why |
| Playing as another company | [scenarios.md](scenarios.md), "The sandbox" | Creative, "Play as": all windows, colours and the money above belong to the other company; its computer waits until you leave it |
| Repaired: a vehicle that waited at a crossing drove on into nothing for good when the crossing grew over the whole of it, because a road there was made wider (`Traffic::Allowed`) | traffic.cpp | nothing to see |
| Repaired: with debts the money above the land kept the sign of the dollar | RvPlayer.cpp | a company below nothing, with euros |

## Version 48, history book and achievements

Not built in Unreal. New files `UiAnnals.cpp` and `UiMedals.cpp`, one icon (`Medal`) and seven skins in the atlas, no assets. Saves are version 18. [medals.md](medals.md), and [windows.md](windows.md), "The history book".

| What | How to see it |
| --- | --- |
| The history book | the book in the row of small buttons at the top left, or "History book" in the window of your company. At 1440 x 1080 the row has no room for the book and the medal, and then leaves them out. In a game of 46 it begins with the last news. Turn the pages with the arrows, choose a year, and another company |
| Its photos are brown until 1929, grey until 1985, then in colour | three years of an old game: the photo comes within a few seconds, and keeps its colour when the newspaper opens at the same time |
| Achievements | the medal beside it, and the medal in the strip of the main menu. Point at one: what it asks, and how far you are |
| A card when one is earned | build a first train line: at the first train a medal comes down at the top, with a sound, and goes again. Two at once come one after the other. It covers no button that is needed |
| They stay | close the game, start it again: the medals are still there, also in the main menu |
| Nothing in Creative | the window says why |

Without a person: `dev.sh screens` has 12 pictures of it (`screens-medal-`, `-achievements-menu-`, `-achievements-`, `-book-brown-`, `-book-grey-`, `-book-colour-`, each `en` and `nl`), and the click test has four checks more, 126 instead of 122: it opens the book, turns a page, and opens the achievements from the book and from the row at the top. Tests never write what the player likes or has earned (`RvKeepLikes`), and `screens` looks at the end whether that is so.

## Version 47, so far

Open since 2027-01-01 on top of 46 (e71fee584 and its repair), not built in Unreal. Saves stay version 17.

**125 new pieces, 1743 in all**, one icon (`Drive`), no materials. All assets have to be made, because the numbers of the pieces behind them move: `Scripts/dev.sh assets` must end with "SAVED all 1872 files" (calculated, never run). **Two new sounds**: `RvMakeAssets -RvSounds`, the log must say 119 sounds.

| What | Where | How to see it |
| --- | --- | --- |
| Telegraph poles, fences, shrubs and tall grass beside tracks outside towns | [near.md](near.md), "Sides of tracks" | a track through open land, from 30 m: wires hang from pole to pole, nothing stands on a crossing, before a signal or at a platform. Off with -RvNoTrackSides. To measure: a low flight along a track with and without it |
| Depots, garages, hangars and terminals belong to their region in the cold, desert and rainforest worlds | [look.md](look.md), "Depots, hangars and terminals of a region" | a depot and a large airport in each of the three, built after 1985. Off with -RvNoRegions |
| Horses, donkeys and oxen with carts in the streets of towns until 1940 | [near.md](near.md), "Horses and carts" | a new game of 1930, a town from 50 m: one animal before each cart, feet on the street; after 1940 none. Off with -RvNoCarts |
| The hooves of carts: a trot, a walk in bends | [atmosphere.md](atmosphere.md) | stand beside a cart: as many beats as steps |
| Everything of a company has the colour that it chose. Until 46 vehicles, stations and depots took a colour from the number of the company, and the choice in the company window only changed windows and faces | `RvPaint` in RvHomes.cpp | Company window, Colours: another first colour for the whole company. Vehicles change at once, stations, depots, airports, shipyards, headquarters, signs and the map within a second or two. Then another one for buses only: only buses change. Company 1 of an older save may look different from before: it has the colour of its windows now. The second colour is chosen and saved, but no model has a place for it yet |
| Letters wait also where only mail vans stop, the first mail van and cargo ship are cheaper | [balance.md](balance.md) | nothing to see |
| The tool Bridge names a height for each end on a hill | [roads.md](roads.md) | the tool Bridge over a valley: its window tells how high to begin |
| After something was built nothing is said beside the mouse until it has moved away (`Hand::built`). Until 46 a red "Too short" or "in the way" looked like a failure | `Use` and `Think` in `Ui/src/tools.cpp` | `look 46-try-lane`, `46-try-beside`, `46-try-dock`: no red words |
| The words beside the mouse go to a side where no window covers them | `DrawWordsAtMouse` in RvPaper.cpp | `look 39-connects`: the whole row "Connects" |
| Scenes of 46 that showed something else: the street lay on a hill, the window covered the refused line, a building covered the mail van | `Decks` in `Ui/tools/looks.cpp`, `Record` in `Sim/tools/scene.h` | `look 46-deck-street`, `46-try-refused`, `46-mail-van` |

**From the driver's place**: see [driver-view.md](driver-view.md).

| What | How to see it |
| --- | --- |
| A seat, a cab and the own front for each vehicle | `look 47-driver`: five pictures. Then the list "Look at this first on the PC" in driver-view.md |
| The camera gets its place in `CalcCamera`. The name of the function, its two arguments and the header `Camera/CameraTypes.h` are from memory: Epic's page could not be read to its end | when the compiler refuses it: RvPlayer.h and RvEyes.cpp, one place each |
| **Repaired:** trains that turned round looked the wrong way, with their lamps at the wrong end (`RvTraffic.cpp`, `RvLooksBack` is gone) | a train from outside, before and after a terminus: front, lamps, smoke, doors |
| Repaired: `rvart_bake_far` asked for a piece with the number -1 and could stop. `far_data.cpp` had a shape for it that nobody used | nothing to see |

Off: `-RvNoCabs` (the camera in front of the vehicle, as before), `-RvCabLight=0` (no lamp in the cab).

## Version 46

Closed on 2027-01-01, on top of 45 (4fcff504a and its repair 4203f768f), not built in Unreal; only repairs still go in. Saves stay version 17.

**New tools without the mouse**: `look 46-try` takes each tool from its bar, presses its buttons and clicks on the land by itself (the word "try" in RvChecks.cpp, `Tools` in looks.cpp, where the same clicks were tried first). Each ends with "its tool built it" and a picture: a narrow lane, a street close beside a railway, the tool Bridge over a highway, an airport, a dock, and a whole line whose last piece is refused, where 45 stopped. `look 46-mail` waits until a mail van has taken letters at a bus stop.

**16 new pieces, 1618 in all**, no materials (all assets again would end with "SAVED all 1747 files", calculated). When all assets were made from 4fcff504a: `Scripts/dev.sh assets -RvOnly=SM_Stairs_Cold+SM_Stairs_Desert+SM_Stairs_Rain+SM_Stairs_Toy+SM_Footbridge_Cold+SM_Footbridge_Desert+SM_Footbridge_Rain+SM_Footbridge_Toy+SM_Statue_Cold+SM_Statue_Desert+SM_Statue_Rain+SM_Statue_Toy+SM_Owner_Statue_Cold+SM_Owner_Statue_Desert+SM_Owner_Statue_Rain+SM_Owner_Statue_Toy`, which must end with "SAVED all 20 files": the four old ones are written again too, because their names are part of the new ones. Otherwise all assets: "SAVED all 1747 files". Both calculated, never run.

| What | Where | How to see it |
| --- | --- | --- |
| High scores over all games at any time. Until 45 they only came with the final screen | [windows.md](windows.md) | the main menu, "High scores", also without any game that ended; the same button in the League of a game. The menu is one line higher: nothing may lie over its lower edge |
| The picture of a road that joins two towns: the line lies at the left of the windows, and the test fails when the line or the row "Connects" is not there | `Connects` in `Ui/tools/looks.cpp`, "line" in RvChecks.cpp | `look 39-connects`: a road on the land, and beside its end a row "Connects" with both names. `look 37-view-drawn` must now have its row "View" |
| The newspaper tells a little more: a second sentence on most pages, and a page about a smaller event after 8 minutes without one | [news.md](news.md) | play ten minutes: the sentences fit on the page, and the page is not in the way |
| People and goods wait in yards with bays; people get on beside trains that are longer than their platform; doors of two toy coaches; people on oil rigs | [near.md](near.md), "What moves (version 41)", at its end | -RvNoBayWaits, -RvNoBoarding, -RvNoCoachDoors |
| Footbridges and statues of each world | [look.md](look.md), "Footbridges and statues of each world" | -RvNoVaried |
| Roads and tracks join, split and cross on a bridge. No railing stands where a second track lies on the same deck (`BridgeArt::open`, from `SharedSide` of the rules, set in `AddBridges`) | [roads.md](roads.md), "Junctions on a bridge" | `look 46-deck`: a street from above and below, a switch, two tracks that cross |
| The tool Bridge goes over the roads and tracks between its two clicks. Junctions on bridges stand on pillars, which are drawn again when something is built below them (`FollowNetwork`) | [roads.md](roads.md), "Junctions on a bridge" | `look 46-deck-street-below`; in the bar for roads the window of the tool Bridge has two groups of pictures, and both fit |
| Computer companies carry the mail of their bus lines, with two vans a line at most; aircraft leave a hangar while another one is still coming to it; a new cargo ship waits until it is full, and a dock names the works and oil rigs on its water | [rivals.md](rivals.md), [aircraft.md](aircraft.md), [ships.md](ships.md) | nothing new to draw; the sentences of the dock window fit in it |
| Repaired: the game stopped when a whole line was proposed whose last piece was refused at once. Also in 45: `riverfold-repairs/45-crash-of-a-whole-line.patch` in the project files, on top of 4fcff504a | `Crosses` in `Sim/src/route.cpp` | nothing to see |

## Version 45

Closed on 2027-01-01, on top of 44 (ebafbfc9f); only repairs still go in, and the next version begins on top of it. To take: 4fcff504a, or the same with repairs. Tests, each run once: 317 rules with Clang and GCC, 7 of the server, 119 of the 120 windows, the models and the strict check. The last one of the windows, `ui_vehicles_large`, has a limit of 4 ms for a depot with 4,000 vehicles and failed on a slow machine with 4.4 ms; version 44 takes 4.8 ms there. Made and seen on the PC up to 42919b165; the repair of the pictures of -RvShots and -RvSandAgain were not built by the thread that wrote this. **Saves are version 17** (narrow lanes). Games of 44 and 45 can't play together. **All assets again**: 1602 pieces, 68 of them once more as calm plants, so the last line must be "SAVED all 1731 files" (calculated), materials too. A repair of 44 is made on top of ebafbfc9f, and the same change comes here.

| What | Where | How to see it |
| --- | --- | --- |
| Narrow lanes: the side streets of new towns in the desert, and a road for players. Stones from wall to wall, cloth, arches, lamps and people | [look.md](look.md), "Narrow lanes in the desert"; [roads.md](roads.md), [towns.md](towns.md) | `look 45-lane`, and the list at the end of that part of look.md; "Narrow lane" in the road window; off with -RvNoLaneLife |
| Scenes for what is new in 44 and 45 (also the river bank) | `Ui/tools/looks.cpp` | `look 44-`: squares of three sizes, stations of 1900, 1970, 1998 and 2012, two renewed ones, a river, streets in the cold, the desert and the rainforest |
| After the pictures of 44: towns in the desert stand on sand, blank desert walls are flat, trees and plants of each world, paler seams in city asphalt | [look.md](look.md), "What the pictures of 44 showed" | **first the picture v44-south4-street again from the same place: are the stepped lines on the blank wall gone?** If not, the cause is another one. Then v44-south13-city-street, the edge of a desert town, a desert town at a river, a square in each world |
| Roads, tracks and canals beside each other at different heights keep room for the ground between them, and no road lies above a track without ground | rules only: network.cpp | a road drawn close beside a railway on a bank is refused, with words that say how far away or how high it must lie; a town beside such a railway: no street cuts into its bank |
| Closer yards in new towns of the cold and the toy world, so that a station reaches about as many people as in the mild one. Towns of older games keep their large yards | [towns.md](towns.md) | `look 44-street-north`: loose houses in yards, closer together than in 44. **A game saved by an earlier state of 45 can't be opened**; those of 44 and older can |
| After the pictures of 45: sand under the whole of a desert town, also where it grew and near a river; little and yellow dirt on white desert walls | [look.md](look.md), "After the pictures of 45" | v45-south4-street and v45-south3-town from the same places. When all assets were made from c3c81cced or later: `Scripts/dev.sh assets -RvOnly=M_Land+M_Art+M_ArtOwn+M_ArtGlass`, which must end with "SAVED all 4 files" (calculated). To measure: `look 44-street-desert -RvHold=40 -RvSlow`, then the same with `-RvSandAgain=5`, which makes the land of the nearest town again every 5 seconds and writes each time into slow.txt. A year that passes fast would show nothing: in a new desert world without transport no town grew by a tenth in 12 years (counted in the rules) |
| Mail vans load and unload at bus stops. Until 44 they looked for truck stops and never earned anything | [stations.md](stations.md) | a bus line in a town, then a Magpie with the orders of the bus |
| The shop shows a model for the chosen cargo; Share and Copy are grey for orders with the wrong kind of stop; the advice of a line names a detour | [survey.md](survey.md) | the same line; the numbers are in [balance.md](balance.md), "The mail van and the tram of 1925" |
| For a first ship or aircraft: the tool for docks names the nearest towns and works on the same water; the tool for airports says "The longest flight now" and "To your nearest airport", in red when that is too far; the orders of a ship have "How this line does", with advice when it leaves less than 35% full | [ships.md](ships.md), [aircraft.md](aircraft.md), [windows.md](windows.md); numbers in [balance.md](balance.md), "The first ships and aircraft of 1925" | 1925, the dock tool at a lake with two towns; the airport tool after a first airport |
| Who has just come into a depot goes to the end of the queue | [roads.md](roads.md) | nothing to see, a test of random commands found it |
| Depots, hangars and terminals by region, **switched off until Joris has chosen** | [look.md](look.md), "Depots, hangars and terminals of a region", also how to switch them on | nothing may look different from 44 |

## Version 44

Since 2027-01-01, not built in Unreal by the thread that joined it. To take: ebafbfc9f, or the same with repairs. **Saves are version 16**; those of 43 and older open (tried with a game of 43 and with full-2020). Games of 43 and 44 can't play together. **All assets again**, materials too: 1578 pieces, 68 of them once more as calm plants, so the last line must be "SAVED all 1707 files". A repair of 43 is made on top of f44050640, never from here.

**Only the materials again:** when all assets of 44 were made from c058879ab or later, `Scripts/dev.sh assets -RvOnly=M_Road+M_Pavement+M_Art+M_ArtOwn+M_ArtGlass` is enough for the quieter village streets and the dirt at the walls. It deletes nothing, makes no pieces, and must end with "SAVED all 5 files" (calculated, never run). Without quotes or commas: a comma ends the list.

| What | Where | How to see it |
| --- | --- | --- |
| After the pictures of 43: lamps and trees in every village street, paved squares only beside a street, no poplars before shops, quieter village streets, dirt at the foot of walls in cities | [near.md](near.md), "After the real pictures of 43" (twice) | `look 43-village`, `43-village-near`, `43-offices`, `43-city`; -RvNoKerbsides, -RvNoDistricts, -RvNoCityDust |
| Land that nobody sees leaves the graphics card after 3 seconds, not after 1,200 frames | [quality.md](quality.md), "The memory of the graphics card" | the usual flight in the full world at Low and Ultra: the highest number in `-card.txt` is about 0.3 and 0.9 GB lower than in 42. Look back after a fast flight: no holes, no land that comes late. As before with `-RvKeepLand` |
| `-RvFillCard=N`: takes N MB of the card, to test smaller cards (new file RvFill.cpp, off by default) | the same | `CARD="free 2000 5000" LEVELS=0 Scripts/dev.sh levels -RvOpen=full-2020`: 2000 must be much worse. If not, stop and keep the card curves |
| `-RvCardList`: what fills the card before and after the two long flights, in the log (build for tests) | the same | one run at Low: `-RvTest=card -RvQuality=0 -RvOpen=full-2020 -RvCardList` |
| Shops, flats, offices, homes, towers, stations and factories look like the year in which they were built, in each world in its own way; villages have small shops of their own. Of the new homes about a third has a flat roof | [near.md](near.md), "Houses that show their decade" | `look 43-village`, `look 43-city`; `-RvOpen=rich` and full-2020; off with -RvNoPeriods and -RvNoVillageShops. Look at a station from before 1950, one from 1965 and one from 2005; in an older save all stations look like the year of that save |
| Homes, shops, stations and factories of the cold, desert and rainforest worlds belong to their region | [look.md](look.md), "Buildings that belong to their region" | a street of each of the three worlds from 30 m, a city from 500 m and 3 km, people who go into a shop, a building site, and the wall between two neighbours of different heights: no holes, no walls without a house behind them. Off with -RvNoRegions. To measure: the cold world first, it has the most triangles |
| Stations are modernised after 32 to 39 years when many people use them: about half become new, the others keep the old building and get a modern part. The square before them grows with the station and its town, in three sizes, and is paved anew every 25 years | [look.md](look.md), "Stations that become modern"; [stations.md](stations.md) | `-RvOpen=full-2020`, and let it run a month for the first squares: no grass or land through the paving, people walk around the fountain, lamps at night. Off with -RvNoRenewals and -RvNoSquares. To measure: a square of size 3 with and without it |
| A station with an even number of tracks gets a building, beyond the outer track, with a covered bridge to the platform | [stations.md](stations.md) | build one with two tracks beside a road: the bridge stands on the platform and its stairs reach the building; people of a train use them |
| Small woods, lines of trees and green river banks on new maps, about a quarter more trees | [maps.md](maps.md) | a new map from 300 m and 1 km. To measure: the same flight on a new map of 43 and of 44 |
| Towns laid out for each world: closed rows in the desert, loose houses in yards in the cold, winding streets in the toy world. In the heart of a city an office or a tower may take the place of up to seven buildings | [towns.md](towns.md) | a new map of each world, from 300 m; a city after 50 years. Towns of older saves stay as they were |
| Groups of bushes, ferns and tall grass behind the reeds of rivers and lakes | [near.md](near.md) | a river from 10 to 60 m; off with -RvNoLushBanks |
| Cities in far fewer pieces: bays that are alike are one large piece | the same, "The rest of the town in large pieces" | the same picture with and without -RvNoPanels, and a flight at 1 to 3 km over the largest city: the order of measuring is in near.md |
| Lakes keep their real shore from afar, towns end in groves and gardens, quays have goods | [look.md](look.md), "The ten weakest places" | `look 42-whole-line` and `look 42-village`; off with -RvNoLakeShores and -RvNoOutskirts. The trees at the edge of a town must not end at a straight line. A river that flows into a lake, from 300 m and 5 km |
| Electric trains, monorails and maglevs of the toy world are toys | [look.md](look.md) | off with -RvNoToyTrains |
| Undo of a road or track that joins a busy one works while vehicles are on the old one (rules only) | [borders.md](borders.md) | a side road onto a busy street, then undo: nobody jumps |
| The first truck, the Donkey, costs 20,000 and 4,000 a year and carries 8 tonnes, at 28 km/h as before (rules only) | [balance.md](balance.md), "The first truck" | a new game from 1925: the window where trucks are bought |
| "Five more" in the window of a vehicle buys five at once with the same orders; the depot opens, and "Start all" sends them off (windows only) | [windows.md](windows.md) | the window of a truck: the button and its words fit, also at 1920 x 1080 |
| A vehicle long without service goes to any depot; all tracks before a station with eight platforms can be built; a model that is not for sale any more is news once a year; rivals thin out a long queue of trucks (rules only) | [trains.md](trains.md), [rivals.md](rivals.md) | by hand: eight platforms side by side, and a track to each |
| Trains that stand face to face are news again each year, with how long it lasts and how many wait behind them; "21 trains lost money last year" names the line that loses the most (rules only) | [trains.md](trains.md) | the news of a late world, `-RvOpen=full-2020` |
| A server too looks which guests could go on as the host; "Let the others find you" asks first and says that the computer listens from then on and that Windows may ask about its firewall (rules and windows only) | [multiplayer.md](multiplayer.md) | the window Play in a game with a guest: the longer question fits |

With the real mouse: `dev.sh checks stocks` clicks on "Real stocks" and then on "Take everything" in the window New game, starts a small game with each, and looks whether the game has that choice. It is also in `dev.sh checks`.

A game that an earlier state of 44 saved (386ef6dd0 to dbaa46de4) does not open here: the number is the same, the parts are more.

## Version 43

Closed on 2027-01-01, only repairs still go in. An early state (89699277c) was compiled on the PC; nothing of it was played there yet. Tests, each run once: 312 rules (Clang), 6 of the server and the strict check on 8e5e5e90b; 312 rules with GCC and 118 of the windows on d1e8924f4, which has the same rules and windows; the models on fd987f86a, where they are the same. **Saves are version 15**; those of 42 and older open and play by the new standard, in which works always take their cargo. Games of 42 and 43 can't play together. **All assets again** (`dev.sh assets`). Its last line must be "SAVED all 1639 files": 1510 pieces, 68 of them once more as calm plants, 11 without leaves in two kinds, and 39 materials, trees and others. With "COULD NOT SAVE" something is old or missing, and the program ends with 1. The sounds stay as they are; when they are made again, "SAVED 117 of 117 sounds and 12 of 12 songs".

| What | Where | How to see it |
| --- | --- | --- |
| The deer of the pack are read and drawn once behind the loading picture | [near.md](near.md), "Deer from a pack" | in the log the line of the pack stands before "loading is done"; no still picture when the first deer come |
| Squares between offices, a pump and tubs with flowers in villages | [near.md](near.md), "Streets that fit the place" | `dev.sh look 43-offices` and `look 43-village`; off with -RvNoDistricts |
| Pigeons have a free spot on each square, people walk around it, and both stand on the paving; deer of a herd no longer stand in each other, and the deer are read behind the loading picture | [near.md](near.md), "Birds and deer" | `look 42-pigeons` and `look 42-gulls`: both now fail when no bird is drawn. With "0 birds are drawn there" that line and the log go to the thread of the birds. Off with -RvNoPigeons |
| Baskets with flowers on lamp posts, aerials and dishes on chimneys by year | [near.md](near.md), "Baskets on lamps, aerials on roofs" | `look 43-village`; off with -RvNoBaskets and -RvNoAerials |
| Hedges, low walls and wild strips on the borders of the painted fields | [near.md](near.md), "Hedges between painted fields" | `look 43-hedges`; off with -RvNoHedges. To measure: a low flight over fields with and without it |
| People with planted feet, and close by with elbows and heads that turn; clothes by decade and season | [near.md](near.md), "People up close" | `look 43-city`, and a full station from 5 m; off with -RvNoLimbs and -RvNoWardrobe. To measure: a full station at Low, Medium and High |
| More dust, stains, cracks and rough stone in towns, most in cities | [near.md](near.md), "More dust and rougher surfaces in cities" | `look 43-city` beside `look 43-village-near`, which must be as in 42; off with -RvNoCityDust. To measure: a street from 10 m at Low, Medium and Ultra. Joris may still want it stronger: one number, 0.25, in three materials |
| When a village becomes a town, or a town a city, its streets, houses and lawns are made again | `ARvWorld::UpdateLines` | play a town past 1000 people: no jump of the whole town, no long frame |
| Rivals can build about half of the railways that they plan, before one of three (rules only) | [rivals.md](rivals.md) | after ten years with rivals: railways that are not only short |
| Each town in the desert with 200 people has a water tower, and it never closes; the window of the town says that water goes there (rules only) | [economy.md](economy.md) | `look 43-water-tower` |
| The first railway that the game advises goes to a works that goes on taking the cargo (windows only) | [first-minutes.md](first-minutes.md) | the second lesson in a new world |
| In a queue without gaps somebody lets a vehicle out of a depot or a bay (rules only) | [roads.md](roads.md) | a depot beside a full street |
| A works always takes its cargo and pays, and each supply makes something by itself; "Real stocks" in the window New game is the harder choice, where a full store slowly empties. Saves are version 15; older ones open and play by the new standard (rules and windows only) | [economy.md](economy.md), "How a works takes and makes" | the window New game, part "Industries"; the window of a steelworks in both kinds of game |
| Late in the game on the largest map the slowest steps take less than half of the time (rules only) | [economy.md](economy.md) | a full world of 2020 at four times the speed: no jerks. In the cloud the slowest hundredth took 16 to 23 ms, on slow cores |
| Undo takes a whole line back or nothing, and leaves the land under a new road beside a building as it is. An airport no longer moves the land under a track beside it (rules only) | [borders.md](borders.md) | "Whole line", then undo; an airport close beside a track |
| While the host is still there, it tries whether each guest who agreed can be reached as the next host, and the window Play says so to both (rules and windows only) | [multiplayer.md](multiplayer.md), "Who can go on is tried before the host stops" | two computers: the guest presses "Let the others find you", and the line about this computer appears. A firewall may ask once at the guest |
| `-RvSlow` also writes what the two threads do that send work to the graphics card, to find the one frame of 406 ms in a very first start | "The long frame of a first start" below | a very first start with `-RvSlow`, and one with `-dpcvars=r.pso.evictiontime=10` as well |
| Stops and depots also stand on a road of up to 8%, not only 4.5%; undo of a track that crosses another no longer stops the game; entrances of tunnels at a joint; ferries of rivals (rules only) | [stations.md](stations.md) | by hand: a bus stop and a truck stop on a road of 8%. Shelter, kerb, people and the vehicle must stand on the ground at both ends, and nothing may hang in the air |
| Dust and dirt on walls and pavements 1.4 times as strong, stones and kerbs 14% darker (assets) | [near.md](near.md) | `look 42-worn` and `look 42-village` beside those of 42; and a city towards evening (`-RvHour=18`): it must not look dirty. Off with -RvNoWear and -RvNoStreetWear |
| With a high sun the picture is a third of a stop darker and the shade gets that back from the sky, so that pavements and white walls keep their pattern | [look.md](look.md), "Noon in version 42" | `look 42-village` beside the old one: pavement in the sun about 200 of 255 (it was 216), the shade as before. To try: `-RvNoon=0` (as in 42) and `-RvNoon=0.6` |
| More people in streets with doors, most near offices, and there fewer thick coats over the suits in winter | [near.md](near.md), "People who fit the place" | `look 42-offices`: fails with fewer than 15 people or 4 in suits within 60 m. To measure: a street between offices from 10 m with and without `-RvPeople=0`, because twice as many people are drawn there as in 42 |
| A whole line before it is built: both ways are seen from far away, the window has the prices on its buttons ("Cheap: $...", "Flat: $...", "Build it for $..."), and "Cheap" is never dearer than "Flat" | [bars.md](bars.md), "A whole line from two clicks" | `look 42-whole-line`: waits for both ways and both prices. To measure: with `-RvHold=20`, and once with `-RvHoldMoves` too; with `-RvSlow` when it stays below 40 pictures a second |

What the PC should look at, from the review of 43 (people and hedges are repaired since then). `-RvHold=N` lets each scene of `dev.sh look` stand for N seconds while the world goes on, and writes its speed into the report: pictures a second, average, 95%, 99% and the longest frame.

- The line in the log about the deer of the pack stands before "loading is done", and there is no still picture at the first deer.
- A street between offices from 10 m (`dev.sh look 43-city -RvHold=60 -ResX=3440 -ResY=1440`), with and without `-RvPeople=0`, with `-RvQuality=0`, `1` and `2`: people far away go and come one by one, never a whole pavement at once. Near offices they are seen to about 90 to 130 m, elsewhere to 140 m. Posing them takes 2 to 3 times as long as in 42 (0.3 to 0.4 ms a frame in the cloud).
- The same with and without `-RvNoCityDust` at High.
- People who board: `look 41-boarding -RvHold=20`, with and without `-RvNoBoarding`.
- A low flight over fields with and without `-RvNoHedges`, and at Low and Medium: where the hedges end, the painted strip begins to get wider (materials again).
- A long whole line: `look 42-whole-line -RvHold=20`, and once more with `-RvHoldMoves`, which lets a mouse go round over the land without the real one.
- Midnight: `look 40-sea-low -RvHour=0` and `look 39-edge-large-low -RvHour=0` without a dark band at the horizon, and dark enough for a night; once at 21 and at 5 o'clock, where the mist changes its colour; and a street by night under a grey sky, not too dark ([look.md](look.md), "Midnight in 42").
- `look 43`, and `look 42-village` with and without `-RvNoon=0`.
- A town that passes 1,000 people: no long frame.
- "Industries" in the window New game: "Take everything" is chosen in an easy and a normal game, "Real stocks" in a hard one. All words fit on the buttons, also at 1920 x 1080, and a click changes the choice. Then in one game of each kind a steelworks with only iron ore: with the standard it pays, makes steel and smokes, and its window says what comes of 100 units; with real stocks it waits for coal, and its window says so.
- An old save (`-RvOpen=full-2020`): it opens, and its works take everything.

## Version 42

Not built in Unreal yet. Join it only after 41. **All assets again** (1449 pieces, which make 1575 files with their calm and bare kinds, materials and others; `dev.sh assets`). **The deer of the pack** (`dev.sh animals`, once for each folder of the game, before the package). **And the sounds** (`RvMakeAssets -RvSounds`, the log must say 117): `dev.sh assets` does not make them, and without them the old ones play and nothing says so. A new file of the game: `RvAnimals.cpp`. The saves stay version 14.

| What | Where | How to see it |
| --- | --- | --- |
| "Whole line" and "Whole road" in the build bars: two clicks, the game looks for a cheap and a flat way, and only "Build it" builds, all of the line or nothing. A track planned over many kilometres is drawn with fewer strokes, and from far away also as a thin line | [bars.md](bars.md), "A whole line from two clicks" | `dev.sh look 42-whole`. Look at the pale second way, and pull the line while the camera moves: the search runs beside the frames, so nothing may stop |
| Trains wait less at busy crossings and leave a depot the right way; a whole line between two platforms costs about as much as one without them; two warnings "Look out" (rules and windows only) | [trains.md](trains.md), [bars.md](bars.md) | a whole line between two platforms, and one across an own track: it goes over it, or says that trains wait there |
| A player proves who they are with a signature that fits one line only, and "Go on alone" takes the world as it is, also a full one (rules and windows only). A list of players of 41 is not read: the game says so, the world stays fine, and everybody comes in as a new player | [multiplayer.md](multiplayer.md) | as a guest in a full world, after the host has stopped: "Go on alone". The usual loading picture, without a long still picture before it |
| When the host stops, one player goes on as the host and the others follow; the window for playing together says which file to keep a copy of. One line in `RvEvening.cpp` gives that file its full name. New buttons in the window Play: 24, 25 and 26. A guest's address goes to the others only after "Let the others find you" | [multiplayer.md](multiplayer.md), "The others follow by themselves" | three programs or computers: both guests press "Let the others find you", the host stops, one presses "Go on as the host", the other "Follow the others". Then the same with the host's cable pulled out |
| An advice about trains that hold up others while they wait | [news.md](news.md) | a single track with trains to two places |
| People in suits near offices, and straw hats, overalls and baskets in villages | [near.md](near.md), "People who fit the place" | `dev.sh look 42-offices` and `look 42-village`; off with -RvNoFolk |
| Seventeen more recordings, so that buses, trucks, trains, ships and aircraft of different kinds and years sound different. Those of the toy world that Joris found bad are not in it | [atmosphere.md](atmosphere.md), "Which vehicle has which sound" | make the sounds again (`RvMakeAssets -RvSounds`): the log must say 117. `Sound/calculated/whistle.ogg` is gone, a recording stands in its place |
| Dust and splashes at the foot of walls, faded paint, grass along walls, vines, dusty pavements; more at old houses, nothing in the toy world. The number that says what kind of thing an instance is now also holds this: a material that reads it takes `% 8` | [near.md](near.md), "A lived-in look" | `dev.sh look 42-worn`, and by hand after rain, in snow and in the toy world; people and vehicles must have no dirt at their feet, because they have three numbers for each instance and not the fourth; off with -RvNoWear, -RvNoStreetWear, -RvNoWallGrass and -RvNoVines. To measure: a street from 10 m at Low and Medium with and without -RvNoWear, in turns and with the same kind of build. Only the material can cost something there: counted in the largest city, grass and vines are 6 parts more beside 167 in view from 100 m, and none from 3 km. So the pieces stay at every level; if the walls cost more than 0.3 ms at Low, let `WearOf` in `RvHomes.cpp` and "PlainStreets" in `RvWorld.cpp` leave them out there |
| Gulls before docks and behind ships, pigeons on squares and chimneys | [near.md](near.md), "Birds and deer" | `dev.sh look 42-gulls` and `look 42-pigeons`; off with -RvNoGulls, -RvNoShipGulls and -RvNoPigeons. To measure: with and without -RvAnimals=0 |
| Deer at the edge of woods, from the pack that Joris chose, which stands only on the PC and never in git | [near.md](near.md), "Deer from a pack" | `dev.sh shots deer- -RvDeer` gives 15 pictures, and the log must say "Riverfold deer: those of the pack". Off with -RvNoDeer; -RvNoPack shows our own. To measure: Low, Medium and Ultra beside a wood with and without -RvNoDeer |
| Pale mist at the horizon in place of a dark blue band, also in checks; soft rows on fields and none in grass; a check that asks for an hour gets its light and its cold | [look.md](look.md), "Version 40 beside the chosen pictures" | `dev.sh look 40-sea`, `look 40-mist`, `look 39-edge-large-low` and `look 41-smoke`; in the game one evening and one night (`-RvHour=20`, `-RvHour=0`): no glowing stripe on the horizon. The old band: -RvDarkMist |

On the PC, in this order: `dev.sh animals` (it copies 19 files of the pack and says whether git ignores them), `build`, `assets`, the sounds, `look 42`, `shots deer- -RvDeer`, `package`. Last, the deer pictures from the package too (`-RvShots -RvDeer`): its log only says that the files opened, so look whether the legs move and the colours are right. About the deer also: a few pictures shortly after each other while they walk and run, dusk, snow, a slope, whether stag and doe reach the grass with their mouth, and whether the picture stands still for a moment when the first deer come into view. Without the first step the package stops with a message. Two measurements wait: the street with and without -RvNoWear, and `look 41-boarding` with and without `-RvTry=moving`, whose pictures have to be compared.

## Version 41

Not built in Unreal yet. No assets again. A new file of the game: `RvBoarding.cpp`. The saves stay version 14.

| What | Where | How to see it |
| --- | --- | --- |
| People get on and off, and move while they wait; doors of coaches open; somebody carries the goods; homes smoke when it is cold; people go in and out of doors | [near.md](near.md), "What moves (version 41)", with a switch for each | `dev.sh look 41` for a bus, a cold morning and a shopping street; a train and a ferry by hand. To measure: with and without -RvNoBoarding and -RvNoHearths |
| "Replace now" in the window Replace, signals around a junction with one click, a second track goes around a platform, a track over a road at a sharp angle becomes a bridge, and the bars say beforehand when a council refuses (rules and windows only). Games of 40 and 41 can't play together | [trains.md](trains.md), [tools.md](tools.md) | the signal bar with "Around a junction" on a junction without signals |
| Docks reach further (450, 500 and 550 m), so ferries fill and earn (rules only) | [stations.md](stations.md), [balance.md](balance.md) | a dock in the hand: its circle |
| A ship is not offered docks that it can't use, with the reason; "Change tracks" changes what it shows (windows only) | [windows.md](windows.md) | the orders of a ship: "Choose a station by its name" |
| A break in the line of up to two minutes loads no world, and when the host stops for good a guest goes on, and the others get their own companies there (rules and windows only; read in the Unreal code: nothing to connect, because commands keep their numbers and the world stays the same one) | [multiplayer.md](multiplayer.md), "When the host stops for good" | two computers: pull out the cable for 30 seconds. No loading picture may come |
| A guest whose line was gone comes back by itself, also when the host opens the game again from its last save (rules and windows only) | [connection.md](connection.md), "Tried over a poor line" | two computers: pull the plug of one for half a minute |

## Version 40

The PC compiled b2c5f2985 of it without a fault, and no Unreal code changed after that. Nothing of it was seen or measured yet. **All assets again** (`dev.sh assets`). A full run empties `Game/Content/Generated` first, or models that are gone would go into the package; only its folder `Sound` stays, because `-RvSounds` alone makes that one. RiverfoldEditor has two new files, `ArtStreetWorlds.cpp` and `ArtToyStation.cpp`. The saves are version 14; those of 39 open.

| What | Where | How to see it |
| --- | --- | --- |
| Shelters, cars, crossings, lamps, truck stops by their freight, stations and headquarters of each world | [look.md](look.md), from "Along the streets of each world" | `dev.sh look 40`, and `dev.sh checks scenes` for truck stops; off with -RvNoStreetWorlds |
| Aqueducts, locks and canals in the stone of their world, shipyards with a hall of their own | [look.md](look.md), "Aqueducts, shipyards and large headquarters of each world" | `dev.sh look 40-shipyard`; off with -RvNoStoneWorlds and -RvNoPortWorlds |
| Lighter shapes for the soft light: about 592 MB in place of 1444, an estimate | [near.md](near.md), "What the models weigh" | below eaves, roofs and porches, beside 39; the old ones with `dev.sh assets -RvFineLight` |
| No spare shapes in a Windows package | below | below |
| Choose, sell and share orders for a whole list, one message for the losses of a year, who did what in the company (rules and windows only) | [windows.md](windows.md) | the list of vehicles, with some of them chosen |
| Each kind of goods can have a real destination, a setting (rules and windows only) | [stations.md](stations.md) | the settings of a new game |
| Rich rivals invest in their towns and works, and share airports; slow aircraft land sooner (rules only) | [rivals.md](rivals.md), [aircraft.md](aircraft.md) | a game with rivals after some years |
| Sea up to the horizon, pale mist, calmer marshes, dry plants in the desert, narrower rows on fields | [look.md](look.md), "Version 39 beside version 38" | `dev.sh look 40-sea`, `look 40-mist` and `look 39-desert`; the switches stand there |
| Rivals build roads for trucks, only the missing piece of one, and bridges at sharp angles are long enough (rules only) | [rivals.md](rivals.md) | a game with rivals after some years |
| Repaired in `dev.sh look`: it starts with `-RvOnlyBars`, or the old tools of the tests take the keys for Road and Track; a building is asked for with its place; no note about Escape over a picture | `RvChecks.cpp`, `RvPlayer.cpp` | `look 39-house`, `look 39-connects`, `look 39-first`, `look 39-edge-large` |
| Vehicles go to a depot for a newer model also without breakdowns, signals and tracks find their place at platforms and switches, and a waiting train says who stands first in its queue (rules and windows only) | [trains.md](trains.md) | a train that waits at a red signal: its window |
| Two trucks more in the toy world: Drum (1942) and Domino (1985) | `Art/src/toy_vehicles.cpp` | the shop of a truck depot there, and both on the road with their lamps by night |
| Banks without ribs: straight at the ends of airports, docks, bus stations and works, and soft where a bridge begins (rules only, map rules 8) | [maps.md](maps.md) | the airport of `dev.sh look 39-airport`, and a bridge from the side |
| When two players change the orders of one vehicle, the first change stands and the second player is told; a better model is named; a loan above the most, and ships that can't go somewhere, are explained (rules and windows only) | [saving.md](saving.md), [ships.md](ships.md) | the orders of a ship, and `dev.sh together` |
| Goods of the toy world pay less for each unit, because its vehicles take two to four times as many (rules only) | [economy.md](economy.md) | the prices in a toy world |
| A new track keeps 20 m from truck stops and yards, and a truck that blocks a queue for minutes is towed to a depot (rules only) | [roads.md](roads.md), [stations.md](stations.md) | an old saved game with a queue that stood still |

**The spare shapes of the models stay out of a Windows package** (`bGenerateNaniteFallbackMeshes=False` in `DefaultEngine.ini`). Unreal keeps a simple copy of every Nanite model in the memory of the card, for computers without Nanite. Riverfold can't start there, so [Epic advises to leave them out](https://forums.unrealengine.com/t/nanite-fallback-mesh-buffers-vram-residence/2563974); somebody there won about 400 MB with it. A Mac keeps them. It works while packaging, so the editor shows no difference.

- **To measure:** the memory of the card at Ultra in `dev.sh levels -RvOpen=full-2020`, beside 39. The coarser distance fields of 40 are in that number too, but the log tells them apart: `rhi.DumpResourceMemory 60` names the distance fields, while the spare shapes are the hundreds of small things that are only in its total.
- **To look at once:** seeing through houses, trees and trains; the small pictures of models in the windows; crowns far away. Smoke, beams of light and models of add-ons are not made for Nanite and keep their own shape.
- **If a model is missing in the package but not in the editor:** take the line out and package again. Search the log for "fallback" first.

**What the numbers of 40 say** (files `first-run-40-*` in `Packaged/Kept` on the PC, full world of 2020, 3440 x 1440):

- **The graphics card takes as long as in 39**: 4.3, 6.2 and 12.1 ms at Low, Medium and Ultra (4.2, 6.1 and 12.0 in 39). The sea to the horizon, the mist and the new streets cost nothing that can be measured.
- **40 seemed 15 to 20% slower at Low and Medium, but only the processor was slower**, in everything it did, also where no code had changed. The same program was as quick as 39 two minutes before, and when both flew in turns 40 gave 193 pictures a second at Low and 39 gave 192. So first look at the milliseconds of the card, the game and the drawing thread one by one, and let two versions fly in turns, before looking for a fault in the code: [quality.md](quality.md), "For tests".
- **Players have more than these tests say.** They use the build for testing. The game that players get (`Shipping`) gave 192 pictures a second at Low and 139 at Medium in version 39, where the other gave 141 and 98: the drawing thread takes less than half the time there.
- **`moving` saves 1.4 ms of 13.4 in a town at Ultra**, and next to nothing in a flight. The pictures of that test show the open sea, so nobody can judge the look from them. To do: `dev.sh look 41-boarding` with and without `-RvTry=moving`, and look below the bus and at the walls beside it. If there is no difference, High and Medium get it; Ultra stays as it is.

**What the numbers of 39 left** (files `first-run-39-*` in the project files):

- **The four frames of 68 to 83 ms at Ultra were behind the loading picture**, so nobody sees them. While playing one of 66 ms was left. Unreal was putting new houses and trees in the list for its soft light (`UpdateDistanceFieldObjectBuffers`), on one thread. [Epic's advice](https://forums.unrealengine.com/t/distance-field-performance-when-toggling-datalayers/2735145) is `r.DistanceFields.ParallelUpdate` and `r.GPUScene.ParallelUpdate`: on now. To see: frames over 50 ms in the usual flight with `-RvSlow`.
- **A row `moving`** leaves all that drives out of that list, as Epic advises for small things: `dev.sh cheap moving -RvOnly=moving`, at Ultra. Look under trains and trucks, where it may get a little lighter. Off until somebody has seen it.
- **Planning a line does not hold up the picture**: it runs beside it, and takes 0.24 ms for 150 m, 1.0 for 600 m and 4.5 for 2 km in the full world (11 before; `FindCrosses` jumps over what is far away, with the same answers). The 396 ms of `dev.sh draws` were the search for ten places with hundreds of trials, only in that test.
- **The frame of 412 ms in the very first start** waited for threads that help. `slow.txt` now also says where those are ("helpers"): the usual first run with `-RvSlow` tells it.
- **False teeth on roofs at Low**: `r.Shadow.Virtual.NormalBias` 2 there (it was 1 in 39). Look at the spire of `levels` level 0, and whether a strip of light has come back between a house and its shadow.
- **Memory:** at Low half of what the game takes (2.4 of 4.6 GB, 1920 x 1080) is room that Unreal uses for a part of each picture. The log now ends with a second list that names it (`Transient=yes`). Most of it is what Nanite sets aside for every shadow and picture, always the same size. Less room for one of its lists (`r.Nanite.RasterIndirectionMultiplier` 1; Unreal 5.9 has 1.5) was tried in 40: about 110 MB less at Low and no speed. Too little room would show as missing parts of models in a full view, so it stays as it is ([about that list](https://forums.unrealengine.com/t/question-about-nanite-transient-buffers-and-r-nanite-rasterindirectionmultiplier/2662222)), and the row `room` is gone. 56 MB for sparks that the game does not have are gone.

**Five rows of `dev.sh cheap` are gone** with their code: `single`, `lit`, `light`, `lighter`, `trees`. Only Low has simpler trees (`bCalm`), always all of them.

## Version 39

Not built in Unreal yet. **All assets again** (`dev.sh assets`): the walls of bridges and tunnels are painted by the instance now. The saves stay version 13.

| What | Where | How to see it |
| --- | --- | --- |
| After the first line the strip below teaches a first railway | `rvui/first.h`, [first-minutes.md](first-minutes.md) | a new game in The River Bend: a bus line that earns, and then it speaks of grain |
| Land and a coast beyond the map, also of the largest one: the drawn land is twice as wide there (`RootSide`), and coarser beyond the map | `RvWorld.cpp`, `WantsDetail`; [maps.md](maps.md), "Beyond the edge" | the largest map from far away at its edge: a coast, no straight line. Off with -RvNearLand |
| Beyond the edge the land has ground of its own instead of a mirror of the map (0hgo8s 200f3917c). A piece of land there takes about 4 ms of a helping thread in place of 1, counted in the cloud | `MapPlan::GroundAt`, one line in `RvWorld.cpp`; [maps.md](maps.md), "Beyond the edge" | `dev.sh look 39-edge`: the woods and fields beyond the edge are not the mirror of those in the map, and no seam lies on the edge |
| Shaping land loses no work: a guest and the window of the land work twice as fast as before, as the host always did, and a short click does something | `Terrain::Apply`, `UseTool` in `RvPlayer.cpp` | raise land from the window of the land and as a guest: does the speed feel right? Click once, very short |
| Stops cost half as much each month, and the news warns when a works waits for something else (rules only) | [balance.md](balance.md), "Can a beginner live?" | a new game with one bus line: it keeps some money |
| No crossing of streets holds a piece of a bridge, a building says what it needs to grow, and a row "Connects" while drawing (rules and windows only) | [maps.md](maps.md), [windows.md](windows.md) | a town at a river |
| Deeper daylight, fresher grass, rows on fields | [look.md](look.md), "Version 37 beside the chosen pictures" | the usual pictures; the light off with -RvNoDeeperDay |
| Bridges, tunnel mouths and platforms in the stone of their world | `InStone` in `RvHomes.cpp`, [look.md](look.md), "Bridges, tunnels and platforms of each world" | a stone bridge in the toy world has coloured blocks; off with -RvNoStoneWorlds, platforms with -RvNoVaried |
| Rivals build more railways, airports fit in more places (a little higher when a hill stands before the runway, and a small corner of a beach may be filled), and a canal joins a river without a fault (rules only) | [rivals.md](rivals.md), [aircraft.md](aircraft.md) | a game with rivals after some years |
| City and International airports fit in many more places, and the tool says why a place is refused and shows the nearest one that works (rules and windows only) | [aircraft.md](aircraft.md) | from 1948: a City airport in the hand, the mouse still over a town for half a second. Beside the mouse stand why not, "Nearest place" with distance and direction, and "Price there", with a green mark on the land. The search runs beside the picture for up to a second, which must not stutter |
| A full store is told in the news and the windows, the news of the year names the largest cost, a station says what it costs in a year, and a camera on a vehicle waits at the door of its depot (rules and windows only) | [economy.md](economy.md), `Ui/src/stations.cpp`, `Ui/src/camera.cpp` | the window of a station; a works whose goods nobody takes away |
| Medium flies as smoothly as High: trees change one kind of one square in a frame, land that nobody needs is forgotten, a brush works thirty times in a second, far towns keep all their parts | [quality.md](quality.md); `ShadeTrees`, `UpdateLand`, `MayBrush` in `RvWorld` | see "To measure first in 39" |

### Pictures of what nobody has seen yet: `dev.sh look`

`Scripts/dev.sh look 42` makes the pictures with 42 in their name, `look 41` to `look 37` those of the versions before, `look` all 87, and `look edge` only the coast. No mouse and no window on the screen, but the graphics card works: about ten seconds for each picture, a guess. It needs the packaged Development game with the add-on Toy box beside it.

- Everything is in `Packaged/Look`: `look-NAME.png`, and `list.txt` with one line for each picture that says what it should show. Who judges the pictures needs only this folder.
- `Ui/tools/looks.cpp` (`rv_looks`) builds each situation as a small saved game, with the commands that a player gives. The test `ui_looks` tells when new rules leave no place for one of them.
- The game does the rest in the part `scenes` of `RvChecks.cpp`. It can open a window, switch colours on, draw a line up to its end without building it, set a quality level, follow a vehicle, wait for birds and fail without them, or go to a bank, a lookout or steps nearby. A line is drawn as after the key of its tool: the bar opens, a click, and the mouse waits at the other end. Right before each picture the game asks whether the window, line, strip or colours are there. When not, or when there is no picture, its line in `list.txt` says "DO NOT JUDGE THIS ONE" and why. Whether it looks right only the picture tells.
- A new picture is one line with `Shot` in `looks.cpp`, and its name in the table in `main`.
- Not in it: the great works of towns (`dev.sh checks scenes` has one). The song line shows only while the folder MP3 has no songs.
- Without Unreal only the places of the cameras were looked at, for 26 of them.

### What stops a package, found before

The ensure that stopped the package of 38 is now found by `Game/Check/strict/cooks.py`: a name in `DefaultScalability.ini` that Unreal did not make for quality levels. `strict.sh` runs it with our own list of names. `dev.sh package` runs it first, in a second, and compares with Epic's own `BaseScalability.ini`; `COOKS=no` before the command packages all the same. It also finds a map, class or model in the settings or the code that is not there, and what only the editor has. Unreal tells only the first wrong name of a run, this check tells all.

### To measure first in 39

`LEVELS="0 1" Scripts/dev.sh levels -RvOpen=full-2020`, about 10 minutes (a guess), beside the numbers of 38 in [quality.md](quality.md). Expected: Medium has no more frames above 25 ms than High had (22), Low about half of its 40, and both need clearly less memory of the card than the 7.2 and 7.4 GB of 38. The new end of each report says which part of the game took the time. Look at two pictures of Medium: far towns and woods as at High. At one picture of Low: no rows of dark teeth on slate roofs and above the blinds of glass towers (`r.Shadow.Virtual.NormalBias`, twice the usual), and no strip of light between a house and its shadow.

`Scripts/dev.sh draws`, about three minutes (a guess): ten roads and tracks beside the houses of a town and through its woods in the full world, without the mouse, once as usual and once with `-RvNoOnlyChanges`. The lines are looked for in the world itself (`rvui/ten_lines.h`); in the cloud all ten could be built. For each line of the test the output shows whether it was built, and the long frames and pauses after it. The usual flight never drew near a town, so in 38 it could show no difference.

The flight in the full world once more with `-RvSlow`: `Scripts/dev.sh test slow39 -RvSlow -RvOpen=full-2020`. In 38 nearly all "long frames" of such a flight were still **behind the loading picture**, where the world may take its time; those lines say so now. While flying two were left in each run:

- About 30 ms right after the jump to the corner of the map, on the thread of the game, in "homes". Likely the lists of all squares that are suddenly far away, thrown away at once: about 300 of them, 0.04 ms each in the cloud. Now four in a frame. The line "slow homes" tells whether something else is left.
- One of 43 to 62 ms, about eight seconds into the fast flight, on the thread that draws, at High and Ultra. The files don't say why, so nothing was changed. The place differs by up to 4 km from run to run, so it is not one model; a list on the graphics card that has to grow is a guess ([somebody else's case in 5.8](https://forums.unrealengine.com/t/ue-5-8-2-severe-gpu-residency-stalls-during-world-partition-distance-field-buffer-resizing/2841748)). The lines "pause in frame", from 35 ms on now, name the function of the engine: `grep "pause in" Saved/slow.txt`.

The beginning of a song held up the picture for 73 ms, because its file was read at once. It is read beside the frames now: listen whether a song still begins, also after "next".

By hand: shape land with each brush, also in a full world; it should feel as before. Fly away for half a minute and back: no holes in the land.

The usual flight on a map of 32 km that begins at its edge, once as usual and once with `-RvNearLand`. Counted, not measured: 832 pieces of land in place of 736 from the middle, 814 in place of 568 from the edge, and on maps up to 16 km as many as before or fewer. A piece has 8,192 triangles.

## Version 38 (the version after 37)

Not built in Unreal yet. **All assets again** (`dev.sh assets`): new models for harbours, airports and the toy world, with two new wrappers in RiverfoldEditor (`ArtPortWorlds.cpp`, `ArtToyVehicles.cpp`). The saves have version 13.

### To measure first

All of it uses the graphics card, and none of it the mouse, except number 5. No other game or compiler may run. The answers of 1, 3, 4 and 5 are for the thread "Make Riverfold run on every PC".

1. `Scripts/dev.sh levels -RvOpen=full-2020`: about 25 minutes (a guess). Keep the text and `Saved/Shots`. It flies over the full world of 2020 (see "The late world" below), the heaviest there is. First copy `riverfold-measure/late-world/full-2020.riverfold` from the project files to `Packaged/Development/Windows/Riverfold/Saved/Tests/SaveGames`. Only version 38 or newer opens it.
2. The freeze: on the same saved game ten roads near a town and through woods, once as usual and once with `-RvNoOnlyChanges`, both with `-RvSlow`. Copy `slow.txt` away after each, because the next start writes it again.
3. `Scripts/dev.sh cheap ultra -RvOnly=history+rays+coarse+leaves+beside`: about 12 minutes (a guess).
4. The line "start: world made or loaded, ..." in the log of any start with `-RvSlow`.
5. By hand: change the quality while playing, and note how long the picture stands still. Choose Medium, start again, and see whether it is still Medium.
6. A first start with `-RvChoose`: how long the loading picture stays. The choice waits at most 8 seconds at each level for the whole world, so 44 seconds at worst. If that is too long, make `LONGEST` in `rvui/quality.h` smaller.

| What | Where | How to see it |
| --- | --- | --- |
| Only the tree that is felled or the house that comes goes to the graphics card, and no longer all of its kind in the square | `OnlyChanges` in `RvWorld.cpp`, `RvDiffer` in `RvHomes.cpp`, [near.md](near.md), "After version 37" | draw a road through woods with -RvSlow, and the same with -RvNoOnlyChanges. No tree or house may be missing, be there twice, or have the colour of another |
| Industries that do well get another building, up to three times, and one sees it being built (rules from the maps thread, models from the models thread) | [economy.md](economy.md), "Industries that grow"; `AddWorks` in `RvHomes.cpp` | a mine that made much for years, and the news "Business is good": a fence and a scaffold on its land, about 200 days long. The square is made again only when `art::WorksStage` changes |
| Full shops: a town that gets food and goods grows faster, and has more stalls on its squares and at its market halls (rules from the maps thread) | [towns.md](towns.md), "Full shops"; `Trade` in `RvSim.h`, `FollowNetwork` in `RvWorld.cpp` | the wash "Shops" on the map, the window of a town, and a square before and after some months of goods. Empty shops: one stall, where there were three. Off with -RvNoFullShops: three, as before |
| Roads and tracks climb over the track of another company by themselves (rules from the vehicles thread) | [borders.md](borders.md) | draw a road across the track of a rival |
| The toy world has 33 vehicles of its own, sold only there (models from the models thread, rules from the vehicles thread) | the lists of models in Sim, `ArtToyVehicles.cpp` | a new game in the toy world: the shop of each depot. Wheels, lamps and doors stand where they should |
| Colours of profit on the map and on the land (from the maps thread) | `Wash::Profit`, `RvWash.cpp` | the button in the window of the company |
| A town clears the plot of a great work that nobody pays for in four years (from the maps thread) | [towns.md](towns.md); no new code in Unreal | the plot becomes empty land, and nothing of the fence stays |
| The camera of a scene rises gently when something is built in front of it | `Chaser` in `Ui/src/camera.cpp` | nothing jumps in the journey behind the menu |
| Worn paths from bus stops to houses in other streets, railings and steps where a street runs above the land, dressed corners beside stops and depots (from the models thread) | [near.md](near.md), "Paths, steps and corners that come by themselves"; `Stops` and `Stairs` in `RvNear.cpp` | build a bus stop in a town: the lawn makes room for the path. Off with -RvNoPaths, -RvNoStairs, -RvNoCorners |
| The paces of a new game are called Normal (as cheap as "Quick" in 37), Slow and Very slow | `Ui/src/start.cpp` | New game: "Pace of building" |
| People at work in harbours, shipyards and airports, worn concrete | `AddHands` in `RvHomes.cpp` | a harbour where something waits, by day, from 100 m; off with -RvNoPortLife |
| Harbours and airports in the look of their world | `AddDock` and `AddAirport` in `RvHomes.cpp` | the north, the desert and the toy world; off with -RvNoPortWorlds |
| Paving from the steps of a finished great work to the pavement | `Greats` in `RvNear.cpp` | a finished theatre; before there was lawn |
| No long frame when the first road, bridge or track comes, and a loading bar that moves at a first start | `AskPrograms` and `AddPatch` in `RvWorld.cpp`, `URvPatchComponent::CreateSceneProxy`, `TryLens`; "The first start of version 37" above | a first start with -RvSlow. Every new road, track, bridge, field and house must appear. Off with -RvNoPatchWait |
| Quality of the picture: Low, Medium, High, Ultra, single settings, and a choice by the game at the first start | [quality.md](quality.md), `Ui/src/quality.cpp`, `RvScreen.cpp`, `Config/DefaultScalability.ini` | `Settings`, part "The picture"; `Scripts/dev.sh levels` |


Riskiest of the quality: changing `sg.` groups while playing has never run with this many pieces, and `DefaultScalability.ini` is read by Unreal only, so a wrong name there is silently nothing. Not a word of it needs new assets or changes a saved game.

## Version 37, closed for new features

Built on Windows without a repair (9ycqxj 5e637db26). Version 36 is f7a655875. **All assets again** (`dev.sh assets`): M_Road has a new input Id, MPC_Sky a new number PlainStreets. The saves have version 12, and games of version 2 can no longer be opened. What never ran in Unreal stands below the table, riskiest first.

| What | Where | How to see it |
| --- | --- | --- |
| Building is much cheaper, and New game has three prices: Quick (standard), Normal and Slow (from the vehicles thread) | `Ui/src/start.cpp`, [economy.md](economy.md); no new code in Unreal | New game: the part "Prices" under the buttons. Slow, then a road: it costs three times as much |
| Subsidies have a reason: a town or an industry asks for what it lacks, and the windows say why (from the maps thread) | rules and `Ui/src/subsidies.cpp`; no new code in Unreal | the window with subsidies, and that of a town or an industry with a subsidy |
| Great works of towns: a large park, market hall, theatre or stadium that a company pays for in five parts (rules from the maps thread, models from the models thread) | [towns.md](towns.md), `Greats` in `RvNear.cpp` | the window of a town of more than 800 people; `dev.sh checks scenes` opens one |
| A brush for the land shows what it has cost since the button went down | `StrokeCost` in `RvPlayer.cpp` | raise a hill: the price grows beside the mouse. A guest in a game of somebody else does not see it |
| Industries: worn ways between their parts, and people at work there by day (from the models thread) | [look.md](look.md), `AddWorks` in `RvHomes.cpp` | an industry that is awake, by day, from 100 m; off with -RvNoWorksWays |
| Scenic rides: passengers pay up to 30% more for a beautiful ride (rules from the maps thread). While a road or a track is drawn: the line "View" beside the mouse and a sign on each beautiful stretch. "What to see" has the colours "Beautiful land" | [economy.md](economy.md), `AddView` in `RvLines.cpp`, `Wash::Scenic` in `RvWash.cpp` | draw a track along a coast; `dev.sh checks wash` |
| Lookouts beside beautiful tracks and country roads (from the models thread) | [near.md](near.md), `Views` in `RvNear.cpp` | build a track along a coast or through hills |
| Rivals choose their lines for the new prices, and bring what a great work asks for, its sponsor first; the lowest fare is only for buses and trams now (from the vehicles thread) | rules only, [rivals.md](rivals.md) | the window of a rival a few years after it came: more lines, and none that lies on bridges all the way |
| Windows with blinds, curtains and plants, banks with flowers and stones beside roads and tracks, streets with patches and drains (from the models thread) | [look.md](look.md), "Seen from close by" | `Scripts/dev.sh cheap close -RvOnly=windows+slopes+streets`; switches -RvNoWindowDress, -RvNoSlopes, -RvNoStreetWear |
| Stations, bridges and tracks of add-ons (from the models thread) | [own-looks.md](own-looks.md) | the add-on Toy box |
| Shorter steps when somebody looks for a way or lays a road (from the maps thread) | rules only | -RvSlow while a road is drawn over 10 km |
| What costs more than you have says so while you draw: the price is red, beside the mouse stands how much is short and whether a loan covers it, and the part of the line beyond your money has crimson stripes. For all tools with a price; not with endless money or in the creative mode | `Purse`, `BeyondMoney` in `Ui`; `Dear` in `RvLines.cpp`, `RvTrains.cpp` | a new game with the price Slow, then a track over 5 km and an international airport. Look whether the stripes can be told from the red of what cannot be built |
| Less work for the picture: wooden walls and foundations in fewer pieces, fewer shadows, galleries only to 3.5 km (from the models thread) | [near.md](near.md), "Everything of 35, 36 and 37 beside version 33", with the order for switching off when the speed drops | a south city; `Scripts/dev.sh cheap order -RvOnly=trees+five+still+streets+slopes+windows` |
| The player's own songs come from Saved/MP3 when Windows lets nobody write beside the game | `RvOwnMusic` in `RvSound.cpp` | a game in a protected folder: the log says "the folder for own songs is", with Saved |
| A check of what nobody has seen in the real game: other climates, a flood, an air crash, a change of buses, the lumber works | part `scenes` in `RvChecks.cpp`, `Sim/tools/scenes.cpp` | `Scripts/dev.sh checks scenes`: no mouse, about five minutes (a guess) |

### Never ran in Unreal, riskiest first

All of this was only read with Clang and `strict.sh`. That finds names, types and headers, but not what the engine does with it. Try it in this order; the switch turns a part off without a build.

| | What | What can go wrong | How to see it soonest | Off |
| --- | --- | --- | --- | --- |
| 1 | Materials: M_Road with the input Id, MPC_Sky with PlainStreets | with old assets, or when the input is not connected, all roads are grey or black | `dev.sh assets` without a material that failed, then any street from 50 m | -RvNoStreetWear |
| 2 | About 100 new pieces (1,337 now) | a piece without a mesh leaves a hole, and the numbers of all pieces after it shift when only a part of the assets was made | `dev.sh assets` for all; `RvCheckPlaces` in the log | |
| 3 | The part `scenes`: eight games loaded one after another | the level goes away under a step of the check; a second loading that never ends | `dev.sh checks scenes`; if it stops, `Saved/Tests/scenes.txt` has the last line | leave it out |
| 4 | Stations, bridges and tracks of add-ons | a mesh of an add-on is asked for before it was read | the add-on Toy box | -RvNoOwnLooks |
| 5 | Banks with plants, walls and steps, made again while a line is built | hitches near long new lines; walls beside the land instead of against it | build a track through a hill and stay there | -RvNoSlopes |
| 6 | Stripes where the money ends (`Dear`) | the preview is planned again and again when the money moves around the price; stripes too fine to see from high up | a track that costs about what you have, while the game runs, with `-RvSlow` | |
| 7 | Curtains and plants in windows | flicker behind the bars of the windows | a city from 100 m | -RvNoWindowDress |
| 8 | Wooden walls and foundations in longer pieces | boards stretched, or a gap at a corner | a rainforest town, a terrace on a slope | |
| 9 | The folder for own songs | made on the thread of the game: a slow disk could hold up the first song | the line "the folder for own songs is" in the log | |
| 10 | Great works (`Greats`) | the plot is up to 130 x 100 m: grass, lawns or trees through it, steps to the street that end in the air, a name that stands beside its board | the saved game `scene-great` of the part `scenes` | -RvNoGreats |
| 11 | Lookouts (`Views`) | one that is not level, or stands too close to a track | a track along a coast | -RvNoViews |
| 12 | The view while drawing, and the colours of beautiful land | the preview comes later for long lines, because it looks around every 100 m (0.6 ms for each kilometre, beside the frame); the colours take 30 to 50 ms on another thread | a track of 5 km along a coast, with `-RvSlow` | |
| 13 | Ways and people in industries | people who walk through a wall or over a track, ways that hang above the land | a coal mine with a station, by day | -RvNoWorksWays |

Version 36 compiled on Windows without a repair, and the click tests in the editor passed. Still to do with 37, because 36 had none of it: a package and the Shipping build, speed, pictures, tests with the mouse, and the tests of the rules and the server on Windows.

From before 37, also never tried: playing together between two programs (`dev.sh together`) and between two computers, and `dev.sh version build` as a whole.

## Version 36, closed for new features

Not built in Unreal yet. Version 35 is 0ca18fb16, with four repairs of its build on Windows. **All assets again** (`dev.sh assets`): new materials M_Ditch and M_GrassWind, more numbers in MPC_Sky.

| What | Where | How to see it |
| --- | --- | --- |
| Grass near the camera moves in the wind; ditches, harbours the right way round, squares before stations, round ends of streets, town entrances, tunnel mouths, white steam and more (from the models thread) | [look.md](look.md), a switch for each | `Scripts/dev.sh cheap still -RvLow` measures the wind in the grass |
| The same picture with less work for the graphics card (from the models thread) | [near.md](near.md), "Work that nobody sees" | `Scripts/dev.sh cheap unseen -RvOnly=ground+again+hidden+deck+unseen` |
| The land goes on beyond the edge of the map (from the maps thread) | `MakeLand` in `RvWorld.cpp`, [maps.md](maps.md) | fly to a corner of the map: no stripes |
| Room for airports, room for ships, lines of height and where you may drive as colours on the land (from the maps thread) | `Ui/src/wash.cpp` | the button "What to see"; `dev.sh checks` presses all of them |
| A lost train, bus or truck names the cause, and "Where" goes there (from the maps thread) | `SimLost.cpp` is a new file | take a piece out of a track that a train needs |
| The logo: the icon of the program, the picture while it starts, and the loading screen | [LOGO.md](../Art/LOGO.md), `ARvHud::DrawAll` | start the packaged game: the logo stands above the bar, with smooth edges, and not in the main menu |
| Queues at docks, runways and crossings; rivals search in steps; an airport can become a larger kind; the camera waits at the door of a depot (from the vehicles thread) | rules only, no Unreal code | a busy airport and dock at triple speed; the window of an airport offers the larger kinds |
| Keys for the connection come from Windows itself (from the maps thread) | `bcrypt.lib` in `Riverfold.Build.cs` | playing together as before |
| What only Windows has is asked for only there (from the models thread) | `RvPathText`, [mac.md](mac.md) | the buttons for the folders MP3, Files and Reports still open them |

The packaged game of 35 ended before a window came, because a member of a class asked the command line before `main()` (`RvHomes.cpp`). `strict.sh` now finds that (`early.py`). The editor never shows it: start the **packaged** game once in each version.

Version 33 broke twice about 15 seconds after its start, and 35 could too: the camera that travels behind the menu puts the tool away (`ARvWorld::WantMark`) before the first step has shown a network. On a busy computer the step comes later than the camera. `ShownNet` is empty until then: nothing that the player calls may count on it. `Moment` is there from the beginning. The folders AddOns and MP3 had nothing to do with it; `package` now refuses while that game runs all the same.

`strict.sh` now also finds a number that becomes a bool (C4800), a name of `[A, B]` made in a lambda inside a lambda with a list (C3493), and a function of the models that only the editor builds. It needs `clang-tidy` and takes about four minutes.

## Version 35, closed for new features

Not built in Unreal yet. Version 34 is e0d0efea2.

| What | Where | How to see it |
| --- | --- | --- |
| Moss on roofs, lawns in towns, farm yards (from the models thread) | [look.md](look.md); `-RvNoGreens`, `-RvNoFarmGround` | **needs `dev.sh assets`** |
| The list of saved games is read by the thread that saves, and the settings are written once, 1.5 seconds after the last change | `GameLoop::Work`, `RvKeepSoon` | the test `ui_evening_alone`; with `-RvSlow` no line "slow turn without a step" after a save. Change a setting, close the game within a second, and it must still be there |
| **With `-RvSlow`, a pause tells what the game was doing** | `RvPause.cpp`; `-RvNoPause` leaves it out | lines "pause in frame N, after 100 ms, game: ... < ... < ..." in `Saved/slow.txt`, see below |
| A frame never waits for the thread that reads the news | `ARvWorld::NextPage`, `NextAdvice`, `NextLine` | nothing to see |
| Late worlds are smoother: a new road renews only what lies beside it (from the vehicles thread) | rules, `pages.h` | `slow step` with `-RvSlow` in a late world |
| Sixteen more ways to save on the sun, its shadows and the woods, all off in play | `RvCosts.cpp` | `dev.sh cheap trees -RvOnly=...` and `dev.sh cheap sun -RvOnly=...`, about ten minutes each, see [near.md](near.md) |
| Woods far away don't shine (from the models thread) | `M_Art`, `MakeMesh` | **needs `dev.sh assets`**; look at woods 1 to 3 km away under a low sun |
| The woods follow the seasons (from the models thread) | [look.md](look.md) | **needs `dev.sh assets`** for all models |
| Hedges, walls, rows of trees and rails beside roads between towns, wooden houses in the rainforest, street lamps of five eras, harbour cranes and gangways (from the models thread) | [gaps.md](gaps.md); `-RvNoVerges`, `-RvNoHuts`, `-RvNoCranes` | **needs `dev.sh assets`**: 22 new models; what to look at stands in gaps.md |
| Every window has a button, and so have the things that only a letter key did | see below | the test `ui_reach` presses all buttons of the windows; look at the camera button and at Game |
| Quicker start and loading | see below | the lines "start:" and "loading" in `Saved/slow.txt` |
| Ten worlds one after the other, without the mouse: `-RvTest=worlds -RvWorlds=10` | `RvWorldsTest.cpp` | part of `dev.sh version` |

**Saves are version 10 now** (69k0le 866892af8 with 0hgo8s 0ea34a46d): much smaller saved games, an encrypted line between players with invitations, rivals that keep growing and four settings that forbid them a kind of transport. Games of versions 1 to 9 still open; a game of 35 does not open in 34. In Unreal: `SimCipher.cpp` and `SimLandFile.cpp` are new files, so make the project files again when the editor asks. The code of others in `Sim/third` is only included by `cipher.cpp`, never built by itself. To look at: Play together, open, "Copy the invitation"; then Ctrl+V in the field below on another computer or in a second program. A pasted text takes the place of what stood in a field, as long as nobody changed that.

**About as light as 33:** `dev.sh cheap` has a row "before" for the small things on far houses and the shadows of what lies on the ground (89f5d8a1 of the models thread). Signals beside each other hang on one bridge; `-RvNoSignalBridges` puts each on its own post again. Finding room for the bridges takes at most about 0.7 ms a frame.

**Safer saved games:** a save that was cut never takes the place of the good older one, and a damaged file cannot ask for all memory (0hgo8s ed3322f1a). The test of the rules on Windows has to include `save_`; `dev.sh version` does.

**After loading another game:** the numbers for the materials (autumn, blossom, bare trees and now grass) were remembered for the whole program, but each world of the engine starts with those of the file. So a game loaded in winter could show green trees until the season changed. They are now remembered per world (`ShownYear`). To see: load a game in January twice.

**All checks by themselves: `Scripts/dev.sh version build`.** It makes everything (build, all models, both packages) and then runs the first start of both packages, the flight over the usual world and over a late one, ten worlds in a row, the pictures, the rules and the server. Nobody needs to watch, it takes no mouse, it goes on after a failure, and what needs a step that failed is "not run". Then `Packaged/version/summary.txt` has one page: what failed and the first line that says why, the speeds with those of the run before in brackets, long frames, start and loading, and the memory that each world keeps. While it runs, that page tells how far it is.

- Without the word `build` it takes the packages that are there. A package that was started before has no first start any more, and the summary says so. With `long` also `costs` and `film`, about half an hour more.
- It does not begin while Riverfold is open, and it never closes that game. When the computer is busy with something else it waits five minutes at most, and then says that the speed is not fair.
- Not in it, because they take the mouse: `checks`, `newcomer`, `together`, `server` with the game, `first`, `programs`.
- The script was tried on Linux with made-up programs that build, fail, break and hang. Not yet on Windows.
- The late world is `Sim/tests/data/version8_rich.save`, copied to the saved games of the tests. **It is small**: 8 km, the year 1977, 14 towns with 17,170 people, 67 vehicles. It says how the usual things of a game run, not how a full world does. That one is `full-2020.riverfold` in the project files (49 MB, too large for here): 32 km, the year 2020, 90 towns with 1,040,026 people, 1,022 vehicles and 1,496 cars. The test begins in its first town, with 128,447 people.

**Read once more for crashes** (30 December 2026): models that are kept or read early, what outlives a world, work on other threads, and the end of the program. No crash was found. Repaired: the landing gear, doors, cranes and traffic lights of one world went on in the next under the same numbers; the clouds could go on with the material of the world before; the list of level beams is emptied for each world; "loading is done in" began to count again while the first view waited for the graphics card. The rules alone keep nothing: 30 worlds in a row end with 0.04 MB more (`ui_evening_many`). What the engine keeps, only `worlds` on the PC can tell.

**Buttons for what only a key did.** Joris could not find the depots behind the letter B, so nothing may have only a key.

| What | Where it is now |
| --- | --- |
| Remembered places 1 to 4 (go there, and remember this one), home, straight from above, only the land | the camera button. When all windows are hidden, "Escape: the windows come back" stands above for 5 seconds |
| Chat, players | on the top bar while others play along, and in Game; the sign "3 new in the chat" can be clicked |
| All tools together | Game, "More tools" |
| All your depots, shipyards and hangars | the list of vehicles, "Depots". From there each opens, with its shop |
| Place a building (Creative) | the window Creative, "Place a building" |
| Console and inspector | Game, after "Tools for makers" is on in the settings |

Left without a button, on purpose: "Only show the price" (every tool shows its price beside the mouse already), "Close all windows" (each has its cross), and pressing Ctrl for more things at once.

**Where the time of a start goes.** Read in the code, not measured. What was changed, each with a switch to compare:

| Before | Now | Switch |
| --- | --- | --- |
| The world read about 1,300 models one after the other on the thread of the game, and again for each new or loaded world, because the old level let go of them | `URvEvening` asks for all of them at once when the program starts, they are read beside the saved game, and they are kept | `-RvNoEarly` |
| Behind the loading picture houses had 1 ms and plants 1.2 ms of a frame, as in play | 12 ms each, and more jobs at once | `-RvNoHurry` |
| Each world flew past 17 views, because the graphics card must have seen all once | only the first world of the program does; the next show 3 | `-RvAllViews` |
| Good places for the tests were looked for in every start | only in tests | - |

To measure: start with `-RvSlow`, load a saved game with F9, and read `Saved/slow.txt`: "start: ..." has the milliseconds of the models and of the waiting for the world, "loading, view 3 of 17: ..." what each view waited for, and "loading is done in ..." the whole. When a view waits longest for land, the 30 ms of `LandMs` are the limit. If the second world shows a long frame in the first seconds, compare with `-RvAllViews`. The memory grows a little, because the models stay between two worlds: the check `loads` tells.

**The pause lines.** A thread of its own looks at the clock. When a frame lasts longer than 35 ms after the loading (60 until version 38), it asks the engine where three threads are at that moment: the game, the one that draws, and the one that talks to the graphics card. It asks again after 80, 100, 130 ms and so on, ten times at most. The innermost function comes first. This works the same way as the engine's own detector of pauses, which Shipping leaves out. Read them like this:

| The line of "game" has | Then |
| --- | --- |
| `ReadFile`, `CreateFile`, `FFileHelper`, `LoadPackage` | a file on the game's own thread: the function behind it says which. "reads at once: ..." names a file of the package |
| `ARvWorld::...`, `ARvPlayer::...`, `ARvHud::...` | our own work: the function with the line |
| `Wait`, `FFrameEndSync`, `FlushRenderingCommands` | it waits for another thread: look at the lines "draws" and "card" of the same moment. `CreatePipelineState` there is a program of the graphics card |
| `CollectGarbage` | the engine throws things away |
| the same as always, and `Sleep` nowhere | the computer gave the time to another program |

It needs the names: `Riverfold-Win64-Shipping.pdb` must be in `Game/Binaries/Win64`, where the build puts it, or beside the program. Without it the lines have numbers (`Riverfold-Win64-Shipping.exe+1a2b3c`), which can still be looked up later with the `.pdb` **of the same build**: so keep that file. Not known: whether the engine's functions show their names, because that needs the `.pdb` files or libraries of the installed engine; our own functions at the end of the line do anyway.

## The checks by themselves

`Scripts/dev.sh checks` does what a person would try after a new build, with the real mouse and keys and with fixed cameras, on 3440 x 1440 (about eight minutes, a guess). `Scripts/dev.sh checks shore` does one of them. The switch is `-RvKeys -RvChecks`, or `-RvChecks=NAME`. Each line of the report begins with `ok` or `FAILED`; the log has the same lines behind "Riverfold check:". It is written after each line, so it also tells how far a run came that broke. The pictures are `Saved/Tests/checks-*.png`.

| Name | What it does | What it can't tell: look at the picture |
| --- | --- | --- |
| `shore` | Looks for a bank, from 20 m high: the strip is there, and what it costs in a frame | whether the waves look good: `shore`, `shore-without` |
| `glass` | Holds C over a town and lets go | `glass-before`, `glass-held`, `glass-after` |
| `photo` | F12, "Take it", and reads the file. It moves the picture out of the player's folder | `photo` |
| `view` | The camera button, a small view, and closed again | `view` |
| `map` | M, three clicks far apart, and whether left, right and up are the same as on the land | whether rivers and woods look alike: `map` |
| `group` | Pulls a train from the list of vehicles onto a group | `group`, with the train on the mouse |
| `select` | Two trains stand on the land: the outline, a click, two clicks, Ctrl + click three times, a box around both, and a click on a house | `select-outline`, `select-box`, `select-chosen`, `select-house` |
| `wash` | The camera button, "What to see", each of the five colours on the land, and none again | whether they can be read: `wash-speed`, `wash-slopes`, `wash-owners`, `wash-jams`, `wash-served` |
| `plan` | Road, "Only plan it", two clicks: nothing is built. The tool goes away, comes back, and "Build" builds it | `plan`, `plan-built` |
| `favourite` | Keeps the settings of the road tool under a name, changes them, takes the favourite, and throws it away | `favourite` |
| `windows` | Two clicks on a title roll a window up and down. A pinned window stays with Escape | `windows-rolled`, `windows-pinned` |
| `tunnel` | A land of its own (`-RvMap=7 -RvSize=8 -RvRelief=2`), a second start: towns grow until one has dug a tunnel. The road lies free before both ends, and the hill lies over them | whether the walls stand well in the hill: `tunnel-one`, `tunnel-other`, `tunnel-above` |
| `scenes` | A start of its own, without the mouse, also in `dev.sh version`. Opens sixteen small saved games that `Sim/tools/scenes.cpp` makes in about a minute: the climates north, south and toy with their own industries and the bare ground of the desert, a flood behind a beach, a jet that crashes at a small airport, people who change from one bus to another, a lumber works that fells trees, and a great work of a town that opens. New in 39: a truck brings wood to a paper works, copper ore to a smelter and yarn to a kite works, trucks hand their coal to a train and have their share, a town in the snow gets food and one in the desert the last of its food and water, and later in both a new building begins. Each is saved up to 40 seconds before it happens. About ten minutes, a guess | whether it looks right: `scenes-scene-*`, and `-before` where something happens |
| `language` | Game, Language, the first translation, English | `language` |
| `loads` | F5, then F9 three times: the same roads and vehicles, and the memory after each time | - |
| `keys` | F1 opens the help, then the window with all keys: scrolls to the map, clicks, Ctrl + K | `keys`, with the question |
| `restart` | The second start: the map still opens with Ctrl + K. Then M is back | `restart` |
| `host`, `guest` | Only with `Scripts/dev.sh together`: see below | `togetherhost-*`, `togetherguest-*` |
| `server` | Only with `Scripts/dev.sh server`: see below | `joinserver-*` |

- `Scripts/dev.sh together` starts two programs beside each other, for a screen 3440 wide, and prints both reports. There is only one mouse, so they take turns through the files `Saved/Tests/together-turn-1.txt` to `5`: don't touch the mouse meanwhile. What it does with the real mouse and keys, and `-RvPair` (RvPairTest.cpp) does not: open and close the game with a password in the window Play, join by typing the address, a wrong password and then the right one, get the models of an add-on that only the host has (Toy box), start a company with a password in the window Players, write to each other after Enter, show a place and go there, raise land as a guest and compare its height at the host, make the picture of the whole map as a guest, and go on alone after the host closed. Most of the time goes to that picture (25 pieces of 2048 points). When something fails without which the rest makes no sense, both stop at once. The file of the picture is taken away again. Never run in Unreal so far.
- `Scripts/dev.sh server` builds the server without a picture (in `Packaged/Server`), gives it a new folder with the password "sesame", starts it, and lets the game join it over "Play together" with the address localhost. The game reads the welcome of the server, writes in the chat, starts a company, raises the land, and sees the time go on. Then the server is told to stop, the game shows the ways on, and goes on alone. Two more lines tell whether the server heard the player and saved its world. Without Unreal the start, the password and the stop were tried on Linux.
- `Scripts/dev.sh newcomer` is a new player with the money of a new company who only does what the line of help says (`-RvByHelp` in `RvLineTest.cpp`): the button that it names, and the place that it shows. `newcomer.txt` has every sentence with the second at which it came, and a line with FAILED when the help does not ask for what comes next.
- Changed keys are kept only with `-RvChecks`, in a part of the settings file of its own (`RiverfoldChecks`), so a test never touches the keys of the player.
- `not there to click on: ...` means that no button was drawn within five seconds. Look at the picture of that check first.
- The limits are guesses until they were measured: 1.5 ms for the strip, and 150 MB or 4% for two more loads.

## When the game closes

All test runs of version 29 ended with "exit code 43", although their reports were whole. Git Bash shows only the lowest byte of the number. 43 is what is left of 777003, which Epic calls `CrashReporterCrashed` ([ECrashExitCodes](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Core/ECrashExitCodes)): the crash reporter broke while it handled a crash. So the game most likely breaks while it closes, after the report was written. `Scripts/dev.sh test` now asks Windows for the whole number.

- `Saved/Tests/end.txt` holds one line for each part of the end, written at once. The last line tells after what it broke. A good end has "asked to close", "the engine begins to close", "a level ends", "nobody looks at its world any more", "the evening ends", "the world is gone", "the engine lets go of its parts", "the engine is closed, its objects go", "the program itself ends" and "the static objects of the game go". The order of the parts of the engine is Epic's.
- In the log of a test of 29 stand "LogExit: Exiting." and "Log file closed", and `Saved/Crashes` has nothing new. So when it breaks, then after that: while the program deletes its static objects.
- Two suspects are repaired, neither is proven. First, `TFuture`s that live as long as the program: each holds an event of the engine and gives it back when it is deleted, and those of the icons were still there after every run. They go now while the engine is still whole: `RvBeforeEnd`, use it for each new one. Second, pieces of land were given back to the graphics card when the last objects were deleted. Now they stay (`RvPatch.cpp`); `-RvFreeAtEnd` does it as before.
- When it still breaks: the last line of `end.txt`, the last 15 lines of the log and the folder `Saved/Crashes` say where to look.

## Hitches and memory

The code of the game was read once for work that holds up the picture, and for what only grows. Repaired, each in a commit that can be taken alone:

| Commit | What | How to see it with `-RvSlow` |
| --- | --- | --- |
| 045997958 | The look ahead of the bar tools (ten times in a second) runs on a worker | "slow hand" while drawing a road from the bar |
| 6f9d13198 | The log also names clicks, the player, the windows and new steps | see below |
| c5c37ac7c | Pictures of the tool windows and buttons of the bars are made on workers | "slow drawing of the windows" when a bar opens for the first time |
| 295168a92 | Animals and people are looked for on a worker, also when a town builds a street | "traffic" in "slow parts", low flight over towns |
| 893652aba | Houses more than 12 km away let go of their lists | memory after a flight over the whole region |
| 24fc2376f | All sounds are read behind the loading screen | no "slow reading of a sound" after the first seconds |

**The frame of about 170 ms while drawing a road** is not explained by one thing that can be measured without Unreal. The rules themselves need 25 ms at most for a click, measured in the container in a world of 8 km, and the look ahead 5 ms. So fly to a town, draw ten pieces of road with `-RvSlow`, and read the lines around each "long frame":

- "slow click: ... waits" is the step of the rules that was still running; "rules" the building itself; "copies" the copy of the world for the picture (`Take`); "shows" what `FollowNetwork` does.
- "slow look at a new step" is `Adopt` after a normal step.
- When none of these is there and "render" or "gpu" is high in "long frame", it is the engine: new shaders, or shadows and Lumen after much land changed.

**The first road** (found in version 30: "Waited for PSO creation" in the log). Version 31 drew each material once behind the loading picture (`RvWarm.cpp`) and also a thick line and a picture below it (`DrawAll`). Measured on Aurora with an empty memory of the graphics card (`-clearPSODriverCache`), six lines of the test: with it, five materials were still missed and two frames waited 100 and 200 ms behind the loading picture. With `-RvNoWarm` nothing waited, and only the engine's own `DefaultLightFunctionMaterial` was missed. So the engine makes the programs of our materials early by itself, and the squares themselves asked for some that the game never needs (they move, so they have a speed). What had waited in version 30 was most likely the flat drawing, which `-RvNoWarm` does not turn off.

- Since version 33 the squares are off. The thick line and the picture stay. After version 37 `RvWarm.cpp` is gone: `ARvWorld::AskPrograms` only asks for the programs of the same list, and draws nothing.
- **Never use `-clearPSODriverCache` on a computer of a player.** `dev.sh first` did until 30 December 2026. The engine then empties a folder of the graphics driver. Epic does not say that it takes only the files of this game, and very likely it takes those of all games. They come back by themselves, but each game starts slower once.
- `bash Scripts/dev.sh first` builds the six lines and lists what was missed (material, kind of piece, step of the drawing) and which frames waited. Only `DefaultLightFunctionMaterial` may be there. That held in version 33.

Known, and left as it is, with the reason:

- `ARvWorld::Do` copies the whole moment again after each click (`Take` with `bNew`), on the thread of the game. The answer must be there at once, because the tools go on with it. If "copies" is high, split `Take`: the gates and lamps of all roads (`TakeRoads`) are only needed when `Lanes` changed, and can come with the next step.
- `ShowLoose` never takes instances away, because the engine then forgets how fast the others move and they get smeared. After a night in a large town the hidden ones stay. If "loose" shows up in "slow parts", take them away in a frame in which the camera jumps.
- The joints of all monorails are found again when any road is built (`JointsOf` in RvTraffic.cpp). Cheap without many monorails.
- A window of the library is made by the worker of the rules, but a click makes it at once on the thread of the game. "slow player" tells.
- A song is read when it begins: "slow beginning of a song". If that is more than some milliseconds, ask for it with `LoadPackageAsync` a few seconds earlier.

**Possible errors of the compiler**, because Epic's pages for them could not be read from here: `FImageUtils::DecompressImage(const void*, int64, FImage&)`, `FImage::ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB)` and `FModuleManager::Get().LoadModule` in RvPlayer.cpp (pictures of the tools, c5c37ac7c).

**Tests without Unreal:** `ui_trial_beside_bus` and so on look ahead on another thread while the world goes on. With ThreadSanitizer (GCC) six lines in world 7 gave no warning. Six lines one after the other in world 5 (`./trial all 5`) still fail for the ship, which finds no way by water: known, with the vehicles thread. Each line alone in world 5 passes.

**The help for a new player** (`-RvNoFirstLine` turns it off, see [first-minutes.md](first-minutes.md)): start a new game with `-RvFresh` or "New game". A strip of paper stands above the build bars, and a gold frame around the button Roads. Follow the sentences with a bus until it earns. Then the last one goes away after a minute, and a new game shows nothing more until "Help with the first line" in "Your choices" is on again. Look whether the strip lies under the windows, and not over the hint of a tool.

**Joined from the models thread** (775aad6ed): `RvMakeAssets` for all pieces, and with `-RvSounds`. New: `RvNature.cpp`, see "Sounds of animals and water" in [near.md](near.md).
