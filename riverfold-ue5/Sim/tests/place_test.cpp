// Riverfold: what a player sees before something is built, and the yards of houses.
#include "rv/coach.h"
#include "rv/ships.h"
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

int main(int count, char **names)
{
	const std::string part = count > 1 ? names[1] : "";
	if (part.empty() || part == "shown") TestShown();
	if (part.empty() || part == "turned") TestTurned();
	if (part.empty() || part == "ships") TestShips();
	if (part.empty() || part == "deepen") TestDeepen();
	if (part.empty() || part == "yards") TestYards();
	if (part.empty() || part == "hubs") TestHubs();
	return failures ? 1 : 0;
}
