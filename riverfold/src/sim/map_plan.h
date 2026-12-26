/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file map_plan.h New maps: hills, sea, lakes, rivers, towns, industries, fields and woods. */

#ifndef RIVERFOLD_SIM_MAP_PLAN_H
#define RIVERFOLD_SIM_MAP_PLAN_H

#include "dice.h"
#include "land.h"

#include <array>
#include <limits>
#include <optional>

namespace rf {

/** Smooth noise from about -1 to 1. Unlike ValueNoise(), it shows no squares, also when it is steep. */
double GradientNoise(Vec2 p, uint32_t seed);

/** Point of a river, about 16 m from the next one. */
struct RiverPoint {
	Vec2 pos;
	double surface = 0;    ///< Height of the water. It never rises downstream.
	double half_width = 0;
};

/** River from its spring to the sea, a lake or a larger river. */
struct River {
	std::vector<RiverPoint> points;
};

/** What a lake looks like. */
enum class LakeKind : uint8_t {
	Open,      ///< Only water.
	Wetland,   ///< Pools between rough land.
	WoodedWetland, ///< The same, with trees.
};

/** Lake with a flat surface. */
struct Lake {
	double level = 0;
	LakeKind kind = LakeKind::Open;
	Vec2 low, high; ///< Corners of a box around it.
};

/** Outline of a wood or farm: a circle with a few random waves, as the tree groups of OpenTTD. */
struct Blob {
	Vec2 centre;
	double radius = 0; ///< It never reaches further.
	std::array<double, 4> cosines{}, sines{};

	/** Distance to the edge as a part of the radius there: 0 in the middle, 1 on the edge. */
	double Reach(Vec2 p) const;
};

/** Ground around a farm, divided in squares that can become fields. It follows from the place of the farm, so later fields fit between the first ones. */
struct FarmLand {
	static constexpr int REACH = 5;            ///< Squares on each side of the farm.
	static constexpr int SIDE = 2 * REACH + 1; ///< Squares next to each other.

	Blob land;
	std::array<std::array<Vec2, SIDE + 1>, SIDE + 1> corners;

	/** @param dice From DiceFor(). It is changed. */
	FarmLand(Dice &dice, Vec2 farm, double heading, Climate climate);

	static Dice DiceFor(uint32_t seed, Vec2 farm);
	/** A field with this place, inside the paths of 5 m. */
	Field FieldOn(int column, int row) const;
	/** Fences as from PlantFarmField() in OpenTTD. */
	static uint8_t PickFence(uint32_t roll, Climate climate);
};

bool IsIn(const Field &f, Vec2 p);

/**
 * Plan of a map that is made by the rules of OpenTTD (src/tgp.cpp, src/landscape.cpp, src/town_cmd.cpp,
 * src/industry_cmd.cpp and src/tree_cmd.cpp).
 *
 * Some rules need the whole map at once: the sea covers a chosen part of it, and rivers look for their way
 * down. So the heights are worked out once for points that are 32 m apart. Everything finer follows from this
 * plan and a place, whenever somebody asks. It never changes, so several threads can use it.
 */
class MapPlan {
public:
	/** Goes up when the same settings give a different map. Numbers below 1000 belong to the River Bend. */
	static constexpr uint32_t VERSION = MapSettings::NEWEST_RULES;
	/** Since this version, maps with the older settings are still the same. */
	static constexpr uint32_t OLDEST_VERSION = 1001;
	static constexpr double CELL = 32;          ///< Metres between two points of the plan.
	static constexpr double TILE = 16;          ///< One tile of OpenTTD.
	static constexpr double LEVEL = 8;          ///< One step of height of OpenTTD.
	static constexpr double DRY = -std::numeric_limits<double>::infinity();

	struct Ground {
		double height;
		double water; ///< Height of the water, or DRY.
		bool IsWet() const { return this->water > this->height; }
	};

	MapPlan(uint32_t seed, MapSize size, const MapSettings &settings);

	static Blob MakeBlob(Dice &dice, Vec2 centre, double radius);

	const MapSettings &Settings() const { return this->settings; }
	/** Ground without the levelling for buildings, also outside the map. */
	Ground At(Vec2 p) const;
	std::vector<Tree> TreesIn(int bx, int bz) const;
	/** Woods are above 0.25, the same as for Land::Wood(). */
	double Wood(Vec2 p) const;
	GroundCover CoverAt(Vec2 p) const;
	const Field *FieldAt(Vec2 p) const;

