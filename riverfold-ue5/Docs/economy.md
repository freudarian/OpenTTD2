# Industries, cargo and money

`rv::Economy` in `Sim/include/rv/economy.h` holds industries, companies, subsidies, the calendar and the news. It is a part of the world with the same rules as in [borders.md](borders.md). It knows nothing about stations and vehicles: it asks for them through `rv::Outside`.

| File | What it does |
| --- | --- |
| `archive.h` | One list of fields for each struct: fingerprint, saving and loading |
| `tuning.h` | All numbers, each with its reason |
| `cargo.h` | Kinds, `Packet` and `Load`, prices |
| `industry.h` | Kinds of industries, places, buildings, fields, chains |
| `company.h` | Books, value, performance |
| `economy.h` | Everything together: commands, steps, handing over cargo |

`Sim/tests/economy.cpp` shows how to use all of it, with simple stations and trains (`struct Town`).


## Wishes with a reason

A subsidy (`Economy::subsidies`) is a wish: a place asks for what it lacks, from one place that has it. `Subsidy::want` says why, and `WhyOf` gives the sentence. An offer that nobody took leaves an entry in `flows`, as if it came already, so the same one does not come back for two years.

| `Want` | Who asks | When |
|---|---|---|
| `Works` | An industry | It stands still, and this cargo did not come for 90 days |
| `Grow` | A town in snow or desert | It cannot grow without it (`Towns::Lacks`) |
| `Shops` | A town with 1,500 people or more | Nothing of this kind came for 90 days |
| `Travel`, `Jobs`, `Harbour`, `Airport` | People of another town | Large towns nearby first. A dock or airport that somebody built there draws people |

One of four is about people. The first comes in the first month, then about two a year, at most six open at once. For cargo a place 2 to 5 km away goes first, because a railway fits there. The player accepts nothing: whoever brings it first gets the extra payment, for as long as the settings say. The numbers are `OFFER_...` in `tuning.h`.

## In the world

A `World` on a new map holds an `Economy` (`World::Money()`, only to read) and is its `Outside`. The test region has none.

- `Command::company` says who pays. Several players can work for one company. `EconomyCommand` goes through `World::Do` like everything else.
- Building asks `CannotPay` first and then posts the price. Undo posts the same sum back. The first thing that a company builds gives it its name.
- `World::Around()` holds what stands in the way and today's prices, for the preview on any thread.
- New industries and headquarters shape the land under them (`SiteChanged`) and fell the trees. Land that changes in `Step` comes in `World::changed`: whoever draws the land empties that list.
- Lumber works fell the real trees of `Woods`.
- Still missing: `Claims`, `Arrive`, `FactsOf` need stations and vehicles, `Merged` and `Closed` need owners of roads and tracks.
- In Unreal the new files of `Sim/src` need a file each that includes them, like `SimNetwork.cpp`.

## Cargo from the mine to the money

1. Each two days an industry works. `Outside::Claims` tells it which stations of whom reach it, and their ratings from 0 to 1,000. The best rating is the share that is taken. Several stations divide it by their ratings. `Outside::Arrive` gets the packets.
2. `PutInto(vehicle, waiting.Take(kind, room))` loads. The time runs from the first loading, not while cargo waits at its first station.
3. `Deliver(drop, packet)` unloads what is accepted, and pays. `Paid::total` is the floating number, `Paid::vehicle` counts for this vehicle, and `Paid::why` says why something stays aboard. The rest stays in the packet.
4. `Transfer(company, x, y, packet)` instead leaves it for the next vehicle, and gives the share that is "not paid yet" (all of what the way so far is worth, or less with `Setting::FirstShare`: then the last vehicle gets the rest). Then put it on the platform.
5. Whatever disappears goes through `Lose`. What houses make comes from `Make`. So this is always true for each kind: made = in stores + waiting + on the way + delivered + lost.
6. Goods from industries go to anybody who takes them. People and mail get their destination in `Arrive`, in `Packet::to`.

