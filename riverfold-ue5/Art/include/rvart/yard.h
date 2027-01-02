// Riverfold: what lies behind and beside the buildings of a town, and along its pavements. Runs in the game.
#pragma once
#include "rvart/town.h"
#include "rvart/life.h"
#include "rvart/safe.h"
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

/** The walls of a building as BuildTown makes them, which are often smaller than its plot. */
Lot LotOf(const TownArt &art);

struct YardArt {
	YardUse use = YardUse::None;      ///< None: there is no room.
	Frame frame;                      ///< Of the lot, x to the street.
	double x0 = 0, x1 = 0, y0 = 0, y1 = 0; ///< The yard in that frame. x1 is the back of the building.
	double side0 = 0, side1 = 0;      ///< y of the building's own sides.
	bool shared = false;              ///< The neighbour on the side of y1 already has a fence there.
	uint64_t seed = 0;
	int year = 1900;
	Clime clime = Clime::Mild;
	bool dry = true;                  ///< Only for Hot: a desert, and no rainforest.
	Folk folk = Folk::City;           ///< Country: more vegetables.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame` above. Empty when it is flat.
	SafeFunction<bool(double x, double y)> taken;    ///< Whether something else is there, in the same frame. Empty when all is free.
};

/**
 * Finds the room behind a building. Each place belongs to the building that is nearest, so yards never overlap, in any order.
 * `near` has all other buildings within 45 m, and `taken` says whether a road, a track, water or an industry is there (in the world).
 * Fill in seed, year and ground afterwards.
 */
YardArt YardOf(const Lot &mine, std::span<const Lot> near, const SafeFunction<bool(double x, double y)> &taken, double most = 15);
std::vector<Placement> BuildYard(const YardArt &art);

/** One side of a street between two crossings. */
struct PavementArt {
	SafeFunction<Frame(double s)> along; ///< As Pavement::along in life.h: the edge of the asphalt at the height of the pavement, with x away from the road.
	double length = 0, width = 2.4;
	uint64_t seed = 0;                ///< Of the street: both sides get the same trees.
	bool trees = true, lamps = true, baskets = true; ///< Baskets with flowers hang on the lamps of some streets, most of all in villages.
	int year = 1900;
	Clime clime = Clime::Mild;
	Folk folk = Folk::City;           ///< Office: planters and a clock. Country: tubs with flowers, milk cans and a notice board.
	SafeFunction<bool(double x, double y)> taken; ///< Doors of depots, stops, crossings, tracks: in the world.
};
/** Everything stands within .85 m of the road, so that people have the rest. */
std::vector<Placement> BuildPavement(const PavementArt &art);

/** What a lane finds at one place of its edge. */
struct LaneWall {
	double away = 0;                  ///< From the middle of the lane to the wall. 0: no house stands here.
	double edge = 0, door = 1e9;      ///< Along the lane to the end of that house, and to the nearest door on this side.
	V3 colour{1, 1, 1};               ///< Of the clay of that house, for an arch.
};
/** A narrow lane between the houses of a town in the desert (RoadKind::Lane). */
struct LaneArt {
	SafeFunction<Frame(double s)> along; ///< The middle of the lane, upright, with x along it and y to the left.
	SafeFunction<LaneWall(double s, int side)> wall; ///< Side: 1 left, -1 right.
	double length = 0;
	uint64_t seed = 0;
};
constexpr double LANE_FREE = 4.5;     ///< Free for buses and trucks below cloth and arches, over the 6 m where they drive.
/** Lamps on the walls, jars, cloth for shade from wall to wall, and now and then an arch. */
std::vector<Placement> BuildLane(const LaneArt &art);

/** The coach house beside a house, a garage since COACH_GARAGE, and the way to it. */
constexpr int COACH_GARAGE = 1925;
constexpr double COACH_DEEP = 8, COACH_WIDE = 3.6, COACH_OPEN = 2.9, COACH_HIGH = 2.8; ///< Outside, and the gate, which always stands open.
struct CoachArt {
	Frame door;                       ///< The middle of the gate on its floor, upright, with x to the street.
	V3 start;                         ///< Where the way begins, at the pavement.
	int year = 1900;                  ///< In which the house was built.
	Clime clime = Clime::Mild;
	bool dry = true;                  ///< Only for Hot: false where jungle grows.
	uint64_t seed = 0;
	SafeFunction<double(double x, double y)> ground; ///< Height of the land in the world: no grass comes through the floor. Empty when it is flat.
};
std::vector<Placement> BuildCoach(const CoachArt &art);

