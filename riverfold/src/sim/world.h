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
	CompanyID owner = FIRST_COMPANY;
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
struct PlaceTrain { SectionID section; }; ///< The free test train of Creative mode.
struct RemoveTrain { TrainID train; };
struct SetTrainRunning { TrainID train; bool running; };
struct BuildFacility { FacilityDraft draft; };
struct DemolishFacility { FacilityID facility; };
struct BuyTrain { FacilityID depot; uint32_t wagons; };
struct SellTrain { TrainID train; };
struct SetOrders { TrainID train; std::vector<Order> orders; };
struct SkipOrder { TrainID train; };
struct SendToDepot { TrainID train; };
struct FoundCompany { std::string name; };
struct UndoEdit {};
struct RedoEdit {};
using Command = std::variant<BuildTrack, TerrainBrush, DemolishTrack, PlaceTrain, RemoveTrain, SetTrainRunning,
	BuildFacility, DemolishFacility, BuyTrain, SellTrain, SetOrders, SkipOrder, SendToDepot, FoundCompany, UndoEdit, RedoEdit>;

struct CommandResult {
	std::string error; ///< Empty when the command succeeded.
	Money cost = 0;
	uint32_t id = INVALID_ID; ///< New section, station, train or company, if any.

	bool Succeeded() const { return this->error.empty(); }
};

/** The game state. Everything that changes goes through Execute(), Undo(), Redo() and Tick(). */
class World {
public:
	static constexpr double WATER_LEVEL = 10;
	static constexpr double RIVER_HALF_WIDTH = 24;
	static constexpr Money START_MONEY = 3000000;
	static constexpr size_t MAX_NEWS = 40;
	static constexpr size_t MAX_DELIVERIES = 20;

	/** Make the River Bend map. */
	explicit World(uint32_t seed = 1, GameMode mode = GameMode::Company);

	/**
	 * Do what a player asks. The same commands in the same steps always give the same world,
	 * whoever sends them, which is what a game with several players needs.
	 * @param company Company of the player. Several players can use the same one.
	 */
	CommandResult Execute(const Command &command, CompanyID company = FIRST_COMPANY);

	bool CanUndo(CompanyID company = FIRST_COMPANY) const { return !this->undo_stack.empty() && this->undo_stack.back().company == company; }
	bool CanRedo(CompanyID company = FIRST_COMPANY) const { return !this->redo_stack.empty() && this->redo_stack.back().company == company; }
	bool Undo(CompanyID company = FIRST_COMPANY);
	bool Redo(CompanyID company = FIRST_COMPANY);

	/** Advance time by one step of 1/20 s. Edits can no longer be undone after this. */
	void Tick();

	const Terrain &Ground() const { return this->terrain; }
	GameMode Mode() const { return this->mode; }
	const std::vector<Company> &Companies() const { return this->companies; } ///< Company 1 comes first.
	const Company &GetCompany(CompanyID company) const { return this->companies.at(company - 1u); }
	Money Balance(CompanyID company = FIRST_COMPANY) const { return this->GetCompany(company).money; }
	bool CanPay(CompanyID company, Money cost) const { return cost <= 0 || this->mode == GameMode::Creative || cost <= this->Balance(company); }
	const std::map<FacilityID, Facility> &Facilities() const { return this->facilities; }
	const std::vector<Industry> &Industries() const { return this->industries; }
	const std::vector<NewsItem> &News() const { return this->news; } ///< Oldest first.
	uint32_t Wasted() const { return this->wasted; } ///< Tonnes of grain lost with sold trains and demolished stations.
	const std::map<TrainID, Train> &Trains() const { return this->trains; }
	const Train *GetTrain(TrainID id) const;
	TrainID TrainOnLine(SectionID section) const; ///< Train that can reach the section, or INVALID_ID.
	TrainID TrainAt(const Facility &facility) const; ///< Train with any part in the station or depot.
	uint64_t TickCount() const { return this->tick; }
	uint32_t Seed() const { return this->seed; }
	const std::map<NodeID, TrackNode> &Nodes() const { return this->nodes; }
	const std::map<SectionID, TrackSection> &Sections() const { return this->sections; }
	const TrackSection *GetSection(SectionID id) const;
	const std::vector<Tree> &Trees() const { return this->trees; }
	const std::vector<Building> &Buildings() const { return this->buildings; }
	uint32_t Revision() const { return this->revision; } ///< Goes up when tracks or trees change.

