# Connecting the windows to the game

For the thread that builds `Game/Source/Riverfold`. State: the game at c91500633 (9ycqxj), `Ui` at the commit of this file (69k0le). Read by looking at the code; nothing here was tried in Unreal. Each group is one version for a player, and what shares work stands together. Details are in the guides that are linked.

**What the game has now.** `RvSheets.cpp` draws one window of `Ui` at a time, opened as `Fleet` with F10, and `World->WantSheet` makes it. It draws `Text`, `Facts`, `Buttons`, `Table`, `Strip` and `Graph`, and asks for a text, a number, a choice, or yes and no. All else goes through the game's own windows (`RvMoney` to `RvNew`) and its own order panel for trains.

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
| The rest of `Act` | `each` is there. Missing: `with_new` (commands with the id of the last result), `quiet`, `look->follow`, `keep`, `frames_back`, `next_song`, `last_song`, `pause_song`, `open_music`. `run` and `shoot` come in groups 6 and 7. |
| Questions on the map | `Need::Place`, `Vehicle`, `Station` and `Area`: hide the question, wait for a click in the picture, then `DoUi(UiAsked.Do(given))`. `Vehicle` can also be a click on a row, and can have `options` beside it. Now it says "comes in a later version". |
| `Need::File`, `Need::Key` | The file window of the computer, and `Keyboard::Catch` (group 4). Until then: grey. |
| Letters | A field takes only A to Z, digits, space and hyphen. Use the characters that Windows sends (`InputChar`), so that é, ü and € work. |
| Numbers | `TextOf(input, number)` in place of the own text. A slider: `number` between `least` and `most`. |
| Orders | `DoUi` sends trains to the own panel and refuses the others. Open `Window::Orders` for every kind, and take the own panel away. |
| More than one window | A list of open `Ask`s in place of one, each with its own sheet. `Frames` says where each opens and keeps it: likes.md, point 7. Make the ones for which `Slow(window)` is true on a worker. |
| The look | The paper windows: `Art/PANELS.md`. |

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
- `Saved/player.dat` keeps the name, choices and tickets of the player.
- Not there yet: what a guest has asked is not drawn until the host has done it (`together.Hoped()`), and the pictures and sounds of add-ons from a host (`together.files`), because the game does not load those of any add-on yet.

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

`Languages` and `AddOns` from the `Shelf`: windows.md and [add-ons.md](add-ons.md). For every text: `Written(style, text)` first, `Language::Say` after it. An answer that the player typed is never translated.

**Check:** a language chosen in the menu is still there after a restart.

## In every group

- Commands for the company and player of the `Ask`: now both are fixed at 1. That is right until group 6.
- Compare `stamp`: draw a window again only when it changed.
- When a window is wrong and the text of the button is right, the fault is in `Ui`: write the window, its `Ask` and the button to the coordinator, and I repair it.
