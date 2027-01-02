// Riverfold: buses, trucks, trams, and the cars of the people: what can be bought, and how everything drives together.
// A part of the world. See Docs/roads.md.
#pragma once
#include "rv/bays.h"
#include "rv/dispatch.h"
#include "rv/ring.h"
#include "rv/streets.h"
#include "rv/safe.h"
#include <optional>
#include <set>

namespace rv {

/* ---------------------------------------------------------------- Models */

/** New ones only at the end, because saved games hold their numbers. */
struct RoadModel {
	const char *name;
	const char *about;       ///< One short sentence for the depot window.
	bool tram;
	bool cab;                ///< A tram with a cab at both ends goes back at the end of a track.
	uint16_t from, until;    ///< Years in which it is sold.
	uint8_t life;            ///< Years.
	int64_t price, running;  ///< Cents, and cents in a year.
	int32_t kmh;
	int32_t power;           ///< Kilowatts.
	int32_t kilograms;       ///< Empty.
	int32_t length;          ///< Decimetres.
	int32_t joint;           ///< From its front to the joint, in decimetres. 0: none.
	int32_t reliability;     ///< Thousandths, when it is serviced.
	Cargo load;
	int32_t room, speed;     ///< Units, and units loaded in a second.
	uint32_t looks;          ///< One bit for each CargoLook that it can be changed for.
	uint8_t climates = 7;    ///< One bit for each Climate in which it is sold. The toy world has its own.
	bool Takes(Cargo kind) const { return Known(kind) && (kind == this->load || (this->looks >> int(SpecOf(kind).look) & 1)); }
};
const std::vector<RoadModel> &RoadModels();
bool OnSale(const RoadModel &model, int32_t year, int climate = 0);
int32_t AllowedReliability(const RoadModel &model, int32_t year, int32_t age);
int32_t RoomFor(const RoadModel &model, Cargo kind);

/* ---------------------------------------------------------------- Everything that drives */

/** A piece of the way: a lane, a turn over a crossing, or the short way between a lane and a depot. */
struct Strip {
	enum class Type : uint8_t { Lane, Turn, Out, In, COUNT } type = Type::Lane;
	Lane lane;                             ///< Of a turn and of the way in: where it comes from.
	Lane to;                               ///< Of a turn and of the way out: where it goes.
	uint32_t yard = 0;
	double from = 0, end = 0;              ///< Along the lane, in the direction of travel. For the others 0 and the length.
	uint32_t court = 0, bay = 0;           ///< In a yard with bays: the slab, and the berth. The last part of the way out has no bay. In the yard of a house: 0, and the building.
	double across = 0;                     ///< In a yard with bays, when it crosses the road to or from the other lane: how many metres that lane is further away.
	struct Spot : Vec3 { template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y, s.z); } };
	std::vector<Spot> line;                ///< The way through a yard with bays or that of a house, with points at equal distances.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.type, s.lane, s.to, s.yard, s.from, s.end, s.court, s.bay, s.line); a.Since(2, s.across); }
	double Length() const { return this->end - this->from; }
	/* These follow from the lanes. */
	int queue = -1;                        ///< Everybody who is on it, or may come on to it.
	const Turn *turn = nullptr;
	bool open = true;                      ///< Nobody has to wait at the end of it.
};
/** A stretch of the other lane that one vehicle has for itself, to overtake or to cross it. */
struct Borrowed {
	Lane lane;
	double from = 0, to = 0;               ///< In the direction of that lane.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.lane, s.from, s.to); }
};
struct Mover {
	double body = 4.5;                     ///< Its length.
	std::deque<Strip> way;                 ///< From below its tail to the end of the track that it may use. Ends with a lane, or with the way into a depot.
	std::deque<Way> route;                 ///< Roads after that.
	double head = 0;                       ///< Its front, from the start of the way.
	double speed = 0;                      ///< Metres in a second.
	double travelled = 0;                  ///< For the wheels.
	double shift = 0;                      ///< Metres that it still is beside the middle of its lane, to the side of Left().
	int32_t old_lane = -1;                 ///< While it changes lanes: the number of the one that it leaves. It keeps its place there.
	std::vector<Borrowed> borrowed;
	uint32_t passes = 0;                   ///< The one that it overtakes now. A car: with the highest bit.
	uint32_t passed_by = 0;                ///< And who overtakes it.
	double pass_speed = 0;                 ///< Not faster than this while somebody overtakes it.
	int64_t waiting = -1;                  ///< Tick since which it stands at a crossing.
	uint32_t blocker = 0;                  ///< Who was in the way when it asked for the last time.
	int64_t entered = 0;                   ///< Tick when it came on to this road.
	uint32_t key = 0;                      ///< Its own number, as in `passes`.
	double Tail() const { return this->head - this->body; }
	template <class S, class A> static void Moving(S &s, A &a) { a(s.body, s.way, s.route, s.head, s.speed, s.travelled, s.shift, s.old_lane, s.borrowed, s.passes, s.passed_by, s.pass_speed, s.waiting, s.blocker, s.entered, s.key); }

