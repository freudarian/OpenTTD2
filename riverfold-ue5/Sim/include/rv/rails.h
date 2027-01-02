// Riverfold: signals, depots and waypoints on the tracks, and what trains must know about the tracks. See Docs/trains.md.
#pragma once
#include "rv/station.h"

namespace rv {

/** Path: a train asks for a free way through the switches behind it. Block: green when the whole piece of track behind it is empty.
 * Entrance: a block signal that is only green when an exit signal behind it is green. Combined: both. */
enum class SignalKind : uint8_t { Path, Block, Entrance, Exit, Combined, COUNT };
enum class SignalLook : uint8_t { ByYear, Arms, Lamps, COUNT };

struct Signal {
	uint32_t id = 0;
	uint8_t company = 0;
	SignalKind kind = SignalKind::Path;
	SignalLook look = SignalLook::ByYear;
	uint32_t edge = 0;
	double s = 0;                          ///< Distance along the edge.
	bool forward = true;                   ///< For trains that go from a to b.
	bool one_way = false;                  ///< No train comes from the other side.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.kind, s.look, s.edge, s.s, s.forward, s.one_way); }
};
/** Stands at the end of a track. Trains drive in, and are inside when their last wagon has passed the node. */
struct Depot {
	uint32_t id = 0;
	uint8_t company = 0;
	uint32_t node = 0;
	std::string name;
	Vec3 p;                                ///< Its door, at the end of the track.
	Vec2 in;                               ///< The direction in which trains drive in.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.node, s.name, s.p.x, s.p.y, s.p.z, s.in.x, s.in.y); }
};
struct Waypoint {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;
	uint32_t edge = 0;
	double s = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.name, s.edge, s.s); }
};
/** A stretch of track that no train enters. Those that are in it leave. */
struct Shut {
	uint32_t id = 0;
	uint8_t company = 0;
	uint32_t row = 0;                      ///< The same for all that were closed together, or touch each other: a train that is in one may go on through the others.
	uint32_t edge = 0;
	double from = 0, to = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.row, s.edge, s.from, s.to); }
};
/** Never changed once made, like the network. */
struct Rails {
	std::map<uint32_t, Signal> signals;
	std::map<uint32_t, Depot> depots;
	std::map<uint32_t, Waypoint> waypoints;
	uint32_t next = 1;                     ///< One row of numbers for all of them.
	std::map<uint32_t, Shut> shuts;        ///< On one edge they never overlap.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.signals, s.depots, s.waypoints, s.next); a.Since(2, s.shuts); }
};
using RailsPtr = std::shared_ptr<const Rails>;

/** A track in one direction. */
struct Part {
	uint32_t edge = 0;
	bool forward = true;
	bool operator==(const Part &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.edge, s.forward); }
};
/** A piece of track that a train drives over. from is less than to, also when it goes from b to a. */
struct Stretch {
	uint32_t edge = 0;
	double from = 0, to = 0;
	bool forward = true;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.edge, s.from, s.to, s.forward); }
};
/** Two pieces of track where trains would touch each other. */
struct Foul { double from, to; uint32_t other; double other_from, other_to; };

/** What follows from the network and the signals. Never changed once made. */
class Tracks {
public:
	const NetworkPtr net;
	const RailsPtr rails;
	/** @param before The one before a change, so that only new parts take work. May be null. */
	Tracks(NetworkPtr net, RailsPtr rails, const Tracks *before);

	const Edge *Get(uint32_t edge) const { const Edge *e = this->net->GetEdge(edge); return e && e->kind == Kind::Track ? e : nullptr; }
	uint32_t EndOf(Part p) const { const Edge &e = *this->net->GetEdge(p.edge); return p.forward ? e.b : e.a; }
	std::vector<Part> After(Part p) const; ///< Where a train can go on, in order of the edges.
	const std::vector<Foul> &FoulsOf(uint32_t edge) const;
	const std::vector<const Signal *> &SignalsOf(uint32_t edge) const; ///< In order of s.
	uint32_t DepotAt(uint32_t node) const { auto d = this->found->depot_at.find(node); return d == this->found->depot_at.end() ? 0 : d->second; }
	/** The first signal for this direction, further than s in it. @param s Along the edge. */
	const Signal *NextSignal(Part p, double s) const;
	const Signal *SignalAt(Part p, double s) const; ///< Exactly here.
	bool Closed(Part p, double from, double to) const; ///< By a one-way signal for the other direction.
	uint32_t ShutAt(Part p, double s) const; ///< The row of the closed stretch that a train is in when it has come to s. 0: none.
	bool Enters(Part p, double from, double to, uint32_t row) const; ///< Whether driving from one place to another leads into a closed stretch of another row.

	/* Pieces of track between signals. */
	int PieceAt(uint32_t edge, double s) const; ///< Exactly at a signal: the one towards b.
	void PiecesOf(const Stretch &stretch, std::vector<int> &out) const; ///< Adds those that are not there yet, in the order of driving.
	bool ByPath(int piece) const { return this->found->by_path[piece] != 0; } ///< A path signal leads into it, so that more trains can use it at once.
	size_t Pieces() const { return this->found->by_path.size(); }

