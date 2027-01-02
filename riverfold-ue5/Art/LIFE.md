# People and animals

`include/rvart/life.h` moves people and animals near the camera. It is only a picture: it reads nothing from the rules by itself, and nothing in the rules may read it. All designs are our own. Run `RvMakeAssets` again: 57 pieces are new, all at the end. `life.cpp` runs in the game, and `life_models.cpp` only makes the meshes.

## How it works

Every function gets a place, a seed and the time, and gives the pieces of that moment. Nothing is remembered between two frames. So a street can be left out when the camera goes away, and when it comes back everybody is where they would have been. Two players may see the same people, if they use the same time.

```cpp
LifeView view;
view.eye = camera; view.far = 140;       // Metres. Whoever is further away gives no pieces.
view.seconds = seconds;                  // Goes on evenly, and stands still in a pause. Not the clock of the day.
view.rain = weather.rain; view.year = year;
view.busy = [&](double at) { ... };      // Optional: how many people are out, 0 to 1.

std::vector<Placement> out;
PoseWalkers(pavement, view, out);        // Each frame, for each stretch near the camera.
for (const Placement &p : out) Loose.Add(p);
```

- `FRvLoose` is made for this. The number of pieces changes when people come near or go indoors, and `Loose` already allows that.
- **Speed.** 200 people are 2,000 pieces and take 0.25 ms of one thread to work out, measured on the cloud computer. What it costs to draw them is not measured. Start with at most 100 people and 40 animals, and count down from the nearest.
- **Shadows.** Things that move make shadows that must be drawn again each frame. If that costs too much, let these pieces throw shadows only within about 60 m.
- **Leave out far places before you ask.** Test the middle of a stretch or a square against `far` plus its size. `along` is only called for people who are out.
- Above about 150 m of height nobody can see them: then skip all.
- The two hooks `busy` and `rain` are functions of the time and the weather. `busy(at)` is asked for the moment when somebody left home, so nobody vanishes in the street. Good values: 1 from eight to seven o'clock, .4 in the evening, .06 at night, and half as much in heavy rain.

## People who walk: `Pavement`

- One for each side of an edge between two crossings, with a `RoadSpec` whose `Paved()` is true. `along` is as for `StopArt`, but at the height of the pavement: `RoadSpec::kerb` above the road. `y` of the frame may point to either end of the road: where people look follows from the places since the repair of 2026-12-29.
- `from` and `to`: .9 to `side - .4` for a street. Everything that stands on the pavement, such as lamps, should be outside this. Leave out a stretch with a stop, a level crossing or a yard: end one and begin another behind it.
- `doors`: the front doors of the houses on that side, with x .3 m behind the door leaf. Then most people come out of a door, walk to another one and go in. The rest, and everybody without doors, walks up and down and turns around at the ends.
- `people`: 3 for each 100 m in a village, 6 in a town and 12 in a busy street.
- The looks follow from the seed, `year`, `cold` and `warm`: 19 kinds of people, 13 colours of coats for each time, with bags, baskets, suitcases, canes, prams, dogs on a lead, and children who walk by the hand. From rain .25 on, most have an umbrella.
- `RoadKind::Footpath`: the same with the middle of the path as `along`, `from = -.8` and `to = .8`.
- `RoadKind::Cyclepath`: `PoseCyclists`, `from = -1`, `to = 1`, about 3 for each 100 m.

## People who stay: `Gathering` and `PoseSitter`

- `PoseGathering` for a town square, a park, the place before a church or a school: groups that talk, people who stroll, and children with a ball. `free` keeps them out of the fountain and off the lawn. 6 to 10 for a small square, 20 for a large one.
- `PoseSitter(seat, seed, view, out)`: somebody on a bench, who may read a newspaper. For `Bench` the seats are at `{.02, -.35, .45}` and `{.02, .35, .45}`. Seat about a third of them.
- Stops keep `PoseWaiting`, and platforms the people they have.

## Animals: `Herd`

