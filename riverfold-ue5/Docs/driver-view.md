# The view from the driver's place

First person while you follow a vehicle: from the driver's seat, over the vehicle's own front. Asked for by Joris on 1 January 2027, made for version 47; wipers, muffled sounds and a cab for vehicles from add-ons came with 48, and then a seat for each of its new vehicles. 47 was seen in Unreal on 1 January: five pictures, all cabs fit and are lit well. What came with 48 was not.

## For the player

- **Get in:** the button with the steering wheel in the window of a vehicle, "See the world as its driver does" in the window Camera, or Shift + T for the vehicle that is chosen. **Get out:** the same key, Esc, "Get out" in the bar at the top, or any tool.
- Pull with any mouse button, or hold the keys that move and turn, to look around, a little further than straight to the side, where the head stops softly. One button looks ahead again. The wheel makes the view wider or narrower.
- The bars for building at the bottom are away, because they would cover the steering wheel. They are back after "Get out".
- The bar at the top: name, load, speed, what the vehicle does now, the horn of all but aircraft and trams, and the vehicle's own window.
- A click on the land builds nothing. A click on another vehicle opens its window, two clicks get out and follow it.
- In a depot one looks from outside until the vehicle comes out. When a train turns round it is dark for a moment, and one sits at the other end.

## How it is made

| Part | Where |
| --- | --- |
| The seat of each vehicle, and its cab. A new engine, bus, truck, ship or aircraft needs a line here, or the tests name it | `SeatOf` in `Art/src/seat.cpp`, `rvart/seat.h` |
| Ten cabs that families share, in the colour of the company, with needles, wheels and levers that move | `Art/src/cab_models.cpp`, pieces `CAB_*` |
| The own front of each vehicle: its body without what stands around the seat | pieces `DRIVER_HOOD`, 139 of them, `HoodOf`. A test says when the number is wrong |
| Changing a vehicle into what its driver sees | `PoseRide`, called by `ARvWorld::SitIn` |
| The head: looking around, zoom, closed eyes. The numbers in the bar | `rvui::Driver` and `DashOf` in `Ui/src/camera.cpp` |
| How far back one may look, for each vehicle | `side` in `rvart/seat.h`, kept by `Driver::Most` |
| Keys, bar and camera | `RvEyes.cpp`, `ARvPlayer::CalcCamera` |

