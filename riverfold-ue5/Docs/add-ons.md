# Add-ons

An add-on is a folder with a text, `addon.txt`, and perhaps pictures and sounds. The text brings or changes trains, road vehicles, ships, aircraft, houses, industries, bridges, kinds of track, looks for stations, cargo, names of towns and languages. No programming is needed. An example is in [AddOns/alpine-valley](../AddOns/alpine-valley/addon.txt). Models and sounds in files: [own-looks.md](own-looks.md), with [AddOns/toy-box](../AddOns/toy-box/addon.txt) as an example.

## Writing one

A line at the start of the line says something about the add-on, or begins a thing. Lines with a space or a tab in front belong to that thing. Lines with `#` are notes.

```
addon alpine-valley          the key: small letters, digits, hyphens. Always first
name Alpine valley
maker Riverfold
version 1                    a whole number
license CC0
about One or two sentences.
needs other-addon 2          must stand before this one, at least version 2
against bad-addon            cannot be used together

setting cost 100 50 200 10 Prices of its vehicles      key, normal, lowest, highest, step, name
file sound whistle sounds/whistle.ogg                  what it is, its key, its path

train edelweiss
	like badger              everything is as with this one, except what follows
	name Edelweiss
	years 1911 1968          without the second year: until today
	price 390000 x cost      times a setting, in per cent
	only cost 100            the thing exists only with this value of a setting
	climates mild north      in which worlds it is sold: mild, north, south, toy
	picture models/edelweiss.glb

change train molehill        changes something that exists
	years 1890 1960
```

`rv_addon` in `Sim/tools` is for makers:

- `rv_addon addon.txt` says what is wrong and in which line, or what the add-on brings.
- `rv_addon show train badger` writes everything about a thing in the words of an add-on. Copy it and change what you like. This is also the list of all words.
- `rv_addon list industry` gives all keys of a kind.
- `rv_addon speed addon.txt` plays a year with four computer companies and says how long each part of a step takes. Without a file it measures the game alone, to compare.
- `Catalog::log` says line by line what each add-on brought, changed, or left out because of a setting. A window for makers can show it, next to the `problems`.
- `World::gauge` measures a running game: give a `Gauge` with a clock, and show `Text()`. Nothing in the game depends on it.

Numbers are in the units of the windows: km/h, kW, kN, tonnes, metres, per cent, and whole money. An add-on finds its own keys first, then those of others as `other-addon:key`, then what is built in.

### Bridges and kinds of track

```
bridge covered-bridge
	like timber-trestle      its picture, and everything that does not follow
	from 1890
	price 80                 per cent of a normal bridge
	longest 60               metres, also highest and pillars (how far apart)
	speed 60
	beside 0                 metres that arches or cables stand out beside the deck
	canals no                strong enough for a canal

track narrow-gauge
	like plain               plain, electric, monorail or maglev
	from 1890                always needed
	price -50                for each metre, more than plain track
	keep 70                  per cent of what plain track costs to keep
	speed 60                 0: only bends and slopes hold trains up
	own-trains yes           other trains cannot run on it

train marmot
	like molehill
	track narrow-gauge       stands below its track in the text
```

- A train that needs a new track runs only there. Without `own-trains yes`, a track like `plain` also carries steam and diesel trains, and one like `electric` all built-in trains. `Carries(track, needs)` decides.
- Monorail comes in 1984 and maglev in 2010, with their own trains. An add-on with earlier trains for them writes `change track monorail`, and below it `from 1964`.
- Without a choice of the player, the game takes new bridges too, by the same rule: the cheapest one that does not hold up the traffic.

### Looks for stations

```
station mountain-chalet
	like halt                halt, village, town or glass
	name Mountain chalet
	from 1890                the first year in which it can be chosen
	picture models/chalet.glb
```

It can also have rules:

```
	for trains               also buses, trucks, ships, aircraft: what can be built in it
	tracks 2 4               fewest and most tracks that are drawn at once
	length 100 200           metres of a platform. A second 0: as long as any other
	price 150                per cent
```

A kind with rules can only be chosen for a new station, not afterwards. The reason is in `StationPlan::problem`. The reach of a stop never changes. **For the picture:** go through all styles below `Beyond<StationStyle>()` that are `Known()`, show those with `SpecOf(style).from` in the past, and use `LikeOf(style)` when there is no picture.

### Objects in the landscape

```
object old-oak
	like transmitter         lighthouse or transmitter: only for the picture and the light
	name Old oak
	height 18                metres: airports look at it
	room 8                   metres of level ground around it, 3 to 25
	many 12                  in 100 square kilometres of a new map
	place woods              anywhere, shore, hills, flat, woods
	climates mild north
	build yes                companies may place it
	price 900
	years 1850               in which they may
	remove no                only the company that placed it can take it away
	picture models/oak.glb
```

