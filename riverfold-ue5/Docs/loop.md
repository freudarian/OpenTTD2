# A whole evening

`rvui::GameLoop` (`Ui/include/rvui/loop.h`) is the part between the game and the rules that needs no pictures: the menu, "Continue the last save", a new game, loading, saving, open to others, joining, leaving and quitting. It holds the one `Together` (together.md). The game keeps one `GameLoop` as long as the program runs, also when another world comes.

## The example

```cpp
rvui::GameLoop loop({Version, SavesFolder, AddOnsFolder, Threads, [] { return SmallPng(); }});
loop.together.done  = [](const auto &c, const auto &r, bool mine) { DrawAgain(r.tiles); };
loop.together.files = [](const std::string &addon) { LoadPictures(addon); };
loop.together.Recall(ReadFile("player"));
loop.Start();                                   // The menu, with the newest saved game behind it.

/* Each frame, on the thread that owns the world. */
loop.Update(RealSeconds);                       // Instead of World::Step.
if (loop.Number() != Drawn) { Drawn = loop.Number(); DrawEverythingAgain(loop.Now()); } // May be null.
GameLoop::State is = loop.Is();                 // is.covers: the loading screen with is.text and is.done. is.saving: a small sign.
for (GameLoop::Message m; loop.Take(m);) ShowSentence(m.text, m.good);
for (rvui::Ask a; loop.Take(a);) OpenWindow(a); // The password of a game, who is here.
if (loop.InMenu()) DrawMenu(loop.Offers());
if (loop.MayClose()) CloseTheProgram();
```

| Button or key | Call |
|---|---|
| Continue the last save | `Continue()` |
| New game | `New({map, settings, towns, addons})` |
| The list of saved games | The window `Saves` from `Make(ask)`. An own list: `Saves()`, `Load(file)`, `Over(file)`, `Rename(file, name)`, `Remove(file)` |
| Every window | `Make(ask)`, in the place of `together.Make(ask)` |
| Another preference | `Likes(taste)`, at the start as well |
| Save | `Save()`, or `Save(name)` |
| F5, F9 | `QuickSave()`, `QuickLoad()` |
| Escape, when no window and no tool is open | `Escape()` |
| Save and quit | `Quit()`, and close the program when `MayClose()` |
| Open to others, join, leave | `Host()`, `Join(address)`, `Leave()`. The window `Play` does the same through `together` |
| Stop, on the loading screen | `Cancel()` |
| Everything that is built or changed | `Do(command)` |

## What it takes care of

- **Continue** goes straight in when the newest saved game lies behind the menu and nothing has happened in it, also right after saving. Clicked while it still loads, the player comes in as soon as it is there. It is never loaded twice.
- Behind the menu the world of the player stands still, except when others play in it. Before anybody has begun, a copy of it goes on there: see "The show behind the menu".
- Nobody waits for the disk. Worlds are made and loaded, and files are written, on threads of their own. The world that was there stays until the new one is ready. Files are written one after the other, and loading waits for a save that is on its way.
- Before another world comes, the one of now is saved by itself when something has happened in it. There are such places (`autosave-1` and further), used in turn, also now and then while playing. The player chooses how many (usually 3) and how often (usually every ten minutes, or only when a game is left).
- No world is lost because of another one. When a place of the game itself (`autosave-`, `quick`, `last game`) holds the newest game of another world, that one first gets a file of its own, "Last game of Northam Railway, 3 March 1950" (`SavedGame::put_aside`), as old as it was. One for each world; the older one goes when a newer one of that same world comes. With a name of the player it is the player's. Not kept by itself: a world in which nobody ever gave a command (`SavedGame::idle`). Who loads an older save of a world and goes another way gets a world of its own (`SavedGame::began`), so that neither way hides the other; a way of less than three minutes is not kept. Beside each save, `.world` tells all of this. A game that can't be put aside, because the disk is full, is not written over either: then saving fails, with a sentence.
- A damaged file: the one before it (`.old`) comes instead, with a sentence. When the program starts and that is damaged too: the next newest game, and at last the first game.
- When saving fails while quitting, the program stays open and says so. `Quit()` again closes it without saving.
- A world with other add-ons can't exist beside the one of now. So that one is saved and goes first, and comes back when the new one fails.
- After somebody else's game the own newest one lies behind the menu. When the host has gone, the window `Play` opens once: come back, or go on alone.
- Another name: the file goes along and keeps its age, so "Continue" still takes the newest game. A save by itself that gets a name is not overwritten any more.
- File names: signs that Windows does not allow become spaces, and games with different names never get the same file. Beside a save, `.players` holds the company of the player and who plays which company.
- Nothing of the player is ever written over without a question. `Save(name)` and `Rename` refuse a name that is there already, also in other letters (use `Over(file)` after asking, as the window does). A player who calls a game `quick`, `last game` or `autosave-1` gets another file, `Game quick`. Whether a file is there is asked of the disk, so "Zürich" and "ZÜRICH" are two files on Windows too.

