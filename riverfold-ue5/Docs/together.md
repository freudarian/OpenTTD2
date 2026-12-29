# Playing together

`rvui::Together` (`Ui/include/rvui/together.h`) is the whole of it: a game alone, open to others, or as a guest, with its four windows. The game keeps one for as long as the program runs, also for a game alone, so there is only one way for commands. How the line works, and how to try it without Unreal: connection.md. The rules behind it: multiplayer.md.

## For the game

```cpp
rvui::Together together(Version, Threads);     // Version: changes with every commit of the rules.
together.Recall(file);                         // The player's name, choices and tickets.
together.tell  = [](std::string text) { ... };            // A sentence on the screen.
together.fresh = [] { ... };                              // Another world: draw everything again.
together.done  = [](const auto &c, const auto &r, bool mine) { ... }; // After every command of everybody: draw r.tiles again.
together.keep  = [](auto frozen, auto book) { ... };      // Save on another thread. The book goes beside the save.
together.Begin(std::move(world), company, book);          // A new or a loaded game.
```

1. Each frame `together.Update(real seconds)`: also in the menu, with a pause and without the focus. It makes the steps of the world, so `World::Step` is never called by the game.
2. Every command goes through `together.Do(command)`, never `World::Do`. In one's own game the result is there at once. As a guest `sent` is true and the result comes with `done`: until then draw what stands in `Hoped()` as if it were built.
3. Draw `together.Now()`, asked again in each frame, with `Between()` as the part of a step that has passed. It is null in the main menu and changes when another world comes.
4. `Pause`, `Speed` and `Save` for the buttons on the screen. For a guest they only work with the right to look after the game.
5. All windows through `together.Make(ask)`. It also makes the ordinary ones. `Play`, `Players`, `Chat` and `HouseRules` exist only there, and their clicks have `Act::run`: call it first. `Play` also works in the main menu, without a world.
6. `Unread()` for a number on the chat button, `Status()` and `Progress()` for the picture while joining.
7. Write `Remember()` to a file when the program ends and after each click in these windows. It has no passwords. It has the tickets with which somebody comes back as the same player, so it is not for others.

All calls are on the thread of the game, and callbacks come from inside `Update`, `Do` and `Begin`. Don't call `Begin`, `Join` or `Leave` from a callback.

## What a player sees

- **Play together**: open the own game (name, password, number of players, port), games found at home, an address, and where one has been before. While joining: the password, how far loading is, and why it ended. After a broken line one can come back, or go on alone with the world as it was.
- **Players**: who is here, their company and delay. Whisper, mute, invite. For who looks after the game: only watch, remove, ban. Below: companies to join, starting one, watching, and who may join the own company.
- **Chat**: to everybody, the company or one player, and pointing at a place.
- **Rules**: pause, speed, saving, limits, empty companies, passwords, banned addresses.

Joining keeps the own game waiting until the other world is there. Then `keep` is called for it, so nothing is lost.

## Tested

`Ui/tests/play_windows.cpp` plays two copies over a real line inside one computer, only with the buttons of these windows: a wrong password, joining, a company with a door, chat, rights, pause, equal worlds, coming back, and going on alone. Not tried: two real computers, and inside Unreal.
