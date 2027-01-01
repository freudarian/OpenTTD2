# Is there money in it?

The table below is from before version 37, with the old prices for building. What changed since then is at the end.

Measured on 2026-12-30 with normal settings and no rise of prices. Tools: `rv_beginner climate=0..3 nature=1..6 seed=1 years=30` plays one careful company alone, led by the computer with ordinary commands. A year of money takes 15 minutes.

## How many years a line needs to earn its whole price back

The best and the middle one of all places on three maps of 16 km, as a company of the computer reckons them: with roads or tracks, stops and vehicles, without interest and upkeep of stations. What lines really brought in played games was close to this for coal, buses between towns and trains, and less for food and aircraft.

| Line | 1950 | 1965 |
|---|---|---|
| Bus in a town | 2 to 4 | 1 to 3 |
| Bus between towns | 6 to 10 | 3 to 4 |
| Truck, raw materials | 5 to 12 | 3 to 5 |
| Truck, toy world | 2 to 8 | 1 to 4 |
| Truck, gold or precious stones | 2 to 3 | 2 to 3 |
| Aircraft, people | 4 to 5 | 2 to 3 |
| Railway with one train, goods | 7 to 27 | 5 to 20 |
| Railway with one train, people | 14 to 26 | 17 to 31 |
| Ship, people | 8 to 92 | 7 to 74 |
| Ship, oil from a rig | 2 to 19 | 1 |

A railway with as many trains as the mine can fill (three to eight) needs 4 to 5 years in 1950 for the best mines and 4 to 7 for the middle ones, and 2 to 4 in the toy world. Animals by rail need 8 to 11. So a railway pays by its number of trains: the track is most of the price.

## What it means

- By this reckoning a company with one good line needs four to seven years to pay back what it borrowed for it. In 24 games of 30 years 13 companies of the computer were without a loan at some time. After 20 years they earned 2 to 12 million a year, and most still owed money, because they go on building.
- In every world something pays from the first year. In the toy world begin with moonberries: the jam kitchen needs nothing else. Yarn alone stops the kite works and the plush works.
- A tanker is still the best line there is, where a rig gives enough oil.

## The numbers

They stand in `tuning.h`. The first three are per cent. They hold for every game, also for older saved ones.

- `PAYMENTS = 133`: what all cargo pays. With 100 a full railway needed 5 to 7 years, and only 4 of the 24 companies ever paid back their loan.
- `SHIP_PRICES = 200`: ships and docks. With 100 the best tanker earned its price in eight months. Ships of add-ons and shipyards keep their own price.
- `FERRY_PRICES = 100`: ferries for people instead of that. A ferry has much less to carry than a tanker.
- `DOCK_PATIENCE = 8`: people at a dock go home so many times later than elsewhere. A single ferry comes about every ten months, and before this nearly everybody had gone by then. Seven ferries of rivals in three worlds of 16 km now earn their price in 4 to 11 years. In the table above, made before these two numbers, the row of ships for people is still the old one.

## What changed since then

Version 37: building costs much less (economy.md has every price), what cargo pays and what vehicles cost stayed the same. People in buses and trams pay for twice the metres, up to 800 m. Rivals choose their lines anew for these prices.

Played on 2026-12-30: companies of the computer alone, from 1950, on maps of 8 km. How many years a line of three or four years and older needs to earn its price back, the middle one of all lines. The first two columns are ten games of 5 or 10 years on the same maps with the old and the new prices, the last one eight other games of 9 years with the lowest fare as well.

| Line | Old prices | New prices | With the lowest fare |
|---|---|---|---|
| Railway | 8.3 | 5.2 | 5.2 |
| Bus between towns | 6.3 | 3.1 | 4.2 |
| Truck | 10.0 | 3.0 | 6.2, only 8 lines |
| Bus in a town | 9.9 | 4.2, only 4 lines | 5.2 |
| Tram | 6.6 | 5.1 | 4.8 |
| Aircraft | 1.7 | 1.6 | 2.3, only 4 lines |

Counted from the first day of building, with later trains and passing loops, the best railway on each of eight maps needed 2.8 to 4.6 years, the middle one 3.6 (before the lowest fare and the wishes).

The last column was played with a kinder fare, four times the metres up to 800 m, and for trains and ferries as well. With twice the metres, as it is now, a town bus with stops 500 m apart earned a little more, not less.

These are all lines that a careful company of the computer built, the bad ones as well. The best quarter of the railways needs less than 4 years. A player who chooses one good place does better.

## Ferries

Measured on 2026-12-31 for version 41. A simple player with ferries only, through the buttons of the windows: ten years from 1950 on three maps of 16 km, lines up to 8 km. What one Gannet (580,000, costs 42,000 a year) earned in a year, from its third year on, in thousands:

