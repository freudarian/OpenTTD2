// Riverfold: trains: what can be bought, how trains are put together, how they drive, and what their orders are.
// A part of the world. See Docs/trains.md.
#pragma once
#include "rv/dispatch.h"
#include "rv/rails.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <deque>

namespace rv {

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
	uint8_t climates = 7;    ///< One bit for each Climate in which it is sold. The toy world has its own.
	bool Takes(Cargo kind) const { return Known(kind) && (kind == this->load || (this->looks >> int(SpecOf(kind).look) & 1)); }
};
const std::vector<TrainModel> &TrainModels();
const tune::Ride &RideOf(Rail needs); ///< How trains that are made for this kind of track ride.
bool OnSale(const TrainModel &model, int32_t year, int climate = 0);
int32_t AllowedReliability(const TrainModel &model, int32_t year, int32_t age); ///< In millionths. New models have troubles, old ones too.
int32_t RoomFor(const TrainModel &model, Cargo kind);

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

/** What is at the end of the track that a train has claimed. None: a signal, where it goes on. */
enum class Aim : uint8_t { None, Berth, Depot, TrackEnd, COUNT };

struct RealTrain : Unit {
	std::vector<RailCar> cars;             ///< As they were put together.
	std::vector<uint32_t> hold_car;        ///< The place of its car in `cars`.

	bool flipped = false;                  ///< The last car drives in front.
	std::deque<Part> way;                  ///< The track that it has claimed, from below its last car on.
	double head = 0;                       ///< Its front, from the start of the way.
	double claim = 0;                      ///< The end of what it has claimed.
	double stop = -1;                      ///< Where it must stop on this way. -1: nowhere yet.
	double climb = 0;                      ///< Mean slope below it.
	Aim aim = Aim::None;
	uint32_t goal = 0;                     ///< The berth or depot at the end of the way.
	bool force = false;                    ///< Passes the next red signal.
	bool sight = false;                    ///< Drives slowly after that, on what the driver sees.
	bool turn_after = false;               ///< The player asked it to turn around.
	bool may_turn = false;                 ///< It has just stopped at a station or the end of the track.
	Side wish = Side::Choose;              ///< From the order that it has just carried out.
	int64_t waiting_since = -1;            ///< When it first did not get the track ahead.
	int64_t searched = -1000;              ///< Tick.
	std::vector<Stretch> want;             ///< The track that it waits for.
	uint32_t blocker = 0;                  ///< The train that holds it.
	double block_x = 0, block_y = 0;       ///< Where.

	/* Follows from the cars and the load. Not saved. */
	struct Made { double length = 0, mass = 0; int32_t kmh = 0, engine_kmh = 0, power = 0, pull = 0; bool cab = false; Rail needs = Rail::Plain; } made;
	void Refresh();
	bool Moves() const { return this->state != TrainState::InDepot; }
	double Tail() const { return this->head - this->made.length; }
	std::string WhyNot() const;            ///< Empty when the train is complete.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.company, s.name, s.list, s.group, s.cars, s.holds, s.hold_car, s.caller, s.state, s.stopped, s.flipped, s.depot, s.way, s.head, s.claim, s.stop, s.speed, s.travelled, s.climb);
		a(s.order, s.aim, s.goal, s.calls_at, s.visited, s.timer, s.before, s.force, s.sight, s.to_depot, s.stay, s.spread, s.turn_after, s.may_turn, s.wish, s.waiting_since, s.searched, s.want, s.blocker, s.block_x, s.block_y, s.trouble, s.trouble_since, s.told);
		a(s.reliability, s.serviced, s.service_days, s.breakdowns, s.running, s.day, s.told_day, s.whole_year, s.earned, s.cost, s.earned_before, s.cost_before, s.arrived, s.left, s.late, s.fill, s.fill_from, s.round_from);
		a.Since(14, s.losing);
	}
};

/* ---------------------------------------------------------------- Commands */

