// Riverfold: how people and animals move. See life.h.
#include "rvart/life.h"
#include "rvart/build.h"
#include "rvart/town.h"
#include "rvart/train.h"
#include "rvart/safe.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
using List = std::vector<Placement>;
void Add(List &out, int piece, const Frame &f, V3 tint = PLAIN, double scale = 1, V3 stretch = {1, 1, 1}) { out.push_back({piece, f, scale, tint, stretch}); }
Random Dice(uint64_t a, uint64_t b, uint64_t c = 0) { Random r(a * 0x9E3779B97F4A7C15ull ^ (b + 1) * 0xC2B2AE3D27D4EB4Full ^ (c + 1) * 0x165667B19E3779F9ull); r.Bits(); return r; }
double Soft(double u) { u = std::clamp(u, 0.0, 1.0); return u * u * (3 - 2 * u); }
bool Near(V3 p, const LifeView &v) { const V3 d = p - v.eye; return Dot(d, d) < v.far * v.far; }

/** A way of `total` metres that begins and ends slowly. */
struct Going { double done, pace; bool over; };
constexpr double START = .5; ///< Seconds.
Going GoneAt(double total, double speed, double t)
{
	const double top = std::min(speed, total / START), whole = total / top + START;
	if (t <= 0) return {0, 0, false};
	if (t >= whole) return {total, 0, true};
	if (t < START) return {top * t * t / (2 * START), t / START * top / speed, false};
	if (t > whole - START) { const double q = whole - t; return {total - top * q * q / (2 * START), q / START * top / speed, false}; }
	return {top * (t - START / 2), top / speed, false};
}

/** Goes from place to place inside a circle and rests between. */
struct Roaming { double x, y, yaw, done, pace, rest, resting; int leg; V3 a, b; double before, now, slot; }; ///< `rest` is 0 to 1 while it rests, and `resting` its seconds so far. `now` of the `slot` seconds from `a` to `b` and its rest there.
template <class F> Roaming Roam(uint64_t seed, uint64_t who, double t, double radius, double speed, double pause, F free)
{
	Random own = Dice(seed, who, 91);
	const double slot = 2 * radius / speed + START + .7 + pause * own.In(.7, 1.3), u = t / slot + own.Unit() * 50;
	const int leg = static_cast<int>(std::floor(u));
	auto place = [&](int n) {
		for (int j = 0; j < 8; j++) { Random r = Dice(seed, who, uint64_t(n) * 16 + j + 200); const double a = r.In(0, 2 * Pi), d = radius * std::sqrt(r.Unit()); if (free(d * std::cos(a), d * std::sin(a))) return V3{d * std::cos(a), d * std::sin(a), 0}; }
		return V3{0, 0, 0};
	};
	const V3 z = place(leg - 1), a = place(leg), b = place(leg + 1);
	const double before = std::atan2(a.y - z.y, a.x - z.x), yaw = Len(b - a) < .05 ? before : std::atan2(b.y - a.y, b.x - a.x), now = (u - leg) * slot, total = Len(b - a);
	const Going g = GoneAt(std::max(total, .01), speed, now - .7);
	const V3 p = Mix(a, b, g.done / std::max(total, .01));
	const double end = .7 + total / std::min(speed, std::max(total, .01) / START) + START;
	return {p.x, p.y, before + std::remainder(yaw - before, 2 * Pi) * Soft(now / .8), g.done, g.pace, g.over ? std::clamp((now - end) / (slot - end), 0.0, 1.0) : 0, g.over ? now - end : 0, leg, a, b, before, now, slot};
}

/* ---- One person. ---- */

constexpr double THIGH = .42, SHIN = .44, SHOULDER = .535, HAND = .58;
enum Hold { Nothing, Bag, Basket, Case, Cane, Pram, Dog, Balloon };
struct Someone { int body; V3 coat, legs; int skin; double size; Hold hold; uint64_t seed; bool skirt; };

V3 CoatOf(Random &r)
{
	constexpr uint32_t ALL[] = {0xB8473A, 0x3F6F9E, 0x4E7F5A, 0xD9A441, 0x7A5AA0, 0x2F4858, 0xC98A5B, 0xE3D6BE, 0x8C3F55, 0x5D8C8A, 0xE08A6A, 0x6B6F76, 0xA8B86A};
	return Rgb(ALL[r.Below(std::size(ALL))]);
}
/** Hands and legs that belong to the face, after the choice of a body. */
void Fit(Someone &p)
{
	constexpr int TONES[] = {0, 0, 0, 1, 1, 1, 2, 0, 0, 1}, MORE[] = {0, 2, 1, 1};
	p.skin = p.body >= piece::BODY_SUIT_A ? MORE[p.body - piece::BODY_SUIT_A] : TONES[p.body - piece::BODY_GENT];
	p.skirt = p.body == piece::BODY_LADY || p.body == piece::BODY_GRANNY || p.body == piece::BODY_GIRL || p.body == piece::BODY_SMART;
	if (p.skirt) p.legs = p.skin ? Rgb(0xC68A62) : Rgb(0xE2AC86);
}
Someone SomeoneOf(uint64_t seed, int year, int age) ///< Age 0 for a child, 1 for a grown person, 2 for either old or grown.
{
	Random r = Dice(seed, 7);
	Someone p{};
	p.seed = seed; p.coat = CoatOf(r); p.size = r.In(.94, 1.04);
	constexpr uint32_t LEGS[] = {0x3C4450, 0x5A4A3A, 0x2F3A4E, 0x6E6250, 0x47525C};
	if (age == 0) { p.body = r.Chance(.5) ? piece::BODY_BOY : piece::BODY_GIRL; p.size = r.In(.60, .76); }
	else {
		constexpr int OLD[] = {piece::BODY_GENT, piece::BODY_LADY, piece::BODY_WORKER, piece::BODY_LADY, piece::BODY_ELDER, piece::BODY_GRANNY, piece::BODY_GENT, piece::BODY_COAT}, NEW[] = {piece::BODY_CASUAL, piece::BODY_COAT, piece::BODY_WORKER, piece::BODY_LADY, piece::BODY_ELDER, piece::BODY_PACK, piece::BODY_PACK, piece::BODY_CASUAL};
		const int pick = r.Below(8);
		p.body = year < 1965 ? OLD[pick] : NEW[pick];
		if (age == 1 && (p.body == piece::BODY_ELDER || p.body == piece::BODY_GRANNY)) p.body = piece::BODY_COAT;
	}
	p.legs = Rgb(LEGS[r.Below(5)]);
	Fit(p);
	const double what = r.Unit();
	if (age == 0) p.hold = what < .12 ? Balloon : Nothing;
	else if (p.body == piece::BODY_ELDER) p.hold = Cane;
	else p.hold = what < .22 ? Bag : what < .34 ? Basket : what < .42 ? Case : Nothing;
	return p;
}

constexpr double NOON = 12;
/** The part of the grown people in a street of offices who work there: most on their way to it and home, and few at night. */
double Clerks(double hour) { return hour < 6 || hour >= 21 ? .15 : hour < 10 || (hour >= 16 && hour < 19) ? .85 : hour < 19 ? .65 : .3; }
/** Clothes of the place, see Folk. The old and children keep theirs. True: somebody from an office. */
bool Dress(Someone &p, const LifeView &v, double hour)
{
	using namespace piece;
	if (v.folk == Folk::City || p.body == BODY_BOY || p.body == BODY_GIRL || p.body == BODY_ELDER || p.body == BODY_GRANNY) return false;
	Random r = Dice(p.seed, 15);
	const bool office = v.folk == Folk::Office, old = v.year < 1965;
	if (r.Unit() > (office ? Clerks(hour) : .75)) return false;
	const int pick = r.Below(4), tone = r.Below(6);
	const bool lady = r.Chance(old ? .3 : .45), coat = v.cold && r.Chance(.4);
	const double what = r.Unit();
	if (office) {
		constexpr uint32_t DARK[] = {0x2E3A52, 0x4A4E57, 0x3A3A42, 0x5A4A40, 0x6E737C, 0x9A7B54}, LIGHT[] = {0xD9C9A6, 0xB9BEC4, 0x7F8FA6, 0xE4DCC8, 0xA89474, 0x4F6078};
		p.body = coat && lady ? BODY_COAT : old ? (lady ? BODY_LADY : BODY_GENT) : lady ? BODY_SMART : BODY_SUIT_A + pick % 2;
		if (v.land != LifeLand::Toy) p.coat = Rgb((v.land == LifeLand::South ? LIGHT : DARK)[tone]);
		p.legs = p.body == BODY_COAT ? Rgb(0x2F3A4E) : p.coat * .9;
		p.hold = what < .5 ? (lady ? Bag : Case) : Nothing;
	} else {
		constexpr uint32_t EARTH[] = {0x7F9A5A, 0xC9A05A, 0x9A6A44, 0xD8CBB0, 0x6F88A0, 0xB5694A}, LEGS[] = {0x5A4A3A, 0x6E6250, 0x3E5170};
		p.body = v.cold ? (coat ? BODY_COAT : BODY_WORKER) : pick < 2 ? BODY_STRAW : pick == 2 ? BODY_WORKER : BODY_LADY;
		if (v.land != LifeLand::Toy) p.coat = Rgb(EARTH[tone]);
		p.legs = Rgb(LEGS[tone % 3]);
		p.hold = what < .35 ? Basket : Nothing;
	}
	Fit(p);
	return office;
}
double HourOf(const LifeView &v, double seconds) { return v.hour && seconds >= 0 ? v.hour(seconds) : NOON; }

/** As at a building site: from 1970 on in bright colours. */
void WorkClothes(Someone &p, int year, Random &r) { p.body = year < 1965 || r.Chance(.6) ? piece::BODY_WORKER : piece::BODY_CASUAL; constexpr uint32_t OLD[] = {0x5D6F86, 0x7A6A52, 0x8A4A3A, 0x5F6B4A}; p.coat = year >= 1970 ? Rgb(r.Chance(.6) ? 0xF08A2C : 0xE6D23A) : Rgb(OLD[r.Below(4)]); p.legs = Rgb(r.Chance(.5) ? 0x3E5170 : 0x5A4A3A); Fit(p); }

Frame ArmOf(const Frame &hip, double k, double swing) { return hip.Moved({-.005, k * .172, SHOULDER}).Rolled(k * .13).Tipped(-swing); }
V3 HandOf(const Frame &arm) { return arm.At({.07, 0, -HAND}); }
Frame Upright(const Frame &f, V3 at) { Frame g; g.o = at; g.x = Norm({f.x.x, f.x.y, 0}); g.y = Cross(g.z, g.x); return g; }

/** Frames keep the size of the person outside, so places are worked out in a frame whose axes have that size. */
Frame Sized(const Frame &f, double size) { Frame g = f; g.x = f.x * size; g.y = f.y * size; g.z = f.z * size; return g; }
Frame Plain(const Frame &f) { Frame g = f; g.x = Norm(f.x); g.y = Norm(f.y); g.z = Norm(f.z); return g; }
struct Doll {
	List &out; const Someone &p;
	void Put(int piece, const Frame &sized, V3 tint) { Add(out, piece, Plain(sized), tint, p.size); }
	void Limb(const Frame &hip, double k, double thigh, double knee) ///< Angles forward of the thigh, and of the knee backwards.
	{
		const Frame a = hip.Moved({0, k * .085, 0}).Tipped(-thigh), b = a.Moved({0, 0, -THIGH}).Tipped(knee);
		this->Put(piece::PERSON_THIGH, a, p.legs); this->Put(piece::PERSON_SHIN, b, p.legs);
	}
	V3 Reach(const Frame &hip, double k, double swing) { const Frame a = ArmOf(hip, k, swing); this->Put(piece::PERSON_ARM_A + p.skin, a, p.coat); return HandOf(a); }
};
/** From the hip down to the lowest part of the shoe, its heel or its toes. */
double Reach(double thigh, double knee) { const double a = thigh - knee; return THIGH * std::cos(thigh) + SHIN * std::cos(a) + std::max(.055 * std::sin(a), -.125 * std::sin(a)); }

