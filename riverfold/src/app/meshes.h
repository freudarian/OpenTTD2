/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file meshes.h Turns simulation geometry into triangles. Nothing here changes the simulation. */

#ifndef RIVERFOLD_APP_MESHES_H
#define RIVERFOLD_APP_MESHES_H

#include "art/parts.h"
#include "sim/map_plan.h"
#include "sim/world.h"

#include <array>
#include <vector>

namespace rf {

/** Colour in linear light, from 0 to 1. */
struct Colour {
	float r = 1, g = 1, b = 1, a = 1;

	constexpr Colour operator*(float f) const { return {r * f, g * f, b * f, a}; }
};

inline Colour Mix(Colour a, Colour b, double t)
{
	const float f = static_cast<float>(std::clamp(t, 0.0, 1.0));
	return {a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f, a.a + (b.a - a.a) * f};
}

/** Triangles with a colour for each corner. */
struct MeshData {
	struct Vertex {
		float pos[3];
		float normal[3];
		float uv[2];
		uint32_t colour;
	};
	std::vector<Vertex> vertices;
	std::vector<uint32_t> indices;

	bool IsEmpty() const { return this->indices.empty(); }
	uint32_t AddVertex(Vec3 pos, Vec3 normal, Colour colour, double u = 0, double v = 0);
	/** Add a triangle that faces the side its normals point to. */
	void AddTriangle(uint32_t a, uint32_t b, uint32_t c);
	/** Add a flat quad. The corners go around the edge. */
	void AddQuad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 normal, Colour colour);
	/** Add a beam between two points, with a given width and height. */
	void AddBeam(Vec3 from, Vec3 to, double width, double height, Colour colour);
	/** Add a copy of another mesh, placed in a frame. */
	void Append(const MeshData &other, const struct Frame &frame);
};

/** Local axes to build things in. */
struct Frame {
	Vec3 origin;
	Vec3 right{1, 0, 0};
	Vec3 up{0, 1, 0};
	Vec3 forward{0, 0, 1};

	Vec3 At(double x, double y, double z) const { return this->origin + this->right * x + this->up * y + this->forward * z; }
	/** Axes that stand upright and look along a heading. */
	static Frame Upright(Vec3 origin, double heading);
	/** Axes on the track. The origin is the top of the rails. */
	static Frame OnTrack(const TrackPose &pose);
};

void AddBox(MeshData &mesh, const Frame &frame, Vec3 low, Vec3 high, Colour colour);
/** Add a cylinder between two points in the frame. */
void AddCylinder(MeshData &mesh, Vec3 from, Vec3 to, double radius, double end_radius, int sides, Colour colour, bool caps = true);

/** Triangles of a track, split by material. */
struct TrackMeshes {
	MeshData matte;
	MeshData steel;
	MeshData rails;
};

/** Build a stretch of a track. All parts follow the alignment that the trains use. */
TrackMeshes BuildTrackMeshes(const World &world, const TrackSection &section, double from, double to);

/**
 * Square piece of the ground. A piece of level 0 is one block of the land, and each next level has
 * twice the size with the same number of triangles.
 */
struct TileKey {
	int level = 0;
	int x = 0, z = 0; ///< In sizes of this level. Land outside the map has tiles too.

	static constexpr int MAX_LEVEL = 7;
	auto operator<=>(const TileKey &) const = default;
	int Blocks() const { return 1 << this->level; } ///< On each side.
	double Size() const { return LandBlock::CELLS * Land::SPACING * this->Blocks(); }
};

struct TreePlace {
	Frame frame;
	double size;
	uint8_t kind;
	uint8_t variant;
};

/** Everything that grows from the land in one tile. It does not use the engine, so any thread can make it. */
struct TileModel {
	MeshData ground;
	MeshData crowns; ///< Simple trees for a tile in the distance.
	std::vector<TreePlace> trees; ///< Trees nearby.
};
TileModel BuildTile(const GroundView &view, TileKey key);

/** Everything of the towns in one square: roads, junctions, houses and level crossings. */
struct TownModel {
	MeshData matte;
	MeshData steel;
	MeshData glass;
	MeshData leaves;
};
constexpr double TOWN_CELL = 256; ///< Size of such a square in metres.
constexpr int TOWN_PARTS = 4;     ///< Its houses are in so many by so many parts, because those close by take a while to make.
/** What stands in a square. When this number changes, the model has to be made again. */
uint64_t TownCellState(const World &world, int x, int z);
/** The model has its origin at the south-west corner of the square, at height 0. A simple one is for the distance. */
TownModel BuildTownCell(const World &world, int x, int z, bool simple, bool with_houses);
/** Finished houses in one part of a square, for each material. */
using HouseParts = std::array<MeshData, art::MATERIALS>;
uint64_t HousesState(const World &world, int x, int z, int part);
HouseParts BuildHouses(const World &world, int x, int z, int part, bool near_by);

