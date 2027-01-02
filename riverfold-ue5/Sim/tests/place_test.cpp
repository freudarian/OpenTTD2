// Riverfold: what a player sees before something is built, and the yards of houses.
#include "rv/coach.h"
#include "rv/ships.h"
#include <array>
#include "common.h"

/** The world in which everything here happens: land with sea, and some towns. */
static std::unique_ptr<World> Country(uint32_t seed, int32_t year)
{
	MapChoices c;
	c.width = c.depth = 8; c.seed = seed; c.sea = 35; c.first_year = year;
	NewGame g;
	g.map = MapPlan::Make(c, Threads); g.settings[Setting::FirstYear] = year; g.settings[Setting::Creative] = 1;
	auto w = std::make_unique<World>(g, Threads);
	w->Do({1, EconomyCommand{StartCompany{}}}, Threads);
	return w;
}
static bool Turned(const Outline &o) { return o.corners.size() > 3 && std::abs(o.way.Length() - 1) < 1e-9; }
static bool Inside(const Outline &o, Vec2 p)
{
	bool in = false;
	for (size_t i = 0, j = o.corners.size() - 1; i < o.corners.size(); j = i++) {
		const Vec3 a = o.corners[i], b = o.corners[j];
		if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) in = !in;
	}
	return in;
}

/** Plans tell their ground and their front, also when they are refused, and showing changes nothing else. */
static void TestShown()
{
	const auto own = Country(3, 1950);
	World &w = *own;
	const Area all{-4000, -4000, 4000, 4000};
	const auto around = w.Around(1);
	Random r{5};
	int seen[3][2] = {}, bad = 0, other = 0;
	for (int n = 0; n < 900; n++) {
		StationDraft d;
		const int kind = n % 3;
		const int32_t x = int32_t(r.Below(7000000)), y = int32_t(r.Below(7000000));
		Vec2 p{x / 1000.0 - 3500, y / 1000.0 - 3500};
		const double turn = n * 0.7;
		if (kind == 2) { if (w.land.Height(p.x, p.y) > 12) continue; d.kind = StopKind::Dock; d.bays = uint8_t(1 + n / 3 % 3); }
		if (kind == 1) { d.kind = StopKind::Air; d.bays = 2; d.has_dir = true; }
		d.ax = Mm(p.x); d.ay = Mm(p.y); d.bx = Mm(p.x + 200 * Cos(turn)); d.by = Mm(p.y + 200 * Sin(turn)); d.dx = d.bx; d.dy = d.by;
		if (kind == 2) d.dx = d.dy = 0;
		const StationPlan plain = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, all, around.get()), shown = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, all, around.get(), true);
		other += plain.ok != shown.ok || plain.problem != shown.problem || (plain.ok && plain.cost != shown.cost);
		bad += !plain.ok && plain.layout;
		if (shown.outline.corners.empty()) { bad += shown.ok; continue; }
		seen[kind][shown.ok]++;
		bad += !Turned(shown.outline) || !shown.layout || shown.layout->slabs.size() <= w.Stops()->Plan()->slabs.size();
		if (kind == 2) bad += shown.outline.water.size() != 4 || (shown.ok && shown.depth <= 0);
	}
	Check(other == 0, "showing a plan changes no answer", other);
	Check(bad == 0, "every known place has its outline and what would stand there", bad);
	for (int k = 0; k < 3; k++) Check(seen[k][0] > 2 && seen[k][1] > 5, "refused and possible plans of kind " + std::to_string(k), seen[k][0] * 1000 + seen[k][1]);
}

