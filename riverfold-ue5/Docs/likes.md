# What the player likes

New orders, the mouse, money, sizes, dates, and the places of windows. All of it is in `rvui::Taste`, belongs to the player, and is never in a saved game. The choices stand on the first page of `Settings`, also in the main menu. Nothing here knows Unreal.

## For the game

1. **Keep it.** `TextOfLikes(taste)` and `ReadLikes(taste, text)` (`likes.h`), beside `TextOfKeys` of [keys.md](keys.md). Only what is not as usual is in the text. Since 2026-12-30 also dark or light windows, the chosen songs, what is seen through, and which names are shown. The game keeps the volumes, whose music plays and the keys in its own way.
2. **Set `ask.taste` before every `Make`, `See`, `Use`, `Think` and `Over`**, also in a tool's `hand.ask`. Without it everything is as usual.
3. **Texts.** What comes from those calls is in the player's style already. For all other English texts of the rules (messages, news on the screen, names beside the mouse, prices that the game writes itself) call `Written(taste, text)` (`style.h`) just before the translation. In another language it leaves the text alone, because there the translation writes the numbers ([languages.md](languages.md)). Lines beside a road: write them as before, "340 m", and send them through it. The scale of the map: `Ruler(most, pixels, &taste)`. Axes of a graph: `Written(style, Number(value, part.measure).text)`.
4. **Fields** (`Need::Number`): write the number with `TextOf(input, number)`. `number`, `least`, `most` and `step` can be in miles or feet. Give the number back as it stands there; `then` makes metres of it.
5. **Mouse** (`mouse.h`). `PullOf(steering, button)` says what holding the right or the middle button does: turn the camera, or pull the land along. A short click with the right button stays the end of a line. `SpeedsOf(steering)` gives factors on the usual speeds. `tilt` and `wheel` are less than 0 when the player wants the other way round.
6. **The edge.** One `EdgeScroll`. In each picture `Step(...)` gives a direction: x to the right, y ahead. Use it like the arrow keys, times `SpeedsOf().move`. Give `busy` while a button is held, a window is dragged or a menu is open.
7. **Places of windows** (`frames.h`). One `Frames`. When a window opens: `Where(ask, usual size, screen, boxes of the open windows)`. When the player lets it go: `Put(ask, box, screen, sized)`. When the screen changes: `Inside(box, screen)` for each open one. `Text()` and `Read()` keep it. `Act::frames_back`: `Clear()`, and put the open windows where `Where` says. Sizes are after the scale of the interface. In the game since 2026-12-30: `DrawPane` in `RvPaper.cpp` and `KeepFrame` in `RvSheets.cpp`. A page finds its own height, so `Where(..., true)` asks only for the place, `Fitting` keeps a chosen size within the screen, `Cling` pulls a window to an edge or another window that is near, and `Resize` keeps what the corner was pulled to. Bars and their tools keep their size; only their place is remembered. The windows of the main menu stay in the middle.

New `.cpp` files that need a wrapper: `style`, `mouse`, `frames`, `likes`, `kept`.

8. **The size of windows** (`Taste::size`, per cent, one of `SIZES`): `RvPaper.cpp` uses it, see [page.md](page.md).

## The screen

`Taste::display`, on the page "Your choices" under "The picture" and "Screen and speed": the whole screen or a window, the quality of the picture ([quality.md](quality.md)), a limit for the pictures per second, waiting for the screen, and the small line with the speed. `RvScreen.cpp` applies what differs from what is set, so with usual choices the numbers of `Config/DefaultEngine.ini` count, and a test always runs with those. Usual is what the game had: the whole screen, 67 per cent, the third level of Unreal, soft light on, no limit, the line with the speed shown. Whether the game stands in a window is kept by Unreal itself (`GameUserSettings.ini`), because Alt and Enter change it too. The key for the light now changes this choice, so it stays after a restart.

**To look at in the real game:** from the whole screen to a window and back, and the list in [quality.md](quality.md).

## Kept for other games

Designs for beside a road and faces are small files in `Saved/Kept`, one line each, read at the start (`ReadKept`, `kept.h`) and given to the windows as `Taste::kept`. A click gives `Act::keep`, and `KeepThing` writes or removes the file. The player may copy them to another computer. A scenario is an ordinary saved game named "Scenario ..." after the title of its story: who opens it begins the scenario.

## For who makes a window

Go on writing `$ 1,250`, `120 km/h`, `340 m`, `80 t` and `3 Mar 1925`, best with `Cash`, `Number`, `Long` and `Date`. One function changes the finished texts. It knows: `$ ` before a number; km/h, km, m, m², kW, kN, t, ha, and hectares, metres, kilometres and tonnes behind one; rows such as "16 to 40 m" or "2, 4 or 8 km"; and days. A length in another form stays metric. Don't write a number with exactly three digits behind the dot.

## Choices

- Usual is what the game had: the edge does nothing, the right button turns, dollars, metres.
- **Money has a rate** (`Style::rate`, so much of it for 100 dollars), and amounts change with it: for 100 dollars 90 euro, 75 pounds, 15,000 yen, 1,000 kroner, 375 złoty or 80 francs. That is about the average of 2025 ([Federal Reserve, G.5A](https://www.federalreserve.gov/releases/g5a/20260105/); the złoty from the [Bank of Finland](https://www.suomenpankki.fi/en/statistics/interest-rates-and-exchange-rates/exchange-rates/average-annual-exchange-rates-for-the-year-2025/)) in round numbers, and it never moves. Only what is shown changes: the rules, saved games and everything between players stay in cents of a dollar, so players with different money see the same game. A field takes the player's own money and gives dollars to the rules.
- "For 100 dollars" (button 98) belongs to "Own sign": any money with any rate. A settings file of before version 48 has no rate, and gets the one of its sign.
- A changed amount has a space that cannot break behind its sign. So a text that comes along twice is not changed twice, also with a dollar sign of one's own. Below 10 two figures stay behind the dot. The console still takes dollars.
- "12 tonnes of coal" is cargo and stays. Feet are used up to where a text had metres, and miles where it had kilometres.
- A new stop from the list or from a click takes the standard. Orders that exist, waypoints, depots and the orders of computer companies don't change. Where the train stands, and stopping on the way, are for trains only. The same choice stands beside the tool that adds stops.
- Edge: a quarter of a second passes before it moves at full speed, so a mouse on its way to a button moves nothing.
- A window keeps its place from the nearest side of the screen, or from the middle, so it is right on another screen too. A second window of the same sort lies a little lower. All windows of one sort share one place: the one that was moved last.
- **The books at New Year** open by themselves, with a fanfare after a good year (button 87, `year_books`). **Tips** beside the mouse come after 0.35 seconds, as before; at once, 0.7 and 1.5 seconds can be chosen (button 88, `tip_wait`).
- A name that a player gave, such as "Depot 5 m", is changed on the screen too. In the field where it is written it stays.

## Tests

`ui_likes_texts` (also 800,000 strange texts), `ui_likes_windows` (every window in miles and euros: nothing metric is left), `ui_likes_orders`, `ui_likes_settings` (each button by chance), `ui_likes_mouse`, `ui_likes_frames` (100,000 windows on other screens, always to be seen).
