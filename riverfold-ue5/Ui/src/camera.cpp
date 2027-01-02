// Riverfold: cameras that move by themselves. See rvui/camera.h.
#include "firm.h"
#include "garage.h"
#include "rvui/camera.h"
#include "rvui/vehicles.h"
#include "rvui/wash.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace rvui {

using namespace rv;

static constexpr double TURN = 6.283185307179586;
static double Near(double rate, double seconds) { return 1 - std::exp(-rate * seconds); }
/** Critically damped: it goes there without swinging, and its speed never jumps. */
static void Spring(double &p, double &v, double to, double speed, double pull, double seconds) { v += (pull * pull * (to - p) + 2 * pull * (speed - v)) * seconds; p += v * seconds; }
static double Wrap(double a) { return a - TURN * std::floor(a / TURN + 0.5); }
static Vec3 Mix3(Vec3 a, Vec3 b, double t) { return {Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t)}; }

static double LandAt(const World &w, Vec2 p) { return std::max(0.0, std::max(w.land.Height(p.x, p.y), w.land.Water(p.x, p.y))); }

std::optional<Moving> MovingOf(const World &w, uint8_t kind, uint32_t id, double part)
{
	Moving m;
	auto flat = [&](Vec2 d) { const double l = d.Length(); if (l > 1e-6) m.dir = {d.x / l, d.y / l, 0}; };
	switch (Kind(kind)) {
		case Kind::Train: {
			auto t = w.Rail()->trains.find(id);
			if (t == w.Rail()->trains.end()) return {};
			const RealTrain &train = t->second;
			m.p = w.Rail()->HeadOf(train); m.speed = train.speed; m.inside = train.state == TrainState::InDepot;
			Vec3 a, b;
			/* The pivots of the first car: where it goes, up and down too. */
			if (!train.cars.empty() && w.Rail()->Pose(train, 0, 0, a, b)) { const Vec3 d{a.x - b.x, a.y - b.y, a.z - b.z}; const double l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); if (l > 0.1) m.dir = {d.x / l, d.y / l, d.z / l}; }
			m.body = std::min(100.0, 18.0 * double(train.cars.size())); m.middle = m.p;
			const int car = int(train.cars.size() / 2);
			if (!train.cars.empty() && !w.Rail()->Pose(train, car, 0, a, b)) {
				/* It is still in the depot. Then the middle waits at the door: from the front it would jump back when that car comes out. */
				auto half = [&](int i) { return TrainModels()[train.cars[size_t(i)].model].length / 20.0; };
				const int on = train.flipped ? 1 : -1;
				double hidden = 0, seen = TrainModels()[train.cars[size_t(car)].model].pivot / 10.0;
				int c = car;
				do { seen += half(c); c += on; if (c >= 0 && c < int(train.cars.size())) seen += half(c); else break; } while (!w.Rail()->Pose(train, c, 0, a, b));
				while (seen - hidden > 0.001) { const double half_way = (seen + hidden) / 2; if (w.Rail()->Pose(train, car, -half_way, a, b)) seen = half_way; else hidden = half_way; }
				if (w.Rail()->Pose(train, car, -seen, a, b)) m.middle = Mix3(a, b, 0.5);
			} else if (!train.cars.empty()) m.middle = Mix3(a, b, 0.5);
			break;
		}
		case Kind::Road: {
			auto r = w.Roads()->vehicles.find(id);
			if (r == w.Roads()->vehicles.end()) return {};
			m.p = w.Roads()->HeadOf(r->second); m.speed = r->second.speed; m.inside = r->second.state == TrainState::InDepot;
			/* At a depot a part of it is behind the door already, or not out yet, and has no place: then the part that can be seen tells where it goes. */
			Vec3 a, b;
			double seen = 0;
			if (!w.Roads()->Point(r->second, 0, a)) {
				double hidden = 0;
				seen = 30;
				for (double f = 2; f < seen; f += 2) if (w.Roads()->Point(r->second, f, b)) seen = f; else hidden = f;
				while (seen - hidden > 0.001) { const double half = (seen + hidden) / 2; if (w.Roads()->Point(r->second, half, b)) seen = half; else hidden = half; }
			}
			m.aims = false;
			for (double front = seen; front < 30 && !m.aims; front += 2) { // From the door itself: in steps of 2 m the direction would swing to and fro.
				if (!w.Roads()->Point(r->second, front, a)) continue;
				for (double back = 8; back > 1 && !m.aims; back -= 2) {
					if (!w.Roads()->Point(r->second, front + back, b)) continue;
					const Vec3 d{a.x - b.x, a.y - b.y, a.z - b.z};
					const double l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
					if (l > 1) { m.dir = {d.x / l, d.y / l, d.z / l}; m.aims = true; }
				}
			}
			/* Its front is behind the door. The place of the depot is some metres away, so a camera waits at the door. */
			if (!m.inside && m.aims && seen > 0 && w.Roads()->Point(r->second, seen, b)) { m.p = b; m.speed = 0; }
			m.body = 12;
			break;
		}
		case Kind::Ship: {
			auto s = w.Fleet()->ships.find(id);
			if (s == w.Fleet()->ships.end()) return {};
			m.p = {s->second.p.x, s->second.p.y, LandAt(w, s->second.p)}; flat(s->second.dir); m.speed = s->second.speed; m.body = s->second.Body(); m.inside = s->second.state == TrainState::InDepot;
			break;
		}
		case Kind::Plane: {
			auto a = w.Air()->planes.find(id);
			if (a == w.Air()->planes.end()) return {};
			m.p = {a->second.p.x, a->second.p.y, a->second.z}; flat(a->second.dir); m.speed = a->second.speed; m.body = a->second.Body(); m.inside = a->second.state == TrainState::InDepot;
			break;
		}
		default: return {};
	}
	const double ahead = m.speed * World::STEP * part;
	if (Kind(kind) != Kind::Train) m.middle = m.p;
	for (Vec3 *p : {&m.p, &m.middle}) *p = {p->x + m.dir.x * ahead, p->y + m.dir.y * ahead, p->z + m.dir.z * ahead};
	return m;
}

