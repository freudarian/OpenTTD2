/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file scenery.h Keeps the 3D scene the same as the simulated world. This is the only file that knows how the engine stores a scene. */

#ifndef RIVERFOLD_APP_SCENERY_H
#define RIVERFOLD_APP_SCENERY_H

#include "tiles.h"

#include "WickedEngine.h"

#include <map>
#include <memory>

namespace rf {

/** Kind of surface. */
enum class Surface { Ground, Matte, Paint, Steel, Rail, Glass, Leaves, Water, Overlay, Marker, Count };

enum class Daylight { Noon, Evening };

/** Scene objects for the world. It reads the world and never changes it. */
class WorldView {
public:
	/** Fill an empty scene, with all the land that can be seen from a place. */
	void Create(const World &world, Vec3 eye);

	/** Update everything that changed since the last call. */
	void Sync(const World &world, Vec3 eye);
	/** Is all the land that can be seen from here ready, in full detail? */
	bool IsSettled() const { return this->missing == 0; }
	size_t CountTiles() const { return this->tiles.size(); }

	/**
	 * Move the trains.
	 * @param trains State to show, which may lie between two simulation steps.
	 */
	void ShowTrains(const World &world, const std::map<TrainID, Train> &trains);

	/** Move the buses and trucks. The places may lie between two simulation steps. */
	void ShowRoadVehicles(const World &world, const std::map<TrainID, std::vector<RoadVehiclePose>> &vehicles);

	/** Show a planned track, or hide it with nullptr. */
	void ShowPlan(const World &world, const TrackPlan *plan);
	void ShowRoadPlan(const World &world, const RoadPlan *plan);
	/** Show handles. The selected one is larger. */
	void ShowMarkers(const std::vector<Vec3> &positions, int selected, double scale);

	void SetDaylight(Daylight daylight);
	/** High above the land there are no clouds and little haze, or they would hide the map. */
	void SetAltitude(double altitude);

	/** Largest distance in metres between the drawn wheels and the rails under them. */
	double LargestWheelOffset(const World &world) const;

private:
	/** A piece of the ground, with the trees on it. */
	struct Tile {
		bool ready = false;
		bool shown = false;
		uint32_t revision = 0; ///< Of the ground when this was made.
		uint64_t used = 0;     ///< Last frame in which somebody needed it.
		wi::ecs::Entity ground = wi::ecs::INVALID_ENTITY;
		wi::ecs::Entity crowns = wi::ecs::INVALID_ENTITY;
		std::vector<wi::ecs::Entity> trees;
	};
	struct Wish {
		TileKey key;
		double urgency; ///< Lower is more urgent.
	};
	/** Houses and roads of one square, or nothing yet. */
	struct TownCell {
		uint64_t state = 0;
		bool simple = false;
		bool with_houses = false; ///< As part of the square. Otherwise the pieces have them.
		std::vector<wi::ecs::Entity> entities;
		struct Piece {
			int detail = 0; ///< 0: nothing, 1: middle, 2: near.
			uint64_t state = 0;
			wi::ecs::Entity houses = wi::ecs::INVALID_ENTITY;
		} pieces[TOWN_PARTS * TOWN_PARTS];
	};
	struct BuildingView {
		wi::ecs::Entity model = wi::ecs::INVALID_ENTITY;
		art::Detail detail = art::Detail::Far;
		Vec2 pos;
		double height;
		double ground = 0;
	};
	struct SectionView {
		std::vector<wi::ecs::Entity> entities;
	};
	struct FacilityView {
		std::vector<wi::ecs::Entity> entities;
		wi::ecs::Entity heap = wi::ecs::INVALID_ENTITY;
		uint64_t waiting = 0; ///< What the heap shows.
	};
	struct SignalView {
		bool reversed;
		bool green = false;
		wi::ecs::Entity red_lamp;
		wi::ecs::Entity green_lamp;
	};
	/** A bus or truck. The meshes are shared. */
	struct RoadVehicleView {
		std::tuple<VehicleKind, uint8_t, uint8_t> model; ///< With the number of the part, for a long tram.
		wi::ecs::Entity parts[3]{}; ///< Paint, metal and load.
	};
	struct CrossingView {
		wi::ecs::Entity barriers[2]{};
		wi::ecs::Entity lamps[4]{};
		Frame posts[2];
		int count = 0;
		double raised = 1;
	};
	struct VehicleView {
		VehicleKind kind;
		uint8_t colour;
		wi::ecs::Entity body[2];
		wi::ecs::Entity load;
		wi::ecs::Entity bogies[2];
		wi::ecs::Entity wheelsets[4];
	};