/** Headquarters and industries look where the player turns them. */
static void TestTurned()
{
	const auto own = Country(3, 1950);
	World &w = *own;
	Random r{9};
	int heads = 0, works = 0, bad = 0;
	for (int n = 0; n < 3000 && (heads < 20 || works < 20); n++) {
		const int32_t x = int32_t(r.Below(7000000)) - 3500000, y = int32_t(r.Below(7000000)) - 3500000, turn = int32_t(r.Below(360000));
		const HeadPlan h = w.Money()->PlanHead(1, x, y, w.AsOutside(), turn);
		if (h.ok) { heads++; bad += !Turned(h.outline) || std::abs(h.outline.way.x - Cos(turn / 180000.0 * PI)) > 1e-9 || !Inside(h.outline, {x / 1000.0, y / 1000.0}); }
		const SitePlan s = w.Money()->Plan(Works::Factory, x, y, w.Here(), turn), same = w.Money()->Plan(Works::Factory, x, y, w.Here(), turn, true);
		bad += s.ok != same.ok || s.problem != same.problem || (s.ok && s.site.parts.size() != same.site.parts.size());
		if (!s.ok) { if (!same.outline.corners.empty() && same.site.parts.empty() && same.problem.find("no room") == std::string::npos) { bad++; std::printf("%s\n", same.problem.c_str()); } continue; }
		works++;
		for (const auto &p : s.site.parts) bad += !Inside(s.outline, p.p.XY());
		bad += std::abs(s.site.turn - turn / 180000.0 * PI) > 1e-9;
	}
	Check(heads >= 20 && works >= 20 && bad == 0, "turned headquarters and industries", bad);
	bool built = false;
	for (int n = 0; n < 2000 && !built; n++) {
		const int32_t x = int32_t(r.Below(7000000)) - 3500000, y = int32_t(r.Below(7000000)) - 3500000;
		const auto a = w.Do({1, EconomyCommand{FoundIndustry{Works::Factory, x, y, 90000}}}, Threads);
		if (a.ok) { built = true; const auto &last = w.Money()->industries.rbegin()->second; Check(std::abs(last.site->turn - PI / 2) < 1e-9, "the command turns it too"); }
	}
	Check(built, "an industry was built");
}

/** What ships need is told in numbers. */
static void TestShips()
{
	const auto own = Country(3, 1950);
	World &w = *own;
	const Area all{-4000, -4000, 4000, 4000};
	const auto around = w.Around(1);
	std::map<ShipSize, SeaPtr> seas;
	for (const ShipModel &m : ShipModels()) if (OnSale(m, 1950, 0)) seas[m.size] = w.Fleet()->SeaFor(m.size);
	Random r{7};
	int docks = 0, wrong = 0, none = 0;
	for (int n = 0; n < 3000 && docks < 30; n++) {
		StationDraft d;
		d.kind = StopKind::Dock; d.bays = uint8_t(1 + n % 3); d.ax = int32_t(r.Below(7000000)) - 3500000; d.ay = int32_t(r.Below(7000000)) - 3500000;
		const StationPlan p = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, all, around.get());
		if (!p.ok) continue;
		docks++;
		int fit = 0;
		for (const DockShip &s : ShipsAt(seas, *p.layout, p.station, 1950, 0)) { fit += s.fits; wrong += s.fits && s.has < s.needs; wrong += s.needs <= 0; }
		none += !fit;
	}
	Check(docks >= 20 && wrong == 0, "a ship only fits where the water is deep enough", wrong);
	Check(none * 4 < docks, "nearly every dock suits a ship", none);
}

