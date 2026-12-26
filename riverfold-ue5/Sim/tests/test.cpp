// Riverfold: checks of the land, the crossings and the railway. No engine and no graphics card needed.
#include "rv/network.h"
#include <chrono>
#include <cstdio>
#include <map>
#include <thread>

using namespace rv;
static int failures = 0;
static void Check(bool ok, const char *what, double value = 0) { std::printf("%s  %s (%.4g)\n", ok ? "ok  " : "FAIL", what, value); failures += !ok; }
static void Threads(int count, const std::function<void(int)> &work)
{
	if (count < 8) { for (int i = 0; i < count; i++) work(i); return; }
	std::atomic<int> next = 0;
	std::vector<std::jthread> pool;
	for (int t = 0; t < 8; t++) pool.emplace_back([&] { for (int i; (i = next++) < count;) work(i); });
}
static void Serial(int count, const std::function<void(int)> &work) { for (int i = 0; i < count; i++) work(i); }
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static void Surfaces(const Surface &m, const char *name)
{
	double smallest = 1e9;
	for (size_t i = 0; i < m.indices.size(); i += 3) {
		Vec3 a = m.vertices[m.indices[i]].p, b = m.vertices[m.indices[i + 1]].p, c = m.vertices[m.indices[i + 2]].p;
		smallest = std::min(smallest, (b.XY() - a.XY()).Cross(c.XY() - a.XY()));
	}
	Check(smallest > -1e-6, name, smallest);
}

