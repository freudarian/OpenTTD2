// Riverfold: makes the simple shapes of pieces for far away, and writes src/far_data.cpp. Run it again when a piece of a town, industry or station changes (4 minutes).
// Each piece is cut into a few parts, and each part becomes the smallest solid with sides in a small set of directions.
#include "rvart/airport.h"
#include "rvart/harbour.h"
#include "rvart/industry.h"
#include "rvart/line.h"
#include "rvart/night.h"
#include "rvart/plane.h"
#include "rvart/road.h"
#include "rvart/ship.h"
#include "rvart/train.h"
#include "rvart/roadside.h"
#include "rvart/station.h"
#include "rvart/town.h"
#include "rvart/yard.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>

using namespace rv::art;

namespace {

struct Point { V3 p, n; const Paint *paint; double area; };
struct Plane { V3 n; double d; bool cut = false; };
struct Part { std::vector<Point> points; std::vector<Plane> cuts, planes; double miss = 0; };
struct Face { V3 plain, tinted, centre; double rough = .8; Surface surface = Surface::Plain; bool round = false; std::vector<V3> corners; };

double Part3(V3 v, int k) { return k == 0 ? v.x : k == 1 ? v.y : v.z; }
V3 Axis(int k) { return {k == 0 ? 1.0 : 0, k == 1 ? 1.0 : 0, k == 2 ? 1.0 : 0}; }

/** Spread evenly over all sides, so that a brick wall and a smooth wall count the same. */
std::vector<Point> Sample(const Shape &s)
{
	std::vector<Point> out;
	double all = 0;
	std::vector<double> sums;
	for (const Triangle &t : s.triangles) sums.push_back(all += Len(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) / 2);
	if (all <= 0) return out;
	const int count = std::clamp(static_cast<int>(all / .004), 4000, 160000);
	Random r(77);
	size_t k = 0;
	for (int i = 0; i < count; i++) {
		const double at = (i + r.Unit()) / count * all;
		while (k + 1 < sums.size() && sums[k] < at) k++;
		while (k > 0 && sums[k - 1] > at) k--;
		const Triangle &t = s.triangles[k];
		double u = r.Unit(), v = r.Unit();
		if (u + v > 1) { u = 1 - u; v = 1 - v; }
		out.push_back({t.p[0] + (t.p[1] - t.p[0]) * u + (t.p[2] - t.p[0]) * v, Norm(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])), &t.paint, all / count});
	}
	return out;
}

