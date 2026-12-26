/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file calendar.h The date in the game. A month has 30 days, so that a day is a whole number of steps. */

#ifndef RIVERFOLD_SIM_CALENDAR_H
#define RIVERFOLD_SIM_CALENDAR_H

#include <cstdint>

namespace rf {

namespace calendar {
	constexpr uint32_t DAY = 40; ///< Steps. A twelfth of a month in OpenTTD is 185 ticks of 74 a day, which is 100 steps here.
	constexpr uint32_t MONTH = 30 * DAY;
	constexpr uint32_t YEAR = 12 * MONTH;
	constexpr int START_YEAR = 1950;
}

struct Date {
	int year = calendar::START_YEAR;
	int month = 1; ///< 1 to 12.
	int day = 1;   ///< 1 to 30.
};

constexpr Date DateOf(uint64_t tick, int start_year = calendar::START_YEAR)
{
	return {start_year + static_cast<int>(tick / calendar::YEAR), static_cast<int>(tick % calendar::YEAR / calendar::MONTH) + 1, static_cast<int>(tick % calendar::MONTH / calendar::DAY) + 1};
}

} // namespace rf

#endif /* RIVERFOLD_SIM_CALENDAR_H */
