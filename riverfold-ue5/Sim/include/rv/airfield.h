// Riverfold: airports: how large they are, where they fit, how loud they are, and the ways of aircraft on their ground.
// See Docs/aircraft.md.
//
// An airport is one Slab of a station (its rectangle of ground) with an Airport, and each stand is a Berth. Everything else follows
// from these few numbers: runways, one-way taxi lanes, and which pieces of ground only one aircraft may use at a time.
#pragma once
#include "rv/station.h"

namespace rv {

struct FieldSpec {
	const char *name;
	int32_t from, until;                   ///< Years in which it can be built. It stays in use after that.
	double span, body;                     ///< Metres: the largest aircraft that its stands take.
	double length, width;                  ///< Of the runway. 0: only for helicopters.
	double lane;                           ///< Width of the taxi lanes, for the picture.
	double pitch, bend;                    ///< Metres from one stand to the next, and the radius of the ways into them.
	double row;                            ///< Metres from the start of the runway to the place between hangars and stands.
	int stands, most_stands, hangars, most_hangars, most_runways;
	double most_length;
	int32_t noise;
	int64_t price;
	double reach;                          ///< Metres from which people and cargo come.
	double tower;                          ///< Its height, for the picture. 0: a windsock.
	double cut = 16;                       ///< Metres of earth at most. Even the smallest is so large that the 7 m of a platform would fit almost nowhere, and the price keeps it from mountains.
};
constexpr int FIELDS = 8;                  ///< 1 grass strip, 2 town, 3 city, 4 international, 5 helicopters, 6 the same with a hangar, 7 commuter, 8 intercontinental.
const FieldSpec &FieldOf(int size);
bool Grows(int size, int into);           ///< Whether an airport of this size can become one of the other. A field for helicopters gets no runway.
bool Fits(const FieldSpec &spec, double span, double body); ///< Whether such an aircraft fits on the stands and lanes.

/** The ground of an airport. Its own axes: x along the runway in the direction of flying, from its start, and y towards the terminal. */
struct FieldPlan {
	enum class Way : uint8_t { Run, Clear, Wait, Cross, Join, Outer, Turn, Row, Slot, Inbound, Hold, LineUp, TakeOff };
	/** A one-way piece of its lanes. An aircraft must have all blocks that it needs before its nose comes in, and gives them back when its tail is out. */
	struct Link {
		Way way = Way::Outer;
		std::vector<Vec2> line;            ///< In the world.
		std::vector<double> marks;         ///< Its length up to each point.
		std::vector<int> needs;            ///< Blocks. The first one is its own, or the runway.
		bool ring = false;                 ///< A part of the circle past the stands.
		double Length() const { return this->marks.back(); }
	};
	FieldSpec spec;
	uint32_t slab = 0;
	Airport field;
	Vec2 start, along, aside;              ///< The start of the first runway, and the axes.
	double z = 0;
	std::vector<Link> links;
	int blocks = 0;                        ///< One for each link, and then one for each runway.
	std::vector<double> exits;             ///< x of the ways out of the runways.
	/* Numbers of links. */
	std::vector<std::vector<int>> run, clear; ///< For each runway and exit.
	std::vector<int> before, cross, wait, join; ///< For each exit. Before and cross: from the second runway over the first one.
	std::vector<int> outer;                ///< From the far end back to the start of the runway.
	std::vector<int> enters;               ///< For each exit: where in `outer` it comes in.
	int leave = -1;                        ///< Where in `outer` the way to the stands goes off.
	int back = -1;                         ///< And where that comes back.
	int turn_in = -1, turn_out = -1;       ///< The half circles at both ends of the row.
	std::vector<int> row, slots;           ///< The lane along the stands, and the way into each place. Hangars first, the last one of them nearest to the stands.
	int inbound = -1, hold = -1, line_up = -1, take_off = -1;
	int ring = 0;                          ///< How many links the circle has.
	double wall = 0, row_y = 0, lane_y = 0; ///< y of the front of the terminal, of the lane along the stands, and of the lane in front.
	double height = 0;                     ///< y of the first runway minus that of the second one: metres between them.
	Vec2 At(double x, double y) const { return this->start + this->along * x + this->aside * y; }
	int Runway(int number) const { return int(this->links.size()) + number; } ///< Its block.
	int Stand(int number) const { return this->field.hangars + number; } ///< Its place in `slots`.
	int Hangar(int number) const { return this->field.hangars - 1 - number; }
	/** Links from one place to another. */
	std::vector<int> FromRunway(int runway, int exit, int slot) const; ///< Begins with `run`.
	std::vector<int> ToRunway(int slot) const; ///< After it has been pushed back. Ends with take_off.
	std::vector<int> Between(int slot, int other) const; ///< The same, ends in the other place.
};
using FieldPtr = std::shared_ptr<const FieldPlan>;
FieldPtr PlanOf(const Slab &slab);         ///< Null when it is no airport.

/** What the player wants: also the change of one that is there. */
struct FieldWish { Vec2 p, dir; Airport field; bool mirror = false; };
/** The rectangle of ground, the stands, and what it costs. Used by PlanStation. */
struct FieldGround {
	Slab slab;
	std::vector<Berth> stands;             ///< Their number `bay`, without id.
	int64_t cost = 0;
	std::string problem;
	Vec2 where;
};
FieldGround GroundFor(const Place &place, const Surroundings *around, const FieldWish &wish, const Slab *old = nullptr, Reds *reds = nullptr); ///< Old: the same airport before the change. Reds: with show, all that is in the way goes there.
Vec2 FieldSize(int size);                  ///< Metres along the runway and across, of the usual airport of this size. Its middle is where the player clicks.
int64_t FieldPrice(const Airport &field);
int FieldUpkeep(const Airport &field);       ///< As so many platforms.

/** The air before and behind the runways: nothing may be higher than this. A high number where it doesn't matter. For houses and industries that come later. */
double FreeAbove(const Layout &layout, Vec2 p);
/** Why something whose top is here cannot be built. Null: it can. */
const char *InTheAir(const Layout &layout, Vec3 p, double room);

/* Noise */
int32_t NoiseOf(const Airport &field);
int32_t HeardAt(const Slab &airport, Vec2 centre); ///< What is left of it at the centre of a town.
int32_t NoiseLimit(const TownSpot &town);
/** Why the towns refuse this airport, or empty. @param old Of the same airport, before a change. */
/** A look at the noise and at a few points of the ground, about a hundred times faster than GroundFor(). False: it can't lie there, so don't ask. */
bool MayLie(const Place &place, const Layout &layout, const FieldWish &wish);
std::string TooLoud(const Place &place, const Layout &layout, const Slab &slab, uint32_t old);

/** Where an aircraft stands, and where its nose points. */
struct Stand { Vec2 p, dir; };
Stand StandOf(const Berth &berth);

} // namespace rv
