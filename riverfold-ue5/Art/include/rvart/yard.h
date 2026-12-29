// Riverfold: what lies behind and beside the buildings of a town, and along its pavements. Runs in the game.
#pragma once
#include "rvart/town.h"
#include <span>

namespace rv::art {

enum class YardUse : uint8_t { None, Garden, Court };
/** Houses have gardens, and flats, shops and offices courts. */
YardUse YardUseOf(Town kind);

/** The plot of a building: as TownArt::frame, width and depth. */
struct Lot {
	Frame frame;
	double width = 10, depth = 8;
	YardUse use = YardUse::Garden;
};

struct YardArt {
	YardUse use = YardUse::None;      ///< None: there is no room.
	Frame frame;                      ///< Of the building, x to the street.
	double x0 = 0, x1 = 0, y0 = 0, y1 = 0; ///< The yard in that frame. x1 is the back of the building.
	double side0 = 0, side1 = 0;      ///< y of the building's own sides.
	bool shared = false;              ///< The neighbour on the side of y1 already has a fence there.
	uint64_t seed = 0;
	int year = 1900;
	std::function<double(double x, double y)> ground; ///< As TownArt::ground.
	std::function<bool(double x, double y)> taken;    ///< Whether something else is there, in the same frame. Empty when all is free.
};

/**
 * Finds the room behind a building. Each place belongs to the building that is nearest, so yards never overlap, in any order.
 * `near` has all other buildings within 45 m, and `taken` says whether a road, a track, water or an industry is there (in the world).
 * Fill in seed, year and ground afterwards.
 */
YardArt YardOf(const Lot &mine, std::span<const Lot> near, const std::function<bool(double x, double y)> &taken, double most = 15);
std::vector<Placement> BuildYard(const YardArt &art);

/** One side of a street between two crossings. */
struct PavementArt {
	std::function<Frame(double s)> along; ///< As Pavement::along in life.h: the edge of the asphalt at the height of the pavement, with x away from the road.
	double length = 0, width = 2.4;
	uint64_t seed = 0;                ///< Of the street: both sides get the same trees.
	bool trees = true, lamps = true;
	int year = 1900;
	std::function<bool(double x, double y)> taken; ///< Doors of depots, stops, crossings, tracks: in the world.
};
/** Everything stands within .85 m of the road, so that people have the rest. */
std::vector<Placement> BuildPavement(const PavementArt &art);

/** The colour for a roof of tiles or slates. A town has its own favourites. */
V3 RoofTint(uint64_t town, uint64_t seed, bool slate);

/** Two rows of houses with their backs to each other: `rich` with all of the above. */
std::vector<Placement> SampleQuarter(bool rich, uint64_t seed);

} // namespace rv::art
