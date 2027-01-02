// Riverfold: ships of companies: what can be bought, and how they sail, moor, wait at anchor and give way.
// A part of the world. See Docs/ships.md.
#pragma once
#include "rv/dispatch.h"
#include "rv/fairway.h"
#include "rv/harbour.h"
#include "rv/safe.h"

namespace rv {

/* ---------------------------------------------------------------- Models */

/** New ones only at the end, because saved games hold their numbers. */
struct ShipModel {
	const char *name;
	const char *about;       ///< One short sentence for the shipyard window.
	const char *type;        ///< "ferry"
	uint16_t from, until;    ///< Years in which it is sold.
	uint8_t life;            ///< Years.
	int64_t price, running;  ///< Cents, and cents in a year.
	int32_t kmh;
	int32_t river;           ///< Per cent of its speed that it keeps in narrow water.
	int32_t length;          ///< Decimetres.
	ShipSize size;
	int32_t reliability;     ///< Thousandths, when it is serviced.
	Cargo load;
	int32_t room, speed;     ///< Units, and units loaded in a second.
	uint32_t looks;          ///< One bit for each CargoLook that it can be changed for.
	uint8_t climates = 7;    ///< One bit for each Climate in which it is sold. The toy world has its own.
	bool Takes(Cargo kind) const { return Known(kind) && (kind == this->load || (this->looks >> int(SpecOf(kind).look) & 1)); }
};
const std::vector<ShipModel> &ShipModels();
bool OnSale(const ShipModel &model, int32_t year, int climate = 0);
int32_t AllowedReliability(const ShipModel &model, int32_t year, int32_t age);
int32_t RoomFor(const ShipModel &model, Cargo kind);

/* ---------------------------------------------------------------- Ships */

struct Ship : Unit {
	uint16_t model = 0;
	int32_t built = 0;                     ///< Day.
	int64_t value = 0;
	Cargo kind = NOTHING;                  ///< What it carries now.
	Vec2 p, dir{1, 0};                     ///< Its middle, and where its bow points.
	enum class Phase : uint8_t { Sailing, Mooring, Moored, Leaving, Anchored, COUNT } phase = Phase::Sailing; ///< Mooring and Leaving: sideways to and from the quay.
	enum class Aim : uint8_t { None, Dock, Point, Yard, Anchor, COUNT } aim = Aim::None;
	uint32_t goal = 0;                     ///< A berth, buoy, station (to pass it) or shipyard.
	std::vector<Vec2> way;                 ///< Its course, with rounded corners.
	double along = 0;                      ///< Metres on it.
	double aside = 0, lean = 0;            ///< Metres beside it to starboard, and where it wants to be.
	double limit = 1000;                   ///< Metres in a second, because of others. Below 0: danger, full astern.
	uint32_t berth = 0;                    ///< Where a piece of the quay is kept for it. 0: none.
	double slot = 0;                       ///< The middle of that piece, along the quay.
	uint32_t behind = 0;                   ///< The same for the quay that it has just left.
	double behind_slot = 0;
	int64_t queued = -1;                   ///< Tick since which it waits for a dock. The first one goes first.
	int64_t searched = -100000;            ///< Tick.
	int64_t waiting = -1;                  ///< Tick since which others are in its way.
	/** A stretch of its way through canals. It keeps to its lane from a little before it until a little after it. */
	struct Narrow { double from = 0, a = 0, b = 0, to = 0; Vec2 door; double fan_a = 0, fan_b = 0; template <class S, class A> static void Fields(S &s, A &ar) { ar(s.from, s.a, s.b, s.to, s.door.x, s.door.y, s.fan_a, s.fan_b); } }; ///< Fan: metres that the lanes go apart outside its ends.
	std::vector<Narrow> narrows;           ///< In order. Metres along its way.
	std::vector<Passage> gates;               ///< Locks and meetings of canals that still come, in order.
	double follow = 1e9;                   ///< Metres along its way where it must stop, because of others in its canal.
	bool called = false;                   ///< It may go into the next canal on its way. Before that it waits at anchor.
	Vec2 door;                             ///< Where it waits to go in,
	int64_t door_since = -1;               ///< since this tick. -1: it doesn't.
	double door_room = 0;                  ///< Metres of canal behind that door, up to where the first gate stops ships.
	bool room = false;                     ///< Nobody is between it and its next gate, and there is a place behind that.
	const ShipModel &Model() const { return ShipModels()[this->model]; }
	double Body() const { return this->Model().length / 10.0; }
	double Beam() const { return this->Model().size.beam / 10.0; }
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.company, s.name, s.list, s.group, s.holds, s.caller, s.state, s.stopped, s.depot, s.speed, s.travelled, s.order, s.calls_at, s.visited, s.timer, s.before, s.to_depot, s.stay, s.spread, s.trouble, s.trouble_since, s.told);
		a(s.reliability, s.serviced, s.service_days, s.breakdowns, s.running, s.day, s.told_day, s.whole_year, s.earned, s.cost, s.earned_before, s.cost_before, s.arrived, s.left, s.late, s.fill, s.fill_from, s.round_from);
		a(s.model, s.built, s.value, s.p.x, s.p.y, s.dir.x, s.dir.y, s.phase, s.aim, s.goal);
		a.Pairs(s.way);
		a(s.along, s.aside, s.lean, s.limit, s.berth, s.slot, s.behind, s.behind_slot, s.queued, s.searched, s.waiting, s.narrows, s.gates, s.follow, s.room, s.called, s.door.x, s.door.y, s.door_since, s.door_room);
		MaybeCargo(a, s.kind);
		a.Since(14, s.losing);
	}
	std::vector<double> marks;             ///< The length of the way up to each of its points. Not saved.
};