/** The highest that stands beside this place, or the land. */
static double TopAt(const World &w, Vec2 p, double room)
{
	double top = LandAt(w, p);
	const Place here = w.Here();
	if (here.buildings) for (const BuildingPtr &b : here.buildings->Near(p - Vec2{LONGEST + room, LONGEST + room}, p + Vec2{LONGEST + room, LONGEST + room})) if (b->Distance(p) < room) top = std::max(top, b->p.z + b->floors * 3.6 + (SpecOf(b->kind).once ? 24 : 7));
	for (const SitePtr &s : *w.Money()->Sites()) if (std::abs(s->x / 1000.0 - p.x) < 400 && std::abs(s->y / 1000.0 - p.y) < 400 && s->Distance(p) < room) top = std::max(top, LandAt(w, {s->x / 1000.0, s->y / 1000.0}) + 42);
	return top;
}
double ClearAt(const World &w, Vec2 p) { return TopAt(w, p, 9) + 3; }

static constexpr double CLOSE = 0.35, OPEN = 0.5; ///< Seconds of the eyes.

Shot Chaser::Step(double seconds, const World &w, const Subject &s, Way way, double part)
{
	seconds = std::clamp(seconds, 0.0, 0.1);
	Moving m;
	if (s.kind) {
		const auto found = MovingOf(w, s.kind, s.id, part);
		this->lost = !found;
		if (!found) return this->last;
		m = *found;
	} else {
		this->lost = false;
		m.p = {s.p.x, s.p.y, LandAt(w, s.p)}; m.body = 0;
		if (way > Way::Still) way = Way::Round;
	}
	const bool ride = way == Way::Ride;
	if (ride && m.inside && this->set && this->kind == s.kind && this->id == s.id) return this->last;
	if (!m.aims && this->set) m.dir = {std::cos(this->heading), std::sin(this->heading), 0};
	/* The middle of a train is better to look at than its front, and it does not jump when the train turns round. */
	bool fresh = !this->set || this->kind != s.kind || this->id != s.id;
	if (s.kind && !ride) m.p = m.middle;
	/* Its front is at the other end when a train turns round. Who rides along closes the eyes for a moment, and then sits there. */
	if (ride && !fresh) {
		if (this->blink == 0 && (std::abs(Wrap(std::atan2(m.dir.y, m.dir.x) - this->heading)) > 1.2 || std::hypot(m.p.x - this->p.x, m.p.y - this->p.y) > 40)) { this->blink = 1e-9; this->over = false; }
		if (this->blink > 0) {
			if (this->leaves) return this->last;
			this->blink += seconds;
			if (this->blink < CLOSE) { this->last.dark = SmoothStep(0, CLOSE, this->blink); return this->last; }
			fresh = !this->over; this->over = true;
			if (this->blink >= CLOSE + OPEN) this->blink = 0;
		}
	} else this->blink = 0;
	if (fresh || std::hypot(m.p.x - this->p.x, m.p.y - this->p.y) > 300) {
		this->set = true; this->kind = s.kind; this->id = s.id; this->p = m.p; this->v = {m.dir.x * m.speed, m.dir.y * m.speed, m.dir.z * m.speed}; this->heading = std::atan2(m.dir.y, m.dir.x); this->far = s.far; this->lift = -1; this->swing = 0;
	}
	/* It knows how fast the vehicle goes, so it does not hang behind. */
	/* A spring that never swings: also its speed never jumps. */
	const double pull = ride ? 9 : 3.5;
	const auto spring = [&](double &p, double &v, double to, double speed) { Spring(p, v, to, speed, pull, seconds); };
	spring(this->p.x, this->v.x, m.p.x, m.dir.x * m.speed); spring(this->p.y, this->v.y, m.p.y, m.dir.y * m.speed); spring(this->p.z, this->v.z, m.p.z, m.dir.z * m.speed);
	/* Straight ahead while it stands. */
	const double off = !s.kind || m.speed > 0.3 || ride ? Wrap(std::atan2(m.dir.y, m.dir.x) - this->heading) : 0;
	if (ride) this->heading += std::clamp(off * Near(5, seconds), -2.2 * seconds, 2.2 * seconds);
	/* A train that turns round at a station: the camera goes round it gently, and slower from further away. */
	else { const double most = std::clamp(36 / std::max(1.0, this->far), 0.12, 0.45); Spring(this->heading, this->swing, this->heading + std::clamp(off, -most, most), 0, 1.8, seconds); }
	this->far += (s.far - this->far) * Near(2.5, seconds);

	Shot out;
	const Vec2 ahead{std::cos(this->heading), std::sin(this->heading)};
	if (ride) {
		const double up = s.kind == uint8_t(Kind::Plane) ? 4 : s.kind == uint8_t(Kind::Ship) ? 14 : 3.1, on = s.kind == uint8_t(Kind::Ship) ? 0 : 0.4;
		out.eye = {this->p.x + ahead.x * on, this->p.y + ahead.y * on, this->p.z + up};
		const double rise = this->v.z / std::max(4.0, std::hypot(this->v.x, this->v.y));
		out.at = {out.eye.x + ahead.x * 60, out.eye.y + ahead.y * 60, out.eye.z + rise * 60 - 3.5};
		out.lens = 75;
		if (this->blink > 0) out.dark = 1 - SmoothStep(CLOSE, CLOSE + OPEN, this->blink);
		return this->last = out;
	}
	if (way == Way::Round) this->turn += this->round * seconds;
	double at = this->turn, up = this->slope, swing = way == Way::Round ? this->round : way == Way::Still ? 0 : this->swing;
	switch (way) {
		case Way::Beside: at = this->heading + 1.95; up = 0.16; break;
		case Way::Behind: at = this->heading + TURN / 2; up = 0.32; break;
		case Way::Above: at = this->heading + TURN / 2; up = 1.35; break;
		default: break;
	}
	const Vec3 look{this->p.x, this->p.y, this->p.z + (s.kind ? 2.5 : 5)};
	auto eye = [&](double slope, double later) { const double a = at + swing * later; return Vec3{look.x + std::cos(a) * std::cos(slope) * this->far, look.y + std::sin(a) * std::cos(slope) * this->far, look.z + std::sin(slope) * this->far}; };
	/* Higher, until neither a hill nor a roof is before it. Also where it will be in a second and a half, for it swings round in a bend. */
	double need = up;
	for (double later : {0.0, 1.5}) for (; need < 1.45; need += 0.05) {
		const Vec3 e = eye(need, later);
		const Vec2 go{this->v.x * later, this->v.y * later};
		bool free = e.z >= ClearAt(w, e.XY() + go);
		for (double k : {0.3, 0.5, 0.7, 0.85}) if (free) free = Lerp(look.z, e.z, k) > TopAt(w, Vec2{Lerp(look.x, e.x, k), Lerp(look.y, e.y, k)} + go, 3) + 1;
		if (free) break;
	}
	need -= up;
	if (this->lift < 0) { this->lift = need; this->rising = 0; }
	/* A house that is suddenly there must not throw the camera up: at most 110 m/s2. */
	Spring(this->lift, this->rising, std::min(need, this->lift + 110 / (2.2 * 2.2 * std::max(1.0, this->far))), 0, need > this->lift ? 2.2 : 0.7, seconds);
	this->lift = std::max(0.0, this->lift);
	out.eye = eye(std::min(1.5, up + this->lift), 0); out.at = look;
	out.eye.z = std::max(out.eye.z, LandAt(w, out.eye.XY()) + 2);
	return this->last = out;
}

