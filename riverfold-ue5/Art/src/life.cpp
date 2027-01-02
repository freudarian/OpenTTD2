// Riverfold: how people and animals move. See life.h.
#include "rvart/life.h"
#include "rvart/soft.h"
#include "walk.h"
#include "rvart/build.h"
#include "rvart/town.h"
#include "rvart/train.h"
#include "rvart/safe.h"
#include <algorithm>
#include <array>

namespace rv::art {

namespace {

using namespace walk;
constexpr V3 PLAIN{1, 1, 1};
using List = std::vector<Placement>;
void Add(List &out, int piece, const Frame &f, V3 tint = PLAIN, double scale = 1, V3 stretch = {1, 1, 1}) { out.push_back({piece, f, scale, tint, stretch}); }
Random Dice(uint64_t a, uint64_t b, uint64_t c = 0) { Random r(a * 0x9E3779B97F4A7C15ull ^ (b + 1) * 0xC2B2AE3D27D4EB4Full ^ (c + 1) * 0x165667B19E3779F9ull); r.Bits(); return r; }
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
constexpr double TURN = .8; ///< Seconds in which somebody who roams turns, before they go.
struct Roaming { double x, y, yaw, done, pace, rest, resting; int leg; V3 a, b; double before, after, now, slot; }; ///< `rest` is 0 to 1 while it rests, and `resting` its seconds so far. `now` of the `slot` seconds from `a` to `b` and its rest there.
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
	return {p.x, p.y, before + std::remainder(yaw - before, 2 * Pi) * Soft(now / TURN), g.done, g.pace, g.over ? std::clamp((now - end) / (slot - end), 0.0, 1.0) : 0, g.over ? now - end : 0, leg, a, b, before, yaw, now, slot};
}

/* ---- One person. ---- */

enum Hold { Nothing, Bag, Basket, Case, Cane, Pram, Dog, Balloon };
struct Someone { int body; V3 coat, legs; int skin; double size; Hold hold; uint64_t seed; bool skirt; bool bare; int year; bool fine; }; ///< `bare`: short sleeves. `fine`: with elbows, feet and a head that turn, see LifeView::fine.

V3 CoatOf(Random &r, int year)
{
	constexpr uint32_t ALL[] = {0xB8473A, 0x3F6F9E, 0x4E7F5A, 0xD9A441, 0x7A5AA0, 0x2F4858, 0xC98A5B, 0xE3D6BE, 0x8C3F55, 0x5D8C8A, 0xE08A6A, 0x6B6F76, 0xA8B86A};
	/* Before the first cheap dyes and after them, and the brown and orange years. */
	constexpr uint32_t OLD[] = {0x5E3B34, 0x3E4A5C, 0x4A5A44, 0x8A6A44, 0x57466A, 0x2F3A44, 0x9A7A5A, 0xCFC2A8, 0x6A3A48, 0x4F6664, 0xA06A52, 0x5C5F64, 0x7E8458}, SEVENTIES[] = {0xC4602C, 0x8A5A34, 0x6E7A36, 0xD9A02E, 0x7A3E4E, 0x3E6A6A, 0xE08A3C, 0xEADBB8, 0x9A4030, 0x4F7A5A, 0xD87A5A, 0x6A5444, 0xB8A848};
	const int i = r.Below(std::size(ALL));
	return Rgb((year < 1920 ? OLD : year >= 1966 && year < 1980 ? SEVENTIES : ALL)[i]);
}
V3 BareLegs(int tone) { constexpr uint32_t ALL[] = {0xE2AC86, 0xC68A62, 0x8A5A40}; return Rgb(ALL[tone]); }
/** Hands and legs that belong to the face, after the choice of a body. */
void Fit(Someone &p)
{
	constexpr int TONES[piece::BODY_KINDS] = {0, 0, 0, 1, 1, 1, 2, 0, 0, 1, 0, 2, 1, 1, 0, 2, 1, 1, 0};
	p.skin = TONES[piece::BodyKind(p.body)];
	p.skirt = p.body == piece::BODY_LADY || p.body == piece::BODY_GRANNY || p.body == piece::BODY_GIRL || p.body == piece::BODY_SMART || p.body == piece::BODY_LONG || p.body == piece::BODY_SUMMER;
	if (p.skirt) p.legs = BareLegs(p.skin);
}
/** What the weather does to their clothes: short sleeves in summer, and in winter thick coats and scarves, quilted ones since 1980. */
void Season(Someone &p, const LifeView &v, double coats = .6) ///< `coats`: the part of those in a suit who wear a thick coat over it in winter.
{
	using namespace piece;
	p.bare = false;
	if (!v.wardrobe) return;
	const bool young = p.body == BODY_BOY || p.body == BODY_GIRL, plain = p.body == BODY_CASUAL || p.body == BODY_PACK || p.body == BODY_COAT;
	const double what = Dice(p.seed, 16).Unit();
	if (v.warm) {
		if (p.body == BODY_COAT || p.body == BODY_LADY) p.body = v.year >= 1935 && what < .55 ? BODY_SUMMER : BODY_LADY;
		else if (plain && v.year >= 1965) p.body = BODY_TEE;
		p.bare = young || p.body == BODY_SUMMER || p.body == BODY_TEE || p.body == BODY_WORKER || p.body == BODY_STRAW;
	} else if (v.cold) {
		if ((plain && p.body != BODY_COAT) || (p.body == BODY_COAT && what < .4)) p.body = v.year >= 1980 && what < .7 ? BODY_PUFFER : BODY_SCARF;
		else if (p.body == BODY_GENT || p.body == BODY_SUIT_A || p.body == BODY_SUIT_B) { if (what < coats) p.body = BODY_SCARF; }
		else if (p.body == BODY_LADY) p.body = BODY_COAT;
	} else if (p.body == BODY_COAT && v.year < 1965) p.body = BODY_LADY;
	if (p.body == BODY_LADY && v.year < 1920) p.body = BODY_LONG;
	const bool was = p.skirt;
	Fit(p);
	if ((was && !p.skirt) || (v.cold && p.skirt)) p.legs = Rgb(0x3A3A42); // Trousers under a coat, or thick stockings.
}
Someone SomeoneOf(uint64_t seed, const LifeView &v, int age) ///< Age 0 for a child, 1 for a grown person, 2 for either old or grown.
{
	Random r = Dice(seed, 7);
	Someone p{};
	const int year = v.year;
	p.seed = seed; p.year = year; p.coat = CoatOf(r, v.wardrobe ? year : 1950); p.size = r.In(.94, 1.04);
	constexpr uint32_t LEGS[] = {0x3C4450, 0x5A4A3A, 0x2F3A4E, 0x6E6250, 0x47525C};
	if (age == 0) { p.body = r.Chance(.5) ? piece::BODY_BOY : piece::BODY_GIRL; p.size = r.In(.60, .76); }
	else {
		constexpr int OLD[] = {piece::BODY_GENT, piece::BODY_LADY, piece::BODY_WORKER, piece::BODY_LADY, piece::BODY_ELDER, piece::BODY_GRANNY, piece::BODY_GENT, piece::BODY_COAT}, FIRST[] = {piece::BODY_GENT, piece::BODY_LONG, piece::BODY_WORKER, piece::BODY_LONG, piece::BODY_ELDER, piece::BODY_GRANNY, piece::BODY_GENT, piece::BODY_LONG}, NEW[] = {piece::BODY_CASUAL, piece::BODY_COAT, piece::BODY_WORKER, piece::BODY_LADY, piece::BODY_ELDER, piece::BODY_PACK, piece::BODY_PACK, piece::BODY_CASUAL};
		const int pick = r.Below(8);
		p.body = (year < 1920 && v.wardrobe ? FIRST : year < 1965 ? OLD : NEW)[pick];
		if (age == 1 && (p.body == piece::BODY_ELDER || p.body == piece::BODY_GRANNY)) p.body = year < 1920 && v.wardrobe ? piece::BODY_GENT : piece::BODY_COAT;
	}
	p.legs = Rgb(LEGS[r.Below(5)]);
	Fit(p); Season(p, v);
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
		p.body = coat && lady ? BODY_COAT : old ? (lady ? (v.year < 1920 && v.wardrobe ? BODY_LONG : BODY_LADY) : BODY_GENT) : lady ? BODY_SMART : BODY_SUIT_A + pick % 2;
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
	Fit(p); Season(p, v, office ? .25 : .6); // A street of offices must look like one in winter too.
	return office;
}
double HourOf(const LifeView &v, double seconds) { return v.hour && seconds >= 0 ? v.hour(seconds) : NOON; }

/** As at a building site: from 1970 on in bright colours. */
void WorkClothes(Someone &p, const LifeView &v, Random &r) { const int year = v.year; p.body = year < 1965 || r.Chance(.6) ? piece::BODY_WORKER : piece::BODY_CASUAL; constexpr uint32_t OLD[] = {0x5D6F86, 0x7A6A52, 0x8A4A3A, 0x5F6B4A}; p.coat = year >= 1970 ? Rgb(r.Chance(.6) ? 0xF08A2C : 0xE6D23A) : Rgb(OLD[r.Below(4)]); p.legs = Rgb(r.Chance(.5) ? 0x3E5170 : 0x5A4A3A); Fit(p); Season(p, v); }

Frame ArmOf(const Frame &hip, double k, double swing) { return hip.Moved({-.005, k * .166, SHOULDER}).Rolled(k * .085).Tipped(-swing); }
Frame Upright(const Frame &f, V3 at) { Frame g; g.o = at; g.x = Norm({f.x.x, f.x.y, 0}); g.y = Cross(g.z, g.x); return g; }

/** Frames keep the size of the person outside, so places are worked out in a frame whose axes have that size. */
Frame Sized(const Frame &f, double size) { Frame g = f; g.x = f.x * size; g.y = f.y * size; g.z = f.z * size; return g; }
Frame Plain(const Frame &f) { Frame g = f; g.x = Norm(f.x); g.y = Norm(f.y); g.z = Norm(f.z); return g; }
struct Doll {
	List &out; Someone p;
	Doll(List &out, const Someone &p, const LifeView &v, V3 at) : out(out), p(p) { const V3 d = at - v.eye; this->p.fine = Dot(d, d) < v.fine * v.fine; }
	void Put(int piece, const Frame &sized, V3 tint) { Add(out, piece, Plain(sized), tint, p.size); }
	void Shin(const Frame &knee, const Frame &shoe) { if (p.fine) { this->Put(piece::PERSON_CALF, knee, p.legs); this->Put(piece::PERSON_SHOE, shoe, PLAIN); } else this->Put(piece::PERSON_SHIN, knee, p.legs); }
	void Limb(const Frame &hip, double k, double thigh, double knee) ///< Angles forward of the thigh, and of the knee backwards.
	{
		const Frame a = hip.Moved({0, k * .085, 0}).Tipped(-thigh), b = a.Moved({0, 0, -THIGH}).Tipped(knee);
		this->Put(piece::PERSON_THIGH, a, p.legs); this->Shin(b, b.Moved({0, 0, -SHANK}));
	}
	/** From the hip to an ankle, with the knee to the front. `ground`: under that foot, which is tipped by `pitch`. */
	void Leg(V3 hip, V3 ankle, const Frame &ground, double pitch, V3 front)
	{
		const double s = p.size, a = THIGH * s, b = SHANK * s;
		Frame thigh, shin;
		/* From further away a shoe is one with its shin, so there the ankle goes up until the shoe is on the ground: three times is enough. */
		for (int i = 0; i < (p.fine ? 1 : 4); i++) {
			const V3 d = ankle - hip; const double l = std::clamp(Len(d), .05 * s, a + b - .001 * s), along = (a * a + l * l - b * b) / (2 * l);
			const V3 to = Norm(d), out_ = Norm(front - to * Dot(front, to)), knee = hip + to * along + out_ * std::sqrt(std::max(0.0, a * a - along * along)), end = hip + to * l;
			auto bone = [&](V3 from, V3 down) { Frame f; f.o = from; f.z = Norm(from - down); f.y = Norm(Cross(f.z, front)); f.x = Cross(f.y, f.z); return f; };
			thigh = bone(hip, knee); shin = bone(knee, end);
			if (p.fine || i == 3) break;
			const double slope = std::asin(std::clamp(-shin.x.z, -1.0, 1.0)), x = slope > 0 ? .13 : HEEL, least = (x * std::sin(slope) + ANKLE * std::cos(slope)) * s, high = Dot(ankle - ground.o, ground.z);
			ankle = ankle + ground.z * (least - high) * (pitch > 0 || high < least ? 1 : 0);
		}
		Frame shoe = ground.Tipped(pitch); shoe.o = ankle;
		/* A skirt hides the top of a leg, and one to the ground all but the shoes. */
		if (p.body == piece::BODY_LONG) { this->Put(piece::PERSON_SHOE, shoe, PLAIN); return; }
		if (p.skirt) { if (p.body != piece::BODY_LADY && p.body != piece::BODY_GRANNY) Add(out, piece::PERSON_THIGH, Plain(thigh.Moved({0, 0, -.25})), p.legs, s, {.88, .88, .4}); } else this->Put(piece::PERSON_THIGH, thigh, p.legs);
		this->Shin(shin, shoe);
	}
	void Body(const Frame &chest, double turn, double nod) ///< The head turns and nods, near enough to see it.
	{
		if (!p.fine) { this->Put(p.body, chest, p.coat); return; }
		const int kind = piece::BodyKind(p.body); constexpr V3 NECK{0, 0, .62};
		this->Put(piece::BODY_CHEST + kind, chest, p.coat); this->Put(piece::BODY_HEAD + kind, chest.Moved(NECK).Turned(turn).Tipped(nod).Moved(NECK * -1), p.coat);
	}
	/** An arm whose hand is `swing` forward. `bend`: of its elbow. */
	V3 Reach(const Frame &hip, double k, double swing, double bend = .4)
	{
		if (!p.fine) { const Frame a = ArmOf(hip, k, swing); this->Put(piece::PERSON_ARM_A + p.skin, a, p.coat); return a.At({.07, 0, -HAND}); }
		const Frame a = ArmOf(hip, k, swing - bend * .5), b = a.Moved(ELBOW).Tipped(-bend);
		this->Put(piece::PERSON_UPPER, a, p.coat); this->Put((p.bare ? piece::PERSON_BARE_A : piece::PERSON_FORE_A) + p.skin, b, p.coat);
		return b.At(V3{.07, 0, -HAND} - ELBOW);
	}
};

struct Mood {
	double done = 0, pace = 0; ///< Metres walked and how fast, 0 to 1.
	bool umbrella = false; double talk = 0; double t = 0;
	bool pull = false;         ///< A hand forward, for a dog or a child.
	double whole = 1e9;        ///< Metres from where they started to where they stop.
	double spin = 0, spun = 0; ///< Before they go they turn on the spot: by how much, and how far they are, 0 to 1.
	double look = 0;           ///< The body and the head turn this much, the feet stay.
	double kick = 0;           ///< The right foot goes forward.
	bool wait = false;         ///< Some of those who wait for long read a newspaper.
	SafeFunction<Frame(double ahead)> way; ///< Where they are when they have gone so much further. Without it straight on.
};
/** What somebody holds. `left`: how far forward the left arm is. */
void Carry(List &out, const Someone &p, const Frame &feet, const Mood &m, V3 hand, V3 other, double left)
{
	const Frame up = Upright(feet, hand);
	if (m.umbrella) { Random r = Dice(p.seed, 12); constexpr uint32_t ALL[] = {0x2E3440, 0xC0392B, 0x2F6E8E, 0xE0B040, 0x4E7F5A}; Add(out, piece::UMBRELLA, up.Tipped(-.32), Rgb(ALL[r.Below(5)]), p.size); }
	else if (p.hold == Bag || p.hold == Basket || p.hold == Case) Add(out, p.hold == Bag ? piece::HAND_BAG : p.hold == Basket ? piece::HAND_BASKET : piece::HAND_CASE, up.Tipped(-left * .3), PLAIN, p.size);
	else if (p.hold == Balloon) { Random r = Dice(p.seed, 13); constexpr uint32_t ALL[] = {0xD0452F, 0xE8B02E, 0x3F86C0, 0x5FA04E}; Add(out, piece::BALLOON, up.Tipped(-.10 * m.pace + .05 * std::sin(m.t)).Rolled(.05 * std::sin(m.t * 1.3)), Rgb(ALL[r.Below(4)])); }
	if (p.hold == Cane && !m.pull) { const double z = Dot(other - feet.o, feet.z); Add(out, piece::CANE, Upright(feet, other), PLAIN, 1, {1, 1, std::max(.3, z)}); }
}

int PieceOf(const Someone &p) { return SoftOf(p.body, p.bare, p.seed / 7); }
void AddSoft(List &out, const Someone &p, const Frame &feet, const SoftMotion &s)
{
	const int piece = PieceOf(p);
	const V3 legs = p.skirt && Len(p.legs - BareLegs(p.skin)) < 1e-6 ? BareLegs(LookOf(piece).tone) : p.legs; // Of the same skin as the face.
	Add(out, piece, feet, BothPaints(p.coat, legs), p.size, SoftNumbers(piece, s));
}

/** Somebody of one soft piece. Gives the place of the right hand, where that matters. */
V3 StandSoft(List &out, const Someone &p, const Frame &feet, const Mood &m, const LifeView &v)
{
	using enum SoftClip;
	const bool up = m.umbrella || p.hold == Balloon, grip = p.hold == Bag || p.hold == Basket || p.hold == Case;
	const double own = double(p.seed % 97) / 97, circle = m.t / SOFT_SECONDS + own;
	SoftMotion s;
	s.first = p.hold == Pram ? Push : m.pull ? (up ? PullUmbrella : Pull) : up ? Umbrella : grip ? Grip : p.hold == Hold::Cane ? Cane : p.seed % 2 ? Brisk : Easy;
	s.second = p.hold == Pram ? StandsPush : m.pull ? StandsPull : up ? StandsUmbrella : p.hold != Nothing ? Stands : m.wait && p.year < 2010 && p.seed % 3 == 0 ? Reads : p.year >= 2005 && own < .35 ? Phones : own > .8 ? HandAtSide : Stands; // shortcut: each has one habit; as stiff pieces they change it every 9 seconds. Mix three clips when somebody misses that.
	/* shortcut: in a bend, and in the half second in which they start or stop, their feet slide a little. As stiff pieces they don't: Steps. */
	const int piece = PieceOf(p);
	const double step = SoftStep(piece, s.first) * p.size;
	s.at = m.done / (2 * step); s.then = circle; s.much = Soft(m.pace * 2); s.passed = v.passed * 1.25 * m.pace / (2 * step);
	if (m.pace <= 0 && m.talk > 0 && !up && !m.pull) { s.first = Talks; s.at = circle; s.much = m.talk; s.passed = v.passed / SOFT_SECONDS; }
	else if (m.pace <= 0 && m.spin != 0 && m.spun > 0 && m.spun < 1) { s.at = m.spun * std::abs(m.spin) / 1.8; s.much = .5 * std::sin(Pi * m.spun); } // Small steps on the spot.
	if (m.kick > 0) { s.first = Easy; s.at = .15; s.second = Stands; s.then = circle; s.much = .9 * m.kick; s.passed = 0; } // With the right foot in front, as at the end of a step.
	AddSoft(out, p, feet, s);
	const bool reads = s.second == Reads && m.pace <= 0 && s.much <= 0, phones = s.second == Phones && m.pace <= 0 && s.much <= 0;
	if (p.hold == Nothing && !m.umbrella && !m.pull && !reads && !phones) return feet.o;
	const Frame g = Sized(feet, p.size);
	const std::array<V3, 2> hands = SoftHands(piece, s);
	const V3 hand = g.At(hands[0]), other = g.At(hands[1]);
	if (reads) Add(out, piece::NEWSPAPER, Upright(feet, Mix(hand, other, .5)).Tipped(-.45));
	if (phones) Add(out, piece::PHONE, Upright(feet, other).Tipped(-.6));
	Carry(out, p, feet, m, hand, other, 0);
	return other;
}

/** `feet`: on the ground, x where the person goes. Gives the place of the hand at the side of -y. */
V3 Stand(List &out, const Someone &who, const Frame &feet, const Mood &m, const LifeView &v)
{
	if (v.soft) return StandSoft(out, who, feet, m, v);
	Doll doll(out, who, v, feet.o);
	const Someone &p = doll.p;
	const Frame g = Sized(feet, p.size);
	const Steps gait(m.done, m.whole, (p.body == piece::BODY_LONG ? .46 : p.skirt || p.body == piece::BODY_ELDER ? .47 : .63) * p.size);
	const double turn = Pi * m.done / gait.step, ahead = -std::sin(turn) * m.pace, rest = 1 - Soft(m.pace * 3); // `ahead`: 1 when the left foot is in front.
	/* Who stands puts their weight on one leg, and after a while on the other. */
	const double leans = rest * (2 * Soft(.5 + 1.6 * std::sin(m.t * .33 + p.seed % 9)) - 1), side = .024 * leans + .016 * m.pace * std::cos(turn);
	Frame hip = g.Moved({0, side, .855 - (p.skirt ? .020 : .034) * m.pace + .015 * m.pace * std::cos(2 * turn)}).Turned(-.07 * ahead + .15 * m.look).Rolled(.030 * leans + .012 * m.pace * std::cos(turn));

	struct Step { V3 ankle; double pitch; Frame place; double swings; } step[2];
	/* The ankle above a foot that rolls over its heel or its toes. */
	auto rolled = [&](const Frame &f, double a) { const double x = a > 0 ? BALL : HEEL; return f.o + (f.x * (x - x * std::cos(a) + ANKLE * std::sin(a)) + f.z * (x * std::sin(a) + ANKLE * std::cos(a))) * p.size; };
	const double turns = std::ceil(std::abs(m.spin) / .9);
	for (int i = 0; i < 2; i++) {
		const Steps::Foot foot = gait.Of(i);
		const double k = i ? -1 : 1;
		/* A foot turns after the other while somebody turns on the spot. */
		const double u = m.spun * turns, own = turns > 0 ? (std::floor(u) + Soft((u - std::floor(u)) * 2 - i)) / turns : 0, lag = m.spin * (own - Soft(m.spun)), up = turns > 0 ? std::sin(Pi * std::clamp((u - std::floor(u)) * 2 - i, 0.0, 1.0)) * .03 : 0;
		auto place = [&](double at) {
			const bool ends = at <= 0 || at >= m.whole;
			return (m.way ? m.way(at - m.done) : feet.Moved({at - m.done, 0, 0})).Turned(at <= 0 ? lag : 0).Moved({ends && i == int(p.seed % 2) ? .05 * p.size : 0, k * .082 * p.size, 0}).Turned(k * (ends ? .16 : .06));
		};
		const Frame from = place(foot.from);
		const double off = (p.skirt ? .62 : .95) * m.pace * Soft((foot.stands - .5) * 2);
		step[i] = {rolled(from, off) + from.z * (up * p.size), off, from, foot.swings};
		if (foot.swings > 0) {
			const Frame to = place(foot.to);
			const double on = -.32 * m.pace, s = Soft(foot.swings), q = Mix({off, 0, 0}, {on, 0, 0}, Soft(foot.swings * 1.25)).x;
			step[i].ankle = Mix(rolled(from, off), rolled(to, on), s) + g.z * ((p.skirt ? .022 : .045) * std::sin(Pi * foot.swings)); step[i].pitch = q;
			step[i].place = Frame{Mix(from.o, to.o, s), Norm(Mix(from.x, to.x, s)), {}, from.z}; step[i].place.y = Cross(step[i].place.z, step[i].place.x);
		} else if (const double a = -.32 * m.pace * (1 - Soft(foot.stands / .14)); a < 0 && foot.from > 0) step[i] = {rolled(from, a), a, from, 0};
		if (i && m.kick > 0) { step[i].ankle = step[i].ankle + g.x * (.36 * m.kick) + g.z * (.12 * m.kick); step[i].pitch = -.4 * m.kick; }
	}
	/* Whoever goes around the outside of a bend by the hand of another goes further than their feet count: such a foot is drawn along. */
	for (Step &q : step) { const V3 d = q.ankle - feet.o, flat = d - feet.z * Dot(d, feet.z); if (const double l = Len(flat), most = .56 * p.size; l > most) { const V3 by = flat * (most / l - 1); q.ankle = q.ankle + by; q.place.o = q.place.o + by; } }
	/* Low enough for both legs. */
	double low = 0;
	for (int i = 0; i < 2; i++) { const V3 d = hip.At({0, i ? -.085 : .085, 0}) - step[i].ankle, flat = d - g.z * (Dot(d, g.z) / (p.size * p.size)); const double most = (THIGH + SHANK - .004) * p.size; low = std::max(low, Dot(d, feet.z) - std::sqrt(std::max(0.0, most * most - Dot(flat, flat)))); }
	hip.o = hip.o - feet.z * low;
	for (int i = 0; i < 2; i++) doll.Leg(hip.At({0, i ? -.085 : .085, 0}), step[i].ankle, step[i].place, step[i].pitch, hip.x);

	const double nod = m.talk > 0 ? .05 * m.talk * std::sin(m.t * 3.1) : 0;
	double left = -.42 * ahead + .02 * m.pace, right = .42 * ahead + .02 * m.pace, crook_left = .12 + m.pace * (.16 + .30 * std::max(0.0, -ahead)), crook_right = .12 + m.pace * (.16 + .30 * std::max(0.0, ahead)), down = 0, aside = 0;
	const bool grip = p.hold == Bag || p.hold == Basket || p.hold == Case;
	if (p.hold == Pram) { left = right = .85; crook_left = crook_right = .45; }
	if (p.hold == Cane) { right = .25 + .25 * m.pace * ahead; crook_right = .3; }
	if (m.talk > 0) { left = m.talk * (.55 + .45 * std::sin(m.t * 2.3)) + .08; right = m.talk * .3 * (1 + std::sin(m.t * 1.7 + 2)) + .05; crook_left = .15 + 1.3 * m.talk; crook_right = .15 + 1.1 * m.talk; }
	if (m.umbrella) { left = 1.30; crook_left = .7; } else if (p.hold == Balloon) { left = .9; crook_left = .5; } else if (grip) { left *= .25; crook_left = .08; }
	if (m.pull) { right = .45; crook_right = .25; }
	/* What people do while they stand: they look at their watch or their telephone, or put a hand at their side. Only near enough to see their elbows. */
	const bool grown = p.body != piece::BODY_BOY && p.body != piece::BODY_GIRL, idle = p.fine && grown && rest > 0 && m.talk <= 0 && !m.pull && !m.umbrella && p.hold != Pram && p.hold != Balloon;
	const bool reads = idle && m.wait && p.hold == Nothing && p.year < 2010 && p.seed % 3 == 0;
	double phone = 0;
	if (reads) { left = right = .95 + .02 * std::sin(m.t * .5); crook_left = crook_right = 1.15; down = .24; aside = .10 * std::sin(m.t * .4); }
	else if (idle) {
		const double at = m.t / 9 + double(p.seed % 13) * .37, u = at - std::floor(at), what = Dice(p.seed, static_cast<uint64_t>(static_cast<int64_t>(std::floor(at))), 87).Unit(), e = rest * Soft(std::min(u, 1 - u) * 7);
		auto arm = [&](double &a, double &b, double to, double bend) { a += (to - a) * e; b += (bend - b) * e; };
		if (what < .16 && !grip) { arm(left, crook_left, .98, 1.75); down = .30 * e; aside = .22 * e; }
		else if (what < .50 && p.year >= 2005 && p.hold != Cane) { arm(right, crook_right, .92, 1.55); down = .32 * e; aside = -.12 * e; phone = e; }
		else if (what < .66 && p.hold != Cane) arm(right, crook_right, -.12, .75);
	}
	const Frame chest = hip.Turned(.16 * ahead + .45 * m.look).Rolled(-.045 * leans).Tipped(.03 * m.pace + .008 * std::sin(m.t * 1.4));
	/* The head stays level and looks around a little. */
	doll.Body(chest, -.09 * ahead + .40 * m.look + aside + (reads || phone > 0 ? 0 : .22 * std::sin(m.t * .41 + p.seed % 7) * std::sin(m.t * .17)), nod + down);
	const V3 hand = doll.Reach(chest, 1, left, crook_left), other = doll.Reach(chest, -1, right, crook_right);
	if (reads) Add(out, piece::NEWSPAPER, Upright(chest, Mix(hand, other, .5)).Tipped(-.45));
	if (phone > .3) Add(out, piece::PHONE, Upright(chest, other).Tipped(-.6));
	Carry(out, p, feet, m, hand, other, left);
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
Traveller TravelAt(const Pavement &a, int i, double speed, const LifeView &v, bool doors, Who who, double later = 0) ///< `later`: seconds from now.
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
		const double slot = (a.length + 2 * deep) / speed + r.In(6, 40), u = (v.seconds + later) / slot + start;
		const uint64_t trip = static_cast<uint64_t>(std::floor(u));
		auto door = [&](uint64_t n) { Random q = Dice(a.seed, i, n * 2 + 1); return a.doors[q.Below(static_cast<int>(a.doors.size()))]; };
		const Pavement::Door p = door(trip), q = door(trip + 1);
		const double begun = (double(trip) - start) * slot;
		if (std::abs(p.s - q.s) < 1.5 || !busy(begun, trip)) return {};
		const double x = lane(q.s > p.s), done = (u - double(trip)) * slot * speed;
		way = {{p.s, p.x}, {p.s, x}, {q.s, x}, {q.s, q.x}};
		const std::vector<double> upto = measure();
		if (done > upto.back() - .02) return {};
		return {true, OnLine(way, upto, std::max(done, .02)), OnLine(way, upto, std::min(done + .4, upto.back())), done, begun}; // They look a bit ahead, so that they turn within some frames.
	}
	/* Up on one side and down on the other. */
	const double whole = 2 * (a.length - 1) + lane(true) - lane(false) + lane(true) - lane(false), u = (v.seconds + later) * speed / whole + start;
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
		Someone p = SomeoneOf(a.seed * 977 + i, v, a.work ? 1 : 2);
		if (a.work) { WorkClothes(p, v, r); p.hold = r.Chance(.35) ? Pram : p.hold == Bag || p.hold == Basket ? Nothing : p.hold; }
		const bool slow = p.body == piece::BODY_ELDER || p.body == piece::BODY_GRANNY;
		const double speed = !doors ? 1.15 : slow ? r.In(.7, .85) : r.In(1.1, 1.5);
		const Who who = kind >= .24 && kind < .50 ? Who::Pair : Who::One;
		const Traveller w = TravelAt(a, i, speed, v, doors, who);
		if (!w.there) continue;
		const Frame f = FrameAt(a, w);
		if (!Near(f.o, v)) continue;
		const bool clerk = !a.work && Dress(p, v, HourOf(v, w.begun)); // Without prams, dogs and children.
		Mood m; m.done = w.done; m.pace = 1; m.t = v.seconds + i;
		/* Where their feet are in a bend. Only near the camera, because it is asked for each foot. */
		if (const V3 d = f.o - v.eye; Dot(d, d) < v.fine * v.fine) m.way = [&, speed, who, f](double ahead) { const Traveller q = TravelAt(a, i, speed, v, doors, who, ahead / speed); return q.there ? FrameAt(a, q) : f.Moved({ahead, 0, 0}); };
		const auto beside = [](Mood n, V3 at) { if (n.way) n.way = [way = n.way, at](double ahead) { return way(ahead).Moved(at); }; return n; };
		const bool wet = v.rain > .25 && Dice(p.seed, 14).Unit() < .8;
		if (a.work && p.hold == Pram) {
			/* Its wheel stays on a way that goes up or down. */
			const V3 back = a.along(std::max(0.0, w.at.s - 1)).o, ahead = a.along(std::min(a.length, w.at.s + 1)).o;
			const double rise = (ahead.z - back.z) / std::max(.5, std::hypot(ahead.x - back.x, ahead.y - back.y)) * (Dot(f.x, ahead - back) > 0 ? 1 : -1);
			Stand(out, p, f, m, v); Add(out, piece::BARROW, f.Moved({1.22 * p.size, 0, 1.22 * p.size * rise}).Tipped(-std::atan(rise)), Rgb(0x4E7F5A));
		}
		else if (kind < .10 && !slow && !clerk) {
			/* With a pram. */
			p.hold = Pram; Stand(out, p, f, m, v); const Frame g = f.Moved({1.02 * p.size, 0, 0}); Add(out, piece::PRAM, g, CoatOf(r, v.year));
		} else if (kind < .24 && !slow && !clerk) {
			/* With a dog on a lead. */
			p.hold = Dog; m.pull = true; m.umbrella = wet;
			const V3 hand = Stand(out, p, f, m, v);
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
			Stand(out, p, f, m, v);
			const Someone c = SomeoneOf(p.seed + 5000, v, 0);
			Mood n = beside(m, {.12, -.52, 0}); n.umbrella = false; n.pull = false; n.done += .3; Someone d = c; d.hold = Nothing;
			Stand(out, d, f.Moved({.12, -.52, 0}), n, v);
		} else if (kind < .50 && wide > 1.0 && (!clerk || kind >= .24)) {
			/* Two who talk. */
			m.umbrella = wet; Stand(out, p, f, m, v);
			Someone q = SomeoneOf(p.seed + 7000, v, 1);
			if (!a.work) Dress(q, v, HourOf(v, w.begun));
			Mood n = beside(m, {-.05, -.56, 0}); n.done += .35; n.umbrella = false;
			Stand(out, q, f.Moved({-.05, -.56, 0}), n, v);
		} else { m.umbrella = wet; Stand(out, p, f, m, v); }
	}
}

