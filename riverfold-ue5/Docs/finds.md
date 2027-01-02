# Find more: add-ons, scenarios, land, music and stories from the web

The window `Finds` (223). Buttons: "Find more" in the main menu, in both windows of add-ons, and under "Not on this computer" in "Play together".

**There is no place on the web yet.** Joris decides that later (asked on 2027-01-01; advice: our own list on Cloudflare R2). Until then no button leads to the window (`finds_on_web`); the folder of add-ons works as always. Everything works with a folder in place of the web: `-RvFinds=D:/some/folder`. Later the address goes into `FINDS` in `RvFinds.cpp`, one line.

## How it works

- One text says what there is: `finds.txt`, at the address. Files stand beside it, at `KIND/KEY/VERSION/path`. So any place that gives files over https is good enough: there is no program on the other side, and no account.
- The game asks nothing from the web before the player opens this window. It sends no name, and nothing about the player or the game.
- Older versions stay in the list. A saved game uses an exact text of an add-on, and "This game lacks" finds just that one by its checksum, also beside a newer one.

```
finds 1
rules https://...
report https://...
find addon alpine-valley 2
	name Alpine valley
	maker Riverfold
	license CC0
	about Trains, cheese and covered bridges for the mountains.
	day 20270101
	game 17
	by-player
	needs other-key 1
	file 3120 <SHA-256> addon.txt
	picture 90211 <SHA-256> picture.png
```

Kinds: `addon`, `scenario` (a saved game), `land` (a picture of heights), `music` (MP3), `script` (a story or a rival). `game`: the lowest `SAVE_VERSION` that can read it. `by-player`: the window says "a player and not Riverfold". What an older game does not know is passed over.

| Kind | Goes to |
|---|---|
| addon | `AddOns/KEY-<8 signs of its checksum>/`, so two versions never mix. `Saved/AddOns` where nobody may write beside the program |
| scenario | `Scenario KEY.riverfold` among the saved games. "Continue" passes it over until somebody has saved in it |
| land, script | `Files/KEY.png`, `Files/KEY.txt` |
| music | `MP3/KEY/` |

`Saved/finds.txt` holds what came from the list, in the same form. Only that is ever taken away or replaced, and only while it is exactly as it came. What the player made, changed or put there stays.

## Nothing is trusted

A right checksum only says that a file is the one of the list. Each file is checked as if a stranger had sent it, before anything is written:

- The size is known beforehand, and the download stops at the first byte too many. Limits for each kind stand in `SPECS`.
- Paths: no `..`, no drive, no link, no name that Windows keeps for itself. There are no archives, so nothing can unpack to another place.
- An add-on has exactly the files that its text names, of the kinds that add-ons may have, and each is looked at (`WhyNotFile`). A saved game must be whole, a picture of heights must be one, a story must be read without a fault, a song must open.
- Add-ons, stories and rivals are texts that the game reads. No program ever comes this way.
- Only https, also after a redirect. The list has no signature of its own: who can change the files there can offer other ones, but those pass the same checks.

Tests: `ui_finds_list`, `_get`, `_safe`, `_window`, `_wild` (20,000 damaged lists, more with `RV_WILD=`), `ui_evening_saves`.

## Making the folder for the web

```
rv_finds SOURCE OUT
```

`SOURCE` has `addon/KEY/`, `scenario/KEY/`, `land/KEY/`, `music/KEY/` and `script/KEY/`, each with its files and an `about.txt` (`name`, `version`, `maker`, `license`, `about`, `by-player`), and `picture.png` if there is one. An add-on tells most of that itself. What is in `OUT` already stays, so older versions can still be found. Everything is checked as the game does it.

## What the shops ask

Looked up on 2027-01-01. Read them again before the game goes to a shop.

- **Microsoft Store** ([policies](https://learn.microsoft.com/en-us/windows/apps/publish/store-policies), 10.2.2, 10.8.1, 11.12): things made by players need rules that can be read and a way to report. The buttons "Rules" and "Report" are there as soon as the list has these pages. Nothing may be sold past the shop, so all of it stays free.
- **Xbox** ([XR-018](https://devdocs.xbox.com/publishing/certification/xr/xr-018)): also a report inside the game and the privacy settings of the player. Not built: on Xbox, leave out all that is `by-player` when those settings say so, and a report without a browser. What Riverfold itself chooses and publishes is not "made by players" there.
- **Steam**: this may stay as it is. The [Workshop](https://partner.steamgames.com/doc/features/workshop) can become a second source: another `Fetch` and another list, the same checks.

## In Unreal: `RvFinds.cpp`

**Written on 2027-01-01, not built in Unreal yet.** The module `HTTP` is new in `Riverfold.Build.cs`. `-RvFinds=` names a folder or an https address. To try it: make a folder with `rv_finds`, start with `-RvFinds=`, open "Find more", get an add-on and a scenario, start a new game with it, take it away. Then once over https, and once with the cable out: after twenty seconds the window says that there is no connection.

Known limit: in an installed program where nobody may write beside it, "Play together" looks only in the first folder of add-ons, so it may say that something is lacking which this window has put in the second one.
