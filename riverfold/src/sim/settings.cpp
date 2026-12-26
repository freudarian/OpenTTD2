/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file settings.cpp Reading and changing the rules of a game. */

#include "settings.h"

#include <type_traits>

namespace rf {

/** Call a function with the setting, and the lowest and highest value. */
template <typename Tsettings, typename Tfunc>
static bool WithSetting(Tsettings &s, SettingID id, Tfunc func)
{
	switch (id) {
		case SettingID::Economy: return func(s.economy, 0, 2);
		case SettingID::RawIndustries: return func(s.raw_industries, 0, 2);
		case SettingID::NewIndustries: return func(s.new_industries, 0, 1);
		case SettingID::Recessions: return func(s.recessions, 0, 1);
		case SettingID::Inflation: return func(s.inflation, 0, 1);
		case SettingID::Bankruptcy: return func(s.bankruptcy, 0, 1);
		case SettingID::GiveMoney: return func(s.give_money, 0, 1);
		case SettingID::Subsidies: return func(s.subsidies, 0, 1);
		case SettingID::SubsidyMultiplier: return func(s.subsidy_multiplier, 0, 3);
		case SettingID::SubsidyYears: return func(s.subsidy_years, 1, 50);
		case SettingID::Interest: return func(s.interest, 2, 4);
		case SettingID::MaxLoan: return func(s.max_loan, 3000000, 60000000);
		case SettingID::Breakdowns: return func(s.breakdowns, 0, 2);
		case SettingID::NeverExpire: return func(s.never_expire, 0, 1);
		case SettingID::Disasters: return func(s.disasters, 0, 1);
		case SettingID::EndYear: return func(s.end_year, 0, 1000000);
		case SettingID::CostlyNetworks: return func(s.costly_networks, 0, 1);
		case SettingID::InfiniteMoney: return func(s.infinite_money, 0, 1);
		case SettingID::TownGrowth: return func(s.town_growth, 0, 4);
		case SettingID::Councils: return func(s.councils, 0, 3);
		case SettingID::TownStreets: return func(s.town_streets, 0, 1);
		case SettingID::TownCrossings: return func(s.town_crossings, 0, 1);
		case SettingID::CrossCompetitors: return func(s.cross_competitors, 0, 1);
		case SettingID::FoundTowns: return func(s.found_towns, 0, 2);
		case SettingID::PlaceHouses: return func(s.place_houses, 0, 2);
		case SettingID::Bribes: return func(s.bribes, 0, 1);
		case SettingID::ExclusiveRights: return func(s.exclusive_rights, 0, 1);
		case SettingID::PayForBuildings: return func(s.pay_for_buildings, 0, 1);
		case SettingID::PayForRoadWorks: return func(s.pay_for_road_works, 0, 1);
		case SettingID::DriveLeft: return func(s.drive_left, 0, 1);
		case SettingID::ConstructionCosts: return func(s.construction_costs, 0, 2);
		case SettingID::RunningCosts: return func(s.running_costs, 0, 2);
		case SettingID::TownCargo: return func(s.town_cargo, 15, 500);
		case SettingID::IndustryCargo: return func(s.industry_cargo, 15, 500);
		case SettingID::CargoAging: return func(s.cargo_aging, 0, 250);
		case SettingID::FeederShare: return func(s.feeder_share, 0, 100);
		case SettingID::MaxTrains: return func(s.max_trains, 0, 10000);
		case SettingID::MaxRoadVehicles: return func(s.max_road_vehicles, 0, 10000);
		case SettingID::LongestBridge: return func(s.longest_bridge, 1, 4096);
		case SettingID::HighestBridge: return func(s.highest_bridge, 1, 250);
		case SettingID::LongestTunnel: return func(s.longest_tunnel, 1, 4096);
		case SettingID::TrainSlopes: return func(s.train_slopes, 0, 10);
		case SettingID::RoadSlopes: return func(s.road_slopes, 0, 10);
		case SettingID::LongerLife: return func(s.longer_life, 0, 100);
		case SettingID::MaxShips: return func(s.max_ships, 0, 5000);
		case SettingID::StopsOnTownRoads: return func(s.stops_on_town_roads, 0, 1);
		case SettingID::StopsOnCompetitorRoads: return func(s.stops_on_competitor_roads, 0, 1);
		case SettingID::ServiceWithoutBreakdowns: return func(s.service_without_breakdowns, 0, 1);
		case SettingID::ImprovedLoading: return func(s.improved_loading, 0, 1);
		case SettingID::StationSpread: return func(s.station_spread, 4, 64);
		case SettingID::FreightWeight: return func(s.freight_weight, 1, 255);
		case SettingID::SeveralIndustries: return func(s.several_industries, 0, 1);
		case SettingID::OnlyRawIndustries: return func(s.only_raw_industries, 0, 1);
		case SettingID::TreesSpread: return func(s.trees_spread, 0, 1);
		case SettingID::TownCargoMode: return func(s.town_cargo_mode, 0, 1);
		case SettingID::MaxAircraft: return func(s.max_aircraft, 0, 10000);
		case SettingID::PlaneSpeed: return func(s.plane_speed, 1, 4);
		case SettingID::PlaneCrashes: return func(s.plane_crashes, 0, 2);
		case SettingID::NoiseLevels: return func(s.noise_levels, 0, 1);
		case SettingID::AirportsExpire: return func(s.airports_expire, 0, 1);
		case SettingID::HelipadService: return func(s.helipad_service, 0, 1);
		case SettingID::AircraftRange: return func(s.aircraft_range, 0, 1);
		case SettingID::StartYear: return func(s.start_year, 1800, 5000);
		default: return false;
	}
}

bool ChangeSettingValue(GameSettings &settings, SettingID id, int64_t value)
{
	return WithSetting(settings, id, [value](auto &field, int64_t low, int64_t high) {
		if (value < low || value > high) return false;
		field = static_cast<std::remove_reference_t<decltype(field)>>(value);
		return true;
	});
}

int64_t GetSettingValue(const GameSettings &settings, SettingID id)
{
	int64_t value = 0;
	WithSetting(settings, id, [&value](const auto &field, int64_t, int64_t) {
		value = static_cast<int64_t>(field);
		return true;
	});
	return value;
}

} // namespace rf
