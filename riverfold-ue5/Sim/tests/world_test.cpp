// Riverfold: checks of a whole game on a new map: roads, tracks, bridges, trees and undo.
// world_test PART runs one part. The parts are in main().
#include "common.h"

static std::shared_ptr<const MapPlan> SmallMap(uint32_t seed, Climate climate = Climate::Mild, int size = 4)
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = seed; c.width = c.depth = size; c.climate = climate;
	return MapPlan::Make(c, Threads);
}

/** A game with so much money that only the rules of building matter. */
static NewGame Rich(std::shared_ptr<const MapPlan> map)
{
	NewGame g;
	g.map = std::move(map);
	g.settings[Setting::Unlimited] = 1;
	return g;
}
/** Land, roads, trees and money. The books also remember what was undone. */
static uint64_t Undone(const World &w)
{
	uint64_t h = w.land.Digest() * 31 + w.Trees()->Digest() * 7 + w.Bare().Digest();
	for (const EdgePtr &e : w.Net()->edges) h += e != nullptr;
	return h * 1000003 + uint64_t(w.Money()->companies.at(1).cash);
}
static int64_t Cash(const World &w) { return w.Money()->companies.at(1).cash; }

/** The first place where a river of at least this width runs far enough inside the map, and the way across it. */
static bool FindRiver(const MapPlan &map, double width, Vec2 &p, Vec2 &across, double &level)
{
	for (const River &r : map.Rivers()) for (size_t i = 4; i + 4 < r.points.size(); i++) {
		const RiverPoint &a = r.points[i];
		if (a.lake || a.width < width || a.p.z < 3 || !map.Inside(a.p.x, a.p.y, 400)) continue;
		p = a.p.XY(); level = a.p.z;
		across = (r.points[i + 2].p.XY() - r.points[i - 2].p.XY()).Unit().Left();
		return true;
	}
	return false;
}

static void TestJoin()
{
	auto map = SmallMap(7);
	World w(Rich(map), Threads);
	const uint64_t first = w.Digest();
	const uint64_t start = Undone(w);
	const int64_t cash = Cash(w);
	std::string why;
	bool roads = true;
	for (const EdgePtr &e : w.Net()->edges) roads &= !e || e->kind == Kind::Road;
	Check(w.trains.empty() && roads && w.Net()->edges.size() > 20 && w.Houses()->empty() && w.Trees() && w.Map() == map, "a new map begins with the streets of its towns, without tracks and trains");
	Check(std::abs(w.land.Height(100.5, 200.5) - map->Height(100.5, 200.5)) < 0.2, "the land is that of the map");

	Vec2 p, across;
	double level = 0;
	int rivers = 0, bridges = 0;
	for (uint32_t seed = 7; seed < 23; seed++) {
		auto other = SmallMap(seed, Climate::Mild, 8);
		if (!FindRiver(*other, 7, p, across, level)) continue;
		World v(Rich(other), Threads);
		rivers++;
		Result r = v.Do(Line(Kind::Road, p - across * 90, p + across * 90), Threads);
		if (!r.ok) {
			std::printf("  seed %u: %s\n", seed, r.message.c_str());
			for (const char *town : {"road", "crossing", "house"}) if (r.message.find(town) != std::string::npos) { rivers--; break; } // A town lies there. Water is never the reason.
			continue;
		}
		Hit hit = v.Net()->Nearest(p, 5, Kind::Road);
		const Edge &e = *v.Net()->GetEdge(hit.edge);
		bool dry = v.land.Water(p.x, p.y, v.land.Height(p.x, p.y)) != Terrain::NO_WATER;
		bridges += e.OnBridge(hit.s) && e.Z(hit.s) > level + 2 && dry && Healthy(v, why);
		if (!why.empty()) std::printf("  seed %u: %s\n", seed, why.c_str());
	}
	Check(rivers >= 6 && bridges * 10 >= rivers * 7, "a road across a river high in the land becomes a bridge above its water", bridges);
	std::printf("  %d rivers\n", rivers);

	double x = map->Half().x;
	Result r = w.Do(Line(Kind::Road, {x - 200, 0}, {x - 20, 0}), Threads);
	Check(!r.ok && r.message.find("edge") != std::string::npos, "no road beyond the edge of a small map");
	r = w.Do({1, Sculpt{Brush::Raise, Mm(x + 50), 0, 50000, 1000, 50000, 0, 0}}, Threads);
	Check(!r.ok && w.Digest() == first, "no digging beyond the edge, and a refused command changes nothing");

	/* Trees: under a road they go, and undo brings back the same ones. */
	Vec2 wood{};
	int most = 0;
	for (double b = -1500; b <= 1500; b += 100) for (double a = -1500; a <= 1500; a += 100) if (int n = w.Trees()->Count({a, b}, 60); n > most && map->Slope(a, b) < 0.06 && map->RiverDistance(a, b) > 200) { most = n; wood = {a, b}; }
	Command road = Line(Kind::Road, wood - Vec2{80, 0}, wood + Vec2{80, 0});
	Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(road.what).draft, w.Around().get());
	auto before = w.Trees();
	r = w.Do(road, Threads);
	int left = 0;
	for (const Tree &t : w.Trees()->In(wood - Vec2{80, 20}, wood + Vec2{80, 20})) left += w.Net()->Nearest(t.p, 10, Kind::Road).edge != 0;
	Check(r.ok && r.cost == plan.cost && plan.trees > 5 && left == 0, ("a road through a wood fells the trees, and the plan knew the price " + r.message).c_str(), plan.trees);
	Check(before->Count(wood, 100) > w.Trees()->Count(wood, 100) && w.Bare().At(wood.x, wood.y, 0) == 1, "an old copy of the woods stays as it was, and the earth is bare");
	Check(w.Do({1, Undo{}}, Threads).ok && Undone(w) == start && Cash(w) == cash, "undo brings back land, trees, earth and money");

	/* Undo when a new month has come, and other trees have grown. After more than a minute it is too late. */
	while (w.tick % World::MONTH != World::MONTH - 500) w.Step();
	w.Do(road, Threads);
	const int month = w.Trees()->month, count = before->Count(wood, 100);
	for (int i = 0; i < 1000; i++) w.Step();
	Check(w.Trees()->month == month + 1 && w.Do({1, Undo{}}, Threads).ok && std::abs(w.Trees()->Count(wood, 100) - count) < 12, "undo in the next month gives the trees back too", w.Trees()->Count(wood, 100) - count);
	for (int i = 0; i < 12 * World::MONTH; i++) w.Step();
	Check(w.Bare().At(wood.x, wood.y, w.Trees()->month) == 0, "the earth is green again after ten months");

	Vec2 open = w.town + Vec2{0, 400};
	const int64_t money = Cash(w);
	r = w.Do({1, PlantTrees{Mm(open.x), Mm(open.y), 60000, TreeKind::Birch, 80}}, Threads);
	Check(r.ok && r.cost > 0 && Cash(w) == money - r.cost, "planting trees costs money", double(r.cost) / 100);
	r = w.Do({1, FellTrees{Mm(open.x), Mm(open.y), 60000}}, Threads);
	Check(r.ok && w.Trees()->Count(open, 60) == 0, "felling clears the circle");
	Check(!w.Do({1, FellTrees{Mm(open.x), Mm(open.y), 60000}}, Threads).ok, "nothing left to fell");
	size_t plants = 0;
	double t = Now();
	for (int k = 0; k < 4; k++) plants += PlantsIn(w.land, *w.Trees(), k % 2 * 256 - 256, k / 2 * 256 - 256, 256).size();
	Check(plants == PlantsIn(w.land, *w.Trees(), -256, -256, 512).size(), "squares of plants fit together", double(plants));
	std::printf("  plants of 512 x 512 m twice: %.1f ms\n", Now() - t);
	World region(SEED, Threads);
	Check(!region.Trees() && !region.Do({1, PlantTrees{0, 0, 60000, TreeKind::Mix, 80}}, Threads).ok, "the test region has no living woods");
}

