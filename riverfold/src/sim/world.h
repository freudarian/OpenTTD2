/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file world.h The simulated world and the commands that change it. */

#ifndef RIVERFOLD_SIM_WORLD_H
#define RIVERFOLD_SIM_WORLD_H

#include "fields.h"
#include "finance.h"
#include "disaster.h"
#include "aircraft.h"
#include "planner.h"
#include "road.h"
#include "road_vehicle.h"
#include "settings.h"
#include "subsidy.h"
#include "terrain.h"
#include "network.h"
#include "ship.h"
#include "town.h"
#include "train.h"
#include "water.h"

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
struct DemolishFacility { FacilityID facility; }; ///< One platform of a station, or a depot.
struct RenameFacility { FacilityID facility; std::string name; };
struct BuyTrain { FacilityID depot; uint32_t wagons; VehicleKind engine = VehicleKind::Locomotive; VehicleKind wagon = VehicleKind::GrainWagon; };
struct SellTrain { TrainID train; };
struct SetOrders { TrainID train; std::vector<Order> orders; };
constexpr uint32_t INVALID_ORDER = 0xFFFFFFFF;
struct SkipOrder { TrainID train; uint32_t to = INVALID_ORDER; }; ///< To the next order, or to another one.
struct SendToDepot { TrainID train; };
struct FoundCompany { std::string name; bool computer = false; };
struct BorrowMoney { LoanChoice choice = LoanChoice::Step; Money amount = 0; };
struct RepayMoney { LoanChoice choice = LoanChoice::Step; Money amount = 0; };
struct GiveMoney { CompanyID to; Money amount; };
struct RenameCompany { std::string name; };
struct RenamePresident { std::string name; };
struct SetCompanyColour { uint8_t colour; bool second = false; }; ///< Second: the other colour of its vehicles, which can be the same as that of another company.
struct BuildHeadquarters { Vec2 pos; double heading; }; ///< The first time is free. Moving costs 1% of the value of the company.
struct BuyCompany { CompanyID company; bool hostile = false; }; ///< Hostile: buy a healthy company of the computer.
struct BuildIndustry { IndustryKind kind; Vec2 pos; double heading; };
struct ProspectIndustry { IndustryKind kind; }; ///< Pay for a search, which may find a place anywhere on the map, or nothing.
struct ChangeSetting { SettingID setting; int64_t value; };
struct BuildRoad { RoadDraft draft; };
struct DemolishRoad { RoadID road; };
struct DemolishHouse { HouseID house; };
struct DoTownAction { TownID town; TownAction action; };
struct BuildTown { TownSeed seed; }; ///< A company founds a town.
struct AcceptPreview { VehicleKind kind; };
struct HideModel { VehicleKind kind; bool hidden; };
struct RenameModel { VehicleKind kind; std::string name; }; ///< An empty name brings the old one back.
struct BuyVehicles { TrainID train; VehicleKind kind; uint32_t count = 1; }; ///< For a train in a depot.
struct SellVehicle { TrainID train; uint32_t index; };
struct MoveVehicle { TrainID train; uint32_t from; uint32_t to; };
struct RenameTrain { TrainID train; std::string name; };
struct SetServiceDays { TrainID train; uint32_t days; bool own = true; bool percent = false; }; ///< Not own: follow the choice of the company. Percent: days is the part of the reliability that it may lose.
struct SetCompanyServiceDays { bool road; uint32_t days; bool percent = false; bool ship = false; bool aircraft = false; }; ///< For all trains, for all buses and trucks, for all ships, or for all aircraft.
struct PassRedSignal { TrainID train; bool pass = true; };  ///< Let a train go on at the next red signal, on sight.
struct RunVehiclesIn { uint32_t place; bool running; };     ///< Start or stop all vehicles in a depot or group.
struct SellVehiclesIn { FacilityID depot; };                ///< All that stand still there.
struct RenewVehiclesIn { FacilityID depot; };               ///< Follow the rules for renewal now, for all that stand still there.
struct SetManagerFace { ManagerFace face; };
struct SetPaint { PaintScheme scheme; Paint paint; };
struct CloseCompany { CompanyID company; }; ///< Sell everything that a company had. Only the host of a game can do this.
struct ReplaceModel { ReplaceRule rule; }; ///< The same model twice ends the rule for it.
struct SetRenewal { RenewSettings settings; };
struct BuyRoadVehicle { FacilityID depot; VehicleKind kind = VehicleKind::RobinBus; };
struct BuyShip { FacilityID depot; VehicleKind kind = VehicleKind::PuffinFerry; CargoType cargo = CargoType::End; }; ///< CargoType::End: what the model normally carries.
struct RefitShip { TrainID ship; CargoType cargo; }; ///< In a depot. What is on board is lost.
struct BuildCanal { CanalDraft draft; };
struct DemolishCanal { CanalID canal; };
struct ReplaceBridge { bool road; uint32_t way; double at; BridgeKind kind; }; ///< The bridge at a distance from the start of a road, or at a station on a track.
struct BuyAircraft { FacilityID airport; VehicleKind kind = VehicleKind::Lapwing; };
struct SetRoadDirection { RoadID road; int8_t one_way = 0; }; ///< As Road::one_way.
struct SetTramTracks { RoadID road; bool tram = true; }; ///< Lay tram tracks in a road, or take them out.
struct RenameTown { TownID town; std::string name; };
struct PlaceHouse { uint8_t type; Vec2 pos; bool keep = false; bool replace = false; }; ///< It faces the closest street, or takes the place of the house there.
struct PlaceHouses { uint8_t type; Vec2 from, to; bool keep = false; bool replace = false; }; ///< As many small houses as fit in a box.
struct ExpandTown { TownID town; uint32_t amount = 0; }; ///< In Creative mode. 0: more for a bigger town.
struct DeleteTown { TownID town; };
struct PlantTrees { Vec2 from, to; uint8_t kind = 255; }; ///< One on each square of 16 m in a box. 255: what suits the place. See Tree::kind.
struct TurnRoadVehicle { TrainID vehicle; }; ///< Turn around at the next junction.
/* Trains that share orders also share every change to them. */
struct InsertOrder { TrainID train; uint32_t index; Order order; }; ///< Before the order with this number, or at the end.
struct DeleteOrder { TrainID train; uint32_t index; };
struct MoveOrder { TrainID train; uint32_t from; uint32_t to; };
struct ChangeOrder { TrainID train; uint32_t index; Order order; };
struct CopyOrders { TrainID train; TrainID from; bool share; }; ///< From INVALID_ID: keep the orders, but stop sharing them.
struct CloneTrain { TrainID train; FacilityID depot; bool share; };
struct SetTimetable { TrainID train; uint32_t order; TimetableField field; uint32_t value; bool fixed = true; }; ///< Order INVALID_ORDER: all of them. Not fixed: measure it.
struct StartTimetable { TrainID train; uint64_t start; bool spread = false; }; ///< Spread: all trains that share these orders, with equal distances.
struct MeasureTimetable { TrainID train; bool on; bool keep_waits = false; }; ///< Fill in the timetable during the next round.
struct ForgetLateness { TrainID train; bool all = false; };
constexpr uint32_t NEW_GROUP = 0xFFFFFFFF;
struct CreateGroup { std::string name = {}; uint32_t parent = 0; };
struct ChangeGroup { uint32_t group; TrainGroup to; }; ///< The owner stays the same.
struct DeleteGroup { uint32_t group; };
struct AddToGroup { TrainID train; uint32_t group; bool sharers = false; }; ///< Group 0: no group. Sharers: with all trains that share its orders.
/** Place signals on a track, or change the one that is there. */
struct BuildSignals {
	SectionID section;
	double distance = 0;
	SignalType type = SignalType::PathOneWay;
	uint8_t faces = FACES_FORWARD;
	double spacing = 0; ///< Repeat them this far apart, up to the next switches. 0 places one.
	bool semaphore = false; ///< Arms instead of lights.
};
struct RemoveSignal { SignalID signal; };
struct TurnTrain { TrainID train; }; ///< Look for a way in the other direction.
struct BuyLand { Vec2 from; Vec2 to; };  ///< All free plots between two corners. Nobody else can build there.
struct SellLand { Vec2 from; Vec2 to; }; ///< The company's own plots.
struct PlaceSign { Vec2 pos; std::string text; };
struct ChangeSign { uint32_t sign; std::string text; }; ///< Without text it goes away.
struct MoveSign { uint32_t sign; Vec2 pos; };
struct UndoEdit {};
struct RedoEdit {};
using Command = std::variant<BuildTrack, TerrainBrush, DemolishTrack, PlaceTrain, RemoveTrain, SetTrainRunning,
	BuildFacility, DemolishFacility, BuyTrain, SellTrain, SetOrders, SkipOrder, SendToDepot, FoundCompany, BuildSignals, RemoveSignal, TurnTrain, UndoEdit, RedoEdit,
	BuildIndustry, ProspectIndustry, ChangeSetting,
	BorrowMoney, RepayMoney, GiveMoney, RenameCompany, RenamePresident, SetCompanyColour, BuildHeadquarters, BuyCompany,
	BuildRoad, DemolishRoad, DemolishHouse, DoTownAction, BuildTown,
	AcceptPreview, HideModel, RenameModel, BuyVehicles, SellVehicle, MoveVehicle, RenameTrain, SetServiceDays, ReplaceModel, SetRenewal,
	InsertOrder, DeleteOrder, MoveOrder, ChangeOrder, CopyOrders, CloneTrain, SetTimetable, StartTimetable, MeasureTimetable, ForgetLateness, CreateGroup, ChangeGroup, DeleteGroup, AddToGroup,
	RenameFacility, BuyLand, SellLand, PlaceSign, ChangeSign, MoveSign,
	BuyRoadVehicle, TurnRoadVehicle, SetRoadDirection, SetTramTracks, RenameTown, PlaceHouse, PlaceHouses, ExpandTown, DeleteTown, PlantTrees,
	SetCompanyServiceDays, PassRedSignal, RunVehiclesIn, SellVehiclesIn, RenewVehiclesIn, SetManagerFace, SetPaint, CloseCompany,
	BuyShip, RefitShip, BuildCanal, DemolishCanal, ReplaceBridge, BuyAircraft>;