struct Mood { double done = 0, pace = 0; bool umbrella = false; double talk = 0; double t = 0; bool pull = false; }; ///< Metres walked and how fast, 0 to 1. `pull`: a hand forward, for a dog or a child.
/** `feet`: on the ground, x where the person goes. Gives the place of the hand at the side of -y. */
V3 Stand(List &out, const Someone &p, const Frame &feet, const Mood &m)
{
	const Frame g = Sized(feet, p.size);
	Doll doll{out, p};
	const double phase = 2 * Pi * m.done / ((p.skirt ? .98 : 1.42) * p.size), wide = (p.skirt ? .28 : .42) * m.pace;
	double thigh[2], knee[2], high = 0;
	for (int i = 0; i < 2; i++) { const double a = phase + i * Pi; thigh[i] = wide * std::sin(a) + .02 * m.pace; knee[i] = m.pace * (.06 + (p.skirt ? .5 : .66) * std::pow(std::max(0.0, std::cos(a)), 1.2)); high = std::max(high, Reach(thigh[i], knee[i])); }
	const double sway = m.pace < .05 ? .012 * std::sin(m.t * .7 + p.seed % 9) : 0;
	const Frame hip = g.Moved({0, 0, high}).Tipped(.03 * m.pace + sway * .5).Rolled(sway);
	doll.Put(p.body, hip, p.coat);
	for (int i = 0; i < 2; i++) doll.Limb(hip, i ? -1 : 1, thigh[i], knee[i]);
	double left = -.55 * m.pace * std::sin(phase), right = -left;
	const double grip = (p.hold == Bag || p.hold == Basket || p.hold == Case) ? .25 : 1;
	if (p.hold == Pram) left = right = .85;
	if (p.hold == Cane) right = .25 + .25 * m.pace * std::sin(phase);
	if (m.talk > 0) { left = m.talk * (.55 + .45 * std::sin(m.t * 2.3)) + .08; right = m.talk * .3 * (1 + std::sin(m.t * 1.7 + 2)) + .05; }
	if (m.umbrella) left = 1.30; else if (p.hold == Balloon) left = .9; else left *= grip;
	if (m.pull) right = .45;
	const V3 hand = doll.Reach(hip, 1, left), other = doll.Reach(hip, -1, right);
	const Frame up = Upright(feet, hand);
	if (m.umbrella) { Random r = Dice(p.seed, 12); constexpr uint32_t ALL[] = {0x2E3440, 0xC0392B, 0x2F6E8E, 0xE0B040, 0x4E7F5A}; Add(out, piece::UMBRELLA, up.Tipped(-.32), Rgb(ALL[r.Below(5)]), p.size); }
	else if (p.hold == Bag || p.hold == Basket || p.hold == Case) Add(out, p.hold == Bag ? piece::HAND_BAG : p.hold == Basket ? piece::HAND_BASKET : piece::HAND_CASE, up.Tipped(-left * .3), PLAIN, p.size);
	else if (p.hold == Balloon) { Random r = Dice(p.seed, 13); constexpr uint32_t ALL[] = {0xD0452F, 0xE8B02E, 0x3F86C0, 0x5FA04E}; Add(out, piece::BALLOON, up.Tipped(-.10 * m.pace + .05 * std::sin(m.t)).Rolled(.05 * std::sin(m.t * 1.3)), Rgb(ALL[r.Below(4)])); }
	if (p.hold == Cane && !m.pull) { const double z = Dot(other - feet.o, feet.z); Add(out, piece::CANE, Upright(feet, other), PLAIN, 1, {1, 1, std::max(.3, z)}); }
	return other;
}

/* ---- Animals on four legs. ---- */

/** Four legs around a body whose middle is at `mid`. `long_leg` is their length. */
void Legs(List &out, int leg, const Frame &mid, double high, double front, double back, double side, double thick, double phase, double swing, V3 tint)
{
	for (int i = 0; i < 4; i++) {
		const bool first = i < 2; const double k = i % 2 ? -1 : 1, a = phase + (i == 0 || i == 3 ? 0 : Pi);
		Add(out, leg, mid.Moved({first ? front : back, k * side, high}).Tipped(-swing * std::sin(a)), tint, 1, {thick, thick, high});
	}
}
void PoseDog(List &out, const Frame &f, uint64_t seed, double done, double pace, double t, double size)
{
	Random r = Dice(seed, 31);
	constexpr uint32_t ALL[] = {0xB07A45, 0x4A3B32, 0xD9C2A0, 0x8A8078, 0xC8602F};
	const V3 tint = Rgb(ALL[r.Below(5)]);
	const bool low = r.Chance(.3);
	const double leg = (low ? .17 : .36) * size, phase = 2 * Pi * done / (leg * 1.9);
	const Frame b = f.Moved({0, 0, leg + .01 * pace * std::abs(std::sin(phase))});
	Add(out, piece::DOG, b, tint, size, {low ? 1.15 : 1, 1, 1});
	const double x = (low ? .30 : .26) * size;
	Add(out, piece::DOG_HEAD, b.Moved({x, 0, .10 * size}).Tipped(pace > .1 ? .05 * std::sin(phase) : .22 * Soft(std::sin(t * .5 + r.In(0, 6)) * 2 - .6) - .05), tint, size);
	Add(out, piece::DOG_TAIL, b.Moved({-x - .02 * size, 0, .09 * size}).Turned(.45 * std::sin(t * 9)), tint, size);
	Legs(out, piece::PAW_LEG, f, leg + .02 * size, x * .78, -x * .80, .085 * size, size * (low ? .32 : .36), phase, .5 * pace, tint);
}

V3 Toy(uint64_t seed) { constexpr uint32_t ALL[] = {0xF2A7C0, 0x9BD3E8, 0xF5D67A, 0xB7E0A0, 0xC9B1EA}; Random r = Dice(seed, 41); return Rgb(ALL[r.Below(5)]); }

/* ---- Birds. ---- */

/** Wings of a bird that flies: `beat` moves them, `lift` is how far they stay up. */
void Wings(List &out, int left, const Frame &f, double high, double angle, V3 tint, double size) { Add(out, left, f.Moved({0, 0, high * size}).Rolled(angle), tint, size); Add(out, left + 1, f.Moved({0, 0, high * size}).Rolled(-angle), tint, size); }
/** Looks along the way from `a` to `b`, and leans into a bend. */
Frame Flying(V3 a, V3 b, V3 c)
{
	Frame f; f.o = b;
	const V3 way = Norm(c - a), bend = (c - b) - (b - a);
	const V3 flat = Norm({way.x, way.y, 0}), left{-flat.y, flat.x, 0};
	const double lean = std::clamp(Dot(bend, left) / std::max(1e-6, Dot(c - a, c - a)) * 34, -.7, .7);
	f.x = Norm({way.x, way.y, way.z * .8}); f.y = Norm(Cross({0, 0, 1}, f.x)); f.z = Cross(f.x, f.y);
	return f.Rolled(-lean);
}

double GroundAt(const SafeFunction<double(double, double)> &g, double x, double y, double level) { return g ? g(x, y) : level; }

struct Spot2 { double s, x; };
/** Place on a line through some corners, which it takes softly. */
Spot2 OnLine(const std::vector<Spot2> &p, const std::vector<double> &upto, double d)
{
	auto at = [&](double q) { q = std::clamp(q, 0.0, upto.back()); size_t i = 1; while (i + 1 < p.size() && upto[i] < q) i++; const double w = (q - upto[i - 1]) / std::max(1e-9, upto[i] - upto[i - 1]); return Spot2{p[i - 1].s + (p[i].s - p[i - 1].s) * w, p[i - 1].x + (p[i].x - p[i - 1].x) * w}; };
	const double soft = std::min({.6, d, upto.back() - d});
	Spot2 all{0, 0};
	for (int i = -3; i <= 3; i++) { const Spot2 q = at(d + soft * i / 3); all.s += q.s / 7; all.x += q.x / 7; }
	return all;
}

enum class Who { One, Pair, Cyclist };
struct Traveller { bool there; Spot2 at, next; double done; double begun = -1, turned = -1; }; ///< `begun`: LifeView::seconds at which they came out of a door. -1: they never leave the street. `turned`: half turns to the left since they went along the line. -1: they look where they go.
/** Where number `i` of a pavement is now. */
Traveller TravelAt(const Pavement &a, int i, double speed, const LifeView &v, bool doors, Who who)
{
	Random r = Dice(a.seed, i, 5);
	const bool pair = who == Who::Pair;
	/* Those who walk up and down all go as fast, at equal distances, so that nobody walks through another. */
	const double start = doors ? r.Unit() * 1000 : 500 + (i + r.In(0, .4)) / std::max(1, a.people), mid = (a.from + a.to) / 2, half = (a.to - a.from) / 2, low = who == Who::Cyclist ? .7 : .2, out = (pair ? .05 : r.In(low, .9)) * half, back = (pair ? .05 : r.In(low, .9)) * half;
	auto lane = [&](bool on) { return on ? mid + out : mid - back; };
	std::vector<Spot2> way;
	auto measure = [&] { std::vector<double> u{0}; for (size_t k = 1; k < way.size(); k++) u.push_back(u.back() + std::hypot(way[k].s - way[k - 1].s, way[k].x - way[k - 1].x)); return u; };
	auto busy = [&](double begin, uint64_t trip) { if (!v.busy) return true; Random q = Dice(a.seed, i, trip + 900); return q.Unit() < v.busy(begin); };
	if (doors) {
		double deep = 0;
		for (const Pavement::Door &d : a.doors) deep = std::max(deep, d.x - a.from);
		const double slot = (a.length + 2 * deep) / speed + r.In(6, 40), u = v.seconds / slot + start;
		const uint64_t trip = static_cast<uint64_t>(std::floor(u));
		auto door = [&](uint64_t n) { Random q = Dice(a.seed, i, n * 2 + 1); return a.doors[q.Below(static_cast<int>(a.doors.size()))]; };
		const Pavement::Door p = door(trip), q = door(trip + 1);
		const double begun = (double(trip) - start) * slot;
		if (std::abs(p.s - q.s) < 1.5 || !busy(begun, trip)) return {};
		const double x = lane(q.s > p.s), done = (u - double(trip)) * slot * speed;
		way = {{p.s, p.x}, {p.s, x}, {q.s, x}, {q.s, q.x}};
		const std::vector<double> upto = measure();
		if (done > upto.back() - .02) return {};
		return {true, OnLine(way, upto, std::max(done, .02)), OnLine(way, upto, std::min(done + .05, upto.back())), done, begun};
	}
	/* Up on one side and down on the other. */
	const double whole = 2 * (a.length - 1) + lane(true) - lane(false) + lane(true) - lane(false), u = v.seconds * speed / whole + start;
	const uint64_t trip = static_cast<uint64_t>(std::floor(u));
	if (!busy((double(trip) - start) * whole / speed, trip)) return {};
	const double done = (u - double(trip)) * whole, m = a.length / 2;
	way = {{m, lane(true)}, {a.length - .5, lane(true)}, {a.length - .5, lane(false)}, {.5, lane(false)}, {.5, lane(true)}, {m, lane(true)}};
	const std::vector<double> upto = measure();
	auto turn = [&](double d) { d = std::fmod(d, whole); return d < .6 || d > whole - .6 ? Spot2{m + (d < .6 ? d : d - whole), lane(true)} : OnLine(way, upto, d); };
	if (who == Who::Cyclist) return {true, turn(done), turn(done + .05), u * whole};
	/* On foot they turn around within some steps, also where the way back lies beside the way there. */
	const double wide = lane(true) - lane(false), first = m - .5 + wide / 2, second = first + a.length - 1 + wide;
	return {true, turn(done), {}, u * whole, -1, Soft((done - first) / 1.8 + .5) + Soft((done - second) / 1.8 + .5)};
}
/** Upright, at a place beside a line, looking where it goes. */
Frame FrameAt(const Pavement &a, const Traveller &w)
{
	const Spot2 at = w.at, next = w.next;
	if (w.turned >= 0) {
		/* The way comes from two places, not from y of the frame: on the other side of a road y may point back. They turn towards the road. */
		const Frame p = a.along(at.s);
		const double s0 = std::max(0.0, at.s - .1), s1 = std::min(a.length, at.s + .1);
		V3 d = a.along(s1).At({at.x, 0, 0}) - a.along(s0).At({at.x, 0, 0}); d.z = 0;
		Frame f; f.o = p.At({at.x, 0, 0}); f.x = Len(d) > 1e-6 ? Norm(d) : Norm({p.y.x, p.y.y, 0}); f.y = Cross(f.z, f.x);
		return f.Turned(Pi * w.turned * (Dot(f.y, p.x) > 0 ? -1 : 1));
	}
	const Frame p = a.along(at.s), q = a.along(next.s);
	const V3 here = p.At({at.x, 0, 0}), there = q.At({next.x, 0, 0});
	Frame f; f.o = here;
	V3 d = there - here; d.z = 0;
	f.x = Len(d) > 1e-6 ? Norm(d) : Norm({p.y.x, p.y.y, 0}); f.y = Cross(f.z, f.x);
	return f;
}

} // namespace

Pavement WalkOn(const WorksWay &way, uint64_t seed)
{
	Pavement out;
	std::vector<double> at{0};
	for (size_t i = 1; i < way.line.size(); i++) at.push_back(at.back() + Len(way.line[i] - way.line[i - 1]));
	if (way.line.size() < 2 || at.back() < 6) return out;
	out.length = at.back(); out.from = -.7; out.to = .7; out.work = true; out.seed = seed;
	out.people = std::clamp(static_cast<int>(out.length / 22), 1, 3);
	out.along = [line = way.line, at = std::move(at)](double s) {
		const size_t i = std::clamp<size_t>(std::upper_bound(at.begin(), at.end(), s) - at.begin(), 1, at.size() - 1);
		const double t = std::clamp((s - at[i - 1]) / std::max(.01, at[i] - at[i - 1]), 0.0, 1.0);
		Frame f; f.o = Mix(line[i - 1], line[i], t);
		V3 d = line[i] - line[i - 1]; d.z = 0;
		if (Len(d) > .001) { f.y = Norm(d); f.x = Cross(f.y, f.z); }
		return f;
	};
	return out;
}

