// Riverfold: kinds of industries, their places on the land, and their stocks.
#pragma once
#include "rv/safe.h"
#include "rv/building.h"
#include "rv/cargo.h"
#include "rv/map.h"
#include "rv/network.h"
#include "rv/tuning.h"

namespace rv {

/** New kinds only at the end, because saved games hold these numbers. */
enum class Works : uint8_t {
	CoalMine, IronMine, Quarry, Forest, Farm, FishingGround, OilWells,
	PowerStation, Steelworks, Sawmill, Mill, FoodWorks, Refinery, Factory, BuildingYard, ExportPort, Bank,
	PaperWorks, Printer, GoldMine,
	FruitFarm, CopperMine, Smelter, RubberFarm, GemMine, Spring, WaterTower, LumberWorks, Workshop,
	ButtonHill, YarnMeadow, PaintSpring, MoonberryGrove, KiteWorks, PlushWorks, JamKitchen, BreezeTower,
	OilRig, COUNT
};
constexpr int WORKS = int(Works::COUNT);
template <> uint64_t Beyond<Works>();
inline int WorksEnd() { return int(Beyond<Works>()); } ///< Add-ons bring more: go through all below this. WORKS itself stands for none, and lives nowhere.

enum class WorksClass : uint8_t { Producer, Factory, User };
enum class Siting : uint8_t { Hills, Farmland, Woods, Shore, Wells, NearWater, Flat, AwayFromHouses, InTown, Warm, Offshore };

/** Amounts of one round of work. All that goes in is needed. */
struct Recipe {
	struct Flow { Cargo kind = NOTHING; int32_t amount = 0; };
	Flow in[2], out[2];
	int32_t rounds = 0;      ///< In a month, at the normal speed.
};

/** What stands on the site. Each moving kind is a model of its own, so that it can come to life. */
enum class PartKind : uint8_t { Hall, Shed, Office, Barn, Silo, Tank, Chimney, Cooler, Headframe, Pump, Crane, Belt, Windmill, Tower, Yard, Heap, Pond, Pier, COUNT };
struct PartSpec { PartKind kind; uint8_t count; uint8_t width, depth, height; }; ///< Metres.

struct WorksSpec {
	const char *name;        ///< "coal mine"
	WorksClass type;
	uint8_t climates;        ///< One bit for each climate.
	Siting siting;
	uint8_t half_width, half_depth; ///< Of the site, in metres.
	uint8_t often;           ///< How many there should be, compared with others.
	int64_t price;           ///< Cents, for a company that wants a new one.
	Recipe recipes[4];       ///< Each works by itself.
	PartSpec parts[6];       ///< The first ones matter most. The first of each must fit.
	uint8_t fields;          ///< Fields around it.
};
const WorksSpec &SpecOf(Works kind);
constexpr int GROWTHS = 3;       ///< So often can an industry grow.
const PartSpec *GrowthOf(Works kind); ///< What it gets each time. Null: it never grows.
bool LivesIn(Works kind, Climate climate);
bool InTime(Works kind, int32_t year); ///< Whether new ones are built in this year.
Use UseOf(Works kind); ///< The kind of place on a new map. Use::COUNT inside towns.

/** The kinds of cargo of an industry, each once. The place in these lists is the place of the stock. */
struct Slots {
	std::vector<Cargo> in, out;
	int In(Cargo kind) const { for (size_t i = 0; i < this->in.size(); i++) if (this->in[i] == kind) return int(i); return -1; }
	int Out(Cargo kind) const { for (size_t i = 0; i < this->out.size(); i++) if (this->out[i] == kind) return int(i); return -1; }
};
const Slots &SlotsOf(Works kind);
int32_t MostIn(Works kind, int slot);  ///< Room of a store.
int32_t MostOut(Works kind, int slot);

/** Everything about the place, which never changes. The picture can read it on any thread. */
struct WorksSite {
	struct Part {
		PartKind kind = PartKind::Hall;
		Vec3 p;              ///< Middle of its floor.
		double turn = 0;
		double width = 0, depth = 0, height = 0;
		int32_t since = -1;  ///< The day when its building began, because the industry grew. These stand at the end of the list. -1: it always stood there.
		double Built(int32_t day) const { return this->since < 0 ? 1 : std::clamp(double(day - this->since) / tune::GROW_BUILD, 0.0, 1.0); } ///< 0 to 1. For the picture.
		template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.p.x, s.p.y, s.p.z, s.turn, s.width, s.depth, s.height); a.Since(13, s.since); }
	};
	uint32_t id = 0;
	Works kind = Works::CoalMine;
	int32_t x = 0, y = 0;    ///< Middle, in millimetres.
	double turn = 0;
	uint32_t seed = 0;       ///< For everything that only the picture shows.
	std::vector<Part> parts;

	Vec2 Middle() const { return {this->x / 1000.0, this->y / 1000.0}; }
	double Distance(Vec2 p) const; ///< From the edge of the site. 0 inside.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.kind, s.x, s.y, s.turn, s.seed, s.parts); }
};
using SitePtr = std::shared_ptr<const WorksSite>;
using SitesPtr = std::shared_ptr<const std::vector<SitePtr>>; ///< In order of id.

