// Riverfold: checks of the rules. No engine and no graphics card needed.
// rv_test PART runs one part, so that parts can run at the same time. The parts are in main().
#include "common.h"

static void TestMath()
{
	double worst = 0;
	Random r;
	for (int i = 0; i < 200000; i++) {
		double x = r.Next() / 4294967296.0 * 400 - 200;
		double y = r.Next() / 4294967296.0 * 4 - 2;
		worst = std::max({worst, std::abs(Sin(x) - std::sin(x)), std::abs(Cos(x) - std::cos(x)), std::abs(Atan2(y, x) - std::atan2(y, x)), std::abs(Exp(y) / std::exp(y) - 1), std::abs(Acos(y / 2) - std::acos(y / 2))});
	}
	Check(worst < 1e-13, "own sine, cosine, angle and power agree with those of the system", worst);
	double off = 0, turn = 0;
	for (int i = 0; i < 20000; i++) {
		double v[4];
		for (double &q : v) q = r.Next() / 4294967296.0;
		Vec2 a{0, 0}, b{50 + 400 * v[0], 300 * v[1] - 150}, da{Cos(v[2] * 2 - 1), Sin(v[2] * 2 - 1)}, db{Cos(v[3] * 2 - 1), Sin(v[3] * 2 - 1)};
		Path p = Path::Join(a, da, b, db);
		off = std::max({off, (p.At(p.length) - b).Length(), (p.At(0) - a).Length()});
		turn = std::max({turn, (p.Direction(0) - da).Length(), (p.Direction(p.length) - db).Length()});
		for (size_t k = 1; k < p.arcs.size(); k++) turn = std::max(turn, (p.arcs[k].dir - p.arcs[k - 1].Direction(p.arcs[k - 1].length)).Length());
	}
	Check(off < 1e-6 && turn < 1e-6, "two arcs join smoothly", std::max(off, turn));
}

static void TestRegion()
{
	double t = Now();
	World w(SEED, Threads);
	std::printf("region made in %.0f ms, %zu tiles changed\n", Now() - t, w.land.EditedTiles());
	World again(SEED, Serial);
	Check(w.Digest() == again.Digest(), "one thread and eight threads make the same region");
	std::string why;
	Check(Healthy(w, why), ("the first region is healthy " + why).c_str());
	NetworkPtr net = w.Net();
	RoadSurface s;
	double tightest = 1e9, grade = 0, length = 0;
	for (const EdgePtr &e : net->edges) if (e) {
		if (e->kind == Kind::Road) { AddRoad(s, *e); continue; }
		tightest = std::min(tightest, e->path.SmallestRadius()); length += e->Length();
		for (size_t i = 0; i + 1 < e->z.size(); i++) grade = std::max(grade, std::abs(e->z[i + 1] - e->z[i]) / e->Spacing());
	}
	for (const NodePtr &n : net->nodes) if (n) AddCrossing(s, *net, n->id);
	std::printf("railway: %.0f m, steepest %.2f%%, tightest bend %.0f m, %zu houses\n", length, grade * 100, tightest, w.Houses()->size());
	Check(grade < 0.028 && tightest > 170, "the railway is gentle enough", tightest);

	/* Roads and crossings share their edges: each open edge of the asphalt lies beside a pavement. */
	const Surface &m = s.asphalt;
	std::map<std::tuple<long long, long long, long long>, int> ids;
	std::map<std::pair<int, int>, int> edges;
	std::vector<Vec3> points;
	auto id = [&](uint32_t i) { Vec3 p = m.vertices[i].p; auto [it, fresh] = ids.try_emplace({std::llround(p.x * 1000), std::llround(p.y * 1000), std::llround(p.z * 1000)}, int(ids.size())); if (fresh) points.push_back(p); return it->second; };
	for (size_t i = 0; i < m.indices.size(); i += 3) for (int k = 0; k < 3; k++) { int a = id(m.indices[i + k]), b = id(m.indices[i + (k + 1) % 3]); edges[{a, b}]++; }
	int twice = 0, wide = 0;
	double eight = 0, four = 0;
	for (auto &[e, n] : edges) {
		twice += n > 1;
		if (edges.contains({e.second, e.first})) continue;
		double l = (points[e.first].XY() - points[e.second].XY()).Length();
		/* The crossing has one edge of 8 m where the road has two of 4 m. */
		if (std::abs(l - 8) < 0.02) { eight++; wide++; } else if (std::abs(l - 4) < 0.02) four++;
	}
	Check(twice == 0, "no road surface lies over another", twice);
	Check(four == 2 * eight && wide > 30, "roads and crossings share their edges", four - 2 * eight);
	double apart = 1e9;
	auto inside = [](const Edge &r, size_t i) { double at = r.Spacing() * i; return at > r.cut_a && at < r.Length() - r.cut_b; };
	for (const EdgePtr &a : net->edges) for (const EdgePtr &b : net->edges) {
		if (!a || !b || a == b || a->kind != Kind::Road) continue;
		for (size_t i = 0; i < a->line.size(); i++) for (size_t j = 0; inside(*a, i) && j < b->line.size(); j++) if (inside(*b, j)) apart = std::min(apart, (a->line[i] - b->line[j]).Length());
	}
	Check(apart > 2 * ROAD_HALF, "roads only meet at crossings", apart);
	t = Now();
	size_t plants = PlantsIn(w.land, *net, 512, 512, 512).size();
	std::printf("%zu plants in %.1f ms\n", plants, Now() - t);

	/* Low bridges through a wood. */
	int built = 0, felled = 0;
	size_t below = 0;
	for (int i = 0; i < 4000 && built < 5; i++) {
		Vec2 a{(Hash01(i, 1, 5) - 0.5) * 24000, (Hash01(i, 2, 5) - 0.5) * 24000}, b = a + Vec2{160, 0};
		if (w.land.CoverAt(a.x + 80, a.y, w.land.Height(a.x + 80, a.y)).forest < 0.8) continue;
		auto beside = [&] { size_t n = 0; for (const Plant &p : PlantsIn(w.land, *w.Net(), int(a.x) - 10, int(a.y) - 20, 180)) if (p.p.x > a.x + 40 && p.p.x < a.x + 120 && std::abs(p.p.y - a.y) < 8 && w.land.Height(p.p.x, p.p.y) > w.land.Height(a.x, a.y) - 3) n++; return n; };
		const size_t old = beside();
		Result r = w.Do(Line(Kind::Road, a, b, 9, 9), Threads);
		if (!r.ok) continue;
		built++;
		felled += int(old);
		below += beside();
	}
	Check(built == 5 && felled > 5 && below == 0, "no trees stand below a low bridge", double(below));
}