	/** Bridges with a speed limit. */
	struct Slow { double from, to, speed; };
	const std::vector<Slow> &SlowOf(uint32_t edge) const { return this->On(edge).slow; }
	/** Metres from a place to the next switch or crossing in a direction. Looking back from a signal: the longest train that can wait there. 1e9: none near. */
	double RoomBehind(Part p, double s) const;
	bool Fouled(uint32_t edge, double s) const; ///< A train that ends here would touch one on another track.

private:
	struct OnEdge {
		std::shared_ptr<const std::vector<Foul>> fouls;
		std::vector<Slow> slow;
		std::vector<const Signal *> signals;
		std::vector<const Shut *> shuts;
		std::vector<double> cuts;          ///< Places of signals.
		std::vector<int> pieces;           ///< One more than cuts.
	};
	struct Follows {
		std::vector<uint32_t> ids;         ///< Of all tracks, in order.
		std::vector<OnEdge> on;            ///< For each of them, behind an empty one.
		std::vector<uint32_t> place;       ///< For each edge: where it is in that list. 0: not a track. It may be shorter than the network, when only roads came later.
		std::map<uint32_t, uint32_t> depot_at;
		std::vector<uint8_t> by_path;
		uint32_t PlaceOf(uint32_t edge) const { return edge < this->place.size() ? this->place[edge] : 0; }
	};
	std::shared_ptr<const Follows> found;  ///< Shared while only roads change.
	const OnEdge &On(uint32_t edge) const { return this->found->on[this->found->PlaceOf(edge)]; }
};
using TracksPtr = std::shared_ptr<const Tracks>;

/* ---------------------------------------------------------------- Building */

enum class RailTool : uint8_t { Signal, Depot, Waypoint, Remove, Close, Open, Junction, COUNT }; ///< Close: no train enters the track from a to b (drag), or the whole stretch between two switches. Open: the opposite. Junction: the signals before all switches around this place.
/** What the player draws. Whole numbers, as in Draft. */
struct RailDraft {
	RailTool tool = RailTool::Signal;
	int32_t ax = 0, ay = 0, bx = 0, by = 0; ///< Millimetres. A signal is meant for trains that keep the mouse on their right side.
	bool drag = false;                     ///< From a to b along the track: a row of signals, or everything between them is removed.
	bool fill = false;                     ///< From a up to the next switch.
	SignalKind kind = SignalKind::Path;
	SignalLook look = SignalLook::ByYear;
	bool one_way = false, both = false;    ///< Of a new signal. Both: one for each direction.
	int32_t every = 250;                   ///< Metres between signals in a row.
	bool operator==(const RailDraft &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.tool, s.ax, s.ay, s.bx, s.by, s.drag, s.fill, s.kind, s.look, s.one_way, s.both, s.every); }
};
struct RailPlan {
	bool ok = false;
	std::string problem;                   ///< For the player.
	Vec3 where;
	int64_t cost = 0;
	std::shared_ptr<Rails> rails;
	std::vector<uint32_t> fresh;           ///< New or changed signals, depots, waypoints or closed stretches.
	double room = 1e9;                     ///< Metres between the (first) signal and the switch behind it.
	int single = 0;                        ///< Lines at a junction that got no signal, because two trains could meet on them.
	bool tight = false;                    ///< The player's own trains are longer than that.
	std::vector<Corridor> pads;            ///< Ground under a depot.
	Outline outline;                       ///< Of a depot.
};
/** The preview and the building use the same plan. Safe on any thread. @param longest Of the company's own trains, in metres. */
RailPlan PlanRails(const Place &place, const TracksPtr &tracks, const LayoutPtr &stations, uint8_t company, const RailDraft &draft, double longest = 0, const Surroundings *around = nullptr, bool show = false); ///< Show: as in PlanStation.
/** After tracks were divided: the same signals on the new edges. Null when it can't be done: something was built on to a depot, or a switch lies under a signal. */
RailsPtr FollowJoin(const RailsPtr &rails, const std::map<uint32_t, MovedTo> &joined); ///< After pieces became one track.
RailsPtr FollowSplit(const RailsPtr &rails, const Network &after, const std::map<uint32_t, std::vector<uint32_t>> &split);
std::vector<Corridor> PadsOf(const Depot &depot);
bool InDepot(const Depot &depot, Vec2 p, double room); ///< Closer than room to the building.
bool OnDepot(const Rails &rails, Vec2 p, double room); ///< For everything that may not come through.
bool HoldsRails(const Rails &rails, const Network &net, uint32_t edge); ///< A depot or waypoint would lose its track. Signals disappear with it.
/** Undo: the present state without the change from @p before to @p after. Null when something of it was changed later. */
RailsPtr RailsWithout(const RailsPtr &now, const Rails &before, const Rails &after);
bool FitsOn(const Rails &rails, const Network &net); ///< Everything stands on a track that exists. After loading and undo.
RailsPtr WithoutEdge(const RailsPtr &rails, uint32_t edge); ///< The signals of a track that is removed are gone too.

} // namespace rv
