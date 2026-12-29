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

/** The measures of a yard, in metres. Trams are longer and need wider bends. */
struct BayShape {
	double bend, length;         ///< Radius of its ways, and the length of a bay.
	double edge;                 ///< From the pavement to the lane along the front.
	double slip, slip_bend, lead; ///< The slip road back to the road, measured along it, its radius, and the straight pieces at its ends.
	double First() const;        ///< Along the road, from where a vehicle leaves its lane to the first bay.
	double Last() const;         ///< And from the last bay to where it is back in the lane.
	double Deep() const;         ///< The whole yard, away from the road.
};
const BayShape &ShapeOf(bool rails);
/** Metres along the road between the way in and the way out. */
double BaysLong(int count, bool rails = false);
/** Adds a yard to a layout. @param from Where it begins along the road. @param side 1: on the side of Direction.Left(). @param z Its ground. */
Slab &AddBays(Layout &layout, uint32_t station, StopKind kind, const Edge &edge, double from, int count, int side, double z, bool rails = false);
enum class BayPart : uint8_t { In, Out, Join, COUNT }; ///< From the lane into the bay, out of it to the edge of the road, and back into the lane.
/** The way of a vehicle, with points at equal distances. */
std::vector<Vec3> BayLine(const Lanes &lanes, const Berth &bay, double z, BayPart part, bool far = false); ///< Far: from or to the other lane, across the one beside the yard. Only roads with one lane for each direction.
bool BayFar(const Lanes &lanes, const Berth &bay);        ///< Whether one can cross the road here.
double BayGate(const Lanes &lanes, const Berth &bay, Way way, bool out); ///< In this direction of the road: where the way in leaves the lane, or the way out ends. Also from the other side.
Way BaySide(const Lanes &lanes, const Berth &bay);        ///< The direction of the road from which one can drive in.
double BayEntry(const Lanes &lanes, const Berth &bay);    ///< In that direction: where the way in leaves the lane.
double BayExit(const Lanes &lanes, const Berth &bay);     ///< And where the way out ends.
bool OnBays(const Slab &slab, Vec2 p, double room);
/** The building over the bays, when Slab::cover is set. Vehicles drive through it: leave its front and back open. */
struct BayHall {
	Vec3 p;                      ///< The middle of its floor.
	Vec2 front;                  ///< To the road, where the vehicles leave their bays.
	double length = 0, depth = 0, height = 0; ///< Length: along the road.
	std::vector<Vec2> columns;   ///< Between the bays, where nobody drives.
};
BayHall HallOver(const Lanes &lanes, const Layout &layout, const Slab &slab);
double FromBays(const Slab &slab, Vec2 p);                ///< Metres to its ground. 0 or less: on it.

} // namespace rv
