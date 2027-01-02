// Riverfold: the network of roads and tracks, and the plan for a new part of it.
#include "own.h"
#include "rv/around.h"
#include "rv/harbour.h"
#include "rv/rails.h"
#include "rv/roadwork.h"
#include "rv/station.h"
#include "rv/streets.h"
#include "rv/surface.h"
#include "rv/train.h"
#include "rv/tuning.h"
#include <array>
#include <cstdio>
#include <set>
#include <tuple>

namespace rv {

const Rules &RulesOf(Kind kind, RoadKind road)
{
	static const Rules track{90, 0.028, 3.2, 0.55, 2.2, 20, 5.0, 6.5, 40, 16000, 280000}; // 160 for a metre: a good railway earns its price back in 2 to 3 years. A bridge costs 17 times as much, so a line that follows the land is cheap.
	static const std::array<Rules, size_t(RoadKind::COUNT)> roads = [] {
		std::array<Rules, size_t(RoadKind::COUNT)> all{};
		for (size_t i = 0; i < all.size(); i++) {
			const RoadSpec &s = SpecOf(RoadKind(i));
			const double side = s.half + s.side;
			/* Slopes change more slowly where people drive fast. A bridge costs as much as it is wide. */
			all[i] = {s.radius, s.grade, side + 1.5, 0.3, side, 16, 3.5, 5.5, s.kmh > 100 ? 40.0 : 12.0, 18000 + s.extra, std::llround(side * 10) * 270000 / 64};
		}
		return all;
	}();
	static const Rules canal{120, 1e9, 14, -0.6, 13, 40, 0, 8, 1, 150000, 4000000};
	return kind == Kind::Canal ? canal : kind == Kind::Track ? track : roads[road < RoadKind::COUNT ? size_t(road) : 0];
}
const Rules &RulesOf(Kind kind) { return RulesOf(kind, RoadKind::Street); }
const Rules &RulesOf(const Edge &edge) { return RulesOf(edge.kind, edge.road); }

/* SpecOf() is in addon.cpp, because add-ons can change these and bring more. */
const BridgeSpec &OwnBridge(BridgeKind kind)
{
	static const BridgeSpec list[int(BridgeKind::COUNT)] = {
		{"The usual kind", 0, 1000, 0, 0, 0, 0, 0, false},
		{"Timber trestle", 0, 600, 120, 12, 50, 8, 0, false},
		{"Stone arches", 0, 1300, 400, 35, 110, 16, 0, true},
		{"Iron girders", 1850, 850, 250, 25, 80, 20, 0, true},
		{"Steel lattice", 1890, 1100, 700, 40, 130, 40, 0, true},
		{"Concrete beams", 1925, 1000, 1000, 45, 140, 25, 0, true},
		{"Steel arch", 1915, 1700, 1200, 60, 160, 120, 1, false},
		{"Hanging bridge", 1935, 2200, 3000, 60, 180, 400, 2, false},
		{"Cable bridge", 1965, 2400, 3000, 60, 250, 250, 2, false},
		{"Tube bridge", 2005, 3500, 3000, 60, 500, 60, 0, false},
	};
	return list[int(kind)];
}

const RoadSpec &SpecOf(RoadKind road)
{
	static const RoadSpec list[int(RoadKind::COUNT)] = {
		{"Town street", 1, 1, 4.0, ROAD_HALF, PAVEMENT, 50, 14, 0.09, 0, true, KERB, false},
		{"Country road", 1, 1, 3.5, 3.6, 1.2, 80, 30, 0.09, -1200, true, 0.02, false}, // Without pavements and lamps.
		{"Avenue", 1880, 2, 3.5, 7.0, 3.0, 60, 25, 0.08, 7200, true, KERB, false},
		{"Highway", 1935, 2, 3.75, 4.75, 1.5, 120, 200, 0.06, 13500, true, 0.02, false}, // With a hard shoulder of 1 m on each side.
		{"Tram track", 1890, 1, 3.4, 3.4, 0.6, 70, 25, 0.08, 2700, false, 0.02, false}, // Two tracks on grass.
		{"Footpath", 1, 1, 1.0, 1.1, 0.3, 5, 4, 0.16, -13800, false, 0.02, true},
		{"Cycle path", 1880, 1, 1.5, 1.6, 0.4, 20, 9, 0.08, -10800, false, 0.02, true}, // Since the first bicycles with two equal wheels.
		{"Narrow lane", 1, 1, 3.0, 3.0, 1.0, 30, 12, 0.10, -4000, true, 0.02, false}, // The side streets of towns in the desert.
	};
	return list[road < RoadKind::COUNT ? int(road) : 0];
}

const RailSpec &OwnRail(Rail rail)
{
	/* The first trains for the last two come in the same year, see models.cpp. */
	static const RailSpec list[int(Rail::COUNT)] = {{"Plain track", 1, 0, 1000, 0, false, Rail::Plain}, {"Electric track", 1895, 9000, 1500, 0, false, Rail::Electric}, {"Monorail", 1984, 52000, 2000, 0, true, Rail::Monorail}, {"Maglev", 2010, 140000, 3000, 0, true, Rail::Maglev}};
	return list[int(rail)];
}

bool Carries(Rail track, Rail needs)
{
	if (track == needs) return true;
	if (track <= Rail::Electric && needs <= Rail::Electric) return track > needs;
	/* A train that is made for the track of an add-on runs nowhere else. */
	const RailSpec &spec = SpecOf(track);
	return !spec.own && needs <= Rail::Electric && spec.like <= Rail::Electric && spec.like >= needs;
}

std::string Unfit(BridgeKind kind, int32_t year, double length, double height, double room)
{
	if (kind == BridgeKind::Auto) return "";
	const BridgeSpec &s = SpecOf(kind);
	const std::string name = s.name;
	if (year < s.from) return name + ": not before " + std::to_string(s.from) + ".";
	if (length > s.longest + 0.5) return name + ": at most " + std::to_string(s.longest) + " m long. This bridge is " + std::to_string(std::llround(length)) + " m.";
	if (height > s.highest + 0.5) return name + ": at most " + std::to_string(s.highest) + " m high. This bridge is " + std::to_string(std::llround(height)) + " m.";
	if (room < 0) return "The arch or the cables of the bridge beside it are in the way. Keep about " + std::to_string(std::max(1ll, std::llround(-room))) + " m more distance.";
	if (s.room > room) return name + ": needs " + std::to_string(std::max(1ll, std::llround(s.room - room))) + " m more room beside it.";
	return "";
}

/** The cheapest bridge that can carry a canal. */
static BridgeKind Aqueduct(int32_t year, double length, double height, double room)
{
	BridgeKind best = BridgeKind::Auto;
	for (int i = 1; i < int(Beyond<BridgeKind>()); i++) {
		const BridgeKind kind = BridgeKind(i);
		if (Known(kind) && SpecOf(kind).water && Unfit(kind, year, length, height, room).empty() && (best == BridgeKind::Auto || SpecOf(kind).price < SpecOf(best).price)) best = kind;
	}
	return best;
}

double TrackSpeed(Rail rail, double curve)
{
	const RailSpec &spec = SpecOf(rail);
	const double most = spec.kmh ? std::min(NO_LIMIT, spec.kmh / 3.6) : NO_LIMIT;
	return std::abs(curve) < 1e-9 ? most : std::min(most, std::sqrt(RideOf(rail).bend / std::abs(curve)));
}

BridgeKind BestBridge(int32_t year, double length, double height, double room, Rail rail)
{
	const RailSpec &track = SpecOf(rail);
	int32_t enough = track.like == Rail::Maglev ? 500 : track.like == Rail::Monorail ? 250 : year < 1960 ? 110 : 140;
	if (track.kmh) enough = std::min(enough, track.kmh);
	BridgeKind best = BridgeKind::Auto;
	for (int i = 1; i < int(Beyond<BridgeKind>()); i++) {
		const BridgeKind kind = BridgeKind(i);
		if (!Known(kind) || !Unfit(kind, year, length, height, room).empty()) continue;
		const BridgeSpec &now = SpecOf(kind), &old = SpecOf(best);
		const int32_t fast = std::min(now.speed, enough), was = std::min(old.speed, enough);
		if (best == BridgeKind::Auto || fast > was || (fast == was && now.price < old.price)) best = kind;
	}
	return best;
}

std::vector<Mouth> MouthsIn(const Network &net, Vec2 low, Vec2 high)
{
	std::vector<Mouth> all;
	for (uint32_t id : net.Near(low.x, low.y, high.x, high.y)) {
		const Edge &e = *net.GetEdge(id);
		for (size_t i = 0; i + 1 < e.bridge.size(); i++) {
			const bool here = e.bridge[i] == uint8_t(Bed::Tunnel), next = e.bridge[i + 1] == uint8_t(Bed::Tunnel);
			if (here == next) continue;
			Mouth m;
			m.edge = id;
			m.s = (double(i) + 0.5) * e.Spacing();
			m.p = e.At(m.s);
			m.in = e.path.Direction(m.s) * (next ? 1 : -1);
			all.push_back(m);
		}
	}
	/* Whoever stands beside one of a group belongs to it. */
	for (size_t i = 0; i < all.size(); i++) all[i].group = int(i);
	for (size_t i = 0; i < all.size(); i++) for (size_t k = i + 1; k < all.size(); k++) {
		const Mouth &a = all[i], &b = all[k];
		if ((a.p.XY() - b.p.XY()).Length() >= MOUTHS_TOGETHER || a.in.Dot(b.in) < 0.95 || std::abs(a.p.z - b.p.z) > 1.5) continue;
		const int from = std::max(a.group, b.group), to = std::min(a.group, b.group);
		for (Mouth &m : all) if (m.group == from) m.group = to;
	}
	std::sort(all.begin(), all.end(), [&](const Mouth &a, const Mouth &b) {
		if (a.group != b.group) return a.group < b.group;
		const Vec2 left = a.in.Left();
		const double x = a.p.XY().Dot(left), y = b.p.XY().Dot(left);
		return x != y ? x > y : a.edge != b.edge ? a.edge < b.edge : a.s < b.s;
	});
	return all;
}

/* ---------------------------------------------------------------- Parts */

const Lock *Edge::LockNear(double s, double room) const
{
	for (const Lock &l : this->locks) if (std::abs(l.s - s) < room) return &l;
	return nullptr;
}

double Edge::Z(double s) const
{
	if (!this->locks.empty()) {
		double level = this->locks.front().a;
		for (const Lock &l : this->locks) if (s >= l.Gate()) level = l.b;
		return level;
	}
	double f = std::clamp(s / this->Spacing(), 0.0, double(this->z.size() - 1));
	size_t i = std::min(size_t(f), this->z.size() - 2);
	return Lerp(this->z[i], this->z[i + 1], f - i);
}

double Edge::Slope(double s) const
{
	size_t i = std::min(size_t(std::max(s, 0.0) / this->Spacing()), this->z.size() - 2);
	return (this->z[i + 1] - this->z[i]) / this->Spacing();
}

Bed Edge::On(double s) const { return Bed(this->bridge[std::min(size_t(std::max(s, 0.0) / this->Spacing() + 0.5), this->bridge.size() - 1)]); }

double Edge::BedSpeed(double s) const { return this->bridge_kind != BridgeKind::Auto && this->OnBridge(s) ? SpecOf(this->bridge_kind).speed / 3.6 : 1e9; }

std::vector<Vec2> Edge::Open() const
{
	std::vector<Vec2> out;
	for (size_t i = 0; i < this->line.size(); i++) if (this->bridge[i] != uint8_t(Bed::Tunnel)) out.push_back(this->line[i]);
	return out;
}

static constexpr int CELL = 256, CELLS = 128;
static int CellOf(double v) { return std::clamp(int(std::floor((v + CELL * CELLS / 2) / CELL)), 0, CELLS - 1); }

void Network::Index(const Edge &edge, bool add)
{
	std::set<int> where;
	for (Vec2 p : edge.line) where.insert(CellOf(p.y) * CELLS + CellOf(p.x));
	if (this->cells.empty()) this->cells.resize(size_t(CELLS) * CELLS);
	for (int cell : where) {
		auto now = this->cells[size_t(cell)] ? std::make_shared<std::vector<uint32_t>>(*this->cells[size_t(cell)]) : std::make_shared<std::vector<uint32_t>>();
		if (add) now->push_back(edge.id); else std::erase(*now, edge.id);
		this->cells.Change(size_t(cell)) = now->empty() ? nullptr : std::move(now);
	}
}

void Network::Link(uint32_t node, uint32_t edge, bool add)
{
	auto now = std::make_shared<Node>(*this->nodes[node]);
	if (add) now->edges.push_back(edge); else std::erase(now->edges, edge);
	if (now->edges.empty()) this->nodes.Change(node) = nullptr; else this->nodes.Change(node) = now;
}

std::vector<uint32_t> Network::Near(double x0, double y0, double x1, double y1) const
{
	std::vector<uint32_t> found;
	if (this->cells.empty()) return found;
	for (int y = CellOf(y0 - 2); y <= CellOf(y1 + 2); y++) {
		for (int x = CellOf(x0 - 2); x <= CellOf(x1 + 2); x++) {
			if (const auto &cell = this->cells[size_t(y * CELLS + x)]) found.insert(found.end(), cell->begin(), cell->end());
		}
	}
	std::sort(found.begin(), found.end());
	found.erase(std::unique(found.begin(), found.end()), found.end());
	return found;
}

/** The nearest place on a row of points. */
static Hit NearestOn(const std::vector<Vec2> &line, double spacing, Vec2 p)
{
	Hit best;
	/* No further away than the nearest of a few points. */
	double square = 1e30, near = 1e30;
	for (size_t i = 0; i < line.size(); i += 16) near = std::min(near, (p - line[i]).Dot(p - line[i]));
	near = std::sqrt(near);
	for (size_t i = 0; i + 1 < line.size(); i++) {
		Vec2 d = line[i + 1] - line[i], to = p - line[i];
		/* From far away the next pieces cannot be as near as that: their points are only so far apart. */
		if (const double more = to.Length() - near; more > spacing * 4) { i += size_t(std::min(more / spacing - 3, 1e9)); continue; }
		double t = Clamp01(to.Dot(d) / d.Dot(d));
		Vec2 off = to - d * t;
		if (off.Dot(off) < square) { square = off.Dot(off); best.s = (i + t) * spacing; }
	}
	best.distance = std::sqrt(square);
	return best;
}

double RoomBeside(const Network &net, double half, const std::vector<Vec3> &line, const std::vector<uint8_t> &beds, uint32_t self)
{
	double room = 100;
	for (size_t i = 0; i < line.size(); i++) {
		if (beds[i] != uint8_t(Bed::Bridge)) continue;
		const Vec2 p = line[i].XY();
		for (uint32_t id : net.Near(p.x - 25, p.y - 25, p.x + 25, p.y + 25)) {
			if (id == self) continue;
			const Edge &e = *net.GetEdge(id);
			const Hit h = NearestOn(e.line, e.Spacing(), p);
			if (h.distance > 25 || std::abs(e.Z(h.s) - line[i].z) > 4) continue;
			/* What goes on from the end of a bridge lies behind its arch, not beside it. */
			if (const Vec2 end = e.At(h.s).XY(); (h.s < 0.1 || h.s > e.Length() - 0.1) && std::min((end - line.front().XY()).Length(), (end - line.back().XY()).Length()) < 0.1) continue;
			room = std::min(room, std::max(0.0, h.distance - half - DeckHalf(e.kind, e.road)) - (e.OnBridge(h.s) ? SpecOf(e.bridge_kind).room : 0));
		}
	}
	return room;
}

bool SharedSide(const Network &net, const Edge &e, double s, bool left)
{
	const Vec3 p = e.At(s);
	const Vec2 q = p.XY() + e.path.Direction(s).Left() * (left ? 1.0 : -1.0) * DeckHalf(e.kind, e.road);
	for (uint32_t id : net.Near(q.x - 12, q.y - 12, q.x + 12, q.y + 12)) {
		const Edge &o = *net.GetEdge(id);
		if (id == e.id || o.kind == Kind::Canal) continue;
		if (const Hit h = NearestOf(o, q); h.distance < DeckHalf(o.kind, o.road) && h.s > 0 && h.s < o.Length() && o.OnBridge(h.s) && std::abs(o.Z(h.s) - p.z) < 1) return true;
	}
	return false;
}

/** The nearest place that is not in a tunnel. */
static Hit NearestOpen(const Edge &e, Vec2 p)
{
	Hit best;
	const std::vector<Vec2> &line = e.line;
	for (size_t i = 0; i + 1 < line.size(); i++) {
		if (e.bridge[i] == uint8_t(Bed::Tunnel) || e.bridge[i + 1] == uint8_t(Bed::Tunnel)) continue;
		Vec2 d = line[i + 1] - line[i], to = p - line[i];
		double t = Clamp01(to.Dot(d) / d.Dot(d)), far = (to - d * t).Length();
		if (far < best.distance) { best.distance = far; best.s = (double(i) + t) * e.Spacing(); }
	}
	return best;
}

Hit NearestOf(const Edge &e, Vec2 p, bool tunnels)
{
	Hit h = NearestOn(e.line, e.Spacing(), p);
	if (!tunnels && e.InTunnel(h.s)) h = NearestOpen(e, p);
	h.edge = e.id;
	return h;
}

bool CloserThan(const Edge &e, Vec2 p, double reach)
{
	/* No point of the line is more than 16 pieces away from one of these. */
	const double far = reach + 17 * e.Spacing();
	for (size_t i = 0; i < e.line.size(); i += 16) if (const Vec2 to = p - e.line[i]; to.Dot(to) < far * far) return NearestOf(e, p, false).distance < reach;
	return false;
}

std::vector<Meet> Network::MeetsOf(uint32_t edge) const
{
	std::vector<Meet> out;
	const Edge *me = this->GetEdge(edge);
	if (!me || me->kind == Kind::Canal) return out;
	/* Boxes of 16 pieces, so that two long lines are compared only where they are close. */
	struct Box { size_t from, to; double x0, y0, x1, y1; };
	auto boxes = [](const Edge &e) {
		std::vector<Box> list;
		for (size_t k = 0; k + 1 < e.line.size(); k += 16) {
			Box b{k, std::min(k + 16, e.line.size() - 1), 1e18, 1e18, -1e18, -1e18};
			for (size_t i = b.from; i <= b.to; i++) { b.x0 = std::min(b.x0, e.line[i].x); b.y0 = std::min(b.y0, e.line[i].y); b.x1 = std::max(b.x1, e.line[i].x); b.y1 = std::max(b.y1, e.line[i].y); }
			list.push_back(b);
		}
		return list;
	};
	const std::vector<Box> mine = boxes(*me);
	double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
	for (const Box &b : mine) { x0 = std::min(x0, b.x0); y0 = std::min(y0, b.y0); x1 = std::max(x1, b.x1); y1 = std::max(y1, b.y1); }
	for (uint32_t id : this->Near(x0, y0, x1, y1)) {
		const Edge &e = *this->GetEdge(id);
		if (id == edge || e.kind == Kind::Canal || (e.kind == Kind::Road && me->kind == Kind::Road)) continue;
		for (const Box &o : boxes(e)) for (const Box &b : mine) {
			if (o.x0 > b.x1 || o.x1 < b.x0 || o.y0 > b.y1 || o.y1 < b.y0) continue;
			for (size_t i = b.from; i < b.to; i++) for (size_t k = o.from; k < o.to; k++) {
				const Vec2 p = me->line[i], d = me->line[i + 1] - p, q = e.line[k], f = e.line[k + 1] - q, off = q - p;
				const double det = d.Cross(f);
				if (std::abs(det) < 1e-9) continue;
				const double u = off.Cross(f) / det, v = off.Cross(d) / det;
				if (u < 0 || u > 1 || v < 0 || v > 1) continue;
				double s = (double(i) + u) * me->Spacing(), other = (double(k) + v) * e.Spacing();
				for (int again = 0; again < 4; again++) {
					const Vec2 gap = e.path.At(other) - me->path.At(s), ds = me->path.Direction(s), dt = e.path.Direction(other);
					const double turn = ds.Cross(dt);
					if (std::abs(turn) < 0.02) break;
					s = std::clamp(s + gap.Cross(dt) / turn, 0.0, me->Length());
					other = std::clamp(other + gap.Cross(ds) / turn, 0.0, e.Length());
				}
				if (std::abs(me->Z(s) - e.Z(other)) > 1) continue; // A bridge or a tunnel.
				/* At a switch they touch in their common node. */
				const uint32_t na = s < 9 ? me->a : s > me->Length() - 9 ? me->b : 0, nb = other < 9 ? e.a : other > e.Length() - 9 ? e.b : 0;
				if (na && na == nb) continue;
				if (std::any_of(out.begin(), out.end(), [&](const Meet &m) { return m.edge == id && std::abs(m.s - s) < 1; })) continue;
				out.push_back({s, id, other});
			}
		}
	}
	std::sort(out.begin(), out.end(), [](const Meet &a, const Meet &b) { return a.s != b.s ? a.s < b.s : a.edge < b.edge; });
	return out;
}

Hit Network::Nearest(Vec2 p, double reach, Kind kind, bool tunnels) const
{
	Hit best;
	for (uint32_t id : this->Near(p.x - reach, p.y - reach, p.x + reach, p.y + reach)) {
		const Edge &e = *this->edges[id];
		if (e.kind != kind) continue;
		Hit h = NearestOn(e.line, e.Spacing(), p);
		if (!tunnels && h.distance <= reach && e.InTunnel(h.s)) h = NearestOpen(e, p);
		if (h.distance <= reach && h.distance < best.distance) best = {id, h.s, h.distance};
	}
	return best;
}

Hit Network::NearestDoor(Vec2 p, double reach) const
{
	Hit best;
	for (uint32_t id : this->Near(p.x - reach, p.y - reach, p.x + reach, p.y + reach)) {
		const Edge &e = *this->edges[id];
		if (e.kind != Kind::Road || !HasDoors(e.road)) continue;
		const Hit h = NearestOn(e.line, e.Spacing(), p);
		if (h.distance <= reach && h.distance < best.distance) best = {id, h.s, h.distance};
	}
	return best;
}

uint32_t Network::AddNode(Vec3 p)
{
	auto n = std::make_shared<Node>();
	n->id = uint32_t(this->nodes.size());
	n->p = p;
	this->nodes.push_back(n);
	return n->id;
}

uint32_t Network::AddEdge(Kind kind, uint32_t a, uint32_t b, const Path &path, const std::vector<double> &z, const std::vector<uint8_t> &bridge, uint8_t owner)
{
	auto e = std::make_shared<Edge>();
	e->owner = owner;
	e->id = uint32_t(this->edges.size());
	e->kind = kind;
	e->a = a; e->b = b;
	e->path = path;
	e->line = path.Points(int(z.size()));
	e->z = z;
	e->bridge = bridge;
	this->edges.push_back(e);
	this->Index(*e, true);
	this->Link(a, e->id, true);
	this->Link(b, e->id, true);
	return e->id;
}

void Network::RemoveEdge(uint32_t id)
{
	EdgePtr e = this->edges[id];
	this->Index(*e, false);
	this->Link(e->a, id, false);
	this->Link(e->b, id, false);
	this->edges.Change(id) = nullptr;
}

void Network::Save(Saver &s) const
{
	s.Short(this->nodes.size());
	s.Short(this->edges.size());
	uint32_t last = 0;
	for (const NodePtr &n : this->nodes) if (n) { s.Short(n->id - last); s(*n); last = n->id; }
	s.Short(0);
	last = 0;
	for (const EdgePtr &e : this->edges) if (e) { s.Short(e->id - last); s(*e); last = e->id; }
	s.Short(0);
}

bool Network::Load(Loader &l)
{
	const uint64_t node_count = l.Short(), edge_count = l.Short();
	if (!l.Good() || node_count == 0 || edge_count == 0 || node_count > 50000000 || edge_count > 50000000 || !l.Take(node_count + edge_count, sizeof(NodePtr))) return false;
	this->nodes.clear(); this->nodes.resize(node_count);
	this->edges.clear(); this->edges.resize(edge_count);
	uint64_t id = 0;
	for (uint64_t step; (step = l.Short()) != 0;) {
		if ((id += step) >= node_count || step >= node_count) return false;
		if (!l.Take(1, sizeof(Node) + 32)) return false;
		auto n = std::make_shared<Node>();
		l(*n);
		n->id = uint32_t(id);
		if (!l.Good() || n->edges.empty()) return false;
		for (uint32_t e : n->edges) if (e >= edge_count) return false;
		this->nodes.Change(id) = n;
	}
	id = 0;
	for (uint64_t step; (step = l.Short()) != 0;) {
		if ((id += step) >= edge_count || step >= edge_count) return false;
		if (!l.Take(1, sizeof(Edge) + 32)) return false;
		auto e = std::make_shared<Edge>();
		l(*e);
		e->id = uint32_t(id);
		if (!l.Good() || !this->GetNode(e->a) || !this->GetNode(e->b) || e->path.arcs.empty() || e->z.size() < 2 || e->z.size() != e->bridge.size() || std::any_of(e->bridge.begin(), e->bridge.end(), [](uint8_t b) { return b >= uint8_t(Bed::COUNT); }) || !(e->path.length > 0 && e->path.length < 1e6)) return false;
		for (const Arc &a : e->path.arcs) if (!std::isfinite(a.start.x + a.start.y + a.dir.x + a.dir.y + a.curve + a.length)) return false;
		for (double z : e->z) if (!std::isfinite(z)) return false;
		if (e->kind >= Kind::COUNT || (e->kind != Kind::Canal && !e->locks.empty())) return false;
		for (const Leaf &k : e->leaves) if (e->kind == Kind::Canal || !std::isfinite(k.s + k.half + k.room) || k.half < 1 || k.half > 1000 || k.s < 0 || k.s > e->Length()) return false;
		for (size_t i = 0; i < e->locks.size(); i++) if (const Lock &k = e->locks[i]; !std::isfinite(k.s + k.a + k.b) || k.s < LOCK_LONG / 2 || k.s > e->Length() - LOCK_LONG / 2 || (i > 0 && (k.s < e->locks[i - 1].s + LOCK_LONG || k.a != e->locks[i - 1].b))) return false;
		if (!l.Take(e->z.size(), sizeof(Vec2))) return false;
		e->line = e->path.Points(int(e->z.size()));
		this->edges.Change(id) = e;
		this->Index(*e, true);
	}
	for (const NodePtr &n : this->nodes) if (n) for (uint32_t e : n->edges) if (!this->edges[e] || (this->edges[e]->a != n->id && this->edges[e]->b != n->id)) return false;
	return l.Good();
}

bool Network::Sound() const
{
	for (const EdgePtr &e : this->edges) {
		if (!e) continue;
		const Node *a = this->GetNode(e->a), *b = this->GetNode(e->b);
		if (!a || !b || e->line.size() != e->z.size()) return false;
		if ((a->p.XY() - e->path.At(0)).Length() > 0.05 || (b->p.XY() - e->path.At(e->Length())).Length() > 0.05) return false;
		if (std::abs(a->p.z - e->z.front()) > 0.05 || std::abs(b->p.z - e->z.back()) > 0.05) return false;
		double sum = 0;
		for (size_t i = 0; i < e->path.arcs.size(); i++) {
			const Arc &arc = e->path.arcs[i];
			sum += arc.length;
			if (!(arc.length > 0) || std::abs(arc.dir.Length() - 1) > 1e-3 || std::abs(arc.curve) > 1) return false;
			if (i) if (const Arc &last = e->path.arcs[i - 1]; (last.At(last.length) - arc.start).Length() > 0.05) return false;
		}
		if (std::abs(sum - e->path.length) > 0.05) return false;
		if (e->kind != Kind::Canal) for (size_t i = 0; i + 1 < e->z.size(); i++) if (std::abs(e->z[i + 1] - e->z[i]) > e->Spacing()) return false; // One in one. A lock is a step.
	}
	return true;
}

static int PointsFor(double length) { return std::max(3, int(std::ceil(length / 2)) + 1); }

void Network::Split(uint32_t id, const std::vector<double> &at, std::vector<uint32_t> &made, std::vector<uint32_t> &parts)
{
	EdgePtr old = this->edges[id];
	for (double s : at) made.push_back(this->AddNode(old->At(s)));
	for (size_t i = 0; i <= at.size(); i++) {
		double from = i == 0 ? 0 : at[i - 1], to = i == at.size() ? old->Length() : at[i];
		std::vector<double> z;
		std::vector<uint8_t> bridge;
		int count = PointsFor(to - from);
		for (int k = 0; k < count; k++) {
			double s = Lerp(from, to, double(k) / (count - 1));
			z.push_back(old->Z(s));
			bridge.push_back(uint8_t(old->On(s)));
		}
		uint32_t part = this->AddEdge(old->kind, i == 0 ? old->a : made[i - 1], i == at.size() ? old->b : made[i], old->path.Part(from, to), z, bridge, old->owner);
		auto e = std::make_shared<Edge>(*this->edges[part]);
		e->rail = old->rail; e->road = old->road; e->one_way = old->one_way; e->tram = old->tram; e->toll = old->toll;
		if (std::find(bridge.begin(), bridge.end(), uint8_t(Bed::Bridge)) != bridge.end()) e->bridge_kind = old->bridge_kind;
		if (i == 0) e->cut_a = old->cut_a;
		if (i == at.size()) e->cut_b = old->cut_b;
		for (double s : old->crossings) if (s >= from && s < to) e->crossings.push_back(s - from);
		for (const Lock &l : old->locks) if (l.s >= from && l.s < to) { e->locks.push_back(l); e->locks.back().s -= from; }
		for (const Leaf &l : old->leaves) if (l.s >= from && l.s < to) { e->leaves.push_back(l); e->leaves.back().s -= from; }
		this->Replace(e);
		parts.push_back(part);
	}
	this->RemoveEdge(id);
}

uint32_t Network::Join(const std::vector<uint32_t> &pieces, const std::vector<bool> &turned, std::map<uint32_t, MovedTo> &joined)
{
	std::vector<EdgePtr> old;
	for (uint32_t id : pieces) old.push_back(this->edges[id]);
	const Edge &first = *old.front();
	BridgeKind kind = BridgeKind::Auto;
	for (const EdgePtr &e : old) {
		if (e->kind != Kind::Track || e->rail != first.rail || e->owner != first.owner) return 0;
		if (e->bridge_kind == BridgeKind::Auto) continue;
		if (kind != BridgeKind::Auto && kind != e->bridge_kind) return 0;
		kind = e->bridge_kind;
	}
	Path path;
	std::vector<double> at;
	for (size_t i = 0; i < old.size(); i++) { at.push_back(path.length); path.Append(turned[i] ? old[i]->path.Reversed() : old[i]->path); }
	const int count = PointsFor(path.length);
	std::vector<double> z;
	std::vector<uint8_t> bridge;
	size_t k = 0;
	for (int i = 0; i < count; i++) {
		const double u = path.length * i / (count - 1);
		while (k + 1 < old.size() && u > at[k + 1]) k++;
		const double s = std::clamp(turned[k] ? old[k]->Length() - (u - at[k]) : u - at[k], 0.0, old[k]->Length());
		z.push_back(old[k]->Z(s));
		bridge.push_back(uint8_t(old[k]->On(s)));
	}
	const uint32_t a = turned.front() ? first.b : first.a, b = turned.back() ? old.back()->a : old.back()->b;
	z.front() = this->nodes[a]->p.z; z.back() = this->nodes[b]->p.z;
	const uint32_t id = this->AddEdge(Kind::Track, a, b, path, z, bridge, first.owner);
	auto e = std::make_shared<Edge>(*this->edges[id]);
	e->rail = first.rail; e->bridge_kind = kind;
	for (size_t i = 0; i < old.size(); i++) {
		const MovedTo j{id, at[i], old[i]->Length(), turned[i]};
		joined[old[i]->id] = j;
		for (double s : old[i]->crossings) e->crossings.push_back(j.Of(s));
		for (Leaf l : old[i]->leaves) { l.s = j.Of(l.s); e->leaves.push_back(l); }
	}
	std::sort(e->crossings.begin(), e->crossings.end());
	std::sort(e->leaves.begin(), e->leaves.end(), [](const Leaf &x, const Leaf &y) { return x.s != y.s ? x.s < y.s : x.id < y.id; });
	this->Replace(e);
	for (const EdgePtr &o : old) this->RemoveEdge(o->id);
	return id;
}

void Network::Append(const Network &other)
{
	const uint32_t more_edges = uint32_t(this->edges.size()) - 1, more_nodes = uint32_t(this->nodes.size()) - 1;
	for (size_t i = 1; i < other.nodes.size(); i++) {
		if (!other.nodes[i]) { this->nodes.push_back(nullptr); continue; }
		auto n = std::make_shared<Node>(*other.nodes[i]);
		n->id += more_nodes;
		for (uint32_t &e : n->edges) e += more_edges;
		this->nodes.push_back(n);
	}
	for (size_t i = 1; i < other.edges.size(); i++) {
		if (!other.edges[i]) { this->edges.push_back(nullptr); continue; }
		auto e = std::make_shared<Edge>(*other.edges[i]);
		e->id += more_edges; e->a += more_nodes; e->b += more_nodes;
		this->edges.push_back(e);
		this->Index(*e, true);
	}
}

std::shared_ptr<Network> Network::Without(const Network &before, const Network &after) const
{
	auto out = std::make_shared<Network>(*this);
	for (size_t i = 1; i < after.nodes.size(); i++) {
		NodePtr old = i < before.nodes.size() ? before.nodes[i] : nullptr;
		if (old == after.nodes[i]) continue;
		if (this->nodes[i] != after.nodes[i]) return nullptr;
		out->nodes.Change(i) = old;
	}
	for (size_t i = 1; i < after.edges.size(); i++) {
		EdgePtr old = i < before.edges.size() ? before.edges[i] : nullptr;
		if (old == after.edges[i]) continue;
		if (this->edges[i] != after.edges[i]) return nullptr;
		if (after.edges[i]) out->Index(*after.edges[i], false);
		out->edges.Change(i) = old;
		if (old) out->Index(*old, true);
	}
	return out;
}

Corridor CorridorOf(const Edge &edge)
{
	Corridor c{{}, edge.bridge, RulesOf(edge).flat, RulesOf(edge).drop};
	for (size_t i = 0; i < edge.line.size(); i++) c.line.push_back({edge.line[i].x, edge.line[i].y, edge.z[i]});
	if (edge.kind != Kind::Canal) return c;
	/* Beside a lock the ground is as high as the upper water, and beyond its lower end it slopes down. In natural water nothing is built. */
	for (size_t i = 0; i < c.line.size(); i++) for (const Lock &l : edge.locks) c.line[i].z = std::max(c.line[i].z, l.High() - std::max(0.0, std::abs(double(i) * edge.Spacing() - l.s) - LOCK_ROOM / 2) / 3);
	for (uint8_t &b : c.bridge) if (b == uint8_t(Bed::Water)) b = uint8_t(Bed::Bridge);
	return c;
}

static bool Folds(const Surface &m)
{
	for (size_t i = 0; i < m.indices.size(); i += 3) {
		Vec2 a = m.vertices[m.indices[i]].p.XY(), b = m.vertices[m.indices[i + 1]].p.XY(), c = m.vertices[m.indices[i + 2]].p.XY();
		if ((b - a).Cross(c - a) < -0.01) return true;
	}
	return false;
}

std::vector<std::pair<uint32_t, bool>> WayAlong(const Network &net, const Hit &from, const Hit &to, Kind kind, double longest, bool straight_on)
{
	struct Reached { double far; uint32_t edge; bool forward; int before; };
	std::vector<Reached> all;
	std::set<std::tuple<double, uint32_t, bool, int>> open;
	std::set<std::pair<uint32_t, bool>> seen;
	if (!net.GetEdge(from.edge) || !net.GetEdge(to.edge)) return {}; // Nothing was near enough, such as after a road was taken away.
	for (bool forward : {true, false}) open.insert({0.0, from.edge, forward, -1});
	int last = -1;
	while (!open.empty() && last < 0) {
		auto [far, id, forward, before] = *open.begin();
		open.erase(open.begin());
		const Edge &e = *net.GetEdge(id);
		const bool first = before < 0;
		if (id == to.edge && (!first || (to.s > from.s) == forward)) { all.push_back({far, id, forward, before}); last = int(all.size()) - 1; break; }
		if (!first && !seen.insert({id, forward}).second) continue;
		all.push_back({far, id, forward, before});
		const int here = int(all.size()) - 1;
		const double next = far + (first ? (forward ? e.Length() - from.s : from.s) : e.Length());
		if (next > longest) continue;
		const uint32_t node = forward ? e.b : e.a;
		const Vec2 way = e.Away(node) * -1;
		for (uint32_t other : net.GetNode(node)->edges) {
			const Edge &o = *net.GetEdge(other);
			if (other != id && o.kind == kind && (!straight_on || o.Away(node).Dot(way) > 0.98)) open.insert({next, other, o.a == node, here});
		}
	}
	std::vector<std::pair<uint32_t, bool>> out;
	for (int i = last; i >= 0; i = all[size_t(i)].before) out.push_back({all[size_t(i)].edge, all[size_t(i)].forward});
	std::reverse(out.begin(), out.end());
	return out;
}

bool SoundCrossing(const Network &net, uint32_t node)
{
	RoadSurface shape;
	AddCrossing(shape, net, node);
	return !Folds(shape.asphalt) && !Folds(shape.pavement) && !Folds(shape.verge);
}

bool OnGround(const Edge &e, double from, double to)
{
	for (size_t i = 0; i < e.bridge.size(); i++) if (double s = double(i) * e.Spacing(); e.bridge[i] && s > from - 1 && s < to + 1) return false;
	return true;
}

bool OneBed(const Network &net, uint32_t node)
{
	int on = 0, off = 0;
	for (uint32_t id : net.GetNode(node)->edges) {
		const Edge &e = *net.GetEdge(id);
		const bool last = e.b == node;
		const double cut = last ? e.cut_b : e.cut_a;
		if (cut <= 0) continue;
		for (size_t i = 0; i < e.bridge.size(); i++) if (const double s = last ? e.Length() - double(i) * e.Spacing() : double(i) * e.Spacing(); s < cut + 1) { if (e.bridge[i] == uint8_t(Bed::Tunnel)) return false; (e.bridge[i] ? on : off)++; }
	}
	return !on || !off;
}

/* ---------------------------------------------------------------- Planning */

Snap FindSnap(const Network &net, Kind kind, Vec2 p)
{
	bool road = kind != Kind::Track; // Or a canal: both are wide.
	/* Below the ground only the end of a tunnel that somebody began can be meant. */
	Hit h = net.Nearest(p, kind == Kind::Canal ? 16 : road ? 11 : 5, kind, true);
	if (road && h.edge && h.distance > std::max(9.0, RulesOf(*net.GetEdge(h.edge)).side)) h = {};
	if (h.edge && net.GetEdge(h.edge)->InTunnel(h.s)) {
		const Edge &e = *net.GetEdge(h.edge);
		for (uint32_t end : {e.a, e.b}) if (net.GetNode(end)->edges.size() == 1 && (net.GetNode(end)->p.XY() - p).Length() < (road ? 9 : 5)) return {Snap::AtNode, end, 0, net.GetNode(end)->p};
		h = net.Nearest(p, road ? 9 : 5, kind);
	}
	if (h.edge == 0) return {};
	const Edge &e = *net.GetEdge(h.edge);
	double ends = std::min(kind == Kind::Canal ? 40.0 : road ? 18.0 : 21.0, e.Length() * 0.5);
	uint32_t node = h.s < ends ? e.a : h.s > e.Length() - ends ? e.b : 0;
	if (node) return {Snap::AtNode, node, 0, net.GetNode(node)->p};
	return {Snap::OnEdge, h.edge, h.s, e.At(h.s)};
}

std::vector<Vec2> WaysOn(const Network &net, Kind kind, const Snap &snap)
{
	std::vector<Vec2> out;
	if (snap.type == Snap::AtNode) {
		const Node &n = *net.GetNode(snap.id);
		if (kind != Kind::Track && n.edges.size() != 1) return out;
		for (uint32_t id : n.edges) out.push_back(net.GetEdge(id)->Away(n.id) * -1);
	} else if (snap.type == Snap::OnEdge && kind == Kind::Track) {
		Vec2 d = net.GetEdge(snap.id)->path.Direction(snap.s);
		out.push_back(d);
		out.push_back(d * -1);
	}
	return out;
}

bool SlopeAt(const Network &net, const Snap &snap, Vec2 way, double &slope)
{
	double best = 0.95;
	bool found = false;
	auto look = [&](const Edge &e, double s) {
		double along = e.path.Direction(s).Dot(way);
		if (std::abs(along) <= best) return;
		best = std::abs(along); found = true;
		slope = e.Slope(std::min(s, e.Length() - 0.01)) * (along > 0 ? 1 : -1);
	};
	if (snap.type == Snap::OnEdge) look(*net.GetEdge(snap.id), snap.s);
	if (snap.type == Snap::AtNode) for (uint32_t id : net.GetNode(snap.id)->edges) { const Edge &e = *net.GetEdge(id); look(e, e.a == snap.id ? 0 : e.Length()); }
	return found;
}

static const Vec2 *BestWay(const std::vector<Vec2> &ways, Vec2 to)
{
	const Vec2 *best = nullptr;
	for (const Vec2 &w : ways) if (!best || w.Dot(to) > best->Dot(to)) best = &w;
	return best;
}

namespace {

struct Planner {
	const Terrain &land;
	const Network &net;
	const std::vector<House> &houses;
	Plan plan;
	Rules rules; ///< With the stricter limits of the player.
	const Surroundings *around;
	double spacing = 1;
	std::vector<uint8_t> wet;    ///< For each point: water, so this must be a bridge.
	std::vector<double> lowest;  ///< For each point: the lowest height above the water.
	Forecourt court_a, court_b;  ///< Of the station that a road is drawn to.

