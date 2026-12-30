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

On the largest map, after two years: 26 MB, 0.7 s on another thread, and 3.2 s to load, most of it for making the map again.

- `WriteSave` first writes a new file, and then gives it the right name. The save that was there becomes `<name>.old`. So a crash or a power cut never costs more than the last save. A damaged file never takes the place of a good one.
- `Unpack` also refuses a file in which the rules ask for something that is not there (`rv::MissedHere()`), and one with lines that do not end at their points or have a gap (`Network::Sound()`, with wide limits: only what never was right in any version). The sentence is the same as for a damaged file.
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

Version 8 has measuring of only the rides in a timetable. Version 7 has renewal some months earlier or later, rules only for old vehicles, and groups that stay apart. Version 2 has the kinds of roads and road vehicles. As long as nobody plays with saves that must stay, just change `Fields`. After the first version for players:

1. Add 1 to `SAVE_VERSION` in `archive.h`.
2. Put a new field at the end: `a.Since(2, s.field)`. An older save gives it the value of a new struct.
3. New values of an `enum` go just before `COUNT`. Never change the order.
4. Never remove a field or change its type. Leave it, and stop using it.
5. Keep a save of every version, and add a test that opens it.

The land is not saved, only the choices of the map and what players changed. So the map maker must keep making the same land for the same choices. `Unpack` checks this and refuses a map that differs. Who changes the map maker after the first version for players must add a number to `MapChoices` that keeps the old way.

A new part of the world, such as vehicles, needs one line in `Freeze`, `Pack` and `Unpack`, and a check there that its numbers fit the other parts.

## The file

8 letters `RIVERFLD`, the version (4 bytes), and then sections: 4 letters, size (8 bytes), seal (8 bytes), bytes. The first is the card. Whole numbers are short: 7 bits in each byte, the lowest first. The bytes can be made about half as large with a general way of packing, which Unreal has; put that around the whole file, but leave the card readable.

Give `WriteSave` the map of the game (`World::Map()`) and the threads as well. Then it first loads the new bytes again, and when that fails it keeps the file that is there and says so.
