# The quality of the picture

Four levels, single settings, and a first choice by the game itself. In the game since version 38, and measured in it (see below). Quality only changes the picture: the rules never ask for it, so players with different levels keep exactly the same world.

## What the player sees

`Settings`, part "The picture": Low, Medium, High, Ultra, and "Choose for me". Below them the single settings. As soon as one differs from its level, no level is marked. Ultra is what the game always had, so nothing changes for a computer that can show it.

| | Low | Medium | High | Ultra |
| --- | --- | --- | --- | --- |
| Drawn of each side (sharpness) | 50% | 58% | 67% | 67% |
| Light by Lumen | off, one light of the sky | "Lumen Lite" of Unreal 5.8 and later | `sg` 2 | `sg` 3 |
| Shadows, reflections, edges, air | `sg` 0 | 1 | 2 | 3 |
| Small things (`RvDetail`) | half as far | 0.7 | 0.85 | as before |
| What drives and walks in the soft light (from 49) | no | no | no | yes |
| Trees | simple ones to 2,400 m, shadows to 500 m | as High, to 3,000 m | all, to 3,600 m | as before |

"The most" is a fifth step for single settings only: Unreal's Cinematic, meant for films.

## Where it is

- `Ui/include/rvui/quality.h`: `OfQuality` (what a level is), `QualityOf` (which level this is, if any), `Chooser`. Tested without Unreal: `ui_likes_quality`, `ui_likes_settings`.
- `Config/DefaultScalability.ini`: only what differs from Unreal's own levels, with the reason beside each line. Shadows stay on at Low, because a world without them looks flat; `r.ViewDistanceScale` stays 1, or the woods end in the middle of the land; `r.MaterialQualityLevel` and `r.DetailMode` never change, because that makes all materials again. Only names that Unreal made for levels may stand there (`ECVF_Scalability`; every one that is in its own `BaseScalability.ini`). It refuses others with a handled ensure at the start, as `r.Nanite.MaxPixelsPerEdge` in version 38, so there Low and Medium still had the exact shapes of Ultra. From 39 on `RvShowScreen` sets that one.
- `RvScreen.cpp`: `RvShowScreen` sets what differs from what Unreal has. Unreal keeps its own levels in `GameUserSettings.ini`; before this, a lower detail stayed after a restart although the settings said otherwise.
- The numbers for lighter models at Low and Medium come from the models thread, in `RvDetail` and `RvTreeShade`.

## How the game chooses

