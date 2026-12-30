// Riverfold: tools for stations and airports that exist, and help for the tools of the game: who a station serves, claimed track, and money that floats up.
#include "toolkit.h"
#include "garage.h"
#include "rv/airfield.h"
#include "rv/survey.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- A station that exists */

static Sheet ImprovePanel(const World &, const Ask &ask)
{
	static const char *const HELP[] = {"Click beside your platforms, on the side where people must come in.", "Click on a yard with bays to put a building over it.", "Click on your headquarters. Helicopters can land on its roof then."};
	return Panel(ask, {Tab(1, ask, 0, "Entrance", "Entrance", "A second entrance, with a bridge over the tracks"), Tab(2, ask, 1, "Hall", "Building", "A building over the bays of a yard"), Tab(3, ask, 2, "Helipad", "Roof", "A landing for helicopters on your headquarters")}, {}, {HELP[std::clamp(ask.tab, 0, 2)]});
}
static StationPlan Planned(const Ground &g, const Terrain &land, const StationDraft &d) { const Vec2 half = land.Reach(); return PlanStation(g.At(land), g.around->layout, g.company, d, {-half.x, -half.y, half.x, half.y}, g.around.get()); }
static Preview ImproveWork(const Ground &g, const Terrain &land, const Hand &h)
{
	static const char *const NAMES[] = {"A second entrance", "A building over the bays", "A landing for helicopters"};
	const int tab = std::clamp(h.ask.tab, 0, 2);
	StationDraft d;
	d.ax = d.bx = Mm(h.at.x); d.ay = d.by = Mm(h.at.y);
	if (tab == 0) d.door = true;
	if (tab == 1) { d.kind = StopKind::Bus; d.cover = true; }
	if (tab == 2) { d.kind = StopKind::Air; d.roof = true; }
	const StationPlan plan = Planned(g, land, d);
	if (!plan.ok) return Fail(NAMES[tab], plan.problem, plan.where);
	Preview p;
	p.what = NAMES[tab];
	const Vec3 at = plan.area.empty() ? Vec3{h.at.x, h.at.y, 0} : plan.area[plan.area.size() / 2];
	static const char *const ICONS[] = {"Entrance", "Hall", "Helipad"};
	if (tab == 0) for (auto &[id, s] : plan.layout->slabs) if (auto o = g.around->layout->slabs.find(id); s.door >= 0 && (o == g.around->layout->slabs.end() || o->second.door < 0)) {
		const Vec3 out = s.DoorAt();
		Mark way;
		way.points = {s.At(s.door), out}; way.wide = 3; way.hangs = true;
		p.marks = {way, Spot(out, ICONS[0], Tone::Good)};
		p.facts.push_back(Fact("Across the tracks", Number(plan.length, Measure::Metres)));
	}
	if (tab) p.marks = {Round(at.XY(), tab == 1 ? 15 : 10, Tone::Good), Spot(at, ICONS[tab], Tone::Good)};
	Finish(g, p, plan.cost);
	p.commands = {By(h.ask, BuildStation{d})};
	return p;
}

/* ---------------------------------------------------------------- An airport that exists */