/* ---------------------------------------------------------------- The place of the driver */

double Driver::Most(double rise, double high) const
{
	/* Who looks down or up sees further back in the corners than at the edges. */
	const double h = std::tan(high / 2 / 57.29577951), up = rise - this->last.down;
	return std::max(0.0, this->last.side - std::atan2(h * std::clamp(this->shape, .5, 4.0), std::cos(up) - std::abs(std::sin(up)) * h));
}

void Driver::Turn(double turn, double rise)
{
	this->rise = std::clamp(this->rise + rise, -.95, .8);
	/* The last ten degrees get ever slower, like a neck. Back again it goes at once. */
	const double most = this->Most(this->rise, this->high), soft = std::min(most, .17), way = turn < 0 ? -1 : 1, was = std::clamp(this->turn, -most, most) * way;
	const double free = std::clamp(most - soft - was, 0.0, std::abs(turn)), at = was + free, left = most - at;
	this->turn = way * (std::abs(turn) > free && left > 0 ? most - left * std::exp((free - std::abs(turn)) / soft) : at);
}
void Driver::Zoom(double times) { if (times > 0) this->high = std::clamp(this->high / times, 20.0, 65.0); }

void Driver::Step(double seconds, const std::optional<Seat> &seat, double shape)
{
	this->shape = shape;
	seconds = std::clamp(seconds, 0.0, 0.1);
	if (seat) {
		const Vec3 &a = this->last.x, &b = seat->x;
		const Vec3 d{seat->eye.x - this->last.eye.x, seat->eye.y - this->last.eye.y, seat->eye.z - this->last.eye.z};
		/* A train that turns round: its driver sits at the other end now. The eyes were closed on the way. */
		const bool jumps = !this->inside || a.x * b.x + a.y * b.y + a.z * b.z < .36 || d.x * d.x + d.y * d.y + d.z * d.z > 1600;
		this->dark = jumps ? 1 : std::max(0.0, this->dark - seconds / OPEN);
		this->inside = true;
		this->last = *seat;
	} else if (this->inside) {
		this->dark = std::min(1.0, this->dark + seconds / CLOSE);
		this->inside = this->dark < 1;
	} else this->dark = std::max(0.0, this->dark - seconds / OPEN);
	const double k = Near(14, seconds);
	this->now_turn += (this->turn - this->now_turn) * k; this->now_rise += (this->rise - this->now_rise) * k; this->now_high += (this->high - this->now_high) * k;
	const double most = this->Most(this->now_rise, this->now_high);
	this->now_turn = std::clamp(this->now_turn, -most, most);
}

Driver::Seat Driver::From(const std::optional<Seat> &seat) const
{
	Seat s = seat ? *seat : this->last;
	const double c = std::cos(this->now_turn), q = std::sin(this->now_turn), up = this->now_rise - s.down, u = std::cos(up), r = std::sin(up);
	const auto mix = [](Vec3 a, double k, Vec3 b, double l) { return Vec3{a.x * k + b.x * l, a.y * k + b.y * l, a.z * k + b.z * l}; };
	const Vec3 flat = mix(s.x, c, s.y, q);
	s.y = mix(s.y, c, s.x, -q); s.x = mix(flat, u, s.z, r); s.z = mix(s.z, u, flat, -r); s.down = 0;
	return s;
}

double Driver::Lens(double shape) const { return std::atan(std::tan(this->now_high / 2 / 57.29577951) * std::clamp(shape, .5, 4.0)) * 2 * 57.29577951; }

Dash DashOf(const World &w, uint8_t kind, uint32_t id)
{
	Dash d;
	const Unit *u = kind ? Find(w, Kind(kind), id) : nullptr;
	if (!u) return d;
	d.name = u->name.empty() ? "Vehicle" : u->name; d.status = StatusOf(Eyes(w), Kind(kind), *u);
	int64_t load = 0, room = 0;
	for (const Hold &h : u->holds) { load += h.load.Amount(); room += h.room; }
	if (room > 0) { d.full = std::clamp(double(load) / double(room), 0.0, 1.0); d.load = Count(load) + " of " + Count(room); }
	int32_t kmh = 0;
	for (uint16_t m : ModelsIn(Kind(kind), *u)) if (const int32_t k = ModelOf(Kind(kind), m).kmh; k > 0 && (!kmh || k < kmh)) kmh = k;
	if (Kind(kind) == Kind::Plane) kmh = static_cast<const Plane &>(*u).kmh;
	d.most = std::max(1.0, kmh / 3.6);
	return d;
}

/* ---------------------------------------------------------------- The tour */

