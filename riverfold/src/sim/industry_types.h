/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file industry_types.h The kinds of industry, and where they may stand. The numbers are those of OpenTTD's src/table/build_industry.h. */

#ifndef RIVERFOLD_SIM_INDUSTRY_TYPES_H
#define RIVERFOLD_SIM_INDUSTRY_TYPES_H

#include "vec.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace rf {

/** Saved games hold these numbers, so add new kinds at the end. The Mill is only on the River Bend. */
enum class IndustryKind : uint8_t {
	Farm, Mill, CoalMine, PowerStation, Sawmill, Forest, OilRefinery, OilRig, Factory, SteelMill, OilWells, Bank, IronOreMine, End
};

constexpr size_t INDUSTRY_KINDS = static_cast<size_t>(IndustryKind::End);

/** Special needs of a kind of industry, like IndustryCheck and IndustryBehaviour in OpenTTD. */
enum class IndustryGround : uint8_t {
	Land,
	MapEdge, ///< Dry land close to the edge of the map.
	Sea,     ///< In water, close to the edge of the map.
	BigTown, ///< In a town with at least placement::BANK_TOWN people.
};

namespace placement {
	constexpr double CONFLICT_DISTANCE = 14 * 16; ///< Between two industries of which one supplies the other, in metres.
	constexpr double EDGE_DISTANCE = 32 * 16;     ///< For refineries and rigs.
	constexpr uint32_t BANK_TOWN = 1200;
	constexpr int LAST_OIL_WELL_YEAR = 1950;      ///< No new wells open later.
	constexpr int FIRST_OIL_RIG_YEAR = 1960;
}

/** Where and how often a kind of industry appears. */
struct IndustryPlacement {
	uint8_t map_chance;  ///< When a map is made. 0: never.
	uint8_t game_chance; ///< During the game. 0: never.
	std::array<IndustryKind, 2> conflicts; ///< Not close to these. IndustryKind::End means none.
	IndustryGround ground;
};

namespace detail {
	using enum IndustryKind;
	using enum IndustryGround;
	inline constexpr std::array<IndustryPlacement, INDUSTRY_KINDS> INDUSTRY_PLACEMENTS = {{
		{9, 2, {Factory, Mill}, Land},          // Farm
		{0, 0, {Farm, End}, Land},              // Mill
		{8, 2, {PowerStation, End}, Land},      // CoalMine
		{5, 2, {CoalMine, End}, Land},          // PowerStation
		{5, 2, {Forest, End}, Land},            // Sawmill
		{5, 3, {Sawmill, End}, Land},           // Forest
		{4, 2, {OilRig, End}, MapEdge},         // OilRefinery
		{0, 6, {OilRefinery, End}, Sea},        // OilRig
		{5, 2, {Farm, SteelMill}, Land},        // Factory
		{5, 2, {IronOreMine, Factory}, Land},   // SteelMill
		{4, 0, {OilRefinery, End}, Land},       // OilWells
		{0, 7, {Bank, End}, BigTown},           // Bank
		{5, 2, {SteelMill, End}, Land},         // IronOreMine
	}};
}

constexpr const IndustryPlacement &GetIndustryPlacement(IndustryKind kind) { return detail::INDUSTRY_PLACEMENTS[static_cast<size_t>(kind)]; }

/** How close to the edge a refinery or rig must be, for a map with sides of this length. It grows with the map, as in CheckScaledDistanceFromEdge() of OpenTTD. */
constexpr double IndustryEdgeDistance(double side) { return placement::EDGE_DISTANCE * (side > 4096 ? side / 4096 : 1); }

} // namespace rf

#endif /* RIVERFOLD_SIM_INDUSTRY_TYPES_H */
