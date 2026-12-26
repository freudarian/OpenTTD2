/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file train.h Trains that follow the exact track geometry. */

#ifndef RIVERFOLD_SIM_TRAIN_H
#define RIVERFOLD_SIM_TRAIN_H

#include "economy.h"
#include "orders.h"
#include "vehicle_models.h"

#include <span>

namespace rf {

/** Track section in the route of a train. */
struct RouteLeg {
	SectionID section = INVALID_ID;
	bool reversed = false; ///< Is the section run from its end to its start?
	double start = 0;      ///< Distance along the route where the section starts.
	double length = 0;
};

/** Place of a vehicle. The body is rigid and rests on its two bogies. */
struct VehiclePose {
	VehicleKind kind;
	TrackPose front; ///< Front bogie.
	TrackPose rear;  ///< Rear bogie.
	double front_distance = 0; ///< Distance of the front bogie along the route.
	double rear_distance = 0;
};

enum class TrainStatus : uint8_t {
	Running,
	Braking,
	WaitingAtEnd,
	Stopped,
	Loading,
	Unloading,
	WaitingForCargo, ///< The order says to wait for a full load.
	WaitingForRoom,  ///< The mill has no room.
	NoOrders,        ///< It needs at least two stations.
	NoRoute,         ///< The track does not lead to the next station.
	WaitingForTrack, ///< Another train is in the way, or a signal is red.
	InDepot,
	InQueue,         ///< Behind other vehicles on a road, or at a junction.
	AtCrossing,      ///< A road vehicle lets a train pass.
	Wrecked,         ///< A road vehicle that a train has hit, or a train after a collision.
	End,
};

struct Vehicle {
	VehicleKind kind = VehicleKind::Locomotive;
	CargoType cargo_type = CargoType::Grain; ///< It can carry only this, until it is refitted in a depot.
	std::vector<CargoPacket> cargo;
	VehicleLife life;

	Vehicle() = default;
	explicit Vehicle(VehicleKind kind) : kind(kind), cargo_type(GetVehicleSpec(kind).cargo) {}

	uint32_t Amount() const { return CountCargo(this->cargo); }
	uint32_t Capacity() const { return CapacityFor(this->kind, this->cargo_type); }
	uint32_t Room() const { return this->Capacity() - this->Amount(); }
	double CargoMass() const; ///< kg
};

/** What trains, buses and trucks have in common: vehicles with cargo, orders and a balance. */
struct Carrier {
	CompanyID owner = FIRST_COMPANY;
	bool test = false; ///< The free test train. It shuttles between the ends of the track.
	std::string name;
	std::vector<Vehicle> vehicles;
	double speed = 0;     ///< m/s, never negative.
	bool running = true;
	TrainStatus status = TrainStatus::Stopped;

	std::vector<Order> orders;
	uint32_t current_order = 0;
	FacilityID at_station = INVALID_ID; ///< Station where it is loading or unloading.
	bool to_depot = false;
	uint32_t stop_ticks = 0;  ///< Time at the station.
	uint32_t age_ticks = 0;   ///< Counts to the next ageing of the cargo.
	std::vector<CargoPacket> unloaded; ///< Delivered during this stop, and not paid yet.

	Money value = 0; ///< What it can be sold for.
	Money income = 0;
	Money costs = 0;
	uint64_t built = 0;       ///< Step in which it was bought.
	uint32_t trips = 0;       ///< Paid deliveries.
	uint32_t waited = 0;      ///< Steps spent waiting for cargo or room.
	TrainLife life;
	TrainClock clock;
	uint32_t sharing = 0;     ///< Trains with the same number, unless it is 0, always have the same orders.
	uint32_t group = 0;       ///< In World::Groups(), or 0.

	uint32_t Amount() const;
	uint32_t Capacity() const;
	std::string CargoText() const; ///< What it carries, and how much fits.
	double Length() const;
	double TopSpeed() const; ///< km/h, of the slowest vehicle.
	bool HasGoals() const;   ///< Are there two places to go to?
	bool HasDepotOrder() const;
	void UpdateValue();
};

struct Train : Carrier {
	std::vector<RouteLeg> route;
	double position = 0;  ///< Place on the route of the end with the locomotive. Places can be negative.
	int8_t direction = 1; ///< 1 when the locomotive leads, -1 when it pushes back.
	double limit = 0;     ///< Place on the route up to where the leading end may go. The track up to there is kept free for it.
	FacilityID arriving = INVALID_ID; ///< Station or depot at the limit, if it is the goal.
	FacilityID depot = INVALID_ID;    ///< Depot in which it stands, out of the way of others.
	bool may_turn = false;    ///< It stands where trains can turn around.
	bool lost = false;        ///< It found no way at the last attempt.
	bool pass_red = false;    ///< It may pass the next red signal, because a player says so.
	bool unprotected = false; ///< It has passed one, so there can be another train on its track. Only then can trains collide.
	uint32_t wreck_ticks = 0; ///< Time since it crashed, or 0.
	uint32_t retry = 0;       ///< Steps until it looks for a free way again.
	uint32_t waiting = 0;     ///< Steps spent waiting for other trains.
	uint32_t wait_ticks = 0;

	double RouteStart() const { return this->route.empty() ? 0 : this->route.front().start; }
	double RouteEnd() const { return this->route.empty() ? 0 : this->route.back().start + this->route.back().length; }
	double Leading() const;  ///< Place of the end that goes first.
	double Trailing() const;
};

constexpr int TICKS_PER_SECOND = 20;

namespace rules {
	constexpr uint32_t TRAIN_WRECK_TICKS = 2400; ///< Steps before a crashed train is taken away: 4440 ticks of OpenTTD.
	constexpr uint32_t WRECK_PART_TICKS = 17;    ///< Steps for each vehicle, from the last one to the first.
	constexpr double CRASH_DISTANCE = 2;         ///< Between the middles of two trains.
}

/** Pose at a distance along a route. */
TrackPose RoutePose(const World &world, const Train &train, double distance);

/** Places of all vehicles, locomotive first. */
std::vector<VehiclePose> TrainPoses(const World &world, const Train &train);

/** Stretch of a section. */
struct TrackHold {
	SectionID section = INVALID_ID;
	double from = 0;
	double to = 0;
};

/** Let a train stop as soon as it can, and give back the track beyond that. */
void StopAhead(Train &train);

/** Track under the route between two places. */
std::vector<TrackHold> HoldsBetween(const Train &train, double a, double b);

/** Track that is kept free for a train: under it, and ahead up to its limit. */
std::vector<TrackHold> HeldTrack(const Train &train);

/** Forget the parts of the route that the train does not hold. */
void TrimRoute(Train &train, double margin);

/**
 * Move a train for one step.
 * @param remaining Distance in the direction of travel to the place where it must stand still.
 * @param go Is it allowed to move? If not, it brakes.
 * @return True when it arrived.
 */
bool DriveTrain(const World &world, Train &train, double remaining, bool go);

/** Why the train does what it does, in one sentence. */
std::string DescribeTrain(const World &world, const Train &train);

} // namespace rf

#endif /* RIVERFOLD_SIM_TRAIN_H */