/** A bit of free ground at a corner of two streets, or between two houses. */
struct PatchArt {
	Frame frame;                      ///< Its middle on the land, with x to the largest street.
	double radius = 2;                ///< Free all around. PatchRoom finds it.
	uint64_t seed = 0;
	int year = 1900;
	Clime clime = Clime::Mild;
};
/** How far the nearest thing is, up to `most`: 0 when the place itself is taken. */
double PatchRoom(const V3 &at, const SafeFunction<bool(double x, double y)> &taken, double most = 6);
/** From 1 m: flowers, a pump, a kiosk, a tree with a bench around it, and from 5 m a small square with a fountain. Empty below 1 m. */
std::vector<Placement> BuildPatch(const PatchArt &art);

/** A lawn that belongs to nobody: the people of the town make something of it. */
struct GreenArt {
	Frame frame;                      ///< Its middle on the land, with x to the nearest street.
	double radius = 8;                ///< Free all around. Up to GREEN_MOST.
	double street = 0;                ///< Metres from there to the pavement of the nearest street. Paved squares only below PLAZA_NEAR.
	uint64_t seed = 0;
	int year = 1900;
	bool city = false;                ///< Between flats and offices: a small park. Else also vegetables, washing and animals.
	bool edge = false;                ///< Where the town ends and the land begins: trees, orchards, vegetables and animals.
	Folk folk = Folk::City;           ///< Office: often a paved square, and nothing of a village. Country: also the village pump.
	Clime clime = Clime::Mild;
	bool dry = true;                  ///< Only for Hot: a desert, and no rainforest.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`. Empty when it is flat.
	SafeFunction<bool(double x, double y)> taken;    ///< A tree that stands there already, in the same frame.
};
constexpr double GREEN_MOST = 15;     ///< The largest circle.
constexpr double GREEN_LEAST = 2.6;
constexpr double PLAZA_NEAR = 3;      ///< Farther from a street a paved square lies loose in the lawn.
enum class Green : uint8_t { Tree, Flowers, Rest, Orchard, Play, Allotment, Washing, Paddock, Pond, Goals, Music, Meadow, Plaza, Pump, Grove, End };
/** What a lawn becomes. The same answer for the same seed. */
Green GreenOf(const GreenArt &art);
std::vector<Placement> BuildGreen(const GreenArt &art);
/** All kinds in rows, for a picture. */
std::vector<Placement> SampleGreens(Clime clime = Clime::Mild, int year = 1930);

/** Parts of a fence from a to b that follow the ground, with parts of 6 m where it is straight. a, b and ground are seen from `frame`. `which` is PICKETS, HEDGE, PLANK_FENCE, GARDEN_WALL or MUD_WALL. */
void FenceLine(std::vector<Placement> &out, const Frame &frame, V3 a, V3 b, int which, V3 tint, const SafeFunction<double(double x, double y)> &ground, const SafeFunction<bool(double x, double y)> &taken = {});

/** A wall of a building, for what grows against it. */
struct WallFoot {
	struct Gap { double y, half, z0, z1; }; ///< A door, a window or a part of the house that stands before it.
	Frame at;                               ///< The middle of the wall at the height of the ground floor, with x out of it.
	double half = 0, high = 0;
	std::vector<Gap> gaps;
	SafeFunction<double(double y)> ground;  ///< Height of the land at its foot, seen from `at`.
};
/** Grass and weeds along its foot, and now and then a vine or ivy where no window is in the way. The same seed with more `grass` or `vines` (0 to 1) keeps what was there, so a house slowly gets covered. */
void Overgrow(std::vector<Placement> &out, const WallFoot &wall, double grass, double vines, uint64_t seed);

/** The colour for a roof of tiles or slates. A town has its own favourites. */
V3 RoofTint(uint64_t town, uint64_t seed, bool slate);

/** Two rows of houses with their backs to each other: `rich` with all of the above. */
std::vector<Placement> SampleQuarter(bool rich, uint64_t seed, Clime clime = Clime::Mild, int year = 1900, bool dry = true);

} // namespace rv::art
