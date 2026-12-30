// Riverfold: why a train, bus, truck or tram finds no way, and where. It only looks, and changes nothing. See Docs/trains.md, "Why it is lost".
#pragma once
#include "rv/world.h"

namespace rv {

struct LostWhy {
	std::string text;                      ///< For the player: what is wrong and what helps. Empty: nothing was found.
	bool at = false;                       ///< There is a place to look at.
	Vec2 place;
};
/** Takes as long as looking for the way itself, so ask it when a player looks, not in each frame. The last answers are kept: asking again costs nothing while roads, tracks and orders are the same. */
LostWhy WhyLost(const World &world, const RealTrain &train);
LostWhy WhyLost(const World &world, const RoadVehicle &vehicle);

} // namespace rv
