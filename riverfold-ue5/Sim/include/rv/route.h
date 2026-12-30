// Riverfold: finds a way over the land for a road or a track, as a row of drafts for one after another.
// For the computer rivals, and for a player who only points at both ends.
#pragma once
#include "rv/around.h"
#include "rv/network.h"

namespace rv {

struct RouteWish {
	Kind kind = Kind::Road;
	RoadKind road = RoadKind::Country;
	Rail rail = Rail::Plain;
	Vec2 a, b;
	Vec2 leave, arrive;              ///< The direction of travel at each end. {0, 0}: any.
	bool level = false;              ///< Both ends have a height of their own.
	double a_z = 0, b_z = 0, a_slope = 0, b_slope = 0;
	double radius = 0;               ///< Of its bends, where there is room. 0: the usual one.
	int manner = -1;                 ///< For a track: 0, 1 or 2 tries only one manner to find room for the bends, so that a caller can spread the work. -1: all of them.
};
struct Route {
	std::vector<Draft> drafts;       ///< From a to b. Give each one the end of the one before it as its a, see Result::end.
	double length = 0;
	double hard = 0;                 ///< Of that, so many metres seem to need a bridge or a tunnel. MakePlan() decides.
	int64_t cost = 0;                ///< About, in cents and in the prices of the first year.
	std::string problem;             ///< Why there is no way, for the player.
	bool more = false;               ///< None yet, but the next manner may find one.
};
/** Around buildings, industries and stations, along the valleys, and over water where it is narrow. It looks at the land only: MakePlan() decides whether each part can be built. The same on every computer. Safe on any thread. */
Route FindRoute(const Terrain &land, const Network &net, const Surroundings &around, const RouteWish &wish);

} // namespace rv
