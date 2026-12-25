/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file cargo_income.h Payment for delivered cargo. */

#ifndef RIVERFOLD_SIM_CARGO_INCOME_H
#define RIVERFOLD_SIM_CARGO_INCOME_H

#include "vec.h"

namespace rf {

/** Payment terms of one kind of cargo, as in OpenTTD's CargoSpec. */
struct CargoTerms {
	int64_t payment = 0;     ///< Price factor, OpenTTD's current_payment.
	int transit_periods[2]{}; ///< Periods that are paid in full, and periods with a small reduction.
};

/** OpenTTD's default terms for grain (table/cargo_const.h). */
constexpr CargoTerms GRAIN{4778, {4, 40}};

/**
 * Income of a delivery. This is OpenTTD's GetTransportedGoodsIncome() without the NewGRF
 * callback and the cargo ageing setting. The tests compare it with the original source.
 * @param pieces Units delivered.
 * @param distance Straight-line distance between origin and destination, in reference units.
 * @param periods Time in transit, in periods of 185 ticks.
 * @param cargo Terms of the cargo.
 * @return Income in pounds.
 */
Money TransportIncome(uint32_t pieces, uint32_t distance, uint16_t periods, const CargoTerms &cargo);

} // namespace rf

#endif /* RIVERFOLD_SIM_CARGO_INCOME_H */
