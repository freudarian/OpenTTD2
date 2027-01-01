// Riverfold: aircraft on the ground: stands, hangars, lanes and runways. In the air: flights.cpp. What the player does: fleets.cpp.
//
// Each airport is cut into blocks. An aircraft takes all blocks of the next piece of its way before its nose comes in, and gives them
// back when its tail is out. Who has waited longest goes first, but whoever already stands on what somebody else waits for may go on:
// otherwise both would wait for ever.
#include "rv/planes.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

using namespace tune;
using Phase = Plane::Phase;
static constexpr double TICK = 0.05;
using Way = FieldPlan::Way;

/* ---------------------------------------------------------------- Lines */

static Vec2 PointOn(const FieldPlan::Link &l, double s)
{
	size_t i = 0;
	while (i + 2 < l.marks.size() && l.marks[i + 1] < s) i++;
	return l.line[i] + (l.line[i + 1] - l.line[i]).Unit() * (s - l.marks[i]); // Goes on straight before and behind it.
}

Vec2 Planes::RouteAt(const Plane &s, const FieldPlan &plan, double off) const
{
	double at = s.on + off;
	int leg = s.leg;
	while (at < 0 && leg > 0) at += plan.links[size_t(s.route[size_t(--leg)])].Length();
	if (at < 0 && s.behind >= 0) return PointOn(plan.links[size_t(s.behind)], plan.links[size_t(s.behind)].Length() + at);
	while (leg + 1 < int(s.route.size()) && at > plan.links[size_t(s.route[size_t(leg)])].Length()) at -= plan.links[size_t(s.route[size_t(leg++)])].Length();
	return PointOn(plan.links[size_t(s.route[size_t(leg)])], at);
}

/** Its nose follows slowly, so that it never jumps from one direction to another. */
void Planes::Turn(Plane &s, Vec2 to, double rate) const
{
	const double off = Atan2(s.dir.Cross(to), s.dir.Dot(to)), most = rate * TICK, turn = std::clamp(off, -most, most);
	s.dir = (s.dir * Cos(turn) + s.dir.Left() * Sin(turn)).Unit();
}

/* ---------------------------------------------------------------- Blocks */

int Planes::RearOf(const FieldPlan &plan, int slot) { return slot > 0 ? plan.row[size_t(slot - 1)] : plan.turn_in; }
std::vector<int> Planes::PushOf(const FieldPlan &plan, int slot)
{
	std::vector<int> out = plan.links[size_t(plan.slots[size_t(slot)])].needs;
	if (int r = RearOf(plan, slot); r >= 0) out.push_back(r);
	return out;
}

std::vector<int> Planes::BlocksOf(const Plane &s, const FieldPlan &plan) const
{
	std::vector<int> out;
	auto add = [&](int link) { for (int b : plan.links[size_t(link)].needs) if (std::find(out.begin(), out.end(), b) == out.end()) out.push_back(b); };
	if (s.state == TrainState::InDepot) return out;
	const bool hangar = s.place >= 0 && s.place < plan.field.hangars;
	switch (s.phase) {
		case Phase::Wreck: if (plan.field.runways) out.push_back(plan.Runway(s.strip)); break;
		case Phase::Parked: if (s.place >= 0) out.push_back(plan.slots[size_t(s.place)]); break;
		case Phase::Pushing: return PushOf(plan, s.from);
		case Phase::Rising:
			if (s.from >= 0) { if (s.from < plan.field.hangars) return PushOf(plan, s.from); out.push_back(plan.slots[size_t(s.from)]); }
			break;
		case Phase::Sinking:
			if (hangar && !s.last_way) break;
			if (hangar) return PushOf(plan, s.place);
			out.push_back(plan.slots[size_t(s.place)]);
			break;
		case Phase::Flying: if (plan.field.runways) out.push_back(plan.Runway(s.strip)); break;
		case Phase::Landing: if (s.last_way) for (int i = 0; i < s.taken; i++) add(s.route[size_t(i)]); break;
		case Phase::Rolling: {
			int first = s.leg;
			double back = s.on - s.Body() / 2;
			while (back < 0 && first > 0) back += plan.links[size_t(s.route[size_t(--first)])].Length();
			if (back < 0 && s.behind >= 0) add(s.behind);
			for (int i = first; i < s.taken; i++) add(s.route[size_t(i)]);
			break;
		}
		default: break;
	}
	return out;
}

std::vector<uint32_t> &Planes::HoldsOf(uint32_t field, const FieldPlan &plan, int block)
{
	auto &all = this->holds[field];
	if (all.size() < size_t(plan.blocks)) all.resize(size_t(plan.blocks));
	return all[size_t(block)];
}

