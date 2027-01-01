# The loading picture

A train drives over a long bridge to its station while the game gets ready. Below it stands a strip of paper: a tip, what the game does now, and how far it is. Shown to Joris as a drawing on 1 January 2027; not tried in Unreal yet.

| What | Where |
|---|---|
| The places of all parts, and the tips | `OpeningScene`, `OpeningTips` and `OpeningCard` in `Ui/src/opening.cpp`, without Unreal |
| Drawing it | `ARvHud::DrawOpening` in `RvPlayer.cpp`, after all windows |
| The pictures | `Art/pictures/opening/*.png`, our own drawings. `Scripts/dev.sh` and `mac.sh` copy them to `Game/Content/Choices`. Their sources are the `.svg` beside them in `source`; `Art/tools/opening.js` makes the PNG again |
| The picture while the program starts | `Game/Content/Splash/Splash.bmp`: the same scene before the train comes. `Art/tools/opening.py` makes it from the others |

- **One ride.** The first half is the making or reading of the world (`FRvEveningNow::Done`), the second half are the views behind the picture (`ARvPlayer::Loaded`). The train glides and never goes back, also when another level brings another HUD in between.
- **No jump of brightness.** The colours are about as bright as the world. It comes in a quarter of a second and fades into the world in about one second. Clicks reach the menu from the first moment of that.
- **Night** with the dark windows (`Taste::dark`).
- **Time stands still** in a game behind the picture, for somebody who plays alone.
- **Checks** see no fading: with `-RvTest` and `-RvKeys` the picture is gone at once.
- **A new tip** is a sentence that stands in the help word for word. So it is true, and every language has it. The test `ui_help` looks at that. The next tip comes after ten seconds.
- The landscape is 2580 units wide, for 21 to 9. Narrower screens see its middle; on wider ones it grows around the rail.
- The strip has room for the longest Dutch sentence. A longer one ends with dots.
