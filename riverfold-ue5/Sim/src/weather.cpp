// Riverfold: light, weather and seasons.
#include "rv/weather.h"
#include "rv/addon.h"
#include "rv/tuning.h"

namespace rv {
namespace {
constexpr double DAWN = 5.5, DUSK = 20.5;   ///< Sunrise and sunset.
/** Things that belong to a year repeat every 365 days. 1 at the day, 0 at @p wide days from it. */
double Bump(double day, double at, double wide)
{
	double d = std::abs(std::fmod(day - at + 730, 365.0));
	d = std::min(d, 365 - d);
	return SmoothStep(1, 0, d / wide);
}
double Drift(double seconds, double span) { return std::fmod(seconds, span * 100000) / span; }
Vec2 Prevailing(uint32_t seed) { const double turn = Hash01(3, 8, seed) * 2 * PI; return {Cos(turn), Sin(turn)}; }

/** How much bad weather hangs above a place, from about -1 to 1. Fields of it drift with the wind and change on their way. */
double Front(uint32_t seed, Vec2 p, double seconds)
{
	const Vec2 wind = Prevailing(seed);
	const Vec2 a = p - wind * (seconds * tune::CLOUD_SPEED), b = p - (wind * 0.6 + wind.Left() * 0.5) * (seconds * tune::CLOUD_SPEED);
	const double wide = Noise(a.x / 9000, a.y / 9000, seed + 501), small = Noise(b.x / 3100, b.y / 3100, seed + 502), days = Noise(Drift(seconds, 700), 0.5, seed + 503);
	return 0.75 * wide + 0.35 * small + 0.55 * days;
}
struct Sort { double wetness, degrees, swing; }; ///< How often it rains, the mean of a year, and how far summer and winter are from that.
Sort SortOf(Climate climate)
{
	switch (climate) {
		case Climate::North: return {0.02, 2, 13};
		case Climate::South: return {0.02, 25, 4};
		case Climate::Toy: return {-0.10, 20, 2};
		default: return {0, 10.5, 9.5};
	}
}
/** The mean of this time of the year at the sea. */
double Mean(const Sort &sort, const Season &season) { return sort.degrees - sort.swing * season.winter; }

/** Snow that falls over the whole region at once. Each stretch of time can bring one fall. */
struct Fall { double lies = 0, falls = 0, chill = 0; }; ///< How deep it lies, how hard it falls now, and how cold the air is that comes with it: from 0 to 1.
Fall FallAt(uint32_t seed, double seconds, const Sort &sort, const Season &season)
{
	Fall f;
	const double mean = Mean(sort, season), cold = SmoothStep(8, 2, mean);
	if (cold <= 0) return f;
	const double melt = tune::MELT_SECONDS * (0.3 + 0.7 * SmoothStep(7, 0, mean));
	const int now = int(std::floor(seconds / tune::SNOW_EVERY));
	for (int k = now - 2; k <= now; k++) {
		if (k < 0 || Hash01(k, 1, seed + 509) > tune::SNOW_CHANCE) continue;
		const double much = 0.75 + 0.25 * Hash01(k, 2, seed + 509), begin = (k + 0.6 * Hash01(k, 3, seed + 509)) * tune::SNOW_EVERY, since = seconds - begin;
		if (since < 0) continue;
		const double lies = much * SmoothStep(0, tune::SNOW_LASTS, since) - std::max(0.0, since - tune::SNOW_LASTS) / melt;
		f.lies = std::max(f.lies, lies * cold);
		f.falls = std::max(f.falls, much * cold * SmoothStep(0, 36, since) * SmoothStep(tune::SNOW_LASTS + 22, tune::SNOW_LASTS - 14, since));
	}
	f.chill = std::max(f.falls, SmoothStep(0, 0.6, f.lies));
	return f;
}

/** The part of the land around a place that is sea, from 0 to 1. */
double SeaAround(const MapPlan &map, Vec2 p)
{
	double sum = 0;
	for (int k = 0; k < 12; k++) { const double turn = k * PI / 6, far = k % 2 ? 1300 : 2900; sum += SmoothStep(6, -3, map.Height(p.x + Cos(turn) * far, p.y + Sin(turn) * far)); }
	return sum / 12;
}

/** The height where fresh snow begins. It comes down from the hills while it falls, reaches the coast last, and goes the same way back. */
SnowEdge FreshFrom(const MapPlan &map, Vec2 p, const Fall &fall)
{
	if (fall.lies <= 0) return {};
	const double range = map.SnowRange(), top = map.Highest() / range + 6;
	/* The hills with the first part of it, and low land with the rest, so that both change slowly. */
	const double high = fall.lies < 0.4 ? Lerp(top, 4.5, fall.lies / 0.4) : Lerp(4.5, -7, (fall.lies - 0.4) / 0.6);
	const uint32_t seed = map.Choices().seed;
	return {range * (high + 0.9 * Noise(p.x / 4200, p.y / 4200, seed + 510) + 4 * SeaAround(map, p)), 2.7 * range};
}
/** What falls, from 0 to 1. */
double Falling(double front) { return SmoothStep(0.34, 0.85, front); }
} // namespace

double HourAt(double seconds, const SkyChoices &choices)
{
	if (choices.hold >= 0) return std::fmod(choices.hold, 24.0);
	/* A new game begins at nine in the morning. */
	const double day = tune::LIGHT_DAY * 60.0, light = day * tune::LIGHT_SHARE, dark = day - light;
	const double now = std::fmod(seconds + (9 - DAWN) / (DUSK - DAWN) * light, day);
	if (!choices.night) {
		const double there = std::abs(std::fmod(now / day * 2 + 1.5, 2.0) - 1); // From 0 to 1 and back.
		return 8.5 + 8 * there;
	}
	if (now < light) return DAWN + (DUSK - DAWN) * now / light;
	return std::fmod(DUSK + (24 - DUSK + DAWN) * (now - light) / dark, 24.0);
}

Daylight DaylightAt(double seconds, const SkyChoices &choices)
{
	Daylight d;
	d.hour = HourAt(seconds, choices);
	/* The sun rises in the east, stands in the south at 13 o'clock, and goes down in the west. */
	const double turn = d.hour >= DAWN && d.hour <= DUSK ? (d.hour - DAWN) / (DUSK - DAWN) * PI : PI + std::fmod(d.hour - DUSK + 24, 24.0) / (24 - DUSK + DAWN) * PI;
	const double top = 0.95; // 54 degrees: high enough for light in narrow streets, low enough for shadows.
	d.sun = {Cos(turn) * EAST, -Sin(turn) * Cos(top), Sin(turn) * Sin(top)};
	d.moon = {-d.sun.x, -std::abs(d.sun.y), -d.sun.z};
	d.day = SmoothStep(-0.16, 0.16, d.sun.z);
	d.glow = SmoothStep(-0.35, 0.0, d.sun.z) * SmoothStep(0.42, 0.08, d.sun.z);
	d.stars = SmoothStep(-0.10, -0.32, d.sun.z);
	return d;
}

Season SeasonOf(int32_t day, Climate climate, const SkyChoices &choices)
{
	Season s;
	if (!choices.seasons) return s;
	s.winter = Cos((day - 15) * (2 * PI / 365));
	if (climate == Climate::South) return s; // Always green. Its dry places have their own colours.
	const double late = climate == Climate::North ? 14 : 0; // Spring comes later, and autumn earlier.
	s.bloom = Bump(day, 118 + late, 32);
	s.leaves = SmoothStep(82 + late, 128 + late, day) * SmoothStep(326 - late, 288 - late, day);
	s.autumn = SmoothStep(248 - late, 292 - late, day);
	if (climate == Climate::Toy) s.leaves = std::max(s.leaves, 0.6); // Paper leaves don't all fall.
	return s;
}

Season SeasonOfTree(const Season &season, uint32_t seed)
{
	Season s = season;
	const double shift = Hash01(int32_t(seed), 1, 77) * 0.5;
	auto own = [&](double v) { return SmoothStep(shift, shift + 0.5, v); };
	s.bloom = own(season.bloom); s.leaves = own(season.leaves); s.autumn = own(season.autumn);
	return s;
}

SnowEdge FreshSnow(const MapPlan &map, Vec2 p, double seconds, const Season &season, const SkyChoices &choices)
{
	return choices.always_fine ? SnowEdge{} : FreshFrom(map, p, FallAt(map.Choices().seed, seconds, SortOf(map.Choices().climate), season));
}
double SnowOn(const MapPlan &map, Vec3 p, const Season &season, const SkyChoices &choices) { return map.SnowAt(p.x, p.y, p.z, season.winter, choices.low_snow ? 1 : 0); }
double SnowFrom(const MapPlan &map, Vec2 p, const Season &season, const SkyChoices &choices) { return map.SnowFrom(p.x, p.y, season.winter, choices.low_snow ? 1 : 0); }

Weather WeatherAt(const MapPlan &map, Vec2 p, double seconds, const Season &season, const SkyChoices &choices)
{
	Weather w;
	const MapChoices &c = map.Choices();
	const uint32_t seed = c.seed;
	const Sort sort = SortOf(c.climate);
	const double height = map.Height(p.x, p.y), hour = HourAt(seconds, choices), night = SmoothStep(-0.2, 0.3, -DaylightAt(seconds, choices).sun.z);
	const Ground ground = map.GroundAt(p.x, p.y, height);
	const double local = sort.wetness + 0.18 * ground.jungle - 0.30 * ground.desert;
	const Fall fall = choices.always_fine ? Fall{} : FallAt(seed, seconds, sort, season);
	auto front = [&](double when) { return Front(seed, p, when) + local; };
	const double now = front(seconds);
	/* Above the snow line it freezes in every month but the warmest. */
	double cold = 0;
	if (map.SnowLine() < 1e8) cold = 12 * SmoothStep(-0.5, 0.5, (height - map.SnowLine()) / std::max(20.0, map.Highest() * 0.15));
	/* Without such a fall the winter air is a little milder, so showers on low land are rain. */
	const double mild = 4 * SmoothStep(8, 2, Mean(sort, season));
	auto warmth = [&](double f, double chill = 0) { return Mean(sort, season) + mild * (1 - chill) - 0.5 * chill * (mild > 0) - cold - height * 0.012 - 3 * SmoothStep(0, 0.8, f); };
	w.degrees = warmth(now, fall.chill) + 2.5 - 6 * night;
	w.clouds = std::max(SmoothStep(-0.35, 0.5, now), std::min(1.0, 1.1 * fall.falls));
	const Vec2 main = Prevailing(seed);
	const double turn = 0.8 * Noise(Drift(seconds, 160), 7.5, seed + 505), gust = 0.5 + 0.5 * Noise(Drift(seconds, 11), 3.5, seed + 506);
	const double steady = 2 + 6 * SmoothStep(-0.2, 0.9, now) + 2 * SmoothStep(30, 260, height), force = steady + 3 * gust;
	const Vec2 to = main * Cos(turn) + main.Left() * Sin(turn);
	const double white = SnowOn(map, {p.x, p.y, height}, season, choices);
	if (choices.always_fine) {
		w.clouds = 0.3 * w.clouds;
		w.wind = to * std::min(force, 4.0);
		w.white = white;
		return w;
	}
	w.wind = to * force;
	/* What falls is snow when it is cold. The nights don't count, or it changes to and fro. */
	auto icy = [&](double f, double chill = 0) { return SmoothStep(4, -1.6, warmth(f, chill)); };
	const double shower = Falling(now), region = fall.falls * (0.65 + 0.35 * SmoothStep(-0.6, 0.6, now)), falls = std::max(shower, region), ice = icy(now, fall.chill);
	w.rain = shower * (1 - ice);
	w.snow = std::max(shower * ice, region); // A shower turns into snow while the cold comes in.
	w.thunder = SmoothStep(0.45, 0.85, now) * SmoothStep(12, 18, warmth(now, fall.chill)) * (1 - ice);
	/* It remembers nothing, so it looks back. The water of a shower dries, and fresh snow melts. */
	const double dry = tune::DRY_SECONDS / (1 + 0.5 * SmoothStep(15, 28, w.degrees));
	for (int k = 0; k <= 16; k++) {
		const double back = k * dry / 16;
		if (back > seconds) break;
		const double f = front(seconds - back);
		w.wet = std::max(w.wet, std::min(1.0, 4 * Falling(f) * (1 - icy(f))) - back / dry);
	}
	const double melt = tune::MELT_SECONDS * SmoothStep(6, 0, warmth(now));
	double fresh = 0;
	if (melt > 1) for (int k = 0; k <= 16; k++) {
		const double back = k * melt / 16;
		if (back > seconds) break;
		const double f = front(seconds - back);
		fresh = std::max(fresh, SmoothStep(0.15, 0.8, f) * icy(f) - back / melt);
	}
	/* What fell over the whole region. */
	fresh = std::max(fresh, FreshFrom(map, p, fall).At(height + 0.3 * map.SnowRange() * Noise(p.x / 92, p.y / 92, seed + 112)));
	w.white = std::max(white, fresh);
	w.wet = std::max(0.0, w.wet) * (1 - w.white);
	/* Mist: in the morning, low beside water, after a clear and quiet night. Not every day. */
	const double morning = hour > 12 ? SmoothStep(22, 24, hour) : SmoothStep(10, 7, hour);
	if (morning > 0) {
		const double low = SmoothStep(1200, 150, map.RiverDistance(p.x, p.y)) * SmoothStep(120, 25, height);
		const double chance = 0.5 + 0.5 * Noise(Drift(seconds, tune::LIGHT_DAY * 60.0), 9.5, seed + 507);
		w.mist = morning * low * SmoothStep(0.35, 0.65, chance) * SmoothStep(6.5, 3.5, steady) * (1 - falls) * (1 - ground.desert);
	}
	w.mist = std::max(w.mist, 0.35 * falls);
	w.dust = ground.desert * SmoothStep(6, 11, force) * (1 - w.wet);
	return w;
}

std::vector<Strike> StrikesIn(const MapPlan &map, Vec2 p, double radius, double from, double to, const Season &season, const SkyChoices &choices)
{
	std::vector<Strike> out;
	if (choices.always_fine || to <= from) return out;
	/* Each square of 3 km can have one in each five seconds. */
	constexpr double SLOT = 5, CELL = 3000;
	const uint32_t seed = map.Choices().seed + 508;
	for (int t = std::max(0, int(std::floor(from / SLOT))); t * SLOT < to; t++) for (int y = int(std::floor((p.y - radius) / CELL)); y * CELL <= p.y + radius; y++) for (int x = int(std::floor((p.x - radius) / CELL)); x * CELL <= p.x + radius; x++) {
		const uint32_t own = Hash(x, y, seed + uint32_t(t) * 7919u);
		const double second = (t + Hash01(1, 0, own)) * SLOT;
		const Vec2 at{(x + Hash01(2, 0, own)) * CELL, (y + Hash01(3, 0, own)) * CELL};
		if (second < from || second >= to || (at - p).Length() > radius) continue;
		if (Hash01(4, 0, own) < 0.4 * WeatherAt(map, at, second, season, choices).thunder) out.push_back({at, second, own});
	}
	std::sort(out.begin(), out.end(), [](const Strike &a, const Strike &b) { return a.second != b.second ? a.second < b.second : a.seed < b.seed; });
	return out;
}

double Darkness(const Daylight &light, const Weather &weather) { return Clamp01(1 - light.day * (1 - weather.Dark())); }

bool LampOn(uint32_t seed, double darkness) { return darkness > 0.5 + 0.25 * Hash01(int32_t(seed), 5, 78); }

bool WindowLit(const Building &b, uint32_t window, double hour, double darkness)
{
	if (b.empty) return false;
	const uint32_t own = Hash(int32_t(window), int32_t(b.id), b.seed);
	const double one = Hash01(1, 0, own), two = Hash01(2, 0, own), three = Hash01(3, 0, own);
	if (darkness < 0.35 + 0.35 * one) return false;
	const double late = hour < 12 ? hour + 24 : hour; // The evening goes on after midnight.
	const BuildingSpec &spec = SpecOf(b.kind);
	if (spec.homes) {
		if (three < 0.25) return false;                              // Nobody uses this room now.
		if (late > 28.5) return late > 29.2 + 1.8 * two;             // Up early.
		return late < 21.5 + 3.2 * two * two + (three > 0.98 ? 3 : 0);  // And a few read all night.
	}
	switch (LikeOf(b.kind)) {
		case BuildingKind::Hospital: return three < 0.7;
		case BuildingKind::FireStation: return three < 0.5;
		case BuildingKind::Inn: case BuildingKind::Theatre: return late < 23.5 + two;
		case BuildingKind::Chapel: case BuildingKind::Church: return late < 21 + two;
		case BuildingKind::Square: case BuildingKind::Park: return false; // They have lamps.
		case BuildingKind::Shop: case BuildingKind::DepartmentStore: case BuildingKind::Supermarket: return late < 20.5 + 0.7 * two || (three < 0.15 && late < 28);
		default: return (late > 30.5 + two || late < 18 + 3.5 * two * two) || three > 0.95; // Work ends, and somebody forgets a lamp.
	}
}

} // namespace rv
