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
- Settings are in `TownRules`: speed, pattern of the streets, whether towns build streets, whether these may cross tracks, and whether companies may found towns.

## For stations and vehicles

`World::Service()` is the way in. Call it only inside a step or a command, never from the picture.

| When | Call |
|---|---|
| A vehicle loads or unloads at a station in or near a town | `Visit(town, station, company, x, y, day)` |
| People or mail leave with a vehicle | `Left(town, company, kind, amount)` |
| Cargo arrives for a town | `Got(town, company, kind, amount, day)` |
| A station is removed | `Forget(station)` |
| A company does something that the town likes or not | `Judge(town, company, change)` |

Questions to ask:

- `At(place, beyond)`: which town decides here.
- `Refuses(town, company, "a new station", strictness)`: empty when the council agrees, otherwise the text for the player. The strictness is the setting `Councils`.
- `MayTake(town, company, day)`: false when another company has exclusive rights.
- `AdvertBonus(company, station, day)`: extra rating, in thousandths.
- `WorkOf(building, day)`: people and mail that a building makes in a month. `Takes(building, cargo, day)`: what it accepts. `buildings.Near(low, high)` finds the buildings around a station.

The day is `World::Money()->clock.day`.

## For the picture

- `World::Homes()` gives a copy of all buildings. Copies are cheap, and other threads can read them. Equal pointers in `Cells()` of two copies mean that the square of 128 m is the same.
- Each building has what `Art/BUILDINGS.md` asks for: kind, place, direction of the door, width, depth, floors, year, zone, neighbours that touch it, and a seed. The walls must go down `base` metres below the ground floor.
- The ground floor lies at `p.z`. The land around it is flat, 0.15 m lower. With a brush players can't change it.
- `empty` means that nobody lives there: dark windows, a wild garden.
- `World::Cities()` gives names, people, history and opinions. `StateOf` and `WhyOf` give texts for the windows of a town and a building.
- A click finds a building with `FindTarget(..., around)`, in `Target::building`.

## Commands

All are in `TownCommand`: found a town, ask the council (adverts, road works, statue, new buildings, exclusive rights, bribe), draw a district, protect a building, freeze a town. Only in Creative: put a building, rename, grow or remove a town, change the rules. `Remove` at a building demolishes it. `Undo` also works while towns go on building.

In multiplayer the world must still check that only the host sends `ChangeTownRules`.

## Not done yet

- Building a street takes about 9 ms on one thread and 17 ms at most on a 32 km map. `Step(parallel)` makes that less. Planning it ahead on another thread would be better.
- The layer that shows which houses a station reaches needs stations.
- Road works do not slow down traffic yet, because there is none.
- Buildings in the test region: it has no towns with rules, so that speed can be compared.

## Tests

`town_test PART` checks new towns on 12 maps, ten years with and without service, streets of players, districts, the council, wild building in a town that grows, and the same result with one and with eight threads. `rv_town FILE.ppm seed=5 town=1 years=20 stops=4` draws a town from above.
