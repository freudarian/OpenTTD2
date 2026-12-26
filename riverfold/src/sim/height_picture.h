/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */



/** @file height_picture.h Pictures that show the height of the land, as the heightmaps of OpenTTD. */

#ifndef RIVERFOLD_SIM_HEIGHT_PICTURE_H
#define RIVERFOLD_SIM_HEIGHT_PICTURE_H

#include "land.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rf {

struct MapSettings;

/** Black is sea, and the brighter a pixel is, the higher the land. */
struct HeightPicture {
	static constexpr uint32_t LARGEST_SIDE = 8192;

	uint32_t width = 0, height = 0;
	std::vector<uint8_t> pixels; ///< The first row is the north.
};

/**
 * Read a PNG or BMP file.
 * @param error Tells the player what is wrong when there is no result.
 */
std::optional<HeightPicture> ReadHeightPicture(std::span<const uint8_t> file, std::string &error);

/**
 * Let a new map take its hills from a picture. The settings then hold a copy that fits the size of the map.
 * The whole picture is on the map, with sea beside it when it has another shape. MapSettings::terrain chooses the height.
 * @param turns Quarters of a turn, clockwise.
 */
void UsePicture(MapSettings &settings, MapSize size, const HeightPicture &picture, int turns = 0);

} // namespace rf

#endif /* RIVERFOLD_SIM_HEIGHT_PICTURE_H */
