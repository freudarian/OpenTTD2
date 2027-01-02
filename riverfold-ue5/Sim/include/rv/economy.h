// Riverfold: industries, companies, subsidies, the calendar and the news. A part of the world, see Docs/economy.md.
// The same rules as for World: it changes only with Do, with Step, and when cargo is handed over.
#pragma once
#include "rv/company.h"
#include "rv/industry.h"
#include <variant>

namespace rv {

/* ---------------------------------------------------------------- Settings */

/** New ones only at the end. Some belong to other parts of the game, but they are chosen with the difficulty. */
enum class Setting : uint8_t {
	Climate, FirstYear, LastYear, Industries, Production, Founding,
	StartLoan, MostLoan, Interest, BuildingCosts, RunningCosts, Unlimited, Creative,
	Inflation, Recessions, NetworkCosts, Subsidies, SubsidyFactor, SubsidyYears, BuyHealthy,
	Breakdowns, Councils, Rivals, Disasters, DayLength, LevelCrossings, Flooding, MostTrains, MostRoadVehicles, MostShips, MostAircraft, StopsForAll, AirportRule, AirportsPerTown,
	RivalMonths, RivalSkill, RivalNature,
	AirPace, AirAccidents, AirRange,
	SlowWagons, SharedLoading, Walking,
	TrainLength, TrainWeight, TrainHills,
	OldModels, FirstShare,
	RivalRoads, RivalTrains, RivalShips, RivalAircraft,
	RealStocks,
	Bribes, TownRights, Gifts,
	COUNT
};
constexpr int SETTINGS = int(Setting::COUNT);
struct SettingSpec {
	const char *name, *help;
	int32_t least, most;
	bool later;              ///< May be changed while playing.
	int32_t level[3];        ///< Easy, normal, hard.
};
const SettingSpec &SpecOf(Setting setting);
struct Settings {
	std::array<int32_t, SETTINGS> value;
	explicit Settings(int level = 1) { for (int i = 0; i < SETTINGS; i++) this->value[i] = SpecOf(Setting(i)).level[std::clamp(level, 0, 2)]; }
	int32_t operator[](Setting s) const { return this->value[int(s)]; }
	int32_t &operator[](Setting s) { return this->value[int(s)]; }
	template <class S, class A> static void Fields(S &s, A &a) { for (int i = 0; i < SETTINGS; i++) if (i < int(Setting::Flooding)) a(s.value[size_t(i)]); else a.Since(i < int(Setting::TrainLength) ? 2 : i < int(Setting::OldModels) ? 3 : i < int(Setting::RivalRoads) ? 7 : i < int(Setting::RealStocks) ? 10 : i < int(Setting::Bribes) ? 15 : 18, s.value[size_t(i)]); } ///< New settings come at the end, each with its version.
};
static_assert(int(Setting::COUNT) == int(Setting::Gifts) + 1, "Give the new setting its version in Settings::Fields, or older saved games do not open.");
/* Values of some settings. */
constexpr int PRODUCTION_FROZEN = 0, PRODUCTION_SMOOTH = 1, PRODUCTION_LIVELY = 2;
constexpr int FOUNDING_OFF = 0, FOUNDING_CHOOSE = 1, FOUNDING_SEARCH = 2, FOUNDING_BOTH = 3; ///< Search: mines and wells only by searching.
bool FoundBySearch(Works kind);                ///< Mines and wells: a search can find a place for them.

/* ---------------------------------------------------------------- Time */

struct Date { int32_t year = 1, month = 1, day = 1; int32_t day_of_year = 0; };
Date DateOf(int32_t day);                       ///< Days since 1 January of the year 1.
int32_t DayOf(int32_t year, int32_t month, int32_t day);
std::string TextOf(const Date &date);           ///< "3 March 1925"

/** The money clock always runs at the same speed. The calendar decides seasons and models, and can run slower or stand still. */
struct Clock {
	int64_t tick = 0;
	int32_t day = 0;         ///< Of the money clock.
	int32_t calendar = 0;    ///< Day of the calendar.
	int32_t part = 0;        ///< Ticks of the calendar in this day.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.tick, s.day, s.calendar, s.part); }
};

/* ---------------------------------------------------------------- News and subsidies */

enum class NewsKind : uint8_t {
	IndustryPlanned, IndustryOpens, IndustryGrows, IndustryShrinks, IndustryWarning, IndustryCloses,
	CompanyNew, CompanyWarning, CompanyForSale, CompanyBought, CompanyClosed, GameOver, YearEnds, Final,
	SubsidyOffered, SubsidyWon, SubsidyOver, RecessionStarts, RecessionEnds, PricesStop,
	FirstArrival, StationAccepts,
	VehicleNew, Accident, TownNew, Disaster, RightsGiven, StationGone, ///< Some wait for the parts that will tell them.
	TownGrows, TownBuilding, TownWorks, TownBribe,
	TrainLost, TrainLoss, TrainOld, TrainWaits, TrainOrders, TrainJam, TrainReplace,
	GoalDone, GoalFailed, StoryWon, StoryLost,
	VehicleOffer,
	Message,                 ///< Of a story that a player wrote.
	GreatWished, GreatOpens, ScenicLine, ShopsFull, GreatEnds, CompanyShares,
	Milestone,               ///< A company reaches something for the first time. `number` is a Feat.
	COUNT
};
struct News {
	uint32_t id = 0;
	int32_t day = 0;         ///< Of the calendar.
	NewsKind kind = NewsKind::IndustryOpens;
	uint8_t weight = 1;      ///< 0: only in the list, 1: one line, 2: a page of the newspaper.
	uint8_t company = 0;     ///< Only for this company. 0: for all.
	Party about;             ///< Party::Head: a company, for the face of its manager.
	int32_t x = 0, y = 0;    ///< The place, in millimetres.
	std::string text;        ///< One or two whole sentences.
	std::string who;         ///< The name for the headline. Can be empty.
	uint8_t actor = 0;       ///< The company that did it. 0: nobody in particular.
	int32_t number = 0;      ///< Victims of an accident, or the model of a new vehicle.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.day, s.kind, s.weight, s.company, s.about, s.x, s.y, s.text, s.who, s.actor, s.number); }
};

/** What a company reaches only once: News::number of a Milestone. Of a ladder the first step, and the others come after it. */
enum class Feat : int32_t { Headquarters = 1, LargestHead, NoLoan, Profit, First, Vehicles = 100, Carried = 110, Track = 120, Cargo = 200, Town = 1000 }; ///< Cargo: plus its number. Town: plus ten for each number of a town.
bool ForBook(const News &news);                 ///< It belongs in the history of the company that did it.

/** Why a town or an industry pays extra. New ones only at the end. */
enum class Want : uint8_t {
	None,    ///< Of games from before version 11.
	Grow,    ///< A town in snow or desert stands still without it.
	Shops,   ///< The shops of a town have nothing to sell.
	Works,   ///< An industry waits for it.
	Travel,  ///< Many people want to go to that town.
	Jobs, Harbour, Airport, ///< The same, and what draws them there.
	COUNT
};

struct Subsidy {
	uint32_t id = 0;
	Cargo kind = Cargo::Coal;
	Party from, to;
	int32_t until = 0;       ///< Day of the money clock.
	uint8_t winner = 0;      ///< 0: still open.
	int32_t factor = 0;      ///< Payment for the winner, in per cent.
	Want want = Want::None;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.kind, s.from, s.to, s.until, s.winner, s.factor); a.Since(11, s.want); }
};

