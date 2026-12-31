// Riverfold: the buildings of towns, each on its own plot beside a street.
#pragma once
#include "rv/archive.h"
#include "rv/map.h"
#include "rv/network.h"

namespace rv {

/** New kinds only at the end, because saved games hold these numbers. How they look is in Art/BUILDINGS.md. */
enum class BuildingKind : uint8_t {
	GableHouse, Cottage, WingHouse, Merchant, Farmhouse, WorkersRow, Villa, GardenHouse, TownFlats, ModernFlats, TerracedFlats,
	Shop, Inn, Workshop, MarketHall, DepartmentStore, Offices, GlassTower, Supermarket, Warehouse,
	Chapel, Church, TownHall, School, PostOffice, Theatre, Museum, Hospital, Stadium, FireStation, Square, Park,
	COUNT
};
constexpr int BUILDINGS = int(BuildingKind::COUNT);
template <> uint64_t Beyond<BuildingKind>();
inline int BuildingsEnd() { return int(Beyond<BuildingKind>()); } ///< Add-ons bring more: go through all below this. BUILDINGS itself stands for none.

/** From the middle of a town to its edge. */
enum class Zone : uint8_t { Core, Centre, Middle, Edge, Outside, COUNT }; ///< Outside: small farms and sheds, where the town ends.

struct BuildingSpec {
	const char *name;
	uint8_t width, depth;            ///< Metres. The width lies along the street.
	uint8_t least_floors, most_floors;
	uint8_t homes, jobs;             ///< People on each floor.
	int16_t from, until;             ///< Years in which it is built.
	uint8_t often[int(Zone::COUNT)];                ///< In each zone. 0: never.
	TownPlace::Size size;            ///< The smallest town that builds it.
	bool once;                       ///< One in each town.
	bool row;                        ///< Its sides can touch the neighbours.
	int32_t people = 0;              ///< For one of an add-on that stands once in a town: from so many people on. The built-in ones have a list.
};
const BuildingSpec &SpecOf(BuildingKind kind);

/** Steps of a great work (great.cpp): a large park, market hall, theatre or stadium that a company pays for. From Fence to Roof is as in the models. */
enum class GreatStep : uint8_t { None, Wished, Fence, Ground, Frame, Walls, Roof, Finished, COUNT };

/** Never changed once it stands, so every thread can read it. A changed building is a new object with the same id. */
struct Building {
	uint32_t id = 0, town = 0;
	BuildingKind kind = BuildingKind::Cottage;
	Zone zone = Zone::Edge;
	Vec3 p;                          ///< Middle of the ground floor.
	double turn = 0;                 ///< Direction in which the door looks, towards the street.
	double base = 0;                 ///< The walls must go down this far below the ground floor, so that no corner floats.
	double width = 0, depth = 0;
	uint8_t floors = 1;
	uint8_t touches = 0;             ///< 1: a neighbour against the left side, seen from the street. 2: against the right side.
	uint8_t empty = 0;               ///< Nobody lives or works here.
	uint8_t kept = 0;                ///< The company that protects it: the town leaves it alone. Others cannot change that.
	uint8_t reason = 0;              ///< Why it was built, see WhyOf().
	int32_t started = 0;             ///< Day of the money clock.
	int32_t year = 0;                ///< Of the calendar, for its style.
	uint32_t seed = 0;               ///< For everything that only the picture shows.
	GreatStep great = GreatStep::None; ///< None: an ordinary building. Wished: only its plot is marked.

	Vec2 Front() const { return {Cos(this->turn), Sin(this->turn)}; }
	double Distance(Vec2 q) const;   ///< From its walls. 0 inside.
	/** Exactly Distance(q) < room, and quick for one that lies far away: a circle around it needs no sine. */
	bool Closer(Vec2 q, double room) const { const Vec2 d = q - this->p.XY(); const double far = room + (this->width + this->depth) / 2 + 0.01; return d.Dot(d) < far * far && this->Distance(q) < room; }
	int Homes() const { return int(SpecOf(this->kind).homes) * this->floors; }
	int Jobs() const { return int(SpecOf(this->kind).jobs) * this->floors; }
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.town, s.kind, s.zone, s.p.x, s.p.y, s.p.z, s.turn, s.base, s.width, s.depth, s.floors, s.touches, s.empty, s.kept, s.reason, s.started, s.year, s.seed); a.Since(12, s.great);
	}
};
using BuildingPtr = std::shared_ptr<const Building>;

/** Whether two buildings come closer than @p room metres. A little less than 0 lets neighbours touch. */
bool Overlap(const Building &a, const Building &b, double room);

/** Steps of building that can be seen. */
enum class BuildStep : uint8_t { Ground, Frame, Scaffolding, Finished };
constexpr int BUILD_DAYS = 150;
BuildStep StepOf(const Building &building, int32_t day);
int VisitsOf(BuildingKind great); ///< How many people a finished great work attracts, counted as jobs.

/** All buildings, in squares of 128 m. Copies are cheap. To see what changed, compare the lists of two copies: equal pointers are equal squares. */
class Buildings {
public:
	static constexpr int CELL = 128;
	using List = std::vector<BuildingPtr>;   ///< In order of id.
	using ListPtr = std::shared_ptr<const List>;

	void Add(BuildingPtr building);          ///< Takes the place of one with the same id at the same place.
	void Remove(const Building &building);
	/** Everything with its middle in a rectangle, in order of id. */
	std::vector<BuildingPtr> Near(Vec2 low, Vec2 high) const;
	/** Whether @p test is true for one of them. Quicker than Near, because nobody gets a list. */
	template <class F> bool Any(Vec2 low, Vec2 high, const F &test) const
	{
		for (int j = CellOf(low.y); j <= CellOf(high.y); j++) for (auto cell = this->cells.lower_bound(j * COLUMNS + CellOf(low.x)); cell != this->cells.end() && cell->first <= j * COLUMNS + CellOf(high.x); ++cell)
			for (const BuildingPtr &b : *cell->second) if (b->p.x >= low.x && b->p.y >= low.y && b->p.x <= high.x && b->p.y <= high.y && test(*b)) return true;
		return false;
	}
	/** The building at a place, or null. Up to @p room metres from its walls. */
	BuildingPtr At(Vec2 p, double room = 0) const;
	BuildingPtr Find(uint32_t id, Vec2 near) const;
	const std::map<int, ListPtr> &Cells() const { return this->cells; }
	static constexpr int COLUMNS = 2 * REGION_HALF / CELL;
	static int CellOf(double metre) { return std::clamp(int(std::floor((metre + REGION_HALF) / CELL)), 0, COLUMNS - 1); }
	static LandRect RectOf(int cell);        ///< In metres, for the picture.
	size_t Count() const { return this->count; }

private:
	std::map<int, ListPtr> cells;
	size_t count = 0;
};

/** The farthest that a wall can be from the middle of its building. */
constexpr double LONGEST = 83; // Half the diagonal of a stadium.

} // namespace rv
