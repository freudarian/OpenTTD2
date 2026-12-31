# A server without a picture

`rv_server` holds a world without Unreal, a window or a player of its own. It opens a saved game or makes a new world, lets players in, saves by itself, and does what its owner types. It is the rules (`Sim/`) and the windows' words (`Ui/`) with a small program around them: `Server/`.

## Building and starting

```
cmake -S Server -B build/server
cmake --build build/server --config Release
rv_server my-server          # the folder; made when it is not there
```

The first start makes a world with the usual choices and writes `server.txt`. Change that file, stop the server with `stop`, move the first saves away when you want another land, and start again.

| In the folder | What it is |
|---|---|
| `server.txt` | The choices of the owner. Each has a line that explains it. |
| `saves/` | The saved games, the same files as those of the game. A save of the game can be put here and the other way round. |
| `addons/` | Add-ons, as in the game. Only those named in `server.txt` count, and only for a new world. |
| `passwords` | Locks made from the passwords. Nobody can read the words back. Only the owner of the file can open it. |
| `start.txt` | Lines that are typed by themselves after each start. Not there by itself. |
| `joins.txt` | The same when somebody comes in. `{player}` is the number of that player, `{name}` the name: `tell {player} Welcome, {name}`. Always use `{player}` for who is meant: somebody can come in with the name "2", and would be taken for player 2. |
| `log.txt` | Everything the server tells, when `Log = yes`. Off, because the chat of the players is in it. Only the owner of the file can open it. |

`rv_server settings my-server` shows every setting of land, towns and rules, as lines for `server.txt`. They are those of the window for a new game, by the same names. They count for a **new** world. A world that runs changes with `set`.

The players start the game and choose "Play together", with the address or from the list at home. For players from outside, the router must let TCP on the port through, or use a VPN (`Docs/connection.md`). Give them an invitation: type `invite` with the address that they can reach.

**Addresses.** The server gives no player the address of another one. With `Players find each other = yes` in `server.txt` those who agree to it get each other's, so that they can go on together when the server stops for good (`Docs/multiplayer.md`).

**The same version.** The server and the game must be made from the same rules. Both have a name for that, calculated from the text of the files in `Sim/include/rv` and `Sim/src`: `Sim/tools/rules_name.cpp` for the server, `NameRules` in `Game/Source/Riverfold/Riverfold.Build.cs` for the game. Before this the name came from the file of the program, so that no other program could ever have the same one. A change in Unreal code or in a window no longer keeps players apart.

## Which world

1. The one behind `Open` in `server.txt`.
2. Otherwise the save that was written last. A damaged one is told and left out, the next one is tried.
3. With an empty folder a new world. When there are saves but none can be opened, the server stops and says so. It never begins a new world over an old one.

Nobody plays at the server, so a new world has no companies until players come. Time stands still while nobody plays (`Pause when empty`). It saves by itself after `Save every` minutes, in `Keep` files in turn, not when nothing happened, and always when it stops: by `stop`, by Ctrl+C, by closing the window and by the end of a service (SIGTERM).

## What the owner types

`help` shows everything, `help ban` one. A name with spaces stands between `"` and `"`. A player or company can also be meant by its number or the first letters of its name.

| | |
|---|---|
| Looking | `status` `players` `companies` `history` `map` `day` `settings` `find` `addons` `saves` `bans` `notes` `version` |
| Talking | `say` `tell` |
| Players | `watch` `move` `remove` `ban` `allow` |
| The game | `pause` `resume` `speed` `set` `rival` `close` |
| The world | `save` `open` `new` |
| The server | `password` `control` `log` `stop` |

- `move anna 2` lets a player work for a company without its password. Only the owner of the server can do that, not a player who looks after the game, and not for a company of the computer.
- `open` and `new` save first. With add-ons, and for `open`, the players must come back: they are told. `new` without add-ons takes them along.
- `new` reads `server.txt` again, so the land can be changed without stopping.

`password game` is asked from everybody who comes in, `password managers` from a player who wants to look after the game from within it, `password control` is for the next part. The server asks for the word on a line of its own and does not show it. For a server without a keyboard: `rv_server password game my-server`.

## Control from outside

Off by itself. With `Control = yes` and a password the owner looks after the server from another program:

```
rv_server control                      # on the same computer
rv_server control 192.168.1.20:28471   # needs "Control from everywhere = yes"
```

It shows what the server tells and types what you type. `leave` goes away, the server goes on. Passwords cannot be changed this way.

- It has its own port, and that is only open for the computer itself (127.0.0.1) unless the owner says otherwise.
- The password never travels. Both sides prove that they know it, like SCRAM, the way that players come in (`Docs/connection.md`). A false server does not learn the password, but it does get a proof with which it can try passwords at home.
- After that every line is sealed with keys that count for this one connection: HMAC-SHA-256 in counter mode to hide it, and another HMAC-SHA-256 over it so that nothing can be changed, repeated or left out.
- The keys of a line come from the lock in the file `passwords`. Who can read that file and has recorded a line can read what went over it. So keep that file as closed as the server makes it, also in a copy.
- After three wrong passwords an address waits, each time longer, up to an hour. For 127.0.0.1 that stays 10 seconds: through SSH the owner has that address too.
- At most eight programs. Who says nothing useful within a minute is gone, and earlier when somebody else calls and all places are taken.

**Advice for another computer:** leave `Control from everywhere = no` and go through SSH: `ssh -L 28471:127.0.0.1:28471 name@server`, then `rv_server control`. Or use a VPN. The sealing is made of well known parts, but nobody else has checked how we put them together, and who records a connection can try passwords at home as long as they like. A password of at least 10 letters is asked for; four or five random words are better.

The line of the players themselves is not hidden (`Docs/connection.md`).

**On the internet:** set `password game` first. Without it everybody who finds the port can come in, and sixteen strangers take all places. Everybody needs the same version of the game as the server. A server on Linux with players on Windows was not tried yet: both sides compare their worlds while they play, so a difference would end the game with a message, not spoil it in silence.

## From inside the game

Off by itself. With `Commands in the game = yes` in `server.txt` and a password for managers, the owner can play along and type the same commands in the console of the game:

1. "Tools for makers" on in "Your choices". The key left of the 1 opens the console ([makers.md](makers.md)).
2. `server password`. The next line is the password: it is shown as dots, and does not go into the lines above, the file of the console, the arrows or a report.
3. `server help`, `server players`, `server set Interest 4%` and so on. The answer comes in the same panel, only for who asked.

- The owner sees at the server, and in `log.txt`, who typed what: `Anna (3) > remove bert`. Also who became a manager, and who gave a wrong password, with the address.
- After two wrong passwords an address waits, each time longer, up to a minute. This is the same count as for the password of the game.
- `password`, `control`, `log`, `stop` and `move` only work at the server itself, or with control from outside (not `password`). They would shut the owner out, or let somebody into the company of others. `players`, `ban` and `bans` leave out the addresses: `bans` gives numbers, and `allow 1` lets the first one in again.
- After `save`, `new` and `open` a manager in the game waits a minute, and together they can make 20 saved games while the server runs. So nobody fills the disk from inside.
- Another password for managers ends the rights of everybody who had the old one.
- The line of a player is encrypted (`connection.md`). The server keeps its lasting key in the file `computer key`: keep it when the server moves, or players are told that another computer answers. The command `invite`, with the address that players can reach, gives one word for them.
- A game that somebody hosts from the picture takes no such lines: that player has the windows.

## For who builds on it

- `Server` (`rvserver/server.h`) knows no screen and no keyboard: `Begin`, then `Update` sixty times in a second, `Type`, `Fresh`. The tests run it in the same way as `main.cpp`.
- `online::Host` with an empty name is a host that nobody plays at. New for this: `Host::Locks` (locks instead of words), `Manage::What::Seat` (`move`), `Host::AddressOf`, `Host::on_line`, `Answer` and `on_note` (commands from inside the game), and `Wire::Listen(port, true)` for only this computer.
- `rvui/typed.h` finds settings by their names: `TypedOf`, `SetTyped`.
- Two worlds with different add-ons cannot exist together, so `open` ends the old one before the new one is read. When that fails, the newest save is opened.
- What the server tells is English only, for now.
- Tests: `Server/tests/server_test.cpp`, in six parts, with real connections. Not tried: Windows and macOS, a player in Unreal, more than three players, a server that runs for days.
