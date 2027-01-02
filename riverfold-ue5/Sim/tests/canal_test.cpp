// Riverfold: checks of canals: levels and locks, aqueducts and bridges, saving and undo.
// canal_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/save.h"
#include "rv/flood.h"

static World NewWorld(uint32_t seed, int size)
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Disasters] = 0;
	g.settings[Setting::FirstYear] = 1930;
	return World(g, Threads);
}
static Command Water(Vec2 a, Vec2 b) { return Line(Kind::Canal, a, b); }
static Plan Try(const World &w, const Command &c) { return MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(c.what).draft, w.Around().get()); }

static void Sound(const World &w, const std::string &what) { std::string why; const bool ok = Healthy(w, why); Check(ok, what + " " + why); }

/** A place for a canal, tried at random. */
static bool FindPlace(const World &w, Random &r, double length, const std::function<bool(const Plan &)> &good, Command &out)
{
	const double size = w.land.Reach().x - 200;
	for (int k = 0; k < 3000; k++) {
		const double x = (r.Below(20001) / 10000.0 - 1) * size;
		const double y = (r.Below(20001) / 10000.0 - 1) * size;
		const double turn = r.Below(6283) / 1000.0;
		out = Water({x, y}, Vec2{x, y} + Vec2{Cos(turn), Sin(turn)} * length);
		const Plan p = Try(w, out);
		if (p.ok && good(p)) return true;
	}
	return false;
}

static void TestDraw()
{
	World w = NewWorld(5, 8);
	Random r{3};
	std::string why;
	Command c;
	/* Over a hill with locks. */
	Check(FindPlace(w, r, 1500, [](const Plan &p) { return p.locks.size() >= 3; }, c), "a place with three locks");
	const Plan p = Try(w, c);
	std::printf("      %.0f m, %zu locks, %.0f\n", p.length, p.locks.size(), double(p.cost) / 100);
	for (const Lock &l : p.locks) std::printf("      lock at %.0f: %.2f to %.2f\n", l.s, l.a, l.b);
	double t = Now();
	for (int i = 0; i < 20; i++) Try(w, c);
	std::printf("      a preview takes %.1f ms\n", (Now() - t) / 20);
	const uint64_t land = w.land.Digest();
	Result built = w.Do(c, Threads);
	Check(built.ok, "it is built " + built.message);
	Sound(w, "and sound");
	Check(w.Do({1, Undo{}}, Threads).ok && w.land.Digest() == land, "undo gives the land back");
	Check(w.Do({1, Redo{}}, Threads).ok && Healthy(w, why), "and redo the canal " + why);
	/* On from its end, and another one that joins it. */
	uint32_t edge = 0;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Canal) edge = e->id;
	const EdgePtr canal = w.Net()->edges[edge];
	int joined = 0;
	for (int k = 0; k < 400 && !joined; k++) {
		const double s = 50 + r.Below(uint32_t(canal->Length() - 100)), turn = (r.Below(2) ? 1 : -1) * (0.9 + r.Below(1200) / 1000.0);
		if (canal->LockNear(s, 90)) continue;
		const Vec2 at = canal->path.At(s), d = canal->path.Direction(s);
		joined += w.Do(Water(at, at + (d * Cos(turn) + d.Left() * Sin(turn)) * 300), Threads).ok;
	}
	Check(joined == 1, "another canal joins it");
	Sound(w, "and both are sound");
	size_t locks = 0;
	for (const EdgePtr &e : w.Net()->edges) if (e) locks += e->locks.size();
	Check(locks >= p.locks.size(), "no lock is lost", double(locks));
	/* Saving. */
	auto back = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(back && back->Digest() == w.Digest() && Healthy(*back, why), "saved and loaded " + why);
	/* Away again. */
	int gone = 0;
	for (int k = 0; k < 10; k++) for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Canal) { const Vec2 m = e->path.At(e->Length() / 2); gone += w.Do({1, Remove{Mm(m.x), Mm(m.y)}}, Threads).ok; if (!Healthy(w, why)) Check(false, why); break; }
	int left = 0;
	for (const EdgePtr &e : w.Net()->edges) left += e && e->kind == Kind::Canal;
	Check(gone >= 3 && left == 0, "all parts can go", gone);
	bool dry = true;
	for (size_t i = 0; i < canal->line.size(); i++) if (canal->bridge[i] == 0 && canal->z[i] > 6) dry &= w.land.Water(canal->line[i].x, canal->line[i].y) == Terrain::NO_WATER;
	Check(dry, "and the water with them");
}

