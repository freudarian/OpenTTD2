// Riverfold: how everything on the roads drives: following, giving way, changing lanes, overtaking, and people's own cars.
//
// Nobody can drive through somebody else, because of two rules. On a lane everybody keeps a distance from which braking is
// enough. A crossing is only entered by who has a turn that no other one with a turn comes near, and room behind it.
#include "rv/bays.h"
#include "rv/coach.h"
#include "rv/leaf.h"
#include "rv/ring.h"
#include "rv/traffic.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

using namespace tune;

constexpr double DT = 0.05;

Traffic::Traffic(uint64_t seed) : lanes(std::make_shared<const Lanes>(std::make_shared<const Network>(), std::make_shared<const Streets>(), nullptr))
{
	this->random.state = seed;
	this->next = 1u << 28; // The numbers of trains, road vehicles and others never meet, because lines and news use both.
	this->Reset();
}

/* ---------------------------------------------------------------- Queues */

void Traffic::Reset()
{
	/* Only the lists where somebody was. */
	if (this->used_all) for (auto &q : this->queues) q.clear(); else for (int q : this->used) this->queues[size_t(q)].clear();
	this->used.clear(); this->used_all = false;
	this->queues.resize(size_t(this->lanes->queues));
	this->borrowed.clear();
	this->gate_of.clear();
	this->closed.clear();
}

void Traffic::Bind(Strip &s) const
{
	s.queue = -1; s.turn = nullptr;
	if (s.type == Strip::Type::Lane) s.queue = this->QueueOf(s.lane);
	if (s.type != Strip::Type::Turn) return;
	const uint32_t node = this->lanes->EndOf(s.lane);
	const Crossing *c = this->lanes->At(node);
	for (size_t i = 0; c && i < c->turns.size(); i++) if (c->turns[i].from == s.lane && c->turns[i].to == s.to) { s.turn = &c->turns[i]; s.queue = this->lanes->TurnBase(node) + int(i); }
}

/** Metres on the way into a depot until a tail is beside the lane. Whoever stood in front of the gate has its own front further along. */
static constexpr double OFF_LANE = DRIVEWAY + 4;

double Traffic::PlaceIn(const Mover &m, int queue) const
{
	double at = 0;
	for (const Strip &s : m.way) {
		if (s.queue == queue) return m.head - at + s.from;
		at += s.Length();
	}
	/* The lane that it leaves lies beside the last one. */
	return m.way.empty() ? 0 : m.head - at + m.way.back().Length() + m.way.back().from;
}

void Traffic::Enter(Mover &m, int queue, double at)
{
	std::vector<Mover *> &q = this->queues[size_t(queue)];
	if (q.empty() && !this->used_all) { if (this->used.size() < this->queues.size() / 2 + 64) this->used.push_back(queue); else this->used_all = true; }
	/* Who turns off into a depot or bay is counted on along the lane, past those who stand in front of it. It still is behind them, and before everybody who comes after its tail: otherwise a loaded game has another order. */
	auto turned = [&](const Mover &x, double place) { for (size_t n = 0; n + 1 < x.way.size(); n++) if (x.way[n].queue == queue) return x.way[n + 1].type == Strip::Type::In ? std::max(std::min(place, x.way[n].end), std::min(place - x.body, x.way[n].end + OFF_LANE)) : place; return place; };
	at = turned(m, at);
	size_t i = q.size();
	while (i > 0 && turned(*q[i - 1], this->PlaceIn(*q[i - 1], queue)) < at) i--;
	q.insert(q.begin() + ptrdiff_t(i), &m);
}
void Traffic::Leave(Mover &m, int queue)
{
	if (queue < 0) return;
	std::vector<Mover *> &q = this->queues[size_t(queue)];
	if (auto i = std::find(q.begin(), q.end(), &m); i != q.end()) q.erase(i);
}

void Traffic::Register(Mover &m)
{
	for (Strip &s : m.way) {
		this->Bind(s);
		if (s.yard) this->gate_of[s.yard] = m.key;
		if (s.queue >= 0 && !(m.passes && &s == &m.way.back())) this->Enter(m, s.queue, this->PlaceIn(m, s.queue));
	}
	m.ghost = m.old_lane >= 0 && !m.way.empty() ? this->QueueOf(Lane(m.way.back().lane, m.old_lane)) : -1;
	if (m.ghost >= 0) this->Enter(m, m.ghost, this->PlaceIn(m, m.ghost));
	for (const Borrowed &b : m.borrowed) this->borrowed[b.lane].push_back({m.key, b});
}
void Traffic::Unregister(Mover &m)
{
	for (Strip &s : m.way) { this->Leave(m, s.queue); if (s.yard) this->gate_of.erase(s.yard); }
	this->Leave(m, m.ghost);
	m.ghost = -1;
	this->GiveBack(m);
	if (Mover *o = m.passes ? this->Get(m.passes, true) : nullptr) o->passed_by = 0;
	if (Mover *o = m.passed_by ? this->Get(m.passed_by, true) : nullptr) o->passes = NOBODY; // It looks for a place in the lane by itself.
}

Mover *Traffic::Get(uint32_t key, bool)
{
	if (key & CAR) { auto c = this->cars.find(key & ~CAR); return c == this->cars.end() ? nullptr : &c->second; }
	auto v = this->vehicles.find(key);
	return v == this->vehicles.end() ? nullptr : &v->second;
}
const RoadVehicle *Traffic::Company(const Mover &m) const { return m.key & CAR ? nullptr : static_cast<const RoadVehicle *>(&m); }

Mover *Traffic::Before(int queue, double at, const Mover *not_me) const
{
	Mover *found = nullptr;
	for (Mover *m : this->queues[size_t(queue)]) { if (m == not_me) continue; if (this->PlaceIn(*m, queue) < at) break; found = m; }
	return found;
}
Mover *Traffic::Behind(int queue, double at, const Mover *not_me) const
{
	for (Mover *m : this->queues[size_t(queue)]) if (m != not_me && this->PlaceIn(*m, queue) < at) return m;
	return nullptr;
}

/** The room that somebody keeps in front when standing. For who overtakes it there must be a place. */
static double RoomFor(const Mover &m, const Mover *passer) { return ROAD_GAP + (m.passed_by && passer ? passer->body + 4 : 0); }

bool Traffic::MayJoin(const Mover &m, const Lane &lane, double at) const
{
	const int q = this->QueueOf(lane);
	const double v2 = m.speed * m.speed, stop = v2 / (2 * ROAD_BRAKE);
	if (const Mover *u = this->Before(q, at, &m)) {
		if (this->PlaceIn(*u, q) - u->body - at < ROAD_GAP + m.speed * REACTION + std::max(0.0, stop - u->speed * u->speed / (2 * ROAD_BRAKE))) return false;
	}
	if (const Mover *u = this->Behind(q, at, &m)) {
		const Mover *passer = u->passed_by && u->passed_by != m.key ? const_cast<Traffic *>(this)->Get(u->passed_by, true) : nullptr;
		if (at - m.body - this->PlaceIn(*u, q) < RoomFor(*u, passer) + u->speed * REACTION + std::max(0.0, u->speed * u->speed / (2 * ROAD_BRAKE) - stop)) return false;
	}
	if (auto b = this->borrowed.find(lane); b != this->borrowed.end()) for (auto &[who, x] : b->second) if (who != m.key && x.to > at - m.body - 1 && x.from < at + stop + 3) return false;
	return !this->Meets(lane, at);
}

/** Whether somebody who passes another one comes toward who begins here on this lane. It waits a moment, as it would in a real street. */
bool Traffic::Meets(const Lane &lane, double at) const
{
	if (auto b = this->borrowed.find(lane); b != this->borrowed.end()) for (auto &[who, x] : b->second) if (x.to > at && x.from < at + PASS_MOST) if (const Mover *m = const_cast<Traffic *>(this)->Get(who, true); m && m->passes && m->way.back().lane.edge == lane.edge && m->way.back().lane.forward != lane.forward) return true;
	return false;
}

/** Whether a driver who is on this lane against its direction, up to `from`, would meet nobody in so many seconds. What it can't see is not free. */
bool Traffic::Free(const Lane &lane, double from, double to, double seconds) const
{
	const double speed = this->lanes->Of(lane.edge)->speed, begin = this->lanes->Begin(lane);
	auto comes = [&](const Mover &m, double place) { return place - m.body < to && place + std::max(m.speed, std::min(m.top, speed)) * seconds + ROAD_GAP > from; };
	for (const Mover *u : this->queues[size_t(this->QueueOf(lane))]) {
		const int q = u->way.back().queue;
		if (comes(*u, this->PlaceIn(*u, this->QueueOf(lane)))) return false;
		/* Who passes another one is in no list, and comes back in front of it. */
		if (const Mover *w = u->passed_by ? const_cast<Traffic *>(this)->Get(u->passed_by, true) : nullptr; w && w->way.back().queue == q && comes(*w, this->PlaceIn(*w, q))) return false;
	}
	if (from - speed * seconds > begin) return this->Sees(lane, to, from - speed * seconds);
	if (!this->Sees(lane, to, begin)) return false;
	/* Over the crossing it sees who comes, but not where they go. */
	for (const Turn &t : this->lanes->At(this->lanes->EndOf({lane.edge, !lane.forward}))->turns) if (t.to == lane) {
		const int q = this->QueueOf(t.from);
		for (const Mover *u : this->queues[size_t(q)]) if (u->speed > 1 && (u->route.empty() || u->route.front() == lane) && comes(*u, begin - t.length - this->lanes->End(t.from) + this->PlaceIn(*u, q))) return false;
	}
	return true;
}

/** Whether a driver sees the road between two places of a lane, looking against its direction: houses and trees hide it behind a bend, and the road itself behind a hilltop. */
bool Traffic::Sees(const Lane &lane, double from, double to) const
{
	constexpr double EYES = 1.2, STEP = 5;
	const Edge &e = this->lanes->Get(lane.edge);
	const double wide = RulesOf(e).side + 2;
	const Vec3 eye = this->lanes->Point(lane, from);
	const Vec2 on = this->lanes->Direction(lane, from) * -1, side = on.Left();
	double left = 1e9, right = -1e9, high = -1e9;
	for (double s = from - STEP; s > to - STEP; s -= STEP) {
		const Vec3 p = this->lanes->Point(lane, std::max(s, to));
		const Vec2 d = p.XY() - eye.XY();
		const double ahead = d.Dot(on), aside = d.Dot(side);
		if (ahead < 1) return false;
		if (aside / ahead > left || aside / ahead < right || (p.z - eye.z) / ahead < high) return false;
		left = std::min(left, (aside + wide) / ahead); right = std::max(right, (aside - wide) / ahead); high = std::max(high, (p.z - eye.z - EYES) / ahead);
	}
	return true;
}

/** The same for who waits beside the road, at a gate or in a bay. In a queue that creeps along there is never a gap, so after a while the next one that still can lets it in. */
bool Traffic::LetIn(Mover &m, const Lane &lane, double at, int64_t tick)
{
	this->GiveBack(m);
	if (this->MayJoin(m, lane, at)) return true;
	if (m.waiting < 0) m.waiting = tick;
	if (tick - m.waiting < ROAD_PATIENCE) return false;
	/* Who stands half a metre inside doesn't go on, and must still leave room enough. */
	const double from = at - m.body - ROAD_GAP - 1, to = at + ROAD_GAP;
	if (auto b = this->borrowed.find(lane); b != this->borrowed.end()) for (auto &[who, x] : b->second) if (x.to > from && x.from < to) return false;
	/* Nobody may stand on the rails for it. */
	const Street &street = *this->lanes->Of(lane.edge);
	for (const Gate &g : street.gates) if (const double end = lane.forward ? g.to : street.length - g.from; end > from - 25 && end < to) return false;
	m.borrowed.push_back({lane, from, to});
	this->borrowed[lane].push_back({m.key, m.borrowed.back()});
	return false;
}

