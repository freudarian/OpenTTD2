// Riverfold: checks of stations, with simple vehicles that exist only here.
// rv_station PART runs one part. The parts are in main().
#include "rv/harbour.h"
#include "rv/station.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <set>
#include <thread>
#include <utility>

using namespace rv;
static int failures = 0;
static void Check(bool ok, const std::string &what, double value = 0) { std::printf("%s  %s (%.4g)\n", ok ? "ok  " : "FAIL", what.c_str(), value); failures += !ok; }
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void Threads(int count, const std::function<void(int)> &work)
{
	std::atomic<int> next = 0;
	std::vector<std::thread> pool;
	for (int t = 0; t < 4; t++) pool.emplace_back([&] { for (int i; (i = next++) < count;) work(i); });
	for (std::thread &t : pool) t.join();
}
static void Serial(int count, const std::function<void(int)> &work) { for (int i = 0; i < count; i++) work(i); }
static constexpr int YEAR = 365 * tune::DAY_TICKS;
static const World &Region() { static const World w(20261226, Serial); return w; }
static Settings Quiet() { Settings s; s[Setting::Production] = PRODUCTION_FROZEN; s[Setting::Subsidies] = 0; s[Setting::Industries] = 0; s[Setting::Recessions] = 0; return s; }

/** A world with stations. The land is that of the first region. */
struct Test : Outside {
	NetworkPtr net = std::make_shared<const Network>();
	std::vector<House> houses;
	std::vector<TownSpot> towns;
	Economy e;
	Stations st;
	uint32_t next_line = 1;

	explicit Test(uint64_t seed = 7) : e(seed, Quiet(), Area{}), st(seed + 1) { e.Do(1, StartCompany{}, *this); e.Do(2, StartCompany{}, *this); }
	Place Here() const override { return {&Region().land, *net, houses, towns}; }
	void Claims(const Party &p, Cargo c, std::vector<Claim> &out) const override { st.Claims(p, c, out); }
	void Arrive(uint32_t s, Packet p) override { st.Arrive(s, std::move(p), e); }
	StationPlan Plan(const StationDraft &d, uint8_t company = 1) const { return PlanStation(Here(), st.Plan(), company, d, e.area); }
	StationPlan Build(const StationDraft &d, uint8_t company = 1) { StationPlan p = Plan(d, company); Put(p); return p; }
	void Put(const StationPlan &p) { if (!p.ok) return; if (p.after) net = p.after; st.SetLayout(p.layout, e, Here(), p.style); }

	/** A station without a track, for tests that don't look at the ground. */
	uint32_t Add(double x, double y, StopKind kind = StopKind::Rail, double length = 200, uint8_t company = 1)
	{
		auto l = std::make_shared<Layout>(*st.Plan());
		Berth b;
		b.id = l->next++; b.station = l->next_station++; b.kind = kind; b.edge = 0; b.to = length; b.line = {{x - length / 2, y}, {x + length / 2, y}};
		l->berths[b.id] = b; l->owners[b.station] = company;
		st.SetLayout(l, e, Here());
		return b.station;
	}
	uint32_t BerthOf(uint32_t station) const { for (auto &[id, b] : st.Plan()->berths) if (b.station == station) return id; return 0; }
	void Town(const std::string &name, double x, double y, int count)
	{
		int32_t people = 0;
		for (int i = 0; i < count; i++) { House h{{x + (i % 20 - 10) * 18.0, y + (i / 20 - count / 40) * 18.0, 5}, 0, 1, uint8_t(i % 4)}; houses.push_back(h); people += LifeOf(h).people; }
		towns.push_back({uint32_t(towns.size() + 1), name, {x, y}, 260, people});
	}
	uint32_t Add(Works kind, double x, double y) { return e.Insert(kind, int32_t(x * 1000), int32_t(y * 1000)); }
};

/** A vehicle that goes straight from stop to stop. */
struct TestCar {
	Caller c;
	std::vector<Hold> holds;
	std::vector<uint32_t> stops;
	std::vector<std::pair<Loading, Unloading>> orders;
	int at = 0;
	int32_t length = 1400;
	int64_t wait = 0;
	int64_t earned = 0, total = 0;
	int visits = 0;
	int64_t longest = 0;
	bool stopped = false;

	TestCar(uint32_t id, uint32_t line, std::vector<uint32_t> s, Cargo kind, int32_t room, int wagons, int kmh = 60) : stops(std::move(s))
	{
		c.vehicle = id; c.company = 1; c.line = line; c.kmh = kmh;
		for (int i = 0; i < wagons; i++) { Hold h; h.kind = kind; h.room = room; h.from = 200 * i; h.to = 200 * i + 200; holds.push_back(h); }
		length = 200 * wagons;
		orders.assign(stops.size(), {Loading::Available, Unloading::Accepted});
	}
	void Step(Test &t)
	{
		if (wait > 0) { wait--; return; }
		if (stopped) return;
		if (c.phase == Caller::Phase::Away) {
			c.stop = at; c.load = orders[at].first; c.unload = orders[at].second;
			t.st.Begin(c, t.BerthOf(stops[at]), length, holds, t.e);
			visits++;
		}
		if (!t.st.Handle(c, holds, t.e)) return;
		longest = std::max(longest, t.e.clock.tick - c.since);
		earned += c.earned; total += c.total;
		auto a = t.st.all.find(stops[at]);
		t.st.Leave(c, holds, t.e);
		at = (at + 1) % int(stops.size());
		auto b = t.st.all.find(stops[at]);
		wait = a != t.st.all.end() && b != t.st.all.end() ? 200 + int64_t(Metres(a->second.x, a->second.y, b->second.x, b->second.y)) * 72 / c.kmh : 500;
	}
	int32_t Aboard() const { int32_t n = 0; for (const Hold &h : holds) n += h.load.Amount(); return n; }
};
static void Run(Test &t, std::vector<TestCar> &cars, int64_t ticks)
{
	for (int64_t i = 0; i < ticks; i++) { t.e.Step(t); t.st.Step(t.e, t.Here()); for (TestCar &c : cars) c.Step(t); }
}
static bool Balanced(const Test &t, const std::vector<TestCar> &cars)
{
	for (int c = 0; c < CARGOS; c++) {
		int64_t n = 0;
		for (auto &[id, i] : t.e.industries) if (int s = SlotsOf(i.kind).Out(Cargo(c)); s >= 0) n += i.out[s];
		for (auto &[id, s] : t.st.all) n += s.waiting.Amount(Cargo(c));
		for (const TestCar &v : cars) for (const Hold &h : v.holds) n += h.load.Amount(Cargo(c));
		if (t.e.made[c] != n + t.e.delivered[c] + t.e.lost[c]) return false;
	}
	return true;
}

static int32_t Mm(double m) { return int32_t(std::lround(m * 1000)); }
static StationDraft Line(Vec2 a, Vec2 b, int tracks) { StationDraft d; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y); d.tracks = uint8_t(tracks); return d; }

/** Everything that must be true for a plan that can be built. */
static bool Sound(const Test &t, const StationPlan &p, std::string &why)
{
	auto bad = [&](const char *s) { why = s; return false; };
	for (auto &[id, s] : p.layout->slabs) {
		if (s.station != p.station) continue;
		const Network &net = p.after ? *p.after : *t.net;
		if (s.Length() < 19 || s.Length() > 480) return bad("length");
		for (uint32_t side : {s.left, s.right}) {
			if (!side) continue;
			const Berth &b = p.layout->berths.at(side);
			const Edge &e = *net.GetEdge(b.edge);
			if (e.path.Part(b.from, b.to).SmallestRadius() < 299.9) return bad("tight bend");
			for (double at = b.from; at <= b.to; at += 7) {
				if (std::abs(e.Z(at) + RAIL_TOP + PLATFORM_TOP - s.z) > 0.005) return bad("not level");
				/* The middle of the platform lies at the right distance from the track. */
				double d = 1e9;
				for (size_t i = 0; i + 1 < s.line.size(); i++) { Vec2 w = s.line[i + 1] - s.line[i], o = e.path.At(at) - s.line[i]; d = std::min(d, (o - w * Clamp01(o.Dot(w) / w.Dot(w))).Length()); }
				if (std::abs(d - s.width / 2 - PlatformEdge(300)) > 0.02 && at > b.from + 2 && at < b.to - 2) return bad("gap");
			}
		}
		for (const House &h : t.houses) if ((s.line[0] - h.p.XY()).Length() < 500) for (double at = 0; at <= s.Length(); at += 4) if ((s.At(at).XY() - h.p.XY()).Length() < s.width / 2 + 4) return bad("house");
	}
	return p.cost > 0 && !p.area.empty();
}

