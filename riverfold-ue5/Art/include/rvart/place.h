// Riverfold: signs, bought land, tolls, the middle of roundabouts, second entrances of stations and halls over yards. Only how it looks.
#pragma once
#include "rvart/safe.h"
#include "build.h"
#include "station.h"
#include <utility>

namespace rv::art {

/* ---- Signs. ---- */

enum class RoadSign : uint8_t {
	GiveWay,   ///< Where a smaller road meets a larger one, and at each way into a roundabout.
	First,     ///< Along the road that goes first.
	Ring,      ///< Before a roundabout.
	OneWay,    ///< Where a one-way road begins.
	NoEntry,   ///< Where it ends, for those who would come in the wrong way.
	Toll,
	End
};
/** Beside the road. The frame is the one of the traffic lights: the edge of the asphalt, on the side where people drive, at the height of the road. x points back to who comes. */
Placement PutRoadSign(RoadSign sign, const Frame &edge, double kerb = .14, bool left_hand = false);
/** The sign with words that a player puts up. The words are written by the game, on both sides: see PLACES.md. */
Placement PutWordSign(V3 at, double yaw, V3 company);
/** A board between the rails, for a track that is closed. x points back to who comes, and z = 0 is the top of the rails. */
Placement PutClosedBoard(const Frame &track);
/** Posts at the corners of bought land. `squares` holds x and y of each square, counted from `origin` in steps of `size` metres. */
std::vector<Placement> BuildLandPosts(const std::vector<std::pair<int, int>> &squares, double size, V3 origin, V3 company, const SafeFunction<double(double x, double y)> &ground);

/* ---- Tolls. ---- */

struct TollArt {
	Frame edge;               ///< As for a road sign, in the middle of the road's length or where one drives in.
	double kerb = .14, width = 4; ///< `width`: of the lanes in this direction.
	bool left_hand = false;
	V3 company = Rgb(0x2F6B5E);
};
WorksLook BuildToll(const TollArt &toll);
void PoseTollArm(const TollArt &toll, double open, std::vector<Placement> &out); ///< One piece. `open` goes from 0 to 1.

/* ---- Roundabouts. ---- */

struct RingArt {
	Frame frame;              ///< The middle, with z up.
	double inner = 24;        ///< Radius of the island: that of the middle of the road, minus RoadSpec::half.
	std::vector<double> arms; ///< Directions of the roads that come in, in radians from x to y.
	bool left_hand = false;
	uint64_t seed = 0;
	Clime clime = Clime::Mild; bool dry = true; ///< What grows on it is that of its world.
	V3 accent = Rgb(0x2F6B5E); ///< Of the monument.
	SafeFunction<double(double x, double y)> ground; ///< Height of the road around it and of the land, seen from `frame`. Empty when it is flat.
};
double RingHeight(const RingArt &ring, double x, double y); ///< Of the island, seen from `frame`.
Shape PaveRingIsland(const RingArt &ring);  ///< Kerb, a strip of stones for long vehicles, and a lawn. A mesh for each roundabout.
TownLook BuildRingIsland(const RingArt &ring);

/* ---- A second entrance. ---- */

/** Adds the stairs to the platform, so that BuildPlatform leaves room for them and places them. Do this before BuildPlatform. `at` is rv::Slab::door. */
void AddDoorStairs(PlatformSite &site, double at);
/** The bridge over the tracks and the tower where people come in. `way` is rv::Slab::door_way: metres to the left (-x of the platform), or to the right below 0. `ground` gives the height of the land at a place in the world; empty: as high as the platform. */
WorksLook BuildDoor(const PlatformSite &site, double at, double way, const SafeFunction<double(double x, double y)> &ground);

/* ---- A lookout beside a line with a beautiful view. ---- */

struct ViewAsk {
	V3 from;                  ///< A place beside the line, on the land.
	double out = 0;           ///< Away from the line, in radians.
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double x, double y)> water;
};
/** How beautiful it is to look from there, 0 to 1, and in which direction. Water counts most, then a valley. A hill or a wood right before it: 0. */
double ViewFrom(const ViewAsk &ask, double &turn);
constexpr double VIEW_GOOD = .5, VIEW_WIDE = 8, VIEW_DEEP = 3.2; ///< Enough for a lookout, and its size. The rest lies within 2 m behind it and 5 m to its left.

struct ViewArt {
	Frame frame;              ///< The middle of its back edge, on the land. x to the view.
	Clime clime = Clime::Mild;
	bool dry = true;          ///< Only for Hot, as in WorksArt.
	int year = 1950;
	uint64_t seed = 0;
	SafeFunction<double(double x, double y)> ground; ///< Of the map.
};
struct ViewLook : SiteLook {
	std::vector<Frame> seats; ///< For PoseSitter.
};
/** Empty where the land is too steep for it. Use PoseCrew(crew, false, …). */
ViewLook BuildView(const ViewArt &view);

/* ---- A hall over a yard with bays. ---- */

struct HallArt {
	Frame frame;              ///< rv::BayHall: o = p, x = front, z up.
	double length = 25, depth = 19, height = 5.4; ///< `length` along the road.
	int bays = 5;
	V3 company = Rgb(0x2F6B5E);
};
WorksLook BuildHall(const HallArt &hall);

/** 0 and 1 a small and a large roundabout, 2 one with traffic on the left, 3 a second entrance, 4 a hall over buses, 5 over trams, 6 all signs, a toll and bought land, 7 trails, smoke and sparks, 8 lookouts in five worlds. */
std::vector<Placement> SamplePlace(int which, Shape &body);

} // namespace rv::art
