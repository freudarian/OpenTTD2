// Riverfold: the inspector for makers. It shows what the rules keep, with their own names and numbers, so that somebody can compare it with an add-on or a report.
#include "garage.h"
#include "firm.h"
#include "rvui/makers.h"
#include "rvui/pace.h"
#include "rv/addon.h"
#include "rv/airfield.h"
#include "rv/property.h"
#include "rv/survey.h"
#include "rv/walls.h"
#include "rv/woods.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace rvui {

using namespace rv;

bool Makers(const Ask &ask) { return ask.taste && ask.taste->makers; }

static int32_t Small(double metres) { return int32_t(std::lround(std::clamp(metres, -2000000.0, 2000000.0) * 1000)); }
static Vec2 SpotOf(const Ask &ask) { return {ask.Filter(0) / 1000.0, ask.Filter(1) / 1000.0}; }
Ask InspectOf(const Ask &from, Sort sort, uint32_t id, uint32_t other, Vec2 p)
{
	Ask a = Open(from, Window::Inspect, id);
	a.kind = uint8_t(sort); a.other = other;
	if (p.x || p.y) a.filter = {Small(p.x), Small(p.y)};
	return a;
}
Ask InspectAt(const Ask &from, Vec2 p)
{
	Ask a = Open(from, Window::Inspect);
	a.filter = {Small(p.x), Small(p.y), 1};
	return a;
}
static Kind KindOf(Sort s) { return s == Sort::Train || s == Sort::Wagon ? Kind::Train : s == Sort::Road ? Kind::Road : s == Sort::Ship ? Kind::Ship : s == Sort::Plane ? Kind::Plane : Kind::All; }
static Sort SortOf(Kind k) { return k == Kind::Train ? Sort::Train : k == Kind::Road ? Sort::Road : k == Kind::Ship ? Sort::Ship : k == Kind::Plane ? Sort::Plane : Sort::Nothing; }

/* ---------------------------------------------------------------- What lies there */

static double Apart(Vec2 p, Vec2 a, Vec2 b)
{
	const Vec2 along = b - a;
	const double l = along.x * along.x + along.y * along.y;
	const double t = l > 0 ? std::clamp(((p.x - a.x) * along.x + (p.y - a.y) * along.y) / l, 0.0, 1.0) : 0;
	return (p - (a + along * t)).Length();
}

Ask Under(const World &w, const Ask &from, Vec2 p, bool passing)
{
	Ask best = InspectOf(from, Sort::Land, 0, 0, p);
	double near = 1e9;
	/* The nearest one whose side is at most a metre and a half away. */
	auto take = [&](double apart, double half, Sort sort, uint32_t id, uint32_t other = 0) { if (apart <= half + 1.5 && apart < near) { near = apart; best = InspectOf(from, sort, id, other); } };
	if (passing) {
		for (auto &[id, t] : w.Rail()->trains) {
			if (!t.Moves() || (w.Rail()->HeadOf(t).XY() - p).Length() > t.made.length + 60) continue;
			Vec3 a, b;
			for (size_t i = 0; i < t.cars.size(); i++) if (w.Rail()->Pose(t, int(i), 0, a, b)) {
				const Vec2 more = (a.XY() - b.XY()) * 0.2; // The pivots stand some metres from the ends.
				take(Apart(p, a.XY() + more, b.XY() - more), 1.5, i ? Sort::Wagon : Sort::Train, id, i ? t.cars[i].id : 0);
			}
		}
		for (auto &[id, v] : w.Roads()->vehicles) {
			Vec3 a, b;
			if (w.Roads()->Point(v, 0, a) && (a.XY() - p).Length() < v.body + 10 && w.Roads()->Point(v, v.body, b)) take(Apart(p, a.XY(), b.XY()), 1.3, Sort::Road, id);
		}
		for (auto &[id, s] : w.Fleet()->ships) if (s.state != TrainState::InDepot && (s.p - p).Length() < s.Body()) take(Apart(p, s.p + s.dir * (s.Body() / 2), s.p - s.dir * (s.Body() / 2)), s.Beam() / 2, Sort::Ship, id);
		for (auto &[id, a] : w.Air()->planes) if (a.state != TrainState::InDepot && !a.Aloft()) take((a.p - p).Length(), a.Body() / 2, Sort::Plane, id);
		if (near < 1e9) return best;
	}
	const NetworkPtr net = w.Net();
	const RailsPtr rails = w.Rail()->Plan();
	const StreetsPtr streets = w.Roads()->Plan();
	/* Small things beside or on a line. */
	auto on = [&](uint32_t edge, double s, double reach, Sort sort, uint32_t id) { if (const Edge *e = net->GetEdge(edge)) if (const double d = (e->path.At(s) - p).Length(); d <= reach && d < near) { near = d; best = InspectOf(from, sort, id); } };
	for (auto &[id, s] : rails->signals) on(s.edge, s.s, 4.5, Sort::Signal, id);
	for (auto &[id, s] : rails->waypoints) on(s.edge, s.s, 5, Sort::Waypoint, id);
	for (auto &[id, s] : streets->points) on(s.edge, s.s, 5, Sort::RoadPoint, id);
	if (near < 1e9) return best;

	const auto around = w.Around(from.company);
	const Target t = FindTarget(*net, *w.Houses(), p, around.get());
	const Layout &layout = *w.Stops()->Plan();
	if (t.building) if (const BuildingPtr b = w.Cities()->buildings.Find(t.building, p)) return InspectOf(from, Sort::House, b->id, 0, b->p.XY());
	if (t.platform) return InspectOf(from, layout.slabs.contains(t.platform) ? Sort::Slab : Sort::Berth, t.platform);
	for (const SitePtr &s : *w.Money()->Sites()) if (s->Distance(p) < 0.5) return InspectOf(from, Sort::Industry, s->id);
	if (t.depot) return InspectOf(from, Sort::Depot, t.depot);
	if (t.yard) return InspectOf(from, Sort::Yard, t.yard);
	if (t.harbour) return InspectOf(from, w.Fleet()->Harbour()->yards.contains(t.harbour) ? Sort::Shipyard : Sort::Buoy, t.harbour);
	if (t.wall) return InspectOf(from, Sort::Wall, t.wall);
	if (t.edge) return InspectOf(from, Sort::Line, t.edge, 0, p);
	if (const Landmark *m = MarkAt(w.Map().get(), around->lands.get(), p, 0)) return InspectOf(from, Sort::Object, m->id, 0, m->p);
	return best;
}

std::optional<Ask> InspectorOf(const World &w, const Ask &a)
{
	const Kind kind = Kind(a.kind);
	if (a.window == Window::Here) return Under(w, a, SpotOf(a), false);
	if (!a.about) return {};
	auto of = [&](Sort s) { return s == Sort::Nothing ? std::optional<Ask>() : InspectOf(a, s, a.about); };
	switch (a.window) {
		case Window::Vehicle: return of(SortOf(kind));
		case Window::Shed: return of(kind == Kind::Train ? Sort::Depot : kind == Kind::Road ? Sort::Yard : kind == Kind::Ship ? Sort::Shipyard : kind == Kind::Plane ? Sort::Slab : Sort::Nothing);
		case Window::Waypoint: return of(kind == Kind::Train ? Sort::Waypoint : kind == Kind::Road ? Sort::RoadPoint : kind == Kind::Ship ? Sort::Buoy : kind == Kind::Plane ? Sort::AirPoint : Sort::Nothing);
		case Window::Station: return of(Sort::Station);
		case Window::Industry: return of(Sort::Industry);
		case Window::Town: return of(Sort::Town);
		case Window::Company: return of(Sort::Company);
		case Window::Building: return InspectOf(a, Sort::House, a.about, 0, SpotOf(a));
		default: return {};
	}
}

/* ---------------------------------------------------------------- Names and values */

