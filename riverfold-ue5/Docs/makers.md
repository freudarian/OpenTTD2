# Tools for makers

For people who write stories, rivals or add-ons, and for whoever looks for a fault: a console and an inspector. Both only look. No command except `server` changes the world, a saved game or the fingerprint of a game with others (test `ui_makers`: the digest before and after is the same).

**One switch.** "Tools for makers" in "Your choices", off by default (`Taste::makers`). While it is off, neither key does anything and nothing is collected. A report of a game that stopped says once in a minute that the switch was on.

## The inspector

`Ui/include/rvui/makers.h`, `Ui/src/inspect.cpp`, window 338. Ctrl+I opens it for what lies under the mouse, and the usual windows of vehicles, stations, towns and so on get a button "Inspect".

- It shows what the rules know of one thing: its number, its model and the add-on that brought it, its state, and what it belongs to. Every link opens the inspector of that other thing.
- 24 kinds: land, trains and their wagons, road vehicles, ships, aircraft, stations, places in a depot, platforms, lines, signals, depots, waypoints, yards, points of roads, shipyards, buoys, points in the air, industries, houses, towns, objects, walls and companies.
- "Another" chooses a thing on the land, "Its window" opens the usual window, "Copy as text" puts all rows on the clipboard (`Act::copy`).
- A window that was asked for a place answers with what it found there in `Sheet::is`. The game puts that in the place of its `Ask`, so a train that drives away stays in the window.

## How long everything takes

`Ui/include/rvui/pace.h`, window 340. The button "Speed" in the empty inspector or `speed` in the console opens it.

- It tells what the last 240 pictures took, which of the three that work at the same time decides the speed (the game, preparing to draw, the graphics card), and how much each part of the game needed: usually, at the longest, and in the slowest picture. That last column tells why the game stood still for a moment.
- A step of the rules and the copies for the picture happen beside the picture. They only hold it up when a step is not ready in time.
- Nothing is measured while the switch is off. "Copy as text" is good for a report.
- A new part: one name in `rvui::Cost`, one line in `ABOUT` of `pace.cpp`, and `const FRvSpend Spend(rvui::Cost::X);` around the work. With `true` behind it for what does not happen once in each picture.
- For tests before a version, `-RvTest` and `-RvCosts` stay the better way: they fly the same way each time.

## The console

`Ui/include/rvui/console.h`, `Ui/src/console.cpp`; in Unreal `RvMakers.cpp`. The key left of the 1 opens a panel over the upper part of the screen; the same key, Escape or `close` closes it. The game goes on behind it. The key can be changed in the window of the keys.

- It shows what the game tells: messages, refusals, loading, the chat, and what stories and rivals noted. It listens from the moment the switch is on, so it also has what came before it was opened: the last 2000 lines.
- Tab finishes a word, the arrows bring back earlier lines, Page Up, Page Down and the wheel go through what was told, Ctrl+V pastes.
- `help` tells all commands: help, version, addons, describe, day, map, settings, companies, players, find, go, inspect, picture, notes, speed, log, clear, close. A name with spaces stands between " and ".
- `server` looks after a server that you play on, when its owner allows that: [server.md](server.md), "From inside the game". It is the only word that goes to another computer. After `server password` the next line is not shown and not kept.
- `log on` also writes everything to `Saved/Console.txt`, on this computer only. The chat is in it. At 20 MB it stops.

A new command: one line in `Commands()` and its part in `Console::Run`. It may read the world and give an `Act` for the window, never a `Command` for the rules.

**The console of the engine** only exists in builds for development. Its key was the same one, so it now has F11 (`Game/Config/DefaultInput.ini`).

**A keyboard where that key waits for the next letter** (such as US International): the first letter after opening gets a tilde on it. Take it back with Backspace, or choose another key.