struct BuyTrain { uint32_t depot = 0; std::vector<uint16_t> models; uint32_t train = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.depot, s.models, s.train); } }; ///< A new one, or at the end of a train that stands in this depot.
struct SellCars { uint32_t train = 0; int32_t from = 0, count = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.from, s.count); } };  ///< Count 0: the whole train.
struct MoveCars { uint32_t train = 0; int32_t from = 0, count = 0; uint32_t to = 0; int32_t place = 0; bool turn = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.from, s.count, s.to, s.place, s.turn); } }; ///< Between trains in one depot. To 0: a new train.
struct CopyTrain { uint32_t train = 0; uint32_t depot = 0; bool share = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.depot, s.share); } };
struct TurnTrain { uint32_t train = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train); } };
struct PassRed { uint32_t train = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train); } };
struct Refit { uint32_t train = 0; Cargo kind = Cargo::Coal; int32_t car = -1; template <class S, class A> static void Fields(S &s, A &a) { a(s.train, s.kind, s.car); } }; ///< -1: all that can.
struct SolveJam { uint32_t train = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.train); } };                                ///< The way out that a Jam offers.
struct ChooseTurning { bool on = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.on); } };                             ///< Trains may turn around by themselves after a long wait. In multiplayer only the host.
struct LetIn { uint8_t company = 0; bool on = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.on); } };                    ///< The trains of that company may use the tracks of this one.
struct KeepPlatform { uint32_t berth = 0, train = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.berth, s.train); } };             ///< Only for trains with the same orders as this one. Train 0: for all again.
using TrainCommand = std::variant<BuyTrain, SellCars, MoveCars, CopyTrain, RunTrain, TurnTrain, PassRed, SendToDepot, SkipTo, SetOrders, UseOrders, NameTrain, Refit, FillTimes, Spacing, NameMark, MakeGroup, ChangeGroup, JoinGroup, GroupRun, ReplaceModel, Renewal, ServiceEvery, NameOrders, ChooseTurning, SolveJam, NameModel, HideModel, AnswerOffer, LetIn, KeepPlatform, MoveGroup, KeepApart, ResetLate, RenewNow>;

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

class Railway : public Dispatch {
public:
	std::map<uint32_t, RealTrain> trains;
	Random random;
	std::vector<Wreck> wrecks;             ///< Accidents of the last minute.
	std::vector<Jam> jams;                 ///< Found again from time to time.
	bool turn_when_stuck = false;          ///< Trains may turn around after a long wait at a signal.
	std::map<uint32_t, uint32_t> kept;     ///< Platforms for one line only: the list of orders of its trains. Without trains it is for all again.
	int32_t weight = 100, hills = 100;     ///< Per cent, for all trains in the game. Step() takes them from the settings.
	int32_t most_trains = 5000;            ///< For each company.

	explicit Railway(uint64_t seed) { this->random.state = seed; }
	RailsPtr Plan() const { return this->rails; } ///< Take a copy of the pointer before using it on another thread.
	TracksPtr Map() const { return this->tracks; }

