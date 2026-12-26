/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file fingerprints.cpp Plays some games by rote and prints a fingerprint of each world. tools/compare-compilers.sh does this with two compilers. */

#include <cstdio>

#include "net/protocol.h"
#include "sim/dice.h"
#include "sim/town_builder.h"

using namespace rf;

/** Towns and industries for some years, while somebody does all kinds of things without a plan. */
static void Play(uint32_t seed, Climate climate, int steps)
{
	MapSettings map;
	map.climate = climate;
	World w(seed, GameMode::Company, {4, 4}, map);
	w.FoundTowns(PlaceTowns(w));
	w.Execute(ChangeSetting{SettingID::InfiniteMoney, 1}, FIRST_COMPANY);
	w.Execute(ChangeSetting{SettingID::Disasters, 1}, FIRST_COMPANY);
	/* Airports with aircraft, because chance alone does not make them. */
	std::vector<FacilityID> airports;
	for (double z = 400; z < 3800 && airports.size() < 3; z += 300) {
		for (double x = 400; x < 3800 && airports.size() < 3; x += 300) {
			FacilityDraft draft;
			draft.kind = FacilityKind::Airport;
			draft.pos = {x, z};
			const CommandResult built = w.Execute(BuildFacility{draft}, FIRST_COMPANY);
			if (built.Succeeded()) airports.push_back(built.id);
		}
	}
	for (size_t i = 0; i < airports.size() * 3; i++) {
		const CommandResult bought = w.Execute(BuyAircraft{airports[i % airports.size()], VehicleKind::Stork}, FIRST_COMPANY);
		if (!bought.Succeeded()) continue;
		w.Execute(SetOrders{bought.id, {{airports[i % airports.size()]}, {airports[(i + 1) % airports.size()]}}}, FIRST_COMPANY);
		w.Execute(SetTrainRunning{bought.id, true}, FIRST_COMPANY);
	}
	Dice dice(seed);
	size_t done = 0;
	for (int step = 1; step <= steps; step++) {
		net::Bytes data(110);
		const double zeros = dice.Next();
		for (uint8_t &v : data) {
			const double draw = dice.Next();
			const uint32_t small = dice.Pick(16), any = dice.Pick(256);
			v = static_cast<uint8_t>(draw < zeros ? 0 : draw < 0.8 ? small : any);
		}
		data[0] = static_cast<uint8_t>(step % std::variant_size_v<Command>);
		Command command;
		net::ByteReader in(data);
		net::Value(in, command);
		/* Settings would soon make every game a strange one. */
		if (!in.Failed() && !std::holds_alternative<ChangeSetting>(command) && !std::holds_alternative<CloseCompany>(command)) done += w.Execute(command, FIRST_COMPANY).Succeeded();
		w.Tick();
		if (step % (steps / 4) == 0) std::printf("seed %u climate %d step %d: %zu houses, %zu aircraft, %zu commands, %016llx\n", seed, static_cast<int>(climate), step, w.Houses().size(), w.Planes().size(), done, static_cast<unsigned long long>(w.Hash()));
	}
}

int main()
{
	for (int climate = 0; climate < static_cast<int>(Climate::End); climate++) Play(static_cast<uint32_t>(21 + climate), static_cast<Climate>(climate), 24000);
	return 0;
}
