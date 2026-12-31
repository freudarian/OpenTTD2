// Riverfold: aircraft in the air: curves, heights, circles beside a busy airport, and landings.
//
// On its way an aircraft follows a line of straight parts and circles, and keeps a height that depends on the distance and on its
// direction. When no stand or no gap on the runway is free, it circles beside the airport. All circles have the same middle and each
// has its own height. The lowest one lands first, then the others step down.
#include "rv/planes.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

using namespace tune;
using Phase = Plane::Phase;
static constexpr double TICK = 0.05;

constexpr double GRAVITY = 9.81;

/* ---------------------------------------------------------------- Speeds */

double Planes::Quick(const Plane &s) const
{
	int32_t kmh = s.kmh;
	if (const Order *o = this->OrderOf(s); o && o->most_kmh > 0 && !s.to_depot) kmh = std::min(kmh, std::max(o->most_kmh, 60));
	return std::max(kmh / 3.6 * (s.limp > 0 ? LIMP : 1), s.Model().Rises() ? 15 : Slow(s) * 1.1);
}
/** Light ones land at 105 km/h, the heaviest at 230. */
double Planes::Slow(const Plane &s) { return s.Model().Rises() ? 18 : 23 + s.Model().runway * 0.025; }
/** The straight line before the runway: 15 seconds. The way of a real airliner would be longer than many a flight of a small aircraft here. */
double Planes::FinalOf(const Plane &s) { return std::clamp(Slow(s) * 15, 400.0, FINAL); }
double Planes::Bend(const Plane &s) { return std::max(AIR_BEND, Slow(s) * Slow(s) * 1.4 / (AIR_LEAN * GRAVITY)); }
/** As it will fly: fast where it is straight, slowly in bends and at the end. */
double Planes::TimeLeft(const Plane &s, const Path &way, double along) const
{
	const double slow = Slow(s), quick = std::max(this->Quick(s) * 0.85, slow * 1.15), last = way.length - (s.Model().Rises() ? 150 : FinalOf(s));
	double time = 0, at = 0;
	for (const Arc &a : way.arcs) {
		const double from = std::max(at, along), to = at + a.length;
		at = to;
		if (to <= from) continue;
		const double fast = std::max(0.0, std::min(to, last) - from);
		time += fast / (a.curve != 0 ? slow * 1.15 : quick) + (to - from - fast) / slow;
	}
	return time;
}
double Planes::RunFor(const Plane &s) { const double v = Slow(s); return TOUCH_DOWN + (v * v - 81) / (2 * LAND_BRAKE) + 20; }
double Planes::StartTime(const Plane &s, const FieldPlan &plan)
{
	const double v = Slow(s), far = std::min(LIFT_PART * s.Model().runway, plan.field.length - 90.0);
	return 14 + 2 * far / v; // Until it is in the air: then the next one may come behind it.
}

/* ---------------------------------------------------------------- Where to */

bool Planes::Suits(const Plane &s, const Base &b) const
{
	if (b.company && b.company != s.company && !std::binary_search(b.guests.begin(), b.guests.end(), s.company)) return false;
	if (!b.plan) return s.Model().Rises();
	return Fits(b.plan->spec, s.Span(), s.Body()) && (s.Model().Rises() || b.plan->field.runways > 0);
}

uint32_t Planes::HangarFor(const Plane &s, double *far) const
{
	uint32_t best = 0;
	double least = 1e18;
	const Vec2 p = this->PlaceOf(s).XY();
	for (auto &[id, b] : this->bases) if (b.plan && b.plan->field.hangars && !this->closed.contains(id) && this->Suits(s, b)) if (double d = (b.middle - p).Length(); d < least) { least = d; best = id; }
	if (far) *far = least;
	return best;
}

const AirPoint *Planes::PointOf(const Plane &s) const
{
	const Order *o = s.to_depot ? nullptr : this->OrderOf(s);
	if (!o || o->kind != OrderKind::Waypoint) return nullptr;
	auto p = this->points.find(o->target);
	return p == this->points.end() ? nullptr : &p->second;
}

bool Planes::ToHangar(const Plane &s) const
{
	const Order *o = this->OrderOf(s);
	return s.to_depot || (o && (o->kind == OrderKind::Depot || o->kind == OrderKind::NearestDepot));
}

