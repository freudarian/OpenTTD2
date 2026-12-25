/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file train.h Trains that follow the exact track geometry. */

#ifndef RIVERFOLD_SIM_TRAIN_H
#define RIVERFOLD_SIM_TRAIN_H

#include "planner.h"

#include <span>

namespace rf {

enum class VehicleKind : uint8_t { Locomotive, GrainWagon };

/** Fixed properties of a vehicle. */
struct VehicleSpec {
	const char *name;
	double length;        ///< Over the couplings, in metres.
	double bogie_spacing; ///< Between the pivots of the bogies.
	double mass;          ///< kg, as the test train runs.
	double power;         ///< W
	double tractive_effort; ///< N
};

const VehicleSpec &GetVehicleSpec(VehicleKind kind);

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

enum class TrainStatus : uint8_t { Running, Braking, WaitingAtEnd, Stopped };

/** The test train. It shuttles between the ends of the track. */
struct Train {
	std::vector<VehicleKind> vehicles;
	std::vector<RouteLeg> route;
	double position = 0;  ///< Distance along the route of the end with the locomotive.
	double speed = 0;     ///< m/s, never negative.
	int8_t direction = 1; ///< 1 when the locomotive leads, -1 when it pushes back.
	uint32_t wait_ticks = 0;
	bool running = true;
	TrainStatus status = TrainStatus::Stopped;

	double Length() const;
	double RouteLength() const { return this->route.empty() ? 0 : this->route.back().start + this->route.back().length; }
};

constexpr int TICKS_PER_SECOND = 20;

/** Pose at a distance along a route. */
TrackPose RoutePose(const World &world, const Train &train, double distance);

/** Places of all vehicles, locomotive first. */
std::vector<VehiclePose> TrainPoses(const World &world, const Train &train);

/** Sections with any part of the train on them. */
std::vector<SectionID> OccupiedSections(const Train &train);

/** Track that a train on the given section can reach without leaving the line. */
std::vector<RouteLeg> TraceRoute(const World &world, SectionID section, bool reversed);

void TickTrain(const World &world, Train &train);

} // namespace rf

#endif /* RIVERFOLD_SIM_TRAIN_H */