static void TestPlatforms()
{
	Test t;
	t.net = Region().Net(); t.houses = *Region().Houses();
	t.towns.push_back({1, "Riverbend", Region().town, 470, 1800});
	Random r{3};
	std::map<std::string, int> problems;
	double spent = 0;
	int good = 0, steep = 0, sloping = 0, all = 0, halls = 0, across = 0, even = 0;
	bool sound = true;
	std::string why;
	StationPlan sloped;
	StationDraft sloped_draft;
	for (int i = 0; i < 6000; i++) {
		double x = r.Below(24000) - 12000.0;
		double y = r.Below(24000) - 12000.0;
		double turn = r.Below(1000) / 1000.0 * 2 * PI;
		double length = 40 + r.Below(360);
		int tracks = 1 + r.Below(6);
		StationDraft d = Line({x, y}, Vec2{x, y} + Vec2{Cos(turn), Sin(turn)} * length, tracks);
		if (r.Below(2)) { d.has_dir = true; double bend = (r.Below(1000) / 1000.0 - 0.5) * 0.7; Vec2 q = Vec2{x, y} + Vec2{Cos(turn + bend), Sin(turn + bend)} * 100; d.dx = Mm(q.x); d.dy = Mm(q.y); }
		d.other_side = r.Below(2);
		double begin = Now();
		StationPlan p = t.Plan(d);
		spent += Now() - begin;
		all++;
		if (!p.ok) { std::string s = p.problem; for (char &c : s) if (c >= '0' && c <= '9') c = '#'; problems[s]++; steep += p.slope > 0.031; continue; }
		good++;
		if (p.slope > 0.025) { sloping++; if (tracks == 3) { sloped = p; sloped_draft = d; } }
		if (p.slope > 0.0307) sound = false;
		if (!Sound(t, p, why)) sound = false;
		for (auto &[id, s] : p.layout->slabs) if (s.hall >= 0) {
			halls++;
			if (!s.hall_way) continue;
			/* Beyond a track, and clear of all of them. */
			across++;
			const Vec2 front = s.HallFront(), h = s.HallAt().XY();
			if (tracks % 2 || (h - s.At(s.hall).XY()).Dot(front) < 0) { sound = false; why = "the place of a building beyond a track"; }
			for (uint32_t e : p.fresh) for (Vec2 q : p.after->GetEdge(e)->line) {
				const Vec2 to = q - h;
				if (std::max(std::abs(to.Dot(front)) - HALL_DEPTH / 2, std::abs(to.Cross(front)) - HALL_WIDTH / 2) < 4.5 || (q - s.HallStairsAt()).Length() < 5) { sound = false; why = "a track too close to the building"; }
			}
		}
		if (tracks % 2 == 0) even++;
		if (int(p.fresh.size()) != tracks || int(p.layout->berths.size()) != tracks || int(p.layout->slabs.size()) != (tracks + 1) / 2) { sound = false; why = "number of tracks"; }
	}
	std::printf("      one plan takes %.2f ms\n", spent / all);
	for (auto &[s, n] : problems) std::printf("      %4d %s\n", n, s.c_str());
	Check(sound, "each platform is level, at the right distance from its track, and in bends of 300 m or more: " + why);
	Check(good > 500, "a good part of random places can have a station", double(good) / all);
	Check(sloping > 20 && steep > 100, "slopes up to 3% are levelled, steeper ones are refused", sloping);
	Check(halls > 100, "stations with a free side get a building", halls);
	Check(across > even / 2, "and those with tracks on all sides get one beyond the outer track", double(across) / even);

	/* One at an odd angle on a slope, then the land follows. */
	StationPlan p = t.Build(sloped_draft);
	Check(p.ok && p.cost == sloped.cost && p.fresh_station, "the price was known before building", p.cost / 100.0);
	auto land = std::make_unique<Terrain>(20261226);
	std::vector<LandChange> log;
	std::vector<Corridor> lines = p.pads;
	for (uint32_t id : p.fresh) lines.push_back(CorridorOf(*t.net->GetEdge(id)));
	land->Shape(lines, Serial, log);
	double worst = 0;
	for (auto &[id, s] : t.st.Plan()->slabs) for (double at = 1; at < s.Length() - 1; at += 5) worst = std::max(worst, std::abs(land->Height(s.At(at).x, s.At(at).y) - (s.z - 1.46)));
	Check(worst < 0.35, "the ground under it becomes level", worst);
	const Station &s = t.st.all.begin()->second;
	std::printf("      %s: %d platforms of %.0f m for %d wagons on a slope of %.1f%%, cost %s\n", s.name.c_str(), int(p.layout->berths.size()), p.length, p.wagons, p.slope * 100, MoneyText(p.cost).c_str());

	/* The same place again, and by a rival. */
	Check(!t.Plan(sloped_draft).ok && !t.Plan(sloped_draft, 2).ok, "nothing can be built through a platform: " + t.Plan(sloped_draft).problem);
	Slab side = t.st.Plan()->slabs.rbegin()->second;
	Check(OnPlatform(*t.st.Plan(), side.At(10).XY(), 0) && !OnPlatform(*t.st.Plan(), side.At(10).XY() + side.Direction(10).Left() * 300, 0), "the world can ask where platforms are");

	/* Remove one after the other. */
	uint32_t station = s.id;
	Check(!PlanRemoval(t.st.Plan(), 2, side.At(20).XY()).ok, "a rival cannot remove it");
	StationPlan gone = PlanRemoval(t.st.Plan(), 1, side.At(20).XY());
	t.Put(gone);
	Check(gone.ok && t.st.all.contains(station) && t.st.Parts(1) == 2, "one platform goes, the station stays", t.st.Parts(1));
	Slab last = t.st.Plan()->slabs.begin()->second;
	t.Put(PlanRemoval(t.st.Plan(), 1, last.At(20).XY()));
	Check(t.st.all.empty() && t.st.Plan()->slabs.empty() && t.net->GetEdge(p.fresh[0]), "after the last one the station is gone, and its tracks are still there");
}

static void TestBeside()
{
	Test t;
	t.towns.push_back({1, "Riverbend", Region().town, 470, 1800});
	/* A long track that follows the land. */
	Random r{11};
	int built = 0, levelled = 0, refused = 0, second = 0;
	bool sound = true, steep = false, ends = true;
	std::string why;
	for (int i = 0; i < 400; i++) {
		double x = r.Below(20000) - 10000.0;
		double y = r.Below(20000) - 10000.0;
		double turn = r.Below(1000) / 1000.0 * 2 * PI;
		Draft d;
		d.kind = Kind::Track; d.ax = Mm(x); d.ay = Mm(y); d.bx = Mm(x + Cos(turn) * 1100); d.by = Mm(y + Sin(turn) * 1100);
		t.net = std::make_shared<const Network>();
		t.st = Stations(5);
		Plan track = MakePlan(Region().land, *t.net, t.houses, d);
		if (!track.ok) continue;
		t.net = track.after;
		const EdgePtr before = t.net->edges[track.fresh[0]];
		double at = 300 + r.Below(300);
		double length = 60 + r.Below(200);
		StationDraft s = Line(before->path.At(at), before->path.At(at + length), 1);
		s.along = true; s.other_side = r.Below(2);
		StationPlan p = t.Build(s);
		if (!p.ok) { refused++; continue; }
		built++;
		const EdgePtr now = t.net->edges[before->id];
		levelled += p.after != nullptr;
		if (!Sound(t, p, why)) sound = false;
		for (size_t k = 0; k + 1 < now->z.size(); k++) steep |= std::abs(now->z[k + 1] - now->z[k]) / now->Spacing() > 0.0292;
		ends &= now->z.front() == t.net->GetNode(now->a)->p.z && now->z.back() == t.net->GetNode(now->b)->p.z; // A loose end may come along.
		/* The other side of the same track. */
		s.other_side = !s.other_side;
		StationPlan q = t.Build(s);
		if (q.ok) { second++; sound &= t.st.Parts(1) == 1 && t.st.Plan()->slabs.size() == 2 && q.station == p.station; }
		/* A switch inside the platform is refused, one outside moves the numbers. */
		auto after = std::make_shared<Network>(*t.net);
		std::map<uint32_t, std::vector<uint32_t>> split;
		std::vector<uint32_t> nodes;
		after->Split(before->id, {at + length / 2}, nodes, split[before->id]);
		sound &= FollowSplit(t.st.Plan(), *t.net, *after, split) == nullptr;
		after = std::make_shared<Network>(*t.net); split.clear(); nodes.clear();
		after->Split(before->id, {at - 60, at + length + 50}, nodes, split[before->id]);
		LayoutPtr moved = FollowSplit(t.st.Plan(), *t.net, *after, split);
		const Berth &b = moved->berths.begin()->second;
		sound &= b.edge == split[before->id][1] && std::abs(b.from - 60) < 0.7 && HoldsStop(*moved, b.edge) && !HoldsStop(*moved, before->id);
	}
	Check(sound, "platforms beside a track, and switches after them: " + why);
	Check(built > 40 && levelled > 20, "tracks become level beside a platform", built);
	Check(!steep && ends, "the track before and after it stays gentle, and its ends lie at their nodes");
	Check(second > 10, "a second platform on the other side shares the track", second);
	std::printf("      refused %d\n", refused);

	/* A new part continues from the end of a track. */
	StationPlan p;
	int tries = 0;
	for (int i = 0; i < 300 && !p.ok; i++) {
		tries++;
		double x = r.Below(20000) - 10000.0;
		double y = r.Below(20000) - 10000.0;
		Draft d;
		d.kind = Kind::Track; d.ax = Mm(x); d.ay = Mm(y); d.bx = Mm(x + 300); d.by = Mm(y);
		t.net = std::make_shared<const Network>();
		t.st = Stations(5);
		Plan track = MakePlan(Region().land, *t.net, t.houses, d);
		if (!track.ok) continue;
		t.net = track.after;
		p = t.Build(Line({x + 302, y + 1}, {x + 520, y + 3}, 2));
	}
	Check(p.ok && t.net->GetNode(t.net->GetEdge(p.fresh[0])->a)->edges.size() == 2, "a station goes on from the end of a track", tries);
	/* Then the track goes on after the platform. */
	Draft d;
	const Edge &e = *t.net->GetEdge(p.fresh[1]);
	Vec2 end = e.path.At(e.Length()), way = e.path.Direction(e.Length());
	d.kind = Kind::Track; d.ax = Mm(end.x); d.ay = Mm(end.y); Vec2 far = end + way * 200; d.bx = Mm(far.x); d.by = Mm(far.y);
	Plan on = MakePlan(Region().land, *t.net, t.houses, d);
	Check(on.a.type == Snap::AtNode, "and the next track begins at the end of the platform: " + on.problem);
}

