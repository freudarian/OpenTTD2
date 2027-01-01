# Riverfold for Linux, made on Windows

State of 2027-01-01 (version 47): prepared, **not built, and nobody has seen it**. Our own code is checked for it; nothing has been installed on the PC.

## What the PC needs

| | What | Size |
|---|---|---|
| 1 | The compiler for Linux that belongs to 5.9, and no other: [v26_clang-20.1.8-rockylinux8](https://cdn.unrealengine.com/CrossToolchain_Linux/v26_clang-20.1.8-rockylinux8.exe), from [Epic's page](https://dev.epicgames.com/documentation/unreal-engine/linux-development-requirements-for-unreal-engine). `Engine/Config/Linux/Linux_SDK.json` of our 5.9 names the same. It comes into `C:\UnrealToolchains` and sets `LINUX_MULTIARCH_ROOT` | about 1 to 2 GB to fetch, about 5 installed (a guess) |
| 2 | In the Epic launcher, Unreal 5.9, the three dots, Options, Target Platforms: tick **Linux**, Apply | 5 to 15 GB (a guess: the launcher shows it before "Apply") |
| 3 | Free where the project is: the files of the compiler, all materials once more for Vulkan, and the game | 30 GB (a guess) |

Neither touches Unreal for Windows or asks for a new build of the editor. Programs that are open don't see the new `LINUX_MULTIARCH_ROOT`: `dev.sh linux` looks in the usual folder by itself.

## Steps

1. `Scripts/dev.sh linux check`: says what is still missing, and builds nothing.
2. `Scripts/dev.sh linux Development`, later `linux Shipping`. It ends with one file, `Packaged/riverfold-linux-Shipping.tar.gz`. The Windows packages and their folders MP3 and AddOns are not touched. The first time takes an hour or two (a guess), nearly all for the materials; the cook uses the processor fully, so not while somebody plays or measures.
3. On Linux: `tar xf riverfold-linux-Shipping.tar.gz && Riverfold/Riverfold.sh`.

`riverfold-linux` is a `tar.gz` and no zip, because a zip made on Windows forgets which files are programs.

## Which Linux computer

From [Epic's page](https://dev.epicgames.com/documentation/unreal-engine/linux-development-requirements-for-unreal-engine): a processor of Intel or AMD with 64 bits, glibc 2.28 or later (every large distribution since 2019), kernel 4.18 or later; NVIDIA's own driver 570 or later, or RADV 25 or later for AMD. The card needs the same as on Windows ([quality.md](quality.md)). The Steam Deck is such a computer, much weaker than our weakest PC: not a goal.

A player on Linux can probably also play the Windows version through Proton. That is worth a try before we promise a version of our own, because it costs nothing. Nobody has tried it.

## What is checked without Linux and without Unreal

- Rules, windows and server are built and tested on Linux every time: the cloud is Linux. `rv_server` needs nothing of this page.
- `LINUX=1 Game/Check/strict.sh`: all files of the game with `PLATFORM_LINUX` and letters of 16 bits. On 2027-01-01: 43 files, no fault, no warning.
- Unreal stops on a Mac and on Linux at every warning of Clang, and on Windows it doesn't. Rules, windows and models with those warnings (`-Wall` and a list from memory, without exceptions): none. The warnings about names that hide others are off in both `Build.cs`.
- Names of files: Linux takes `Icon.png` and `icon.png` for two. The code is read here on Linux, so its own files fit. Names of assets come from our own maker, which also finds them, but a wrong one shows only in the package.

## What is different there

| On Windows | On Linux |
|---|---|
| DirectX 12, Shader Model 6 | Vulkan, Shader Model 6, which the engine asks for by itself beside the older one |
| Spare shapes of Nanite models left out | kept, so that an older driver without Nanite still shows something |
| The list of programs of the graphics card (`programs`) comes with the package | none: the first minutes can jerk, as they did on Windows before |
| `MP3`, `AddOns`, `Files` beside the program | the same. In a folder where nobody may write, the game's Saved folder |

## To look at first

It starts and shows the land; models close by are sharp (Nanite); sound; text in the windows; the mouse at the edges; a game with a Windows PC (rules equal, `Docs/two-computers.md`). Without a Linux computer only `Riverfold.sh -nullrhi` can be tried, which says that it starts and no more.