| Map | Smallest dock reaches 220 m | 450 m |
|---|---|---|
| 1 | 38 | 205 |
| 3 | 59 | 119 |
| 12 | 29 | 175 |

- Speed, price and upkeep were not the problem. The ships sailed nearly empty, because only 110 to 560 people lived near a dock: the smallest one reached half as far as a railway station (420 m), and half of that is water. Now docks reach 450, 500 and 550 m (`DockOf`; before 220, 320 and 450).
- The same two places 5 km apart, one vehicle or three buses, in thousands a year. The rules are the same as before, only the number of people near the stop differs:

| People near each stop | Gannet | Three buses | A train of five carriages |
|---|---|---|---|
| 168 | 85 | 244 | 131 |
| 336 | 287 | 478 | 368 |
| 840 | 769 | 481 | 541 |

- Tried and left out: a wait for the next ferry that counts for an eighth, and a rating that falls eight times as slowly at a dock. A ferry then earns 275 at the smallest places and 674 at the middle ones, about twice as much as a train, and a coal ship over 4 km 1,021 instead of 650.
- A small dock in a village still doesn't pay over 8 km: look at "People close by" before you build.
- Eight companies of the computer on two maps of 12 km from 1950 to 1962: 18 and 4 ships instead of 1 and 2, and a ferry keeps 61,000 and 93,000 a year after its costs (before, only the one or two best places had a ferry, 179,000 and 154,000). All companies together have 18 and 19 million after their loans, before 4 and 21 million of debt. `QUAY_TRIPS` stays as it is.
- Cargo ships pay the same as before. Their docks reach more works now. A coal ship that brings coal to a steelworks without iron ore earns nothing once the store is full, as every other vehicle.

## Can a beginner live?

Played on 2026-12-31 for version 39, always at the normal setting: ten years from 1925, with two rivals, only through the buttons of the windows. The careless player builds eight to eleven lines one after another, never pays anything back and never closes a line. The careful one pays back what it does not need, closes a line that has lost money for two years, adds vehicles and lines of the kind that pays best, builds one new line in nine months, and carries away what fills up a works. Both keep one train on each railway, so a player does better.

The table shows what a careful company keeps in a year from 1930 to 1934, after interest and stops but before building and buying: the middle year on three maps of 8 km. In thousands.

| Climate | Stops at 600 | Stops at 300 | And interest at 2.5% |
|---|---|---|---|
| Mild | 93 (-214 to 131) | 155 (-151 to 243) | 268 (-88 to 546) |
| North | 23 (-135 to 389) | 277 (-92 to 541) | 299 (9 to 641) |
| Desert | -80 (-190 to 11) | -37 (-125 to 64) | 69 (-33 to 169) |
| Toy world | 469 (-25 to 710) | 1,005 (329 to 1,112) | 707 (158 to 1,793) |

In brackets the worst and the best map. No careful company closed in any of these 36 games. Three maps are few: read the direction, not the last digits.

- **Stops cost half** (`STATION_MONTH`, 300 a month for each side of a street, platform or berth). It was 600, from before version 37 made platforms half as dear. Two stops of a bus line cost 28,800 a year then, and its first bus kept 23,000 to 34,000. Now a stop costs 9% of its price in a year.
- A careless company can still fail. In eight worlds (four of 8 km, four of 32 km) five closed within ten years, and now three, with a fourth deep in debt.
- Good players hardly notice it. For sharp companies of the computer, alone in the world, stops took 5 to 12% of what they earned in the fourth and fifth year, and now 3 to 5%. In four pairs of games of ten years, two began to own more than they owed: one in the same month as before, and one in the ninth year in place of not at all.
- Interest stayed at 3.5% (`Setting::Interest`, level normal). It is what holds back the desert, where a beginner earns the least and keeps a loan of five to eight million. 2.5% would lift that too, but everybody who borrows much gets it, also good players. What a truck or bus costs stays as well: it earns its own price in two to three years.
- An airfield counts as about 13 stops, so one aircraft does not pay for two of them. Two or three do.
- What breaks a company sooner than any price is a works that takes nothing more: a mill whose store of food is full, or a steelworks with ore and no coal. Every vehicle to it then drives round full and earns nothing. The news tells the owner in both cases, once.

## With real stocks: a works that takes nothing more

This is about the harder choice for a new game. In the standard no works is ever full.

Played on 2026-12-31 for version 40 with the same careful player, on the same three maps in each climate. It closes a line to a full works or carries its products away, but that alone was not enough: 18 of its 66 lines with cargo could not unload for three months or longer, and 7 of them for a year or longer. Now such a works uses up its supplies at a quarter of its speed (`WASTE`). No line stood still for three months any more.