namespace {

const char *const SORTS[] = {"Nothing", "Land", "Train", "Wagon", "Road vehicle", "Ship", "Aircraft", "Station", "Stop", "Part of a station", "Line", "Signal", "Train depot", "Waypoint", "Road depot", "Road waypoint",
	"Shipyard", "Buoy", "Point for aircraft", "Industry", "House", "Town", "Object", "Wall", "Company"};
const char *const PICTURES[] = {"Search", "Heights", "Train", "Wagon", "Bus", "Ship", "Aircraft", "Station", "Station", "Station", "Track", "Signal", "Depot", "Waypoint", "DepotRoad", "WaypointRoad",
	"Shipyard", "Buoy", "WaypointAir", "Industries", "House", "Towns", "Place", "Wall", "Companies"};
static_assert(std::size(SORTS) == size_t(Sort::COUNT) && std::size(PICTURES) == size_t(Sort::COUNT));

template <class E, size_t N> const char *WordOf(const char *const (&words)[N], E value) { static_assert(N == size_t(E::COUNT)); return size_t(value) < N ? words[size_t(value)] : "Unknown"; }

/** Rows of names and values. */
struct List {
	Part part;
	explicit List(std::string title = {}) { this->part.kind = Part::Kind::Facts; this->part.title = std::move(title); }
	void Put(const char *name, Cell value) { this->part.rows.push_back(rvui::Fact(name, std::move(value))); }
	void Text(const char *name, const std::string &value, Tone tone = Tone::Normal) { this->Put(name, Say(value.empty() ? "None" : value, value.empty() ? Tone::Dim : tone)); }
	void Whole(const char *name, int64_t value) { this->Put(name, Number(double(value), Measure::Count)); }
	void Much(const char *name, double value, Measure measure) { this->Put(name, Number(value, measure)); }
	void Yes(const char *name, bool value) { this->Put(name, Say(value ? "Yes" : "No", value ? Tone::Normal : Tone::Dim)); }
	void Day(const char *name, int32_t day) { this->Put(name, Say(Date(day))); }
	void Ago(const char *name, int64_t ticks) { this->Put(name, Say(ticks < 0 ? "Never" : Clock(ticks))); }
};
std::string Tenth(double value) { const int64_t t = std::llround(value * 10); return std::string(t < 0 ? "-" : "") + std::to_string(std::abs(t) / 10) + "." + std::to_string(std::abs(t) % 10); }
std::string Spot(Vec2 p) { return Tenth(p.x) + ", " + Tenth(p.y); }
std::string Degrees(double turn) { const int d = int(std::lround(turn * 180 / 3.14159265358979)) % 360; return std::to_string(d < 0 ? d + 360 : d) + "°"; }
std::string Degrees(Vec2 way) { return Degrees(std::atan2(way.y, way.x)); }

/** The window that is being made. */
struct Making {
	const World &w;
	const Ask &ask;
	Sheet s;
	List what, now{"State"};
	std::vector<Button> links;
	std::vector<Part> more;
	std::optional<Vec2> p;
	uint32_t follow = 0;
	uint8_t owner = 0;
	bool owned = false;                    ///< Say whose it is, also when it is nobody's.

