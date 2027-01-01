// Riverfold: what a new player does next, in one sentence. See rvui/first.h.
#include "garage.h"
#include "toolkit.h"
#include "rvui/first.h"
#include "rvui/lessons.h"
#include "rv/harbour.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;
using At = NextStep::At;

namespace {

/** The sort of line. It only changes the words. */
enum class Sort : uint8_t { Bus, Truck, Tram, Train, Ship, Plane };
Kind KindFor(Sort s) { return s == Sort::Train ? Kind::Train : s == Sort::Ship ? Kind::Ship : s == Sort::Plane ? Kind::Plane : Kind::Road; }
StopKind HaltFor(Sort s) { return s == Sort::Train ? StopKind::Rail : s == Sort::Truck ? StopKind::Truck : s == Sort::Ship ? StopKind::Dock : s == Sort::Plane ? StopKind::Air : StopKind::Bus; }
Sort SortFor(Lesson l) { return l == Lesson::Freight ? Sort::Truck : l == Lesson::Railway ? Sort::Train : l == Lesson::Ship ? Sort::Ship : l == Lesson::Aircraft ? Sort::Plane : Sort::Bus; }
Window BarFor(Sort s) { return s == Sort::Train ? Window::RailBar : s == Sort::Tram ? Window::TramBar : s == Sort::Ship ? Window::WaterBar : s == Sort::Plane ? Window::AirBar : Window::RoadBar; }
const Ask *Open(const std::vector<Ask> &open, Window window) { for (size_t i = open.size(); i-- > 0;) if (open[i].window == window) return &open[i]; return nullptr; }
/** A button of a bar that puts its tool in the hand. */
rv::SafeFunction<bool(const Act &)> Tool(BarItem item) { return [item](const Act &a) { return a.commands.empty() && a.go && a.go->about == uint32_t(item) && IsTool(a.go->window) && a.go->kind == 0; }; }
rv::SafeFunction<bool(const Act &)> Goes(Window window, uint32_t about) { return [window, about](const Act &a) { return a.commands.empty() && a.go && a.go->window == window && a.go->about == about; }; }
bool Buys(const Act &a)
{
	for (const Command &c : a.commands) {
		if (const auto *t = std::get_if<TrainCommand>(&c.what); t && std::holds_alternative<BuyTrain>(*t)) return true;
		if (const auto *t = std::get_if<TrafficCommand>(&c.what); t && std::holds_alternative<BuyRoad>(*t)) return true;
		if (const auto *t = std::get_if<ShipCommand>(&c.what); t && std::holds_alternative<BuyShip>(*t)) return true;
		if (const auto *t = std::get_if<PlaneCommand>(&c.what); t && std::holds_alternative<BuyPlane>(*t)) return true;
	}
	return false;
}
/** Start, or Start all. */
bool Runs(const Act &a)
{
	auto run = [](const auto *all) { const RunTrain *r = all ? std::get_if<RunTrain>(all) : nullptr; return r && r->run; };
	for (const Command &c : a.commands) if (run(std::get_if<TrainCommand>(&c.what)) || run(std::get_if<TrafficCommand>(&c.what)) || run(std::get_if<ShipCommand>(&c.what)) || run(std::get_if<PlaneCommand>(&c.what))) return true;
	return false;
}

/** The stops of a company: how many stations, and what the newest one is for. */
struct Halts { size_t stations = 0; uint32_t newest = 0; StopKind kind = StopKind::Bus; std::vector<std::pair<uint32_t, Vec2>> places; };
Halts HaltsOf(const World &w, uint8_t company, std::optional<StopKind> only)
{
	Halts out;
	const LayoutPtr plan = w.Stops()->Plan();
	std::map<uint32_t, Vec2> seen;
	auto add = [&](uint32_t id, uint32_t station, StopKind kind, Vec2 p) {
		const auto o = plan->owners.find(station);
		if (o == plan->owners.end() || o->second != company || (only && kind != *only)) return;
		seen.try_emplace(station, p);
		if (id >= out.newest) { out.newest = id; out.kind = kind; }
	};
	for (auto &[id, s] : plan->slabs) add(id, s.station, s.field.size ? StopKind::Air : StopKind::Rail, s.At(s.Length() / 2).XY());
	for (auto &[id, b] : plan->berths) {
		if (b.kind == StopKind::Air) continue; // Its slab says it.
		const Edge *e = b.edge ? w.Net()->GetEdge(b.edge) : nullptr;
		add(id, b.station, b.kind, e ? e->path.At((b.from + b.to) / 2) : b.line.empty() ? Vec2{} : b.line[b.line.size() / 2]);
	}
	out.stations = seen.size();
	out.places.assign(seen.begin(), seen.end());
	return out;
}

/** What the first railway can carry: from an industry near the first stops of the company to one that needs it, and rather one that goes on taking it. In The River Bend it is grain, from the farm to the mill. */
struct Freight { Vec2 from, to; std::string cargo, maker, taker; };
std::optional<Freight> FreightFor(const World &w, const Halts &halts)
{
	static constexpr double LEAST = 900, MOST = 5000; // Shorter is for trucks, longer is dear for a beginner.
	if (halts.places.empty()) return {};
	const Vec2 here = halts.places.front().second;
	std::optional<Freight> out;
	double best = 1e18;
	const auto &all = w.Money()->industries;
	auto works = [](const Industry &i) { return i.site && !i.gone && i.state != WorkState::Building && SpecOf(i.kind).siting != Siting::Offshore; };
	for (auto &[ia, a] : all) if (works(a) && SlotsOf(a.kind).in.empty()) for (const Cargo c : SlotsOf(a.kind).out) {
		const double near = (a.site->Middle() - here).Length() - (c == Cargo::Grain ? 3000 : 0); // A farm is the friendliest beginning, so it may be farther away.
		if (near >= best) continue;
		for (auto &[ib, b] : all) if (works(b) && SlotsOf(b.kind).In(c) >= 0) {
			const double way = (a.site->Middle() - b.site->Middle()).Length();
			/* With real stocks a power station takes coal for ever. A mill stops when nobody fetches the food, after one to three years, and a steelworks waits for the ore that somebody else must bring. */
			double sure = w.Money()->settings[Setting::RealStocks] ? 1e6 : 0;
			for (const Recipe &r : SpecOf(b.kind).recipes) if (r.in[0].amount && r.in[0].kind == c && !r.in[1].amount) sure = std::min(sure, r.out[0].amount || r.out[1].amount ? 6000.0 : 0.0);
			if (way < LEAST || way > MOST || near + way + sure >= best) continue;
			best = near + way + sure;
			out = Freight{a.site->Middle(), b.site->Middle(), Lower(NameOf(c)), Lower(SpecOf(a.kind).name), Lower(SpecOf(b.kind).name)};
		}
	}
	return out;
}

NextStep Told(At step, std::string text, const char *icon) { NextStep s; s.step = step; s.text = std::move(text); s.icon = icon; return s; }

/** A tool of a bar: the button for the bar, then the one for the tool, and then what to do with it. */
NextStep ToTool(At step, const std::vector<Ask> &open, const Hand *hand, Window bar, BarItem item, const char *icon, const char *before, const char *there)
{
	if (hand && hand->ask.about == uint32_t(item) && IsTool(hand->ask.window)) return Told(step, there, icon);
	NextStep s = Told(step, before, icon);
	if (Open(open, bar)) s.press = Tool(item); else s.bar = bar;
	return s;
}

/** No stop yet. The bar that is open says what the player has in mind. */
NextStep Begin(const World &w, const Ask &me, const Hand *hand, const std::vector<Ask> &open)
{
	if (Open(open, Window::RailBar)) {
		bool track = false;
		for (const EdgePtr &e : w.Net()->edges) if (e && e->owner == me.company && e->kind == rv::Kind::Track) { track = true; break; }
		if (!track) return ToTool(At::Begin, open, hand, Window::RailBar, BarItem::Track, "Track", "A railway begins with a track, best from an industry to one that needs its goods. Click on Track.", "Click where the track begins, and then where it ends.");
		return ToTool(At::Begin, open, hand, Window::RailBar, BarItem::Station, "Station", "The track needs a station at both ends. Click on Station.", "Click on the track, near its beginning.");
	}
	const uint32_t tool = hand ? hand->ask.about : 0;
	if (Open(open, Window::TramBar)) {
		if (tool == uint32_t(BarItem::Change) || tool == uint32_t(BarItem::TramTrack)) return Told(At::Begin, tool == uint32_t(BarItem::Change) ? "Click on the streets that get rails, one after the other. After that the line needs stops: Tram stop." : "Click where the rails begin, and then where they end. After that the line needs stops: Tram stop.", "TramRails");
		return ToTool(At::Begin, open, hand, Window::TramBar, BarItem::TramStop, "TramStop", "Trams need rails in the street, and stops beside them. First Change roads, or Tram track, and then Tram stop.", "Click on the rails, where many people live.");
	}
	if (Open(open, Window::WaterBar)) return ToTool(At::Begin, open, hand, Window::WaterBar, BarItem::Dock, "Dock", "Ships go from dock to dock. Click on Dock.", "Click on the shore, near a town or an industry.");
	if (Open(open, Window::AirBar)) return ToTool(At::Begin, open, hand, Window::AirBar, BarItem::Airport, "Airport", "Aircraft fly from airport to airport. Click on Airport.", "Click on level land beside a town.");
	if (Open(open, Window::RoadBar) && tool == uint32_t(BarItem::Road)) return Told(At::Begin, "Click where the road begins, and then where it ends. After that the line needs stops: Bus stop, or Truck stop beside an industry.", "Street");
	if (Open(open, Window::RoadBar) && tool == uint32_t(BarItem::TruckStop)) return Told(At::Begin, "Click on a road beside an industry. The words beside the mouse say what it brings.", "TruckStop");
	if (Open(open, Window::RoadBar)) return ToTool(At::Begin, open, hand, Window::RoadBar, BarItem::BusStop, "BusStop", "Click on Bus stop. People come to a stop on foot, so it must be near their houses.", "Click on a street where many people live. The words beside the mouse say how many.");
	return ToTool(At::Begin, open, hand, Window::RoadBar, BarItem::BusStop, "Bus", "Bring people from one place to another, and earn money with it. A bus line is the easiest beginning: click on Roads.", "");
}

/** The first steps of a lesson, until there is a stop. */
NextStep Opening(const World &w, const Ask &me, const Hand *hand, const std::vector<Ask> &open, const Course &c, Sort sort)
{
	const Window bar = BarFor(sort);
	if (!Open(open, bar)) { NextStep s = Told(At::Begin, c.begin, c.icon); s.bar = bar; return s; }
	if (sort != Sort::Truck && sort != Sort::Train) return Begin(w, me, hand, open);
	const bool rail = sort == Sort::Train;
	bool there = false;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->owner == me.company && e->kind == (rail ? rv::Kind::Track : rv::Kind::Road)) { there = true; break; }
	const char *where = hand && hand->line.on ? "And now where it ends, beside the mill." : rail ? "Click where the track begins, beside the farm." : "Click where the road begins, beside the farm.";
	if (!there) return rail ? ToTool(At::Begin, open, hand, bar, BarItem::Track, "Track", "Click on Track.", where) : ToTool(At::Begin, open, hand, bar, BarItem::Road, "Street", "Click on Road.", where);
	if (rail) return Begin(w, me, hand, open);
	return ToTool(At::Begin, open, hand, bar, BarItem::TruckStop, "TruckStop", "The road needs a stop at both ends. Click on Truck stop.", "Click on the road, beside the farm.");
}