static void TestCross()
{
	World w = NewWorld(7, 8);
	Random r{11};
	std::string why;
	Command c;
	Check(FindPlace(w, r, 900, [](const Plan &p) { return p.locks.empty() && p.bridge_length == 0; }, c) && w.Do(c, Threads).ok, "a level canal");
	const EdgePtr canal = [&] { for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Canal) return e; return EdgePtr{}; }();
	if (!canal) return;
	const double s = canal->Length() / 2;
	const Vec2 m = canal->path.At(s), side = canal->path.Direction(s).Left();
	for (Kind kind : {Kind::Road, Kind::Track}) {
		Vec2 at;
		Result built;
		for (int k = 0; k < 40 && !built.ok; k++) {
			at = m + canal->path.Direction(s) * (kind == Kind::Road ? -300.0 + k * 5 : 300.0 - k * 5);
			const double far = kind == Kind::Road ? 220 : 400 + k * 10;
			built = w.Do(Line(kind, at - side * far, at + side * far), Threads);
		}
		Check(built.ok, std::string(kind == Kind::Road ? "a road" : "a track") + " crosses it by itself on a bridge " + built.message);
		if (built.ok) {
			const Hit h = w.Net()->Nearest(at, 5, kind);
			Check(h.edge && w.Net()->GetEdge(h.edge)->OnBridge(h.s) && w.Net()->GetEdge(h.edge)->Z(h.s) >= canal->Z(s) + 8, "8 m above the water", h.edge ? w.Net()->GetEdge(h.edge)->Z(h.s) - canal->Z(s) : 0);
		}
		Sound(w, "and all is sound");
	}
	const Plan low = Try(w, Line(Kind::Road, m - side * 60, m + side * 60));
	Check(!low.ok, "a short road cannot: " + low.problem);
	/* A canal against roads that exist. */
	int over = 0, under = 0, no = 0;
	for (int k = 0; k < 1500; k++) {
		const auto &edges = w.Net()->edges;
		const EdgePtr e = edges[1 + r.Below(uint32_t(edges.size()) - 1)];
		if (!e || e->kind == Kind::Canal) continue;
		const Vec2 at = e->path.At(e->Length() / 2), d = e->path.Direction(e->Length() / 2).Left();
		const double a = 100 + r.Below(500);
		const double b = 100 + r.Below(500);
		Command line = Water(at - d * a, at + d * b);
		if (k % 2) for (int32_t *up : {&std::get<Build>(line.what).draft.a_up, &std::get<Build>(line.what).draft.b_up}) *up = 12000;
		const Plan p = Try(w, line);
		if (!p.ok) { no++; if (no < 6) std::printf("      no: %s\n", p.problem.c_str()); continue; }
		(p.bridge_length > 0 ? over : under)++;
		const Result done = w.Do(line, Threads);
		if (!done.ok) Check(false, "the plan was right, but: " + done.message);
		if (!Healthy(w, why)) { Check(false, why); break; }
		if (over + under > 14) break;
	}
	std::printf("      %d with an aqueduct, %d without, %d refused\n", over, under, no);
	Check(over > 0, "aqueducts go over roads", over);
	/* Roads may join on a bridge, canals not. */
	int tried = 0, joined = 0;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Canal) for (double s = 50; s < e->Length() - 50; s += 20) if (e->OnBridge(s)) {
		const Vec2 at = e->path.At(s), side = e->path.Direction(s).Left() * 200;
		for (const Command &c : {Water(at, at + side), Water(at - side, at + side)}) { const Plan p = Try(w, c); tried++; double apart = 99; for (const Vec3 &q : p.line) if ((q.XY() - at).Length() < 3) apart = std::min(apart, std::abs(q.z - e->Z(s))); joined += p.ok && apart < 3; if (p.ok) std::printf("      one goes %.1f m below it\n", apart); if (tried == 1) std::printf("      no: %s\n", p.problem.c_str()); }
	}
	Check(tried > 0 && joined == 0, "and nothing joins an aqueduct", tried);
}

