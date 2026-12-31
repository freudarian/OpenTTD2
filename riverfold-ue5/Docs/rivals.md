# Computer rivals

Companies that the computer runs (gameplay file 17). Files: `rival.h`, `rival_world.cpp`, and `route.h`, which finds a way over the land.

## What they do

- They give the same commands as a player, pay the same prices, and get the same refusals. They know nothing that a player cannot see.
- Six characters (`Nature`): buses in towns, buses between towns, trucks, trains, ships, aircraft. Each one likes its own kind four times as much (ships and aircraft ten times, trains sixteen times until it has a railway and then eight times, because few places allow them), but takes another good chance as well. Each plan of its own kind that found no place makes it a little less eager, so nobody looks for an airport in the hills for years with a full bank account.
- When eight buses of one town line are not enough, the company lays rails in the same streets, builds a tram depot and buys trams with two cabs. They take over the stops, and the buses are sold (`RivalLine::Kind::Tram`).
- Before it chooses a railway it looks how hilly the land between the places is (`HardWay`). In a town it takes the place for the platform where most people live and work within reach, and what it expects follows from the people and jobs beside both platforms (`RailRiders`): below about 1,200 on both sides it expects nobody, and above that more with each one. In played games a railway between two small towns earned hardly anything, whatever it cost. A railway may be dearer than another line, because more trains follow on the same track (`WiseFor`).
- A railway line begins with one train. After a year in which its trains earned a fifth of their price, and when so much comes in each month that the trains of now cannot carry it, the company builds a passing loop of 400 m halfway and buys a second train, if that one earns its price back in five years. Two more loops follow at a quarter and three quarters of the way when the trains earn their price, so four trains are the most. Each track of a loop has a path signal for one direction only (`one_way`). So with one train more than there are loops (`RivalLine::loops`) they can never lock each other in.
- An idea is judged by what it earns in a year, compared with what it costs. Under about 14 per cent they leave it, half of that when they are rich. A railway may cost seven times what it brings in a year, and nine times for who loves trains. A company with much debt, whose lines hardly pay for it, only takes what is cheap and sure (14 per cent). Somebody else on the same line makes it worth less. A line for which an open subsidy is offered counts half as much again, so there is a race for it. A line that takes products away from a factory that they supply is worth more, because a full factory stands still. When it already stands still, a line that takes its products away comes before nearly everything else, and may be dearer.
- What a works makes from the goods of others counts for less than half (`Steady`), because it stands still now and then. In a town they look for two stops with many people that lie far apart, because people pay for the distance.
- Then: find the places, find a way (`FindRoute`), plan every part, save or borrow, build one part each second or so, buy vehicles, and look after it. More vehicles where many wait and the present ones earn their price back.
- Loans (`BearsLoan`): the first line may cost half of the highest loan, and 65 per cent for who loves trains. After that a rival owes at most what the last year has shown to be wise: half of what its lines bring in, without building and interest, pays the interest. Half a year of interest and 200,000 stay in the bank, and what is above 2.5 million pays the loan back. When money runs out it borrows what is missing, and not all that the bank gives. A rival led by a script of a player decides this itself.
- When its own line ends at a works that is full, nothing is paid until somebody takes away what that makes. A line for that counts thirty times (`FindIdea`), and the company may borrow for it up to nine tenths of what the bank gives, also when it earns too little for such a loan (`BearsLoan`). Before, its trains drove full to the mill and full back for years. In eight worlds it changes nothing for companies that do well.
- A works that needs two things (steelworks, kite works, plush works) stands still with one of them. Bringing the first one counts for a fifth, the second one for half as much again (`NeedsWith`).
- A works that nobody brings anything counts for a third (`FindIdea`). For companies that love buses or trucks it counts double when its product can go on by truck, to a town or another works 700 m to 4 km away, because that is a second line (`onward`). Those that love trains, ships or aircraft keep their money for those. Measured with one company in each of eight worlds, after four years, profit in a year: bus companies 22 > 25 million, coaches 14 > 29, trucks 22 > 28.
- A road beside a mine ends where the land rises less than 3.5 m in 50 m. When there is no such place, up to 6 m will do (`BesideWorks`). Before, more than half of the quarries and a quarter of the iron ore mines had no place at all.
- Before a rival pays for a road, there must be a place for the stop at each works on it (`stops` in `Stage::Checks`), and before it pays for rails in a street, a place for the depot. While it builds, it waits when the money is short, and when something came in between it looks for another way for the rest (`GoOnFrom`), three times at most. Played for eight years in two worlds with seven rivals: 10 plans given up halfway instead of 44 (test `rival_half`).
- The track of another company is no wall: a road or a track climbs over it by itself where there is room for the climb (`MakePlan`), and `FindRoute` gives its joints the height for that. Before, every railway shut out the roads of everybody else. In one world of eight years rivals had 37 lines before, and 45 now; in three worlds of 20 years they won 12 of 157 subsidies, and before that 2 of 86.
- Shops (towns.md): what a town would pay with this company's load on top (`ShopPay` of `ShopFull`) lowers what an idea brings, and shops that are less than a third full count for a third more. In two worlds of ten years 5 and 6 of 7 towns got goods.
- What a great work of a town still asks for (towns.md) counts for half as much again, and three times for the company that is its sponsor.
- People on the other side of a river don't count for a platform when nothing leads over the water (`PeopleNear` with `dry`).
- When a plan fails halfway, they take away what they built. Where its track crossed an older one, the older one was divided and has new numbers: that is not new track and stays (`IsNew`, test `rival_keeps`). A line that loses money for three years is closed, with its stops, depot and track. Roads stay: they are of use to everybody. A line also closes when its industry is gone, or when it brought in nothing at all in two years. A railway or ship line is not judged while a loaded train or ship is on its way: its first money comes only when it arrives. A railway that loses money first goes on for two years with one train less, because its track is most of the price (test `rival_loop`).
- When half of the vehicles of a line wait for months for a load, the one that waits longest is sold. So a line shrinks to what there is to carry. On a road one goes as soon as two stand behind the one that loads, because they are in the way of everybody else.
- When all aircraft or ships of a line are worn out, and nothing on sale can use its airports or docks, the line is closed. The company may begin again with larger ones.
- They buy another company of the computer when it is for sale, with all its lines (`World::TakeOver`). Never the company of a player.
- They pay back their loan and build a headquarters. Vehicles that grow old are replaced one by one with the best model on sale, trains too. What is not old stays, also when there is something better.
- After looking after its lines a rival always looks once for a new one, however many it has. Looking after lines has steps of its own (`CARE`), so it takes no time from building. Before version 35 a company with 11 lines or more never built again.
- Who is rich and has no loan (`RichOf`) also builds what earns its price back slowly, because money in the bank brings nothing. There is no end but the number of lines for each skill (`LINES`) and the vehicles that the settings allow.
- In a land full of roads and towns hardly any railway finds a way: of 42 good plans in two late worlds none could be built. So each railway that failed makes a rich company less eager for the next one, also when it doesn't love trains.
- A rich airline flies to more towns from the airports that it has (`OwnStop`, test `rival_shares`): that needs no place and no price. One line for each two stands, and one more.
- What a company has above 40 million, in the prices of the first year, goes to the places that it serves (`Invest`, test `rival_rich`): its statue in a town, new buildings there, or a second works that sends the same to where its line ends. Once a month for each 40 million, and the difficulty says how often: Careless one month of ten, Normal three, Sharp each month. Rivals found no works when there are a quarter more than the world was made for. Everybody else gets more to carry too, and it costs hardly any time in a step, as hundreds of vehicles more would. Nobody has so much in the first ten years. They never buy exclusive rights and never bribe.
- A vehicle of a closing line that can't come home any more gets a depot where it drives, so that the line can be cleared away.
- The track to a depot is as level as the platform, and it is checked before anything is paid. After a railway is taken down, every piece of its own track that leads to no platform goes too (`LooseTrack`).
- They never buy a healthy company, only one that is for sale because it is in trouble.