namespace rules {
	constexpr double PLOT_SIZE = 16;       ///< Metres, of each side of the land that companies buy.
	constexpr Money PLOT_PRICE = 4800;
	constexpr int64_t MOST_PLOTS = 4096;   ///< In one go.
	constexpr size_t MOST_SIGNS = 64000;
}

/** Column and row of a piece of land. */
using PlotKey = std::pair<int32_t, int32_t>;

PlotKey PlotAt(Vec2 pos);

/** Text that a player puts on the map. */
struct Sign {
	static constexpr size_t MAX_TEXT = 124; ///< Bytes.

	CompanyID owner = FIRST_COMPANY; ///< 0 when the company is gone.
	Vec2 pos;
	std::string text;
};

struct CommandResult {
	std::string error; ///< Empty when the command succeeded.
	Money cost = 0;
	uint32_t id = INVALID_ID; ///< New section, station, train or company, if any.
	std::string note{};       ///< Something else to tell the player.

	bool Succeeded() const { return this->error.empty(); }
};

/** A tree that somebody planted. It starts small. */
struct PlantedTree {
	static constexpr uint8_t GROWN = 6; ///< Months until it is as big as the others, as in OpenTTD.

	Tree tree;
	uint8_t age = 0; ///< Months, up to GROWN.