	struct Cross { double s; uint32_t edge; double other; Vec2 p; bool level; double above = 0; }; ///< Above: how high it wanted to pass over this, and had to come down to it.
	std::vector<Cross> crosses;
	std::vector<uint32_t> along; ///< The tracks beside which this one is drawn, in order.

	Planner(const Terrain &land, const Network &net, const std::vector<House> &houses, const Draft &draft, const Surroundings *around) : land(land), net(net), houses(houses), rules(RulesOf(draft.kind, draft.road)), around(around)
	{
		this->plan.draft = draft;
		Draft &d = this->plan.draft;
		d.one_way = d.one_way > 0 ? 1 : d.one_way < 0 ? -1 : 0;
		if (d.road == RoadKind::Tramway) { d.tram = true; d.one_way = 0; }
		if (SpecOf(d.road).path) d.one_way = 0;
		if (d.beside == Draft::Beside::No && !d.slip) {
			this->rules.radius = std::max(this->rules.radius, double(std::clamp(d.own_radius, 0, OWN_RADIUS_MOST)));
			if (d.own_grade > 0 && d.kind != Kind::Canal) this->rules.grade = std::min(this->rules.grade, std::max(d.own_grade, OWN_GRADE_LEAST) / 1000.0);
		}
		/* Far too high is refused anyway, and the sums stay small. */
		for (int32_t *up : {&this->plan.draft.a_up, &this->plan.draft.b_up}) *up = std::clamp(*up, -300000, 300000);
	}