/* ---------------------------------------------------------------- Commands. Docks: BuildStation. Shipyards and buoys: HarbourDraft */

struct BuyShip { uint32_t yard = 0; uint16_t model = 0; Cargo kind = NOTHING; template <class S, class A> static void Fields(S &s, A &a) { a(s.yard, s.model); MaybeCargo(a, s.kind); } }; ///< Kind: another cargo than the usual one.
struct SellShip { uint32_t ship = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.ship); } };
struct CopyShip { uint32_t ship = 0, yard = 0; bool share = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.ship, s.yard, s.share); } };
struct RefitShip { uint32_t ship = 0; Cargo kind = Cargo::Coal; template <class S, class A> static void Fields(S &s, A &a) { a(s.ship, s.kind); } };
using ShipCommand = std::variant<BuyShip, SellShip, CopyShip, RefitShip, RunTrain, SendToDepot, SkipTo, SetOrders, UseOrders, NameTrain, FillTimes, Spacing, NameMark, MakeGroup, ChangeGroup, JoinGroup, GroupRun, ReplaceModel, Renewal, ServiceEvery, NameOrders, NameModel, HideModel, AnswerOffer, MoveGroup, KeepApart, ResetLate, RenewNow>;

/** The numbers of the water (Sea::part) from where a ship of this length comes to lie at a dock of this station. Empty: it is too large for all of them. */
std::vector<int> PortsOf(const Sea &sea, const Layout &layout, uint32_t station, double body);
/** Every ship on sale, and whether it can lie at the docks of a station. Of a plan: StationPlan::layout. @param seas Ships of a size that is not in it are left out. */
std::vector<DockShip> ShipsAt(const std::map<ShipSize, SeaPtr> &seas, const Layout &layout, uint32_t station, int32_t year, int climate);
bool Joined(const Sea &sea, const Fairways *canals, const std::vector<int> &from, const std::vector<int> &to); ///< Whether there is a way from any of these to any of those.

/* ---------------------------------------------------------------- All ships */

class Ships : public Dispatch {
public:
	std::map<uint32_t, Ship> ships;
	Random random;
	int32_t most_ships = 1000;             ///< For each company.

	explicit Ships(uint64_t seed);
	HarboursPtr Harbour() const { return this->harbours; } ///< Take a copy of the pointer before using it on another thread.
	ChartPtr Water() const { return this->chart; }
	const FairwaysPtr &Canals() const { return this->canals; } ///< Null: there are none.

	void SetHarbours(HarboursPtr now);     ///< After PlanHarbours, or for undo.
	void SetCanals(const Network &net);    ///< When a canal has changed, before SetWater, and after loading.
	void SetWater(ChartPtr now);           ///< After Chart::Make or Changed, and after loading.
	/** Asked before a change. Empty when it can be done now. */
	std::string Danger(const Layout &next) const;    ///< A ship lies at this dock, or is coming to it.
	std::string Danger(const Harbours &next) const;  ///< Ships are in this shipyard.
	std::string Danger(const Chart &next) const;     ///< A ship would lie on land.
	std::string Danger(const Network &next) const;   ///< A ship is in a canal that goes, or that would be changed there.
	/** Ships that could not reach one of their goals any more: for the preview of a low bridge, or of land in the water. */
	std::vector<std::string> CutOff(const ChartPtr &next, const Layout &layout, const Network *net = nullptr, uint8_t except = 0) const; ///< Ships that would lose a goal. Net: when canals change too. Except: not those of this company.

	Answer Do(uint8_t company, const ShipCommand &command, Scene &scene);
	void Step(Scene &scene);
	void Merged(uint8_t from, uint8_t to);
	void Closed(uint8_t company, Scene &scene);

