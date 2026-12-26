/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/**
 * @file cargo.cpp The kinds of cargo.
 * The table is that of OpenTTD's src/table/cargo_const.h, and the rating is that of UpdateStationRating() in its src/station_cmd.cpp.
 */

#include "cargo.h"

#include <algorithm>

namespace rf {

const CargoSpec &GetCargoSpec(CargoType cargo)
{
	static const CargoSpec specs[] = {
		{"passengers", "passengers", "passenger", 1, {3185, {0, 24}}, false, TownEffect::Passengers, {0.20f, 0.35f, 0.75f}},
		{"coal", "t of coal", "t of coal", 16, {5916, {7, 255}}, true, TownEffect::None, {0.03f, 0.03f, 0.035f}},
		{"mail", "bags of mail", "bag of mail", 4, {4550, {20, 90}}, false, TownEffect::Mail, {0.60f, 0.52f, 0.38f}},
		{"oil", "thousand litres of oil", "thousand litres of oil", 16, {4437, {25, 255}}, true, TownEffect::None, {0.05f, 0.04f, 0.03f}},
		{"livestock", "head of livestock", "head of livestock", 3, {4322, {4, 18}}, true, TownEffect::None, {0.45f, 0.30f, 0.20f}},
		{"goods", "crates of goods", "crate of goods", 8, {6144, {5, 28}}, true, TownEffect::Goods, {0.48f, 0.30f, 0.14f}},
		{"grain", "t of grain", "t of grain", 16, {4778, {4, 40}}, true, TownEffect::None, {0.55f, 0.37f, 0.12f}},
		{"wood", "t of wood", "t of wood", 16, {5005, {15, 255}}, true, TownEffect::None, {0.32f, 0.18f, 0.08f}},
		{"iron ore", "t of iron ore", "t of iron ore", 16, {5120, {9, 255}}, true, TownEffect::None, {0.35f, 0.14f, 0.08f}},
		{"steel", "t of steel", "t of steel", 16, {5688, {7, 255}}, true, TownEffect::None, {0.40f, 0.43f, 0.47f}},
		{"valuables", "bags of valuables", "bag of valuables", 2, {7509, {1, 32}}, true, TownEffect::None, {0.75f, 0.58f, 0.15f}},
		{"food", "t of food", "t of food", 16, {5688, {0, 30}}, true, TownEffect::Food, {0.72f, 0.62f, 0.45f}},
		{"paper", "t of paper", "t of paper", 16, {5461, {7, 60}}, true, TownEffect::None, {0.80f, 0.80f, 0.76f}},
		{"gold", "bags of gold", "bag of gold", 8, {5802, {10, 40}}, true, TownEffect::None, {0.85f, 0.65f, 0.13f}},
		{"maize", "t of maize", "t of maize", 16, {4322, {4, 40}}, true, TownEffect::None, {0.80f, 0.62f, 0.16f}},
		{"fruit", "t of fruit", "t of fruit", 16, {4209, {0, 15}}, true, TownEffect::None, {0.78f, 0.28f, 0.12f}},
		{"rubber", "thousand litres of rubber", "thousand litres of rubber", 16, {4437, {2, 20}}, true, TownEffect::None, {0.88f, 0.86f, 0.80f}},
		{"copper ore", "t of copper ore", "t of copper ore", 16, {4892, {12, 255}}, true, TownEffect::None, {0.25f, 0.45f, 0.38f}},
		{"diamonds", "bags of diamonds", "bag of diamonds", 2, {5802, {10, 255}}, true, TownEffect::None, {0.70f, 0.85f, 0.92f}},
		{"water", "thousand litres of water", "thousand litres of water", 16, {4664, {20, 80}}, true, TownEffect::Water, {0.25f, 0.50f, 0.75f}},
		{"sugar", "t of sugar", "t of sugar", 16, {4437, {20, 255}}, true, TownEffect::None, {0.93f, 0.93f, 0.95f}},
		{"toys", "toys", "toy", 2, {5574, {25, 255}}, true, TownEffect::None, {0.80f, 0.12f, 0.16f}},
		{"batteries", "batteries", "battery", 4, {4322, {2, 30}}, true, TownEffect::None, {0.20f, 0.60f, 0.25f}},
		{"sweets", "bags of sweets", "bag of sweets", 5, {6144, {8, 40}}, true, TownEffect::Goods, {0.85f, 0.35f, 0.65f}},
		{"toffee", "t of toffee", "t of toffee", 16, {4778, {14, 60}}, true, TownEffect::None, {0.62f, 0.34f, 0.10f}},
		{"cola", "thousand litres of cola", "thousand litres of cola", 16, {4892, {5, 75}}, true, TownEffect::None, {0.22f, 0.08f, 0.04f}},
		{"candyfloss", "t of candyfloss", "t of candyfloss", 16, {5005, {10, 25}}, true, TownEffect::None, {0.96f, 0.62f, 0.78f}},
		{"bubbles", "bubbles", "bubble", 1, {5077, {20, 80}}, true, TownEffect::None, {0.70f, 0.90f, 0.95f}},
		{"plastic", "thousand litres of plastic", "thousand litres of plastic", 16, {4664, {30, 255}}, true, TownEffect::None, {0.95f, 0.75f, 0.15f}},
		{"fizzy drinks", "fizzy drinks", "fizzy drink", 2, {6250, {30, 50}}, true, TownEffect::Food, {0.95f, 0.50f, 0.10f}},
	};
	static_assert(std::size(specs) == CARGO_TYPES);
	return specs[static_cast<size_t>(cargo)];
}

std::string CargoText(CargoType cargo, uint32_t amount)
{
	const CargoSpec &spec = GetCargoSpec(cargo);
	return std::to_string(amount) + " " + (amount == 1 ? spec.single : spec.quantity);
}

uint32_t CargoAmounts::Total() const
{
	uint32_t total = 0;
	for (uint32_t amount : this->amounts) total += amount;
	return total;
}

uint32_t CountCargo(const std::vector<CargoPacket> &packets)
{
	uint32_t amount = 0;
	for (const CargoPacket &p : packets) amount += p.amount;
	return amount;
}

CargoPacket TakeCargo(CargoPacket &from, uint32_t amount)
{
	CargoPacket part = from;
	part.amount = std::min(from.amount, amount);
	part.earned = from.amount == 0 ? 0 : from.earned * part.amount / from.amount;
	from.amount -= part.amount;
	from.earned -= part.earned;
	return part;
}

void AddPacket(std::vector<CargoPacket> &list, const CargoPacket &packet)
{
	if (packet.amount == 0) return;
	for (CargoPacket &p : list) {
		if (p.cargo != packet.cargo || p.origin != packet.origin || p.periods != packet.periods || p.source != packet.source) continue;
		p.amount += packet.amount;
		p.earned += packet.earned;
		return;
	}
	list.push_back(packet);
}

void MovePackets(std::vector<CargoPacket> &from, std::vector<CargoPacket> &to, uint32_t amount)
{
	while (amount > 0 && !from.empty()) {
		const CargoPacket part = TakeCargo(from.front(), amount);
		amount -= part.amount;
		if (from.front().amount == 0) from.erase(from.begin());
		AddPacket(to, part);
	}
}

int DeservedRating(const StationCargo &cargo, bool by_ship)
{
	const int waited = by_ship ? cargo.since_pickup / 4 : cargo.since_pickup;
	int rating = 0;
	if (cargo.last_speed > 85) rating += (cargo.last_speed - 85) / 4;

	if (waited <= 21) rating += 25;
	if (waited <= 12) rating += 25;
	if (waited <= 6) rating += 45;
	if (waited <= 3) rating += 35;

	rating -= 90;
	if (cargo.crowd <= 1500) rating += 55;
	if (cargo.crowd <= 1000) rating += 35;
	if (cargo.crowd <= 600) rating += 10;
	if (cargo.crowd <= 300) rating += 20;
	if (cargo.crowd <= 100) rating += 10;

	if (cargo.last_age < 3) rating += 10;
	if (cargo.last_age < 2) rating += 10;
	if (cargo.last_age < 1) rating += 13;
	return std::clamp(rating, 0, 255);
}

} // namespace rf