uint32_t Planes::GoalOf(Plane &s, const Scene &scene, bool ground, Unit::Trouble &trouble)
{
	trouble = Unit::Trouble::None;
	if (s.to_depot) { if (uint32_t h = this->HangarFor(s)) return h; s.to_depot = s.stay = false; }
	Vec2 here = this->PlaceOf(s).XY();
	const Vec2 start = here;
	const int32_t before = s.order;
	/* Points come before the airport behind them, and the way over them counts for its range. */
	int32_t at = s.order, first = -1;
	double way = 0;
	auto l = this->lists.find(s.list);
	const int count = l == this->lists.end() ? 0 : int(l->second.orders.size());
	for (int k = 0; k < std::max(1, count); k++) {
		if (!this->Decide(s, at, scene, trouble)) { s.order = count ? before : 0; return 0; }
		trouble = Unit::Trouble::None;
		const Order &o = l->second.orders[size_t(at)];
		if (o.kind == OrderKind::Waypoint) {
			if (auto p = this->points.find(o.target); p != this->points.end()) { way += (p->second.At() - here).Length(); here = p->second.At(); if (first < 0) first = at; }
			at = (at + 1) % count;
			continue;
		}
		uint32_t best = 0;
		double least = 1e18;
		if (o.kind == OrderKind::NearestDepot) best = this->HangarFor(s);
		else for (auto &[id, b] : this->bases) {
			if (o.kind == OrderKind::Station ? b.station != o.target : id != o.target || !b.plan || !b.plan->field.hangars) continue;
			if (this->closed.contains(id) || !this->Suits(s, b)) continue;
			double d = way + (b.middle - here).Length();
			if (ground && scene.economy.settings[Setting::AirRange] && d > s.Model().range * 1.05) continue;
			/* A station can have several airports. It takes the one where fewer others go. */
			for (auto &[n, x] : this->planes) if (n != s.id && x.goal == id) d += 1500;
			if (d < least) { least = d; best = id; }
		}
		if (best) { s.order = first >= 0 ? first : at; return best; }
		at = (at + 1) % count; // Closed or gone: the next one, and if there is none, it waits.
		first = -1; way = 0; here = start;
	}
	s.order = before;
	trouble = Unit::Trouble::NoWay;
	return 0;
}

/* ---------------------------------------------------------------- Lines in the air */

/** The shortest way that starts and ends in the given directions, with circles of one size and a straight line between them. */
Path Planes::Curve(const Plane &s, Vec2 to, Vec2 dir, const Base *) const
{
	const double r = Bend(s);
	const Vec2 a = s.p, da = s.dir;
	Path best;
	double least = 1e18;
	auto angle = [](Vec2 from, Vec2 to, double side) { double t = Atan2(from.Cross(to), from.Dot(to)) * side; return t < -1e-9 ? t + 2 * PI : std::max(t, 0.0); };
	for (double sa : {1.0, -1.0}) for (double sb : {1.0, -1.0}) {
		const Vec2 ca = a + da.Left() * (sa * r), cb = to + dir.Left() * (sb * r), way = cb - ca;
		const double far = way.Length();
		Vec2 u;       // Direction of the straight part.
		double straight;
		if (sa == sb) { if (far < 1e-6) continue; u = way.Unit(); straight = far; }
		else {
			if (far < 2 * r + 1e-6) continue;
			straight = std::sqrt(far * far - 4 * r * r);
			const Vec2 w = way.Unit();
			u = (w * (straight / far) + w.Left() * (sa * 2 * r / far)).Unit();
		}
		const double ta = angle(da, u, sa), tb = angle(u, dir, sb), whole = (ta + tb) * r + straight;
		if (whole >= least) continue;
		least = whole;
		best = {};
		auto add = [&](Vec2 p, Vec2 d, double curve, double length) { if (length > 0.01) { best.arcs.push_back({p, d, curve, length}); best.length += length; } };
		add(a, da, sa / r, ta * r);
		const Vec2 out = ca - u.Left() * (sa * r), in = cb - u.Left() * (sb * r);
		add(out, u, 0, (in - out).Length());
		add(in, u, sb / r, tb * r);
	}
	if (best.arcs.empty()) { best.arcs.push_back({a, da, 0, 1}); best.length = 1; }
	return best;
}

static void Append(Path &to, const Path &more) { for (const Arc &a : more.arcs) { to.arcs.push_back(a); to.length += a.length; } }
static Vec2 Turned(Vec2 v, double cos, double sin) { return v * cos + v.Left() * sin; }

/* ---------------------------------------------------------------- Heights */

/** The lowest circle: well above the airport and the hills around it. All piles of the map use the same steps. */
int Planes::LowestLayer(Vec2 middle, double z, Scene &scene) const
{
	double top = z;
	for (int x = -2; x <= 2; x++) for (int y = -2; y <= 2; y++) top = std::max(top, scene.place.Height(middle + Vec2{x * PILE_ROOM / 2, y * PILE_ROOM / 2}));
	return int(std::ceil((std::max(z + PILE_LOW, top + OVER_HILLS)) / AIR_STEP));
}
bool Planes::LayerTaken(const Plane &s, int layer) const
{
	for (const Plane *o : this->aloft) if (o->id != s.id && (o->layer == layer || o->layer_from == layer) && (o->round - s.round).Length() < 2 * PILE_ROOM + 300) return true;
	return false;
}
int Planes::LayerFor(const Plane &s, int least) const
{
	int top = least;
	while (this->LayerTaken(s, top)) top++;
	return top;
}