static void TestRiver()
{
	World w = NewWorld(5, 8);
	int built = 0, roads = 0;
	Random r{9};
	std::map<std::string, int> reasons;
	for (int k = 0; k < 260 && built < 20; k++) {
		const River &river = w.Map()->Rivers()[r.Below(uint32_t(w.Map()->Rivers().size()))];
		if (river.points.size() < 8) continue;
		const size_t i = r.Below(uint32_t(river.points.size()) - 5);
		const size_t j = std::min(river.points.size() - 1, i + 2 + r.Below(12));
		const RiverDraft d{Mm(river.points[i].p.x), Mm(river.points[i].p.y), Mm(river.points[j].p.x), Mm(river.points[j].p.y), 20 + int32_t(r.Below(50)), 30 + int32_t(r.Below(50))};
		/* A road close to an end, where the river is still narrow. */
		for (const size_t end : {i, j}) for (const double way : {-1.0, 1.0}) {
			const Vec2 p = river.points[end].p.XY(), along = (river.points[std::min(end + 1, river.points.size() - 1)].p.XY() - river.points[std::min(end, river.points.size() - 2)].p.XY()).Unit(), q = p + along.Left() * (way * (river.points[end].width / 2 + 9 + r.Below(12)));
			roads += w.Do(Line(Kind::Road, q - along * 30, q + along * 30), Threads).ok;
		}
		const uint64_t before = w.land.Digest();
		const RiverPlan plan = PlanRiver(w.land, *w.Net(), d, *w.Around());
		const Result done = w.Do({1, DeepenRiver{d}}, Threads);
		if (done.ok != plan.ok) Check(false, "the preview was wrong: " + done.message);
		if (!done.ok) { reasons[done.message]++; continue; }
		built++;
		std::string why;
		int shallow = 0, dry = 0, over = 0;
		for (size_t n = 0; n < plan.line.size(); n++) {
			const Vec3 p = plan.line[n];
			const double deep = p.z - w.land.Height(p.x, p.y);
			shallow += deep < std::min(d.depth / 10.0, plan.half[n]) - 1;
			dry += w.land.Water(p.x, p.y) == Terrain::NO_WATER;
			if (n < 25 || n + 25 > plan.line.size() || !plan.channel.points[n].banks) continue;
			const Vec2 side = (plan.line[n + 1].XY() - plan.line[n - 1].XY()).Unit().Left();
			for (double way : {-1.0, 1.0}) { const Vec2 q = p.XY() + side * (way * (plan.half[n] + 2.5)); over += w.land.Height(q.x, q.y) < p.z && w.land.Water(q.x, q.y) == Terrain::NO_WATER; }
		}
		if (built <= 3) std::printf("      %.0f m, %d m wide, %.1f m deep: %.0f\n", plan.length, d.width, d.depth / 10.0, double(plan.cost) / 100);
		if (shallow || dry || over > 4) Check(false, "a river of " + std::to_string(plan.line.size()) + " points: " + std::to_string(shallow) + " too shallow, " + std::to_string(dry) + " dry, " + std::to_string(over) + " without a bank");
		if (!Healthy(w, why)) { Check(false, why); break; }
		if (built % 3 == 0) Check(w.Do({1, Undo{}}, Threads).ok && w.land.Digest() == before, "undo gives the river back");
	}
	Check(built >= 8, "rivers become deeper", built);
	Check(roads > 20, "with roads beside them", roads);
	for (auto &[what, n] : reasons) std::printf("      %4d  %s\n", n, what.c_str());
}

