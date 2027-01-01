// Riverfold: roads and railway tracks that are drawn freely. A Network never changes once it is in the world:
// building makes a new one that shares all other parts, so every thread can keep reading the old one.
#pragma once
#include "rv/archive.h"
#include "rv/path.h"
#include "rv/paged.h"
#include "rv/terrain.h"
#include <memory>
#include <string>

namespace rv {

struct Surroundings;
struct Layout;
struct Rails;
struct Streets;
struct Harbours;

enum class Kind : uint8_t { Road, Track, Canal, COUNT };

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
enum class RoadKind : uint8_t;
struct Edge;
const Rules &RulesOf(Kind kind);                 ///< Of a track, or of a town street.
const Rules &RulesOf(Kind kind, RoadKind road);
const Rules &RulesOf(const Edge &edge);

constexpr double ROAD_HALF = 4.0, PAVEMENT = 2.4, KERB = 0.14;
constexpr double RAIL_TOP = 0.15;      ///< Above the height of the track.
constexpr double LEVEL_CROSSING = 0.13; ///< A road lies this far above the height of a track that it crosses.

/** What a stretch of a line lies on. */
enum class Bed : uint8_t { Ground, Bridge, Tunnel, Water, COUNT }; ///< Water: a canal in a river, lake or sea.

/** Kinds of bridges. Auto: the cheapest one that does not hold up the traffic of its time. */
enum class BridgeKind : uint8_t { Auto, Timber, Stone, Iron, Steel, Concrete, SteelArch, Hanging, Cables, Tube, COUNT };
struct BridgeSpec {
	const char *name;
	int32_t from;            ///< Year.
	int32_t price;           ///< Thousandths of the normal price.
	int32_t longest;         ///< Metres.
	int32_t highest;         ///< Metres above the ground.
	int32_t speed;           ///< Kilometres an hour.
	int32_t span;            ///< About how far its pillars stand apart, for the picture.
	double room;             ///< Metres that its arch or cables stand out beyond the deck, on each side.
	bool water;              ///< Strong enough for a canal.
};
template <> uint64_t Beyond<BridgeKind>(); ///< Add-ons bring more, from COUNT + 1. LikeOf() says how those look.
const BridgeSpec &SpecOf(BridgeKind kind);
/** Why this kind cannot be built, or empty. */
std::string Unfit(BridgeKind kind, int32_t year, double length, double height, double room = 100); ///< Room: see RoomBeside.
enum class Rail : uint8_t;
BridgeKind BestBridge(int32_t year, double length, double height, double room = 100, Rail rail = Rail(0)); ///< What Auto means. Auto: nothing fits. Rail: how fast its trains are.

/** Kinds of track. Carries() says which trains can run where. */
enum class Rail : uint8_t { Plain, Electric, Monorail, Maglev, COUNT };
struct RailSpec {
	const char *name;
	int32_t from;            ///< Year. 0: not made yet.
	int64_t extra;           ///< What each metre costs more than plain track, in cents.
	int32_t keep;            ///< What it costs to keep, in thousandths of plain track.
	int32_t kmh;             ///< The highest speed that it allows. 0: only bends and slopes hold trains up.
	bool own;                ///< Only for trains that are made for it.
	Rail like;               ///< The built-in one that it is a kind of.
};
template <> uint64_t Beyond<Rail>();       ///< Add-ons bring more, from COUNT + 1.
const RailSpec &SpecOf(Rail rail);
constexpr double NO_LIMIT = 500 / 3.6;     ///< Metres each second. Nothing in the game is faster.
/** How fast trains can run in a bend of this kind of track, in metres each second. At most NO_LIMIT. Curve: one divided by the radius. */
double TrackSpeed(Rail rail, double curve);
/** Whether a train that needs one kind can run on another. Wires do not disturb a steam engine, and a beam carries no wheels made for rails. */
bool Carries(Rail track, Rail needs);

/** Kinds of roads. Town streets are what towns build. */
enum class RoadKind : uint8_t { Street, Country, Avenue, Highway, Tramway, Footpath, Cyclepath, Lane, COUNT };
struct RoadSpec {
	const char *name;
	int32_t from;            ///< Year.
	int32_t lanes;           ///< For each direction. On a one-way road all lanes together: twice as many, except on a highway, which is always one-way.
	double lane;             ///< Metres.
	double half;             ///< Half the width of the asphalt.
	double side;             ///< Pavement or verge beyond that, on each side.
	int32_t kmh;             ///< Limit.
	double radius, grade;    ///< Smallest bend and steepest slope.
	int64_t extra;           ///< What each metre costs more than a street, in cents.
	bool cars;               ///< Everybody may drive here. Otherwise only trams.
	double kerb;             ///< Height of what lies beside the asphalt.
	bool path;               ///< For people on foot or on a bicycle. No vehicle comes here.
	bool Paved() const { return this->kerb > 0.1 || (this->cars && this->kmh <= 30); } ///< With pavements, or a lane that is paved from wall to wall. Otherwise verges of grass or gravel.
};
const RoadSpec &SpecOf(RoadKind road);
inline bool HasDoors(RoadKind road) { return road < RoadKind::Highway || road == RoadKind::Lane; } ///< Houses, yards and stops can stand beside it.

/* Canals. A ship of 11 m wide that lies 3.5 m deep fits, see Docs/canals.md. */
constexpr double CANAL_HALF = 10, CANAL_DEPTH = 4; ///< Metres: half the width of the water, and its depth.
constexpr double LOCK_HALF = 6;        ///< Half the width of a lock, between its walls.
constexpr double LOCK_LONG = 90;       ///< Between the gates.
constexpr double LOCK_ROOM = 110;      ///< With the heads that hold the gates. So long the canal must be straight.
constexpr double LOCK_RISE = 6;        ///< The highest step of one lock.
constexpr double TROUGH = 5;           ///< From the water of an aqueduct down to the lowest part of the bridge.

/** A step in the water of a canal. Its height is `a` before it and `b` after it, seen along the edge. */
struct Lock {
	uint32_t id = 0;                  ///< Stays the same when the canal is divided.
	double s = 0;                     ///< Its middle.
	double a = 0, b = 0;
	double Low() const { return std::min(this->a, this->b); }
	double High() const { return std::max(this->a, this->b); }
	double Gate() const { return this->s + (this->b > this->a ? 1 : -1) * LOCK_LONG / 2; } ///< The upper gate. Before it the water lies low, as long as nobody uses the lock.
	bool operator==(const Lock &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.s, s.a, s.b); }
};

