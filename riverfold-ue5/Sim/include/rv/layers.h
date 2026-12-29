// Riverfold: one line with many layers beside it: roads, paths, tracks and rows of trees. See Docs/roads.md.
#pragma once
#include "rv/network.h"
#include "rv/walls.h"
#include "rv/woods.h"

namespace rv {

/** A row of trees beside the first line of a Build. */
struct TreeRow {
	int32_t apart = 12000;            ///< Millimetres from the middle of the line to the middle of the row, to the left. Less than 0: to the right.
	int32_t wide = 6000;              ///< Millimetres.
	TreeKind kind = TreeKind::Mix;
	int32_t cut_a = 0, cut_b = 0;     ///< Millimetres that stay free at the two ends.
	bool operator==(const TreeRow &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.apart, s.wide); a.OrNone(s.kind, TreeKind::Mix); a(s.cut_a, s.cut_b); }
};
constexpr int32_t MOST_BESIDE = 60000; ///< Millimetres from the line to anything beside it.

/** One layer of a design. */
struct Layer {
	enum class What : uint8_t { Grass, Trees, Road, Track, Wall, Steps, COUNT } what = What::Grass; ///< Wall and Steps: down to the water, or up a hill. Only as the last one of a side.
	int32_t wide = 3000;              ///< Millimetres, of grass or trees. A road or track has its own width.
	RoadKind road = RoadKind::Footpath;
	Rail rail = Rail::Plain;
	bool tram = false;
	int8_t one_way = 0;               ///< Seen from the first point of the line to the last one.
	TreeKind tree = TreeKind::Mix;
	bool operator==(const Layer &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.what, s.wide, s.road, s.rail, s.tram, s.one_way); a.OrNone(s.tree, TreeKind::Mix); }
};

/** What lies next to a line, from the middle outwards. Players keep these under a name: Pack() and Unpack() work with them. */
struct Design {
	std::string name;
	std::vector<Layer> left, right;
	bool operator==(const Design &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.left, s.right); }
};
const std::vector<Design> &OwnDesigns(); ///< Those that everybody has.

/** What to put in Build::more, Build::rows and Build::walls. */
struct LayerPlan {
	std::string problem;              ///< Why this design is not possible, for the player.
	std::vector<Draft> more;
	std::vector<TreeRow> rows;
	std::vector<WallRow> walls;
	struct Place { double from, to; }; ///< Metres to the left of the line, or below 0 to the right. from is nearer to the line.
	std::vector<Place> left, right;   ///< For each layer, to draw the cross-section.
};
/** Works out what a design needs beside a line. @param net The network without the line. Safe on any thread. */
LayerPlan LayOut(const Network &net, const Plan &line, const Design &design);

} // namespace rv
