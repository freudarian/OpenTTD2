// Riverfold: checks of trains, signals, orders and timetables.
// rv_railway PART runs one part. The parts are in main().
#include "rv/train.h"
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
static void Check(bool ok, const std::string &what, double value = 0) { std::printf("%s  %s (%.4g)\n", ok ? "ok  " : "FAIL", what.c_str(), value); std::fflush(stdout); failures += !ok; }
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void Serial(int count, const std::function<void(int)> &work) { for (int i = 0; i < count; i++) work(i); }
static constexpr int YEAR = 365 * tune::DAY_TICKS;
static const World &Region() { static const World w(20261226, Serial); return w; }
static Settings Quiet() { Settings s; s[Setting::Production] = PRODUCTION_FROZEN; s[Setting::Subsidies] = 0; s[Setting::Industries] = 0; s[Setting::Recessions] = 0; s[Setting::Breakdowns] = 0; return s; }
static int32_t Mm(double m) { return int32_t(std::lround(m * 1000)); }

/** A small world with flat tracks high above the land, so that each test draws only what it needs. */
struct Test : Outside {
	std::shared_ptr<Network> net = std::make_shared<Network>();
	std::vector<House> houses;
	std::vector<TownSpot> towns;
	Economy e;
	Stations st;
	Railway rail;
	std::map<std::pair<int, int>, uint32_t> nodes;
	double worst = 0;

	explicit Test(uint64_t seed = 7, Settings s = Quiet()) : e(seed, s, Area{}), st(seed + 1), rail(seed + 2)
	{
		e.Do(1, StartCompany{}, *this); e.Do(2, StartCompany{}, *this);
		for (auto &[id, c] : e.companies) c.Post(Row::Other, 100000000000);
	}
	Place Here() const override { return {&Region().land, *net, houses, towns}; }
	void Claims(const Party &p, Cargo c, std::vector<Claim> &out) const override { st.Claims(p, c, out); }
	void Arrive(uint32_t s, Packet p) override { st.Arrive(s, std::move(p), e); }

	/* Tracks. */
	uint32_t Node(double x, double y, double z = 50)
	{
		auto [it, fresh] = nodes.try_emplace({Mm(x), Mm(y)}, 0);
		if (fresh) it->second = net->AddNode({x, y, z});
		return it->second;
	}
	uint32_t Track(Vec2 a, Vec2 b, double za = 50, double zb = 50) { return Lay(Path::Straight(a, b), a, b, za, zb); }
	/** From one line to another beside it, with the same direction at both ends. */
	uint32_t Swerve(Vec2 a, Vec2 b, Vec2 dir = {1, 0}) { return Lay(Path::Join(a, dir, b, dir), a, b, 50, 50); }
	uint32_t Lay(const Path &p, Vec2 a, Vec2 b, double za, double zb)
	{
		int n = std::max(3, int(std::ceil(p.length / 2)) + 1);
		std::vector<double> z;
		for (int i = 0; i < n; i++) z.push_back(Lerp(za, zb, SmoothStep(0, 1, double(i) / (n - 1))));
		uint32_t na = Node(a.x, a.y, za), nb = Node(b.x, b.y, zb);
		return net->AddEdge(Kind::Track, na, nb, p, z, std::vector<uint8_t>(n, 0), 1);
	}
	uint32_t Platform(uint32_t edge, uint32_t station = 0, double from = 0, double to = -1)
	{
		auto l = std::make_shared<Layout>(*st.Plan());
		const Edge &d = *net->GetEdge(edge);
		Berth b;
		b.id = l->next++; b.station = station ? station : l->next_station++; b.edge = edge; b.from = from; b.to = to < 0 ? d.Length() : to;
		b.line = {d.path.At(b.from), d.path.At(b.to)};
		l->berths[b.id] = b; l->owners[b.station] = 1;
		st.SetLayout(l, e, Here());
		return b.station;
	}
	/** Tells the trains about the tracks that were drawn. */
	void Ready() { auto copy = std::make_shared<Network>(*net); rail.SetRails(copy, rail.Plan()); net = copy; net = std::make_shared<Network>(*copy); }
	std::shared_ptr<Rails> Copy() const { return std::make_shared<Rails>(*rail.Plan()); }
	uint32_t Shed(double x, double y)
	{
		auto r = Copy();
		Depot d;
		d.id = r->next++; d.company = 1; d.node = Node(x, y); d.p = net->GetNode(d.node)->p; d.in = net->GetEdge(net->GetNode(d.node)->edges[0])->Away(d.node) * -1; d.name = "Depot " + std::to_string(d.id);
		r->depots[d.id] = d;
		rail.SetRails(rail.Map()->net, r);
		return d.id;
	}
	uint32_t Signal(uint32_t edge, double s, bool forward, SignalKind kind = SignalKind::Path, bool one_way = false)
	{
		auto r = Copy();
		rv::Signal x;
		x.id = r->next++; x.company = 1; x.kind = kind; x.edge = edge; x.s = s; x.forward = forward; x.one_way = one_way;
		r->signals[x.id] = x;
		rail.SetRails(rail.Map()->net, r);
		return x.id;
	}
	uint32_t Point(uint32_t edge, double s)
	{
		auto r = Copy();
		Waypoint w;
		w.id = r->next++; w.company = 1; w.name = "Point"; w.edge = edge; w.s = s;
		r->waypoints[w.id] = w;
		rail.SetRails(rail.Map()->net, r);
		return w.id;
	}
	uint32_t Add(Works kind, double x, double y) { return e.Insert(kind, Mm(x), Mm(y)); }

