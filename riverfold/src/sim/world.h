/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file world.h The simulated world and the commands that change it. */

#ifndef RIVERFOLD_SIM_WORLD_H
#define RIVERFOLD_SIM_WORLD_H

#include "planner.h"
#include "terrain.h"
#include "train.h"

#include <map>
#include <optional>
#include <variant>

namespace rf {

/** End of a track, or the place where two sections join. */
struct TrackNode {
	Vec2 pos;
	double height = 0;
	std::vector<SectionID> sections; ///< One or two sections.
};

/** Built track between two nodes. */
struct TrackSection {
	NodeID start = INVALID_ID;
	NodeID end = INVALID_ID;
	TrackDraft draft;
	std::optional<double> start_grade; ///< Grade that was joined, needed to rebuild the same shape.
	std::optional<double> end_grade;
	std::vector<StructureSpan> spans;
	Alignment alignment;
};

struct Tree {
	Vec2 pos;
	float size = 1;
	uint8_t kind = 0; ///< 0: willow, 1: broadleaf, 2: poplar.
	bool standing = true;
};

enum class BuildingKind : uint8_t { House, Mill, Barn, Silo, Warehouse };

struct Building {
	BuildingKind kind;
	const char *name;
	Vec2 pos;
	double heading = 0;
	Vec2 half_size; ///< x along the heading, z across.
	double height = 0; ///< To the eaves.
};

struct BuildTrack { TrackDraft draft; };
struct DemolishTrack { SectionID section; };
struct PlaceTrain { SectionID section; };
struct RemoveTrain {};
struct SetTrainRunning { bool running; };
using Command = std::variant<BuildTrack, TerrainBrush, DemolishTrack, PlaceTrain, RemoveTrain, SetTrainRunning>;

struct CommandResult {
	std::string error; ///< Empty when the command succeeded.
	Money cost = 0;
	uint32_t id = INVALID_ID; ///< New section, if any.

	bool Succeeded() const { return this->error.empty(); }
};

/** The game state. Everything that changes goes through Execute(), Undo(), Redo() and Tick(). */
class World {
public:
	static constexpr double WATER_LEVEL = 10;
	static constexpr double RIVER_HALF_WIDTH = 24;
	static constexpr Money START_MONEY = 3000000;

	/** Make the River Bend map. */
	explicit World(uint32_t seed = 1);

	CommandResult Execute(const Command &command);

	bool CanUndo() const { return !this->undo_stack.empty(); }
	bool CanRedo() const { return !this->redo_stack.empty(); }
	bool Undo();
	bool Redo();

	/** Advance time by one step of 1/20 s. Edits can no longer be undone after this. */
	void Tick();

	const Terrain &Ground() const { return this->terrain; }
	Money Balance() const { return this->money; }
	uint64_t TickCount() const { return this->tick; }
	uint32_t Seed() const { return this->seed; }
	const std::map<NodeID, TrackNode> &Nodes() const { return this->nodes; }
	const std::map<SectionID, TrackSection> &Sections() const { return this->sections; }
	const TrackSection *GetSection(SectionID id) const;
	const std::vector<Tree> &Trees() const { return this->trees; }
	const std::vector<Building> &Buildings() const { return this->buildings; }
	const std::optional<Train> &GetTrain() const { return this->train; }
	uint32_t Revision() const { return this->revision; } ///< Goes up when tracks or trees change.

	/** Does the sample carry a track or building? */
	bool IsLocked(uint32_t index) const { return this->locks[index] != 0; }
	bool IsRiver(uint32_t index) const { return this->river[index] != 0; }
	bool IsRiver(Vec2 pos) const;

	/** Outward direction and grade of a track end. Empty unless the node has exactly one section. */
	std::optional<TrackPose> OpenEnd(NodeID id) const;

	/** Centre of the river at a position from west to east. */
	static double RiverCentre(double x);

	/** Fingerprint of the complete state. */
	uint64_t Hash() const;

private:
	friend struct SaveAccess;

	/** Something that can be undone. */
	struct Edit {
		std::vector<TerrainChange> terrain;
		std::vector<uint32_t> trees;
		std::map<SectionID, TrackSection> added;
		std::map<SectionID, TrackSection> removed;
		Money cost = 0;
		bool brush = false;
	};

	uint32_t seed = 1;
	uint64_t random_state = 1;
	uint64_t tick = 0;
	Money money = START_MONEY;
	Terrain terrain;
	std::vector<uint8_t> river;
	std::vector<uint8_t> locks;
	std::map<NodeID, TrackNode> nodes;
	std::map<SectionID, TrackSection> sections;
	uint32_t next_id = 1;
	std::vector<Tree> trees;
	std::vector<Building> buildings;
	std::optional<Train> train;
	uint32_t revision = 1;

	std::vector<Edit> undo_stack;
	std::vector<Edit> redo_stack;

	double Random();
	void Generate();
	void ApplyEdit(const Edit &edit, bool forward);
	void AddSection(SectionID id, const TrackSection &section);
	void RemoveSection(SectionID id);
	void ChangeLocks(const TrackSection &section, int change);
	void LockBuildings();
	void UpdateRoute();

	CommandResult Run(const BuildTrack &command);
	CommandResult Run(const TerrainBrush &command);
	CommandResult Run(const DemolishTrack &command);
	CommandResult Run(const PlaceTrain &command);
	CommandResult Run(const RemoveTrain &command);
	CommandResult Run(const SetTrainRunning &command);
};

} // namespace rf

#endif /* RIVERFOLD_SIM_WORLD_H */
