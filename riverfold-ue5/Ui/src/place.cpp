// Riverfold: the tools that place something: depots, stations, stops, signals, docks and airports. What they build lies along the road or track by itself, and Ctrl with the wheel turns it.
// Every tool has a small window with a picture for each choice. See Docs/bars.md.
#include "toolkit.h"
#include "garage.h"
#include "places.h"
#include "rvui/bars.h"
#include "rvui/measure.h"
#include "rv/airfield.h"
#include "rv/harbour.h"
#include "rv/walk.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- What they share */

namespace {
/** The world as it will be after a road or track that comes with what is placed. */
struct After {
	Plan plan;
	Surroundings around;
	LanesPtr lanes;
	TracksPtr tracks;
	Place At(const Ground &g, const Terrain &land) const
	{
		Place p = g.At(land);
		return {p.land, *this->plan.after, p.houses, p.towns, p.map, p.buildings, this->around.layout.get(), this->around.rails.get(), this->around.streets.get(), p.lands, p.chart};
	}
};
}
/** A short road or track to what is placed. Nothing when that is not possible, and then the reason is in the plan. */
static After Lead(const Ground &g, const Terrain &land, const Draft &d)
{
	static const std::vector<House> NONE;
	After a;
	a.plan = MakePlan(land, *g.net, g.houses ? *g.houses : NONE, d, g.around.get());
	if (!a.plan.ok || !a.plan.after) { a.plan.ok = false; return a; }
	a.around = *g.around;
	if (a.plan.layout) a.around.layout = a.plan.layout;
	if (a.plan.rails) a.around.rails = a.plan.rails;
	if (a.plan.streets) a.around.streets = a.plan.streets;
	if (d.kind == rv::Kind::Track) a.tracks = std::make_shared<Tracks>(a.plan.after, a.around.rails, g.tracks.get());
	else a.lanes = std::make_shared<Lanes>(a.plan.after, a.around.streets, g.lanes.get());
	return a;
}
static Draft LineFrom(rv::Kind kind, Vec2 a, Vec2 b)
{
	Draft d;
	d.kind = kind; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y);
	return d;
}
static Mark OfPlan(const Plan &plan, Tone tone = Tone::Good)
{
	Mark m;
	m.points = plan.line; m.tone = tone; m.hangs = true;
	m.wide = 2 * (plan.draft.kind == rv::Kind::Canal ? CANAL_HALF : RulesOf(plan.draft.kind, plan.draft.road).side);
	return m;
}
/** The other side of the nearest road or track, as far from it as the mouse is. */
static Vec2 Mirrored(const Network &net, rv::Kind kind, Vec2 p, double reach)
{
	const Hit h = net.Nearest(p, reach, kind);
	if (!h.edge) return p;
	const Vec2 on = net.GetEdge(h.edge)->path.At(h.s), off = p - on;
	/* Exactly on the line there is no other side yet. */
	if (off.Length() < 0.05) return on - net.GetEdge(h.edge)->path.Direction(h.s).Left();
	return on - off;
}
static StationPlan Planned(const Ground &g, const Terrain &land, const StationDraft &d) { const Vec2 half = land.Reach(); return PlanStation(g.At(land), g.around->layout, g.company, d, {-half.x, -half.y, half.x, half.y}, g.around.get(), true); }

/** What could not be built, with the line around the place where it would stand. */
static Preview Refused(const Terrain &land, std::string what, std::string problem, Vec3 where, const Outline &outline, std::shared_ptr<Ghost> ghost = nullptr)
{
	Preview p = Fail(std::move(what), std::move(problem), where);
	if (ghost && ghost->Any()) p.ghost = std::move(ghost);
	Frame(land, outline, p);
	return p;
}
static std::shared_ptr<Ghost> Blank(const Ground &g, const Outline &outline) { auto ghost = std::make_shared<Ghost>(); ghost->company = g.company; ghost->outline = outline; ghost->net = g.net; return ghost; }
/** The new parts of a station. */
static std::shared_ptr<Ghost> GhostOf(const Ground &g, const StationPlan &plan)
{
	auto ghost = Blank(g, plan.outline);
	if (!plan.layout) return ghost;
	if (plan.after) ghost->net = plan.after;
	ghost->layout = plan.layout; ghost->style = uint8_t(plan.style);
	for (auto i = plan.layout->slabs.lower_bound(g.around->layout->next); i != plan.layout->slabs.end(); ++i) ghost->slabs.push_back(i->first);
	for (auto i = plan.layout->berths.lower_bound(g.around->layout->next); i != plan.layout->berths.end(); ++i) if (const Berth &b = i->second; !b.yard && !b.line.empty() && (b.kind == StopKind::Bus || b.kind == StopKind::Truck)) ghost->stops.push_back(i->first);
	return ghost;
}
static std::shared_ptr<Ghost> GhostOf(const Ground &g, const RailPlan &plan) { auto ghost = Blank(g, plan.outline); if (plan.rails) { ghost->rails = plan.rails; ghost->depots = plan.fresh; } return ghost; }
static std::shared_ptr<Ghost> GhostOf(const Ground &g, const RoadPlan &plan) { auto ghost = Blank(g, plan.outline); if (plan.streets && plan.fresh) { ghost->streets = plan.streets; ghost->yards = {plan.fresh}; } return ghost; }
static std::shared_ptr<Ghost> GhostOf(const Ground &g, const HarbourPlan &plan) { auto ghost = Blank(g, plan.outline); if (plan.harbours && plan.fresh) { ghost->harbours = plan.harbours; ghost->shipyards = {plan.fresh}; } return ghost; }
/** After Finish(): the building, the line around it and its front. */
static void Stand(const Terrain &land, std::shared_ptr<Ghost> ghost, Preview &p, bool warns = false)
{
	Frame(land, ghost->outline, p, warns);
	if (ghost->Any()) p.ghost = std::move(ghost);
}
/** Of which station it becomes a part: as the first words, and on the land. */
static void ShowJoin(const Ground &g, const StationPlan &plan, Preview &p)
{
	if (!plan.station) return;
	const auto name = plan.fresh_station ? g.names.end() : g.names.find(plan.station);
	if (name == g.names.end()) { p.facts.insert(p.facts.begin(), Fact("Station", Say("a new one"))); return; }
	p.facts.insert(p.facts.begin(), Fact("Joins", Say(name->second)));
	Vec2 middle;
	for (const Vec3 &c : plan.outline.corners) middle = middle + c.XY() * (1.0 / double(plan.outline.corners.size()));
	if (plan.outline.corners.empty() && !plan.area.empty()) middle = plan.area[plan.area.size() / 2].XY();
	Vec3 near;
	double least = 1e18;
	auto part = [&](const std::vector<Vec2> &line, double wide, double z) {
		if (line.empty()) return;
		Mark m;
		m.tone = Tone::Company; m.company = g.company; m.wide = wide; m.hangs = z != 0;
		for (Vec2 q : line) m.points.push_back({q.x, q.y, z});
		p.marks.push_back(std::move(m));
		for (Vec2 q : line) if (const double far = (q - middle).Length(); far < least) { least = far; near = {q.x, q.y, z}; }
	};
	for (auto &[id, slab] : g.around->layout->slabs) if (slab.station == plan.station) part(slab.line, slab.width, slab.z);
	for (auto &[id, b] : g.around->layout->berths) if (b.station == plan.station && !b.yard && (b.kind == StopKind::Bus || b.kind == StopKind::Truck)) part(b.line, 3, 0);
	if (least > 1e17 || least < 5) return;
	Mark m;
	m.tone = Tone::Company; m.company = g.company; m.dashed = true; m.edge = true; m.points = {{middle.x, middle.y, 0}, {near.x, near.y, 0}};
	p.marks.push_back(std::move(m));
}

