// Riverfold: colours on the land itself: how fast one may go, how steep it is, whose it is, where cars stand still, and what stops reach. See Docs/windows.md, "Colours on the land".
#pragma once
#include "rv/survey.h"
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
 * The colours around a place. It only reads the world: on the thread of the game, or wherever the world stands still. Slopes come from the land alone: see WashSlopes().
 * @param paint The colour of a company, 0xRRGGBB.
 */
Washed WashLand(const rv::World &world, Wash wash, Vec2 middle, double half, uint8_t company, const rv::SafeFunction<uint32_t(const rv::Company &)> &paint);
/** Of Wash::Slopes. On any thread, as the terrain. */
Washed WashSlopes(const rv::Terrain &land, Vec2 middle, double half);

/** What the colours mean. Owners has none: those are the colours of the companies. */
const std::vector<rv::MapKey> &KeysOf(Wash wash);
/** The same as a part of a window. Without rows for Wash::None. */
Part LegendOf(const rv::World &world, Wash wash);

} // namespace rvui