enum class WorkState : uint8_t { Building, Working, Waiting, Full, Resting, COUNT }; ///< Resting: nothing to do, and nobody comes.

struct Industry {
	static constexpr int INS = 4, OUTS = 2, RECIPES = 4, HISTORY = 36;
	/** What happened in one month. */
	struct Month {
		std::array<int32_t, INS> got{}, used{};
		std::array<int32_t, OUTS> could{}, made{}, taken{};
		template <class S, class A> static void Fields(S &s, A &a) { a(s.got, s.used, s.could, s.made, s.taken); }
	};
	uint32_t id = 0;
	Works kind = Works::CoalMine;
	std::string name;
	SitePtr site;
	bool gone = false;
	uint8_t founder = 0;            ///< The company that paid for it. It has no other rights.
	int32_t opens = 0;              ///< The day when the building is finished.
	int32_t level = 1000;           ///< Production of a producer, in thousandths of the normal amount.
	WorkState state = WorkState::Building;
	uint8_t missing = 0;            ///< One bit for each store that is empty and stops the work.
	uint8_t blocked = 0;            ///< One bit for each full store of products that stops the work.
	std::array<int32_t, INS> in{};
	std::array<int32_t, OUTS> out{};
	std::array<int64_t, RECIPES> round{}; ///< Parts of a round, for each recipe.
	std::array<int64_t, OUTS> share{}; ///< Parts of a unit that a station may take.
	int32_t trees = 0, trees_full = 0; ///< Only a lumber works.
	int32_t last_taken = -100000, last_got = -100000; ///< Days.
	int32_t warned = -1;            ///< Months since the warning, or -1.
	int32_t unused = 0;             ///< Months without supplies.
	std::map<uint8_t, int32_t> companies; ///< Who came here, and the last day.
	Month now;
	std::deque<Month> past;         ///< The last month at the back.
	std::string change;             ///< Why the production changed the last time, for the player.
	int32_t change_day = 0;
	uint8_t grown = 0;              ///< So often its site grew, also when there was no room for the new building.

	int Carried(int months) const;  ///< Per cent of what it could make that was taken away.
	Month Sum(int months) const;    ///< Of whole months.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.kind, s.name, s.site, s.gone, s.founder, s.opens, s.level, s.state, s.missing, s.blocked, s.in, s.out, s.round, s.share, s.trees, s.trees_full);
		a(s.last_taken, s.last_got, s.warned, s.unused, s.companies, s.now, s.past, s.change, s.change_day);
		a.Since(13, s.grown);
	}
};
template <> struct EmptyOf<Industry> { static Industry Make() { Industry i; i.site = EmptyOf<SitePtr>::Make(); return i; } }; ///< See rv/safe.h.

struct TownSpot { uint32_t id = 0; std::string name; Vec2 centre; double radius = 0; int32_t people = 0;
	uint64_t takes = 0; ///< Goods for its great works, one bit for each.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.name, s.centre.x, s.centre.y, s.radius, s.people); a.Since(12, s.takes); }
};

struct Layout;
struct Rails;
struct Streets;
struct Lands;
const Landmark *MarkAt(const MapPlan *map, const Lands *lands, Vec2 p, double room); ///< An object of the map or one that was placed, closer than this. Null: none. Both may be null.
uint8_t OwnerOf(const Lands *lands, Vec2 p); ///< The company that bought this land. 0: nobody.
/** A circle of ground below platforms and station buildings. */
struct Paved { Vec2 p; double radius; };
std::vector<Paved> PavedIn(const Layout *layout, const Rails *rails, const Streets *streets, Vec2 low, Vec2 high); ///< Circles that together cover all platforms and depots in this rectangle. All may be null.

/** The world as industries and companies see it. */
class Chart;
struct Place {
	const Terrain *land;     ///< With everything that was changed. Null: the map as it was made.
	const Network &net;
	const std::vector<House> &houses;
	const std::vector<TownSpot> &towns;
	const MapPlan *map = nullptr; ///< Null only for the first region, which is not made by MapPlan.
	const Buildings *buildings = nullptr; ///< Of the towns, or null.
	const Layout *layout = nullptr; ///< Platforms and stops, or null.
	const Rails *rails = nullptr;   ///< Depots, or null.
	const Streets *streets = nullptr; ///< Depots beside roads, or null.
	const Lands *lands = nullptr;   ///< Land that companies have bought, or null.
	const Chart *chart = nullptr;   ///< Where ships can go, or null.

	double Height(Vec2 p) const { return this->land ? this->land->Height(p.x, p.y) : this->map->Height(p.x, p.y); }
	bool Wet(Vec2 p) const { double h = this->Height(p); if (this->land) return this->land->Water(p.x, p.y, h) != Terrain::NO_WATER; return this->map ? this->map->Water(p.x, p.y, h) != MapPlan::NO_WATER : h < 0; }
	double Woods(Vec2 p) const;
	double Farmland(Vec2 p) const;
};
/** The towns of a new map, with numbers from 1. */
std::vector<TownSpot> TownsOf(const MapPlan &map);

