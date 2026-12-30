// Riverfold: where ships can go. A chart with the depth of all water and the height under bridges, and ways over it.
// The chart follows from the land, the map and the network, so it is not saved. See Docs/ships.md.
#pragma once
#include "rv/industry.h"
#include <memory>

namespace rv {

/** What a ship needs, in decimetres. */
struct ShipSize {
	int32_t draught = 12;                  ///< From the water down to its keel.
	int32_t beam = 50;                     ///< Its width.
	int32_t height = 50;                   ///< From the water up to its highest point.
	bool operator==(const ShipSize &) const = default;
	auto operator<=>(const ShipSize &) const = default;
};

/** Never changed once made, so that every thread can read it. */
class Chart {
public:
	static constexpr int CELL = 16;        ///< Metres between the points of the chart.
	static constexpr uint8_t OPEN = 255;   ///< In `head`: no bridge.

	static std::shared_ptr<const Chart> Make(const Place &place, Vec2 reach, const Parallel &parallel);
	/** After something changed between these corners: land, a road or a track. Gives the same as making it again. Null: nothing changed for ships. */
	struct Area { Vec2 low, high; };
	std::shared_ptr<const Chart> Changed(const Place &place, const std::vector<Area> &areas, const Parallel *parallel = nullptr) const;

	int Side() const { return this->side; } ///< Points along each side, from the low corner on.
	int IndexOf(Vec2 p) const;             ///< The nearest point, or -1 outside the map.
	Vec2 PointOf(int index) const { return {this->low.x + (index % this->side + 0.5) * CELL, this->low.y + (index / this->side + 0.5) * CELL}; }
	double Depth(Vec2 p) const { const int i = this->IndexOf(p); return i < 0 ? 0 : this->depth[size_t(i)] / 10.0; } ///< Metres, at most 25. 0: land, or rapids.
	bool operator==(const Chart &o) const { return this->side == o.side && this->depth == o.depth && this->head == o.head; }

	std::vector<uint8_t> depth;            ///< Decimetres: the least around each point. 0 on land and in rapids.
	std::vector<uint8_t> head;             ///< Half metres between the water and a bridge, or OPEN.

private:
	Vec2 low;
	int side = 0;
	/** A piece of it that is worked out apart. */
	struct Piece {
		int x0, y0, x1, y1;
		std::vector<uint8_t> depth{}, head{};
		size_t At(int x, int y) const { return size_t(y - this->y0) * size_t(this->x1 - this->x0) + size_t(x - this->x0); }
	};
	void Fill(const Place &place, Piece &out) const;
	void Rapids(const Place &place, Piece &out) const;
	void Bridges(const Place &place, Piece &out) const;
	bool Same(const Piece &piece) const;
	void Put(const Piece &piece);
};
using ChartPtr = std::shared_ptr<const Chart>;

/** One number for each point of a chart. Shared between charts where it is the same, because it is large. */
template <typename T> class Cells {
public:
	Cells() = default;
	Cells(std::vector<T> v) : v(std::make_shared<const std::vector<T>>(std::move(v))) {}
	const T &operator[](size_t i) const { return (*this->v)[i]; }
	size_t size() const { return this->v ? this->v->size() : 0; }
	const std::vector<T> &All() const { return *this->v; }
	auto begin() const { return this->All().begin(); }
	auto end() const { return this->All().end(); }
	bool Shares(const Cells &o) const { return this->v == o.v; }
private:
	std::shared_ptr<const std::vector<T>> v;
};

/** The water where one size of ship can go. For the picture too: it shows this while the player chooses a ship or a dock. */
struct Sea {
	ChartPtr chart;
	ShipSize size;
	Cells<uint8_t> room;                   ///< 0: too shallow, narrow or low. Else how many points it is away from such a place, at most SEA_ROOM.
	Cells<int32_t> part;                   ///< Water with the same number is connected. -1: closed.
	static std::shared_ptr<const Sea> Make(ChartPtr chart, ShipSize size);
	/** The same as making it again, but quick: only what differs between the charts is looked at. */
	static std::shared_ptr<const Sea> After(const Sea &old, ChartPtr chart);
	bool Open(Vec2 p) const { const int i = this->chart->IndexOf(p); return i >= 0 && this->room[size_t(i)] > 0; }
	int PartAt(Vec2 p) const { const int i = this->chart->IndexOf(p); return i < 0 ? -1 : this->part[size_t(i)]; }
	int Nearest(Vec2 p, double within) const; ///< The nearest open point, or -1.
	bool Straight(Vec2 a, Vec2 b, int least = 1) const; ///< Open all the way, with at least so much room.
};
using SeaPtr = std::shared_ptr<const Sea>;

struct SeaWay {
	bool ok = false;
	std::vector<Vec2> points;              ///< From a to b, with straight lines between them.
	double length = 0;
	int looked = 0;                        ///< Points that were looked at.
};
/** The best way from a to b. It keeps away from the shore where there is room. Both ends are moved to the nearest open water within `reach`. */
SeaWay FindWay(const Sea &sea, Vec2 a, Vec2 b, double reach = 100);

} // namespace rv
