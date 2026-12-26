// Riverfold: roads and railway tracks that are drawn freely. A Network never changes once it is in the world:
// building makes a new one that shares all other parts, so every thread can keep reading the old one.
#pragma once
#include "rv/archive.h"
#include "rv/path.h"
#include "rv/terrain.h"
#include <memory>
#include <string>

namespace rv {

struct Surroundings;
struct Layout;

enum class Kind : uint8_t { Road, Track, COUNT };

/** Sizes and limits, in metres. */
struct Rules {
	double radius;      ///< Smallest bend.
	double grade;       ///< Steepest slope.
	double flat;        ///< Half the width of the ground under it.
	double drop;        ///< The land lies this far below the line.
	double side;        ///< Half the width of the thing itself.
	double shortest;    ///< Smallest length of one part.
	double water;       ///< Lowest height above the water.
	double room;        ///< Free height needed above it.
	double soft;        ///< Metres over which a slope changes.
	int64_t price, bridge; ///< For each metre, in cents.
};
const Rules &RulesOf(Kind kind);

constexpr double ROAD_HALF = 4.0, PAVEMENT = 2.4, KERB = 0.14;
constexpr double RAIL_TOP = 0.15;      ///< Above the height of the track.
constexpr double LEVEL_CROSSING = 0.13; ///< A road lies this far above the height of a track that it crosses.

/** One road or track between two nodes. */
struct Edge {
	uint32_t id = 0;
	Kind kind = Kind::Road;
	uint32_t a = 0, b = 0;            ///< Nodes at the start and the end.
	Path path;
	std::vector<Vec2> line;           ///< Points of the path at equal distances of about 2 m.
	std::vector<double> z;            ///< Height for each of those points.
	std::vector<uint8_t> bridge;      ///< Not 0 where it does not lie on the ground.
	std::vector<double> crossings;    ///< Distances where a road crosses a track at the same height.
	double cut_a = 0, cut_b = 0;      ///< Crossings of roads take the first and the last part.
	uint8_t owner = 0;                ///< Company. 0: a town, or nobody.
	/** The line follows from the path. */
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.a, s.b, s.path.arcs, s.path.length, s.z, s.bridge, s.crossings, s.cut_a, s.cut_b, s.owner); }

	double Length() const { return this->path.length; }
	double Spacing() const { return this->path.length / (this->line.size() - 1); }
	double Z(double s) const;
	double Slope(double s) const;     ///< Rise for each metre, towards b.
	bool OnBridge(double s) const;
	Vec3 At(double s) const { Vec2 p = this->path.At(s); return {p.x, p.y, this->Z(s)}; }
	Vec2 Away(uint32_t node) const { return node == this->a ? this->path.Direction(0) : this->path.Direction(this->path.length) * -1; } ///< Direction from a node into this edge.
};
using EdgePtr = std::shared_ptr<const Edge>;

struct Node {
	uint32_t id = 0;
	Vec3 p;
	std::vector<uint32_t> edges;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.p.x, s.p.y, s.p.z, s.edges); }
};
using NodePtr = std::shared_ptr<const Node>;

struct Hit { uint32_t edge = 0; double s = 0, distance = 1e18; };

class Network {
public:
	std::vector<EdgePtr> edges{nullptr}; ///< The place in the list is the id. Ids are never used again.
	std::vector<NodePtr> nodes{nullptr};

	const Edge *GetEdge(uint32_t id) const { return id < this->edges.size() ? this->edges[id].get() : nullptr; }
	const Node *GetNode(uint32_t id) const { return id < this->nodes.size() ? this->nodes[id].get() : nullptr; }
	std::vector<uint32_t> Near(double x0, double y0, double x1, double y1) const; ///< Edges that may touch a rectangle, in order of id.
	Hit Nearest(Vec2 p, double reach, Kind kind) const;

	/* For a network that is not in the world yet. */
	uint32_t AddNode(Vec3 p);
	uint32_t AddEdge(Kind kind, uint32_t a, uint32_t b, const Path &path, const std::vector<double> &z, const std::vector<uint8_t> &bridge, uint8_t owner = 0);
	/** Divides an edge at some distances. Gives the new nodes, and the parts in order from a to b. */
	void Split(uint32_t id, const std::vector<double> &at, std::vector<uint32_t> &nodes, std::vector<uint32_t> &parts);
	void RemoveEdge(uint32_t id);  ///< Also removes nodes that nothing uses any more.
	void Replace(std::shared_ptr<const Edge> edge) { this->edges[edge->id] = std::move(edge); }

