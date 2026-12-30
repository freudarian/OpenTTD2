# Own models for add-ons: a proposal

Nothing here is built yet. [add-ons.md](add-ons.md) lets a player bring a train, a house or a station with its own numbers. Its picture is that of the built-in thing it is `like`. This proposal gives it a look of its own, without a mesh editor, in the same kind of text.

## What a player gets, in three steps

| Step | A maker can | Work | Danger |
| --- | --- | --- | --- |
| 1. Paint | choose colours for the parts of a built-in model, and show or hide a few of them | small | none: only colours and names |
| 2. Pieces | build houses, stations and industries from the 1,200 pieces of the game, and put extra pieces on vehicles | middle | none: only places of our own pieces |
| 3. Shapes | make new bodies from simple solids, such as boxes, tubes and roofs, also for vehicles | large | low: numbers with limits, and our own code makes the mesh |

I recommend steps 1 and 2 together, and step 3 when they work. Files made in a mesh editor (`.glb`) stay possible: the word `picture` exists already. They come last, because reading strangers' binary files needs more care, and because they need reading code that the game doesn't have.

## The text

A look is a file in the add-on, `looks/NAME.txt`. In `addon.txt` the thing says `look looks/edelweiss.txt`. It is text of at most 64 KB. It travels to guests like the languages do.

```
look edelweiss
	like badger                        begin with this model
	paint body 1F4E79                  parts have names; the tool lists them
	paint roof C9B99A
	company stripe                     this part gets the colour of the company
	hide lantern
	add wall-lamp 3.9 0 1.6  turn 90   a piece, metres from the middle, degrees
	add flower-box -1.2 1.4 1.1  size 0.5  paint C0392B
```

A building repeats pieces, so it needs rows and chance:

```
look mountain-hut
	size 12 8                          metres; must fit the numbers in addon.txt
	row log-blank    from -6 -4 0  to 6 -4 0  every 4
	row log-window   from -6 4 0   to 6 4 0   every 4
	add shingle-small 0 0 3.2  stretch 1 1 0.9
	some 60 flower-box -2 4.1 1.1      in 60 of 100 huts, so that each one differs
	one of vane-cock vane-ship         one of these
		at 0 0 6.4
	paint walls one of A8553A 6E7F5C D8C9A3
	lamp 2 4.2 2.3                     lights at night
	smoke 1.5 0 7                      only when it is at work
```

Shapes, for step 3. They are the solids with which all models of the game are made (`Box`, `Lathe`, `Bar`, `Beam`, `Plate`, `Tube`):

```
	shape body
		box   -8 -1.45 1.0   8 1.45 3.6   round 0.08  paint company  metal
		roof  -8 -1.5 3.6    8 1.5 4.2    paint 3A3A3A
		round 0 0 4.2  0.30 0  0.30 0.6  0.36 0.7     a chimney: pairs of width and height
		mirror                             the same on the other side
	wheels 5.8 bogie                       where the wheels turn; two places, before and behind
```

## Rules that keep the game safe and fast

- **Only words and numbers.** No code, no script, no path outside the folder, no material and no binary file. An unknown word is a mistake with its line, as in `addon.txt`.
- **Limits:** 400 pieces in one look (a small house of the game has 33 to 93, without its garden), 20,000 triangles for its shapes, 8 lamps, 4 marks for smoke, 64 looks in one add-on. All of it within the `size`, at most half a metre outside, so that nothing hangs over tracks and streets. All numbers finite.
- **The rules of the game never read a look.** So a look can't make two computers different, and a missing or wrong look only means the picture of `like`.
- **From far away** a building of pieces becomes a simple shape by itself (`JoinFar`). A shape of step 3 is shown up to 1,300 m; beyond that the built-in thing it is `like`.
- **Snow, night and colours of companies** work by themselves, because everything uses `M_Art`.
- **Chance** comes from the seed of the building, so each one stays the same after loading.
- No real brand marks: the window where add-ons are chosen should say so to makers. The game can't check it.

## How it would be made

1. `rvart/look.h`: `ReadLook(text, problems)` and `BuildLook(look, seed, company)`, which gives placements, lamps and marks, as `BuildTown` does. No engine, so it is tested here, also with thousands of damaged texts.
2. Names for pieces and parts: the names of `PieceAt` in small letters with hyphens. They become a promise: a piece may get better, but its name and size stay. Pieces in games of others need that too.
3. A tool for makers, `rvart_look`: `list` draws all pieces with their names on sheets, `show FILE` says what is wrong, and `draw FILE` writes a picture.
4. In the game: a square with an own look asks `BuildLook` in place of `BuildTown`, `BuildStation` or `BuildWorks`, on the same worker. For vehicles the extra pieces move with the body.
5. A small window "Try a look": the model turns on a table, and is read again each time the file is saved. This makes it pleasant, more than anything else here.
6. Step 3 needs a mesh made while the game runs. Unreal can build one from a description (`UStaticMesh::BuildFromMeshDescriptions`, with its fast way for finished games). It then has no Nanite, therefore the limit on triangles. This must be tried in Unreal before step 3 begins; nobody has yet.

## Known limits

- One piece takes one colour. Most vehicles are one large piece, whose colour is that of the company. So step 1 gives a locomotive one new main colour, not a new pattern. More needs models that are cut into parts, or step 3.
- Pieces of walls fit a net of 4 m (industry) or the plans of our houses. Free walls need step 3.
- No moving parts of one's own at first; those of `like` go on moving.

## To decide

- Whether step 1 and 2 are made now, or after the build bars and windows. I recommend after: no add-on can be chosen in the game yet.
- Whether guests get looks of the host without a question, as they get texts and pictures now. I recommend yes, because a look is only text.