void PoseWalkers(const Pavement &a, const LifeView &v, List &out)
{
	if (a.length < 4 || !a.along) return;
	for (int i = 0; i < a.people; i++) {
		Random r = Dice(a.seed, i, 6);
		const bool doors = a.doors.size() > 1 && r.Chance(.7);
		const double kind = a.work ? 1 : r.Unit(), wide = a.to - a.from;
		Someone p = SomeoneOf(a.seed * 977 + i, v.year, a.work ? 1 : 2);
		if (a.work) { WorkClothes(p, v.year, r); p.hold = r.Chance(.35) ? Pram : p.hold == Bag || p.hold == Basket ? Nothing : p.hold; }
		const bool slow = p.body == piece::BODY_ELDER || p.body == piece::BODY_GRANNY;
		const double speed = !doors ? 1.15 : slow ? r.In(.7, .85) : r.In(1.1, 1.5);
		const Traveller w = TravelAt(a, i, speed, v, doors, kind >= .24 && kind < .50 ? Who::Pair : Who::One);
		if (!w.there) continue;
		const Frame f = FrameAt(a, w);
		if (!Near(f.o, v)) continue;
		const bool clerk = !a.work && Dress(p, v, HourOf(v, w.begun)); // Without prams, dogs and children.
		Mood m; m.done = w.done; m.pace = 1; m.t = v.seconds + i;
		const bool wet = v.rain > .25 && Dice(p.seed, 14).Unit() < .8;
		if (a.work && p.hold == Pram) {
			/* Its wheel stays on a way that goes up or down. */
			const V3 back = a.along(std::max(0.0, w.at.s - 1)).o, ahead = a.along(std::min(a.length, w.at.s + 1)).o;
			const double rise = (ahead.z - back.z) / std::max(.5, std::hypot(ahead.x - back.x, ahead.y - back.y)) * (Dot(f.x, ahead - back) > 0 ? 1 : -1);
			Stand(out, p, f, m); Add(out, piece::BARROW, f.Moved({1.22 * p.size, 0, 1.22 * p.size * rise}).Tipped(-std::atan(rise)), Rgb(0x4E7F5A));
		}
		else if (kind < .10 && !slow && !clerk) {
			/* With a pram. */
			p.hold = Pram; Stand(out, p, f, m); const Frame g = f.Moved({1.02 * p.size, 0, 0}); Add(out, piece::PRAM, g, CoatOf(r));
		} else if (kind < .24 && !slow && !clerk) {
			/* With a dog on a lead. */
			p.hold = Dog; m.pull = true; m.umbrella = wet;
			const V3 hand = Stand(out, p, f, m);
			const double size = r.In(.75, 1.15);
			const Frame g = f.Moved({1.0 + .12 * std::sin(m.t * .6), -.30, 0}).Turned(.12 * std::sin(m.t * .9));
			PoseDog(out, g, p.seed, w.done, 1, m.t, size);
			const V3 neck = g.At({.24 * size, 0, .50 * size}), d = neck - hand;
			Frame l; l.o = hand; l.x = Norm(d); l.y = Norm(Cross({0, 0, 1}, l.x)); l.z = Cross(l.x, l.y);
			Add(out, piece::DOG_LEAD, l, PLAIN, 1, {Len(d), 1, Len(d) * .25});
		} else if (kind < .36 && wide > .9 && !clerk) {
			/* With a child by the hand. */
			if (p.hold == Cane) p.hold = Nothing;
			m.pull = true; m.umbrella = wet;
			Stand(out, p, f, m);
			const Someone c = SomeoneOf(p.seed + 5000, v.year, 0);
			Mood n = m; n.umbrella = false; n.pull = false; n.done = w.done * 1.0 + .3; Someone d = c; d.hold = Nothing;
			Stand(out, d, f.Moved({.12, -.52, 0}), n);
		} else if (kind < .50 && wide > 1.0 && (!clerk || kind >= .24)) {
			/* Two who talk. */
			m.umbrella = wet; Stand(out, p, f, m);
			Someone q = SomeoneOf(p.seed + 7000, v.year, 1);
			if (!a.work) Dress(q, v, HourOf(v, w.begun));
			Mood n = m; n.done += .35; n.umbrella = false;
			Stand(out, q, f.Moved({-.05, -.56, 0}), n);
		} else { m.umbrella = wet; Stand(out, p, f, m); }
	}
}

void PoseCyclists(const Pavement &a, const LifeView &v, List &out)
{
	if (a.length < 12 || !a.along) return;
	for (int i = 0; i < a.people; i++) {
		Random r = Dice(a.seed, i, 8);
		const Traveller w = TravelAt(a, i, 4.6, v, false, Who::Cyclist);
		if (!w.there) continue;
		const Frame f = FrameAt(a, w);
		if (!Near(f.o, v)) continue;
		Someone p = SomeoneOf(a.seed * 733 + i, v.year, 1);
		Dress(p, v, HourOf(v, w.begun));
		if (p.skirt) { p.body = v.year < 1965 ? piece::BODY_COAT : piece::BODY_CASUAL; p.legs = Rgb(0x3C4450); Fit(p); }
		p.size = 1;
		Add(out, piece::CYCLE, f, CoatOf(r));
		for (double x : {-.53, .53}) Add(out, piece::CYCLE_WHEEL, f.Moved({x, 0, .34}).Tipped(w.done / .34));
		/* They pedal, and sometimes let it roll. */
		const double turn = w.done / .34 / 2.6;
		Add(out, piece::CYCLE_CRANK, f.Moved({-.04, 0, .30}).Tipped(turn));
		Doll doll{out, p};
		const Frame hip = f.Moved({-.24, 0, .95});
		for (double k : {-1.0, 1.0}) {
			const double t = turn + (k > 0 ? 0 : Pi), x = -.04 + .17 * std::cos(t) + .24, z = .30 - .17 * std::sin(t) + .03 - .95; // From the hip to the pedal.
			const double d = std::min(std::hypot(x, z), THIGH + SHIN - .002), to = std::atan2(x, -z);
			const double a1 = std::acos(std::clamp((THIGH * THIGH + d * d - SHIN * SHIN) / (2 * THIGH * d), -1.0, 1.0)), bend = Pi - std::acos(std::clamp((THIGH * THIGH + SHIN * SHIN - d * d) / (2 * THIGH * SHIN), -1.0, 1.0));
			doll.Limb(hip, k, to + a1, bend);
		}
		const Frame body = hip.Tipped(.28);
		doll.Put(p.body, body, p.coat);
		for (double k : {-1.0, 1.0}) doll.Reach(body, k, 1.12);
	}
}

void PoseGathering(const Gathering &a, const LifeView &v, List &out)
{
	auto free = [&](double x, double y) { return !a.free || a.free(a.middle.x + x, a.middle.y + y); };
	auto stand = [&](double x, double y, double yaw) { Frame f; f.o = {a.middle.x + x, a.middle.y + y, 0}; f.o.z = GroundAt(a.ground, f.o.x, f.o.y, a.middle.z); return f.Turned(yaw); };
	const double busy = v.busy ? v.busy(v.seconds) : 1;
	int i = 0;
	for (int group = 0; i < a.people; group++) {
		Random r = Dice(a.seed, group, 9);
		const double kind = r.Unit();
		const int size = kind < .45 ? 2 + r.Below(2) : kind < .60 ? 2 : 1, first = i;
		i += size;
		if (r.Unit() > busy) continue;
		const bool wet = v.rain > .25;
		if (kind < .45) {
			/* They stand together and talk. */
			double x = 0, y = 0;
			for (int j = 0; j < 8; j++) { const double t = r.In(0, 2 * Pi), d = a.radius * std::sqrt(r.In(.05, .85)); x = d * std::cos(t); y = d * std::sin(t); if (free(x, y)) break; }
			const double turn = r.In(0, 2 * Pi), wide = size == 2 ? .42 : .55;
			if (!Near(stand(x, y, 0).o, v)) continue;
			for (int j = 0; j < size; j++) {
				const double t = turn + 2 * Pi * j / size;
				Someone p = SomeoneOf(a.seed * 577 + first + j, v.year, 2);
				Dress(p, v, NOON);
				Mood m; m.t = v.seconds + j * 3.1 + group; m.umbrella = wet;
				m.talk = Soft(std::sin(v.seconds * .35 + 2 * Pi * j / size + group) * 2); // One after another.
				Stand(out, p, stand(x + wide * std::cos(t), y + wide * std::sin(t), t + Pi), m);
			}
		} else if (kind < .60) {
			/* Two children with a ball. */
			const double t = r.In(0, 2 * Pi), d = a.radius * std::sqrt(r.In(0, .5)), way = r.In(0, 2 * Pi), room = 1.7;
			double x = d * std::cos(t), y = d * std::sin(t);
			if (!free(x, y)) continue;
			if (!Near(stand(x, y, 0).o, v)) continue;
			const double beat = v.seconds / 1.7 + group * .37, u = beat - std::floor(beat);
			const bool on = static_cast<int64_t>(std::floor(beat)) % 2 == 0;
			for (int j = 0; j < 2; j++) {
				Someone p = SomeoneOf(a.seed * 577 + first + j, v.year, 0); p.hold = Nothing;
				const double k = j ? 1 : -1, yaw = way + (j ? Pi : 0), kick = (on == (j == 0)) ? std::exp(-u * 7) : std::exp(-(1 - u) * 5);
				Mood m; m.t = v.seconds * 2 + j; m.done = .25; m.pace = kick * .9; m.talk = .3;
				Stand(out, p, stand(x + k * room * std::cos(way), y + k * room * std::sin(way), yaw), m);
			}
			const double at = (on ? -1 + 2 * u : 1 - 2 * u) * (room - .32);
			const Frame f = stand(x + at * std::cos(way), y + at * std::sin(way), way);
			Add(out, piece::BALL, f.Moved({0, 0, .11 + .5 * 4 * u * (1 - u) * (group % 2 ? 1 : .15)}).Tipped((on ? at : at) / .11), PLAIN);
		} else {
			Someone p = SomeoneOf(a.seed * 577 + first, v.year, r.Chance(.2) ? 0 : 2);
			Dress(p, v, NOON);
			const bool young = p.body == piece::BODY_BOY || p.body == piece::BODY_GIRL;
			const double speed = young ? 1.9 : p.hold == Cane ? .7 : r.In(.8, 1.1);
			const Roaming w = Roam(a.seed, first, v.seconds, a.radius, speed, young ? 3 : 12, free);
			const Frame f = stand(w.x, w.y, w.yaw);
			if (!Near(f.o, v)) continue;
			Mood m; m.done = w.done; m.pace = w.pace; m.t = v.seconds + first; m.umbrella = wet && !young;
			Stand(out, p, f, m);
		}
	}
}

void PoseSitter(const Frame &seat, uint64_t seed, const LifeView &v, List &out)
{
	if (!Near(seat.o, v)) return;
	Someone p = SomeoneOf(seed * 389 + 3, v.year, 1);
	Dress(p, v, NOON);
	if (p.skirt) { p.body = v.year < 1965 ? piece::BODY_GENT : piece::BODY_CASUAL; p.legs = Rgb(0x47525C); Fit(p); }
	p.size = 1;
	Random r = Dice(seed, 21);
	Doll doll{out, p};
	const double t = v.seconds + r.In(0, 60);
	const Frame hip = seat.Moved({0, 0, .055}), body = hip.Tipped(-.08 + .02 * std::sin(t * .5)).Turned(.12 * std::sin(t * .23));
	doll.Put(p.body, body, p.coat);
	/* Feet on the ground, .45 m below the seat. */
	for (double k : {-1.0, 1.0}) doll.Limb(hip, k, 1.52, 1.47 + .12 * (k > 0) + (r.Chance(.4) ? .06 * Soft(std::sin(t * 5)) : 0));
	const bool reads = r.Chance(.35);
	const V3 a = doll.Reach(body, 1, reads ? 1.0 : .62), b = doll.Reach(body, -1, reads ? 1.0 : .55);
	if (reads) Add(out, piece::NEWSPAPER, Upright(seat, Mix(a, b, .5)).Tipped(-.35));
}

/* ---- People who get on or off, or carry goods. ---- */

namespace {
double LengthOf(const std::vector<V3> &line) { double d = 0; for (size_t i = 1; i < line.size(); i++) d += Len(line[i] - line[i - 1]); return d; }
V3 PlaceOn(const std::vector<V3> &line, double d)
{
	for (size_t i = 1; i < line.size(); i++) { const double l = Len(line[i] - line[i - 1]); if (d <= l) return Mix(line[i - 1], line[i], std::max(0.0, d) / std::max(1e-6, l)); d -= l; }
	return line.back();
}
constexpr double PICK = 1.4; ///< Seconds in which somebody takes something up, or puts it down.
}

V3 ErrandAt(const Errand &e, double seconds) { return e.line.empty() ? V3{} : PlaceOn(e.line, (seconds - e.begun) * e.speed); }

bool PoseErrand(const Errand &e, const LifeView &v, List &out)
{
	const double t = v.seconds - e.begun, total = LengthOf(e.line);
	if (total < .1) return false;
	if (t < 0) return true;
	Someone p = SomeoneOf(e.seed, v.year, e.carry >= 0 ? 1 : 2);
	double d = t * e.speed, way = 1; bool full = false;
	Mood m; m.pace = 1; m.t = v.seconds + double(e.seed % 97);
	if (e.carry >= 0) {
		/* To and fro, with a rest at both ends. */
		const double leg = total / e.speed, u = std::fmod(t, 2 * (leg + PICK));
		full = u < leg; way = u < leg + PICK / 2 || u > 2 * leg + 1.5 * PICK ? 1 : -1;
		d = u < leg ? u * e.speed : u < leg + PICK ? total : std::max(0.0, total - (u - leg - PICK) * e.speed);
		if ((u >= leg && u < leg + PICK) || u > 2 * leg + PICK) m.pace = 0;
		Random r = Dice(e.seed, 6);
		WorkClothes(p, v.year, r); p.hold = full ? Pram : Nothing;
	} else if (d >= total) return false;
	else Dress(p, v, HourOf(v, e.begun));
	m.done = d;
	const V3 here = PlaceOn(e.line, d);
	if (!Near(here, v)) return true;
	/* They look a bit ahead, so that they turn softly at a corner. */
	V3 ahead = PlaceOn(e.line, std::min(total, d + .35)) - PlaceOn(e.line, std::max(0.0, d - .15)); ahead.z = 0;
	Frame f; f.o = here;
	if (Len(ahead) > 1e-4) f.x = Norm(ahead) * way;
	f.y = Cross(f.z, f.x);
	m.umbrella = v.rain > .25 && e.carry < 0 && Dice(p.seed, 14).Unit() < .8;
	Stand(out, p, f, m);
	if (full) Add(out, e.carry, f.Moved({.44 * p.size, 0, .98 * p.size}), e.colour, .5, {.75, .42, 1.1});
	return true;
}

