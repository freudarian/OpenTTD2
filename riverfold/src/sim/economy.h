/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file economy.h Companies, stations, cargo and money. */

#ifndef RIVERFOLD_SIM_ECONOMY_H
#define RIVERFOLD_SIM_ECONOMY_H

#include "airport.h"
#include "cargo.h"
#include "finance.h"
#include "industry.h"
#include "news.h"
#include "planner.h"
#include "vehicle_models.h"

#include <algorithm>
#include <optional>
#include <array>

namespace rf {

using FacilityID = uint32_t;
using TrainID = uint32_t;
using CanalID = uint32_t;

constexpr size_t MAX_COMPANIES = 15;

/** How metres, steps and pounds relate to the tiles, ticks and pounds of OpenTTD. */
namespace scale {
	constexpr double METRES_PER_TILE = 16;   ///< For the straight-line distance in the income.
	constexpr uint32_t CARGO_AGING_TICKS = 100; ///< A twelfth of a month, as the 185 ticks of OpenTTD are.
	constexpr Money PRICE_LEVEL = 12;        ///< Building costs here are about this many times those of OpenTTD, so income is too.
	constexpr uint32_t MONTH = 1200;         ///< Steps between two payments of the upkeep. One minute.
}

namespace rules {
	constexpr double FACILITY_LENGTH = 72;
	constexpr double FACILITY_GRADE = 0.011;  ///< Up to here the track stays as it is.
	constexpr double FACILITY_RADIUS = 250;
	constexpr double CATCHMENT = 200;          ///< From the middle of the platform to the building.
	constexpr double DOCK_CATCHMENT = 250;     ///< Five tiles in OpenTTD.
	constexpr Money STATION_PRICE = 45000;
	constexpr Money DEPOT_PRICE = 30000;
	constexpr double WAYPOINT_LENGTH = 12;
	constexpr Money WAYPOINT_PRICE = DEPOT_PRICE; ///< As in OpenTTD.
	constexpr uint32_t MAX_WAGONS = 4;
	constexpr size_t MAX_ORDERS = 254;
	constexpr uint32_t STORE_CAPACITY = 500;   ///< Of an industry, for each cargo that it makes.
	constexpr uint32_t INDUSTRY_TICKS = 138;   ///< Steps between two harvests or two loads of the millstones: the 256 ticks of OpenTTD.
	constexpr uint32_t STORE_START = 200;      ///< In the stores of a new map.
	constexpr uint32_t CART_LOAD = 41;         ///< What carts take from an industry in each of those periods, or twice what it makes if that is more.
	constexpr uint32_t MILL_SPEED = 11;        ///< Tonnes in each of those periods, or a tenth of the stock if that is more.
	constexpr uint32_t MILL_CAPACITY = 600;
	constexpr uint32_t LOAD_TICKS = 4;         ///< Steps to load or unload LOAD_AMOUNT.
	constexpr uint32_t LOAD_AMOUNT = 2;
	constexpr uint32_t YEAR = 12 * scale::MONTH;
	constexpr Money TRACK_UPKEEP = 1;          ///< For each 2 metres and month.
	constexpr Money FACILITY_UPKEEP = 300;
	constexpr Money ROAD_FACILITY_UPKEEP = 60; ///< Of a stop or road depot.
	constexpr Money TRAIN_UPKEEP = 900;        ///< Of a Kestrel, for each month in which it runs.
	constexpr Money FACILITY_DEMOLITION = 4000;
}

enum class GameMode : uint8_t {
	Company,  ///< Trains come from a depot, and money can run out.
	Creative, ///< Building is possible without money, and there is a free test train.
};

/** Saved games hold these numbers, so add new kinds at the end. */
enum class LedgerKind : uint8_t {
	Construction, Vehicles, RunningCosts, Maintenance, CargoIncome,
	LoanInterest,
	Property, ///< Industries and the headquarters.
	Other,    ///< Gifts, bribes and the like.
	End
};

/** One payment for cargo. */
struct Delivery {
	uint64_t tick = 0;
	FacilityID origin = INVALID_ID;
	FacilityID destination = INVALID_ID;
	CargoType cargo = CargoType::Grain;
	uint32_t amount = 0;
	uint32_t metres = 0; ///< In a straight line.
	uint32_t periods = 0; ///< Time in transit, of scale::CARGO_AGING_TICKS each.
	Money income = 0;
};

/** Kinds of vehicles that can have colours of their own, like LiveryScheme in OpenTTD. Saved games hold these numbers, so add new kinds at the end. */
enum class PaintScheme : uint8_t { Steam, Diesel, Electric, SteamCarriage, DieselCarriage, ElectricCarriage, FreightWagon, Bus, Truck, PassengerShip, FreightShip, Helicopter, SmallPlane, LargePlane, End };

/** Two colours of a vehicle. */
struct Paint {
	static constexpr uint8_t FOLLOW = 0xFF; ///< The same as for the whole company.