/** A connection that was used. */
struct Flow {
	Cargo kind = Cargo::Coal;
	Party from, to;
	auto operator<=>(const Flow &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.from, s.to); }
};
struct Flowed {
	int32_t last = 0;        ///< Day.
	int32_t now = 0, month = 0; ///< Amount in this month, and in the last one.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.last, s.now, s.month); }
};

/* ---------------------------------------------------------------- Handing over cargo */

/** A station that wants the products of an industry. */
struct Claim { uint32_t station = 0; uint8_t company = 0; int32_t rating = 0; int32_t x = 0, y = 0; }; ///< Rating in thousandths. x, y: the sign of the station, in millimetres.

/** The rest of the world, as the economy needs it. */
class Outside {
public:
	virtual ~Outside() = default;
	virtual Place Here() const = 0;
	/** Stations that reach this industry or headquarters and have a rating for this cargo. In order of their id. */
	virtual void Claims(const Party &, Cargo, std::vector<Claim> &) const {}
	/** Cargo comes to a station. Choose a destination here for people and mail. */
	virtual void Arrive(uint32_t /*station*/, Packet) {}
	/** A lumber works fells trees: gives how many there were, at most @p most. -1: the world has no trees of its own yet. */
	virtual int Fell(Vec2 /*middle*/, double /*radius*/, int /*most*/) { return -1; }
	virtual Facts FactsOf(uint8_t /*company*/) const { return {}; }
	virtual std::vector<Cargo> Lacks(uint32_t /*town*/) const { return {}; } ///< What this town cannot grow without, and does not get.
	virtual Want Draws(uint32_t /*town*/) const { return Want::Travel; } ///< Why people want to go to this town.
	/** Everything of one company now belongs to another. */
	virtual void Merged(uint8_t /*from*/, uint8_t /*to*/) {}
	/** The company is gone: remove its property. */
	virtual void Closed(uint8_t /*company*/) {}
	/** An industry or headquarters appears or disappears: shape the land under it, and show it. */
	virtual void SiteChanged(const Party &) {}
};