void Planes::StepDown(Scene &)
{
	/* Two that would have to pass through each other's height take each other's place. Each would wait for the other for ever, side by side. */
	for (Plane *a : this->aloft) if (a->layer >= 0) for (Plane *b : this->aloft) {
		if (b->layer <= a->layer || a->z < b->z || a->z > b->z + AIR_STEP || b->lowest > a->layer || (a->round - b->round).Length() >= 2 * PILE_ROOM + 300) continue;
		std::swap(a->layer, b->layer);
		if (this->LayerTaken(*a, a->layer) || this->LayerTaken(*b, b->layer)) std::swap(a->layer, b->layer); // Their circles differ, so a third may be in the way of one.
	}
	std::vector<Plane *> all;
	for (Plane *s : this->aloft) if (s->layer >= 0) {
		if (s->layer_from >= 0 && std::abs(s->z - s->layer * AIR_STEP) < 4) s->layer_from = -1;
		if (s->phase == Phase::Circling && s->layer_from < 0 && s->layer > s->lowest) all.push_back(s);
	}
	std::stable_sort(all.begin(), all.end(), [](const Plane *a, const Plane *b) { return a->layer < b->layer; });
	for (Plane *s : all) if (!this->LayerTaken(*s, s->layer - 1)) { s->layer_from = s->layer; s->layer--; }
}

/** How two of them pass: whether they come near each other within some seconds. */
static bool Near(const Plane &a, const Plane &b, double seconds, double room, double *when = nullptr)
{
	const Vec2 p = b.p - a.p;
	const double far = p.Length();
	if (when) *when = 0;
	if (far < room) return true;
	if (far > room + (a.speed + b.speed) * seconds) return false;
	/* Both follow their lines, so that is known. */
	auto then = [](const Plane &s, double t) {
		if (s.way.arcs.empty()) return s.p;
		double at = s.along + s.speed * t;
		if (s.phase == Phase::Circling) while (at > s.way.length) at -= s.way.length;
		const double more = std::max(0.0, at - s.way.length);
		at -= more;
		return s.way.At(at) + s.way.Direction(at) * more;
	};
	const int parts = int(std::ceil(seconds / 3));
	Vec2 r = p;
	for (int k = 1; k <= parts; k++) {
		const double t = seconds * k / parts;
		const Vec2 q = then(b, t) - then(a, t), v = q - r;
		const double u = std::clamp(-r.Dot(v) / std::max(v.Dot(v), 1e-9), 0.0, 1.0);
		if ((r + v * u).Length() < room) { if (when) *when = seconds * (k - 1 + u) / parts; return true; }
		r = q;
	}
	return false;
}

/** Whether a new height brings it closer to somebody who is near. */
bool Planes::Meets(const Plane &s, double z) const
{
	for (const Plane *o : this->aloft) if (o->id != s.id) {
		const double now = std::abs(o->z - s.z), then = std::abs(o->z - z);
		if (then < AIR_GAP && then < now && Near(s, *o, AIR_SOON, AIR_NEAR)) return true;
	}
	return false;
}

/** Whether it will come into the circle of somebody who waits. */
static bool Enters(const Plane &s, const Plane &o, double seconds, double radius)
{
	const Vec2 to = o.round - s.p;
	const double ahead = std::clamp(to.Dot(s.dir), 0.0, s.speed * seconds);
	return (to - s.dir * ahead).Length() < radius;
}

/** On their way they pass above and below each other. The one with the higher number gives way. */
void Planes::Avoid(int64_t tick)
{
	for (Plane *s : this->aloft) {
		const bool far = s->phase == Phase::Landing && s->way.length - s->along > FAR_OUT; // It comes, but it is still on its way.
		if ((s->phase != Phase::Flying && !far) || s->over) continue;
		double soonest = 1e9;
		const double seconds = AIR_SOON * 1.5;
		const bool busy = tick < s->dodge_until;
		const int was = s->dodge;
		std::vector<double> near;
		for (const Plane *o : this->aloft) {
			if (o == s || (o->phase == Phase::Flying && !o->over && (far || o->id > s->id)) || (far && o->phase == Phase::Landing && o->id > s->id && o->way.length - o->along > FAR_OUT)) continue;
			const double high = o->phase == Phase::Circling && o->layer >= 0 ? o->layer * AIR_STEP : o->z; // Where it is, or will be soon.
			const bool urgent = std::min(std::abs(o->z - s->z), std::abs(high - s->z)) < AIR_GAP;
			if (!urgent && std::abs(o->z - s->z) > AIR_STEP) continue;
			double when = 0;
			if (o->phase == Phase::Circling && (o->round - s->round).Length() > 1) { if (!Enters(*s, *o, AIR_SOON * 2.5, Bend(*o) + AIR_NEAR)) continue; when = std::max(0.0, (o->round - s->p).Length() - Bend(*o)) / std::max(s->speed, 1.0); }
			else if (!Near(*s, *o, seconds, AIR_NEAR * 1.5, &when)) continue;
			near.push_back(o->z);
			if (!urgent || when >= soonest) continue;
			soonest = when;
			/* Above whoever comes down, else to the nearest side. */
			s->dodge = o->phase == Phase::Landing && s->z > o->z - AIR_GAP / 2 ? 1 : busy ? was : s->z >= std::max(high, o->z) ? 1 : -1;
			s->dodge_z = high + s->dodge * AIR_STEP / 2;
			s->dodge_until = tick + 80;
		}
		/* It stays between the ones above and below it now. Through one of them it would stop beside it and stay there. */
		if (soonest < 1e9) {
			double low = -1e9, top = 1e9;
			for (double z : near) if (z > s->z) top = std::min(top, z); else low = std::max(low, z);
			const double half = std::min(AIR_STEP / 2, (top - low) / 2);
			s->dodge_z = std::clamp(s->dodge_z, low + half, top - half);
			s->dodge = s->dodge_z > s->z ? 1 : -1;
		}
	}
}

