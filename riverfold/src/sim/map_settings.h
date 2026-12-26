/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file map_settings.h What a player can choose for a new map. The choices follow the world generation settings of OpenTTD. */

#ifndef RIVERFOLD_SIM_MAP_SETTINGS_H
#define RIVERFOLD_SIM_MAP_SETTINGS_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rf {

/** Kind of land. OpenTTD: landscape. */
enum class Climate : uint8_t { Temperate, Arctic, Tropic, Toyland, End };
constexpr size_t CLIMATES = static_cast<size_t>(Climate::End);
/** Height of the highest hills. OpenTTD: terrain type. */
enum class TerrainType : uint8_t { VeryFlat, Flat, Hilly, Mountainous, Alpine, Custom, End };
/** Steepness of the land. OpenTTD: smoothness. */
enum class Roughness : uint8_t { VerySmooth, Smooth, Rough, VeryRough, End };
/** Is most of the land low or high? OpenTTD: average height. Auto is Plateaus in the arctic climate, Lowlands in the sub-tropical one, and otherwise Normal. */
enum class LandShape : uint8_t { Normal, Lowlands, Plateaus, Auto, End };
/** How much of the map is sea? */
enum class SeaLevel : uint8_t { VeryLow, Low, Medium, High, Custom, End };
enum class RiverAmount : uint8_t { None, Few, Medium, Many, End };
enum class TownAmount : uint8_t { VeryLow, Low, Normal, High, Custom, End };
enum class IndustryAmount : uint8_t { None, Minimal, VeryLow, Low, Normal, High, Custom, End };
enum class TreeAmount : uint8_t { None, Few, Normal, Many, End };

/** How the land is made. OpenTTD: land generator, and the flat land of its scenario editor. */
enum class LandMaker : uint8_t { Regions, Original, Flat, End };

/** A town that the player wants at a place, from UseTownList(). */
struct ListedTown {
	std::string name;
	double x = 0, z = 0; ///< Metres.
	uint32_t people = 0; ///< It grows to at least so many, if there is room.
	bool city = false;

	bool operator==(const ListedTown &) const = default;
};

/** Sides of the map with sea behind them. */
enum MapSide : uint8_t { SIDE_WEST = 1, SIDE_EAST = 2, SIDE_SOUTH = 4, SIDE_NORTH = 8, SIDES_RANDOM = 16 };

/** Settings of a new map. Together with the size and the number of the land, they fix every place on it. */
struct MapSettings {
	TerrainType terrain = TerrainType::Hilly;
	uint8_t highest_level = 30;           ///< From 2 to 100 times 8 m, only for TerrainType::Custom.
	Roughness roughness = Roughness::Smooth;
	LandShape shape = LandShape::Auto;
	uint8_t variety = 3;                  ///< From 0 to 5. With more, regions differ more: lakes, lowland, hills and mountains.
	SeaLevel sea = SeaLevel::Low;
	uint8_t sea_percent = 20;             ///< From 2 to 90, only for SeaLevel::Custom.
	uint8_t sea_sides = SIDES_RANDOM;     ///< Values of MapSide.
	RiverAmount rivers = RiverAmount::Medium;
	uint8_t river_length = 16;            ///< Shortest river, from 2 to 255 times 16 m. One in ten is at least four times as long.
	uint8_t river_bends = 5;              ///< From 1 to 255: straight or winding. OpenTTD: river route random.
	bool wetlands = true;                 ///< Two in three larger lakes are shallow, with pools between rough land and trees.
	TownAmount towns = TownAmount::Normal;
	uint16_t town_number = 20;            ///< From 1 to 5000, only for TownAmount::Custom.
	uint8_t city_share = 4;               ///< One in so many towns is a city. 0 means no cities.
	uint8_t city_size = 2;                ///< From 1 to 10. OpenTTD: initial city size multiplier.
	uint8_t town_distance = 20;           ///< Smallest distance between two towns, from 10 to 200 times 16 m.
	uint8_t town_names = 0;               ///< Style of the names, see town_names.h.
	IndustryAmount industries = IndustryAmount::Normal;
	uint16_t industry_number = 40;        ///< From 1 to 10000, only for IndustryAmount::Custom.
	TreeAmount trees = TreeAmount::Normal;
	Climate climate = Climate::Temperate;
	uint8_t snow_percent = 40;            ///< Part of the land with snow, from 0 to 100, only for Climate::Arctic.
	uint8_t desert_percent = 50;          ///< Part of the land that is desert, from 0 to 100, only for Climate::Tropic.

	/**
	 * Hills from a picture instead of noise, from UsePicture(). 0 is sea, and 65535 as high as "terrain" says.
	 * One value for each of PICTURE_POINTS in a km, and one more on the last edge. The first row is the south. Empty without a picture.
	 */
	std::vector<uint16_t> picture;
	static constexpr int PICTURE_POINTS = 32;

	LandMaker land = LandMaker::Regions;  ///< Not used with a picture.
	uint8_t flat_level = 1;               ///< Height from 1 to 15 times 8 m, only for LandMaker::Flat.
	uint8_t refinery_distance = 32;       ///< Refineries and rigs stand so close to the edge, from 12 to 128 times 16 m. Larger maps scale it.
	std::vector<ListedTown> town_list;    ///< When there are any, the map has these towns and no others.
	static constexpr size_t MOST_LISTED_TOWNS = 5000;

	/** Number of the rules that the map follows, as in MapPlan::VERSION. A saved game holds it before the other settings. */
	static constexpr uint32_t NEWEST_RULES = 1006;
	uint32_t rules = NEWEST_RULES;

	/** What the settings that an older map does not have stood for. */
	static MapSettings ForOlderMap(uint32_t version)
	{
		MapSettings s;
		s.rules = version;
		if (version < 1005) s.wetlands = false;
		return s;
	}

	bool operator==(const MapSettings &) const = default;
	/** Are all values in their range? A damaged save may not reach the generator. */
	bool IsValid() const;

	/**
	 * Call a function with each value in a fixed order, to save them and to send them to other players.
	 * @param version Of the land, as in MapPlan::VERSION. Older ones have fewer values.
	 */
	template <typename Tself, typename Tfunc>
	static void ForEach(Tself &s, uint32_t version, Tfunc func)
	{
		func(s.terrain); func(s.highest_level); func(s.roughness); func(s.shape); func(s.variety);
		func(s.sea); func(s.sea_percent); func(s.sea_sides); func(s.rivers);
		func(s.towns); func(s.town_number); func(s.city_share); func(s.city_size); func(s.town_distance); func(s.town_names);
		func(s.industries); func(s.industry_number); func(s.trees);
		if (version >= 1002) { func(s.climate); func(s.snow_percent); }
		if (version >= 1003) func(s.desert_percent);
		if (version >= 1004) func(s.picture);
		if (version >= 1005) { func(s.river_length); func(s.river_bends); func(s.wetlands); }
		if (version >= 1006) { func(s.land); func(s.flat_level); func(s.refinery_distance); func(s.town_list); }
	}
};

} // namespace rf

#endif /* RIVERFOLD_SIM_MAP_SETTINGS_H */
