// Riverfold: how docks, shipyards and buoys look. The rules say where they are.
#pragma once
#include "industry.h"

namespace rv::art {

constexpr double DOCK_ABOVE = 1.8; ///< The deck above the water.

struct DockArt {
	int size = 1;                ///< 1 landing, 2 quay, 3 harbour with cranes.
	double length = 60;          ///< Along the water.
	double deep = 30;            ///< From the side on land to the side where ships lie.
	double shore = 14;           ///< So many metres of that stand on land. The rest stands on piles.
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	double busy = .5;            ///< 0 to 1: how many goods stand there.
};
/** Origin: the middle of the side where ships lie, at the height of the deck. x points to the water, and y along it. */
WorksLook BuildDock(const DockArt &dock, const Frame &frame);
/** Cranes of a large dock: always the same number of pieces. `work` in seconds since they began for the ship that lies there, 0 at rest. Then their arms lie along the quay, out of the way of ships. */
void PoseDockCranes(const DockArt &dock, const Frame &frame, double work, std::vector<Placement> &out);
/** Bridge for people from the quay to the door of a ship. */
void PoseGangway(V3 quay, V3 ship, std::vector<Placement> &out);

struct ShipyardArt {
	double slip = 62;            ///< From the hall to the gate in the water.
	double above = 1.8;          ///< Its floor above the water.
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
};
constexpr double SHIPYARD_HALF = 22, SHIPYARD_BACK = 26;
/** Origin: the middle of the front of its hall, at the shore, at the height of its floor. x points to the water. */
WorksLook BuildShipyard(const ShipyardArt &yard, const Frame &frame);

/** z = 0 of the frame is the water. It sways a bit with `time`. */
void PoseBuoy(const Frame &frame, double time, std::vector<Placement> &out);

/** 0 to 2: docks of the three sizes, each with a ship. 3: a shipyard and a buoy. `body` gets land and water. */
std::vector<Placement> SampleHarbour(int look, Shape &body);
constexpr int HARBOUR_SAMPLES = 4;

} // namespace rv::art