- What is not written is as in the object it is like. The built-in ones say `many 0`, `build no`, `remove no`: the map maker has rules of its own for them. `change object lighthouse` works too.
- Everything else goes around them: roads, tracks, houses, industries, trees. Runways look at their height.
- In Creative, where scenarios are made, anybody can place and remove all of them, in every year and for nothing. That is how a world gets them by hand.
- **Commands:** `PutMark` places one, `Remove` and `Clear` take it away for a tenth of its price. `PlanMark` is the preview. All of it can be undone.
- **For the picture:** `MarksIn(map, *world.Bought(), low, high)` instead of `Map()->Landmarks()`, again when `world.Bought()` is another pointer. For each one `LikeOf(kind)` when it has no picture of its own, `Round()` for its ground and `Light()` as before. The window is `Objects` 337, on the bar for land.
- Objects do nothing: they bring no money and no cargo.

### Languages

The rules speak English, and only the window translates. So everybody in one game can have a language of their own, a translation can never make two computers different, and a language can be used in any game, also one without the add-on.

`file language nl texts/nl.txt` in `addon.txt` says where the translation is. An add-on can hold only its own words, or the whole game and nothing else.

```
language nl
name Nederlands
en {1} belongs to another company.
to {1} is van een ander bedrijf.
en There are {1} trains in this depot.
to In dit depot staan {1} treinen.
one In dit depot staat {1} trein.          when the first number is 1
```

Everything else about translations, such as genders, regions and what builders must do, is in [languages.md](languages.md).

### New cargo

```
cargo cheese
	like food                its picture and everything that does not follow
	name mountain cheese     in the middle of a sentence
	unit wheels of           "12 wheels of mountain cheese". With - only "12 kites"
	weight 400               kilograms for one unit
	price 900                for one unit over one kilometre, in time
	look crates              which wagons and trucks can carry it
	towns yes                whether towns take it
```

It stands before the industries that make or take it. At most 31 new kinds fit in a game. People and mail know where they want to go, so nothing new can be like them. `CargosEnd()` is the end of the list, `NOTHING` stands in the middle of it, and `LikeOf(cargo)` gives the picture.

### Sizes of ships and aircraft

`length`, `beam`, `draught` and `height` of a ship, and `length`, `wings`, `height` and `runway` of an aircraft, in metres. They may be as large as the largest built-in one of its sort, because docks, bridges and airports are made for that. A boat of at most 6 m beam, 7.5 m high and with little draught fits in canals, and is then at most 60 m long because of the locks. An aircraft never becomes a helicopter or the other way around. The picture must have the same size as the numbers.

### One in each town

```
house observatory
	like museum
	once yes                 one in each town
	people 600               from so many people on
	town village             the smallest kind of town
```

Every town that is large enough builds it, and new maps begin with it. The building that it is like comes as well.

A house has `often`, with a number from 0 to 200 for each part of a town: core, centre, middle, edge and outside, such as `often 0 4 30 40 60`. With four numbers the outside is like the edge.

### Industries in the sea

`place offshore`, or `like oil-rig`. It is a producer on a site of at most 60 by 44 m, without fields. It stands on legs in deep water, and gets its own landings for ships and helicopters, as an oil rig does.

## In a game

- Add-ons are chosen before a game and never change while it runs. `UseAddOns(list, problems)` comes before `MapPlan::Make`, and it refuses while a `World` with others exists. `Goods()` is everything that exists now.
- Numbers stay the same: built-in things first, then the add-ons in their order. When a later version of the game brings more vehicles of its own, a game that was saved before gets them behind those of its add-ons. `Catalog::own` counts the built-in ones that stand in front, and a saved game keeps it. `TrainModels()` and the others hold all of them.
- A saved game holds the texts and the choices, not the pictures. So it always opens, and a player who joins gets everything with the copy of the game. `Unpack()` calls `UseAddOns` itself. Close the old world before, or it refuses when the add-ons are others.
- A look of its own without a mesh editor is a proposal: [looks.md](looks.md).
- For the picture: `Catalog::from[kind][number]` says of each thing which file draws it (`picture`), and which built-in one it is `like`, for when that file is missing. `LikeOf(kind)` does that for houses, industries, bridges and tracks. Say in the window which pictures are missing.
- `rv/addon_files.h` finds the folders (`AddOnsIn`), and says which files are missing for a game (`Lacking`, with a sentence). A guest can get them from the host: see multiplayer.md.
- `Preset` is a list with a name. `Gather` finds its texts among those on this computer and says exactly what is missing or older. `PutInOrder` puts what is needed first.

Players find add-ons of others in the window "Find more", with what they need, and get new versions there: [finds.md](finds.md). Give each change a higher `version`.

## Rules to keep

- `Beyond<Works>()`, `Beyond<BuildingKind>()`, `Beyond<BridgeKind>()` and `Beyond<Rail>()` are the ends of the lists. Never compare a `Rail` with `<`: ask `Carries()`, or `SpecOf(rail).like`. The number `COUNT` itself means none and is never a real thing. `Known(kind)` checks a number.
- A new field of a model needs one line in `Form::Thing` in addon.cpp. Reading, writing and `rv_addon show` all come from it.
- The text can come from a stranger: every number has limits, every path stays inside the folder. `addon_test wrong` tries 3,000 damaged ones.
- Games of others are read again by later versions. So never make a limit narrower, and never take a word away.