	const std::vector<River> &Rivers() const { return this->rivers; }
	const std::vector<Lake> &Lakes() const { return this->lakes; }
	/** The wetland at a place, or nullptr. */
	const Lake *WetlandAt(Vec2 p) const;
	const std::vector<TownSite> &Towns() const { return this->towns; }
	/** Towns of MapSettings::town_list that found no place, such as those in the sea. */
	const std::vector<ListedTown> &MissedTowns() const { return this->missed_towns; }
	const std::vector<IndustrySite> &Industries() const { return this->industries; }
	const std::vector<Field> &Fields() const { return this->fields; }
	const std::vector<Building> &Buildings() const { return this->buildings; }
	/** How well does an industry fit here? Nothing when the rules of OpenTTD forbid it. Higher is better. */
	std::optional<double> SiteScore(IndustryKind kind, Vec2 p) const;
	/** Snow lies above this height. Infinity when there is none. */
	double SnowLine() const { return this->snow_line; }
	/** Industries that open in the towns when these are built, because they need the place of a house. */
	const std::vector<IndustryKind> &TownIndustries() const { return this->town_industries; }
	/** Can an industry stand on this ground? Forests need snow and farms none, plantations stand outside the desert, and so on. */
	bool Suits(IndustryKind kind, Vec2 p, double height) const;
	/** Part of the sub-tropical climate. */
	LandZone ZoneAt(Vec2 p) const { return this->zones.empty() ? LandZone::Normal : this->zones[this->NodeNear(p)]; }
	/** How much of the ground around here belongs to a zone: from 0 to 1. The edge is not a straight line. */
	double ZoneShare(Vec2 p, LandZone zone) const;
	double DesertAt(Vec2 p) const { return this->ZoneShare(p, LandZone::Desert); }
	Vec2 Start() const { return this->start; } ///< A good place to begin.

private:
	/** Size of the hills of one octave of noise. */
	struct Octave {
		double amplitude, scale;
		Vec2 along, offset;
		uint32_t seed;
	};
	/** One hill of the original land. */
	struct Mound {
		Blob shape;
		int top = 0;          ///< Levels.
		double steepness = 1; ///< With more, a larger part of it is as high as the top.
	};
	struct Segment {
		Vec2 from, to;
		double from_surface, to_surface, from_width, to_width;
	};
	/** Lists of things that touch each block of 128 m, in one piece of memory. */
	struct BlockLists {
		std::vector<uint32_t> starts, items;
		void Fill(const MapPlan &plan, std::vector<std::pair<uint32_t, uint32_t>> &pairs);
	};
	/** Something that keeps its surroundings free. */
	struct Claim {
		Vec2 pos;
		double radius;
		uint32_t number; ///< Of the industry, or UINT32_MAX for a town.
	};

	uint32_t seed;
	MapSize size;
	MapSettings settings;
	double width, depth;    ///< Of the map in metres.
	int nodes_x, nodes_z;   ///< Points of the plan.
	Vec2 origin;            ///< Of the first point.

	/* ---- Hills and sea. ---- */
	std::vector<Octave> octaves;
	double highest;         ///< Highest level that hills may reach.
	double water_noise = 0; ///< Noise at the coast.
	double noise_to_level = 1;
	uint8_t sea_sides = 0;
	double snow_line = std::numeric_limits<double>::infinity();
	double forest_line = 0; ///< Forests stand above this in the arctic climate.
	double farm_line = std::numeric_limits<double>::infinity(); ///< And farms below this.
	int picture_x = 0, picture_z = 0; ///< Points of MapSettings::picture.
	std::vector<Mound> mounds;
	int mounds_x = 0, mounds_z = 0;
	std::vector<std::vector<uint32_t>> mound_buckets;
	std::vector<float> control;     ///< Heights that the surface follows.
	std::vector<float> ground;      ///< Height of the surface at each point.
	std::vector<uint32_t> lake_of;  ///< Twice the number of the lake plus 2, and 1 more for a point on its shore.
	std::vector<float> to_water;    ///< Metres to sea, river or lake.
	std::vector<LandZone> zones;    ///< Of each point. Empty in other climates than the sub-tropical one.
	std::vector<Segment> segments;
	BlockLists block_segments, block_woods, block_fields;
	std::vector<River> rivers;
	std::vector<Lake> lakes;

