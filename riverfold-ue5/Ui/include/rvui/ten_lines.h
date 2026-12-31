// Riverfold: ten roads and tracks beside the houses of a town and through its woods, for the test that draws them in a full world (dev.sh draws).
#pragma once
#include "rv/around.h"

namespace rvui {

struct TenLine { rv::Draft draft; int trees = 0, houses = 0; }; ///< Trees that have to go, and buildings within 40 m of its middle.
/** Each can be built now and stays possible when the others are there. In turn around the town, so that a camera goes from one to the next. Fewer when there is no room. @param around World::Around() on a map. */
std::vector<TenLine> TenLines(const rv::Terrain &land, const rv::Network &net, const rv::Surroundings &around, rv::Vec2 town);

} // namespace rvui