/** Who comes to a new station, and what it brings and takes: the two lines that go along with the mouse. */
static Catchment AddServed(const Ground &g, const Terrain &land, const StationPlan &plan, Preview &p, bool area)
{
	if (!plan.layout) return {};
	Neighbours near{g.around->sites, {}, g.walking, g.day};
	for (auto &[id, at] : g.heads) near.heads.push_back({id, at});
	const auto only = plan.fresh_station ? g.only.end() : g.only.find(plan.station);
	const Catchment c = WhoIsServed(*plan.layout, plan.station, g.At(land), near, only == g.only.end() ? 0 : only->second);
	auto list = [&](uint64_t cargo) {
		std::string out;
		for (int i = 0; i < 64; i++) if (const Cargo kind = Cargo(i); cargo >> i & 1 && Known(kind)) out += (out.empty() ? "" : ", ") + (out.empty() ? NameOf(kind) : Lower(NameOf(kind)));
		return out.empty() ? Say("nothing", Tone::Warning) : Say(out);
	};
	p.facts.push_back(Fact("Brings", list(c.brings)));
	p.facts.push_back(Fact("Takes", list(c.takes)));
	if (c.brings >> int(Cargo::People) & 1) p.facts.push_back(Fact("People close by", Number(c.people, Measure::Count)));
	if (!area) return c;
	Vec2 last{1e18, 1e18};
	for (const Vec3 &q : plan.area) if ((q.XY() - last).Length() > plan.reach / 3) { p.marks.push_back(Round(q.XY(), plan.reach, Tone::Normal)); last = q.XY(); }
	for (uint32_t id : c.industries) for (const SitePtr &s : *g.around->sites) if (s->id == id) { const Vec2 m = s->Middle(); p.marks.push_back(Spot({m.x, m.y, 0}, "Industries", Tone::Good)); }
	return c;
}
/** The buttons that all these windows have at the end. @param sides It has two sides, and not all directions. */
Part Turning(const Ask &ask, bool sides, bool possible, const char *why)
{
	Part p;
	p.kind = Part::Kind::Buttons;
	const Kit &k = *KitOf(ask.window);
	const char *const tip = sides ? "The other side of the road or track. Ctrl and the wheel do this too" : "By 15 degrees. Ctrl and the wheel do this too";
	Button turn = Press(80, sides ? "Mirror" : "Rotate", sides ? "Other side" : "Turn", tip, Go(Turned(ask, 1)));
	KeyOn(turn, ask, Deed::TurnIt);
	p.buttons.push_back(Grey(std::move(turn), possible ? "" : why));
	if (!sides) {
		Button back = Press(81, "Undo", "Turn back", tip, Go(Turned(ask, -1)));
		KeyOn(back, ask, Deed::TurnBack);
		p.buttons.push_back(Grey(std::move(back), possible ? "" : why));
	}
	Button self = Press(82, "Check", "By itself", sides ? "It comes on the side where the mouse is" : ask.window == Window::PlaceHead ? "Its door looks to the nearest road" : ask.window == Window::PlaceIndustry ? "The game finds the way in which it fits best" : ask.window == Window::PlaceDock ? "It turns to the water" : "It lies along the nearest road or track", Go(ask.With(size_t(k.turn), 0)));
	self.pressed = !ask.Filter(size_t(k.turn));
	p.buttons.push_back(Grey(std::move(self), possible ? "" : why));
	if (possible) for (Button &b : p.buttons) b.handy = true;
	return p;
}
Part Choices(std::string title, std::vector<Button> buttons) { Part p; p.kind = Part::Kind::Buttons; p.title = std::move(title); p.buttons = std::move(buttons); return p; }
static void Before(Sheet &s, std::vector<Part> parts) { s.parts.insert(s.parts.begin(), std::make_move_iterator(parts.begin()), std::make_move_iterator(parts.end())); }
static std::string From(int32_t year, int32_t now) { return year <= now ? "" : "Not before " + std::to_string(year) + "."; }
static Button Apart(const Ask &ask, size_t filter)
{
	Button b = Toggle(90, ask, filter, false, "Join", "Keep apart", "It becomes a station of its own. Otherwise it joins your station beside it");
	KeyOn(b, ask, Deed::KeepApart);
	b.handy = true;
	return b;
}
static Button Digging(const Ask &ask, size_t filter)
{
	Button b = Toggle(92, ask, filter, false, "River", "Deepen the water", "Digs the water before it as deep as the ships on sale need, when deep water leads to it. The panel beside the mouse has the price");
	KeyOn(b, ask, Deed::DeepWater);
	b.handy = true;
	return b;
}
static Button Area(const Ask &ask, size_t filter) { return Toggle(91, ask, filter, true, "Catchment", "Show the area", "The place from where people and cargo come"); }
static Button NumberButton(int32_t id, const Ask &ask, size_t filter, int value, bool now, std::string text, std::string tip)
{
	Button b = Press(id, "", std::move(text), std::move(tip), Go(ask.With(filter, value + 1)));
	b.pressed = now;
	return b;
}

/* ---------------------------------------------------------------- Depots */

static const char *NameOfShip(const DockShip &s) { return ShipModels()[s.model].name; }
/** Which ships can never come to this dock, or leave this shipyard for a dock, before somebody pays for it and for them. Plan: the dock, or null. Gate: of the shipyard. @param deep Decimetres of water after digging, or 0.
 *  @return whether the water is too shallow for some that are not too long. */
