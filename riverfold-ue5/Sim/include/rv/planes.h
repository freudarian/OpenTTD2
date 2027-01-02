// Riverfold: aircraft of companies: what can be bought, how they fly, circle, land, and roll to their stands.
// A part of the world. See Docs/aircraft.md.
//
// On the ground an aircraft follows the lanes of an airport (airfield.h) and takes each piece before it comes there. In the air it
// follows a Path of straight lines and circles, and a height that follows the land. Before it may land, a stand, a gap behind the one
// before it and room on the lanes must be there. Until then it circles beside the airport, each at its own height.
#pragma once
#include "rv/airfield.h"
#include "rv/dispatch.h"
#include "rv/path.h"
#include "rv/safe.h"
#include <set>

namespace rv {

/* ---------------------------------------------------------------- Models */

/** New ones only at the end, because saved games hold their numbers. */
struct PlaneModel {
	const char *name;
	const char *about;       ///< One short sentence for the window.
	const char *type;        ///< "jet"
	uint16_t from, until;    ///< Years in which it is sold.
	uint8_t life;            ///< Years.
	int64_t price, running;  ///< Cents, and cents in a year.
	int32_t kmh;             ///< On paper. See WorldSpeed.
	int32_t range;           ///< Metres.
	int32_t runway;          ///< Metres that it needs. 0: it is a helicopter.
	int32_t length, span, height; ///< Decimetres.
	int32_t reliability;     ///< Thousandths, when it is serviced.
	Cargo load;
	int32_t room, mail, speed; ///< Units, bags of mail beside that, and units loaded in a second.
	uint32_t looks;          ///< One bit for each CargoLook that it can be changed for.
	int32_t noise;           ///< Only told to the player: towns count airports.
	uint8_t climates = 7;    ///< One bit for each Climate in which it is sold. The toy world has its own.
	bool Rises() const { return this->runway == 0; }
	bool Takes(Cargo kind) const { return Known(kind) && (kind == this->load || (this->looks >> int(SpecOf(kind).look) & 1)); }
};
const std::vector<PlaneModel> &PlaneModels();
bool OnSale(const PlaneModel &model, int32_t year, int climate = 0);
int32_t AllowedReliability(const PlaneModel &model, int32_t year, int32_t age);
int32_t RoomFor(const PlaneModel &model, Cargo kind);
int ServeTicks(const PlaneModel &model); ///< How long the stairs and trucks take to come to it at a stand, and as long to go.
int32_t WorldSpeed(int32_t kmh, int32_t divide); ///< How fast an aircraft really goes in the world. Setting::AirPace: 1 as on paper.

/* ---------------------------------------------------------------- Aircraft */

struct Plane : Unit {
	uint16_t model = 0;
	int32_t built = 0;                     ///< Day.
	int64_t value = 0;
	Cargo kind = NOTHING;                  ///< What it carries now, beside mail.
	Vec2 p, dir{1, 0};
	double z = 0;                          ///< Height of its wheels.
	/** Pushing: backwards out of a stand. Rolling: on the lanes and runways. Landing: it may land, and is on its way to the runway or the stand. Rising and Sinking: helicopters, straight up and down. */
	enum class Phase : uint8_t { Parked, Pushing, Rolling, Flying, Circling, Landing, Rising, Sinking, Wreck, COUNT } phase = Phase::Parked;
	/* The ground. */
	uint32_t field = 0;                    ///< The airport (a slab) where it is, or where it will land.
	int32_t place = -1;                    ///< Its stand or hangar there, as in FieldPlan::slots. Kept for it from the moment when it may land. On an oil rig 0.
	int32_t from = -1;                     ///< The one that it is leaving.
	std::vector<int32_t> route;            ///< Links.
	int32_t leg = 0, taken = 0;            ///< The link under its middle, and how many of them it may use.
	double on = 0;                         ///< Metres along that link.
	int32_t behind = -1;                   ///< A link that its tail is still in, from before its route.
	int64_t asked = -1;                    ///< Tick since which it waits for a piece of the ground.
	/* The air. */
	uint32_t goal = 0;                     ///< The airport to which it flies.
	Path way;
	double along = 0;                      ///< Metres on it.
	uint32_t over = 0;                     ///< The airport whose runway it still uses, or uses already,
	int32_t strip = 0;                     ///< and which runway.
	int32_t layer = -1, layer_from = -1;   ///< Its place in the pile of circles, in steps of AIR_STEP above the sea, and the one that it is still leaving.
	Vec2 round;                            ///< The middle of its circle.
	int32_t lowest = 0;                    ///< The lowest place there.
	double level = 0;                      ///< Height at which it wants to fly.
	int32_t dodge = 0;                     ///< 1 up, -1 down, because of somebody else,
	double dodge_z = 0;                    ///< to this height,
	int64_t dodge_until = 0;               ///< until this tick.
	int64_t queued = -1;                   ///< Tick since which it wants to land.
	int64_t searched = -100000;
	int32_t limp = 0;                      ///< Ticks that it still flies slowly, with a defect.
	double sink = 0;                       ///< Metres in a second, up above 0.
	bool last_way = false;                 ///< Landing: it has the runway, or is above the stand.
	uint32_t via = 0;                      ///< The point to which it flies first. 0: straight to its goal.
	const PlaneModel &Model() const { return PlaneModels()[this->model]; }
	double Body() const { return this->Model().length / 10.0; }
	double Span() const { return this->Model().span / 10.0; }
	bool Aloft() const { return this->phase >= Phase::Flying && this->phase <= Phase::Sinking; }
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.company, s.name, s.list, s.group, s.holds, s.caller, s.state, s.stopped, s.depot, s.speed, s.travelled, s.order, s.calls_at, s.visited, s.timer, s.before, s.to_depot, s.stay, s.spread, s.trouble, s.trouble_since, s.told);
		a(s.reliability, s.serviced, s.service_days, s.breakdowns, s.running, s.day, s.told_day, s.whole_year, s.earned, s.cost, s.earned_before, s.cost_before, s.arrived, s.left, s.late, s.fill, s.fill_from, s.round_from);
		a(s.model, s.built, s.value, s.p.x, s.p.y, s.dir.x, s.dir.y, s.z, s.phase, s.field, s.place, s.from, s.route, s.leg, s.taken, s.on, s.behind, s.asked);
		a(s.goal, s.way.arcs, s.way.length, s.along, s.over, s.strip, s.layer, s.layer_from, s.round.x, s.round.y, s.lowest, s.level, s.dodge, s.dodge_z, s.dodge_until, s.queued, s.searched, s.limp, s.sink, s.last_way);
		MaybeCargo(a, s.kind);
		a.Since(3, s.via);
		a.Since(14, s.losing);
	}
};