/** New rivers: from a place on the land to water near by. */
static void TestFresh()
{
	World w = NewWorld(5, 8);
	const Vec2 half = w.land.Reach();
	Random r{4};
	auto wet = [&](Vec2 p) { return w.land.Water(p.x, p.y) != Terrain::NO_WATER; };
	auto tries = [&](const SafeFunction<void(Vec2, Vec2)> &with) {
		for (int k = 0; k < 120; k++) {
			const double x = (r.Below(1800) / 900.0 - 1) * half.x, y = (r.Below(1800) / 900.0 - 1) * half.y;
			const Vec2 a{x, y};
			if (wet(a)) continue;
			/* The nearest water. */
			bool found = false;
			for (double far = 100; far < 2500 && !found; far += 100) for (int n = 0; n < 16 && !found; n++) {
				const double turn = n * 3.14159265358979 / 8;
				const Vec2 b = a + Vec2{Cos(turn), Sin(turn)} * far;
				if (std::abs(b.x) < half.x - 100 && std::abs(b.y) < half.y - 100 && wet(b)) { found = true; with(a, b); }
			}
		}
	};
	Check(!w.Do({1, DeepenRiver{{0, 0, Mm(500), 0, 30, 40, true}}}, Threads).ok, "only in Creative");
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Creative, 1}}}, Threads);
	int asked = 0, built = 0;
	double slowest = 0;
	std::map<std::string, int> reasons;
	tries([&](Vec2 a, Vec2 b) {
		const RiverDraft d{Mm(a.x), Mm(a.y), Mm(b.x), Mm(b.y), 12 + int32_t(r.Below(40)), 20 + int32_t(r.Below(40)), true};
		const uint64_t before = w.land.Digest();
		const auto start = std::chrono::steady_clock::now();
		const RiverPlan plan = PlanRiver(w.land, *w.Net(), d, *w.Around());
		slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
		const Result done = w.Do({1, DeepenRiver{d}}, Threads);
		asked++;
		if (done.ok != plan.ok) Check(false, "the preview was wrong: " + done.message);
		if (!done.ok) { reasons[done.message]++; return; }
		built++;
		int dry = 0, up = 0, over = 0;
		for (size_t n = 0; n < plan.line.size(); n++) {
			const Vec3 p = plan.line[n];
			dry += !wet(p.XY());
			if (n) up += p.z > plan.line[n - 1].z + 1e-6;
			if (n < 25 || n + 25 > plan.line.size() || !plan.channel.points[n].banks) continue;
			const Vec2 side = (plan.line[n + 1].XY() - plan.line[n - 1].XY()).Unit().Left();
			for (double way : {-1.0, 1.0}) { const Vec2 q = p.XY() + side * (way * (plan.half[n] + 2.5)); over += w.land.Height(q.x, q.y) < p.z && !wet(q); }
		}
		if (dry || up || over > 8) Check(false, "a river of " + std::to_string(plan.line.size()) + " points: " + std::to_string(dry) + " dry, " + std::to_string(up) + " uphill, " + std::to_string(over) + " without a bank");
		std::string why;
		if (built % 5 == 0 && !Healthy(w, why)) Check(false, why);
		if (built % 3 == 0) Check(w.Do({1, Undo{}}, Threads).ok && w.land.Digest() == before, "undo takes the river away");
	});
	std::printf("      %d of %d, slowest preview %.0f ms\n", built, asked, slowest);
	Check(built * 2 > asked, "new rivers find their way", built);
	for (auto &[what, n] : reasons) std::printf("      %4d  %s\n", n, what.c_str());
}