/** Up or down towards a height, softly at both ends. */
void Planes::Climb(Plane &s, double to, double steep, Scene &scene)
{
	const double most = std::max(s.speed * steep, s.Model().Rises() ? 4.0 : 0.0), want = std::clamp((to - s.z) * 0.5, -most, most);
	const double soft = 0.12 * TICK * std::max(20.0, s.speed);
	s.sink = std::clamp(want, s.sink - soft, s.sink + soft);
	const double z = s.z + s.sink * TICK;
	if (s.phase != Phase::Circling || s.layer_from >= 0 || std::abs(to - s.z) > AIR_STEP / 2) if (this->Meets(s, s.z + s.sink * 1.0)) {
		/* Not through somebody else. Only a hill is worse. */
		const double ground = scene.place.Height(s.p + s.dir * (s.speed * 4));
		if (s.sink < 0 || s.z > ground + 50) { s.sink = std::clamp(0.0, s.sink - soft * 6, s.sink + soft * 6); if (this->Meets(s, s.z + s.sink * TICK)) { s.sink = 0; return; } s.z += s.sink * TICK; return; }
	}
	s.z = z;
}

double Planes::BankOf(const Plane &s) const
{
	if (!s.Aloft() || s.way.arcs.empty() || s.phase >= Phase::Rising) return 0;
	/* It leans over a little before the bend. */
	double curve = 0;
	for (int k = -2; k <= 2; k++) curve += s.way.Curve(std::clamp(s.along + k * 0.35 * s.speed, 0.0, s.way.length)) / 5;
	return Atan2(s.speed * s.speed * curve, GRAVITY);
}
double Planes::PitchOf(const Plane &s) const { return s.Aloft() && s.speed > 1 && s.phase < Phase::Rising ? Atan2(s.sink, s.speed) + (s.Model().Rises() ? 0 : 0.03) : 0; }

/* ---------------------------------------------------------------- A flight */

void Planes::LiftOff(Plane &s, const Base &b, Scene &scene)
{
	const FieldPlan &plan = *b.plan;
	s.phase = Phase::Flying;
	s.over = s.field; s.strip = 0;
	s.field = 0; s.place = -1; s.route.clear(); s.leg = s.taken = 0; s.behind = -1; s.asked = -1;
	s.dir = plan.along; s.sink = 0; s.last_way = false; s.queued = -1; s.dodge_until = 0;
	/* Straight on until it is past the end and has some height. */
	const double on = (s.p - plan.start).Dot(plan.along);
	const uint32_t goal = s.goal;
	s.goal = 0;
	const Path first = Path::Straight(s.p, s.p + plan.along * std::max(400.0, plan.field.length - on + 350));
	const Vec2 p = s.p;
	s.p = first.At(first.length);
	this->HeadFor(s, scene);
	s.p = p;
	if (!s.goal) s.goal = goal;
	Path whole = first;
	Append(whole, s.way);
	s.way = whole; s.along = 0;
	if (s.phase == Phase::Circling) { s.phase = Phase::Flying; s.goal = 0; }
}

void Planes::Circle(Plane &s)
{
	const double r = Bend(s);
	s.phase = Phase::Circling;
	s.round = s.p + s.dir.Left() * r;
	s.way = {};
	s.way.arcs.push_back({s.p, s.dir, 1 / r, 2 * PI * r});
	s.way.length = 2 * PI * r;
	s.along = 0;
}

void Planes::HeadFor(Plane &s, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	s.searched = tick;
	Unit::Trouble trouble = Unit::Trouble::None;
	const uint32_t goal = this->GoalOf(s, scene, false, trouble);
	this->Vex(s, trouble, scene);
	const AirPoint *over = goal ? this->PointOf(s) : nullptr;
	const uint32_t via = over ? over->id : 0;
	if (goal && s.goal == goal && s.via == via && !s.way.arcs.empty() && s.phase != Phase::Landing) return;
	if (!goal && !s.goal && s.phase == Phase::Circling && !s.way.arcs.empty()) return;
	s.layer = s.layer_from = -1; s.queued = -1; s.goal = goal; s.via = via; s.dodge_until = 0;
	if (!goal) {
		/* Nowhere to go: it circles where it is. */
		this->Circle(s);
		s.lowest = this->LowestLayer(s.round, scene.place.Height(s.p), scene);
		s.layer = this->LayerFor(s, std::max(s.lowest, int(std::lround(s.z / AIR_STEP))));
		return;
	}
	const Base &b = *this->BaseOf(goal);
	s.phase = Phase::Flying;
	/* To the circle beside the airport, and along it. */
	const double r = Bend(s);
	const Vec2 round = b.Round(s);
	const Vec2 way = round - s.p;
	const double far = way.Length();
	Vec2 d = s.dir;
	if (far > r * 1.1) { const double sin = r / far; d = Turned(way.Unit(), std::sqrt(1 - sin * sin), -sin).Unit(); }
	Vec2 enter = round - d.Left() * r;
	if (over) { enter = over->At(); if (const Vec2 to = enter - s.p; to.Length() > 1) d = to.Unit(); }
	s.way = this->Curve(s, enter, d, &b);
	s.along = 0;
	s.round = round;
	s.lowest = this->LowestLayer(round, b.z, scene);
	/* Its height: above all hills, higher for longer ways, and those that come from the other side fly between them. */
	double top = std::max(scene.place.Height(s.p), b.z);
	for (double x = 0; x < s.way.length; x += 250) top = std::max(top, scene.place.Height(s.way.At(x)));
	const double high = std::max(top + OVER_HILLS, std::max(scene.place.Height(s.p), b.z) + std::clamp(s.way.length * HIGH_PART, HIGH_LOW, s.Model().Rises() ? HIGH_LOW : HIGH_MOST));
	int k = int(std::ceil(high / AIR_STEP));
	if ((k & 1) != (d.x + d.y * 0.01 > 0)) k++;
	s.level = (k + 0.5) * AIR_STEP;
}

