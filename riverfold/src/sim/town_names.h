/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_names.h Names for towns in twenty styles. */

#ifndef RIVERFOLD_SIM_TOWN_NAMES_H
#define RIVERFOLD_SIM_TOWN_NAMES_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace rf {

/** Number of styles. Style 0 is English. */
size_t CountTownNameStyles();
/** Name of a style, for the player. */
const char *TownNameStyle(size_t style);
/** The same number always gives the same name. Two numbers can give the same name. */
std::string MakeTownName(size_t style, uint32_t seed);

} // namespace rf

#endif /* RIVERFOLD_SIM_TOWN_NAMES_H */
