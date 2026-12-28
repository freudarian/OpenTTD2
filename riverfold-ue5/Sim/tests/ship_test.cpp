// Tests for ships and water.
#include "rv/bays.h"
#include "rv/harbour.h"
#include "rv/ships.h"
#include "rv/water.h"
#include "rv/tuning.h"
#include "common.h"
#include <cstring>

using namespace rv;

static std::shared_ptr<const MapPlan> MapOf(uint32_t seed, int size = 8, uint8_t sea = 35)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.sea = sea; c.rivers = Amount::Many;
	return MapPlan::Make(c, Threads);
}
struct Coast {
	std::shared_ptr<const MapPlan> map;
	Terrain land;
	std::shared_ptr<Network> net = std::make_shared<Network>();
	std::vector<House> houses;
	std::vector<TownSpot> towns;
	explicit Coast(uint32_t seed, int size = 8, uint8_t sea = 35) : map(MapOf(seed, size, sea)), land(map) {}
	Place Here() const { return {&land, *net, houses, towns, map.get()}; }
};
static constexpr ShipSize BOAT{12, 50, 50}, COASTER{35, 110, 150}, LARGE{80, 240, 320};

static void TestChart()
{
	Coast t(3);
	double begin = Now();
	ChartPtr chart = Chart::Make(t.Here(), t.land.Reach(), Threads);
	std::printf("      a chart of 8 km takes %.0f ms\n", Now() - begin);
	/* What it says is true. */
	Random r{5};
	int wrong = 0, wet = 0;
	for (int i = 0; i < 20000; i++) {
		const int n = int(r.Below(uint32_t(chart->depth.size())));
		if (!chart->depth[size_t(n)]) continue;
		wet++;
		const Vec2 p = chart->PointOf(n);
		wrong += !t.Here().Wet(p) || chart->Depth(p) > t.land.Water(p.x, p.y, t.land.Height(p.x, p.y)) - t.land.Height(p.x, p.y) + 0.001;
	}
	Check(wet > 2000 && wrong == 0, "depths are those of the water", wet);
	size_t before = 0;
	for (ShipSize s : {BOAT, COASTER, LARGE}) {
		begin = Now();
		const SeaPtr sea = Sea::Make(chart, s);
		size_t open = 0;
		for (uint8_t x : sea->room) open += x > 0;
		std::printf("      %.1f m deep and %.0f m wide: %.1f%% of the map, in %.1f ms\n", s.draught / 10.0, s.beam / 10.0, 100.0 * double(open) / double(sea->room.size()), Now() - begin);
		Check(open > 0 && (!before || open < before), "larger ships have less water", double(open));
		before = open;
	}
	/* Land that rises in the sea closes it, and the chart follows. */
	const SeaPtr sea = Sea::Make(chart, COASTER);
	int at = -1;
	for (size_t i = 0; i < sea->room.size() && at < 0; i++) if (sea->room[i] == tune::SEA_ROOM && chart->depth[i] < 80) at = int(i);
	Check(at >= 0, "a place in shallow sea");
	const Vec2 p = chart->PointOf(at);
	std::vector<LandChange> log;
	for (int k = 0; k < 40; k++) t.land.Apply(Brush::Raise, p.x, p.y, 60, 1, 1, 0, Threads, log);
	std::vector<Chart::Area> areas;
	for (const LandChange &c : log) { const LandRect q = TileRect(c.tile); areas.push_back({{double(q.x0), double(q.y0)}, {double(q.x1), double(q.y1)}}); }
	const ChartPtr next = chart->Changed(t.Here(), areas);
	Check(next && next->Depth(p) == 0, "an island rises", next ? next->Depth(p) : -1);
	Check(next && *next == *Chart::Make(t.Here(), t.land.Reach(), Threads), "a change gives the same as a new chart");
	Check(!next || !next->Changed(t.Here(), areas), "and nothing when nothing changed");
	/* A bridge. */
	int low = -1;
	for (size_t i = 0; i < sea->room.size() && low < 0; i++) if (sea->room[i] == tune::SEA_ROOM && int(i) != at && (chart->PointOf(int(i)) - p).Length() > 500) low = int(i);
	const Vec2 q = chart->PointOf(low);
	const Path path = Path::Straight(q - Vec2{40, 0}, q + Vec2{40, 0});
	const int count = 41;
	t.net->AddEdge(Kind::Road, t.net->AddNode({q.x - 40, q.y, 9}), t.net->AddNode({q.x + 40, q.y, 9}), path, std::vector<double>(count, 9), std::vector<uint8_t>(count, 1));
	const ChartPtr under = next->Changed(t.Here(), {{q - Vec2{50, 20}, q + Vec2{50, 20}}});
	Check(under && under->head[size_t(low)] == 15, "7.5 m under a bridge", under ? under->head[size_t(low)] / 2.0 : -1);
	Check(under && Sea::Make(under, BOAT)->Open(q) && !Sea::Make(under, COASTER)->Open(q), "a small boat fits under it, a coaster does not");
}