bool Traffic::Borrow(Mover &m, const Lane &lane, double from, double to)
{
	const int q = this->QueueOf(lane);
	for (const Mover *u : this->queues[size_t(q)]) {
		const double p = this->PlaceIn(*u, q);
		if (u == &m || p - u->body > to) continue;
		if (p + u->speed * u->speed / (2 * ROAD_EASE) + u->speed * REACTION + 3 > from) return false;
	}
	std::vector<std::pair<uint32_t, Borrowed>> &all = this->borrowed[lane];
	for (auto &[who, b] : all) if (b.to > from && b.from < to) return false;
	m.borrowed.push_back({lane, from, to});
	all.push_back({m.key, m.borrowed.back()});
	return true;
}
bool Traffic::Across(Mover &m, double run)
{
	const Lane own = m.way.back().lane;
	const Way back{own.edge, !own.forward};
	const int q = m.way.back().queue;
	const double length = this->lanes->Of(own.edge)->length, head = this->PlaceIn(m, q), tail = head - m.body;
	/* The next one behind it may stand close: then the tram goes to the side first. */
	if (const Mover *u = this->Behind(q, head, &m)) run = std::min(run, tail - 1 - this->PlaceIn(*u, q) - u->speed * u->speed / (2 * ROAD_EASE) - u->speed * REACTION);
	if (run < 0.4) return false;
	bool all = true;
	for (int i = own.index + 1; i < this->lanes->LanesOf(own) && all; i++) all = this->Borrow(m, Lane(own, i), tail - run, head + 1);
	for (int i = this->lanes->LanesOf(back) - 1; i > 0 && all; i--) all = this->Borrow(m, Lane(back, i), length - head - 1, length - tail + run);
	if (!all) { this->GiveBack(m); return false; }
	m.borrowed.push_back({own, tail - run, head + 1});
	this->borrowed[own].push_back({m.key, m.borrowed.back()});
	return true;
}
void Traffic::GiveBack(Mover &m)
{
	for (const Borrowed &b : m.borrowed) if (auto l = this->borrowed.find(b.lane); l != this->borrowed.end()) {
		std::erase_if(l->second, [&](auto &x) { return x.first == m.key; });
		if (l->second.empty()) this->borrowed.erase(l);
	}
	m.borrowed.clear();
}

/* ---------------------------------------------------------------- Crossings */

bool Traffic::MayUse(const Mover &m, uint32_t edge) const
{
	const Street &s = *this->lanes->Of(edge);
	const RoadVehicle *v = this->Company(m);
	return v && v->Model().tram ? s.tram : s.cars;
}

/** The bus, truck or tram of a company that comes up behind a carriage, or null. */
const RoadVehicle *Traffic::Chased(const Mover &m) const
{
	const int q = m.way.back().queue;
	const double place = this->PlaceIn(m, q);
	const Mover *u = this->Behind(q, place, &m);
	return u && place - m.body - this->PlaceIn(*u, q) < CART_LOOKS ? this->Company(*u) : nullptr;
}

/** The turn that somebody wants to take now. False: none leads there from its lane. */
bool Traffic::Choose(Mover &m, uint16_t &turn)
{
	std::vector<uint16_t> can;
	const Lane &lane = m.way.back().lane;
	const RoadVehicle *v = this->Company(m);
	const bool tram = v && v->Model().tram;
	if (m.route.empty()) {
		if (v) return false;
		/* A car just drives around. It only goes back where it must. */
		this->lanes->TurnsFrom(lane, {}, can);
		const Crossing &c = *this->lanes->At(this->lanes->EndOf(lane));
		std::erase_if(can, [&](uint16_t i) { return !this->MayUse(m, c.turns[i].to.edge) || this->lanes->streets->works.contains(c.turns[i].to.edge); });
		if (std::vector<uint16_t> on = can; std::erase_if(on, [&](uint16_t i) { return c.turns[i].back; }), !on.empty()) can = on;
		/* Carts stay in the town: on a country road they would hold up every truck. And off the rails, where a tram can't pass them. */
		if (static_cast<Car &>(m).Cart()) if (std::vector<uint16_t> on = can; std::erase_if(on, [&](uint16_t i) { const Edge &e = this->lanes->Get(c.turns[i].to.edge); return e.road == RoadKind::Country || e.road == RoadKind::Highway || e.tram; }), !on.empty()) can = on;
		/* Who has a bus behind it takes another road than the bus. */
		if (static_cast<Car &>(m).Cart()) if (const RoadVehicle *bus = this->Chased(m); bus && !bus->route.empty()) if (std::vector<uint16_t> on = can; std::erase_if(on, [&](uint16_t i) { return static_cast<const Way &>(c.turns[i].to) == bus->route.front(); }), !on.empty()) can = on;
		if (can.empty()) return false;
		const uint32_t luck = this->random.Below(uint32_t(can.size()));
		const Way way = c.turns[can[luck]].to;
		/* Tolls keep some away, when there is another road. */
		if (const int toll = this->lanes->Get(way.edge).toll) {
			std::vector<uint16_t> free = can;
			std::erase_if(free, [&](uint16_t i) { return this->lanes->Get(c.turns[i].to.edge).toll > 0; });
			if (!free.empty()) if (const uint32_t mood = this->random.Below(100); mood < uint32_t(toll) * 25) {
				const uint32_t other = this->random.Below(uint32_t(free.size()));
				m.route.push_back(c.turns[free[other]].to);
				this->lanes->TurnsFrom(lane, m.route.front(), can);
				if (can.empty()) return false;
				turn = can[0];
				return true;
			}
		}
		m.route.push_back(way);
	}
	this->lanes->TurnsFrom(lane, m.route.front(), can, tram);
	if (can.empty()) return false;
	turn = can[0];
	return true;
}

/** On to a roundabout only while it is at most half full. When all its parts are taken, nobody there can drive on. */
bool Traffic::RingFree(Mover &m, Way from, Way to) const
{
	if (!OnRing(this->lanes->Get(to.edge)) || OnRing(this->lanes->Get(from.edge))) return true;
	double room = 0, used = 0;
	Way w = to;
	for (int k = 0; k < 16; k++) {
		room += this->lanes->End(w) - this->lanes->Begin(w);
		for (const Mover *u : this->queues[size_t(this->QueueOf(Lane(w, 0)))]) { used += u->body; m.blocker = u->key; }
		const Crossing &c = *this->lanes->At(this->lanes->EndOf(w));
		const Turn *on = nullptr;
		for (const Turn &t : c.turns) if (static_cast<const Way &>(t.from) == w && OnRing(this->lanes->Get(t.to.edge))) on = &t;
		if (!on || static_cast<const Way &>(on->to) == to) break;
		w = on->to;
	}
	return used <= 0 || used + m.body < room / 2 + 1;
}

/** Takes the turn, and as many more as are needed until there is room for the whole vehicle. @param force Also when it will stand on the crossing. @param conflict Somebody else is in the way on the crossing. */
bool Traffic::Grant(Mover &m, bool force, bool &conflict, uint16_t &turn)
{
	conflict = false;
	std::vector<Strip> more;
	std::deque<Way> route = m.route;
	Lane from = m.way.back().lane;
	double room = 0;
	const double need = m.body + ROAD_GAP;
	const RoadVehicle *v = this->Company(m);
	const bool tram = v && v->Model().tram;
	for (int k = 0; k < 5; k++) {
		const uint32_t node = this->lanes->EndOf(from);
		const Crossing &c = *this->lanes->At(node);
		uint16_t i = turn;
		if (k > 0) {
			if (route.empty()) break; // It stops there.
			std::vector<uint16_t> can;
			this->lanes->TurnsFrom(from, route.front(), can, tram);
			if (can.empty()) return false;
			i = can[0];
		}
		const Turn &t = c.turns[i];
		for (const Turn::Meet &meet : t.meets) {
			const int q = this->lanes->TurnBase(node) + meet.other;
			for (const Mover *u : this->queues[size_t(q)]) if (u != &m && this->PlaceIn(*u, q) - u->body < c.turns[meet.other].Meets(i)->clear) { conflict = k == 0; m.blocker = u->key; return false; }
		}
		if (k == 0 && !force && (!this->RingFree(m, from, t.to) || this->Meets(t.to, this->lanes->Begin(t.to)))) return false;
		/* How much of the next lane is free. Those who have a turn on to it, but are not there yet, need room as well. */
		const double begin = this->lanes->Begin(t.to), end = this->lanes->End(t.to);
		const int q = this->QueueOf(t.to);
		double taken = 0, free = end - begin;
		bool through = true;
		for (size_t n = this->queues[size_t(q)].size(); n-- > 0;) {
			const Mover &u = *this->queues[size_t(q)][n];
			if (&u == &m) { conflict = true; return false; } // A loop so short that its own tail is still there.
			const double tail = this->PlaceIn(u, q) - u.body - begin;
			m.blocker = u.key;
			if (tail < 0) { taken += u.body + ROAD_GAP; continue; }
			free = std::min(free, tail + 0.9 * u.speed * u.speed / (2 * ROAD_BRAKE));
			through = false;
			break;
		}
		if (auto b = this->borrowed.find(t.to); b != this->borrowed.end()) for (auto &[who, x] : b->second) if (who != m.key && x.to > begin) { free = std::min(free, x.from - 1 - begin); through = false; }
		free -= taken;
		Strip a, b;
		a.type = Strip::Type::Turn; a.lane = from; a.to = t.to; a.end = t.length;
		b.lane = t.to; b.from = begin; b.end = end;
		more.push_back(a); more.push_back(b);
		if (!route.empty()) route.pop_front();
		room += free;
		if (room >= need || (route.empty() && !(m.key & CAR) && free >= end - begin - 0.01) || (force && taken <= 0 && free >= 0)) break;
		if (!through || taken > 0) return false;
		room += t.length;
		from = t.to;
		if (k == 4) return false;
	}
	m.route = route;
	for (Strip &s : more) {
		this->Bind(s);
		m.way.push_back(s);
		this->Enter(m, s.queue, this->PlaceIn(m, s.queue));
	}
	m.waiting = -1; m.blocker = 0;
	return true;
}

/** Turns from adjacent lanes on the same road share a phase. */
static std::vector<Way> LightArms(const Crossing &c)
{
	std::vector<Way> arms;
	arms.reserve(c.arms);
	for (const Turn &t : c.turns) if (arms.empty() || arms.back() != static_cast<const Way &>(t.from)) arms.push_back(t.from);
	return arms;
}

static Traffic::Lamp PhaseLamp(const Crossing &c, Way now, Way from)
{
	if (c.open) return Traffic::Lamp::None;
	if (now == from) return Traffic::Lamp::Green;
	for (const Turn &t : c.turns) if (static_cast<const Way &>(t.from) == now && t.to.edge == from.edge && t.to.forward != from.forward && std::abs(t.bend) < 0.6) return Traffic::Lamp::Green;
	return Traffic::Lamp::Red;
}

/** Whether those in front of somebody wait for each other in a circle. Not when the first of them loads, is broken down, or drives on: that ends by itself. */
bool Traffic::Circle(const Mover &m)
{
	std::vector<uint32_t> seen{m.key};
	for (const Mover *x = &m; seen.size() < 200;) {
		const Mover *next = nullptr;
		for (const Strip &s : x->way) {
			if (s.queue < 0) continue;
			const double at = this->PlaceIn(*x, s.queue);
			const Mover *u = this->Before(s.queue, at, x);
			if (!u) continue;
			if (this->PlaceIn(*u, s.queue) - u->body - at < 12) next = u;
			break;
		}
		if (!next && x->blocker) next = this->Get(x->blocker, true);
		if (!next) return true; // Nobody knows, so it may try.
		if (next->speed > 0.5) return false;
		if (const RoadVehicle *v = this->Company(*next); v && v->state != TrainState::Driving) return false;
		if (std::find(seen.begin(), seen.end(), next->key) != seen.end()) return true;
		seen.push_back(next->key);
		x = next;
	}
	return true;
}

Traffic::Lamp Traffic::LampOf(uint32_t node, Way from) const
{
	const Crossing *c = this->lanes->At(node);
	auto j = this->junctions.find(node);
	if (!c || c->open || c->arms < 3 || j == this->junctions.end() || !j->second.lights) return Lamp::None;
	const auto arms = LightArms(*c);
	if (arms.empty()) return Lamp::None;
	return PhaseLamp(*c, arms[j->second.phase % arms.size()], from);
}