What the company keeps in a year from 1930 to 1934, counted as above, in thousands. The last column also has the lower prices for the goods of the toy world.

| Climate | Before | With both changes |
|---|---|---|
| Mild | 155 (-151 to 243) | 243 (155 to 266) |
| North | 277 (-92 to 541) | 349 (230 to 541) |
| Desert | -37 (-125 to 64) | 73 (-29 to 87) |
| Toy world | 985 (328 to 1,112) | 321 (-97 to 491) |

## The standard since version 43: a works takes everything

Joris chose on 2026-12-31 that a works always takes its cargo, pays for it, and makes something of each supply by itself. The recipe stayed: 100 of both supplies together give what they gave before, and one supply alone gives its own part of that. So a chain of two supplies brings no more than it did, and one alone brings less, but never nothing. Prices and payments stayed the same. Compared on the same maps with the rules just before this change (dabdb6174, version 42 with better railways of rivals), called version 42 here:

**The first railway that the game advises**, 16 worlds (four climates, maps 1 to 4), five years: it still earned in the fifth year in 4 of 16 with version 42, in 9 of 16 when the stores decided the advice, and in 15 of 16 now.

**The careful beginner**, ten years from 1925, two rivals. What the company keeps in a year, the mean of 1930 to 1934 on each of two maps of 8 km, in thousands:

| Climate | Version 42 | Now | Real stocks (first map only) |
|---|---|---|---|
| Mild | 430 and 372 | 634 and 446 | 430 |
| North | -255 and 311 | -259 and 320 | -255 |
| Desert | 75 and -334 | 265 and -327 | 232 |
| Toy world | -41 and 48 | 4 and -23 | -88 |

**Ten years with twelve rivals** on three maps in each climate. What their lines earn, for each company in the tenth year, in thousands:

| Climate | Version 42 | Now | Real stocks |
|---|---|---|---|
| Mild | 4,089 | 4,023 | 4,337 |
| North | 3,853 | 3,803 | 4,325 |
| Desert | 3,937 | 4,238 | 3,998 |
| Toy world | 3,476 | 5,839 | 3,855 |

Measured once more after the rivals' roads were repaired (c4f2dbdb8), column "Now": 4,096, 4,141, 3,762 and 5,185. All other tables are from before that repair.

**One company of the computer alone from 1950 to 1990**: money in the bank in 1990, and what it had paid for great works of towns until then, in millions:

| Map | Version 42 | Now |
|---|---|---|
| Mild, 8 km, map 1 | 98.7 and 75.2 | 82.5 and 101.3 |
| Mild, 8 km, map 2 | 30.3 and 72.1 | 41.3 and 17.5 |
| Mild, 16 km, map 1 | 23.4 and 143.8 | 28.9 and 70.4 |
| North, 8 km, map 2 | 19.4 and 96.2 | 39.3 and 118.1 |
| Toy world, 8 km, map 1 | 37.9 and 7.6 | 41.5 and 43.5 |

- Nobody becomes suddenly rich. The sums differ in both directions, because one other choice early in a game changes all that follows.
- They are much lower than the 251 to 794 million of version 39. That is not from this change: companies pay a lot for great works of towns now.
- Six companies of different kinds on one mild map of 8 km, 1950 to 1980: together 174 million in the bank instead of 130, and 28 million a year instead of 19. The richest has 54 million instead of 31. So companies that live with rivals do better, by less than half; the best single one gains the most.
- In the toy world, where most works need two supplies, companies with rivals earn two thirds more than before. They were the poorest then.
- Few maps: read the direction, not the last digits.

## The first truck

Joris, 2027-01-01: ten trucks that need 16 years for their line are too expensive, and the truck must not go faster than a real one. Real heavy trucks with solid tyres drove 24 to 32 km/h and carried up to 7.6 tonnes. So the Donkey keeps its 28 km/h, and carries 8 tonnes (was 6) for 20,000 (was 34,000) and 4,000 a year (was 7,000). Joris said yes to the 8 tonnes.

A newcomer's line with ten of them from 1925, on two maps of 8 km: 980,000 and 850,000 for everything, 144,000 and 96,000 a year, so 7 and 9 years in place of 16 and 35. The Ox of 1930 needs about 5. Most of the price is the road with its land, bridges and stops, which no price of a truck changes. A gravel road at a third of the price would save about one year more.

Rivals choose the strongest truck on sale, not the cheapest, so from 1930 on they buy the same as before.

## The mail van and the tram of 1925

Measured in version 45 with a newcomer's lines in a town, without rivals, on six maps of 8 km from 1925 to 1930 (the tram on five). Each in thousands:

| | Price | A year | Earns a year, the first one | The same with six | Whole line built |
| --- | --- | --- | --- | --- | --- |
| Cricket, 22 people | 32 | 7 | 31 to 48 | | 352 to 441 |
| Magpie, 26 bags, with the orders of the bus | 30 | 6 | 13 to 33 | 3 to 25 each | only the van: it uses the stops of the bus |
| Hazel, 40 people | 72 | 8 | 79 to 100 | 42 to 71 each | 433 to 636 |

So a van beside a bus pays for itself in one to two years, and in four in the smallest town, where six vans find too few letters and lose money. A tram pays for itself in one year, and a line with six of them, rails and all, in two and a half to four (without the upkeep of stops).

Since 47 the Magpie costs 14,000 and 4,000 a year (was 30,000 and 6,000, as in the table), and a van on stops without a bus gets letters too. Joris chose the price on 2027-01-01: a real van of 1.5 tonnes cost half of a truck of 5 tonnes.

Before 45 no mail van ever earned anything: it looked for a truck stop, and letters wait only where people wait.

## The first ships and aircraft of 1925

Measured in version 45 as a newcomer, without rivals, on one map of 16 km from 1925 to 1930, one game for each row. Grain over 3.4 km, a ferry over 3.6 km, aircraft over 4.7 km. In thousands. "Back" counts from the first day, with docks, shipyard or airports, and goes on with the average year where five were not enough.

| | Price | Line built | Earns a year after costs | Back after |
| --- | --- | --- | --- | --- |
| Walrus, one, takes what waits (12% full) | 1,040 | 1,596 | 224 | 8.3 years |
| The same, three and six | | 3,676 and 6,796 | 470 and 795 | 8.2 and 9.1 |
| Walrus that waits until it is full, one | | 1,596 | 356 | 5.6 |
| The same, two and three | | 2,636 and 3,676 | 942 and 916 | 3.8 and 5.1 |
| Otter, one and six | 320 | 876 and 2,476 | 248 and 944 | 4.6 and 3.4 |
| Puffin, one, three and six | 360 | 854, 1,574 and 2,654 | 280, 1,010 and 1,482 | 4.3, 2.9 and 3.3 |
| Dandelion, one, three and six | 60 | 484, 604 and 784 | 50, 114 and 226 | 10.9, 5.8 and 4.0 |

- Since 47 the Walrus costs 520,000 (was 1,040,000, as in the table). Joris chose that on 2027-01-01: a real coaster of its size cost about half. Calculated, not played: one that takes what waits is back after 6.0 years, two that wait until they are full after 3.1.
- Since 47 the first oil tanker, the Herring, costs 800,000 (was 1,120,000). Joris chose that on 2027-01-01: coasters of its size cost about £60,000 in 1927, half of a ship for 10,000 tonnes. Six games from 1925 to 1933 at the old price, with docks and shipyard: one that waits until it is full is back after 2.4 to 3.1 years, one that doesn't after 4.3 to 5.8. Calculated for the new price: 2 to 2.5 and 3.5 to 4.7.
- More ships on one dock don't help when each of them sails nearly empty. At a farm only about a hundred tonnes ever wait, because the rating falls while nobody comes. A ship that waits there keeps the rating up. Two are enough for one farm.
- So the orders of a ship now say when it leaves less than 35% full, and what helps.
- Aircraft are cheap and airfields are not: the second and third one pay for the first.

## Vehicles until 2050

Before version 48 the last new bus came in 1996, the last truck in 1972, and there were 12 aircraft. Now 25 aircraft, 18 road vehicles, 11 ships and 13 engines and wagons more stand at the end of their lists, behind those of the toy world: saves, add-ons and pictures know a model by its number. Up to now they follow real vehicles in size, speed, load and year. After that they are guesses: batteries, hydrogen, no driver.

- **How a new one is better.** Electric and driverless ones cost more to buy and much less to run. So they pay on a line that is busy all year, and an older one stays right for a short or poor line. Faster ones need a longer runway or wires, larger ones a deeper dock.
- **The rule for prices.** Full on both ways, a new model earns its price back about as fast as the one before it. Calculated with `OutlookOf` of the rivals for lines of 600 m to 24 km.
- **No model is useless.** `toys_models` fails when a model is worse than another one in everything for twenty years in which both are sold, and when no new one of a kind comes for too long.
- **The end of a model.** A model goes off the market some years after its successor came. What runs stays, and "Renew" takes the successor when the company chose one.
- **Pictures.** A model that has no picture of its own yet is drawn as the older one most like it (`DrawnAs` with the number of pictures, test `ui_shelf`).
- The whole lists with sizes, looks and the real vehicles behind them are in the project files, `riverfold-vehicles-48/`.