static void TestWays()
{
	for (int size : {8, 32}) {
		Coast t(4, size);
		double begin = Now();
		const ChartPtr chart = Chart::Make(t.Here(), t.land.Reach(), Threads);
		std::printf("      a chart of %d km: %.0f ms", size, Now() - begin);
		begin = Now();
		const SeaPtr sea = Sea::Make(chart, BOAT);
		std::printf(", for one size %.0f ms\n", Now() - begin);
		std::vector<int> open;
		for (size_t i = 0; i < sea->room.size(); i++) if (sea->room[i]) open.push_back(int(i));
		Random r{9};
		int found = 0, none = 0, bad = 0;
		double most = 0, sum = 0, longest = 0, detour = 0;
		int64_t looked = 0;
		for (int k = 0; k < (size == 8 ? 300 : 60); k++) {
			const Vec2 a = chart->PointOf(open[r.Below(uint32_t(open.size()))]);
			const Vec2 b = chart->PointOf(open[r.Below(uint32_t(open.size()))]);
			begin = Now();
			const SeaWay w = FindWay(*sea, a, b);
			const double ms = Now() - begin;
			most = std::max(most, ms); sum += ms; looked += w.looked;
			if (w.ok != (sea->PartAt(a) == sea->PartAt(b))) bad++;
			if (!w.ok) { none++; continue; }
			found++;
			for (size_t i = 1; i < w.points.size(); i++) bad += !sea->Straight(w.points[i - 1], w.points[i]);
			bad += w.points.front().x != a.x || w.points.back().y != b.y;
			longest = std::max(longest, w.length);
			if ((b - a).Length() > 500) detour = std::max(detour, w.length / (b - a).Length());
		}
		std::printf("      %d ways, %d not connected, longest %.1f km, %.2f ms each, at most %.1f ms, %lld points each\n", found, none, longest / 1000, sum / (found + none), most, (long long)(looked / (found + none)));
		Check(found > 30 && bad == 0, "ways over water", bad);
	}
}