	Tree Now() const
	{
		Tree now = this->tree;
		now.size = static_cast<float>(now.size * (0.4 + 0.1 * this->age));
		return now;
	}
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
	std::map<TreeID, PlantedTree> planted;
	std::vector<FarmField> fields; ///< Those that touch these blocks.

	/* These work for samples outside the map too. */
	double SampleHeight(int x, int z) const;
	double HeightAt(Vec2 p) const;
	bool IsLocked(int x, int z) const;
	const FarmField *FieldAt(Vec2 p) const;
	/** What the ground looks like now. Land::CoverAt() only knows the fields of the first day. */
	GroundCover CoverAt(Vec2 p) const;
	/** Trees of a block that stand. */
	std::vector<Tree> TreesIn(int bx, int bz) const;
};

/** The game state. Everything that changes goes through Execute(), Undo(), Redo() and Tick(). */
class World {
public:
	static constexpr double WATER_LEVEL = Land::WATER_LEVEL;
	static constexpr double RIVER_HALF_WIDTH = Land::RIVER_HALF_WIDTH;
	static constexpr Money START_MONEY = 3000000;
	static constexpr size_t MAX_NEWS = 1024;
	static constexpr size_t MIN_NEWS = 30; ///< The latest items stay, however old they are.
	static constexpr size_t MAX_DELIVERIES = 20;

