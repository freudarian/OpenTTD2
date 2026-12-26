// Riverfold: trains: what can be bought, how trains are put together, how they drive, and what their orders are.
// A part of the world. See Docs/trains.md.
#pragma once
#include "rv/rails.h"
#include <deque>

namespace rv {

/** Saves a kind of cargo that can also be NOTHING. */
template <class A> void MaybeCargo(A &a, const Cargo &kind) { const uint8_t n = uint8_t(kind); a(n); }
template <class A> void MaybeCargo(A &a, Cargo &kind) { uint8_t n = uint8_t(kind); a(n); kind = Cargo(std::min(n, uint8_t(NOTHING))); }

/* ---------------------------------------------------------------- Models */

/** New ones only at the end, because saved games hold their numbers. */
struct TrainModel {
	const char *name;
	const char *about;       ///< One short sentence for the depot window.
	bool engine;
	bool cab;                ///< A driver can sit at the back too, so turning around is quick.
	uint16_t from, until;    ///< Years in which it is sold.
	uint8_t life;            ///< Years.
	int64_t price, running;  ///< Cents, and cents in a year.
	int32_t kmh;             ///< 0: no limit of its own.
	int32_t power;           ///< Kilowatts.
	int32_t pull;            ///< Kilonewtons, before the wheels slip.
	int32_t tonnes;          ///< Empty.
	int32_t length, pivot;   ///< Decimetres: over the buffers, and from the middle to each pivot. See Art/TRAINS.md.
	int32_t reliability;     ///< Thousandths, when it is serviced.
	Cargo load;              ///< NOTHING for an engine that carries nothing.
	int32_t room, speed;     ///< Units, and units loaded in a second.
	uint32_t looks;          ///< One bit for each CargoLook that it can be changed for.
	Rail needs;              ///< The track that it needs. Electric: with wires.
	int32_t partner;         ///< Sold together with this model, and never taken apart. -1: alone.
	bool Takes(Cargo kind) const { return kind != NOTHING && (kind == this->load || (this->looks >> int(SpecOf(kind).look) & 1)); }
};
const std::vector<TrainModel> &TrainModels();
bool OnSale(const TrainModel &model, int32_t year);
int32_t AllowedReliability(const TrainModel &model, int32_t year, int32_t age); ///< In millionths. New models have troubles, old ones too.
int32_t RoomFor(const TrainModel &model, Cargo kind);

/* ---------------------------------------------------------------- Orders */

enum class OrderKind : uint8_t { Station, Waypoint, Depot, NearestDepot, If, COUNT };
enum class Ask : uint8_t { Full, Reliability, Speed, Age, YearsLeft, ServiceDue, Always, COUNT };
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
	Cargo refit = NOTHING;                 ///< Changes the wagons for this.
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
		MaybeCargo(a, s.refit);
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
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.name, s.orders, s.every, s.start, s.last_left, s.depot_left, s.round, s.told); }
};

/* ---------------------------------------------------------------- Trains */

struct RailCar {
	uint32_t id = 0;
	uint16_t model = 0;
	bool turned = false;                   ///< Its front looks to the back of the train.
	bool tied = false;                     ///< Belongs to the next one: a fixed set.
	int32_t built = 0;                     ///< Day.
	int64_t value = 0;                     ///< What was paid for it.
	Cargo kind = NOTHING;                  ///< What it carries now.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.model, s.turned, s.tied, s.built, s.value); MaybeCargo(a, s.kind); }
};

enum class TrainState : uint8_t { InDepot, Driving, AtStation, Turning, Broken, Crashed, COUNT };
/** What is at the end of the track that a train has claimed. None: a signal, where it goes on. */
enum class Aim : uint8_t { None, Berth, Depot, TrackEnd, COUNT };

struct RealTrain {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;
	uint32_t list = 0;                     ///< Its orders.
	uint32_t group = 0;
	std::vector<RailCar> cars;             ///< As they were put together.
	std::vector<Hold> holds;               ///< Each car that carries something has one.
	std::vector<uint32_t> hold_car;        ///< The place of its car in `cars`.
	Caller caller;

