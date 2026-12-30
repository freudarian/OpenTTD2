// Riverfold: towns and industries seen from far away. Many pieces become one simple shape.
#pragma once
#include "street.h"
#include <span>

namespace rv::art {

/** Whether this piece has a simple shape for far away. */
bool HasFar(int piece);
/** False for pieces that only industries, stations, airports, docks and depots have. */
bool InTown(int piece);

struct FarArt {
	V3 origin;               ///< Taken off all places, so that they stay precise. Usually the middle of the square.
	bool openings = true;    ///< Windows and doors. Leave them out from about 3 km.
	double smallest = 0;     ///< Metres. Leaves out pieces that are smaller than this in all ways.
};
struct FarTown {
	Shape shape;                 ///< All of it, with paint that is already tinted. For the same material as BuildStation's.
	std::vector<Placement> rest; ///< Of the pieces with DetailOf 0 and 1 those without a simple shape. Place these as always.
};
/** What BuildTown, BuildHouse, BuildYard and the like gave for one square, joined. Safe on any thread. */
FarTown JoinFar(std::span<const Placement> all, const FarArt &art);

} // namespace rv::art