/** Docks and shipyards at many places of the shore. */
static void TestDocks()
{
	Coast t(6);
	const ChartPtr chart = Chart::Make(t.Here(), t.land.Reach(), Threads);
	Place here = t.Here();
	here.chart = chart.get();
	const SeaPtr boats = Sea::Make(chart, BOAT);
	const Area area{-4000, -4000, 4000, 4000};
	Random r{3};
	std::map<std::string, int> why;
	int tried = 0, built = 0, bad = 0, deep = 0, yards = 0;
	double spent = 0, worst = 0;
	const auto none = std::make_shared<const Layout>();
	const auto empty = std::make_shared<const Harbours>();
	for (int k = 0; k < 40000 && tried < 600; k++) {
		const double x = r.Below(7600) - 3800.0;
		const double y = r.Below(7600) - 3800.0;
		/* Close to the shore, as a player would do. */
		if (here.Wet({x, y}) || (!here.Wet({x + 60, y}) && !here.Wet({x - 60, y}) && !here.Wet({x, y + 60}) && !here.Wet({x, y - 60}))) continue;
		tried++;
		StationDraft d;
		d.kind = StopKind::Dock; d.bays = uint8_t(1 + tried % 3); d.ax = Mm(x); d.ay = Mm(y);
		const double begin = Now();
		const StationPlan p = PlanStation(here, none, 1, d, area);
		const double ms = Now() - begin;
		spent += ms; worst = std::max(worst, ms);
		if (!p.ok) { std::string s = p.problem; for (char &c : s) if (c >= '0' && c <= '9') c = '#'; why[s]++; continue; }
		built++;
		const Berth &b = p.layout->berths.begin()->second;
		const Slab &s = p.layout->slabs.begin()->second;
		deep += p.depth >= DockOf(d.bays).depth;
		/* The quay stands at deep water, and its yard on land. */
		const Mooring m = MooringAt(b, DockLength(b) / 2, 10);
		bad += !here.Wet(m.at) || !OnBays(s, b.line[2], 0.5) || (m.before - m.at).Dot(m.at - s.At(s.Length() / 2).XY()) < 0;
		bad += here.Wet(s.At(s.Length() / 2).XY() - (m.before - m.at).Unit() * (s.width / 2 - 1));
		if (!DockFits(*boats, b)) bad++;
	}
	for (auto &[text, n] : why) std::printf("      %4d %s\n", n, text.c_str());
	std::printf("      %d of %d docks fit, %d with all the depth they want, %.2f ms each, at most %.1f ms\n", built, tried, deep, spent / tried, worst);
	Check(built > tried / 3, "docks fit in many places", built);
	Check(bad == 0, "with the quay in deep water and the yard on land", bad);
	bad = 0;
	for (int i = 0; i < 1000; i++) {
		const double x = r.Below(7600) - 3800.0;
		const double y = r.Below(7600) - 3800.0;
		const HarbourPlan p = PlanHarbours(here, empty, 1, {HarbourTool::Shipyard, Mm(x), Mm(y)});
		if (!p.ok) continue;
		yards++;
		const Shipyard &yard = p.harbours->yards.begin()->second;
		bad += boats->Nearest(yard.Gate(), 30) < 0 || here.Wet(yard.p - yard.out * Shipyard::BACK);
		const HarbourPlan gone = PlanHarbours(here, p.harbours, 1, {HarbourTool::Remove, Mm(yard.p.x), Mm(yard.p.y)});
		bad += !gone.ok || !gone.harbours->yards.empty() || PlanHarbours(here, p.harbours, 2, {HarbourTool::Remove, Mm(yard.p.x), Mm(yard.p.y)}).ok;
	}
	Check(yards > 10 && bad == 0, "shipyards at the shore", yards);
}