/** Shallow water becomes deep enough at once, for its price, and one undo brings everything back. */
static void TestDeepen()
{
	const auto own = Country(3, 1950);
	World &w = *own;
	const Area all{-4000, -4000, 4000, 4000};
	Random r{11};
	int shallow = 0, made = 0, refused = 0, later = 0, bad = 0;
	std::map<std::string, int> why;
	for (int n = 0; n < 20000 && made < 12; n++) {
		BuildStation c;
		StationDraft &d = c.draft;
		d.kind = StopKind::Dock; d.bays = uint8_t(1 + n % 2); d.ax = int32_t(r.Below(7000000)) - 3500000; d.ay = int32_t(r.Below(7000000)) - 3500000;
		const auto around = w.Around(1);
		const StationPlan before = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, all, around.get());
		if (before.ok ? before.depth >= (made < 4 ? 35 : 50) : before.outline.corners.empty() || before.problem.find("ships need at least") == std::string::npos) continue;
		shallow++;
		d.deepen = std::max(35, before.depth + 3);
		const StationPlan plan = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, all, around.get());
		if (!plan.ok) { refused++; why[plan.problem]++; continue; }
		bad += plan.dig.empty() || PlanStation(w.Here(), w.Stops()->Plan(), 1, d, all).cost <= DockOf(d.bays).price; // Without the surroundings: building costs nothing here.
		const auto land = [&] { return w.land.Digest() * 31 + w.Trees()->Digest() * 7 + w.Bare().Digest(); };
		const uint64_t was = land();
		const auto a = w.Do({1, c}, Threads);
		if (!a.ok) { bad++; std::printf("%s\n", a.message.c_str()); continue; }
		const Berth &b = w.Stops()->Plan()->berths.rbegin()->second;
		const int32_t deep = DepthAt(*w.Here().chart, b, 7);
		if (deep < d.deepen) { bad++; std::printf("only %d before %d\n", deep, before.depth); }
		/* A ship of this depth can really come from far away: once a harbour across a brook was sold as deep enough. */
		const auto sea = Sea::Make(w.Fleet()->SeaFor(ShipModels().front().size)->chart, {d.deepen - tune::KEEL_ROOM, 50, 50});
		double far = 0;
		const int at = sea->Nearest(MooringAt(b, DockLength(b) / 2, 5).at, 60), part = at < 0 ? -1 : sea->part[size_t(at)];
		if (part >= 0) for (size_t i = 0; i < sea->part.size(); i++) if (sea->part[i] == part) far = std::max(far, (sea->chart->PointOf(int(i)) - b.line.front()).Length());
		if (far < 400) { bad++; std::printf("a ship only gets %.0f m away\n", far); }
		if (++made % 2) { Check(w.Do({1, Undo{}}, Threads).ok && land() == was, "undo brings the shore back"); continue; }
		/* Deeper still, when it stands. */
		Deepen more{a.id, 0, 60};
		DeepenPlan p;
		for (const int32_t depth : {60, 50, 42}) if (!p.ok) { more.depth = depth; p = PlanDeepen(w.Here(), *w.Fleet()->Harbour(), 1, more, w.Around(1).get()); }
		Check(!PlanDeepen(w.Here(), *w.Fleet()->Harbour(), 2, more).ok && !PlanDeepen(w.Here(), *w.Fleet()->Harbour(), 1, {a.id, 0, 30}).ok, "not for others, and not what is deep already");
		const int64_t paid = PlanDeepen(w.Here(), *w.Fleet()->Harbour(), 1, more).cost; // Without the surroundings: building costs nothing here.
		const auto done = w.Do({1, more}, Threads);
		bad += done.ok != p.ok || (p.ok && (paid <= 0 || p.dug.empty() || DepthAt(*w.Here().chart, w.Stops()->Plan()->berths.rbegin()->second, 7) < more.depth));
		later += done.ok;
		if (!done.ok) why[done.message]++; else if (const int32_t now = DepthAt(*w.Here().chart, w.Stops()->Plan()->berths.rbegin()->second, 7); now < more.depth) std::printf("only %d of %d\n", now, more.depth);
	}
	for (auto &[text, count] : why) std::printf("      %d x %s\n", count, text.c_str());
	Check(bad == 0, "deep enough, and paid", bad);
	Check(made >= 6 && later >= 1, "shallow places that became docks", made * 100 + refused);
}

/** Yards of houses: free, apart from each other, and enough of them. */
static void TestYards()
{
	int homes = 0, yards = 0, bad = 0;
	double took = 0;
	for (uint32_t seed : {3u, 77u}) {
		const auto own = Country(seed, 1900);
		const World &w = *own;
		const Place here = w.Here();
		const auto around = w.Around();
		std::vector<CoachYard> all;
		const double start = Now();
		for (auto &[cell, list] : around->buildings->Cells()) for (const BuildingPtr &b : *list) { const int n = SpecOf(b->kind).homes; homes += n > 0 && n <= 8; if (const CoachYard y = CoachYardOf(here, *around, *b)) all.push_back(y); }
		took += Now() - start;
		yards += int(all.size());
		for (const CoachYard &y : all) {
			const Edge &e = *here.net.GetEdge(y.edge);
			bad += std::abs(y.in.Dot(e.path.Direction(y.s))) > 1e-9 || (e.path.At(y.s) - y.from).Length() > 1e-9 || y.back - y.door < CoachYard::INSIDE;
			bad += std::abs(y.high - y.low) > 0.1501 * (y.door - y.kerb);
			for (const CoachYard &o : all) if (o.building != y.building) bad += o.Covers(y.Middle(), 1) || o.Covers(y.At(y.kerb + 0.5).XY(), 1);
			for (double d = y.kerb; d <= y.back; d += 0.5) bad += around->InTheWay(y.At(d), 0) != nullptr;
		}
	}
	Check(bad == 0, "every way is free and its own", bad);
	Check(yards * 12 > homes, "enough houses have one", 100.0 * yards / homes);
	Check(took / homes < 0.5, "milliseconds for each house", took / homes);
}