/** The six main directions, and the ones in which much of this part looks, such as the slopes of a roof. */
void Fit(Part &part, bool leaves)
{
	std::vector<V3> ways;
	if (leaves) { double leaf = 0; for (const Point &q : part.points) leaf += q.paint->surface == Surface::Leaf; leaves = leaf > part.points.size() * .5; }
	const double keep = leaves ? .97 : part.cuts.empty() ? .993 : .98;
	for (int k = 0; k < 3; k++) { ways.push_back(Axis(k)); ways.push_back(-Axis(k)); }
	if (leaves) {
		ways = {{0, 0, 1}, {0, 0, -1}};
		for (int i = 0; i < 6; i++) for (double up : {-.75, .75}) { const double a = (i + (up > 0 ? .5 : 0)) * Pi / 3; ways.push_back(Norm({std::cos(a), std::sin(a), up})); }
		V3 low{1e9, 1e9, 1e9}, high = -low;
		for (const Point &q : part.points) { low = {std::min(low.x, q.p.x), std::min(low.y, q.p.y), std::min(low.z, q.p.z)}; high = {std::max(high.x, q.p.x), std::max(high.y, q.p.y), std::max(high.z, q.p.z)}; }
		if (high.z - low.z > 1.6 * (high.x - low.x)) for (int i = 0; i < 6; i++) { ways.push_back({std::cos(i * Pi / 3), std::sin(i * Pi / 3), 0}); ways.push_back(Norm({std::cos(i * Pi / 3), std::sin(i * Pi / 3), .32})); } // Tall and thin: a poplar or a spruce.
	} else {
		double all = 0;
		std::vector<std::pair<V3, double>> groups;
		for (const Point &q : part.points) {
			all += q.area;
			bool found = false;
			for (auto &[n, area] : groups) if (Dot(Norm(n), q.n) > .985) { n = n + q.n * q.area; area += q.area; found = true; break; }
			if (!found && groups.size() < 400) groups.push_back({q.n * q.area, q.area});
		}
		std::sort(groups.begin(), groups.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
		for (const auto &[n, area] : groups) {
			if (ways.size() >= 14 || area < all * .02) break;
			const V3 way = Norm(n);
			bool close = false;
			for (V3 w : ways) close = close || Dot(w, way) > .95;
			if (!close) ways.push_back(way);
		}
		/* Gables have thin slopes, which count for little above. So look where a corner of the box is empty. */
		V3 low{1e9, 1e9, 1e9}, high = -low;
		for (const Point &q : part.points) { low = {std::min(low.x, q.p.x), std::min(low.y, q.p.y), std::min(low.z, q.p.z)}; high = {std::max(high.x, q.p.x), std::max(high.y, q.p.y), std::max(high.z, q.p.z)}; }
		for (int side = 0; side < 4; side++) {
			V3 best;
			double most = .6;
			for (int steep = 20; steep <= 60; steep += 5) {
				const double c = std::cos(steep * Pi / 180), t = std::sin(steep * Pi / 180);
				const V3 n = side == 0 ? V3{t, 0, c} : side == 1 ? V3{-t, 0, c} : side == 2 ? V3{0, t, c} : V3{0, -t, c};
				double far = -1e9;
				for (const Point &q : part.points) far = std::max(far, Dot(q.p, n));
				const double empty = Dot({n.x > 0 ? high.x : low.x, n.y > 0 ? high.y : low.y, high.z}, n) - far;
				if (empty > most) { most = empty; best = n; }
			}
			bool close = most <= .6;
			for (V3 w : ways) close = close || Dot(w, best) > .95;
			if (!close) ways.push_back(best);
		}
	}
	part.planes = part.cuts;
	for (V3 w : ways) {
		std::vector<double> far;
		for (const Point &q : part.points) far.push_back(Dot(q.p, w));
		/* Leaves out the tips of small ornaments. */
		const size_t k = std::min(far.size() - 1, static_cast<size_t>(far.size() * keep));
		std::nth_element(far.begin(), far.begin() + k, far.end());
		part.planes.push_back({w, far[k]});
	}
}

bool Inside(const Part &part, V3 p, double margin) { for (const Plane &s : part.planes) if (Dot(p, s.n) > s.d + margin) return false; return true; }

/** Square metres of the solid that hang over nothing, seen along the three axes. */
double Miss(const Part &part)
{
	constexpr double CELL = .15;
	double miss = 0;
	for (int k = 0; k < 3; k++) {
		const int a = (k + 1) % 3, b = (k + 2) % 3;
		double low[2] = {1e9, 1e9}, high[2] = {-1e9, -1e9};
		for (const Point &q : part.points) { low[0] = std::min(low[0], Part3(q.p, a)); high[0] = std::max(high[0], Part3(q.p, a)); low[1] = std::min(low[1], Part3(q.p, b)); high[1] = std::max(high[1], Part3(q.p, b)); }
		const int wide = static_cast<int>((high[0] - low[0]) / CELL) + 1, tall = static_cast<int>((high[1] - low[1]) / CELL) + 1;
		std::vector<uint8_t> hit(static_cast<size_t>(wide) * tall);
		for (const Point &q : part.points) hit[static_cast<size_t>((Part3(q.p, b) - low[1]) / CELL) * wide + static_cast<size_t>((Part3(q.p, a) - low[0]) / CELL)] = 1;
		/* What is closed all around, such as a window or a house without its roof, may be filled. */
		std::vector<std::pair<int, int>> open;
		auto flow = [&](int i, int j) { if (i < 0 || j < 0 || i >= wide || j >= tall) return; uint8_t &h = hit[static_cast<size_t>(j) * wide + i]; if (h == 0) { h = 2; open.push_back({i, j}); } };
		for (int i = 0; i < wide; i++) { flow(i, 0); flow(i, tall - 1); }
		for (int j = 0; j < tall; j++) { flow(0, j); flow(wide - 1, j); }
		while (!open.empty()) { const auto [i, j] = open.back(); open.pop_back(); flow(i - 1, j); flow(i + 1, j); flow(i, j - 1); flow(i, j + 1); }
		for (int j = 0; j < tall; j++) for (int i = 0; i < wide; i++) {
			if (hit[static_cast<size_t>(j) * wide + i] != 2) continue;
			const double u = low[0] + (i + .5) * CELL, v = low[1] + (j + .5) * CELL;
			double from = -1e9, to = 1e9;
			for (const Plane &s : part.planes) {
				const double along = Part3(s.n, k), left = s.d - Part3(s.n, a) * u - Part3(s.n, b) * v;
				if (std::abs(along) < 1e-9) { if (left < 0) to = -1e10; } else if (along > 0) to = std::min(to, left / along); else from = std::max(from, left / along);
			}
			if (to > from) miss += CELL * CELL;
		}
	}
	return miss;
}

std::vector<V3> Polygon(const Part &part, const Plane &on)
{
	const V3 u = Norm(Cross(on.n, std::abs(on.n.z) < .9 ? V3{0, 0, 1} : V3{1, 0, 0})), v = Cross(on.n, u), o = on.n * on.d;
	std::vector<V3> poly{o - u * 500 - v * 500, o + u * 500 - v * 500, o + u * 500 + v * 500, o - u * 500 + v * 500};
	for (const Plane &s : part.planes) {
		if (&s == &on) continue;
		std::vector<V3> next;
		for (size_t i = 0; i < poly.size(); i++) {
			const V3 a = poly[i], b = poly[(i + 1) % poly.size()];
			const double da = Dot(a, s.n) - s.d, db = Dot(b, s.n) - s.d;
			if (da <= 0) next.push_back(a);
			if ((da < 0 && db > 0) || (da > 0 && db < 0)) next.push_back(Mix(a, b, da / (da - db)));
		}
		poly = std::move(next);
		if (poly.size() < 3) return {};
	}
	std::vector<V3> clean;
	for (V3 p : poly) if (clean.empty() || Len(p - clean.back()) > .02) clean.push_back(p);
	while (clean.size() > 1 && Len(clean.front() - clean.back()) < .02) clean.pop_back();
	return clean.size() < 3 ? std::vector<V3>{} : clean;
}

struct Mixed {
	V3 plain, tinted; double area = 0, rough = 0, of[static_cast<int>(Surface::End)] = {};
	void Add(const Point &q) { (q.paint->tinted ? this->tinted : this->plain) = (q.paint->tinted ? this->tinted : this->plain) + q.paint->rgb * q.area; this->rough += q.paint->rough * q.area; this->of[static_cast<int>(q.paint->surface)] += q.area; this->area += q.area; }
	void Give(Face &f) const { f.plain = this->plain * (1 / this->area); f.tinted = this->tinted * (1 / this->area); f.rough = this->rough / this->area; f.surface = static_cast<Surface>(std::max_element(this->of, this->of + static_cast<int>(Surface::End)) - this->of); }
};

/** Paint that can be seen from outside, looking against `n`. Mortar behind bricks doesn't count. */
Mixed Seen(const std::vector<Point> &points, V3 n, const std::function<bool(V3)> &inside, double deep = .012)
{
	constexpr double CELL = .2;
	const V3 u = Norm(Cross(n, std::abs(n.z) < .9 ? V3{0, 0, 1} : V3{1, 0, 0})), v = Cross(n, u);
	auto cell = [&](V3 p) { return std::pair<int, int>(static_cast<int>(std::floor(Dot(p, u) / CELL)), static_cast<int>(std::floor(Dot(p, v) / CELL))); };
	std::map<std::pair<int, int>, double> top;
	for (const Point &q : points) if (inside(q.p) && Dot(q.n, n) > .3) { auto [it, fresh] = top.try_emplace(cell(q.p), -1e9); it->second = std::max(it->second, Dot(q.p, n)); }
	Mixed out;
	for (const Point &q : points) if (Dot(q.n, n) > .7 && inside(q.p)) if (const auto it = top.find(cell(q.p)); it != top.end() && Dot(q.p, n) > it->second - (n.z > .2 ? .06 : deep)) out.Add(q);
	return out;
}

/** The walls of a house, from its plan. */
std::vector<Face> BakeWalls(const Shape &shape, const Plan &plan, bool wood)
{
	std::vector<Point> points = Sample(shape);
	if (wood) std::erase_if(points, [](const Point &q) { return !q.paint->tinted; }); // Not the white planks around the windows.
	std::vector<Face> out;
	Mixed all;
	for (const Point &q : points) all.Add(q);
	for (const Volume &v : plan.volumes) for (int side = 0; side < 4; side++) {
		const bool x = side % 2 == 0;
		const V3 n = side == 0 ? V3{1, 0, 0} : side == 1 ? V3{0, 1, 0} : side == 2 ? V3{-1, 0, 0} : V3{0, -1, 0};
		const double at = (side == 0 ? v.x1 : side == 1 ? v.y1 : side == 2 ? -v.x0 : -v.y0) + .03, low = x ? v.y0 : v.x0, high = x ? v.y1 : v.x1;
		const double rise = (x && v.roof == Volume::Roof::AlongX) || (!x && v.roof == Volume::Roof::AlongY) ? v.Rise() : 0, more = rise > 0 && (v.stepped || v.coped) ? .35 : 0;
		const V3 u = Cross({0, 0, 1}, n), o = n * at;
		auto to = [&](double s, double z) { V3 p = o + V3{0, 0, z}; if (x) p.y = s; else p.x = s; return p; };
		Face f;
		const Mixed seen = Seen(points, n, [&](V3 p) { const double s = x ? p.y : p.x; return std::abs(Dot(p, n) - at) < .35 && s > low - .1 && s < high + .1 && p.z > v.z0 && p.z < v.z1 + rise; }, wood ? .08 : .012);
		(seen.area > 1 ? seen : all).Give(f);
		const bool turn = (x ? u.y : u.x) < 0;
		const double a = turn ? high : low, b = turn ? low : high;
		f.corners = {to(a, v.z0), to(b, v.z0), to(b, v.z1 + more)};
		if (rise > 0) f.corners.push_back(to((a + b) / 2, v.z1 + rise + more));
		f.corners.push_back(to(a, v.z1 + more));
		out.push_back(f);
		if (more > 0) { /* These gables are also seen from behind, above the roof. */
			Face g = f;
			for (V3 &c : g.corners) c = c - n * .4;
			std::reverse(g.corners.begin(), g.corners.end());
			g.corners = {g.corners[1], g.corners[2], g.corners[3]};
			std::swap(g.corners[0], g.corners[1]); std::swap(g.corners[1], g.corners[2]);
			if (Dot(Cross(g.corners[1] - g.corners[0], g.corners[2] - g.corners[0]), n) > 0) std::swap(g.corners[1], g.corners[2]);
			out.push_back(g);
		}
	}
	return out;
}

/** Its roof, from the same plan. */
std::vector<Face> BakeRoof(const Shape &shape, const Plan &plan)
{
	std::vector<Point> points = Sample(shape);
	if (std::any_of(points.begin(), points.end(), [](const Point &q) { return q.paint->surface == Surface::Tile; })) std::erase_if(points, [](const Point &q) { return q.paint->surface != Surface::Tile; }); // Not the boards below them.
	std::vector<Face> out;
	Mixed all;
	for (const Point &q : points) all.Add(q);
	auto add = [&](std::vector<V3> c, V3 way) {
		if (Dot(Cross(c[1] - c[0], c[2] - c[0]), way) < 0) std::reverse(c.begin(), c.end());
		const V3 n = Norm(Cross(c[1] - c[0], c[2] - c[0]));
		V3 low = c[0], high = c[0];
		for (V3 p : c) { low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}; high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)}; }
		const Mixed seen = Seen(points, n, [&](V3 p) { return p.x > low.x - .1 && p.x < high.x + .1 && p.y > low.y - .1 && p.y < high.y + .1 && std::abs(Dot(p - c[0], n)) < .3; });
		Face f;
		(seen.area > 1 ? seen : all).Give(f);
		f.corners = std::move(c);
		out.push_back(f);
	};
	for (const Volume &v : plan.volumes) {
		if (v.roof == Volume::Roof::None) continue;
		constexpr double THICK = .1;
		const double low = v.z1 - v.eaves * v.pitch + THICK, x0 = v.x0 - v.eaves, x1 = v.x1 + v.eaves, y0 = v.y0 - v.eaves, y1 = v.y1 + v.eaves;
		if (v.roof == Volume::Roof::Hipped) {
			const double half = std::min(x1 - x0, y1 - y0) / 2, top = low + half * v.pitch;
			const bool wide = y1 - y0 > x1 - x0;
			const V3 p = wide ? V3{(x0 + x1) / 2, y0 + half, top} : V3{x0 + half, (y0 + y1) / 2, top}, q = wide ? V3{p.x, y1 - half, top} : V3{x1 - half, p.y, top};
			const V3 a{x1, y0, low}, b{x1, y1, low}, c{x0, y1, low}, d{x0, y0, low};
			add({a, b, q, wide ? p : q}, {1, 0, 1}); add({c, d, p, wide ? q : p}, {-1, 0, 1});
			add({b, c, wide ? q : p, q}, {0, 1, 1}); add({d, a, wide ? p : q, p}, {0, -1, 1});
			continue;
		}
		const bool along = v.roof == Volume::Roof::AlongX;
		const double verge = v.stepped || v.coped ? -.32 : .36, s0 = (along ? v.x0 : v.y0) - (v.join_low > 0 ? 0 : verge), s1 = (along ? v.x1 : v.y1) + (v.join_high > 0 ? 0 : verge), high = v.z1 + v.Rise() + THICK;
		const double t0 = along ? y0 : x0, t1 = along ? y1 : x1, t = (t0 + t1) / 2;
		auto at = [&](double s, double c, double z) { return along ? V3{s, c, z} : V3{c, s, z}; };
		add({at(s0, t1, low), at(s1, t1, low), at(s1, t, high), at(s0, t, high)}, at(0, 1, 1));
		add({at(s0, t0, low), at(s1, t0, low), at(s1, t, high), at(s0, t, high)}, at(0, -1, 1));
	}
	return out;
}

