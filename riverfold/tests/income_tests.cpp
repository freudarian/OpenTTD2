/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file income_tests.cpp Compares the payment rule with the original source of OpenTTD. */

#include "test.h"

#include "sim/cargo.h"

/*
 * CMake copies the text of GetTransportedGoodsIncome() out of ../src/economy.cpp into
 * openttd_income.inc. The few names below are all it needs to compile outside of OpenTTD.
 */
namespace openttd {

using Money = int64_t;
using uint = unsigned int;
using CargoType = const struct CargoSpec *;

enum class CargoCallbackMask { ProfitCalc };
struct NoCallbacks { bool Test(CargoCallbackMask) const { return false; } };

struct CargoSpec {
	int64_t current_payment;
	uint16_t transit_periods[2];
	NoCallbacks callback_mask;

	bool IsValid() const { return true; }
	static const CargoSpec *Get(CargoType type) { return type; }
};

static struct { struct { uint16_t cargo_aging_rate = 100; } economy; } _settings_game;

template <typename T, typename U> T ScaleByPercentage(T value, U percentage) { return static_cast<T>(value * percentage / 100); }
template <typename T, typename U> T ClampTo(U value) { return static_cast<T>(value); }
template <typename T> uint32_t GB(T value, int start, int count) { return (value >> start) & ((1u << count) - 1); }
template <typename T> bool HasBit(T value, int bit) { return (value >> bit) & 1; }
constexpr uint16_t CALLBACK_FAILED = 0xFFFF;
constexpr int CBID_CARGO_PROFIT_CALC = 0;
static uint16_t GetCargoCallback(int, uint32_t, uint32_t, const CargoSpec *) { return CALLBACK_FAILED; }

#include "openttd_income.inc"

} // namespace openttd

TEST(income, MatchesOpenTTDSource)
{
	const rf::CargoTerms cargoes[] = {rf::GetCargoSpec(rf::CargoType::Grain).terms, {3185, {0, 24}}, {5916, {7, 255}}, {5688, {0, 30}}, {7509, {1, 32}}, {5802, {10, 255}}, {4437, {25, 255}}};
	int compared = 0;
	for (const rf::CargoTerms &c : cargoes) {
		const openttd::CargoSpec spec{c.payment, {static_cast<uint16_t>(c.transit_periods[0]), static_cast<uint16_t>(c.transit_periods[1])}, {}};
		for (uint32_t pieces : {1u, 20u, 120u, 700u}) {
			for (uint32_t distance : {0u, 1u, 20u, 97u, 500u, 4000u}) {
				for (uint16_t periods = 0; periods < 1200; periods += (periods < 320 ? 1 : 37)) {
					const int64_t expected = openttd::GetTransportedGoodsIncome(pieces, distance, periods, &spec);
					if (rf::TransportIncome(pieces, distance, periods, c) != expected) {
						CHECK(rf::TransportIncome(pieces, distance, periods, c) == expected);
						return;
					}
					compared++;
				}
			}
		}
	}
	CHECK(compared > 50000);
}

TEST(income, KnownGrainDelivery)
{
	/* 120 t of grain over 40 reference units in 6 periods: (4778 * 40 * 253 * 120) >> 21. */
	CHECK(rf::TransportIncome(120, 40, 6, rf::GetCargoSpec(rf::CargoType::Grain).terms) == 2766);
	CHECK(rf::TransportIncome(0, 40, 6, rf::GetCargoSpec(rf::CargoType::Grain).terms) == 0);
}