	bool Road() const { return this->plan.draft.kind == Kind::Road; }
	bool Canal() const { return this->plan.draft.kind == Kind::Canal; }
	int Last() const { return int(this->plan.line.size()) - 1; }

	template <class... T> void Fail(Vec3 where, const char *format, T... values)
	{
		if (!this->plan.problem.empty()) return;
		char text[256];
		if constexpr (sizeof...(values) == 0) std::snprintf(text, sizeof text, "%s", format); else std::snprintf(text, sizeof text, format, values...);
		this->plan.problem = text;
		this->plan.where = where;
	}
	/** Paints a stretch red. */
	void Wrong(double from, double to)
	{
		for (int i = 0; i <= this->Last(); i++) if (i * this->spacing >= from && i * this->spacing <= to) this->plan.state[i] = 2;
	}

	/** A path at the same distance from tracks that exist. */
	bool FindBeside()
	{
		const Draft &d = this->plan.draft;
		const double apart = d.apart / 1000.0;
		const Vec2 a{d.ax / 1000.0, d.ay / 1000.0}, b{d.bx / 1000.0, d.by / 1000.0};
		const Kind kind = d.kind;
		const Kind lead = !d.other ? kind : kind == Kind::Road ? Kind::Track : Kind::Road; // Of what it follows.
		const char *what = lead == Kind::Road ? "road" : "track", *own = this->Road() ? "road" : "track";
		if (this->Canal()) { this->Fail({a.x, a.y, 0}, "Draw a canal by itself, not along another one."); return false; }
		if (this->Road() && d.beside == Draft::Beside::Loop) { this->Fail({a.x, a.y, 0}, "Only tracks can have a loop."); return false; }
		if (d.other && d.beside == Draft::Beside::Loop) { this->Fail({a.x, a.y, 0}, "A loop leaves a track and joins it again."); return false; }
		Hit from = this->net.Nearest(a, 14, lead, true), to = this->net.Nearest(b, 14, lead, true);
		/* Where the first half of a highway ends on another road, that road is as near. */
		if (this->Road() && !d.other && d.road == RoadKind::Highway) for (Hit *h : {&from, &to}) {
			const Vec2 p = h == &from ? a : b;
			Hit best;
			for (uint32_t id : this->net.Near(p.x - 14, p.y - 14, p.x + 14, p.y + 14)) if (const Edge &e = *this->net.GetEdge(id); e.kind == kind && e.road == RoadKind::Highway) if (const Hit x = NearestOf(e, p); x.distance < 14 && x.distance < best.distance) best = {id, x.s, x.distance};
			if (best.edge) *h = best;
		}
		if (from.edge == 0 || to.edge == 0) { const Vec2 at = from.edge ? b : a; this->Fail({at.x, at.y, 0}, "There is no %s here to follow.", what); return false; }
		const double least_apart = this->Road() || d.other ? this->rules.side + std::max(RulesOf(*this->net.GetEdge(from.edge)).side, RulesOf(*this->net.GetEdge(to.edge)).side) + 0.9 : 4.5;
		if (std::abs(apart) < least_apart || std::abs(apart) > 60) { this->Fail({a.x, a.y, 0}, "%s beside each other must be %.1f to 60 m apart.", d.other ? "A road and a track" : this->Road() ? "Roads" : "Tracks", least_apart); return false; }
		const bool loop = d.beside == Draft::Beside::Loop;
		if (loop) for (Hit *h : {&from, &to}) {
			Snap snap = FindSnap(this->net, Kind::Track, this->net.GetEdge(h->edge)->path.At(h->s));
			const Edge &e = *this->net.GetEdge(h->edge);
			if (snap.type == Snap::AtNode) { if (snap.id != e.a && snap.id != e.b) { this->Fail(snap.p, "Begin and end the loop a little further on."); return false; } h->s = snap.id == e.a ? 0 : e.Length(); }
			(h == &from ? this->plan.a : this->plan.b) = snap;
		}
		const std::vector<std::pair<uint32_t, bool>> steps = WayAlong(this->net, from, to, lead, 3200, true);
		if (steps.empty()) { this->Fail({b.x, b.y, 0}, "No %s goes from the first place to this one.", what); return false; }
		Path middle;
		for (size_t i = 0; i < steps.size(); i++) {
			const Edge &e = *this->net.GetEdge(steps[i].first);
			const bool forward = steps[i].second;
			const double start = i == 0 ? from.s : forward ? 0 : e.Length(), end = i + 1 == steps.size() ? to.s : forward ? e.Length() : 0;
			const Path part = e.path.Part(std::min(start, end), std::max(start, end));
			middle.Append(forward ? part : part.Reversed());
			this->along.push_back(e.id);
		}
		const double least = loop ? 160 : this->rules.shortest;
		if (middle.length < least) { this->Fail({b.x, b.y, 0}, "Too short. Make it at least %.0f m long.", least); return false; }
		if (middle.length > 3200) { this->Fail({b.x, b.y, 0}, "Too long for one part. Build at most 3 km at once."); return false; }
		Path &path = this->plan.path;
		auto beside = [&](double s0, double s1) { return middle.Part(s0, s1).Beside(apart); };
		if (loop) {
			const double out = std::max(45.0, std::sqrt(4 * std::abs(apart) * 160));
			if (middle.length < 2 * out + this->rules.shortest) { this->Fail({b.x, b.y, 0}, "Too short. Make it at least %.0f m long.", 2 * out + this->rules.shortest); return false; }
			const Path mid = beside(out, middle.length - out);
			if (!mid.arcs.empty()) {
				path = Path::Join(middle.At(0), middle.Direction(0), mid.At(0), mid.Direction(0));
				path.Append(mid);
				path.Append(Path::Join(mid.At(mid.length), mid.Direction(mid.length), middle.At(middle.length), middle.Direction(middle.length)));
			}
		} else {
			path = beside(0, middle.length);
			/* It goes on from the end of a track that lies there already. */
			if (!path.arcs.empty()) for (bool end : {false, true}) {
				const Vec2 p = path.At(end ? path.length : 0);
				Snap best;
				/* Where a platform lies in the way, the track on the other side of the platform is meant. */
				const Hit &beside_it = end ? to : from;
				double reach = this->around && this->around->OnStation({p.x, p.y, this->net.GetEdge(beside_it.edge)->Z(beside_it.s)}, 1.5) ? 8 : 1.5;
				for (uint32_t id : this->net.Near(p.x - reach, p.y - reach, p.x + reach, p.y + reach)) for (uint32_t node : {this->net.GetEdge(id)->a, this->net.GetEdge(id)->b}) {
					const Node &n = *this->net.GetNode(node);
					if (const double off = (n.p.XY() - p).Length(); this->net.GetEdge(id)->kind == kind && n.edges.size() == 1 && off < reach) { best = {Snap::AtNode, node, 0, n.p}; reach = off; }
				}
				if (best.type == Snap::None) { if (d.road == RoadKind::Highway && this->Road()) this->EndOnRoad(path, end); continue; }
				const Vec2 on = this->net.GetEdge(this->net.GetNode(best.id)->edges[0])->Away(best.id) * -1;
				const double bend = std::min(std::max(60.0, std::sqrt(4 * reach * 160)), path.length / 2);
				if (!end && on.Dot(path.Direction(0)) > 0.95) {
					Path now = Path::Join(best.p.XY(), on, path.At(bend), path.Direction(bend));
					now.Append(path.Part(bend, path.length));
					path = now; this->plan.a = best;
				} else if (end && on.Dot(path.Direction(path.length)) < -0.95) {
					Path now = path.Part(0, path.length - bend);
					now.Append(Path::Join(path.At(path.length - bend), path.Direction(path.length - bend), best.p.XY(), on * -1));
					path = now; this->plan.b = best;
				}
			}
		}
		if (path.arcs.empty()) { this->Fail({a.x, a.y, 0}, "The bend is too tight for a %s on its inner side.", own); return false; }
		return true;
	}

