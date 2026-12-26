/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file planner.h Checks and prices construction. The preview and the real build use the same plan. */

#ifndef RIVERFOLD_SIM_PLANNER_H
#define RIVERFOLD_SIM_PLANNER_H

#include "alignment.h"
#include "terrain.h"

#include <string>
#include <vector>

namespace rf {

class World;

using NodeID = uint32_t;
using SectionID = uint32_t;
constexpr uint32_t INVALID_ID = 0; ///< IDs start at 1 and are never reused.

using CompanyID = uint8_t;
constexpr CompanyID FIRST_COMPANY = 1; ///< Company 0 means that nobody is the owner.

/** Construction limits and prices. */
namespace rules {
	constexpr double MAX_GRADE = 0.03;
	constexpr double MIN_RADIUS = 120;
	constexpr double LEVEL_GRADE = 0.01;         ///< Steepest platform after levelling.
	constexpr double RAMP_GRADE = 0.04;          ///< Steepest short ramp beside a levelled platform.
	constexpr double MIN_VERTICAL_RADIUS = 400;
	constexpr double TRACK_CLEARANCE = 7.0;      ///< Rail to rail, where tracks cross.
	constexpr double WATER_CLEARANCE = 4.0;      ///< Rail above the river.
	constexpr double TRACK_SPACING = 4.5;        ///< Between the centre lines of parallel tracks.
	constexpr double BALLAST_DEPTH = 0.7;        ///< Rail top above the prepared ground.
	constexpr double FORMATION_HALF_WIDTH = 5.0; ///< Flat ground at each side of the centre line.
	constexpr double FILL_SLOPE = 1.5;           ///< Metres outward for each metre down.
	constexpr double CUT_SLOPE = 1.0;            ///< Metres outward for each metre up.
	constexpr double JOIN_ANGLE = 0.01;          ///< Radians a new track may differ from the one it continues.
	constexpr double LATERAL_ACCELERATION = 1.1; ///< m/s2 in a curve, with canted track.
	constexpr double LINE_SPEED = 100 / 3.6;     ///< m/s

	constexpr double JOINT_SPACING = 12;        ///< Shortest track beside a new switch.
	constexpr double WIDEST_SLIP = PI / 4;      ///< Trains cannot change between tracks that cross at a larger angle.
	constexpr size_t MAX_BRANCHES = 3;          ///< Tracks at one side of a switch.
	constexpr double SIGNAL_SPACING = 10;       ///< Between signals on one track.
	constexpr double SIGNAL_STOP = 3;           ///< Trains stop this far before a signal.

	constexpr Money SWITCH_PRICE = 9000;
	constexpr Money SIGNAL_PRICE = 1500;
	constexpr Money RAIL_PER_METRE = 180;
	constexpr Money WIRES_PER_METRE = RAIL_PER_METRE / 2; ///< Electrified rail costs one and a half times as much as rail in OpenTTD.
	constexpr Money BRIDGE_PER_METRE = 1100;
	constexpr Money BRIDGE_PER_METRE_HEIGHT = 60; ///< For each metre of length and metre of height.
	constexpr Money TUNNEL_PER_METRE = 2600;
	constexpr Money EARTH_PER_CUBIC_METRE = 9;
	constexpr Money PER_TREE = 25;
	constexpr Money DEMOLITION_PER_METRE = 40;
}

/** How to cross terrain that is not at track level. */
enum class StructureMode : uint8_t {
	Auto,     ///< Bridges over water and deep valleys, tunnels under high hills.
	Earth,    ///< Embankments and cuttings wherever possible.
	Viaduct,  ///< Bridges as soon as the track leaves the ground.
	Tunnel,   ///< Tunnels as soon as there is enough cover.
};

/** Place on a built track where a new one branches off. */
struct TrackJoin {
	SectionID section = INVALID_ID;
	double distance = 0; ///< Along the section.

