# Windows

`Ui` is a small library in C++ without Unreal. For each window it says what to show and what each click does. The game draws it and passes on the clicks. It needs only `Sim`. The form is `Ui/include/rvui/sheet.h`.

Which part to connect first, with what to check: [connect.md](connect.md).

## For the game

1. Keep one `rvui::Ask` for each open window. It says which window, about what, and how the player looks at it: page, sorting, filter, chosen rows.
2. `Sheet sheet = rvui::Make(world, ask)`, on a world between two steps, some times in a second and right after a click. Fill in `ask.eye` first, and take over `sheet.from` afterwards. Draw again only when `sheet.stamp` has changed. For windows where `Slow(window)` is true: on a worker.
3. Draw the parts below each other: `Text`, `Facts`, `Buttons`, `Table`, `Strip` (wagons of trains), `Graph`. One function for each kind of part draws every window.
4. A click on a button, a cell, a row or the title of a column gives an `Act`. In this order: call `run` when there is one (it gives what went wrong, or nothing; only the windows for playing together have it), send `commands` (stop at the first one that is refused, unless `each`), tell `done` or the message, `ask = *go`, move the camera to `look`, `close`. With `with_new`, send what it gives for the id of the last result right after the commands. With `about_new` the id of the last result goes into `go->about` first.
5. A button with `input.need` other than `Nothing` asks for something first: a text, a number, a choice from `options`, yes or no, a click on the map, a vehicle or a station, or an area on the map (`Need::Area`: corners in `given.area`). Then its act is `button.then(given)`.
6. A button that is not `enabled` has the reason in `why`. Icons are names of `art::Icon`: make a table from `NameOf` once. An empty name is no icon. A cell with `rgb` of 0 or more begins with a square of that colour (0xRRGGBB), for legends.
7. In a `Table`, `from`, `rows.size()` and `total` are for the scroll bar. The wheel changes `ask.from`. `ask.count` is how many rows fit.
8. In a `Strip`, cells with `gap` are places between two wagons. They only do something when wagons are chosen. Dragging: a press on a wagon that is not chosen is a click on it, and letting go above a gap is a click on that gap in the sheet made after that.

Write `rvui::` before the names, and no `using namespace rvui`: the rules have other things called `Ask`, `Row`, `Part` and `Kind`. Each `.cpp` in `Ui/src` needs a wrapper in the game.

## For who makes a window

- Numbers of windows: 1 to 99 vehicles, 100 to 199 maps thread, 200 to 299 models thread, 300 to 316 tools to build with. Never change a number.
- A header of your own in `Ui/include/rvui`, one `.cpp` for each group in `Ui/src`, a list of `Maker` like `VehicleWindows()`, and one line in `windows.cpp`.
- A window only reads the world. Everything that the player chooses is in `Ask`; a click that changes the view gives a new `Ask`, not a command.
- A button is never enabled when its command would surely be refused. Give the reason with `Grey(button, why)`.
- Say in `tip` what a button does, in words for a player.
- Tests: `#include "look.h"`, stand inside `namespace rvui`. `Busy(years)` gives a world where the computer has built lines; its companies are the players. `Wrong(sheet, ask)` checks the form, `Show(sheet)` prints the window, `Keep(sheet, name)` writes it as JSON into the folder `RV_JSON`. With `RV_WORLD=/tmp/world` the world is made only once.
- Build: `cmake -S riverfold-ue5/Ui -B build && cmake --build build -j4`. With `-DRVUI_ICONS=.../icon.h` the names of the icons are checked too.

## The windows

