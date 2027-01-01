// Riverfold: the window for the orders of a vehicle, and the tool that puts what you click on into them.
#include "garage.h"
#include "toolkit.h"
#include "rv/forecast.h"
#include "rvui/likes.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;
using Ask = rvui::Ask;
using Row = rvui::Row;
using Asks = rv::Ask;                      ///< What a question in the orders is about.

static constexpr int MOST_ORDERS = 200;
static constexpr bool REFIT_AT_STATIONS = true; ///< The rules carry out Order::refit at a station too.
static constexpr size_t MOST_OPTIONS = 300; ///< In one menu.

/* ---------------------------------------------------------------- Lists. Questions keep pointing at the same order. */

static void Repoint(std::vector<Order> &list, const rv::SafeFunction<int(int)> &to) { for (Order &o : list) if (o.kind == OrderKind::If) o.jump = std::max(0, to(o.jump)); }
static std::vector<Order> With(std::vector<Order> list, int at, const Order &o)
{
	Repoint(list, [at](int j) { return j >= at ? j + 1 : j; });
	list.insert(list.begin() + at, o);
	return list;
}
static std::vector<Order> Without(std::vector<Order> list, int at)
{
	list.erase(list.begin() + at);
	Repoint(list, [&](int j) { return j > at ? j - 1 : std::min(j, int(list.size()) - 1); });
	return list;
}
static std::vector<Order> Moved(std::vector<Order> list, int from, int to)
{
	const Order o = list[size_t(from)];
	list.erase(list.begin() + from);
	list.insert(list.begin() + to, o);
	Repoint(list, [=](int j) { return j == from ? to : from < to && j > from && j <= to ? j - 1 : to < from && j >= to && j < from ? j + 1 : j; });
	return list;
}

/** A new order for a station, as the player likes it. */
static Order NewStop(const Ask &ask, Kind kind, uint32_t station)
{
	Order o;
	o.target = station;
	if (!ask.taste) return o;
	const NewOrders &like = ask.taste->orders;
	o.load = like.load < Loading::COUNT ? like.load : Loading::Available;
	if (kind == Kind::Train) { o.calls = like.calls; o.place = std::min<uint8_t>(like.place, 2); }
	return o;
}

/** Where an order goes. Nothing for a question and the nearest depot, and for what is gone. */
std::optional<Vec3> GoalOf(const World &w, Kind kind, const Order &o)
{
	auto flat = [&](Vec2 p) { return Vec3{p.x, p.y, 0}; };
	if (o.kind == OrderKind::Station) {
		if (o.berth) { const Layout &plan = *w.Stops()->Plan(); if (auto b = plan.berths.find(o.berth); b != plan.berths.end() && !b->second.line.empty()) return flat(b->second.line[b->second.line.size() / 2]); }
		auto s = w.Stops()->all.find(o.target);
		if (s == w.Stops()->all.end()) return std::nullopt;
		return flat({Metres(s->second.x), Metres(s->second.y)});
	}
	if (o.kind == OrderKind::Depot) {
		if (kind == Kind::Train) { auto &all = w.Rail()->Plan()->depots; if (auto d = all.find(o.target); d != all.end()) return d->second.p; }
		if (kind == Kind::Road) { auto &all = w.Roads()->Plan()->yards; if (auto d = all.find(o.target); d != all.end()) return d->second.p; }
		if (kind == Kind::Ship) { auto &all = w.Fleet()->Harbour()->yards; if (auto d = all.find(o.target); d != all.end()) return flat(d->second.Gate()); }
		if (kind == Kind::Plane) { auto &all = w.Stops()->Plan()->slabs; if (auto b = all.find(o.target); b != all.end() && b->second.field.hangars) return flat(b->second.At(b->second.Length() / 2).XY()); }
	}
	if (o.kind == OrderKind::Waypoint) {
		auto on = [&](uint32_t edge, double s) -> std::optional<Vec3> { const Edge *e = w.Net()->GetEdge(edge); if (!e) return std::nullopt; return e->At(s); };
		if (kind == Kind::Train) { auto &all = w.Rail()->Plan()->waypoints; if (auto p = all.find(o.target); p != all.end()) return on(p->second.edge, p->second.s); }
		if (kind == Kind::Road) { auto &all = w.Roads()->Plan()->points; if (auto p = all.find(o.target); p != all.end()) return on(p->second.edge, p->second.s); }
		if (kind == Kind::Ship) { auto &all = w.Fleet()->Harbour()->buoys; if (auto p = all.find(o.target); p != all.end()) return flat(p->second.p); }
		if (kind == Kind::Plane) { auto &all = w.Air()->points; if (auto p = all.find(o.target); p != all.end()) return flat({Metres(p->second.x), Metres(p->second.y)}); }
	}
	return std::nullopt;
}

/** All points of a kind that a company may use, with their places. */
std::vector<Beacon> BeaconsOf(const World &w, Kind kind, uint8_t company)
{
	std::vector<Beacon> out;
	auto add = [&](uint32_t id, uint8_t owner, const std::string &name) {
		if (owner && owner != company) return;
		Order o;
		o.kind = OrderKind::Waypoint; o.target = id;
		if (auto p = GoalOf(w, kind, o)) out.push_back({id, name, p->XY()});
	};
	if (kind == Kind::Train) for (auto &[id, p] : w.Rail()->Plan()->waypoints) add(id, p.company, p.name);
	if (kind == Kind::Road) for (auto &[id, p] : w.Roads()->Plan()->points) add(id, p.company, p.name);
	if (kind == Kind::Ship) for (auto &[id, p] : w.Fleet()->Harbour()->buoys) add(id, 0, p.name);
	if (kind == Kind::Plane) for (auto &[id, p] : w.Air()->points) add(id, p.company, p.name);
	return out;
}
static std::string Capital(std::string text) { if (!text.empty() && text[0] >= 'a' && text[0] <= 'z') text[0] = char(text[0] - 'a' + 'A'); return text; }
static const char *PointWord(Kind kind) { return kind == Kind::Ship ? "buoy" : "waypoint"; }
static const char *BerthWord(Kind kind) { return kind == Kind::Train ? "platform" : kind == Kind::Road ? "stop" : kind == Kind::Ship ? "dock" : "stand"; }
/** The places of a station where this vehicle can stop. Their numbers count from 1. */
static std::vector<uint32_t> BerthsOf(const World &w, Kind kind, const Unit &u, uint32_t station)
{
	std::vector<uint32_t> out;
	const Dispatch &all = AllOf(w, kind);
	for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.station == station && all.StopsAt(u, b.kind)) out.push_back(id);
	return out;
}
static std::string BerthName(Kind kind, const std::vector<uint32_t> &berths, uint32_t berth)
{
	auto at = std::find(berths.begin(), berths.end(), berth);
	return at == berths.end() ? std::string("a ") + BerthWord(kind) + " that is gone" : std::string(BerthWord(kind)) + " " + Count(at - berths.begin() + 1);
}

/* ---------------------------------------------------------------- Words */

static const char *const LOADS[] = {"Load what waits", "Wait until all is full", "Wait until one cargo is full", "Load nothing"};
static const char *const LOAD_ICONS[] = {"Load", "FullLoad", "FullLoad", "Closed"};
static const char *const UNLOADS[] = {"Deliver what is wanted", "Unload everything", "Unload for others", "Keep all on board"};
static const char *const UNLOAD_ICONS[] = {"Unload", "Unload", "Transfer", "Locked"};
static_assert(std::size(LOADS) == size_t(Loading::COUNT) && std::size(UNLOADS) == size_t(Unloading::COUNT));

static const char *const WHERE[] = {"Near the beginning", "In the middle", "At the far end"}, *const WHERE_ICONS[] = {"Back", "Station", "Next"};

