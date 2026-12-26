// Riverfold: checks of roads, traffic, buses, trucks and trams.
// rv_traffic PART runs one part. The parts are in main().
#include "rv/traffic.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <set>

using namespace rv;
static int failures = 0;
static void Check(bool ok, const std::string &what, double value = 0) { std::printf("%s  %s (%.4g)\n", ok ? "ok  " : "FAIL", what.c_str(), value); std::fflush(stdout); failures += !ok; }
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void Serial(int count, const std::function<void(int)> &work) { for (int i = 0; i < count; i++) work(i); }
static const World &Region() { static const World w(20261226, Serial); return w; }
static Settings Quiet(int year = 1960) { Settings s; s[Setting::Production] = PRODUCTION_FROZEN; s[Setting::Subsidies] = 0; s[Setting::Industries] = 0; s[Setting::Recessions] = 0; s[Setting::Breakdowns] = 0; s[Setting::FirstYear] = year; return s; }
static int32_t Mm(double m) { return int32_t(std::lround(m * 1000)); }

/** A small world with flat roads high above the land. */
struct Test : Outside {
	std::shared_ptr<Network> net = std::make_shared<Network>();
	std::vector<House> houses;
	std::vector<TownSpot> towns;
	Economy e;
	Stations st;
	Traffic tr;
	std::map<std::pair<int, int>, uint32_t> nodes;
	Traffic::Trains trains;
	double worst = 0, total = 0;

	explicit Test(uint64_t seed = 7, Settings s = Quiet()) : e(seed, s, Area{}), st(seed + 1), tr(seed + 2)
	{
		e.Do(1, StartCompany{}, *this); e.Do(2, StartCompany{}, *this);
		for (auto &[id, c] : e.companies) c.Post(Row::Other, 100000000000);
	}
	Place Here() const override { return {&Region().land, *net, houses, towns}; }
	void Claims(const Party &p, Cargo c, std::vector<Claim> &out) const override { st.Claims(p, c, out); }
	void Arrive(uint32_t s, Packet p) override { st.Arrive(s, std::move(p), e); }

