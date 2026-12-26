/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town.cpp Implementation of towns: numbers, opinions, actions and the passing of time. */

#include "town.h"
#include "map_plan.h"
#include "road_vehicle.h"
#include "town_builder.h"
#include "world.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <numeric>
#include <set>
#include <thread>
#include <utility>

namespace rf {

/* ---- Kinds of buildings. ---- */

static constexpr uint8_t E = 1, S = 2, O = 4, I = 8, C = 16; ///< Edge, outskirt, outer, inner and centre.
static constexpr uint16_t ALWAYS = 65535;

/*
 * Years, population, mail, removal cost, opinion and acceptance are those of the temperate houses in
 * OpenTTD's src/table/town_land.h. The sizes in metres are our own. Saves hold the numbers of the rows,
 * so add new kinds at the end.
 */
static const HouseSpec HOUSES[] = {
	{"Company statue",       0,    ALWAYS, 0,   0,  65,  40,  2,  0, 0, 0,                 1, {3, 3},      6,   HouseSpec::Special::Statue, TEMPERATE | BELOW_SNOW | ON_SNOW | TROPIC | TOYLAND},
	{"Office tower",         1963, ALWAYS, 187, 70, 150, 140, 8,  3, 4, C,                 1, {7.5, 7.5},  38,  HouseSpec::Special::None},
	{"Brick offices",        1957, ALWAYS, 85,  55, 140, 130, 8,  3, 4, C | I,             1, {7.5, 6.5},  16,  HouseSpec::Special::None},
	{"Small flats",          1968, ALWAYS, 40,  20, 100, 90,  8,  3, 1, I | O | S,         1, {7, 6},      10,  HouseSpec::Special::None},
	{"Church",               0,    ALWAYS, 5,   2,  90,  230, 2,  0, 0, I | O | S | E,     1, {5.5, 10},   9,   HouseSpec::Special::Church},
	{"Grand offices",        1975, ALWAYS, 220, 85, 160, 160, 10, 4, 6, C,                 1, {8, 8},      46,  HouseSpec::Special::None, TEMPERATE | BELOW_SNOW | TROPIC},
	{"Curved offices",       1975, ALWAYS, 220, 85, 160, 160, 10, 4, 6, C,                 1, {8, 8},      42,  HouseSpec::Special::None, TEMPERATE | ON_SNOW},
	{"Row of town houses",   0,    ALWAYS, 30,  12, 80,  80,  4,  1, 0, I | O | S | E,     1, {7.5, 5},    7,   HouseSpec::Special::None},
	{"Hotel",                1959, ALWAYS, 140, 22, 180, 150, 6,  1, 2, C | O,             2, {14, 8},     22,  HouseSpec::Special::None},
	{"Statue",               1945, ALWAYS, 0,   0,  65,  40,  2,  0, 0, C | I,             1, {5, 5},      5,   HouseSpec::Special::None, TEMPERATE | BELOW_SNOW | TROPIC},
	{"Fountain",             1945, ALWAYS, 0,   0,  65,  40,  2,  0, 0, C,                 1, {6, 6},      3,   HouseSpec::Special::None, TEMPERATE | BELOW_SNOW | TROPIC},
	{"Park",                 0,    ALWAYS, 0,   0,  60,  75,  2,  0, 0, O,                 1, {8, 8},      3,   HouseSpec::Special::None},
	{"Garden",               1935, ALWAYS, 0,   0,  60,  75,  2,  0, 0, I,                 1, {7.5, 7.5},  3,   HouseSpec::Special::None},
	{"Stone offices",        1951, ALWAYS, 150, 65, 130, 110, 8,  2, 4, C | I,             1, {7.5, 7.5},  26,  HouseSpec::Special::None},
	{"Corner shops",         1930, 1960,   95,  48, 110, 100, 6,  2, 3, C | I | O,         1, {7.5, 6.5},  14,  HouseSpec::Special::None},
	{"High street shops",    1930, 1960,   95,  48, 105, 100, 6,  2, 3, C | I | O,         1, {7, 6.5},    15,  HouseSpec::Special::None},
	{"Arcade",               1930, 1960,   95,  48, 107, 100, 6,  2, 3, C | I | O,         1, {8, 6.5},    13,  HouseSpec::Special::None},
	{"Glass offices",        1977, ALWAYS, 130, 50, 200, 150, 10, 3, 6, C,                 1, {8, 7.5},    30,  HouseSpec::Special::None, TEMPERATE | BELOW_SNOW | TROPIC},
	{"Storehouse",           1983, ALWAYS, 6,   10, 145, 110, 6,  3, 8, C,                 1, {8, 7.5},    12,  HouseSpec::Special::None},
	{"Terraced offices",     1985, ALWAYS, 110, 55, 155, 110, 6,  2, 6, C,                 1, {8, 7},      24,  HouseSpec::Special::None},
	{"Stadium",              0,    ALWAYS, 65,  5,  250, 300, 4,  0, 0, I | O | S | E,     4, {17, 15},    12,  HouseSpec::Special::Stadium},
	{"Old houses",           0,    1951,   15,  6,  70,  75,  3,  1, 0, S | E,             1, {6.5, 5},    5.5, HouseSpec::Special::None},
	{"Cottages",             0,    1952,   12,  7,  75,  75,  3,  1, 0, E,                 1, {5.5, 4.5},  4,   HouseSpec::Special::None},
	{"Houses",               1931, ALWAYS, 13,  8,  71,  75,  3,  1, 0, I | O | S | E,     1, {6, 5},      6,   HouseSpec::Special::None},
	{"Flats",                1935, ALWAYS, 100, 35, 135, 100, 7,  2, 2, C | I | O,         1, {8, 6.5},    18,  HouseSpec::Special::None},
	{"Slim office tower",    1963, ALWAYS, 170, 50, 145, 170, 8,  3, 3, C | I | O,         1, {6.5, 6.5},  34,  HouseSpec::Special::None},
	{"Old department store", 0,    1955,   100, 40, 132, 135, 6,  2, 3, C | I | O,         1, {8, 7.5},    17,  HouseSpec::Special::None},
	{"Department store",     1973, ALWAYS, 180, 64, 155, 180, 8,  3, 3, C | O,             1, {8, 7.5},    26,  HouseSpec::Special::None, TEMPERATE | TROPIC},
	{"Theatre",              0,    ALWAYS, 35,  23, 220, 230, 8,  2, 2, C | I,             1, {7.5, 8},    14,  HouseSpec::Special::None},
	{"Modern stadium",       1958, ALWAYS, 65,  5,  250, 300, 4,  0, 0, I | O | S | E,     4, {17, 15},    16,  HouseSpec::Special::Stadium, TEMPERATE | BELOW_SNOW | TROPIC},
	{"New offices",          2000, ALWAYS, 140, 65, 170, 250, 8,  3, 2, C | I,             1, {7.5, 7.5},  32,  HouseSpec::Special::None, TEMPERATE | BELOW_SNOW | TROPIC},
	{"Cinema",               1945, ALWAYS, 35,  23, 210, 230, 8,  2, 2, C | I | O,         1, {7.5, 8},    12,  HouseSpec::Special::None},
	{"Shopping centre",      1983, ALWAYS, 180, 5,  250, 300, 8,  2, 3, C | I | O | S,     4, {17, 14},    13,  HouseSpec::Special::None},
	/* Arctic houses. */
	{"Timber cottages", 0, 1960, 15, 6, 70, 75, 3, 1, 1, S | E, 1, {6, 5}, 5, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW, true},
	{"Timber flats", 0, ALWAYS, 80, 20, 100, 90, 5, 2, 2, C | I | O, 1, {8, 6.5}, 14, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW, true},
	{"Timber houses", 0, ALWAYS, 16, 6, 70, 70, 3, 1, 2, I | O | S | E, 1, {6, 5}, 6, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW, true},
	{"Log houses", 0, 1963, 14, 6, 80, 70, 3, 1, 2, O | S | E, 1, {6, 5}, 5, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW, true},
	{"Granite offices", 1966, ALWAYS, 135, 60, 150, 120, 8, 3, 4, C | I, 1, {7.5, 7}, 26, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW | TROPIC},
	{"Tall granite offices", 1970, ALWAYS, 170, 70, 170, 130, 9, 3, 4, C | I, 1, {7.5, 7.5}, 32, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW},
	{"Granite tower", 1974, ALWAYS, 210, 80, 200, 140, 10, 3, 5, C | I, 1, {8, 8}, 40, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW | TROPIC},
	{"Log cabins", 0, ALWAYS, 10, 5, 60, 60, 2, 1, 1, E, 1, {5.5, 4.5}, 4, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW, true},
	{"Village shops", 0, ALWAYS, 25, 20, 100, 80, 3, 1, 1, C | I | O | S, 1, {7, 6}, 8, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW, true},
	{"Wooden church", 0, ALWAYS, 6, 2, 85, 230, 2, 0, 0, I | O | S | E, 1, {5.5, 9.5}, 9, HouseSpec::Special::Church, BELOW_SNOW | ON_SNOW},
	{"Steep-roofed houses", 0, ALWAYS, 17, 7, 80, 80, 3, 1, 1, O | S | E, 1, {6, 5.5}, 6.5, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW, true},
	{"Old stores", 0, 1960, 90, 45, 140, 110, 6, 2, 3, C | I | O, 1, {7.5, 6.5}, 14, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW},
	{"Mountain hotel", 1972, ALWAYS, 140, 25, 160, 160, 6, 1, 3, C | I | O, 2, {14, 8}, 18, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW, true},
	{"New stores", 1963, ALWAYS, 105, 50, 130, 105, 7, 2, 3, C | I | O, 1, {7.5, 6.5}, 16, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW | TROPIC},
	{"Steel offices", 1978, ALWAYS, 190, 75, 190, 135, 9, 3, 4, C | I, 1, {8, 7.5}, 36, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW},
	{"Wide offices", 1967, ALWAYS, 250, 60, 140, 200, 7, 2, 2, C | I | O, 2, {14, 7.5}, 24, HouseSpec::Special::None, BELOW_SNOW | ON_SNOW},
	/* Sub-tropical houses. */
	{"Clay houses", 0, ALWAYS, 16, 6, 80, 80, 3, 1, 2, C | I | O | S, 1, {6, 5.5}, 5, HouseSpec::Special::None, TROPIC, true},
	{"Courtyard houses", 0, ALWAYS, 16, 6, 80, 80, 3, 1, 2, C | I | O | S, 1, {6.5, 6.5}, 4.5, HouseSpec::Special::None, TROPIC, true},
	{"White houses", 0, ALWAYS, 16, 5, 80, 80, 3, 1, 2, C | I | O | S, 1, {6, 5}, 6, HouseSpec::Special::None, TROPIC, true},
	{"Huts", 0, ALWAYS, 7, 4, 30, 30, 3, 1, 1, E, 1, {4.5, 4}, 3, HouseSpec::Special::None, TROPIC, true},
	{"Balcony flats", 0, ALWAYS, 45, 15, 130, 95, 6, 2, 1, C | I | O, 1, {7.5, 6.5}, 11, HouseSpec::Special::None, TROPIC},
	{"Mission church", 0, ALWAYS, 8, 3, 90, 200, 2, 0, 0, I | O | S, 1, {5.5, 9.5}, 9, HouseSpec::Special::Church, TROPIC},
	{"Verandah houses", 0, ALWAYS, 18, 7, 80, 80, 3, 1, 2, C | I | O | S, 1, {6.5, 5.5}, 6, HouseSpec::Special::None, TROPIC, true},
	{"Terrace flats", 1973, ALWAYS, 90, 24, 110, 95, 6, 2, 1, C | I | O, 1, {7.5, 7}, 17, HouseSpec::Special::None, TROPIC},
	{"Sunny flats", 1962, ALWAYS, 120, 25, 120, 95, 6, 2, 1, C | I | O, 1, {8, 6.5}, 21, HouseSpec::Special::None, TROPIC},
	{"Twin towers", 1984, ALWAYS, 250, 80, 190, 140, 8, 3, 4, C | I, 2, {14, 7.5}, 44, HouseSpec::Special::None, TROPIC},
	{"Old flats", 0, ALWAYS, 80, 23, 110, 95, 6, 2, 1, C | I | O, 1, {7.5, 6.5}, 15, HouseSpec::Special::None, TROPIC},
	{"Bright tower", 1993, ALWAYS, 180, 90, 180, 150, 8, 3, 4, C | I | O, 1, {7.5, 7.5}, 42, HouseSpec::Special::None, TROPIC},
	{"Toy church", 0, ALWAYS, 8, 3, 90, 200, 2, 0, 0, C | I | O | S | E, 1, {5.5, 9.5}, 9, HouseSpec::Special::Church, TOYLAND},
	{"Block houses", 0, ALWAYS, 18, 5, 90, 90, 6, 2, 2, C | I | O | S | E, 1, {6.5, 5.5}, 6, HouseSpec::Special::None, TOYLAND},
	{"Mushroom houses", 0, ALWAYS, 7, 3, 70, 50, 3, 1, 1, S | E, 1, {4.5, 4.5}, 4.5, HouseSpec::Special::None, TOYLAND},
	{"Red dolls' houses", 0, ALWAYS, 15, 6, 80, 75, 3, 1, 2, I | O | S | E, 1, {6, 5}, 6, HouseSpec::Special::None, TOYLAND},
	{"Blue dolls' houses", 0, ALWAYS, 17, 6, 80, 75, 3, 1, 2, I | O | S | E, 1, {6, 5.5}, 6.5, HouseSpec::Special::None, TOYLAND},
	{"Green dolls' houses", 0, ALWAYS, 19, 6, 80, 75, 3, 1, 2, I | O | S | E, 1, {6.5, 5}, 7, HouseSpec::Special::None, TOYLAND},
	{"Yellow dolls' houses", 0, ALWAYS, 21, 6, 80, 75, 3, 1, 2, I | O | S | E, 1, {6.5, 5.5}, 7, HouseSpec::Special::None, TOYLAND},
	{"Building block tower", 0, ALWAYS, 75, 20, 160, 130, 8, 4, 2, C | I | O, 1, {7, 7}, 24, HouseSpec::Special::None, TOYLAND},
	{"Shoe houses", 0, ALWAYS, 35, 9, 90, 80, 4, 1, 2, C | I | O | S | E, 2, {13, 6}, 8, HouseSpec::Special::None, TOYLAND},
	{"Drum tower", 0, ALWAYS, 85, 18, 150, 130, 8, 4, 2, C | I | O, 1, {7.5, 7.5}, 27, HouseSpec::Special::None, TOYLAND},
	{"Toy igloo", 0, ALWAYS, 11, 3, 60, 45, 3, 1, 1, E, 1, {4.5, 4.5}, 3.5, HouseSpec::Special::None, TOYLAND},
	{"Toy tepees", 0, ALWAYS, 10, 3, 60, 45, 3, 1, 1, E, 1, {5, 5}, 5, HouseSpec::Special::None, TOYLAND},
	{"Jack-in-the-box shops", 0, ALWAYS, 67, 22, 140, 130, 8, 4, 4, C | I | O, 1, {7.5, 6.5}, 16, HouseSpec::Special::None, TOYLAND, true},
	{"Bottle shops", 0, ALWAYS, 86, 23, 145, 130, 8, 4, 4, C | I | O, 1, {7, 7}, 20, HouseSpec::Special::None, TOYLAND, true},
	{"Pencil tower", 0, ALWAYS, 95, 28, 165, 130, 8, 4, 2, C | I | O, 1, {7, 7}, 36, HouseSpec::Special::None, TOYLAND},
	{"Toy soldier", 0, ALWAYS, 30, 10, 90, 70, 4, 1, 2, C | I | O, 1, {4.5, 4.5}, 14, HouseSpec::Special::None, TOYLAND},
	{"Teapot house", 0, ALWAYS, 25, 8, 75, 65, 3, 1, 2, C | I | O | S | E, 1, {6, 6}, 7, HouseSpec::Special::None, TOYLAND},
	{"Piggy bank", 0, ALWAYS, 18, 7, 85, 95, 3, 2, 4, C | I | O | S | E, 1, {6.5, 5}, 6, HouseSpec::Special::None, TOYLAND, true},
};

const HouseSpec &GetHouseSpec(uint8_t type) { return HOUSES[type]; }
size_t CountHouseSpecs() { return std::size(HOUSES); }

/* ---- Numbers. ---- */

const char *RatingName(int value)
{
	if (value <= rating::APPALLING) return "Appalling";
	if (value <= rating::VERY_POOR) return "Very poor";
	if (value <= rating::POOR) return "Poor";
	if (value <= rating::MEDIOCRE) return "Mediocre";
	if (value <= rating::GOOD) return "Good";
	if (value <= rating::VERY_GOOD) return "Very good";
	if (value <= rating::EXCELLENT) return "Excellent";
	return "Outstanding";
}

TownZone Town::ZoneAt(Vec2 pos) const
{
	const double tiles = Distance(pos, this->centre) / scale::METRES_PER_TILE, squared = tiles * tiles;
	if (this->fund_months != 0 && squared <= 25) return TownZone::Centre;
	TownZone zone = TownZone::Edge; // Also outside the town, or it would stop growing.
	for (size_t i = 0; i < this->zone_radius.size(); i++) {
		if (squared < this->zone_radius[i]) zone = static_cast<TownZone>(i);
	}
	return zone;
}

double Town::Radius() const { return std::sqrt(static_cast<double>(this->zone_radius[0])) * scale::METRES_PER_TILE; }

void World::UpdateTownZones(Town &town) const
{
	static constexpr std::array<uint32_t, 5> RADII[] = {
		{4, 0, 0, 0, 0}, {16, 0, 0, 0, 0}, {25, 0, 0, 0, 0}, {36, 0, 0, 0, 0}, {49, 0, 4, 0, 0}, {64, 0, 4, 0, 0},
		{64, 0, 9, 0, 1}, {64, 0, 9, 0, 4}, {64, 0, 16, 0, 4}, {81, 0, 16, 0, 4}, {81, 0, 16, 0, 4}, {81, 0, 25, 0, 9},
		{81, 36, 25, 0, 9}, {81, 36, 25, 16, 9}, {81, 49, 0, 25, 9}, {81, 64, 0, 25, 9}, {81, 64, 0, 36, 9}, {81, 64, 0, 36, 16},
		{100, 81, 0, 49, 16}, {100, 81, 0, 49, 25}, {121, 81, 0, 49, 25}, {121, 81, 0, 49, 25}, {121, 81, 0, 49, 36},
	};
	if (town.houses < 92) {
		town.zone_radius = RADII[town.houses / 4];
	} else {
		const uint32_t mass = town.houses / 8;
		town.zone_radius = {mass * 15 - 40, mass * 9 - 15, 0, mass * 5 - 5, mass * 3 + 5};
	}
}

void World::CountHouse(const House &house, int change)
{
	Town &town = this->towns.at(house.town);
	const HouseSpec &spec = GetHouseSpec(house.type);
	town.houses += static_cast<uint32_t>(change);
	if (house.IsFinished()) town.population += static_cast<uint32_t>(change * spec.population);
	if (spec.special == HouseSpec::Special::Church) town.churches += static_cast<uint32_t>(change);
	if (spec.special == HouseSpec::Special::Stadium) town.stadiums += static_cast<uint32_t>(change);
	this->UpdateTownZones(town);
}

bool IsServed(const World &world, FacilityID id)
{
	const Facility &station = world.Facilities().at(id);
	if (!station.IsStation()) return false;
	/* Bringing something counts as much as taking something away. */
	const std::optional<uint64_t> unloaded = world.LastUnloaded(id);
	if (unloaded.has_value() && world.TickCount() - *unloaded <= 20 * scale::CARGO_AGING_TICKS) return true;
	return std::any_of(station.cargo.begin(), station.cargo.end(), [](const StationCargo &c) { return c.rated && c.since_pickup <= 20; });
}

std::vector<FacilityID> World::StationsOf(const Town &town) const
{
	std::vector<FacilityID> stations;
	for (const auto &[id, f] : this->facilities) {
		if (f.IsStation() && f.IsWithin(town.centre, 0, town.Radius())) stations.push_back(id);
	}
	return stations;
}

void World::UpdateGrowthRate(Town &town)
{
	static constexpr uint32_t RATES[2][6] = {
		{120, 120, 120, 100, 80, 60},   // While somebody pays for new buildings.
		{320, 420, 300, 220, 160, 100}, // Without service there is a handicap in UpdateGrowth().
	};
	size_t served = 0;
	for (FacilityID id : this->StationsOf(town)) served += IsServed(*this, id);
	uint32_t rate = RATES[town.fund_months != 0 ? 0 : 1][std::min<size_t>(served, 5)] >> (this->settings.town_growth != 0 ? this->settings.town_growth - 1 : 1);
	if (town.city) rate /= 2;
	const uint32_t before = town.growth_rate;
	town.growth_rate = static_cast<uint16_t>((rate / (town.houses / 50 + 1) + 1) * rules::TOWN_GROWTH_TICKS - 1);
	town.grow_counter = static_cast<uint16_t>((town.grow_counter * (town.growth_rate + 1u) + (before + 1) / 2) / (before + 1));
}

bool World::NeedsFood(const Town &town) const
{
	return (town.population > 90 && this->land->SnowLine() <= this->land->HeightAt(town.centre)) || this->NeedsWater(town);
}

bool World::NeedsWater(const Town &town) const
{
	return town.population > 60 && this->land->ZoneAt(town.centre) == LandZone::Desert;
}

void World::UpdateGrowth(Town &town)
{
	this->UpdateGrowthRate(town);
	town.growing = town.fund_months != 0;
	if (town.growing) return;
	if (this->settings.town_growth == 0 || (this->NeedsFood(town) && town.last_food == 0)) return;
	if (this->NeedsWater(town) && town.last_water == 0) return;
	for (FacilityID id : this->StationsOf(town)) town.growing |= IsServed(*this, id);
	/* A town without service still grows a little. */
	if (!town.growing) town.growing = this->Random() % 12 == 0;
}

void World::ChangeRating(Town &town, CompanyID company, int change, int limit)
{
	if (change == 0 || company == 0) return;
	int value = town.Rating(company);
	if (change < 0) {
		if (value > limit) value = std::max(value + change, limit);
	} else if (value < limit) {
		value = std::min(value + change, limit);
	}
	town.ratings[company - 1u] = static_cast<int16_t>(value);
	town.have_ratings |= static_cast<CompanyMask>(1u << (company - 1u));
}

TownID TownNear(const World &world, Vec2 pos, double reach)
{
	TownID best = INVALID_ID;
	double closest = reach;
	for (const auto &[id, town] : world.Towns()) {
		const Vec2 rel = pos - town.centre;
		const double distance = std::abs(rel.x) + std::abs(rel.z);
		if (distance > closest) continue;
		best = id;
		closest = distance;
	}
	return best;
}

const Town *CouncilAgainstStation(const World &world, Vec2 pos, CompanyID company)
{
	if (world.Settings().councils == CouncilMood::Permissive) return nullptr;
	const TownID id = TownNear(world, pos);
	if (id == INVALID_ID) return nullptr;
	const Town &town = world.Towns().at(id);
	return town.Rating(company) <= rating::VERY_POOR ? &town : nullptr;
}

/** How much of a cargo one house accepts, in eighths. */
static uint32_t AcceptanceOf(const House &house, CargoType cargo)
{
	if (!house.IsFinished()) return 0;
	const HouseSpec &spec = GetHouseSpec(house.type);
	switch (cargo) {
		case CargoType::Passengers: return spec.passengers_accepted * spec.tiles;
		case CargoType::Mail: return spec.mail_accepted * spec.tiles;
		case CargoType::Goods: return spec.eats || spec.places == TOYLAND ? 0 : spec.goods_accepted * spec.tiles;
		case CargoType::Food: return spec.eats && spec.places != TOYLAND ? spec.goods_accepted * spec.tiles : 0;
		case CargoType::Candy: return !spec.eats && spec.places == TOYLAND ? spec.goods_accepted * spec.tiles : 0;
		case CargoType::FizzyDrinks: return spec.eats && spec.places == TOYLAND ? spec.goods_accepted * spec.tiles : 0;
		default: return 0;
	}
}

uint32_t AcceptanceAround(const World &world, Vec2 pos, double reach, CargoType cargo)
{
	uint32_t sum = 0;
	for (HouseID id : world.HousesNear(pos - Vec2{reach, reach}, pos + Vec2{reach, reach})) {
		const House &h = world.Houses().at(id);
		if (Distance(h.pos, pos) <= reach) sum += AcceptanceOf(h, cargo);
	}
	return sum;
}

std::vector<HouseID> HousesAround(const World &world, const Facility &station)
{
	const double reach = station.HouseCatchment();
	Vec2 low = station.pos, high = station.pos;
	for (Vec2 p : station.places) {
		low = {std::min(low.x, p.x), std::min(low.z, p.z)};
		high = {std::max(high.x, p.x), std::max(high.z, p.z)};
	}
	/* An airport that belongs to a railway station can reach further. */
	double far = reach;
	for (double share : station.shares) far = std::max(far, reach * share);
	std::vector<HouseID> houses = world.HousesNear(low - Vec2{far, far}, high + Vec2{far, far});
	std::erase_if(houses, [&](HouseID id) { return !station.IsWithin(world.Houses().at(id).pos, reach); });
	return houses;
}

uint32_t AcceptanceAround(const World &world, const Facility &station, CargoType cargo)
{
	uint32_t sum = 0;
	for (HouseID id : HousesAround(world, station)) sum += AcceptanceOf(world.Houses().at(id), cargo);
	return sum;
}

/* ---- Roads and houses in the world. ---- */

/** Call a function for each ground sample under a road. */
std::vector<uint32_t> SamplesOfRoad(const Terrain &terrain, const Road &road)
{
	constexpr double REACH = rules::ROAD_HALF_WIDTH + 1;
	std::vector<uint32_t> samples;
	const size_t steps = static_cast<size_t>(std::ceil(road.Length() / 2));
	for (size_t i = 0; i <= steps; i++) {
		const double at = road.Length() * static_cast<double>(i) / static_cast<double>(steps);
		if (road.StructureAt(at) != StructureType::Earth) continue;
		const Vec2 p = road.At(at).pos.Flat();
		for (int z = static_cast<int>(std::ceil((p.z - REACH) / Terrain::SPACING)); z <= (p.z + REACH) / Terrain::SPACING; z++) {
			for (int x = static_cast<int>(std::ceil((p.x - REACH) / Terrain::SPACING)); x <= (p.x + REACH) / Terrain::SPACING; x++) {
				const uint32_t index = terrain.Index(x, z);
				if (Distance(terrain.SamplePos(index), p) <= REACH) samples.push_back(index);
			}
		}
	}
	std::sort(samples.begin(), samples.end());
	samples.erase(std::unique(samples.begin(), samples.end()), samples.end());
	return samples;
}

void World::AddRoad(RoadID id, const Road &road) { this->AddRoad(id, road, SamplesOfRoad(this->terrain, road)); }

void World::AddRoad(RoadID id, const Road &road, const std::vector<uint32_t> &samples)
{
	this->roads.Add(id, road);
	this->roads.FindCrossings(*this, {id});
	for (uint32_t index : samples) this->ChangeLock(this->terrain.ColumnOf(index), this->terrain.RowOf(index), 1);
}

void World::RemoveRoad(RoadID id)
{
	for (uint32_t index : SamplesOfRoad(this->terrain, *this->roads.Get(id))) this->ChangeLock(this->terrain.ColumnOf(index), this->terrain.RowOf(index), -1);
	this->roads.Remove(id);
}

static std::pair<Vec2, Vec2> BoxAround(const House &house)
{
	const double reach = Length(GetHouseSpec(house.type).half_size);
	return {house.pos - Vec2{reach, reach}, house.pos + Vec2{reach, reach}};
}

void World::AddHouse(HouseID id, const House &house)
{
	this->houses.emplace(id, house);
	const auto [low, high] = BoxAround(house);
	this->house_index.Add(id, low, high);
	ForSamplesInBox(this->terrain, house.pos, house.heading, GetHouseSpec(house.type).half_size + Vec2{rules::HOUSE_MARGIN, rules::HOUSE_MARGIN}, [this](int x, int z) {
		this->ChangeLock(x, z, 1);
		return true;
	});
	std::vector<HouseID> &turn = this->house_turns[id % this->house_turns.size()];
	turn.insert(std::upper_bound(turn.begin(), turn.end(), id), id);
	this->CountHouse(house, 1);
}

void World::RemoveHouse(HouseID id)
{
	const House house = this->houses.at(id);
	const auto [low, high] = BoxAround(house);
	this->house_index.Remove(id, low, high);
	ForSamplesInBox(this->terrain, house.pos, house.heading, GetHouseSpec(house.type).half_size + Vec2{rules::HOUSE_MARGIN, rules::HOUSE_MARGIN}, [this](int x, int z) {
		this->ChangeLock(x, z, -1);
		return true;
	});
	std::erase(this->house_turns[id % this->house_turns.size()], id);
	this->houses.erase(id);
	this->CountHouse(house, -1);
}

void World::Reshape(const std::vector<TerrainChange> &changes, const std::vector<TreeID> &trees)
{
	this->terrain.Apply(changes);
	for (TreeID tree : trees) {
		this->felled.insert(tree);
		const int block = static_cast<int>(tree / 256);
		this->terrain.Touch(block % this->terrain.BlocksX() * Terrain::CHUNK_CELLS + 32, block / this->terrain.BlocksX() * Terrain::CHUNK_CELLS + 32);
	}
}

/** Work out which roads change for a new road, with new junctions where it meets other roads. */
World::Edit World::PrepareRoad(const RoadPlan &plan, CompanyID owner, TownID town)
{
	Edit edit;
	edit.terrain = plan.terrain;
	edit.trees = plan.trees;
	std::map<RoadID, std::vector<std::pair<double, RoadNodeID>>> cuts;
	auto cut = [&](RoadID road, double at) {
		const RoadNodeID node = this->next_id++;
		cuts[road].emplace_back(at, node);
		return node;
	};
	auto connect = [&](const RoadEnd &end) {
		if (end.road != INVALID_ID) return cut(end.road, end.at);
		return end.node != INVALID_ID ? end.node : this->next_id++;
	};
	/* Cut a road into pieces that share the same curve. */
	auto add_pieces = [&](const Road &whole, const std::vector<std::pair<double, RoadNodeID>> &places) {
		Road piece = whole;
		for (const auto &[at, node] : places) {
			piece.end = node;
			piece.to = whole.from + at;
			edit.added_roads.emplace(this->next_id++, piece);
			piece.start = node;
			piece.from = piece.to;
		}
		piece.end = whole.end;
		piece.to = whole.to;
		edit.added_roads.emplace(this->next_id++, piece);
	};

	Road road;
	road.owner = owner;
	road.tram = plan.draft.tram;
	road.tram_owner = plan.draft.tram ? owner : CompanyID{0};
	road.town = town;
	road.shape = plan.shape;
	road.to = plan.shape->alignment.HorizontalLength();
	road.start = connect(plan.draft.start);
	road.end = connect(plan.draft.end);
	std::vector<std::pair<double, RoadNodeID>> places;
	for (const RoadMeet &meet : plan.meets) {
		if (!meet.track) places.emplace_back(meet.station, cut(meet.id, meet.other_at));
	}
	add_pieces(road, places);
	for (auto &[id, list] : cuts) {
		std::sort(list.begin(), list.end());
		const Road &old = *this->roads.Get(id);
		add_pieces(old, list);
		edit.removed_roads.emplace(id, old);
	}
	return edit;
}

/* ---- Commands. ---- */

static std::string TalkRefused(const Town &town) { return "The council of " + town.name + " refuses to allow this. Its opinion of your company is too low."; }

CommandResult World::Run(const BuildRoad &command, CompanyID company)
{
	RoadPlan plan = PlanRoad(*this, command.draft, company);
	if (!plan.CanBuild()) return {plan.issues.empty() ? "This road cannot be built." : plan.issues.front().message};
	Edit edit = this->PrepareRoad(plan, company, INVALID_ID);
	for (const auto &[id, road] : edit.removed_roads) {
		if (this->HasRoadWorks(id)) return {"There are road works where this road would begin or end. Wait until they are done."};
	}
	edit.company = company;
	edit.cost = this->mode == GameMode::Creative ? 0 : plan.total;
	const Money cost = edit.cost;
	const RoadID id = edit.added_roads.begin()->first;
	this->Commit(std::move(edit));
	return {{}, cost, id};
}

CommandResult World::Run(const DemolishRoad &command, CompanyID company)
{
	const Road *road = this->roads.Get(command.road);
	if (road == nullptr) return {"There is no road here."};
	if (road->owner != 0 && road->owner != company) return {"This road belongs to another company."};
	if (road->tram && road->tram_owner != 0 && road->tram_owner != company) return {"The tram tracks here belong to another company."};
	if (this->HasRoadWorks(command.road)) return {"There are road works here. Wait until they are done."};

	Edit edit;
	edit.company = company;
	auto town = this->towns.find(road->town);
	if (road->owner == 0 && town != this->towns.end()) {
		const bool bridge = std::any_of(road->shape->spans.begin(), road->shape->spans.end(), [&](const StructureSpan &s) { return s.type != StructureType::Earth && s.from < road->to && s.to > road->from; });
		const int now = town->second.Rating(company);
		if (now < (bridge ? rating::BRIDGE_NEEDED : rating::ROAD_NEEDED)[static_cast<size_t>(this->settings.councils)]) return {TalkRefused(town->second)};
		/* A piece at the end of a street matters less. */
		const bool edge = this->roads.GetNode(road->start)->roads.size() == 1 || this->roads.GetNode(road->end)->roads.size() == 1;
		const int tiles = std::max(1, static_cast<int>(std::lround(road->Length() / scale::METRES_PER_TILE)));
		const int change = bridge ? rating::BRIDGE_DOWN : (edge ? rating::ROAD_DOWN_EDGE : rating::ROAD_DOWN_INNER) * tiles;
		edit.town = town->first;
		edit.rating_change = std::min(0, std::max(now + change, bridge ? rating::BRIDGE_MINIMUM : rating::ROAD_MINIMUM) - now);
	}
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(static_cast<Money>(std::llround(road->Length() * rules::ROAD_DEMOLITION_PER_METRE)));
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	edit.cost = cost;
	edit.removed_roads.emplace(command.road, *road);
	if (std::string problem = this->RoadInUse(edit.removed_roads, {}); !problem.empty()) return {std::move(problem)};
	this->Commit(std::move(edit));
	return {{}, cost};
}

CommandResult World::Run(const DemolishHouse &command, CompanyID company)
{
	auto it = this->houses.find(command.house);
	if (it == this->houses.end()) return {"There is no building here."};
	const House &house = it->second;
	const Town &town = this->towns.at(house.town);
	const HouseSpec &spec = GetHouseSpec(house.type);
	if (spec.special == HouseSpec::Special::Statue) return {"A statue of a company is protected."};
	const int now = town.Rating(company);
	if (spec.rating_loss > now && this->settings.councils != CouncilMood::Permissive) return {TalkRefused(town)};
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice((rules::HOUSE_REMOVAL_PRICE * spec.removal_cost >> 8) * scale::PRICE_LEVEL);
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	Edit edit;
	edit.company = company;
	edit.cost = cost;
	edit.town = house.town;
	edit.rating_change = -spec.rating_loss;
	edit.removed_houses.emplace(command.house, house);
	this->Commit(std::move(edit));
	return {{}, cost};
}

struct ActionSpec {
	const char *name;
	uint8_t cost; ///< In 256ths of rules::TOWN_ACTION_PRICE.
};

static constexpr ActionSpec ACTIONS[] = {
	{"Small advertising campaign", 2},
	{"Medium advertising campaign", 4},
	{"Large advertising campaign", 9},
	{"Pay for road works", 35},
	{"Build a statue of the company's owner", 48},
	{"Pay for new buildings", 53},
	{"Buy the only right to transport", 117},
	{"Bribe the council", 175},
};
static_assert(std::size(ACTIONS) == static_cast<size_t>(TownAction::End));

const char *TownActionName(TownAction action) { return ACTIONS[static_cast<size_t>(action)].name; }
Money TownActionPrice(TownAction action) { return (rules::TOWN_ACTION_PRICE * ACTIONS[static_cast<size_t>(action)].cost >> 8) * scale::PRICE_LEVEL; }

std::string CheckTownAction(const World &world, TownID id, TownAction action, CompanyID company)
{
	auto it = world.Towns().find(id);
	if (it == world.Towns().end() || action >= TownAction::End) return "This town does not exist.";
	const Town &town = it->second;
	if (town.unwanted[company - 1u] > 0) return "The council of " + town.name + " still remembers the bribe, and does not want to talk.";
	switch (action) {
		case TownAction::RoadWorks:
			if (!world.Settings().pay_for_road_works) return "Nobody can pay for road works in this game.";
			break;
		case TownAction::FundBuildings:
			if (!world.Settings().pay_for_buildings) return "Nobody can pay for new buildings in this game.";
			break;
		case TownAction::Bribe:
			if (!world.Settings().bribes) return "No council takes bribes in this game.";
			if (town.Rating(company) >= rating::BRIBE_MAXIMUM && (town.exclusive == 0 || town.exclusive == company)) return "The council already thinks very highly of you.";
			break;
		case TownAction::Statue:
			if (town.statues >> (company - 1) & 1) return "Your statue already stands in " + town.name + ".";
			break;
		case TownAction::ExclusiveRights:
			if (!world.Settings().exclusive_rights) return "Nobody can buy this right in this game.";
			if (town.exclusive != 0) return world.GetCompany(town.exclusive).name + " already has this right.";
			break;
		default: break;
	}
	if (!world.CanPay(company, world.ConstructionPrice(TownActionPrice(action)))) return "There is not enough money for this.";
	return {};
}

void World::ChangeStationRatings(Vec2 pos, CompanyID company, int amount, int tiles)
{
	for (auto &[id, f] : this->facilities) {
		if (f.owner != company || !f.IsStation()) continue;
		if (std::abs(f.pos.x - pos.x) + std::abs(f.pos.z - pos.z) > tiles * scale::METRES_PER_TILE) continue;
		for (StationCargo &c : f.cargo) {
			if (c.rated) c.rating = static_cast<uint8_t>(std::clamp(c.rating + amount, 0, 255));
		}
	}
}

CommandResult World::Run(const DoTownAction &command, CompanyID company)
{
	if (std::string error = CheckTownAction(*this, command.town, command.action, company); !error.empty()) return {std::move(error)};
	Town &town = this->towns.at(command.town);
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(TownActionPrice(command.action));
	std::string message;
	switch (command.action) {
		case TownAction::AdvertiseSmall: this->ChangeStationRatings(town.centre, company, 0x40, 10); break;
		case TownAction::AdvertiseMedium: this->ChangeStationRatings(town.centre, company, 0x70, 15); break;
		case TownAction::AdvertiseLarge: this->ChangeStationRatings(town.centre, company, 0xA0, 20); break;
		case TownAction::RoadWorks:
			town.road_work_months = 6;
			this->AddNews(NewsType::RoadWorks, company, town.name);
			break;
		case TownAction::Statue:
			if (!TownBuilder(*this, command.town).BuildStatue(company)) return {"There is no good place for a statue in the middle of " + town.name + "."};
			town.statues |= static_cast<CompanyMask>(1u << (company - 1u));
			break;
		case TownAction::FundBuildings:
			town.fund_months = 3;
			this->UpdateGrowth(town);
			/* Paying again and again does not build faster than one house in two units of growth. */
			town.grow_counter = static_cast<uint16_t>(std::min<int>(town.grow_counter, 2 * rules::TOWN_GROWTH_TICKS - static_cast<uint32_t>(town.growth_rate - std::min(town.growth_rate, town.grow_counter)) % rules::TOWN_GROWTH_TICKS));
			break;
		case TownAction::ExclusiveRights:
			town.exclusive = company;
			town.exclusive_months = 12;
			this->ChangeStationRatings(town.centre, company, 130, 17);
			this->AddNews(NewsType::ExclusiveRights, company, town.name);
			break;
		case TownAction::Bribe:
			if (this->Random() % 14 == 0) {
				town.unwanted[company - 1u] = 6;
				for (FacilityID id : this->StationsOf(town)) {
					Facility &f = this->facilities.at(id);
					if (f.owner != company) continue;
					for (StationCargo &c : f.cargo) c.rating = 0;
				}
				this->ChangeRating(town, company, rating::BRIBE_DOWN_TO - rating::MAXIMUM, rating::BRIBE_DOWN_TO);
				message = "An honest inspector found the bribe!";
			} else {
				this->ChangeRating(town, company, rating::BRIBE_UP, rating::BRIBE_MAXIMUM);
				if (town.exclusive != company) {
					town.exclusive = 0;
					town.exclusive_months = 0;
				}
			}
			break;
		default: break;
	}
	this->Book(company, LedgerKind::Construction, -cost);
	/* What happens between people cannot be undone. */
	this->undo_stack.clear();
	this->redo_stack.clear();
	CommandResult result{{}, cost};
	result.note = std::move(message);
	return result;
}

Money FoundTownPrice(int size, bool city)
{
	const Money parts = city ? (size < 11 ? 20 : size < 27 ? 35 : 55) : (size < 11 ? 15 : size < 27 ? 25 : 40);
	return (rules::FOUND_TOWN_PRICE * parts >> 8) * scale::PRICE_LEVEL;
}

CommandResult World::Run(const BuildTown &command, CompanyID company)
{
	const TownSeed &seed = command.seed;
	if (seed.name.empty() || seed.size < 1 || seed.size > 35 || seed.layout >= TownLayout::End) return {"This town is not possible."};
	if (this->mode != GameMode::Creative) {
		if (this->settings.found_towns == TownFounding::No) return {"Companies cannot found towns in this game."};
		if (seed.size >= 27) return {"A company can only found small and medium towns."};
		if (this->settings.found_towns != TownFounding::AnyLayout && seed.layout != TownLayout::Winding) return {"Companies cannot choose how the streets run in this game."};
	}
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(FoundTownPrice(seed.size, seed.city));
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	const double edge = rules::TOWN_EDGE_DISTANCE;
	if (!(seed.centre.x >= edge && seed.centre.z >= edge && seed.centre.x <= this->terrain.SizeX() - edge && seed.centre.z <= this->terrain.SizeZ() - edge)) return {"This is too close to the edge of the map."};
	for (const auto &[id, town] : this->towns) {
		if (town.name == seed.name) return {"There is already a town with this name."};
		if (std::abs(town.centre.x - seed.centre.x) + std::abs(town.centre.z - seed.centre.z) < rules::TOWN_DISTANCE) return {"This is too close to " + town.name + "."};
	}
	const TownID id = this->FoundTown(seed);
	if (id == INVALID_ID) return {"There is no room for the first street of a town here."};
	this->Book(company, LedgerKind::Construction, -cost);
	this->AddNews(NewsType::TownFounded, company, seed.name);
	this->undo_stack.clear();
	this->redo_stack.clear();
	return {{}, cost, id};
}

TownID World::FoundTown(const TownSeed &seed)
{
	const TownID id = this->next_id++;
	Town town;
	town.name = seed.name;
	town.centre = seed.centre;
	town.city = seed.city;
	town.layout = seed.layout;
	town.ratings.fill(rating::INITIAL);
	town.grow_counter = static_cast<uint16_t>(id % rules::TOWN_GROWTH_TICKS);
	town.growth_rate = static_cast<uint16_t>(251 * rules::TOWN_GROWTH_TICKS - 1);
	this->towns.emplace(id, std::move(town));

	TownBuilder builder(*this, id);
	if (!builder.Found(seed.size * (seed.city && this->tick == 0 ? 2 : 1))) {
		this->towns.erase(id);
		return INVALID_ID;
	}
	/* From LoadTownData() in src/genworld.cpp: stop when it cannot grow any more. */
	const Town &grown = this->towns.at(id);
	for (int tries = 0, failures = 0; tries < 1000 && failures < 10 && grown.population < seed.people; tries++) {
		const uint32_t before = grown.houses;
		builder.Expand(10);
		if (grown.houses <= before) failures++;
	}
	this->UpdateGrowthRate(this->towns.at(id));
	this->revision++;
	return id;
}

/**
 * The towns are built at the same time in copies of the world, each as if it was the only new one. Then they come together
 * in the order of the list. Where two of them would be in each other's way, the later one is built again, now that the
 * other one is there. So the result does not depend on the number of cores or on which town is ready first.
 */
void World::FoundTowns(const std::vector<TownSeed> &seeds)
{
	struct Draft {
		bool built = false;
		Town town;
		uint32_t ids = 0; ///< Numbers that are in use.
		std::map<RoadID, Road> roads;
		std::map<HouseID, House> houses;
		std::vector<Terrain::ChangedBlock> terrain;
		std::vector<TreeID> felled;
		std::set<uint32_t> cells; ///< Squares of 32 m with something in or beside them.
	};

	auto add_cells = [](std::set<uint32_t> &cells, Vec2 pos, double reach) {
		constexpr double CELL = 32;
		auto cell = [](double v) { return static_cast<uint32_t>(std::max(0.0, v / CELL)); };
		for (uint32_t z = cell(pos.z - reach); z <= cell(pos.z + reach); z++) {
			for (uint32_t x = cell(pos.x - reach); x <= cell(pos.x + reach); x++) cells.insert(z << 16 | x);
		}
	};
	if (!this->roads.Roads().empty()) {
		/* A new town may connect to the roads of a company, and changes them. */
		for (const TownSeed &seed : seeds) this->FoundTown(seed);
		return;
	}
	std::vector<std::pair<std::string, Vec2>> missed; ///< Listed towns without a place.
	std::vector<size_t> wanted(seeds.size());
	std::iota(wanted.begin(), wanted.end(), size_t{0});
	while (!wanted.empty()) {
		std::vector<Draft> drafts(wanted.size());
		const uint32_t first_id = this->next_id;
		const uint64_t dice = uint64_t{this->Random()} << 32;
		std::atomic<size_t> next = 0;
		auto work = [&] {
			World world = *this;
			for (size_t i = next++; i < wanted.size(); i = next++) {
				Draft &draft = drafts[i];
				world.next_id = first_id;
				world.random_state = dice | wanted[i];
				const TownID id = world.FoundTown(seeds[wanted[i]]);
				if (id == INVALID_ID) continue;
				/* Only what is new. A new town never changes the streets of another one. */
				draft.town = world.towns.at(id);
				draft.built = draft.town.population > 0; // As in OpenTTD, no towns without people.
				draft.ids = world.next_id - first_id;
				draft.roads.insert(world.roads.Roads().lower_bound(first_id), world.roads.Roads().end());
				draft.houses.insert(world.houses.lower_bound(first_id), world.houses.end());
				for (const auto &[road_id, road] : draft.roads) {
					const int steps = static_cast<int>(road.Length() / 16) + 1;
					for (int k = 0; k <= steps; k++) add_cells(draft.cells, road.At(road.Length() * k / steps).pos.Flat(), 24);
				}
				for (const auto &[house_id, house] : draft.houses) add_cells(draft.cells, house.pos, 24);
				/* Make the copy as it was. */
				for (const auto &[house_id, house] : draft.houses) world.RemoveHouse(house_id);
				for (const auto &[road_id, road] : draft.roads) world.RemoveRoad(road_id);
				world.towns.erase(id);
				draft.terrain = world.terrain.TakeChanges(this->terrain);
				for (TreeID tree : world.felled) {
					if (!this->felled.contains(tree)) draft.felled.push_back(tree);
				}
				for (TreeID tree : draft.felled) world.felled.erase(tree);
			}
		};
		const size_t helpers = std::min<size_t>({std::max(1u, std::thread::hardware_concurrency()) - 1, wanted.size() / 4, 15});
		std::vector<std::thread> threads;
		for (size_t i = 0; i < helpers; i++) threads.emplace_back(work);
		work();
		for (std::thread &t : threads) t.join();

		std::set<uint32_t> used;
		std::vector<size_t> again;
		for (size_t i = 0; i < wanted.size(); i++) {
			Draft draft = std::move(drafts[i]);
			if (!draft.built) {
				if (seeds[wanted[i]].people > 0) missed.push_back({seeds[wanted[i]].name, seeds[wanted[i]].centre});
				continue;
			}
			if (std::any_of(draft.cells.begin(), draft.cells.end(), [&used](uint32_t cell) { return used.contains(cell); })) {
				again.push_back(wanted[i]);
				continue;
			}
			used.merge(draft.cells);
			const uint32_t shift = this->next_id - first_id;
			this->next_id += draft.ids;
			const TownID id = first_id + shift;
			this->terrain.Merge(std::move(draft.terrain));
			this->felled.insert(draft.felled.begin(), draft.felled.end());
			this->towns.emplace(id, draft.town);
			for (auto &[road_id, road] : draft.roads) {
				road.town = id;
				road.start += shift;
				road.end += shift;
				this->AddRoad(road_id + shift, road);
			}
			for (auto &[house_id, house] : draft.houses) {
				house.town = id;
				this->AddHouse(house_id + shift, house);
			}
			draft.town.heart += shift;
			draft.town.grow_counter = static_cast<uint16_t>(id % rules::TOWN_GROWTH_TICKS);
			this->towns.at(id) = std::move(draft.town);
		}
		wanted = std::move(again);
	}
	/* A sign shows where a listed town would have been, as in OpenTTD. */
	if (this->tick == 0 && this->land->Plan() != nullptr) {
		for (const ListedTown &town : this->land->Plan()->MissedTowns()) missed.push_back({town.name, {town.x, town.z}});
	}
	for (const auto &[name, pos] : missed) {
		if (this->terrain.Contains(pos) && this->signs.size() < rules::MOST_SIGNS) this->signs.emplace(this->next_id++, Sign{0, pos, name});
	}
	/* Then the industries that need a house in a town. */
	const size_t news_before = this->news.size();
	if (this->tick == 0 && this->land->Plan() != nullptr) {
		for (IndustryKind kind : this->land->Plan()->TownIndustries()) {
			if (this->PlaceIndustry(kind, 200, 0) != INVALID_ID) this->industry_planner.wanted += 1 << 16;
		}
	}
	this->news.resize(news_before);
	this->revision++;
}

std::vector<TownSeed> PlaceTowns(const World &world)
{
	std::vector<TownSeed> seeds;
	const MapSettings *settings = world.GetLand().Settings();
	const bool listed = settings != nullptr && !settings->town_list.empty() && world.GetLand().Plan()->MissedTowns().size() < settings->town_list.size();
	for (const TownSite &site : world.GetLand().Towns()) seeds.push_back({site.name, site.centre, site.size, site.city, TownLayout::Winding, listed ? site.people : 0});
	if (!seeds.empty()) return seeds;
	std::map<std::string, std::pair<Vec2, int>> villages;
	std::vector<std::string> order;
	for (const Building &b : world.Buildings()) {
		if (b.kind != BuildingKind::House || b.name.find(" house") == b.name.size() - 6) continue; // Houses of farms.
		auto [it, added] = villages.try_emplace(b.place);
		if (added) order.push_back(b.place);
		it->second.first = it->second.first + b.pos;
		it->second.second++;
	}
	for (const std::string &name : order) {
		const auto &[sum, count] = villages.at(name);
		const Vec2 middle = sum * (1.0 / count);
		/* The flattest place a little away from the river and the village. */
		double best = 1e9;
		Vec2 centre;
		for (int i = 0; i < 24; i++) {
			const Vec2 p = middle + FromHeading(i * PI / 12) * (i % 2 == 0 ? 150 : 220);
			if (p.x < 250 || p.z < 250 || p.x > world.Ground().SizeX() - 250 || p.z > world.Ground().SizeZ() - 250) continue;
			double low = 1e9, high = -1e9;
			for (int k = 0; k < 16; k++) {
				const double h = world.Ground().PeekHeightAt(p + FromHeading(k * PI / 8) * (k % 2 == 0 ? 50 : 110));
				low = std::min(low, h);
				high = std::max(high, h);
			}
			const double score = high - low + (low < world.WaterHeight(p) + 1.5 ? 50 : 0);
			if (score < best) {
				best = score;
				centre = p;
			}
		}
		if (best >= 1e9) continue;
		TownSeed seed;
		seed.name = name == "Mill Lane" ? "Riverbend" : name;
		seed.centre = centre;
		seed.size = 8 + static_cast<int>((world.Seed() * 2654435761u + static_cast<uint32_t>(seeds.size()) * 40503u) >> 16 & 15);
		seeds.push_back(std::move(seed));
	}
	return seeds;
}

/* ---- Stations and companies. ---- */

void World::AddFacility(FacilityID id, const Facility &facility)
{
	Facility &f = this->facilities.emplace(id, facility).first->second;
	if (f.IsOnRoad()) this->road_facilities.emplace(f.road, id);
	if (f.kind == FacilityKind::Dock) this->LockDock(f, 1);
	if (f.kind == FacilityKind::RoadDepot || f.IsAirport()) {
		ForSamplesInBox(this->terrain, f.pos, f.heading, f.IsAirport() ? f.AsAirport().HalfSize() : ROAD_DEPOT_HALF_SIZE, [this](int x, int z) {
			this->ChangeLock(x, z, 1);
			return true;
		});
	}
}

void World::RemoveFacility(FacilityID id)
{
	const Facility &f = this->facilities.at(id);
	if (f.kind == FacilityKind::Dock) this->LockDock(f, -1);
	if (f.kind == FacilityKind::RoadDepot || f.IsAirport()) {
		ForSamplesInBox(this->terrain, f.pos, f.heading, f.IsAirport() ? f.AsAirport().HalfSize() : ROAD_DEPOT_HALF_SIZE, [this](int x, int z) {
			this->ChangeLock(x, z, -1);
			return true;
		});
	}
	std::erase_if(this->road_facilities, [id](const auto &item) { return item.second == id; });
	this->facilities.erase(id);
}

/** Give what towns think of a company, and its rights and statues, to its new owner, or forget them. */
void World::ForgetCompanyInTowns(CompanyID from, CompanyID to)
{
	auto bit = [](CompanyID company) { return company == 0 ? 0u : 1u << (company - 1u); };
	for (auto &[id, town] : this->towns) {
		if (to != 0 && (town.have_ratings & bit(from)) != 0) {
			town.ratings[to - 1u] = (town.have_ratings & bit(to)) != 0 ? std::max(town.ratings[to - 1u], town.ratings[from - 1u]) : town.ratings[from - 1u];
			town.have_ratings |= static_cast<decltype(town.have_ratings)>(bit(to));
		}
		if ((town.statues & bit(from)) != 0) town.statues |= static_cast<decltype(town.statues)>(bit(to));
		town.statues &= static_cast<decltype(town.statues)>(~bit(from));
		town.have_ratings &= static_cast<decltype(town.have_ratings)>(~bit(from));
		town.ratings[from - 1u] = rating::INITIAL;
		town.unwanted[from - 1u] = 0;
		if (town.exclusive == from) {
			town.exclusive = to;
			if (to == 0) town.exclusive_months = 0;
		}
	}
	for (auto &[id, house] : this->houses) {
		if (house.owner == from) house.owner = to;
	}
}

/* ---- Time. ---- */

void World::MakeTownCargo(TownID id, TownSupply &supply, CargoType cargo, uint32_t rate, Vec2 pos)
{
	const uint32_t dice = this->Random();
	uint32_t amount = 0;
	if (this->settings.town_cargo_mode == TownCargoGeneration::Quadratic) {
		if ((dice & 255) < rate) amount = (dice & 255) / 8 + 1;
	} else {
		const uint32_t people = (rate + 7) / 8;
		amount = static_cast<uint32_t>(std::popcount(dice & (people >= 32 ? UINT32_MAX : (1u << people) - 1)));
	}
	if (amount == 0) return;
	if (this->IsInRecession()) amount = (amount + 1) / 2;
	amount = this->ScaleCargo(amount, this->settings.town_cargo);
	if (amount == 0) return;
	supply.made += amount;
	std::vector<FacilityID> stations;
	for (const auto &[station, f] : this->facilities) {
		if (!f.IsStation()) continue;
		if ((!f.places.empty() || std::abs(f.pos.x - pos.x) <= f.HouseCatchment()) && f.IsWithin(pos, f.HouseCatchment())) stations.push_back(station);
	}
	if (!stations.empty()) supply.moved += this->MoveCargo(cargo, amount, stations, {SourceKind::Town, id});
}

void World::TickHouse(HouseID id)
{
	House &house = this->houses.at(id);
	Town &town = this->towns.at(house.town);
	const HouseSpec &spec = GetHouseSpec(house.type);
	if (!house.IsFinished()) {
		if (++house.progress < House::STAGE_VISITS) return;
		house.progress = 0;
		if (++house.stage == House::STAGES) {
			house.built = this->tick;
			town.population += spec.population;
		}
		this->revision++;
		return;
	}
	if (this->tick / rules::HOUSE_TICKS % 4 == id / rules::HOUSE_TICKS % 4) {
		if (spec.population > 0) this->MakeTownCargo(house.town, town.passengers, CargoType::Passengers, spec.population, house.pos);
		if (spec.mail > 0) this->MakeTownCargo(house.town, town.mail, CargoType::Mail, spec.mail, house.pos);
	}
	/* Now and then, a growing town replaces a building. */
	if (!town.growing || house.keep || spec.special == HouseSpec::Special::Statue || --town.time_until_rebuild > 0) return;
	const uint32_t dice = this->Random();
	town.time_until_rebuild = static_cast<uint16_t>((dice >> 16 & 255) + 192);
	const TownID town_id = house.town;
	const Vec2 pos = house.pos;
	this->RemoveHouse(id);
	if (dice >> 24 >= 12) TownBuilder(*this, town_id).Rebuild(pos);
	this->revision++;
}

void World::TickTowns()
{
	const std::vector<HouseID> turn = this->house_turns[this->tick % rules::HOUSE_TICKS];
	for (HouseID id : turn) {
		if (this->houses.contains(id)) this->TickHouse(id);
	}
	for (auto &[id, town] : this->towns) {
		if (!town.growing) continue;
		if (town.grow_counter > 0) {
			town.grow_counter--;
			continue;
		}
		const bool grown = TownBuilder(*this, id).Grow();
		town.grow_counter = grown ? town.growth_rate : std::min<uint16_t>(town.growth_rate, rules::TOWN_GROWTH_TICKS - 1);
		if (grown) this->revision++;
	}

	this->TickRoadWorks();
	if (this->tick % scale::MONTH != 0) return;
	this->GrowTrees();
	for (const auto &[id, road] : this->roads.Roads()) {
		const Money upkeep = this->RunningPrice(static_cast<Money>(road.Length() / 2) * rules::TRACK_UPKEEP);
		if (road.owner != 0) this->Book(road.owner, LedgerKind::Maintenance, -upkeep);
		if (road.tram && road.tram_owner != 0) this->Book(road.tram_owner, LedgerKind::Maintenance, -upkeep);
	}
	for (auto &[id, town] : this->towns) {
		if (town.road_work_months > 0) town.road_work_months--;
		if (town.fund_months > 0) town.fund_months--;
		if (town.exclusive_months > 0 && --town.exclusive_months == 0) town.exclusive = 0;
		for (uint8_t &months : town.unwanted) months -= months > 0;
		for (TownSupply *s : {&town.passengers, &town.mail}) {
			s->last_made = std::exchange(s->made, 0);
			s->last_moved = std::exchange(s->moved, 0);
		}
		town.last_food = std::exchange(town.food, 0);
		town.last_water = std::exchange(town.water, 0);
		this->UpdateGrowth(town);
		for (size_t c = 0; c < this->companies.size(); c++) {
			if (town.ratings[c] < rating::MEDIOCRE) town.ratings[c] = static_cast<int16_t>(std::min(rating::MEDIOCRE, town.ratings[c] + rating::GROWTH_UP));
		}
		for (FacilityID station : this->StationsOf(town)) {
			const Facility &f = this->facilities.at(station);
			int16_t &value = town.ratings[f.owner - 1u];
			value = static_cast<int16_t>(std::clamp(value + (IsServed(*this, station) ? rating::STATION_UP : rating::STATION_DOWN), rating::MINIMUM, rating::MAXIMUM));
			town.have_ratings |= static_cast<CompanyMask>(1u << (f.owner - 1u));
		}
	}
}

} // namespace rf