void Traffic::Lights(int64_t tick)
{
	std::vector<uint32_t> calm;
	for (auto &[node, j] : this->junctions) {
		const Crossing *c = this->lanes->At(node);
		if (!c || c->arms < 3 || c->ring) { calm.push_back(node); continue; }
		auto rule = this->lanes->streets->rules.find(node);
		const Rule r = rule == this->lanes->streets->rules.end() ? Rule::Auto : rule->second;
		if (tick % 200 == 0) j.busy -= j.busy / 12;
		const bool had = j.lights;
		if (r == Rule::Auto) { if (j.busy > BUSY_LIGHTS && this->model_year >= LIGHTS_YEAR) j.lights = true; else if (j.busy < BUSY_CALM) j.lights = false; }
		else j.lights = r == Rule::Lights;
		if (j.lights && !had) j.since = tick;
		if (!j.lights) { if (j.busy < 12 && r != Rule::Lights) calm.push_back(node); continue; }
		if (tick - j.since < GREEN_TICKS || tick % 10) continue;
		/* The next arm where somebody waits. While nobody does, or more keep coming, it stays green. */
		const auto arms = LightArms(*c);
		if (arms.empty()) continue;
		const Way now = arms[j.phase % arms.size()];
		auto comes = [&](Way w, double reach) {
			for (int i = 0; i < this->lanes->LanesOf(w); i++) {
				const int q = this->QueueOf(Lane(w, i));
				for (const Mover *m : this->queues[size_t(q)]) if (m->way.back().queue == q && this->lanes->End(w) - this->PlaceIn(*m, q) < reach) return true;
			}
			return false;
		};
		if (tick - j.since < GREEN_MOST && std::any_of(arms.begin(), arms.end(), [&](Way w) {
			return PhaseLamp(*c, now, w) == Lamp::Green && comes(w, 25);
		})) continue;
		for (size_t k = 1; k < arms.size(); k++) {
			const size_t i = (j.phase + k) % arms.size();
			if (PhaseLamp(*c, now, arms[i]) == Lamp::Green || !comes(arms[i], 40)) continue;
			j.phase = uint8_t(i); j.since = tick;
			break;
		}
	}
	for (uint32_t node : calm) this->junctions.erase(node);
	if (tick % 200 == 0) for (auto &[node, rule] : this->lanes->streets->rules) if (rule == Rule::Lights) this->junctions[node];
}

void Traffic::Ask(int64_t tick)
{
	struct Asker { uint32_t node; int64_t order; int rank; uint32_t key; Mover *m; };
	std::vector<Asker> all;
	auto look = [&](Mover &m) {
		if (m.way.empty() || m.way.back().type != Strip::Type::Lane || m.passes || m.old_lane >= 0) return;
		const Strip &lane = m.way.back();
		const double place = this->PlaceIn(m, lane.queue);
		double rest = lane.end - place;
		/* Rails so close to the crossing that it can't stand behind them: it waits before the rails, so it asks from there. */
		const Street &street = *this->lanes->Of(lane.lane.edge);
		for (const Gate &g : street.gates) {
			const double from = lane.lane.forward ? g.from : street.length - g.to, to = from + g.to - g.from;
			if (!g.leaf && from >= place && lane.end - to < m.body + 1 && !this->closed.contains({lane.lane.edge, uint32_t(&g - street.gates.data())})) rest = std::min(rest, from - place);
		}
		if (rest > m.speed * m.speed / (2 * ROAD_EASE) + m.speed * 0.6 + 8) return;
		if (const RoadVehicle *v = this->Company(m)) {
			if (v->stopped || v->state != TrainState::Driving || m.route.empty()) return;
			if (v->Model().tram && v->Model().cab && m.route.front().edge == lane.lane.edge) return; // It changes its direction here.
		}
		/* Only the first one on the lane. */
		const std::vector<Mover *> &q = this->queues[size_t(lane.queue)];
		auto i = std::find(q.begin(), q.end(), &m);
		if (i == q.end() || (i != q.begin() && (*(i - 1))->way.back().queue == lane.queue)) return;
		const int64_t since = m.waiting < 0 ? tick : m.waiting;
		all.push_back({this->lanes->EndOf(lane.lane), tick - since > ROAD_PATIENCE ? since - (int64_t(1) << 40) : since, this->lanes->Of(lane.lane.edge)->rank, m.key, &m});
	};
	for (auto &[id, v] : this->vehicles) look(v);
	for (auto &[id, c] : this->cars) look(c);
	std::sort(all.begin(), all.end(), [](const Asker &a, const Asker &b) {
		if (a.node != b.node) return a.node < b.node;
		const bool ra = a.order < 0, rb = b.order < 0; // Those who have waited too long come first.
		if (ra != rb) return ra;
		if (!ra && a.rank != b.rank) return a.rank > b.rank;
		return a.order != b.order ? a.order < b.order : a.key < b.key;
	});
	std::vector<uint16_t> held;
	uint32_t node = 0;
	for (const Asker &a : all) {
		if (a.node != node) { held.clear(); node = a.node; }
		Mover &m = *a.m;
		const Crossing &c = *this->lanes->At(node);
		uint16_t turn = 0;
		bool conflict = false, done = false;
		if (this->Choose(m, turn)) {
			bool free = this->LampOf(node, m.way.back().lane) != Lamp::Red;
			for (uint16_t h : held) free &= h == turn || !c.turns[turn].Meets(h);
			done = free && this->Grant(m, false, conflict, turn);
			if (!done && conflict) held.push_back(turn);
		}
		if (done || m.speed > 0.5) continue;
		if (m.waiting < 0) m.waiting = tick;
		if (c.arms > 2 && !c.ring) this->junctions[node].busy++;
		if (tick - m.waiting < ROAD_LOST || (tick + a.key) % 20) continue;
		/* When all wait for each other in a circle, each drives as far as there is room, and stands on the crossing. That gives the one behind it some room, and so on. */
		if (this->Circle(m) && this->Choose(m, turn) && this->Grant(m, true, conflict, turn)) continue;
		/* Any way out, and then it looks again. */
		std::vector<uint16_t> can;
		const RoadVehicle *v = this->Company(m);
		const bool tram = v && v->Model().tram;
		this->lanes->TurnsFrom(m.way.back().lane, {}, can, tram);
		for (uint16_t i : can) {
			if (!this->MayUse(m, c.turns[i].to.edge) || (c.turns[i].back && tram)) continue;
			const std::deque<Way> old = m.route;
			m.route.assign(1, c.turns[i].to);
			if (!this->Grant(m, false, conflict, i)) { m.route = old; continue; }
			m.route.clear();
			if (!(m.key & CAR)) this->Forget(static_cast<RoadVehicle &>(m));
			break;
		}
	}
}

/** Who stands where a tram wants to be after it has changed its direction. */
const Mover *Traffic::InWay(const RoadVehicle &v) const
{
	const Strip &s = v.way.back();
	const Lane to(Way{s.lane.edge, !s.lane.forward}, 0);
	const double at = this->lanes->Of(s.lane.edge)->length - this->PlaceIn(v, s.queue) + v.body;
	const int q = this->QueueOf(to);
	const Mover *found = this->Behind(q, at, &v);
	if (!found || this->PlaceIn(*found, q) < at - v.body - 2 * ROAD_GAP - 1) if (const Mover *u = this->Before(q, at, &v)) found = u;
	if (!found) if (auto b = this->borrowed.find(to); b != this->borrowed.end()) for (auto &[who, x] : b->second) if (who != v.key) found = const_cast<Traffic *>(this)->Get(who, true);
	return found;
}

/** Whether it waits for a closed level crossing or an open bridge. That can take long, but it ends. */
bool Traffic::AtGate(const Mover &m) const
{
	for (const Strip &s : m.way) if (s.type == Strip::Type::Lane) for (size_t i = 0; i < this->lanes->Of(s.lane.edge)->gates.size(); i++) if (this->GateClosed(s.lane.edge, i)) return true;
	return false;
}

/** Who must go on before this one can. */
const Mover *Traffic::Ahead(const Mover &m) const
{
	const RoadVehicle *v = this->Company(m);
	if (v && v->state == TrainState::Turning && v->timer < 0) return this->InWay(*v); // It wants to go back, and the other side is not free.
	/* On the other side of the road: it comes back when the ones beside it move on. */
	if (m.passes && m.way.back().queue >= 0) if (const Mover *next = this->Before(m.way.back().queue, this->PlaceIn(m, m.way.back().queue) - m.body, &m)) return next;
	const Mover *next = nullptr;
	double at = 0;
	for (const Strip &s : m.way) {
		at += s.Length();
		if (at < m.head || s.queue < 0) continue;
		const std::vector<Mover *> &q = this->queues[size_t(s.queue)];
		double gap = 1e9;
		if (auto i = std::find(q.begin(), q.end(), &m); i != q.end() && i != q.begin()) { next = *(i - 1); gap = this->PlaceIn(*next, s.queue) - next->body - this->PlaceIn(m, s.queue); }
		/* Or it keeps clear of a place that somebody needs to cross the road. */
		if (s.type == Strip::Type::Lane) if (auto b = this->borrowed.find(s.lane); b != this->borrowed.end()) for (auto &[who, x] : b->second) {
			const double away = at - s.Length() - m.head + x.from - s.from;
			if (who != m.key && away > -0.5 && away < gap) if (const Mover *u = const_cast<Traffic *>(this)->Get(who, true)) { next = u; gap = away; }
		}
		if (next) return next;
	}
	return m.blocker ? const_cast<Traffic *>(this)->Get(m.blocker, true) : nullptr;
}

bool Traffic::Jammed(const Mover &m) const
{
	const Mover *now = &m;
	for (int step = 0; step < 300; step++) {
		if (now->speed > 0.3) return false;
		const RoadVehicle *v = this->Company(*now);
		const bool turns = v && v->state == TrainState::Turning && v->timer < 0;
		if (v && ((v->state != TrainState::Driving && !turns) || v->stopped || v->way.empty())) return false; // Somebody loads there, or has broken down.
		const Mover *next = this->Ahead(*now);
		if (!next) return !turns && step == 0 && m.way.back().type == Strip::Type::Lane && !this->AtGate(m); // Nobody is in its way, and still it stands.
		if (next == &m) return true;
		now = next;
	}
	return false; // It waits behind a circle of others.
}

const RoadVehicle *Traffic::Keeper(const RoadVehicle &v) const
{
	auto goal = [&](const RoadVehicle &x) { const Order *o = this->OrderOf(x); return o && !x.to_depot ? o->target : 0; };
	uint32_t between = 0;
	const Mover *now = &v;
	for (int step = 0; step < 100; step++) {
		now = this->Ahead(*now);
		if (!now) return nullptr;
		const RoadVehicle *o = this->Company(*now);
		if (!o) continue;
		if (o->state == TrainState::AtStation) return (o->caller.load == Loading::FullAll || o->caller.load == Loading::FullAny) && goal(v) != o->visited && (!between || between == o->visited) ? o : nullptr;
		if (!goal(*o) || (between && goal(*o) != between)) return nullptr;
		between = goal(*o);
	}
	return nullptr;
}

/* ---------------------------------------------------------------- Driving */

static double SafeSpeed(double gap, double other) { const double b = ROAD_BRAKE * REACTION; return std::max(0.0, std::sqrt(b * b + other * other + 2 * ROAD_BRAKE * std::max(0.0, gap)) - b); }
static double Towards(double rest) { return rest <= 0 ? 0 : std::max(0.15, std::sqrt(2 * ROAD_EASE * rest)); }

/** Seconds until who overtakes is so far to the side that it no longer touches the one in front. */
static double AsideIn(const Mover &m) { return std::max(0.0, PASS_CLEAR - std::abs(m.shift)) / (SIDEWAYS * 1.6); }