	TrainState state = TrainState::InDepot;
	bool stopped = true;                   ///< By the player.
	bool flipped = false;                  ///< The last car drives in front.
	uint32_t depot = 0;                    ///< Where it stands inside, or where it drives in or out.
	std::deque<Part> way;                  ///< The track that it has claimed, from below its last car on.
	double head = 0;                       ///< Its front, from the start of the way.
	double claim = 0;                      ///< The end of what it has claimed.
	double stop = -1;                      ///< Where it must stop on this way. -1: nowhere yet.
	double speed = 0;                      ///< Metres in a second.
	double travelled = 0;                  ///< For the wheels.
	double climb = 0;                      ///< Mean slope below it.
	int32_t order = 0;                     ///< The one that it is on its way to, or that it carries out.
	Aim aim = Aim::None;
	uint32_t goal = 0;                     ///< The berth or depot at the end of the way.
	uint32_t calls_at = 0;                 ///< A station on the way where it stops without an order.
	uint32_t visited = 0;                  ///< The last such station.
	int32_t timer = 0;                     ///< Ticks: turning, a breakdown, a service.
	TrainState before = TrainState::Driving; ///< A breakdown.
	bool force = false;                    ///< Passes the next red signal.
	bool sight = false;                    ///< Drives slowly after that, on what the driver sees.
	bool to_depot = false;                 ///< Sent to a depot, or a service is due.
	bool stay = false;                     ///< And it stops there.
	bool spread = false;                   ///< Leaves the depot with even distances to the others.
	bool turn_after = false;               ///< The player asked it to turn around.
	bool may_turn = false;                 ///< It has just stopped at a station or the end of the track.
	Side wish = Side::Choose;              ///< From the order that it has just carried out.
	int64_t waiting_since = -1;            ///< When it first did not get the track ahead.
	int64_t searched = -1000;              ///< Tick.
	std::vector<Stretch> want;             ///< The track that it waits for.
	uint32_t blocker = 0;                  ///< The train that holds it.
	double block_x = 0, block_y = 0;       ///< Where.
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
	int64_t earned = 0, cost = 0, earned_before = 0, cost_before = 0; ///< This year and last year.
	/* Timetable. */
	int64_t arrived = 0, left = 0;         ///< Ticks.
	int32_t late = 0;                      ///< Ticks. Below 0: early.
	bool fill = false;                     ///< Writes its times into the list.
	int32_t fill_from = -1;                ///< The order where that began.
	int64_t round_from = -1;               ///< Tick at the first stop.

	/* Follows from the cars and the load. Not saved. */
	struct Made { double length = 0, mass = 0; int32_t kmh = 0, power = 0, pull = 0; bool cab = false; Rail needs = Rail::Plain; } made;
	void Refresh();
	bool May(const Edge &edge) const { return edge.rail >= this->made.needs && (edge.owner == 0 || edge.owner == this->company); } ///< Drive there.
	bool Moves() const { return this->state != TrainState::InDepot; }
	double Tail() const { return this->head - this->made.length; }
	std::string WhyNot() const;            ///< Empty when the train is complete.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.company, s.name, s.list, s.group, s.cars, s.holds, s.hold_car, s.caller, s.state, s.stopped, s.flipped, s.depot, s.way, s.head, s.claim, s.stop, s.speed, s.travelled, s.climb);
		a(s.order, s.aim, s.goal, s.calls_at, s.visited, s.timer, s.before, s.force, s.sight, s.to_depot, s.stay, s.spread, s.turn_after, s.may_turn, s.wish, s.waiting_since, s.searched, s.want, s.blocker, s.block_x, s.block_y, s.trouble, s.trouble_since, s.told);
		a(s.reliability, s.serviced, s.service_days, s.breakdowns, s.running, s.day, s.told_day, s.whole_year, s.earned, s.cost, s.earned_before, s.cost_before, s.arrived, s.left, s.late, s.fill, s.fill_from, s.round_from);
	}
};

/* ---------------------------------------------------------------- Commands */

