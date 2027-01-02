// Riverfold: what all vehicles of companies have in common, on rails and on roads: orders, timetables, groups, age, service
// and replacement. A part of the world. See Docs/trains.md.
#pragma once
#include "rv/station.h"
#include "rv/safe.h"
#include <variant>

namespace rv {


/* ---------------------------------------------------------------- Orders */

/** What a model can carry, one bit for each kind. */
template <class Model> uint64_t KindsFor(const Model &m) { uint64_t out = 0; if (m.room > 0) for (int c = 0; c < CargosEnd(); c++) if (m.Takes(Cargo(c))) out |= 1ull << c; return out; }

enum class OrderKind : uint8_t { Station, Waypoint, Depot, NearestDepot, If, COUNT };
enum class Ask : uint8_t { Full, Reliability, Speed, Age, YearsLeft, ServiceDue, Always, BestReliability, COUNT }; ///< BestReliability: what a service still gives it at its age, in percent.
enum class Side : uint8_t { Choose, Turn, Through, COUNT };
struct Order {
	OrderKind kind = OrderKind::Station;
	uint32_t target = 0;                   ///< Of the station, waypoint or depot.
	uint32_t berth = 0;                    ///< A platform chosen by hand. 0: any.
	Loading load = Loading::Available;
	Unloading unload = Unloading::Accepted;
	bool calls = false;                    ///< Also stops at every own station on the way there.
	bool pass = false;                     ///< Goes through the station without stopping.
	uint8_t place = 1;                     ///< On a long platform: 0 near, 1 middle, 2 far.
	Side turn = Side::Choose;
	/* A depot. */
	bool only_due = false;                 ///< Skipped when no service is due.
	bool stay = false;                     ///< Stops there.
	bool even = false;                     ///< Leaves with even distances to the others that share the list. For stations too.
	Cargo refit = NOTHING;                 ///< Changes the wagons for this. At a station too: after unloading, those that are empty. That costs less than in a depot.
	bool any = false;                      ///< At a station: changes what is empty for the cargo that waits most there, of what another of its stops takes. Then `refit` is NOTHING.
	/* A question: if (ask) is less than (or at least) the value, go on with order `jump`. */
	Ask ask = Ask::Full;
	bool less = true;
	int32_t value = 0;
	int32_t jump = 0;
	/* Timetable, in ticks. 0: none. */
	int32_t travel = 0, stand = 0;
	int32_t most_kmh = 0;                  ///< On the way there.
	bool operator==(const Order &) const = default;
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.kind, s.target, s.berth, s.load, s.unload, s.calls, s.pass, s.place, s.turn, s.only_due, s.stay, s.even, s.ask, s.less, s.value, s.jump, s.travel, s.stand, s.most_kmh);
		MaybeCargo(a, s.refit); a.Since(18, s.any);
	}
};
/** One list for one or more trains. */
struct OrderList {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;
	std::vector<Order> orders;
	int32_t every = 0;                     ///< Ticks between two trains at the first stop. 0: no spacing.
	int64_t start = 0;                     ///< A tick at which one leaves.
	int64_t last_left = -1;                ///< When the last one left the stop where the distances are kept.
	int64_t depot_left = -1;               ///< And the depot.
	int64_t round = 0;                     ///< Ticks for one round, as measured.
	uint8_t told = 0;                      ///< The player knows that something is wrong with it.
	bool only_rides = false;               ///< While times are measured: how long they stand is kept.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.name, s.orders, s.every, s.start, s.last_left, s.depot_left, s.round, s.told); a.Since(8, s.only_rides); }
};

/* ---------------------------------------------------------------- Vehicles */

enum class TrainState : uint8_t { InDepot, Driving, AtStation, Turning, Broken, Crashed, COUNT };

