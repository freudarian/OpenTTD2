// Riverfold: what vehicles must know about roads: lanes, turns at crossings, level crossings, and depots beside the road.
// See Docs/roads.md.
#pragma once
#include <array>
#include "rv/station.h"
#include <unordered_map>

namespace rv {

/* ---------------------------------------------------------------- Things beside the road. Never changed once made, like the network */

/** A depot beside a road. Vehicles drive in from the lane beside it, and from the other side across the road. */
struct Yard {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;
	bool tram = false;                     ///< With rails.
	uint32_t edge = 0;
	double s = 0;                          ///< The middle of its gate along the edge.
	int8_t side = 1;                       ///< 1: on the side of Direction.Left().
	Vec3 p;                                ///< Its gate, at the edge of the pavement.
	Vec2 in;                               ///< From the road into it.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.name, s.tram, s.edge, s.s, s.side, s.p.x, s.p.y, s.p.z, s.in.x, s.in.y); }
};
struct RoadPoint {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;
	uint32_t edge = 0;
	double s = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.name, s.edge, s.s); }
};
/** Who goes first. Auto: the larger road, and lights as soon as vehicles wait long. */
enum class Rule : uint8_t { Auto, Priority, Lights, COUNT };
struct Streets {
	std::map<uint32_t, Yard> yards;
	std::map<uint32_t, RoadPoint> points;
	std::map<uint32_t, Rule> rules;        ///< Of crossings where a player chose, by node.
	std::map<uint32_t, int64_t> works;     ///< Edges that are dug up, and until which tick.
	uint32_t next = 1;                     ///< One row of numbers for yards and points.
	bool left_hand = false;                ///< Traffic drives on the left. Chosen before there are vehicles.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.yards, s.points, s.rules, s.works, s.next, s.left_hand); }
};
using StreetsPtr = std::shared_ptr<const Streets>;

/* ---------------------------------------------------------------- Lanes and turns */

/** An edge in one direction. */
struct Way {
	uint32_t edge = 0;
	bool forward = true;
	bool operator==(const Way &) const = default;
	auto operator<=>(const Way &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.edge, s.forward); }
};
struct Lane : Way {
	uint8_t index = 0;                     ///< 0 is the one at the kerb.
	Lane() = default;
	Lane(Way w, int index) : Way(w), index(uint8_t(index)) {}
	bool operator==(const Lane &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.edge, s.forward, s.index); }
};

/** The way over a crossing from one lane to another. */
struct Turn {
	Lane from, to;
	double length = 0, speed = 0;          ///< Metres, and metres in a second.
	double bend = 0;                       ///< Radians. Above 0 it turns in the direction of Left().
	bool back = false;                     ///< Turns around.
	bool rails = false;                    ///< Only for trams: across the oncoming traffic from the kerb to the kerb, where others use the inner lane.
	std::vector<Vec3> line;                ///< Points at equal distances of about 1 m.
	/** Another turn that comes too close. This one is out of its way as soon as its tail has passed `clear`. */
	struct Meet { uint16_t other; double clear; };
	std::vector<Meet> meets;
	const Meet *Meets(size_t other) const { for (const Meet &m : this->meets) if (m.other == other) return &m; return nullptr; }
};
struct Crossing {
	uint32_t node = 0;
	std::vector<Turn> turns;               ///< In order of the lane where they begin.
	int arms = 0;
	bool ring = false;                     ///< Part of a roundabout: never lights.
	bool open = false;                     ///< The road just goes on: nobody waits here.
	bool flat = true;                      ///< Not on a bridge.
};
/** A place where a road crosses tracks at the same height. */
struct Gate { double from, to; struct Rail { uint32_t edge; double s; }; std::vector<Rail> rails; uint32_t leaf = 0; }; ///< Along the road, with room for the wagons. Leaf: no track, but the barriers of a bridge that opens for ships.
struct Street {
	double length = 0;
	double from = 0, to = 0;               ///< Between its crossings, along the edge.
	int lanes[2] = {1, 1};                 ///< Backward and forward. 0: one-way.
	double speed = 14;                     ///< Limit, in metres a second.
	struct Slow { double from, to, speed; };
	std::vector<Slow> slow;                ///< Bends and bridges.
	std::vector<Gate> gates;
	int rank = 0;                          ///< The higher one goes first.
	bool cars = true, tram = false;
	bool plain = false;                    ///< Overtaking is possible: one lane for each direction.
};

/** One arm of a crossing that can get traffic lights. */
struct LampArm {
	uint32_t node = 0, edge = 0;
	bool forward = true, wide = false;     ///< Wide: more than one lane.
	double kerb = 0;
	Vec3 place;                            ///< Where the first one waits, at the edge of the asphalt.
	Vec2 back;                             ///< The direction to who waits.
	bool operator==(const LampArm &) const = default;
};

/** What follows from the network and Streets. Never changed once made. */
class Lanes {
public:
	const NetworkPtr net;
	const StreetsPtr streets;
	double fastest = 1;                    ///< Of all roads, in metres a second.
	/** @param before The one before a change, so that only new parts take work. May be null. */
	Lanes(NetworkPtr net, StreetsPtr streets, const Lanes *before);