void Planes::Count()
{
	this->holds.clear();
	for (auto &[id, s] : this->planes) {
		if (s.state == TrainState::InDepot) continue;
		const uint32_t field = s.phase == Phase::Flying ? s.over : s.field;
		const Base *b = field ? this->BaseOf(field) : nullptr;
		if (b && b->plan) for (int block : this->BlocksOf(s, *b->plan)) this->HoldsOf(field, *b->plan, block).push_back(id);
	}
}

bool Planes::Free(const Plane &s, const FieldPlan &plan, const std::vector<int> &blocks)
{
	for (int b : blocks) for (uint32_t id : this->HoldsOf(plan.slab, plan, b)) if (id != s.id) return false;
	return true;
}

bool Planes::Crowded(const Plane &s, const FieldPlan &plan, const std::vector<int> &blocks)
{
	int used = 0, more = 0;
	for (int i = 0; i < int(plan.links.size()); i++) {
		if (!plan.links[size_t(i)].ring) continue;
		const std::vector<uint32_t> &who = this->HoldsOf(plan.slab, plan, i);
		if (std::find(who.begin(), who.end(), s.id) != who.end()) return false; // It is in already.
		used += !who.empty();
	}
	for (int b : blocks) more += b < int(plan.links.size()) && plan.links[size_t(b)].ring;
	return more && plan.ring && used + more + std::min(RING_FREE, plan.ring / 4) > plan.ring;
}

std::vector<int> Planes::Wanted(const Plane &s, const FieldPlan &plan)
{
	std::vector<int> out;
	if (s.phase == Phase::Parked) { if (s.place >= 0 || s.from >= 0) out = PushOf(plan, s.from >= 0 ? s.from : s.place); }
	else if (s.phase == Phase::Sinking) out = PushOf(plan, s.place);
	else if (s.phase == Phase::Rolling && s.taken < int(s.route.size())) {
		const FieldPlan::Link &l = plan.links[size_t(s.route[size_t(s.taken)])];
		if (l.way == Way::LineUp && !this->RunwayFree(s, plan.slab)) return out; // It lets others go before it.
		out = l.needs;
	}
	if (this->Crowded(s, plan, out)) out.clear();
	return out;
}

bool Planes::Take(Plane &s, const FieldPlan &plan, const std::vector<int> &blocks, int64_t tick)
{
	if (s.asked < 0) s.asked = tick;
	if (!this->Free(s, plan, blocks) || this->Crowded(s, plan, blocks)) return false;
	/* Who has waited longer goes first, unless that one waits for this one: directly, or behind others who do. */
	struct Claim { const Plane *plane; std::vector<int> want; bool mine = false; };
	std::vector<Claim> claims;
	auto meet = [](const std::vector<int> &a, const std::vector<int> &b) { for (int x : a) if (std::find(b.begin(), b.end(), x) != b.end()) return true; return false; };
	auto older = [](const Plane &a, const Plane &b) { return a.asked < b.asked || (a.asked == b.asked && a.id < b.id); };
	bool before = false;
	for (auto &[id, o] : this->planes) {
		if (id == s.id || o.asked < 0 || (o.state == TrainState::InDepot ? o.depot : o.field) != plan.slab) continue;
		claims.push_back({&o, this->Wanted(o, plan)});
		before |= older(o, s) && meet(claims.back().want, blocks);
	}
	if (before) {
		for (bool more = true; more;) {
			more = false;
			for (Claim &c : claims) {
				if (c.mine) continue;
				for (int b : c.want) for (uint32_t id : this->HoldsOf(plan.slab, plan, b)) { c.mine |= id == s.id; for (const Claim &o : claims) c.mine |= o.mine && o.plane->id == id; }
				for (const Claim &o : claims) if (!c.mine && o.mine && older(*o.plane, *c.plane) && meet(o.want, c.want)) c.mine = true;
				more |= c.mine;
			}
		}
		for (const Claim &c : claims) if (!c.mine && older(*c.plane, s) && meet(c.want, blocks)) return false;
	}
	for (int b : blocks) { std::vector<uint32_t> &who = this->HoldsOf(plan.slab, plan, b); if (std::find(who.begin(), who.end(), s.id) == who.end()) who.push_back(s.id); }
	s.asked = -1;
	return true;
}

bool Planes::SlotFree(const Plane &s, uint32_t field, int place) const
{
	for (auto &[id, o] : this->planes) if (id != s.id && o.field == field && o.state != TrainState::InDepot && o.phase != Phase::Flying && (o.place == place || o.from == place)) return false;
	return true;
}