static bool AddShips(const Ground &g, const StationPlan *plan, Vec2 gate, int32_t deep, Preview &p)
{
	const Layout &layout = plan ? *plan->layout : *g.around->layout;
	const uint32_t station = plan ? plan->station : 0;
	std::vector<DockShip> ships;
	double quay = 1e9;
	if (plan) { ships = ShipsAt(g.seas, layout, station, g.year, g.climate); quay = 0; for (auto &[id, b] : layout.berths) if (b.station == station && b.kind == StopKind::Dock) quay = std::max(quay, DockLength(b)); }
	else for (const ShipModel &m : ShipModels()) if (const auto sea = g.seas.find(m.size); sea != g.seas.end() && sea->second && OnSale(m, g.year, g.climate)) ships.push_back({uint16_t(&m - ShipModels().data()), NeedOf(m.size), 0, sea->second->Nearest(gate, 60) >= 0});
	std::string shallow, small, cut;
	bool some = false, other = false;
	auto add = [](std::string &to, const std::string &name) { to += (to.empty() ? "" : ", ") + name; };
	for (const DockShip &s : ships) {
		const ShipModel &m = ShipModels()[s.model];
		const double body = m.length / 10.0;
		if (body > quay) { add(small, m.name); continue; }
		if (!s.fits && deep >= s.needs) continue; // After the digging. Its way is only known then.
		if (!s.fits && (!plan || s.has < s.needs)) { add(shallow, std::string(m.name) + " (" + Tenths(s.needs / 10.0) + " m)"); continue; }
		if (!s.fits) { add(small, m.name); continue; }
		const Sea &sea = *rv::ItemOf(g.seas, m.size);
		const std::vector<int> here = plan ? PortsOf(sea, layout, station, body) : std::vector<int>{sea.part[size_t(sea.Nearest(gate, 60))]};
		bool any = false, way = false;
		for (auto &[id, owner] : layout.owners) if (owner == g.company && id != station && !way) if (const std::vector<int> there = PortsOf(sea, layout, id, body); !there.empty()) { any = true; way = Joined(sea, g.canals.get(), here, there); }
		other |= any; some |= way;
		if (any && !way) add(cut, m.name);
	}
	if (!shallow.empty()) p.facts.push_back(Fact("Too shallow for", Say(shallow, Tone::Warning)));
	if (!small.empty()) p.facts.push_back(Fact("Too small for", Say(small)));
	if (other && !some) p.facts.push_back(Fact(plan ? "To your other docks" : "To your docks", Say("There is no way by water", Tone::Bad)));
	else if (!cut.empty()) p.facts.push_back(Fact(plan ? "No way to your other docks for" : "No way to your docks for", Say(cut, Tone::Warning)));
	return !shallow.empty();
}
/** White dashes around the water that must be deep, with its depth in metres in the middle, and where a ship lies. */
static void ShowWater(const Terrain &land, const Outline &outline, int32_t depth, bool dug, const Berth *dock, double body, Preview &p)
{
	if (outline.water.size() != 4) return;
	const std::vector<Vec2> &w = outline.water;
	const Vec2 middle = (w[0] + w[1] + w[2] + w[3]) * 0.25;
	const double level = land.Water(middle.x, middle.y), z = level == Terrain::NO_WATER ? outline.front.z : level;
	auto ring = [&](const std::vector<Vec2> &line, Tone tone) {
		std::vector<Vec3> up;
		for (const Vec2 q : line) up.push_back({q.x, q.y, z});
		Mark m = Edging(land, up, tone);
		m.dashed = true;
		p.marks.push_back(std::move(m));
	};
	ring(w, Tone::Normal);
	if (dock && body > 0) {
		const double beam = body / 5;
		const Mooring m = MooringAt(*dock, DockLength(*dock) / 2, beam);
		const Vec2 half = m.along * (body / 2), side = m.along.Left() * (beam / 2);
		ring({m.at - half - side, m.at + half * 0.6 - side, m.at + half, m.at + half * 0.6 + side, m.at - half + side}, Tone::Normal);
	}
	Mark m;
	m.shape = Mark::Shape::Word; m.tone = dug ? Tone::Good : Tone::Normal; m.hangs = true; m.points = {{middle.x, middle.y, z}}; m.text = Tenths(depth / 10.0) + " m";
	p.marks.push_back(std::move(m));
}
/** What the ships on sale need that fit at such a quay: the deepest first. Where no way is deep enough for the largest ones, digging can still help others. */
static std::vector<int32_t> DepthsFor(int32_t year, int32_t climate, double quay)
{
	std::set<int32_t, std::greater<>> all;
	for (const ShipModel &m : ShipModels()) if (m.length / 10.0 <= quay && OnSale(m, year, climate)) all.insert(std::min(NeedOf(m.size), int32_t(RIVER_DEEPEST)));
	return {all.begin(), all.end()};
}
int32_t DeepFor(int32_t year, int32_t climate, double quay) { const std::vector<int32_t> all = DepthsFor(year, climate, quay); return all.empty() ? 0 : all.front(); }
std::optional<Button> DeepenFor(const World &w, const Ask &ask, Deepen what)
{
	if (!w.Money() || !w.Fleet() || !w.Fleet()->Water() || !w.Stops()) return {};
	const int32_t year = w.Money()->Today().year, climate = w.Money()->settings[Setting::Climate];
	const Layout &layout = *w.Stops()->Plan();
	int32_t now = 255;
	double quay = what.yard ? 1e9 : 0;
	for (auto &[id, b] : layout.berths) if (!what.yard && b.station == what.station && b.kind == StopKind::Dock) {
		quay = std::max(quay, DockLength(b));
		for (const ShipModel &m : ShipModels()) if (m.length / 10.0 <= DockLength(b) && OnSale(m, year, climate)) now = std::min(now, DepthAt(*w.Fleet()->Water(), b, m.size.beam / 10.0));
	}
	if (const auto y = w.Fleet()->Harbour()->yards.find(what.yard); what.yard && y != w.Fleet()->Harbour()->yards.end()) now = int32_t(std::lround(w.Fleet()->Water()->Depth(y->second.Gate()) * 10));
	const std::vector<int32_t> depths = DepthsFor(year, climate, quay);
	if (depths.empty() || now >= depths.front()) return {};
	const auto around = w.Around(ask.company);
	DeepenPlan plan;
	for (const int32_t depth : depths) if (!plan.ok && depth > now) { what.depth = depth; plan = PlanDeepen(w.Here(), *w.Fleet()->Harbour(), ask.company, what, around.get()); }
	if (!plan.ok) what.depth = depths.front();
	const std::string deep = Tenths(now / 10.0), tip = plan.ok ? "The water before it is " + deep + " m deep now. After this more ships can come. It costs " + Cash(plan.cost) : "The water before it is " + deep + " m deep now. After this more ships can come.";
	Button b = Press(7, "River", "Deepen to " + Tenths(what.depth / 10.0) + " m", tip, Send(ask, {By(ask, what)}, "The water is deeper now"));
	return Grey(std::move(b), plan.ok ? MoneyNo(w, ask.company, plan.cost) : plan.problem);
}
/** The line that says what digging would add, for who has not chosen it. */
static void OfferDigging(const std::vector<int32_t> &depths, int32_t now, int64_t cost, const rv::SafeFunction<std::optional<int64_t>(int32_t)> &digging, Preview &p)
{
	for (const int32_t to : depths) if (to > now) if (const std::optional<int64_t> all = digging(to)) { p.facts.push_back(Fact("Deepened to " + Tenths(to / 10.0) + " m", Say(Cash(*all - cost) + " more", Tone::Good))); return; }
}
/** Where ships from this dock could go. Many bays and lakes of a map are not joined, and without this only the second dock told it, when the first one was paid. */
static void AddShores(const Ground &g, const Layout &layout, uint32_t station, Vec2 from, const Catchment &served, Preview &p)
{
	const Sea *sea = nullptr;
	std::vector<int> here;
	for (const ShipModel &m : ShipModels()) if (const auto s = g.seas.find(m.size); here.empty() && s != g.seas.end() && s->second && OnSale(m, g.year, g.climate)) { sea = s->second.get(); here = PortsOf(*sea, layout, station, m.length / 10.0); }
	if (here.empty()) return;
	const double reach = DockOf(1).reach * 0.7; // So that a dock there serves more than its edge.
	auto shore = [&](Vec2 middle, double radius) {
		if ((middle - from).Length() < radius + reach) return false; // This dock serves it already.
		// shortcut: only water, not whether a dock fits there; 1 of 61 towns on eight maps was named in vain. Look for a dock there when players miss it.
		std::set<int> parts;
		for (int k = 0; k < 24; k++) for (double r = 0; r < radius + reach; r += 40) if (const int part = sea->PartAt(middle + WayOf(k) * r); part >= 0 && parts.insert(part).second && Joined(*sea, g.canals.get(), here, {part})) return true;
		return false;
	};
	auto add = [&](const char *what, std::vector<std::pair<double, std::string>> all) {
		std::sort(all.begin(), all.end());
		std::string out;
		for (size_t i = 0; i < std::min<size_t>(all.size(), 3); i++) out += (i ? ", " : "") + all[i].second;
		p.facts.push_back(Fact(what, out.empty() ? Say("none", Tone::Warning) : all.size() > 3 ? Say(out + " and " + std::to_string(all.size() - 3) + " more") : Say(out)));
	};
	std::vector<std::pair<double, std::string>> towns;
	for (const TownSpot &t : g.towns) if (shore(t.centre, t.radius)) towns.push_back({(t.centre - from).Length(), t.name + " (" + Long((t.centre - from).Length()) + ")"});
	add("Towns on this water", std::move(towns));
	auto works = [&](const char *what, uint64_t cargo, auto &&list) {
		std::vector<std::pair<double, std::string>> all;
		bool some = false; // Food and goods go to towns.
		for (const SitePtr &s : *g.around->sites) for (Cargo c : list(s->kind)) if (cargo >> int(c) & 1) {
			const double far = (s->Middle() - from).Length();
			some = true;
			if (shore(s->Middle(), 0)) all.push_back({far, std::string(SpecOf(s->kind).name) + " (" + Long(far) + ")"});
			break;
		}
		if (some) add(what, std::move(all));
	};
	works("Works on this water that take it", served.brings, [&](Works kind) { return NeedsOf(kind, Climate(g.climate)); });
	works("Works on this water that send what it takes", served.takes, [](Works kind) { return SlotsOf(kind).out; });
}
enum { D_TURN, D_RAIL, D_ROAD, D_DEEPEN };
static int NowRail(int32_t year) { const int32_t from = SpecOf(Rail::Electric).from; return from && from <= year ? int(Rail::Electric) : int(Rail::Plain); }
static Sheet DepotPanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	const int tab = std::clamp(ask.tab, 0, 3), rail = std::clamp(Or(ask, D_RAIL, NowRail(year)), 0, int(Rail::COUNT) - 1);
	static const char *const RAILS[] = {"DepotTrain", "DepotElectric", "DepotMonorail", "DepotMaglev"};
	struct One { const char *picture, *icon, *text, *tip; } const ALL[] = {
		{RAILS[rail], "Depot", "Trains", "At the end of a track, or beside one: the switch comes with it"},
		{"DepotRoad", "DepotRoad", "Buses and trucks", "Beside a road"},
		{"DepotTram", "DepotTram", "Trams", "Beside a tram track, or a road with rails"},
		{"Shipyard", "Shipyard", "Ships", "At the shore, where the water is deep enough"},
	};
	std::vector<Button> kinds;
	for (int i = 0; i < 4; i++) {
		Ask to = ask;
		to.tab = i;
		if (i != tab) to = to.With(D_TURN, 0);
		Button b = Press(1 + i, ALL[i].icon, ALL[i].text, ALL[i].tip, Go(to));
		b.pressed = i == tab; b.picture = ALL[i].picture;
		if (i == 2) Grey(b, From(SpecOf(RoadKind::Tramway).from, year));
		kinds.push_back(std::move(b));
	}
	KeyNext(kinds, ask, Deed::NextSort);
	static const char *const HELP[] = {"Click near your track. The game adds the piece that leads to the depot.", "Click beside a road. Away from roads, a short road comes with it.", "Click beside rails for trams. Away from them, a short piece comes with it.", "Click at the shore. Ships leave towards the water."};
	std::vector<Button> options;
	if (tab == 3) options.push_back(Digging(ask, D_DEEPEN));
	Sheet s = Panel(ask, {}, std::move(options), {HELP[tab], "Then click on the depot, with no tool in your hand, to buy vehicles.", "Aircraft need none: an airport with a hangar is their depot."});
	Before(s, {Choices("For which vehicles", std::move(kinds)), Turning(ask, false, tab != 3, "The shore decides which way it lies.")});
	return s;
}
static Preview TrainDepot(const Ground &g, const Terrain &land, const Hand &h)
{
	const int turn = h.ask.Filter(D_TURN) - 1;
	RailDraft d;
	d.tool = RailTool::Depot; d.ax = Mm(h.at.x); d.ay = Mm(h.at.y);
	auto done = [&](const RailPlan &plan, int64_t more, std::vector<Command> commands) {
		Preview p;
		p.what = "A depot for trains";
		Finish(g, p, plan.cost + more, false);
		Stand(land, GhostOf(g, plan), p, more && !g.net->Nearest(h.at, 45, rv::Kind::Track).edge);
		p.commands = std::move(commands);
		return p;
	};
	/* At the end of a track. */
	const RailPlan end = PlanRails(g.At(land), g.tracks, g.around->layout, g.company, d, g.longest, g.around.get());
	if (end.ok) return done(end, 0, {By(h.ask, BuildRails{d})});
	/* Beside a track: a switch and a short track come with it. Or somewhere else, with a piece of track to join later. */
	const Hit near = g.net->Nearest(h.at, 45, rv::Kind::Track);
	std::string why = end.problem;
	Vec3 where = end.where;
	std::shared_ptr<Ghost> there_was = GhostOf(g, end);
	const Edge *e = near.edge ? g.net->GetEdge(near.edge) : nullptr;
	if (e && (g.NotYours(e->owner).size())) return Fail("A depot for trains", "This track belongs to another company.", where);
	auto attempt = [&](const Draft &lead) -> std::optional<Preview> {
		const After a = Lead(g, land, lead);
		if (!a.plan.ok) { why = a.plan.problem; where = a.plan.where; return {}; }
		RailDraft there = d;
		const Vec3 tip = a.plan.line.back();
		there.ax = Mm(tip.x); there.ay = Mm(tip.y);
		const RailPlan plan = PlanRails(a.At(g, land), a.tracks, a.around.layout, g.company, there, g.longest, &a.around);
		if (!plan.ok) { why = plan.problem; where = plan.where; there_was = GhostOf(g, plan); return {}; }
		Preview p = done(plan, a.plan.cost, {By(h.ask, Build{lead}), By(h.ask, BuildRails{there})});
		p.marks.insert(p.marks.begin(), OfPlan(a.plan));
		p.facts.push_back(Fact("With", Say(Long(a.plan.length) + (e ? " of track and a switch" : " of track"))));
		if (!e) p.facts.push_back(Fact("Look out", Say("not joined to a line yet: draw a track to it", Tone::Warning)));
		p.after = a.plan.after; p.edges = a.plan.fresh;
		return p;
	};
	if (e) {
		const double side = e->path.Direction(near.s).Cross(h.at - e->path.At(near.s)) >= 0 ? 1 : -1;
		/* First the side of the mouse, in both directions. Turned by hand: one of the four. */
		for (int k = 0; k < 4; k++) {
			const int way = turn < 0 ? k : turn % 4;
			for (double far : {62.0, 85.0, 110.0}) {
				const double ahead = way % 2 ? -1 : 1, left = way / 2 ? -side : side, begin = near.s - ahead * far * 0.6;
				if (begin < 6 || begin > e->Length() - 6) continue;
				const Vec2 a = e->path.At(begin), dir = e->path.Direction(begin) * ahead, across = e->path.Direction(begin).Left() * left;
				/* So gentle that the bend is wide enough for trains. */
				Draft lead = LineFrom(rv::Kind::Track, a, a + dir * far + across * std::max(9.5, far * far / 480));
				lead.has_dir = true; lead.dx = Mm(a.x + dir.x * 100); lead.dy = Mm(a.y + dir.y * 100);
				lead.rail = e->rail;
				if (auto p = attempt(lead)) return *p;
			}
			if (turn >= 0) break;
		}
		return Refused(land, "A depot for trains", why, where, there_was->outline, there_was);
	}
	const Vec2 way = turn >= 0 ? WayOf(turn) : WayNear(*g.net, h.at).value_or(WayOf(int(h.ask.other % 24)));
	Draft lead = LineFrom(rv::Kind::Track, h.at - way * 45, h.at);
	lead.rail = Rail(std::clamp(Or(h.ask, D_RAIL, NowRail(g.year)), 0, int(Rail::COUNT) - 1)); lead.exact = true;
	if (auto p = attempt(lead)) return *p;
	return Refused(land, "A depot for trains", why, where, there_was->outline, there_was);
}
static Preview StreetDepot(const Ground &g, const Terrain &land, const Hand &h, bool tram)
{
	const char *const what = tram ? "A depot for trams" : "A depot for buses and trucks";
	const int turn = h.ask.Filter(D_TURN) - 1;
	const Hit near = g.net->Nearest(h.at, 200, rv::Kind::Road);
	auto draft = [&](Vec2 p) { RoadDraft d; d.tool = tram ? RoadTool::TramYard : RoadTool::Yard; d.x = Mm(p.x); d.y = Mm(p.y); return d; };
	auto done = [&](const RoadPlan &plan, int64_t more, std::vector<Command> commands) {
		Preview p;
		p.what = what;
		for (const BuildingPtr &b : plan.houses) p.marks.push_back(Round(b->p.XY(), 9, Tone::Bad));
		if (!plan.houses.empty()) p.facts.push_back(Fact("Houses to pull down", Number(double(plan.houses.size()), Measure::Count, Tone::Warning)));
		Finish(g, p, plan.cost + more, !plan.houses.empty());
		Stand(land, GhostOf(g, plan), p, !plan.houses.empty());
		p.commands = std::move(commands);
		return p;
	};
	std::string why;
	Vec3 where;
	if (near.edge && near.distance <= 30) {
		const RoadDraft d = draft(turn >= 0 && turn % 2 ? Mirrored(*g.net, rv::Kind::Road, h.at, 30) : h.at);
		const RoadPlan plan = PlanStreets(g.At(land), g.lanes, g.around->layout, g.company, d, g.around.get());
		if (plan.ok) return done(plan, 0, {By(h.ask, BuildRoads{d})});
		/* By itself also on the other side, when there is a house or water on this one. */
		if (turn < 0) {
			const RoadDraft over = draft(Mirrored(*g.net, rv::Kind::Road, h.at, 30));
			if (const RoadPlan second = PlanStreets(g.At(land), g.lanes, g.around->layout, g.company, over, g.around.get()); second.ok) {
				Preview p = done(second, 0, {By(h.ask, BuildRoads{over})});
				p.facts.push_back(Fact("Look out", Say("on the other side of the road, because there is no room on this one", Tone::Warning)));
				return p;
			}
		}
		/* Or in the place of houses, after a question. */
		if (!plan.houses.empty()) {
			RoadDraft instead = d;
			instead.houses = true;
			if (const RoadPlan third = PlanStreets(g.At(land), g.lanes, g.around->layout, g.company, instead, g.around.get()); third.ok) {
				Preview p = done(third, 0, {By(h.ask, BuildRoads{instead})});
				p.sure = Many(int64_t(third.houses.size()), "house of the town stands", "houses of the town stand") + " in the way. Pull down?";
				return p;
			}
		}
		return Refused(land, what, plan.problem, plan.where, plan.outline, GhostOf(g, plan));
	}
	/* A short road comes with it: from the road that is near, or on its own. */
	Draft lead;
	auto fits = [&](const Edge &e) { return !SpecOf(e.road).path && e.road != RoadKind::Highway && g.NotYours(e.owner).empty() && (!tram || e.tram || e.road == RoadKind::Tramway) && (tram || SpecOf(e.road).cars); };
	/* The nearest one that its vehicles can use: a street without rails is no way for a tram. */
	Hit from;
	if (turn < 0) for (uint32_t id : g.net->Near(h.at.x - 200, h.at.y - 200, h.at.x + 200, h.at.y + 200)) if (const Edge &e = *g.net->GetEdge(id); e.kind == rv::Kind::Road && fits(e)) if (const Hit x = NearestOf(e, h.at, false); x.distance <= 200 && x.distance < from.distance) from = x;
	const Edge *e = from.edge ? g.net->GetEdge(from.edge) : nullptr;
	const bool joins = e != nullptr;
	const Vec2 way = turn >= 0 ? WayOf(turn) : WayNear(*g.net, h.at, 200).value_or(WayOf(int(h.ask.other % 24)));
	if (joins) { const Vec2 on = e->path.At(from.s), out = (h.at - on).Unit(); lead = LineFrom(rv::Kind::Road, on, h.at + out * 20); }
	else lead = LineFrom(rv::Kind::Road, h.at - way * 30, h.at + way * 30);
	lead.road = tram ? RoadKind::Tramway : RoadKind(std::clamp(Or(h.ask, D_ROAD, int(RoadKind::Country)), 0, int(RoadKind::Avenue)));
	lead.straight = true; lead.exact = true;
	const After a = Lead(g, land, lead);
	if (!a.plan.ok) return Fail(what, a.plan.problem, a.plan.where);
	const Vec2 along = (a.plan.line.back().XY() - a.plan.line.front().XY()).Unit();
	std::shared_ptr<Ghost> there = Blank(g, {});
	for (int side : {1, -1}) {
		const RoadDraft d = draft((joins ? h.at : (a.plan.line.back().XY() + a.plan.line.front().XY()) * 0.5) + along.Left() * (side * 12.0));
		const RoadPlan plan = PlanStreets(a.At(g, land), a.lanes, a.around.layout, g.company, d, &a.around);
		if (!plan.ok) { if (why.empty()) { why = plan.problem; where = plan.where; there = GhostOf(g, plan); } continue; }
		Preview p = done(plan, a.plan.cost, {By(h.ask, Build{lead}), By(h.ask, BuildRoads{d})});
		p.marks.insert(p.marks.begin(), OfPlan(a.plan));
		p.facts.push_back(Fact("With", Say(Long(a.plan.length) + (tram ? " of tram track" : " of road"))));
		if (!joins) p.facts.push_back(Fact("Look out", Say(tram ? "not joined to other rails yet: draw a track to it" : "not joined to another road yet: draw a road to it", Tone::Warning)));
		p.after = a.plan.after; p.edges = a.plan.fresh;
		return p;
	}
	return Refused(land, what, why, where, there->outline, there);
}
/** The depot of this company here. */
static std::optional<Shed> OwnShed(const Ground &g, Vec2 p)
{
	Shed s;
	s.p = p;
	if (g.around->rails) for (auto &[id, d] : g.around->rails->depots) if (d.company == g.company && InDepot(d, p, 0.3)) { s.id = id; s.kind = Kind::Train; s.name = d.name.empty() ? "Your depot for trains" : d.name; return s; }
	if (g.around->streets) for (auto &[id, y] : g.around->streets->yards) if (y.company == g.company && InYard(y, p, 0.3)) { s.id = id; s.kind = Kind::Road; s.tram = y.tram; s.name = !y.name.empty() ? y.name : y.tram ? "Your depot for trams" : "Your depot for buses and trucks"; return s; }
	if (g.around->harbours) for (auto &[id, y] : g.around->harbours->yards) if (y.company == g.company) { Harbours one; one.yards[id] = y; if (OnHarbour(one, p, 0.3)) { s.id = id; s.kind = Kind::Ship; s.name = y.name.empty() ? "Your shipyard" : y.name; return s; } }
	return {};
}
static Preview DepotWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const int tab = std::clamp(h.ask.tab, 0, 3);
	/* A click on a depot that stands there opens it: nothing can be built on it, and this is what comes next. */
	if (const std::optional<Shed> own = OwnShed(g, h.at)) {
		Preview p;
		p.shown = p.ok = true; p.what = own->name;
		p.facts.push_back(Fact("A click", Say("opens it. There you buy vehicles")));
		p.marks.push_back(Spot({own->p.x, own->p.y, 0}, own->kind == Kind::Ship ? "Shipyard" : "Depot", Tone::Good));
		Act a = Go(About(h.ask, Window::Shed, own->kind, own->id));
		a.go->tab = 0; a.go->filter.clear(); a.go->picked.clear();
		a.put_away = Window::PlaceDepot;
		p.act = std::move(a);
		return p;
	}
	if (tab == 0) return TrainDepot(g, land, h);
	if (tab < 3) return StreetDepot(g, land, h, tab == 2);
	HarbourDraft d{HarbourTool::Shipyard, Mm(h.at.x), Mm(h.at.y)};
	const std::vector<int32_t> depths = DepthsFor(g.year, g.climate, 1e9);
	const bool digs = Yes(h.ask, D_DEEPEN, false) && !depths.empty();
	auto planned = [&](int32_t deep) { d.deepen = deep; return PlanHarbours(g.At(land), g.harbours, g.company, d, g.around.get(), true); };
	auto digging = [&](int32_t to) -> std::optional<int64_t> { HarbourDraft more = d; more.deepen = to; const HarbourPlan dug = PlanHarbours(g.At(land), g.harbours, g.company, more, g.around.get()); return dug.ok ? std::optional(dug.cost) : std::nullopt; };
	HarbourPlan plan = planned(digs ? depths.front() : 0);
	if (digs && !plan.ok) for (const int32_t to : depths) if (digging(to)) { plan = planned(to); break; }
	if (!plan.ok) {
		Preview p = Refused(land, "A shipyard", plan.problem, plan.where, plan.outline, GhostOf(g, plan));
		ShowWater(land, plan.outline, plan.depth, false, nullptr, 0, p);
		if (!digs && plan.depth) OfferDigging(depths, plan.depth, 0, digging, p);
		return p;
	}
	Preview p;
	p.what = "A shipyard";
	if (plan.depth) p.facts.push_back(Fact("Water", Say(Tenths(plan.depth / 10.0) + " m deep")));
	const auto yard = plan.harbours->yards.find(plan.fresh);
	const bool shallow = yard != plan.harbours->yards.end() && g.around->layout && AddShips(g, nullptr, yard->second.Gate(), digs ? plan.depth : 0, p);
	if (shallow && !digs) OfferDigging(depths, plan.depth, plan.cost, digging, p);
	Finish(g, p, plan.cost, false);
	Stand(land, GhostOf(g, plan), p, shallow);
	ShowWater(land, plan.outline, plan.depth, !plan.dig.empty(), nullptr, 0, p);
	p.commands = {By(h.ask, BuildHarbour{d})};
	return p;
}

