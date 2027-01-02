# Saving and loading

`rv/save.h` turns a whole game into bytes, and bytes into a game. A loaded game goes on exactly as it would have without saving.

## Saving

```cpp
auto frozen = World->Freeze();                 // On the thread of the game: 3 to 7 ms.
// Then on any thread:
SaveCard card;                                 // Name, time, picture and add-ons. Pack() adds company, money, date and size.
std::vector<uint8_t> bytes = Pack(*frozen, card, company, parallel);
std::string problem;
WriteSave(file, bytes, problem);
```

On the largest map, after two years: about 8 MB, 1 s on another thread, and 3 to 5 s to load, most of it for making the map again.

- `WriteSave` first writes a new file, brings it onto the disk (`fsync`, `_commit`), reads it again and compares each byte. Only then the save that was there becomes `<name>.old`, and the new file gets the right name. So a crash or a power cut never costs more than the last save. A save becomes `.old` only when all of it is good: `WholeSave` looks at the seals of all parts and whether each part is there, without making a world of it. A damaged one is replaced, and the older one stays. When the good save can't step aside nothing is replaced, and the new one stays beside it as `<name>.new`.
- `Unpack` also refuses a file in which the rules ask for something that is not there (`rv::MissedHere()`), and one with lines that do not end at their points or have a gap (`Network::Sound()`, with wide limits: only what never was right in any version). The sentence is the same as for a damaged file.
- A file made on purpose can hold right seals and still ask for much more than it is worth, and a guest opens what a host sends. So no tile of the land may come twice or lie more than 1 km outside the map, at most 60,000 tiles may have water of their own or very high cliffs, the unpacked parts together may have 128 MB (the largest world measured has 17), and all lists together 512 MB of memory (43): `Loader::room` counts it, and `LandRoom` counts the land. A new list that is not read through `Archive` must call `Loader::Take` before it asks for memory.
- For saving at regular times: use a few names in turn, for instance `autosave-1` to `autosave-3`.
- After a crash: `Freeze` can fail when the world itself is broken. Then the last autosave remains.

## Loading

```cpp
SaveCard card;
ReadCard(file, card, problem);                 // For the list. Reads only the first part of the file.
ReadSave(file, bytes, problem);
std::unique_ptr<World> world = Unpack(bytes, parallel, problem, progress);
```

- When it gives nothing, `problem` is a sentence for the player. Offer `OlderSave(file)` then. `problem` is empty when `progress` stopped it.
- Everything in the world is new, so draw all land, lines, houses and stations again.
- Undo does not work for what was built before the save.
- `card.add_ons` names the add-ons of a save, for the list. The save holds their texts, so it always opens. Their pictures and sounds may be missing: `Lacking()` says which, see add-ons.md.
- Two worlds with different add-ons cannot exist together. Call `Together::End()` before `Unpack` when they differ, or always.
- The test region, `World(seed)`, cannot be saved: `Freeze` gives null.

In multiplayer the host first gives the command `Settle`. It ends undo for everybody. Then the newcomer gets `Pack(*Freeze())`. Without `Settle` an undo would work on one computer, and not on the other. `rv/multiplayer.h` does all this: see multiplayer.md.

## For who changes the rules

A struct that is saved has one list `Fields`. It is used for the fingerprint, saving and loading.

Version 19 belongs to version 49 of the game: players have games of 1.0 (version 18), so each new field says `a.Since(19, s.field)`, at the end of `Fields`. Version 18 has the history of each company (`Economy::history`; older saves begin it with the news that they still have), how towns lie and exact numbers of towns and industries (`MapChoices::spread`, `town_number`, `site_number`), and the names of real places (30 more in `NameStyle`, so the lists of add-ons have other numbers: `save.cpp` moves those of older saves); older saves get what they had. Version 16 has the year in which a platform was built (`Slab::year`); platforms of older saves get the year of the save. Version 15 belongs to the industries of version 43. Version 14 has what each station earned in this year and the last one, and whether a vehicle loses money (`Unit::losing`). Version 10 stores land in steps and packs everything, see below. Version 8 has measuring of only the rides in a timetable. Version 7 has renewal some months earlier or later, rules only for old vehicles, and groups that stay apart. Version 2 has the kinds of roads and road vehicles. As long as nobody plays with saves that must stay, just change `Fields`. After the first version for players:

1. Add 1 to `SAVE_VERSION` in `archive.h`.
2. Put a new field at the end: `a.Since(2, s.field)`. An older save gives it the value of a new struct.
3. New values of an `enum` go just before `COUNT`. Never change the order.
4. Never remove a field or change its type. Leave it, and stop using it.
5. Keep a save of every version, and add a test that opens it.

The land is not saved, only the choices of the map and what players changed. So the map maker must keep making the same land for the same choices. `Unpack` checks this and refuses a map that differs. Who changes the map maker after the first version for players must add a number to `MapChoices` that keeps the old way.

A new part of the world, such as vehicles, needs one line in `Freeze`, `Pack` and `Unpack`, and a check there that its numbers fit the other parts.

## The file

8 letters `RIVERFLD`, the version (4 bytes), and then sections: 4 letters, size (8 bytes), seal (8 bytes), bytes. The first is the card. Whole numbers are short: 7 bits in each byte, the lowest first. Since version 10 the file is packed already (`Sim/src/squeeze.h`), so packing it once more gains nothing.

Give `WriteSave` the map of the game (`World::Map()`) and the threads as well. Then it first loads the new bytes again, and when that fails it keeps the file that is there and says so.

### Changed land

Nearly all of a large, old world is land that towns have changed. Since version 10:

- Heights that were changed lie on steps of 1/256 m (4 mm), in memory and in the file. A tile of 64 m takes 8 KB in memory, and 4 KB more where a road, track or building keeps the ground. It was 20 KB. Read a tile with `LandTile::Height(i)` and `Keep(i)`; changes are made in a `LandWork`.
- A brush that moves the ground by less than one step moves it a whole step now and then. That comes from the place and the tick (`when` of `Terrain::Apply`), so it is the same on every computer.
- In the file each height is guessed from the ones beside it, once with the map and once without. Only what the better guess is wrong by is written, in as few bits as its chance allows.
- An older save opens as before. Its changed land then goes to the nearest step, at most 2 mm away. All players of a game get that same land from the host.
- Every other part is packed byte by byte, each after what the byte before it makes likely. Only the card stays as it is, so a list of games is quick.

The 32 km world of the year 2020 with 14 rivals (35,600 changed tiles):

| | Version 9 | Version 10 |
|---|---|---|
| File | 197 MB | 49 MB |
| Memory after loading | 1,300 MB | 590 MB |
| Writing, on other threads | 4 to 9 s | 4 s |
