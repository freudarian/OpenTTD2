/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file finance.h Money: loans, results, performance and value of a company, and the economy as a whole. The numbers are those of OpenTTD's src/economy.cpp. */

#ifndef RIVERFOLD_SIM_FINANCE_H
#define RIVERFOLD_SIM_FINANCE_H

#include "cargo.h"
#include "vec.h"

#include <array>
#include <cstdint>
#include <vector>

namespace rf {

namespace rules {
	constexpr Money LOAN_STEP = 250000;
	constexpr size_t MAX_QUARTERS = 24;         ///< That a company remembers.
	constexpr size_t FINANCE_YEARS = 3;         ///< This year and the two before.
	constexpr Money STATION_VALUE = 30000;      ///< In the value of a company.
	constexpr Money COMPANY_FEE = 300;          ///< Of each month, for being a company.
	constexpr Money MOST_TO_GIVE = 240000000;   ///< At once, to another company.
	constexpr double HEADQUARTERS_SIZE = 14;    ///< Half of each side.
	constexpr std::array<double, 5> HEADQUARTERS_HEIGHTS = {9, 14, 22, 34, 50};
	constexpr uint32_t PROFIT_YEARS = 2;        ///< Trains count for the lowest profit from this age.
}

/** State of the economy, like Economy in OpenTTD's src/economy_type.h. */
struct EconomyState {
	static constexpr uint64_t ONE = 1 << 16;

	int32_t months_to_change = 168; ///< Up to 0: a recession, that ends at -12.
	uint64_t prices = ONE;   ///< Costs now, in 65536ths of those at the start.
	uint64_t payment = ONE;  ///< The same for the income from cargo, which rises more slowly.
};

/** Results of three months, like CompanyEconomyEntry in OpenTTD. */
struct Quarter {
	Money income = 0;
	Money expenses = 0; ///< Negative.
	CargoAmounts delivered;
	uint32_t performance = 0; ///< Up to 1000.
	Money value = 0;          ///< Of the company.
};

/** What counts for the performance of a company, like ScoreID in OpenTTD. */
enum class ScoreKind : uint8_t { Vehicles, Stations, LowestProfit, LowestIncome, HighestIncome, Delivered, Cargo, Money, Loan, End };

constexpr size_t SCORE_KINDS = static_cast<size_t>(ScoreKind::End);

struct ScoreSpec {
	const char *name;
	uint32_t points; ///< When everything that is needed is there.
	int64_t needed;
};

const ScoreSpec &GetScoreSpec(ScoreKind kind);

struct Score {
	std::array<int64_t, SCORE_KINDS> amounts{}; ///< What the company has of each kind.
	uint32_t total = 0; ///< Up to 1000.

	uint32_t Points(ScoreKind kind) const;
};

/** Profit of a train by year. */
struct TrainResult {
	Money at_new_year = 0; ///< Income minus costs since it was bought, when this year began.
	Money last_year = 0;
};

/** What a company pays each month for all it has built, with GameSettings::costly_networks. */
struct NetworkCosts {
	uint32_t track_pieces = 0, wire_pieces = 0, signals = 0, road_pieces = 0, station_pieces = 0, canal_pieces = 0; ///< Of about 16 metres. Bridges and tunnels count four times. The pieces with wires are among those of the tracks.
	Money tracks = 0; ///< With the signals.
	Money roads = 0, stations = 0;
	Money canals = 0; ///< With the locks and ship depots.

	Money Total() const { return this->tracks + this->roads + this->stations + this->canals; }
};

/** How history remembers a company with this performance. */
const char *PerformanceTitle(uint32_t performance);

/** How much to borrow or to pay back. */
enum class LoanChoice : uint8_t { Step, Most, Amount };

} // namespace rf

#endif /* RIVERFOLD_SIM_FINANCE_H */
