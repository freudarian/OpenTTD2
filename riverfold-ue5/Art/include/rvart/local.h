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

/** Halls with doors, and terminals. They are made of the same pieces as the houses of their region. */
struct LocalHall {
	Frame frame;                 ///< Middle of the front at the height of the floor. x points out of the doors.
	double width = 17, depth = 14, wall = 6.6;
	std::vector<double> doors{0}; ///< Their middles along y.
	double half = 3.5, high = 5.5; ///< Of a door.
	double span = 6;             ///< About the width of one of its roofs.
	Clime clime = Clime::Cold;
	bool dry = true;
	uint64_t seed = 0;
	V3 accent = Rgb(0x2F6B5E);   ///< Of the company.
};
TownLook BuildLocalHall(const LocalHall &hall);
struct LocalBay {
	Frame frame;                 ///< As for the pieces of a terminal: the middle of the bay on the side of the aircraft.
	double wide = 12;
	bool large = false;          ///< A whole bay of a large terminal, 14 m high. Otherwise only what comes on and before TERMINAL_CITY.
	bool porch = false;          ///< A door to the road stands there.
	bool high = false;           ///< Every second one.
	int end = 0;                 ///< -1 and 1: it also closes that end of the terminal.
	Clime clime = Clime::Cold;
	bool dry = true;
	uint64_t seed = 0;           ///< Of the airport.
	V3 accent = Rgb(0x2F6B5E);
};
TownLook BuildLocalBay(const LocalBay &bay);
double LocalBayTop(const LocalBay &bay); ///< Where a sign can stand on its roof.

} // namespace rv::art