/* ---------------------------------------------------------------- Railway stations */

enum { S_TRACKS, S_LONG, S_STYLE, S_TURN, S_JOIN, S_AREA };
static constexpr int LONG_USUAL = 200, TRACKS_USUAL = 2;
static const char *const STYLES[] = {"StationHalt", "StationVillage", "StationTown", "StationGlass"};
static Sheet StationPanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	const int tracks = Or(ask, S_TRACKS, TRACKS_USUAL), metres = Or(ask, S_LONG, LONG_USUAL), style = Or(ask, S_STYLE, int(StationStyle::Village));
	std::vector<Button> looks, counts, lengths;
	for (int i = 0; i < int(StationStyle::COUNT); i++) {
		const StyleSpec &spec = SpecOf(StationStyle(i));
		looks.push_back(Grey(Pictured(1 + i, ask, S_STYLE, i, i == style, STYLES[i], "Station", spec.name, "Only the look"), From(spec.from, year)));
	}
	KeyNext(looks, ask, Deed::NextSort);
	for (int n : {1, 2, 3, 4, 5, 6, 7, 8, 10, 12}) counts.push_back(NumberButton(10 + n, ask, S_TRACKS, n, n == tracks, std::to_string(n), n == 1 ? "One track" : std::to_string(n) + " tracks beside each other"));
	KeyNext(counts, ask, Deed::More, Deed::Fewer);
	for (int m : {60, 100, 140, 200, 260, 320, 400}) lengths.push_back(NumberButton(30 + m / 20, ask, S_LONG, m, m == metres, std::to_string(m) + " m", "Room for " + std::to_string(m / 20) + " wagons"));
	Sheet s = Panel(ask, {}, {Apart(ask, S_JOIN), Area(ask, S_AREA)}, {"One click. On your own track it becomes a platform beside that track.", "Elsewhere it comes with new tracks. Pull to give another length and direction."});
	Before(s, {Choices("Look", std::move(looks)), Choices("Number of tracks", std::move(counts)), Choices("Length", std::move(lengths)), Turning(ask, false)});
	return s;
}
static Preview StationWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const Place place = g.At(land);
	const Vec2 half = land.Reach();
	const rv::Area all{-half.x, -half.y, half.x, half.y};
	const int turn = h.ask.Filter(S_TURN) - 1, tracks = std::clamp(Or(h.ask, S_TRACKS, TRACKS_USUAL), 1, 12);
	StationDraft base;
	base.tracks = uint8_t(tracks);
	base.style = StationStyle(std::clamp(Or(h.ask, S_STYLE, int(StationStyle::Village)), 0, int(StationStyle::COUNT) - 1));
	base.join = Yes(h.ask, S_JOIN, false) ? JOIN_NONE : JOIN_NEAREST;
	StationDraft d = base;
	const bool pulled = h.Pulls() && (h.at - h.from).Length() > 20;
	const Hit near = g.net->Nearest(pulled ? h.from : h.at, 12, rv::Kind::Track);
	if (pulled) {
		d.ax = Mm(h.from.x); d.ay = Mm(h.from.y); d.bx = Mm(h.at.x); d.by = Mm(h.at.y);
		d.along = near.edge != 0;
		if (near.edge) { const Edge &e = *g.net->GetEdge(near.edge); d.other_side = e.path.Direction(near.s).Cross(h.from - e.path.At(near.s)) < 0; }
	} else {
		const Vec2 way = turn >= 0 ? WayOf(turn) : WayNear(*g.net, h.at).value_or(WayOf(int(h.ask.other % 24)));
		d = StationAt(place, g.around->layout, g.company, h.down ? h.from : h.at, Or(h.ask, S_LONG, LONG_USUAL), way, base, g.around.get());
	}
	if (d.along && turn >= 0 && turn % 2) d.other_side = !d.other_side;
	StationPlan plan = PlanStation(place, g.around->layout, g.company, d, all, g.around.get(), true);
	double moved = 0;
	if (!plan.ok && near.edge) if (StationSpot spot = NearestStation(place, g.around->layout, g.company, d, all, g.around.get()); spot.found) { d = spot.draft; plan = std::move(spot.plan); moved = spot.moved; }
	Preview p = TipOf(plan);
	if (!plan.ok) { Stand(land, GhostOf(g, plan), p); return p; }
	if (plan.along) p.what += ", beside this track";
	if (std::abs(moved) >= 1) p.facts.push_back(Fact("Moved", Say(Long(std::abs(moved)) + " along the track, where it fits", Tone::Warning)));
	if (plan.after) { for (uint32_t id : plan.fresh) if (const Edge *e = plan.after->GetEdge(id)) p.marks.push_back(LineOf(*e, Tone::Good)); p.after = plan.after; p.edges = plan.fresh; }
	AddServed(g, land, plan, p, Yes(h.ask, S_AREA, true));
	Finish(g, p, plan.cost);
	Stand(land, GhostOf(g, plan), p);
	ShowJoin(g, plan, p);
	p.commands = {By(h.ask, BuildStation{d})};
	return p;
}