	/* Trains. */
	Answer Do(const TrainCommand &c, uint8_t company = 1) { Place p = Here(); Railway::Scene s{e, st, p}; return rail.Do(company, c, s); }
	static uint16_t Model(const char *name) { for (size_t i = 0; i < TrainModels().size(); i++) if (!std::strcmp(TrainModels()[i].name, name)) return uint16_t(i); std::abort(); }
	uint32_t Buy(uint32_t depot, const char *engine, const char *wagon = nullptr, int wagons = 0, bool run = true)
	{
		std::vector<uint16_t> m{Model(engine)};
		for (int i = 0; i < wagons; i++) m.push_back(Model(wagon));
		Answer a = Do(BuyTrain{depot, m, 0});
		if (!a.ok) { std::printf("      cannot buy: %s\n", a.message.c_str()); return 0; }
		if (run) Do(RunTrain{a.id, true});
		return a.id;
	}
	static Order To(uint32_t station, Loading load = Loading::Available, Unloading unload = Unloading::Accepted) { Order o; o.target = station; o.load = load; o.unload = unload; return o; }
	RealTrain &T(uint32_t id) { return rail.trains.at(id); }
	std::string Status(uint32_t id) { Place p = Here(); return rail.StatusOf(T(id), Railway::Scene{e, st, p}); }

	void Step()
	{
		e.Step(*this);
		Place p = Here();
		st.Step(e, p);
		Railway::Scene s{e, st, p};
		double t = Now();
		rail.Step(s);
		worst = std::max(worst, Now() - t);
	}
	/** Runs, and checks in each step that no two trains touch and that nobody passes the end of its claim. */
	bool Run(int64_t ticks, const std::function<void()> &watch = {}, int every = 7)
	{
		bool fine = true;
		for (int64_t i = 0; i < ticks && fine; i++) {
			Step();
			if (watch) watch();
			if (i % every == 0) fine = Safe();
		}
		return fine;
	}
	bool Safe() const
	{
		struct Body { uint32_t train; double from, to; };
		std::map<uint32_t, std::vector<Body>> on;
		for (auto &[id, t] : rail.trains) {
			if (t.way.empty()) continue;
			if (t.state != TrainState::Crashed && t.head > t.claim + 0.001 && t.aim != Aim::Depot) { std::printf("      %s passed its claim: %.3f > %.3f\n", t.name.c_str(), t.head, t.claim); return false; }
			double at = 0;
			for (Part p : t.way) {
				double length = net->GetEdge(p.edge)->Length(), a = std::max(t.Tail() - at, 0.0), b = std::min(t.head - at, length);
				if (b > a) on[p.edge].push_back(p.forward ? Body{id, a, b} : Body{id, length - b, length - a});
				at += length;
			}
		}
		for (auto &[edge, all] : on) for (const Body &a : all) {
			for (const Body &b : all) if (a.train < b.train && a.to > b.from + 0.01 && a.from < b.to - 0.01) { std::printf("      %s and %s on the same track %u\n", rail.trains.at(a.train).name.c_str(), rail.trains.at(b.train).name.c_str(), edge); return false; }
			for (const Foul &f : rail.Map()->FoulsOf(edge)) if (f.to > a.from + 0.01 && f.from < a.to - 0.01) if (auto o = on.find(f.other); o != on.end()) for (const Body &b : o->second) if (a.train != b.train && b.to > f.other_from + 0.01 && b.from < f.other_to - 0.01) { std::printf("      %s and %s touch beside track %u\n", rail.trains.at(a.train).name.c_str(), rail.trains.at(b.train).name.c_str(), edge); return false; }
		}
		return true;
	}
	bool Balanced() const
	{
		for (int c = 0; c < CARGOS; c++) {
			int64_t n = 0;
			for (auto &[id, i] : e.industries) if (int s = SlotsOf(i.kind).Out(Cargo(c)); s >= 0) n += i.out[s];
			for (auto &[id, s] : st.all) n += s.waiting.Amount(Cargo(c));
			for (auto &[id, t] : rail.trains) for (const Hold &h : t.holds) n += h.load.Amount(Cargo(c));
			if (e.made[c] != n + e.delivered[c] + e.lost[c]) return false;
		}
		return true;
	}
	int News(NewsKind kind) const { int n = 0; for (const rv::News &x : e.news) n += x.kind == kind; return n; }
};