static const Slab *FieldAt(const Layout &l, uint8_t company, Vec2 p)
{
	const uint32_t id = PartAt(l, p, 3);
	auto s = l.slabs.find(id);
	return s != l.slabs.end() && s->second.field.size && rv::ItemOf(l.owners, s->second.station) == company ? &s->second : nullptr;
}
static StationDraft Another(const Ask &ask, const Slab &s)
{
	StationDraft d;
	d.kind = StopKind::Air; d.along = true;
	const Vec3 m = s.At(s.Length() / 2);
	const Vec2 to = m.XY() + s.Direction(s.Length() / 2) * 1000;
	d.ax = d.bx = Mm(m.x); d.ay = d.by = Mm(m.y); d.has_dir = true; d.dx = Mm(to.x); d.dy = Mm(to.y);
	const int size = std::clamp(Or(ask, 0, s.field.size), 1, FIELDS);
	const bool same = size == s.field.size;
	const FieldSpec &f = FieldOf(size);
	d.bays = uint8_t(size); d.field.size = uint8_t(size);
	d.field.stands = uint8_t(std::clamp(Or(ask, 1, same ? s.field.stands : f.stands), std::min(1, f.most_stands), f.most_stands));
	d.field.hangars = uint8_t(std::clamp(Or(ask, 2, same ? s.field.hangars : f.hangars), 0, f.most_hangars));
	d.field.runways = f.length > 0 ? uint8_t(std::clamp(Or(ask, 3, same ? s.field.runways : 1), 1, f.most_runways)) : 0;
	d.field.length = f.length > 0 ? std::clamp(Or(ask, 4, same ? s.field.length : int(f.length)), int(f.length), std::max(int(f.length), int(f.most_length))) : 0;
	d.field.mirror = Yes(ask, 5, s.field.mirror);
	return d;
}
static Sheet AirfieldPanel(const World &w, const Ask &ask)
{
	const Layout &l = *w.Stops()->Plan();
	Sheet s = Panel(ask, {}, {}, {"Click on one of your airports to change it."});
	if (!ask.about) {
		Part table;
		table.kind = Part::Kind::Table; table.title = "Your airports"; table.empty = "You have no airports yet.";
		table.columns = {Title(ask, 0, "Name", "A long name of an airport", false, true), Title(ask, 0, "Kind", "International airport"), Title(ask, 0, "Stands", "99", true)};
		std::vector<Item> items;
		for (auto &[id, x] : l.slabs) if (x.field.size && rv::ItemOf(l.owners, x.station) == ask.company) items.push_back({id, 0, Lower(rv::ItemOf(w.Stops()->all, x.station).name)});
		Choose(items, ask, false, table);
		for (const Item &i : items) {
			const Slab &x = rv::ItemOf(l.slabs, uint32_t(i.key));
			Row r;
			r.key = i.key; r.cells = {Say(rv::ItemOf(w.Stops()->all, x.station).name), Say(FieldOf(x.field.size).name), Number(x.field.stands, Measure::Count)};
			Ask to = ask; to.about = x.id; to.filter.clear(); to.from = 0;
			r.act = Go(to);
			table.rows.push_back(std::move(r));
		}
		s.from = table.from;
		s.parts.push_back(std::move(table));
		return s;
	}
	Ask list = ask;
	list.about = 0; list.filter.clear();
	s.back = list;
	auto found = l.slabs.find(ask.about);
	if (found == l.slabs.end() || !found->second.field.size || rv::ItemOf(l.owners, found->second.station) != ask.company) { s.gone = true; return s; }
	const Slab &x = found->second;
	const int32_t year = w.Money()->Today().year;
	const Eyes eyes(w);
	const Planes::Report report = w.Air()->ReportOf(x.id, eyes.scene);
	s.title = rv::ItemOf(w.Stops()->all, x.station).name;
	s.parts.clear();

	Part now;
	now.kind = Part::Kind::Facts;
	now.rows = {Fact("Kind", Say(FieldOf(x.field.size).name)), Fact("Stands", Say(std::to_string(report.used) + " of " + std::to_string(report.stands) + " in use")), Fact("Hangars", Number(x.field.hangars, Measure::Count))};
	if (x.field.runways) now.rows.push_back(Fact("Runway", Number(x.field.length, Measure::Metres)));
	if (report.above) now.rows.push_back(Fact("Waiting in the air", Number(report.above, Measure::Count, Tone::Warning)));
	for (size_t i = 0; i < now.rows.size(); i++) now.rows[i].key = i + 1;
	Part words;
	if (!report.text.empty()) words.rows.push_back(Sentence(report.text, report.above ? Tone::Warning : Tone::Normal));

	Part use;
	use.kind = Part::Kind::Buttons;
	use.buttons.push_back(Press(1, report.closed ? "Unlocked" : "Closed", report.closed ? "Open" : "Close", report.closed ? "Aircraft may land here again" : "Nobody lands here any more. Those on the ground may leave. Do this before you rebuild it", Send(ask, {By(ask, PlaneCommand{CloseAirport{x.id, !report.closed}})}, report.closed ? "The airport is open" : "The airport is closed for landings")));
	Act show;
	show.look = Look{x.At(x.Length() / 2).XY(), 900};
	use.buttons.push_back(Press(2, "Place", "Show", "Go there", show));

	/* What it could become. */
	const StationDraft d = Another(ask, x);
	const FieldSpec &f = FieldOf(d.bays);
	Part to;
	to.kind = Part::Kind::Buttons; to.title = "Rebuild it";
	std::vector<Option> kinds;
	for (int i = 1; i <= FIELDS; i++) { const FieldSpec &k = FieldOf(i); const bool can = (k.from <= year && year <= k.until) || i == x.field.size; kinds.push_back({i, k.length > 0 ? "Airport" : "Helipad", k.name, can, can ? "" : year < k.from ? "Not before " + std::to_string(k.from) + "." : "Nobody builds this any more.", false, -1}); }
	Button size = Menu(10, ask, 0, x.field.size, "What kind of airport it becomes", kinds);
	const auto old = size.then;
	size.then = [old](const Given &g) { Act a = old(g); a.go->filter.resize(1); return a; }; // The other numbers begin again.
	to.buttons.push_back(std::move(size));
	if (f.most_stands > 1) to.buttons.push_back(Slider(11, ask, 1, d.field.stands, "Aircraft", "Stands", "Places where aircraft load", 1, f.most_stands, 1, "", Measure::Count));
	if (f.most_hangars > 0) to.buttons.push_back(Slider(12, ask, 2, d.field.hangars, "Depot", "Hangars", "Where aircraft are bought and serviced", 0, f.most_hangars, 1, "", Measure::Count));
	if (f.most_runways > 1) to.buttons.push_back(Slider(13, ask, 3, d.field.runways, "Airport", "Runways", "With two of them more aircraft can come", 1, f.most_runways, 1, "", Measure::Count));
	if (f.length > 0 && f.most_length > f.length) to.buttons.push_back(Slider(14, ask, 4, d.field.length, "Highway", "Runway", "Fast aircraft need a long one", int(f.length), int(f.most_length), 50, " m"));
	Button side = Press(15, "TurnRound", "Other side", "The buildings on the other side of the runway", Go(ask.With(5, d.field.mirror ? 1 : 2)));
	side.pressed = d.field.mirror != x.field.mirror;
	to.buttons.push_back(std::move(side));

	const bool same = d.field == x.field;
	Part go;
	go.kind = Part::Kind::Buttons;
	Act build = Send(ask, {By(ask, BuildStation{d})}, "The airport is rebuilt");
	build.go = ask; build.go->filter.clear();
	std::string why = same ? "It is like this already." : "";
	Part facts;
	facts.kind = Part::Kind::Facts;
	if (!same) {
		const Vec2 half = w.land.Reach();
		const auto around = w.Around(ask.company);
		const StationPlan plan = PlanStation(w.Here(), w.Stops()->Plan(), ask.company, d, {-half.x, -half.y, half.x, half.y}, around.get());
		why = plan.ok ? w.Air()->Danger(*plan.layout) : plan.problem;
		if (why.empty()) if (const TownData *t = w.Cities()->At({Metres(d.ax), Metres(d.ay)}, 60); t && !w.Money()->settings[Setting::Creative]) why = w.Cities()->Refuses(t->id, ask.company, "a new station", w.Money()->settings[Setting::Councils]);
		if (why.empty()) why = w.Money()->CannotPay(ask.company, plan.cost);
		if (plan.ok) facts.rows.push_back(Fact("Price", Say(Cash(plan.cost))));
	}
	if (!same && !why.empty()) facts.rows.push_back(Fact("", Say(why, Tone::Bad)));
	for (size_t i = 0; i < facts.rows.size(); i++) facts.rows[i].key = i + 1;
	Button main = Press(20, "Check", "Rebuild", "Change the airport to this", build);
	main.shape = Shape::Main;
	go.buttons.push_back(Grey(std::move(main), why));
	for (Part *p : {&now, &words, &use, &to, &facts, &go}) if (!p->rows.empty() || !p->buttons.empty()) s.parts.push_back(std::move(*p));
	return s;
}
static Preview AirfieldWork(const Ground &g, const Terrain &, const Hand &h)
{
	const Slab *s = FieldAt(*g.around->layout, g.company, h.at);
	if (!s) return Fail("An airport", "Click on one of your airports.");
	Preview p;
	p.shown = p.ok = true; p.what = FieldOf(s->field.size).name;
	p.facts = {Fact("A click", Say("opens its window"))};
	for (const Corridor &pad : PadsOf(*s)) p.marks.push_back(OfPad(pad, Tone::Good));
	Ask to = h.ask;
	to.about = s->id; to.filter.clear();
	p.act = Go(to);
	return p;
}