/** A new map with industries, woods and rivers. */
static void TestMap()
{
	World w(TheFirstGame(Threads), Threads);
	auto around = w.Around();
	Place place = w.Here();
	Vec2 half = w.land.Reach();
	Area area{-half.x, -half.y, half.x, half.y};
	auto layout = std::make_shared<const Layout>();
	Random r{12};
	int good = 0, trees = 0, blocked = 0, wet = 0;
	bool free = true, dry = true;
	double worst = 0;
	for (int i = 0; i < 1500; i++) {
		Vec2 m;
		if (i % 3) { m.x = r.Below(uint32_t(half.x * 2)) - half.x; m.y = r.Below(uint32_t(half.y * 2)) - half.y; }
		else { const auto &s = *around->sites; m = s[r.Below(uint32_t(s.size()))]->Middle(); m.x += r.Below(300) - 150.0; m.y += r.Below(300) - 150.0; }
		double turn = r.Below(6283) / 1000.0;
		StationDraft d = Line(m, m + Vec2{Cos(turn), Sin(turn)} * 160, 2);
		double begin = Now();
		StationPlan p = PlanStation(place, layout, 1, d, area, around.get());
		worst = std::max(worst, Now() - begin);
		blocked += p.problem.find("industry") != std::string::npos;
		wet += p.problem.find("water") != std::string::npos;
		if (!p.ok) continue;
		good++; trees += p.trees;
		for (auto &[id, s] : p.layout->slabs) for (double at = 0; at < s.Length(); at += 10) { Vec2 q = s.At(at).XY(); free &= !around->InTheWay({q.x, q.y, place.Height(q)}, 1); double h = place.Height(q); dry &= !place.Wet(q) && s.z > h - 8 && h > 0.5; }
	}
	Check(good > 100 && free && dry, "on a new map stations fit between industries and rivers", good);
	Check(blocked > 5 && wet > 5 && trees > 50, "industries and water are in the way, trees go", trees);
	std::printf("      slowest plan %.1f ms\n", worst);
}

/** A platform beside a track that the player drew in pieces, some of them backwards, alone or with a second track beside it. */
static void TestPieces()
{
	Test t;
	Random r{23};
	int tried = 0, built = 0, over = 0, joined = 0, turned = 0, twins = 0, followed = 0, near = 0, none = 0;
	bool sound = true, level = true, gentle = true, nodes = true, slabs = true, limit = true, same = true;
	double steepest = 0;
	std::string why, text;
	for (int i = 0; i < 500; i++) {
		double x = r.Below(20000) - 10000.0;
		double y = r.Below(20000) - 10000.0;
		double dir = r.Below(1000) / 1000.0 * 2 * PI;
		const double bend = i % 3 ? 0 : 1.0 / 600;
		t.net = std::make_shared<const Network>();
		t.st = Stations(5);
		Vec2 p{x, y};
		bool good = true;
		std::vector<uint32_t> ids;
		int back = 0;
		for (int k = 0; k < 6 && good; k++) {
			const double step = 120 + r.Below(200), end = dir + bend * step;
			const Vec2 q = bend == 0 ? p + Vec2{Cos(dir), Sin(dir)} * step : p + Vec2{(Sin(end) - Sin(dir)) / bend, (Cos(dir) - Cos(end)) / bend};
			Draft d;
			d.kind = Kind::Track; d.exact = true; d.has_dir = true;
			const Vec2 f = p + Vec2{Cos(dir), Sin(dir)} * 100;
			d.ax = Mm(p.x); d.ay = Mm(p.y); d.bx = Mm(q.x); d.by = Mm(q.y); d.dx = Mm(f.x); d.dy = Mm(f.y);
			Plan plan = MakePlan(Region().land, *t.net, t.houses, d);
			if (!(good = plan.ok)) break;
			uint32_t id = plan.fresh[0];
			if (r.Below(2)) {
				/* The same piece, drawn from the other end. */
				auto now = std::make_shared<Network>(*plan.after);
				const EdgePtr e = now->edges[id];
				std::vector<double> z(e->z.rbegin(), e->z.rend());
				std::vector<uint8_t> bed(e->bridge.rbegin(), e->bridge.rend());
				const uint32_t other = now->AddEdge(Kind::Track, e->b, e->a, e->path.Reversed(), z, bed, e->owner);
				auto same_kind = std::make_shared<Edge>(*now->edges[other]);
				same_kind->bridge_kind = e->bridge_kind;
				now->Replace(same_kind);
				now->RemoveEdge(id);
				id = other; back++;
				t.net = now;
			} else t.net = plan.after;
			ids.push_back(id);
			p = q; dir = end;
		}
		if (!good) continue;
		const bool twin = i % 4 == 1;
		if (twin) {
			Draft d;
			d.kind = Kind::Track; d.beside = Draft::Beside::Parallel;
			d.ax = Mm(x); d.ay = Mm(y); d.bx = Mm(p.x); d.by = Mm(p.y);
			Plan plan = MakePlan(Region().land, *t.net, t.houses, d);
			if (!plan.ok) continue;
			t.net = plan.after; twins++;
		}
		const NetworkPtr before = t.net;
		const EdgePtr e = before->edges[ids[1 + r.Below(4)]];
		const double at = r.Below(uint32_t(e->Length()));
		const double side = r.Below(2) ? 3 : -3;
		const Vec2 mouse = e->path.At(at) + e->path.Direction(at).Left() * (twin ? -3 : side);
		StationDraft s = StationAt(t.Here(), t.st.Plan(), 1, mouse, 100 + r.Below(150), {1, 0});
		tried++;
		StationPlan plan = t.Plan(s);
		limit &= s.along && plan.along;
		StationDraft drawn = s;
		drawn.along = false;
		same &= t.Plan(drawn).ok == plan.ok; // Drawn as a new station over the track.
		if (!plan.ok) {
			if (plan.problem.find("climbs") != std::string::npos) { text = plan.problem; limit &= plan.slope > 0 && plan.limit > 0.02; }
			const StationSpot spot = NearestStation(t.Here(), t.st.Plan(), 1, s, t.e.area);
			if (!spot.found) { none++; continue; }
			near++;
			plan = t.Plan(spot.draft);
			sound &= plan.ok && plan.cost == spot.plan.cost && std::abs(spot.moved) <= 1000;
			if (!plan.ok) continue;
		}
		built++; over += plan.slope > 0.02; joined += !plan.joined.empty(); steepest = std::max(steepest, plan.slope);
		for (auto &[n, j] : plan.joined) turned += j.turned;
		t.Put(plan);
		if (!Sound(t, plan, why)) sound = false;
		const Berth &b = t.st.Plan()->berths.begin()->second;
		const Edge &on = *t.net->GetEdge(b.edge);
		const Slab &slab = t.st.Plan()->slabs.begin()->second;
		for (double u = b.from; u <= b.to; u += 1) level &= std::abs(on.Z(u) + RAIL_TOP + 0.55 - slab.z) < 0.02 || std::abs(on.Z(u) - on.Z((b.from + b.to) / 2)) < 0.005;
		level &= std::abs(on.Z((b.from + b.to) / 2) - on.Z(b.from)) < 0.005;
		slabs &= (slab.At(slab.Length() / 2).XY() - mouse).Length() < 400 && (slab.left ? slab.left : slab.right) == b.id;
		/* The track lies on the side of the platform that it says. */
		const Vec2 m = slab.At(slab.Length() / 2).XY(), left = slab.Direction(slab.Length() / 2).Left();
		slabs &= ((on.path.At(NearestOf(on, m).s) - m).Dot(left) > 0) == (slab.left != 0);
		for (const EdgePtr &o : t.net->edges) if (o) {
			nodes &= o->z.front() == t.net->GetNode(o->a)->p.z && o->z.back() == t.net->GetNode(o->b)->p.z;
			for (size_t k = 0; k + 1 < o->z.size(); k++) gentle &= std::abs(o->z[k + 1] - o->z[k]) / o->Spacing() < 0.0305;
		}
		if (twin) for (uint32_t id : plan.fresh) if (const Edge *o = before->GetEdge(id)) followed += std::find(ids.begin(), ids.end(), id) == ids.end() && o->kind == Kind::Track;
	}
	/* Right behind a switch there is no room for a ramp. The refusal tells how much is missing, and another place is found. */
	int close = 0, helped = 0;
	for (int i = 0; i < 400 && close < 12; i++) {
		double x = r.Below(20000) - 10000.0;
		double y = r.Below(20000) - 10000.0;
		t.net = std::make_shared<const Network>();
		t.st = Stations(5);
		Draft d;
		d.kind = Kind::Track; d.ax = Mm(x); d.ay = Mm(y); d.bx = Mm(x + 1600); d.by = Mm(y);
		Plan plan = MakePlan(Region().land, *t.net, t.houses, d);
		if (!plan.ok) continue;
		t.net = plan.after;
		if (std::abs(t.net->GetEdge(plan.fresh[0])->Slope(700)) < 0.02) continue;
		d.ax = Mm(x + 700); d.bx = Mm(x + 900); d.by = Mm(y + 40);
		plan = MakePlan(Region().land, *t.net, t.houses, d);
		if (!plan.ok) continue;
		t.net = plan.after;
		const StationDraft s = StationAt(t.Here(), t.st.Plan(), 1, {x + 610, y - 4}, 160, {1, 0});
		const StationPlan no = t.Plan(s);
		if (no.ok || no.problem.find("climbs") == std::string::npos) continue;
		close++; text = no.problem;
		limit &= no.slope > 0.005 && no.limit > 0.02 && no.length > 159;
		const StationSpot spot = NearestStation(t.Here(), t.st.Plan(), 1, s, t.e.area);
		helped += spot.found && t.Plan(spot.draft).ok;
	}
	Check(close > 5 && helped > close / 2, "beside a switch on a slope the nearest other place is found", helped);
	std::printf("      %d tried, %d built, %d of them on more than 2%%, up to %.2f%%, %d joined, %d pieces the other way round, %d with a second track (%d pieces followed), %d a bit further on, %d nowhere\n      %s\n", tried, built, over, steepest * 100, joined, turned, twins, followed, near, none, text.c_str());
	Check(built > tried * 9 / 10 && over > 8, "beside a track in pieces", built);
	Check(joined > 40 && turned > 20, "pieces become one beside a platform", joined);
	Check(sound, "platform and track fit " + why);
	Check(level, "the track is level beside the platform");
	Check(slabs, "the platform is on the side that was asked for");
	Check(gentle && nodes, "with gentle ramps, and all pieces still meet");
	Check(followed > 5, "a second track follows", followed);
	Check(limit && same, "a station drawn over a track is a platform beside it, and a refusal has the slope and the limit");
}