/** depot - A - long line - B, one track. */
struct Line : Test {
	uint32_t a, b, depot, main;
	explicit Line(double length = 3000, Settings s = Quiet()) : Test(7, s)
	{
		Track({-150, 0}, {0, 0});
		uint32_t pa = Track({0, 0}, {200, 0});
		main = Track({200, 0}, {200 + length, 0});
		uint32_t pb = Track({200 + length, 0}, {400 + length, 0});
		Ready();
		a = Platform(pa); b = Platform(pb);
		depot = Shed(-150, 0);
	}
};

static void TestDrive()
{
	Line t;
	uint32_t id = t.Buy(t.depot, "Kestrel", "Coal wagon", 8);
	Check(id && t.T(id).made.length > 95 && t.T(id).made.length < 96, "a train of 9 vehicles, each with its own length", t.T(id).made.length);
	t.Run(100);
	Check(t.T(id).state == TrainState::InDepot && t.Status(id) == "No orders." && t.News(NewsKind::TrainOrders) == 1, "without orders it stays inside, and says so once");
	t.Do(SetOrders{id, {t.To(t.a), t.To(t.b)}});
	double top = 0, last_speed = 0, jerk = 0;
	int stops = 0, turns = 0;
	TrainState before = TrainState::InDepot;
	double least = 1e9, most = 0;
	auto watch = [&] {
		RealTrain &x = t.T(id);
		top = std::max(top, x.speed);
		jerk = std::max(jerk, std::abs(x.speed - last_speed) / 0.05);
		last_speed = x.speed;
		if (x.state != before) { stops += x.state == TrainState::AtStation; turns += x.state == TrainState::Turning; if (x.state == TrainState::AtStation) { double p = t.rail.HeadOf(x).x; least = std::min(least, p); most = std::max(most, p); } }
		before = x.state;
		/* Each wagon stands on its pivots, one length behind the next. */
		Vec3 f, b;
		for (int i = 0; i < int(x.cars.size()); i++) if (t.rail.Pose(x, i, 0, f, b)) {
			double want = TrainModels()[x.cars[i].model].pivot / 5.0, have = (f.XY() - b.XY()).Length();
			if (std::abs(want - have) > 0.01) { Check(false, "pivots stay in place", have); std::exit(1); }
		}
	};
	Check(t.Run(30000, watch), "it drives without leaving its claim");
	Check(stops >= 6 && turns >= 5, "from A to B and back, and it turns around by itself", stops);
	Check(top > 20.5 && top < 20.9, "at 75 km/h", top * 3.6);
	Check(jerk < 1, "it brakes gently", jerk);
	Check(std::abs(most - (3200 + 148)) < 1, "it stops in the middle of the platform", most);
	Check(t.T(id).cost > 0 && t.e.companies.at(1).years.back().rows[int(Row::RunTrains)] < 0, "it costs money");

	/* The same engine with four and with twenty wagons on a hill. */
	double slow[2], quick[2];
	std::string why;
	for (int k = 0; k < 2; k++) {
		Test h;
		h.Track({-400, 0}, {0, 0});
		uint32_t pa = h.Track({0, 0}, {400, 0});
		h.Track({400, 0}, {900, 0});
		h.Track({900, 0}, {2100, 0}, 50, 74);
		uint32_t pb = h.Track({2100, 0}, {2500, 0}, 74, 74);
		h.Ready();
		uint32_t a = h.Platform(pa), b = h.Platform(pb);
		uint32_t d = h.Shed(-400, 0);
		h.Add(Works::CoalMine, 200, 200); h.Add(Works::PowerStation, 2300, 200);
		uint32_t x = h.Buy(d, "Kestrel", "Coal wagon", k ? 20 : 4);
		h.Do(SetOrders{x, {h.To(a, Loading::FullAll), h.To(b)}});
		slow[k] = 99;
		quick[k] = 0;
		int64_t left = 0;
		h.Run(200000, [&] {
			if (h.T(x).order != 1 || h.T(x).state != TrainState::Driving || h.T(x).head < 1) return;
			double at = h.rail.HeadOf(h.T(x)).x;
			if (!left) left = h.e.clock.tick;
			if (at > 1200 && at < 2050) slow[k] = std::min(slow[k], h.T(x).speed * 3.6);
			if (at > 700 && !quick[k]) quick[k] = double(h.e.clock.tick - left) / 20;
			if (at > 1700 && k && why.empty()) why = h.Status(x);
			if (at > 2050) h.T(x).stopped = true;
		}, 1000);
	}
	Check(slow[0] > 30 && slow[1] < 20 && slow[1] > 3, "twenty full wagons almost stop on a hill of 2%, and four do not", slow[1]);
	Check(quick[1] > quick[0] * 1.2, "and they need longer to get going", quick[1] / quick[0]);
	Check(why.find("Too heavy") == 0, "its window says why: " + why);

	/* Bends. */
	Test c;
	c.Track({-600, 0}, {0, 0});
	c.Lay(Path::Bend({0, 0}, {1, 0}, {100, 100}), {0, 0}, {100, 100}, 50, 50);
	c.Track({100, 100}, {100, 900});
	uint32_t p1 = c.Track({100, 900}, {100, 1100});
	c.Ready();
	uint32_t s1 = c.Platform(p1), d1 = c.Shed(-600, 0);
	uint32_t y = c.Buy(d1, "Kestrel", "Coach", 4);
	c.Do(SetOrders{y, {c.To(s1)}});
	double in_bend = 0, after = 0;
	c.Run(3000, [&] { Vec3 p = c.rail.HeadOf(c.T(y)); if (p.x > 5 && p.y < 95) in_bend = std::max(in_bend, c.T(y).speed); if (p.y > 200) after = std::max(after, c.T(y).speed); });
	Check(in_bend > 12.4 && in_bend <= std::sqrt(1.6 * 100) + 0.01 && after > 20, "it slows down for a bend, and speeds up behind it", in_bend * 3.6);
}