/** The highest speed that is safe now. @param stop_at Along the last lane, or below 0. @param rest Metres to a place that it may not pass. */
double Traffic::Allowed(Mover &m, double stop_at, double &rest) const
{
	double allowed = m.top;
	rest = 1e9;
	const double look = m.speed * m.speed / (2 * ROAD_EASE) + 14, tail = m.Tail();
	auto limit = [&](double ahead, double v) { allowed = std::min(allowed, ahead <= 0 ? v : std::sqrt(v * v + 2 * ROAD_EASE * ahead)); };
	auto line = [&](double ahead) { rest = std::min(rest, ahead); allowed = std::min(allowed, Towards(ahead)); };
	const Mover *me = &m, *passed = m.passes ? const_cast<Traffic *>(this)->Get(m.passes, true) : nullptr;
	auto follow = [&](int queue, bool last) {
		const std::vector<Mover *> &q = this->queues[size_t(queue)];
		auto i = std::find(q.begin(), q.end(), last && passed ? passed : me);
		if (i == q.end() || i == q.begin()) return false;
		const Mover *passer = m.passed_by ? const_cast<Traffic *>(this)->Get(m.passed_by, true) : nullptr;
		do {
			const Mover &u = **--i;
			const double gap = this->PlaceIn(u, queue) - u.body - this->PlaceIn(m, queue);
			const double safe = SafeSpeed(gap - RoomFor(m, passer), u.speed);
			allowed = std::min(allowed, safe < 0.1 ? 0 : safe); // Or it would creep on for ever.
			rest = std::min(rest, std::max(0.0, gap - 0.5));
		} while (i != q.begin() && (*i)->way.back().type == Strip::Type::In); // That one leaves the lane, and somebody may stand just behind the gate.
		return true;
	};
	if (m.ghost >= 0) follow(m.ghost, false);
	double at = 0;
	bool found = false;
	for (size_t k = 0; k < m.way.size(); k++) {
		const Strip &s = m.way[k];
		const double length = s.Length(), start = at - m.head; // From its front to the start of this strip.
		at += length;
		const bool last = k + 1 == m.way.size();
		if (at < tail && !last) continue; // Behind the end of the last one it can stand after a crossing has grown over it: then it may not go on either.
		if (start > look) break;
		const bool ahead = at > m.head || last;
		if (s.type == Strip::Type::Turn) limit(start, s.turn->speed);
		else if (s.type != Strip::Type::Lane) limit(start, DRIVEWAY_SPEED);
		if (ahead && !found && s.queue >= 0) found = follow(s.queue, last);
		if (s.type != Strip::Type::Lane) {
			if (last) rest = std::min(rest, at - m.head);
			if (last && !s.yard && !s.court) line(at - m.head); // It stops before the back wall.
			/* Behind the next one in a yard. */
			if (last && s.court) { if (s.type == Strip::Type::In) line(std::max(0.0, start + s.across + this->CourtOf(s.court, me, -start - s.across).in - ROAD_GAP)); else line(std::max(0.0, at - m.head - this->CourtOf(s.court, me, m.head - at).out - ROAD_GAP)); }
			continue;
		}
		const Street &street = *this->lanes->Of(s.lane.edge);
		limit(start, street.speed);
		auto away = [&](double place) { return start + place - s.from; };
		for (const Street::Slow &x : street.slow) {
			const double a = away(s.lane.forward ? x.from : street.length - x.to), b = a + x.to - x.from;
			if (b > -m.body && a < look) limit(a, x.speed);
		}
		if (!ahead) continue;
		for (const Gate &g : street.gates) {
			const double from = s.lane.forward ? g.from : street.length - g.to, to = from + g.to - g.from, a = away(from);
			if (a < 0 || a > look) continue;
			const uint32_t number = uint32_t(&g - street.gates.data());
			bool wait = this->closed.contains({s.lane.edge, number}) && a > m.speed * m.speed / (2 * ROAD_BRAKE * 1.5);
			/* On a bridge that opens they may stand. Then it opens when they are gone. */
			if (g.leaf) { if (wait) line(a - 0.3); continue; }
			/* Never stop on the rails: there must be room behind them. */
			if (last && s.end - to < m.body + 1 && !(stop_at > to + m.body + 1)) wait = true;
			if (const Mover *u = this->Before(s.queue, from + 0.01, &m); u && this->PlaceIn(*u, s.queue) - u->body + 0.9 * u->speed * u->speed / (2 * ROAD_BRAKE) < to + m.body + ROAD_GAP) wait = true;
			if (wait) line(a - 0.3);
		}
		if (!this->borrowed.empty()) if (auto b = this->borrowed.find(s.lane); b != this->borrowed.end()) for (auto &[who, x] : b->second) if (who != m.key && away(x.from) > -0.5) line(std::max(0.0, away(x.from) - 1));
		if (last) line(away(s.end) - STOP_LINE);
		if (last && stop_at >= 0) line(away(stop_at));
	}
	if (m.passed_by) allowed = std::min(allowed, m.pass_speed);
	/* Who begins to pass is still behind the other until it has moved aside. */
	if (passed && m.way.back().queue >= 0 && passed->way.back().queue == m.way.back().queue) {
		const double gap = this->PlaceIn(*passed, m.way.back().queue) - passed->body - this->PlaceIn(m, m.way.back().queue), aside = AsideIn(m);
		if (gap > 0 && aside > 0) allowed = std::min(allowed, passed->speed + std::max(0.0, gap - 0.5) / aside);
	}
	if (m.passes) for (const Borrowed &b : m.borrowed) {
		const double length = this->lanes->Of(b.lane.edge)->length;
		line(length - b.from - 3 - this->PlaceIn(m, m.way.back().queue));
	}
	/* A tram that changes its direction goes no further than its piece of the other lanes, until it is on the other side. */
	else if (const RoadVehicle *v = this->Company(m); v && v->Model().tram && !m.borrowed.empty() && m.way.front().type == Strip::Type::Lane && !m.way.back().yard && !m.way.back().court) {
		const Lane &own = m.way.front().lane;
		for (const Borrowed &b : m.borrowed) if (b.lane.edge == own.edge && b.lane.forward != own.forward) line(std::max(0.0, this->lanes->Of(own.edge)->length - b.from - this->PlaceIn(m, m.way.front().queue) - 0.2));
	}
	return std::max(0.0, allowed);
}

/** Drops what lies behind it, and learns how long this road took. */
void Traffic::Trim(Mover &m, int64_t tick)
{
	(void)tick;
	const RoadVehicle *v = this->Company(m);
	const double gap = v && v->state == TrainState::Turning ? 0 : ROAD_GAP; // A tram at the end of short rails has no more room than its own length, and goes back at once.
	while (m.way.size() > 1) {
		const double first = m.way.front().Length();
		/* Into a depot: its tail is beside the lane until it is around the bend. */
		const Strip &next = m.way[1];
		if (m.Tail() < first + (next.type != Strip::Type::In ? gap : next.court ? this->BendOf(m) * 1.5 : !next.yard ? HOUSE_BEND * 1.5 : std::min(next.Length() - m.body, OFF_LANE))) return; // Who comes behind it must see its tail while it stands on the crossing.
		this->Leave(m, m.way.front().queue);
		if (m.way.front().yard) { this->gate_of.erase(m.way.front().yard); if (!m.passes) this->GiveBack(m); }
		else if (m.way.front().across > 0 && m.way.front().type == Strip::Type::Out && !m.passes) this->GiveBack(m);
		m.way.pop_front();
		m.head -= first;
	}
}

void Traffic::ChangeLane(Mover &m, double stop_at)
{
	Strip &s = m.way.back();
	if (s.type != Strip::Type::Lane || m.old_lane >= 0 || m.passes || m.passed_by || std::abs(m.shift) > 0.2) return;
	const int have = this->lanes->LanesOf(s.lane);
	if (have < 2 || m.speed < 1) return;
	const RoadVehicle *v = this->Company(m);
	if (v && v->Model().tram) return;
	const double place = this->PlaceIn(m, s.queue), rest = s.end - place;
	if (place - m.body < s.from) return;
	int want = s.lane.index;
	std::vector<uint16_t> can;
	auto leads = [&](int i) { if (m.route.empty()) return true; this->lanes->TurnsFrom(Lane(s.lane, i), m.route.front(), can); return !can.empty(); };
	auto speed_of = [&](int i) { const Mover *u = this->Before(this->QueueOf(Lane(s.lane, i)), place, &m); return u && this->PlaceIn(*u, this->QueueOf(Lane(s.lane, i))) - u->body - place < 25 + m.speed * 2 ? u->speed : m.top; };
	const bool near = rest < 60 + m.speed * 8;
	if (stop_at >= 0 && stop_at - place < 200) want = 0;
	else if (near && !leads(want)) { for (int d = 1; d < have && want == s.lane.index; d++) for (int i : {s.lane.index - d, s.lane.index + d}) if (i >= 0 && i < have && want == s.lane.index && leads(i)) want = i; }
	else {
		const double limit = std::min(m.top, this->lanes->Of(s.lane.edge)->speed), here = speed_of(want);
		if (here < limit * 0.75 && want + 1 < have && speed_of(want + 1) > here + 2 && !(near && !leads(want + 1))) want++;
		else if (want > 0 && speed_of(want - 1) >= limit * 0.9 && !(near && !leads(want - 1))) want--;
	}
	if (want == s.lane.index) return;
	const Lane to(s.lane, want > s.lane.index ? s.lane.index + 1 : s.lane.index - 1);
	if (!this->MayJoin(m, to, place)) return;
	m.old_lane = s.lane.index;
	m.ghost = s.queue;
	m.shift += this->lanes->OffsetOf(s.lane) - this->lanes->OffsetOf(to);
	s.lane = to;
	s.queue = this->QueueOf(to);
	this->Enter(m, s.queue, place);
}

/** The one in front is slow or stands still, and the other lane is empty far enough. */
void Traffic::Overtake(Mover &m, double, const Mover &)
{
	Strip &s = m.way.back();
	if (s.type != Strip::Type::Lane || m.passes || m.passed_by || !m.borrowed.empty() || std::abs(m.shift) > 0.2) return;
	const Street &street = *this->lanes->Of(s.lane.edge);
	if (!street.plain) return;
	if (const RoadVehicle *v = this->Company(m); v && v->Model().tram) return;
	const std::vector<Mover *> &q = this->queues[size_t(s.queue)];
	auto i = std::find(q.begin(), q.end(), &m);
	if (i == q.end() || i == q.begin()) return;
	Mover &u = **(i - 1);
	const double place = this->PlaceIn(m, s.queue), front = this->PlaceIn(u, s.queue), gap = front - u.body - place;
	const double fast = std::min(m.top, street.speed) * 0.85;
	if (gap > 12 + m.speed * 1.5 || place - m.body < s.from || u.speed > fast - PASS_FASTER || u.passed_by || u.passes || u.old_lane >= 0 || u.way.back().queue != s.queue || !u.borrowed.empty()) return;
	if ((m.speed - u.speed) * AsideIn(m) > gap - 0.5) return; // It would touch the one in front before it is beside it.
	/* Not somebody who waits for a crossing or a gate, or is about to leave its stop. */
	const RoadVehicle *v = this->Company(u);
	const bool stands = v && (v->state == TrainState::Broken || v->state == TrainState::AtStation || v->stopped), cart = !v && static_cast<const Car &>(u).Cart();
	if (!stands && (u.speed < (cart ? CART_WALK * 0.9 : 2) || u.speed > u.top * 1.05)) return;
	if (v && v->state == TrainState::AtStation && v->caller.phase == Caller::Phase::Done && !v->stopped) return;
	const double slow = stands ? 0 : cart ? std::min(u.speed, CART_WALK) : u.speed;
	double length = 0, seconds = 0, speed = m.speed;
	for (const double way = gap + u.body + m.body + ROAD_GAP; length - slow * seconds < way; seconds += 0.25) { // Getting going takes time.
		if (length > PASS_MOST) return;
		speed = std::min(fast, speed + (std::min(ROAD_QUICKEST, m.pull / std::max(speed, 1.0)) - 9.81 * ROAD_ROLLING) * 0.25);
		length += speed * 0.25;
	}
	const double back = std::abs(2 * this->lanes->OffsetOf(s.lane)) / (SIDEWAYS * 1.6);
	length += speed * back; seconds += back;
	if (length > PASS_MOST || place + length > s.end - 2) return;
	if (m.route.empty() && !(m.key & CAR) && static_cast<RoadVehicle &>(m).goal_s < place + length + 5) return;
	for (const Street::Slow &x : street.slow) { const double a = s.lane.forward ? x.from : street.length - x.to; if (a < place + length && a + x.to - x.from > place) return; }
	for (const Gate &g : street.gates) { const double a = s.lane.forward ? g.from : street.length - g.to; if (a - 5 < place + length && a + g.to - g.from + 5 > place - m.body) return; }
	/* A place in front of it. */
	if (i - 1 != q.begin()) { const Mover &w = **(i - 2); if (this->PlaceIn(w, s.queue) - w.body - front < m.body + 2 * ROAD_GAP + 5) return; }
	/* Nobody from the other side may need this lane: both would wait for the other for ever. */
	if (auto b = this->borrowed.find(s.lane); b != this->borrowed.end()) for (auto &[who, x] : b->second) if (x.to > place - m.body - 5 && x.from < place + length + 5) return;
	const Lane other(Way{s.lane.edge, !s.lane.forward}, 0);
	const double from = street.length - (place + length), to = street.length - (place - m.body - 1);
	if (!this->Free(other, from, to, seconds + 1) || !this->Borrow(m, other, from, to)) return;
	this->Leave(m, s.queue);
	m.passes = u.key; u.passed_by = m.key; u.pass_speed = stands ? 0 : u.speed;
}

