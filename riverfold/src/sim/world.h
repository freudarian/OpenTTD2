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
#include "network.h"
#include "train.h"

#include <map>
#include <optional>
#include <set>
#include <variant>

namespace rf {

/** End of a track, or the place where two sections join. */
struct TrackNode {
	Vec2 pos;
	double height = 0;
	std::vector<SectionID> sections; ///< More than two make a switch.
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
/** Place signals on a track, or change the one that is there. */
struct BuildSignals {
	SectionID section;
	double distance = 0;
	SignalType type = SignalType::PathOneWay;
	uint8_t faces = FACES_FORWARD;
	double spacing = 0; ///< Repeat them this far apart, up to the next switches. 0 places one.
};
struct RemoveSignal { SignalID signal; };
struct TurnTrain { TrainID train; }; ///< Look for a way in the other direction.
struct UndoEdit {};
struct RedoEdit {};
using Command = std::variant<BuildTrack, TerrainBrush, DemolishTrack, PlaceTrain, RemoveTrain, SetTrainRunning,
	BuildFacility, DemolishFacility, BuyTrain, SellTrain, SetOrders, SkipOrder, SendToDepot, FoundCompany, BuildSignals, RemoveSignal, TurnTrain, UndoEdit, RedoEdit>;

struct CommandResult {
	std::string error; ///< Empty when the command succeeded.
	Money cost = 0;
	uint32_t id = INVALID_ID; ///< New section, station, train or company, if any.

	bool Succeeded() const { return this->error.empty(); }
};

/** Tracks and buildings on each sample of a block. */
using LockBlock = std::array<uint8_t, LandBlock::CELLS * LandBlock::CELLS>;

/**
 * Picture of a part of the ground at one moment. It never changes, so another thread can draw it
 * while the game goes on.
 */
class GroundView {
public:
	std::shared_ptr<const Land> land;
	std::map<std::pair<int, int>, std::shared_ptr<const LandBlock>> changed;
	std::map<std::pair<int, int>, std::shared_ptr<const LockBlock>> locks;
	std::set<TreeID> felled;

	/* These work for samples outside the map too. */
	double SampleHeight(int x, int z) const;
	double HeightAt(Vec2 p) const;
	bool IsLocked(int x, int z) const;
	/** Trees of a block that stand. */
	std::vector<Tree> TreesIn(int bx, int bz) const;
};

/** The game state. Everything that changes goes through Execute(), Undo(), Redo() and Tick(). */
class World {
public:
	static constexpr double WATER_LEVEL = Land::WATER_LEVEL;
	static constexpr double RIVER_HALF_WIDTH = Land::RIVER_HALF_WIDTH;
	static constexpr Money START_MONEY = 3000000;
	static constexpr size_t MAX_NEWS = 40;
	static constexpr size_t MAX_DELIVERIES = 20;