	/* Not saved. */
	int ghost = -1;                        ///< The queue of the old lane.
	double top = 14;                       ///< Highest speed.
	double pull = 12;                      ///< Watts for each kilogram.
};
constexpr uint32_t CAR = 1u << 31;
constexpr uint32_t NOBODY = ~0u;            ///< In `passes`: it is on the other side of the road, and comes back where there is room.
/** Somebody's own car. It comes out of a driveway, drives around, and goes into another one. */
struct Car : Mover {
	int32_t left = 0;                      ///< Metres that it still wants to drive.
	uint8_t look = 0;                      ///< For the picture.
	bool Cart() const { return this->body > 5; } ///< With a horse, CART_LONG with it. A car has 4.5 m.
	void Made();                           ///< Its speed and power, from its look.
	template <class S, class A> static void Fields(S &s, A &a) { Moving(s, a); a(s.left, s.look); }
};

struct RoadVehicle : Unit, Mover {
	using Mover::speed;
	using Mover::travelled;
	uint16_t model = 0;
	int32_t built = 0;                     ///< Day.
	int64_t value = 0;
	Cargo kind = NOTHING;                  ///< What it carries now.
	/** Where it goes. Berth: a stop, on the last road of its route. */
	enum class Aim : uint8_t { None, Berth, Point, Yard, COUNT } aim = Aim::None;
	uint32_t goal = 0;
	Way goal_way;
	double goal_s = 0;                     ///< Where its front stops, in the direction of travel.
	int64_t searched = -100000;            ///< Tick.
	int32_t flips = 0;                     ///< A tram: how often it has changed its direction, so that the picture knows which end is in front.
	const RoadModel &Model() const { return RoadModels()[this->model]; }
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.company, s.name, s.list, s.group, s.holds, s.caller, s.state, s.stopped, s.depot, s.order, s.calls_at, s.visited, s.timer, s.before, s.to_depot, s.stay, s.spread, s.trouble, s.trouble_since, s.told);
		a(s.reliability, s.serviced, s.service_days, s.breakdowns, s.running, s.day, s.told_day, s.whole_year, s.earned, s.cost, s.earned_before, s.cost_before, s.arrived, s.left, s.late, s.fill, s.fill_from, s.round_from);
		Moving(s, a);
		a(s.model, s.built, s.value, s.aim, s.goal, s.goal_way, s.goal_s, s.searched, s.flips);
		MaybeCargo(a, s.kind);
		a.Since(14, s.losing);
	}
};

/* ---------------------------------------------------------------- Commands */

struct BuyRoad { uint32_t yard = 0; uint16_t model = 0; Cargo kind = NOTHING; template <class S, class A> static void Fields(S &s, A &a) { a(s.yard, s.model); MaybeCargo(a, s.kind); } }; ///< Kind: another cargo than the usual one.
struct SellRoad { uint32_t vehicle = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.vehicle); } };
struct CopyRoad { uint32_t vehicle = 0; uint32_t yard = 0; bool share = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.vehicle, s.yard, s.share); } };
struct RefitRoad { uint32_t vehicle = 0; Cargo kind = Cargo::Coal; template <class S, class A> static void Fields(S &s, A &a) { a(s.vehicle); MaybeCargo(a, s.kind); } };
struct TurnRoad { uint32_t vehicle = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.vehicle); } };                             ///< At the next place with enough room.
struct CarsRule { int32_t percent = 100; template <class S, class A> static void Fields(S &s, A &a) { a(s.percent); } };                            ///< Private cars. In multiplayer only the host.
using TrafficCommand = std::variant<BuyRoad, SellRoad, CopyRoad, RefitRoad, TurnRoad, CarsRule, RunTrain, SendToDepot, SkipTo, SetOrders, UseOrders, NameTrain, FillTimes, Spacing, NameMark, MakeGroup, ChangeGroup, JoinGroup, GroupRun, ReplaceModel, Renewal, ServiceEvery, NameOrders, NameModel, HideModel, AnswerOffer, MoveGroup, KeepApart, ResetLate, RenewNow>;

