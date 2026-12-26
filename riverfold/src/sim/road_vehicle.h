/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file road_vehicle.h Buses and trucks: finding a way, driving, queueing and overtaking. */

#ifndef RIVERFOLD_SIM_ROAD_VEHICLE_H
#define RIVERFOLD_SIM_ROAD_VEHICLE_H

#include "road.h"
#include "train.h"

#include <unordered_map>
#include <vector>

namespace rf {

constexpr Vec2 ROAD_DEPOT_HALF_SIZE{5.5, 7}; ///< Along the road, and away from it.

/** Rules for traffic. Vehicles drive on the right. */
namespace rules {
	constexpr double ROAD_STOP_LENGTH = 28;       ///< Room for two vehicles in each direction.
	constexpr double ROAD_STOP_SHORTEST = 14;     ///< Room for one vehicle in each direction, in a short street.
	constexpr double ROAD_DEPOT_LENGTH = 11;      ///< Along the road.
	constexpr Money ROAD_STOP_PRICE = 4800;       ///< Two tiles of 200 in OpenTTD.
	constexpr Money ROAD_DEPOT_PRICE = 6000;
	constexpr Money ROAD_FACILITY_DEMOLITION = 1200;
	constexpr double ROAD_SERVICE_DETOUR = 2000;  ///< Cost of the way to a depot for a service, as max_go_to_depot_penalty in OpenTTD. It goes further when the service is late.
	constexpr double ROAD_BRAKING = 1.6;          ///< m/s2 that a driver plans with.
	constexpr double ROAD_FULL_BRAKING = 4;       ///< m/s2 in an emergency.
	constexpr double ROAD_GAP = 2.5;              ///< Metres between two vehicles that stand in a queue.
	constexpr double ROAD_TURN_REACH = 7;         ///< Metres before and after a junction in which a vehicle turns.
	constexpr uint32_t ROAD_WORKS_TICKS = 16 * 138; ///< How long a street is closed.
	constexpr double ROAD_WORKS_SPEED = 4;        ///< m/s in a town with road works.
	constexpr double CROSSING_WARNING = 10;       ///< Seconds before a train arrives that a level crossing closes.
	constexpr uint32_t ROAD_PATIENCE = 800;       ///< Steps in a jam after which a vehicle squeezes through. 1,480 ticks in OpenTTD, the same part of a month.
	constexpr uint32_t JUNCTION_PATIENCE = 100;   ///< Steps that a vehicle gives way at a junction.
	constexpr uint32_t WRECK_TICKS = 1200;        ///< Steps before a wreck is taken away.
	constexpr uint32_t DEPOT_DOOR_TICKS = 40;     ///< Steps to drive in or out of a depot.
	constexpr size_t ROAD_PATH = 8;               ///< Roads that a vehicle plans ahead.
}

enum class CrossingState : uint8_t { Open, Closed, Train };

/** One side of a road: the lane from its start to its end, or the other one. */
struct RoadLane {
	RoadID road = INVALID_ID;
	bool reversed = false; ///< From the end to the start of the road.

	bool operator==(const RoadLane &) const = default;
	uint32_t Key() const { return this->road * 2 + (this->reversed ? 1 : 0); }
	RoadLane Back() const { return {this->road, !this->reversed}; }
};

/** Bus or truck. It has one entry in Carrier::vehicles. */
struct RoadVehicle : Carrier {
	RoadLane lane;                ///< Where its front is.
	double at = 0;                ///< Distance of its front along the lane.
	std::vector<RoadLane> behind; ///< Lanes that it came from and still stands on, the nearest first.
	std::vector<RoadLane> path;   ///< Lanes to follow after this one.
	FacilityID target = INVALID_ID; ///< Where the path leads to.
	FacilityID depot = INVALID_ID;  ///< Depot that it stands in, enters or leaves.
	bool entering = false;        ///< It drives into the depot, and not out of it.
	uint32_t door = 0;            ///< 0 on the road, and rules::DEPOT_DOOR_TICKS in the depot.
	bool lost = false;            ///< No road leads to the target.
	bool turn_back = false;       ///< Turn around as soon as there is room for it.
	bool overtaking = false;
	double side = 0;              ///< 0 in its own lane, 1 in the other one.
	uint32_t overtake_ticks = 0;
	uint32_t blocked_ticks = 0;   ///< Time in a jam.
	uint32_t wreck_ticks = 0;     ///< Time since it was hit by a train, or 0.
	FacilityID last_stop = INVALID_ID; ///< Where it stopped last. It does not call there again on its way.