/** Industries and money in the world. */
static void TestEconomy()
{
	double t = Now();
	World w(TheFirstGame(Threads), Threads);
	std::printf("the first game is ready in %.0f ms, %zu industries\n", Now() - t, w.Money()->industries.size());
	World again(TheFirstGame(Serial), Serial);
	Check(w.Digest() == again.Digest() && w.Money()->companies.size() == 1 && Cash(w) > 0, "the first game begins the same each time, with a company that has money");
	const Economy &e = *w.Money();
	bool flat = true, clear = true, refused = true;
	for (auto &[id, i] : e.industries) {
		for (const WorksSite::Part &p : i.site->parts) { flat &= std::abs(w.land.Height(p.p.x, p.p.y) - p.p.z) < 0.6; clear &= w.Trees()->Count(p.p.XY(), 5) == 0; }
		Vec2 m = i.site->Middle();
		Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(Line(Kind::Road, m - Vec2{100, 0}, m + Vec2{100, 0}).what).draft, w.Around().get());
		/* An end that joins a street may lead the road round the industry. */
		if (plan.ok) for (const Vec3 &p : plan.line) refused &= i.site->Distance(p.XY()) > 5;
	}
	Check(flat && clear, "industries stand on flat ground without trees");
	Check(refused, "no road goes through an industry");
	std::string why;
	Vec2 o = w.town;
	int64_t cash = Cash(w), paid = 0;
	Result last;
	int n = 0;
	for (; n < 400; n++) {
		uint64_t before = w.Digest();
		last = w.Do(Line(Kind::Road, o + Vec2{n * 30.0 - 4000, -2500}, o + Vec2{n * 30.0 - 4000, -1700}), Threads);
		if (last.ok) paid += last.cost; else if (last.message.find("costs") != std::string::npos) { Check(w.Digest() == before, "a refusal for lack of money changes nothing"); break; }
	}
	Check(last.message.find("and you have") != std::string::npos && Cash(w) == cash - paid && Cash(w) >= 0, "money runs out: " + last.message, n);
	Check(e.companies.at(1).named, "the company is called " + e.companies.at(1).name);
	Check(w.Do({1, EconomyCommand{Borrow{0}}}, Threads).ok && Cash(w) > 0, "a loan");
	Command head{1, EconomyCommand{PlaceHead{Mm(o.x + 200), Mm(o.y - 700), 30000}}};
	Result h;
	for (int k = 0; k < 30 && !h.ok; k++) { head.what = EconomyCommand{PlaceHead{Mm(o.x + 200 + k * 40), Mm(o.y - 700), 30000}}; h = w.Do(head, Threads); }
	const Headquarters &q = e.companies.at(1).head;
	Vec2 at{q.x / 1000.0, q.y / 1000.0};
	Check(h.ok && !h.tiles.empty() && w.changed.empty() && std::abs(w.land.Height(at.x, at.y) - q.z) < 0.3, "headquarters on flat ground " + h.message);
	Check(!w.Do(Line(Kind::Road, at - Vec2{60, 0}, at + Vec2{60, 0}), Threads).ok, "no road through the headquarters");
	for (int k = 0; k < 8; k++) w.Do({1, Sculpt{Brush::Lower, Mm(at.x), Mm(at.y), 40000, 3000, 50000, 0, 0}}, Threads);
	Check(std::abs(w.land.Height(at.x, at.y) - q.z) < 0.3, "nobody can dig below the headquarters");
	t = Now();
	for (int i = 0; i < 3 * 12 * World::MONTH; i++) w.Step();
	std::printf("three years in %.0f ms: %.4f ms a step, now %s\n", Now() - t, (Now() - t) / (36 * World::MONTH), TextOf(e.Today()).c_str());
	Check(e.Today().year == e.settings[Setting::FirstYear] + 3 || e.Today().month == 12, "the calendar runs");
}

