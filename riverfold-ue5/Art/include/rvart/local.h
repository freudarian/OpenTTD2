// Riverfold: buildings that belong to their region: steep gables of wood in the cold, thick walls with arches and wind towers in the desert, open houses on posts in the rainforest. Runs in the game.
#pragma once
#include "rvart/town.h"
#include "rvart/station.h"

namespace rv::art {

constexpr double LOCAL_SPAN = 8, LOCAL_RISE = 6, LOCAL_BAY = 3, LOCAL_SHADE = 2.6; ///< Width and height of NORTH_GABLE, width of a bay, and the depth of ARCADE.
bool HasLocal(const TownArt &art);
TownLook BuildLocal(const TownArt &art);
double LocalTop(const TownArt &art); ///< Of the highest wall that a neighbour can touch.
TownLook BuildLocalStation(const StationArt &art);
TownLook BuildLocalPlant(const PlantArt &art);

} // namespace rv::art
