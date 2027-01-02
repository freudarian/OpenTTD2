// Riverfold: buses, trucks and trams: finding the way, stops and depots, and what the player does with them.
#include "rv/traffic.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cstdio>
#include <queue>

namespace rv {

using namespace tune;

template <class... T> static std::string Text(const char *format, T... values) { char out[256]; std::snprintf(out, sizeof out, format, values...); return out; }
static Answer No(const std::string &why) { return {false, why, 0, 0}; }
using Aim = RoadVehicle::Aim;

/* ---------------------------------------------------------------- Where to go */

static StopKind StopFor(const RoadVehicle &v) { return KerbFor(v.Model().load); }

/** All places that would do. */
std::vector<Traffic::Goal> Traffic::GoalsOf(const RoadVehicle &v, const Scene &scene) const
{
	std::vector<Goal> out;
	const Order *o = this->OrderOf(v);
	const bool tram = v.Model().tram;
	auto yard = [&](const Yard &y) {
		if (y.company != v.company || y.tram != tram || !this->lanes->Of(y.edge)) return;
		const Way near{y.edge, (y.side == 1) == (this->lanes->Kerb() == 1)}, far{y.edge, !near.forward};
		if (this->lanes->LanesOf(near)) out.push_back({Aim::Yard, y.id, near, this->lanes->OnEdge(near, y.s) - DRIVEWAY, 0});
		if (this->lanes->Of(y.edge)->plain && this->lanes->LanesOf(far)) out.push_back({Aim::Yard, y.id, far, this->lanes->OnEdge(far, y.s) - DRIVEWAY, 5});
	};
	if (v.to_depot || (o && o->kind == OrderKind::NearestDepot)) { for (auto &[id, y] : this->lanes->streets->yards) yard(y); return out; }
	if (!o) return out;
	if (o->kind == OrderKind::Depot) { if (auto y = this->lanes->streets->yards.find(o->target); y != this->lanes->streets->yards.end()) yard(y->second); return out; }
	if (o->kind == OrderKind::Waypoint) {
		auto w = this->lanes->streets->points.find(o->target);
		if (w == this->lanes->streets->points.end()) return out;
		for (bool f : {true, false}) if (Way way{w->second.edge, f}; this->lanes->Of(way.edge) && this->lanes->LanesOf(way)) out.push_back({Aim::Point, o->target, way, std::clamp(this->lanes->OnEdge(way, w->second.s), this->lanes->Begin(way), this->lanes->End(way)), 0});
		return out;
	}
	if (o->kind != OrderKind::Station) return out;
	const StopKind kind = StopFor(v);
	std::set<uint32_t> yards;
	/* How many others are on their way to each stop of this station: counted once, and only when it matters. */
	std::vector<std::pair<uint32_t, int>> going; // In order of number.
	bool counted = false;
	auto comes = [&](uint32_t berth) -> int & {
		static thread_local int none;
		auto g = std::lower_bound(going.begin(), going.end(), berth, [](const auto &a, uint32_t id) { return a.first < id; });
		none = 0;
		return g != going.end() && g->first == berth ? g->second : none;
	};
	auto count = [&] {
		if (counted) return;
		counted = true;
		for (auto &[id, b] : scene.stations.Plan()->berths) if (b.station == o->target || b.yard) going.push_back({id, 0});
		for (auto &[other, x] : this->vehicles) if (x.aim == Aim::Berth && other != v.id) comes(x.goal)++;
	};
	for (auto &[id, b] : scene.stations.Plan()->berths) {
		if (b.station != o->target || b.kind != kind || (o->berth && id != o->berth) || !this->lanes->Of(b.edge)) continue;
		if (b.yard) {
			/* All bays of a yard are one goal. Which one it gets is seen at the gate. */
			const Way way = BaySide(*this->lanes, b);
			if (tram != b.rails || !this->lanes->LanesOf(way) || !yards.insert(b.yard).second) continue;
			int busy = 1 - (o->berth ? 1 : int(rv::ItemOf(scene.stations.Plan()->slabs, b.yard).bays));
			count();
			for (auto &[other, n] : going) if (n && rv::ItemOf(scene.stations.Plan()->berths, other).yard == b.yard) busy += n;
			out.push_back({o->pass ? Aim::Point : Aim::Berth, id, way, BayEntry(*this->lanes, b), std::max(0, busy) * QUEUE_COST});
			if (const Way far{way.edge, !way.forward}; !o->pass && BayFar(*this->lanes, b)) out.push_back({Aim::Berth, id, far, BayGate(*this->lanes, b, far, false), std::max(0, busy) * QUEUE_COST + CROSS_COST});
			continue;
		}
		for (bool f : {true, false}) {
			const Way way{b.edge, f};
			if (!this->lanes->LanesOf(way) || !this->lanes->Serves(way, b)) continue;
			/* Others who are on their way to the same one. */
			count();
			const int busy = comes(id);
			out.push_back({o->pass ? Aim::Point : Aim::Berth, id, way, std::min((f ? b.to : this->lanes->Of(b.edge)->length - b.from) - 0.5, this->lanes->End(way) - STOP_LINE), busy * QUEUE_COST});
		}
	}
	return out;
}

/** The quickest way, with what vehicles have lost in jams lately. @param from The last lane that it already uses, and the place on it where it could still stop. */
Traffic::Found Traffic::Find(const RoadVehicle &v, Way from, double s, const std::vector<Goal> &goals, bool around) const
{
	Found out;
	if (goals.empty() || !this->lanes->Of(from.edge)) return out;
	this->searches++;
	const Lanes &l = *this->lanes;
	const bool tram = v.Model().tram;
	const double top = std::max(v.top, 1.0);
	std::vector<Vec2> ends;
	for (const Goal &g : goals) ends.push_back(l.Point(Lane(g.way, 0), g.s).XY());
	auto still = [&](Way w) { const Vec2 p = l.net->GetNode(l.EndOf(w))->p.XY(); double best = 1e18; for (Vec2 e : ends) best = std::min(best, (e - p).Length()); return std::max(0.0, best - 12) / std::min(top, l.fastest) * WAY_HASTE; };
	struct Open { double guess, cost; uint32_t state; bool operator>(const Open &o) const { return this->guess != o.guess ? this->guess > o.guess : this->state > o.state; } };
	std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
	/* One place for each direction of each road. Kept between searches, because clearing them all takes longer than most searches. */
	struct Seen { double cost; uint32_t before, search; };
	static thread_local std::vector<Seen> seen;
	static thread_local uint32_t search = 0;
	if (++search == 0) { seen.clear(); search = 1; }
	if (seen.size() < (l.net->edges.size() + 1) * 2) seen.resize((l.net->edges.size() + 1) * 2);
	auto state = [](Way w) { return w.edge * 2 + (w.forward ? 1u : 0u); };
	double best = 1e18;
	uint32_t last = 0;
	const Goal *goal = nullptr;
	/* Goals on a road, when it comes on to it at a place. */
	bool again = false; ///< On its own road, but behind it: it has to come back there.
	auto arrive = [&](Way w, double at, double cost, uint32_t id, double before = 1e18) {
		const double fast = std::min(top, l.Of(w.edge)->speed);
		for (const Goal &g : goals) if (g.way == w && g.s >= at && g.s < before) if (double c = cost + (g.s - at) / fast + g.extra; c < best) { best = c; goal = &g; last = id; again = before < 1e18; }
	};
	/* It comes on to this road from a depot or a bay: all of it must stand on the rails before the driver can walk to the other end. */
	const bool enters = v.way.empty() || v.way.back().type != Strip::Type::Lane;
	auto spread = [&](Way w, double cost, uint32_t id, const Lane *only) {
		const Street &street = *l.Of(w.edge);
		const Crossing *c = l.At(l.EndOf(w));
		if (!c) return;
		auto go = [&](Way way, double price) {
			const Street &to = *l.Of(way.edge);
			const uint32_t next = state(way);
			double more = price + double(to.gates.size()) * GATE_COST + (to.to - to.from) / std::min(top, to.speed);
			if (const Edge &e = l.Get(way.edge); e.toll && e.owner != v.company) more += TOLL_HASTE[e.toll] * e.Length();
			if (auto p = this->pace.find(way); p != this->pace.end()) more += p->second / 20.0;
			const double sum = cost + more;
			if (next == state(from)) { if (around) arrive(way, l.Begin(way), sum - (to.to - to.from) / std::min(top, to.speed), id, s); return; }
			Seen &there = seen[next];
			if (there.search == search && there.cost <= sum) return;
			there = {sum, id, search};
			open.push({sum + still(way), sum, next});
			arrive(way, l.Begin(way), sum - (to.to - to.from) / std::min(top, to.speed), next);
		};
		bool rails = false; // They go on after the crossing.
		for (const Turn &t : c->turns) {
			if (!(static_cast<const Way &>(t.from) == w)) continue;
			const Street &to = *l.Of(t.to.edge);
			rails |= !t.back && to.tram;
			if ((only && !(t.from == *only)) || (tram ? !to.tram || t.back : !to.cars || t.rails) || (l.streets->works.contains(t.to.edge) && t.to.edge != w.edge)) continue;
			go(t.to, CROSSING_COST * (c->open ? 0 : 1) + std::abs(t.bend) * 1.5 + (t.back ? BACK_COST : 0));
		}
		/* Where the rails end, the driver of a tram goes to the other cab. Before that only when there is no other way: behind the last stop the rails can be shorter than the tram. */
		if (const Way back{w.edge, !w.forward}; tram && v.Model().cab && l.LanesOf(back) && (id == 0 && enters ? l.End(w) - s : street.to - street.from) > v.body + STOP_LINE + 0.5) go(back, rails ? 40 * BACK_COST : BACK_COST);
	};
	arrive(from, s, 0, 0);
	/* Too close to its end to change to another lane. */
	const Lane *only = !v.way.empty() && v.way.back().type == Strip::Type::Lane && l.End(from) - s < 45 && static_cast<const Way &>(v.way.back().lane) == from ? &v.way.back().lane : nullptr;
	spread(from, std::max(0.0, l.End(from) - s) / std::min(top, l.Of(from.edge)->speed), 0, only);
	while (!open.empty()) {
		const Open o = open.top();
		open.pop();
		if (o.guess >= best) break;
		if (seen[o.state].cost < o.cost) continue;
		spread({o.state / 2, (o.state & 1) != 0}, o.cost, o.state, nullptr);
	}
	if (!goal) return out;
	out.found = true; out.goal = *goal; out.cost = best;
	if (again) out.route.push_front(from);
	for (uint32_t id = last; id; id = seen[id].before) out.route.push_front({id / 2, (id & 1) != 0});
	return out;
}

bool Traffic::Seek(RoadVehicle &v, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	v.searched = tick;
	if (!v.to_depot) {
		Unit::Trouble trouble;
		if (!this->Decide(v, v.order, scene, trouble)) { this->Vex(v, trouble, scene); return false; }
	}
	const Strip &s = v.way.back();
	const double place = std::max(s.from, this->PlaceIn(v, s.queue)) + v.speed * v.speed / (2 * ROAD_EASE) + v.speed * 0.3;
	const std::vector<Goal> goals = this->GoalsOf(v, scene);
	Found f = this->Find(v, s.lane, place, goals);
	/* Where it has just been, and all its other stops are gone: around first, or it would stand there for ever in front of the others. */
	if (f.found && f.route.empty() && f.goal.aim == Aim::Berth && f.goal.s - place < 1 && tick - v.left < 2 * ROAD_SEARCH) if (const Order *o = this->OrderOf(v); o && o->kind == OrderKind::Station && o->target == v.caller.last_station) if (Found on = this->Find(v, s.lane, f.goal.s + 1, goals, true); on.found) f = std::move(on);
	if (!f.found) {
		if (v.to_depot && !v.stay && !this->PlansDepot(v)) { v.to_depot = false; return false; } // A service must wait then.
		this->Vex(v, Unit::Trouble::NoWay, scene);
		return false;
	}
	this->Vex(v, Unit::Trouble::None, scene);
	v.aim = f.goal.aim; v.goal = f.goal.id; v.goal_way = f.goal.way; v.goal_s = f.goal.s;
	v.route = f.route;
	return true;
}

bool Traffic::DriveOut(RoadVehicle &v, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	auto y = this->lanes->streets->yards.find(v.depot);
	if (y == this->lanes->streets->yards.end() || this->gate_of.contains(v.depot)) return false;
	this->GiveBack(v);
	v.searched = tick;
	Unit::Trouble trouble;
	if (!this->Decide(v, v.order, scene, trouble)) { this->Vex(v, trouble, scene); return false; }
	v.speed = 0;
	const Way near{y->second.edge, (y->second.side == 1) == (this->lanes->Kerb() == 1)}, far{near.edge, !near.forward};
	const Street &street = *this->lanes->Of(near.edge);
	/* Rails without cars have one lane for each direction too: a tram may cross to the other one. */
	const bool both = street.plain || (street.tram && !street.cars && this->lanes->LanesOf(near) == 1 && this->lanes->LanesOf(far) == 1);
	/* Looking for a way takes much more work than looking out of the gate. */
	auto may = [&](Way w) { const Lane l(w, 0); const double join = this->lanes->OnEdge(w, y->second.s) + DRIVEWAY; return this->lanes->LanesOf(w) && this->MayJoin(v, l, join - this->Driveway(y->second, l, true).end); };
	const bool late = v.waiting >= 0 && tick - v.waiting >= ROAD_PATIENCE;
	auto wait = [&] { if (v.waiting < 0) v.waiting = tick; return false; };
	if (v.trouble == Unit::Trouble::None && !(this->lanes->LanesOf(near) && this->LetIn(v, Lane(near, 0), this->lanes->OnEdge(near, y->second.s) + DRIVEWAY - this->Driveway(y->second, Lane(near, 0), true).end, tick)) && (late || !(both && may(far)))) return wait();
	const std::vector<Goal> goals = this->GoalsOf(v, scene);
	Found best;
	Way way;
	for (Way w : {near, far}) {
		/* Who waited long enough for the other side of the road goes along with the traffic and turns later. */
		if (!this->lanes->LanesOf(w) || (w == far && (!both || (late && best.found)))) continue;
		Found f = this->Find(v, w, this->lanes->OnEdge(w, y->second.s) + DRIVEWAY, goals);
		if (w == far) f.cost += 4;
		if (f.found && (!best.found || f.cost < best.cost)) { best = f; way = w; }
	}
	if (!best.found) { this->Vex(v, Unit::Trouble::NoWay, scene); return false; }
	this->Vex(v, Unit::Trouble::None, scene);
	const Lane lane(way, 0);
	Strip out = this->Driveway(y->second, lane, true);
	const double join = this->lanes->OnEdge(way, y->second.s) + DRIVEWAY;
	v.speed = 0;
	if (!this->MayJoin(v, lane, join - out.end)) return wait();
	if (way == far) {
		const double at = this->lanes->OnEdge(near, y->second.s);
		if (!this->Borrow(v, Lane(near, 0), at - DRIVEWAY - 3, at + DRIVEWAY + 3)) return wait();
	}
	Strip on;
	on.lane = lane; on.from = join; on.end = this->lanes->End(way);
	const std::vector<Borrowed> have = v.borrowed;
	out.end += v.body;
	v.way.assign({out, on});
	v.head = v.body;
	v.borrowed.clear();
	this->borrowed.clear();
	for (auto &[id, x] : this->vehicles) for (const Borrowed &b : x.borrowed) this->borrowed[b.lane].push_back({x.key, b});
	for (auto &[id, x] : this->cars) for (const Borrowed &b : x.borrowed) this->borrowed[b.lane].push_back({x.key, b});
	v.borrowed = have;
	this->Register(v);
	v.aim = best.goal.aim; v.goal = best.goal.id; v.goal_way = best.goal.way; v.goal_s = best.goal.s; v.route = best.route;
	v.state = TrainState::Driving; v.waiting = -1; v.entered = -1; v.shift = 0;
	v.left = tick;
	return true;
}

/* ---------------------------------------------------------------- Driving to the goal */

void Traffic::Move(RoadVehicle &v, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	if (v.way.back().court) { this->InBay(v, scene); return; }
	const bool inside = v.way.back().type == Strip::Type::In;
	if (!inside && !v.stopped) {
		if (v.aim == Aim::None ? tick - v.searched >= (v.trouble == Unit::Trouble::None ? ROAD_SEARCH : ROAD_SEARCH_LOST) : v.waiting >= 0 && tick - v.waiting > ROAD_PATIENCE && tick - v.searched > ROAD_PATIENCE) this->Seek(v, scene);
	}
	double stop = -1;
	bool halt = v.stopped || v.state == TrainState::Broken;
	Strip &s = v.way.back();
	const bool here = !inside && v.aim != Aim::None && v.route.empty() && static_cast<const Way &>(s.lane) == v.goal_way;
	if (!inside && v.aim == Aim::None && !v.stopped && v.route.empty() && v.trouble != Unit::Trouble::None) {
		/* Nowhere to go: it drives around, so that it does not block the road for everybody. */
		std::vector<uint16_t> can;
		const Crossing &c = *this->lanes->At(this->lanes->EndOf(s.lane));
		const bool tram = v.Model().tram;
		this->lanes->TurnsFrom(s.lane, {}, can, tram);
		std::erase_if(can, [&](uint16_t i) { const Turn &t = c.turns[i]; return !this->MayUse(v, t.to.edge) || (tram && t.back) || this->lanes->streets->works.contains(t.to.edge); });
		if (std::vector<uint16_t> on = can; std::erase_if(on, [&](uint16_t i) { return c.turns[i].back; }), !on.empty()) can = on;
		if (!can.empty()) { const uint32_t luck = this->random.Below(uint32_t(can.size())); v.route.push_back(c.turns[can[luck]].to); }
		else if (const Way back{s.lane.edge, !s.lane.forward}; tram && v.Model().cab && this->lanes->LanesOf(back)) v.route.push_back(back);
		else halt = true;
	}
	const double place = inside ? 0 : this->PlaceIn(v, s.queue);
	const Berth *yard = nullptr; // It goes to a yard with bays.
	if (here && v.aim == Aim::Berth) {
		stop = v.goal_s;
		if (auto b = scene.stations.Plan()->berths.find(v.goal); b != scene.stations.Plan()->berths.end() && b->second.yard) yard = &b->second;
		if (yard && v.goal_s - place < v.speed * v.speed / (2 * ROAD_EASE) + 6 && v.old_lane < 0 && !v.passes && s.lane.index == 0 && this->IntoBay(v, *yard, scene)) { stop = -1; yard = nullptr; }
	}
	if (here && v.aim == Aim::Yard) {
		stop = v.goal_s;
		if (v.goal_s - place < v.speed * v.speed / (2 * ROAD_EASE) + 6 && v.old_lane < 0 && !v.passes && s.lane.index == 0 && !this->gate_of.contains(v.goal)) {
			const Yard &y = rv::ItemOf(this->lanes->streets->yards, v.goal);
			const bool far = (y.side == 1) == (this->lanes->Kerb() == 1) ? !s.lane.forward : s.lane.forward;
			const Way near{y.edge, far ? !s.lane.forward : s.lane.forward};
			const double at = this->lanes->OnEdge(near, y.s);
			/* Who stands just behind the gate must be gone, or its corner touches them in the bend. */
			const Mover *u = this->Before(s.queue, place, &v);
			const bool clear = !u || this->PlaceIn(*u, s.queue) - u->body > v.goal_s + DRIVEWAY;
			if (clear && (!far || this->Borrow(v, Lane(near, 0), at - DRIVEWAY - 3, at + DRIVEWAY + 3))) {
				Strip in = this->Driveway(y, s.lane, false);
				in.end += v.body;
				s.end = std::max(v.goal_s, place);
				v.way.push_back(in);
				this->gate_of[y.id] = v.key;
				stop = -1;
			}
		}
	}
	/* A tram with two cabs at the end of the track: the driver walks to the other end. */
	const bool flips = !inside && v.Model().tram && v.Model().cab && !v.route.empty() && v.route.front().edge == s.lane.edge;
	const double before = v.Mover::travelled;
	this->Drive(v, stop, halt, tick);
	this->LookOut(v, before, v.Mover::travelled, scene);
	if (v.waiting < 0 && v.speed == 0 && !halt) v.waiting = tick; // Also behind others.
	if (here && (v.aim == Aim::Yard || yard) && v.way.back().type == Strip::Type::Lane && v.speed == 0 && !halt && v.goal_s - this->PlaceIn(v, v.way.back().queue) < 1) {
		/* The gate is busy for too long: once around, so that those behind it get on. Otherwise all could wait for each other. */
		if (v.waiting < 0) v.waiting = tick;
		if (auto g = this->gate_of.find(v.goal); !yard && g != this->gate_of.end()) v.blocker = g->second;
		if (tick - v.waiting > ROAD_PATIENCE) {
			const Found f = this->Find(v, v.way.back().lane, v.goal_s + 1, this->GoalsOf(v, scene));
			if (f.found) { v.aim = f.goal.aim; v.goal = f.goal.id; v.goal_way = f.goal.way; v.goal_s = f.goal.s; v.route = f.route; }
			v.waiting = -1;
		}
		return;
	}
	if (v.state == TrainState::Broken) { if (v.speed == 0 && --v.timer <= 0) v.state = TrainState::Driving; return; }
	if (v.way.back().court) return;
	if (v.way.back().type == Strip::Type::In) {
		double whole = 0;
		for (const Strip &x : v.way) whole += x.Length();
		if (v.head >= whole - 0.02) this->Inside(v, v.way.back().yard, scene);
		return;
	}
	if (!here) {
		if (flips && v.speed == 0 && v.way.back().end - this->PlaceIn(v, v.way.back().queue) < STOP_LINE + 0.5) { v.state = TrainState::Turning; v.timer = FLIP_TICKS; }
		return;
	}
	const double now = this->PlaceIn(v, v.way.back().queue);
	if (v.aim == Aim::Point) {
		if (now >= v.goal_s - 1) { this->NextOrder(v); v.aim = Aim::None; v.searched = -100000; }
		else if (v.goal_s > v.way.back().end - STOP_LINE - 1 && v.speed < 1 && now > v.goal_s - STOP_LINE - 2) { this->NextOrder(v); v.aim = Aim::None; v.searched = -100000; }
		return;
	}
	if (v.aim != Aim::Berth || v.speed > 0 || v.stopped || yard) return;
	/* At the stop, or behind another one that stands there, when it is beside the platform as a whole. */
	auto b = scene.stations.Plan()->berths.find(v.goal);
	if (b == scene.stations.Plan()->berths.end()) { this->Forget(v); return; }
	const bool there = now > v.goal_s - 0.6, behind = !there && now - v.body > v.goal_s - b->second.Length();
	if (there || behind) this->Arrive(v, scene);
}

void Traffic::Arrive(RoadVehicle &v, Scene &scene)
{
	const Order *o = this->OrderOf(v);
	const uint32_t goal = v.goal;
	const uint32_t station = rv::ItemOf(scene.stations.Plan()->berths, goal).station;
	v.entered = -1;
	if (!o || o->kind != OrderKind::Station || o->target != station) { this->Forget(v); return; }
	Caller &c = v.caller;
	c.vehicle = v.id; c.company = v.company; c.fleet = Fleet::Road; c.line = v.list;
	c.stop = this->StopOf(rv::ItemOf(this->lists, v.list), v.order);
	c.kmh = v.kmh; c.ware = this->FirstWare() + v.model;
	c.age = (scene.economy.clock.day - v.built) / 365;
	c.load = o->load; c.unload = o->unload; c.refit = o->refit; c.any = o->any ? this->MayBring(v, v.order, scene) : 0;
	const int32_t length = v.Model().length;
	for (Hold &h : v.holds) { h.from = 0; h.to = length; }
	scene.stations.Begin(c, goal, length, v.holds, scene.economy);
	v.state = TrainState::AtStation;
	v.visited = station;
	this->CameTo(v, scene);
}

void Traffic::AtStop(RoadVehicle &v, Scene &scene)
{
	this->NoLonger(v);
	const bool ready = scene.stations.Handle(v.caller, v.holds, scene.economy);
	if (v.caller.phase == Caller::Phase::Changing) {
		const Cargo before = v.kind;
		if (this->Emptied(v)) { Answer a; if (!this->ChangeFor(v, NextCargo(v, v.kind, scene), scene, a, true)) v.caller.why = a.message; }
		for (Hold &h : v.holds) { h.from = 0; h.to = v.Model().length; }
		scene.stations.Changed(v.caller, v.holds, v.kind != before);
	}
	this->Refresh(v);
	if (!ready) return;
	if (v.stopped || v.passed_by || !this->MayGo(v, scene)) return;
	const int64_t earned = v.caller.earned;
	scene.stations.Leave(v.caller, v.holds, scene.economy);
	v.earned += earned;
	this->Refresh(v);
	v.state = TrainState::Driving;
	v.aim = Aim::None; v.goal = 0; v.searched = -100000; v.waiting = -1; v.entered = -1;
	v.left = scene.economy.clock.tick;
	this->NextOrder(v);
	if (this->Due(v, scene.economy) && !v.to_depot && !this->PlansDepot(v)) {
		v.to_depot = true; v.stay = false;
		const Strip &s = v.way.back();
		double at = std::max(s.from, this->PlaceIn(v, s.queue));
		Way way = s.lane;
		if (s.court) if (auto b = scene.stations.Plan()->berths.find(s.bay); b != scene.stations.Plan()->berths.end()) { way = BaySide(*this->lanes, b->second); at = BayExit(*this->lanes, b->second); }
		const Found f = this->Find(v, way, at, this->GoalsOf(v, scene));
		v.to_depot = f.found && (f.cost < ROAD_DETOUR || this->Due(v, scene.economy, LONG_DUE));
	}
}

void Traffic::Inside(RoadVehicle &v, uint32_t yard, Scene &scene)
{
	this->Unregister(v);
	v.depot = yard;
	v.way.clear(); v.route.clear();
	v.head = v.speed = v.shift = 0;
	v.old_lane = -1; v.passes = v.passed_by = v.blocker = 0;
	v.aim = Aim::None; v.goal = 0;
	v.state = TrainState::InDepot;
	v.timer = DEPOT_TICKS;
	v.waiting = -1; v.searched = -100000;
	Cargo refit = NOTHING;
	const bool stay = this->CameInside(v, refit);
	this->Replace(v, scene);
	if (refit != NOTHING) { Answer a; this->ChangeFor(v, refit, scene, a); }
	this->Serviced(v, stay, scene);
}

/** Out of a jam that would last for ever, to the nearest depot. */
void Traffic::Tow(RoadVehicle &v, Scene &scene)
{
	const Vec2 p = this->HeadOf(v).XY();
	uint32_t yard = 0;
	double best = 1e18;
	for (auto &[id, y] : this->lanes->streets->yards) if (y.company == v.company && y.tram == v.Model().tram) if (double d = (y.p.XY() - p).Length(); d < best) { best = d; yard = id; }
	if (!yard) return;
	this->Tell(v, NewsKind::TrainJam, 1, v.name + " was stuck in the traffic and could not go on. It was towed to " + rv::ItemOf(this->lanes->streets->yards, yard).name + ". Fewer vehicles, or another road, would help here.", scene);
	this->Inside(v, yard, scene);
}

/** From each depot one vehicle at a time: the one that has waited longest since it looked out. */
void Traffic::LeaveYards(Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	std::map<uint32_t, std::vector<RoadVehicle *>> all;
	for (auto &[id, v] : this->vehicles) {
		if (v.state != TrainState::InDepot) continue;
		if (v.stopped || v.timer > 0) { this->GiveBack(v); v.waiting = -1; }
		if (v.timer > 0) { v.timer--; continue; }
		if ((tick + v.depot * 7) % (ROAD_SEARCH / 3) == 0 && !v.stopped && (v.trouble != Unit::Trouble::NoWay || tick - v.searched >= ROAD_SEARCH_LOST)) all[v.depot].push_back(&v);
	}
	for (auto &[yard, list] : all) {
		int64_t first = tick;
		for (const RoadVehicle *v : list) if (v->waiting >= 0) first = std::min(first, v->waiting);
		if (this->lanes->streets->yards.contains(yard) && tick - first >= YARD_NEWS && tick - first < YARD_NEWS + ROAD_SEARCH / 3) this->Tell(*list.front(), NewsKind::TrainJam, 1, "Vehicles have been waiting for three months to get out of " + rv::ItemOf(this->lanes->streets->yards, yard).name + ", because the road in front of it is full. Fewer vehicles, or a depot beside a quieter road, would help.", scene);
		/* Who has just come in goes to the end. Otherwise, at a busy gate, those who come for service leave before those who have waited for a quarter of an hour. */
		auto since = [tick](const RoadVehicle *v) { return v->searched < 0 ? tick : v->searched; };
		std::stable_sort(list.begin(), list.end(), [&](const RoadVehicle *a, const RoadVehicle *b) { return since(a) < since(b); });
		for (RoadVehicle *v : list) {
			const int64_t before = this->searches;
			if (this->gate_of.contains(yard)) break;
			if (this->MayGo(*v, scene)) this->DriveOut(*v, scene); else { this->GiveBack(*v); v->waiting = -1; }
			if (this->searches != before) break;
		}
	}
}

void Traffic::Forget(Unit &unit)
{
	RoadVehicle &v = static_cast<RoadVehicle &>(unit);
	if (v.state == TrainState::InDepot || v.state == TrainState::AtStation) { v.searched = -100000; return; }
	if (!v.way.empty() && v.way.back().type == Strip::Type::In) return; // Already in the gate.
	v.aim = Aim::None; v.goal = 0; v.route.clear(); v.searched = -100000;
	if (v.state == TrainState::Turning) { v.state = TrainState::Driving; v.timer = 0; }
}

/* ---------------------------------------------------------------- One step */

void Traffic::Knows(LayoutPtr now, bool waits) { this->seen = waits ? std::make_shared<const Layout>() : std::move(now); }

void Traffic::Watch(Scene &scene)
{
	const bool loaded = !this->seen;
	this->seen = scene.stations.Plan();
	if (loaded) return;
	for (auto &[id, v] : this->vehicles) if (v.aim != Aim::None && v.aim != Aim::Yard && v.state != TrainState::AtStation) { const Order *o = this->OrderOf(v); if (!o || o->kind == OrderKind::Station) if (!this->seen->berths.contains(v.goal)) this->Forget(v); }
	this->SyncAll(scene);
}

void Traffic::Step(Scene &scene, const Trains &trains)
{
	const int64_t tick = scene.economy.clock.tick;
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	if (int32_t y = DateOf(scene.economy.clock.day).year; y != this->year) { if (this->year) this->YearEnds(scene); this->year = y; }
	this->Makers(this->model_year, false, this->random, scene);
	if (tick % 20 == 0) {
		bool over = false;
		for (auto &[edge, until] : this->lanes->streets->works) over |= until <= tick;
		if (over) { auto now = std::make_shared<Streets>(*this->lanes->streets); std::erase_if(now->works, [&](auto &w) { return w.second <= tick; }); this->SetStreets(this->lanes->net, now); }
	}
	std::erase_if(this->wrecks, [&](const RoadWreck &w) { return tick - w.tick > WRECK_TICKS; });
	for (auto &[id, v] : this->vehicles) if ((tick + id * 7) % DAY_TICKS == 0) this->Day(v, scene);
	if (tick % (30 * DAY_TICKS) == 0) std::erase_if(this->pace, [](auto &p) { p.second -= p.second / 4; return p.second < 10; });

	this->Gates(scene, trains);
	this->Lights(tick);
	this->LeaveYards(scene);
	this->Ask(tick);
	for (auto &[id, v] : this->vehicles) switch (v.state) {
		case TrainState::Driving: case TrainState::Broken: this->Move(v, scene); break;
		case TrainState::AtStation: v.speed = 0; this->AtStop(v, scene); break;
		case TrainState::Turning: {
			if (v.stopped || --v.timer > 0) break; // Below 0: so long it has waited for the other side.
			this->Trim(v, tick);
			const Strip s = v.way.back();
			const Way back{s.lane.edge, !s.lane.forward};
			const double length = this->lanes->Of(s.lane.edge)->length, tail = this->PlaceIn(v, s.queue) - v.body, at = length - tail;
			const Lane to(back, 0);
			if (v.way.size() > 1 || !this->MayJoin(v, to, at)) break;
			const double side = -this->lanes->OffsetOf(s.lane) - this->lanes->OffsetOf(to);
			if (!this->Across(v, 3 + std::abs(side) * 1.2)) break;
			const std::vector<Borrowed> keep = v.borrowed;
			this->Unregister(v);
			v.borrowed = keep;
			Strip n;
			n.lane = to; n.from = this->lanes->Begin(back); n.end = this->lanes->End(back);
			v.way.assign(1, n);
			v.head = at - n.from; v.shift = side; v.flips++; v.entered = -1; v.waiting = -1;
			if (!v.route.empty()) v.route.pop_front();
			this->Register(v);
			v.state = TrainState::Driving; v.timer = 0;
			break;
		}
		default: break;
	}
	for (auto &[id, v] : this->vehicles) if ((tick + id * 13) % 200 == 0 && ((v.waiting >= 0 && tick - v.waiting > ROAD_STUCK && v.state != TrainState::InDepot) || (v.state == TrainState::Turning && v.timer < -ROAD_STUCK)) && this->Jammed(v)) this->Tow(v, scene);
	this->StepCars(scene);
	this->Tolls(scene);
}

/* ---------------------------------------------------------------- Age, service, replacement */

static int64_t WorthOf(const RoadVehicle &v, int32_t day)
{
	const int64_t whole = (v.Model().life + 3) * 365ll, left = std::max<int64_t>(whole - (day - v.built), 0);
	return MulDiv(v.value, left, whole);
}
int64_t Traffic::ValueOf(const RoadVehicle &v) const { return WorthOf(v, v.day); }
int32_t Traffic::BestOf(const Unit &unit, int32_t year, int32_t day) const { const RoadVehicle &v = static_cast<const RoadVehicle &>(unit); return AllowedReliability(v.Model(), year, (day - v.built) / 365); }

/** What follows from its model and its load. */
void Traffic::Refresh(RoadVehicle &v) const
{
	const RoadModel &m = v.Model();
	v.body = m.length / 10.0;
	v.kmh = m.kmh;
	v.top = m.kmh / 3.6;
	double mass = m.kilograms;
	for (const Hold &h : v.holds) for (const Packet &p : h.load.packets) mass += double(int64_t(p.amount) * SpecOf(p.kind).kilograms);
	v.pull = m.power * 1000.0 * DRIVE / mass;
}

void Traffic::Fit(RoadVehicle &v, Scene &scene)
{
	Hold h;
	h.kind = v.kind; h.room = RoomFor(v.Model(), v.kind); h.speed = v.Model().speed;
	for (Hold &old : v.holds) for (Packet &p : old.load.packets) {
		const int32_t room = h.kind == p.kind ? h.room - h.load.Amount() : 0;
		if (room > 0 && p.amount > 0) h.load.Add(Split(p, std::min(room, p.amount)));
		if (p.amount > 0) scene.economy.Lose(p);
	}
	v.holds.assign(1, h);
	this->Refresh(v);
	this->SyncLine(v.list, scene);
}

/** Everybody who came to the end of a toll road pays for all of it. */
void Traffic::Tolls(Scene &scene)
{
	Economy &e = scene.economy;
	for (auto [key, edge] : this->passed) {
		const Edge &road = this->lanes->Get(edge);
		auto v = key & CAR ? this->vehicles.end() : this->vehicles.find(key);
		if (!road.owner || (v == this->vehicles.end() && !(key & CAR)) || (v != this->vehicles.end() && v->second.company == road.owner)) continue;
		const int64_t price = e.Cost(std::llround(road.Length()) * TOLL[road.toll] / (key & CAR ? TOLL_CARS : 1));
		if (v != this->vehicles.end()) { e.Post(v->second.company, Row::RunRoad, -price, {Reason::Type::Vehicle, key}); v->second.cost += price; }
		e.Post(road.owner, Row::Network, price);
	}
	this->passed.clear();
}

void Traffic::Day(RoadVehicle &v, Scene &scene)
{
	Economy &e = scene.economy;
	const int32_t day = e.clock.day;
	v.day = day;
	const RoadModel &m = v.Model();
	if (day - v.built == m.life * 365) this->Tell(v, NewsKind::TrainOld, 1, v.name + " is getting old. It will break down more and more.", scene);
	if (v.state == TrainState::InDepot && v.stopped) return;
	const int64_t cost = v.running.Run(e.Cost(m.running, Setting::RunningCosts), DAY_TICKS);
	e.Post(v.company, Row::RunRoad, -cost, {Reason::Type::Vehicle, v.id});
	v.cost += cost;
	/* Once in each wait. What the one at the stop waits for may be made from what is held up behind it: then it never ends. */
	if (const int64_t left = e.clock.tick - v.waiting - YARD_NEWS; v.waiting >= 0 && v.state == TrainState::Driving && !v.stopped && left >= 0 && left < DAY_TICKS) if (const RoadVehicle *o = this->Keeper(v)) {
		const std::string text = o->name + " stands in the road at " + this->GoalText(*o, scene) + " until it is full, and " + v.name + " has waited behind it for three months. A stop with bays beside the road helps, or an order that does not wait for a full load.";
		this->Tell(v, NewsKind::TrainJam, 1, text, scene);
		if (o->company != v.company) this->Tell(*o, NewsKind::TrainJam, 1, text, scene);
	}
	const bool moving = v.state == TrainState::Driving && v.speed > 1 && !v.passes && v.way.back().type == Strip::Type::Lane && v.way.size() == 1;
	if (this->Wear(v, moving, this->random, scene)) { v.state = TrainState::Broken; v.timer = BROKEN_TICKS; v.breakdowns++; v.entered = -1; }
}

std::string Traffic::Replace(RoadVehicle &v, Scene &scene, bool now)
{
	Economy &e = scene.economy;
	const int32_t year = e.Today().year, day = e.clock.day;
	const Habits &habit = this->HabitsOf(v.company);
	const bool old = now || habit.Old(day - v.built, v.Model().life);
	Swap *rule = this->RuleFor(v, v.model, old);
	if (!rule && !now && !(habit.renew && old)) return "";
	if (!rule && now && v.built == day) return v.name + " is new already.";
	const uint16_t to = rule ? rule->to : v.model;
	const RoadModel &n = RoadModels()[to];
	auto tell = [&](const std::string &text) {
		if (now) return text;
		int32_t &told = rule ? rule->told : v.told_day;
		if (day - told < 365) return text;
		told = day;
		this->Tell(v, NewsKind::TrainReplace, 1, text, scene);
		return text;
	};
	if (!this->Sells(v.company, to, year)) return tell("The " + this->ModelName(v.company, to) + " is not for sale any more, so the old ones go on.");
	const int64_t price = e.Cost(n.price, Setting::BuildingCosts), cost = price - WorthOf(v, day);
	if (!e.CannotPay(v.company, cost).empty() || (!rule && !now && !e.settings[Setting::Unlimited] && rv::ItemOf(e.companies, v.company).cash - cost < habit.keep)) return tell("There is not enough money to replace old vehicles, so they go on.");
	e.Post(v.company, Row::NewVehicles, -price, {Reason::Type::Vehicle, v.id});
	e.Post(v.company, Row::SoldVehicles, price - cost, {Reason::Type::Vehicle, v.id});
	v.model = to; v.built = day; v.value = price;
	if (!n.Takes(v.kind)) v.kind = n.load;
	this->Fit(v, scene);
	return "";
}

/* ---------------------------------------------------------------- Commands */

void Traffic::Remove(uint32_t id, Scene &scene)
{
	auto v = this->vehicles.find(id);
	if (v == this->vehicles.end()) return;
	scene.stations.Vanish(v->second.caller, v->second.holds, scene.economy);
	if (!v->second.way.empty()) this->Unregister(v->second); else this->GiveBack(v->second);
	const uint32_t list = v->second.list;
	this->vehicles.erase(v);
	this->SyncLine(list, scene);
	this->Clean();
}

Answer Traffic::Buy(uint8_t company, uint32_t yard, uint16_t model, Cargo kind, Scene &scene)
{
	auto y = this->lanes->streets->yards.find(yard);
	if (y == this->lanes->streets->yards.end()) return No("This depot no longer exists.");
	if (y->second.company != company) return No("This depot belongs to another company.");
	if (model >= RoadModels().size()) return No("This model does not exist.");
	const RoadModel &m = RoadModels()[model];
	if (!this->Sells(company, model, scene.economy.Today().year)) return No("The " + this->ModelName(company, model) + " is not for sale now.");
	if (m.tram != y->second.tram) return No(m.tram ? "Trams need a tram depot." : "This depot is only for trams.");
	if (kind != NOTHING && !Known(kind)) return No("This cargo does not exist.");
	if (kind != NOTHING && !m.Takes(kind)) return No(std::string("The ") + m.name + " cannot carry " + SpecOf(kind).name + ".");
	int32_t count = 0;
	for (auto &[id, v] : this->vehicles) count += v.company == company;
	if (count >= std::min(this->most_vehicles, scene.economy.settings[Setting::MostRoadVehicles])) return No("You have " + std::to_string(count) + " road vehicles. More are not allowed in this game.");
	const int64_t cost = scene.economy.Cost(m.price, Setting::BuildingCosts);
	if (std::string why = scene.economy.CannotPay(company, cost); !why.empty()) return No(why);
	RoadVehicle v;
	v.id = v.key = this->next++; v.company = company; v.name = this->NewName(company); v.depot = yard;
	v.model = model; v.built = v.day = v.serviced = scene.economy.clock.day; v.value = cost; v.kind = kind == NOTHING ? m.load : kind;
	v.list = this->NewList(company, {});
	v.reliability = AllowedReliability(m, scene.economy.Today().year, 0);
	const uint32_t id = v.id;
	this->vehicles[id] = std::move(v);
	scene.economy.Post(company, Row::NewVehicles, -cost, {Reason::Type::Vehicle, id});
	this->Fit(rv::ItemOf(this->vehicles, id), scene);
	return {true, "", cost, id};
}

template <> Answer Traffic::Run(uint8_t company, const BuyRoad &c, Scene &scene) { return this->Buy(company, c.yard, c.model, c.kind, scene); }
template <> Answer Traffic::Run(uint8_t company, const SellRoad &c, Scene &scene)
{
	Answer a;
	const RoadVehicle *v = static_cast<RoadVehicle *>(this->InShed(company, c.vehicle, a));
	if (!v) return a;
	const int64_t back = WorthOf(*v, scene.economy.clock.day);
	scene.economy.Post(company, Row::SoldVehicles, back, {Reason::Type::Vehicle, c.vehicle});
	this->Remove(c.vehicle, scene);
	return {true, "", -back, c.vehicle};
}
template <> Answer Traffic::Run(uint8_t company, const CopyRoad &c, Scene &scene)
{
	Answer a;
	if (!this->Mine(company, c.vehicle, a)) return a;
	{ const RoadVehicle &old = rv::ItemOf(this->vehicles, c.vehicle); a = this->Buy(company, c.yard ? c.yard : old.depot, old.model, old.kind, scene); }
	if (!a.ok) return a;
	RoadVehicle &n = rv::ItemOf(this->vehicles, a.id);
	const RoadVehicle &old = rv::ItemOf(this->vehicles, c.vehicle);
	n.group = old.group; n.service_days = old.service_days;
	const uint32_t empty = n.list;
	if (c.share) n.list = old.list; else rv::ItemOf(this->lists, n.list).orders = rv::ItemOf(this->lists, old.list).orders;
	this->Fit(n, scene);
	if (c.share) { this->Clean(); scene.stations.DropLine(empty); }
	return a;
}
bool Traffic::ChangeFor(RoadVehicle &v, Cargo kind, Scene &scene, Answer &a, bool stop)
{
	const RoadModel &m = v.Model();
	if (!m.Takes(kind)) { a = No(std::string("The ") + m.name + " cannot carry " + (kind == NOTHING ? "this" : SpecOf(kind).name) + "."); return false; }
	a = {true, "", 0, v.id};
	if (v.kind == kind) return true;
	const int64_t cost = scene.economy.Cost(m.price / (stop ? REFIT_STOP : REFIT_DEPOT), Setting::BuildingCosts);
	if (std::string why = scene.economy.CannotPay(v.company, cost); !why.empty()) { a = No(why); return false; }
	scene.economy.Post(v.company, Row::NewVehicles, -cost, {Reason::Type::Vehicle, v.id});
	v.kind = kind; a.cost = cost;
	this->Fit(v, scene);
	return true;
}
template <> Answer Traffic::Run(uint8_t company, const RefitRoad &c, Scene &scene)
{
	Answer a;
	if (Unit *v = this->InShed(company, c.vehicle, a)) this->ChangeFor(static_cast<RoadVehicle &>(*v), c.kind, scene, a);
	return a;
}
template <> Answer Traffic::Run(uint8_t company, const TurnRoad &c, Scene &scene)
{
	Answer a;
	Unit *u = this->Mine(company, c.vehicle, a);
	if (!u) return a;
	RoadVehicle &v = static_cast<RoadVehicle &>(*u);
	if (v.state != TrainState::Driving || v.way.back().type != Strip::Type::Lane) return No(v.name + " is not on the road.");
	std::vector<uint16_t> can;
	const Way back{v.way.back().lane.edge, !v.way.back().lane.forward};
	if (this->lanes->LanesOf(back)) this->lanes->TurnsFrom(Lane(v.way.back().lane, this->lanes->LanesOf(v.way.back().lane) - 1), back, can);
	if (can.empty() || v.Model().tram) return No("There is no room to turn around at the next crossing.");
	/* From there on it looks for its goal again. */
	v.aim = Aim::Point; v.goal = 0; v.goal_way = back; v.goal_s = 0;
	v.route.assign(1, back);
	v.searched = scene.economy.clock.tick;
	return {true, "", 0, v.id};
}
template <> Answer Traffic::Run(uint8_t, const CarsRule &c, Scene &) { this->cars_percent = std::clamp(c.percent, 0, 300); return {true, "", 0, 0}; }
template <> Answer Traffic::Run(uint8_t company, const SendToDepot &c, Scene &scene)
{
	Answer a;
	Unit *u = this->Mine(company, c.train, a);
	if (!u) return a;
	RoadVehicle &v = static_cast<RoadVehicle &>(*u);
	if (v.state == TrainState::InDepot) return No(v.name + " is in a depot already.");
	if (v.to_depot && v.stay == c.stay) { v.to_depot = v.stay = false; this->Forget(v); return {true, "", 0, v.id}; }
	const bool was = v.to_depot;
	v.to_depot = true;
	const Strip &s = v.way.back();
	if (s.type == Strip::Type::Lane && !this->Find(v, s.lane, std::max(s.from, this->PlaceIn(v, s.queue)) + v.speed * v.speed / (2 * ROAD_EASE), this->GoalsOf(v, scene)).found) { v.to_depot = was; return No(v.name + " finds no way to a depot."); }
	v.stay = c.stay;
	this->Forget(v);
	return {true, "", 0, v.id};
}
template <> Answer Traffic::Run(uint8_t company, const NameMark &c, Scene &)
{
	const std::string name = ShortText(c.name, 40);
	if (name.empty()) return No("Give it a name.");
	auto now = std::make_shared<Streets>(*this->lanes->streets);
	for (auto &[id, y] : now->yards) if (y.name == name) return No("This name is used already.");
	for (auto &[id, w] : now->points) if (w.name == name) return No("This name is used already.");
	if (auto y = now->yards.find(c.id); y != now->yards.end() && y->second.company == company) y->second.name = name;
	else if (auto w = now->points.find(c.id); w != now->points.end() && w->second.company == company) w->second.name = name;
	else return No("This is not yours.");
	this->SetStreets(this->lanes->net, now);
	return {true, "", 0, c.id};
}
Answer Traffic::ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) { return this->Run(company, SendToDepot{unit, stay}, scene); }