static void TestStops()
{
	Test t;
	t.net = Region().Net(); t.houses = *Region().Houses();
	t.towns.push_back({1, "Riverbend", Region().town, 470, 1800});
	int built = 0, joined = 0;
	std::set<std::string> names;
	for (const EdgePtr &e : t.net->edges) {
		if (!e || e->kind != Kind::Road || e->Length() < 60) continue;
		Vec2 p = e->path.At(e->Length() / 2);
		StationDraft d = Line(p, p, 1);
		d.kind = built % 3 == 2 ? StopKind::Truck : StopKind::Bus;
		StationPlan plan = t.Build(d);
		if (!plan.ok) continue;
		built++; joined += !plan.fresh_station;
		if (built == 1) {
			Check(t.st.Parts(1) == 2 && plan.cost == 2 * tune::STOP_PRICE, "a stop has a place on both sides of the street");
			Check(!t.Plan(d).ok && !t.Plan(d, 2).ok, "not twice at one place");
			Check(!PlanRemoval(t.st.Plan(), 2, p).ok && PlanRemoval(t.st.Plan(), 1, p).ok, "only the owner can remove it");
		}
	}
	for (auto &[id, s] : t.st.all) { names.insert(s.name); if (names.size() < 9) std::printf("      %s\n", s.name.c_str()); }
	Check(built >= 5 && names.size() == t.st.all.size(), "each station has its own name", double(names.size()));
	const uint32_t first = t.st.all.begin()->first;
	const Station &s = t.st.all.at(first);
	Check(!s.name.empty() && s.homes > 0 && s.pull > 0 && (s.accepts >> int(Cargo::People) & 1), "a stop in the town has people around it", s.homes);
	Check(!t.st.Do(2, NameStation{first, "Mine"}, t.e).ok && t.st.Do(1, NameStation{first, " Clock Tower "}, t.e).ok && s.name == "Clock Tower", "the owner can give it another name");
	Check(t.st.all.size() < 2 || !t.st.Do(1, NameStation{t.st.all.rbegin()->first, "Clock Tower"}, t.e).ok, "but not a name that exists");
	int32_t x = s.x;
	Check(t.st.Do(1, MoveLabel{first, s.x + 50000, s.y}, t.e).ok && s.x == x && s.label_x == x + 50000, "moving the label does not change distances");

	/* Joining. */
	Test j;
	j.net = t.net; j.towns = t.towns;
	EdgePtr road;
	for (const EdgePtr &e : j.net->edges) if (e && e->kind == Kind::Road && (!road || e->Length() > road->Length())) road = e;
	/* A new road over hills climbs 7.7% nearly everywhere, and a line needs its stops there too. */
	for (const double slope : {0.077, 0.09}) {
		Test h;
		h.towns = t.towns;
		auto edge = std::make_shared<Edge>(*road);
		for (size_t k = 0; k < edge->z.size(); k++) edge->z[k] = double(k) * edge->Spacing() * slope;
		auto net = std::make_shared<Network>(*t.net);
		for (size_t k = 0; k < net->edges.size(); k++) if (net->edges[k] && net->edges[k]->id == road->id) net->edges.Change(k) = edge;
		h.net = net;
		const Vec2 p = road->path.At(road->Length() / 2);
		StationDraft d = Line(p, p, 1);
		d.kind = StopKind::Truck;
		const StationPlan plan = h.Plan(d);
		Check(plan.ok == (slope < 0.08), "a stop fits on a road of 7.7%, not on one of 9% " + plan.problem, slope);
	}
	auto at = [&](double s2, uint32_t join) { Vec2 p = road->path.At(s2); StationDraft d = Line(p, p, 1); d.kind = StopKind::Bus; d.join = join; return d; };
	StationPlan a = j.Build(at(road->cut_a + 25, JOIN_NEAREST)), b = j.Build(at(road->cut_a + 65, JOIN_NEAREST));
	Check(a.ok && b.ok && !b.fresh_station && b.station == a.station, "a stop close to my station joins it: " + a.problem + b.problem, road->Length());
	StationPlan apart = j.Plan(at(road->cut_a + 105, JOIN_NONE)), rival = j.Plan(at(road->cut_a + 105, JOIN_NEAREST), 2), wrong = j.Plan(at(road->cut_a + 105, a.station), 2);
	Check(apart.ok && apart.fresh_station && rival.ok && rival.fresh_station && !wrong.ok, "or stays apart, and a rival gets a station of its own: " + wrong.problem);
	Test w;
	uint32_t one = w.Add(0, 0);
	StationDraft far = Line({4000, -4000}, {4100, -4000}, 1);
	far.join = one;
	StationPlan no = w.Plan(far);
	Check(!no.ok, "a station cannot become endless: " + no.problem);
	std::printf("      joined %d of %d\n", joined, built);
}

static void TestReach()
{
	Test t;
	uint32_t mine = t.Add(Works::CoalMine, 0, 0), power = t.Add(Works::PowerStation, 6000, 0);
	t.Town("Oakford", 3000, 3000, 200);
	double half = SpecOf(Works::CoalMine).half_depth;
	uint32_t near = t.Add(0, half + 400), far = t.Add(0, -half - 440), truck = t.Add(300, half + 300, StopKind::Truck), town = t.Add(3000, 3000), bus = t.Add(3000, 3200, StopKind::Bus, 14);
	auto has = [&](uint32_t s, uint32_t i) { auto &l = t.st.all.at(s).industries; return std::find(l.begin(), l.end(), i) != l.end(); };
	Check(has(near, mine) && !has(far, mine) && !has(truck, mine) && !has(near, power), "an industry is served when a part of its site is in reach");
	auto takes = [&](uint32_t s, Cargo c) { return (t.st.all.at(s).accepts >> int(c) & 1) != 0; };
	Check(takes(town, Cargo::People) && takes(town, Cargo::Goods) && !takes(town, Cargo::Coal) && takes(bus, Cargo::People) && !takes(bus, Cargo::Goods), "a town takes people and goods, but goods not at a bus stop");
	Check(t.st.all.at(town).homes > t.st.all.at(bus).homes, "a station reaches more homes than a bus stop", t.st.all.at(town).homes);
	bool same = true;
	for (uint32_t s : {near, far, truck, town, bus}) {
		const Catchment c = WhoIsServed(*t.st.Plan(), s, t.Here(), t.e);
		same &= c.takes == t.st.all.at(s).accepts && c.industries == t.st.all.at(s).industries;
	}
	const Catchment coal = WhoIsServed(*t.st.Plan(), near, t.Here(), t.e), homes = WhoIsServed(*t.st.Plan(), town, t.Here(), t.e);
	Check(same && (coal.brings >> int(Cargo::Coal) & 1) && !(homes.brings >> int(Cargo::Coal) & 1) && (homes.brings >> int(Cargo::Mail) & 1) && homes.people > 0, "who a station reaches is known before the first vehicle", homes.people);
	/* Only for its own industry. */
	Check(!t.st.Do(1, ServeOnly{town, mine}, t.e).ok && t.st.Do(1, ServeOnly{near, mine}, t.e).ok, "a station can serve one industry only");
	/* Nothing comes before the first vehicle. */
	std::vector<TestCar> cars;
	Run(t, cars, 3000);
	Check(t.st.all.at(near).waiting.Amount() == 0 && t.st.all.at(town).waiting.Amount() == 0, "nothing waits before a vehicle has come");
	Check(t.st.all.at(near).name.find("Coal Mine") != std::string::npos, "a station at a mine is named after it: " + t.st.all.at(near).name);
	size_t news = t.e.news.size();
	cars.emplace_back(1, 0, std::vector<uint32_t>{near, far}, Cargo::Coal, 30, 6);
	Run(t, cars, 3000);
	int first = 0;
	for (const News &n : t.e.news) first += n.kind == NewsKind::FirstArrival;
	Check(t.e.news.size() > news && first == 2, "the first train is news, once in each station: " + t.e.news.back().text, first);
	Check(Balanced(t, cars), "nothing is lost");
}

static void TestRating()
{
	/* Two stations of two companies at one mine: three trains and one. */
	Test t;
	t.Add(Works::CoalMine, 0, 0);
	t.Add(Works::PowerStation, 5000, 0);
	uint32_t good = t.Add(0, 300), poor = t.Add(0, -300, StopKind::Rail, 200, 2), end = t.Add(5000, 300), end2 = t.Add(5000, -300, StopKind::Rail, 200, 2);
	std::vector<TestCar> cars;
	for (int i = 0; i < 3; i++) { cars.emplace_back(i + 1, 1, std::vector<uint32_t>{good, end}, Cargo::Coal, 25, 7); cars.back().wait = i * 2300; }
	cars.emplace_back(9, 2, std::vector<uint32_t>{poor, end2}, Cargo::Coal, 25, 7);
	cars.back().c.company = 2; cars.back().c.age = 12; cars.back().c.kmh = 40;
	Run(t, cars, 3 * YEAR);
	const auto g = t.st.all.at(good).rated.at(Cargo::Coal), p = t.st.all.at(poor).rated.at(Cargo::Coal); // Copies, because they disappear later.
	std::printf("      ratings %d and %d, in a month %d and %d\n", g.rating, p.rating, g.in_month, p.in_month);
	for (const Stations::Pull &r : t.st.ReasonsOf(t.st.all.at(good), Cargo::Coal, t.e.clock.tick)) std::printf("      %4d %s\n", r.points, r.name);
	Check(g.rating > 600 && g.rating < 800, "three trains on 5 km get a good rating", g.rating);
	Check(p.rating < g.rating - 60 && p.in_month > 0 && g.in_month > p.in_month, "the better service gets more, the other one not nothing", p.rating);
	Check(cars[0].earned > 0 && Balanced(t, cars), "it earns, and nothing is lost");

	/* Stop all trains, away from the station. */
	for (TestCar &c : cars) c.wait = INT64_MAX;
	std::vector<int32_t> pile, rating;
	for (int m = 0; m < 30; m++) { Run(t, cars, tune::MONTH_TICKS); pile.push_back(t.st.all.at(good).waiting.Amount()); auto r = t.st.all.at(good).rated.find(Cargo::Coal); rating.push_back(r == t.st.all.at(good).rated.end() ? 0 : r->second.rating); }
	int32_t most = 0; size_t when = 0;
	for (size_t i = 0; i < pile.size(); i++) if (pile[i] > most) { most = pile[i]; when = i; }
	std::printf("      pile:"); for (int32_t v : pile) std::printf(" %d", v);
	std::printf("\n      rating:"); for (int32_t v : rating) std::printf(" %d", v);
	std::printf("\n");
	Check(rating[0] > g.rating / 2 && rating[0] > 500, "one month without trains is no disaster", rating[0]);
	Check(rating[7] < 350 && when > 0 && when < 20 && pile[11] < most, "then the rating falls, and the pile grows and shrinks", double(when));
	Check(pile.back() == 0 && rating.back() == 0, "after a year without trains nothing is collected any more");
	Check(Balanced(t, cars), "nothing is lost");
	Check(t.st.Served(1, t.e.clock.tick) == 0 && t.st.Parts(1) == 2, "the company's stations are counted");

	/* Coal is patient, people are not. */
	Test b;
	uint32_t s = b.Add(0, 0);
	for (Cargo c : {Cargo::Coal, Cargo::People}) { b.st.all.at(s).rated[c].rating = 400; b.st.all.at(s).waiting.Add(b.e.Make(c, 1000, {})); }
	std::vector<TestCar> none;
	Run(b, none, 3 * tune::MONTH_TICKS);
	int32_t coal = b.st.all.at(s).waiting.Amount(Cargo::Coal), people = b.st.all.at(s).waiting.Amount(Cargo::People);
	Check(coal > 700 && people < 450, "coal waits more patiently than people", people);
}