/** Back into its own lane as soon as there is room. */
void Traffic::Passing(Mover &m)
{
	if (m.passes) {
		const Strip &s = m.way.back();
		const double place = this->PlaceIn(m, s.queue);
		Mover *u = this->Get(m.passes, true);
		if (u) {
			/* Who drives a carriage lets others by at a walk. */
			if (u->key & CAR && static_cast<const Car *>(u)->Cart() && u->pass_speed > CART_WALK) u->pass_speed = std::max(CART_WALK, u->pass_speed - ROAD_EASE * DT);
			double end = -1;
			for (const Borrowed &b : m.borrowed) end = this->lanes->Of(b.lane.edge)->length - b.from;
			if (end >= 0 && end - place < m.speed * m.speed / (2 * ROAD_EASE) + 25) {
				const double at = this->PlaceIn(*u, s.queue), stands = at + u->speed * u->speed / (2 * ROAD_EASE);
				if (end - 4 - m.body > stands + ROAD_GAP) { if (u->speed > 0) u->pass_speed = std::max(0.0, u->pass_speed - ROAD_EASE * DT); }
				else {
					/* It does not get past. So it lets that one go, and comes in front of the next one that still is far enough behind. */
					u->passed_by = 0;
					m.passes = NOBODY;
					const std::vector<Mover *> &q = this->queues[size_t(s.queue)];
					for (Mover *w : q) {
						const double p = this->PlaceIn(*w, s.queue);
						if (p >= at || p + w->speed * w->speed / (2 * ROAD_EASE) + ROAD_GAP > end - 4 - m.body) continue;
						if (w->way.back().queue != s.queue || w->passed_by || w->old_lane >= 0) break;
						m.passes = w->key; w->passed_by = m.key; w->pass_speed = w->speed;
						break;
					}
					return;
				}
			}
			if (place - m.body < this->PlaceIn(*u, s.queue) + ROAD_GAP) return;
			/* Somebody who was too fast to be passed may still be beside it. */
			for (const Mover *w : this->queues[size_t(s.queue)]) if (const double p = this->PlaceIn(*w, s.queue); w != &m && w != u && p > place - m.body - 1 && p - w->body < place + 1) return;
			/* What it keeps free is for this one. */
			u->passed_by = 0;
			this->Enter(m, s.queue, place);
			m.passes = 0;
		} else if (this->MayJoin(m, s.lane, place)) { this->Enter(m, s.queue, place); m.passes = 0; }
	}
}

/** The radius of its ways in a yard. */
double Traffic::BendOf(const Mover &m) const { const RoadVehicle *v = this->Company(m); return ShapeOf(v && v->Model().tram).bend; }
/** It is on its way over the other lane, into a yard with bays or out of it. */
bool Traffic::Crosses(const Mover &m) const
{
	double tail = m.Tail();
	for (const Strip &s : m.way) {
		if (s.across > 0 && (s.type == Strip::Type::Out || tail < this->BendOf(m) * PI / 2 + s.across + 1)) return true;
		tail -= s.Length();
	}
	return false;
}

/** @param stop_at Where it must stop on its last lane, or -1. @param halt It brakes now, wherever it is. */
void Traffic::Drive(Mover &m, double stop_at, bool halt, int64_t tick)
{
	size_t now = 0;
	double before = 0;
	while (now + 1 < m.way.size() && before + m.way[now].Length() <= m.head) before += m.way[now++].Length();
	if (m.way.size() == now + 1 && m.way[now].type == Strip::Type::Lane && !halt) {
		this->ChangeLane(m, stop_at);
		if ((tick + m.key) % 4 == 0) this->Overtake(m, 0, m);
	}
	double rest;
	double allowed = this->Allowed(m, stop_at, rest);
	if (halt) allowed = std::min(allowed, std::max(0.0, m.speed - ROAD_EASE * DT));
	const double v = m.speed;
	if (v > allowed) m.speed = std::max(allowed, v - ROAD_BRAKE * 1.6 * DT); else {
		double climb = 0;
		if (m.way[now].type == Strip::Type::Lane) { const Lane &l = m.way[now].lane; climb = this->lanes->Get(l.edge).Slope(this->lanes->OnEdge(l, m.head - before + m.way[now].from)) * (l.forward ? 1 : -1); }
		const double gain = std::min(ROAD_QUICKEST, m.pull / std::max(v, 1.0)) - 9.81 * (ROAD_ROLLING + climb) - ROAD_AIR * v * v / 8000;
		m.speed = std::clamp(v + gain * DT, std::min({ROAD_CREEP, allowed, v + ROAD_QUICKEST * DT / 2}), allowed);
	}
	double move = m.speed * DT;
	if (move >= rest) { move = std::max(0.0, rest); m.speed = 0; }
	m.head += move;
	m.travelled += move;
	if (m.waiting >= 0 && m.speed > 1) m.waiting = -1;

	/* To the side. */
	double aim = 0;
	if (m.passes) { const Lane &own = m.way.back().lane; aim = -this->lanes->OffsetOf(Lane(Way{own.edge, !own.forward}, 0)) - this->lanes->OffsetOf(own); }
	const double side = SIDEWAYS * DT * (m.passes || !m.borrowed.empty() ? 1.6 : 1);
	m.shift = m.shift < aim ? std::min(aim, m.shift + side) : std::max(aim, m.shift - side);
	if (m.old_lane >= 0 && std::abs(m.shift) < 0.3) { this->Leave(m, m.ghost); m.ghost = -1; m.old_lane = -1; }
	if (!m.passes && !m.borrowed.empty() && std::abs(m.shift) < 0.4 && !m.way.front().yard && !m.way.back().yard && !Crosses(m)) this->GiveBack(m);
	this->Passing(m);

	/* On to the next road. */
	if (now + 1 < m.way.size() && m.head >= before + m.way[now].Length()) {
		const Strip &s = m.way[now];
		if (s.type == Strip::Type::Lane && m.entered >= 0 && m.top > 1) {
			const Street &street = *this->lanes->Of(s.lane.edge);
			const int64_t lost = tick - m.entered - int64_t(s.Length() / std::min(street.speed, m.top) * 20) - 40;
			int32_t &p = this->pace[s.lane];
			p = int32_t((int64_t(p) * 7 + std::clamp<int64_t>(lost, 0, 4000)) / 8);
			if (p < 10) this->pace.erase(s.lane);
		}
		if (s.type == Strip::Type::Lane && this->lanes->Get(s.lane.edge).toll) this->passed.push_back({m.key, s.lane.edge});
		if (m.way[now + 1].type == Strip::Type::Lane) m.entered = tick;
	}
	this->Trim(m, tick);
}

/* ---------------------------------------------------------------- Level crossings */

void Traffic::Gates(Scene &scene, const Trains &trains)
{
	this->closed.clear();
	if (scene.leaves) for (uint32_t edge : this->lanes->gated) {
		const Street &street = *this->lanes->Of(edge);
		for (size_t g = 0; g < street.gates.size(); g++) if (street.gates[g].leaf && scene.leaves->Shut(street.gates[g].leaf)) this->closed[{edge, uint32_t(g)}] = true;
	}
	if (!trains) return;
	std::vector<std::pair<Mover *, Vec3>> hit;
	for (uint32_t edge : this->lanes->gated) {
		const Street &street = *this->lanes->Of(edge);
		for (size_t g = 0; g < street.gates.size(); g++) for (const Gate::Rail &r : street.gates[g].rails) {
			if (!trains(r.edge, r.s, GATE_SECONDS)) continue;
			this->closed[{edge, uint32_t(g)}] = true;
			if (!trains(r.edge, r.s, 0)) continue;
			/* The train is there now. */
			const Vec3 p = this->lanes->Get(r.edge).At(r.s);
			for (int n = 0; n < street.lanes[0] + street.lanes[1]; n++) for (Mover *m : this->queues[size_t(this->lanes->LaneBase(edge) + n)]) {
				Vec3 a;
				bool on = false;
				for (double b = 0; b <= m->body && !on; b += 1) on = this->Point(*m, b, a) && (a.XY() - p.XY()).Length() < 2.4;
				if (on && std::find_if(hit.begin(), hit.end(), [&](auto &h) { return h.first == m; }) == hit.end()) hit.push_back({m, p});
			}
		}
	}
	if (!scene.no_crashes) for (auto &[m, p] : hit) this->Struck(*m, p, scene);
}

/** Somebody is on this piece of a road, in either direction. */
bool Traffic::Upon(uint32_t edge, double from, double to) const
{
	const Street *street = this->lanes->Of(edge);
	if (!street) return false;
	auto on = [&](const Mover &m) {
		double at = 0;
		for (const Strip &s : m.way) {
			const double a = std::max(m.Tail(), at) - at + s.from, b = std::min(m.head, at + s.Length()) - at + s.from;
			if (s.type == Strip::Type::Lane && s.lane.edge == edge && a < b && (s.lane.forward ? a < to && b > from : street->length - b < to && street->length - a > from)) return true;
			at += s.Length();
		}
		return false;
	};
	for (auto &[id, v] : this->vehicles) if (on(v)) return true;
	for (auto &[id, c] : this->cars) if (on(c)) return true;
	return false;
}

void Traffic::Struck(Mover &m, Vec3 p, Scene &scene)
{
	RoadWreck w;
	w.id = this->next++; w.tick = scene.economy.clock.tick; w.p = p;
	Vec3 a, b;
	if (this->Point(m, 0, a) && this->Point(m, m.body, b)) w.along = (a.XY() - b.XY()).Unit();
	if (const RoadVehicle *v = this->Company(m)) {
		int32_t people = 1;
		for (const Hold &h : v->holds) people += h.load.Amount(Cargo::People);
		const uint32_t share = 50 + this->random.Below(50);
		w.vehicle = v->id; w.model = v->model; w.dead = std::max<int32_t>(1, int32_t(int64_t(people) * share / 100));
		scene.economy.Tell(NewsKind::Accident, 2, 0, {}, int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000)), "A train hit " + v->name + " on a level crossing.", v->name, v->company, w.dead);
		for (auto &[id, s] : scene.stations.all) if (s.company == v->company) { s.boost = GRIEF / 2; s.boost_until = scene.economy.clock.tick + GRIEF_TICKS / 2; }
		this->Remove(v->id, scene);
	} else {
		w.look = static_cast<Car &>(m).look; w.model = static_cast<Car &>(m).Cart(); w.dead = 1;
		this->Unregister(m);
		this->cars.erase(m.key & ~CAR);
	}
	this->wrecks.push_back(w);
}

/* ---------------------------------------------------------------- People's own cars and carts */

void Car::Made()
{
	if (this->Cart()) { this->top = 2.6 + this->look % 8 * 0.15; this->pull = 4; } // A trot, 9 to 13 km/h.
	else { this->top = 13 + this->look % 8; this->pull = 14; }
}

