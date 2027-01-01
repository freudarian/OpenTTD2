# The logo

Chosen by Joris on 2026-12-30: a station sign with a round picture of a train on a bridge, a ship and an aircraft. Drawn by us; the letters are outlines of Bevan (The Bevan Project Authors, SIL Open Font License 1.1), so the logo itself needs no font. The signs of the main menu do: `fonts/Bevan.ttf`.

Everything is in `logo/`, as SVG and as PNG with a clear background.

| File | For |
|---|---|
| `riverfold-logo` | loading screen, credits, website: wider than about 300 pixels |
| `riverfold-logo-small` | only the sign, for smaller places |
| `riverfold-logo-one-colour-dark`, `-white` | print, or one colour on a picture |
| `riverfold-icon` | the program, 64 pixels and larger; `-small` below that |

It also stands above the main menu since 1 January 2027, when Joris chose the menu with station signs. Before, there was to be no title there.

- **Program:** `Game/Build/Windows/Application.ico` (16, 24, 32, 40, 48, 64 and 256 pixels). Unreal takes it when the program is built, not when it is only packaged. Windows can go on showing the old icon from its own cache.
- **While the program starts:** `Game/Content/Splash/Splash.bmp`, the loading picture with the logo and without its train. If it stays away in the packaged game, add `Splash` to the folders that are always staged as loose files (`DirectoriesToAlwaysStageAsNonUFS`).
- **Loading screen in the game:** at the top of the loading picture, see [opening.md](../Docs/opening.md). `Scripts/dev.sh` and `mac.sh` copy `riverfold-logo.png` to `Game/Content/Choices`, from where the game reads it.
