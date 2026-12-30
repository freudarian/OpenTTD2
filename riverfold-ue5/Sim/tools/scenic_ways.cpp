// Trial only: between neighbouring towns, does a beautiful detour pay? rv_scenic_ways climate=0 seed=1 size=16
#include "../tests/common.h"
#include "pool.h"
#include "rv/town.h"
#include "rv/woods.h"
#include <cstring>
static rv::Pool pool;
static void Work(int count, const std::function<void(int)> &work) { for (int i = 0; i < count; i++) work(i); }
static int Arg(int c, char **a, const char *n, int o) { size_t l = std::strlen(n); for (int i = 1; i < c; i++) if (!std::strncmp(a[i], n, l) && a[i][l] == '=') return std::atoi(a[i] + l + 1); return o; }
int main(int count, char **args)
{
	MapChoices c; c.seed = uint32_t(Arg(count, args, "seed", 1)); c.width = c.depth = Arg(count, args, "size", 16); c.climate = Climate(Arg(count, args, "climate", 0)); c.first_year = 1950;
	NewGame g; g.map = MapPlan::Make(c, Work);
	World w(g, Work);
	const MapPlan &m = *w.Map(); const auto woods = w.Trees();
	/* Seen from places 100 m apart, kept for all lines. */
	std::map<std::pair<int, int>, float> seen; std::map<std::pair<int, int>, bool> wet;
	auto look = [&](Vec2 p) {
		const std::pair<int, int> key{int(std::lround(p.x / 100)), int(std::lround(p.y / 100))};
		if (auto f = seen.find(key); f != seen.end()) return f->second;
		p = {key.first * 100.0, key.second * 100.0};
		double water = 0, low = 1e9, high = -1e9;
		for (int k = 0; k < 16; k++) for (double r : {60.0, 150.0, 300.0}) {
			const Vec2 q = p + Vec2{std::cos(k * M_PI / 8), std::sin(k * M_PI / 8)} * r;
			const double h = m.Height(q.x, q.y); low = std::min(low, h); high = std::max(high, h);
			if (m.Water(q.x, q.y) > h + 0.2) water += r < 100 ? 0.2 : r < 200 ? 0.12 : 0.06;
		}
		const double h = m.Height(p.x, p.y); wet[key] = m.Water(p.x, p.y) > h + 0.2;
		const double wood = std::min(1.0, (woods ? woods->Count(p, 100) : 0) / 60.0), hills = std::clamp((high - low - 15) / 60, 0.0, 1.0);
		return seen[key] = float(std::min(1.0, std::min(1.0, water) + wood * 0.6 + hills * 0.6));
	};
	auto dry = [&](Vec2 p) { return !wet[{int(std::lround(p.x / 100)), int(std::lround(p.y / 100))}]; };
	std::vector<const TownData *> towns; for (auto &[id, t] : w.Cities()->list) if (t.people >= 300) towns.push_back(&t);
	for (size_t i = 0; i < towns.size(); i++) for (size_t j = i + 1; j < towns.size(); j++) {
		const Vec2 a = towns[i]->Centre(), b = towns[j]->Centre(); const double far = (b - a).Length();
		if (far < 2000 || far > 6000) continue;
		const Vec2 to = (b - a) * (1 / far), side{-to.y, to.x};
		auto rate = [&](double A, double B, double &length, double &score, int &water) {
			length = score = 0; water = 0; Vec2 last = a; const int n = std::max(10, int(far / 100));
			for (int k = 1; k <= n; k++) { const double t = double(k) / n; const Vec2 p = a + to * (far * t) + side * (A * std::sin(M_PI * t) + B * std::sin(2 * M_PI * t)); const double step = (p - last).Length(); length += step; score += look(p) * step; water += !dry(p); last = p; }
			score /= length;
		};
		double l0, s0; int w0; rate(0, 0, l0, s0, w0);
		std::printf("PAIR %.1f straight %.2f %d", far / 1000, s0, w0);
		/* For each length that is allowed: the most beautiful way. */
		for (double more : {1.03, 1.06, 1.1, 1.15}) {
			double best = s0;
			for (double A = -0.3; A <= 0.301; A += 0.05) for (double B = -0.12; B <= 0.121; B += 0.04) { double l, s; int wt; rate(A * far, B * far, l, s, wt); if (l <= far * more && wt <= w0 + 1 && s > best) best = s; }
			std::printf(" %.2f", best);
		}
		std::printf("\n");
	}
	return 0;
}