| Window | Ask | What |
|---|---|---|
| `Tools` 300 to `Demolish` 316 | | Tools to build with: [tools.md](tools.md). |
| `Music` 317 | `taste` | The small music player: [atmosphere.md](atmosphere.md), "The player". |
| `Fleet` 1 | `kind`, `filter`: state, cargo, group, station | Vehicles of one kind or all. Sort, search, filter, choose. Start, stop, service, to a depot, into a group, sell, one list of orders for all chosen. State 7: waits for more than a minute. Slow in a large game. |
| `Vehicle` 2 | `kind`, `about` | What it does and why, all commands, name, refit, copy, "Five more" with the same orders (then "Start all" in the depot that opens), sell, own service interval, a platform for its line, solve a jam, load, facts. |
| `Shed` 3 | `kind`, `about` | A depot, shipyard or hangar. For trains a `Strip`: click on wagons, also of several trains, and then on a gap, or on "New train", "Turn round", "Refit" or "Sell". `about` 0: the list of all of them. |
| `Shop` 4 | `kind`, `about` the depot, `other` a train | What can be bought here, with facts, and why something can't. A train is put together from pieces and bought at once. |
| `Groups` 5 | `kind` | A tree of groups: make, move into another, keep apart, name, colour, remove, start, stop, service. A click on one opens `Fleet` with it. |
| `Replace` 6 | `kind`, `filter` 0 a group | Renewal of old vehicles, some months earlier or later, only old ones, money to keep, service interval, and which model comes in the place of which. |
| `Times` 7 | `kind`, `about` a vehicle | Timetable of its orders, measuring, distances between the vehicles of a line, and who is late. |
| `Models` 8 | `kind` | Offers of makers, own names for models, and hiding them. |
| `Houses` 339 | tool | Only in Creative: a building of a chosen kind beside a street. See tools.md. |
| `Speeds` 340 | | For makers: how long each part of the game takes. See makers.md. |
| `Orders` 9 | `kind`, `about` a vehicle, `other` | Its orders. `other`: one more than the place of the chosen order, or 0. See "Orders" below. |
| `Map` | `tab`, `filter` | Buttons and legend beside the map: see map-window.md. |
| `Towns` | | All towns. Sort, search, filter. Found a town: size, pattern of the streets, then a click on the map. |
| `Town` | `about` | Pages: people and growth with the reason, the council with its favours, history. Rename and remove (Creative), freeze. |
| `Building` | `AboutBuilding(ask, building)` | Why it stands there (`WhyOf`), its plot (floors, garden, turn), protect. The game opens it with a click on a house. |
| `Districts` | `about`: a town, or 0 | Draw an area (`Need::Area`) for homes, shops, offices, a park... |
| `District` | `about` | Change it: wish, height, how tight, kind of street, freeze, corners, remove. |
| `Industries` | | All industries. Sort, search, filter by state and cargo. |
| `Industry` | `about` | What it needs and makes, stores, history, who comes. |
| `NewIndustry` | | Every kind with its price: build it at a click on the map, or search for a mine. |
| `News` | `tab`, `filter` | The list of the past, and which news opens the newspaper. After each click give `WishOf(ask, group)` to `NewsDesk::choice`, and keep the filter between games. |
| `Waypoint` | `kind`, `about`: its number, 0 for the list | Waypoints, buoys and points for aircraft: name, take away, and who goes by. |
| `Chain` | `about`: cargo + 1 | One cargo: who makes it of what, who takes it and makes what of it. A click on cargo in `Industry` opens it. |
| `Stations` | `filter`: which, cargo, kind of stop | Own stations, others, a poor rating, what each earned last year. Who may stop at one's own ones. |
| `Station` | `about`, `tab`: cargo + 1 | What waits and where to, the rating with its reasons and history, lines with their times. Rename, move the name, another look, serve one industry, close an airport. `filter` 0: goals or origins. |
| `Play`, `Players`, `Chat`, `HouseRules` | | Only from `rvui::Together::Make`: see together.md. `Players` also shows who did what in the own company. |
| `Company` | `about`, `tab` | `about` 0: the own company, with name, manager, headquarters, loan and colours of every kind of vehicle. Another one: share tracks and stations, give money, buy it. Tabs: `CompanyTab`. |
| `FaceMaker` | `filter` | Ten parts of the face with arrows, by chance, keep. Nothing is sent before Keep. |
| `Books` | `about`, `other`, `filter` 0 | Income and costs of three years. A click on a row shows what it came from: each vehicle, station, town. |
| `Subsidies` | | Open and won ones. A click on a place goes there. |
| `Graphs` | `tab`, `about`, `picked` | Income, profit, carried, performance, worth, and the prices of cargo. `picked` holds the lines that are hidden. |
| `League` | | All companies, the best first. |
| `Final` | | The result after the last year, or when the company is bankrupt. |
| `Settings` 207 | `tab`: `SettingsTab`, `taste`, `find`, `filter` 0 | All settings with search, only the changed ones, and easy, normal or hard. The first tab is of the player: music, sounds, songs, light or dark. |
| `Here` 208 | `HereAt(ask, p)` | One place on the land: facts, what a station there reaches, remove. |
| `Story` 209 | | Goals, scores and pages of the scenario. |
| `History` 224 | `about` a year, or 0 for the first page | The history book of `company`. |
| `Medals` 225 | | The achievements of the player ([medals.md](medals.md)). |
| `Credits` 226 | `tab` 0 to 3 | Who made what comes from others, each with licence and source, and the text that the player agreed to. Only from a `Shelf`. |
| `Page` 210 | `about` a page, 0: the first that waits | One page of the story, with a picture and answers. |
| `Scripts` 211 | `other` one of them | Stories and rivals that players wrote: load, stop, notes and faults. |
| `Rivals` 212 | | Companies of the computer, what they do now, and their settings. |
| `Scenario` 213 | `tab`: `ScenarioTab`, `filter` in Begin | The editor: story, goals, pages, and the start. |
| `GoalMaker` 214, `PageMaker` 215 | `about` | One goal or one page in the editor. |
| `AddOns` 216 | `picked`, `filter` | In a game: which are used, and what they changed. In the main menu: choose, sort, options, lists. |
| `Languages` 217 | `about`: 0 English, or one more than its place in the list | Only from a `Shelf`. |
| `Creative` 218 | `about` an industry | Money, year, disasters, production, new rivers, painted ground, more towns and industries. |
| `View` 219, `Photo` 220, `SeeThrough` 221 | see `camera.h` | An extra view, taking pictures, and what is see-through or hidden. See `cameras.md`. |
| `Finds` 223 | `tab`: 0 all, or one more than a `FindKind`; `picked`: the one that is looked at | Add-ons, scenarios, land, music and stories from the web. Only from `Finds::Make`. See [finds.md](finds.md). |

