/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file road_models.cpp The table of buses and trucks. */

#include "road_vehicle.h"

namespace rf {

/** Climates in which there is something of this kind to carry. */
static constexpr uint8_t ClimatesWith(CargoType cargo)
{
	constexpr uint8_t TEMPERATE = 1 << static_cast<uint8_t>(Climate::Temperate), ARCTIC = 1 << static_cast<uint8_t>(Climate::Arctic);
	switch (cargo) {
		case CargoType::IronOre: case CargoType::Steel: case CargoType::Valuables: return TEMPERATE;
		case CargoType::Food: case CargoType::Paper: case CargoType::Gold: return ARCTIC;
		default: return TEMPERATE | ARCTIC;
	}
}

/*
 * Speed, capacity, weight, power, price, running costs and years are those of the road vehicles in OpenTTD's
 * src/table/engines.h. Prices are twelve times as high, like all prices.
 */
static constexpr VehicleSpec RoadVehicleSpec(const char *name, CargoType cargo, int year, uint32_t sold_for, double length, double speed, uint32_t capacity, double tonnes, double horsepower, int64_t cost, int64_t running, uint32_t lifespan = 15)
{
	return {name, length, length * 0.55, tonnes * 1000, cargo, capacity, horsepower * 746, tonnes * 1000 * 9.81 * 0.3, 14000 * cost / 256 * 12, Traction::Diesel, speed, 1600 * running / 256, year, lifespan, sold_for, ClimatesWith(cargo)};
}

/** Three generations of trucks for one cargo. */
#define TRUCKS(first, second, third, cargo, load1, load2, load3, cost1, cost2, cost3, year2, year3) \
	RoadVehicleSpec(first, cargo, 1935, 55, 7.5, 48, load1, 9.5, 120, cost1, 90), \
	RoadVehicleSpec(second, cargo, year2, 55, 9, 88, load2, 12, 220, cost2, 168), \
	RoadVehicleSpec(third, cargo, year3, 85, 10.5, 112, load3, 17.25, 450, cost3, 240)

const VehicleSpec &GetRoadVehicleSpec(VehicleKind kind)
{
	static constexpr VehicleSpec specs[] = {
		RoadVehicleSpec("Robin bus", CargoType::Passengers, 1929, 40, 8.5, 56, 31, 10.5, 90, 120, 91, 12),
		RoadVehicleSpec("Linnet bus", CargoType::Passengers, 1964, 30, 10, 88, 35, 15, 120, 140, 128),
		RoadVehicleSpec("Starling bus", CargoType::Passengers, 1986, 40, 11, 112, 37, 17.5, 150, 150, 178),
		RoadVehicleSpec("Oriole coach", CargoType::Passengers, 2008, 80, 12, 127, 40, 25, 250, 160, 240),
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
	};
	constexpr size_t FIRST = static_cast<size_t>(FIRST_ROAD_KIND);
	static_assert(std::size(specs) == static_cast<size_t>(FIRST_ARCTIC_KIND) - FIRST);
	return specs[static_cast<size_t>(kind) - FIRST];
}

bool IsRoadVehicle(VehicleKind kind) { return kind >= FIRST_ROAD_KIND && kind < FIRST_ARCTIC_KIND; }

} // namespace rf
