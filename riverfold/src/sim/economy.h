/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file economy.h Companies, stations, cargo and money. */

#ifndef RIVERFOLD_SIM_ECONOMY_H
#define RIVERFOLD_SIM_ECONOMY_H

#include "planner.h"

#include <optional>
#include <array>

namespace rf {

using FacilityID = uint32_t;
using TrainID = uint32_t;

constexpr size_t MAX_COMPANIES = 8;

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
	constexpr Money STATION_PRICE = 45000;
	constexpr Money DEPOT_PRICE = 30000;
	constexpr uint32_t MAX_WAGONS = 4;
	constexpr size_t MAX_ORDERS = 20;
	constexpr uint32_t STATION_CAPACITY = 600; ///< Tonnes on the platform.
	constexpr uint32_t FARM_CAPACITY = 500;    ///< Tonnes in the barns.
	constexpr uint32_t INDUSTRY_TICKS = 100;   ///< Steps between two harvests or two loads of the millstones.
	constexpr uint32_t FARM_HARVEST = 8;       ///< Tonnes in each of those periods.
	constexpr uint32_t FARM_START = 200;       ///< Tonnes in the barns of a new map.
	constexpr uint32_t CART_LOAD = 30;         ///< Tonnes that carts bring to a station in each of those periods.
	constexpr uint32_t MILL_SPEED = 8;         ///< Tonnes in each of those periods, or a tenth of the stock if that is more.
	constexpr uint32_t MILL_CAPACITY = 600;
	constexpr uint32_t LOAD_TICKS = 4;         ///< Steps to load or unload LOAD_AMOUNT.
	constexpr uint32_t LOAD_AMOUNT = 2;
	constexpr Money TRACK_UPKEEP = 1;          ///< For each 2 metres and month.
	constexpr Money FACILITY_UPKEEP = 300;
	constexpr Money TRAIN_UPKEEP = 900;        ///< For each month in which it runs.
	constexpr Money FACILITY_DEMOLITION = 4000;
}

enum class GameMode : uint8_t {
	Company,  ///< Trains come from a depot, and money can run out.
	Creative, ///< Building is possible without money, and there is a free test train.
};

enum class LedgerKind : uint8_t { Construction, Vehicles, RunningCosts, Maintenance, CargoIncome, End };

/** One payment for cargo. */
struct Delivery {
	uint64_t tick = 0;
	FacilityID origin = INVALID_ID;
	FacilityID destination = INVALID_ID;
	uint32_t tonnes = 0;
	uint32_t metres = 0; ///< In a straight line.
	uint32_t periods = 0; ///< Time in transit, of scale::CARGO_AGING_TICKS each.
	Money income = 0;
};

/** A competitor. Several players can run one company together. */
struct Company {
	std::string name;
	Money money = 0;
	std::array<Money, static_cast<size_t>(LedgerKind::End)> totals{}; ///< Since the start. Costs are negative.
	std::vector<Delivery> deliveries; ///< The latest, oldest first.
	uint32_t delivered = 0;           ///< Tonnes, since the start.
	uint32_t trains_bought = 0;       ///< To number the trains.

	Money Total(LedgerKind kind) const { return this->totals[static_cast<size_t>(kind)]; }
};

enum class FacilityKind : uint8_t { Station, Depot };

/** A platform or shed along a stretch of track. */
struct Facility {
	FacilityKind kind = FacilityKind::Station;
	CompanyID owner = FIRST_COMPANY;
	SectionID section = INVALID_ID;
	double from = 0; ///< Distance along the section.
	double to = 0;
	int8_t side = 1; ///< Side of the platform: 1 is right, -1 is left.
	std::string name;
	Vec2 pos;              ///< Middle of the platform.
	double heading = 0;    ///< Direction of the platform.
	double height = 0;     ///< Of the rails.
	uint32_t waiting = 0;  ///< Tonnes of grain.
	uint32_t arrivals = 0; ///< Trains that stopped here.

	/** Is a point on the ground that the platform or shed takes, with some space around it? */
	bool Blocks(Vec2 p, double space) const;
};

/** What a player asks for. */
struct FacilityDraft {
	FacilityKind kind = FacilityKind::Station;
	SectionID section = INVALID_ID;
	double middle = 0; ///< Distance along the section.
	int8_t side = 1;

	bool operator==(const FacilityDraft &) const = default;
};

struct FacilityPlan {
	std::string error; ///< Empty when it can be built.
	std::string fix;
	Facility facility;
	std::vector<uint32_t> trees; ///< Trees that must be cleared.
	std::optional<LevelPlan> level; ///< How to flatten the track, if it is needed.
	Money total = 0;
	std::string serves; ///< In words, what the station is good for.
};

enum class IndustryKind : uint8_t { Farm, Mill };

/** A business with its own stock. */
struct Industry {
	IndustryKind kind = IndustryKind::Farm;
	uint32_t building = 0; ///< In World::Buildings().
	uint32_t stock = 0;    ///< Tonnes of grain.
	uint32_t total = 0;    ///< Tonnes harvested by a farm, or ground by a mill.
	bool working = false;
};

enum class NewsType : uint8_t { FirstTrain, FirstDelivery, MillStarts, MillStops, FarmFull, NoRoute, InDebt, End };

struct NewsItem {
	uint64_t tick = 0;
	NewsType type = NewsType::FirstTrain;
	CompanyID company = 0; ///< 0 when it is not about a company.
	std::string place;     ///< Name of the station or business.
	Money amount = 0;
};

/** Headline of a news item. */
std::string NewsText(const World &world, const NewsItem &item);

/** Check a station or depot, and work out its price. */
FacilityPlan PlanFacility(const World &world, const FacilityDraft &draft, CompanyID company = FIRST_COMPANY);

/** Name of a farm or mill in a sentence. */
std::string IndustryName(const World &world, const Industry &industry);

/** Does the station handle cargo of the industry? */
bool Serves(const World &world, const Facility &station, const Industry &industry);

/** Income of a delivery, with the distances and prices of Riverfold. */
Money DeliveryIncome(uint32_t tonnes, double metres, uint32_t periods);

/** Price of a train. */
Money TrainPrice(uint32_t wagons);

} // namespace rf

#endif /* RIVERFOLD_SIM_ECONOMY_H */