/** An aircraft that has crashed. Its runway stays closed until it is cleared. */
struct AirWreck {
	uint32_t id = 0, plane = 0, field = 0;
	int64_t tick = 0;
	Vec3 p;
	Vec2 dir;
	uint16_t model = 0;
	int32_t strip = 0, dead = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.plane, s.field, s.tick, s.p.x, s.p.y, s.p.z, s.dir.x, s.dir.y, s.model, s.strip, s.dead); }
};

/** A place on the map over which aircraft can fly, for OrderKind::Waypoint. Nothing stands there. Only for the company that made it. */
struct AirPoint {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;
	int32_t x = 0, y = 0;                  ///< Millimetres.
	Vec2 At() const { return {this->x / 1000.0, this->y / 1000.0}; }
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.name, s.x, s.y); }
};

/* ---------------------------------------------------------------- Commands. Airports: BuildStation */

struct BuyPlane { uint32_t field = 0; uint16_t model = 0; Cargo kind = NOTHING; template <class S, class A> static void Fields(S &s, A &a) { a(s.field, s.model); MaybeCargo(a, s.kind); } };
struct SellPlane { uint32_t plane = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.plane); } };
struct CopyPlane { uint32_t plane = 0, field = 0; bool share = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.plane, s.field, s.share); } };
struct RefitPlane { uint32_t plane = 0; Cargo kind = Cargo::Goods; template <class S, class A> static void Fields(S &s, A &a) { a(s.plane, s.kind); } };
struct CloseAirport { uint32_t field = 0; bool closed = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.field, s.closed); } }; ///< For landings. Those on the ground may leave.
struct PutPoint { int32_t x = 0, y = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y); } };   ///< A new point for orders. Its number is the id of the answer. NameMark gives it another name.
struct DropPoint { uint32_t point = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.point); } };
using PlaneCommand = std::variant<BuyPlane, SellPlane, CopyPlane, RefitPlane, CloseAirport, RunTrain, SendToDepot, SkipTo, SetOrders, UseOrders, NameTrain, FillTimes, Spacing, MakeGroup, ChangeGroup, JoinGroup, GroupRun, ReplaceModel, Renewal, ServiceEvery, NameOrders, NameModel, HideModel, AnswerOffer, PutPoint, DropPoint, NameMark, MoveGroup, KeepApart, ResetLate, RenewNow>;

