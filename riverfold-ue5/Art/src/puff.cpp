// Riverfold: rules for trails, smoke, sparks and the lamps of aircraft.
#include "rvart/puff.h"
#include <algorithm>

namespace rv::art {

namespace {

struct SmokeSpec { double each, life, rise, grow, thick; uint32_t light, dark; }; ///< Seconds between two balls, seconds, metres for each second, growth of its width, and colours for little and much work.
constexpr SmokeSpec SMOKE[] = {
	{.16, 3.8, 3.4, 1.3, .42, 0xE9E6E0, 0x5A5654}, {.14, 1.9, 1.7, .75, .22, 0xA8A6A4, 0x55524F},
	{.34, 8.5, 2.2, 1.3, .42, 0xC9C5BE, 0x4C4947}, {.30, 5.0, 1.6, .8, .20, 0xB2B0AE, 0x676462},
	{.12, 1.7, 1.2, 1.9, .34, 0xFFFFFF, 0xFFFFFF}, {.13, 4.5, 2.6, 1.6, .55, 0x3B3836, 0x2A2826},
};

double Hash(uint64_t seed, int64_t i, int k) { Random r(seed * 7919 + static_cast<uint64_t>(i) * 104729 + k * 31); return r.Unit(); }

} // namespace

void PoseSmoke(SmokeKind kind, const Path &path, double size, double work, V3 wind, double now, uint64_t seed, std::vector<Puff> &out)
{
	const SmokeSpec &spec = SMOKE[std::min(static_cast<int>(kind), static_cast<int>(SmokeKind::End) - 1)];
	work = std::clamp(work, 0.0, 1.0);
	if (work <= 0) return;
	const V3 colour = Mix(Rgb(spec.light), Rgb(spec.dark), work);
	const int64_t newest = static_cast<int64_t>(std::floor(now / spec.each)), oldest = static_cast<int64_t>(std::ceil((now - spec.life) / spec.each));
	for (int64_t i = newest; i >= oldest; i--) {
		if (Hash(seed, i, 0) > .35 + .65 * work) continue; // An engine that hardly works puffs now and then.
		const double age = now - static_cast<double>(i) * spec.each, t = age / spec.life, a = Hash(seed, i, 1) * 2 * Pi, side = spec.grow * .35 * age * Hash(seed, i, 2);
		Puff p;
		/* It rises fast and then slower, and the wind takes it along. */
		const double up = spec.rise * (.6 + .4 * work) * (1 - std::exp(-.55 * age)) / .55;
		p.at = path(age) + wind * age + V3{side * std::cos(a), side * std::sin(a), up};
		const double wide = 2 * size * (.8 + .3 * Hash(seed, i, 3)) + spec.grow * age;
		p.size = {wide, wide, wide * .92}; p.way = {std::cos(a), std::sin(a), 0};
		p.colour = Mix(colour, {.75, .75, .76}, t * .5);
		p.thick = spec.thick * (.5 + .5 * work) * std::min(1.0, age / .12) * (1 - t) * (1 - t);
		if (p.thick > .004) out.push_back(p);
	}
}

bool LeavesTrail(Plane plane, double high) { return high > 180 && (plane == Plane::Goldfinch || plane == Plane::Swan || plane == Plane::Arrowtail || plane == Plane::Wren || plane == Plane::Oriole || plane == Plane::Mastodon); }

void PoseTrail(const Path &path, double began, double ended, uint64_t seed, std::vector<Puff> &out)
{
	/* Long balls that lie over each other. It begins a little behind the engine. */
	constexpr double GAP = .12, STEP = .5;
	const double from = std::max(ended, GAP), to = std::min(began, TRAIL_SECONDS);
	for (double a = from; a < to - .01; a += STEP) {
		const double b = std::min(a + STEP, to), m = (a + b) / 2;
		const V3 p = path(a), q = path(b);
		const double length = Len(p - q);
		if (length < .5) continue;
		Puff x;
		const double drop = .06 * m, wave = .10 * m * std::sin(m * 1.7 + static_cast<double>(seed % 100));
		x.at = (p + q) * .5 + V3{0, 0, -drop + wave * .3};
		x.way = Norm(p - q);
		const double wide = .5 + .16 * m;
		x.size = {length * 1.9, wide, wide};
		const double t = m / TRAIL_SECONDS;
		x.colour = {1, 1, 1};
		x.thick = .42 * std::min(1.0, m / .5) * std::pow(1 - t, 1.4);
		if (x.thick > .004) out.push_back(x);
	}
}

void PoseSparks(V3 at, V3 way, double strength, double now, uint64_t seed, std::vector<Puff> &out)
{
	strength = std::clamp(strength, 0.0, 1.0);
	way = Norm(way);
	constexpr double LIFE = .55, STEP = .11;
	const V3 side = Norm(Cross(std::abs(way.z) > .9 ? V3{0, 1, 0} : V3{0, 0, 1}, way)), up = Cross(way, side);
	for (int64_t i = static_cast<int64_t>(std::floor(now / STEP)); static_cast<double>(i) * STEP > now - LIFE; i--) {
		/* Bursts: at a wire only in some seconds. */
		if (Hash(seed, static_cast<int64_t>(std::floor(static_cast<double>(i) * STEP / .7)), 9) > strength * strength + .02 * (strength > 0) || strength <= 0) continue;
		const int count = 1 + static_cast<int>(strength * 4);
		for (int k = 0; k < count; k++) {
			const double age = now - static_cast<double>(i) * STEP, life = LIFE * (.5 + .5 * Hash(seed, i, 10 + k * 5)), t = age / life;
			if (t >= 1) continue;
			const double a = 2 * Pi * Hash(seed, i, 11 + k * 5), wide = .55 * Hash(seed, i, 12 + k * 5), fast = (2 + 4 * strength) * (.6 + .8 * Hash(seed, i, 13 + k * 5));
			const V3 speed = (way + side * (wide * std::cos(a)) + up * (wide * std::sin(a))) * fast, fall{0, 0, -9.8};
			Puff p;
			p.at = at + speed * age + fall * (.5 * age * age);
			p.way = Norm(speed + fall * age);
			p.size = {.05 + .025 * fast, .035, .035};
			p.colour = {1, Mix({.85, 0, 0}, {.30, 0, 0}, t).x, .12};
			p.thick = 1 - t * t;
			out.push_back(p);
		}
	}
}

void PosePlaneLamps(Plane plane, const Frame &frame, bool landing, double now, uint64_t seed, std::vector<Placement> &out)
{
	const double beat = std::fmod(now + static_cast<double>(seed % 97) * .173, 1.3);
	for (const PlaneMark &m : MarksOf(plane)) {
		using K = PlaneMark::Kind;
		if (m.kind == K::Inside || m.kind == K::Engine || m.kind == K::Door) continue;
		const bool lit = m.kind == K::Beacon ? beat < .10 || (beat > .22 && beat < .30) : m.kind != K::Landing || landing;
		const int piece = m.kind == K::Left || m.kind == K::Beacon ? piece::GLOW_RED : m.kind == K::Right ? piece::GLOW_GREEN : piece::GLOW_WHITE;
		out.push_back({lit ? piece : -1, frame.Moved(m.at), std::clamp(m.size, .12, .4) * (m.kind == K::Beacon ? 1.4 : 1), {1, 1, 1}});
	}
}

} // namespace rv::art
