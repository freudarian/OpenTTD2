/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file industry_sites.h The buildings of each kind of industry. */

#ifndef RIVERFOLD_SIM_INDUSTRY_SITES_H
#define RIVERFOLD_SIM_INDUSTRY_SITES_H

#include "industry_types.h"
#include "land.h"

namespace rf {

/**
 * Buildings of an industry, with the main one first. The same arguments always give the same buildings.
 * @param name Start of the name of each building, as in "Hill Farm" for "Hill Farm barn".
 * @param place Name for a station beside it.
 * @param pos Middle of the main building.
 */
std::vector<Building> IndustryBuildings(IndustryKind kind, const std::string &name, const std::string &place, Vec2 pos, double heading);

/** Distance from the middle of the main building to the furthest corner. */
double IndustryRadius(IndustryKind kind);

/** Name of a new industry, as in "Alderton Coal Mine". */
std::string IndustrySiteName(IndustryKind kind, const std::string &town);

} // namespace rf

#endif /* RIVERFOLD_SIM_INDUSTRY_SITES_H */