/* ---------------------------------------------------------------- Who a station serves */

Preview Served(const World &w, const StationPlan &plan, uint8_t company)
{
	Preview p;
	if (!plan.layout || !w.Money()) return p;
	p.shown = true; p.ok = plan.ok; p.what = "Serves"; p.problem = plan.problem;
	uint32_t only = 0;
	if (auto s = w.Stops()->all.find(plan.station); s != w.Stops()->all.end() && !plan.fresh_station) only = s->second.only;
	const Catchment c = WhoIsServed(*plan.layout, plan.station, w.Here(), *w.Money(), only);
	/* The area: everything closer than `reach` to one of its points. Circles a third of that apart look like one shape. */
	Vec2 last{1e18, 1e18};
	for (const Vec3 &q : plan.area) if ((q.XY() - last).Length() > plan.reach / 3) { p.marks.push_back(Round(q.XY(), plan.reach, Tone::Normal)); last = q.XY(); }
	for (uint32_t id : c.industries) for (const SitePtr &s : *w.Money()->Sites()) if (s->id == id) { const Vec2 m = s->Middle(); p.marks.push_back(Spot({m.x, m.y, 0}, "Industries", Tone::Good)); }
	for (uint32_t id : c.heads) if (id == company) p.facts.push_back(Fact("Also", Say("your headquarters")));
	if (c.people) p.facts.push_back(Fact("People", Number(c.people, Measure::Count)));
	if (c.jobs) p.facts.push_back(Fact("Jobs", Number(c.jobs, Measure::Count)));
	if (!c.industries.empty()) p.facts.push_back(Fact("Industries", Number(double(c.industries.size()), Measure::Count)));
	for (int way = 0; way < 2; way++) for (int i = 0; i < 64; i++) if (const Cargo kind = Cargo(i); (way ? c.takes : c.brings) >> i & 1 && Known(kind)) {
		Row r = Fact(way ? "Takes" : "Brings", Say(NameOf(kind)));
		r.cells[1].icon = IconOf(kind);
		p.facts.push_back(std::move(r));
	}
	if (!c.people && !c.jobs && !c.brings && !c.takes) p.facts.push_back(Fact("", Say("Nobody lives or works near here", Tone::Warning)));
	return p;
}