void Planes::Fly(Plane &s, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	/* A new way, when something has changed. */
	if (s.phase != Phase::Landing && !s.over && (s.searched < 0 || (!s.goal && tick - s.searched > 100))) this->HeadFor(s, scene);
	if (s.way.arcs.empty()) this->HeadFor(s, scene);
	const bool rises = s.Model().Rises(), landing = s.phase == Phase::Landing;
	const double slow = Slow(s), rest = s.way.length - s.along;
	/* Its speed. */
	double most = this->Quick(s);
	auto before = [&](double v, double metres) { most = std::min(most, std::sqrt(v * v + 2 * AIR_SLOWER * std::max(0.0, metres))); };
	if (s.phase == Phase::Circling) most = std::min(most, slow * 1.15);
	else if (landing) { if (rises) before(1, rest); else before(slow, rest - FinalOf(s)); }
	else if (s.goal && !s.via) before(slow * 1.15, rest);
	double at = 0;
	for (const Arc &a : s.way.arcs) {
		if (a.curve != 0 && at + a.length > s.along) before(slow * 1.15, at - s.along);
		at += a.length;
		if (at - s.along > 4000) break;
	}
	s.speed = s.speed > most ? std::max(most, s.speed - 1.5 * AIR_SLOWER * TICK) : std::min(most, s.speed + AIR_FASTER * TICK);
	s.along += s.speed * TICK; s.travelled += s.speed * TICK;
	if (s.phase == Phase::Circling && s.along >= s.way.length) s.along -= s.way.length;
	const double now = std::min(s.along, s.way.length), left = s.way.length - now;
	s.p = s.way.At(now); s.dir = s.way.Direction(now).Unit();
	if (s.over) if (const Base *b = this->BaseOf(s.over); !b || !b->plan || (!landing && (s.p - b->plan->start).Dot(b->plan->along) > b->plan->field.length)) s.over = 0;

	/* Its height. */
	if (landing) {
		const Base &b = *this->BaseOf(s.field);
		double to, steep = STEEP_LAST;
		if (rises) { to = b.z + HOVER + (left > 250 ? 75 + (left - 250) * 0.15 : left * 0.3); steep = 0.5; if ((s.p - s.round).Length() < Bend(s) + 170) to = s.level; } // First out of the circles below it.
		else to = b.z + (left < FLARE ? left * left * GLIDE / (2 * FLARE) : (left - FLARE / 2) * GLIDE);
		if (left > FREE_FAR) to = std::max(to, scene.place.Height(s.p + s.dir * (s.speed * 3)) + 45);
		/* Not down through those who still wait, before it has left their circles. */
		if (!rises) for (const Plane *o : this->aloft) if (o->phase == Phase::Circling && o->goal == s.field && o->z < s.z && (s.p - o->round).Length() < Bend(*o) + AIR_NEAR) to = std::max(to, std::min(s.z, o->z + AIR_GAP));
		if (!rises && s.z - to < 0.5 + s.speed * TICK * steep && s.z > to - 3) { s.sink = std::clamp((to - s.z) / TICK, -s.speed * steep, 2.0); s.z += s.sink * TICK; }
		else {
			to = std::min(to, tick < s.dodge_until && left > FAR_OUT - 300 ? s.dodge_z : s.level);
			this->Climb(s, to, to > s.z ? rises ? 0.3 : STEEP_UP : steep, scene);
		}
	} else {
		double to = s.layer >= 0 ? s.layer * AIR_STEP : s.level;
		if (tick < s.dodge_until && s.phase == Phase::Flying) to = s.dodge_z;
		if (!s.over) for (double t : {0.0, 5.0, 10.0}) to = std::max(to, scene.place.Height(s.p + s.dir * (s.speed * t)) + 70);
		this->Climb(s, to, to > s.z ? rises ? 0.3 : STEEP_UP : STEEP_DOWN, scene);
	}

	/* What comes next. */
	if (s.phase == Phase::Flying && s.via) {
		if (left <= 0) { this->NextOrder(s); s.via = 0; s.goal = 0; s.way = {}; s.searched = -100000; }
		return;
	}
	if (s.phase == Phase::Flying && !s.over && s.goal && s.queued < 0 && left < ASK_FAR) {
		if (const Order *o = this->OrderOf(s); o && !s.to_depot && o->kind == OrderKind::Station && o->pass) { if (left < 1500) { this->NextOrder(s); s.goal = 0; s.way = {}; } return; }
		s.queued = tick;
		s.layer = this->LayerFor(s, s.lowest);
	}
	if (s.phase == Phase::Flying && left <= 0) { if (s.goal) this->Circle(s); else { s.way = {}; s.searched = -100000; this->HeadFor(s, scene); } if (s.goal) s.round = this->BaseOf(s.goal)->Round(s); return; }
	if (!landing) return;
	if (rises) {
		if (left <= 0.01) { s.phase = Phase::Sinking; s.speed = 0; s.last_way = false; s.layer_from = -1; }
		return;
	}
	const Base &b = *this->BaseOf(s.field);
	if (!s.last_way && left < s.speed * 6 + 60 && (s.z > b.z + left * GLIDE + 25 || !this->Commit(s, b))) { this->Again(s, scene); return; }
	if (left <= 0) this->TouchDown(s, scene);
}