/** A coast with an economy, stations and ships, without a World. */
struct Port : Coast, Outside {
	Economy e;
	Stations st;
	Ships sh;
	ChartPtr chart;
	std::vector<uint32_t> stations; ///< The docks that were built.
	double worst = 0, total = 0;
	int steps = 0;
	static Settings Quiet(int year) { Settings s; s[Setting::Production] = PRODUCTION_FROZEN; s[Setting::Subsidies] = 0; s[Setting::Industries] = 0; s[Setting::Recessions] = 0; s[Setting::Breakdowns] = 0; s[Setting::FirstYear] = year; return s; }
	explicit Port(uint32_t seed, int year = 1950, int size = 8) : Coast(seed, size, 55), e(seed, Quiet(year), Area{}), st(seed + 1), sh(seed + 2)
	{
		e.Do(1, StartCompany{}, *this); e.Do(2, StartCompany{}, *this);
		for (auto &[id, c] : e.companies) c.Post(Row::Other, 100000000000);
		chart = Chart::Make(Coast::Here(), land.Reach(), Threads);
		sh.SetWater(chart);
	}
	Place Here() const override { Place p = Coast::Here(); p.chart = chart.get(); return p; }
	void Claims(const Party &p, Cargo c, std::vector<Claim> &out) const override { st.Claims(p, c, out); }
	void Arrive(uint32_t s, Packet p) override { st.Arrive(s, std::move(p), e); }
	Answer Do(const ShipCommand &c, uint8_t company = 1) { Place p = Here(); Ships::Scene s{e, st, p}; return sh.Do(company, c, s); }
	uint32_t Dock(Vec2 at, int size)
	{
		StationDraft d;
		d.kind = StopKind::Dock; d.bays = uint8_t(size); d.ax = Mm(at.x); d.ay = Mm(at.y); d.join = JOIN_NONE;
		const Place here = Here();
		const StationPlan p = PlanStation(here, st.Plan(), 1, d, Area{-4000, -4000, 4000, 4000});
		if (!p.ok) return 0;
		st.SetLayout(p.layout, e, here);
		return p.station;
	}
	const Berth &BerthOf(uint32_t station) const { for (auto &[id, b] : st.Plan()->berths) if (b.station == station) return b; std::abort(); }
	Vec2 Before(uint32_t station) const { const Berth &b = BerthOf(station); return MooringAt(b, DockLength(b) / 2, 10).before; }
	/** Docks of one size along the shore, all on the same water for ships of a size, and a shipyard. */
	uint32_t Fill(int docks, int size, ShipSize ship, double apart, uint32_t seed = 1)
	{
		const SeaPtr sea = Sea::Make(chart, ship);
		std::map<int, int> parts;
		for (int x : sea->part) if (x >= 0) parts[x]++;
		int large = -1;
		for (auto [part, n] : parts) if (large < 0 || n > parts[large]) large = part;
		std::printf("      the largest water is %.0f%% of the map\n", 100.0 * parts[large] / double(sea->part.size()));
		Random r{seed};
		for (int k = 0; k < 60000 && int(stations.size()) < docks; k++) {
			const double x = r.Below(7600) - 3800.0;
			const double y = r.Below(7600) - 3800.0;
			if (Here().Wet({x, y}) || !(Here().Wet({x + 50, y}) || Here().Wet({x - 50, y}) || Here().Wet({x, y + 50}) || Here().Wet({x, y - 50}))) continue;
			bool near = false;
			for (uint32_t s : stations) near |= (Before(s) - Vec2{x, y}).Length() < apart;
			if (near) continue;
			const LayoutPtr old = st.Plan();
			const uint32_t s = Dock({x, y}, size);
			if (!s) continue;
			const int part = sea->PartAt(chart->PointOf(std::max(0, sea->Nearest(Before(s), 40))));
			if (!DockFits(*sea, BerthOf(s)) || part != large) { st.SetLayout(old, e, Here()); continue; }
			stations.push_back(s);
		}
		for (int k = 0; k < 60000 && !stations.empty(); k++) {
			const double x = r.Below(7600) - 3800.0;
			const double y = r.Below(7600) - 3800.0;
			Place here = Here();
			here.layout = st.Plan().get();
			const HarbourPlan p = PlanHarbours(here, sh.Harbour(), 1, {HarbourTool::Shipyard, Mm(x), Mm(y)});
			if (!p.ok) continue;
			const int gate = sea->Nearest(p.harbours->yards.at(p.fresh).Gate(), 40);
			if (gate < 0 || sea->part[size_t(gate)] != large) continue;
			sh.SetHarbours(p.harbours);
			return p.fresh;
		}
		return 0;
	}
	static uint16_t Model(const char *name) { for (size_t i = 0; i < ShipModels().size(); i++) if (!std::strcmp(ShipModels()[i].name, name)) return uint16_t(i); std::abort(); }
	static Order To(uint32_t station, Loading load = Loading::Available, Unloading unload = Unloading::Accepted) { Order o; o.target = station; o.load = load; o.unload = unload; return o; }
	uint32_t Buy(uint32_t yard, const char *model, std::vector<Order> orders, Cargo kind = NOTHING)
	{
		const Answer a = Do(BuyShip{yard, Model(model), kind});
		if (!a.ok) { std::printf("      cannot buy: %s\n", a.message.c_str()); return 0; }
		Do(SetOrders{a.id, orders}); Do(RunTrain{a.id, true});
		return a.id;
	}
	std::string Status(uint32_t id) { Place p = Here(); return sh.StatusOf(sh.ships.at(id), Ships::Scene{e, st, p}); }
	void Step()
	{
		e.Step(*this);
		Place p = Here();
		st.Step(e, p); st.heard.clear();
		Ships::Scene s{e, st, p};
		const double t = Now();
		sh.Step(s);
		worst = std::max(worst, Now() - t); total += Now() - t; steps++;
		Watch();
	}
	/* What must always hold. */
	int aground = 0, touching = 0, jumps = 0;
	std::map<uint32_t, Vec2> before;
	void Watch()
	{
		for (auto &[id, s] : sh.ships) {
			if (!sh.Afloat(s)) { before.erase(id); continue; }
			aground += !Here().Wet(s.p);
			if (auto b = before.find(id); b != before.end() && (b->second - s.p).Length() > s.kmh / 3.6 * 0.05 * 1.5 + 0.1 && jumps < 0) std::printf("J %d %s phase %d aim %d move %.2f aside %.1f along %.1f speed %.1f\n", steps, s.name.c_str(), int(s.phase), int(s.aim), (b->second - s.p).Length(), s.aside, s.along, s.speed);
			if (auto b = before.find(id); b != before.end()) jumps += (b->second - s.p).Length() > s.kmh / 3.6 * 0.05 * 1.5 + 0.1;
			before[id] = s.p;
		}
		if (steps % 20) return;
		for (auto a = sh.ships.begin(); a != sh.ships.end(); ++a) for (auto b = std::next(a); b != sh.ships.end(); ++b) if (sh.Afloat(a->second) && sh.Afloat(b->second)) if (Touch(a->second, b->second)) { if (touching++ < 400 && touching % 25 == 1) for (const Ship *s : {&a->second, &b->second}) std::printf("T %d %s phase %d aim %d p %.0f %.0f dir %.2f %.2f speed %.1f limit %.1f wait %d aside %.1f lean %.1f\n", steps, s->name.c_str(), int(s->phase), int(s->aim), s->p.x, s->p.y, s->dir.x, s->dir.y, s->speed, s->limit, s->waiting < 0 ? -1 : int(e.clock.tick - s->waiting), s->aside, s->lean); }
	}
	static bool Touch(const Ship &a, const Ship &b)
	{
		if ((a.p - b.p).Length() > (a.Body() + b.Body()) / 2) return false;
		for (double u = -0.45; u < 0.46; u += 0.1) for (double v = -0.45; v < 0.46; v += 0.1) if ((a.p + a.dir * (u * a.Body()) - b.p - b.dir * (v * b.Body())).Length() < (a.Beam() + b.Beam()) / 2 * 0.85) return true;
		return false;
	}
};

