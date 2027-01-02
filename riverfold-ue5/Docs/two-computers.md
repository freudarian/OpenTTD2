# An evening with two computers: the PC and the MacBook

About an hour. It is the first time that two real computers, and a PC with a Mac, play Riverfold together. Every sentence here can be done by who isn't a programmer. How the line works: [connection.md](connection.md). Two homes: [two-homes.md](two-homes.md).

## Before

1. The MacBook is ready: [mac.md](mac.md) up to step 9, and `bash Scripts/mac.sh rules` ended with **GOOD**. Without that the worlds may become different, and the evening says nothing.
2. Both have exactly the same version. We say which.
3. Both are in the same home network, the MacBook by wifi or cable, and not in the wifi for guests. No VPN on either.
4. The MacBook is plugged in. Nothing else large is open on it.

## Play

The PC is the host, because it is the stronger one.

| | PC | MacBook | Look at |
|---|---|---|---|
| 1 | Start the game, "New game", a size of 8 km, rivals "None", the year 1960, "Start" | `cd ~/Riverfold/riverfold-ue5`, then `bash Scripts/mac.sh play` | Both stand in a world or in the main menu |
| 2 | "Play together", and under "Open your game to others" press "Open at home". When Windows asks: allow private networks | | It says "Your game is open" |
| 3 | | "Play together". The game of the PC appears under "Games at home" within some seconds. "Join" | Does it appear by itself? How long until the world stands there? |
| 3b | "Copy the invitation" and send it to yourself, when nothing appears | paste it at "Invitation or address", "Join" | |
| 4 | Look at the same town | "Players", "New company". Then look at the same town | Same houses, same trees beside the same street, same date and money |
| 5 | Build a road with a bus line | Watch, then build a bus line of your own | Does the other see it at once? Do the buses stand at the same place? |
| 6 | "Chat": write something, then "Point" and click a place | Answer | The words and the place arrive |
| 7 | Speed to fast, then pause, then usual | | Both follow |
| 8 | Both build 20 minutes as you like: a railway, a station in the same town, a bridge over the road of the other | the same | Any jerk, any sentence on the screen about the world or the line |
| 9 | | Switch the wifi off, count to 20, on again | It comes back by itself, with its company |
| 10 | | "Leave", then join again | The same company, the same money |
| 11 | Save, then close the game | "Play together", "Go on as the host" | The MacBook goes on with the same world |
| 12 | Start again, "Play together", "Join" | Keep playing | Now the MacBook is the host. Does the PC get its own company back? |

The two compare their worlds by themselves, piece by piece. When something differs, the guest loads the world again, and when that keeps happening it has to leave with a sentence about it. So **when the MacBook shows the loading picture in the middle of playing, that is the most important thing to tell us.** Steps 9 and 12 are the only ones where it may.

## When something goes wrong

Write down the time on the clock and the number of the step, take a photo of both screens, and then:

- **PC:** "Settings", "Reports", "Write one now", and send us that file.
- **MacBook:** the same, close the game, then `bash Scripts/mac.sh send`, and send us `riverfold-mac.zip` from the desktop.

| What you see | Try |
|---|---|
| The game of the PC doesn't appear | Use the invitation (3b). Are both in the same network? |
| "no game of Riverfold, or one of another version" | The versions differ. Stop here, tell us |
| It knocks and nothing happens | Windows: "Windows Security", "Firewall", "Allow an app", Riverfold, "Private" on |
| The MacBook is very slow | Settings, Low, and a smaller window. Is it plugged in? |
| The picture of the MacBook is wrong, but it plays | Go on: this evening is about playing together. A photo is enough |

## For who reads the files

- PC: `Packaged/Shipping/Windows/Riverfold/Saved/Reports`. MacBook: `build/mac-*.txt`, `Saved/Logs`, `Saved/Reports`, crashes of macOS.
- Rules of both: `RvRulesName.gen.h` must hold the same number. It is made from the text of `Sim`, the ends of the lines don't count.
- Without Unreal: `rv_together host 5 8` and `rv_together guest ADDRESS` (`build/mac-sim` on the MacBook has it) say `ok` or `FAIL`.
