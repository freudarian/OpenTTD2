# Tools to build with

The bars from which a player takes all tools, and the tools for depots, stations, stops, signals, docks, airports and drawing: [bars.md](bars.md).

These are the tools that the game did not have yet. Everything is in `Ui`, without Unreal: the options, what the mouse does, what to show, the price or the reason why not, and the command. The header is `Ui/include/rvui/tools.h`. Read [windows.md](windows.md) first.

**What the game has stays as it is.** Drawing roads and tracks, pulling the end of a piece, stations, depots, signals, and the brushes to raise, lower, smooth and flatten are not touched. Use a tool from here only when it is in the hand. When the player takes a tool of the game, forget the `Hand`.

## For the game

1. A button "Tools" on the bar opens `Window::Tools`: all tools in groups, with Undo and Redo. When a click gives a `go` for which `IsTool(go->window)` is true, `hand = Take(world, *go)`.
2. The panel of the tool is a window as all others: `Make(world, hand.ask)`. After a click, `hand.ask = *act.go`. The options are remembered as long as the game keeps that `Ask`.
3. In each frame `Reply r = Use(world, hand, mouse)`, then `hand = r.hand`. Carry out `r.act` as for a window, tell `r.say`, and when `r.ask` is there, ask what its input says and carry out `r.ask->then(given)`. `mouse.at` is where the mouse meets the land, or a bridge that is nearer. This takes no time, except in the frame of a click: at most about 10 ms on a map of 8 km.
4. Some times in a second `Thought t = Think(world, hand)`. When `t.key` is another one than before, `t.work(land)` gives the `Preview`. It holds all it needs except the land, so it can run on the same worker as `MakePlan`. Show the last one until the new one is there.
5. A `Preview`: draw `marks`, put `Panel()` beside the mouse, and a warning sign at `where`. When it is `ok`, a click does exactly this, for this price. `most`: the price is the most it can be, because a vehicle or a council may keep a part.
6. Right button or Escape: `Cancel(hand)`. When it gives false, put the tool away. Ctrl and the wheel: `Wheel(hand, steps)` for the size of a brush.
7. When `act.quiet` is true, do not tell it when the command is refused. A brush sends many of them.

Marks: `Line` has a width and may have arrows. `Area` has corners. `Circle` has one point and a radius. `Spot` has an icon and sometimes a text. They lie on the land, unless `hangs`: then their heights count. Colours: Good is new, Bad goes away, Warning is in the way, Company is the colour of `company`.

## The tools

| Window | Mouse | Options | What it does |
|---|---|---|---|
| `ChangeTrack` 301 | click, or pull along it | electric, monorail and so on | Converts own track. |
| `ChangeRoad` 302 | click, or pull along it | page: kind, direction, tram rails, toll | Changes a road. When a wider road needs the place of houses, it asks first. |
| `ChangeBridge` 303 | click on a bridge | | Asks which kind, with the price of each. |
| `ClearArea` 304 | pull a rectangle, or along a line | what may go | Takes away many things at once. Asks first when stations or houses go. |
| `Crossing` 305 | click on a crossing | page: who goes first, or a roundabout with its radius | The side of the road to drive on is here too: only for the host, and only without vehicles. |
| `CloseTrack` 306 | click, or pull along it | close or open | No train goes there while it is closed. |
| `ShapeLand` 307 | brush | page: slope, terraces, cliffs, beach; size, strength, height of steps | A slope: first pull from its beginning to its end, then brush. |
| `Trees` 308 | brush | page: plant or fell; kind, size, how close | Sends again when the mouse has moved by 0.7 of the radius. |
| `Land` 309 | pull a rectangle | page: buy or sell | |
| `Objects` 337 | click, turn | which kind | Things in the landscape: those of add-ons that companies may place. In Creative all of them, also lighthouses and transmitters. |
| `Houses` 339 | click beside a street of a town | which kind | Only in Creative. What stands there makes room, and the town leaves the new building alone. |
| `Signs` 310 | click, or pull a sign | for all or only the own company | A click on a sign gives it another text. Without a text it goes away. Pulling moves it. |
| `River` 311 | pull from one place to another | depth | For larger ships. |
| `Beside` 312 | none | own designs | What comes beside each new road or track, see below. |
| `Improve` 313 | click | page: second entrance, building over a yard, landing on the headquarters | For stations that are there. |
| `Airfield` 314 | click on an airport | size, stands, hangars, runways, length, side | A list of own airports. With one of them in `about`: how busy it is, close or open it, and rebuild it with the price. |
| `Points` 315 | click | page: on the ground, in the air | Waypoints for trains and road vehicles, buoys, and points for aircraft. A click on one renames it or takes it away. |
| `PlaceHead` 341 | click, turn | | The headquarters, built or moved. From the company window and the bar. |
| `PlaceIndustry` 342 | click, turn | `Ask::about`: its kind | From the window "New industry". |
| `PlaceTown` 343 | click | how large, how its streets run | From the window "Towns". |
| `Demolish` 316 | click | | The remove tool of the game. Only for `Removal`. |

