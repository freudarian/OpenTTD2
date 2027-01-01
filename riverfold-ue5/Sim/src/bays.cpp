// Riverfold: yards with bays: where they lie, and how vehicles drive through them.
#include "rv/bays.h"
#include "rv/traffic.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

using namespace tune;

double BayShape::First() const { return 3 * this->bend; } // Two bends to the back lane and one into the first bay.
double BayShape::Last() const { return this->bend + this->lead + this->slip + this->lead; } // The bend out of the last bay, the front lane, and the slip road into the lane of the road.
double BayShape::Deep() const { return this->edge + BAYS_EDGE + 2 * this->bend + this->length; }
const BayShape &ShapeOf(bool rails)
{
	static const BayShape wheels{BAY_BEND, BAY_LONG, BAYS_EDGE, 16, 15, 3}, trams{TRAM_BAY_BEND, TRAM_BAY_LONG, TRAM_BAYS_EDGE, 24, 15, 5};
	return rails ? trams : wheels;
}

/* To the other lane: around at the end of the front lane. */
static constexpr double AROUND = 6;          ///< Metres before the end of the yard where it leaves the front lane.
static double AroundBend(double wide, bool rails) { return std::min(ShapeOf(rails).bend, wide / 2 - 0.05); }

/* One bay beside the lane, in the place of the pavement: out of the lane, a straight piece, and back into it. */
constexpr double LAY_ROUND = 15;             ///< Radius of its four bends.
constexpr double LAY_CORNER = 2.6;           ///< So long is half of such a bend at most.
static constexpr double LAY_NOSE = LAY_LEAD + LAY_SLIP + LAY_CORNER + BAY_LONG;

double BaysLong(int count, bool rails) { if (count == 1) return LAY_NOSE + 1 + LAY_CORNER + LAY_SLIP + LAY_LEAD; const BayShape &shape = ShapeOf(rails); return shape.First() + BAY_WIDE * (count - 1) + shape.Last(); }

Slab &AddBays(Layout &layout, uint32_t station, StopKind kind, const Edge &e, double from, int count, int side, double z, bool rails)
{
	const RoadSpec &spec = SpecOf(e.road);
	const double to = from + BaysLong(count, rails), deep = count == 1 ? LAY_WIDE : ShapeOf(rails).Deep();
	const Vec2 a = e.path.At(from), b = e.path.At(to), along = (b - a).Unit(), out = along.Left() * side;
	const double off = spec.half + spec.side + deep / 2, length = (b - a).Length();
	Slab s;
	s.id = layout.next++; s.station = station; s.width = deep; s.z = z; s.bays = uint8_t(count); s.rails = rails;
	const int parts = int(std::ceil((length - 6) / 2));
	for (int i = 0; i <= parts; i++) s.line.push_back(a + along * Lerp(3, length - 3, double(i) / parts) + out * off);
	for (int i = 0; i < count; i++) {
		Berth bay;
		bay.id = layout.next++; bay.station = station; bay.kind = kind; bay.edge = e.id; bay.from = from; bay.to = to; bay.side = int8_t(side);
		bay.yard = s.id; bay.bay = count == 1 ? Berth::LAY : uint8_t(i); bay.rails = rails;
		bay.line = {a, a + along * (length / 2) + out * off};
		layout.berths[bay.id] = bay;
	}
	return layout.slabs[s.id] = s;
}

Way BaySide(const Lanes &lanes, const Berth &b) { return {b.edge, b.side == lanes.Kerb()}; }
double BayEntry(const Lanes &lanes, const Berth &b) { const Way w = BaySide(lanes, b); return lanes.OnEdge(w, w.forward ? b.from : b.to); }
double BayExit(const Lanes &lanes, const Berth &b) { const Way w = BaySide(lanes, b); return lanes.OnEdge(w, w.forward ? b.to : b.from); }