int Planes::PlaceFor(const Plane &s, const Base &b, bool hangar) const
{
	if (!b.plan) return !hangar && this->SlotFree(s, b.slab, 0) ? 0 : -1;
	const int hangars = b.plan->field.hangars;
	if (hangar) for (auto &[id, o] : this->planes) if (o.state == TrainState::InDepot && o.depot == b.slab && o.asked >= 0 && o.place < 0) return -1; // A helicopter inside waits for a door.
	if (hangar) { for (int h = hangars - 1; h >= 0; h--) if (this->SlotFree(s, b.slab, h)) return h; return -1; }
	const Order *o = this->OrderOf(s);
	for (int n = 0; n < int(b.berths.size()); n++) {
		if (!b.berths[size_t(n)] || (o && o->kind == OrderKind::Station && o->berth && o->berth != b.berths[size_t(n)] && std::find(b.berths.begin(), b.berths.end(), o->berth) != b.berths.end())) continue;
		if (this->SlotFree(s, b.slab, hangars + n)) return hangars + n;
	}
	return -1;
}

/** How many are on their way from a stand to the runway. */
int Planes::Queue(uint32_t field) const
{
	int n = 0;
	for (auto &[id, o] : this->planes) n += o.field == field && o.place < 0 && !o.Model().Rises() && (o.phase == Phase::Rolling || o.phase == Phase::Pushing);
	return n;
}

/** Seconds until the runway is free for a start, when all who use it go away from its beginning. Below 0: somebody is, or comes, at the beginning. */
double Planes::GoesAway(const Plane &s, const FieldPlan &plan)
{
	double most = 0;
	for (uint32_t id : this->HoldsOf(plan.slab, plan, plan.Runway(0))) {
		if (id == s.id) continue;
		const Plane &o = rv::ItemOf(this->planes, id);
		if (o.phase == Phase::Flying) continue;
		if (o.phase != Phase::Rolling || o.leg >= int(o.route.size())) return -1;
		const FieldPlan::Link &l = plan.links[size_t(o.route[size_t(o.leg)])];
		if ((l.way != Way::TakeOff && l.way != Way::Run) || o.on < o.Body() + s.Body() + BEHIND_START) return -1;
		most = std::max(most, l.way == Way::Run ? (l.Length() - o.on) / ROLL_LONG + 8 : StartTime(o, plan) / 2);
	}
	return most;
}

/** Whether everybody on the first runway starts and has passed this place already. */
bool Planes::AllPast(const Plane &s, const FieldPlan &plan, Vec2 place)
{
	bool some = false;
	for (uint32_t id : this->HoldsOf(plan.slab, plan, plan.Runway(0))) {
		if (id == s.id) continue;
		const Plane &o = rv::ItemOf(this->planes, id);
		const bool starts = o.phase == Phase::Flying || (o.phase == Phase::Rolling && o.leg < int(o.route.size()) && plan.links[size_t(o.route[size_t(o.leg)])].way == Way::TakeOff);
		if (!starts || (o.p - place).Dot(plan.along) < (o.Body() + s.Span()) / 2 + BEHIND_START) return false;
		some = true;
	}
	return some;
}

bool Planes::RunwayFree(const Plane &s, uint32_t field)
{
	const Base *b = this->BaseOf(field);
	const double away = this->GoesAway(s, *b->plan);
	if (away < 0) return false;
	const double need = StartTime(s, *b->plan) + away;
	/* Those who wait to cross it after landing go first, or the landings behind them would have to stop. */
	for (auto &[id, o] : this->planes) if (o.asked >= 0 && o.field == field && o.phase == Phase::Rolling && o.taken < int(o.route.size()) && b->plan->links[size_t(o.route[size_t(o.taken)])].way == Way::Cross && this->HoldsOf(field, *b->plan, o.route[size_t(o.taken) + 1]).empty()) return false;
	for (auto &[id, o] : this->planes) if (o.phase == Phase::Landing && o.field == field && o.strip == 0 && !o.Model().Rises() && this->TimeLeft(o, o.way, o.along) - 8 < need) return false;
	return true;
}

/* ---------------------------------------------------------------- Moving */

/** Not up into a helicopter that comes down beside it, or that goes up too. */
bool Planes::MayRise(const Plane &s, const Base &b) const
{
	for (auto &[id, o] : this->planes) {
		if (id == s.id || o.state == TrainState::InDepot || !o.Model().Rises()) continue;
		if (o.phase == Phase::Landing && o.field == b.slab && o.way.length - o.along < 1100) return false;
		if ((o.phase == Phase::Rising || o.phase == Phase::Flying) && o.z < b.z + 3 * HOVER && (o.p - b.middle).Length() < 700) return false;
	}
	return true;
}

