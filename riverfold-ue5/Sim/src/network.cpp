// Riverfold: roads, crossings, the railway and what stands beside them.
#include "rv/network.h"
#include <cassert>
#include <numbers>

namespace rv {

static Vec2 Bezier(Vec2 a, Vec2 b, Vec2 c, Vec2 d, double t)
{
	double s = 1 - t;
	return a * (s * s * s) + b * (3 * s * s * t) + c * (3 * s * t * t) + d * (t * t * t);
}

/** Points of equal distance along a line of many small pieces. */
static std::vector<Vec2> Even(const std::vector<Vec2> &in, double step, double &length)
{
	length = 0;
	for (size_t i = 1; i < in.size(); i++) length += (in[i] - in[i - 1]).Length();
	int count = std::max(2, int(std::ceil(length / step)));
	std::vector<Vec2> out{in[0]};
	double walked = 0;
	size_t i = 1;
	for (int k = 1; k < count; k++) {
		double want = length * k / count;
		while (i < in.size() - 1 && walked + (in[i] - in[i - 1]).Length() < want) { walked += (in[i] - in[i - 1]).Length(); i++; }
		double piece = (in[i] - in[i - 1]).Length();
		out.push_back(in[i - 1] + (in[i] - in[i - 1]) * (piece > 0 ? (want - walked) / piece : 0));
	}
	out.push_back(in.back());
	return out;
}

/** One end of a road, seen from its crossing. */
struct Arm {
	Road *road;
	bool from_b;
	double angle;
	double cut = 0;
	double Spacing() const { return road->length / (road->line.size() - 1); }
	Vec2 Point(double s) const
	{
		double f = std::clamp(s / Spacing(), 0.0, double(road->line.size() - 1));
		size_t i = std::min(size_t(f), road->line.size() - 2);
		if (from_b) { size_t n = road->line.size() - 1; return road->line[n - i] + (road->line[n - i - 1] - road->line[n - i]) * (f - i); }
		return road->line[i] + (road->line[i + 1] - road->line[i]) * (f - i);
	}
	Vec2 Forward(double s) const { double e = Spacing() * 0.5, lo = std::max(0.0, s - e), hi = std::min(road->length, s + e); return (Point(hi) - Point(lo)).Unit(); }
	Vec2 Edge(double s, double side) const { return Point(s) + Forward(s).Left() * side; }
};

static void Quad(Surface &m, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { m.indices.insert(m.indices.end(), {a, b, c, a, c, d}); }

/** A pavement with a kerb. The line runs along the road with the pavement on its left. */
static void AddPavement(Surface &m, const std::vector<Vec3> &inner, const std::vector<Vec2> &left)
{
	uint32_t base = uint32_t(m.vertices.size());
	double along = 0;
	for (size_t i = 0; i < inner.size(); i++) {
		if (i > 0) along += (inner[i].XY() - inner[i - 1].XY()).Length();
		Vec3 p = inner[i];
		Vec2 o = p.XY() + left[i] * RoadNetwork::PAVEMENT;
		double top = p.z + RoadNetwork::KERB;
		m.vertices.push_back({{p.x, p.y, p.z - 0.05}, -0.2, along});
		m.vertices.push_back({{p.x, p.y, top}, 0, along});
		m.vertices.push_back({{o.x, o.y, top}, RoadNetwork::PAVEMENT, along});
		m.vertices.push_back({{o.x, o.y, p.z - 0.6}, RoadNetwork::PAVEMENT + 0.7, along});
		if (i == 0) continue;
		uint32_t n = base + uint32_t(i) * 4, q = n - 4;
		for (uint32_t k = 0; k < 3; k++) Quad(m, q + k, n + k, n + k + 1, q + k + 1);
	}
}

void RoadNetwork::Build(const Terrain &land)
{
	this->asphalt = {};
	this->pavement = {};
	for (RoadNode &n : this->nodes) {
		double sum = 0;
		int count = 0;
		for (int dy = -24; dy <= 24; dy += 8) for (int dx = -24; dx <= 24; dx += 8) { sum += land.Generated(n.p.x + dx, n.p.y + dy); count++; }
		n.z = std::max(sum / count, 3.5);
	}
	for (Road &r : this->roads) {
		Vec2 a = this->nodes[r.a].p, d = this->nodes[r.b].p;
		double reach = (d - a).Length() * 0.38;
		std::vector<Vec2> raw;
		for (int i = 0; i <= 400; i++) raw.push_back(Bezier(a, a + r.tangent_a.Unit() * reach, d + r.tangent_b.Unit() * reach, d, i / 400.0));
		r.line = Even(raw, 2.0, r.length);
	}

	/* Crossings. */
	for (size_t n = 0; n < this->nodes.size(); n++) {
		std::vector<Arm> arms;
		for (Road &r : this->roads) {
			if (r.a == int(n)) arms.push_back({&r, false, 0});
			if (r.b == int(n)) arms.push_back({&r, true, 0});
		}
		for (Arm &a : arms) { Vec2 d = a.Point(8) - a.Point(0); a.angle = std::atan2(d.y, d.x); }
		std::sort(arms.begin(), arms.end(), [](const Arm &a, const Arm &b) { return a.angle < b.angle; });
		size_t count = arms.size();
		if (count == 1) continue; // The end of a road is simply cut off.

		/* Where the left edge of an arm meets the right edge of the next one, and how far the round corner goes. */
		struct Corner { double s = 0, t = 0, f = 0; bool meets = false; Vec2 p; };
		std::vector<Corner> corners(count);
		for (size_t i = 0; i < count; i++) {
			Arm &a = arms[i], &b = arms[(i + 1) % count];
			Corner &c = corners[i];
			double la = std::min(70.0, a.road->length * 0.45), lb = std::min(70.0, b.road->length * 0.45);
			for (double s = 0; s < la && !c.meets; s += 0.5) {
				Vec2 p = a.Edge(s, HALF), pd = a.Edge(s + 0.5, HALF) - p;
				for (double t = 0; t < lb; t += 0.5) {
					Vec2 q = b.Edge(t, -HALF), qd = b.Edge(t + 0.5, -HALF) - q;
					double det = pd.Cross(qd);
					if (std::abs(det) < 1e-9) continue;
					double u = (q - p).Cross(qd) / det, v = (q - p).Cross(pd) / det;
					if (u < 0 || u > 1 || v < 0 || v > 1) continue;
					c = {s + 0.5 * u, t + 0.5 * v, 0, true, p + pd * u};
					break;
				}
			}
			if (c.meets) {
				double turn = std::acos(std::clamp(a.Forward(c.s).Dot(b.Forward(c.t)), -1.0, 1.0));
				c.f = std::clamp(6.0 / std::max(0.12, std::tan(turn / 2)), 0.8, 26.0);
			}
			a.cut = std::max(a.cut, c.s + c.f + 0.5);
			b.cut = std::max(b.cut, c.t + c.f + 0.5);
		}
		for (Arm &a : arms) {
			a.cut = std::min(std::max(a.cut, 5.0), a.road->length * 0.48);
			(a.from_b ? a.road->cut_b : a.road->cut_a) = a.cut;
		}

		double z = this->nodes[n].z;
		uint32_t base = uint32_t(this->asphalt.vertices.size());
		Vec2 middle = this->nodes[n].p;
		this->asphalt.vertices.push_back({{middle.x, middle.y, z}, 100, 0});
		auto add = [&](Vec2 p) { this->asphalt.vertices.push_back({{p.x, p.y, z}, 100, 0}); };
		for (size_t i = 0; i < count; i++) {
			const Arm &a = arms[i], &b = arms[(i + 1) % count];
			const Corner &c = corners[i];
			add(a.Edge(a.cut, -HALF));
			std::vector<Vec2> edge{a.Edge(a.cut, HALF)};
			double sa = std::min(c.s + c.f, a.cut), sb = std::min(c.t + c.f, b.cut);
			for (double s = a.cut - 1.5; s > sa + 0.3; s -= 1.5) edge.push_back(a.Edge(s, HALF));
			Vec2 p = a.Edge(sa, HALF), q = b.Edge(sb, -HALF);
			if (c.meets) {
				for (int k = 0; k <= 12; k++) { double t = k / 12.0; edge.push_back(p * ((1 - t) * (1 - t)) + c.p * (2 * t * (1 - t)) + q * (t * t)); }
			} else {
				edge.push_back(p);
				edge.push_back(q);
			}
			for (double s = sb + 1.5; s < b.cut - 0.3; s += 1.5) edge.push_back(b.Edge(s, -HALF));
			edge.push_back(b.Edge(b.cut, -HALF));
			std::vector<Vec2> clean;
			for (Vec2 e : edge) if (clean.empty() || (e - clean.back()).Length() > 0.05) clean.push_back(e);
			clean.back() = edge.back();
			for (size_t k = 0; k + 1 < clean.size(); k++) add(clean[k]);
			/* The last point of this corner is the first of the next arm, so it is added there. */

			/* Seen in this direction the pavement is on the right, so go the other way. */
			std::vector<Vec3> inner;
			std::vector<Vec2> left;
			for (size_t k = clean.size(); k-- > 0;) {
				Vec2 d;
				if (k == 0) d = a.Forward(a.cut);
				else if (k + 1 == clean.size()) d = b.Forward(b.cut) * -1;
				else d = clean[k - 1] - clean[k + 1];
				inner.push_back({clean[k].x, clean[k].y, z});
				left.push_back(d.Unit().Left());
			}
			AddPavement(this->pavement, inner, left);
		}
		uint32_t rim = uint32_t(this->asphalt.vertices.size()) - base - 1;
		for (uint32_t k = 0; k < rim; k++) this->asphalt.indices.insert(this->asphalt.indices.end(), {base, base + 1 + k, base + 1 + (k + 1) % rim});
	}

	/* Roads between the crossings. The ends are flat, so they meet the crossings exactly. */
	for (Road &r : this->roads) {
		double za = this->nodes[r.a].z, zb = this->nodes[r.b].z;
		auto height = [&](double s) { return Lerp(za, zb, SmoothStep(r.cut_a + 1, r.length - r.cut_b - 1, s)); };
		r.z.clear();
		for (size_t i = 0; i < r.line.size(); i++) r.z.push_back(height(r.length * i / (r.line.size() - 1)));
		Arm arm{&r, false, 0};
		double from = r.cut_a, to = r.length - r.cut_b;
		int pieces = std::max(1, int(std::ceil((to - from) / 2)));
		std::vector<Vec3> right_side, left_side;
		std::vector<Vec2> right_out, left_out;
		uint32_t base = uint32_t(this->asphalt.vertices.size());
		Arm back{&r, true, 0};
		for (int i = 0; i <= pieces; i++) {
			double s = Lerp(from, to, double(i) / pieces), z = height(s);
			/* At the far end use the same sum as the crossing there, so that the points are the same. */
			Vec2 l = i == pieces && r.cut_b > 0 ? back.Edge(r.cut_b, -HALF) : arm.Edge(s, HALF);
			Vec2 e = i == pieces && r.cut_b > 0 ? back.Edge(r.cut_b, HALF) : arm.Edge(s, -HALF);
			Vec2 m = arm.Point(s), out = arm.Forward(s).Left();
			this->asphalt.vertices.push_back({{e.x, e.y, z}, -HALF, s});
			this->asphalt.vertices.push_back({{m.x, m.y, z}, 0, s});
			this->asphalt.vertices.push_back({{l.x, l.y, z}, HALF, s});
			left_side.push_back({l.x, l.y, z}); left_out.push_back(out);
			right_side.push_back({e.x, e.y, z}); right_out.push_back(out * -1);
			if (i == 0) continue;
			uint32_t n = base + uint32_t(i) * 3, q = n - 3;
			Quad(this->asphalt, q, n, n + 1, q + 1);
			Quad(this->asphalt, q + 1, n + 1, n + 2, q + 2);
		}
		AddPavement(this->pavement, left_side, left_out);
		std::reverse(right_side.begin(), right_side.end());
		std::reverse(right_out.begin(), right_out.end());
		AddPavement(this->pavement, right_side, right_out);
	}
	/* Pavements run with the road on their right, so their triangles turn the other way. */
	for (size_t i = 0; i < this->pavement.indices.size(); i += 3) {
		auto &ix = this->pavement.indices;
		const Vec3 &a = this->pavement.vertices[ix[i]].p, &b = this->pavement.vertices[ix[i + 1]].p, &c = this->pavement.vertices[ix[i + 2]].p;
		if ((b.XY() - a.XY()).Cross(c.XY() - a.XY()) < -1e-9) std::swap(ix[i + 1], ix[i + 2]);
	}
}

std::vector<Corridor> RoadNetwork::Corridors() const
{
	std::vector<Corridor> out;
	for (const Road &r : this->roads) {
		Corridor c{{}, HALF + PAVEMENT + 1.5, 0.3};
		for (size_t i = 0; i < r.line.size(); i++) c.line.push_back({r.line[i].x, r.line[i].y, r.z[i]});
		out.push_back(std::move(c));
	}
	for (size_t i = 0; i < this->nodes.size(); i++) {
		/* The flat part of the roads covers the rest of the crossing. */
		double flat = 1e9;
		for (const Road &r : this->roads) { if (r.a == int(i)) flat = std::min(flat, r.cut_a); if (r.b == int(i)) flat = std::min(flat, r.cut_b); }
		const RoadNode &n = this->nodes[i];
		out.push_back({{{n.p.x, n.p.y, n.z}}, flat, 0.3});
	}
	return out;
}

double RoadNetwork::Distance(Vec2 p) const
{
	double best = 1e18;
	for (const Road &r : this->roads) for (Vec2 q : r.line) best = std::min(best, (p - q).Dot(p - q));
	return std::sqrt(best);
}

/** Smooth a closed line of values. */
static void Relax(std::vector<double> &v, int reach, int times)
{
	int n = int(v.size());
	std::vector<double> next(n);
	for (int k = 0; k < times; k++) {
		double sum = 0;
		for (int i = -reach; i <= reach; i++) sum += v[(i + n) % n];
		for (int i = 0; i < n; i++) {
			next[i] = sum / (2 * reach + 1);
			sum += v[(i + reach + 1) % n] - v[(i - reach + n) % n];
		}
		v.swap(next);
	}
}

void Railway::Build(const std::vector<Vec2> &through, const Terrain &land)
{
	/* A closed line through the points, then made rounder until all bends are wide. */
	int n = int(through.size());
	std::vector<Vec2> raw;
	for (int i = 0; i < n; i++) {
		Vec2 p0 = through[(i + n - 1) % n], p1 = through[i], p2 = through[(i + 1) % n], p3 = through[(i + 2) % n];
		for (int k = 0; k < 200; k++) raw.push_back(Bezier(p1, p1 + (p2 - p0) * (1 / 6.0), p2 - (p3 - p1) * (1 / 6.0), p2, k / 200.0));
	}
	raw.push_back(raw[0]);
	std::vector<Vec2> even = Even(raw, STEP, this->length);
	even.pop_back();
	std::vector<double> xs, ys, zs;
	for (Vec2 p : even) { xs.push_back(p.x); ys.push_back(p.y); }
	Relax(xs, 280, 3);
	Relax(ys, 280, 3);
	raw.clear();
	for (size_t i = 0; i < xs.size(); i++) raw.push_back({xs[i], ys[i]});
	raw.push_back(raw[0]);
	even = Even(raw, STEP, this->length);
	even.pop_back();
	for (Vec2 p : even) zs.push_back(std::max(land.Generated(p.x, p.y), 11.0));
	Relax(zs, 260, 3);

	this->line.clear();
	size_t count = even.size();
	for (size_t i = 0; i < count; i++) this->line.push_back({even[i].x, even[i].y, zs[i]});
	this->line.push_back(this->line[0]);
	double step = this->length / count;
	for (size_t i = 0; i < count; i++) {
		this->steepest = std::max(this->steepest, std::abs(this->line[i + 1].z - this->line[i].z) / step);
		Vec2 a = even[(i + count - 10) % count], b = even[i], c = even[(i + 10) % count];
		double turn = std::abs((b - a).Unit().Cross((c - b).Unit()));
		if (turn > 1e-9) this->tightest = std::min(this->tightest, 10 * step / turn);
	}
}

Vec3 Railway::At(double s) const
{
	s = std::fmod(s, this->length);
	if (s < 0) s += this->length;
	double f = s / this->length * (this->line.size() - 1);
	size_t i = std::min(size_t(f), this->line.size() - 2);
	const Vec3 &a = this->line[i], &b = this->line[i + 1];
	return {Lerp(a.x, b.x, f - i), Lerp(a.y, b.y, f - i), Lerp(a.z, b.z, f - i)};
}

Vec2 Railway::Direction(double s) const { return (this->At(s + 1).XY() - this->At(s - 1).XY()).Unit(); }

void Train::Step(const Railway &track, double seconds)
{
	/* 25 m/s, slower uphill. */
	double slope = (track.At(this->s + 5).z - track.At(this->s - 5).z) / 10;
	double wanted = std::clamp(25 - slope * 500, 9.0, 27.0);
	this->speed += std::clamp(wanted - this->speed, -0.5 * seconds, 0.35 * seconds);
	this->s = std::fmod(this->s + this->speed * seconds, track.length);
}

void Train::Place(const Railway &track, int vehicle, Vec3 &front, Vec3 &back) const
{
	double middle = this->s - vehicle * SPACING;
	front = track.At(middle + BOGIES / 2);
	back = track.At(middle - BOGIES / 2);
}

Region::Region(uint32_t seed, const Parallel &parallel) : land(seed)
{
	this->town = {900, this->land.RiverY(900) + 760};
	this->land.SetTown(this->town, 470);
	auto at = [&](double x, double y) { return this->town + Vec2{x, y}; };
	auto dir = [](double degrees) { double a = degrees * std::numbers::pi / 180; return Vec2{std::cos(a), std::sin(a)}; };

	RoadNetwork &r = this->roads;
	int square = r.AddNode(at(0, 0)), east = r.AddNode(at(210, 30)), north = r.AddNode(at(30, 215)), west = r.AddNode(at(-225, 45)), south = r.AddNode(at(-20, -190));
	int ne = r.AddNode(at(330, 270)), nw = r.AddNode(at(-250, 260)), se = r.AddNode(at(260, -170)), sw = r.AddNode(at(-260, -150)), fork = r.AddNode(at(125, 330));
	r.AddRoad(square, east, dir(-12), dir(200));
	r.AddRoad(square, north, dir(75), dir(-110));
	r.AddRoad(square, west, dir(150), dir(-15));
	r.AddRoad(square, south, dir(-80), dir(100));
	int mid = r.AddNode(at(-120, 178));
	r.AddRoad(square, mid, dir(112), dir(-50));
	r.AddRoad(mid, nw, dir(135), dir(-25));
	r.AddRoad(east, north, dir(110), dir(-10));
	r.AddRoad(north, mid, dir(165), dir(30));
	r.AddRoad(mid, west, dir(215), dir(55));
	r.AddRoad(west, south, dir(-75), dir(170));
	r.AddRoad(south, east, dir(-5), dir(-80));
	r.AddRoad(east, ne, dir(20), dir(-85));
	r.AddRoad(ne, fork, dir(150), dir(-5));
	r.AddRoad(north, fork, dir(70), dir(-115));
	r.AddRoad(fork, nw, dir(165), dir(35));
	r.AddRoad(east, se, dir(-35), dir(75));
	r.AddRoad(se, south, dir(-160), dir(-50));
	r.AddRoad(south, sw, dir(-140), dir(-20));
	r.AddRoad(sw, west, dir(95), dir(-130));
	r.AddRoad(west, nw, dir(130), dir(-95));
	r.Build(this->land);

	double river = this->land.RiverY(900) - 900;
	std::vector<Vec2> loop{{2000, this->land.RiverY(2000) + 420}, {1750, this->town.y + 600}, {800, this->town.y + 780}, {-250, this->town.y + 560}, {-900, this->land.RiverY(-900) + 380},
		{-1150, this->land.RiverY(-1150) - 420}, {-300, std::min(river, this->land.RiverY(-300) - 750)}, {900, river}, {1900, this->land.RiverY(1900) - 620}, {2350, this->land.RiverY(2350) - 200}};
	this->railway.Build(loop, this->land);

	std::vector<Corridor> corridors = r.Corridors();
	corridors.push_back(this->railway.GetCorridor());
	this->land.Shape(corridors, parallel);
}

std::vector<Plant> PlantsIn(const Region &region, int x0, int y0, int size)
{
	std::vector<Plant> out;
	constexpr int STEP = 9;
	/* Whole steps from the corner of the region, so neighbouring squares fit together. */
	auto first = [](int v) { int n = v + REGION_HALF; return (n + STEP - 1) / STEP; };
	for (int j = first(y0); j < first(y0 + size); j++) {
		for (int i = first(x0); i < first(x0 + size); i++) {
			double x = (i + 0.1 + 0.8 * Hash01(i, j, 101)) * STEP - REGION_HALF, y = (j + 0.1 + 0.8 * Hash01(i, j, 102)) * STEP - REGION_HALF;
			double ground = region.land.Generated(x, y);
			if (ground < 1.5) continue;
			Cover c = region.land.CoverAt(x, y, ground);
			double chance = c.forest * 0.9 + 0.012 + 0.05 * c.town;
			if (region.land.RiverDistance(x, y) < 120) chance += 0.10;
			if (Hash01(i, j, 103) > chance || region.land.Kept(int(std::floor(x)), int(std::floor(y))) > 20) continue;
			if ((Vec2{x, y} - region.town).Length() < 560 && region.roads.Distance({x, y}) < 34) continue;
			double z = region.land.Height(x, y);
			if (z < 1.2) continue;
			double pine = SmoothStep(90, 230, z) + 0.12, pick = Hash01(i, j, 104);
			uint8_t kind = pick < pine ? 2 : Hash01(i, j, 105) < 0.18 ? 3 : Hash01(i, j, 106) < 0.55 ? 0 : 1;
			out.push_back({{x, y, z - 0.15}, float(Hash01(i, j, 107) * 2 * std::numbers::pi), float(0.75 + 0.6 * Hash01(i, j, 108)), kind});
		}
	}
	return out;
}

std::vector<House> HousesAlong(const Region &region)
{
	std::vector<House> out;
	const RoadNetwork &net = region.roads;
	for (size_t k = 0; k < net.roads.size(); k++) {
		const Road &r = net.roads[k];
		double spacing = r.length / (r.line.size() - 1);
		for (int side = -1; side <= 1; side += 2) {
			double s = r.cut_a + 9;
			for (int n = 0; s < r.length - r.cut_b - 9; n++) {
				size_t i = std::clamp(size_t(s / spacing), size_t(1), r.line.size() - 2);
				Vec2 forward = (r.line[i + 1] - r.line[i - 1]).Unit(), out_way = forward.Left() * side;
				uint32_t seed = uint32_t(k * 1000 + n * 2 + (side > 0));
				int kind = int(Hash(int(seed), 1, 7) % 4);
				double width = kind == 3 ? 15 : 11, back = RoadNetwork::HALF + RoadNetwork::PAVEMENT + 7.5 + 2.5 * Hash01(int(seed), 2, 7);
				Vec2 p = r.line[i] + out_way * back;
				s += width + 1.5 + 5 * Hash01(int(seed), 3, 7);
				bool free = net.Distance(p) > back - 1.5;
				for (const House &h : out) free &= (h.p.XY() - p).Length() > (kind == 3 || h.kind == 3 ? 17.5 : 14.5);
				if (!free) continue;
				/* Stand on the lowest corner; the walls go on below the ground. */
				out.push_back({{p.x, p.y, r.z[i] + 0.05}, float(std::atan2(-out_way.y, -out_way.x)), 1.0f, uint8_t(kind)});
			}
		}
	}
	return out;
}

} // namespace rv