	wi::ecs::Entity materials[static_cast<size_t>(Surface::Count)]{};
	wi::ecs::Entity house_materials[art::MATERIALS]{};
	wi::ecs::Entity sun = wi::ecs::INVALID_ENTITY;
	std::map<TileKey, Tile> tiles;
	std::map<TileKey, uint32_t> changed_tiles; ///< Tiles that somebody built in, and when.
	std::map<TileKey, uint32_t> field_tiles;   ///< The same for tiles where only the crops changed.
	std::vector<std::pair<uint8_t, bool>> shown_fields; ///< Crop of each field, and is it gone?
	uint32_t field_revision = 0;
	uint32_t changes = 0; ///< To number them.
	std::vector<uint32_t> chunk_revisions;
	uint32_t ground_revision = 0;
	std::unique_ptr<TileWorkers> workers;
	std::vector<TileKey> visible, next_visible;
	std::vector<Wish> wishes;
	size_t missing = 0;
	uint64_t frame = 0;
	float haze = 0; ///< Density near the ground.
	std::map<std::tuple<uint8_t, uint8_t, bool, bool>, wi::ecs::Entity> tree_meshes; ///< For a kind, a shape, with snow or not, and near or not.
	std::map<uint32_t, BuildingView> buildings; ///< The ones nearby.
	std::map<std::pair<int, int>, TownCell> town_cells;
	std::vector<std::pair<int, int>> town_places; ///< Squares that can hold something, to look at in turn.
	size_t next_town_place = 0;
	uint32_t town_revision = 0;
	std::map<SectionID, SectionView> sections;
	std::vector<wi::ecs::Entity> trackside; ///< Masts and motors.
	std::multimap<SignalID, SignalView> signals;
	wi::ecs::Entity lamp_meshes[2]{};
	wi::ecs::Entity arm_meshes[2]{}; ///< Of old signals: stop and go.
	wi::ecs::Entity barrier_mesh = wi::ecs::INVALID_ENTITY;
	std::map<std::pair<TrainID, uint8_t>, RoadVehicleView> road_vehicles;
	std::map<std::tuple<VehicleKind, uint8_t, uint8_t>, std::array<wi::ecs::Entity, 3>> road_models;
	std::vector<LevelCrossing> shown_crossings;
	std::vector<CrossingView> crossings;
	struct VisitorView {
		VisitorKind kind = VisitorKind::End;
		wi::ecs::Entity body = wi::ecs::INVALID_ENTITY;
		wi::ecs::Entity rotor = wi::ecs::INVALID_ENTITY;
		wi::ecs::Entity fire = wi::ecs::INVALID_ENTITY;
		Vec3 pos;
		double heading = 0;
	};
	std::map<uint32_t, VisitorView> visitors;
	wi::ecs::Entity plots = wi::ecs::INVALID_ENTITY;
	uint64_t shown_plots = 0;
	Vec2 plots_around{-1e9, 0};
	uint64_t shown_tick = 0;
	std::map<TrainID, std::vector<VehicleView>> trains;
	std::map<FacilityID, FacilityView> facilities;
	wi::ecs::Entity bogie_mesh = wi::ecs::INVALID_ENTITY;
	wi::ecs::Entity wheel_mesh = wi::ecs::INVALID_ENTITY;
	wi::ecs::Entity plan_ribbon = wi::ecs::INVALID_ENTITY;
	wi::ecs::Entity plan_ground = wi::ecs::INVALID_ENTITY;
	std::vector<wi::ecs::Entity> markers;
	wi::ecs::Entity marker_mesh = wi::ecs::INVALID_ENTITY;
	uint32_t shown_revision = 0;
	uint64_t shown_tracks = 0;

	void StreamGround(const World &world, Vec3 eye, double milliseconds);
	void ShowTile(const World &world, Vec3 eye, TileKey key);
	uint32_t WantedRevision(TileKey key) const;
	bool IsReady(TileKey key) const;
	void FillTile(const TileWorkers::Result &result);
	void SetShown(Tile &tile, bool shown);
	void RemoveTile(Tile &tile);
	void StreamBuildings(const World &world, Vec3 eye, size_t most);
	/** @param all Do not stop until every square nearby is right. */
	void StreamTowns(const World &world, Vec3 eye, bool all);
public:
	double worst_town_ms = 0; ///< Longest time that StreamTowns() took in one frame.
private:
	wi::ecs::Entity TreeMesh(const TreePlace &t, bool near_by);
	wi::ecs::Entity CreateModelMesh(const HouseParts &parts); ///< One mesh, with a piece for each material.
	wi::ecs::Entity ShowHouses(const HouseParts &parts, const Frame &frame);
	void AddWater(const World &world);
	uint64_t CountTracks(const World &world) const;
	void CreateMaterials();
	wi::ecs::Entity CreateMesh(const MeshData &data, Surface surface);
	void FillMesh(wi::ecs::Entity entity, const MeshData &data, Surface surface);
	wi::ecs::Entity CreateObject(wi::ecs::Entity mesh, const Frame &frame, double scale = 1);
	wi::ecs::Entity CreateObject(const MeshData &data, Surface surface, const Frame &frame = {});
	void Place(wi::ecs::Entity entity, const Frame &frame, double scale = 1);
	void ShowTrackside(const World &world);
	void UpdateLamps(const World &world, bool all);
	void UpdateCrossings(const World &world);
	void UpdateFields(const World &world);
	void ShowVisitors(const World &world);
	void ShowPlots(const World &world, Vec3 eye);
	void Remove(wi::ecs::Entity object); ///< With its mesh, so not for shared meshes.
	void MoveTrain(const World &world, const Train &train, const std::vector<VehicleView> &vehicles);
	void UpdateOverlay(wi::ecs::Entity &entity, const MeshData &data);
};

} // namespace rf

#endif /* RIVERFOLD_APP_SCENERY_H */
