// Riverfold: shores that move when the land changes, and water that slowly runs into low land. See Docs/canals.md.
#pragma once
#include "rv/map.h"
#include "rv/terrain.h"

namespace rv {

constexpr int FLOOD_BLOCK = 4;                 ///< Metres. Water runs on by one block at a time.
constexpr int FLOOD_BLOCKS = 2 * REGION_HALF / FLOOD_BLOCK; ///< Along one side of the region.
constexpr int FLOOD_TICKS = 32;                ///< So 2.5 m in a second: half a minute for a field.
constexpr int FLOOD_MOST = 25000;              ///< Blocks, 0.4 km2, that a river, lake or canal can fill. The sea has no limit.
constexpr double FLOOD_DEPTH = 0.05;           ///< Land that lies only so far below the water stays dry.

/** Where water is running in now. */
struct FloodFront {
	int32_t block = 0;                         ///< y * FLOOD_BLOCKS + x.
	float level = 0;                           ///< Of the water that comes.
	auto operator<=>(const FloodFront &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.block, s.level); }
};
inline Vec2 MiddleOf(int32_t block) { return {double(block % FLOOD_BLOCKS * FLOOD_BLOCK - REGION_HALF) + FLOOD_BLOCK / 2, double(block / FLOOD_BLOCKS * FLOOD_BLOCK - REGION_HALF) + FLOOD_BLOCK / 2}; }

struct Flood {
	std::vector<FloodFront> fronts;            ///< In order, each once.
	int32_t left = 0;                          ///< Blocks that rivers, lakes and canals can still fill.
	int32_t wait = 0;
	bool Healthy() const { for (const FloodFront &f : this->fronts) if (f.block < 0 || f.block >= FLOOD_BLOCKS * FLOOD_BLOCKS || !(f.level > -100 && f.level < 1000)) return false; return this->left >= 0 && this->wait >= 0; }
	template <class S, class A> static void Fields(S &s, A &a) { a(s.fronts, s.left, s.wait); }
};

/** What will be under water, for the preview. */
struct FloodPlan {
	bool wet = false;                          ///< Water would come in.
	bool away = false;                         ///< It would run away over more land than FLOOD_MOST, so it is refused.
	double level = 0;
	std::vector<int32_t> blocks;               ///< That will be under water and are dry now, at most 4 * FLOOD_MOST. See MiddleOf().
};
/** Where the water would go if this circle was dug out below the water beside it. Safe on any thread. */
FloodPlan FloodIf(const Terrain &land, Vec2 p, double radius);
/** Where the water that runs in now will go in the end. */
FloodPlan FloodAhead(const Terrain &land, const Flood &flood);

/** Water in one tile of land that did not come from the map: canals, wider rivers and floods. For the picture. Locks are in it with their low water. */
WaterShape WaterMesh(const Terrain &land, int tile);

} // namespace rv