/** A vehicle that was hit by a train, for the picture and the news. */
struct RoadWreck {
	uint32_t id = 0;
	int64_t tick = 0;
	Vec3 p;
	Vec2 along;                            ///< The direction in which it drove.
	uint32_t vehicle = 0;                  ///< 0: somebody's car.
	uint16_t model = 0;                    ///< Without a vehicle: 1 for a cart with a horse.
	uint8_t look = 0;
	int32_t dead = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.tick, s.p.x, s.p.y, s.p.z, s.along.x, s.along.y, s.vehicle, s.model, s.look, s.dead); }
};

/* ---------------------------------------------------------------- All traffic */

class Traffic : public Dispatch {
public:
	std::map<uint32_t, RoadVehicle> vehicles;
	std::map<uint32_t, Car> cars;
	Random random;
	std::vector<RoadWreck> wrecks;         ///< Of the last minute.
	int32_t cars_percent = 100;
	int32_t most_vehicles = 5000;          ///< For each company.
	/** Whether a train is on a place of a track, or will be within so many seconds: Railway::Coming. Empty: no trains. */
	using Trains = SafeFunction<bool(uint32_t edge, double s, double seconds)>;

	explicit Traffic(uint64_t seed);
	Traffic(Traffic &&) = default;
	Traffic &operator=(Traffic &&) = default;
	StreetsPtr Plan() const { return this->lanes->streets; } ///< Take a copy of the pointer before using it on another thread.
	LanesPtr Map() const { return this->lanes; }

	/** After any change of roads, tracks or depots. @param split As in Plan of network.h. @param joined Pieces that are one road again. */
	void SetStreets(NetworkPtr net, StreetsPtr streets, const std::map<uint32_t, std::vector<uint32_t>> &split = {}, const std::map<uint32_t, MovedTo> &joined = {});
	bool Holds(uint32_t edge) const;       ///< A vehicle of a company is on it, so it cannot be removed. Private cars just disappear.
	bool HoldsYard(uint32_t yard) const;   ///< Vehicles are inside, or on their way in or out.
	std::string Danger(const StreetsPtr &next) const; ///< Why this change must wait. Empty when it can be done now.
	/** The same for another kind of road, another direction, or rails that go. The numbers of the edges must be the same. */
	std::string Danger(const Network &next, const std::map<uint32_t, MovedTo> *joined = nullptr) const;
	/** The same for a roundabout, asked before its roads are divided. Private cars on the crossing just disappear. */
	std::string Danger(const RingPlan &plan) const;
	std::string Danger(const Layout &next) const; ///< Somebody is in a yard with bays that would go.
	/** Road works in a town: some of its streets are dug up. */
	StreetsPtr DigUp(Vec2 centre, double radius, int64_t until, uint64_t seed) const;

	Answer Do(uint8_t company, const TrafficCommand &command, Scene &scene);
	void Step(Scene &scene, const Trains &trains = {});
	bool Upon(uint32_t edge, double from, double to) const; ///< Somebody is on this piece of a road.
	void Merged(uint8_t from, uint8_t to);
	void Closed(uint8_t company, Scene &scene);