Answer Traffic::Do(uint8_t company, const TrafficCommand &command, Scene &scene)
{
	if (!scene.economy.companies.contains(company)) return No("This company no longer exists.");
	this->Heed(scene.economy);
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	return std::visit([&](const auto &one) {
		if constexpr (requires { this->Shared(company, one, scene); }) return this->Shared(company, one, scene);
		else return this->Run(company, one, scene);
	}, command);
}

Dispatch::Mark Traffic::MarkOf(OrderKind kind, uint32_t id) const
{
	const Streets &s = *this->lanes->streets;
	if (kind == OrderKind::Waypoint) if (auto w = s.points.find(id); w != s.points.end()) return {true, w->second.company, w->second.name};
	if (kind == OrderKind::Depot) if (auto y = s.yards.find(id); y != s.yards.end()) return {true, y->second.company, y->second.name};
	return {};
}
bool Traffic::Stops(StopKind kind, const OrderList &list) const
{
	for (auto &[id, v] : this->vehicles) if (v.list == list.id) return kind == StopFor(v);
	return kind == StopKind::Bus || kind == StopKind::Truck;
}
std::string Traffic::BadSwap(uint16_t from, uint16_t to) const
{
	if (from >= RoadModels().size() || to >= RoadModels().size()) return "This model does not exist.";
	const RoadModel &a = RoadModels()[from], &b = RoadModels()[to];
	if (a.tram != b.tram) return "A tram can only be replaced by a tram.";
	return a.load != b.load ? "The new model must carry the same." : "";
}