	Making(const World &w, const Ask &ask) : w(w), ask(ask) {}
	Sort Is() const { return Sort(this->ask.kind); }
	void Named(const std::string &name) { this->what.Text("Name", name); if (!name.empty()) this->s.title = name; }
	void At(Vec2 at) { this->p = at; this->now.Text("Place", Spot(at)); }
	void At(Vec3 at) { this->At(at.XY()); this->now.Text("Height", Tenth(at.z) + " m"); }
	void Own(uint8_t company) { this->owner = company; this->owned = true; }
	/** Where the kind of thing comes from. */
	void From(Good good, size_t number, const std::string &name)
	{
		this->what.Text(good == Good::House || good == Good::Industry || good == Good::Object ? "Kind of thing" : "Model", name);
		const auto &all = Goods().from[size_t(good)];
		if (number >= all.size()) return;
		const Origin &o = all[number];
		this->what.Text("Its key", o.key);
		const AddOn *a = o.addon >= 0 && size_t(o.addon) < Goods().addons.size() ? &Goods().addons[size_t(o.addon)] : nullptr;
		this->what.Text("Comes from", a ? a->name + " (" + a->key + " " + std::to_string(a->version) + ")" : "Riverfold itself");
	}
	void Link(int32_t id, const char *icon, std::string text, const char *tip, Ask to) { this->links.push_back(Press(id, icon, std::move(text), tip, Go(std::move(to)))); }
	Ask To(Sort sort, uint32_t id, uint32_t other = 0, Vec2 at = {}) const { return InspectOf(this->ask, sort, id, other, at); }
	/** A list of things that can be clicked. */
	void Things(const char *title, std::vector<std::pair<std::string, Ask>> all)
	{
		static constexpr size_t MOST = 40;
		if (all.empty()) return;
		Part part;
		part.title = title;
		for (size_t i = 0; i < all.size() && i < MOST; i++) { Row r = Sentence(all[i].first); r.key = i + 1; r.act = Go(all[i].second); part.rows.push_back(std::move(r)); }
		if (all.size() > MOST) part.rows.push_back(Sentence("And " + Count(int64_t(all.size() - MOST)) + " more.", Tone::Dim));
		this->more.push_back(std::move(part));
	}
	void Town(uint32_t id) { if (auto t = this->w.Cities()->list.find(id); t != this->w.Cities()->list.end()) this->Link(21, "Towns", t->second.name, "The town that it belongs to", this->To(Sort::Town, id)); }
	void TownNear(Vec2 at) { if (const TownData *t = this->w.Cities()->At(at, 300)) this->Town(t->id); }
	void Of(uint32_t station) { if (auto t = this->w.Stops()->all.find(station); t != this->w.Stops()->all.end()) this->Link(22, "Station", t->second.name, "The station that it belongs to", this->To(Sort::Station, station)); }
	void OnLine(uint32_t edge, double s)
	{
		this->now.Whole("On line", edge); this->now.Text("Along it", Tenth(s) + " m");
		if (const Edge *e = this->w.Net()->GetEdge(edge)) { this->At(e->At(s)); this->Link(23, "Track", "Its line", "The piece of road, track or canal that it is on", this->To(Sort::Line, edge, 0, e->path.At(s))); }
	}
	void Inside(Kind kind, uint32_t shed)
	{
		std::vector<std::pair<std::string, Ask>> in;
		Each(this->w, kind, 0, [&](Kind k, const Unit &u) { if (u.state == TrainState::InDepot && u.depot == shed) in.push_back({u.name, this->To(SortOf(k), u.id)}); });
		this->now.Whole("Vehicles inside", int64_t(in.size()));
		this->Things("Inside", std::move(in));
	}
};

/* ---------------------------------------------------------------- Vehicles */

const char *const STATES[] = {"In a depot", "Driving", "At a station", "Turning", "Broken down", "Crashed"};
const char *const PHASES[] = {"Away", "Unloading", "Loading", "Done", "Changing its wagons"};
const char *const TROUBLES[] = {"None", "No way to its goal", "No orders", "Orders without an end", "No depot", "Too heavy"};
const char *const RAIL_AIMS[] = {"A signal", "A platform", "A depot", "The end of the track"};
const char *const ROAD_AIMS[] = {"None", "A stop", "A waypoint", "A depot"};
const char *const SHIP_PHASES[] = {"Sailing", "Going to the quay", "At the quay", "Leaving the quay", "At anchor"};
const char *const SHIP_AIMS[] = {"None", "A dock", "A buoy", "A shipyard", "An anchorage"};
const char *const PLANE_PHASES[] = {"Parked", "Pushed back", "Rolling", "Flying", "Circling", "Landing", "Rising", "Sinking", "Wreck"};

void Cars(Making &m, const RealTrain &t, size_t now)
{
	Part part;
	part.kind = Part::Kind::Strip; part.title = "Wagons";
	Row r;
	r.key = 1;
	r.cells.push_back(Say(""));
	for (size_t i = 0; i < t.cars.size(); i++) {
		Cell c = Say(std::to_string(i + 1));
		c.icon = ModelOf(Kind::Train, t.cars[i].model).icon; c.key = t.cars[i].id; c.picked = i == now;
		c.tip = m.w.Rail()->ModelName(m.ask.company, t.cars[i].model);
		c.act = Go(m.To(Sort::Wagon, t.id, t.cars[i].id));
		r.cells.push_back(std::move(c));
	}
	part.rows.push_back(std::move(r));
	m.more.push_back(std::move(part));
}

bool Vehicle(Making &m)
{
	const World &w = m.w;
	const Kind kind = KindOf(m.Is());
	const Unit *u = Find(w, kind, m.ask.about);
	if (!u) return false;
	const Eyes eyes(w);
	const Dispatch &all = AllOf(w, kind);
	const int32_t day = w.Money()->clock.day;
	m.Named(u->name);
	if (u->company) m.Own(u->company);
	const auto models = ModelsIn(kind, *u);
	const Good good = kind == Kind::Train ? Good::Train : kind == Kind::Road ? Good::Road : kind == Kind::Ship ? Good::Ship : Good::Aircraft;
	if (kind != Kind::Train && !models.empty()) m.From(good, models[0], ModelOf(kind, models[0]).name);
	else m.what.Whole("Wagons and engines", int64_t(models.size()));

	List &n = m.now;
	const Tone bad = u->state >= TrainState::Broken || u->trouble != Unit::Trouble::None ? Tone::Bad : Tone::Normal;
	n.Text("State", WordOf(STATES, u->state), bad);
	n.Text("In words", StatusOf(eyes, kind, *u));
	n.Yes("Stopped by its owner", u->stopped);
	if (u->trouble != Unit::Trouble::None) { n.Text("Trouble", WordOf(TROUBLES, u->trouble), Tone::Bad); n.Ago("Since", int64_t(w.tick) - u->trouble_since); }
	n.Much("Speed", (kind == Kind::Road ? static_cast<const RoadVehicle &>(*u).speed : u->speed) * 3.6, Measure::Speed);
	n.Much("Highest speed", u->kmh, Measure::Speed);
	if (u->depot) n.Whole("Depot", u->depot);
	if (u->timer) n.Ago("Time left for this", u->timer);
	if (kind == Kind::Train) m.At(w.Rail()->HeadOf(static_cast<const RealTrain &>(*u))); else if (kind == Kind::Road) m.At(w.Roads()->HeadOf(static_cast<const RoadVehicle &>(*u)));
	else if (kind == Kind::Plane) m.At(Vec3{static_cast<const Plane &>(*u).p.x, static_cast<const Plane &>(*u).p.y, static_cast<const Plane &>(*u).z}); else m.At(PlaceOf(w, kind, *u));
	if (u->state != TrainState::InDepot) m.follow = u->id;

	std::map<Cargo, std::pair<int32_t, int32_t>> load;
	for (const Hold &h : u->holds) { load[h.kind].first += h.load.Amount(); load[h.kind].second += h.room; }
	for (auto &[c, much] : load) if (c != NOTHING) n.Text("Load", CargoText(much.first, c) + " of " + Count(much.second));
	n.Text("At the station", WordOf(PHASES, u->caller.phase));
	if (!u->caller.why.empty()) n.Text("What holds it up", u->caller.why, Tone::Warning);

	List o("Orders");
	auto list = all.lists.find(u->list);
	const size_t many = list == all.lists.end() ? 0 : list->second.orders.size();
	o.Whole("Number of its list", u->list);
	o.Text("Order", many ? std::to_string(u->order + 1) + " of " + std::to_string(many) : "");
	if (u->order >= 0 && size_t(u->order) < many) o.Text("Now", all.NameOf(list->second.orders[size_t(u->order)], eyes.scene));
	o.Whole("Group", u->group);
	if (u->calls_at) o.Whole("Also stops at station", u->calls_at);
	if (u->late) o.Text(u->late > 0 ? "Too late by" : "Too early by", Clock(std::abs(u->late)));
	o.Yes("Sent to a depot", u->to_depot);

	List c("Care and money");
	const int32_t built = BuiltOf(kind, *u);
	c.Day("Built", built);
	c.Text("Age", Tenth((day - built) / 365.25) + " of " + std::to_string(LifeOf(kind, *u)) + " years");
	c.Text("Reliability", Tenth(u->reliability / 10000.0) + "%");
	c.Much("Since its last service", day - u->serviced, Measure::Days);
	c.Whole("Breakdowns since then", u->breakdowns);
	c.Much("Worth", double(ValueOf(w, kind, *u)), Measure::Money);
	c.Much("Profit this year", double(u->earned - u->cost), Measure::Money);
	if (u->whole_year) c.Much("Profit last year", double(u->earned_before - u->cost_before), Measure::Money);

	List way("On its way");
	if (kind == Kind::Train) {
		const RealTrain &t = static_cast<const RealTrain &>(*u);
		const Railway::Front f = w.Rail()->Where(t);
		m.what.Text("Length", Tenth(t.made.length) + " m"); m.what.Text("Mass", Tenth(t.made.mass / 1000) + " t"); m.what.Text("Power and pull", Count(t.made.power) + " kW, " + Count(t.made.pull) + " kN");
		if (f.edge) { way.Whole("On line", f.edge); way.Text("Along it", Tenth(f.s) + " m"); }
		way.Text("Its track ends at", WordOf(RAIL_AIMS, t.aim));
		way.Text("Track that it holds", Tenth(std::max(0.0, t.claim - t.head)) + " m ahead");
		way.Yes("Its last wagon goes first", t.flipped);
		if (t.waiting_since >= 0) way.Ago("Waits for track since", int64_t(w.tick) - t.waiting_since);
		if (t.blocker) {
			auto who = w.Rail()->trains.find(t.blocker);
			way.Text("Waits for", t.blocker == Railway::BRIDGE ? "An open bridge" : who == w.Rail()->trains.end() ? "A train that is gone" : who->second.name, Tone::Warning);
			if (who != w.Rail()->trains.end()) m.Link(24, "Train", "What it waits for", "The train that holds the track ahead", m.To(Sort::Train, t.blocker));
		}
		if (t.made.length > 0) Cars(m, t, t.cars.size());
	} else if (kind == Kind::Road) {
		const RoadVehicle &v = static_cast<const RoadVehicle &>(*u);
		m.what.Text("Length", Tenth(v.body) + " m");
		way.Text("Drives to", WordOf(ROAD_AIMS, v.aim)); way.Whole("Number of that", v.goal);
		way.Whole("Roads still to go", int64_t(v.route.size()));
		if (v.waiting >= 0) way.Ago("Waits at a crossing since", int64_t(w.tick) - v.waiting);
		if (v.blocker) {
			const bool car = (v.blocker & CAR) != 0;
			way.Text("Who was in its way", car ? "Somebody's car" : "Vehicle " + std::to_string(v.blocker), Tone::Warning);
			if (!car && w.Roads()->vehicles.contains(v.blocker)) m.Link(24, "Bus", "Who was in its way", "The vehicle that held it up the last time", m.To(Sort::Road, v.blocker));
		}
	} else if (kind == Kind::Ship) {
		const Ship &v = static_cast<const Ship &>(*u);
		m.what.Text("Length and width", Tenth(v.Body()) + " and " + Tenth(v.Beam()) + " m");
		way.Text("Phase", WordOf(SHIP_PHASES, v.phase)); way.Text("Sails to", WordOf(SHIP_AIMS, v.aim)); way.Whole("Number of that", v.goal);
		way.Text("Bow", Degrees(v.dir));
		if (v.berth) way.Whole("Quay that is kept for it", v.berth);
		if (v.queued >= 0) way.Ago("Waits for a dock since", int64_t(w.tick) - v.queued);
		if (v.waiting >= 0) way.Ago("Others in its way since", int64_t(w.tick) - v.waiting);
		way.Whole("Locks and gates ahead", int64_t(v.gates.size()));
	} else {
		const Plane &v = static_cast<const Plane &>(*u);
		m.what.Text("Length and span", Tenth(v.Body()) + " and " + Tenth(v.Span()) + " m");
		way.Text("Phase", WordOf(PLANE_PHASES, v.phase)); way.Text("Nose", Degrees(v.dir));
		if (v.goal) way.Whole("Flies to airport", v.goal);
		if (v.field) { way.Whole("Its airport", v.field); way.Whole("Its stand there", v.place); }
		if (v.layer >= 0) way.Whole("Place in the circles", v.layer);
		if (v.queued >= 0) way.Ago("Wants to land since", int64_t(w.tick) - v.queued);
		if (v.asked >= 0) way.Ago("Waits on the ground since", int64_t(w.tick) - v.asked);
	}
	const uint32_t station = u->caller.phase != Caller::Phase::Away ? u->caller.station : 0;
	if (station) m.Of(station);
	m.more.insert(m.more.begin(), {way.part, o.part, c.part});
	return true;
}

bool Wagon(Making &m)
{
	const auto &trains = m.w.Rail()->trains;
	const RealTrain *t = nullptr;
	size_t at = 0;
	auto in = [&](const RealTrain &x) { for (size_t i = 0; i < x.cars.size(); i++) if (x.cars[i].id == m.ask.other) { t = &x; at = i; return true; } return false; };
	if (auto it = trains.find(m.ask.about); it == trains.end() || !in(it->second)) for (auto &[id, x] : trains) if (in(x)) break; // It may be in another train by now.
	if (!t) return false;
	if (t->id != m.ask.about) m.s.is = m.To(Sort::Wagon, t->id, m.ask.other);
	const RailCar &car = t->cars[at];
	const Model model = ModelOf(Kind::Train, car.model);
	const int32_t day = m.w.Money()->clock.day;
	m.what.Whole("Number", car.id);
	m.s.title = "Wagon " + std::to_string(at + 1) + " of " + t->name;
	m.Own(t->company);
	m.From(Good::Train, car.model, model.name);
	m.what.Text("Length", Tenth(model.length / 10.0) + " m"); m.what.Text("Empty mass", Count(model.tonnes) + " t");
	if (model.power) m.what.Text("Power and pull", Count(model.power) + " kW, " + Count(model.pull) + " kN");
	m.now.Text("In the train", std::to_string(at + 1) + " of " + std::to_string(t->cars.size()));
	m.now.Yes("Turned around", m.w.Rail()->Turned(*t, int(at)));
	m.now.Yes("Fixed to the next one", car.tied);
	for (size_t i = 0; i < t->holds.size() && i < t->hold_car.size(); i++) if (t->hold_car[i] == at) {
		const Hold &h = t->holds[i];
		if (h.kind != NOTHING) m.now.Text("Load", CargoText(h.load.Amount(), h.kind) + " of " + Count(h.room));
	}
	m.now.Day("Built", car.built);
	m.now.Text("Age", Tenth((day - car.built) / 365.25) + " of " + std::to_string(model.life) + " years");
	m.now.Much("Paid for it", double(car.value), Measure::Money);
	Vec3 a, b;
	if (m.w.Rail()->Pose(*t, int(at), 0, a, b)) { m.At(Vec3{(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2}); m.follow = t->id; }
	else m.At(m.w.Rail()->HeadOf(*t));
	m.Link(20, "Train", "Its train", "The train that this wagon is in", m.To(Sort::Train, t->id));
	auto step = [&](int32_t id, const char *icon, const char *text, int by) {
		const bool can = by < 0 ? at > 0 : at + 1 < t->cars.size();
		m.links.push_back(Grey(Press(id, icon, text, by < 0 ? "The wagon before this one" : "The wagon behind this one", can ? Go(m.To(Sort::Wagon, t->id, t->cars[by < 0 ? at - 1 : at + 1].id)) : Act()), can ? "" : by < 0 ? "This is the first one." : "This is the last one."));
	};
	step(25, "Back", "Previous", -1); step(26, "Next", "Next", 1);
	Cars(m, *t, at);
	return true;
}

/* ---------------------------------------------------------------- Stations */

const char *const STOPS[] = {"Platform for trains", "Bus stop", "Truck stop", "Dock", "Airport"};
std::string BerthName(const rv::Berth &b) { return std::string(WordOf(STOPS, b.kind)) + " " + std::to_string(b.id) + ", " + Tenth(b.Length()) + " m"; }
std::string SlabName(const rv::Slab &b)
{
	const std::string id = std::to_string(b.id);
	if (b.field.size) return "Airport " + id;
	if (b.dock) return "Dock " + id;
	if (b.bays) return "Yard " + id + ", " + std::to_string(b.bays) + (b.bays == 1 ? " bay" : " bays");
	return "Platform " + id + ", " + Tenth(b.Length()) + " m";
}

bool OfStation(Making &m)
{
	auto it = m.w.Stops()->all.find(m.ask.about);
	if (it == m.w.Stops()->all.end()) return false;
	const rv::Station &t = it->second;
	const Layout &layout = *m.w.Stops()->Plan();
	m.Named(t.name); m.Own(t.company);
	m.From(Good::Station, size_t(t.style), SpecOf(t.style).name);
	if (t.part_of) { m.what.Whole("Part of station", t.part_of); m.Of(t.part_of); }
	if (t.only) m.what.Whole("Only for industry", t.only);
	m.At(Vec2{t.x / 1000.0, t.y / 1000.0});
	m.now.Whole("Vehicles here", int64_t(t.here.size())); m.now.Whole("People within reach", t.homes); m.now.Whole("Waiting", t.waiting.Amount());
	m.now.Yes("Has a statue", t.statue);
	if (t.boost_until > int64_t(m.w.tick)) m.now.Ago("Advertising goes on for", t.boost_until - int64_t(m.w.tick));
	List cargo("Cargo");
	for (auto &[kind, r] : t.rated) {
		const int64_t since = int64_t(m.w.tick) - r.last;
		Cell c = Say(CargoText(t.waiting.Amount(kind), kind) + ", rating " + Percent(r.rating / 1000.0));
		c.tip = "Last vehicle " + Clock(since) + " ago. This month " + Count(r.in) + " came, usually " + Count(r.in_month) + ". Lost: " + Count(r.gone) + ", usually " + Count(r.gone_month) + ".";
		cargo.Put(NameOf(kind).c_str(), c);
		cargo.part.rows.back().cells[0].icon = IconOf(kind);
		cargo.Text("Came this month, and usually", Count(r.in) + ", " + Count(r.in_month));
		cargo.Ago("Since the last vehicle", since);
	}
	if (!t.rated.empty()) m.more.push_back(cargo.part);
	std::vector<std::pair<std::string, Ask>> parts, near;
	for (auto &[id, b] : layout.slabs) if (b.station == t.id) parts.push_back({SlabName(b), m.To(Sort::Slab, id)});
	for (auto &[id, b] : layout.berths) if (b.station == t.id) parts.push_back({BerthName(b), m.To(Sort::Berth, id)});
	m.Things("Its parts", std::move(parts));
	for (const uint32_t id : t.industries) if (auto i = m.w.Money()->industries.find(id); i != m.w.Money()->industries.end()) near.push_back({i->second.name, m.To(Sort::Industry, id)});
	m.Things("Industries within reach", std::move(near));
	if (t.town) m.Town(t.town);
	return true;
}

bool OfBerth(Making &m)
{
	const Layout &layout = *m.w.Stops()->Plan();
	auto it = layout.berths.find(m.ask.about);
	if (it == layout.berths.end()) return false;
	const rv::Berth &b = it->second;
	m.s.title = std::string(WordOf(STOPS, b.kind)) + " " + std::to_string(b.id);
	m.what.Text("Kind of stop", WordOf(STOPS, b.kind)); m.what.Text("Length", Tenth(b.Length()) + " m");
	if (auto o = layout.owners.find(b.station); o != layout.owners.end()) m.Own(o->second);
	m.now.Yes("A vehicle stands here", m.w.Stops()->Busy(b.id));
	if (b.edge) { m.now.Text("From and to", Tenth(b.from) + " to " + Tenth(b.to) + " m"); m.OnLine(b.edge, (b.from + b.to) / 2); }
	else if (!b.line.empty()) m.At(b.line[b.line.size() / 2]);
	if (b.side) m.now.Text("Side of the road", b.side > 0 ? "Left of its direction" : "Right of its direction");
	if (b.yard) { m.now.Text("Bay", b.Lay() ? "Beside the lane" : std::to_string(b.bay + 1)); m.Link(27, "Station", "Its yard", "The yard that this bay is in", m.To(Sort::Slab, b.yard)); }
	if (b.rails) m.now.Yes("For trams", true);
	m.Of(b.station);
	return true;
}

bool OfSlab(Making &m)
{
	const Layout &layout = *m.w.Stops()->Plan();
	auto it = layout.slabs.find(m.ask.about);
	if (it == layout.slabs.end()) return false;
	const rv::Slab &b = it->second;
	m.s.title = SlabName(b);
	if (auto o = layout.owners.find(b.station); o != layout.owners.end()) m.Own(o->second);
	m.what.Text("Length and width", Tenth(b.Length()) + " and " + Tenth(b.width) + " m");
	if (b.field.size) {
		m.what.Whole("Size of the airport", b.field.size); m.what.Whole("Stands", b.field.stands); m.what.Whole("Hangars", b.field.hangars); m.what.Whole("Runways", b.field.runways);
		m.what.Text("Length of a runway", Count(b.field.length) + " m");
	} else if (b.bays) m.what.Whole("Bays", b.bays);
	if (b.dock) { m.what.Whole("Size of the dock", b.dock); m.now.Text("Of its width on land", Tenth(b.shore) + " m"); }
	if (b.rig) { m.now.Whole("On oil rig", b.rig); m.Link(28, "Industries", "Its industry", "The industry at sea that it lies on", m.To(Sort::Industry, b.rig)); }
	if (!b.line.empty()) m.At(b.At(b.Length() / 2));
	if (b.line.size() > 1) m.now.Text("Direction", Degrees(b.Direction(b.Length() / 2)));
	if (!b.bays) {
		m.now.Text("Building stands at", b.hall < 0 ? "" : Tenth(b.hall) + " m"); m.now.Text("Stairs begin at", b.stairs < 0 ? "" : Tenth(b.stairs) + " m");
		m.now.Text("Second entrance at", b.door < 0 ? "" : Tenth(b.door) + " m");
	} else m.now.Yes("Under a roof", b.cover != 0);
	std::vector<std::pair<std::string, Ask>> stops;
	for (auto &[id, x] : layout.berths) if (id == b.left || id == b.right || x.yard == b.id) stops.push_back({BerthName(x), m.To(Sort::Berth, id)});
	m.Things("Where vehicles stop", std::move(stops));
	if (b.field.size) m.Inside(Kind::Plane, b.id);
	m.Of(b.station);
	return true;
}

/* ---------------------------------------------------------------- Lines and what stands on them */

const char *const BEDS[] = {"The ground", "A bridge", "A tunnel", "Water"};
const char *const SIGNALS[] = {"Path signal", "Block signal", "Entrance signal", "Exit signal", "Combined signal"};
const char *const LOOKS[] = {"As its year", "Arms", "Lamps"};
const char *const TOLLS[] = {"None", "Low", "Normal", "High"};

bool OfLine(Making &m)
{
	const Edge *e = m.w.Net()->GetEdge(m.ask.about);
	if (!e) return false;
	const double s = NearestOf(*e, SpotOf(m.ask)).s, room = e->kind == rv::Kind::Track ? TrackSpeed(e->rail, e->path.Curve(s)) : 1e9;
	const std::string name = e->kind == rv::Kind::Track ? SpecOf(e->rail).name : e->kind == rv::Kind::Road ? SpecOf(e->road).name : "Canal";
	m.s.title = name + " " + std::to_string(e->id); m.s.icon = e->kind == rv::Kind::Track ? "Track" : e->kind == rv::Kind::Road ? "Street" : "Canal";
	m.Own(e->owner);
	if (e->kind == rv::Kind::Track) m.From(Good::Track, size_t(e->rail), name); else m.what.Text("Kind of thing", name);
	m.what.Text("Length", Tenth(e->Length()) + " m"); m.what.Text("Between points", std::to_string(e->a) + " and " + std::to_string(e->b));
	m.At(e->At(s));
	m.now.Text("Along it", Tenth(s) + " m"); m.now.Text("Lies on", WordOf(BEDS, e->On(s))); m.now.Text("Slope", Tenth(e->Slope(s) * 100) + "%");
	const double curve = std::abs(e->path.Curve(s));
	m.now.Text("Bend", curve < 1e-5 ? "Straight" : "Radius " + Count(std::llround(1 / curve)) + " m");
	const double most = std::min(room, e->BedSpeed(s));
	if (e->kind == rv::Kind::Road) m.now.Much("Speed limit", SpecOf(e->road).kmh, Measure::Speed);
	else if (e->kind == rv::Kind::Track) m.now.Put("Speed limit here", most < NO_LIMIT ? Number(most * 3.6, Measure::Speed) : Say("None", Tone::Dim));
	if (e->bridge_kind != BridgeKind::Auto) {
		m.now.Text("Its bridges", SpecOf(e->bridge_kind).name);
		const auto &all = Goods().from[size_t(Good::Bridge)];
		if (size_t(e->bridge_kind) < all.size()) m.now.Text("Key of the bridge", all[size_t(e->bridge_kind)].key);
		if (!e->leaves.empty()) m.now.Whole("Parts that open", int64_t(e->leaves.size()));
	}
	if (e->kind == rv::Kind::Road) {
		m.now.Text("Direction", e->one_way > 0 ? "Only from the first point" : e->one_way < 0 ? "Only from the second point" : "Both"); m.now.Yes("Rails for trams", e->tram); m.now.Text("Toll", TOLLS[std::min<size_t>(e->toll, 3)]);
		m.now.Text("Time that vehicles lose here", std::to_string(m.w.Roads()->JamOf({e->id, true})) + " and " + std::to_string(m.w.Roads()->JamOf({e->id, false})) + " seconds");
	}
	if (e->kind == rv::Kind::Track) {
		const uint32_t who = m.w.Rail()->Holder(e->id);
		auto t = m.w.Rail()->trains.find(who);
		m.now.Text("Held by", t == m.w.Rail()->trains.end() ? "" : t->second.name);
		if (t != m.w.Rail()->trains.end()) m.Link(24, "Train", "Who holds it", "The train that has claimed this track", m.To(Sort::Train, who));
	}
	if (e->kind == rv::Kind::Canal) m.now.Whole("Locks", int64_t(e->locks.size()));
	m.now.Whole("Level crossings", int64_t(e->crossings.size()));
	std::vector<std::pair<std::string, Ask>> on;
	const RailsPtr rails = m.w.Rail()->Plan();
	if (e->kind == rv::Kind::Track) for (auto &[id, x] : rails->signals) if (x.edge == e->id) on.push_back({std::string(WordOf(SIGNALS, x.kind)) + " " + std::to_string(id) + ", at " + Tenth(x.s) + " m", m.To(Sort::Signal, id)});
	for (auto &[id, b] : m.w.Stops()->Plan()->berths) if (b.edge == e->id) on.push_back({BerthName(b), m.To(Sort::Berth, id)});
	m.Things("On this line", std::move(on));
	return true;
}

bool OfSignal(Making &m)
{
	const RailsPtr rails = m.w.Rail()->Plan();
	auto it = rails->signals.find(m.ask.about);
	if (it == rails->signals.end()) return false;
	const rv::Signal &g = it->second;
	m.s.title = std::string(WordOf(SIGNALS, g.kind)) + " " + std::to_string(g.id);
	m.Own(g.company);
	m.what.Text("Kind of thing", WordOf(SIGNALS, g.kind)); m.what.Text("Looks like", WordOf(LOOKS, g.look));
	const Railway::Light l = m.w.Rail()->LightOf(g);
	m.now.Text("Shows", l.green ? "Green" : "Red", l.green ? Tone::Good : Tone::Bad);
	if (auto t = m.w.Rail()->trains.find(l.train); l.train && t != m.w.Rail()->trains.end()) {
		m.now.Text(l.green ? "Green for" : "Red because of", t->second.name);
		m.Link(24, "Train", "That train", "The train that this light is about", m.To(Sort::Train, l.train));
	}
	m.now.Text("For trains that go", g.forward ? "To the second point" : "To the first point"); m.now.Yes("One way", g.one_way);
	m.OnLine(g.edge, g.s);
	return true;
}

/** Depots, waypoints and buoys: a name, an owner and a place. */
bool Small(Making &m)
{
	const uint32_t id = m.ask.about;
	const RailsPtr rails = m.w.Rail()->Plan();
	const StreetsPtr streets = m.w.Roads()->Plan();
	const HarboursPtr harbours = m.w.Fleet()->Harbour();
	switch (m.Is()) {
		case Sort::Depot: { auto d = rails->depots.find(id); if (d == rails->depots.end()) return false; m.Named(d->second.name); m.Own(d->second.company); m.At(d->second.p); m.now.Text("Trains drive in towards", Degrees(d->second.in)); m.now.Whole("At point", d->second.node); m.Inside(Kind::Train, id); return true; }
		case Sort::Waypoint: { auto d = rails->waypoints.find(id); if (d == rails->waypoints.end()) return false; m.Named(d->second.name); m.Own(d->second.company); m.OnLine(d->second.edge, d->second.s); return true; }
		case Sort::Yard: { auto d = streets->yards.find(id); if (d == streets->yards.end()) return false; m.Named(d->second.name); m.Own(d->second.company); m.what.Yes("For trams", d->second.tram); m.OnLine(d->second.edge, d->second.s); m.now.Text("Vehicles drive in towards", Degrees(d->second.in)); m.Inside(Kind::Road, id); return true; }
		case Sort::RoadPoint: { auto d = streets->points.find(id); if (d == streets->points.end()) return false; m.Named(d->second.name); m.Own(d->second.company); m.OnLine(d->second.edge, d->second.s); return true; }
		case Sort::Shipyard: { auto d = harbours->yards.find(id); if (d == harbours->yards.end()) return false; m.Named(d->second.name); m.Own(d->second.company); m.At(Vec3{d->second.p.x, d->second.p.y, d->second.z}); m.now.Text("Towards the water", Degrees(d->second.out)); m.now.Text("Length of its slipway", Tenth(d->second.slip) + " m"); m.Inside(Kind::Ship, id); return true; }
		case Sort::Buoy: { auto d = harbours->buoys.find(id); if (d == harbours->buoys.end()) return false; m.Named(d->second.name); m.Own(0); m.At(d->second.p); return true; }
		case Sort::AirPoint: for (const Beacon &b : BeaconsOf(m.w, Kind::Plane, m.ask.company)) if (b.id == id) { m.Named(b.name); m.Own(m.ask.company); m.At(b.p); return true; } return false;
		default: return false;
	}
}

/* ---------------------------------------------------------------- Towns, industries and the land */

const char *const WORK[] = {"Being built", "Working", "Waiting for supplies", "Full", "Resting"};
const char *const ZONES[] = {"The heart of the town", "Centre", "Between centre and edge", "Edge", "Where the town ends"};
const char *const PATTERNS[] = {"Loose", "Joined", "Small blocks", "Large blocks"};
const char *const SIZES[] = {"Hamlet", "Village", "Town", "City"};
const char *const TREES[] = {"Round", "Tall", "Pine", "Bush", "Willow", "Spruce", "Birch", "Palm", "Acacia", "Cactus", "Jungle tree", "Lolly", "Cone"};
std::string Capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = char(s[0] - 32); return s; }

bool OfIndustry(Making &m)
{
	const Economy &e = *m.w.Money();
	auto it = e.industries.find(m.ask.about);
	if (it == e.industries.end() || it->second.gone) return false;
	const rv::Industry &i = it->second;
	const Slots &slots = SlotsOf(i.kind);
	m.Named(i.name);
	m.From(Good::Industry, size_t(i.kind), Capital(SpecOf(i.kind).name));
	m.what.Text("Built by", i.founder && Firm(m.w, i.founder) ? Firm(m.w, i.founder)->name : "");
	const Vec2 at{i.site->x / 1000.0, i.site->y / 1000.0};
	m.At(at); m.now.Text("Turned", Degrees(i.site->turn));
	m.now.Text("State", WordOf(WORK, i.state)); m.now.Text("In words", e.StatusOf(i));
	m.now.Text("Production", Tenth(i.level / 10.0) + "% of normal"); m.now.Text("Taken away in a year", std::to_string(i.Carried(12)) + "%");
	if (i.warned >= 0) m.now.Text("Months since the warning that it closes", std::to_string(i.warned), Tone::Bad);
	m.now.Whole("Months without supplies", i.unused); m.now.Whole("Buildings", int64_t(i.site->parts.size())); m.now.Whole("Number for chance", i.site->seed);
	if (i.trees_full) m.now.Text("Trees", std::to_string(i.trees) + " of " + std::to_string(i.trees_full));
	if (!i.change.empty()) { m.now.Text("Last change", i.change); m.now.Day("Changed on", i.change_day); }
	List stock("Cargo");
	const bool stocks = e.settings[Setting::RealStocks];
	auto put = [&](Cargo c, const std::string &text) { stock.Put(NameOf(c).c_str(), Say(text)); stock.part.rows.back().cells[0].icon = IconOf(c); };
	for (size_t k = 0; k < slots.in.size() && k < size_t(rv::Industry::INS); k++) if (slots.in[k] != NOTHING) {
		const std::string came = Count(i.now.got[k]), used = Count(i.now.used[k]);
		put(slots.in[k], stocks ? "In stock " + Count(i.in[k]) + " of " + Count(MostIn(i.kind, int(k))) + ", came " + came + " and used " + used + " this month" : "Came " + came + " and used " + used + " this month");
	}
	for (size_t k = 0; k < slots.out.size() && k < size_t(rv::Industry::OUTS); k++) if (slots.out[k] != NOTHING) {
		const std::string made = Count(i.now.made[k]), taken = Count(i.now.taken[k]);
		put(slots.out[k], stocks ? "Ready " + Count(i.out[k]) + " of " + Count(MostOut(i.kind, int(k))) + ", made " + made + " and taken " + taken + " this month" : "Made " + made + " and taken " + taken + " this month");
	}
	if (!stock.part.rows.empty()) m.more.push_back(stock.part);
	m.TownNear(at);
	return true;
}

bool OfHouse(Making &m)
{
	const BuildingPtr b = m.w.Cities()->buildings.Find(m.ask.about, SpotOf(m.ask));
	if (!b) return false;
	const int32_t day = m.w.Money()->clock.day;
	const std::string name = Capital(rv::NameOf(*b));
	m.s.title = name + " " + std::to_string(b->id);
	m.From(Good::House, size_t(b->kind), name);
	m.what.Text("Width, depth and floors", Tenth(b->width) + " m, " + Tenth(b->depth) + " m, " + std::to_string(b->floors));
	m.At(b->p); m.now.Text("Turned", Degrees(b->turn));
	static const char *const STEPS[] = {"The ground", "The frame", "Scaffolding", "Finished"};
	m.now.Text("Built", std::to_string(b->year)); m.now.Text("How far it is", STEPS[std::min(size_t(StepOf(*b, day)), std::size(STEPS) - 1)]);
	m.now.Text("Part of the town", WordOf(ZONES, b->zone)); m.now.Text("Why it stands here", m.w.Cities()->WhyOf(*b, day));
	m.now.Whole("Homes", b->Homes()); m.now.Whole("Jobs", b->Jobs()); m.now.Yes("Stands empty", b->empty != 0);
	const rv::Company *keeps = b->kept ? Firm(m.w, b->kept) : nullptr;
	m.now.Text("Protected by", keeps ? keeps->name : ""); m.now.Whole("Number for chance", b->seed);
	m.Town(b->town);
	return true;
}

bool OfTown(Making &m)
{
	auto it = m.w.Cities()->list.find(m.ask.about);
	if (it == m.w.Cities()->list.end()) return false;
	const TownData &t = it->second;
	const int32_t day = m.w.Money()->clock.day;
	m.Named(t.name);
	m.what.Text("Kind of thing", SIZES[std::min(size_t(t.Size()), std::size(SIZES) - 1)]); m.what.Text("Streets", WordOf(PATTERNS, t.pattern));
	m.what.Text("Founded by", t.founder && Firm(m.w, uint8_t(std::min(t.founder, 255u))) ? Firm(m.w, uint8_t(std::min(t.founder, 255u)))->name : "");
	m.At(t.Centre()); m.now.Text("Reaches", Count(std::llround(t.Radius())) + " m"); m.now.Text("Main street", Degrees(t.axis));
	m.now.Whole("People", t.people); m.now.Whole("Homes", t.homes); m.now.Whole("Homes that are being built", t.begun); m.now.Whole("Jobs", t.jobs); m.now.Whole("Jobs in industries near by", t.work_near);
	m.now.Whole("Buildings", t.buildings); m.now.Whole("Empty ones", t.empty); m.now.Whole("Most people so far", t.largest);
	m.now.Whole("New buildings in 100 years, as it goes now", t.speed); m.now.Whole("Good stops", t.GoodStops(day)); m.now.Whole("Times without a place to build", t.failed);
	m.now.Yes("May not change", t.frozen != 0);
	if (t.works_until > day) m.now.Day("Road works until", t.works_until);
	if (t.exclusive && t.exclusive_until > day && Firm(m.w, t.exclusive)) { m.now.Text("All rights for", Firm(m.w, t.exclusive)->name); m.now.Day("Until", t.exclusive_until); }
	List say("What the council thinks");
	for (auto &[id, c] : m.w.Money()->companies) if (t.opinion.contains(id)) say.Put(c.name.c_str(), Say(std::to_string(t.OpinionOf(id)) + ", " + OpinionWord(t.OpinionOf(id))));
	if (!say.part.rows.empty()) m.more.push_back(say.part);
	List got("Came this month");
	for (auto &[c, much] : t.got_month) if (c != NOTHING && much) got.Text(NameOf(c).c_str(), CargoText(much, c));
	if (!got.part.rows.empty()) m.more.push_back(got.part);
	return true;
}

bool OfObject(Making &m)
{
	const auto lands = m.w.Bought();
	const Landmark *l = MarkAt(m.w.Map().get(), lands.get(), SpotOf(m.ask), 0);
	if (!l || l->id != m.ask.about) return false;
	m.Named(l->name); m.Own(l->company);
	m.From(Good::Object, size_t(l->kind), SpecOf(l->kind).name);
	m.what.Text("Height", Tenth(l->height) + " m"); m.what.Text("Level ground around it", Tenth(l->Round()) + " m");
	m.At(l->p); m.now.Text("Turned", Degrees(l->turn)); m.now.Whole("Number for chance", l->seed); m.now.Text("Placed by", l->id ? "A player" : "The map");
	return true;
}

bool OfWall(Making &m)
{
	const auto lands = m.w.Bought();
	auto it = lands->walls.find(m.ask.about);
	if (it == lands->walls.end() || it->second->line.empty()) return false;
	const rv::Wall &l = *it->second;
	double metres = 0;
	for (size_t i = 1; i < l.line.size(); i++) metres += (l.line[i] - l.line[i - 1]).Length();
	m.s.title = (l.steps ? "Steps " : "Wall ") + std::to_string(l.id);
	m.Own(l.company); m.what.Text("Kind of thing", l.steps ? "Steps" : "Wall"); m.what.Text("Length", Tenth(metres) + " m"); m.At(l.line[l.line.size() / 2]);
	return true;
}

bool OfCompany(Making &m)
{
	const rv::Company *c = m.ask.about < 256 ? Firm(m.w, uint8_t(m.ask.about)) : nullptr;
	if (!c) return false;
	const Facts f = m.w.FactsOf(c->id);
	m.Named(c->name); m.s.company = c->id;
	m.what.Text("Manager", c->manager); m.what.Text("Colours", std::string(PaintName(c->colours[0])) + " and " + PaintName(c->colours[1]));
	m.what.Yes("Played by the computer", c->computer); m.what.Day("Founded", c->founded);
	m.now.Much("Money", double(c->cash), Measure::Money); m.now.Much("Loan", double(c->loan), Measure::Money); m.now.Much("Worth", double(rv::ValueOf(*c, f)), Measure::Money);
	m.now.Whole("Months in debt", c->debt_months); m.now.Yes("For sale", c->for_sale);
	m.now.Whole("Vehicles", f.vehicles); m.now.Whole("Of them earn money", f.earning); m.now.Whole("Stations", f.stations); m.now.Whole("Served lately", f.served);
	m.now.Much("Track", double(f.track), Measure::Metres); m.now.Much("Roads", double(f.road), Measure::Metres); m.now.Much("Canals", double(f.canal), Measure::Metres);
	m.now.Whole("Signals", f.signals); m.now.Whole("Airports", f.airports); m.now.Whole("Delivered in all", c->delivered_ever);
	if (c->head.built) m.At(Vec2{c->head.x / 1000.0, c->head.y / 1000.0});
	return true;
}

bool OfLand(Making &m)
{
	const Vec2 p = SpotOf(m.ask);
	if (!m.w.Map() || !m.w.Map()->Inside(p.x, p.y)) return false;
	const Terrain &land = m.w.land;
	const double z = land.Height(p.x, p.y), water = land.Water(p.x, p.y, z);
	m.s.title = "Land";
	m.Own(m.w.Bought()->At(p));
	m.At(Vec3{p.x, p.y, z});
	const double east = land.Height(p.x + 1, p.y) - land.Height(p.x - 1, p.y), north = land.Height(p.x, p.y + 1) - land.Height(p.x, p.y - 1);
	m.now.Text("Slope", Tenth(std::sqrt(east * east + north * north) * 50) + "%");
	m.now.Text("As the map was made", Tenth(m.w.Map()->Height(p.x, p.y)) + " m");
	m.now.Text("Water", water == Terrain::NO_WATER ? "" : Tenth(std::max(0.0, water - z)) + " m deep, its surface at " + Tenth(water) + " m");
	List grows("What grows here");
	const Cover c = land.CoverAt(p.x, p.y, z);
	const std::pair<const char *, float> kinds[] = {{"Forest", c.forest}, {"Farmland", c.farm}, {"Sand", c.sand}, {"Town ground", c.town}, {"Rock", c.rock}, {"Marsh", c.marsh}, {"Snow", c.snow}, {"Desert", c.desert}, {"Jungle", c.jungle}};
	for (auto &[name, much] : kinds) if (much >= 0.005f) grows.Much(name, much, Measure::Percent);
	const Tree *near = nullptr;
	const std::vector<Tree> trees = m.w.Trees()->In({p.x - 6, p.y - 6}, {p.x + 6, p.y + 6});
	for (const Tree &t : trees) if ((t.p - p).Length() < 6 && (!near || (t.p - p).Length() < (near->p - p).Length())) near = &t;
	if (near) {
		grows.Text("Tree", size_t(near->kind) < std::size(TREES) ? TREES[size_t(near->kind)] : "Unknown");
		grows.Text("Its age", Tenth(near->age / 12.0) + " years"); grows.Text("Its size", Percent(near->size)); grows.Yes("It dies", near->dying);
	}
	grows.Whole("Trees within 30 m", m.w.Trees()->Count(p, 30));
	m.more.push_back(grows.part);
	m.TownNear(p);
	return true;
}
static_assert(std::size(TREES) == size_t(TreeKind::COUNT));

/** One of the usual windows. */
std::optional<Ask> Usual(const Making &m)
{
	const Ask &a = m.ask;
	if ((m.Is() == Sort::Depot || m.Is() == Sort::Yard || m.Is() == Sort::Shipyard) && m.owner != a.company) return {}; // Only its owner has a window for it.
	auto vehicle = [&](Window window, Kind kind) { return About(a, window, kind, a.about); };
	switch (m.Is()) {
		case Sort::Train: case Sort::Wagon: return vehicle(Window::Vehicle, Kind::Train);
		case Sort::Road: return vehicle(Window::Vehicle, Kind::Road);
		case Sort::Ship: return vehicle(Window::Vehicle, Kind::Ship);
		case Sort::Plane: return vehicle(Window::Vehicle, Kind::Plane);
		case Sort::Depot: return vehicle(Window::Shed, Kind::Train);
		case Sort::Yard: return vehicle(Window::Shed, Kind::Road);
		case Sort::Shipyard: return vehicle(Window::Shed, Kind::Ship);
		case Sort::Waypoint: return vehicle(Window::Waypoint, Kind::Train);
		case Sort::RoadPoint: return vehicle(Window::Waypoint, Kind::Road);
		case Sort::Buoy: return vehicle(Window::Waypoint, Kind::Ship);
		case Sort::AirPoint: return vehicle(Window::Waypoint, Kind::Plane);
		case Sort::Station: return Open(a, Window::Station, a.about);
		case Sort::Industry: return Open(a, Window::Industry, a.about);
		case Sort::Town: return Open(a, Window::Town, a.about);
		case Sort::Company: return Open(a, Window::Company, a.about);
		case Sort::House: { Ask to = Open(a, Window::Building, a.about); to.filter = a.filter; return to; }
		case Sort::Land: case Sort::Line: case Sort::Object: { Ask to = Open(a, Window::Here); to.filter = {a.Filter(0), a.Filter(1)}; return to; }
		default: return {};
	}
}

Button Choose(const Ask &ask, const char *text)
{
	Input in;
	in.need = Need::Place; in.question = "Click on a vehicle, a station, a signal, a house or anything else";
	return Press(1, "Place", text, "Look at something else: click on it", in, [ask](const Given &g) { return Go(InspectAt(ask, g.place)); });
}

} // namespace