	/** The second half of a highway ends on the same road or roundabout as the first one, a little further along it: two crossings need more room than the two halves have between them. */
	void EndOnRoad(Path &path, bool end)
	{
		const Edge &first = *this->net.GetEdge(end ? this->along.back() : this->along.front());
		const Vec2 p = path.At(end ? path.length : 0);
		const Node &a = *this->net.GetNode(first.a), &b = *this->net.GetNode(first.b), &n = (a.p.XY() - p).Length() < (b.p.XY() - p).Length() ? a : b;
		double best = 1e9;
		Snap snap;
		for (uint32_t id : n.edges) {
			const Edge &e = *this->net.GetEdge(id);
			if (e.road == RoadKind::Highway || !SpecOf(e.road).cars || e.Length() < 60) continue;
			/* At an angle both crossings are longer. */
			const double sine = e.Away(n.id).Cross(path.Direction(end ? path.length : 0)), from = 28 / std::max(0.5, sine * sine);
			const Vec2 q = e.path.At(e.a == n.id ? from : e.Length() - from);
			if (const double off = (q - p).Length(); off < best) { best = off; snap = FindSnap(this->net, Kind::Road, q); }
		}
		if (best > 30 || snap.type != Snap::OnEdge) return; // Or the road lies almost along the highway.
		const double bend = std::max(60.0, std::sqrt(4 * (snap.p.XY() - p).Length() * this->rules.radius * 1.1));
		if (path.length < bend + this->rules.shortest) return;
		const double s = end ? path.length - bend : bend;
		const Vec2 way = path.Direction(end ? path.length : 0);
		if (end) { Path now = path.Part(0, s); now.Append(Path::Join(path.At(s), path.Direction(s), snap.p.XY(), way)); path = now; this->plan.b = snap; }
		else { Path now = Path::Join(snap.p.XY(), way, path.At(s), path.Direction(s)); now.Append(path.Part(s, path.length)); path = now; this->plan.a = snap; }
	}

	/** The nearest place of the tracks that this one follows. */
	Hit Beside(Vec2 p) const
	{
		Hit best;
		for (uint32_t id : this->along) { const Edge &e = *this->net.GetEdge(id); Hit h = NearestOn(e.line, e.Spacing(), p); if (h.distance < best.distance) best = {id, h.s, h.distance}; }
		return best;
	}

	bool FindPath()
	{
		Draft &d = this->plan.draft;
		if (d.beside != Draft::Beside::No) { if (d.road == RoadKind::Highway && !d.one_way) d.one_way = 1; return this->FindBeside(); }
		Vec2 a{d.ax / 1000.0, d.ay / 1000.0}, b{d.bx / 1000.0, d.by / 1000.0};
		Vec2 edge = this->land.Reach() - Vec2{45, 45};
		if (std::max(std::abs(a.x), std::abs(b.x)) > edge.x || std::max(std::abs(a.y), std::abs(b.y)) > edge.y) { this->Fail({a.x, a.y, 0}, "This is too close to the edge of the map."); return false; }
		this->plan.a = FindSnap(this->net, d.kind, a);
		this->plan.b = FindSnap(this->net, d.kind, b);
		if (this->plan.a.type) a = this->plan.a.p.XY();
		/* A track that goes straight on, with room beside the one that is there, does not join that one. */
		if (d.kind == Kind::Track && this->plan.b.type) for (const Vec2 &w : WaysOn(this->net, d.kind, this->plan.a)) {
			const double ahead = w.Dot(b - a);
			if (ahead > 0 && std::abs(w.Cross(b - a)) < std::min(1.5, 0.026 * ahead) && std::abs(w.Cross(this->plan.b.p.XY() - a)) > 4.3) { this->plan.b = {}; break; }
		}
		if (this->plan.b.type) b = this->plan.b.p.XY();
		if (this->Road() && this->around && this->around->layout) {
			if (!this->plan.a.type) if (this->court_a = ForecourtAt(*this->around->layout, this->around->company, a, this->rules.side); this->court_a.found) a = this->court_a.p;
			if (!this->plan.b.type) if (this->court_b = ForecourtAt(*this->around->layout, this->around->company, b, this->rules.side); this->court_b.found) b = this->court_b.p;
		}
		if (this->Road() && d.road == RoadKind::Highway && !d.one_way) for (const Snap *snap : {&this->plan.a, &this->plan.b}) {
			if (snap->type != Snap::AtNode || d.one_way) continue;
			const std::vector<uint32_t> &there = this->net.GetNode(snap->id)->edges;
			const Edge &e = *this->net.GetEdge(there[0]);
			if (there.size() > 1 || e.road != RoadKind::Highway || !e.one_way) continue;
			const bool arrives = (e.b == snap->id) == (e.one_way > 0);
			d.one_way = arrives == (snap == &this->plan.a) ? 1 : -1;
		}
		if (d.road == RoadKind::Highway && !d.one_way) d.one_way = 1;
		Vec2 way = b - a;
		double distance = way.Length();
		if (distance < this->rules.shortest) { this->Fail({b.x, b.y, 0}, "Too short. Make it at least %.0f m long.", this->rules.shortest); if (distance < 1) return false; }

		std::vector<Vec2> from = WaysOn(this->net, d.kind, this->plan.a), to = WaysOn(this->net, d.kind, this->plan.b);
		if (d.straight && this->Road()) { from.clear(); to.clear(); }
		if (this->court_a.found) from = {this->court_a.out};
		if (this->court_b.found) to = {this->court_b.out};
		if (from.empty() && d.has_dir) {
			Vec2 pull = Vec2{d.dx / 1000.0, d.dy / 1000.0} - a;
			if (pull.Length() > 1) from.push_back(pull.Unit());
		}
		for (Vec2 &w : to) w = w * -1; // Arriving goes against the way on.
		if (to.empty() && d.has_end) {
			Vec2 on = Vec2{d.ex / 1000.0, d.ey / 1000.0} - b;
			if (on.Length() > 1) to.push_back(on.Unit());
		}
		const Vec2 *start = BestWay(from, way), *end = BestWay(to, way);
		if (start && !end) {
			double ahead = way.Dot(*start);
			/* A line that is almost straight becomes quite straight. */
			if (!this->plan.b.type && !d.exact && ahead > 0 && std::abs(start->Cross(way)) < 0.026 * distance) b = a + *start * ahead;
			this->plan.path = Path::Bend(a, *start, b);
		} else if (start) {
			this->plan.path = Path::Join(a, *start, b, *end);
		} else if (end) {
			this->plan.path = Path::Bend(b, *end * -1, a).Reversed();
		} else {
			this->plan.path = Path::Straight(a, b);
		}
		/* Where that is too tight, bends as tight as allowed with a straight part between them may still fit. */
		if (start && end && (this->plan.path.arcs.empty() || !(this->plan.path.SmallestRadius() >= this->rules.radius))) {
			Path round = Path::Round(a, *start, b, *end, this->rules.radius);
			if (!round.arcs.empty() && round.Turn() <= 4.4) this->plan.path = round;
		}
		/* Written so that it also refuses a length that is not a number, from a bend straight back. */
		if (this->plan.path.arcs.empty() || !(this->plan.path.Turn() <= 4.4) || !(this->plan.path.length <= 6000)) { this->Fail({b.x, b.y, 0}, "This bend turns too far. Draw it in two parts."); return false; }
		return true;
	}

	void FindCrosses()
	{
		const std::vector<Vec3> &line = this->plan.line;
		double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
		for (const Vec3 &p : line) { x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y); }
		for (uint32_t id : this->net.Near(x0 - 20, y0 - 20, x1 + 20, y1 + 20)) {
			const Edge &e = *this->net.GetEdge(id);
			for (int i = 0; i < this->Last(); i++) {
				Vec2 p = line[i].XY(), d = line[i + 1].XY() - p;
				for (size_t k = 0; k + 1 < e.line.size(); k++) {
					Vec2 q = e.line[k], f = e.line[k + 1] - q, off = q - p;
					if (const double far = std::max(std::abs(off.x), std::abs(off.y)); far > 6) { k += size_t(std::max(0.0, (far - 7) / e.Spacing())); continue; } // No point sooner can be near.
					double det = d.Cross(f);
					if (std::abs(det) < 1e-9) continue;
					double u = off.Cross(f) / det, v = off.Cross(d) / det;
					if (u < 0 || u >= 1 || v < 0 || v >= 1) continue;
					double s = (i + u) * this->spacing, other = (k + v) * e.Spacing();
					/* From the rows of points to the exact curves. */
					for (int again = 0; again < 4; again++) {
						Vec2 gap = e.path.At(other) - this->plan.path.At(s), ds = this->plan.path.Direction(s), dt = e.path.Direction(other);
						double turn = ds.Cross(dt);
						if (std::abs(turn) < 0.02) break;
						s = std::clamp(s + gap.Cross(dt) / turn, 0.0, this->plan.length);
						other = std::clamp(other + gap.Cross(ds) / turn, 0.0, e.Length());
					}
					if (this->Joined(e, s, other, 4)) continue;
					this->crosses.push_back({s, id, other, this->plan.path.At(s), false});
				}
			}
		}
		std::sort(this->crosses.begin(), this->crosses.end(), [](const Cross &a, const Cross &b) { return a.s != b.s ? a.s < b.s : a.edge < b.edge; });
	}

	/** Whether this is the property of another company. Towns follow their own rules. */
	bool Foreign(const Edge &e) const { return this->around && this->around->company && e.owner && e.owner != this->around->company; }

	/** Whether a place on the new line is close to where it joins an edge. */
	bool Joined(const Edge &e, double s, double other, double reach) const
	{
		auto at = [&](const Snap &snap, double from_end) {
			if (from_end > reach) return false;
			const double most = reach * 1.2 + 4;
			auto leads = [&](uint32_t node, double before) { return (e.a == node && before + other < most) || (e.b == node && before + e.Length() - other < most); };
			/* Before a large station the tracks of all platforms come together switch after switch: the next one counts too. */
			auto beyond = [&](const Edge &join, double to_a, double to_b) { return join.kind == Kind::Track && e.kind == Kind::Track && (leads(join.a, to_a) || leads(join.b, to_b)); };
			if (snap.type == Snap::OnEdge) {
				if (snap.id == e.id) return std::abs(other - snap.s) < most;
				const Edge &join = *this->net.GetEdge(snap.id);
				return beyond(join, snap.s, join.Length() - snap.s);
			}
			if (snap.type != Snap::AtNode) return false;
			if (leads(snap.id, 0)) return true;
			for (uint32_t id : this->net.GetNode(snap.id)->edges) if (const Edge &join = *this->net.GetEdge(id); beyond(join, join.a == snap.id ? most : join.Length(), join.b == snap.id ? most : join.Length())) return true;
			return false;
		};
		return at(this->plan.a, s) || at(this->plan.b, this->plan.length - s);
	}

	Vec3 Point(double s) const { return this->plan.line[std::clamp(int(s / this->spacing + 0.5), 0, this->Last())]; }

	/** Height of the new line when it crosses something at the same height. */
	double LevelZ(const Cross &c) const
	{
		const Edge &e = *this->net.GetEdge(c.edge);
		double z = e.Z(c.other);
		if (this->Road() && e.kind == Kind::Track) z += LEVEL_CROSSING;
		if (!this->Road() && e.kind == Kind::Road) z -= LEVEL_CROSSING;
		return z;
	}

	/** Free height that is needed between the new line and an edge. */
	double Room(const Edge &e, bool new_is_above) const { return (new_is_above ? RulesOf(e).room : this->rules.room) + ((new_is_above ? this->plan.draft.kind : e.kind) == Kind::Canal ? TROUGH : 0); }

	/** The water at the newest point. On a new map rivers and lakes have heights of their own. */
	void AddWater(Vec2 q)
	{
		double ground = this->plan.ground.back(), level = this->land.Map() ? this->land.Water(q.x, q.y, ground) : 0;
		/* A beach is land for whoever builds a road there, and not for the streets of towns. To a harbour a road comes down as low as the quay. */
		const bool dry = this->Road() && level == Terrain::NO_WATER && this->around && this->around->company;
		this->wet.push_back(dry ? 0 : ground < 0.8 && level < 0.8 ? 1 : level > ground);
		this->lowest.push_back(dry && (this->court_a.level || this->court_b.level) ? tune::DOCK_TOP : (level == Terrain::NO_WATER ? 0 : level) + this->rules.water);
	}

	/** The lowest height of the line on the ground of point i. */
	double OnGround(int i) const { return std::max(this->plan.ground[i] + this->rules.drop, this->lowest[i]); }

	/** The water of a canal is level, with locks in between. */
	void FindWater()
	{
		Plan &p = this->plan;
		const int n = std::max(2, int(std::lround(p.length / 10)) + 1);
		CanalWish wish;
		wish.spacing = p.length / (n - 1);
		std::vector<CanalPlace> places(static_cast<size_t>(n));
		auto place = [&](double s) -> CanalPlace & { return places[size_t(std::clamp(int(s / wish.spacing + 0.5), 0, n - 1))]; };
		std::vector<double> natural(p.line.size(), -1e9);
		for (int i = 0; i <= this->Last(); i++) if (const double z = this->land.Water(p.line[size_t(i)].x, p.line[size_t(i)].y, p.ground[size_t(i)]); z != Terrain::NO_WATER) natural[size_t(i)] = z;
		/* The canals that exist count as canals, not as rivers. */
		for (int i = 0; i <= this->Last(); i++) for (uint32_t id : this->net.Near(p.line[size_t(i)].x, p.line[size_t(i)].y, p.line[size_t(i)].x, p.line[size_t(i)].y)) if (const Edge &e = *this->net.GetEdge(id); e.kind == Kind::Canal) if (const Hit h = NearestOn(e.line, e.Spacing(), p.line[size_t(i)].XY()); h.distance < CANAL_HALF + 2 && e.On(h.s) != Bed::Water) natural[size_t(i)] = -1e9;
		double at = 0;
		for (int k = 0; k < n; k++) {
			const int i = std::clamp(int(k * wish.spacing / this->spacing + 0.5), 0, this->Last());
			CanalPlace &c = places[size_t(k)];
			c.ground = p.ground[size_t(i)];
			c.water = natural[size_t(i)];
			c.straight = true;
			for (int j = std::max(0, i - 3); j <= std::min(this->Last(), i + 3); j++) if (c.water < -1e8) c.water = natural[size_t(j)];
		}
		for (const Arc &a : p.path.arcs) {
			if (std::abs(a.curve) > 1e-5) for (int k = 0; k < n; k++) if (const double s = k * wish.spacing; s > at - 2 && s < at + a.length + 2) places[size_t(k)].straight = false;
			at += a.length;
		}
		/* A river falls while the canal crosses it. Its level in the middle counts. */
		for (int k = 0; k < n;) {
			int end = k;
			while (end < n && places[size_t(end)].water > -1e8) end++;
			if (end == k) { k++; continue; }
			const double from = places[size_t(k)].water, to = places[size_t(end) - 1].water;
			const double level = k == 0 ? from : end == n ? to : (from + to) / 2;
			bool even = true;
			for (int j = k; j < end; j++) even &= std::abs(places[size_t(j)].water - level) <= 0.6;
			if (even) for (int j = k; j < end; j++) places[size_t(j)].water = level;
			k = end;
		}
		for (Cross &c : this->crosses) {
			const Edge &e = *this->net.GetEdge(c.edge);
			const double z = e.Z(c.other);
			if (e.kind == Kind::Canal) {
				/* Two canals meet at the same height, or one of them is an aqueduct. */
				if (e.OnBridge(c.other)) { place(c.s).low = z - this->Room(e, false); place(c.s).high = z + this->Room(e, true); continue; }
				c.level = true;
				for (double off : {-20.0, -10.0, 0.0, 10.0, 20.0}) { CanalPlace &here = place(c.s + off); here.fixed = true; here.level = z; here.water = -1e9; here.straight = false; }
				continue;
			}
			for (int k = 0; k < n; k++) if (std::abs(k * wish.spacing - c.s) < 25) {
				CanalPlace &here = places[size_t(k)];
				/* Under a bridge, over a tunnel, or on an aqueduct. */
				const double low = e.OnBridge(c.other) ? z - this->Room(e, false) : -1e9;
				here.low = std::min(here.low < 1e8 ? here.low : 1e9, low);
				here.high = std::max(here.high < 1e8 ? here.high : -1e9, z + this->Room(e, true));
				here.straight = false;
			}
		}
		auto end = [&](const Snap &snap, int i, int32_t up, bool &free, double &level) {
			free = false;
			if (snap.type) { level = snap.p.z; return; }
			if (const double water = places[i ? size_t(n) - 1 : 0].water; water > -1e8) {
				level = water;
				if (water - p.ground[size_t(i)] < 2) this->Fail({p.line[size_t(i)].x, p.line[size_t(i)].y, water}, "The water is too shallow here for ships. Draw the canal further into it.");
				return;
			}
			free = true;
			level = p.ground[size_t(i)] - 0.6 + up / 1000.0;
		};
		end(p.a, 0, p.draft.a_up, wish.free_a, wish.a);
		end(p.b, this->Last(), p.draft.b_up, wish.free_b, wish.b);
		std::vector<double> levels;
		if (const std::string no = CanalLevels(places, wish, levels, p.locks); !no.empty()) {
			for (int i = 0; i <= this->Last(); i++) p.line[size_t(i)].z = p.ground[size_t(i)];
			this->Fail(p.line[size_t(this->Last() / 2)], "%s", no.c_str());
			this->Wrong(0, p.length);
			return;
		}
		Edge water;
		water.locks = p.locks;
		for (int i = 0; i <= this->Last(); i++) {
			const double s = i * this->spacing;
			p.line[size_t(i)].z = p.locks.empty() ? levels.front() : water.Z(s);
			p.state[size_t(i)] = natural[size_t(i)] > -1e8 && std::abs(natural[size_t(i)] - p.line[size_t(i)].z) < 1 ? 4 : p.line[size_t(i)].z + 0.6 - p.ground[size_t(i)] > 5.5 || natural[size_t(i)] > -1e8 ? 1 : 0;
		}
	}