	uint8_t colour = FOLLOW;
	uint8_t second = FOLLOW;
};

/** Face of a manager, as numbers to draw it from. */
struct ManagerFace {
	static constexpr uint8_t STYLES = 4;

	uint8_t style = 0;
	uint32_t bits = 0; ///< Hair, eyes, clothes and so on.
};

/** A competitor. Several players can run one company together. */
struct Company {
	std::string name;
	Money money = 0;
	std::array<Money, static_cast<size_t>(LedgerKind::End)> totals{}; ///< Since the start. Costs are negative.
	std::vector<Delivery> deliveries; ///< The latest, oldest first.
	CargoAmounts delivered;           ///< Since the start.
	uint32_t trains_bought = 0;       ///< To number the trains.
	uint32_t road_vehicles_bought = 0; ///< To number the buses and trucks.
	uint32_t ships_bought = 0;
	uint32_t aircraft_bought = 0;     ///< To number the aircraft.

	std::string president = {};
	uint8_t colour = 0;               ///< One of 16.
	uint8_t second_colour = 0;
	bool computer = false;            ///< Nobody plays it.
	bool gone = false;                ///< Bankrupt or sold. The next new company takes this place in the list.
	uint64_t founded = 0;             ///< Step.
	Money loan = 0;
	Quarter quarter = {};             ///< The current one.
	std::vector<Quarter> quarters = {}; ///< Earlier ones, latest first.
	std::array<std::array<Money, static_cast<size_t>(LedgerKind::End)>, rules::FINANCE_YEARS> years{}; ///< This year first.
	uint32_t months_in_trouble = 0;   ///< With more debt than anyone lends.
	Money sale_value = 0;             ///< For which it is offered, or 0.
	CompanyMask asked = 0;               ///< Bit 0 for company 1, and so on: who had or has the offer.
	CompanyID offered_to = 0;         ///< Who can buy it now.
	uint64_t offer_until = 0;         ///< Step.
	uint32_t headquarters = INVALID_ID; ///< In World::Buildings().
	uint8_t headquarters_level = 0;   ///< 0 to 4.
	RenewSettings renew = {};
	std::vector<ReplaceRule> replacements = {}; ///< At most one for each model.
	uint32_t preview_pause = 0;       ///< Quarters without offers of new models.
	uint32_t train_service_days = 150; ///< For vehicles without a choice of their own. 0: never by themselves.
	uint32_t road_service_days = 150;
	uint32_t ship_service_days = 360;
	uint8_t train_service_percent = 0; ///< Or a service after losing this much of the reliability, instead of after a time. 0: after a time.
	uint8_t road_service_percent = 0;
	uint8_t ship_service_percent = 0;
	uint32_t aircraft_service_days = 150;
	uint8_t aircraft_service_percent = 0;

	uint32_t &ServiceDays(VehicleClass type) { return type == VehicleClass::Aircraft ? this->aircraft_service_days : type == VehicleClass::Ship ? this->ship_service_days : type == VehicleClass::Road ? this->road_service_days : this->train_service_days; }
	uint32_t ServiceDays(VehicleClass type) const { return const_cast<Company *>(this)->ServiceDays(type); }
	uint8_t &ServicePercent(VehicleClass type) { return type == VehicleClass::Aircraft ? this->aircraft_service_percent : type == VehicleClass::Ship ? this->ship_service_percent : type == VehicleClass::Road ? this->road_service_percent : this->train_service_percent; }
	uint8_t ServicePercent(VehicleClass type) const { return const_cast<Company *>(this)->ServicePercent(type); }

	ManagerFace face = {};
	std::array<Paint, static_cast<size_t>(PaintScheme::End)> paint{};

