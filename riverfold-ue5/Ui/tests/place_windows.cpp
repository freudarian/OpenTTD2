// Riverfold: tests of the windows for towns, buildings, districts, industries and news.
#include "look.h"
#include "rvui/tools.h"
#include "rvui/vehicles.h"
#include "../src/garage.h"
#include "../src/places.h"
#include "rvui/places.h"
#include "rv/paper.h"

namespace rvui {

static Ask For(Window window, uint32_t about = 0) { Ask a; a.window = window; a.about = about; a.count = 6; a.company = a.player = 2; return a; }
static Sheet Look(const World &w, const Ask &a, const std::string &name, bool show = true)
{
	const double t = Now();
	const Sheet s = Make(w, a);
	const double took = Now() - t;
	if (show) Show(s);
	Keep(s, name);
	const std::string bad = Wrong(s, a);
	Check(bad.empty() && !s.gone, name + " " + bad + ", ms", took);
	return s;
}
static const Button *ButtonOf(const Sheet &s, int32_t id) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return &b; return nullptr; }
/** Does what a click does. */
static bool Press(World &w, const Button *b, Ask &ask, const std::string &what, const Given &given = {})
{
	if (!b || !b->enabled) { Check(false, what + ": " + (b ? b->why : "no such button")); return false; }
	const Act a = b->Do(given);
	Result r;
	for (const Command &c : a.commands) { r = w.Do(c, Threads); if (!r.ok) break; }
	const bool ok = a.commands.empty() || r.ok;
	Check(ok, what + " " + r.message);
	if (ok && a.go) { ask = *a.go; if (a.about_new) ask.about = r.id; }
	return ok;
}

