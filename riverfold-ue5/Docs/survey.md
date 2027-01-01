# What is here, and the map window

`survey.h` only looks at the world. It changes nothing, and no command needs it.

## What is here?

`WhatIsHere(world, place, company)` gives short lines about one place, the most important first. Each has a kind (`Fact::About`) for its icon: the thing itself, its owner, how fast vehicles may go, the bridge or tunnel, the ground, the height, water, trees, the town in charge and what it thinks of the company, the stations that serve it already, and what demolishing costs. `RemovalPrice` gives only that price, for the key that shows prices.

Ask it on the thread of the game when the mouse has stood still for a moment, not in every picture: it looks at all stations.

## The map window

`MapPlan::Picture` draws the land, once for each zoom. `DrawMap(world, view, low, high, width, height, company, companies)` gives what lies on it, with nothing where nothing is: one number for each pixel, `0xAARRGGBB`, from the corner with small x and large y. On the screen +x is at the left (see `rv::EAST`), so turn it over, and draw it over the land.

| View | What it shows |
|---|---|
| `Network` | Roads, tracks, trams, paths, canals, buildings, industries, stations, lighthouses and transmitters (each at least 3 pixels wide) |
| `Owners` | The same in the colours of the companies, and bought land |
| `Towns` | Where a council decides, and what it thinks of the company |
| `Service` | Which houses a stop reaches: mine, only of others, none |
| `Traffic` | Where vehicles lose time |
| `Industries` | How much of what a producer makes is taken away, in a year |
| `Flows` | What usually goes from station to station in a month, `Stations::flows`: the wider the line, the more. It lies to the right of its direction |
| `Speed` | The highest speed of each piece of track and road, from green to red. This finds the one bend that holds everybody up |
| `Shops` | How full the shops of each town are, for the goods that `MapHide::cargo` doesn't hide |
| `Profit` | Which lines of the company earn and which lose, this year and last together. Dark blue: twice what they cost or more. Light blue: less. Orange dashes: a loss. The dashes and the light and dark blue can be told apart without seeing red and green. On a track that two lines share, the other one shows between the dashes |

`KeysOf(view)` is the legend. For `Owners` the colours come from the caller. With 1,024 x 1,024 pixels a view takes 1 to 2 ms on a map of 8 km, `Towns` about 30 ms. Draw it once in a second at most, and `Towns` only when the window opens or an opinion changes.

`DotsOn(world, low, high)` gives the vehicles for the same rectangle: kind, company, number for a click, and whether each drives, stands or is in trouble. Vehicles in a depot are left out. Draw them on top, as often as you like: it takes far less than a millisecond for some hundred vehicles. Each kind can have its own switch in the legend.

## What does a line earn?

`EarningsOf(world, company)` in `forecast.h` finds the ways of all lines of a company, and `EachPiece` cuts them into pieces of one colour. The map and the colours on the land both draw that. Trains and road vehicles are drawn on the shortest way between their stops, ships on the way they would choose now, aircraft straight.

## Where can this ship go?

`DrawWater(world, size, low, high, width, height, from)` colours the water for one size of ship: open, open but cut off, and too shallow, narrow or low. With `from`, a dock or a shipyard, only water that can be reached from there counts, also through canals and locks. Show it while the player chooses a ship, a dock or a canal. `KeysOfWater()` is the legend.

## How long will it take?

`forecast.h` works out rides with the same numbers as the vehicles themselves: pull, weight, hills, bends, bridges, and a limit that holds until the last wagon has passed. Nobody else is on the way.

- **While drawing:** `UsualRider(world, company, kind, name)` is the vehicle that the company bought last, or an ordinary one. `JourneyOver(CourseOf(plan), rider)` gives the seconds, and the slowest place. Show for example "Marigold with five wagons: 1 min 6 s". With several drafts, join them with `Course::Add`. Compare two drafts in this way.
- **On the line itself:** `LimitsOn(edge)` gives pieces with one speed, for colours and numbers.
- **In the window of a line:** `LookAtLine(world, kind, list)` puts what is possible beside what the stations have measured, for each ride and for a whole round, with how full vehicles are, the room in a month, income and cost. `advice` is a sentence about the largest difference: a ride that takes much longer than it could, and whether a detour is the reason, because a bus stands on one side of the road and finds no place to turn round (`Driven`), a hill that is too steep, one slow place, or a ship or goods train that leaves its best stop less than 35% full without an order to wait. For ships only what the stations have measured, and not for aircraft.

In saved games of the computer companies, most lines need 0.9 to 1.3 times as long as expected. More is a jam, or a detour because the shortest way is not the one that vehicles take. `forecast_test` checks it.

`survey_test` checks both. With `RV_MAP=FILE` it writes all maps as pictures.
