# The connection between computers

A game can also run on a server that nobody plays at: `Docs/server.md`.

`multiplayer.md` needs a line for each guest that brings bytes, complete and in order. `Sim/include/rv/wire.h` is such a line, encrypted, at home and outside. So for the first game on two computers, Unreal has to provide very little.

## Try it without Unreal

`rv_together` comes out of the normal CMake build. Both computers need the same commit.

```
rv_together host 5 8          first computer: 5 minutes, a region of 8 km
rv_together find              second one: shows the address
rv_together guest 192.168.1.20
```

The guest starts a company, builds roads and tracks, and talks. At the end everybody stands still, and the host prints whether the worlds are equal (`ok` or `FAIL`, also as the result of the program). A Windows computer and a Linux or Mac computer may play together: that is even a better test.

Windows asks at the first start of the host whether the program may use the network. Say yes for private networks. It needs TCP and UDP 28470.

Done so far: a host and two guests as three programs on one Linux computer, worlds equal. **Two computers have not been tried.** The Windows code was tried with Wine (built with MinGW), not yet with this version on Windows itself. There `wire_test` prints each step of a call to a closed game with the codes of the system; `Wire::Tell` and `Steps` do that in any program.

## What Unreal must provide, for a game at home

The class `rvui::Together` (together.md) does all of this list except the first line, `Aside` included. The game only calls its `Update`, sends commands through its `Do`, and writes what `keep` and `Remember` give to files. The list says what happens inside, and what to look at when something goes wrong.

| What | How |
|---|---|
| The source | `wire.cpp` compiled into the game, like the other files of `Sim/src`. It uses the sockets of Windows itself, so on Windows put `Windows/AllowWindowsPlatformTypes.h` before it and `Windows/HideWindowsPlatformTypes.h` after it, and add `ws2_32.lib` to `PublicSystemLibraries`. Not tried yet. |
| One `Wire` | Lives as long as the program, not as long as a level. It has a thread of its own. |
| Each frame, on the thread of the game | `wire.Poll(ears)`, then `host.Update(seconds)` or `guest.Update(seconds)`, with real seconds: not stretched, and also while the game is paused, a menu is open or the window has no focus. Turn off that Unreal runs slower in the background (`bThrottleCPUWhenNotForeground` is for the editor). |
| `Aside` | Work that takes long, on another thread (`Async(EAsyncExecution::Thread, ...)`). Wait for all of it before `Host` or `Guest` is destroyed. |
| Loading without a stop | A guest that says nothing for 15 seconds is dropped. So `Poll` and `Update` go on while the picture of a new world is made. |
| The world on the screen | After `on_new_world` everything is drawn again. `Now()` of a guest is null until then. |
| Commands | Every place that calls `World::Do` or `World::Step` now goes through one spot: `Host::Do` / `Guest::Do`, and `Update` makes the steps. This is the largest piece of work. A game alone can be a `Host` without guests, so there is only one way. |
| Files | The lasting key of a player, the book of the host (`Book()`), and the last addresses. |
| The version | A text that changes with each version of the rules: the number of the saves and one made from the text of the rules (`Docs/server.md`, "The same version"). |

The whole connection, for a host:

```cpp
online::Wire wire;
online::Beacon beacon;
online::Host host(std::move(world), Version, Name, {[&](uint32_t l, std::vector<uint8_t> b) { wire.Send(l, std::move(b)); }, [&](uint32_t l) { wire.Close(l); }}, Threads, Aside);
std::string problem = wire.Listen();          // Empty: it is open.
beacon.Begin();                               // If this fails, an address still works.
// Each frame:
wire.Poll({[&](uint32_t l, std::string a) { host.Connected(l, std::move(a), wire.Bond(l)); },
           [&](uint32_t l, const uint8_t *b, size_t n) { host.Received(l, b, n); },
           [&](uint32_t l, std::string) { host.Gone(l); }});
host.Update(seconds);
beacon.Update({host.Room().rules.name, Version, "16 km, 1954", int(host.People().size()), host.Room().rules.most_players, has_password, wire.Port()});
```

And for a guest: `line = wire.Dial(address)`, `guest.Received`, `guest.Gone`. While the window for joining is open, `finder.Look()` every two seconds and `finder.Update(seconds)` each frame.

## Nobody listens in