Good width for all of them: 520, in units of a screen that is 1080 high. `Beside` and `Airfield`: 620.

### What one sees before the click

Joris, 2027-01-02: "when I place a building, I only see a dot". Since 49 every tool that places a building shows it.

- **`Preview::ghost`** (`rvui::Ghost`): the building itself, as the parts that the rules would add (slabs, stops, a dock, an industry, the headquarters...) with the copies of the world that they stand in. Also when it is refused, as long as its place is known. The game draws it half clear with the real models, in the colours of the company: `MakeGhost` in `RvHomes.cpp`, `RvGhost.cpp`. Small things that only show from close by (`LevelOf` 3) are left out. Pale stripes in the colour of the outline say that it is not built yet (parameters "Ghost..." of M_ArtGlass). Switch: `-RvNoGhost`.
- **The panel stands beside the ground** of the building, not at the mouse: `BesideGround` in `frames.h`. It also keeps clear of the arrow and of the buttons at the bottom.
- **`Preview::blocked`** (`rv::Hindrance`): the places in the way, each with its reason (house, road, slope, shallow water...). The game paints only those red, through everything (`MakeBlocked` in `RvLines.cpp`), the panel names them with "Red on the land", and the stripes of the building stay neutral.
- **`Preview::tone` and the outline:** the rules give the corners of the ground and the front with every plan (`rv::Outline`). `Frame` in `place.cpp` makes the line and the arrow of it (several places for the arrow, as pairs of points; the first one that is free and on the screen is drawn): green possible, amber possible but look out, red not possible. The reason always stands beside the mouse in words too, because one in twelve men does not see red from green.
- **Turn and Turn back** stand at the bottom of the screen with their keys, for each tool of which `Turns(window)` is true: `HandyPage` of a button with `Button::handy`. So does "Keep apart" while the tool would join a station.
- **"Joins ..."** is the first line of the panel, with a line in the colour of the company around the station that it joins.
- **Docks and shipyards** name the ships of this year for which the water is too shallow, with the depth that each needs; then the line is amber. White dashes show the water that must be deep (`Outline::water`) and where a ship lies. "Deepen the water" (key G) digs with the same click for one price (`StationDraft::deepen`); without it the panel says what that would cost more. A dock or shipyard that stands has the button "Deepen to ... m" in its window while it is too shallow for a ship on sale that fits (`DeepenFor`). The tool to lower land says how deep the water before the nearest own dock is, what ships need, and what is still to dig (`NeedsDepth`).
- **Depth of the water:** `WashFor(ask)` is `Wash::Docks` for a dock, a shipyard, a buoy and the tool to lower land: blue for every ship on sale in this year, amber for some, red for none, with numbers in metres around the mouse, but not where the building itself will stand. The colours that a player chose in "See through" go first. Switch: `-RvNoDepths`.

### Stops for orders

`AddOrders` 318: `kind` and `about` a vehicle, `other` one more than the place where the next stop comes. It opens from the window `Orders`, and is not in the window with all tools. A click takes what is nearest: a station within 6% of the distance to the camera (40 to 400 m), and a waypoint, buoy or depot within half of that. With `Mouse::other` (Ctrl) a click takes only that platform, stop or dock, and for aircraft it puts a new point there. The preview shows the whole way with numbers, and why a stop is not possible: too far for an aircraft, of another company, or twice the same.

## Designs beside a line