/** Who brings something, where and with what. */
struct Drop {
	uint8_t company = 0;
	Fleet fleet = Fleet::Trains;
	Reason vehicle;
	uint32_t station = 0;
	int32_t x = 0, y = 0;    ///< The same place as in Claim.
	std::vector<uint32_t> industries; ///< In reach of the station, in order of id.
	uint32_t town = 0;       ///< 0 when no houses in reach take this cargo.
	std::vector<uint8_t> heads; ///< Headquarters in reach.
	int32_t pay = 1000;      ///< Thousandths that the town pays: less when its shops are overfull.
};
struct Paid {
	int32_t amount = 0;      ///< What was accepted. The rest stays in the packet.
	int64_t total = 0;       ///< For the whole trip: the floating number.
	int64_t vehicle = 0;     ///< For this vehicle, after the shares of the ones before it. Can be negative.
	int64_t extra = 0;       ///< From a subsidy, also part of the total.
	int32_t town = 0;        ///< Part of the amount, for the houses of a town.
	std::string why;         ///< Why something was not accepted, for the player.
};

/** Something that a company has brought, for the goals of a scenario. */
struct Handed { uint8_t company = 0; Cargo kind = Cargo::Coal; Party from, to; int32_t amount = 0; };

/* ---------------------------------------------------------------- Commands */