	/* To look at. */
	bool Afloat(const Ship &ship) const { return ship.state != TrainState::InDepot; } ///< Else it is in a shipyard, and has no place.
	std::string StatusOf(const Ship &ship, const Scene &scene) const;
	Facts FactsOf(uint8_t company, int32_t day) const;
	int64_t ValueOf(const Ship &ship) const;
	const Ship::Narrow *NarrowOf(const Ship &ship) const; ///< The canal where it is now. Null: on open water.
	SeaPtr SeaFor(const ShipSize &size) const; ///< Where such a ship can go. Null without water.
	const Ship *Keeper(const Ship &ship, const Scene &scene) const; ///< Who holds the dock it waits for until a full load, if somebody does.
	std::string NoPort(const Ship &ship, const std::vector<Order> &orders, const Scene &scene, bool way) const; ///< Why it can never lie at one of these docks. Way: or never come from one to the next.
	bool HasSea(const ShipSize &size) const { return !this->chart || this->seas.contains(size); } ///< Whether SeaFor is quick.
	const Sea *SeaOf(const ShipSize &size) const { return this->SeaFor(size).get(); }

	uint64_t Digest() const;
	std::vector<uint8_t> Save() const;
	bool Restore(const std::vector<uint8_t> &bytes, ChartPtr chart);
	bool Loaded(ChartPtr chart, const Network *net = nullptr);           ///< After reading Fields. False: the numbers do not fit together.
	/** A change of the stations that it has not looked at yet. Saved beside it, so that a copy goes on in the same way. */
	bool Waits(const LayoutPtr &now) const { return this->seen && this->seen != now; }
	void Knows(LayoutPtr now, bool waits) { this->seen = waits ? std::make_shared<const Layout>() : std::move(now); } ///< After Loaded.
	std::shared_ptr<const Ships> Copy() const; ///< Only what is saved, for another thread.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.ships, s.lists, s.groups, s.swaps, s.habits, s.random.state, s.harbours, s.most_ships, s.next, s.year, s.model_year); a.Since(2, s.offers); }

private:
	HarboursPtr harbours = std::make_shared<const Harbours>();
	int32_t year = 0, model_year = 0;
	/* These follow from the land. */
	ChartPtr chart;
	FairwaysPtr canals;                    ///< Null: there are none.
	mutable std::map<ShipSize, SeaPtr> seas;
	struct Trip { ShipSize size; int from, to; auto operator<=>(const Trip &) const = default; };
	std::map<Trip, SeaWay> known;          ///< Ways that were found before: ships go up and down the same ones.
	LayoutPtr seen;
	std::vector<Ship *> afloat;            ///< In this step.
	int searches = 0;                      ///< In this step: one new way at most, because each may take some time.

	/* ships.cpp: sailing */
	std::vector<Vec2> Rounded(const Ship &ship, const std::vector<Vec2> &points) const;
	void SetWay(Ship &ship, const std::vector<Leg> &legs);
	void Detour(Ship &ship, const std::vector<Vec2> &head, double from); ///< Other water first, and then its old way from there.
	Vec2 PointOf(const Ship &ship, double along, Vec2 *dir = nullptr) const;
	enum class Found : uint8_t { No, Yes, Later };
	Found GoTo(Ship &ship, Vec2 to, Ship::Aim aim, uint32_t goal); ///< Later: too much work for this step.
	void Look(Ship &ship, int64_t tick);
	bool Clash(const Ship &ship, double aside, double speed, bool stopping, double within) const;
	bool Clear(const Ship &ship, double aside) const;
	bool Around(Ship &ship);
	void Move(Ship &ship, Scene &scene);
	bool Sail(Ship &ship, Scene &scene);   ///< True: it has come to the end of its way.
	void Turn(Ship &ship, Vec2 to, double most) const;
	/* narrows.cpp: canals and locks */
	double LaneAt(const Ship &ship, double along) const;
	Vec2 LanePoint(const Ship &ship, double along) const;
	double AheadOf(const Ship &ship, const Ship &other, double *off, Vec2 *dir) const;
	void LookAhead(Ship &ship, int64_t tick);
	bool SameDoor(const Ship &ship, const Ship &other, double &mine, double &theirs) const; ///< Both are on their way into the same end of a canal. And how far they still have to go.
	/** Metres that it may go on, because of bridges that open. It asks for them. @param site Only looks: the one where it waits. */
	double Leaves(const Ship &ship, const Scene &scene, bool ask) const;
	double Queue(const Ship &ship) const;  ///< Metres along its way where it must wait behind others for that.
	void Fan(Ship &ship) const;
	bool DoorFree(const Ship &ship) const;
	bool AtDoor(Ship &ship, Scene &scene); ///< Asks to go into the next canal. False: it goes to anchor.
	bool RoomBehind(const Ship &ship, size_t gate) const;
	double Gates(Ship &ship, Scene &scene); ///< Metres that its middle may go on, because of locks.
	void SailNarrow(Ship &ship, Scene &scene);
	bool Still(const Ship &ship) const;    ///< Whether its canals are still there.
	/* Docks */
	bool Fits(const Ship &ship, const Berth &dock) const;
	double FreeSlot(const Ship &ship, const Berth &dock) const; ///< The middle of it, or -1.
	bool TakeSlot(Ship &ship, Scene &scene); ///< At the best dock of the station of its order, when nobody came earlier.
	bool Beside(const Ship &ship) const;
	int Crowd(const Ship &ship, const Layout &layout) const;
	void GoAnchor(Ship &ship, Vec2 near, Scene &scene, bool ahead = false); ///< Ahead: beside its way, not back.
	void Drop(Ship &ship) const { ship.way.clear(); ship.marks.clear(); ship.narrows.clear(); ship.gates.clear(); }
	void Release(Ship &ship) { ship.berth = 0; ship.slot = 0; ship.queued = -1; }
	bool Seek(Ship &ship, Scene &scene);
	void Arrive(Ship &ship, Scene &scene);
	void AtDock(Ship &ship, Scene &scene);
	void Inside(Ship &ship, uint32_t yard, Scene &scene);
	void LeaveYards(Scene &scene);
	uint32_t YardFor(const Ship &ship, Vec2 from, double *far = nullptr) const;
	void Watch(Scene &scene);

