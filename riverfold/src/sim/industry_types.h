/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file industry_types.h The kinds of industry, and where they may stand. The numbers are those of OpenTTD's src/table/build_industry.h. */

#ifndef RIVERFOLD_SIM_INDUSTRY_TYPES_H
#define RIVERFOLD_SIM_INDUSTRY_TYPES_H

#include "map_settings.h"
#include "vec.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace rf {

/** Saved games hold these numbers, so add new kinds at the end. The Mill is only on the River Bend. */
enum class IndustryKind : uint8_t {
	Farm, Mill, CoalMine, PowerStation, Sawmill, Forest, OilRefinery, OilRig, Factory, SteelMill, OilWells, Bank, IronOreMine,
	/* Only in the arctic climate. */
	FoodPlant, PaperMill, PrintingWorks, GoldMine, GoldBank, ///< This bank only takes gold.
	/* Only in the sub-tropical climate. */
	TropicFarm, FruitPlantation, RubberPlantation, CopperMine, DiamondMine, WaterSupply, TropicFactory, TropicFoodPlant,
	DiamondBank, WaterTower, ///< These stand in towns.
	LumberMill, ///< Cuts trees in the rainforest. Only companies build it.
	/* Only in toyland. */
	CandyflossForest, SweetFactory, BatteryFarm, ColaWells, ToyShop, ToyFactory, PlasticFountains, FizzyDrinkFactory, BubbleGenerator, ToffeeQuarry, SugarMine,
	End
};

constexpr size_t INDUSTRY_KINDS = static_cast<size_t>(IndustryKind::End);

/** Special needs of a kind of industry, like IndustryCheck and IndustryBehaviour in OpenTTD. */
enum class IndustryGround : uint8_t {
	Land,
	MapEdge, ///< Dry land close to the edge of the map.
	Sea,     ///< In water, close to the edge of the map.
	BigTown, ///< In a town with at least placement::BANK_TOWN people, instead of a house.
	Town,    ///< In any town, instead of a house.
	NearTown, ///< Beside the houses of a town.
};

namespace placement {
	constexpr double CONFLICT_DISTANCE = 14 * 16; ///< Between two industries of which one supplies the other, in metres.
	constexpr double EDGE_DISTANCE = 32 * 16;     ///< For refineries and rigs.
	constexpr uint32_t BANK_TOWN = 1200;
	constexpr double NEAR_TOWN = 9 * 16;          ///< Between a shop and a house.
	constexpr double HIGHEST_BUBBLES = 4 * 8;     ///< Bubble generators stand no higher above the sea.
	constexpr int LAST_OIL_WELL_YEAR = 1950;      ///< No new wells open later.
	constexpr int FIRST_OIL_RIG_YEAR = 1960;
}

/** Where and how often a kind of industry appears. */
struct IndustryPlacement {
	std::array<uint8_t, CLIMATES> map_chance;  ///< When a map is made, for each climate. 0: never.
	std::array<uint8_t, CLIMATES> game_chance; ///< During the game. 0: never.
	std::array<IndustryKind, 3> conflicts; ///< Not close to these. IndustryKind::End means none.
	IndustryGround ground;

	bool IsInTown() const { return this->ground == IndustryGround::BigTown || this->ground == IndustryGround::Town; }
};

