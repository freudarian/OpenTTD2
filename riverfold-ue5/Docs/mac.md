# Riverfold on a Mac

State of 2027-01-01 (version 47): prepared without a Mac. **Nobody has built or seen the game on one yet.** The MacBook for the first try: a MacBook Air of 2025 (M4, no fan) with the newest macOS and at least 16 GB.

## Does Unreal 5.9 work on the newest macOS?

Yes, with the newest Xcode instead of the one that Epic's page names.

| | Epic's page ([requirements](https://dev.epicgames.com/documentation/unreal-engine/macos-development-requirements-for-unreal-engine)) | On macOS 27 |
|---|---|---|
| Xcode | 26.1.1, at least 26.0. "26.4 is not compatible" | **27, the one in the App Store.** 26.1.1 [does not start there](https://github.com/Maipac/Mac-native-shooter/pull/3) |
| Why that is allowed | | the engine's own list (`Engine/Config/Apple/Apple_SDK.json` of our 5.9) takes Xcode 15.2 to 27.9, with 26.1.1 as the main one |
| Who did it | | one project reports 5.9 with Xcode 27.2, built for the editor (the same link), which is the way we start the game |
| What fails | | making a program of its own failed in 5.8 with Xcode 27; Epic [repaired it](https://forums.unrealengine.com/t/ue5-8-unable-to-build-game-on-macos-27/2746676) for 5.8.4. Whether 5.9.0 has that repair is not known, and `mac.sh play` doesn't need it |

On macOS 15 or 26, take Xcode 26.1.1 from [Apple's downloads](https://developer.apple.com/download/all/) and don't update macOS in between. The way out when Xcode 27 fails: Epic says that [Xcode 26.6 works on macOS 27](https://forums.unrealengine.com/t/ue5-8-unable-to-build-game-on-macos-27/2746676), beside the other one: `DEVELOPER_DIR=/Applications/Xcode-26.6.app/Contents/Developer bash Scripts/mac.sh build`.

Since Xcode 26 the compiler for the graphics card comes apart from it, and without it the editor [stops at its start](https://nannyakore.com/en/blog/ue5-metalerror-en/): `xcodebuild -downloadComponent MetalToolchain`.

## Which Mac

| | Needed | Better |
|---|---|---|
| Chip | Apple M1 (simpler picture) or M2 | M3 or newer |
| Memory | 16 GB | 32 GB |
| macOS | 15 | the newest |
| Free on the disk, before anything is installed | 120 GB (a guess: Unreal 40 to 60, Xcode about 5, the game and what Unreal makes of it 30, and room to work) | 200 GB |

A Mac with an Intel chip is not worth trying: Epic names no Nanite for it.

| What makes the picture | M1 | M2 and newer |
|---|---|---|
| Lumen (light and reflections, the way we use it) | yes | yes |
| Nanite (full detail close by, smooth far away) | no | yes, "beta" |
| Virtual shadow maps (sharp shadows) | no | yes, "beta" |
| Smooth edges (TSR) | yes, slow | yes, slow |

## What a MacBook Air with M4 can show

**Low in a window of 1920 x 1080, about 35 to 60 pictures a second. Medium about 25 to 40.** Calculated, nobody has measured it:

- The graphics part of an M4 (10 cores) has a quarter of the speed of the RTX 5060 Ti in our PC: 3DMark Steel Nomad Light [3,787](https://www.notebookcheck.net/Apple-M4-10-core-GPU-Benchmarks-and-Specs.835807.0.html) against [16,350](https://www.notebookcheck.net/Nvidia-GeForce-RTX-5060-Ti-Benchmarks-and-Specs.935681.0.html). The 8 core kind is about a fifth slower still (a guess).
- There one picture at 1920 x 1080 takes 3.1 ms at Low, 4.3 at Medium, 5.5 at High. Times 4.3: 13, 19 and 24 ms, if Unreal were as quick on a Mac. It usually isn't, and without a fan the chip slows down after some minutes.
- 16 GB is for everything together: macOS, the editor in which the game runs, the world and the pictures. So close the browser, and take a small or medium map.
- The game measures itself at the first start and will most likely choose Low. That is right.
- When it is slow: first "Sharpness" in the settings of the game, then `-dpcvars=r.AntiAliasingMethod=2`, because Epic advises another way of smooth edges than TSR on a Mac. Only a choice for the player after a look at both.
- When the land is grey and only the windows show: somebody had [that on an M4](https://forums.unrealengine.com/t/mac-build-doesnt-work-for-sm6-but-works-for-sm5/2743881) with 5.8. Put `-TargetedRHIs=SF_METAL_SM6` in the part of the Mac in `Game/Config/DefaultEngine.ini` to compare: the engine asks for both kinds by itself. Then it looks as on an M1.
- **M1:** the engine takes its simpler copy of each model and its older shadows. Good for testing the game, not its looks.

## Steps for the MacBook

For who isn't a programmer. Every command is one line: copy it into the program Terminal and press Return. `bash Scripts/mac.sh check` says at any time what is still missing.

| | Do | Time (a guess) |
|---|---|---|
| 1 | The apple at the top left, "About This Mac", "More Info", "Storage": are 120 GB free? If not, make room, or use an outside SSD for Unreal. Plug in the power | 5 min |
| 2 | App Store: install **Xcode**. Open it once, agree, and turn on only macOS. iOS isn't needed | 30 min |
| 3 | Terminal: `xcodebuild -downloadComponent MetalToolchain` | 5 min |
| 4 | Terminal, the game itself: `git clone --depth 1 --branch riverfold-mac https://github.com/freudarian/OpenTTD2.git ~/Riverfold && cd ~/Riverfold/riverfold-ue5`. `riverfold-mac` is the branch with exactly the version that is in place on the PC, its models, and this script. The thread that builds on the PC makes it | 5 min |
| 5 | `bash Scripts/mac.sh rules`. The last line must begin with GOOD. This can run while Unreal is being downloaded | 20 min, alone |
| 6 | The [Epic Games Launcher](https://www.unrealengine.com/download): sign in, Unreal Engine, Library, install **5.9**. In its options "Engine Source" on, all other platforms and the symbols for debugging off | 1 to 2 hours, alone |
| 7 | `bash Scripts/mac.sh check`. When it says TO DO, do that line and run it again | 5 min |
| 8 | `bash Scripts/mac.sh build`. It makes our part of the program and the sounds | 15 to 30 min, alone |
| 9 | `bash Scripts/mac.sh play`. The first start makes every material and model for this Mac: that can take an hour, with a still picture. Later starts are short | up to 1 hour, alone |

After a new start of the MacBook: `cd ~/Riverfold/riverfold-ue5` first, then the command.

**When something goes wrong:** `bash Scripts/mac.sh send` puts one file on the desktop, `riverfold-mac.zip`, with the texts of all steps. The name of the folder of this user can stand in them. A photo of what looks wrong helps too.

**First look, ten minutes:** the land and the houses show, and not only the windows; a road and a bus line can be built; Cmd + Z takes it back; the game saves, stops and opens the save again; there is sound. Then the evening: [two-computers.md](two-computers.md).

A mouse with a wheel is much easier than the trackpad. Keys such as F2 need the key fn too, unless System Settings, Keyboard, gives them back.

Nothing has to be copied from the PC. The models and materials come with step 4, the sounds are made in step 8. Only the deer from the pack are not there (the pack may not be in a public place): on the MacBook our own deer walk, and that changes no rules.

## For who builds

- `Scripts/mac.sh rules` builds the rules without Unreal and runs the tests named `same`, which compare with the numbers of Windows and Linux (`rules all`: every test). CMake comes by itself from PyPI. Run it before a Mac and a Windows computer play together. See "Playing together" below.
- `Scripts/mac.sh test NAME [options]` runs a test and shows its report. `package Development` makes a program; look first at the signing below.
- `Game/Check/mac.sh` tells without a Mac whether our code still builds for one. Run it before a version that somebody will try on a Mac.

### Playing together with a PC

Every computer carries out the same commands, so all must calculate exactly the same. Tried on 2026-12-31 with the rules built for ARM (Clang, the C++ library of a Mac's kind) in an emulator:

- all 21 tests that compare a world with a fixed number give the same numbers as on a PC
- an ARM processor rounds a number that doesn't fit into a whole one in another way. A build that reports every such number found none in all 296 tests
- `rv_together`, a host on ARM and a guest on x86: equal worlds after 4,301 steps and 198 commands

Version 47, on 2027-01-01: everything still builds for the Apple chip (`Game/Check/mac.sh`: server with rules and windows, models, and the 43 files of the game without a fault). The chip can multiply and add in one step, which would round differently from a PC; the line in `rv/math.h` forbids that, and the compiled code shows that it works, whatever options Unreal gives.

Not tried: Apple's own compiler and processor. `Scripts/mac.sh rules` on the MacBook does that, and it comes first, before anybody plays together.

What was only for Windows, and what is done:

| What | Now |
|---|---|
| `std::atomic<std::shared_ptr>` in `Sim/include/rv/terrain.h`: the library of a Mac doesn't have it, and nearly every file reads that header | `TileSlot`: the older functions there, the same as before on Windows and Linux. 60 of 60 tests of the land gave the same results with both |
| `ws2_32.lib`, the headers in `SimWire.cpp` | only on Windows |
| Folders written as text (`c_str()` is wide on Windows, UTF-8 on a Mac) | `RvPathText` |
| `MP3`, `AddOns` and `Files` stand beside `Riverfold.exe` | on a Mac in the game's own Saved folder: a program there must not write into or beside itself. The buttons that open these folders work the same |
| Only Direct3D 12 asked for | also `SF_METAL_SM6`. Epic's own `BaseEngine.ini` of 5.9 asks for it as well, beside the older one |
| `Scripts/dev.sh` | `Scripts/mac.sh` |
| "Ctrl" and "Alt" in all windows; Epic [says](https://forums.unrealengine.com/t/left-cmd-is-ctrl/297975) that Unreal gives Cmd as Ctrl | the windows say Cmd and Option (`ForMac`, `rvui/shelf.h`) |
| Cmd + H and Cmd + M belong to macOS | hide the windows with Cmd + Shift + H, no sound with Cmd + Shift + M. In the settings the player can choose others |
| "the folder MP3 beside the game" | "the folder MP3 of the game" |
| Capital letters in names of files | no two files differ only in those |

Not done, to look at on the Mac:

- The two add-ons that come along (`AddOns/`) are not in the packaged game: copy them into the folder that the game opens.
- **Signing:** since 5.3 a packaged game runs in a sandbox, [Epic says](https://dev.epicgames.com/documentation/unreal-engine/using-modern-xcode-in-unreal-engine), and the finished kind (Shipping) may then only call others, not host. It needs entitlements of its own before anybody hosts from it. To give the game to others, Apple asks for a paid account. `mac.sh play` needs none of this.
- macOS asks whether a game may look for devices on the network, but [not for what Terminal starts](https://developer.apple.com/documentation/technotes/tn3179-understanding-local-network-privacy), so not with `mac.sh play`. A packaged game will ask: yes, or games at home are not found.
- Warnings about `#pragma warning` in the small files `Sim*.cpp` and `Ui*.cpp`, if the engine counts them as errors.
- `RvEnd.cpp` writes the place of a crash only on Windows. macOS writes its own report: the program Console, "Crash Reports", or the folder `~/Library/Logs/DiagnosticReports`.
