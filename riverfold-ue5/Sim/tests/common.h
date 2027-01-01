// Riverfold: what the tests share.
#pragma once
#include "rv/map.h"
#include "rv/surface.h"
#include "rv/world.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

using namespace rv;
static int failures = 0;
static void Check(bool ok, const std::string &what, double value = 0) { std::printf("%s  %s (%.4g)\n", ok ? "ok  " : "FAIL", what.c_str(), value); failures += !ok; }
static void Threads(int count, const std::function<void(int)> &work)
{
	if (count < 12) { for (int i = 0; i < count; i++) work(i); return; } // Making threads takes longer than a small piece of work. The game has threads that stay.
	std::atomic<int> next = 0;
	std::vector<std::thread> pool;
	for (int t = 0; t < 8; t++) pool.emplace_back([&] { for (int i; (i = next++) < count;) work(i); });
	for (std::thread &t : pool) t.join();
}
[[maybe_unused]] static void Serial(int count, const std::function<void(int)> &work) { for (int i = 0; i < count; i++) work(i); }
[[maybe_unused]] static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
/** How new maps are made. Tests that need a certain place, such as a river of the right width, stay on the land where it was found: see the end of CMakeLists.txt. */
[[maybe_unused]] static uint8_t LandRules() { const char *land = std::getenv("RV_LAND"); return land ? uint8_t(std::atoi(land)) : MapChoices::RULES; }
static constexpr uint32_t SEED = 20261226;
static int32_t Mm(double metres) { return int32_t(std::lround(metres * 1000)); }

static Command Line(Kind kind, Vec2 a, Vec2 b, double up_a = 0, double up_b = 0)
{
	Draft d;
	d.kind = kind; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y); d.a_up = Mm(up_a); d.b_up = Mm(up_b);
	return {1, Build{d}};
}

/** The area of the most folded triangle. */
static double Folded(const Surface &m, Vec3 &where)
{
	double smallest = 1e9;
	for (size_t i = 0; i < m.indices.size(); i += 3) {
		Vec3 a = m.vertices[m.indices[i]].p, b = m.vertices[m.indices[i + 1]].p, c = m.vertices[m.indices[i + 2]].p;
		double area = (b.XY() - a.XY()).Cross(c.XY() - a.XY());
		if (area < smallest) { smallest = area; where = a; }
	}
	return smallest;
}

/** Its water is level between the locks, deep enough, and does not run out over the sides. */
static bool SoundCanal(const World &w, const Edge &e, std::string &why)
{
	char text[200];
	auto bad = [&](const char *what, Vec3 p, double value) { std::snprintf(text, sizeof text, "%s at %.1f, %.1f: %.4f", what, p.x, p.y, value); why = text; return false; };
	double level = e.z.front();
	size_t next = 0;
	for (size_t i = 0; i < e.z.size(); i++) {
		const double s = double(i) * e.Spacing();
		while (next < e.locks.size() && s >= e.locks[next].Gate()) { if (std::abs(e.locks[next].a - level) > 1e-9 || e.locks[next].High() - e.locks[next].Low() > LOCK_RISE + 1e-6) return bad("a wrong lock", e.At(s), level); level = e.locks[next++].b; }
		if (std::abs(e.z[i] - level) > 1e-9) return bad("water that is not level", e.At(s), e.z[i] - level);
		if (e.bridge[i] == uint8_t(Bed::Bridge)) continue;
		const Vec2 side = e.path.Direction(s).Left();
		const Lock *lock = e.LockNear(s);
		for (double off : {-5.0, 0.0, 5.0}) {
			const Vec2 q = e.line[i] + side * (lock ? off * 0.6 : off);
			const double ground = w.land.Height(q.x, q.y), deep = level - ground;
			if (deep < (std::abs(off) > 1 ? 2.8 : 3.8)) return bad("a canal that is not deep enough", {q.x, q.y, ground}, deep);
			if (w.land.Water(q.x, q.y, ground) == Terrain::NO_WATER) return bad("a canal without water", {q.x, q.y, ground}, deep);
		}
		if (e.bridge[i] != uint8_t(Bed::Ground) || lock) continue;
		bool open = s < 45 || s > e.Length() - 45; // Where it joins other water.
		for (size_t k = i < 10 ? 0 : i - 10; k < std::min(e.bridge.size(), i + 11); k++) open |= e.bridge[k] != uint8_t(Bed::Ground);
		for (uint32_t id : w.Net()->Near(e.line[i].x - 30, e.line[i].y - 30, e.line[i].x + 30, e.line[i].y + 30)) open |= id != e.id && w.Net()->GetEdge(id)->kind == Kind::Canal;
		if (!open) for (double off : {-12.0, 12.0}) { const Vec2 q = e.line[i] + side * off; if (const double ground = w.land.Height(q.x, q.y); ground < level + 0.3) return bad("a canal without a bank", {q.x, q.y, ground}, ground - level); }
	}
	return true;
}