	/** Does the sample carry a track or building? */
	bool IsLocked(uint32_t index) const { return this->locks[index] != 0; }
	/** Number of tracks and buildings on a sample. */
	int LocksOn(uint32_t index) const { return this->locks[index]; }
	/** Ground samples that a track on the ground keeps, in order. */
	static std::vector<uint32_t> SamplesUnder(const TrackSection &section);
	bool IsRiver(uint32_t index) const { return this->river[index] != 0; }
	bool IsRiver(Vec2 pos) const;

	/** Outward direction and grade of a track end. Empty unless the node has exactly one section. */
	std::optional<TrackPose> OpenEnd(NodeID id) const;

	/** Centre of the river at a position from west to east. */
	static double RiverCentre(double x);

	/** Fingerprint of the complete state. Computers in the same game compare it to know that they agree. */
	uint64_t Hash() const;

private:
	friend struct SaveAccess;

	/** Something that can be undone. */
	struct Edit {
		CompanyID company = FIRST_COMPANY;
		std::vector<TerrainChange> terrain;
		std::vector<uint32_t> trees;
		std::map<SectionID, TrackSection> added;
		std::map<SectionID, TrackSection> removed;
		std::map<SectionID, std::pair<double, double>> levelled; ///< Changed distances of sections that are both removed and added.
		std::map<FacilityID, Facility> added_facilities;
		std::map<FacilityID, Facility> removed_facilities;
		Money cost = 0;
		bool brush = false;
	};

	uint32_t seed = 1;
	uint64_t random_state = 1;
	uint64_t tick = 0;
	GameMode mode = GameMode::Company;
	std::vector<Company> companies;
	std::map<FacilityID, Facility> facilities;
	std::vector<Industry> industries;
	std::vector<NewsItem> news;
	uint32_t wasted = 0;
	Terrain terrain;
	std::vector<uint8_t> river;
	std::vector<uint8_t> locks;
	std::map<NodeID, TrackNode> nodes;
	std::map<SectionID, TrackSection> sections;
	uint32_t next_id = 1;
	std::vector<Tree> trees;
	std::vector<Building> buildings;
	std::map<TrainID, Train> trains;
	uint32_t revision = 1;

	std::vector<Edit> undo_stack;
	std::vector<Edit> redo_stack;

	double Random();
	void Generate();
	void ApplyEdit(const Edit &edit, bool forward);
	void Commit(Edit &&edit);
	bool Blocked(const Edit &edit, bool forward) const;
	bool LinesAreShared() const;
	void AddSection(SectionID id, const TrackSection &section);
	void RemoveSection(SectionID id);
	void ChangeLocks(const TrackSection &section, int change);
	void LockBuildings();
	void UpdateRoutes();
	Company &Owner(CompanyID company) { return this->companies.at(company - 1u); }
	void Book(CompanyID company, LedgerKind kind, Money amount);
	void AddNews(NewsType type, CompanyID company, std::string place, Money amount = 0);
	Train *OwnTrain(TrainID id, CompanyID company);
	void TickIndustries();
	void TickMonth();
	void TickTrain(Train &train);
	void Arrive(Train &train, FacilityID id);
	bool HandleCargo(Train &train);
	void PayDelivery(Train &train);

	CommandResult Run(const BuildTrack &command, CompanyID company);
	CommandResult Run(const TerrainBrush &command, CompanyID company);
	CommandResult Run(const DemolishTrack &command, CompanyID company);
	CommandResult Run(const PlaceTrain &command, CompanyID company);
	CommandResult Run(const RemoveTrain &command, CompanyID company);
	CommandResult Run(const SetTrainRunning &command, CompanyID company);
	CommandResult Run(const BuildFacility &command, CompanyID company);
	CommandResult Run(const DemolishFacility &command, CompanyID company);
	CommandResult Run(const BuyTrain &command, CompanyID company);
	CommandResult Run(const SellTrain &command, CompanyID company);
	CommandResult Run(const SetOrders &command, CompanyID company);
	CommandResult Run(const SkipOrder &command, CompanyID company);
	CommandResult Run(const SendToDepot &command, CompanyID company);
	CommandResult Run(const FoundCompany &command, CompanyID company);
	CommandResult Run(const UndoEdit &command, CompanyID company);
	CommandResult Run(const RedoEdit &command, CompanyID company);
};

} // namespace rf

#endif /* RIVERFOLD_SIM_WORLD_H */