Ratings, loading times, routes and the choice of destinations belong to stations and vehicles, not to this part. `Facts` tells the economy each month what a company has: vehicles, stations, value, lengths of track.

## Scenic rides

People pay up to 30% more for a ride with a beautiful view (`scenic.h`, `scenic.cpp`), on trains, trams and buses. A straight line through fields gets nothing, so a curve along the river is worth drawing.

- `ViewAt(place, woods, p)` is 0 to 1000: water within 300 m up to 1000, grown trees within 100 m up to 400 (60 of them), and 15 to 75 m between the lowest and the highest place around up to 400. Together at most 1000.
- Each vehicle with people looks out each 100 m that it travels (`Dispatch::LookOut`). In a tunnel it sees nothing. `Packet::seen` and `looks` keep the sum, also for who changes. Nothing is kept for the line itself, so trees that somebody plants or fells count for the next ride.
- `ScenicPay`: nothing below 500, 7% at 600, 15% at 700, 30% from 900. So one of the three alone is never enough, except much water. In five worlds with companies, about a quarter of the places along their lines gets something and one in twenty everything. A ride of less than a kilometre gets nothing. The part that somebody goes by ship or aircraft counts as a way without a view. `Economy::Worth` has it, so shares of transfers have it too.
- The player sees it while drawing a road or track, as a colour on the land ("Beautiful land"), in the window of a vehicle, and once in the news.
- Computer companies don't look for it.

## How a works takes and makes

`Setting::RealStocks`, chosen in the window New game and fixed for that game. Easy and normal games begin without it, hard ones with it.

- **Without real stocks** (the standard, chosen by Joris on 2026-12-31 for version 43): a works that takes something always takes it, all of it, and pays. Two days later at most each supply has become products by itself: no supply waits for another. What the stations do not get of the products is lost. So nothing ever stands still because something else is missing or full.
- How much: a recipe of 3 iron ore and 2 coal for 3 steel makes 3 steel of any 5 units, ore or coal. So both together give what the recipe says, and one alone its part. This follows from the recipe, also for add-ons. When several recipes use the same supply, each gets its part by its rounds.
- `rounds` counts only for what a works makes of nothing, such as the valuables of a bank. There is no greatest speed.
- Mines, farms and the like are the same in both.
- **With real stocks**: all supplies of a recipe are needed together, a works works at its own speed, and a full store takes no more (`MostIn`, `MostOut`). See "Chosen by us".
- Ask `Economy::RoomFor(industry, slot)` how much it takes now, and `Crowded` whether vehicles hardly get rid of anything. Both know the choice.

## Industries that grow

Who does well gets another building, up to three times (`GrowthOf`, `Economy::GrowSites`, `GROW_...` in `tuning.h`). It changes nothing that the industry makes or takes: one only sees it.

- A producer: when it makes 125%, 170% and 230% of the normal amount, and at least half of the last year was carried away. Others: when 15%, 35% and 60% of what they can work with came in a year. At least two years lie between two buildings. With production that never changes nothing grows.
- `GrowSite` looks for a dry, fairly level place on the industry's own land, where nobody else can build. It stands as high as a building close to it. When there is none, this building is left out for good (`Industry::grown` counts it all the same). In four worlds more than nine in ten found one.
- Banks, water towers, oil rigs and industries of add-ons stay as they are.
- For the picture: new parts stand at the end of `WorksSite::parts` with `since` >= 0, so `later = since >= 0` and `built = Built(day)`. The site gets a new pointer when a part comes, but not while it is being built (`GROW_BUILD` days): look at `WorksStage(built)` for that.

## For the picture and the windows