static void TestEarn()
{
	/* The first line of a new player: 5 km, three trains, coal. */
	Settings s = Quiet();
	Test t(3, s);
	t.Track({-150, 0}, {0, 0});
	t.Swerve({0, 0}, {120, 6}); uint32_t a1 = t.Track({0, 0}, {120, 0});
	uint32_t p1 = t.Track({120, 0}, {320, 0}), p2 = t.Track({120, 6}, {320, 6});
	uint32_t o1 = t.Track({320, 0}, {440, 0}), o2 = t.Swerve({320, 6}, {440, 0});
	uint32_t m1 = t.Track({440, 0}, {2440, 0});
	uint32_t l1 = t.Track({2440, 0}, {2800, 0});
	t.Swerve({2440, 0}, {2560, 6}); uint32_t l2 = t.Track({2560, 6}, {2680, 6}); t.Swerve({2680, 6}, {2800, 0});
	uint32_t m2 = t.Track({2800, 0}, {5000, 0});
	t.Swerve({5000, 0}, {5120, 6});
	uint32_t q0 = t.Track({5000, 0}, {5120, 0}), q1 = t.Track({5120, 0}, {5320, 0}), q2 = t.Track({5120, 6}, {5320, 6});
	(void)a1; (void)o1; (void)o2; (void)m1; (void)m2; (void)q0; (void)l1; (void)l2;
	t.Ready();
	uint32_t a = t.Platform(p1); t.Platform(p2, a);
	uint32_t b = t.Platform(q1); t.Platform(q2, b);
	uint32_t d = t.Shed(-150, 0);
	auto near = [&](double x, double y, bool forward) { Hit h = t.net->Nearest({x, y}, 3, Kind::Track); return t.Signal(h.edge, h.s, t.net->GetEdge(h.edge)->path.Direction(h.s).x > 0 ? forward : !forward); };
	/* Path signals in front of all switches, for trains that leave a platform or the loop. */
	near(323, 0, true); near(323.5, 6, true);
	near(2620, 0, true); near(2620, 0, false); near(2620, 6, true); near(2620, 6, false);
	near(5117, 0, false); near(5117, 6, false);
	near(117, 0, false); near(117, 6, false);
	uint32_t mine = t.Add(Works::CoalMine, 220, 180);
	t.Add(Works::PowerStation, 5220, 180);
	std::vector<uint32_t> ids;
	int64_t price = 0;
	for (int i = 0; i < 3; i++) {
		uint32_t id = i ? t.Do(CopyTrain{ids[0], 0, true}).id : t.Buy(d, "Kestrel", "Coal wagon", 8);
		if (!i) { t.Do(SetOrders{id, {t.To(a, Loading::FullAll), t.To(b)}}); price = t.rail.ValueOf(t.T(id)); }
		t.Do(RunTrain{id, true});
		ids.push_back(id);
		t.Run(600);
	}
	Check(price == t.e.Cost(60000000, Setting::BuildingCosts), "a Kestrel with 8 wagons costs 600,000", double(price) / 100);
	Check(t.rail.lists.size() == 1, "all three share one list");
	bool fine = t.Run(3 * YEAR);
	int64_t earned = 0, cost = 0;
	for (uint32_t id : ids) { earned += t.T(id).earned_before; cost += t.T(id).cost_before; std::printf("      %s: %s Earned %s, cost %s.\n", t.T(id).name.c_str(), t.Status(id).c_str(), MoneyText(t.T(id).earned_before).c_str(), MoneyText(t.T(id).cost_before).c_str()); }
	Check(fine, "they pass each other in the loop without touching");
	Check(t.rail.jams.empty(), "and never wait for each other for ever");
	Check(earned > 150000000 && earned < 450000000, "three trains earn enough to give back 6 million in some years", double(earned) / 100);
	Check(cost > 22000000 && cost < 27000000, "and cost 80,000 a year each", double(cost) / 300);
	Check(t.Balanced(), "no coal appears or disappears");
	(void)mine;
	Check(t.e.companies.at(1).years[t.e.companies.at(1).years.size() - 2].rows[int(Row::EarnTrains)] == earned, "the books say the same as the trains");
}