/** Water of a new map. */
MeshData BuildFlowMesh(const River &river, size_t from, size_t to);
MeshData BuildLakeMesh(const Land &land, const Lake &lake);
MeshData BuildSeaMesh(Vec2 low, Vec2 high);

/** Build the surface of a stretch of a river. */
MeshData BuildRiverMesh(const Land &land, int river, double from, double to);

/** Build a ribbon that shows a planned track. Stretches with a problem are red. */
MeshData BuildPlanRibbon(const TrackPlan &plan);
MeshData BuildRoadRibbon(const RoadPlan &plan);
MeshData BuildRibbon(const Alignment &a, const std::vector<StructureSpan> &spans, const std::vector<Issue> &issues, double inner, double outer);

/** Build an overlay that shows where the ground will be raised or lowered. */
MeshData BuildEarthworkOverlay(const World &world, const std::vector<TerrainChange> &changes);

/** Models of vehicles. The origin is on top of the rails, between the bogies, with z forward. */
struct VehicleMeshes {
	MeshData paint;
	MeshData metal;
	MeshData load; ///< Full load of a wagon. It sinks into the wagon when there is less.
};
VehicleMeshes BuildVehicleBody(VehicleKind kind, uint8_t colour);
/** Add the body of an engine or wagon. Returns false for the ones that BuildVehicleBody() makes itself. */
bool AddRollingStock(VehicleMeshes &m, VehicleKind kind, Colour paint);
/** Bus or truck with its wheels. The origin is on the road between the axles, with z forward. */
VehicleMeshes BuildRoadVehicleBody(VehicleKind kind, uint8_t colour, int part = 0);
/** One of the 16 colours of companies. */
Colour CompanyPaint(uint8_t colour);
MeshData BuildBogie();    ///< Origin on top of the rails below the pivot.
MeshData BuildWheelset(); ///< Origin in the middle of the axle, which lies along x.
constexpr double WHEEL_RADIUS = 0.46;
constexpr double WHEELBASE = 2.4;

struct BuildingModel {
	MeshData walls;
	MeshData roof;
	MeshData glass;
};
/** Model of a building, with its origin on the ground and z along the heading. */
BuildingModel BuildBuilding(const Building &building, uint32_t variant);

struct FacilityModel {
	MeshData matte;
	MeshData steel;
	MeshData glass;
};
/** Model of a station or depot, which follows its track. */
FacilityModel BuildFacilityModel(const World &world, const Facility &facility);
/** Model of the masts of a signal, without the lamps. */
FacilityModel BuildSignalModel(const World &world, const Signal &signal);
/** Place of the lamp for trains in one direction, looking at them. */
/** Arm of an old signal, in the frame of SignalLamp(). */
MeshData BuildSignalArm(bool green);
/** Place of a lamp, or of the arm. */
Frame SignalLamp(const World &world, const Signal &signal, bool reversed, bool green);
MeshData BuildLamp(bool green);
/** Levers and marks at a switch. */
MeshData BuildSwitchStand(const World &world, NodeID node);
/** Model of a bus stop, truck stop or road depot. */
FacilityModel BuildRoadFacilityModel(const World &world, const Facility &facility);
/** People and cargo that wait at a station or stop, or nothing. */
MeshData BuildWaiting(const World &world, const Facility &facility);
/** Bar of a level crossing, which reaches along x from its hinge. */
MeshData BuildBarrier();
/** Places of the barriers at a level crossing, on the road beside the lane. z points away from the track. */
std::vector<Frame> CrossingPosts(const World &world, const LevelCrossing &crossing);

/** Model of a tree of about 10 m. The origin is on the ground. */
MeshData BuildTree(int kind, int variant);
constexpr int TREE_KINDS = LAND_TREE_KINDS;
constexpr int TREE_VARIANTS = 3;

/** Airship, UFO or another visitor, with its nose along z. */
MeshData BuildVisitor(VisitorKind kind);
MeshData BuildRotor();  ///< Of the helicopter.
MeshData BuildFlames(); ///< Of an industry that was attacked.
/** Fences and boards on the land that companies bought, up to some distance from a place. */
MeshData BuildPlots(const World &world, Vec2 around, double reach);

/** Round marker for a handle. */
MeshData BuildMarker();

} // namespace rf

#endif /* RIVERFOLD_APP_MESHES_H */