/** Everything that must hold for a network at any time. */
[[maybe_unused]] static bool Healthy(const World &w, std::string &why)
{
	NetworkPtr net = w.Net();
	char text[200];
	auto bad = [&](const char *what, Vec3 p, double value) { std::snprintf(text, sizeof text, "%s at %.1f, %.1f: %.4f", what, p.x, p.y, value); why = text; return false; };
	for (const EdgePtr &e : net->edges) {
		if (!e) continue;
		const Rules &rules = RulesOf(*e);
		const Node *a = net->GetNode(e->a), *b = net->GetNode(e->b);
		if (!a || !b) return bad("no node", e->At(0), e->id);
		if (e->kind == Kind::Canal) { if (!SoundCanal(w, *e, why)) return false; }
		double off = std::max((a->p.XY() - e->path.At(0)).Length(), (b->p.XY() - e->path.At(e->Length())).Length());
		if (off > 0.002) return bad("the end is not at the node", a->p, off);
		off = std::max(std::abs(a->p.z - e->z.front()), std::abs(b->p.z - e->z.back()));
		if (off > 1e-9) return bad("the end is not at the height of the node", a->p, off);
		if (e->path.SmallestRadius() < rules.radius - 0.02) return bad("bend too tight", a->p, e->path.SmallestRadius());
		if (e->kind == Kind::Canal) continue;
		for (size_t i = 0; i + 1 < e->z.size(); i++) {
			double grade = std::abs(e->z[i + 1] - e->z[i]) / e->Spacing();
			if (grade > rules.grade * 1.35) return bad("too steep", e->At(i * e->Spacing()), grade);
		}
		for (size_t i = 0; i < e->line.size(); i++) if (e->bridge[i] == uint8_t(Bed::Tunnel)) {
			double above = w.land.Height(e->line[i].x, e->line[i].y) - e->z[i];
			const bool mouth = i == 0 || i + 1 == e->bridge.size() || e->bridge[i - 1] != e->bridge[i] || e->bridge[i + 1] != e->bridge[i]; // The hill begins beside it. At an end the next piece can be the open one.
			/* At a mouth in a steep hill the edge of the cutting lies between two metres of land, so look a little further in too. */
			if (mouth) for (double in : {-3.0, -1.5, 1.5, 3.0}) if (const double s = double(i) * e->Spacing() + in; e->InTunnel(s)) { const Vec2 q = e->path.At(s); above = std::max(above, w.land.Height(q.x, q.y) - e->Z(s)); }
			if (above < (mouth ? 2.5 : 5)) return bad("a tunnel without ground above it", e->At(i * e->Spacing()), above);
		}
		for (size_t i = 0; i < e->line.size(); i++) if (!e->bridge[i]) {
			/* On a crossing the surface is checked below. */
			if (e->kind == Kind::Road && (i * e->Spacing() < e->cut_a || i * e->Spacing() > e->Length() - e->cut_b)) continue;
			double under = e->z[i] - w.land.Height(e->line[i].x, e->line[i].y);
			const bool mouth = i + 1 < e->bridge.size() && (e->bridge[i + 1] == uint8_t(Bed::Tunnel) || (i > 0 && e->bridge[i - 1] == uint8_t(Bed::Tunnel))); // The hill begins there.
			/* The same as above, seen from the other side: after a town has put a crossing in this road, its points lie up to a metre further on. */
			if (mouth) for (double out : {-1.5, 1.5}) if (const double s = double(i) * e->Spacing() + out; s > 0 && s < e->Length() && e->On(s) == Bed::Ground) { const Vec2 q = e->path.At(s); under = std::max(under, e->Z(s) - w.land.Height(q.x, q.y)); }
			if (under < (mouth ? -0.3 : e->kind == Kind::Road ? 0.05 : 0.15)) return bad("land above the line", e->At(i * e->Spacing()), under);
			bool end = false; // The land ends beside a bridge.
			for (size_t k = i < 2 ? 0 : i - 2; k < std::min(e->bridge.size(), i + 3); k++) end |= e->bridge[k] != 0;
			for (uint32_t node : {e->a, e->b}) if (node == e->a ? i < 3 : i + 3 >= e->line.size()) for (uint32_t id : net->GetNode(node)->edges) { const Edge &o = *net->GetEdge(id); for (size_t k = 0; k < std::min<size_t>(3, o.bridge.size()); k++) end |= o.bridge[o.a == node ? k : o.bridge.size() - 1 - k] != 0; }
			double water = w.land.Water(e->line[i].x, e->line[i].y, w.land.Height(e->line[i].x, e->line[i].y));
			if (w.Map() && water > e->z[i]) return bad("a road or track under water", e->At(i * e->Spacing()), water - e->z[i]);
			if (under > 1.6 && !end) return bad("no land below the line", e->At(i * e->Spacing()), under);
		}
	}
	for (const EdgePtr &e : net->edges) if (e && e->kind == Kind::Track) for (size_t i = 0; i < e->line.size(); i++) for (uint32_t id : net->Near(e->line[i].x - 1, e->line[i].y - 1, e->line[i].x + 1, e->line[i].y + 1)) {
		const Edge &o = *net->GetEdge(id);
		if (id <= e->id || o.kind != Kind::Track) continue;
		const Hit h = NearestOf(o, e->line[i]);
		if (const double up = std::abs(o.Z(h.s) - e->z[i]); h.distance < 0.9 && up > 0.6 && up < 4) return bad("a track hangs just above another one", e->At(i * e->Spacing()), up);
	}
	for (const NodePtr &n : net->nodes) {
		if (!n) continue;
		bool track = net->GetEdge(n->edges[0])->kind == Kind::Track;
		/* On a railway each line goes on smoothly in at least one other line. */
		if (track && n->edges.size() > 1) for (uint32_t id : n->edges) {
			double best = 0; // After removing something, two lines may leave in the same direction.
			for (uint32_t other : n->edges) if (other != id) best = std::max(best, std::abs(net->GetEdge(id)->Away(n->id).Dot(net->GetEdge(other)->Away(n->id))));
			if (best < 0.9999) return bad("a corner in the rails", n->p, best);
		}
	}
	RoadSurface s;
	for (const EdgePtr &e : net->edges) if (e && e->kind == Kind::Road) AddRoad(s, *e);
	for (const NodePtr &n : net->nodes) if (n) AddCrossing(s, *net, n->id);
	for (const Surface *m : {&s.asphalt, &s.pavement, &s.verge}) { Vec3 at; double area = Folded(*m, at); if (area < -0.02) return bad(m == &s.asphalt ? "folded asphalt" : m == &s.verge ? "folded verge" : "folded pavement", at, area); }
	for (const Vertex &v : s.asphalt.vertices) {
		double d = v.p.z - w.land.Height(v.p.x, v.p.y);
		if (d < 0.03) {
			bool tunnel = false;
			for (uint32_t id : net->Near(v.p.x - 8, v.p.y - 8, v.p.x + 8, v.p.y + 8)) { const Edge &e = *net->GetEdge(id); for (size_t i = 0; i < e.line.size(); i++) tunnel |= e.bridge[i] == uint8_t(Bed::Tunnel) && std::abs(e.z[i] - v.p.z) < 1.5 && (e.line[i] - v.p.XY()).Length() < RulesOf(e).side + 2.6; }
			if (tunnel) continue;
		}
		if (d < 0.03) return bad("land comes through the asphalt", v.p, d);
	}
	return true;
}