/** What it does there, in a few words. The usual things are not told. */
static std::string DoesThere(const World &w, Kind kind, const Unit &u, const Order &o)
{
	std::string out;
	auto add = [&](const std::string &x) { out += out.empty() ? x : ", " + Lower(x); };
	if (o.kind == OrderKind::Station) {
		if (o.pass) add("Goes through without stopping");
		else {
			if (o.load != Loading::Available) add(LOADS[size_t(o.load)]);
			if (o.unload != Unloading::Accepted) add(UNLOADS[size_t(o.unload)]);
			if (o.even) add("Keeps even distances");
			if (o.any) add("Takes whatever waits");
			if (o.refit != NOTHING) add("Changes for " + Lower(NameOf(o.refit)));
			if (kind == Kind::Train && o.place != 1) add(o.place ? "Stops far on the platform" : "Stops near the beginning");
			if (kind == Kind::Train && o.turn != Side::Choose) add(o.turn == Side::Turn ? "Turns round" : "Goes on through");
		}
		if (o.berth) add("Only at " + BerthName(kind, BerthsOf(w, kind, u, o.target), o.berth));
		if (o.calls) add("Stops at own stations on the way");
	} else if (o.kind == OrderKind::Depot || o.kind == OrderKind::NearestDepot) {
		add(o.stay ? "Stops there" : o.only_due ? "Only when a service is due" : "A service");
		if (o.stay && o.only_due) add("Only when a service is due");
		if (o.even) add("Keeps even distances");
		if (o.refit != NOTHING) add("Changes for " + Lower(NameOf(o.refit)));
	} else if (o.kind == OrderKind::Waypoint) add("Goes over it");
	if (o.most_kmh > 0 && (kind == Kind::Train || kind == Kind::Plane)) add("At most " + Count(o.most_kmh) + " km/h on the way");
	return out;
}
static const char *IconOf(const Order &o, Kind kind)
{
	switch (o.kind) {
		case OrderKind::Station: return o.pass ? "Next" : kind == Kind::Plane ? "Airport" : kind == Kind::Ship ? "Dock" : "Station";
		case OrderKind::Waypoint: return kind == Kind::Ship ? "Buoy" : "Waypoint";
		case OrderKind::If: return "Condition";
		default: return kind == Kind::Ship ? "Shipyard" : "Depot";
	}
}

/** The most important of the other things that it does there. Empty: only the usual ones. */
static const char *AlsoIcon(const Order &o, Kind kind)
{
	if (o.kind == OrderKind::If || (o.kind == OrderKind::Station && o.pass)) return "";
	if (o.stay) return "Halt";
	if (o.refit != NOTHING || o.any) return "Refit";
	if (o.only_due) return "Service";
	if (o.berth && o.kind == OrderKind::Station) return "Place";
	if (kind == Kind::Train && o.kind == OrderKind::Station && o.turn != Side::Choose) return o.turn == Side::Turn ? "TurnRound" : "Next";
	if (o.even) return "Clock";
	if (o.calls) return "List";
	return o.most_kmh > 0 && (kind == Kind::Train || kind == Kind::Plane) ? "Speed" : "";
}

/** What a question can be about, and which values make sense. */
struct Query { Asks ask; const char *icon, *text; int32_t least, most, step, usual; Measure measure; };
static const Query QUERIES[] = {
	{Asks::Always, "Next", "Always go on there", 0, 0, 1, 0, Measure::None},
	{Asks::Full, "FullLoad", "How full it is", 0, 100, 5, 50, Measure::Percent},
	{Asks::Reliability, "Broken", "Its reliability now", 0, 100, 5, 60, Measure::Percent},
	{Asks::BestReliability, "Service", "Its best reliability", 0, 100, 5, 60, Measure::Percent},
	{Asks::Speed, "Speed", "Its top speed", 0, 1000, 10, 100, Measure::Speed},
	{Asks::Age, "Age", "Its age", 0, 100, 1, 10, Measure::Years},
	{Asks::YearsLeft, "Renew", "How many years it has left", 0, 100, 1, 2, Measure::Years},
	{Asks::ServiceDue, "ToDepot", "Whether a service is due", 0, 0, 1, 0, Measure::None},
};
static_assert(std::size(QUERIES) == size_t(Asks::COUNT));
static const Query &QueryOf(Asks ask) { for (const Query &q : QUERIES) if (q.ask == ask) return q; return QUERIES[0]; }

/** A question in as few words as possible, for a narrow column. */
static std::string Briefly(const Order &o)
{
	static const char *const WHAT[] = {"Load", "Reliability", "Top speed", "Age", "Years left", "", "", "Best reliability"}, *const UNIT[] = {"%", "%", " km/h", "", "", "", "", "%"};
	static_assert(std::size(WHAT) == size_t(Asks::COUNT) && std::size(UNIT) == size_t(Asks::COUNT));
	const std::string to = "to " + Count(o.jump + 1);
	if (o.ask == Asks::Always) return "Always " + to;
	if (o.ask == Asks::ServiceDue) return (o.less ? "No service due: " : "Service due: ") + to;
	return std::string(WHAT[size_t(o.ask)]) + (o.less ? " below " : " from ") + Count(o.value) + UNIT[size_t(o.ask)] + ": " + to;
}

/* ---------------------------------------------------------------- The window */

namespace {
/** Only these refuse goals: too far, a short runway, a shallow dock, no way by water. */
bool Picky(Kind kind) { return kind == Kind::Plane || kind == Kind::Ship; }
/** Makes the buttons that change the list. Everything that a click needs later is copied. */
struct Desk {
	const World &w;
	const Ask &ask;
	const Unit &u;
	const Dispatch &all;
	const Eyes &eyes;
	Kind kind;
	std::vector<Order> orders;
	int chosen = -1;                       ///< Its place, or -1.
	std::string wreck, full;

