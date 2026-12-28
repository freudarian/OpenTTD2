// Riverfold: roundabouts. A ring is made of short one-way roads, so everything else about roads holds for it as well.
#pragma once
#include "rv/streets.h"
#include "rv/rails.h"

namespace rv {

struct RingDraft {
	int32_t x = 0, y = 0;                  ///< Millimetres. The nearest crossing becomes a roundabout.
	int32_t radius = 0;                    ///< Millimetres, to the middle of the road. 0: 28 m, or the largest one below that which fits.
	bool houses = false;                   ///< Pull down the houses in the way. Otherwise it is refused when there are any.
	bool operator==(const RingDraft &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y, s.radius, s.houses); }
};
struct RingPlan {
	bool ok = false;
	std::string problem;                   ///< For the player.
	Vec3 where;
	double radius = 0;
	int64_t cost = 0;
	/** First the roads are divided where the ring will be. Then the ring takes the place of what lies inside. The world gets them one after the other, so that vehicles, stops and depots can follow. */
	std::shared_ptr<Network> divided, after;
	std::map<uint32_t, std::vector<uint32_t>> split;
	std::vector<uint32_t> gone;            ///< Of `divided`: they must be empty, see Traffic::Holds.
	std::vector<uint32_t> fresh, touched;  ///< As in Plan.
	std::vector<BuildingPtr> houses;       ///< That have to go. Their price is in the cost.
	LayoutPtr layout;                      ///< Following `divided`. The same for the ring.
	StreetsPtr streets;
};
/** The preview and the building use the same plan. Safe on any thread. */
RingPlan PlanRing(const Place &place, const LanesPtr &lanes, const LayoutPtr &stations, uint8_t company, const RingDraft &draft, const Surroundings *around = nullptr);
/** A piece of a roundabout: who drives there goes first. */
bool OnRing(const Edge &edge);

} // namespace rv