/** Two villages near the water, 5 km apart, one large ferry or one train on the same way. */
static void TestFerry()
{
	bool larger = true;
	for (int size = 2; size <= DOCKS; size++) larger &= DockOf(size).reach > DockOf(size - 1).reach;
	Check(larger && DockOf(1).reach > ReachOf(StopKind::Rail) && DockOf(DOCKS).reach < 1.5 * ReachOf(StopKind::Rail), "every dock reaches a little further than a railway station, because half of what is around it is water", DockOf(1).reach);
	double earned[2];
	for (int sea = 0; sea < 2; sea++) {
		Test t(3);
		t.Town("Oakford", 0, 0, 24); t.Town("Millhaven", 5000, 0, 24);
		const uint32_t a = t.Add(0, sea ? 400 : 200, sea ? StopKind::Dock : StopKind::Rail), b = t.Add(5000, sea ? 400 : 200, sea ? StopKind::Dock : StopKind::Rail);
		std::vector<TestCar> cars;
		cars.emplace_back(100, 1, std::vector<uint32_t>{a, b}, Cargo::People, sea ? 380 : 50, sea ? 1 : 5, sea ? 52 : 80);
		cars[0].c.fleet = sea ? Fleet::Ships : Fleet::Trains;
		t.st.SetLine(1, 1, {a, b}, 1, sea ? 52 : 80);
		Run(t, cars, 10 * YEAR);
		earned[sea] = double(cars[0].total) / 1e6;
		std::printf("      %d people near the %s, %.0fK a year\n", t.st.all.at(a).homes, sea ? "dock" : "station", earned[sea]);
	}
	Check(earned[1] > 2 * 42 && earned[1] < earned[0], "a ferry between villages earns more than twice what it costs, and less than a train", earned[1]);
}

static void TestLoading()
{
	/* Twelve wagons at a platform for six, and at a long one. */
	int64_t took[2];
	for (int run = 0; run < 2; run++) {
		Test t;
		uint32_t a = t.Add(0, 0, StopKind::Rail, run ? 240 : 120), b = t.Add(4000, 0, StopKind::Rail, 240);
		t.st.all.at(a).rated[Cargo::Coal].rating = 990;
		t.st.all.at(a).waiting.Add(t.e.Make(Cargo::Coal, 400, {}));
		std::vector<TestCar> cars;
		cars.emplace_back(1, 0, std::vector<uint32_t>{a, b}, Cargo::Coal, 25, 12);
		std::string why;
		while (cars[0].at == 0) { Run(t, cars, 1); if (!cars[0].c.why.empty()) why = cars[0].c.why; }
		took[run] = cars[0].longest;
		Check(cars[0].Aboard() == 300 && t.st.FullOf(cars[0].holds) == 100, run ? "a long platform fills all wagons at once" : "a platform for six fills twelve wagons in parts: " + why, double(took[run]));
		Check(run == 1 || !why.empty(), "and it says why");
	}
	Check(took[0] > took[1] * 1.7, "the short platform takes longer", double(took[0]) / took[1]);
	/* A truck that is longer than its stop has one wagon, so there are no parts. */
	Test road;
	const uint32_t bay = road.Add(0, 0, StopKind::Truck, 14);
	Caller truck;
	truck.company = 1;
	std::vector<Hold> deck(1);
	deck[0].kind = Cargo::Coal; deck[0].room = 28; deck[0].to = 162;
	road.st.Begin(truck, road.st.Plan()->berths.begin()->first, 162, deck, road.e);
	Check(bay && truck.windows == 1 && truck.why.empty(), "a long truck is handled at once " + truck.why, truck.windows);

	/* Orders. */
	auto visit = [&](Loading load, int waiting) {
		Test t;
		uint32_t a = t.Add(0, 0), b = t.Add(4000, 0);
		t.st.all.at(a).rated[Cargo::Coal].rating = 990;
		if (waiting) t.st.all.at(a).waiting.Add(t.e.Make(Cargo::Coal, waiting, {}));
		std::vector<TestCar> cars;
		cars.emplace_back(1, 0, std::vector<uint32_t>{a, b}, Cargo::Coal, 20, 2);
		Hold mail; mail.kind = Cargo::Mail; mail.room = 10; cars[0].holds.push_back(mail);
		cars[0].orders[0].first = load;
		Run(t, cars, 400);
		return std::pair<bool, int>{cars[0].at == 1, cars[0].Aboard()};
	};
	Check(visit(Loading::Available, 10) == std::pair<bool, int>{true, 10}, "without orders it takes what is there and leaves");
	Check(visit(Loading::Nothing, 100) == std::pair<bool, int>{true, 0}, "load nothing");
	Check(!visit(Loading::FullAny, 30).first && visit(Loading::FullAny, 60).first, "full with any kind");
	Check(!visit(Loading::FullAll, 60).first, "full with all kinds waits for the mail too");

	/* The first one is filled first. */
	Test q;
	uint32_t a = q.Add(0, 0), b = q.Add(4000, 0);
	q.st.all.at(a).rated[Cargo::Coal].rating = 990;
	std::vector<TestCar> cars;
	for (int i = 0; i < 2; i++) { cars.emplace_back(i + 1, 0, std::vector<uint32_t>{a, b}, Cargo::Coal, 50, 2); cars[i].orders[0].first = Loading::FullAll; cars[i].wait = i ? 0 : 30; }
	Run(q, cars, 60);
	q.st.all.at(a).waiting.Add(q.e.Make(Cargo::Coal, 60, {}));
	Run(q, cars, 200);
	Check(cars[1].Aboard() == 60 && cars[0].Aboard() == 0, "the one that came first is filled first", cars[1].Aboard());
	q.st.all.at(a).waiting.Add(q.e.Make(Cargo::Coal, 60, {}));
	Run(q, cars, 200);
	Check(cars[1].at == 1 && cars[0].Aboard() > 0 && Balanced(q, cars), "then the next one", cars[0].Aboard());

	/* A truck brings coal to the railway: one trip, and all shares together are the payment. */
	Test f;
	f.Add(Works::PowerStation, 9000, 0);
	uint32_t pit = f.Add(0, 0, StopKind::Truck, 14), yard = f.Add(2000, 0), plant = f.Add(9000, 300);
	f.st.all.at(pit).rated[Cargo::Coal].rating = 990;
	Packet coal = f.e.Make(Cargo::Coal, 90, {});
	coal.station = pit; coal.x = f.st.all.at(pit).x; coal.y = f.st.all.at(pit).y;
	f.st.all.at(pit).waiting.Add(coal);
	std::vector<TestCar> chain;
	chain.emplace_back(1, 5, std::vector<uint32_t>{pit, yard}, Cargo::Coal, 30, 1);
	chain[0].orders[1] = {Loading::Nothing, Unloading::Transfer};
	chain.emplace_back(2, 6, std::vector<uint32_t>{yard, plant}, Cargo::Coal, 30, 3);
	int64_t of_stations = 0, last = 0; // At New Year each station begins again.
	for (int i = 0; i < 60000; i++) {
		for (auto &[id, s] : f.st.all) for (auto &[k, rate] : s.rated) rate.rating = 1000;
		Run(f, chain, 1);
		int64_t now = 0;
		for (auto &[id, s] : f.st.all) now += s.earned;
		if (now < last) of_stations += last;
		last = now;
	}
	of_stations += last;
	int64_t paid = 0;
	for (const rv::Year &y : f.e.companies.at(1).years) paid += y.rows[int(Row::EarnTrains)];
	int32_t arrived = int32_t(f.e.delivered[int(Cargo::Coal)]);
	Check(arrived > 60 && Balanced(f, chain), "a truck feeds a train", arrived);
	std::printf("      shown %lld and %lld, paid %lld, lost %lld\n", (long long)chain[0].earned, (long long)chain[1].earned, (long long)paid, (long long)f.e.lost[2]);
	Check(chain[0].earned > 0 && chain[0].earned + chain[1].earned == paid, "truck and train together show exactly what the company got", paid / 100.0);
	Check(of_stations == paid, "and the stations together too", of_stations / 100.0);

	/* Choosing a platform. */
	auto l = std::make_shared<Layout>(*f.st.Plan());
	for (double length : {240.0, 240.0, 100.0}) { Berth x; x.id = l->next++; x.station = yard; x.to = length; x.line = {{0, 0}, {length, 0}}; l->berths[x.id] = x; }
	f.st.SetLayout(l, f.e, f.Here());
	uint32_t n = l->next;
	Check(f.st.ChooseBerth({{n - 3, 100, true, false}, {n - 2, 300, false, false}, {n - 1, 50, false, false}}, 200) == n - 2, "a free platform that is long enough is the best");
	Check(f.st.ChooseBerth({{n - 3, 100, false, true}, {n - 2, 120, false, false}}, 200) == n - 2 && f.st.ChooseBerth({}, 200) == 0, "and one where the train need not turn");
	Check(Stations::StopAt(300, 100, 0) == 100 && Stations::StopAt(300, 100, 1) == 200 && Stations::StopAt(300, 100, 2) == 300 && Stations::StopAt(80, 100, 0) == 80, "a short train stops near, in the middle or far");
	/* A station that disappears under a train. */
	f.st.SetLayout(std::make_shared<const Layout>(), f.e, f.Here());
	Run(f, chain, 3000);
	Check(f.st.all.empty() && Balanced(f, chain), "vehicles skip a station that no longer exists: " + chain[1].c.why);
}