/** A train, bus, truck or tram, with everything that does not depend on how it moves. */
struct Unit {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;
	uint32_t list = 0;                     ///< Its orders.
	uint32_t group = 0;
	std::vector<Hold> holds;               ///< Each car that carries something has one.
	Caller caller;
	TrainState state = TrainState::InDepot;
	bool stopped = true;                   ///< By the player.
	uint32_t depot = 0;                    ///< Where it stands inside, or where it drives in or out.
	double speed = 0;                      ///< Metres in a second.
	double travelled = 0;                  ///< For the wheels.
	int32_t order = 0;                     ///< The one that it is on its way to, or that it carries out.
	uint32_t calls_at = 0;                 ///< A station on the way where it stops without an order.
	uint32_t visited = 0;                  ///< The last such station.
	int32_t timer = 0;                     ///< Ticks: turning, a breakdown, a service.
	TrainState before = TrainState::Driving; ///< A breakdown.
	bool to_depot = false;                 ///< Sent to a depot, or a service is due.
	bool stay = false;                     ///< And it stops there.
	bool spread = false;                   ///< Leaves the depot with even distances to the others.
	enum class Trouble : uint8_t { None, NoWay, NoOrders, Endless, NoDepot, Heavy, COUNT } trouble = Trouble::None;
	int64_t trouble_since = 0;
	bool told = false;                     ///< The player knows about the trouble.

	int32_t reliability = 1000000;         ///< Now, in millionths.
	int32_t serviced = 0;                  ///< Day.
	int32_t service_days = 0;              ///< Its own time between services. 0: as the company.
	int32_t breakdowns = 0;                ///< Since the last service.
	Meter running;
	int32_t day = 0;                       ///< Today, for its value.
	int32_t told_day = -1000;              ///< That something can't be replaced.
	bool whole_year = false;               ///< Last year counts.
	bool losing = false;                   ///< It lost money last year, and over the last two years together. A ship is paid once in a year or two, so one year alone says nothing.
	int64_t earned = 0, cost = 0, earned_before = 0, cost_before = 0; ///< This year and last year.
	/* Timetable. */
	int64_t arrived = 0, left = 0;         ///< Ticks.
	int32_t late = 0;                      ///< Ticks. Below 0: early.
	bool fill = false;                     ///< Writes its times into the list.
	int32_t fill_from = -1;                ///< The order where that began.
	int64_t round_from = -1;               ///< Tick at the first stop.

	int32_t kmh = 0;                       ///< The most that it can drive. Follows from its models, not saved.
};

/* ---------------------------------------------------------------- Commands for every kind of vehicle. `train` is the number of the vehicle */

struct RunTrain { uint32_t train = 0; bool run = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.run); } };
struct SkipTo { uint32_t train = 0; int32_t order = -1; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.order); } };             ///< -1: the next one.
uint64_t SealOf(const std::vector<Order> &orders); ///< Another number when anything differs, and never 0.
/** For all trains that share the list. `seen`: SealOf the list that the player had before them. When it is another one now, somebody else was first, and this change is refused. 0: whatever it is. */
struct SetOrders { uint32_t train = 0; std::vector<Order> orders; uint64_t seen = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.orders, s.seen); } };
struct UseOrders { uint32_t train = 0, from = 0; bool share = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.from, s.share); } }; ///< From 0: leaves a shared list and keeps a copy.
struct NameTrain { uint32_t train = 0; std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.name); } };
struct FillTimes { uint32_t train = 0; bool fill = true; bool rides = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.fill, s.rides); } }; ///< Rides: only the times on the way. How long it stands at each stop is kept.
struct Spacing { uint32_t train = 0; int32_t every = 0; int32_t start = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.every, s.start); } }; ///< Start: ticks from now.
struct NameMark { uint32_t id = 0; std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.name); } };                ///< A depot or waypoint.
struct MakeGroup { std::string name; uint32_t parent = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.parent); } };
struct ChangeGroup { uint32_t group = 0; std::string name; bool remove = false; int32_t colour = -1; template <class S, class A> static void Fields(S &s, A &a) { a(s.group, s.name, s.remove, s.colour); } };
struct JoinGroup { uint32_t train = 0, group = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.group); } };
struct GroupRun { uint32_t group = 0; enum What : uint8_t { Start, Stop, Service, Renew, COUNT } what = Start; template <class S, class A> static void Fields(S &s, A &a) { a(s.group, s.what); } }; ///< Renew: only those for which something new waits in a depot.
struct ReplaceModel { uint32_t group = 0; uint16_t from = 0, to = 0; bool stop = false; bool shorten = true; bool old = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.group, s.from, s.to, s.stop, s.shorten); a.Since(7, s.old); } }; ///< Group 0: the whole company. Old: only when it is old (Renewal::months counts too), else as soon as it comes to a depot.
struct Renewal { bool on = true; int64_t keep = 0; int32_t months = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.on, s.keep); a.Since(7, s.months); } };                  ///< Same model, when old, as long as so much money is left. Months: so long after the end of its life, below 0 before it.
struct ServiceEvery { uint32_t train = 0; int32_t days = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.days); } };         ///< Train 0: the company. Days 0 for a train: as the company.
struct NameOrders { uint32_t train = 0; std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.name); } };
/** The same model can have another name in each company. An empty name: the old one again. */
struct NameModel { uint16_t model = 0; std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.model, s.name); } };
struct HideModel { uint16_t model = 0; bool hide = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.model, s.hide); } };           ///< Only the list to buy from changes.
struct AnswerOffer { uint16_t model = 0; bool yes = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.model, s.yes); } };
struct SendToDepot { uint32_t train = 0; bool stay = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.stay); } };          ///< Again: never mind.