/** Wild building on new maps in every climate. */
/** Who owns what, what digging costs, and how long undo works. */
static void TestProperty()
{
	auto map = SmallMap(7);
	World w(Rich(map), Threads);
	w.Do({2, EconomyCommand{StartCompany{}}, 2}, Threads);
	const Economy &e = *w.Money();
	/* A flat dry place without streets. */
	Vec2 a{};
	Result r;
	for (double y = -1200; y <= 1200 && !r.ok; y += 90) for (double x = -1200; x <= 1200 && !r.ok; x += 90) {
		a = {x, y};
		if (w.Net()->Nearest(a, 300, Kind::Road).edge || map->RiverDistance(x, y) < 250 || map->Slope(x, y) > 0.03) continue;
		r = w.Do(Line(Kind::Track, a, a + Vec2{300, 0}), Threads);
	}
	Check(r.ok, "a track of company 1 " + r.message);
	auto as = [](Command c, uint8_t company) { c.company = c.player = company; return c; };
	const Vec2 m = a + Vec2{150, 0};
	uint64_t before = w.Digest();
	r = w.Do(as({2, Remove{Mm(m.x), Mm(m.y)}}, 2), Threads);
	Check(!r.ok && w.Digest() == before, "company 2 cannot remove it: " + r.message);
	r = w.Do(as(Line(Kind::Track, a + Vec2{300, 0}, a + Vec2{500, 0}), 2), Threads);
	Check(!r.ok, "or go on from it: " + r.message);
	r = w.Do(as(Line(Kind::Track, m - Vec2{0, 120}, m + Vec2{0, 120}), 2), Threads);
	Check(!r.ok, "or cross it at the same height: " + r.message);
	r = w.Do(as({7, Undo{}}, 7), Threads);
	Check(!r.ok && !w.Do(as({7, Sculpt{Brush::Raise, Mm(a.x), Mm(a.y), 30000, 1000, 50000, 0, 0}}, 7), Threads).ok, "a company that does not exist does nothing: " + r.message);
	Check(w.Do({1, Remove{Mm(m.x), Mm(m.y)}}, Threads).ok, "the owner can remove it");
	w.Do({1, Undo{}}, Threads);
	std::string why;
	bool ok = Healthy(w, why);
	Check(ok, "it is sound " + why);

	/* Digging. */
	const int64_t cash = e.companies.at(1).cash;
	before = w.land.Digest();
	const Vec2 hill = a + Vec2{150, 160};
	int64_t cost = 0;
	const double low = w.land.Height(hill.x, hill.y);
	for (int i = 0; i < 100; i++) cost += w.Do({1, Sculpt{Brush::Raise, Mm(hill.x), Mm(hill.y), 40000, 1000, 50000, 0, 77}}, Threads).cost;
	std::printf("  a hill of %.1f m costs %.0f\n", w.land.Height(hill.x, hill.y) - low, double(cost) / 100);
	Check(cost > 0 && e.companies.at(1).cash == cash - cost, "earth costs money", double(cost) / 100);
	r = w.Do({1, Undo{}}, Threads);
	Check(r.ok && w.land.Digest() == before && e.companies.at(1).cash == cash, "undo of the whole stroke gives it back");

	/* Bridges. */
	auto price = [&](double up) { return MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(Line(Kind::Road, hill - Vec2{60, 0}, hill + Vec2{60, 0}, up, up).what).draft, w.Around().get()); };
	Plan b8 = price(8), b30 = price(30), b80 = price(80), wrong = price(2000000);
	Check(b8.ok && b30.ok && b30.cost > b8.cost * 3 / 2 && !b80.ok && !wrong.ok, "a higher bridge costs more: " + b80.problem, double(b30.cost) / double(b8.cost));

	/* Undo has its time. */
	r = w.Do(Line(Kind::Road, hill - Vec2{60, 0}, hill + Vec2{60, 0}), Threads);
	for (int i = 0; i < World::UNDO_STEPS + 5; i++) w.Step();
	Result late = w.Do({1, Undo{}}, Threads);
	Check(r.ok && !late.ok, late.message);

	/* No money left. */
	World poor([&] { NewGame g; g.map = map; return g; }(), Threads);
	before = 0;
	for (int i = 0; i < 3000; i++) {
		if (i % 100 == 0) before = poor.land.Digest();
		r = poor.Do({1, Sculpt{Brush::Raise, Mm(hill.x + (i % 7) * 60), Mm(hill.y), 60000, 3000, 50000, 0, 5}}, Threads);
		if (!r.ok) break;
	}
	Check(!r.ok && poor.Money()->companies.at(1).cash > -100, "without money the brush stops: " + r.message, double(poor.Money()->companies.at(1).cash) / 100);
}