	double Angle(const Cross &c) const { return Acos(std::abs(this->plan.path.Direction(c.s).Dot(this->net.GetEdge(c.edge)->path.Direction(c.other)))) * 180 / PI; }
	/** The smallest angle at the same height, when they cross at a smaller one. Else 0. */
	double Sharp(const Cross &c) const
	{
		const double needed = this->net.GetEdge(c.edge)->kind != this->plan.draft.kind ? 35 : this->Road() ? 25 : this->Canal() ? 30 : 12;
		return this->Angle(c) < needed ? needed : 0;
	}

	/** Drawn with the tool Bridge: it goes over what lies there, and never becomes a crossing. Only from one deck to another of the same height it does. */
	bool Leaps(const Edge &e, double other) const
	{
		if (!this->plan.draft.steady || this->plan.draft.wish != Draft::Wish::Structures || !this->around || !this->around->company || this->Canal() || e.kind == Kind::Canal) return false;
		return !e.OnBridge(other) || e.kind != this->plan.draft.kind || std::min(std::abs(this->plan.line.front().z - e.Z(other)), std::abs(this->plan.line.back().z - e.Z(other))) > 1.5;
	}
	/** Metres that a climb from nothing to above this edge takes, with the level part over it. */
	double Climb(const Cross &c, double height) const { return height / this->rules.grade + this->rules.soft + this->Over(c) + 3; }
	/** At a sharp angle one lies above the other for longer. */
	double Over(const Cross &c) const { const Edge &e = *this->net.GetEdge(c.edge); return std::min(80.0, (this->rules.side + RulesOf(e).side) / std::max(0.05, Sin(this->Angle(c) * PI / 180))); }

	void FindHeights()
	{
		Plan &p = this->plan;
		if (this->Canal()) { this->FindWater(); return; }
		/* A bridge over a canal leaves room for ships. */
		const double air = p.draft.opens ? this->rules.water + 0.2 : 8.2; // Or it opens for them.
		for (const Cross &c : this->crosses) if (const Edge &e = *this->net.GetEdge(c.edge); e.kind == Kind::Canal && !e.OnBridge(c.other)) {
			for (int i = 0; i <= this->Last(); i++) if (std::abs(i * this->spacing - c.s) < 22) this->lowest[size_t(i)] = std::max(this->lowest[size_t(i)], e.LockNear(c.other) ? e.LockNear(c.other)->High() + air : e.Z(c.other) + air);
		}
		ProfileWish wish;
		wish.spacing = this->spacing;
		wish.limit = this->rules.grade;
		wish.soft = this->rules.soft;
		auto end = [&](const Snap &snap, int i, int32_t up) { const Forecourt &court = i ? this->court_b : this->court_a; return snap.type ? snap.p.z : court.level ? court.z : this->OnGround(i) + up / 1000.0; };
		double za = end(p.a, 0, p.draft.a_up), zb = end(p.b, this->Last(), p.draft.b_up);
		double ua = p.a.type ? za - this->OnGround(0) : p.draft.a_up / 1000.0, ub = p.b.type ? zb - this->OnGround(this->Last()) : p.draft.b_up / 1000.0;
		for (int i = 0; i <= this->Last(); i++) wish.ground.push_back(this->OnGround(i) + Lerp(ua, ub, double(i) / this->Last()));
		if (p.draft.steady) for (int i = 0; i <= this->Last(); i++) wish.ground[size_t(i)] = Lerp(za, zb, double(i) / this->Last());
		if (!this->along.empty()) {
			for (int i = 0; i <= this->Last(); i++) { Hit h = this->Beside(p.line[size_t(i)].XY()); wish.ground[size_t(i)] = this->net.GetEdge(h.edge)->Z(h.s); }
			if (!p.a.type) za = wish.ground.front();
			if (!p.b.type) zb = wish.ground.back();
		}
		wish.fixed[0] = za;
		wish.fixed[this->Last()] = zb;
		wish.has_start = SlopeAt(this->net, p.a, p.path.Direction(0), wish.start);
		wish.has_end = SlopeAt(this->net, p.b, p.path.Direction(p.length), wish.end);
		/* Beside a switch both tracks lie on the same bed, so they stay at the same height until there is room between them. */
		if (!this->Road() && !p.draft.slip) for (const Snap *snap : {&p.a, &p.b}) {
			std::vector<uint32_t> joined;
			if (snap->type == Snap::OnEdge) joined = {snap->id};
			if (snap->type == Snap::AtNode) joined = this->net.GetNode(snap->id)->edges;
			const int most = p.a.type && p.b.type && p.draft.beside == Draft::Beside::No ? this->Last() / 3 : this->Last();
			for (int k = 1; k < most; k++) {
				int i = snap == &p.a ? k : this->Last() - k;
				Hit best;
				for (uint32_t id : joined) {
					const Edge &e = *this->net.GetEdge(id);
					Hit h = NearestOn(e.line, e.Spacing(), p.line[i].XY());
					/* A track that only goes on from the end of another has nothing beside it. */
					if (h.distance < best.distance && h.s > 0.01 && h.s < e.Length() - 0.01) best = {id, h.s, h.distance};
				}
				if (best.distance > 5.5) break;
				wish.fixed[i] = this->net.GetEdge(best.edge)->Z(best.s);
			}
		}
		std::set<uint32_t> raised;
		/* Crossings without enough room above or below become crossings at the same height, one after the other. */
		for (;;) {
			std::vector<double> z = Profile(wish);
			for (int i = 0; i <= this->Last(); i++) p.line[i].z = z[i];
			bool again = false;
			for (Cross &c : this->crosses) {
				if (c.level) continue;
				const Edge &e = *this->net.GetEdge(c.edge);
				double up = z[int(c.s / this->spacing)] - e.Z(c.other);
				if (up >= (p.draft.opens && e.kind == Kind::Canal && !e.OnBridge(c.other) ? this->rules.water : this->Room(e, true)) || -up >= this->Room(e, false)) continue;
				/* The climb begins early enough to be above the ships there, or above what it may not cross at the same height, where there is room for one. */
				const bool ships = e.kind == Kind::Canal && !e.OnBridge(c.other);
				const double least = !ships ? e.Z(c.other) + this->Room(e, true) + 0.1 : (e.LockNear(c.other) ? e.LockNear(c.other)->High() : e.Z(c.other)) + air + 0.1;
				/* A highway goes over other roads too where it has room for that, and crosses them on the ground only where it has not. */
				const bool leaps = this->Leaps(e, c.other) || (this->Road() && p.draft.road == RoadKind::Highway && !e.OnBridge(c.other));
				const bool over = !ships && !this->Canal() && (leaps ? this->Climb(c, least - za) <= c.s && this->Climb(c, least - zb) <= p.length - c.s : ((e.kind == Kind::Track && this->Foreign(e)) || this->Sharp(c) > 0) && least - za < c.s * wish.limit && least - zb < (p.length - c.s) * wish.limit);
				if ((ships || over) && (up > -3 || leaps) && raised.insert(c.edge).second) {
					const double wide = ships ? CANAL_HALF : leaps || this->Sharp(c) > 0 ? this->Over(c) : this->spacing;
					for (int i = 1; i < this->Last(); i++) if (std::abs(i * this->spacing - c.s) < wide + 3) wish.fixed[i] = std::max(least, z[size_t(i)]);
					again = true;
					break;
				}
				if (e.kind == Kind::Canal) { this->Wrong(c.s - 14, c.s + 14); this->Fail(this->Point(c.s), e.OnBridge(c.other) ? "This is too close below the aqueduct. Go lower, or around it." : "Ships need 8 m of air above this canal. Begin the climb earlier, or go under it in a tunnel."); continue; }
				c.level = again = true; c.above = up;
				int near = int(c.s / this->spacing + 0.5), wide = e.kind != p.draft.kind && this->Road() ? 2 : 1;
				for (int i = std::max(1, near - wide); i <= std::min(this->Last() - 1, near + wide); i++) wish.fixed[i] = this->LevelZ(c);
				break;
			}
			if (!again) break;
		}
	}

	void CheckShape()
	{
		Plan &p = this->plan;
		p.radius = p.path.SmallestRadius();
		if (p.radius < this->rules.radius - 0.01) {
			double at = 0;
			for (const Arc &a : p.path.arcs) {
				if (std::abs(a.curve) > 1 / this->rules.radius + 1e-6) { this->Wrong(at, at + a.length); this->Fail(this->Point(at + a.length / 2), "This bend is too tight: %.0f m. It needs at least %.0f m.", p.radius, this->rules.radius); }
				at += a.length;
			}
		}
		if (this->Canal()) return;
		const double curve = 1 / std::max(1.0, p.radius);
		p.speed = this->Road() ? std::min(SpecOf(p.draft.road).kmh / 3.6, std::sqrt(tune::ROAD_PULL * std::max(1.0, p.radius))) : TrackSpeed(p.draft.rail, curve);
		for (int i = 0; i < this->Last(); i++) {
			double grade = std::abs(p.line[i + 1].z - p.line[i].z) / this->spacing;
			p.grade = std::max(p.grade, grade);
			if (grade <= this->rules.grade * 1.04) continue;
			p.state[i] = p.state[i + 1] = 2;
		}
		if (p.grade <= this->rules.grade * 1.04) return;
		int first = 0, last = this->Last();
		auto steep = [&](int i) { return std::abs(p.line[i + 1].z - p.line[i].z) / this->spacing > this->rules.grade * 1.04; };
		while (!steep(first)) first++;
		for (last = first; last < this->Last() && steep(last); last++) {}
		for (const Cross &c : this->crosses) if (const Edge &e = *this->net.GetEdge(c.edge); c.level && c.above > 2) {
			this->Fail(this->Point(c.s), "This is too low to go over the %s below it, and too high to cross it. It must be %.0f m higher there, or come down earlier.", e.kind == Kind::Track ? "track" : "road", std::ceil(this->Room(e, true) + 0.1 - c.above));
			return;
		}
		double rise = std::abs(p.line[last].z - p.line[first].z), longer = rise / this->rules.grade - (last - first) * this->spacing;
		this->Fail(p.line[(first + last) / 2], "Too steep here: %.1f%%, and at most %.1f%% is possible. Make the climb about %.0f m longer.", p.grade * 100, this->rules.grade * 100, std::max(10.0, std::ceil(longer / 10) * 10));
	}

	/** How deep the bed lies below the ground. */
	double Depth(int i) const { return this->plan.ground[size_t(i)] - this->plan.line[size_t(i)].z + this->rules.drop; }

	/** Whether this end joins the end of a line that lies in a tunnel there. */
	bool JoinsTunnel(bool last) const
	{
		const Snap &snap = last ? this->plan.b : this->plan.a;
		if (snap.type != Snap::AtNode) return false;
		for (uint32_t id : this->net.GetNode(snap.id)->edges) if (const Edge &e = *this->net.GetEdge(id); e.InTunnel(e.a == snap.id ? 0 : e.Length())) return true;
		return false;
	}

	/** Where the line lies deep it becomes a tunnel, up to the places where the ground is just high enough for a mouth. */
	void FindTunnels()
	{
		Plan &p = this->plan;
		if (this->around && this->around->company == 0 && p.draft.wish != Draft::Wish::Structures) return; // Towns go around hills, unless they want a tunnel: PlanTunnel().
		const Draft::Wish wish = p.draft.wish;
		const double enough = wish == Draft::Wish::Structures ? TUNNEL_DEPTH : wish == Draft::Wish::Earth ? 20 : 13;
		for (int i = 0; i <= this->Last(); i++) {
			if (this->Depth(i) < TUNNEL_DEPTH) continue;
			int end = i;
			double deepest = 0;
			for (; end <= this->Last() && this->Depth(end) >= TUNNEL_DEPTH; end++) deepest = std::max(deepest, this->Depth(end));
			const bool open = i == 0 || end > this->Last(); // It goes on in another part.
			/* What goes on from a tunnel is a tunnel too, up to where it can have a mouth. */
			const bool joins = (i == 0 && this->JoinsTunnel(false)) || (end > this->Last() && this->JoinsTunnel(true));
			if (joins || (deepest >= enough && ((end - i) * this->spacing >= 30 || open))) for (int k = i; k < end; k++) p.state[size_t(k)] = 3;
			i = end;
		}
	}

	void CheckGround()
	{
		Plan &p = this->plan;
		if (!this->Canal()) this->FindTunnels();
		/* Beside another track it is mostly the same as there. */
		if (!this->along.empty()) for (int i = 0; i <= this->Last(); i++) {
			const Hit h = this->Beside(p.line[size_t(i)].XY());
			const Bed bed = this->net.GetEdge(h.edge)->On(h.s);
			if (std::abs(p.line[size_t(i)].z - this->net.GetEdge(h.edge)->Z(h.s)) > 1.5) continue;
			if (bed == Bed::Bridge && p.state[size_t(i)] == 0) p.state[size_t(i)] = 1;
			if (bed == Bed::Tunnel && this->Depth(i) > 6) p.state[size_t(i)] = 3;
			if (bed == Bed::Ground && p.state[size_t(i)] == 3 && this->Depth(i) < TUNNEL_DEPTH + 3) p.state[size_t(i)] = 0;
		}
		/* A mouth lies inside a piece, never where two pieces meet. */
		if (!this->Canal()) for (bool last : {false, true}) if (uint8_t &at = p.state[size_t(last ? this->Last() : 0)]; at == 3 && (last ? p.b : p.a).type == Snap::AtNode && !this->JoinsTunnel(last)) at = 0; // Of a whole line, the cutting before it is not dug yet.
		if (!this->Canal()) for (bool last : {false, true}) if (const size_t i = size_t(last ? this->Last() : 0); p.state[i] != 3 && this->JoinsTunnel(last)) { p.state[i] = 2; this->Fail(p.line[i], "There is a tunnel here, and this would dig its hill away. Go on deeper."); }
		if (!this->Canal()) for (bool last : {false, true}) {
			const Snap &snap = last ? p.b : p.a;
			if (snap.type == Snap::OnEdge) this->ShareDeck(*this->net.GetEdge(snap.id), last ? p.length : 0);
			if (snap.type == Snap::AtNode) for (uint32_t id : this->net.GetNode(snap.id)->edges) this->ShareDeck(*this->net.GetEdge(id), last ? p.length : 0);
		}
		for (const Cross &c : this->crosses) {
			if (c.level) { if (!this->Canal()) this->ShareDeck(*this->net.GetEdge(c.edge), c.s); continue; }
			const Edge &e = *this->net.GetEdge(c.edge);
			const int near = std::clamp(int(c.s / this->spacing + 0.5), 0, this->Last());
			if (e.InTunnel(c.other) || p.state[size_t(near)] == 3) continue;
			if (this->Point(c.s).z > e.Z(c.other)) {
				/* At a sharp angle it stays above the edge of the lower one for longer, and no land can be raised there. */
				const double apart = this->rules.side + RulesOf(e).side;
				for (int way : {-1, 1}) for (int i = near; i >= 0 && i <= this->Last(); i += way) {
					if (std::abs(i * this->spacing - c.s) >= 14 && NearestOf(e, p.line[i].XY()).distance > apart) break;
					if (p.state[i] == 0) p.state[i] = 1;
				}
			} else if (!e.OnBridge(c.other)) {
				this->Wrong(c.s - 14, c.s + 14);
				this->Fail(this->Point(c.s), "There is a bank of earth in the way. Go over it, or rebuild that part as a bridge.");
			}
		}
		/* The part that opens needs bridge on both sides of it. */
		if (p.draft.opens && !this->Canal()) for (const Cross &c : this->crosses) if (const Edge &e = *this->net.GetEdge(c.edge); e.kind == Kind::Canal && !c.level && !e.OnBridge(c.other) && this->Point(c.s).z > e.Z(c.other))
			for (int i = 0; i <= this->Last(); i++) if (std::abs(i * this->spacing - c.s) < this->OverCanal(c) + 4 && p.state[i] == 0) p.state[i] = 1;
		for (int i = 0; i <= this->Last(); i++) {
			double high = p.line[i].z - this->rules.drop - p.ground[i];
			if (p.state[i] == 3) continue;
			if (this->Canal()) {
				if (p.state[i] == 0 && this->around && this->around->ForeignLand(p.line[i].XY(), this->rules.side)) { p.state[i] = 2; this->Fail(p.line[i], "This land belongs to another company. Go around it, or over it on an aqueduct."); }
				continue;
			}
			if (p.state[i] == 0 && (high > (p.draft.wish == Draft::Wish::Structures ? 2.5 : p.draft.wish == Draft::Wish::Earth ? 12 : 6) || this->wet[i])) p.state[i] = 1;
			if (p.state[i] == 0 && this->around && this->around->ForeignLand(p.line[i].XY(), this->rules.side)) { p.state[i] = 2; this->Fail(p.line[i], "This land belongs to another company. Cross it with a bridge or a tunnel."); }
			if (p.line[i].z - this->rules.drop < 0.3) { p.state[i] = 2; this->Fail(p.line[i], "The sea would run in here. Stay above it, or go %.0f m below the ground, in a tunnel.", TUNNEL_DEPTH); }
			if (this->land.Map() && this->wet[i] && p.line[i].z < this->lowest[i] - this->rules.water + 1) { p.state[i] = 2; this->Fail(p.line[i], "This is too low above the water. Make it higher."); }
			if (high > HIGHEST_BRIDGE) { p.state[i] = 2; this->Fail(p.line[i], "This bridge would be %.0f m high. At most %.0f m is possible.", high, HIGHEST_BRIDGE); }
			if (high < -20) { p.state[i] = 2; this->Fail(p.line[i], "This goes %.0f m below the ground, but not far enough for a tunnel. Go around or higher.", -high); }
		}
	}