struct MoveGroup { uint32_t group = 0, parent = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.group, s.parent); } };                                                          ///< Into another group, with everything inside. Parent 0: out of all.
struct KeepApart { uint32_t group = 0; bool apart = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.group, s.apart); } };                                                   ///< Rules to replace models that hold for the whole company don't hold for this group and those inside.
struct RenewNow { uint32_t train = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train); } }; ///< It stands in a depot: everything in it becomes new at once, or another model where a rule says so. Whatever its age, and whatever money must be kept.
struct ResetLate { uint32_t train = 0; bool all = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.all); } };                                                       ///< It is on time from now on. All: everybody with these orders.

struct Group {
	uint32_t id = 0, parent = 0;
	uint8_t company = 0;
	std::string name;
	int32_t colour = -1;                   ///< Also of its vehicles, see Dispatch::ColourOf. -1: none.
	bool apart = false;                    ///< See KeepApart.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.parent, s.company, s.name, s.colour); a.Since(7, s.apart); }
};
struct Swap {
	uint8_t company = 0;
	uint32_t group = 0;
	uint16_t from = 0, to = 0;
	bool shorten = true;
	int32_t told = -1000;                  ///< Day of the last message that it doesn't work.
	bool old = false;                      ///< Only when it is old.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.group, s.from, s.to, s.shorten, s.told); a.Since(7, s.old); }
};
struct Habits {
	bool renew = true;
	int64_t keep = 20000000;
	int32_t service = 200;                 ///< Days.
	int32_t months = 0;                    ///< Renewal so long after the end of its life. Below 0: before it.
	static constexpr int32_t MOST_MONTHS = 24;
	bool Old(int32_t age, int32_t life) const { return age >= life * 365 + int64_t(this->months) * 365 / 12; } ///< Age in days, life in years.
	std::map<uint16_t, std::string> names; ///< Own names for models.
	std::vector<uint16_t> hidden;          ///< Models that this company doesn't want to see. In order.
	std::vector<uint8_t> guests;           ///< Companies whose trains may use the tracks of this one. In order.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.renew, s.keep, s.service); a.Since(2, s.names); a.Since(2, s.hidden); a.Since(2, s.guests); a.Since(7, s.months); }
};
/** A maker lets one company have a new model a year before everybody else. */
struct Offer {
	uint16_t model = 0;
	uint8_t company = 0;                   ///< Who can answer now, or who has taken it. 0: the maker has not asked anybody yet.
	bool taken = false;
	int32_t until = 0;                     ///< Day on which the next company is asked.
	std::vector<uint8_t> asked;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.model, s.company, s.taken, s.until, s.asked); }
};
/** What all lists of models have. */
struct Ware { const char *name, *what, *about; uint16_t from, until; uint8_t climates; bool leads; }; ///< Leads: an engine or a vehicle, not a wagon.

/** The part of Railway, and of the others, that knows orders and groups but not how vehicles move. */
class Dispatch {
public:
	std::map<uint32_t, OrderList> lists;
	std::map<uint32_t, Group> groups;
	std::vector<Swap> swaps;
	std::map<uint8_t, Habits> habits;
	std::vector<Offer> offers;             ///< Of new models. They disappear when everybody can buy the model.

