/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file settings.h Rules of a game that players can choose, with the defaults of OpenTTD. */

#ifndef RIVERFOLD_SIM_SETTINGS_H
#define RIVERFOLD_SIM_SETTINGS_H

#include "calendar.h"

#include <cstdint>

namespace rf {

/** How industries change, like EconomyType in OpenTTD. */
enum class EconomyKind : uint8_t {
	Original, ///< Production halves or doubles.
	Smooth,   ///< Many small changes.
	Frozen,   ///< Production stays the same, and industries that make cargo from nothing never close.
	End
};

/** Can companies build industries that make cargo from nothing? */
enum class RawIndustryFunding : uint8_t { No, Fund, Prospect, End };

/** How often trains break down, like VehicleBreakdowns in OpenTTD. */
enum class BreakdownLevel : uint8_t { None, Reduced, Normal, End };

/** Level of a group of prices. OpenTTD: low, medium and high. */
enum class PriceLevel : uint8_t { Low, Medium, High, End };

/** How houses make passengers and mail, like TownCargoGenMode in OpenTTD. */
enum class TownCargoGeneration : uint8_t {
	Quadratic, ///< The original way: twice the people in a house make four times the cargo.
	Even,      ///< In proportion to the people.
	End
};

/** How much a council puts up with, like TownCouncilAttitude in OpenTTD. */
enum class CouncilMood : uint8_t { Lenient, Tolerant, Hostile, Permissive, End };

/** Can companies found towns? */
enum class TownFounding : uint8_t { No, Yes, AnyLayout, End };

/** Can companies place houses? */
enum class HousePlacing : uint8_t { No, UnderConstruction, Finished, End };

/** Everything here is saved with the game. Numbers can be changed with the command ChangeSetting. */
struct GameSettings {
	int32_t start_year = calendar::START_YEAR;
	EconomyKind economy = EconomyKind::Smooth;
	RawIndustryFunding raw_industries = RawIndustryFunding::No;
	bool new_industries = true; ///< Do industries open by themselves?
	bool recessions = false;
	bool inflation = false;
	bool bankruptcy = true;     ///< Of companies with players. The last one of them always stays.
	bool give_money = true;
	bool subsidies = true;
	uint8_t subsidy_multiplier = 2; ///< 0: one and a half times the income, 1: double, 2: triple, 3: quadruple.
	uint8_t subsidy_years = 1;
	uint8_t interest = 2;       ///< Per cent a year.
	int64_t max_loan = 9000000;
	BreakdownLevel breakdowns = BreakdownLevel::Reduced;
	bool never_expire = false;  ///< Can old models be bought for ever?
	bool disasters = false;
	int32_t end_year = 2051;    ///< The best company of all is named when this year begins, and the game goes on. 0: never.
	bool costly_networks = false; ///< Tracks, roads and stations cost more to keep the more a company has.
	bool infinite_money = false;
	uint8_t town_growth = 2;      ///< 0: towns only grow when somebody pays, 1: slow, 2: normal, 3: fast, 4: very fast.
	CouncilMood councils = CouncilMood::Lenient;
	bool town_streets = true;     ///< Do towns build streets of their own?
	bool town_crossings = true;   ///< May they cross tracks at the same height?
	bool stops_on_town_roads = true; ///< Can companies build stops along the streets of towns?
	bool stops_on_competitor_roads = true;
	bool cross_competitors = true; ///< May companies build level crossings with each other's tracks and roads?
	TownFounding found_towns = TownFounding::No; ///< By companies. In Creative mode it is always possible.
	HousePlacing place_houses = HousePlacing::No; ///< The same for single houses.
	bool bribes = true;
	bool exclusive_rights = true;
	bool pay_for_buildings = true;
	bool pay_for_road_works = true;
	bool trees_spread = true;     ///< Do planted woods grow, and do felled trees come back?
	bool drive_left = false;      ///< It can only change while there are no buses or trucks.
	PriceLevel construction_costs = PriceLevel::Medium; ///< Of everything that is built, bought and demolished.
	PriceLevel running_costs = PriceLevel::Medium;      ///< Of vehicles and networks.
	uint16_t town_cargo = 100;      ///< Per cent of what towns normally make.
	TownCargoGeneration town_cargo_mode = TownCargoGeneration::Even;
	uint16_t industry_cargo = 100;  ///< The same for industries.
	uint8_t cargo_aging = 100;      ///< Per cent of the normal loss of income for each day in transit.
	uint8_t feeder_share = 75;      ///< Per cent of the income of a leg that a vehicle gets when it transfers cargo.
	uint16_t max_trains = 500;      ///< Of each company.
	uint16_t max_road_vehicles = 500;
	uint16_t max_ships = 300;
	uint16_t max_aircraft = 200;
	uint8_t plane_speed = 4;        ///< Aircraft move this many times slower than their speed. Otherwise they are too fast for the map.
	uint8_t plane_crashes = 2;      ///< 0: only fast aircraft on short runways crash, 1: fewer, 2: normal.
	bool noise_levels = false;      ///< Do councils look at the noise of airports? Otherwise each town only allows two.
	bool airports_expire = true;    ///< Can old kinds of airports no longer be built?
	bool helipad_service = true;    ///< Do helicopters get a service at each helipad?
	bool aircraft_range = false;    ///< Can aircraft only fly a certain distance?
	bool service_without_breakdowns = false; ///< Do vehicles visit depots for a service when nothing ever breaks down?
	bool improved_loading = true;   ///< Do vehicles that came first get the cargo first?
	uint8_t station_spread = 12;    ///< Tiles of 16 metres.
	uint8_t freight_weight = 1;     ///< Freight in trains weighs this many times as much, for heavier trains.
	uint16_t longest_bridge = 64;   ///< Tiles of 16 metres.
	uint16_t longest_tunnel = 64;
	uint8_t highest_bridge = 12;    ///< Levels of 8 metres.
	uint8_t train_slopes = 3;       ///< How much a hill slows trains down. 3 is as steep as it looks.
	uint8_t road_slopes = 7;        ///< The same for buses and trucks, where 7 is as steep as it looks.
	uint8_t longer_life = 0;        ///< Years that vehicles last longer.
	bool several_industries = false; ///< Can a town have more than one industry of a kind?
	bool only_raw_industries = false; ///< Do only industries that make cargo from nothing open by themselves?
};

/** Settings that can be changed during the game. */
enum class SettingID : uint8_t {
	Economy, RawIndustries, NewIndustries, Recessions, Inflation, Bankruptcy, GiveMoney, Subsidies, SubsidyMultiplier, SubsidyYears, Interest, MaxLoan,
	Breakdowns, NeverExpire, Disasters, EndYear, CostlyNetworks, InfiniteMoney,
	TownGrowth, Councils, TownStreets, TownCrossings, CrossCompetitors, FoundTowns, PlaceHouses, Bribes, ExclusiveRights, PayForBuildings, PayForRoadWorks, DriveLeft,
	ConstructionCosts, RunningCosts, TownCargo, IndustryCargo, CargoAging, FeederShare, MaxTrains, MaxRoadVehicles, ServiceWithoutBreakdowns, ImprovedLoading, StationSpread, FreightWeight,
	SeveralIndustries, OnlyRawIndustries, TreesSpread, TownCargoMode, MaxShips, StopsOnTownRoads, StopsOnCompetitorRoads,
	LongestBridge, HighestBridge, LongestTunnel, TrainSlopes, RoadSlopes, LongerLife,
	MaxAircraft, PlaneSpeed, PlaneCrashes, NoiseLevels, AirportsExpire, HelipadService, AircraftRange,
	StartYear, ///< Only before the first step of a game.
	End
};

/** Set a value. @return False if it is out of range. */
bool ChangeSettingValue(GameSettings &settings, SettingID id, int64_t value);
int64_t GetSettingValue(const GameSettings &settings, SettingID id);

} // namespace rf

#endif /* RIVERFOLD_SIM_SETTINGS_H */