The game has the ready designs behind the V key. `Beside` changes them and makes new ones, also with walls and steps. It holds the design in its `Ask`:

- `DesignOf(ask)` is the design to use while a road or track is drawn. In the place of the own call of `LayOut`: `Beside(world, plan, design, build)` adds everything to the `Build`, or says why it can't.
- "Keep" gives `Act::keep` with `Keep::What::Design`: `KeepThing` of [likes.md](likes.md) writes it. The panel shows all designs of `Taste::kept` at its end.

## Help for the tools that the game has

- **Price before removing**: `Removal(world, ask, at)` is the preview for the remove tool: what goes away, marked, with its price or the reason why not.
- **The area a new station serves**: `Served(world, plan, company)` with the `StationPlan` of the preview. Circles for the area, industries with an icon, people, jobs, and the cargo that it brings and takes.
- **Claimed track**: `Claimed(world, company, low, high)` for the rectangle in the picture, while the signal tool is in the hand. A few times in a second is enough.
- **Money that floats up**: keep one `Till`, and call `Ring(world, company)` some times in a second. It gives a place and a text such as "+ $ 1,240" for each vehicle that was just paid. Under 0.1 ms with a hundred vehicles. Forget the `Till` when another game is loaded.

## Measurements

The same words for every tool, in `Ui/include/rvui/measure.h`: "Length", "Size" and "Area", "Height" above the sea, "Height difference", "Steepest".

- The tools in this guide have them in `Preview::facts` already, as long as the button is down: a length for what goes along a line, two sides and an area for a rectangle, height and difference below a brush. The length is straight from where the button went down to the mouse; how much track or road changes stands in `what`.
- For the tools of the game: `TipOf(plan, &taste)` for a road, track or canal, `TipOf(station plan, &taste)`, and `TipOf("Depot", ok, problem, where, cost, &taste)` for all else. Draw `Panel()` beside the mouse, as for the others. With the `Purse` of the player as the last one, the words also say how much money is missing. Brushes: `AtBrush(land, p, radius).Rows()`, each text through `Written`.
- A piece shorter than 10 m does not count for the steepest, so a stone is not a hill. In a new road or track the slope of the plan itself counts.
- From 10,000 m² an area is told in hectares.

- While a track or a road is drawn, `RidingOn` and `AddRide` add how long the fastest own vehicle that fits needs for it, with its bends and slopes.

Test: `ui_tools_measure`.

## Own favourites

Below the settings of a tool, "Keep these settings" gives them a name: the size of a station, the kind of depot, a kind of line. A click on the name sets the tool that way again, in every game. Twelve for each tool. For the tools where `CanKeep` says so: lines, depots, stations, stops, docks, airports and houses. The direction is not kept, nor a drawing that goes on. They lie in `Taste::favourites`, one line each in the file of the choices.

## Draw now, build later

"Only plan it" in the panel of the tool that draws lines: each click then adds a piece to a drawing (`KeepDrafts`), nothing is built and nothing is paid. The next piece joins the planned ones as if they were there.

- The list tells all own drawings. A click goes on with one, and shows it on the land. Each can be built, looked at, named and thrown away, and its last piece can be taken back.
- "Build" builds all of a drawing at once, for the price of that moment, and then throws it away. When it cannot be built, it stays.
- When the land has changed and a piece no longer fits, that piece is red, with the reason.
- Drawings are in the saved game. Only the own company sees them.

## Wrappers

`orders.cpp` (also the window `Orders`), `tools.cpp`, `ways.cpp`, `land.cpp`, `stops.cpp`, `beside.cpp`, `measure.cpp`, `style.cpp`, `draw.cpp`. `toolkit.h` is only for them.

## Choices that a player may notice

- Pulling less than 3 m counts as a click.
- Clearing: roads, tracks, canals and stations are chosen at first; houses and trees are not. When a council refuses, its houses and streets stay and the rest goes.
- Letting go of the button above a window does nothing.

## Tests

`ui_tools_use`, `ui_tools_ships` and `ui_tools_aircraft` take tools by chance, click in their panels and use them everywhere in a world with companies. What the preview allows must happen, for the price that it showed. Only what a vehicle does in that same moment is left out. `ui_tools_steps` is for what takes several steps, `ui_tools_help` for the last chapter, and `ui_tools_designs` builds every design.