	int End() const { return this->chosen >= 0 ? this->chosen + 1 : int(this->orders.size()); } ///< Where a new one comes.
	/** @param chosen The place of the order that is chosen after it, or -1. */
	Act Set(std::vector<Order> now, int then) const
	{
		Act a = Send(this->ask, {Tell(this->ask, this->kind, SetOrders{this->u.id, std::move(now), SealOf(this->orders)})});
		Ask to = this->ask;
		to.other = uint32_t(then + 1);
		if (to.other != this->ask.other) a.go = to;
		return a;
	}
	/** A click that changes the chosen order. */
	Act Change(const rv::SafeFunction<void(Order &)> &how) const { std::vector<Order> now = this->orders; how(now[size_t(this->chosen)]); return this->Set(std::move(now), this->chosen); }
	Button Switch(int32_t id, const char *icon, std::string text, std::string tip, bool now, const rv::SafeFunction<void(Order &)> &how) const { Button b = Press(id, icon, std::move(text), std::move(tip), this->Change(how)); b.pressed = now; return Grey(b, this->wreck); }
	/** A menu. The act of each option is made at once, so that nothing of this desk is needed later. */
	Button Menu(int32_t id, const char *icon, std::string text, std::string tip, std::string question, std::vector<Option> options, const rv::SafeFunction<void(Order &, int64_t)> &how) const
	{
		Input in;
		in.need = Need::Pick; in.question = std::move(question); in.options = std::move(options);
		return Grey(Press(id, icon, std::move(text), std::move(tip), in, [ask = this->ask, kind = this->kind, unit = this->u.id, orders = this->orders, at = this->chosen, how](const Given &g) { std::vector<Order> now = orders; how(now[size_t(at)], g.number); return Send(ask, {Tell(ask, kind, SetOrders{unit, now, SealOf(orders)})}); }), this->wreck);
	}
	Button Number(int32_t id, const char *icon, std::string text, std::string tip, std::string question, int64_t value, int64_t least, int64_t most, int64_t step, Measure measure, const rv::SafeFunction<void(Order &, int64_t)> &how) const
	{
		Input in;
		in.need = Need::Number; in.question = std::move(question); in.number = std::clamp(value, least, most); in.least = least; in.most = most; in.step = step; in.measure = measure;
		return Grey(Press(id, icon, std::move(text), std::move(tip), in, [ask = this->ask, kind = this->kind, unit = this->u.id, orders = this->orders, at = this->chosen, how, least, most](const Given &g) { std::vector<Order> now = orders; how(now[size_t(at)], std::clamp(g.number, least, most)); return Send(ask, {Tell(ask, kind, SetOrders{unit, now, SealOf(orders)})}); }), this->wreck);
	}
	/** A menu that puts a new order into the list. */
	Button Add(int32_t id, const char *icon, std::string text, std::string tip, std::string question, std::vector<Option> options, const rv::SafeFunction<Order(int64_t)> &make, const std::string &none) const
	{
		Input in;
		in.need = Need::Pick; in.question = std::move(question);
		for (Option &o : options) if (o.enabled) {
			if (!Picky(this->kind)) break;
			if (std::string why = this->all.WhyNot(this->u.id, With(this->orders, this->End(), make(o.value)), this->eyes.scene); !why.empty()) { o.enabled = false; o.why = why; }
		}
		in.options = std::move(options);
		const bool empty = in.options.empty();
		Button b = Press(id, icon, std::move(text), std::move(tip), in, [desk = this->orders, at = this->End(), ask = this->ask, kind = this->kind, unit = this->u.id, make](const Given &g) {
			Act a = Send(ask, {Tell(ask, kind, SetOrders{unit, With(desk, at, make(g.number)), SealOf(desk)})});
			a.go = ask; a.go->other = uint32_t(at + 1);
			return a;
		});
		return Grey(Grey(Grey(b, this->wreck), this->full), empty ? none : "");
	}
	/** Names with places as options, the nearest first. */
	std::vector<Option> Near(std::vector<Beacon> all, const char *icon) const
	{
		Vec2 from = PlaceOf(this->w, this->kind, this->u);
		for (int i = this->End() - 1; i >= 0; i--) if (auto p = GoalOf(this->w, this->kind, this->orders[size_t(i)])) { from = p->XY(); break; }
		std::stable_sort(all.begin(), all.end(), [&](const Beacon &a, const Beacon &b) { return (a.p - from).Length() < (b.p - from).Length(); });
		std::vector<Option> out;
		for (Beacon &p : all) if (out.size() < MOST_OPTIONS) out.push_back({p.id, icon, p.name + ", " + Long((p.p - from).Length())});
		return out;
	}
};
}

/** It stands still, and has somewhere to go: then it can start from here too, so that nobody looks for that button in another window. */
static std::optional<Button> Starts(const Ask &ask, Kind kind, const Unit &u, size_t orders)
{
	if (!u.stopped || orders < 2) return {};
	Act a = Send(ask, {Tell(ask, kind, RunTrain{u.id, true})});
	a.put_away = Window::AddOrders;
	Button b = Press(20, "Start", "Start", "Let it drive", std::move(a));
	b.shape = Shape::Main;
	Grey(b, u.state == TrainState::Crashed ? "It is wrecked." : "");
	if (kind == Kind::Train) Grey(b, static_cast<const RealTrain &>(u).WhyNot());
	return b;
}
/** The stations where it can halt. A yard has rails for trams or none. */
static std::set<uint32_t> Served(const Desk &d)
{
	std::set<uint32_t> out;
	const bool tram = d.kind == Kind::Road && static_cast<const RoadVehicle &>(d.u).Model().tram;
	for (auto &[id, b] : d.w.Stops()->Plan()->berths) if (d.all.StopsAt(d.u, b.kind) && (d.kind != Kind::Road || !b.yard || b.rails == tram)) out.insert(b.station);
	return out;
}
static Part Adding(const Desk &d)
{
	const std::string shed = ShedWord(d.kind), point = PointWord(d.kind);
	Part p;
	p.kind = Part::Kind::Buttons;
	Ask tool = d.ask;
	tool.window = Window::AddOrders; tool.other = uint32_t(d.End() + 1); tool.filter.clear(); tool.picked.clear();
	Button click = Press(1, "Station", "Add stops", std::string("Click one after another on the map: stations, ") + (d.kind == Kind::Ship ? "buoys and shipyards" : "waypoints and depots") + (d.chosen >= 0 ? ". They come after the chosen order" : ""), Go(tool));
	click.badge = "Plus"; click.shape = Shape::Main;
	p.buttons.push_back(Grey(Grey(click, d.wreck), d.full));

	std::vector<Beacon> stops;
	for (uint32_t id : Served(d)) if (auto s = d.w.Stops()->all.find(id); s != d.w.Stops()->all.end() && d.w.Stops()->MayStop(id, d.ask.company)) stops.push_back({id, s->second.name, {Metres(s->second.x), Metres(s->second.y)}});
	Button list = d.Add(2, "List", "Station", "Choose a station by its name", "Which station? The nearest to the last stop come first", d.Near(std::move(stops), "Station"), [ask = d.ask, kind = d.kind](int64_t v) { return NewStop(ask, kind, uint32_t(v)); }, d.kind == Kind::Plane ? "There is no airport for it yet." : "There is no station for it yet.");
	list.badge = "Plus"; p.buttons.push_back(list);

	std::vector<Option> sheds{{-1, "Service", "The nearest " + shed + ", when a service is due"}, {-2, "Depot", "The nearest " + shed + ", always"}};
	std::vector<Beacon> own;
	const bool tram = d.kind == Kind::Road && static_cast<const RoadVehicle &>(d.u).Model().tram;
	for (const Shed &s : ShedsOf(d.w, d.kind, d.ask.company)) if (d.kind != Kind::Road || s.tram == tram) own.push_back({s.id, s.name, s.p});
	for (Option &o : d.Near(std::move(own), d.kind == Kind::Ship ? "Shipyard" : "Depot")) sheds.push_back(std::move(o));
	Button depot = d.Add(3, d.kind == Kind::Ship ? "Shipyard" : "Depot", d.kind == Kind::Ship ? "Shipyard" : d.kind == Kind::Plane ? "Hangar" : "Depot", "For a service, for another cargo, or to stay there", "Which " + shed + "?", std::move(sheds), [](int64_t v) { Order o; o.kind = v < 0 ? OrderKind::NearestDepot : OrderKind::Depot; o.target = v < 0 ? 0 : uint32_t(v); o.only_due = v == -1; return o; }, "");
	depot.badge = "Plus"; p.buttons.push_back(depot);

	Button way = d.Add(4, d.kind == Kind::Ship ? "Buoy" : "Waypoint", d.kind == Kind::Ship ? "Buoy" : "Waypoint", "It goes over that point on its way, without stopping", "Which " + point + "?", d.Near(BeaconsOf(d.w, d.kind, d.ask.company), d.kind == Kind::Ship ? "Buoy" : "Waypoint"), [](int64_t v) { Order o; o.kind = OrderKind::Waypoint; o.target = uint32_t(v); return o; }, d.kind == Kind::Plane ? "There are no points yet. Hold Ctrl and click on the map while you add stops." : "There is no " + point + " yet. Put one there with the tool Waypoints.");
	way.badge = "Plus"; p.buttons.push_back(way);

	std::vector<Option> what;
	for (const Query &q : QUERIES) what.push_back({int64_t(q.ask), q.icon, q.text});
	Button ask = d.Add(5, "Condition", "Question", "Go on with another order, depending on the answer", "What must it look at?", std::move(what), [](int64_t v) { Order o; o.kind = OrderKind::If; o.ask = Asks(v); const Query &q = QueryOf(o.ask); o.less = o.ask != Asks::ServiceDue; o.value = q.usual; return o; }, "");
	ask.badge = "Plus"; p.buttons.push_back(Grey(ask, d.orders.empty() ? "First add a stop. A question points at another order." : ""));
	if (auto start = Starts(d.ask, d.kind, d.u, d.orders.size())) p.buttons.push_back(std::move(*start));
	return p;
}

