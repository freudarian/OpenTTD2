/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file cargo.h The kinds of cargo, as in OpenTTD's src/cargotype.h and src/table/cargo_const.h. */

#ifndef RIVERFOLD_SIM_CARGO_H
#define RIVERFOLD_SIM_CARGO_H

#include "cargo_income.h"

#include <array>
#include <string>
#include <vector>

namespace rf {

/** Saved games hold these numbers, so add new kinds at the end. */
enum class CargoType : uint8_t {
	Passengers, Coal, Mail, Oil, Livestock, Goods, Grain, Wood, IronOre, Steel, Valuables, Food, Paper, Gold, Maize, Fruit, Rubber, CopperOre, Diamonds, Water,
	/* Only in toyland. */
	Sugar, Toys, Batteries, Candy, Toffee, Cola, Candyfloss, Bubbles, Plastic, FizzyDrinks,
	End
};

constexpr size_t CARGO_TYPES = static_cast<size_t>(CargoType::End);

/** What delivering a cargo does for a town, like TownAcceptanceEffect in OpenTTD. */
enum class TownEffect : uint8_t { None, Passengers, Mail, Goods, Food, Water };

struct CargoSpec {
	const char *name;     ///< Lower case, as in "grain".
	const char *quantity; ///< What follows a number, as in "t of grain".
	const char *single;   ///< The same for the number 1.
	uint32_t weight;      ///< Of one unit, in sixteenths of a tonne.
	CargoTerms terms;     ///< Payment.
	bool freight;
	TownEffect effect;
	std::array<float, 3> colour; ///< For graphs and loads.
};

const CargoSpec &GetCargoSpec(CargoType cargo);

/** Units that fit in the place of one unit of most kinds of cargo, as the multiplier in OpenTTD's src/table/cargo_const.h. */
constexpr uint32_t CargoPerPlace(CargoType cargo)
{
	return cargo == CargoType::Passengers ? 4 : cargo == CargoType::Mail || cargo == CargoType::Goods || cargo == CargoType::Candy ? 2 : 1;
}

/** An amount in words, such as "120 t of grain". */
std::string CargoText(CargoType cargo, uint32_t amount);

/** An amount for each kind of cargo. */
struct CargoAmounts {
	std::array<uint32_t, CARGO_TYPES> amounts{};

	uint32_t &operator[](CargoType cargo) { return this->amounts[static_cast<size_t>(cargo)]; }
	uint32_t operator[](CargoType cargo) const { return this->amounts[static_cast<size_t>(cargo)]; }
	uint32_t Total() const;
};

/** Who made the cargo, like SourceType in OpenTTD. */
enum class SourceKind : uint8_t { None, Industry, Town, Headquarters };

struct CargoSource {
	SourceKind kind = SourceKind::None;
	uint32_t index = 0;

	bool operator==(const CargoSource &) const = default;
};

/** Cargo of one kind that was loaded at one station in one ageing period, like CargoPacket in OpenTTD. */
struct CargoPacket {
	CargoType cargo = CargoType::Grain;
	uint32_t amount = 0;
	uint32_t origin = 0;  ///< Station where it first came aboard.
	Vec2 origin_pos;      ///< Kept, because the station may be gone when the cargo arrives.
	uint32_t periods = 0; ///< Time in transit.
	CargoSource source;
	int64_t earned = 0;   ///< Money that earlier trains count as theirs, because they brought it part of the way.
};

/** Take some units out of a packet. */
CargoPacket TakeCargo(CargoPacket &from, uint32_t amount);

uint32_t CountCargo(const std::vector<CargoPacket> &packets);

/** Add cargo, together with cargo of the same kind, origin and age. */
void AddPacket(std::vector<CargoPacket> &list, const CargoPacket &packet);

/** Take cargo from the front of a list and add it to another. */
void MovePackets(std::vector<CargoPacket> &from, std::vector<CargoPacket> &to, uint32_t amount);

constexpr uint8_t INITIAL_RATING = 175; ///< Of 255, as in OpenTTD.

/** One kind of cargo at a station, like GoodsEntry in OpenTTD. */
struct StationCargo {
	bool rated = false;          ///< Has a vehicle tried to load it? Before that, nobody brings it here.
	uint8_t rating = INITIAL_RATING;
	uint8_t since_pickup = 255;  ///< Periods since the last vehicle that could load it.
	uint8_t last_speed = 0;      ///< km/h of that vehicle.
	uint8_t last_age = 255;      ///< Years of that vehicle.
	uint32_t crowd = 0;          ///< Half of what waited after the last period, or 0 when some of it was lost. OpenTTD calls this max_waiting_cargo.
	uint8_t fraction = 0;        ///< Part of a unit that is on its way, in 256ths.
	std::vector<CargoPacket> packets;

	uint32_t Waiting() const { return CountCargo(this->packets); }
};

/**
 * Rating that the service of the last period deserves. The real rating moves towards it in small steps.
 * @param by_ship A ship loaded here last. People wait four times as long for those.
 */
int DeservedRating(const StationCargo &cargo, bool by_ship = false);

} // namespace rf

#endif /* RIVERFOLD_SIM_CARGO_H */