void Traffic::Merged(uint8_t from, uint8_t to)
{
	this->ListsMerged(from, to);
	auto now = std::make_shared<Streets>(*this->lanes->streets);
	for (auto &[id, y] : now->yards) if (y.company == from) y.company = to;
	for (auto &[id, w] : now->points) if (w.company == from) w.company = to;
	this->SetStreets(this->lanes->net, now);
}
void Traffic::Closed(uint8_t company, Scene &scene)
{
	std::vector<uint32_t> gone;
	for (auto &[id, v] : this->vehicles) if (v.company == company) gone.push_back(id);
	for (uint32_t id : gone) this->Remove(id, scene);
	this->ListsClosed(company);
	auto now = std::make_shared<Streets>(*this->lanes->streets);
	std::erase_if(now->yards, [&](auto &y) { return y.second.company == company; });
	std::erase_if(now->points, [&](auto &w) { return w.second.company == company; });
	this->SetStreets(this->lanes->net, now);
}

/* ---------------------------------------------------------------- Asking */

bool Traffic::Holds(uint32_t edge) const
{
	const Edge *e = this->lanes->net->GetEdge(edge);
	if (!e || e->kind != Kind::Road) return false;
	for (auto &[id, v] : this->vehicles) for (const Strip &s : v.way) if (s.lane.edge == edge || s.to.edge == edge) return true;
	return false;
}
bool Traffic::HoldsYard(uint32_t yard) const
{
	for (auto &[id, v] : this->vehicles) if ((v.state == TrainState::InDepot && v.depot == yard) || (!v.way.empty() && (v.way.front().yard == yard || v.way.back().yard == yard))) return true;
	return false;
}
std::string Traffic::Danger(const StreetsPtr &now) const
{
	for (auto &[id, y] : this->lanes->streets->yards) if (!now->yards.contains(id) && this->HoldsYard(id)) return "There are vehicles in this depot, or on their way in or out. Sell them or send them away first.";
	if (now->left_hand != this->lanes->streets->left_hand && !this->vehicles.empty()) return "Traffic can only change sides while there are no vehicles.";
	return "";
}