/** Ground painted by hand: what the rules see, undo, and a saved game. */
static void TestPaint()
{
	World w = NewWorld(5, 8);
	auto ground = [&](Vec2 p) { return w.Map()->GroundAt(p.x, p.y, w.land.Height(p.x, p.y)); };
	/* A dry place with trees, not in a town. */
	Vec2 p;
	for (double x = -3000; x < 3000; x += 130) for (double y = -3000; y < 3000; y += 130) if (const Ground g = ground({x, y}); g.forest > 0.9 && g.rock < 0.05 && w.Trees()->Count({x, y}, 60) > 50 && w.land.Water(x, y) == Terrain::NO_WATER) p = {x, y};
	const uint64_t before = w.Digest();
	const int trees = w.Trees()->Count(p, 60);
	auto paint = [&](GroundPaint what, double radius, uint32_t stroke, Vec2 off = {}) { return w.Do({1, PaintGround{Mm(p.x + off.x), Mm(p.y + off.y), Mm(radius), what, stroke}}, Threads); };
	Check(!paint(GroundPaint::Desert, 80, 1).ok, "only in Creative");
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Creative, 1}}}, Threads);
	for (const GroundPaint none : {GroundPaint::COUNT, GroundPaint(9)}) {
		Command sent{1, PaintGround{Mm(p.x), Mm(p.y), Mm(80), none, 1}}, c; Saver s; s(sent);
		Loader l(s.bytes); l(c);
		Check(!paint(none, 80, 1).ok && !w.Map()->Repainted() && !l.Good(), "no colour that doesn't exist, also not from another computer");
	}
	const Result done = paint(GroundPaint::Desert, 80, 1);
	Check(done.ok && done.tiles.size() >= 9 && ground(p).desert > 0.99 && ground(p).forest < 0.01 && ground(p + Vec2{150, 0}).desert < 0.01, "a desert", double(done.tiles.size()));
	Check(w.land.CoverAt(p.x, p.y, 20).desert > 0.99, "the picture gets it too");
	Check(w.Trees()->Count(p, 60) == 0, "without trees", w.Trees()->Count(p, 60));
	paint(GroundPaint::Desert, 80, 1, {60, 0});
	paint(GroundPaint::Rock, 30, 2);
	Check(ground(p).rock > 0.99 && ground(p).desert < 0.01 && ground(p + Vec2{100, 0}).desert > 0.99, "rocks in it");
	std::string why;
	const std::unique_ptr<World> copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest() && copy->Map() != w.Map(), "a saved game has it " + why);
	w.Do({1, Undo{}}, Threads);
	Check(ground(p).rock < 0.05 && ground(p).desert > 0.99, "undo takes the rocks away");
	w.Do({1, Undo{}}, Threads);
	Check(!w.Map()->Repainted() && w.Trees()->Count(p, 60) == trees, "and then the whole stroke, and the trees are back", w.Trees()->Count(p, 60));
	w.Do({1, Redo{}}, Threads);
	Check(ground(p + Vec2{100, 0}).desert > 0.99, "and does it again");
	w.Do({1, Undo{}}, Threads);
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Creative, 0}}}, Threads);
	Check(w.Digest() == before, "the world is as it was");
}

static Command Dig(Vec2 p, double radius, double level, uint32_t stroke)
{
	Sculpt s;
	s.brush = Brush::Flatten; s.x = Mm(p.x); s.y = Mm(p.y); s.radius = Mm(radius); s.strength = 10000; s.level = Mm(level); s.microseconds = 50000; s.stroke = stroke;
	return {1, s};
}
static size_t WetCells(const World &w, Vec2 p, int reach)
{
	size_t n = 0;
	for (int y = -reach; y <= reach; y += 2) for (int x = -reach; x <= reach; x += 2) n += w.land.Water(p.x + x, p.y + y) != Terrain::NO_WATER;
	return n;
}