### Vehicles

Sources: `sheet.cpp`, `windows.cpp`, `vehicles.cpp`, `garage.cpp`, `fleet.cpp`, `vehicle.cpp`, `shed.cpp`, `groups.cpp`, `times.cpp`.

Good widths, in units of a screen that is 1080 high: Fleet and Groups 900, Shed 860, the others 720. A text that does not fit in its cell must be cut with "…", never drawn over the next one.

Where a click on something in the picture must open a window: a vehicle opens `Vehicle`, a depot `Shed`, and "all vehicles that stop here" in the window of a station `Fleet` with the station in `filter` 3. When the news has `VehicleOffer` for this company, its button opens `Models`.

Tests: `ui_vehicles_press` clicks 6,000 times on whatever can be clicked, in worlds with trains, road vehicles, ships and aircraft (`ui_vehicles_ships`, `ui_vehicles_aircraft`), and looks whether the rules allow what the button promised. Only what cannot be known before trying may be refused: no way to a depot, no room to turn, a name that is used.

**Lists.** 14 ways to sort; the last column shows what is sorted by. Filters for state, cargo, group, station, depot, waypoint and those with shared orders. "By orders" gives one row for each list of orders. `Ask::other` shows another company, only to look at. What was chosen goes into a new group with one click: `Act::with_new` means that the commands behind the first get its number.

**One vehicle** has pages: the vehicle, its wagons, its cargo. "Picture" and "Its goal" move the camera.

**Depot.** Copy by clicking on a vehicle in the land or from a list, renew all (`RenewNow`), sell all, and who comes here for service.

**Groups.** A row for those in no group, profit for each and how full they are, add those that share orders, take all out. **Renewal** has engines and wagons apart, a choice of track, and two models beside each other.

**Timetable.** Measure everything or only the rides, the same time for all, highest speed for each order, when it is expected (`Dispatch::Expected`), and which one leaves first. "Spare" is how much more time a way has than it usually takes (`Service::ride`): without any, who is late once stays late.

Dragging vehicles into a group, orders in their list and wagons in a depot, and all keys: see Docs/keys.md.

### Orders

The window `Orders` replaces the one that the game drew itself. What that one had and where it is now:

- Name, status and what is wrong: at the top. Start, stop, follow, turn round, pass a signal, to a depot, copy, sell: in the window `Vehicle`, one step back.
- "Add stops" opens the tool `AddOrders` (318, see Docs/tools.md): click on stations, waypoints, buoys and depots one after another. Also from a list by name.
- The number of an order that made the vehicle go there: the first button in its row. Then up, down, show on the map, and remove.
- A click on a row chooses that order. Below the table stands what it does: loading, unloading, passing without stopping, a certain platform, where a train stands and how it leaves, stops on the way, even distances, the highest speed, another cargo in a depot or at a station, also whatever waits there; and for a question what it looks at, the value, and where to go on.
- New orders come after the chosen one, or at the end. Questions keep pointing at the same order when others move or go away.
- Copy and share: `Need::Vehicle` with options. Let the player click on a vehicle of kind `number`, or choose from the options. `Given::id` is the vehicle in both cases (`Given::number` works too for an option).

While the window is open, draw `Route(world, ask)` of tools.h: lines from stop to stop and a sign with its number at each.

An `Act` can have `with_new`: when all commands went well, call it with the id of the last result and send what it gives. The tool uses it for a new point in the air.

`Order::refit` at a station is offered as soon as the rules carry it out: `REFIT_AT_STATIONS` in orders.cpp.

### The own company

- Files: `Ui/include/rvui/company.h`, `Ui/src/{company,books,compare,subsidies,firm}.cpp`. Each needs a wrapper. `firm.h` is only for them.
- Good widths, in units of a screen that is 1080 high: Company and Colours 660, FaceMaker 560, Books 760, Subsidies and Graphs 860, League and Final 700.
- A cell with a `face` is a portrait. In `Facts` draw it large at the left, with the other rows beside it. In a table: small, before the text. Draw a face once for each `parts` and `colours`, on a worker, and keep it.
- `Line::picked` is the line to draw thicker and on top, the others paler. `Line::colour` is a number of `art::PaintOf` for lines that belong to no company.
- Open `Books` at New Year (`NewsKind::YearEnds`, a setting of the player), and `Final` at `NewsKind::Final` and `NewsKind::GameOver`. After `GameOver` the game adds its own button to load a game.
- The best results of all games belong to no world. When `Final` opens, the game adds `BestOf(world, company)` to a file of its own, and puts `BestList(all, now)` into `sheet.parts`. The window `Scores` (222) shows the same list at any time. It comes from the shelf (`Shelf::best`), with a button in the main menu and one in `League`.
- **The history book** (`annals.cpp`, `Part::Kind::Book`). `Economy::history` keeps for each company the news that belongs in a book (`ForBook`), and what it reaches for the first time (`Reach`, `NewsKind::Milestone`, `Feat`). A page for each year, with its numbers, at most eleven events and a photo of the first place among them, seen as it is now: `Part::faded` makes it brown until 1929 and grey until 1985, as the newspaper does. On a narrow window one page stands under the other. Companies that were bought or went bankrupt keep their book until another company gets their number.
- `Settled` and `FACE_CHOICES` are the same as in `Art/include/rvart/face.h`. A test compares them.
- The headquarters stands with a `turn` of 0 when it is placed from this window. A tool of the game that turns it can send `PlaceHead` itself.

### The game itself