/** A part of a bridge that opens for ships. See leaf.h. */
struct Leaf {
	uint32_t id = 0;                  ///< Stays the same when the road or track is divided.
	double s = 0, half = 0;           ///< Its middle, and half its length.
	double room = 0;                  ///< Metres from the water to its beams when it is closed. Ships that fit below it do not ask.
	bool operator==(const Leaf &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.s, s.half, s.room); }
};
bool LeafWithin(const class Network &net, Vec2 p, double room); ///< A part that opens lies so close to this place.
bool CanOpen(BridgeKind kind);         ///< Whether a bridge of this kind can have such a part.

/** One road, track or canal between two nodes. */
struct Edge {
	uint32_t id = 0;
	Kind kind = Kind::Road;
	uint32_t a = 0, b = 0;            ///< Nodes at the start and the end.
	Path path;
	std::vector<Vec2> line;           ///< Points of the path at equal distances of about 2 m.
	std::vector<double> z;            ///< Height for each of those points. Of a canal: of its water.
	std::vector<uint8_t> bridge;      ///< A Bed for each of those points: 0 where it lies on the ground.
	std::vector<double> crossings;    ///< Distances where a road crosses a track at the same height.
	double cut_a = 0, cut_b = 0;      ///< Crossings of roads take the first and the last part.
	uint8_t owner = 0;                ///< Company. 0: a town, or nobody.
	BridgeKind bridge_kind = BridgeKind::Auto; ///< Of all its bridges. Auto when it has none.
	Rail rail = Rail::Plain;
	RoadKind road = RoadKind::Street;
	int8_t one_way = 0;               ///< 1: only from a to b, -1: only from b to a.
	bool tram = false;                ///< Rails for trams in the road, with wires.
	std::vector<Lock> locks;          ///< Of a canal, from a to b.
	uint8_t toll = 0;                 ///< What others pay on a road of a company. 0: nothing, 1 to 3: low, normal, high. See TollFor.
	std::vector<Leaf> leaves;         ///< Of a bridge, from a to b.
	/** The line follows from the path. */
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.a, s.b, s.path.arcs, s.path.length, s.z, s.bridge, s.crossings, s.cut_a, s.cut_b, s.owner, s.bridge_kind, s.rail, s.road, s.one_way, s.tram); a.Since(2, s.locks); a.Since(2, s.toll); a.Since(3, s.leaves); }

	double Length() const { return this->path.length; }
	double Spacing() const { return this->path.length / (this->line.size() - 1); }
	double Z(double s) const;
	const Lock *LockNear(double s, double room = LOCK_ROOM / 2) const; ///< A lock at most so far from this place.
	const Leaf *LeafNear(double s, double room = 0) const; ///< A part that opens, at this place or so far from it.
	double Slope(double s) const;     ///< Rise for each metre, towards b.
	Bed On(double s) const;           ///< What it lies on there.
	bool OnBridge(double s) const { return this->On(s) == Bed::Bridge; }
	bool InTunnel(double s) const { return this->On(s) == Bed::Tunnel; }
	double BedSpeed(double s) const;  ///< The highest speed that a bridge allows here, in metres each second. 1e9 elsewhere.
	std::vector<Vec2> Open() const;   ///< The points that are not in a tunnel.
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
/** Where an edge went when it became a part of a longer one. Turned: it lies the other way round there. */
struct MovedTo { uint32_t edge = 0; double at = 0, length = 0; bool turned = false; double Of(double s) const { return this->turned ? this->at + this->length - s : this->at + s; } };
/** A place where an edge crosses another one at the same height, without a node: two tracks, or a road and a track. */
struct Meet { double s = 0; uint32_t edge = 0; double other = 0; };

