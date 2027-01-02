# Playing together

`rvui::Together` (`Ui/include/rvui/together.h`) is the whole of it: a game alone, open to others, or as a guest, with its four windows. The game keeps one for as long as the program runs, also for a game alone, so there is only one way for commands. How the line works, and how to try it without Unreal: connection.md. The rules behind it: multiplayer.md.

## For the game

```cpp
rvui::Together together(Version, Threads);     // Version: changes with every commit of the rules.
together.Recall(file);                         // The player's name, choices and lasting key.
together.tell  = [](std::string text) { ... };            // A sentence on the screen.
together.fresh = [] { ... };                              // Another world: draw everything again.
together.done  = [](const auto &c, const auto &r, bool mine) { ... }; // After every command of everybody: draw r.tiles again.
together.keep  = [](auto frozen, auto book) { ... };      // Save on another thread. The book goes beside the save.
together.shelf = folder;                                   // With one folder for each add-on. Before Begin.
together.files = [](const std::string &addon) { ... };     // A host gave pictures and sounds: load them.
together.Begin(std::move(world), company, book);          // A new or a loaded game.
```

1. Each frame `together.Update(real seconds)`: also in the menu, with a pause and without the focus. It makes the steps of the world, so `World::Step` is never called by the game.
2. Every command goes through `together.Do(command)`, never `World::Do`. In one's own game the result is there at once. As a guest `sent` is true and the result comes with `done`: until then draw what stands in `Hoped()` as if it were built.
3. Draw `together.Now()`, asked again in each frame, with `Between()` as the part of a step that has passed. It is null in the main menu and changes when another world comes.
4. `Pause`, `Speed` and `Save` for the buttons on the screen. For a guest they only work with the right to look after the game.
5. All windows through `together.Make(ask)`. It also makes the ordinary ones. `Play`, `Players`, `Chat` and `HouseRules` exist only there, and their clicks have `Act::run`: call it first. `Play` also works in the main menu, without a world.
6. `Unread()` for a number on the chat button, `Status()` and `Progress()` for the picture while joining.
7. Write `Remember()` to a file when the program ends and after each click in these windows. Set `together.file` to the full name of that file: the window "Play together" tells the player to keep a copy of it, because the companies in the games of others hang on it. It has no passwords. It has the lasting key with which somebody comes back as the same player in every game, so it is not for others.

8. Before loading a game or beginning a new one with other add-ons: `End()`. It lets `keep` save the own world and drops it, so that `UseAddOns` and `Unpack` can work. Keep no pointers into the world, and no `Frozen` world is needed for that.

**Add-ons.** When a guest joins a game with other add-ons, the own world is packed, saved with `keep`, and dropped: `Now()` is null until the other one is there, or until the own one returns because joining failed. `fresh` comes each time. When pictures or sounds are missing, `tell` says so, at `Begin` too, and the windows `Play` and `AddOns` show which. As a guest there is a button to get them from the host, with the size. Nothing comes without that click. The files stay in the folder `key-fingerprint` for the next time.

All calls are on the thread of the game, and callbacks come from inside `Update`, `Do` and `Begin`. Don't call `Begin`, `Join` or `Leave` from a callback.

## What a player sees

- **Play together**: open the own game (name, password, number of players, port), games found at home, an address, and where one has been before. While joining: the password, how far loading is, and why it ended. After a broken line the guest comes back by itself, for five minutes, and sees the last world meanwhile. `Status()` says so, and after four seconds without a word from the host also how long it has been silent. When the host has stopped, there are the buttons "Come back" and "Go on alone". Whoever goes on alone can open that game to the others: each of them, and the first host, finds the own company there.
- **Public games**, in the same window: "Open to everybody" puts the own game on a list, "Show public games" shows the list (connection.md, "The public list"). Private is the standard.
- **Players**: who is here, their company and delay. Whisper, mute, invite. For who looks after the game: only watch, remove, ban. Below: companies to join, starting one, watching, and who may join the own company.
- **Chat**: to everybody, the company or one player, and pointing at a place.
- **Rules**: pause, speed, saving, limits, empty companies, passwords, banned addresses.

Joining keeps the own game waiting until the other world is there. Then `keep` is called for it, so nothing is lost.

## Tested

In the game itself, with two programs, the real mouse and the real keys: `Scripts/dev.sh together`, see "The checks by themselves" in Docs/next-build.md.

`Ui/tests/play_windows.cpp` plays two copies over a real line inside one computer, only with the buttons of these windows: a wrong password, joining, a company with a door, chat, rights, pause, equal worlds, coming back, and going on alone. `play_windows files` starts a host as a program of its own, with an add-on that the guest does not have. `play_windows public` opens a game to everybody, with a pretended list, and two strangers find it. Not tried: two real computers, and inside Unreal.