Tour::Scene Tour::Choose(const World &w, uint32_t number) const
{
	const View v = NextView(w, this->seed, number);
	auto chance = [&](int k) { return (Hash(int32_t(number), k, this->seed ^ 0x51u) & 0xFFFF) / 65536.0; };
	Scene s;
	s.subject.p = v.p.XY(); s.subject.far = v.distance; s.p = v.p; s.seconds = v.seconds; s.turn = v.turn; s.round = v.round; s.slope = v.slope;
	/* A vehicle that is on its way: own ones first, and not always a train. */
	if (v.what == View::What::Train || v.what == View::What::Ship) {
		struct One { uint8_t kind; uint32_t id; const std::string *name; };
		std::vector<One> own[5], all[5];
		auto add = [&](Kind kind, const auto &list) { for (auto &[id, u] : list) if (u.speed > 3 && u.state == TrainState::Driving) { all[size_t(kind)].push_back({uint8_t(kind), id, &u.name}); if (u.company == this->company) own[size_t(kind)].push_back(all[size_t(kind)].back()); } };
		add(Kind::Train, w.Rail()->trains); add(Kind::Road, w.Roads()->vehicles); add(Kind::Ship, w.Fleet()->ships); add(Kind::Plane, w.Air()->planes);
		static constexpr Kind ORDER[] = {Kind::Train, Kind::Road, Kind::Train, Kind::Plane, Kind::Train, Kind::Ship};
		for (const auto *from : {own, all}) if (!s.subject.kind) for (size_t k = 0; k < std::size(ORDER) && !s.subject.kind; k++) {
			const auto &list = from[size_t(ORDER[(number / 2 + k) % std::size(ORDER)])];
			if (list.empty() || (from == own && !this->company)) continue;
			const One &o = list[size_t(chance(1) * double(list.size()))];
			s.subject.kind = o.kind; s.subject.id = o.id; s.name = *o.name;
		}
		if (s.subject.kind) {
			const Moving m = MovingOf(w, s.subject.kind, s.subject.id).value_or(Moving{});
			s.p = m.p; s.subject.p = m.p.XY(); s.seconds = 20 + 12 * chance(2);
			const Kind kind = Kind(s.subject.kind);
			static constexpr Way WAYS[] = {Way::Beside, Way::Round, Way::Behind, Way::Beside, Way::Ride};
			s.way = WAYS[size_t(chance(3) * (kind == Kind::Train || kind == Kind::Road ? 5 : 4))];
			s.subject.far = kind == Kind::Train ? 45 + m.body * (0.5 + 0.6 * chance(4)) : kind == Kind::Road ? 32 + 30 * chance(4) : 50 + m.body * (1.2 + chance(4));
			if (s.way == Way::Ride) s.seconds = 16;
		}
	} else if (v.what == View::What::Town) {
		/* Towns that the player serves. */
		std::vector<uint32_t> mine;
		if (this->company) for (auto &[id, t] : w.Cities()->list) if (t.people > 100 && t.served.contains(this->company)) mine.push_back(id);
		const TownData &t = rv::ItemOf(w.Cities()->list, mine.empty() ? v.id : mine[size_t(chance(1) * double(mine.size()))]);
		s.subject.p = t.Centre(); s.name = t.name; s.subject.far = std::clamp(t.Radius() * (0.5 + 0.7 * chance(2)), 140.0, 700.0); s.slope = 0.3 + 0.25 * chance(3);
		s.p = {s.subject.p.x, s.subject.p.y, LandAt(w, s.subject.p)};
	} else if (v.what == View::What::Industry) { auto i = w.Money()->industries.find(v.id); if (i != w.Money()->industries.end()) s.name = i->second.name; }
	else if (v.what == View::What::Harbour || v.what == View::What::Airport) { auto i = w.Stops()->all.find(v.id); if (i != w.Stops()->all.end()) s.name = i->second.name; }
	return s;
}

static constexpr double FADE = 0.9, FLIGHT = 1800, CALM_FLIGHT = 700; ///< Seconds for each half of the darkness, and metres up to which it flies.