struct BuyTrain { uint32_t depot = 0; std::vector<uint16_t> models; uint32_t train = 0; }; ///< A new one, or at the end of a train that stands in this depot.
struct SellCars { uint32_t train = 0; int32_t from = 0, count = 0; };  ///< Count 0: the whole train.
struct MoveCars { uint32_t train = 0; int32_t from = 0, count = 0; uint32_t to = 0; int32_t place = 0; bool turn = false; }; ///< Between trains in one depot. To 0: a new train.
struct CopyTrain { uint32_t train = 0; uint32_t depot = 0; bool share = false; };
struct RunTrain { uint32_t train = 0; bool run = true; };
struct TurnTrain { uint32_t train = 0; };
struct PassRed { uint32_t train = 0; };
struct SendToDepot { uint32_t train = 0; bool stay = true; };          ///< Again: never mind.
struct SkipTo { uint32_t train = 0; int32_t order = -1; };             ///< -1: the next one.
struct SetOrders { uint32_t train = 0; std::vector<Order> orders; };   ///< For all trains that share the list.
struct UseOrders { uint32_t train = 0, from = 0; bool share = false; }; ///< From 0: leaves a shared list and keeps a copy.
struct NameTrain { uint32_t train = 0; std::string name; };
struct Refit { uint32_t train = 0; Cargo kind = Cargo::Coal; int32_t car = -1; }; ///< -1: all that can.
struct FillTimes { uint32_t train = 0; bool fill = true; };
struct Spacing { uint32_t train = 0; int32_t every = 0; int32_t start = 0; }; ///< Start: ticks from now.
struct NameMark { uint32_t id = 0; std::string name; };                ///< A depot or waypoint.
struct MakeGroup { std::string name; uint32_t parent = 0; };
struct ChangeGroup { uint32_t group = 0; std::string name; bool remove = false; int32_t colour = -1; };
struct JoinGroup { uint32_t train = 0, group = 0; };
struct GroupRun { uint32_t group = 0; enum What : uint8_t { Start, Stop, Service, COUNT } what = Start; };
struct ReplaceModel { uint32_t group = 0; uint16_t from = 0, to = 0; bool stop = false; bool shorten = true; }; ///< Group 0: the whole company.
struct Renewal { bool on = true; int64_t keep = 0; };                  ///< Same model, when old, as long as so much money is left.
struct ServiceEvery { uint32_t train = 0; int32_t days = 0; };         ///< Train 0: the company. Days 0 for a train: as the company.
struct NameOrders { uint32_t train = 0; std::string name; };
struct SolveJam { uint32_t train = 0; };                                ///< The way out that a Jam offers.
struct ChooseTurning { bool on = false; };                             ///< Trains may turn around by themselves after a long wait. In multiplayer only the host.
using TrainCommand = std::variant<BuyTrain, SellCars, MoveCars, CopyTrain, RunTrain, TurnTrain, PassRed, SendToDepot, SkipTo, SetOrders, UseOrders, NameTrain, Refit, FillTimes, Spacing, NameMark, MakeGroup, ChangeGroup, JoinGroup, GroupRun, ReplaceModel, Renewal, ServiceEvery, NameOrders, ChooseTurning, SolveJam>;

struct Group {
	uint32_t id = 0, parent = 0;
	uint8_t company = 0;
	std::string name;
	int32_t colour = -1;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.parent, s.company, s.name, s.colour); }
};
struct Swap {
	uint8_t company = 0;
	uint32_t group = 0;
	uint16_t from = 0, to = 0;
	bool shorten = true;
	int32_t told = -1000;                  ///< Day of the last message that it doesn't work.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.group, s.from, s.to, s.shorten, s.told); }
};
struct Habits {
	bool renew = true;
	int64_t keep = 20000000;
	int32_t service = 200;                 ///< Days.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.renew, s.keep, s.service); }
};

/** An accident, for the picture and the news. It is in the list until the track is free again. */
struct Wreck {
	uint32_t id = 0;
	int64_t tick = 0;
	Vec3 p;                                ///< Where they met.
	uint32_t first = 0, second = 0;        ///< The trains. They stay where they are until the wreck is cleared.
	double speed = 0;                      ///< With which they met, in metres a second.
	int32_t vehicles = 0, dead = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.tick, s.p.x, s.p.y, s.p.z, s.first, s.second, s.speed, s.vehicles, s.dead); }
};

/** Trains that wait for each other for ever. */
struct Jam {
	std::vector<uint32_t> trains;          ///< Each one waits for the next.
	std::string why;                       ///< For the player.
	uint32_t turn = 0;                     ///< This one can turn around and let the others pass: command SolveJam. 0: none can.
	bool depot = false;                    ///< It must go to a depot for that, because its goal lies on the other side.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.trains, s.why, s.turn, s.depot); }
};

/* ---------------------------------------------------------------- All trains */

class Railway {
public:
	std::map<uint32_t, RealTrain> trains;
	std::map<uint32_t, OrderList> lists;
	std::map<uint32_t, Group> groups;
	std::vector<Swap> swaps;
	std::map<uint8_t, Habits> habits;
	Random random;
	std::vector<Wreck> wrecks;             ///< Accidents of the last minute.
	std::vector<Jam> jams;                 ///< Found again from time to time.
	bool turn_when_stuck = false;          ///< Trains may turn around after a long wait at a signal.
	int32_t weight = 100, hills = 100;     ///< Per cent, for all trains in the game.
	int32_t most_trains = 5000;            ///< For each company.