	bool IsTram() const { return this->Spec().tram; }
	bool IsBus() const { return !this->IsTram() && this->vehicles[0].cargo_type == CargoType::Passengers; }
	/** Name for a new one, without its number. */
	const char *Prefix() const { return this->IsTram() ? "Tram " : this->IsBus() ? "Bus " : "Truck "; }
	bool InDepot() const { return this->depot != INVALID_ID && this->door == rules::DEPOT_DOOR_TICKS; }
	bool OnRoad() const { return this->depot == INVALID_ID; }
	const VehicleSpec &Spec() const { return GetVehicleSpec(this->vehicles[0].kind); }
};

/** Place of a bus or truck. The body rests on its two axles. */
struct RoadVehiclePose {
	Vec3 front;
	Vec3 rear;
	bool visible = true; ///< False in a depot.
};

RoadVehiclePose PoseOf(const World &world, const RoadVehicle &vehicle);

/** Places of all its parts, from the front. PoseOf() gives the first one. */
std::vector<RoadVehiclePose> PartsOf(const World &world, const RoadVehicle &vehicle);

/** Where all vehicles are, so that each one only looks at those around it. It follows from the vehicles, and is not saved. */
class RoadTraffic {
public:
	void Clear() { this->lanes.clear(); this->limits.clear(); }
	void Forget(RoadID road) { this->limits.erase(road); }
	void ForgetLimits() { this->limits.clear(); }
	void Enter(TrainID vehicle, RoadLane lane) { this->lanes[lane.Key()].push_back(vehicle); }
	void Leave(TrainID vehicle, RoadLane lane);
	const std::vector<TrainID> &On(RoadLane lane) const;

	/** Speeds along a lane that let a vehicle slow down in time for each bend, one for each STEP metres. */
	const std::vector<double> &Limits(const Road &road, RoadLane lane);
	static constexpr double STEP = 4;

private:
	std::unordered_map<uint32_t, std::vector<TrainID>> lanes;
	std::unordered_map<RoadID, std::array<std::vector<double>, 2>> limits;
};

/** A way over the roads. */
struct RoadPath {
	bool found = false;
	FacilityID target = INVALID_ID;
	bool reversed = false;       ///< Start in the other direction.
	std::vector<RoadLane> lanes; ///< After the first one.
	double cost = 0;             ///< 100 for each 16 metres, with penalties, as in YAPF.
};

/**
 * Find the best way to one of some stops or depots. If there is none, go as close as possible.
 * @param both_ways May it start in both directions?
 * @param tram Only use roads with tram tracks, and only turn around at their ends.
 */
RoadPath FindRoadPath(const World &world, RoadLane lane, double at, const std::vector<FacilityID> &targets, bool both_ways, bool tram = false);

/** Distance along a lane at which the front of a vehicle must stop for a stop or depot. */
double StopOnLane(const World &world, const Facility &facility, RoadLane lane);

/** Why it does what it does, in one sentence. */
std::string DescribeRoadVehicle(const World &world, const RoadVehicle &vehicle);

/** Check a bus stop, truck stop or road depot, and work out its price. */
FacilityPlan PlanRoadFacility(const World &world, const FacilityDraft &draft, CompanyID company);

/** Stop or depot on a stretch of road, or INVALID_ID. */
FacilityID RoadFacilityAt(const World &world, RoadID road, double from, double to);

/** Depot for road vehicles that stands within a distance of a place, or INVALID_ID. */
FacilityID RoadDepotNear(const World &world, Vec2 pos, double space);

} // namespace rf

#endif /* RIVERFOLD_SIM_ROAD_VEHICLE_H */
