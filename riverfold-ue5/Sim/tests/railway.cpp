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
	/** Another kind of track, everywhere. */
	void Become(Rail kind)
	{
		auto now = std::make_shared<Network>(*net);
		for (const EdgePtr &e : net->edges) if (e) { auto x = std::make_shared<Edge>(*e); x->rail = kind; now->Replace(x); }
		rail.SetRails(now, rail.Plan());
		net = std::make_shared<Network>(*now);
	}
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
		auto wrecks = [&](uint32_t a, uint32_t b) { return rail.trains.at(a).state == TrainState::Crashed && rail.trains.at(b).state == TrainState::Crashed; };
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
			for (const Body &b : all) if (a.train < b.train && !wrecks(a.train, b.train) && a.to > b.from + 0.01 && a.from < b.to - 0.01) { std::printf("      %s and %s on the same track %u\n", rail.trains.at(a.train).name.c_str(), rail.trains.at(b.train).name.c_str(), edge); return false; }
			for (const Foul &f : rail.Map()->FoulsOf(edge)) if (f.to > a.from + 0.01 && f.from < a.to - 0.01) if (auto o = on.find(f.other); o != on.end()) for (const Body &b : o->second) if (a.train != b.train && !wrecks(a.train, b.train) && b.to > f.other_from + 0.01 && b.from < f.other_to - 0.01) { std::printf("      %s and %s touch beside track %u\n", rail.trains.at(a.train).name.c_str(), rail.trains.at(b.train).name.c_str(), edge); return false; }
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
	Check(jerk < 2.6, "it brakes gently", jerk);
	Check(std::abs(most - (3200 + 148)) < 1, "it stops in the middle of the platform", most);
	Check(t.T(id).cost > 0 && t.e.companies.at(1).years.back().rows[int(Row::RunTrains)] < 0, "it costs money");

	/* Wires and bridges. */
	{
		Settings s = Quiet();
		s[Setting::FirstYear] = 1935;
		Test w(7, s);
		std::vector<uint32_t> all{w.Track({-150, 0}, {0, 0}), w.Track({0, 0}, {200, 0}), w.Track({200, 0}, {2200, 0}), w.Track({2200, 0}, {2400, 0})};
		w.Ready();
		uint32_t a = w.Platform(all[1]), b = w.Platform(all[3]), d = w.Shed(-150, 0);
		Check(!w.Do(BuyTrain{d, {Test::Model("Bluebell")}, 0}).ok, "an electric engine needs wires");
		auto wires = [&](size_t count) {
			auto now = std::make_shared<Network>(*w.net);
			for (size_t i = 0; i < count; i++) {
				auto x = std::make_shared<Edge>(*now->GetEdge(all[i]));
				x->rail = Rail::Electric;
				if (i == 2) { x->bridge_kind = BridgeKind::Timber; for (size_t k = 400; k < 500; k++) x->bridge[k] = uint8_t(Bed::Bridge); }
				now->Replace(x);
			}
			w.rail.SetRails(now, w.rail.Plan());
			w.net = std::make_shared<Network>(*now);
		};
		wires(3);
		uint32_t y = w.Buy(d, "Bluebell", "Coach", 3);
		w.Do(SetOrders{y, {w.To(a), w.To(b)}});
		w.Run(3000);
		Check(w.T(y).trouble == RealTrain::Trouble::NoWay && w.Status(y).find("No way") == 0, "and finds no way where they end");
		wires(4);
		double on = 0, before = 0;
		const double limit = SpecOf(BridgeKind::Timber).speed / 3.6;
		bool fine = w.Run(9000, [&] { const RealTrain &t = w.T(y); if (t.order != 1 || t.way.empty() || t.flipped) return; double x = w.rail.HeadOf(t).x; if (x > 1000 && x < 1190 + t.made.length) on = std::max(on, t.speed); if (x > 500 && x < 900) before = std::max(before, t.speed); });
		Check(fine && on <= limit + 0.01 && on > limit - 1 && before > limit + 1, "it keeps to the limit of a bridge until its last wagon has left it", on * 3.6);
	}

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
	std::printf("      with four wagons %.1f km/h\n", slow[0]);
	Check(slow[0] > 20 && slow[1] < 20 && slow[1] > 3, "twenty full wagons almost stop on a hill of up to 3%, and four do not", slow[1]);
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
	/* Two tracks become one. The first train takes the junction from far away, because no signal stands closer. Two others queue up on the short track. */
	{
		Test t;
		const uint32_t west = t.Track({-3000, 0}, {0, 0}), near_one = t.Track({-1200, 20}, {-300, 20});
		t.Swerve({-300, 20}, {0, 0});
		const uint32_t last = t.Track({0, 0}, {600, 0}), end = t.Platform(last, 0, 350, 550), other = t.Platform(last, 0, 100, 250), a = t.Platform(west, 0, 0, 150), b = t.Platform(near_one, 0, 0, 100);
		t.Ready();
		const uint32_t sheds[2] = {t.Shed(-3000, 0), t.Shed(-1200, 20)};
		t.Signal(west, 160, true); t.Signal(near_one, 450, true); t.Signal(near_one, 850, true);
		const uint32_t first = t.Buy(sheds[0], "Kestrel", "Coach", 2), second = t.Buy(sheds[1], "Kestrel", "Coach", 2), third = t.Buy(sheds[1], "Kestrel", "Coach", 2);
		for (uint32_t id : {second, third}) t.Do(RunTrain{id, false});
		for (uint32_t id : {first, second, third}) t.Do(SetOrders{id, {t.To(end), t.To(id == first ? a : b)}});
		t.Run(600);
		for (uint32_t id : {second, third}) { t.Do(RunTrain{id, true}); t.Run(400); }
		std::string why;
		for (int i = 0; i < 1500 && why.find("queue") == std::string::npos; i++) { t.Step(); why = t.rail.QueueText(t.T(third)); }
		const std::string name = t.T(first).name, far = name + " is still ";
		Check(why.rfind("The queue begins behind " + name + ". " + far, 0) == 0 && why.find("Another signal") != std::string::npos, "the third in a queue knows who is at the front, and that a signal is missing: " + why);
		why = t.rail.QueueText(t.T(second));
		Check(why.rfind(far, 0) == 0, "the second too: " + why);
		Check(t.rail.QueueText(t.T(first)).empty(), "the first one has nothing to say");
		/* The one at the front holds up the one behind it, when that goes to another place. */
		auto held = [&](uint32_t id) { Place p = t.Here(); return t.rail.HoldText(t.T(id), Railway::Scene{t.e, t.st, p}); };
		t.Do(RunTrain{first, false}); // It keeps the junction.
		t.Run(tune::HOLD_TICKS * 2);
		Check(t.T(second).speed == 0 && t.T(third).speed == 0 && held(second).empty(), "trains to the same place queue up without advice");
		t.Do(SetOrders{third, {t.To(other), t.To(b)}});
		t.Run(tune::HOLD_TICKS * 2);
		Check(held(second).find(t.T(third).name) != std::string::npos && held(third).empty() && held(first).empty(), "it holds up one to another place: " + held(second));
	}
	/* One line crosses eight busy ones on the level. All of them are seldom free together, so who has waited longest must go first. */
	{
		Test t;
		std::vector<uint32_t> ids;
		auto shuttle = [&](Vec2 from, Vec2 to) {
			const Vec2 way = (to - from).Unit() * 200;
			t.Track(from - way, from);
			const uint32_t track = t.Track(from, to), one = t.Platform(track, 0, 0, 150), two = t.Platform(track, 0, (to - from).Length() - 150);
			t.Ready();
			ids.push_back(t.Buy(t.Shed((from - way).x, (from - way).y), "Kestrel", "Coach", 2));
			t.Do(SetOrders{ids.back(), {t.To(one), t.To(two)}});
		};
		for (int i = 0; i < 8; i++) shuttle({-900.0 - 170 * i, i * 30.0}, {900, i * 30.0});
		shuttle({0, -400}, {0, 620});
		int64_t longest = 0;
		const bool fine = t.Run(24000, [&] { const RealTrain &x = t.T(ids.back()); if (x.speed == 0 && x.waiting_since >= 0) longest = std::max(longest, t.e.clock.tick - x.waiting_since); });
		Check(fine && t.rail.jams.empty() && longest > tune::HOLD_TICKS && longest < tune::HOLD_TICKS * 4, "at crossings no train waits for ever", double(longest) / 20);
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
		for (uint32_t id : ids) std::printf("      %s: %s at %.0f, visits %d\n", t.T(id).name.c_str(), t.Status(id).c_str(), t.rail.HeadOf(t.T(id)).x, visits[id]);
		Check(fine && t.rail.jams.empty() && visits[ids[0]] > 15 && visits[ids[1]] > 15, "with a loop both pass each other for four years", visits[ids[0]] + visits[ids[1]]);
	}
	{
		Test t;
		std::vector<uint32_t> ids;
		uint32_t a, b;
		loop(t, false, ids, a, b);
		/* Both start at the same time, and meet in the middle where only signals are. */
		int64_t found = 0;
		bool fine = t.Run(20000, [&] { if (!found && !t.rail.jams.empty()) found = t.e.clock.tick; });
		Check(fine && found > 0 && found < 9000 && t.rail.jams.size() == 1 && t.rail.jams[0].trains.size() == 2, "without the loop they stand face to face, and the game finds it after so many ticks", double(found));
		if (!t.rail.jams.empty()) {
			for (uint32_t id : ids) std::printf("      %s: %s at %.0f flipped %d head %.1f claim %.1f\n", t.T(id).name.c_str(), t.Status(id).c_str(), t.rail.HeadOf(t.T(id)).x, t.T(id).flipped, t.T(id).head, t.T(id).claim);
			std::printf("      %s\n", t.rail.jams[0].why.c_str());
			Check(t.News(NewsKind::TrainJam) == 1 && t.rail.jams[0].turn, "it tells it once, with a way out");
			uint32_t x = t.rail.jams[0].turn;
			t.Do(SolveJam{x});
			bool out = t.Run(3000);
			Check(out && t.rail.jams.empty(), "one goes back, and the jam is over");
		}
		/* When nobody solves it, the news says so each year, and how many wait behind them. */
		{
			Test v;
			std::vector<uint32_t> two;
			uint32_t from, to;
			loop(v, false, two, from, to);
			bool stays = v.Run(7000);
			const uint32_t third = v.Buy(v.rail.Plan()->depots.begin()->first, "Kestrel", "Coal wagon", 2);
			v.Do(UseOrders{third, two[0], true});
			stays &= v.Run(1000);
			const int first = v.News(NewsKind::TrainJam);
			const bool still = v.Run(2 * YEAR);
			std::string last;
			for (const News &n : v.e.news) if (n.kind == NewsKind::TrainJam) last = n.text;
			std::printf("      %s: %s\n      %s\n", v.T(third).name.c_str(), v.Status(third).c_str(), last.c_str());
			Check(stays && still && first == 1 && v.News(NewsKind::TrainJam) == 3, "a jam that nobody solves is told once a year", v.News(NewsKind::TrainJam));
			Check(last.find("for 2 years. One more train waits behind them.") != std::string::npos, "and how long it lasts, and how many wait behind");
			/* Trains without any cargo cost money. Two of them have the same orders. */
			int told = 0;
			for (const News &n : v.e.news) if (n.kind == NewsKind::TrainLoss) { told++; last = n.text; }
			std::printf("      %s\n", last.c_str());
			Check(told > 0 && last.find("The worst line is ") != std::string::npos && last.find(": 2 trains, with ") != std::string::npos, "each year the news names the line that loses the most", told);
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
			for (uint32_t id : ids) waits += t.T(id).blocker != 0;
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
	uint32_t g = c.Buy(d1, "Kestrel", "Coach", 4, false), k = c.Buy(d2, "Kestrel", "Coach", 12);
	c.Do(SetOrders{g, {c.To(b)}}); c.Do(SetOrders{k, {c.To(n)}});
	/* The long one stands still on the crossing. */
	c.Run(4000, [&] { if (c.rail.HeadOf(c.T(k)).y > -200) c.T(k).stopped = true; });
	c.Do(RunTrain{g, true});
	c.Run(4000);
	for (uint32_t id : {g, k}) std::printf("      %s: %s at %.0f, %.0f\n", c.T(id).name.c_str(), c.Status(id).c_str(), c.rail.HeadOf(c.T(id)).x, c.rail.HeadOf(c.T(id)).y);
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

/** Where a train is in its round: counts visits of each station. */
struct Visits {
	std::map<uint32_t, TrainState> before;
	std::map<uint32_t, std::vector<uint32_t>> all;
	void operator()(const Test &t) { for (auto &[id, x] : t.rail.trains) { if (x.state == TrainState::AtStation && before[id] != x.state) all[id].push_back(x.caller.station); before[id] = x.state; } }
};

static void TestOrders()
{
	/* Depot, three stations in a row, each with two tracks, and a depot at the far end. */
	struct Row_ : Test {
		uint32_t s[3], d1, d2;
		uint32_t p[3][2];
		explicit Row_(Settings set = Quiet()) : Test(7, set)
		{
			Track({-200, 0}, {0, 0});
			for (int k = 0; k < 3; k++) {
				double x = k * 1500;
				Track({x, 0}, {x + 120, 0}); p[k][0] = Track({x + 120, 0}, {x + 320, 0}); Track({x + 320, 0}, {x + 440, 0});
				Swerve({x, 0}, {x + 120, 6}); p[k][1] = Track({x + 120, 6}, {x + 320, 6}); Swerve({x + 320, 6}, {x + 440, 0});
				Track({x + 440, 0}, {x + 1500, 0});
			}
			Track({4500, 0}, {4700, 0});
			Ready();
			for (int k = 0; k < 3; k++) { s[k] = Platform(p[k][0]); Platform(p[k][1], s[k]); }
			d1 = Shed(-200, 0); d2 = Shed(4700, 0);
			for (int k = 0; k < 3; k++) for (double y : {0.0, 6.0}) for (bool f : {true, false}) { Hit h = net->Nearest({k * 1500 + (f ? 323.0 : 117.0), y}, 3, Kind::Track); Signal(h.edge, h.s, f); }
		}
	};
	{
		Row_ t;
		uint32_t x = t.Buy(t.d1, "Kestrel", "Coal wagon", 6);
		/* Stops at all stations on the way, and passes one without stopping. */
		Order far = t.To(t.s[2]);
		far.calls = true;
		Order via = t.To(t.s[1]);
		via.pass = true;
		t.Do(SetOrders{x, {far, via, t.To(t.s[0])}});
		Visits v;
		bool fine = t.Run(16000, [&] { v(t); });
		const auto &all = v.all[x];
		Check(fine && all.size() >= 6 && all[0] == t.s[0] && all[1] == t.s[1] && all[2] == t.s[2] && all[3] == t.s[0] && all[4] == t.s[1] && all[5] == t.s[2], "it stops at every station on the way out, and at none on the way back", double(all.size()));
		/* Another order at once. */
		t.Do(SetOrders{x, {t.To(t.s[0]), t.To(t.s[2])}});
		t.Do(SkipTo{x, 1});
		Check(t.T(x).order == 1 && !t.Do(SkipTo{x, 5}).ok, "the player can jump to another order");
		/* A chosen platform, and its near and far end. */
		Order near = t.To(t.s[0]);
		for (auto &[id, b] : t.st.Plan()->berths) if (b.edge == t.p[0][1]) near.berth = id;
		near.place = 0;
		Order end = t.To(t.s[2]);
		end.place = 2;
		t.Do(SetOrders{x, {near, end}});
		double at_near = 0, at_far = 0, side = 0;
		t.Run(12000, [&] { const RealTrain &r = t.T(x); if (r.state != TrainState::AtStation) return; Vec3 p = t.rail.HeadOf(r); if (r.caller.station == t.s[0]) { at_near = p.x; side = p.y; } else at_far = p.x; });
		double length = t.T(x).made.length;
		Check(std::abs(at_far - 3320) < 0.1 && std::abs(at_near - (320 - length)) < 0.1 && side > 5.9, "at the far end, at the near end, and at the platform that was chosen", at_far);
	}
	{
		/* Five trains with one list. A depot order for one is for all. */
		Row_ t;
		uint32_t x = t.Buy(t.d1, "Kestrel", "Coal wagon", 4);
		t.Do(SetOrders{x, {t.To(t.s[0]), t.To(t.s[1])}});
		std::vector<uint32_t> ids{x};
		for (int i = 0; i < 2; i++) { ids.push_back(t.Do(CopyTrain{x, 0, true}).id); t.Do(RunTrain{ids.back(), true}); }
		uint32_t own = t.Do(CopyTrain{x, 0, false}).id;
		Check(t.rail.lists.size() == 2 && t.T(own).list != t.T(x).list && t.rail.lists.at(t.T(own).list).orders.size() == 2, "a copy has a list of its own, unless it shares");
		t.Run(4000);
		Order shed;
		shed.kind = OrderKind::Depot; shed.target = t.d1; shed.stay = true;
		std::vector<Order> o = t.rail.lists.at(t.T(x).list).orders;
		o.push_back(shed);
		t.Do(SetOrders{ids[2], o});
		bool fine = t.Run(16000);
		int home = 0;
		for (uint32_t id : ids) home += t.T(id).state == TrainState::InDepot && t.T(id).stopped;
		Check(fine && home == 3 && t.News(NewsKind::TrainWaits) == 3, "a depot order for one brings all of them there", home);
		uint32_t list = t.T(x).list;
		t.Do(UseOrders{ids[1], 0});
		Check(t.T(ids[1]).list != list && t.rail.lists.at(t.T(ids[1]).list).orders == o, "one that leaves the list keeps a copy");
		t.Do(SellCars{own}); 
		Check(!t.rail.trains.contains(own) && t.rail.lists.size() == 2, "a list without trains disappears", double(t.rail.lists.size()));
	}
	{
		/* Questions. */
		Row_ t;
		uint32_t x = t.Buy(t.d1, "Kestrel", "Coal wagon", 4);
		Order q1, q2;
		q1.kind = q2.kind = OrderKind::If;
		q1.ask = q2.ask = Ask::Always;
		q1.jump = 1; q2.jump = 0;
		Answer a = t.Do(SetOrders{x, {q1, q2}});
		t.Run(500);
		Check(a.message.find("never arrive") != std::string::npos || !a.message.empty(), "the player hears of orders that make no sense: " + a.message);
		Check(t.T(x).state == TrainState::InDepot && t.Status(x) == "Its orders never arrive anywhere.", "two questions that point at each other: the train stands still");
		/* Less than half full: go on to the third station too. */
		Order ask;
		ask.kind = OrderKind::If; ask.ask = Ask::Full; ask.less = false; ask.value = 50; ask.jump = 3;
		t.Do(SetOrders{x, {t.To(t.s[0]), ask, t.To(t.s[1]), t.To(t.s[2])}});
		Visits v;
		t.Run(15000, [&] { v(t); });
		std::printf("      "); for (uint32_t k : v.all[x]) std::printf("%u ", k); std::printf("of %u %u %u\n", t.s[0], t.s[1], t.s[2]);
		bool all = false;
		for (size_t i = 0; i + 2 < v.all[x].size(); i++) all |= v.all[x][i] == t.s[0] && v.all[x][i + 1] == t.s[1] && v.all[x][i + 2] == t.s[2];
		Check(all, "an empty train goes to the second station", double(v.all[x].size()));
		t.Add(Works::CoalMine, 220, 200);
		Order full = t.To(t.s[0], Loading::FullAll);
		t.Do(SetOrders{x, {full, ask, t.To(t.s[1]), t.To(t.s[2], Loading::Available, Unloading::Keep)}});
		v.all.clear();
		t.Run(30000, [&] { v(t); });
		int skipped = 0;
		for (size_t i = 0; i + 1 < v.all[x].size(); i++) skipped += v.all[x][i] == t.s[0] && v.all[x][i + 1] == t.s[2];
		Check(skipped > 0 && Stations::FullOf(t.T(x).holds) == 100, "a full one leaves it out", skipped);
	}
	{
		/* A station that is taken away. */
		Row_ t;
		uint32_t x = t.Buy(t.d1, "Kestrel", "Coal wagon", 4);
		t.Do(SetOrders{x, {t.To(t.s[0]), t.To(t.s[1]), t.To(t.s[2])}});
		t.Run(2500);
		auto l = std::make_shared<Layout>(*t.st.Plan());
		std::erase_if(l->berths, [&](auto &b) { return b.second.station == t.s[1]; });
		l->owners.erase(t.s[1]);
		const int before = t.News(NewsKind::TrainOrders);
		t.st.SetLayout(l, t.e, t.Here());
		Visits v;
		bool fine = t.Run(9000, [&] { v(t); });
		bool both = false;
		for (size_t i = 0; i + 1 < v.all[x].size(); i++) both |= v.all[x][i] == t.s[2] && v.all[x][i + 1] == t.s[0];
		Check(fine && both && t.News(NewsKind::TrainOrders) == before + 1, "without its station it goes on to the next, and there is one message", double(v.all[x].size()));
		Check(!t.Do(SetOrders{x, {t.To(t.s[0])}}, 2).ok, "another company cannot change it");
		Check(t.Do(SetOrders{x, {t.To(t.s[0])}}).message == "There is only one stop.", "only one stop is odd");
	}
}

static void TestTimes()
{
	Settings s = Quiet();
	Test t(5, s);
	/* A double track with a loop at both ends, so that trains follow each other all the way. */
	t.Track({-300, 0}, {0, 0});
	uint32_t p1 = t.Track({0, 0}, {200, 0}), o1 = t.Track({200, 0}, {2000, 0}), p2 = t.Track({2000, 0}, {2200, 0});
	uint32_t c1 = t.Lay(Path::Bend({2200, 0}, {1, 0}, {2200, 240}), {2200, 0}, {2200, 240}, 50, 50);
	uint32_t o2 = t.Lay(Path::Straight({2200, 240}, {0, 240}), {2200, 240}, {0, 240}, 50, 50);
	t.Lay(Path::Bend({0, 240}, {-1, 0}, {0, 0}), {0, 240}, {0, 0}, 50, 50);
	(void)c1;
	t.Ready();
	uint32_t a = t.Platform(p1), b = t.Platform(p2);
	uint32_t d = t.Shed(-300, 0);
	for (int k = 1; k < 9; k++) t.Signal(o1, k * 200, true, SignalKind::Path, true);
	for (int k = 0; k < 11; k++) t.Signal(o2, 30 + k * 200, true, SignalKind::Path, true);
	{ Hit h = t.net->Nearest({-10, 0}, 2, Kind::Track); t.Signal(h.edge, h.s, true); }
	uint32_t x = t.Buy(d, "Kestrel", "Coach", 3);
	t.Do(SetOrders{x, {t.To(a), t.To(b)}});
	t.Run(4000);
	t.Do(FillTimes{x, true});
	bool fine = true;
	for (int i = 0; i < 40 && t.T(x).fill; i++) fine &= t.Run(500);
	const std::vector<Order> &o = t.rail.lists.at(t.T(x).list).orders;
	Check(fine && !t.T(x).fill && o[0].travel > 1000 && o[1].travel > 1000 && o[0].stand > 0 && o[1].stand > 0, "one round fills in the timetable", o[0].travel);
	/* Only the rides: the waiting times that somebody chose stay. */
	{
		const std::vector<Order> measured = o;
		std::vector<Order> own = o;
		own[0].travel = own[1].travel = 77; own[0].stand = 500; own[1].stand = 600;
		t.Do(SetOrders{x, own});
		t.Do(FillTimes{x, true, true});
		for (int i = 0; i < 60 && t.T(x).fill; i++) fine &= t.Run(500);
		Check(fine && !t.T(x).fill && o[0].travel > 1000 && o[1].travel > 1000 && o[0].stand == 500 && o[1].stand == 600, "measuring only the rides keeps the waiting times", o[0].stand);
		t.Do(SetOrders{x, measured});
	}
	/* With some reserve it waits until it is time. */
	std::vector<Order> with = o;
	with[0].travel += 200; with[1].stand += 100;
	t.Do(SetOrders{x, with});
	std::vector<int64_t> leaves;
	TrainState before = t.T(x).state;
	auto watch = [&] { TrainState now = t.T(x).state; if (before == TrainState::AtStation && now != before && t.T(x).order == 1) leaves.push_back(t.e.clock.tick); before = now; };
	t.Run(40000, watch);
	int64_t round = with[0].travel + with[0].stand + with[1].travel + with[1].stand, off = 0;
	for (size_t i = 2; i < leaves.size(); i++) off = std::max<int64_t>(off, std::abs(leaves[i] - leaves[i - 1] - round));
	std::printf("      round %lld: %d %d %d %d\n", (long long)round, with[0].travel, with[0].stand, with[1].travel, with[1].stand);
	Check(leaves.size() >= 4 && off <= 20, "then it leaves at the same time in each round", double(off));
	/* Late: it is held up, leaves at once, and makes up for it with the reserve. */
	int32_t worst = 0;
	for (int i = 0; i < 600; i++) { t.T(x).stopped = true; t.Step(); }
	t.Do(RunTrain{x, true});
	t.Run(3000, [&] { worst = std::max(worst, t.T(x).late); });
	int32_t later = worst;
	t.Run(30000, [&] { later = t.T(x).late; });
	Check(worst > 200 && later <= 0, "a late train makes up for lost time", later);
	/* Five trains with even distances. */
	for (int i = 0; i < 4; i++) { uint32_t y = t.Do(CopyTrain{x, 0, true}).id; t.Do(RunTrain{y, true}); }
	std::vector<Order> plain{t.To(a), t.To(b)};
	t.Do(SetOrders{x, plain});
	t.Do(Spacing{x, 2000, 0});
	std::vector<int64_t> times;
	std::map<uint32_t, TrainState> was;
	fine = t.Run(40000, [&] { for (auto &[id, r] : t.rail.trains) { if (was[id] == TrainState::AtStation && r.state != TrainState::AtStation && r.order == 1) times.push_back(t.e.clock.tick); was[id] = r.state; } });
	int64_t least = 1e9, most = 0;
	for (size_t i = times.size() / 2; i < times.size(); i++) { least = std::min(least, times[i] - times[i - 1]); most = std::max(most, times[i] - times[i - 1]); }
	Check(fine && times.size() > 18 && least > 1950 && most < 2050, "five trains come at even times, 100 seconds apart", double(most));
	Place pl = t.Here();
	auto board = t.rail.BoardOf(b, Railway::Scene{t.e, t.st, pl}, 5);
	bool sorted = board.size() == 5;
	for (size_t i = 0; i + 1 < board.size(); i++) sorted &= board[i].tick <= board[i + 1].tick;
	Check(sorted, "a board shows the next arrivals and departures", double(board.size()));
	/* A highest speed. */
	plain[1].most_kmh = 40;
	t.Do(Spacing{x, 0, 0});
	t.Do(SetOrders{x, plain});
	t.Run(3000);
	double top = 0;
	t.Run(6000, [&] { for (auto &[id, r] : t.rail.trains) if (r.order == 1 && r.state == TrainState::Driving && t.rail.HeadOf(r).x > 800 && t.rail.HeadOf(r).y < 10) top = std::max(top, r.speed * 3.6); });
	Check(top > 38 && top <= 40.1, "a highest speed on the way to an order", top);
}

static void TestYard()
{
	/* The depot leads away from the first station. A new train turns just outside it, not at the other end of the line. */
	{
		Test t;
		const uint32_t one = t.Track({-200, 0}, {0, 0}), line = t.Track({0, 0}, {420, 0}), far = t.Track({420, 0}, {4000, 0}), two = t.Track({4000, 0}, {4200, 0});
		t.Track({200, 10}, {250, 10}); t.Swerve({250, 10}, {420, 0});
		t.Ready();
		const uint32_t a = t.Platform(one), b = t.Platform(two), depot = t.Shed(200, 10);
		(void)line;
		const uint32_t first = t.Buy(depot, "Kestrel", "Coach", 2);
		t.Do(SetOrders{first, {t.To(a, Loading::FullAny), t.To(b)}});
		double most = 0;
		const bool fine = t.Run(4000, [&] { if (!t.T(first).way.empty()) most = std::max(most, t.rail.HeadOf(t.T(first)).x); });
		Check(fine && t.T(first).state == TrainState::AtStation && most < 520, "a train turns just outside its depot when its first station lies behind it", most);
		/* The platform is taken: the next one waits inside, and doesn't leave for the far end. */
		const uint32_t second = t.Buy(depot, "Kestrel", "Coach", 2);
		t.Do(SetOrders{second, {t.To(a), t.To(b)}});
		Check(t.Run(3000) && t.T(second).state == TrainState::InDepot && t.T(second).blocker == first, "it stays inside while the platform is taken");
		t.Do(SetOrders{first, {t.To(b, Loading::FullAny), t.To(a)}});
		t.Run(6000);
		const std::string why = t.rail.QueueText(t.T(second));
		Check(t.T(second).state == TrainState::InDepot && why.find("no signal stands between") != std::string::npos, "and it knows why it can't leave when the other is far away: " + why);
		t.Signal(far, 1000, true);
		Check(t.Run(3000) && t.T(second).state != TrainState::InDepot, "with a signal it comes out: " + t.Status(second));
	}
	{
		/* Out of the depot to the platform beside it, where a service is due: the way back is short, the one around over the other station is not. */
		Settings breaks = Quiet();
		breaks[Setting::Breakdowns] = 1;
		Line near_by(3000, breaks);
		const uint32_t x = near_by.Buy(near_by.depot, "Kestrel", "Coal wagon", 2);
		near_by.Do(SetOrders{x, {Test::To(near_by.a), Test::To(near_by.b)}});
		bool out = false, back = false;
		near_by.Run(3000, [&] { const RealTrain &r = near_by.T(x); if (r.state == TrainState::AtStation && !out) { out = true; near_by.T(x).serviced = near_by.e.clock.day - 1000; } back |= out && r.state == TrainState::InDepot; });
		Check(out && back, "a train turns around for a depot just behind it");
	}
	{
		/* Its two stations lie far from the only depot. It goes there when it has waited very long, not before. */
		Settings breaks = Quiet();
		breaks[Setting::Breakdowns] = 1;
		Line far_off(6000, breaks);
		far_off.Track({6400, 0}, {8400, 0});
		const uint32_t end = far_off.Track({8400, 0}, {8600, 0});
		far_off.Ready();
		const uint32_t c = far_off.Platform(end);
		for (int times : {2, tune::LONG_DUE}) {
			const uint32_t x = far_off.Buy(far_off.depot, "Kestrel", "Coal wagon", 2);
			far_off.Do(SetOrders{x, {Test::To(far_off.b), Test::To(c)}});
			bool out = false, back = false;
			far_off.Run(30000, [&] { const RealTrain &r = far_off.T(x); if (r.state == TrainState::AtStation && !out) { out = true; far_off.T(x).serviced = far_off.e.clock.day - tune::DAYS_SERVICE * times; } back |= out && r.state == TrainState::InDepot; if (out && times < tune::LONG_DUE) far_off.T(x).serviced = far_off.e.clock.day - tune::DAYS_SERVICE * times; });
			Check(out && back == (times == tune::LONG_DUE), "a far depot is for a train that has waited very long, times", times);
			far_off.Do(SendToDepot{x, true}); far_off.Run(40000, [&] {}); far_off.Do(SellCars{x, 0, 0});
		}
	}
	Settings s = Quiet();
	s[Setting::FirstYear] = 1954;
	Line t(1500, s);
	/* Putting together. */
	Answer a = t.Do(BuyTrain{t.depot, {Test::Model("Coal wagon"), Test::Model("Coal wagon")}, 0});
	uint32_t w = a.id;
	Check(a.ok && !t.Do(RunTrain{w, true}).ok, "a train without an engine cannot leave");
	uint32_t e = t.Buy(t.depot, "Kestrel", "Grain wagon", 1, false);
	Check(t.Do(MoveCars{w, 0, 2, e, 1, false}).ok && !t.rail.trains.contains(w) && t.T(e).cars.size() == 4 && t.T(e).cars[1].model == Test::Model("Coal wagon"), "wagons move from one train to another");
	Check(t.Do(MoveCars{e, 0, 1, e, 4, true}).ok && t.T(e).cars[3].turned && t.T(e).cars[3].model == 0, "and the engine to the end, turned around");
	Check(t.T(e).holds.size() == 3, "each wagon has its room", double(t.T(e).holds.size()));
	Check(t.Do(Refit{e, Cargo::IronOre, -1}).ok && t.T(e).holds[0].kind == Cargo::IronOre && !t.Do(Refit{e, Cargo::People, -1}).ok, "wagons change for other cargo, when they can");
	Check(!t.Do(BuyTrain{t.depot, std::vector<uint16_t>(44, Test::Model("Coal wagon")), 0}).ok, "there is a longest length");
	const int64_t cash = t.e.companies.at(1).cash;
	Answer sold = t.Do(SellCars{e, 0, 1});
	Check(sold.ok && t.e.companies.at(1).cash > cash && t.T(e).cars.size() == 3, "a sold wagon gives back what it is worth", double(-sold.cost) / 100);
	t.Do(SellCars{e});

	/* Groups and replacement: all Kestrels in a group become Junipers, and keep name, orders and group. */
	uint32_t g = t.Do(MakeGroup{"Coal", 0}).id, inner = t.Do(MakeGroup{"Night", g}).id;
	uint32_t x = t.Buy(t.depot, "Kestrel", "Coal wagon", 6, false), other = t.Buy(t.depot, "Kestrel", nullptr, 0, false);
	t.Do(NameTrain{x, "Old Faithful"});
	t.Do(JoinGroup{x, inner});
	Order shed;
	shed.kind = OrderKind::Depot; shed.target = t.depot;
	t.Do(SetOrders{x, {t.To(t.a), t.To(t.b), shed}});
	t.Do(SetOrders{other, {t.To(t.a), t.To(t.b)}});
	while (t.e.Today().year < 1957) { t.e.clock.tick += 50; t.e.clock.calendar++; }
	Check(!t.Do(ReplaceModel{g, 0, Test::Model("Coal wagon")}).ok, "an engine is not replaced by a wagon");
	Check(t.Do(ReplaceModel{g, 0, Test::Model("Juniper"), false, true}).ok, "a rule for a group");
	Check(t.Do(GroupRun{g, GroupRun::Start}).ok && !t.T(x).stopped && t.T(other).stopped, "a group starts together, with the groups inside it");
	const uint32_t list = t.T(x).list;
	double before = t.T(x).made.length;
	t.Run(9000);
	const RealTrain &r = t.T(x);
	Check(r.cars[0].model == Test::Model("Juniper") && r.name == "Old Faithful" && r.group == inner && r.list == list, "after one round a new engine, with the same name, orders and group");
	Check(r.made.length > before && r.cars.size() == 7, "a longer engine: no wagon goes, because the platforms have room", r.made.length);
	{
		Line full;
		const uint32_t train = full.Buy(full.depot, "Kestrel", "Coal wagon", 18); // 199.5 m, for platforms of 200 m.
		full.Do(SetOrders{train, {full.To(full.a), full.To(full.b)}});
		Check(full.Do(ReplaceModel{0, 0, Test::Model("Badger")}).ok, "a rule for a train as long as its platforms");
		for (int i = 0; i < 40000 && full.T(train).cars[0].model != Test::Model("Badger"); i++) full.Step();
		Check(full.T(train).cars[0].model == Test::Model("Badger") && full.T(train).cars.size() == 18 && full.T(train).made.length <= 200, "the last wagon goes, so that it still fits", full.T(train).made.length);
	}
	Check(t.T(other).cars[0].model == 0, "others keep their engine");
	/* Groups inside groups, and those that stay apart. */
	const uint32_t third = t.Do(MakeGroup{"Third", 0}).id;
	Check(!t.Do(MoveGroup{g, inner}).ok && !t.Do(MoveGroup{g, g}).ok && !t.Do(MoveGroup{g, 9999}).ok && !t.Do(MoveGroup{9999, 0}).ok, "a group doesn't go into itself");
	Check(t.Do(MoveGroup{inner, third}).ok && t.rail.groups.at(inner).parent == third && t.Do(MoveGroup{g, inner}).ok && !t.Do(MoveGroup{third, g}).ok, "a group moves with everything inside");
	Check(t.Do(MoveGroup{g, 0}).ok && t.Do(MoveGroup{inner, g}).ok, "and back");
	t.Do(ChangeGroup{g, "", false, 5});
	Check(t.rail.ColourOf(t.T(x)) == 5 && t.rail.ColourOf(t.T(other)) == -1, "a colour also holds for the groups inside");
	t.Do(ChangeGroup{inner, "", false, 7});
	Check(t.rail.ColourOf(t.T(x)) == 7, "unless they have their own");
	const uint16_t juniper = Test::Model("Juniper"), wagon = Test::Model("Coal wagon"), next = Test::Model("Grain wagon");
	(void)wagon; (void)next;
	t.Do(ReplaceModel{g, 0, 0, true});
	t.Do(ReplaceModel{0, 0, juniper});
	Check(t.rail.RuleOf(1, inner, 0) && t.Do(KeepApart{g, true}).ok && !t.rail.RuleOf(1, inner, 0) && t.rail.RuleOf(1, 0, 0) && t.rail.RuleOf(1, third, 0), "a group apart, and those inside it, stay out of a rule for the company");
	t.Do(ReplaceModel{g, 0, juniper});
	Check(t.rail.RuleOf(1, inner, 0) && t.rail.RuleOf(1, inner, 0)->group == g, "but its own rule holds");
	t.Do(KeepApart{g, false}); t.Do(ReplaceModel{g, 0, 0, true}); t.Do(ReplaceModel{0, 0, 0, true});
	/* The same late. */
	t.T(x).late = 500; t.T(other).late = 300;
	Check(t.Do(ResetLate{x}).ok && t.T(x).late == 0 && t.T(other).late == 300, "on time again");
	const uint32_t twin = t.Do(CopyTrain{x, 0, true}).id;
	if (twin) { t.T(x).late = t.T(twin).late = 77; Check(t.Do(ResetLate{x, true}).ok && t.T(x).late == 0 && t.T(twin).late == 0 && t.T(other).late == 300, "and all with the same orders"); t.Do(SellCars{twin}); } else Check(false, "a twin");

	/* Service and breakdowns. */
	Settings many = Quiet();
	many[Setting::Breakdowns] = 2;
	int broken[2] = {0, 0};
	int32_t least[2] = {1000000, 1000000};
	for (int k = 0; k < 2; k++) {
		Line l(3000, many);
		uint32_t y = l.Buy(l.depot, "Kestrel", "Coal wagon", 4);
		if (k) l.Do(ServiceEvery{y, 3650});
		l.Do(SetOrders{y, {l.To(l.a), l.To(l.b)}});
		TrainState was = TrainState::InDepot;
		l.Run(8 * YEAR, [&] { TrainState now = l.T(y).state; broken[k] += now == TrainState::Broken && was != now; was = now; least[k] = std::min(least[k], l.T(y).reliability); }, 1000);
	}
	Check(broken[0] < broken[1] && broken[1] >= 6, "a train that is never serviced breaks down more often", broken[1]);
	Check(least[0] > 450000 && least[1] < 300000, "service makes it reliable again, and it goes there by itself", least[0] / 10000.0);

	/* Age and renewal. */
	Settings long_ago = Quiet();
	long_ago[Setting::FirstYear] = 1925;
	Line o(1500, long_ago);
	uint32_t y = o.Buy(o.depot, "Kestrel", "Coal wagon", 2);
	Order home;
	home.kind = OrderKind::Depot; home.target = o.depot;
	o.Do(SetOrders{y, {o.To(o.a), o.To(o.b), home}});
	o.Do(Renewal{false, 0});
	for (RailCar &c : o.T(y).cars) c.built -= 24 * 365 - 100;
	const int32_t first = o.T(y).cars[0].built;
	o.Run(9000);
	Check(o.News(NewsKind::TrainOld) == 1 && o.T(y).cars[0].built == first, "an old train is in the news, and goes on");
	Check(AllowedReliability(TrainModels()[0], 1940, 30) < AllowedReliability(TrainModels()[0], 1940, 10), "it becomes less reliable");
	o.Do(Renewal{true, 0});
	o.Run(9000);
	Check(o.T(y).cars[0].built > first && o.T(y).cars[1].built < o.T(y).cars[0].built, "with renewal it gets the same engine new, and the wagons stay");
	/* Some months earlier or later, and rules only for old ones. */
	Check(!o.Do(Renewal{true, 0, 25}).ok && !o.Do(Renewal{true, 0, -25}).ok, "at most two years earlier or later");
	const int32_t life = TrainModels()[o.T(y).cars[0].model].life * 365;
	auto now_with = [&](int32_t age, int32_t months) {
		o.Do(Renewal{true, 0, months});
		o.T(y).cars[0].built = o.e.clock.day - age;
		const int32_t was = o.T(y).cars[0].built;
		o.Run(9000);
		return o.T(y).cars[0].built != was;
	};
	Check(!now_with(life - 200, 0) && now_with(life - 200, -12), "renewed a year before it is too old");
	Check(!now_with(life + 100, 12) && now_with(life + 500, 12), "or a year after");
	o.Do(Renewal{false, 0, 0});
	while (o.e.Today().year < 1957) { o.e.clock.tick += 50; o.e.clock.calendar++; }
	const uint16_t was_model = o.T(y).cars[0].model;
	o.T(y).cars[0].built = o.e.clock.day - 3000;
	Check(o.Do(ReplaceModel{0, was_model, Test::Model("Juniper"), false, true, true}).ok, "a rule for old ones");
	o.Run(9000);
	const bool waits = o.T(y).cars[0].model == was_model;
	o.T(y).cars[0].built = o.e.clock.day - life - 10;
	o.Run(9000);
	Check(waits && o.T(y).cars[0].model == Test::Model("Juniper"), "it waits until the engine is old");
	/* A question about the best that is still possible. */
	std::vector<Order> ask = o.rail.lists.at(o.T(y).list).orders;
	Order best;
	best.kind = OrderKind::If; best.ask = Ask::BestReliability; best.less = true; best.value = 101; best.jump = 0;
	ask.push_back(best);
	Check(o.Do(SetOrders{y, ask}).ok, "best reliability as a question");
	Facts f = o.rail.FactsOf(1, o.e.clock.day);
	Check(f.vehicles == 1 && f.property > 0, "the company knows what its trains are worth", double(f.property) / 100);

	/* Without breakdowns nobody needs a service, but something new still comes. */
	Line n(1000);
	const uint32_t quiet = n.Buy(n.depot, "Kestrel", "Coach", 2);
	n.Do(SetOrders{quiet, {n.To(n.a), n.To(n.b)}});
	int inside = 0;
	n.Run(500);
	int lost = 0;
	for (int i = 0; i < 15000; i++) { n.Step(); inside += n.T(quiet).state == TrainState::InDepot; lost += n.T(quiet).trouble == Unit::Trouble::NoWay; }
	Check(inside == 0, "without breakdowns it stays out of the depot", inside);
	Check(lost == 0, "at the end of the line it turns where it stands, and does not drive on first", lost);
	Check(n.Do(ReplaceModel{0, Test::Model("Kestrel"), Test::Model("Badger")}).ok, "a rule for it");
	int until = 0;
	while (until < 15000 && n.T(quiet).cars[0].model != Test::Model("Badger")) { n.Step(); until++; }
	Check(until < 15000, "it goes there for its new engine", until);
	n.Run(1000);
	for (int i = 0; i < 15000; i++) { n.Step(); inside += n.T(quiet).state == TrainState::InDepot; }
	Check(inside == 0, "and not again", inside);
	Check(!n.Do(GroupRun{0, GroupRun::Renew}).ok && !n.T(quiet).to_depot, "nothing new waits, so nobody is sent");
	n.Do(ReplaceModel{0, Test::Model("Badger"), Test::Model("Kestrel")});
	n.T(quiet).serviced = n.e.clock.day; // By itself it would go only after 200 days.
	Check(n.Do(GroupRun{0, GroupRun::Renew}).ok && n.T(quiet).to_depot, "replace now sends it to a depot");
	for (until = 0; until < 9000 && n.T(quiet).cars[0].model != Test::Model("Kestrel"); until++) n.Step();
	Check(until < 9000, "where its new engine waits", until);
	n.Run(1500);
	Check(n.T(quiet).state != TrainState::InDepot && !n.T(quiet).stopped, "and it goes on with its orders");
}

/** Everything at random, on a railway with many switches. */
static void Prepare(Test &t, std::vector<uint32_t> &st, std::vector<uint32_t> &sheds)
{
	t.Track({-300, 0}, {0, 0}); t.Track({-300, 6}, {-120, 6}); t.Swerve({-120, 6}, {0, 0});
	for (int k = 0; k < 4; k++) {
		double x = k * 1600;
		uint32_t s = 0;
		for (int i = 0; i < 3; i++) {
			double y = i * 6;
			uint32_t in = i ? t.Swerve({x, 0}, {x + 150, y}) : t.Track({x, 0}, {x + 150, y});
			uint32_t p = t.Track({x + 150, y}, {x + 330, y});
			uint32_t out = i ? t.Swerve({x + 330, y}, {x + 480, 0}) : t.Track({x + 330, y}, {x + 480, y});
			(void)in; (void)out;
			t.Ready();
			s = t.Platform(p, s);
		}
		st.push_back(s);
		if (k < 3) t.Track({x + 480, 0}, {x + 1600, 0});
	}
	t.Track({5280, 0}, {5500, 0});
	t.Ready();
	for (int k = 0; k < 4; k++) for (int i = 0; i < 3; i++) for (bool f : {true, false}) { Hit h = t.net->Nearest({k * 1600 + (f ? 334.0 : 146.0), i * 6.0}, 2, Kind::Track); t.Signal(h.edge, h.s, f, i == 2 && k == 1 ? SignalKind::Block : SignalKind::Path); }
	sheds = {t.Shed(-300, 0), t.Shed(-300, 6), t.Shed(5500, 0)};
	t.Add(Works::CoalMine, 240, 200); t.Add(Works::PowerStation, 5000, 200); t.Add(Works::CoalMine, 1840, -200); t.Add(Works::IronMine, 240, -200); t.Add(Works::Steelworks, 5000, -200);
}
static bool Wild(Test &t, Random &r, const std::vector<uint32_t> &st, const std::vector<uint32_t> &sheds, int64_t ticks)
{
	bool fine = true;
	for (int64_t i = 0; i < ticks && fine; i++) {
		t.Step();
		if (i % 13 == 0) fine = t.Safe();
		if (i % 60) continue;
		std::vector<uint32_t> ids;
		for (auto &[id, x] : t.rail.trains) ids.push_back(id);
		const uint32_t what = r.Below(24), pick = r.Below(100000);
		const uint32_t id = ids.empty() ? 0 : ids[pick % ids.size()];
		if (what < 3 && ids.size() < 14) {
			const uint32_t shed = sheds[r.Below(3)], wagons = r.Below(7) + 1;
			uint32_t n = t.Buy(shed, "Kestrel", r.Below(2) ? "Coal wagon" : "Coach", int(wagons));
			std::vector<Order> o;
			const uint32_t count = r.Below(3) + 2;
			for (uint32_t k = 0; k < count; k++) { Order x = Test::To(st[r.Below(4)]); x.calls = r.Below(4) == 0; x.pass = k > 1 && r.Below(4) == 0; x.place = uint8_t(r.Below(3)); x.turn = Side(r.Below(3)); x.any = r.Below(3) == 0; if (x.any && r.Below(3) == 0) x.load = Loading::FullAny; o.push_back(x); }
			t.Do(SetOrders{n, o});
		} else if (!id) continue;
		else if (what == 3) t.Do(RunTrain{id, r.Below(3) != 0});
		else if (what == 4) t.Do(TurnTrain{id});
		else if (what == 5) t.Do(SendToDepot{id, r.Below(2) == 0});
		else if (what == 6) t.Do(SkipTo{id, -1});
		else if (what == 7 && ids.size() < 14) t.Do(CopyTrain{id, sheds[r.Below(3)], r.Below(2) == 0});
		else if (what == 8) t.Do(SellCars{id});
		else if (what == 9) { const uint32_t from = ids[r.Below(uint32_t(ids.size()))]; t.Do(UseOrders{id, from, r.Below(2) == 0}); }
		else if (what == 10) { const uint32_t from = r.Below(4); const uint32_t count = r.Below(3) + 1; t.Do(MoveCars{id, int32_t(from), int32_t(count), 0, 0, r.Below(2) == 0}); }
		else if (what == 11) t.Do(FillTimes{id, true});
		else if (what == 12) t.Do(Spacing{id, int32_t(r.Below(3) * 500), 0});
		else if (what == 13) { const bool back = r.Below(2) == 0; t.Do(ReplaceModel{0, Test::Model(back ? "Badger" : "Kestrel"), Test::Model(back ? "Kestrel" : "Badger")}); t.Do(GroupRun{0, GroupRun::Renew}); t.Do(ReplaceModel{0, Test::Model(back ? "Badger" : "Kestrel"), 0, true}); }
		else if (what >= 14) t.Do(RunTrain{id, true});
	}
	return fine && t.Balanced();
}

static void TestWild()
{
	int64_t all = 0;
	for (int seed = 1; seed <= 8; seed++) {
		Settings s = Quiet();
		s[Setting::Breakdowns] = 2;
		Test t(uint64_t(seed), s);
		std::vector<uint32_t> st, sheds;
		Prepare(t, st, sheds);
		t.Do(ChooseTurning{true});
		Random r{uint64_t(seed) * 77};
		double begin = Now();
		bool fine = Wild(t, r, st, sheds, 60000);
		int64_t made = 0;
		for (int64_t d : t.e.delivered) made += d;
		std::printf("      %d trains, delivered %lld, %.0f ms, worst step %.2f ms\n", int(t.rail.trains.size()), (long long)made, Now() - begin, t.worst);
		all += made;
		Check(fine, "random commands never bring two trains together, seed", seed);
	}
	Check(all > 0, "and some of them deliver something", double(all));
}

static void TestSame()
{
	Settings s = Quiet();
	s[Setting::Breakdowns] = 2;
	Test a(9, s), b(9, s);
	std::vector<uint32_t> st, sheds, st2, sheds2;
	Prepare(a, st, sheds); Prepare(b, st2, sheds2);
	Random ra{5}, rb{5};
	Wild(a, ra, st, sheds, 25000); Wild(b, rb, st, sheds, 25000);
	Check(a.rail.Digest() == b.rail.Digest(), "two computers that do the same have the same trains");
	std::vector<uint8_t> bytes = a.rail.Save();
	Railway damaged(1);
	bool refused = true;
	Random rd{3};
	for (int i = 0; i < 60; i++) { std::vector<uint8_t> x = bytes; const uint32_t at = rd.Below(uint32_t(x.size())); x[at] ^= uint8_t(1 + rd.Below(255)); refused &= !damaged.Restore(x, a.net); }
	Check(refused, "a damaged save is refused");
	Check(b.e.Restore(a.e.Save()) && b.st.Restore(a.st.Save()) && b.rail.Restore(bytes, a.net) && b.rail.Digest() == a.rail.Digest(), "saving and loading gives the same", double(bytes.size()));
	for (int i = 0; i < 25000; i += 60) {
		Wild(a, ra, st, sheds, 60); Wild(b, rb, st, sheds, 60);
		if (a.rail.Digest() == b.rail.Digest() && a.e.Digest() == b.e.Digest() && a.st.Digest() == b.st.Digest()) continue;
		std::printf("      after %d ticks: economy %d, stations %d, trains %d\n", i, a.e.Digest() == b.e.Digest(), a.st.Digest() == b.st.Digest(), a.rail.Digest() == b.rail.Digest());
		for (auto &[id, x] : a.rail.trains) { Hasher p, q; p(std::as_const(x)); if (b.rail.trains.contains(id)) q(std::as_const(b.rail.trains.at(id))); if (p.hash != q.hash) std::printf("      %s: %s | %s\n", x.name.c_str(), a.Status(id).c_str(), b.rail.trains.contains(id) ? b.Status(id).c_str() : "-"); if (p.hash != q.hash && b.rail.trains.contains(id)) { const RealTrain &y = b.rail.trains.at(id); std::printf("        head %.17g %.17g claim %g %g speed %g %g block %g %g / %g %g want %d %d searched %d %d blocker %d %d since %d %d rel %d %d\n", x.head, y.head, x.claim, y.claim, x.speed, y.speed, x.block_x, x.block_y, y.block_x, y.block_y, int(x.want.size()), int(y.want.size()), int(x.searched), int(y.searched), x.blocker, y.blocker, int(x.waiting_since), int(y.waiting_since), x.reliability, y.reliability); } }
		break;
	}
	Check(a.rail.Digest() == b.rail.Digest() && a.e.Digest() == b.e.Digest(), "and every train goes on in the same way");
	std::printf("      digest 0x%016llx\n", (unsigned long long)a.rail.Digest());
	constexpr uint64_t EXPECTED = 0xea00fb9b20d10591;
	Check(a.rail.Digest() == EXPECTED, "the same as on every other computer");
}

/** What came later: names and offers of models, old wagons, forecasts, platforms for one line, tracks of others, sharing cargo. */
static void TestMore()
{
	/* Coal there and iron ore back: the wagons change at the stations. The second train is too long for its platforms. */
	for (int wagons : {6, 16}) {
		Settings s = Quiet();
		s[Setting::TrainLength] = 600;
		Line t(3000, s);
		t.Add(Works::CoalMine, 100, 120); t.Add(Works::Steelworks, 100, -160);
		t.Add(Works::IronMine, 3300, 120); t.Add(Works::PowerStation, 3300, -160);
		const uint32_t id = t.Buy(t.depot, "Kestrel", "Coal wagon", wagons);
		Order there = t.To(t.a, Loading::FullAny), back = t.To(t.b, Loading::FullAny);
		there.refit = Cargo::Coal; back.refit = Cargo::IronOre;
		Check(t.Do(SetOrders{id, {there, back}}).ok, "orders that change the wagons at a station");
		int turns = 0;
		bool pure = true;
		Cargo now = t.T(id).holds[0].kind;
		const bool fine = t.Run(60000, [&] {
			for (auto &[n, works] : t.e.industries) works.in = {}; // Room for a whole train: with less, only the empty wagons change.
			const RealTrain &x = t.T(id);
			for (const Hold &h : x.holds) { pure &= h.kind == x.holds[0].kind; for (const Packet &p : h.load.packets) pure &= p.kind == h.kind; }
			if (x.holds[0].kind != now) { now = x.holds[0].kind; turns++; }
		});
		Check(fine && turns >= 3, std::to_string(wagons) + " wagons change for coal and iron ore in turn", turns);
		Check(pure, "all of them, and nothing stands in the wrong wagon");
		Check(t.Balanced() && t.e.lost[int(Cargo::Coal)] >= 0, "nothing appears or disappears");
		Check(t.e.delivered[int(Cargo::Coal)] > 0 && t.e.delivered[int(Cargo::IronOre)] > 0, "both arrive", double(t.e.delivered[int(Cargo::IronOre)]));
		/* What nobody takes stays aboard, and those wagons stay as they are. */
		Order keep = t.To(t.b, Loading::Available, Unloading::Keep);
		keep.refit = Cargo::IronOre;
		for (int k = 0; k < 5000 && t.T(id).state != TrainState::AtStation; k++) t.Step(); // New orders on the way would make it search again, in the middle of its platform.
		t.Do(SetOrders{id, {there, keep}});
		t.Run(30000);
		Check(t.Balanced() && t.News(NewsKind::TrainLost) == 0, "a full train does not change");
	}
	{
		/* Whatever waits: a coal mine and an iron mine at one end, and who takes both at the other. Nothing ever waits at the far end. */
		Settings s = Quiet();
		s[Setting::TrainLength] = 600;
		for (int wagons : {8, 16}) { // The second train is longer than its platforms.
			Line t(3000, s);
			const uint32_t coal = t.Add(Works::CoalMine, 100, 120); t.Add(Works::IronMine, 100, -160); t.Add(Works::Steelworks, 3300, 120); t.Add(Works::PowerStation, 3300, -160);
			const uint32_t id = t.Buy(t.depot, "Kestrel", "Coal wagon", wagons);
			Order any = t.To(t.a, Loading::FullAll), both = any;
			any.any = both.any = true; both.refit = Cargo::Coal;
			Check(!t.Do(SetOrders{id, {both, t.To(t.b)}}).ok, "one cargo and any cargo together is no order");
			Check(t.Do(SetOrders{id, {any, t.To(t.b)}}).ok, "an order to take whatever waits");
			bool pure = true, mixed = false;
			int64_t paid = 0;
			const bool fine = t.Run(40000, [&] {
				for (auto &[n, works] : t.e.industries) works.in = {};
				const RealTrain &x = t.T(id);
				for (const Hold &h : x.holds) { mixed |= h.kind != x.holds[0].kind; for (const Packet &p : h.load.packets) pure &= p.kind == h.kind; }
				paid = std::max(paid, -t.e.companies.at(1).years.back().rows[int(Row::NewVehicles)]);
			});
			Check(fine && pure && t.Balanced() && std::all_of(t.e.lost.begin(), t.e.lost.end(), [](int64_t n) { return n >= 0; }), "nothing stands in the wrong wagon, and nothing appears or disappears");
			Check(t.e.delivered[int(Cargo::Coal)] > 0 && t.e.delivered[int(Cargo::IronOre)] > 0, std::to_string(wagons) + " coal wagons also bring the ore that waits beside the coal", double(t.e.delivered[int(Cargo::IronOre)]));
			Check(mixed, "one train takes some of each when one alone does not fill it");
			const auto &rated = t.st.all.at(t.a).rated;
			Check(rated.size() == 2 && rated.contains(Cargo::Coal) && rated.contains(Cargo::IronOre), "only what is made there begins to wait", double(rated.size()));
			/* The coal mine closes: an empty train that waits for a full load looks again. */
			t.e.industries.erase(coal);
			const int64_t before = t.e.delivered[int(Cargo::IronOre)];
			const bool on = t.Run(40000, [&] { for (auto &[n, works] : t.e.industries) works.in = {}; });
			Check(on && t.e.delivered[int(Cargo::IronOre)] > before, "without coal it goes on with ore alone", double(t.e.delivered[int(Cargo::IronOre)] - before));
			/* Nobody takes ore there any more. */
			for (auto &[n, works] : t.e.industries) if (works.kind == Works::Steelworks) { t.e.industries.erase(n); break; }
			t.Run(20000);
			const int64_t last = t.e.delivered[int(Cargo::IronOre)];
			t.Run(20000);
			Check(t.e.delivered[int(Cargo::IronOre)] == last, "and what none of its stops takes, it leaves");
		}
	}
	{
		/* Models after their last year. */
		Settings s = Quiet();
		s[Setting::FirstYear] = 1970;
		Line now(3000, s);
		s[Setting::OldModels] = 1;
		Line old(3000, s);
		uint16_t gone = 0xFFFF;
		for (size_t i = 0; i < TrainModels().size() && gone == 0xFFFF; i++) if (TrainModels()[i].engine && TrainModels()[i].until < now.e.Today().year) gone = uint16_t(i);
		Check(gone != 0xFFFF && !now.Do(BuyTrain{now.depot, {gone}, 0}).ok && old.Do(BuyTrain{old.depot, {gone}, 0}).ok, "an old model stays for sale when that is chosen", now.e.Today().year);
	}
	{
		Line t;
		const uint16_t kestrel = t.Model("Kestrel"), comet = t.Model("Comet");
		Check(t.Do(NameModel{kestrel, "Old Faithful"}).ok && t.rail.ModelName(1, kestrel) == "Old Faithful" && t.rail.ModelName(2, kestrel) == "Kestrel", "a company can give a model its own name, and others don't see it");
		Check(!t.Do(NameModel{comet, "Old Faithful"}).ok && !t.Do(NameModel{9999, "x"}).ok, "two models can't have the same name");
		Check(t.Do(BuyTrain{t.depot, {comet}, 0}).message.find("Comet") != std::string::npos && t.Do(NameModel{comet, "Rocket"}).ok && t.Do(BuyTrain{t.depot, {comet}, 0}).message.find("Rocket") != std::string::npos, "messages use the own name");
		Check(t.Do(NameModel{kestrel, ""}).ok && t.rail.ModelName(1, kestrel) == "Kestrel", "an empty name gives the old one back");
		Check(t.Do(HideModel{kestrel, true}).ok && t.rail.Hidden(1, kestrel) && !t.rail.Hidden(2, kestrel) && t.Do(HideModel{kestrel, false}).ok && !t.rail.Hidden(1, kestrel), "models can be hidden, and shown again");
	}
	{
		/* Offers. Years go by until a maker comes. */
		Settings s = Quiet();
		s[Setting::FirstYear] = 1920;
		Line t(400, s);
		const uint32_t x = t.Buy(t.depot, "Kestrel", nullptr, 0, false);
		for (int i = 0; i < 14 * YEAR && !t.rail.OfferFor(1); i++) t.Step();
		const Offer *o = t.rail.OfferFor(1);
		Check(x && o != nullptr, "a maker offers a new model to one company first", t.e.Today().year);
		if (!o) return;
		const uint16_t model = o->model;
		Check(TrainModels()[model].from == t.e.Today().year + 1 && !OnSale(TrainModels()[model], t.e.Today().year), std::string("a year before everybody else: ") + TrainModels()[model].name);
		Check(t.News(NewsKind::VehicleOffer) == 1, "and there is a letter about it");
		const std::vector<uint8_t> saved = t.rail.Save();
		Check(!t.Do(AnswerOffer{model, true}, 2).ok && !t.Do(BuyTrain{t.depot, {model}, 0}).ok, "nobody else can take it, and without an answer it can't be bought");
		Check(t.Do(AnswerOffer{model, true}).ok && t.rail.Sells(1, model, t.e.Today().year) && !t.rail.Sells(2, model, t.e.Today().year), "after a yes this company can buy it, and others can't");
		Check(t.Do(BuyTrain{t.depot, {model}, 0}).ok || TrainModels()[model].needs != Rail::Plain, "and it stands in the depot");
		Check(t.rail.Restore(saved, t.rail.Map()->net) && t.rail.OfferFor(1), "an offer is saved");
		Check(t.Do(AnswerOffer{model, false}).ok, "after a no");
		t.Run(2 * tune::DAY_TICKS);
		Check(!t.rail.OfferFor(1) && t.rail.offers.empty(), "the next company is asked, and here there is none");
		/* Two companies: the other one gets it when the first lets the time go by. */
		t.rail.Restore(saved, t.rail.Map()->net);
		t.T(x).company = 1;
		t.rail.trains.emplace(99999, t.T(x)); t.T(99999).id = 99999; t.T(99999).company = 2;
		t.Run((tune::OFFER_STANDS + 3) * tune::DAY_TICKS);
		Check(!t.rail.OfferFor(1) && t.rail.OfferFor(2), "when it doesn't answer, another company gets the offer");
	}
	{
		/* A fast engine before old wagons. */
		double most[2] = {0, 0};
		for (int k = 0; k < 2; k++) {
			Settings s = Quiet();
			s[Setting::SlowWagons] = k == 0; s[Setting::FirstYear] = 1957;
			Line t(6000, s);
			const uint32_t x = t.Buy(t.depot, "Juniper", "Coal wagon", 3);
			t.Do(SetOrders{x, {t.To(t.b)}});
			t.Run(6000, [&] { most[k] = std::max(most[k], t.T(x).speed * 3.6); }, 100);
		}
		Check(most[0] < 75.1 && most[1] > 100 && most[1] < 110.1, "a setting says whether old wagons slow a fast engine", most[1]);
	}
	{
		/* Two trains on a line without signals: the second waits for the first. */
		Line t(2500);
		const uint32_t x = t.Buy(t.depot, "Kestrel", "Coach", 2);
		t.Do(SetOrders{x, {t.To(t.b, Loading::Nothing, Unloading::Keep), t.To(t.a, Loading::Nothing, Unloading::Keep)}});
		/* Single track with a way out at the far end: a second pair of tracks there. */
		Test w;
		w.Track({-150, 0}, {0, 0});
		const uint32_t m = w.Track({0, 0}, {2000, 0});
		w.Swerve({2000, 0}, {2120, 6}); const uint32_t p2 = w.Track({2120, 6}, {2320, 6});
		w.Track({2000, 0}, {2120, 0}); const uint32_t p1 = w.Track({2120, 0}, {2320, 0});
		w.Ready();
		const uint32_t b = w.Platform(p1); w.Platform(p2, b);
		const uint32_t d = w.Shed(-150, 0);
		w.Signal(m, 100, true);
		w.Signal(m, 1980, true);
		const uint32_t one = w.Buy(d, "Kestrel", "Coach", 2);
		w.Do(SetOrders{one, {w.To(b)}});
		w.Run(200);
		const uint32_t two = w.Buy(d, "Kestrel", "Coach", 2);
		w.Do(SetOrders{two, {w.To(b)}});
		int64_t asked = 0, free = 0;
		int said = -1;
		std::string text;
		w.Run(9000, [&] {
			const RealTrain &q = w.T(two);
			if (!asked && q.blocker == one && q.speed == 0 && q.state == TrainState::Driving) { Place p = w.Here(); said = w.rail.FreeIn(q, Railway::Scene{w.e, w.st, p}); asked = w.e.clock.tick; text = w.Status(two); }
			else if (asked && !free && q.speed > 0) free = w.e.clock.tick;
		});
		const double took = double(free - asked) / 20;
		Check(said > 0 && free > 0 && std::abs(said - took) < 8 + took * 0.5, "a waiting train says when the way will probably be free", said);
		std::printf("      it took %.0f s. %s\n", took, text.c_str());
		Check(text.find("Probably free in") != std::string::npos, "in its window");
		/* Nobody knows how long a full load takes. */
		w.Do(SetOrders{one, {w.To(b, Loading::FullAll)}});
		(void)x;
	}
	{
		/* A platform for one line. */
		Test w;
		w.Track({-150, 0}, {0, 0});
		w.Swerve({0, 0}, {120, 6}); const uint32_t a2 = w.Track({120, 6}, {320, 6});
		w.Track({0, 0}, {120, 0}); const uint32_t a1 = w.Track({120, 0}, {320, 0});
		w.Track({320, 0}, {440, 0}); w.Swerve({320, 6}, {440, 0});
		w.Track({440, 0}, {1440, 0});
		const uint32_t q = w.Track({1440, 0}, {1640, 0});
		w.Ready();
		const uint32_t a = w.Platform(a1), b = w.Platform(q);
		w.Platform(a2, a);
		const uint32_t d = w.Shed(-150, 0);
		uint32_t b1 = 0;
		for (auto &[id, x] : w.st.Plan()->berths) if (x.edge == a1) b1 = id;
		const uint32_t x = w.Buy(d, "Kestrel", "Coach", 2), y = w.Buy(d, "Kestrel", "Coach", 2, false);
		w.Do(SetOrders{x, {w.To(a), w.To(b)}}); w.Do(SetOrders{y, {w.To(a), w.To(b)}});
		Check(!w.Do(KeepPlatform{b1, x}, 2).ok && w.Do(KeepPlatform{b1, y}).ok, "a platform can be kept for one line, only by its owner");
		bool wrong = false, came = false;
		w.Run(15000, [&] { const RealTrain &t = w.T(x); if (t.state == TrainState::AtStation) { wrong |= t.caller.berth == b1; came = true; } });
		Check(came && !wrong, "trains of other lines never stop there");
		w.Do(KeepPlatform{b1, 0});
		wrong = false;
		w.Run(15000, [&] { const RealTrain &t = w.T(x); if (t.state == TrainState::AtStation) wrong |= t.caller.berth == b1; });
		Check(wrong, "and afterwards they do again");
	}
	{
		/* The line of another company. */
		Test w;
		w.Track({-150, 0}, {0, 0});
		const uint32_t p1 = w.Track({0, 0}, {200, 0}), m = w.Track({200, 0}, {2200, 0}), p2 = w.Track({2200, 0}, {2400, 0});
		auto e = std::make_shared<Edge>(*w.net->GetEdge(m));
		e->owner = 2;
		w.net->edges.Change(m) = e;
		w.Ready();
		const uint32_t a = w.Platform(p1), b = w.Platform(p2), d = w.Shed(-150, 0);
		const uint32_t x = w.Buy(d, "Kestrel", "Coach", 2);
		w.Do(SetOrders{x, {w.To(a), w.To(b)}});
		w.Run(4000);
		Check(w.rail.HeadOf(w.T(x)).x <= 200.1 && w.T(x).trouble == Unit::Trouble::NoWay, "a train doesn't use the track of another company");
		Check(!w.Do(LetIn{2, true}, 2).ok && w.Do(LetIn{1, true}, 2).ok, "until that company lets it in");
		bool there = false;
		w.Run(8000, [&] { there |= w.T(x).state == TrainState::AtStation && w.T(x).caller.station == b; });
		const int64_t paid = w.e.companies.at(2).years.back().rows[int(Row::Network)];
		Check(there && paid > 0, "then it drives there, and pays the owner", double(paid) / 100);
		w.Run(20000, [&] { const double at = w.rail.HeadOf(w.T(x)).x; if (at > 900 && at < 1100 && w.rail.Welcome(2, 1)) w.Do(LetIn{1, false}, 2); }, 50);
		const double at = w.rail.HeadOf(w.T(x)).x;
		Check(!w.rail.Welcome(2, 1) && (at < 201 || at > 2199), "who is no longer welcome drives out first", at);
	}
	{
		/* Two trains at one mine. */
		int64_t least[2];
		for (int k = 0; k < 2; k++) {
			Settings s = Quiet();
			s[Setting::SharedLoading] = k;
			Test w(7, s);
			const uint32_t in_way = w.Track({-150, 0}, {0, 0});
			w.Swerve({0, 0}, {120, 6}); const uint32_t a2 = w.Track({120, 6}, {320, 6});
			w.Track({0, 0}, {120, 0}); const uint32_t a1 = w.Track({120, 0}, {320, 0});
			w.Ready();
			const uint32_t a = w.Platform(a1); w.Platform(a2, a);
			const uint32_t d = w.Shed(-150, 0);
			w.Signal(in_way, 145, true);
			w.Add(Works::CoalMine, 220, 180);
			uint32_t ids[2];
			for (uint32_t &id : ids) { id = w.Buy(d, "Kestrel", "Coal wagon", 8); w.Do(SetOrders{id, {w.To(a, Loading::FullAll)}}); w.Run(1200); }
			auto in = [&](uint32_t id) { int64_t n = 0; for (const Hold &h : w.T(id).holds) n += h.load.Amount(); return n; };
			for (int i = 0; i < 60000 && in(ids[0]) < 176 && in(ids[0]) + in(ids[1]) < 120; i++) w.Step();
			least[k] = std::min(in(ids[0]), in(ids[1]));
			std::printf("      %s: %d and %d tonnes\n", k ? "shared" : "in turn", int(in(ids[0])), int(in(ids[1])));
		}
		Check(least[0] < 15 && least[1] > 25, "a setting lets waiting trains share the coal", double(least[1]));
	}
}

/** Signals, depots and waypoints as the player draws them, on the land of the first region. */
static void TestBuild()
{
	{
		/* Undo takes away the newest track, and with it a page of the list. What it crossed must forget it. */
		Test t;
		const uint32_t a = t.Track({0, 0}, {200, 0});
		const auto few = std::make_shared<Network>(*t.net);
		for (int i = 0; i < 140; i++) t.Track({0, 100.0 + 20 * i}, {50, 100.0 + 20 * i});
		t.Track({100, -50}, {100, 50});
		const auto rails = std::make_shared<Rails>();
		const Tracks all(std::make_shared<Network>(*t.net), rails, nullptr), less(few, rails, &all);
		Check(all.Fouled(a, 100) && !less.Fouled(a, 100), "a track forgets the one across it when undo takes that away");
	}
	Test t;
	t.net = std::make_shared<Network>(*Region().Net()); t.houses = *Region().Houses();
	t.rail.SetRails(t.net, t.rail.Plan());
	/* A free place for a new track. */
	uint32_t edge = 0;
	Random r{11};
	Vec2 a, b;
	for (int i = 0; i < 4000 && !edge; i++) {
		const double x = r.Below(16000) - 8000.0;
		const double y = r.Below(16000) - 8000.0;
		Draft d;
		d.kind = Kind::Track; d.ax = Mm(x); d.ay = Mm(y); d.bx = Mm(x + 900); d.by = Mm(y + 100);
		Plan p = MakePlan(Region().land, *t.net, t.houses, d);
		if (!p.ok || p.fresh.size() != 1 || !p.split.empty()) continue;
		a = {x, y}; b = {x + 900, y + 100};
		Test probe;
		probe.net = p.after;
		auto tracks = std::make_shared<const Tracks>(p.after, std::make_shared<const Rails>(), nullptr);
		RailDraft shed;
		shed.tool = RailTool::Depot; shed.ax = d.bx; shed.ay = d.by;
		if (!PlanRails(Place{&Region().land, *p.after, t.houses, t.towns}, tracks, t.st.Plan(), 1, shed).ok) continue;
		edge = p.fresh[0]; t.net = p.after;
	}
	Check(edge != 0, "a track with room for a depot");
	if (!edge) return;
	t.rail.SetRails(t.net, t.rail.Plan());
	auto plan = [&](RailTool tool, Vec2 p, auto change) {
		RailDraft d;
		d.tool = tool; d.ax = d.bx = Mm(p.x); d.ay = d.by = Mm(p.y);
		change(d);
		RailPlan out = PlanRails(t.Here(), t.rail.Map(), t.st.Plan(), 1, d, 95);
		if (out.ok) t.rail.SetRails(t.net, out.rails);
		return out;
	};
	auto none = [](RailDraft &) {};
	const Edge &e = *t.net->GetEdge(edge);
	auto at = [&](double s, double left) { return e.path.At(s) + e.path.Direction(s).Left() * left; };
	RailPlan p = plan(RailTool::Signal, at(300, 3), none);
	const auto &signals = t.rail.Plan()->signals;
	Check(p.ok && t.rail.Plan()->signals.size() == 1 && t.rail.Plan()->signals.begin()->second.forward && p.cost == tune::SIGNAL_PRICE, "a click on the right side: for trains that go along the track");
	(void)signals;
	std::string forms;
	for (int i = 0; i < 5; i++) {
		plan(RailTool::Signal, at(300, 3), none);
		const auto &all = t.rail.Plan()->signals;
		forms += all.size() == 2 ? "=" : all.begin()->second.forward ? all.begin()->second.one_way ? "F" : "f" : all.begin()->second.one_way ? "B" : "b";
	}
	Check(forms == "bFB=f", "more clicks turn it, make it one-way, and make it for both directions: " + forms);
	p = plan(RailTool::Signal, at(300, 3), [](RailDraft &d) { d.kind = SignalKind::Block; });
	Check(p.ok && t.rail.Plan()->signals.begin()->second.kind == SignalKind::Block && p.cost < tune::SIGNAL_PRICE, "another kind without taking it away");
	Check(plan(RailTool::Remove, at(301, 2), none).ok && t.rail.Plan()->signals.empty(), "one click takes it away");
	p = plan(RailTool::Signal, at(50, 2), [&](RailDraft &d) { Vec2 q = at(853, 2); d.drag = true; d.bx = Mm(q.x); d.by = Mm(q.y); d.every = 200; });
	Check(p.ok && p.fresh.size() == 5 && p.cost == 5 * tune::SIGNAL_PRICE, "a row at even distances", double(p.fresh.size()));
	p = plan(RailTool::Signal, at(50, 2), [&](RailDraft &d) { Vec2 q = at(853, 2); d.drag = true; d.bx = Mm(q.x); d.by = Mm(q.y); d.every = 200; d.kind = SignalKind::Block; });
	Check(p.ok && t.rail.Plan()->signals.size() == 5 && p.cost == 5 * tune::SIGNAL_PRICE / 5, "a drag over them changes their kind");
	Check(plan(RailTool::Remove, at(10, 0), [&](RailDraft &d) { Vec2 q = at(860, 0); d.drag = true; d.bx = Mm(q.x); d.by = Mm(q.y); }).ok && t.rail.Plan()->signals.empty(), "and a drag removes them");
	p = plan(RailTool::Signal, at(20, 2), [&](RailDraft &d) { d.fill = true; d.every = 100; });
	Check(p.ok && p.fresh.size() >= 8, "fill this line", double(p.fresh.size()));
	p = plan(RailTool::Depot, e.path.At(e.Length()), none);
	Check(p.ok && p.pads.size() == 1 && t.rail.Plan()->depots.size() == 1, "a depot at the end of the track");
	Check(!plan(RailTool::Depot, e.path.At(e.Length()), none).ok, "not two at the same place");
	Check(OnDepot(*t.rail.Plan(), e.path.At(e.Length()) + e.path.Direction(e.Length()) * 12, 1) && !OnDepot(*t.rail.Plan(), at(100, 0), 1), "nothing can come through it");
	Check(plan(RailTool::Waypoint, at(450, 1), none).ok && !plan(RailTool::Waypoint, at(455, 1), none).ok, "a waypoint, and not two beside each other");
	Check(HoldsRails(*t.rail.Plan(), *t.net, edge), "the track cannot be removed while a depot stands on it");
	Check(!plan(RailTool::Signal, at(300, 40), none).ok, "no signal without a track");

	{
		RailsPtr one = t.rail.Plan();
		plan(RailTool::Remove, at(320, 1), none);
		RailsPtr two = t.rail.Plan();
		RailPlan more = plan(RailTool::Waypoint, at(150, 1), none);
		RailsPtr undone = RailsWithout(t.rail.Plan(), *one, *two);
		Check(more.ok && two->signals.size() + 1 == one->signals.size() && undone && undone->signals.size() == one->signals.size() && undone->waypoints.size() == 2, "undo of one thing keeps what came after it");
		Check(FitsOn(*undone, *t.net) && !RailsWithout(one, *one, *two), "and an undo that no longer fits is refused");
		if (undone) t.rail.SetRails(t.net, undone);
	}

	/* A new switch in the middle: signals stay where they are. */
	std::vector<double> before;
	for (auto &[id, s] : t.rail.Plan()->signals) { Vec2 q = e.path.At(s.s); before.push_back(q.x); }
	auto after = std::make_shared<Network>(*t.net);
	std::vector<uint32_t> made, parts;
	after->Split(edge, {333.0}, made, parts);
	std::map<uint32_t, std::vector<uint32_t>> split{{edge, parts}};
	RailsPtr follow = FollowSplit(t.rail.Plan(), *after, split);
	double off = 0;
	size_t i = 0;
	if (follow) for (auto &[id, s] : follow->signals) off = std::max(off, std::abs(after->GetEdge(s.edge)->path.At(s.s).x - before[i++]));
	Check(follow && off < 0.01 && i == before.size(), "after a track is divided the signals stay where they are", off);
	/* The switch itself: no signal where a waiting train would block the other track. */
	Test w;
	uint32_t in = w.Track({0, 0}, {400, 0}), on = w.Track({400, 0}, {900, 0});
	w.Swerve({400, 0}, {600, 12});
	w.Ready();
	RailDraft d;
	d.ax = Mm(415); d.ay = Mm(1.0);
	RailPlan near = PlanRails(w.Here(), w.rail.Map(), w.st.Plan(), 1, d);
	Check(!near.ok, "not on a switch: " + near.problem);
	d.ax = Mm(560); d.ay = Mm(1);
	RailPlan behind = PlanRails(w.Here(), w.rail.Map(), w.st.Plan(), 1, d, 200);
	Check(behind.ok && behind.tight && behind.room < 160 && behind.room > 40, "too little room between a signal and the switch behind it: orange", behind.room);
	d.ax = Mm(200); d.bx = Mm(890); d.by = Mm(-1); d.drag = true; d.every = 60;
	RailPlan row = PlanRails(w.Here(), w.rail.Map(), w.st.Plan(), 1, d);
	bool clear = row.ok;
	if (row.ok) for (auto &[id, s] : row.rails->signals) clear &= s.edge == in ? s.s < 398 : s.edge == on && s.s > 60;
	Check(clear && row.fresh.size() >= 8, "a row leaves out the switch, and goes on behind it", double(row.fresh.size()));

	/* Tracks are divided below driving trains. */
	Line l(2000);
	uint32_t x = l.Buy(l.depot, "Kestrel", "Coal wagon", 6);
	l.Do(SetOrders{x, {l.To(l.a), l.To(l.b)}});
	bool fine = true;
	int cut = 0;
	for (int k = 0; k < 40 && fine; k++) {
		fine = l.Run(311);
		Railway::Front s = l.rail.Where(l.T(x));
		if (!s.edge || HoldsStop(*l.st.Plan(), s.edge) || l.net->GetEdge(s.edge)->Length() < 60) continue;
		auto now = std::make_shared<Network>(*l.net);
		std::vector<uint32_t> n, pieces;
		now->Split(s.edge, {l.net->GetEdge(s.edge)->Length() * 0.5}, n, pieces);
		RailsPtr rails = FollowSplit(l.rail.Plan(), *now, {{s.edge, pieces}});
		if (!rails) continue;
		Vec3 p0 = l.rail.HeadOf(l.T(x));
		l.rail.SetRails(now, rails, {{s.edge, pieces}});
		l.net = std::make_shared<Network>(*now);
		Vec3 p1 = l.rail.HeadOf(l.T(x));
		fine = std::abs(p0.x - p1.x) < 0.01;
		cut++;
	}
	Check(fine && cut >= 3, "a train keeps its place when the track below it is divided", cut);
}

/** 60 lines with 5 trains each, all in one network. */
static void TestLarge()
{
	Test t;
	std::vector<uint32_t> firsts;
	std::vector<std::array<uint32_t, 6>> made;
	for (int k = 0; k < 60; k++) {
		const double y = k * 60 - 1800;
		uint32_t in = t.Track({-7300, y}, {-7000, y});
		uint32_t p[2], q[2];
		p[0] = t.Track({-6880, y}, {-6680, y}); t.Track({-7000, y}, {-6880, y}); t.Track({-6680, y}, {-6560, y});
		t.Swerve({-7000, y}, {-6880, y + 6}); p[1] = t.Track({-6880, y + 6}, {-6680, y + 6}); t.Swerve({-6680, y + 6}, {-6560, y});
		/* Two loops on the way. */
		double x = -6560;
		for (int i = 0; i < 6; i++) {
			t.Track({x, y}, {x + 1500, y}); t.Track({x + 1500, y}, {x + 1900, y});
			t.Swerve({x + 1500, y}, {x + 1620, y + 6}); t.Track({x + 1620, y + 6}, {x + 1780, y + 6}); t.Swerve({x + 1780, y + 6}, {x + 1900, y});
			x += 1900;
		}
		t.Track({x, y}, {x + 120, y}); q[0] = t.Track({x + 120, y}, {x + 320, y});
		t.Swerve({x, y}, {x + 120, y + 6}); q[1] = t.Track({x + 120, y + 6}, {x + 320, y + 6});
		made.push_back({in, p[0], p[1], q[0], q[1], 0});
	}
	double begin = Now();
	t.Ready();
	std::printf("      %d tracks, ready after %.0f ms\n", int(t.net->edges.size()), Now() - begin);
	auto layout = std::make_shared<Layout>();
	std::vector<std::pair<uint32_t, uint32_t>> ends;
	for (auto &m : made) {
		uint32_t s[2];
		for (int k = 0; k < 2; k++) {
			s[k] = layout->next_station++;
			layout->owners[s[k]] = 1;
			for (int i = 0; i < 2; i++) { Berth b; const Edge &e = *t.net->GetEdge(m[1 + k * 2 + i]); b.id = layout->next++; b.station = s[k]; b.edge = e.id; b.to = e.Length(); b.line = {e.path.At(0), e.path.At(b.to)}; layout->berths[b.id] = b; }
		}
		ends.push_back({s[0], s[1]});
	}
	t.st.SetLayout(layout, t.e, t.Here());
	auto r = std::make_shared<Rails>();
	std::vector<uint32_t> sheds;
	for (auto &m : made) { Depot d; d.id = r->next++; d.company = 1; d.node = t.net->GetEdge(m[0])->a; d.p = t.net->GetNode(d.node)->p; d.in = {-1, 0}; d.name = std::to_string(d.id); r->depots[d.id] = d; sheds.push_back(d.id); }
	auto put = [&](double x, double y, bool forward) { Hit h = t.net->Nearest({x, y}, 2, Kind::Track); if (!h.edge) std::abort(); rv::Signal s; s.id = r->next++; s.company = 1; s.edge = h.edge; s.s = h.s; s.forward = forward; r->signals[s.id] = s; };
	for (int k = 0; k < 60; k++) for (double off : {0.0, 6.0}) {
		const double y = k * 60 - 1800 + off;
		put(-6677, y, true); put(-6883, y, false);
		double x = -6560;
		for (int i = 0; i < 6; i++) { put(x + 1777, y, true); put(x + 1623, y, false); x += 1900; }
		put(x + 123, y, false);
	}
	t.rail.SetRails(t.net, r);
	for (int k = 0; k < 60; k++) {
		uint32_t x = t.Buy(sheds[k], "Kestrel", "Coal wagon", 6);
		t.Do(SetOrders{x, {t.To(ends[k].first), t.To(ends[k].second)}});
		for (int i = 0; i < 4; i++) t.Do(RunTrain{t.Do(CopyTrain{x, 0, true}).id, true});
	}
	bool fine = t.Run(8000, {}, 100);
	int moving = 0;
	t.worst = 0;
	begin = Now();
	double inside = 0;
	for (int i = 0; i < 1500; i++) { double a = Now(); t.Step(); inside += Now() - a; }
	for (auto &[id, x] : t.rail.trains) moving += x.speed > 0;
	std::printf("      %d trains, %d drive, all rules %.2f ms in a step, trains at worst %.2f ms\n", int(t.rail.trains.size()), moving, inside / 1500, t.worst);
	Check(fine && t.rail.jams.empty() && moving > 100, "300 trains on 60 lines go on driving", moving);
	Check(inside / 1500 < 4, "in little time, ms in each step", inside / 1500);
	const Tracks *before = t.rail.Map().get();
	begin = Now();
	auto again = std::make_shared<Rails>(*t.rail.Plan());
	again->signals.erase(again->signals.begin());
	Tracks changed(t.rail.Map()->net, again, before);
	const double took = Now() - begin;
	Check(took < 20, "one signal more or less takes little time, ms", took);
}

/** Monorail and maglev: their own trains, faster through bends, up to speed and to a stop. */
static void TestBeams()
{
	/* All that belongs to one kind of track, and nothing else. */
	bool sound = true;
	for (Rail kind : {Rail::Monorail, Rail::Maglev}) {
		int first = 9999, engine = 9999, fastest = 0, coach = 0;
		std::set<int> cargo;
		for (const TrainModel &m : TrainModels()) {
			if (m.needs != kind) continue;
			first = std::min<int>(first, m.from);
			if (m.engine) { engine = std::min<int>(engine, m.from); fastest = std::max(fastest, m.kmh); }
			if (!m.engine) for (int c = 0; c < CARGOS; c++) if (m.Takes(Cargo(c))) cargo.insert(c);
			if (!m.engine && m.load == Cargo::People) coach = m.kmh;
			if (m.partner >= 0) sound &= TrainModels()[size_t(m.partner)].needs == kind && &TrainModels()[size_t(m.partner)] == &m;
			sound &= m.length <= 200 && m.pivot * 2 < m.length;
		}
		sound &= first == engine && first == SpecOf(kind).from && coach == fastest && cargo.size() == size_t(CARGOS);
	}
	Check(sound, "trains and track of a kind come in the same year, and there is a wagon for each cargo");

	struct Way { Rail kind; const char *engine, *wagon; int year; double bend, top, seconds; } ways[] = {{Rail::Electric, "Larkspur", "Swift coach", 2030, 0, 0, 0}, {Rail::Monorail, "Peregrine", "Beam coach", 2030, 0, 0, 0}, {Rail::Maglev, "Meteor", "Glide coach", 2030, 0, 0, 0}};
	for (Way &w : ways) {
		Settings s = Quiet();
		s[Setting::FirstYear] = w.year;
		Test t(7, s);
		/* 12 km straight, a bend of 800 m, and 6 km more. */
		t.Track({-150, 0}, {0, 0});
		const uint32_t pa = t.Track({0, 0}, {300, 0});
		t.Track({300, 0}, {12000, 0});
		t.Lay(Path::Bend({12000, 0}, {1, 0}, {12800, 800}), {12000, 0}, {12800, 800}, 50, 50);
		t.Track({12800, 800}, {12800, 6000});
		const uint32_t pb = t.Track({12800, 6000}, {12800, 6300});
		t.Become(w.kind);
		const uint32_t a = t.Platform(pa), b = t.Platform(pb), d = t.Shed(-150, 0);
		Check(!t.Do(BuyTrain{d, {Test::Model(w.kind == Rail::Monorail ? "Moonbeam" : "Heron")}, 0}).ok && (w.kind == Rail::Electric || !t.Do(BuyTrain{d, {Test::Model("Coach")}, 0}).ok), "others are not sold here");
		const uint32_t x = t.Buy(d, w.engine, w.wagon, 8);
		if (!x) { Check(false, "bought"); continue; }
		t.Do(SetOrders{x, {t.To(a), t.To(b)}});
		double jerk = 0, last = 0;
		int64_t left = 0, came = 0, tick = 0;
		const bool fine = t.Run(24000, [&] {
			const RealTrain &r = t.T(x);
			tick++;
			jerk = std::max(jerk, std::abs(r.speed - last) / 0.05); last = r.speed;
			w.top = std::max(w.top, r.speed);
			const Vec3 h = t.rail.HeadOf(r);
			if (!left && r.speed > 1 && r.order == 1) left = tick;
			if (h.x > 12300 && h.y > 200 && h.y < 500 && !came) w.bend = std::max(w.bend, r.speed);
			if (left && !came && h.y > 5900 && r.state == TrainState::AtStation) came = tick;
		});
		w.seconds = double(came - left) / 20;
		std::printf("  %s: top %.0f km/h, bend %.0f km/h, 18 km in %.0f s, brakes with %.1f\n", w.engine, w.top * 3.6, w.bend * 3.6, w.seconds, jerk);
		Check(fine && came > left && left, "it drives there and stops at the platform");
		Check(w.top * 3.6 > TrainModels()[Test::Model(w.engine)].kmh * 0.9 || w.kind == Rail::Electric, "it reaches its speed on a line of 12 km", w.top * 3.6);
		if (w.kind == Rail::Electric) continue;
		/* Nothing may be changed while a train could not come out any more. */
		const uint32_t y = t.Buy(d, w.engine, nullptr, 0, false);
		std::vector<uint32_t> all;
		for (const EdgePtr &e : t.net->edges) if (e) all.push_back(e->id);
		const Railway::Changed c = t.rail.Changing(all, Rail::Plain), none = t.rail.Changing(all, w.kind);
		Check(c.shut == std::vector<uint32_t>{y} && c.lost == std::vector<uint32_t>{x} && none.shut.empty() && none.lost.empty() && c.Names(c.lost, t.rail) == t.T(x).name, "who stands in the way, and who loses the way: " + c.Names(c.lost, t.rail));
	}
	Check(ways[1].bend > ways[0].bend * 1.2 && ways[2].bend > ways[1].bend * 1.2, "each leans further into a bend", ways[2].bend * 3.6);
	Check(ways[1].seconds < ways[0].seconds * 0.9 && ways[2].seconds < ways[1].seconds * 0.9, "and each is clearly quicker", ways[2].seconds);

	Line t;
	auto swap = [&](const char *from, const char *to) { return t.Do(ReplaceModel{0, Test::Model(from), Test::Model(to)}); };
	Check(!swap("Comet", "Heron").ok && swap("Comet", "Larkspur").ok && swap("Heron", "Peregrine").ok, "no rule puts a monorail in the place of a diesel: " + swap("Comet", "Heron").message);

	/* A full freight train of each kind on the steepest hill that a player can build. */
	for (auto [kind, engine, wagon] : {std::tuple{Rail::Monorail, "Buffalo", "Beam hopper"}, std::tuple{Rail::Maglev, "Glacier", "Glide hopper"}}) {
		Settings s = Quiet();
		s[Setting::FirstYear] = 2030;
		Test h(7, s);
		h.Track({-400, 0}, {0, 0});
		const uint32_t pa = h.Track({0, 0}, {300, 0});
		h.Track({300, 0}, {1300, 0});
		h.Track({1300, 0}, {3300, 0}, 50, 100);
		const uint32_t pb = h.Track({3300, 0}, {3600, 0}, 100, 100);
		h.Become(kind);
		const uint32_t a = h.Platform(pa), b = h.Platform(pb), d = h.Shed(-400, 0);
		const uint32_t x = h.Buy(d, engine, wagon, 14);
		if (!x) { Check(false, "bought"); continue; }
		h.Do(SetOrders{x, {h.To(a), h.To(b)}});
		/* The weight of its load, without a mine. */
		const double full = h.T(x).made.mass + 14.0 * TrainModels()[Test::Model(wagon)].room * 1000;
		double least = 1e9;
		h.Run(12000, [&] { RealTrain &r = h.T(x); r.made.mass = full; const double at = h.rail.HeadOf(r).x; if (at > 2200 && at < 3000 && r.order == 1) least = std::min(least, r.speed); });
		Check(least > 12 && least < 1e8, std::string(engine) + " with fourteen full wagons still climbs well", least * 3.6);
	}
}

int main(int argc, char **argv)
{
	struct Part_ { const char *name; void (*run)(); };
	static const Part_ parts[] = {{"drive", TestDrive}, {"earn", TestEarn}, {"signals", TestSignals}, {"crash", TestCrash}, {"orders", TestOrders}, {"times", TestTimes}, {"yard", TestYard}, {"build", TestBuild}, {"wild", TestWild}, {"large", TestLarge}, {"beams", TestBeams}, {"more", TestMore}, {"same", TestSame}};
	bool found = false;
	for (const Part_ &p : parts) if (argc < 2 || !std::strcmp(argv[1], p.name)) { p.run(); found = true; }
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures || !found;
}