class Network {
public:
	Paged<EdgePtr> edges{nullptr};       ///< The place in the list is the id. Ids are never used again.
	Paged<NodePtr> nodes{nullptr};

	const Edge *GetEdge(uint32_t id) const { return id < this->edges.size() ? this->edges[id].get() : nullptr; }
	const Node *GetNode(uint32_t id) const { return id < this->nodes.size() ? this->nodes[id].get() : nullptr; }
	std::vector<uint32_t> Near(double x0, double y0, double x1, double y1) const; ///< Edges that may touch a rectangle, in order of id.
	Hit Nearest(Vec2 p, double reach, Kind kind, bool tunnels = false) const; ///< Tunnels only count when asked.
	/** Where this road or track crosses others at the same height, from a to b. It follows from the lines, so it is never saved. After building, ask it
	 * for the new edges: the edges it names must be drawn again too. */
	std::vector<Meet> MeetsOf(uint32_t edge) const;
	Hit NearestDoor(Vec2 p, double reach) const; ///< The nearest road where houses can have their door.

	/* For a network that is not in the world yet. */
	uint32_t AddNode(Vec3 p);
	uint32_t AddEdge(Kind kind, uint32_t a, uint32_t b, const Path &path, const std::vector<double> &z, const std::vector<uint8_t> &bridge, uint8_t owner = 0);
	/** Divides an edge at some distances. Gives the new nodes, and the parts in order from a to b. */
	void Split(uint32_t id, const std::vector<double> &at, std::vector<uint32_t> &nodes, std::vector<uint32_t> &parts);
	/** Makes one track of pieces that follow each other. @param turned Which of them go the other way. @return Its number, or 0 when they differ too much for that. */
	uint32_t Join(const std::vector<uint32_t> &pieces, const std::vector<bool> &turned, std::map<uint32_t, MovedTo> &joined);
	void RemoveEdge(uint32_t id);  ///< Also removes nodes that nothing uses any more.
	void Replace(std::shared_ptr<const Edge> edge) { const uint32_t id = edge->id; this->edges.Change(id) = std::move(edge); }

	void Save(Saver &s) const;
	bool Load(Loader &l);
	bool Sound() const;                      ///< Lines end at their points and have no gaps, after loading. Wide limits: only what never was right in any version.          ///< Into an empty network. False when it makes no sense.

	/** Adds a network that lies somewhere else. Its ids become higher by the size of this one. */
	void Append(const Network &other);
	/** Takes back what happened between two older states, and keeps what came after them. Null if later parts depend on it. */
	std::shared_ptr<Network> Without(const Network &before, const Network &after) const;

private:
	Paged<std::shared_ptr<const std::vector<uint32_t>>, 64> cells; ///< Squares of 256 m. Null: nothing there.
	void Index(const Edge &edge, bool add);
	void Link(uint32_t node, uint32_t edge, bool add);
};
using NetworkPtr = std::shared_ptr<const Network>;