Tour::Now Tour::Step(double seconds, const World &w, double part)
{
	Now out;
	if (!w.Money()) { out.shot = this->now; return out; }
	seconds = std::clamp(seconds, 0.0, 0.25);
	if (!this->chosen) { this->next = this->Choose(w, this->number); this->chosen = true; }
	/* Nothing to see any more: a depot, a long stop. */
	if (this->scene.subject.kind) {
		const auto m = MovingOf(w, this->scene.subject.kind, this->scene.subject.id);
		this->still = m && !m->inside && m->speed > 1 ? 0 : this->still + seconds;
		if (!m || m->inside || this->still > 9) this->left = std::min(this->left, 0.0);
	}
	this->left -= seconds;
	if (this->left <= 0 && this->blend >= 1) {
		/* It may have moved since it was chosen. */
		if (this->next.subject.kind) { const auto m = MovingOf(w, this->next.subject.kind, this->next.subject.id); if (!m || m->inside) this->next = this->Choose(w, ++this->number); else this->next.p = m->p; }
		this->before = this->scene; this->old = this->chaser; this->old.Leave(); this->from = this->now;
		this->scene = this->next; this->chaser = Chaser(); this->chaser.Begin(this->scene.turn, this->scene.round, this->scene.slope);
		const double far = std::hypot(this->scene.p.x - this->now.at.x, this->scene.p.y - this->now.at.y);
		this->fly = this->started && far < (this->calm ? CALM_FLIGHT : FLIGHT);
		/* The camera itself can go further than what it looks at, when it ends on the other side. So long that it never speeds up by more than about 90 m/s2. */
		const double most = far + std::hypot(this->now.eye.x - this->now.at.x, this->now.eye.y - this->now.at.y) + this->scene.subject.far;
		this->length = this->fly ? std::max(this->calm ? 7 + most / 60 : 5 + far / 300, std::sqrt(5.8 * most / 90)) : 2 * FADE * (this->calm ? 1.6 : 1);
		this->blend = this->started ? 0 : 0.5; // The first scene comes out of the darkness.
		this->left = this->scene.seconds * (this->calm ? 1.25 : 1) + this->length; this->still = 0; this->started = true;
		this->next = this->Choose(w, ++this->number);
		out.begins = true;
	}
	out.name = this->scene.name; out.next = this->next.p;
	const Shot live = this->chaser.Step(seconds, w, this->scene.subject, this->scene.way, part);
	if (this->blend >= 1) { this->now = live; out.shot = live; return out; }
	this->blend = std::min(1.0, this->blend + seconds / this->length);
	if (!this->fly) {
		/* Out in the old scene, in with the new one. */
		if (this->blend < 0.5) { this->now = this->before.seconds > 0 && (this->before.subject.kind || this->before.p.x || this->before.p.y) ? this->old.Step(seconds, w, this->before.subject, this->before.way, part) : this->from; this->now.dark = SmoothStep(0, 0.5, this->blend); }
		else { this->now = live; this->now.dark = std::max(live.dark, 1 - SmoothStep(0.5, 1, this->blend)); }
		out.shot = this->now;
		return out;
	}
	/* A flight: the old scene goes on while it leaves, so that nothing stops suddenly. */
	const double t = this->blend, e = t * t * t * (t * (t * 6 - 15) + 10);
	const bool goes = this->before.p.x || this->before.p.y || this->before.subject.kind;
	const Shot a = goes ? this->old.Step(seconds, w, this->before.subject, this->before.way, part) : this->from;
	Shot f;
	const double far = std::hypot(live.at.x - a.at.x, live.at.y - a.at.y), arch = 4 * e * (1 - e) * std::min(220.0, 25 + far * 0.18);
	f.eye = Mix3(a.eye, live.eye, e); f.eye.z += arch;
	/* Turn the look by direction and distance, not through the point itself, or it would spin where the two cross. */
	auto polar = [](const Shot &s) { const Vec3 d{s.at.x - s.eye.x, s.at.y - s.eye.y, s.at.z - s.eye.z}; const double l = std::max(1.0, std::hypot(d.x, d.y)); return Vec3{std::atan2(d.y, d.x), std::atan2(d.z, l), std::hypot(l, d.z)}; };
	const Vec3 pa = polar(a), pb = polar(live);
	/* Always round the same side, also when the difference grows past half a circle on the way. */
	this->bend = t < 0.02 ? Wrap(pb.x - pa.x) : this->bend + Wrap(pb.x - pa.x - this->bend);
	const double turn = pa.x + this->bend * e, tilt = Lerp(pa.y, pb.y, e) - arch / 700, reach = Lerp(pa.z, pb.z, e);
	/* Above the land that comes, softly. */
	const Vec2 go = (live.eye.XY() - a.eye.XY()) * (1.5 / std::max(1.0, this->length));
	const double under = std::max({LandAt(w, f.eye.XY()), LandAt(w, f.eye.XY() + go * 0.5), LandAt(w, f.eye.XY() + go)});
	if (t < 0.02) { this->floor = LandAt(w, f.eye.XY()); this->rising = 0; }
	Spring(this->floor, this->rising, under, 0, 2.5, seconds);
	/* The land that comes counts no more where the flight ends: there the new scene knows its own height. */
	const double over = this->floor + 6 * std::min(1.0, 4 * t * (1 - t)) - f.eye.z;
	const double lift = (over + std::sqrt(over * over + 16)) / 2 * SmoothStep(0, 0.15, t) * (1 - SmoothStep(0.7, 1, t)); // Begins gently.
	f.eye.z = std::max(f.eye.z + lift, LandAt(w, f.eye.XY()) + 1.6);
	f.at = {f.eye.x + std::cos(turn) * std::cos(tilt) * reach, f.eye.y + std::sin(turn) * std::cos(tilt) * reach, f.eye.z + std::sin(tilt) * reach};
	f.lens = Lerp(a.lens, live.lens, e);
	f.dark = std::max(a.dark * (1 - SmoothStep(0, 0.3, t)), live.dark * SmoothStep(0.7, 1, t));
	this->now = out.shot = f;
	return out;
}

/* ---------------------------------------------------------------- Seeing through */

bool Glass::Catches(Thing thing, Vec2 p) const
{
	if (this->shown[size_t(thing)] < 0.5) return false;
	const bool near = thing == Thing::Trees || thing == Thing::Houses || thing == Thing::Industries;
	return !near || this->radius <= 0 || (p - this->mouse.XY()).Length() > this->radius * 0.6;
}
Glass Fader::Step(double seconds, const Taste &taste, uint32_t held, bool building, Vec3 mouse, double far)
{
	const double k = this->set ? Near(12, std::clamp(seconds, 0.0, 0.25)) : 1;
	for (size_t i = 0; i < this->now.shown.size(); i++) {
		const double to = taste.see[i] == See::Hidden ? 0 : taste.see[i] == See::Glass || held >> i & 1 ? 0.25 : 1;
		double &v = this->now.shown[i];
		v += (to - v) * k;
		if (std::abs(to - v) < 0.01) v = to;
	}
	/* So large on the screen, near and far. */
	const bool on = taste.near_mouse && building;
	const double radius = std::clamp(far * 0.07, 14.0, 90.0);
	this->now.mouse = mouse;
	this->now.radius += ((on || this->now.inside < 0.99 ? radius : 0) - this->now.radius) * (this->now.radius <= 0 ? 1 : k);
	this->now.inside += ((on ? 0.15 : 1) - this->now.inside) * k;
	if (!on && this->now.inside > 0.99) { this->now.inside = 1; this->now.radius = 0; }
	this->set = true;
	return this->now;
}

/* ---------------------------------------------------------------- Pictures */