	/** Everything around the vehicles during a step or a command. */
	struct Scene {
		Economy &economy;
		Stations &stations;
		const Place &place;
		class Locks *locks = nullptr;      ///< Of canals. Only ships need them. Null: they stand open.
		class Leaves *leaves = nullptr;    ///< Bridges that open for ships. Null: they always stand open for ships, and are never closed for others.
		bool no_crashes = false;           ///< Only in the sandbox.
		const class Woods *woods = nullptr; ///< For what travellers see. Null: nobody drives in this scene, or there are no woods.
		const struct Surroundings *around = nullptr; ///< For the yards of houses. Null: no house has one.
	};
	virtual ~Dispatch() = default;

	std::string NameOf(const Order &order, const Scene &scene) const;
	void LookOut(Unit &unit, double from, double to, const Scene &scene) const; ///< Travellers look out of the window each 100 m. From and to: how far it had travelled before and after this step. See scenic.h.
	/* makers.cpp. The number of a model is its place in the list. */
	std::string ModelName(uint8_t company, uint16_t model) const; ///< As this company calls it.
	bool Hidden(uint8_t company, uint16_t model) const;
	virtual int32_t FirstWare() const = 0; ///< In the news the number of a model is this plus its place.
	bool Sells(uint8_t company, uint16_t model, int32_t year) const; ///< This company can buy it: it is on sale, or was offered to this company first.
	bool keeps = false;                    ///< Setting::OldModels, as it was when somebody last looked. Not saved.
	int climate = 0;                       ///< The world that it sells for, in the same way.
	void Heed(const Economy &e); ///< Takes both from the settings.
	const Offer *OfferFor(uint8_t company) const; ///< One that waits for an answer of this company, or null.
	/** What the vehicles of each list are, and what each station has, for a look at all lists at once. */
	struct Roll {
		struct List { int vehicles = 0, kmh = 9999; uint64_t carries = 0; const Unit *first = nullptr; };
		std::map<uint32_t, List> lists;
		std::map<uint32_t, uint8_t> kinds; ///< Of each station: a bit for each StopKind.
	};
	std::vector<std::string> OddOf(const OrderList &list, const Scene &scene, const Roll *roll = nullptr) const; ///< What makes no sense in the orders.
	/** Why SetOrders with this list would be refused, for all that share it. Empty: it would not. */
	std::string WhyNot(uint32_t unit, const std::vector<Order> &orders, const Scene &scene) const;
	virtual std::string NoStop(const std::string &station) const = 0; ///< What to say of a station where none of these vehicles can halt.
	bool StopsAt(const Unit &unit, StopKind kind) const; ///< It can load at such a place.
	/** Ticks at which it is expected at the place of each order, from now on. -1: not known. */
	std::vector<int64_t> Expected(const Unit &unit, const Scene &scene) const;
	int32_t Best(const Unit &unit, const Economy &economy) const { return this->BestOf(unit, economy.Today().year, economy.clock.day); } ///< The best reliability that a service still gives, in millionths.
	struct Board { uint32_t train; int64_t tick; int32_t late; bool leaves; uint32_t to; };
	/** Every vehicle and its place, in order of id. */
	void StationsJoined(const std::map<uint32_t, uint32_t> &moved); ///< What Stations::Join gave: in orders, loads and calls.
	void LookAll(const SafeFunction<void(const Unit &, Vec3)> &visit) const { this->Each([&](const Unit &u) { visit(u, this->PlaceOf(u)); }); }
	bool Due(const Unit &unit, const Economy &economy, int32_t times = 1) const; ///< For a visit to a depot. Times 3: it has waited three times as long as it should.
	virtual bool Stale(const Unit &unit, const Economy &economy) const = 0; ///< A depot would put a new vehicle in the place of it, or of a part of it.
	int32_t ColourOf(const Unit &unit) const; ///< Of its group, or else of a group around that. -1: the colours of the company.
	const Swap *RuleOf(uint8_t company, uint32_t group, uint16_t model) const; ///< What holds for a model in this group: the innermost rule. Null: none.
	std::vector<Board> BoardOf(uint32_t station, const Scene &scene, int most) const; ///< The next arrivals and departures.

protected:
	uint32_t next = 1;                     ///< For vehicles, their parts, lists and groups.