- `Sites()` is a list that never changes, safe on any thread. `WorksSite::parts` says which building stands where. Moving kinds (wheel, pump, crane, belt, chimney) are parts of their own.
- `LifeOf(industry)`: 0 is asleep, 100 very busy. For smoke, wheels, animals and lamps. An industry without transport gives 0.
- `StatusOf(industry)` is the sentence for its window. `Industry::past` has three years for graphs, `change` the reason of the last change.
- `Plan` and `PlanHead` give the price or the reason before the player clicks. The command uses the same plan.
- `news`: the newest is at the back, `weight` 2 is a page. `YearEnds` opens the books.
- `UnitPay` draws the graph of prices. `flows` has the amounts between two places for the chain view. `RatingOf` and `League` are for the tables.

## Chosen by us

- A year lasts 15 minutes. The money clock always runs at this speed. The calendar can run slower or stand still.
- Since version 37 building is much cheaper, and payments and vehicles are as they were. For each metre: track 160 (it was 800), country road 168, street 180, avenue 252, highway 315, tram rails 135. Bridges and tunnels for a railway cost a fifth of before, for a road 30 per cent, moving earth 60 per cent, platforms and train depots half. A railway bridge costs 17 times as much as track on the ground, so a line that follows the land is still the cheap one.
- Since version 37 people in buses and trams pay for twice the metres, up to 800 m (`StreetFare`; `SHORT_RIDE` in tuning.h, 0 switches it off). Stops in a town lie 300 to 600 m apart, and at the price for each metre such a bus needed eight to thirteen years to earn its price back. With four times the metres, stops 200 to 300 m apart earned the most of all, so twice is enough. Trains, ships and aircraft are paid for the metres as before: with this fare a railway of 200 m within a town paid itself back in ten months. Mail and goods pay for their metres as before.
- Since version 39 a stop costs 300 a month for each part and not 600 (`STATION_MONTH`): balance.md, "Can a beginner live?".
- Why: with the old prices a good railway needed eight years to earn its price back, and most of the start of a game was waiting. Bridges and tunnels were 38 per cent of that price, more than the track.
- Three paces for a new game, in the window New game: Normal (100, also when nothing is chosen), Slow (165) and Very slow (300). They are only values of the setting `Setting::BuildingCosts`, which raises everything that is bought, vehicles too. Easy and hard games do not change it.
- With real stocks, and at mines and farms: what a poor station leaves behind stays in the store of the industry. When the store is full, a mine stops. So a bad rating means less production, not heaps of lost coal.
- With real stocks: a works with two products, such as a refinery with fuel and chemicals, goes on while there is room for one of them. What no longer fits of the other is lost, and the window says so. Before, one product that nobody collected stopped the works, the ships with oil and the trucks with fuel for ever.
- With real stocks: a works that can make nothing, because all its products are full or because one of two supplies is missing, uses up what it has at a quarter of its speed, down to three quarters of the store (`WASTE`). Nothing comes of it, and it does not count as work: no smoke, no growth. So a line to it earns a part and does not stand still for years. `Economy::Crowded` says when vehicles hardly get rid of anything; the news tells the owner once, until it works again. Measured: balance.md, "A works that takes nothing more".
- A mine without transport shrinks and closes after 20 to 30 years or later, always a year after a warning. With at least half of its cargo carried away it never closes.
- New factories close after about eight years without supplies, but never the last one of its kind, and never a water tower.
- A company is for sale after 12 months in debt and closes after 15. Warnings come after 3, 6 and 9.
- Only own money can be given away, not borrowed money.
- `World::PriceOf(company)` is the price to buy a company now (`BuyCompany`), and 0 when it does not exist. The buyer also needs enough for its debts and gets its cash and loan.
- Off at the start of a normal game: inflation, recessions, costs of large networks, buying healthy companies. On at "hard", except the last one.
- Each town in the desert with at least 200 people has a water tower, because it cannot grow without water, and there is a spring for them. A village that grows, or a town that somebody founds, gets one too (`Economy::DryTowns`). Water towers never close. What is made always has a taker on the map: when a refinery finds no water, the wells go too.
- `rv_long seed=1 size=32 years=20 crowd=3 from=1950` lets 14 computer companies play for years, with three times as many vehicles on their lines. For each year it tells how long the steps took and which part was slow, and which vehicles stand still. At the end: what each model earned against its price. `RV_SAVE=file` keeps the last state, with `keep=10` one every ten years. `RV_LOAD=file` goes on from there, `months=6` for so long. `player=1` lets company 1 buy the largest other one every three years, so that a player owns hundreds of vehicles.
- The climates are equally good for a company. Measured with `rv_climates play`: ten years, 16 companies in each on four maps of 8 km. Without building and buying they earn 470,000 a year in the mild climate, 550,000 in the north, 450,000 in the south and 820,000 in the toy world. Since version 40 the goods of the toy world pay less, because its vehicles take two to four times as many of them: with twelve companies on three maps, after eight years, they earn 3.2 million a year there (before 6.1) and 2.8 million in the mild climate. In fifteen years nobody closed in either, but companies of the toy world own less at the end, 4.2 million against 13.5: its trucks of 1930 to 1955 and after 1972 are smaller than those elsewhere. Of the first industries at most a tenth closed. `rv_climates start` shows what stands on the maps and how far cargo has to go.

