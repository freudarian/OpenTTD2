// Riverfold: the feast for a first arrival, statues of companies, and waypoints. Runs in the game.
#pragma once
#include "rvart/safe.h"
#include "build.h"

namespace rv::art {

/* ---- The first vehicle at a new station. ---- */

struct FeastArt {
	SafeFunction<Frame(double s)> along; ///< The edge of a platform, a pavement or a quay, at the height where people stand: x away from the vehicles, y along it, z up.
	double from = 0, to = 40;
	double depth = 4;             ///< Room for people behind the edge.
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	SafeFunction<bool(double s, double x)> taken; ///< Where a building, a post or stairs stand. Empty: all is free.
};
/** Strings of flags, an arch with flowers, and people with a small band. Use PoseCrew(crew, false, …). Show it for as long as the news about the first arrival is new. */
SiteLook BuildFeast(const FeastArt &feast);
constexpr int CONFETTI = 60;
/** Paper that falls over the people, always CONFETTI pieces; `seconds` since the vehicle arrived. -1 for those that are gone. */
void PoseConfetti(const FeastArt &feast, double seconds, std::vector<Placement> &out);

/* ---- Statues. ---- */

/** The owner of a company, in a town that is thankful. x is where the statue looks; it needs 2 m around it. */
std::vector<Placement> BuildStatue(const Frame &frame, V3 company, Clime clime = Clime::Mild, bool dry = true);
/** Places for several of them around the middle of a square, looking outwards. */
std::vector<Frame> StatuePlaces(const Frame &middle, double radius, int many);

/* ---- Waypoints. ---- */

/**
 * Beside a track or a road where vehicles are told to pass.
 * @param edge Rails: the middle of the track at the top of the rails. Roads: the edge of the asphalt. x points back to who comes, z up.
 * The name is written by the game on both sides of the board: WAY_BOARD_AT is its middle in the frame of the first piece, 1.9 m wide and .42 m high.
 */
std::vector<Placement> BuildWaypoint(const Frame &edge, bool rails, V3 company);
constexpr V3 WAY_BOARD_AT{0, 0, 2.55};

/** 0 a feast on a platform, 1 statues, 2 waypoints. */
std::vector<Placement> SampleFeast(int which, double seconds, Shape &body);

} // namespace rv::art
