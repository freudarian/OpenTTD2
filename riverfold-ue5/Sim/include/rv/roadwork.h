// Riverfold: changing a road that exists: another kind, one direction, rails for trams. See Docs/roads.md.
#pragma once
#include "rv/around.h"

namespace rv {

/** Works on every stretch of road from the one nearest to a to the one nearest to b, the shortest way. Only on one stretch when a and b are the same place. The road keeps its place and its height, and traffic goes on. */
struct ChangeRoad {
	enum class What : uint8_t { Type, Flow, Tram, Toll, COUNT };
	int32_t ax = 0, ay = 0, bx = 0, by = 0;   ///< Millimetres.
	What what = What::Type;
	int8_t value = 0;                         ///< Type: a RoadKind. Flow: 0 both ways, 1 only from a to b, -1 only from b to a. Tram: 1 with rails, 0 without. Toll: 0 none, 1 low, 2 normal, 3 high.
	bool houses = false;                      ///< Pull down the houses that stand too close. Otherwise it is refused when there are any.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.ax, s.ay, s.bx, s.by, s.what, s.value, s.houses); }
};

/** What it will do, for the preview. */
struct RoadChange {
	bool ok = false;
	std::string problem;
	Vec3 where;                               ///< Of the problem.
	std::vector<uint32_t> edges;              ///< That change.
	std::vector<uint32_t> touched;            ///< Nodes with another crossing than before.
	std::shared_ptr<const Network> after;     ///< Only when it is possible.
	bool width = false;                       ///< It becomes wider or narrower somewhere.
	bool town = false;                        ///< The road of a town: its council has to agree.
	std::vector<BuildingPtr> houses;          ///< Of towns, that stand too close. Also filled when they are the reason that it is refused, so that the player can be asked.
	int trees = 0;                            ///< That have to go. They are in the price.
	int64_t cost = 0;                         ///< Cents.
};
/** Safe on any thread. @param around World::Around(), null in the test region. */
RoadChange PlanRoadChange(const Network &net, const std::vector<House> &houses, const ChangeRoad &change, const Surroundings *around = nullptr);

/** Why a road has no room for its width, or nullptr. @param pull When given, ordinary houses of towns do not count, and are added here. */
const char *NoRoom(const Network &net, const std::vector<House> &houses, const Edge &road, const Surroundings *around, Vec3 &where, std::vector<BuildingPtr> *pull = nullptr);
/** Cents to pull down a house of a town. */
inline int64_t PullPrice(const Building &b) { return 400000 + 60000 * int64_t(b.Homes() + b.Jobs()); }
/** Whether the stops on a road are still beside its lanes, and not on a crossing. */
bool StopsFit(const Layout &layout, const Edge &road);
bool ClearOfStops(const Layout &layout, uint32_t road, double s); ///< Whether a track may cross the road there. Vehicles that stop need room between the rails and their stop.

} // namespace rv