double Photo::Degrees() const { return this->lens ? 2 * std::atan(18.0 / this->lens) * 360 / TURN : 60; }
double Photo::Shape() const { static constexpr double ALL[] = {0, 16.0 / 9, 3.0 / 2, 1, 9.0 / 16}; return ALL[size_t(this->frame)]; }
/* Filter: 0 one more than half hours, 1 the sky, 2 the lens, 3 metres of focus, 4 blur, 5 frame, 6 times. */
Photo PhotoOf(const Ask &ask)
{
	Photo p;
	if (ask.Filter(0)) p.hour = std::clamp(ask.Filter(0) - 1, 0, 47) / 2.0;
	p.sky = Photo::Sky(std::clamp(ask.Filter(1), 0, int(Photo::Sky::COUNT) - 1));
	p.lens = ask.Filter(2) ? std::clamp(ask.Filter(2), 14, 300) : 0;
	p.focus = std::clamp(ask.Filter(3), 0, 5000);
	if (ask.Filter(4)) p.blur = std::clamp(ask.Filter(4), 1, 10);
	p.frame = Photo::Frame(std::clamp(ask.Filter(5), 0, int(Photo::Frame::COUNT) - 1));
	if (ask.Filter(6)) p.times = std::clamp(ask.Filter(6), 1, 4);
	return p;
}
Weather WeatherFor(const Photo &photo, const Weather &now)
{
	using S = Photo::Sky;
	if (photo.sky == S::World) return now;
	Weather w;
	/* Snow that lies stays, and so do the seasons. */
	w.white = now.white; w.degrees = now.degrees; w.wind = now.wind;
	switch (photo.sky) {
		case S::Clouds: w.clouds = 0.7; break;
		case S::Mist: w.clouds = 0.35; w.mist = 0.85; break;
		case S::Rain: w.clouds = 0.9; w.rain = 0.6; w.wet = 1; break;
		case S::Storm: w.clouds = 1; w.rain = 1; w.thunder = 1; w.wet = 1; break;
		case S::Snow: w.clouds = 0.8; w.snow = 0.7; w.white = std::max(0.8, w.white); w.degrees = std::min(-2.0, w.degrees); break;
		default: w.clouds = 0.12;
	}
	return w;
}
std::vector<Tile> TilesOf(Vec2 half, double metres, int32_t largest)
{
	metres = std::max(0.25, metres); largest = std::max(64, largest);
	const int32_t wide = int32_t(std::lround(half.x * 2 / metres)), tall = int32_t(std::lround(half.y * 2 / metres));
	std::vector<Tile> out;
	for (int32_t y = 0; y < tall; y += largest) for (int32_t x = 0; x < wide; x += largest) {
		Tile t;
		t.x = x; t.y = y; t.wide = std::min(largest, wide - x); t.tall = std::min(largest, tall - y);
		t.low = {-half.x + x * metres, half.y - (y + t.tall) * metres}; t.high = {-half.x + (x + t.wide) * metres, half.y - y * metres};
		out.push_back(t);
	}
	return out;
}
std::string PictureName(const std::string &what, int32_t day, int32_t number)
{
	std::string name;
	for (char c : what) if (uint8_t(c) >= 32 && !std::strchr("<>:\"/\\|?*", c) && name.size() < 60) name += c;
	/* Not half a letter. */
	while (!name.empty() && name.size() >= 60 && (uint8_t(name.back()) & 0xC0) == 0x80) name.pop_back();
	while (!name.empty() && (name.back() == ' ' || name.back() == '.' || uint8_t(name.back()) >= 0xC0)) name.pop_back();
	const rv::Date d = DateOf(day);
	char date[32];
	std::snprintf(date, sizeof date, " %04d-%02d-%02d", int(d.year), int(d.month), int(d.day));
	return "Riverfold" + (name.empty() ? "" : " " + name) + date + (number > 1 ? " " + std::to_string(number) : "") + ".png";
}

/* ---------------------------------------------------------------- Windows */

Ask ViewAt(const Ask &from, Vec2 p, double far) { Ask a = Open(from, Window::View); a.filter = {int32_t(std::lround(p.x * 10)), int32_t(std::lround(p.y * 10)), int32_t(far)}; return a; }
Ask ViewOf(const Ask &from, uint8_t kind, uint32_t id) { Ask a = Open(from, Window::View, id); a.kind = kind; a.tab = int32_t(Way::Beside); return a; }

Sheet MakeView(const World &w, const Ask &ask)
{
	Sheet s;
	s.icon = "Camera"; s.company = ask.company;
	Subject at{ask.kind, ask.about, {ask.Filter(0) / 10.0, ask.Filter(1) / 10.0}, 0};
	const Place here = w.Here();
	std::string name;
	if (at.kind) {
		auto of = [&](const auto &list) { auto u = list.find(at.id); if (u != list.end()) name = u->second.name.empty() ? "Vehicle" : u->second.name; };
		switch (Kind(at.kind)) { case Kind::Train: of(w.Rail()->trains); break; case Kind::Road: of(w.Roads()->vehicles); break; case Kind::Ship: of(w.Fleet()->ships); break; case Kind::Plane: of(w.Air()->planes); break; default: break; }
		if (name.empty()) { s.gone = true; return s; }
	} else {
		double best = 1e18;
		for (const TownSpot &t : here.towns) if (const double d = (t.centre - at.p).Length() - t.radius; d < best) { best = d; name = (d > 200 ? "Near " : "") + t.name; }
		if (name.empty()) name = "View";
	}
	s.title = name;
	const int32_t far = std::clamp(ask.Filter(2) ? ask.Filter(2) : at.kind ? 90 : 200, 20, 3000);
	at.far = far;
	Part view;
	view.kind = Part::Kind::View; view.subject = at; view.way = Way(std::clamp(ask.tab, 0, at.kind ? int(Way::COUNT) - 1 : int(Way::Still)));
	Part tools;
	tools.kind = Part::Kind::Buttons;
	static const char *const ICONS[] = {"Renew", "Locked", "Look", "Next", "Down", "Seen"}, *const TIPS[] = {"Go round it slowly", "Look from one side", "Travel beside it", "Travel behind it", "Look from above", "Ride along, and look ahead"};
	static_assert(std::size(ICONS) == size_t(Way::COUNT) && std::size(TIPS) == size_t(Way::COUNT));
	for (int i = 0; i < (at.kind ? int(Way::COUNT) : 2); i++) { Ask a = ask; a.tab = i; Button b = Press(1 + i, ICONS[i], "", TIPS[i], Go(a)); b.pressed = view.way == Way(i); tools.buttons.push_back(b); }
	const bool ride = view.way == Way::Ride;
	auto zoom = [&](int32_t id, const char *icon, const char *tip, int32_t to) { Ask a = ask.With(2, to); a.from = ask.from; tools.buttons.push_back(Grey(Press(id, icon, "", tip, Go(a)), ride ? "Not while you ride along." : to < 20 ? "It is as near as possible." : to > 3000 ? "It is as far as possible." : "")); };
	zoom(10, "Plus", "Nearer", far * 2 / 3); zoom(11, "Minus", "Further away", far * 3 / 2);
	Act go;
	go.look = Look{at.p, double(far) * 2, at.id, at.kind};
	if (at.kind) if (const auto m = MovingOf(w, at.kind, at.id)) go.look->p = m->p.XY();
	tools.buttons.push_back(Press(12, "Camera", "", at.kind ? "Follow it with the large camera" : "Go there with the large camera", go));
	if (at.kind) { Ask a = Open(ask, Window::Vehicle, at.id); a.kind = at.kind; tools.buttons.push_back(Press(13, "Info", "", "Open the window of this vehicle", Go(a))); }
	Input place;
	place.need = Need::Place; place.question = "Click what you want to look at";
	tools.buttons.push_back(Press(14, "Place", "", "Look at another place", place, [ask](const Given &g) { return Go(ViewAt(ask, g.place)); }));
	Input vehicle;
	vehicle.need = Need::Vehicle; vehicle.question = "Click a vehicle";
	vehicle.text = "kind"; // Given::number says which kind.
	tools.buttons.push_back(Press(15, "Train", "", "Follow a vehicle", vehicle, [ask](const Given &g) { return Go(ViewOf(ask, uint8_t(std::clamp<int64_t>(g.number, 1, 4)), g.id)); }));
	s.parts.push_back(std::move(view));
	s.parts.push_back(std::move(tools));
	return s;
}