struct StartCompany { bool computer = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.computer); } };
struct Borrow { int64_t cents = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.cents); } };                 ///< Whole steps. 0: as much as possible.
struct Repay { int64_t cents = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.cents); } };                  ///< 0: as much as possible.
struct NameCompany { std::string name, manager; template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.manager); } };    ///< Empty: stays the same.
struct Paint { uint8_t first = 0, second = 0; Livery kind = Livery::COUNT; bool reset = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.first, s.second); a.OrNone(s.kind, Livery::COUNT); a(s.reset); } }; ///< Livery::COUNT: the whole company.
struct SetFace { std::array<uint8_t, FACE_PARTS> face{}; bool random = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.face, s.random); } };
struct PlaceHead { int32_t x = 0, y = 0; int32_t turn = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y, s.turn); } }; ///< Millimetres, thousandths of a degree. -1: towards the nearest road.
struct BuyCompany { uint8_t company = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.company); } };
struct GiveMoney { uint8_t company = 0; int64_t cents = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.cents); } };
struct AskToShare { uint8_t company = 0; bool stations = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.stations); } }; ///< A question to another company, in its news: may we use your tracks, or your stations?
struct FoundIndustry { Works kind = Works::CoalMine; int32_t x = 0, y = 0; int32_t turn = -1; template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.x, s.y); a.Since(19, s.turn); } }; ///< Turn as in PlaceHead. -1: as it suits the place.
struct SearchIndustry { Works kind = Works::CoalMine; template <class S, class A> static void Fields(S &s, A &a) { a(s.kind); } };
struct ChangeSetting { Setting setting = Setting::Industries; int32_t value = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.setting, s.value); } }; ///< Only for the host.
struct CloseCompany { uint8_t company = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.company); } }; ///< Its property disappears. Only for the host.
using EconomyCommand = std::variant<StartCompany, Borrow, Repay, NameCompany, Paint, SetFace, PlaceHead, BuyCompany, GiveMoney, FoundIndustry, SearchIndustry, ChangeSetting, CloseCompany, AskToShare>;

struct Answer {
	bool ok = false;
	std::string message;     ///< Why not, or what happened.
	int64_t cost = 0;
	uint32_t id = 0;         ///< The new company or industry.
};
struct HeadPlan { bool ok = false; std::string problem; int64_t cost = 0; double z = 0; double turn = 0; Outline outline; };
struct Score { uint8_t company; std::string name, manager; int32_t rating; int64_t value; const char *title; };

/* ---------------------------------------------------------------- The economy */

class Economy {
public:
	Settings settings;
	Clock clock;
	Random random;
	Area area;
	std::map<uint32_t, Industry> industries; ///< Closed ones are removed. Ids are never used again.
	std::map<uint8_t, Company> companies;
	std::map<uint32_t, Subsidy> subsidies;
	std::map<Flow, Flowed> flows;
	std::deque<News> news;
	std::map<uint8_t, std::deque<News>> history; ///< Of each company, the oldest first: what ForBook keeps. That of a closed company stays until another one gets its number.
	static constexpr size_t HISTORY = 1500, HISTORY_BEGIN = 200; ///< At most so many for each. The first ones always stay.
	PerCargo made, delivered, lost; ///< Everything that ever was. Checks that nothing appears or disappears.
	int32_t recession = 0;                   ///< Months that are left.
	int64_t costs_index = 1000000, pay_index = 1000000; ///< Rise of prices, in millionths.
	std::vector<Handed> handed;              ///< In this step. The world empties it, so it is never saved.

	Economy(uint64_t seed, const Settings &settings, const Area &area);
	void Populate(Outside &outside);         ///< Puts industries on a new map. Towns must be there already.
	uint32_t Begin(Works kind, Vec2 p, Outside &outside); ///< One at a chosen place, or close to it, before Populate. For made maps. 0: no room.
	uint32_t Insert(Works kind, int32_t x, int32_t y); ///< At once, and without asking whether it fits: for tests.
	Answer Do(uint8_t company, const EconomyCommand &command, Outside &outside);
	void Step(Outside &outside);
	uint64_t Digest() const;
	std::vector<uint8_t> Save() const;
	bool Restore(const std::vector<uint8_t> &bytes); ///< Changes nothing when the bytes are damaged.
	bool Loaded();                           ///< Call after a Loader has filled in the fields. False when they make no sense.

	/** Puts something in the news. */