	/** Make a map with the River Bend in the middle. */
	explicit World(uint32_t seed = 1, GameMode mode = GameMode::Company, MapSize size = {});
	/** Make a new map by the rules of OpenTTD. Its towns are places without houses yet, see Land::Towns(). */
	World(uint32_t seed, GameMode mode, MapSize size, const MapSettings &settings);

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
	bool CanPay(CompanyID company, Money cost) const { return cost <= 0 || this->mode == GameMode::Creative || this->settings.infinite_money || cost <= this->Balance(company); }
	const std::map<FacilityID, Facility> &Facilities() const { return this->facilities; }
	const std::vector<Industry> &Industries() const { return this->industries; }
	const std::vector<NewsItem> &News() const { return this->news; } ///< Oldest first.
	uint32_t Wasted(CargoType cargo) const { return this->wasted[cargo]; } ///< Lost by bad service, sold trains and demolished stations.
	const std::map<TrainID, Train> &Trains() const { return this->trains; }
	const Train *GetTrain(TrainID id) const;
	/** Buses and trucks. Most commands for trains also work for them, with their number. */
	const std::map<TrainID, RoadVehicle> &RoadVehicles() const { return this->road_vehicles; }
	const std::map<TrainID, Ship> &Ships() const { return this->ships; }
	const std::map<CanalID, Canal> &Canals() const { return this->canals; }
	const WaterMap &Water() const { return this->water; } ///< Where ships can sail, apart from canals.
	/** The way that a ship would take. */
	WaterPath FindWaterPath(const WaterPlace &from, const std::vector<WaterPlace> &goals) const { return this->water.FindPath(*this, from, goals); }
	/** Aeroplanes and helicopters. Most commands for trains also work for them, with their number. */
	const std::map<TrainID, Aircraft> &Planes() const { return this->aircraft; }
	uint32_t NoiseAt(TownID town) const; ///< Of all airports that belong to a town.
	uint32_t MostNoise(TownID town) const; ///< That its council allows.
	/** Vehicles with their front on a lane. */
	const std::vector<TrainID> &VehiclesOn(RoadLane lane) const { return this->traffic.On(lane); }
	/** Step of the last delivery to a station, if there was one. */
	std::optional<uint64_t> LastUnloaded(FacilityID station) const
	{
		auto it = this->last_unloaded.find(station);
		return it == this->last_unloaded.end() ? std::nullopt : std::optional(it->second);
	}
	const Carrier *GetCarrier(TrainID id) const; ///< Train, bus, truck, ship or aircraft.
	std::vector<std::pair<TrainID, const Carrier *>> Carriers() const; ///< All trains, buses, trucks, ships and aircraft, but no test trains.
	/** For each of Roads().Crossings(): are the lights on? */
	const std::vector<CrossingState> &CrossingStates() const { return this->crossing_states; }
	/** Stops and road depots, with the road that they stand on. */
	const std::multimap<RoadID, FacilityID> &RoadFacilities() const { return this->road_facilities; }
	auto RoadFacilitiesOn(RoadID road) const { return this->road_facilities.equal_range(road); }
	const std::map<SignalID, Signal> &Signals() const { return this->signals; }
	const Network &GetNetwork() const { return this->network; }
	/** May a train pass a signal? */
	bool IsSignalGreen(SignalID id, bool reversed) const;
	/** Why a signal cannot be placed, or nothing when it can. */
	std::string CheckSignal(SectionID section, double distance, CompanyID company, SignalID replaced = INVALID_ID) const;
	SignalID SignalNear(SectionID section, double distance, double reach) const;
	/** Train that keeps a part of the given track for itself, or INVALID_ID. */
	TrainID TrainHolding(const std::vector<TrackHold> &track, TrainID except = INVALID_ID) const;
	bool CanReach(TrainID train, FacilityID facility) const { return this->WayTo(train, facility).has_value(); }
	/** Metres to a station or depot, with the extra costs for what is on the way. */
	std::vector<FacilityID> PlatformsFor(FacilityID station, const Carrier &carrier) const; ///< The platforms or stops that a vehicle can use.
	bool HasRoadWorks(RoadID road) const { return this->road_works.contains(road); } ///< Then nobody can drive there.
	const std::map<RoadID, uint64_t> &RoadWorks() const { return this->road_works; } ///< Closed roads, and until when.
	std::vector<FacilityID> PlatformsOf(FacilityID station) const; ///< The first platform and the others. A depot has only one.
	/** Can the train reach any of these places without turning, from where it may go now? */
	bool CanGoOn(TrainID id, const Train &train, const std::vector<FacilityID> &places) const;
	std::optional<double> WayTo(TrainID train, FacilityID facility) const;
	TrainID TrainAt(FacilityID facility) const; ///< Train with any part in the station or depot.
	uint64_t TickCount() const { return this->tick; }
	uint32_t Seed() const { return this->seed; }
	const std::map<NodeID, TrackNode> &Nodes() const { return this->nodes; }
	const std::map<SectionID, TrackSection> &Sections() const { return this->sections; }
	const TrackSection *GetSection(SectionID id) const;
	/** Tracks that could be near a box, in order. */
	std::vector<SectionID> SectionsNear(Vec2 low, Vec2 high) const { return this->section_index.Find(low, high); }
	const RoadNetwork &Roads() const { return this->roads; }
	const std::map<TownID, Town> &Towns() const { return this->towns; }
	const std::map<HouseID, House> &Houses() const { return this->houses; }
	/** Houses that could be near a box, in order. */
	std::vector<HouseID> HousesNear(Vec2 low, Vec2 high) const { return this->house_index.Find(low, high); }
	uint32_t Year() const { return static_cast<uint32_t>(this->Today().year); }
	/** Height of the water at a place. */
	double WaterHeight(Vec2 pos) const;
	bool IsStanding(TreeID tree) const { return !this->felled.contains(tree); }
	size_t FelledTrees() const { return this->felled.size(); }
	const std::map<TreeID, PlantedTree> &PlantedTrees() const { return this->planted; } ///< Some may be felled again.
	Vec2 PlaceOfTree(TreeID tree) const;
	/** Fields of farms, those that are gone included. First those of the land. Only on new maps. */
	const std::vector<FarmField> &Fields() const { return this->fields; }
	const FarmField *FieldAt(Vec2 pos) const;
	uint32_t FieldRevision() const { return this->field_revision; } ///< Goes up when a field changes.
	/** Call a function with the number and the tree for each tree that stands in a block. */
	template <typename Tfunc>
	void ForTreesIn(uint32_t block, Tfunc func) const
	{
		const std::shared_ptr<const LandBlock> land_block = this->terrain.GetBlock(block);
		for (uint32_t i = 0; i < land_block->trees.size(); i++) {
			if (this->IsStanding(block * 256 + i)) func(block * 256 + i, land_block->trees[i]);
		}
		for (auto it = this->planted.lower_bound(block * 256); it != this->planted.end() && it->first / 256 == block; ++it) {
			if (this->IsStanding(it->first)) func(it->first, it->second.Now());
		}
	}
	/** All buildings: first those of the land, then those that were added. A building that is gone lies far outside the map. */
	const std::vector<Building> &Buildings() const { return this->buildings; }
	const GameSettings &Settings() const { return this->settings; }
	Date Today() const { return DateOf(this->tick, this->settings.start_year); }
	const std::map<uint32_t, TrainGroup> &Groups() const { return this->groups; }
	bool IsInGroup(uint32_t group, uint32_t parent) const; ///< Also in a group inside a group.
	uint8_t ColourOf(const Carrier &train) const; ///< Of its group, or of the company.
	Paint PaintOf(const Carrier &carrier, size_t vehicle) const; ///< Both colours of one vehicle.
	const VehicleModel &Model(VehicleKind kind) const { return this->models[static_cast<size_t>(kind)]; }
	std::string ModelName(VehicleKind kind) const;
	/** Of one vehicle, in the money of today. */
	Money ModelPrice(VehicleKind kind) const { return this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(GetVehicleSpec(kind).price); }
	bool CanBuyModel(VehicleKind kind, CompanyID company) const;
	FacilityID DepotOf(const Train &train) const; ///< Where the train stands still, or INVALID_ID.
	const std::map<uint32_t, Visitor> &Visitors() const { return this->visitors; } ///< Airships, UFOs and other strange things.
	const std::map<uint32_t, Sign> &Signs() const { return this->signs; }
	const std::map<PlotKey, CompanyID> &Plots() const { return this->plots; } ///< Land that companies bought.
	CompanyID LandOwner(Vec2 pos) const; ///< Company that bought this land, or 0.
	CompanyID LandOwnerNear(Vec2 pos, double reach, CompanyID company) const; ///< Company other than the given one that owns land in a square around a place, or 0.
	std::string LandProblem(CompanyID owner) const; ///< Why nobody else can build on land of this company.
	std::vector<CompanyID> Ranking() const; ///< Companies, with the best performance of the last quarter first.
	NetworkCosts GetNetworkCosts(CompanyID company) const;
	const EconomyState &Economy() const { return this->economy; }
	const std::vector<Subsidy> &Subsidies() const { return this->subsidies; }
	Money MostToBorrow() const; ///< The highest loan that a company can have now.
	Score GetScore(CompanyID company) const; ///< Performance at this moment.
	Money CompanyValue(CompanyID company, bool with_loan = true) const;
	Money TakeoverPrice(CompanyID company) const; ///< Of a healthy company.
	bool HasRoomForFleet(CompanyID company, CompanyID other) const; ///< Can a company have the vehicles of another one too?
	TrainResult GetTrainResult(TrainID train) const;
	Money ProfitThisYear(TrainID train) const;
	/** Cargo that can be unloaded here: bit 0 for the first kind, and so on. */
	uint32_t AcceptedCargo(const Facility &station) const;
	/** Does anything near a station take this cargo without keeping a stock of it, such as a headquarters? */
	bool Consumes(const Facility &station, CargoType cargo) const;
	uint32_t CountCompanies(bool only_players = false) const; ///< That still exist.
	bool IsInRecession() const { return this->economy.months_to_change <= 0; }
	/** A price in the money of today. */
	Money Inflated(Money price) const { return this->economy.prices == EconomyState::ONE ? price : static_cast<Money>(price * static_cast<double>(this->economy.prices) / EconomyState::ONE); }
	/** Price now of something that is built, bought or demolished. */
	Money ConstructionPrice(Money price) const { return AtLevel(this->Inflated(price), this->settings.construction_costs); }
	/** Price now of what costs money all the time. */
	Money RunningPrice(Money price) const { return AtLevel(this->Inflated(price), this->settings.running_costs); }
	uint32_t CountIndustries(IndustryKind kind = IndustryKind::End) const; ///< That are open. IndustryKind::End counts all kinds.
	CompanyMask ServedBy(const Industry &industry) const; ///< Companies with trains for it: bit 0 for company 1, and so on.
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
	/** Is there water, natural or in a canal? */
	bool IsRiver(uint32_t index) const { return this->terrain.IsRiver(index) || (!this->canal_water.empty() && this->canal_water.contains(index)); }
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