/** Other lists of the same company: to copy, or to share. */
static Button Take(const Desk &d, bool share)
{
	struct Other { const Unit *first; int many = 0; };
	std::map<uint32_t, Other> lists;
	Each(d.w, d.kind, d.ask.company, [&](Kind, const Unit &x) { if (x.list != d.u.list) { Other &o = lists[x.list]; if (!o.first) o.first = &x; o.many++; } });
	Input in;
	in.need = Need::Vehicle; in.number = int64_t(d.kind); in.question = std::string(share ? "Share" : "Copy") + " the orders of which " + Word(d.kind) + "? Click on it, or choose";
	std::vector<Item> items;
	for (auto &[id, o] : lists) {
		auto l = d.all.lists.find(id);
		if (l == d.all.lists.end() || l->second.orders.empty()) continue;
		std::string text = l->second.name.empty() ? o.first->name + (o.many > 1 ? " and " + Count(o.many - 1) + " more" : "") : l->second.name;
		int stops = 0;
		for (const Order &x : l->second.orders) if (x.kind == OrderKind::Station && stops < 2) text += (stops++ ? " and " : ": ") + d.all.NameOf(x, d.eyes.scene);
		items.push_back({o.first->id, 0, text});
	}
	std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return Natural(a.text) < Natural(b.text); });
	if (items.size() > MOST_OPTIONS) items.resize(MOST_OPTIONS);
	const std::set<uint32_t> serve = Served(d);
	for (Item &i : items) {
		Option o{int64_t(i.key), share ? "Shared" : "Copy", i.text};
		/* A bus with the stops of a truck would stand still. */
		if (const Unit *f = Find(d.w, d.kind, uint32_t(i.key))) for (const Order &x : rv::ItemOf(d.all.lists, f->list).orders) if (x.kind == OrderKind::Station && !serve.contains(x.target)) { o.enabled = false; o.why = d.all.NoStop(d.all.NameOf(x, d.eyes.scene)); }
		if (Picky(d.kind)) if (const Unit *f = Find(d.w, d.kind, uint32_t(i.key))) if (std::string why = d.all.WhyNot(d.u.id, rv::ItemOf(d.all.lists, f->list).orders, d.eyes.scene); !why.empty()) { o.enabled = false; o.why = why; }
		in.options.push_back(std::move(o));
	}
	const bool none = in.options.empty();
	Button b = Press(share ? 11 : 10, share ? "Shared" : "Copy", share ? "Share" : "Copy", share ? "One list for both. A change holds for all that share it" : "The same orders, in a list of its own", in, [ask = d.ask, kind = d.kind, id = d.u.id, share](const Given &g) {
		Act a = Send(ask, {Tell(ask, kind, UseOrders{id, g.id ? g.id : uint32_t(g.number), share})}, share ? "They share their orders now" : "Orders copied");
		a.go = ask; a.go->other = 0;
		return a;
	});
	return Grey(Grey(b, d.wreck), none ? std::string("No other ") + Word(d.kind) + " of yours has orders." : "");
}

static constexpr int64_t WHAT_WAITS = -1;  ///< In the menu of cargoes: Order::any.

static std::vector<Option> Cargos(const Desk &d, const Order &o)
{
	const Cargo now = o.any ? Cargo(0xFF) : o.refit;
	std::vector<Option> out{{int64_t(NOTHING), "Refit", "No change", true, "", now == NOTHING}};
	if (o.kind == OrderKind::Station) out.push_back({WHAT_WAITS, "Load", "Whatever waits there", o.load != Loading::Nothing, o.load == Loading::Nothing ? "It loads nothing there." : "", o.any});
	for (const Option &x : Refits(d.w, d.kind, d.u)) out.push_back({x.value, x.icon, NameOf(Cargo(x.value)), true, "", Cargo(x.value) == now});
	return out;
}