/** Holds each brush in place and drags it, also at the edge of the region and with long frames. */
static void TestBrushes()
{
	World w(SEED, Threads);
	double worst_ms = 0, total = 0;
	int strokes = 0;
	struct Try { double x, y, r; } tries[] = {{-4000, 3000, 40}, {7000.3, -5000.7, 120}, {15950, 15950, 90}, {-15950, -15950, 60}, {900, w.town.y, 80}, {3000, -9000, 200}};
	uint32_t stroke = 0;
	for (Try q : tries) {
		for (Brush b : {Brush::Raise, Brush::Lower, Brush::Flatten, Brush::Smooth, Brush::Terrace, Brush::Cliff, Brush::Beach}) {
			double jump = 0, steep = 0, x = q.x;
			stroke++;
			for (int i = 0; i < 180; i++) {
				x = std::min(15990.0, q.x + (i > 90 ? (i - 90) * 1.5 : 0));
				float old = w.land.Sample(int(x), int(q.y));
				double start = Now();
				w.Do({1, Sculpt{b, Mm(x), Mm(q.y), Mm(q.r), 1000, i % 60 == 59 ? 400000 : 16667, b == Brush::Beach ? 0 : b >= Brush::Terrace ? 5000 : 30000, stroke}}, Threads);
				double ms = Now() - start;
				worst_ms = std::max(worst_ms, ms); total += ms; strokes++;
				if (b != Brush::Flatten) jump = std::max(jump, double(std::abs(w.land.Sample(int(x), int(q.y)) - old)));
			}
			for (int y = std::max(int(q.y - q.r), -15998); y < std::min(q.y + q.r, 15997.0); y++) for (int px = std::max(int(x - q.r), -15998); px < std::min(x + q.r, 15997.0); px++) {
				if (w.land.Kept(px, y) || w.land.Kept(px + 1, y)) continue;
				steep = std::max(steep, double(std::abs(w.land.Sample(px + 1, y) - w.land.Sample(px, y))));
			}
			/* A frame counts for at most 0.1 s, see Terrain::Apply. In that time the widest brush lifts its middle by 3.4 m, a fiftieth of its radius: a soft hill, not a step. */
			char text[128];
			std::snprintf(text, sizeof text, "brush %d radius %.0f at %.0f, %.0f: steepest %.2f, largest step", int(b), q.r, q.x, q.y, steep);
			Check(jump < std::max(2.2, q.r * 0.02) && steep < (b == Brush::Cliff ? 3.6 : 2.0), text, jump);
		}
	}
	std::printf("brush: average %.2f ms, longest %.2f ms\n", total / strokes, worst_ms);
	/* A second of raising is a second of raising, however it is cut into pieces. */
	double least = 1e9, most = 0;
	for (int piece : {1000, 2500, 4000, 10000, 25000}) {
		World one(SEED, Threads);
		auto high = [&] { double sum = 0; int n = 0; for (int y = -9030; y <= -8970; y += 3) for (int x = 2970; x <= 3030; x += 3) { sum += one.land.Sample(x, y); n++; } return sum / n; };
		const double before = high();
		for (int i = 0; i < 1000000 / piece; i++) { one.Do({1, Sculpt{Brush::Raise, Mm(3000), Mm(-9000), Mm(60), 1000, piece, 30000, uint32_t(i / 100)}}, Threads); if (i % 5 == 4) one.Step(); }
		const double rise = high() - before;
		std::printf("     pieces of %.1f ms: %.3f m\n", piece / 1000.0, rise);
		least = std::min(least, rise); most = std::max(most, rise);
	}
	Check(least > 0.3 && most < least * 1.03, "short pieces raise as much as long ones", most / least);
	std::string why;
	Check(Healthy(w, why), ("brushes leave roads and tracks alone " + why).c_str());
	World fresh(SEED, Threads);
	int undone = 0;
	while (w.Do({1, Undo{}}, Threads).ok) undone++;
	Check(undone == 42 && w.Digest() == fresh.Digest(), "each stroke is one step back, and all steps back give the first land", undone);

	/* Terraces and cliffs on a hill, and a beach on a steep shore. */
	auto slope = [&](int x, int y) { return std::max(std::abs(fresh.land.Sample(x + 1, y) - fresh.land.Sample(x, y)), std::abs(fresh.land.Sample(x, y + 1) - fresh.land.Sample(x, y))); };
	auto find = [&](double least, double most, bool shore) {
		for (int y = -15000; y < 15000; y += 170) for (int x = -15000; x < 15000; x += 170) {
			const double z = fresh.land.Height(x, y), a = (fresh.land.Height(x + 30, y) - fresh.land.Height(x - 30, y)) / 60, b = (fresh.land.Height(x, y + 30) - fresh.land.Height(x, y - 30)) / 60, s = std::sqrt(a * a + b * b);
			if (s < least || s > most || (shore ? std::abs(z) > 1 : z < 15)) continue;
			bool free = true;
			for (int j = -80; j <= 80; j += 8) for (int i = -80; i <= 80; i += 8) free &= !fresh.land.Kept(x + i, y + j);
			if (free) return std::pair{x, y};
		}
		return std::pair{0, 0};
	};
	for (Brush b : {Brush::Terrace, Brush::Cliff, Brush::Beach}) {
		const auto [x, y] = find(0.15, 0.6, b == Brush::Beach);
		auto level = [&](double &steepest) { int n = 0, all = 0; steepest = 0; for (int j = -40; j <= 40; j++) for (int i = -40; i <= 40; i++) { const double s = slope(x + i, y + j); if (b == Brush::Beach && std::abs(fresh.land.Sample(x + i, y + j)) > 1.5) continue; all++; n += s < (b == Brush::Beach ? 0.13 : 0.05); steepest = std::max(steepest, s); } return double(n) / std::max(all, 1); };
		double steep = 0, more = 0;
		const double was = level(steep);
		for (int k = 0; k < 250; k++) fresh.Do({1, Sculpt{b, Mm(x), Mm(y), 80000, 1000, 50000, b == Brush::Beach ? 0 : 6000, 99}}, Threads);
		const double now = level(more);
		std::printf("  at %d, %d: %.0f%% was level, now %.0f%%; steepest %.2f, now %.2f\n", x, y, was * 100, now * 100, steep, more);
		Check((x || y) && now > was + 0.3 && (b == Brush::Cliff ? more > 1.5 : more < 1.4), b == Brush::Terrace ? "steps in a hill" : b == Brush::Cliff ? "cliffs" : "a beach", now * 100);
		fresh.Do({1, Undo{}}, Threads);
	}
}

