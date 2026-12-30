// Riverfold: what stands around a new road or track. A picture of one moment, so the preview can use it on any thread.
#pragma once
#include "rv/building.h"
#include "rv/industry.h"
#include "rv/woods.h"
#include <set>

namespace rv {

struct Layout;
using LayoutPtr = std::shared_ptr<const Layout>;
struct Rails;
struct Lands;
using RailsPtr = std::shared_ptr<const Rails>;
struct Streets;
using StreetsPtr = std::shared_ptr<const Streets>;
struct Footprints;

struct Surroundings {
	std::shared_ptr<const MapPlan> map;
	std::shared_ptr<const Woods> woods;
	SitesPtr sites;                         ///< Industries.
	std::vector<SitePtr> heads;             ///< Headquarters, as sites with one part.
	std::shared_ptr<const Buildings> buildings; ///< Of the towns.
	LayoutPtr layout;                       ///< Platforms and stops.
	RailsPtr rails;                         ///< Signals, depots and waypoints.
	StreetsPtr streets;                     ///< Depots beside roads and their waypoints.
	std::shared_ptr<const Harbours> harbours; ///< Shipyards and buoys.
	std::shared_ptr<const Lands> lands;     ///< That companies have bought.
	std::shared_ptr<const std::vector<WallBed>> strips; ///< Land behind walls that are planned but not there yet.
	bool level_crossings = true;            ///< Whether roads and tracks may cross at the same height.
	bool free = false;                      ///< Setting::Creative: objects cost nothing, and everybody may place and remove them.
	bool stops_for_all = false;             ///< Whether stops may stand on roads of other companies.
	uint8_t company = 0;                    ///< Who builds. 0: a town.
	std::set<uint8_t> hosts;                ///< Companies that let the trains of this one in. It may join its tracks to theirs.
	int32_t year = 1930;                    ///< Of the calendar.
	int64_t rate = 1000000;                 ///< What building costs now, in millionths of the normal price.
	std::shared_ptr<const Footprints> footprints; ///< The industries, depots and platforms above in squares, to find them quickly. The answers are the same without.
	const Parallel *workers = nullptr;      ///< For large plans, while a command or a step runs. The result is the same without.

	/** What stands here, or closer than @p room metres. Empty when it is free. */
	const char *InTheWay(Vec3 p, double room) const;
	bool ForeignLand(Vec2 p, double room = 0) const; ///< Bought by somebody else than who builds.
	bool OnStation(Vec3 p, double room) const; ///< Platforms and station buildings. Far above them is free.
};

} // namespace rv
