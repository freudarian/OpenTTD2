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

void AddPacket(std::vector<CargoPacket> &list, const CargoPacket &packet)
{
	if (packet.amount == 0) return;
	for (CargoPacket &p : list) {
		if (p.cargo != packet.cargo || p.origin != packet.origin || p.periods != packet.periods || p.source != packet.source) continue;
		p.amount += packet.amount;
		return;
	}
	list.push_back(packet);
}

void MovePackets(std::vector<CargoPacket> &from, std::vector<CargoPacket> &to, uint32_t amount)
{
	while (amount > 0 && !from.empty()) {
		CargoPacket part = from.front();
		part.amount = std::min(part.amount, amount);
		amount -= part.amount;
		from.front().amount -= part.amount;
		if (from.front().amount == 0) from.erase(from.begin());
		AddPacket(to, part);
	}
}

int DeservedRating(const StationCargo &cargo)
{
	int rating = 0;
	if (cargo.last_speed > 85) rating += (cargo.last_speed - 85) / 4;

	if (cargo.since_pickup <= 21) rating += 25;
	if (cargo.since_pickup <= 12) rating += 25;
	if (cargo.since_pickup <= 6) rating += 45;
	if (cargo.since_pickup <= 3) rating += 35;

	const uint32_t waiting = cargo.Waiting();
	rating -= 90;
	if (waiting <= 1500) rating += 55;
	if (waiting <= 1000) rating += 35;
	if (waiting <= 600) rating += 10;
	if (waiting <= 300) rating += 20;
	if (waiting <= 100) rating += 10;

	if (cargo.last_age < 3) rating += 10;
	if (cargo.last_age < 2) rating += 10;
	if (cargo.last_age < 1) rating += 13;
	return std::clamp(rating, 0, 255);
}

} // namespace rf