/** The things that a player does first. */
static void TestDrawing()
{
	World w(SEED, Threads);
	const uint64_t first = w.Digest();
	std::string why;
	auto draw = [&](const char *name, const Command &c) { Result r = w.Do(c, Threads); std::string text = std::string(name) + " " + r.message; Check(r.ok && Healthy(w, why), (text + why).c_str()); why.clear(); return r.ok; };
	auto refuse = [&](const char *name, const Command &c, const char *part) { uint64_t before = w.Digest(); Result r = w.Do(c, Threads); Check(!r.ok && r.message.find(part) != std::string::npos && w.Digest() == before, (std::string(name) + ": " + r.message).c_str()); };

	/* A flat and dry place without anything. */
	Vec2 o{-5000, w.land.RiverY(-5000) + 500};
	auto at = [&](double x, double y) { return o + Vec2{x, y}; };
	draw("a straight road", Line(Kind::Road, at(0, 0), at(200, 0)));
	draw("a road that goes on in a bend", Line(Kind::Road, at(200, 0), at(300, 80)));
	size_t before = w.Net()->nodes.size();
	draw("a road across another makes a crossing", Line(Kind::Road, at(90, -110), at(120, 120)));
	Check(w.Net()->nodes.size() == before + 3, "one crossing and two ends", double(w.Net()->nodes.size() - before));
	draw("a road from the middle of another", Line(Kind::Road, at(40, 0), at(20, -90)));
	Hit hit = w.Net()->Nearest(at(200, 0), 5, Kind::Road);
	Check(hit.distance < 0.01 && w.Net()->GetEdge(hit.edge)->path.At(hit.s).y - at(200, 0).y < 0.01, "a bend starts where the road ended", hit.distance);
	draw("a track", Line(Kind::Track, at(-60, 60), at(-60, -400)));
	draw("a track that goes on in a bend", Line(Kind::Track, at(-60, -400), at(60, -640)));
	draw("a switch", Line(Kind::Track, at(-60, -120), at(-120, -420)));
	draw("a road over a level crossing", Line(Kind::Road, at(0, 0), at(-160, 0)));
	bool level = false;
	for (const EdgePtr &e : w.Net()->edges) level |= e && !e->crossings.empty();
	Check(level, "the road knows about the level crossing");
	refuse("a sharp bend of a track", Line(Kind::Track, at(-60, 60), at(-20, 90)), "tight");
	{
		/* One piece with a chosen direction at both ends, and bends where one arc would be too tight. */
		for (Kind kind : {Kind::Road, Kind::Track, Kind::Canal}) {
			const double size = kind == Kind::Road ? 1 : 5;
			const Vec2 a = at(1500, 0), b = a + Vec2{140, 60} * size;
			for (int turn = 0; turn < 8; turn++) {
				Command c = Line(kind, a, b);
				Draft &d = std::get<Build>(c.what).draft;
				const Vec2 on{Cos(turn * PI / 4), Sin(turn * PI / 4)};
				d.has_dir = true; d.dx = Mm(a.x + 100); d.dy = Mm(a.y);
				d.has_end = true; d.ex = Mm(b.x + on.x * 100); d.ey = Mm(b.y + on.y * 100);
				const Plan p = MakePlan(w.land, *w.Net(), *w.Houses(), d);
				Check(!p.path.arcs.empty() && p.path.SmallestRadius() >= RulesOf(kind, d.road).radius - 0.01, "a line with two directions has no bend that is too tight", turn);
				if (p.path.arcs.empty()) continue;
				Check((p.path.At(p.path.length) - b).Length() < 0.01 && (p.path.Direction(p.path.length) - on).Length() < 0.001 && (p.path.Direction(0) - Vec2{1, 0}).Length() < 0.001, "it leaves and arrives as asked", turn);
				for (size_t i = 1; i < p.path.arcs.size(); i++) { const Arc &q = p.path.arcs[i - 1], &r = p.path.arcs[i]; Check((q.At(q.length) - r.start).Length() < 0.001 && (q.Direction(q.length) - r.dir).Length() < 0.001, "its parts join smoothly", turn); }
			}
		}
		Command c = Line(Kind::Road, at(600, 200), at(760, 240));
		Draft &e = std::get<Build>(c.what).draft;
		e.has_dir = true; e.dx = Mm(at(700, 200).x); e.dy = e.ay; e.has_end = true; e.ex = Mm(at(860, 240).x); e.ey = e.by;
		const size_t count = w.Net()->edges.size();
		draw("an S in one piece", c);
		Check(w.Net()->edges.size() == count + 1, "without a node in the middle", double(w.Net()->edges.size() - count));
	}
	refuse("a short road", Line(Kind::Road, at(500, 0), at(505, 0)), "Too short");
	refuse("a steep road", Line(Kind::Road, at(500, 0), at(560, 0), 0, 20), "Too steep");
	/* Over the road without a crossing. */
	draw("a ramp", Line(Kind::Road, at(150, -330), at(150, -150), 0, 9));
	before = w.Net()->nodes.size();
	draw("a bridge over a road", Line(Kind::Road, at(150, -150), at(152, 130), 0, 9));
	Check(w.Net()->nodes.size() == before + 1, "a bridge makes no crossing", double(w.Net()->nodes.size() - before));
	refuse("a house in the way", Line(Kind::Road, w.town + Vec2{100, 120}, w.town + Vec2{-40, 118}), "");
	/* A train on the new track, that goes up and down. */
	draw("a train", {1, PlaceTrain{Mm(at(-60, -100).x), Mm(at(-60, -100).y)}});
	double apart = 0, moved = 0, steps = 0;
	int turned = 0;
	bool pushing = false;
	Vec3 old{};
	for (int i = 0; i < 20 * 400; i++) {
		w.Step();
		Train &t = w.trains[1];
		turned += t.pushing != pushing; pushing = t.pushing;
		Vec3 f, b;
		for (int v = 0; v < Train::VEHICLES; v++) { t.Place(*w.Net(), v, 0, f, b); apart = std::max(apart, std::abs((f.XY() - b.XY()).Length() - Train::BOGIES)); }
		t.Place(*w.Net(), 0, 0, f, b);
		if (i > 0) { double step = (f.XY() - old.XY()).Length(); steps = std::max(steps, step); moved += step; }
		old = f;
	}
	Check(turned >= 4 && moved > 1000, "the train drives up and down", moved);
	Check(apart < 0.05 && steps < 1.5, "its wheels stay on the rails, without a jump", steps);
	hit = w.Net()->Nearest(old.XY(), 3, Kind::Track);
	refuse("removing the track below a train", {1, Remove{Mm(old.x), Mm(old.y)}}, "train");
	Vec2 gone = at(290, 60);
	Check(w.Do({1, Remove{Mm(gone.x), Mm(gone.y)}}, Threads).ok && w.Net()->Nearest(gone, 5, Kind::Road).edge == 0 && Healthy(w, why), ("a road is removed " + why).c_str());
	/* Without trains everything goes back exactly. */
	World u(SEED, Threads);
	int built = 0;
	for (const Command &c : {Line(Kind::Road, at(0, 0), at(200, 0)), Line(Kind::Road, at(90, -110), at(120, 120)), Line(Kind::Track, at(-60, 60), at(-60, -400)), Line(Kind::Track, at(-60, -120), at(-120, -420)), Line(Kind::Road, at(0, 0), at(-160, 0)), Command{1, Remove{Mm(at(180, 0).x), Mm(at(180, 0).y)}}}) built += u.Do(c, Threads).ok;
	Check(built == 6 && u.Digest() != first, "six things are built", built);
	while (u.Do({1, Undo{}}, Threads).ok) {}
	Check(u.Digest() == first, "undo brings back the exact world");
}

