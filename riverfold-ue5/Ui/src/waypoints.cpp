// Riverfold: the window for waypoints, buoys and points for aircraft, and the board of a station: who comes next, and where it goes.
#include "garage.h"
#include "places.h"
#include "rvui/tools.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

static bool Drives(const Unit &u) { return !u.stopped && u.state != TrainState::Crashed && u.state != TrainState::InDepot; }

/* ---------------------------------------------------------------- The board */

double Until(const World &w, Kind kind, const Unit &u, Vec2 to)
{
	/* A way is longer than a straight line, and nobody drives at the highest speed all the time. */
	static constexpr double DETOUR = 1.25, PACE = 0.75;
	return 1 + (PlaceOf(w, kind, u) - to).Length() * DETOUR / (std::max(u.kmh, 5) / 3.6 * PACE);
}

Part BoardOf(const World &w, const Ask &ask, const Station &t)
{
	const Stations &all = *w.Stops();
	struct Next { double when; Kind kind; const Unit *u; uint32_t to; bool here; };
	std::vector<Next> rows;
	auto stop = [&](const Order &o) { return o.kind == OrderKind::Station && !o.pass ? Stations::PlaceOf(o.target) : 0u; };
	Each(w, Kind::All, ask.company, [&](Kind kind, const Unit &u) {
		if (!Drives(u)) return;
		const auto &lists = AllOf(w, kind).lists;
		auto l = lists.find(u.list);
		if (l == lists.end() || l->second.orders.empty()) return;
		const std::vector<Order> &orders = l->second.orders;
		const size_t n = orders.size(), now = size_t(std::max(u.order, 0)) % n;
		size_t at = 0;
		while (at < n && !stop(orders[(now + at) % n])) at++;
		if (at == n || stop(orders[(now + at) % n]) != t.id) return;
		uint32_t to = 0;
		for (size_t k = 1; k < n && !to; k++) if (const uint32_t o = stop(orders[(now + at + k) % n]); o != t.id) to = o;
		const bool here = u.caller.phase != Caller::Phase::Away && Stations::PlaceOf(u.caller.station) == t.id;
		rows.push_back({here ? 0 : Until(w, kind, u, {t.x / 1000.0, t.y / 1000.0}), kind, &u, to, here});
	});
	std::sort(rows.begin(), rows.end(), [](const Next &a, const Next &b) { return a.when != b.when ? a.when < b.when : a.kind != b.kind ? a.kind < b.kind : a.u->id < b.u->id; });

	Part board;
	board.kind = Part::Kind::Table; board.title = "Next departures"; board.empty = "None of your vehicles is on its way here.";
	board.columns = {Title(ask, 0, "Vehicle", "Road vehicle 100", false, true), Title(ask, 0, "To", "Upper Longbridge North", false, true), Title(ask, 0, "Here in", "100:00", true, false, "About: from the distance and its speed"), Title(ask, 0, "Late", "100:00", true, false, "Only with a timetable")};
	board.total = int32_t(rows.size());
	for (const Next &x : rows) {
		if (board.rows.size() == 10) break;
		Row r;
		r.key = uint64_t(x.kind) << 32 | x.u->id;
		Cell name = Say(x.u->name);
		name.icon = IconOf(x.kind, *x.u);
		auto to = all.all.find(x.to);
		const bool trouble = x.u->trouble != Unit::Trouble::None;
		static constexpr int32_t SECOND = 20; // Ticks.
		r.cells = {name, to == all.all.end() ? Say("Ends here", Tone::Dim) : Say(to->second.name),
			x.here ? Say("here", Tone::Good) : trouble ? Say("in trouble", Tone::Bad) : Say(Clock(int64_t(x.when / 5) * 5 * SECOND + 5 * SECOND)),
			x.u->late >= 60 * SECOND ? Say(Clock(x.u->late), Tone::Warning) : Say("")};
		r.act = Go(About(ask, Window::Vehicle, x.kind, x.u->id));
		board.rows.push_back(std::move(r));
	}
	return board;
}

/* ---------------------------------------------------------------- Waypoints */

struct PointWords { Kind kind; const char *icon, *many, *one, *tip; };
static constexpr PointWords WORDS[] = {{Kind::Train, "Train", "For trains", "waypoint", "The waypoints that trains can go by"}, {Kind::Road, "Bus", "On roads", "waypoint", "The waypoints that road vehicles can go by"}, {Kind::Ship, "Ship", "Buoys", "buoy", "The buoys that ships can go by"}, {Kind::Plane, "Aircraft", "In the air", "point", "The points that aircraft can go by"}};

/** Who has an order to go by it. */
static std::vector<const Unit *> Passing(const World &w, Kind kind, uint8_t company, uint32_t id)
{
	std::vector<const Unit *> out;
	std::map<uint32_t, bool> known;
	const auto &lists = AllOf(w, kind).lists;
	Each(w, kind, company, [&](Kind, const Unit &u) {
		auto [k, fresh] = known.insert({u.list, false});
		if (auto l = lists.find(u.list); fresh && l != lists.end()) for (const Order &o : l->second.orders) k->second |= o.kind == OrderKind::Waypoint && o.target == id;
		if (k->second) out.push_back(&u);
	});
	return out;
}