void Planes::Leave(Plane &s, Scene &scene)
{
	const Base *b = this->BaseOf(s.field ? s.field : s.depot);
	const int64_t tick = scene.economy.clock.tick;
	const bool inside = s.state == TrainState::InDepot;
	if (!b) { if (!inside) { s.phase = Phase::Flying; s.field = 0; s.place = -1; s.level = s.z + 200; this->HeadFor(s, scene); } return; }
	/* Where to? Not in every tick when there is nowhere to go. */
	if (s.asked < 0) {
		if (tick - s.searched < 20) return;
		s.searched = tick;
		Unit::Trouble trouble = Unit::Trouble::None;
		const uint32_t goal = this->GoalOf(s, scene, true, trouble);
		this->Vex(s, trouble, scene);
		if (!goal) return;
		if (inside && !this->MayGo(s, scene)) return;
		s.goal = goal == b->slab && this->PointOf(s) ? 0 : goal; // A round trip begins on the runway, not on the lanes.
	}
	const bool rises = s.Model().Rises(), here = s.goal == b->slab && !rises;
	if (rises && !this->MayRise(s, *b)) return;
	if (!b->plan) { s.phase = Phase::Rising; s.from = s.place; s.place = -1; s.asked = -1; return; }
	const FieldPlan &plan = *b->plan;
	int slot = inside ? -1 : s.from >= 0 ? s.from : s.place;
	if (inside) {
		for (int h = plan.field.hangars - 1; h >= 0 && slot < 0; h--) if (this->SlotFree(s, b->slab, h)) slot = h;
		/* Somebody comes in through the last door. Until that one stands right before it this one can still go out, and who has asked first goes first. A helicopter could rise into one that hovers there. So it waits, and nobody new gets a door before it (PlaceFor). */
		if (slot < 0 && rises) { if (s.asked < 0) s.asked = tick; s.field = 0; s.place = -1; return; }
		if (slot < 0) for (slot = plan.field.hangars - 1; slot > 0 && !this->Free(s, plan, PushOf(plan, slot));) slot--;
	}
	if (rises && !inside && slot >= plan.field.hangars) { s.phase = Phase::Rising; s.from = slot; s.place = -1; s.asked = -1; return; }
	/* Not into a long row before the runway: those who landed would have to stand behind it, while the stands that are kept for them are empty. */
	if (!here && !rises && this->Queue(b->slab) >= START_ROW + plan.field.runways) { s.asked = -1; if (inside) { s.field = 0; s.place = -1; } return; }
	int next = -1;
	if (here) { next = this->PlaceFor(s, *b, this->ToHangar(s)); if (next < 0 || next == slot || plan.Between(slot, next).empty()) { s.asked = -1; if (next == slot && !inside) { s.phase = Phase::Parked; this->Arrive(s, scene); } return; } }
	if (inside) { s.field = b->slab; s.place = slot; s.phase = Phase::Parked; }
	if (!this->Take(s, plan, PushOf(plan, slot), tick)) return;
	const FieldPlan::Link &l = plan.links[size_t(plan.slots[size_t(slot)])];
	if (inside) { s.p = l.line.back(); s.z = plan.z; s.dir = (l.line.back() - l.line[l.line.size() - 2]).Unit(); s.left = tick; }
	s.state = TrainState::Driving; s.phase = Phase::Pushing;
	s.from = slot; s.place = next; s.behind = -1;
	s.route = {plan.slots[size_t(slot)]}; s.leg = 0; s.taken = 1; s.on = l.Length(); s.speed = 0; s.timer = 0;
}

void Planes::Push(Plane &s, Scene &scene)
{
	const Base *b = this->BaseOf(s.field);
	const FieldPlan &plan = *b->plan;
	if (s.on > 0) {
		s.speed = std::min({s.speed + 1.2 * TICK, ROLL_PUSH, std::sqrt(2 * 1.2 * s.on) + 0.05});
		s.on = std::max(0.0, s.on - s.speed * TICK);
		s.travelled -= s.speed * TICK;
		s.p = PointOn(plan.links[size_t(s.route[0])], s.on);
		const double half = s.Body() * 0.35;
		this->Turn(s, (this->RouteAt(s, plan, half) - this->RouteAt(s, plan, -half)).Unit(), 0.5);
		if (s.on <= 0) { s.speed = 0; s.timer = 30; }
		return;
	}
	if (--s.timer > 0) return;
	const int slot = s.from;
	if (s.Model().Rises()) { if (this->MayRise(s, *b)) s.phase = Phase::Rising; return; }
	s.route = s.goal == s.field && s.place >= 0 ? plan.Between(slot, s.place) : plan.ToRunway(slot);
	if (s.goal != s.field) s.place = -1;
	s.behind = RearOf(plan, slot);
	s.from = -1; s.leg = 0; s.on = 0; s.taken = 1; s.phase = Phase::Rolling; s.asked = -1;
	this->Roll(s, scene);
}