	explicit Railway(uint64_t seed) { this->random.state = seed; }
	/** Everything around the trains during a step or a command. */
	struct Scene {
		Economy &economy;
		Stations &stations;
		const Place &place;
	};
	RailsPtr Plan() const { return this->rails; } ///< Take a copy of the pointer before using it on another thread.
	TracksPtr Map() const { return this->tracks; }

	/** After any change of tracks, signals or depots. Also after loading. @param split As in Plan of network.h. */
	void SetRails(NetworkPtr net, RailsPtr rails, const std::map<uint32_t, std::vector<uint32_t>> &split = {});
	bool Holds(uint32_t edge) const;       ///< A train has claimed it, so it cannot be removed or changed.
	bool HoldsDepot(uint32_t depot) const; ///< Trains are inside.
	std::string Danger(const RailsPtr &next) const; ///< Why this change must wait, for the player. Empty when it can be done now.

	Answer Do(uint8_t company, const TrainCommand &command, Scene &scene);
	void Step(Scene &scene);
	void Merged(uint8_t from, uint8_t to);
	void Closed(uint8_t company, Scene &scene); ///< All its trains disappear.

	/* To look at. */
	/** Places of the two pivots of a car, at the top of the rails. False: not on the track, so inside a depot. @param behind Metres before the present place. */
	bool Pose(const RealTrain &train, int car, double behind, Vec3 &front, Vec3 &back) const;
	bool Turned(const RealTrain &train, int car) const { return train.cars[car].turned != train.flipped; }
	Vec3 HeadOf(const RealTrain &train) const; ///< In a depot: its door.
	struct Front { uint32_t edge = 0; double s = 0; bool forward = true; };
	Front Where(const RealTrain &train) const; ///< Its front. Edge 0: in a depot.
	std::string StatusOf(const RealTrain &train, const Scene &scene) const; ///< One clear sentence.
	std::string NameOf(const Order &order, const Scene &scene) const;
	struct Light { bool green; uint32_t train; }; ///< For whom it is green, or because of whom it is red.
	Light LightOf(const Signal &signal) const;
	std::vector<Stretch> ClaimOf(const RealTrain &train) const;
	double LongestOf(uint8_t company) const; ///< Metres. For RailPlan.
	bool Coming(uint32_t edge, double s, double seconds) const; ///< A train is on this place of the track, or soon will be: for level crossings.
	Facts FactsOf(uint8_t company, int32_t day) const; ///< Only the parts about trains and signals.
	int64_t ValueOf(const RealTrain &train) const;
	std::vector<std::string> OddOf(const OrderList &list, const Scene &scene) const; ///< What makes no sense in the orders.
	struct Board { uint32_t train; int64_t tick; int32_t late; bool leaves; uint32_t to; };
	std::vector<Board> BoardOf(uint32_t station, const Scene &scene, int most) const; ///< The next arrivals and departures.

	uint64_t Digest() const;
	std::vector<uint8_t> Save() const;
	bool Restore(const std::vector<uint8_t> &bytes, NetworkPtr net); ///< Changes nothing when the bytes are damaged.
	bool Loaded(NetworkPtr net); ///< After reading Fields: finds the rest again. False: the numbers do not fit together, so throw it away.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.trains, s.lists, s.groups, s.swaps, s.habits, s.random.state, s.rails, s.turn_when_stuck, s.weight, s.hills, s.most_trains, s.next, s.year, s.model_year, s.wrecks, s.jams); }

private:
	RailsPtr rails = std::make_shared<const Rails>();
	TracksPtr tracks = std::make_shared<const Tracks>(std::make_shared<const Network>(), std::make_shared<const Rails>(), nullptr);
	uint32_t next = 1;                     ///< For trains, cars, lists and groups.
	int32_t year = 0;                      ///< Of the money clock.
	int32_t model_year = 0;                ///< Of the calendar: new models until then are known.
	/* These follow from the trains and the stations. */
	std::map<uint32_t, std::vector<uint32_t>> on; ///< Trains with a claim on each edge.
	std::map<int, std::vector<uint32_t>> in;      ///< Trains that were in each piece since they came on their present edges. Check with PiecesOf.
	LayoutPtr seen;
	std::map<uint32_t, std::vector<const Berth *>> berths_on;

