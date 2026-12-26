/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file aircraft_models.cpp The table of aeroplanes and helicopters. */

#include "vehicle_models.h"

#include <iterator>

namespace rf {

/*
 * Speed, capacity, acceleration, price, running costs and years are those of the aircraft in OpenTTD's
 * src/table/engines.h. Prices are twelve times as high, like all prices. Its own models can fly everywhere,
 * so the ranges are ours.
 */
static constexpr VehicleSpec Plane(const char *name, uint8_t climates, int year, uint32_t lifespan, uint32_t sold_for, double length, double speed, uint32_t passengers, uint32_t mail, int acceleration, int64_t cost, int64_t running, double range)
{
	VehicleSpec spec{name, length, length / 2, length * length * 100, CargoType::Passengers, passengers, 0, 0, 700000 * cost / 256 * 12, Traction::Jet, speed, 600 * running / 16, year, lifespan, sold_for, climates};
	spec.mail = mail;
	/* A quarter of OpenTTD's, because runways are longer here. */
	spec.acceleration = acceleration * 77.0 / 256 * 3.7 / 4;
	spec.range = range;
	return spec;
}

static constexpr VehicleSpec Jet(const char *name, uint8_t climates, int year, uint32_t lifespan, uint32_t sold_for, double length, double speed, uint32_t passengers, uint32_t mail, int acceleration, int64_t cost, int64_t running, double range)
{
	VehicleSpec spec = Plane(name, climates, year, lifespan, sold_for, length, speed, passengers, mail, acceleration, cost, running, range);
	spec.fast = true;
	return spec;
}

static constexpr VehicleSpec Helicopter(const char *name, uint8_t climates, int year, uint32_t lifespan, uint32_t sold_for, double length, double speed, uint32_t passengers, uint32_t mail, int acceleration, int64_t cost, int64_t running, double range)
{
	VehicleSpec spec = Plane(name, climates, year, lifespan, sold_for, length, speed, passengers, mail, acceleration, cost, running, range);
	spec.helicopter = true;
	return spec;
}

const VehicleSpec &GetAircraftSpec(VehicleKind kind)
{
	constexpr uint8_t TOYLAND = ClimateBit(Climate::Toyland), ORDINARY = ClimatesWith(CargoType::Passengers) & ~TOYLAND;
	static constexpr VehicleSpec specs[] = {
		/* Climates, first year, lifespan, years for sale, length, km/h, passengers, mail, acceleration, price, running costs, range in km. */
		Plane("Lapwing", ORDINARY, 1928, 20, 20, 16, 474, 25, 4, 18, 14, 85, 12),
		Plane("Stork", ORDINARY, 1947, 24, 20, 21, 474, 65, 8, 20, 15, 100, 12),
		Jet("Hobby", ORDINARY, 1954, 18, 20, 22, 947, 90, 10, 35, 16, 130, 20),
		Jet("Frigatebird", ORDINARY, 1968, 25, 35, 32, 2317, 100, 20, 50, 75, 250, 0),
		Plane("Pipit", ORDINARY, 1933, 30, 30, 16, 474, 30, 6, 20, 15, 98, 12),
		Jet("Chough", ORDINARY, 1957, 23, 25, 26, 947, 200, 30, 40, 18, 240, 20),
		Plane("Curlew", ORDINARY, 1964, 26, 30, 22, 947, 100, 15, 35, 17, 150, 12),
		Jet("Sandpiper", ORDINARY, 1978, 25, 30, 24, 947, 150, 30, 40, 18, 245, 20),
		Jet("Pelican", ORDINARY, 1970, 20, 30, 27, 947, 220, 40, 40, 19, 192, 20),
		Jet("Condor", ORDINARY, 1989, 25, 30, 27, 947, 230, 25, 40, 20, 190, 0),
		Jet("Jackdaw", ORDINARY, 1962, 22, 25, 22, 947, 95, 10, 35, 16, 135, 20),
		Jet("Dunlin", ORDINARY, 1962, 25, 25, 25, 947, 170, 35, 40, 18, 240, 20),
		Jet("Redshank", ORDINARY, 1966, 22, 25, 22, 947, 110, 15, 40, 17, 155, 20),
		Jet("Crane", ORDINARY, 1967, 25, 30, 30, 947, 300, 50, 40, 30, 253, 0),
		Jet("Gannet", ORDINARY, 1981, 25, 35, 26, 947, 200, 25, 40, 18, 210, 20),
		Jet("Fulmar", ORDINARY, 1981, 25, 30, 28, 947, 240, 25, 40, 19, 220, 20),
		Jet("Cormorant", ORDINARY, 1994, 25, 30, 28, 947, 260, 40, 40, 27, 230, 0),
		Jet("Bittern", ORDINARY, 1969, 20, 30, 28, 947, 240, 35, 40, 25, 225, 20),
		Jet("Shearwater", ORDINARY, 1972, 24, 35, 28, 947, 260, 30, 40, 20, 235, 20),
		Jet("Spoonbill", ORDINARY, 1981, 24, 30, 26, 947, 210, 25, 40, 19, 220, 20),
		Jet("Turnstone", ORDINARY, 1987, 24, 30, 24, 947, 160, 20, 40, 18, 170, 20),
		Jet("Egret", ORDINARY, 1993, 24, 30, 27, 947, 220, 20, 40, 26, 210, 20),
		Plane("Fieldfare", ORDINARY, 1980, 25, 30, 21, 947, 80, 10, 50, 16, 125, 12),
		Plane("Redwing", ORDINARY, 1986, 20, 35, 21, 947, 85, 10, 40, 17, 145, 12),
		Plane("Waxwing", ORDINARY, 2000, 25, 60, 21, 947, 75, 10, 40, 16, 130, 12),
		Plane("Nightjar", ORDINARY, 2017, 22, 30, 21, 947, 85, 10, 40, 16, 149, 12),
		Plane("Bee-eater", ORDINARY, 2021, 22, 30, 21, 947, 65, 18, 40, 17, 170, 12),
		Jet("Hoopoe", ORDINARY, 2026, 22, 50, 22, 947, 110, 25, 40, 18, 210, 20),
		Jet("Ibis", ORDINARY, 2035, 25, 30, 25, 947, 180, 60, 40, 20, 230, 20),
		Jet("Lammergeier", ORDINARY, 2042, 23, 30, 24, 947, 150, 65, 40, 21, 220, 20),
		Jet("Needletail", ORDINARY, 2030, 25, 30, 32, 2317, 85, 45, 40, 19, 160, 16),
		Jet("Bustard", ORDINARY, 2012, 25, 50, 34, 947, 400, 80, 40, 24, 248, 0),
		Jet("Tropicbird", ORDINARY, 2010, 20, 60, 32, 2317, 130, 45, 50, 80, 251, 16),
		Plane("Budgerigar", TOYLAND, 1945, 20, 35, 16, 474, 25, 5, 18, 13, 85, 12),
		Plane("Canary", TOYLAND, 1955, 20, 35, 20, 474, 60, 9, 20, 18, 100, 12),
		Plane("Lovebird", TOYLAND, 1966, 20, 35, 22, 947, 90, 12, 40, 25, 140, 12),
		Jet("Cassowary", TOYLAND, 1978, 20, 99, 26, 947, 200, 40, 40, 32, 220, 20),
		Jet("Roadrunner", TOYLAND, 1985, 20, 99, 32, 2317, 100, 30, 50, 80, 255, 16),
		Helicopter("Hummingbird", ORDINARY, 1957, 20, 40, 14, 320, 40, 15, 20, 15, 81, 6),
		Helicopter("Sunbird", ORDINARY, 1997, 20, 50, 18, 512, 55, 20, 20, 17, 77, 6),
		Helicopter("Hornbill", TOYLAND, 1957, 20, 99, 14, 320, 40, 10, 20, 15, 80, 6),
		{"Mail hold", 0, 0, 0, CargoType::Mail, 0, 0, 0, 0, Traction::None, 0, 0, 0, 0, 0, 0},
	};
	static_assert(std::size(specs) == static_cast<size_t>(VehicleKind::MailHold) + 1 - static_cast<size_t>(FIRST_AIRCRAFT));
	return specs[static_cast<size_t>(kind) - static_cast<size_t>(FIRST_AIRCRAFT)];
}

} // namespace rf