std::vector<Face> Bake(const Shape &shape, bool leaves, bool opening, bool bay, double &miss, double &total)
{
	std::vector<Part> parts(1);
	parts[0].points = Sample(shape);
	miss = total = 0;
	if (parts[0].points.empty()) return {};
	if (opening) { /* Only the front of a window or door. */
		V3 low{1e9, 1e9, 1e9}, high = -low;
		Mixed mix;
		for (const Point &q : parts[0].points) { low = {std::min(low.x, q.p.x), std::min(low.y, q.p.y), std::min(low.z, q.p.z)}; high = {std::max(high.x, q.p.x), std::max(high.y, q.p.y), std::max(high.z, q.p.z)}; }
		for (const Point &q : parts[0].points) if (q.n.x > .7 && q.p.x > -.12) mix.Add(q);
		if (mix.area <= 0) return {};
		Face f;
		mix.Give(f);
		Mixed glass;
		for (const Point &q : parts[0].points) if (q.paint->surface == Surface::Glass && q.n.x > .7) glass.Add(q);
		if (glass.area > .05) { // Glass lies deep, and would get lost behind its frame.
			Face g;
			glass.Give(g);
			f.plain = Mix(f.plain, g.plain, .8); f.tinted = Mix(f.tinted, g.tinted, .8); f.surface = Surface::Glass; f.rough = .4;
		}
		const double x = std::max(high.x, .1) + .06;
		f.corners = {{x, low.y, low.z}, {x, high.y, low.z}, {x, high.y, high.z}, {x, low.y, high.z}};
		return {f};
	}
	Fit(parts[0], leaves);
	/* One bay of a wall: beams and frames that stick out are left out, and it has no ends. */
	if (bay) {
		std::vector<double> front;
		for (const Point &q : parts[0].points) if (q.n.x > .7) front.push_back(q.p.x);
		for (int k = 2; k < 6; k++) { double far = -1e9; for (const Point &q : parts[0].points) far = std::max(far, Dot(q.p, parts[0].planes[k].n)); parts[0].planes[k].d = far; }
		if (!front.empty()) { std::nth_element(front.begin(), front.begin() + front.size() * 3 / 4, front.end()); parts[0].planes[0].d = front[front.size() * 3 / 4]; }
	}
	parts[0].miss = Miss(parts[0]);
	const size_t most = bay ? 1 : leaves ? 2 : 6;
	while (parts.size() < most) {
		size_t worst = 0;
		for (size_t i = 1; i < parts.size(); i++) if (parts[i].miss > parts[worst].miss) worst = i;
		const Part &old = parts[worst];
		if (old.miss < 1.0) break;
		double best = old.miss * .85 - .3;
		std::pair<Part, Part> chosen;
		bool found = false;
		for (int k = 0; k < 3; k++) {
			double low = 1e9, high = -1e9;
			for (const Point &q : old.points) { low = std::min(low, Part3(q.p, k)); high = std::max(high, Part3(q.p, k)); }
			if (high - low < 1) continue;
			for (int i = 1; i < 16; i++) {
				const double at = low + (high - low) * i / 16;
				Part a, b;
				a.cuts = b.cuts = old.cuts;
				a.cuts.push_back({Axis(k), at, true});
				b.cuts.push_back({-Axis(k), -at, true});
				for (size_t j = 0; j < old.points.size(); j++) (Part3(old.points[j].p, k) < at ? a : b).points.push_back(old.points[j]);
				if (a.points.size() < 60 || b.points.size() < 60) continue;
				Fit(a, leaves); Fit(b, leaves);
				a.miss = Miss(a); b.miss = Miss(b);
				if (a.miss + b.miss < best) { best = a.miss + b.miss; chosen = {std::move(a), std::move(b)}; found = true; }
			}
		}
		if (!found) break;
		parts[worst] = std::move(chosen.first);
		parts.push_back(std::move(chosen.second));
	}
	std::vector<Face> out;
	for (size_t i = 0; i < parts.size(); i++) {
		const Part &part = parts[i];
		miss += part.miss;
		V3 centre{0, 0, 0};
		Mixed any;
		double leafy = 0;
		for (const Point &q : part.points) { centre = centre + q.p * (1.0 / part.points.size()); any.Add(q); if (q.paint->surface == Surface::Leaf) leafy += q.area; }
		const bool round = leaves && leafy > any.area * .5;
		for (const Plane &s : part.planes) {
			if (s.n.z < -.8 || (bay && s.n.x < .5)) continue; // Nobody sees it from below.
			Face f;
			f.corners = Polygon(part, s);
			if (f.corners.empty()) continue;
			double area = 0;
			for (size_t k = 1; k + 1 < f.corners.size(); k++) area += Dot(Cross(f.corners[k] - f.corners[0], f.corners[k + 1] - f.corners[0]), s.n) / 2;
			if (area < .06) continue;
			V3 middle{0, 0, 0};
			for (V3 c : f.corners) middle = middle + c * (1.0 / f.corners.size());
			/* Sides between two parts are not seen. */
			bool hidden = false;
			for (size_t k = 0; k < parts.size() && !hidden; k++) {
				if (k == i) continue;
				hidden = Inside(parts[k], middle + s.n * .03, .02);
				for (V3 c : f.corners) hidden = hidden && Inside(parts[k], Mix(c, middle, .1) + s.n * .03, .02);
			}
			if (hidden) continue;
			total += area;
			Mixed near;
			if (!round) near = Seen(part.points, s.n, [&](V3 p) { return Dot(p, s.n) > s.d - .8; });
			(near.area > area * .02 ? near : any).Give(f);
			if (!round && s.n.z > .25) { // A roof has the colour of its tiles, not that of its edges.
				std::vector<Point> tiles;
				for (const Point &q : part.points) if (q.paint->surface == Surface::Tile) tiles.push_back(q);
				if (tiles.size() > part.points.size() * .2) { const Mixed roof = Seen(tiles, s.n, [&](V3 p) { return Dot(p, s.n) > s.d - .8; }); if (roof.area > area * .2) roof.Give(f); }
			}
			if (round) { f.round = true; f.centre = centre - V3{0, 0, .3}; f.surface = Surface::Leaf; if (s.n.z < -.2) { f.plain = f.plain * .75; f.tinted = f.tinted * .75; } }
			out.push_back(f);
			/* Glass in a wall becomes a side of its own. */
			if (round || std::abs(s.n.z) > .3) continue;
			const V3 u = Norm(Cross({0, 0, 1}, s.n)), v = Cross(s.n, u);
			double a0 = 1e9, a1 = -1e9, b0 = 1e9, b1 = -1e9;
			Mixed glass;
			for (const Point &q : part.points) if (q.paint->surface == Surface::Glass && Dot(q.n, s.n) > .75 && Dot(q.p, s.n) > s.d - .6) { glass.Add(q); a0 = std::min(a0, Dot(q.p, u)); a1 = std::max(a1, Dot(q.p, u)); b0 = std::min(b0, Dot(q.p, v)); b1 = std::max(b1, Dot(q.p, v)); }
			if (glass.area < .3 || glass.area < (a1 - a0) * (b1 - b0) * .35) continue;
			Face g;
			glass.Give(g);
			if (const double full = std::min(1.0, glass.area / ((a1 - a0) * (b1 - b0)) + .1); full < .85) { g.plain = Mix(f.plain, g.plain, full); g.tinted = Mix(f.tinted, g.tinted, full); g.surface = f.surface; } // Rows of windows with much wall between them.
			const V3 o = s.n * (s.d + .06);
			g.corners = {o + u * a0 + v * b0, o + u * a1 + v * b0, o + u * a1 + v * b1, o + u * a0 + v * b1};
			out.push_back(g);
		}
	}
	return out;
}

} // namespace

