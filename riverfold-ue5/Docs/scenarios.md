# Scenarios, the sandbox and disasters

Gameplay file 17. The rules are in `Sim`: `scenario.h`, `scenario.cpp`, `scenario_world.cpp`, `disaster.h`, `disaster.cpp`. Tests: `story_test`, `rail_test goal`.

## Making a scenario

There is no other editor than the game itself. The maker plays with `Setting::Creative`, where everything is free and towns, houses and industries can be placed. The same `StoryCommand` holds everything for the story:

In the window `Creative` ("Make the world"), only while all is free:

- **New river** (`DeepenRiver` with `RiverDraft::fresh`, the second tab of the tool `River`): pull from the spring to the sea, a lake or another river. It finds its own way down and never flows uphill. It goes around houses and stations, and is refused where a road is too close: draw the river first, then the bridge. The list of rivers of the map (names, the lines on the small map) does not know it.
- **Paint ground** (`PaintGround`, the fifth tab of `ShapeLand`): desert, rocks, green land (rainforest in the South), or as the map was. Cells of 8 m. `Terrain::CoverAt` gives it, so the picture and the rules (crops, towns in the desert) see the same. Trees go on desert and rocks.
- **More towns** and **More industries** (`FillMap`): 5 to 50 at good places over the whole map, finished at once. Fifty towns take a few seconds.

Each can be taken back within the time of every undo. A game with painted ground keeps it in its save (`hue `).

- `SetStory`: title, maker, a text for the list, and ranks ("from 100 points: Director").
- `PutGoal`: a new goal (id 0) or a change. `drop` takes it away. Six kinds: carry, connect, value, money, people in a town, performance. `until` is the first day that is too late. `must` goals are needed to win. `again` goals give points for each `amount`, without an end. `waits` goals only come with a button. `Story::TextOf` writes the sentence when the maker has none.
- `PutPage`: a page (`StoryPage`; `Page` in paper.h is one of the newspaper) with a title, paragraphs, a PNG of at most 300 kB, a place for the camera, and up to six buttons. It comes at the start, on a day, when a goal is done or failed, when the scenario is won or lost, or only by a button. A button can open another page, bring a goal, and give or take money.
- `BeginStory`: the world as it is now becomes the start. It sets the year, and also rules that cannot change in a game (not the climate). `clean` closes all companies: vehicles, stations and tracks go, roads and canals stay for everybody. Without it each company keeps what it has, with new books and the money of a new company.

After `BeginStory` the game is saved with `Pack`. That file is the scenario, and opening it is loading it. Any running game can become one: load it, add goals, begin.

Nothing is counted before `BeginStory`, so a maker can take their time.

When the story has to choose something by itself, or goals depend on each other, write it as a text: see [scripts.md](scripts.md). Goals and pages of both kinds can be mixed.

## The scenarios that come with the game

`rv/tales.h`: `Scenarios()` is the list for the menu, `GameOf` makes the land and the rules, and `StoryOf` gives the commands for the goals and pages, with `BeginStory` at the end. They are made anew each time, so a new version of saved games does not matter. The land of two of them is drawn by a formula, as a picture of heights. Test: `story_test tales_same`.

Each was played by a test player with the clicks of a player, normal money and no help (version 48). A year takes a quarter of an hour.

| Key | What is asked | Won after | Time there is |
| --- | --- | --- | --- |
| `River` | 100 t of grain to the mill, 400 passengers from Alderbend | 21 months: 5 trucks, 4 buses | no end |
| `Islands` | 250 passengers each way between three towns | 39 months: 3 ferry lines with 3 ships each | no end |
| `Winter` | 250 t of coal. After that 1,500 t, which is not needed to win | 18 months; 6.5 years: two lines of 8 trucks | 2 and 7 years |
| `Pass` | 400 t of iron ore through the mountains | 6.7 years: 6 km of track for 6.4 million, borrowed, and one train that waits until it is full | 8 years |
| `Desert` | water, then food, then a quarter more people | 1.4, 3.8 and 12.3 years: three truck lines and 4 buses | 3, 6 and 15 years |

A new one: a line in `Scenarios()`, its land in `GameOf`, its goals in `StoryOf`. Play it before you give it a last day. Its picture: `Art/CHOICES.md`.

## The list in the main menu

"Scenarios" in the main menu is window 352, `Ui/src/tales.cpp`. Two sorts stand there:

- **Those of the game**, each a card with its picture (`Tale` and its key, in `Art/pictures/choices`), its text, goal, year, land and difficulty. `NewWorld::then` in `loop.h` carries out the commands of `StoryOf` before anybody sees the world, and tells the first one that is refused. Then the window with the goals opens.
- **Those of the player and from others** are the saved games whose file is called "Scenario ...". A file from somewhere else only has to lie in the folder of saved games.

Test: `ui_evening_begin` starts every scenario of the game.

## Playing one

`World::Tale()` is the `Story`. For each company there is a `Career`:

- `open`: pages that nobody has closed, the first one in front. Show that one. `PressButton{page, button}` answers it for the whole company; without buttons, button 0 closes it. The game does not stop for a page. A picture that wants that pauses by itself, only when somebody plays alone.
- `goals`: how far each goal is (`have`, and `back` for the other direction of a connection), and whether it is open, done or failed.
- `end`: playing, won or lost. The game always goes on.

`Table(economy)` gives the scores, the best first. Goals are looked at once a day, value and performance once a month. Cargo counts for the company that brings it to the end. News: `GoalDone`, `GoalFailed`, `StoryWon`, `StoryLost`.

## The sandbox

`Sandbox` is also a `StoryCommand`, only for the host: money, another year, the production of a mine by hand, no crashes, removing what belongs to others (in their name, and they pay), and a disaster now. `Story::used` remembers it. Every table of results has to say so.

Playing as another company is `Sandbox::What::Play`: the button "Play as" in the window Creative, only for the player whose game it is. `Host` gives that player the seat in the company, so all windows follow. A company of the computer then has `Company::by_hand`, and its computer and its script wait. As soon as nobody has a seat in it, also after "Only watch", the computer goes on with what is there (`Host::Hands`). The own company goes on by itself meanwhile, like one whose player is away.

## Disasters

Only with `Setting::Disasters`, which is off as standard. At least a year of rest, then once in four years on average. `World::Trouble()` has what happens now. `Disaster::Where(tick, part)` is the place, and `Part` how far the phase is.

| Kind | Years | What happens | For the picture |
| --- | --- | --- | --- |
| Airship | 1905 to 1964 | Comes from beyond the edge, falls outside a town, burns trees | Comes, Falls, Stays: fire for a minute |
| Visitors | from 1938 | Follow a truck, which stops for a while. Or land on a track, which is closed for two months | Follows, or Comes, Stays; then Leaves |
| Raid | from 1925 | A factory burns, and is built again in three months | Two aeroplanes: Comes, Leaves. The factory is `Building` |
| Cave-in | always | The land beside a mine sinks. It stands still for two months, and makes 30% less | Comes: trembling. Stays: dust |
| Submarine | from 1910 | Looks around, and dives | Comes, Stays, Leaves |

They look for places where nothing of a player stands, and never kill anybody. When there is an airport with a runway, half of the airships come down there.
