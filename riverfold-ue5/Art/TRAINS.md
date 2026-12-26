# Trains

`include/rvart/train.h` draws the first train. All designs and names are our own.

| `Car` | What it is | Length | Pivots |
| --- | --- | --- | --- |
| `Kestrel` | Steam locomotive for all kinds of trains, with six large wheels and its own coal and water | 12.3 m | 3.9 m from the middle |
| `Coach` | For passengers, doors at both ends | 18.7 m | 6.1 m |
| `Coal` | Steel wagon for coal, ore, stone and sand | 10.4 m | 2.9 m |
| `Grain` | High wooden wagon with a cover that is rolled up | 11.6 m | 3.5 m |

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

The body follows both pivots, and the frames of the wheels turn with the track on their own. Beyond about 300 m the body, frame and load are enough: leave out the rods.

## Marks

`MarksOf(car)` gives places in the frame of `BodyOf(...)`:

| Kind | Use |
| --- | --- |
| `Smoke` | From the chimney. More when the engine works hard, thick and dark for a breakdown |
| `Steam` | From both cylinders for the first metres after a stop |
| `Front`, `Rear` | The same lamps: white at the head of the train, red at its end. Each comes for both ends of a vehicle, so take the ones whose `way` points out of the train |
| `Inside` | Warm light behind the windows, at night |

Lamp glass has `Surface::Lamp`, and windows have `Surface::Glass`.

## Good to know

- Rails lie 1.5 m apart, measured between their middles, as in the preview of the game.
- All vehicles stay within 3.0 m of width, and leave 11 cm to a platform on straight track. That fits the platforms of `EdgeDistance`.
- The brass plates on tanks, cabs and wagons are free for names and numbers.
- `rvart_export trains.bin -7` writes two trains in a bend, with wagons that are full, half full and empty.
- Nothing of this ran in Unreal or on Windows yet.