static void TestPlaces()
{
	auto world = Busy(3);
	World &w = *world;
	const uint8_t me = 2;
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	Look(w, For(Window::Towns), "towns");
	for (int k = 1; k < 6; k++) for (bool d : {false, true}) { Ask a = For(Window::Towns); a.sort = k; a.down = d; const std::string bad = Wrong(Make(w, a), a); if (!bad.empty()) Check(false, bad); }
	for (int k = 0; k < 3; k++) { Ask a = For(Window::Town, town->id); a.tab = k; Look(w, a, "town" + std::to_string(k)); }
	BuildingPtr house = w.Cities()->buildings.Near(town->Centre() - Vec2{200, 200}, town->Centre() + Vec2{200, 200}).at(0);
	Look(w, AboutBuilding(For(Window::Towns), *house), "building");
	Look(w, For(Window::Districts), "districts");
	Look(w, For(Window::Industries), "industries");
	for (int f = 0; f < 6; f++) { Ask a = For(Window::Industries).With(0, f); a.sort = f; const std::string bad = Wrong(Make(w, a), a); if (!bad.empty()) Check(false, bad); }
	const Industry *factory = nullptr, *mine = nullptr;
	for (auto &[id, i] : w.Money()->industries) { if (!factory && !SlotsOf(i.kind).in.empty() && !SlotsOf(i.kind).out.empty()) factory = &i; if (!mine && i.Carried(12) > 0) mine = &i; }
	if (factory) Look(w, For(Window::Industry, factory->id), "factory");
	if (mine) Look(w, For(Window::Industry, mine->id), "mine");
	if (factory) {
		/* The two ways of a works: only with real stocks it has stores. */
		auto says = [&](const char *what) { for (const Part &p : Make(w, For(Window::Industry, factory->id)).parts) { for (const Column &c : p.columns) if (c.title == what) return true; } return false; };
		int32_t &real = const_cast<Economy &>(*w.Money()).settings[Setting::RealStocks];
		Check(says("From 100 come") && !says("Store"), "a works says what it makes of each supply");
		real = 1;
		Check(says("Store") && !says("From 100 come"), "or how full its stores are");
		Look(w, For(Window::Industry, factory->id), "factory-stocks");
		real = 0;
	}
	Look(w, For(Window::NewIndustry), "new-industry");
	Look(w, For(Window::News), "news");
	/* Many of the same in one month stand together, and open with a click. */
	Check(!OneFor(NewsKind::TrainOld, 12).empty() && OneFor(NewsKind::Accident, 12).empty(), OneFor(NewsKind::TrainOld, 12));
	{
		for (int i = 0; i < 5; i++) const_cast<Economy *>(&*w.Money())->Tell(NewsKind::TrainOld, 1, me, {}, 0, 0, "Old vehicle " + std::to_string(i) + " is getting old.", "Old vehicle " + std::to_string(i), me);
		std::optional<Ask> open;
		int32_t closed = 0;
		for (const Part &p : Make(w, For(Window::News)).parts) if (p.kind == Part::Kind::Table) { closed = p.total; for (const Row &r : p.rows) if (!open && r.cells[1].text == OneFor(NewsKind::TrainOld, 5) && r.act) open = *r.act->go; }
		Check(open.has_value(), "equal news is one line");
		if (open) for (const Part &p : Make(w, *open).parts) if (p.kind == Part::Kind::Table) { int deep = 0; for (const Row &r : p.rows) deep += r.depth; Check(p.total == closed + 5 && deep == 5, "a click shows each of them", p.total - closed); }
		bool list = false, one = false;
		rvui::Each(w, rvui::Kind::All, me, [&](rvui::Kind, const Unit &u) { if (!one) const_cast<Economy *>(&*w.Money())->Tell(NewsKind::TrainLost, 1, me, {}, 0, 0, u.name + " is lost.", u.name, me, int32_t(u.id)); one = true; });
		if (one) one = false; else one = true; // Without vehicles there is nothing to open.
		for (const Part &p : Make(w, For(Window::News)).parts) for (const Row &r : p.rows) for (const Button &b : r.buttons) if (b.act.go) { list |= b.act.go->window == Window::Fleet && b.act.go->Filter(0) == int(FleetState::Old); one |= b.act.go->window == Window::Vehicle; }
		Check(list && one, "from the news to the vehicles that have it");
		Ask search = For(Window::News); search.find = "is getting old";
		for (const Part &p : Make(w, search).parts) if (p.kind == Part::Kind::Table) Check(p.total >= 5, "who searches sees each one", p.total);
	}
	Ask wish = For(Window::News);
	wish.tab = 1;
	const Sheet wishes = Look(w, wish, "news-wishes");
	/* Three clicks bring a choice back to where it was. */
	Ask now = wish;
	std::vector<int32_t> seen;
	for (int k = 0; k < 3; k++) { now = *Make(w, now).parts.at(2).rows.at(5).cells.at(2).act->go; seen.push_back(WishOf(now, 5).others); }
	Check(seen == std::vector<int32_t>{1, 0, 2} && WishOf(now, 5).mine == 2 && WishOf(now, 4).others == 2, "a click changes one kind of news");

	/* The nearest industry first, seen from the town, and where its people cannot go. */
	{
		Ask near = For(Window::Industries);
		near.eye = town->Centre();
		for (const Part &p : Make(w, near).parts) if (p.kind == Part::Kind::Table && p.columns.back().act) near = *p.columns.back().act->go;
		near.eye = town->Centre();
		std::vector<double> far;
		const Sheet list = Look(w, near, "industries-near");
		for (const Part &p : list.parts) if (p.kind == Part::Kind::Table) for (const Row &r : p.rows) if (const Industry &i = rv::ItemOf(w.Money()->industries, uint32_t(r.key)); i.site) far.push_back((i.site->Middle() - town->Centre()).Length());
		Check(far.size() > 2 && std::is_sorted(far.begin(), far.end()), "the first click on Far gives the nearest", double(far.size()));
		size_t wishes = 0, places = 0;
		for (auto &[id, t] : w.Cities()->list) for (const Part &p : Make(w, For(Window::Town, id)).parts) if (p.title.starts_with("Where people")) { places++; wishes += p.rows.size(); }
		Check(places == w.Cities()->list.size() && wishes > 0, "towns say where their people cannot go", double(wishes));
	}

	/* What the buttons do. */
	Ask ask = For(Window::Town, town->id);
	const uint32_t id = town->id;
	w.Service()->Judge(id, me, 2000);
	Press(w, ButtonOf(Make(w, ask), 12), ask, "freezing a town");
	Check(town->frozen, "it is frozen");
	Press(w, ButtonOf(Make(w, ask), 12), ask, "and letting it grow");
	Check(!town->frozen, "it is not frozen");
	Check(!ButtonOf(Make(w, ask), 11)->enabled, "a name can only be given in Creative");
	ask.tab = 1;
	Press(w, ButtonOf(Make(w, ask), 41), ask, "adverts");
	Press(w, ButtonOf(Make(w, ask), 44), ask, "a statue");
	Check(!ButtonOf(Make(w, ask), 44)->enabled, "one statue is enough");
	Ask home = AboutBuilding(ask, *house);
	Press(w, ButtonOf(Make(w, home), 11), home, "protecting a building");
	Check(w.Cities()->buildings.Find(house->id, house->p.XY())->kept == me, "it is protected");
	bool changed = false;
	for (const BuildingPtr &b : w.Cities()->buildings.Near(town->Centre() - Vec2{300, 300}, town->Centre() + Vec2{300, 300})) {
		if (b->kept || b->floors <= SpecOf(b->kind).least_floors) continue;
		Ask a = AboutBuilding(ask, *b);
		const Sheet s = Make(w, a);
		const Button *k = ButtonOf(s, 1);
		if (!k || !k->enabled) continue;
		Given g;
		g.number = b->floors - 1;
		const Result r = w.Do(k->Do(g).commands.at(0), Threads);
		if (r.ok) { const BuildingPtr after = w.Cities()->buildings.Find(b->id, b->p.XY()); changed = after && after->floors == b->floors - 1; break; }
	}
	Check(changed, "a house with one floor less");
	ask = For(Window::Districts, id);
	Given area;
	const Vec2 c = town->Centre();
	area.area = {c + Vec2{100, 0}, c + Vec2{250, 0}, c + Vec2{250, 150}, c + Vec2{100, 150}};
	if (Press(w, ButtonOf(Make(w, ask), 21), ask, "drawing a district", area)) {
		Look(w, ask, "district");
		Press(w, ButtonOf(Make(w, ask), 4), ask, "it becomes something else");
		Given g;
		g.number = 4;
		Press(w, ButtonOf(Make(w, ask), 10), ask, "at most four floors", g);
		Check(w.Cities()->districts.back().wish == Wish::Workshops && w.Cities()->districts.back().floors == 4, "and the town knows it");
		Press(w, ButtonOf(Make(w, ask), 23), ask, "removing it");
	}
	for (int c = 0; c < CargosEnd(); c++) if (Cargo(c) != NOTHING) { Ask a = For(Window::Chain, uint32_t(c) + 1); const Sheet s = Make(w, a); const std::string bad = Wrong(s, a); if (!bad.empty() || s.gone) Check(false, "cargo " + std::to_string(c) + ": " + bad); }
	Look(w, For(Window::Chain, uint32_t(Cargo::Steel) + 1), "chain");
	/* Stations: of a rival, seen by that company. */
	const Station *stop = nullptr;
	for (auto &[sid, t] : w.Stops()->all) if (t.company == 2 && !t.part_of && (!stop || t.rated.size() > stop->rated.size())) stop = &t;
	Check(stop && !stop->rated.empty(), "a station with service");
	if (stop) {
		const uint32_t at = stop->id;
		Look(w, For(Window::Stations), "stations");
		int parts = 0;
		for (auto &[sid, t] : w.Stops()->all) parts += w.Stops()->Parts(2, sid);
		Check(parts > 0 && parts == w.Stops()->Parts(2), "what each station costs adds up to what the company pays", parts);
		for (int k = 0; k < 5; k++) for (int f = 0; f < 5; f++) { Ask a = For(Window::Stations).With(0, f); a.sort = k; a.down = f & 1; const std::string bad = Wrong(Make(w, a), a); if (!bad.empty()) Check(false, bad); }
		for (auto &[kind, r] : stop->rated) { Ask a = For(Window::Station, at); a.tab = int32_t(kind) + 1; Look(w, a, "station-" + std::to_string(int(kind))); }
		/* Who comes next: at one station at least somebody. */
		size_t most = 0;
		Ask best = For(Window::Station, at);
		for (auto &[sid, t] : w.Stops()->all) {
			Ask a = For(Window::Station, sid);
			for (const Part &p : Make(w, a).parts) if (p.title == "Next departures" && p.rows.size() > most) { most = p.rows.size(); best = a; }
		}
		Check(most > 0, "a board with departures", double(most));
		Look(w, best, "station-board");
		/* A waypoint on a track or a road of this company. */
		uint32_t way = 0;
		for (const EdgePtr &e : w.Net()->edges) {
			if (!e || way || e->kind != rv::Kind::Road || e->path.length < 60) continue;
			RoadDraft d; d.tool = RoadTool::Point;
			const Vec3 p = e->At(e->path.length / 2);
			d.x = Millimetres(p.x); d.y = Millimetres(p.y);
			if (w.Do(By(For(Window::Waypoint), BuildRoads{d}), Threads).ok) way = w.Roads()->Plan()->points.rbegin()->first;
		}
		Check(way != 0, "a waypoint");
		Ask point = For(Window::Waypoint, way);
		point.kind = 2;
		Look(w, point, "waypoint");
		for (int k = 0; k < 4; k++) { Ask a = For(Window::Waypoint); a.kind = uint8_t(k + 1); Check(Wrong(Make(w, a), a).empty(), "a list of points " + Wrong(Make(w, a), a)); }
		Ask other = For(Window::Station, at);
		other.company = 1;
		const Sheet seen = Look(w, other, "station-other", false);
		const Sheet stops = Make(w, For(Window::Stations));
		for (const Row &r : stops.parts.at(1).rows) Check(r.cells.at(3).number <= 1, "a rating of at most 100%, " + r.cells[3].text);
		Check(!ButtonOf(seen, 3)->enabled && !ButtonOf(seen, 5)->enabled, "others cannot change it");
		ask = For(Window::Station, at);
		Given g;
		g.text = "Bellwater Junction";
		Press(w, ButtonOf(Make(w, ask), 3), ask, "a new name for a station", g);
		Check(w.Stops()->all.at(at).name == g.text, "and it has it");
		g.place = {stop->x / 1000.0 + 20, stop->y / 1000.0};
		Press(w, ButtonOf(Make(w, ask), 4), ask, "moving its name", g);
		const Sheet s = Make(w, ask);
		if (const Button *b = ButtonOf(s, 5); b->enabled) { g.number = b->input.options.back().value; Press(w, b, ask, "another look", g); }
		if (const Button *b = ButtonOf(s, 6)) { g.number = b->input.options.back().value; Press(w, b, ask, "only one industry", g); Check(w.Stops()->all.at(at).only == uint32_t(g.number), "and it is so"); }
		{ Ask a = For(Window::Station, at).With(0, 1); Look(w, a, "station-from", false); }
		for (int f = 1; f < 6; f++) { Ask a = For(Window::Stations).With(2, f).With(0, 2); const std::string bad = Wrong(Make(w, a), a); if (!bad.empty()) Check(false, bad); }
		ask = For(Window::Stations);
		Press(w, ButtonOf(Make(w, ask), 101), ask, "sharing stations");
		Check(w.Stops()->MayStop(at, 1) && ButtonOf(Make(w, ask), 101)->pressed, "the other may stop there now");
	}
	/* The button gives a tool, a click with it founds, and the tool goes away. */
	const auto click = [&](const Ask &tool, int k) {
		const Hand h = Take(w, tool);
		const Vec2 at{(k * 977 % 7000) - 3500.0, (k * 1693 % 7000) - 3500.0};
		return Use(w, Use(w, Use(w, h, {at, true, false}).hand, {at, true, true}).hand, {at, true, false}).act;
	};
	const auto found = [&](Window list, Window tool, const char *name, const std::function<const Button *(const Sheet &, int)> &button) {
		for (int k = 0; k < 400; k++) {
			const Button *b = button(Make(w, For(list)), k);
			if (!b || !b->enabled) continue;
			const Act open = b->Do({});
			if (!open.go || open.go->window != tool) { Check(false, std::string(name) + ": its button gives the tool"); return false; }
			const Act a = click(*open.go, k);
			if (a.commands.empty()) continue;
			const Result r = w.Do(a.commands.at(0), Threads);
			if (!r.ok) { Check(false, std::string(name) + " was possible before the click: " + r.message); return false; }
			Check(a.put_away == tool && a.go && a.about_new, std::string(name) + ": the tool goes away and the window of the new one opens");
			Ask then = *a.go; then.about = r.id;
			Look(w, then, name, false);
			return true;
		}
		return false;
	};
	Sheet kept; // Buttons point into it.
	Check(found(Window::Towns, Window::PlaceTown, "new-town", [&](const Sheet &s, int) { kept = s; return ButtonOf(kept, 22); }), "founding a town");
	Check(found(Window::NewIndustry, Window::PlaceIndustry, "new-works", [&](const Sheet &s, int k) { kept = s; const auto &rows = kept.parts.at(1).rows; return &rows.at(size_t(k) % rows.size()).buttons.at(0); }), "founding an industry");
	/* Shops with twice as much as they can sell. */
	if (const std::vector<Cargo> kinds = w.Money()->ShopCargo(); !kinds.empty()) {
		for (int m = 0; m < 12; m++) { w.Service()->Got(id, me, kinds[0], w.Cities()->ShopNeed(*town) / 6, w.Money()->clock.day); w.Service()->Month(id, w.Money()->clock.day); }
		const Sheet s = Look(w, For(Window::Town, id), "town-shops");
		bool less = false;
		for (const Part &p : s.parts) if (p.title == "Shops") for (const Row &r : p.rows) less |= r.key == uint64_t(kinds[0]) + 1 && r.cells.at(1).tone == Tone::Warning && r.cells.at(3).tone == Tone::Warning;
		Check(less, "the shelves are overfull, and the town pays less");
	} else Check(false, "somebody makes something for shops");
	/* A great work: the town looks for a sponsor, and one click is enough. */
	w.Service()->Judge(id, me, 1500);
	for (int i = 0; i < 6 * 12 * World::MONTH && town->great.state != GreatWork::State::Wished; i++) {
		if (i % 400 == 0) for (int k = 0; k < 3; k++) w.Service()->Visit(id, 9000 + uint32_t(k), me, town->x + 200000 * (k - 1), town->y, w.Money()->clock.day);
		w.Step();
		w.changed.clear();
	}
	ask = For(Window::Town, id);
	const int32_t from = w.Money()->clock.day;
	if (Press(w, ButtonOf(Look(w, ask, "town-great-asks"), 60), ask, "becoming the sponsor of a great work")) {
		Check(town->great.patron == me && !ButtonOf(Make(w, ask), 60), "the company is the sponsor");
		w.Service()->Got(id, me, town->great.kind[0], town->great.need[0] / 2, from);
		Look(w, ask, "town-great");
		Look(w, AboutBuilding(ask, *w.Cities()->buildings.Find(town->great.building, town->great.Middle())), "building-great");
	}
	/* In Creative more is possible. */
	w.Do({0, EconomyCommand{ChangeSetting{Setting::Creative, 1}}, 0}, Threads);
	if (Creative(w)) {
		ask = For(Window::Town, id);
		Given g;
		g.text = "Bellwater Cross";
		Press(w, ButtonOf(Look(w, ask, "town-creative", false), 11), ask, "another name", g);
		Check(town->name == g.text, town->name);
	} else std::printf("     Creative cannot be chosen later\n");
	/* What is gone says so. */
	for (Window k : {Window::Town, Window::Building, Window::District, Window::Industry, Window::Station}) Check(Make(w, For(k, 999999)).gone, "a window about nothing is gone");
}

} // namespace rvui

int main()
{
	rvui::TestPlaces();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