std::string Traffic::Danger(const Layout &next) const
{
	for (auto &[id, v] : this->vehicles) for (const Strip &s : v.way) if (s.court && !next.slabs.contains(s.court)) return v.name + " is in this yard. Try again when it has left.";
	return "";
}

std::string Traffic::Danger(const RingPlan &plan) const
{
	/* What goes of each road, with the new crossing at its end. In metres from its start. */
	std::map<uint32_t, std::pair<double, double>> gone;
	for (auto &[id, parts] : plan.split) {
		const Edge *old = this->lanes->net->GetEdge(id);
		if (!old || parts.size() != 2) return "The roads have changed here. Try again.";
		const bool first = std::find(plan.gone.begin(), plan.gone.end(), parts[0]) != plan.gone.end();
		const Edge &stays = *plan.after->GetEdge(parts[first ? 1 : 0]);
		gone[id] = first ? std::pair{0.0, old->Length() - stays.Length() + stays.cut_a} : std::pair{stays.Length() - stays.cut_b, old->Length()};
	}
	/* Whether a stretch of a lane, in the direction of travel, lies in what goes. */
	auto hit = [&](const Lane &l, double from, double to) {
		auto g = gone.find(l.edge);
		if (g == gone.end()) return false;
		const double length = this->lanes->net->GetEdge(l.edge)->Length();
		if (!l.forward) { const double turned = length - to; to = length - from; from = turned; }
		return to > g->second.first && from < g->second.second;
	};
	for (auto &[id, v] : this->vehicles) {
		double at = 0;
		for (const Strip &s : v.way) {
			const double start = at, from = std::max(v.Tail() - 1, start), to = std::min(v.head + 1, start + s.Length());
			at += s.Length();
			if (from > to) continue;
			bool on = false;
			if (s.type == Strip::Type::Lane) on = hit(s.lane, s.from + from - start, s.from + to - start);
			else if (s.type == Strip::Type::Turn) { const double end = this->lanes->net->GetEdge(s.lane.edge)->Length(); on = hit(s.lane, end - 0.1, end) || hit(s.to, 0, 0.1); }
			if (on) return v.name + " is on this crossing. Try again when it has passed.";
		}
	}
	return "";
}