/* ---------------------------------------------------------------- Stops on roads */

enum { T_SORT, T_BAYS, T_TURN, T_BOTH, T_JOIN, T_AREA, T_FREIGHT };
enum StopSort { InStreet, OneBay, WithBays, InHall, SORTS };
static Sheet StopPanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	const int tab = std::clamp(ask.tab, 0, 2);
	int sort = std::clamp(Or(ask, T_SORT, InStreet), 0, SORTS - 1);
	if (tab == 2 && sort == OneBay) sort = InStreet;
	static const char *const PICTURES[3][SORTS] = {{"BusStop", "BusBay", "BusYard", "BusHall"}, {"TruckStop", "TruckBay", "TruckYard", "TruckHall"}, {"TramStop", "", "TramYard", "TramHall"}};
	static const char *const ICONS[3][SORTS] = {{"BusStop", "BusStop", "Yard", "Hall"}, {"TruckStop", "TruckStop", "Yard", "Hall"}, {"TramStop", "", "Yard", "Hall"}};
	static const char *const TEXTS[SORTS] = {"On the road", "Bay beside the road", "Yard with bays", "Yard with a building"};
	static const char *const TIPS[SORTS] = {"They stop on the road itself. Also on a street of a town", "One bay beside the lane, so that others can pass", "Room for many at once, beside the road", "The same, with a roof over the bays"};
	std::vector<Button> sorts;
	for (int i = 0; i < SORTS; i++) if (*PICTURES[tab][i]) sorts.push_back(Pictured(1 + i, ask, T_SORT, i, i == sort, PICTURES[tab][i], ICONS[tab][i], TEXTS[i], TIPS[i]));
	KeyNext(sorts, ask, Deed::NextSort);
	std::vector<Part> parts;
	std::vector<Button> tabs;
	Button bus = Tab(10, ask, 0, "Bus", "Buses", "For people and mail"), truck = Tab(11, ask, 1, "Truck", "Trucks", "For all other cargo"), tram = Tab(12, ask, 2, "Tram", "Trams", "On rails in the road");
	parts.push_back(Choices("", {bus, truck, Grey(std::move(tram), From(SpecOf(RoadKind::Tramway).from, year))}));
	parts.push_back(Choices("Kind of stop", std::move(sorts)));
	std::vector<Button> options;
	if (sort >= WithBays) {
		std::vector<Button> bays;
		const int now = std::clamp(Or(ask, T_BAYS, 4), 2, 10);
		for (int n = 2; n <= 10; n++) bays.push_back(NumberButton(20 + n, ask, T_BAYS, n, n == now, std::to_string(n), "So many can stand there at once"));
		KeyNext(bays, ask, Deed::More, Deed::Fewer);
		parts.push_back(Choices("Number of bays", std::move(bays)));
	}
	if (sort == InStreet) options.push_back(Toggle(40, ask, T_BOTH, true, "Mirror", "Both sides", "One on each side of the road, for both directions"));
	if (tab == 2) options.push_back(Toggle(41, ask, T_FREIGHT, false, "Goods", "For cargo", "Trams that carry cargo. Otherwise for people and mail"));
	options.push_back(Apart(ask, T_JOIN)); options.push_back(Area(ask, T_AREA));
	Sheet s = Panel(ask, {}, std::move(options), {"Click on a road. The stop turns to the road by itself.", "Stops near each other become one station."});
	parts.push_back(Turning(ask, true, sort != InStreet || !Yes(ask, T_BOTH, true), "It has both sides already."));
	Before(s, std::move(parts));
	return s;
}
static Preview StopWork(const Ground &g, const Terrain &land, const Hand &h)
{
	static const char *const NAMES[3][SORTS] = {{"A bus stop", "A bay for buses", "A bus station", "A bus station"}, {"A truck stop", "A bay for trucks", "A yard for trucks", "A yard for trucks"}, {"A tram stop", "A tram stop", "A tram station", "A tram station"}};
	const int tab = std::clamp(h.ask.tab, 0, 2);
	int sort = std::clamp(Or(h.ask, T_SORT, InStreet), 0, SORTS - 1);
	if (tab == 2 && sort == OneBay) sort = InStreet;
	const bool both = Yes(h.ask, T_BOTH, true), turned = h.ask.Filter(T_TURN) == 2;
	const Hit near = g.net->Nearest(h.at, 14, rv::Kind::Road);
	const Vec2 at = turned && !(sort == InStreet && both) ? Mirrored(*g.net, rv::Kind::Road, h.at, 14) : h.at;
	StationDraft d;
	d.kind = tab == 1 || (tab == 2 && Yes(h.ask, T_FREIGHT, false)) ? StopKind::Truck : StopKind::Bus;
	d.ax = d.bx = Mm(at.x); d.ay = d.by = Mm(at.y);
	d.join = Yes(h.ask, T_JOIN, false) ? JOIN_NONE : JOIN_NEAREST;
	if (sort == InStreet) {
		d.both_sides = both;
		if (near.edge) { const Edge &e = *g.net->GetEdge(near.edge); d.other_side = e.path.Direction(near.s).Cross(at - e.path.At(near.s)) < 0; }
	} else {
		d.bays = sort == OneBay ? 1 : uint8_t(std::clamp(Or(h.ask, T_BAYS, 4), 2, 10));
		d.cover = sort == InHall; d.rails = tab == 2;
	}
	if (tab == 2 && near.edge) if (const Edge &e = *g.net->GetEdge(near.edge); !e.tram && e.road != RoadKind::Tramway) return Fail(NAMES[tab][sort], "There are no rails for trams here. Put rails in this road first.", e.At(near.s));
	const StationPlan plan = Planned(g, land, d);
	if (!plan.ok) return Refused(land, NAMES[tab][sort], plan.problem, plan.where, plan.outline, GhostOf(g, plan));
	Preview p;
	p.what = NAMES[tab][sort];
	AddServed(g, land, plan, p, Yes(h.ask, T_AREA, true));
	Finish(g, p, plan.cost);
	Stand(land, GhostOf(g, plan), p);
	ShowJoin(g, plan, p);
	p.commands = {By(h.ask, BuildStation{d})};
	return p;
}

