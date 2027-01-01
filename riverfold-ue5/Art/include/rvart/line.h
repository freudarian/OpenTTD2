// Riverfold: what stands along roads and tracks: signals, depots, level crossings and bridges. The rules say where, and what they show.
#pragma once
#include "rvart/safe.h"
#include "industry.h"

namespace rv::art {

/** What trains ride on. For more about beams and guideways see way.h. */
enum class Way : uint8_t { Rails, Beam, Glide };

/* ---- Signals. ---- */

struct SignalArt {
	enum class Kind : uint8_t {
		Path,     ///< Red arm with a white band.
		OneWay,   ///< The same, with an arrow below it.
		Block,    ///< Red arm with a notch in its end.
		Entrance, ///< Yellow arm with a notch.
		Exit,     ///< Red arm with a ring.
		Combined, ///< Entrance and exit above each other.
		End
	} kind = Kind::Path;
	enum class Look : uint8_t { Arms, Lights } look = Look::Arms; ///< Arms in the early years, and lights later.
	double clear = 0;       ///< 0 red to 1 green. Let it move in about .6 s; what shows a colour changes at .5.
	bool hanging = false;   ///< It stands on a gantry instead of the ground, and is lower.
};
constexpr double SIGNAL_BESIDE = 2.6; ///< From the middle of the track to the post.
/** Pieces of a signal, always the same number for the same kind and look. x points to the train that reads it, and z = 0 is the ground, or the deck of the gantry. */
void PoseSignal(const SignalArt &signal, const Frame &frame, std::vector<Placement> &out);
struct SignalLight { V3 at; V3 colour; }; ///< In the frame of the signal. It shines along x.
std::vector<SignalLight> LightsOf(const SignalArt &signal);
/** Gantry over tracks, from the foot of one leg to that of the other. Hang signals at `GANTRY_HIGH` above it. */
std::vector<Placement> BuildGantry(V3 a, V3 b);
std::vector<Placement> BuildGantry(V3 a, V3 b, double deck); ///< With the height of its deck, for legs that stand lower than the tracks.
constexpr double GANTRY_HIGH = 6.6;
/** Signals that stand beside each other on tracks beside each other hang on one bridge. Only the picture: the rules keep each signal at its own track. */
struct SignalPlace { uint32_t id = 0; V3 track; V3 way; };  ///< The middle of its track, and the direction of the trains that read it, both flat.
struct SignalBridge { V3 a, b; std::vector<uint32_t> ids; }; ///< The feet of the two legs, both on the ground.
/** Tracks at most BRIDGE_GAP apart, so that one track without a signal may lie between them; signals at most 4 m before or behind the first, and tracks as good as parallel and level. In the order of `posts`, always the same. */
std::vector<SignalBridge> BridgesOver(std::span<const SignalPlace> posts);
constexpr double BRIDGE_GAP = 11, BRIDGE_LEG = 3.1; ///< From the middle of the outermost track to the leg.
/** Where a signal of such a bridge stands on it: right above its track, a little to the side of its post, so that signals for both directions of one track don't touch. */
Frame OnBridge(const SignalBridge &bridge, const SignalPlace &post, double side);

/* ---- Depots. ---- */

/** How a depot looks. */
enum class DepotLook : uint8_t { Brick, Timber, Log, Clay, Hut, Steel, Toy, End };
/** The look of a depot in a world. In the early years boards stand beside bricks, and later halls of steel come. Each depot changes in a year of its own. */
DepotLook DepotLookOf(int year, Clime clime, bool dry, uint64_t seed);
struct DepotColours { V3 wall, roof, door; };
DepotColours ColoursOf(DepotLook look, Clime clime, bool dry, uint64_t seed);

struct DepotArt {
	int tracks = 1;            ///< 1 to 6, beside each other.
	double length = 24;
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	Way way = Way::Rails;      ///< Other tracks get a light hall with a floor, without smoke, coal and water.
	int year = 1950;
	Clime clime = Clime::Mild;
	bool dry = true;           ///< Only for Hot: false where jungle grows.
	bool varied = false;       ///< Follow the year and the world. Otherwise it is of bricks.
	bool local = false;        ///< The late ones of steel belong to their region: see local.h.
};
constexpr double DEPOT_TRACK = 6.5; ///< Between the tracks of a depot.
/** x points out of the doors, along the track, and x = 0 is the wall with the doors. The first track lies at y = 0 and the others follow along y. z = 0 is the height of the track. */
WorksLook BuildDepot(const DepotArt &depot, const Frame &frame);
/** What lies in it: the rails up to its back wall, and stones under its front. */
Shape PaveDepot(const DepotArt &depot, const Frame &frame);
/** The two leaves of the door of a track. `open` goes from 0 to 1. */
void PoseDoors(const DepotArt &depot, const Frame &frame, int track, double open, std::vector<Placement> &out);

/* ---- Level crossings. ---- */

constexpr int CROSSING_ARMS = 1932;
struct CrossingArt {
	/** The road: x along it, y to the left and z up, at a distance from the middle of the crossing. */
	SafeFunction<Frame(double s)> road;
	double angle = Pi / 2;     ///< From the road to the track, more than 0 and less than Pi.
	std::vector<double> tracks{0}; ///< Where the tracks lie, in metres across them, further along the road is more. Planks lie between their rails.
	int year = 1950;               ///< Before CROSSING_ARMS gates of wood turn over a railway, and there are no signs.
	bool toy = false;              ///< Sticks of candy in the place of arms.
	Way way = Way::Rails;          ///< A beam comes up out of the road when the arms are down, and a guideway lies level in it.
};
/** Posts, signs and planks, which stand still. The road lies .02 m below the top of the rails, as in the rules. */
std::vector<Placement> BuildCrossing(const CrossingArt &crossing);
/** Four arms and eight lamps (or only four gates), and then the beam of each track of a monorail. `closed` goes from 0 to 1, and `time` in seconds makes the lamps blink while they are not open. */
void PoseCrossing(const CrossingArt &crossing, double closed, double time, std::vector<Placement> &out);

/* ---- Bridges. ---- */

constexpr double ARCH_SPAN = 12, ARCH_FOOT = 6.5, PIER_WIDE = 2.4, PIER_TALL = 3, GIRDER_DEEP = 1.5, FLOOR_LONG = 4, RAIL_LONG = 2; ///< Sizes of the pieces.

struct BridgeArt {
	bool road = false;                    ///< Or a track.
	/** In the order of rv::BridgeKind. Auto: arches of stone where they fit, or else beams of iron. */
	enum class Style : uint8_t { Auto, Timber, Stone, Iron, Steel, Concrete, SteelArch, Hanging, Cables, Tube, End } style = Style::Auto;
	SafeFunction<Frame(double s)> along; ///< The line at a distance along it: x forward and y to the left. Heights as in the rules.
	double from = 0, to = 100;            ///< The part that is a bridge.
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double s)> free;   ///< Whether a pillar can stand there. Empty when there is nothing below.
	SafeFunction<bool(double s, bool left)> open; ///< Where another track lies on the same deck on that side: no railing, parapet, post or side of an add-on there. Not for kinds with an arch, a truss or cables above the deck, nor for the lamps and flowers of roads. Empty: nowhere.
	double half = 0;                      ///< From the middle to the outside, for roads that are wider or narrower than a street. 0: BridgeHalf(road).
	bool heads = false;                   ///< Both ends rest on a head of stone in the bank, with boulders and plants at its foot. Needs `ground`. False: the beams go into the grass, as until version 35.
	struct Gap { double s = 0, half = 0; };
	/** One side of a field, from an add-on: x outwards from the edge of the deck, y along it, and the deck at height 0. rvui::WhyNotFits has checked it. */
	struct Own { int piece = 0; double length = 0, low = 0; V3 tint{1, 1, 1}; } own; ///< Its length, and how far it reaches down (less than 0). Piece 0: none. Where a line bends too much for it, `style` is shown.
	double apart = 22;                    ///< Metres between pillars, only for `own`.
	std::vector<Gap> gaps;                ///< Parts that open for ships, in their order: middle and half the length. They stay empty, with the room for their piers. See leaf.h.
};
struct BridgeLook {
	std::vector<Placement> still;
	std::vector<Mark> marks;
	bool stone = false;
	std::vector<double> pillars;          ///< Where they stand.
	bool roof = false;                    ///< Overhead wires hang from it, so they need no masts there.
};
BridgeLook BuildBridge(const BridgeArt &bridge);
/** From the middle to the outside of a bridge. */
constexpr double BridgeHalf(bool road) { return road ? 6.78 : 2.62; }