/* ---------------------------------------------------------------- Claimed track */

std::vector<Mark> Claimed(const World &w, uint8_t company, Vec2 low, Vec2 high)
{
	std::vector<Mark> out;
	if (!w.Rail()) return out;
	const NetworkPtr net = w.Net();
	for (auto &[id, t] : w.Rail()->trains) {
		if (t.company != company || t.state == TrainState::InDepot) continue;
		const Vec2 head = w.Rail()->HeadOf(t).XY();
		if (head.x < low.x - 3000 || head.y < low.y - 3000 || head.x > high.x + 3000 || head.y > high.y + 3000) continue;
		for (const Stretch &s : w.Rail()->ClaimOf(t)) {
			const Edge *e = net->GetEdge(s.edge);
			if (!e || std::none_of(e->line.begin(), e->line.end(), [&](Vec2 q) { return q.x >= low.x && q.y >= low.y && q.x <= high.x && q.y <= high.y; })) continue;
			Mark m = LineOf(*e, Tone::Company, s.from, s.to);
			m.company = company; m.arrows = true;
			if (!s.forward) std::reverse(m.points.begin(), m.points.end());
			out.push_back(std::move(m));
		}
	}
	return out;
}

/* ---------------------------------------------------------------- Floating money */

std::vector<Amount> Till::Ring(const World &w, uint8_t company)
{
	std::vector<Amount> out;
	if (!w.Money()) return out;
	std::map<uint64_t, int64_t> now;
	for (Kind kind : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) Each(w, kind, company, [&](Kind k, const Unit &u) {
		const uint64_t key = uint64_t(k) << 32 | u.id;
		auto old = this->told.find(key);
		int64_t told_now = old == this->told.end() ? (this->open ? 0 : u.caller.total) : old->second;
		if (u.caller.total < told_now) told_now = 0;                       // A new visit has begun.
		if (u.caller.phase != Caller::Phase::Unloading && u.caller.total > told_now) {
			const Vec2 p = PlaceOf(w, k, u);
			Amount a;
			a.p = {p.x, p.y, k == Kind::Train ? w.Rail()->HeadOf(static_cast<const RealTrain &>(u)).z : k == Kind::Road ? w.Roads()->HeadOf(static_cast<const RoadVehicle &>(u)).z : k == Kind::Plane ? static_cast<const Plane &>(u).z : w.land.Water(p.x, p.y)};
			if (a.p.z == Terrain::NO_WATER) a.p.z = w.land.Height(p.x, p.y);
			a.cents = u.caller.total - told_now; a.kind = uint8_t(k); a.vehicle = u.id; a.text = "+ " + Cash(a.cents);
			out.push_back(std::move(a));
			told_now = u.caller.total;
		}
		now[key] = told_now;
	});
	this->told = std::move(now);
	this->open = true;
	return out;
}

const std::vector<Kit> &StopKits()
{
	using G = Kit::Grip;
	static const std::vector<Kit> LIST = {
		{Window::Improve, "Improve a station", "Entrance", "A second entrance, a building over a yard, or a landing on a roof", G::Click, "a new station", ImprovePanel, ImproveWork},
		{Window::Airfield, "Airports", "Airport", "Rebuild, close or open an airport", G::Click, nullptr, AirfieldPanel, AirfieldWork},
	};
	return LIST;
}

} // namespace rvui
