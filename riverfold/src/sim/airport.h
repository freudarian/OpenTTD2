/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file airport.h Kinds of airports, and how aircraft move on and around them. */

#ifndef RIVERFOLD_SIM_AIRPORT_H
#define RIVERFOLD_SIM_AIRPORT_H

#include "vec.h"

#include <array>
#include <cstdint>
#include <span>

namespace rf {

/** Saved games hold these numbers, so add new kinds at the end. */
enum class AirportKind : uint8_t { Country, City, Heliport, Metropolitan, International, Commuter, Helidepot, Intercontinental, Helistation, End };

constexpr size_t AIRPORT_KINDS = static_cast<size_t>(AirportKind::End);

/** What an aircraft wants to do at an airport, like AirportMovementStates in OpenTTD. Saved games hold these numbers. */
enum class AirportGoal : uint8_t {
	Any, ///< In a table: the way for every goal.
	Hangar,
	Stand1, Stand2, Stand3, Stand4, Stand5, Stand6, Helipad1, Helipad2,
	TakeOff,      ///< Go to the runway.
	StartTakeOff, ///< Speed up.
	EndTakeOff,   ///< Off the ground.
	HeliTakeOff,
	Flying,       ///< To the next airport, or in circles around it.
	Landing, EndLanding, HeliLanding, HeliEndLanding,
	Stand7, Stand8, Helipad3,
	End,
	StandGroup = 255, ///< In a table: the blocks that must be free to go to a group of stands.
};

/** Is this a place where aircraft load? */
constexpr bool IsStand(AirportGoal goal) { return (goal >= AirportGoal::Stand1 && goal <= AirportGoal::Helipad2) || (goal >= AirportGoal::Stand7 && goal <= AirportGoal::Helipad3); }

/** How to go to a place of an airport. */
namespace airport_move {
	constexpr uint16_t FAST = 1 << 0;     ///< Not at the speed for taxiing.
	constexpr uint16_t TAKE_OFF = 1 << 1;
	constexpr uint16_t FLY = 1 << 2;      ///< Turn slowly, in the air.
	constexpr uint16_t LAND = 1 << 3;
	constexpr uint16_t EXACT = 1 << 4;    ///< Stop at the place, and turn to its direction.
	constexpr uint16_t BRAKE = 1 << 5;
	constexpr uint16_t RISE = 1 << 6;     ///< A helicopter goes straight up.
	constexpr uint16_t LOWER = 1 << 7;
	constexpr uint16_t HOLD = 1 << 8;     ///< Fly in circles, and lower than usual.
}

/** Parts of an airport that only one aircraft can use, as bits. Several names stand for one bit, because no airport has both. */
namespace block {
	constexpr uint64_t Term1 = 1ull << 0, Term2 = 1ull << 1, Term3 = 1ull << 2, Term4 = 1ull << 3, Term5 = 1ull << 4, Term6 = 1ull << 5;
	constexpr uint64_t Helipad1 = 1ull << 6, Helipad2 = 1ull << 7;
	constexpr uint64_t RunwayInOut = 1ull << 8, RunwayIn = 1ull << 8, AirportBusy = 1ull << 8;
	constexpr uint64_t RunwayOut = 1ull << 9;
	constexpr uint64_t TaxiwayBusy = 1ull << 10, RunwayOut2 = 1ull << 10;
	constexpr uint64_t OutWay = 1ull << 11, InWay = 1ull << 12, AirportEntrance = 1ull << 13;
	constexpr uint64_t TermGroup1 = 1ull << 14, TermGroup2 = 1ull << 15, Hangar2Area = 1ull << 16;
	constexpr uint64_t TermGroup2Enter1 = 1ull << 17, TermGroup2Enter2 = 1ull << 18, TermGroup2Exit1 = 1ull << 19, TermGroup2Exit2 = 1ull << 20;
	constexpr uint64_t PreHelipad = 1ull << 21;
	constexpr uint64_t Term7 = 1ull << 22, Term8 = 1ull << 23, Helipad3 = 1ull << 24;
	constexpr uint64_t Hangar1Area = 1ull << 26, OutWay2 = 1ull << 27, InWay2 = 1ull << 28, RunwayIn2 = 1ull << 29;
	constexpr uint64_t Nothing = 1ull << 30; ///< Such as in a hangar or in the air.
	constexpr uint64_t OutWay3 = 1ull << 31;
	constexpr uint64_t Airship = 1ull << 62; ///< An airship crashed on the runway.
	constexpr uint64_t Closed = 1ull << 63;  ///< Nobody may land.
}

/** Place where aircraft go to. */
struct AirportPlace {
	int16_t x; ///< Along the airport, from its corner, in units of AirportSpec::UNIT.
	int16_t z; ///< Across it.
	uint16_t flags;
	uint8_t turn; ///< Direction to stand in, in eighths of a full turn from the direction of the airport.
};

/** What to do at a place. The first step for a place also says to which block it belongs. */
struct AirportStep {
	uint8_t place;
	AirportGoal goal;
	uint64_t blocks;
	uint8_t next; ///< Place to go to, or a group of stands.
};

/** Properties of a kind of airport. */
struct AirportSpec {
	static constexpr double UNIT = 2;         ///< Metres. OpenTTD counts in sixteenths of a tile.
	static constexpr double TILE = 16 * UNIT; ///< An airport tile is larger than others here, so that aircraft look right on it.

	const char *name;
	int tiles_x, tiles_z;
	int first_year, last_year;
	double reach;         ///< In tiles, as in OpenTTD.
	uint32_t noise;
	uint32_t upkeep;      ///< Part of the costs of large networks.
	bool planes;          ///< Or only helicopters.
	bool short_runway;    ///< Dangerous for fast aircraft.
	uint8_t helipads;     ///< When there are none, helicopters use the stands.
	double pad_height;    ///< Metres above the ground.
	uint8_t hangars;      ///< Their places are the first ones.
	std::array<uint8_t, 2> stands;  ///< In each group.
	std::array<uint8_t, 4> entries; ///< Places to fly to for those that come from -x, +z, +x and -z.
	const char *tiles;    ///< For the looks, along x first: r runway, a apron, s stand, h helipad, H hangar, b building, t tower, d radar, g grass.
	std::span<const AirportPlace> places;
	std::span<const AirportStep> steps;

	/** Half of its size, along its direction and across it. */
	Vec2 HalfSize() const { return {this->tiles_x * TILE / 2, this->tiles_z * TILE / 2}; }
	/** Middle of a place, from the middle of the airport. */
	Vec2 Local(const AirportPlace &p) const { return Vec2{p.x * UNIT, p.z * UNIT} - this->HalfSize(); }
	/** Everything that can be done at a place. */
	std::span<const AirportStep> StepsAt(uint8_t place) const;
};

const AirportSpec &GetAirportSpec(AirportKind kind);

} // namespace rf

#endif /* RIVERFOLD_SIM_AIRPORT_H */
