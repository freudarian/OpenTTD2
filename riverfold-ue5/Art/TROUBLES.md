# Disasters

`rvart/trouble.h` draws `World::Trouble()`: an airship, visitors from the sky, two aeroplanes without marks, a cave-in and a submarine. Run `RvMakeAssets` again: 15 pieces are new (980 in all), from `Airship` to `Periscope`. All designs are our own.

```cpp
TroubleArt art;
art.kind = static_cast<TroubleArt::Kind>(d.kind); art.phase = static_cast<TroubleArt::Phase>(d.phase); // The same order.
art.part = d.Part(tick, part);
art.seconds = art.part * d.length / rv::SECOND;
art.seed = d.seed;
art.at = d.Where(tick, part); art.from = d.from; art.to = d.to;
art.ground = [&](double x, double y) { return land.Height(x, y); };
PoseTrouble(art, look);  // For each picture. `look` can be used again.
```

- `parts` keeps its length and order within a phase, so instances can stay. A piece of -1 is not there now.
- `marks` are places for smoke, flames, dust, spray on water (`Steam`) and lamps, with their size now. They change for each picture: feed one emitter per kind from them, or a pool. Without particles the models still tell the story.
- `shake` is for the camera, 0 to 1, when it is near `at`: by at most a few centimetres, and nothing when the player has switched it off.

| Kind | What is drawn |
| --- | --- |
| Airship | 64 m long, its keel at `at`. It noses down and smokes when it falls. Then a wreck of rings and cloth, the cabin, and what the news says it carried (`seed % 4`: instruments, cheese, a pig, a piano). At the end of the minute it sinks away. Four colours of cloth |
| Visitors | A round craft of 17 m with somebody at the controls who waves. Above a truck it shines a beam down: `LIGHT_BEAM`, which needs `M_Beam` (see LANDMARKS.md). On a track it stands on three legs. Its `at` lies 1 m above the rails. After 20 seconds a fence and two tents with telescopes come around it. These things leave when it leaves |
| Raid | Two grey aeroplanes, one behind the other. When they leave, flames and smoke at the factory (`from`) |
| Cave-in | First trembling and dust at the mine. Then broken turf around the dip of `tune::DIP` = 32 m, and a fence. The dip itself is in the land |
| Submarine | 55 m long, the water at `at.z` = 0. It comes up bow first, and its periscope looks around. Under water before and after |

Samples: `rvart_export out.obj -1800` (airship), `-1801` (falls), `-1802` (wreck; `-1812`, `-1822` and `-1832` for the other loads), `-1803` and `-1804` (visitors), `-1805` (raid), `-1806` (cave-in), `-1807` (submarine).
