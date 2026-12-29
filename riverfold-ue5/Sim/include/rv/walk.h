// Riverfold: how far people walk to a station: around water and tracks, over bridges, and through its entrances.
#pragma once
#include "rv/station.h"

namespace rv {

/** What keeps people away from a station. The setting Setting::Walking. */
enum class Barrier : uint8_t { None, Water, Tracks, COUNT }; ///< Tracks: also water, and only entrances lead to platforms.

/** Metres on foot from one station, in squares. For the rules and for the picture: the area that a station really serves. */
class Walk {
public:
	static constexpr double CELL = 20;     ///< Metres.
	static constexpr float FAR = 1e9f;     ///< Nobody gets there.

	/** @param berths The stops of one station, or of a plan. All in @p layout. */
	Walk(const Place &place, const Layout &layout, const std::vector<const Berth *> &berths, Barrier barrier);
	bool Open() const { return this->cells.empty(); } ///< Nothing is in the way, so everything within the reach of a stop is served.
	/** Whether somebody at this place walks to one of the stops which carry this. */
	bool Reaches(Vec2 p, Cargo cargo) const;
	double Metres(Vec2 p) const;           ///< To the nearest stop.

private:
	struct Source { const Berth *berth; double reach; };
	std::vector<Source> stops;
	Vec2 low;
	int across = 0, down = 0;
	std::vector<std::vector<float>> cells; ///< For each stop. Stops with the same reach that carry the same share one: see `same`.
	std::vector<int> same;
	double On(size_t stop, Vec2 p) const;
};

} // namespace rv