void PoseCrowd(V3 middle, int people, const SafeFunction<double(double, double)> &ground, const LifeView &v, List &out)
{
	const int rows = std::max(1, static_cast<int>(std::sqrt(people)));
	const double wide = 2.0 * ((people + rows - 1) / rows);
	for (int i = 0; i < people; i++) {
		Random r = Dice(77, i);
		Someone p{};
		p.seed = static_cast<uint64_t>(i) * 131 + 7; p.year = v.year; p.body = piece::BodyOf(i % piece::BODY_KINDS); p.coat = CoatOf(r, v.year); p.size = r.In(.94, 1.04);
		p.legs = Rgb(0x3C4450); Fit(p); p.bare = i % 3 == 0; p.hold = i % 4 == 1 ? Bag : Nothing;
		const bool stands = i % 5 == 0;
		const double speed = r.In(1.1, 1.5), way = i % rows % 2 ? -1 : 1, s = i / rows * 2.0 + r.In(0, 1) + (stands ? 0 : speed * v.seconds), at = s - wide * std::floor(s / wide);
		Frame f; f.o = {middle.x + way * (at - wide / 2), middle.y + (i % rows - (rows - 1) / 2.0) * 1.2, 0}; f.o.z = ground(f.o.x, f.o.y);
		if (way < 0) f = f.Turned(Pi);
		Mood m; m.t = v.seconds + i; if (!stands) { m.done = s; m.pace = 1; }
		Stand(out, p, f, m, v);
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
		Someone p = SomeoneOf(a.seed * 733 + i, v, 1);
		Dress(p, v, HourOf(v, w.begun));
		if (p.skirt) { p.body = v.year < 1965 ? piece::BODY_COAT : piece::BODY_CASUAL; p.legs = Rgb(0x3C4450); Fit(p); if (v.year >= 1965) Season(p, v); }
		p.size = 1;
		Add(out, piece::CYCLE, f, CoatOf(r, v.year));
		for (double x : {-.53, .53}) Add(out, piece::CYCLE_WHEEL, f.Moved({x, 0, .34}).Tipped(w.done / .34));
		/* They pedal, and sometimes let it roll. */
		const double turn = w.done / .34 / 2.6;
		Add(out, piece::CYCLE_CRANK, f.Moved({-.04, 0, .30}).Tipped(turn));
		if (v.soft) { SoftMotion s; s.first = SoftClip::Cycles; s.at = turn / (2 * Pi); s.passed = v.passed * 4.6 / .34 / 2.6 / (2 * Pi); AddSoft(out, p, f, s); continue; }
		Doll doll(out, p, v, f.o);
		const Frame hip = f.Moved({-.24, 0, .95});
		for (double k : {-1.0, 1.0}) {
			const double t = turn + (k > 0 ? 0 : Pi), x = -.04 + .17 * std::cos(t) + .24, z = .30 - .17 * std::sin(t) + .03 - .95; // From the hip to the pedal.
			const double d = std::min(std::hypot(x, z), THIGH + SHIN - .002), to = std::atan2(x, -z);
			const double a1 = std::acos(std::clamp((THIGH * THIGH + d * d - SHIN * SHIN) / (2 * THIGH * d), -1.0, 1.0)), bend = Pi - std::acos(std::clamp((THIGH * THIGH + SHIN * SHIN - d * d) / (2 * THIGH * SHIN), -1.0, 1.0));
			doll.Limb(hip, k, to + a1, bend);
		}
		const Frame body = hip.Tipped(.28);
		doll.Body(body, .10 * std::sin(v.seconds * .5 + i), -.22);
		for (double k : {-1.0, 1.0}) doll.Reach(body, k, 1.12, .3);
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
				Someone p = SomeoneOf(a.seed * 577 + first + j, v, 2);
				Dress(p, v, NOON);
				Mood m; m.t = v.seconds + j * 3.1 + group; m.umbrella = wet;
				m.talk = Soft(std::sin(v.seconds * .35 + 2 * Pi * j / size + group) * 2); // One after another.
				Stand(out, p, stand(x + wide * std::cos(t), y + wide * std::sin(t), t + Pi), m, v);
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
				Someone p = SomeoneOf(a.seed * 577 + first + j, v, 0); p.hold = Nothing;
				const double k = j ? 1 : -1, yaw = way + (j ? Pi : 0), kick = (on == (j == 0)) ? std::exp(-u * 7) : std::exp(-(1 - u) * 5);
				Mood m; m.t = v.seconds * 2 + j; m.kick = kick; m.talk = .3;
				Stand(out, p, stand(x + k * room * std::cos(way), y + k * room * std::sin(way), yaw), m, v);
			}
			const double at = (on ? -1 + 2 * u : 1 - 2 * u) * (room - .32);
			const Frame f = stand(x + at * std::cos(way), y + at * std::sin(way), way);
			Add(out, piece::BALL, f.Moved({0, 0, .11 + .5 * 4 * u * (1 - u) * (group % 2 ? 1 : .15)}).Tipped((on ? at : at) / .11), PLAIN);
		} else {
			Someone p = SomeoneOf(a.seed * 577 + first, v, r.Chance(.2) ? 0 : 2);
			Dress(p, v, NOON);
			const bool young = p.body == piece::BODY_BOY || p.body == piece::BODY_GIRL;
			const double speed = young ? 1.9 : p.hold == Cane ? .7 : r.In(.8, 1.1);
			const Roaming w = Roam(a.seed, first, v.seconds, a.radius, speed, young ? 3 : 12, free);
			const Frame f = stand(w.x, w.y, w.yaw);
			if (!Near(f.o, v)) continue;
			Mood m; m.done = w.done; m.pace = w.pace; m.t = v.seconds + first; m.umbrella = wet && !young; m.whole = Len(w.b - w.a); m.spin = std::remainder(w.after - w.before, 2 * Pi); m.spun = std::clamp(w.now / TURN, 0.0, 1.0);
			Stand(out, p, f, m, v);
		}
	}
}