static void TestWild(uint32_t seed)
{
	auto map = SmallMap(seed, Climate(seed % 3));
	World w(Rich(map), Threads);
	const uint64_t first = Undone(w);
	Random r{seed};
	std::string why;
	bool healthy = true, exact = true;
	int built = 0;
	double worst_plan = 0, worst_do = 0;
	Vec2 river = w.town, across;
	double level;
	FindRiver(*map, 6, river, across, level);
	for (int i = 0; i < 700 && healthy && exact; i++) {
		Command c = Wild(w, r, i % 3 == 0 ? w.town : i % 3 == 1 ? river : map->Half() * 0.9, 500);
		if (i % 23 == 0) c.what = PlantTrees{Mm(river.x), Mm(river.y), Mm(20 + r.Below(200)), TreeKind::Mix, int32_t(1 + r.Below(100))};
		if (i % 41 == 0) c.what = FellTrees{Mm(river.x), Mm(river.y), Mm(20 + r.Below(100))};
		if (auto *b = std::get_if<Build>(&c.what)) { auto trees = w.Around(); double t = Now(); MakePlan(w.land, *w.Net(), *w.Houses(), b->draft, trees.get()); worst_plan = std::max(worst_plan, Now() - t); }
		uint64_t before = i % 5 == 0 ? w.Digest() : 0;
		NetworkPtr net = w.Net();
		double t = Now();
		Result res = w.Do(c, Threads);
		worst_do = std::max(worst_do, Now() - t);
		if (!res.ok && before) exact &= w.Digest() == before;
		if (res.ok && w.Net() != net) { built++; healthy = Healthy(w, why); }
	}
	std::printf("built %d, longest plan %.1f ms, longest build %.1f ms\n", built, worst_plan, worst_do);
	Check(healthy && built > 80, ("wild drawing on a new map leaves a healthy network " + why).c_str(), built);
	Check(exact, "a refused command changes nothing");
	World u(Rich(map), Threads);
	for (int i = 0; i < 39; i++) u.Do(Wild(u, r, river, 400), Threads);
	while (u.Do({1, Undo{}}, Threads).ok) {}
	Check(u.trains.size() > 0 || Undone(u) == first, "undo brings back the exact map");
}

