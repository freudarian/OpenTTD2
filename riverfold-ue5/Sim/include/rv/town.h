// Riverfold: towns. They build streets and houses, grow with good service, and have an opinion about each company.
// Everything here only makes plans and keeps the books. World carries the plans out. See Docs/towns.md.
#pragma once
#include "rv/around.h"
#include "rv/building.h"
#include "rv/economy.h"

namespace rv {

enum class Pattern : uint8_t { Loose, Joined, SmallBlocks, LargeBlocks, COUNT };

/** Settings about towns. */
struct TownRules {
	int32_t growth = 2;              ///< 0: not at all, 1 slow, 2 normal, 3 fast, 4 very fast.
	Pattern pattern = Pattern::Loose; ///< Towns differ a little from it. Large ones are more regular at their edge.
	uint8_t streets = 1;             ///< Towns may build streets.
	uint8_t crossings = 0;           ///< These may cross tracks.
	uint8_t founding = 1;            ///< Companies may found towns.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.growth, s.pattern, s.streets, s.crossings, s.founding); }
};

/** What a player wants in a district. */
enum class Wish : uint8_t { Mixed, Homes, Shops, Workshops, Offices, Park, Empty, COUNT };
struct District {
	uint32_t id = 0;
	Wish wish = Wish::Mixed;
	uint8_t floors = 0;              ///< At most so many. 0: as the town likes.
	uint8_t dense = 1;               ///< 0 loose, 1 as usual, 2 tight.
	uint8_t frozen = 0;              ///< Nothing changes here.
	std::vector<int32_t> corners;    ///< x and y in turn, in millimetres.
	uint8_t road = 0;                ///< The kind of new streets: a RoadKind + 1 with doors. 0: as the town likes.
	uint32_t plots = 0;              ///< The town that builds here first. These are building plots beside a road: the first half of the corners is the front. 0: an ordinary district.
	bool Has(Vec2 p) const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.wish, s.floors, s.dense, s.frozen, s.corners); a.Since(2, s.road); a.Since(3, s.plots); }
};

/** What a company did for a town. This is the input for growth: stations and vehicles tell it, see Towns::Visit, Left and Got. */
struct TownStop {
	uint8_t company = 0;
	int32_t x = 0, y = 0;            ///< Of the sign, in millimetres.
	int32_t last = -100000;          ///< Day of the last vehicle.
	int32_t now = 0, month = 0;      ///< Vehicles in this month, and in the last one.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.x, s.y, s.last, s.now, s.month); }
};
struct Served {
	int32_t people = 0, mail = 0;    ///< That left the town with a company.
	int32_t people_month = 0, mail_month = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.people, s.mail, s.people_month, s.mail_month); }
};

enum class Favour : uint8_t { SmallAdverts, Adverts, LargeAdverts, RoadWorks, Statue, NewBuildings, Exclusive, Bribe, COUNT };
struct FavourSpec { const char *name; int64_t price; int32_t opinion; int32_t days; int32_t reach, points; }; ///< Opinion: the lowest that is enough. Reach: metres around the town where stations get so many points more, in thousandths.
const FavourSpec &SpecOf(Favour favour);

struct TownData {
	struct Month {
		int32_t people = 0, jobs = 0, visits = 0;
		int32_t left_people = 0, left_mail = 0; ///< With all companies.
		template <class S, class A> static void Fields(S &s, A &a) { a(s.people, s.jobs, s.visits, s.left_people, s.left_mail); }
	};
	uint32_t id = 0;
	std::string name;
	int32_t x = 0, y = 0;            ///< Centre, in millimetres.
	int32_t people = 0;              ///< Who live here now.
	int32_t homes = 0, jobs = 0;     ///< Room for people, and work, in finished buildings.
	int32_t buildings = 0, empty = 0;
	int32_t begun = 0;               ///< Homes in buildings that are not finished.
	std::array<int32_t, BUILDINGS> have{};
	Pattern pattern = Pattern::Loose;
	double axis = 0;                 ///< Direction of the main street.
	uint8_t frozen = 0;
	uint32_t founder = 0;            ///< Company, or 0.
	Random random;
	int64_t meter = 0;               ///< Parts of the next building, in millionths.
	std::vector<int32_t> prepare;    ///< Land for the next street, which is worked out one tile in a step.
	Draft street;                    ///< This one, when wants_street is set.
	uint8_t wants_street = 0;
	int32_t failed = 0;              ///< Times in a row without a place for anything.
	int32_t speed = 0;               ///< Buildings in 100 years at this moment.

