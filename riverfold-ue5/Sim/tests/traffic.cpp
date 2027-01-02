// Riverfold: checks of roads, traffic, buses, trucks and trams.
// rv_traffic PART runs one part. The parts are in main().
#include "rv/ring.h"
#include "rv/save.h"
#include "rv/traffic.h"
#include "rv/train.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <utility>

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
	Buildings homes;
	std::shared_ptr<Terrain> flat; ///< Land at the height of the streets, when they have houses.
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
	Place Here() const override { return {flat ? flat.get() : &Region().land, *net, houses, towns, nullptr, &homes}; }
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
	/** Houses on both sides of these streets, so many metres along them, with room for a yard beside each, and flat land below them. */
	void Settle(const std::vector<uint32_t> &streets, const std::vector<double> &places)
	{
		flat = std::make_shared<Terrain>(7);
		std::vector<LandChange> log;
		for (uint32_t id : streets) {
			const Edge &e2 = *net->GetEdge(id);
			const Vec2 along = e2.path.Direction(0);
			flat->Level({{e2.path.At(e2.Length() / 2), std::atan2(along.y, along.x), 60, e2.Length() / 2 + 60, 50}}, false, {}, log);
			for (double s : places) for (int side : {1, -1}) {
				const Vec2 in = e2.path.Direction(s).Left() * side, p = e2.path.At(s) + in * 14;
				Building b;
				b.id = uint32_t(homes.Count()) + 1; b.town = 1; b.p = {p.x, p.y, 50}; b.turn = std::atan2(-in.y, -in.x); b.width = 9; b.depth = 8; b.seed = b.id * 7919;
				homes.Add(std::make_shared<const Building>(b));
			}
		}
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
	/** A yard with bays. The number of its slab comes from `yard`. */
	uint32_t Bays(uint32_t edge, double from, int count, int side = 1, StopKind kind = StopKind::Bus, uint32_t *yard = nullptr, bool rails = false)
	{
		auto l = std::make_shared<Layout>(*st.Plan());
		const uint32_t station = l->next_station++;
		const Slab &s = AddBays(*l, station, kind, *net->GetEdge(edge), from, count, side, 50, rails);
		if (yard) *yard = s.id;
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
		if (!a.ok) { if (run) std::printf("      cannot buy: %s\n", a.message.c_str()); return 0; }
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
		Surroundings around;
		around.buildings = {std::shared_ptr<void>(), &homes}; around.sites = e.Sites(); around.layout = st.Plan(); around.streets = tr.Plan();
		s.around = &around;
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
		for (auto &[id, c] : tr.cars) add(c);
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
	void Show(const Mover &m) const
	{
		std::printf("        %u: head %.1f body %.1f speed %.2f shift %.1f old %d passes %u by %u at %.1f waiting %lld route %zu:", m.key, m.head, m.body, m.speed, m.shift, m.old_lane, m.passes, m.passed_by, m.pass_speed, (long long)m.waiting, m.route.size());
		for (const Strip &s : m.way) std::printf(" [%d %u%s%d %.0f-%.0f]", int(s.type), s.lane.edge, s.lane.forward ? ">" : "<", s.lane.index, s.from, s.end);
		for (const Borrowed &b : m.borrowed) std::printf(" (%u%s %.0f-%.0f)", b.lane.edge, b.lane.forward ? ">" : "<", b.from, b.to);
		std::printf("\n");
	}
	int News(NewsKind kind) const { int n = 0; for (const rv::News &x : e.news) n += x.kind == kind; return n; }
};

/** Streets of a town: blocks of 70 m. */
struct City : Test {
	int nx, ny;
	double block;
	std::map<std::pair<int, int>, uint32_t> across, along; ///< From a corner to the next one in x, and in y.
	City(int nx, int ny, double block = 70, int32_t people = 0, uint64_t seed = 7, Settings s = Quiet(), int rails = -1) : Test(seed, s), nx(nx), ny(ny), block(block)
	{
		for (int y = 0; y <= ny; y++) for (int x = 0; x <= nx; x++) {
			if (x < nx) across[{x, y}] = Road({x * block, y * block}, {(x + 1) * block, y * block}, y == ny / 2 ? RoadKind::Avenue : RoadKind::Street, 0, y == rails);
			if (y < ny) along[{x, y}] = Road({x * block, y * block}, {x * block, (y + 1) * block});
		}
		Ready();
		if (!people) return;
		towns.push_back({1, "Testing", {nx * block / 2, ny * block / 2}, std::min(nx, ny) * block / 2, people});
		std::vector<uint32_t> streets;
		for (auto &[from, id] : across) streets.push_back(id);
		Settle(streets, {block / 2 - 9, block / 2 + 9});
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
	Check(jerk < 6, "it brakes gently", jerk);
	Check(jump < 0.35, "and never jumps", jump);
	Check(t.V(id).cost > 0 && t.e.companies.at(1).years.back().rows[int(Row::RunRoad)] < 0, "it costs money");
	t.Do(SendToDepot{id, true});
	t.Run(4000);
	Check(t.V(id).state == TrainState::InDepot && t.V(id).stopped, "to the depot, and it stays there: " + t.Status(id));
	Check(t.Do(SellRoad{id}).ok && t.tr.vehicles.empty(), "and it is sold");
}

/** Seconds until somebody who is on the other side of the road would meet the first one who comes there. */
static double Nearest(const Traffic &tr)
{
	double least = 1e9;
	std::map<std::pair<uint32_t, bool>, std::vector<std::pair<double, double>>> on; // Place and speed of all who are on their own side.
	auto each = [&](auto &&f) { for (auto &[id, v] : tr.vehicles) f(static_cast<const Mover &>(v)); for (auto &[id, c] : tr.cars) f(static_cast<const Mover &>(c)); };
	auto place = [&](const Mover &m) { double at = 0; for (size_t i = 0; i + 1 < m.way.size(); i++) at += m.way[i].Length(); return m.head - at + m.way.back().from; };
	each([&](const Mover &m) { if (!m.way.empty() && m.way.back().type == Strip::Type::Lane && !m.passes) on[{m.way.back().lane.edge, m.way.back().lane.forward}].push_back({place(m), m.speed}); });
	each([&](const Mover &m) {
		if (!m.passes || std::abs(m.shift) < 4 - tune::PASS_CLEAR) return;
		const Lane &l = m.way.back().lane;
		const double length = tr.Map()->Of(l.edge)->length;
		for (auto &[at, speed] : on[{l.edge, !l.forward}]) if (const double gap = length - at - place(m); gap > -m.body) least = std::min(least, gap / std::max(1.0, m.speed + speed));
	});
	return least;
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

/** Horse carts in the same town, and how far buses and trams get among them. */
static void TestCarts()
{
	double way[2][2] = {}; // With and without carts; buses and trams.
	for (int without = 0; without < 2; without++) {
		City t(12, 12, 70, 9000, 7, Quiet(1904), 3);
		if (without) t.Do(CarsRule{0});
		std::vector<uint32_t> stops, buses, trams;
		for (int i = 0; i < 6; i++) stops.push_back(t.Stop(t.across.at({1 + i * 2 % 11, 1 + i * 2}), 35));
		const uint32_t yard = t.Shed(t.across.at({5, 11}), 35), rails = t.Shed(t.across.at({5, 3}), 35, 1, true), west = t.Stop(t.across.at({0, 3}), 35), east = t.Stop(t.across.at({11, 3}), 35);
		for (int i = 0; i < 20; i++) buses.push_back(t.Buy(yard, "Cricket", {t.To(stops[i % 6]), t.To(stops[(i + 2) % 6])}));
		for (int i = 0; i < 4; i++) trams.push_back(t.Buy(rails, "Hazel", {t.To(west), t.To(east)}));
		size_t most = 0, drive = 0, count = 0, passes = 0; // The year 1905 begins on the way, with two cars.
		double fastest = 0, nearest = 1e9;
		std::map<uint32_t, bool> passing;
		Check(t.Run(24000, [&] { nearest = std::min(nearest, Nearest(t.tr)); size_t carts = 0; for (auto &[id, v] : t.tr.vehicles) { bool &was = passing[id]; passes += v.passes && !was; was = v.passes != 0; } for (auto &[id, c] : t.tr.cars) if (c.Cart()) { carts++; drive += c.waiting < 0; fastest = std::max(fastest, c.speed); } count += carts; most = std::max(most, carts); }), without ? "the same without them" : "twenty minutes among horse carts, and nobody touches");
		for (uint32_t id : buses) way[without][0] += t.V(id).Mover::travelled / 20 / 1200;
		for (uint32_t id : trams) way[without][1] += t.V(id).Mover::travelled / 4 / 1200;
		if (without) { Check(most == 0, "without private cars there are no carts either"); continue; }
		Check(most == 100, "one for 90 people", double(most));
		Check(passes > 0 && nearest > 1, "buses pass them where a street is long enough, and never with somebody closer than a second on the other side", nearest);
		Check(fastest < 3.8, "all of them trot, in metres a second", fastest);
		Check(double(drive) / double(count) > 0.6, "and most of them drive", double(drive) / double(count));
		Traffic copy(1);
		Check(copy.Restore(t.tr.Save(), t.tr.Map()->net) && copy.cars.begin()->second.top == t.tr.cars.begin()->second.top, "a saved cart stays a cart");
	}
	Check(way[0][0] > way[1][0] * 0.8, "buses get on nearly as well", way[0][0] / way[1][0]);
	Check(way[0][1] > way[1][1] * 0.8, "and trams, which cannot pass them", way[0][1] / way[1][1]);
	std::printf("      buses %.2f and %.2f m/s, trams %.2f and %.2f\n", way[0][0], way[1][0], way[0][1], way[1][1]);
}
static void TestStops()
{
	/* One stop for many, and a mine with a power station. */
	Test t(7, Quiet(1932));
	const uint32_t a = t.Road({0, 0}, {250, 0}), b = t.Road({250, 0}, {700, 0}), c = t.Road({700, 0}, {950, 0}), d = t.Road({950, 0}, {1150, 0});
	(void)b;
	t.Ready();
	const uint32_t yard = t.Shed(a, 50), sa = t.Stop(a, 180, StopKind::Bus, 0, 1, 28), sb = t.Stop(c, 120, StopKind::Bus, 0, 0, 14);
	t.towns.push_back({1, "Testing", {200, 0}, 300, 3000});
	std::vector<uint32_t> ids;
	for (int i = 0; i < 8; i++) ids.push_back(t.Buy(yard, "Cricket", {t.To(sa), t.To(sb)}));
	std::vector<int> visits(8);
	std::vector<TrainState> state(8);
	Check(t.Run(20000, [&] {
		for (int i = 0; i < 8; i++) { RoadVehicle &v = t.V(ids[i]); visits[i] += v.state == TrainState::AtStation && state[i] != v.state; state[i] = v.state; }
	}), "eight buses share two stops");
	Check(*std::min_element(visits.begin(), visits.end()) >= 4, "and all of them get their turn", *std::min_element(visits.begin(), visits.end()));
	/* One waits at the long stop. The next one stops behind it. */
	uint32_t waits = 0;
	int together = 0;
	for (int i = 0; i < 8000 && !waits; i++) { t.Step(); for (uint32_t id : ids) if (t.V(id).state == TrainState::AtStation && t.V(id).order == 0 && !waits) t.Do(RunTrain{waits = id, false}); }
	Check(t.Run(3000, [&] { int n = 0; for (uint32_t id : ids) n += t.V(id).state == TrainState::AtStation && t.V(id).goal == t.V(waits).goal; together = std::max(together, n); }), "one of them waits");
	Check(together == 2, "two stand behind each other at a long stop", together);
	t.Do(RunTrain{waits, true});
	int inside = 0;
	for (uint32_t id : ids) { t.Do(SendToDepot{id, true}); }
	t.Run(9000);
	for (uint32_t id : ids) inside += t.V(id).state == TrainState::InDepot;
	Check(inside == 8, "all of them find the depot", inside);
	{
		const uint32_t van = t.Buy(yard, "Magpie", {t.To(sa), t.To(sb)});
		int halts = 0;
		TrainState was = TrainState::InDepot;
		Check(t.Run(6000, [&] { const RoadVehicle &v = t.V(van); halts += v.state == TrainState::AtStation && was != v.state; was = v.state; }) && halts >= 3, "a mail van halts where the houses bring their letters: at the stops of the buses", halts);
		t.Do(SendToDepot{van, true}); t.Run(3000);
	}

	t.Add(Works::CoalMine, 180, 70); t.Add(Works::PowerStation, 1050, -70);
	const uint32_t mine = t.Stop(a, 110, StopKind::Truck), power = t.Stop(d, 100, StopKind::Truck);
	const uint32_t truck = t.Buy(yard, "Ox", {t.To(mine, Loading::FullAll), t.To(power)});
	Check(t.Status(truck) != "No orders.", "a truck with orders: " + t.Status(truck));
	Check(t.Run(30000), "it drives");
	Check(t.V(truck).earned > 0, "and earns money with coal", t.V(truck).earned / 100.0);
	std::printf("      earned %.0f, cost %.0f, %.1f km\n", t.V(truck).earned / 100.0, t.V(truck).cost / 100.0, t.V(truck).travelled / 1000);
	Check(!t.Do(BuyRoad{yard, t.Model("Linden")}).ok, "no tram in a depot without rails");
	Check(!t.Do(SetOrders{truck, {t.To(sa)}}).ok || t.Status(truck).size(), "a truck and a bus stop: " + t.Status(truck));
	const Answer copy = t.Do(CopyRoad{truck, yard, true});
	Check(copy.ok && t.V(copy.id).list == t.V(truck).list, "a copy shares its orders");
	Check(t.Do(RefitRoad{copy.id, Cargo::Wood}).ok && t.V(copy.id).holds[0].kind == Cargo::Wood, "another body for wood", t.V(copy.id).holds[0].room);
	Check(!t.Do(SellRoad{truck}).ok, "a truck on the road cannot be sold");
	{
		/* It changes its body on the way, where it is empty. */
		Order there = t.To(mine, Loading::FullAll), back = t.To(power);
		there.refit = Cargo::Coal; back.refit = Cargo::Wood;
		t.Do(SetOrders{copy.id, {there, back}});
		t.Do(RunTrain{copy.id, true});
		int turns = 0;
		Cargo now = t.V(copy.id).kind;
		Check(t.Run(30000, [&] { if (t.V(copy.id).kind != now) { now = t.V(copy.id).kind; turns++; } }) && turns >= 3, "a truck changes for coal and wood in turn", turns);
		/* And for whatever waits. */
		Order any = t.To(mine);
		any.any = true;
		t.Do(SetOrders{copy.id, {any, t.To(power)}});
		bool took = false;
		Check(t.Run(30000, [&] { took |= t.V(copy.id).kind == Cargo::Coal && t.V(copy.id).holds[0].load.Amount() > 0; }) && took, "a truck with a body for wood takes the coal that waits");
		const int64_t spent = t.e.companies.at(1).years.back().rows[int(Row::NewVehicles)];
		t.Run(20000);
		Check(t.e.companies.at(1).years.back().rows[int(Row::NewVehicles)] == spent, "and pays nothing when it has the right one already");
	}
	{
		/* The other stop of a line is gone. Each bus must leave the one that is left, or those behind it never get there. */
		Test u(8, Quiet(1932));
		const uint32_t one = u.Road({0, 0}, {200, 0}), two = u.Road({200, 0}, {200, 200}), three = u.Road({200, 200}, {0, 200}), four = u.Road({0, 200}, {0, 0});
		(void)two; (void)four;
		u.Ready();
		const uint32_t shed = u.Shed(three, 100), here = u.Stop(one, 100, StopKind::Bus, 0, 1, 14);
		std::vector<uint32_t> buses;
		for (int i = 0; i < 3; i++) buses.push_back(u.Buy(shed, "Cricket", {u.To(here), u.To(999)}));
		std::vector<int> stops(3);
		std::vector<TrainState> was(3);
		const bool fine = u.Run(8000, [&] { for (int i = 0; i < 3; i++) { const RoadVehicle &v = u.V(buses[size_t(i)]); stops[size_t(i)] += v.state == TrainState::AtStation && was[size_t(i)] != v.state && v.travelled > 100 * (stops[size_t(i)] + 1) - 100; was[size_t(i)] = v.state; } });
		const int least = *std::min_element(stops.begin(), stops.end());
		Check(fine && least >= 3 && u.V(buses[0]).travelled > 1500, "with one stop left, all buses drive around and come back to it", least);
	}
}

/** Behind a stop where trucks wait for ever, the crossing stays free for the others. */
static void TestClear()
{
	Test t(7, Quiet(1932));
	const uint32_t west = t.Road({-260, 0}, {0, 0}), east = t.Road({0, 0}, {260, 0}), north = t.Road({0, 0}, {0, 260}), south = t.Road({0, -260}, {0, 0});
	t.Ready();
	const uint32_t yard = t.Shed(west, 60), cross = t.Shed(south, 60);
	const uint32_t slow = t.Stop(east, 45, StopKind::Truck, 0, 1, 14), far = t.Stop(east, 200, StopKind::Truck), n = t.Stop(north, 150), s = t.Stop(south, 150);
	std::vector<uint32_t> trucks, buses;
	for (int i = 0; i < 6; i++) trucks.push_back(t.Buy(yard, "Ox", {t.To(slow, Loading::FullAll), t.To(far)}));
	Check(t.Run(8000), "trucks queue for a load that never comes");
	for (int i = 0; i < 3; i++) buses.push_back(t.Buy(cross, "Cricket", {t.To(n), t.To(s)}));
	std::map<uint32_t, TrainState> was;
	std::map<uint32_t, int> visits;
	int on = 0, queue = 0;
	Check(t.Run(16000, [&] {
		for (uint32_t id : buses) { visits[id] += t.V(id).state == TrainState::AtStation && was[id] != TrainState::AtStation; was[id] = t.V(id).state; }
		queue = 0;
		for (uint32_t id : trucks) { const Vec2 p = t.tr.HeadOf(t.V(id)).XY(); const bool stands = t.V(id).speed < 0.1; on += stands && p.Length() < 8; queue += stands; }
	}), "others cross the road meanwhile");
	int least = 1000;
	for (uint32_t id : buses) least = std::min(least, visits[id]);
	Check(queue >= 3, "they stand in a row", queue);
	Check(on == 0, "but never on the crossing", on);
	Check(least >= 4, "so the buses go on", least);
}

static void TestLanes()
{
	/* A highway with slow and fast vehicles, a loop at both ends. */
	Test t;
	std::vector<Vec2> p{{0, 0}, {1500, 0}, {1500, 300}, {0, 300}};
	uint32_t yard = 0, sa = 0, sb = 0;
	const uint32_t one = t.Road(p[0], p[1], RoadKind::Highway, 1), side = t.Road(p[1], p[2], RoadKind::Avenue), two = t.Road(p[2], p[3], RoadKind::Highway, 1), other = t.Road(p[3], p[0], RoadKind::Avenue);
	t.Ready();
	(void)two;
	yard = t.Shed(other, 60, -1); sa = t.Stop(other, 200); sb = t.Stop(side, 200);
	std::vector<uint32_t> ids;
	for (int i = 0; i < 6; i++) { ids.push_back(t.Buy(yard, "Ladybird", {t.To(sa), t.To(sb)})); ids.push_back(t.Buy(yard, "Dragonfly", {t.To(sa), t.To(sb)})); }
	bool slow_side = false, fast_side = false, ordered = true;
	double fast = 0;
	Check(t.Run(24000, [&] {
		for (uint32_t id : ids) {
			const RoadVehicle &v = t.V(id);
			if (v.way.empty() || v.way.back().type != Strip::Type::Lane || v.way.back().lane.edge != one) continue;
			(v.way.back().lane.index ? fast_side : slow_side) = true;
			ordered &= v.way.back().lane.forward;
			fast = std::max(fast, v.speed * 3.6);
		}
	}), "twelve vehicles on a highway with two lanes");
	Check(slow_side && fast_side, "the fast ones change lanes to pass");
	Check(ordered && fast > 78, "in one direction, at full speed", fast);
	double least = 1e18, most = 0;
	for (size_t i = 0; i < ids.size(); i++) (i % 2 ? least : most) = i % 2 ? std::min(least, t.V(ids[i]).travelled) : std::max(most, t.V(ids[i]).travelled);
	Check(least > most, "every fast one drives further than every slow one", least / most);
	/* Lights by hand. */
	Test l;
	for (int i = 0; i < 4; i++) l.Road({0, 0}, {i == 0 ? 200.0 : i == 1 ? -200.0 : 0, i == 2 ? 200.0 : i == 3 ? -200.0 : 0});
	l.Ready();
	l.towns.push_back({1, "Testing", {0, 0}, 200, 3000});
	l.Settle({1, 2, 3, 4}, {60, 78, 120, 138});
	Place place = l.Here();
	RoadDraft draft; draft.tool = RoadTool::Rule; draft.rule = Rule::Lights;
	RoadPlan plan = PlanStreets(place, l.tr.Map(), l.st.Plan(), 1, draft);
	Check(plan.ok && plan.cost > 0, "traffic lights can be placed", plan.cost / 100.0);
	if (!plan.ok) { std::printf("      %s\n", plan.problem.c_str()); return; }
	l.tr.SetStreets(l.tr.Map()->net, plan.streets);
	int both = 0, greens[2] = {};
	const uint32_t node = plan.fresh;
	Check(l.Run(8000, [&] {
		bool g[2] = {};
		for (const Turn &x : l.tr.Map()->At(node)->turns) if (l.tr.LampOf(node, x.from) == Traffic::Lamp::Green) g[l.net->GetEdge(x.from.edge)->path.Direction(1).x * l.net->GetEdge(x.from.edge)->path.Direction(1).x > 0.5] = true;
		both += g[0] && g[1]; greens[0] += g[0]; greens[1] += g[1];
	}), "cars drive with lights");
	Check(!both && greens[0] > 500 && greens[1] > 500, "each street has its turn", greens[0]);
}

static void TestPass()
{
	/* A long country road with a slow bus in front of fast ones. */
	Test t;
	const uint32_t a = t.Road({0, 0}, {300, 0}, RoadKind::Country);
	t.Road({300, 0}, {3300, 0}, RoadKind::Country);
	const uint32_t c = t.Road({3300, 0}, {3600, 0}, RoadKind::Country);
	t.Ready();
	const uint32_t yard = t.Shed(a, 60), sa = t.Stop(a, 200, StopKind::Bus, 0, 0, 28), sb = t.Stop(c, 200, StopKind::Bus, 0, 0, 28);
	std::vector<uint32_t> ids;
	for (int i = 0; i < 4; i++) { ids.push_back(t.Buy(yard, "Ladybird", {t.To(sb), t.To(sa)})); ids.push_back(t.Buy(yard, "Dragonfly", {t.To(sb), t.To(sa)})); }
	int passes = 0;
	std::map<uint32_t, uint32_t> was;
	Check(t.Run(30000, [&] { for (uint32_t id : ids) { const uint32_t now = t.V(id).passes; passes += now && !was[id]; was[id] = now; } }), "overtaking with traffic from the other side");
	Check(passes > 10, "fast buses overtake slow ones", passes);
	/* A broken one does not block the road. */
	for (int i = 0; i < 12000 && !(t.V(ids[0]).way.size() == 1 && t.V(ids[0]).way.back().end > 2000 && t.V(ids[0]).head > 500 && t.V(ids[0]).head < 2000); i++) t.Step(); // Not close behind a crossing, where nobody has room to begin.
	t.V(ids[0]).state = TrainState::Broken; t.V(ids[0]).timer = 100000;
	const int before = passes;
	Check(t.Run(12000, [&] { for (uint32_t id : ids) { const uint32_t now = t.V(id).passes; passes += now && !was[id]; was[id] = now; } }), "one stands still");
	Check(passes > before, "and others drive around it", passes - before);
}

/** Somebody in an own car, or in a carriage, somewhere on a road. */
static uint32_t Put(Test &t, uint32_t edge, bool forward, double at, bool cart)
{
	const uint32_t id = uint32_t(t.tr.cars.size()) + 1;
	Car c;
	if (cart) c.body = tune::CART_LONG;
	c.key = id | CAR; c.look = 3; c.left = 1 << 30; c.entered = -1;
	const Way w{edge, forward};
	Strip lane;
	lane.lane = Lane(w, 0); lane.from = t.tr.Map()->Begin(w); lane.end = t.tr.Map()->End(w);
	c.way.push_back(lane);
	c.head = at - lane.from;
	c.Made();
	c.speed = c.top;
	t.tr.cars[id] = c;
	t.tr.SetStreets(t.tr.Map()->net, t.Copy());
	return id;
}
static void TestOncoming()
{
	/* A car comes up behind a carriage. It passes at once only where it sees that nobody comes. */
	enum What { Straight, Comes, Hill, Bend, Corner };
	for (What what : {Straight, Comes, Hill, Bend, Corner}) {
		Test t;
		uint32_t road = 0, side = 0;
		if (what == Bend) { Path p = Path::Straight({0, 0}, {250, 0}); p.Append(Path::Bend({250, 0}, {1, 0}, {330, 80})); p.Append(Path::Straight({330, 80}, {330, 500})); road = t.Lay(p, {0, 0}, {330, 500}, 50, 50, Kind::Road); } else road = t.Road({0, 0}, {what == Corner ? 330.0 : 900.0, 0}, RoadKind::Country);
		if (what == Hill) {
			auto x = std::make_shared<Edge>(*t.net->GetEdge(road));
			for (size_t i = 0; i < x->z.size(); i++) x->z[i] += 8 * std::exp(-std::pow((double(i) * x->Length() / double(x->z.size() - 1) - 300) / 40, 2));
			t.net->Replace(x);
		}
		if (what == Corner) { t.Road({330, 0}, {600, 0}, RoadKind::Country); side = t.Road({330, 0}, {330, 300}, RoadKind::Country); }
		t.Ready();
		Put(t, road, true, 200, true);
		const uint32_t car = Put(t, road, true, 140, false);
		uint32_t other = 0;
		if (what == Comes) other = Put(t, road, false, 560, false);
		if (what == Corner) { other = Put(t, side, false, 260, false); t.tr.cars.at(other).route.push_back({road, false}); }
		double begins = -1, least = 1e9, slowest = 1e9, apart = -1;
		const bool fine = t.Run(3000, [&] {
			const Mover &m = t.tr.cars.at(car);
			least = std::min(least, Nearest(t.tr));
			if (m.passes && begins < 0) { begins = m.head; if (other) { Vec3 a, b; if (t.tr.Point(m, 0, a) && t.tr.Point(t.tr.cars.at(other), 0, b)) apart = b.x - a.x; } }
			if (begins < 0) slowest = std::min(slowest, m.speed);
		});
		Check(fine && begins > 0, "it gets by", begins);
		Check(least > 3, "and is back on its side long before anybody meets it, in seconds", least);
		if (what == Straight) Check(begins < 180 && slowest > 10, "at once where nobody comes", begins);
		if (what == Comes) Check(apart < 0 && slowest < 5, "when somebody comes, it slows down and waits until they have met", apart);
		if (what == Hill) Check(begins > 280 && slowest < 5, "not before a hilltop that hides the road", begins);
		if (what == Bend) Check(begins > 330 && slowest < 5, "nor before a bend", begins);
		if (what == Corner) Check(apart < 0 && slowest < 5, "nor toward somebody who turns in at the next crossing", apart);
	}
}

static void TestHomes()
{
	/* A game of 1.0, where trips ended and began beside the street, also inside a wall. Now everybody drives into a yard and out of it. */
	std::ifstream in(DATA "/version18_rich.save", std::ios::binary);
	std::string why;
	const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
	const std::shared_ptr<World> w = Unpack(bytes, Serial, why);
	Check(w != nullptr, "the game opens " + why);
	if (!w) return;
	const Parallel par = Serial;
	std::set<uint32_t> old;
	for (auto &[id, c] : w->Roads()->cars) old.insert(id);
	std::map<uint32_t, bool> last; // Whether it is on its way into a yard.
	int home = 0, street = 0, fresh = 0, walls = 0, jumps = 0, passes = 0;
	double nearest = 1e9;
	std::set<uint32_t> passing;
	for (int i = 0; i < 6000; i++) {
		w->Step(&par); w->changed.clear();
		std::map<uint32_t, bool> now;
		nearest = std::min(nearest, Nearest(*w->Roads()));
		for (auto &[id, c] : w->Roads()->cars) {
			if (c.passes) passes += passing.insert(id).second; else passing.erase(id);
			now[id] = c.way.back().type == Strip::Type::In;
			if (!last.contains(id) && i) { fresh++; jumps += c.way.front().type != Strip::Type::Out; }
			if (old.contains(id) && !now[id] && std::abs(c.shift) > 0.01) continue; // It still comes back from where 1.0 had put it.
			for (double b = 0; b <= c.body; b += 0.5) if (Vec3 p; w->Roads()->Point(c, b, p) && w->Homes()->At(p.XY(), 0.5)) { walls++; break; }
		}
		for (auto &[id, in_yard] : last) if (!now.contains(id)) (in_yard ? home : street)++;
		last.swap(now);
	}
	Check(home > 20 && fresh > 20 && !jumps, "trips begin and end in yards", home);
	Check(walls == 0, "never inside a wall", walls);
	Check(passes > 20, "many pass a slower one", passes);
	Check(nearest > 1, "and never while somebody comes toward them, in seconds", nearest);
	Check(street * 10 <= home, "hardly anybody gives up in a jam", street);
}
static void TestGates()
{
	Test t(7, Quiet(1985));
	const uint32_t a = t.Road({0, 0}, {600, 0}, RoadKind::Country);
	const uint32_t rail = t.Lay(Path::Straight({300, -400}, {300, 400}), {300, -400}, {300, 400}, 50, 50, Kind::Track);
	auto x = std::make_shared<Edge>(*t.net->GetEdge(a));
	x->crossings = {300};
	t.net->Replace(x);
	t.Ready();
	Check(t.tr.Map()->Of(a)->gates.size() == 1 && t.tr.Map()->Of(a)->gates[0].rails.size() == 1, "a level crossing is found");
	const uint32_t yard = t.Shed(a, 60), sa = t.Stop(a, 160), sb = t.Stop(a, 520);
	std::vector<uint32_t> ids;
	for (int i = 0; i < 8; i++) ids.push_back(t.Buy(yard, i % 2 ? "Swallowtail" : "Dragonfly", {t.To(sb), t.To(sa)}));
	/* A train of 120 m each minute, at 20 m/s. */
	auto train = [&](double period) { return [&, period](uint32_t edge, double s, double seconds) {
		if (edge != rail) return false;
		const double front = std::fmod(t.e.clock.tick / 20.0, period) * 20 - 600;
		return front - 120 < s && front + seconds * 20 > s;
	}; };
	t.trains = train(60);
	int shut = 0;
	Check(t.Run(30000, [&] { shut += t.tr.GateClosed(a, 0); }), "buses and trains take turns");
	Check(shut > 3000 && shut < 15000, "the gates close for a train", shut / 30000.0);
	Check(t.tr.wrecks.empty() && t.tr.vehicles.size() == 8, "and nobody is hit");
	int64_t way = 0;
	for (uint32_t id : ids) way += int64_t(t.V(id).travelled);
	Check(way > 8 * 2000, "all go on", way / 8.0);
	/* One breaks down on the rails. */
	bool stood = false;
	for (int i = 0; i < 20000 && !stood; i++) {
		t.Step();
		for (uint32_t id : ids) { RoadVehicle &v = t.V(id); Vec3 p; if (!v.way.empty() && t.tr.Point(v, 4, p) && std::abs(p.x - 300) < 1) { v.state = TrainState::Broken; v.speed = 0; v.timer = 100000; stood = true; break; } }
	}
	Check(stood, "a bus breaks down on the crossing");
	t.Run(2400);
	Check(t.tr.vehicles.size() == 7 && t.News(NewsKind::Accident) == 1, "the train hits it, and it is in the news");
	Check(t.Run(6000) && t.tr.vehicles.size() == 7 && t.tr.wrecks.empty(), "after that the road is free again");
	/* The real trains answer the same question. */
	Railway r(1);
	t.trains = [&](uint32_t e, double s, double seconds) { return r.Coming(e, s, seconds); };
	Check(t.Run(100), "the railway can be asked");

	/* A stop so close behind the rails that nobody has room there, as in saved games before version 40. Nobody can go on, and nobody is in the way. */
	Test n(7, Quiet(1985));
	const uint32_t narrow = n.Road({0, 0}, {318, 0}, RoadKind::Country);
	n.Lay(Path::Straight({300, -400}, {300, 400}), {300, -400}, {300, 400}, 50, 50, Kind::Track);
	auto tight = std::make_shared<Edge>(*n.net->GetEdge(narrow));
	tight->crossings = {300};
	n.net->Replace(tight);
	n.Ready();
	const uint32_t garage = n.Shed(narrow, 60), one = n.Stop(narrow, 160), other = n.Stop(narrow, 306);
	for (int i = 0; i < 3; i++) n.Buy(garage, "Dragonfly", {n.To(other), n.To(one)});
	n.Run(tune::ROAD_STUCK + 2500);
	Check(n.News(NewsKind::TrainJam) > 0, "who can't go on is towed, so that no queue stays for ever");
	/* But not while a gate is closed: that ends by itself. */
	Test g(7, Quiet(1985));
	const uint32_t quiet = g.Road({0, 0}, {600, 0}, RoadKind::Country);
	const uint32_t rails = g.Lay(Path::Straight({300, -400}, {300, 400}), {300, -400}, {300, 400}, 50, 50, Kind::Track);
	auto shut_road = std::make_shared<Edge>(*g.net->GetEdge(quiet));
	shut_road->crossings = {300};
	g.net->Replace(shut_road);
	g.Ready();
	const uint32_t home = g.Shed(quiet, 60), here = g.Stop(quiet, 160), there = g.Stop(quiet, 520);
	for (int i = 0; i < 3; i++) g.Buy(home, "Dragonfly", {g.To(there), g.To(here)});
	g.trains = [&](uint32_t edge, double, double) { return edge == rails; };
	g.Run(tune::ROAD_STUCK * 3);
	Check(g.News(NewsKind::TrainJam) == 0, "who waits before a closed gate is not towed");

	/* A crossroads so close behind the rails that a bus has no room between them: it waits before the rails, and from there it asks for its turn. */
	Test u(7, Quiet(1985));
	const uint32_t west = u.Road({0, 0}, {325, 0}, RoadKind::Country);
	const uint32_t east = u.Road({325, 0}, {600, 0}, RoadKind::Country);
	u.Road({325, 0}, {325, 300}); u.Road({325, 0}, {325, -300});
	u.Lay(Path::Straight({300, -400}, {300, 400}), {300, -400}, {300, 400}, 50, 50, Kind::Track);
	auto y = std::make_shared<Edge>(*u.net->GetEdge(west));
	y->crossings = {300};
	u.net->Replace(y);
	u.Ready();
	const Street &street = *u.tr.Map()->Of(west);
	const double behind = u.tr.Map()->End({west, true}) - street.gates.at(0).to;
	Check(behind > 0 && behind < 10, "there is no room for a bus behind the rails", behind);
	const uint32_t shed = u.Shed(west, 60), from = u.Stop(west, 160), to = u.Stop(east, 200);
	const uint32_t bus = u.Buy(shed, "Dragonfly", {u.To(to), u.To(from)});
	bool shutting = true, waits = false;
	u.trains = [&](uint32_t, double, double) { return shutting; };
	for (int i = 0; i < 6000 && !waits; i++) { u.Step(); Vec3 q; const RoadVehicle &v = u.V(bus); waits = !v.way.empty() && v.speed == 0 && u.tr.Point(v, 0, q) && q.x > 285 && q.x < 300; }
	Check(waits, "it waits for a train");
	shutting = false;
	bool past = false;
	Check(u.Run(3000, [&] { Vec3 q; const RoadVehicle &v = u.V(bus); past |= !v.way.empty() && u.tr.Point(v, 0, q) && q.x > 350; }) && past, "and drives on when the train is gone");
}

static void TestTrams()
{
	/* A line with dead ends for trams with two cabs, and a loop for the other kind. */
	Test t;
	const uint32_t a = t.Road({0, 0}, {250, 0}, RoadKind::Street, 0, true), b = t.Road({250, 0}, {600, 0}, RoadKind::Avenue, 0, true), c = t.Road({600, 0}, {850, 0}, RoadKind::Tramway, 0, true);
	const uint32_t no = t.Road({250, 0}, {250, 300}), l1 = t.Road({600, 0}, {600, 200}, RoadKind::Street, 0, true), l2 = t.Road({600, 200}, {250, 200.5}, RoadKind::Street, 0, true);
	(void)b; (void)l1; (void)l2;
	t.Road({850, 0}, {1000, 0}); // The street goes on without rails.
	t.Ready();
	const uint32_t yard = t.Shed(a, 60, 1, true), sa = t.Stop(a, 180, StopKind::Bus, 0, 0, 30), sb = t.Stop(c, 150, StopKind::Bus, 0, 0, 30);
	Check(!t.Do(BuyRoad{yard, t.Model("Dragonfly")}).ok, "no bus in a tram depot");
	std::vector<uint32_t> ids{t.Buy(yard, "Linden", {t.To(sa), t.To(sb)}), t.Buy(yard, "Linden", {t.To(sa), t.To(sb)}), t.Buy(yard, "Linden", {t.To(sa), t.To(sb)})};
	bool rails = true;
	std::map<uint32_t, int> visits;
	std::map<uint32_t, TrainState> state;
	Check(t.Run(24000, [&] { for (uint32_t id : ids) { RoadVehicle &v = t.V(id); for (const Strip &s : v.way) if (s.type == Strip::Type::Lane) rails &= s.lane.edge != no; visits[id] += v.state == TrainState::AtStation && state[id] != v.state; state[id] = v.state; } }), "three trams on one line");
	for (uint32_t id : ids) Check(visits[id] >= 4 && t.V(id).flips >= 2, "it goes back and forth: " + t.Status(id), visits[id]);
	Check(rails, "only where there are rails");
	const uint32_t maple = t.Buy(yard, "Maple", {t.To(sa), t.To(sb)});
	t.Run(3000);
	Check(t.V(maple).flips == 0, "a tram with one cab never goes back at a dead end: " + t.Status(maple));
	/* Rails that end just behind a stop: hardly longer than the tram. Its tail is only just past the crossing. */
	for (double rest : {25.0, 27.0, 28.0, 29.0, 30.0, 31.0, 32.0, 34.0, 38.0}) {
		Test u;
		const uint32_t main = u.Road({0, 0}, {300, 0}, RoadKind::Street, 0, true);
		u.Road({300, 0}, {300 + rest, 0}, RoadKind::Street, 0, true); u.Road({300, 0}, {300, 200}); u.Road({300 + rest, 0}, {600, 0});
		u.Ready();
		const uint32_t shed = u.Shed(main, 60, 1, true), s1 = u.Stop(main, 120, StopKind::Bus, 0, 0, 30), s2 = u.Stop(main, 250, StopKind::Bus, 0, 0, 30);
		const uint32_t tram = u.Buy(shed, "Linden", {u.To(s1), u.To(s2)});
		bool stands = false;
		u.Run(6000, [&] { stands |= u.V(tram).state == TrainState::Turning && u.V(tram).timer < -400; });
		Check(!stands, "it goes back also where the rails are short: " + u.Status(tram), rest);
	}
	const uint32_t bus_yard = t.Shed(no, 150);
	Check(t.Do(BuyRoad{bus_yard, t.Model("Ladybird")}).ok, "buses beside them");
	/* The rails lie at the kerb, also over a crossing of wide roads and in the turn that crosses the oncoming traffic. */
	for (bool left : {false, true}) {
		Test u;
		const double far = left ? -1 : 1; // The side to which that turn goes.
		const uint32_t west = u.Road({0, 0}, {300, 0}, RoadKind::Avenue, 0, true), up = u.Road({300, 0}, {300, 300 * far}, RoadKind::Avenue, 0, true);
		const uint32_t down = u.Road({300, 0}, {300, -300 * far}, RoadKind::Street, 0, true);
		u.Road({300, 0}, {600, 0}, RoadKind::Avenue);
		u.Ready();
		if (left) { auto r = u.Copy(); r->left_hand = true; u.tr.SetStreets(u.tr.Map()->net, r); }
		const uint32_t shed = u.Shed(west, 60, left ? -1 : 1, true), cars = u.Shed(west, 120, left ? -1 : 1), s1 = u.Stop(west, 200, StopKind::Bus, 0, 0, 30), s2 = u.Stop(up, 150, StopKind::Bus, 0, 0, 30), s3 = u.Stop(down, 150, StopKind::Bus, 0, 0, 30);
		std::vector<uint32_t> trams, buses;
		for (int i = 0; i < 3; i++) trams.push_back(u.Buy(shed, "Linden", {u.To(s1), u.To(s2), u.To(s3)}));
		for (int i = 0; i < 4; i++) buses.push_back(u.Buy(cars, "Dragonfly", {u.To(s1), u.To(s2), u.To(s3)}));
		std::map<uint32_t, int> stops;
		std::map<uint32_t, TrainState> was;
		bool kerb = true, own = true;
		const bool fine = u.Run(24000, [&] {
			for (uint32_t id : trams) {
				const RoadVehicle &v = u.V(id);
				for (const Strip &s : v.way) kerb &= s.type == Strip::Type::In || s.type == Strip::Type::Out || (s.lane.index == 0 && (s.type != Strip::Type::Turn || s.to.index == 0));
				stops[id] += v.state == TrainState::AtStation && was[id] != v.state;
				was[id] = v.state;
			}
			for (uint32_t id : buses) for (const Strip &s : u.V(id).way) if (s.type == Strip::Type::Turn) if (const Turn *x = u.tr.Map()->Find(s.lane, s.to)) own &= !x->rails;
		});
		Check(fine, left ? "trams and buses on avenues where they drive on the left" : "trams and buses on avenues");
		Check(kerb, "a tram never leaves the lane at the kerb");
		Check(own, "buses don't use the turn of the trams");
		for (uint32_t id : trams) Check(stops[id] >= 6, "it turns across the oncoming traffic: " + u.Status(id), stops[id]);
	}
}

static void TestBuild()
{
	Test t;
	const uint32_t a = t.Road({0, 0}, {300, 0}), high = t.Road({0, 200}, {600, 200}, RoadKind::Highway, 1);
	t.Road({300, 0}, {600, 0}, RoadKind::Street, 0, true);
	(void)high;
	t.Ready();
	/* The land under it is flat only here, so the roads lie on a high deck: only answers are looked at. */
	auto ask = [&](RoadTool tool, double x, double y, Rule rule = Rule::Auto) { RoadDraft d; d.tool = tool; d.x = Mm(x); d.y = Mm(y); d.rule = rule; return PlanStreets(t.Here(), t.tr.Map(), t.st.Plan(), 1, d); };
	Check(ask(RoadTool::Yard, 150, 90).problem == "Put a depot beside a road.", "a depot needs a road");
	Check(ask(RoadTool::Yard, 300, 215).problem.find("highway") != std::string::npos, "not beside a highway");
	Check(ask(RoadTool::TramYard, 150, 10).problem == "A tram depot needs a road with rails.", "rails for trams");
	RoadPlan w = ask(RoadTool::Point, 200, 1);
	Check(w.ok && w.fresh, "a waypoint: " + w.problem);
	t.tr.SetStreets(t.tr.Map()->net, w.streets);
	Check(HoldsStreets(*w.streets, a), "its road is held");
	Check(!ask(RoadTool::Point, 205, 1).ok, "not two on one place");
	Check(t.Do(NameMark{w.fresh, "Old Mill"}).ok && t.tr.Plan()->points.at(w.fresh).name == "Old Mill", "it can get a name");
	const StreetsPtr before = t.tr.Plan();
	RoadPlan gone = ask(RoadTool::Remove, 200, 1);
	Check(gone.ok && gone.streets->points.empty(), "and be removed: " + gone.problem);
	/* A bus over the waypoint. */
	const uint32_t yard = t.Shed(a, 50), sa = t.Stop(a, 120);
	Order via; via.kind = OrderKind::Waypoint; via.target = w.fresh;
	const uint32_t id = t.Buy(yard, "Ladybird", {t.To(sa), via});
	int passed = 0, was = 0;
	t.Run(9000, [&] { passed += t.V(id).order == 0 && was == 1; was = t.V(id).order; });
	Check(passed >= 2, "a bus drives by the waypoint: " + t.Status(id), passed);
	Check(t.tr.Holds(a) || t.tr.Holds(a + 2), "a road with a bus on it cannot go");
	auto without = t.Copy(); without->yards.clear();
	t.Do(SendToDepot{id, true}); t.Run(5000);
	Check(!t.tr.Danger(without).empty(), "a depot with a bus inside cannot go: " + t.tr.Danger(without));
	/* Another kind of road, or one direction. */
	auto other = [&](uint32_t edge, RoadKind kind, int one_way) { Network now(*t.tr.Map()->net); auto x = std::make_shared<Edge>(*now.GetEdge(edge)); x->road = kind; x->one_way = int8_t(one_way); now.Replace(x); return t.tr.Danger(now); };
	Check(other(a, RoadKind::Street, 1).empty(), "a road can get one direction when it fits: " + other(a, RoadKind::Street, 1));
	Check(!other(a, RoadKind::Street, -1).empty(), "but not away from a depot: " + other(a, RoadKind::Street, -1));
	Check(!other(a, RoadKind::Highway, 1).empty(), "no highway in front of it: " + other(a, RoadKind::Highway, 1));
	t.Do(RunTrain{id, true}); t.Do(SkipTo{id, 0});
	bool refused = false;
	t.Run(3000, [&] { const RoadVehicle &v = t.V(id); if (!v.way.empty() && v.way.back().type == Strip::Type::Lane && v.way.size() == 1 && v.way[0].lane.edge == a + 2) refused |= !other(a + 2, RoadKind::Street, v.way[0].lane.forward ? -1 : 1).empty(); });
	Check(refused, "nor against a bus that drives there");
	/* A crossing in the middle of the road. */
	auto after = std::make_shared<Network>(*t.tr.Map()->net);
	std::vector<uint32_t> made, parts;
	after->Split(a, {200}, made, parts);
	const StreetsPtr follow = FollowSplit(t.tr.Plan(), *after, {{a, parts}});
	Check(follow && FitsOn(*follow, *after) && follow->yards.at(yard).edge == parts[0], "the depot stays when its road is divided");
	std::vector<uint32_t> made2, parts2;
	auto wrong = std::make_shared<Network>(*t.tr.Map()->net);
	wrong->Split(a, {52}, made2, parts2);
	Check(!FollowSplit(t.tr.Plan(), *wrong, {{a, parts2}}), "but no crossing comes in front of its gate");
}

static void TestChange()
{
	/* Roads are divided and dug up while everybody drives. */
	City t(8, 8, 90, 6000);
	std::vector<uint32_t> stops;
	for (int i = 0; i < 4; i++) stops.push_back(t.Stop(t.across.at({1 + i * 2, i * 2 + 1}), 45));
	const uint32_t yard = t.Shed(t.along.at({4, 7}), 45);
	std::vector<uint32_t> ids;
	for (int i = 0; i < 12; i++) ids.push_back(t.Buy(yard, "Ladybird", {t.To(stops[i % 4]), t.To(stops[(i + 1) % 4])}));
	Random r{99};
	bool fine = t.Run(4000);
	size_t inside = 0;
	double moved = 0;
	int gone = 0;
	for (int k = 0; k < 40 && fine; k++) {
		std::vector<uint32_t> can;
		for (auto &e : t.net->edges) if (e && e->kind == Kind::Road && e->Length() > 85 && !HoldsStreets(*t.tr.Plan(), e->id)) { bool stop = false; for (auto &[id, b] : t.st.Plan()->berths) stop |= b.edge == e->id; if (!stop) can.push_back(e->id); }
		if (can.empty()) break;
		const uint32_t pick = r.Below(uint32_t(can.size()));
		auto now = std::make_shared<Network>(*t.net);
		std::vector<uint32_t> made, parts;
		now->Split(can[pick], {45}, made, parts);
		for (uint32_t n : made) UpdateCuts(*now, n);
		t.tr.SetStreets(now, t.tr.Plan(), {{can[pick], parts}});
		const auto whole = t.net;
		t.net = std::make_shared<Network>(*now);
		fine = t.Safe() && t.Run(150, {}, 2);
		if (k % 2 || !fine) continue;
		/* And become one again, as undo does it. */
		std::map<uint32_t, Vec3> was;
		for (auto &[id, v] : t.tr.vehicles) if (!v.way.empty()) was[id] = t.tr.HeadOf(v);
		const size_t cars = t.tr.cars.size();
		std::map<uint32_t, MovedTo> joined;
		double at = 0;
		for (uint32_t p : parts) { const double length = now->GetEdge(p)->Length(); joined[p] = {can[pick], at, length, false}; at += length; }
		t.tr.SetStreets(whole, t.tr.Plan(), {}, joined);
		t.net = whole;
		for (auto &[id, p] : was) moved = std::max(moved, t.V(id).way.empty() ? 1e6 : (t.tr.HeadOf(t.V(id)).XY() - p.XY()).Length());
		gone += int(cars) - int(t.tr.cars.size());
		fine = t.Safe() && t.Run(150, {}, 2);
	}
	Check(fine, "roads are divided and joined again while traffic is on them");
	Check(moved < 8 && gone < 20, "and nobody jumps or is gone", moved);
	for (uint32_t id : ids) inside += t.V(id).state == TrainState::InDepot;
	Check(inside < 4, "and nobody is thrown off the road", double(inside));
	/* A street becomes an avenue below the wheels. */
	{
		std::map<uint32_t, Vec3> was;
		auto place = [&](const Mover &m) { Vec3 p; if (t.tr.Point(m, 0, p)) was[m.key] = p; };
		for (auto &[id, v] : t.tr.vehicles) place(v);
		for (auto &[id, c] : t.tr.cars) place(c);
		const size_t count = t.tr.cars.size();
		auto now = std::make_shared<Network>(*t.net);
		for (auto &e : t.net->edges) if (e && e->kind == Kind::Road && std::abs(e->path.Direction(1).x) > 0.9) { auto x = std::make_shared<Edge>(*e); x->road = RoadKind::Avenue; now->Replace(x); }
		for (uint32_t n = 1; n < now->nodes.size(); n++) if (now->GetNode(n)) UpdateCuts(*now, n);
		t.tr.SetStreets(now, t.tr.Plan());
		t.net = std::make_shared<Network>(*now);
		double jump = 0;
		auto look = [&](const Mover &m) { Vec3 p; if (was.contains(m.key) && t.tr.Point(m, 0, p)) jump = std::max(jump, (p.XY() - was[m.key].XY()).Length()); };
		for (auto &[id, v] : t.tr.vehicles) look(v);
		for (auto &[id, c] : t.tr.cars) look(c);
		Check(t.tr.cars.size() + 20 > count && jump < 4, "a street becomes an avenue while they drive, and nobody jumps", jump);
		std::printf("      %zu of %zu private cars were in the way\n", count - t.tr.cars.size(), count);
		Check(t.Run(1500), "and they go on");
	}
	const StreetsPtr dug = t.tr.DigUp({360, 360}, 300, t.e.clock.tick + 4000, 5);
	Check(dug->works.size() > 5, "road works", double(dug->works.size()));
	t.tr.SetStreets(t.tr.Map()->net, dug);
	Check(t.Run(3000), "everybody drives around them");
	int on = 0;
	for (uint32_t id : ids) on += !t.V(id).way.empty() && t.V(id).way.size() == 1 && t.tr.Plan()->works.contains(t.V(id).way[0].lane.edge);
	Check(on <= 2, "or is out of them soon", on);
	Check(t.Run(2000) && t.tr.Plan()->works.empty(), "and they end");
	double before = 0, later = 0;
	for (uint32_t id : ids) before += t.V(id).travelled;
	Check(t.Run(4000), "it goes on");
	for (uint32_t id : ids) later += t.V(id).travelled;
	Check((later - before) / 12 > 400, "for all buses", (later - before) / 12);
}

/** Random things that players do. */
static bool Wild(City &t, Random &r, uint32_t yard, uint32_t trams, const std::vector<uint32_t> &stops, int64_t ticks)
{
	for (int64_t i = 0; i < ticks; i++) {
		t.Step();
		if (i % 13 == 0 && !t.Safe()) return false;
		if (i % 60) continue;
		std::vector<uint32_t> ids;
		for (auto &[id, x] : t.tr.vehicles) ids.push_back(id);
		const uint32_t what = r.Below(22), pick = r.Below(100000);
		const uint32_t id = ids.empty() ? 0 : ids[pick % ids.size()];
		static const char *names[] = {"Swallowtail", "Bison", "Dragonfly", "Swift", "Maple", "Silver birch", "Oak"};
		if (what < 5 && ids.size() < 40) {
			const uint32_t model = r.Below(7), count = r.Below(3) + 2;
			std::vector<Order> o;
			for (uint32_t k = 0; k < count; k++) { Order x = Test::To(stops[r.Below(uint32_t(stops.size()))]); x.pass = k > 1 && r.Below(4) == 0; x.any = r.Below(3) == 0; o.push_back(x); }
			if (const uint32_t n = t.Buy(model > 3 ? trams : yard, names[model], o, NOTHING, false)) t.Do(RunTrain{n, true});
		} else if (!id) continue;
		else if (what == 5) { const bool run = r.Below(3) != 0; t.Do(RunTrain{id, run}); }
		else if (what == 6) t.Do(TurnRoad{id});
		else if (what == 7) { const bool stay = r.Below(2) == 0; t.Do(SendToDepot{id, stay}); }
		else if (what == 8) t.Do(SkipTo{id, -1});
		else if (what == 9) t.Do(CopyRoad{id, 0, r.Below(2) == 0});
		else if (what == 10) t.Do(SellRoad{id});
		else if (what == 11) { const uint32_t from = ids[r.Below(uint32_t(ids.size()))]; const bool share = r.Below(2) == 0; t.Do(UseOrders{id, from, share}); }
		else if (what == 12) t.Do(FillTimes{id, true});
		else if (what >= 14) t.Do(RunTrain{id, true});
	}
	return true;
}
struct Mixed : City {
	uint32_t yard = 0, trams = 0;
	std::vector<uint32_t> stops;
	explicit Mixed(uint64_t seed) : City(6, 6, 80, 5000, seed, [] { Settings s = Quiet(1991); s[Setting::Breakdowns] = 2; return s; }())
	{
		auto rails = [&](uint32_t id) { auto e = std::make_shared<Edge>(*net->GetEdge(id)); e->tram = true; net->Replace(e); };
		for (int x = 0; x < 6; x++) rails(across.at({x, 3}));
		for (int x : {0, 5}) { rails(across.at({x, 4})); rails(along.at({x, 3})); rails(along.at({x + 1, 3})); } // A loop at both ends.
		Ready();
		for (int i = 0; i < 6; i++) stops.push_back(Stop(across.at({i, i < 2 || i > 4 ? 3 : i}), 40, StopKind::Bus, 0, 0, 20));
		yard = Shed(along.at({1, 1}), 40); trams = Shed(across.at({3, 3}), 40, 1, true);
	}
};
static void TestWild()
{
	for (int seed = 1; seed <= 4; seed++) {
		Mixed t{uint64_t(seed)};
		Random r{uint64_t(seed) * 77};
		const double begin = Now();
		const bool fine = Wild(t, r, t.yard, t.trams, t.stops, 40000);
		/* Everybody goes on, and must have moved after three minutes. */
		std::vector<uint32_t> ids;
		for (auto &[id, v] : t.tr.vehicles) ids.push_back(id);
		for (uint32_t id : ids) t.Do(RunTrain{id, true});
		t.Run(1200);
		std::map<uint32_t, double> was;
		for (uint32_t id : ids) was[id] = t.V(id).travelled;
		t.Run(3600);
		/* Who waited behind others gets on in the next three minutes. */
		bool waits = false;
		for (uint32_t id : ids) waits |= t.V(id).travelled < was[id] + 20;
		if (waits) t.Run(3600);
		int stuck = 0;
		for (uint32_t id : ids) if (const RoadVehicle &v = t.V(id); v.travelled < was[id] + 20 && v.state != TrainState::InDepot && v.state != TrainState::AtStation) { stuck++; std::printf("      %s: %s\n", t.V(id).name.c_str(), t.Status(id).c_str()); t.Show(t.V(id)); }
		std::printf("      %d vehicles, %d cars, %.0f ms, worst step %.2f ms\n", int(t.tr.vehicles.size()), int(t.tr.cars.size()), Now() - begin, t.worst);
		Check(fine, "random commands never bring two together, seed", seed);
		Check(stuck == 0, "and nothing is stuck", stuck);
	}
}
static void TestLarge()
{
	City t(50, 50, 80, 60000, 7, Quiet(2000));
	std::vector<uint32_t> stops, yards;
	Random r{4};
	for (int i = 0; i < 60; i++) { const uint32_t x = r.Below(50); const uint32_t y = 2 + i % 48; stops.push_back(t.Stop(t.across.at({int(x), int(y)}), 40)); }
	for (int i = 0; i < 40; i++) yards.push_back(t.Shed(t.along.at({2 + i, 4 + i}), 40));
	for (int i = 0; i < 1000; i++) { const uint32_t a = r.Below(60); const uint32_t b = (a + 1 + r.Below(58)) % 60; t.Buy(yards[size_t(i % 40)], "Firefly", {t.To(stops[a]), t.To(stops[b])}); }
	Check(t.Run(3000, {}, 100), "1,000 buses in a large city");
	t.worst = t.total = 0;
	Check(t.Run(2000, {}, 100), "nobody touches");
	int out = 0;
	for (auto &[id, v] : t.tr.vehicles) out += !v.way.empty();
	std::printf("      %d buses on the road, %zu cars, %.2f ms a step, worst %.2f\n", out, t.tr.cars.size(), t.total / 2000, t.worst);
	Check(out > 700, "most are on the road", out);
	Check(t.total / 2000 < 25, "ms in a step, 25 of the 50 on a slow computer", t.total / 2000);
}
static void TestSame()
{
	Mixed a(9), b(9);
	Random ra{5}, rb{5};
	Wild(a, ra, a.yard, a.trams, a.stops, 12000); Wild(b, rb, b.yard, b.trams, b.stops, 12000);
	Check(a.tr.Digest() == b.tr.Digest(), "two computers that do the same have the same traffic");
	const std::vector<uint8_t> bytes = a.tr.Save();
	Traffic damaged(1);
	bool refused = true;
	Random rd{3};
	for (int i = 0; i < 60; i++) { std::vector<uint8_t> x = bytes; const uint32_t at = rd.Below(uint32_t(x.size())); x[at] ^= uint8_t(1 + rd.Below(255)); refused &= !damaged.Restore(x, a.net); }
	Check(refused, "a damaged save is refused");
	Check(b.e.Restore(a.e.Save()) && b.st.Restore(a.st.Save()) && b.tr.Restore(bytes, a.tr.Map()->net) && b.tr.Digest() == a.tr.Digest(), "saving and loading gives the same", double(bytes.size()));
	for (int i = 0; i < 12000; i += 60) {
		Wild(a, ra, a.yard, a.trams, a.stops, 60); Wild(b, rb, a.yard, a.trams, a.stops, 60);
		if (a.tr.Digest() == b.tr.Digest() && a.e.Digest() == b.e.Digest()) continue;
		std::printf("      after %d ticks: economy %d, stations %d\n", i, a.e.Digest() == b.e.Digest(), a.st.Digest() == b.st.Digest());
		for (auto &[id, x] : a.tr.vehicles) if (b.tr.vehicles.contains(id)) { Hasher p, q; p(std::as_const(x)); q(std::as_const(b.tr.vehicles.at(id))); if (p.hash != q.hash) std::printf("      %s: %s | %s, head %.17g %.17g speed %g %g\n", x.name.c_str(), a.Status(id).c_str(), b.Status(id).c_str(), x.head, b.V(id).head, x.speed, b.V(id).speed); }
		for (auto &[id, x] : a.tr.cars) if (b.tr.cars.contains(id)) { const Car &y = b.tr.cars.at(id); if (x.head != y.head || x.speed != y.speed) std::printf("      car %u head %.17g %.17g speed %g %g\n", id, x.head, y.head, x.speed, y.speed); }
		break;
	}
	Check(a.tr.Digest() == b.tr.Digest() && a.e.Digest() == b.e.Digest(), "and everybody goes on in the same way");
	std::printf("      digest 0x%016llx\n", (unsigned long long)a.tr.Digest());
	constexpr uint64_t EXPECTED = 0xfe0f6d7c4343c307;
	Check(a.tr.Digest() == EXPECTED, "the same as on every other computer");
}

static void TestRing()
{
	/* Crossings in a busy town become roundabouts while everybody drives. */
	City t(6, 6, 110, 6000);
	std::vector<uint32_t> stops;
	for (int i = 0; i < 4; i++) stops.push_back(t.Stop(t.across.at({i, i + 1}), 55));
	const uint32_t yard = t.Shed(t.along.at({3, 5}), 55);
	std::vector<uint32_t> ids;
	for (int i = 0; i < 12; i++) ids.push_back(t.Buy(yard, "Ladybird", {t.To(stops[i % 4]), t.To(stops[(i + 1) % 4])}));
	bool fine = t.Run(4000);
	auto plan = [&](double x, double y, int radius = 0) { RingDraft d; d.x = Mm(x); d.y = Mm(y); d.radius = radius; return PlanRing(t.Here(), t.tr.Map(), t.st.Plan(), 1, d); };
	Check(!plan(55, 55).ok, "not without a crossing: " + plan(55, 55).problem);
	Check(!plan(0, 0).ok, "not where a road only goes on: " + plan(0, 0).problem);
	double plain = 0;
	for (uint32_t id : ids) plain -= t.V(id).travelled;
	fine &= t.Run(6000);
	for (uint32_t id : ids) plain += t.V(id).travelled;
	plain /= 12 * 300;
	int built = 0, waits = 0;
	for (int y = 1; y < 6; y++) for (int x = 1; x < 6; x += 2) {
		RingPlan p = plan(x * 110, y * 110);
		if (!p.ok) { std::printf("      %s\n", p.problem.c_str()); continue; }
		for (int tries = 0; tries < 400; tries++) {
			if (!t.tr.Danger(p).empty()) { fine &= t.Run(20); waits++; continue; }
			size_t inside = 0, after = 0;
			for (auto &[id, v] : t.tr.vehicles) inside += v.way.empty();
			t.tr.SetStreets(p.divided, p.streets, p.split);
			t.st.SetLayout(p.layout, t.e, t.Here());
			t.tr.SetStreets(p.after, p.streets);
			t.net = std::make_shared<Network>(*p.after);
			for (auto &[id, v] : t.tr.vehicles) after += v.way.empty();
			Check(inside == after, "no vehicle loses its road", double(after) - double(inside));
			built++;
			break;
		}
		fine &= t.Run(200);
	}
	Check(built >= 12, "crossings become roundabouts", built);
	Check(fine, "while traffic goes on", waits);
	double before = 0, later = 0;
	for (uint32_t id : ids) before += t.V(id).travelled;
	size_t rings = 0;
	bool backward = false;
	Check(t.Run(12000, [&] { for (auto &[id, c] : t.tr.cars) if (const Strip &s = c.way.back(); s.type == Strip::Type::Lane && OnRing(*t.tr.Map()->net->GetEdge(s.lane.edge))) { rings++; backward |= !s.lane.forward; } }), "nobody touches on them");
	for (uint32_t id : ids) later += t.V(id).travelled;
	Check(rings > 1000 && !backward, "cars drive around in one direction", double(rings));
	std::printf("      %.2f m/s before, %.2f with a roundabout at each second crossing\n", plain, (later - before) / 12 / 600);
	Check((later - before) / 12 / 600 > plain * 0.8, "and buses get on, in metres a second", (later - before) / 12 / 600);
	const RingPlan again = plan(110 + 28, 110);
	Check(!again.ok, "not two at one place: " + again.problem);
}

static void TestLayby()
{
	/* A bus stands beside its lane, and everybody else drives on. Compared with a stop in the street. */
	int64_t passed[2] = {0, 0};
	for (int way = 0; way < 6; way++) {
		const bool left = way & 1, beside = way != 4;
		const RoadKind kind = way == 2 ? RoadKind::Avenue : way == 3 ? RoadKind::Country : RoadKind::Street;
		const int8_t one = way == 5 ? 1 : 0;
		Test t(7, Quiet(1985));
		const uint32_t a = t.Road({0, 0}, {300, 0}, kind, one), b = t.Road({300, 0}, {600, 0}, kind, one), c = t.Road({600, 0}, {900, 0}, kind, one), d = t.Road({900, 0}, {900, 300}, kind, one), e = t.Road({900, 300}, {0, 300}, kind, one), f = t.Road({0, 300}, {0, 0}, kind, one);
		(void)d; (void)f;
		t.Ready();
		if (left) { auto s = t.Copy(); s->left_hand = true; t.tr.SetStreets(t.tr.Map()->net, s); }
		const int side = left ? -1 : 1;
		uint32_t slab = 0;
		const uint32_t depot = t.Shed(a, 60, side), stop = beside ? t.Bays(b, 120, 1, side, StopKind::Bus, &slab) : t.Stop(b, 120, StopKind::Bus, 0, 0, 28), far = t.Stop(c, 150, StopKind::Bus, 0, 0, 28), end = t.Stop(e, 400, StopKind::Bus, 0, 0, 28);
		Order stand = t.To(stop);
		stand.stand = 1200;
		std::vector<uint32_t> slow, quick;
		for (int i = 0; i < 2; i++) slow.push_back(t.Buy(depot, i ? "Swallowtail" : "Dragonfly", {stand, t.To(end)}));
		for (int i = 0; i < 6; i++) quick.push_back(t.Buy(depot, "Dragonfly", {t.To(far), t.To(end)}));
		t.e.Step(t);
		std::map<uint32_t, int> visits;
		std::map<uint32_t, TrainState> was;
		std::map<uint32_t, Vec3> at;
		int inside = 0, together = 0;
		double jump = 0;
		const bool fine = t.Run(18000, [&] {
			int here = 0;
			for (auto *list : {&slow, &quick}) for (uint32_t id : *list) {
				RoadVehicle &v = t.V(id);
				Vec3 p, q;
				if (v.state != TrainState::InDepot && t.tr.Point(v, 0, p)) { if (at.contains(id)) jump = std::max(jump, (p.XY() - at[id].XY()).Length()); at[id] = p; } else at.erase(id);
				if (v.state == TrainState::AtStation && was[id] != v.state) visits[id]++;
				if (beside && v.state == TrainState::AtStation && !v.way.empty() && v.way.back().court == slab) {
					here++;
					/* Its whole length is beyond the lane. */
					const double lane = std::abs(t.tr.Map()->OffsetOf(Lane(Way{b, true}, 0)));
					inside += !t.tr.Point(v, 1, p) || !t.tr.Point(v, v.body - 2, q) || std::abs(p.y) < lane + 2.8 || std::abs(q.y) < lane + 2.8;
				}
				was[id] = v.state;
			}
			together += here > 1;
		});
		int rounds = 0;
		for (uint32_t id : quick) rounds += visits[id];
		const std::string where = way == 0 ? "in a street" : way == 1 ? "on the left" : way == 2 ? "beside an avenue" : way == 3 ? "beside a country road" : way == 4 ? "without a bay" : "in one direction";
		std::printf("      %s: %d stops of the others, longest move in a tick %.2f m\n", where.c_str(), rounds, jump);
		Check(fine, "nobody touches " + where);
		for (uint32_t id : slow) Check(visits[id] >= 4, "it stops again and again: " + t.Status(id), visits[id]);
		Check(jump < 1.6, "and never jumps", jump);
		Check(!inside && !together, "it stands beside the lane, alone", inside + together);
		if (way == 0) passed[0] = rounds;
		if (way == 4) passed[1] = rounds;
		const std::vector<uint8_t> save = t.tr.Save();
		Traffic copy(1);
		Check(copy.Restore(save, t.tr.Map()->net) && copy.Save() == save, "saved");
	}
	Check(passed[0] > passed[1], "the others lose less time than at a stop in the street", double(passed[0] - passed[1]));
}

static void TestTramYard()
{
	/* Long trams, and trams with one cab that turn around in the yard, because the line ends there. */
	for (int way = 0; way < 4; way++) {
		const bool left = way & 1, track = way & 2;
		Test t(7, Quiet(1995));
		const RoadKind kind = track ? RoadKind::Tramway : RoadKind::Street;
		const uint32_t a = t.Road({0, 0}, {250, 0}, kind, 0, true), b = t.Road({250, 0}, {600, 0}, kind, 0, true);
		t.Ready();
		if (left) { auto s = t.Copy(); s->left_hand = true; t.tr.SetStreets(t.tr.Map()->net, s); }
		uint32_t west = 0, east = 0;
		const uint32_t from = t.Bays(a, 20, 3, 1, StopKind::Bus, &west, true), depot = t.Shed(a, 180, left ? -1 : 1, true), to = t.Bays(b, 200, 5, -1, StopKind::Bus, &east, true), wheels = t.Bays(b, 40, 3, 1);
		std::vector<uint32_t> ids;
		Order stand = t.To(to);
		stand.stand = 600;
		for (int i = 0; i < 6; i++) ids.push_back(t.Buy(depot, i % 3 ? "Silver birch" : "Maple", {stand, t.To(from)}));
		t.e.Step(t);
		std::map<uint32_t, int> visits;
		std::map<uint32_t, TrainState> was;
		size_t most = 0;
		int out = 0;
		double jump = 0;
		std::map<uint32_t, Vec3> at;
		const bool fine = t.Run(24000, [&] {
			size_t taken = 0;
			for (uint32_t id : ids) {
				RoadVehicle &v = t.V(id);
				Vec3 p, q;
				if (v.state != TrainState::InDepot && t.tr.Point(v, 0, p)) { if (at.contains(id)) jump = std::max(jump, (p.XY() - at[id].XY()).Length()); at[id] = p; } else at.erase(id);
				if (v.state == TrainState::AtStation) {
					const uint32_t slab = v.way.back().court;
					taken += slab == east;
					if (was[id] != v.state) visits[id]++;
					out += !slab || !t.tr.Point(v, v.body, q) || !OnBays(t.st.Plan()->slabs.at(slab), p.XY(), 0.1) || !OnBays(t.st.Plan()->slabs.at(slab), q.XY(), 0.1);
				}
				was[id] = v.state;
			}
			most = std::max(most, taken);
		});
		const std::string where = std::string(track ? "on a track" : "in a street") + (left ? ", on the left" : "");
		Check(fine, "nobody touches in a yard for trams " + where);
		for (uint32_t id : ids) Check(visits[id] >= 4, "it drives between both yards: " + t.Status(id), visits[id]);
		Check(out == 0, "a tram stands inside with its whole length", out);
		Check(most >= 2, "several at a time", double(most));
		Check(jump < 2, "and never jumps", jump);
		if (track) continue;
		const uint32_t lost = t.Buy(depot, "Silver birch", {t.To(wheels)}), buses = t.Shed(a, 100, -1), bus = t.Buy(buses, "Swallowtail", {t.To(from)});
		t.Run(1500);
		Check(t.V(lost).state != TrainState::AtStation && t.V(bus).state != TrainState::AtStation, "a tram doesn't use the bays of buses, and a bus not those of trams");
		const std::vector<uint8_t> save = t.tr.Save();
		Traffic copy(1);
		Check(copy.Restore(save, t.tr.Map()->net) && copy.Save() == save, "saved with trams inside");
	}
	/* The shape: smooth ways, no tighter than rails can be laid. */
	Test t;
	const uint32_t a = t.Road({0, 0}, {250, 0}, RoadKind::Street, 0, true);
	t.Ready();
	t.Bays(a, 20, 4, 1, StopKind::Bus, nullptr, true);
	double tight = 1e9;
	for (auto &[id, b] : t.st.Plan()->berths) for (BayPart part : {BayPart::In, BayPart::Out, BayPart::Join}) for (bool far : {false, true}) {
		const std::vector<Vec3> line = BayLine(*t.tr.Map(), b, 50, part, far);
		for (size_t i = 4; i + 4 < line.size(); i++) {
			const Vec2 p = (line[i].XY() - line[i - 4].XY()), q = (line[i + 4].XY() - line[i].XY());
			const double turn = std::abs(std::atan2(p.Cross(q), p.Dot(q)));
			if (turn > 0.01) tight = std::min(tight, p.Length() / turn);
		}
	}
	Check(tight > 8, "its bends", tight);
}

static void TestYard()
{
	/* A bus turns into its depot, right behind another one that stands. Who joins the game then must see both in the same order. */
	int other = 0, inside = 0;
	for (int brake = 36; brake < 62; brake += 2) {
		Test t(7, Quiet(1985));
		const uint32_t a = t.Road({0, 0}, {300, 0}), b = t.Road({300, 0}, {600, 0});
		t.Ready();
		const uint32_t depot = t.Shed(a, 60), one = t.Stop(b, 200, StopKind::Bus, 0, 0, 28), two = t.Stop(a, 200, StopKind::Bus, 0, 0, 28);
		std::vector<uint32_t> ids;
		for (int i = 0; i < 4; i++) ids.push_back(t.Buy(depot, "Dragonfly", {t.To(one), t.To(two)}));
		uint32_t stands = 0;
		auto join = [&] { Traffic copy(1); other += !copy.Restore(t.tr.Save(), t.tr.Map()->net) || copy.Standing() != t.tr.Standing(); };
		t.Run(6000, [&] {
			if (!stands) for (uint32_t id : ids) {
				const RoadVehicle &v = t.V(id);
				if (v.state != TrainState::Driving || v.way.size() != 1 || v.way.back().lane.edge != a) continue;
				const double past = v.way.back().from + v.head - (v.way.back().lane.forward ? 60 : 240) - v.body + brake;
				if (past < 2 || past > 3) continue;
				stands = id;
				t.Do(RunTrain{id, false});
				for (uint32_t o : ids) if (o != id) t.Do(SendToDepot{o, false});
				break;
			}
			if (stands) for (uint32_t id : ids) if (const RoadVehicle &v = t.V(id); v.state == TrainState::Driving && !v.way.empty() && v.way.back().type == Strip::Type::In) { inside++; join(); }
		});
	}
	Check(inside > 20, "a bus turns in behind one that stands", inside);
	Check(other == 0, "a copy has both in the same order", other);
	for (bool left : {false, true}) {
		Test t(7, Quiet(1985));
		const uint32_t a = t.Road({0, 0}, {300, 0}), b = t.Road({300, 0}, {600, 0}), c = t.Road({600, 0}, {900, 0});
		(void)c;
		t.Ready();
		if (left) { auto s = t.Copy(); s->left_hand = true; t.tr.SetStreets(t.tr.Map()->net, s); }
		uint32_t slab = 0;
		const uint32_t depot = t.Shed(a, 60), yard = t.Bays(b, 100, 6, 1, StopKind::Bus, &slab), far = t.Stop(a, 200, StopKind::Bus, 0, 0, 28), other = t.Bays(b, 20, 4, -1);
		std::vector<uint32_t> ids;
		Order stand = t.To(yard);
		stand.stand = 1200; // A minute, as if many people get in.
		for (int i = 0; i < 14; i++) ids.push_back(t.Buy(depot, i % 3 ? "Dragonfly" : "Swallowtail", {stand, t.To(i % 2 ? other : far)}));
		t.e.Step(t);
		std::map<uint32_t, int> visits, bays;
		std::map<uint32_t, TrainState> was;
		size_t most = 0;
		bool aside = true;
		const bool fine = t.Run(24000, [&] {
			std::set<uint32_t> taken;
			for (uint32_t id : ids) {
				RoadVehicle &v = t.V(id);
				const bool now = v.state == TrainState::AtStation && !v.way.empty() && v.way.back().court == slab;
				if (now && was[id] != v.state) { visits[id]++; bays[v.goal]++; }
				if (now) { aside &= taken.insert(v.goal).second; Vec3 p; aside &= t.tr.Point(v, 0, p) && t.tr.Point(v, v.body, p) && OnBays(t.st.Plan()->slabs.at(slab), p.XY(), 0.1); }
				was[id] = v.state;
			}
			most = std::max(most, taken.size());
		});
		Check(fine, left ? "a yard where they drive on the left" : "nobody touches in a yard");
		int least = 1000;
		for (uint32_t id : ids) least = std::min(least, visits[id]);
		Check(least >= 3, "everybody gets a bay", least);
		Check(aside, "each has its own bay, and stands beside the road");
		Check(most >= 3 && bays.size() >= 4, "several at a time", double(most));
		const std::vector<uint8_t> save = t.tr.Save();
		Traffic copy(1);
		Check(copy.Restore(save, t.tr.Map()->net) && copy.Save() == save, "saved with vehicles inside");
		auto without = std::make_shared<Layout>(*t.st.Plan());
		without->slabs.erase(slab);
		while (t.tr.Danger(*without).empty() && t.e.clock.tick < 40000) t.Step();
		Check(!t.tr.Danger(*without).empty(), "not away while somebody is inside: " + t.tr.Danger(*without));
	}
	/* A road is divided beside a yard while they drive in and out. */
	Test t;
	const uint32_t a = t.Road({0, 0}, {400, 0});
	t.Ready();
	const uint32_t depot = t.Shed(a, 40), yard = t.Bays(a, 200, 4), stop = t.Stop(a, 120);
	std::vector<uint32_t> ids;
	for (int i = 0; i < 6; i++) ids.push_back(t.Buy(depot, "Dragonfly", {t.To(yard), t.To(stop)}));
	while (t.tr.vehicles.at(ids[3]).way.empty() || !t.V(ids[3]).way.back().court) t.Step();
	std::vector<uint32_t> made, parts;
	auto next = std::make_shared<Network>(*t.net);
	next->Split(a, {160}, made, parts);
	for (uint32_t n = 1; n < next->nodes.size(); n++) UpdateCuts(*next, n);
	const std::map<uint32_t, std::vector<uint32_t>> split{{a, parts}};
	t.st.SetLayout(FollowSplit(t.st.Plan(), *t.net, *next, split), t.e, t.Here());
	StreetsPtr streets = FollowSplit(t.tr.Plan(), *next, split);
	t.tr.SetStreets(next, streets, split);
	t.net = std::make_shared<Network>(*next);
	Traffic copy(1);
	Check(copy.Restore(t.tr.Save(), t.tr.Map()->net), "a road divided beside a yard");
	std::map<uint32_t, int64_t> last;
	Check(t.Run(8000, [&] { for (uint32_t id : ids) if (t.V(id).state == TrainState::AtStation) last[id] = t.e.clock.tick; }), "and they go on");
	int going = 0;
	for (uint32_t id : ids) going += last[id] > t.e.clock.tick - 5000;
	Check(going == 6, "all of them", going);
}

/** A queue creeps past a depot without any gap. Its buses must come out all the same, one between two others. */
static void TestGate()
{
	Test t(7, Quiet(1985));
	const uint32_t a = t.Road({0, 0}, {500, 0}), b = t.Road({500, 0}, {900, 0});
	t.Ready();
	const uint32_t first = t.Shed(a, 60), second = t.Shed(a, 450), one = t.Stop(b, 40, StopKind::Bus, 0, 0, 28), two = t.Stop(b, 300, StopKind::Bus, 0, 0, 28);
	Order stand = t.To(one);
	stand.stand = 1200;
	std::vector<uint32_t> ids, late;
	for (int i = 0; i < 40; i++) ids.push_back(t.Buy(first, "Dragonfly", {stand, t.To(two)}));
	t.Run(16000);
	for (int i = 0; i < 4; i++) late.push_back(t.Buy(second, "Dragonfly", {stand, t.To(two)}));
	std::map<uint32_t, int64_t> out;
	const int64_t begin = t.e.clock.tick;
	const bool fine = t.Run(12000, [&] {
		for (uint32_t id : late) if (t.V(id).state != TrainState::InDepot && !out.contains(id)) out[id] = t.e.clock.tick - begin;
	});
	Check(fine, "nobody touches at the gate");
	Check(out.size() == late.size(), "all buses of the second depot are on the road", double(out.size()));
	Check(t.News(NewsKind::TrainJam) == 1, "and after three months the news says that they wait", t.News(NewsKind::TrainJam));
	for (auto &[id, tick] : out) std::printf("     after %.0f s\n", double(tick) / 20);
	/* Who is stopped while it waits holds nobody up. */
	const uint32_t last = t.Buy(second, "Dragonfly", {stand, t.To(two)});
	t.Run(tune::ROAD_PATIENCE + 200, [&] { if (!t.V(last).borrowed.empty()) t.Do(RunTrain{last, false}); });
	Check(t.V(last).borrowed.empty(), "a stopped one gives the road back", double(t.V(last).borrowed.size()));
}

/** A truck stands in the road until it is full, which never happens. The news names it, once for the first one that it holds up, and not for those that want to load there too. */
static void TestKeeper()
{
	Test t;
	const uint32_t a = t.Road({0, 0}, {600, 0}), b = t.Road({600, 0}, {900, 0});
	t.Ready();
	const uint32_t yard = t.Shed(a, 60), mine = t.Stop(a, 400, StopKind::Truck), there = t.Stop(b, 100, StopKind::Truck), back = t.Stop(b, 200, StopKind::Truck);
	t.Buy(yard, "Ox", {t.To(mine, Loading::FullAll), t.To(there)});
	t.Run(3000);
	t.Buy(yard, "Ox", {t.To(mine, Loading::FullAll), t.To(there)});
	t.Run(3 * tune::MONTH_TICKS + 1000);
	Check(t.News(NewsKind::TrainJam) == 0, "who waits for the same place is no news", t.News(NewsKind::TrainJam));
	for (int i = 0; i < 2; i++) t.Buy(yard, "Ox", {t.To(there), t.To(back)});
	t.Run(5 * tune::MONTH_TICKS);
	Check(t.News(NewsKind::TrainJam) == 1, "who is held up for three months on the way to another place is", t.News(NewsKind::TrainJam));
	for (const rv::News &n : t.e.news) if (n.kind == NewsKind::TrainJam) std::printf("      %s\n", n.text.c_str());
}

/** In and out from the other side of the road, among others who only pass. */
static void TestAcross()
{
	for (bool left : {false, true}) {
		Test t(11, Quiet(1985));
		/* A long road without a crossing in the middle: whoever can't cross has to go around at its end. */
		const uint32_t a = t.Road({0, 0}, {700, 0}), b = t.Road({700, 0}, {1400, 0});
		t.Ready();
		if (left) { auto s = t.Copy(); s->left_hand = true; t.tr.SetStreets(t.tr.Map()->net, s); }
		uint32_t slab = 0;
		const uint32_t depot = t.Shed(a, 60), yard = t.Bays(a, 300, 5, left ? -1 : 1, StopKind::Bus, &slab), east = t.Stop(b, 500), west = t.Stop(a, 150);
		{ auto l = std::make_shared<Layout>(*t.st.Plan()); l->slabs.at(slab).cover = 1; t.st.SetLayout(l, t.e, t.Here()); }
		std::vector<uint32_t> ids, others;
		Order stand = t.To(yard);
		stand.stand = 300;
		for (int i = 0; i < 9; i++) ids.push_back(t.Buy(depot, i % 3 ? "Dragonfly" : "Swallowtail", {stand, t.To(i % 2 ? east : west)}));
		for (int i = 0; i < 6; i++) others.push_back(t.Buy(depot, "Dragonfly", {t.To(east), t.To(west)}));
		const BayHall hall = HallOver(*t.tr.Map(), *t.st.Plan(), t.st.Plan()->slabs.at(slab));
		std::map<uint32_t, int> visits;
		std::map<uint32_t, TrainState> was;
		std::set<uint32_t> in, out;
		double column = 1e9;
		size_t inside = 0;
		const bool fine = t.Run(30000, [&] {
			for (uint32_t id : ids) {
				RoadVehicle &v = t.V(id);
				if (v.state == TrainState::AtStation && was[id] != v.state && v.way.back().court == slab) visits[id]++;
				was[id] = v.state;
				for (const Strip &s : v.way) if (s.across > 0) (s.type == Strip::Type::In ? in : out).insert(id);
				if (v.way.empty() || !v.way.back().court || t.e.clock.tick % 5) continue;
				for (double d = 0.5; d < v.body; d += 1) if (Vec3 p; t.tr.Point(v, d, p)) {
					for (Vec2 c : hall.columns) column = std::min(column, (c - p.XY()).Length());
					const Vec2 q = p.XY() - hall.p.XY();
					inside += std::abs(q.Dot(hall.front)) < hall.depth / 2 && std::abs(q.Cross(hall.front)) < hall.length / 2;
				}
			}
		});
		int least = 1000;
		for (uint32_t id : ids) least = std::min(least, visits[id]);
		Check(fine, left ? "the same where they drive on the left" : "nobody touches where they cross the road");
		Check(in.size() >= 3 && out.size() >= 3, "they come in and leave across the road", double(in.size() * 100 + out.size()));
		Check(least >= 3, "everybody gets a bay", least);
		Check(hall.columns.size() == 18 && inside > 1000 && column > 1.5, "they stand in the building, and never touch its columns: metres from the nearest", column);
		Traffic copy(1);
		Check(copy.Restore(t.tr.Save(), t.tr.Map()->net) && copy.Save() == t.tr.Save(), "saved meanwhile");
		size_t borrowed = 0;
		for (uint32_t id : ids) if (t.V(id).state == TrainState::AtStation) borrowed += t.V(id).borrowed.size();
		Check(borrowed == 0, "who stands in a bay leaves the road to others");
	}
}

int main(int argc, char **argv)
{
	const std::map<std::string, void (*)()> parts{{"drive", TestDrive}, {"city", TestCity}, {"carts", TestCarts}, {"stops", TestStops}, {"clear", TestClear}, {"lanes", TestLanes}, {"pass", TestPass}, {"oncoming", TestOncoming}, {"homes", TestHomes}, {"gates", TestGates}, {"trams", TestTrams}, {"ring", TestRing}, {"yard", TestYard}, {"tramyard", TestTramYard}, {"layby", TestLayby}, {"gate", TestGate}, {"keeper", TestKeeper}, {"across", TestAcross}, {"build", TestBuild}, {"change", TestChange}, {"wild", TestWild}, {"large", TestLarge}, {"same", TestSame}};
	for (auto &[name, test] : parts) if (argc < 2 || name == argv[1]) test();
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