	/** Make a map with the River Bend in the middle. */
	explicit World(uint32_t seed = 1, GameMode mode = GameMode::Company, MapSize size = {});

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
	const Land &GetLand() const { return *this->land; }
	std::shared_ptr<const Land> ShareLand() const { return this->land; }
	/** Picture of the ground from one block to another, both included. */
	GroundView ViewGround(int bx0, int bz0, int bx1, int bz1) const;
	GameMode Mode() const { return this->mode; }
	const std::vector<Company> &Companies() const { return this->companies; } ///< Company 1 comes first.
	const Company &GetCompany(CompanyID company) const { return this->companies.at(company - 1u); }
	Money Balance(CompanyID company = FIRST_COMPANY) const { return this->GetCompany(company).money; }
	bool CanPay(CompanyID company, Money cost) const { return cost <= 0 || this->mode == GameMode::Creative || cost <= this->Balance(company); }
	const std::map<FacilityID, Facility> &Facilities() const { return this->facilities; }
	const std::vector<Industry> &Industries() const { return this->industries; }
	const std::vector<NewsItem> &News() const { return this->news; } ///< Oldest first.
	uint32_t Wasted(CargoType cargo) const { return this->wasted[cargo]; } ///< Lost by bad service, sold trains and demolished stations.
	const std::map<TrainID, Train> &Trains() const { return this->trains; }
	const Train *GetTrain(TrainID id) const;
	const std::map<SignalID, Signal> &Signals() const { return this->signals; }
	const Network &GetNetwork() const { return this->network; }
	/** May a train pass a signal? */
	bool IsSignalGreen(SignalID id, bool reversed) const;
	/** Why a signal cannot be placed, or nothing when it can. */
	std::string CheckSignal(SectionID section, double distance, CompanyID company, SignalID replaced = INVALID_ID) const;
	SignalID SignalNear(SectionID section, double distance, double reach) const;
	/** Train that keeps a part of the given track for itself, or INVALID_ID. */
	TrainID TrainHolding(const std::vector<TrackHold> &track, TrainID except = INVALID_ID) const;
	bool CanReach(TrainID train, FacilityID facility) const;
	TrainID TrainAt(FacilityID facility) const; ///< Train with any part in the station or depot.
	uint64_t TickCount() const { return this->tick; }
	uint32_t Seed() const { return this->seed; }
	const std::map<NodeID, TrackNode> &Nodes() const { return this->nodes; }
	const std::map<SectionID, TrackSection> &Sections() const { return this->sections; }
	const TrackSection *GetSection(SectionID id) const;
	bool IsStanding(TreeID tree) const { return !this->felled.contains(tree); }
	size_t FelledTrees() const { return this->felled.size(); }
	/** Call a function with the number and the tree for each tree that stands in a block. */
	template <typename Tfunc>
	void ForTreesIn(uint32_t block, Tfunc func) const
	{
		const std::shared_ptr<const LandBlock> land_block = this->terrain.GetBlock(block);
		for (uint32_t i = 0; i < land_block->trees.size(); i++) {
			if (this->IsStanding(block * 256 + i)) func(block * 256 + i, land_block->trees[i]);
		}
	}
	const std::vector<Building> &Buildings() const { return this->land->Buildings(); }
	uint32_t Revision() const { return this->revision; } ///< Goes up when tracks or trees change.

	/** Does the sample carry a track or building? */
	bool IsLocked(uint32_t index) const { return this->LocksOn(index) != 0; }
	/** Number of tracks and buildings on a sample. */
	int LocksOn(uint32_t index) const
	{
		const int x = this->terrain.ColumnOf(index), z = this->terrain.RowOf(index);
		const auto &block = this->locks[this->terrain.BlockOf(x, z)];
		return block == nullptr ? 0 : (*block)[Terrain::Within(x, z)];
	}
	/** Ground samples that a track on the ground keeps, in order. */
	std::vector<uint32_t> SamplesUnder(const TrackSection &section) const;
	bool IsRiver(uint32_t index) const { return this->terrain.IsRiver(index); }
	bool IsRiver(Vec2 pos) const;

	/** Outward direction and grade of a track end. Empty unless the node has exactly one section. */
	std::optional<TrackPose> OpenEnd(NodeID id) const;

	/**
	 * Where a new track can join. It leaves an open end straight ahead, and a switch or the middle of a track
	 * in one of two directions.
	 * @param node Node to join, or INVALID_ID.
	 * @param on Place to join when there is no node.
	 * @param towards Place that shows which direction is wanted.
	 */
	std::optional<TrackPose> JoinPose(NodeID node, const TrackJoin &on, Vec2 towards) const;

	/** Centre of the river of the River Bend, on a map of the smallest size. */
	static double RiverCentre(double x) { return Land::HomeRiverCentre(x); }

	/** Fingerprint of the complete state. Computers in the same game compare it to know that they agree. */
	uint64_t Hash() const;

private:
	friend struct SaveAccess;