struct House { Vec3 p; float turn, size; uint8_t kind; };
using HousesPtr = std::shared_ptr<const std::vector<House>>;

Hit NearestOf(const Edge &edge, Vec2 p, bool tunnels = true); ///< The place on this edge.
bool CloserThan(const Edge &edge, Vec2 p, double reach); ///< Exactly NearestOf(edge, p, false).distance < reach, and quick for those that lie far away.

constexpr int32_t TRACK_APART = 5500;  ///< Millimetres between two tracks beside each other: room for signals and for two bridges.
constexpr int32_t HIGHWAY_APART = 15000; ///< And between the two halves of a highway.
constexpr int64_t TRAM_PRICE = 13500;  ///< Cents for each metre of tram rails and wires in a road.

constexpr int32_t OWN_RADIUS_MOST = 3000, OWN_GRADE_LEAST = 2; ///< Metres, and thousandths.
/** What the player draws. Whole numbers, so that every computer builds the same. */
struct Draft {
	Kind kind = Kind::Road;
	int32_t ax = 0, ay = 0, bx = 0, by = 0;   ///< Millimetres.
	int32_t a_up = 0, b_up = 0;               ///< Millimetres above the ground.
	bool has_dir = false;                     ///< Leave a towards (dx, dy).
	int32_t dx = 0, dy = 0;
	bool straight = false;                    ///< A road goes straight, and does not follow the road that it starts from.
	BridgeKind bridge = BridgeKind::Auto;     ///< For all bridges that it needs.
	Rail rail = Rail::Plain;
	/** Where more than one is possible: as usual, bridges and tunnels as soon as they can, or banks and cuttings as long as they can. */
	enum class Wish : uint8_t { Usual, Structures, Earth, COUNT } wish = Wish::Usual;
	bool steady = false;                      ///< One even slope from a to b, through hills and over valleys. Otherwise it follows the land.
	/** Along tracks or roads that exist, from the place nearest to a to the place nearest to b. A loop leaves that track and joins it again. */
	enum class Beside : uint8_t { No, Parallel, Loop, COUNT } beside = Beside::No;
	int32_t apart = TRACK_APART;              ///< Millimetres towards Vec2::Left(): to the right, seen from a to b. Less than 0: to the left.
	bool slip = false;                        ///< A curve from one track to the other where they cross. See SlipsAt().
	RoadKind road = RoadKind::Street;
	int8_t one_way = 0;                       ///< 1: only from a to b, -1: only from b to a. A highway always has a direction: 0 goes on in the direction of the highway that it joins, or else from a to b.
	bool tram = false;                        ///< With rails for trams. A tram track always has them.
	bool exact = false;                       ///< The end stays where it is. Otherwise a line that is almost straight becomes quite straight, and ends beside b.
	bool other = false;                       ///< With `beside`: a track follows a road, and a road follows a track.
	bool has_end = false;                     ///< Arrive at b as if the line went on towards (ex, ey). What b joins comes first, as at a. With has_dir too: an S or a hook in one piece.
	int32_t ex = 0, ey = 0;
	bool opens = false;                       ///< Its bridges open for ships: a part over each canal, and one over the deepest water of each river or bay. So it may be low.
	int32_t own_radius = 0;                   ///< Stricter limits of the player for a main line: the smallest bend in metres, and the steepest slope in thousandths. 0: what is possible. Not with `beside`: that line follows another one.
	int32_t own_grade = 0;
	bool operator==(const Draft &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.ax, s.ay, s.bx, s.by, s.a_up, s.b_up, s.has_dir, s.dx, s.dy, s.straight, s.bridge, s.rail, s.wish, s.steady, s.beside, s.apart, s.slip); a.Since(2, s.road); a.Since(2, s.one_way); a.Since(2, s.tram); a.Since(2, s.exact); a.Since(2, s.other); a.Since(2, s.has_end); a.Since(2, s.ex); a.Since(2, s.ey); a.Since(3, s.opens); a.Since(6, s.own_radius); a.Since(6, s.own_grade); }
};
/** The curves that let trains change from one track to the other where two tracks cross. One for a single slip, or two. Empty when that is not possible there. Build them with one command. */
std::vector<Draft> SlipsAt(const Network &net, Vec2 p, bool both, std::string &problem);

