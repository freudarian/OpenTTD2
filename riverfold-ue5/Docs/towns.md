# Towns

Towns build their own streets and houses, with the same road rules as players. They grow with good service, and their council has an opinion about each company. It is written new. The numbers are our own and can be changed.

| File | What it does |
|---|---|
| `building.h`, `building.cpp` | Kinds of buildings, one building, and all buildings in squares of 128 m |
| `town.h`, `town.cpp` | The books of a town: people, service, opinion, growth, adverts |
| `town_streets.cpp` | Where a new street goes |
| `town_plots.cpp` | Which building fits on which plot |
| `town_world.cpp` | `World` carries it out: land, trees, commands, undo, news |

## How a town grows

- A new map makes the streets of each town first, and then the houses. The towns are made at the same time on several threads, and always come out the same.
- `Towns::SpeedOf` says how many buildings a town begins in 100 years. Stations with regular visits count most. People and mail that leave, food and water in places that need them, work near by, adverts and road works change it. Without service a town stays about the same, and some houses become empty.
- For each building a town first looks for a free plot beside any street, also a street of a player. Then it builds a new street, or puts a larger building in place of an old one.
- A building is 150 days in the making. `StepOf(building, day)` gives the step: ground, frame, scaffolding, finished.
- A building lies in one of five parts (`Zone`): Core, Centre, Middle, Edge and Outside. Outside is the last quarter of the radius, with few buildings, large gardens and many farmhouses.
- Each world lays its towns out in its own way (`TownLay`, `LayRules` in town.h, `FrontGarden`, `SideRoom` and `InRow` in town_plots.cpp). Cold: loose houses in yards, 5 m or more in front of them outside the centre, a wide square; as many people live near a station as in the mild world. Desert: closed rows at the pavement, streets close together, a small square, and side streets that are lanes (`RoadKind::Lane`). Rainforest: loose houses with 3.5 m or more in front for a porch. Toy: winding streets and lawns. In the south the ground at the middle of the town decides between desert and rainforest. The heart of a city stays close together everywhere, and farms at the edge are the same. Also towns that a player founds. Towns of older saves stay as they were (`TownData::lay`, and `TownData::roomy` for the larger yards of version 44).
- In the heart (`Zone::Core`) an office or tower may take the place of up to seven buildings of at most five floors, anything else elsewhere of three. With three a city had 31 to 40 glass towers after 50 years in four cities together, with seven 125.
- A town of 800 people or more that lies at a hill may build a street through it, with a tunnel, to flat land behind it (`PlanTunnel`). It has at most one, and one more for each 5,000 people. New maps have none. In 6 years on two very hilly maps of 8 km towns that grew fast dug 1 and 4.
- Settings are in `TownRules`: speed, pattern of the streets, whether towns build streets, whether these may cross tracks, and whether companies may found towns.

## Service

Stations tell the world what vehicles do (`Stations::heard`), and `World::TellTowns` passes it on in the same step: visits, people and mail that leave, and food and water that arrive. Vehicles only have to use `Stations`, see stations.md.

- People, work and shops of each building are in `LifeOf(building, day)`. Stations count them in `Stations::Look`.
- Advertising and statues change the ratings of stations directly (`Station::boost`, `statue`). With exclusive rights only one company gets new people and mail (`Stations::rights`).
- `Refuses(town, company, "a new station", strictness)` is empty when the council agrees, otherwise the text for the player. `At(place, beyond)` tells which town decides.

## Great works

Once in some years a town plans a great work: a large park (from 800 people), a market hall (2,000), a theatre (5,000) or a stadium (10,000). Everything is in `great.cpp`, all numbers in the table `GREAT` there.

A town that has all four, or no room for the one that is missing, can ask for a larger one: a botanical garden (20,000 people, 100 million), a museum (40,000, 200 million) or an observation tower (70,000, 400 million). Joris asked for this on 2027-01-01 and chose these sizes of towns with the pictures. The kinds `Square`, `Museum` and `GlassTower` of `Building` with a `great` step are these works. A new map of 16 km has no town of 20,000, one of 32 km one or two, one of 64 km a city of 50,000; served well, the largest city of a long game on 32 km passed 140,000. The price was measured in three worlds of 16 km, 1988 to 2002, when a garden still came at 10,000 people and where the largest towns had the four already and rivals had 10 to 400 million: a garden costs 80 to 86 million with its size, paid over 3 to 7 years, about a year of what a rich company earns. Rivals that sponsored one kept at least 18 million. In games from 1950 no town had all four before 1985, so this is for rich, late games.