- Files: `Ui/include/rvui/game.h`, `Ui/src/{settings,here,story,scenario,rivals,addons}.cpp`, each with a wrapper. `knobs.h` is only for them.
- Good widths: Settings and Creative 860, AddOns, PageMaker and Rivals 760, the others 700.
- Orders, mouse, money, units, dates and places of windows: [likes.md](likes.md).
- To begin a lesson (351, [lessons.md](lessons.md)) or a scenario (352, [scenarios.md](scenarios.md)): from `GameLoop::Make`, as the saved games.
- The help, and the question mark in the titles: [help.md](help.md). A new window gets its page in `TopicOf`.
- **Taste** is what the player likes: volume of music and of each `rv::SoundGroup`, songs, light or dark. The game keeps it in its own settings, never in a saved game. Set `ask.taste` before each `Make` of `Settings`, with `song` from `Jukebox::Now`. When an act has a `taste`, keep it and use it at once, also while a slider moves. `next_song` is `Jukebox::Skip()`. Light paper is the standard (Joris, 2026-12-29). A volume of 10 is `MusicWish::volume` 1, and `own` goes to `MusicWish::own`.
- `ask.host` is false for guests in multiplayer (`Together::Make` does this). Then all that only the host may do is grey, with the reason.
- `Need::File`: let the player choose a file, `txt` or `png`, and give all its bytes in `Given::text`.
- `Act::keep`: write a file for the player after the commands. `AddOnList`: `text` is the file, and it goes into `Shelf::presets` as well. `Scenario`: save the world with `Pack` among the scenarios, under `name`.
- A cell with `picture` is the picture of a page: `Tale().pages.at(cell.key).picture`, a PNG. Draw it above the text, as wide as the window.
- **Clicks of a guest** (`later.h`). Between a click of a guest and the answer of the host the windows show the world of before. A second click in that moment must not be carried out as it stands: `SetOrders` holds the whole list, so a stop would take the place of the one before it, and wagons are named by their place. So while a command is under way the game keeps `WhereIs(sheet, button, act)`, and when the answer has come it carries out `Again(Make(world, ask), on, given)`. When the answer is no, it forgets what waited. The tool Add stops keeps the places on the land instead. Drawing lines, stations and depots does not wait: those commands only hold places. `Act::calm`: don't tell the message of a result that went well, because the player goes on with the next one (Add stops: "There is only one stop."). At most sixteen clicks wait, and a further one gets a sentence. When the guest joins, leaves or loses the line (`URvEvening::Visit`), everything that waits is forgotten: the numbers of the commands begin again in the next game.
- Look at `Tale().careers` of the own company some times in a second: when `open` is not empty, open `Page` with `about` 0. A multiplayer guest gets the same.
- A click with the "What is here" tool opens `Make(world, HereAt(ask, p))`.
- After "Begin" with "Empty land" there are no companies: ask the player to found one, as in a new game.
- **A new game** (334, `rvui/start.h`): a map of the land with the names of its towns, "Another world", a world by its number, and five pages of choices. It needs a `Shelf` and no world. The first page has what matters most: ten ready-made lands (`Lands()`, one click sets all of the land and the names, never the size or the rules), seven choices that turn, the climate, the names, the prices. The other four pages have every choice.
- **A world as a text** (buttons 8 and 9, `TextOfWorld`, `ReadWorld`): "Share" puts about 70 letters on the clipboard, and "From a friend" makes the same land from them. The text holds the version of the saves, all of `MapChoices` and a sum, so a wrong letter is noticed. Not the rules, and not a picture or a list of towns.
- **Side by side** (`Part::side`): in a window of 860 units or more the parts for the left and the right stand beside each other. In a smaller one they stand below each other.
- **Pictures in a window** (`Part::image`): a `View` shows one, with names on it (`Part::marks`, which are not translated). `Buttons` take one piece each of a wide one (`Element::piece` of `pieces`). In Unreal both are `DrawImage`, which keeps three.
- **From a picture of heights** (button 6 of that window, `rvui/heights.h`): a PNG in which light is high. Any PNG of 16 to 8,192 points on a side works, except an interlaced one; real places can be found as such pictures. `ReadHeights` trusts nothing in the file, keeps at most 1,024 points (the picture goes into each saved game), stretches it from the darkest to the lightest, makes slopes again of a picture with only 256 greys, and takes a large black part as the sea. The map gets the shape of the picture. The player then chooses the highest place, the water, and which side is north. The rules had this land already: `MapChoices::picture`.
- **Real towns** (button 8, only with a picture): a text with a town on each line, `Utrecht, 48, 41, 360000`: name, percent from the left and from the top of the picture, people. A line `size, 4096, 2048` with the size of the picture makes the places points of it. The towns stay at their places when the map gets another size or the picture is turned, and the window names those that stand in water. `UseTowns` in `rvui/heights.h`.
- **A file** (`Need::File`, `rvui/files.h`): the player puts it in the folder `Files` beside the game and picks it by its name, the newest first. READY means "Open the folder".
- **The inspector for makers** (338, `rvui/makers.h`) and the console: [makers.md](makers.md). `Act::copy` is text for the clipboard. `Sheet::is`: the window found what it is about, so put this in the place of your `Ask`.
- **Reports** (335): [reports.md](reports.md).
- **Small things that come by themselves** (`rvui/notes.h`, each function only reads the world): `Filling` for the percentages above vehicles at a stop, `Adviser` and the window `Advice` (336), `BooksOf` for the books of the last whole year, `RefusedBy` for the company behind a refusal (its face stands beside the message), and `PressOf` for the picture on a page of the newspaper.
- **In the main menu** there is no world: keep a `Shelf` and use `Make(shelf, ask)` for `Settings`, `AddOns` and `Languages`, and `Do(shelf, command)` in the place of `World::Do`. A new game begins with `shelf.settings`, `shelf.towns` and `ChosenOf(shelf, ask)` for `UseAddOns`. Keep `PresetOf(shelf, ask, "")` as the choice of the last time.
- `Languages` needs the shelf in a game too. The game keeps the choice, `ask.about`, with the taste.

