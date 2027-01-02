// Riverfold: towns. They build streets and houses, grow with good service, and have an opinion about each company.
// Everything here only makes plans and keeps the books. World carries the plans out. See Docs/towns.md.
#pragma once
#include "tuning.h"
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
	uint8_t shops = 1;               ///< Full shops let a town grow faster, and overfull ones pay less.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.growth, s.pattern, s.streets, s.crossings, s.founding); a.Since(13, s.shops); }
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
std::string Forbidden(const Settings &settings, Favour favour); ///< Why nobody may ask for it in this game, or nothing.

/** What a town wishes for once in some years, and what a company builds for it. */
struct GreatSpec { const char *name; BuildingKind kind; uint8_t width, depth; int32_t people; int64_t price; int32_t days, raw, made, visits, good_days; }; ///< People: from so many on. Price in cents, days: the shortest time. Good days: the town grows twice as fast.
constexpr int GREATS = 7, GREATS_USUAL = 4, GREAT_PARTS = 5; ///< Paid in five equal parts. A town that has the usual ones asks for a larger one.
constexpr int32_t GREAT_UNPAID = 2 * 365;  ///< Days without a payment, and then another company may go on with it.
constexpr int32_t GREAT_GIVEN_UP = 4 * 365; ///< And after so many the town clears the plot.
extern const GreatSpec GREAT[GREATS]; ///< The smallest first.
const GreatSpec &GreatOf(BuildingKind kind);
std::vector<int> OrderOfGreat(const std::array<int, GREATS> &has); ///< What a town would like that has so many of each: first a usual one that it lacks, then a larger one that it lacks (also when there is no room for the usual one), and then one more of the same. The largest first.
const char *NameOf(const Building &b); ///< Of a great work too: some of those have the kind of an ordinary building.
struct GreatWork {
	enum class State : uint8_t { None, Wished, Building, COUNT } state = State::None;
	uint8_t which = 0;               ///< In GREAT.
	uint8_t patron = 0;              ///< Who pays. 0: nobody now.
	uint8_t paid = 0;                ///< Parts.
	uint8_t below = GREATS;          ///< The next wish is smaller than this one, because nobody wanted it.
	uint32_t building = 0;
	int32_t x = 0, y = 0;            ///< Its middle, in millimetres.
	int32_t since = 0;               ///< Day of the wish, or of the first part.
	int32_t last = 0;                ///< Day of the last part.
	int32_t rest = 0;                ///< No new wish before this day.
	int64_t part = 0;                ///< Price of one part, in cents of the first year.
	std::array<Cargo, 2> kind{NOTHING, NOTHING};
	std::array<int32_t, 2> need{}, got{};
	int32_t carts = 0;               ///< How much of it the town brought itself.
	Vec2 Middle() const { return {this->x / 1000.0, this->y / 1000.0}; }
	int Share() const;               ///< Of the goods, in thousandths.
	int Far(int32_t day) const;      ///< Of the whole work, in thousandths: goods and time.
	double Part(int32_t day) const { return std::clamp((this->Far(day) * GREAT_PARTS - (this->paid - 1) * 1000) / 1000.0, 0.0, 1.0); } ///< Of the step that it is in now, 0 to 1. For the picture.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.state, s.which, s.patron, s.paid, s.below, s.building, s.x, s.y, s.since, s.last, s.rest, s.part, s.need, s.got, s.carts); for (auto &c : s.kind) a.OrNone(c, NOTHING); }
};