int CarriedOf(Goods g)
{
	switch (g) {
		case Goods::Bags: case Goods::Sacks: return piece::SACK_LOAD;
		case Goods::Crates: case Goods::Safe: case Goods::Stack: return piece::CRATE_LOAD;
		default: return -1;
	}
}

namespace {
constexpr double LANE = .55, DEEP = .45; ///< From the edge: where people walk beside a train, and how far inside it they come and go.
V3 On(const PlatformSite &p, double s, double x) { return p.along(std::clamp(s, 0.0, p.length)).At({x, 0, .01}); }
/** The nearest place where one can cross the middle of a platform. */
double Gap(const PlatformSite &p, const WaitArt &room, double s)
{
	for (double d = 0; d < 7; d += .5) for (double k : {1.0, -1.0}) if (const double q = s + k * d; q > 6.5 && q < p.length - 6.5 && !(room.taken && room.taken(q, 0, .1))) return q;
	return s;
}
}

std::vector<V3> WayOffTrain(const PlatformSite &p, const WaitArt &room, double hall, double s, bool right, uint64_t seed)
{
	Random r = Dice(seed, 77);
	const double half = p.width / 2, k = right ? 1 : -1, lane = k * (half - LANE + r.Around(.12));
	enum { Hall, Up, Down, End }; ///< Down: stairs that go up against the direction of the platform.
	double out = 1e9; int what = End;
	auto offer = [&](double at, int kind) { if (std::abs(at - s) < std::abs(out - s)) { out = at; what = kind; } };
	if (hall >= 0) offer(hall, Hall);
	for (double at : p.stairs) offer(at - .5, Up);
	for (double at : p.stairs_back) offer(at + .5, Down);
	if (what == End) out = s < p.length / 2 ? 6.2 : p.length - 6.2;
	if (what == Hall) out = Gap(p, room, out + r.Around(3));
	std::vector<V3> line{On(p, s, k * (half + DEEP)), On(p, s, lane)};
	const int steps = std::max(1, static_cast<int>(std::abs(out - s) / 6)); // It follows a bend.
	for (int i = 1; i <= steps; i++) line.push_back(On(p, s + (out - s) * i / steps, lane));
	if (what == Hall) line.push_back(On(p, out, -k * (half + 1)));
	else if (what == End) line.push_back(On(p, s < p.length / 2 ? 0 : p.length, lane * .6) - V3{0, 0, PLATFORM_HEIGHT}); // Its ends slope down to the ground.
	else {
		const double to = out + (what == Up ? 1 : -1) * (STAIRS_LENGTH + .5), x = r.Around(.5);
		line.push_back(On(p, out, x)); line.push_back(On(p, to, x) + V3{0, 0, BRIDGE_HEIGHT});
	}
	return line;
}

std::vector<V3> WayToTrain(const PlatformSite &p, double s, bool right, uint64_t seed)
{
	Random r = Dice(seed, 78);
	const double half = p.width / 2, k = right ? 1 : -1, from = std::clamp(s + (r.Chance(.5) ? 1 : -1) * r.In(1.5, 6), 6.5, std::max(6.5, p.length - 6.5));
	return {On(p, from, k * (half - 1.0)), On(p, s + r.Around(.25), k * (half - LANE)), On(p, s, k * (half + DEEP))};
}

std::vector<V3> WayOfGoods(const PlatformSite &p, const WaitArt &room, double s, bool right, uint64_t seed)
{
	Random r = Dice(seed, 79);
	const double half = p.width / 2, k = right ? 1 : -1, at = Gap(p, room, s + r.Around(2.5));
	/* On a platform with one track they stand at its back. */
	const double back = p.left && p.right ? k * std::max(.2, half - 1.9) : -k * std::max(.2, half - 1.75);
	return {On(p, s, k * (half - .22)), On(p, s, k * (half - LANE)), On(p, at, k * (half - LANE)), On(p, at, back)};
}

std::vector<V3> WayOffShip(const DockArt &d, const Frame &f, V3 quay, V3 ship, uint64_t seed)
{
	Random r = Dice(seed, 80);
	/* The way from the land to the quay in BuildDock, which is free of goods and stores. */
	const double strip = d.size == 3 ? -16.9 : -4.9, y = Dot(quay - f.o, f.y), way = 2.2 + r.Around(.5), land = -d.deep + 1;
	const auto on = [&](double x, double s) { return f.At({x, s, .02}); };
	if (strip - land < 14) return {ship, quay, on(land, y)};
	return {ship, quay, on(strip + r.Around(.5), y), on(strip + r.Around(.5), way), on(land, way)};
}
std::vector<V3> WayToShip(const DockArt &d, const Frame &f, V3 quay, V3 ship, uint64_t seed)
{
	std::vector<V3> way = WayOffShip(d, f, quay, ship, seed);
	std::reverse(way.begin(), way.end());
	return way;
}

std::vector<V3> WayOffBay(const Frame &door, V3 ahead, double front, uint64_t seed)
{
	Random r = Dice(seed, 81);
	const double in = .56 + r.Around(.08); // Between the bus and the benches.
	/* Along the island to its head, and over the lane before the bays to the pavement. */
	return {door.At({-.5, 0, .05}), door.At({in, 0, .16}), door.At({in, 0, .16}) + ahead * (front + .8), door.At({in, 0, .02}) + ahead * (front + 3), door.At({in, 0, .14}) + ahead * (front + 11)};
}
std::vector<V3> WayToBay(const Frame &door, V3 ahead, uint64_t seed)
{
	Random r = Dice(seed, 82);
	return {door.At({1.2, 0, .16}) + ahead * (r.Chance(.5) ? r.In(1, 2.6) : -r.In(1, 2.6)), door.At({.62, 0, .16}), door.At({-.5, 0, .05})};
}

void PoseWaiters(std::span<const Placement> waiters, const LifeView &v, int whole, List &out)
{
	int n = 0;
	for (const Placement &w : waiters) {
		n++;
		if (w.piece < 0) continue;
		const uint64_t seed = static_cast<uint64_t>(std::llround(std::abs(w.frame.o.x) * 50)) * 31 + static_cast<uint64_t>(std::llround(std::abs(w.frame.o.y) * 50));
		Someone p = SomeoneOf(seed, v.year, 1);
		p.coat = w.tint;
		Placement q = w;
		if (v.folk != Folk::City) {
			/* From far away they have the coats of the place too, on the simple figure that fits best. */
			const int was = p.body;
			Dress(p, v, NOON);
			q.tint = p.coat;
			if (p.body != was) q.piece = p.skirt ? piece::WAITER_B : v.folk == Folk::Office ? piece::WAITER_A : piece::WAITER_C;
		}
		if (!Near(w.frame.o, v)) { out.push_back(q); continue; }
		Random r = Dice(seed, 83);
		const double t = v.seconds + r.In(0, 90), slow = r.In(.10, .17);
		/* Most of the time they look at the track, and now and then along it or at a neighbour. */
		const double turn = (r.Chance(.5) ? 1 : -1) * r.In(.4, .9) * (Soft(std::sin(t * slow) * 5 - 2) - Soft(std::sin(t * slow * 1.31 + 2) * 5 - 2.5));
		if (n % 4 == 1 && whole > 0) {
			whole--;
			p.size = w.scale;
			Mood m; m.t = t; m.umbrella = v.rain > .25;
			m.talk = m.umbrella ? 0 : .8 * Soft(std::sin(t * .21) * 4 - 2.2);
			Stand(out, p, w.frame.Turned(turn), m);
			continue;
		}
		const double lean = .022 * std::sin(t * .55);
		q.frame = w.frame.Turned(turn).Rolled(lean).Tipped(.012 * std::sin(t * .37));
		out.push_back(q);
	}
}

/* ---- People who work, or who cheer. See build.h. ---- */

void PoseCrew(std::span<const Crew> crew, bool coats, uint64_t seed, const LifeView &v, List &out)
{
	int n = 0;
	for (const Crew &c : crew) {
		const uint64_t who = seed * 641 + n++;
		if (!Near(c.at.o, v)) continue;
		Random r = Dice(who, 23);
		Someone p = SomeoneOf(who, v.year, !coats && c.doing < Doing::Drum && r.Chance(.22) ? 0 : 1);
		p.hold = Nothing;
		if (coats) WorkClothes(p, v.year, r);
		if (c.doing == Doing::Drum || c.doing == Doing::Blow) { if (p.skirt || p.body == piece::BODY_WORKER) p.body = piece::BODY_GENT; p.coat = Rgb(0xB8352F); p.legs = Rgb(0x2F3A4E); Fit(p); }
		const double t = v.seconds + r.In(0, 60);
		/* How far the body bends, and both arms forward. */
		double bend = 0, left = .1, right = .1, hop = 0, turn = 0;
		const double beat = std::sin(t * 5.2);
		switch (c.doing) {
			case Doing::Hammer: { const double u = t * 1.15 - std::floor(t * 1.15); right = u < .7 ? 1.0 + 1.1 * Soft(u / .7) : 2.1 - 1.1 * Soft((u - .7) / .14); left = .95; bend = .10; break; }
			case Doing::Shovel: { const double u = t / 3.2 - std::floor(t / 3.2), up = Soft(u / .35) - Soft((u - .6) / .3); bend = .42 - .30 * up; left = 1.05 + .15 * up; right = .55 + .35 * up; turn = .5 * up; break; }
			case Doing::Sweep: left = .80 + .12 * beat; right = .45 - .12 * beat; bend = .16; turn = .16 * beat; break;
			case Doing::Point: { const double u = Soft(std::sin(t * .6) * 3); right = .1 + 1.45 * u; left = .15; turn = .25 * std::sin(t * .3); break; }
			case Doing::Look: left = right = .75; turn = .35 * std::sin(t * .4); break; // With a drawing.
			case Doing::Cheer: { const double joy = .5 + .5 * std::sin(t * .8); left = 2.5 + .30 * std::sin(t * 7); right = 2.5 + .30 * std::sin(t * 7 + 1); hop = joy > .55 ? .10 * std::abs(std::sin(t * 6)) : 0; break; }
			case Doing::Wave: right = 2.55 + .22 * std::sin(t * 6.5); break;
			case Doing::Drum: left = .75 + .18 * std::sin(t * 9); right = .75 - .18 * std::sin(t * 9); break;
			case Doing::Blow: right = 1.75 + .03 * beat; left = .15; bend = -.10; break;
			default: break;
		}
		const Frame g = Sized(c.at.Moved({0, 0, hop}).Turned(turn), p.size);
		Doll doll{out, p};
		/* The feet stay below: the hips go back when somebody bends. */
		const double lean = std::max(0.0, bend) * .35, foot = std::max(Reach(lean, lean), Reach(0, 0));
		const Frame legs = g.Moved({-.06 * bend, 0, foot}), hip = legs.Tipped(bend);
		doll.Put(p.body, hip, p.coat);
		for (double k : {1.0, -1.0}) doll.Limb(legs, k, .05 * k * (c.doing <= Doing::Sweep), .02);
		const V3 a = doll.Reach(hip, 1, left), b = doll.Reach(hip, -1, right);
		/** A tool whose x points along `way`. */
		auto tool = [&](int what, V3 at, V3 way, V3 tint = PLAIN) { Frame f; f.o = at; f.x = Norm(way); f.y = Norm(Cross(g.z, f.x)); if (Len(Cross(Norm(g.z), f.x)) < .05) f.y = Norm(g.y); f.z = Cross(f.x, f.y); Add(out, what, f, tint); };
		const V3 x = Norm(g.x), z = Norm(g.z), y = Norm(g.y);
		switch (c.doing) {
			case Doing::Hammer: tool(piece::HAMMER, b, x * std::cos(1.9 - right) + z * std::sin(right - 1.0) * 1.0 + x * .2); break;
			case Doing::Shovel: tool(piece::SHOVEL, Mix(a, b, .35), a - b + x * .05 - z * .12); break;
			case Doing::Sweep: tool(piece::BROOM, a, x * .55 - z * .95); break;
			case Doing::Look: Add(out, piece::NEWSPAPER, Upright(g, Mix(a, b, .5)).Tipped(-.6)); break;
			case Doing::Wave: { Frame f = Plain(g); f.o = b; constexpr uint32_t ALL[] = {0xD8503C, 0x3F7FB0, 0xE9B23C, 0x5FA04E}; Add(out, piece::HAND_FLAG, f.Rolled(-.3 * std::sin(t * 6.5)), Rgb(ALL[r.Below(4)])); break; }
			case Doing::Drum: Add(out, piece::DRUM, Plain(g), Rgb(0x2F6B9E)); tool(piece::DRUM_STICK, a, x * .8 - y * .35 - z * .15); tool(piece::DRUM_STICK, b, x * .8 + y * .35 - z * .15); break;
			case Doing::Blow: tool(piece::TRUMPET, b + z * .04, x + z * .12); break;
			default: break;
		}
	}
}

/* ---- Animals. ---- */

