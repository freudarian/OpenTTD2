// Riverfold: the part of a bridge that opens for ships, with its piers, the house of the bridge keeper, barriers and lamps. The rules say where, and how far it is open.
#pragma once
#include "rvart/safe.h"
#include "line.h"

namespace rv::art {

struct LeafArt {
	bool road = false;                    ///< Or a track.
	BridgeArt::Style style = BridgeArt::Style::Auto; ///< Of the bridge beside it: only colours and the house follow it.
	SafeFunction<Frame(double s)> along; ///< As for the bridge.
	double s = 0, half = 15;              ///< The middle of the part that opens, and half its length. As in rv::Leaf.
	/* The road, as in rv::RoadSpec. */
	double asphalt = 4, side = 2.4, kerb = .14;
	std::vector<double> dashes{0}, lines; ///< Where white lines lie, in metres to the left: broken and whole ones.
	std::vector<double> rails;            ///< For trams: the middle of each lane with rails. A track needs none.
	V3 surface{1, 1, 1};                  ///< Multiplies the colour of the asphalt.
	Way way = Way::Rails;                 ///< Of a track.
	bool left = true, right = true;       ///< Whether there are `LEAF_ROOM` metres free beside the bridge. Leave a side out where another bridge lies close to it.
	double water = NAN;                   ///< Its height, for wood that keeps ships off the piers.
	SafeFunction<double(double x, double y)> ground;
	double Side() const { return this->road ? this->asphalt + this->side + .38 : BridgeHalf(false); } ///< From the middle to the outside. Give it to BridgeArt::half too.
};
constexpr double LEAF_BACK = 6, LEAF_FRONT = 2.4; ///< So far each pier reaches from the end of the gap: under the bridge, and into the gap.
constexpr double LEAF_ROOM = 5;           ///< Beside the bridge, for the house. The other side needs 1.3 m.
constexpr double LEAF_SINGLE = 30;        ///< Up to this length it is one piece that turns around its first end.
constexpr double LEAF_ANGLE = 75 * Pi / 180;

/** All that stands still. */
WorksLook BuildLeaf(const LeafArt &leaf);
/** All that moves or changes, always the same number of pieces for the same leaf. `up`: 0 closed to 1 open, as in rv::Leaves::Up. `shut`: 0 to 1 for the barriers, and `time` in seconds makes red lamps blink. */
void PoseLeaf(const LeafArt &leaf, double up, double shut, double time, std::vector<Placement> &out);
/** Bridges that open, to look at. 0: a road of stone and a track, 1: the same half open, 2: open, 3: an avenue of iron with trams, 4: timber and a monorail. */
std::vector<Placement> SampleLeaf(int which, Shape &body);

} // namespace rv::art