Sheet MakePhoto(const World &w, const Ask &ask)
{
	const Photo p = PhotoOf(ask);
	Sheet s;
	s.title = "Photo"; s.icon = "Camera"; s.company = ask.company;
	Part light, camera, take;
	light.kind = camera.kind = take.kind = Part::Kind::Buttons;
	light.title = "Light"; camera.title = "Camera";
	auto number = [&](int32_t id, size_t filter, const char *icon, std::string text, std::string tip, int64_t now, int64_t least, int64_t most, int64_t step, Measure measure, int32_t more = 0) {
		Input in;
		in.need = Need::Number; in.question = tip; in.number = now; in.least = least; in.most = most; in.step = step; in.measure = measure;
		Button b = Press(id, icon, std::move(text), std::move(tip), in, [ask, filter, more](const Given &g) { return Go(ask.With(filter, int32_t(g.number) + more)); });
		b.shape = Shape::Slider;
		return b;
	};
	auto text = [](double hour) { char t[16]; std::snprintf(t, sizeof t, "%d:%02d", int(hour), int(hour * 60 + 0.5) % 60); return std::string(t); };
	light.buttons.push_back(number(1, 0, "Clock", p.hour < 0 ? "Time of now" : text(p.hour), "The time of the day, in half hours", p.hour < 0 ? 24 : int64_t(p.hour * 2), 0, 47, 1, Measure::Count, 1));
	Button back = Press(2, "Undo", "", "The time and the weather of the world", Go(ask.With(0, 0).With(1, 0)));
	light.buttons.push_back(Grey(back, p.hour < 0 && p.sky == Photo::Sky::World ? "It is so already." : ""));
	static const char *const SKIES[] = {"As it is", "Fine", "Clouds", "Mist", "Rain", "Storm", "Snow"}, *const SKY_ICONS[] = {"Game", "Sun", "Cloud", "Fog", "Rain", "Storm", "Snow"};
	auto choice = [&](int32_t id, size_t filter, const char *icon, const std::string &tip, int now, const char *const *names, const char *const *icons, int many) {
		Input in;
		in.need = Need::Pick; in.question = tip;
		for (int i = 0; i < many; i++) { Option o{i, icons ? icons[i] : "", names[i]}; o.now = i == now; in.options.push_back(o); }
		return Press(id, icons ? icons[now] : icon, names[now], tip, in, [ask, filter](const Given &g) { return Go(ask.With(filter, int32_t(g.number))); });
	};
	light.buttons.push_back(choice(3, 1, "", "The weather. Only in this picture", int(p.sky), SKIES, SKY_ICONS, int(Photo::Sky::COUNT)));
	s.parts.push_back(std::move(light));

	static const char *const LENSES[] = {"As usual", "Wide", "Normal", "Portrait", "Far"};
	static constexpr int32_t MM[] = {0, 18, 35, 85, 200};
	int lens = 0;
	for (int i = 0; i < 5; i++) if (MM[i] == p.lens) lens = i;
	Input in;
	in.need = Need::Pick; in.question = "Which lens";
	for (int i = 0; i < 5; i++) { Option o{MM[i], "", LENSES[i]}; o.now = i == lens; in.options.push_back(o); }
	camera.buttons.push_back(Press(10, "Look", LENSES[lens], "The lens. A long one makes the world look like a model", in, [ask](const Given &g) { return Go(ask.With(2, int32_t(g.number))); }));
	static const char *const FRAMES[] = {"Whole screen", "Wide 16:9", "Classic 3:2", "Square", "Tall 9:16"};
	camera.buttons.push_back(choice(11, 5, "Copy", "The shape of the picture", int(p.frame), FRAMES, nullptr, int(Photo::Frame::COUNT)));
	Input focus;
	focus.need = Need::Place; focus.question = "Click what must be sharp";
	const Vec2 eye = ask.eye;
	Button sharp = Press(12, "Goals", p.focus > 0 ? "Sharp at " + Count(int64_t(p.focus)) + " m" : "All sharp", "Choose what must be sharp. The rest becomes soft", focus, [ask, eye](const Given &g) { return Go(ask.With(3, std::max(5, int32_t(g.number ? g.number : std::lround((g.place - eye).Length()))))); });
	sharp.pressed = p.focus > 0;
	camera.buttons.push_back(sharp);
	camera.buttons.push_back(Grey(number(13, 4, "Fog", "Soft: " + std::to_string(p.blur), "How soft the rest is", p.blur, 1, 10, 1, Measure::Count), p.focus > 0 ? "" : "First choose what must be sharp."));
	Button all = Press(14, "Undo", "", "Everything sharp", Go(ask.With(3, 0)));
	camera.buttons.push_back(Grey(all, p.focus > 0 ? "" : "It is so already."));
	s.parts.push_back(std::move(camera));

	take.title = "Picture";
	static const char *const SIZES[] = {"As the screen", "Twice as large", "Three times", "Four times"};
	Input size;
	size.need = Need::Pick; size.question = "How large";
	for (int i = 0; i < 4; i++) { Option o{i + 1, "", SIZES[i]}; o.now = p.times == i + 1; size.options.push_back(o); }
	take.buttons.push_back(Press(20, "Raise", SIZES[p.times - 1], "How wide and high the picture is. A large one takes some seconds", size, [ask](const Given &g) { return Go(ask.With(6, int32_t(g.number))); }));
	auto shoot = [](Shoot what) { Act a; a.shoot = what; return a; };
	Button now = Press(21, "Camera", "Take it", "Take the picture, without windows and names", shoot({Shoot::What::Clean, p.times, 0}));
	now.shape = Shape::Main;
	take.buttons.push_back(now);
	take.buttons.push_back(Press(22, "Copy", "With windows", "Take what is on the screen now", shoot({Shoot::What::Screen, 1, 0})));
	const Vec2 half = w.Map()->Half();
	/* At most 16,384 points wide, which every graphics card can still show. */
	const double metres = std::max(0.5, std::max(half.x, half.y) * 2 / 16384);
	take.buttons.push_back(Press(23, "Map", "Whole map", "The whole land from above, " + Count(std::lround(half.x * 2 / metres)) + " points wide. This takes a while", shoot({Shoot::What::Map, 1, metres})));
	Input name;
	name.need = Need::Text; name.question = "A name for the file"; name.text = "My land"; name.filled = true;
	take.buttons.push_back(Press(24, "Heights", "Heights", "The land as a picture of heights, light is high. New game can make a world of it again", name, [](const Given &g) { Act a; a.keep = Keep{Keep::What::Land, g.text, ""}; return a; }));
	s.parts.push_back(std::move(take));
	return s;
}