static void TestSail()
{
	Port t(6);
	const uint32_t yard = t.Fill(2, 2, COASTER, 2500);
	Check(yard && t.stations.size() == 2, "two docks and a shipyard on the same water", double(t.stations.size()));
	if (!yard || t.stations.size() < 2) return;
	const uint32_t id = t.Buy(yard, "Walrus", {Port::To(t.stations[0]), Port::To(t.stations[1], Loading::Available, Unloading::Transfer)});
	std::printf("      %.1f km apart\n", (t.Before(t.stations[0]) - t.Before(t.stations[1])).Length() / 1000);
	int visits = 0;
	std::string last;
	for (int i = 0; i < 80000 && visits < 4; i++) {
		const TrainState was = t.sh.ships.at(id).state;
		t.Step();
		visits += was != TrainState::AtStation && t.sh.ships.at(id).state == TrainState::AtStation;
		if (i % 4000 == 0) if (std::string now = t.Status(id); now != last) { last = now; const Ship &s = t.sh.ships.at(id); std::printf("      %5d: %s (%.0f, %.0f)\n", i / 20, now.c_str(), s.p.x, s.p.y); }
	}
	Check(visits == 4, "it goes from one dock to the other and back", visits);
	Check(t.aground == 0 && t.jumps == 0, "it never leaves the water, and never jumps", t.aground + t.jumps * 1000);
	/* To the shipyard, and sold. */
	Check(t.Do(SendToDepot{id, true}).ok, "sent to the shipyard");
	for (int i = 0; i < 30000 && t.sh.ships.at(id).state != TrainState::InDepot; i++) t.Step();
	Check(t.sh.ships.at(id).state == TrainState::InDepot && t.sh.ships.at(id).stopped, t.Status(id));
	Check(t.Do(SellShip{id}).ok && t.sh.ships.empty(), "and sold");
}

