# Riverfold on a Mac

State of 2026-12-30: prepared without a Mac. All our own code builds for a Mac with an Apple chip (`Game/Check/mac.sh`). **Nobody has built or seen the game on one yet.**

## Which Mac

Epic's page for 5.9 ([requirements](https://dev.epicgames.com/documentation/unreal-engine/macos-development-requirements-for-unreal-engine)) and the [release notes](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes) don't agree everywhere. This satisfies both:

| | Needed | Better |
|---|---|---|
| Chip | Apple M1 (simpler picture) or M2 | M3 or newer |
| Memory | 16 GB | 32 GB |
| macOS | 14.5; for the full picture 15 | the newest macOS 15 |
| Xcode | 26.0 | **26.1.1. Not 26.4: it does not work with Unreal** |

A Mac with an Intel chip is not worth trying: Epic names no Nanite for it.

| What makes the picture | M1 | M2 and newer |
|---|---|---|
| Lumen (light and reflections, the way we use it) | yes | yes |
| Nanite (full detail close by, smooth far away) | no, Epic [won't add it](https://www.unrealengine.com/en-US/tech-blog/bringing-unreal-engine-on-macos-up-to-feature-parity-with-windowsprogress-report) | yes, "beta", needs macOS 15 |
| Virtual shadow maps (sharp shadows) | no | yes, "beta", needs macOS 15 |
| Smooth edges (TSR) | yes, slow | yes, slow |

## What may look simpler

- **M1:** the engine takes its simpler copy of each model and its older shadows. Expect plainer houses, softer shadows, and far fewer frames per second in a town. Good for testing the game, not its looks.
- **M2 and newer:** meant to look like Windows. How fast is unknown. 3440 x 1440 at 60 pictures a second is a limit for the Windows computer, not a promise here.
- When it is slow: first "Sharpness" in the settings of the game, then `-dpcvars=r.AntiAliasingMethod=2`, because Epic advises another way of smooth edges than TSR on a Mac. Only a choice for the player after a look at both.
- When the land is grey and only the windows show: somebody had [that on an M4](https://forums.unrealengine.com/t/mac-build-doesnt-work-for-sm6-but-works-for-sm5/2743881) with 5.8. Take the line with `SF_METAL_SM6` out of `Game/Config/DefaultEngine.ini` to compare. Then it looks as on an M1.

## Steps for the MacBook

1. Click the apple at the top left, "About This Mac". Write down the chip, the memory and the macOS. Tell us these three before you install anything.
2. Make room: about 200 GB free is safe (our guess, for Xcode, Unreal and what it builds).
3. Install Xcode 26.1.1 from [Apple's downloads](https://developer.apple.com/download/all/) (a free Apple account is asked). The App Store gives the newest one, which may be a version that does not work. Open it once and agree to its questions.
4. Install the Epic Games Launcher, sign in, and install Unreal Engine 5.9 in the place it offers.
5. Open the program Terminal and get the game: `git clone https://github.com/freudarian/OpenTTD2.git`, then `cd OpenTTD2/riverfold-ue5`. We name the branch when it is time.
6. `bash Scripts/mac.sh build`. The end must say that it succeeded. If not, send us the lines with "error".
7. `bash Scripts/mac.sh play`. The first start takes long, because every material is made for this Mac.
8. A mouse with a wheel is much easier than the trackpad. Keys such as F2 need the key fn too, unless System Settings, Keyboard, gives them back.

The models and materials come with the download. They are not made again on the Mac.

## For who builds

- `Scripts/mac.sh rules` builds the rules without Unreal (needs `cmake`) and runs their tests. The tests named `same` compare with the numbers of Windows and Linux: run it before a Mac and a Windows computer play together. An Apple chip may round differently where a number doesn't fit; that was not tried.
- `Scripts/mac.sh test NAME [options]` runs a test and shows its report. `package Development` makes a program; look first at the signing below.
- `Game/Check/mac.sh` tells without a Mac whether our code still builds for one. Run it before a version that somebody will try on a Mac.

What was only for Windows, and what is done:

| What | Now |
|---|---|
| `std::atomic<std::shared_ptr>` in `Sim/include/rv/terrain.h`: the library of a Mac doesn't have it, and nearly every file reads that header | `TileSlot`: the older functions there, the same as before on Windows and Linux. 60 of 60 tests of the land gave the same results with both |
| `ws2_32.lib`, the headers in `SimWire.cpp` | only on Windows |
| Folders written as text (`c_str()` is wide on Windows, UTF-8 on a Mac) | `RvPathText` |
| `MP3`, `AddOns` and `Files` stand beside `Riverfold.exe` | on a Mac in the game's own Saved folder: a program there must not write into or beside itself. The buttons that open these folders work the same |
| Only Direct3D 12 asked for | also `SF_METAL_SM6`, beside the older one that the engine has by itself. The name of the setting is in Epic's own files; this value is from memory |
| `Scripts/dev.sh` | `Scripts/mac.sh` |

Not done, to look at on the Mac:

- **Ctrl:** Epic [says](https://forums.unrealengine.com/t/left-cmd-is-ctrl/297975) that Unreal gives Cmd as Ctrl on a Mac. So Cmd + Z should undo, but Cmd + H (hide the windows) belongs to macOS. The windows still say "Ctrl".
- The text "Copy MP3 files into the folder MP3 beside the game" is wrong there.
- The two add-ons that come along (`AddOns/`) are not in the packaged game: copy them into the folder that the game opens.
- **Signing:** since 5.3 a packaged game runs in a sandbox, [Epic says](https://dev.epicgames.com/documentation/unreal-engine/using-modern-xcode-in-unreal-engine), and the finished kind (Shipping) may then only call others, not host. It needs entitlements of its own before anybody hosts from it. To give the game to others, Apple asks for a paid account. `mac.sh play` needs none of this.
- macOS may ask whether the game may look for devices on the network. Say yes, or games at home are not found.
- Warnings about `#pragma warning` in the small files `Sim*.cpp` and `Ui*.cpp`, if the engine counts them as errors.
- `RvEnd.cpp` writes the place of a crash only on Windows. Elsewhere the report has less in it.