static void TestWild(uint64_t seed)
{
	World w(SEED, Threads);
	Random r{seed};
	std::map<std::string, int> refused;
	double worst_plan = 0, worst_do = 0, plan_total = 0;
	int built = 0, plans = 0;
	std::string why;
	bool healthy = true, exact = true;
	for (int i = 0; i < 1400 && healthy && exact; i++) {
		Vec2 middle = i % 3 == 0 ? w.town : i % 3 == 1 ? Vec2{-5000, w.land.RiverY(-5000) + 500} : Vec2{15400, 15400};
		Command c = Wild(w, r, middle, i % 3 == 0 ? 700 : 500);
		if (auto *b = std::get_if<Build>(&c.what)) {
			double t = Now();
			Plan p = MakePlan(w.land, *w.Net(), *w.Houses(), b->draft);
			worst_plan = std::max(worst_plan, Now() - t); plan_total += Now() - t; plans++;
		}
		uint64_t before = i % 5 == 0 ? w.Digest() : 0;
		NetworkPtr net = w.Net();
		double t = Now();
		Result res = w.Do(c, Threads);
		worst_do = std::max(worst_do, Now() - t);
		if (!res.ok && before) exact &= w.Digest() == before;
		if (!res.ok) { std::string text = res.message; text = text.substr(0, text.find_first_of("0123456789.")); refused[text]++; }
		if (res.ok && w.Net() != net) {
			built++;
			healthy = Healthy(w, why);
			if (!healthy) {
				double x = 0, y = 0;
				if (std::sscanf(std::strstr(why.c_str(), " at "), " at %lf, %lf", &x, &y) == 2) for (uint32_t id : w.Net()->Near(x - 30, y - 30, x + 30, y + 30)) {
					const Edge &e = *w.Net()->GetEdge(id);
					Hit h = w.Net()->Nearest({x, y}, 60, e.kind);
					double s = 0, d = 1e9;
					for (size_t k = 0; k < e.line.size(); k++) if ((e.line[k] - Vec2{x, y}).Length() < d) { d = (e.line[k] - Vec2{x, y}).Length(); s = k * e.Spacing(); }
					if (d < 40) std::printf("  edge %u kind %d nodes %u %u length %.1f cuts %.1f %.1f radius %.0f: %.1f m away at %.1f, z %.2f land %.2f bridge %d%s\n", id, int(e.kind), e.a, e.b, e.Length(), e.cut_a, e.cut_b, e.path.SmallestRadius(), d, s, e.Z(s), w.land.Height(e.At(s).x, e.At(s).y), e.OnBridge(s), h.edge == id ? " *" : "");
				}
				std::printf("  command %d broke it\n", i);
				if (auto *b = std::get_if<Build>(&c.what)) std::printf("  kind %d from %d, %d up %d to %d, %d up %d\n", int(b->draft.kind), b->draft.ax, b->draft.ay, b->draft.a_up, b->draft.bx, b->draft.by, b->draft.b_up);
			}
			if (healthy && before && !std::holds_alternative<Undo>(c.what) && !std::holds_alternative<PlaceTrain>(c.what)) {
				uint64_t after = w.Digest();
				if (w.Do({1, Undo{}}, Threads).ok) { exact &= w.Digest() == before; w.Do(c, Threads); exact &= w.Digest() == after; }
			}
		}
		for (int k = 0; k < 10; k++) w.Step();
	}
	for (auto &[text, count] : refused) std::printf("  %4d x %s\n", count, text.c_str());
	std::printf("built %d, plan average %.2f ms, longest %.1f ms, longest build %.1f ms, %zu trains\n", built, plan_total / plans, worst_plan, worst_do, w.trains.size());
	Check(healthy, ("wild drawing leaves a healthy network " + why).c_str(), built);
	Check(exact, "a refused command changes nothing, and undo is exact");
}

