# News, the newspaper and advice

The rules of the news part of gameplay file 16. Code: `Sim/include/rv/paper.h` and `src/paper.cpp`. Test: `rv_paper`.

The news itself is part of the world: `Economy::news`, written with `Economy::Tell`. What a player sees of it is not. Each player has a `NewsDesk` with their own choices, on their own computer. It only reads the world, so it is not saved with the game and not part of the fingerprint. Save `choice` with the settings of the player.

## For the game

1. Make a `NewsDesk` with the player's company, the name of the largest town, and the seed of the map. After loading a game, make a new one: old news goes into the list, and no page opens.
2. After the steps of a frame: `Read(economy)`. Then ask `NextPage`, `NextLine` and `NextAdvice` with the seconds of a real clock. They give something only when it is time for it. Don't ask while a menu is open or the game is paused.
3. `Page` has everything for the newspaper: the name of the paper, date, headline, text, the era of the print, and what the picture shows: the place, a vehicle, the manager's face, or nothing. A click goes to the place. Call `ClosePage` when the player closes it early.
4. `past` and `Find(words, group)` are for the window with old news. Lines with `has_place` can be clicked.
5. "Paused" and "saving" in the lower line come from the game itself.
6. **Who asks what in the game.** `ARvWorld` reads the news and gives pages, lines and advice (`NextPage`, `NextAdvice`; the company is the one of the player at this computer). `RvPress.cpp` draws the page, `rvui::PressOf` says what its picture is. `WatchWorld` in `RvWindows.cpp` opens the advice as a small window (`rvui/notes.h`), one at a time.

## For vehicles and towns

- `Tell(kind, weight, company, about, x, y, text, who, actor, number)`. Weight 0 is only for the list, 1 is a small line, 2 a page. `who` is the name for the headline, `actor` the company that did it, `number` the victims or the model.
- Kinds that wait for their makers: `VehicleNew`, `Accident`, `TownNew`, `Disaster`, `RightsGiven`, `StationGone`. Their headlines are ready.
- Advice: `Advise(kind, vehicle, name, fleet, truck, day)` as often as you like, and `Solved` when it is over. Kinds: lost, loses money, old, odd orders, no orders, platform too short, runway too short, no depot near the line, a train that holds up others while it waits.

## Choices, so that they can be changed

- Print with engravings until 1929, black and white until 1985, then colour.
- The picture follows the print: brown paper with fine lines like an engraving, then grey on grey paper, then colours and a red band. A place is photographed from the air at that moment, 250 m away and from another side for each page. Above it there may be nothing to see for the first moments: then the frame is empty, three seconds at most. `-RvNoPress` leaves the pictures of places out. A manager has a portrait in the same print, a vehicle its icon and its name.
- A milestone (`NewsKind::Milestone`) is the first time that a company reaches something: 10, 50, 100 vehicles and so on, a first kind of cargo, the loan paid back, a town that grew with its help. It is a small line for the player; nobody hears those of others, but their history books have them.
- Each kind of news has several headlines, which take turns. New ones can be added to the list in `paper.cpp`.
- Most kinds also have a few short stories that take turns (`StoriesOf`): one sentence after the news itself. They only say what is always true of such an event.
- After 8 minutes without a page (`QUIET_SECONDS`), the newest small story of the last 60 days fills one: a town that grows or builds something, a planned works, a new company, a subsidy, a great project, a beautiful ride, a goal that is done. It comes as a small line as well. Who has set that group to small or off gets no such page.
- Nine groups of news, each off, small or a page, separately for the player's company and for everything else. First arrivals of others are small. What stations take is small for the player and off for others.
- A page stays 14 seconds, with 6 seconds of rest after it. At most 2 pages and 5 lines wait. What is too much becomes one line, such as "12 industries produce more", or stays in the list.
- After loading a game nothing is said about what was wrong already, until it gets worse with another vehicle. Only the choice "a window" opens a window; "a line" stays a line.
- One piece of advice in 45 seconds, the most urgent kind first, with a remedy. The same vehicle comes back after a year.
- All texts are in English in the code for now, like the other rules. Translations need numbers in place of texts everywhere at once.