/* ---------------------------------------------------------------- Signals */

enum { I_SORT, I_LOOK, I_BOTH, I_EVERY, I_FILL, I_TURN, I_JUNCTION };
static_assert(I_JUNCTION == SIGNAL_JUNCTION);
static constexpr int32_t LAMPS_FROM = 1935;  ///< From this year signals that look "by year" have lamps in the pictures.
static Sheet SignalPanel(const World &w, const Ask &ask)
{
	struct One { const char *picture, *text, *tip; };
	static const One ALL[] = {
		{"Path", "Path", "A train only waits when its own way is taken. The best choice nearly everywhere"},
		{"OneWay", "Path, one way", "The same, and no train passes it from behind"},
		{"Block", "Block", "One train at a time, up to the next signals"},
		{"Entrance", "Entrance", "Red when all exits behind it are red"},
		{"Exit", "Exit", "One of the ways out behind an entrance"},
		{"Combined", "Combined", "An exit, and the entrance to what follows"},
	};
	static const char *const ARMS[] = {"ArmsPath", "ArmsOneWay", "ArmsBlock", "ArmsEntrance", "ArmsExit", "ArmsCombined"}, *const LAMPS[] = {"LampsPath", "LampsOneWay", "LampsBlock", "LampsEntrance", "LampsExit", "LampsCombined"};
	const int now = std::clamp(Or(ask, I_SORT, 0), 0, 5), look = Or(ask, I_LOOK, int(SignalLook::ByYear));
	const bool lamps = look == int(SignalLook::Lamps) || (look == int(SignalLook::ByYear) && w.Money()->Today().year >= LAMPS_FROM);
	std::vector<Button> sorts;
	for (int i = 0; i < 6; i++) sorts.push_back(Pictured(1 + i, ask, I_SORT, i, i == now, (lamps ? LAMPS : ARMS)[i], i < 2 ? "PathSignal" : "Signal", ALL[i].text, ALL[i].tip));
	KeyNext(sorts, ask, Deed::NextSort);
	std::vector<Button> looks;
	const std::pair<const char *, const char *> LOOKS[] = {{"By year", "As they are made this year"}, {"Arms", "With an arm that goes up and down"}, {"Lamps", "With coloured lamps"}};
	for (int i = 0; i < 3; i++) looks.push_back(NumberButton(10 + i, ask, I_LOOK, i, i == look, LOOKS[i].first, LOOKS[i].second));
	std::vector<Button> every;
	const int far = Or(ask, I_EVERY, 250);
	for (int m : {50, 100, 150, 200, 250, 300, 400, 500, 750, 1000}) every.push_back(NumberButton(100 + m, ask, I_EVERY, m, m == far, std::to_string(m) + " m", "So far from each other, when you pull along a track"));
	KeyNext(every, ask, Deed::More, Deed::Fewer);
	Sheet s = Panel(ask, {}, {Toggle(40, ask, I_BOTH, false, "Mirror", "Both directions", "One on each side of the track"), Toggle(41, ask, I_FILL, false, "Next", "Up to the next switch", "One click fills the track, with that distance between them"), Toggle(42, ask, I_JUNCTION, false, "Join", "Around a junction", "One click puts a signal before each switch of a junction, where a waiting train blocks nobody. Tracks on which two trains would meet get none")},
		{"Click beside a track, on the right side for the trains that it is for.", "Click on a signal to turn it. Pull along a track for a row. That also changes the signals that stand there into this kind."});
	Before(s, {Choices("Kind of signal", std::move(sorts)), Choices("Look", std::move(looks)), Choices("Distance in a row", std::move(every)), Turning(ask, true, !Yes(ask, I_BOTH, false), "It has both sides already.")});
	return s;
}
static Preview SignalWork(const Ground &g, const Terrain &land, const Hand &h)
{
	static const SignalKind KINDS[] = {SignalKind::Path, SignalKind::Path, SignalKind::Block, SignalKind::Entrance, SignalKind::Exit, SignalKind::Combined};
	const int sort = std::clamp(Or(h.ask, I_SORT, 0), 0, 5);
	const bool turned = h.ask.Filter(I_TURN) == 2, pulled = h.Pulls() && (h.at - h.from).Length() > 25;
	RailDraft d;
	const Vec2 a = pulled || h.down ? h.from : h.at, from = turned ? Mirrored(*g.net, rv::Kind::Track, a, 6) : a;
	d.ax = Mm(from.x); d.ay = Mm(from.y); d.bx = Mm(h.at.x); d.by = Mm(h.at.y);
	d.drag = pulled; d.fill = !pulled && Yes(h.ask, I_FILL, false);
	if (!pulled && Yes(h.ask, I_JUNCTION, false)) { d.tool = RailTool::Junction; d.ax = Mm(a.x); d.ay = Mm(a.y); }
	d.kind = KINDS[sort]; d.one_way = sort == 1; d.both = Yes(h.ask, I_BOTH, false);
	d.look = SignalLook(std::clamp(Or(h.ask, I_LOOK, int(SignalLook::ByYear)), 0, int(SignalLook::COUNT) - 1));
	d.every = std::clamp(Or(h.ask, I_EVERY, 250), 50, 1000);
	const RailPlan plan = PlanRails(g.At(land), g.tracks, g.around->layout, g.company, d, g.longest, g.around.get());
	if (!plan.ok) return Fail("Signals", plan.problem, plan.where);
	Preview p;
	p.what = Many(int64_t(plan.fresh.size()), "signal", "signals");
	for (uint32_t id : plan.fresh) if (auto x = plan.rails->signals.find(id); x != plan.rails->signals.end()) if (const Edge *e = g.net->GetEdge(x->second.edge)) {
		p.marks.push_back(Spot(e->At(x->second.s), sort < 2 ? "PathSignal" : "Signal", Tone::Good));
		if (p.marks.size() > 200) break;
	}
	if (plan.single) p.facts.push_back(Fact("Without a signal", Say(Many(plan.single, "single track", "single tracks"))));
	if (plan.room < 1e8) p.facts.push_back(Fact("Room behind it", Number(plan.room, Measure::Metres, plan.tight ? Tone::Warning : Tone::Normal)));
	if (plan.tight) p.facts.push_back(Fact("Look out", Say("your longest train stands on the switch when it waits here", Tone::Warning)));
	Finish(g, p, plan.cost, false);
	p.commands = {By(h.ask, BuildRails{d})};
	return p;
}

/* ---------------------------------------------------------------- Docks */

