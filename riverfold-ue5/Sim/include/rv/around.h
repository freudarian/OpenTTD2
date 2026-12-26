// Riverfold: what stands around a new road or track. A picture of one moment, so the preview can use it on any thread.
#pragma once
#include "rv/building.h"
#include "rv/industry.h"
#include "rv/woods.h"

namespace rv {

struct Surroundings {
	std::shared_ptr<const MapPlan> map;
	std::shared_ptr<const Woods> woods;
	SitesPtr sites;                         ///< Industries.
	std::vector<SitePtr> heads;             ///< Headquarters, as sites with one part.
	std::shared_ptr<const Buildings> buildings; ///< Of the towns.
	int64_t rate = 1000000;                 ///< What building costs now, in millionths of the normal price.

	/** What stands here, or closer than @p room metres. Empty when it is free. */
	const char *InTheWay(Vec3 p, double room) const;
};

} // namespace rv