	bool operator==(const TrackJoin &) const = default;
};

/** Track that the player is drawing. */
struct TrackDraft {
	std::vector<ControlPoint> points;
	NodeID start_node = INVALID_ID; ///< Existing track end to continue from.
	NodeID end_node = INVALID_ID;   ///< Existing track end to connect to.
	StructureMode mode = StructureMode::Auto;
	TrackJoin start_on; ///< Start with a switch in the middle of a track, if there is no start node.
	TrackJoin end_on;
	bool wires = false; ///< Overhead wires, for electric locomotives. All other trains can use the track too.
};

enum class IssueType : uint8_t {
	TooShort,
	OutsideMap,
	Grade,
	Radius,
	VerticalCurve,
	Overlap,
	Join,
	TrackClearance,
	WaterClearance,
	Building,
	ProtectedGround,
	Money,
};

/** A problem that stops construction, with the exact stretch and a way to fix it. */
struct Issue {
	IssueType type;
	double from = 0;     ///< First station of the failing stretch.
	double to = 0;       ///< Last station of the failing stretch.
	Vec3 at;             ///< Where to point the player.
	double value = 0;    ///< Measured value.
	double limit = 0;    ///< Allowed value.
	double change = 0;   ///< Metres to change to fix it, or 0 if there is no single number.
	int control = -1;    ///< Handle that the fix applies to.
	std::string message;
	std::string fix;
};

enum class StructureType : uint8_t { Earth, Bridge, Tunnel };

/** Stretch of track on one kind of structure. */
struct StructureSpan {
	StructureType type;
	double from = 0;
	double to = 0;

	bool operator==(const StructureSpan &) const = default;
};

/** Line on the bill. */
struct CostItem {
	const char *name;
	double quantity = 0;
	const char *unit;
	Money cost = 0;
};

/** Everything there is to know about a track before it is built. */
struct TrackPlan {
	TrackDraft draft; ///< With the ends moved onto the nodes they connect to.
	Alignment alignment;
	std::vector<Issue> issues;
	std::vector<StructureSpan> spans;
	std::vector<CostItem> costs;
	Money total = 0;
	std::vector<TerrainChange> terrain;
	std::vector<uint32_t> trees;     ///< Trees that must be cleared.
	std::vector<uint32_t> buildings; ///< Buildings that are in the way.
	std::vector<Vec2> crossings;     ///< Level crossings with roads.
	double cut = 0;                  ///< m3
	double fill = 0;                 ///< m3
	double design_speed = 0;         ///< m/s

	bool CanBuild() const { return this->alignment.IsValid() && this->issues.empty(); }
	StructureType StructureAt(double station) const;
};

StructureType StructureAt(const std::vector<StructureSpan> &spans, double station);

enum class BrushMode : uint8_t { Raise, Lower, Smooth, Flatten, Ramp };

/** One touch of the terrain brush. */
struct TerrainBrush {
	BrushMode mode = BrushMode::Raise;
	Vec2 pos;
	double radius = 20;
	double strength = 0.5;      ///< Metres for each touch, or part of the way for smooth, flatten and ramp.
	double falloff = 0.6;       ///< Part of the radius over which the effect fades, from 0 to 1.
	double height = 0;          ///< Target height for flatten, and start height for a ramp.
	Vec2 ramp_end;              ///< End of a ramp. It starts at pos.
	double ramp_end_height = 0;
	bool continue_stroke = false; ///< Undo together with the previous touch.
};

struct TerrainPlan {
	std::vector<TerrainChange> changes;
	double volume = 0; ///< m3 moved.
	Money total = 0;
	int locked = 0;    ///< Samples left alone because they are river bed or carry something.
	std::string error;
};

TrackPlan PlanTrack(const World &world, const TrackDraft &draft, CompanyID company = FIRST_COMPANY);
/** The curves at a crossing over which trains change from one track to the other. */
struct SlipPlan {
	std::vector<TrackPlan> tracks; ///< One or two.
	Money total = 0;
	std::string error;
};

/**
 * Plan a slip at the level crossing nearest to a place. With both curves it is a double slip, and trains can go everywhere without turning back.
 * @param first Build the curve that leads north from the track at the right to the one at the left?
 * @param second Build the other one?
 */
SlipPlan PlanSlip(const World &world, Vec2 pos, bool first = true, bool second = true, CompanyID company = FIRST_COMPANY);

TerrainPlan PlanTerrain(const World &world, const TerrainBrush &brush, CompanyID company = FIRST_COMPANY);

/** What it takes to make a stretch of built track flat enough for a platform. */
struct LevelPlan {
	std::string error;
	std::string fix;
	Alignment alignment; ///< The whole section, with the new stretch.
	std::vector<TerrainChange> terrain;
	double volume = 0;   ///< m3 moved.
	double before = 0;   ///< Steepest grade of the platform before.
	double after = 0;    ///< Grade of the platform afterwards, always positive.
	double from = 0;     ///< Stations where the ramps start and end.
	double to = 0;
};

/**
 * Level a stretch of track, with ramps at both sides, and shape the ground under it.
 * @param from Station where the platform starts.
 * @param to Station where the platform ends.
 */
LevelPlan PlanLevelling(const World &world, SectionID section, double from, double to);

/** Speed that is comfortable at a curvature. */
double CurveSpeed(double curvature);

} // namespace rf

#endif /* RIVERFOLD_SIM_PLANNER_H */