	const Edge &Get(uint32_t edge) const { return *this->net->GetEdge(edge); }
	const Street *Of(uint32_t edge) const { return edge < this->street.size() ? this->street[edge].get() : nullptr; } ///< Null: not a road.
	const Crossing *At(uint32_t node) const { return node < this->crossing.size() ? this->crossing[node].get() : nullptr; }
	uint32_t EndOf(Way w) const { const Edge &e = this->Get(w.edge); return w.forward ? e.b : e.a; }
	int LanesOf(Way w) const { const Street *s = this->Of(w.edge); return s ? s->lanes[w.forward] : 0; }
	/** Distances in the direction of travel. A lane begins behind the crossing where it comes from. */
	double Begin(Way w) const { const Street &s = *this->Of(w.edge); return w.forward ? s.from : s.length - s.to; }
	double End(Way w) const { const Street &s = *this->Of(w.edge); return w.forward ? s.to : s.length - s.from; }
	double OnEdge(Way w, double s) const { return w.forward ? s : this->Of(w.edge)->length - s; } ///< And back again.
	double OffsetOf(Lane l) const;         ///< Of its middle, to the side of Left() when driving along it.
	Vec3 Point(Lane l, double s, double aside = 0) const; ///< @param s In the direction of travel. @param aside Metres further to Left().
	Vec2 Direction(Way w, double s) const { Vec2 d = this->Get(w.edge).path.Direction(this->OnEdge(w, s)); return w.forward ? d : d * -1; }
	/** Turns from a lane on to a road, by number in Crossing::turns. Edge 0: all of them. @param tram It stays on the rails, which lie in the lane at the kerb. */
	void TurnsFrom(Lane from, Way to, std::vector<uint16_t> &out, bool tram = false) const;
	const Turn *Find(Lane from, Lane to) const;
	bool Serves(Way w, const Berth &berth) const { return berth.edge == w.edge && (berth.side == this->Kerb()) == w.forward; } ///< A vehicle that drives there can stop at it.
	/* Every lane and every turn has a number, for lists of who is on it. */
	int queues = 0;
	int LaneBase(uint32_t edge) const { return this->street_start[edge / this->street.PAGE] + this->street_pages[edge / this->street.PAGE]->at[edge % this->street.PAGE]; }
	int TurnBase(uint32_t node) const { return this->crossing_start[node / this->crossing.PAGE] + this->crossing_pages[node / this->crossing.PAGE]->at[node % this->crossing.PAGE]; }
	std::vector<uint32_t> gated;           ///< Roads with level crossings, in order.
	/** All arms that can get lights, in order of their roads. @param before The lanes before a change, with their arms in @p old: then only what changed takes work. May be null. */
	std::vector<LampArm> Arms(const Lanes *before = nullptr, const std::vector<LampArm> &old = {}) const;
	int Kerb() const { return this->streets->left_hand ? -1 : 1; } ///< Which side the kerb of the forward lanes is on: 1 is Left().

private:
	Paged<std::shared_ptr<const Street>> street;     ///< For each edge.
	Paged<std::shared_ptr<const Crossing>> crossing; ///< For each node.
	struct StreetPage { int lanes = 0; double fastest = 1; std::array<int, 128> at; std::vector<uint32_t> gated, level; }; ///< Level: crossings at the same height.
	struct CrossingPage { int turns = 0; std::array<int, 128> at; };
	std::vector<std::shared_ptr<const StreetPage>> street_pages;
	std::vector<std::shared_ptr<const CrossingPage>> crossing_pages;
	std::vector<int> street_start, crossing_start;
	std::shared_ptr<const Street> MakeStreet(const Edge &edge) const;
	std::shared_ptr<const Crossing> MakeCrossing(const Node &node) const;
};
using LanesPtr = std::shared_ptr<const Lanes>;

/* ---------------------------------------------------------------- Building */

enum class RoadTool : uint8_t { Yard, TramYard, Point, Rule, Remove, COUNT };
struct RoadDraft {
	RoadTool tool = RoadTool::Yard;
	int32_t x = 0, y = 0;                  ///< Millimetres. A depot comes on the side of the road where the mouse is.
	Rule rule = Rule::Auto;
	bool houses = false;                   ///< Pull down the houses of a town where the depot would stand. Otherwise it is refused when there are any.
	bool operator==(const RoadDraft &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.tool, s.x, s.y, s.rule, s.houses); }
};
struct RoadPlan {
	bool ok = false;
	std::string problem;                   ///< For the player.
	Vec3 where;
	int64_t cost = 0;
	std::shared_ptr<Streets> streets;
	uint32_t fresh = 0;                    ///< The new depot or waypoint.
	std::vector<Corridor> pads;            ///< Ground under a depot.
	std::vector<BuildingPtr> houses;       ///< That have to go. Also filled when they are the only reason that it is refused, so that the player can be asked.
	Outline outline;                       ///< Of a depot.
};
/** The preview and the building use the same plan. Safe on any thread. */
RoadPlan PlanStreets(const Place &place, const LanesPtr &lanes, const LayoutPtr &stations, uint8_t company, const RoadDraft &draft, const Surroundings *around = nullptr, bool show = false); ///< Show: as in PlanStation.
/** After roads were divided: the same things on the new edges. Null when a new crossing lies in front of a gate, so the plan must be refused. */
StreetsPtr FollowSplit(const StreetsPtr &streets, const Network &after, const std::map<uint32_t, std::vector<uint32_t>> &split);
std::vector<Corridor> PadsOf(const Yard &yard);
bool InYard(const Yard &yard, Vec2 p, double room);
bool OnYard(const Streets &streets, Vec2 p, double room); ///< For everything that may not come through.
bool HoldsStreets(const Streets &streets, uint32_t edge); ///< A depot or waypoint would lose its road.
StreetsPtr StreetsWithout(const StreetsPtr &now, const Streets &before, const Streets &after); ///< Undo. Null when something of it was changed later.
bool FitsOn(const Streets &streets, const Network &net); ///< After loading and undo.

} // namespace rv
