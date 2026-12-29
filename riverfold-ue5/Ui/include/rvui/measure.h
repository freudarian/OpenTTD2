// Riverfold: length, height difference and area beside the mouse, written in the same way for every tool: those of tools.h, and those that the game has itself. See Docs/tools.md, "Measurements".
#pragma once
#include "rvui/tools.h"
#include <optional>

namespace rvui {

/** What was measured. Metres. What is not there is not told. */
struct Measured {
	double length = 0;                     ///< Along a line.
	std::optional<double> rise;            ///< From its beginning to its end. More than 0: up.
	std::optional<double> steepest;        ///< Of its steepest piece: 0.02 is 2%.
	double wide = 0, deep = 0;             ///< Of a rectangle.
	std::optional<double> height;          ///< Of the land at one place, above the sea.
	std::optional<double> relief;          ///< Between the lowest and the highest place in an area or below a brush.
	std::vector<Row> Rows() const;         ///< Two cells each, as Preview::facts.
};
Measured AlongLand(const rv::Terrain &land, Vec2 a, Vec2 b);           ///< Straight over the land.
Measured OverArea(const rv::Terrain &land, Vec2 a, Vec2 b);            ///< The rectangle between two corners.
Measured AtBrush(const rv::Terrain &land, Vec2 p, double radius);      ///< For all brushes, also those of the game.
std::string AreaText(double square_metres); ///< "2,400 m²", "3.5 hectares"

/* For the tools of the game: a road, track, canal or station that is being planned gets the same words as all others. Show Panel() beside the mouse.
 * @param taste The style of texts. May be null. */
Preview TipOf(const rv::Plan &plan, const Taste *taste = nullptr);
Preview TipOf(const rv::StationPlan &plan, const Taste *taste = nullptr);
/** For depots, signals and all else with an answer of its own. @param cost Cents. */
Preview TipOf(std::string what, bool ok, std::string problem, Vec3 where, int64_t cost, const Taste *taste = nullptr);

} // namespace rvui