- **The camera stands still in the cab**, because it gets its place after the vehicle has its own, in the same frame: `CalcCamera` comes after all actors ([Actor ticking](https://dev.epicgames.com/documentation/en-us/unreal-engine/actor-ticking-in-unreal-engine)). Nothing shakes or sways by itself ([Xbox guideline 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117)).
- **The angle is measured from top to bottom**, 50 degrees, with the wheel 20 to 65. So a wide screen sees more at its sides, and not less above and below.
- **Nobody looks back** (49, Joris: no insides for every vehicle). The models have no inside, so behind the cab walls are missing while rails, steps and wheels show. The limit is not for the head but for the corners of the picture, because a wide screen sees further: they end 120 degrees from ahead, and 108 in nine vehicles whose hull or boiler shows earlier (`Narrow` in `seat.cpp`). That is 72 degrees of the head at 43:18 and 80 at 16:9, less when zoomed out or looking down. The last ten degrees get ever slower, and back again it goes at once.
- **Every cab has a floor** since 49. Before, who looked far down saw the road.
- **Light:** a lamp without shadows hangs in the cab, as strong as 0.06 of the sun and at least 25 candela. `-RvCabLight=2` is twice as much, `-RvCabLight=0` puts it out.
- `-RvNoCabs` is the camera of before: in front of the vehicle, without a cab. The small views and the journey always use that one.
- It costs one vehicle that is drawn differently. Nothing is looked up for the others.
- **Wipers** (`art::Wipers`) move when it rains or snows at the camera: with a rest of up to 3 seconds in drizzle, without a rest in heavy rain, and they always end their stroke. The open bus of brass and the steam engines have none. They are the needle of a gauge, dark and longer, so they need no piece of their own. The hoods lost the wipers that did not move.
- **Without a driver**: the Ant, Butterfly, Robin, Reindeer, Ginkgo and Dove are seen from their front, without a cab, and the Beluga from its mast.
- **The instrument with sky and land** in an aircraft (`Shows::Bank`): its little wings lean as the aircraft does.
- **A ship that rises**: the Flying fish sails 0.9 m higher on its foils, and the Skimmer rests lower. `art::BodyOf` says where the body is, and the seat goes with it.
- **Sounds through the glass** (`art::HeardIn`): a low-pass filter and a lower loudness for everything outside, less of both for the own engine. The open bus changes nothing, a steam engine hardly, a modern cab most. In a tunnel it is duller still. News, clicks and music stay as they are. `-RvNoHush` turns it off.
- **A vehicle with a model from an add-on** gets the cab of the vehicle that it is `like`, a quarter of a metre behind its own front (`art::PlainSeat`), and its model is not drawn for its driver: nobody knows where that has windows. So there is no hood.
- No mirrors that work: each one would draw the world again.

## Look at this first on the PC

For 49: `Scripts/dev.sh look 49-back` makes 16 pictures with the head turned to the right and to the left as far as it goes, and down: an open bus of 1926 with people on board (and one ahead), and a bus, a train, a ship and an aircraft of the sixties. In none of them anything of the own vehicle hangs in pieces. The scene word is `drive ID WEATHER RIGHT UP`, in degrees.

For 48: `Scripts/dev.sh look 48-driver` makes the bus in the rain, `look 48-box` the bus of the add-on Toy box, and `look 48-ride` 13 pictures of rides: through a tunnel (`48-ride-tunnel-`), of a bus or truck into its depot and out (`48-ride-depot-`), of a train into its depot and out (`48-ride-shed-`), and a train at the end of its line, from its cab and from outside (`48-ride-end-`). They come from the vehicles of the rivals. The program looks for what happens by chance in the next ten minutes, and tries that it happens again after loading. When a picture does not come, the vehicle was there before the camera: say so, then the pictures get more time between them. Then listen, because no picture tells it:

1. Get in and out of a bus in a street: do the sounds glide, without a click? Is the street too dull or too loud? The numbers are in `HeardIn`.
2. Is the own engine still clear, and is a horn of the own train clearer than that of another one?
3. Through a tunnel: dull inside, and clear again behind it.
4. Wipers in drizzle and in heavy rain (`-RvRain=0.2`, `-RvRain=1`). Do they come through the dashboard?

For 47:

`Scripts/dev.sh look 47-driver` makes five pictures without the mouse: a bus, a truck, a train, a ship, an aircraft. Then drive a few minutes yourself.

1. **Is the cab too dark or too bright**, at noon, at night, in a tunnel? Try `-RvCabLight=2` or `0.5`, then tell the number that is right.
2. Does anything tremble at 300 km/h, or far from the middle of a 32 km map? It should not.
3. Is a near part of the cab cut off? All of it is at least 28 cm from the eye, and the camera should draw from 10 cm.
4. Does a cab or a hood come a moment late the first time? Its program for the graphics card may be missing.
5. Speed at 3440 x 1440: a bus through a large town, a train through a large station, a landing. The street has never been measured from 2 m high on a moving vehicle.
6. **Trains that turned round.** They were drawn with their fronts to the wrong side and their lamps at the wrong end, seen in the code and repaired in `RvTraffic.cpp`. `look 48-ride-end`: front, lamps, smoke, doors.
7. **A pale stripe over the whole windscreen of an aircraft in a bend** is no fault. It is the coast of the land beyond the map, 6 to 11 km away, between a sea and a sky of nearly the same tone. It was calculated for the picture `47-driver-plane`: that land is 0.5 to 1.3 degrees high there.

## Known, and left as it is

- While somebody drives, a small view and the shadow show only cab and hood of that vehicle.
- Trams have no bell or horn: there is no recording for it.
- A vehicle from an add-on has no hood of its own. The sound of a one-time horn or whistle counts as the own one when it is less than 40 m away.
- A crash leaves the driver in the seat.
- The angle is not a setting yet, only the wheel. The wipers and the rain on the roof make no sound: there is no recording for them yet.

## Tests

- `rvart_test`, `Seats`: every vehicle with its seat, also turned trams, trains that go back and trains dressed for the toy world. From each the way ahead is free, and nothing is nearer than 28 cm. As far as the head turns, no ray meets a wall that has no inside, and none goes through the floor (`LooksBack`): a new vehicle that fails needs a smaller `side`. Also the plain cab, the strokes of the wipers in all weather, that the own engine is never duller than the rest, and that the wings in the instrument lean the right way.
- `ui_company_faces`: every engine of the rules has a cab.
- `ui_cameras_driver`: the head, that no corner of the picture passes `side` on four shapes of screens, the soft stop, the bar for all vehicles of a living world, and the button.
- `rvart_cabs sheet KIND out.ppm` draws the view from every seat of a kind beside each other, in a second, with two numbers behind it turned to the left and with the wipers on their way. `rvart_cabs NAME out.bin` with `Art/tools/preview.py` makes one good picture.
