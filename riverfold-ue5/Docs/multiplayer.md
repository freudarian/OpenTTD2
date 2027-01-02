# Several players in one world

`rv/multiplayer.h` lets several copies of the game share one world. It knows no network. Unreal gives it lines that bring bytes to the other side.

One computer is the host. It puts all commands in order and sends them, together with the steps between them. Everybody carries out the same commands at the same place in the row. So a hundred trains cost nothing on the line, only what people do.

## What Unreal must give

For a game at home `rv/wire.h` gives the line and finds games. See connection.md, with the exact list, a program to try it on two computers, and what is needed for the internet.

- **For each guest a line** that brings all bytes, in order, both ways. How they are cut on the way does not matter. `send` may never wait.
- **Encryption** of that line. `Wire` does it (see `connection.md`, "Nobody listens in"). With another line, use what that has for it, not something of our own.
- **Connected** with the address of the other side, and **Gone** when the line breaks. The address slows down who tries passwords, and is used for bans.
- **`Update`** each frame with the seconds since the last time, on the thread of the game.
- **`Aside`**: a way to run long work on another thread (making the copy, loading it, passwords). The game may not end before that work is done.
- Room for the copy of the world when somebody joins: a few MB for 16 km, about 50 MB for a full world of 32 km after 70 years.
- Finding a game: an invitation, and passing through home routers (`connection.md`, "Outside the home").

## The host

```cpp
Host host(std::move(world), GameVersion, "Joris", {send, close}, parallel, aside);
host.Password("river");
host.on_done = [&](const Command &c, const Result &r, uint32_t) { /* redraw r.tiles, for commands of everybody */ };
// Each frame:
host.Update(seconds);
Draw(host.Now(), host.Between());
// What the player does:
Result r = host.Do(command);
```

A game for one player can also be a `Host` without guests. Then others can join at any time.

- `GameVersion` must differ when the rules differ, for instance the number of the commit. Others are refused with a sentence.
- With an empty name nobody plays at the host. Then the host only runs the world.
- `on_keep` comes every ten minutes (`HouseRules::keep_every`) with a frozen world and the book. Write both. `Recall(book)` brings back players, companies, doors, passwords and bans. The book does not belong inside a save, because people give saves away.
- `Look(Manage)` removes and bans players, lets them only watch, closes companies, pauses, sets the speed (25 to 1000 per cent), saves, begins again and changes the `HouseRules`. Who gives the password of `ManagerPassword` can do the same as a guest, also from another program.
- `Change(world)` puts everybody in another world.

## A guest

```cpp
Guest guest(GameVersion, "Anna", send, parallel, aside, own);
guest.on_new_world = [&] { /* draw everything again from guest.Now() */ };
guest.Update(seconds);                  // Each frame.
Draw(*guest.Now(), guest.Between());
uint32_t number = guest.Do(command);    // Asks the host.
```

- `Stands()`, `Text()` and `Progress()` say what happens while joining, and why it ended.
- **What I do feels immediate:** `Do` only asks. Until `on_done` comes with the same number, the command stands in `Hoped()`. Draw its draft as if it were built. When the host says no, `on_refused` comes with the reason. When the world says no, `on_done` has a `Result` that is not ok.
- `own` is the lasting key of this computer (`secret::RandomKey()`, once). Keep it: with the same key somebody comes back as the same player, with the same company, also when the line breaks while joining or the host goes on from an older save.
- **How the host knows somebody:** each game gets another key out of the lasting one (`KeyFor`), so nobody sees that it is the same player elsewhere. The guest sends the open half, and signs the question of the host together with the mark of this one line (`WhoFor`). The secret half never leaves the computer. A host can do nothing with a signature: on another line, in another game or a second time it is wrong.
- A guest first watches. `Do(StartCompany)` starts a company, `Join(company, password)` joins one, `Join(0)` watches again. Whoever started a company that still exists cannot start another one: they join it again, or the host closes it.
- The list of players (`People()`, `Room()`) can be a moment earlier than the world: look up a company before you use it.
- After a broken line `Again()` knocks as the same player on a new line, and the last world stays in `Now()`. The host keeps the last two minutes (at most 16 MB): the guest says which `Go` came last, gets the rest (`Resumed`), sends again what never arrived, and goes on with the same world. Undo stays too. After a longer break, or when the host has another world, the whole world comes, and the player hears that the last things did not arrive. `rvui::Together` calls it by itself.
- When something is refused where another player built in the last five seconds, the reason begins with that name: "Anna was building here just before you."
- `on_new_world` can come again later: when the worlds became different, or when the host began another one. Never keep pointers into the old world.

## Together and against each other

- Several players can work for one company. They have the same money and rights. `History()` tells who did what. Undo is for each player.
- A company is open, has a password, or only lets in who is invited. That last one is the standard. Whoever was in it can come back, unless the host made them watch.
- The host puts the player and the company into each command, so nobody can act for somebody else. The world itself checks what belongs to whom.
- `ForHost(command)` tells which commands only the host may give.
- When somebody joins, undo ends for everybody (`Settle`), because the newcomer does not know what there was to undo.

## When the host stops for good

