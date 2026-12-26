/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town.h Towns that build their own streets and houses, as in OpenTTD's src/town_cmd.cpp. */

#ifndef RIVERFOLD_SIM_TOWN_H
#define RIVERFOLD_SIM_TOWN_H

#include "economy.h"
#include "road.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace rf {

namespace rules {
	constexpr uint32_t TOWN_GROWTH_TICKS = 38;     ///< Unit of the growth rate. The same part of a month as the 70 ticks of OpenTTD.
	constexpr uint32_t HOUSE_TICKS = 138;          ///< Steps between two visits to a house: 256 ticks of OpenTTD, the same part of a month.
	constexpr uint32_t FIRST_YEAR = 1950;
	constexpr Money TOWN_ACTION_PRICE = 1000000;   ///< For 256 parts, before the price level.
	constexpr Money FOUND_TOWN_PRICE = 1000000;
	constexpr double HOUSE_MARGIN = 2;       ///< Metres around a house where the ground cannot change, one sample of the terrain.
	constexpr double HOUSE_MAX_GAP = 0.6;    ///< Metres. The walls of a house go this far into the ground.
	constexpr Money TREE_PRICE = 240;        ///< Twice as much where trees stand already.
	constexpr int HOUSES_AT_ONCE = 1024;     ///< Places to try.
	constexpr int TREES_AT_ONCE = 4096;      ///< Squares of 16 m.
	constexpr Money HOUSE_REMOVAL_PRICE = 1600;
	constexpr double TOWN_EDGE_DISTANCE = 12 * scale::METRES_PER_TILE;
	constexpr double TOWN_DISTANCE = 20 * scale::METRES_PER_TILE; ///< East-west and north-south distance added up.
}

/** Opinion of a town about a company. */
namespace rating {
	constexpr int MINIMUM = -1000;
	constexpr int APPALLING = -400;
	constexpr int VERY_POOR = -200; ///< No new stations at or below this.
	constexpr int POOR = 0;
	constexpr int MEDIOCRE = 200;
	constexpr int GOOD = 400;
	constexpr int VERY_GOOD = 600;
	constexpr int EXCELLENT = 800;
	constexpr int MAXIMUM = 1000;
	constexpr int INITIAL = 500;
	constexpr int TREE_DOWN = -35, TREE_UP = 7, TREE_MAXIMUM = 220;
	constexpr int GROWTH_UP = 5;       ///< Each month, up to MEDIOCRE.
	constexpr int STATION_UP = 12;     ///< Each month, for each station that is served.
	constexpr int STATION_DOWN = -15;  ///< The same for a station without service.
	constexpr int ROAD_DOWN_INNER = -50, ROAD_DOWN_EDGE = -18, ROAD_MINIMUM = -100;
	constexpr int ROAD_NEEDED[] = {16, 64, 112, MINIMUM}; ///< One for each CouncilMood.
	constexpr int BRIDGE_DOWN = -250, BRIDGE_MINIMUM = 0;
	constexpr int BRIDGE_NEEDED[] = {144, 208, 400, MINIMUM};
	constexpr int BRIBE_UP = 200, BRIBE_MAXIMUM = 800, BRIBE_DOWN_TO = -50;
}

/** Name of an opinion, such as "Good". */
const char *RatingName(int value);

/** Part of a town. Bigger buildings stand closer to the middle. */
enum class TownZone : uint8_t { Edge, Outskirt, Outer, Inner, Centre, End };

/** Climates of houses. In the arctic one, other houses stand on the snow. */
enum HousePlace : uint8_t { TEMPERATE = 1, BELOW_SNOW = 2, ON_SNOW = 4, TROPIC = 8, TOYLAND = 16 };

/** Kind of building that a town can build. */
struct HouseSpec {
	const char *name;
	uint16_t first_year, last_year;
	uint16_t population;
	uint8_t mail;          ///< Mail that it makes, compared with the population.
	uint8_t removal_cost;  ///< In 256ths of rules::HOUSE_REMOVAL_PRICE, before the price level.
	uint16_t rating_loss;  ///< Opinion that a company loses when it demolishes this.
	uint8_t passengers_accepted, mail_accepted, goods_accepted; ///< In eighths. The last one can be food. A station accepts a cargo from 8 on.
	uint8_t zones;         ///< One bit for each TownZone.
	uint8_t tiles;         ///< Ground that it took in OpenTTD: 1, 2 or 4 tiles.
	Vec2 half_size;        ///< x along the street, z away from it.
	double height;         ///< To the eaves.
	enum class Special : uint8_t { None, Church, Stadium, Statue } special;
	uint8_t places = 1;    ///< One bit for each HousePlace.
	bool eats = false;     ///< Accepts food instead of goods, or in toyland fizzy drinks instead of sweets.
};

const HouseSpec &GetHouseSpec(uint8_t type);
size_t CountHouseSpecs();
constexpr uint8_t COMPANY_STATUE = 0; ///< Type of the statue that a company can give to a town.

/** Building of a town. */
struct House {
	static constexpr uint8_t STAGES = 3;      ///< Finished at this stage.
	static constexpr uint8_t STAGE_VISITS = 8; ///< Visits for each stage.