`AnimalsIn(x, y, spot)` says what lives in a square of 128 m, from what is there. Ask it when a square comes near and keep the answer. Then:

1. Fill in `middle.z`: the ground, or the water for ducks and swans.
2. Give `ground`, the height at a place on the map. On sloping land it is a must.
3. Give `free`: false in water, on roads, tracks and in houses. For ducks and swans the other way around: true only on water at least 3 m from the shore. A test of the place alone is enough. Animals may walk past a tree, so trees need no test.
4. If `free` is false for `middle`, leave the herd out.
5. Call `PoseAnimals` each frame.

| Kind | Where | Does |
| --- | --- | --- |
| Deer | Edge of a wood, five to six herds on a square kilometre | Graze, look up, walk on, and run from trains, cars and people. The first is a stag. Some are young from May to September |
| Camels | Desert | Walk on and rest |
| Fox, rabbits | Woods and meadows | Trots; hops and sits |
| Cat, dog | Between houses | Walks and sits down; runs about |
| Pigeons | Squares | Peck, fly two rounds above the roofs about once a minute, and sit on chimneys for a while |
| Ducks, swans | Lakes, rivers and canals | Swim with their young behind them. Ducks dive with their tails up |
| Gulls | Coast and harbours; behind ships | Glide, beat their wings and dip to the water |
| Swallows, crows, parrots, geese | Above land; parrots in the jungle | Fly rounds, geese in a V at 60 m |
| Butterflies | Meadows and gardens, by day | Only drawn within 60 m |

- Birds need a larger `far`: 300 m for gulls and 600 for geese. Give them a `LifeView` of their own.
- Don't use `Crows` and the others at night: ask `AnimalsIn` with `night`. In rain, leave out the butterflies.
- In the north deer are grey, and foxes and rabbits white. In the toy world animals have the colours of sweets.
- Put pigeons (`radius` 3, 8 to 12 of them) on squares, and gulls at docks, yourself: `AnimalsIn` doesn't know about those.

### Deer and pigeons that remember: `Nerves`

Everything else follows from the time alone. A deer that ran away must stay away, so the game keeps one `Nerves` for each herd of deer and flock of pigeons, and calls `Stir` once a frame before `PoseAnimals`. `Threat`: what frightens them, and how near it may come. Without `Nerves` nothing disturbs them. They are only a picture: nothing is saved or sent, so two players may see the same deer in other places.

- `ToEdge` moves a herd to the edge of a wood. It needs `cover`, how many trees stand at a place. `free` should reach 60 m beyond the square, because they run up to 54 m.
- `Herd::high`: above all roofs around a flock. `Herd::size`: 1.35 for deer, 1.6 for pigeons and 1.8 for gulls, or nobody sees them from the usual height.
- At the edge of `far` every animal grows out of nothing, so none appears at once.
- `PoseFollowers`: gulls behind a ship that sails, and in a circle above one that lies still.
- A deer goes along a `Way`: it turns on the spot as far as it must, then walks in a bend. Each hoof stands still on one place of that way until it swings to the next (`FootOn`), so it never slides, also in a turn, at the start and at the end. The test `Animals` measures this. Each deer of a herd has a round piece of the meadow of its own, so that nobody walks through another.
- To show deer in another way than with our pieces, give `PoseAnimals` a list of `Deer`: where each one is, how far it walked, and how much it walks, runs, grazes and looks.

How the game does this: `RvAnimals.cpp`, and Docs/near.md, "Birds and deer".

## Not here

They walk through each other now and then, they don't cross roads and don't look out for vehicles, and doors stay shut when they go in. For level crossings and roads this means: end the pavement before them.

## Look at it

`rvart_export l.bin -1400` shows the kinds of people, `-1401` a street, `-1402` a square, `-1403` land animals, `-1404` birds and water and `-1405` cyclists. `-33000` shows deer that graze, `-33001` deer that run from a train, `-33002` gulls at a harbour and `-33003` pigeons, at the second in the environment variable `T`. Each 10 less is .1 s later, so `-1411`, `-1421` and so on make a film.
