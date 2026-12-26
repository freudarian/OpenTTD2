/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file industries.h Models of the buildings of industries and landmarks, put together by rules. Uses no engine and changes nothing in the simulation. */

#ifndef RIVERFOLD_ART_INDUSTRIES_H
#define RIVERFOLD_ART_INDUSTRIES_H

#include "parts.h"

#include "sim/industry_types.h"

namespace rf {
struct Building;
class World;
}

namespace rf::art {

/**
 * Model of one building, in its own axes: z along the heading, y up and x to the right of the heading.
 * The machines are `Model::pieces`; the game decides when they run.
 * @param kind The industry that it belongs to, or IndustryKind::End.
 */
Model BuildBuilding(IndustryKind kind, const Building &building, uint64_t seed, const Place &place, Detail detail);

/** Look around a building. */
Place PlaceOf(const World &world, const Building &building);
uint64_t SeedOf(const Building &building);
/** The industry that a building of World::Buildings() belongs to, or IndustryKind::End. */
IndustryKind IndustryOf(const World &world, uint32_t building);
/** The game turns it to its heading. The origin is on the ground, or for a rig on the surface of the sea. */
Model BuildBuilding(const World &world, uint32_t building, Detail detail);

/** Site of an industry that is still being built. @param done From 0 to 1. The model has the size of the building that comes. */
Model BuildSite(const Building &building, uint64_t seed, const Place &place, double done, Detail detail);
/** For one of World::Buildings() that belongs to an industry with Industry::unfinished. The model changes with each of its periods. */
Model BuildSite(const World &world, uint32_t building, Detail detail);

} // namespace rf::art

#endif /* RIVERFOLD_ART_INDUSTRIES_H */