	/* ---- Places. ---- */
	std::vector<TownSite> towns;
	std::vector<ListedTown> missed_towns;
	std::vector<IndustrySite> industries;
	std::vector<Building> buildings;
	std::vector<Vec2> lighthouses;
	std::vector<Field> fields;
	std::vector<Blob> woods;
	std::vector<uint8_t> wood_kinds;
	std::vector<Claim> claims; ///< Towns and industries.
	double widest_claim = 0;
	Vec2 start;
	std::vector<IndustryKind> town_industries;
	/* Lists for squares of 512 m: what is there? */
	int buckets_x = 0, buckets_z = 0;
	std::vector<std::vector<uint32_t>> town_buckets, claim_buckets, industry_buckets;

	size_t Node(int x, int z) const { return static_cast<size_t>(z) * static_cast<size_t>(this->nodes_x) + static_cast<size_t>(x); }
	Vec2 NodePos(int x, int z) const { return {this->origin.x + x * CELL, this->origin.z + z * CELL}; }
	size_t NodeNear(Vec2 p) const;
	double ToWater(Vec2 p) const;
	bool IsInside(Vec2 p, double margin) const { return p.x >= margin && p.z >= margin && p.x <= this->width - margin && p.z <= this->depth - margin; }
	double PerBlock4km() const { return this->width * this->depth / (4096.0 * 4096.0); } ///< Size against a map of 256 by 256 tiles.
	int BlocksX() const { return static_cast<int>(this->width) / 128 + 1; }
	int BlocksZ() const { return static_cast<int>(this->depth) / 128 + 1; }
	/** Number of a block, or UINT32_MAX outside the plan. The blocks start 1 km outside the map. */
	uint32_t PlanBlock(int bx, int bz) const;
	uint32_t CountPlanBlocks() const;
	void AddToBlocks(std::vector<std::pair<uint32_t, uint32_t>> &pairs, Vec2 low, Vec2 high, uint32_t item) const;
	std::pair<const uint32_t *, const uint32_t *> ItemsAt(const BlockLists &lists, Vec2 p) const;

	double Noise(Vec2 p) const;
	double Shape(double level) const;
	double Region(double level, Vec2 p) const;
	double InsideCoast(Vec2 p) const;
	double RawHeight(Vec2 p, double noise) const;
	double PictureHeight(Vec2 p) const;
	double SimpleHeight(Vec2 p) const;
	void DrawMounds();
	void MakeGivenHills();
	double Surface(Vec2 p) const;

	void MakeHills();
	void MakeGround();
	void LimitSlopes();
	void FindSnowLine();
	void MakeRivers();
	void MeasureWater();
	void FindDeserts();

	size_t Bucket(Vec2 p) const;
	/** Call a function with the numbers in all lists that can hold something this close. */
	template <typename Tfunc>
	void ForNear(const std::vector<std::vector<uint32_t>> &buckets, Vec2 p, double radius, Tfunc func) const;
	void AddClaim(Vec2 p, double radius, uint32_t number);
	bool IsWetNode(size_t node) const { return this->ground[node] < Land::WATER_LEVEL || (this->lake_of[node] != 0 && this->lake_of[node] % 2 == 0); }
	bool IsNearSea(Vec2 p, double radius) const;
	int CountSeaAround(Vec2 p, double distance) const;
	double Slope(size_t node) const;
	double FlatShare(Vec2 p, double radius, double tolerance) const;
	uint32_t TownNear(Vec2 p) const;
	/** Is it too close to a town or industry? One of them may be left out. */
	bool IsClaimed(Vec2 p, double radius, uint32_t except = UINT32_MAX) const;
	double WoodNoise(Vec2 p) const;
	bool SuitsField(size_t node) const { return this->ground[node] < this->farm_line && (this->zones.empty() || this->zones[node] != LandZone::Desert); }
	bool PlaceIndustry(IndustryKind kind, Dice &dice, bool try_hard, std::vector<std::vector<uint32_t>> &towns_with);
	double RefineryStrip(double side) const { return IndustryEdgeDistance(side, this->settings.refinery_distance); }
	void PlaceListedTowns();
	void PlaceTowns();
	void PlaceIndustries();
	void PlaceFields();
	bool PlaceLighthouse(Vec2 p, double reach, Dice &dice);
	void PlaceLandmarks();
	void PlaceWoods();
};

} // namespace rf

#endif /* RIVERFOLD_SIM_MAP_PLAN_H */