	uint32_t Node(double x, double y, double z = 50)
	{
		auto [it, fresh] = nodes.try_emplace({Mm(x), Mm(y)}, 0);
		if (fresh) it->second = net->AddNode({x, y, z});
		return it->second;
	}
	uint32_t Lay(const Path &p, Vec2 a, Vec2 b, double za, double zb, Kind kind)
	{
		int n = std::max(3, int(std::ceil(p.length / 2)) + 1);
		std::vector<double> z;
		for (int i = 0; i < n; i++) z.push_back(Lerp(za, zb, SmoothStep(0, 1, double(i) / (n - 1))));
		const uint32_t na = Node(a.x, a.y, za), nb = Node(b.x, b.y, zb);
		return net->AddEdge(kind, na, nb, p, z, std::vector<uint8_t>(n, 0));
	}
	uint32_t Road(Vec2 a, Vec2 b, RoadKind kind = RoadKind::Street, int one_way = 0, bool tram = false, double za = 50, double zb = 50)
	{
		const uint32_t id = Lay(Path::Straight(a, b), a, b, za, zb, Kind::Road);
		auto x = std::make_shared<Edge>(*net->GetEdge(id));
		x->road = kind; x->one_way = int8_t(one_way); x->tram = tram;
		net->Replace(x);
		return id;
	}
	/** Tells the traffic about the roads that were drawn. */
	void Ready(const std::map<uint32_t, std::vector<uint32_t>> &split = {})
	{
		for (uint32_t n = 1; n < net->nodes.size(); n++) UpdateCuts(*net, n);
		auto copy = std::make_shared<Network>(*net);
		tr.SetStreets(copy, tr.Plan(), split);
		net = std::make_shared<Network>(*copy);
	}
	std::shared_ptr<Streets> Copy() const { return std::make_shared<Streets>(*tr.Plan()); }
	uint32_t Shed(uint32_t edge, double s, int side = 1, bool tram = false)
	{
		auto r = Copy();
		Yard y;
		y.id = r->next++; y.company = 1; y.edge = edge; y.s = s; y.side = int8_t(side); y.tram = tram; y.name = "Depot " + std::to_string(y.id);
		const Edge &e2 = *net->GetEdge(edge);
		y.in = e2.path.Direction(s).Left() * side;
		const Vec2 p = e2.path.At(s) + y.in * 6.4;
		y.p = {p.x, p.y, e2.Z(s)};
		r->yards[y.id] = y;
		tr.SetStreets(tr.Map()->net, r);
		return y.id;
	}
	uint32_t Stop(uint32_t edge, double s, StopKind kind = StopKind::Bus, uint32_t station = 0, int sides = 0, double length = 14)
	{
		auto l = std::make_shared<Layout>(*st.Plan());
		const Edge &d = *net->GetEdge(edge);
		if (!station) station = l->next_station++;
		for (int side : {1, -1}) {
			if (sides && side != sides) continue;
			Berth b;
			b.id = l->next++; b.station = station; b.edge = edge; b.kind = kind; b.from = s - length / 2; b.to = s + length / 2; b.side = int8_t(side);
			b.line = {d.path.At(b.from), d.path.At(b.to)};
			l->berths[b.id] = b;
		}
		l->owners[station] = 1;
		st.SetLayout(l, e, Here());
		return station;
	}
	uint32_t Add(Works kind, double x, double y) { return e.Insert(kind, Mm(x), Mm(y)); }
	Answer Do(const TrafficCommand &c, uint8_t company = 1) { Place p = Here(); Traffic::Scene s{e, st, p}; return tr.Do(company, c, s); }
	static uint16_t Model(const char *name) { for (size_t i = 0; i < RoadModels().size(); i++) if (!std::strcmp(RoadModels()[i].name, name)) return uint16_t(i); std::abort(); }
	uint32_t Buy(uint32_t yard, const char *model, std::vector<Order> orders = {}, Cargo kind = NOTHING, bool run = true)
	{
		Answer a = Do(BuyRoad{yard, Model(model), kind});
		if (!a.ok) { std::printf("      cannot buy: %s\n", a.message.c_str()); return 0; }
		if (!orders.empty()) Do(SetOrders{a.id, orders});
		if (run) Do(RunTrain{a.id, true});
		return a.id;
	}
	static Order To(uint32_t station, Loading load = Loading::Available, Unloading unload = Unloading::Accepted) { Order o; o.target = station; o.load = load; o.unload = unload; return o; }
	RoadVehicle &V(uint32_t id) { return tr.vehicles.at(id); }
	std::string Status(uint32_t id) { Place p = Here(); return tr.StatusOf(V(id), Traffic::Scene{e, st, p}); }
	void Step()
	{
		e.Step(*this);
		Place p = Here();
		st.Step(e, p);
		st.heard.clear();
		Traffic::Scene s{e, st, p};
		double t = Now();
		tr.Step(s, trains);
		t = Now() - t;
		worst = std::max(worst, t); total += t;
	}
	bool Run(int64_t ticks, const std::function<void()> &watch = {}, int every = 5)
	{
		bool fine = true;
		for (int64_t i = 0; i < ticks && fine; i++) {
			Step();
			if (watch) watch();
			if (i % every == 0) fine = Safe();
		}
		return fine;
	}
	/** Nobody drives through somebody else: points along each vehicle keep a distance from those of others. */
	bool Safe(double least = 1.75) const
	{
		struct Dot { double x, y, z; const Mover *m; };
		std::map<std::pair<int, int>, std::vector<Dot>> dots;
		std::vector<Dot> all;
		auto add = [&](const Mover &m) {
			for (double b = 0.4; b < m.body; b += 1.2) { Vec3 p; if (tr.Point(m, b, p)) { all.push_back({p.x, p.y, p.z, &m}); dots[{int(std::floor(p.x / 4)), int(std::floor(p.y / 4))}].push_back(all.back()); } }
		};
		for (auto &[id, v] : tr.vehicles) add(v);
		for (auto &[id, c] : tr.cars) if (std::abs(c.shift) < 0.5 || c.passes) add(c);
		for (const Dot &a : all) for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) {
			auto l = dots.find({int(std::floor(a.x / 4)) + dx, int(std::floor(a.y / 4)) + dy});
			if (l == dots.end()) continue;
			for (const Dot &b : l->second) if (a.m != b.m && std::abs(a.z - b.z) < 3 && (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) < least * least) {
				auto say = [&](const Mover &m) {
					const Strip &s = m.way.back();
					std::printf("      %u: head %.1f of %zu strips, last type %d edge %u %s lane %d, speed %.1f shift %.1f old %d passes %u by %u waiting %lld body %.1f\n", m.key, m.head, m.way.size(), int(s.type), s.lane.edge, s.lane.forward ? "on" : "back", s.lane.index, m.speed, m.shift, m.old_lane, m.passes, m.passed_by, (long long)m.waiting, m.body);
				};
				std::printf("      two vehicles touch at %.1f, %.1f, tick %lld\n", a.x, a.y, (long long)e.clock.tick);
				say(*a.m); say(*b.m);
				return false;
			}
		}
		return true;
	}
	int News(NewsKind kind) const { int n = 0; for (const rv::News &x : e.news) n += x.kind == kind; return n; }
};

/** Streets of a town: blocks of 70 m. */
struct City : Test {
	int nx, ny;
	double block;
	std::map<std::pair<int, int>, uint32_t> across, along; ///< From a corner to the next one in x, and in y.
	City(int nx, int ny, double block = 70, int32_t people = 0, uint64_t seed = 7, Settings s = Quiet()) : Test(seed, s), nx(nx), ny(ny), block(block)
	{
		for (int y = 0; y <= ny; y++) for (int x = 0; x <= nx; x++) {
			if (x < nx) across[{x, y}] = Road({x * block, y * block}, {(x + 1) * block, y * block}, y == ny / 2 ? RoadKind::Avenue : RoadKind::Street);
			if (y < ny) along[{x, y}] = Road({x * block, y * block}, {x * block, (y + 1) * block});
		}
		Ready();
		if (people) towns.push_back({1, "Testing", {nx * block / 2, ny * block / 2}, std::min(nx, ny) * block / 2, people});
	}
};