## Choosing in the world

With nothing in the hand, the mouse chooses in the world itself. `Ui/include/rvui/select.h` answers what lies under a place, what it is called and which window it opens; `RvSelect.cpp` finds vehicles on the screen, because the picture runs a little behind the rules.

- What a click would open gets a soft line around it: warm for your own, cool for those of others. When the mouse rests, its name and one or two facts stand beside it. "Outline below the mouse" in Your choices turns this off.
- A click opens its window. It works when the button comes up, so that pulling can mean a box.
- Two clicks quickly after each other: the camera follows a vehicle, or flies to the station, the industry or the house.
- Pull a box: the vehicles in it stand chosen in the list of vehicles, ready for all that several can do at once. Only your own, and none that wait in a depot. With one in the box, its own window opens.
- Ctrl and a click add one vehicle to that list or take it out. Ctrl and a box add all in it.
- What is glass now cannot be chosen.

## Colours on the land

The window "See through" (`SeeThrough` 221) also has colours that lie on the land itself, under roads and houses: `Taste::wash`, one at a time or none. The legend in the window tells what each colour means. `Ui/include/rvui/wash.h` works out the colours for one square, on any thread; `RvWash.cpp` lays them on the land near the camera with the material `M_Wash`. They change while the player builds, and cost nothing when none is chosen.

While a road is drawn, the row "Connects" names the towns that can reach each other because of it and could not before, with a sign at the largest of them. For a track it counts stations of the company. No row: nothing changes.

"Room for airports" shows how large an airport the towns accept with its middle at a place, by the noise they already hear, or by their number when the game counts airports. Which way the airport is turned matters a little too, so near a limit the colour is a guess, and the picture that follows the mouse has the last word. "Room for ships" shows which class of ship fits: how deep the water is, and how much room each bridge leaves above it. Bridges are drawn stronger. How wide the water is, is not in it.

"Profit" shows your lines, like the view with that name on the map: see [survey.md](survey.md).

"Lines of height" are 5 m apart near by and up to 40 m from far away; each fifth is thicker. "Where you may drive" shows roads and tracks that are joined to a depot of yours, those that are open to you but not joined, and tracks of others that are closed to your trains. It does not look at signals, one-way roads or wires: for one vehicle that finds no way, its own window says why.

## For who is colour-blind

`Taste::clear`, the switch "Colour-blind mode" in the settings, off at first. `ClearAt(colour, x, y)` of `wash.h` turns a colour of a legend into one that can be told apart with each of the three common kinds of colour blindness, and lays a pattern over it: nothing for good, more lines for worse. The map (`MapWindow`), the colours on the land (`MakeWash`), the spots in legends (`PageLook::clear`, and `RvMap.cpp` for its own list) and the spot of a vehicle's year all go through it, so they always look alike. The table `CLEAR` in `wash.cpp` names every colour; a legend with a new colour needs a row there. `ui_wash` measures each pair of a legend as somebody with each kind sees it, and fails below 15.

Without the switch, for everybody:

- The map says in words what the colour below the mouse means: `MapHit::means`.
- What can't be built has pale crosses on its red (`AddRibbon` in `RvLines.cpp`), what is too dear has stripes.
- The plate of a light signal has a shape for each kind: see [TRACKSIDE.md](../Art/TRACKSIDE.md).
- Colours of groups have names.

