# What Riverfold is built on

## Revisions

| Part | Source | Revision | Licence |
| --- | --- | --- | --- |
| OpenTTD | https://github.com/OpenTTD/OpenTTD, through this fork | `37961cadbc` | GPL version 2 |
| Wicked Engine | https://github.com/turanszkij/WickedEngine | `eae0a22315a8b95d7778ebf0d47dc571cb1db8ee` | MIT, with parts under other licences |

`tools/setup.ps1` downloads the engine at this revision. Nothing of the engine is stored in this repository, except for the changes in `patches`.
Riverfold itself is available under the GNU General Public License version 2, like OpenTTD. See `COPYING.md` in the main folder.

## Reuse, adapt or replace

| Subject | Decision | Reason | Test |
| --- | --- | --- | --- |
| Income for cargo (`GetTransportedGoodsIncome`, `src/economy.cpp`) | Adapted as `rf::TransportIncome` | A pure formula that players know. It was tied to global tables | `income` compares it with the original function, which the build takes out of `src/economy.cpp`, on more than 50,000 inputs |
| Checking a command before running it (`src/command.cpp`) | Adapted as one plan for the preview and the construction | The price that you see must be the price that you pay, and a refusal must cost nothing | `world`, and the playthrough |
| Acceleration (`GroundVehicle::GetAcceleration`, `src/ground_vehicle.cpp`) | Adapted: the same balance of forces, in SI units and with exact slopes | The original works with tiles and steps of height | `world` |
| Speed in curves (`Train::GetCurveSpeedLimit`, `src/train_cmd.cpp`) | Replaced by a limit from the true radius | The original counts turns of 45 degrees between vehicles | `geometry`, `world` |
| Tile map, track pieces and viewport | Replaced by a height field, free alignments and a 3D engine | Tracks must run at any angle, with smooth bends and slopes | `geometry`, `world`, and the playthrough |
| Saved games (`src/saveload`) | Replaced by a small format with a checksum and a backup | None of the original data is in the world | `world`, and the playthrough |
| Orders, stations, cargo packets, station ratings | Planned for milestone 2 | They need depots and stations first | None yet |
| Signals and path finding (YAPF) | Planned for milestone 3 | They need more than one train | None yet |

The income formula is tested, but the game does not pay any income yet. No code in Riverfold calls into the OpenTTD program, and no OpenTTD graphics, sounds or names of the original game are used. All models, textures and texts are made by the code in `src/app`.

## Licences of the engine parts

OpenTTD can only be used under version 2 of the GPL. That version does not go together with the Apache License 2.0, so parts under that licence are left out:

- Vulkan headers and SPIRV-Reflect: the Vulkan renderer is switched off, and `spirv_reflect.c` is not compiled.
- Gaussian splats, which hold code by NVIDIA: `patches/wiGaussianSplatModel.cpp` takes the place of the original and does nothing. The shaders are removed.

The other parts that are compiled are under the MIT, BSD, zlib, Boost, NCSA, WTFPL or CC0 licence. The notices are in `external/WickedEngine/third_party_software.txt` and in the source files, and must go along with every copy of the game.

`dxcompiler.dll` compiles the shaders while developing. It holds SPIRV-Tools, which is under the Apache License 2.0. **Do not give this file to others together with the game.** A version for players must come with compiled shaders instead. That version is not made yet.

This is a careful reading by a programmer, and not legal advice.

## How the pieces fit together

- `src/sim` holds the world and its rules. It knows nothing about graphics, so the tests run without a graphics card.
- `src/app` draws the world and turns the mouse and keyboard into commands. It never changes the world in any other way.
- The world moves in 20 steps for each second. Positions are in metres, with x to the east, z to the north and y up. Money is a whole number of pounds, and ground heights are whole millimetres.
- A track is a list of handles. The exact line follows from them: straight, easing curve, arc, easing curve, straight. The preview, the construction, the rails and the train all use that same line.

## Known limits

- Hardware ray tracing is not used and not tested. That is part of milestone 4.
- Tracks can only join end to end. Switches come with milestone 3.
- The game with 1440p graphics is measured by `tools/playtest.cmd`. On an RTX 5060 Ti, the overview of the whole valley took 26 ms for each frame, and a view near the ground 17 ms.
