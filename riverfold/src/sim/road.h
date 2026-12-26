/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file road.h Roads and streets: a network of curved centre lines that meet at junctions. */

#ifndef RIVERFOLD_SIM_ROAD_H
#define RIVERFOLD_SIM_ROAD_H

#include "planner.h"

#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace rf {

using RoadNodeID = uint32_t;
using RoadID = uint32_t;
using HouseID = uint32_t;
using TownID = uint32_t;

/** Limits and prices of roads. */
namespace rules {
	constexpr double TRAM_PER_METRE_FACTOR = 2; ///< Tram tracks cost this many times as much as the road, as in OpenTTD.
	constexpr double ROAD_HALF_WIDTH = 6;        ///< Two lanes and a pavement at each side.
	constexpr double ROAD_LANE = 1.75;           ///< From the centre line to the middle of a lane.
	constexpr double ROAD_DEPTH = 0.2;           ///< Surface above the prepared ground.
	constexpr double ROAD_MAX_GRADE = 0.12;
	constexpr double ROAD_MIN_RADIUS = 10;
	constexpr double ROAD_MIN_LENGTH = 8;        ///< Of a piece between two junctions.
	constexpr double ROAD_MIN_ANGLE = 0.5;       ///< Radians between two roads at a junction.
	constexpr double ROAD_CLEARANCE = 5.5;       ///< Between a road and what crosses above it.
	constexpr double ROAD_LEVEL = 0.3;           ///< Two ways at most this far apart in height meet.
	constexpr double ROAD_ADJUST = 4;            ///< Move a road up or down by at most this much to meet another way.
	constexpr size_t ROAD_MAX_ARMS = 5;          ///< Roads at one junction.
	constexpr Money ROAD_PER_METRE = 145;        ///< 190 for a tile of 16 m in OpenTTD, at the price level of Riverfold.
	constexpr Money ROAD_BRIDGE_PER_METRE = 900;
	constexpr int FAST_ROAD = 112;               ///< km/h of the fastest bus or truck.
	constexpr Money ROAD_TUNNEL_PER_METRE = 2200;
	constexpr Money ROAD_DEMOLITION_PER_METRE = 60;
}

/** Finds the things in a part of the map without looking at all of them. */
class AreaIndex {
public:
	/** Remember a thing for each cell that a box touches. */
	void Add(uint32_t id, Vec2 low, Vec2 high) { this->ForCells(low, high, [&](uint32_t cell) { this->cells[cell].push_back(id); }); }
	/** Forget it again. The box must be the same. */
	void Remove(uint32_t id, Vec2 low, Vec2 high);
	/** Everything that could be in a box, sorted, so that the order is the same on each computer. */
	std::vector<uint32_t> Find(Vec2 low, Vec2 high) const;

private:
	static constexpr double CELL = 64;
	std::unordered_map<uint32_t, std::vector<uint32_t>> cells;

	template <typename Tfunc>
	static void ForCells(Vec2 low, Vec2 high, Tfunc func)
	{
		auto cell = [](double v) { return static_cast<uint32_t>(std::max(0.0, v / CELL)); };
		for (uint32_t z = cell(low.z); z <= cell(high.z); z++) {
			for (uint32_t x = cell(low.x); x <= cell(high.x); x++) func(z << 16 | x);
		}
	}
};

/** The curve of a road. Pieces of a road that was cut at a junction share it, so they stay exactly the same. */
struct RoadShape {
	std::vector<ControlPoint> points;
	std::vector<StructureSpan> spans;
	Alignment alignment;
};

/** Road between two junctions or ends. */
struct Road {
	CompanyID owner = 0; ///< 0 for the streets of a town, and for a road that nobody owns. Everyone may drive on it.
	TownID town = INVALID_ID; ///< Town that built it.
	RoadNodeID start = INVALID_ID;
	RoadNodeID end = INVALID_ID;
	int8_t one_way = 0; ///< 1: only from the start to the end, -1: only the other way, 0: both.
	bool tram = false;        ///< With tram tracks. A one-way road cannot have them.
	CompanyID tram_owner = 0; ///< Every tram may use the tracks, but only this company removes them.
	std::shared_ptr<const RoadShape> shape;
	double from = 0; ///< Stations on the shape.
	double to = 0;

	double Length() const { return this->to - this->from; }
	bool MayDrive(bool reversed) const { return this->one_way == 0 || (this->one_way < 0) == reversed; }
	/** Place on the road, with the distance from its start. */
	TrackPose At(double at) const { return this->shape->alignment.AtStation(this->from + at); }
	StructureType StructureAt(double at) const { return rf::StructureAt(this->shape->spans, this->from + at); }
	RoadNodeID Other(RoadNodeID node) const { return node == this->start ? this->end : this->start; }
	/** Direction in which the road leaves a node. */
	double HeadingFrom(RoadNodeID node) const;
};

/** End of a road, or a junction. */
struct RoadNode {
	Vec2 pos;
	double height = 0;
	std::vector<RoadID> roads; ///< In order.
};