	Money Total(LedgerKind kind) const { return this->totals[static_cast<size_t>(kind)]; }
};

/** Place on the water. */
struct WaterPlace {
	Vec2 pos;
	double level = 0;             ///< Height of the water.
	CanalID canal = INVALID_ID;   ///< Canal that it is in, or INVALID_ID for natural water.
	double at = 0;                ///< Distance from the start of the canal.

	bool operator==(const WaterPlace &) const = default;
};

/** Saved games hold these numbers, so add new kinds at the end. */
enum class FacilityKind : uint8_t {
	Station, Depot, BusStop, TruckStop, RoadDepot,
	Waypoint, ///< A place on a track that trains can be sent past.
	Dock, ShipDepot,
	Buoy, ///< Nobody owns it, and ships of all companies can go by it.
	Airport,  ///< Stands on the ground by itself.
	End
};

/** A platform or shed along a stretch of track. */
struct Facility {
	FacilityKind kind = FacilityKind::Station;
	CompanyID owner = FIRST_COMPANY;
	SectionID section = INVALID_ID; ///< For trains.
	uint32_t road = INVALID_ID;     ///< For buses and trucks.
	WaterPlace berth{};             ///< For ships: where they stop.
	double from = 0; ///< Distance along the section or road.
	double to = 0;
	int8_t side = 1; ///< Side of the platform: 1 is right, -1 is left.
	std::string name;
	Vec2 pos;              ///< Middle of the platform.
	double heading = 0;    ///< Direction of the platform.
	double height = 0;     ///< Of the rails.
	uint32_t arrivals = 0; ///< Trains that stopped here.
	bool by_ship = false;  ///< A ship loaded here last, and not another vehicle.
	uint32_t town = INVALID_ID; ///< The closest one when it was built. Its council decides here.
	std::array<StationCargo, CARGO_TYPES> cargo;
	FacilityID main = INVALID_ID; ///< For one more platform of a station: the first platform, which has the name, the cargo and the orders.
	std::vector<Vec2> places = {}; ///< Middles of all platforms, at the first platform of a station with several. World keeps this up to date.
	std::vector<double> shares = {}; ///< How far each of these places reaches, as a part of Catchment().
	AirportKind airport = AirportKind::Country; ///< When it is an airport.
	uint64_t blocks = 0;             ///< Parts of the airport that aircraft use now. See the namespace block.
	uint8_t parts = 0;               ///< A bit for each kind among the platforms of a station with several.

	/**
	 * Is any platform of this station this close to a place?
	 * @param reach Catchment(), HouseCatchment() or so. The stops of a railway station reach less far.
	 * @param space Added for every platform.
	 */
	bool IsWithin(Vec2 p, double reach, double space = 0) const;
	/** Does this station have a platform or stop of a kind? */
	bool Has(FacilityKind part) const { return this->kind == part || (this->parts >> static_cast<uint8_t>(part) & 1) != 0; }

	StationCargo &Cargo(CargoType type) { return this->cargo[static_cast<size_t>(type)]; }
	const StationCargo &Cargo(CargoType type) const { return this->cargo[static_cast<size_t>(type)]; }
	uint32_t Waiting() const;

