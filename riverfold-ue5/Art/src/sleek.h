// Riverfold: smooth bodies and shared parts of monorail and maglev trains. Not for the game itself.
#pragma once
#include "plane_kit.h"
#include "rail_kit.h"
#include "rvart/way.h"

namespace rv::art::sleek {

using namespace colour;
using rail::Livery, rail::Black, rail::Lining, rail::Signal, rail::Steel, rail::Pale;
using vehicle::Ivory, vehicle::Chrome, vehicle::Silver, vehicle::Night, vehicle::Red, vehicle::Amber;

inline const Paint Grey = Made(Surface::Metal, 0x6E767B, .5), Snow = Second(Made(Surface::Metal, 0xF8F6EF, .3)), Coal = Made(Surface::Metal, 0x24262B, .4), Glow = Made(Surface::Lamp, 0x9FE3E6, .35), Copper = Made(Surface::Metal, 0xD08350, .3), Straw = Made(Surface::Plain, 0xE0BC62, .9);

inline Level Both(double z, double end, double half, double round) { return {z, end, -end, half, round}; }

/** A body from z = low to top. x goes from -length / 2 to the tip of the nose, or to the same place behind when there is none. */
Fuselage Smooth(double length, double low, double top, double half, double nose, double blunt, double droop, double square);
/** Walls at the ends that are cut off, with folds, a door and a dark place for the track below. `track`: half its width, or 0. */
void EndWall(Shape &s, const Fuselage &f, double x, bool door, const Paint &paint, double track);
/** Painted strip between two angles, over nose and side, on both sides. */
void Strip(Shape &s, const Fuselage &f, double x0, double x1, double a0, double a1, double lift, const Paint &paint);
/** The same between two heights of the straight part. */
void Band(Shape &s, const Fuselage &f, double x0, double x1, double z0, double z1, double lift, const Paint &paint);
/** Strip whose edges go from one pair of heights to another. */
void Sweep(Shape &s, const Fuselage &f, double x0, double x1, double z0, double z1, double z2, double z3, double lift, const Paint &paint);
/** Dark band with windows in it. */
void Row(Shape &s, const Fuselage &f, double x0, double x1, double z0, double z1, double step, double half_wide, const Paint &band, const Paint &frame);
void SideDoor(Shape &s, const Fuselage &f, double x, double low, double wide, double high, const Paint &paint);
/** Long lamp around the nose, white above and red below. */
void NoseLamps(Shape &s, const Fuselage &f, double x, double a, double wide, double high);
void Fence(Shape &s, const Fuselage &f, double x0, double x1, double z0, double z1, int count, const Paint &paint); ///< Openings for air.
/** Cooler on the roof. */
void Cooler(Shape &s, double x, double z, double hx, double hy, const Paint &paint);
void Coupler(Shape &s, double beam, double end); ///< At both ends.
void Tails(Shape &s, double x, double y, double z); ///< Red lamps at both ends.
void Sign(Shape &s, double k, V3 at, int kind, double size, const Paint &paint); ///< Sign on a side: 0 mail horn, 1 ear of grain, 2 drop, 3 paw, 4 moon.

} // namespace rv::art::sleek
