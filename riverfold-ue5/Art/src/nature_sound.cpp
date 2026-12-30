// Riverfold: who calls near the camera, and when. See rvart/nature.h.
#include "rvart/nature.h"
#include <algorithm>
#include <cmath>

namespace rv::art {

const VoiceSpec &SpecOf(Voices kind)
{
	static constexpr VoiceSpec ALL[] = {
		{"gull", 3, 13, 190, .30}, {"duck", 3, 17, 90, .26}, {"goose", 2, 24, 170, .24}, {"frog", 3, 7, 60, .20},
		{"cow", 2, 26, 130, .32}, {"sheep", 3, 21, 110, .24}, {"hen", 2, 15, 70, .20}, {"rooster", 1, 75, 170, .28},
		{"drill", 2, 14, 170, .20},
	};
	return ALL[std::min(static_cast<int>(kind), static_cast<int>(Voices::End) - 1)];
}

double NearLoud(double distance, double reach) { const double t = std::clamp(1 - distance / std::max(1.0, reach), 0.0, 1.0); return t * t * (3 - 2 * t); }
double LapLoud(double distance) { return .34 * NearLoud(distance, 85); }
double ReedsLoud(double distance, double wind) { return .22 * NearLoud(distance, 55) * std::clamp((wind - 1) / 7, .15, 1.0); }
double DigLoud(double distance) { return .30 * NearLoud(distance, 160); }

std::vector<Call> CallsIn(const std::vector<Caller> &callers, V3 ear, double from, double to, double night, double rain)
{
	std::vector<Call> out;
	if (!(to > from)) return out;
	from = std::max(from, to - 1); // After a long pause not everything at once.
	for (const Caller &c : callers) {
		const VoiceSpec &spec = SpecOf(c.kind);
		if (Len(c.at - ear) > spec.reach + c.radius) continue;
		Random own(c.seed * 8 + static_cast<uint64_t>(c.kind) + 0x5A1);
		const double every = spec.every * own.In(.8, 1.3);
		/* One call in each stretch of time, somewhere in its first three quarters: never two at once. */
		for (double n = std::floor(from / every); n <= std::floor(to / every); n++) {
			Random r(c.seed * 1000003 + static_cast<uint64_t>(static_cast<int64_t>(n)) * 8 + static_cast<uint64_t>(c.kind));
			const double when = (n + r.In(0, .75)) * every;
			const double luck = r.Unit(), turn = r.In(0, 2 * Pi), away = c.radius * std::sqrt(r.Unit()), pitch = r.In(.95, 1.06);
			const int which = r.Below(spec.kinds);
			if (when <= from || when > to) continue;
			const double awake = c.kind == Voices::Drill ? 1 - night : c.kind == Voices::Frog ? .12 + .88 * night : (1 - .92 * night) * (1 - .6 * rain);
			if (luck > awake) continue;
			const V3 at = c.at + V3{away * std::cos(turn), away * std::sin(turn), 0};
			const double loud = spec.loud * NearLoud(Len(at - ear), spec.reach);
			if (loud > .01) out.push_back({c.kind, which, at, loud, pitch});
		}
	}
	return out;
}

std::vector<Caller> FarmCallers(V3 middle, double radius, uint64_t seed)
{
	Random r(seed ^ 0xFA23);
	std::vector<Caller> out;
	auto one = [&](Voices kind, double part, double wide) { const double a = r.In(0, 2 * Pi); out.push_back({kind, middle + V3{std::cos(a), std::sin(a), 0} * (radius * part) + V3{0, 0, 1}, wide, seed * 4 + out.size()}); };
	one(Voices::Cow, .6, 12);
	if (r.Chance(.6)) one(Voices::Sheep, .6, 10);
	one(Voices::Hen, .25, 5);
	one(Voices::Rooster, .2, 2);
	return out;
}

} // namespace rv::art