	/** Is this a station or stop, and not just one more platform of it? */
	bool IsStation() const { return this->main == INVALID_ID && this->TakesCargo(); }
	/** The same for a place that vehicles only pass. */
	bool IsWaypoint() const { return this->main == INVALID_ID && this->kind == FacilityKind::Waypoint; }
	/** Can vehicles load and unload here? Also for the other platforms of a station. */
	bool TakesCargo() const { return this->kind == FacilityKind::Station || this->kind == FacilityKind::BusStop || this->kind == FacilityKind::TruckStop || this->kind == FacilityKind::Dock || this->IsAirport(); }
	bool IsAirport() const { return this->kind == FacilityKind::Airport; }
	const AirportSpec &AsAirport() const { return GetAirportSpec(this->airport); }
	/** Can aircraft be bought and serviced here? */
	bool HasHangar() const { return this->IsAirport() && this->AsAirport().hangars > 0; }
	bool IsDepot() const { return this->kind == FacilityKind::Depot || this->kind == FacilityKind::RoadDepot || this->kind == FacilityKind::ShipDepot; }
	bool IsOnRoad() const { return this->kind == FacilityKind::BusStop || this->kind == FacilityKind::TruckStop || this->kind == FacilityKind::RoadDepot; }
	/** Is this for ships? */
	bool IsOnWater() const { return this->kind == FacilityKind::Dock || this->kind == FacilityKind::ShipDepot || this->kind == FacilityKind::Buoy; }
	/** How far it reaches: four tiles for a railway station, three for a stop and five for a dock, as in OpenTTD. For an airport it depends on the kind, and its own size comes on top. */
	double OwnCatchment() const
	{
		if (this->IsAirport()) return rules::CATCHMENT * this->AsAirport().reach / 4 + 1.4 * std::max(this->AsAirport().HalfSize().x, this->AsAirport().HalfSize().z);
		return this->kind == FacilityKind::Dock ? rules::DOCK_CATCHMENT : this->IsOnRoad() ? rules::CATCHMENT * 3 / 4 : rules::CATCHMENT;
	}
	double Catchment() const { return this->Has(FacilityKind::Dock) ? rules::DOCK_CATCHMENT : this->Has(FacilityKind::Station) ? rules::CATCHMENT : this->OwnCatchment(); }
	double HouseCatchment() const { return this->Catchment() / 2; }
	/** Passengers never wait at a truck stop, and other cargo never at a bus stop. A station with both, or with trains, ships or aircraft, takes everything. */
	bool Handles(CargoType type) const { return this->Has(FacilityKind::Dock) || this->Has(FacilityKind::Airport) || this->Has(FacilityKind::Station) || this->Has(type == CargoType::Passengers ? FacilityKind::BusStop : FacilityKind::TruckStop); }
	/** Can a bus or truck with this cargo use this stop itself? */
	bool Fits(CargoType type) const { return this->kind == (type == CargoType::Passengers ? FacilityKind::BusStop : FacilityKind::TruckStop); }

	/** Is a point on the ground that the platform or shed takes, with some space around it? */
	bool Blocks(Vec2 p, double space) const;
	/** Is a height too close to it for a bridge or tunnel? No bridge can cross an airport. */
	bool IsAtLevel(double height, double clearance) const { return height > this->height - clearance && (this->IsAirport() || height < this->height + clearance); }
};

/** What a player asks for. */
struct FacilityDraft {
	FacilityKind kind = FacilityKind::Station;
	SectionID section = INVALID_ID;
	double middle = 0; ///< Distance along the section or road.
	int8_t side = 1;
	uint32_t road = INVALID_ID;   ///< For stops and road depots.
	FacilityID join = INVALID_ID; ///< Station to join. INVALID_ID: one that touches the new platform, if there is any.
	bool alone = false;           ///< Never join.
	Vec2 pos{};                   ///< For docks, ship depots and buoys: close to where it should be. For airports: their middle.
	AirportKind airport = AirportKind::Country;
	double heading = 0;           ///< Of an airport.

	bool operator==(const FacilityDraft &) const = default;
};

struct FacilityPlan {
	std::string error; ///< Empty when it can be built.
	std::string fix;
	Facility facility;
	std::vector<uint32_t> trees; ///< Trees that must be cleared.
	std::optional<LevelPlan> level; ///< How to flatten the track, if it is needed.
	std::vector<TerrainChange> terrain; ///< Ground to level for a road depot.
	Money total = 0;
	std::string serves; ///< In words, what the station is good for.
};

/** Let a new platform or stop join a station, like FindJoiningStation() in OpenTTD. */
void JoinStation(const World &world, const FacilityDraft &draft, FacilityPlan &plan);

/** Check a station or depot, and work out its price. */
FacilityPlan PlanFacility(const World &world, const FacilityDraft &draft, CompanyID company = FIRST_COMPANY);

/** Name for a new station or depot, that nobody has yet. */
std::string FacilityName(const World &world, const Facility &f);

/** Name of a farm or mill in a sentence. */
std::string IndustryName(const World &world, const Industry &industry);

/** Is the industry close enough to the station? */
bool Serves(const World &world, const Facility &station, const Industry &industry);

/** Income of a delivery, with the distances and prices of Riverfold. */
Money DeliveryIncome(CargoType cargo, uint32_t amount, double metres, uint32_t periods, Climate climate = Climate::Temperate);

/** Price of a train. */
Money TrainPrice(uint32_t wagons);

} // namespace rf

#endif /* RIVERFOLD_SIM_ECONOMY_H */