void Traffic::StepCars(Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	std::vector<uint32_t> gone, used; // Used: houses where somebody drives in or out.
	int64_t carts = 0;
	for (auto &[id, c] : this->cars) for (const Strip &s : c.way) if (!s.line.empty()) used.push_back(s.bay);
	for (auto &[id, c] : this->cars) {
		carts += c.Cart();
		const double was = c.head;
		const Strip &s = c.way.back();
		const bool lane = c.way.size() == 1 && s.type == Strip::Type::Lane;
		/* Also those behind others: when nothing moves for more than a minute, people give up. */
		if (c.speed > 1) c.waiting = -1; else if (c.speed < 0.05 && c.waiting < 0) c.waiting = tick;
		if (c.waiting >= 0 && tick - c.waiting > CAR_GIVES_UP) { gone.push_back(id); continue; }
		/* A tram can't pass it, and in short streets a bus seldom can, so its driver goes home. */
		if (c.Cart() && c.left > 0 && (tick + id) % HOUSE_LOOKS == 0 && lane && this->Chased(c)) c.left = 0;
		/* Home into the next free yard beside its lane. */
		if (c.left <= 0 && (tick + id) % HOUSE_LOOKS == 0 && lane && s.lane.index == 0 && !c.passes && !c.passed_by && c.old_lane < 0 && c.borrowed.empty() && scene.around) {
			const double place = this->PlaceIn(c, s.queue), least = place + std::max(0.0, c.speed * c.speed - DRIVEWAY_SPEED * DRIVEWAY_SPEED) / (2 * ROAD_EASE) + 1, most = least + std::max(c.speed, 2.0) * HOUSE_LOOKS * DT + 1; // As far as it comes until it looks again.
			const Vec2 p = this->lanes->Point(s.lane, (least + most) / 2 + HOUSE_BEND).XY(), on = this->lanes->Direction(s.lane, place);
			const double reach = HOUSE_FAR + (most - least) / 2;
			const Mover *ahead = this->Before(s.queue, place, &c);
			const double tail = ahead ? this->PlaceIn(*ahead, s.queue) - ahead->body : 1e9; // Who stands just behind the gate must be gone, or its corner touches them in the bend.
			scene.around->buildings->Any(p - Vec2{reach, reach}, p + Vec2{reach, reach}, [&](const Building &b) {
				const Vec2 d = b.p.XY() - p;
				if (std::abs(std::abs(d.Dot(on)) - (b.width + CoachYard::WIDE) / 2) > (most - least) / 2 + 2 || // Its yard is right beside it.
					 d.Dot(on.Left()) * this->lanes->Kerb() < 0 || std::find(used.begin(), used.end(), b.id) != used.end()) return false;
				const CoachYard yard = CoachYardOf(scene.place, *scene.around, b);
				if (!yard || yard.edge != s.lane.edge) return false;
				Strip in = this->HouseWay(yard, scene.place, false);
				const double from = this->lanes->OnEdge(s.lane, yard.s) - HOUSE_BEND;
				if (!(in.lane == s.lane) || from < least || from > most || tail < from + HOUSE_BEND + 1) return false;
				used.push_back(b.id);
				c.way.back().end = from;
				c.way.push_back(in);
				return true;
			});
		}
		this->Drive(c, -1, false, tick);
		if (c.passes == NOBODY && c.speed < 0.05) { gone.push_back(id); continue; } // It stands on the wrong side, and nobody lets it in.
		if (c.way.size() == 1 && c.way.back().type == Strip::Type::In && c.head > c.way.back().end - 0.1) { gone.push_back(id); continue; }
		c.left -= c.head > was ? int32_t((c.head - was) * 1000) : 0;
	}
	for (uint32_t id : gone) { this->Unregister(rv::ItemOf(this->cars, id)); this->cars.erase(id); }

	int64_t people = 0;
	for (const TownSpot &t : scene.place.towns) people += t.people;
	const int64_t share = std::clamp(this->model_year - CARS_FROM, 0, CARS_ALL - CARS_FROM), old = std::clamp(CARTS_GONE - this->model_year, 0, CARTS_GONE - CARS_FROM);
	const int64_t cars = people * share * this->cars_percent / (100ll * PEOPLE_FOR_CAR * (CARS_ALL - CARS_FROM));
	const bool cart = carts < people * old * this->cars_percent / (100ll * PEOPLE_FOR_CART * (CARTS_GONE - CARS_FROM));
	if (people <= 0 || int64_t(this->cars.size()) >= CARS_MOST || (!cart && int64_t(this->cars.size()) - carts >= cars)) return;
	const uint32_t whose = this->random.Below(uint32_t(std::min<int64_t>(people, 1u << 30)));
	const uint32_t turn = this->random.Below(62832);
	const uint32_t far = this->random.Below(1000);
	const uint32_t look = this->random.Below(256);
	const uint32_t trip = this->random.Below(2500);
	int64_t sum = 0;
	for (const TownSpot &t : scene.place.towns) {
		sum += t.people;
		if (whose >= sum) continue;
		const double r = t.radius * std::sqrt(far / 1000.0), a = turn / 10000.0;
		const Vec2 p = t.centre + Vec2{Cos(a), Sin(a)} * r;
		if (!scene.around) return;
		/* From the yard of a house there. Most have none: then another town and place has its turn in the next step. */
		const std::vector<BuildingPtr> near = scene.around->buildings->Near(p - Vec2{HOUSE_FAR, HOUSE_FAR}, p + Vec2{HOUSE_FAR, HOUSE_FAR});
		if (near.empty()) return;
		const Building &house = *near[look % near.size()];
		if (std::find(used.begin(), used.end(), house.id) != used.end()) return;
		const CoachYard yard = CoachYardOf(scene.place, *scene.around, house);
		if (!yard) return;
		const Street &s = *this->lanes->Of(yard.edge);
		if (!s.cars || s.rank > (cart ? 2 : 3) || this->lanes->streets->works.contains(yard.edge)) return;
		Car c;
		if (cart) c.body = CART_LONG;
		const Strip out = this->HouseWay(yard, scene.place, true);
		const double join = this->lanes->OnEdge(out.to, yard.s) + HOUSE_BEND;
		if (!this->lanes->LanesOf(out.to) || !this->MayJoin(c, out.to, join - (out.end - c.body))) return;
		const uint32_t id = this->next_car++ & ~CAR;
		c.key = id | CAR; c.look = uint8_t(look); c.left = int32_t(300 + (cart ? trip / 2 : trip)) * 1000;
		Strip on;
		on.lane = out.to; on.from = join; on.end = this->lanes->End(out.to);
		c.way.assign({out, on});
		c.head = c.body; c.entered = -1;
		c.Made();
		this->Register(this->cars[id] = c);
		return;
	}
}

/* ---------------------------------------------------------------- When the roads change */

/** Puts a way over pieces of a road on the whole road that takes their place. */
static void Rejoin(Mover &m, const std::map<uint32_t, MovedTo> &joined, const Lanes &old, const Lanes &next)
{
	/* Where a piece begins on the whole road, in the direction of travel. */
	auto begin = [&](const Way &w) {
		const MovedTo &j = rv::ItemOf(joined, w.edge);
		return w.forward ? j.at : next.Of(j.edge)->length - j.at - j.length;
	};
	auto now = [&](Way &w) { if (auto j = joined.find(w.edge); j != joined.end()) w.edge = j->second.edge; };
	std::deque<Strip> way;
	double at = 0, gone = 0, head = m.head;
	for (Strip s : m.way) {
		const double length = s.Length(), here = m.head - at;
		const bool inside = here >= 0 && here <= length, known = joined.contains(s.lane.edge);
		at += length;
		if (s.type == Strip::Type::Lane && known) { const double more = begin(s.lane); s.from += more; s.end += more; }
		if (s.type == Strip::Type::Turn && known && joined.contains(s.to.edge) && s.lane.forward == s.to.forward && rv::ItemOf(joined, s.lane.edge).edge == rv::ItemOf(joined, s.to.edge).edge && begin(s.lane) < begin(s.to)) {
			/* Straight on over the crossing that goes. */
			s.type = Strip::Type::Lane;
			s.from = begin(s.lane) + old.End(s.lane);
			s.end = std::max(s.from, begin(s.to) + old.Begin(s.to));
			s.to = {}; s.turn = nullptr; s.line.clear();
		}
		now(s.lane); now(s.to);
		if (inside) head = gone + (length > 0.01 ? here / length * s.Length() : 0);
		gone += s.Length();
		if (s.type == Strip::Type::Lane && !way.empty() && way.back().type == Strip::Type::Lane && static_cast<const Way &>(way.back().lane) == s.lane) {
			way.back().end = way.back().from + way.back().Length() + s.Length();
			if (inside) way.back().lane.index = s.lane.index;
		} else way.push_back(s);
	}
	m.way = std::move(way);
	m.head = head;
	for (Borrowed &b : m.borrowed) if (joined.contains(b.lane.edge)) { const double more = begin(b.lane); b.from += more; b.to += more; now(b.lane); }
	std::deque<Way> route;
	const Way last = m.way.empty() ? Way{} : static_cast<const Way &>(m.way.back().lane);
	for (Way w : m.route) { const bool part = joined.contains(w.edge); now(w); if (!part || !(w == (route.empty() ? last : route.back()))) route.push_back(w); }
	m.route = std::move(route);
}

