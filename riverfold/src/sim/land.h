/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file land.h The land as nature made it, before anyone changes it. */

#ifndef RIVERFOLD_SIM_LAND_H
#define RIVERFOLD_SIM_LAND_H

#include "industry_types.h"
#include "map_settings.h"
#include "vec.h"

#include <array>
#include <bitset>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace rf {

/** Size of the map, in units of 1024 m. */
struct MapSize {
	int width = 2;  ///< From west to east.
	int height = 2; ///< From south to north.

	bool operator==(const MapSize &) const = default;
};

/** Sizes that a player can choose for each side. A size of 64 would fit too. */
constexpr std::array<int, 5> MAP_SIZES = {2, 4, 8, 16, 32};
constexpr int DEFAULT_MAP_SIZE = 8;

/** Can a map have this size? */
bool IsValid(MapSize size);

struct Tree {
	Vec2 pos;
	float size = 1;
	uint8_t kind = 0; ///< 0: willow, 1: broadleaf, 2: poplar, 3: pine, 4: spruce, 5: palm, 6: rainforest tree, 7: cactus, 8: fruit tree, 9: rubber tree, 10: sugar stick, 11: lollipop, 12: candyfloss.
};

constexpr uint8_t LAND_TREE_KINDS = 13;

/** Number of a tree: 256 times its block, plus its place in the list of that block. */
using TreeID = uint32_t;

/** Saved games hold these numbers, so add new kinds at the end. */
enum class BuildingKind : uint8_t {
	House, Mill, Barn, Silo, Warehouse,
	/* Parts of industries. */
	Hall,         ///< Long hall with a saw-tooth roof.
	Shed,         ///< Low and simple, for machines or tools.
	Headframe,    ///< Tower with a wheel above the shaft of a mine.
	Heap,         ///< Coal, ore or slag.
	Chimney,
	CoolingTower,
	Tank,         ///< Round and low.
	Column,       ///< Thin and high, as in a refinery.
	Furnace,      ///< Blast furnace.
	PumpJack,     ///< Nodding pump above an oil well.
	LogPile,
	Cabin,        ///< Of foresters.
	RigPlatform,  ///< Stands in the sea.
	Bank,
	Headquarters, ///< Of a company. The height tells how far it has grown.
	/* These stand on new maps from the start. */
	Lighthouse,
	Transmitter,  ///< Thin mast on a hill.
	End
};

struct Building {
	BuildingKind kind;
	std::string name;
	std::string place; ///< Name for a station beside it.
	Vec2 pos;
	double heading = 0;
	Vec2 half_size; ///< x along the heading, z across.
	double height = 0; ///< To the eaves.
};

/* ---- What new maps hold. The River Bend has none of these. ---- */

/** Place for a town. The rules for towns build it. */
constexpr size_t MAX_TOWN_NAME = 31; ///< Bytes.

struct TownSite {
	std::string name;
	Vec2 centre;
	int size = 0;       ///< Of OpenTTD: 3 is small, 19 medium and 35 large. A city grows to twice as many houses.
	bool city = false;
	double radius = 0;  ///< Space that is kept free for it.
	uint32_t people = 0; ///< A guess at how many will live there.
};

struct IndustrySite {
	IndustryKind kind = IndustryKind::Farm;
	Vec2 pos;
	double heading = 0;
	double radius = 0;           ///< Of its own ground.
	uint32_t town = 0;           ///< In Land::Towns(), the closest one.
	std::string name;
	uint32_t first_building = 0; ///< In Land::Buildings(). The first one is the main building.
	uint32_t buildings = 0;      ///< How many.
};

/** Field of a farm, with straight sides. */
struct Field {
	std::array<Vec2, 4> corners; ///< Counterclockwise.
	uint32_t industry = 0;       ///< In Land::Industries().
	uint8_t crop = 0;            ///< From 0 to 8, as the field types of OpenTTD: from ploughed earth over green to ripe.
	uint8_t fence = 0;           ///< 0: none, 1: hedge, 2: hedge with a gate, 3: wooden fence, 4: wall, 5: high hedge, 6: rails.
};

enum class GroundCover : uint8_t { Grass, Rough, Rocks, Field, Wood, Shore, Water, Desert };

/** Parts of the sub-tropical climate, like TropicZone in OpenTTD. Other climates are Normal everywhere. */
enum class LandZone : uint8_t { Normal, Desert, Rainforest };

/** Square of 128 m. Heights are whole millimetres. */
struct LandBlock {
	static constexpr int CELLS = 64;

	std::array<int32_t, CELLS * CELLS> heights{};
	std::bitset<CELLS * CELLS> river; ///< Under water: a river, a lake or the sea.
	std::vector<Tree> trees;
};

class MapPlan;

/** Height between four samples. Each cell is split along the diagonal from (0, 0) to (1, 1). */
double InterpolateHeight(double h00, double h10, double h01, double h11, double fx, double fz);

/** Smooth random hills. Gives values from -1 to 1, repeatable for a seed. */
double ValueNoise(Vec2 p, uint32_t seed);

/**
 * The shape of the land. Every place follows from the seed alone, so it does not matter in which order
 * places are asked for, or on which computer. That is why a big map only needs memory and time for the
 * parts that are in use. It never changes after it is made, so several threads can use it.
 *
 * The River Bend is in the middle of every map. The land goes on beyond the edge, for the view.
 */
class Land {
public:
	/** Goes up when the same seed gives different land. Older saves cannot be used then. */
	static constexpr uint32_t VERSION = 1;
	static constexpr double SPACING = 2.0;           ///< Metres between samples.
	static constexpr double WATER_LEVEL = 10;
	static constexpr double RIVER_HALF_WIDTH = 24;
	static constexpr double BEYOND = 16384;          ///< Metres of land outside the map.