## A late game

The outcome is the same with and without all of this. It only makes steps short.

- Not the mean step matters but the longest: each of them is a small stop in the picture. Long steps come from what rivals and towns look for and build, hardly from vehicles.
- `Footprints` holds the industries, depots and platforms in squares of 256 m. `Surroundings::InTheWay` and `OnStation` ask it when it is about the same lists, else they look at everything.
- `NearestOf` first takes a bound from a few points of a line and then skips the pieces that are too far away.
- `FindRoute` looks at 144 places side by side, remembers the price of each straight line, and stops at a price that is too high.
- `World::HardWay` keeps its answers until the land between two places changes (`Terrain::ChangeOf`).
- After a change of the stations, `Dispatch::SyncAll` counts all vehicles once for all lists of orders.
- Vehicles keep their way when a town adds a street, as long as all roads of that way are still there.
- `Lanes` and `Tracks` renew only what lies beside a change. The rest lies in shared pages (`rv/paged.h`, also the network itself), and `Tracks` is shared whole while only roads change. Vehicles far away only get another number for their queues.
- The chart of the water is copied only when a piece of it differs, and `Sea::Nearest` skips land.
- `Finder::Ahead` in `route.cpp` prices whole straight lines side by side. Dividing one line into small looks woke the other cores more often than it helped.
- Look for slow steps in a saved world of a late year, not in a new one.
- Measured for version 43 on four slow cores in the cloud, 32 km. The full world of 2020 (14 rivals): a step takes 3.3 to 3.5 ms, the slowest 1% 16 to 23 ms (with d514a4e9b alone 51), the worst mostly 30 ms (before 70), a rare one 55. 4,000 road vehicles, 66 trains and 26 ships in 2010: 8 ms, 23 ms, 78 ms. Before 44 that was 10, 31 and 95 ms on the same computer at the same hour, and 8.5, 23 and 75 after it: a new piece of road looks only at the traffic near it (`Traffic::Thin`). At normal speed there are 50 ms for a step, at four times 12.5. Memory of the rules 0.7 to 1.5 GB. A save of 45 to 49 MB is written in 4 to 5 s beside the game, which stands still for 15 to 35 ms, and is loaded in 5 to 9 s, a third of that for making the map.
- Played on from 1990 to 2015, towns go on growing (317,000 to 553,000 people by 2010 in 90 towns), no company is in debt, and industries that somebody serves work. Those that nobody serves fall to about half of what they could make, but do not vanish: in the full world of 2020 the rivals serve 20 of 150.

## Not there yet

- Several stories in the news are plain sentences. The newspaper can make more of them.
- The list of best scores of all games is a file, so it belongs to the game. `League` gives the entries.