static double LimitOf(Way w)
{
	switch (w) {
		case Way::Row: return ROLL_ROW;
		case Way::Slot: case Way::Turn: case Way::Join: case Way::Inbound: case Way::LineUp: return ROLL_BEND;
		case Way::Clear: case Way::Wait: case Way::Hold: case Way::Cross: return ROLL_ROW;
		case Way::Run: case Way::TakeOff: return 1000;
		default: return ROLL_FAST;
	}
}

void Planes::Roll(Plane &s, Scene &scene)
{
	const Base *b = this->BaseOf(s.field);
	const FieldPlan &plan = *b->plan;
	const int64_t tick = scene.economy.clock.tick;
	auto link = [&](int i) -> const FieldPlan::Link & { return plan.links[size_t(s.route[size_t(i)])]; };
	if (s.z != plan.z) s.z = std::max(plan.z, s.z - 3 * TICK); // The last bit after a steep landing.
	double end = -s.on; // Metres until the end of what it has.
	for (int i = s.leg; i < s.taken; i++) end += link(i).Length();
	const int all = int(s.route.size());
	auto stop = [&] { return s.taken == all && link(all - 1).way == Way::Slot ? end : end - s.Body() / 2 - 1; };
	const Way now = link(s.leg).way;
	const double braking = now == Way::Run ? LAND_BRAKE : ROLL_BRAKE;
	if (now != Way::TakeOff) for (int k = 0; k < 3 && s.taken < all && stop() < s.speed * s.speed / (2 * ROLL_BRAKE) + ROLL_LOOK; k++) {
		const FieldPlan::Link &n = link(s.taken);
		if (n.way == Way::LineUp && !this->RunwayFree(s, s.field)) { if (s.asked < 0) s.asked = tick; break; }
		if (n.way == Way::LineUp || n.way == Way::TakeOff) {
			/* It stands ready while the one before it still rolls away, and goes when that one is in the air or off the runway. */
			std::vector<int> own;
			for (int x : n.needs) if (x != plan.Runway(0)) own.push_back(x);
			if (n.way == Way::TakeOff) for (uint32_t id : this->HoldsOf(s.field, plan, plan.Runway(0))) if (id != s.id && rv::ItemOf(this->planes, id).phase != Phase::Flying) own.clear();
			if (own.empty() || !this->Take(s, plan, own, tick)) break;
			if (std::vector<uint32_t> &who = this->HoldsOf(s.field, plan, plan.Runway(0)); std::find(who.begin(), who.end(), s.id) == who.end()) who.push_back(s.id);
		} else if (n.way == Way::Cross && this->AllPast(s, plan, n.line.front())) {
			/* Behind the tail of one that starts. */
			std::vector<int> own;
			for (int x : n.needs) if (x != plan.Runway(0)) own.push_back(x);
			if (!this->Take(s, plan, own, tick)) break;
			if (std::vector<uint32_t> &who = this->HoldsOf(s.field, plan, plan.Runway(0)); std::find(who.begin(), who.end(), s.id) == who.end()) who.push_back(s.id);
		} else if (!this->Take(s, plan, n.needs, tick)) break;
		end += n.Length(); s.taken++;
	}
	if (now == Way::TakeOff) {
		/* It leaves the ground after a part of the runway that it needs, or at the end when the runway is too short. */
		const double lift = Slow(s) * 1.05, whole = link(s.leg).Length(), far = std::min(LIFT_PART * s.Model().runway, whole - 40);
		s.speed += std::max(1.0, (lift * lift - 25) / (2 * far)) * TICK;
		if (s.speed >= lift || s.on > whole - 20) { this->LiftOff(s, *b, scene); return; }
	} else {
		double most = LimitOf(now), ahead = link(s.leg).Length() - s.on;
		for (int i = s.leg + 1; i < s.taken && ahead < 900; i++) { const double l = LimitOf(link(i).way); most = std::min(most, std::sqrt(l * l + 2 * braking * std::max(0.0, ahead))); ahead += link(i).Length(); }
		most = std::min(most, std::sqrt(2 * braking * std::max(0.0, stop())));
		if (now == Way::Run) {
			const double rest = std::max(1.0, link(s.leg).Length() - s.on), needed = (s.speed * s.speed - ROLL_ROW * ROLL_ROW) / (2 * rest);
			s.speed = std::min(s.speed > ROLL_LONG || needed > LAND_BRAKE ? s.speed - std::max(LAND_BRAKE, needed) * TICK : s.speed, std::max(most, ROLL_ROW));
		} else s.speed = s.speed > most ? std::max(most, s.speed - 2 * ROLL_BRAKE * TICK) : std::min(most, s.speed + ROLL_START * TICK);
	}
	double step = s.speed * TICK;
	if (now != Way::TakeOff) step = std::min(step, std::max(0.0, stop()));
	s.on += step; s.travelled += step;
	while (s.leg + 1 < s.taken && s.on > link(s.leg).Length()) { s.on -= link(s.leg).Length(); s.leg++; }
	if (s.behind >= 0 && (s.leg > 0 || s.on > s.Body() / 2)) s.behind = -1;
	s.p = PointOn(link(s.leg), s.on);
	const double half = s.Body() * 0.35;
	this->Turn(s, (this->RouteAt(s, plan, half) - this->RouteAt(s, plan, -half)).Unit(), 0.5);
	if (s.leg + 1 == all && link(s.leg).way == Way::Slot && link(s.leg).Length() - s.on < 0.02) {
		s.on = link(s.leg).Length(); s.speed = 0; s.phase = Phase::Parked; s.asked = -1; s.behind = -1; s.route.clear(); s.leg = s.taken = 0;
		this->Arrive(s, scene);
	}
}

