/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file vehicle_life.h Ageing, breakdowns and services of one vehicle. Trains and road vehicles share these rules. */

#ifndef RIVERFOLD_SIM_VEHICLE_LIFE_H
#define RIVERFOLD_SIM_VEHICLE_LIFE_H

#include "settings.h"
#include "vehicle_models.h"

namespace rf {

constexpr int32_t DAYS_A_YEAR = 12 * 30;

/** Life of a new vehicle. */
VehicleLife MakeLife(VehicleKind kind, const VehicleModel &model, uint64_t tick, int64_t price);

/** A day goes by. @return Days since the vehicle became old, negative before that. */
int32_t AgeVehicle(VehicleLife &life, bool engine);

/** A day of use makes a locomotive less reliable. */
void WearDown(VehicleLife &life, const VehicleModel &model);

/** Does a moving locomotive break down today? Adapted from CheckVehicleBreakdown() in OpenTTD's src/vehicle.cpp. */
bool BreaksDown(VehicleLife &life, BreakdownLevel level, uint32_t dice, bool ship = false);

/** Good as new, but not younger. */
void ServiceVehicle(VehicleLife &life, const VehicleModel &model, BreakdownLevel level);

/** Steps to the breakdown: a day or two. */
constexpr uint32_t BreaksIn(uint32_t dice) { return 34 + (dice >> 16 & 63) / 2; }

/** Steps of standing still: three and a half to seven days. */
constexpr uint32_t BrokenFor(uint32_t dice) { return 138 + dice % 138; }

} // namespace rf

#endif /* RIVERFOLD_SIM_VEHICLE_LIFE_H */
