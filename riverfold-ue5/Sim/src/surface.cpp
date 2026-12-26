// Riverfold: shapes of roads, crossings and bridges.
#include "rv/surface.h"

namespace rv {

/** One end of a road, seen from its crossing. */
struct Arm {
	const Edge *road;
	bool from_b;
	double angle = 0, cut = 0;
	double Far(double s) const { return this->from_b ? this->road->Length() - s : s; }
	Vec2 Point(double s) const { return this->road->path.At(this->Far(s)); }
	Vec2 Forward(double s) const { Vec2 d = this->road->path.Direction(this->Far(s)); return this->from_b ? d * -1 : d; }
	Vec2 Side(double s, double side) const { return this->Point(s) + this->Forward(s).Left() * side; }
	double Z(double s) const { return this->road->Z(this->Far(s)); }
};

/** Where the left side of an arm meets the right side of the next one, and how far the round corner goes. */
struct Corner { double s = 0, t = 0, f = 0; bool meets = false; Vec2 p; };

static std::vector<Arm> ArmsOf(const Network &net, uint32_t node)
{
	std::vector<Arm> arms;
	for (uint32_t id : net.GetNode(node)->edges) {
		const Edge &e = *net.GetEdge(id);
		if (e.kind == Kind::Road) arms.push_back({&e, e.b == node});
	}
	for (Arm &a : arms) { Vec2 d = a.Point(std::min(8.0, a.road->Length() / 2)) - a.Point(0); a.angle = Atan2(d.y, d.x); }
	std::sort(arms.begin(), arms.end(), [](const Arm &a, const Arm &b) { return a.angle != b.angle ? a.angle < b.angle : a.road->id < b.road->id; });
	return arms;
}

/** Two roads that go on as one need no crossing between them. */
static bool GoesOn(const std::vector<Arm> &arms) { return arms.size() == 2 && arms[0].Forward(0).Dot(arms[1].Forward(0)) < -0.9998; }

static std::vector<Corner> CornersOf(std::vector<Arm> &arms)
{
	constexpr double STEP = 0.5;
	size_t count = arms.size();
	std::vector<Corner> corners(count);
	std::vector<std::vector<Vec2>> left(count), right(count);
	for (size_t i = 0; i < count; i++) {
		double reach = std::min(70.0, arms[i].road->Length() * 0.6);
		for (double s = 0; s <= reach; s += STEP) { left[i].push_back(arms[i].Side(s, ROAD_HALF)); right[i].push_back(arms[i].Side(s, -ROAD_HALF)); }
	}
	for (size_t i = 0; i < count; i++) {
		size_t j = (i + 1) % count;
		Corner &c = corners[i];
		for (size_t a = 0; a + 1 < left[i].size() && !c.meets; a++) {
			Vec2 p = left[i][a], pd = left[i][a + 1] - p;
			for (size_t b = 0; b + 1 < right[j].size(); b++) {
				Vec2 q = right[j][b], off = q - p;
				if (std::abs(off.x) > 1.5 || std::abs(off.y) > 1.5) continue;
				Vec2 qd = right[j][b + 1] - q;
				double det = pd.Cross(qd);
				if (std::abs(det) < 1e-9) continue;
				double u = off.Cross(qd) / det, v = off.Cross(pd) / det;
				if (u < 0 || u > 1 || v < 0 || v > 1) continue;
				c = {(a + u) * STEP, (b + v) * STEP, 0, true, p + pd * u};
				break;
			}
		}
		if (c.meets) {
			double turn = Acos(arms[i].Forward(c.s).Dot(arms[j].Forward(c.t)));
			c.f = std::clamp(6.0 / std::max(0.12, Tan(turn / 2)), 0.8, 26.0);
		}
		arms[i].cut = std::max(arms[i].cut, c.s + c.f + 0.5);
		arms[j].cut = std::max(arms[j].cut, c.t + c.f + 0.5);
	}
	for (Arm &a : arms) a.cut = std::max(a.cut, 5.0);
	return corners;
}

bool UpdateCuts(Network &net, uint32_t node)
{
	if (!net.GetNode(node)) return true;
	std::vector<Arm> arms = ArmsOf(net, node);
	if (arms.size() > 1 && !GoesOn(arms)) CornersOf(arms);
	bool fits = true;
	for (const Arm &a : arms) {
		if ((a.from_b ? a.road->cut_b : a.road->cut_a) == a.cut) continue;
		auto e = std::make_shared<Edge>(*a.road);
		(a.from_b ? e->cut_b : e->cut_a) = a.cut;
		fits &= e->cut_a + e->cut_b + 2 <= e->Length();
		net.Replace(e);
	}
	return fits;
}

static void Quad(Surface &m, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { m.indices.insert(m.indices.end(), {a, b, c, a, c, d}); }

/** A pavement with a kerb. The line runs with the pavement on its left. */
static void AddPavement(Surface &m, const std::vector<Vec3> &inner, const std::vector<Vec2> &left, const std::vector<double> &kerb)
{
	uint32_t base = uint32_t(m.vertices.size()), first = uint32_t(m.indices.size());
	double along = 0;
	for (size_t i = 0; i < inner.size(); i++) {
		if (i > 0) along += (inner[i].XY() - inner[i - 1].XY()).Length();
		Vec3 p = inner[i];
		Vec2 o = p.XY() + left[i] * PAVEMENT;
		double top = p.z + kerb[i];
		m.vertices.push_back({{p.x, p.y, p.z - 0.05}, -0.2, along});
		m.vertices.push_back({{p.x, p.y, top}, 0, along});
		m.vertices.push_back({{o.x, o.y, top}, PAVEMENT, along});
		m.vertices.push_back({{o.x, o.y, p.z - 0.6}, PAVEMENT + 0.7, along});
		if (i == 0) continue;
		uint32_t n = base + uint32_t(i) * 4, q = n - 4;
		for (uint32_t k = 0; k < 3; k++) Quad(m, q + k, n + k, n + k + 1, q + k + 1);
	}
	/* All triangles must turn the same way, seen from above. */
	for (size_t i = first; i < m.indices.size(); i += 3) {
		const Vec3 &a = m.vertices[m.indices[i]].p, &b = m.vertices[m.indices[i + 1]].p, &c = m.vertices[m.indices[i + 2]].p;
		if ((b.XY() - a.XY()).Cross(c.XY() - a.XY()) < -1e-9) std::swap(m.indices[i + 1], m.indices[i + 2]);
	}
}

void AddCrossing(RoadSurface &out, const Network &net, uint32_t node)
{
	const Node *n = net.GetNode(node);
	if (!n) return;
	std::vector<Arm> arms = ArmsOf(net, node);
	size_t count = arms.size();
	if (count < 2 || GoesOn(arms)) return;
	std::vector<Corner> corners = CornersOf(arms);
	Surface &m = out.asphalt;
	uint32_t base = uint32_t(m.vertices.size());
	m.vertices.push_back({n->p, 100, 0});
	auto add = [&](Vec3 p) { m.vertices.push_back({p, 100, 0}); };
	auto side = [](const Arm &a, double s, double half) { Vec2 p = a.Side(s, half); return Vec3{p.x, p.y, a.Z(s)}; };
	for (size_t i = 0; i < count; i++) {
		const Arm &a = arms[i], &b = arms[(i + 1) % count];
		const Corner &c = corners[i];
		add(side(a, a.cut, -ROAD_HALF));
		std::vector<Vec3> edge{side(a, a.cut, ROAD_HALF)};
		double sa = std::min(c.s + c.f, a.cut), sb = std::min(c.t + c.f, b.cut);
		for (double s = a.cut - 1.5; s > sa + 0.3; s -= 1.5) edge.push_back(side(a, s, ROAD_HALF));
		Vec3 p = side(a, sa, ROAD_HALF), q = side(b, sb, -ROAD_HALF);
		if (c.meets) {
			for (int k = 0; k <= 12; k++) { double t = k / 12.0; Vec2 r = p.XY() * ((1 - t) * (1 - t)) + c.p * (2 * t * (1 - t)) + q.XY() * (t * t); edge.push_back({r.x, r.y, Lerp(p.z, q.z, t)}); }
		} else {
			edge.push_back(p);
			edge.push_back(q);
		}
		for (double s = sb + 1.5; s < b.cut - 0.3; s += 1.5) edge.push_back(side(b, s, -ROAD_HALF));
		edge.push_back(side(b, b.cut, -ROAD_HALF));
		std::vector<Vec3> clean;
		for (const Vec3 &e : edge) if (clean.empty() || (e.XY() - clean.back().XY()).Length() > 0.05) clean.push_back(e);
		if (clean.size() < 2) clean.push_back(edge.back()); else clean.back() = edge.back();
		for (size_t k = 0; k + 1 < clean.size(); k++) add(clean[k]);
		/* The last point of this corner is the first of the next arm, so it is added there. */

		/* Seen in this direction the pavement is on the right, so go the other way. */
		std::vector<Vec3> inner;
		std::vector<Vec2> left;
		for (size_t k = clean.size(); k-- > 0;) {
			Vec2 d;
			if (k == 0) d = a.Forward(a.cut);
			else if (k + 1 == clean.size()) d = b.Forward(b.cut) * -1;
			else d = clean[k - 1].XY() - clean[k + 1].XY();
			inner.push_back(clean[k]);
			left.push_back(d.Unit().Left());
		}
		AddPavement(out.pavement, inner, left, std::vector<double>(inner.size(), KERB));
	}
	uint32_t rim = uint32_t(m.vertices.size()) - base - 1;
	for (uint32_t k = 0; k < rim; k++) m.indices.insert(m.indices.end(), {base, base + 1 + k, base + 1 + (k + 1) % rim});
}

/** The body of a bridge below the road, with walls beside the pavements. */
static void AddDeck(Surface &m, const Edge &road, double from, double to)
{
	/* A slice of the bridge, turning from the right wall over the road to the left wall and back below. */
	constexpr double W = ROAD_HALF + PAVEMENT, T = 0.35;
	static const double slice[][2] = {{-W, 0}, {-W, 1.05}, {-W - T, 1.05}, {-W - T, -1.0}, {-W + 1.2, -1.5}, {W - 1.2, -1.5}, {W + T, -1.0}, {W + T, 1.05}, {W, 1.05}, {W, 0}};
	int pieces = std::max(1, int(std::ceil((to - from) / 3)));
	uint32_t base = uint32_t(m.vertices.size());
	constexpr uint32_t N = 9;
	for (int i = 0; i <= pieces; i++) {
		double s = Lerp(from, to, double(i) / pieces);
		Vec3 p = road.At(s);
		Vec2 left = road.path.Direction(s).Left();
		for (uint32_t k = 0; k < N; k++) for (int e = 0; e < 2; e++) {
			const double *q = slice[k + e];
			m.vertices.push_back({{p.x + left.x * q[0], p.y + left.y * q[0], p.z + q[1]}, double(k), s});
		}
		if (i == 0) continue;
		uint32_t n = base + uint32_t(i) * N * 2, o = n - N * 2;
		for (uint32_t k = 0; k < N; k++) Quad(m, o + k * 2 + 1, n + k * 2 + 1, n + k * 2, o + k * 2);
	}
	/* Close both ends. */
	static const double face[][2] = {{-W - T, 0}, {-W - T, -1.0}, {-W + 1.2, -1.5}, {W - 1.2, -1.5}, {W + T, -1.0}, {W + T, 0}};
	for (int e = 0; e < 2; e++) {
		double s = e ? to : from;
		Vec3 p = road.At(s);
		Vec2 left = road.path.Direction(s).Left();
		uint32_t first = uint32_t(m.vertices.size());
		for (const double *q : face) m.vertices.push_back({{p.x + left.x * q[0], p.y + left.y * q[0], p.z + q[1]}, q[0], q[1]});
		for (uint32_t k = 1; k < 5; k++) {
			if (e) m.indices.insert(m.indices.end(), {first, first + k + 1, first + k}); else m.indices.insert(m.indices.end(), {first, first + k, first + k + 1});
		}
	}
}

void AddRoad(RoadSurface &out, const Edge &road)
{
	Arm arm{&road, false}, back{&road, true};
	double from = road.cut_a, to = road.Length() - road.cut_b;
	int pieces = std::max(1, int(std::ceil((to - from) / 2)));
	std::vector<Vec3> right_side, left_side;
	std::vector<Vec2> right_out, left_out;
	std::vector<double> kerb;
	uint32_t base = uint32_t(out.asphalt.vertices.size());
	for (int i = 0; i <= pieces; i++) {
		double s = Lerp(from, to, double(i) / pieces), z = road.Z(s);
		/* At the far end use the same sum as the crossing there, so that the points are the same. */
		Vec2 l = i == pieces ? back.Side(road.cut_b, -ROAD_HALF) : arm.Side(s, ROAD_HALF);
		Vec2 e = i == pieces ? back.Side(road.cut_b, ROAD_HALF) : arm.Side(s, -ROAD_HALF);
		if (i == pieces) z = back.Z(road.cut_b);
		Vec2 m = arm.Point(s), side = arm.Forward(s).Left();
		out.asphalt.vertices.push_back({{e.x, e.y, z}, -ROAD_HALF, s});
		out.asphalt.vertices.push_back({{m.x, m.y, z}, 0, s});
		out.asphalt.vertices.push_back({{l.x, l.y, z}, ROAD_HALF, s});
		left_side.push_back({l.x, l.y, z}); left_out.push_back(side);
		right_side.push_back({e.x, e.y, z}); right_out.push_back(side * -1);
		double high = KERB;
		for (double c : road.crossings) high = std::min(high, Lerp(-0.01, KERB, SmoothStep(4, 8, std::abs(s - c))));
		kerb.push_back(high);
		if (i == 0) continue;
		uint32_t n = base + uint32_t(i) * 3, q = n - 3;
		Quad(out.asphalt, q, n, n + 1, q + 1);
		Quad(out.asphalt, q + 1, n + 1, n + 2, q + 2);
	}
	AddPavement(out.pavement, left_side, left_out, kerb);
	std::reverse(right_side.begin(), right_side.end());
	std::reverse(right_out.begin(), right_out.end());
	std::reverse(kerb.begin(), kerb.end());
	AddPavement(out.pavement, right_side, right_out, kerb);

	for (size_t i = 0; i < road.bridge.size(); i++) {
		if (road.bridge[i] != uint8_t(Bed::Bridge)) continue;
		size_t end = i;
		while (end + 1 < road.bridge.size() && road.bridge[end + 1] == uint8_t(Bed::Bridge)) end++;
		double a = std::max(from, (double(i) - 1) * road.Spacing()), b = std::min(to, (end + 1.0) * road.Spacing());
		if (b > a + 1) AddDeck(out.deck, road, a, b);
		i = end;
	}
}

} // namespace rv
