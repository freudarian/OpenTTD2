// Riverfold: the land of the whole 32 x 32 km region.
#pragma once
#include "rv/archive.h"
#include "rv/math.h"
#include "rv/safe.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include <version>

namespace rv {

class MapPlan;
struct FloodFront;

constexpr int REGION_HALF = 16000;                 ///< The region runs from -16,000 to 16,000 m.
constexpr int TILE = 64;                           ///< Edited land is kept in tiles of 64 m, with a height for each metre.
constexpr int TILE_COUNT = 2 * REGION_HALF / TILE; ///< Tiles along one side.

struct LandWork;
class LandTile;
using TilePtr = std::shared_ptr<const LandTile>;

/** Heights that differ from the generated land. Never changed once it is in the map, so other threads can read it.
 * Heights lie on steps of 4 mm, also those that nobody changed: large cities change half the map, so a tile has to be small. */
class LandTile {
public:
	static constexpr int STEPS = 256;       ///< Steps in a metre.
	static constexpr float HIGHEST = 8000;  ///< And as deep.
	/** The level of water that did not come from the map: canals and floods. BY_MAP: as the map says. DRY: none, though the map would have some. Null: BY_MAP everywhere. */
	using Levels = std::array<float, TILE * TILE>;
	static constexpr float BY_MAP = 1e9f, DRY = -1e9f;

	/** @param like What it was before. What is still the same is kept only once. */
	explicit LandTile(const LandWork &from, const LandTile *like = nullptr);

	static int32_t StepOf(double height);
	/** What a height becomes when it is kept. */
	static float Kept(double height) { return float(StepOf(height)) * (1.0f / STEPS); }
	int32_t Step(int i) const { return this->low + (this->wide ? (*this->wide)[size_t(i)] : int32_t(this->above[size_t(i)])); }
	float Height(int i) const { return float(this->Step(i)) * (1.0f / STEPS); }
	uint8_t Keep(int i) const { return this->keep ? (*this->keep)[size_t(i)] : uint8_t(0); } ///< 255 below a road or track, where brushes do nothing.
	bool Free() const { return !this->keep; } ///< Brushes work everywhere.
	bool Wide() const { return bool(this->wide); } ///< It takes three times as much memory.
	int Heavy() const { return int(this->Wide()) + int(bool(this->water)); } ///< Tables of 16 kB beside its own.
	bool Goes(float below) const { return float(this->low) * (1.0f / STEPS) < below; } ///< Whether some of it lies lower than that.
	bool SameHeights(const LandTile &o) const;
	bool SameKeep(const LandTile &o) const { return this->keep == o.keep || (this->keep && o.keep && *this->keep == *o.keep); }