bool BayFar(const Lanes &lanes, const Berth &b)
{
	if (b.Lay()) return false;
	const Street *s = lanes.Of(b.edge);
	const Way w = BaySide(lanes, b);
	const Edge &e = lanes.Get(b.edge);
	return s && (s->plain || (b.rails && !e.one_way && SpecOf(e.road).lanes == 1)) && lanes.LanesOf(w) && lanes.LanesOf({w.edge, !w.forward});
}
/** The yard begins behind the pavement: how far its front lane is from the lane beside it. */
static double FrontLane(const Lanes &lanes, const Lane &lane, bool rails) { const RoadSpec &spec = SpecOf(lanes.Get(lane.edge).road); return spec.half + spec.side - std::abs(lanes.OffsetOf(lane)) + ShapeOf(rails).edge; }
static double Gap(const Lanes &lanes, const Lane &near, const Lane &far) { return std::abs(lanes.OffsetOf(near)) + std::abs(lanes.OffsetOf(far)); }
double BayGate(const Lanes &lanes, const Berth &b, Way way, bool out)
{
	const Way near = BaySide(lanes, b);
	if (way == near) return out ? BayExit(lanes, b) : BayEntry(lanes, b);
	const Lane n(near, 0), f(way, 0);
	const double at = out ? BayExit(lanes, b) - AROUND - AroundBend(FrontLane(lanes, n, b.rails) + Gap(lanes, n, f), b.rails) - 3 : BayEntry(lanes, b) + 2 * ShapeOf(b.rails).bend;
	return lanes.Of(b.edge)->length - at;
}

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

std::vector<Vec3> BayLine(const Lanes &lanes, const Berth &b, double z, BayPart part, bool far)
{
	const Lane lane(BaySide(lanes, b), 0), other(Way{lane.edge, !lane.forward}, 0);
	const Vec3 in = lanes.Point(lane, BayEntry(lanes, b)), out = lanes.Point(lane, BayExit(lanes, b));
	const Vec2 along = (out.XY() - in.XY()).Unit(), away = along.Left() * lanes.Kerb();
	const double length = (out.XY() - in.XY()).Length();
	/* Its lane along the front, the bays, and the lane at the back. */
	const BayShape &shape = ShapeOf(b.rails);
	const double bend = shape.bend, front = FrontLane(lanes, lane, b.rails), nose = front + bend, tail = nose + shape.length, back = tail + bend;
	const double bay = shape.First() + BAY_WIDE * b.bay, slip = length - shape.lead - shape.slip;
	auto at = [&](double u, double d) { return in.XY() + along * u + away * d; };
	if (b.Lay()) {
		const RoadSpec &spec = SpecOf(lanes.Get(b.edge).road);
		const double off = spec.half + LAY_WIDE / 2 - std::abs(lanes.OffsetOf(lane)), stop = length - LAY_LEAD - LAY_SLIP - LAY_CORNER;
		auto place = [&](double u, double d) { return in.XY() + along * u + away * d; };
		const Path way = part == BayPart::In ? Rounded({place(0, 0), place(LAY_LEAD, 0), place(LAY_LEAD + LAY_SLIP, off), place(LAY_NOSE, off)}, {LAY_ROUND, LAY_ROUND})
			: part == BayPart::Out ? Rounded({place(LAY_NOSE - BAY_LONG, off), place(stop, off)}, {})
			: Rounded({place(stop, off), place(stop + LAY_CORNER, off), place(length - LAY_LEAD, 0), place(length, 0)}, {LAY_ROUND, LAY_ROUND});
		std::vector<Vec3> line;
		/* Its ground follows the road. */
		for (Vec2 p : way.Points(std::max(2, int(std::ceil(way.length)) + 1))) line.push_back({p.x, p.y, Lerp(in.z, out.z, std::clamp((p - in.XY()).Dot(along) / length, 0.0, 1.0))});
		return line;
	}
	Path path;
	double from = z, to = z;
	if (far) {
		const Vec3 p = lanes.Point(other, BayGate(lanes, b, other, part != BayPart::In));
		const double u = (p.XY() - in.XY()).Dot(along), d = (p.XY() - in.XY()).Dot(away);
		if (part == BayPart::In) { path = Rounded({at(u, d), at(bend, d), at(bend, back), at(bay, back), at(bay, nose)}, {bend, bend, bend}); from = p.z; }
		else if (part == BayPart::Join) { const double x = length - AROUND, r = AroundBend(front - d, b.rails); path = Rounded({at(slip - shape.lead, front), at(x, front), at(x, d), at(u, d)}, {r, r}); to = p.z; }
	}
	if (path.arcs.empty()) switch (part) {
		case BayPart::In: path = Rounded({at(0, 0), at(bend, 0), at(bend, back), at(bay, back), at(bay, nose)}, {bend, bend, bend}); from = in.z; break;
		case BayPart::Out: path = Rounded({at(bay, tail), at(bay, front), at(slip - shape.lead, front)}, {bend}); break;
		default: path = Rounded({at(slip - shape.lead, front), at(slip, front), at(slip + shape.slip, 0), at(length, 0)}, {shape.slip_bend, shape.slip_bend}); to = out.z; break;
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

BayHall HallOver(const Lanes &lanes, const Layout &layout, const Slab &s)
{
	BayHall h;
	const double deep = ShapeOf(s.rails).length;
	std::vector<std::pair<Vec2, Vec2>> bays; // Nose and tail of each.
	for (auto &[id, b] : layout.berths) if (b.yard == s.id && b.kind != StopKind::Air && b.kind != StopKind::Dock) {
		const std::vector<Vec3> in = BayLine(lanes, b, s.z, BayPart::In);
		const Vec2 nose = in.back().XY(), way = (nose - in[in.size() - 6].XY()).Unit();
		bays.push_back({nose, nose - way * deep}); h.front = way;
	}
	if (bays.empty()) return h;
	const Vec2 first = (bays.front().first + bays.front().second) * 0.5, last = (bays.back().first + bays.back().second) * 0.5, middle = (first + last) * 0.5;
	h.p = {middle.x, middle.y, s.z};
	h.length = BAY_WIDE * double(bays.size()); h.depth = deep; h.height = BAYS_HIGH;
	const Vec2 along = h.front.Left();
	for (size_t i = 0; i <= bays.size(); i++) for (double d : {-0.4, 0.0, 0.4}) h.columns.push_back(middle + along * (BAY_WIDE * double(i) - h.length / 2) + h.front * (d * deep));
	return h;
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
			else { c.joins = true; c.crosses |= s.across > 0; }
			/* Both ways in come together: measured as from the lane beside the yard. */
			if (s.type == Strip::Type::In) { if (front - v.body < s.end - ShapeOf(v.Model().tram).length && front - s.across > ahead_of) c.in = std::min(c.in, front - v.body - s.across); }
			else if (s.bay) { if (front - s.end > ahead_of) c.out = std::max(c.out, s.end - front + v.body); }
		}
	}
	return c;
}

