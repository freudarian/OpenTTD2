# Trains

`include/rvart/train.h` draws all 28 locomotives, coaches and wagons on rails, and 22 vehicles for monorail and maglev, which are described in [WAYS.md](WAYS.md). All designs and names are our own.

`Car` has the order of `rv::TrainModels()`, so the number of a model can be cast: `static_cast<rv::art::Car>(model)`. Lengths and pivots are the same as in the rules.

| `Car` | What it is | Length | Pivots, from the middle |
| --- | --- | --- | --- |
| `Kestrel` | Steam locomotive for all kinds of trains | 12.3 m | 3.9 m |
| `Molehill` | Small steam locomotive with a round tank over its boiler | 9.6 m | 2.6 m |
| `Badger` | Heavy steam locomotive: a boiler between two engines that turn in bends | 19.2 m | 6.2 m |
| `Marigold` | Fast and smooth steam locomotive with a tender that turns on its own | 19.8 m | 6.6 m |
| `Lantern` | Diesel railcar of the thirties | 19.0 m | 6.5 m |
| `Juniper` | Diesel with round noses | 15.2 m | 4.8 m |
| `Granite` | Strong diesel: a long hood between two cabs | 19.8 m | 6.6 m |
| `Comet` | Fast diesel with a long nose | 17.8 m | 5.8 m |
| `Tundra` | Modern diesel | 20.0 m | 6.7 m |
| `Breeze` | Coach with a cab in front. Two make a train, and the second one is `turned` | 19.8 m | 6.6 m |
| `Coach` | Wooden coach with doors at both ends | 18.7 m | 6.1 m |
| `Coal` | Steel wagon for coal, ore, stone and sand | 10.4 m | 2.9 m |
| `Grain` | High wooden wagon with a cover that is rolled up | 11.6 m | 3.5 m |
| `Van` | Closed wooden wagon | 11.0 m | 3.2 m |
| `Flat` | Wagon with stakes. `look` says what lies on it | 12.0 m | 3.8 m |
| `Tank` | For everything that flows | 10.4 m | 2.9 m |
| `Cattle` | Open boards. The animals come with `fill` | 11.0 m | 3.2 m |
| `Panorama` | Coach with windows up into the roof | 19.8 m | 6.6 m |
| `Hopper` | Steel wagon that opens below | 14.0 m | 4.6 m |
| `GrainHopper` | Closed, with a round roof | 15.0 m | 5.0 m |
| `SlidingVan` | Walls that slide | 16.0 m | 5.3 m |
| `LongFlat` | For wood, steel and three containers | 18.0 m | 6.0 m |
| `LongTank` | Large and shiny | 15.0 m | 5.0 m |
| `Straw` | Two floors of animals | 16.0 m | 5.3 m |
| `SwiftCoach` | Modern coach | 19.8 m | 6.6 m |
| `Bluebell` | Electric, with two noses that turn in bends | 14.8 m | 4.6 m |
| `Thistle` | Heavy electric | 18.4 m | 6.0 m |
| `Larkspur` | Fast electric | 18.0 m | 5.8 m |

`SizeOf(car)` gives the length between the ends of the buffers, and the distance of the two pivots from the middle. Vehicles stand exactly one length behind each other, so that their buffers touch. In a bend this is measured along the track; a small overlap of the buffers is normal.

## In the game

For each vehicle, take two places on the track, at `pivot` before and behind its middle: x along the track to the front of the train, y to the left, z up, at the top of the rails. Then, in each frame:

```cpp
out.clear();
rv::art::PoseCar(car, front, back, travelled, out);
```

- It always gives the same number of pieces in the same order, so each piece keeps its instance. **A piece of -1 is not there now**, such as the load of an empty wagon. Hide that instance.
- Multiply `scale` and `stretch`, as for industries. The load uses it.
- `travelled` is how far the train has gone, in metres, less when it goes back. All wheels, rods and pistons follow from it, so they never slip. Keep it as a `double`.
- `turned` is for a vehicle that stands with its back to the front of the train, such as an engine at the end.
- `company` colours the engine, the lower half of coaches, and wagons. `goods` colours the load, and `fill` goes from 0 to 1 while the train loads: the load rises inside the wagon.
- `look` is only for `Flat` and `LongFlat`: `Goods::Logs`, `Stack`, `Rolls` or `Containers`. `Goods` has the order of `rv::CargoLook`. The number of pieces stays the same when it changes. Closed wagons, hoppers with a roof and tanks show no load.
- `wire` is for the electric ones: the last pantograph reaches up to `WIRE_HIGH`, 5.45 m above the rails. Set it to false in a depot, and it lies down.
- Parts of long steam locomotives and of `Bluebell` turn on their own. `PoseCar` finds their places on the track from the two pivots, so `x` of both frames must follow the track well.

The body follows both pivots, and the frames of the wheels turn with the track on their own. Beyond about 300 m the body, frame and load are enough: leave out the rods.

## Marks

`MarksOf(car)` gives places in the frame of `BodyOf(...)`:

| Kind | Use |
| --- | --- |
| `Smoke` | From the chimney, or the exhaust of a diesel. More when the engine works hard, thick and dark for a breakdown |
| `Steam` | From the cylinders of a steam locomotive, for the first metres after a stop |
| `Front`, `Rear` | The same lamps: white at the head of the train, red at its end. Each comes for both ends of a vehicle, so take the ones whose `way` points out of the train |
| `Inside` | Warm light behind the windows, at night |
| `Spark` | Where the wire is touched, now and then |

Lamp glass has `Surface::Lamp`, and windows have `Surface::Glass`.

## Good to know

- Rails lie 1.5 m apart, measured between their middles, as in the preview of the game.
- All vehicles stay within 3.0 m of width, and leave 11 cm to a platform on straight track. That fits the platforms of `EdgeDistance`.
- The brass plates on tanks, cabs and wagons are free for names and numbers.
- `rvart_export one.bin -31000` to `-31049` writes one train vehicle alone, `-31100` to `-31116` a road vehicle, `-31200` to `-31211` a ship and `-31300` to `-31311` an aircraft, in the order of their lists, and prints its length.
- `rvart_export trains.bin -7` writes two trains in a bend, with wagons that are full, half full and empty. `-400` to `-406` write all kinds beside each other: steam, two times diesel, electric, old wagons, new wagons and coaches (`SampleCars`).
- Nothing of this ran in Unreal or on Windows yet.