/** How a town is laid out. It follows the world and the land where the town begins. Mild: rows in the middle, gardens at the edge. */
enum class TownLay : uint8_t { Mild, Cold, Desert, Rainforest, Toy, COUNT };
struct LayRules {
	double wide;             ///< Radius against a mild town. The heart of a city stays as close together.
	double gap;              ///< Metres between streets, more than in a mild town.
	double streets;          ///< Length of the streets of a new town against a mild one.
	double green_x, green_y; ///< Metres of a square. 0: as its building says.
};
/** Roomy: cold and toy towns that began in version 44, with larger yards. */
inline const LayRules &RulesOf(TownLay lay, bool roomy)
{
	static constexpr LayRules list[] = {{1, 0, 1, 0, 0}, {1.03, 5, 1.08, 30, 26}, {0.8, -9, 0.8, 20, 18}, {1.18, 12, 1.25, 30, 28}, {1.04, 3, 1.1, 34, 34}}, cold{1.3, 18, 1.45, 34, 30}, toy{1.15, 8, 1.3, 34, 34};
	if (roomy && lay == TownLay::Cold) return cold;
	if (roomy && lay == TownLay::Toy) return toy;
	return list[lay < TownLay::COUNT ? size_t(lay) : 0];
}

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

	GreatWork great;
	uint64_t takes = 0;              ///< Cargo for its great works, one bit for each. It goes on taking that afterwards.
	std::vector<uint8_t> friends;    ///< Companies that opened one. Their name stays good.
	int32_t good_until = 0;          ///< It grows twice as fast.

	std::map<Cargo, int32_t> shops;  ///< What came in about the last half year, without what great works took. Changes once a month.
	uint8_t overfull = 0;            ///< The news has told it.
	TownLay lay = TownLay::Mild;     ///< Towns of older saves stay as they were.
	bool roomy = true;               ///< See RulesOf(). Older saves don't say it, and there it is so.

	Vec2 Centre() const { return {this->x / 1000.0, this->y / 1000.0}; }
	double Radius() const { return 85 + RulesOf(this->lay, this->roomy).wide * 7.0 * std::sqrt(double(std::max({this->people, this->homes + this->begun, 40}))); } ///< About how far the houses go.
	TownPlace::Size Size() const;
	int32_t OpinionOf(uint8_t company) const { auto o = this->opinion.find(company); return o == this->opinion.end() ? 0 : o->second; }
	int GoodStops(int32_t day) const; ///< Stations that vehicles visit often.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.name, s.x, s.y, s.people, s.homes, s.jobs, s.buildings, s.empty, s.begun, s.have, s.pattern, s.axis, s.frozen, s.founder, s.random.state, s.meter, s.prepare, s.street, s.wants_street, s.failed, s.speed);
		a(s.stops, s.served, s.got, s.got_month, s.opinion, s.refused_until, s.statues, s.exclusive, s.exclusive_until, s.works_until, s.new_buildings_until, s.work_near, s.largest, s.past);
		a.Since(12, s.great); a.Since(12, s.takes); a.Since(12, s.friends); a.Since(12, s.good_until); a.Since(13, s.shops); a.Since(13, s.overfull); a.Since(16, s.lay); a.Since(17, s.roomy);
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
struct BuildGreat { uint32_t town = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.town); } }; ///< Pays the first part of the great work that a town wishes for, or goes on with one that nobody pays any more.
using TownCommand = std::variant<FoundTown, AskTown, DrawDistrict, Protect, FreezeTown, PutBuilding, RenameTown, GrowTown, RemoveTown, ChangeTownRules, ChangePlot, BuildGreat>;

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
/** What a new town would be. The preview and the command use the same plan. */
struct TownPlan {
	bool ok = false;
	std::string problem;             ///< For the player.
	int64_t cost = 0;
	TownData town;                   ///< Its place and size, also when it is refused.
	Plan street;                     ///< The first one.
};
/** Safe on any thread. @param id The number that it gets. @param free Creative: up to 3,000 people, also where companies may not found towns. */
TownPlan PlanTown(const TownLand &w, const MapPlan &map, const std::vector<TownSpot> &towns, const FoundTown &draft, uint32_t id, bool free);
constexpr int64_t TownPrice(int32_t people) { return 300000000 + 1200000ll * people; } ///< Before Economy::Cost().

/** What a player chose for a plot. */
struct ByHand {
	double garden = 0;               ///< Metres between the pavement and the house.
	double turn = 0;                 ///< Radians away from the street.
	int floors = 0;                  ///< 0: as many as usual.
};

/** Where a building could stand: beside a street, seen from its start to its end. */
struct Frontage { uint32_t edge = 0; int side = 1; double s = 0; }; ///< s: the middle of the front.
/** Puts a building of this kind beside a street. False if it does not fit. @param instead: a building that would go. @param size: width and depth. 0: the usual one. */
bool Fit(const TownLand &w, const TownData &town, BuildingKind kind, const Frontage &where, uint32_t seed, Building &out, uint32_t instead = 0, const ByHand *hand = nullptr, Vec2 size = {});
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
/** A plot for a great work, as large as usual or a fifth smaller. */
bool PlanGreat(const TownLand &w, TownData &town, const GreatSpec &spec, Building &out);
/** Which sides of a building touch a neighbour. */
uint8_t TouchesOf(const Buildings &all, const Building &b);
struct Pad;
Pad PadOf(const Building &b);                 ///< The ground that it needs.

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
	void StopsJoined(uint32_t into, uint32_t from); ///< Two stations became one.
	void Merged(uint8_t from, uint8_t to); ///< Everything of one company now belongs to another. To 0: it is gone.

	/* What they ask. */
	std::string Refuses(uint32_t town, uint8_t company, const char *what, int strictness) const; ///< Empty when the council agrees. "a new station"
	const TownData *At(Vec2 p, double beyond = 0) const; ///< The town whose council decides here, or null.

	void Judge(uint32_t town, uint8_t company, int32_t change, bool harm = false); ///< Changes an opinion.
	void Month(uint32_t town, int32_t day);
	void Count(uint32_t town, int32_t day);     ///< Works out people, homes and jobs again.
	std::vector<Cargo> Lacks(const TownData &town, const MapPlan &map, int32_t day) const; ///< What it cannot grow without, and does not get.
	/** How full its shops are with one kind, in thousandths. 1000 is as much as they need. 0 when the game has no such rule. @param more Units a year that somebody wants to bring too: ShopPay() of it is what the town will pay then. */
	int32_t ShopFull(const TownData &town, Cargo kind, int32_t more = 0) const;
	int32_t ShopNeed(const TownData &town) const { return tune::SHOP_TOWN + town.people * tune::SHOP_PEOPLE / 1000; } ///< Units of each kind in a year.
	int32_t Trade(const TownData &town) const; ///< Food and goods together, 0 to 1000: so much faster it grows, and so many stalls stand on its squares.
	int32_t SpeedOf(const TownData &town, const MapPlan &map, int32_t day, std::string *why = nullptr) const; ///< Buildings in 100 years.
	std::string StateOf(const TownData &town, const MapPlan &map, int32_t day) const; ///< For its window.
	std::string WhyOf(const Building &building, int32_t day) const;
	std::string MoreOf(const Building &building, int32_t day, int32_t year) const; ///< What must happen before something larger stands here. Empty: nothing ever does.
	uint64_t Digest() const;
	void Save(Saver &s) const;
	bool Load(Loader &l);
};

} // namespace rv