static void TestWait()
{
	Port t(6);
	const uint32_t yard = t.Fill(2, 1, COASTER, 2000);
	Check(yard && t.stations.size() == 2, "two small docks", double(t.stations.size()));
	if (!yard || t.stations.size() < 2) return;
	/* Ten ships of 58 m and a quay of 60 m. */
	std::vector<uint32_t> ids;
	for (int i = 0; i < 10; i++) ids.push_back(t.Buy(yard, "Gannet", {Port::To(t.stations[0]), Port::To(t.stations[1])}));
	std::map<uint32_t, int> visits;
	int most = 0, together = 0, longest = 0;
	std::map<uint32_t, int> still;
	for (int i = 0; i < 72000; i++) {
		std::map<uint32_t, TrainState> was;
		for (uint32_t id : ids) was[id] = t.sh.ships.at(id).state;
		t.Step();
		int anchored = 0;
		std::map<uint32_t, int> at;
		for (uint32_t id : ids) {
			const Ship &s = t.sh.ships.at(id);
			visits[id] += was[id] != TrainState::AtStation && s.state == TrainState::AtStation;
			anchored += s.phase == Ship::Phase::Anchored;
			if (s.state == TrainState::AtStation) together = std::max(together, ++at[s.berth]);
			still[id] = s.speed < 0.1 && s.state != TrainState::AtStation && s.phase == Ship::Phase::Sailing ? still[id] + 1 : 0;
			longest = std::max(longest, still[id]);
		}
		most = std::max(most, anchored);
	}
	int least = 1000, all = 0;
	for (auto &[id, n] : visits) { least = std::min(least, n); all += n; }
	std::printf("      %d visits in an hour, at least %d each, up to %d at anchor, the longest stop on the way %d s, %.3f ms a step, at most %.1f\n", all, least, most, longest / 20, t.total / t.steps, t.worst);
	Check(together == 1, "one at a time at the quay", together);
	Check(most >= 3, "the others wait at anchor", most);
	Check(least >= 2, "everybody gets a turn", least);
	Check(t.touching == 0, "nobody touches another", t.touching);
	Check(t.aground == 0 && t.jumps == 0, "on the water, without jumps", t.aground + t.jumps * 1000);
}