1. A town with regular service that likes at least one company picks the largest kind that it has not yet, and keeps a plot beside a street (`PlanGreat`). One town in twelve looks for a sponsor at a time, at least two in the world. Nobody came for three years: the plot goes, and after three more years it plans something smaller.
2. A company sends `BuildGreat{town}` and pays the first of five equal payments. The others go off by themselves, when the work is far enough. It is as far as its goods or its time, whichever is less.
3. It asks for something raw and something from a factory, which fit the climate and have a maker within 12 km. Every company can bring them to a station in the town, for the usual payment, and the town goes on taking them afterwards (`TownData::takes`). The town brings a tenth itself each year, so it never stands still for ever.
4. When it opens, many people come to see it (`VisitsOf`). The sponsor gets 100 points of opinion and free large adverts, and its name there never falls below good again by bad service. Pulling down houses and felling trees still cost it, and a bribe that is found out ends the friendship. The town grows twice as fast for one to three years.

Two years without a payment: another company can take over with the same command, and at once when the sponsor is gone. Four years without one (`GREAT_GIVEN_UP`): the town clears the plot, tells it in the news, and asks for something again after three more years. Companies of the computer let players go first for a year.

For the picture: it is a `Building` with `great` set, in `World::Homes()` and found by a click like any other. The step of rvart/great.h is `int(great) - int(GreatStep::Fence)`, so -1 while the town looks for a sponsor and 5 when it is finished. `width`, `depth`, `turn`, `p` and `seed` are as for all buildings. While `great` is not Finished, `TownData::great` of the town `Building::town` has the rest: `Part(day)` within the step, `kind`, `need` and `got` of both cargos, and `patron`. Afterwards the company for the board is `Building::kept`, 0 or one that is gone: no board.

## Full shops

Each town uses so much of each kind that its shops sell (`ShopSells`: food, goods, fuel, and jam, plush friends and kites in the toy world): 200 a year, and 200 more for each 1,000 people. All companies fill the shops together. Numbers: `SHOP_...` in `tuning.h`.

- `TownData::shops` is what came in about the last half year: each month a sixth goes and the new month comes on top. What a great work takes doesn't count. `Towns::ShopFull` tells how full they are in thousandths, also for more that somebody wants to bring.
- `ShopPay`: the full price up to 100%, 87% at 150%, 75% at 200%, 50% from 300%. The town never refuses anything. The price changes once a month, so it stays the same while a train unloads (`World::RefreshPay`, `Stations::pays`, `Drop::pay`).
- `Towns::Trade`: full shops with food let the town grow half faster, and with goods another half. Fuel is only paid.
- Seen in the windows of towns and stations, on the map (Shops), and once for each town in the news. A setting, `TownRules::shops`, on by default. Climates where a town cannot grow without food keep that rule.
- For the picture: `TownArt::trade` is `Trade(town) / 1000.0`, or -1 when `rules.shops` is 0.

## For the picture

- `World::Homes()` gives a copy of all buildings. Copies are cheap, and other threads can read them. Equal pointers in `Cells()` of two copies mean that the square of 128 m is the same.
- Each building has what `Art/BUILDINGS.md` asks for: kind, place, direction of the door, width, depth, floors, year, zone, neighbours that touch it, and a seed. The walls must go down `base` metres below the ground floor.
- The ground floor lies at `p.z`. The land around it is flat, 0.15 m lower. With a brush players can't change it.
- `empty` means that nobody lives there: dark windows, a wild garden.
- `World::Cities()` gives names, people, history and opinions. `StateOf` and `WhyOf` give texts for the windows of a town and a building. `MoreOf` says what must happen before something larger stands on the plot of a building, after the same rules that `PlanLarger` follows.
- A click finds a building with `FindTarget(..., around)`, in `Target::building`.

## Commands

All are in `TownCommand`: found a town, change a plot, ask the council (adverts, road works, statue, new buildings, exclusive rights, bribe), draw a district, protect a building, freeze a town. Only in Creative: put a building, rename, grow or remove a town, change the rules. `Remove` at a building demolishes it. `Undo` also works while towns go on building.

- `ChangePlot` changes one building by hand: `turn` away from the street, `back` for the garden in front, `floors`. It stays the same building (`id`, `seed`), and the town leaves it alone afterwards. In Company the council must like the company, and it costs money for each square metre of floor. In Creative it is free, and `kind` puts something else there.
- `Protect` keeps the company in `Building::kept`. Another company cannot free or change that building.
- `District::road` is the kind of street that the town builds there: a `RoadKind` + 1 with doors, 0 as the town likes.

Only the host may send `ChangeTownRules` (`ForHost`).

## Not done yet

- A new street is first planned, then its land is worked out one tile in each step, and then it is built. On a 32 km map that last step takes 3 ms, at most 8.
- Road works close a street for a while, and traffic drives around it: Docs/roads.md.
- Buildings in the test region: it has no towns with rules, so that speed can be compared.

## Tests

`town_test PART` checks new towns on 12 maps, ten years with and without service, streets of players, districts, the council, wild building in a town that grows, and the same result with one and with eight threads. `rv_town FILE.ppm seed=5 town=1 years=20 stops=4` draws a town from above.