Each guest has the names, the companies and the open keys of everybody (`Heirs`), so with `Guest::Book()` any of them can go on as the host. Each game has a number that stays the same (`Host::Game()`), and the host says it first. So a player who comes to that game at another address has the right key, and gets the own company back. The first host too: `Host::Own` gives that player a key like the others. A name alone gives nothing: that player watches, and the host can give a company in the window Players.

Passwords of companies do not travel, so those companies only let in who was in them. The password of the game stays the same, because everybody knows it. Whoever goes on as the host learns nothing that opens a company in the first game, but decides everything in the new one. So go on with people you trust.

**The others follow by themselves** (`Together::Follow`, `Together::GoOn`):

- **Nobody's address is given away without a yes.** In the window "Play together" a guest finds "Let the others find you", with the question whether everybody in this game may have the internet address. It is off in each new game and can be ended again. Only then the guest says at which port it would open a game, and the mark of its line (`Guest::BeFound`). The host adds the address that it sees, and gives that to the players of this game only, only while somebody is here. A saved game or the book never holds it. The address of the host itself everybody knows already.
- A host can also give out none at all (`Host::introduces`). A server without a picture does so by itself: `Players find each other` in `server.txt`.
- **Who can go on is tried before the host stops.** While a guest who agreed is in the game, its computer listens at that port and sends everybody away. The host calls there once after each arrival (`Wire::Dial` with the mark of that guest, so another computer behind the same router does not count) and tells everybody with the address (`Heir::way`). Then the window says whether this computer can be reached, the host sees who could go on, and when the host has stopped the others read who is the best choice. It is what the host sees: somebody in the same home as the host can be reached from there, but perhaps not from outside. A server without a picture tries it in the same way.
- When nobody can be found, the window says so in one sentence. Somebody can still go on, and send an invitation.
- When the host has stopped, a player may choose "Follow the others" or "Go on as the host". Following asks once for each game, because the next host sees one's address. Who agreed before follows without a question, also 20 seconds after a host has vanished without a word.
- Who follows calls the last host, the others and the games open at home in turn, a few seconds each, for five minutes. The mark has to be right, and the number of the game too (`Guest::Again(true)`): another game of the same player is not meant. The last world can be seen meanwhile.
- **A router in the way:** a computer cannot know whether a silent address is a router or somebody who does not go on. So after 30 seconds the followers read both, with the advice to go on themselves. Who went on reads after a minute that nobody has come, with the number of the port. Who follows then finds the next one by itself. The one whom nobody could reach comes with an invitation.
- The mark of a line is the same in all games, so players who meet in two games could see that somebody is the same. That is so with an invitation too.

## The same world

Twice in a second the host sends the fingerprint of a small piece (`World::Piece`), and all pieces have their turn in 48 seconds. Money and trains come back much more often. A guest whose piece differs gets the world again by itself, and `Report()` has a text for the makers. The fourth time within ten minutes the guest is asked to leave. This should never happen: when it does, a rule depends on something that is not in the world. See borders.md.

## Files of add-ons

The texts of add-ons, and the stories and rivals that players wrote, are part of the world. So a guest gets them with the copy, checked like any other save. Pictures, sounds and languages are only for the picture. They go separately, and only when the guest asks:

- `Host::Give(StockOf(folder, used, left))` offers them. Each guest hears the list with sizes and fingerprints.
- `Guest::Offered()` is that list, `Fetch(numbers)` asks for some, `on_file` gives each one, for `PutFile`.
- They come beside the game with at most 1 MB in a second, never while the world is loading. Each file goes to a guest once in a visit.
- `Guest::on_room` comes before a world with other add-ons is loaded. The game must give up its own world then, because two with different add-ons cannot exist together.

`rvui::Together` does all of this.

## Strangers

- Files of add-ons: only what the text of the add-on names, inside its own folder, never through a link and never over a file that is there. Only .glb, .png, .jpg, .ogg, .wav and .txt whose content begins as it should, and models without links to other files. At most 16 MB each, 128 MB and 400 files together. The fingerprint finds damage. It does not prove who made a file: that takes an encrypted line and a host whom one trusts. **For the picture:** the libraries of Unreal that read these files must still expect damaged ones.

- A message that cannot be read, is too large, or comes at the wrong moment ends the line. Texts must be good UTF-8 without hidden signs. No list has more than 400 parts.
- Commands wait in a row for each player, and everybody has a turn. The host works at most 15 ms on them in a frame, and a quarter of a second in each second for one player.
- Two wrong passwords are free. After that an address waits longer each time, up to a minute.
- Passwords use PBKDF2 with 600,000 rounds, and the exchange of SCRAM (RFC 5802): both sides prove that they know the password, and nobody who listens can use the answer again.
- Who says nothing for 15 seconds is dropped. In the first minute after loading it may take 60 seconds, because a slow computer is busy with the picture. Who is more than 20 seconds behind and comes no nearer gets a warning, and has to leave after a minute. Whoever comes nearer may stay, however long it takes. Loading only ends when nothing has arrived for ten minutes.

## Trying it

`online_test` runs a host and guests in one program, with slow lines that cut everything in odd pieces: `join`, `companies`, `trouble`, `broken`, `strangers`, `together`, `nonsense` (thousands of commands with impossible values) and `large`. `online_wire` and the program `rv_together` use a real line (connection.md). Two real computers have not been tried yet.