/** @param joined For undo: pieces that are one road again. Whoever is on another road that goes is in the way. */
std::string Traffic::Danger(const Network &next, const std::map<uint32_t, MovedTo> *joined) const
{
	const Lanes &l = *this->lanes;
	if (joined) for (auto &[id, v] : this->vehicles) for (const Strip &s : v.way) {
		for (uint32_t edge : {s.lane.edge, s.to.edge}) if (edge && !next.GetEdge(edge) && !joined->contains(edge)) return v.name + " is on this road, or on its way there. Try again when it has passed.";
		/* It turns round on the crossing that goes. */
		if (s.type == Strip::Type::Turn && s.lane.forward != s.to.forward && !next.GetNode(l.EndOf(s.lane))) return v.name + " turns round on this crossing. Try again when it has left.";
	}
	/* What a road will be. */
	auto changed = [&](uint32_t id) -> const Edge * {
		const Edge *a = l.net->GetEdge(id), *b = next.GetEdge(id);
		return a && b && a != b && a->kind == Kind::Road && (a->road != b->road || a->one_way != b->one_way || a->tram != b->tram) ? b : nullptr;
	};
	auto goes = [](const Edge &e, bool forward) { return !e.one_way || (e.one_way > 0) == forward; };
	for (auto &[id, y] : l.streets->yards) {
		const Edge *e = changed(y.edge);
		if (!e) continue;
		const RoadSpec &spec = SpecOf(e->road);
		if (e->road == RoadKind::Highway) return y.name + " is beside this road. Nothing can drive out on to a highway.";
		if (y.tram ? !(e->tram || e->road == RoadKind::Tramway) : !spec.cars) return y.name + " could not be reached any more.";
		if (spec.half + spec.side > (y.p.XY() - e->path.At(y.s)).Length() + 0.5) return y.name + " stands too close beside this road for a wider one.";
		if (!goes(*e, (y.side == 1) == (l.Kerb() == 1))) return y.name + " is on the other side of the road: nothing could drive in with this direction.";
	}
	for (auto &[id, v] : this->vehicles) for (const Strip &s : v.way) for (const Lane *lane : {&s.lane, &s.to}) {
		const Edge *e = lane->edge ? changed(lane->edge) : nullptr;
		if (!e) continue;
		if (goes(*e, lane->forward) && (v.Model().tram ? e->tram || e->road == RoadKind::Tramway : SpecOf(e->road).cars)) continue;
		return v.name + " is on this road and could not go on. Try again when it has passed.";
	}
	/* Two beside each other need two lanes. */
	struct On { uint32_t id; int lane; double from, to; };
	std::map<std::pair<uint32_t, bool>, std::vector<On>> roads;
	for (auto &[id, v] : this->vehicles) {
		double at = 0;
		for (const Strip &s : v.way) {
			const double from = std::max(v.Tail(), at), to = std::min(v.head, at + s.Length());
			if (s.type == Strip::Type::Lane && from < to) if (const Edge *e = changed(s.lane.edge); e && s.lane.index >= SpecOf(e->road).lanes * (e->one_way && e->road != RoadKind::Highway ? 2 : 1) - 1) roads[{s.lane.edge, s.lane.forward}].push_back({id, s.lane.index, s.from + from - at, s.from + to - at});
			at += s.Length();
		}
	}
	for (auto &[road, list] : roads) for (const On &a : list) for (const On &b : list) if (a.lane < b.lane && a.from < b.to + 2 && b.from < a.to + 2) return rv::ItemOf(this->vehicles, b.id).name + " drives beside another vehicle here, and the road would be too narrow. Try again when it has passed.";
	return "";
}