int main(int argc, char **argv)
{
	std::set<int> used;
	auto take = [&](const std::vector<Placement> &all) { for (const Placement &p : all) if (p.piece >= 0) used.insert(p.piece); }; // -1: this one has no such part.
	for (int clime = 0; clime < 4; clime++) for (int year : {1900, 1950, 1990}) for (uint64_t seed = 1; seed < 9; seed++) for (bool dry : {true, false}) if (dry || clime == 2) take(SampleQuarter(true, seed, static_cast<Clime>(clime), year, dry));
	for (int kind = 0; kind < static_cast<int>(Town::End); kind++) for (int clime = 0; clime < 4; clime++) for (int i = 0; i < 40; i++) {
		TownArt art;
		art.kind = static_cast<Town>(kind); art.clime = static_cast<Clime>(clime); art.seed = i * 977 + 5; art.town = i / 4; art.varied = true; art.dry = i % 2;
		art.floors = 1 + i % 6; art.width = 9 + i % 7 * 4; art.depth = 9 + i % 5 * 4; art.front = i % 3 * 2; art.year = 1880 + i * 3; art.local = i % 3 == 0; art.left = i % 4 == 1; art.right = i % 5 == 1;
		take(BuildTown(art).still);
	}
	take(SampleTrees());
	for (int i = 0; i < piece::WINDOW; i++) used.insert(i);
	/* Industries, stations, airports, docks and depots. Those that no town has are switched on by themselves in the game. */
	const std::set<int> town = used;
	std::vector<Placement> all;
	auto look_at = [&](auto &&make) { Shape body; take(make(body)); };
	for (int which = 0; which < 37; which++) for (int clime = 0; clime < 4; clime++) for (int dry = 0; dry < (clime == 2 ? 2 : 1); dry++) for (uint64_t seed = 0; seed < 4; seed++) {
		take(SampleWorks(which, 0, seed > 0, seed, static_cast<Clime>(clime), dry != 0));
	}
	for (int look = 0; look < static_cast<int>(StationLook::End); look++) for (int clime = 0; clime < 4; clime++) for (uint64_t seed = 0; seed < 12; seed++) for (bool varied : {false, true}) for (bool dry : {false, true}) {
		StationArt art;
		art.look = static_cast<StationLook>(look); art.seed = seed; art.clime = static_cast<Clime>(clime); art.varied = varied; art.dry = dry;
		take(BuildStation(art).still);
		look_at([&](Shape &body) { return SampleStation(body, art.look, varied, seed, art.clime, dry); });
	}
	for (int look = 0; look < AIRPORT_SAMPLES; look++) look_at([&](Shape &body) { return SampleAirport(look, body); });
	for (int look = 0; look < 5; look++) look_at([&](Shape &body) { return SampleHarbour(look, body); });
	look_at([&](Shape &body) { return SampleRig(body); });
	for (int which = 0; which < 25; which++) if (which != 11) look_at([&](Shape &body) { return SampleRoadside(which, body); }); // 11 are cars.
	look_at([&](Shape &body) { return SampleYard(body, 0); });
	look_at([&](Shape &body) { return SampleBridges(body); });
	for (bool far : {false, true}) look_at([&](Shape &body) { return SampleKinds(body, far); });
	/* Not the vehicles that stand there. */
	std::set<int> built = std::move(used);
	used.clear();
	for (int look = 0; look < 12; look++) { look_at([&](Shape &body) { return SampleBoats(look, body); }); look_at([&](Shape &body) { return SamplePlanes(look, body); }); look_at([&](Shape &body) { return SampleCars(look, body); }); look_at([&](Shape &body) { return SampleRoad(look, body); }); }
	look_at([&](Shape &body) { return SampleTrains(body); });
	std::erase_if(built, [&](int i) { const bool out = used.contains(i) && !town.contains(i); if (out && DetailOf(i) < 2) std::printf("NOT %s\n", PieceAt(i).name.c_str()); return out; });
	used = std::move(built);
	std::erase_if(used, [](int i) { return i >= piece::CROP_GREEN && i <= piece::SCARECROW; }); // The game shows no crops at this distance.
	auto wall_of = [](int i) { int body = 0; while (body + 1 < BODIES && WallPiece(body + 1, 0) <= i) body++; return static_cast<Body>(body); };
	FILE *f = std::fopen(argc > 1 ? argv[1] : "src/far_data.cpp", "wb");
	if (f == nullptr) return 1;
	std::fprintf(f, "// Riverfold: simple shapes of pieces for far away. Written by tools/bake_far.cpp: do not change it by hand.\n#include <cstdint>\n\nnamespace rv::art {\n\nextern const int16_t FAR_DATA[];\nextern const int FAR_SIZE;\n\nconst int16_t FAR_DATA[] = {\n");
	std::fprintf(f, "%d,\n", piece::COUNT % 32768);
	int size = 1, made = 0, left = 0;
	for (int i : used) {
		const int detail = DetailOf(i);
		const std::string name = PieceAt(i).name;
		const bool opening = detail == 2 && (name.find("Window") != std::string::npos || name.find("Door") != std::string::npos);
		if (detail > 1 && !opening) continue;
		Shape s = MakePiece(i);
		if (i == piece::LOLLY || i == piece::CONE) for (Triangle &t : s.triangles) if (t.p[0].z > 1.2) t.paint.surface = Surface::Leaf; // Round like other trees.
		double leaf = 0;
		for (const Triangle &t : s.triangles) leaf += t.paint.surface == Surface::Leaf;
		double miss = 0, total = 0;
		const bool leafy = leaf > s.triangles.size() * .25 || name.rfind("Tree_", 0) == 0;
		bool bay = false;
		if (i >= piece::CITY_FOOT) for (const char *part : {"Blank", "Window", "_Wall", "Base", "Foot", "Door", "Shop"}) bay = bay || name.find(part) != std::string::npos;
		const std::vector<Face> faces = i < piece::ROOFS ? BakeWalls(s, PlanOf(wall_of(i)), name.find("_Log") != std::string::npos) : i < piece::FEET ? BakeRoof(s, PlanOf(static_cast<Body>((i - piece::ROOFS) / COVERS))) : Bake(s, leafy, opening, bay, miss, total);
		int triangles = 0;
		for (const Face &q : faces) triangles += static_cast<int>(q.corners.size()) - 2;
		/* A shape with much open space, such as a mast, would become a block. */
		const bool open = i == piece::HEADFRAME || i == piece::WINDING_WHEEL || i == piece::WIND_PUMP || i == piece::WIND_WHEEL || i == piece::PORTICO || name.rfind("Bridge_Truss", 0) == 0 || name == "Bridge_Portal" || name == "Bridge_Bent" || name == "Bridge_Concrete_Deck" || name == "Bridge_Tube_Track"; // Bars or columns that close a ring, which Miss takes for a wall.
		const bool bad = open || (!opening && name.rfind("Roof_", 0) != 0 && leaf == 0 && miss > total * (town.contains(i) ? .22 : .11) + .5);
		std::printf("%s %s: %d of %zu triangles, %.1f of %.1f m2 too much\n", bad ? "LEFT" : "ok", name.c_str(), triangles, s.triangles.size(), miss, total);
		if (faces.empty() || bad) { left++; continue; }
		made++;
		std::string line;
		auto put = [&](double v) { line += std::to_string(std::clamp(static_cast<int>(std::lround(v)), -32768, 32767)) + ","; size++; };
		auto three = [&](V3 v, double k) { put(v.x * k); put(v.y * k); put(v.z * k); };
		put(town.contains(i) ? i : i + 8192); put(static_cast<double>(faces.size()));
		for (const Face &q : faces) {
			put(static_cast<int>(q.surface)); put(q.rough * 100); put(q.round);
			const double shade = q.round ? 1e4 : 8.6e3; // Joints and ledges throw small shadows, which are gone here.
			three(q.plain, shade); three(q.tinted, shade);
			if (q.round) three(q.centre, 100);
			put(static_cast<double>(q.corners.size()));
			for (V3 c : q.corners) three(c, 100);
		}
		std::fprintf(f, "%s\n", line.c_str());
	}
	std::fprintf(f, "};\nconst int FAR_SIZE = %d;\n\n} // namespace rv::art\n", size);
	std::fclose(f);
	std::printf("%d made, %d left, %d numbers\n", made, left, size);
	return 0;
}