static void TestLines()
{
	MapChoices choices;
	choices.rules = LandRules();
	choices.seed = 11; choices.width = choices.depth = 8; choices.relief = Relief::Mountains;
	auto map = MapPlan::Make(choices, Threads);
	World w(Rich(map), Threads);
	std::string why;
	/* A line straight through a mountain. */
	Draft d;
	Plan plan;
	for (int i = 0; i < 6000 && plan.tunnel_length < 200; i++) {
		Vec2 a{(Hash01(i, 1, 9) - 0.5) * 7000, (Hash01(i, 2, 9) - 0.5) * 7000}, b = a + Vec2{0, 700};
		if (w.land.Height(a.x, a.y + 350) < w.land.Height(a.x, a.y) + 30) continue;
		d = std::get<Build>(Line(Kind::Track, a, b).what).draft;
		d.steady = true;
		plan = MakePlan(w.land, *w.Net(), *w.Houses(), d, w.Around().get());
		if (!plan.ok) plan.tunnel_length = 0;
	}
	Check(plan.ok && plan.tunnel_length > 200, "a straight line goes through a mountain in a tunnel", plan.tunnel_length);
	const uint64_t before = Undone(w);
	const Vec2 middle = plan.line[plan.line.size() / 2].XY();
	const double top = w.land.Height(middle.x, middle.y);
	Result r = w.Do({1, Build{d}}, Threads);
	Check(r.ok && Healthy(w, why), "it is built, and sound " + r.message + why, double(r.cost) / 100);
	Check(w.land.Height(middle.x, middle.y) == top && w.Net()->Nearest(middle, 5, Kind::Track).edge == 0 && w.Net()->Nearest(middle, 5, Kind::Track, true).edge != 0, "the mountain above it stays");
	std::printf("  a line of %.0f m with %.0f m tunnel costs %.0f, %.0f for each metre\n", plan.length, plan.tunnel_length, double(r.cost) / 100, double(r.cost) / 100 / plan.length);
	const EdgePtr e = w.Net()->edges[w.Net()->Nearest(middle, 5, Kind::Track, true).edge];
	size_t mouth = 0;
	while (e->bridge[mouth] != uint8_t(Bed::Tunnel)) mouth++;
	const Vec2 in = e->line[mouth + 2];
	int64_t dug = 0;
	Result dig;
	for (int i = 0; i < 400; i++) { dig = w.Do({1, Sculpt{Brush::Lower, Mm(in.x), Mm(in.y), 20000, 1000, 50000, 0, 5}}, Threads); if (!dig.ok) break; dug += dig.cost; }
	Check(!dig.ok && Healthy(w, why), "digging stops above the tunnel: " + dig.message + why, double(dug) / 100);
	if (dug) w.Do({1, Undo{}}, Threads);
	/* A road over the top, and a wire through the tunnel. */
	r = w.Do(Line(Kind::Road, middle - Vec2{40, 0}, middle + Vec2{40, 0}), Threads);
	Check(r.ok || r.message.find("steep") != std::string::npos, "a road goes over it " + r.message);
	if (r.ok) w.Do({1, Undo{}}, Threads);
	r = w.Do({1, ChangeRail{Mm(middle.x), Mm(middle.y), Mm(middle.x), Mm(middle.y), Rail::Electric}}, Threads);
	Check(r.ok && r.cost > 0 && w.Net()->GetEdge(e->id)->rail == Rail::Electric, "wires above the track " + r.message, double(r.cost) / 100);
	w.Do({1, Undo{}}, Threads);
	Check(w.Do({1, Undo{}}, Threads).ok && Undone(w) == before, "undo brings the mountain back");

	/* In two parts, which meet just inside the hill: the second one is a tunnel first, and has the mouth. */
	{
		size_t out = plan.line.size() - 1;
		while (plan.state[out] != 3) out--;
		int good = 0, tried = 0, both = 0, sound_both = 0;
		for (size_t back = 1; back < 12; back += 2) {
			const Vec3 q = plan.line[out - back];
			Draft one = d, two = d;
			one.bx = two.ax = Mm(q.x); one.by = two.ay = Mm(q.y);
			one.b_up = two.a_up = Mm(q.z - w.land.Height(q.x, q.y));
			one.exact = true;
			const Result first = w.Do({1, Build{one}}, Threads);
			if (!first.ok) { std::printf("  first part: %s\n", first.message.c_str()); continue; }
			tried++;
			const Result second = w.Do({1, Build{two}}, Threads);
			const bool sound = Healthy(w, why);
			good += sound && (!second.ok || MouthsIn(*w.Net(), middle - Vec2{1500, 1500}, middle + Vec2{1500, 1500}).size() == 2);
			if (!second.ok || !sound) std::printf("  second part: %s %s\n", second.message.c_str(), why.c_str());
			if (second.ok) w.Do({1, Undo{}}, Threads);
			w.Do({1, Undo{}}, Threads);
			/* Both with one click, first the short one before the hill: then the long one is planned while the cutting of the short one is not there yet. */
			if (w.Do({1, Build{two, {one}}}, Threads).ok) {
				both++;
				if (Healthy(w, why) && MouthsIn(*w.Net(), middle - Vec2{1500, 1500}, middle + Vec2{1500, 1500}).size() == 2) sound_both++; else std::printf("  together: %s\n", why.c_str());
				w.Do({1, Undo{}}, Threads);
			}
		}
		Check(both > 0 && sound_both == both, "also when both are built at once, with a mouth at each end", sound_both);
		Check(tried > 0 && good == tried && Undone(w) == before, "a tunnel in two parts keeps the ground above it", good);
	}

	/* A second track through the mountain shares the mouths. A third one a little further has no room for its own. */
	w.Do({1, Build{d}}, Threads);
	Draft twin = d;
	twin.beside = Draft::Beside::Parallel; twin.apart = 5500;
	r = w.Do({1, Build{twin}}, Threads);
	Check(r.ok && Healthy(w, why), "a second track through the tunnel " + r.message + why, double(r.cost) / 100);
	std::vector<Mouth> mouths = MouthsIn(*w.Net(), middle - Vec2{1500, 1500}, middle + Vec2{1500, 1500});
	Check(mouths.size() == 4 && mouths[0].group == mouths[1].group && mouths[2].group == mouths[3].group && mouths[1].group != mouths[2].group, "with one mouth for both at each side", double(mouths.size()));
	w.Do({1, Undo{}}, Threads);
	twin.apart = 9500;
	r = w.Do({1, Build{twin}}, Threads);
	std::printf("  9.5 m beside it: %s\n", r.ok ? "possible" : r.message.c_str());
	if (r.ok) w.Do({1, Undo{}}, Threads);
	w.Do({1, Undo{}}, Threads);

	/* Kinds of bridges. */
	Vec2 p, across;
	double level = 0;
	Check(FindRiver(*map, 7, p, across, level), "there is a river");
	Draft over = std::get<Build>(Line(Kind::Road, p - across * 90, p + across * 90, 8, 8).what).draft;
	auto with = [&](BridgeKind kind) { over.bridge = kind; return MakePlan(w.land, *w.Net(), *w.Houses(), over, w.Around().get()); };
	Plan usual = with(BridgeKind::Auto), stone = with(BridgeKind::Stone), cables = with(BridgeKind::Cables), timber = with(BridgeKind::Timber);
	Check(usual.ok && usual.bridge == BridgeKind::Concrete && stone.cost > usual.cost, "a bridge over the river " + usual.problem, usual.bridge_length);
	Check(!cables.ok, "no bridge of a later time: " + cables.problem);
	std::printf("  timber: %s\n", timber.ok ? "fits" : timber.problem.c_str());
	over.bridge = BridgeKind::Auto;
	r = w.Do({1, Build{over}}, Threads);
	const Result better = w.Do({1, NewBridge{Mm(p.x), Mm(p.y), BridgeKind::SteelArch}}, Threads);
	Check(r.ok && better.ok && Healthy(w, why), "a better bridge takes its place " + better.message, double(better.cost) / 100);
	Hit h = w.Net()->Nearest(p, 9, Kind::Road);
	Check(std::abs(w.Net()->GetEdge(h.edge)->BedSpeed(h.s) - 160 / 3.6) < 1e-9, "and vehicles may go faster");
	const Edge &one = *w.Net()->GetEdge(h.edge);
	std::vector<Vec3> beside;
	std::vector<uint8_t> beds;
	const Vec2 way = one.path.Direction(h.s);
	for (int i = -5; i <= 5; i++) { Vec2 q = one.path.At(h.s) + way * (i * 2.0) + way.Left() * 13.5; beside.push_back({q.x, q.y, one.Z(h.s)}); beds.push_back(1); }
	const double room = RoomBeside(*w.Net(), DeckHalf(Kind::Road, RoadKind::Street), beside, beds);
	Check(room > -1 && room < 1 && !Unfit(BridgeKind::Hanging, 1990, 100, 10, room).empty(), "no hanging bridge close beside another one: " + Unfit(BridgeKind::Hanging, 1990, 100, 10, room), room);

	/* A train on the first piece of a line in two: undo takes back nothing at all. */
	{
		const Vec3 q = plan.line[plan.line.size() / 2];
		Draft one = d, two = d;
		one.bx = two.ax = Mm(q.x); one.by = two.ay = Mm(q.y);
		one.b_up = two.a_up = Mm(q.z - w.land.Height(q.x, q.y));
		one.exact = true;
		r = w.Do({1, Build{one, {two}}}, Threads);
		const Vec3 at = plan.line[10];
		const Result train = w.Do({1, PlaceTrain{Mm(at.x), Mm(at.y)}}, Threads);
		const uint64_t whole = w.Digest();
		const Result no = w.Do({1, Undo{}}, Threads);
		Check(r.ok && train.ok && !no.ok && w.Digest() == whole, "undo leaves the whole line when a train is on it: " + no.message + r.message + train.message);
	}
}

