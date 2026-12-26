// Riverfold: what stands along roads and tracks: signals, depots, level crossings and bridges. The rules say where, and what they show.
#pragma once
#include "industry.h"

namespace rv::art {

/* ---- Signals. ---- */

struct SignalArt {
	enum class Kind : uint8_t {
		Path,     ///< Red arm with a white band.
		OneWay,   ///< The same, with an arrow below it.
		Block,    ///< Red arm with a notch in its end.
		Entrance, ///< Yellow arm with a notch.
		Exit,     ///< Red arm with a ring.
		Combined, ///< Entrance and exit above each other.
		End
	} kind = Kind::Path;
	enum class Look : uint8_t { Arms, Lights } look = Look::Arms; ///< Arms in the early years, and lights later.
	double clear = 0;       ///< 0 red to 1 green. Let it move in about .6 s; what shows a colour changes at .5.
	bool hanging = false;   ///< It stands on a gantry instead of the ground, and is lower.
};
constexpr double SIGNAL_BESIDE = 2.6; ///< From the middle of the track to the post.
/** Pieces of a signal, always the same number for the same kind and look. x points to the train that reads it, and z = 0 is the ground, or the deck of the gantry. */
void PoseSignal(const SignalArt &signal, const Frame &frame, std::vector<Placement> &out);
struct SignalLight { V3 at; V3 colour; }; ///< In the frame of the signal. It shines along x.
std::vector<SignalLight> LightsOf(const SignalArt &signal);
/** Gantry over tracks, from the foot of one leg to that of the other. Hang signals at `GANTRY_HIGH` above it. */
std::vector<Placement> BuildGantry(V3 a, V3 b);
constexpr double GANTRY_HIGH = 6.6;

/* ---- Depots. ---- */

struct DepotArt {
	int tracks = 1;            ///< 1 to 6, beside each other.
	double length = 24;
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
};
constexpr double DEPOT_TRACK = 6.5; ///< Between the tracks of a depot.
/** x points out of the doors, along the track, and x = 0 is the wall with the doors. The first track lies at y = 0 and the others follow along y. z = 0 is the height of the track. */
WorksLook BuildDepot(const DepotArt &depot, const Frame &frame);
/** The two leaves of the door of a track. `open` goes from 0 to 1. */
void PoseDoors(const DepotArt &depot, const Frame &frame, int track, double open, std::vector<Placement> &out);

/* ---- Level crossings. ---- */

struct CrossingArt {
	/** The road: x along it, y to the left and z up, at a distance from the middle of the crossing. */
	std::function<Frame(double s)> road;
	double angle = Pi / 2;     ///< From the road to the track, more than 0 and less than Pi.
	std::vector<double> tracks{0}; ///< Where the tracks lie, in metres across them, further along the road is more. Planks lie between their rails.
};
/** Posts, signs and planks, which stand still. The road lies .02 m below the top of the rails, as in the rules. */
std::vector<Placement> BuildCrossing(const CrossingArt &crossing);
/** Four arms and eight lamps. `closed` goes from 0 to 1, and `time` in seconds makes the lamps blink while they are not open. */
void PoseCrossing(const CrossingArt &crossing, double closed, double time, std::vector<Placement> &out);

/* ---- Bridges. ---- */

constexpr double ARCH_SPAN = 12, ARCH_FOOT = 6.5, PIER_WIDE = 2.4, PIER_TALL = 3, GIRDER_DEEP = 1.5, FLOOR_LONG = 4, RAIL_LONG = 2; ///< Sizes of the pieces.

struct BridgeArt {
	bool road = false;                    ///< Or a track.
	enum class Style : uint8_t { Best, Stone, Steel } style = Style::Best; ///< Best: arches of stone where they fit, or else steel.
	std::function<Frame(double s)> along; ///< The line at a distance along it: x forward and y to the left. Heights as in the rules.
	double from = 0, to = 100;            ///< The part that is a bridge.
	std::function<double(double x, double y)> ground;
	std::function<bool(double s)> free;   ///< Whether a pillar can stand there. Empty when there is nothing below.
};
struct BridgeLook {
	std::vector<Placement> still;
	std::vector<Mark> marks;
	bool stone = false;
	std::vector<double> pillars;          ///< Where they stand.
};
BridgeLook BuildBridge(const BridgeArt &bridge);
/** From the middle to the outside of a bridge. */
constexpr double BridgeHalf(bool road) { return road ? 6.78 : 2.62; }

/* ---- Samples. ---- */

/** A track over a valley on arches, and a road beside it on steel. `body` gets the road, the track and nothing else. */
std::vector<Placement> SampleBridges(Shape &body);
double SampleValley(double x, double y);
/** A depot with two tracks, signals of all kinds, and a level crossing. */
std::vector<Placement> SampleYard(Shape &body, double closed);

} // namespace rv::art