namespace {

constexpr double RUN = 7.5, FLIGHT = 18, LAG = .09; ///< Deer in m/s. Seconds of one flight of pigeons, and between one bird and the next.

/** Where one of the pigeons is while the flock doesn't fly. */
Frame Resting(const Herd &h, const Nerves &n, int turn, int i, double *done = nullptr, double *pause = nullptr)
{
	Random r = Dice(h.seed, i, 60);
	if (turn % 2 && !n.seats.empty()) { Frame f; f.o = n.seats[i % n.seats.size()]; return f.Turned(r.In(0, 2 * Pi) + .5 * std::sin(n.now * .21 + i * 2)); }
	const Roaming w = Roam(h.seed, i, n.clock, h.radius, .45, 2.5, [&](double x, double y) { return !h.free || h.free(h.middle.x + x, h.middle.y + y); });
	if (done) *done = w.done;
	if (pause) *pause = w.resting;
	Frame f; f.o = {h.middle.x + w.x, h.middle.y + w.y, 0}; f.o.z = GroundAt(h.ground, f.o.x, f.o.y, h.middle.z);
	return f.Turned(w.yaw);
}
/** Up from where they sat, two rounds close together above the roofs, and down again. */
V3 InFlight(const Herd &h, const Nerves &n, int i, V3 from, V3 to, double q)
{
	Random r = Dice(h.seed, i, 61), g = Dice(h.seed, n.turn, 62);
	const double lift = Soft(q / 3.4) * Soft((FLIGHT - q) / 3.8), way = g.In(0, 2 * Pi), turn = g.Chance(.5) ? 1 : -1, wide = g.In(14, 18), a = 4 * Pi * Soft(q / FLIGHT);
	const double x = r.Around(3.4), y = r.Around(3.4), z = r.Around(1.3);
	const V3 own = V3{x + .5 * std::sin(q * 1.1 + i), y + .5 * std::sin(q * 1.3 + i * 2), 0} * lift;
	const double lx = wide * std::sin(a), ly = turn * wide * (1 - std::cos(a));
	V3 p = Mix(from, to, Soft((q - 3) / (FLIGHT - 6))) + own + V3{lx * std::cos(way) - ly * std::sin(way), lx * std::sin(way) + ly * std::cos(way), 0};
	p.z += (h.middle.z + (h.high > 0 ? h.high : 15) + z + 1.6 * std::sin(a * 1.5) - p.z) * lift;
	return p;
}

/* ---- Deer. ---- */

/**
 * The way of one deer: it turns on the spot as far as it must, goes on in a bend, and turns again at the end.
 * Everything is measured in metres that its feet go, also while it turns, so that each foot knows where it will stand.
 */
struct Way {
	V3 a, b, m, e; double start, first, last, end, turn, length, back; std::array<double, 33> far{};
	Way(V3 from, V3 to, double looks, double ends) : a(from), b(to), start(looks), end(ends)
	{
		const V3 d = b - a; const double total = std::hypot(d.x, d.y), way = total < .05 ? start : std::atan2(d.y, d.x), bend = std::min(.9, total * .5), pull = std::min(total * .8, 7.0);
		first = way + std::clamp(std::remainder(start - way, 2 * Pi), -bend, bend); last = way + std::clamp(std::remainder(end - way, 2 * Pi), -bend, bend);
		m = V3{std::cos(first), std::sin(first), 0} * pull; e = V3{std::cos(last), std::sin(last), 0} * pull;
		for (size_t k = 1; k < far.size(); k++) far[k] = far[k - 1] + Len(On(double(k) / (far.size() - 1)) - On(double(k - 1) / (far.size() - 1)));
		turn = .65 * std::abs(std::remainder(first - start, 2 * Pi)); length = far.back(); back = .65 * std::abs(std::remainder(end - last, 2 * Pi));
	}
	V3 On(double u) const { const double u2 = u * u, u3 = u2 * u; return a * (2 * u3 - 3 * u2 + 1) + m * (u3 - 2 * u2 + u) + b * (3 * u2 - 2 * u3) + e * (u3 - u2); }
	double Whole() const { return turn + length + back; }
	struct Place { V3 at; double yaw; };
	Place At(double s) const
	{
		if (s < turn) return {a, start + std::remainder(first - start, 2 * Pi) * std::max(0.0, s / turn)};
		if (s >= turn + length) return {b, last + std::remainder(end - last, 2 * Pi) * (back > 0 ? std::min(1.0, (s - turn - length) / back) : 1)};
		size_t k = 1; while (k + 1 < far.size() && far[k] < s - turn) k++;
		const double u = std::clamp((k - 1 + (s - turn - far[k - 1]) / std::max(1e-6, far[k] - far[k - 1])) / (far.size() - 1), 0.0, 1.0), u2 = u * u; const V3 d = (b - a) * (6 * u - 6 * u2) + m * (3 * u2 - 4 * u + 1) + e * (3 * u2 - 2 * u);
		return {On(u), std::atan2(d.y, d.x)};
	}
};
/** `done` metres of that way. After it the feet still come to rest: `steps` goes a little farther. */
struct Walk { Way way; double done, steps, pace, rest, resting; int leg; };
constexpr double STRIDE = .90, LEAP = 2.6, WALKS = .9; ///< Metres of a deer of size 1, and m/s.
template <class F> Walk Wander(uint64_t seed, uint64_t who, double t, double radius, double size, F free)
{
	const Roaming w = Roam(seed, who, t, radius, WALKS, 28, free);
	const Way way(w.a, w.b, w.before, std::atan2(w.b.y - w.a.y, w.b.x - w.a.x)); // Also for the shortest step: the next way begins with this direction.
	const double whole = way.Whole(), total = std::max(.01, whole), end = .7 + total / std::min(WALKS, total / START) + START, resting = std::max(0.0, w.now - end);
	const Going g = GoneAt(total, WALKS, w.now - .7); const double done = std::min(g.done, whole);
	return {way, done, done + STRIDE * size * std::min(1.0, resting / .6), g.pace, std::clamp(resting / (w.slot - end), 0.0, 1.0), resting, w.leg};
}

/** One foot: where it stands or swings on its way, seen from the world, and how high it is above the land. */
struct Foot { V3 at; double up = 0; };
struct Gait { double stride, duty, lift; double phase[4]; };
/* Left fore, right fore, left hind, right hind. A walk has four beats; when they run, both hind legs push off and both forelegs land. */
constexpr Gait STEPPING{STRIDE, .62, .085, {.75, .25, .0, .5}}, LEAPING{LEAP, .24, .30, {.50, .42, .0, .93}};
constexpr double HOME[4][2] = {{.285, .078}, {.285, -.078}, {-.425, .088}, {-.425, -.088}}, REST[] = {.05, -.03, .05, -.04}; ///< Below the body. Nobody stands quite straight.
/**
 * A foot stands still on one place of the way, and swings to the next. Nothing is before `low` or beyond `high`: there the deer stands.
 * When it stops halfway at `done`, `fresh` goes from 0 to 1 while the feet that had just left the ground come back to it. The others land where they were going.
 */
Foot FootOn(const Way &way, const Gait &g, int k, double size, double done, double steps, double low, double high, double fresh = 1)
{
	const double stride = g.stride * size, u = steps / stride - g.phase[k], was = std::floor(done / stride - g.phase[k] + (1 - g.duty) / 2), n = std::floor(u), lifts = std::max((n + g.duty + g.phase[k]) * stride, low), swing = (steps - lifts) / std::max((n + 1 + g.phase[k]) * stride - lifts, 1e-9);
	auto stand = [&](double s) { const bool rests = s <= low || s == high || s >= way.Whole(); const Way::Place p = way.At(std::clamp(s, low, way.Whole())); const double x = (HOME[k][0] + (rests ? REST[k] : 0)) * size, y = HOME[k][1] * size, c = std::cos(p.yaw), q = std::sin(p.yaw); return V3{p.at.x + x * c - y * q, p.at.y + x * q + y * c, 0}; };
	auto plant = [&](double j) { const double s = (j + g.duty / 2 + g.phase[k]) * stride; const V3 own = stand((j + g.phase[k]) * stride <= low ? low : j <= was ? s : std::min(s, high)); return j <= was || fresh >= 1 ? own : Mix(stand(s), own, fresh); };
	const V3 a = plant(n); if (swing <= 0 || steps <= low) return {a, 0};
	const V3 b = plant(n + 1); return {Mix(a, b, .5 - .5 * std::cos(Pi * swing)), g.lift * size * std::sin(Pi * swing) * (1.25 - .5 * swing) * std::min(1.0, Len(b - a) / (.12 * stride))};
}

constexpr double DEER_HIGH = .78; ///< The middle of its body.

/** `ground`: how much higher the land is at a place seen from below its body. Both in metres of a deer of size 1. */
template <class F> void PoseDeer(List &out, const Deer &d, const std::array<Foot, 4> &feet, F ground)
{
	const Frame &f = d.at; const V3 tint = d.tint; const double size = d.size, step = d.walked / STRIDE, leap = d.walked / LEAP;
	const double front = ground(.30, 0), back = ground(-.36, 0), slope = std::atan2(front - back, .66), nose = ground(1.0, 0) - (front + back) / 2 - slope * .5;
	const double pitch = slope - .075 * d.graze + d.runs * .15 * std::sin(2 * Pi * leap + .1) + d.walks * .010 * std::sin(4 * Pi * step);
	const V3 mid{0, 0, DEER_HIGH + (front + back) / 2 - .025 * d.graze + d.runs * (.05 - .085 * std::cos(4 * Pi * (leap - .13))) - d.walks * (.012 + .010 * std::cos(4 * Pi * step))};
	auto part = [&](double x, double y, double z) { return V3{x * std::cos(pitch) - z * std::sin(pitch), y, mid.z + x * std::sin(pitch) + z * std::cos(pitch)}; };
	Add(out, piece::DEER, f.Moved(mid * size).Tipped(-pitch).Rolled(.018 * d.walks * std::sin(2 * Pi * step)), tint, size);
	/* A piece that hangs down from one joint to the next. */
	auto bone = [&](int piece, V3 a, V3 b, double long_, double thick) { Frame g; g.o = f.At(a * size); g.z = Norm(f.Way(a - b)); g.y = Norm(Cross(g.z, f.x)); g.x = Cross(g.y, g.z); Add(out, piece, g, tint, size, {thick, thick, Len(b - a) / long_}); };
	for (int k = 0; k < 4; k++) {
		const bool fore = k < 2; const V3 way = feet[k].at - f.o;
		V3 to{Dot(way, f.x) / size, Dot(way, f.y) / size, 0}; to.z = ground(to.x, to.y) + feet[k].up / size;
		const double x = std::clamp(to.x - HOME[k][0], -.6, .6);
		const V3 joint = part((fore ? .285 : -.345) + (fore ? .32 : .16) * x, HOME[k][1], fore ? .015 : .045);
		/* The knee bends to the front, and the hock to the back. */
		const double upper = fore ? .40 : .42, lower = .40; double far = Len(to - joint);
		if (const double most = (upper + lower) * .998; far > most) { to = joint + (to - joint) * (most / far); far = most; }
		const double on = (upper * upper - lower * lower + far * far) / (2 * far), off = std::sqrt(std::max(0.0, upper * upper - on * on)) * (fore ? 1 : -1); const V3 way_ = (to - joint) * (1 / far), knee = joint + way_ * on + Norm(V3{-way_.z, 0, way_.x}) * off;
		bone(fore ? piece::DEER_ARM : piece::DEER_THIGH, joint, knee, upper, 1);
		bone(piece::DEER_SHIN, knee, to, lower, fore ? 1 : 1.06);
	}
	/* The neck bends over its whole length: up while they look, forward while they walk, and down to the grass. */
	constexpr double STAND[] = {.66, .98, 1.22, -.38}, STEPS[] = {.52, .74, .88, -.42}, LEAPS[] = {.60, .74, .84, -.20}, LOOKS[] = {.84, 1.19, 1.40, -.14}, EATS[] = {-.84, -1.12, -1.01, -1.19};
	const double nod = d.walks * .045 * std::sin(4 * Pi * step + .8) - d.runs * .10 * std::sin(2 * Pi * leap + .4), graze = d.graze, chews = graze * .05 * std::sin(d.seconds * 3.1);
	auto angle = [&](int k) { const double calm = STAND[k] + (LOOKS[k] - STAND[k]) * d.watch, goes = calm + (STEPS[k] - calm) * d.walks * (1 - d.watch * .6), runs = goes + (LEAPS[k] - goes) * d.runs; return runs + (EATS[k] - runs) * graze + pitch * .4 * (1 - graze) + nod + graze * std::clamp(nose, -.25, .25) * 1.3; };
	const double thick = (d.stag ? 1.16 : 1) * (d.young ? .92 : 1); double shrink = 1;
	Frame at = f.Moved(part(.385, 0, .055) * size);
	for (int k = 0; k < 3; k++) {
		const Frame neck = at.Turned(d.turn * (k + 1) / 4).Tipped(-angle(k));
		Add(out, piece::DEER_NECK, neck, tint, size, {1, shrink * thick, shrink * thick});
		at.o = neck.At({.19 * size, 0, 0}); shrink *= .80;
	}
	Add(out, d.stag ? piece::STAG_HEAD : piece::DEER_HEAD, at.Turned(d.turn).Tipped(-angle(3) - chews), tint, d.young ? size * 1.05 : size * .92);
}

} // namespace

