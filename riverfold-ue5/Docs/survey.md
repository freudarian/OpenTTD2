# What is here, and the map window

`survey.h` only looks at the world. It changes nothing, and no command needs it.

## What is here?

`WhatIsHere(world, place, company)` gives short lines about one place, the most important first. Each has a kind (`Fact::About`) for its icon: the thing itself, its owner, how fast vehicles may go, the bridge or tunnel, the ground, the height, water, trees, the town in charge and what it thinks of the company, the stations that serve it already, and what demolishing costs. `RemovalPrice` gives only that price, for the key that shows prices.

Ask it on the thread of the game when the mouse has stood still for a moment, not in every picture: it looks at all stations.

## The map window

`MapPlan::Picture` draws the land, once for each zoom. `DrawMap(world, view, low, high, width, height, company, companies)` gives what lies on it, with nothing where nothing is: one number for each pixel, `0xAARRGGBB`, from the north-west corner. Draw it over the land.

| View | What it shows |
|---|---|
| `Network` | Roads, tracks, trams, paths, canals, buildings, industries, stations, lighthouses and transmitters (each at least 3 pixels wide) |
| `Owners` | The same in the colours of the companies, and bought land |
| `Towns` | Where a council decides, and what it thinks of the company |
| `Service` | Which houses a stop reaches: mine, only of others, none |
| `Traffic` | Where vehicles lose time |
| `Industries` | How much of what a producer makes is taken away, in a year |
| `Flows` | What usually goes from station to station in a month, `Stations::flows`: the wider the line, the more. It lies to the right of its direction |

`KeysOf(view)` is the legend. For `Owners` the colours come from the caller. With 1,024 x 1,024 pixels a view takes 1 to 2 ms on a map of 8 km, `Towns` about 30 ms. Draw it once in a second at most, and `Towns` only when the window opens or an opinion changes.

`DotsOn(world, low, high)` gives the vehicles for the same rectangle: kind, company, number for a click, and whether each drives, stands or is in trouble. Vehicles in a depot are left out. Draw them on top, as often as you like: it takes far less than a millisecond for some hundred vehicles. Each kind can have its own switch in the legend.

`survey_test` checks both. With `RV_MAP=FILE` it writes all maps as pictures.
