/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ship_models.cpp The table of ships. Adapted from src/table/engines.h of OpenTTD. */

#include "ship.h"

#include <iterator>

namespace rf {

/**
 * @param speed In km/h.
 * @param cost As in the table of OpenTTD: 256 is the full price of a ship.
 */
static constexpr VehicleSpec ShipSpec(const char *name, CargoType cargo, uint8_t climates, int year, uint32_t sold_for, double length, double speed, uint32_t capacity, int64_t cost, int64_t running, uint32_t lifespan = 30)
{
	const double tonnes = length * length * 0.25;
	VehicleSpec spec{name, length, length * 0.5, tonnes * 1000, cargo, capacity, tonnes * 5000, tonnes * 500, 65000 * cost / 256 * 12, year < 1950 ? Traction::Steam : Traction::Diesel, speed, 5600 * running / 256, year, lifespan, sold_for, climates};
	spec.refit = cargo != CargoType::Passengers;
	return spec;
}

const VehicleSpec &GetShipSpec(VehicleKind kind)
{
	constexpr uint8_t TOYLAND = ClimateBit(Climate::Toyland), ORDINARY = ClimatesWith(CargoType::Passengers) & ~TOYLAND;
	static constexpr VehicleSpec specs[] = {
		ShipSpec("Pelican tanker", CargoType::Oil, ORDINARY, 1928, 50, 44, 24, 220, 160, 140),
		ShipSpec("Cormorant tanker", CargoType::Oil, ORDINARY, 1967, 90, 52, 40, 350, 176, 125),
		ShipSpec("Puffin ferry", CargoType::Passengers, ORDINARY, 1926, 55, 32, 32, 100, 96, 90),
		ShipSpec("Gannet ferry", CargoType::Passengers, ORDINARY, 1971, 90, 34, 64, 130, 112, 80),
		ShipSpec("Shearwater hovercraft", CargoType::Passengers, ORDINARY, 1967, 90, 28, 112, 100, 148, 190, 25),
		ShipSpec("Bath Duck ferry", CargoType::Passengers, TOYLAND, 1946, 40, 32, 32, 100, 96, 90),
		ShipSpec("Paper Boat ferry", CargoType::Passengers, TOYLAND, 1976, 90, 34, 64, 130, 112, 80),
		ShipSpec("Gull freighter", CargoType::Goods, ORDINARY, 1927, 55, 42, 24, 160, 128, 150),
		ShipSpec("Fulmar freighter", CargoType::Goods, ORDINARY, 1974, 98, 48, 40, 190, 144, 113),
		ShipSpec("Tub freighter", CargoType::Goods, TOYLAND, 1946, 45, 42, 24, 160, 128, 150),
		ShipSpec("Walrus freighter", CargoType::Goods, TOYLAND, 1981, 90, 48, 40, 190, 144, 113),
	};
	static_assert(std::size(specs) == static_cast<size_t>(LAST_SHIP) + 1 - static_cast<size_t>(FIRST_SHIP));
	return specs[static_cast<size_t>(kind) - static_cast<size_t>(FIRST_SHIP)];
}

static bool IsLiquid(CargoType cargo)
{
	return cargo == CargoType::Oil || cargo == CargoType::Water || cargo == CargoType::Rubber || cargo == CargoType::Cola || cargo == CargoType::Plastic;
}

/** The cargo classes of the standard ships in src/newgrf.cpp of OpenTTD. */
bool CanRefit(VehicleKind kind, CargoType cargo, Climate climate)
{
	if (!IsShip(kind) || cargo >= CargoType::End) return false;
	const VehicleSpec &spec = GetVehicleSpec(kind);
	if (cargo == spec.cargo) return true;
	if (!spec.refit || cargo == CargoType::Passengers || (ClimatesWith(cargo) & ClimateBit(climate)) == 0) return false;
	/* Tankers are for liquids, and other ships for the rest. Toyland has no tankers. */
	return climate == Climate::Toyland || (spec.cargo == CargoType::Oil) == IsLiquid(cargo);
}

} // namespace rf