Not done: the colours of companies. Rivals take colours that differ, and the map, lists and tips name the company, but two of the sixteen can look alike (Brick and Chestnut, Harbour and Iris).

Guidelines: [Xbox 103](https://learn.microsoft.com/en-gb/gaming/accessibility/xbox-accessibility-guidelines/103), and [Game accessibility guidelines](https://gameaccessibilityguidelines.com/ensure-no-essential-information-is-conveyed-by-a-fixed-colour-alone/). The simulation is that of [Machado and others, 2009](https://www.inf.ufrgs.br/~oliveira/pubs_files/CVD_Simulation/CVD_Simulation.html).

## One window follows

What a click asks for takes the place of the window that is there, so that the land stays in sight. `Ui/include/rvui/follow.h` decides it, `ARvPlayer::OpenUi` does it, and the test `ui_likes_frames` and the whole lines of `ui_trial_*` click through the same rules.

- The arrow in a title goes back step by step (`Trail`), to the same page and the same place in a list. Without steps it goes to `Sheet::back`.
- A pinned window keeps its place: what is clicked in it opens beside it.
- Beside each other stand the list of vehicles and the groups, and a depot and its shop, because vehicles are pulled from one into the other (`Partners`). Cameras, the chat, help, advice and the music player stand on their own (`Stands`). A new window that is used together with others needs a line there.
- What opens by itself, such as the books at New Year, never takes the place of what the player reads: `OpenUi(ask, -3)`.
- In the main menu there is one window for everything, in the middle.
- The newspaper stands at the right, or as near to it as no window is (`Beside` in `frames.h`). Without room it lies behind the windows.
- The window that follows has one place of its own, whatever it shows, and each sort of window its own size: `Frames`.

## Pages in one window

What belongs together is one window with a strip of icons at its left side (`Sheet::pages`, filled by `PagesOf` in `follow.cpp`): places (towns, industries, stations, waypoints), the company (books, graphs, subsidies, all companies, history book, achievements), one vehicle (its orders and timetable), the game (settings, keys, language, high scores, credits), and the windows of the main menu.

- A click on a page opens it in the same place, also when the window is pinned (`Hit::What::Page`), and is no step for the arrow.
- One town or industry lights the page with the list of its kind. A rival has only the pages that are open to others, and no pages for its vehicles. Who has no company, and only watches, has all companies, graphs and subsidies: the button at the top opens "All companies" then.
- The tip of a page also names its key.
- **A new window** that belongs to one of them gets a line in `PagesOf`, and one in `TopOf`, which says what button at the top of the screen is lit.
- At the top of the screen are eight buttons: map, vehicles, places, company, news, what is here, game, help. Everything else opens from these, and the keys stay as they were. `ui_reach` proves that each window can still be reached with buttons.
- The window `Game` (227) took the place of the last panel that the game drew itself. Its buttons for saving, a new game and the main menu are an `Act::start_at`: a `Start`, done by `ARvPlayer::PressSheet`.

## Windows that stay

- Two clicks on a title roll a window up until only its title is left. Two more open it again. While it is rolled up nothing in it is worked out for the screen, and its corner does not change its size.
- The pin in the title is faint until it is used. "Close all windows", Escape and a full screen of windows leave a pinned one alone. Its cross still closes it.
- `PageLook::rolled`, `pins` and `pinned` in `page.h`; `Hit::What::Pin` is the click. Windows over the menu and the panels of tools have no pin.

## How a line does

In the orders of a train, road vehicle or ship, "How this line does" tells how long a round takes and how long it would take with a free way, what the line can carry in a month, and what it earned this year and last. The tip has each leg. With advice, when the rules know something better.

## The same news many times

`rv::OneFor(kind, count)` gives one sentence for many messages of one kind, such as "12 vehicles are getting old". The line at the lower edge uses it for what waits there. In the window of the news three or more of one kind in one month are one line, and a click shows each of them. Who searches always sees each one. Accidents, disasters and all about companies always stand alone.

## Pictures without the game

`RV_JSON=folder` lets the tests write each window. `python Art/tools/windows.py path/to/rvart_panels folder/company.json picture.png 660` draws it in the style of the game, and `evening` as a last word in the dark one. It knows all kinds of parts. `RV_YEARS=9` gives the companies a longer past.
