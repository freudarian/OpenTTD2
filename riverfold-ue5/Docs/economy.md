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

## Joining it with the world

1. `World` gets a member `Economy economy`. At the start: towns with their streets first (a bank needs a street), then `economy.Populate(outside)`. For `TheRiverBend()`: before it `Begin(Works::Farm, first.farm, outside)`, and the same for `Mill` and `ExportPort`. The setting `Climate` must be the same as in `MapChoices`.
2. `Command` gets `EconomyCommand`. `World::Do` passes it to `economy.Do(company, command, outside)`. The number is the company, not the player: several people can run one company.
3. `World::Step` calls `economy.Step(outside)` once. `World::Digest` adds `economy.Digest()`.
4. `World::spent` goes away. Before building: `CannotPay(company, price)`. After it: `Post(company, Row::Building, -price)`. Undo posts the same sum back. Prices for the preview: `Cost(base)`.
5. The first thing that a company builds: `Settle(company, town)`. This gives the company its name.
6. `MakePlan` must refuse roads and tracks through `Sites()` (`WorksSite::Distance(p)` is 0 inside) and headquarters. Fields are no obstacle: `FieldsOf` leaves out what a road, track or house has taken.
7. `Outside::SiteChanged` says that an industry or headquarters came, opened or went. For a new one: `land.Shape(PadsOf(site), ...)`. When land is released beside a road that goes, the pads must be among the corridors, or brushes could dig under a building.
8. In Unreal the new files of `Sim/src` need a file each that includes them, like `SimNetwork.cpp`: `cargo`, `industry`, `company`, `economy`, `finance`, and the `map_` files.

9. `Outside::Fell` gives the lumber works of the south the trees of `rv::Woods`: `woods.Fell(middle, radius, most, true)`.

`Outside::Here()` gives land, roads, houses and towns. With a map from `MapPlan`, set `Place::map` too. `Place::land` can be null as long as `Terrain` doesn't stand on that map.

## Cargo from the mine to the money

1. Each two days an industry works. `Outside::Claims` tells it which stations of whom reach it, and their ratings from 0 to 1,000. The best rating is the share that is taken. Several stations divide it by their ratings. `Outside::Arrive` gets the packets.
2. `PutInto(vehicle, waiting.Take(kind, room))` loads. The time runs from the first loading, not while cargo waits at its first station.
3. `Deliver(drop, packet)` unloads what is accepted, and pays. `Paid::total` is the floating number, `Paid::vehicle` counts for this vehicle, and `Paid::why` says why something stays aboard. The rest stays in the packet.
4. `Transfer(company, x, y, packet)` instead leaves it for the next vehicle, and gives the share that is "not paid yet". Then put it on the platform.
5. Whatever disappears goes through `Lose`. What houses make comes from `Make`. So this is always true for each kind: made = in stores + waiting + on the way + delivered + lost.
6. Goods from industries go to anybody who takes them. People and mail get their destination in `Arrive`, in `Packet::to`.

Ratings, loading times, routes and the choice of destinations belong to stations and vehicles, not to this part. `Facts` tells the economy each month what a company has: vehicles, stations, value, lengths of track.

## For the picture and the windows

- `Sites()` is a list that never changes, safe on any thread. `WorksSite::parts` says which building stands where. Moving kinds (wheel, pump, crane, belt, chimney) are parts of their own.
- `LifeOf(industry)`: 0 is asleep, 100 very busy. For smoke, wheels, animals and lamps. An industry without transport gives 0.
- `StatusOf(industry)` is the sentence for its window. `Industry::past` has three years for graphs, `change` the reason of the last change.
- `Plan` and `PlanHead` give the price or the reason before the player clicks. The command uses the same plan.
- `news`: the newest is at the back, `weight` 2 is a page. `YearEnds` opens the books.
- `UnitPay` draws the graph of prices. `flows` has the amounts between two places for the chain view. `RatingOf` and `League` are for the tables.

## Chosen by us

- A year lasts 15 minutes. The money clock always runs at this speed. The calendar can run slower or stand still.
- The first line: 5 km of track, three trains and two stations cost about 6.5 million of the 9 million that a company starts with. It pays back the loan in about six years. A line of 700 m loses money.
- What a poor station leaves behind stays in the store of the industry. When the store is full, a mine stops. So a bad rating means less production, not heaps of lost coal.
- A mine without transport shrinks and closes after 20 to 30 years or later, always a year after a warning. With at least half of its cargo carried away it never closes.
- New factories close after about eight years without supplies, but never the last one of its kind.
- A company is for sale after 12 months in debt and closes after 15. Warnings come after 3, 6 and 9.
- Only own money can be given away, not borrowed money.
- Off at the start of a normal game: inflation, recessions, costs of large networks, buying healthy companies. On at "hard", except the last one.
- Sites in the sea (`Use::Offshore`) stay empty until there are ships.

## Not there yet

- Toy world, north and south have their own industries, but only the mild climate was tuned with a line.
- Several stories in the news are plain sentences. The newspaper can make more of them.
- The list of best scores of all games is a file, so it belongs to the game. `League` gives the entries.
