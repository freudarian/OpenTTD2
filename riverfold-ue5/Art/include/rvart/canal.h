// Riverfold: canals, locks and aqueducts. The rules say where they are and how high the water stands. The game draws the water itself.
#pragma once
#include "rvart/safe.h"
#include "line.h"
#include <array>

namespace rv::art {

constexpr double CANAL_HALF = 10, CANAL_DEEP = 4, CANAL_BANK = .6, CANAL_FLAT = 14; ///< Metres: from the middle to the edge of the water, its depth, the ground above the water, and how far that is flat.

struct CanalArt {
	SafeFunction<Frame(double s)> along; ///< The middle, at the water: x forward and y to the left.
	double from = 0, to = 100;            ///< Without the parts in locks, on aqueducts and in natural water.
	SafeFunction<double(double x, double y)> ground; ///< Trees stand on it, 15 to 19 m from the middle. Empty: no trees.
	uint64_t seed = 0;                    ///< Take it from the place of its first point, so that it always looks the same.
	double busy = .5;                     ///< 0: far from everything. 1: in a town, with lamps and benches.
};
struct CanalLook {
	std::vector<Placement> still;
	std::vector<Mark> marks;
};
/** Edges of stone, paths, and what grows and stands there. */
CanalLook BuildCanal(const CanalArt &canal);

/* ---- Locks. ---- */

constexpr double LOCK_LONG = 110, LOCK_GATE_AT = 45, LOCK_HALF = 6, LOCK_SILL = 42; ///< Whole length; from the middle to the hinges of a gate; half the chamber; from the middle to the step below the upper gate. Closed gates point 2.3 m up the water.

struct LockArt {
	Frame middle;                   ///< In the middle of the chamber, x forward. Only its height is not used.
	double before = 0, after = 0;   ///< Heights of the water at both ends.
	uint64_t seed = 0;
};
/** Metres from the middle of the lock to where BuildCanal goes on, before it or after it. At the lower end the lock has longer walls, where the land comes down. */
double LockReach(const LockArt &lock, bool after);
/** Walls, floor, steps and the house of the keeper. */
CanalLook BuildLock(const LockArt &lock);
/** The gates: 0 closed to 1 open. Always the same number of pieces in the same order. */
void PoseLock(const LockArt &lock, double lower, double upper, std::vector<Placement> &out);
/** Corners of the water in the lock, counterclockwise seen from above: two parts in the chamber at `level`, and three outside each gate. They end at the closed gates, and reach a bit into the walls. */
struct WaterPatch { V3 corner[4]; };
static_assert(sizeof(std::array<WaterPatch, 8>) > 0); // The Windows compiler wants it known before it is returned (C4686).
std::array<WaterPatch, 8> LockWater(const LockArt &lock, double level);

/* ---- Aqueducts. ---- */

constexpr double AQUEDUCT_HALF = 11.5, AQUEDUCT_DEEP = 5; ///< From the middle to its outside, and from the water to its lowest beam.

struct AqueductArt {
	enum class Style : uint8_t { Stone, Iron, Steel, Concrete, End } style = Style::Stone;
	SafeFunction<Frame(double s)> along; ///< As for a canal.
	double from = 0, to = 100;
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double s)> free;   ///< Whether a pillar can stand there. Empty when there is nothing below.
};
BridgeLook BuildAqueduct(const AqueductArt &aqueduct);

/** 0: a canal with a lock, 1 to 4: aqueducts of all kinds. `body` gets land and water. */
std::vector<Placement> SampleCanal(int look, Shape &body);
constexpr int CANAL_SAMPLES = 5;

} // namespace rv::art