Vec3 Traffic::HeadOf(const RoadVehicle &v) const
{
	Vec3 p;
	if (this->Point(v, 0, p)) return p;
	auto y = this->lanes->streets->yards.find(v.depot);
	return y == this->lanes->streets->yards.end() ? Vec3{} : y->second.p;
}

std::string Traffic::StatusOf(const RoadVehicle &v, const Scene &scene) const
{
	const int kmh = int(std::lround(v.speed * 3.6));
	const std::string goal = this->GoalText(v, scene);
	if (v.state == TrainState::Broken) return "Broken down.";
	if (v.state == TrainState::AtStation) return v.passed_by && v.caller.phase == Caller::Phase::Done ? "Waiting for a gap in the traffic." : this->AtStopText(v, scene);
	if (v.state == TrainState::InDepot) {
		if (v.stopped) return "Stopped in a depot.";
		if (v.timer > 0) return "Being serviced.";
	}
	if (v.state == TrainState::Turning) return "The driver walks to the other end.";
	if (v.stopped) return v.speed > 0 ? "Stopping." : "Stopped.";
	if (v.trouble == Unit::Trouble::NoWay) return "No way to " + goal + ".";
	if (v.trouble == Unit::Trouble::NoOrders) return "No orders.";
	if (v.trouble == Unit::Trouble::Endless) return "Its orders never arrive anywhere.";
	if (v.state == TrainState::InDepot) return "Waiting for a gap in the traffic.";
	const int seconds = v.waiting < 0 ? 0 : int((scene.economy.clock.tick - v.waiting) / 20);
	if (!v.way.empty() && v.way.back().court && v.aim != Aim::Berth) return "Leaving its bay.";
	if (seconds > 3 && v.aim == Aim::Berth && v.route.empty()) if (auto b = scene.stations.Plan()->berths.find(v.goal); b != scene.stations.Plan()->berths.end() && b->second.yard) return "Waiting for a free bay.";
	if (seconds > 3 && v.aim == Aim::Yard && v.route.empty()) return "Waiting until the gate of the depot is free.";
	if (seconds > 3 && !v.way.empty() && v.way.back().type == Strip::Type::Lane && v.way.back().end - this->PlaceIn(v, v.way.back().queue) > 6) return Text("Waiting behind others for %d seconds.", seconds);
	if (seconds > 3) return Text("Waiting at a crossing for %d seconds.", seconds);
	return Text("On the way to %s, %d km/h.", goal.c_str(), kmh);
}