/* ---------------------------------------------------------------- All aircraft */

class Planes : public Dispatch {
public:
	std::map<uint32_t, Plane> planes;
	std::vector<AirWreck> wrecks;
	std::map<uint32_t, uint8_t> closed;           ///< Airports that take nobody now.
	std::map<uint32_t, AirPoint> points;
	Random random;

	explicit Planes(uint64_t seed);

	/** Asked before a change of stations. Empty when it can be done now. */
	std::string Danger(const Layout &next) const;
	bool Waits(const LayoutPtr &now) const { return this->seen && this->seen != now; }
	void Knows(LayoutPtr now, bool waits);  ///< After Loaded.

	Answer Do(uint8_t company, const PlaneCommand &command, Scene &scene);
	void Step(Scene &scene);
	double PitchOf(const Plane &plane) const; ///< Its nose up, in radians.
	void Merged(uint8_t from, uint8_t to) { for (auto &[id, p] : this->points) if (p.company == from) p.company = to; this->ListsMerged(from, to); }
	void Closed(uint8_t company, Scene &scene);

	/* To look at. */
	bool Out(const Plane &plane) const { return plane.state != TrainState::InDepot; } ///< Else it is in a hangar, and not to be seen.
	std::string StatusOf(const Plane &plane, const Scene &scene) const;
	Facts FactsOf(uint8_t company, int32_t day) const;
	int64_t ValueOf(const Plane &plane) const;
	double BankOf(const Plane &plane) const; ///< How far it leans over in a bend, in radians, to the left above 0.
	/** How busy an airport is, and what holds things up. */
	struct Report { bool closed = false; int stands = 0, used = 0, hangars = 0, above = 0, starting = 0, rolling = 0; int32_t runway = 0; std::string text; }; ///< Above: circling. Runway: thousandths of the time in use, lately.
	double Served(const Plane &plane, int64_t tick) const; ///< Stairs and trucks at a stand: 0 away, 1 all there. For the picture.
	Report ReportOf(uint32_t field, const Scene &scene) const;
	/** What makes an order impossible or dangerous for a model: too far, too large, or a short runway. For the buying window and the order list. */
	struct Warning { bool refuse = false; std::string text; };
	std::vector<Warning> WarningsOf(const PlaneModel &model, const std::vector<Order> &orders, const Scene &scene) const;

	uint64_t Digest() const;
	std::vector<uint8_t> Save() const;
	bool Restore(const std::vector<uint8_t> &bytes, const LayoutPtr &layout);
	bool Loaded(const LayoutPtr &layout);  ///< After reading Fields.
	std::shared_ptr<const Planes> Copy() const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.planes, s.wrecks, s.closed, s.lists, s.groups, s.swaps, s.habits, s.random.state, s.next, s.year, s.model_year, s.busy); a.Since(2, s.offers); a.Since(3, s.friends); a.Since(3, s.points); a.Since(4, s.divide); }

