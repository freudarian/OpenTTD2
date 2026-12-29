# Riverfold on Unreal Engine 5.9

A region of 32 x 32 km with one town, one railway and one train, where the player shapes the land and draws roads and curved tracks freely.
Everything in this folder is written new. No code or data from OpenTTD or from the older `riverfold/` folder may be copied here.

- `Sim/`: the rules (land, roads, tracks, trains) in plain C++20, without Unreal. `Scripts/sim.sh [PART...]` builds and tests them.
- `Docs/borders.md`: the borders between rules, picture and controls.
- `Docs/atmosphere.md`: light, weather, seasons, sound and music.
- `Docs/scripts.md`: stories and rivals written by players, with examples in `Scripted`.
- `Game/`: the Unreal project. It compiles the same rules. The commandlet `RvMakeAssets` makes all models and materials from code, `-RvArt` only the pieces of `Art/`.
- `Art/`: houses, gardens and trees from pieces, see its own README.
- `Scripts/dev.sh`: `build`, `assets`, `shots NAME`, `package Development|Shipping`, `test NAME [-RvLumen=0|1] [-RvKeys] [-RenderOffscreen]`.
- `Scripts/slow.py TEST.csv`: the slowest frames of a test.

Needs Unreal Engine 5.9 and Visual Studio 2026 with the C++ tools 14.50.

## Controls

W A S D move (Shift: faster), wheel zooms to the mouse, right mouse or Q / E turn, T follows the train, H returns to the town, L switches Lumen, F1 hides the help.

| Key | Tool |
|---|---|
| 1 2 3 4 | Raise, lower, smooth or flatten land. Ctrl + wheel changes the brush |
| 5 6 | Draw a road or a track: click the start, click on. R / F or Ctrl + wheel changes the height of the end, X switches straight and smooth, right click or Esc stops |
| 7 | Put a train on a track |
| 8 | Remove a road, track or train |
| Ctrl + Z | Undo |

Not there yet: tunnels, signals, trains that stop for each other, and money. The price is only shown.

## Measured on 2026-12-26

RTX 5060 Ti, i9-12900, 3440 x 1440 (drawn at 67% and scaled up by TSR), test of 80 seconds that also shapes land and draws roads and tracks, without a visible window and with nothing else running.

| | fps | 95% of frames | 99% of frames | longest frame |
|---|---|---|---|---|
| Lumen on, town of 336 houses | 85 | 14.6 ms | 16.3 ms | 21.2 ms |
| Lumen on, 1,016 houses (`-RvStreets=34`) | 86 | 14.5 ms | 15.8 ms | 22.3 ms |
| Lumen off, 1,016 houses | 98 | 12.8 ms | 13.9 ms | 21.2 ms |

Look for `Ensure condition failed` in the log after a test: each one freezes the game for half a second.