## The show behind the menu

After the start the camera travels behind the menu ([cameras.md](cameras.md)), and vehicles drive there. Yet "Continue" must go straight into the game as it was saved: same day, same money, same place. So a second world lives there:

- The thread that loads the newest saved game also takes a `Frozen` of it. Another thread makes a world from that with `rv::Thaw` (a third of a second on the largest map, nobody waits). The two share streets, land and woods, so it costs little memory.
- `Seen()` is that copy as long as the menu is open and nobody has begun. **Draw `Seen()`; everything else about the game is `Now()`.** `Now()` makes no step, so nothing is saved and `Touched()` stays false.
- "Continue", another game, joining somebody or quitting ends it in the next `Update`: `turned` tells which land differs, and the old copy stays ten seconds for threads that still read it. `Number()` stays the same, so nothing is loaded.
- After an hour it stands still. In the menu of a game that has begun there is no show: there one sees the own game, paused.
- In Unreal: `Turning` changes `FRvShared::World`, and `TakeStep` looks at everything anew (`bTurned`). The newspaper does not read the copy. Tests have no menu, so no show. Off: `-RvNoShow`.

## Threads

All calls are on one thread at a time. That may be a worker: where the game now makes `World::Step` beside a frame, call `Update` there, and give commands and buttons before it starts or after it is done. `Setup::parallel` is also used by the thread that loads, so it must allow two callers. Keep no pointer to `Now()` from one frame to the next.

A picture that reads the land on threads of its own must know in time that the world goes:

- `loop.Steady()`: the next `Update` cannot bring another world. Only then, and when it is not `Still()`, may `Update` run beside the picture. Otherwise call it on the thread of the picture.
- `loop.together.leaving`: called just before the world goes, while it still exists. Stop or wait for everybody who reads it, and forget it. After it `Number()` changes.
- `loop.together.answered(number, result)`: for a guest, what became of the command with the number that `Do` gave.

`TestBeside` in `Ui/tests/evening.cpp` does all this with three threads.

## In Unreal

Written on 2026-12-30, never built. `URvEvening` (`RvEvening.h`), the game instance, holds the `GameLoop` as long as the program runs. `ARvWorld` belongs to one level and only looks at its world. When the world goes, `ARvWorld` lets go of it, and when the next one is there it opens the level again. Everybody else reaches the loop through `ARvWorld::Loop()`, which first waits for the step that is under way, or reads `URvEvening::Now`, a copy that never waits.

## Taking it over in small steps

The order for a game that has its own loop:

1. Make the `GameLoop` in something that lives as long as the program, such as the game instance. Give it the world that the game has made: `loop.together.Begin(std::move(world))`. Replace `World::Step` by `loop.Update`, and `World::Do` by `loop.Do`.
2. Saving: `Save`, `QuickSave`, `Quit`, and take away the own autosave.
3. Starting: `Start()`, `Continue()`, `New()` and `Load()` in place of the code that makes the world. When `Number()` changes, draw everything again, or open the level again: the `GameLoop` still has the world then.
4. `Host`, `Join` and `Leave`, with the windows of together.md.

The files stay where they are: the same folder, the end `.riverfold`, and the names `autosave-1` to `-3`, `quick` and `last game`.

## Tested

`Ui/tests/evening.cpp` clicks through whole evenings without pictures: three evenings alone, with a damaged file and a full disk; two players over a real line inside one computer, with a password, a guest who leaves and comes back, and a host who quits; games with other add-ons one after the other; the window for saved games; steps beside a picture that reads the land all the time; and somebody who clicks on everything in any order. Not tried: inside Unreal.
