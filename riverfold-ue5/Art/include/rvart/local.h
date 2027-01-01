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
constexpr double LANE_WIDE = 8.6;    ///< From wall to wall over a narrow lane, for LANE_CLOTH and LANE_ARCH.

struct LocalHall {
	Frame frame;                 ///< Middle of the front at the height of the floor. x points out of the doors.
	double width = 17, depth = 14, wall = 6.6;
	std::vector<double> doors{0}; ///< Their middles along y.
	double half = 3.5, high = 5.5; ///< Of a door.
	double span = 6;             ///< About the width of one of its roofs.
	Clime clime = Clime::Cold;
	bool dry = true;
	uint64_t seed = 0;
};
TownLook BuildLocalHall(const LocalHall &hall);
/** A bay of a terminal, 12 m wide, in its own frame: x = 0 is the wall on the side of the aircraft. */
struct LocalBay {
	bool large = false;          ///< A whole bay of a large terminal, 14 m high. Otherwise only what comes on and before TERMINAL_CITY.
	bool porch = false;          ///< A door to the road stands there.
	bool high = false;           ///< Every second one.
	Clime clime = Clime::Cold;
	bool dry = true;
};
Placement PlaceLocalBay(const LocalBay &bay, const Frame &frame, uint64_t airport, V3 company, double wide);
/** What closes an end of a terminal of large bays, or stands on the last bay. `frame` as for TERMINAL_LARGE_END. */
void AddLocalEnd(std::vector<Placement> &out, const LocalBay &bay, const Frame &frame, uint64_t airport, V3 company);
double LocalBayTop(const LocalBay &bay); ///< Where a sign can stand on its roof.
Placement PlaceLocalHangar(int size, Clime clime, bool dry, const Frame &frame, uint64_t airport); ///< As HANGAR_SMALL + size.
/** The parts of LOCAL_HANGAR to LOCAL_LAST. A tint below 0 is that many times the tint of the whole. */
std::vector<Placement> PartsOfLocal(int piece);

} // namespace rv::art