	/* voyages.cpp: what the player does, and age */
	void Refresh(Ship &ship) const;
	void Fit(Ship &ship, Scene &scene);
	void Day(Ship &ship, Scene &scene);
	std::string Replace(Ship &vehicle, Scene &scene, bool now = false); ///< By a rule or because of age. Now: the player wants it, and it gives why not.
	std::string Renew(Unit &unit, Scene &scene) override { return this->Replace(static_cast<Ship &>(unit), scene, true); }
	void Remove(uint32_t id, Scene &scene);
	bool ChangeFor(Ship &ship, Cargo kind, Scene &scene, Answer &answer, bool stop = false);
	void PlaceHolds(Ship &ship, const Scene &scene) const;
	Answer Buy(uint8_t company, uint32_t yard, uint16_t model, Cargo kind, Scene &scene);
	template <class T> Answer Run(uint8_t company, const T &command, Scene &scene);
	bool Healthy() const;

	void Each(const SafeFunction<void(Unit &)> &visit) override { for (auto &[id, s] : this->ships) visit(s); }
	Unit *Get(uint32_t id) override { auto s = this->ships.find(id); return s == this->ships.end() ? nullptr : &s->second; }
	const char *Word() const override { return "ship"; }
	const char *Shed() const override { return "shipyard"; }
	Mark MarkOf(OrderKind kind, uint32_t id) const override;
	bool Stops(StopKind kind, const OrderList &) const override { return kind == StopKind::Dock; }
	std::string NoStop(const std::string &station) const override { return station + " has no dock."; }
	Vec3 PlaceOf(const Unit &unit) const override;
	int32_t BuiltOf(const Unit &unit) const override { return static_cast<const Ship &>(unit).built; }
	uint64_t CanCarry(const Unit &unit) const override { return KindsFor(static_cast<const Ship &>(unit).Model()); }
	int32_t LifeOf(const Unit &unit) const override { return static_cast<const Ship &>(unit).Model().life; }
	bool Stale(const Unit &unit, const Economy &economy) const override { const Ship &v = static_cast<const Ship &>(unit); return this->Renews(v, v.model, v.built, v.Model().life, economy); }
	int32_t BestOf(const Unit &unit, int32_t year, int32_t day) const override;
	std::string NotReady(const Unit &) const override { return ""; }
	std::string Refuses(const Unit &unit, const std::vector<Order> &orders, const Scene &scene) const override;
	void Forget(Unit &unit) override;
	void Restart(Unit &unit) override { static_cast<Ship &>(unit).searched = -100000; }
	Answer ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) override;
	std::string BadSwap(uint16_t from, uint16_t to) const override;
	size_t Wares() const override { return ShipModels().size(); }
	Ware WareOf(size_t model) const override { const auto &m = ShipModels()[model]; return {m.name, m.type, m.about, m.from, m.until, m.climates, true}; }
	int32_t FirstWare() const override { return 2000; }
};

} // namespace rv