/** What the chosen order does there. */
static Part Choices(const Desk &d)
{
	const Order &o = d.orders[size_t(d.chosen)];
	const int n = int(d.orders.size());
	Part p;
	p.kind = Part::Kind::Buttons;
	p.title = "Order " + Count(d.chosen + 1) + ": " + d.all.NameOf(o, d.eyes.scene);
	auto menu = [](const char *const *icons, const char *const *texts, size_t count, size_t now) { std::vector<Option> out; for (size_t i = 0; i < count; i++) out.push_back({int64_t(i), icons[i], texts[i], true, "", i == now}); return out; };
	const bool train = d.kind == Kind::Train;
	auto refit = [&] {
		std::vector<Option> cargos = Cargos(d, o);
		const bool few = Refits(d.w, d.kind, d.u).size() < 2;
		Button b = d.Menu(36, "Refit", o.any ? "Whatever waits" : o.refit == NOTHING ? "Refit" : NameOf(o.refit), o.any ? "What is empty changes for the cargo that waits most there, of what its other stops take" : "Change it for another cargo there, each time", "Change it for which cargo?", std::move(cargos), [](Order &x, int64_t v) { x.any = v == WHAT_WAITS; x.refit = x.any ? NOTHING : Cargo(v); });
		return Grey(b, few ? "It can carry only one kind of cargo." : "");
	};
	auto speed = [&] {
		const int least = d.kind == Kind::Plane ? 60 : 5; // The rules take no less for aircraft.
		return d.Number(37, "Speed", o.most_kmh ? Count(o.most_kmh) + " km/h" : "Speed", "The highest speed on the way there", "At most how fast on the way there? 0: as fast as it can", o.most_kmh, 0, 1000, 5, Measure::Speed, [least](Order &x, int64_t v) { x.most_kmh = v <= 0 ? 0 : int32_t(std::max<int64_t>(v, least)); });
	};
	if (o.kind == OrderKind::Station) {
		const std::string through = o.pass ? "It does not stop there." : "";
		p.buttons.push_back(Grey(d.Menu(30, LOAD_ICONS[size_t(o.load)], LOADS[size_t(o.load)], "What it loads there, and whether it waits", "What must it load?", menu(LOAD_ICONS, LOADS, std::size(LOADS), size_t(o.load)), [](Order &x, int64_t v) { x.load = Loading(v); }), through));
		p.buttons.push_back(Grey(d.Menu(31, UNLOAD_ICONS[size_t(o.unload)], UNLOADS[size_t(o.unload)], "What happens with what it brings. For others: it waits there for the next vehicle", "What must it unload?", menu(UNLOAD_ICONS, UNLOADS, std::size(UNLOADS), size_t(o.unload)), [](Order &x, int64_t v) { x.unload = Unloading(v); }), through));
		p.buttons.push_back(d.Switch(32, "Next", "Don't stop", "It goes through this station without stopping", o.pass, [](Order &x) { x.pass = !x.pass; }));
		const std::vector<uint32_t> berths = BerthsOf(d.w, d.kind, d.u, o.target);
		std::vector<Option> places{{0, "Station", std::string("Any ") + BerthWord(d.kind), true, "", !o.berth}};
		for (size_t i = 0; i < berths.size(); i++) {
			const Berth &b = rv::ItemOf(d.w.Stops()->Plan()->berths, berths[i]);
			places.push_back({berths[i], "Place", Capital(BerthName(d.kind, berths, berths[i])) + (train ? ", " + Long(b.Length()) : ""), true, "", berths[i] == o.berth});
		}
		/* Aircraft choose their stand themselves. */
		if (d.kind != Kind::Plane) p.buttons.push_back(Grey(d.Menu(33, "Place", o.berth ? Capital(BerthName(d.kind, berths, o.berth)) : std::string("Any ") + BerthWord(d.kind), std::string("Always the same ") + BerthWord(d.kind) + ". Or hold Ctrl and click on it while you add stops", std::string("Which ") + BerthWord(d.kind) + "?", places, [](Order &x, int64_t v) { x.berth = uint32_t(v); }), berths.size() < 2 && !o.berth ? std::string("There is only one ") + BerthWord(d.kind) + "." : ""));
		if (train) {
			std::vector<Option> spots;
			for (size_t i = 0; i < 3; i++) spots.push_back({int64_t(i), WHERE_ICONS[i], WHERE[i], true, "", o.place == i});
			p.buttons.push_back(Grey(d.Menu(34, "Station", WHERE[std::min<size_t>(o.place, 2)], "Where it stands when the platform is longer than the train", "Where must it stop?", spots, [](Order &x, int64_t v) { x.place = uint8_t(v); }), through));
			static const char *const TURNS[] = {"As the way asks", "Turn round there", "Go on through"}, *const TURN_ICONS[] = {"Track", "TurnRound", "Next"};
			p.buttons.push_back(Grey(d.Menu(35, TURN_ICONS[size_t(o.turn)], TURNS[size_t(o.turn)], "In which direction it leaves", "How must it leave?", menu(TURN_ICONS, TURNS, 3, size_t(o.turn)), [](Order &x, int64_t v) { x.turn = Side(v); }), through));
			p.buttons.push_back(d.Switch(39, "List", "Also on the way", "It also stops at each own station on the way there", o.calls, [](Order &x) { x.calls = !x.calls; }));
		}
		p.buttons.push_back(Grey(d.Switch(38, "Clock", "Even distances", "It waits there until the one before it is far enough ahead", o.even, [](Order &x) { x.even = !x.even; }), through));
		if (REFIT_AT_STATIONS) p.buttons.push_back(Grey(refit(), through));
		if (train || d.kind == Kind::Plane) p.buttons.push_back(speed());
	} else if (o.kind == OrderKind::Depot || o.kind == OrderKind::NearestDepot) {
		p.buttons.push_back(d.Switch(40, "Service", "Only when due", "It skips this order when no service is due", o.only_due, [](Order &x) { x.only_due = !x.only_due; }));
		p.buttons.push_back(d.Switch(41, "Halt", "Stay there", "It stops there, until you start it again", o.stay, [](Order &x) { x.stay = !x.stay; }));
		p.buttons.push_back(d.Switch(38, "Clock", "Even distances", "It waits there until the one before it is far enough ahead", o.even, [](Order &x) { x.even = !x.even; }));
		p.buttons.push_back(refit());
		if (train || d.kind == Kind::Plane) p.buttons.push_back(speed());
	} else if (o.kind == OrderKind::Waypoint) {
		if (train || d.kind == Kind::Plane) p.buttons.push_back(speed());
	} else {
		const Query &q = QueryOf(o.ask);
		std::vector<Option> what;
		for (const Query &x : QUERIES) what.push_back({int64_t(x.ask), x.icon, x.text, true, "", x.ask == o.ask});
		p.buttons.push_back(d.Menu(42, q.icon, q.text, "What it looks at", "What must it look at?", std::move(what), [](Order &x, int64_t v) { const bool other = x.ask != Asks(v); x.ask = Asks(v); if (other) { x.value = QueryOf(x.ask).usual; x.less = x.ask != Asks::ServiceDue; } }));
		if (o.ask == Asks::ServiceDue) p.buttons.push_back(d.Switch(43, "Condition", o.less ? "Not due" : "Due", "Click for the other way round", false, [](Order &x) { x.less = !x.less; }));
		else if (o.ask != Asks::Always) {
			p.buttons.push_back(d.Switch(43, "Condition", o.less ? "Less than" : "At least", "Click for the other way round", false, [](Order &x) { x.less = !x.less; }));
			p.buttons.push_back(d.Number(44, "Edit", rvui::Number(o.value, q.measure == Measure::Percent ? Measure::Count : q.measure).text + (q.measure == Measure::Percent ? "%" : ""), "The value to compare with", std::string(q.text) + (o.less ? ": less than" : ": at least"), o.value, q.least, q.most, q.step, q.measure == Measure::Percent ? Measure::Count : q.measure, [](Order &x, int64_t v) { x.value = int32_t(v); }));
		}
		std::vector<Option> to;
		for (int i = 0; i < n; i++) { const Order &x = d.orders[size_t(i)]; const bool self = i == d.chosen; to.push_back({i, IconOf(x, d.kind), Count(i + 1) + ". " + d.all.NameOf(x, d.eyes.scene), !self, self ? "This is the question itself." : "", i == o.jump}); }
		p.buttons.push_back(Grey(d.Menu(45, "Next", "Order " + Count(o.jump + 1), "Where it goes on when the answer is yes", "With which order must it go on?", std::move(to), [](Order &x, int64_t v) { x.jump = int32_t(v); }), n < 2 ? "There is no other order." : ""));
	}
	Input in;
	in.need = Need::Number; in.question = "Which place in the list?"; in.number = d.chosen + 1; in.least = 1; in.most = n;
	p.buttons.push_back(Grey(Grey(Press(46, "Sort", "Move", "Give it another place in the list", in, [ask = d.ask, kind = d.kind, id = d.u.id, orders = d.orders, from = d.chosen, n](const Given &g) {
		const int to = int(std::clamp<int64_t>(g.number, 1, n)) - 1;
		Act a = Send(ask, {Tell(ask, kind, SetOrders{id, Moved(orders, from, to), SealOf(orders)})});
		a.go = ask; a.go->other = uint32_t(to + 1);
		return a;
	}), d.wreck), n < 2 ? "It is the only one." : ""));
	p.buttons.push_back(Grey(Grey(Press(47, "Copy", "Double", "The same order once more, after this one", d.Set(With(d.orders, d.chosen + 1, o), d.chosen + 1)), d.wreck), d.full));
	return p;
}

/** The chosen order stays chosen wherever it goes. */
static int Chosen(int chosen, int from, int at) { return chosen == from ? at : from < at && chosen > from && chosen <= at ? chosen - 1 : at < from && chosen >= at && chosen < from ? chosen + 1 : chosen; }
std::string MoveOrder(const World &w, const Ask &ask, int from, int to, Act &act)
{
	const Kind kind = Kind(ask.kind);
	const Unit *u = kind != Kind::All && kind < Kind::COUNT ? Find(w, kind, ask.about) : nullptr;
	if (!u || u->company != ask.company) return "It no longer exists.";
	if (u->state == TrainState::Crashed) return "It is wrecked.";
	const Dispatch &all = AllOf(w, kind);
	const auto l = all.lists.find(u->list);
	const int n = l == all.lists.end() ? 0 : int(l->second.orders.size());
	if (from < 0 || to < 0 || from >= n || to >= n) return "This order no longer exists.";
	std::vector<Order> now = Moved(l->second.orders, from, to);
	const Eyes eyes(w);
	if (const std::string why = all.WhyNot(u->id, now, eyes.scene); !why.empty()) return why;
	act = Send(ask, {Tell(ask, kind, SetOrders{u->id, std::move(now), SealOf(l->second.orders)})});
	if (ask.other) { act.go = ask; act.go->other = uint32_t(Chosen(int(ask.other) - 1, from, to) + 1); }
	return "";
}