	/**
	 * Build a town, with its first streets and houses. For a new map, before the first step.
	 * @return The town, or INVALID_ID if there is no room for it.
	 */
	TownID FoundTown(const TownSeed &seed);
	/** Build all towns of a new map. This is faster than one by one. */
	void FoundTowns(const std::vector<TownSeed> &seeds);

	/** Does a town only grow when it gets food? Those on the snow do, once they are more than a hamlet. */
	bool NeedsFood(const Town &town) const;
	bool NeedsWater(const Town &town) const; ///< The same for water, in the desert.
	/** House that could make room for a bank at a place, or INVALID_ID. */
	HouseID FindHouseFor(IndustryKind kind, Vec2 pos) const;

	/** Fingerprint of the complete state. Computers in the same game compare it to know that they agree. */
	uint64_t Hash() const;
	/** A quick one, of what changes often. A difference anywhere else shows up here soon after. */
	uint64_t QuickHash() const;
	/** Nobody can undo anything after this. Saved games don't have edits either, so this comes before somebody joins. */
	void ForgetEdits();

private:
	World(uint32_t seed, GameMode mode, std::shared_ptr<const Land> land);
	friend struct SaveAccess;
	friend struct MechanicsAccess;
	friend class TownBuilder;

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
		std::map<RoadID, Road> added_roads;
		std::map<RoadID, Road> removed_roads;
		std::map<HouseID, House> removed_houses;
		std::map<CanalID, Canal> added_canals;
		std::map<CanalID, Canal> removed_canals;
		TownID town = INVALID_ID; ///< Town that thinks differently about the company.
		int rating_change = 0;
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
	std::vector<Building> buildings;
	GameSettings settings;
	EconomyState economy;
	IndustryPlanner industry_planner;
	std::vector<Subsidy> subsidies;
	std::map<uint32_t, Visitor> visitors;
	uint32_t days_to_disaster = 0; ///< 0: not planned yet.
	std::map<uint32_t, Sign> signs;
	std::map<PlotKey, CompanyID> plots;
	std::map<uint32_t, TrainGroup> groups;
	std::vector<VehicleModel> models; ///< One for each VehicleKind.
	std::map<TrainID, TrainResult> train_results;
	std::map<FacilityID, uint32_t> station_accepts; ///< What each station accepted when that was last looked at.
	std::map<FacilityID, uint64_t> last_unloaded; ///< Step of the last delivery to each station.
	CargoAmounts wasted;
	std::shared_ptr<const Land> land;
	Terrain terrain;
	std::vector<std::shared_ptr<LockBlock>> locks; ///< For each block, or nullptr when it is free.
	std::map<NodeID, TrackNode> nodes;
	std::map<SectionID, TrackSection> sections;
	uint32_t next_id = 1;
	std::set<TreeID> felled;
	std::map<TreeID, PlantedTree> planted; ///< Their numbers come after those of the land.
	std::vector<FarmField> fields;
	std::map<TrainID, Train> trains;
	std::map<SignalID, Signal> signals;
	Network network; ///< Follows from the tracks and signals, so it is not saved.
	RoadNetwork roads;
	std::map<RoadID, uint64_t> road_works;
	std::map<TrainID, RoadVehicle> road_vehicles; ///< Their numbers are different from those of the trains.
	std::map<TrainID, Aircraft> aircraft; ///< Their numbers are different from those of all others.
	std::map<TownID, Town> towns;
	std::map<HouseID, House> houses;
	std::map<CanalID, Canal> canals;
	std::map<TrainID, Ship> ships;
	/* These follow from the rest. */
	WaterMap water;
	std::unordered_map<uint32_t, float> canal_water; ///< Height of the water on each sample in a canal.
	std::multimap<RoadID, FacilityID> road_facilities;
	RoadTraffic traffic;
	std::vector<CrossingState> crossing_states;
	AreaIndex section_index;
	AreaIndex house_index;
	AreaIndex field_index;
	std::array<std::vector<HouseID>, rules::HOUSE_TICKS> house_turns; ///< Houses to visit in each step, in order.
	uint32_t field_revision = 1;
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
	void AddNews(NewsItem item);
	NewsLink LinkTo(TrainID vehicle) const;
	void LinkNews(const Carrier &carrier, FacilityID station);
	void DeleteNewsAbout(NewsLinkKind kind, uint32_t id);
	void TickNewsDay();
	bool HasCompany(CompanyID company) const { return company >= 1 && company <= this->companies.size() && !this->companies[company - 1u].gone; }
	void TickFinanceDay();
	void TickFinanceMonth();
	void TickQuarter();
	void TickYear();
	void TickRecession();
	void TickHeadquarters();
	void TickAcceptance();
	void CheckBankruptcy(CompanyID company);
	void OfferCompany(CompanyID company);
	void TransferCompany(CompanyID from, CompanyID to);
	void AddCompanyNews(NewsType type, CompanyID company, std::string place = {}, Money amount = 0, CompanyID other = 0);
public:
	std::string PlaceName(CargoSource source) const; ///< Of an industry or town.
	Vec2 PlaceOf(CargoSource source) const;
private:
	void AddSubsidyNews(NewsType type, const Subsidy &subsidy);
	bool OfferSubsidy(const Subsidy &subsidy);
	const std::pair<const TownID, Town> *RandomTown();
	bool FindPassengerSubsidy();
	bool FindTownSubsidy();
	bool FindSubsidyDestination(CargoType cargo, CargoSource from);
	bool FindIndustrySubsidy();
	bool ServesTown(const Facility &station, TownID town) const;
	void TickSubsidies();
	void DeleteSubsidiesWith(CargoSource place);
	Money WithSubsidy(Money income, CargoType cargo, CargoSource source, const Facility &station, CompanyID company);
	Train *OwnTrain(TrainID id, CompanyID company);
	Carrier *OwnCarrier(TrainID id, CompanyID company);
	std::vector<std::pair<TrainID, Carrier *>> Carriers();
	uint32_t Random();
	uint32_t RandomBelow(uint32_t limit) { return static_cast<uint32_t>(uint64_t{this->Random()} * limit >> 32); }
	uint32_t MoveCargo(CargoType cargo, uint32_t amount, const std::vector<FacilityID> &stations, CargoSource source);
	void TickRatings();
	bool CutTreeNear(Vec2 pos);
	void StartFields();
	void IndexFields();
	bool SuitsField(const Field &field) const;
	void PlantField(uint32_t farm);
	void LeaveFields(uint32_t farm);
	void TickFields();
	void TickIndustry(Industry &industry, uint32_t index);
	void TickIndustries();
	void ChangeBuildingLocks(const Building &building, int change);
	uint32_t AddBuilding(Building building);
	void RemoveBuilding(uint32_t index);
	uint32_t OpenIndustry(IndustryKind kind, Vec2 pos, double heading, CompanyID founder);
	void RemoveIndustry(uint32_t index);
	void AddIndustryNews(NewsType type, uint32_t index, CargoType cargo, int32_t value = 0);
	void ChangeIndustry(uint32_t index, bool monthly);
	void PlanIndustries();
	uint32_t PlaceIndustry(IndustryKind kind, uint32_t tries, CompanyID founder);
	void TryNewIndustry();
	void TickIndustryDay();
	void TickIndustryMonth();
	void TickMonth();
	enum class Movement : uint8_t { Going, Arrived, Waiting, NoWay };
	Movement MoveTrain(TrainID id, Train &train, const std::vector<FacilityID> &facilities, bool line_end);
	void TickTestTrain(TrainID id, Train &train);
	void AddRoad(RoadID id, const Road &road);
	/** @param samples From SamplesOfRoad(). */
	void AddRoad(RoadID id, const Road &road, const std::vector<uint32_t> &samples);
	void RemoveRoad(RoadID id);
	void AddHouse(HouseID id, const House &house);
	void RemoveHouse(HouseID id);
	void CountHouse(const House &house, int change);
	void Reshape(const std::vector<TerrainChange> &changes, const std::vector<TreeID> &trees);
	Edit PrepareRoad(const RoadPlan &plan, CompanyID owner, TownID town);
	void UpdateTownZones(Town &town) const;
	void UpdateGrowthRate(Town &town);
	void UpdateGrowth(Town &town);
	void ChangeRating(Town &town, CompanyID company, int change, int limit);
	void ChangeStationRatings(Vec2 pos, CompanyID company, int amount, int tiles);
	std::vector<FacilityID> StationsOf(const Town &town) const;
	void TickTowns();
	void TickHouse(HouseID id);
	void MakeTownCargo(TownID id, TownSupply &supply, CargoType cargo, uint32_t rate, Vec2 pos);
	Vec2 RandomPlace();
	void AddDisasterNews(NewsType type, std::string place, Vec2 pos);
	void DestroyGround(Vec2 low, Vec2 high);
	void DestroyTracks(Vec2 low, Vec2 high);
	bool DestroyTrack(SectionID &section, double from, double to);
	uint32_t PickVictim(IndustryKind kind);
	void SinkMine();
	void SendVisitor(VisitorKind kind);
	void StartDisaster();
	void TickDisasterDay();
	void ReleaseVisitors(uint32_t industry);
	bool ChooseLandingPlace(Visitor &ufo);
	void LandUfo(uint32_t id, Visitor &ufo);
	bool TickVisitor(uint32_t id, Visitor &v);
	void TickVisitors();
	void EndGame();
	bool IsPlotFree(PlotKey plot) const;
	void TransferEstate(CompanyID from, CompanyID to);
	void StartModels();
	CompanyID FindPreviewCompany(const VehicleModel &model) const;
	void AddModelNews(NewsType type, VehicleKind kind, CompanyID company);
	void AddTrainNews(NewsType type, TrainID id, const Carrier &train, int32_t value = 0);
	void TickModelsDay();
	void TickModelsMonth();
	Vehicle MakeVehicle(VehicleKind kind) const;
	void ChangeVehicles(Train &train, FacilityID depot, std::vector<Vehicle> vehicles);
	void WasteCargo(const Vehicle &vehicle);
	void CheckBreakdown(Carrier &train);
	bool TickBreakdown(Train &train);
	void ServiceTrain(Carrier &train);
	bool NeedsService(const Carrier &train) const;
	double ServicesMissed(const Carrier &train) const;
	void PlanService(TrainID id, Train &train, bool only_ahead = false);
	void EnterDepot(TrainID id, Train &train, FacilityID depot);
	void TickVehiclesDay();
	const ReplaceRule *FindRule(const Carrier &train, VehicleKind kind) const;
	VehicleKind ReplacementFor(const Carrier &train, const Vehicle &vehicle) const;
	void RenewTrain(TrainID id, Train &train);
	void TickCarrier(Carrier &carrier);
	bool StaysAtStation(Carrier &carrier);
	bool IsBroken(Carrier &carrier);
	CommandResult BuildTrain(FacilityID depot, const std::vector<VehicleKind> &kinds, CompanyID company);
	void RenewCarrier(TrainID id, Carrier &carrier);
	bool IsConditionTrue(const Carrier &train, const Order &order) const;
	bool ProcessOrders(Carrier &train);
	void FollowDepotOrder(TrainID id, Carrier &train);
	bool TickUnbunching(Carrier &train);
	uint32_t StepsToStay(const Carrier &train) const;
	void UpdateTimetable(Carrier &train, bool travelling);
	std::vector<Carrier *> SharersOf(Carrier &train);
	std::string CheckOrder(const Order &order, const Carrier &carrier) const;
	void PruneOrders(Carrier &train);
	void TakeOrders(Carrier &train, Carrier &from, bool share);
	void ReviewOrders(TrainID id, Carrier &train);
	TrainGroup *OwnGroup(uint32_t id, CompanyID company);
	std::vector<TrainID> VehiclesIn(FacilityID depot, bool standing) const;
	void EraseGroup(uint32_t id);
	void TickTrain(TrainID id, Train &train);
	void PassStation(TrainID id, Train &train, bool stopped);
	uint32_t ReservedCargo(const Carrier &train, CargoType cargo) const;
	void UpdatePlaces();
	/** Three quarters of a price, the price itself, or nine eighths of it, as in OpenTTD. */
	static Money AtLevel(Money price, PriceLevel level) { return level == PriceLevel::Medium ? price : price * (level == PriceLevel::Low ? 6 : 9) / 8; }
	uint32_t ScaleCargo(uint32_t amount, uint32_t percentage);
	void AddFacility(FacilityID id, const Facility &facility);
	void RemoveFacility(FacilityID id);
	void ForgetCompanyInTowns(CompanyID from, CompanyID to);
	void EnterTraffic(TrainID id, const RoadVehicle &v);
	void LeaveTraffic(TrainID id, const RoadVehicle &v);
	void TrimRoadVehicle(TrainID id, RoadVehicle &v);
	void TickCrossings();
	void WreckRoadVehicle(TrainID id, RoadVehicle &v, NewsType cause);
	bool ChaseVehicle(Visitor &ufo);
	void BurnAirship(Visitor &v);
	bool TickLostAirship(Visitor &v);
	void RemoveRoadVehicle(TrainID id);
	double RoomAhead(TrainID id, const RoadVehicle &v, double sight, TrainID &leader) const;
	bool GivesWay(TrainID id, const RoadVehicle &v) const;
	void TryOvertake(TrainID id, RoadVehicle &v, TrainID leader, double room, double top);
	void TickOvertaking(TrainID id, RoadVehicle &v);
	void PlanRoadVehicle(RoadVehicle &v, const std::vector<FacilityID> &targets);
	void PlanRoadService(RoadVehicle &v);
	void RenewRoadVehicle(TrainID id, RoadVehicle &v);
	bool TickDepotDoor(TrainID id, RoadVehicle &v, const std::vector<FacilityID> &targets);
	void TickRoadVehicle(TrainID id, RoadVehicle &v);
	void TickRoadVehicles();
	void AddCanal(CanalID id, const Canal &canal);
	void RemoveCanal(CanalID id);
	void FillCanalWater(const Canal &canal);
	void LockDock(const Facility &dock, int change);
	void RemoveShip(TrainID id);
	void PlanShip(Ship &s, const std::vector<FacilityID> &targets);
	void PlanShipService(Ship &s);
	void EnterShipDepot(TrainID id, Ship &s);
	void RenewShip(TrainID id, Ship &s);
	void TickShip(TrainID id, Ship &s);
	CommandResult SendShipToDepot(Ship &s);
	CommandResult SendRoadVehicleToDepot(RoadVehicle &v);
	/** Where an aircraft wants to go. */
	struct FlightGoal {
		FacilityID airport = INVALID_ID; ///< Nowhere if INVALID_ID.
		bool hangar = false;             ///< Or a stand.
	};
	FacilityID HangarFor(const Aircraft &a) const;
	bool CanLandAt(const Aircraft &a, const Facility &airport) const;
	FlightGoal WhereTo(TrainID id, Aircraft &a);
	Facility *AirportOf(const Aircraft &a);
	void HeadFor(Aircraft &a, FacilityID airport);
	bool MoveAircraft(Aircraft &a);
	bool IsBlocked(Aircraft &a, const AirportStep &step);
	bool TakeBlocks(Aircraft &a, const AirportStep &step);
	bool FindStand(Aircraft &a);
	bool TakeStand(Aircraft &a, size_t first, size_t last);
	void NextStep(TrainID id, Aircraft &a, FlightGoal goal);
	void DecideAtPlace(TrainID id, Aircraft &a, FlightGoal goal);
	void EnterHangar(TrainID id, Aircraft &a, FlightGoal goal);
	void PlanAircraftService(Aircraft &a);
	void RenewAircraft(TrainID id, Aircraft &a);
	bool MayCrash(const Aircraft &a);
	void CrashAircraft(TrainID id, Aircraft &a);
	bool TickWreck(Aircraft &a);
	void TickAircraft(TrainID id, Aircraft &a);
	void TickAllAircraft();
	void RemoveAircraft(TrainID id);
	CommandResult SendAircraftToHangar(Aircraft &a);
	std::string RoadInUse(const std::map<RoadID, Road> &gone, const std::map<RoadID, Road> &added) const;
	void FollowRoads(const std::map<RoadID, Road> &gone, const std::map<RoadID, Road> &added);
	void Arrive(Carrier &train, FacilityID platform);
	bool HandleCargo(Carrier &train);
	void PayDelivery(Carrier &train);
	void PutInDepot(Train &train, FacilityID depot);
	void TransferCargo(Carrier &train, Facility &station, CargoPacket part);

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
	CommandResult Run(const BuildRoad &command, CompanyID company);
	CommandResult Run(const DemolishRoad &command, CompanyID company);
	CommandResult Run(const DemolishHouse &command, CompanyID company);
	CommandResult Run(const DoTownAction &command, CompanyID company);
	CommandResult Run(const BuildTown &command, CompanyID company);
	CommandResult Run(const BuyRoadVehicle &command, CompanyID company);
	CommandResult Run(const TurnRoadVehicle &command, CompanyID company);
	CommandResult Run(const SetRoadDirection &command, CompanyID company);
	CommandResult Run(const BuyShip &command, CompanyID company);
	CommandResult Run(const ReplaceBridge &command, CompanyID company);
	CommandResult Run(const RefitShip &command, CompanyID company);
	CommandResult Run(const BuildCanal &command, CompanyID company);
	CommandResult Run(const DemolishCanal &command, CompanyID company);
	CommandResult Run(const SetTramTracks &command, CompanyID company);
	CommandResult Run(const RenameTown &command, CompanyID company);
	CommandResult Run(const PlaceHouse &command, CompanyID company);
	CommandResult Run(const PlaceHouses &command, CompanyID company);
	/** House that covers a place, or INVALID_ID. */
	HouseID HouseAt(Vec2 pos) const;
	CommandResult Run(const ExpandTown &command, CompanyID company);
	CommandResult Run(const DeleteTown &command, CompanyID company);
	CommandResult Run(const PlantTrees &command, CompanyID company);
	CommandResult Run(const SetCompanyServiceDays &command, CompanyID company);
	CommandResult Run(const CloseCompany &command, CompanyID company);
	CommandResult Run(const BuyAircraft &command, CompanyID company);
	CommandResult Run(const PassRedSignal &command, CompanyID company);
	CommandResult Run(const RunVehiclesIn &command, CompanyID company);
	CommandResult Run(const SellVehiclesIn &command, CompanyID company);
	CommandResult Run(const RenewVehiclesIn &command, CompanyID company);
	CommandResult Run(const SetManagerFace &command, CompanyID company);
	CommandResult Run(const SetPaint &command, CompanyID company);
	void GrowTrees();
	void RegrowTrees();
	void SpreadTrees();
	bool AddTree(Vec2 pos, uint8_t kind);
	void TickRoadWorks();
	void TouchBlock(uint32_t block);
	CommandResult Run(const UndoEdit &command, CompanyID company);
	CommandResult Run(const RedoEdit &command, CompanyID company);
	CommandResult Run(const BuildIndustry &command, CompanyID company);
	CommandResult Run(const ProspectIndustry &command, CompanyID company);
	CommandResult Run(const ChangeSetting &command, CompanyID company);
	CommandResult Run(const BorrowMoney &command, CompanyID company);
	CommandResult Run(const RepayMoney &command, CompanyID company);
	CommandResult Run(const GiveMoney &command, CompanyID company);
	CommandResult Run(const RenameCompany &command, CompanyID company);
	CommandResult Run(const RenamePresident &command, CompanyID company);
	CommandResult Run(const SetCompanyColour &command, CompanyID company);
	CommandResult Run(const BuildHeadquarters &command, CompanyID company);
	CommandResult Run(const BuyCompany &command, CompanyID company);
	CommandResult Run(const AcceptPreview &command, CompanyID company);
	CommandResult Run(const HideModel &command, CompanyID company);
	CommandResult Run(const RenameModel &command, CompanyID company);
	CommandResult Run(const BuyVehicles &command, CompanyID company);
	CommandResult Run(const SellVehicle &command, CompanyID company);
	CommandResult Run(const MoveVehicle &command, CompanyID company);
	CommandResult Run(const RenameTrain &command, CompanyID company);
	CommandResult Run(const SetServiceDays &command, CompanyID company);
	CommandResult Run(const ReplaceModel &command, CompanyID company);
	CommandResult Run(const SetRenewal &command, CompanyID company);
	CommandResult Run(const InsertOrder &command, CompanyID company);
	CommandResult Run(const DeleteOrder &command, CompanyID company);
	CommandResult Run(const MoveOrder &command, CompanyID company);
	CommandResult Run(const ChangeOrder &command, CompanyID company);
	CommandResult Run(const CopyOrders &command, CompanyID company);
	CommandResult Run(const CloneTrain &command, CompanyID company);
	CommandResult Run(const SetTimetable &command, CompanyID company);
	CommandResult Run(const StartTimetable &command, CompanyID company);
	CommandResult Run(const MeasureTimetable &command, CompanyID company);
	CommandResult Run(const ForgetLateness &command, CompanyID company);
	CommandResult Run(const CreateGroup &command, CompanyID company);
	CommandResult Run(const ChangeGroup &command, CompanyID company);
	CommandResult Run(const DeleteGroup &command, CompanyID company);
	CommandResult Run(const AddToGroup &command, CompanyID company);
	CommandResult Run(const RenameFacility &command, CompanyID company);
	CommandResult Run(const BuyLand &command, CompanyID company);
	CommandResult Run(const SellLand &command, CompanyID company);
	CommandResult Run(const PlaceSign &command, CompanyID company);
	CommandResult Run(const ChangeSign &command, CompanyID company);
	CommandResult Run(const MoveSign &command, CompanyID company);
};

} // namespace rf

#endif /* RIVERFOLD_SIM_WORLD_H */