/** The place for the tool in the hand. Of the two stops it is the one that is farther from what stands there. */
std::optional<Vec2> PlaceIn(const Course &c, const NextStep &s, const Hand *hand, const Halts &halts)
{
	if (!hand || s.press || s.bar != Window::None) return {};
	if (s.step == At::Shed) return c.shed.Length() > 0 ? std::optional(c.shed) : std::nullopt;
	if (s.step == At::Second && !halts.places.empty()) return (c.stops[0] - halts.places[0].second).Length() > (c.stops[1] - halts.places[0].second).Length() ? c.stops[0] : c.stops[1];
	if (s.step != At::Begin) return {};
	return hand->ask.window == Window::Draw ? c.line[hand->line.on] : c.stops[0];
}

/** Two trains on one track: a place to pass, and then the signals at both ends of it. */
NextStep TwoTrains(const World &w, const Ask &me, const Hand *hand, const std::vector<Ask> &open)
{
	const Course &c = CourseOf(Lesson::Signals);
	/* When the second one has come to the other end too, they have passed each other. */
	size_t trains = 0, earn = 0;
	Each(w, Kind::Train, me.company, [&](Kind, const Unit &u) { trains++; earn += u.earned + u.earned_before > 0; });
	if (trains > 1 && earn == trains) { NextStep s = Told(At::Done, c.learned, "Money"); s.done = true; return s; }
	const Switches now = SwitchesOf(w, me.company);
	NextStep s;
	if (now.all < 2) {
		if (!Open(open, Window::RailBar)) { s = Told(At::Begin, c.begin, c.icon); s.bar = Window::RailBar; return s; }
		s = ToTool(At::Begin, open, hand, Window::RailBar, BarItem::Loop, "TurnRound", "Click on Passing loop. That is a second track, which leaves yours and comes back.", hand && hand->line.on ? "And now where it comes back to your track." : "Click on your track, where the loop begins.");
		s.at = PlaceIn(c, s, hand, {});
		return s;
	}
	if (now.bare) {
		s = ToTool(At::Second, open, hand, Window::RailBar, BarItem::Signals, "Signal", "Signals divide the track into pieces, and a train only goes on when the next piece is free. Click on Signals.", "Click on the switch. A train that waits must stand before it, and never on it.");
		if (s.press || s.bar != Window::None) return s;
		if (Yes(hand->ask, SIGNAL_JUNCTION, false)) { s.at = now.bare; return s; }
		s = Told(At::Second, "Click on Around a junction. Then one click puts all the signals that a switch needs.", "Join");
		s.press = [](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::PlaceSignals && Yes(*a.go, SIGNAL_JUNCTION, false); };
		return s;
	}
	return Told(At::Rides, "Now look: the second train leaves the depot. Each waits at a signal until its way is free, and they pass each other in the loop. Wait until both have brought grain to the mill.", "PathSignal");
}