	struct Goal {
		enum What : uint8_t { Berths, Pass, Point, Shed, AnyShed } what = Berths;
		uint32_t id = 0, berth = 0;
		uint8_t company = 0;
	};
	struct Route {
		bool found = false;
		double cost = 0;
		std::vector<Part> parts;           ///< The first one is where it begins.
		uint32_t goal = 0;                 ///< Berth, waypoint or depot.
		bool turns = false;                ///< It ends at the end of a track, to go on in the other direction.
	};
	/** The next piece of the way, up to a place where the train can wait without harm. */
	struct Ahead {
		bool found = false;
		double cost = 0;
		std::vector<Part> parts;           ///< New ones.
		std::vector<Stretch> track;
		Aim aim = Aim::None;
		uint32_t goal = 0, calls_at = 0;
		double back = 0;                   ///< The train stops so far before the end of the track.
		int32_t order = 0;                 ///< Waypoints on the way are done.
	};
	struct Spot { const Edge *edge = nullptr; double s = 0; bool forward = true; };

	/* railway.cpp */
	Route Find(const RealTrain &train, Part from, double s, const Goal &goal) const;
	bool GoalOf(const RealTrain &train, int32_t order, const Scene &scene, Goal &goal) const;
	Ahead Look(const RealTrain &train, Part from, double s, const Scene &scene) const;
	uint32_t Blocker(const RealTrain &train, const std::vector<Stretch> &track, bool turned = false, double *x = nullptr, double *y = nullptr) const;
	bool ExitFree(const Signal &entrance, uint32_t train, int depth) const;
	bool PieceFree(int piece, uint32_t train, uint32_t *who = nullptr) const;
	bool Extend(RealTrain &train, Scene &scene);
	void Commit(RealTrain &train, const Ahead &step);
	void Index(const RealTrain &train, bool add);
	void Release(RealTrain &train);
	void Turn(RealTrain &train);           ///< Begins to turn around.
	void Flip(RealTrain &train);
	bool CanBackOut(const RealTrain &train, const Scene &scene, bool &depot) const;
	bool Leave(RealTrain &train, Scene &scene);
	void Drive(RealTrain &train, Scene &scene);
	void Arrive(RealTrain &train, Scene &scene);
	void AtStation(RealTrain &train, Scene &scene);
	void InsideDepot(RealTrain &train, Scene &scene);
	void Watch(Scene &scene);              ///< The stations have changed.
	void Forget(RealTrain &train);         ///< The goal has changed. The claimed track stays.
	void Vex(RealTrain &train, RealTrain::Trouble trouble, Scene &scene);
	void FindJams(Scene &scene);
	void Crash(RealTrain &a, RealTrain &b, Scene &scene);
	void CheckCrash(RealTrain &train, Scene &scene);
	std::vector<Stretch> Cover(const RealTrain &train, double from, double to) const;
	Spot At(const RealTrain &train, double at) const;
	bool Healthy() const;
	/* orders.cpp */
	bool Decide(const RealTrain &train, int32_t &order, const Scene &scene, RealTrain::Trouble &trouble) const; ///< Follows questions and skips what is gone. False: nothing to do.
	bool Due(const RealTrain &train, const Scene &scene) const;
	void NextOrder(RealTrain &train);
	int StopOf(const OrderList &list, int order) const; ///< Its number in the line of the stations.
	void SyncLine(uint32_t list, Scene &scene);
	void Clean();                          ///< Lists without trains.
	uint32_t NewList(uint8_t company, std::vector<Order> orders);
	void TellOrders(OrderList &list, Scene &scene);
	void CameTo(RealTrain &train, Scene &scene);   ///< Timetable: it has arrived.
	bool MayGo(RealTrain &train, Scene &scene);    ///< Timetable: it has to leave now.
	/* yard.cpp */
	void Day(RealTrain &train, Scene &scene);
	void Fit(RealTrain &train, Scene &scene);      ///< After a change of its cars.
	void Replace(RealTrain &train, Scene &scene);
	bool ChangeFor(RealTrain &train, Cargo kind, int car, Scene &scene, Answer &answer);
	void Remove(uint32_t train, Scene &scene);
	std::string NewName(uint8_t company) const;
	bool InGroup(uint32_t group, uint32_t in) const;
	void NewYear(Scene &scene);
	bool Fits(const std::vector<RailCar> &cars) const;
	int Whole(const RealTrain &train, int from, int count, int &first) const; ///< With the sets that belong together.
	RealTrain *Mine(uint8_t company, uint32_t train, Answer &answer);
	RealTrain *InShed(uint8_t company, uint32_t train, Answer &answer); ///< It stands still in a depot.
	uint32_t NewTrain(uint8_t company, uint32_t depot, uint32_t list, Scene &scene);
	Answer BuyInto(uint8_t company, uint32_t depot, uint32_t train, const std::vector<uint16_t> &models, const std::vector<Cargo> *kinds, Scene &scene);
	template <class T> Answer Run(uint8_t company, const T &command, Scene &scene);
};

} // namespace rv
