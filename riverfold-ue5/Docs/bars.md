# The build bars

One row of icons for each kind of transport: railway, roads, trams, water, air, and land. It stands above the buttons at the bottom of the screen (`Sheet::row`, `Writer::Icons` in page.cpp), and goes on a second line when the screen is narrow. Its title says what the icon below the mouse is, and otherwise what is in the hand. A bar stays open while the player builds. Each button takes a tool, and the tool has a small window with a picture for each choice. `rvui/bars.h`, `Ui/src/{bars,place,draw}.cpp`. How the original does it: project file `riverfold-rules/19-building-menus.md`.

**Tried:** with GCC and Clang, in worlds with companies at work (`Ui/tests/bars.cpp`). **Not tried:** in Unreal.

## For the game

```cpp
Bench bench;                                   // Keep it as long as the game runs.
bench.Open(world, me, Window::RailBar);        // A button of the main bar: see Bars(). Again: closed.
if (bench.bar.window != Window::None) draw(Make(world, bench.bar));   // Set bench.bar.taste with bench.Remember(taste).
if (bench.hand) draw(Make(world, bench.hand->ask));                   // The small window, at the right side of the screen.
if (!bench.Click(world, act, in_bar)) DoUi(act);                      // in_bar: the click was in the bar, not in the small window.
```

Each frame with something in the hand:

```cpp
Reply r = Use(world, *bench.hand, mouse);
bench.hand = r.hand;
if (!r.act.commands.empty()) { bool ok = all commands were done; bench.Built(world, ok); }   // Do them in order, and stop at the first that is refused.
Thought t = Think(world, *bench.hand);         // When t.key is another one than before: Preview p = t.work(land), on any thread.
```

- `Preview::Panel()` goes beside the mouse: what, the price, the sizes, what a station would bring and take, and the reason in red. `marks` are what to draw over the land. `after` and `edges` are the new road or track itself: the game lays it on the land as a ribbon as wide as it will be, blue on bridges and purple in tunnels (`ARvWorld::WantFresh`), and leaves the mark of that line out.
- **Ctrl + the wheel:** `Wheel(*bench.hand, steps)`. It turns a depot, station, dock or airport by 15 degrees, puts a stop or signal on the other side, or changes the size of a brush. Without Ctrl the wheel is for the camera.
- **Keys:** `bench.Key(world, me, deed)` before all else, and `bench.Scopes()` for `Keyboard::Step`. A key does what the button with that key does (`Button::key`, to be written small in its corner). `Higher` and `Deeper` are 1 m for each call: call them some times in a second while the key is down.
- **Right button or Escape:** `bench.Cancel()`: first the line that was begun, then the tool, then the bar.
- **`Button::picture`:** the name of a picture (`rvart/choice.h`, `Art/pictures/choices`, see Art/CHOICES.md). Draw it large with the text below it, and the badge if there is one.
- **The main bar:** a button for each entry of `Bars()` for which `BarExists`. Scenes for the pictures: `Rails`, `Ways`, `Streets`, `Water`, `Air`, `Land`.
- `Act::go` to a window that is no tool, such as Headquarters, opens beside the bar. `Click` gives false then.
- These tools can take the place of the game's own: `Draw` draws as `UseTool` does (a click for each point, pull at the first one to choose the direction, pull at the next one to aim its end). When you keep your own drawing, take the choices from the draft in the preview.

## A whole line from two clicks

**Whole line** (tracks) and **Whole road** (roads) stand in the same bars as the free way of drawing, which stays the usual one. One click where it begins, one where it ends. While the game looks for a way, nothing waits: `Think()` does it on another thread, and a click of the player always goes first.

**Build it** builds what the player saw. What others build far from the line does not matter (`Fits` in draw.cpp: only edges within 40 m count). When something was built beside it, `Hand::Line::price` remembers the click: the game looks once more and then builds, or asks again when the line became more than a twentieth dearer. A click in the land takes that back.