void Traffic::SetStreets(NetworkPtr net, StreetsPtr now, const std::map<uint32_t, std::vector<uint32_t>> &split, const std::map<uint32_t, MovedTo> &joined)
{
	const LanesPtr old = this->lanes;
	const LanesPtr next_lanes = std::make_shared<const Lanes>(std::move(net), now, old.get());
	/* When everybody changes sides, there are no vehicles, and the cars start again. */
	if (now->left_hand != old->streets->left_hand) this->cars.clear();
	this->streets_saved = std::move(now);
	/* The roads in the direction of travel that took the place of one. */
	auto parts = [&](Way w, std::vector<Way> &out) {
		out.clear();
		auto p = split.find(w.edge);
		if (p == split.end() || next_lanes->Of(w.edge)) { if (next_lanes->Of(w.edge)) out.push_back(w); return; }
		for (uint32_t id : p->second) if (next_lanes->Of(id)) out.push_back({id, w.forward});
		if (!w.forward) std::reverse(out.begin(), out.end());
	};
	std::vector<uint32_t> lost;
	std::vector<std::pair<Mover *, Vec3>> moved; ///< And where its front was.
	std::vector<Mover *> beside;                 ///< Of a company, and just passing somebody.
	auto move = [&](Mover &m) {
		if (m.way.empty()) { m.borrowed.clear(); return; } // In a depot: it asks again.
		std::optional<Vec3> was; ///< Its front, when it drives over pieces that are one road again.
		bool same = true;
		if (!joined.empty() && (std::any_of(m.way.begin(), m.way.end(), [&](const Strip &s) { return joined.contains(s.lane.edge) || joined.contains(s.to.edge); }) || std::any_of(m.route.begin(), m.route.end(), [&](const Way &w) { return joined.contains(w.edge); }))) {
			if (Vec3 p; this->Point(m, 0, p)) was = p;
			Rejoin(m, joined, *old, *next_lanes);
			same = false;
		}
		std::vector<Way> list;
		bool whole = true;
		if (!std::all_of(m.route.begin(), m.route.end(), [&](const Way &w) { return next_lanes->Of(w.edge); })) { // Nearly always every road is still there.
			std::deque<Way> route;
			for (const Way &w : m.route) { parts(w, list); whole &= !list.empty(); route.insert(route.end(), list.begin(), list.end()); }
			m.route = whole ? route : std::deque<Way>{};
		}
		if (!(m.key & CAR)) if (RoadVehicle &v = static_cast<RoadVehicle &>(m); !whole || (v.goal_way.edge && !next_lanes->Of(v.goal_way.edge))) this->Forget(v);
		/* Everything on its way that is still as it was needs no work. */
		if (same) for (const Strip &s : m.way) {
			if (s.type == Strip::Type::Lane) same &= next_lanes->Of(s.lane.edge) && old->Of(s.lane.edge) == next_lanes->Of(s.lane.edge);
			else if (s.type == Strip::Type::Turn) { const uint32_t n = old->EndOf(s.lane); same &= old->At(n) == next_lanes->At(n); }
			else same &= next_lanes->Of(s.type == Strip::Type::Out ? s.to.edge : s.lane.edge) != nullptr;
		}
		if (same) return;
		if (m.passes && !(m.key & CAR)) beside.push_back(&m);
		if (m.passes) if (Mover *u = this->Get(m.passes, true)) u->passed_by = 0;
		if (m.passed_by) if (Mover *u = this->Get(m.passed_by, true)) { u->passes = 0; u->borrowed.clear(); if (!(u->key & CAR)) beside.push_back(u); }
		m.passes = m.passed_by = 0; m.old_lane = -1;
		/* Who crosses the road to or from a depot still needs that piece of it. */
		std::vector<Borrowed> keep;
		if (std::any_of(m.way.begin(), m.way.end(), [](const Strip &s) { return s.type == Strip::Type::Out || s.type == Strip::Type::In; }) || (this->Company(m) && this->Company(m)->Model().tram)) for (Borrowed b : m.borrowed) {
			parts(b.lane, list);
			double part = 0;
			for (const Way &w : list) {
				const double length = next_lanes->Of(w.edge)->length, middle = (b.from + b.to) / 2;
				if (middle >= part && middle <= part + length && next_lanes->LanesOf(w)) keep.push_back({Lane(w, std::min<int>(b.lane.index, next_lanes->LanesOf(w) - 1)), b.from - part, b.to - part});
				part += length;
			}
		}
		m.borrowed = std::move(keep);

		/* The road under it is gone. */
		double along = 0;
		for (const Strip &s : m.way) {
			const double start = along;
			along += s.Length();
			if (along <= m.Tail() || start > m.head) continue;
			bool gone_road = false;
			for (const Lane *l : {&s.lane, &s.to}) if (l->edge && !(l == &s.to && s.type == Strip::Type::Lane)) { parts(*l, list); gone_road |= list.empty() || !next_lanes->LanesOf(l == &s.to ? list.front() : list.back()); }
			if (gone_road) { lost.push_back(m.key); return; }
		}

		/* Where its front is, and every lane before and after that. */
		std::vector<Strip> way;
		double head = 0, at = 0, gone = 0;
		bool placed = false, ends = false;
		std::optional<Lane> before;
		auto put = [&](const Strip &s) { way.push_back(s); gone += s.Length(); };
		int index = -1;
		for (const Strip &s : m.way) {
			index++;
			const double here = m.head - at; // Its front, from the start of this strip.
			const bool inside = !placed && (here <= s.Length() || &s == &m.way.back());
			at += s.Length();
			if (s.type == Strip::Type::Turn) {
				/* Its tail has left the road before the crossing already. */
				if (!before && way.empty()) if (parts(s.lane, list); !list.empty() && next_lanes->LanesOf(list.back())) before = Lane(list.back(), std::min<int>(s.lane.index, next_lanes->LanesOf(list.back()) - 1));
				if (inside) { placed = true; head = -1 - std::clamp(here / std::max(s.Length(), 0.01), 0.0, 1.0); }
				continue;
			}
			if (s.type != Strip::Type::Lane) {
				if (inside) { placed = true; head = gone + here; }
				/* The part of the road that it belongs to now. */
				Strip here_now = s;
				Lane &l = s.type == Strip::Type::Out ? here_now.to : here_now.lane;
				parts(l, list);
				auto y = next_lanes->streets->yards.find(s.yard);
				double best = 1e18;
				for (const Way &w : list) {
					if (y != next_lanes->streets->yards.end() && y->second.edge != w.edge) continue;
					double d = 0;
					if (!s.line.empty()) { const Path &path = next_lanes->Get(w.edge).path; const Vec2 p = s.type == Strip::Type::Out ? s.line.back().XY() : s.line.front().XY(); d = 1e18; for (double q = 0; q <= path.length; q += 4) d = std::min(d, (path.At(q) - p).Length()); }
					if (d < best) { best = d; static_cast<Way &>(l) = w; }
				}
				put(here_now); if (s.type == Strip::Type::Out) before.reset();
				continue;
			}
			if (ends) break;
			parts(s.lane, list);
			double part = 0; // Where this one begins on the old road.
			const bool gate = &s != &m.way.back() && m.way[size_t(index) + 1].type == Strip::Type::In;
			bool turns_in = false;
			for (const Way &w : list) {
				const Street &street = *next_lanes->Of(w.edge);
				if (!next_lanes->LanesOf(w)) break;
				Strip lane = s;
				lane.lane = Lane(w, std::min<int>(s.lane.index, next_lanes->LanesOf(w) - 1));
				lane.from = next_lanes->Begin(w); lane.end = next_lanes->End(w);
				/* It leaves the lane on the way, for a depot or a yard. */
				if (gate && s.end <= part + street.length) { turns_in = true; lane.end = std::clamp(s.end - part, lane.from, lane.end); }
				if (!way.empty() && way.back().type == Strip::Type::Out) lane.from = std::clamp(s.from - part, lane.from, lane.end);
				if (before) {
					const Turn *t = next_lanes->Find(*before, lane.lane);
					if (!t) {
						/* The same turn may start in another lane now, or end in another one. */
						const Crossing *c = next_lanes->At(next_lanes->EndOf(*before));
						if (c) for (const Turn &x : c->turns) if (static_cast<const Way &>(x.from) == static_cast<const Way &>(*before) && static_cast<const Way &>(x.to) == w && (!t || std::abs(x.from.index - before->index) < std::abs(t->from.index - before->index))) t = &x;
						if (t) { if (!way.empty() && way.back().type == Strip::Type::Lane) way.back().lane = t->from; before = t->from; lane.lane = t->to; }
					}
					if (!t && placed && head >= 0) { ends = true; break; } // It has not come there yet, so it looks for another way.
					if (t) {
						Strip turn;
						turn.type = Strip::Type::Turn; turn.lane = *before; turn.to = lane.lane; turn.end = t->length;
						if (placed && head < 0) head = gone + (-1 - head) * t->length;
						if (inside && !placed && s.from + here < part + lane.from) { placed = true; head = gone + std::clamp(1 - (part + lane.from - s.from - here) / std::max(t->length, 0.1), 0.0, 1.0) * t->length; }
						put(turn);
					} else { way.clear(); gone = 0; }
				}
				if (placed && head < 0) head = gone;
				const bool here_now = inside && !placed && (s.from + here <= part + lane.end || turns_in || &w == &list.back());
				if (here_now) { placed = true; head = gone + std::clamp(s.from + here - part, lane.from, std::max(lane.end, s.from + here - part)) - lane.from; }
				put(lane);
				before = lane.lane;
				part += street.length;
				if (turns_in) break;
				if (here_now && list.size() > 1 && &w != &list.back()) break; // The new crossing ahead must be asked for.
			}
			if (placed && !turns_in && !list.empty() && way.back().type == Strip::Type::Lane && !(list.back() == static_cast<const Way &>(way.back().lane))) {
				/* What it had claimed behind the new crossing is part of its route again. */
				bool after = false;
				std::deque<Way> again;
				for (const Way &w : list) { if (after) again.push_back(w); after |= w == static_cast<const Way &>(way.back().lane); }
				bool later = false;
				for (const Strip &x : m.way) { if (later && x.type == Strip::Type::Lane) { std::vector<Way> more; parts(x.lane, more); again.insert(again.end(), more.begin(), more.end()); } later |= &x == &s; }
				m.route.insert(m.route.begin(), again.begin(), again.end());
				break;
			}
		}
		if (way.empty() || !placed || head < 0 || (way.back().type == Strip::Type::Turn)) { lost.push_back(m.key); return; }
		if (was) moved.push_back({&m, *was});
		else if (Vec3 p; this->Point(m, 0, p)) moved.push_back({&m, p});
		m.way.assign(way.begin(), way.end());
		m.head = head;
		if (ends) m.route.clear();
		if (!(m.key & CAR)) { RoadVehicle &v = static_cast<RoadVehicle &>(m); if (v.aim != RoadVehicle::Aim::Yard || v.way.back().type != Strip::Type::In) { if (v.state != TrainState::AtStation) this->Forget(v); } }
	};
	for (auto &[id, v] : this->vehicles) move(v);
	for (auto &[id, c] : this->cars) move(c);
	this->lanes = next_lanes;
	for (uint32_t key : lost) {
		if (key & CAR) { this->cars.erase(key & ~CAR); continue; }
		/* Its road is gone, which only happens when somebody did not ask Holds(). It waits in a depot. */
		RoadVehicle &v = rv::ItemOf(this->vehicles, key);
		v.way.clear(); v.route.clear(); v.state = TrainState::InDepot; v.speed = v.head = 0; v.timer = 0;
	}
	this->Reset();
	/* When a crossing becomes larger or smaller, its turns begin somewhere else. Who is on one stays where it is, as well as that goes. */
	for (auto &[m, was] : moved) {
		double at = 0, length = 0;
		bool turning = false;
		for (Strip &x : m->way) { this->Bind(x); length += x.Length(); }
		for (const Strip &x : m->way) { turning |= x.type == Strip::Type::Turn && m->head >= at && m->head <= at + x.Length(); at += x.Length(); }
		if (!turning) continue;
		const double head = m->head, shift = m->shift;
		double best = 1e9, found = head;
		m->shift = 0;
		for (const double step : {0.25, 0.004}) { // Then to the millimetre.
			const double middle = found;
			for (int k = 0; k <= 96; k++) { // The nearest to the old place in its way first.
				m->head = middle + (k % 2 ? 1 : -1) * ((k + 1) / 2) * step;
				if (Vec3 p; m->head >= m->body && m->head < length && this->Point(*m, 0, p)) if (const double far = (p.XY() - was.XY()).Length(); far < best - step / 25) { best = far; found = m->head; }
			}
		}
		m->head = found; m->shift = shift;
	}
	for (auto &[id, v] : this->vehicles) this->Register(v);
	for (auto &[id, c] : this->cars) this->Register(c);
	/* Who was beside another one of a company can't come back into the lane there. It takes the nearest free place before or behind it. */
	for (Mover *m : beside) {
		if (m->way.empty() || m->way.back().queue < 0 || m->way.back().type != Strip::Type::Lane) continue;
		const Strip s = m->way.back();
		const double place = this->PlaceIn(*m, s.queue);
		std::vector<std::pair<double, double>> taken; // From tail to front.
		for (const Mover *u : this->queues[size_t(s.queue)]) if (u != m && !(u->key & CAR)) { const double front = this->PlaceIn(*u, s.queue); taken.push_back({front - u->body, front}); }
		auto fits = [&](double at) { return at <= s.end && m->head + at - place >= m->body && std::none_of(taken.begin(), taken.end(), [&](auto &t) { return at + 0.4 > t.first && at - m->body - 0.4 < t.second; }); };
		if (fits(place)) continue;
		double best = 1e9;
		for (auto &[tail, front] : taken) for (double at : {tail - 0.5, front + m->body + 0.5}) if (fits(at) && std::abs(at - place) < std::abs(best - place)) best = at;
		if (best > 1e8) continue;
		this->Leave(*m, s.queue);
		m->head += best - place;
		this->Enter(*m, s.queue, best);
	}
	/* Nobody jumps to the side: from where they are, they drive to the middle of their lane. */
	for (auto &[m, was] : moved) {
		size_t i = 0;
		double at = m->head;
		while (i + 1 < m->way.size() && at > m->way[i].Length()) at -= m->way[i++].Length();
		const Strip &s = m->way[i];
		if (s.type != Strip::Type::Lane) continue;
		const Vec3 here = this->lanes->Point(s.lane, s.from + at);
		m->shift = std::clamp((was.XY() - here.XY()).Dot(this->lanes->Direction(s.lane, s.from + at).Left()), -7.0, 7.0);
	}
	for (auto &[m, was] : moved) beside.push_back(m);
	this->Thin(beside); // Also when the one that somebody was overtaking is gone.
	std::erase_if(this->pace, [&](auto &p) { return !this->lanes->Of(p.first.edge); });
	std::erase_if(this->junctions, [&](auto &j) { return !this->lanes->At(j.first); });
	for (auto &[id, v] : this->vehicles) if (v.aim == RoadVehicle::Aim::Yard && !this->lanes->streets->yards.contains(v.goal)) this->Forget(v);
	for (auto &[id, v] : this->vehicles) if (v.way.empty() && !this->lanes->streets->yards.contains(v.depot)) for (auto &[yard, y] : this->lanes->streets->yards) if (y.company == v.company && y.tram == v.Model().tram) { v.depot = yard; break; }
}