/** Parallel tracks, loops, crossovers and slips, and doing things again. */
/** Fences follow from the fields, the track and what crosses it. */
static void TestFences()
{
	int tried = 0, gaps = 0;
	double metres = 0;
	bool good = true;
	for (uint32_t seed = 7; seed < 20 && tried < 4; seed++) {
		World w(Rich(SmallMap(seed, Climate::Mild, 8)), Threads);
		for (auto &[id, farm] : w.Money()->industries) {
			if (!SpecOf(farm.kind).fields) continue;
			const std::vector<Field> before = FieldsOf(*farm.site, w.Here());
			if (before.size() < 8) continue;
			Vec2 middle;
			for (const Field &f : before) middle = middle + (f.corner[0] + f.corner[2]) * (0.5 / double(before.size()));
			const Vec2 way = (before[0].corner[1] - before[0].corner[0]).Unit();
			middle = middle + way.Left() * 110;
			if (!w.Do(Line(Kind::Track, middle - way * 250, middle + way * 250), Threads).ok) continue;
			const uint32_t rail = w.Net()->Nearest(middle, 5, Kind::Track).edge;
			auto all = [&] { return FencesOf(*w.Net()->GetEdge(rail), FieldsOf(*farm.site, w.Here()), w.Here()); };
			auto far = [](const std::vector<std::vector<Vec3>> &x) { double sum = 0; for (const auto &l : x) for (size_t i = 1; i < l.size(); i++) sum += (l[i].XY() - l[i - 1].XY()).Length(); return sum; };
			const auto fences = all();
			if (fences.size() < 2) continue;
			tried++;
			metres += far(fences);
			int left = 0, right = 0;
			for (const auto &l : fences) for (const Vec3 &p : l) {
				const Hit h = NearestOf(*w.Net()->GetEdge(rail), p.XY());
				good &= h.distance > 3 && h.distance < 9 && std::abs(p.z - w.land.Height(p.x, p.y)) < 0.01;
				((p.XY() - middle).Dot(way.Left()) > 0 ? left : right)++;
			}
			good &= left > 5 && right > 5;
			/* A road across it needs a gate on both sides. */
			if (w.Do(Line(Kind::Road, middle - way.Left() * 90, middle + way.Left() * 90), Threads).ok) {
				gaps++;
				for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Track) for (const auto &l : FencesOf(*e, FieldsOf(*farm.site, w.Here()), w.Here())) for (const Vec3 &p : l) for (const EdgePtr &o : w.Net()->edges) if (o && o->kind == Kind::Road) good &= NearestOf(*o, p.XY()).distance > RulesOf(*o).side;
			}
			break;
		}
	}
	Check(tried > 2 && good, "fences on both sides of a track through fields, metres", metres);
	Check(gaps > 0, "with room for a road that crosses", gaps);
}