Facts Traffic::FactsOf(uint8_t company, int32_t day) const
{
	Facts f;
	bool first = true;
	for (auto &[id, v] : this->vehicles) {
		if (v.company != company) continue;
		f.vehicles++;
		const int64_t before = v.earned_before - v.cost_before;
		f.earning += v.whole_year && before > 0;
		f.losing += v.losing;
		f.property += WorthOf(v, day);
		if (day - v.built >= 730) { f.old_vehicles++; if (first || before < f.worst) f.worst = before; first = false; }
	}
	for (auto &[id, y] : this->lanes->streets->yards) if (y.company == company) f.property += YARD_PRICE / 2;
	return f;
}

/* ---------------------------------------------------------------- Saving */

uint64_t Traffic::Digest() const { Hasher h; h(*this); return h.hash; }
std::vector<uint32_t> Traffic::Standing() const
{
	std::vector<uint32_t> out;
	for (size_t q = 0; q < this->queues.size(); q++) if (!this->queues[q].empty()) { out.push_back(uint32_t(q)); for (const Mover *m : this->queues[q]) out.push_back(m->key); out.push_back(0); }
	return out;
}
std::shared_ptr<const Traffic> Traffic::Copy() const
{
	auto to = std::make_shared<Traffic>(0);
	to->vehicles = this->vehicles; to->cars = this->cars; to->lists = this->lists; to->groups = this->groups; to->swaps = this->swaps; to->habits = this->habits; to->offers = this->offers;
	to->random = this->random; to->streets_saved = this->streets_saved; to->cars_percent = this->cars_percent; to->most_vehicles = this->most_vehicles;
	to->next = this->next; to->next_car = this->next_car; to->year = this->year; to->model_year = this->model_year;
	to->wrecks = this->wrecks; to->pace = this->pace; to->junctions = this->junctions;
	return to;
}
std::vector<uint8_t> Traffic::Save() const { Saver s; s(*this); return Sealed(std::move(s)); }