/** Place where a road crosses a track at the same height. */
struct LevelCrossing {
	RoadID road = INVALID_ID;
	double road_at = 0;    ///< Distance from the start of the road.
	SectionID section = INVALID_ID;
	double section_at = 0; ///< Station on the track.
	Vec2 pos;

	bool operator==(const LevelCrossing &) const = default;
};

/** All roads. It keeps itself complete, and only World changes it. */
class RoadNetwork {
public:
	const std::map<RoadNodeID, RoadNode> &Nodes() const { return this->nodes; }
	const std::map<RoadID, Road> &Roads() const { return this->roads; }
	const std::vector<LevelCrossing> &Crossings() const { return this->crossings; } ///< Sorted by road, then by place.
	const Road *Get(RoadID id) const;
	const RoadNode *GetNode(RoadNodeID id) const;
	/** Roads that could be near a box, in order. */
	std::vector<RoadID> Near(Vec2 low, Vec2 high) const { return this->index.Find(low, high); }

	/** Closest place on a road. */
	struct Place {
		RoadID road = INVALID_ID;
		double at = 0;
		double distance = 0;
	};
	Place Closest(Vec2 pos, double reach) const;

	void Add(RoadID id, const Road &road);
	void Remove(RoadID id);
	void ChangeOwner(CompanyID from, CompanyID to);
	/** Give all pieces with this curve another one, which runs the same way. */
	void ReplaceShape(const std::shared_ptr<const RoadShape> &from, const std::shared_ptr<const RoadShape> &to);
	/** Look again for level crossings. The world does this after tracks or roads changed. */
	void FindCrossings(const World &world, const std::vector<RoadID> &changed);
	void DropCrossings(SectionID section);

private:
	std::map<RoadNodeID, RoadNode> nodes;
	std::map<RoadID, Road> roads;
	std::vector<LevelCrossing> crossings;
	AreaIndex index;
};

/** What the end of a new road connects to. With neither a node nor a road, it is a free end. */
struct RoadEnd {
	RoadNodeID node = INVALID_ID;
	RoadID road = INVALID_ID; ///< Make a junction in the middle of this road...
	double at = 0;            ///< ...at this distance from its start.

	bool operator==(const RoadEnd &) const = default;
};

/** Road that somebody wants to build. */
struct RoadDraft {
	std::vector<ControlPoint> points;
	RoadEnd start;
	RoadEnd end;
	StructureMode mode = StructureMode::Auto;
	bool tram = false; ///< With tram tracks from the start.
	BridgeKind bridge = BridgeKind::Any; ///< Take this kind for each bridge where it fits.
};

/** Place where the new road crosses another way at the same height. */
struct RoadMeet {
	double station = 0;
	bool track = false; ///< A track, or else a road.
	uint32_t id = INVALID_ID;
	double other_at = 0; ///< Distance from the start of the other road, or station on the track.
	double height = 0;
	Vec2 pos;
};

/** Everything there is to know about a road before it is built. */
struct RoadPlan {
	RoadDraft draft; ///< With the ends moved to where they connect.
	std::shared_ptr<const RoadShape> shape;
	std::vector<Issue> issues;
	std::vector<RoadMeet> meets; ///< In order along the road.
	std::vector<CostItem> costs;
	Money total = 0;
	std::vector<TerrainChange> terrain;
	std::vector<uint32_t> trees;
	std::vector<HouseID> houses; ///< Houses of towns that are in the way.
	double cut = 0;  ///< m3
	double fill = 0; ///< m3

	bool CanBuild() const { return this->shape != nullptr && this->issues.empty(); }
};

/**
 * Check and price a road. It moves the road up or down a little to meet tracks and roads that it crosses.
 * @param company The company that pays, or 0 for a town, which pays nothing.
 */
RoadPlan PlanRoad(const World &world, const RoadDraft &draft, CompanyID company = FIRST_COMPANY);

/**
 * Check a new track against the roads and the buildings of towns. It can cross a road at the same height, or
 * pass above or below it.
 */
void CheckTrackAgainstTowns(const World &world, TrackPlan &plan, CompanyID company);

/** Speed that is comfortable on a road at a curvature, in m/s. */
double RoadCurveSpeed(double curvature);

/** Ground that has to change to carry a flat rectangle, such as a house. */
struct PadPlan {
	std::vector<TerrainChange> terrain;
	double worst = 0; ///< Largest change below the rectangle, in metres.
	double gap = 0;   ///< How far the ground beside it stays below the pad, because it cannot change there.
};

/** Level the ground below a rectangle, with slopes around it that reach up to some metres away. Ground that carries something stays as it is. */
PadPlan PlanPad(const World &world, Vec2 pos, double heading, Vec2 half_size, double height, double reach = 8);

/** Trees within a distance of a rectangle. */
std::vector<uint32_t> TreesNear(const World &world, Vec2 pos, double heading, Vec2 half_size, double space);
/** Ground samples that a road keeps, in order. */
std::vector<uint32_t> SamplesOfRoad(const Terrain &terrain, const Road &road);

/** Shortest distance from a point to a rectangle. */
double DistanceToBox(Vec2 p, Vec2 pos, double heading, Vec2 half_size);

} // namespace rf

#endif /* RIVERFOLD_SIM_ROAD_H */
