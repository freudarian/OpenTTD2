/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ship.h Ships, docks, ship depots and buoys. */

#ifndef RIVERFOLD_SIM_SHIP_H
#define RIVERFOLD_SIM_SHIP_H

#include "train.h"
#include "water.h"

#include <string>
#include <vector>

namespace rf {

constexpr Vec2 WATER_FACILITY_HALF_SIZE{12, 5}; ///< Of a dock or ship depot: in the direction of the water, and to each side.

namespace rules {
	constexpr Money DOCK_PRICE = 4200;            ///< 350 in OpenTTD, at the price level of Riverfold.
	constexpr Money SHIP_DEPOT_PRICE = 8400;
	constexpr Money BUOY_PRICE = 4200;
	constexpr Money REFIT_PRICE = 24000;
	constexpr double DOCK_REACH = 48;             ///< Metres from the shore to a place where ships fit.
	constexpr double DOCK_RISE = 1.5;             ///< Height of a dock above the water.
	constexpr double BUOY_REACH = 48;             ///< A ship has passed a buoy when it is this close: three tiles.
	constexpr double WATER_FACILITY_SPACE = 40;   ///< Between the berths of two docks, depots and so on.
	constexpr double SHIP_ACCELERATION = 0.25;    ///< m/s2
	constexpr double SHIP_BRAKING = 0.5;
	constexpr double SHIP_TURN = 0.2;             ///< Radians in a second.
	constexpr double LOCK_SPEED = LOCK_RISE / 35; ///< Metres up or down in each step: the 64 ticks for a level in OpenTTD.
	constexpr double SHIP_DEPOT_REACH = 1280;     ///< Ships go this far for a service: 80 tiles.
	constexpr uint32_t SHIP_RETRY_TICKS = 200;    ///< Steps between two attempts of a lost ship to find a way.
}

/** It has one entry in Carrier::vehicles. Ships can pass through each other, as in OpenTTD. */
struct Ship : Carrier {
	WaterPlace place;               ///< Its middle.
	double heading = 0;
	std::vector<WaterPlace> path;   ///< Points to sail to, the next one last.
	FacilityID target = INVALID_ID; ///< Where the path leads to.
	FacilityID depot = INVALID_ID;  ///< Depot that it stands in.
	bool lost = false;              ///< No water leads to the target.

	bool InDepot() const { return this->depot != INVALID_ID; }
	const VehicleSpec &Spec() const { return GetVehicleSpec(this->vehicles[0].kind); }
};

/** Why it does what it does, in one sentence. */
std::string DescribeShip(const World &world, const Ship &ship);

/** Check a dock, ship depot or buoy, and work out its price. */
FacilityPlan PlanWaterFacility(const World &world, const FacilityDraft &draft, CompanyID company);

/** Can a ship of this model be changed to carry a cargo in this climate? */
bool CanRefit(VehicleKind kind, CargoType cargo, Climate climate);

} // namespace rf

#endif /* RIVERFOLD_SIM_SHIP_H */