	struct Sample {
		int32_t height;
		bool river;
	};

	/** The land around the River Bend, as in the first versions of the game. */
	Land(uint32_t seed, MapSize size);
	/** A new map by the rules of OpenTTD. */
	Land(uint32_t seed, MapSize size, const MapSettings &settings);
	~Land();

	uint32_t Seed() const { return this->seed; }
	MapSize Size() const { return this->size; }
	int CellsX() const { return this->size.width * 512; }
	int CellsZ() const { return this->size.height * 512; }
	int BlocksX() const { return this->CellsX() / LandBlock::CELLS + 1; } ///< The last block only holds the edge.
	int BlocksZ() const { return this->CellsZ() / LandBlock::CELLS + 1; }
	Vec2 Home() const { return this->home; } ///< South-west corner of the River Bend.

	Sample At(int x, int z) const { return this->At(x, z, UINT32_MAX); }
	double HeightAt(Vec2 p) const { return this->HeightAt(p, UINT32_MAX); }
	std::shared_ptr<LandBlock> MakeBlock(int bx, int bz) const;
	/** Trees of one block, also outside the map. */
	std::vector<Tree> TreesIn(int bx, int bz) const;
	/** Trees of the River Bend in the order of the first saves. */
	const std::vector<TreeID> &HomeTrees() const { return this->home_trees; }
	const std::vector<Building> &Buildings() const { return this->buildings; }

	/** Settings of a new map, or nullptr for the River Bend. */
	const MapSettings *Settings() const;
	/** Rivers, lakes and other details of a new map, or nullptr for the River Bend. */
	const MapPlan *Plan() const { return this->plan.get(); }
	/** Version of the rules that made this land. */
	uint32_t RulesVersion() const;
	/** Height of the water at a sample, or nothing on dry land. */
	std::optional<double> WaterAt(int x, int z) const;
	std::optional<double> WaterAt(Vec2 p) const { return this->WaterAt(static_cast<int>(std::floor(p.x / SPACING + 0.5)), static_cast<int>(std::floor(p.z / SPACING + 0.5))); }
	/** Towns, industries and fields of a new map, always in the same order. Empty for the River Bend. */
	const std::vector<TownSite> &Towns() const;
	const std::vector<IndustrySite> &Industries() const;
	const std::vector<Field> &Fields() const;
	GroundCover CoverAt(Vec2 p) const;

	/** Where are woods? Woods are above about 0.25. */
	double Wood(Vec2 p) const;

	Climate GetClimate() const;
	/** Snow lies above this height. Infinity when there is none. */
	double SnowLine() const;
	/** How much snow lies on ground at a height: from 0 to 1. The edge is not a straight line. */
	double SnowAt(Vec2 p, double height) const;

	LandZone ZoneAt(Vec2 p) const;
	/** How much of the ground is sand: from 0 to 1. The edge is not a straight line. */
	double DesertAt(Vec2 p) const;

	/* Rivers run from west to east, about 4 km apart. River 0 is the one of the River Bend. */
	int FirstRiver() const { return this->first_river; }
	int LastRiver() const { return this->first_river + static_cast<int>(this->rivers.size()) - 1; }
	double RiverCentre(int river, double x) const;
	/** Closest river straight to the north or south, and how far that is. */
	int NearestRiver(Vec2 p, double &distance) const;
	/** Centre of river 0 in the coordinates of the River Bend. */
	static double HomeRiverCentre(double x);

	/** Fingerprint of a part of the heights, to notice a computer that makes different land. */
	uint64_t Checksum() const { return this->checksum; }

private:
	struct River {
		double base = 0, amplitude = 0, length = 1, phase = 0, small_amplitude = 0, small_length = 1, small_phase = 0;
		std::vector<double> centres; ///< At each column of samples, in home coordinates.
	};
	/** Land on one side of a river. */
	struct Bank {
		double away; ///< From the middle of the river.
		bool north;
	};

	std::unique_ptr<const MapPlan> plan;
	uint32_t seed;
	MapSize size;
	Vec2 home;
	int first_column = 0; ///< Column of the first entry in the lists of the rivers, in home coordinates.
	int first_river = 0;
	std::vector<River> rivers;
	std::vector<Building> buildings;
	std::vector<double> grounds; ///< Height of the ground under each building.
	std::unordered_map<uint32_t, std::vector<uint32_t>> buildings_near; ///< For each block, lowest number first.
	std::vector<TreeID> home_trees;
	std::vector<std::vector<Tree>> home_blocks;
	uint64_t checksum = 0;

	int HomeBlock(int bx, int bz) const;
	uint32_t BlockKey(int bx, int bz) const { return static_cast<uint32_t>(bz) * static_cast<uint32_t>(this->BlocksX()) + static_cast<uint32_t>(bx); }
	static double Centre(const River &river, double x);
	int RiverSouthOf(double z, int column) const;
	double AwayFromRiver(const River &river, Vec2 p, double direct) const;
	double Height(Vec2 p, Bank bank, double noise) const;
	double AwayFromWater(int column, int row) const;
	Sample NaturalAt(int x, int z) const;
	void PrepareBuildings();
	void MakeChecksum();
	Sample At(int x, int z, uint32_t before) const;
	double HeightAt(Vec2 p, uint32_t before) const;
	void AddHome();
	void AddPlaces();
	void PlantHome();
	bool PlantTree(Vec2 p, double away, double chance, double size, double pick, std::vector<Tree> &trees) const;
};

} // namespace rf

#endif /* RIVERFOLD_SIM_LAND_H */