/** The other half of a highway, beside the first one and in the other direction. Plan the first half, then build both drafts with one command. */
Draft OtherHalf(const struct Plan &first, bool left_hand = false);

/** Where an end of a draft joins something that exists. */
struct Snap { enum Type : uint8_t { None, AtNode, OnEdge } type = None; uint32_t id = 0; double s = 0; Vec3 p; };

struct Plan {
	Draft draft;
	bool ok = false;
	std::string problem;             ///< Why it cannot be built, for the player.
	Vec3 where;                      ///< The place of the problem.
	Snap a, b;
	std::vector<Lock> locks;         ///< Of a canal.
	std::vector<Leaf> leaves;        ///< Parts of its bridges that open for ships.
	Path path;
	std::vector<Vec3> line;
	std::vector<double> ground;
	std::vector<uint8_t> state;      ///< For each point: 0 on the ground, 1 on a bridge, 2 wrong, 3 in a tunnel, 4 a canal in water that is there already.
	std::vector<Vec3> joints;        ///< New crossings.
	double length = 0, radius = 1e9, grade = 0;
	double speed = 0;                ///< How fast vehicles can go everywhere on it, in metres each second: the tightest bend, a slow bridge and the kind of track or road. NO_LIMIT: only the train counts.
	int64_t cost = 0;                ///< In cents.
	BridgeKind bridge = BridgeKind::Auto; ///< The kind that it gets. Auto: it has no bridge.
	double bridge_length = 0, bridge_height = 0; ///< Of the longest and the highest one. For a list of kinds that fit, see Unfit().
	double tunnel_length = 0;        ///< Of all tunnels.
	int trees = 0;                   ///< That have to go. They are in the price.

	/* Only when it can be built. */
	std::shared_ptr<Network> after;
	std::vector<uint32_t> fresh;     ///< New edges.
	std::vector<uint32_t> touched;   ///< Nodes with another crossing than before.
	std::map<uint32_t, std::vector<uint32_t>> split; ///< Old edges, and the parts that took their place.
	std::shared_ptr<const Layout> layout; ///< Platforms and stops, on the new edges. Null when the surroundings have none.
	std::shared_ptr<const Rails> rails;   ///< Signals, depots and waypoints, in the same way.
	std::shared_ptr<const Streets> streets; ///< Depots beside roads and their waypoints, in the same way.
};

constexpr double FASTEST = 28;
inline double BendSpeed(double curve) { return curve < 1e-6 ? FASTEST : std::min(FASTEST, std::sqrt(1.6 / curve)); }
inline double ClimbSpeed(double climb) { return std::clamp(26 - climb * 500, 9.0, FASTEST); }

/** How far a bridge can stand out beyond its deck before it touches what is beside it. Less than 0: the bridge beside it stands out too far. @param half Half the width of its deck, see DeckHalf(). @param self An edge that does not count. */
double RoomBeside(const Network &net, double half, const std::vector<Vec3> &line, const std::vector<uint8_t> &beds, uint32_t self = 0);
bool SharedSide(const Network &net, const Edge &bridge, double s, bool left); ///< Another line lies on the same deck on this side, so no wall or railing stands there.

inline double DeckHalf(Kind kind, RoadKind road) { return kind == Kind::Road ? RulesOf(kind, road).side : kind == Kind::Canal ? CANAL_HALF + 1.5 : 2.65; }

/** An end of a tunnel in the open air. */
struct Mouth {
	uint32_t edge = 0;
	double s = 0;                    ///< Where the tunnel begins, along the edge.
	Vec3 p;                          ///< The height of the road or track.
	Vec2 in;                         ///< The way into the ground.
	int group = 0;                   ///< Mouths with the same number belong together: they need one wall with a wide opening, or openings beside each other.
};
constexpr double MOUTHS_TOGETHER = 7.5, MOUTHS_APART = 13; ///< Metres between two tracks. In between there is no room for two walls, so that is refused.
std::vector<Mouth> MouthsIn(const Network &net, Vec2 low, Vec2 high); ///< Those of all edges that touch this rectangle, from left to right in each group.