	/* Money. */
	int64_t Cost(int64_t base, Setting which = Setting::BuildingCosts) const; ///< With difficulty and the rise of costs.
	std::string CannotPay(uint8_t company, int64_t cents) const; ///< Empty when it can. Otherwise a sentence for the player.
	void Post(uint8_t company, Row row, int64_t cents, Reason why = {}); ///< Costs are negative.
	Date MoneyDate() const { return DateOf(this->clock.day + this->book_shift); } ///< The day in the books.
	int64_t MostLoan() const;
	/** A scenario starts: the calendar, the books, the news and the prices begin again. Companies keep what they have built, and get the money of a new one. */
	void Begin(int32_t year);
	/** A disaster: an industry stands still for so many days, loses its stores, and a producer makes less after it, in thousandths of what it was. */
	void Ruin(uint32_t industry, int days, int32_t level);
	int64_t PriceOf(uint8_t company, const Outside &outside) const; ///< To buy the whole company.
	void Settle(uint8_t company, const std::string &town); ///< The first thing it builds is here: gives the company its name.

	/* Cargo. */
	Packet Make(Cargo kind, int32_t amount, Party from); ///< For houses. Industries do it by themselves.
	void Leave(Packet &packet) const;        ///< Call when a packet is loaded at its first station: now the time runs.
	void PutInto(Load &vehicle, Load cargo) const; ///< Leave, and put it into a vehicle.
	bool Accepts(const Drop &drop, const Packet &packet, std::string *why = nullptr) const;
	std::vector<Cargo> ShopCargo() const;    ///< What the shops of towns sell and somebody here makes, in order.
	Paid Deliver(const Drop &drop, Packet &packet);
	int64_t Transfer(uint8_t company, Fleet fleet, int32_t x, int32_t y, Packet &packet) const; ///< Gives the share of this vehicle, which is not paid yet.
	int64_t Worth(const Packet &packet, Fleet fleet, int32_t x, int32_t y) const; ///< What the trip has earned if it ended here now.
	void Lose(Packet &packet);               ///< Went home, spoiled, or disappeared with its vehicle.

	bool TellOther(uint8_t from, uint8_t to, const std::string &text); ///< News for one company about another one: its name and then the text. False: it was told the same in the last month.
	/** A company reaches this for the first time: news for itself, and a line in its history. Nothing happens when it, or a higher step of the same ladder up to @p last, was reached before. */
	void Reach(uint8_t company, int32_t feat, int weight, const std::string &text, int32_t last = 0, Party about = {}, int32_t x = 0, int32_t y = 0);
	void Remember(const News &news);         ///< Into the history, when it belongs there.
	void Tell(NewsKind kind, int weight, uint8_t company, Party about, int32_t x, int32_t y, std::string text, std::string who = {}, uint8_t actor = 0, int32_t number = 0);

	/* To look at. */
	SitesPtr Sites() const { return this->sites; } ///< Take a copy of the pointer before using it on another thread.
	SitePlan Plan(Works kind, int32_t x, int32_t y, const Place &place, int32_t turn = -1, bool show = false) const; ///< As PlanSite.
	HeadPlan PlanHead(uint8_t company, int32_t x, int32_t y, const Outside &outside, int32_t turn = -1, bool show = false) const; ///< Turn: thousandths of a degree. -1: towards the nearest road.
	std::string StatusOf(const Industry &industry) const; ///< "Has iron ore, waits for coal."
	int32_t RoomFor(const Industry &industry, int slot) const; ///< So much of this supply it takes now.
	bool Crowded(const Industry &industry, int slot) const; ///< Vehicles hardly get rid of this kind here.
	int LifeOf(const Industry &industry) const; ///< 0 asleep, to 100 very busy: smoke, wheels, people.
	std::string WhyOf(const Subsidy &, const Place &) const; ///< One sentence about who asks and why. Empty for a subsidy of an older game.
	std::string NameOf(const Party &party, const Place &place) const;
	Date Today() const { return DateOf(this->clock.calendar); }
	std::vector<Score> League(const Outside &outside) const; ///< The best first.
	bool CanChange(Setting setting, std::string *why = nullptr) const;
	int32_t Activity() const { return this->recession > 0 ? 500 : 1000; } ///< Thousandths of what houses and industries normally make.

	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.settings, s.clock, s.random.state, s.area.x0, s.area.y0, s.area.x1, s.area.y1, s.industries, s.companies, s.subsidies, s.flows, s.news);
		a(s.made, s.delivered, s.lost, s.recession, s.costs_index, s.pay_index, s.next_industry, s.next_subsidy, s.next_news, s.first_day, s.quiet_months, s.map_sites, s.finished);
		a.Since(2, s.book_shift); a.Since(18, s.history);
	}

	int Target() const; ///< So many industries belong in this world.

	Works NextKind(const std::vector<bool> &skip); ///< Works::COUNT when there is none.
	uint32_t OpenAnywhere(Works kind, Outside &outside, int attempts, int days);
	void Close(uint32_t id, Outside &outside, const std::string &why);
