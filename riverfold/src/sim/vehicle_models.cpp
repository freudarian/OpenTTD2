/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file vehicle_models.cpp The table of vehicles, and the life of a model. */

#include "vehicle_models.h"

#include <algorithm>

namespace rf {

/*
 * Speed, power, weight, price, running costs and years follow the trains of OpenTTD's src/table/engines.h.
 * Wagons here are longer, so they carry a third more. Prices are twelve times as high, like all prices.
 */
static constexpr double HORSEPOWER = 746;

static constexpr uint8_t NOT_TEMPERATE = ClimateBit(Climate::Arctic) | ClimateBit(Climate::Tropic);
static constexpr uint8_t TOYLAND = ClimateBit(Climate::Toyland);

/** Pulling force: three tenths of the weight, as in OpenTTD. */
static constexpr double Pull(double tonnes)
{
	return tonnes * 1000 * 9.81 * 0.3;
}

static constexpr VehicleSpec Engine(const char *name, double length, double bogies, Traction traction, int year, double speed, double horsepower, double tonnes, int64_t price, int64_t upkeep, uint32_t lifespan, uint32_t sold_for, CargoType cargo = CargoType::Passengers, uint32_t capacity = 0)
{
	return {name, length, bogies, tonnes * 1000, cargo, capacity, horsepower * HORSEPOWER, Pull(tonnes), price, traction, speed, upkeep, year, lifespan, sold_for};
}

/** The same vehicle, but sold in other climates. */
static constexpr VehicleSpec SoldIn(uint8_t climates, VehicleSpec spec)
{
	spec.climates = climates;
	return spec;
}

static constexpr VehicleSpec Wagon(const char *name, CargoType cargo, uint32_t capacity, double tonnes, int64_t price)
{
	return {name, 12.6, 8.0, tonnes * 1000, cargo, capacity, 0, 0, price, Traction::None, 0, 0, 1925, 20, 0, ClimatesWith(cargo)};
}

const VehicleSpec &GetVehicleSpec(VehicleKind kind)
{
	using enum Traction;
	static constexpr VehicleSpec specs[] = {
		{"Kestrel locomotive", 15.4, 8.6, 78000, CargoType::Grain, 0, 1200000, 230000, 140000, Diesel, 100, 900, 1945, 20, 0, ClimateBit(Climate::Temperate) | NOT_TEMPERATE | TOYLAND},
		Wagon("Grain wagon", CargoType::Grain, 40, 22, 16000),

		Engine("Wren tank engine", 11.0, 6.0, Steam, 1925, 64, 300, 47, 125000, 1090, 15, 30),
		Engine("Heron steam locomotive", 18.6, 11.0, Steam, 1934, 112, 1000, 131, 244000, 2620, 21, 30),
		Engine("Swallow express locomotive", 19.0, 11.4, Steam, 1935, 128, 1200, 162, 356000, 3060, 20, 30),
		Engine("Falcon steam locomotive", 19.0, 11.4, Steam, 1954, 144, 1600, 170, 412000, 2840, 23, 25),

		Engine("Finch railcar", 17.0, 11.6, Diesel, 1956, 112, 600, 32, 206000, 1730, 12, 30, CargoType::Passengers, 50),
		Engine("Osprey diesel locomotive", 17.4, 10.4, Diesel, 1959, 144, 1750, 101, 319000, 2440, 20, 30),
		Engine("Plover diesel locomotive", 15.4, 9.0, Diesel, 1961, 128, 1250, 72, 281000, 1930, 18, 28),
		Engine("Buzzard diesel locomotive", 18.0, 11.0, Diesel, 1962, 160, 2580, 112, 337000, 2840, 22, 33),
		Engine("Swift express diesel", 18.0, 11.4, Diesel, 1977, 200, 4500, 70, 375000, 3860, 20, 25, CargoType::Mail, 5),
		Engine("Martin railcar", 18.0, 12.4, Diesel, 1984, 120, 700, 38, 262000, 1420, 15, 35, CargoType::Passengers, 53),

		Engine("Kite electric locomotive", 17.0, 10.0, Electric, 1965, 160, 3600, 84, 487000, 3370, 23, 30),
		Engine("Merlin electric locomotive", 17.0, 10.0, Electric, 1973, 176, 5000, 82, 562000, 3840, 23, 80),
		Engine("Peregrine electric express", 18.4, 12.0, Electric, 1984, 240, 7000, 90, 750000, 4500, 25, 30),
		Engine("Gyrfalcon electric express", 18.4, 12.0, Electric, 1992, 264, 8000, 95, 806000, 4690, 25, 50),

		Wagon("Passenger coach", CargoType::Passengers, 53, 29, 23000),
		Wagon("Mail van", CargoType::Mail, 40, 24, 21000),
		Wagon("Coal wagon", CargoType::Coal, 40, 21, 16000),
		Wagon("Oil tanker", CargoType::Oil, 40, 28, 19000),
		Wagon("Livestock van", CargoType::Livestock, 33, 23, 18000),
		Wagon("Goods van", CargoType::Goods, 33, 24, 18000),
		Wagon("Wood wagon", CargoType::Wood, 40, 18, 17000),
		Wagon("Ore wagon", CargoType::IronOre, 40, 22, 17000),
		Wagon("Steel wagon", CargoType::Steel, 27, 21, 18000),
		Wagon("Valuables van", CargoType::Valuables, 27, 35, 24000),
		Wagon("Food van", CargoType::Food, 33, 25, 18000),
		Wagon("Paper van", CargoType::Paper, 27, 21, 18000),

		SoldIn(NOT_TEMPERATE, Engine("Raven steam locomotive", 19.0, 11.4, Steam, 1944, 88, 1100, 145, 263000, 2840, 20, 30)),
		SoldIn(NOT_TEMPERATE, Engine("Puffin diesel locomotive", 13.6, 7.8, Diesel, 1955, 80, 600, 65, 150000, 1420, 22, 30)),
		SoldIn(NOT_TEMPERATE, Engine("Skua diesel locomotive", 17.0, 10.2, Diesel, 1958, 104, 1500, 110, 338000, 2290, 22, 30)),
		SoldIn(NOT_TEMPERATE, Engine("Eider diesel locomotive", 19.0, 12.0, Diesel, 1961, 96, 4000, 150, 432000, 2950, 20, 25)),
		SoldIn(NOT_TEMPERATE, Engine("Petrel diesel locomotive", 18.0, 11.0, Diesel, 1964, 104, 2200, 120, 394000, 3170, 22, 30)),
		SoldIn(NOT_TEMPERATE, Engine("Tern diesel locomotive", 18.0, 11.0, Diesel, 1965, 112, 2400, 120, 300000, 2290, 20, 30)),
		SoldIn(NOT_TEMPERATE, Engine("Albatross diesel locomotive", 22.0, 14.0, Diesel, 1972, 112, 6600, 207, 563000, 3390, 22, 30)),
		SoldIn(NOT_TEMPERATE, Engine("Goshawk express diesel", 18.4, 11.8, Diesel, 1976, 160, 3500, 95, 657000, 4480, 22, 30)),

		Wagon("Gold van", CargoType::Gold, 27, 35, 24000),
		Wagon("Maize wagon", CargoType::Maize, 40, 22, 16000),
		Wagon("Fruit wagon", CargoType::Fruit, 33, 21, 17000),
		Wagon("Rubber wagon", CargoType::Rubber, 28, 22, 17000),
		Wagon("Copper ore wagon", CargoType::CopperOre, 40, 22, 17000),
		Wagon("Diamond van", CargoType::Diamonds, 27, 35, 24000),
		Wagon("Water tanker", CargoType::Water, 33, 29, 19000),

		SoldIn(TOYLAND, Engine("Dodo steam locomotive", 13.0, 7.4, Steam, 1946, 72, 400, 85, 188000, 1970, 20, 50)),
		SoldIn(TOYLAND, Engine("Toucan steam locomotive", 17.0, 10.0, Steam, 1952, 96, 900, 130, 281000, 2840, 20, 30)),
		SoldIn(TOYLAND, Engine("Flamingo steam locomotive", 19.0, 11.4, Steam, 1966, 112, 1000, 140, 356000, 3170, 20, 30)),
		SoldIn(TOYLAND, Engine("Cockatoo diesel locomotive", 16.0, 9.4, Diesel, 1972, 120, 1400, 95, 300000, 2540, 20, 30)),
		SoldIn(TOYLAND, Engine("Parakeet diesel locomotive", 18.0, 11.0, Diesel, 1977, 152, 2000, 120, 375000, 2740, 20, 30)),

		Wagon("Sugar wagon", CargoType::Sugar, 40, 22, 16000),
		Wagon("Candyfloss wagon", CargoType::Candyfloss, 40, 23, 17000),
		Wagon("Toffee wagon", CargoType::Toffee, 40, 23, 18000),
		Wagon("Bubble van", CargoType::Bubbles, 27, 24, 18000),
		Wagon("Cola tanker", CargoType::Cola, 33, 28, 17000),
		Wagon("Sweet van", CargoType::Candy, 33, 24, 17000),
		Wagon("Toy van", CargoType::Toys, 27, 24, 17000),
		Wagon("Battery wagon", CargoType::Batteries, 29, 21, 18000),
		Wagon("Fizzy drink wagon", CargoType::FizzyDrinks, 33, 21, 18000),
		Wagon("Plastic wagon", CargoType::Plastic, 40, 21, 18000),
	};
	/* The road vehicles stand between the trains in two places. */
	constexpr size_t ROAD_KINDS = static_cast<size_t>(AFTER_ROAD_KINDS) - static_cast<size_t>(FIRST_ROAD_KIND);
	constexpr size_t LATER_KINDS = static_cast<size_t>(FIRST_LAST_TRAIN) - static_cast<size_t>(FIRST_LATER_TRUCK);
	static_assert(std::size(specs) == static_cast<size_t>(FIRST_SHIP) - ROAD_KINDS - LATER_KINDS);
	if (IsRoadVehicle(kind)) return GetRoadVehicleSpec(kind);
	if (IsShip(kind)) return GetShipSpec(kind);
	return specs[static_cast<size_t>(kind) - (kind < AFTER_ROAD_KINDS ? 0 : ROAD_KINDS) - (kind < FIRST_LAST_TRAIN ? 0 : LATER_KINDS)];
}

bool CanRefit(VehicleKind kind, CargoType cargo, Climate climate)
{
	if (IsShip(kind)) return CanRefitShip(kind, cargo, climate);
	const VehicleSpec &spec = GetVehicleSpec(kind);
	return !IsRoadVehicle(kind) && spec.IsEngine() && spec.capacity > 0 && cargo < CargoType::End && (ClimatesWith(cargo) & ClimateBit(climate)) != 0;
}

/** Adapted from Engine::DetermineCapacity() in OpenTTD's src/engine.cpp. */
uint32_t CapacityFor(VehicleKind kind, CargoType cargo)
{
	const VehicleSpec &spec = GetVehicleSpec(kind);
	if (cargo == spec.cargo || IsShip(kind)) return spec.capacity;
	const uint32_t normal = CargoPerPlace(spec.cargo);
	return (spec.capacity * CargoPerPlace(cargo) + normal / 2) / normal;
}

/** Adapted from CalcEngineReliability() in OpenTTD's src/engine.cpp. */
void VehicleModel::Update(bool never_expire)
{
	auto between = [](int from, int to, uint32_t at, uint32_t length) { return static_cast<uint16_t>(from + static_cast<int64_t>(to - from) * at / length); };
	if (this->age < this->growing) {
		this->reliability = between(this->reliability_start, this->reliability_best, this->age, this->growing);
	} else if (never_expire || this->age < this->growing + this->steady) {
		this->reliability = this->reliability_best;
	} else if (const uint32_t late = this->age - this->growing - this->steady; late < this->declining) {
		this->reliability = between(this->reliability_best, this->reliability_end, late, this->declining);
	} else {
		this->reliability = this->reliability_end;
		this->stage = ModelStage::Retired;
	}
}

/** A number that depends only on the two others. World::Random() would change the course of older saves. */
static uint32_t Mix(uint32_t seed, uint32_t value)
{
	uint64_t z = (uint64_t{seed} << 32 | value) + 0x9E3779B97F4A7C15ull;
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return static_cast<uint32_t>((z ^ (z >> 31)) >> 32);
}

/** Adapted from StartupOneEngine() in OpenTTD's src/engine.cpp. */
VehicleModel MakeModel(VehicleKind kind, uint32_t seed, int start_year, int32_t month, bool never_expire, Climate climate)
{
	const VehicleSpec &spec = GetVehicleSpec(kind);
	VehicleModel m;
	m.appears = (spec.first_year - start_year) * 12;
	/* Up to a year and a half late. Models that are there at the start or soon after it are never late, nor are wagons. */
	if (spec.IsEngine() && m.appears > 24) m.appears += static_cast<int32_t>(Mix(seed, static_cast<uint32_t>(spec.first_year)) % 18);

	const uint32_t a = Mix(seed, 5000 + static_cast<uint32_t>(kind)), b = Mix(seed, 6000 + static_cast<uint32_t>(kind));
	m.reliability_start = static_cast<uint16_t>(0x7AE0 + (a >> 16 & 0x3FFF));
	m.reliability_best = static_cast<uint16_t>(0xBFFF + (a & 0x3FFF));
	m.reliability_end = static_cast<uint16_t>(0x3FFF + (b >> 16 & 0x3FFF));
	m.growing = (b & 31) + 7;
	m.steady = static_cast<uint32_t>(std::max(0, static_cast<int>(b >> 5 & 15) + static_cast<int>(spec.sold_for) * 12 - 96));
	m.declining = (b >> 9 & 127) + 120;

	/* Those that are there at the start have had their year of previews. */
	const int32_t now = std::min(month, (rules::LAST_MODEL_YEAR - start_year) * 12);
	const bool known = m.appears <= 0 ? true : m.appears + rules::PREVIEW_MONTHS <= now;
	if (known && spec.IsSoldIn(climate)) {
		m.stage = ModelStage::ForSale;
		m.age = static_cast<uint32_t>(std::max(0, now - m.appears - (m.appears > 0 ? rules::PREVIEW_MONTHS : 0)));
	}
	m.Update(never_expire || spec.sold_for == 0);
	return m;
}

} // namespace rf
