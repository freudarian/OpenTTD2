// Riverfold: life on the water near the camera: small boats that move, and what stands along the banks. Only a picture: nothing in the game may depend on it.
#pragma once
#include "rvart/safe.h"
#include "life.h"
#include <span>

namespace rv::art {

/* ---- Along the bank. These stand still, so build them once for a stretch and keep them. ---- */

enum class Water : uint8_t { River, Lake, Sea };
struct BankArt {
	SafeFunction<Frame(double s)> along;            ///< The line where water and land meet, at the height of the water. x points to the water, and z up.
	double length = 0;
	SafeFunction<double(double s, double x)> height; ///< Of the land and the bottom above the water, x metres from that line: below 0 in the water. Without it a gentle bank.
	SafeFunction<bool(double x, double y)> taken;    ///< True on the map where something of the game stands or ships sail. Asked for a few places of each thing.
	Water water = Water::Lake;
	LifeLand land = LifeLand::Mild;
	double houses = 0;                                ///< 0 to 1: how close a town is. It brings jetties, huts and people.
	double wild = 1;                                  ///< 0 to 1: how much grows and lies there.
	double lush = 0;                                  ///< 0 to 1: groups of bushes and tall grass up to 14 m behind the reeds of a river or a lake. 0: as until version 43.
	SafeFunction<double(double x, double y)> sandy;  ///< On the map, 0 to 1: how much of the ground is sand. Without it: a beach at the sea, and earth elsewhere.
	bool people = true;                               ///< Anglers. Leave them out at night and in heavy rain, or in winter.
	int year = 1950;
	uint64_t seed = 0;
};
constexpr double JETTY_ABOVE = .7;
std::vector<Placement> BuildBank(const BankArt &bank);

/** Wet ground, shallow water, foam and small waves: a thin strip over both sides of the line, for M_Shore. See SHORE.md. */
struct ShorePoint {
	V3 at;                   ///< On the map, a little above the land or the water.
	float across = 0;        ///< Metres from the line: above 0 on the water.
	float high = 0;          ///< Of the ground above the water, in metres.
	float sand = 0, waves = 0, there = 1; ///< 0 to 1: sand or earth, how strong the waves are, and 0 where the strip ends.
};
struct ShoreStrip { std::vector<ShorePoint> points; std::vector<uint32_t> triangles; }; ///< Seen from above they go around to the left.
/** Uses along, length, height, water and sandy. `there(x, y)`: false at walls, docks and locks, and beyond the square that it is made for. */
ShoreStrip BuildShoreStrip(const BankArt &bank, const SafeFunction<bool(double x, double y)> &there);
struct ShoreLook { V3 colour; double opacity = 0, rough = .5; };
double LandHash(double x, double y);  ///< RvHash and RvNoise of the materials: change them together.
double LandNoise(double x, double y);
/** What M_Shore gives at a place: the same sum as in the material, to draw pictures without the engine. White: how much snow lies there, 0 to 1. */
ShoreLook ShoreAt(const ShorePoint &p, double seconds, double white = 0);

/* ---- On the water. ---- */

enum class SmallBoat : uint8_t { Rowing, Sailing, Fishing, Canoe, Swan };
/** The round that one boat makes. Keep it as long as its water is near the camera. */
struct Course {
	SmallBoat boat = SmallBoat::Rowing;
	V3 middle;              ///< On the water.
	double turn = 0, long_ = 20, wide = 8; ///< An ellipse: the way of its long half, and both halves.
	double speed = 1;       ///< Metres a second. Below 0: the other way around.
	uint64_t seed = 0;
	LifeLand land = LifeLand::Mild;
};
struct Pond {
	V3 middle;              ///< On the water.
	double radius = 100;    ///< Where to look for room.
	SafeFunction<bool(double x, double y)> free; ///< On the map: true only on water at least 4 m from the shore, and not where ships sail or wait.
	Water water = Water::Lake;
	LifeLand land = LifeLand::Mild;
	int most = 3;           ///< Boats. Often there are fewer.
	int year = 1950;
	uint64_t seed = 0;
};
/** Looks for rounds with enough room. Asks `free` a few hundred times: do it once, on a worker. They never meet. */
std::vector<Course> PlanBoats(const Pond &pond);
/** Each frame. `wind`: the way in which it blows, in radians on the map. At night and in a storm leave them all out. */
void PoseBoats(std::span<const Course> all, const LifeView &view, double wind, std::vector<Placement> &out);
/** Now and then a fish jumps. For the middle of a square with water. */
void PoseFish(V3 middle, double radius, const SafeFunction<bool(double x, double y)> &free, uint64_t seed, const LifeView &view, std::vector<Placement> &out);

/** 0 a lake near a town, 1 a wild river, 2 a beach, 3 the toy world, 4 all boats and things. `body` gets land and water. */
std::vector<Placement> SampleShore(int which, double seconds, Shape &body);

} // namespace rv::art
