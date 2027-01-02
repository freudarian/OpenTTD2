// Tests for ships and water.
#include "rv/bays.h"
#include "rv/canal.h"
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
		for (uint8_t x : sea->room.All()) open += x > 0;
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
	for (int k = 0; k < 40; k++) t.land.Apply(Brush::Raise, p.x, p.y, 60, 1, 1, 0, Threads, log, {}, uint32_t(k));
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

/** The same as its description, point by point: steps to the nearest closed point, and water that is connected. */
static bool AsDescribed(const Sea &sea)
{
	const Chart &c = *sea.chart;
	const int side = c.Side(), wide = sea.size.beam > 120 ? 1 : 0;
	const auto good = [&](int x, int y) { const size_t i = size_t(y * side + x); return x >= 0 && y >= 0 && x < side && y < side && c.depth[i] >= sea.size.draught + tune::KEEL_ROOM && c.head[i] >= (sea.size.height + tune::MAST_ROOM + 4) / 5; };
	std::vector<int32_t> part(c.depth.size(), -1);
	int32_t next = 0;
	for (int i = 0; i < side * side; i++) {
		int steps = 0;
		for (bool all = true; all && steps < tune::SEA_ROOM + wide; steps += all) for (int y = -steps; y <= steps && all; y++) for (int x = -steps; x <= steps && all; x++) all = good(i % side + x, i / side + y);
		if (sea.room[size_t(i)] != std::max(0, steps - wide)) return false;
	}
	for (int i = 0; i < side * side; i++) if (sea.room[size_t(i)] && part[size_t(i)] < 0) {
		std::vector<int> stack{i};
		part[size_t(i)] = next;
		while (!stack.empty()) {
			const int at = stack.back();
			stack.pop_back();
			for (auto [x, y] : {std::pair{at % side - 1, at / side}, {at % side + 1, at / side}, {at % side, at / side - 1}, {at % side, at / side + 1}}) {
				const size_t n = size_t(y * side + x);
				if (x >= 0 && y >= 0 && x < side && y < side && sea.room[n] && part[n] < 0) { part[n] = next; stack.push_back(int(n)); }
			}
		}
		next++;
	}
	return part == sea.part.All();
}