/* ---------------------------------------------------------------- At a stand and inside */

void Planes::Arrive(Plane &s, Scene &scene)
{
	const Base *b = this->BaseOf(s.field);
	s.queued = -1; s.goal = 0; s.from = -1; s.speed = 0; s.asked = -1; s.searched = -100000;
	const int hangars = b->plan ? b->plan->field.hangars : 0;
	if (s.place < hangars && b->plan) { this->Inside(s, scene); return; }
	const Order *o = this->OrderOf(s);
	const uint32_t berth = rv::ItemOf(b->berths, size_t(s.place - hangars));
	if (!o || o->kind != OrderKind::Station || o->target != b->station || s.to_depot || !scene.stations.Plan()->berths.contains(berth)) return; // Something has changed: it leaves again.
	Caller &c = s.caller;
	c.vehicle = s.id; c.company = s.company; c.fleet = Fleet::Aircraft; c.line = s.list;
	c.stop = this->StopOf(rv::ItemOf(this->lists, s.list), s.order);
	c.kmh = std::min(s.kmh, 1200); c.ware = this->FirstWare() + s.model;
	c.age = (scene.economy.clock.day - s.built) / 365;
	c.load = o->load; c.unload = o->unload; c.refit = o->refit; c.any = o->any ? this->MayBring(s, s.order, scene) : 0;
	const int32_t length = s.Model().length;
	for (Hold &h : s.holds) { h.from = 0; h.to = length; h.speed = s.Model().speed; }
	scene.stations.Begin(c, berth, length, s.holds, scene.economy);
	s.state = TrainState::AtStation;
	s.timer = 0;
	s.visited = b->station;
	this->CameTo(s, scene);
}

int ServeTicks(const PlaneModel &m) { return SERVE_LEAST + (SERVE_MOST - SERVE_LEAST) * std::min(m.length, SERVE_LENGTH) / SERVE_LENGTH; }

double Planes::Served(const Plane &s, int64_t tick) const
{
	if (s.state != TrainState::AtStation || s.phase != Phase::Parked) return 0;
	const double whole = ServeTicks(s.Model());
	return s.timer > 0 ? s.timer / whole : std::clamp(double(tick - s.caller.since) / whole, 0.0, 1.0);
}

