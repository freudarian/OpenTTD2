// Riverfold: life on the water near the camera: small boats that move, and what stands along the banks. Only a picture: nothing in the game may depend on it.
#pragma once
#include "life.h"
#include <span>

namespace rv::art {

/* ---- Along the bank. These stand still, so build them once for a stretch and keep them. ---- */

enum class Water : uint8_t { River, Lake, Sea };
struct BankArt {
	std::function<Frame(double s)> along;            ///< The line where water and land meet, at the height of the water. x points to the water, and z up.
	double length = 0;
	std::function<double(double s, double x)> height; ///< Of the land and the bottom above the water, x metres from that line: below 0 in the water. Without it a gentle bank.
	std::function<bool(double x, double y)> taken;    ///< True on the map where something of the game stands or ships sail. Asked for a few places of each thing.
	Water water = Water::Lake;
	LifeLand land = LifeLand::Mild;
	double houses = 0;                                ///< 0 to 1: how close a town is. It brings jetties, huts and people.
	double wild = 1;                                  ///< 0 to 1: how much grows and lies there.
	bool people = true;                               ///< Anglers. Leave them out at night and in heavy rain, or in winter.
	int year = 1950;
	uint64_t seed = 0;
};
constexpr double JETTY_ABOVE = .7;
std::vector<Placement> BuildBank(const BankArt &bank);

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
	std::function<bool(double x, double y)> free; ///< On the map: true only on water at least 4 m from the shore, and not where ships sail or wait.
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
void PoseFish(V3 middle, double radius, const std::function<bool(double x, double y)> &free, uint64_t seed, const LifeView &view, std::vector<Placement> &out);

/** 0 a lake near a town, 1 a wild river, 2 a beach, 3 the toy world, 4 all boats and things. `body` gets land and water. */
std::vector<Placement> SampleShore(int which, double seconds, Shape &body);

} // namespace rv::art