/** Something in the way of a building that is refused. It is drawn red. */
struct Hindrance {
	enum class Why : uint8_t { House, Works, Way, Station, Water, Land, Steep, Foreign, Other, COUNT } why = Why::Other; ///< Water: too shallow, or none. Land: where water must be.
	std::vector<Vec3> corners;   ///< In order around it, convex: the footprint of a house, the part of a road that lies inside.
	double high = 0;             ///< Metres that it stands above them, such as a house. 0: flat.
};
/** The ground that a building takes. Plans fill it as soon as the place is known, also when they are refused. */
struct Outline {
	std::vector<Vec3> corners;   ///< In order around it. Empty: not even the place is known.
	Vec3 front;                  ///< The middle of its front, or of its forecourt.
	Vec2 way;                    ///< The direction out of the front.
	std::vector<Hindrance> blocked; ///< All that is in the way, when the plan is refused and was asked to show. At most some hundreds.
	std::vector<Vec2> water;     ///< Of a dock or a shipyard: the corners of the water that must be deep.
	/** A rectangle that looks along @p way. */
	static Outline Of(Vec2 middle, Vec2 way, double wide, double deep, double z)
	{
		const Vec2 w = way.Left() * (wide / 2), d = way * (deep / 2);
		Outline o;
		for (Vec2 p : {middle - w - d, middle + w - d, middle + w + d, middle - w + d}) o.corners.push_back({p.x, p.y, z});
		o.front = {middle.x + d.x, middle.y + d.y, z}; o.way = way;
		return o;
	}
};

/** What a new industry would be. The preview and the command use the same plan. */
struct SitePlan {
	bool ok = false;
	std::string problem;     ///< For the player.
	Vec3 where;              ///< The place of the problem.
	int64_t cost = 0;
	WorksSite site;
	Outline outline;
};
/** Where the world may be used, in metres. */
struct Area { double x0 = -REGION_HALF, y0 = -REGION_HALF, x1 = REGION_HALF, y1 = REGION_HALF; };
SitePlan PlanSite(const Place &place, const std::vector<SitePtr> &sites, const Area &area, Works kind, int32_t x, int32_t y, uint32_t seed, int32_t turn = -1, bool show = false); ///< Turn: thousandths of a degree, or -1: as it suits the place. Show: for the picture, the site has its buildings also when the plan is refused.

/** Ground that must be flat, as short lines for Terrain::Shape. */
std::vector<Corridor> PadsOf(const WorksSite &site);
bool GrowSite(const Place &place, WorksSite &site, const PartSpec &part, int32_t day); ///< Adds another building on its own land. False when there is no good place.
const char *AnotherOf(PartKind kind);  ///< "a new hall"

/** A field of a farm. Fields follow from the land, the roads and the houses, so they are never saved. */
struct Field { Vec2 corner[4]; uint32_t seed = 0; };
std::vector<Field> FieldsOf(const WorksSite &site, const Place &place); ///< Safe on any thread.
enum class FieldLook : uint8_t { Ploughed, Green, Ripe, Harvested, Meadow };
FieldLook LookOf(const Field &field, int day_of_year, int year);
/** Fences on both sides of a track where it goes through fields, following the ground. They leave room for level crossings, roads, other tracks, platforms and depots, and there are none on bridges and in tunnels.
 * Like the fields they follow from what is there, so they are never saved. Safe on any thread. @param fields Those of the farms around. */
std::vector<std::vector<Vec3>> FencesOf(const Edge &track, const std::vector<Field> &fields, const Place &place);

/** Loose rocks on steep and bare land, a few beside rivers and in the hills. Only to look at: they cost nothing, stop nobody, and are gone where somebody builds or moves the earth.
 * They follow from the map, so they are never saved, and an area gives the same ones however it is cut up. Safe on any thread. Needs Place::map. */
struct Stone {
	enum class Kind : uint8_t { Boulder, Group, Ledge } kind = Kind::Boulder; ///< Ledge: rock that comes out of a slope, with its long side along `turn`.
	Vec3 p;
	double size = 1, turn = 0;             ///< Metres across, and radians.
};
std::vector<Stone> StonesIn(const Place &place, const std::vector<SitePtr> &sites, const Area &area);

/* Chains. */
std::vector<Works> MakersOf(Cargo kind, Climate climate);
std::vector<Works> TakersOf(Cargo kind, Climate climate);
bool TownTakes(Cargo kind);
inline bool ShopSells(Cargo kind) { return TownTakes(kind) && SpecOf(kind).group != CargoGroup::People; } ///< Food, goods and the like: towns need so much of it, and no more.
int32_t ShopPay(int32_t full);        ///< What a town pays when its shops are so full, both in thousandths. See Docs/towns.md.
std::vector<Cargo> NeedsOf(Works kind, Climate climate); ///< What it takes, without cargo that does not exist in this climate.
std::vector<Works> ChainOf(Works kind, Climate climate); ///< Everything that is connected with it, producers first.

} // namespace rv