static void TestFlood()
{
	World w = NewWorld(5, 8);
	Random r{4};
	std::string why;
	auto run = [&](int steps) { for (int i = 0; i < steps; i++) w.Step(&static_cast<const Parallel &>(Parallel(Threads))); };
	auto low = [&](Vec2 p, double z, double least, double most) { const double h = w.land.Height(p.x, p.y); return h > z + least && h < z + most; };
	/* A coast: a beach of low land with the sea 60 m away. */
	Vec2 p, sea;
	bool found = false;
	for (int k = 0; k < 200000 && !found; k++) {
		const double x = r.Below(7601) - 3800.0;
		const double y = r.Below(7601) - 3800.0;
		const double turn = r.Below(6283) / 1000.0;
		p = {x, y}; sea = p + Vec2{Cos(turn), Sin(turn)} * 70;
		found = low(p, 0, 1, 4) && w.land.Height(sea.x, sea.y) < -0.5 && WetCells(w, p, 40) == 0 && w.Net()->Near(x - 90, y - 90, x + 90, y + 90).empty();
	}
	Check(found, "a coast");
	if (!found) return;
	uint32_t stroke = 1;
	auto dig = [&](Vec2 at, double radius, double level) { Result last; stroke++; for (int i = 0; i < 60; i++) last = w.Do(Dig(at, radius, level, stroke), Threads); return last; };
	/* A hole below the level of the sea, with land between. */
	const uint64_t before = w.land.Digest();
	Result hole = dig(p, 25, -2);
	Check(hole.ok, "a hole is dug " + hole.message, w.land.Height(p.x, p.y));
	run(400);
	Check(w.land.Height(p.x, p.y) < -1 && w.land.Water(p.x, p.y) == Terrain::NO_WATER, "a hole behind the coast stays dry");
	/* Then the bank goes. */
	const FloodPlan plan = FloodIf(w.land, p + (sea - p) * 0.6, 30);
	Check(plan.wet && !plan.away, "the preview shows the water", double(plan.blocks.size()));
	stroke++;
	bool told = false;
	for (int i = 0; i < 60; i++) told |= !w.Do(Dig(p + (sea - p) * 0.6, 30, -2, stroke), Threads).message.empty();
	Check(told, "the player hears that water comes in");
	Check(w.land.Water(p.x, p.y) == Terrain::NO_WATER, "it takes a while");
	int steps = 0;
	while (steps < 4000 && !w.Floods().fronts.empty()) {
		run(1); steps++;
		if (steps == 100) {
			auto back = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
			Check(back && back->Digest() == w.Digest(), "saved in the middle of it " + why);
			if (back) { for (int i = 0; i < 200; i++) { w.Step(); back->Step(); } steps += 200; Check(w.Digest() == back->Digest(), "and it runs on the same"); }
		}
	}
	Check(w.land.Water(p.x, p.y) == 0, "the sea has come in", steps);
	Sound(w, "after the flood");
	size_t triangles = 0;
	for (int tile = 0; tile < TILE_COUNT * TILE_COUNT; tile++) triangles += WaterMesh(w.land, tile).indices.size() / 3;
	Check(triangles > 20, "water to draw", double(triangles));
	Check(w.Do({1, Undo{}}, Threads).ok, "undo after the flood");
	const Result second = w.Do({1, Undo{}}, Threads);
	Check(second.ok, "and the hole too " + second.message);
	Check(w.land.Height(p.x, p.y) > 0.5 && w.land.Water(p.x, p.y) == Terrain::NO_WATER, "the land is back", w.land.Digest() == before);
	/* Without floods the water stays where it is. */
	Check(w.Do({1, EconomyCommand{ChangeSetting{Setting::Flooding, 0}}}, Threads).ok, "no floods");
	dig(p, 25, -2); dig(p + (sea - p) * 0.6, 30, -2);
	run(300);
	Check(w.land.Water(p.x, p.y) == Terrain::NO_WATER, "it stays dry");
	Check(w.Do({1, EconomyCommand{ChangeSetting{Setting::Flooding, 1}}}, Threads).ok, "floods again");
	/* Rivers and lakes: what the land allows, or a refusal. Nothing may run away. */
	int wet = 0, away = 0, dry = 0;
	size_t most = 0;
	int largest = 0;
	double slowest = 0;
	for (int k = 0; k < 40; k++) {
		const River &river = w.Map()->Rivers()[r.Below(uint32_t(w.Map()->Rivers().size()))];
		const RiverPoint &q = river.points[r.Below(uint32_t(river.points.size()))];
		const double turn = r.Below(6283) / 1000.0;
		const Vec2 at = q.p.XY() + Vec2{Cos(turn), Sin(turn)} * 30;
		stroke++;
		Result last;
		bool ran = false, no = false;
		for (int i = 0; i < 30; i++) {
			const double t = Now();
			last = w.Do(Dig(at, 30, w.land.Height(at.x, at.y) - 3, stroke), Threads);
			slowest = std::max(slowest, Now() - t);
			ran |= last.ok && !last.message.empty(); no |= last.message.starts_with("The water would run away");
		}
		wet += ran; away += no; dry += !ran && !no;
		for (int i = 0; i < 6000 && !w.Floods().fronts.empty(); i++) { run(1); most = std::max(most, w.Floods().fronts.size()); }
		if (!w.Floods().fronts.empty()) { Check(false, "a flood that does not end"); break; }
		if (w.Floods().left <= 0 && ran && q.p.z > FLOOD_DEPTH) Check(false, "it ran away at " + std::to_string(at.x) + ", " + std::to_string(at.y));
		if (ran && q.p.z > FLOOD_DEPTH) largest = std::max(largest, FLOOD_MOST - w.Floods().left);
		if (!Healthy(w, why)) { Check(false, "river " + std::to_string(k) + ": " + why); break; }
	}
	std::printf("      %d floods, %d refused, %d without water, at most %d blocks and %zu fronts, slowest brush %.1f ms\n", wet, away, dry, largest, most, slowest);
	Check(wet > 5, "rivers flood too", wet);
}