	/** A track that was cut in two for a switch. */
	struct Split {
		SectionID whole = INVALID_ID;
		SectionID first = INVALID_ID;
		SectionID second = INVALID_ID;
		double at = 0; ///< Distance along the whole.
		double length = 0;
	};

	/** Something that can be undone. */
	struct Edit {
		CompanyID company = FIRST_COMPANY;
		std::vector<TerrainChange> terrain;
		std::vector<TreeID> trees;
		std::map<SectionID, TrackSection> added;
		std::map<SectionID, TrackSection> removed;
		std::map<SectionID, std::pair<double, double>> levelled; ///< Changed distances of sections that are both removed and added.
		std::map<FacilityID, Facility> added_facilities;
		std::map<FacilityID, Facility> removed_facilities;
		std::map<SignalID, Signal> added_signals;
		std::map<SignalID, Signal> removed_signals;
		std::vector<Split> splits;
		/** Places before a split, to bring them back exactly. */
		std::map<TrainID, Train> old_trains;
		std::map<FacilityID, Facility> old_facilities;
		std::map<SignalID, Signal> old_signals;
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
	CargoAmounts wasted;
	std::shared_ptr<const Land> land;
	Terrain terrain;
	std::vector<std::shared_ptr<LockBlock>> locks; ///< For each block, or nullptr when it is free.
	std::map<NodeID, TrackNode> nodes;
	std::map<SectionID, TrackSection> sections;
	uint32_t next_id = 1;
	std::set<TreeID> felled;
	std::map<TrainID, Train> trains;
	std::map<SignalID, Signal> signals;
	Network network; ///< Follows from the tracks and signals, so it is not saved.
	uint32_t revision = 1;

	std::vector<Edit> undo_stack;
	std::vector<Edit> redo_stack;

	void ApplyEdit(Edit &edit, bool forward);
	void MoveToParts(const Split &split);
	void SplitSection(Edit &edit, TrackJoin &on, TrackJoin *other, NodeID node);
	void UpdateNetwork() { this->network = BuildNetwork(this->sections, this->nodes, this->signals); }
	void Commit(Edit &&edit);
	bool Blocked(const Edit &edit, bool forward) const;
	void AddSection(SectionID id, const TrackSection &section);
	void RemoveSection(SectionID id);
	void ChangeLock(int x, int z, int change);
	void ChangeLocks(const TrackSection &section, int change);
	void LockBuildings();
	void ShiftRoutes(const Edit &edit, bool forward);
	Company &Owner(CompanyID company) { return this->companies.at(company - 1u); }
	void Book(CompanyID company, LedgerKind kind, Money amount);
	void AddNews(NewsType type, CompanyID company, std::string place, Money amount = 0, CargoType cargo = CargoType::Grain);
	Train *OwnTrain(TrainID id, CompanyID company);
	uint32_t Random();
	uint32_t MoveCargo(CargoType cargo, uint32_t amount, const std::vector<FacilityID> &stations, CargoSource source);
	void TickRatings();
	void TickIndustry(Industry &industry, uint32_t index);
	void TickIndustries();
	void TickMonth();
	enum class Movement : uint8_t { Going, Arrived, Waiting, NoWay };
	Movement MoveTrain(TrainID id, Train &train, const std::vector<FacilityID> &facilities, bool line_end);
	void TickTestTrain(TrainID id, Train &train);
	void TickTrain(TrainID id, Train &train);
	void Arrive(Train &train, FacilityID id);
	bool HandleCargo(Train &train);
	void PutInDepot(Train &train, FacilityID depot);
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
	CommandResult Run(const BuildSignals &command, CompanyID company);
	CommandResult Run(const RemoveSignal &command, CompanyID company);
	CommandResult Run(const TurnTrain &command, CompanyID company);
	CommandResult Run(const UndoEdit &command, CompanyID company);
	CommandResult Run(const RedoEdit &command, CompanyID company);
};

} // namespace rf

#endif /* RIVERFOLD_SIM_WORLD_H */
