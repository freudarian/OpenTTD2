// Riverfold: how docks, shipyards and buoys look. The rules say where they are.
#pragma once
#include "industry.h"

namespace rv::art {

/** How harbours and small airports of a world look: 0 logs, 1 clay, 2 huts with thatch, 3 toys, and -1 as in the mild world. */
constexpr int PortLook(Clime clime, bool dry) { return clime == Clime::Cold ? 0 : clime == Clime::Hot ? (dry ? 1 : 2) : clime == Clime::Toy ? 3 : -1; }

constexpr double DOCK_ABOVE = 1.8; ///< The deck above the water.

struct DockArt {
	int size = 1;                ///< 1 landing, 2 quay, 3 harbour with cranes.
	double length = 60;          ///< Along the water.
	double deep = 30;            ///< From the side on land to the side where ships lie.
	double shore = 14;           ///< So many metres of that stand on land. The rest stands on piles.
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	double busy = .5;            ///< 0 to 1: how many goods stand there.
	bool plain = false;          ///< Goods scattered over the whole deck, and nothing that grows around it, as until version 35.
	Clime clime = Clime::Mild;   ///< Its buildings are those of its world: see PortLook().
	bool dry = true;             ///< Only for Hot: false where jungle grows.
	bool life = false;           ///< People at work, and free sides of the stores with windows. They go into `ways` and `crew` of the look.
	bool wait = false;           ///< Also the places of people who wait, in `people` of the look.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from the frame. With it stones and grass lie where the walls of the dock meet the shore.
};
/** Origin: the middle of the side where ships lie, at the height of the deck. x points to the water, and y along it. */
WorksLook BuildDock(const DockArt &dock, const Frame &frame);
/** Cranes of a large dock: always the same number of pieces. `work` in seconds since they began for the ship that lies there, 0 at rest. Then their arms lie along the quay, out of the way of ships.
 * `share`: 0 at rest to 1 at work, for a slow end when the ship leaves. Below 0 it follows from the first ten seconds of `work`. */
void PoseDockCranes(const DockArt &dock, const Frame &frame, double work, std::vector<Placement> &out, double share = -1);
/** Bridge for people from the quay to the door of a ship. */
void PoseGangway(V3 quay, V3 ship, std::vector<Placement> &out);

struct ShipyardArt {
	double slip = 62;            ///< From the hall to the gate in the water.
	double above = 1.8;          ///< Its floor above the water.
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	bool life = false;           ///< People at work, as for a dock.
	Clime clime = Clime::Mild; bool dry = true; ///< The hall of its world: see WorldOf().
};
constexpr double SHIPYARD_HALF = 22, SHIPYARD_BACK = 26;
/** Origin: the middle of the front of its hall, at the shore, at the height of its floor. x points to the water. */
WorksLook BuildShipyard(const ShipyardArt &yard, const Frame &frame);

/** z = 0 of the frame is the water. It sways a bit with `time`. */
void PoseBuoy(const Frame &frame, double time, std::vector<Placement> &out);

/* ---- Oil rigs at sea. ---- */

constexpr double RIG_HALF_WIDE = 30, RIG_HALF_DEEP = 22, RIG_ABOVE = 14, RIG_LANDING = 160; ///< Of the deck, its height above the water, and the length of the places for ships along both sides.
constexpr double RIG_PAD_FAR = 43.5, RIG_PAD_HIGH = 6; ///< Where helicopters land: from the middle along x, on the end that is further from the flame, and above the deck.
constexpr double WINDSOCK_HIGH = 5.7;
struct RigArt {
	std::vector<WorksPart> parts; ///< As the rules put them, at the height of the deck.
	double deep = 40;             ///< Of the water.
	V3 company = Rgb(0x2C7F86);   ///< Nobody owns it, so choose one for all.
	uint64_t seed = 0;
};
/** Origin: the middle of the deck, on its top. x along its long side. Moving parts and the flame are for when it is busy, as for other industries. */
WorksLook BuildRig(const RigArt &rig, const Frame &frame);
/** Middle of the place for a helicopter. Its x points away from the deck, over the free water. */
Frame RigPad(const RigArt &rig, const Frame &frame);
std::vector<Placement> SampleRig(Shape &body);

/** 0 to 2: docks of the three sizes, each with a ship. 3: a shipyard and a buoy. 4: an oil rig. `body` gets land and water. */
std::vector<Placement> SampleHarbour(int look, Shape &body);
constexpr int HARBOUR_SAMPLES = 5;

} // namespace rv::art
