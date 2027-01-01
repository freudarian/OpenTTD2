# The view from the driver's place

First person while you follow a vehicle: from the driver's seat, over the vehicle's own front. Asked for by Joris on 1 January 2027, made for version 47. **Not built in Unreal yet.** The pictures come from our own models, drawn with Blender.

## For the player

- **Get in:** the button with the steering wheel in the window of a vehicle, "See the world as its driver does" in the window Camera, or Shift + T for the vehicle that is chosen. **Get out:** the same key, Esc, "Get out" in the bar at the top, or any tool.
- Pull with any mouse button, or hold the keys that move and turn, to look around: 120 degrees to each side. One button looks ahead again. The wheel makes the view wider or narrower.
- The bar at the top: name, load, speed, what the vehicle does now, the horn of trains and ships, and the vehicle's own window.
- A click on the land builds nothing. A click on another vehicle opens its window, two clicks get out and follow it.
- In a depot one looks from outside until the vehicle comes out. When a train turns round it is dark for a moment, and one sits at the other end.

## How it is made

| Part | Where |
| --- | --- |
| The seat of each of the 88 vehicles, and its cab | `SeatOf` in `Art/src/seat.cpp`, `rvart/seat.h` |
| Ten cabs that families share, in the colour of the company, with needles, wheels and levers that move | `Art/src/cab_models.cpp`, pieces `CAB_*` |
| The own front of each vehicle: its body without what stands around the seat | pieces `DRIVER_HOOD`, 86 of them, `HoodOf` |
| Changing a vehicle into what its driver sees | `PoseRide`, called by `ARvWorld::SitIn` |
| The head: looking around, zoom, closed eyes. The numbers in the bar | `rvui::Driver` and `DashOf` in `Ui/src/camera.cpp` |
| Keys, bar and camera | `RvEyes.cpp`, `ARvPlayer::CalcCamera` |

- **The camera stands still in the cab**, because it gets its place after the vehicle has its own, in the same frame: `CalcCamera` comes after all actors ([Actor ticking](https://dev.epicgames.com/documentation/en-us/unreal-engine/actor-ticking-in-unreal-engine)). Nothing shakes or sways by itself ([Xbox guideline 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117)).
- **The angle is measured from top to bottom**, 50 degrees, with the wheel 20 to 65. So a wide screen sees more at its sides, and not less above and below.
- **Light:** a lamp without shadows hangs in the cab, as strong as 0.06 of the sun and at least 25 candela. `-RvCabLight=2` is twice as much, `-RvCabLight=0` puts it out.
- `-RvNoCabs` is the camera of before: in front of the vehicle, without a cab. The small views and the journey always use that one.
- It costs one vehicle that is drawn differently. Nothing is looked up for the others.
- No mirrors that work: each one would draw the world again.

## Look at this first on the PC

`Scripts/dev.sh look 47-driver` makes five pictures without the mouse: a bus, a truck, a train, a ship, an aircraft. Then drive a few minutes yourself.

1. **Is the cab too dark or too bright**, at noon, at night, in a tunnel? Try `-RvCabLight=2` or `0.5`, then tell the number that is right.
2. Does anything tremble at 300 km/h, or far from the middle of a 32 km map? It should not.
3. Is a near part of the cab cut off? All of it is at least 28 cm from the eye, and the camera should draw from 10 cm.
4. Does a cab or a hood come a moment late the first time? Its program for the graphics card may be missing.
5. Speed at 3440 x 1440: a bus through a large town, a train through a large station, a landing. The street has never been measured from 2 m high on a moving vehicle.
6. **Trains that turned round.** They were drawn with their fronts to the wrong side and their lamps at the wrong end, seen in the code and repaired in `RvTraffic.cpp`. Look at one from outside before and after a terminus: front, lamps, smoke, doors.

## Known, and left as it is

- While somebody drives, a small view and the shadow show only cab and hood of that vehicle.
- Buses and trucks have no horn: there is no sound for it.
- Vehicles with a look from an add-on have no cab. One looks from before their front.
- A crash leaves the driver in the seat.
- The angle is not a setting yet, only the wheel. Wipers, and a sound from inside, are not made.

## Tests

- `rvart_test`, `Seats`: every vehicle with its seat, also turned trams, trains that go back and trains dressed for the toy world. From each the way ahead is free, and nothing is nearer than 28 cm.
- `ui_cameras_driver`: the head, the bar for all vehicles of a living world, and the button.
- `rvart_cabs sheet KIND out.ppm` draws the view from every seat of a kind beside each other, in a second. `rvart_cabs NAME out.bin` with `Art/tools/preview.py` makes one good picture.