/* ---------------------------------------------------------------- Landing */

void Planes::Grant(Scene &scene)
{
	std::vector<Plane *> all;
	for (Plane *s : this->aloft) if (s->queued >= 0 && s->goal && (s->phase == Phase::Flying || s->phase == Phase::Circling)) all.push_back(s);
	std::stable_sort(all.begin(), all.end(), [](const Plane *a, const Plane *b) { return a->queued < b->queued; });
	std::set<uint32_t> shut; // Somebody waits here for a gap: nobody passes.
	const int64_t tick = scene.economy.clock.tick;
	for (Plane *s : all) {
		const Base &b = *this->BaseOf(s->goal);
		if (this->closed.contains(b.slab)) { const uint32_t was = s->goal; s->goal = 0; s->way = {}; this->HeadFor(*s, scene); if (s->goal == was) s->goal = 0; continue; }
		if (shut.contains(b.slab)) continue;
		const int place = this->PlaceFor(*s, b, this->ToHangar(*s));
		if (place < 0) continue;
		const bool rises = s->Model().Rises();
		int strip = 0;
		Path way;
		if (rises) {
			Stand to = b.plan ? Stand{} : b.stands[0];
			if (b.plan) {
				const FieldPlan::Link &l = b.plan->links[size_t(b.plan->slots[size_t(place)])];
				to.p = place < b.plan->field.hangars ? l.line.front() : l.line.back();
			}
			way = this->Curve(*s, to.p, (to.p - s->p).Unit(), &b);
			/* One after the other, and not while somebody uses the runway below it. */
			bool clear = true;
			for (const Plane *o : this->aloft) if (o != s && o->field == b.slab && o->Model().Rises()) clear &= o->phase != Phase::Landing ? o->phase != Phase::Rising : this->TimeLeft(*s, way, 0) > this->TimeLeft(*o, o->way, o->along) + 10;
			for (const Plane *o : this->aloft) clear &= o == s || o->phase != Phase::Flying || !o->Model().Rises() || o->z > b.z + 3 * HOVER || (o->p - b.middle).Length() > 700; // One goes up.
			if (!clear) { shut.insert(b.slab); continue; }
		} else {
			const FieldPlan &plan = *b.plan;
			auto wreck = [&](int r) { for (const AirWreck &w : this->wrecks) if (w.field == b.slab && w.strip == r) return true; return false; };
			for (strip = plan.field.runways - 1; strip >= 0 && wreck(strip);) strip--;
			if (strip < 0) continue;
			const Vec2 touch = plan.At(TOUCH_DOWN, strip ? -plan.height : 0);
			auto down = [&](const Plane &from) {
				Path out;
				for (double f = FinalOf(from);; f += 300) {
					out = this->Curve(from, touch - plan.along * f, plan.along, &b);
					Append(out, Path::Straight(touch - plan.along * f, touch));
					if ((s->z - b.z) / STEEP_DOWN < out.length || f >= FINAL_MOST) return out;
				}
			};
			way = down(*s);
			const double mine = this->TimeLeft(*s, way, 0);
			double gap = 0;
			for (auto &[id, o] : this->planes) if (strip == 0 && o.asked >= 0 && tick - o.asked > START_WAIT * 20 && o.field == b.slab && o.phase == Phase::Rolling && o.taken < int(o.route.size()) && plan.links[size_t(o.route[size_t(o.taken)])].way == FieldPlan::Way::LineUp) gap = std::max(gap, StartTime(o, plan) + 10);
			/* How long the one before it keeps the runway. When somebody still waits at the nearest way out, it needs a longer one. */
			auto keeps = [&](const Plane &o) {
				double run = plan.links[size_t(plan.run[size_t(strip)][0])].Length();
				for (size_t k = plan.exits.size(); k-- > 1;) {
					const double part = plan.links[size_t(plan.run[size_t(strip)][k])].Length();
					if (part >= RunFor(o) && this->Free(*s, plan, {strip ? plan.before[k] : plan.wait[k]})) { run = part; break; }
				}
				return run / ROLL_LONG + LAND_GAP;
			};
			bool clear = mine > gap;
			double least = gap; // When the runway is ready for it.
			for (const Plane *o : this->aloft) if (o != s && o->phase == Phase::Landing && o->field == b.slab && o->strip == strip && !o->Model().Rises()) least = std::max(least, this->TimeLeft(*o, o->way, o->along) + keeps(*o) + gap);
			clear &= mine > least;
			if (clear) {
				/* There must be a way out behind the runway, where nobody waits. */
				const double brake = RunFor(*s);
				bool way_out = false;
				for (size_t k = 0; k < plan.exits.size(); k++) if (!k || plan.links[size_t(plan.run[size_t(strip)][k])].Length() >= brake) way_out |= this->Free(*s, plan, {strip ? plan.before[k] : plan.wait[k]});
				clear = way_out;
			}
			/* A little later on its circle the way down can be so much shorter that it is there sooner. */
			if (clear && s->phase == Phase::Circling && mine > least + LAND_LATE) {
				Plane then = *s;
				for (int k = 1; k <= 8 && clear; k++) {
					const double wait = k * 5.0;
					double at = s->along + wait * std::max(s->speed, 1.0);
					while (at > s->way.length) at -= s->way.length;
					then.p = s->way.At(at); then.dir = s->way.Direction(at).Unit();
					const double all = wait + this->TimeLeft(then, down(then), 0);
					clear = !(all > least && all < mine - 4);
				}
			}
			if (!clear) { shut.insert(b.slab); continue; }
		}
		s->phase = Phase::Landing; s->field = b.slab; s->place = place; s->strip = strip; s->last_way = false;
		s->way = way; s->along = 0; s->asked = -1; s->dodge_until = 0;
		s->layer = s->layer_from = -1;
		/* Until it comes down it flies between the circles, also between those of others. After a short hop it first goes up a little. */
		s->level = (std::floor(std::max(s->z / AIR_STEP + 0.25, (b.z + PILE_LOW * (rises ? 0.7 : 1)) / AIR_STEP + 1)) - 0.5) * AIR_STEP;
	}
}