/** Another company joins a canal where it lies in the sea. The bank of the new one may not close the old one. */
static void TestMouth()
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = 3; c.width = c.depth = 4; c.climate = Climate::North;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	World w(g, Threads);
	w.Do({1, EconomyCommand{StartCompany{}}}, Threads);
	Command two = Line(Kind::Canal, {691, 1237}, {1151, 1309});
	two.player = two.company = 2;
	const Result one = w.Do(Line(Kind::Canal, {767, 1196}, {311, 1432}), Threads);
	Check(one.ok, "a canal from the sea " + one.message);
	Sound(w, "is sound");
	const uint64_t before = w.land.Digest();
	const Result other = w.Do(two, Threads);
	Check(other.ok, "another company joins it " + other.message);
	Sound(w, "and both are deep enough");
	Command back{2, Undo{}, 2};
	Check(w.Do(back, Threads).ok && w.land.Digest() == before, "undo gives the same land");
}

static void TestLocks()
{
	Lock lock;
	lock.id = 7; lock.s = 100; lock.a = 4; lock.b = 8;
	Locks locks;
	struct Ship { uint32_t id; bool upper; AtLock what = AtLock::Wait; int sails = 0; int done = 0; };
	std::vector<Ship> ships;
	for (uint32_t i = 1; i <= 6; i++) ships.push_back({i, i % 3 == 0});
	int inside = 0, most = 0, tick = 0;
	bool wrong = false, healthy = true;
	std::vector<uint32_t> order;
	for (; tick < 20000 && order.size() < ships.size(); tick++) {
		inside = 0;
		for (Ship &s : ships) {
			if (s.done) continue;
			const bool go = locks.Use(lock, s.id, s.upper, s.what);
			const double level = (s.what == AtLock::Leave) != s.upper ? lock.b : lock.a;
			if ((s.what == AtLock::Enter || s.what == AtLock::Leave) && std::abs(locks.Water(lock) - level) > 1e-9) wrong = true;
			if (s.what == AtLock::Wait && go) { s.what = AtLock::Enter; s.sails = 300; }
			else if (s.what == AtLock::Enter && --s.sails == 0) s.what = AtLock::Inside;
			else if (s.what == AtLock::Inside && go) { s.what = AtLock::Leave; s.sails = 300; }
			else if (s.what == AtLock::Leave && --s.sails == 0) { s.done = tick; order.push_back(s.id); }
			inside += s.what != AtLock::Wait && !s.done;
		}
		most = std::max(most, inside);
		locks.Step();
		healthy &= locks.Healthy();
	}
	Check(order.size() == ships.size(), "six ships pass, in seconds", tick / 20.0);
	Check(most == 1, "one at a time", most);
	Check(!wrong && healthy, "a gate is only open when the water is at its height");
	std::printf("      order:"); for (uint32_t id : order) std::printf(" %u%s", id, id % 3 == 0 ? " down" : " up"); std::printf("\n");
	for (int i = 0; i < 3000; i++) locks.Step();
	Check(locks.chambers.empty() && locks.Water(lock) == 4, "then the lock rests with low water");
	/* A ship that is lost does not block it. */
	for (int i = 0; i < 200; i++) { locks.Use(lock, 9, true, AtLock::Wait); locks.Step(); }
	bool passed = false;
	for (int i = 0; i < 2000 && !passed; i++) { passed = locks.Use(lock, 10, false, AtLock::Wait); locks.Step(); }
	Check(passed, "a ship that says nothing more loses its turn");
}