enum { K_SIZE, K_TURN, K_JOIN, K_AREA, K_DEEPEN };
static Sheet DockPanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	static const char *const PICTURES[] = {"DockLanding", "DockQuay", "DockHarbour"};
	const int now = std::clamp(Or(ask, K_SIZE, 1), 1, DOCKS);
	std::vector<Button> sizes;
	for (int i = 1; i <= DOCKS; i++) {
		const DockSpec &spec = DockOf(i);
		sizes.push_back(Grey(Pictured(i, ask, K_SIZE, i, i == now, PICTURES[i - 1], "Dock", spec.name, Long(spec.length) + " for ships, in water of " + std::to_string(spec.depth / 10) + " m" + (spec.cranes ? ". Cranes load faster" : "")), From(spec.from, year)));
	}
	KeyNext(sizes, ask, Deed::NextSort);
	Sheet s = Panel(ask, {}, {Digging(ask, K_DEEPEN), Apart(ask, K_JOIN), Area(ask, K_AREA)}, {"Click at the shore. The dock turns to the water by itself."});
	Before(s, {Choices("How large", std::move(sizes)), Turning(ask, false)});
	return s;
}
static Preview DockWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const int size = std::clamp(Or(h.ask, K_SIZE, 1), 1, DOCKS), turn = h.ask.Filter(K_TURN) - 1;
	StationDraft d;
	d.kind = StopKind::Dock; d.bays = uint8_t(size);
	d.ax = d.bx = Mm(h.at.x); d.ay = d.by = Mm(h.at.y);
	if (turn >= 0) { const Vec2 to = h.at + WayOf(turn) * 1000; d.has_dir = true; d.dx = Mm(to.x); d.dy = Mm(to.y); }
	d.join = Yes(h.ask, K_JOIN, false) ? JOIN_NONE : JOIN_NEAREST;
	const std::vector<int32_t> depths = DepthsFor(g.year, g.climate, DockOf(size).length);
	const bool digs = Yes(h.ask, K_DEEPEN, false) && !depths.empty();
	d.deepen = digs ? depths.front() : 0;
	auto digging = [&](int32_t to) -> std::optional<int64_t> { StationDraft more = d; more.deepen = to; const StationPlan dug = Planned(g, land, more); return dug.ok ? std::optional(dug.cost) : std::nullopt; };
	StationPlan plan = Planned(g, land, d);
	if (digs && !plan.ok) for (const int32_t to : depths) if (digging(to)) { d.deepen = to; plan = Planned(g, land, d); break; }
	const Berth *dock = nullptr;
	double longest = 0; // Of the ships that lie there.
	if (plan.layout) for (auto i = plan.layout->berths.lower_bound(g.around->layout->next); i != plan.layout->berths.end(); ++i) if (i->second.kind == StopKind::Dock) dock = &i->second;
	if (dock) for (const ShipModel &m : ShipModels()) if (OnSale(m, g.year, g.climate) && m.length / 10.0 <= DockLength(*dock)) longest = std::max(longest, m.length / 10.0);
	if (!plan.ok) {
		Preview p = Refused(land, DockOf(size).name, plan.problem, plan.where, plan.outline, GhostOf(g, plan));
		ShowWater(land, plan.outline, plan.depth, false, dock, longest, p);
		if (!digs && plan.depth) OfferDigging(depths, plan.depth, 0, digging, p);
		return p;
	}
	Preview p;
	p.what = DockOf(size).name;
	if (plan.depth) p.facts.push_back(Fact("Water", Say(Tenths(plan.depth / 10.0) + " m deep")));
	const bool shallow = AddShips(g, &plan, {}, digs ? plan.depth : 0, p);
	if (shallow && !digs) OfferDigging(depths, plan.depth, plan.cost, digging, p);
	AddShores(g, *plan.layout, plan.station, h.at, AddServed(g, land, plan, p, Yes(h.ask, K_AREA, true)), p);
	Finish(g, p, plan.cost);
	Stand(land, GhostOf(g, plan), p, shallow);
	ShowWater(land, plan.outline, plan.depth, !plan.dig.empty(), dock, longest, p);
	ShowJoin(g, plan, p);
	p.commands = {By(h.ask, BuildStation{d})};
	return p;
}

/* ---------------------------------------------------------------- Airports */

enum { A_SIZE, A_TURN, A_MIRROR, A_JOIN, A_AREA };
static int UsualField(const Ask &ask, int32_t year)
{
	if (ask.tab == 1) return 5;
	int best = 1;
	for (int i = 1; i <= 4; i++) if (FieldOf(i).from <= year && year <= FieldOf(i).until) { best = i; break; }
	return best;
}
static int FieldNow(const Ask &ask, int32_t year)
{
	const int v = Or(ask, A_SIZE, UsualField(ask, year));
	return v >= 1 && v <= FIELDS && (FieldOf(v).length <= 0) == (ask.tab == 1) ? v : UsualField(ask, year);
}
const PlaneModel *Farthest(const World &w, bool rises)
{
	const PlaneModel *best = nullptr;
	if (w.Money()->settings[Setting::AirRange]) for (const PlaneModel &m : PlaneModels()) if (m.Rises() == rises && OnSale(m, w.Money()->Today().year, w.Money()->settings[Setting::Climate]) && (!best || m.range > best->range)) best = &m;
	return best;
}
static Sheet AirportPanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	static const char *const PICTURES[] = {"AirportGrass", "AirportTown", "AirportCity", "AirportLarge", "Heliport", "HeliportHangar", "AirportCommuter", "AirportVast"};
	static const int SIZES[] = {1, 7, 2, 3, 4, 8, 5, 6}; // From small to large.
	const int now = FieldNow(ask, year);
	std::vector<Button> kinds;
	for (const int i : SIZES) {
		const FieldSpec &f = FieldOf(i);
		if ((f.length <= 0) != (ask.tab == 1)) continue;
		const std::string tip = (f.length > 0 ? "Runway of " + Long(f.length) + ", " : std::string()) + Many(f.stands, "stand", "stands") + ", " + (f.hangars ? Many(f.hangars, "hangar", "hangars") : std::string("no hangar")) + ". Noise " + std::to_string(f.noise);
		kinds.push_back(Grey(Pictured(i, ask, A_SIZE, i, i == now, PICTURES[i - 1], f.length <= 0 ? "Helipad" : "Airport", f.name, tip), year < f.from ? From(f.from, year) : year > f.until ? "Not built any more since " + std::to_string(f.until) + "." : ""));
	}
	KeyNext(kinds, ask, Deed::NextSort);
	const FieldSpec &f = FieldOf(now);
	Part facts;
	facts.kind = Part::Kind::Facts;
	if (f.length > 0) facts.rows.push_back(Fact("Runway", Number(f.length, Measure::Metres)));
	facts.rows.push_back(Fact("Stands", Say(std::to_string(f.stands) + ", later up to " + std::to_string(f.most_stands))));
	facts.rows.push_back(Fact("Hangars", f.hangars ? Say(std::to_string(f.hangars)) : Say("none: buy helicopters elsewhere", Tone::Warning)));
	facts.rows.push_back(Fact("Noise for the town", Number(f.noise, Measure::Count)));
	if (const PlaneModel *m = Farthest(w, ask.tab == 1)) facts.rows.push_back(Fact("The longest flight now", Say(Long(m->range) + ", " + m->name)));
	for (size_t i = 0; i < facts.rows.size(); i++) facts.rows[i].key = i + 1;
	Sheet s = Panel(ask, {}, {Toggle(40, ask, A_MIRROR, false, "Mirror", "Other side", "The building on the other side of the runway"), Apart(ask, A_JOIN), Area(ask, A_AREA)}, {"Click on level land. Towns do not like the noise.", "The hangar is the depot for aircraft."});
	auto tab = [&](int id, int t, const char *icon, const char *text, const char *tip) { Ask to = ask.With(A_SIZE, 0); to.tab = t; Button b = Press(id, icon, text, tip, Go(to)); b.pressed = (ask.tab == 1) == (t == 1); b.shape = Shape::Tab; return b; };
	Before(s, {Choices("", {tab(50, 0, "Airport", "Airports", "With a runway"), tab(51, 1, "Helipad", "Helicopters", "Without a runway")}), Choices("Kind of airport", std::move(kinds)), std::move(facts), Turning(ask, false)});
	return s;
}
/** "350 m to the north-east", as the compass on the map has it. */
static std::string Towards(Vec2 way)
{
	static const char *const SIDES[] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
	return Long(way.Length()) + " to the " + SIDES[int(std::lround(Atan2(way.x * EAST, way.y) / (PI / 4)) + 8) % 8];
}
static Preview AirportWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const int size = FieldNow(h.ask, g.year), turn = h.ask.Filter(A_TURN) - 1;
	const FieldSpec &f = FieldOf(size);
	StationDraft d;
	d.kind = StopKind::Air; d.bays = uint8_t(size); d.field.mirror = Yes(h.ask, A_MIRROR, false);
	d.ax = d.bx = Mm(h.at.x); d.ay = d.by = Mm(h.at.y);
	const Vec2 to = h.at + (turn >= 0 ? WayOf(turn) : WayNear(*g.net, h.at, 400).value_or(WayOf(int(h.ask.other % 24)))) * 1000;
	d.has_dir = true; d.dx = Mm(to.x); d.dy = Mm(to.y);
	d.join = Yes(h.ask, A_JOIN, false) ? JOIN_NONE : JOIN_NEAREST;
	const StationPlan plan = Planned(g, land, d);
	if (!plan.ok) {
		Preview p = Refused(land, f.name, plan.problem, plan.where, plan.outline, GhostOf(g, plan));
		if (h.rests < SEARCH_AFTER) return p;
		const Vec2 half = land.Reach();
		const StationSpot spot = NearestStation(g.At(land), g.around->layout, g.company, d, {-half.x, -half.y, half.x, half.y}, g.around.get());
		if (!spot.found) { p.facts.push_back(Fact("Nearest place", Say("none within " + Long(2000), Tone::Warning))); return p; }
		const Vec2 there{spot.draft.ax / 1000.0, spot.draft.ay / 1000.0}, way = (Vec2{spot.draft.dx / 1000.0, spot.draft.dy / 1000.0} - there).Unit();
		const int turned = int(std::lround(std::acos(std::clamp(way.Dot((to - h.at).Unit()), -1.0, 1.0)) * 180 / PI));
		p.facts.push_back(Fact("Nearest place", Say((spot.moved >= 1 ? Towards(there - h.at) : std::string("here")) + (turned ? ", turned by " + std::to_string(turned) + " degrees" : ""), Tone::Good)));
		p.facts.push_back(Fact("Price there", Number(double(spot.plan.cost), Measure::Money)));
		if (!spot.plan.outline.corners.empty()) p.marks.push_back(Edging(land, spot.plan.outline.corners, Tone::Good));
		p.marks.push_back(Spot({there.x, there.y, 0}, f.length <= 0 ? "Helipad" : "Airport", Tone::Good));
		return p;
	}
	Preview p;
	p.what = f.name;
	AddServed(g, land, plan, p, Yes(h.ask, A_AREA, true));
	/* Before it is paid: an aircraft of this year may not come as far as the airport that is there. */
	double near = 1e18;
	for (auto &[id, b] : g.around->layout->berths) if (const auto o = g.around->layout->owners.find(b.station); b.kind == StopKind::Air && b.station != plan.station && !b.line.empty() && o != g.around->layout->owners.end() && o->second == g.company) near = std::min(near, (b.line.front() - h.at).Length());
	if (near < 1e18) p.facts.push_back(Fact("To your nearest airport", g.flight && near > g.flight ? Say(Long(near) + ". Too far: aircraft fly " + Long(g.flight) + " now", Tone::Bad) : Say(Long(near))));
	Finish(g, p, plan.cost);
	Stand(land, GhostOf(g, plan), p);
	ShowJoin(g, plan, p);
	p.commands = {By(h.ask, BuildStation{d})};
	return p;
}

