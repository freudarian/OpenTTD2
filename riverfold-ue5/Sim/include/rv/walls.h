// Riverfold: walls and steps between a line and the water, or between a line and a hill. See Docs/roads.md.
#pragma once
#include "rv/network.h"

namespace rv {

struct Lands;

/** A wall or steps along one side of a line. Its height is that of the land on both sides: see FacesOf(). Never changed once made. */
struct Wall {
	uint32_t id = 0;
	uint8_t company = 0;                   ///< 0: its company is gone.
	bool steps = false;
	std::vector<Vec2> line;                ///< At most 3 m apart. The water, or the hill, is on the right.
	int32_t wing_a = 0, wing_b = 0;        ///< So many points at the ends go down with the bank, beyond the end of the line.
	bool Healthy() const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.steps); a.Pairs(s.line); a(s.wing_a, s.wing_b); }
};
using WallPtr = std::shared_ptr<const Wall>;

/** A wall or steps beside the first line of a Build. The land between the line and the wall gets the height of the line. */
struct WallRow {
	int32_t apart = 8000;                  ///< Millimetres from the middle of the line to the front, to the left. Less than 0: to the right.
	bool steps = false;
	int32_t cut_a = 0, cut_b = 0;          ///< Millimetres that stay free at the two ends.
	bool operator==(const WallRow &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.apart, s.steps, s.cut_a, s.cut_b); }
};

struct WallPlan {
	std::string problem;
	Vec3 where;
	int64_t cost = 0;                      ///< Cents, before inflation.
	double highest = 0;                    ///< Metres.
	std::vector<Wall> walls;
	std::vector<WallBed> beds;             ///< The land that goes with them.
	std::vector<std::pair<uint32_t, bool>> joined; ///< Older walls that go on in these, and whether that is at their last point.
};
/** Works out the walls beside a line that is not built yet. Safe on any thread. */
WallPlan PlanWalls(const Terrain &land, const Network &net, const Plan &line, const std::vector<WallRow> &rows, const Surroundings &around);

/** What there is to see at each point of a wall. */
struct WallFace {
	Vec2 p, out;                           ///< The place, and the direction to the front.
	double top, foot;                      ///< Heights of the land behind it and in front of it. The foot may be higher: then it holds back a hill.
	double run = 0;                        ///< Metres that steps go out.
	bool seen;                             ///< False where there is nothing to hold back.
};
/** For the picture: again whenever the land here has changed. */
std::vector<WallFace> FacesOf(const Terrain &land, const Wall &wall);
/** The wall whose front is within so many metres, or 0. */
uint32_t WallAt(const Lands &lands, Vec2 p, double reach);

constexpr double WALL_HIGH = 15;           ///< Metres, the highest one.
constexpr int64_t WALL_PRICE = 9000, WALL_HEIGHT_PRICE = 5000; ///< Cents for each metre, and for each metre of height on top of that. Steps cost half as much more.

} // namespace rv
