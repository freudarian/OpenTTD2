// Riverfold: what stands on the map, in squares, so that a question about one place does not have to look at all of it. See Docs/economy.md, "A late game".
#pragma once
#include "rv/around.h"
#include "rv/rails.h"
#include "rv/station.h"
#include "rv/streets.h"

namespace rv {

/** Pointers to things, each in all squares that it can matter for. */
template <class T> class Squares {
public:
	static constexpr int CELL = 256, COLUMNS = 2 * REGION_HALF / CELL;
	static int CellOf(double metre) { return std::clamp(int(std::floor((metre + REGION_HALF) / CELL)), 0, COLUMNS - 1); }
	void Add(const T &thing, Vec2 low, Vec2 high) { for (int y = CellOf(low.y); y <= CellOf(high.y); y++) for (int x = CellOf(low.x); x <= CellOf(high.x); x++) this->found.push_back({y * COLUMNS + x, &thing}); }
	void Close()
	{
		std::stable_sort(this->found.begin(), this->found.end(), [](const Found &a, const Found &b) { return a.cell < b.cell; });
		this->start.assign(size_t(COLUMNS) * COLUMNS + 1, 0);
		for (const Found &f : this->found) this->start[size_t(f.cell) + 1]++;
		for (size_t i = 1; i < this->start.size(); i++) this->start[i] += this->start[i - 1];
	}
	/** Whether @p test is true for one of those that can matter here. */
	template <class F> bool Any(Vec2 p, const F &test) const
	{
		const size_t cell = size_t(CellOf(p.y) * COLUMNS + CellOf(p.x));
		for (uint32_t i = this->start[cell]; i < this->start[cell + 1]; i++) if (test(*this->found[i].thing)) return true;
		return false;
	}
private:
	struct Found { int cell; const T *thing; };
	std::vector<Found> found;
	std::vector<uint32_t> start;
};

/** For Surroundings: made once, and again when one of these lists is another one. */
struct Footprints {
	static constexpr double ROOM = 40;     ///< Questions with more room around the place must look at everything.
	Footprints(SitesPtr sites, RailsPtr rails, StreetsPtr streets, LayoutPtr layout);
	const SitesPtr of_sites;
	const RailsPtr of_rails;
	const StreetsPtr of_streets;
	const LayoutPtr of_layout;
	Squares<WorksSite> sites;
	Squares<Depot> depots;
	Squares<Yard> yards;
	Squares<Slab> slabs;                   ///< Platforms, yards, docks and airports.
	LayoutPtr air;                         ///< Only the airports with a runway.
};

} // namespace rv
