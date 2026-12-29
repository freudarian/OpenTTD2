# Windows

`Ui` is a small library in C++ without Unreal. For each window it says what to show and what each click does. The game draws it and passes on the clicks. It needs only `Sim`. The form is `Ui/include/rvui/sheet.h`.

## For the game

1. Keep one `rvui::Ask` for each open window. It says which window, about what, and how the player looks at it: page, sorting, filter, chosen rows.
2. `Sheet sheet = rvui::Make(world, ask)`, on a world between two steps, some times in a second and right after a click. Fill in `ask.eye` first, and take over `sheet.from` afterwards. Draw again only when `sheet.stamp` has changed. For windows where `Slow(window)` is true: on a worker.
3. Draw the parts below each other: `Text`, `Facts`, `Buttons`, `Table`, `Strip` (wagons of trains), `Graph`. One function for each kind of part draws every window.
4. A click on a button, a cell, a row or the title of a column gives an `Act`. In this order: send `commands` (stop at the first one that is refused, unless `each`), tell `done` or the message, `ask = *go`, move the camera to `look`, `close`. With `about_new` the id of the last result goes into `go->about` first.
5. A button with `input.need` other than `Nothing` asks for something first: a text, a number, a choice from `options`, yes or no, or a click on the map, a vehicle or a station. Then its act is `button.then(given)`.
6. A button that is not `enabled` has the reason in `why`. Icons are names of `art::Icon`: make a table from `NameOf` once. An empty name is no icon.
7. In a `Table`, `from`, `rows.size()` and `total` are for the scroll bar. The wheel changes `ask.from`. `ask.count` is how many rows fit.
8. In a `Strip`, cells with `gap` are places between two wagons. They only do something when wagons are chosen. Dragging: a press on a wagon that is not chosen is a click on it, and letting go above a gap is a click on that gap in the sheet made after that.

Write `rvui::` before the names, and no `using namespace rvui`: the rules have other things called `Ask`, `Row`, `Part` and `Kind`. Each `.cpp` in `Ui/src` needs a wrapper in the game.

## For who makes a window

- Numbers of windows: 1 to 99 vehicles, 100 to 199 maps thread, 200 to 299 models thread. Never change a number.
- A header of your own in `Ui/include/rvui`, one `.cpp` for each group in `Ui/src`, a list of `Maker` like `VehicleWindows()`, and one line in `windows.cpp`.
- A window only reads the world. Everything that the player chooses is in `Ask`; a click that changes the view gives a new `Ask`, not a command.
- A button is never enabled when its command would surely be refused. Give the reason with `Grey(button, why)`.
- Say in `tip` what a button does, in words for a player.
- Tests: `#include "look.h"`, stand inside `namespace rvui`. `Busy(years)` gives a world where the computer has built lines; its companies are the players. `Wrong(sheet, ask)` checks the form, `Show(sheet)` prints the window, `Keep(sheet, name)` writes it as JSON into the folder `RV_JSON`. With `RV_WORLD=/tmp/world` the world is made only once.
- Build: `cmake -S riverfold-ue5/Ui -B build && cmake --build build -j4`. With `-DRVUI_ICONS=.../icon.h` the names of the icons are checked too.

## The windows

| Window | Ask | What |
|---|---|---|
| `Fleet` | `kind` | List of vehicles. Sort, search, filter by state, cargo, group and station. Start, stop, service, into a group. |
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