	void Save(Saver &s) const;
	bool Load(Loader &l);          ///< Into an empty network. False when it makes no sense.

	/** Adds a network that lies somewhere else. Its ids become higher by the size of this one. */
	void Append(const Network &other);
	/** Takes back what happened between two older states, and keeps what came after them. Null if later parts depend on it. */
	std::shared_ptr<Network> Without(const Network &before, const Network &after) const;

private:
	std::map<int, std::vector<uint32_t>> cells; ///< Squares of 256 m.
	void Index(const Edge &edge, bool add);
	void Link(uint32_t node, uint32_t edge, bool add);
};
using NetworkPtr = std::shared_ptr<const Network>;

struct House { Vec3 p; float turn, size; uint8_t kind; };
using HousesPtr = std::shared_ptr<const std::vector<House>>;

/** What the player draws. Whole numbers, so that every computer builds the same. */
struct Draft {
	Kind kind = Kind::Road;
	int32_t ax = 0, ay = 0, bx = 0, by = 0;   ///< Millimetres.
	int32_t a_up = 0, b_up = 0;               ///< Millimetres above the ground.
	bool has_dir = false;                     ///< Leave a towards (dx, dy).
	int32_t dx = 0, dy = 0;
	bool straight = false;                    ///< A road goes straight, and does not follow the road that it starts from.
	bool operator==(const Draft &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.ax, s.ay, s.bx, s.by, s.a_up, s.b_up, s.has_dir, s.dx, s.dy, s.straight); }
};

/** Where an end of a draft joins something that exists. */
struct Snap { enum Type : uint8_t { None, AtNode, OnEdge } type = None; uint32_t id = 0; double s = 0; Vec3 p; };

struct Plan {
	Draft draft;
	bool ok = false;
	std::string problem;             ///< Why it cannot be built, for the player.
	Vec3 where;                      ///< The place of the problem.
	Snap a, b;
	Path path;
	std::vector<Vec3> line;
	std::vector<double> ground;
	std::vector<uint8_t> state;      ///< For each point: 0 on the ground, 1 on a bridge, 2 wrong.
	std::vector<Vec3> joints;        ///< New crossings.
	double length = 0, radius = 1e9, grade = 0;
	double speed = 0;                ///< How fast a train can go everywhere on a track, in metres each second.
	int64_t cost = 0;                ///< In cents.
	int trees = 0;                   ///< That have to go. They are in the price.

	/* Only when it can be built. */
	std::shared_ptr<Network> after;
	std::vector<uint32_t> fresh;     ///< New edges.
	std::vector<uint32_t> touched;   ///< Nodes with another crossing than before.
	std::map<uint32_t, std::vector<uint32_t>> split; ///< Old edges, and the parts that took their place.
	std::shared_ptr<const Layout> layout; ///< Platforms and stops, on the new edges. Null when the surroundings have none.
};

constexpr double FASTEST = 28;
inline double BendSpeed(double curve) { return curve < 1e-6 ? FASTEST : std::min(FASTEST, std::sqrt(1.6 / curve)); }
inline double ClimbSpeed(double climb) { return std::clamp(26 - climb * 500, 9.0, FASTEST); }

/** What the command Remove would take away at a place: an edge, a house, or nothing. */
struct Target { uint32_t edge = 0; int house = -1; uint32_t building = 0; uint32_t platform = 0; }; ///< Platform: a Slab, or the Berth of a stop on a road.
Target FindTarget(const Network &net, const std::vector<House> &houses, Vec2 p, const Surroundings *around = nullptr);

Snap FindSnap(const Network &net, Kind kind, Vec2 p);
constexpr int64_t TREE_PRICE = 4000;  ///< Cents to fell one tree.
constexpr int64_t EARTH_PRICE = 1200; ///< Cents for one cubic metre. The same with a brush, so that shaping the land first makes no line cheaper.
constexpr double HIGHEST_BRIDGE = 60; ///< Metres above the ground.
inline double TreeRoom(Kind kind) { return RulesOf(kind).flat + 3; } ///< Trees closer to the middle of a line have to go.
/** Works out what a draft would build. The preview and the building use the same plan. Safe on any thread. @param around World::Around(), null in the test region. */
Plan MakePlan(const Terrain &land, const Network &net, const std::vector<House> &houses, const Draft &draft, const Surroundings *around = nullptr);
bool UpdateCuts(Network &net, uint32_t node); ///< Makes room for a crossing. False if a road is too short.
Corridor CorridorOf(const Edge &edge);

} // namespace rv
