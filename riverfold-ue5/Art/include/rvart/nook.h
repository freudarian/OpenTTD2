// What comes by itself around something that was built: a worn path from a stop to houses, a railing and steps where a street runs above the land, and a dressed corner beside a stop or a depot.
#pragma once

#include "shape.h"
#include "street.h"
#include <vector>

namespace rv::art {

/* ---- Worn paths. ---- */

/** What people walk around, and where they want to go. All in the world. */
struct TrailAsk {
	static constexpr double REACH = 120; ///< Metres around `from` to each side.
	struct Plot { V3 at, ahead; double back, front, half; };       ///< A building with its garden, along `ahead`.
	struct Street { std::vector<V3> line; double half; bool walk; }; ///< Half its width with the pavements. walk: people walk along it. Otherwise nobody crosses it.
	struct Spot { V3 at; double radius; };                         ///< A tree, a platform.
	V3 from;                                                       ///< On a pavement.
	std::vector<V3> goals;                                         ///< On the street before each door.
	std::vector<Plot> plots;
	std::vector<Street> streets;                                   ///< Points at most 2 m apart.
	std::vector<Spot> spots;
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double x, double y)> wet;
};
/** Where people cut a corner: from pavement to pavement over open land, only where that is much shorter than the streets. Paths join. */
std::vector<std::vector<V3>> FindTrails(const TrailAsk &ask);

struct TrailArt {
	std::vector<V3> line;
	uint64_t seed = 0;
	Clime clime = Clime::Mild;
	bool dry = true;                                               ///< Only for Hot, as in WorksArt.
	SafeFunction<double(double x, double y)> ground;
};
/** Bare earth 1.4 m wide in `body`, with grass and stones along it, and steps where it is steep. */
std::vector<Placement> BuildTrail(const TrailArt &art, Shape &body);

/* ---- A street above the land beside it. ---- */

struct LedgeArt {
	SafeFunction<Frame(double s)> along;                           ///< The outer edge of the pavement at its own height, x away from the street and y along it.
	double length = 0;
	uint64_t seed = 0;
	Clime clime = Clime::Mild;
	bool dry = true, city = false;                                 ///< city: iron. Otherwise wood.
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double x, double y, double room)> taken;
};
std::vector<Placement> BuildLedge(const LedgeArt &art);

/* ---- A corner beside something new. ---- */

struct NookArt {
	Frame frame;                                                   ///< The middle, x to the street. Things stand up to NOOK metres from it.
	uint64_t seed = 0;
	int year = 1950;
	Clime clime = Clime::Mild;
	bool dry = true, lamp = false;                                 ///< lamp: no street light is near.
	SafeFunction<double(double x, double y)> ground;
};
constexpr double NOOK = 2.4;
std::vector<Placement> BuildNook(const NookArt &art);

std::vector<Placement> SampleNooks(Shape &body); ///< The corners and a path in the worlds beside each other.

} // namespace rv::art