/* Ask::kind says which points. */
Sheet MakeWaypoint(const World &w, const Ask &given)
{
	Ask ask = given;
	const PointWords *words = &WORDS[0];
	for (const PointWords &x : WORDS) if (uint8_t(x.kind) == ask.kind) words = &x;
	const Kind kind = words->kind;
	ask.kind = uint8_t(kind);
	const std::vector<Beacon> all = BeaconsOf(w, kind, ask.company);
	Sheet s;
	s.icon = kind == Kind::Ship ? "Buoy" : "Waypoint"; s.company = ask.company;
	if (!ask.about) {
		s.title = "Waypoints";
		Part tabs;
		tabs.kind = Part::Kind::Buttons;
		for (const PointWords &x : WORDS) {
			Ask then = OpenAt(ask, Window::Waypoint);
			then.kind = uint8_t(x.kind);
			Button b = Press(1 + int32_t(&x - WORDS), x.icon, x.many, x.tip, Go(then));
			b.shape = Shape::Tab; b.pressed = x.kind == kind;
			tabs.buttons.push_back(b);
		}
		tabs.buttons.push_back(Search(10, ask, std::string("a ") + words->one));
		s.parts.push_back(tabs);
		Part list;
		list.kind = Part::Kind::Table; list.empty = ask.find.empty() ? "There are none yet. The tool for waypoints makes them." : "None has such a name.";
		list.columns = {Title(ask, 0, "Name", "Upper Longbridge North", false, true), Title(ask, 0, "Go by", "100", true, false, "Your vehicles with an order for it")};
		std::map<uint32_t, int> count;
		std::map<uint32_t, int> size;
		Each(w, kind, ask.company, [&](Kind, const Unit &u) { size[u.list]++; });
		for (auto &[id, l] : AllOf(w, kind).lists) if (auto n = size.find(id); n != size.end()) {
			std::vector<uint32_t> once;
			for (const Order &o : l.orders) if (o.kind == OrderKind::Waypoint && std::find(once.begin(), once.end(), o.target) == once.end()) { once.push_back(o.target); count[o.target] += n->second; }
		}
		std::vector<Item> items;
		std::map<uint32_t, const Beacon *> of;
		for (const Beacon &b : all) if (Found(b.name, ask.find)) { items.push_back({b.id, 0, Natural(b.name)}); of[b.id] = &b; }
		Choose(items, ask, false, list);
		s.from = list.from;
		for (const Item &it : items) {
			const Beacon &b = *rv::ItemOf(of, uint32_t(it.key));
			Row r;
			r.key = b.id;
			auto n = count.find(b.id);
			r.cells = {Say(b.name), Number(n == count.end() ? 0 : n->second, Measure::Count)};
			Ask then = OpenAt(ask, Window::Waypoint, b.id);
			then.kind = ask.kind;
			r.act = Go(then);
			r.buttons.push_back(Press(1, "Place", "", "Show " + b.name, Show(b.p, 300)));
			list.rows.push_back(std::move(r));
		}
		s.parts.push_back(std::move(list));
		return s;
	}

	s.back = OpenAt(ask, Window::Waypoint);
	s.back->kind = ask.kind;
	auto b = std::find_if(all.begin(), all.end(), [&](const Beacon &x) { return x.id == ask.about; });
	if (b == all.end()) { s.gone = true; return s; }
	s.title = b->name;
	Part what;
	what.kind = Part::Kind::Buttons;
	what.buttons.push_back(Press(1, "Place", "", "Show it", Show(b->p, 300)));
	what.buttons.push_back(Rename(ask, 2, b->name, std::string("Name of this ") + words->one, [ask, kind, id = b->id](const std::string &name) { return Tell(ask, kind, NameMark{id, name}); }));
	Input sure;
	sure.need = Need::Sure; sure.question = "Take " + b->name + " away?";
	Button gone = Press(3, "Bin", "", "Take it away", sure, [ask, kind, id = b->id, p = b->p, back = *s.back](const Given &) {
		const int32_t x = Millimetres(p.x), y = Millimetres(p.y);
		RailDraft r; r.tool = RailTool::Remove; r.ax = x; r.ay = y;
		RoadDraft o; o.tool = RoadTool::Remove; o.x = x; o.y = y;
		Act a = Send(ask, {kind == Kind::Train ? By(ask, BuildRails{r}) : kind == Kind::Road ? By(ask, BuildRoads{o}) : kind == Kind::Ship ? By(ask, BuildHarbour{{HarbourTool::Remove, x, y}}) : By(ask, PlaneCommand{DropPoint{id}})});
		a.go = back;
		return a;
	});
	gone.shape = Shape::Danger;
	what.buttons.push_back(gone);
	s.parts.push_back(what);

	const Eyes eyes(w);
	std::vector<const Unit *> who = Passing(w, kind, ask.company, b->id);
	Part list;
	list.kind = Part::Kind::Table; list.title = "Go by it"; list.empty = "No vehicle has an order for it. Add it in the orders of a vehicle.";
	list.columns = {Title(ask, 0, "Name", "Road vehicle 100", false, true), Title(ask, 0, "Now", "Is on its way to Upper Longbridge", false, true)};
	std::vector<Item> items;
	std::map<uint32_t, const Unit *> of;
	for (const Unit *u : who) { items.push_back({u->id, 0, Natural(u->name)}); of[u->id] = u; }
	Choose(items, ask, false, list);
	s.from = list.from;
	for (const Item &it : items) {
		const Unit &u = *rv::ItemOf(of, uint32_t(it.key));
		Row r;
		r.key = u.id;
		Cell name = Say(u.name);
		name.icon = IconOf(kind, u);
		r.cells = {name, Say(StatusOf(eyes, kind, u), Tone::Dim)};
		r.act = Go(About(ask, Window::Vehicle, kind, u.id));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	return s;
}

} // namespace rvui