/** Pieces of track from an add-on, one behind the other: x along the track, and z = 0 at the height of the rules. The rails are not part of them. `free` says where they may lie, or is empty. */
std::vector<Placement> BuildTies(const SafeFunction<Frame(double s)> &along, double from, double to, int piece, double length, V3 tint, const SafeFunction<bool(double s)> &free = {});

/* ---- Tunnels. ---- */

struct TunnelArt {
	enum class Kind : uint8_t { Track, Road, Double } kind = Kind::Track; ///< Double: two tracks beside each other in one tunnel.
	SafeFunction<Frame(double s)> along; ///< As for a bridge. Of two tracks, the line in the middle between them.
	double between = 5;                   ///< Metres from track to track, 4.5 to 6.5.
	double from = 0, to = 100;            ///< The part that is a tunnel, from mouth to mouth.
	bool first = true, last = true;       ///< Whether there is a mouth at each end.
};
/** From the middle to the side of a tunnel, and its height above the line in the middle. */
constexpr double TunnelHalf(TunnelArt::Kind kind) { return kind == TunnelArt::Kind::Road ? 7.0 : kind == TunnelArt::Kind::Double ? 5.25 : 2.75; } ///< For two tracks at 5 m.
constexpr double TunnelHigh(TunnelArt::Kind kind) { return kind == TunnelArt::Kind::Road ? 7.0 : kind == TunnelArt::Kind::Double ? 7.6 : 7.2; }
constexpr double TUNNEL_SEEN = 48; ///< So far from a mouth the inside is there. Trains and cars are hidden beyond it.
WorksLook BuildTunnel(const TunnelArt &tunnel);