/** Three towns in a row, one line from A to B and one from B to C. */
struct Three : Test {
	uint32_t a, b, c;
	std::vector<TestCar> cars;
	explicit Three(bool third) : Test(21)
	{
		Town("Oakford", 0, 0, 260); Town("Millhaven", 5000, 0, 260); Town("Larkfield", 9000, 2500, 260);
		a = Add(0, 0); b = Add(5000, 0); c = Add(9000, 2500);
		for (int i = 0; i < 2; i++) { cars.emplace_back(i + 1, 1, std::vector<uint32_t>{a, b}, Cargo::People, 40, 4, 80); cars.back().wait = i * 3000; }
		st.SetLine(1, 1, {a, b}, 2, 80);
		if (third) Third();
	}
	void Third()
	{
		for (int i = 0; i < 2; i++) { cars.emplace_back(i + 11, 2, std::vector<uint32_t>{b, c}, Cargo::People, 40, 4, 80); cars.back().wait = i * 3000; }
		st.SetLine(2, 1, {b, c}, 2, 80);
	}
	/** People between two stations: on the platforms and in the trains. */
	int32_t Going(uint32_t from, uint32_t to) const
	{
		int32_t n = 0;
		auto count = [&](const Load &l) { for (const Packet &p : l.packets) if (p.station == from && p.goal == to) n += p.amount; };
		for (auto &[id, s] : st.all) count(s.waiting);
		for (const TestCar &v : cars) for (const Hold &h : v.holds) count(h.load);
		return n;
	}
};

/** Two companies that share a station: people change between them, and each has its own part. */
static void TestShare()
{
	Test t(21);
	t.Town("West", -8000, 0, 150); t.Town("Middle", 0, 0, 150); t.Town("East", 8000, 0, 150);
	const uint32_t west = t.Add(-8000, 60), middle = t.Add(0, 60), east = t.Add(8000, 60, StopKind::Rail, 200, 2);
	std::vector<TestCar> cars;
	for (int i = 0; i < 2; i++) {
		cars.emplace_back(1 + i, 1, std::vector<uint32_t>{west, middle}, Cargo::People, 60, 3); cars.back().wait = 400 * i;
		cars.emplace_back(11 + i, 2, std::vector<uint32_t>{middle, east}, Cargo::People, 60, 3); cars.back().c.company = 2; cars.back().wait = 400 * i;
	}
	auto lines = [&] { t.st.SetLine(1, 1, {west, middle}, 2, 60); t.st.SetLine(2, 2, {middle, east}, 2, 60); };
	lines();
	Run(t, cars, tune::MONTH_TICKS);
	Check(!t.st.MayStop(middle, 2) && !t.st.PartFor(middle, 2) && t.st.WayFrom(west, east) < 0 && t.st.lines.at(2).stops[0] == 0, "a station of another company is closed: " + cars[1].c.why);
	Check(!t.st.Do(1, ShareStations{1}, t.e).ok && !t.st.Do(1, ShareStations{9}, t.e).ok, "only with another company that exists");
	const LayoutPtr before = t.st.Plan();
	Check(t.st.Do(1, ShareStations{2}, t.e).ok && t.st.MayStop(middle, 2) && !t.st.MayStop(east, 1) && t.st.Plan() != before, "one lets the other in, and vehicles look again");
	lines();
	Run(t, cars, 12 * tune::MONTH_TICKS);
	const uint32_t part = t.st.PartFor(middle, 2);
	Check(part > PART_STEP && t.st.all.at(part).company == 2 && t.st.all.at(part).name == t.st.all.at(middle).name && t.st.Healthy(), "the guest has a part of its own", part);
	Check(t.st.WayFrom(west, east) > 0 && t.st.WayFrom(east, west) > 0 && t.st.WayFrom(middle, east) < 0 && t.st.WayOn(middle, east, Cargo::People) > 0, "there is a way with both of them", double(t.st.WayFrom(west, east)));
	int goes = 0, shares = 0;
	for (int i = 0; i < 60; i++) {
		Run(t, cars, 500);
		for (const Packet &p : t.st.all.at(part).waiting.packets) { goes += !p.credits.empty(); for (const Credit &c : p.credits) shares += c.company == 1; }
	}
	Check(goes > 0 && shares > 0, "people from the west wait for the vehicles of the guest, and both are paid", goes);
	Check(t.st.all.at(part).homes > 0 && t.st.all.at(middle).homes > 0 && std::abs(t.st.all.at(part).homes + t.st.all.at(middle).homes - t.st.all.at(west).homes) < t.st.all.at(west).homes / 5, "the people of the town are divided, not counted twice", t.st.all.at(part).homes);
	for (const Packet &p : t.st.all.at(west).waiting.packets) if (PART_STEP <= p.goal) Check(false, "a goal is a place, not a part");
	Check(!t.st.Do(2, NameStation{middle, "Mine"}, t.e).ok && !t.st.Do(2, NameStation{part, "Mine"}, t.e).ok && t.st.Do(1, NameStation{middle, "Joint"}, t.e).ok && t.st.all.at(part).name == "Joint", "only the owner gives it a name");
	Check(Balanced(t, cars), "nothing gets lost in between");
	/* Saved and loaded. */
	Stations copy(1);
	Check(copy.Restore(t.st.Save()) && copy.Digest() == t.st.Digest() && copy.MayStop(middle, 2), "saved and loaded");
	/* And closed again. */
	t.st.Do(1, ShareStations{2, false}, t.e);
	lines();
	for (int m = 0; m < 40 && t.st.PartFor(middle, 2); m++) Run(t, cars, tune::MONTH_TICKS);
	Check(!t.st.PartFor(middle, 2) && t.st.WayFrom(west, east) < 0 && t.st.guests.empty() && Balanced(t, cars), "without leave the part goes, and the way too");
}

/** A new line: people and mail wait already, once. */
static void TestFirst()
{
	Test t;
	t.Town("Oakford", 0, 0, 120); t.Town("Millhaven", 3000, 0, 120);
	const uint32_t mine = t.Add(Works::CoalMine, 0, 350);
	const uint32_t a = t.Add(0, 100), b = t.Add(3000, 100), truck = t.Add(0, 130, StopKind::Truck), alone = t.Add(20, 100);
	for (int i = 0; i < 20; i++) { t.e.Step(t); t.st.Step(t.e, t.Here()); }
	auto waits = [&](uint32_t s, Cargo c) { return t.st.all.at(s).waiting.Amount(c); };
	const uint64_t all = 1ull << int(Cargo::People) | 1ull << int(Cargo::Mail) | 1ull << int(Cargo::Coal);
	t.st.Opens(1, all, 50, t.e);
	Check(!waits(a, Cargo::People), "without a line nobody waits");
	t.st.SetLine(1, 1, {a, b, truck}, 1, 50);
	t.st.Opens(1, 1ull << int(Cargo::Coal), 50, t.e);
	Check(t.st.all.at(a).rated.empty(), "a train for coal brings nobody");
	t.st.Opens(1, all, 50, t.e);
	const int people = waits(a, Cargo::People), homes = t.st.all.at(a).homes;
	Check(people > 0 && people <= tune::FIRST_WAIT && people <= homes * tune::TRIPS / 1000 && waits(b, Cargo::People) > 0 && waits(a, Cargo::Mail) > 0, "when a line begins, as many people and letters wait as come in a month at most", people);
	bool right = true;
	for (const Packet &p : t.st.all.at(a).waiting.packets) right &= p.goal == b && p.from == Party{Party::Type::Town, t.st.all.at(a).town};
	Check(right, "they live there and want to go to the other town");
	Check(!waits(a, Cargo::Coal) && !t.st.all.at(a).rated.contains(Cargo::Coal) && std::binary_search(t.st.all.at(a).industries.begin(), t.st.all.at(a).industries.end(), mine), "coal waits for the first train", double(mine));
	Check(t.st.all.at(truck).waiting.packets.empty() && t.st.all.at(alone).waiting.packets.empty(), "nobody waits at a truck stop, or where no line goes");
	/* Nobody can have them twice, also with another line, or after they have gone. */
	t.st.SetLine(2, 1, {b, a}, 1, 50);
	t.st.Opens(1, all, 50, t.e); t.st.Opens(2, all, 50, t.e);
	Check(waits(a, Cargo::People) == people, "a second start brings nobody", waits(a, Cargo::People));
	for (Packet &p : t.st.all.at(a).waiting.Take(Cargo::People, 1000).packets) t.e.Lose(p);
	t.st.Opens(2, all, 50, t.e);
	t.st.DropLine(1); t.st.DropLine(2); t.st.SetLine(3, 1, {a, b}, 1, 50);
	t.st.Opens(3, all, 50, t.e);
	Check(!waits(a, Cargo::People), "and a new line at the same stops neither", waits(a, Cargo::People));
	/* The people around a new stop beside it are shared with the first. */
	for (int i = 0; i < 20; i++) { t.e.Step(t); t.st.Step(t.e, t.Here()); }
	t.st.SetLine(4, 1, {alone, b}, 1, 50);
	t.st.Opens(4, all, 50, t.e);
	Check(t.st.all.at(alone).homes < homes * 2 / 3 && waits(alone, Cargo::People) > 0, "a second stop in the same street gets its share only", t.st.all.at(alone).homes);
	/* Opening and removing stops again and again: only so many in a year. */
	int32_t came = 0;
	for (uint32_t line = 10; line < 30; line++) {
		const uint32_t again = t.Add(40, 100);
		for (int i = 0; i < 20; i++) { t.e.Step(t); t.st.Step(t.e, t.Here()); }
		t.st.SetLine(line, 1, {again, b}, 1, 50);
		t.st.Opens(line, all, 50, t.e);
		for (Packet &p : t.st.all.at(again).waiting.Take(Cargo::People, 1000).packets) { came += p.amount; t.e.Lose(p); }
		t.st.DropLine(line);
		auto l = std::make_shared<Layout>(*t.st.Plan());
		l->berths.erase(t.BerthOf(again)); l->owners.erase(again);
		t.st.SetLayout(l, t.e, t.Here());
	}
	Check(came > 0 && came <= tune::FIRST_YEAR, "twenty new stops after each other bring no more than four", came);
	std::vector<TestCar> none;
	Check(Balanced(t, none), "and every one of them is counted");
	/* Who finds no goal stays at home, and takes nobody's place in the year. */
	Test u;
	u.Town("Oakford", 0, 0, 120); u.Town("Millhaven", 3000, 0, 120);
	const uint32_t field = u.Add(1500, 100), far = u.Add(3000, 100);
	int nobody = 0;
	auto open = [&](uint32_t line, uint32_t to) {
		const uint32_t stop = u.Add(40, 100);
		for (int i = 0; i < 20; i++) { u.e.Step(u); u.st.Step(u.e, u.Here()); }
		u.st.SetLine(line, 1, {stop, to}, 1, 50);
		u.st.Opens(line, all, 50, u.e);
		const int n = u.st.all.at(stop).waiting.Amount(Cargo::People);
		u.st.DropLine(line);
		if (to == field) { auto l = std::make_shared<Layout>(*u.st.Plan()); l->berths.erase(u.BerthOf(stop)); l->owners.erase(stop); u.st.SetLayout(l, u.e, u.Here()); }
		return n;
	};
	for (uint32_t line = 1; line <= 20; line++) nobody += open(line, field);
	const int after = open(30, far), town = int(u.st.all.at(far).town), from = int(t.st.all.at(a).town);
	Check(!nobody && after > 0, "twenty lines into a field bring nobody, and the first good one still brings people", after);
	Check(u.st.early.at(uint32_t(from) * 256 + 1)[0] == after && u.st.early.at(uint32_t(town) * 256 + 1)[0] == u.st.all.at(far).waiting.Amount(Cargo::People), "as many count for the year as wait", u.st.early.at(uint32_t(from) * 256 + 1)[0]);
}

