// Riverfold: light, weather and seasons. Nothing here is saved and nothing in the rules reads it, so it can't change money, cargo or trains.
// Every computer sees the same weather, because it follows from the number of the map and the time. See Docs/atmosphere.md.
#pragma once
#include "rv/building.h"
#include "rv/map.h"

namespace rv {

/** What each player chooses for the own screen. Never sent to others. */
struct SkyChoices {
	bool night = true;       ///< Otherwise the sun goes to and fro between morning and afternoon.
	double hold = -1;        ///< Stands still at this hour. -1: goes on.
	bool always_fine = false;
	bool seasons = true;     ///< Otherwise it is always summer.
	bool low_snow = true;    ///< In the north the low land is white too in the depth of the winter. Otherwise only the mountains, and what a shower brings.
};

struct Daylight {
	double hour = 12;        ///< From 0 to 24.
	Vec3 sun{0, 0, 1};       ///< The direction to it. Below 0 it has set.
	Vec3 moon{0, 0, -1};
	double day = 1;          ///< 1: full daylight, 0: night. Between them dusk and dawn.
	double glow = 0;         ///< The warm colour of a low sun.
	double stars = 0;
};
/** @param seconds Of play: the tick times World::STEP, and the part of a step that the picture is ahead. */
Daylight DaylightAt(double seconds, const SkyChoices &choices = {});
double HourAt(double seconds, const SkyChoices &choices = {});

/** The time of the year, for trees, fields and snow. */
struct Season {
	double winter = -1;      ///< 1 in the middle of the winter, -1 in the middle of the summer: for MapPlan::SnowAt.
	double bloom = 0, leaves = 1, autumn = 0; ///< From 0 to 1. Leaves: how many are on the trees. Autumn: how far they have changed colour.
};
Season SeasonOf(int32_t day_of_year, Climate climate, const SkyChoices &choices = {});
/** For one tree: some are early, some are late. Firs and palms: don't ask. */
Season SeasonOfTree(const Season &season, uint32_t seed);

struct Weather {
	double clouds = 0;       ///< From 0 to 1.
	double rain = 0, snow = 0; ///< What falls now.
	double thunder = 0;
	double mist = 0;         ///< In the valley.
	double wet = 0;          ///< Streets shine. They dry again in some minutes.
	double white = 0;        ///< Snow on the ground, also that of the mountains.
	double degrees = 15;
	Vec2 wind;               ///< Metres in a second, where it blows to.
	double dust = 0;         ///< In the desert, with wind.
	double Dark() const { return 0.45 * this->clouds * this->clouds + 0.25 * std::max(this->rain, this->snow); } ///< So much daylight is gone.
};
/** How much old snow lies here, from 0 to 1: what WeatherAt puts in white, without fresh snow. For one tree or roof, it is quick. */
double SnowOn(const MapPlan &map, Vec3 p, const Season &season, const SkyChoices &choices = {});
/** The height where it begins here, see MapPlan::SnowFrom. For a picture that compares it with the height of each point. */
double SnowFrom(const MapPlan &map, Vec2 p, const Season &season, const SkyChoices &choices = {});
/** Fresh snow that fell over the whole region lately. It begins on the hills, reaches the coast last, and melts the other way round. */
struct SnowEdge {
	double from = 1e9, soft = 1;                ///< At this height half of the ground is white. Below it by `soft` nothing, above it by `soft` everything.
	double At(double height) const { return SmoothStep(-1, 1, (height - this->from) / this->soft); }
};
/** For a picture: ask it for each 250 m some times in a second, and take the larger one of this and the old snow at each point. WeatherAt has it in `white`. */
SnowEdge FreshSnow(const MapPlan &map, Vec2 p, double seconds, const Season &season, const SkyChoices &choices = {});
/** At one place. About 0.02 ms: ask it for some places around the camera, and not for each house. */
Weather WeatherAt(const MapPlan &map, Vec2 p, double seconds, const Season &season, const SkyChoices &choices = {});

struct Strike { Vec2 p; double second; uint32_t seed; }; ///< A flash of lightning. The thunder comes later: three seconds for each kilometre.
std::vector<Strike> StrikesIn(const MapPlan &map, Vec2 p, double radius, double from, double to, const Season &season, const SkyChoices &choices = {});

/* ---------------------------------------------------------------- Lamps and windows */

double Darkness(const Daylight &light, const Weather &weather); ///< 1: night. Also a heavy shower brings some of it.
/** Lamps of streets, stations and harbours go on one after another. @param seed A number of its own for each lamp. */
bool LampOn(uint32_t seed, double darkness);
/** One window of a building. Homes: people come home, and go to bed one after another. Offices and shops: until they close. */
bool WindowLit(const Building &building, uint32_t window, double hour, double darkness);

} // namespace rv