void PoseSitter(const Frame &seat, uint64_t seed, const LifeView &v, List &out, bool drives, bool far)
{
	const bool near = Near(seat.o, v);
	if (!near && !far) return;
	Someone p = SomeoneOf(seed * 389 + 3, v, 1);
	Dress(p, v, NOON);
	/* Soft skirts lie over the knees. Those to the shoes, and all stiff ones, can't. */
	if (p.skirt && (!v.soft || p.body == piece::BODY_LONG || p.body == piece::BODY_GRANNY)) { p.body = v.year < 1965 ? piece::BODY_GENT : piece::BODY_CASUAL; p.legs = Rgb(0x47525C); Fit(p); Season(p, v); }
	if (!near) { out.push_back({p.body == piece::BODY_WORKER || p.body == piece::BODY_CASUAL ? piece::SITTER_CAP : piece::SITTER_HAT, seat, 1, p.coat, PLAIN}); return; }
	p.size = 1;
	Random r = Dice(seed, 21);
	const double t = v.seconds + r.In(0, 60);
	if (v.soft) {
		const bool reads = r.Chance(.35) && !drives;
		const Frame feet = seat.Moved({0, 0, -.45});
		SoftMotion s; s.first = reads ? SoftClip::SitsReads : drives ? SoftClip::SitsDrives : SoftClip::Sits; s.at = t / SOFT_SECONDS; s.passed = v.passed / SOFT_SECONDS;
		AddSoft(out, p, feet, s);
		if (reads) { const std::array<V3, 2> hands = SoftHands(PieceOf(p), s); Add(out, piece::NEWSPAPER, Upright(seat, feet.At(Mix(hands[0], hands[1], .5))).Tipped(-.35)); }
		return;
	}
	Doll doll(out, p, v, seat.o);
	const Frame hip = seat.Moved({0, 0, .055}), body = hip.Tipped(-.08 + .02 * std::sin(t * .5)).Turned(.12 * std::sin(t * .23));
	const bool reads = r.Chance(.35) && !drives;
	doll.Body(body, reads ? .08 * std::sin(t * .4) : (drives ? .15 : .45) * std::sin(t * .31) * std::sin(t * .13), reads ? .28 : .03);
	/* Feet on the ground, .45 m below the seat. */
	for (double k : {-1.0, 1.0}) doll.Limb(hip, k, 1.52, 1.47 + .12 * (k > 0) + (r.Chance(.4) ? .06 * Soft(std::sin(t * 5)) : 0));
	const V3 a = doll.Reach(body, 1, reads || drives ? 1.0 : .62, reads || drives ? 1.0 : .7), b = doll.Reach(body, -1, reads || drives ? 1.0 : .55, reads || drives ? 1.0 : .6);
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
	Someone p = SomeoneOf(e.seed, v, e.carry >= 0 ? 1 : 2);
	double d = t * e.speed, way = 1; bool full = false;
	Mood m; m.pace = 1; m.t = v.seconds + double(e.seed % 97); m.done = d;
	if (e.carry >= 0) {
		/* To and fro. Before each way they rest, take something up or put it down, and turn. */
		const double half = PICK + total / std::min(e.speed, total / START) + START, u = std::fmod(t, 2 * half), now = std::fmod(u, half);
		way = u < half ? 1 : -1; full = (now > PICK * .4) == (way > 0);
		const Going g = GoneAt(total, e.speed, now - PICK);
		d = way > 0 ? g.done : total - g.done; m.done = g.done; m.pace = g.pace; m.whole = total;
		m.spin = Pi; m.spun = std::clamp((now - PICK + TURN) / TURN, 0.0, 1.0);
		Random r = Dice(e.seed, 6);
		WorkClothes(p, v, r); p.hold = full ? Pram : Nothing;
	} else if (d >= total) return false;
	else Dress(p, v, HourOf(v, e.begun));
	/* They look a bit ahead, so that they turn softly at a corner. */
	auto at = [&](double q) {
		V3 ahead = PlaceOn(e.line, std::clamp(q + .35, 0.0, total)) - PlaceOn(e.line, std::clamp(q - .15, 0.0, total)); ahead.z = 0;
		Frame f; f.o = PlaceOn(e.line, std::clamp(q, 0.0, total));
		if (Len(ahead) > 1e-4) f.x = Norm(ahead) * way;
		f.y = Cross(f.z, f.x);
		return f.Turned(-m.spin * (1 - Soft(m.spun)));
	};
	const Frame f = at(d);
	if (!Near(f.o, v)) return true;
	m.way = [&](double ahead) { return at(d + ahead * way); };
	m.umbrella = v.rain > .25 && e.carry < 0 && Dice(p.seed, 14).Unit() < .8;
	Stand(out, p, f, m, v);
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
		Someone p = SomeoneOf(seed, v, 1);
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
			m.look = turn; m.wait = true;
			Stand(out, p, w.frame, m, v);
			continue;
		}
		const double lean = .022 * std::sin(t * .55);
		q.frame = w.frame.Turned(turn).Rolled(lean).Tipped(.012 * std::sin(t * .37));
		out.push_back(q);
		if (n % 5 == 2) Add(out, seed % 3 ? piece::HAND_CASE : piece::HAND_BAG, w.frame.Moved({-.04, .36, seed % 3 ? .34 : .31}), PLAIN); // What they have with them stands beside them.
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
		Someone p = SomeoneOf(who, v, !coats && c.doing < Doing::Drum && r.Chance(.22) ? 0 : 1);
		p.hold = Nothing;
		if (coats) WorkClothes(p, v, r);
		if (c.doing == Doing::Drum || c.doing == Doing::Blow) { if (p.skirt || p.body == piece::BODY_WORKER) p.body = piece::BODY_GENT; p.coat = Rgb(0xB8352F); p.legs = Rgb(0x2F3A4E); Fit(p); }
		const double t = v.seconds + r.In(0, 60);
		/* How far the body bends, and both arms forward. */
		double bend = 0, left = .1, right = .1, hop = 0, turn = 0;
		const double beat = std::sin(t * 5.2);
		SoftMotion s; double pace = 1 / SOFT_SECONDS; // Once around in so many seconds: see WorkOf.
		switch (c.doing) {
			case Doing::Hammer: s.first = SoftClip::Hammers; pace = 1.15; break;
			case Doing::Shovel: s.first = SoftClip::Shovels; pace = 1 / 3.2; break;
			case Doing::Sweep: s.first = SoftClip::Sweeps; pace = 5.2 / (2 * Pi); break;
			case Doing::Point: s.first = SoftClip::Points; pace = .3 / (2 * Pi); break;
			case Doing::Cheer: s.first = SoftClip::Cheers; pace = 7 / (6 * Pi); break;
			case Doing::Wave: s.first = SoftClip::Waves; pace = 6.5 / (2 * Pi); break;
			case Doing::Look: s.first = SoftClip::Reads; left = right = .75; turn = .35 * std::sin(t * .4); break; // With a drawing.
			case Doing::Drum: left = .75 + .18 * std::sin(t * 9); right = .75 - .18 * std::sin(t * 9); break;
			case Doing::Blow: right = 1.75 + .03 * beat; left = .15; bend = -.10; break;
			default: s.first = SoftClip::Stands; break;
		}
		s.at = t * pace; s.passed = v.passed * pace;
		if (s.first >= SoftClip::Hammers) { const SoftWork w = WorkOf(s.first, s.at); bend = w.bend; left = w.left; right = w.right; hop = w.hop; turn = w.turn; }
		const Frame g = Sized(c.at.Moved({0, 0, hop}).Turned(turn), p.size);
		V3 a, b; ///< Both hands.
		if (v.soft && c.doing != Doing::Drum && c.doing != Doing::Blow) { // shortcut: who drums or blows is still made of stiff pieces. Make clips of them when somebody misses it, and then a wider table.
			AddSoft(out, p, c.at, s);
			const std::array<V3, 2> hands = SoftHands(PieceOf(p), s); const Frame feet = Sized(c.at, p.size); a = feet.At(hands[0]); b = feet.At(hands[1]);
		} else {
			Doll doll(out, p, v, c.at.o);
			/* The feet stay: the hips go back and down when somebody bends. */
			const Frame legs = g.Moved({-.10 * bend, 0, .855 - .05 * std::abs(bend)}), hip = legs.Tipped(bend);
			doll.Body(hip, 0, -.4 * bend);
			for (double k : {1.0, -1.0}) { const Frame foot = c.at.Moved({.07 * k * p.size * (c.doing <= Doing::Sweep), .095 * k * p.size, hop}).Turned(k * .12); doll.Leg(legs.At({0, k * .085, 0}), foot.At({0, 0, ANKLE * p.size}), foot, 0, legs.x); }
			a = doll.Reach(hip, 1, left); b = doll.Reach(hip, -1, right);
		}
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
		if (moves || (calm && (up || seats.empty())) || (n.tame && !up)) return;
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
		/* The edge of a wood is where they come out. Seen from 800 m, five to six herds on a square kilometre are enough, half as many as until 48: the other half of those squares is empty. */
		const double deer = s.trees < .6 ? .30 : .12;
		if (pick < deer / 2) add(Animal::Deer, 11, 4 + few); else if (pick < deer) {} else if (pick < .40) add(Animal::Fox, 26, 1); else if (pick < .58) add(Animal::Rabbits, 9, 3 + few);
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
		v.fine = 1000;
		for (int n = 0; n < piece::BODY_KINDS; n++) for (int row = 0; row < 2; row++) {
			const int b = piece::BodyOf(n);
			Someone p = SomeoneOf(60 + n + row * 20, v, 1); p.body = b; p.legs = Rgb(0x3C4450); Fit(p); p.bare = b == piece::BODY_TEE || b == piece::BODY_SUMMER;
			if (b == piece::BODY_BOY || b == piece::BODY_GIRL) p.size = .68; else p.size = 1;
			constexpr Hold THINGS[] = {Case, Bag, Cane, Basket, Nothing, Bag, Nothing, Nothing, Balloon, Nothing, Case, Nothing, Bag, Basket}; p.hold = n < 14 ? THINGS[n] : Nothing;
			Frame f; f.o = {row * 2.2, ((piece::BODY_KINDS - 1) / 2.0 - n) * 1.05, 0}; f = f.Turned(Pi + .35);
			Mood m; m.t = n; m.pace = row ? 1 : 0; m.done = n * .33 + seconds * 1.3 * row; m.umbrella = row == 1 && (n == 1 || n == 7);
			Stand(out, p, f, m, v);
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