/** The sea of one size of ship, made new and brought up to date after changes. */
static void TestSeas()
{
	Coast t(3, 8);
	const ChartPtr first = Chart::Make(t.Here(), t.land.Reach(), Threads);
	const int side = first->Side();
	Random r{5};
	for (ShipSize size : {BOAT, LARGE}) {
		ChartPtr chart = first;
		SeaPtr sea = Sea::Make(chart, size);
		bool made = AsDescribed(*sea), same = true;
		for (int n = 0; n < 40; n++) {
			auto next = std::make_shared<Chart>(*chart);
			for (int k = 0; k < 3; k++) {
				/* Squares and long walls, some at the edge of the map. */
				const int x = int(r.Below(uint32_t(side))), y = int(r.Below(uint32_t(side))), w = int(r.Below(k ? 6 : 200)) + 1, h = int(r.Below(k == 1 ? 200 : 6)) + 1;
				const uint8_t deep = r.Below(2) ? 200 : 0, high = r.Below(3) ? Chart::OPEN : 10;
				for (int b = y; b < std::min(side, y + h); b++) for (int a = x; a < std::min(side, x + w); a++) { next->depth[size_t(b * side + a)] = deep; next->head[size_t(b * side + a)] = high; }
			}
			sea = Sea::After(*sea, next);
			chart = next;
			const SeaPtr fresh = Sea::Make(chart, size);
			same &= fresh->room.All() == sea->room.All() && fresh->part.All() == sea->part.All() && sea->chart == chart;
			if (n % 10 == 9) made &= AsDescribed(*fresh);
		}
		Check(made, "the sea of a ship is as described");
		Check(same, "a sea after changes is the same as a new one");
		Check(Sea::After(*sea, std::make_shared<Chart>(*chart))->room.Shares(sea->room), "without a change nothing is copied");
	}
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
	Locks locks;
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
	/* As the world does it when an industry opens or closes. */
	void SiteChanged(const Party &) override
	{
		const LayoutPtr old = st.Plan(), now = WithRigs(old, *e.Sites());
		if (now == old) return;
		st.SetLayout(now, e, Here());
		std::vector<Chart::Area> areas;
		for (const Layout *l : {old.get(), now.get()}) for (auto &[id, s] : l->slabs) if (s.rig) areas.push_back({s.line.front() - Vec2{100, 100}, s.line.front() + Vec2{100, 100}});
		Place p = Here();
		p.layout = now.get();
		if (ChartPtr next = chart->Changed(p, areas)) { chart = next; sh.SetWater(chart); }
	}
	Answer Do(const ShipCommand &c, uint8_t company = 1) { Place p = Here(); Ships::Scene s{e, st, p}; return sh.Do(company, c, s); }
	uint32_t Dock(Vec2 at, int size, uint8_t company = 1)
	{
		StationDraft d;
		d.kind = StopKind::Dock; d.bays = uint8_t(size); d.ax = Mm(at.x); d.ay = Mm(at.y); d.join = JOIN_NONE;
		const Place here = Here();
		const StationPlan p = PlanStation(here, st.Plan(), company, d, Area{-4000, -4000, 4000, 4000});
		if (!p.ok) return 0;
		st.SetLayout(p.layout, e, here);
		return p.station;
	}
	const Berth &BerthOf(uint32_t station) const { for (auto &[id, b] : st.Plan()->berths) if (b.station == station) return b; std::abort(); }
	Vec2 Before(uint32_t station) const { const Berth &b = BerthOf(station); return MooringAt(b, DockLength(b) / 2, 10).before; }
	/** Docks of one size along the shore, all on the same water for ships of a size, and a shipyard. */
	uint32_t Fill(int docks, int size, ShipSize ship, double apart, uint32_t seed = 1, uint8_t company = 1)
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
			const uint32_t s = Dock({x, y}, size, company);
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
			const HarbourPlan p = PlanHarbours(here, sh.Harbour(), company, {HarbourTool::Shipyard, Mm(x), Mm(y)});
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
	uint32_t Buy(uint32_t yard, const char *model, std::vector<Order> orders, Cargo kind = NOTHING, uint8_t company = 1)
	{
		const Answer a = Do(BuyShip{yard, Model(model), kind}, company);
		if (!a.ok) { std::printf("      cannot buy: %s\n", a.message.c_str()); return 0; }
		if (const Answer b = Do(SetOrders{a.id, orders}, company); !b.ok) std::printf("      no orders: %s\n", b.message.c_str());
		Do(RunTrain{a.id, true}, company);
		return a.id;
	}
	std::string Status(uint32_t id) { Place p = Here(); return sh.StatusOf(sh.ships.at(id), Ships::Scene{e, st, p}); }
	void Step()
	{
		e.Step(*this);
		Place p = Here();
		st.Step(e, p); st.heard.clear();
		locks.Step();
		Ships::Scene s{e, st, p, &locks};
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
			aground += !Here().Wet(s.p) && !sh.NarrowOf(s);
			if (auto b = before.find(id); b != before.end()) jumps += (b->second - s.p).Length() > s.kmh / 3.6 * 0.05 * 1.5 + 0.1;
			before[id] = s.p;
		}
		if (steps % 20) return;
		for (auto a = sh.ships.begin(); a != sh.ships.end(); ++a) for (auto b = std::next(a); b != sh.ships.end(); ++b) if (sh.Afloat(a->second) && sh.Afloat(b->second)) if (Touch(a->second, b->second)) touching++;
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
	Check(!t.Do(BuyShip{yard, Port::Model("Walrus"), Cargo(200)}).ok, "a cargo that does not exist is refused");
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

/** Far too many ships for one harbour, at the end of a strait and in a bay. */
/** A ship that waits for a full load keeps the only dock: the others say so, and after three months the news does. */
static void TestKeeper()
{
	using tune::DAY_TICKS;
	Port t(6);
	const uint32_t yard = t.Fill(2, 1, COASTER, 2000);
	if (!yard || t.stations.size() < 2) { Check(false, "two small docks for a ship that stays", 0); return; }
	const uint32_t stays = t.Buy(yard, "Gannet", {Port::To(t.stations[0], Loading::FullAll), Port::To(t.stations[1])});
	for (int i = 0; i < 40000 && t.sh.ships.at(stays).state != TrainState::AtStation; i++) t.Step();
	const uint32_t waits = t.Buy(yard, "Gannet", {Port::To(t.stations[0])});
	const std::string says = t.sh.ships.at(stays).name + " lies there until it is full.";
	auto told = [&] { return std::count_if(t.e.news.begin(), t.e.news.end(), [](const News &n) { return n.kind == NewsKind::TrainJam; }); };
	bool seen = false;
	int64_t late = -1;
	for (int i = 0; i < 60000 && late < 0; i++) { t.Step(); seen |= t.Status(waits).find(says) != std::string::npos; if (told()) late = t.e.clock.tick - t.sh.ships.at(waits).queued; }
	Check(seen, "a ship at anchor names the one that keeps the dock", seen);
	Check(late >= 90 * DAY_TICKS && late < 91 * DAY_TICKS, "after three months the news says it", double(late) / DAY_TICKS);
	for (int i = 0; i < 20 * DAY_TICKS; i++) t.Step();
	Check(told() == 1, "once", double(told()));
	/* And the advice works. */
	t.Do(SetOrders{stays, {Port::To(t.stations[0]), Port::To(t.stations[1])}});
	for (int i = 0; i < 6000 && t.sh.ships.at(waits).state != TrainState::AtStation; i++) t.Step();
	Check(t.sh.ships.at(waits).state == TrainState::AtStation, "without a full load the next one gets its turn", 1);
}

static void TestHarbour()
{
	struct Try { uint32_t seed; int size, count, least; };
	for (const Try &x : {Try{12, 2, 20, 28}, Try{9, 3, 24, 36}}) {
		Port t(x.seed, 1930);
		const uint32_t yard = t.Fill(14, x.size, COASTER, 500, x.seed);
		Check(yard && t.stations.size() >= 5, "docks", double(t.stations.size()));
		if (!yard || t.stations.size() < 5) continue;
		/* The one with the least water around it. */
		const SeaPtr sea = Sea::Make(t.chart, COASTER);
		auto open = [&](uint32_t st) { const Vec2 m = t.Before(st); int n = 0; for (int a = -400; a <= 400; a += 20) for (int b = -400; b <= 400; b += 20) if (a * a + b * b <= 160000) n += sea->PartAt(m + Vec2{double(a), double(b)}) >= 0; return n; };
		std::vector<uint32_t> by = t.stations, ids;
		std::stable_sort(by.begin(), by.end(), [&](uint32_t a, uint32_t b) { return open(a) < open(b); });
		const char *names[] = {"Gannet", "Walrus", "Puffin"};
		for (int i = 0; i < x.count; i++) ids.push_back(t.Buy(yard, names[i % 3], {Port::To(by[0]), Port::To(by[size_t(1 + i % 4)])}));
		std::map<uint32_t, int> visits;
		std::map<uint32_t, TrainState> was;
		int together = 0;
		for (int i = 0; i < 90000; i++) {
			t.Step();
			int coming = 0;
			for (uint32_t id : ids) {
				const Ship &s = t.sh.ships.at(id);
				if (i >= 18000 && was[id] != TrainState::AtStation && s.state == TrainState::AtStation && s.visited == by[0]) visits[id]++;
				was[id] = s.state;
				coming += s.berth == t.BerthOf(by[0]).id;
			}
			together = std::max(together, coming);
		}
		int all = 0;
		for (auto &[id, n] : visits) all += n;
		std::printf("      %d ships: %d visits in an hour, %d seconds in which two touch, up to %d with a place, %.3f ms a step, at most %.1f\n", x.count, all, t.touching, together, t.total / t.steps, t.worst);
		Check(all >= x.least, "the harbour is busy", all);
		Check(t.touching < 60, "they hardly ever touch", t.touching);
		if (x.size == 3) Check(together >= 2, "several come to a long quay at the same time", together);
		Check(t.aground == 0 && t.jumps == 0, "on the water, without jumps", t.aground + t.jumps * 1000);
	}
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
	Order there = Port::To(t.stations[0], Loading::FullAny), back = Port::To(t.stations[1]);
	there.refit = Cargo::Coal; back.refit = Cargo::IronOre;
	t.Do(SetOrders{id, {there, back}});
	int turns = 0;
	Cargo now = t.sh.ships.at(id).kind;
	for (int i = 0; i < 6 * 365 * tune::DAY_TICKS && turns < 3; i++) { t.Step(); if (t.sh.ships.at(id).kind != now) { now = t.sh.ships.at(id).kind; turns++; } }
	Check(turns == 3, "a ship changes for coal and iron ore in turn", turns);
	there.any = true; there.refit = back.refit = NOTHING; there.load = Loading::Available;
	t.Do(SetOrders{id, {there, back}});
	const int64_t coal = t.e.delivered[int(Cargo::Coal)];
	for (int i = 0; i < 4 * 365 * tune::DAY_TICKS && t.e.delivered[int(Cargo::Coal)] == coal; i++) t.Step();
	Check(t.sh.ships.at(id).kind == Cargo::Coal && t.e.delivered[int(Cargo::Coal)] > coal, "and for what waits");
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
	auto beside = std::make_shared<Chart>(*t.chart);
	for (size_t i = 0; i < beside->head.size(); i++) if ((beside->PointOf(int(i)) - to).Length() < 30) beside->head[i] = 10;
	Check(t.sh.CutOff(beside, *t.st.Plan()).size() == 1, "nor may one lie right in front of the dock");
	t.sh.SetWater(low);
	bool lost = false;
	for (int i = 0; i < 30000 && !lost; i++) { t.Step(); lost = s.trouble == Unit::Trouble::NoWay; }
	Check(lost, t.Status(id));
	t.sh.SetWater(t.chart);
	for (int i = 0; i < 1500; i++) t.Step();
	Check(s.trouble == Unit::Trouble::None && s.speed > 1, t.Status(id));
	/* Orders that a ship can never carry out are refused at once, with the reason. */
	const uint32_t next = t.Do(BuyShip{yard, Port::Model("Gannet"), NOTHING}).id;
	const std::vector<Order> both{Port::To(t.stations[0]), Port::To(t.stations[1])};
	auto flat = std::make_shared<Chart>(*t.chart);
	for (size_t i = 0; i < flat->depth.size(); i++) if ((flat->PointOf(int(i)) - to).Length() < 300) flat->depth[i] = std::min<uint8_t>(flat->depth[i], 15);
	t.sh.SetWater(flat);
	Check(t.Do(SetOrders{next, both}).message.find(" has 1.5 m of water, and a Gannet needs ") != std::string::npos, t.Do(SetOrders{next, both}).message);
	t.sh.SetWater(low);
	Check(t.Do(SetOrders{next, both}).message.starts_with("There is no way by water"), t.Do(SetOrders{next, both}).message);
	Check(t.Do(SetOrders{next, {both[0]}}).ok || t.Do(SetOrders{next, {both[1]}}).ok, "one of the docks alone is fine");
	t.sh.SetWater(t.chart);
	Check(t.Do(SetOrders{next, both}).ok, "and both with the way open");
	t.sh.SetWater(low);
	Check(t.Do(SetOrders{next, {both[0], both[1], both[0]}}).ok, "what was cut off already can still be changed");
	t.sh.SetWater(t.chart);
	Check(t.Do(SellShip{next}).ok, "sold again");
	/* Too large for a dock. */
	const uint32_t big = t.Do(BuyShip{yard, Port::Model("Narwhal"), NOTHING}).id;
	if (big) std::printf("      a Narwhal can be bought here\n");
	Check(!t.Do(BuyShip{yard, Port::Model("Skimmer"), NOTHING}).ok, "a hovercraft in 1950 is too early");
	Check(!t.Do(RefitShip{id, Cargo::Mail}).ok, t.Do(RefitShip{id, Cargo::Mail}).message);
	Check(!t.Do(SellShip{id}, 2).ok, t.Do(SellShip{id}, 2).message);
	Check(t.aground == 0, "always on the water", t.aground);
}

/** The same on every computer, and after loading. */
/** A canal through land, with two locks and two others that join it. Boats sail between both sides. */
static void TestCanal()
{
	Port t(13, 1950);
	const uint32_t yard = t.Fill(1, 1, BOAT, 1200);
	if (!yard) { Check(false, "a shipyard"); return; }
	const SeaPtr sea = Sea::Make(t.chart, ShipModels()[0].size);
	const int home = sea->part[size_t(sea->Nearest(t.sh.Harbour()->yards.at(yard).Gate(), 40))];
	/* Two places on open water with land between them, and far apart for a ship that has to go around. */
	Random r{21};
	Vec2 a, b;
	double best = 0;
	for (int k = 0; k < 60000; k++) {
		const double x = r.Below(7000) - 3500.0;
		const double y = r.Below(7000) - 3500.0;
		const double turn = r.Below(6283) / 1000.0;
		const double length = 900 + r.Below(900);
		const Vec2 p{x, y}, d{Cos(turn), Sin(turn)}, q = p + d * length;
		if (sea->PartAt(p) != home || sea->PartAt(q) < 0 || !sea->Straight(p - d * 150, p + d * 24) || !sea->Straight(q + d * 150, q - d * 24)) continue;
		int land = 0;
		for (int i = 1; i < 20; i++) land += !sea->Open(p + d * (length * i / 20));
		if (land < 13) continue;
		const SeaWay round = FindWay(*sea, p, q);
		const double worth = round.ok ? round.length - length : 30000 - length;
		if (worth > best) { best = worth; a = p; b = q; }
	}
	Check(best > 2500, "a place for a canal", best);
	if (best <= 2500) return;
	const Vec2 d = (b - a).Unit();
	const double length = (b - a).Length();
	auto draw = [&](uint32_t na, uint32_t nb, const Path &path, bool wet_a, bool wet_b, std::vector<Lock> locks) {
		const int count = std::max(3, int(path.length / 2) + 1);
		std::vector<uint8_t> bed(static_cast<size_t>(count), static_cast<uint8_t>(Bed::Ground));
		for (int i = 0; i < count; i++) if ((wet_a && i * 2 < 30) || (wet_b && (count - 1 - i) * 2 < 30)) bed[size_t(i)] = uint8_t(Bed::Water);
		const uint32_t id = t.net->AddEdge(Kind::Canal, na, nb, path, std::vector<double>(size_t(count), 2.0), bed);
		auto e = std::make_shared<Edge>(*t.net->GetEdge(id));
		e->locks = std::move(locks);
		t.net->Replace(e);
		return id;
	};
	/* In three pieces, so that others can join it at two places. The locks stand as close as they may. */
	const uint32_t n0 = t.net->AddNode({a.x, a.y, 2}), n3 = t.net->AddNode({b.x, b.y, 2});
	const Vec2 pa = a + d * (length - 260), pb = a + d * (length - 180);
	const uint32_t n1 = t.net->AddNode({pa.x, pa.y, 2}), n2 = t.net->AddNode({pb.x, pb.y, 2});
	draw(n0, n1, Path::Straight(a, pa), true, false, {{1, 200, 0, 4}, {2, 390, 4, 7}});
	draw(n1, n2, Path::Straight(pa, pb), false, false, {});
	draw(n2, n3, Path::Straight(pb, b), false, true, {});
	const Vec2 side = d.Left();
	for (auto [n, p, dir] : {std::tuple{n1, pa, side}, {n2, pb, side * -1}}) { const Vec2 q = p + dir * 300; draw(n, t.net->AddNode({q.x, q.y, 2}), Path::Straight(p, q), false, false, {}); }
	t.sh.SetCanals(*t.net); t.sh.SetWater(t.chart);
	Check(Joined(*sea, Fairways::Make(*t.net).get(), sea->PartAt(a), sea->PartAt(b)), "both sides are joined");
	/* Buoys on both sides. */
	uint32_t buoys[2];
	for (int k = 0; k < 2; k++) {
		const Vec2 q = k ? b + d * 420 : a - d * 420;
		const int cell = sea->Nearest(q, 400);
		const Vec2 at = cell < 0 ? (k ? b + d * 150 : a - d * 150) : t.chart->PointOf(cell);
		const HarbourPlan p = PlanHarbours(t.Here(), t.sh.Harbour(), 1, {HarbourTool::Buoy, Mm(at.x), Mm(at.y)});
		Check(p.ok, "a buoy " + p.problem);
		if (!p.ok) return;
		t.sh.SetHarbours(p.harbours);
		buoys[k] = p.fresh;
	}
	auto over = [](uint32_t buoy) { Order o; o.kind = OrderKind::Waypoint; o.target = buoy; return o; };
	Check(t.Buy(yard, "Gannet", {over(buoys[0]), over(buoys[1])}) != 0, "a ship that is too wide");
	std::vector<uint32_t> ids;
	const char *names[] = {"Beaver", "Duckling", "Otter"};
	for (int i = 0; i < 14; i++) ids.push_back(t.Buy(yard, names[i % 3 == 2 ? 1 : i % 3], {over(buoys[i % 2]), over(buoys[1 - i % 2])}));
	std::map<uint32_t, int> passed, order;
	int bank = 0, crowded = 0, most = 0;
	double far = 0;
	for (int i = 0; i < 72000; i++) {
		t.Step();
		int in_lock[2] = {0, 0}, now = 0;
		for (uint32_t id : ids) {
			const Ship &s = t.sh.ships.at(id);
			if (!t.sh.Afloat(s)) continue;
			passed[id] += s.order != order[id]; order[id] = s.order;
			for (double end : {-0.5, 0.0, 0.5}) {
				const Vec2 p = s.p + s.dir * (end * s.Body()) - a;
				const double x = p.Dot(d), off = std::abs(p.Cross(d));
				if (x < 40 || x > length - 40 || off > 25) continue;
				now += end == 0;
				far = std::max(far, off + s.Beam() / 2);
				const bool out = off + s.Beam() / 2 > CANAL_HALF + 0.5;
				bank += out;
				for (int k = 0; k < 2; k++) if (std::abs(x - (k ? 390 : 200)) < 44) { if (end == 0) in_lock[k]++; bank += off + s.Beam() / 2 > LOCK_HALF; }
			}
		}
		most = std::max(most, now);
		crowded += in_lock[0] > 1 || in_lock[1] > 1;
	}
	int least = 1000, all = 0;
	for (uint32_t id : ids) { least = std::min(least, passed[id]); all += passed[id]; }
	std::printf("      %d trips through the canal in an hour, at least %d each, up to %d boats in it, %.1f m from the middle at most, %.3f ms a step, at most %.1f\n", all, least, most, far, t.total / t.steps, t.worst);
	Check(least >= 2, "all of them go through", least);
	Check(most >= 4, "several at the same time", most);
	Check(crowded == 0, "one at a time in a lock", crowded);
	Check(bank == 0, "nobody touches the bank", bank);
	Check(t.touching == 0, "nor each other", t.touching);
	Check(t.jumps == 0 && t.aground == 0, "without jumps", t.jumps + t.aground * 100000);
	/* Saved in the middle of it. */
	Ships other(0);
	Check(other.Restore(t.sh.Save(), t.chart), "saved");
	other.SetCanals(*t.net); other.SetWater(t.chart);
	Locks locks2 = t.locks;
	Economy e2 = t.e;
	for (int i = 0; i < 4000; i++) t.Step();
	const uint64_t one = t.sh.Digest();
	std::swap(t.sh, other); std::swap(t.locks, locks2); std::swap(t.e, e2);
	for (int i = 0; i < 4000; i++) t.Step();
	Check(t.sh.Digest() == one, "a loaded game goes on in the same way");
	/* The canal cannot go below a boat. Then all go back to where they can. */
	const Network none;
	Check(!t.sh.Danger(none).empty(), t.sh.Danger(none));
	if (sea->PartAt(a) != sea->PartAt(b)) Check(!t.sh.CutOff(t.chart, *t.st.Plan(), &none).empty(), "and the preview names who would be cut off");
	std::printf("      digest 0x%016llx\n", (unsigned long long)one);
}

/** A rig at sea: everybody may come, and the oil goes to who serves it well. */
static void TestRig()
{
	{ Port old(6, 1920); Check(!old.e.Do(1, FoundIndustry{Works::OilRig, 0, 0}, old).ok, old.e.Do(1, FoundIndustry{Works::OilRig, 0, 0}, old).message); }
	Port t(6, 1960);
	const uint32_t mine = t.Fill(1, 2, COASTER, 2000);
	const uint32_t theirs = t.Fill(2, 2, COASTER, 2000, 2, 2);
	if (!mine || !theirs || t.stations.size() < 2) { Check(false, "a dock for each company"); return; }
	/* On land and near the coast it is refused. */
	auto land = [&](uint32_t s) { const Slab &d = t.st.Plan()->slabs.at(t.BerthOf(s).yard); return d.At(d.Length() / 2).XY(); };
	for (Vec2 p : {land(t.stations[0]), t.Before(t.stations[0])}) { const SitePlan no = t.e.Plan(Works::OilRig, Mm(p.x), Mm(p.y), t.Here()); Check(!no.ok, no.problem); }
	/* The best place for both. */
	SitePlan best;
	double least = 1e18;
	for (double x = -3700; x <= 3700; x += 100) for (double y = -3700; y <= 3700; y += 100) {
		const double far = std::max((Vec2{x, y} - t.Before(t.stations[0])).Length(), (Vec2{x, y} - t.Before(t.stations[1])).Length());
		if (far > least) continue;
		const SitePlan p = t.e.Plan(Works::OilRig, Mm(x), Mm(y), t.Here());
		if (p.ok) { best = p; least = far; }
	}
	Check(best.ok, "a place for a rig", least);
	if (!best.ok) return;
	const uint32_t rig = t.e.Begin(Works::OilRig, best.site.Middle(), t);
	Check(rig && t.e.industries.at(rig).site->parts.size() == 6, "a rig with all its parts");
	uint32_t landing = 0;
	for (auto &[id, s] : t.st.Plan()->slabs) if (s.rig == rig) landing = s.station;
	Check(landing && t.st.all.at(landing).company == 0, landing ? t.st.all.at(landing).name : "no landing");
	Check(WithRigs(t.st.Plan(), *t.e.Sites()) == t.st.Plan(), "nothing more to do");
	Check(t.chart->Depth(best.site.Middle()) == 0, "ships go around it");
	Check(!PlanRemoval(t.st.Plan(), 1, best.site.Middle()).ok, PlanRemoval(t.st.Plan(), 1, best.site.Middle()).problem);
	Check(!t.st.Do(1, NameStation{landing, "Mine"}, t.e).ok, t.st.Do(1, NameStation{landing, "Mine"}, t.e).message);
	const Vec2 a = land(t.stations[0]), b = land(t.stations[1]);
	const uint32_t works[] = {t.e.Insert(Works::Refinery, Mm(a.x), Mm(a.y)), t.e.Insert(Works::Refinery, Mm(b.x), Mm(b.y))};
	/* A town at their dock, so that the people of the rig have somewhere to go. */
	for (int i = 0; i < 200; i++) t.houses.push_back({{b.x + (i % 20 - 10) * 9.0, b.y + (i / 20 - 5) * 9.0, 5}, 0, 1, uint8_t(i % 4)});
	t.towns.push_back({1, "Shoreham", b, 260, 2500});
	/* One company with two ships that wait there in turn, the other with a slow old one. And a ferry for the people. */
	std::vector<uint32_t> ids;
	for (int i = 0; i < 2; i++) ids.push_back(t.Buy(mine, "Sturgeon", {Port::To(landing, Loading::FullAny), Port::To(t.stations[0])}));
	const uint32_t slow = t.Buy(mine ? theirs : 0, "Sturgeon", {Port::To(landing), Port::To(t.stations[1])}, NOTHING, 2);
	const uint32_t ferry = t.Buy(theirs, "Gannet", {Port::To(landing), Port::To(t.stations[1])}, NOTHING, 2);
	Check(ids[0] && ids[1] && slow && ferry, "two companies sail to it");
	if (!ids[0] || !slow || !ferry) return;
	int64_t people = 0, last = 0;
	for (int i = 0; i < 4 * 365 * tune::DAY_TICKS; i++) { t.Step(); const Ship &f = t.sh.ships.at(ferry); const int64_t now = f.caller.station == t.st.PartFor(landing, 2) ? f.holds[0].load.Amount() : 0; if (now > last) people += now - last; last = now; }
	const uint32_t p1 = t.st.PartFor(landing, 1), p2 = t.st.PartFor(landing, 2);
	Check(p1 && p2 && p1 != p2 && p1 != landing, "a part for each company");
	if (!p1 || !p2) return;
	auto oil = [&](uint32_t s) { auto r = t.st.all.at(s).rated.find(Cargo::Oil); return r == t.st.all.at(s).rated.end() ? Station::Rated{} : r->second; };
	auto got = [&](uint32_t id) { return t.e.industries.at(id).Sum(48).got[0]; };
	std::printf("      ratings %d and %d, %d and %d tonnes a month, %lld people went aboard; %s\n", oil(p1).rating, oil(p2).rating, oil(p1).in_month, oil(p2).in_month, (long long)people, t.Status(slow).c_str());
	Check(oil(p1).in_month > 0 && oil(p2).in_month > 0, "both get oil");
	Check((oil(p1).rating > oil(p2).rating) == (oil(p1).in_month > oil(p2).in_month), "the better one gets more");
	Check(got(works[0]) > 600 && got(works[1]) > 300, "the oil arrives at both refineries", got(works[1]));
	Check(people > 5, "some of its people go ashore", double(people));
	Check(t.touching == 0 && t.aground == 0 && t.jumps == 0, "without touching", t.touching + t.aground * 1000 + t.jumps * 1000000);
	/* Saved, and the same afterwards. */
	Stations other(0);
	Check(other.Restore(t.st.Save()) && other.Digest() == t.st.Digest(), "saved with the parts");
	/* A company that stops coming loses its part. */
	t.Do(SetOrders{slow, {}}, 2); t.Do(SetOrders{ferry, {}}, 2);
	for (int i = 0; i < 3 * 365 * tune::DAY_TICKS && t.st.PartFor(landing, 2); i++) t.Step();
	Check(!t.st.PartFor(landing, 2) && t.st.PartFor(landing, 1), "it goes when nobody comes any more");
	/* It closes, also with a ship beside it. */
	for (int i = 0; i < 40000 && t.sh.ships.at(ids[0]).state != TrainState::AtStation; i++) t.Step();
	t.e.industries.erase(rig); t.e.Insert(Works::Farm, 0, 0); t.SiteChanged({Party::Type::Industry, rig});
	Check(!t.st.all.contains(landing) && !t.st.all.contains(p1) && t.chart->Depth(best.site.Middle()) > 5, "gone with its landing");
	for (int i = 0; i < 4000; i++) t.Step();
	Check(t.st.Healthy() && Ships(0).Restore(t.sh.Save(), t.chart), "all goes on: " + t.Status(ids[0]));
}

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
	constexpr uint64_t EXPECTED = 0x9f0b36a319612cc6;
	Check(one == EXPECTED, "the same as on every other computer");
}

int main(int argc, char **argv)
{
	struct Part { const char *name; void (*run)(); } parts[] = {{"chart", TestChart}, {"seas", TestSeas}, {"ways", TestWays}, {"docks", TestDocks}, {"sail", TestSail}, {"wait", TestWait}, {"keeper", TestKeeper}, {"harbour", TestHarbour}, {"meet", TestMeet}, {"earn", TestEarn}, {"change", TestChange}, {"rig", TestRig}, {"canal", TestCanal}, {"same", TestSame}};
	for (const Part &p : parts) if (argc < 2 || !std::strcmp(argv[1], p.name)) p.run();
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