static void TestMeet()
{
	Port t(6, 1975);
	const uint32_t yard = t.Fill(6, 2, COASTER, 1200);
	Check(yard && t.stations.size() >= 4, "docks around the water", double(t.stations.size()));
	if (!yard || t.stations.size() < 2) return;
	Random r{4};
	std::vector<uint32_t> ids;
	for (int i = 0; i < 40; i++) {
		const uint32_t a = t.stations[r.Below(uint32_t(t.stations.size()))];
		uint32_t b = a;
		while (b == a) b = t.stations[r.Below(uint32_t(t.stations.size()))];
		ids.push_back(t.Buy(yard, i % 3 == 0 ? "Beaver" : i % 3 == 1 ? "Gannet" : "Duckling", {Port::To(a), Port::To(b)}));
	}
	std::map<uint32_t, int> visits;
	int moving = 0;
	for (int i = 0; i < 72000; i++) {
		std::map<uint32_t, TrainState> was;
		for (uint32_t id : ids) was[id] = t.sh.ships.at(id).state;
		t.Step();
		for (uint32_t id : ids) { visits[id] += was[id] != TrainState::AtStation && t.sh.ships.at(id).state == TrainState::AtStation; moving += t.sh.ships.at(id).speed > 1; }
	}
	int least = 1000, all = 0;
	uint32_t who = 0;
	for (auto &[id, n] : visits) { if (n < least) { least = n; who = id; } all += n; }
	std::printf("      40 ships: %d visits in an hour, at least %d each (%s), %.0f%% moving, %d touches in %d looks, %.3f ms a step, at most %.1f\n", all, least, t.Status(who).c_str(), moving / 720.0 / 40, t.touching, 3600, t.total / t.steps, t.worst);
	Check(least >= 1 && all > 120, "everybody arrives", all);
	Check(t.touching < 40, "ships hardly ever touch", t.touching);
	Check(t.aground == 0 && t.jumps == 0, "on the water, without jumps", t.aground + t.jumps * 1000);
}

/** An island mine, as in the description: it pays, though the ship is slow. */
static void TestEarn()
{
	Port t(6);
	const uint32_t yard = t.Fill(2, 2, COASTER, 2500);
	if (!yard || t.stations.size() < 2) { Check(false, "two docks"); return; }
	auto land = [&](uint32_t s) { const Slab &d = t.st.Plan()->slabs.at(t.BerthOf(s).yard); return d.At(d.Length() / 2).XY(); };
	const Vec2 a = land(t.stations[0]), b = land(t.stations[1]);
	t.e.Insert(Works::CoalMine, Mm(a.x), Mm(a.y)); t.e.Insert(Works::PowerStation, Mm(b.x), Mm(b.y));
	const uint32_t id = t.Buy(yard, "Walrus", {Port::To(t.stations[0], Loading::FullAny), Port::To(t.stations[1])});
	const int64_t price = t.sh.ships.at(id).value;
	int64_t earned = 0, before = 0;
	for (int i = 0; i < 4 * 365 * tune::DAY_TICKS; i++) {
		t.Step();
		const int64_t now = t.sh.ships.at(id).earned - t.sh.ships.at(id).cost;
		earned += now - (std::abs(now) < std::abs(before) && t.e.Today().month == 1 && t.e.Today().day == 1 ? 0 : before);
		before = now;
	}
	const double profit = double(earned) / 4 / 100;
	std::printf("      %.1f km: %.0f in a year after costs, for a ship of %.0f\n", (a - b).Length() / 1000, profit, double(price) / 100);
	Check(profit > 0, "a coal line pays", profit);
	Check(profit * 100 < double(price), "but not back in a year", profit);
}

