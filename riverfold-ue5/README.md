# Riverfold on Unreal Engine 5.9

First step: a region of 32 x 32 km with one town, one railway and one train, to check speed and land shaping.
Everything in this folder is written new. No code or data from OpenTTD or from the older `riverfold/` folder may be copied here.

- `Sim/`: the rules (land, roads, railway) in plain C++20, without Unreal. Tests: `Sim/tests/test.cpp`.
- `Game/`: the Unreal project. It compiles the same rules. The commandlet `RvMakeAssets` makes all models and materials from code.
- `Scripts/dev.sh`: `build`, `assets`, `shots NAME`, `package Development|Shipping`, `test NAME [-RvLumen=0|1] [-RvKeys] [-RenderOffscreen]`.
- `Scripts/slow.py TEST.csv`: the slowest frames of a test.

Needs Unreal Engine 5.9 and Visual Studio 2026 with the C++ tools 14.50.

## Controls

W A S D move (Shift: faster), wheel zooms to the mouse, right mouse or Q / E turn, 1 2 3 4 choose raise, lower, smooth or flatten,
left mouse uses the tool, Ctrl + wheel changes the brush, T follows the train, H returns to the town, L switches Lumen, F1 hides the help.

## Measured on 2026-12-26

RTX 5060 Ti, i9-12900, 3440 x 1440 (drawn at 67% and scaled up by TSR), test of 68 seconds, without a visible window.

| | fps | 95% of frames | 99% of frames | longest frame |
|---|---|---|---|---|
| Lumen on | 85 | 14.4 ms | 16.1 ms | 27.1 ms |
| Lumen off | 103 | 12.2 ms | 13.4 ms | 21.1 ms |
| Final build, Lumen on | 88 | 13.7 ms | 14.9 ms | 21.8 ms |