	/* To look at. */
	/** A place on the way of a vehicle, so many metres behind its front, on the road. False: inside a depot. */
	bool Point(const Mover &mover, double behind, Vec3 &p) const;
	Vec3 HeadOf(const RoadVehicle &vehicle) const;
	std::string StatusOf(const RoadVehicle &vehicle, const Scene &scene) const;
	bool GateClosed(uint32_t edge, size_t gate) const { return this->closed.contains({edge, uint32_t(gate)}); } ///< Of Street::gates.
	enum class Lamp : uint8_t { None, Red, Green, COUNT };
	Lamp LampOf(uint32_t node, Way from) const; ///< None: no lights at this crossing.
	int JamOf(Way way) const { auto p = this->pace.find(way); return p == this->pace.end() ? 0 : p->second / 20; } ///< Seconds that vehicles lose here, for the picture of the traffic.
	Facts FactsOf(uint8_t company, int32_t day) const;
	int64_t ValueOf(const RoadVehicle &vehicle) const;

	uint64_t Digest() const;
	std::vector<uint32_t> Standing() const; ///< Everybody on each lane and turn, the first one in front. It isn't saved, so a loaded game must find the same.
	std::shared_ptr<const Traffic> Copy() const; ///< Only what is saved: for writing it, not for driving on.
	std::vector<uint8_t> Save() const;
	bool Restore(const std::vector<uint8_t> &bytes, NetworkPtr net);
	bool Loaded(NetworkPtr net);           ///< After reading Fields. False: the numbers do not fit together.
	/** A change of the stations that it has not looked at yet. Saved beside it, so that a copy goes on in the same way. */
	bool Waits(const LayoutPtr &now) const { return this->seen && this->seen != now; }
	void Knows(LayoutPtr now, bool waits);  ///< After Loaded.
	/** What a crossing remembers. */
	struct Junction {
		int32_t busy = 0;                  ///< Ticks that vehicles have waited here lately.
		bool lights = false;               ///< By itself, because it is busy.
		uint8_t phase = 0;                 ///< The arm that may go now, and those opposite.
		int64_t since = 0;
		template <class S, class A> static void Fields(S &s, A &a) { a(s.busy, s.lights, s.phase, s.since); }
	};
	template <class S, class A> static void Fields(S &s, A &a) { a(s.vehicles, s.cars, s.lists, s.groups, s.swaps, s.habits, s.random.state, s.streets_saved, s.cars_percent, s.most_vehicles, s.next, s.next_car, s.year, s.model_year, s.wrecks, s.pace, s.junctions); a.Since(2, s.offers); }

private:
	StreetsPtr streets_saved = std::make_shared<const Streets>(); ///< The same as in lanes.
	LanesPtr lanes;
	uint32_t next_car = 1;
	int32_t year = 0, model_year = 0;
	std::map<Way, int32_t> pace;           ///< Ticks that vehicles lose on a road.
	std::map<uint32_t, Junction> junctions; ///< Only those that are busy.
	/* These follow from the vehicles. */
	std::vector<std::vector<Mover *>> queues; ///< Everybody on a lane or turn, the first one in front.
	std::vector<int> used;                 ///< Those that had somebody since they were emptied.
	bool used_all = false;                 ///< Too many to write down.
	std::map<std::pair<uint32_t, uint32_t>, bool> closed; ///< Level crossings that are closed now.
	std::map<Lane, std::vector<std::pair<uint32_t, Borrowed>>, bool (*)(const Lane &, const Lane &)> borrowed{[](const Lane &a, const Lane &b) { return a.edge != b.edge ? a.edge < b.edge : a.forward != b.forward ? a.forward < b.forward : a.index < b.index; }};
	LayoutPtr seen;
	mutable int64_t searches = 0;          ///< To see who has looked for a way.
	std::vector<std::pair<uint32_t, uint32_t>> passed; ///< Who has left which toll road in this step.
	std::map<uint32_t, uint32_t> gate_of;  ///< Who drives in or out of each depot.

	struct Goal { RoadVehicle::Aim aim = RoadVehicle::Aim::None; uint32_t id = 0; Way way; double s = 0; double extra = 0; };
	struct Found { bool found = false; Goal goal; std::deque<Way> route; double cost = 0; };

