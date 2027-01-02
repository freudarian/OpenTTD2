// Riverfold: what stands beside roads for buses, trucks and trams: depots, stops and yards with bays. The rules say where.
#pragma once
#include "rvart/safe.h"
#include "industry.h"
#include "goods.h"

namespace rv::art {

/* ---- Depots. ---- */

struct RoadDepotArt {
	bool tram = false;
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	int year = 1950;
	Clime clime = Clime::Mild;
	bool dry = true;           ///< Only for Hot: false where jungle grows.
	bool varied = false;       ///< Follow the year and the world. Otherwise it is of bricks.
	bool local = false;        ///< As DepotArt::local.
};
constexpr double ROAD_DEPOT_WALL = 2.2; ///< From the gate to the wall with the door.
constexpr double ROAD_DEPOT_DOOR = 7.0; ///< Width of the door: the longest tram swings out this far in the bend. It is 5.5 m high.
/** 18 m wide and 16 m deep. The frame is that of the gate: its place rv::Yard::p, x is rv::Yard::in, y to the left of that. z = 0 is level ground. */
/** Depots for trains and for buses in every look: in rows along x, those of buses in front. `which` 0 to 6 is a DepotLook, -1 all. */
std::vector<Placement> SampleDepots(int which, Shape &body);
WorksLook BuildRoadDepot(const RoadDepotArt &depot, const Frame &gate);
/** Two leaves that slide to the sides, inside. `open` goes from 0 to 1. */
void PoseRoadDepotDoor(const RoadDepotArt &depot, const Frame &gate, double open, std::vector<Placement> &out);

/** What people plant beside roads in a world: a tree, `pick` from 0 to 2, and the colour of a lawn. */
int RoadTree(Clime clime, bool dry, int pick);
/** What grows in this world where `piece`, a tree or a bush of the mild world, would stand. All other pieces stay as they are. */
int PlantOf(int piece, Clime clime, bool dry);
V3 LawnColour(Clime clime, bool dry);

/* ---- Stops at the kerb. ---- */

enum class StopFor : uint8_t { Bus, Truck, Tram };
struct StopArt {
	StopFor what = StopFor::Bus;
	/** The edge of the asphalt, `s` metres from the middle of the stop: at the height of the road there, x away from the road, y along it, z up. */
	SafeFunction<Frame(double s)> along;
	double length = 14;
	double pavement = 2.4, kerb = .14;    ///< RoadSpec::side and RoadSpec::kerb.
	double room = 0;                      ///< Metres behind the pavement where nothing stands. A shelter needs 2.2 m with the pavement.
	bool forward = true;                  ///< Vehicles drive the way y points. False with traffic on the left.
	int year = 1950;                      ///< See ShelterOf().
	Clime clime = Clime::Mild; bool dry = true; ///< The shelter of its world: see PortLook().
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	Goods goods = Goods::Crates; V3 load{1, 1, 1}; ///< Of a truck stop: what most of its trucks carry, and its colour. See LoadStopOf().
};
/** What a truck stop is made for, as seen from time to time. `kind` is the player's own number of a freight, -1 for none yet. */
struct StopLoad { int kind = -1, chosen = 0, held = 0; bool operator==(const StopLoad &) const = default; }; ///< The day on which it was chosen, and the last on which no other kind clearly led.
/** It changes when another kind brought half as much again for 90 days on end, and at most once in a year. `most` is what the leading kind brings, and `own` what the present one does. */
StopLoad NextLoad(StopLoad was, int leader, double most, double own, int day);
/** What stands at a truck stop: boxes for a heap, a rack for logs, a tank, a pen, a vault, or a shed for all others. */
int LoadStopOf(Goods goods);
/** Roof for who waits: the own one of each world, then glass from 1965, and slim since 2008. The other worlds keep theirs until 1995, and the toy world always. */
int ShelterOf(int year, Clime clime, bool dry);
WorksLook BuildStop(const StopArt &stop);
/** Paint on the asphalt, 2.6 m wide. A mesh for each stop, like the road. */
Shape PaintStop(const StopArt &stop);
constexpr int STOP_WAITING = 12;
/** People who wait, or goods at a truck stop: always 12 pieces (24 for heaps, with their boxes), -1 for those who are not there. `waiting` counts goods from 0 to 12, and people one by one: those after the 12th come behind them, for as many as there is room. */
void PoseWaiting(const StopArt &stop, int waiting, std::vector<Placement> &out);

/* ---- Yards with bays. ---- */

struct BayYardArt {
	bool truck = false;
	bool tram = false;                    ///< Longer bays and wider bends: rv::Slab::rails. Draw rails and wires along rv::BayLine yourself, see ROADSIDE.md.
	int bays = 4;                         ///< 2 to 10.
	bool hall = false;                    ///< rv::Slab::cover: a hall stands over the bays (BuildHall in place.h), so the small roofs are left out.
	/** The edge of the pavement where vehicles drive in, at the height of rv::Slab::z. x points into the yard, away from the road, and y along the road to the way out. With traffic on the left these axes turn the other way around, and that is fine. */
	Frame corner;
	SafeFunction<double(double y)> road; ///< Height of the edge of the pavement, above the yard. Empty when it is level.
	Clime clime = Clime::Mild; bool dry = true; ///< Houses and shelters of its world: see PortLook().
	int year = 1950;
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	Goods goods = Goods::Crates; V3 load{1, 1, 1}; ///< As in StopArt.
};
constexpr double BAY_YARD_DEEP = 38, TRAM_YARD_DEEP = 60;
constexpr double BayYardLong(int bays, bool tram = false) { return (tram ? 30 : 21) + 5 * (bays - 1) + (tram ? 44 : 29); } ///< As rv::BaysLong. The ground begins 3 m after `corner`, and ends 3 m before this.
WorksLook BuildBayYard(const BayYardArt &yard);
Shape PaveBayYard(const BayYardArt &yard); ///< The ground, its lines and a lawn. A mesh for each yard.

/* ---- One bay beside the lane. ---- */

/** A yard with one bay (rv::Berth::Lay()): it lies where the pavement was, and that goes around it. */
struct LayArt {
	bool truck = false;
	/** The edge of the asphalt, `s` metres from the middle between Berth::from and Berth::to: at the height of the road, x away from the road, y along it, z up. As in StopArt. */
	SafeFunction<Frame(double s)> along;
	double half = 4, side = 2.4, kerb = .14; ///< RoadSpec::half, RoadSpec::side and RoadSpec::kerb.
	double lane = 2;                         ///< From the middle of the road to the middle of the lane beside it: the size of rv::Lanes::OffsetOf.
	bool forward = true;                     ///< Vehicles drive the way y points. False with traffic on the left.
	Clime clime = Clime::Mild; bool dry = true; ///< The shelter of its world: see PortLook().
	int year = 1950;
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	Goods goods = Goods::Crates; V3 load{1, 1, 1}; ///< As in StopArt.
};
constexpr double LAY_DEEP = 3.4, LAY_LONG = 54.2, LAY_STAND = 36.1; ///< tune::LAY_WIDE, rv::BaysLong(1), and from the way in to the front of a vehicle that stands.
/** Width of the bay, `u` metres from the way in. */
double LayEdge(const LayArt &lay, double u);
Shape PaveLay(const LayArt &lay);        ///< The bay, its lines, the kerb and the pavement around it: all of that side from half to half + side + 3.4, over LAY_LONG metres. A mesh for each bay.
WorksLook BuildLay(const LayArt &lay);   ///< Sign, shelter and what else stands there.
StopArt StopOf(const LayArt &lay);       ///< For PoseWaiting.

/* ---- Traffic lights. ---- */

struct RoadLightArt {
	enum class Show : uint8_t { Red, RedAmber, Green, Amber } show = Show::Red;
	bool wide = false;        ///< More than one lane in this direction: a second lamp hangs over the road.
	bool left_hand = false;   ///< Traffic on the left.
	double kerb = .14;        ///< RoadSpec::kerb.
	int year = 1980;          ///< Cast iron before 1960, and slim since 2005.
	bool toy = false;         ///< Of candy.
};
/** What a lamp shows, `seconds` after rv::Traffic::LampOf changed: amber for a moment, as people expect. */
RoadLightArt::Show ShowOf(bool green, double seconds);
/** The lights for one arm of a crossing. The frame: the edge of the asphalt where the first vehicle waits, on the side where it drives, at the height of the road. x points back to who is waiting. Always the same number of pieces for the same `wide`. */
void PoseRoadLight(const RoadLightArt &light, const Frame &frame, std::vector<Placement> &out);
std::vector<Mark> MarksOf(const RoadLightArt &light, const Frame &frame); ///< Where it shines, for the night.
/** White line where vehicles wait: from the edge of the asphalt over `width` metres of lanes. In the same frame. */
void PaintWait(const RoadLightArt &light, const Frame &frame, double width, Shape &out);

/* ---- Tram rails and wires. ---- */

enum class TramBed : uint8_t { None, Setts }; ///< None: only rails, for crossings, bends into depots and tracks on grass.
/** Rails in the road along the middle of a track, 1.5 m apart, as part of a mesh. `line` lies on the road, for example rv::Turn::line, or points of rv::Lanes::Point every 2 m or less. */
void PaveTramRails(std::span<const V3> line, TramBed bed, Shape &out);
/** The wire above the same line, at TRAM_WIRE. */
void HangTramWire(std::span<const V3> line, std::vector<Placement> &out);
struct TramPostArt {
	SafeFunction<Frame(double s)> along; ///< The middle of the road: x along it, y to the left and z up.
	double from = 0, to = 100;            ///< Without the crossings at its ends.
	double half = 4, kerb = .14;          ///< RoadSpec::half and RoadSpec::kerb.
	std::vector<double> tracks{-2, 2};    ///< Where the tracks lie, in metres to the left.
	SafeFunction<bool(double s)> free;   ///< Whether posts can stand there: not before a gate or at a stop. Empty: everywhere.
	V3 colour = Rgb(0x35594C);
};
/** Posts on both sides, at most 28 m apart, with a wire between them that carries the others. */
std::vector<Placement> BuildTramPosts(const TramPostArt &posts);
/** The way of a tram between a lane and the rails inside its depot, for the two functions above. `on` is the place on the lane 9 m before the gate, or behind it, and `way` points along the lane towards the gate. */
std::vector<V3> TramDepotLine(V3 on, V3 way, const Frame &gate, double pavement);

/** 0 a depot for buses, 1 for trams, 2 stops, 3 a yard for buses, 4 a yard for trucks, 5 a crossing with lights and tram rails, 6 a yard for trams, 7 a bay beside a street, 8 beside a country road, 9 beside an avenue, 10 shelters of all worlds, 11 cars since 2000 and those of the toy world, 12 to 19 yards of the other worlds, 20 to 22 level crossings, 23 truck stops, 24 traffic lights. */
std::vector<Placement> SampleRoadside(int which, Shape &body);

} // namespace rv::art