Sheet MakeInspect(const World &w, const Ask &given)
{
	Ask ask = given;
	Sheet s;
	if (!Makers(ask) || ask.kind >= uint8_t(Sort::COUNT)) { s.gone = true; return s; }
	if (Sort(ask.kind) == Sort::Nothing) {
		if (!ask.Filter(2)) {
			s.title = "Inspector"; s.icon = "Search"; s.company = ask.company;
			Part how, tools;
			how.rows.push_back(Sentence("Click on something in the world to see all that the game knows about it. It only looks: nothing changes."));
			tools.kind = Part::Kind::Buttons;
			tools.buttons.push_back(Choose(ask, "Choose a thing")); tools.buttons.back().shape = Shape::Main;
			tools.buttons.push_back(Press(5, "Clock", "Speed", "How long each part of the game takes", Go(Open(ask, Window::Speeds))));
			s.parts = {how, tools};
			return s;
		}
		ask = Under(w, ask, SpotOf(ask));
	}
	Making m(w, ask);
	const Sort sort = m.Is();
	m.s.icon = PICTURES[ask.kind]; m.s.company = ask.company;
	m.s.title = std::string(SORTS[ask.kind]) + (ask.about ? " " + std::to_string(ask.about) : "");
	m.what.Text("What", SORTS[ask.kind]);
	if (ask.about && sort != Sort::Wagon) m.what.Text("Number", std::to_string(ask.about));
	bool there = false;
	switch (sort) {
		case Sort::Land: there = OfLand(m); break;
		case Sort::Train: case Sort::Road: case Sort::Ship: case Sort::Plane: there = Vehicle(m); break;
		case Sort::Wagon: there = Wagon(m); break;
		case Sort::Station: there = OfStation(m); break;
		case Sort::Berth: there = OfBerth(m); break;
		case Sort::Slab: there = OfSlab(m); break;
		case Sort::Line: there = OfLine(m); break;
		case Sort::Signal: there = OfSignal(m); break;
		case Sort::Industry: there = OfIndustry(m); break;
		case Sort::House: there = OfHouse(m); break;
		case Sort::Town: there = OfTown(m); break;
		case Sort::Object: there = OfObject(m); break;
		case Sort::Wall: there = OfWall(m); break;
		case Sort::Company: there = OfCompany(m); break;
		default: there = Small(m); break;
	}
	if (!there) { s.gone = true; return s; }
	s = std::move(m.s);
	if (Sort(given.kind) == Sort::Nothing) s.is = ask;
	if (m.owned) {
		const rv::Company *c = m.owner ? Firm(w, m.owner) : nullptr;
		m.what.Put("Owner", c ? Named(*c) : Say("Nobody", Tone::Dim));
		if (c) m.Link(29, "Companies", c->name, "The company that owns it", m.To(Sort::Company, c->id));
	}
	Part tools;
	tools.kind = Part::Kind::Buttons;
	tools.buttons.push_back(Choose(ask, "Another"));
	if (m.p) { Act look; look.look = Look{*m.p, 250, m.follow, uint8_t(m.follow ? KindOf(sort) : Kind::All)}; tools.buttons.push_back(Press(2, "Camera", "Look", "Move the camera there", look)); }
	if (const auto usual = Usual(m)) tools.buttons.push_back(Press(3, "Info", "Its window", "What every player can see of it", Go(*usual)));
	for (Button &b : m.links) tools.buttons.push_back(std::move(b));
	s.parts.push_back(std::move(tools));
	s.parts.push_back(std::move(m.what.part));
	if (!m.now.part.rows.empty()) s.parts.push_back(std::move(m.now.part));
	for (Part &p : m.more) if (!p.rows.empty()) s.parts.push_back(std::move(p));
	Act copy;
	copy.copy = PlainText(s); copy.done = "Copied. You can paste it anywhere.";
	s.parts.front().buttons.insert(s.parts.front().buttons.begin() + 1, Press(4, "Copy", "Copy as text", "Put all these names and values on the clipboard", copy));
	return s;
}

std::string PlainText(const Sheet &sheet)
{
	std::string out;
	auto put = [&](const std::string &text) { for (const char c : text) out += uint8_t(c) < 32 ? ' ' : c; };
	put(sheet.title); out += "\n";
	for (const Part &p : sheet.parts) {
		if (p.kind == Part::Kind::Buttons || p.rows.empty()) continue;
		if (!p.title.empty()) { out += "\n"; put(p.title); out += "\n"; }
		for (const Row &r : p.rows) {
			bool first = true;
			for (const Cell &c : r.cells) {
				const std::string &text = p.kind == Part::Kind::Strip && !c.tip.empty() ? c.tip : c.text;
				if (text.empty()) continue;
				if (!first) out += p.kind == Part::Kind::Facts ? ": " : ", ";
				put(text); first = false;
			}
			out += "\n";
		}
	}
	return out;
}

const std::vector<Maker> &MakerWindows()
{
	static const std::vector<Maker> LIST = {{Window::Inspect, "Inspector", MakeInspect}, {Window::Speeds, "How long everything takes", [](const World &, const Ask &ask) { return MakeSpeeds(PaceNow(), ask); }}};
	return LIST;
}

} // namespace rvui
