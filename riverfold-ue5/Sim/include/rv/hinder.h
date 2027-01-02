// Riverfold: everything that is in the way of a building that a player holds, for the picture: see Docs/stations.md.
#pragma once
#include "rv/around.h"

namespace rv {

/** Collects what a plan finds in the way. Each plan asks the same questions as always. Only when it is shown it goes on after the first answer, and tells this one of each. */
class Reds {
public:
	using Why = Hindrance::Why;
	explicit Reds(bool on) : on(on) {}
	bool on; ///< False: for a command, or the many tries of a rival. Then nothing is kept, and the plan stops at the first answer. All of these give it back.

	/** One square of the ground. Squares beside each other become one. @param along Its direction. @param deep Metres in that direction. @param wide Metres across it. */
	bool Spot(Vec3 p, Vec2 along, double deep, double wide, Why why);
	bool Box(Vec3 middle, Vec2 way, double wide, double deep, double high, Why why); ///< Something that stands there, once. Like Outline::Of.
	bool Thing(const Surroundings &around, Vec3 p, double room, Vec2 along, double deep, double wide); ///< What Surroundings::InTheWay found.
	bool Site(const WorksSite &s);      ///< An industry.
	bool House(const Building &b);
	bool House(const rv::House &h);
	bool Line(const Edge &e, size_t i); ///< This point of a road, track or canal.
	void All(const Outline &o, Why why) { if (this->on && o.corners.size() > 2) this->made.push_back({why, o.corners, 0}); } ///< The whole ground: too steep, for example.
	/** @param where Where the plan was refused. Something is red there, unless it is where the player points: then the reason has no place of its own. */
	std::vector<Hindrance> Take(Vec3 where, Vec2 mouse);

private:
	struct Strip { Vec3 p; Vec2 along, across; double deep, wide, from, to, rows; Why why; }; ///< Squares in a row beside p, from and to in metres across it, and rows of the same width behind it.
	std::vector<Strip> strips;
	std::vector<Hindrance> made;                                  ///< Boxes and whole grounds.
	struct Piece { const Edge *edge; size_t from, to; };
	std::vector<Piece> lines;
};

} // namespace rv