/** What happens when docks, shipyards, land and bridges change. */
static void TestChange()
{
	Port t(6);
	const uint32_t yard = t.Fill(2, 2, COASTER, 2500);
	if (!yard || t.stations.size() < 2) { Check(false, "two docks"); return; }
	const uint32_t id = t.Buy(yard, "Gannet", {Port::To(t.stations[0]), Port::To(t.stations[1])});
	const Ship &s = t.sh.ships.at(id);
	auto empty = std::make_shared<Harbours>(*t.sh.Harbour());
	empty->yards.clear();
	Check(!t.sh.Danger(*empty).empty(), t.sh.Danger(*empty));
	while (s.state != TrainState::AtStation && t.steps < 40000) t.Step();
	Check(s.state == TrainState::AtStation, "at the quay");
	Check(t.sh.Danger(*empty).empty(), "an empty shipyard can go");
	Layout none;
	Check(!t.sh.Danger(none).empty(), t.sh.Danger(none));
	while (s.state == TrainState::AtStation || s.along < 600) t.Step();
	/* A wall from shore to shore, or a low bridge, cuts it off: here everything between the docks becomes low. */
	auto low = std::make_shared<Chart>(*t.chart);
	const Vec2 to = t.Before(t.stations[1]);
	for (size_t i = 0; i < low->head.size(); i++) if (const double d = (low->PointOf(int(i)) - to).Length(); d > 300 && d < 340) low->head[i] = 10;
	const std::vector<std::string> cut = t.sh.CutOff(low, *t.st.Plan());
	Check(cut.size() == 1 && cut[0] == s.name, "the preview of a low bridge names the ship that cannot pass", double(cut.size()));
	Check(t.sh.CutOff(t.chart, *t.st.Plan()).empty(), "and nobody without it");
	t.sh.SetWater(low);
	bool lost = false;
	for (int i = 0; i < 30000 && !lost; i++) { t.Step(); lost = s.trouble == Unit::Trouble::NoWay; }
	Check(lost, t.Status(id));
	t.sh.SetWater(t.chart);
	for (int i = 0; i < 1500; i++) t.Step();
	Check(s.trouble == Unit::Trouble::None && s.speed > 1, t.Status(id));
	/* Too large for a dock. */
	const uint32_t big = t.Do(BuyShip{yard, Port::Model("Narwhal"), NOTHING}).id;
	if (big) std::printf("      a Narwhal can be bought here\n");
	Check(!t.Do(BuyShip{yard, Port::Model("Skimmer"), NOTHING}).ok, "a hovercraft in 1950 is too early");
	Check(!t.Do(RefitShip{id, Cargo::Mail}).ok, t.Do(RefitShip{id, Cargo::Mail}).message);
	Check(!t.Do(SellShip{id}, 2).ok, t.Do(SellShip{id}, 2).message);
	Check(t.aground == 0, "always on the water", t.aground);
}

/** The same on every computer, and after loading. */
static void TestSame()
{
	Port t(6);
	const uint32_t yard = t.Fill(3, 1, COASTER, 1200);
	if (!yard || t.stations.size() < 3) { Check(false, "three docks"); return; }
	Random r{12};
	for (int i = 0; i < 12; i++) {
		const uint32_t a = r.Below(3);
		const uint32_t b = r.Below(2);
		t.Buy(yard, i % 2 ? "Gannet" : "Duckling", {Port::To(t.stations[a]), Port::To(t.stations[(a + 1 + b) % 3])});
	}
	for (int i = 0; i < 9000; i++) t.Step();
	const std::vector<uint8_t> save = t.sh.Save();
	Ships other(0);
	Check(other.Restore(save, t.chart) && other.Digest() == t.sh.Digest(), "loaded", double(save.size()));
	/* Both go on beside each other, with their own stations. */
	Economy e2 = t.e;
	Stations st2 = t.st;
	for (int i = 0; i < 6000; i++) t.Step();
	const uint64_t one = t.sh.Digest();
	std::swap(t.e, e2); std::swap(t.st, st2); std::swap(t.sh, other);
	for (int i = 0; i < 6000; i++) t.Step();
	Check(t.sh.Digest() == one, "a loaded game goes on in the same way");
	int wrong = 0;
	Random harm{8};
	for (int i = 0; i < 300; i++) {
		std::vector<uint8_t> bad = save;
		const uint32_t at = harm.Below(uint32_t(bad.size()));
		const uint32_t bit = harm.Below(8);
		bad[at] ^= uint8_t(1u << bit);
		wrong += Ships(0).Restore(bad, t.chart);
	}
	Check(wrong == 0, "a damaged save is refused", wrong);
	std::printf("      digest 0x%016llx\n", (unsigned long long)one);
	constexpr uint64_t EXPECTED = 0x504a3099cbf810aa;
	Check(one == EXPECTED, "the same as on every other computer");
}

int main(int argc, char **argv)
{
	struct Part { const char *name; void (*run)(); } parts[] = {{"chart", TestChart}, {"ways", TestWays}, {"docks", TestDocks}, {"sail", TestSail}, {"wait", TestWait}, {"meet", TestMeet}, {"earn", TestEarn}, {"change", TestChange}, {"same", TestSame}};
	for (const Part &p : parts) if (argc < 2 || !std::strcmp(argv[1], p.name)) p.run();
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
