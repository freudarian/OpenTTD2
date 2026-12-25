/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file cargo_income.cpp Adapted from GetTransportedGoodsIncome() in OpenTTD's src/economy.cpp. */

#include "cargo_income.h"

namespace rf {

Money TransportIncome(uint32_t pieces, uint32_t distance, uint16_t periods, const CargoTerms &cargo)
{
	constexpr int MIN_TIME_FACTOR = 31;
	constexpr int MAX_TIME_FACTOR = 255;
	constexpr int FRAC_BITS = 4;
	constexpr int FRAC = 1 << FRAC_BITS;

	const int periods1 = cargo.transit_periods[0];
	const int periods2 = cargo.transit_periods[1];
	const int late = std::max(periods - periods1, 0);
	const int very_late = std::max(late - periods2, 0);
	int over_max = MIN_TIME_FACTOR - MAX_TIME_FACTOR;
	if (periods2 > -over_max) {
		over_max += periods - periods1;
	} else {
		over_max += 2 * (periods - periods1) - periods2;
	}

	if (over_max > 0) {
		/* Extremely slow deliveries: the factor keeps shrinking, but never reaches zero. */
		const int factor = std::max(2 * MIN_TIME_FACTOR * FRAC * FRAC / (over_max + 2 * FRAC), 1);
		return (cargo.payment * distance * factor * pieces) >> (21 + FRAC_BITS);
	}
	const int factor = std::max(MAX_TIME_FACTOR - late - very_late, MIN_TIME_FACTOR);
	return (cargo.payment * distance * factor * pieces) >> 21;
}

} // namespace rf