	/* What each kind of vehicle adds. */
	virtual void Each(const SafeFunction<void(Unit &)> &visit) = 0; ///< In order of id.
	virtual Unit *Get(uint32_t id) = 0;    ///< Null: gone.
	virtual const char *Word() const = 0;  ///< "train"
	virtual const char *Shed() const { return "depot"; }
	struct Mark { bool there; uint8_t company; std::string name; };
	virtual Mark MarkOf(OrderKind kind, uint32_t id) const = 0; ///< A waypoint or a depot.
	virtual bool Stops(StopKind kind, const OrderList &list) const = 0; ///< Whether the vehicles of this list can stop at such a place.
	virtual Vec3 PlaceOf(const Unit &unit) const = 0;
	virtual int32_t BuiltOf(const Unit &unit) const = 0; ///< Day of its oldest part. A high number when it is empty.
	virtual int32_t LifeOf(const Unit &unit) const = 0;  ///< Years.
	virtual int32_t BestOf(const Unit &unit, int32_t year, int32_t day) const = 0; ///< Reliability after a service.
	virtual uint64_t CanCarry(const Unit &unit) const = 0; ///< After a change too. One bit for each kind.
	virtual std::string NotReady(const Unit &unit) const = 0;
	virtual void Forget(Unit &unit) = 0;   ///< Its goal has changed.
	virtual void Restart(Unit &unit) = 0;  ///< The player lets it drive again: it looks for its way at once.
	virtual Answer ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) = 0;
	virtual std::string Renew(Unit &unit, Scene &scene) = 0; ///< At once, see RenewNow. Gives why nothing happened, or nothing.
	virtual std::string BadSwap(uint16_t from, uint16_t to) const = 0;
	virtual std::string Refuses(const Unit &, const std::vector<Order> &, const Scene &) const { return ""; } ///< Orders that this one can never carry out.
	virtual void MoreOdd(const OrderList &, std::vector<std::string> &, const Scene &) const {} ///< And what is only strange or dangerous.

	virtual size_t Wares() const = 0;
	virtual Ware WareOf(size_t model) const = 0;
	void Makers(int32_t &known, bool quiet, Random &random, Scene &scene); ///< In each tick. New models and offers. Known: the last year that it has seen. Quiet: nobody here needs such vehicles.

	const Unit *Get(uint32_t id) const { return const_cast<Dispatch *>(this)->Get(id); }
	void Each(const SafeFunction<void(const Unit &)> &visit) const { const_cast<Dispatch *>(this)->Each([&](Unit &u) { visit(u); }); }

	/* orders.cpp */
	bool Decide(const Unit &unit, int32_t &order, const Scene &scene, Unit::Trouble &trouble) const; ///< Follows questions and skips what is gone. False: nothing to do.
	void NextOrder(Unit &unit);
	const Order *OrderOf(const Unit &unit) const; ///< The present one, or null.
	bool PlansDepot(const Unit &unit) const; ///< Its orders take it to a depot.
	int StopOf(const OrderList &list, int order) const; ///< Its number in the line of the stations.
	Roll Call(const Scene &scene) const;
	void SyncAll(Scene &scene);            ///< After a change of the stations: SyncLine and TellOrders for each list.
	void SyncLine(uint32_t list, Scene &scene, const Roll *roll = nullptr);
	void Opens(const Unit &unit, Scene &scene) const; ///< It sets out: see Stations::Opens.
	void Clean();                          ///< Lists without vehicles.
	uint32_t NewList(uint8_t company, std::vector<Order> orders);
	void TellOrders(OrderList &list, Scene &scene, const Roll *roll = nullptr);
	void CameTo(Unit &unit, Scene &scene); ///< Timetable: it has arrived.
	bool MayGo(Unit &unit, Scene &scene);  ///< Timetable: it has to leave now.
	std::string AtStopText(const Unit &unit, const Scene &scene) const;
	std::string GoalText(const Unit &unit, const Scene &scene) const;

	/* fleet.cpp */
	std::string NewName(uint8_t company) const;
	bool InGroup(uint32_t group, uint32_t in) const;
	const Habits &HabitsOf(uint8_t company) const;
	Swap *RuleFor(const Unit &unit, uint16_t model, bool old); ///< Null when the rule waits until it is old.
	bool Renews(const Unit &unit, uint16_t model, int32_t built, int32_t life, const Economy &economy) const; ///< Because of a rule or its age, when the new one is for sale.
	void Tell(const Unit &unit, NewsKind kind, int weight, const std::string &text, Scene &scene) const;
	static void NoLonger(Unit &unit) { if (unit.to_depot && (unit.caller.load == Loading::FullAll || unit.caller.load == Loading::FullAny)) unit.caller.load = Loading::Available; } ///< Called to a depot, it no longer waits for a full load.
	void Vex(Unit &unit, Unit::Trouble trouble, Scene &scene);
	bool Wear(Unit &unit, bool moving, Random &random, Scene &scene); ///< Each day. True: it breaks down now.
	static bool Emptied(Unit &unit);       ///< Nothing is aboard, so it can be changed at a station. Otherwise it tells why not.
	bool CameInside(Unit &unit, Cargo &refit); ///< A depot: goes on with the orders. True: it stays there.
	uint64_t MayBring(const Unit &unit, int order, const Scene &scene) const; ///< For Order::any: what it can carry, may stop with at all its stops, and can leave at one of the others. One bit for each kind.
	static Cargo NextCargo(const Unit &unit, Cargo now, const Scene &scene); ///< For which cargo a vehicle with one hold changes at this station.
	void Serviced(Unit &unit, bool stay, Scene &scene);
	void YearEnds(Scene &scene);
	void ListsMerged(uint8_t from, uint8_t to);
	void ListsClosed(uint8_t company);
	void Leaves(uint8_t company, uint8_t heir); ///< It takes no more offers and is nobody's guest. Heir 0: none.
	std::string CannotFollow(uint8_t company, const std::vector<Order> &orders, const Scene &scene) const;
	bool GroupOf(uint8_t company, uint32_t group) const; ///< It exists, or it is 0.
	Unit *Mine(uint8_t company, uint32_t unit, Answer &answer);
	Unit *InShed(uint8_t company, uint32_t unit, Answer &answer); ///< It stands still in a depot.

	Answer Shared(uint8_t company, const RunTrain &c, Scene &scene);
	Answer Shared(uint8_t company, const SkipTo &c, Scene &scene);
	Answer Shared(uint8_t company, const SetOrders &c, Scene &scene);
	Answer Shared(uint8_t company, const UseOrders &c, Scene &scene);
	Answer Shared(uint8_t company, const NameTrain &c, Scene &scene);
	Answer Shared(uint8_t company, const NameOrders &c, Scene &scene);
	Answer Shared(uint8_t company, const FillTimes &c, Scene &scene);
	Answer Shared(uint8_t company, const Spacing &c, Scene &scene);
	Answer Shared(uint8_t company, const MakeGroup &c, Scene &scene);
	Answer Shared(uint8_t company, const ChangeGroup &c, Scene &scene);
	Answer Shared(uint8_t company, const JoinGroup &c, Scene &scene);
	Answer Shared(uint8_t company, const GroupRun &c, Scene &scene);
	Answer Shared(uint8_t company, const ReplaceModel &c, Scene &scene);
	Answer Shared(uint8_t company, const Renewal &c, Scene &scene);
	Answer Shared(uint8_t company, const ServiceEvery &c, Scene &scene);
	Answer Shared(uint8_t company, const NameModel &c, Scene &scene);
	Answer Shared(uint8_t company, const HideModel &c, Scene &scene);
	Answer Shared(uint8_t company, const AnswerOffer &c, Scene &scene);
	Answer Shared(uint8_t company, const MoveGroup &c, Scene &scene);
	Answer Shared(uint8_t company, const KeepApart &c, Scene &scene);
	Answer Shared(uint8_t company, const ResetLate &c, Scene &scene);
	Answer Shared(uint8_t company, const RenewNow &c, Scene &scene);
};

} // namespace rv