/** The first line earns, and now a railway. */
NextStep Railway(const World &w, const Ask &me, const Hand *hand, const std::vector<Ask> &open, const Freight &f)
{
	NextStep s = Begin(w, me, hand, open);
	if (!Open(open, Window::RailBar)) {
		s = Told(At::Begin, "Well done, this line earns money. Now a railway: a train can bring " + f.cargo + " from the " + f.maker + " to the " + f.taker + ". Click on Railway.", "Train");
		s.bar = Window::RailBar;
	} else if (hand && hand->ask.about == uint32_t(BarItem::Track) && !s.press) {
		s.text = hand->line.on ? "And now where it ends: beside the " + f.taker + "." : "Click where the track begins: beside the " + f.maker + ".";
		s.at = hand->line.on ? f.to : f.from;
	}
	return s;
}

NextStep Second(Sort sort, const Hand *hand, const std::vector<Ask> &open)
{
	const Window bar = BarFor(sort);
	switch (sort) {
		case Sort::Truck: return ToTool(At::Second, open, hand, bar, BarItem::TruckStop, "TruckStop", "The line needs a second stop. Click on Truck stop.", "Now a second stop, at an industry that needs what the first one brings.");
		case Sort::Tram: return ToTool(At::Second, open, hand, bar, BarItem::TramStop, "TramStop", "The line needs a second stop. Click on Tram stop.", "Now a second stop on the same rails, some streets away.");
		case Sort::Train: return ToTool(At::Second, open, hand, bar, BarItem::Station, "Station", "The line needs a second station. Click on Station.", "Now a second station, at the other end of the track.");
		case Sort::Ship: return ToTool(At::Second, open, hand, bar, BarItem::Dock, "Dock", "The line needs a second dock. Click on Dock.", "Now a second dock, on another shore of the same water.");
		case Sort::Plane: return ToTool(At::Second, open, hand, bar, BarItem::Airport, "Airport", "The line needs a second airport. Click on Airport.", "Now a second airport, beside a town far away.");
		default: return ToTool(At::Second, open, hand, bar, BarItem::BusStop, "BusStop", "The line needs a second stop. Click on Bus stop.", "Now a second stop, some streets away in the same town.");
	}
}

