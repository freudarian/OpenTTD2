// Riverfold: yards with bays: where they lie, and how vehicles drive through them.
#include "rv/bays.h"
#include "rv/traffic.h"
#include "rv/tuning.h"
#include <algorithm>

namespace rv {

using namespace tune;

/* Along the road, from where a vehicle leaves its lane: two bends to the back lane and one into the first bay. */
static constexpr double FIRST = 3 * BAY_BEND, SLIP = 16, SLIP_BEND = 15;
/* From the last bay: the bend out of it, the front lane, and the slip road into the lane of the road. */
static constexpr double LAST = BAY_BEND + 3 + SLIP + 3;

double BaysLong(int count) { return FIRST + BAY_WIDE * (count - 1) + LAST; }

Slab &AddBays(Layout &layout, uint32_t station, StopKind kind, const Edge &e, double from, int count, int side, double z)
{
	const RoadSpec &spec = SpecOf(e.road);
	const double to = from + BaysLong(count);
	const Vec2 a = e.path.At(from), b = e.path.At(to), along = (b - a).Unit(), out = along.Left() * side;
	const double off = spec.half + spec.side + BAYS_DEEP / 2, length = (b - a).Length();
	Slab s;
	s.id = layout.next++; s.station = station; s.width = BAYS_DEEP; s.z = z; s.bays = uint8_t(count);
	const int parts = int(std::ceil((length - 6) / 2));
	for (int i = 0; i <= parts; i++) s.line.push_back(a + along * Lerp(3, length - 3, double(i) / parts) + out * off);
	for (int i = 0; i < count; i++) {
		Berth bay;
		bay.id = layout.next++; bay.station = station; bay.kind = kind; bay.edge = e.id; bay.from = from; bay.to = to; bay.side = int8_t(side);
		bay.yard = s.id; bay.bay = uint8_t(i);
		bay.line = {a, a + along * (length / 2) + out * off};
		layout.berths[bay.id] = bay;
	}
	return layout.slabs[s.id] = s;
}

Way BaySide(const Lanes &lanes, const Berth &b) { return {b.edge, b.side == lanes.Kerb()}; }
double BayEntry(const Lanes &lanes, const Berth &b) { const Way w = BaySide(lanes, b); return lanes.OnEdge(w, w.forward ? b.from : b.to); }
double BayExit(const Lanes &lanes, const Berth &b) { const Way w = BaySide(lanes, b); return lanes.OnEdge(w, w.forward ? b.to : b.from); }

/** Straight lines with round corners. */
static Path Rounded(const std::vector<Vec2> &corners, const std::vector<double> &radius)
{
	Path out;
	auto add = [&](const Arc &a) { if (a.length > 1e-6) { out.arcs.push_back(a); out.length += a.length; } };
	Vec2 at = corners[0];
	for (size_t i = 1; i < corners.size(); i++) {
		const Vec2 dir = (corners[i] - corners[i - 1]).Unit();
		double cut = 0, turn = 0, r = 0;
		if (i + 1 < corners.size()) {
			const Vec2 next = (corners[i + 1] - corners[i]).Unit();
			turn = Atan2(dir.Cross(next), dir.Dot(next)); r = radius[i - 1];
			cut = r * std::abs(dir.Cross(next)) / (1 + dir.Dot(next));
		}
		add({at, dir, 0, std::max(0.0, (corners[i] - at).Dot(dir) - cut)});
		if (r > 0) add({corners[i] - dir * cut, dir, (turn > 0 ? 1 : -1) / r, std::abs(turn) * r});
		if (r > 0) at = out.arcs.back().At(out.arcs.back().length);
	}
	return out;
}

std::vector<Vec3> BayLine(const Lanes &lanes, const Berth &b, double z, BayPart part)
{
	const Lane lane(BaySide(lanes, b), 0);
	const Vec3 in = lanes.Point(lane, BayEntry(lanes, b)), out = lanes.Point(lane, BayExit(lanes, b));
	const RoadSpec &spec = SpecOf(lanes.Get(b.edge).road);
	const Vec2 along = (out.XY() - in.XY()).Unit(), away = along.Left() * lanes.Kerb();
	const double length = (out.XY() - in.XY()).Length();
	/* The yard begins behind the pavement: its lane along the front, the bays, and the lane at the back. */
	const double front = spec.half + spec.side - std::abs(lanes.OffsetOf(lane)) + BAYS_EDGE, nose = front + BAY_BEND, tail = nose + BAY_LONG, back = tail + BAY_BEND;
	const double bay = FIRST + BAY_WIDE * b.bay, slip = length - 3 - SLIP;
	auto at = [&](double u, double d) { return in.XY() + along * u + away * d; };
	Path path;
	double from = z, to = z;
	switch (part) {
		case BayPart::In: path = Rounded({at(0, 0), at(BAY_BEND, 0), at(BAY_BEND, back), at(bay, back), at(bay, nose)}, {BAY_BEND, BAY_BEND, BAY_BEND}); from = in.z; break;
		case BayPart::Out: path = Rounded({at(bay, tail), at(bay, front), at(slip - 3, front)}, {BAY_BEND}); break;
		default: path = Rounded({at(slip - 3, front), at(slip, front), at(slip + SLIP, 0), at(length, 0)}, {SLIP_BEND, SLIP_BEND}); to = out.z; break;
	}
	const std::vector<Vec2> flat = path.Points(std::max(2, int(std::ceil(path.length)) + 1));
	std::vector<Vec3> line;
	for (size_t i = 0; i < flat.size(); i++) {
		/* The height changes on the driveway, not under the bays. */
		const double s = path.length * double(i) / double(flat.size() - 1), share = std::min(1.0, s / std::min(16.0, path.length));
		line.push_back({flat[i].x, flat[i].y, Lerp(from, to, share)});
	}
	return line;
}

double FromBays(const Slab &s, Vec2 p)
{
	const Vec2 a = s.line.front(), way = s.line.back() - a, dir = way.Unit(), to = p - a;
	return std::max({std::abs(to.Cross(dir)) - s.width / 2, -to.Dot(dir), to.Dot(dir) - way.Length()});
}
bool OnBays(const Slab &s, Vec2 p, double room) { return FromBays(s, p) < room; }

/* ---------------------------------------------------------------- Vehicles in the yard */

using Aim = RoadVehicle::Aim;

Traffic::Court Traffic::CourtOf(uint32_t slab, const Mover *not_me, double ahead_of) const
{
	Court c;
	for (auto &[id, v] : this->vehicles) {
		double at = v.head; // Its front, from the start of the strip.
		for (const Strip &s : v.way) {
			const double front = at;
			at -= s.Length();
			if (s.court != slab || static_cast<const Mover *>(&v) == not_me) continue;
			if (s.bay) c.bays.insert(s.bay);
			if (s.type == Strip::Type::In) { if (front - v.body < s.end - BAY_LONG && front > ahead_of) c.in = std::min(c.in, front - v.body); }
			else if (s.bay) { if (front - s.end > ahead_of) c.out = std::max(c.out, s.end - front + v.body); }
		}
	}
	return c;
}

Strip Traffic::BayStrip(const Berth &b, const Layout &layout, BayPart part) const
{
	Strip s;
	s.type = part == BayPart::In ? Strip::Type::In : Strip::Type::Out;
	(part == BayPart::In ? s.lane : s.to) = Lane(BaySide(*this->lanes, b), 0);
	s.court = b.yard; s.bay = part == BayPart::Join ? 0 : b.id;
	const std::vector<Vec3> line = BayLine(*this->lanes, b, layout.slabs.at(b.yard).z, part);
	for (const Vec3 &p : line) s.line.push_back({p});
	for (size_t i = 1; i < line.size(); i++) s.end += (line[i].XY() - line[i - 1].XY()).Length();
	return s;
}

bool Traffic::IntoBay(RoadVehicle &v, const Berth &any, Scene &scene)
{
	const LayoutPtr layout = scene.stations.Plan();
	Strip &s = v.way.back();
	const double place = this->PlaceIn(v, s.queue);
	/* Who stands just behind the gate must be gone, or its corner touches them in the bend. */
	if (const Mover *u = this->Before(s.queue, place, &v); u && this->PlaceIn(*u, s.queue) - u->body < v.goal_s + DRIVEWAY) return false;
	const Court c = this->CourtOf(any.yard, &v, -1e9);
	if (c.in < ROAD_GAP) return false;
	const Order *o = this->OrderOf(v);
	const Berth *best = nullptr;
	for (auto &[id, b] : layout->berths) if (b.yard == any.yard && !c.bays.contains(id) && (!o || !o->berth || o->berth == id)) { best = &b; break; }
	if (!best) return false;
	v.goal = best->id;
	s.end = std::max(v.goal_s, place);
	v.way.push_back(this->BayStrip(*best, *layout, BayPart::In));
	v.waiting = -1;
	return true;
}

void Traffic::InBay(RoadVehicle &v, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	const LayoutPtr layout = scene.stations.Plan();
	this->Drive(v, -1, v.stopped || v.state == TrainState::Broken, tick);
	if (v.state == TrainState::Broken) { if (v.speed == 0 && --v.timer <= 0) v.state = TrainState::Driving; return; }
	double rest = -v.head;
	for (const Strip &s : v.way) rest += s.Length();
	Strip &s = v.way.back();
	/* The yard is gone, which only happens when somebody did not ask Danger(). */
	const Berth *bay = nullptr;
	for (const Strip &x : v.way) if (x.bay) if (auto b = layout->berths.find(x.bay); b != layout->berths.end()) bay = &b->second;
	if (!bay) { if (v.speed == 0) this->Tow(v, scene); return; }
	if (s.type == Strip::Type::In) {
		if (rest > 0.02) return;
		v.speed = 0;
		if (v.aim == Aim::Berth) { this->Arrive(v, scene); if (v.state != TrainState::AtStation) v.aim = Aim::None; return; }
		if (v.stopped || (tick + v.id) % 5) return;
		const Strip out = this->BayStrip(*bay, *layout, BayPart::Out);
		/* Those who pass in front of it go first. */
		if (this->CourtOf(s.court, &v, -1e9).out > out.end - BAY_LONG - 2 * BAY_BEND) return;
		/* Where to? Without an answer it drives out as well, and does not keep the bay from others. */
		if (tick - v.searched < ROAD_SEARCH / 2) return;
		v.searched = tick;
		Found f;
		Unit::Trouble trouble;
		if (!v.to_depot && !this->Decide(v, v.order, scene, trouble)) this->Vex(v, trouble, scene);
		else {
			f = this->Find(v, s.lane, BayExit(*this->lanes, *bay), this->GoalsOf(v, scene));
			this->Vex(v, f.found ? Unit::Trouble::None : Unit::Trouble::NoWay, scene);
		}
		this->Unregister(v);
		v.way.assign(1, out);
		v.head = BAY_LONG;
		v.route.clear(); v.goal = 0;
		if (f.found) { v.aim = f.goal.aim; v.goal = f.goal.id; v.goal_way = f.goal.way; v.goal_s = f.goal.s; v.route = f.route; }
		this->Register(v);
		return;
	}
	/* At the edge of the road: on as soon as there is a gap. */
	if (v.stopped || rest > v.speed * v.speed / (2 * ROAD_EASE) + 2) return;
	const Lane lane = s.to;
	const double join = BayExit(*this->lanes, *bay);
	const Strip slip = this->BayStrip(*bay, *layout, BayPart::Join);
	if (!this->MayJoin(v, lane, join - slip.end - rest)) { if (v.speed == 0 && v.waiting < 0) v.waiting = tick; return; }
	Strip on;
	on.lane = lane; on.from = join; on.end = this->lanes->End(lane);
	this->Unregister(v);
	v.way.push_back(slip);
	v.way.push_back(on);
	this->Register(v);
	v.waiting = -1; v.entered = -1;
}

} // namespace rv