/** Draws wildly, as a player might, near the town and in other places. The same seed always gives the same commands. */
[[maybe_unused]] static Command Wild(const World &w, Random &r, Vec2 middle, double size)
{
	auto number = [&](double from, double to) { return from + (to - from) * (r.Below(100001) / 100000.0); };
	auto place = [&](Kind kind) {
		double x = number(-size, size);
		double y = number(-size, size);
		Vec2 p = middle + Vec2{x, y};
		/* Often start or end on something that exists. */
		if (r.Below(100) < 65) if (Hit h = w.Net()->Nearest(p, size * 0.4, kind); h.edge) {
			const Edge &e = *w.Net()->GetEdge(h.edge);
			if (r.Below(2)) return e.path.At(r.Below(2) ? 0 : e.Length());
			return e.path.At(h.s);
		}
		return p;
	};
	uint32_t what = r.Below(100);
	if (what < 88) {
		Kind kind = what < 50 ? Kind::Road : Kind::Track;
		Vec2 a = place(kind);
		Vec2 b;
		if (r.Below(100) < 40) b = place(kind);
		else { double turn = number(0, 6.28); double far = number(20, kind == Kind::Road ? 260 : 420); b = a + Vec2{Cos(turn), Sin(turn)} * far; }
		double up_a = r.Below(4) ? 0 : number(-3, 12);
		double up_b = r.Below(4) ? 0 : number(-3, 12);
		Command line = Line(kind, a, b, up_a, up_b);
		Draft &d = std::get<Build>(line.what).draft;
		const uint32_t how = r.Below(24);
		if (how < 6) { d.steady = how < 4; d.wish = Draft::Wish(how % 3); if (how == 5) d.a_up = -12000; }
		if (how == 7) d.bridge = BridgeKind(r.Below(int(BridgeKind::COUNT)));
		if (how == 8 && kind == Kind::Track) d.rail = Rail::Electric;
		if (how >= 20 && kind == Kind::Track) { d.beside = Draft::Beside(1 + how % 2); d.apart = (r.Below(2) ? 1 : -1) * int32_t(4500 + r.Below(3000)); }
		return line;
	}
	if (what < 93) { Vec2 p = place(r.Below(2) ? Kind::Road : Kind::Track); return {1, Remove{Mm(p.x), Mm(p.y)}}; }
	if (what < 95) { Vec2 p = place(Kind::Track); return {1, PlaceTrain{Mm(p.x), Mm(p.y)}}; }
	if (what < 96) { if (r.Below(3) == 0) return {1, Redo{}}; return {1, Undo{}}; }
	if (what < 97) {
		Vec2 p = place(Kind::Track);
		if (r.Below(2)) return {1, NewBridge{Mm(p.x), Mm(p.y), BridgeKind(1 + r.Below(int(BridgeKind::COUNT) - 1))}};
		return {1, ChangeRail{Mm(p.x), Mm(p.y), Mm(p.x + 200), Mm(p.y + 100), Rail(r.Below(2))}};
	}
	Vec2 p = place(Kind::Road);
	Brush brush = Brush(r.Below(4));
	double radius = number(20, 90);
	return {1, Sculpt{brush, Mm(p.x), Mm(p.y), Mm(radius), 1000, 50000, 20000, 0}};
}