bool Traffic::Healthy() const
{
	const Lanes &l = *this->lanes;
	if (!FitsOn(*l.streets, *l.net)) return false;
	auto lane = [&](const Lane &x) { return l.Of(x.edge) && x.index < l.LanesOf(x); };
	auto fine = [&](const Mover &m) {
		for (const Way &w : m.route) if (!l.Of(w.edge)) return false;
		for (const Borrowed &b : m.borrowed) if (!lane(b.lane)) return false;
		for (const Strip &s : m.way) {
			if (s.type == Strip::Type::Lane && !lane(s.lane)) return false;
			if (s.type == Strip::Type::Turn && !(lane(s.lane) && lane(s.to) && l.Find(s.lane, s.to))) return false;
			if ((s.type == Strip::Type::In && !lane(s.lane)) || (s.type == Strip::Type::Out && !lane(s.to))) return false;
			if ((s.court && s.line.empty()) || (!s.line.empty() && (s.line.size() < 2 || s.end > 1000 || s.yard)) || !(s.across >= 0 && s.across < 40)) return false;
			if ((s.yard != 0 || !s.line.empty()) != (s.type == Strip::Type::In || s.type == Strip::Type::Out) || (s.yard && !l.streets->yards.contains(s.yard))) return false;
		}
		if (m.old_lane >= 0 && (m.way.empty() || m.way.back().type != Strip::Type::Lane || m.old_lane >= l.LanesOf(m.way.back().lane))) return false;
		return m.way.empty() || m.way.back().type == Strip::Type::Lane || m.way.back().type == Strip::Type::In || m.way.back().court;
	};
	for (auto &[id, x] : this->lists) if (x.id != id) return false;
	for (auto &[id, v] : this->vehicles) {
		if (v.id != id || v.key != id || (id & CAR) || v.model >= RoadModels().size() || !this->lists.contains(v.list) || !fine(v) || v.way.empty() != (v.state == TrainState::InDepot)) return false;
		if (v.state != TrainState::AtStation && v.aim != Aim::None && !v.route.empty() && !l.Of(v.goal_way.edge)) return false; // At a stop its road may be divided: it looks for a new way when it leaves.
		if (const int n = int(rv::ItemOf(this->lists, v.list).orders.size()); v.order < 0 || (n ? v.order >= n : v.order != 0)) return false;
		for (uint32_t o : {v.passes, v.passed_by}) if (o && o != NOBODY && !(o & CAR ? this->cars.contains(o & ~CAR) : this->vehicles.contains(o))) return false;
	}
	for (auto &[id, c] : this->cars) {
		if (c.key != (id | CAR) || c.way.empty() || !fine(c) || c.way.back().type == Strip::Type::Turn) return false;
		for (uint32_t o : {c.passes, c.passed_by}) if (o && o != NOBODY && !(o & CAR ? this->cars.contains(o & ~CAR) : this->vehicles.contains(o))) return false;
	}
	return true;
}

bool Traffic::Loaded(NetworkPtr net)
{
	this->lanes = std::make_shared<const Lanes>(std::move(net), this->streets_saved, nullptr);
	this->seen = nullptr;
	if (!this->Healthy()) return false;
	this->Reset();
	for (auto &[id, v] : this->vehicles) { this->Refresh(v); this->Register(v); }
	for (auto &[id, c] : this->cars) { c.Made(); this->Register(c); }
	return true;
}

bool Traffic::Restore(const std::vector<uint8_t> &bytes, NetworkPtr net)
{
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Traffic copy(0);
	Loader l(inside);
	l(copy);
	if (!l.Good() || !l.AtEnd()) return false;
	if (!copy.Loaded(std::move(net))) return false;
	*this = std::move(copy);
	return true;
}

} // namespace rv
