# The loading picture and the main menu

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

## The main menu

Station signs in the style of the logo, chosen by Joris on 1 January 2027 from four drawings. Not tried in Unreal yet.

| What | Where |
|---|---|
| Which signs there are, and where | `StartPage` in `Ui/src/opening.cpp`, without Unreal; the test `ui_page_start` |
| What they do | `rvui::Start`: the numbers of `ARvPlayer::PressSheet` |
| Drawing it, with the logo | `ARvHud::DrawStart` in `RvWindows.cpp` |
| The signs themselves | `DrawSign` in `Art/src/panel.cpp` |

- **The large sign is what most players want now:** "Continue", with the company and the date of the newest saved game; "Back to the game" when one has begun; "New game" when there is nothing yet.
- **Leaving:** with a game under way there are "Save and quit" and "Quit without saving", for a guest "Leave this game" and "Quit". Before that only one button at the end of the strip, because nothing can be lost.
- **The strip at the lower edge** has what is needed less often, as pictures with their words at the mouse: high scores, achievements, find more, sound and choices, language, help, credits.
- **Nothing of a game lies behind it:** no bars, names or money, and the land takes no clicks. Every window takes the place of the logo and the signs; closing it brings them back. The speed in the corner ("Show the speed") waits for the game.
- **The logo glides** from the loading picture to its place while the picture fades, and the signs come up. It is drawn by only one of the two at a time: `ARvHud::Covered`.
- **Larger letters** make the signs larger and the logo smaller. At 200 per cent there is no room left for it.
- Long words get smaller letters. In a new language look at the small signs first: about 20 letters fit.
- **Before everything else, once: "Before you play".** Five sentences that each player accepts, with "I agree" and "Quit" (`rvui::TermsPage`), because Epic's terms for Unreal ask for it. Joris approved these words on 1 January 2027: don't change them without a new yes. Until then no key and no other button works (`RvAgreed`, in `ARvPlayer::Play` and `ARvHud::DrawAll`). The setting `Agreed` holds the number of the accepted text; give `rvui::TERMS` one more when the meaning changes, and everybody is asked again. Point 3 must keep its full meaning in each language. It can be read again on the last page of the credits. Tests (`-RvTest`, `-RvShots`, `-RvKeys`) never see it.
- **The credits** are a window of the shelf (`Window::Credits` 226, `Ui/src/credits.cpp`), from the strip, the window "Game" and F8, with four pages: what the game is made with, music, sounds, and "Before you play". After a change of `Sound/CREDITS.md` run `python3 Scripts/credits.py`; the test `ui_page_start` looks for each title, maker, licence and source. What makers wrote is `Cell::exact`: no language changes it. The two lines about Unreal stay word for word.
- The land behind it moves. Who wants it still has only the switch `-RvNoShow` today; [guideline 117 for the Xbox](https://learn.microsoft.com/gaming/accessibility/xbox-accessibility-guidelines/117) asks for a setting.