/** A road that is drawn to a harbour comes to its back, at its height, and a stop there is part of it. */
static void TestHubs()
{
	const auto own = Country(5, 1950);
	World &w = *own;
	const Area all{-4000, -4000, 4000, 4000};
	auto dock = [](Vec2 p, int size) { StationDraft d; d.kind = StopKind::Dock; d.bays = uint8_t(size); d.ax = d.bx = Mm(p.x); d.ay = d.by = Mm(p.y); return Command{1, BuildStation{d}}; };
	Random r{11};
	int docks = 0, land = 0, high = 0, joined = 0, kept = 0, first = 0, apart = 0;
	for (int n = 0; n < 4000 && docks < 24; n++) {
		Vec2 p;
		p.x = int32_t(r.Below(7000)) - 3500.0; p.y = int32_t(r.Below(7000)) - 3500.0;
		const int size = 1 + n % 3;
		if (!w.Do(dock(p, size), Threads).ok) continue;
		docks++;
		const Slab s = w.Stops()->Plan()->slabs.rbegin()->second;
		const Vec2 along = (s.line.back() - s.line.front()).Unit(), mid = s.At(s.Length() / 2).XY(), back = mid - along.Left() * (s.width / 2);
		const Vec2 from = back - along.Left() * 220.0 + along * 40.0;
		/* Clicked in the middle of it. */
		const Command line = Line(Kind::Road, from, mid);
		if (!w.Here().Wet(from) && w.Do(line, Threads).ok) {
			const Edge *e = nullptr;
			for (size_t i = w.Net()->edges.size(); i-- > 0 && !e;) e = w.Net()->edges[i].get();
			const Vec3 one = e->At(0), two = e->At(e->Length()), end = (two.XY() - mid).Length() < (one.XY() - mid).Length() ? two : one;
			land++;
			high += std::abs(end.z - s.z) > 0.6 || e->bridge.back() || e->bridge.front();
			StationDraft stop;
			stop.kind = StopKind::Bus; stop.both_sides = true; stop.ax = stop.bx = Mm(end.x); stop.ay = stop.by = Mm(end.y);
			const auto around = w.Around(1);
			const StationPlan plan = PlanStation(w.Here(), w.Stops()->Plan(), 1, stop, all, around.get());
			joined += plan.ok && !plan.fresh_station && plan.station == s.station;
			stop.join = JOIN_NONE;
			const Result alone = w.Do({1, BuildStation{stop}}, Threads);
			if (alone.ok) {
				kept += w.Stops()->Plan()->owners.contains(alone.id) && alone.id != s.station;
				apart++;
				/* And the other way round: the dock comes to a stop that is there. */
				w.Do({1, StationCommand{JoinStations{s.station, alone.id}}}, Threads);
				first += !w.Stops()->Plan()->owners.contains(alone.id);
				w.Do({1, Undo{}, 1}, Threads);
			}
			w.Do({1, Undo{}, 1}, Threads);
		}
		w.Do({1, Undo{}, 1}, Threads);
	}
	Check(docks >= 20 && land * 10 >= docks * 7, "most harbours can have a road to their back", 100.0 * land / docks);
	Check(high == 0, "it ends on the land at the height of the quay", high);
	Check(joined * 10 >= land * 9, "a bus stop there belongs to the harbour", 100.0 * joined / std::max(1, land));
	Check(apart > 0 && kept == apart, "unless it has to stay apart", apart);
	Check(first == apart, "and it can be joined afterwards", first);
	Check(w.Stops()->Plan()->owners.size() <= 1, "undo takes everything back", double(w.Stops()->Plan()->owners.size()));
}

