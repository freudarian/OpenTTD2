// Riverfold: the great works that a town asks for: a park, a market hall, a theatre and a stadium, and their building sites. Runs in the game.
#pragma once
#include "rvart/safe.h"
#include "build.h"
#include "goods.h"
#include <array>

namespace rv::art {

constexpr int GREAT_WORLDS = 5;
/** 0 mild, 1 north, 2 desert, 3 rainforest, 4 toys: which of the five looks of a part of a great work. */
constexpr int WorldOf(Clime clime, bool dry) { return clime == Clime::Cold ? 1 : clime == Clime::Hot ? (dry ? 2 : 3) : clime == Clime::Toy ? 4 : 0; }

constexpr double GREAT_BAY_WIDE = 6, GREAT_WALL = 8, GREAT_SPAN_HALF = 8, GREAT_CROWN = 8, GREAT_CLOCK = 15.4; ///< Width and height of a wall, half the span of a roof, radius of a dome with windows, and the height of the clocks of a tower.
constexpr double GREAT_STAND = 20, GREAT_TURN = 4; ///< Depth of a stand, and the radius of the corners of the field.

enum class Great : uint8_t { Park, MarketHall, Theatre, Stadium, End };
struct GreatSize { double width, depth; };
/** The usual plot. Every plot from 80% to 125% of it works. The width lies along the street. */
constexpr GreatSize SizeOf(Great kind) { return kind == Great::Park ? GreatSize{90, 70} : kind == Great::MarketHall ? GreatSize{56, 36} : kind == Great::Theatre ? GreatSize{44, 58} : GreatSize{130, 100}; }

constexpr int GREAT_STEPS = 6, GREAT_PARTS = 6;
constexpr int GREAT_WISH = -1; ///< Before step 0, while the town only asks: a dotted line around the plot, and a small flag.
constexpr int GREAT_HEAPS = 12;
/** A kind of goods that the town asks for, and how much of it is there. The picture changes when HeapsOf changes. */
struct GreatGoods {
	Goods look = Goods::Crates;       ///< As for rvart/wait.h.
	V3 colour{1, 1, 1};
	double share = 0;                 ///< 0 to 1.
	bool asked = false;               ///< Without any: mixed heaps that grow with `part`.
};
int HeapsOf(double share);
struct GreatArt {
	Great kind = Great::Park;
	/** GREAT_WISH, or 0 fence and goods, 1 foundation, 2 frame, 3 walls, 4 roof, 5 finished. */
	int step = GREAT_STEPS - 1;
	double part = 0;                  ///< How far this step is, 0 to 1. It only changes GREAT_PARTS times, see GreatStage.
	std::array<GreatGoods, 2> goods;  ///< Only seen in step 0.
	V3 company{1, 1, 1};              ///< Colour of the board beside the finished door.
	Frame frame;                      ///< Middle of the plot with x to the street. At the floor for buildings: not below the land anywhere, and up to 2 m above the street. A park follows the land.
	double width = 90, depth = 70;    ///< Of the plot.
	Clime clime = Clime::Mild;
	bool dry = true;                  ///< Only for Hot.
	int year = 1950;                  ///< Machines from 1935 on.
	uint64_t seed = 0;
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`. Empty when it is flat.
};
/** Build it again when this changes. */
int GreatStage(int step, double part);
/** Everything on the plot, in every step. `crew` is only there while it is being built. */
SiteLook BuildGreat(const GreatArt &art);
/** The board for the name of the company, beside the finished door. x points to who reads it. Words go to {.07, 0, 1.6}, 2.2 m wide, as on a player's sign. */
Frame GreatBoard(const GreatArt &art);

/** All four finished in one world, for 0 to 4; the steps of one kind, for 10 + kind * 10 + step; one finished work, for 100 + kind * 10 + world; one on a slope, for 200 + kind. */
std::vector<Placement> SampleGreat(int which, Shape &body);

} // namespace rv::art
