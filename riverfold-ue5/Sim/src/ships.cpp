// Riverfold: how ships sail, give way, moor and wait at anchor. What the player does with them is in voyages.cpp.
#include "rv/leaf.h"
#include "rv/ships.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <array>

namespace rv {

using namespace tune;
using Aim = Ship::Aim;
using Phase = Ship::Phase;
static constexpr double DT = 0.05;

/* ---------------------------------------------------------------- The course */

SeaPtr Ships::SeaFor(const ShipSize &size) const
{
	if (!this->chart) return nullptr;
	SeaPtr &sea = this->seas[size];
	if (!sea) sea = Sea::Make(this->chart, size);
	else if (sea->chart != this->chart) sea = Sea::After(*sea, this->chart);
	return sea;
}

static void Measure(Ship &s)
{
	s.marks.assign(s.way.size(), 0);
	for (size_t i = 1; i < s.way.size(); i++) s.marks[i] = s.marks[i - 1] + (s.way[i] - s.way[i - 1]).Length();
}

/** Rounds the corners as far as the water allows. */
std::vector<Vec2> Ships::Rounded(const Ship &s, const std::vector<Vec2> &points) const
{
	const Sea *sea = this->SeaOf(s.Model().size);
	std::vector<Vec2> clean, way;
	for (Vec2 p : points) if (clean.empty() || (p - clean.back()).Length() > 1) clean.push_back(p);
	if (clean.size() > 1) clean.back() = points.back();
	for (size_t i = 0; i < clean.size(); i++) {
		if (i == 0 || i + 1 == clean.size()) { way.push_back(clean[i]); continue; }
		const Vec2 b = clean[i], in = clean[i - 1] - b, out = clean[i + 1] - b;
		const double turn = std::abs(Atan2((in * -1).Cross(out), (in * -1).Dot(out)));
		if (turn < 0.03) { way.push_back(b); continue; }
		double cut = std::min({2.5 * s.Body() * Sin(turn / 2) / std::max(Cos(turn / 2), 0.2), 24 / Sin(turn / 2), in.Length() * 0.48, out.Length() * 0.48});
		const int parts = std::max(3, int(turn / 0.12));
		std::vector<Vec2> bend;
		for (int tries = 0; tries < 4; tries++, cut /= 2) {
			bend.clear();
			const Vec2 a = b + in.Unit() * cut, c = b + out.Unit() * cut;
			bool good = true;
			for (int k = 0; k <= parts; k++) { const double u = double(k) / parts, v = 1 - u; bend.push_back(a * (v * v) + b * (2 * u * v) + c * (u * u)); good &= !sea || sea->Open(bend.back()); }
			if (good) break;
			bend.assign(1, b);
		}
		way.insert(way.end(), bend.begin(), bend.end());
	}
	return way;
}

void Ships::SetWay(Ship &s, const std::vector<Leg> &legs)
{
	/* Whose turn it was stays so. */
	std::vector<Passage> old;
	std::swap(old, s.gates);
	s.way.clear(); s.narrows.clear();
	double length = 0;
	auto add = [&](Vec2 p) { if (!s.way.empty()) { const double d = (p - s.way.back()).Length(); if (d < 0.01) return; length += d; } s.way.push_back(p); };
	for (const Leg &leg : legs) {
		if (!leg.canal) { for (Vec2 p : this->Rounded(s, leg.points)) add(p); continue; }
		const double from = length;
		/* Gates are measured along the canal, which is a little longer than the lines between its points. Take the nearest point. */
		for (Vec2 p : leg.points) add(p);
		s.narrows.push_back({0, from, length, 0, leg.points.front()});
		double whole = 0;
		for (size_t i = 1; i < leg.points.size(); i++) whole += (leg.points[i] - leg.points[i - 1]).Length();
		for (Passage g : leg.gates) {
			g.at = from + std::clamp(g.at, -LOCK_LONG, whole);
			for (const Passage &o : old) if (o.id == g.id && o.lock == g.lock) g.taken = o.taken;
			s.gates.push_back(g);
		}
	}
	/* Its lane begins before a canal. Two canals with little water between them are one. */
	std::vector<Ship::Narrow> all;
	for (Ship::Narrow n : s.narrows) {
		n.from = std::max(0.0, n.a - CANAL_IN); n.to = std::min(length, n.b + CANAL_OUT);
		if (!all.empty() && n.from < all.back().to + 20) { all.back().b = n.b; all.back().to = n.to; } else all.push_back(n);
	}
	s.narrows = std::move(all);
	s.along = 0; s.aside = s.lean = 0; s.follow = 1e9; s.room = s.called = false;
	Measure(s);
	this->Fan(s);
}

void Ships::Detour(Ship &s, const std::vector<Vec2> &head, double from)
{
	std::vector<Vec2> tail;
	for (size_t i = 0; i < s.way.size(); i++) if (s.marks[i] > from + 1) tail.push_back(s.way[i]);
	std::vector<Vec2> way = this->Rounded(s, head);
	double length = 0;
	for (size_t i = 1; i < way.size(); i++) length += (way[i] - way[i - 1]).Length();
	const double more = length - from;
	way.insert(way.end(), tail.begin(), tail.end());
	s.way = std::move(way);
	std::erase_if(s.narrows, [&](const Ship::Narrow &n) { return n.to <= from; });
	for (Ship::Narrow &n : s.narrows) { n.from += more; n.a += more; n.b += more; n.to += more; }
	for (Passage &g : s.gates) g.at += more;
	s.along = 0; s.aside = s.lean = 0; s.follow = 1e9;
	Measure(s);
}

Vec2 Ships::PointOf(const Ship &s, double along, Vec2 *dir) const
{
	if (s.way.empty()) { if (dir) *dir = s.dir; return s.p; }
	if (s.way.size() == 1) { if (dir) *dir = s.dir; return s.way[0]; }
	const size_t i = std::clamp<size_t>(size_t(std::upper_bound(s.marks.begin(), s.marks.end(), along) - s.marks.begin()), 1, s.way.size() - 1);
	const Vec2 to = s.way[i] - s.way[i - 1];
	const double whole = s.marks[i] - s.marks[i - 1];
	if (dir) {
		/* It turns gradually from one stretch to the next, or a ship beside its way would jump at each corner. */
		*dir = to.Unit();
		const double room = std::max(0.01, std::min(whole / 2, 20.0)), in = along - s.marks[i - 1], out = s.marks[i] - along;
		auto blend = [&](Vec2 other, double far) { const Vec2 half = (*dir + other).Unit(); return (half + (*dir - half) * Clamp01(far / room)).Unit(); };
		if (in < room && i > 1) *dir = blend((s.way[i - 1] - s.way[i - 2]).Unit(), in);
		else if (out < room && i + 1 < s.way.size()) *dir = blend((s.way[i + 1] - s.way[i]).Unit(), out);
	}
	return s.way[i - 1] + to * std::clamp((along - s.marks[i - 1]) / std::max(whole, 1e-6), 0.0, 1.0);
}

Ships::Found Ships::GoTo(Ship &s, Vec2 to, Aim aim, uint32_t goal)
{
	const Sea *sea = this->SeaOf(s.Model().size);
	if (!sea) return Found::No;
	if ((to - s.p).Length() <= 1 || sea->Straight(s.p, to)) this->SetWay(s, {Leg{false, {s.p, to}, {}}});
	else {
		/* Counted also when the way is known, because somebody who has just loaded the game doesn't know it. */
		if (this->searches > 0) return Found::Later;
		this->searches++;
		const Voyage v = FindVoyage(*sea, this->canals.get(), {s.p, s.dir}, to, [&](Vec2 p, Vec2 q) -> const SeaWay & {
			const Trip trip{s.Model().size, sea->Nearest(p, 60), sea->Nearest(q, 60)};
			auto k = this->known.find(trip);
			if (k == this->known.end()) {
				if (this->known.size() > 4000) this->known.clear();
				k = this->known.emplace(trip, FindWay(*sea, p, q, 60)).first;
			}
			return k->second;
		});
		if (!v.ok) return Found::No;
		this->SetWay(s, v.legs);
	}
	s.aim = aim; s.goal = goal; s.waiting = -1; s.limit = 1000;
	if (aim != Aim::Dock) this->Release(s);
	return Found::Yes;
}

/* ---------------------------------------------------------------- Others on the water */

/** The least distance between the hulls. Each is a line along its middle with half its width around it. */
static double Between(Vec2 a, Vec2 da, double la, Vec2 b, Vec2 db, double lb)
{
	const Vec2 a0 = a - da * la, a1 = a + da * la, b0 = b - db * lb, b1 = b + db * lb;
	auto side = [](Vec2 p, Vec2 q, Vec2 r) { return (q - p).Cross(r - p); };
	if (side(a0, a1, b0) * side(a0, a1, b1) < 0 && side(b0, b1, a0) * side(b0, b1, a1) < 0) return 0;
	auto near = [](Vec2 p, Vec2 q0, Vec2 q1) { const Vec2 d = q1 - q0; return (p - q0 - d * Clamp01((p - q0).Dot(d) / std::max(d.Dot(d), 1e-9))).Length(); };
	return std::min({near(a0, b0, b1), near(a1, b0, b1), near(b0, a0, a1), near(b1, a0, a1)});
}
static double Half(const Ship &s) { return std::max(1.0, (s.Body() - s.Beam()) / 2); }
/** The most that it may be beside its way, so many metres before the end of it. */
static double SideAt(double rest) { return std::max(0.0, (rest - 15) * SHIP_LEAN * 0.7); }
static bool Sails(const Ship &s) { return s.phase == Phase::Sailing && !s.way.empty() && s.speed > 0.4; }

/** Whether it comes too close to somebody when it goes on like this, within so many seconds. */
bool Ships::Clash(const Ship &s, double aside, double speed, bool stopping, double within) const
{
	const double rest = s.marks.empty() ? 0 : s.marks.back() - s.along;
	const int steps = 32;
	struct At { Vec2 p, dir; };
	std::array<At, 33> mine;
	auto where = [&](const Ship &x, double t, double v, double to) {
		At at;
		const double far = std::min(v * t, std::max(0.0, x.marks.back() - x.along));
		const Vec2 p = this->PointOf(x, x.along + far, &at.dir);
		double side = x.aside;
		const double most = SHIP_LEAN * v * t;
		side += std::clamp(to - side, -most, most);
		const double back = SideAt(x.marks.back() - x.along - far);
		side = std::clamp(side, -back, back);
		at.p = p + at.dir.Left() * side;
		/* It turns no faster than it can: a ship that has just chosen another way still points to its old one. */
		const double turn = (SHIP_TURN + v / (x.Body() * 1.5)) * t;
		if (const double off = Atan2(x.dir.Cross(at.dir), x.dir.Dot(at.dir)); t == 0) at.dir = x.dir;
		else if (std::abs(off) > turn) { const double c = Cos(turn), n = off > 0 ? Sin(turn) : -Sin(turn); at.dir = {x.dir.x * c - x.dir.y * n, x.dir.x * n + x.dir.y * c}; }
		return at;
	};
	for (int k = 0; k <= steps; k++) mine[size_t(k)] = where(s, SHIP_AHEAD * k / steps, speed, aside);
	const double reach = std::min(rest, speed * SHIP_AHEAD) + s.Body();
	for (const Ship *o : this->afloat) {
		if (o == &s) continue;
		if (double a, b; !s.narrows.empty() && this->SameDoor(s, *o, a, b) && a < CANAL_IN + 100 && b < CANAL_IN + 100) continue; // They go in one after the other, see Queue().
		const bool sails = Sails(*o);
		const double between = (o->p - s.p).Length(), range = reach + o->Body() + (sails ? o->speed * SHIP_AHEAD : 0) + 40;
		if (between > range) continue;
		if (stopping && sails) {
			/* Who gives way. Everybody goes around ships that lie still, but only one of two that sail has to wait. Always the one that is not in a canal. */
			const double same = s.dir.Dot(o->dir);
			const Vec2 to = o->p - s.p;
			if (!this->NarrowOf(*o) && (same > 0.7 ? to.Dot(s.dir) < 0 : same < -0.7 ? s.id < o->id : to.Dot(s.dir.Left()) < 0)) continue;
		}
		const double hulls = (s.Beam() + o->Beam()) / 2, room = hulls + (sails ? SHIP_PASS : SHIP_GAP);
		double first = 0;
		for (int k = 0; k <= steps; k++) {
			const double t = SHIP_AHEAD * k / steps;
			const At other = sails ? where(*o, t, o->speed, o->lean) : At{o->p, o->dir};
			const double d = Between(mine[size_t(k)].p, mine[size_t(k)].dir, Half(s), other.p, other.dir, Half(*o));
			if (k == 0) first = d;
			else if (t > within) break;
			else if (d < room && d < first - 0.3) return true;
		}
	}
	return false;
}

/** Whether there is water beside its way. */
bool Ships::Clear(const Ship &s, double aside) const
{
	const Sea &sea = *this->SeaOf(s.Model().size);
	double rest = s.marks.back() - s.along;
	for (const Ship::Narrow &n : s.narrows) if (n.a > s.along) { rest = std::max(0.0, n.a - 20 - s.along); break; }
	const double far = std::min(rest, std::max(s.speed, 3.0) * SHIP_AHEAD);
	double side = s.aside;
	for (double d = 0; d <= far; d += 8) {
		Vec2 dir;
		const Vec2 p = this->PointOf(s, s.along + d, &dir);
		side = s.aside + std::clamp(aside - s.aside, -SHIP_LEAN * d, SHIP_LEAN * d);
		if (!sea.Open(p + dir.Left() * side)) return false;
	}
	return true;
}

/** Looks around, and chooses its speed and its side of the way. */
void Ships::Look(Ship &s, int64_t tick)
{
	const double rest = s.marks.back() - s.along, full = s.kmh / 3.6;
	const double speed = std::max(s.speed, std::min(3.0, full));
	s.follow = this->Queue(s);
	if (s.follow < s.along + 1) { s.lean = s.aside; s.waiting = -1; return; }
	/* To starboard, where there is water, so that others can pass. Not before a dock. */
	const double usual = rest > 260 && s.along > 60 ? std::min(s.Beam() * 0.6 + 6, 22.0) : 0;
	const double step = 14 + s.Beam();
	std::array<double, 12> sides{usual, s.lean, 0, usual + step, usual - step * 2, usual + step * 2, usual - step * 3, usual + step * 3, usual - step * 4, usual + step * 4, usual - step * 5, usual + step * 5};
	for (size_t i = 0; i < sides.size(); i++) {
		if (i && std::abs(sides[i]) > SideAt(rest)) continue;
		if (!this->Clear(s, sides[i]) || this->Clash(s, sides[i], speed, false, SHIP_AHEAD)) continue;
		s.lean = sides[i]; s.limit = 1000; s.waiting = -1;
		return;
	}
	if (!this->Clear(s, s.lean)) s.lean = 0;
	/* Both do what they can when it becomes dangerous. */
	const bool danger = this->Clash(s, s.lean, speed, false, SHIP_DANGER);
	/* Slower, when it is the one that must give way. */
	if (!danger && !this->Clash(s, s.lean, speed, true, SHIP_AHEAD)) { s.limit = std::max(2.0, full / 2); s.waiting = -1; return; }
	if (s.waiting < 0) s.waiting = tick;
	if (tick - s.waiting >= SHIP_AROUND && (tick - s.waiting) / SHIP_LOOK % 10 == 0 && this->Around(s)) { s.waiting = -1; s.limit = 1000; return; }
	if (tick - s.waiting > SHIP_PATIENCE) { s.limit = 1.5; return; }
	if (danger && s.speed > 1.5) { s.limit = -1; return; }
	for (double part : {0.6, 0.3}) if (!this->Clash(s, s.lean, full * part, true, SHIP_AHEAD)) { s.limit = full * part; return; }
	s.limit = 0;
}

/** Another way past ships that lie still: over one point beside them, and back to its old way behind them. */
bool Ships::Around(Ship &s)
{
	const Sea &sea = *this->SeaOf(s.Model().size);
	double rest = s.marks.back() - s.along;
	for (const Ship::Narrow &n : s.narrows) if (n.from > s.along) { rest = n.from - s.along; break; }
	auto free = [&](Vec2 a, Vec2 b) {
		if (!sea.Straight(a, b)) return false;
		for (const Ship *o : this->afloat) if (o != &s && !Sails(*o)) if (Between((a + b) * 0.5, (b - a).Unit(), (b - a).Length() / 2, o->p, o->dir, Half(*o)) < (s.Beam() + o->Beam()) / 2 + SHIP_GAP * 2) return false;
		return true;
	};
	for (double far : {s.Body() * 2 + 60, s.Body() * 4 + 120, s.Body() * 6 + 300}) {
		const double back = std::min(rest, far);
		const Vec2 to = this->PointOf(s, s.along + back);
		double least = 1e18;
		Vec2 over;
		for (double r = s.Body() / 2 + 20; r < far; r += 20) for (int k = 0; k < 24; k++) {
			const Vec2 p = s.p + Vec2{Cos(k * PI / 12), Sin(k * PI / 12)} * r;
			const double length = r + (to - p).Length();
			if (length < least && length < far * 3 && free(s.p, p) && free(p, to)) { least = length; over = p; }
		}
		if (least < 1e17) {
			this->Detour(s, {s.p, over, to}, s.along + back);
			return true;
		}
		if (far >= rest) break;
	}
	return false;
}

void Ships::Turn(Ship &s, Vec2 to, double most) const
{
	const double off = std::clamp(Atan2(s.dir.Cross(to), s.dir.Dot(to)), -most, most), c = Cos(off), n = Sin(off);
	s.dir = Vec2{s.dir.x * c - s.dir.y * n, s.dir.x * n + s.dir.y * c}.Unit();
}

bool Ships::Sail(Ship &s, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	if (s.way.size() < 2) { s.speed = 0; return !s.way.empty(); }
	if (this->NarrowOf(s)) { this->SailNarrow(s, scene); return s.marks.back() - s.along < 0.05; }
	const Sea *sea = this->SeaOf(s.Model().size);
	if ((tick + s.id * 3) % SHIP_LOOK == 0) this->Look(s, tick);
	const double rest = s.marks.back() - s.along;
	Vec2 along;
	this->PointOf(s, s.along, &along);
	double top = std::min(s.kmh / 3.6, std::max(0.0, s.limit));
	if (const int i = sea->chart->IndexOf(s.p); i >= 0 && sea->room[size_t(i)] < 3) top = std::min(top, s.kmh / 3.6 * s.Model().river / 100);
	top = std::min(top, std::sqrt(2 * SHIP_EASE * std::max(rest, 0.0)) + 0.15);
	const double bridge = s.stopped ? 1e9 : this->Leaves(s, scene, true);
	if (bridge < 1e8) top = std::min(top, std::sqrt(2 * SHIP_EASE * bridge) + (bridge > 0.05 ? 0.1 : 0));
	if (s.follow < 1e8) top = std::min(top, std::sqrt(2 * SHIP_EASE * std::max(s.follow - s.along, 0.0)));
	top *= std::clamp(s.dir.Dot(along) * 1.1, 0.12, 1.0);
	if (s.stopped || s.state == TrainState::Broken) top = 0;
	s.speed = s.speed < top ? std::min(top, s.speed + SHIP_PULL * DT) : std::max(top, s.speed - SHIP_EASE * (s.limit < 0 ? 5 : 1.5) * DT);
	double move = std::min({s.speed * DT, rest, bridge});
	if (bridge <= 0) s.speed = 0;
	/* On the outside of a bend the way is longer. */
	if (move > 0) { Vec2 a, b; const Vec2 p = this->PointOf(s, s.along, &a), q = this->PointOf(s, s.along + move, &b); move *= std::min(1.0, move * 1.2 / std::max(1e-9, (q + b.Left() * s.aside - p - a.Left() * s.aside).Length())); }
	s.along += move; s.travelled += move;
	/* Back on its way before the end of it. */
	const double most = SideAt(rest), want = std::clamp(s.lean, -most, most), side = SHIP_LEAN * std::max(s.speed, 0.0) * DT;
	const double before = s.aside;
	s.aside += std::clamp(want - s.aside, -side, side);
	Vec2 dir;
	Vec2 p = this->PointOf(s, s.along, &dir);
	/* Never on to land. */
	for (int k = 0; k < 8 && std::abs(s.aside) > 0.01 && !sea->Open(p + dir.Left() * s.aside); k++) s.aside *= 0.9;
	p = p + dir.Left() * s.aside;
	const Vec2 course = move > 0.001 ? (dir * move + dir.Left() * (s.aside - before)).Unit() : dir;
	if (s.speed > 0.02 || top > 0) this->Turn(s, course, (SHIP_TURN + s.speed / (s.Body() * 1.5)) * DT);
	/* No further than it sails: in a sharp bend it cuts the corner a little instead of a jump. */
	const Vec2 off = p - s.p;
	const double far = move * 1.4 + (move > 0 ? 0.05 : 0);
	s.p = off.Length() <= far ? p : s.p + off.Unit() * far;
	return rest - move < 0.05;
}

/* ---------------------------------------------------------------- Docks */

bool Ships::Fits(const Ship &s, const Berth &b) const
{
	const Sea *sea = this->SeaOf(s.Model().size);
	return sea && b.kind == StopKind::Dock && DockLength(b) >= s.Body() && DockFits(*sea, b, s.Body());
}

std::vector<int> PortsOf(const Sea &sea, const Layout &layout, uint32_t station, double body)
{
	std::vector<int> out;
	for (auto &[id, b] : layout.berths) {
		if (b.station != station || b.kind != StopKind::Dock || DockLength(b) < body || !DockFits(sea, b, body)) continue;
		const int at = sea.Nearest(MooringAt(b, DockLength(b) / 2, sea.size.beam / 10.0, body).before, 60);
		if (at >= 0) out.push_back(sea.part[size_t(at)]);
	}
	return out;
}
std::vector<DockShip> ShipsAt(const std::map<ShipSize, SeaPtr> &seas, const Layout &layout, uint32_t station, int32_t year, int climate)
{
	std::vector<DockShip> out;
	for (size_t i = 0; i < ShipModels().size(); i++) {
		const ShipModel &m = ShipModels()[i];
		const auto sea = seas.find(m.size);
		if (sea == seas.end() || !sea->second || !OnSale(m, year, climate)) continue;
		DockShip ship{uint16_t(i), NeedOf(m.size), 0, !PortsOf(*sea->second, layout, station, m.length / 10.0).empty()};
		for (auto &[id, b] : layout.berths) if (b.station == station && b.kind == StopKind::Dock) ship.has = std::max(ship.has, DepthAt(*sea->second->chart, b, m.size.beam / 10.0));
		out.push_back(ship);
	}
	return out;
}
bool Joined(const Sea &sea, const Fairways *canals, const std::vector<int> &from, const std::vector<int> &to)
{
	for (int a : from) for (int b : to) if (Joined(sea, canals, a, b)) return true;
	return false;
}

std::string Ships::NoPort(const Ship &s, const std::vector<Order> &orders, const Scene &scene, bool way) const
{
	const Sea *sea = this->SeaOf(s.Model().size);
	if (!sea) return "";
	const Layout &layout = *scene.stations.Plan();
	/* From its shipyard to the first dock too. */
	std::vector<int> last;
	std::string from = "its shipyard";
	if (auto y = this->harbours->yards.find(s.depot); !this->Afloat(s) && y != this->harbours->yards.end()) if (const int at = sea->Nearest(y->second.Gate(), 60); at >= 0) last.push_back(sea->part[size_t(at)]);
	for (const Order &o : orders) {
		if (o.kind != OrderKind::Station || o.pass) continue;
		bool any = false, shorter = true;
		int32_t deep = 0;
		for (auto &[id, b] : layout.berths) if (b.station == o.target && b.kind == StopKind::Dock) { any = true; shorter &= DockLength(b) < s.Body(); deep = std::max(deep, DepthAt(*sea->chart, b, s.Beam())); }
		const auto station = scene.stations.all.find(o.target);
		if (!any || station == scene.stations.all.end()) continue;
		const std::string &name = station->second.name;
		const std::vector<int> now = PortsOf(*sea, layout, o.target, s.Body());
		if (now.empty()) {
			if (shorter) return "The dock at " + name + " is too short for this ship.";
			if (const int32_t need = NeedOf(s.Model().size); deep < need) { char text[120]; std::snprintf(text, sizeof text, " has %.1f m of water, and a %s needs %.1f m.", deep / 10.0, s.Model().name, need / 10.0); return "The dock at " + name + text; }
			return "This ship has no room to turn before the dock at " + name + ".";
		}
		if (way && !last.empty() && !Joined(*sea, this->canals.get(), last, now)) return "There is no way by water from " + from + " to " + name + " for this ship.";
		last = now; from = name;
	}
	return "";
}
/** What was wrong already may stay: else a list with two bad docks could never be repaired step by step. */
std::string Ships::Refuses(const Unit &unit, const std::vector<Order> &orders, const Scene &scene) const
{
	const Ship &s = static_cast<const Ship &>(unit);
	const std::string why = this->NoPort(s, orders, scene, true);
	if (why.empty()) return "";
	const auto old = this->lists.find(s.list);
	return old == this->lists.end() || this->NoPort(s, old->second.orders, scene, true).empty() ? why : "";
}

/** Whether it is on its way out from the quay: past the moment at which it still lets others go first. */
static bool Goes(const Ship &o, const Berth &b)
{
	return o.behind == b.id || (o.berth == b.id && o.phase == Phase::Leaving && (o.p - MooringAt(b, o.slot, o.Beam(), o.Body()).at).Length() > 0.1);
}

double Ships::FreeSlot(const Ship &s, const Berth &b) const
{
	/* Whoever goes away now will be gone when this one comes. */
	const bool far = b.Distance(s.p) > SHIP_NEXT;
	std::vector<std::pair<double, double>> used;
	for (auto &[id, o] : this->ships) {
		if (o.id == s.id || (far && Goes(o, b))) continue;
		if (o.berth == b.id) used.push_back({o.slot - o.Body() / 2 - SHIP_GAP, o.slot + o.Body() / 2 + SHIP_GAP});
		if (o.behind == b.id) used.push_back({o.behind_slot - o.Body() / 2 - SHIP_GAP, o.behind_slot + o.Body() / 2 + SHIP_GAP});
	}
	std::sort(used.begin(), used.end());
	double from = 0;
	const double need = s.Body(), length = DockLength(b);
	for (auto [a, e] : used) { if (a - from >= need) break; from = std::max(from, e); }
	return length - from >= need - 1e-9 ? from + need / 2 : -1;
}

/** Docks where its order takes it, the best one first. */
static std::vector<const Berth *> DocksOf(const Ship &s, const Order &o, const Layout &layout)
{
	std::vector<const Berth *> out;
	for (auto &[id, b] : layout.berths) if (b.station == o.target && b.kind == StopKind::Dock && (!o.berth || o.berth == id)) out.push_back(&b);
	std::stable_sort(out.begin(), out.end(), [&](const Berth *a, const Berth *b) { return a->Distance(s.p) < b->Distance(s.p); });
	return out;
}

bool Ships::TakeSlot(Ship &s, Scene &scene)
{
	if (s.berth) return true;
	const Order *o = this->OrderOf(s);
	if (!o || o->kind != OrderKind::Station) return false;
	if (s.queued < 0) s.queued = scene.economy.clock.tick;
	const Layout &layout = *scene.stations.Plan();
	for (const Berth *b : DocksOf(s, *o, layout)) {
		if (!this->Fits(s, *b)) continue;
		/* Somebody who came earlier, and could go there too. */
		bool after = false;
		for (const Ship *x : this->afloat) if (x != &s && x->queued >= 0 && !x->berth && !x->stopped && (x->queued < s.queued || (x->queued == s.queued && x->id < s.id))) if (const Order *w = this->OrderOf(*x); w && w->kind == OrderKind::Station && w->target == o->target && (!w->berth || w->berth == b->id) && this->Fits(*x, *b)) after = true;
		if (after) continue;
		const double slot = this->FreeSlot(s, *b);
		if (slot < 0) continue;
		/* Two that come to pieces of the quay beside each other, or a ship that would like to go: they would meet right before the quay. */
		const bool far = b->Distance(s.p) > SHIP_NEXT;
		for (const Ship *x : this->afloat) if (x != &s) {
			if (Goes(*x, *b)) after |= !far;
			else if (x->berth == b->id && x->phase == Phase::Leaving) after = true;
			else if (x->berth == b->id && x->phase == Phase::Sailing) after |= std::abs(x->slot - slot) < (x->Body() + s.Body()) / 2 + SHIP_BESIDE;
		}
		if (after) continue;
		const uint32_t old = s.berth;
		s.berth = b->id; s.slot = slot;
		const Found f = this->GoTo(s, MooringAt(*b, slot, s.Beam(), s.Body()).before, Aim::Dock, b->id);
		if (f == Found::Yes) return true;
		s.berth = old; s.slot = 0;
	}
	return false;
}

/** Above 0: so many wait for these docks already that one more had better stay outside, on open water, instead of in a narrow way in. How many stay there, with this one. */
int Ships::Crowd(const Ship &s, const Layout &layout) const
{
	const Order *o = this->OrderOf(s);
	if (!o || o->kind != OrderKind::Station) return 0;
	int places = SHIP_CROWD, before = 0;
	for (const Berth *b : DocksOf(s, *o, layout)) places += std::max(1, int(DockLength(*b) / 80));
	for (const Ship *x : this->afloat) if (x != &s && x->queued >= 0 && !x->berth && (s.queued < 0 || x->queued < s.queued || (x->queued == s.queued && x->id < s.id))) if (const Order *w = this->OrderOf(*x); w && w->kind == OrderKind::Station && w->target == o->target) before++;
	return std::max(0, before - places + 1);
}

/** Whether it passes somebody closely now. Then it does not change its mind. */
bool Ships::Beside(const Ship &s) const
{
	for (const Ship *o : this->afloat) if (o != &s && (o->p - s.p).Length() < (o->Body() + s.Body()) / 2 + 60) return true;
	return false;
}

/** To a free place close by, where it is in nobody's way. */
void Ships::GoAnchor(Ship &s, Vec2 near, Scene &scene, bool ahead)
{
	const Sea *sea = this->SeaOf(s.Model().size);
	const int64_t queued = s.queued;
	const int here = sea ? sea->Nearest(s.p, 60) : -1, part = here < 0 ? -1 : sea->part[size_t(here)];
	auto free = [&](Vec2 p, bool straight, int room) {
		if (sea->PartAt(p) != part || part < 0) return false;
		const int i = sea->chart->IndexOf(p);
		if (sea->room[size_t(i)] < room || (straight && !sea->Straight(p, near))) return false;
		for (const Ship *o : this->afloat) if (o != &s) {
			const double apart = (o->Body() + s.Body()) / 2 + 20;
			if ((o->p - p).Length() < apart || (o->aim == Aim::Anchor && !o->way.empty() && (o->way.back() - p).Length() < apart)) return false;
		}
		for (auto &[id, b] : scene.stations.Plan()->berths) if (b.kind == StopKind::Dock && b.Distance(p) < ANCHOR_NEAR - 20 + s.Body() / 2) return false;
		if (this->canals && FitsCanals(sea->size)) for (const Fairways::Spot &door : this->canals->spots) if (door.wet && (door.p + door.out * (CANAL_IN / 2) - p).Length() < CANAL_IN) return false;
		for (auto &[id, y] : this->harbours->yards) if ((y.Gate() - p).Length() < ANCHOR_NEAR - 20 + s.Body() / 2) return false;
		/* Not below a bridge that opens, nor where others wait for it: it would close on top of a ship at anchor. */
		if (scene.leaves) for (const LeafSite &x : scene.leaves->Sites()) if (const Vec2 to = p - x.p.XY(); (to - x.along * std::clamp(to.Dot(x.along), -x.half, x.half)).Length() < s.Body() + x.side + LEAF_STOP + 10) return false;
		return true;
	};
	/* Nobody lies between here and there. */
	auto past = [&](Vec2 p) {
		for (const Ship *o : this->afloat) if (o != &s && !Sails(*o) && Between((s.p + p) * 0.5, (p - s.p).Unit(), (p - s.p).Length() / 2, o->p, o->dir, Half(*o)) < (s.Beam() + o->Beam()) / 2 + SHIP_PASS) return false;
		return true;
	};
	/* First where others have room to pass. */
	if (sea) for (auto [straight, room] : {std::pair{true, SEA_ROOM}, {false, SEA_ROOM}, {true, 2}, {false, 2}}) for (double r = ANCHOR_NEAR; r <= ANCHOR_FAR; r += 30) for (int k = 0; k < 24; k++) {
		/* On its way it looks ahead first, on both sides, so that it does not turn around among the others. */
		const double turn = ahead ? (k + 3) / 2 * (k % 2 ? -1 : 1) * PI / 12 : (k * 5 % 24) * PI / 12;
		const Vec2 to{Cos(turn), Sin(turn)}, p = near + (ahead ? s.dir * to.x + s.dir.Left() * to.y : to) * r;
		if (!free(p, straight, room) || (straight && ahead && !past(p))) continue;
		const uint32_t goal = s.goal;
		if (const Found f = this->GoTo(s, p, Aim::Anchor, goal); f != Found::Yes) { s.queued = queued; if (f == Found::Later) return; continue; }
		s.phase = Phase::Sailing; s.queued = queued;
		return;
	}
	/* No place anywhere: it waits where it is. */
	s.phase = Phase::Anchored; s.aim = Aim::Anchor; this->Drop(s); s.speed = 0; s.queued = queued;
}

/* ---------------------------------------------------------------- Where to go */

uint32_t Ships::YardFor(const Ship &s, Vec2 from, double *far) const
{
	const Sea *sea = this->SeaOf(s.Model().size);
	uint32_t best = 0;
	double least = 1e18;
	if (!sea) return 0;
	const int here = sea->Nearest(from, 60);
	for (auto &[id, y] : this->harbours->yards) {
		if (y.company != s.company || here < 0) continue;
		const int gate = sea->Nearest(y.Gate(), 40);
		if (gate < 0 || !Joined(*sea, this->canals.get(), sea->part[size_t(gate)], sea->part[size_t(here)])) continue;
		if (double d = (y.Gate() - from).Length(); d < least) { least = d; best = id; }
	}
	if (far) *far = least;
	return best;
}

bool Ships::Seek(Ship &s, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	Unit::Trouble trouble = Unit::Trouble::None;
	const bool lost = s.phase == Phase::Anchored;
	auto none = [&](Unit::Trouble why) {
		s.searched = tick;
		this->Vex(s, why, scene);
		if (!lost && this->Afloat(s)) this->GoAnchor(s, s.p, scene);
		return false;
	};
	if (!s.to_depot && !this->Decide(s, s.order, scene, trouble)) return none(trouble);
	const Order *o = this->OrderOf(s);
	Found f = Found::No;
	if (s.to_depot || (o && (o->kind == OrderKind::NearestDepot || o->kind == OrderKind::Depot))) {
		const uint32_t yard = !s.to_depot && o->kind == OrderKind::Depot ? o->target : this->YardFor(s, s.p);
		if (auto y = this->harbours->yards.find(yard); y != this->harbours->yards.end() && y->second.company == s.company) f = this->GoTo(s, y->second.Gate(), Aim::Yard, yard);
		if (f == Found::No && s.to_depot && !s.stay && !this->PlansDepot(s)) { s.to_depot = false; return false; } // A service must wait then.
	} else if (o && o->kind == OrderKind::Waypoint) {
		if (auto b = this->harbours->buoys.find(o->target); b != this->harbours->buoys.end()) f = this->GoTo(s, b->second.p, Aim::Point, o->target);
	} else if (o && o->kind == OrderKind::Station) {
		const Layout &layout = *scene.stations.Plan();
		for (const Berth *b : DocksOf(s, *o, layout)) {
			if (!this->Fits(s, *b)) continue;
			f = this->GoTo(s, MooringAt(*b, DockLength(*b) / 2, s.Beam(), s.Body()).before, o->pass ? Aim::Point : Aim::Dock, b->id);
			if (f != Found::No) break;
		}
	}
	if (f == Found::Later) return false;
	if (f == Found::No) return none(Unit::Trouble::NoWay);
	s.searched = tick;
	s.phase = Phase::Sailing;
	this->Vex(s, Unit::Trouble::None, scene);
	return true;
}

/* ---------------------------------------------------------------- Each step */

void Ships::Move(Ship &s, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	if (s.state == TrainState::Broken) { if (s.speed == 0 && --s.timer <= 0) s.state = TrainState::Driving; }
	const Layout &layout = *scene.stations.Plan();
	if (s.phase == Phase::Mooring || s.phase == Phase::Leaving) {
		auto b = layout.berths.find(s.berth);
		if (b == layout.berths.end()) { s.phase = Phase::Sailing; this->Forget(s); return; }
		if (s.state == TrainState::Broken || s.stopped) return;
		const Mooring m = MooringAt(b->second, s.slot, s.Beam(), s.Body());
		const Vec2 to = s.phase == Phase::Mooring ? m.at : m.before, off = to - s.p, along = m.along * (s.dir.Dot(m.along) < 0 ? -1.0 : 1.0);
		this->Turn(s, along, SHIP_TURN * DT);
		const double far = off.Length();
		if (s.phase == Phase::Mooring && s.dir.Dot(along) < 0.995 && far < s.Body() / 2 + 6) return; // It turns first.
		if (s.phase == Phase::Leaving) {
			/* Not while another one comes or leaves here, and not into somebody who passes. */
			bool clear = true;
			if ((s.p - m.at).Length() < 0.1) for (const Ship *o : this->afloat) if (o != &s) {
				if (o->behind == s.berth && std::abs(o->behind_slot - s.slot) < (o->Body() + s.Body()) / 2 + SHIP_BESIDE) return;
				if (o->berth == s.berth && (o->phase == Phase::Mooring || (o->phase == Phase::Sailing && (o->p - m.before).Length() < SHIP_NEXT)) && std::abs(o->slot - s.slot) < (o->Body() + s.Body()) / 2 + SHIP_BESIDE) return;
				if (o->berth == s.berth && o->phase == Phase::Leaving && std::abs(o->slot - s.slot) < (o->Body() + s.Body()) / 2 + SHIP_BESIDE && (o->p - MooringAt(b->second, o->slot, o->Beam(), o->Body()).at).Length() > 0.1) return;
			}
			for (const Ship *o : this->afloat) if (o != &s && (o->p - to).Length() < (o->Body() + s.Body()) / 2 + 20 && Between(to, s.dir, Half(s), o->p, o->dir, Half(*o)) < (s.Beam() + o->Beam()) / 2 + 1) clear = false;
			if (!clear) { if (s.waiting < 0) s.waiting = tick; if (tick - s.waiting < SHIP_PATIENCE) return; }
		}
		const double move = std::min(far, std::min(SIDE_SPEED, 0.15 + far * 0.25) * DT);
		if (far > 0.02) { s.p = s.p + off.Unit() * move; s.travelled += move; return; }
		s.speed = 0; s.waiting = -1;
		if (s.phase == Phase::Mooring) { this->Arrive(s, scene); return; }
		s.phase = Phase::Sailing; s.aim = Aim::None; this->Drop(s); s.searched = -100000;
		/* Nobody else comes to its piece of the quay until it has sailed away. */
		s.behind = s.berth; s.behind_slot = s.slot;
		this->Release(s);
		return;
	}
	if (s.phase == Phase::Anchored) {
		if (s.stopped || s.state == TrainState::Broken || (tick + s.id * 3) % SHIP_LOOK != 0) return;
		if (s.door_since >= 0) {
			if (!this->DoorFree(s) || !this->Seek(s, scene)) return;
			s.door_since = -1;
			if (!s.narrows.empty() && (s.narrows.front().door - s.door).Length() < 1) s.called = true;
			return;
		}
		if (s.queued >= 0 && !s.to_depot) {
			const Order *o = this->OrderOf(s);
			if (!o || o->kind != OrderKind::Station) { this->Forget(s); return; }
			if (this->TakeSlot(s, scene)) { s.phase = Phase::Sailing; return; }
			/* From outside a little closer, when it is among the first now. */
			if (tick - s.searched < SHIP_SEARCH_LOST) return;
			double far = 1e18;
			for (const Berth *b : DocksOf(s, *o, layout)) far = std::min(far, b->Distance(s.p));
			if (far > SHIP_CLOSER && far < 1e17 && !this->Crowd(s, layout)) this->Seek(s, scene);
			return;
		}
		if (tick - s.searched >= SHIP_SEARCH_LOST) this->Seek(s, scene);
		return;
	}
	/* In a canal it cannot turn around. It goes on to the open water, and then somewhere else. */
	const bool narrow = this->NarrowOf(s) != nullptr;
	if (narrow && s.aim == Aim::None && !s.way.empty()) {
		if (this->Sail(s, scene)) { this->Drop(s); s.along = s.aside = s.lean = 0; }
		return;
	}
	if (s.aim == Aim::None) {
		if (!s.stopped && tick - s.searched >= SHIP_SEARCH) this->Seek(s, scene);
		if (s.aim == Aim::None) { if (!s.way.empty() && s.speed > 0) { s.limit = 0; this->Sail(s, scene); } return; }
	}
	if (!narrow && !s.stopped && (tick + s.id * 3) % SHIP_LOOK == 0 && !this->AtDoor(s, scene)) return;
	const bool there = this->Sail(s, scene);
	if (s.stopped) return;
	const double rest = s.marks.empty() ? 0 : s.marks.back() - s.along;
	if (s.aim == Aim::Dock && !s.berth && rest < SHIP_RESERVE && !(narrow && !there) && (there || (tick + s.id * 3) % SHIP_LOOK == 0)) {
		if (!this->TakeSlot(s, scene)) { auto b = layout.berths.find(s.goal); this->GoAnchor(s, b == layout.berths.end() ? s.p : MooringAt(b->second, DockLength(b->second) / 2, s.Beam(), s.Body()).before, scene); }
		return;
	}
	if (s.aim == Aim::Dock && !s.berth && !narrow && rest < SHIP_OUTSIDE * 2 && (tick + s.id * 3) % SHIP_LOOK == 0) if (const Sea *sea = this->SeaOf(s.Model().size)) if (const int i = sea->chart->IndexOf(s.p); i >= 0 && sea->room[size_t(i)] >= SEA_ROOM) if (const int crowd = this->Crowd(s, layout); crowd && rest < std::min(SHIP_OUTSIDE + crowd * SHIP_APART, SHIP_OUTSIDE * 2) && !this->Beside(s)) {
		if (s.queued < 0) s.queued = tick;
		s.searched = tick;
		this->GoAnchor(s, s.p, scene, true);
		return;
	}
	if (s.aim == Aim::Point && !(narrow && !there) && rest < 40 + s.speed * s.speed) { this->NextOrder(s); s.aim = Aim::None; s.searched = -100000; return; }
	if (!there) return;
	s.speed = 0;
	switch (s.aim) {
		case Aim::Dock: if (s.berth) { s.phase = Phase::Mooring; this->Drop(s); s.along = s.aside = s.lean = 0; } break;
		case Aim::Yard: this->Inside(s, s.goal, scene); break;
		case Aim::Anchor: s.phase = Phase::Anchored; this->Drop(s); s.along = s.aside = s.lean = 0; break;
		default: break;
	}
}

void Ships::Arrive(Ship &s, Scene &scene)
{
	const Order *o = this->OrderOf(s);
	const Layout &layout = *scene.stations.Plan();
	const Berth &b = rv::ItemOf(layout.berths, s.berth);
	s.queued = -1;
	if (!o || o->kind != OrderKind::Station || o->target != b.station || s.to_depot) { s.phase = Phase::Leaving; return; }
	s.phase = Phase::Moored;
	Caller &c = s.caller;
	c.vehicle = s.id; c.company = s.company; c.fleet = Fleet::Ships; c.line = s.list;
	c.stop = this->StopOf(rv::ItemOf(this->lists, s.list), s.order);
	c.kmh = s.kmh; c.ware = this->FirstWare() + s.model;
	c.age = (scene.economy.clock.day - s.built) / 365;
	c.load = o->load; c.unload = o->unload; c.refit = o->refit; c.any = o->any ? this->MayBring(s, s.order, scene) : 0;
	this->PlaceHolds(s, scene);
	scene.stations.Begin(c, s.berth, s.Model().length, s.holds, scene.economy);
	s.state = TrainState::AtStation;
	s.visited = b.station;
	this->CameTo(s, scene);
}

void Ships::PlaceHolds(Ship &s, const Scene &scene) const
{
	const Layout &layout = *scene.stations.Plan();
	bool cranes = false;
	if (auto b = layout.berths.find(s.berth); b != layout.berths.end()) if (auto slab = layout.slabs.find(b->second.yard); slab != layout.slabs.end()) cranes = DockOf(slab->second.dock).cranes;
	for (Hold &h : s.holds) { h.from = 0; h.to = s.Model().length; h.speed = s.Model().speed * (cranes ? 2 : 1); }
}

void Ships::AtDock(Ship &s, Scene &scene)
{
	this->NoLonger(s);
	const bool ready = scene.stations.Handle(s.caller, s.holds, scene.economy);
	if (s.caller.phase == Caller::Phase::Changing) {
		const Cargo before = s.kind;
		if (this->Emptied(s)) { Answer a; if (!this->ChangeFor(s, NextCargo(s, s.kind, scene), scene, a, true)) s.caller.why = a.message; }
		this->PlaceHolds(s, scene);
		scene.stations.Changed(s.caller, s.holds, s.kind != before);
	}
	/* At a landing for everybody nobody keeps the others waiting: not for a full load, a timetable, or for ever. */
	const int64_t tick = scene.economy.clock.tick;
	bool sent = false;
	if (tick - s.caller.since >= PUBLIC_STAY && (tick + s.id * 3) % SHIP_LOOK == 0) if (auto at = scene.stations.all.find(s.caller.station); at != scene.stations.all.end() && at->second.part_of)
		for (const Ship *o : this->afloat) if (o->company != s.company && o->queued >= 0 && !o->berth && !o->stopped) if (const Order *w = this->OrderOf(*o); w && w->kind == OrderKind::Station && w->target == at->second.part_of) sent = true;
	if (!sent && (!ready || s.stopped || !this->MayGo(s, scene))) return;
	if (sent && s.stopped) { s.stopped = false; this->Tell(s, NewsKind::TrainOrders, 1, s.name + " had to leave the oil rig, because others were waiting.", scene); }
	const int64_t earned = s.caller.earned;
	scene.stations.Leave(s.caller, s.holds, scene.economy);
	s.earned += earned;
	s.state = TrainState::Driving; s.phase = Phase::Leaving; s.aim = Aim::None; s.goal = 0; s.waiting = -1;
	s.left = scene.economy.clock.tick;
	this->NextOrder(s);
	if (this->Due(s, scene.economy) && !s.to_depot && !this->PlansDepot(s)) {
		double far = 1e18;
		s.to_depot = this->YardFor(s, s.p, &far) != 0 && (far < SHIP_DETOUR || this->Due(s, scene.economy, LONG_DUE));
		s.stay = false;
	}
}

void Ships::Inside(Ship &s, uint32_t yard, Scene &scene)
{
	this->Release(s);
	s.behind = 0;
	s.depot = yard;
	this->Drop(s);
	s.along = s.aside = s.lean = s.speed = 0;
	s.aim = Aim::None; s.goal = 0; s.phase = Phase::Sailing; s.waiting = -1; s.searched = -100000;
	s.state = TrainState::InDepot;
	s.timer = DEPOT_TICKS;
	Cargo refit = NOTHING;
	const bool stay = this->CameInside(s, refit);
	this->Replace(s, scene);
	if (refit != NOTHING) { Answer a; this->ChangeFor(s, refit, scene, a); }
	this->Serviced(s, stay, scene);
}

/** From each shipyard one ship at a time, when there is nobody before it. */
void Ships::LeaveYards(Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	std::map<uint32_t, std::vector<Ship *>> all;
	for (auto &[id, s] : this->ships) {
		if (s.state != TrainState::InDepot) continue;
		if (s.timer > 0) { s.timer--; continue; }
		if ((tick + s.depot * 7) % (SHIP_SEARCH / 2) == 0 && !s.stopped && (s.trouble != Unit::Trouble::NoWay || tick - s.searched >= SHIP_SEARCH_LOST)) all[s.depot].push_back(&s);
	}
	for (auto &[yard, list] : all) {
		auto y = this->harbours->yards.find(yard);
		if (y == this->harbours->yards.end()) continue;
		std::stable_sort(list.begin(), list.end(), [](const Ship *a, const Ship *b) { return a->searched < b->searched; });
		for (Ship *s : list) {
			const Vec2 gate = y->second.Gate();
			bool clear = true;
			for (const Ship *o : this->afloat) clear &= Between(gate, y->second.out, Half(*s), o->p, o->dir, Half(*o)) > (s->Beam() + o->Beam()) / 2 + SHIP_PASS;
			if (!clear) break;
			if (!this->MayGo(*s, scene)) continue;
			s->p = gate; s->dir = y->second.out;
			if (!this->Seek(*s, scene)) { if (this->searches) break; continue; }
			s->state = TrainState::Driving; s->speed = 0; s->left = tick;
			this->afloat.push_back(s);
			break;
		}
	}
}

void Ships::Forget(Unit &unit)
{
	Ship &s = static_cast<Ship &>(unit);
	s.searched = -100000;
	if (s.state == TrainState::InDepot || s.state == TrainState::AtStation || s.phase == Phase::Mooring || s.phase == Phase::Leaving) return;
	this->Release(s);
	s.aim = Aim::None; s.goal = 0; s.phase = Phase::Sailing; s.waiting = -1; s.door_since = -1;
	if (!this->NarrowOf(s)) { s.narrows.clear(); s.gates.clear(); }
}

/* ---------------------------------------------------------------- When something changes */

void Ships::SetHarbours(HarboursPtr now)
{
	this->harbours = std::move(now);
	for (auto &[id, s] : this->ships) {
		const bool gone = (s.aim == Aim::Yard && !this->harbours->yards.contains(s.goal)) || (s.aim == Aim::Point && s.goal && this->OrderOf(s) && this->OrderOf(s)->kind == OrderKind::Waypoint && !this->harbours->buoys.contains(s.goal));
		if (gone) this->Forget(s);
	}
}

void Ships::SetWater(ChartPtr now)
{
	this->chart = std::move(now);
	this->known.clear(); // The seas are brought up to date by SeaFor.
	if (!this->chart) { this->seas.clear(); return; }
	for (auto &[id, s] : this->ships) {
		if (!this->Afloat(s) || s.way.size() < 2) continue;
		const Sea &sea = *this->SeaOf(s.Model().size);
		bool good = true;
		auto canal = [&](double d) { for (const Ship::Narrow &n : s.narrows) if (d > n.a - DOOR_OUT && d < n.b + DOOR_OUT) return true; return false; };
		for (double d = s.along; d < s.marks.back() && good; d += 8) good = sea.Open(this->PointOf(s, d)) || canal(d) || s.marks.back() - d < 40 || d - s.along < 40;
		if (!good) this->Forget(s);
	}
}

void Ships::Watch(Scene &scene)
{
	const bool loaded = !this->seen;
	this->seen = scene.stations.Plan();
	if (loaded) return;
	for (auto &[id, s] : this->ships) {
		if (s.berth && !this->seen->berths.contains(s.berth)) { s.berth = 0; if (s.state != TrainState::AtStation) { s.phase = Phase::Sailing; this->Forget(s); } }
		else if (s.aim == Aim::Dock && !this->seen->berths.contains(s.goal)) this->Forget(s);
		else if (s.aim == Aim::None && s.phase == Phase::Anchored) s.searched = -100000;
	}
	this->SyncAll(scene);
}

void Ships::Step(Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	if (int32_t y = DateOf(scene.economy.clock.day).year; y != this->year) { if (this->year) this->YearEnds(scene); this->year = y; }
	this->Makers(this->model_year, !this->chart, this->random, scene);
	if (!this->chart) return;
	this->searches = 0;
	for (auto &[id, s] : this->ships) if ((tick + id * 7) % DAY_TICKS == 0) this->Day(s, scene);
	this->afloat.clear();
	for (auto &[id, s] : this->ships) if (this->Afloat(s)) this->afloat.push_back(&s);
	this->LeaveYards(scene);
	const std::vector<Ship *> all = this->afloat;
	for (Ship *s : all) {
		/* Its piece of the quay is free when it has sailed away. */
		if (s->behind && (s->phase != Phase::Sailing || s->along > s->Body() * 0.8)) s->behind = 0;
		if (s->state == TrainState::AtStation) { s->speed = 0; this->AtDock(*s, scene); } else this->Move(*s, scene);
	}
}

/* ---------------------------------------------------------------- Asked before a change */

std::string Ships::Danger(const Layout &next) const
{
	for (auto &[id, s] : this->ships) if (s.berth && !next.berths.contains(s.berth) && s.phase != Phase::Sailing) return s.name + " lies at this dock. Try again when it has left.";
	return "";
}
std::string Ships::Danger(const Harbours &next) const
{
	for (auto &[id, y] : this->harbours->yards) if (!next.yards.contains(id)) for (auto &[n, s] : this->ships) if (s.state == TrainState::InDepot && s.depot == id) return "There are ships in this shipyard. Sell them or send them away first.";
	return "";
}
std::string Ships::Danger(const Chart &next) const
{
	for (auto &[id, s] : this->ships) if (this->Afloat(s)) if (const int i = next.IndexOf(s.p); i >= 0 && !this->NarrowOf(s) && next.depth[size_t(i)] == 0 && this->chart && this->chart->depth[size_t(i)] != 0) return s.name + " is here. Try again when it has passed.";
	return "";
}

std::vector<std::string> Ships::CutOff(const ChartPtr &next, const Layout &layout, const Network *net, uint8_t except) const
{
	const FairwaysPtr later = net ? Fairways::Make(*net) : this->canals;
	std::vector<std::string> out;
	std::map<ShipSize, SeaPtr> after;
	for (auto &[id, s] : this->ships) {
		if (except && s.company == except) continue;
		const Sea *now = this->SeaOf(s.Model().size);
		if (!now) return out;
		SeaPtr &then = after[s.Model().size];
		if (!then) then = Sea::After(*now, next);
		/* Most changes mean nothing for a ship of this size. */
		if (!net && then->room.Shares(now->room)) continue;
		Vec2 from = s.p;
		if (!this->Afloat(s)) { auto y = this->harbours->yards.find(s.depot); if (y == this->harbours->yards.end()) continue; from = y->second.Gate(); }
		/* A ship in a canal counts from the place where its way comes to open water. */
		if (const Ship::Narrow *n = this->Afloat(s) ? this->NarrowOf(s) : nullptr) from = this->PointOf(s, n->to);
		auto joined = [&](const Sea &sea, Vec2 to) { const int a = sea.Nearest(from, 60), b = sea.Nearest(to, 60); return a >= 0 && b >= 0 && Joined(sea, &sea == now ? this->canals.get() : later.get(), sea.part[size_t(a)], sea.part[size_t(b)]); };
		bool bad = false;
		auto list = this->lists.find(s.list);
		if (list == this->lists.end()) continue;
		for (const Order &o : list->second.orders) {
			if (o.kind == OrderKind::Station) {
				bool could = false, can = false;
				for (auto &[n, b] : layout.berths) if (b.station == o.target && b.kind == StopKind::Dock) { const Vec2 to = MooringAt(b, DockLength(b) / 2, s.Beam(), s.Body()).before; could |= joined(*now, to) && DockFits(*now, b, s.Body()); can |= joined(*then, to) && DockFits(*then, b, s.Body()); }
				bad |= could && !can;
			} else {
				Vec2 to;
				if (auto b = this->harbours->buoys.find(o.target); o.kind == OrderKind::Waypoint && b != this->harbours->buoys.end()) to = b->second.p;
				else if (auto y = this->harbours->yards.find(o.target); o.kind == OrderKind::Depot && y != this->harbours->yards.end()) to = y->second.Gate();
				else continue;
				bad |= joined(*now, to) && !joined(*then, to);
			}
		}
		if (bad) out.push_back(s.name);
	}
	return out;
}

bool Ships::Loaded(ChartPtr now, const Network *net)
{
	if (net) this->canals = Fairways::Make(*net);
	this->chart = nullptr; this->seen = nullptr;
	this->seas.clear(); this->known.clear();
	for (auto &[id, s] : this->ships) Measure(s);
	if (!this->Healthy()) return false;
	for (auto &[id, s] : this->ships) this->Refresh(s);
	this->chart = std::move(now);
	return true;
}

} // namespace rv
