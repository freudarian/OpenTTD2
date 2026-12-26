// Riverfold: checks of a whole game on a new map: roads, tracks, bridges, trees and undo.
// world_test PART runs one part. The parts are in main().
#include "common.h"

static std::shared_ptr<const MapPlan> Small(uint32_t seed, Climate climate = Climate::Mild, int size = 4)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.climate = climate;
	return MapPlan::Make(c, Threads);
}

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
	auto map = Small(7);
	World w(map);
	const uint64_t first = w.Digest();
	std::string why;
	Check(w.trains.empty() && w.Net()->edges.size() == 1 && w.Houses()->empty() && w.Trees() && w.Map() == map, "a new map begins without roads, tracks and trains");
	Check(std::abs(w.land.Height(100.5, 200.5) - map->Height(100.5, 200.5)) < 0.2, "the land is that of the map");

	Vec2 p, across;
	double level = 0;
	int rivers = 0, bridges = 0;
	for (uint32_t seed = 7; seed < 19; seed++) {
		auto other = Small(seed, Climate::Mild, 8);
		if (!FindRiver(*other, 7, p, across, level)) continue;
		World v(other);
		rivers++;
		Result r = v.Do(Line(Kind::Road, p - across * 90, p + across * 90), Threads);
		if (!r.ok) { std::printf("  seed %u: %s\n", seed, r.message.c_str()); continue; }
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
	Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(road.what).draft, w.Trees().get());
	auto before = w.Trees();
	r = w.Do(road, Threads);
	int left = 0;
	for (const Tree &t : w.Trees()->In(wood - Vec2{80, 20}, wood + Vec2{80, 20})) left += w.Net()->Nearest(t.p, 10, Kind::Road).edge != 0;
	Check(r.ok && r.cost == plan.cost && plan.trees > 5 && left == 0, ("a road through a wood fells the trees, and the plan knew the price " + r.message).c_str(), plan.trees);
	Check(before->Count(wood, 100) > w.Trees()->Count(wood, 100) && w.Bare().At(wood.x, wood.y, 0) == 1, "an old copy of the woods stays as it was, and the earth is bare");
	Check(w.Do({1, Undo{}}, Threads).ok && w.Digest() == first && w.spent == 0, "undo brings back land, trees, earth and money");

	/* Undo after some months, when other trees have grown. */
	w.Do(road, Threads);
	int count = before->Count(wood, 100);
	for (int i = 0; i < 40 * World::MONTH; i++) w.Step();
	Check(w.Trees()->month == 40 && w.Do({1, Undo{}}, Threads).ok && std::abs(w.Trees()->Count(wood, 100) - count) < 12, "undo after three years gives the trees back too", w.Trees()->Count(wood, 100) - count);
	Check(w.Bare().Cells() == 0, "the earth is green again after ten months");

	Vec2 open = w.town + Vec2{0, 400};
	r = w.Do({1, PlantTrees{Mm(open.x), Mm(open.y), 60000, TreeKind::Birch, 80}}, Threads);
	Check(r.ok && r.cost > 0 && w.spent == r.cost, "planting trees costs money", double(r.cost) / 100);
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

/** Wild building on new maps in every climate. */
static void TestWild(uint32_t seed)
{
	auto map = Small(seed, Climate(seed % 3));
	World w(map);
	const uint64_t first = w.Digest();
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
		if (auto *b = std::get_if<Build>(&c.what)) { auto trees = w.Trees(); double t = Now(); MakePlan(w.land, *w.Net(), *w.Houses(), b->draft, trees.get()); worst_plan = std::max(worst_plan, Now() - t); }
		uint64_t before = i % 5 == 0 ? w.Digest() : 0;
		NetworkPtr net = w.Net();
		double t = Now();
		Result res = w.Do(c, Threads);
		worst_do = std::max(worst_do, Now() - t);
		if (!res.ok && before) exact &= w.Digest() == before;
		if (res.ok && w.Net() != net) { built++; healthy = Healthy(w, why); }
	}
	std::printf("built %d, longest plan %.1f ms, longest build %.1f ms\n", built, worst_plan, worst_do);
	Check(healthy && built > 100, ("wild drawing on a new map leaves a healthy network " + why).c_str(), built);
	Check(exact, "a refused command changes nothing");
	World u(map);
	for (int i = 0; i < 39; i++) u.Do(Wild(u, r, river, 400), Threads);
	while (u.Do({1, Undo{}}, Threads).ok) {}
	Check(u.trains.size() > 0 || u.Digest() == first, "undo brings back the exact map");
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x32d828c66249973e;
	uint64_t digest[2];
	auto map = Small(3);
	auto play = [&](int k) {
		Parallel parallel = k ? Parallel(Serial) : Parallel(Threads);
		World w(map);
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
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"join", TestJoin}, {"wild1", [] { TestWild(1); }}, {"wild2", [] { TestWild(2); }}, {"wild3", [] { TestWild(3); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
