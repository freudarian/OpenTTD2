// Riverfold: the headquarters of a company, from a small office to a tower.
#pragma once
#include "rvart/safe.h"
#include "town.h"

namespace rv::art {

constexpr double HEAD_PAD = 11, HEAD_PAD_ROUND = 9.6; ///< Height of the landing for helicopters above the floor (rv::tune::ROOF_TOP), and its radius.

struct HeadArt {
	int size = 0;               ///< rv::Headquarters::size, 0 to 4.
	uint64_t seed = 0;          ///< The number of the company.
	Frame frame;                ///< Middle of the site of 26 x 26 m, at the height of rv::Headquarters::z, turned by its `turn`. The door looks along x.
	V3 colours[2] = {Rgb(0x2F6B5E), Rgb(0xE3B04B)}; ///< Of the company.
	bool landing = false;       ///< Helicopters land on it: rv::Slab::roof. The pad is part of the model.
	int year = 1950;            ///< When it reached this size. Towers are of stone before 1955, and of glass later.
	double base = 1;            ///< How far the walls must go down below the floor.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`. Empty when it is flat.
	Clime clime = Clime::Mild; bool dry = true; ///< Of the map: logs, clay, palm leaves or toy blocks for the first two sizes, and the stone of its world for all others.
};
/** Works like BuildTown. Safe on any thread. */
TownLook BuildHead(const HeadArt &art);

/** 0 to 4: the sizes. 5 to 9: the same with a landing. 10: the largest one before 1955. 11: all in a row. 20 to 23: the first three in each of the other worlds. */
std::vector<Placement> SampleHead(int which);

} // namespace rv::art
