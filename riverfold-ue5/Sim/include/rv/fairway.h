// Riverfold: canals as ships see them. The chart (water.h) is too coarse for them, so they are lines that join it at their ends.
// They follow from the network, so they are not saved. See Docs/ships.md.
#pragma once
#include "rv/network.h"
#include "rv/water.h"
#include "rv/safe.h"

namespace rv {

/** Never changed once made, so that every thread can read it. */
class Fairways {
public:
	/** Where canals meet or end, and where one passes through natural water. */
	struct Spot {
		uint32_t node = 0;                 ///< Of the network. 0: in the middle of a canal.
		Vec2 p, out;                       ///< Out: away from the canal, at an end. Else 0.
		bool wet = false;                  ///< In natural water. Ships can come in and go out here.
		std::vector<int> links;
	};
	struct Sluice { Lock lock; double at; }; ///< Metres from the beginning of the link.
	struct Link {
		uint32_t edge = 0;
		int a = 0, b = 0;                  ///< Spots.
		std::vector<Vec2> line;            ///< From a to b, about 8 m between its points.
		double length = 0;
		std::vector<Sluice> locks;
	};
	std::vector<Spot> spots;
	std::vector<Link> links;

	static std::shared_ptr<const Fairways> Make(const Network &net);
	/** The link that goes through a place, and how far from its beginning. -1: none. */
	int Find(Vec2 p, double room, double *at = nullptr) const;
	const Lock *LockOf(uint32_t id) const;
	Vec2 PlaceOf(const Link &link, double at) const;
};
using FairwaysPtr = std::shared_ptr<const Fairways>;

/** Something on a way through canals where only one ship can be. */
struct Passage {
	uint32_t id = 0;                       ///< Of a lock, or of the node where canals meet.
	bool lock = false, upper = false;      ///< Upper: the ship comes from the high water.
	bool taken = false;                    ///< It is this ship's turn.
	double at = 0;                         ///< Metres along its way to the middle.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.lock, s.upper, s.taken, s.at); }
};

/** One stretch of a way: over open water, or through canals. */
struct Leg {
	bool canal = false;
	std::vector<Vec2> points;
	std::vector<Passage> gates;               ///< `at` from the beginning of this leg.
};
struct Voyage {
	bool ok = false;
	std::vector<Leg> legs;
	double length = 0;                     ///< Metres, with the time for locks.
	int looked = 0;                        ///< Ways over open water that were searched.
};

bool FitsCanals(const ShipSize &size);     ///< So small that two can pass, and go below each bridge.
/** Where a ship starts. In a canal it can only go on, unless there is no other way. */
struct Start { Vec2 p, dir; };
using SeaSearch = SafeFunction<const SeaWay &(Vec2 a, Vec2 b)>;
/** The best way, over open water and through canals. */
Voyage FindVoyage(const Sea &sea, const Fairways *canals, const Start &from, Vec2 to, const SeaSearch &search);
/** Whether a ship can come from one part of the water to another one, see Sea::part. */
bool Joined(const Sea &sea, const Fairways *canals, int part, int other);

} // namespace rv
