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