	std::shared_ptr<const Levels> water;

private:
	int32_t low = 0;                          ///< The lowest height.
	std::array<uint16_t, TILE * TILE> above;  ///< Steps above it.
	std::shared_ptr<const std::array<int32_t, TILE * TILE>> wide; ///< In place of those, when more than 256 m lie between the highest and the lowest.
	std::shared_ptr<const std::array<uint8_t, TILE * TILE>> keep;  ///< Null: 0 everywhere.
};

struct LandWork {
	std::array<float, TILE * TILE> height;
	std::array<uint8_t, TILE * TILE> keep;
	std::shared_ptr<const LandTile::Levels> water;
	TilePtr old; ///< What it was made from.
};

struct LandRect { int x0, y0, x1, y1; }; ///< Metres. The end is included.
/** A place in the map that one thread changes while others read it. */
#ifdef __cpp_lib_atomic_shared_ptr
using TileSlot = std::atomic<TilePtr>;
#else
struct TileSlot { ///< The standard library of a Mac has only the older way.
	TilePtr load(std::memory_order o) const { return std::atomic_load_explicit(&this->tile, o); }
	TilePtr exchange(TilePtr now, std::memory_order o) { return std::atomic_exchange_explicit(&this->tile, std::move(now), o); }
private:
	TilePtr tile;
};
#endif
/** Every so many tiles in few bytes: only what differs from the map. */
void SaveLand(Saver &s, const MapPlan &map, const std::vector<std::pair<int, TilePtr>> &tiles, size_t first, size_t step);
constexpr int MOST_HEAVY = 60000;          ///< So many tiles may have water of their own or very high cliffs: 1 GB. Every second tile of a map of 16 km.
/** What all parts of the land in one file may ask for together, so that a file made on purpose can't take all memory. No tile comes twice, or lies far outside the map. */
struct LandRoom {
	std::vector<std::atomic<uint8_t>> taken = std::vector<std::atomic<uint8_t>>(size_t(TILE_COUNT) * TILE_COUNT);
	std::atomic<int> large = MOST_HEAVY;
};
/** Reads them, also those of older versions. False when something is damaged. */
bool LoadLand(Loader &l, const MapPlan &map, std::vector<std::pair<int, TilePtr>> &tiles, LandRoom &room);
/** A place in the map that one thread changes while others read it. */
#ifdef __cpp_lib_atomic_shared_ptr
using TileSlot = std::atomic<TilePtr>;
#else
struct TileSlot { ///< The standard library of a Mac has only the older way.
	TilePtr load(std::memory_order o) const { return std::atomic_load_explicit(&this->tile, o); }
	TilePtr exchange(TilePtr now, std::memory_order o) { return std::atomic_exchange_explicit(&this->tile, std::move(now), o); }
private:
	TilePtr tile;
};
#endif
struct LandChange { int tile; TilePtr before, after; }; ///< Without a tile the land is as it was generated.
LandRect TileRect(int tile);
struct Triangle { Vec3 a, b, c; };

/** Terrace: level steps, each as high as the level given to Apply(). Cliff: the same with walls of bare rock between them.
 * Beach: ground near the height of the water, which is the level, slides into a gentle shore. */
enum class Brush : uint8_t { Raise, Lower, Smooth, Flatten, Slope, Terrace, Cliff, Beach, COUNT };
/** For Brush::Slope: the land goes evenly from the height of a to that of b, and stays level beyond them. */
struct Ramp { Vec3 a, b; };

/** What grows or lies on the land, each from 0 to 1. */
struct Cover { float forest, farm, sand, town, rock, marsh, snow, desert, jungle; };

/** A line on the ground that the land must follow. */
struct Corridor {
	std::vector<Vec3> line; ///< Points at most 2 m apart.
	std::vector<uint8_t> bridge; ///< Leave the land alone at these points.
	double half_width;      ///< Flat part on each side.
	double drop;            ///< How far the land lies below the line.
	bool old = false;       ///< It is already there: land that is closest to it stays as it is.
};

/** The bed of a canal, along its line. */
struct Channel {
	struct Point { Vec2 p; double level, bed, half; bool dig, banks; double fill; double margin = 0.5; }; ///< Heights of the water and the bed, and half the width of the water. Fill: of the ground beside it. Banks: false in water that is there already. Margin: how far the ditch goes past the water.
	std::vector<Point> points; ///< At most 2 m apart.
};

/** The land beside a line with a wall. */
struct WallBed {
	struct Point { Vec2 p, dir; double level; double beyond; bool joins, start; }; ///< Of the middle of the line. Beyond: metres past the end of the wall, or before its start. Joins: another wall is there already.
	std::vector<Point> points; ///< At most 2 m apart.
	double side;               ///< 1: to the left, -1: to the right.
	double from, wide;         ///< Metres from the middle to the side of the line, and to the wall.
	bool steps;
	bool Holds(Vec2 p, double &level) const; ///< Whether this is land behind the wall, and its height.
};

/** Flat ground below a building. */
struct Pad { Vec2 p; double turn, half_width, half_depth, z; }; ///< The width lies across the direction of turn.

/** Runs work(0) to work(count - 1), possibly at the same time. An empty one does them one after the other. */
struct Parallel : SafeFunction<void(int count, const SafeFunction<void(int)> &work)> {
	using SafeFunction::SafeFunction;
	void operator()(int count, const SafeFunction<void(int)> &work) const { if (*this) SafeFunction::operator()(count, work); else for (int i = 0; i < count; i++) work(i); }
};

class Terrain {
public:
	static constexpr double NO_WATER = -1e9;

	explicit Terrain(uint32_t seed);                    ///< The test region.
	explicit Terrain(std::shared_ptr<const MapPlan> map); ///< A new map.

	double Generated(double x, double y) const;     ///< Land before any edit.
	float Sample(int x, int y) const;               ///< Height at a whole metre. Safe on any thread.
	double Height(double x, double y) const;        ///< Height between the whole metres.
	uint8_t Kept(int x, int y) const;
	Cover CoverAt(double x, double y, double height) const;
	double RiverY(double x) const;                  ///< Middle of the river. Only in the test region.
	/** Height of the river, lake or sea above this ground, or NO_WATER. */
	double Water(double x, double y, double ground) const;
	/** The same, with the ground as it is here. */
	double Water(double x, double y) const { return this->Water(x, y, this->Height(x, y)); }
	Vec2 Reach() const { return this->half; }       ///< The land that players can use runs from -Reach() to Reach().
	const MapPlan *Map() const { return this->map.get(); } ///< Null in the test region.
	double RiverDistance(double x, double y) const;

	/**
	 * Use a brush for a short time. The result does not depend on the number of frames in that time.
	 * @param level Height for Brush::Flatten, see Brush for the others.
	 * @param log Gets each tile that changed.
	 * @param when Another number each time. Changes smaller than one step of the land then happen now and then, so that slow brushes work too.
	 */
	void Apply(Brush brush, double x, double y, double radius, double strength, double seconds, double level, const Parallel &parallel, std::vector<LandChange> &log, const Ramp &ramp = {}, uint32_t when = 0);

