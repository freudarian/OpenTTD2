// Riverfold: what is in the way of a building, as areas for the picture. See hinder.h.
#include "rv/hinder.h"
#include "rv/harbour.h"
#include "rv/rails.h"
#include "rv/station.h"
#include "rv/streets.h"
#include "rv/tuning.h"

namespace rv {

using namespace tune;

static constexpr size_t REDS_MOST = 200; ///< Areas of one plan. The largest ones stay.

bool Reds::Spot(Vec3 p, Vec2 along, double deep, double wide, Why why)
{
	if (!this->on) return false;
	const Vec2 across = along.Left();
	/* Places come row by row, so the last strips are the neighbours. */
	for (size_t n = 0; n < std::min<size_t>(4, this->strips.size()); n++) {
		Strip &s = this->strips[this->strips.size() - 1 - n];
		if (s.why != why || s.rows > 1 || s.along.Dot(along) < 0.9999 || std::abs(s.deep - deep) > 0.01) continue;
		const Vec2 d = p.XY() - s.p.XY();
		const double x = d.Dot(s.across);
		if (std::abs(d.Dot(s.along)) > 0.1 || x < s.from - wide - 0.1 || x > s.to + wide + 0.1) continue;
		s.from = std::min(s.from, x); s.to = std::max(s.to, x);
		return true;
	}
	this->strips.push_back({p, along, across, deep, wide, 0, 0, 1, why});
	return true;
}

bool Reds::Box(Vec3 middle, Vec2 way, double wide, double deep, double high, Why why)
{
	if (!this->on) return false;
	Outline o = Outline::Of(middle.XY(), way, wide, deep, middle.z);
	for (const Hindrance &h : this->made) if (h.why == why && h.corners.size() == o.corners.size() && (h.corners[0].XY() - o.corners[0].XY()).Length() < 0.01) return true;
	this->made.push_back({why, std::move(o.corners), high});
	return true;
}

bool Reds::House(const Building &b) { return this->Box(b.p, b.Front(), b.width, b.depth, 4 + 3.3 * b.floors, Why::House); }
bool Reds::House(const rv::House &h) { return this->Box(h.p, {Cos(h.turn), Sin(h.turn)}, 12 * h.size, 12 * h.size, 9, Why::House); }

bool Reds::Line(const Edge &e, size_t i)
{
	if (!this->on) return false;
	for (Piece &l : this->lines) if (l.edge == &e && i + 1 >= l.from && i <= l.to + 1) { l.from = std::min(l.from, i); l.to = std::max(l.to, i); return true; }
	this->lines.push_back({&e, i, i});
	return true;
}

bool Reds::Site(const WorksSite &s)
{
	double high = 8;
	for (const WorksSite::Part &part : s.parts) high = std::max(high, part.height);
	return this->Box({s.Middle().x, s.Middle().y, s.parts.empty() ? 0 : s.parts.front().p.z}, Vec2{Cos(s.turn), Sin(s.turn)}.Left(), SpecOf(s.kind).half_width * 2.0, SpecOf(s.kind).half_depth * 2.0, high, Why::Works);
}

/** The same order as Surroundings::InTheWay. */
bool Reds::Thing(const Surroundings &around, Vec3 at, double room, Vec2 along, double deep, double wide)
{
	if (!this->on) return false;
	const Vec2 p = at.XY();
	/* Most places of a large plan hit something that an earlier one has found. */
	for (size_t n = this->made.size(); n-- > 0;) if (const Hindrance &h = this->made[n]; h.high > 0) {
		if (const Vec2 d = p - h.corners[0].XY(); d.Dot(d) > 4 * LONGEST * LONGEST) continue;
		const Vec2 m = (h.corners[0].XY() + h.corners[2].XY()) * 0.5, u = h.corners[1].XY() - h.corners[0].XY(), v = h.corners[2].XY() - h.corners[1].XY();
		if (std::abs((p - m).Dot(u.Unit())) < u.Length() / 2 && std::abs((p - m).Dot(v.Unit())) < v.Length() / 2) return true;
	}
	if (around.buildings) for (const BuildingPtr &b : around.buildings->Near(p - Vec2{LONGEST + room, LONGEST + room}, p + Vec2{LONGEST + room, LONGEST + room})) if (b->Closer(p, room) && at.z < b->p.z + 4 + 3.3 * b->floors) return this->House(*b);
	if (around.sites) for (const SitePtr &s : *around.sites) if (std::abs(s->x / 1000.0 - p.x) < 150 && std::abs(s->y / 1000.0 - p.y) < 150 && s->Distance(p) < room) return this->Site(*s);
	for (const SitePtr &s : around.heads) {
		const Vec2 q = p - s->Middle(), way{Cos(s->turn), Sin(s->turn)};
		if (std::max(std::abs(q.Dot(way)), std::abs(q.Dot(way.Left()))) < Headquarters::HALF + room) return this->Box({s->Middle().x, s->Middle().y, s->parts.empty() ? at.z : s->parts.front().p.z}, way, Headquarters::HALF * 2, Headquarters::HALF * 2, 8, Why::Works);
	}
	if (const Landmark *l = MarkAt(around.map.get(), around.lands.get(), p, room)) return this->Box({l->p.x, l->p.y, l->id ? l->z : at.z}, {Cos(l->turn), Sin(l->turn)}, l->Round() * 2, l->Round() * 2, l->height, Why::Other);
	if (around.rails) for (auto &[id, d] : around.rails->depots) if (at.z < d.p.z + 9 && InDepot(d, p, room)) { const Vec2 m = d.p.XY() + d.in * (SHED / 2); return this->Box({m.x, m.y, d.p.z}, d.in * -1, SHED_HALF * 2, SHED, 7, Why::Station); }
	if (around.streets) for (auto &[id, y] : around.streets->yards) if (at.z < y.p.z + 9 && InYard(y, p, room)) { const Vec2 m = y.p.XY() + y.in * (YARD_DEEP / 2); return this->Box({m.x, m.y, y.p.z}, y.in * -1, YARD_WIDE, YARD_DEEP, 6, Why::Station); }
	return this->Spot(at, along, deep, wide, Why::Other); // The free air of an airport, or a part of a shipyard.
}

std::vector<Hindrance> Reds::Take(Vec3 where, Vec2 mouse)
{
	std::vector<Hindrance> out = std::move(this->made);
	if (!this->on) return out;
	/* Rows of the same width behind each other become one. */
	for (size_t i = 0; i < this->strips.size(); i++) for (size_t k = i; k-- > 0 && k + 8 > i;) {
		Strip &a = this->strips[k], &b = this->strips[i];
		if (!a.rows || a.why != b.why || a.along.Dot(b.along) < 0.9999 || std::abs(a.deep - b.deep) > 0.01) continue;
		const Vec2 d = b.p.XY() - a.p.XY();
		const double x = d.Dot(a.across);
		if (std::abs(d.Dot(a.along) - a.rows * a.deep) > 0.1 || std::abs(x + b.from - a.from) > 0.1 || std::abs(x + b.to - a.to) > 0.1 || a.rows * a.deep > 30) continue;
		a.rows += 1; b.rows = 0;
		/* The next row looks for the one before it, so the joined one takes its place. */
		std::swap(a, b);
		break;
	}
	for (const Strip &s : this->strips) if (s.rows) {
		Hindrance h{s.why, {}, 0};
		const double back = -s.deep / 2, front = back + s.rows * s.deep;
		for (auto [u, v] : {std::pair{back, s.from - s.wide / 2}, {front, s.from - s.wide / 2}, {front, s.to + s.wide / 2}, {back, s.to + s.wide / 2}}) { const Vec2 q = s.p.XY() + s.along * u + s.across * v; h.corners.push_back({q.x, q.y, s.p.z}); }
		out.push_back(std::move(h));
	}
	for (const Piece &l : this->lines) for (size_t i = l.from; i <= l.to; i += 8) {
		const Edge &e = *l.edge;
		const size_t last = e.line.size() - 1, a = i == l.from && i > 0 ? i - 1 : i, b = std::min(std::min(i + 8, l.to + 1), last);
		if (a >= b) continue;
		const double side = e.kind == Kind::Track ? 1.6 : RulesOf(e).side;
		const Vec2 one = (e.line[a + 1] - e.line[a]).Unit().Left() * side, two = (e.line[b] - e.line[b - 1]).Unit().Left() * side;
		Hindrance h{Why::Way, {}, 0};
		for (auto [k, q] : {std::pair{a, one * -1}, {b, two * -1}, {b, two}, {a, one}}) h.corners.push_back({e.line[k].x + q.x, e.line[k].y + q.y, e.z[k]});
		out.push_back(std::move(h));
	}
	if (out.empty() && (where.XY() - mouse).Length() > 0.5) out.push_back({Why::Other, Outline::Of(where.XY(), {1, 0}, 6, 6, where.z).corners, 0});
	if (out.size() > REDS_MOST) {
		auto large = [](const Hindrance &h) { return h.corners.size() < 4 ? 0.0 : (h.corners[1].XY() - h.corners[0].XY()).Length() * (h.corners[2].XY() - h.corners[1].XY()).Length() + (h.high > 0 ? 1e6 : 0); };
		std::stable_sort(out.begin(), out.end(), [&](const Hindrance &a, const Hindrance &b) { return large(a) > large(b); });
		out.resize(REDS_MOST);
	}
	return out;
}

} // namespace rv
