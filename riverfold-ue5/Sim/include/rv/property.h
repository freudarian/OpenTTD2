// Riverfold: land that a company has bought, signs, and clearing a whole area at once.
#pragma once
#include "rv/around.h"
#include "rv/network.h"
#include "rv/walls.h"
#include <map>
#include <string>

namespace rv {

class Reds; ///< See hinder.h.
using MarkPtr = std::shared_ptr<const Landmark>;

/** Bought land, in squares. Others may only cross it with bridges and tunnels. Never changed once other threads can see it. */
struct Lands {
	static constexpr int SQUARE = 16;      ///< Metres.
	static constexpr int COUNT = 2048;     ///< In a row, on the largest map.
	std::map<int32_t, uint8_t> owner;      ///< The place is y * COUNT + x.
	std::map<uint32_t, WallPtr> walls;     ///< Walls and steps along lines.
	uint32_t next_wall = 1;
	std::map<uint64_t, MarkPtr> marks;     ///< Objects that somebody placed, by KeyOf().
	std::map<uint32_t, uint8_t> gone;      ///< Objects of the map that somebody removed: places in MapPlan::Landmarks().
	uint32_t next_mark = 1;
	static uint64_t KeyOf(const Landmark &l) { return uint64_t(Landmark::CellOf(l.p)) << 32 | l.id; }
	static int32_t PlaceOf(Vec2 p);        ///< -1: beyond the map.
	static Vec2 MiddleOf(int32_t place);
	uint8_t At(Vec2 p) const { auto o = this->owner.find(PlaceOf(p)); return o == this->owner.end() ? 0 : o->second; }
	bool Healthy() const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.owner); a.Since(2, s.walls); a.Since(2, s.next_wall); a.Since(9, s.marks); a.Since(9, s.gone); a.Since(9, s.next_mark); }
};

struct Sign {
	uint32_t id = 0;
	uint8_t company = 0;
	int32_t x = 0, y = 0;                  ///< Millimetres.
	std::string text;                      ///< 1 to 60 letters.
	bool own = false;                      ///< Only for the company itself.
	uint8_t colour = 0;                    ///< One more than a number of the palette of COLOURS. 0: that of the company.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.x, s.y, s.text, s.own); a.Since(7, s.colour); }
};

/** Lines that a company has drawn and not built yet: the way around the hill and the one through it, or a bridge for when there is money. */
struct Kept {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;                      ///< 1 to 60 letters.
	std::vector<Draft> drafts;             ///< One after another, as in Build.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.name, s.drafts); }
};
constexpr int KEPT_MOST = 100, KEPT_DRAFTS = 200; ///< For each company, and in each one.

/* ---------------------------------------------------------------- Commands */

/** All empty squares that touch this rectangle, or as many as there is money for. Millimetres. */
struct BuyLand { int32_t ax = 0, ay = 0, bx = 0, by = 0; bool sell = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.ax, s.ay, s.bx, s.by, s.sell); } };
/** A new sign (id 0), or other words or another place for one that exists. Without text it goes away. */
struct PutSign { uint32_t id = 0; int32_t x = 0, y = 0; std::string text; bool own = false; uint8_t colour = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.x, s.y, s.text, s.own); a.Since(7, s.colour); } };
/** Puts an object in the landscape: one of an add-on that allows it, or any in Creative. Remove takes it away again. */
struct PutMark { LandmarkKind kind = LandmarkKind::Lighthouse; int32_t x = 0, y = 0, turn = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.x, s.y, s.turn); } }; ///< Millimetres, and thousandths of a radian.
/** Keeps drafts for later (id 0), or puts others in the place of those that were kept. Without drafts it is thrown away. To build a part: Build it, and keep the rest. */
struct KeepDrafts { uint32_t id = 0; std::string name; std::vector<Draft> drafts; template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.name, s.drafts); } };
/** Everything in a rectangle goes, except what cannot. Roads and tracks are cut at its sides. Millimetres. */
struct Clear {
	int32_t ax = 0, ay = 0, bx = 0, by = 0;
	bool roads = true, tracks = true, stations = true, buildings = true, trees = false; ///< Stations: with depots.
	bool canals = true;
	bool along = false;                    ///< Not a rectangle, but one road, track or canal: the part from a to b, the shortest way. Only the line itself with its signals goes.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.ax, s.ay, s.bx, s.by, s.roads, s.tracks, s.stations, s.buildings, s.trees); a.Since(2, s.canals); a.Since(6, s.along); }
};

/** What Clear will do, for the preview. Vehicles may still be in the way when it happens. */
struct ClearPlan {
	bool ok = false;
	std::string problem;
	struct Piece { uint32_t edge = 0; double from = 0, to = 0; };
	std::vector<Piece> pieces;             ///< Of roads and tracks.
	std::vector<uint32_t> platforms, depots, yards, harbours, buildings, walls; ///< Platforms, yards and harbours: as in Target.
	std::vector<Vec2> marks;               ///< The middles of objects.
	int skipped = 0;                       ///< Things that stay.
	std::string why;                       ///< The first reason for that.
	int64_t cost = 0;                      ///< Without the trees.
};
/** Safe on any thread. @param around World::Around() of the company that clears. */
ClearPlan PlanClear(const Network &net, const Surroundings &around, const Clear &draft);

/** What placing an object would do. The preview and the command use the same plan. */
struct MarkPlan {
	bool ok = false;
	std::string problem;
	Landmark mark;                         ///< Without a number yet.
	int64_t cost = 0;                      ///< Now, with the prices of today.
	Outline outline;
};
/** Safe on any thread. @param free Creative: also what companies may not place, in every year, for nothing. */
MarkPlan PlanMark(const Place &place, const Surroundings &around, const PutMark &draft, bool free, bool show = false);
std::string MarkProblem(const Place &place, const Surroundings &around, LandmarkKind kind, Vec2 p, Reds *reds = nullptr); ///< Why such an object cannot stand here, or nothing.
/** Why this company cannot remove it, or nothing. */
std::string KeepsMark(const Landmark &mark, uint8_t company, bool free);
int64_t MarkGone(const Landmark &mark);    ///< Cents for removing it, before the prices of today.
std::vector<Corridor> PadsOf(const MapPlan &map, const Landmark &mark);
/** All objects that stand in this rectangle now, first those of the map. Valid as long as both exist. Lands may be null. */
std::vector<const Landmark *> MarksIn(const MapPlan &map, const Lands *lands, Vec2 low, Vec2 high);
constexpr int MARKS_MOST = 5000;           ///< Placed by all together.

constexpr double ALONG_MOST = 10000;       ///< Longest line for Clear::along, in metres.
constexpr double CLEAR_MOST = 2000;        ///< Longest side of the rectangle for Clear and BuyLand, in metres.
constexpr int64_t LAND_PRICE = 60000;      ///< Cents for a square of empty land. Inside a town it is five times as much.

} // namespace rv
