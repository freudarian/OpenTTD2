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
	const RoadSpec &Spec() const { return SpecOf(this->road->road); }
};

/** Where the left side of an arm meets the right side of the next one, and how far the round corner goes. Taper: the road goes on with another width, and changes to it over a length of s and t. Narrow: a sharp angle, and one of the roads ends before they are apart. */
struct Corner { double s = 0, t = 0, f = 0; bool meets = false, taper = false; Vec2 p; bool narrow = false; };

static bool SameWidth(const Arm &a, const Arm &b) { const RoadSpec &x = a.Spec(), &y = b.Spec(); return x.half == y.half && x.side == y.side && x.kerb == y.kerb; }
/** Metres on each road in which its width changes to that of the other one. 0: not needed, or the bend between them is a real corner. */
static double TaperOf(const Arm &a, const Arm &b, bool alone)
{
	const double on = -a.Forward(0).Dot(b.Forward(0));
	const RoadSpec &x = a.Spec(), &y = b.Spec();
	/* In a wide angle the side of the narrow road only meets that of the wide one behind the crossing, or not at all. */
	if (SameWidth(a, b) || on < std::min(0.8, std::min(x.half, y.half) / std::max(x.half, y.half) - 0.1)) return 0;
	const double more = std::max(std::abs(x.half - y.half), std::abs(x.half + x.side - y.half - y.side));
	/* The inner side of a bend needs more room. With only two roads both sides change together. */
	const double along = x.path || y.path ? 2.5 : 5; // A path may widen quickly: nobody drives there.
	if (!alone && a.Forward(0).Cross(b.Forward(0)) < 0) return 3 + along * more;
	return 3 + along * more + std::max(x.half + x.side, y.half + y.side) * std::sqrt((1 - std::min(on, 1.0)) / (1 + on));
}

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
static bool GoesOn(const std::vector<Arm> &arms) { return arms.size() == 2 && arms[0].Forward(0).Dot(arms[1].Forward(0)) < -0.9998 && SameWidth(arms[0], arms[1]); }