	/** Half the length of the part that opens over a canal: from bank to bank, also when it crosses at an angle. */
	double OverCanal(const Cross &c) const
	{
		const double sine = std::abs(this->plan.path.Direction(c.s).Cross(this->net.GetEdge(c.edge)->path.Direction(c.other)));
		return std::clamp((CANAL_HALF + tune::LEAF_PIER / 2) / std::max(sine, 0.3), tune::LEAF_LEAST, tune::LEAF_MOST);
	}

	/** The parts of its bridges that open for ships. */
	void FindLeaves()
	{
		Plan &p = this->plan;
		if (!p.draft.opens) return;
		if (this->Canal()) { this->Fail(p.line.front(), "Only bridges of roads and tracks open for ships."); return; }
		std::vector<uint8_t> canal(p.line.size(), 0);
		for (const Cross &c : this->crosses) {
			const Edge &e = *this->net.GetEdge(c.edge);
			if (e.kind != Kind::Canal || c.level || e.OnBridge(c.other) || this->Point(c.s).z < e.Z(c.other)) continue;
			for (int i = 0; i <= this->Last(); i++) if (std::abs(i * this->spacing - c.s) < 40) canal[size_t(i)] = 1;
			if (this->Point(c.s).z - tune::DECK_THICK - e.Z(c.other) >= RulesOf(Kind::Canal).room) continue; // High enough for all boats of canals.
			if (e.LockNear(c.other, LOCK_ROOM / 2 + 20)) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "There is a lock here. Cross the canal further away from it, where ships have room to wait."); }
			p.leaves.push_back({0, c.s, this->OverCanal(c), this->Point(c.s).z - tune::DECK_THICK - e.Z(c.other)});
		}
		/* And one over the deepest part of all other water. */
		std::vector<double> level(p.line.size()), deep(p.line.size(), 0);
		for (int i = 0; i <= this->Last(); i++) {
			const Vec2 q = p.line[size_t(i)].XY();
			const double ground = p.ground[size_t(i)];
			level[size_t(i)] = this->land.Map() ? this->land.Water(q.x, q.y, ground) : 0;
			if (!canal[size_t(i)] && p.state[size_t(i)] == 1 && level[size_t(i)] != Terrain::NO_WATER) deep[size_t(i)] = std::max(0.0, level[size_t(i)] - ground);
		}
		for (int i = 0; i <= this->Last();) {
			if (deep[size_t(i)] < tune::LEAF_SHALLOW) { i++; continue; }
			int end = i;
			while (end < this->Last() && deep[size_t(end) + 1] >= tune::LEAF_SHALLOW) end++;
			const double wide = (end - i) * this->spacing, middle = (i + end) * this->spacing / 2;
			if (wide >= 14) {
				const double half = std::clamp(wide / 2 + 2, tune::LEAF_LEAST, tune::LEAF_MOST);
				const int reach = int(half / this->spacing);
				int best = -1;
				double most = -1e9;
				for (int k = i; k <= end; k++) {
					if (k - reach - 2 < 0 || k + reach + 2 > this->Last()) continue;
					double least = 1e9;
					bool good = true;
					/* It needs bridge on both sides, and a straight line. */
					for (int j = k - reach - 2; j <= k + reach + 2; j++) good &= p.state[size_t(j)] == 1;
					for (int j = k - reach / 2; j <= k + reach / 2; j++) least = std::min(least, deep[size_t(j)]);
					if (!good || this->Bends(k * this->spacing, half)) continue;
					const double score = std::min(least, 9.0) - std::abs(k * this->spacing - middle) / std::max(wide, 1.0);
					if (score > most + 1e-9) { most = score; best = k; }
				}
				if (best < 0) { this->Wrong(i * this->spacing, end * this->spacing); this->Fail(this->Point(middle), "The part that opens has no place here. It needs %.0f m of straight bridge.", half * 2 + 8); }
				else p.leaves.push_back({0, best * this->spacing, half, this->Point(best * this->spacing).z - tune::DECK_THICK - level[size_t(best)]});
			}
			i = end + 1;
		}
		std::sort(p.leaves.begin(), p.leaves.end(), [](const Leaf &a, const Leaf &b) { return a.s < b.s; });
		if (p.leaves.empty()) { this->Fail(p.line[size_t(this->Last() / 2)], "No ship needs this bridge to open. Build a usual one."); return; }
		for (size_t i = 0; i < p.leaves.size(); i++) {
			const Leaf &l = p.leaves[i];
			auto wrong = [&](const char *why) { this->Wrong(l.s - l.half, l.s + l.half); this->Fail(this->Point(l.s), "%s", why); };
			if (l.s - l.half < 12 || l.s + l.half > p.length - 12) wrong("The part that opens is too close to the end of this piece. Begin it further away from the water.");
			if (this->Bends(l.s, l.half)) wrong("The part that opens must be straight.");
			if (i && l.s - l.half < p.leaves[i - 1].s + p.leaves[i - 1].half + 20) wrong("Two parts that open would be too close together.");
			bool dock = false;
			const Vec2 from = this->plan.path.At(l.s - l.half), way = this->plan.path.At(l.s + l.half) - from;
			auto close = [&](Vec2 q) { return (q - from - way * Clamp01((q - from).Dot(way) / std::max(way.Dot(way), 1e-9))).Length() < tune::LEAF_DOCK; };
			if (this->around && this->around->layout) for (auto &[id, b] : this->around->layout->berths) if (b.kind == StopKind::Dock) for (Vec2 q : b.line) dock |= close(q);
			if (this->around && this->around->harbours) for (auto &[id, y] : this->around->harbours->yards) dock |= close(y.Gate());
			if (dock) wrong("The part that opens is too close to a dock or a shipyard. Ships need room to wait before it.");
			for (const Cross &c : this->crosses) if (c.level && std::abs(c.s - l.s) < l.half + 16) wrong("A crossing is too close to the part that opens.");
		}
	}
	/** Whether the line bends away more than a little from a straight one there. */
	bool Bends(double s, double half) const
	{
		const Vec2 a = this->plan.path.At(std::max(0.0, s - half)), b = this->plan.path.At(std::min(this->plan.length, s + half));
		return std::abs((this->plan.path.At(s) - a).Cross((b - a).Unit())) > 0.5;
	}

	/** Metres of the longest bridge of this time with so much room beside it. */
	int32_t Longest(double room) const
	{
		int32_t longest = 0;
		for (int i = 1; i < int(Beyond<BridgeKind>()); i++) if (const BridgeSpec &k = SpecOf(BridgeKind(i)); Known(BridgeKind(i)) && k.room <= room && k.from <= (this->around ? this->around->year : 1930)) longest = std::max(longest, k.longest);
		return longest;
	}

	/** Whether a line can join or cross this one on its bridge. */
	void CheckDeck(const Edge &e, double s, Vec3 where)
	{
		if (this->Canal()) { this->Fail(where, "Nothing can join a canal on a bridge. Join it on the ground."); return; }
		if (this->around && this->around->company == 0) this->Fail(where, "Towns do not join bridges.");
		if (e.LeafNear(s, 12)) this->Fail(where, "This part of the bridge opens for ships. Join it further away.");
		if (SpecOf(e.bridge_kind).room <= 0) return;
		if (const int32_t longest = this->Longest(0); double(std::count(e.bridge.begin(), e.bridge.end(), uint8_t(Bed::Bridge))) * e.Spacing() > longest + 0.5) this->Fail(where, "%s has no room for another line between its arch or cables. Build it again in pieces of at most %d m: then it gets girders or beams, with room.", SpecOf(e.bridge_kind).name, int(longest));
		else this->Fail(where, "%s has no room for another line between its arch or cables. Give it another kind of bridge first, such as girders or beams.", SpecOf(e.bridge_kind).name);
	}

	/** Where this line lies on the same deck as another one: on a bridge there, as long as they are not clear of each other. */
	void ShareDeck(const Edge &e, double from)
	{
		const double apart = this->rules.side + RulesOf(e).side + 1;
		for (int way : {-1, 1}) for (int i = std::clamp(int(from / this->spacing + 0.5), 0, this->Last()); i >= 0 && i <= this->Last(); i += way) {
			const Hit h = NearestOf(e, this->plan.line[size_t(i)].XY());
			if (h.distance > apart || !e.OnBridge(h.s)) break;
			if (this->plan.state[size_t(i)] == 0) this->plan.state[size_t(i)] = 1;
		}
	}

	void CheckCrosses()
	{
		Plan &p = this->plan;
		for (const Cross &c : this->crosses) {
			if (!c.level) continue;
			const Edge &e = *this->net.GetEdge(c.edge);
			if (this->Leaps(e, c.other)) {
				this->Wrong(c.s - 10, c.s + 10);
				/* Where the land is high enough to begin the climb, in the same direction. */
				const double low = e.Z(c.other) + this->Room(e, true) + 0.1;
				auto far = [&](Vec2 way) {
					for (double d = 20; d <= 600; d += 10) { const Vec2 q = c.p + way * d; const double ground = this->land.Height(q.x, q.y), water = this->land.Water(q.x, q.y, ground); if (this->Climb(c, std::max(0.0, low - ground - this->rules.drop)) + 10 <= d && water == Terrain::NO_WATER) return d; }
					return 0.0;
				};
				const double from = far((p.path.At(0) - c.p).Unit()), to = far((p.path.At(p.length) - c.p).Unit());
				/* Or each end as high as the bridge must be. On a hill the two are not the same: both the same metres higher would be too steep. */
				const double begin = std::max(0.0, std::ceil(low - p.line.front().z + p.draft.a_up / 1000.0)), end = std::max(0.0, std::ceil(low - p.line.back().z + p.draft.b_up / 1000.0));
				const char *const what = e.kind == Kind::Track ? "track" : "road";
				if (from > 0 && to > 0) this->Fail(this->Point(c.s), "No room to climb over this %s. Begin the bridge %.0f m before it, and end it %.0f m behind it. Or begin it %.0f m above the ground and end it at %.0f m.", what, from, to, begin, end);
				else this->Fail(this->Point(c.s), "The land is too low here to climb over this %s. Begin the bridge %.0f m above the ground and end it at %.0f m.", what, begin, end);
			}
			if (this->Foreign(e) && e.kind == Kind::Track) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "This track belongs to another company. To cross it with a bridge, begin about %.0f m before it, and end as far behind it.", std::ceil((RulesOf(Kind::Track).room + tune::DECK_THICK) / this->rules.grade / 10) * 10); }
			if (e.kind != p.draft.kind && this->around && !this->around->level_crossings) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "In this game roads and tracks may not cross at the same height. Use a bridge or a tunnel."); }
			if (e.kind != p.draft.kind && (this->Road() ? p.draft.road : e.road) == RoadKind::Highway) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "A highway and a track cannot cross at the same height. Use a bridge or a tunnel."); }
			if (const double needed = this->Sharp(c); needed > 0) {
				this->Wrong(c.s - 15, c.s + 15);
				/* From one of two lines beside each other, over the other one: there is no room to climb, but a narrower bend crosses it at a larger angle. */
				const bool turns = (p.a.type != Snap::None && c.s < 150) || (p.b.type != Snap::None && p.length - c.s < 150);
				this->Fail(this->Point(c.s), turns ? "These cross at too sharp an angle: %.0f degrees, and at least %.0f is needed. Turn off more sharply: with a shorter piece first, or further to the side." : "These cross at too sharp an angle: %.0f degrees, and at least %.0f is needed. Or begin and end further away, so that it can go over.", std::floor(this->Angle(c)), needed);
			}
			if (e.InTunnel(c.other)) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "There is a tunnel just below. Go higher, or around it."); }
			if (e.OnBridge(c.other)) {
				if (e.kind != p.draft.kind) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "A road and a track cannot cross on a bridge. Go over it or under it."); }
				this->CheckDeck(e, c.other, this->Point(c.s));
			}
			if (this->Canal()) {
				p.joints.push_back({c.p.x, c.p.y, e.Z(c.other)});
				if (c.other < 40 || c.other > e.Length() - 40 || c.s < 40 || c.s > p.length - 40) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "Too close to another place where canals meet. End the canal there, and go on from it."); }
				if (e.LockNear(c.other, LOCK_ROOM / 2 + 20)) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "There is a lock here. Cross the canal further away from it."); }
				continue;
			}
			if (this->Road() && e.kind == Kind::Road) {
				p.joints.push_back({c.p.x, c.p.y, e.Z(c.other)});
				if (c.other < 16 || c.other > e.Length() - 16) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "Too close to another crossing. End the road on that crossing, and go on from there."); }
			}
			double road_slope = this->Road() ? std::abs(p.line[std::min(int(c.s / this->spacing) + 2, this->Last())].z - this->Point(c.s).z) / (2 * this->spacing) : std::abs(e.Slope(c.other));
			if (e.kind != p.draft.kind && road_slope > 0.05) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "The road is too steep here for a level crossing. Cross it where it is flatter, or with a bridge."); }
			if (e.kind == Kind::Road && !this->Road() && this->around) {
				if (this->around->layout && !ClearOfStops(*this->around->layout, c.edge, c.other)) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "Too close to a stop: vehicles need room between it and the rails. Cross the road %.0f m from it, or further.", tune::STOP_RAILS); }
				if (this->around->streets) for (auto &[id, y] : this->around->streets->yards) if (y.edge == c.edge && std::abs(c.other - y.s) < tune::YARD_CLEAR + tune::GATE_ROOM) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "Too close to the gate of a depot."); }
			}
		}
		/* The mouth of a tunnel needs some room: a crossing is wide. */
		if (this->Road()) {
			auto close = [&](double s) {
				const bool in = p.state[size_t(std::clamp(int(s / this->spacing + 0.5), 0, this->Last()))] == 3;
				for (int i = 0; i <= this->Last(); i++) if (std::abs(i * this->spacing - s) < 15 && (p.state[size_t(i)] == 3) != in) { p.state[size_t(i)] = 2; this->Fail(p.line[size_t(i)], "The mouth of the tunnel is too close to a crossing."); return; }
			};
			auto beside = [&](const Edge &e, double s) { if (e.InTunnel(s - 15) != e.InTunnel(s) || e.InTunnel(s + 15) != e.InTunnel(s)) this->Fail(e.At(s), "The mouth of the tunnel is too close to a crossing."); };
			for (const Cross &c : this->crosses) if (c.level) { close(c.s); beside(*this->net.GetEdge(c.edge), c.other); }
			for (bool end : {false, true}) {
				const Snap &snap = end ? p.b : p.a;
				if (snap.type == Snap::None) continue;
				const double s = end ? p.length : 0;
				close(s);
				const Edge &e = *this->net.GetEdge(snap.type == Snap::OnEdge ? snap.id : this->net.GetNode(snap.id)->edges[0]);
				if (snap.type == Snap::OnEdge) beside(e, snap.s);
				else for (uint32_t id : this->net.GetNode(snap.id)->edges) { const Edge &o = *this->net.GetEdge(id); beside(o, o.a == snap.id ? 0 : o.Length()); }
				const bool deep = e.InTunnel(snap.type == Snap::OnEdge ? snap.s : e.a == snap.id ? 0 : e.Length());
				if (deep != (p.state[size_t(end ? this->Last() : 0)] == 3)) this->Fail(snap.p, "The mouth of the tunnel is too close to a crossing.");
			}
		}
		for (size_t i = 0; i < this->crosses.size(); i++) {
			const Cross &c = this->crosses[i];
			const Edge &e = *this->net.GetEdge(c.edge);
			if (!c.level || !this->Road() || e.kind != Kind::Road) continue;
			auto close = [&](double s) { if (std::abs(c.s - s) < 16) { this->Wrong(c.s - 10, c.s + 10); this->Fail(this->Point(c.s), "Two crossings would be too close together. Cross a little further on, or begin and end on one of them."); } };
			if (i > 0 && this->crosses[i - 1].level) close(this->crosses[i - 1].s);
			close(0);
			close(p.length);
		}
		/* New roads must leave a crossing at a clear angle from the others. */
		if (this->Road() || this->Canal()) for (int end = 0; end < 2; end++) {
			const Snap &snap = end ? p.b : p.a;
			Vec2 out = end ? p.path.Direction(p.length) * -1 : p.path.Direction(0);
			std::vector<Vec2> others;
			if (snap.type == Snap::OnEdge) { Vec2 d = this->net.GetEdge(snap.id)->path.Direction(snap.s); others = {d, d * -1}; }
			if (snap.type == Snap::AtNode) for (uint32_t id : this->net.GetNode(snap.id)->edges) others.push_back(this->net.GetEdge(id)->Away(snap.id));
			for (Vec2 d : others) if (d.Dot(out) > 0.906) { this->Wrong(end ? p.length - 25 : 0, end ? p.length : 25); this->Fail(snap.p, "This joins at too sharp an angle: %.0f degrees, and at least 25 is needed. Put a point beside it first, so that it comes more from the side.", Acos(std::min(1.0, d.Dot(out))) * 180 / PI); }
			if (others.size() > 5) this->Fail(snap.p, "This crossing already has %d roads, which is the most.", int(others.size()));
		}
		for (const Snap &snap : {p.a, p.b}) if (snap.type == Snap::OnEdge && this->net.GetEdge(snap.id)->LeafNear(snap.s, 12)) this->Fail(snap.p, "This part of the bridge opens for ships. Join it further away.");
		if (this->Canal()) for (const Snap &snap : {p.a, p.b}) {
			if (snap.type == Snap::OnEdge && this->net.GetEdge(snap.id)->LockNear(snap.s, LOCK_ROOM / 2 + 20)) this->Fail(snap.p, "There is a lock here. Join the canal further away from it.");
		}
		/* The streets of a town stay away from roads without houses. */
		if (this->Road() && this->around && this->around->company == 0) {
			auto no = [&](uint32_t id) { const RoadKind road = this->net.GetEdge(id)->road; if (!HasDoors(road)) this->Fail(p.line.front(), "Towns do not join highways, tram tracks and paths."); };
			for (const Snap &snap : {p.a, p.b}) { if (snap.type == Snap::OnEdge) no(snap.id); if (snap.type == Snap::AtNode) for (uint32_t id : this->net.GetNode(snap.id)->edges) no(id); }
			for (const Cross &c : this->crosses) if (c.level) no(c.edge);
		}
		for (const Snap &snap : {p.a, p.b}) if (snap.type == Snap::OnEdge) {
			const Edge &e = *this->net.GetEdge(snap.id);
			if (e.InTunnel(snap.s)) this->Fail(snap.p, "Nothing can join a tunnel. Join it outside, or go over it.");
			if (e.OnBridge(snap.s)) this->CheckDeck(e, snap.s, snap.p);
		}
		/* Two tracks from one switch share their ground at first, so both are in the tunnel there, or none. */
		if (p.draft.kind == Kind::Track) for (bool last : {false, true}) {
			const Snap &snap = last ? p.b : p.a;
			const Vec2 out = last ? p.path.Direction(p.length) * -1 : p.path.Direction(0);
			/* From a place on another track, in one direction. */
			auto beside = [&](const Edge &e, double from, double way) {
				if (e.path.Direction(from).Dot(out) * way < 0.9) return;
				for (double s = 0; s < 24; s += 2) {
					const int i = std::clamp(int((last ? p.length - s : s) / this->spacing + 0.5), 0, this->Last());
					if (e.InTunnel(std::clamp(from + s * way, 0.0, e.Length())) != (p.state[size_t(i)] == 3)) { this->Fail(snap.p, "The mouth of a tunnel is too close to this switch."); return; }
				}
			};
			if (snap.type == Snap::AtNode) for (uint32_t id : this->net.GetNode(snap.id)->edges) { const Edge &e = *this->net.GetEdge(id); beside(e, e.a == snap.id ? 0 : e.Length(), e.a == snap.id ? 1 : -1); }
			if (snap.type == Snap::OnEdge) for (double way : {1.0, -1.0}) beside(*this->net.GetEdge(snap.id), snap.s, way);
		}
		for (const Snap &snap : {p.a, p.b}) if (!this->Road() && snap.type == Snap::AtNode && this->net.GetNode(snap.id)->edges.size() > 3) this->Fail(snap.p, this->Canal() ? "Four canals meet here already. Join one of them a little further on." : "This switch is full. Join the track a little further on.");
		if (p.a.type && p.a.type == p.b.type && p.a.id == p.b.id && (p.a.type == Snap::AtNode || std::abs(p.a.s - p.b.s) < 40)) this->Fail(p.b.p, "It cannot end where it starts. Draw it in two parts.");
	}

	void CheckNeighbours()
	{
		Plan &p = this->plan;
		double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
		for (const Vec3 &q : p.line) { x0 = std::min(x0, q.x); y0 = std::min(y0, q.y); x1 = std::max(x1, q.x); y1 = std::max(y1, q.y); }
		for (uint32_t id : this->net.Near(x0 - 30, y0 - 30, x1 + 30, y1 + 30)) {
			const Edge &e = *this->net.GetEdge(id);
			bool both_tracks = this->plan.draft.kind == Kind::Track && e.kind == Kind::Track;
			double needed = both_tracks ? 4.2 : this->rules.side + RulesOf(e).side + 0.8, zone = both_tracks ? 160 : 70;
			for (int i = 0; i <= this->Last(); i++) {
				double s = i * this->spacing;
				Hit h = NearestOn(e.line, e.Spacing(), p.line[i].XY());
				if (h.distance > 40) { i += int((h.distance - 30) / this->spacing); continue; }
				if (h.distance >= std::max(needed, this->rules.flat + RulesOf(e).flat + 3)) continue;
				double up = p.line[i].z - e.Z(h.s);
				if (up >= this->Room(e, true) - 1 && e.InTunnel(h.s)) continue;
				if (up >= this->Room(e, true) - 1) { if (p.state[i] == 0) p.state[i] = 1; continue; } // No bank on top of something else.
				if (-up >= this->Room(e, false) - 1) {
					if (p.state[i] == 3) continue;
					/* Where the bridge above ends its bank needs some room as well. */
					bool clear = e.On(h.s) != Bed::Ground;
					for (size_t k = 0; k < e.line.size() && clear; k++) clear = e.bridge[k] || (e.line[k] - p.line[i].XY()).Length() > this->rules.side + 4;
					if (clear) continue;
					p.state[i] = 2;
					this->Fail(p.line[i], "There is a bank of earth in the way. Go over it, or rebuild that part as a bridge.");
					continue;
				}
				/* At another height the land between them needs room too: clearing a line takes the ground up to 1.5 m beside it, and a little more at corners. */
				const double room = this->rules.side + RulesOf(e).side + 2.3;
				const bool step = h.distance >= needed;
				const bool begins = (p.a.type && s < 20) || (p.b.type && s > p.length - 20); // On the ground of the line that it leaves.
				if (step && (std::abs(up) <= 1 || h.distance >= room || begins || p.state[i] == 1 || e.OnBridge(h.s))) continue;
				/* Where they meet they may lie side by side, but not with a step between them. */
				if ((this->Joined(e, s, h.s, zone) && std::abs(up) < 2) || (p.draft.slip && both_tracks)) continue;
				bool crossing = false;
				for (const Cross &c : this->crosses) crossing |= c.edge == id && std::abs(c.s - s) < std::max(45.0, needed * 2.5);
				/* Beside a canal a bridge may be a little lower than above it, but its end stays away. */
				const bool canal = (e.kind == Kind::Canal) != this->Canal();
				/* Above the other one, but too low for a bridge and too high for a bank: there is no ground to lie on. */
				const bool over = !step && !canal && p.state[i] == 0 && up > 2 && h.distance < this->rules.side + RulesOf(e).side;
				if (crossing && !over && (!canal || up >= this->Room(e, true) - 3 || -up >= this->Room(e, false) - 3)) continue;
				p.state[i] = 2;
				if (step) this->Fail(p.line[i], "Too close to another %s at another height. Keep at least %.0f m between them, or build it as high as that one.", e.kind == Kind::Road ? "road" : e.kind == Kind::Canal ? "canal" : "track", std::ceil(room));
				else this->Fail(p.line[i], both_tracks ? "Too close to another track. Keep at least 4.2 m between them." : "Too close to another %s. Keep further away from it, or join it.", e.kind == Kind::Road ? "road" : e.kind == Kind::Canal ? "canal" : "track");
			}
		}
		/* A short piece of ground between two bridges becomes bridge as well. */
		for (int i = 1, from = -1; i <= this->Last(); i++) {
			if (p.state[i - 1] == 1 && p.state[i] == 0) from = i;
			if (from > 0 && p.state[i] == 1) { if (i - from < 8) for (int k = from; k < i; k++) p.state[k] = 1; from = -1; }
		}
		if (this->around) for (int i = 0; i <= this->Last(); i++) if (const char *what = p.state[size_t(i)] == 3 ? nullptr : this->around->InTheWay(p.line[i], this->rules.side + 0.2)) {
			p.state[i] = 2;
			this->Fail(p.line[i], "%s is in the way. Go around it.", what);
		}
		/* The edge of a platform is 1.7 m beside the middle of its track. */
		if (this->around) for (int i = 0; i <= this->Last(); i++) if (p.state[i] != 3 && this->around->OnStation(p.line[i], p.draft.kind != Kind::Track ? this->rules.side : 1.5)) {
			p.state[i] = 2;
			this->Fail(p.line[i], "A station is in the way. Go around it.");
		}
		for (const House &h : this->houses) {
			if (h.p.x < x0 - 20 || h.p.x > x1 + 20 || h.p.y < y0 - 20 || h.p.y > y1 + 20) continue;
			for (int i = 0; i <= this->Last(); i++) {
				if (p.state[i] == 3 || (p.line[i].XY() - h.p.XY()).Length() > this->rules.side + (h.kind == 3 ? 7.5 : 6) || p.line[i].z > h.p.z + 16) continue;
				p.state[i] = 2;
				this->Fail(h.p, "A house is in the way. Go around it, or remove the house first.");
			}
		}
	}

	/** Two tunnels begin beside each other: with one wall together, or far enough apart for a wall each. */
	void CheckMouths()
	{
		Plan &p = this->plan;
		for (int i = 0; i < this->Last(); i++) {
			if ((p.state[size_t(i)] == 3) == (p.state[size_t(i) + 1] == 3)) continue;
			const Vec2 at = (p.line[size_t(i)].XY() + p.line[size_t(i) + 1].XY()) * 0.5, way = (p.line[size_t(i) + 1].XY() - p.line[size_t(i)].XY()).Unit();
			const Vec2 far{MOUTHS_APART + 2, MOUTHS_APART + 2};
			for (const Mouth &m : MouthsIn(this->net, at - far, at + far)) {
				const double aside = (m.p.XY() - at).Length();
				if (aside < MOUTHS_TOGETHER || aside > MOUTHS_APART || std::abs(m.p.z - p.line[size_t(i)].z) > 8 || std::abs(m.in.Dot(way)) < 0.7) continue;
				p.state[size_t(i)] = 2;
				this->Fail(p.line[size_t(i)], "Two tunnels begin %.0f m from each other. Lay them within %.0f m, or at least %.0f m apart.", aside, MOUTHS_TOGETHER, MOUTHS_APART);
				return;
			}
		}
	}

	void ChooseBridge()
	{
		Plan &p = this->plan;
		const int32_t year = this->around ? this->around->year : 1930;
		if (p.draft.rail != Rail::Plain) {
			const RailSpec &rail = SpecOf(p.draft.rail);
			if (this->Road() || this->Canal()) this->Fail(p.line.front(), this->Road() ? "A road has no rails." : "A canal has no rails.");
			else if (rail.from == 0) this->Fail(p.line.front(), "%s is not possible yet.", rail.name);
			else if (year < rail.from) this->Fail(p.line.front(), "%s: not before %d.", rail.name, int(rail.from));
		}
		if (this->Road()) {
			const RoadSpec &road = SpecOf(p.draft.road);
			if (year < road.from) this->Fail(p.line.front(), "%s: not before %d.", road.name, int(road.from));
			if (p.draft.tram && year < SpecOf(RoadKind::Tramway).from) this->Fail(p.line.front(), "Rails for trams: not before %d.", int(SpecOf(RoadKind::Tramway).from));
			if (p.draft.tram && p.draft.road == RoadKind::Highway) this->Fail(p.line.front(), "Trams cannot use a highway.");
			if (p.draft.tram && road.path) this->Fail(p.line.front(), "Trams cannot use a path.");
			/* Nobody walks over a highway. */
			auto mixed = [&](uint32_t id, Vec3 where) { const RoadKind other = this->net.GetEdge(id)->road; if ((road.path && other == RoadKind::Highway) || (p.draft.road == RoadKind::Highway && SpecOf(other).path)) this->Fail(where, "A path and a highway cannot meet. Use a bridge or a tunnel."); };
			for (const Snap &snap : {p.a, p.b}) { if (snap.type == Snap::OnEdge) mixed(snap.id, snap.p); if (snap.type == Snap::AtNode) for (uint32_t id : this->net.GetNode(snap.id)->edges) mixed(id, snap.p); }
			for (const Cross &c : this->crosses) if (c.level && this->net.GetEdge(c.edge)->kind == Kind::Road) mixed(c.edge, this->Point(c.s));
		} else if (p.draft.road != RoadKind::Street || p.draft.one_way || p.draft.tram) this->Fail(p.line.front(), "Only roads have a kind of road.");
		int from = -1;
		Vec3 top = p.line.front();
		for (int i = 0; i <= this->Last(); i++) {
			if (p.state[i] == 3) p.tunnel_length += this->spacing;
			if (p.state[i] != 1) { from = -1; continue; }
			if (from < 0) from = i;
			p.bridge_length = std::max(p.bridge_length, (i - from + 1) * this->spacing);
			if (double high = p.line[i].z - this->rules.drop - p.ground[i]; high > p.bridge_height) { p.bridge_height = high; top = p.line[i]; }
		}
		if (p.bridge_length == 0) return;
		std::vector<uint8_t> beds;
		for (uint8_t state : p.state) beds.push_back(state == 1);
		const double room = RoomBeside(this->net, DeckHalf(p.draft.kind, p.draft.road), p.line, beds);
		/* What goes on from a bridge looks like it, where that is possible. */
		BridgeKind like = BridgeKind::Auto;
		for (const Snap &snap : {p.a, p.b}) for (uint32_t id : snap.type == Snap::AtNode ? this->net.GetNode(snap.id)->edges : snap.type == Snap::OnEdge ? std::vector<uint32_t>{snap.id} : std::vector<uint32_t>{}) {
			const Edge &e = *this->net.GetEdge(id);
			if (like == BridgeKind::Auto && !this->Canal() && e.OnBridge(snap.type == Snap::OnEdge ? snap.s : e.a == snap.id ? 0 : e.Length()) && Unfit(e.bridge_kind, year, p.bridge_length, p.bridge_height, room).empty()) like = e.bridge_kind;
		}
		p.bridge = p.draft.bridge == BridgeKind::Auto && like != BridgeKind::Auto ? like : p.draft.bridge == BridgeKind::Auto ? this->Canal() ? Aqueduct(year, p.bridge_length, p.bridge_height, room) : BestBridge(year, p.bridge_length, p.bridge_height, room, p.draft.rail) : p.draft.bridge;
		if (p.draft.opens && !this->Canal()) {
			/* The cheapest one that can open and is not slow. */
			if (p.draft.bridge == BridgeKind::Auto) p.bridge = BestBridge(year, p.bridge_length, p.bridge_height, std::min(room, 0.0));
			if (p.bridge != BridgeKind::Auto && !CanOpen(p.bridge)) this->Fail(top, "%s cannot open for ships. Choose girders, beams, stone or timber.", SpecOf(p.bridge).name);
		}
		if (this->Canal() && p.bridge != BridgeKind::Auto && !SpecOf(p.bridge).water) this->Fail(top, "Water is too heavy for this kind of bridge. Stone, iron, steel lattice or concrete can carry it.");
		if (p.bridge == BridgeKind::Auto && room < 0) { p.bridge = BridgeKind::Stone; this->Fail(top, "%s", Unfit(p.bridge, year, 0, 0, room).c_str()); }
		if (p.bridge == BridgeKind::Auto) { p.bridge = BridgeKind::Stone; if (const int32_t longest = this->Longest(room); !this->Canal() && p.bridge_length > longest + 0.5) this->Fail(top, "No bridge of this time is %.0f m long. Build it in pieces of at most %d m.", p.bridge_length, int(longest)); else this->Fail(top, "No bridge of this time is %.0f m long and %.0f m high.", p.bridge_length, p.bridge_height); }
		if (std::string no = Unfit(p.bridge, year, p.bridge_length, p.bridge_height, room); !no.empty()) this->Fail(top, "%s", no.c_str());
		p.speed = std::min(p.speed, SpecOf(p.bridge).speed / 3.6);
	}

	void Price()
	{
		Plan &p = this->plan;
		double metres = 0, high = 0, earth = 0, deep = 0;
		/* Each metre of a long tunnel costs more: twice as much at 1,500 m. */
		for (int i = 0, from = -1; i <= this->Last() + 1; i++) {
			const bool in = i <= this->Last() && p.state[i] == 3;
			if (in && from < 0) from = i;
			if (!in && from >= 0) { double l = (i - from) * this->spacing; deep += l * (1 + l / 1500); from = -1; }
		}
		for (int i = 0; i < this->Last(); i++) {
			if (p.state[i] == 3) continue;
			/* Pillars cost more than the part above them. A bridge of 8 m has the normal price. */
			if (p.state[i] == 1) { high += this->spacing * (0.68 + 0.04 * std::max(0.0, p.line[i].z - p.ground[i])); continue; }
			if (p.state[i] == 4) { metres += this->spacing / 4; continue; } // Only dredging.
			double h = std::abs(p.line[i].z - this->rules.drop - p.ground[i]);
			metres += this->spacing;
			/* The flat part, and a bank of 1 : 1.5 on both sides. */
			earth += this->spacing * (2 * this->rules.flat * EarthPrice(h) + 3 * EARTH_PRICE * (h * h / 2 + h * h * h * h / (12 * EARTH_TWICE * EARTH_TWICE)));
		}
		p.cost = std::llround(metres) * this->rules.price + std::llround(high) * this->rules.bridge / 1000 * SpecOf(p.bridge).price + std::llround(deep) * this->rules.bridge / 100 * 170 + std::llround(p.length) * (SpecOf(p.draft.rail).extra + (this->Road() && p.draft.tram && p.draft.road != RoadKind::Tramway ? TRAM_PRICE : 0)) + std::llround(earth);
		for (const Lock &l : p.locks) p.cost += LOCK_PRICE + std::llround((l.High() - l.Low()) * double(LOCK_METRE));
		for (const Leaf &l : p.leaves) p.cost += tune::LEAF_PRICE + std::llround(l.half * 2) * tune::LEAF_METRE;
		if (!this->around) return;
		/* Marsh, rock and fields cost more than grass. */
		double extra = 0;
		for (int i = 0; i < this->Last(); i++) if (p.state[i] == 0 || p.state[i] == 2) extra += this->spacing * (GroundCost(this->around->map->GroundAt(p.line[i].x, p.line[i].y, p.ground[i])) - 1);
		p.cost += std::llround(extra * double(this->rules.price));
		std::vector<Vec2> line;
		for (int i = 0; i <= this->Last(); i++) if (p.state[i] != 3) line.push_back(p.line[i].XY());
		p.trees = this->around->woods->CountAlong(line, this->rules.flat + 3);
		p.cost += p.trees * TREE_PRICE;
		p.cost = p.cost / 1000 * this->around->rate / 1000;
	}

	/** Makes the network as it will be. */
	void Make()
	{
		Plan &p = this->plan;
		p.after = std::make_shared<Network>(this->net);
		Network &net = *p.after;
		/* Divide the edges that this line joins or crosses. */
		struct Cut { double s; double at; };
		std::map<uint32_t, std::vector<Cut>> cuts; // For each edge: place on it, and place on the new line.
		if (p.a.type == Snap::OnEdge) cuts[p.a.id].push_back({p.a.s, 0});
		if (p.b.type == Snap::OnEdge) cuts[p.b.id].push_back({p.b.s, p.length});
		for (const Cross &c : this->crosses) if (c.level && p.draft.kind != Kind::Track && this->net.GetEdge(c.edge)->kind == p.draft.kind) cuts[c.edge].push_back({c.other, c.s});
		std::map<double, uint32_t> stops; // Nodes along the new line.
		for (auto &[id, list] : cuts) {
			std::sort(list.begin(), list.end(), [](const Cut &a, const Cut &b) { return a.s < b.s; });
			for (size_t i = 1; i < list.size(); i++) if (list[i].s - list[i - 1].s < this->rules.shortest) { this->Fail(this->Point(list[i].at), "Two crossings would be too close together. Cross a little further on, or begin and end on one of them."); return; }
			std::vector<double> at;
			for (const Cut &c : list) at.push_back(c.s);
			std::vector<uint32_t> made;
			net.Split(id, at, made, p.split[id]);
			for (size_t i = 0; i < list.size(); i++) stops[list[i].at] = made[i];
		}
		if (!stops.contains(0)) stops[0] = p.a.type ? p.a.id : net.AddNode(p.line.front());
		if (!stops.contains(p.length)) stops[p.length] = p.b.type ? p.b.id : net.AddNode(p.line.back());

		for (auto a = stops.begin(), b = std::next(a); b != stops.end(); a = b++) {
			double from = a->first, to = b->first;
			int count = PointsFor(to - from);
			std::vector<double> z;
			std::vector<uint8_t> bridge;
			for (int k = 0; k < count; k++) {
				double f = std::clamp(Lerp(from, to, double(k) / (count - 1)) / this->spacing, 0.0, double(this->Last()));
				int i = std::min(int(f), this->Last() - 1);
				z.push_back(Lerp(p.line[i].z, p.line[i + 1].z, f - i));
				const uint8_t state = p.state[size_t(f + 0.5)];
				bridge.push_back(uint8_t(state == 1 ? Bed::Bridge : state == 3 ? Bed::Tunnel : state == 4 ? Bed::Water : Bed::Ground));
			}
			z.front() = net.GetNode(a->second)->p.z;
			z.back() = net.GetNode(b->second)->p.z;
			uint32_t id = net.AddEdge(p.draft.kind, a->second, b->second, p.path.Part(from, to), z, bridge, this->around ? this->around->company : 0);
			{
				auto e = std::make_shared<Edge>(*net.GetEdge(id));
				e->rail = p.draft.rail;
				for (const Lock &l : p.locks) if (l.s > from && l.s < to) { e->locks.push_back(l); e->locks.back().s -= from; e->locks.back().id = id * 64 + uint32_t(e->locks.size()); }
				if (!e->locks.empty()) for (size_t k = 0; k < e->z.size(); k++) e->z[k] = e->Z(double(k) * e->Spacing());
				for (const Leaf &l : p.leaves) if (l.s > from && l.s < to) { e->leaves.push_back(l); e->leaves.back().s -= from; e->leaves.back().id = id * 64 + uint32_t(e->leaves.size()); }
				if (this->Road()) { e->road = p.draft.road; e->one_way = p.draft.one_way; e->tram = p.draft.tram; }
				if (std::find(bridge.begin(), bridge.end(), uint8_t(Bed::Bridge)) != bridge.end()) e->bridge_kind = p.bridge;
				if (this->Road()) for (const Cross &c : this->crosses) if (c.level && c.s > from && c.s < to && this->net.GetEdge(c.edge)->kind == Kind::Track) e->crossings.push_back(c.s - from);
				net.Replace(e);
			}
			p.fresh.push_back(id);
		}
		if (this->Road()) {
			for (auto &[s, node] : stops) {
				p.touched.push_back(node);
				if (!UpdateCuts(net, node)) { this->Fail(net.GetNode(node)->p, "There is not enough room for this crossing. Leave more space to the next one."); return; }
				if (!SoundCrossing(net, node)) this->Fail(net.GetNode(node)->p, "These roads are too close beside each other for a crossing. Choose a wider angle.");
				/* Its roads lie on one deck, or all on the ground. */
				if (!OneBed(net, node)) this->Fail(net.GetNode(node)->p, "A bridge or a tunnel begins too close to this crossing. Keep more room between them.");
			}
		} else {
			for (const Cross &c : this->crosses) {
				if (!c.level || this->net.GetEdge(c.edge)->kind != Kind::Road) continue;
				auto e = std::make_shared<Edge>(*net.GetEdge(c.edge));
				if (c.other < e->cut_a + 5 || c.other > e->Length() - e->cut_b - 5) this->Fail(this->Point(c.s), "Too close to a crossing of roads.");
				e->crossings.push_back(c.other);
				net.Replace(e);
			}
		}
		for (uint32_t id : p.fresh) for (double s : net.GetEdge(id)->crossings) {
			const Edge &e = *net.GetEdge(id);
			if (s < e.cut_a + 5 || s > e.Length() - e.cut_b - 5) this->Fail(e.At(s), "The track is too close to a crossing of roads.");
		}
	}

	Plan Run()
	{
		Plan &p = this->plan;
		if (!this->FindPath()) return std::move(p);
		p.length = p.path.length;
		if (p.draft.slip && (this->Road() || p.length > 120 || !p.a.type || !p.b.type)) this->Fail({p.path.At(0).x, p.path.At(0).y, 0}, "Such a curve is only possible where two tracks cross.");
		int count = PointsFor(p.length);
		this->spacing = p.length / (count - 1);
		for (Vec2 q : p.path.Points(count)) {
			p.line.push_back({q.x, q.y, 0});
			Vec2 edge = this->land.Reach() - Vec2{40, 40};
			if (std::abs(q.x) > edge.x || std::abs(q.y) > edge.y) { this->Fail({q.x, q.y, 0}, "This is too close to the edge of the map."); q = {std::clamp(q.x, -edge.x, edge.x), std::clamp(q.y, -edge.y, edge.y)}; }
			double z = this->land.Sample(int(std::lround(q.x)), int(std::lround(q.y)));
			if (this->around && this->around->strips) for (const WallBed &b : *this->around->strips) if (double level; b.Holds(q, level)) z = level;
			p.ground.push_back(z);
			this->AddWater(q);
		}
		/* Bridges on a new map begin a little before the water, so their banks stay out of it. */
		if (this->land.Map()) {
			std::vector<uint8_t> water = this->wet;
			std::vector<double> low = this->lowest;
			for (int i = 0; i < count; i++) for (int k = std::max(0, i - 2); k <= std::min(count - 1, i + 2); k++) this->wet[i] |= water[k];
			for (int i = 0; i < count; i++) for (int k = std::max(0, i - 6); k <= std::min(count - 1, i + 6); k++) this->lowest[i] = std::max(this->lowest[i], low[k]);
		}
		p.state.assign(count, 0);
		if (p.length > 3000) this->Fail(p.line.back(), "Too long for one part. Build at most 3 km at once.");
		this->FindCrosses();
		this->FindHeights();
		this->CheckGround();
		this->FindLeaves();
		this->CheckCrosses();
		this->CheckShape();
		this->CheckNeighbours();
		for (const Snap *snap : {&p.a, &p.b}) if (snap->type && !this->Road() && !this->Canal()) {
			const Edge *e = this->net.GetEdge(snap->type == Snap::OnEdge ? snap->id : this->net.GetNode(snap->id)->edges[0]);
			if (this->Foreign(*e) && !this->around->hosts.contains(e->owner)) this->Fail(snap->p, "This track belongs to another company. Ask them to let your trains in.");
		}
		this->CheckMouths();
		this->ChooseBridge();
		this->Price();
		if (p.problem.empty()) this->Make();
		if (p.problem.empty() && this->around && this->around->layout) {
			p.layout = p.split.empty() ? this->around->layout : FollowSplit(this->around->layout, this->net, *p.after, p.split);
			if (!p.layout) this->Fail(p.line[p.line.size() / 2], "A switch or crossing cannot lie beside a platform or a stop.");
		}
		if (p.problem.empty() && this->around && this->around->rails) {
			p.rails = FollowSplit(this->around->rails, *p.after, p.split);
			if (!p.rails) this->Fail(p.line[p.line.size() / 2], "There is a signal, a waypoint or a depot in the way.");
		}
		if (p.problem.empty() && this->around && this->around->streets) {
			p.streets = FollowSplit(this->around->streets, *p.after, p.split);
			if (!p.streets) this->Fail(p.line[p.line.size() / 2], "This crossing would lie in front of the gate of a depot.");
		}
		p.ok = p.problem.empty();
		if (!p.ok) { p.after = nullptr; p.fresh.clear(); p.touched.clear(); p.split.clear(); p.layout = nullptr; p.rails = nullptr; p.streets = nullptr; }
		return std::move(p);
	}
};

} // namespace

