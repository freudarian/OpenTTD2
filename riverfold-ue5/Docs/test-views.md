# Pictures from any place: `-RvAt=`

For tests only. No button and no key leads here, and players never see it. The code is `Game/Source/Riverfold/Private/RvAt.cpp`.

It puts the camera at a point, beside a vehicle or a station, or in a driver's seat, in any world and in any saved game, and takes one picture for each view. No mouse is used and the window is hidden.

```
UnrealEditor-Cmd.exe Game/Riverfold.uproject -game -RenderOffscreen -ResX=1720 -ResY=720 -ForceRes -unattended -nosplash -nosound
    -RvShots -RvTest=NAME -RvOpen=SAVED "-RvAt=view;view;..." -stdout
```

`-RvOpen=SAVED` opens `Game/Saved/Tests/SaveGames/SAVED.riverfold`; without it the test world is made. Only ever a copy of a player's game goes there. The pictures are `Game/Saved/Shots/NAMEnn-what.png`, with nn the number of the view. 24 views take about two minutes.

## A view

`what:distance:yaw:pitch:seconds:extra`. Everything after `what` may be left out, also in the middle: `bus::180:0:2:seat`.

| Part | Means | Without it |
|---|---|---|
| what | see below | |
| distance | metres from the camera to the thing | 60 |
| yaw | degrees. Of a vehicle it counts from its own direction: 0 looks from behind, 90 at its side, 180 at its front. Of a station from the direction of its platform | 0 |
| pitch | degrees, below 0 looks down | -25 |
| seconds | the world goes on for so long before the picture. The same view several times gives a row that shows what happens | 3 |
| extra | `seat`, `window` or `seat+window` | |

**What**

- `x,y`: a point in metres.
- `town`, `town2`: where the player began, and the first town of the map. `farm`: the farm nearest to `town`.
- `bus`, `truck`, `train`, `ship`, `plane`: vehicles of companies. `car`, `cart`: those of the people of a town. These two exist only near the camera, so a view of a `town` must come first.
- `stop`, `station`, `dock`, `airport`: sorted by how much waits there, the fullest first.
- `#3` after it takes the third one. After a vehicle `#empty` takes the least loaded and `#full` the fullest.
- `newbus`: buys a bus in the own depot nearest to `town`, gives it the two nearest own bus stops and starts it. Later views with `newbus` follow that same bus. This changes the game, so only on a copy.
- `person`: somebody who walks near where the camera was, so a view of a `town` or a `stop` comes first. The camera keeps the side it chose when the person turns.

**Extra**

- `seat`: from the driver's seat of that vehicle. Yaw and pitch then turn the head, as far as a neck can, so 180 ends at about 110 degrees.
- `window`: with the window of that station or vehicle open, and the bars of the game. Without it the picture is bare.

## What the log says

Lines that begin with `Riverfold at:`. First every station with its number and how much waits there, and every vehicle with its number, place and load. Then one line for each picture, with `found` or `NOT FOUND, so it is left out`. A view that is not found takes no picture and the next one follows.

## Examples

```
-RvAt=dock:110:60:-25:4:window;dock:30:60:-14:2
-RvAt=bus:13:90:-8;bus:::::seat+window;bus::90:0:2:seat;bus::180:0:2:seat
-RvAt=town:250:20:-40:8;cart:38:0:-40:12;cart:38:0:-40:12;cart:38:0:-40:12;cart:9:90:-8:2
-RvAt=newbus:25:120:-20:2:window;newbus:14:90:-8:6;newbus:::::seat+window
-RvAt=stop:40:45:-20:4;person:5:90:-3:2;person:5:90:-3:1;person:5:90:-3:1
```

## Limits

- A low view close to a stop or in a narrow street can end inside a house: try other yaws, or a larger distance.
- No animal by name. Deer have their own test, `Scripts/dev.sh shots NAME -RvDeer`.
- A vehicle in its depot has no place of its own, so the view waits at the gate of the depot.