static void TestStones()
{
	World w(Rich(SmallMap(9, Climate::Mild, 8)), Threads);
	std::vector<SitePtr> sites;
	for (auto &[id, i] : w.Money()->industries) sites.push_back(i.site);
	const Area whole{-4000, -4000, 4000, 4000};
	const double before = Now();
	const std::vector<Stone> all = StonesIn(w.Here(), sites, whole);
	const double took = Now() - before;
	size_t parts = 0;
	for (int k = 0; k < 64; k++) parts += StonesIn(w.Here(), sites, {-4000.0 + k % 8 * 1000, -4000.0 + k / 8 * 1000, -3000.0 + k % 8 * 1000, -3000.0 + k / 8 * 1000}).size();
	Check(all.size() > 200 && parts == all.size(), "rocks, the same ones in small pieces", double(all.size()));
	double steep = 0;
	bool good = true;
	int kinds[3]{};
	for (const Stone &s : all) { steep += w.Map()->Slope(s.p.x, s.p.y) / double(all.size()); good &= s.size > 0.5 && s.size < 5 && !w.Here().Wet(s.p.XY()); kinds[int(s.kind)]++; }
	Check(good && steep > 0.1 && kinds[0] && kinds[1] && kinds[2], "mostly on steep land", steep);
	Check(took < 1500, "without taking long, in ms for 64 km\u00b2", took);
	/* A road takes them away, and nothing else. */
	for (const Stone &s : all) {
		if (!w.Do(Line(Kind::Road, s.p.XY() - Vec2{60, 0}, s.p.XY() + Vec2{60, 0}), Threads).ok) continue;
		const std::vector<Stone> now = StonesIn(w.Here(), sites, {s.p.x - 1, s.p.y - 1, s.p.x + 1, s.p.y + 1}), rest = StonesIn(w.Here(), sites, whole);
		Check(now.empty() && rest.size() < all.size() && rest.size() + 40 > all.size(), "gone under a road", double(all.size() - rest.size()));
		break;
	}
}