/** Gives the walls of bridges and tunnels the stone of their world: granite in the north, sandstone in the desert, mossy stone in the rainforest and coloured blocks in the toy world. The mild world keeps its own. `dry`: desert, not rainforest. */
void DressStone(std::vector<Placement> &all, Clime clime, bool dry);

/* ---- Overhead wire. ---- */

struct WireArt {
	SafeFunction<Frame(double s)> along; ///< Of the track, as for a bridge.
	double from = 0, to = 100;
	double side = -1;                     ///< Masts on the right, or 1 for the left.
	SafeFunction<bool(double s)> free;   ///< Whether a mast can stand there. Empty: everywhere.
	SafeFunction<bool(double s)> roof;   ///< Whether a tunnel or a bridge holds the wire there. Empty: nowhere.
};
constexpr double WIRE_HIGH = 5.45; ///< Of the wire above the track. A train touches it here.
constexpr double MAST_BESIDE = 2.95;
/** Masts and wires. The wire starts and ends exactly at `from` and `to`, so that the next track can go on from there. */
std::vector<Placement> BuildWires(const WireArt &wires);

/* ---- Samples. ---- */

/** A track over a valley on arches, and a road beside it on steel. `body` gets the road, the track and nothing else. */
std::vector<Placement> SampleBridges(Shape &body);
double SampleValley(double x, double y);
/** All kinds of bridges beside each other. With `far`, the four that carry the longest spans. */
std::vector<Placement> SampleKinds(Shape &body, bool far);
/** A track and a road that go into a hill, and wires above the track. */
std::vector<Placement> SampleTunnels(Shape &body);
double SampleHill(double x, double y);
/** A depot with two tracks, signals of all kinds, and a level crossing. */
std::vector<Placement> SampleYard(Shape &body, double closed);

} // namespace rv::art