/** Two lines that cross with switches: from the west to the east on two tracks, with a way to change between them. */
static void TestSignals()
{
	/* One track, two trains, no signals. */
	{
		Line t(1500);
		uint32_t x = t.Buy(t.depot, "Kestrel", "Coal wagon", 4), y = t.Buy(t.depot, "Kestrel", "Coal wagon", 4);
		for (uint32_t id : {x, y}) t.Do(SetOrders{id, {t.To(t.a), t.To(t.b)}});
		bool alone = true;
		std::string why;
		bool fine = t.Run(6000, [&] { alone &= t.T(x).way.empty() || t.T(y).way.empty(); why = t.Status(t.T(x).way.empty() ? x : y); });
		Check(fine && alone && why.find("held by Train") != std::string::npos, "without signals the second waits in the depot: " + why);
	}
	/* A loop in the middle, with path signals at both ends. */
	auto loop = [](Test &t, bool with, std::vector<uint32_t> &ids, uint32_t &a, uint32_t &b) {
		t.Track({-400, 0}, {-250, 0});
		uint32_t pa = t.Track({-250, 0}, {-50, 0});
		t.Track({-50, 0}, {1000, 0});
		uint32_t up = t.Track({1000, 0}, {1400, 0});
		uint32_t down = 0;
		if (with) { t.Swerve({1000, 0}, {1120, 6}); down = t.Track({1120, 6}, {1280, 6}); t.Swerve({1280, 6}, {1400, 0}); }
		t.Track({1400, 0}, {2500, 0});
		uint32_t pb = t.Track({2500, 0}, {2700, 0});
		t.Track({2700, 0}, {2850, 0});
		t.Ready();
		a = t.Platform(pa); b = t.Platform(pb);
		uint32_t da = t.Shed(-400, 0), db = t.Shed(2850, 0);
		t.Signal(up, 280, true); t.Signal(up, 120, false);
		if (with) { t.Signal(down, 158, true); t.Signal(down, 2 + 1.5, false); }
		ids = {t.Buy(da, "Kestrel", "Coal wagon", 6), t.Buy(db, "Kestrel", "Coal wagon", 6)};
		t.Do(SetOrders{ids[0], {t.To(b), t.To(a)}});
		t.Do(SetOrders{ids[1], {t.To(a), t.To(b)}});
	};
	{
		Test t;
		std::vector<uint32_t> ids;
		uint32_t a, b;
		loop(t, true, ids, a, b);
		std::map<uint32_t, int> visits;
		std::map<uint32_t, TrainState> before;
		bool fine = t.Run(4 * YEAR, [&] { for (uint32_t id : ids) { TrainState s = t.T(id).state; visits[id] += s == TrainState::AtStation && before[id] != s; before[id] = s; } });
		Check(fine && t.rail.jams.empty() && visits[ids[0]] > 25 && visits[ids[1]] > 25, "with a loop both pass each other for four years", visits[ids[0]] + visits[ids[1]]);
	}
	{
		Test t;
		std::vector<uint32_t> ids;
		uint32_t a, b;
		loop(t, false, ids, a, b);
		/* Both start at the same time, and meet in the middle where only signals are. */
		int64_t found = 0;
		bool fine = t.Run(20000, [&] { if (!found && !t.rail.jams.empty()) found = t.e.clock.tick; });
		Check(fine && found > 0 && found < 6000 && t.rail.jams.size() == 1 && t.rail.jams[0].trains.size() == 2, "without the loop they stand face to face, and the game finds it after so many ticks", double(found));
		if (!t.rail.jams.empty()) {
			std::printf("      %s\n", t.rail.jams[0].why.c_str());
			Check(t.News(NewsKind::TrainJam) == 1 && t.rail.jams[0].turn, "it tells it once, with a way out");
			uint32_t x = t.rail.jams[0].turn;
			t.Do(TurnTrain{x});
			bool out = t.Run(3000);
			Check(out && t.rail.jams.empty(), "one turns around, and the jam is over");
		}
		/* By themselves, when the player allows it. */
		Test u;
		loop(u, false, ids, a, b);
		u.Do(ChooseTurning{true});
		int most = 0;
		int visits = 0;
		std::map<uint32_t, TrainState> before;
		u.Run(20000, [&] { most = std::max(most, int(u.rail.jams.size())); for (uint32_t id : ids) { visits += u.T(id).state == TrainState::AtStation && before[id] != u.T(id).state; before[id] = u.T(id).state; } });
		Check(visits > 2, "with the setting they turn around by themselves", visits);
	}
	/* A double track with a crossing line at the same height, and a junction. */
	{
		Test t;
		std::vector<uint32_t> shed, st;
		std::vector<uint32_t> e;
		/* Three lines from west to east, and one from south to north over all of them. */
		for (int k = 0; k < 3; k++) {
			double y = k * 30;
			e.push_back(t.Track({-800, y}, {-600, y})); e.push_back(t.Track({-600, y}, {600, y})); e.push_back(t.Track({600, y}, {800, y}));
		}
		uint32_t s0 = t.Track({0, -800}, {0, -600}), s1 = t.Track({0, -600}, {0, 700}), s2 = t.Track({0, 700}, {0, 900});
		t.Ready();
		Check(t.rail.Map()->FoulsOf(s1).size() == 3, "the crossing line meets three others", double(t.rail.Map()->FoulsOf(s1).size()));
		for (int k = 0; k < 3; k++) { st.push_back(t.Platform(e[k * 3])); st.push_back(t.Platform(e[k * 3 + 2])); }
		uint32_t south = t.Platform(s0), north = t.Platform(s2);
		for (int k = 0; k < 3; k++) { t.Signal(e[k * 3 + 1], 560, true); t.Signal(e[k * 3 + 1], 640, false); }
		t.Signal(s1, 580, true); t.Signal(s1, 680, false);
		/* Depots in the ends. */
		for (int k = 0; k < 3; k++) shed.push_back(t.Shed(-800, k * 30));
		shed.push_back(t.Shed(0, -800));
		std::vector<uint32_t> ids;
		for (int k = 0; k < 4; k++) {
			ids.push_back(t.Buy(shed[k], "Kestrel", "Coal wagon", 5));
			t.Do(SetOrders{ids[k], {k < 3 ? t.To(st[k * 2 + 1]) : t.To(north), k < 3 ? t.To(st[k * 2]) : t.To(south)}});
		}
		int together = 0, waits = 0;
		bool fine = t.Run(3 * YEAR, [&] {
			int on = 0;
			for (int k = 0; k < 3; k++) { const RealTrain &x = t.T(ids[k]); double at = t.rail.HeadOf(x).x; on += x.speed > 5 && std::abs(at) < 60; }
			together = std::max(together, on);
			for (uint32_t id : ids) waits += t.T(id).speed == 0 && t.T(id).blocker != 0;
		}, 1);
		Check(fine && together >= 2 && waits > 0, "ways that don't touch are used at the same time, others wait", together);
		Check(t.rail.jams.empty(), "and nobody waits for ever");
	}
	/* Very short distances and a fast train. */
	{
		Settings s = Quiet();
		s[Setting::FirstYear] = 2020;
		Line t(3000, s);
		for (int k = 1; k < 110; k++) t.Signal(t.main, k * 27, true, k % 2 ? SignalKind::Block : SignalKind::Path);
		t.Signal(t.main, 2980, false); // Nobody comes back while another is on the line.
		uint32_t slow = t.Buy(t.depot, "Kestrel") ? 0 : 0;
		(void)slow;
		uint32_t x = t.Buy(t.depot, "Tundra", "Long flat", 20), y = t.Buy(t.depot, "Comet", "Swift coach", 3);
		t.Do(SetOrders{x, {t.To(t.b), t.To(t.a)}}); t.Do(SetOrders{y, {t.To(t.b), t.To(t.a)}});
		double top = 0;
		bool fine = t.Run(12000, [&] { top = std::max(top, t.T(y).speed * 3.6); }, 1);
		Check(fine && top > 90, "a fast train never passes a red signal, also when they stand 27 m apart", top);
	}
	/* Block signals: one train in each piece. Entrance and exit: trains wait outside until a platform is free. */
	{
		Test t;
		t.Track({-400, 0}, {0, 0});
		uint32_t main = t.Track({0, 0}, {1000, 0});
		t.Track({1000, 0}, {1120, 0}); t.Swerve({1000, 0}, {1120, 6});
		uint32_t p1 = t.Track({1120, 0}, {1320, 0}), p2 = t.Track({1120, 6}, {1320, 6});
		uint32_t q1 = t.Track({1320, 0}, {1440, 0}), q2 = t.Swerve({1320, 6}, {1440, 0});
		t.Track({1440, 0}, {2000, 0});
		t.Ready();
		uint32_t a = t.Platform(p1); t.Platform(p2, a);
		uint32_t d = t.Shed(-400, 0), end = t.Shed(2000, 0);
		(void)end;
		uint32_t in = t.Signal(main, 980, true, SignalKind::Entrance);
		t.Signal(main, 500, true, SignalKind::Block);
		uint32_t e1 = t.Signal(q1, 4, true, SignalKind::Exit), e2 = t.Signal(q2, 4, true, SignalKind::Exit);
		std::vector<uint32_t> ids;
		for (int i = 0; i < 4; i++) { ids.push_back(t.Buy(d, "Kestrel", "Coal wagon", 4)); Order home; home.kind = OrderKind::Depot; home.target = end; home.stay = true; t.Do(SetOrders{ids[i], {t.To(a), home}}); }
		/* A train that is stopped behind the exits keeps them red. */
		uint32_t wall = ids[3];
		bool fine = t.Run(1500, [&] { if (t.T(wall).state != TrainState::InDepot) t.T(wall).stopped = true; });
		Check(fine, "block and exit signals keep trains apart");
		(void)in; (void)e1; (void)e2;
		int inside = 0;
		fine = t.Run(9000, [&] { int n = 0; for (uint32_t id : ids) { double x = t.rail.HeadOf(t.T(id)).x; n += x > 1000 && x < 1440; } inside = std::max(inside, n); }, 1);
		int home = 0;
		for (uint32_t id : ids) home += t.T(id).depot == end && t.T(id).state == TrainState::InDepot;
		Check(fine && inside <= 2 && home >= 3, "through a station with entrance and exit signals", home);
	}
}