- **Two ways at most.** Cheap, and Flat with half of the steepest slope. The chosen one is drawn as it will be built, the other one thin and pale. From far, where the ribbon on the land would be thinner than five points, the chosen one is a thick line with a dark edge (`DrawMark`). The buttons Cheap and Flat choose, and each shows its price: `Ask::prices`, which the tool fills in. Cheap never costs more than Flat: the search looks at the flat way too, and sometimes both are the same.
- **It is not made again all the time.** When both ends stand there, a move of the mouse changes nothing, and the price is looked at again every ten seconds and after each change of the network.
- **The panel** says the price, the length, bridges, tunnels, bends and trees, and how fast a train can go.
- **Pull the line** at any place, and it goes through there. A click on such a point takes it away again.
- **Only "Build it" builds**, with one command, so Undo takes all of it back, or nothing when a part can't go, for example because a train is on it. Depots, stations, a second track and signals come after that with their own tools.
- **Where no way is found**, the line stands there up to the place where it goes wrong, with the reason, and a red line to the rest. Pull it around that place.
- Its ends join a track, road or platform that lies there, in the right direction.
- **Over own tracks** it goes on a bridge where that costs less than 400,000 more (`CROSSING_WORTH`), not within 250 m of its ends. Where it stays level, "Look out" says how many own tracks it crosses: trains wait there for each other.
- **Between two platforms** it tries three places for the first bend, because that decides which valley it finds. Before, 56 lines between short tracks cost a third more than between the same places without them, at worst six times; now 2%, for 130 to 180 ms instead of 50 to 70.
- **What the picture shows is built**: the land follows when all pieces lie there. Before, the earth of one piece could be in the way of the next, and 3 of 11 lines of a played game were refused.
- Rules: `FindLine` in `rv/route.h`. Measured: a line for about 27 of 30 pairs of towns in new worlds, in 80 to 160 ms, and for 24 of 40 places in a world full of railways of others (130 to 180 ms, at most 0.9 s). Going around each place where a piece can't be built was tried: almost no gain for two to three times the time.
- Limits: 120 pieces for one line; over that it asks for a nearer end. On an empty map of 32 km, 28 of 32 lines of 12, 16, 20 and 26 km were found, in 0.2 to 0.35 s, at most 0.5 s, with up to 89 pieces; building one took at most 0.3 s, in one step of the game. No crossing on somebody else's bridge.

## What the tools do

| Tool | What it follows by itself | Ctrl + the wheel |
|---|---|---|
| Depot for trains | The end of a track. Beside a track, a switch and a short track come with it. On open land, a piece of track, and "Look out" says that no line leads to it yet (also above a tunnel). | One of the four ways to leave the track, or the direction |
| Depot for buses, trucks, trams | The road, on the side of the mouse, or on the other when there is no room. Farther away a short road comes with it, up to 200 m. | The other side, or the direction of its own road |
| Shipyard | The shore | Nothing |
| Station | The own track (a platform beside it, or the nearest place along it that fits). Elsewhere the direction of the nearest road or track. | The other side, or 15 degrees |
| Stops | The road. On the road itself, a bay, a yard with 2 to 10 bays, or that with a building | The other side |
| Signals | The track. A click on a signal turns it. Pull for a row | The other side |
| Dock | The shore | 15 degrees |
| Airport | The direction of the nearest road or track, up to 400 m | 15 degrees |
| Tunnel | The end of a road or track, or straight up the slope. It finds the other side | Nothing |

- What comes with a depot is a second command: `Build` first, then the depot. Undo takes them back one by one.
- **Take away** is a switch on each bar: each tool then takes away what it otherwise builds, and only that.
- **After building** the tool stays in the hand, and nothing opens. The player puts the tool away and clicks on the depot. "Your choices" has a switch to put it away after each building (`Taste::keep_tool`).
- Each tool is as it was left, but always with the kind of track or road that the bar has.
- Locks, aqueducts, bridges and tunnels also come by themselves while drawing. The buttons Bridge and Tunnel are for one alone.
- The price of what comes beside a line (Beside it) is not in the price of the line: the preview says so.

## Times

A preview usually takes 0.1 to 2 ms, and at most 18 ms for a station that looks for a place along a track. Making a bar or a small window takes far less than 1 ms.

## Whole lines, only with clicks

**Low bridges.** A road or track over water where ships could go until now says "Look out: no ship fits below this bridge" with how much higher it must be, or "Ships below it: up to 9 m high". The choice "Opens for ships" takes the warning away. Found by the ship line of world 5: the road of an earlier line had closed its bay.

`rvui/trial.h` is a script that builds a whole line as a player would: it opens a bar, takes a tool, looks for a place where it works, clicks, buys a vehicle, gives it two stops, starts it, and waits until it earns money. There is one for a bus, a truck, a train (track, two stations, a signal, a depot), a tram, a ship and an aircraft. Two players carry it out:

- **Without Unreal:** `Ui/tests/trial.cpp`, tests `ui_trial_bus` and so on. `./trial all 7` plays all six in one world, `./trial train 11` one of them in another world.
- **With the real mouse:** `RvLineTest.cpp`. It moves the camera so that the place lies beside the windows, and presses what is on the screen, also a button further down in a window or a choice in a list.

```
-RvKeys -RvLines -RvTest=lines -RvMap=7 -RvSize=8 -RvYear=1960 -RvRivals=0        (-RvLines=train for one of them)
```

The report is in Saved/Tests/lines.txt, with a picture of each vehicle on its way: lines-train.png. "no such button", "covered by another window" and "not on the screen" are about the windows of the game; a step that fails without such a line is about the rules, and fails without Unreal too.

**The old tools can go when that passes.** Try it first with `-RvOnlyBars` beside the same line. Then change `bOldTools` in `RvOldTools()` (RvPlayer.cpp) to false: the twelve old buttons and their keys are gone, the six bars stand in the middle with the vehicles and Undo behind them, and a letter such as the one for a station opens the bar that has it. The older test with `-RvKeys` alone keeps the old tools, because it presses their keys.
