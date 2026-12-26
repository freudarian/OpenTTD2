/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file houses.h Models of the buildings of towns, put together by rules. Uses no engine and changes nothing in the simulation. */

#ifndef RIVERFOLD_ART_HOUSES_H
#define RIVERFOLD_ART_HOUSES_H

#include "parts.h"

namespace rf {
struct House;
class World;
}

namespace rf::art {

/** Small details depend on the seed. The same input always gives the same model. */
Model BuildHouse(uint8_t type, uint64_t seed, const Place &place, Detail detail);

/** Look around a house of a town. */
Place PlaceOf(const World &world, const House &house);
uint64_t SeedOf(const House &house);
/** Finished house in its own axes: x to the street and z along it. The game turns it to its heading. */
Model BuildHouse(const World &world, const House &house, Detail detail);

/* ---- For the files that make houses. ---- */

/** Walls below and above, and whether the upper floor has a timber frame. */
struct Scheme {
	Material low, high;
	bool timber = false;
};

/** What small houses of one kind have in common. */
struct HomeStyle {
	std::vector<Scheme> schemes;
	std::vector<Finish> roofs{{Material::Clay, {}}, {Material::Clay, {}}, {Material::Slate, {}}};
	double low_pitch = 42, high_pitch = 53;
	int floors = 2;
	double storey = 2.6;
	std::optional<Finish> wall; ///< The same for all walls, instead of a colour from the seed.
	bool verandah = false;
	bool wings = true;          ///< May have a wing at the street or a low part beside it.
	bool chimney = true;
};
void AddHome(Builder &b, uint64_t seed, const Place &place, const HomeStyle &style);
void AddGarden(Builder &b, Dice &plan, const Place &place, double door, double path, double x0, double x1, double y0);
/** Fence, wall or hedge that follows the ground. Kinds: 0 pickets, 1 wall, 2 hedge, 3 rails. Two that meet share a post, so one leaves it out. */
void AddBoundary(Builder &b, const Place &place, int kind, Vec2 from, Vec2 to, Tint colour, bool first_post = true, bool last_post = true);

} // namespace rf::art

#endif /* RIVERFOLD_ART_HOUSES_H */