/* ---------------------------------------------------------------- Raise, lower, smooth, flatten */

static Sheet MouldPanel(const World &, const Ask &ask)
{
	std::vector<Button> tabs = {Tab(1, ask, 0, "Raise", "Raise", "Higher, as long as you hold the button"), Tab(2, ask, 1, "Lower", "Lower", "Deeper, as long as you hold the button"), Tab(3, ask, 2, "Smooth", "Smooth", "Takes away bumps"), Tab(4, ask, 3, "Flatten", "Flatten", "As high as where you begin")};
	const Deed KEYS[] = {Deed::Raise, Deed::Lower, Deed::Smooth, Deed::Flatten};
	for (size_t i = 0; i < 4; i++) KeyOn(tabs[i], ask, KEYS[i]);
	return Panel(ask, std::move(tabs), {Slider(10, ask, 0, 45, "Look", "Size", "How wide the brush is. Ctrl and the wheel do the same", 8, 200, 1, " m"), Slider(11, ask, 1, 100, "Fast", "Strength", "How fast it works", 25, 400, 25, "%", Measure::Percent)}, {"Keep the button down and move.", "Moving earth costs more, the higher or deeper you go."});
}
/** For who digs by hand before a dock or shipyard: which water must be deep, how deep it is now and how much is still to dig. */
static void NeedsDepth(const Ground &g, const Terrain &land, Vec2 at, double radius, Preview &p)
{
	if (!g.chart) return;
	if (const double deep = g.chart->Depth(at); deep > 0) p.facts.push_back(Fact("Water here", Say(Tenths(deep) + " m deep")));
	struct Near { double far = 1e18; std::vector<Vec2> water; double quay = 1e9; const char *what = ""; } near;
	auto look = [&](const std::vector<Vec2> &water, double quay, const char *what) { if (const double far = ((water[0] + water[2]) * 0.5 - at).Length(); far < near.far) near = {far, water, quay, what}; };
	if (g.around->layout) for (auto &[id, s] : g.around->layout->slabs) if (const auto o = g.around->layout->owners.find(s.station); s.dock && !s.rig && o != g.around->layout->owners.end() && o->second == g.company) look(WaterOf(s), DockOf(s.dock).length, "Before your dock");
	if (g.around->harbours) for (auto &[id, y] : g.around->harbours->yards) if (y.company == g.company) look(WaterOf(y), 1e9, "Before your shipyard");
	const int32_t need = DeepFor(g.year, g.climate, near.quay);
	if (near.far > radius + 150 || !need) return;
	/* The least, away from the quay: the chart gives the least around each point. */
	double now = 1e9;
	for (double a : {0.125, 0.375, 0.625, 0.875}) for (double b : {0.3, 0.6, 0.9}) now = std::min(now, g.chart->Depth(near.water[0] + (near.water[1] - near.water[0]) * a + (near.water[3] - near.water[0]) * b));
	const double dig = need / 10.0 - now;
	p.facts.push_back(Fact(near.what, Say(Tenths(now) + " m now")));
	p.facts.push_back(Fact("Ships of today need", Say(Tenths(need / 10.0) + " m")));
	p.facts.push_back(Fact("Still to dig", dig > 0.05 ? Say(Tenths(dig) + " m", Tone::Warning) : Say("nothing: it is deep enough", Tone::Good)));
	Outline water;
	water.water = near.water;
	ShowWater(land, water, int32_t(std::lround(now * 10)), dig <= 0.05, nullptr, 0, p);
}
static Preview MouldWork(const Ground &g, const Terrain &land, const Hand &h)
{
	static const Brush BRUSHES[] = {Brush::Raise, Brush::Lower, Brush::Smooth, Brush::Flatten};
	static const char *const NAMES[] = {"Raise land", "Lower land", "Smooth land", "Flatten land"};
	const int tab = std::clamp(h.ask.tab, 0, 3);
	const double radius = std::clamp(Or(h.ask, 0, 45), 8, 200);
	Preview p;
	p.shown = true; p.what = NAMES[tab]; p.marks = {Round(h.at, radius, Tone::Normal)};
	Sculpt c;
	c.brush = BRUSHES[tab]; c.x = Mm(h.at.x); c.y = Mm(h.at.y); c.radius = Mm(radius); c.strength = std::clamp(Or(h.ask, 1, 100), 25, 400) * 10;
	c.microseconds = int32_t(std::clamp(h.level, 0.0, 0.1) * 1e6); c.stroke = h.stroke;
	if (tab == 3) c.level = Mm(h.ends.empty() ? land.Height(h.at.x, h.at.y) : h.ends[0].z);
	p.problem = g.council; p.ok = p.problem.empty();
	if (tab == 1) { NeedsDepth(g, land, h.at, radius, p); WarnOfWater(g, land, h.at, radius, {}, p); }
	if (tab == 3) WarnOfWater(g, land, h.at, radius, c.level / 1000.0, p);
	p.commands = {By(h.ask, c)};
	return p;
}

/* ---------------------------------------------------------------- Taking away */

Preview TakeAway(const Ground &g, const Terrain &land, const Hand &h)
{
	auto none = [&](const char *what) { Preview p; p.shown = true; p.what = "Take away"; p.problem = std::string("Point at ") + what + "."; return p; };
	if (h.ask.window == Window::PlaceSignals) {
		RailDraft d;
		const bool pulled = h.Pulls() && (h.at - h.from).Length() > 25;
		const Vec2 a = pulled ? h.from : h.at;
		d.tool = RailTool::Remove; d.drag = pulled; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(h.at.x); d.by = Mm(h.at.y);
		const Rails &old = *g.around->rails;
		if (!pulled) {
			/* Never the depot or the waypoint that is nearer. */
			bool any = false;
			for (auto &[id, x] : old.signals) if (x.company == g.company) if (const Edge *e = g.net->GetEdge(x.edge)) any |= (e->path.At(x.s) - h.at).Length() < 12;
			if (!any) return none("one of your signals, or pull along the track");
		}
		const RailPlan plan = PlanRails(g.At(land), g.tracks, g.around->layout, g.company, d, g.longest, g.around.get());
		if (!plan.ok) return Fail("Take away signals", plan.problem, plan.where);
		if (plan.rails->depots.size() != old.depots.size()) return none("one of your signals");
		Preview p;
		int64_t gone = 0;
		for (auto &[id, x] : old.signals) if (!plan.rails->signals.contains(id)) { gone++; if (const Edge *e = g.net->GetEdge(x.edge); e && p.marks.size() < 200) p.marks.push_back(Spot(e->At(x.s), "Signal", Tone::Bad)); }
		p.what = "Take away " + Many(gone, "signal", "signals");
		Finish(g, p, plan.cost, false);
		p.commands = {By(h.ask, BuildRails{d})};
		return p;
	}
	const Target t = FindTarget(*g.net, *g.houses, h.at, g.around.get());
	const Edge *e = t.edge ? g.net->GetEdge(t.edge) : nullptr;
	bool good = false;
	const char *what = "";
	switch (h.ask.window) {
		case Window::Draw: {
			const rv::Kind kind = h.ask.tab == 0 ? rv::Kind::Track : h.ask.tab == 3 ? rv::Kind::Canal : rv::Kind::Road;
			good = e && e->kind == kind && !t.platform && !t.depot && !t.yard && !t.harbour && !t.building; what = kind == rv::Kind::Track ? "a track" : kind == rv::Kind::Canal ? "a canal" : "a road"; break;
		}
		case Window::PlaceDepot: good = t.depot || t.yard || (t.harbour && g.harbours->yards.contains(t.harbour)); what = "one of your depots"; break;
		default: good = t.platform != 0; what = "a part of one of your stations"; break;
	}
	return good ? DemolishWork(g, land, h) : none(what);
}

/* ---------------------------------------------------------------- The list */

const std::vector<Kit> &PlaceKits()
{
	using G = Kit::Grip;
	static const char *const STATION = "a new station";
	static const std::vector<Kit> LIST = {
		{Window::PlaceDepot, "Depots", "Depot", "Where vehicles are bought and serviced", G::Click, nullptr, DepotPanel, DepotWork, -1, 0, 0, 0, D_TURN, 24},
		{Window::PlaceStation, "Railway station", "Station", "Platforms for trains", G::Pull, STATION, StationPanel, StationWork, -1, 0, 0, 0, S_TURN, 24},
		{Window::PlaceStop, "Stops", "BusStop", "Stops for buses, trucks and trams", G::Click, STATION, StopPanel, StopWork, -1, 0, 0, 0, T_TURN, 2},
		{Window::PlaceSignals, "Signals", "Signal", "They keep trains apart", G::Pull, nullptr, SignalPanel, SignalWork, -1, 0, 0, 0, I_TURN, 2},
		{Window::PlaceDock, "Docks", "Dock", "Where ships load and unload", G::Click, STATION, DockPanel, DockWork, -1, 0, 0, 0, K_TURN, 24},
		{Window::PlaceAirport, "Airports", "Airport", "Where aircraft land", G::Click, STATION, AirportPanel, AirportWork, -1, 0, 0, 0, A_TURN, 24},
		{Window::Mould, "Hills and valleys", "Raise", "Raise, lower, smooth or flatten land", G::Brush, "digging", MouldPanel, MouldWork, 0, 8, 200, 45},
	};
	return LIST;
}

} // namespace rvui
