// Riverfold: colours on the land itself: how fast one may go, how steep it is, whose it is, where cars stand still, what stops reach, where an airport may stand, which ships fit, how high it is, and where you may drive. See Docs/windows.md, "Colours on the land".
#pragma once
#include "rv/survey.h"
#include "rv/water.h"
#include "rvui/sheet.h"

namespace rvui {

struct WashSpec { const char *icon, *name, *tip; };
const WashSpec &SpecOf(Wash wash);

/** A line along a road or a track, as wide as it is. */
struct Stripe {
	std::vector<rv::Vec3> line;
	double half = 0;                       ///< Metres to each side.
	uint32_t rgb = 0;
};
/** Squares on the ground: 0xAARRGGBB, one row after the other from the corner with small x and small y. 0: nothing there. */
struct WashField {
	Vec2 low;
	double side = 0;                       ///< Metres of one square.
	int across = 0;                        ///< In a row, and in a column.
	std::vector<uint32_t> cells;
};
struct Washed {
	Wash wash = Wash::None;
	Vec2 middle;
	double half = 0;
	std::vector<Stripe> stripes;
	WashField field;
	size_t Points() const;
};

inline constexpr double WASH_WIDEST = 4000; ///< Metres to each side of the middle. Beyond it the map window shows more.
/** How far to look when the camera is so far away. In steps, so that it does not begin again with each move of the wheel. */
double WashHalf(double distance);

/**
 * The colours around a place. It only reads the world: on the thread of the game, or wherever the world stands still. Slopes and heights come from the land alone: see WashGround().
 * @param paint The colour of a company, 0xRRGGBB.
 */
Washed WashLand(const rv::World &world, Wash wash, Vec2 middle, double half, uint8_t company, const rv::SafeFunction<uint32_t(const rv::Company &)> &paint);
/** These need only the land, so WashGround() may make them on any thread. */
inline bool OnlyLand(Wash wash) { return wash == Wash::Slopes || wash == Wash::Heights || wash == Wash::Scenic; }
Washed WashGround(const rv::Terrain &land, Wash wash, Vec2 middle, double half, const rv::Woods *woods = nullptr); ///< The woods, only for Scenic: World::Trees().
double LineStep(double half);              ///< Metres from one line of equal height to the next, for a square of this size.

/** The largest airport that the towns accept with its middle here: 1 to 4 as in FieldOf(). 0: none. By its noise, or by their number: what the game was set to. How it is turned matters a little too, so near a limit it is a guess. */
class Quiet {
public:
	Quiet(const rv::World &world, Vec2 middle, double half); ///< For places in this square.
	int Largest(Vec2 p) const;
private:
	struct Ear { Vec2 p; int32_t room; };  ///< A town, and how much more noise it bears.
	std::vector<Ear> ears;
	bool counts = false;                   ///< A fixed number for each town: `room` is how many more it takes.
};
/** The largest kind of ship that a point of the chart lets through: 4 every one, 3 up to large ones, 2 coasters, 1 river boats, 0 none. */
int ShipsAt(uint8_t depth, uint8_t head);
int ShipClass(const rv::ShipSize &size);
std::vector<rv::ShipModel> ShipsNow(const rv::World &world); ///< On sale in this year.

/** What the colours mean. Owners has none: those are the colours of the companies. */
const std::vector<rv::MapKey> &KeysOf(Wash wash);
/** The same as a part of a window. Without rows for Wash::None. */
Part LegendOf(const rv::World &world, Wash wash);

/** For who is colour-blind (Taste::clear): a colour of a legend as one that can still be told apart, with a pattern over it. The same for the map, the land and their legends, so that they always look alike.
 * Other colours, such as those of companies, stay. See Docs/windows.md, "For who is colour-blind".
 * @param argb The usual colour. What stands above its lowest 24 bits stays.
 * @param x, y Which point of the picture, square of the land or piece of the line: the pattern comes again after 24. */
uint32_t ClearAt(uint32_t argb, int x, int y);

} // namespace rvui
