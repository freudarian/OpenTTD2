/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */



/** @file disaster.h Things that go wrong without anybody's fault. Adapted from OpenTTD's src/disaster_vehicle.cpp. */

#ifndef RIVERFOLD_SIM_DISASTER_H
#define RIVERFOLD_SIM_DISASTER_H

#include "vec.h"

#include <cstdint>

namespace rf {

/** Something strange in the air or in the water. Saved games hold these numbers, so add new kinds at the end. */
enum class VisitorKind : uint8_t {
	Airship,        ///< Crosses the map.
	SmallUfo,       ///< Looks around, and leaves when it finds nothing to chase.
	Jet,            ///< Attacks an oil refinery.
	Helicopter,     ///< Attacks a factory.
	BigUfo,         ///< Lands on a railway.
	UfoHunter,      ///< Destroys the big UFO, and everything around it.
	SmallSubmarine, ///< Only sails around.
	BigSubmarine,
	End
};

enum class VisitorStage : uint8_t {
	Passing,   ///< On its way, or looking for something.
	Attacking, ///< Shooting at an industry, or on its way to a railway.
	Burning,   ///< The industry burns.
	Landed,
	Leaving,
	End
};

struct Visitor {
	VisitorKind kind = VisitorKind::Airship;
	VisitorStage stage = VisitorStage::Passing;
	Vec2 pos;
	double height = 0;  ///< Above the same level as the ground.
	double heading = 0;
	Vec2 goal;          ///< Of an UFO.
	uint32_t age = 0;   ///< Steps, or places that an UFO visited.
	uint32_t target = 0; ///< Number of the industry, or of the big UFO.
};

namespace rules {
	constexpr double VISITOR_SPEED = 1.85;        ///< Metres in each step. OpenTTD moves them a sixteenth of a tile in each tick.
	constexpr double VISITOR_HEIGHT = 120;        ///< Above the ground.
	constexpr uint32_t DISASTER_DAYS = 730;       ///< At least, between two disasters.
	constexpr uint32_t MORE_DISASTER_DAYS = 512;  ///< Up to this much later.
}

} // namespace rf

#endif /* RIVERFOLD_SIM_DISASTER_H */