/** After roads have changed: private cars that would stand in others, or on a crossing that has become larger, disappear. */
/** Cars that are in the way of somebody after a change of the roads go. Moved: whose road has changed. Elsewhere nothing is different. */
void Traffic::Thin(const std::vector<Mover *> &moved)
{
	if (moved.empty()) return;
	/* Points of everybody in squares of 4 metres. With thousands of vehicles this must be quick: it happens at every change of a road. */
	struct Dot { Vec3 p; int x, y; int next; };
	static thread_local std::vector<Dot> dots; // Kept, because a new large piece of memory each time costs more than the work.
	static thread_local std::vector<int> first;
	dots.clear();
	first.assign(size_t(1) << 14, -1);
	auto slot = [&](int x, int y) -> int & { return first[size_t((uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u) >> 7 & uint32_t(first.size() - 1))]; };
	auto each = [&](Mover &m, const auto &use) {
		const double shift = m.shift;
		m.shift = 0; // Where it will be soon.
		bool good = true;
		for (double b = 0.4; b < m.body && good; b += 1.2) if (Vec3 p; this->Point(m, b, p)) good = use(p, int(std::floor(p.x / 4)), int(std::floor(p.y / 4)));
		m.shift = shift;
		return good;
	};
	auto put = [&](Mover &m) { each(m, [&](Vec3 p, int x, int y) { int &f = slot(x, y); dots.push_back({p, x, y, f}); f = int(dots.size()) - 1; return true; }); };
	/* Only those of a company with a car within 32 metres of their front matter here: their own length, that of a car, and the room between them. */
	constexpr int WIDE = 32;
	std::vector<bool> busy(size_t(1) << 14);
	auto field = [&](int x, int y) { return size_t((uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u) >> 5 & uint32_t(busy.size() - 1)); };
	auto front = [&](Mover &m, int &x, int &y) { const double shift = m.shift; m.shift = 0; Vec3 p; const bool good = this->Point(m, 0.4, p); m.shift = shift; x = good ? int(std::floor(p.x / WIDE)) : 0; y = good ? int(std::floor(p.y / WIDE)) : 0; return good; };
	std::vector<bool> changed(busy.size());
	for (Mover *m : moved) each(*m, [&](Vec3 p, int, int) { changed[field(int(std::floor(p.x / WIDE)), int(std::floor(p.y / WIDE)))] = true; return true; });
	auto beside = [&](const std::vector<bool> &squares, int x, int y) { bool any = false; for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) any |= squares[field(x + dx, y + dy)]; return any; };
	bool all = false;
	std::vector<std::pair<uint32_t, Car *>> cars;
	for (auto &[id, c] : this->cars) {
		int x = 0, y = 0;
		const bool known = front(c, x, y);
		if (known && !beside(changed, x, y)) continue;
		cars.push_back({id, &c});
		if (known) busy[field(x, y)] = true; else all = true;
	}
	if (cars.empty()) return;
	for (auto &[id, v] : this->vehicles) {
		if (v.way.empty()) continue;
		int x, y;
		if (all || v.body > 20 || !front(v, x, y) || beside(busy, x, y)) put(v);
	}
	/* Two on a crossing whose ways did not meet before the change. */
	std::map<uint32_t, std::vector<std::pair<uint16_t, double>>> crossing;
	auto turns = [&](const Mover &m, const SafeFunction<void(uint32_t, uint16_t, double)> &use) {
		double at = 0;
		for (const Strip &s : m.way) {
			if (s.type == Strip::Type::Turn && m.head > at && m.Tail() < at + s.Length()) { const uint32_t node = this->lanes->EndOf(s.lane); use(node, uint16_t(s.turn - this->lanes->At(node)->turns.data()), m.Tail() - at); }
			at += s.Length();
		}
	};
	auto cross = [&](const Mover &m) { turns(m, [&](uint32_t node, uint16_t turn, double tail) { crossing[node].push_back({turn, tail}); }); };
	auto clash = [&](const Mover &m) {
		bool bad = false;
		turns(m, [&](uint32_t node, uint16_t turn, double tail) {
			const std::vector<Turn> &all = this->lanes->At(node)->turns;
			if (auto c = crossing.find(node); c != crossing.end()) for (auto [other, its_tail] : c->second) if (const Turn::Meet *a = all[turn].Meets(other)) if (const Turn::Meet *b = all[other].Meets(turn)) bad |= tail < a->clear && its_tail < b->clear;
		});
		return bad;
	};
	for (auto &[id, v] : this->vehicles) cross(v);
	std::vector<uint32_t> gone;
	for (auto &[id, car] : cars) {
		Car &c = *car;
		double length = 0;
		bool path = false; // Two cars cannot meet on a road that has become a path.
		for (const Strip &s : c.way) {
			length += s.Length();
			for (const Lane *l : {&s.lane, &s.to}) if (const Edge *e = l->edge ? this->lanes->net->GetEdge(l->edge) : nullptr) path |= SpecOf(e->road).path;
		}
		const bool free = !path && c.head < length + 0.5 && !clash(c) && each(c, [&](Vec3 p, int x, int y) {
			for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) for (int i = slot(x + dx, y + dy); i >= 0; i = dots[size_t(i)].next) if (const Dot &o = dots[size_t(i)]; o.x == x + dx && o.y == y + dy && std::abs(o.p.z - p.z) < 3 && (o.p.XY() - p.XY()).Length() < 1.9) return false;
			return true;
		});
		if (free) { put(c); cross(c); } else gone.push_back(id);
	}
	for (uint32_t id : gone) {
		this->Unregister(rv::ItemOf(this->cars, id));
		this->cars.erase(id);
	}
}

StreetsPtr Traffic::DigUp(Vec2 centre, double radius, int64_t until, uint64_t seed) const
{
	auto now = std::make_shared<Streets>(*this->lanes->streets);
	Random random;
	random.state = seed;
	for (uint32_t id : this->lanes->net->Near(centre.x - radius, centre.y - radius, centre.x + radius, centre.y + radius)) {
		const Street *s = this->lanes->Of(id);
		if (!s || !s->cars) continue;
		const Edge &e = this->lanes->Get(id);
		if (e.owner || e.road == RoadKind::Highway || (e.path.At(e.Length() / 2) - centre).Length() > radius) continue;
		/* Nobody is cut off: no streets with stops or depots. */
		bool used = HoldsStreets(*now, id);
		if (this->seen) for (auto &[berth, b] : this->seen->berths) used |= b.edge == id;
		if (used) continue;
		const uint32_t luck = random.Below(100);
		/* Not a road that somebody could be trapped behind. */
		if (luck >= 30 || this->lanes->At(e.a)->arms < 3 || this->lanes->At(e.b)->arms < 3) continue;
		now->works[id] = until;
	}
	return now;
}

/* ---------------------------------------------------------------- To look at */

std::vector<Vec3> Traffic::DrivewayLine(const Strip &s) const
{
	const bool out = s.type == Strip::Type::Out;
	auto y = this->lanes->streets->yards.find(s.yard);
	const Lane &lane = out ? s.to : s.lane;
	if (y == this->lanes->streets->yards.end() || !this->lanes->Of(lane.edge)) return {};
	const double gate = this->lanes->OnEdge(lane, y->second.s);
	const Vec3 on = this->lanes->Point(lane, out ? gate + DRIVEWAY : gate - DRIVEWAY);
	const Vec2 along = this->lanes->Direction(lane, gate), in = y->second.in;
	const Vec3 inside{y->second.p.x + in.x * 3, y->second.p.y + in.y * 3, y->second.p.z};
	const Vec3 a = out ? inside : on, b = out ? on : inside;
	const Vec2 da = out ? in * -1 : along, db = out ? along : in;
	const double pull = (b.XY() - a.XY()).Length() * 0.45;
	const Vec2 p1 = a.XY() + da * pull, p2 = b.XY() - db * pull;
	std::vector<Vec3> line;
	for (int i = 0; i <= 16; i++) {
		const double u = i / 16.0, v = 1 - u;
		const Vec2 p = a.XY() * (v * v * v) + p1 * (3 * v * v * u) + p2 * (3 * v * u * u) + b.XY() * (u * u * u);
		line.push_back({p.x, p.y, Lerp(a.z, b.z, u)});
	}
	return line;
}

static double LengthOf(const std::vector<Vec3> &line) { double sum = 0; for (size_t i = 1; i < line.size(); i++) sum += (line[i].XY() - line[i - 1].XY()).Length(); return sum; }

/** The way between a lane and a depot. Inside the depot it is as long as the vehicle, so that this is gone when it has driven in. */
Strip Traffic::Driveway(const Yard &yard, const Lane &lane, bool out) const
{
	Strip s;
	s.type = out ? Strip::Type::Out : Strip::Type::In;
	(out ? s.to : s.lane) = lane;
	s.yard = yard.id;
	s.end = LengthOf(this->DrivewayLine(s));
	return s;
}

/** The way between the lane beside a yard and the back wall of its coach house, one bend and then straight. Always forwards: the next one that comes out faces the street. */
Strip Traffic::HouseWay(const CoachYard &yard, const Place &place, bool out) const
{
	const Way w{yard.edge, (yard.side == 1) == (this->lanes->Kerb() == 1)};
	const Lane lane(w, 0);
	const double gate = this->lanes->OnEdge(w, yard.s), bend = HOUSE_BEND * PI / 2, aside = std::abs(this->lanes->OffsetOf(lane));
	const double length = bend + yard.back - aside - HOUSE_BEND;
	const Vec3 on = this->lanes->Point(lane, out ? gate + HOUSE_BEND : gate - HOUSE_BEND);
	const Vec2 along = this->lanes->Direction(lane, gate) * (out ? -1 : 1);
	Strip s;
	s.type = out ? Strip::Type::Out : Strip::Type::In;
	(out ? s.to : s.lane) = lane;
	s.bay = yard.building;
	const RoadSpec &road = SpecOf(this->lanes->Get(yard.edge).road);
	std::vector<Vec3> line;
	for (int i = 0, n = int(std::ceil(length)); i <= n; i++) {
		const double at = length * i / n, turn = std::min(at / HOUSE_BEND, PI / 2);
		const double far = HOUSE_BEND * (1 - Cos(turn)) + std::max(0.0, at - bend);
		const Vec2 p = on.XY() + along * (HOUSE_BEND * Sin(turn)) + yard.in * far;
		const double off = aside + far, pavement = road.kerb * std::clamp((off - road.half) * 2, 0.0, 1.0) * std::clamp((yard.door - off) / (yard.door - yard.kerb), 0.0, 1.0); // Up the kerb, and from there down to the floor.
		const double z = yard.At(off).z + pavement;
		line.push_back({p.x, p.y, off > yard.kerb ? std::clamp(place.Height(p), z, z + 0.35) : z}); // The gravel lies on the land where that is higher: art::BuildCoach.
	}
	if (out) std::reverse(line.begin(), line.end());
	s.end = LengthOf(line);
	for (const Vec3 &p : line) s.line.push_back({p});
	return s;
}

bool Traffic::Point(const Mover &m, double behind, Vec3 &p) const
{
	if (m.way.empty()) return false;
	double at = m.head - behind;
	const Strip *s = &m.way.front();
	for (const Strip &x : m.way) { s = &x; if (at <= x.Length() || &x == &m.way.back()) break; at -= x.Length(); }
	if (s->type == Strip::Type::Lane) { p = this->lanes->Point(s->lane, s->from + at, m.shift); return true; }
	std::vector<Vec3> drive;
	const std::vector<Vec3> *line = nullptr;
	if (s->type == Strip::Type::Turn) line = s->turn ? &s->turn->line : nullptr;
	else {
		if (!s->line.empty()) drive.assign(s->line.begin(), s->line.end()); else drive = this->DrivewayLine(*s);
		line = &drive;
		/* The part inside comes before the bend, or after it. */
		const double bend = LengthOf(drive);
		if (s->type == Strip::Type::Out && s->yard) at -= s->Length() - bend;
		if (at < 0 || at > bend) return false;
	}
	if (!line || line->size() < 2) return false;
	const double whole = s->type == Strip::Type::Turn ? s->turn->length : LengthOf(*line);
	const double u = std::clamp(at / std::max(whole, 0.01), 0.0, 1.0) * double(line->size() - 1);
	const size_t i = std::min(size_t(u), line->size() - 2);
	const Vec3 &a = (*line)[i], &b = (*line)[i + 1];
	p = {Lerp(a.x, b.x, u - double(i)), Lerp(a.y, b.y, u - double(i)), Lerp(a.z, b.z, u - double(i))};
	return true;
}

} // namespace rv
