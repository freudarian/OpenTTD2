# Languages and add-ons in the game

What is on this computer, what the player chose, and how every text gets its language. The windows themselves are in [windows.md](windows.md), the texts of add-ons and languages in [add-ons.md](add-ons.md).

## Folders

| Where | What |
|---|---|
| `AddOns` beside the program | One folder for each add-on. `dev.sh package` puts the example there once and keeps everything that the player added. |
| `Saved/AddOns` | The same, for where Windows lets nobody write beside the program. |
| `Game/Content/Languages` | One `.txt` for each language of the game itself. They go into the package as plain files. |
| `Saved/AddOnLists` | Lists of add-ons that the player kept. |
| `Saved/finds.txt` | What came from the web: [finds.md](finds.md). |

In the editor the first one is `riverfold-ue5/AddOns`. The folders are read when a language is used, and again whenever a window of the shelf opens, so nobody has to start the game again. What cannot be read stands in the log, after "Riverfold shelf:".

A language of an add-on is added to the language of the game with the same key. The game comes first, then the add-ons.

## Without Unreal: `rvui/shelf.h`

`ReadShelf`, `KeepList`, `TongueOf` and `KeyOfTongue`, `DrawnAs` and `Speaker`. Tests: `ui_shelf_read`, `_lists`, `_choice`, `_speak`.

A list without a name cannot be read again. So the choice of the last time is kept as `PresetOf(shelf, ask, "last")`.

## In Unreal: `RvShelf.cpp`

**Written on 2026-12-30 on claude/project-thread-ofuxlb, but never built in Unreal.**

- **Every text on the screen goes through `ARvHud::WriteText` and `GetTextSize`.** They stand before those of the engine and say the text in the language of the player. New windows need nothing for it.
- A text that is cut or put together needs `RvSay` before that, or the pieces are looked for and not the sentence. `RvSay` puts a sign in front that nobody sees, and a text with that sign is never translated again.
- `RvAsIs` is for names of towns and for what the player typed.
- `RvOwn` is for sentences of the rules that the game shows by itself: in the language of the player, and with money, units and dates as the player likes them. In a language the translation does both (`rvui::Finish`), in English `RvStyled` does it. `RvRestyle` is called after another style.
- **The first start** takes the language of the computer when there is one (`RvFirstTongue`, with `-RvLanguage=` a test chooses itself). Who played before keeps what they had. With the language come its money and numbers, unless the player chose others.
- `RvWithKey` says the words by itself.
- In English none of this costs anything.
- The font of the engine has Latin, Greek and Cyrillic letters. Chinese, Japanese, Korean and Arabic need another font.

**Windows of the shelf.** `ShowShelf(window)` opens `Languages`, or `NewGame`, `AddOns` and `Settings` for the next game. A window that is opened from one of them belongs to the shelf as well, and after a click all of them are made again, because they show the same choices. Such a window has `FPane::bShelf`: it is made by `RvShelfSheet` and not by a world, and its commands go to `ShelfDo`. Buttons: "Language" in the main menu and in the window "Game", "Add-ons" and "All rules" in the window for a new game. "Add-ons" in the window "Game" shows those of the game that runs, and that one comes from the world.

**The window for a new game** (`rvui/start.h`). Its choices are `RvShelf().map`, `.settings` and `.towns`: a click gives `Act::map` or commands for `Do(shelf, ...)`, and "Start" gives `Act::start`. The small map is a `Sketch`. After the first one `WatchSketch` also makes `RvShelf().lands`, the small pictures of the ready-made lands, once in about 2 seconds; until then the buttons have icons. `WatchSketch` draws the sketch in the background whenever `KeyOf(shelf.map)` is another number than that of the picture, and stops one that nobody waits for: 0.1 seconds for 4 km, 0.6 for 16 km and 2.6 for 32 km on four cores. Until then the old picture stays. It is made by the same code as the land of the game, so the towns and rivers are really there. A window with a picture of its own is a `View` with an `image`: `DrawImage`.

**A new game** takes `NextWorld(RvShelf(), RvChosenAddOns())` and calls `RvUseAddOns(true)` before the map is made. When the add-ons do not work together, the game begins without them and says why. `Setup` waits up to one second until the world before is gone, because two worlds with other add-ons cannot exist together.

**Pictures.** Something of an add-on is drawn as the built-in one that it is like: `RvDrawn(Good::Train, model)` for vehicles, `LikeOf` for all others. Never go straight from a number of the rules to `art::Car`, `art::Road`, `art::Boat`, `art::Plane`, `art::Town`, `art::Trade` or a style of a bridge. Before this, buses of add-ons were not drawn at all, and ships and aircraft read behind the end of a list. Models and sounds of add-ons themselves are not read yet.

## For tests

`-RvLanguage=nl` begins in a language. `-RvFresh -RvUse=alpine-valley` begins a new world with one add-on. `-RvAddOns=folder` names another folder. `-RvKeys` clicks through both windows.

## For translators

`python3 Scripts/words.py` writes every sentence of the rules, the windows and the game: about 6,000. `python3 Scripts/words.py nl.txt` writes only what is not in that file yet.