void Stir(const Herd &h, Nerves &n, std::span<const Threat> threats, std::span<const V3> seats, double now, bool calm)
{
	const double dt = now - n.now;
	n.now = now;
	if (!n.on) { n.on = true; n.clock = now; n.from = n.to = h.middle; n.begun = now - FLIGHT - Dice(h.seed, 64).In(0, 60); }
	else if (dt < 0 || dt > 5) { n.begun = std::min(n.begun, now - FLIGHT - 20); n.from = n.to; }
	const bool deer = h.kind == Animal::Deer, moves = now < n.begun + (deer ? n.lasts : FLIGHT + h.count * LAG);
	if (!moves) { n.clock += std::clamp(dt, 0.0, 5.0) * (deer ? Soft((now - n.begun - n.lasts) / .8) : 1); n.from = n.to; }
	const V3 here = deer ? n.to : h.middle;
	const Threat *worst = nullptr; double close = 1e9; ///< Metres from the edge of what it frightens.
	for (const Threat &t : threats) if (const double d = std::hypot(t.at.x - here.x, t.at.y - here.y) - h.radius * (deer ? .5 : 1) - t.reach; d < close) { close = d; worst = &t; }
	if (!deer) {
		const bool up = n.turn % 2 != 0;
		const double sat = now - n.begun - FLIGHT - h.count * LAG;
		if (moves || (calm && (up || seats.empty()))) return;
		if (!calm && !(close < 0 && !up && sat > 14) && sat < Dice(h.seed, n.turn, 65).In(up ? 18 : 40, up ? 36 : 80)) return;
		if (!up) n.seats.assign(seats.begin(), seats.end());
		n.turn += !up && n.seats.empty() ? 2 : 1; n.begun = now;
		return;
	}
	const bool sees = worst != nullptr && close < 30;
	if (sees) n.look = worst->at;
	n.watch = std::clamp(n.watch + std::clamp(dt, 0.0, .1) * (sees || moves ? 2.5 : -.4), 0.0, 1.0);
	const auto open = [&](V3 p) { return !h.free || h.free(p.x, p.y); };
	if (moves || (close > 0 && open(here))) return;
	/* To a place that is farther away, best among trees, over open land all the way. */
	double best = -1e9;
	const double turn = Dice(h.seed, 66).In(0, .4);
	for (int k = 0; k < 16; k++) for (double far : {54.0, 40.0, 28.0}) {
		const double a = turn + k * Pi / 8; const V3 way{std::cos(a), std::sin(a), 0}, side{-way.y, way.x, 0}, p = here + way * far;
		bool fits = true;
		for (double s = 4; s <= far && fits; s += 4) for (double w : {-.5, 0.0, .5}) fits = fits && open(here + way * s + side * (w * h.radius));
		for (int j = 0; j < 8 && fits; j++) fits = open(p + V3{std::cos(j * Pi / 4), std::sin(j * Pi / 4), 0} * (h.radius * .7));
		if (!fits) continue;
		double room = 200;
		for (const Threat &t : threats) room = std::min(room, std::hypot(t.at.x - p.x, t.at.y - p.y) - t.reach);
		const double worth = std::min(room, 60.0) / 40 + (h.cover ? h.cover(p.x, p.y) : 0) + (worst ? .8 * Dot(Norm(V3{here.x - worst->at.x, here.y - worst->at.y, 0}), way) : 0);
		if (room > 0 && worth > best) { best = worth; n.to = p; }
	}
	if (best < -1e8) return;
	n.from = here; n.begun = now; n.held = n.clock; n.lasts = (Len(n.to - n.from) + 2 * h.radius) * 1.1 / RUN + START + 4.3;
}

bool ToEdge(Herd &h, V3 low, double size)
{
	if (!h.cover) return false;
	Random r = Dice(h.seed, 67);
	double best = .15; V3 at;
	for (int k = 0; k < 40; k++) {
		const double x = r.In(.16, .84), y = r.In(.16, .84);
		const V3 p = low + V3{x * size, y * size, 0};
		double near = 0; bool open = !h.free || h.free(p.x, p.y);
		for (int j = 0; j < 8 && open; j++) { const V3 d{std::cos(j * Pi / 4), std::sin(j * Pi / 4), 0}, q = p + d * 22, e = p + d * h.radius; near = std::max(near, h.cover(q.x, q.y)); open = !h.free || h.free(e.x, e.y); }
		if (const double worth = near - 1.4 * h.cover(p.x, p.y); open && worth > best) { best = worth; at = p; }
	}
	if (best <= .15) return false;
	h.middle.x = at.x; h.middle.y = at.y;
	return true;
}

void PoseFollowers(const Wake &w, const LifeView &v, List &out)
{
	const double t = v.seconds, sails = Soft(w.speed / 7), side = w.length * .5;
	for (int i = 0; i < w.count; i++) {
		Random r = Dice(w.seed, i, 70);
		const double a = r.In(0, 2 * Pi), b = r.In(0, 2 * Pi), back = r.In(3, 17), wide = r.In(4, 9), up = r.In(3, 8), slow = r.In(.8, 1.2), ring = r.In(9, 16) + side * .4;
		/* Seen from the ship, which moves on while they do. */
		auto way = [&](double q) {
			const V3 behind{-side - back - 3 * std::sin(q * .37 * slow + b), wide * std::sin(q * .29 * slow + a), w.height + up + 1.8 * std::sin(q * .53 * slow + b)};
			const double p = a + q * 6.5 / ring * (i % 3 ? 1 : -1); const V3 round{ring * std::cos(p), ring * .8 * std::sin(p), w.height + 5 + up * .8 + 1.5 * std::sin(p * 1.7 + b)};
			V3 at = w.ship.o; const V3 d = Mix(round, behind, sails);
			at = at + V3{w.ship.x.x, w.ship.x.y, 0} * (d.x + w.speed * (q - t)) + V3{w.ship.y.x, w.ship.y.y, 0} * d.y; at.z += d.z;
			return at;
		};
		const V3 p = way(t); const double far = Len(p - v.eye);
		if (far >= v.far) continue;
		const double size = w.size * w.show * Soft((v.far - far) / (.12 * v.far));
		if (size < .02) continue;
		const Frame f = Flying(way(t - .15), p, way(t + .15));
		const double works = Soft(.35 + 1.4 * std::sin(t * .7 + a)), angle = .14 + works * .5 * std::sin(t * 10.5 + a);
		Add(out, piece::SEAGULL, f, PLAIN, size); Wings(out, piece::SEAGULL_WING_L, f, .03, angle, PLAIN, size);
	}
}