private:
	int32_t year = 0, model_year = 0;
	std::map<uint32_t, int32_t> busy;      ///< Of the runways of each airport, in millionths.
	/* These follow from the layout. */
	LayoutPtr seen;
	struct Base { uint32_t slab = 0, station = 0; uint8_t company = 0; std::vector<uint8_t> guests; FieldPtr plan; std::vector<Stand> stands; std::vector<uint32_t> berths; double z = 0; Vec2 middle, stack, pile; Vec2 Round(const Plane &s) const { return s.Model().Rises() ? this->pile : this->stack; } }; ///< Plan is null for the landing of an oil rig. Berths: of each stand. Stack: the middle of the circles, and pile that of helicopters.
	std::map<uint32_t, Base> bases;
	std::map<uint8_t, std::vector<uint8_t>> friends; ///< Who may land where: Stations::guests when the bases were filled in.
	/* In this step. */
	std::map<uint32_t, std::vector<std::vector<uint32_t>>> holds; ///< For each airport, and each of its blocks, who has it.
	std::vector<Plane *> aloft;
	int32_t divide = 3;                    ///< Setting::AirPace when the lines were last told. Saved: a loaded game must not tell them again, because the stations have measured since.

	void Survey(const LayoutPtr &layout);  ///< Fills in the bases.
	void Watch(Scene &scene);
	const Base *BaseOf(uint32_t slab) const { auto b = this->bases.find(slab); return b == this->bases.end() ? nullptr : &b->second; }

	/* planes.cpp: the ground */
	Vec2 RouteAt(const Plane &plane, const FieldPlan &plan, double off) const; ///< So many metres before or behind its middle, along its route.
	std::vector<int> BlocksOf(const Plane &plane, const FieldPlan &plan) const;
	static int RearOf(const FieldPlan &plan, int slot); ///< The lane behind the way into a place, or -1.
	static std::vector<int> PushOf(const FieldPlan &plan, int slot); ///< What it needs to be pushed out of a place.
	std::vector<uint32_t> &HoldsOf(uint32_t field, const FieldPlan &plan, int block);
	void Count();                          ///< Fills in `holds`.
	bool Free(const Plane &plane, const FieldPlan &plan, const std::vector<int> &blocks);
	bool Crowded(const Plane &plane, const FieldPlan &plan, const std::vector<int> &blocks); ///< The circle past the stands would be too full.
	std::vector<int> Wanted(const Plane &plane, const FieldPlan &plan); ///< What it waits for.
	bool Take(Plane &plane, const FieldPlan &plan, const std::vector<int> &blocks, int64_t tick);
	double GoesAway(const Plane &plane, const FieldPlan &plan);
	bool AllPast(const Plane &plane, const FieldPlan &plan, Vec2 place);
	int Queue(uint32_t field) const;
	bool RunwayFree(const Plane &plane, uint32_t field); ///< Nobody is about to land where it wants to start.
	bool SlotFree(const Plane &plane, uint32_t field, int place) const;
	int PlaceFor(const Plane &plane, const Base &base, bool hangar) const; ///< -1: none.
	void Turn(Plane &plane, Vec2 to, double rate) const;
	bool MayRise(const Plane &plane, const Base &base) const;
	void Leave(Plane &plane, Scene &scene); ///< From a stand or a hangar towards the goal of its order.
	void Push(Plane &plane, Scene &scene);
	void Roll(Plane &plane, Scene &scene);
	void Arrive(Plane &plane, Scene &scene);
	void AtStand(Plane &plane, Scene &scene);
	void Inside(Plane &plane, Scene &scene);

	/* flights.cpp: the air */
	uint32_t GoalOf(Plane &plane, const Scene &scene, bool ground, Unit::Trouble &trouble); ///< The airport of its order. 0: none that fits.
	const AirPoint *PointOf(const Plane &plane) const; ///< When its order is to fly over one.
	bool ToHangar(const Plane &plane) const; ///< Its goal is a hangar and not a stand.
	uint32_t HangarFor(const Plane &plane, double *far = nullptr) const;
	bool Suits(const Plane &plane, const Base &base) const;
	void LiftOff(Plane &plane, const Base &base, Scene &scene);
	void HeadFor(Plane &plane, Scene &scene); ///< A new way to its goal, or a circle when it has none.
	void Circle(Plane &plane);
	void Climb(Plane &plane, double to, double steep, Scene &scene);
	int LayerFor(const Plane &plane, int least) const;
	bool LayerTaken(const Plane &plane, int layer) const;
	int LowestLayer(Vec2 middle, double z, Scene &scene) const;
	void StepDown(Scene &scene);
	void Fly(Plane &plane, Scene &scene);
	void Rise(Plane &plane, Scene &scene);
	void Sink(Plane &plane, Scene &scene);
	void Grant(Scene &scene);              ///< Who may land.
	bool Commit(Plane &plane, const Base &base); ///< It takes the runway.
	void TouchDown(Plane &plane, Scene &scene);
	void Again(Plane &plane, Scene &scene); ///< It breaks off its landing.
	void Avoid(int64_t tick);
	bool Meets(const Plane &plane, double z) const; ///< Somebody is too near at that height, or will be soon.
	void Crash(Plane &plane, const Base &base, Scene &scene);
	double Quick(const Plane &plane) const; ///< Metres in a second, at most.
	Path Curve(const Plane &plane, Vec2 to, Vec2 dir, const Base *base) const;
	static double Slow(const Plane &plane); ///< When it lands.
	static double FinalOf(const Plane &plane); ///< Metres of the straight line before the runway.
	static double Bend(const Plane &plane); ///< Radius of its circles.
	double TimeLeft(const Plane &plane, const Path &way, double along) const; ///< Seconds until it touches down.
	static double RunFor(const Plane &plane);    ///< Metres of the runway that it needs after landing, before it can roll out.
	static double StartTime(const Plane &plane, const FieldPlan &plan); ///< Seconds that it needs for a start.

	/* fleets.cpp: what the player does, and age */
	void Refresh(Plane &plane) const;
	void Pace(Scene &scene);
	void Fit(Plane &plane, Scene &scene);
	void Day(Plane &plane, Scene &scene);
	std::string Replace(Plane &vehicle, Scene &scene, bool now = false); ///< By a rule or because of age. Now: the player wants it, and it gives why not.
	std::string Renew(Unit &unit, Scene &scene) override { return this->Replace(static_cast<Plane &>(unit), scene, true); }
	void Remove(uint32_t id, Scene &scene);
	bool ChangeFor(Plane &plane, Cargo kind, Scene &scene, Answer &answer, bool stop = false);
	Answer Buy(uint8_t company, uint32_t field, uint16_t model, Cargo kind, Scene &scene);
	template <class T> Answer Run(uint8_t company, const T &command, Scene &scene);
	bool Healthy(const Layout &layout) const;

	void Each(const SafeFunction<void(Unit &)> &visit) override { for (auto &[id, s] : this->planes) visit(s); }
	Unit *Get(uint32_t id) override { auto s = this->planes.find(id); return s == this->planes.end() ? nullptr : &s->second; }
	const char *Word() const override { return "aircraft"; }
	const char *Shed() const override { return "hangar"; }
	Mark MarkOf(OrderKind kind, uint32_t id) const override;
	bool Stops(StopKind kind, const OrderList &) const override { return kind == StopKind::Air; }
	std::string NoStop(const std::string &station) const override { return station + " has no airport."; }
	Vec3 PlaceOf(const Unit &unit) const override;
	int32_t BuiltOf(const Unit &unit) const override { return static_cast<const Plane &>(unit).built; }
	uint64_t CanCarry(const Unit &unit) const override { return KindsFor(static_cast<const Plane &>(unit).Model()); }
	int32_t LifeOf(const Unit &unit) const override { return static_cast<const Plane &>(unit).Model().life; }
	bool Stale(const Unit &unit, const Economy &economy) const override { const Plane &v = static_cast<const Plane &>(unit); return this->Renews(v, v.model, v.built, v.Model().life, economy); }
	int32_t BestOf(const Unit &unit, int32_t year, int32_t day) const override;
	std::string NotReady(const Unit &) const override { return ""; }
	void Forget(Unit &unit) override;
	void Restart(Unit &unit) override { static_cast<Plane &>(unit).searched = -100000; }
	Answer ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) override;
	std::string BadSwap(uint16_t from, uint16_t to) const override;
	size_t Wares() const override { return PlaneModels().size(); }
	Ware WareOf(size_t model) const override { const auto &m = PlaneModels()[model]; return {m.name, m.type, m.about, m.from, m.until, m.climates, true}; }
	int32_t FirstWare() const override { return 3000; }
	std::string Refuses(const Unit &unit, const std::vector<Order> &orders, const Scene &scene) const override;
	void MoreOdd(const OrderList &list, std::vector<std::string> &out, const Scene &scene) const override;
};

} // namespace rv
