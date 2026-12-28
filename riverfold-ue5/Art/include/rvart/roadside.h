// Riverfold: what stands beside roads for buses, trucks and trams: depots, stops and yards with bays. The rules say where.
#pragma once
#include "industry.h"

namespace rv::art {

/* ---- Depots. ---- */

struct RoadDepotArt {
	bool tram = false;
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
};
constexpr double ROAD_DEPOT_WALL = 2.2; ///< From the gate to the wall with the door.
constexpr double ROAD_DEPOT_DOOR = 7.0; ///< Width of the door: the longest tram swings out this far in the bend. It is 5.5 m high.
/** 18 m wide and 16 m deep. The frame is that of the gate: its place rv::Yard::p, x is rv::Yard::in, y to the left of that. z = 0 is level ground. */
WorksLook BuildRoadDepot(const RoadDepotArt &depot, const Frame &gate);
/** Two leaves that slide to the sides, inside. `open` goes from 0 to 1. */
void PoseRoadDepotDoor(const RoadDepotArt &depot, const Frame &gate, double open, std::vector<Placement> &out);

/* ---- Stops at the kerb. ---- */

enum class StopFor : uint8_t { Bus, Truck, Tram };
struct StopArt {
	StopFor what = StopFor::Bus;
	/** The edge of the asphalt, `s` metres from the middle of the stop: at the height of the road there, x away from the road, y along it, z up. */
	std::function<Frame(double s)> along;
	double length = 14;
	double pavement = 2.4, kerb = .14;    ///< RoadSpec::side and RoadSpec::kerb.
	double room = 0;                      ///< Metres behind the pavement where nothing stands. A shelter needs 2.2 m with the pavement.
	bool forward = true;                  ///< Vehicles drive the way y points. False with traffic on the left.
	int year = 1950;                      ///< A shelter of glass from 1965 on.
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
};
WorksLook BuildStop(const StopArt &stop);
/** Paint on the asphalt, 2.6 m wide. A mesh for each stop, like the road. */
Shape PaintStop(const StopArt &stop);
constexpr int STOP_WAITING = 12;
/** People who wait, or goods at a truck stop: always 12 pieces, -1 for those who are not there. `waiting` counts from 0 to 12. */
void PoseWaiting(const StopArt &stop, int waiting, std::vector<Placement> &out);

/* ---- Yards with bays. ---- */

struct BayYardArt {
	bool truck = false;
	int bays = 4;                         ///< 2 to 10.
	/** The edge of the pavement where vehicles drive in, at the height of rv::Slab::z. x points into the yard, away from the road, and y along the road to the way out. With traffic on the left these axes turn the other way around, and that is fine. */
	Frame corner;
	std::function<double(double y)> road; ///< Height of the edge of the pavement, above the yard. Empty when it is level.
	int year = 1950;
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
};
constexpr double BAY_YARD_DEEP = 38;
constexpr double BayYardLong(int bays) { return 21 + 5 * (bays - 1) + 29; } ///< As rv::BaysLong. The ground begins 3 m after `corner`, and ends 3 m before this.
WorksLook BuildBayYard(const BayYardArt &yard);
Shape PaveBayYard(const BayYardArt &yard); ///< The ground, its lines and a lawn. A mesh for each yard.

/** 0 a depot for buses, 1 for trams, 2 stops, 3 a yard for buses, 4 a yard for trucks. */
std::vector<Placement> SampleRoadside(int which, Shape &body);

} // namespace rv::art