bool Planes::Commit(Plane &s, const Base &b)
{
	const FieldPlan &plan = *b.plan;
	const double brake = RunFor(s);
	int exit = -1;
	for (int pass = 0; pass < 2 && exit < 0; pass++) for (int k = pass ? 0 : int(plan.exits.size()) - 1; pass ? k < int(plan.exits.size()) : k >= 0; k += pass ? 1 : -1) {
		if (!pass && plan.links[size_t(plan.run[size_t(s.strip)][size_t(k)])].Length() < brake) continue;
		if (pass && k) break; // Too short: only the last way out.
		std::vector<int> need;
		const std::vector<int> way = plan.FromRunway(s.strip, k, s.place);
		for (int i = 0; i < 3; i++) for (int n : plan.links[size_t(way[size_t(i)])].needs) need.push_back(n);
		/* Behind one that has just left the ground there is room enough. */
		const int runway = plan.Runway(s.strip);
		bool free = true;
		for (int n : need) for (uint32_t id : this->HoldsOf(b.slab, plan, n)) free &= id == s.id || (n == runway && rv::ItemOf(this->planes, id).phase == Phase::Flying);
		if (!free) continue;
		exit = k; s.route = way;
		for (int n : need) this->HoldsOf(b.slab, plan, n).push_back(s.id);
		break;
	}
	if (exit < 0) return false;
	s.last_way = true; s.leg = 0; s.taken = 3; s.on = 0; s.behind = -1;
	return true;
}

/** Up again, to the side where nobody starts, and back to the head of the row. */
void Planes::Again(Plane &s, Scene &scene)
{
	const Base &b = *this->BaseOf(s.field);
	const int64_t queued = s.queued;
	const Vec2 along = b.plan->along, side = b.plan->aside * -1;
	const Path first = Path::Join(s.p, along, s.p + along * 1500 + side * 350, along);
	const Vec2 p = s.p, d = s.dir;
	s.field = 0; s.place = -1; s.last_way = false; s.route.clear(); s.leg = s.taken = 0; s.over = 0; s.goal = 0;
	s.phase = Phase::Flying; s.way = {};
	s.p = first.At(first.length); s.dir = first.Direction(first.length).Unit();
	this->HeadFor(s, scene);
	s.p = p; s.dir = d;
	if (s.phase == Phase::Circling) s.phase = Phase::Flying;
	Path whole = first;
	Append(whole, s.way);
	s.way = whole; s.along = 0;
	if (s.goal == b.slab) { s.queued = queued; s.layer = this->LayerFor(s, s.lowest); }
}

void Planes::TouchDown(Plane &s, Scene &scene)
{
	const Base &b = *this->BaseOf(s.field);
	const FieldPlan &plan = *b.plan;
	s.phase = Phase::Rolling; s.last_way = false; s.on = TOUCH_DOWN; s.leg = 0; s.sink = 0; s.dir = plan.along; s.way = {}; s.along = 0; s.queued = -1;
	/* The risk that the player was warned about. */
	const int32_t how = scene.economy.settings[Setting::AirAccidents], need = s.Model().runway;
	if (!how || scene.no_crashes) return;
	int64_t chance = 0;
	if (plan.field.length < need) { const double part = double(need - plan.field.length) / need * 2; chance = std::llround((how == 1 ? SHORT_RARE : SHORT_REAL) * std::min(part, 1.0)); }
	else if (how == 2) chance = LUCK_REAL * int64_t(1000000 - s.reliability) / 1000000;
	if (chance <= 0) return;
	if (const uint32_t luck = this->random.Below(1000000); int64_t(luck) < chance) this->Crash(s, b, scene);
}