private:
	SitesPtr sites = std::make_shared<const std::vector<SitePtr>>();
	uint32_t next_industry = 1, next_subsidy = 1, next_news = 1;
	int32_t first_day = 0;
	int32_t quiet_months = 0;                ///< Without a recession.
	int32_t map_sites = 0;                   ///< How many places the map had. 0: no map.
	bool finished = false;
	int32_t book_shift = 0;                  ///< Days between the money clock and the years in the books, after a scenario has chosen another year.

	Answer Run(uint8_t company, const StartCompany &c, Outside &outside);
	Answer Run(uint8_t company, const Borrow &c, Outside &outside);
	Answer Run(uint8_t company, const Repay &c, Outside &outside);
	Answer Run(uint8_t company, const NameCompany &c, Outside &outside);
	Answer Run(uint8_t company, const Paint &c, Outside &outside);
	Answer Run(uint8_t company, const SetFace &c, Outside &outside);
	Answer Run(uint8_t company, const PlaceHead &c, Outside &outside);
	Answer Run(uint8_t company, const BuyCompany &c, Outside &outside);
	Answer Run(uint8_t company, const GiveMoney &c, Outside &outside);
	Answer Run(uint8_t company, const AskToShare &c, Outside &outside);
	Answer Run(uint8_t company, const FoundIndustry &c, Outside &outside);
	Answer Run(uint8_t company, const SearchIndustry &c, Outside &outside);
	Answer Run(uint8_t company, const ChangeSetting &c, Outside &outside);
	Answer Run(uint8_t company, const CloseCompany &c, Outside &outside);

	bool Chance(uint32_t one_in) { return this->random.Below(one_in) == 0; }
	void TellServed(const Industry &i, NewsKind kind, const std::string &text);
	void RebuildSites();
	bool Healthy() const;
	uint32_t OpenNear(Works kind, Vec2 p, Outside &outside, int days);
	std::vector<const TownSpot *> DryTowns(const Place &place, int least, bool served = false) const; ///< Towns in the desert with so many people that have no water tower, or all of them.
	uint32_t Open(const SitePlan &plan, Outside &outside, int days);
	void Work(Industry &i, Outside &outside);
	void WorkHead(Company &c, Outside &outside);
	std::vector<int32_t> Divide(int32_t amount, const std::vector<Claim> &claims);
	void MonthOfIndustries(Outside &outside);
	void MonthOfCompanies(Outside &outside);
	void MonthOfSubsidies(Outside &outside);
	void MonthOfTimes();
	void NewYear(Outside &outside);
	bool ChangeLevel(Industry &i);
	void GrowSites(Outside &outside);
	void EndCompany(uint8_t id, Outside &outside, bool bankrupt = true);
	void NewBook(Company &c, int32_t year) const;
	bool TakesNow(const Party &party, Cargo kind) const;
};

} // namespace rv