Since version 35 everything on a line of `Wire` is encrypted. It is not a method of our own: the [Noise protocol](https://noiseprotocol.org), pattern NX, as `Noise_NX_25519_ChaChaPoly_SHA256`, with the parts of [Monocypher](https://monocypher.org) 4.0.3 (`Sim/third`, BSD or CC0). `wire_test` compares it byte by byte with published test vectors (cacophony 0.10.1). Nobody outside has checked how we put it into `Wire`.

| What | How |
|---|---|
| Who listens | Sees that two computers talk, how much and when. Nothing else |
| Who changes, repeats or leaves out something | The line ends with "The line was disturbed" |
| Who pretends to be the host | Each computer has a lasting key (`Wire::Own`), and shows its `Mark`. A guest with an **invitation** only talks to the right one. A guest who was there before stops as well when another computer answers, except at home, where addresses change hands |
| Somebody in between, when a guest only has the address | Possible at the first visit, unless the game has a **password**: a proof of it only opens on the line that it was made for (`Bond`) |
| A program of another version | Is told apart at its first letters |

**An invitation** is one word, such as `RF-070A-G08M-AQHK-QJBM-2TFD-VWNE-CYHG`: the address, the port when it is an unusual one, the begin of the mark, and a sum against typing errors (`Invitation`, `ReadInvitation`). `Together` gives it in the window "Play together" (button "Copy the invitation"), and the field for an address takes it too. For a friend outside the home it holds more: see below.

What the caller of `Wire` must do, and `Together` and the server do already: `host.Connected(l, address, wire.Bond(l))`, and in the ear `connected` of a guest `guest.Bond(wire.Bond(l))`. Whoever forgets it on one side cannot come in with a password.

## Outside the home

The router of the host must let TCP on the port through (28470) to the computer of the host. "Open over the internet" in the window "Play together" asks the router for that by itself: `Router` in `Sim/include/rv/router.h`. Only the router of the home hears of it, no server on the internet.

| Step | What |
|---|---|
| 1 | PCP ([RFC 6887](https://www.rfc-editor.org/rfc/rfc6887)) and NAT-PMP ([RFC 6886](https://www.rfc-editor.org/rfc/rfc6886)) together, at the router's port 5351 |
| 2 | UPnP, when that gives nothing: `AddPortMapping` of WANIPConnection 1 and 2 or WANPPPConnection, and `AddPinhole` for a new address (IPv6) |
| 3 | The way stays open for two hours and is renewed every 40 minutes. "Close for others" and the end of the game take it back. A router that only knows "for ever" gets that, and it is taken back too, but not after a crash |
| 4 | When it can, the game calls its own address on the internet. If that works, the window says so. If not, it says nothing: many routers can't do this |

What the window says (`Together::PartOfRouter`): it works, a friend came in from outside; the router lets them in; only friends with a new address; the address is shared with other homes (by the provider, or by a second router), so nobody can come in; the router said no. In the last two cases the simplest way out is that **the friend opens the game**: only one of the two homes has to be reached.

**The invitation** holds all addresses that lead to this computer, the surest first, and the guest tries them one after the other. `Dial` and `AtHome` take such lists. Without a password of the player, the game makes one of eight letters for a game over the internet, keeps it in the player's file, and puts it into the invitation. So a stranger who finds the port is asked for a password, and a friend with the invitation is not. A password that a player has chosen never goes into an invitation. "Copy the invitation" copies a whole message; the other side may paste all of it.

**The firewall of Windows** asks once, when the port opens. Whoever presses "Cancel" has a rule that blocks, and is never asked again; without the rights of an administrator such a rule comes whatever is pressed ([Microsoft](https://learn.microsoft.com/windows/security/operating-system-security/network-security/windows-firewall/rules)). The window says what to choose before, and how to repair it after.

Where no router lets anybody in:

1. **A private network of the players** (a VPN such as WireGuard or Tailscale). Its address goes into the field "Address on the internet". Finding a game does not work there, an invitation does.
2. **Epic Online Services, peer to peer, with Epic's relay.** Joris chose it as the backup (1 January 2027). Players need no Epic account: a Device ID is enough.

### Through a service that brings packets

`Bridge` (`Sim/include/rv/bridge.h`) puts an address of this computer itself before each player of the service. So `Wire`, its encryption and the mark of the host don't change, and Epic only sees what is locked already.

- `Service` is what a service has to give: sign in, the own name (the Product User ID, 32 numbers and letters), a fault as a sentence, whether somebody new may come, send one packet (reliable, in order, at most 1,170 bytes; false when there is no room), forget somebody, and give what has come. All of it on the thread of the game.
- **For Epic that is `RvEpic.cpp`**, with the library that comes with the engine (modules `EOSSDK` and `EOSShared`, the plugin stands in `Riverfold.uproject`). It gets a name for this computer ("Device ID") and signs in with it, so nobody needs an account. Epic is told the name "Player" and "PC", never the name in the game. The sign-in is good for an hour and renews itself. After a fault it tries again every 30 seconds.
- A host lets somebody in only while the game is open. Who asks at another moment hears nothing. Epic advises a secret word for each game on top of that. We have none: who once had an invitation can see the address of that home while a game is open, as with the direct way.
- The name of the host stands in the invitation as one more address, `relay:` and the name. The guest tries the other addresses first, and the relay when nobody answers there. Coming back after a break goes the way that worked.
- Two homes may need longer through Epic than the 10 seconds after which `Wire` gives up. That number is in `Sim`, so it stays, and `Together` calls again a second later, for up to 60 seconds (`SEEKING`). `Bridge` forgets a player only 5 seconds after their last line, so Epic goes on looking meanwhile. The window says "Trying to reach your friend through Epic's relay. This can take a minute.", with "Stop" below it. A host that answers "no" (wrong password, full) ends it at once.
- Nothing goes to Epic before the player has said yes once, in the window "Play together" (`Wishes::relay`). The agreement that Epic asks for is the sheet "Before you play" at the first start.
- Each player has an own address that begins with 127, so a ban and the wait after wrong passwords hold for one player. On a Mac all share 127.0.0.1.
- `Doorman` (`rvui/board.h`) stands before the service: who begins more than 20 lines in a row gets one every 5 seconds (`Door`). Lines that come straight to the port have the same limit, per address.
- Left out: the next host ("Go on as the host") is not found through the relay, and an invitation has to be sent again.

### The public list

Joris wanted it in 1.0 (2 January 2027). "Open to everybody" puts the own game on a list, and "Show public games" shows the list; both are in "Play together". A game is never public by itself, and neither button does anything before a question that names Epic.

`Board` (`rvui/board.h`) is a service that also keeps such a list. For Epic these are [sessions](https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/lobbies-and-sessions-introduction): free, and the sign-in of the relay is enough. Each game is a session in the bucket "Riverfold". Epic takes 30 changes and 30 searches a minute from one player, so the game writes at most every 5 seconds, and asks every 15 while the window is open. A search gives 200 games at most.

| What a stranger gets | What they don't get |
|---|---|
| Name of the game, size of the map, year, number of players, version, and whether it has a password | The internet address of anybody |
| The name of the host at Epic: 32 letters, without an account behind it | The name of the player, before joining |
| Inside the game: names as the players chose them, and the chat | The world, when they are not let in |

How the address stays hidden, in two places that both must hold:

1. **On the list.** Without `SetHostAddress`, [Epic writes the address of the host there](https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/sessions-interface/sessions-intro) for all to read. `RvEpic.cpp` always writes the word "relay" instead, and posts nothing when that fails.
2. **On the line.** Normally Epic joins two homes directly, and then each knows the address of the other. `Cover(true)` sends everything through Epic's computers ([EOS_RC_ForceRelays](https://dev.epicgames.com/docs/api-ref/enums/eos-e-relay-control)). It begins with the first public game of a player and **never ends** (`Wishes::met`), because from then on strangers know the name of this computer at Epic, and could call it later. The price: games with friends through the relay are a little slower from then on. Friends who come directly notice nothing.

When Epic's library refuses to hide the address, the relay is as good as gone (`bBare` in `RvEpic.cpp`): nothing is sent, no game is posted, nobody is let in, and the window says why. It tries again every 30 seconds.

An invitation to a public game holds the name of the host at Epic twice. That is how `Join` knows that it is one, and covers the line as from the list. The list does the same, and the game keeps the address double, so a second try and "Come back" know it too. A changed game can leave that out, but whoever gets an invitation from a stranger has to trust it anyway: it could just as well hold a plain address.

A guest never follows somebody from a public game to the next host, whatever the host sends: that would be a direct line.

Besides: the router is not asked in a public game, nobody gets a list of addresses for the next host (`Host::introduces`), and a guest can't let the others find them there. Everything that stands on the list was written by strangers, so it is cut and cleaned (`Publics`), and the address is the owner that Epic knows, not a text from the list. Anybody can dig the codes out of the game and write false games there; such a game only fails to open.

The host can remove a player, or ban them: a ban holds for the name at Epic until the host lifts it. "Who may not come in" in the rules shows the names.

Known limits:

- Somebody who is banned can make a new name at Epic, with some effort. An own password for the game stops that.
- No filter for rude names of games or players, and letters that can't be seen let somebody look like another player.
- Who joins gets the names of everybody who ever played in that world, also of friends who are not there (`Host::Leaves`).
- Texts from a host (name of the game, chat, reasons) may be long: nothing cuts them before the window does.
- When the computer of a host crashes, the game may stand on the list for a while. Joining then says that it could not be reached.
- On a Mac all players from the relay share one address, so a ban there keeps out everybody from the relay.
- After "Epic's relay when needed" is switched off, the sign-in at Epic ends with the program, not before.

**In Epic's Developer Portal** the policy of the client must allow "Matchmaking" with findSessions, createSession and readSession. Epic's page calls it so; in the portal the policy lists it as "Sessions", and "Peer2Peer" has it (seen by Joris, 2 January 2027).

#### One try with Epic

Done once, on 2 January 2027, on Joris's PC: 6 of 6, and no code or address in the log.

`Scripts/dev.sh public`, on the PC, without the mouse. **Each time only after a yes of Joris:** it signs in, and a game called "Riverfold test" stands on the list for a minute or two. No port is opened, nobody is let in, and its version is "test", so nobody can join it. Meanwhile nobody else may run the game with the same Windows user: both would have one name at Epic.

It checks six things: signed in with the address hidden; Epic took the game; the search finds it, with our word "relay" where Epic would otherwise write the address of the host; the texts and numbers are as written; a change arrives; and after taking it off, the search finds it no more. The last steps come whatever failed before, and closing the program takes the game off too. Only after a crash, or when the internet is gone, it is left to Epic to forget it.

Good is "6 of 6 checks are ok", these lines of the log, and 0 behind each code and behind the addresses:

```
Riverfold: Epic's relay: signed in, and the name has 32 letters
Riverfold: Epic's list of games: the own game is on it
Riverfold: Epic's list of games: 1 found, 0 of them without our word for the address
Riverfold: Epic's list of games: the own game is taken off: EOS_Success
Riverfold: Epic's list of games: 0 found, 0 of them without our word for the address
```

What is printed has long codes and addresses replaced. When a number is not 0, look at the log on the PC itself, and copy nothing out of it: a version such as 1.18.1.2 also counts as an address. The line with the version of Epic's library is left out.

When Epic says no: EOS_ClientPolicyMissingAction, EOS_MissingPermissions or EOS_AccessDenied means that the policy lacks something; EOS_InvalidParameters that the game asks wrongly.

**Two players have not tried it yet.** `play_windows public` plays three homes with a pretended list. Before 1.0 goes out: one computer opens a game to everybody, a second one searches and joins. One computer alone can only see that Epic takes its game ("Your game is on the public list"), because two programs on it have the same name at Epic.

### The codes for Epic

They stand in `Secrets/epic-relay.txt` at the top of the repository. Git ignores that folder, and the codes never go into a message, a log or a commit.

```
ProductId=
SandboxId=
DeploymentId=
ClientId=
ClientSecret=
```

- `Riverfold.Build.cs` reads them, writes `Secrets/epic-relay.gen.h` beside them, and only `RvEpic.cpp` includes that. Without the file, or with an empty line, the game is built without the relay and says so while building. Another git worktree has no such folder. After the file was made for the first time, change `Riverfold.Build.cs` or make the project files again, or the build doesn't look.
- All five end up inside the game that players get, also the secret: Epic's library needs it. Somebody can dig it out and pose as a copy of Riverfold, no more: the policy of the client is "Peer2Peer", which [Epic](https://dev.epicgames.com/docs/epic-online-services/eos-fundamentals/client-and-client-policy/client-policy-reference) means for programs that nobody trusts. **Never** put codes with the policy "TrustedServer" there. Against misuse: a new client in the Developer Portal, and new codes in the next version.
- **Does Epic take them?** Start the game with `-RvTryRelay`. The log then says "Epic's relay: signed in, and the name has 32 letters", or why not. This needs the internet, and makes one nameless player at Epic.
- **Is no code where it should not be?** In Git Bash, in `riverfold-ue5`. It shows names and numbers only; each number must be 0, and the last line must stay empty:

```
while read -r L; do L=${L%$'\r'}; case $L in Client*=?*|ProductId=?*|SandboxId=?*|DeploymentId=?*) echo "${L%%=*}: $(grep -rlF --include=*.log --include=*.txt --include=*.ini --include=*.json -- "${L#*=}" Game/Saved Packaged | wc -l)";; esac; done < ../Secrets/epic-relay.txt
find Packaged -name 'epic-relay*'
```

### Checked, and not checked

- `router_test` plays routers of eleven kinds. `play_windows far` uses the window with one. A real router program (miniupnpd 2.3.4) between two pretended homes, in network namespaces of Linux: a friend outside came into a game with the copied message after a second, by PCP and by UPnP alone, and nothing stayed open afterwards.
- A provider that shares addresses: measured in 2017, 1 of 280 lines of Ziggo had it ([arXiv 1704.01296](https://arxiv.org/abs/1704.01296)); mobile internet nearly always ([arXiv 1605.05606](https://arxiv.org/abs/1605.05606)). UPnP worked in about 40% of homes there, in 2016.
- `RvEpic.cpp` is built on Joris's PC, and Epic signed in at the first try (2027-01-02). **No two players have met through the relay yet.** One computer can't try that alone: both programs would have the same name at Epic.
- **Not checked:** a real router at home, `GetBestRoute` and the firewall on Windows, IPv6 with a real router, and a router that closes the way by itself.
- `play_windows slow`: a service that needs 17 seconds before the two find each other lets the friend in. How long Epic really needs is not measured.
- Switching the relay off while somebody plays through it: the game asks first. Who came in through it reads "Epic's relay is switched off." and leaves (`play_windows public`).
- On a Mac the game guesses that the router has the first address of the home network.
- From Epic's own pages: [P2P needs only the Connect login](https://dev.epicgames.com/docs/epic-online-services/multiplayer/nat-p2p-interface/p2p-guide/p2p-intro), [no Epic account](https://dev.epicgames.com/docs/epic-online-services/eos-get-started/connect-reference), direct first and the relay after it, [no fee](https://onlineservices.epicgames.com/licensing).

## Good to know

- `Send` never waits. When 96 MB wait for one side, that line ends. When the game does not call `Poll`, the other side has to wait after 4 MB.
- `Close` first sends what was given before. `~Wire` takes a second at most for that.
- `Beacon` only answers private addresses, with 600 bytes at most, so that nobody can use it against others.
- The address given to `Connected` has no port, and an old address inside a new one is written the old way: a ban holds for both.
- A guest is about 3 steps (0.15 s) behind on a good line. When more steps wait than the line needs, it runs 6% faster until they are gone.

## Tried over a poor line

On 2026-12-31 several programs played over a line that loses and delays real packets (a network of its own for each guest, `riverfold-measure/together/` in the project files). Each time the worlds were equal at the end.

| What | Result |
|---|---|
| Delay of 100 to 600 ms there and back, 0.5 to 3% of the packets lost | Plays. An answer to a command takes the delay and 0.2 to 0.4 s |
| Line gone for up to two minutes (tried: 5, 10, 14 and 30 seconds, also in the full world below) | After 8 seconds of silence the guest calls again by itself, because TCP asks more and more rarely. It is back within 0.5 to 4 seconds of the line, without loading the world. What it did just before arrives then. In the full world it needs 5 seconds more to catch up with 30 |
| Longer (tried: 150 and 280 seconds, and a computer that sleeps for 150) | The same, and the world is loaded again: back within 4 seconds in a small world |
| Longer than five minutes (tried: 330 seconds) | The guest stops calling and says so. The button brings it back, with the company |
| A full world with five players for twenty minutes: 33 breaks of 0.5 to 35 seconds, some at the same time, building all the while, a crash of the host, two changes of host | Everybody comes back each time, and keeps the company |
| The host stops, one goes on, two follow | Both are there within 3 seconds, without an address or a click more |
| That one vanishes without a word, another goes on, and its router lets nobody in for 80 seconds | Both sides read what is probably wrong. The other one comes within 2 seconds of the router |
| The host stops for good, one guest goes on and opens the game | The others and the first host join there, and each has the own company. "Go on alone" is there at once, also in a full world |
| The game of the host crashes, and is opened again from its last save | The guests come back by themselves, when it is open within five minutes |
| Joining a full world of 32 km with 2,500 vehicles (31 MB) | 30 seconds at 20 Mbit/s, 75 at 8 Mbit/s with 300 ms and 0.5% lost |
| The same with a computer that needs many times longer for each step | Catches up in 8 seconds, and the host keeps its speed |

## Tried with somebody in the middle

`Sim/tests/line_test.cpp` puts a program between a caller and a host that changes one bit, repeats, swaps, leaves out, shortens and cuts messages, says old ones again, or stops passing them on without telling anybody. The line then ends with a sentence for the player, and nothing that was changed ever reaches the game. Whoever comes back with the same key has the same company. Seven lines together cost about 0.004 ms of work for each step of the game, both ends counted.
