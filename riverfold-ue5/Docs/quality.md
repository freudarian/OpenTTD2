# The quality of the picture

Four levels, single settings, and a first choice by the game itself. For the version after 37. **Not built in Unreal yet, and nothing here is measured** unless it says so. Quality only changes the picture: the rules never ask for it, so players with different levels keep exactly the same world.

## What the player sees

`Settings`, part "The picture": Low, Medium, High, Ultra, and "Choose for me". Below them the single settings. As soon as one differs from its level, no level is marked. Ultra is what the game always had, so nothing changes for a computer that can show it.

| | Low | Medium | High | Ultra |
| --- | --- | --- | --- | --- |
| Drawn of each side (sharpness) | 50% | 58% | 67% | 67% |
| Light by Lumen | off, one light of the sky | "Lumen Lite" of Unreal 5.8 and later | `sg` 2 | `sg` 3 |
| Shadows, reflections, edges, air | `sg` 0 | 1 | 2 | 3 |
| Small things (`RvDetail`) | half as far | 0.7 | 0.85 | as before |
| Shadows of trees (`RvTreeShade`) | to 500 m | to 1,200 m | all | all |

"The most" is a fifth step for single settings only: Unreal's Cinematic, meant for films.

## Where it is

- `Ui/include/rvui/quality.h`: `OfQuality` (what a level is), `QualityOf` (which level this is, if any), `Chooser`. Tested without Unreal: `ui_likes_quality`, `ui_likes_settings`.
- `Config/DefaultScalability.ini`: only what differs from Unreal's own levels, with the reason beside each line. Shadows stay on at Low, because a world without them looks flat; `r.ViewDistanceScale` stays 1, or the woods end in the middle of the land; `r.MaterialQualityLevel` and `r.DetailMode` never change, because that makes all materials again.
- `RvScreen.cpp`: `RvShowScreen` sets what differs from what Unreal has. Unreal keeps its own levels in `GameUserSettings.ini`; before this, a lower detail stayed after a restart although the settings said otherwise.
- The numbers for lighter models at Low and Medium come from the models thread, in `RvDetail` and `RvTreeShade`.

## How the game chooses

At the very first start only, or after "Choose for me". It begins with Ultra, looks at a low view over a river with trees (the dearest one), waits 1.5 seconds, and takes the middle time of the graphics card over 1.5 seconds. Above 95% of the time for one picture (60 a second, or the player's limit) it goes one level down and looks again. About 3 seconds for each level, so 3 to 12, behind the loading picture; longer below 3 pictures a second. It never changes anything later by itself. It looks at the graphics card only: a slow processor doesn't get a lower level, because that would not help it.

Unreal has a test of its own (`RunHardwareBenchmark`), but with its usual thresholds nearly every card of today gets the highest level, so it says little about this game.

## What a computer needs

From [Epic's list](https://dev.epicgames.com/documentation/en-us/unreal-engine/hardware-and-software-specifications-for-unreal-engine): DirectX 12 with Shader Model 6.6 and Windows 10 1909.1350 or newer, also at Low, because the package holds only programs for Shader Model 6. For Lumen: RTX 2000, RX 6000, Arc A or newer. Older cards belong at Low. A guess from the numbers of Aurora, not measured: an RTX 3060 at 1920 x 1080 shows Ultra or High, a GTX 1060 Low or Medium.

## For tests

`-RvQuality=0` to `3`, `-RvChoose`, and as before `-RvDetail=`, which is multiplied. The first line of a test's report says the quality (4: no level).

`Scripts/dev.sh levels` flies the usual test at each level, 3440 x 1440 and 1920 x 1080, tells what the memory of the graphics card came to, makes the same pictures at each level, and then lets the game choose.

**To look at in the real game**

1. Change each level and each setting while playing: does the picture stand still, and for how long?
2. Low: no black places where Lumen was, and shadows that don't flicker. The log says "Virtual Shadow Map Page Pool overflow" when there are too few pages (1024 at Low, 1536 at Medium).
3. Restart after choosing Medium: the picture and the settings both still say Medium.
4. A first start: which level, how long it took, and that Aurora gets Ultra. Expected close to the edge: about 14 ms of 15.8.
