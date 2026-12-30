// Riverfold: houses of the south. BuildTown uses them when TownArt::clime is Hot; there is no need to call this.
#pragma once
#include "rvart/town.h"

namespace rv::art {

constexpr double ADOBE_BAY = 3, ADOBE_FLOOR = 3.1, ADOBE_ROUND = .25;
/** Kinds with a look of their own there: homes, shops, inns and flats of up to five floors. */
bool HasAdobe(Town kind);
TownLook BuildAdobe(const TownArt &art);

constexpr double HUT_BAY = 2.4, HUT_FLOOR = 2.75, HUT_DEEP = 1.7, HUT_LIFT = .62; ///< A bay, a floor, a veranda, and how high the lowest floor lies.
/** The same kinds in the rainforest: painted wood on posts, with a veranda and a wide roof of palm leaves or tin. */
TownLook BuildHut(const TownArt &art);

/** Public buildings of the south: town hall, church, school, post office, theatre, museum, hospital, fire station, market and warehouse. */
bool HasSouthHall(Town kind);
/** In the desert of pale blocks with domes, and in the rainforest of painted wood on posts, with roofs above each other. */
TownLook BuildSouthHall(const TownArt &art);

std::vector<Placement> SampleSouth(bool dry);

} // namespace rv::art
