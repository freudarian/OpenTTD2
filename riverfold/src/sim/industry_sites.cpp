/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file industry_sites.cpp Layouts of the industries. */

#include "industry_sites.h"

#include <algorithm>
#include <cmath>

namespace rf {

/** One building, seen from the main one. */
struct SitePart {
	BuildingKind kind;
	const char *name;
	Vec2 at;        ///< x along the heading, z to the left.
	Vec2 half_size;
	double height;
	double turn = 0;
};

struct SiteLayout {
	const char *name; ///< Follows the name of the town.
	std::vector<SitePart> parts;
};

static const SiteLayout &GetLayout(IndustryKind kind)
{
	using enum BuildingKind;
	static const SiteLayout layouts[] = {
		{"Farm", {
			{Barn, "barn", {0, 0}, {14, 7}, 6},
			{House, "house", {44, 16}, {6, 4.5}, 5.5},
			{Silo, "silo", {-29, -10}, {3.5, 3.5}, 13},
		}},
		{"Mill", {
			{Mill, "mill", {0, 0}, {17, 9}, 17},
			{Warehouse, "warehouse", {62, 4}, {14, 8}, 8},
		}},
		{"Coal Mine", {
			{Headframe, "headframe", {0, 0}, {6, 5}, 26},
			{Shed, "winding house", {-24, 0}, {9, 6}, 8},
			{Hall, "washery", {30, 6}, {15, 8}, 14},
			{Heap, "coal heap", {8, 36}, {16, 13}, 9},
			{House, "office", {-26, 28}, {6, 4.5}, 5.5},
		}},
		{"Power Station", {
			{Hall, "turbine hall", {0, 0}, {28, 11}, 18},
			{Chimney, "chimney", {-16, 24}, {3, 3}, 62},
			{Chimney, "second chimney", {12, 24}, {3, 3}, 62},
			{CoolingTower, "cooling tower", {-24, -38}, {15, 15}, 48},
			{CoolingTower, "second cooling tower", {16, -38}, {15, 15}, 48},
			{Heap, "coal heap", {48, 14}, {12, 14}, 7},
		}},
		{"Sawmill", {
			{Hall, "saw hall", {0, 0}, {20, 9}, 9},
			{LogPile, "log pile", {-4, 24}, {14, 6}, 4},
			{Shed, "timber shed", {34, 4}, {9, 11}, 6},
			{Chimney, "chimney", {-26, -4}, {1.5, 1.5}, 22},
		}},
		{"Forest", {
			{Cabin, "cabin", {0, 0}, {5, 4}, 4},
			{LogPile, "log pile", {20, 4}, {9, 5}, 3},
			{Shed, "tool shed", {-15, 8}, {4, 3}, 3.5},
		}},
		{"Oil Refinery", {
			{Column, "distillation column", {0, 0}, {4, 4}, 34},
			{Column, "second column", {14, 0}, {3, 3}, 26},
			{Hall, "pump hall", {-28, 0}, {14, 8}, 9},
			{Tank, "tank", {-28, 34}, {11, 11}, 10},
			{Tank, "second tank", {0, 34}, {11, 11}, 10},
			{Tank, "third tank", {28, 34}, {11, 11}, 10},
			{Chimney, "flare", {36, -8}, {1.5, 1.5}, 44},
		}},
		{"Oil Rig", {
			{RigPlatform, "platform", {0, 0}, {24, 24}, 30},
		}},
		{"Factory", {
			{Hall, "hall", {0, 0}, {26, 12}, 12},
			{Hall, "second hall", {0, 32}, {26, 12}, 12},
			{Chimney, "chimney", {34, 16}, {2, 2}, 40},
			{Warehouse, "warehouse", {-44, 14}, {8, 14}, 8},
		}},
		{"Steel Mill", {
			{Furnace, "blast furnace", {0, 0}, {8, 8}, 38},
			{Furnace, "second furnace", {24, 0}, {8, 8}, 38},
			{Hall, "rolling mill", {10, 32}, {36, 13}, 17},
			{Chimney, "chimney", {-22, 0}, {3, 3}, 55},
			{Heap, "slag heap", {-46, 26}, {12, 13}, 8},
		}},
		{"Oil Wells", {
			{PumpJack, "pump", {0, 0}, {5, 2.5}, 8},
			{PumpJack, "second pump", {30, 10}, {5, 2.5}, 8, 0.4},
			{PumpJack, "third pump", {-24, 22}, {5, 2.5}, 8, -0.5},
			{Tank, "tank", {6, 34}, {7, 7}, 7},
		}},
		{"Bank", {
			{Bank, "building", {0, 0}, {8, 7}, 15},
		}},
		{"Iron Ore Mine", {
			{Headframe, "headframe", {0, 0}, {6, 5}, 24},
			{Hall, "crusher", {28, 0}, {13, 8}, 15},
			{Heap, "ore heap", {24, 32}, {15, 12}, 8},
			{Shed, "workshop", {-22, 12}, {8, 6}, 6},
		}},
		{"Food Processing Plant", {
			{Hall, "hall", {0, 0}, {24, 11}, 11},
			{Silo, "silo", {-31, 2}, {4, 4}, 18},
			{Silo, "second silo", {-31, 13}, {4, 4}, 18},
			{Warehouse, "cold store", {2, 28}, {18, 9}, 9},
			{Chimney, "chimney", {31, 6}, {1.5, 1.5}, 28},
		}},
		{"Paper Mill", {
			{Hall, "paper hall", {0, 0}, {30, 10}, 13},
			{Tank, "pulp tank", {-24, 23}, {8, 8}, 12},
			{Chimney, "chimney", {-6, 20}, {2.5, 2.5}, 46},
			{LogPile, "log pile", {18, 24}, {14, 6}, 5},
			{Warehouse, "warehouse", {42, 6}, {8, 13}, 8},
		}},
		{"Printing Works", {
			{Hall, "printing hall", {0, 0}, {22, 12}, 11},
			{Warehouse, "paper store", {-34, 4}, {9, 12}, 8},
			{Shed, "office", {0, 24}, {12, 6}, 9},
		}},
		{"Gold Mine", {
			{Headframe, "headframe", {0, 0}, {5, 5}, 20},
			{Shed, "winding house", {-20, 0}, {7, 5}, 6},
			{Hall, "stamp mill", {24, 4}, {11, 7}, 13},
			{Heap, "rock heap", {6, 28}, {13, 10}, 6},
		}},
		{"Bank", {
			{Bank, "building", {0, 0}, {8, 7}, 15},
		}},
		{"Farm", {
			{Barn, "barn", {0, 0}, {13, 7}, 5.5},
			{House, "house", {36, 14}, {6, 4.5}, 5},
			{Silo, "maize store", {-26, 8}, {3, 3}, 9},
		}},
		{"Fruit Plantation", {
			{Shed, "packing shed", {0, 0}, {13, 7}, 6},
			{House, "house", {-28, 6}, {6, 4.5}, 5},
			{Shed, "tool shed", {24, 8}, {4, 3}, 3.5},
		}},
		{"Rubber Plantation", {
			{Shed, "drying shed", {0, 0}, {15, 6}, 6},
			{Tank, "latex tank", {24, 6}, {4, 4}, 6},
			{Cabin, "cabin", {-26, 6}, {5, 4}, 4},
		}},
		{"Copper Ore Mine", {
			{Headframe, "headframe", {0, 0}, {6, 5}, 22},
			{Hall, "crusher", {28, 2}, {12, 8}, 14},
			{Heap, "ore heap", {20, 32}, {15, 11}, 8},
			{Shed, "workshop", {-22, 10}, {8, 6}, 6},
		}},
		{"Diamond Mine", {
			{Headframe, "headframe", {0, 0}, {5, 5}, 19},
			{Hall, "sorting hall", {25, 4}, {12, 7}, 10},
			{Heap, "rock heap", {4, 30}, {14, 11}, 7},
			{House, "guard house", {-22, 4}, {5, 4}, 4},
		}},
		{"Water Supply", {
			{Hall, "pump hall", {0, 0}, {11, 7}, 8},
			{Tank, "basin", {26, 4}, {9, 9}, 5},
			{Tank, "second basin", {4, 26}, {9, 9}, 5},
		}},
		{"Factory", {
			{Hall, "hall", {0, 0}, {26, 12}, 11},
			{Hall, "press hall", {-6, 30}, {20, 10}, 13},
			{Chimney, "chimney", {24, 24}, {2, 2}, 38},
			{Warehouse, "warehouse", {44, 6}, {9, 14}, 8},
		}},
		{"Food Processing Plant", {
			{Hall, "hall", {0, 0}, {24, 11}, 10},
			{Silo, "silo", {-31, 2}, {4, 4}, 17},
			{Warehouse, "cold store", {2, 28}, {18, 9}, 9},
			{Chimney, "chimney", {31, 6}, {1.5, 1.5}, 26},
		}},
		{"Bank", {
			{Bank, "building", {0, 0}, {8, 7}, 15},
		}},
		{"Water Tower", {
			{Column, "tank", {0, 0}, {6, 6}, 24},
		}},
		{"Lumber Mill", {
			{Hall, "saw hall", {0, 0}, {15, 8}, 8},
			{LogPile, "log pile", {0, 22}, {13, 6}, 4},
		}},
		{"Candyfloss Forest", {
			{Cabin, "cabin", {0, 0}, {5, 4}, 4},
			{Shed, "spinning shed", {18, 4}, {8, 5}, 5},
			{Tank, "syrup tank", {-15, 6}, {4, 4}, 5},
		}},
		{"Sweet Factory", {
			{Hall, "hall", {0, 0}, {24, 12}, 12},
			{Column, "sugar tower", {-30, 0}, {4, 4}, 26},
			{Column, "toffee tower", {-30, 12}, {4, 4}, 20},
			{Warehouse, "wrapping hall", {4, 30}, {18, 9}, 9},
		}},
		{"Battery Farm", {
			{Barn, "barn", {0, 0}, {13, 7}, 6},
			{Tank, "charging tank", {24, 4}, {5, 5}, 9},
			{Shed, "test shed", {-22, 8}, {6, 5}, 4},
		}},
		{"Cola Wells", {
			{PumpJack, "pump", {0, 0}, {5, 2.5}, 8},
			{PumpJack, "second pump", {26, 12}, {5, 2.5}, 8, 0.5},
			{Tank, "cola tank", {4, 30}, {8, 8}, 8},
		}},
		{"Toy Shop", {
			{Warehouse, "building", {0, 0}, {10, 8}, 11},
		}},
		{"Toy Factory", {
			{Hall, "hall", {0, 0}, {26, 12}, 11},
			{Hall, "paint hall", {-4, 30}, {20, 10}, 14},
			{Chimney, "chimney", {24, 26}, {2, 2}, 32},
			{Warehouse, "toy store", {44, 6}, {9, 14}, 8},
		}},
		{"Plastic Fountains", {
			{Tank, "fountain", {0, 0}, {8, 8}, 5},
			{Tank, "second fountain", {24, 8}, {8, 8}, 5},
			{Shed, "pump house", {-20, 6}, {6, 5}, 5},
		}},
		{"Fizzy Drink Factory", {
			{Hall, "bottling hall", {0, 0}, {24, 11}, 11},
			{Tank, "mixing tank", {-32, 2}, {6, 6}, 14},
			{Warehouse, "bottle store", {4, 28}, {16, 9}, 8},
		}},
		{"Bubble Generator", {
			{Hall, "blower hall", {0, 0}, {12, 9}, 9},
			{Column, "bubble pipe", {18, 0}, {3, 3}, 22},
			{Tank, "soap tank", {0, 22}, {7, 7}, 7},
		}},
		{"Toffee Quarry", {
			{Hall, "crusher", {0, 0}, {13, 8}, 13},
			{Heap, "toffee heap", {4, 28}, {15, 12}, 8},
			{Shed, "workshop", {-24, 4}, {7, 6}, 5},
		}},
		{"Sugar Mine", {
			{Headframe, "headframe", {0, 0}, {6, 5}, 22},
			{Hall, "refining hall", {28, 2}, {12, 8}, 13},
			{Heap, "sugar heap", {18, 32}, {15, 11}, 10},
		}},
	};
	static_assert(std::size(layouts) == INDUSTRY_KINDS);
	return layouts[static_cast<size_t>(kind)];
}

std::vector<Building> IndustryBuildings(IndustryKind kind, const std::string &name, const std::string &place, Vec2 pos, double heading)
{
	const Vec2 along = FromHeading(heading), left = LeftOf(along);
	std::vector<Building> buildings;
	for (const SitePart &p : GetLayout(kind).parts) {
		buildings.push_back({p.kind, name + " " + p.name, place, pos + along * p.at.x + left * p.at.z, WrapAngle(heading + p.turn), p.half_size, p.height});
	}
	return buildings;
}

double IndustryRadius(IndustryKind kind)
{
	double radius = 0;
	for (const SitePart &p : GetLayout(kind).parts) radius = std::max(radius, Length(p.at) + Length(p.half_size));
	return radius;
}

std::string IndustrySiteName(IndustryKind kind, const std::string &town)
{
	return town + " " + GetLayout(kind).name;
}

} // namespace rf
