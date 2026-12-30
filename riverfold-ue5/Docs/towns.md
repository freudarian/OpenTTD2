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
- A town of 800 people or more that lies at a hill may build a street through it, with a tunnel, to flat land behind it (`PlanTunnel`). It has at most one, and one more for each 5,000 people. New maps have none. In 6 years on two very hilly maps of 8 km towns that grew fast dug 1 and 4.
- Settings are in `TownRules`: speed, pattern of the streets, whether towns build streets, whether these may cross tracks, and whether companies may found towns.

## Service

Stations tell the world what vehicles do (`Stations::heard`), and `World::TellTowns` passes it on in the same step: visits, people and mail that leave, and food and water that arrive. Vehicles only have to use `Stations`, see stations.md.

- People, work and shops of each building are in `LifeOf(building, day)`. Stations count them in `Stations::Look`.
- Advertising and statues change the ratings of stations directly (`Station::boost`, `statue`). With exclusive rights only one company gets new people and mail (`Stations::rights`).
- `Refuses(town, company, "a new station", strictness)` is empty when the council agrees, otherwise the text for the player. `At(place, beyond)` tells which town decides.

## For the picture

- `World::Homes()` gives a copy of all buildings. Copies are cheap, and other threads can read them. Equal pointers in `Cells()` of two copies mean that the square of 128 m is the same.
- Each building has what `Art/BUILDINGS.md` asks for: kind, place, direction of the door, width, depth, floors, year, zone, neighbours that touch it, and a seed. The walls must go down `base` metres below the ground floor.
- The ground floor lies at `p.z`. The land around it is flat, 0.15 m lower. With a brush players can't change it.
- `empty` means that nobody lives there: dark windows, a wild garden.
- `World::Cities()` gives names, people, history and opinions. `StateOf` and `WhyOf` give texts for the windows of a town and a building.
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