/** The fingerprint of a long game. It must be the same on every computer and with every compiler. */
/** A preview must stay sane while the mouse is still close to where the line starts. */
/** The ends of banks: straight beside an airfield, and without steps where a bridge begins. */
static void TestBanks()
{
	MapChoices c;
	c.empty = true; c.width = c.depth = 4;
	const Vec2 way{Cos(0.5), Sin(0.5)};
	std::vector<LandChange> log;
	Terrain field(MapPlan::Make(c, Threads));
	const double ground = field.Height(0, 0);
	Slab s;
	s.width = 180; s.bays = 2; s.field.size = 1; s.z = ground + 12;
	for (int i = 0; i <= 100; i++) s.line.push_back(way * (i * 2.0 - 100));
	field.Shape(PadsOf(s), Threads, log);
	double low = 1e9, high = -1e9;
	for (int i = -70; i <= 70; i++) { const Vec2 p = way * 124.0 + way.Left() * double(i); const double z = field.Height(p.x, p.y); low = std::min(low, z); high = std::max(high, z); }
	Check(low > ground + 1 && high < ground + 11 && high - low < 0.2, "the bank at the end of an airfield is straight, without ribs", high - low);

	Terrain road(MapPlan::Make(c, Threads));
	Corridor line{{}, {}, 5, 0};
	for (int i = -40; i <= 40; i++) { line.line.push_back({way.x * i * 2, way.y * i * 2, ground + 8}); line.bridge.push_back(i >= 0); }
	road.Shape({line}, Threads, log);
	double most = 0;
	for (int i = -20; i <= 20; i++) for (int k = -4; k <= 10; k++) { const Vec2 p = way * double(k) + way.Left() * double(i); most = std::max(most, std::abs(road.Height(p.x, p.y) - road.Height(p.x + way.x, p.y + way.y))); }
	Check(most > 1 && most < 4, "where a bridge begins the bank goes down in a few metres, not in steps", most);
	const Vec2 below = way * 8.0;
	Check(std::abs(road.Height(below.x, below.y) - ground) < 0.1, "below the bridge the land stays", road.Height(below.x, below.y) - ground);
}