int main()
{
	double t = Now();
	Region region(20261226, Threads);
	std::printf("region made in %.0f ms, %zu tiles changed\n", Now() - t, region.land.EditedTiles());
	Region again(20261226, Serial);
	bool same = true;
	for (int i = 0; i < 20000; i++) { int x = int(Hash(i, 1, 5) % 6000) - 2000, y = int(Hash(i, 2, 5) % 6000) - 2000; same &= region.land.Sample(x, y) == again.land.Sample(x, y); }
	Check(same, "one thread and eight threads make the same land");

	/* Roads. */
	Surfaces(region.roads.asphalt, "no asphalt triangle is folded over");
	Surfaces(region.roads.pavement, "no pavement triangle is folded over");
	std::map<std::pair<long long, long long>, int> edges;
	std::map<std::tuple<long long, long long, long long>, int> ids;
	const Surface &m = region.roads.asphalt;
	auto id = [&](uint32_t i) { Vec3 p = m.vertices[i].p; return ids.try_emplace({std::llround(p.x * 1000), std::llround(p.y * 1000), std::llround(p.z * 1000)}, int(ids.size())).first->second; };
	for (size_t i = 0; i < m.indices.size(); i += 3) for (int k = 0; k < 3; k++) edges[{id(m.indices[i + k]), id(m.indices[i + (k + 1) % 3])}]++;
	/* An open edge is fine beside a pavement, and wrong across a road. Cuts across a road are 4 m or 8 m long. */
	int twice = 0, gaps = 0;
	std::vector<Vec3> points(ids.size());
	for (auto &[key, value] : ids) points[value] = {std::get<0>(key) / 1000.0, std::get<1>(key) / 1000.0, std::get<2>(key) / 1000.0};
	for (auto &[e, n] : edges) {
		twice += n > 1;
		if (edges.contains({e.second, e.first})) continue;
		double l = (points[e.first].XY() - points[e.second].XY()).Length();
		if (std::abs(l - 8) < 0.02) { /* The crossing has one edge of 8 m where the road has two of 4 m. */
			Vec2 half = (points[e.first].XY() + points[e.second].XY()) * 0.5;
			bool found = false;
			for (const Vec3 &p : points) found |= (p.XY() - half).Length() < 0.02;
			gaps += !found;
		} else if (std::abs(l - 4) < 0.02) {
			bool found = false;
			for (auto &[f, k] : edges) found |= std::abs((points[f.first].XY() - points[f.second].XY()).Length() - 8) < 0.02 && ((points[f.first].XY() - points[e.second].XY()).Length() < 0.002 || (points[f.second].XY() - points[e.first].XY()).Length() < 0.002);
			gaps += !found;
		}
	}
	Check(twice == 0, "no road surface lies over another", twice);
	Check(gaps == 0, "roads and crossings share their edges", gaps);
	double apart = 1e9;
	auto inside = [](const Road &r, size_t i) { double at = r.length * i / (r.line.size() - 1); return at > r.cut_a && at < r.length - r.cut_b; };
	for (const Road &a : region.roads.roads) for (const Road &b : region.roads.roads) {
		if (&a == &b) continue;
		for (size_t i = 0; i < a.line.size(); i++) for (size_t j = 0; inside(a, i) && j < b.line.size(); j++) if (inside(b, j)) apart = std::min(apart, (a.line[i] - b.line[j]).Length());
	}
	Check(apart > 2 * RoadNetwork::HALF, "roads only meet at crossings", apart);
	double above = -1e9, below = 1e9;
	int bad = 0;
	for (const Vertex &v : m.vertices) {
		double d = v.p.z - region.land.Height(v.p.x, v.p.y);
		above = std::max(above, d); below = std::min(below, d);
		if (d < 0.05 && bad++ < 8) std::printf("  at %.1f, %.1f from the square: %.2f, u %.0f v %.1f\n", v.p.x - region.town.x, v.p.y - region.town.y, d, v.u, v.v);
	}
	Check(below > 0.05 && above < 1.0, "land never comes through the asphalt", below);

	/* Railway. */
	std::printf("railway: %.0f m, steepest %.2f%%, tightest bend %.0f m\n", region.railway.length, region.railway.steepest * 100, region.railway.tightest);
	Check(region.railway.steepest < 0.03 && region.railway.tightest > 180, "the railway is gentle enough", region.railway.tightest);
	double under = 1e9;
	for (const Vec3 &p : region.railway.line) under = std::min(under, p.z - region.land.Height(p.x, p.y));
	Check(under > 0.2, "land never covers the track", under);
	double close = 1e9;
	for (const Vec3 &p : region.railway.line) close = std::min(close, region.roads.Distance(p.XY()));
	Check(close > 20, "roads stay clear of the track", close);

	/* Brushes: hold each brush in place, and drag it, also at the edge of the region and with long frames. */
	double worst_ms = 0, total = 0;
	int strokes = 0;
	struct Try { double x, y, r; } tries[] = {{-4000, 3000, 40}, {7000.3, -5000.7, 120}, {15950, 15950, 90}, {-15950, -15950, 60}, {900, region.town.y, 80}, {3000, -9000, 200}};
	for (Try q : tries) {
		for (Brush b : {Brush::Raise, Brush::Lower, Brush::Flatten, Brush::Smooth}) {
			double before = region.land.Height(std::clamp(q.x, -15998.0, 15997.0), q.y), jump = 0, steep = 0;
			for (int i = 0; i < 180; i++) {
				double x = q.x + (i > 90 ? (i - 90) * 1.5 : 0), start = Now();
				if (x > 15990) x = 15990;
				float old = region.land.Sample(int(x), int(q.y));
				LandRect rect = region.land.Apply(b, x, q.y, q.r, 1, i % 60 == 59 ? 0.4 : 1 / 60.0, 30, Threads);
				double ms = Now() - start;
				worst_ms = std::max(worst_ms, ms); total += ms; strokes++;
				if (b != Brush::Flatten) jump = std::max(jump, double(std::abs(region.land.Sample(int(x), int(q.y)) - old)));
				if (i == 179) for (int y = rect.y0 + 1; y < rect.y1; y++) for (int px = rect.x0 + 1; px < rect.x1; px++) {
					if (region.land.Kept(px, y) || region.land.Kept(px + 1, y)) continue;
					steep = std::max(steep, double(std::abs(region.land.Sample(px + 1, y) - region.land.Sample(px, y))));
				}
			}
			char text[128];
			std::snprintf(text, sizeof text, "brush %d radius %.0f at %.0f, %.0f: steepest %.2f, largest step", int(b), q.r, q.x, q.y, steep);
			Check(jump < 2.2 && steep < 2.0 && std::isfinite(before), text, jump);
		}
	}
	std::printf("brush: average %.2f ms, longest %.2f ms\n", total / strokes, worst_ms);
	below = 1e9;
	for (const Vertex &v : m.vertices) below = std::min(below, v.p.z - region.land.Height(v.p.x, v.p.y));
	Check(below > 0.05, "brushes leave roads alone", below);

	t = Now();
	size_t plants = PlantsIn(region, 512, 512, 512).size();
	std::printf("%zu plants in %.1f ms, %zu houses\n", plants, Now() - t, HousesAlong(region).size());
	Train train;
	for (int i = 0; i < 20 * 600; i++) train.Step(region.railway, 0.05);
	Check(train.speed > 9 && train.speed < 28, "the train drives", train.speed);
	std::printf("%d failed\n", failures);
	return failures != 0;
}
