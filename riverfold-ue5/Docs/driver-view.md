# The view from the driver's place

A concept, asked for by Joris on 1 January 2027: first person when you follow a vehicle, from the driver's place, with a different front for each. **Nothing of this is in the game yet.** The pictures come from `Art/tools/cabs.cpp` (`rvart_cabs NAME out.bin`, then `Art/tools/preview.py`): our own models, drawn with Blender, not with Unreal.

## What is there

`Way::Ride` ("Ride along, and look ahead") stands 0.4 m before the front and 3.1 m high (ships 14 m, aircraft 4 m), and shows nothing of the vehicle itself. It knows already how a train turns round (`Chaser`, the closed eyes) and how to wait in a depot. Keep all of that.

## What is new

1. **A seat in each vehicle.** One place for each kind, in the axes of the vehicle, beside `MarksOf` in `Art`: `Seat{eye, look, cab}`. Ships have one already: `ShipPlan::bridge`.
2. **The front comes from the vehicle itself.** Bodies are skins that only show their outside, so from the seat the walls are open, and the bonnet, the boiler, the bow with its cargo are there, in the colour of the company. This gives each vehicle its own front without new models. The sketches leave out the same triangles by a sum; **not tried in Unreal**. Plates with two sides are in the way (the front wall of Kestrel, people in the seat): put those in pieces of their own and hide them while somebody sits there.
3. **A cab around it**, as one mesh for each kind, 5,000 to 15,000 triangles, drawn for the vehicle that one rides in and for no other. Needles, wheels and levers are pieces of their own, and show what the rules say: speed, doors, steam, height.
4. **A line with what matters**, in the paper look: name, speed, next stop, load, and for trains the signal. On the right the horn, hide the line, leave. `HideAll` hides it too.

## Cabs

There are 87 kinds with a driver: 28 on roads, 25 engines and sets, 17 ships and 17 aircraft. Each has its own front by 2. Inside, families share a cab, with other colours, instruments and small things:

| Family | For | Sketch |
| --- | --- | --- |
| Open seat of brass and wood | The first bus, truck and van | `truck06` |
| Round bus | Ladybird, Dragonfly, Swallowtail, and trucks and vans up to 1980 | `bus55` |
| Modern road | Firefly, and trucks and vans after 1980 | `bus96` |
| Tram with a crank | Hazel, Linden, Oak. Maple and Silver Birch take the desk of a train | `tram26` |
| Steam | Kestrel, Molehill, Badger, Marigold | `steam` |
| Desk of a train | Diesel, electric, monorail, maglev | `diesel` |
| Bridge of a ship | All ships. The smallest ones get a narrow one | `ship` |
| Cockpit | All aircraft. Helicopters get glass down to the floor, Dandelion is open | `plane` |
| Toy world | Buttons, blocks and clockwork instead of instruments | not drawn yet |

## Rules for the camera

- It is fixed to the body, never to a spring of its own, or the cab trembles against the eye. Only the way it looks may be smooth. The position comes from the same sum as the vehicle in that frame.
- Look around with the mouse, 120 degrees to each side, and back to the front with one click. The wheel zooms. Vertical angle about 50 degrees on every screen, so a wide screen sees more at its sides and not less above; a setting from 40 to 65.
- No shaking, swaying or blur of movement by itself. A small sway is a setting that is off.
- One visible button in the window of the vehicle and in the Camera window, beside the key. Esc goes back to where the camera was.
- While riding, a click on the land builds nothing.

Why: [Xbox Accessibility Guideline 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117) (shaking can be switched off, an angle one can set), [Game accessibility guidelines](https://gameaccessibilityguidelines.com/?p=3295) (the angle).

## To measure and to try

- Light: with its body around it a cab is dark. Either the own body throws no shadow while one rides, and the roof of the cab does, or a small lamp hangs behind the eye. The sketches use such a lamp.
- The near plane of the camera: 10 cm by default. Everything in a cab stays further away than 30 cm.
- [First person rendering](https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-rendering) of Unreal is not needed: a cab stands at its true place and size, so sun and shadows fit. It helps only if a cab is cut off by something.
- Speed at 3440 x 1440: a bus through a large town, a train through a station, a landing. The cab adds almost nothing. The street from 2 m high has not been measured on a moving vehicle. No real mirrors: each one would draw the world again.
- What looks wrong from so near: the land beside tracks, ends of platforms, the insides of depots and tunnels.

## Order

1. Seats for all vehicles, with their own fronts, the line and the button. This alone is first person for everything.
2. The eight cabs of the sketches, for the vehicles that they fit best, then for their families.
3. Needles and levers that move, wipers in the rain, lights at night, the sound from inside.
4. The toy world, helicopters, the open biplane.