Strip Traffic::BayStrip(const Berth &b, const Layout &layout, BayPart part, Way way) const
{
	Strip s;
	const Lane near(BaySide(*this->lanes, b), 0), used(way, 0);
	const bool far = !(used == near);
	s.type = part == BayPart::In ? Strip::Type::In : Strip::Type::Out;
	(part == BayPart::In ? s.lane : s.to) = used;
	if (far) s.across = Gap(*this->lanes, near, used);
	s.court = b.yard; s.bay = part == BayPart::Join ? 0 : b.id;
	const std::vector<Vec3> line = BayLine(*this->lanes, b, rv::ItemOf(layout.slabs, b.yard).z, part, far);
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
	const Way near = BaySide(*this->lanes, *best), mine = s.lane;
	const double gate = BayEntry(*this->lanes, *best);
	if (!(mine == near)) { if (!this->Borrow(v, Lane(near, 0), gate + 1.5, gate + 2 * ShapeOf(best->rails).bend + 1)) return false; }
	else if (auto l = this->borrowed.find(Lane(near, 0)); l != this->borrowed.end() && std::any_of(l->second.begin(), l->second.end(), [&](auto &x) { return x.first != v.key && x.second.to > gate && x.second.from < gate + ShapeOf(best->rails).bend + 3; })) return false;
	v.goal = best->id;
	s.end = std::max(v.goal_s, place);
	v.way.push_back(this->BayStrip(*best, *layout, BayPart::In, mine));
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
	const BayShape &shape = ShapeOf(v.Model().tram);
	const Berth *bay = nullptr;
	for (const Strip &x : v.way) if (x.bay) if (auto b = layout->berths.find(x.bay); b != layout->berths.end()) bay = &b->second;
	if (!bay) { if (v.speed == 0) this->Tow(v, scene); return; }
	if (s.type == Strip::Type::In) {
		if (rest > 0.02) return;
		v.speed = 0;
		if (v.aim == Aim::Berth) { this->Arrive(v, scene); if (v.state != TrainState::AtStation) v.aim = Aim::None; return; }
		if (v.stopped || (tick + v.id) % 5) return;
		const Way near = BaySide(*this->lanes, *bay);
		Strip out = this->BayStrip(*bay, *layout, BayPart::Out, near);
		/* Those who pass in front of it go first. */
		if (this->CourtOf(s.court, &v, -1e9).out > out.end - shape.length - 2 * shape.bend) return;
		/* Where to? Without an answer it drives out as well, and does not keep the bay from others. */
		if (tick - v.searched < ROAD_SEARCH / 2) return;
		v.searched = tick;
		Found f;
		Unit::Trouble trouble;
		if (!v.to_depot && !this->Decide(v, v.order, scene, trouble)) this->Vex(v, trouble, scene);
		else {
			const std::vector<Goal> goals = this->GoalsOf(v, scene);
			f = this->Find(v, near, BayExit(*this->lanes, *bay), goals);
			if (const Way far{near.edge, !near.forward}; BayFar(*this->lanes, *bay)) {
				Found g = this->Find(v, far, BayGate(*this->lanes, *bay, far, true), goals);
				if (g.found && (!f.found || g.cost + CROSS_COST < f.cost)) { f = g; out.to = Lane(far, 0); }
			}
			this->Vex(v, f.found ? Unit::Trouble::None : Unit::Trouble::NoWay, scene);
		}
		this->Unregister(v);
		v.way.assign(1, out);
		v.head = shape.length;
		v.route.clear(); v.goal = 0;
		if (f.found) { v.aim = f.goal.aim; v.goal = f.goal.id; v.goal_way = f.goal.way; v.goal_s = f.goal.s; v.route = f.route; }
		this->Register(v);
		return;
	}
	/* At the edge of the road: on as soon as there is a gap. */
	if (v.stopped) this->GiveBack(v);
	if (v.stopped || rest > v.speed * v.speed / (2 * ROAD_EASE) + 2) return;
	const Way near = BaySide(*this->lanes, *bay);
	if (!(static_cast<const Way &>(s.to) == near) && (!BayFar(*this->lanes, *bay) || (v.waiting >= 0 && tick - v.waiting > ROAD_PATIENCE))) {
		/* It can't cross the road any more, or finds no gap. Then along the lane beside it, and it looks for another way from there. */
		if (v.Model().tram && BayFar(*this->lanes, *bay) && !this->Find(v, near, BayExit(*this->lanes, *bay), this->GoalsOf(v, scene)).found) { v.waiting = tick; return; } // A tram can't turn around on the way: it goes on waiting.
		s.to = Lane(near, 0);
		v.waiting = -1;
		this->Forget(v);
	}
	const Lane lane = s.to;
	const double join = BayGate(*this->lanes, *bay, lane, true);
	const Strip slip = this->BayStrip(*bay, *layout, BayPart::Join, lane);
	/* Who crosses the road does that alone. */
	const Court others = this->CourtOf(s.court, &v, -1e9);
	if (others.crosses || (slip.across > 0 && others.joins)) { if (v.speed == 0 && v.waiting < 0) v.waiting = tick; return; }
	if (!(v.speed == 0 ? this->LetIn(v, lane, join - slip.end - rest, tick) : this->MayJoin(v, lane, join - slip.end - rest))) return;
	if (slip.across > 0) { const double at = BayExit(*this->lanes, *bay) - AROUND; if (!this->Borrow(v, Lane(near, 0), at - 5, at + 3)) { if (v.speed == 0 && v.waiting < 0) v.waiting = tick; return; } }
	const std::vector<Borrowed> keep = v.borrowed;
	Strip on;
	on.lane = lane; on.from = join; on.end = this->lanes->End(lane);
	this->Unregister(v);
	v.way.push_back(slip);
	v.way.push_back(on);
	v.borrowed = keep;
	this->Register(v);
	v.waiting = -1; v.entered = -1;
}

} // namespace rv
