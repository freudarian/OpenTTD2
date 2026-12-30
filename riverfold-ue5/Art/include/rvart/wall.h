// Riverfold: walls and broad steps between a line and the water, or between a line and a hill. The rules say where they are and how high the land is on both sides.
#pragma once
#include "rvart/safe.h"
#include "industry.h"

namespace rv::art {

/** One point of a wall, as rv::FacesOf gives it. */
struct WallPoint {
	double x = 0, y = 0;      ///< On the map: rv::WallFace::p.
	double ox = 1, oy = 0;    ///< The direction to the front: `out`.
	double top = 0, foot = 0; ///< Heights of the land on the side of the line, and in front. A higher foot holds back a hill: then the wall looks to the line.
	double run = 0;           ///< Metres that steps go out.
	bool seen = false;
};
struct WallArt {
	std::vector<WallPoint> points;
	bool steps = false;
	uint64_t seed = 0;
	double busy = .5;         ///< 0: far from everything, with plants. 1: in a town, with lamps, benches and tubs.
	bool rail = true;         ///< A railing where people could fall down. Not along a track.
	SafeFunction<double(double x, double y)> water; ///< Its height, or less than -1000 where there is none. Empty: no water.
	V3 accent = Rgb(0x4F7D70); ///< Of the railing.
};
/** The stones. They follow the line, so the game makes a mesh of them on a worker thread, as for platforms. Heights are those of the map. */
Shape WallBody(const WallArt &wall);
/** Railings, lamps, ladders and plants. `moving` stays empty. */
WorksLook BuildWall(const WallArt &wall);

constexpr double WALL_FRONT = 1.05, WALL_BACK = 1.15; ///< Metres that the model goes out from the line of the wall and back from it. The land has its slope in between.

/** 0: a wall along the water that goes to a hill, 1: steps to the water. `body` gets the stones, land and water. */
std::vector<Placement> SampleWall(int which, Shape &body);

} // namespace rv::art
