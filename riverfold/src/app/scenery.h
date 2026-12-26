/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file scenery.h Keeps the 3D scene the same as the simulated world. This is the only file that knows how the engine stores a scene. */

#ifndef RIVERFOLD_APP_SCENERY_H
#define RIVERFOLD_APP_SCENERY_H

#include "meshes.h"

#include "WickedEngine.h"

#include <map>

namespace rf {

/** Kind of surface. */
enum class Surface { Ground, Matte, Paint, Steel, Rail, Glass, Leaves, Water, Overlay, Marker, Count };

enum class Daylight { Noon, Evening };

/** Scene objects for the world. It reads the world and never changes it. */
class WorldView {
public:
	/** Fill an empty scene. */
	void Create(const World &world);

	/** Update everything that changed since the last call. */
	void Sync(const World &world);

	/**
	 * Move the trains.
	 * @param trains State to show, which may lie between two simulation steps.
	 */
	void ShowTrains(const World &world, const std::map<TrainID, Train> &trains);

	/** Show a planned track, or hide it with nullptr. */
	void ShowPlan(const World &world, const TrackPlan *plan);
	/** Show handles. The selected one is larger. */
	void ShowMarkers(const std::vector<Vec3> &positions, int selected, double scale);

	void SetDaylight(Daylight daylight);

	/** Largest distance in metres between the drawn wheels and the rails under them. */
	double LargestWheelOffset(const World &world) const;

private:
	struct SectionView {
		std::vector<wi::ecs::Entity> entities;
	};
	struct FacilityView {
		std::vector<wi::ecs::Entity> entities;
		wi::ecs::Entity heap = wi::ecs::INVALID_ENTITY;
		uint32_t waiting = 0; ///< Tonnes in the heap that is shown.
	};
	struct VehicleView {
		VehicleKind kind;
		wi::ecs::Entity body[2];
		wi::ecs::Entity load;
		wi::ecs::Entity bogies[2];
		wi::ecs::Entity wheelsets[4];
	};

	wi::ecs::Entity materials[static_cast<size_t>(Surface::Count)]{};
	wi::ecs::Entity sun = wi::ecs::INVALID_ENTITY;
	std::vector<wi::ecs::Entity> chunks;
	std::vector<uint32_t> chunk_revisions;
	std::vector<wi::ecs::Entity> trees;
	std::vector<uint8_t> tree_shown;
	std::map<SectionID, SectionView> sections;
	std::map<TrainID, std::vector<VehicleView>> trains;
	std::map<FacilityID, FacilityView> facilities;
	wi::ecs::Entity bogie_mesh = wi::ecs::INVALID_ENTITY;
	wi::ecs::Entity wheel_mesh = wi::ecs::INVALID_ENTITY;
	wi::ecs::Entity plan_ribbon = wi::ecs::INVALID_ENTITY;
	wi::ecs::Entity plan_ground = wi::ecs::INVALID_ENTITY;
	std::vector<wi::ecs::Entity> markers;
	wi::ecs::Entity marker_mesh = wi::ecs::INVALID_ENTITY;
	uint32_t shown_revision = 0;

	void CreateMaterials();
	wi::ecs::Entity CreateMesh(const MeshData &data, Surface surface);
	void FillMesh(wi::ecs::Entity entity, const MeshData &data, Surface surface);
	wi::ecs::Entity CreateObject(wi::ecs::Entity mesh, const Frame &frame, double scale = 1);
	wi::ecs::Entity CreateObject(const MeshData &data, Surface surface, const Frame &frame = {});
	void Place(wi::ecs::Entity entity, const Frame &frame, double scale = 1);
	void Remove(wi::ecs::Entity object); ///< With its mesh, so not for shared meshes.
	void MoveTrain(const World &world, const Train &train, const std::vector<VehicleView> &vehicles);
	void UpdateOverlay(wi::ecs::Entity &entity, const MeshData &data);
};

} // namespace rf

#endif /* RIVERFOLD_APP_SCENERY_H */
