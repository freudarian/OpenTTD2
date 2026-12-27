// Riverfold: yards with bays beside a road, for busy stops of buses and trucks.
//
//        back lane    <- they come in around the back
//     | | | | | |     bays, with the front towards the road
//        front lane   -> and leave along the front
//   ==in==========out==  the lane beside it
//
// Such a yard is a Slab with `bays` above 0, and one Berth for each bay. See Docs/roads.md.
#pragma once
#include "rv/streets.h"

namespace rv {

/** Metres along the road between the way in and the way out. */
double BaysLong(int count);
/** Adds a yard to a layout. @param from Where it begins along the road. @param side 1: on the side of Direction.Left(). @param z Its ground. */
Slab &AddBays(Layout &layout, uint32_t station, StopKind kind, const Edge &edge, double from, int count, int side, double z);
enum class BayPart : uint8_t { In, Out, Join, COUNT }; ///< From the lane into the bay, out of it to the edge of the road, and back into the lane.
/** The way of a vehicle, with points at equal distances. */
std::vector<Vec3> BayLine(const Lanes &lanes, const Berth &bay, double z, BayPart part);
Way BaySide(const Lanes &lanes, const Berth &bay);        ///< The direction of the road from which one can drive in.
double BayEntry(const Lanes &lanes, const Berth &bay);    ///< In that direction: where the way in leaves the lane.
double BayExit(const Lanes &lanes, const Berth &bay);     ///< And where the way out ends.
bool OnBays(const Slab &slab, Vec2 p, double room);
double FromBays(const Slab &slab, Vec2 p);                ///< Metres to its ground. 0 or less: on it.

} // namespace rv