- Ships carry cargo between industries at the same water, also from oil rigs, and people between towns more than 2 km apart with many homes near the dock. Before they build docks they look at the real way over water and at the number of people beside both docks, choose the ship that suits both, and give up when it would not earn its price back. Ships need about 6 m of water at both docks, so a map without sea hardly has any. For a dock they look along the whole shore within reach of a works, not only straight in front of it. A ship or a train waits four months at most for a full load, then it goes with what it has. A line with ships is not judged while one of them is on its way with cargo. Aircraft carry people between towns more than 4 km apart. The airport is as large as they can pay and as fits: up to a city airport, else a grass strip. When docks or airports find no place, a company tries other kinds of lines meanwhile. One without any line tries a third as long, so it never does nothing for years.
- Ships also bring fuel, food and other products from a works to a town at the water. Where much water lies between two towns a ferry counts for more, and a road or a railway counts as dearer (`WET_METRE`). A second ferry may use a dock of its own line that is there, at most three lines at one dock.
- Nobody brings anything to a works that is full, because it takes nothing and the ship would sail back with its load. A ship line that is paid nothing in three years closes, also with its load on board.
- To choose a line, a company compares every pair of places. For a railway it looks at the land between them, 40 ways in one step, and goes on in the next one (`FindIdea`). A guest who joins in the middle does the same (test `rival_search`).
- To look for a line takes many short steps, one right after the other: for a railway the first platform, the second one, and then up to three manners to find a way (`RouteWish::manner`); for a ship six places of the shore each time, for one dock after the other. `Rival::part`, `end` and `plan.shed` hold what it knows so far, so a copy of the game goes on in the same way.
- Railways: the way that `FindRoute` finds for a road often has corners that are too sharp for a track. Then it pulls the way straight with other margins, and at last searches again with straight pieces and bends of the allowed radius only (`Swing`, at most 8000 places). The next train comes when the supply of a month is enough for it and it earns its price back.