static std::vector<Corner> CornersOf(std::vector<Arm> &arms)
{
	constexpr double STEP = 0.5;
	size_t count = arms.size();
	std::vector<Corner> corners(count);
	std::vector<std::vector<Vec2>> left(count), right(count);
	for (size_t i = 0; i < count; i++) {
		double reach = std::min(70.0, arms[i].road->Length() * 0.6);
		const double half = arms[i].Spec().half;
		for (double s = 0; s <= reach; s += STEP) { left[i].push_back(arms[i].Side(s, half)); right[i].push_back(arms[i].Side(s, -half)); }
	}
	for (size_t i = 0; i < count; i++) {
		size_t j = (i + 1) % count;
		Corner &c = corners[i];
		if (const double taper = TaperOf(arms[i], arms[j], count == 2); taper > 0) {
			c.s = c.t = taper;
			c.taper = true;
			arms[i].cut = std::max(arms[i].cut, taper);
			arms[j].cut = std::max(arms[j].cut, taper);
			continue;
		}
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
				c = {(a + u) * STEP, (b + v) * STEP, 0, true, false, p + pd * u};
				break;
			}
		}
		if (c.meets) {
			double turn = Acos(arms[i].Forward(c.s).Dot(arms[j].Forward(c.t)));
			c.f = std::clamp(6.0 / std::max(0.12, Tan(turn / 2)), 0.8, 26.0);
		} else {
			const Vec2 a = arms[i].Forward(0), b = arms[j].Forward(0);
			c.narrow = a.Dot(b) > 0.3 && a.Cross(b) > 0;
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
	bool fits = true;
	if (arms.size() > 1 && !GoesOn(arms)) for (const Corner &c : CornersOf(arms)) fits &= !c.narrow;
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

/** What lies beside the asphalt at one place: the edge of the asphalt, the way outwards, the height of the kerb and the width. */
struct Beside { Vec3 p; Vec2 out; double kerb, width; };

/** A pavement with a kerb, or a verge. The line runs with it on its left. */
static void AddPavement(Surface &m, const std::vector<Beside> &line)
{
	uint32_t base = uint32_t(m.vertices.size()), first = uint32_t(m.indices.size());
	double along = 0;
	for (size_t i = 0; i < line.size(); i++) {
		const auto &[p, out, kerb, width] = line[i];
		if (i > 0) along += (p.XY() - line[i - 1].p.XY()).Length();
		Vec2 o = p.XY() + out * width;
		double top = p.z + kerb;
		m.vertices.push_back({{p.x, p.y, p.z - 0.05}, -0.2, along});
		m.vertices.push_back({{p.x, p.y, top}, 0, along});
		m.vertices.push_back({{o.x, o.y, top}, width, along});
		m.vertices.push_back({{o.x, o.y, p.z - 0.6}, width + 0.7, along});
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

/** A face with four corners that looks towards `out`. */
static void Face(Surface &m, const Vec3 (&q)[4], Vec3 out)
{
	const uint32_t n = uint32_t(m.vertices.size());
	for (int k = 0; k < 4; k++) m.vertices.push_back({q[k], double(k / 2), double(k % 3 > 0)});
	const Vec3 u{q[2].x - q[0].x, q[2].y - q[0].y, q[2].z - q[0].z}, v{q[3].x - q[1].x, q[3].y - q[1].y, q[3].z - q[1].z};
	const Vec3 normal{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
	if (normal.x * out.x + normal.y * out.y + normal.z * out.z > 0) Quad(m, n, n + 1, n + 2, n + 3); else Quad(m, n + 3, n + 2, n + 1, n);
}

/** The wall of a crossing on a bridge along one pavement, and the deck below that. As AddDeck. */
static void AddWall(Surface &m, const std::vector<Beside> &line)
{
	auto at = [](const Beside &b, double more, double up) { const Vec2 q = b.p.XY() + b.out * (b.width + more); return Vec3{q.x, q.y, b.p.z + up}; };
	constexpr double T = 0.35;
	for (size_t i = 0; i + 1 < line.size(); i++) {
		const Beside &a = line[i], &b = line[i + 1];
		const Vec3 out{a.out.x + b.out.x, a.out.y + b.out.y, 0};
		Face(m, {at(a, 0, 0), at(b, 0, 0), at(b, 0, 1.05), at(a, 0, 1.05)}, {-out.x, -out.y, 0});
		Face(m, {at(a, 0, 1.05), at(b, 0, 1.05), at(b, T, 1.05), at(a, T, 1.05)}, {0, 0, 1});
		Face(m, {at(a, T, 1.05), at(b, T, 1.05), at(b, T, -1), at(a, T, -1)}, out);
		Face(m, {at(a, T, -1), at(b, T, -1), {b.p.x, b.p.y, b.p.z - 1.5}, {a.p.x, a.p.y, a.p.z - 1.5}}, {0, 0, -1});
	}
}

/** Square pillars below a crossing on a bridge, not where a road or track runs there. The arms have their own, which begin behind the crossing. */
static void AddPillars(Surface &m, const Network &net, const Node &n)
{
	constexpr double HALF = 0.9, APART = 14;
	auto free = [&](Vec2 q) {
		for (uint32_t id : net.Near(q.x - 12, q.y - 12, q.x + 12, q.y + 12)) { const Edge &o = *net.GetEdge(id); if (const Hit h = NearestOf(o, q); h.distance < DeckHalf(o.kind, o.road) + 2 && o.Z(h.s) < n.p.z - 2) return false; }
		return true;
	};
	std::vector<Vec2> feet;
	double deep = 0;
	for (uint32_t id : n.edges) deep = std::max(deep, double(SpecOf(net.GetEdge(id)->bridge_kind).highest));
	auto stand = [&](const Edge &e, double from) { // At this distance from the middle, or a little aside.
		const double cut = e.a == n.id ? e.cut_a : e.cut_b;
		for (double shift : {0.0, 3.0, -3.0, 6.0, -6.0, 9.0, -9.0}) {
			const double d = from + shift;
			if (d < 0 || d > cut) continue;
			const double s = e.a == n.id ? d : e.Length() - d;
			const Vec2 q = e.path.At(s), x = e.path.Direction(s) * HALF, y = x.Left();
			if (std::any_of(feet.begin(), feet.end(), [&](Vec2 f) { return (f - q).Length() < APART; }) || !free(q)) continue;
			feet.push_back(q);
			/* Its foot is deep in the ground: this code doesn't know the land. */
			const double top = e.Z(s) - 1.4, low = top - deep - 5;
			const Vec2 c[4] = {q + x + y, q - x + y, q - x - y, q + x - y};
			for (int k = 0; k < 4; k++) { const Vec2 a = c[k], b = c[(k + 1) % 4], out = (a + b) * 0.5 - q; Face(m, {{a.x, a.y, top}, {b.x, b.y, top}, {b.x, b.y, low}, {a.x, a.y, low}}, {out.x, out.y, 0}); }
			return;
		}
	};
	for (uint32_t id : n.edges) if (const Edge &e = *net.GetEdge(id); e.kind == Kind::Road) { if (feet.empty()) stand(e, 0); if (const double cut = e.a == n.id ? e.cut_a : e.cut_b; cut > APART) stand(e, cut); }
}

static void AddTop(RoadSurface &out, const Network &net, uint32_t node, bool high);

void AddCrossing(RoadSurface &out, const Network &net, uint32_t node)
{
	const Node *n = net.GetNode(node);
	bool high = false;
	if (n) for (uint32_t id : n->edges) { const Edge &e = *net.GetEdge(id); high |= e.kind == Kind::Road && e.OnBridge(e.a == node ? 0 : e.Length()); }
	const size_t points = out.asphalt.vertices.size(), corners = out.asphalt.indices.size();
	AddTop(out, net, node, high);
	if (!high) return;
	/* The underside is the asphalt once more, turned around. */
	const uint32_t base = uint32_t(out.deck.vertices.size());
	for (size_t i = points; i < out.asphalt.vertices.size(); i++) { Vertex v = out.asphalt.vertices[i]; v.p.z -= 1.5; v.u = v.p.x; v.v = v.p.y; out.deck.vertices.push_back(v); }
	for (size_t i = corners; i + 2 < out.asphalt.indices.size(); i += 3) for (size_t k : {i, i + 2, i + 1}) out.deck.indices.push_back(base + out.asphalt.indices[k] - uint32_t(points));
	if (n->edges.size() > 2) AddPillars(out.deck, net, *n);
}

static void AddTop(RoadSurface &out, const Network &net, uint32_t node, bool high)
{
	const Node *n = net.GetNode(node);
	if (!n) return;
	std::vector<Arm> arms = ArmsOf(net, node);
	size_t count = arms.size();
	if (count < 2 || GoesOn(arms)) return;
	std::vector<Corner> corners = CornersOf(arms);
	Surface &m = out.asphalt;
	auto side = [](const Arm &a, double s, double half) { Vec2 p = a.Side(s, half); return Vec3{p.x, p.y, a.Z(s)}; };
	/* The edge of the asphalt from each arm to the next one, against the clock. */
	constexpr int ROWS = 16;
	std::vector<std::vector<Vec3>> edges(count);
	for (size_t i = 0; i < count; i++) {
		const Arm &a = arms[i], &b = arms[(i + 1) % count];
		const Corner &c = corners[i];
		const double ha = a.Spec().half, hb = b.Spec().half;
		std::vector<Vec3> edge{side(a, a.cut, ha)};
		double sa = std::min(c.s + c.f, a.cut), sb = std::min(c.t + c.f, b.cut);
		for (double s = a.cut - 1.5; s > sa + 0.3; s -= 1.5) edge.push_back(side(a, s, ha));
		Vec3 p = side(a, sa, ha), q = side(b, sb, -hb);
		if (c.taper) {
			/* On the outer side of a bend it stays outside the middle of the crossing. */
			const bool outer = a.Forward(0).Cross(b.Forward(0)) < 0;
			const double pull = (q.XY() - p.XY()).Length() * 0.4;
			const Vec2 p1 = p.XY() - a.Forward(sa) * (outer ? sa : pull), q1 = q.XY() - b.Forward(sb) * (outer ? sb : pull);
			for (int k = 0; k <= ROWS; k++) {
				const double t = double(k) / ROWS, u = 1 - t;
				const Vec2 r = p.XY() * (u * u * u) + p1 * (3 * u * u * t) + q1 * (3 * u * t * t) + q.XY() * (t * t * t);
				edge.push_back({r.x, r.y, t < 0.5 ? a.Z(sa * (1 - 2 * t)) : b.Z(sb * (2 * t - 1))});
			}
		} else if (c.meets) {
			for (int k = 0; k <= 12; k++) { double t = k / 12.0; Vec2 r = p.XY() * ((1 - t) * (1 - t)) + c.p * (2 * t * (1 - t)) + q.XY() * (t * t); edge.push_back({r.x, r.y, Lerp(p.z, q.z, t)}); }
		} else {
			edge.push_back(p);
			edge.push_back(q);
		}
		for (double s = sb + 1.5; s < b.cut - 0.3; s += 1.5) edge.push_back(side(b, s, -hb));
		edge.push_back(side(b, b.cut, -hb));
		std::vector<Vec3> &clean = edges[i];
		for (const Vec3 &e : edge) if (clean.empty() || (e.XY() - clean.back().XY()).Length() > 0.05) clean.push_back(e);
		if (clean.size() < 2) clean.push_back(edge.back()); else clean.back() = edge.back();

		/* Seen in this direction the pavement is on the right, so go the other way. */
		std::vector<Beside> line;
		const RoadSpec &x = a.Spec(), &y = b.Spec();
		for (size_t k = clean.size(); k-- > 0;) {
			Vec2 d;
			if (k == 0) d = a.Forward(a.cut);
			else if (k + 1 == clean.size()) d = b.Forward(b.cut) * -1;
			else d = clean[k - 1].XY() - clean[k + 1].XY();
			const double t = SmoothStep(0, 1, double(k) / double(clean.size() - 1));
			line.push_back({clean[k], d.Unit().Left(), k + 1 == clean.size() ? y.kerb : Lerp(x.kerb, y.kerb, t), k + 1 == clean.size() ? y.side : Lerp(x.side, y.side, t)});
		}
		AddPavement(x.Paved() || y.Paved() ? out.pavement : out.verge, line);
		if (high) AddWall(out.deck, line);
	}
	uint32_t base = uint32_t(m.vertices.size());
	if (count == 2 && corners[0].taper && corners[1].taper && edges[0].size() == edges[1].size()) {
		/* One road that goes on with another width: rows across, so that it follows the slope. */
		const uint32_t rows = uint32_t(edges[0].size());
		for (uint32_t k = 0; k < rows; k++) {
			const Vec3 right = edges[0][k], left = edges[1][rows - 1 - k];
			m.vertices.push_back({right, 100, 0});
			m.vertices.push_back({left, 100, 0});
			if (k > 0) Quad(m, base + k * 2 - 2, base + k * 2, base + k * 2 + 1, base + k * 2 - 1);
		}
		return;
	}
	m.vertices.push_back({n->p, 100, 0});
	/* The last point of a corner is not the first of the next one: between them lies the end of the road. */
	for (size_t i = 0; i < count; i++) {
		m.vertices.push_back({side(arms[i], arms[i].cut, -arms[i].Spec().half), 100, 0});
		for (size_t k = 0; k + 1 < edges[i].size(); k++) m.vertices.push_back({edges[i][k], 100, 0});
	}
	uint32_t rim = uint32_t(m.vertices.size()) - base - 1;
	/* Where all roads leave to one side the middle can lie outside. Then cut off one corner after the other. */
	const auto at = [&](uint32_t k) { return m.vertices[base + 1 + k].p.XY(); };
	bool inside = true;
	for (uint32_t k = 0; k < rim; k++) inside &= (at(k) - n->p.XY()).Cross(at((k + 1) % rim) - n->p.XY()) > -0.01;
	if (!inside) {
		std::vector<uint32_t> left(rim);
		for (uint32_t k = 0; k < rim; k++) left[k] = k;
		while (left.size() > 2) {
			size_t best = left.size();
			double shape = 0;
			for (size_t k = 0; k < left.size(); k++) {
				const Vec2 p = at(left[(k + left.size() - 1) % left.size()]), q = at(left[k]), r = at(left[(k + 1) % left.size()]);
				const double area = (q - p).Cross(r - q), good = area / ((q - p).Dot(q - p) + (r - q).Dot(r - q) + (p - r).Dot(p - r) + 1e-9);
				if (area <= 0 || good <= shape) continue;
				const bool empty = std::none_of(left.begin(), left.end(), [&](uint32_t o) { const Vec2 v = at(o); return (q - p).Cross(v - p) > 1e-9 && (r - q).Cross(v - q) > 1e-9 && (p - r).Cross(v - r) > 1e-9; });
				if (empty) { best = k; shape = good; }
			}
			if (best == left.size()) break; // It crosses itself. SoundCrossing() finds that below.
			m.indices.insert(m.indices.end(), {base + 1 + left[(best + left.size() - 1) % left.size()], base + 1 + left[best], base + 1 + left[(best + 1) % left.size()]});
			left.erase(left.begin() + long(best));
		}
		if (left.size() <= 2) return;
	}
	for (uint32_t k = 0; k < rim; k++) m.indices.insert(m.indices.end(), {base, base + 1 + k, base + 1 + (k + 1) % rim});
}

/** The body of a bridge below the road, with walls beside the pavements. */
static void AddDeck(Surface &m, const Edge &road, double from, double to)
{
	/* A slice of the bridge, turning from the right wall over the road to the left wall and back below. */
	const double W = RulesOf(road).side, T = 0.35;
	const double slice[][2] = {{-W, 0}, {-W, 1.05}, {-W - T, 1.05}, {-W - T, -1.0}, {-W + 1.2, -1.5}, {W - 1.2, -1.5}, {W + T, -1.0}, {W + T, 1.05}, {W, 1.05}, {W, 0}};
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
	const double face[][2] = {{-W - T, 0}, {-W - T, -1.0}, {-W + 1.2, -1.5}, {W - 1.2, -1.5}, {W + T, -1.0}, {W + T, 0}};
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
	const RoadSpec &spec = SpecOf(road.road);
	const double half = spec.half;
	std::vector<Beside> right_side, left_side;
	uint32_t base = uint32_t(out.asphalt.vertices.size());
	for (int i = 0; i <= pieces; i++) {
		double s = Lerp(from, to, double(i) / pieces), z = road.Z(s);
		/* At the far end use the same sum as the crossing there, so that the points are the same. */
		Vec2 l = i == pieces ? back.Side(road.cut_b, -half) : arm.Side(s, half);
		Vec2 e = i == pieces ? back.Side(road.cut_b, half) : arm.Side(s, -half);
		if (i == pieces) z = back.Z(road.cut_b);
		Vec2 m = arm.Point(s), side = arm.Forward(s).Left();
		out.asphalt.vertices.push_back({{e.x, e.y, z}, -half, s});
		out.asphalt.vertices.push_back({{m.x, m.y, z}, 0, s});
		out.asphalt.vertices.push_back({{l.x, l.y, z}, half, s});
		double high = spec.kerb;
		for (double c : road.crossings) high = std::min(high, Lerp(-0.01, spec.kerb, SmoothStep(4, 8, std::abs(s - c))));
		left_side.push_back({{l.x, l.y, z}, side, high, spec.side});
		right_side.push_back({{e.x, e.y, z}, side * -1, high, spec.side});
		if (i == 0) continue;
		uint32_t n = base + uint32_t(i) * 3, q = n - 3;
		Quad(out.asphalt, q, n, n + 1, q + 1);
		Quad(out.asphalt, q + 1, n + 1, n + 2, q + 2);
	}
	Surface &beside = spec.Paved() ? out.pavement : out.verge;
	AddPavement(beside, left_side);
	std::reverse(right_side.begin(), right_side.end());
	AddPavement(beside, right_side);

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