static void TestDrive()
{
	/* One road with a depot, two stops, and a dead end on both sides. */
	Test t;
	const uint32_t a = t.Road({0, 0}, {300, 0}), b = t.Road({300, 0}, {900, 0}), c = t.Road({900, 0}, {1200, 0});
	t.Ready();
	const uint32_t yard = t.Shed(a, 60), sa = t.Stop(a, 200), sb = t.Stop(c, 150);
	(void)b;
	const uint32_t id = t.Buy(yard, "Dragonfly");
	Check(id != 0, "a bus can be bought");
	t.Run(50);
	Check(t.Status(id) == "No orders.", "without orders it stays inside");
	t.Do(SetOrders{id, {t.To(sa), t.To(sb)}});
	double top = 0, jerk = 0, before = 0, jump = 0;
	Vec3 last;
	bool seen = false;
	int visits = 0, turns = 0;
	TrainState state = TrainState::InDepot;
	Check(t.Run(12000, [&] {
		RoadVehicle &v = t.V(id);
		top = std::max(top, v.speed); jerk = std::max(jerk, std::abs(v.speed - before) / 0.05); before = v.speed;
		Vec3 p;
		if (t.tr.Point(v, 0, p)) { if (seen) jump = std::max(jump, (p.XY() - last.XY()).Length() - v.speed * 0.05); last = p; seen = true; } else seen = false;
		if (v.state != state) visits += v.state == TrainState::AtStation;
		state = v.state;
		turns += v.way.size() > 1 && v.way.back().type == Strip::Type::Lane && v.way[v.way.size() - 2].type == Strip::Type::Turn && v.way[v.way.size() - 2].turn->back && v.waiting < 0 && v.head < 1;
	}), "it drives safely");
	Check(visits >= 6, "from stop to stop and back", visits);
	Check(top > 13.8 && top < 14, "as fast as a street allows, 50 km/h", top * 3.6);
	Check(jerk < 5, "it brakes gently", jerk);
	Check(jump < 0.35, "and never jumps", jump);
	Check(t.V(id).cost > 0 && t.e.companies.at(1).years.back().rows[int(Row::RunRoad)] < 0, "it costs money");
	t.Do(SendToDepot{id, true});
	t.Run(4000);
	Check(t.V(id).state == TrainState::InDepot && t.V(id).stopped, "to the depot, and it stays there: " + t.Status(id));
	Check(t.Do(SellRoad{id}).ok && t.tr.vehicles.empty(), "and it is sold");
}

static void TestCity()
{
	/* Cars and buses in a town of 12 x 12 streets. */
	City t(12, 12, 70, 9000);
	std::vector<uint32_t> stops;
	for (int i = 0; i < 6; i++) stops.push_back(t.Stop(t.across.at({1 + i * 2 % 11, 1 + i * 2}), 35));
	const uint32_t yard = t.Shed(t.across.at({5, 11}), 35);
	std::vector<uint32_t> buses;
	for (int i = 0; i < 20; i++) buses.push_back(t.Buy(yard, "Ladybird", {t.To(stops[i % 6]), t.To(stops[(i + 2) % 6])}));
	size_t most = 0;
	int64_t waits = 0, count = 0;
	double way = 0;
	Check(t.Run(24000, [&] { most = std::max(most, t.tr.cars.size()); for (auto &[id, c] : t.tr.cars) { waits += c.waiting >= 0; count++; } }), "twenty minutes of busy traffic, and nobody touches");
	for (auto &[id, v] : t.tr.vehicles) way += v.travelled;
	Check(most > 200, "cars on the streets", double(most));
	Check(double(waits) / double(count) < 0.5, "most of them drive", double(waits) / double(count));
	Check(way / 20 / 1200 > 3, "buses get on, in metres a second with stops", way / 20 / 1200);
	int lights = 0;
	for (uint32_t n = 1; n < t.net->nodes.size(); n++) if (t.tr.Map()->At(n) && !t.tr.Map()->At(n)->turns.empty()) lights += t.tr.LampOf(n, t.tr.Map()->At(n)->turns[0].from) != Traffic::Lamp::None;
	std::printf("      %d crossings with lights, %.3f ms a step, worst %.2f\n", lights, t.total / 24000, t.worst);
}

int main(int argc, char **argv)
{
	const std::map<std::string, void (*)()> parts{{"drive", TestDrive}, {"city", TestCity}};
	for (auto &[name, test] : parts) if (argc < 2 || name == argv[1]) test();
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