void PoseAnimals(const Herd &h, const LifeView &v, List &out, const Nerves *n, std::vector<Deer> *deer)
{
	auto free = [&](double x, double y) { return !h.free || h.free(h.middle.x + x, h.middle.y + y); };
	auto stand = [&](double x, double y, double yaw) { Frame f; f.o = {h.middle.x + x, h.middle.y + y, 0}; f.o.z = GroundAt(h.ground, f.o.x, f.o.y, h.middle.z); return f.Turned(yaw); };
	const bool toy = h.land == LifeLand::Toy;
	const double t = v.seconds;
	for (int i = 0; i < h.count; i++) {
		Random r = Dice(h.seed, i, 50);
		const uint64_t own = h.seed * 131 + i;
		const double shift = r.In(0, 100);
		const size_t first = out.size();
		switch (h.kind) {
			case Animal::Deer: {
				const bool stag = i == 0, young = h.young && i > 1 && r.Chance(.35);
				const double size = young ? .64 : stag ? 1.08 : r.In(.92, 1.0);
				/* While they run, each goes from its place in the old herd to its place in the new one. */
				const double since = n ? n->now - n->begun - n->lasts : 1e9;
				const bool runs = since < 0;
				const double real = size * h.size;
				/* Each has a round piece of the meadow of its own, so that nobody walks through another. It lies nearer to the middle where the land is not free. */
				const double half = h.count > 1 ? std::sin(Pi / h.count) : 1, wide = h.radius * half / (1 + half), aim = 2 * Pi * (i + Dice(h.seed, 67).Unit()) / h.count;
				auto roam = [&](V3 middle, double clock) {
					V3 patch = h.count > 1 ? V3{std::cos(aim), std::sin(aim), 0} * (h.radius - wide) : V3{};
					auto open = [&](double x, double y) { return !h.free || h.free(middle.x + patch.x + x, middle.y + patch.y + y); };
					for (int k = 4; k-- > 0 && !open(0, 0);) patch = k ? patch * (k / (k + 1.0)) : V3{};
					Walk w = Wander(h.seed, i, clock, std::max(1.0, wide - .8 * h.size), real, open);
					w.way.a = w.way.a + patch; w.way.b = w.way.b + patch;
					return w;
				};
				const Walk w = roam(n ? n->to : h.middle, n ? n->clock : t);
				Deer now; now.stag = stag; now.young = young; now.seconds = t + shift;
				Way::Place place; std::array<Foot, 4> feet;
				if (runs) {
					const Walk a = roam(n->from, n->clock); const Way::Place from = a.way.At(a.done), to = w.way.At(w.done);
					const Way way(n->from + from.at, n->to + to.at, from.yaw, to.yaw);
					/* It is startled and puts its feet down, turns around, runs, and turns back while it calms down. */
					const double stops = n->now - n->begun, q = stops - .4 - .35 * Dice(h.seed, i, 63).Unit(), turns = .1 + .3 * way.turn, arrives = turns + way.length / std::min(RUN, way.length / START) + START;
					const Going g = GoneAt(std::max(.01, way.length), RUN, q - turns);
					const double done = way.turn * Soft(q / turns) + std::min(g.done, way.length) + std::min(way.back, std::max(0.0, q - arrives) * WALKS), after = q - arrives - way.back / WALKS;
					place = way.At(done); now.walked = done / real; now.runs = way.length > 3 ? Soft((done - way.turn) / 1.2) * Soft((way.turn + way.length - done) / 1.5) : 0; now.walks = done > 0 && after < 0 ? 1 - now.runs : 0;
					for (int k = 0; k < 4; k++) {
						if (q <= 0) { feet[k] = FootOn(a.way, STEPPING, k, real, a.done, a.steps + STRIDE * real * std::min(1.0, stops / .4), 0, a.done, Soft(stops / .07)); feet[k].at = feet[k].at + n->from; continue; }
						const Foot walk = FootOn(way, STEPPING, k, real, done, done + STRIDE * real * std::clamp(after / .5, 0.0, 1.0), 0, way.Whole()), leap = FootOn(way, LEAPING, k, real, done, done, 0, way.Whole());
						feet[k] = {Mix(walk.at, leap.at, now.runs), walk.up + (leap.up - walk.up) * now.runs + .8 * now.runs * (1 - now.runs) * Len(walk.at - leap.at)};
					}
				} else {
					place = w.way.At(w.done); place.at = place.at + (n ? n->to : h.middle); now.walked = w.done / real; now.walks = Soft(w.pace * 4);
					/* After a run it goes on from where it stood. */
					double low = 0; if (n && since < 60) if (const Walk held = roam(n->to, n->held); held.leg == w.leg) low = held.done;
					for (int k = 0; k < 4; k++) { feet[k] = FootOn(w.way, STEPPING, k, real, w.done, w.steps, low, w.way.Whole()); feet[k].at = feet[k].at + (n ? n->to : h.middle); }
				}
				Frame f; f.o = place.at; f = f.Turned(place.yaw);
				f.o.z = GroundAt(h.ground, f.o.x, f.o.y, h.middle.z);
				if (!Near(f.o, v)) break;
				now.tint = toy ? Toy(own) : h.land == LifeLand::North ? Rgb(0x91826F) : h.land == LifeLand::South ? Mix(Rgb(0xCBA56E), Rgb(0xB68D5A), r.Unit()) : Mix(Rgb(0xA8794F), Rgb(0x8C623E), r.Unit());
				now.watch = n ? n->watch : 0;
				/* They graze, look up now and then, and look at what comes. */
				now.graze = w.resting > 0 && !runs ? (1 - now.watch) * Soft(w.resting / 1.8) * Soft((1 - w.rest) * 9) * Soft(1.5 + 2.2 * std::sin(t * .37 + shift)) : 0;
				now.turn = (.30 * std::sin(t * .31 + shift) * (1 - now.graze) + .22 * std::sin(t * .53 + shift) * now.graze) * (1 - now.runs);
				if (now.watch > 0 && !runs) { const V3 d = n->look - f.o; now.turn += (std::clamp(std::remainder(std::atan2(d.y, d.x) - place.yaw, 2 * Pi), -1.2, 1.2) - now.turn) * now.watch; }
				/* Larger than life, and at the edge of what is shown they grow out of nothing. */
				now.at = f; now.size = real * h.show * Soft((v.far - Len(f.o - v.eye)) / (.12 * v.far));
				if (now.size < .02) break;
				if (deer) deer->push_back(now);
				else PoseDeer(out, now, feet, [&](double x, double y) { const V3 p = f.At({x * now.size, y * now.size, 0}); return std::clamp((GroundAt(h.ground, p.x, p.y, f.o.z) - f.o.z) / now.size, -.3, .3); });
				break;
			}
			case Animal::Camels: {
				const bool young = i > 1 && r.Chance(.3);
				const double size = young ? .62 : r.In(.92, 1.0), leg = 1.05 * size;
				const Roaming w = Roam(h.seed, i, t, h.radius, .8, 28, free);
				const Frame f = stand(w.x, w.y, w.yaw);
				if (!Near(f.o, v)) break;
				const V3 tint = toy ? Toy(own) : Rgb(i % 2 ? 0xC79A62 : 0xB98550);
				const double phase = 2 * Pi * w.done / (leg * 1.7);
				const Frame b = f.Moved({0, 0, leg});
				Add(out, piece::CAMEL, b, tint, size);
				/* They look for food, and look up now and then. */
				const double graze = w.resting > 0 ? Soft(w.resting / 1.5) * Soft((1 - w.rest) * 8) * Soft(1.6 + 2.4 * std::sin(t * .45 + shift)) : 0;
				Add(out, piece::CAMEL_HEAD, b.Moved(V3{.78 * size, 0, .30 * size}).Turned(.25 * std::sin(t * .31 + shift) * (1 - graze)).Tipped(.55 * graze + .05 * w.pace * std::sin(phase * 2) + .04 * graze * std::sin(t * 4)), tint, size);
				Legs(out, piece::HOOF_LEG, f, leg + .05 * size, .62 * size, -.66 * size, .20 * size, size * 1.45, phase, .42 * w.pace, tint);
				break;
			}
			case Animal::Fox: {
				const Roaming w = Roam(h.seed, i, t, h.radius, 1.3, 7, free);
				const Frame f = stand(w.x, w.y, w.yaw);
				if (!Near(f.o, v)) break;
				const V3 tint = toy ? Toy(own) : h.land == LifeLand::North ? Rgb(0xE9EAE6) : Rgb(0xCC6A2C);
				const double phase = 2 * Pi * w.done / .55;
				Add(out, piece::FOX, f.Moved({0, 0, .27 + .01 * w.pace * std::sin(phase * 2)}).Tipped(w.resting > 0 ? .10 * Soft(std::sin(t * .8)) : 0), tint);
				Legs(out, piece::PAW_LEG, f, .28, .19, -.20, .065, .26, phase, .55 * w.pace, tint * .55);
				break;
			}
			case Animal::Rabbits: {
				const Roaming w = Roam(h.seed, i, t, h.radius, 1.6, 9, free);
				Frame f = stand(w.x, w.y, w.yaw);
				if (!Near(f.o, v)) break;
				const double hop = Pi * w.done / .55, up = std::abs(std::sin(hop));
				constexpr uint32_t ALL[] = {0x9A7B58, 0xB59A78, 0x75695E, 0xE8DFD0};
				Add(out, piece::RABBIT, f.Moved({0, 0, .16 * up * w.pace}).Tipped(-.35 * std::cos(hop) * (std::sin(hop) > 0 ? 1 : -1) * w.pace), toy ? Toy(own) : h.land == LifeLand::North ? Rgb(0xF0EEE8) : Rgb(ALL[r.Below(4)]), r.In(.85, 1.1));
				break;
			}
			case Animal::Cat: {
				const Roaming w = Roam(h.seed, i, t, h.radius, .7, 25, free);
				const Frame f = stand(w.x, w.y, w.yaw);
				if (!Near(f.o, v)) break;
				constexpr uint32_t ALL[] = {0xD98A45, 0x3A3533, 0x8F8A84, 0xEFE6D6, 0x7A5A40};
				const V3 tint = toy ? Toy(own) : Rgb(ALL[r.Below(5)]);
				if (w.resting > .8 && w.rest < .97) { Add(out, piece::CAT_SITS, f, tint); Add(out, piece::CAT_HEAD, f.Moved({.07, 0, .30}).Turned(.7 * std::sin(t * .37 + shift)), tint); break; }
				const double phase = 2 * Pi * w.done / .42;
				Add(out, piece::CAT, f.Moved({0, 0, .17}), tint); Add(out, piece::CAT_HEAD, f.Moved({.20, 0, .25}), tint);
				Add(out, piece::CAT_TAIL, f.Moved({-.20, 0, .23}).Turned(.25 * std::sin(t * 1.4)), tint);
				Legs(out, piece::PAW_LEG, f, .19, .13, -.14, .045, .19, phase, .5 * w.pace, tint);
				break;
			}
			case Animal::Dog: {
				const Roaming w = Roam(h.seed, i, t, h.radius, 1.9, 9, free);
				const Frame f = stand(w.x, w.y, w.yaw);
				if (Near(f.o, v)) PoseDog(out, f, own, w.done, w.pace, t + shift, r.In(.8, 1.15));
				break;
			}
			case Animal::Pigeons: {
				const V3 tint = toy ? Toy(own) : Mix(Rgb(0x7E8894), Rgb(0xC9CBCE), r.Unit() * r.Unit());
				if (n) {
					const double q = n->now - n->begun - i * LAG;
					double done = 0, rests = 0;
					const Frame to = Resting(h, *n, n->turn, i, &done, &rests);
					if (q >= FLIGHT) { if (Near(to.o, v)) Add(out, piece::PIGEON, to.Tipped(rests > 0 ? .75 * Soft(std::sin(t * 5 + shift) * 1.6 - .3) : 0).Moved({.012 * std::sin(done * 40), 0, 0}), tint); break; }
					const Frame from = Resting(h, *n, n->turn % 2 ? n->turn - 1 : !n->seats.empty() ? n->turn - 1 : n->turn, i);
					if (q <= 0) { if (Near(from.o, v)) Add(out, piece::PIGEON, from, tint); break; }
					auto way = [&](double s) { return InFlight(h, *n, i, from.o, to.o, std::clamp(s, 0.0, FLIGHT)); };
					const V3 p = way(q);
					if (!Near(p, v)) break;
					const Frame f = Flying(way(q - .12), p, way(q + .12)).Moved({0, 0, .10});
					/* They beat their wings, glide in the bends, and brake before they land. */
					const double works = std::max({Soft((5 - q) / 2), Soft((q - FLIGHT + 4) / 2), Soft(.4 + 1.6 * std::sin(q * 1.4))});
					Add(out, piece::BIRD, f, tint, .80); Wings(out, piece::BIRD_WING_L, f, .02, .28 + works * (.10 + .70 * std::sin(t * 25 + shift)), tint, .80);
					break;
				}
				/* On foot, and now and then they all fly a round. */
				constexpr double AIR = 8, ROUND = 64;
				Random g = Dice(h.seed, 99);
				const double u = t + g.In(0, ROUND) - i * .05, n = std::floor(u / ROUND), q = u - n * ROUND, walk = n * (ROUND - AIR) + std::max(0.0, q - AIR);
				const Roaming w = Roam(h.seed, i, walk, h.radius, .45, 2.5, free);
				Frame f = stand(w.x, w.y, w.yaw);
				if (!Near(f.o, v)) break;
				if (q < AIR) {
					auto way = [&](double s) { const double e = Soft(s / AIR), a = 2 * Pi * e; return f.o + V3{7 * std::sin(a), 6 * (1 - std::cos(a)), 5.5 * std::pow(std::max(0.0, std::sin(Pi * std::clamp(s / AIR, 0.0, 1.0))), .8) * r.In(1, 1)}; };
					Frame b = Flying(way(std::max(0.0, q - .1)), way(q), way(std::min(AIR, q + .1)));
					if (q < .15 || q > AIR - .15) { b = f; b.o = way(q); }
					b = b.Moved({0, 0, .12});
					Add(out, piece::BIRD, b, tint, .72); Wings(out, piece::BIRD_WING_L, b, .02, .1 + .85 * std::sin(t * 26 + shift), tint, .72);
				} else Add(out, piece::PIGEON, f.Tipped(w.resting > 0 ? .75 * Soft(std::sin(t * 5 + shift) * 1.6 - .3) : 0).Moved({.012 * std::sin(w.done * 40), 0, 0}), tint);
				break;
			}
			case Animal::Butterflies: {
				const double a = shift, s = r.In(.35, .6);
				auto way = [&](double q) { return V3{h.radius * .7 * std::sin(q * s * .31 + a) + 1.1 * std::sin(q * 1.3 + a * 2), h.radius * .7 * std::sin(q * s * .23 + a * 3) + 1.1 * std::cos(q * 1.1 + a), 0}; };
				const V3 p = way(t), n = way(t + .1);
				Frame f = stand(p.x, p.y, std::atan2(n.y - p.y, n.x - p.x)); f = f.Moved({0, 0, .75 + .35 * std::sin(t * 1.9 + a) + .10 * std::sin(t * 7 + a)});
				if (!Near(f.o, v) || Len(f.o - v.eye) > 60) break;
				constexpr uint32_t ALL[] = {0xF2C62E, 0xF6F1E4, 0xE0702E, 0x5A9BD8, 0xE8A0C0};
				const V3 tint = Rgb(ALL[r.Below(5)]);
				const double beat = .55 + .75 * std::sin(t * 21 + a);
				for (double way : {0.0, Pi}) Add(out, piece::BUTTERFLY, f.Turned(way).Rolled(beat), tint, 1.6);
				break;
			}
			case Animal::Ducks: case Animal::Swans: {
				const bool swan = h.kind == Animal::Swans;
				/* Small ones swim behind the first. */
				const bool small = h.young && i > 0 && i % 6 > 1 && !(swan && h.count < 4);
				const int lead = small ? i - i % 6 : i;
				const Roaming w = Roam(h.seed, lead, t - (small ? (i % 6 - 1) * (swan ? 2.0 : 1.3) : 0), h.radius, swan ? .45 : .35, 7, free);
				Frame f; f.o = {h.middle.x + w.x, h.middle.y + w.y, h.middle.z}; f = f.Turned(w.yaw + (small ? .2 * std::sin(t * 1.1 + i) : 0));
				if (!Near(f.o, v)) break;
				f = f.Moved({0, small ? .06 * std::sin(t * .7 + i) : 0, .012 * std::sin(t * 1.6 + shift)}).Rolled(.05 * std::sin(t * 1.3 + shift));
				/* Ducks look for food below the water. */
				const double dive = !small && !swan && w.resting > 1 && w.rest < .9 ? Soft(std::sin(t * .6 + shift) * 3 - 1.4) : 0;
				const V3 tint = toy ? Toy(own) : swan ? PLAIN : i % 2 ? Rgb(0x9A7D5C) : Rgb(0xB8B2A4);
				Add(out, small ? piece::DUCK_CHICK : swan ? piece::LAKE_SWAN : i % 2 ? piece::LAKE_DUCK_BROWN : piece::LAKE_DUCK, f.Tipped(1.45 * dive).Moved({.05 * dive, 0, 0}), small ? swan ? Rgb(0xB9B2AA) : Rgb(0xEBC24E) : tint, small ? swan ? 1.5 : 1 : 1);
				break;
			}
			default: {
				/* In the air, on ways that never end. */
				const bool gull = h.kind == Animal::Gulls, goose = h.kind == Animal::Geese, swift = h.kind == Animal::Swallows, parrot = h.kind == Animal::Parrots;
				const double speed = gull ? 7 : goose ? 13 : swift ? 13 : parrot ? 8 : 7, wide = h.radius, high = goose ? 60 : gull ? 16 : swift ? 11 : 14, a = goose ? 1.0 : shift;
				const double w1 = speed / wide, side = goose ? (i % 2 ? 1 : -1) * ((i + 1) / 2) : 0;
				auto way = [&](double q) {
					if (goose) { const double p = w1 * q, d = wide * .9 + side * 1.5; const double at = p - std::abs(side) * 1.6 / wide; return h.middle + V3{d * std::cos(at), d * std::sin(at), high + .5 * std::sin(q * .5 + i)}; }
					const double p = w1 * q * (i % 3 ? 1 : -1) + a, d = wide * (.55 + .22 * std::sin(p * .37 + a) + .18 * std::sin(p * 1.7 + a * 2));
					/* Gulls come down to the water now and then, where there is water at that moment. */
					double low = 0;
					if (gull && h.free) { constexpr double EACH = 23; const double u = q / EACH + a * 3.7, k = std::floor(u), at = (k + .5 - a * 3.7) * EACH, p2 = w1 * at * (i % 3 ? 1 : -1) + a, d2 = wide * (.55 + .22 * std::sin(p2 * .37 + a) + .18 * std::sin(p2 * 1.7 + a * 2)); if (h.free(h.middle.x + d2 * std::cos(p2), h.middle.y + d2 * std::sin(p2))) low = Soft(1 - std::abs(q - at) / 3.6); }
					return h.middle + V3{d * std::cos(p), d * std::sin(p), (1 - .95 * low) * high * (.75 + .35 * std::sin(p * .61 + a) + (swift ? .25 * std::sin(p * 2.3 + a) : .08 * std::sin(p * 2.3)))};
				};
				const V3 p = way(t);
				if (!Near(p, v)) break;
				const Frame f = Flying(way(t - .15), p, way(t + .15));
				constexpr uint32_t BRIGHT[] = {0xD8352A, 0x2F9E57, 0x2F78C8, 0xF0B429};
				const V3 tint = toy ? Toy(own) : gull ? PLAIN : goose ? Rgb(0x6E6358) : swift ? Rgb(0x27303F) : parrot ? Rgb(BRIGHT[r.Below(4)]) : Rgb(0x23242A);
				const double size = gull ? 1 : goose ? 1.9 : swift ? .48 : parrot ? .9 : 1.05, beat = gull ? 14 : goose ? 13 : swift ? 34 : 22;
				/* They beat their wings for a while and then glide. */
				const double works = goose || parrot ? 1 : Soft(.5 + 1.4 * std::sin(t * (swift ? 1.3 : .55) + a));
				const double angle = .13 + works * (goose ? .42 : .55) * std::sin(t * beat * .8 + a);
				if (gull) { Add(out, piece::SEAGULL, f, tint); Wings(out, piece::SEAGULL_WING_L, f, .03, angle, tint, 1); }
				else { Add(out, goose ? piece::GOOSE : piece::BIRD, f, tint, goose ? 1 : size); Wings(out, piece::BIRD_WING_L, f, .02, angle, tint, size); }
				break;
			}
		}
		if (out.size() == first || h.kind == Animal::Deer) continue;
		/* Larger than life, and at the edge of what is shown they grow out of nothing. */
		V3 foot = out[first].frame.o;
		const double size = h.size * h.show * Soft((v.far - Len(foot - v.eye)) / (.12 * v.far));
		if (h.kind <= Animal::Dog) foot.z = GroundAt(h.ground, foot.x, foot.y, h.middle.z);
		if (size < .02) { out.resize(first); continue; }
		if (size != 1) for (size_t k = first; k < out.size(); k++) { out[k].frame.o = foot + (out[k].frame.o - foot) * size; out[k].scale *= size; }
	}
}