std::vector<Plan> MakePlans(const Terrain &land, const Network &net, const std::vector<House> &houses, const std::vector<Draft> &drafts, const Surroundings *around)
{
	std::vector<Plan> out;
	Surroundings now;
	if (around) now = *around;
	for (const Draft &d : drafts) {
		const Network &old = out.empty() ? net : *out.back().after;
		out.push_back(MakePlan(land, old, houses, d, around ? &now : nullptr));
		if (!out.back().ok) break;
		if (around && out.back().layout) now.layout = out.back().layout;
		if (around && out.back().rails) now.rails = out.back().rails;
		if (around && out.back().streets) now.streets = out.back().streets;
	}
	return out;
}

Draft OtherHalf(const Plan &first, bool left_hand)
{
	Draft d;
	d.kind = Kind::Road;
	d.road = first.draft.road; d.bridge = first.draft.bridge; d.wish = first.draft.wish; d.steady = first.draft.steady; // It climbs over the same things.
	d.beside = Draft::Beside::Parallel;
	if (first.line.empty()) return d;
	auto mm = [](double metres) { return int32_t(std::llround(metres * 1000)); };
	d.ax = mm(first.line.front().x); d.ay = mm(first.line.front().y); d.bx = mm(first.line.back().x); d.by = mm(first.line.back().y);
	d.one_way = first.draft.one_way < 0 ? 1 : -1;
	/* Who comes towards you drives on your left where people drive on the right. */
	d.apart = HIGHWAY_APART * (first.draft.one_way < 0 ? -1 : 1) * (left_hand ? -1 : 1);
	return d;
}

