/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file bridge.h Kinds of bridges. Adapted from src/table/bridge_land.h and src/tunnelbridge_cmd.cpp of OpenTTD. */

#ifndef RIVERFOLD_SIM_BRIDGE_H
#define RIVERFOLD_SIM_BRIDGE_H

#include "planner.h"

#include <string>
#include <vector>

namespace rf {

/** What a kind of bridge can do. */
struct BridgeSpec {
	const char *name;
	int year;          ///< First year in which it can be built.
	int shortest;      ///< Tiles between the two ends.
	int longest;
	int price;         ///< Of each metre, where 192 is the usual price.
	int speed;         ///< km/h
};

const BridgeSpec &GetBridgeSpec(BridgeKind kind);

/** Can this kind of bridge have a length in metres, and be built in a year? */
bool SuitsBridge(BridgeKind kind, double length, int year);
/** All kinds for a length, from slow to fast. */
std::vector<BridgeKind> BridgesFor(double length, int year);
/** The bridge that a planner takes when the player has no wish, or a wish that does not fit: the cheapest one that is fast enough, or else the fastest. */
BridgeKind ChooseBridge(BridgeKind wish, double length, int year, int fast_enough);
/** Give each new bridge its kind, and find those that are longer than allowed. */
void ChooseBridges(const World &world, const Alignment &alignment, std::vector<StructureSpan> &spans, BridgeKind wish, int fast_enough, std::vector<Issue> &issues);
/** Price of a metre at a place, where 1 is usual. */
double BridgePriceAt(const std::vector<StructureSpan> &spans, double station);
/** Highest speed at a place in km/h, or 0 without a limit. */
int BridgeSpeedAt(const std::vector<StructureSpan> &spans, double station);

} // namespace rf

#endif /* RIVERFOLD_SIM_BRIDGE_H */