/** What the command Remove would take away at a place: an edge, a house, or nothing. */
struct Target { uint32_t edge = 0; int house = -1; uint32_t building = 0; uint32_t platform = 0, depot = 0, yard = 0, harbour = 0, wall = 0; }; ///< Harbour: a shipyard or a buoy. Edge: a canal too. Platform: a Slab, or the Berth of a stop on a road. Yard: a depot beside a road.
Target FindTarget(const Network &net, const std::vector<House> &houses, Vec2 p, const Surroundings *around = nullptr);

Snap FindSnap(const Network &net, Kind kind, Vec2 p);
std::vector<Vec2> WaysOn(const Network &net, Kind kind, const Snap &snap); ///< Directions in which a new line can go on from a place that exists.
bool SlopeAt(const Network &net, const Snap &snap, Vec2 way, double &slope); ///< Rise for each metre when going on from a place in a direction.
constexpr int64_t TREE_PRICE = 4000;  ///< Cents to fell one tree.
constexpr double EARTH_PRICE = 30;     ///< Cents for one cubic metre near the old surface. The same for lines, stations and brushes, so that shaping the land first makes no line cheaper.
constexpr double EARTH_TWICE = 15;     ///< At this height or depth in metres it costs twice as much, at twice that five times. So a bank is cheap, and a mountain is not.
/** Cents for each square metre that goes so many metres up or down from the old surface. */
inline double EarthPrice(double metres) { return EARTH_PRICE * (metres + metres * metres * metres / (3 * EARTH_TWICE * EARTH_TWICE)); }
constexpr double TUNNEL_DEPTH = 8;     ///< So deep below the ground a line must lie before a tunnel is possible.
constexpr double HIGHEST_BRIDGE = 60; ///< Metres above the ground.
inline double TreeRoom(const Edge &edge) { return RulesOf(edge).flat + 3; } ///< Trees closer to the middle of a line have to go.
/** Works out what a draft would build. The preview and the building use the same plan. Safe on any thread. @param around World::Around(), null in the test region. */
Plan MakePlan(const Terrain &land, const Network &net, const std::vector<House> &houses, const Draft &draft, const Surroundings *around = nullptr);
/** Several drafts that belong together, each on top of the ones before it. The heights of the land do not follow yet, so a price can differ a little. */
std::vector<Plan> MakePlans(const Terrain &land, const Network &net, const std::vector<House> &houses, const std::vector<Draft> &drafts, const Surroundings *around = nullptr);
bool UpdateCuts(Network &net, uint32_t node); ///< Makes room for a crossing. False if a road is too short.
bool SoundCrossing(const Network &net, uint32_t node); ///< Its surface nowhere folds over itself.
bool OnGround(const Edge &edge, double from, double to); ///< No bridge and no tunnel between two distances.
bool OneBed(const Network &net, uint32_t node); ///< A crossing of roads lies on the ground with all of them, or on a bridge with all.
Corridor CorridorOf(const Edge &edge);
Channel ChannelOf(const Edge &canal); ///< What must be dug for it.

/** What a canal could look like at one place, for CanalLevels(). */
struct CanalPlace {
	double ground = 0;
	double water = -1e9;             ///< Of a river, lake or sea that is there already. -1e9: none.
	bool straight = false;           ///< A lock may stand here.
	bool fixed = false;              ///< Only `level` is possible.
	double level = 0;
	double low = 1e9, high = 1e9;    ///< Between these heights something is in the way.
};
struct CanalWish { double spacing = 10; bool free_a = true, free_b = true; double a = 0, b = 0; }; ///< Free: the level at an end may differ a little from this one.
/** The cheapest levels and locks. A level for each place, and the locks with distances from the first place. Says why it is not possible. */
std::string CanalLevels(const std::vector<CanalPlace> &places, const CanalWish &wish, std::vector<double> &levels, std::vector<Lock> &locks);
constexpr int64_t LOCK_PRICE = 45000000, LOCK_METRE = 6000000; ///< Cents: 450,000 for a lock, and 60,000 for each metre that it rises.
/** Stretches of road from one place to another, the shortest way: each edge, and whether it is passed from a to b. Empty when there is no way of at most this length. */
std::vector<std::pair<uint32_t, bool>> WayAlong(const Network &net, const Hit &from, const Hit &to, Kind kind, double longest, bool straight_on);

} // namespace rv