void Planes::AtStand(Plane &s, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	/* The stairs and trucks go away, and then it leaves. When the player stops it in that time they come back. */
	const bool going = s.timer > 0;
	this->NoLonger(s);
	const bool ready = going || scene.stations.Handle(s.caller, s.holds, scene.economy);
	if (s.caller.phase == Caller::Phase::Changing) {
		const Cargo before = s.kind;
		if (this->Emptied(s)) { Answer a; if (!this->ChangeFor(s, NextCargo(s, s.kind, scene), scene, a, true)) s.caller.why = a.message; }
		for (Hold &h : s.holds) { h.from = 0; h.to = s.Model().length; }
		scene.stations.Changed(s.caller, s.holds, s.kind != before);
	}
	/* On the deck of an oil rig there is room for one, and it is for everybody. */
	bool sent = false;
	if (tick - s.caller.since >= PUBLIC_STAY && (tick + s.id * 3) % 20 == 0) if (const Base *b = this->BaseOf(s.field); b && !b->plan) for (auto &[id, o] : this->planes) sent |= o.company != s.company && o.goal == s.field && o.queued >= 0;
	if (sent && s.stopped) { s.stopped = false; this->Tell(s, NewsKind::TrainOrders, 1, s.name + " had to leave the oil rig, because others were waiting.", scene); }
	if (going && s.stopped) { if (++s.timer > ServeTicks(s.Model())) s.timer = 0; return; }
	if (!sent && !going && (!ready || s.stopped || !this->MayGo(s, scene))) return;
	if (!going) {
		if (tick - s.caller.since < ServeTicks(s.Model()) + SERVE_STAY) return;
		s.timer = ServeTicks(s.Model());
	}
	if (--s.timer > 0) return;
	const int64_t earned = s.caller.earned;
	scene.stations.Leave(s.caller, s.holds, scene.economy);
	s.earned += earned;
	s.state = TrainState::Driving; s.phase = Phase::Parked; s.asked = -1; s.searched = -100000;
	s.left = tick;
	this->NextOrder(s);
	if (this->Due(s, scene.economy) && !s.to_depot && !this->PlansDepot(s)) {
		double far = 1e18;
		s.to_depot = this->HangarFor(s, &far) != 0 && far < AIR_DETOUR;
		s.stay = false;
	}
}

void Planes::Inside(Plane &s, Scene &scene)
{
	s.depot = s.field;
	s.state = TrainState::InDepot;
	s.field = 0; s.place = -1; s.limp = 0;
	s.timer = DEPOT_TICKS;
	Cargo refit = NOTHING;
	const bool stay = this->CameInside(s, refit);
	this->Replace(s, scene);
	if (refit != NOTHING) { Answer a; this->ChangeFor(s, refit, scene, a); }
	this->Serviced(s, stay, scene);
}

/* ---------------------------------------------------------------- Each tick */

void Planes::Survey(const LayoutPtr &layout)
{
	this->bases.clear();
	std::map<uint32_t, std::vector<const Berth *>> at;
	for (auto &[id, b] : layout->berths) if (b.kind == StopKind::Air) at[b.yard].push_back(&b);
	for (auto &[id, slab] : layout->slabs) {
		if (!slab.field.size && !slab.rig && !slab.roof) continue;
		Base b;
		b.slab = id; b.station = slab.station; b.company = rv::ItemOf(layout->owners, slab.station); b.z = slab.z;
		if (auto g = this->friends.find(b.company); g != this->friends.end()) b.guests = g->second;
		b.middle = (slab.line.front() + slab.line.back()) * 0.5;
		if (slab.field.size) {
			b.plan = PlanOf(slab);
			if (!b.plan) continue;
			/* Aircraft on the side of the runway, helicopters on the side of the terminal: so neither crosses the way of the other. */
			b.stack = b.plan->At(0, -b.plan->height - PILE_ASIDE - 800);
			b.pile = b.plan->At(slab.field.runways ? slab.field.length / 2.0 : 0, b.plan->wall + PILE_ASIDE + 200);
		} else {
			if (!at.contains(id)) continue;
			b.stack = b.middle + (slab.line.back() - slab.line.front()).Unit().Left() * (PILE_ASIDE + 200);
			b.pile = b.stack;
		}
		b.stands.resize(slab.field.size ? slab.field.stands : 1); b.berths.resize(b.stands.size());
		if (auto a = at.find(id); a != at.end()) for (const Berth *k : a->second) if (k->bay < b.berths.size()) {
			b.berths[k->bay] = k->id; b.stands[k->bay] = StandOf(*k);
			if (!b.plan) b.z = slab.z + (slab.rig ? RIG_PAD : 0);
		}
		this->bases[id] = std::move(b);
	}
}

void Planes::Knows(LayoutPtr now, bool waits) { this->seen = waits ? std::make_shared<const Layout>() : std::move(now); }