/** How the line really does, beside what is possible. */
static std::vector<Part> Doing(const World &w, Kind kind, uint32_t list)
{
	Part p;
	p.kind = Part::Kind::Facts; p.title = "How this line does";
	const LineLook look = LookAtLine(w, kind == Kind::Train ? rv::Kind::Track : kind == Kind::Ship ? rv::Kind::Canal : rv::Kind::Road, list);
	if (!look.ok) return {};
	auto time = [](int32_t seconds) { return Clock(int64_t(std::llround(seconds / World::STEP))); };
	auto station = [&](uint32_t id) { auto s = w.Stops()->all.find(id); return s == w.Stops()->all.end() ? std::string("a stop that is gone") : s->second.name; };
	/* The legs stand in the tip: most players only want to know whether it runs well. */
	std::string legs;
	for (const LineLook::Leg &l : look.legs) if (l.real || l.expected) {
		legs += (legs.empty() ? "" : "\n") + station(l.from) + " to " + station(l.to) + ": " + (l.real ? time(l.real) : "not known yet") + (l.expected ? ", " + time(l.expected) + " with a free way" : "") + ", " + std::to_string(l.full) + "% full";
	}
	auto add = [&](const char *what, Cell c) { c.tip = legs; p.rows.push_back(Fact(what, std::move(c))); };
	if (look.real) add("One round", Say(time(look.real), look.expected && look.real > look.expected * 3 / 2 ? Tone::Warning : Tone::Normal));
	if (look.expected) add("With a free way", Say(time(look.expected)));
	if (look.room > 0) add("It can carry in a month", Number(double(look.room), Measure::Count));
	add("Earned, this year and last", Number(double(look.earned - look.cost), Measure::Money, look.earned < look.cost ? Tone::Bad : Tone::Normal));
	std::vector<Part> out{std::move(p)};
	if (!look.advice.empty()) { Part more; more.rows.push_back(Sentence(look.advice, Tone::Warning)); out.push_back(std::move(more)); }
	return out;
}

Sheet MakeOrders(const World &w, const Ask &ask)
{
	Sheet s;
	const Kind kind = Kind(ask.kind);
	s.back = About(ask, Window::Vehicle, kind, ask.about);
	const Unit *found = kind != Kind::All && kind < Kind::COUNT ? Find(w, kind, ask.about) : nullptr;
	if (!found || found->company != ask.company) { s.gone = true; return s; }
	const Unit &u = *found;
	const Dispatch &all = AllOf(w, kind);
	auto l = all.lists.find(u.list);
	if (l == all.lists.end()) { s.gone = true; return s; }
	const OrderList &list = l->second;
	const Eyes eyes(w);
	const int n = int(list.orders.size());
	Desk d{w, ask, u, all, eyes, kind, list.orders, ask.other >= 1 && ask.other <= uint32_t(n) ? int(ask.other) - 1 : -1, u.state == TrainState::Crashed ? "It is wrecked." : "", n >= MOST_ORDERS ? "A list can have at most 200 orders." : ""};
	std::vector<const Unit *> line;
	Each(w, kind, ask.company, [&](Kind, const Unit &x) { if (x.list == u.list) line.push_back(&x); });
	s.title = "Orders of " + (list.name.empty() ? line.size() > 1 ? u.name + " and " + Count(int64_t(line.size()) - 1) + " more" : u.name : list.name);
	s.icon = "Orders"; s.company = ask.company;

	Part now;
	now.rows.push_back(Sentence(u.name + ": " + StatusOf(eyes, kind, u), d.wreck.empty() ? Tone::Normal : Tone::Bad));
	uint32_t full = 0;
	if (const std::string no = NoRoom(w, kind, u, &full); !no.empty()) {
		now.rows.push_back(Sentence(no, Tone::Warning));
		now.rows.push_back(Sentence("Carry away what that works makes, add a stop at another works, or let it unload everything: then the cargo waits at the station and pays nothing yet."));
	}
	if (n) for (const std::string &odd : all.OddOf(list, eyes.scene)) now.rows.push_back(Sentence(odd, Tone::Warning));
	s.parts.push_back(std::move(now));
	s.parts.push_back(Adding(d));

	Part table;
	table.kind = Part::Kind::Table;
	table.empty = "It has no orders yet. Click on Add stops, and then on two stations.";
	table.columns = {Title(ask, 0, "", "100"), Title(ask, 0, "Order", "", false, true), Title(ask, 0, "", "MM", false, false, "What it loads there, when that is not as usual"), Title(ask, 0, "", "MM", false, false, "What it unloads there, when that is not as usual"), Title(ask, 0, "", "MM", false, false, "What else it does there")};
	table.total = n;
	const int32_t count = std::clamp(ask.count, 1, 500);
	table.from = std::clamp(ask.from, 0, std::max(0, n - count));
	s.from = table.from;
	for (int i = table.from; i < std::min(n, table.from + count); i++) {
		const Order &o = d.orders[size_t(i)];
		const bool here = i == u.order;
		Row r;
		r.key = uint64_t(i) + 1; r.picked = i == d.chosen;
		Cell number = Say(Count(i + 1), here ? Tone::Title : Tone::Dim);
		if (here) { number.icon = "Play"; number.tip = u.name + " is busy with this one"; }
		const std::string name = all.NameOf(o, eyes.scene);
		const std::optional<Vec3> goal = GoalOf(w, kind, o);
		const bool gone = o.kind != OrderKind::If && o.kind != OrderKind::NearestDepot && !goal;
		Cell where = Say(name, gone ? Tone::Bad : full && o.kind == OrderKind::Station && o.target == full ? Tone::Warning : here ? Tone::Title : Tone::Normal);
		where.text = Capital(where.text); where.icon = IconOf(o, kind);
		const std::string does = DoesThere(w, kind, u, o);
		where.tip = where.text + (does.empty() ? "" : ". " + does);
		if (o.kind == OrderKind::If) where.text = Briefly(o);
		Cell load, unload, also;
		if (o.kind == OrderKind::Station && !o.pass) {
			if (o.load != Loading::Available) { load.icon = LOAD_ICONS[size_t(o.load)]; load.tip = LOADS[size_t(o.load)]; }
			if (o.unload != Unloading::Accepted) { unload.icon = UNLOAD_ICONS[size_t(o.unload)]; unload.tip = UNLOADS[size_t(o.unload)]; }
		}
		also.icon = AlsoIcon(o, kind);
		if (*also.icon) also.tip = does;
		r.cells = {number, where, load, unload, also};
		Ask to = ask;
		to.other = i == d.chosen ? 0 : uint32_t(i + 1);
		r.act = Go(to);
		auto after = [&](int from, int at) { return Chosen(d.chosen, from, at); };
		r.buttons.push_back(Grey(Press(1, "SkipOrder", "", "Go on with this order now", Send(ask, {Tell(ask, kind, SkipTo{u.id, i})})), d.wreck));
		r.buttons.push_back(Grey(Grey(Press(2, "Up", "", "One place up", i ? d.Set(Moved(d.orders, i, i - 1), after(i, i - 1)) : Act{}), d.wreck), i ? "" : "It is the first one."));
		r.buttons.push_back(Grey(Grey(Press(3, "Down", "", "One place down", i + 1 < n ? d.Set(Moved(d.orders, i, i + 1), after(i, i + 1)) : Act{}), d.wreck), i + 1 < n ? "" : "It is the last one."));
		Act look;
		if (goal) look.look = Look{goal->XY(), 400};
		r.buttons.push_back(Grey(Press(4, "Look", "", "Show it on the map", look), goal ? "" : gone ? "It is gone." : "It has no place of its own."));
		Button away = Grey(Press(5, "Bin", "", "Take it out of the list", d.Set(Without(d.orders, i), d.chosen == i ? -1 : d.chosen > i ? d.chosen - 1 : d.chosen)), d.wreck);
		away.shape = Shape::Danger; r.buttons.push_back(away);
		table.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(table));
	if (d.chosen >= 0) s.parts.push_back(Choices(d));

	if (kind != Kind::Plane) for (Part &does : Doing(w, kind, u.list)) s.parts.push_back(std::move(does));

	Part more;
	more.kind = Part::Kind::Buttons; more.title = "The whole list";
	more.buttons.push_back(Take(d, false));
	more.buttons.push_back(Take(d, true));
	const std::string alone = line.size() < 2 ? "Nobody shares its orders." : "";
	Button own = Press(12, "Unlocked", "Own list", "It gets a copy, and no longer shares its orders with the others", Send(ask, {Tell(ask, kind, UseOrders{u.id, 0, false})}, "It has a list of its own now"));
	more.buttons.push_back(Grey(Grey(own, d.wreck), alone));
	more.buttons.push_back(Grey(Rename(ask, 13, list.name, "Name of this list of orders", [ask, kind, id = u.id](const std::string &name) { return Tell(ask, kind, NameOrders{id, name}); }), d.wreck));
	more.buttons.push_back(Press(14, "Timetable", "Timetable", "Times, and distances between the vehicles of a line", Go(About(ask, Window::Times, kind, u.id))));
	more.buttons.push_back(Grey(Grey(Press(15, "SkipOrder", "Next order", "Skip the order of now", Send(ask, {Tell(ask, kind, SkipTo{u.id, -1})})), d.wreck), n ? "" : "It has no orders."));
	Input sure;
	sure.need = Need::Sure; sure.question = line.size() > 1 ? "Take away all orders of these " + Count(int64_t(line.size())) + " " + Word(kind, true) + "?" : "Take away all orders of " + u.name + "?";
	Button clear = Press(16, "Bin", "Empty", "Take away all orders of this list", sure, [ask, kind, id = u.id, seen = SealOf(list.orders)](const Given &) { Act a = Send(ask, {Tell(ask, kind, SetOrders{id, {}, seen})}); a.go = ask; a.go->other = 0; return a; });
	clear.shape = Shape::Danger;
	more.buttons.push_back(Grey(Grey(clear, d.wreck), n ? "" : "It has no orders."));
	s.parts.push_back(std::move(more));

	if (line.size() > 1) {
		Part who;
		who.kind = Part::Kind::Strip; who.title = "Shared by " + Count(int64_t(line.size())) + " " + Word(kind, true);
		Row r;
		r.key = 1; r.cells.push_back(Say(""));
		for (const Unit *x : line) {
			if (r.cells.size() > 40) { r.cells.push_back(Say("and " + Count(int64_t(line.size()) - 40) + " more", Tone::Dim)); r.cells.back().key = 1; break; }
			Cell c = Say(x->name, x == &u ? Tone::Title : Tone::Normal);
			c.key = KeyOf(kind, x->id); c.act = Go(About(ask, Window::Vehicle, kind, x->id));
			r.cells.push_back(std::move(c));
		}
		who.rows.push_back(std::move(r));
		s.parts.push_back(std::move(who));
	}
	return s;
}