static void TestTravel()
{
	/* A tick with no service must not advance the pair of destinations. */
	{
		Test routes;
		const uint32_t a = routes.Add(0, 0), b = routes.Add(2000, 0), c = routes.Add(4000, 0);
		routes.st.SetLine(1, 1, {a, b, c}, 1, 80);
		auto step = [&] { routes.e.Step(routes); routes.st.Step(routes.e, routes.Here()); };
		step();
		auto &line = routes.st.lines.at(1);
		line.carries = (1ull << int(Cargo::People)) | (1ull << int(Cargo::Mail));
		step();
		for (Cargo kind : {Cargo::People, Cargo::Mail}) {
			Check(routes.st.WayFrom(c, a, kind) > 0 && routes.st.WayFrom(a, b, kind) > 0 &&
			      routes.st.WayFrom(b, c, kind) < 0, "passengers and mail start with the same two destinations");
		}
		const int64_t before = routes.st.WayFrom(c, a);
		line.ride[2]++;
		step();
		Check(routes.st.WayFrom(b, c) > 0 && routes.st.WayFrom(c, a) == before + 1 &&
		      routes.st.WayFrom(c, a, Cargo::Mail) == before + 1, "both kinds wrap to the first destination");
	}
	Three t(false);
	auto wishes = t.st.WishesOf(1, t.Here());
	Check(wishes.size() == 2, "without trains the town wishes to go to both others", double(wishes.size()));
	Run(t, t.cars, 2 * YEAR);
	wishes = t.st.WishesOf(1, t.Here());
	int64_t two = t.e.delivered[0];
	Check(two > 300, "people travel between two towns", double(two));
	Check(t.Going(t.a, t.b) > 0 && t.Going(t.b, t.a) > 0 && t.Going(t.a, t.c) == 0, "in both directions, and nobody goes where no train goes");
	Check(wishes.size() == 1 && wishes[0].town == 3 && wishes[0].people > 0, "the window shows the wish for the third town", wishes.empty() ? 0 : wishes[0].people);
	bool home = false;
	for (const Packet &p : t.st.all.at(t.b).waiting.packets) home |= p.home && p.goal == t.a;
	for (const TestCar &v : t.cars) for (const Hold &h : v.holds) for (const Packet &p : h.load.packets) home |= p.home;
	Check(home || !t.st.all.at(t.b).back.empty(), "visitors go home again");
	std::printf("      rating %d, fullness of line 1: %d %d, waiting %d and %d\n", t.st.all.at(t.a).rated.at(Cargo::People).rating, t.st.lines.at(1).full[0], t.st.lines.at(1).full[1], t.st.all.at(t.a).waiting.Amount(), t.st.all.at(t.b).waiting.Amount());
	Check(t.cars[0].earned > 0 && Balanced(t, t.cars), "it earns, and nobody is lost", t.cars[0].earned / 100.0);

	const Stations::Flow there = t.st.flows[{t.a, t.b, Cargo::People}], back = t.st.flows[{t.b, t.a, Cargo::People}];
	Check(there.month > 0 && back.month > 0, "the map knows what goes from one station to the other", there.month);

	/* A third town joins. */
	t.Third();
	Run(t, t.cars, 2 * YEAR);
	Check(t.Going(t.a, t.c) > 0 && t.Going(t.c, t.a) > 0, "with a third town people also change trains", t.Going(t.a, t.c));
	int64_t direct = t.st.WayFrom(t.a, t.b), far = t.st.WayFrom(t.a, t.c);
	Check(direct > 0 && far > direct + t.st.WayFrom(t.b, t.c), "the way with a change takes longer", double(far));
	int64_t credited = 0;
	for (const Packet &p : t.st.all.at(t.b).waiting.packets) credited += !p.credits.empty();
	Check(t.st.WishesOf(1, t.Here()).empty() && Balanced(t, t.cars), "all wishes come true", double(credited));

	/* Money: what all trains show is what the company got. Shares of people who are still on the way come off. */
	int64_t shown = 0, open = 0, got = 0;
	for (const TestCar &v : t.cars) { shown += v.earned + (v.c.phase == Caller::Phase::Away ? 0 : v.c.earned); for (const Hold &h : v.holds) for (const Packet &p : h.load.packets) open += p.Credited(); }
	for (auto &[id, s] : t.st.all) for (const Packet &p : s.waiting.packets) open += p.Credited();
	for (const rv::Year &y : t.e.companies.at(1).years) got += y.rows[int(Row::EarnTrains)];
	Check(shown >= got + open && shown - got - open < got / 5, "the shares agree with the payment, except of those who gave up", double(shown - got - open) / 100);

	/* A train that goes the other way does not take them. */
	bool right = true;
	for (const TestCar &v : t.cars) for (const Hold &h : v.holds) for (const Packet &p : h.load.packets) if (v.c.line == 2) right &= p.goal == t.c || p.goal == t.b || p.goal == t.a;
	for (const TestCar &v : t.cars) if (v.c.line == 1 && v.at == 0 && v.wait > 0) for (const Hold &h : v.holds) for (const Packet &p : h.load.packets) right &= p.goal == t.a;
	Check(right, "people only take trains that bring them closer");

	/* The second line closes while people are on the way. */
	std::vector<TestCar> left;
	for (TestCar &v : t.cars) if (v.c.line == 1) left.push_back(v); else t.st.Vanish(v.c, v.holds, t.e);
	t.cars = left;
	t.st.DropLine(2);
	Run(t, t.cars, YEAR);
	Check(t.Going(t.a, t.c) == 0 && t.Going(t.a, t.b) > 0 && Balanced(t, t.cars), "when a line closes, nobody waits for it for ever");

	/* Two lines between the same towns: the better one gets more. */
	Three two_lines(false);
	two_lines.cars.erase(two_lines.cars.begin() + 1);
	two_lines.st.SetLine(1, 1, {two_lines.a, two_lines.b}, 1, 80);
	for (int i = 0; i < 3; i++) { two_lines.cars.emplace_back(20 + i, 3, std::vector<uint32_t>{two_lines.a, two_lines.b}, Cargo::People, 40, 4, 100); two_lines.cars.back().wait = 1500 * i; }
	two_lines.st.SetLine(3, 1, {two_lines.a, two_lines.b}, 3, 100);
	Run(two_lines, two_lines.cars, 2 * YEAR);
	int64_t slow = two_lines.cars[0].total, fast = 0;
	for (size_t i = 1; i < 4; i++) fast += two_lines.cars[i].total;
	Check(slow > 0 && fast > slow, "two lines share the travellers, and the better one gets more", double(fast) / std::max<int64_t>(slow, 1));

	/* Only a mail van, and nobody who takes people. */
	Three post(false);
	post.cars.clear();
	post.cars.emplace_back(30, 1, std::vector<uint32_t>{post.a, post.b}, Cargo::Mail, 26, 1, 60);
	Run(post, post.cars, 2 * YEAR);
	Check(post.cars[0].earned > 0 && post.e.delivered[int(Cargo::Mail)] > 20 && Balanced(post, post.cars), "letters need no bus beside the mail van", double(post.e.delivered[int(Cargo::Mail)]));

	/* The simple way. */
	Three any(false);
	any.st.Do(1, GoalRule{Cargo::People, false}, any.e);
	Run(any, any.cars, YEAR);
	bool none = true;
	for (const Packet &p : any.st.all.at(any.a).waiting.packets) none &= p.goal == 0;
	Check(none && any.e.delivered[0] > 100 && Balanced(any, any.cars), "without real destinations anybody goes anywhere", double(any.e.delivered[0]));
}

