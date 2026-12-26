/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file fields.h Fields of farms that ripen, appear and disappear. */

#pragma once

#include "land.h"

namespace rf {

namespace rules {
	constexpr double FIELD_PER_SQUARE_METRE = 23.4; ///< To clear a field: 500 for a tile in OpenTTD, at the price level of Riverfold.
	constexpr double FIELD_PER_METRE = 375;         ///< The same for a track or road, which takes one tile for each 16 m.
}

/** A field as it is now. */
struct FarmField : Field {
	static constexpr uint8_t CROPS = 9;    ///< Different crops, from ploughed earth to the next ploughing.
	static constexpr uint8_t RIPE = 7;     ///< From this crop on, a field without a farm turns to grass.
	static constexpr uint8_t PERIODS = 8;  ///< Of rules::INDUSTRY_TICKS between two crops.

	static constexpr uint32_t NO_FARM = UINT32_MAX;

	uint8_t age = 0;   ///< Periods with this crop.
	bool gone = false; ///< It is grass now. The place in the list stays for another field.
	/** Does it still belong to a farm? Field::industry is NO_FARM when not. */
	bool HasFarm() const { return this->industry != NO_FARM; }

	Vec2 Low() const;
	Vec2 High() const;
	Vec2 Middle() const { return (this->corners[0] + this->corners[1] + this->corners[2] + this->corners[3]) * 0.25; }
};

class World;

/** Square metres of fields under a rectangle. */
double FieldsUnder(const World &world, Vec2 pos, double heading, Vec2 half_size);

} // namespace rf