/** What is in the way of a plan: something for each refusal that has a place, nothing that the rules would accept, and the plan itself is the same. */
static void TestRed()
{
	const auto own = Country(5, 1990);
	World &w = *own;
	const Area all{-4000, -4000, 4000, 4000};
	w.Do({0, EconomyCommand{StartCompany{}}, 0}, Threads);
	const auto around = w.Around(1);
	Random r{21};
	std::map<std::string, std::array<int, 4>> seen; // Plans, refused, without an area, wrong.
	std::map<int, int> whys;
	size_t most = 0;
	double more = 0; // All airports together: one plan alone can be slow because of other programs.
	std::map<std::string, std::pair<double, double>> slow;
	auto look = [&](const std::string &name, Vec2 mouse, const auto &plan, const auto &shown, const Outline &o, Vec2 where) {
		auto &n = seen[name];
		n[0]++;
		n[3] += plan.ok != shown.ok || plan.problem != shown.problem || (shown.ok && !o.blocked.empty());
		if (shown.ok) return;
		n[1]++;
		if (o.blocked.empty() && (where - mouse).Length() > 0.5) { n[2]++; std::printf("  %s: nothing for: %s\n", name.c_str(), shown.problem.c_str()); }
		most = std::max(most, o.blocked.size());
		for (const Hindrance &h : o.blocked) {
			whys[int(h.why)]++;
			Vec2 m;
			for (const Vec3 &c : h.corners) m = m + c.XY() * (1.0 / double(h.corners.size()));
			bool good = h.corners.size() >= 3;
			if (h.why == Hindrance::Why::Foreign) good &= around->ForeignLand(m, 5);
			if (h.why == Hindrance::Why::House) good &= around->buildings->Any(m - Vec2{1, 1}, m + Vec2{1, 1}, [](const Building &) { return true; });
			if (h.why == Hindrance::Why::Water) { bool wet = false; for (double x = -6; x <= 6; x += 2) for (double y = -6; y <= 6; y += 2) wet |= w.Here().Wet(m + Vec2{x, y}) || w.Here().Height(m + Vec2{x, y}) < 1.3; good &= wet; }
			if (h.why == Hindrance::Why::Way) good &= w.Net()->Nearest(m, 15, Kind::Road).edge || w.Net()->Nearest(m, 15, Kind::Track).edge || w.Net()->Nearest(m, 15, Kind::Canal).edge;
			if (!good) { n[3]++; if (n[3] < 4) std::printf("  %s: %d is wrong at %.0f, %.0f: %s\n", name.c_str(), int(h.why), m.x, m.y, shown.problem.c_str()); }
		}
	};
	std::vector<Vec2> centres;
	for (auto &[id, t] : w.Cities()->list) centres.push_back(t.Centre());
	for (int n = 0; n < 260; n++) {
		/* Half of them in and around towns. */
		Vec2 p;
		p.x = int32_t(r.Below(7600)) - 3800.0; p.y = int32_t(r.Below(7600)) - 3800.0;
		if (n % 2) { const Vec2 c = centres[size_t(n) % centres.size()]; p.x = c.x + int32_t(r.Below(900)) - 450.0; p.y = c.y + int32_t(r.Below(900)) - 450.0; }
		auto station = [&](const char *name, StationDraft d) {
			d.ax = Mm(p.x); d.ay = Mm(p.y);
			if (d.kind != StopKind::Rail) { d.bx = d.ax; d.by = d.ay; } else { d.bx = Mm(p.x + 160); d.by = Mm(p.y + 40); }
			const double t0 = Now();
			const StationPlan plan = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, all, around.get());
			const double t1 = Now();
			const StationPlan shown = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, all, around.get(), true);
			if (d.kind == StopKind::Air) more += (Now() - t1) - (t1 - t0);
			if (!shown.ok && Now() - t1 > slow[name].second) slow[name] = {t1 - t0, Now() - t1};
			look(name, p, plan, shown, shown.outline, shown.where.XY());
		};
		StationDraft d;
		d.tracks = 4; station("railway station", d);
		d = {}; d.kind = StopKind::Bus; station("bus stop", d);
		d.bays = 4; station("bus station", d);
		d = {}; d.kind = StopKind::Dock; d.bays = uint8_t(1 + n % 3); station("harbour", d);
		d.deepen = 60; station("deepened harbour", d); d.deepen = 0;
		d.kind = StopKind::Air; d.bays = uint8_t(n % 3 ? 4 : 3); station("airport", d);
		HarbourDraft y; y.tool = HarbourTool::Shipyard; y.x = Mm(p.x); y.y = Mm(p.y);
		const HarbourPlan yard = PlanHarbours(w.Here(), w.Fleet()->Harbour(), 1, y, around.get()), yards = PlanHarbours(w.Here(), w.Fleet()->Harbour(), 1, y, around.get(), true);
		look("shipyard", p, yard, yards, yards.outline, yards.where.XY());
		y.deepen = 60;
		const HarbourPlan dig = PlanHarbours(w.Here(), w.Fleet()->Harbour(), 1, y, around.get()), digs = PlanHarbours(w.Here(), w.Fleet()->Harbour(), 1, y, around.get(), true);
		look("deepened shipyard", p, dig, digs, digs.outline, digs.where.XY());
		RoadDraft depot; depot.tool = RoadTool::Yard; depot.x = Mm(p.x); depot.y = Mm(p.y);
		const RoadPlan road = PlanStreets(w.Here(), w.Roads()->Map(), w.Stops()->Plan(), 1, depot, around.get()), roads = PlanStreets(w.Here(), w.Roads()->Map(), w.Stops()->Plan(), 1, depot, around.get(), true);
		look("road depot", p, road, roads, roads.outline, roads.where.XY());
		const HeadPlan head = w.Money()->PlanHead(1, Mm(p.x), Mm(p.y), w.AsOutside()), heads = w.Money()->PlanHead(1, Mm(p.x), Mm(p.y), w.AsOutside(), -1, true);
		look("headquarters", p, head, heads, heads.outline, p);
		n % 2 || heads.ok || heads.problem.find("edge") != std::string::npos || !heads.outline.blocked.empty() ? void() : Check(false, "nothing red for " + heads.problem);
		const PutMark mark{LandmarkKind::Lighthouse, Mm(p.x), Mm(p.y), 0};
		const MarkPlan one = PlanMark(w.Here(), *around, mark, true), ones = PlanMark(w.Here(), *around, mark, true, true);
		look("landmark", p, one, ones, ones.outline, p);
		for (Works kind : {Works::CoalMine, Works::Farm, Works::PowerStation, Works::OilRig}) {
			const SitePlan site = PlanSite(w.Here(), *w.Money()->Sites(), all, kind, Mm(p.x), Mm(p.y), 7), sites = PlanSite(w.Here(), *w.Money()->Sites(), all, kind, Mm(p.x), Mm(p.y), 7, -1, true);
			look("industry", p, site, sites, sites.outline, sites.where.XY());
		}
	}
	for (auto &[name, n] : seen) Check(n[1] > 0 && n[2] == 0 && n[3] == 0, name + ": " + std::to_string(n[0]) + " plans, refused", n[1]);
	for (auto &[name, t] : slow) std::printf("  %s: %.2f ms refused, %.2f ms shown\n", name.c_str(), t.first, t.second);
	for (auto &[why, n] : whys) std::printf("  kind %d: %d\n", why, n);
	Check(most <= 200, "never too many areas", double(most));
	Check(more / 260 < 30, "milliseconds more for an airport", more / 260);
}

int main(int count, char **names)
{
	const std::string part = count > 1 ? names[1] : "";
	if (part.empty() || part == "shown") TestShown();
	if (part.empty() || part == "turned") TestTurned();
	if (part.empty() || part == "ships") TestShips();
	if (part.empty() || part == "deepen") TestDeepen();
	if (part.empty() || part == "yards") TestYards();
	if (part.empty() || part == "hubs") TestHubs();
	if (part.empty() || part == "red") TestRed();
	return failures ? 1 : 0;
}
