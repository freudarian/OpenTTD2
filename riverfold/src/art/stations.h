/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file stations.h Models of stations, stops, depots and waypoints, put together by rules. Uses no engine and changes nothing in the simulation. */

#ifndef RIVERFOLD_ART_STATIONS_H
#define RIVERFOLD_ART_STATIONS_H

#include "parts.h"

#include "sim/economy.h"

namespace rf {
class World;
}

namespace rf::art {

/** What a stop looks like. */
struct StopStyle {
	enum class Region : uint8_t { Temperate, Arctic, Tropic, Toyland } region = Region::Temperate;
	Tint paint{.16, .42, .50}; ///< Of the company.
	int size = 1;              ///< 0 for one more platform of a station, 1 for a halt, 2 with two floors and 3 with a clock tower.
	double length = rules::FACILITY_LENGTH;
	bool swap = false;         ///< The station building stands at the other end.
};

/**
 * Model in straight axes: x along the track or road, y away from it and z up from the rails or road.
 * A platform is on the side of positive y. Stops at a road have both sides.
 */
Model BuildStop(FacilityKind kind, const StopStyle &style, uint64_t seed, const Place &place, Detail detail, std::function<P3(P3)> bend = {});

/** Model with its place in the world. */
struct Placed {
	Model model;
	Vec3 origin;
	double heading = 0; ///< Turn it with Frame::Upright(origin, heading).
};
/** @param paint Colour of the company, in sRGB. */
Placed BuildStop(const World &world, const Facility &facility, Tint paint, Detail detail);

} // namespace rf::art

#endif /* RIVERFOLD_ART_STATIONS_H */
