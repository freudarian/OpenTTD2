// Riverfold: ships in canals: each keeps to its lane, and they pass locks and meetings of canals in turn.
//
// A lane lies to the right of the middle. Two boats pass each other there without waiting. Only one ship at a time can be in a
// lock, or where canals meet: a Passage. It goes in only when there is a place for it behind that gate, so ships never block each
// other from both sides. Gates that stand so close that no ship fits between them are taken together, always in the same order.
#include "rv/canal.h"
#include "rv/leaf.h"
#include "rv/ships.h"
#include "rv/tuning.h"
#include <algorithm>

namespace rv {

using namespace tune;
static constexpr double DT = 0.05;

const Ship::Narrow *Ships::NarrowOf(const Ship &s) const
{
	if (s.way.size() < 2) return nullptr;
	for (const Ship::Narrow &n : s.narrows) if (s.along >= n.from && s.along < n.to - 0.05) return &n;
	return nullptr;
}

/** Metres to the right of the middle of the canal, at a place on its way. In a lock it is in the middle. */
double Ships::LaneAt(const Ship &s, double along) const
{
	double lane = CANAL_LANE;
	for (const Ship::Narrow &n : s.narrows) if (along > n.from - 1 && along < n.to + 1) lane += n.fan_a * SmoothStep(0, 90, n.a - along) + n.fan_b * SmoothStep(0, 90, along - n.b);
	for (const Passage &g : s.gates) if (g.lock) lane = std::min(lane, CANAL_LANE * SmoothStep(LOCK_ROOM / 2 - 5, LOCK_LINE - 6, std::abs(along - g.at)));
	return lane;
}
Vec2 Ships::LanePoint(const Ship &s, double along) const
{
	Vec2 dir;
	const Vec2 p = this->PointOf(s, along, &dir);
	return p + dir.Left() * this->LaneAt(s, along);
}

/** How far on the way of a ship another one is, within sight. -1: it is not there. */
double Ships::AheadOf(const Ship &s, const Ship &o, double *off, Vec2 *dir) const
{
	double best = 14, found = -1;
	size_t i = size_t(std::upper_bound(s.marks.begin(), s.marks.end(), s.along - 60) - s.marks.begin());
	for (i = std::max<size_t>(i, 1); i < s.way.size() && s.marks[i - 1] < s.along + CANAL_SIGHT; i++) {
		const Vec2 a = s.way[i - 1], d = s.way[i] - a, to = o.p - a;
		const double u = Clamp01(to.Dot(d) / std::max(d.Dot(d), 1e-9)), far = (to - d * u).Length();
		if (far >= best) continue;
		best = far; found = s.marks[i - 1] + (s.marks[i] - s.marks[i - 1]) * u;
		if (off) *off = d.Unit().Cross(to);
		if (dir) *dir = d.Unit();
	}
	return found;
}

/** Outside a canal the lanes go apart, as far as there is water. Then ships that wait to go in are not in the way of those that come out. */
void Ships::Fan(Ship &s) const
{
	const Sea *sea = this->SeaOf(s.Model().size);
	for (Ship::Narrow &n : s.narrows) for (bool in : {true, false}) {
		double &fan = in ? n.fan_a : n.fan_b;
		for (double wide : {24.0, 16.0, 8.0, 0.0}) {
			fan = wide;
			bool good = true;
			for (double d = 30; d <= (in ? n.a - n.from : n.to - n.b) && good; d += 15) { Vec2 dir; const double at = in ? n.a - d : n.b + d; const Vec2 p = this->PointOf(s, at, &dir); good = sea->Open(p + dir.Left() * (CANAL_LANE + wide * SmoothStep(0, 90, d))); }
			if (good) break;
		}
	}
}

bool Ships::SameDoor(const Ship &s, const Ship &o, double &mine, double &theirs) const
{
	auto next = [](const Ship &x) { for (const Ship::Narrow &n : x.narrows) if (x.along < n.a + CANAL_SIGHT && x.along < n.b) return &n; return static_cast<const Ship::Narrow *>(nullptr); };
	const Ship::Narrow *a = next(s), *b = next(o);
	if (!a || !b || o.phase != Ship::Phase::Sailing || std::abs(a->door.x - b->door.x) > 1 || std::abs(a->door.y - b->door.y) > 1) return false;
	mine = a->a - s.along; theirs = b->a - o.along;
	return mine > 0 && mine < 900 && theirs < 900;
}

bool Ships::DoorFree(const Ship &s) const
{
	double used = 0;
	for (const Ship *o : this->afloat) if (o != &s) {
		if (o->door_since >= 0 && (o->door - s.door).Length() < 1 && (s.door_since < 0 || o->door_since < s.door_since || (o->door_since == s.door_since && o->id < s.id))) return false;
		if (!o->called) continue;
		for (const Ship::Narrow &n : o->narrows) if (o->along < n.b) { if ((n.door - s.door).Length() < 1 && o->along - n.a < s.door_room) used += o->Body() + CANAL_GAP; break; }
	}
	return used + s.Body() <= s.door_room + DOOR_OUT;
}

bool Ships::AtDoor(Ship &s, Scene &scene)
{
	if (s.called || s.aim == Ship::Aim::Anchor || s.aim == Ship::Aim::None) return true;
	const Ship::Narrow *next = nullptr;
	for (const Ship::Narrow &n : s.narrows) if (n.from > s.along) { next = &n; break; }
	if (!next || next->a - s.along > DOOR_ASK) return true;
	s.door = next->door; s.door_room = CANAL_SIGHT * 2;
	for (const Passage &g : s.gates) if (g.at > next->a) { s.door_room = std::min(s.door_room, std::max(0.0, g.at - (g.lock ? LOCK_LINE : MEET_LINE) - next->a)); break; }
	if (this->DoorFree(s)) { s.called = true; return true; }
	const uint32_t goal = s.goal;
	this->GoAnchor(s, this->PointOf(s, std::max(0.0, next->a - DOOR_OUT)), scene);
	s.goal = goal; s.door_since = scene.economy.clock.tick;
	return false;
}

double Ships::Queue(const Ship &s) const
{
	double follow = 1e9, mine, theirs;
	if (s.narrows.empty()) return follow;
	for (const Ship *o : this->afloat) if (o != &s && this->SameDoor(s, *o, mine, theirs) && (theirs < mine || (theirs == mine && o->id < s.id))) follow = std::min(follow, s.along + mine - theirs - (o->Body() + s.Body()) / 2 - CANAL_GAP + o->speed * o->speed / (2 * SHIP_EASE * 1.3));
	return follow;
}

/** Who is before it, and whether there is a place behind the next gate. */
void Ships::LookAhead(Ship &s, int64_t tick)
{
	s.follow = this->Queue(s);
	s.room = !s.gates.empty();
	for (const Ship *o : this->afloat) {
		if (o == &s || (o->p - s.p).Length() > CANAL_SIGHT + o->Body()) continue;
		if (double a, b; this->SameDoor(s, *o, a, b)) { s.room &= b > a; continue; }
		double off = 0;
		Vec2 dir;
		const double at = this->AheadOf(s, *o, &off, &dir);
		if (at < 0) continue;
		const bool canal = this->NarrowOf(*o) != nullptr;
		const double same = o->dir.Dot(dir);
		if (at <= s.along + 0.5 && !(at > s.along - 0.5 && o->id < s.id)) continue;
		if (canal && same < 0.3) continue; // It keeps to the other side, or waits for its turn where canals meet.
		if (!canal && std::abs(off - this->LaneAt(s, at)) > (s.Beam() + o->Beam()) / 2 + 2 + std::abs(o->dir.Cross(dir)) * o->Body() / 2) continue;
		/* Somebody on open water who does not go away. After a while it goes on slowly. */
		if (!canal && s.waiting >= 0 && tick - s.waiting > SHIP_PATIENCE) continue;
		const double ahead = at - (o->Body() + s.Body()) / 2 - CANAL_GAP + (same > 0.3 ? o->speed * o->speed / (2 * SHIP_EASE * 1.3) : 0);
		s.follow = std::min(s.follow, ahead);
		if (!s.gates.empty() && at < s.gates.front().at) s.room = false;
	}
	if (s.follow < s.along + 1) { if (s.waiting < 0) s.waiting = tick; } else if (s.follow > 1e8) s.waiting = -1;
	if (s.room && !s.gates.front().taken) s.room = this->RoomBehind(s, 0);
}

static double Reach(const Passage &g) { return g.lock ? LOCK_ROOM / 2 : MEET_ROOM; }
static double Line(const Passage &g) { return g.lock ? LOCK_LINE : MEET_LINE; }
/** The last gate that must be taken together with this one: no ship fits between them. */
static size_t LastOf(const Ship &s, size_t gate)
{
	while (gate + 1 < s.gates.size() && s.gates[gate + 1].at - Line(s.gates[gate + 1]) - s.gates[gate].at - Reach(s.gates[gate]) < s.Body() + 1) gate++;
	return gate;
}

bool Ships::RoomBehind(const Ship &s, size_t gate) const
{
	gate = LastOf(s, gate);
	const Passage &g = s.gates[gate];
	const bool more = gate + 1 < s.gates.size();
	const double from = g.at + Reach(g), to = more ? s.gates[gate + 1].at - Line(s.gates[gate + 1]) : from + s.Body() + 30;
	double used = 0;
	for (const Ship *o : this->afloat) {
		if (o == &s || (o->p - s.p).Length() > CANAL_SIGHT + 400) continue;
		Vec2 dir;
		const double at = this->AheadOf(s, *o, nullptr, &dir);
		if (at < s.gates.front().at - Line(s.gates.front()) || at - o->Body() / 2 > to || o->dir.Dot(dir) < 0.3) continue;
		/* When the canal is free behind it, only those count that do not go on. */
		if (more || o->speed < 1) used += o->Body() + CANAL_GAP;
	}
	return used + s.Body() <= to - from + 0.01;
}

double Ships::Gates(Ship &s, Scene &scene)
{
	const double half = s.Body() / 2;
	while (!s.gates.empty() && s.along > s.gates.front().at + Reach(s.gates.front()) + half) s.gates.erase(s.gates.begin());
	if (s.gates.empty()) return 1e9;
	auto say = [&](const Passage &g, AtLock what) {
		const Lock *lock = g.lock && this->canals ? this->canals->LockOf(g.id) : nullptr;
		return !lock || !scene.locks || scene.locks->Use(*lock, s.id, g.upper, what);
	};
	Passage &g = s.gates.front();
	const double line = g.at - Line(g) - half - s.along;
	const size_t last = LastOf(s, 0);
	/* Its turn at the next one, together with those that stand close behind it. The same order for everybody: by number, locks first. */
	if (!g.taken && s.room && line < CANAL_IN) {
		std::vector<Passage *> all;
		for (size_t i = 0; i <= last; i++) all.push_back(&s.gates[i]);
		std::sort(all.begin(), all.end(), [](const Passage *a, const Passage *b) { return a->lock != b->lock ? a->lock : a->id < b->id; });
		for (Passage *w : all) {
			if (w->taken) continue;
			if (w->lock) { if (!say(*w, AtLock::Wait)) break; }
			else {
				bool free = true;
				for (const Ship *o : this->afloat) if (o != &s) for (const Passage &x : o->gates) free &= x.lock || x.id != w->id || !x.taken;
				if (!free) break;
			}
			w->taken = true;
		}
	}
	bool ready = true;
	for (size_t i = 0; i <= last; i++) ready &= s.gates[i].taken;
	/* The lock must hear from it in each step. */
	for (size_t i = 1; i < s.gates.size(); i++) if (s.gates[i].taken) say(s.gates[i], AtLock::Enter);
	double most = 1e9;
	if (g.lock && g.taken) {
		const double to = g.at - s.along;
		if (to > 0.15) { say(g, AtLock::Enter); most = to; }
		else if (std::abs(to) <= 0.15) { if (say(g, AtLock::Inside)) say(g, AtLock::Leave); else most = 0; }
		else say(g, AtLock::Leave);
	}
	if (!ready && line > -1) most = std::min(most, std::max(line, 0.0));
	return most;
}

double Ships::Leaves(const Ship &s, const Scene &scene, bool ask) const
{
	double most = 1e9;
	if (!scene.leaves || s.way.size() < 2) return most;
	const double half = s.Body() / 2, high = (s.Model().size.height + MAST_ROOM) / 10.0, brake = s.speed * s.speed / (2 * SHIP_EASE);
	/* So far before it that it has just gone up when the ship comes. */
	const double early = LEAF_STOP + brake + s.speed * (rv::Leaves::OPEN + rv::Leaves::WARN) / 20.0 + 20;
	for (const LeafSite &x : scene.leaves->Sites()) {
		if (high <= x.room || (x.p.XY() - s.p).Length() > early + half * 2 + x.half + 60) continue;
		/* Where its way crosses the bridge. */
		const double behind = s.along - half - x.side - 30, ahead = s.along + early + half + x.side + 30;
		for (size_t i = size_t(std::max<ptrdiff_t>(1, std::upper_bound(s.marks.begin(), s.marks.end(), behind) - s.marks.begin())); i < s.way.size() && s.marks[i - 1] < ahead; i++) {
			const Vec2 a = s.way[i - 1] - x.p.XY(), d = s.way[i] - s.way[i - 1];
			const double u = a.Cross(x.along), v = (a + d).Cross(x.along);
			if ((u < 0) == (v < 0)) continue;
			const double share = u / (u - v);
			if (std::abs((a + d * share).Dot(x.along)) > x.half + 12) continue;
			const double at = s.marks[i - 1] + (s.marks[i] - s.marks[i - 1]) * share, line = at - x.side - half - LEAF_STOP;
			if (s.along > at + x.side + half + 4 || line - s.along > early) continue;
			if (!ask) { if (s.along < line + 1 && !(scene.leaves->Up(x.id) >= 1)) most = std::min(most, line - s.along); continue; }
			/* When it is up and the ship cannot stop any more, it counts as below it. */
			const bool below = s.along > line + 0.5 || (scene.leaves->Up(x.id) >= 1 && line - s.along < brake);
			if (!scene.leaves->Ask(x.id, below) && !below) most = std::min(most, std::max(0.0, line - s.along));
		}
	}
	return most;
}

void Ships::SailNarrow(Ship &s, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	const Ship::Narrow n = *this->NarrowOf(s);
	if ((tick + s.id * 3) % SHIP_LOOK == 0) this->LookAhead(s, tick);
	s.limit = 1000;
	const double end = s.marks.back(), gate = this->Gates(s, scene);
	const double most = std::max(0.0, std::min({end - s.along, s.follow - s.along, gate, s.stopped ? 1e9 : this->Leaves(s, scene, true)}));
	double top = s.kmh / 3.6;
	if (s.along > n.a && s.along < n.b) top *= s.Model().river / 100.0;
	for (const Passage &g : s.gates) if (g.lock && std::abs(s.along - g.at) < LOCK_ROOM / 2 + s.Body() / 2) top = std::min(top, LOCK_SPEED);
	/* Slower in time, before it is in the lock. */
	for (const Passage &g : s.gates) if (g.lock && g.at > s.along) { top = std::min(top, std::sqrt(LOCK_SPEED * LOCK_SPEED + 2 * SHIP_EASE * std::max(0.0, g.at - LOCK_ROOM / 2 - s.Body() / 2 - s.along))); break; }
	top = std::min(top, std::sqrt(2 * SHIP_EASE * most) + (most > 0.05 ? 0.15 : 0));
	const double h = s.Body() * 0.42;
	const Vec2 lane = this->LanePoint(s, s.along), bow = this->LanePoint(s, std::min(end, s.along + h)), stern = this->LanePoint(s, std::max(0.0, s.along - h));
	const Vec2 course = (bow - stern).Length() > 1 ? (bow - stern).Unit() : s.dir;
	top *= std::clamp(s.dir.Dot(course) * 1.1, 0.12, 1.0);
	if (s.stopped || s.state == TrainState::Broken) top = 0;
	s.speed = s.speed < top ? std::min(top, s.speed + SHIP_PULL * DT) : std::max(top, s.speed - SHIP_EASE * 1.5 * DT);
	const double move = std::min(s.speed * DT, most);
	s.along += move; s.travelled += move;
	if (most <= 0) s.speed = 0;
	/* From its place on open water to its lane, and back. In bends a long ship lies a little to the inside, so that its ends don't reach the bank. */
	const double in = n.a - n.from;
	const double w = std::min(SmoothStep(0, std::clamp(in, 40.0, CANAL_SHIFT), s.along - n.from), SmoothStep(0, 40, n.to - s.along));
	Vec2 dir;
	const Vec2 middle = this->PointOf(s, s.along, &dir), beside = middle + dir.Left() * s.aside, good = lane * 0.5 + (bow + stern) * 0.25;
	const Vec2 to = beside + (good - beside) * w, off = to - s.p;
	/* No further than it sails, so that it never jumps. */
	const double far = move * 1.2 + (move > 0 ? 0.02 : 0);
	s.p = off.Length() <= far ? to : s.p + off.Unit() * far;
	if (w > 0.99) s.aside = s.lean = dir.Left().Dot(s.p - middle);
	if (move > 0 || w >= 1) this->Turn(s, course, (SHIP_TURN + s.speed / s.Body() * 1.5) * DT);
}

/* ---------------------------------------------------------------- When canals change */

bool Ships::Still(const Ship &s) const
{
	if (s.narrows.empty()) return true;
	if (!this->canals) return false;
	const double from = this->NarrowOf(s) ? s.along - s.Body() / 2 : s.along;
	for (const Ship::Narrow &n : s.narrows) for (double d = std::max(n.a + 2, from); d < n.b - 2; d += 40) {
		/* Short pieces of open water between two canals are a part of it. */
		const Vec2 p = this->PointOf(s, d);
		if (this->canals->Find(p, 3) < 0 && !(this->chart && this->SeaOf(s.Model().size)->Open(p))) return false;
	}
	for (const Passage &g : s.gates) if (g.lock ? !this->canals->LockOf(g.id) : std::none_of(this->canals->spots.begin(), this->canals->spots.end(), [&](const Fairways::Spot &x) { return x.node == g.id; })) return false;
	return true;
}

void Ships::SetCanals(const Network &net)
{
	this->canals = Fairways::Make(net);
	for (auto &[id, s] : this->ships) if (this->Afloat(s) && !this->Still(s)) { this->Forget(s); this->Drop(s); s.along = s.aside = s.lean = 0; }
}

std::string Ships::Danger(const Network &next) const
{
	FairwaysPtr after;
	bool made = false;
	for (auto &[id, s] : this->ships) {
		if (!this->Afloat(s) || !this->canals) continue;
		const Sea *sea = this->SeaOf(s.Model().size);
		if ((sea && sea->Open(s.p)) || this->canals->Find(s.p, CANAL_HALF) < 0) continue;
		if (!made) { after = Fairways::Make(next); made = true; }
		if (!after || after->Find(s.p, CANAL_HALF) < 0) return s.name + " is in this canal. Try again when it has passed.";
	}
	return "";
}

} // namespace rv
