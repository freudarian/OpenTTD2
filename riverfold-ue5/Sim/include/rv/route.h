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
	double grade = 0;                ///< The steepest slope that it may take, below what is possible. 0: what is possible.
	bool patient = false;            ///< Looks longer for room for the bends of a track, and where an end has no direction it takes any.
	bool over = false;               ///< A track goes over the tracks of its own company too, and not only over those of others.
	double lead = 1;                 ///< So many times the usual metres a track goes straight on at an end with a direction.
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

/** What a player asks for: a whole line through some points. */
struct LineWish {
	Draft like;                      ///< The kind of track or road, of bridge, and what else holds for all of it.
	std::vector<Vec2> points;        ///< Its beginning, places where it must come, and its end. An end on a track or road joins it.
	bool flat = false;               ///< With half of the usual slopes, for more metres or money. Otherwise the cheapest that it finds.
	bool both = false;               ///< A highway: also the half for the other direction beside it.
};
struct WholeLine {
	std::vector<Plan> plans;         ///< Each on top of the one before it. Without a problem all of them can be built.
	std::string problem;             ///< Why there is none, for the player.
	Vec3 where;
	size_t leg = 0;                  ///< Behind which of the points the problem is. The plans end there.
	double length = 0;
	int64_t cost = 0;
	int crosses = 0;                 ///< So many own tracks on the same height. Trains wait for each other there.
};
constexpr size_t LINE_MOST = 120;        ///< Pieces that one command builds.
/** Finds ways with FindRoute(), plans each with MakePlan(), and gives the cheapest that can be built. Some hundredths of a second for 10 km, a tenth or two between two platforms. The same on every computer. Safe on any thread. */
WholeLine FindLine(const Terrain &land, const Network &net, const std::vector<House> &houses, const Surroundings &around, const LineWish &wish);

} // namespace rv