namespace detail {
	using enum IndustryKind;
	using enum IndustryGround;
	inline constexpr std::array<IndustryPlacement, INDUSTRY_KINDS> INDUSTRY_PLACEMENTS = {{
		{{9, 9, 0}, {2, 4, 0}, {Factory, FoodPlant, Mill}, Land},      // Farm
		{{0, 0, 0}, {0, 0, 0}, {Farm, End, End}, Land},               // Mill
		{{8, 8, 0}, {2, 3, 0}, {PowerStation, End, End}, Land},       // CoalMine
		{{5, 5, 0}, {2, 2, 0}, {CoalMine, End, End}, Land},           // PowerStation
		{{5, 0, 0}, {2, 0, 0}, {Forest, End, End}, Land},             // Sawmill
		{{5, 5, 0}, {3, 4, 0}, {Sawmill, PaperMill, End}, Land},      // Forest
		{{4, 4, 4}, {2, 2, 2}, {OilRig, End, End}, MapEdge},          // OilRefinery
		{{0, 0, 0}, {6, 0, 0}, {OilRefinery, End, End}, Sea},         // OilRig
		{{5, 0, 0}, {2, 0, 0}, {Farm, SteelMill, End}, Land},         // Factory
		{{5, 0, 0}, {2, 0, 0}, {IronOreMine, Factory, End}, Land},    // SteelMill
		{{4, 5, 5}, {0, 5, 3}, {OilRefinery, End, End}, Land},        // OilWells
		{{0, 0, 0}, {7, 0, 0}, {Bank, End, End}, BigTown},            // Bank
		{{5, 0, 0}, {2, 0, 0}, {SteelMill, End, End}, Land},          // IronOreMine
		{{0, 3, 0}, {0, 2, 0}, {Farm, End, End}, Land},               // FoodPlant
		{{0, 5, 0}, {0, 2, 0}, {Forest, PrintingWorks, End}, Land},   // PaperMill
		{{0, 5, 0}, {0, 2, 0}, {PaperMill, End, End}, Land},          // PrintingWorks
		{{0, 4, 0}, {0, 3, 0}, {GoldBank, End, End}, Land},           // GoldMine
		{{0, 6, 0}, {0, 3, 0}, {GoldMine, End, End}, Town},           // GoldBank
		{{0, 0, 2}, {0, 0, 1}, {TropicFoodPlant, End, End}, Land},          // TropicFarm
		{{0, 0, 4}, {0, 0, 2}, {TropicFoodPlant, End, End}, Land},          // FruitPlantation
		{{0, 0, 4}, {0, 0, 3}, {TropicFactory, End, End}, Land},            // RubberPlantation
		{{0, 0, 4}, {0, 0, 3}, {TropicFactory, End, End}, Land},            // CopperMine
		{{0, 0, 4}, {0, 0, 3}, {DiamondBank, End, End}, Land},              // DiamondMine
		{{0, 0, 4}, {0, 0, 3}, {WaterTower, End, End}, Land},               // WaterSupply
		{{0, 0, 4}, {0, 0, 2}, {RubberPlantation, CopperMine, LumberMill}, Land}, // TropicFactory
		{{0, 0, 4}, {0, 0, 2}, {FruitPlantation, TropicFarm, End}, Land},   // TropicFoodPlant
		{{0, 0, 5}, {0, 0, 3}, {DiamondMine, End, End}, Town},              // DiamondBank
		{{0, 0, 8}, {0, 0, 4}, {WaterSupply, End, End}, Town},              // WaterTower
		{{0, 0, 0}, {0, 0, 0}, {TropicFactory, End, End}, Land},            // LumberMill
		{{0, 0, 0, 5}, {0, 0, 0, 3}, {SweetFactory, End, End}, Land},       // CandyflossForest
		{{0, 0, 0, 5}, {0, 0, 0, 3}, {CandyflossForest, ToffeeQuarry, SugarMine}, Land}, // SweetFactory
		{{0, 0, 0, 4}, {0, 0, 0, 3}, {ToyFactory, End, End}, Land},         // BatteryFarm
		{{0, 0, 0, 5}, {0, 0, 0, 3}, {FizzyDrinkFactory, End, End}, Land},  // ColaWells
		{{0, 0, 0, 4}, {0, 0, 0, 3}, {ToyFactory, End, End}, NearTown},     // ToyShop
		{{0, 0, 0, 5}, {0, 0, 0, 3}, {PlasticFountains, BatteryFarm, ToyShop}, Land}, // ToyFactory
		{{0, 0, 0, 5}, {0, 0, 0, 3}, {ToyFactory, End, End}, Land},         // PlasticFountains
		{{0, 0, 0, 4}, {0, 0, 0, 3}, {ColaWells, BubbleGenerator, End}, Land}, // FizzyDrinkFactory
		{{0, 0, 0, 5}, {0, 0, 0, 3}, {FizzyDrinkFactory, End, End}, Land},  // BubbleGenerator
		{{0, 0, 0, 5}, {0, 0, 0, 3}, {SweetFactory, End, End}, Land},       // ToffeeQuarry
		{{0, 0, 0, 4}, {0, 0, 0, 2}, {SweetFactory, End, End}, Land},       // SugarMine
	}};
}

/** Do its trees belong to it? */
constexpr bool IsPlantation(IndustryKind kind) { return kind == IndustryKind::Forest || kind == IndustryKind::FruitPlantation || kind == IndustryKind::RubberPlantation || kind == IndustryKind::CandyflossForest; }

/** Does it have fields around it? */
constexpr bool HasFields(IndustryKind kind) { return kind == IndustryKind::Farm || kind == IndustryKind::TropicFarm; }

constexpr const IndustryPlacement &GetIndustryPlacement(IndustryKind kind) { return detail::INDUSTRY_PLACEMENTS[static_cast<size_t>(kind)]; }

/** How close to the edge a refinery or rig must be, for a map with sides of this length. It grows with the map, as in CheckScaledDistanceFromEdge() of OpenTTD. */
constexpr double IndustryEdgeDistance(double side) { return placement::EDGE_DISTANCE * (side > 4096 ? side / 4096 : 1); }

} // namespace rf

#endif /* RIVERFOLD_SIM_INDUSTRY_TYPES_H */