void Planes::Watch(Scene &scene)
{
	const bool loaded = !this->seen;
	const std::map<uint32_t, Base> old = std::move(this->bases);
	this->seen = scene.stations.Plan();
	this->friends = scene.stations.guests;
	this->Survey(this->seen);
	if (loaded) return;
	auto same = [&](uint32_t id) {
		const Base *b = this->BaseOf(id);
		auto o = old.find(id);
		return b && o != old.end() && (b->plan ? o->second.plan && b->plan->field == o->second.plan->field && (b->plan->start - o->second.plan->start).Length() < 0.01 : !o->second.plan);
	};
	std::erase_if(this->closed, [&](auto &x) { return !this->BaseOf(x.first); });
	std::erase_if(this->busy, [&](auto &x) { return !this->BaseOf(x.first); });
	for (auto &[id, s] : this->planes) {
		if (s.over && !same(s.over)) s.over = 0;
		if (s.goal && !this->BaseOf(s.goal)) { s.goal = 0; s.searched = -100000; }
		/* In a hangar that grew nothing changes: it looks again when it leaves. A game that was saved in between knows only the new hangar. */
		if (s.state == TrainState::InDepot) { if (this->BaseOf(s.depot)) continue; s.asked = -1; s.place = s.from = -1; s.field = 0; if (uint32_t h = this->HangarFor(s)) s.depot = h; continue; }
		if (!s.field || same(s.field) || s.phase == Phase::Wreck) continue;
		/* The world asks Danger() before, so this happens only when an airport disappears for another reason. It goes up into the air. */
		if (s.state == TrainState::AtStation) { scene.stations.Leave(s.caller, s.holds, scene.economy); s.state = TrainState::Driving; }
		s.field = 0; s.place = s.from = -1; s.route.clear(); s.leg = s.taken = 0; s.behind = -1; s.asked = -1; s.last_way = false; s.over = 0;
		s.phase = Phase::Flying; s.level = s.z + 200; s.goal = 0; s.way = {}; s.searched = -100000;
	}
	this->SyncAll(scene);
}

void Planes::Step(Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	if (int32_t y = DateOf(scene.economy.clock.day).year; y != this->year) { if (this->year) this->YearEnds(scene); this->year = y; }
	this->Makers(this->model_year, false, this->random, scene);
	this->Pace(scene);
	for (auto &[id, s] : this->planes) if ((tick + id * 7) % DAY_TICKS == 0) this->Day(s, scene);
	/* Wrecks. */
	std::vector<uint32_t> cleared;
	for (auto &[id, s] : this->planes) if (s.phase == Phase::Wreck && --s.timer <= 0) cleared.push_back(id);
	for (uint32_t id : cleared) { std::erase_if(this->wrecks, [&](const AirWreck &w) { return w.plane == id; }); this->Remove(id, scene); }
	if (this->planes.empty()) return;

	this->aloft.clear();
	for (auto &[id, s] : this->planes) if (s.Aloft() && s.state != TrainState::InDepot) this->aloft.push_back(&s);
	this->Count();
	if (tick % 5 == 0) this->Grant(scene);
	if (tick % 10 == 0) { this->StepDown(scene); this->Avoid(tick); }
	for (auto &[id, s] : this->planes) {
		if (s.state == TrainState::InDepot) { if (s.timer > 0) s.timer--; else if (!s.stopped) this->Leave(s, scene); else s.asked = -1; continue; }
		if (s.limp > 0) s.limp--;
		switch (s.phase) {
			case Phase::Parked: if (s.state == TrainState::AtStation) this->AtStand(s, scene); else if (!s.stopped) this->Leave(s, scene); else s.asked = -1; break;
			case Phase::Pushing: this->Push(s, scene); break;
			case Phase::Rolling: this->Roll(s, scene); break;
			case Phase::Rising: this->Rise(s, scene); break;
			case Phase::Sinking: this->Sink(s, scene); break;
			case Phase::Flying: case Phase::Circling: case Phase::Landing: this->Fly(s, scene); break;
			default: break;
		}
	}
	/* How busy each runway is. */
	for (auto &[id, b] : this->bases) if (b.plan && b.plan->field.runways) {
		int used = 0;
		for (int r = 0; r < b.plan->field.runways; r++) used += !this->HoldsOf(id, *b.plan, b.plan->Runway(r)).empty();
		int32_t &x = this->busy[id];
		x += (used * 1000000 / b.plan->field.runways - x) / 1200;
	}
}

std::string Planes::Danger(const Layout &next) const
{
	for (auto &[id, b] : this->bases) {
		auto n = next.slabs.find(id);
		const bool there = n != next.slabs.end(), same = there && (!b.plan || n->second.field == b.plan->field);
		if (same) continue;
		for (auto &[k, s] : this->planes) {
			if (!there && s.state == TrainState::InDepot && s.depot == id) return "There are aircraft in the hangar here. Sell them or send them away first.";
			if (s.state != TrainState::InDepot && ((s.field == id && (!s.Aloft() || s.last_way || s.phase >= Phase::Landing)) || s.over == id)) return s.name + " uses this airport now. Close it for landings, and try again when nobody is on the ground.";
		}
	}
	return "";
}

} // namespace rv