Sheet MakeSeeThrough(const World &w, const Ask &ask)
{
	Sheet s;
	if (!ask.taste) { s.gone = true; return s; }
	const Taste now = *ask.taste;
	s.title = "What to see"; s.icon = "Seen"; s.company = ask.company;
	auto like = [](Taste t) { Act a; a.taste = std::move(t); return a; };
	static const char *const NAMES[] = {"Trees", "Houses", "Industries", "Stations", "Bridges", "Wires"}, *const ICONS[] = {"Trees", "House", "Industries", "Station", "Bridge", "Wires"};
	static_assert(std::size(NAMES) == size_t(Thing::COUNT));
	Part list;
	list.kind = Part::Kind::Table;
	list.columns.resize(1);
	list.columns[0].title = "On the land"; list.columns[0].grows = true;
	static const char *const HOW[] = {"Seen", "Fog", "Hidden"}, *const TIPS[] = {"As they are", "See-through", "Not there"};
	for (size_t i = 0; i < std::size(NAMES); i++) {
		Row r;
		r.key = i + 1;
		Cell name = Say(NAMES[i], now.see[i] == See::Solid ? Tone::Normal : Tone::Dim);
		name.icon = ICONS[i];
		r.cells = {name};
		for (int k = 0; k < int(See::COUNT); k++) { Taste t = now; t.see[i] = See(k); Button b = Press(1 + k, HOW[k], "", TIPS[k], like(t)); b.pressed = now.see[i] == See(k); r.buttons.push_back(b); }
		list.rows.push_back(std::move(r));
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));
	Part land;
	land.kind = Part::Kind::Buttons; land.title = "Colours on the land";
	for (size_t i = 0; i < size_t(Wash::COUNT); i++) {
		const WashSpec &spec = SpecOf(Wash(i));
		Taste n = now;
		n.wash = Wash(i);
		Button b = Press(40 + int32_t(i), spec.icon, i ? spec.name : "", spec.tip, like(n));
		b.pressed = i && now.wash == Wash(i);
		if (!i) b = Grey(b, now.wash == Wash::None ? "It is so already." : "");
		land.buttons.push_back(b);
	}
	s.parts.push_back(std::move(land));
	if (now.wash != Wash::None) s.parts.push_back(LegendOf(w, now.wash));
	Part more;
	more.kind = Part::Kind::Buttons;
	Taste t = now;
	t.near_mouse = !t.near_mouse;
	Button mouse = Press(20, "Look", "Near the mouse", "While you build, trees and houses near the mouse fade by themselves", like(t));
	mouse.pressed = now.near_mouse;
	more.buttons.push_back(mouse);
	Taste plain = now;
	plain.see = {}; plain.wash = Wash::None;
	more.buttons.push_back(Grey(Press(21, "Undo", "", "Everything as it is", like(plain)), plain == now ? "It is so already." : ""));
	s.parts.push_back(std::move(more));
	Part tags;
	tags.kind = Part::Kind::Buttons; tags.title = "Names and numbers";
	static const char *const TAGS[] = {"Towns", "Stations", "Waypoints", "Signs", "Money", "Loading"}, *const TAG_ICONS[] = {"Towns", "Station", "Waypoint", "Sign", "Money", "FullLoad"};
	static const char *const TAG_TIPS[] = {"Names of towns", "Names of stations", "Names of waypoints and buoys", "Signs that players placed", "Costs and income that rise from the land", "How full a vehicle is while it loads"};
	static_assert(std::size(TAGS) == size_t(Tag::COUNT));
	for (size_t i = 0; i < std::size(TAGS); i++) { Taste n = now; n.tags[i] = !n.tags[i]; Button b = Press(30 + int32_t(i), TAG_ICONS[i], TAGS[i], TAG_TIPS[i], like(n)); b.pressed = now.tags[i]; tags.buttons.push_back(b); }
	s.parts.push_back(std::move(tags));
	return s;
}

const std::vector<Maker> &CameraWindows()
{
	static const std::vector<Maker> LIST = {{Window::View, "View", MakeView, false}, {Window::Photo, "Photo", MakePhoto, false}, {Window::SeeThrough, "What to see", MakeSeeThrough, false}};
	return LIST;
}

} // namespace rvui