std::vector<Herd> AnimalsIn(int x, int y, const LifeSpot &s)
{
	std::vector<Herd> out;
	Random r = Dice(uint64_t(uint32_t(x)) << 32 | uint32_t(y), 77);
	const double pick = r.Unit(), extra = r.Unit(), at_x = r.In(.2, .8), at_y = r.In(.2, .8), other_x = r.In(.2, .8), other_y = r.In(.2, .8);
	const uint64_t seed = r.Bits() >> 20;
	const int few = r.Below(3);
	auto add = [&](Animal kind, double radius, int count, bool second = false) { Herd h; h.kind = kind; h.middle = {(x + (second ? other_x : at_x)) * LIFE_CELL, (y + (second ? other_y : at_y)) * LIFE_CELL, 0}; h.radius = radius; h.count = count; h.seed = seed + second; h.land = s.land; out.push_back(h); };
	const bool south = s.land == LifeLand::South, north = s.land == LifeLand::North, always = south || s.land == LifeLand::Toy, warm = always || (s.month >= 4 && s.month <= 9), travels = always || s.month == 3 || s.month == 10 || s.month == 11;
	if (s.water > .5) {
		if (pick < .35) add(Animal::Gulls, 34, 4 + few * 2);
	} else if (s.water > .04) {
		if (pick < .40) add(Animal::Ducks, 7, 4 + few * 2); else if (pick < .52 && !south) add(Animal::Swans, 9, 2 + few * 2); else if (pick < .72) add(Animal::Gulls, 26, 3 + few);
	} else if (s.houses > .08) {
		if (pick < .40) add(Animal::Cat, 9, 1); else if (pick < .60) add(Animal::Pigeons, 3.5, 6 + few * 3); else if (pick < .70) add(Animal::Dog, 7, 1);
	} else if (s.dry > .6) {
		if (pick < .14) add(Animal::Camels, 22, 3 + few); else if (pick < .20) add(Animal::Fox, 24, 1);
	} else if (s.trees > .05) {
		/* The edge of a wood is where they come out. */
		if (pick < (s.trees < .6 ? .30 : .12)) add(Animal::Deer, 11, 4 + few); else if (pick < .40) add(Animal::Fox, 26, 1); else if (pick < .58) add(Animal::Rabbits, 9, 3 + few);
	} else if (pick < .16) add(Animal::Rabbits, 10, 3 + few);
	for (Herd &h : out) h.young = always || (s.month >= 5 && s.month <= 9);
	if (s.night || s.water > .5) return out;
	if (south && s.trees > .3) { if (extra < .35) add(Animal::Parrots, 22, 4 + few, true); }
	else if (extra < .14) add(Animal::Crows, 26, 3 + few, true);
	else if (extra < .26 && !north && warm) add(Animal::Swallows, 24, 5 + few * 2, true);
	else if (extra < .36 && s.houses < .3 && s.dry < .3 && !north && warm) add(Animal::Butterflies, 8, 5 + few, true);
	else if (extra > .97 && travels) add(Animal::Geese, 90, 9 + few * 2, true);
	return out;
}

std::vector<Placement> SampleLife(int which, double seconds, Shape &body)
{
	List out;
	const Paint grass = Made(Surface::Plain, 0x8DB457, .95), pave = Made(Surface::Stone, 0xD8CDB8, .9), road = Made(Surface::Plain, 0x5A5A60, .9), kerb = Made(Surface::Stone, 0xC2B8A5, .9);
	auto flat = [&](double x0, double x1, double y0, double y1, double z, const Paint &p) { body.Quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, p); };
	LifeView v; v.seconds = seconds; v.far = 1000;
	if (which == 0) {
		flat(-30, 30, -20, 20, 0, pave);
		for (int n = 0; n < 14; n++) for (int row = 0; row < 2; row++) {
			const int b = n < 10 ? piece::BODY_GENT + n : piece::BODY_SUIT_A + n - 10;
			Someone p = SomeoneOf(60 + n + row * 20, 1950, 1); p.body = b; p.legs = Rgb(0x3C4450); Fit(p);
			if (b == piece::BODY_BOY || b == piece::BODY_GIRL) p.size = .68; else p.size = 1;
			constexpr Hold THINGS[] = {Case, Bag, Cane, Basket, Nothing, Bag, Nothing, Nothing, Balloon, Nothing, Case, Nothing, Bag, Basket}; p.hold = THINGS[n];
			Frame f; f.o = {row * 2.2, (6.5 - n) * 1.05, 0}; f = f.Turned(Pi + .35);
			Mood m; m.t = n; m.pace = row ? 1 : 0; m.done = n * .33; m.umbrella = row == 1 && (n == 1 || n == 7);
			Stand(out, p, f, m);
		}
	} else if (which == 1 || which == 5) {
		flat(-45, 45, -20, 20, -.02, grass);
		flat(-45, 45, -4, 4, .0, which == 5 ? grass : road); if (which == 1) { for (double k : {-1.0, 1.0}) { flat(-45, 45, k > 0 ? 4 : -6.6, k > 0 ? 6.6 : -4, .14, pave); body.Box({-45, k > 0 ? 3.85 : -4, -.1}, {45, k > 0 ? 4 : -3.85, .139}, kerb, .01); } for (double x = -44; x < 44; x += 4) flat(x, x + 1.8, -.06, .06, .008, Made(Surface::Plain, 0xF6F1E4, .6)); }
		else flat(-45, 45, -1.3, 1.3, .02, Made(Surface::Plain, 0xB8604A, .9));
		Pavement p; p.length = 60; p.seed = 11; p.people = which == 5 ? 12 : 14;
		for (double k : {-1.0, 1.0}) {
			if (which == 5 && k < 0) continue;
			p.along = [=](double s) { Frame f; f.o = which == 5 ? V3{s - 30, 0, .02} : V3{(s - 30) * k * -1, k * 4, .14}; f.x = {0, which == 5 ? -1.0 : k, 0}; f.y = Cross({0, 0, 1}, f.x); return f; };
			if (which == 5) { p.from = -1; p.to = 1; PoseCyclists(p, v, out); } else { p.seed += 3; PoseWalkers(p, v, out); }
		}
		if (which == 1) for (int i = 0; i < 5; i++) { Frame f; f.o = {-26.0 + i * 13, 5.0, .14}; Add(out, piece::STREET_LAMP, f); }
	} else if (which >= 7) {
		/* The same street three times, with other houses and the people who belong there. */
		v.folk = which == 7 ? Folk::Office : which == 8 ? Folk::City : Folk::Country; v.year = 1995; v.hour = [](double) { return 9.0; };
		flat(-60, 60, -30, 60, -.02, which == 9 ? grass : pave); flat(-60, 60, -4, 4, .0, road);
		for (double k : {-1.0, 1.0}) { flat(-60, 60, k > 0 ? 4 : -7, k > 0 ? 7 : -4, .14, pave); body.Box({-60, k > 0 ? 3.85 : -4, -.1}, {60, k > 0 ? 4 : -3.85, .139}, kerb, .01); }
		struct House { Town kind; double width, depth, front; int floors; };
		const House rows[3][6] = {{{Town::Offices, 18, 14, 0, 6}, {Town::GlassTower, 22, 22, 0, 14}, {Town::Offices, 18, 14, 0, 7}, {Town::Offices, 18, 14, 0, 5}, {Town::GlassTower, 22, 22, 0, 11}, {Town::Offices, 18, 14, 0, 6}}, {{Town::TownFlats, 16, 12, 0, 4}, {Town::Shop, 11, 11, 0, 2}, {Town::Merchant, 9, 11, 0, 3}, {Town::TownFlats, 16, 12, 0, 4}, {Town::Shop, 11, 11, 0, 3}, {Town::ModernFlats, 20, 12, 0, 5}}, {{Town::Farmhouse, 14, 10, 4, 2}, {Town::Cottage, 9, 8, 3, 1}, {Town::Shop, 11, 11, 0, 2}, {Town::GableHouse, 9, 9, 3, 2}, {Town::Cottage, 10, 8, 3, 1}, {Town::WingHouse, 12, 10, 4, 2}}};
		double x = -52;
		for (int i = 0; i < 6; i++) {
			const House &h = rows[which - 7][i];
			TownArt a; a.kind = h.kind; a.seed = 40 + i * 7; a.width = h.width; a.depth = h.depth; a.floors = h.floors; a.front = h.front; a.year = h.kind == Town::GlassTower ? 1985 : 1925; a.varied = a.dressed = a.tones = a.yard = true;
			a.frame.o = {x + h.width / 2, 7 + h.front + h.depth / 2, .14}; a.frame = a.frame.Turned(-Pi / 2);
			for (const Placement &q : BuildTown(a).still) out.push_back(q);
			x += h.width + (which == 9 ? 6 : .1);
		}
		Pavement p; p.length = 100; p.people = which == 9 ? 14 : 20; p.from = .9; p.to = 2.6;
		for (double k : {-1.0, 1.0}) { p.seed = 23 + int(k); p.along = [k](double s) { Frame f; f.o = {(s - 50) * -k, k * 4, .14}; f.x = {0, k, 0}; f.y = Cross({0, 0, 1}, f.x); return f; }; PoseWalkers(p, v, out); }
		for (int i = 0; i < 6; i++) { Frame f; f.o = {-40.0 + i * 16, 4.5, .14}; Add(out, piece::STREET_LAMP, f); }
	} else if (which == 2) {
		flat(-30, 30, -30, 30, -.02, grass); flat(-13, 13, -13, 13, .0, pave);
		Gathering g; g.radius = 10; g.people = 22; g.seed = 5; g.free = [](double x, double y) { return std::hypot(x, y) > 3; };
		Add(out, piece::FOUNTAIN, {});
		PoseGathering(g, v, out);
		for (int i = 0; i < 4; i++) { const double a = Pi / 4 + i * Pi / 2; Frame f; f.o = {9.8 * std::cos(a), 9.8 * std::sin(a), 0}; f = f.Turned(a + Pi); Add(out, piece::BENCH, f); for (double y : {-.35, .35}) PoseSitter(f.Moved({.02, y, .45}), i * 2 + (y > 0), v, out); }
		Herd h; h.kind = Animal::Pigeons; h.middle = {-3.5, -6, 0}; h.radius = 2.2; h.count = 12; h.seed = 4; PoseAnimals(h, v, out);
	} else if (which == 3) {
		flat(-60, 60, -60, 60, 0, grass);
		struct Row { Animal kind; double x, y, r; int n; };
		for (const Row &q : {Row{Animal::Deer, -5, 4, 5, 5}, {Animal::Fox, 5, 1.5, 1.5, 1}, {Animal::Rabbits, 1, -3, 1.8, 5}, {Animal::Camels, 7, 9, 4, 3}, {Animal::Cat, 4, -3.5, 1, 2}, {Animal::Dog, -4, -3, 1.6, 3}, {Animal::Butterflies, 0, -5, 2, 6}}) { Herd h; h.kind = q.kind; h.middle = {q.x, q.y, 0}; h.radius = q.r; h.count = q.n; h.seed = 8; PoseAnimals(h, v, out); }
	} else if (which == 6) {
		/* A coach and a van at a platform with a building behind it. People come out and get on, and goods go to and fro. */
		constexpr double RADIUS = 300, LENGTH = 110;
		const double edge = EdgeDistance(RADIUS);
		PlatformSite side; side.length = LENGTH; side.width = 4; side.canopy = .1; side.seed = 3;
		side.along = [edge](double s) { const double a = (s - LENGTH / 2) / RADIUS, x = RADIUS - edge - 2; Frame f; f.o = {x * std::cos(a) - RADIUS, x * std::sin(a) + LENGTH / 2, .30 + PLATFORM_HEIGHT}; return f.Turned(a); };
		for (const Placement &q : BuildPlatform(side)) out.push_back(q);
		body = PlatformBody(side);
		flat(-60, 60, -20, 130, -.02, grass);
		const WaitArt room = WaitOn(side);
		const Waiting there[] = {{Goods::People, PLAIN, 6}, {Goods::Crates, Rgb(0xD9B27C), 4}, {Goods::Sacks, Rgb(0xE6D9B8), 3}};
		List waiting;
		for (const Placement &q : BuildWaiting(room, there)) (q.piece >= piece::WAITER_A && q.piece <= piece::WAITER_D ? waiting : out).push_back(q);
		PoseWaiters(waiting, v, 12, out);
		const Car cars[] = {Car::Van, Car::Coach, Car::Coach, Car::Marigold};
		double s = 30;
		for (const Car c : cars) {
			const CarSize z = SizeOf(c); const double mid = s + z.length / 2; s += z.length;
			auto rail = [&](double q) { Frame f = side.along(q); f = f.Moved({2 + edge, 0, -PLATFORM_HEIGHT}); Frame g; g.o = f.o; g.x = f.y; g.y = f.x * -1; return g; };
			CarArt car; car.car = c; car.fill = 1; PoseCar(car, rail(mid + z.pivot), rail(mid - z.pivot), 0, out);
			if (c == Car::Marigold) continue;
			PoseCarDoors(car, BodyOf(car, rail(mid + z.pivot), rail(mid - z.pivot)), true, 1, out);
			for (int i = 0; i < (c == Car::Van ? 2 : 12); i++) {
				Errand e; e.seed = uint64_t(mid * 10) + i * 7; e.begun = i * .7;
				const double door = c == Car::Van ? mid : mid + DoorsOf(c)[i % 2].x;
				if (c == Car::Van) { e.line = WayOfGoods(side, room, door, true, e.seed); e.carry = i ? piece::SACK_LOAD : piece::CRATE_LOAD; e.colour = i ? Rgb(0xE6D9B8) : Rgb(0xD9B27C); }
				else e.line = i % 3 == 2 ? WayToTrain(side, door, true, e.seed) : WayOffTrain(side, room, LENGTH / 2, door, true, e.seed);
				PoseErrand(e, v, out);
			}
		}
	} else {
		flat(-60, 60, -60, 60, 0, Made(Surface::Glass, 0x3F7F8C, .12));
		struct Row { Animal kind; double x, y, z, r; int n; };
		for (const Row &q : {Row{Animal::Ducks, -2, -2, 0, 2.2, 8}, {Animal::Swans, 3, 1, 0, 2.5, 5}, {Animal::Gulls, 0, 8, -10, 9, 7}, {Animal::Swallows, 5, 6, -7, 7, 4}, {Animal::Parrots, -7, 5, -10, 5, 4}, {Animal::Geese, 0, 20, -50, 14, 7}}) { Herd h; h.kind = q.kind; h.middle = {q.x, q.y, q.z}; h.radius = q.r; h.count = q.n; h.seed = 3; PoseAnimals(h, v, out); }
	}
	return out;
}

} // namespace rv::art