static void TestWild(uint32_t seed)
{
	World w = NewWorld(seed, 4);
	Random r{seed * 77};
	std::string why;
	int built = 0, tried = 0;
	std::map<std::string, int> reasons;
	for (int k = 0; k < 500; k++) {
		Command c = Wild(w, r, {0, 0}, 1900);
		if (r.Below(100) < 55) {
			const double x = r.Below(3601) - 1800.0;
			const double y = r.Below(3601) - 1800.0;
			Vec2 a{x, y};
			if (r.Below(2)) if (Hit h = w.Net()->Nearest(a, 1500, Kind::Canal); h.edge) { const Edge &e = *w.Net()->GetEdge(h.edge); a = r.Below(2) ? e.path.At(h.s) : e.path.At(r.Below(2) ? 0 : e.Length()); }
			const double turn = r.Below(6283) / 1000.0;
			const double far = 60 + r.Below(1400);
			c = Water(a, a + Vec2{Cos(turn), Sin(turn)} * far);
			if (r.Below(8) == 0) std::get<Build>(c.what).draft.b_up = int32_t(r.Below(30000)) - 5000;
			tried++;
			const Result done = w.Do(c, Threads);
			built += done.ok;
			if (!done.ok) reasons[done.message]++;
		} else w.Do(c, Threads);
		w.Step(&static_cast<const Parallel &>(Parallel(Threads)));
		if (!Healthy(w, why)) { const Draft *d = std::get_if<Build>(&c.what) ? &std::get<Build>(c.what).draft : nullptr; std::printf("      command %zu kind %d, %.1f, %.1f to %.1f, %.1f\n", c.what.index(), d ? int(d->kind) : -1, d ? d->ax / 1000.0 : 0, d ? d->ay / 1000.0 : 0, d ? d->bx / 1000.0 : 0, d ? d->by / 1000.0 : 0); if (const Sculpt *b = std::get_if<Sculpt>(&c.what)) std::printf("      brush %d at %.1f, %.1f radius %.0f\n", int(b->brush), b->x / 1000.0, b->y / 1000.0, b->radius / 1000.0); Check(false, "step " + std::to_string(k) + ": " + why); break; }
	}
	size_t locks = 0;
	double metres = 0;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Canal) { locks += e->locks.size(); metres += e->Length(); }
	std::printf("      %d of %d canals built, %.0f m and %zu locks are left\n", built, tried, metres, locks);
	for (auto &[what, n] : reasons) std::printf("      %4d  %s\n", n, what.c_str());
	Check(built > 20, "canals are built", built);
	auto back = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(back && back->Digest() == w.Digest(), "saved and loaded " + why);
}

static void TestSame()
{
	/* The same numbers with every compiler. See TestSame in the other tests. */
	static constexpr uint64_t EXPECTED = 0x3b817b30884fcd6a;
	uint64_t all = 0;
	for (int n = 0; n < 2; n++) {
		uint64_t digest[2];
		for (int k = 0; k < 2; k++) {
			const Parallel &how = k ? Parallel(Serial) : Parallel(Threads);
			World w = NewWorld(uint32_t(41 + n), 4);
			Random r{uint32_t(900 + n)};
			for (int i = 0; i < 150; i++) {
				const double x = r.Below(3601) - 1800.0;
				const double y = r.Below(3601) - 1800.0;
				const double turn = r.Below(6283) / 1000.0;
				const double far = 100 + r.Below(1200);
				if (i % 3 == 0) w.Do(Wild(w, r, {0, 0}, 1900), how); else w.Do(Water({x, y}, Vec2{x, y} + Vec2{Cos(turn), Sin(turn)} * far), how);
				w.Step(&how);
			}
			digest[k] = w.Digest();
		}
		Check(digest[0] == digest[1], "the number of threads does not matter");
		all = all * 1099511628211ull ^ digest[0];
	}
	std::printf("      digest 0x%016llx\n", (unsigned long long)all);
	Check(all == EXPECTED, "the same as on other computers");
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"draw", TestDraw}, {"cross", TestCross}, {"locks", TestLocks}, {"mouth", TestMouth}, {"river", TestRiver}, {"fresh", TestFresh}, {"paint", TestPaint}, {"flood", TestFlood}, {"wild1", [] { TestWild(1); }}, {"wild2", [] { TestWild(2); }}, {"wild3", [] { TestWild(3); }}, {"wild4", [] { TestWild(4); }}, {"wild5", [] { TestWild(5); }}, {"wild6", [] { TestWild(6); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
