/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file finance.h The economy as a whole: good and bad times, and rising prices. */

#ifndef RIVERFOLD_SIM_FINANCE_H
#define RIVERFOLD_SIM_FINANCE_H

#include <cstdint>

namespace rf {

/** State of the economy, like Economy in OpenTTD's src/economy_type.h. */
struct EconomyState {
	static constexpr uint64_t ONE = 1 << 16;

	int32_t months_to_change = 1050; ///< Below 0: a recession, that ends at -12.
	uint64_t prices = ONE;   ///< Costs now, in 65536ths of those at the start.
	uint64_t payment = ONE;  ///< The same for the income from cargo, which rises more slowly.
};

} // namespace rf

#endif /* RIVERFOLD_SIM_FINANCE_H */