static void TestBeside()
{
	auto map = SmallMap(7, Climate::Mild, 8);
	World w(Rich(map), Threads);
	std::string why;
	Result r;
	Vec2 a{};
	for (double y = -3000; y <= 3000 && !r.ok; y += 90) for (double x = -3000; x <= 3000 && !r.ok; x += 90) {
		a = {x, y};
		if (w.Net()->Nearest(a, 500, Kind::Road).edge || map->RiverDistance(x, y) < 300 || map->Slope(x, y) > 0.02 || map->Slope(x + 700, y + 100) > 0.02) continue;
		r = w.Do(Line(Kind::Track, a, a + Vec2{500, 0}), Threads);
		if (r.ok && !(r = w.Do(Line(Kind::Track, a + Vec2{500, 0}, a + Vec2{900, 200}), Threads)).ok) w.Do({1, Undo{}}, Threads);
	}
	Check(r.ok, "a line with a bend " + r.message);
	const uint64_t before = Undone(w);
	auto beside = [&](Vec2 from, Vec2 to, Draft::Beside how, int32_t apart) { Command c = Line(Kind::Track, from, to); Draft &d = std::get<Build>(c.what).draft; d.beside = how; d.apart = apart; return c; };
	/* One movement beside both parts. */
	const size_t old = w.Net()->edges.size();
	r = w.Do(beside(a, a + Vec2{900, 200}, Draft::Beside::Parallel, 5500), Threads);
	Check(r.ok && Healthy(w, why), "a second track beside it " + r.message + why, double(r.cost) / 100);
	double least = 1e9, most = 0;
	for (size_t i = old; i < w.Net()->edges.size(); i++) for (Vec2 p : w.Net()->edges[i]->line) { Hit h; for (size_t k = 1; k < old; k++) if (const Edge *e = w.Net()->GetEdge(uint32_t(k)); e && e->kind == Kind::Track) for (size_t s = 0; s <= 1000; s++) h.distance = std::min(h.distance, (e->path.At(e->Length() * double(s) / 1000) - p).Length()); least = std::min(least, h.distance); most = std::max(most, h.distance); }
	Check(least > 5.49 && most < 5.55, "it keeps its distance in the bend", most);
	Check(w.Do(beside(a, a + Vec2{900, 200}, Draft::Beside::Parallel, -5500), Threads).ok, "and one on the other side");
	const uint64_t three = Undone(w);
	Check(w.Do({1, Undo{}}, Threads).ok && w.Do({1, Undo{}}, Threads).ok && Undone(w) == before, "undo takes both away");
	r = w.Do({1, Redo{}}, Threads);
	const Result second = w.Do({1, Redo{}}, Threads);
	Check(r.ok && second.ok && Undone(w) == three && !w.Do({1, Redo{}}, Threads).ok, "redo brings both back " + r.message + second.message);

	/* From one track to the other with two clicks. */
	r = w.Do(Line(Kind::Track, a + Vec2{100, 0}, a + Vec2{160, 5.5}), Threads);
	Check(r.ok && Healthy(w, why), "a crossover " + r.message + why);
	Check(!w.Do({1, Redo{}}, Threads).ok, "after something new there is nothing to do again");
	w.Do({1, Undo{}}, Threads); w.Do({1, Undo{}}, Threads); w.Do({1, Undo{}}, Threads);

	r = w.Do(beside(a + Vec2{60, 0}, a + Vec2{440, 0}, Draft::Beside::Loop, 5500), Threads);
	Check(r.ok && Healthy(w, why), "a passing loop " + r.message + why);
	int switches = 0;
	for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() == 3 && w.Net()->GetEdge(n->edges[0])->kind == Kind::Track) switches++;
	Check(switches == 2, "with two switches", switches);
	w.Do({1, Undo{}}, Threads);

	/* A crossing with curves. */
	const Vec2 m = a + Vec2{250, 0}, way{Cos(0.35), Sin(0.35)};
	r = w.Do(Line(Kind::Track, m - way * 200, m + way * 200), Threads);
	Check(r.ok, "two tracks cross " + r.message);
	const uint64_t crossed = Undone(w);
	std::vector<Draft> slips = SlipsAt(*w.Net(), m + Vec2{3, 2}, true, why);
	Check(slips.size() == 2, "curves are possible here " + why);
	if (slips.size() == 2) {
		auto plans = MakePlans(w.land, *w.Net(), *w.Houses(), slips, w.Around().get());
		r = w.Do({1, Build{slips[0], {slips[1]}}}, Threads);
		Check(r.ok && plans.size() == 2 && plans[1].ok && Healthy(w, why), "a double slip " + r.message + why, double(r.cost) / 100);
		switches = 0;
		for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() == 3 && w.Net()->GetEdge(n->edges[0])->kind == Kind::Track) switches++;
		Check(switches == 4, "with four switches", switches);
		Check(w.Do({1, Undo{}}, Threads).ok && Undone(w) == crossed, "one undo takes both curves away");
		Draft wrong = slips[1];
		wrong.ax += 90000000;
		r = w.Do({1, Build{slips[0], {wrong}}}, Threads);
		Check(!r.ok && Undone(w) == crossed, "all or nothing: " + r.message);
	}
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x6ef7a5d2d4daeee9;
	uint64_t digest[2];
	auto map = SmallMap(3);
	auto play = [&](int k) {
		Parallel parallel = k ? Parallel(Serial) : Parallel(Threads);
		World w(Rich(map), Threads);
		Random r{91};
		for (int i = 0; i < 400; i++) {
			Command c = Wild(w, r, w.town, 600);
			if (i % 19 == 0) c.what = PlantTrees{Mm(w.town.x), Mm(w.town.y), Mm(50 + r.Below(200)), TreeKind::Mix, 50};
			w.Do(c, parallel);
			for (int n = 0; n < 200; n++) w.Step();
		}
		digest[k] = w.Digest();
	};
	std::thread other(play, 1);
	play(0);
	other.join();
	Check(digest[0] == digest[1], "one and eight threads give the same game on a new map");
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "a game on a new map is the same as on the other computers");
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"join", TestJoin}, {"economy", TestEconomy}, {"property", TestProperty}, {"lines", TestLines}, {"beside", TestBeside}, {"fences", TestFences}, {"stones", TestStones}, {"wild1", [] { TestWild(1); }}, {"wild2", [] { TestWild(2); }}, {"wild3", [] { TestWild(3); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