	std::map<uint32_t, TownStop> stops;
	std::map<uint8_t, Served> served;
	std::map<Cargo, int32_t> got;    ///< Day of the last food and water.
	std::map<Cargo, int32_t> got_month; ///< Amounts since the start of the month.
	std::map<uint8_t, int32_t> opinion; ///< From -1000 to 1000. Not in here: 0.
	std::map<uint8_t, int32_t> refused_until; ///< After a bribe that was found out.
	std::vector<uint8_t> statues;    ///< Companies.
	uint8_t exclusive = 0;           ///< Company with all rights...
	int32_t exclusive_until = 0;     ///< ...until this day.
	int32_t works_until = 0;         ///< Road works.
	int32_t new_buildings_until = 0;
	int32_t work_near = 0;           ///< Jobs in busy industries near by.
	int32_t largest = 0;             ///< Most people so far, for the news.
	std::deque<Month> past;          ///< The last month at the back, at most ten years.

	Vec2 Centre() const { return {this->x / 1000.0, this->y / 1000.0}; }
	double Radius() const { return 85 + 7.0 * std::sqrt(double(std::max({this->people, this->homes + this->begun, 40}))); } ///< About how far the houses go.
	TownPlace::Size Size() const;
	int32_t OpinionOf(uint8_t company) const { auto o = this->opinion.find(company); return o == this->opinion.end() ? 0 : o->second; }
	int GoodStops(int32_t day) const; ///< Stations that vehicles visit often.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.name, s.x, s.y, s.people, s.homes, s.jobs, s.buildings, s.empty, s.begun, s.have, s.pattern, s.axis, s.frozen, s.founder, s.random.state, s.meter, s.prepare, s.street, s.wants_street, s.failed, s.speed);
		a(s.stops, s.served, s.got, s.got_month, s.opinion, s.refused_until, s.statues, s.exclusive, s.exclusive_until, s.works_until, s.new_buildings_until, s.work_near, s.largest, s.past);
	}
};
const char *OpinionWord(int32_t opinion); ///< "terrible" to "excellent"

/* ---------------------------------------------------------------- Commands */

struct FoundTown { int32_t x = 0, y = 0; int32_t people = 200; Pattern pattern = Pattern::Loose; std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y, s.people, s.pattern, s.name); } }; ///< Without a name it gets one.
struct AskTown { uint32_t town = 0; Favour favour = Favour::SmallAdverts; template <class S, class A> static void Fields(S &s, A &a) { a(s.town, s.favour); } };
struct DrawDistrict { District district; bool remove = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.district, s.remove); } }; ///< Id 0: a new one.
struct Protect { uint32_t building = 0; int32_t x = 0, y = 0; bool on = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.building, s.x, s.y, s.on); } };
/** One plot by hand. The building stays the same one, and the town leaves it alone from then on. In Company it costs money, and the council listens only to a good name. */
struct ChangePlot {
	uint32_t building = 0;
	int32_t x = 0, y = 0;            ///< Where it is, in millimetres.
	int32_t back = -1;               ///< Millimetres between the pavement and the house. -1: as it is.
	int32_t turn = 0;                ///< Thousandths of a degree away from the street, at most 45 degrees to each side.
	int32_t floors = 0;              ///< 0: as it is.
	BuildingKind kind = BuildingKind::COUNT; ///< COUNT: as it is. Another kind only in Creative.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.building, s.x, s.y, s.back, s.turn, s.floors); a.OrNone(s.kind, BuildingKind::COUNT); }
};
struct FreezeTown { uint32_t town = 0; bool on = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.town, s.on); } };
/* Only in Creative. */
struct PutBuilding { BuildingKind kind = BuildingKind::Cottage; int32_t x = 0, y = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.x, s.y); } }; ///< Beside the nearest street. Takes the place of what stands there.
struct RenameTown { uint32_t town = 0; std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.town, s.name); } };
struct GrowTown { uint32_t town = 0; int32_t buildings = 10; template <class S, class A> static void Fields(S &s, A &a) { a(s.town, s.buildings); } };
struct RemoveTown { uint32_t town = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.town); } };
struct ChangeTownRules { TownRules rules; template <class S, class A> static void Fields(S &s, A &a) { a(s.rules); } }; ///< Only for the host.
using TownCommand = std::variant<FoundTown, AskTown, DrawDistrict, Protect, FreezeTown, PutBuilding, RenameTown, GrowTown, RemoveTown, ChangeTownRules, ChangePlot>;

/* ---------------------------------------------------------------- Making plans */

/** What planners look at. */
struct TownLand {
	const Terrain &land;
	const Network &net;
	const Buildings &buildings;
	const std::vector<SitePtr> &sites;
	const std::vector<District> &districts;
	const Surroundings *around;      ///< For MakePlan. Null while a new map is made.
	const TownRules &rules;
	int32_t day, year;
};

