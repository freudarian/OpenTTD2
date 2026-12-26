/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file subsidy.h Extra payment for the first company that connects two places, as in OpenTTD's src/subsidy.cpp. */

#ifndef RIVERFOLD_SIM_SUBSIDY_H
#define RIVERFOLD_SIM_SUBSIDY_H

#include "cargo.h"

#include <cstdint>

namespace rf {

namespace rules {
	constexpr uint32_t SUBSIDY_OFFER_MONTHS = 12;
	constexpr uint32_t SUBSIDY_MOST_MOVED = 42;        ///< Per cent of last month's cargo. Places with better service need no subsidy.
	constexpr double SUBSIDY_DISTANCE = 70 * 16;       ///< Metres to the east or west, plus metres to the north or south.
	constexpr double SUBSIDY_TOWN_REACH = 104;         ///< Metres around the middle of a town where the houses must take the cargo.
	constexpr uint32_t SUBSIDY_PASSENGER_TOWN = 400;   ///< People, for passengers from or to a town.
	constexpr uint32_t SUBSIDY_CARGO_TOWN = 900;       ///< People, for other cargo from a town.
	constexpr size_t MAX_SUBSIDIES = 256;
}

struct Subsidy {
	CargoType cargo = CargoType::Grain;
	CargoSource from, to; ///< Industries or towns.
	uint32_t months = rules::SUBSIDY_OFFER_MONTHS; ///< Until the offer or the subsidy ends.
	uint8_t company = 0;  ///< That won it, or 0 while anyone can.
};

} // namespace rf

#endif /* RIVERFOLD_SIM_SUBSIDY_H */