At the very first start only, or after "Choose for me". It begins with Ultra, looks at a low view over a river with trees (the dearest one), waits 1.5 seconds, and takes the middle time of the graphics card over 1.5 seconds. Above 87% of the time for one picture (60 a second, or the player's limit: 14.5 ms) it goes one level down and looks again. The room is for a world that grows: in the full world of 2020 the dearest view, beside a train, takes 17.2 ms at Ultra, a fifth more than this view in a new world (M, version 38). Where the time of the card is not known it takes that of the whole frame, 15% less, so a picture that only waits for a screen of 60 counts as quick enough. About 3 seconds for each level, so 3 to 12, behind the loading picture; longer below 3 pictures a second. It never changes anything later by itself. It looks at the graphics card only: a slow processor doesn't get a lower level, because that would not help it.

Unreal has a test of its own (`RunHardwareBenchmark`), but with its usual thresholds nearly every card of today gets the highest level, so it says little about this game.

## What a computer needs

Joris, 31 December 2026: the weakest computer on which the game should run well is a gaming computer of three years old. That is an ordinary one of 2023: the card that most players on Steam had then was the RTX 3060, and 16 GB was the usual memory ([December 2023](https://www.techspot.com/news/101374-valve-latest-steam-survey-shows-rtx-4000-series.html)). The RTX 4060 and the processors Ryzen 5 5600 and Core i5-12400 were usual in new ones (from general knowledge).

A proposal. "M" is measured, "E" an estimate. The numbers of `Scripts/dev.sh levels` decide.

| | Minimum: 2023 (E) | Recommended (E) |
| --- | --- | --- |
| Plays | High, 1920 x 1080, 60 pictures a second | Ultra, 2560 x 1440, 60 pictures a second |
| Graphics card | RTX 3060, RTX 4060 or RX 6600 XT, 8 GB | RTX 4070, RTX 5060 Ti or RX 7800 XT, 12 GB or more |
| Processor | 6 cores, as Ryzen 5 5600 or Core i5-12400 | 8 cores, as Ryzen 7 7700 or Core i5-13600 |
| Memory | 16 GB | 32 GB |
| Windows | 10 of 1909.1350 or newer, DirectX 12 with Shader Model 6.6 ([Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/hardware-and-software-specifications-for-unreal-engine)) | the same |
| Disk | 2 GB on an SSD (M: the package takes 1.2) | the same |

How the estimate for the card was made: the low flight took 14.8 ms on the RTX 5060 Ti of Aurora at 3440 x 1440, about 5 ms of it whatever the size and 4.3 ms for each million points drawn. At 1920 x 1080 that is 9 ms. An RTX 3060 has [75% of that speed](https://chipversus.com/compare/geforce-rtx-5060-ti-8gb-vs-rtx-3060), so 12 ms, or up to 16 when the fixed part is larger than thought: Ultra or High. At 2560 x 1440 about 16 ms: High or Medium.

**Low is an extra for older computers**, not a promise: about a GTX 1660 with 6 GB and a Ryzen 5 3600. Also at Low the package holds only programs for Shader Model 6.

Lumen, so Medium and higher, asks for an RTX 2000, RX 6000, Arc A or newer (the same page). Aurora has an RTX 5060 Ti and a Core i9-12900.

**The rules** (M, 31 December 2026, in the cloud on 4 threads of a Xeon of 2.3 GHz, slower than the minimum):

| | 4 km | 8 km | 16 km | 32 km | 32 km, full, 2020 |
| --- | --- | --- | --- | --- | --- |
| Memory in use, MB | 20 | 31 | 62 | 166 | 560 to 700 |
| At most while it is made or loaded, MB | 26 | 56 | 115 | 382 | 940 |
| Making or loading, seconds | 0.3 | 0.5 | 1.2 | 5.3 | 6.3 |
| One step, mean and 99%, ms | 0.01 | 0.01 | 0.01 | 0.02 | 2.4 and 13 |

A step may take 50 ms at the usual speed and 12.5 ms at the highest (4), beside the picture. So the rules are no reason for a better processor. At speed 4 in a full world a few steps are late, and then time goes a little slower for a moment.

**The picture.** The whole game used 2.8 to 4.8 GB of memory in the tests on Aurora, always on the 32 km region (M). With a full world and Windows itself that makes about 9 GB (E): so 16 GB plays every map, and with less than 11 the window for a new game warns above 256 square kilometres. The memory of the graphics card: see "The numbers of version 38". The thread of the game took 4 to 7.5 ms on Aurora (M). A Ryzen 5 5600 has 81% of the speed of one thread of the i9-12900 ([3,254](https://www.cpubenchmark.net/compare/3334vs4811vs4677/Intel-i9-9900K-vs-AMD-Ryzen-5-5600-vs-Intel-i5-12400) against [4,000](https://www.cpubenchmark.net/cpu.php?id=4729)), so 5 to 9 ms there (E), well under the 16.7 of 60 pictures.

**Starting.** On Aurora the first start had the world after 6 to 7 seconds and the views after 10 more, the second start 6 and 6 (M, version 35). The world took as long as on one thread alone, while a processor of 16 cores should need about 2 seconds (E). So perhaps the threads are not shared then. With `-RvSlow` the line "start: world made or loaded, 9000 ms of it was work for many threads and took 1500 ms" tells: when both numbers are about the same, that is it. The disk is read hardly at all, so a slow one matters little (E). The very first start also waits for the graphics card: 38 s on Aurora in version 37, see "The first start of version 37" in [next-build.md](next-build.md).

## The numbers of version 38

Aurora, the full world of 2020 (32 km, a million people), the usual flight, 3440 x 1440 | 1920 x 1080. Memory is that of the card, without what was there before.

| | Pictures a second | Frames above 25 ms | Card, ms | Game, ms | Memory of the card, GB |
| --- | --- | --- | --- | --- | --- |
| Low | 117 , 124 | 40 , 27 | 4.5 , 3.1 | 6.5 , 6.3 | 7.2 , 6.7 |
| Medium | 84 , 92 | 222 , 141 | 6.1 , 4.3 | 6.9 , 6.6 | 7.4 , 7.4 |
| High | 82 , 90 | 22 , 16 | 8.8 , 5.5 | 6.7 , 6.6 | 6.2 , 6.1 |
| Ultra | 69 , 86 | 14 , 26 | 12.1 , 6.9 | 7.0 , 6.8 | 7.4 , 6.9 |

What they taught, and what version 39 does about it (not measured yet):

- **Medium stuttered more than High because of its trees.** Far trees had no shadow and simpler leaves, and every change of that makes the engine set up all trees of a square again. In the flight over 32 km that was about 50 squares in each second at Medium, and none at Low and High (counted along the flight); Medium had 117 of its long frames there. The same change at Ultra cost 1.5 ms in the low flight and saved nothing in the town (`cheap`, row `trees`). So Medium has the trees of High now, and `ShadeTrees` changes one kind of one square in a frame, for Low.
- **Low and Medium had the most memory because of the far shapes.** One simple shape for the houses of a square has no shared points and is kept as a whole: 3.1 MB for the average square of a town and 13 MB for the largest, 6.3 GB for the whole map (counted with `MakeHomes`), where Nanite draws the houses themselves from models that are there anyway. Off at all levels now; `-RvFarTowns` shows them.
- **The land was never forgotten.** Each piece is 160 kB, and a mistake kept all that were ever near, also when nobody saw them: a long game over the whole map would need gigabytes at every level. They go after 1,200 frames now.
- **A brush worked in each frame.** That took 6 ms, and up to 40 when the rules were just working out a step: 22 of the 40 long frames of Low. It works 30 times in a second now, and rather between two steps (`MayBrush`). Most of the others of Low come right after a jump, when much has to be shown for the first time.
- **8 GB is just enough, 6 GB is not.** Windows and other programs need about 1 GB of a card. A game that asks for more than there is gets frames of 200 ms ([report about 5.5, with an answer of Epic](https://forums.unrealengine.com/t/unrecoverable-200ms-gpu-frame-time-after-nearing-local-vram-budget-pc-d3d12-resources-appear-to-page-to-shared-and-not-page-back-when-local-is-available-possibly-related-to-r-rdg-transientallocator/2642549)). The list at the end of each test's log tells what else is large. Known: Nanite 560 MB at every level; pages of shadows 512 MB at Ultra, 256 at High, 192 at Medium; the history of the smooth edges 420 MB at Ultra and about 100 below it.

## The memory of the graphics card

Version 42, the game for players, the full world of 2020, 3440 x 1440, one sample each two seconds (M). Without the 2.9 to 3.3 GB that Windows and other programs had on Aurora before; about 1 GB on an ordinary PC (E).

| | In a town, street, train, GB | For 10 to 20 s in and after a flight over the whole map, GB |
| --- | --- | --- |
| Low | 2.9 to 3.2 | 5.5 |
| Medium | 3.5 to 4.0 | 6.0 |
| Ultra | 4.9 to 5.4 | 7.5 |

So a card of 8 GB holds Low and Medium always, and Ultra except in such a flight. A card of 6 GB holds Low, except in such a flight. Nothing has to go from Low for it; the peak has to.

- **The peak, 2.1 to 2.4 GB at every level.** Land that nobody saw was kept for 1,200 frames: 15 seconds at 80 pictures a second. Counted along the flight, it came to 0.9 GB at Low and 1.5 at Ultra, and 0.2 are needed. From 44 on it goes after 3 seconds: 0.6 at both (`-RvKeepLand`: as before). About 1.5 GB of the peak are not explained; `-RvCardList` writes the largest things to the log before the two long flights and at their end.
- **Always there.** Roads and tracks of the whole full map: 490 MB at every level, 12 million points in 2,476 squares (counted with `MakeLines`). That is the next thing to make lighter if 6 GB must be better.
- **A smaller card for a test:** `CARD="free 2000 5000" LEVELS=0 Scripts/dev.sh levels -RvOpen=full-2020`. The number is what the game may have: 5000 is a card of 6 GB and 7000 one of 8 GB, each with 1 GB for Windows. `-RvFillCard=N` fills the rest: N MB in pieces of 256, each used a little in every picture, so that neither Unreal nor Windows can put them aside. 2000 is the proof: it has to be much worse than `free`, and the card has to be nearly full in `-card.txt`. Windows may take memory from other programs for the game, so close what is not needed. The option of the engine `D3D12.ResidencyDebugBudgetMB` proves nothing on a large card: with 2000 and 5000 the game was as quick as without (M, 42, Low), probably because what Unreal puts aside stays where it is until somebody needs the place.

**What Ultra could still win.** `r.TSR.History.ScreenPercentage=100` saves 1.4 ms (1.3 to 1.7) in the flight and about 300 MB; High and Medium have it already. The still picture is 8% less sharp, about as much as two usual pictures differ anyway, and leaves and thin lines may flicker a little more in movement. Not changed: Ultra is the best picture, and Joris decides. The pair: project files, `riverfold-measure/history-ultra`.

## For tests

The report of each flight ends with what each part of the game took, and the log with the largest things in the memory of the card.

**Comparing two versions.** The processor of one and the same PC can be a fifth slower at one time than at another (40 at Low: 4.9 ms for the game, and 6.0 two minutes later), and the game for players is about a third quicker than the build for tests (39 at Low: 192 and 141 pictures a second). So take the same kind of build for both, let them fly in turns, at least twice each, with nothing else running, and compare the three times one by one. When only the card is slower, look at the picture; when the game and the drawing thread are both slower by the same part, also in things that did not change, it is the PC. The first line of a report names the quality: without `-RvQuality` a very first start chooses one, and Aurora is so near the limit that it may be High or Ultra.


`-RvQuality=0` to `3`, `-RvChoose`, and as before `-RvDetail=`, which is multiplied. The first line of a test's report says the quality (4: no level).

`Scripts/dev.sh levels` flies the usual test at each level, 3440 x 1440 and 1920 x 1080, tells what the memory of the graphics card came to, makes the same pictures at each level, and then lets the game choose.

**To look at in the real game**

1. Change each level and each setting while playing: does the picture stand still, and for how long?
2. Low: no black places where Lumen was, and shadows that don't flicker. The log says "Virtual Shadow Map Page Pool overflow" when there are too few pages (1024 at Low, 1536 at Medium).
3. Restart after choosing Medium: the picture and the settings both still say Medium.
4. A first start: which level, how long it took, and that Aurora gets Ultra. Expected close to the edge: 13.5 to 14.2 ms of 14.5.