Zone ZoneAt(const TownData &town, Vec2 p);
/** Looks for a good new street. False if there is none now. */
bool PlanStreet(const TownLand &w, TownData &town, double reach, Plan &out);
/** A street through a hill, to land behind it where houses can stand. Seldom, because most towns have better places. */
bool PlanTunnel(const TownLand &w, TownData &town, double reach, Plan &out);
/** The same street again, some steps later. False when something is in the way now. */
bool PlanAgain(const TownLand &w, const Draft &draft, Plan &out);
/** The first streets of a new town. */
bool PlanMainStreet(const TownLand &w, TownData &town, double length, Plan &out);

/** What a player chose for a plot. */
struct ByHand {
	double garden = 0;               ///< Metres between the pavement and the house.
	double turn = 0;                 ///< Radians away from the street.
	int floors = 0;                  ///< 0: as many as usual.
};

/** Where a building could stand: beside a street, seen from its start to its end. */
struct Frontage { uint32_t edge = 0; int side = 1; double s = 0; }; ///< s: the middle of the front.
/** Puts a building of this kind beside a street. False if it does not fit. @param instead: a building that would go. */
bool Fit(const TownLand &w, const TownData &town, BuildingKind kind, const Frontage &where, uint32_t seed, Building &out, uint32_t instead = 0, const ByHand *hand = nullptr);
/** A kind for this place. COUNT: nothing. */
BuildingKind Choose(const TownLand &w, const TownData &town, Vec2 p, bool work, Random &random, uint32_t instead = 0);
/** A new building on a free plot beside a street. False if there is no place. */
bool PlanPlot(const TownLand &w, TownData &town, Building &out);
/** A larger building in place of old ones, which are then in @p old. */
bool PlanLarger(const TownLand &w, TownData &town, Building &out, std::vector<BuildingPtr> &old);
/** A special building for which the town is large enough. COUNT: none. */
BuildingKind Missing(const TownData &town, int32_t year, uint32_t skip = 0, const Buildings *all = nullptr, const std::set<BuildingKind> &skipped = {}); ///< Skip: one bit for each kind that has no place now. All: to look for those of add-ons too.
/** Whether TownData::have counts it. What an add-on brings once is not in the place of the building that it is like. */
bool Counted(BuildingKind kind);
/** A place for a building that stands once in each town. */
bool PlanSpecial(const TownLand &w, TownData &town, BuildingKind kind, Building &out);
/** Which sides of a building touch a neighbour. */
uint8_t TouchesOf(const Buildings &all, const Building &b);

/** Streets and houses of a town on a new map, on land that nobody changed. Works only on its own network, so towns can be made at the same time. */
struct NewTown {
	TownData town;
	Network net;
	Buildings buildings;
	uint32_t next = 1;               ///< Number of the next building, only within this town.
};
void MakeStreets(const Terrain &land, const TownRules &rules, NewTown &out, int32_t people, int32_t year);
void MakeHouses(const Terrain &land, const TownRules &rules, const std::vector<SitePtr> &sites, NewTown &out, int32_t people, int32_t day, int32_t year);

/* ---------------------------------------------------------------- All towns */

class Towns {
public:
	TownRules rules;
	std::map<uint32_t, TownData> list;
	std::vector<District> districts;
	Buildings buildings;
	uint32_t next_town = 1, next_building = 1, next_district = 1;

	/* What stations and vehicles tell. Days are those of the money clock. */
	void Visit(uint32_t town, uint32_t station, uint8_t company, int32_t x, int32_t y, int32_t day); ///< A vehicle loaded or unloaded at a station in or near the town.
	void Left(uint32_t town, uint8_t company, Cargo kind, int32_t amount);  ///< People or mail left with a vehicle.
	void Got(uint32_t town, uint8_t company, Cargo kind, int32_t amount, int32_t day); ///< Cargo came for the town.
	void Forget(uint32_t station);   ///< The station is gone.
	void Merged(uint8_t from, uint8_t to); ///< Everything of one company now belongs to another. To 0: it is gone.

	/* What they ask. */
	std::string Refuses(uint32_t town, uint8_t company, const char *what, int strictness) const; ///< Empty when the council agrees. "a new station"
	const TownData *At(Vec2 p, double beyond = 0) const; ///< The town whose council decides here, or null.

	void Judge(uint32_t town, uint8_t company, int32_t change); ///< Changes an opinion.
	void Month(uint32_t town, int32_t day);
	void Count(uint32_t town, int32_t day);     ///< Works out people, homes and jobs again.
	std::vector<Cargo> Lacks(const TownData &town, const MapPlan &map, int32_t day) const; ///< What it cannot grow without, and does not get.
	int32_t SpeedOf(const TownData &town, const MapPlan &map, int32_t day, std::string *why = nullptr) const; ///< Buildings in 100 years.
	std::string StateOf(const TownData &town, const MapPlan &map, int32_t day) const; ///< For its window.
	std::string WhyOf(const Building &building, int32_t day) const;
	uint64_t Digest() const;
	void Save(Saver &s) const;
	bool Load(Loader &l);
};

} // namespace rv