static void TestShort()
{
	World w(SEED, Threads);
	const Vec2 o{-5000, w.land.RiverY(-5000) + 500};
	auto sane = [](double v) { return std::abs(v) < 1e7; }; // Also false for what is not a number.
	int bad = 0;
	for (Kind kind : {Kind::Road, Kind::Track}) {
		const double y = kind == Kind::Road ? 0 : 130;
		Check(w.Do(Line(kind, {o.x, o.y + y}, {o.x + 170, o.y + y + 20}), Threads).ok, "a line to go on from");
		const Result r = w.Do(Line(kind, {o.x + 170, o.y + y + 20}, {o.x + 340, o.y + y + 24}), Threads);
		for (int turn = 0; turn < 24; turn++) for (double far : {0.0, 0.001, 0.4, 0.99, 1.0, 1.01, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 7.0, 9.0, 14.0, 20.0, 40.0, 90.0, 171.17}) for (int up : {0, 6}) {
			const Vec2 from{r.end.x, r.end.y}, to = from + Vec2{Cos(turn * PI / 12), Sin(turn * PI / 12)} * far;
			const Draft d = std::get<Build>(Line(kind, from, to, 0, up).what).draft;
			const Plan p = MakePlan(w.land, *w.Net(), *w.Houses(), d);
			bool ok = sane(p.length) && p.state.size() == p.line.size();
			for (const Vec3 &v : p.line) ok &= sane(v.x) && sane(v.y) && sane(v.z);
			if (!ok && bad++ < 8) std::printf("kind %d far %g turn %d up %d: length %g, %zu points, first %g %g %g, %s\n", int(kind), far, turn, up, p.length, p.line.size(), p.line.empty() ? 0 : p.line[0].x, p.line.empty() ? 0 : p.line[0].y, p.line.empty() ? 0 : p.line[0].z, p.problem.c_str());
		}
	}
	Check(bad == 0, "very short lines have sane places", bad);
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x659dedc1dba1e8c4;
	uint64_t digest[2];
	auto play = [&](int k) {
		World w(SEED, k ? Parallel(Serial) : Parallel(Threads));
		Random r{77};
		for (int i = 0; i < 500; i++) {
			Command c = Wild(w, r, i % 2 ? w.town : Vec2{-5000, w.land.RiverY(-5000) + 500}, 600);
			w.Do(c, k ? Parallel(Serial) : Parallel(Threads));
			for (int n = 0; n < 24; n++) w.Step();
		}
		digest[k] = w.Digest();
	};
	std::thread other(play, 1);
	play(0);
	other.join();
	Check(digest[0] == digest[1], "the same commands give the same world with one and with eight threads");
	std::printf("digest after 12,000 steps: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "the world is the same as on the other computers. After a change of the rules, put the new number in TestSame");
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"math", TestMath}, {"region", TestRegion}, {"brushes", TestBrushes}, {"banks", TestBanks}, {"drawing", TestDrawing}, {"wild1", [] { TestWild(1); }}, {"wild2", [] { TestWild(2); }}, {"wild3", [] { TestWild(3); }}, {"wild4", [] { TestWild(4); }}, {"wild5", [] { TestWild(5); }}, {"short", TestShort}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
