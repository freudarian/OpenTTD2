# The connection between computers

A game can also run on a server that nobody plays at: `Docs/server.md`.

`multiplayer.md` needs a line for each guest that brings bytes, complete and in order. `Sim/include/rv/wire.h` is such a line for the home network. So for the first game on two computers, Unreal has to provide very little.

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
| Files | The ticket of a guest for each game (`Pass()`), the book of the host (`Book()`), and the last addresses. |
| The version | A text that changes with each version of the rules: the number of the saves and one made from the text of the rules (`Docs/server.md`, "The same version"). |

The whole connection, for a host:

```cpp
online::Wire wire;
online::Beacon beacon;
online::Host host(std::move(world), Version, Name, {[&](uint32_t l, std::vector<uint8_t> b) { wire.Send(l, std::move(b)); }, [&](uint32_t l) { wire.Close(l); }}, Threads, Aside);
std::string problem = wire.Listen();          // Empty: it is open.
beacon.Begin();                               // If this fails, an address still works.
// Each frame:
wire.Poll({[&](uint32_t l, std::string a) { host.Connected(l, std::move(a)); },
           [&](uint32_t l, const uint8_t *b, size_t n) { host.Received(l, b, n); },
           [&](uint32_t l, std::string) { host.Gone(l); }});
host.Update(seconds);
beacon.Update({host.Room().rules.name, Version, "16 km, 1954", int(host.People().size()), host.Room().rules.most_players, has_password, wire.Port()});
```

And for a guest: `line = wire.Dial(address)`, `guest.Received`, `guest.Gone`. While the window for joining is open, `finder.Look()` every two seconds and `finder.Update(seconds)` each frame.

## Outside the home

`Wire` does **not encrypt**. Passwords are never sent, but chat and the ticket can be read, and somebody in between could change the game. So over the internet use one of these. The rules stay the same: only who calls `Connected`, `Received` and `Gone` changes.

1. **First: a private network of the players** (a VPN such as WireGuard or Tailscale). Nothing to build: the address of the VPN goes into the same field. Finding a game does not work there, an address does.
2. **Later, for everybody: Epic Online Services, peer to peer.** It goes through home routers, so nobody has to open a port. Each player has to be signed in, because the account is the address. What this needs from us: a line made of packets. Cut what `send` gives into packets, send them reliable and in order, and put the rest in a row when the service has no room. `Received` joins them again by itself, however they are cut.
3. **Or TLS over `Wire`**, with the OpenSSL that comes with Unreal. Then a host must open a port in the router, and the guest must know the key of the host (a fingerprint in the invitation). More work for the player than 2, but no account.

Advice: 1 for the first evening, then 2.

### Checked, and not checked

- Signed-in accounts, no opening of ports, and that a line by address is only for home or a server: [Redpoint, P2P and IP](https://docs.redpoint.games/eos-online-subsystem/docs/networking_p2p_vs_ip). No royalties or hosting fees: [Epic](https://onlineservices.epicgames.com/multiplayer).
- Unreal can make a TLS context: [FSslContextCreateOptions](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/SSL/FSslContextCreateOptions). That page does not say whether it also works for the side that is called.
- **Not checked**, because Epic's pages with the details could not be read from here: the largest packet of the service, how much may wait, and whether it encrypts by itself. Look at the [reference](https://dev.epicgames.com/docs/epic-online-services/multiplayer/nat-p2p-interface/p2p-reference) and `eos_p2p_types.h` before building 2.

## Good to know

- `Send` never waits. When 96 MB wait for one side, that line ends. When the game does not call `Poll`, the other side has to wait after 4 MB.
- `Close` first sends what was given before. `~Wire` takes a second at most for that.
- `Beacon` only answers private addresses, with 600 bytes at most, so that nobody can use it against others.
- The address given to `Connected` has no port, and an old address inside a new one is written the old way: a ban holds for both.
- A guest is about 3 steps (0.15 s) behind on a good line. When more steps wait than the line needs, it runs 6% faster until they are gone.