std::vector<Draft> SlipsAt(const Network &net, Vec2 p, bool both, std::string &problem)
{
	problem = "Two tracks must cross here at the same height.";
	std::vector<uint32_t> near = net.Near(p.x - 15, p.y - 15, p.x + 15, p.y + 15);
	std::erase_if(near, [&](uint32_t id) { return net.GetEdge(id)->kind != Kind::Track; });
	const Edge *one = nullptr, *other = nullptr;
	double s = 0, t = 0, best = 15;
	for (size_t i = 0; i < near.size(); i++) for (size_t j = i + 1; j < near.size(); j++) {
		const Edge &a = *net.GetEdge(near[i]), &b = *net.GetEdge(near[j]);
		for (size_t k = 0; k + 1 < a.line.size(); k++) {
			if ((a.line[k] - p).Length() > 20) continue;
			for (size_t l = 0; l + 1 < b.line.size(); l++) {
				const Vec2 d = a.line[k + 1] - a.line[k], f = b.line[l + 1] - b.line[l], off = b.line[l] - a.line[k];
				const double det = d.Cross(f);
				if (std::abs(det) < 1e-9) continue;
				const double u = off.Cross(f) / det, v = off.Cross(d) / det;
				if (u < 0 || u >= 1 || v < 0 || v >= 1) continue;
				const double far = (a.line[k] + d * u - p).Length(), sa = (double(k) + u) * a.Spacing(), sb = (double(l) + v) * b.Spacing();
				if (far < best && std::abs(a.Z(sa) - b.Z(sb)) < 0.5) { best = far; one = &a; other = &b; s = sa; t = sb; }
			}
		}
	}
	if (!one) return {};
	const double same = one->path.Direction(s).Dot(other->path.Direction(t)) > 0 ? 1 : -1;
	const double angle = Acos(std::clamp(one->path.Direction(s).Dot(other->path.Direction(t) * same), -1.0, 1.0)), half = angle / 2;
	if (angle > 0.9) { problem = "These tracks cross at too wide an angle for a curve between them."; return {}; }
	const double reach = std::max(12.0, 1.1 * RulesOf(Kind::Track).radius * Sin(half) / Cos(half));
	if (s < reach + 1 || s > one->Length() - reach - 1 || t < reach + 1 || t > other->Length() - reach - 1) { problem = "A switch is too close to this crossing."; return {}; }
	problem.clear();
	auto draft = [&](Vec2 a, Vec2 b) {
		Draft d;
		d.kind = Kind::Track; d.slip = true; d.rail = Carries(one->rail, other->rail) ? other->rail : one->rail;
		d.ax = int32_t(std::llround(a.x * 1000)); d.ay = int32_t(std::llround(a.y * 1000)); d.bx = int32_t(std::llround(b.x * 1000)); d.by = int32_t(std::llround(b.y * 1000));
		return d;
	};
	std::vector<Draft> out{draft(one->path.At(s - reach), other->path.At(t + same * reach))};
	if (both) out.push_back(draft(other->path.At(t - same * reach), one->path.At(s + reach)));
	return out;
}

Plan MakePlan(const Terrain &land, const Network &net, const std::vector<House> &houses, const Draft &draft, const Surroundings *around) { return Planner(land, net, houses, draft, around).Run(); }

} // namespace rv
