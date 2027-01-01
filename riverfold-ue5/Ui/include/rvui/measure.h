// Riverfold: length, height difference and area beside the mouse, written in the same way for every tool: those of tools.h, and those that the game has itself. See Docs/tools.md, "Measurements".
#pragma once
#include "rv/forecast.h"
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
struct Riding {
	rv::Rider rider;
	std::string name;                      ///< "Blue Arrow". Empty: nothing on sale can use it.
};
/** The train or road vehicle that this company bought last, or an ordinary one of this year. Ask it when somebody begins to draw, not for each place of the mouse. */
Riding RidingOn(const rv::World &world, uint8_t company, rv::Kind kind, rv::Rail rail);
/** What travellers would see along it, and what they pay more for that, with a sign on each stretch that is worth it. One look for each 100 m, of 0.1 ms. @param woods World::Trees(), or null. */
void AddView(Preview &preview, const std::vector<const rv::Plan *> &plans, const rv::Terrain &land, const rv::Woods *woods);
/** How long it takes over these pieces, one after the other, and what holds it up: two facts and a mark. */
void AddRide(Preview &preview, const std::vector<const rv::Plan *> &plans, const Riding &riding);
/* @param purse The money of the player. When it is not enough, the words say how much is short. Null: nobody asks. */
Preview TipOf(const rv::Plan &plan, const Taste *taste = nullptr, const Riding *riding = nullptr, const Purse *purse = nullptr);
Preview TipOf(const rv::StationPlan &plan, const Taste *taste = nullptr, const Purse *purse = nullptr);
/** For depots, signals and all else with an answer of its own. @param cost Cents. */
Preview TipOf(std::string what, bool ok, std::string problem, Vec3 where, int64_t cost, const Taste *taste = nullptr, const Purse *purse = nullptr);
/** Which points of each line the money does not reach: from the first one up to, not with, the second. It is worked out from the ground, bridges and tunnels, so about right.
 * @param plans They are built together. The first one says where the line begins, also for one that runs the other way. */
std::vector<std::pair<size_t, size_t>> BeyondMoney(const std::vector<rv::Plan> &plans, int64_t cash);

} // namespace rvui