	/** After any change of tracks, signals or depots. Also after loading. @param split As in Plan of network.h. */
	void SetRails(NetworkPtr net, RailsPtr rails, const std::map<uint32_t, std::vector<uint32_t>> &split = {}, const std::map<uint32_t, MovedTo> &joined = {});
	bool Holds(uint32_t edge) const;       ///< A train has claimed it, so it cannot be removed or changed.
	uint32_t Holder(uint32_t edge) const;  ///< The first train that has claimed it. 0: none.
	bool HoldsDepot(uint32_t depot) const; ///< Trains are inside.
	/** Before these edges become another kind of track. Shut: trains in a depot there that could never come out, so it cannot be done. Lost: trains with orders there that will not find a way. */
	struct Changed { std::vector<uint32_t> shut, lost; std::string Names(const std::vector<uint32_t> &trains, const Railway &railway) const; };
	Changed Changing(const std::vector<uint32_t> &edges, Rail to) const;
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
	std::pair<double, double> Wanted(const RealTrain &train, const std::vector<Stretch> &want) const;
	/** Seconds until the track that a train waits for will probably be free. -1: nobody can know. */
	int FreeIn(const RealTrain &train, const Scene &scene, int depth = 0) const;
	bool Welcome(uint8_t owner, uint8_t company) const; ///< Trains of this company may drive on the tracks of that one.
	bool May(const RealTrain &train, const Edge &edge) const { return Carries(edge.rail, train.made.needs) && this->Welcome(edge.owner, train.company); }
	bool KeptFrom(uint32_t berth, uint32_t list) const { auto k = this->kept.find(berth); return k != this->kept.end() && k->second != list && this->lists.contains(k->second); }
	std::string StatusOf(const RealTrain &train, const Scene &scene) const; ///< One clear sentence.
	std::string QueueText(const RealTrain &train) const;                    ///< For one that waits in a queue: who stands at the front, and whether a signal is missing. Empty: nothing to add.
	std::string HoldText(const RealTrain &train, const Scene &scene) const; ///< Which trains with another goal stand behind this one while it waits, and what helps. Empty: none.
	struct Light { bool green; uint32_t train; }; ///< For whom it is green, or because of whom it is red.
	Light LightOf(const Signal &signal) const;
	std::vector<Stretch> ClaimOf(const RealTrain &train) const;
	double LongestOf(uint8_t company) const; ///< Metres. For RailPlan.
	bool Claimed(uint32_t edge, double from, double to) const; ///< A train is on this piece of track, or has claimed it.
	static constexpr uint32_t BRIDGE = 0xFFFFFFFF; ///< As RealTrain::blocker: no train, but a bridge that is open for a ship.
	bool Coming(uint32_t edge, double s, double seconds) const; ///< A train is on this place of the track, or soon will be: for level crossings.
	Facts FactsOf(uint8_t company, int32_t day) const; ///< Only the parts about trains and signals.
	int64_t ValueOf(const RealTrain &train) const;

