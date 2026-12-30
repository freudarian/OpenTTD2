// Riverfold: one line with many layers beside it: roads, paths, tracks and rows of trees. See Docs/roads.md.
#pragma once
#include "rv/network.h"
#include "rv/walls.h"
#include "rv/woods.h"

namespace rv {

/** A row of trees beside the first line of a Build. */
struct TreeRow {
	int32_t apart = 12000;            ///< Millimetres from the middle of the line to the middle of the row, towards Vec2::Left(): at the right hand of who looks along the line, see EAST. Less than 0: at the left.
	int32_t wide = 6000;              ///< Millimetres.
	TreeKind kind = TreeKind::Mix;
	int32_t cut_a = 0, cut_b = 0;     ///< Millimetres that stay free at the two ends.
	bool operator==(const TreeRow &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.apart, s.wide); a.OrNone(s.kind, TreeKind::Mix); a(s.cut_a, s.cut_b); }
};
constexpr int32_t MOST_BESIDE = 60000; ///< Millimetres from the line to anything beside it.

/** Building plots beside the first line of a Build: the town puts its houses here first, and they stay within the strip. */
struct PlotRow {
	int32_t apart = 20000;            ///< Millimetres from the middle of the line to the middle of the strip, towards Vec2::Left(): at the right hand of who looks along the line, see EAST. Less than 0: at the left.
	int32_t wide = 24000;             ///< Millimetres, MIN_PLOTS or more.
	uint8_t wish = 0;                 ///< A Wish of town.h: what for.
	uint8_t floors = 0;               ///< At most so many. 0: as the town likes.
	uint8_t dense = 1;                ///< 0 loose, 1 as usual, 2 tight.
	int32_t cut_a = 0, cut_b = 0;     ///< Millimetres that stay free at the two ends.
	bool operator==(const PlotRow &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.apart, s.wide, s.wish, s.floors, s.dense, s.cut_a, s.cut_b); }
};
constexpr int32_t MIN_PLOTS = 14000;   ///< Millimetres.

/** One layer of a design. */
struct Layer {
	enum class What : uint8_t { Grass, Trees, Road, Track, Wall, Steps, Plots, COUNT } what = What::Grass; ///< Wall and Steps: down to the water, or up a hill. Only as the last one of a side.
	int32_t wide = 3000;              ///< Millimetres, of grass, trees or plots. A road or track has its own width.
	RoadKind road = RoadKind::Footpath;
	Rail rail = Rail::Plain;
	bool tram = false;
	int8_t one_way = 0;               ///< Seen from the first point of the line to the last one.
	TreeKind tree = TreeKind::Mix;
	uint8_t wish = 0, floors = 0, dense = 1; ///< For plots, as in PlotRow.
	bool operator==(const Layer &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.what, s.wide, s.road, s.rail, s.tram, s.one_way); a.OrNone(s.tree, TreeKind::Mix); a.Since(3, s.wish); a.Since(3, s.floors); a.Since(3, s.dense); }
};

/** What lies next to a line, from the middle outwards. Players keep these under a name: Pack() and Unpack() work with them. */
struct Design {
	std::string name;
	std::vector<Layer> left, right;
	bool operator==(const Design &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.left, s.right); }
};
const std::vector<Design> &OwnDesigns(); ///< Those that everybody has.

/** What to put in Build::more, Build::rows, Build::walls and Build::plots. */
struct LayerPlan {
	std::string problem;              ///< Why this design is not possible, for the player.
	std::vector<Draft> more;
	std::vector<TreeRow> rows;
	std::vector<WallRow> walls;
	std::vector<PlotRow> plots;
	struct Place { double from, to; }; ///< Metres to the right of the line, or below 0 to the left. from is nearer to the line.
	std::vector<Place> left, right;   ///< For each layer, to draw the cross-section.
};
/** Works out what a design needs beside a line. @param net The network without the line. Safe on any thread. */
LayerPlan LayOut(const Network &net, const Plan &line, const Design &design);

} // namespace rv