	TownID town = INVALID_ID;
	uint8_t type = 0;
	uint8_t variant = 0;    ///< Random, for colours and shapes.
	uint8_t stage = 0;      ///< 0 to 2 while it is being built.
	uint8_t progress = 0;   ///< Visits in this stage.
	CompanyID owner = 0;    ///< Of a statue.
	bool keep = false;      ///< The town never replaces it.
	Vec2 pos;
	double heading = 0;     ///< Along the street. The left side of this direction is the back of the building.
	double height = 0;      ///< Of the ground floor.
	uint64_t built = 0;     ///< Step in which it was finished.

	bool IsFinished() const { return this->stage >= STAGES; }
};

/** How a town lays out its streets. */
enum class TownLayout : uint8_t {
	Winding, ///< Curves and close streets. The "original" one.
	Open,    ///< Gentle curves and more space. The "better roads" one.
	Grid2,   ///< Straight streets and small blocks.
	Grid3,   ///< Straight streets and larger blocks.
	End,
};

/** One kind of cargo that a town makes, in a month. */
struct TownSupply {
	uint32_t made = 0, moved = 0;
	uint32_t last_made = 0, last_moved = 0;

	/** Part that was moved in the previous month, in percent. */
	uint32_t Percentage() const { return this->last_made == 0 ? 0 : this->last_moved * 100 / this->last_made; }
};

struct Town {
	std::string name;
	Vec2 centre;
	RoadNodeID heart = INVALID_ID; ///< Junction where growth starts to look.
	bool city = false;
	TownLayout layout = TownLayout::Winding;

	bool growing = false;
	uint16_t growth_rate = 0; ///< Steps between two attempts to grow.
	uint16_t grow_counter = 0;
	uint16_t time_until_rebuild = 10;
	uint8_t fund_months = 0;      ///< Months for which a company pays for new buildings.
	uint8_t road_work_months = 0; ///< Months for which the streets are dug up.
	CompanyID exclusive = 0;      ///< Company with the only right to transport, or 0.
	uint8_t exclusive_months = 0;
	CompanyMask statues = 0;         ///< One bit for each company.
	std::array<int16_t, MAX_COMPANIES> ratings{};
	CompanyMask have_ratings = 0;    ///< Companies that the town has an opinion about, one bit each.
	std::array<uint8_t, MAX_COMPANIES> unwanted{}; ///< Months in which the town does not talk to a company.
	TownSupply passengers, mail;
	uint32_t food = 0, last_food = 0; ///< Delivered in this month and in the last one.
	uint32_t water = 0, last_water = 0;

	/* These follow from the houses. */
	uint32_t houses = 0;
	uint32_t population = 0;
	bool has_church = false, has_stadium = false;
	std::array<uint32_t, static_cast<size_t>(TownZone::End)> zone_radius{}; ///< Squared, in tiles of OpenTTD.

	int Rating(CompanyID company) const { return this->ratings[company - 1u]; }
	TownZone ZoneAt(Vec2 pos) const;
	/** Radius of the influence of the town, in metres. */
	double Radius() const;
};

/** What a company can pay a town for. */
enum class TownAction : uint8_t { AdvertiseSmall, AdvertiseMedium, AdvertiseLarge, RoadWorks, Statue, FundBuildings, ExclusiveRights, Bribe, End };

const char *TownActionName(TownAction action);
Money TownActionPrice(TownAction action);

/** Reason why a company cannot use an action now, or empty. */
std::string CheckTownAction(const World &world, TownID town, TownAction action, CompanyID company);

/** What a new town should look like. */
struct TownSeed {
	std::string name;
	Vec2 centre;
	int size = 15;     ///< As in OpenTTD: 3 is small, 19 medium, 35 large, and random ones are 8 to 23.
	bool city = false; ///< Twice as big, and it grows twice as fast.
	TownLayout layout = TownLayout::Winding;
	uint32_t people = 0; ///< Let it grow at once until so many live there. 0: only as its size says.
};

/** Places for the towns of a new game: those of Land::Towns(), or beside the villages of the River Bend. */
std::vector<TownSeed> PlaceTowns(const World &world);

/** Price for a company to found a town. */
Money FoundTownPrice(int size, bool city);

/** Town whose edge is closest, or INVALID_ID when none is within reach of the place. */
TownID TownNear(const World &world, Vec2 pos, double reach = rules::TOWN_DISTANCE);

/** Does a station get regular visits? */
bool IsServed(const World &world, uint32_t station);

/** How much of a cargo the houses around a place accept, in eighths. A station accepts it from 8 on. */
/** Town whose council refuses a new station at a place, or nullptr. Like CheckIfAuthorityAllowsNewStation() in OpenTTD. */
const Town *CouncilAgainstStation(const World &world, Vec2 pos, CompanyID company);

uint32_t AcceptanceAround(const World &world, Vec2 pos, double reach, CargoType cargo);
uint32_t AcceptanceAround(const World &world, const Facility &station, CargoType cargo);

/** Houses that a station reaches, from any of its platforms. */
std::vector<HouseID> HousesAround(const World &world, const Facility &station);

} // namespace rf

#endif /* RIVERFOLD_SIM_TOWN_H */