/* ---------------------------------------------------------------- On the map */

std::vector<Mark> Route(const World &w, const Ask &ask)
{
	std::vector<Mark> out;
	const Kind kind = Kind(ask.kind);
	const Unit *u = kind != Kind::All && kind < Kind::COUNT ? Find(w, kind, ask.about) : nullptr;
	if (!u) return out;
	auto l = AllOf(w, kind).lists.find(u->list);
	if (l == AllOf(w, kind).lists.end() || l->second.company != ask.company) return out;
	struct Stop { Vec3 p; const char *icon; std::string text; bool chosen; };
	std::vector<Stop> stops;
	for (size_t i = 0; i < l->second.orders.size(); i++) {
		const Order &o = l->second.orders[i];
		auto p = GoalOf(w, kind, o);
		if (!p) continue;
		const std::string number = Count(int64_t(i) + 1);
		const bool chosen = ask.window == Window::Orders && ask.other == i + 1;
		/* The same place twice gets one sign with both numbers. */
		auto same = std::find_if(stops.begin(), stops.end(), [&](const Stop &s) { return (s.p.XY() - p->XY()).Length() < 1; });
		if (same != stops.end()) { same->text += ", " + number; same->chosen |= chosen; }
		stops.push_back({*p, IconOf(o, kind), same != stops.end() ? "" : number, chosen});
	}
	for (size_t i = 0; i < stops.size() && stops.size() > 1; i++) {
		const Vec2 a = stops[i].p.XY(), b = stops[(i + 1) % stops.size()].p.XY();
		if ((b - a).Length() < 1 || (stops.size() == 2 && i == 1)) continue;
		Mark m;
		m.tone = Tone::Company; m.company = ask.company; m.arrows = stops.size() > 2; m.wide = 3;
		const int parts = std::clamp(int((b - a).Length() / 40), 1, 400); // Often enough to follow the hills.
		for (int k = 0; k <= parts; k++) { const Vec2 p = a + (b - a) * (double(k) / parts); m.points.push_back({p.x, p.y, 0}); }
		out.push_back(std::move(m));
	}
	for (const Stop &s : stops) if (!s.text.empty()) out.push_back(Spot(s.p, s.icon, s.chosen ? Tone::Warning : Tone::Company, s.text));
	for (Mark &m : out) if (m.tone == Tone::Company) m.company = ask.company;
	return out;
}