	/** Fits the land to roads and tracks. Ground below other roads and tracks stays as it is. */
	void Shape(const std::vector<Corridor> &corridors, const Parallel &parallel, std::vector<LandChange> &log);
	/** Digs these canals and fills them with water. The ground beside them was made by Shape. */
	void Dig(const std::vector<Channel> &canals, const Parallel &parallel, std::vector<LandChange> &log);
	/** After a brush: low land stays dry until water reaches it. Gives the places where water comes in. @param log What the brush changed. */
	void Shore(const Parallel &parallel, std::vector<FloodFront> &fronts, std::vector<LandChange> &log);
	/** After land came back as it was: the same for low land beside water that ran in. */
	void Refill(const std::vector<int> &tiles, std::vector<FloodFront> &fronts) const;
	/** Water that runs along a river falls with it: the level that a flood gets in this block. */
	float Falls(int32_t block, float level) const;
	/** Lets water run on by one block from each front, and gives the new fronts. @param left Blocks that water above the sea may still fill. */
	std::vector<FloodFront> Spread(const std::vector<FloodFront> &fronts, int32_t &left, std::vector<LandChange> &log);
	/** Takes the water of a canal away again, and fills the ditch. */
	void Drain(const std::vector<Channel> &canals, std::vector<LandChange> &log);
	/** Makes the ground below buildings flat, with a short bank. Ground below roads stays. @param only_keep Changes no heights, only where brushes may work. */
	void Level(const std::vector<Pad> &pads, bool only_keep, const Parallel &parallel, std::vector<LandChange> &log);
	/** Fills the land between lines and their walls, and gives the land in front its old shape back. @param before Tiles as they were before those lines were built. @param lines Their beds stay as they are. @param front Only the land in front. */
	void Embank(const std::vector<WallBed> &beds, const std::map<int, TilePtr> &before, const std::vector<Corridor> &lines, bool front, const Parallel &parallel, std::vector<LandChange> &log);
	/** Takes away land that would come through these triangles. */
	void Clear(const std::vector<Triangle> &triangles, double below, std::vector<LandChange> &log);
	/** Works out again where brushes may work, after something is gone. Give everything that is near. */
	void Release(const std::vector<int> &tiles, const std::vector<Corridor> &corridors, std::vector<LandChange> &log);
	bool Restore(const std::vector<LandChange> &changes, std::vector<int> &tiles); ///< Undoes changes, unless the land changed again after them.
	uint64_t Digest(size_t first = 0, size_t step = 1) const; ///< Of all land that was changed, or only of each so many tiles.
	bool Prepare(int tile); ///< Works out the heights of a tile that nobody changed yet. Then changing it takes less time. False: that was done before.
	std::vector<std::pair<int, TilePtr>> Edited() const;           ///< All land that differs from the map.
	TilePtr At(int tile) const { return this->tiles[size_t(tile)].load(std::memory_order_acquire); } ///< Null when nobody changed it.
	void Load(int tile, TilePtr now);                              ///< Only while a game is being loaded.
	static std::vector<int> TilesAround(const Corridor &corridor);

	void SetTown(Vec2 centre, double radius) { this->town = centre; this->town_radius = radius; }
	/** So much land has water of its own or very high cliffs that no more may be dug: a file with MOST_HEAVY is refused, as it would take all memory. The rest is for floods and roads that are still to come. */
	bool Full() const { return this->heavy.load() >= MOST_HEAVY - 10000; }
	size_t EditedTiles() const { return this->edited.load(); }
	/** The number of changes until now, and the last one of a tile. For who remembers something about the land: it is still true when no tile of it has a higher number. Only between changes, on the thread that makes them. */
	uint32_t Changes() const { return this->stamp; }
	uint32_t ChangeOf(int tile) const { return this->stamps[size_t(tile)]; }

private:
	TilePtr Find(int tx, int ty) const;
	std::shared_ptr<LandWork> CopyOrGenerate(int tx, int ty) const;
	void Put(int tile, TilePtr now, std::vector<LandChange> &log);
	void Put(int tile, const LandWork &now, std::vector<LandChange> &log);

	uint32_t seed;
	std::shared_ptr<const MapPlan> map;
	Vec2 half{REGION_HALF, REGION_HALF};
	Vec2 town{1e9, 1e9};
	double town_radius = 1;
	std::vector<TileSlot> tiles;
	std::atomic<size_t> edited = 0;
	std::atomic<int> heavy = 0;
	std::vector<uint32_t> stamps;          ///< Of each tile: when it changed for the last time. Not saved.
	uint32_t stamp = 0;
};

} // namespace rv