void Planes::Crash(Plane &s, const Base &b, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	int32_t people = 2;
	for (const Hold &h : s.holds) people += h.load.Amount(Cargo::People);
	const uint32_t share = 30 + this->random.Below(60);
	AirWreck w;
	w.id = this->next++; w.plane = s.id; w.field = s.field; w.tick = tick; w.p = {s.p.x, s.p.y, s.z}; w.dir = s.dir; w.model = s.model; w.strip = s.strip;
	w.dead = std::max<int32_t>(1, int32_t(people * share / 100));
	scene.stations.Vanish(s.caller, s.holds, scene.economy);
	s.state = TrainState::Crashed; s.phase = Phase::Wreck; s.timer = WRECK_TICKS; s.speed = 0; s.place = s.from = -1; s.route.clear(); s.leg = s.taken = 0; s.asked = -1; s.goal = 0;
	std::set<uint32_t> near;
	for (auto &[id, k] : scene.stations.Plan()->berths) if (!k.line.empty() && (k.line.front() - s.p).Length() < GRIEF_FAR) near.insert(k.station);
	for (auto &[id, k] : scene.stations.all) if (k.company == s.company && near.contains(id)) { k.boost = GRIEF; k.boost_until = tick + GRIEF_TICKS; }
	this->wrecks.push_back(w);
	const std::string name = scene.stations.all.contains(b.station) ? rv::ItemOf(scene.stations.all, b.station).name : std::string("an airport");
	scene.economy.Tell(NewsKind::Accident, 2, 0, {}, int32_t(std::lround(s.p.x * 1000)), int32_t(std::lround(s.p.y * 1000)), s.name + " crashed while landing at " + name + (b.plan->field.length < s.Model().runway ? ". The runway is too short for it." : "."), s.name, s.company, w.dead);
}

/* ---------------------------------------------------------------- Helicopters, straight up and down */

void Planes::Rise(Plane &s, Scene &scene)
{
	s.sink = std::min(SINK_SPEED, s.sink + 2 * TICK);
	s.z += s.sink * TICK;
	const Base *b = this->BaseOf(s.field);
	if (b && s.z < b->z + HOVER) return;
	s.phase = Phase::Flying; s.field = 0; s.from = s.place = -1; s.over = 0; s.goal = 0; s.way = {}; s.queued = -1; s.route.clear(); s.leg = s.taken = 0;
	this->HeadFor(s, scene);
}

void Planes::Sink(Plane &s, Scene &scene)
{
	const Base &b = *this->BaseOf(s.field);
	const bool hangar = b.plan && s.place < b.plan->field.hangars;
	if (b.plan) { const FieldPlan::Link &l = b.plan->links[size_t(b.plan->slots[size_t(s.place)])]; this->Turn(s, hangar ? (l.line[1] - l.line[0]).Unit() : (l.line.back() - l.line[l.line.size() - 2]).Unit(), 0.6); }
	else this->Turn(s, b.stands[0].dir, 0.6);
	if (!s.last_way) {
		if (hangar && !this->Take(s, *b.plan, PushOf(*b.plan, s.place), scene.economy.clock.tick)) { s.sink = 0; return; }
		s.last_way = true;
	}
	const double left = s.z - b.z;
	s.sink = -std::min({left > 2 * HOVER ? 3 * SINK_SPEED : SINK_SPEED, -std::min(s.sink, 0.0) + 2 * TICK, 0.3 + left * 0.8});
	s.z = std::max(b.z, s.z + s.sink * TICK);
	if (s.z > b.z) return;
	s.sink = 0; s.last_way = false; s.asked = -1; s.queued = -1; s.way = {}; s.along = 0;
	if (hangar) { s.phase = Phase::Rolling; s.route = {b.plan->slots[size_t(s.place)]}; s.leg = 0; s.on = 0; s.taken = 1; s.behind = RearOf(*b.plan, s.place); return; }
	s.phase = Phase::Parked;
	this->Arrive(s, scene);
}

void Planes::Forget(Unit &unit)
{
	Plane &s = static_cast<Plane &>(unit);
	s.searched = -100000;
	if (s.state == TrainState::InDepot || (s.state == TrainState::Driving && s.phase == Phase::Parked)) { s.asked = -1; return; }
	if (s.phase == Phase::Landing && !s.last_way) { s.phase = Phase::Flying; s.field = 0; s.place = -1; s.queued = -1; }
	if (s.phase != Phase::Flying && s.phase != Phase::Circling) return; // On the ground it first ends what it does.
	/* It keeps its way, and in a circle its height, until HeadFor finds a new one in the next step: a game can be saved before that. */
	if (!s.over) { s.goal = s.via = 0; s.queued = -1; if (s.phase == Phase::Flying) s.layer = s.layer_from = -1; }
}

} // namespace rv
