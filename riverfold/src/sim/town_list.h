/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_list.h Lists of real towns for a new map, in the files that OpenTTD reads. */

#ifndef RIVERFOLD_SIM_TOWN_LIST_H
#define RIVERFOLD_SIM_TOWN_LIST_H

#include "land.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace rf {

struct HeightPicture;
struct MapSettings;

/** One town of the file. */
struct TownEntry {
	std::string name;
	double down = 0, right = 0; ///< Place in the picture, as a part from 0 to 1 from its top left corner. These are "x" and "y" in the file.
	uint32_t people = 0;
	bool city = false;
};

/**
 * Read a list of towns as in docs/importing_town_data.md of OpenTTD: JSON with name, population, city, x and y.
 * @param error Tells the player what is wrong when there is no result.
 */
std::optional<std::vector<TownEntry>> ReadTownList(std::string_view file, std::string &error);

/**
 * Give a new map these towns and no others.
 * @param picture The picture for UsePicture(), so that the towns stand where they are in it. Without one, the places are parts of the map.
 * @param turns Quarters of a turn, the same as for UsePicture().
 */
void UseTownList(MapSettings &settings, MapSize size, const std::vector<TownEntry> &towns, const HeightPicture *picture = nullptr, int turns = 0);

} // namespace rf

#endif /* RIVERFOLD_SIM_TOWN_LIST_H */