NextStep NoShed(Sort sort, const Hand *hand, const std::vector<Ask> &open)
{
	const Window bar = BarFor(sort);
	switch (sort) {
		case Sort::Tram: return ToTool(At::Shed, open, hand, bar, BarItem::Depot, "DepotTram", "Trams are bought in a depot. Click on Depot.", "Click beside the rails. The depot turns to them by itself.");
		case Sort::Train: return ToTool(At::Shed, open, hand, bar, BarItem::Depot, "Depot", "Trains are bought in a depot. Click on Depot.", "Click at the end of the track, or beside it.");
		case Sort::Ship: return ToTool(At::Shed, open, hand, bar, BarItem::Shipyard, "Shipyard", "Ships are bought in a shipyard. Click on Shipyard.", "Click on the shore of the same water.");
		case Sort::Plane: return ToTool(At::Shed, open, hand, bar, BarItem::Airport, "Hangar", "Aircraft are bought in a hangar, and your airports have none. Build a larger one.", "Choose an airport with a hangar, and click on level land beside a town.");
		default: return ToTool(At::Shed, open, hand, bar, BarItem::Depot, "DepotRoad", "Buses and trucks are bought in a depot. Click on Depot.", "Click beside a road. The depot turns to it by itself.");
	}
}

NextStep Buy(Sort sort, const std::vector<Shed> &sheds, const std::vector<Ask> &open, bool lesson)
{
	const Ask *shop = Open(open, Window::Shop), *yard = Open(open, Window::Shed);
	if (shop) {
		const bool people = sort == Sort::Bus || sort == Sort::Tram;
		const Cargo load = people || (lesson && sort != Sort::Truck && sort != Sort::Train) ? Cargo::People : lesson && sort == Sort::Truck ? Cargo::Grain : NOTHING;
		if (load != NOTHING && shop->Filter(CARGO) != int(load) + 1) {
			NextStep s = Told(At::Buy, load == Cargo::Grain ? "Not every truck carries grain. Click on All cargo, and choose Grain." : "Not every model carries people. Click on All cargo, and choose Passengers.", load == Cargo::Grain ? "Goods" : "People");
			s.press = [about = shop->about, load](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::Shop && a.go->about == about && a.go->Filter(CARGO) == int(load) + 1; };
			return s;
		}
		if (sort == Sort::Train && shop->filter.size() <= BASKET) {
			NextStep s = Told(At::Buy, "A train begins with an engine. Click on one, and then on Add.", "Train");
			s.press = [about = shop->about](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::Shop && a.go->about == about && a.go->filter.size() == BASKET + 1; };
			return s;
		}
		NextStep s = Told(At::Buy, sort == Sort::Train && lesson ? "Now wagons for grain: click on one, and then on Add, some times. After that click on Buy." : sort == Sort::Train ? "Now wagons for the goods: click on one, and then on Add, some times. After that click on Buy." : load != NOTHING ? "Click on the model that you like, and then on Buy." : "Choose above the list what it must carry, then a model, and then click on Buy.", "Money");
		s.press = Buys;
		return s;
	}
	for (const Shed &shed : sheds) if (yard && yard->about == shed.id && yard->kind == uint8_t(shed.kind)) {
		NextStep s = Told(At::Buy, "Click on Buy.", "Money");
		s.press = Goes(Window::Shop, shed.id);
		return s;
	}
	NextStep s = Told(At::Buy, sort == Sort::Ship ? "Click on your shipyard. There you buy ships." : sort == Sort::Plane ? "Click on the hangar of your airport. There you buy aircraft." : "Click on your depot. There you buy vehicles.", sort == Sort::Ship ? "Shipyard" : sort == Sort::Plane ? "Hangar" : "Depot");
	s.at = sheds.back().p;
	return s;
}

} // namespace