## Written by a player

A player can write the thoughts of a rival: which line it builds, what it buys and what it closes. See [scripts.md](scripts.md). Building and looking after the lines stays the work described above.

## In the game

- `World::StepRivals` runs in every step on every computer, so nothing about them goes over the line. One rival does one small thing every 10 steps at most.
- They cannot undo, and nobody can undo for them.
- Settings: `Rivals` (the largest number), `RivalMonths` (before the first one, and between two of them), `RivalSkill` (0 to 2: how quick they are, how many lines they want, and how much luck decides), `RivalNature` (0: all kinds, or 1 to 6). `RivalRoads`, `RivalTrains`, `RivalShips`, `RivalAircraft`: 0 forbids them new lines of that kind, what they have stays. How many vehicles of a kind one company may have is the same for everybody (`MostTrains` and so on). Scenarios can choose them too.
- `StartCompany{true}` starts one at once. Only for the host.
- Saved in the part `comp`. Every number in it matters: a copy goes on in the same way.

## For the picture

- `World::Others().all`: for each company its character (`NameOf`), what it does now (`stage`, and the line `plan` that it builds), and its `lines`. A nice window: "Northam Railway dreams of trains. Now building a track from Foxness to Redbridge."
- Everything they build comes in through the usual ways: `Net()`, `Stops()`, `Roads()`, `Rail()`, and changed land in `changed`.

## For the player: a line from one place to another

`FindRoute(land, net, around, wish)` gives a row of drafts from a to b: around houses and hills, over water where it is narrow, with wide bends and gentle slopes. A button "find a way" could use it: show the drafts with `MakePlans`, and build them with one `Build` command (at most 16 drafts in one). Safe on any thread.

## Later

- Aircraft on other tasks.

Checks: `rival_test` (one of each of the six characters for four years, five together for five years with a copy each year, and the same game on two compilers). `RV_MAP=file` writes what they built, `RV_SEED` takes another map.

## Money over many years

Models, tracks and docks have the prices of the first year, and `Economy::costs_index` makes them dearer. Rivals reckon in the prices of the first year: `AtFirst` for what they own and earn, `PayOf` because payments rise more slowly than costs. The price of a plan becomes the money of today when they start to save for it. Script ideas (`Ideas`) are in the money of today.

They learn from their own lines: when those of one kind bring less than was hoped, the next one of that kind counts for that much less. Nothing is saved for it, it follows from the vehicles.

`tools/long_game.cpp` with `full=1 crowd=0 rich=0` plays 30 years with all rules and writes each year what money, towns, traffic, memory and saves do, and which steps are slow.

Always measure with real money (`rich=0` in `rv_long`), over several worlds and 16 years. Measured on 2026-12-30, eight worlds of 8 km with six rivals, before and after the rules for loans: 6 of 53 companies closed, now none of 48; 176 months in debt, now 82; all loans together 873 million, now 396; the lines bring in twice as much; 34 trains, now 25.
