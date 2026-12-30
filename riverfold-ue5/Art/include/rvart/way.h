// Riverfold: the beam of a monorail and the guideway of a maglev, with their switches, crossings and ends. The rules say where they lie.
#pragma once
#include "rvart/safe.h"
#include "line.h"

namespace rv::art {

constexpr double RAIL_HIGH = .15; ///< Top of the rails above the line of the rules. Vehicles have z = 0 here, whatever they ride on.
constexpr double BEAM_HIGH = .40, BEAM_HALF = .36;   ///< The beam: its top above the place of the rails, and half its width.
constexpr double GLIDE_HALF = 1.32;                  ///< Half the width of the guideway. Its top lies where that of rails is.

/* ---- Leaning in bends. ---- */

/** How far a track leans for a bend of 1 / radius, in radians, more than 0 for a bend to the left. Up to 8 degrees for a beam and 16 for a guideway. */
double LeanOf(Way way, double bend);
/**
 * The same at a place along a track, so that it comes and goes slowly. Track and trains must both use this.
 * @param bend 1 / radius at a place, also a bit before and behind the edge. More than 0 to the left.
 * @param level Metres to the nearest place that must be level: a platform, a switch, a crossing, a road or an end. It leans fully from LEAN_ROOM on.
 */
double LeanAt(Way way, const SafeFunction<double(double s)> &bend, const SafeFunction<double(double s)> &level, double s);
constexpr double LEAN_ROOM = 40;
/** Where a vehicle rides: `along` is the line as in the rules, upright. Give this frame to PoseCar. */
Frame OnWay(Way way, const Frame &along, double lean);

/* ---- Plain track. ---- */

enum class WayBed : uint8_t { Ground, Bridge, Tunnel };
struct WayArt {
	Way way = Way::Beam;                  ///< Nothing is made for rails.
	SafeFunction<Frame(double s)> along; ///< The line, as for a bridge: x forward and y to the left, at the height of the rules.
	double from = 0, to = 100;
	SafeFunction<double(double s)> lean; ///< From LeanAt. Empty: level.
	SafeFunction<WayBed(double s)> bed;  ///< Empty: on the ground.
	SafeFunction<double(double s)> sink; ///< Lies so much lower. Only where guideways lie in each other; see SinkOf.
};
/** The track itself, as part of a mesh for each edge. The game keeps its bank of stones, and leaves out rails and sleepers. */
void PaveWay(const WayArt &art, Shape &out);
/** Feet, joints and coils, which are pieces. */
std::vector<Placement> DressWay(const WayArt &art);
/** Buffer at the end of a track. x points to where it would go on. */
void AddWayEnd(Way way, const Frame &end, std::vector<Placement> &out);

/* ---- Switches. ---- */

struct SwitchArt {
	Way way = Way::Beam;
	std::vector<SafeFunction<Frame(double s)>> legs; ///< Two or three tracks that leave the node on the same side. s = 0 is the node, and x points away from it.
};
/** So far from the node the tracks are one switch. Their plain track begins here, and they must be level up to here. */
double SwitchReach(const SwitchArt &art);
/** The ground plate of a beam's switch, or the guideways of all legs. */
void PaveSwitch(const SwitchArt &art, double reach, Shape &out);
/** What moves: the beam bends from one leg to another while `t` goes from 0 to 1, best in 2 s. On a guideway, lamps show the way. Always the same number of pieces for the same switch. */
void PoseSwitch(const SwitchArt &art, double reach, int from, int to, double t, std::vector<Placement> &out);

/* ---- Two tracks that cross. ---- */

struct CrossArt {
	Way way = Way::Beam;
	SafeFunction<Frame(double s)> first, second; ///< s = 0 is the middle of the crossing for both.
};
/** Leave out the plain track so far to both sides of the middle, of both tracks. */
double CrossReach(const CrossArt &art);
void PaveCross(const CrossArt &art, Shape &out);
/** The two beams. The one that a train needs is up: `turn` 0 for the first and 1 for the second, best in 1.5 s. Nothing on a guideway. */
void PoseCross(const CrossArt &art, double turn, std::vector<Placement> &out);

/** For a level crossing with a road: leave out the plain beam so far to both sides of the middle of the road. 0 for a guideway, which goes through. */
double RoadReach(const CrossingArt &crossing);

/** 0 a beam and 1 a guideway: bends, a switch, a crossing, a road, an end, a bridge and a tunnel, with trains. 2 and 3: a depot, a platform and a road for each. */
std::vector<Placement> SampleWay(int which, Shape &body);

} // namespace rv::art