static void TestCrash()
{
	Line t(1500);
	t.Track({400 + 1500, 0}, {2050, 0});
	t.Ready();
	uint32_t db = t.Shed(2050, 0);
	Hit h = t.net->Nearest({1000, 0}, 3, Kind::Track);
	t.Signal(h.edge, h.s - 20, true); t.Signal(h.edge, h.s + 20, false);
	uint32_t x = t.Buy(t.depot, "Kestrel", "Coach", 4), y = t.Buy(db, "Kestrel", "Coach", 4);
	t.Do(SetOrders{x, {t.To(t.b), t.To(t.a)}}); t.Do(SetOrders{y, {t.To(t.a), t.To(t.b)}});
	Check(!t.Do(PassRed{x}).ok, "a train that does not wait at a signal cannot pass a red one");
	t.Run(5000);
	Check(!t.rail.jams.empty() && t.T(x).speed == 0, "two trains face each other at red signals");
	for (auto &[id, s] : t.st.all) s.rated[Cargo::People].rating = 500;
	t.Do(PassRed{x});
	double fast = 0;
	int64_t when = 0;
	uint32_t before = t.e.companies.at(1).id;
	(void)before;
	for (int i = 0; i < 3000 && !when; i++) { t.Step(); fast = std::max(fast, t.T(x).speed * 3.6); if (!t.rail.wrecks.empty()) when = t.e.clock.tick; }
	Check(fast > 5 && fast < 15.1, "one goes on slowly", fast);
	/* The driver sees the other one on the same track, and stops in front of it. */
	if (!when) {
		Check(t.T(x).speed == 0 && t.Safe(), "the driver sees a train on the same track and stops");
		double gap = t.rail.HeadOf(t.T(y)).x - t.rail.HeadOf(t.T(x)).x;
		Check(gap > 3 && gap < 12, "just in front of it", gap);
		t.Do(TurnTrain{x});
		t.Run(4000);
		Check(t.T(y).state != TrainState::Crashed, "and can still go back");
	}

	/* A crossing: the driver looks ahead, not to the side. */
	Test c;
	c.Track({-400, 0}, {-250, 0});
	uint32_t p1 = c.Track({-250, 0}, {-50, 0}), w = c.Track({-50, 0}, {900, 0}), p2 = c.Track({900, 0}, {1100, 0});
	c.Track({450, -1100}, {450, -900});
	uint32_t v = c.Track({450, -900}, {450, 900}), p3 = c.Track({450, 900}, {450, 1100});
	c.Ready();
	uint32_t a = c.Platform(p1), b = c.Platform(p2), n = c.Platform(p3);
	(void)a;
	uint32_t d1 = c.Shed(-400, 0), d2 = c.Shed(450, -1100);
	c.Signal(w, 480, true); c.Signal(v, 600, true);
	uint32_t g = c.Buy(d1, "Kestrel", "Coach", 4), k = c.Buy(d2, "Kestrel", "Coach", 12);
	c.Do(SetOrders{g, {c.To(b)}}); c.Do(SetOrders{k, {c.To(n)}});
	/* The long one stands still on the crossing. */
	c.Run(8000, [&] { if (c.rail.HeadOf(c.T(k)).y > 60) c.T(k).stopped = true; });
	Check(c.T(g).speed == 0 && c.T(g).blocker == k, "a train waits before a crossing where another one stands");
	const int64_t value = c.rail.ValueOf(c.T(g)) + c.rail.ValueOf(c.T(k));
	for (auto &[id, s] : c.st.all) s.rated[Cargo::People].rating = 500;
	const int64_t sold = c.e.companies.at(1).years.back().rows[int(Row::SoldVehicles)];
	c.Do(PassRed{g});
	for (int i = 0; i < 4000 && c.rail.wrecks.empty(); i++) c.Step();
	Check(c.rail.wrecks.size() == 1, "sent past the red signal it runs into the side of the other");
	if (c.rail.wrecks.empty()) return;
	Wreck r = c.rail.wrecks[0];
	Check(r.speed > 2 && r.speed < 4.3 && r.vehicles == 18 && std::abs(r.p.x - 450) < 8 && r.dead >= 2, "the picture gets the place, the speed, the vehicles and the dead", r.speed);
	Check(c.T(g).state == TrainState::Crashed && c.T(k).state == TrainState::Crashed && c.News(NewsKind::Accident) == 1, "both are wrecks, and it is in the news");
	uint32_t o = c.Buy(d1, "Kestrel", "Coach", 2);
	c.Do(SetOrders{o, {c.To(b)}});
	int64_t from = c.e.clock.tick;
	bool blocked = true;
	bool fine = c.Run(tune::WRECK_TICKS - 5, [&] { blocked &= c.rail.HeadOf(c.T(o)).x < 440; });
	Check(fine && blocked && c.rail.trains.contains(g), "the wreck blocks the track");
	c.Run(4000);
	Check(!c.rail.trains.contains(g) && !c.rail.trains.contains(k) && c.rail.HeadOf(c.T(o)).x > 800 && c.rail.wrecks.empty(), "after a minute it is gone, and trains drive again", double(c.e.clock.tick - from));
	Check(value > 0 && c.e.companies.at(1).years.back().rows[int(Row::SoldVehicles)] == sold, "the company gets nothing back");
	int32_t low = 1000;
	for (auto &[id, s] : c.st.all) low = std::min(low, s.boost);
	Check(low < 0, "travellers trust the company less for a while", low);
	Check(c.Balanced(), "nothing appears or disappears");
}

int main(int argc, char **argv)
{
	struct Part_ { const char *name; void (*run)(); };
	static const Part_ parts[] = {{"drive", TestDrive}, {"earn", TestEarn}, {"signals", TestSignals}, {"crash", TestCrash}};
	bool found = false;
	for (const Part_ &p : parts) if (argc < 2 || !std::strcmp(argv[1], p.name)) { p.run(); found = true; }
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures || !found;
}