	/* traffic.cpp: queues and places */
	void Reset();                          ///< Empty queues for the present lanes.
	int QueueOf(const Lane &lane) const { return this->lanes->LaneBase(lane.edge) + (lane.forward ? this->lanes->LanesOf({lane.edge, false}) : 0) + lane.index; }
	void Bind(Strip &strip) const;
	void Enter(Mover &mover, int queue, double at);
	void Leave(Mover &mover, int queue);
	void Register(Mover &mover);           ///< On all its strips, and what it has borrowed.
	void Unregister(Mover &mover);
	void Thin(const std::vector<Mover *> &moved);
	double PlaceIn(const Mover &mover, int queue) const; ///< Its front, along that strip.
	Mover *Get(uint32_t key, bool);
	/** The next one in front of a place on a lane, and the first behind it. */
	Mover *Before(int queue, double at, const Mover *not_me) const;
	Mover *Behind(int queue, double at, const Mover *not_me) const;
	bool MayJoin(const Mover &mover, const Lane &lane, double at) const; ///< Room between the others for its body with its front there.
	bool LetIn(Mover &mover, const Lane &lane, double at, int64_t tick); ///< Whether it may join. After some time the next one behind that place stops for it.
	bool Borrow(Mover &mover, const Lane &lane, double from, double to);
	const RoadVehicle *Chased(const Mover &cart) const;
	bool Meets(const Lane &lane, double at) const;
	bool Free(const Lane &lane, double from, double to, double seconds) const;
	bool Sees(const Lane &lane, double from, double to) const;
	bool Across(Mover &tram, double run);  ///< Has all lanes for itself while it goes over to the other side of the road, with up to `run` metres behind it.
	void GiveBack(Mover &mover);
	/* Driving */
	void Ask(int64_t tick);                ///< Who may cross where.
	bool Grant(Mover &mover, bool force, bool &conflict, uint16_t &turn);
	bool Circle(const Mover &m);
	bool RingFree(Mover &mover, Way from, Way to) const;
	bool Choose(Mover &mover, uint16_t &turn);
	void Drive(Mover &mover, double stop_at, bool halt, int64_t tick);
	double Allowed(Mover &mover, double stop_at, double &rest) const;
	void ChangeLane(Mover &mover, double stop_at);
	void Overtake(Mover &mover, double leader_gap, const Mover &leader);
	void Passing(Mover &mover);
	Strip HouseWay(const struct CoachYard &yard, const Place &place, bool out) const;
	void Trim(Mover &mover, int64_t tick);
	void Tolls(Scene &scene);
	bool MayUse(const Mover &mover, uint32_t edge) const;
	const RoadVehicle *Company(const Mover &mover) const;
	void Gates(Scene &scene, const Trains &trains);
	void Struck(Mover &mover, Vec3 p, Scene &scene);
	void StepCars(Scene &scene);
	void Lights(int64_t tick);
	/* trips.cpp */
	std::vector<Goal> GoalsOf(const RoadVehicle &vehicle, const Scene &scene) const;
	Found Find(const RoadVehicle &vehicle, Way from, double s, const std::vector<Goal> &goals, bool around = false) const;
	bool Seek(RoadVehicle &vehicle, Scene &scene); ///< Looks for its goal and the way there.
	bool DriveOut(RoadVehicle &vehicle, Scene &scene);
	void Move(RoadVehicle &vehicle, Scene &scene);
	void Arrive(RoadVehicle &vehicle, Scene &scene);
	void AtStop(RoadVehicle &vehicle, Scene &scene);
	void Inside(RoadVehicle &vehicle, uint32_t yard, Scene &scene);
	const Mover *InWay(const RoadVehicle &tram) const; ///< It is Turning, and cannot.
	bool AtGate(const Mover &mover) const;
	const Mover *Ahead(const Mover &mover) const; ///< Who must go on before this one can.
	const RoadVehicle *Keeper(const RoadVehicle &vehicle) const; ///< Who stands in the road until it is full, before one that wants to go on to another place. Null when one between them is held up too: that one says it.
	bool Jammed(const Mover &mover) const; ///< It waits for somebody who waits for it, or it can't go on although nobody is in its way.
	void Tow(RoadVehicle &vehicle, Scene &scene);
	/* bays.cpp */
	/** A yard now: the bays that are taken, and the tails that others must stay behind. All ways in share their first part, and all ways out their last one. */
	struct Court {
		std::set<uint32_t> bays;
		double in = 1e9;                   ///< Metres from the start of the way in to the last tail that is not in its bay yet.
		double out = -1e9;                 ///< Metres from the last tail to the edge of the road. Below 0: beyond it.
		bool joins = false, crosses = false; ///< Somebody drives from there on to the road. Crosses: to the other lane.
	};
	double BendOf(const Mover &m) const;
	bool Crosses(const Mover &m) const;
	Court CourtOf(uint32_t slab, const Mover *not_me, double ahead_of) const; ///< @param ahead_of Only those in front of this place on the way in, or on the way out. Below -1e8: all.
	Strip BayStrip(const Berth &bay, const Layout &layout, BayPart part, Way way) const; ///< @param way The lane from which it comes, or to which it goes.
	bool IntoBay(RoadVehicle &vehicle, const Berth &any, Scene &scene); ///< From the lane, when a bay is free.
	void InBay(RoadVehicle &vehicle, Scene &scene); ///< One step in the yard.
	void LeaveYards(Scene &scene);
	void Watch(Scene &scene);
	void Day(RoadVehicle &vehicle, Scene &scene);
	void Fit(RoadVehicle &vehicle, Scene &scene);
	void Refresh(RoadVehicle &vehicle) const;
	std::string Replace(RoadVehicle &vehicle, Scene &scene, bool now = false); ///< By a rule or because of age. Now: the player wants it, and it gives why not.
	std::string Renew(Unit &unit, Scene &scene) override { return this->Replace(static_cast<RoadVehicle &>(unit), scene, true); }
	bool ChangeFor(RoadVehicle &vehicle, Cargo kind, Scene &scene, Answer &answer, bool stop = false);
	void Remove(uint32_t vehicle, Scene &scene);
	bool Healthy() const;
	Strip Driveway(const Yard &yard, const Lane &lane, bool out) const;
	std::vector<Vec3> DrivewayLine(const Strip &strip) const;
	Answer Buy(uint8_t company, uint32_t yard, uint16_t model, Cargo kind, Scene &scene);
	template <class T> Answer Run(uint8_t company, const T &command, Scene &scene);
	/* For Dispatch. */
	void Each(const SafeFunction<void(Unit &)> &visit) override { for (auto &[id, v] : this->vehicles) visit(v); }
	Unit *Get(uint32_t id) override { auto v = this->vehicles.find(id); return v == this->vehicles.end() ? nullptr : &v->second; }
	const char *Word() const override { return "vehicle"; }
	Mark MarkOf(OrderKind kind, uint32_t id) const override;
	bool Stops(StopKind kind, const OrderList &list) const override;
	std::string NoStop(const std::string &station) const override { return station + " has no stop for this vehicle."; }
	Vec3 PlaceOf(const Unit &unit) const override { return this->HeadOf(static_cast<const RoadVehicle &>(unit)); }
	int32_t BuiltOf(const Unit &unit) const override { return static_cast<const RoadVehicle &>(unit).built; }
	uint64_t CanCarry(const Unit &unit) const override { return KindsFor(static_cast<const RoadVehicle &>(unit).Model()); }
	int32_t LifeOf(const Unit &unit) const override { return static_cast<const RoadVehicle &>(unit).Model().life; }
	bool Stale(const Unit &unit, const Economy &economy) const override { const RoadVehicle &v = static_cast<const RoadVehicle &>(unit); return this->Renews(v, v.model, v.built, v.Model().life, economy); }
	int32_t BestOf(const Unit &unit, int32_t year, int32_t day) const override;
	std::string NotReady(const Unit &) const override { return ""; }
	void Forget(Unit &unit) override;
	void Restart(Unit &unit) override { static_cast<RoadVehicle &>(unit).searched = -100000; }
	Answer ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) override;
	std::string BadSwap(uint16_t from, uint16_t to) const override;
	size_t Wares() const override { return RoadModels().size(); }
	Ware WareOf(size_t model) const override { const auto &m = RoadModels()[model]; return {m.name, m.tram ? "tram" : m.load == Cargo::People ? "bus" : m.load == Cargo::Mail ? "mail van" : "truck", m.about, m.from, m.until, m.climates, true}; }
	int32_t FirstWare() const override { return 1000; }
};

} // namespace rv