/** Many stations, lines and changes. */
static void Wild(Test &t, std::vector<TestCar> &cars, Random &r, int64_t ticks)
{
	for (int64_t end = t.e.clock.tick + ticks; t.e.clock.tick < end;) {
		Run(t, cars, 200);
		uint32_t what = r.Below(12);
		std::vector<uint32_t> ids;
		for (auto &[id, s] : t.st.all) ids.push_back(id);
		if (what == 0 && ids.size() < 14) {
			double x = r.Below(12000) - 6000.0;
			double y = r.Below(12000) - 6000.0;
			t.Add(x, y, r.Below(4) ? StopKind::Rail : StopKind::Truck, 100);
		} else if (what <= 3 && ids.size() >= 3 && cars.size() < 24) {
			uint32_t line = t.next_line++;
			std::vector<uint32_t> stops;
			uint32_t n = 2 + r.Below(3);
			for (uint32_t i = 0; i < n; i++) { bool main = r.Below(3) > 0; uint32_t s = ids[r.Below(main ? std::min(6u, uint32_t(ids.size())) : uint32_t(ids.size()))]; if (stops.empty() || stops.back() != s) stops.push_back(s); }
			if (stops.size() < 2 || stops.front() == stops.back()) continue;
			static const Cargo kinds[] = {Cargo::People, Cargo::Coal, Cargo::Mail, Cargo::People};
			Cargo kind = kinds[r.Below(4)];
			int wagons = 1 + r.Below(12);
			int kmh = 40 + r.Below(120);
			cars.emplace_back(1000 + line, line, stops, kind, 20, wagons, kmh);
			for (auto &o : cars.back().orders) { uint32_t u = r.Below(8); o.second = u < 5 ? Unloading::Accepted : Unloading(u - 4); }
			t.st.SetLine(line, 1, stops, 1, cars.back().c.kmh);
		} else if (what == 4 && cars.size() > 6) {
			size_t n = r.Below(uint32_t(cars.size()));
			t.st.Vanish(cars[n].c, cars[n].holds, t.e);
			t.st.DropLine(cars[n].c.line);
			cars.erase(cars.begin() + n);
		} else if (what == 5 && ids.size() > 8) {
			uint32_t gone = ids[6 + r.Below(uint32_t(ids.size() - 6))]; // The ones in the towns stay.
			auto l = std::make_shared<Layout>(*t.st.Plan());
			std::erase_if(l->berths, [&](auto &b) { return b.second.station == gone; });
			l->owners.erase(gone);
			t.st.SetLayout(l, t.e, t.Here());
		}
	}
}
static void Prepare(Test &t)
{
	const char *names[] = {"Oakford", "Millhaven", "Larkfield", "Stonewick"};
	for (int i = 0; i < 4; i++) t.Town(names[i], -4500 + 3000 * i, i % 2 ? 2500 : -2500, 200);
	t.Add(Works::CoalMine, -5000, 0); t.Add(Works::PowerStation, 5000, 0);
	for (int i = 0; i < 4; i++) t.Add(-4500 + 3000 * i, i % 2 ? 2500 : -2500);
	t.Add(-5000, 300); t.Add(5000, 300);
}

static void TestWild()
{
	Test t(99);
	Prepare(t);
	std::vector<TestCar> cars;
	Random r{17};
	bool good = true;
	for (int i = 0; i < 40; i++) { Wild(t, cars, r, 4000); good &= Balanced(t, cars); }
	Check(good, "through many changes nothing appears or disappears", double(t.e.delivered[0] + t.e.delivered[1] + t.e.delivered[2]));
	size_t most = 0;
	for (auto &[id, s] : t.st.all) most = std::max(most, s.waiting.packets.size());
	std::printf("      %d stations, %d vehicles, %d lines, delivered %lld %lld %lld, made %lld %lld %lld\n", int(t.st.all.size()), int(cars.size()), int(t.st.lines.size()), (long long)t.e.delivered[0], (long long)t.e.delivered[1], (long long)t.e.delivered[2], (long long)t.e.made[0], (long long)t.e.made[1], (long long)t.e.made[2]);
	Check(most < 400 && t.e.delivered[0] > 100 && t.e.delivered[2] > 100, "the lists stay short", double(most));

	/* Damaged saves. */
	std::vector<uint8_t> bytes = t.st.Save();
	uint64_t digest = t.st.Digest();
	bool refused = true;
	for (int i = 0; i < 200; i++) { std::vector<uint8_t> bad = bytes; size_t at = r.Below(uint32_t(bad.size())); bad[at] ^= uint8_t(1 + r.Below(255)); refused &= !t.st.Restore(bad); }
	bytes.resize(bytes.size() / 2);
	Check(refused && !t.st.Restore(bytes) && t.st.Digest() == digest, "a damaged save changes nothing");
}

/** 300 stations, 100 lines, 300 trains and 12,000 houses. */
static void TestLarge()
{
	Test t(5);
	for (int i = 0; i < 100; i++) t.Town("Town " + std::to_string(i), (i % 10) * 2800 - 12600, (i / 10) * 2800 - 12600, 120);
	auto l = std::make_shared<Layout>();
	for (int i = 0; i < 300; i++) {
		double x = (i % 100 % 10) * 2800 - 12600 + (i / 100) * 90.0, y = (i % 100 / 10) * 2800 - 12600 + (i / 100) * 110.0;
		Berth b;
		b.id = l->next++; b.station = l->next_station++; b.to = 200; b.line = {{x - 100, y}, {x + 100, y}};
		l->berths[b.id] = b; l->owners[b.station] = 1;
	}
	double begin = Now();
	t.st.SetLayout(l, t.e, t.Here());
	std::printf("      building all: %.0f ms\n", Now() - begin);
	Random r{3};
	std::vector<TestCar> cars;
	for (uint32_t line = 1; line <= 100; line++) {
		std::vector<uint32_t> stops;
		uint32_t row = r.Below(10);
		for (int k = 0; k < 6; k++) { uint32_t which = r.Below(3); stops.push_back(1 + which * 100 + (line % 2 ? row * 10 + k : k * 10 + row)); }
		for (int k = 4; k > 0; k--) stops.push_back(stops[k]);
		for (int k = 0; k < 3; k++) { cars.emplace_back(line * 10 + k, line, stops, Cargo::People, 60, 8, 120); cars.back().at = k * 3; }
		t.st.SetLine(line, 1, stops, 3, 120);
	}
	Run(t, cars, 15000);
	double worst = 0, all = 0;
	for (int i = 0; i < 1500; i++) {
		t.e.Step(t);
		begin = Now();
		t.st.Step(t.e, t.Here());
		for (TestCar &c : cars) c.Step(t);
		double took = Now() - begin;
		all += took; worst = std::max(worst, took);
	}
	size_t packets = 0;
	for (auto &[id, s] : t.st.all) packets += s.waiting.packets.size();
	std::printf("      %d packets wait, delivered %lld, worst step %.2f ms\n", int(packets), (long long)t.e.delivered[0], worst);
	Check(all / 1500 < 4 && Balanced(t, cars), "a large network takes little time in each step, in ms", all / 1500);
}

static void TestSame()
{
	Test a(4), b(4);
	std::vector<TestCar> ca, cb;
	Random ra{8}, rb{8};
	Prepare(a); Prepare(b);
	Wild(a, ca, ra, 30000);
	Wild(b, cb, rb, 30000);
	Check(a.st.Digest() == b.st.Digest() && a.e.Digest() == b.e.Digest(), "two computers that do the same have the same world");
	Check(b.e.Restore(a.e.Save()) && b.st.Restore(a.st.Save()) && b.st.Digest() == a.st.Digest(), "saving and loading gives the same");
	Wild(a, ca, ra, 30000);
	Wild(b, cb, rb, 30000);
	Check(a.st.Digest() == b.st.Digest() && a.e.Digest() == b.e.Digest(), "and it goes on in the same way");
	/* Plans on the land. */
	Hasher h;
	h.Add(a.st.Digest()); h.Add(a.e.Digest());
	Random r{5};
	Test t;
	t.net = Region().Net(); t.houses = *Region().Houses();
	for (int i = 0; i < 400; i++) {
		double x = r.Below(20000) - 10000.0;
		double y = r.Below(20000) - 10000.0;
		StationDraft d = Line({x, y}, {x + 150, y + 90}, 1 + i % 5);
		d.has_dir = true; d.dx = Mm(x + 100); d.dy = Mm(y + 40);
		StationPlan p = t.Plan(d);
		h.Add(uint64_t(p.cost));
		if (p.ok) h(std::as_const(*p.layout));
	}
	std::printf("      digest 0x%016llx\n", (unsigned long long)h.hash);
	constexpr uint64_t EXPECTED = 0xfce931febd91c63e;
	Check(h.hash == EXPECTED, "the same as on every other computer");
}

int main(int argc, char **argv)
{
	struct Part { const char *name; void (*run)(); };
	static const Part parts[] = {{"platforms", TestPlatforms}, {"beside", TestBeside}, {"pieces", TestPieces}, {"map", TestMap}, {"stops", TestStops}, {"reach", TestReach}, {"rating", TestRating}, {"ferry", TestFerry}, {"loading", TestLoading}, {"first", TestFirst}, {"travel", TestTravel}, {"share", TestShare}, {"wild", TestWild}, {"large", TestLarge}, {"same", TestSame}};
	bool found = false;
	for (const Part &p : parts) if (argc < 2 || !std::strcmp(argv[1], p.name)) { p.run(); found = true; }
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures || !found;
}
