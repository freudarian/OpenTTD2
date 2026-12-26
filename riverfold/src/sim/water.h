/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file water.h Where ships can sail, canals, and the way over water. Adapted from src/pathfinder/water_regions.cpp and yapf_ship.cpp of OpenTTD. */

#ifndef RIVERFOLD_SIM_WATER_H
#define RIVERFOLD_SIM_WATER_H

#include "economy.h"
#include "road.h"

#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace rf {

class World;

namespace rules {
	constexpr double WATER_CELL = scale::METRES_PER_TILE; ///< Ships look for their way over squares of this size.
	constexpr double SHIP_ROOM = 9;              ///< Metres of water that a ship needs at each side.
	constexpr double WATER_STEP = 0.3;           ///< Water that differs more in height from one square to the next is a fall.
	constexpr double CANAL_HALF_WIDTH = 8;       ///< Of the water.
	constexpr double CANAL_BANK = 12;            ///< From the middle to the outer edge of the path beside it.
	constexpr double CANAL_DEPTH = 3;
	constexpr double CANAL_FREEBOARD = 0.8;      ///< Height of the bank above the water.
	constexpr double CANAL_MAX_FILL = 5;         ///< The water is at most this far above the ground. Beyond that, an aqueduct is built.
	constexpr double CANAL_MAX_CUT = 20;
	constexpr double CANAL_MAX_LENGTH = 6000;    ///< In one go.
	constexpr double CANAL_MIN_RADIUS = 60;
	constexpr double AQUEDUCT_DEPTH = 4;         ///< From the water to what must fit below an aqueduct.
	constexpr double LOCK_RISE = 8;              ///< The most that a lock can do: one level of OpenTTD.
	constexpr double LOCK_SPACE = 48;            ///< Metres between two locks, and to the end of a canal. A lock takes three tiles in OpenTTD.
	constexpr Money CANAL_PER_METRE = 3750;      ///< 5,000 for a tile in OpenTTD, at the price level of Riverfold.
	constexpr Money AQUEDUCT_PER_METRE = 7500;
	constexpr Money LOCK_PRICE = 90000;
	constexpr Money CANAL_DEMOLITION_PER_METRE = 3750;
}

/** Where the water of a canal changes its height. */
struct CanalLock {
	double at = 0;
	double before = 0; ///< Level towards the start of the canal.
	double after = 0;
};

/** What a canal leads to at one end. At most one of these is set. */
struct CanalEnd {
	bool water = false;           ///< Sea, a lake or a river.
	CanalID canal = INVALID_ID;   ///< Another canal, at the distance "at".
	double at = 0;

	bool operator==(const CanalEnd &) const = default;
};

/** Water that a player dug. Every ship may use it, as in OpenTTD. */
struct Canal {
	CompanyID owner = 0;
	CanalEnd start, end;
	double level = 0;             ///< Of the water at the start.
	std::vector<CanalLock> locks; ///< In order.
	std::shared_ptr<const RoadShape> shape; ///< A bridge in it is an aqueduct.

	double Length() const { return this->shape->alignment.HorizontalLength(); }
	double LevelAt(double at) const;
	WaterPlace At(CanalID id, double at) const;
	StructureType StructureAt(double at) const { return rf::StructureAt(this->shape->spans, at); }
};

/** Way over the water. */
struct WaterPath {
	bool found = false;
	size_t target = 0;              ///< Number of the goal.
	double length = 0;
	std::vector<WaterPlace> points; ///< In order. Two points above each other are a lock.
};

/**
 * Natural water as squares, and which of them a ship can reach. It works out blocks of 16 by 16 squares when
 * somebody asks for them, so the size of the map hardly matters.
 */
class WaterMap {
public:
	static constexpr int SIDE = 16; ///< Squares along one side of a block.

	struct Patch {
		Vec2 middle;
		int cell = 0; ///< One of its squares.
	};
	struct Block {
		std::array<float, SIDE * SIDE> levels;    ///< NaN where no ship fits.
		std::array<uint8_t, SIDE * SIDE> patches; ///< Water in this block that belongs together. 0: none.
		std::vector<Patch> list;                  ///< Of patch 1 and so on.
	};

	/** Something on the ground changed here. */
	void Forget(const World &world, Vec2 pos);
	void Clear() { this->blocks.clear(); }

	std::optional<double> LevelAt(const World &world, Vec2 pos) const { return this->LevelOf(world, CellOf(pos.x), CellOf(pos.z)); }
	std::optional<double> LevelOf(const World &world, int x, int z) const;
	/** Middle of the closest square where ships fit. */
	std::optional<WaterPlace> Nearest(const World &world, Vec2 pos, double reach) const;
	/** The shortest way to one of some places. */
	WaterPath FindPath(const World &world, const WaterPlace &from, const std::vector<WaterPlace> &goals) const;

	static int CellOf(double v) { return static_cast<int>(std::floor(v / rules::WATER_CELL)); }
	static Vec2 Middle(int x, int z) { return {(x + 0.5) * rules::WATER_CELL, (z + 0.5) * rules::WATER_CELL}; }

private:
	friend class WaterSearch;

	mutable std::unordered_map<uint32_t, std::shared_ptr<const Block>> blocks;

	const Block &GetBlock(const World &world, int bx, int bz) const;
};

/** What a player asks for. */
struct CanalDraft {
	std::vector<ControlPoint> points; ///< The heights do not matter.
	bool own_level = false;           ///< Give an end that is not at any water the level below. Otherwise it has the level of the other end, or of the ground.
	double level = 0;
};

struct CanalPlan {
	std::string error; ///< Empty when it can be built.
	std::string fix;
	Vec2 where;        ///< Place of the problem.
	Canal canal;
	std::vector<TerrainChange> terrain;
	std::vector<uint32_t> trees;
	std::vector<CostItem> costs;
	Money total = 0;
};

/** Work out a canal with its locks and aqueducts. The ends connect to water or canals close by. */
CanalPlan PlanCanal(const World &world, const CanalDraft &draft, CompanyID company);

/**
 * Check a new road or track against the aqueducts. It can pass below one or above one.
 * @param height Metres that must be free above it.
 * @return The station of the problem.
 */
std::optional<double> HitsAqueduct(const World &world, const Alignment &way, double height);

/** Closest place in a canal, if there is one. */
std::optional<WaterPlace> NearestInCanal(const World &world, Vec2 pos, double reach);

/**
 * Call a function for each ground sample of a canal outside its aqueducts, in order.
 * @param func Gets the sample, its distance to the middle, and the place along the canal.
 */
void ForSamplesOf(const World &world, const Canal &canal, double reach, const std::function<void(uint32_t, double, double)> &func);

} // namespace rf

#endif /* RIVERFOLD_SIM_WATER_H */