/** What a click here puts into the orders. */
void ClickOrder(const World &w, const Hand &h, Preview &p)
{
	const Ask &ask = h.ask;
	const Kind kind = Kind(ask.kind);
	const Unit *u = kind != Kind::All && kind < Kind::COUNT ? Find(w, kind, ask.about) : nullptr;
	const std::string what = "Add a stop";
	if (!u || u->company != ask.company) { p = Fail(what, "This vehicle is gone."); return; }
	const Dispatch &all = AllOf(w, kind);
	auto l = all.lists.find(u->list);
	if (l == all.lists.end()) { p = Fail(what, "This vehicle is gone."); return; }
	const std::vector<Order> &orders = l->second.orders;
	const int at = ask.other >= 1 ? std::min(int(ask.other) - 1, int(orders.size())) : int(orders.size());
	const Eyes eyes(w);

	/* The nearest thing. Something small must be clicked on more exactly. */
	Order best;
	double least = 1;
	bool any = false;
	const double small = std::clamp(h.far * 0.03, 15.0, 250.0), large = std::clamp(h.far * 0.06, 40.0, 400.0);
	auto look = [&](OrderKind what_kind, uint32_t id, double away, double reach) { if (away / reach >= least) return; least = away / reach; best = NewStop(ask, kind, id); if (what_kind != OrderKind::Station) { best = {}; best.kind = what_kind; best.target = id; } any = true; };
	const LayoutPtr plan = w.Stops()->Plan();
	uint32_t berth = 0;
	const uint32_t part = PartAt(*plan, h.at, 4);
	for (auto &[id, b] : plan->berths) {
		if (b.line.empty() || (b.line.front() - h.at).Length() > large + 1500 || !all.StopsAt(*u, b.kind)) continue;
		const double before = least;
		/* Its building, its platforms, its bays and the whole airfield are the station too. */
		const double away = part && plan->slabs.contains(part) && rv::ItemOf(plan->slabs, part).station == b.station ? std::min(b.Distance(h.at), 5.0) : b.Distance(h.at);
		look(OrderKind::Station, b.station, away, large);
		if (least < before) berth = id;
	}
	const double stop = least;
	for (const Beacon &x : BeaconsOf(w, kind, ask.company)) look(OrderKind::Waypoint, x.id, (x.p - h.at).Length(), small);
	const bool tram = kind == Kind::Road && static_cast<const RoadVehicle &>(*u).Model().tram;
	for (const Shed &x : ShedsOf(w, kind, ask.company)) if ((kind != Kind::Road || x.tram == tram) && kind != Kind::Plane) look(OrderKind::Depot, x.id, (x.p - h.at).Length(), small);

	p.marks = Route(w, ask);
	if (h.other && kind == Kind::Plane) {
		/* A new point in the air. */
		p.shown = true; p.what = "A new point for aircraft, as order " + Count(at + 1);
		p.marks.push_back(Spot({h.at.x, h.at.y, 0}, "Waypoint", Tone::Good, Count(at + 1)));
		if (w.Map() && !w.Map()->Inside(h.at.x, h.at.y)) p.problem = "This is beyond the edge of the map.";
		for (auto &[id, x] : w.Air()->points) if ((Vec2{Metres(x.x), Metres(x.y)} - h.at).Length() < tune::POINT_APART) p.problem = "There is a point here already. Click on it without Ctrl.";
		if (orders.size() >= size_t(MOST_ORDERS)) p.problem = "A list can have at most 200 orders.";
		if (!p.problem.empty()) return;
		p.ok = true;
		Act a = Send(ask, {By(ask, PlaneCommand{PutPoint{Mm(h.at.x), Mm(h.at.y)}})});
		a.with_new = [ask, orders, at, unit = u->id](uint32_t id) { Order o; o.kind = OrderKind::Waypoint; o.target = id; return std::vector<Command>{Tell(ask, Kind::Plane, SetOrders{unit, With(orders, at, o), SealOf(orders)})}; };
		a.go = ask; a.go->other = uint32_t(at + 2); a.calm = true;
		p.act = a;
		return;
	}
	if (!any) {
		p.shown = true; p.what = what;
		p.problem = kind == Kind::Plane ? "Click on an airport or on a point. Ctrl and a click puts a new point there." : kind == Kind::Ship ? "Click on a dock, a buoy or a shipyard." : std::string("Click on a ") + (kind == Kind::Train ? "station" : "stop") + ", a waypoint or a depot.";
		return;
	}
	if (best.kind == OrderKind::Station && h.other && least == stop) best.berth = berth;
	p.shown = true;
	p.what = all.NameOf(best, eyes.scene) + ", as order " + Count(at + 1);
	if (best.berth) p.facts.push_back(Fact("Only", Say(BerthName(kind, BerthsOf(w, kind, *u, best.target), best.berth))));
	if (best.kind == OrderKind::Station) if (const std::string there = DoesThere(w, kind, *u, best); !there.empty()) p.facts.push_back(Fact("There", Say(there)));
	const auto g = GoalOf(w, kind, best);
	if (g) p.marks.push_back(Spot(*g, IconOf(best, kind), Tone::Good, Count(at + 1)));
	/* A slow vehicle on a long way: say what is left of the price, before the player waits a year for it. */
	int from = at - 1;
	while (from >= 0 && orders[size_t(from)].kind != OrderKind::Station) from--;
	const std::vector<uint16_t> models = ModelsIn(kind, *u);
	const int32_t kmh = kind == Kind::Train ? u->kmh : models.empty() ? 0 : ModelOf(kind, models[0]).kmh;
	if (const Cargo cargo = KindOf(*u); g && best.kind == OrderKind::Station && from >= 0 && kmh > 0 && Known(cargo) && cargo != NOTHING) if (const auto start = GoalOf(w, kind, orders[size_t(from)])) {
		const double far = (g->XY() - start->XY()).Length();
		const int64_t ticks = int64_t(far / (kmh / 3.6) * 20);
		const int32_t left = PriceShare(cargo, int32_t(far), ticks) / 10;
		if (left < 75) p.facts.push_back(Fact("A long way", Say("At least " + Count(std::max<int64_t>(ticks / World::MONTH, 1)) + " months. Then " + Count(left) + "% of the full price is left", Tone::Warning)));
	}
	if (at > 0 && orders[size_t(at) - 1].kind == best.kind && orders[size_t(at) - 1].target == best.target) p.problem = "This is already the order before it.";
	else if (std::string why = all.WhyNot(u->id, With(orders, at, best), eyes.scene); !why.empty()) p.problem = why;
	if (!p.problem.empty()) return;
	p.ok = true;
	Act a = Send(ask, {Tell(ask, kind, SetOrders{u->id, With(orders, at, best), SealOf(orders)})});
	a.go = ask; a.go->other = uint32_t(at + 2); a.calm = true;
	p.act = a;
}

static Sheet AddPanel(const World &w, const Ask &ask)
{
	const Kind kind = Kind(ask.kind);
	Ask under = ask;
	under.window = Window::Orders; under.other = 0;
	Sheet full = MakeOrders(w, under), s;
	if (full.gone) return full;
	const int n = int(rv::ItemOf(AllOf(w, kind).lists, Find(w, kind, ask.about)->list).orders.size());
	const int at = ask.other >= 1 ? std::min(int(ask.other) - 1, n) : n;
	s.title = full.title; s.icon = "Orders"; s.company = ask.company;
	if (at > 0) under.other = uint32_t(at);
	s.back = under;
	Part done;
	done.kind = Part::Kind::Buttons;
	Button b = Press(1, "Check", "Ready", "Back to the orders", Go(under));
	b.shape = Shape::Main;
	done.buttons.push_back(b);
	if (auto start = Starts(under, kind, *Find(w, kind, ask.about), size_t(n))) done.buttons.push_back(std::move(*start));
	s.parts.push_back(std::move(done));
	for (Part &p : full.parts) if (p.kind == Part::Kind::Table) { for (Row &r : p.rows) { r.buttons.clear(); r.act.reset(); r.picked = int(r.key) == at; } s.from = p.from; s.parts.push_back(std::move(p)); }
	Part help;
	help.rows = {Sentence(at < n ? "The next one comes after order " + Count(at) + "." : "Click on stops one after another. Escape when you are ready.", Tone::Dim),
		Sentence(kind == Kind::Plane ? "Ctrl and a click puts a new point on the map, to fly over." : std::string("Ctrl and a click takes only that ") + BerthWord(kind) + ".", Tone::Dim)};
	s.parts.push_back(std::move(help));
	if (ask.taste) { Part like; like.kind = Part::Kind::Buttons; like.title = "What a new stop does"; like.buttons = OrderLikes(ask, ask.kind); s.parts.push_back(std::move(like)); }
	return s;
}

std::vector<Button> OrderLikes(const Ask &ask, uint8_t kind)
{
	std::vector<Button> out;
	if (!ask.taste) return out;
	const Taste now = *ask.taste;
	const size_t load = std::min<size_t>(size_t(now.orders.load), std::size(LOADS) - 1), place = std::min<size_t>(now.orders.place, 2);
	auto pick = [&](int32_t id, const char *const *icons, const char *const *texts, size_t count, size_t is, const char *tip, const char *question, auto put) {
		Input in;
		in.need = Need::Pick; in.question = question;
		for (size_t i = 0; i < count; i++) in.options.push_back({int64_t(i), icons[i], texts[i], true, "", i == is});
		out.push_back(Press(id, icons[is], texts[is], tip, in, [now, put, count](const Given &g) { Act a; a.taste = now; put(a.taste->orders, std::clamp<int64_t>(g.number, 0, int64_t(count) - 1)); return a; }));
	};
	pick(60, LOAD_ICONS, LOADS, std::size(LOADS), load, "What a new stop loads. Orders that are there already don't change", "What must a new stop load?", [](NewOrders &x, int64_t v) { x.load = Loading(v); });
	if (Kind(kind) != Kind::Train && Kind(kind) != Kind::All) return out;
	pick(61, WHERE_ICONS, WHERE, std::size(WHERE), place, "Where a train stands at a new stop when the platform is longer", "Where must trains stop?", [](NewOrders &x, int64_t v) { x.place = uint8_t(v); });
	Act calls;
	calls.taste = now; calls.taste->orders.calls = !now.orders.calls;
	Button b = Press(62, "List", "Also on the way", "Trains with a new stop also stop at each own station on the way there", calls);
	b.pressed = now.orders.calls;
	out.push_back(b);
	return out;
}

const std::vector<Kit> &OrderKits()
{
	static const std::vector<Kit> LIST = {{Window::AddOrders, "Add stops", "Orders", "Click on stops, and they come into the orders", Kit::Grip::Click, nullptr, AddPanel, [](const Ground &g, const Terrain &, const Hand &) { return g.ready; }}};
	return LIST;
}

} // namespace rvui
