// Riverfold: what the makers of the cabs and the rules for the driver's place both need. Not for the game itself.
#pragma once
#include "rvart/seat.h"

namespace rv::art {

/** What a needle or a part shows. */
enum class Shows : uint8_t { Speed, Load, Power, Turn, Hour, Minute, Bank, Rest };

/**
 * A cab as it was drawn for one vehicle, in its axes. Left and right are as on the screen: y is to the left. The engine counts y to the right,
 * so a model is seen as in a mirror, and the cab is turned over at the end: see Mirrored().
 */
struct CabPlan {
	V3 origin, eye;              ///< Middle of the lower edge of the windscreen.
	double half = 1, high = 1;   ///< Half the width and the height of its glass.
	double down = .15, deep = 2; ///< deep: from the windscreen to the wall behind the driver.
	struct Dial { Frame at; double r; Shows shows; double rest; };
	std::vector<Dial> dials;     ///< Round faces. Rest: its needle never moves.
	struct Part { int piece; Frame at; Shows shows; double from, to; double scale = 1; }; ///< Turned around its z from one angle to another.
	std::vector<Part> parts;
	struct Wiper { Frame at; double reach, from, to; }; ///< On the outside of the glass. 0 is upright, above 0 to the left.
	std::vector<Wiper> wipers;
};
const CabPlan &PlanOf(Cab cab);
/** Whether the cab stands at a place in the frame of the body. `ahead`: how far before the lower edge of the windscreen. */
bool InCab(const Seat &seat, V3 p, double ahead);
const Seat &SeatOfHood(int hood);

/** Axes of something flat that looks at the driver: z comes out of it, y is its top and x its right. `lie`: 0 upright, 1 flat. */
inline Frame DeskAt(V3 at, double lie) { Frame f; f.o = at; f.z = Norm({-(1 - lie), 0, lie}); f.x = {0, -1, 0}; f.y = Cross(f.z, f.x); return f; }
/** Axes on a surface that leans: z runs up along it, y to the left and x away from the driver. */
inline Frame Lean(V3 at, double back) { Frame f; f.o = at; f.z = Norm({-back, 0, 1}); f.x = Cross(f.y, f.z); return f; }
/** The same thing in the mirror, for a part that is the same on both sides of its own x = 0. */
inline Frame Mirrored(const Frame &f) { const auto m = [](V3 v) { return V3{v.x, -v.y, v.z}; }; return {m(f.o), -m(f.x), m(f.y), m(f.z)}; }

} // namespace rv::art