	uint64_t Digest() const;
	std::vector<uint8_t> Save() const;
	bool Restore(const std::vector<uint8_t> &bytes, NetworkPtr net); ///< Changes nothing when the bytes are damaged.
	bool Loaded(NetworkPtr net); ///< After reading Fields: finds the rest again. False: the numbers do not fit together, so throw it away.
	/** A change of the stations that it has not looked at yet. Saved beside it, so that a copy goes on in the same way. */
	bool Waits(const LayoutPtr &now) const { return this->seen && this->seen != now; }
	void Knows(LayoutPtr now, bool waits);  ///< After Loaded.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.trains, s.lists, s.groups, s.swaps, s.habits, s.random.state, s.rails, s.turn_when_stuck, s.weight, s.hills, s.most_trains, s.next, s.year, s.model_year, s.wrecks, s.jams); a.Since(2, s.offers); a.Since(2, s.kept); }

private:
	RailsPtr rails = std::make_shared<const Rails>();
	TracksPtr tracks = std::make_shared<const Tracks>(std::make_shared<const Network>(), std::make_shared<const Rails>(), nullptr);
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
		std::vector<Stretch> clear;        ///< This must be free as well, for the way back after turning around.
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
	const class Leaves *leaves = nullptr;  ///< Of the scene, during a step or a command.
	uint32_t Blocker(const RealTrain &train, const std::vector<Stretch> &track, bool turned = false, double *x = nullptr, double *y = nullptr) const;
	Ahead Shunt(const RealTrain &train, const Ahead &on, const Scene &scene) const; ///< @param on The way without turning around.
	uint32_t Elder(const RealTrain &train, const std::vector<Stretch> &track, int64_t tick) const; ///< A train that has waited longer, a minute at least, for track that this one could have now. 0: none.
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
	void FindJams(Scene &scene);
	void Crash(RealTrain &a, RealTrain &b, Scene &scene);
	void CheckCrash(RealTrain &train, Scene &scene);
	std::vector<Stretch> Cover(const RealTrain &train, double from, double to) const;
	Spot At(const RealTrain &train, double at) const;
	bool Healthy() const;
	/* yard.cpp */
	void Day(RealTrain &train, Scene &scene);
	void Fit(RealTrain &train, Scene &scene);      ///< After a change of its cars.
	std::string Replace(RealTrain &vehicle, Scene &scene, bool now = false); ///< By a rule or because of age. Now: the player wants it, and it gives why not.
	std::string Renew(Unit &unit, Scene &scene) override { return this->Replace(static_cast<RealTrain &>(unit), scene, true); }
	bool ChangeFor(RealTrain &train, Cargo kind, int car, Scene &scene, Answer &answer, bool stop = false); ///< Stop: at a station, for less money.
	void ChangeHere(RealTrain &train, Scene &scene);
	bool ChangeAny(RealTrain &train, Scene &scene); ///< Each empty wagon for what still waits most when those before it are full. True: something was changed.
	int32_t PlaceHolds(RealTrain &train) const; ///< Where each wagon stands beside the platform. Gives the length, in decimetres.
	void Remove(uint32_t train, Scene &scene);
	bool Fits(const std::vector<RailCar> &cars, const Scene &scene) const;
	int Whole(const RealTrain &train, int from, int count, int &first) const; ///< With the sets that belong together.
	uint32_t NewTrain(uint8_t company, uint32_t depot, uint32_t list, Scene &scene);
	Answer BuyInto(uint8_t company, uint32_t depot, uint32_t train, const std::vector<uint16_t> &models, const std::vector<Cargo> *kinds, Scene &scene);
	RealTrain *Mine(uint8_t company, uint32_t train, Answer &answer) { return static_cast<RealTrain *>(this->Dispatch::Mine(company, train, answer)); }
	RealTrain *InShed(uint8_t company, uint32_t train, Answer &answer) { return static_cast<RealTrain *>(this->Dispatch::InShed(company, train, answer)); }
	template <class T> Answer Run(uint8_t company, const T &command, Scene &scene);
	/* For Dispatch. */
	void Each(const SafeFunction<void(Unit &)> &visit) override { for (auto &[id, t] : this->trains) visit(t); }
	Unit *Get(uint32_t id) override { auto t = this->trains.find(id); return t == this->trains.end() ? nullptr : &t->second; }
	const char *Word() const override { return "train"; }
	Mark MarkOf(OrderKind kind, uint32_t id) const override;
	bool Stops(StopKind kind, const OrderList &) const override { return kind == StopKind::Rail; }
	std::string NoStop(const std::string &station) const override { return "Trains cannot stop at " + station + ": it has no platform."; }
	Vec3 PlaceOf(const Unit &unit) const override { return this->HeadOf(static_cast<const RealTrain &>(unit)); }
	int32_t BuiltOf(const Unit &unit) const override;
	uint64_t CanCarry(const Unit &unit) const override;
	int32_t LifeOf(const Unit &unit) const override;
	bool Stale(const Unit &unit, const Economy &economy) const override;
	int32_t BestOf(const Unit &unit, int32_t year, int32_t day) const override; ///< The weakest engine counts.
	std::string NotReady(const Unit &unit) const override { return static_cast<const RealTrain &>(unit).WhyNot(); }
	void Forget(Unit &unit) override;      ///< The claimed track stays.
	void Restart(Unit &unit) override { RealTrain &t = static_cast<RealTrain &>(unit); t.want.clear(); t.waiting_since = -1; t.searched = -1000; }
	Answer ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) override;
	std::string BadSwap(uint16_t from, uint16_t to) const override;
	size_t Wares() const override { return TrainModels().size(); }
	Ware WareOf(size_t model) const override { const auto &m = TrainModels()[model]; return {m.name, m.engine ? "engine" : "wagon", m.about, m.from, m.until, m.climates, m.engine}; }
	int32_t FirstWare() const override { return 0; }
};

} // namespace rv