NextStep StepOf(const World &w, const Ask &me, const Hand *hand, const std::vector<Ask> &open, Lesson lesson)
{
	const uint8_t company = me.company;
	if (!company || !w.Stops() || !w.Net()) return {};
	if (lesson == Lesson::Signals) return TwoTrains(w, me, hand, open);
	const Course *c = lesson == Lesson::None ? nullptr : &CourseOf(lesson);
	const Sort wanted = SortFor(lesson);
	/* The vehicle that has come furthest counts: whoever has one bus on its way needs no help with the second. */
	const Unit *best = nullptr;
	Kind kind = Kind::Road;
	int far = -1;
	size_t orders = 0;
	size_t many = 0;
	bool rail = false;                     // The lesson after the first line: only trains count.
	const auto look = [&](Kind k, const Unit &u) {
		many++;
		const Dispatch &all = AllOf(w, k);
		const auto l = all.lists.find(u.list);
		const size_t n = l == all.lists.end() ? 0 : l->second.orders.size();
		const int come = u.earned + u.earned_before > 0 ? 5 : n >= 2 && !u.stopped ? 4 : n >= 2 ? 3 : n == 1 ? 2 : 1;
		if (come < far || (come == far && best && u.id < best->id)) return;
		best = &u; kind = k; far = come; orders = n;
	};
	Each(w, c ? KindFor(wanted) : Kind::All, company, look);
	Halts halts = HaltsOf(w, company, c ? std::optional(HaltFor(wanted)) : std::nullopt);
	/* Whoever has a train that earns, or many vehicles, needs no lesson. */
	std::optional<Freight> freight;
	if (!c && far == 5 && kind != Kind::Train && many < 6) if (freight = FreightFor(w, halts); freight) {
		rail = true; best = nullptr; far = -1; orders = 0;
		Each(w, Kind::Train, company, look);
		halts = HaltsOf(w, company, StopKind::Rail);
	}
	const auto learned = [&] { NextStep s = Told(At::Done, c->learned, "Check"); s.done = true; return s; };
	if (c && far == 5) return learned();
	if (far == 5 && kind == Kind::Train) { NextStep s = Told(At::Done, w.Money()->settings[Setting::RealStocks] ? "Well done, your railway earns money. Before a second train comes on the same track, it needs signals and a place to pass. Carry away what the works at the end make too: when their store is full, they take no more."
			: "Well done, your railway earns money. Before a second train comes on the same track, it needs signals and a place to pass. Carry away what the works at the end make too: that pays once more.", "Money"); s.done = true; return s; }
	if (far == 5) { NextStep s = Told(At::Done, "Well done, this line earns money. Stops cost money every month, so buy some more vehicles for the same line. Longer ways pay more.", "Money"); s.done = true; return s; }

	Sort sort = c ? wanted : rail ? Sort::Train : Sort::Bus;
	if (!c && best) sort = kind == Kind::Train ? Sort::Train : kind == Kind::Ship ? Sort::Ship : kind == Kind::Plane ? Sort::Plane : halts.kind == StopKind::Truck ? Sort::Truck : Sort::Bus;
	else if (!c && halts.stations) switch (halts.kind) {
		case StopKind::Rail: sort = Sort::Train; break;
		case StopKind::Truck: sort = Sort::Truck; break;
		case StopKind::Dock: sort = Sort::Ship; break;
		case StopKind::Air: sort = Sort::Plane; break;
		default: sort = Open(open, Window::TramBar) ? Sort::Tram : Sort::Bus;
	}
	const std::vector<Shed> sheds = ShedsOf(w, KindFor(sort), company);
	if (!c && sort == Sort::Bus && !sheds.empty() && sheds.back().tram) sort = Sort::Tram;

	if (!best) {
		if (c && (halts.stations < 2 || sheds.empty())) {
			NextStep s = !halts.stations ? Opening(w, me, hand, open, *c, sort) : halts.stations == 1 ? Second(sort, hand, open) : NoShed(sort, hand, open);
			s.at = PlaceIn(*c, s, hand, halts);
			return s;
		}
		if (!halts.stations) return freight ? Railway(w, me, hand, open, *freight) : Begin(w, me, hand, open);
		if (halts.stations == 1) return Second(sort, hand, open);
		if (sheds.empty()) return NoShed(sort, hand, open);
	}
	/* The tool for depots opens a depot that stands there, and goes away. */
	if (!best && hand && hand->ask.window == Window::PlaceDepot && hand->ask.kind != 1) {
		NextStep s = Told(At::Buy, sort == Sort::Ship ? "Your shipyard is ready. Click on it: there you buy ships." : "Your depot is ready. Click on it: there you buy vehicles.", sort == Sort::Ship ? "Shipyard" : "Depot");
		s.at = sheds.back().p;
		return s;
	}
	/* Its orders are there: the window of the orders has the button too. */
	if (best && far == 3) if (const Ask *list = Open(open, Window::Orders); (hand && hand->ask.window == Window::AddOrders && hand->ask.about == best->id) || (!hand && list && list->about == best->id && list->kind == uint8_t(kind))) {
		NextStep s = Told(At::Start, "Everything is ready. Click on Start.", "Start");
		s.press = Runs;
		return s;
	}
	/* With another tool in the hand a click on the depot would only build something. Clicking on stops is a tool too. */
	if (hand && !(best && far < 3 && hand->ask.window == Window::AddOrders)) return Told(At::Free, "Put the tool away: a short press of the right mouse button, or Escape.", "Edit");
	if (!best) return Buy(sort, sheds, open, c != nullptr);

	auto shed = [&]() -> std::optional<Vec2> { for (const Shed &s : ShedsOf(w, kind, company)) if (s.id == best->depot) return s.p; return {}; };
	const Ask *own = Open(open, Window::Vehicle), *yard = Open(open, Window::Shed);
	const bool seen = own && own->about == best->id && own->kind == uint8_t(kind);
	if (far < 3) {
		if (hand) {
			NextStep s = Told(At::Orders, orders ? "Now click on the other stop." : "Click on the first stop of the line, and then on the second one.", "Orders");
			for (auto &[id, p] : halts.places) if (const auto l = AllOf(w, kind).lists.find(best->list); l == AllOf(w, kind).lists.end() || std::none_of(l->second.orders.begin(), l->second.orders.end(), [&, at = id](const Order &o) { return o.kind == OrderKind::Station && o.target == at; })) { s.at = p; break; }
			return s;
		}
		if (const Ask *list = Open(open, Window::Orders); list && list->about == best->id) { NextStep s = Told(At::Orders, orders ? "One stop is not enough. Click on Add stops." : "Here you say where it goes. Click on Add stops.", "Orders"); s.press = Goes(Window::AddOrders, best->id); return s; }
		if (seen) { NextStep s = Told(At::Orders, "It does not know yet where to go. Click on Orders.", "Orders"); s.press = Goes(Window::Orders, best->id); return s; }
	} else if (far == 3) {
		if (seen) { NextStep s = Told(At::Start, "Everything is ready. Click on Start.", "Start"); s.press = Runs; return s; }
	} else {
		/* It takes some minutes, and only the costs grow. So say that this is as it should be. */
		if (best->trouble == Unit::Trouble::NoWay && best->told) return Told(At::Lost, "It finds no way from one stop to the other. Look for a gap between them.", "Warning");
		if (c && (kind == Kind::Plane || kind == Kind::Ship)) return learned(); // The first money comes after a year or two: too long for a lesson.
		if (kind == Kind::Plane) return Told(At::Rides, "It is on its way. The first flights are empty, because people only come to an airport after an aircraft was there. A flight with its landing takes months, so the first money comes after about a year. The buttons beside the date let the time go faster.", IconOf(kind, *best));
		if (kind == Kind::Ship) return Told(At::Rides, "It is on its way. People and goods only come to a dock after a ship was there, and a trip takes months, so the first money comes after one or two years. A cargo ship earns sooner when it waits at the first dock until it is full: choose that in its orders. The buttons beside the date let the time go faster.", IconOf(kind, *best));
		return Told(At::Rides, "It is on its way. The first trip is empty, because people and goods only come to a stop after a vehicle was there. So the first money takes some minutes. The buttons beside the date let the time go faster.", IconOf(kind, *best));
	}
	/* Its window was closed. */
	NextStep s;
	if (yard && yard->kind == uint8_t(kind) && yard->about == best->depot) { s = Told(far == 3 ? At::Start : At::Orders, far == 3 ? "Everything is ready. Click on Start all." : "Click on your new vehicle in the list.", far == 3 ? "Start" : "Bus"); if (far == 3) s.press = Runs; else s.press = Goes(Window::Vehicle, best->id); return s; }
	s = Told(far == 3 ? At::Start : At::Orders, far == 3 ? "Everything is ready. Click on your depot, and then on Start all." : "Your vehicle does not know yet where to go. Click on your depot, and then on the vehicle.", "Depot");
	s.at = shed();
	return s;
}

NextStep FirstLine::Look(const World &w, const Ask &me, const Hand *hand, const std::vector<Ask> &open)
{
	if (w.tick < this->tick || me.company != this->company) this->began = false; // Another game.
	this->tick = w.tick; this->company = me.company;
	if (this->over) return {};
	NextStep s = StepOf(w, me, hand, open, this->lesson);
	s.lesson = this->lesson;
	if (s.done && !this->began) return {};
	this->began |= !s.text.empty();
	return s;
}

} // namespace rvui
