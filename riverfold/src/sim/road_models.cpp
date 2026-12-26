/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file road_models.cpp The table of buses and trucks. */

#include "road_vehicle.h"

namespace rf {

/*
 * Speed, capacity, weight, power, price, running costs and years are those of the road vehicles in OpenTTD's
 * src/table/engines.h. Prices are twelve times as high, like all prices.
 */
static constexpr VehicleSpec RoadVehicleSpec(const char *name, CargoType cargo, int year, uint32_t sold_for, double length, double speed, uint32_t capacity, double tonnes, double horsepower, int64_t cost, int64_t running, uint32_t lifespan = 15)
{
	return {name, length, length * 0.55, tonnes * 1000, cargo, capacity, horsepower * 746, tonnes * 1000 * 9.81 * 0.3, 14000 * cost / 256 * 12, Traction::Diesel, speed, 1600 * running / 256, year, lifespan, sold_for, ClimatesWith(cargo)};
}

/** Toyland has its own buses. */
static constexpr VehicleSpec BusSpec(const char *name, uint8_t climates, int year, uint32_t sold_for, double length, double speed, uint32_t capacity, double tonnes, double horsepower, int64_t cost, int64_t running, uint32_t lifespan = 15)
{
	VehicleSpec spec = RoadVehicleSpec(name, CargoType::Passengers, year, sold_for, length, speed, capacity, tonnes, horsepower, cost, running, lifespan);
	spec.climates = climates;
	return spec;
}

/** Trams are longer than buses, and run on tracks in the road. OpenTTD has no models of its own, so the values are ours. */
static constexpr VehicleSpec TramSpec(const char *name, int year, uint8_t parts, double length, double speed, uint32_t capacity, double tonnes, double horsepower, int64_t cost, int64_t running)
{
	VehicleSpec spec = RoadVehicleSpec(name, CargoType::Passengers, year, 50, length, speed, capacity, tonnes, horsepower, cost, running, 25);
	spec.tram = true;
	spec.parts = parts;
	spec.bogie_spacing = length / parts * 0.55;
	return spec;
}

/** Three generations of trucks for one cargo. */
#define TRUCKS(first, second, third, cargo, load1, load2, load3, cost1, cost2, cost3, year2, year3) \
	RoadVehicleSpec(first, cargo, 1935, 55, 7.5, 48, load1, 9.5, 120, cost1, 90), \
	RoadVehicleSpec(second, cargo, year2, 55, 9, 88, load2, 12, 220, cost2, 168), \
	RoadVehicleSpec(third, cargo, year3, 85, 10.5, 112, load3, 17.25, 450, cost3, 240)

const VehicleSpec &GetRoadVehicleSpec(VehicleKind kind)
{
	constexpr uint8_t TOYLAND = ClimateBit(Climate::Toyland), ORDINARY = ClimatesWith(CargoType::Passengers) & ~TOYLAND;
	static constexpr VehicleSpec specs[] = {
		BusSpec("Robin bus", ORDINARY, 1929, 40, 8.5, 56, 31, 10.5, 90, 120, 91, 12),
		BusSpec("Linnet bus", ORDINARY, 1964, 30, 10, 88, 35, 15, 120, 140, 128),
		BusSpec("Starling bus", ORDINARY, 1986, 40, 11, 112, 37, 17.5, 150, 150, 178),
		BusSpec("Oriole coach", ORDINARY, 2008, 80, 12, 127, 40, 25, 250, 160, 240),
		TRUCKS("Badger coal truck", "Marten coal truck", "Otter coal truck", CargoType::Coal, 20, 25, 28, 108, 128, 138, 1975, 2013),
		TRUCKS("Badger mail truck", "Marten mail truck", "Otter mail truck", CargoType::Mail, 22, 28, 30, 115, 135, 145, 1979, 2018),
		TRUCKS("Badger oil truck", "Marten oil truck", "Otter oil truck", CargoType::Oil, 21, 25, 27, 110, 140, 150, 1973, 2005),
		TRUCKS("Badger livestock truck", "Marten livestock truck", "Otter livestock truck", CargoType::Livestock, 14, 16, 18, 105, 130, 140, 1980, 2022),
		TRUCKS("Badger goods truck", "Marten goods truck", "Otter goods truck", CargoType::Goods, 14, 16, 18, 107, 130, 140, 1974, 2005),
		TRUCKS("Badger grain truck", "Marten grain truck", "Otter grain truck", CargoType::Grain, 20, 25, 30, 114, 133, 143, 1978, 2010),
		TRUCKS("Badger timber truck", "Marten timber truck", "Otter timber truck", CargoType::Wood, 20, 22, 24, 118, 137, 147, 1974, 2017),
		TRUCKS("Badger ore truck", "Marten ore truck", "Otter ore truck", CargoType::IronOre, 22, 25, 27, 121, 140, 150, 1977, 2011),
		TRUCKS("Badger steel truck", "Marten steel truck", "Otter steel truck", CargoType::Steel, 15, 18, 20, 112, 135, 145, 1978, 2007),
		TRUCKS("Badger armoured truck", "Marten armoured truck", "Otter armoured truck", CargoType::Valuables, 12, 15, 16, 145, 170, 180, 1981, 2012),
		TRUCKS("Badger food truck", "Marten food truck", "Otter food truck", CargoType::Food, 17, 20, 22, 112, 134, 144, 1971, 2004),
		TRUCKS("Badger paper truck", "Marten paper truck", "Otter paper truck", CargoType::Paper, 15, 18, 20, 112, 135, 145, 1978, 2007),
		/* From GoldTruck1 on. */
		TRUCKS("Badger gold truck", "Marten gold truck", "Otter gold truck", CargoType::Gold, 12, 15, 16, 145, 170, 180, 1981, 2012),
		TRUCKS("Badger maize truck", "Marten maize truck", "Otter maize truck", CargoType::Maize, 20, 25, 30, 114, 133, 143, 1978, 2010),
		TRUCKS("Badger fruit truck", "Marten fruit truck", "Otter fruit truck", CargoType::Fruit, 18, 20, 23, 118, 148, 158, 1978, 2012),
		TRUCKS("Badger rubber truck", "Marten rubber truck", "Otter rubber truck", CargoType::Rubber, 17, 19, 22, 117, 147, 157, 1976, 2010),
		TRUCKS("Badger copper ore truck", "Marten copper ore truck", "Otter copper ore truck", CargoType::CopperOre, 22, 25, 27, 121, 140, 150, 1977, 2011),
		TRUCKS("Badger diamond truck", "Marten diamond truck", "Otter diamond truck", CargoType::Diamonds, 12, 15, 16, 145, 170, 180, 1981, 2012),
		TRUCKS("Badger water tanker", "Marten water tanker", "Otter water tanker", CargoType::Water, 21, 25, 27, 111, 141, 151, 1977, 2011),
		BusSpec("Duckling bus", TOYLAND, 1945, 40, 8.5, 56, 30, 10.5, 90, 120, 91),
		BusSpec("Gosling bus", TOYLAND, 1972, 40, 10, 96, 35, 15, 150, 140, 171),
		BusSpec("Cygnet bus", TOYLAND, 2010, 80, 11.5, 120, 38, 22.5, 250, 160, 240),
		TRUCKS("Badger sugar truck", "Marten sugar truck", "Otter sugar truck", CargoType::Sugar, 17, 19, 22, 117, 147, 157, 1974, 2011),
		TRUCKS("Badger cola tanker", "Marten cola tanker", "Otter cola tanker", CargoType::Cola, 17, 19, 22, 117, 147, 157, 1975, 2012),
		TRUCKS("Badger candyfloss truck", "Marten candyfloss truck", "Otter candyfloss truck", CargoType::Candyfloss, 17, 19, 22, 117, 147, 157, 1976, 2013),
		TRUCKS("Badger toffee truck", "Marten toffee truck", "Otter toffee truck", CargoType::Toffee, 17, 19, 22, 117, 147, 157, 1977, 2014),
		TRUCKS("Badger toy truck", "Marten toy truck", "Otter toy truck", CargoType::Toys, 17, 19, 22, 117, 147, 157, 1978, 2015),
		TRUCKS("Badger sweets truck", "Marten sweets truck", "Otter sweets truck", CargoType::Candy, 17, 19, 22, 117, 147, 157, 1979, 2016),
		TRUCKS("Badger battery truck", "Marten battery truck", "Otter battery truck", CargoType::Batteries, 17, 19, 22, 117, 147, 157, 1974, 2017),
		TRUCKS("Badger fizzy drink truck", "Marten fizzy drink truck", "Otter fizzy drink truck", CargoType::FizzyDrinks, 17, 19, 22, 117, 147, 157, 1975, 2018),
		TRUCKS("Badger plastic truck", "Marten plastic truck", "Otter plastic truck", CargoType::Plastic, 17, 19, 22, 117, 147, 157, 1976, 2010),
		TRUCKS("Badger bubble truck", "Marten bubble truck", "Otter bubble truck", CargoType::Bubbles, 17, 19, 22, 117, 147, 157, 1977, 2010),
		TramSpec("Wagtail tram", 1925, 1, 12, 48, 50, 14, 100, 170, 110),
		TramSpec("Kingfisher tram", 1960, 2, 18, 72, 90, 24, 260, 240, 190),
		TramSpec("Avocet tram", 1992, 3, 27, 88, 150, 38, 600, 330, 300),
	};
	constexpr size_t FIRST = static_cast<size_t>(FIRST_ROAD_KIND), LATER = static_cast<size_t>(FIRST_LATER_TRUCK);
	constexpr size_t COUNT = static_cast<size_t>(AFTER_ROAD_KINDS) - FIRST;
	static_assert(std::size(specs) == COUNT + static_cast<size_t>(LAST_LATER_TRUCK) + 1 - LATER);
	const size_t index = static_cast<size_t>(kind);
	return specs[kind < AFTER_ROAD_KINDS ? index - FIRST : index - LATER + COUNT];
}

bool IsRoadVehicle(VehicleKind kind) { return (kind >= FIRST_ROAD_KIND && kind < AFTER_ROAD_KINDS) || (kind >= FIRST_LATER_TRUCK && kind <= LAST_LATER_TRUCK); }

} // namespace rf
