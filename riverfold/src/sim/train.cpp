/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file train.cpp Train movement. The force balance is adapted from GroundVehicle::GetAcceleration() in OpenTTD's src/ground_vehicle.cpp. */

#include "train.h"
#include "world.h"

namespace rf {

static constexpr double TICK_SECONDS = 1.0 / TICKS_PER_SECOND;
static constexpr double GRAVITY = 9.81;
static constexpr double PLANNED_BRAKING = 0.5; ///< m/s2 used to approach a slower stretch.
static constexpr double FULL_BRAKING = 0.9;    ///< m/s2 the brakes can reach.

double Carrier::Length() const
{
	double length = 0;
	for (const Vehicle &v : this->vehicles) length += GetVehicleSpec(v.kind).length;
	return length;
}

static const RouteLeg &FindLeg(const Train &train, double distance)
{
	for (const RouteLeg &leg : train.route) {
		if (distance < leg.start + leg.length) return leg;
	}
	return train.route.back();
}

TrackPose RoutePose(const World &world, const Train &train, double distance)
{
	const RouteLeg &leg = FindLeg(train, distance);
	const Alignment &a = world.GetSection(leg.section)->alignment;
	const double into = distance - leg.start;
	if (!leg.reversed) return a.AtDistance(into);

	TrackPose pose = a.AtDistance(leg.length - into);
	pose.heading = WrapAngle(pose.heading + PI);
	pose.grade = -pose.grade;
	pose.curvature = -pose.curvature;
	return pose;
}

bool World::NeedsWires(const Carrier &train) const
{
	if (!this->settings.overhead_wires) return false;
	return std::none_of(train.vehicles.begin(), train.vehicles.end(), [](const Vehicle &v) { return GetVehicleSpec(v.kind).IsEngine() && !GetVehicleSpec(v.kind).IsElectric(); });
}

/** Has a vehicle in a train wires, if it needs them? */
static bool HasWires(const World &world, const Train &train, const VehicleSpec &spec, double place)
{
	return !spec.IsElectric() || !world.Settings().overhead_wires || world.GetSection(FindLeg(train, place).section)->HasWires();
}

bool World::HasPower(const Train &train) const
{
	double at = train.position;
	for (const Vehicle &v : train.vehicles) {
		const VehicleSpec &spec = GetVehicleSpec(v.kind);
		if (spec.IsEngine() && HasWires(*this, train, spec, at - spec.length / 2)) return true;
		at -= spec.length;
	}
	return false;
}

std::vector<VehiclePose> TrainPoses(const World &world, const Train &train)
{
	std::vector<VehiclePose> poses;
	double coupling = train.position;
	for (const Vehicle &vehicle : train.vehicles) {
		const VehicleSpec &spec = GetVehicleSpec(vehicle.kind);
		const double overhang = (spec.length - spec.bogie_spacing) / 2;
		VehiclePose pose{vehicle.kind};
		pose.front_distance = coupling - overhang;
		pose.front = RoutePose(world, train, pose.front_distance);

		/* The body is rigid, so in a bend the bogies are slightly further apart along the rail. */
		pose.rear_distance = pose.front_distance - spec.bogie_spacing;
		for (int i = 0; i < 4; i++) {
			pose.rear = RoutePose(world, train, pose.rear_distance);
			pose.rear_distance -= spec.bogie_spacing - Distance(pose.front.pos, pose.rear.pos);
		}
		pose.rear = RoutePose(world, train, pose.rear_distance);
		coupling = pose.rear_distance - overhang;
		poses.push_back(pose);
	}
	return poses;
}

double Vehicle::CargoMass() const
{
	double mass = 0;
	for (const CargoPacket &p : this->cargo) mass += p.amount * 62.5 * GetCargoSpec(p.cargo).weight;
	return mass;
}

std::string Carrier::CargoText() const
{
	std::string text;
	for (size_t c = 0; c < CARGO_TYPES; c++) {
		uint32_t amount = 0, capacity = 0;
		for (const Vehicle &v : this->vehicles) {
			if (v.cargo_type != static_cast<CargoType>(c)) continue;
			amount += v.Amount();
			capacity += v.Capacity();
		}
		if (capacity > 0) text += (text.empty() ? "" : ", ") + std::to_string(amount) + " of " + rf::CargoText(static_cast<CargoType>(c), capacity);
	}
	return text;
}

uint32_t Carrier::Amount() const
{
	uint32_t tonnes = 0;
	for (const Vehicle &v : this->vehicles) tonnes += v.Amount();
	return tonnes;
}

uint32_t Carrier::Capacity() const
{
	uint32_t tonnes = 0;
	for (const Vehicle &v : this->vehicles) tonnes += v.Capacity();
	return tonnes;
}

bool DriveTrain(const World &world, Train &train, double remaining, bool go)
{
	const double length = train.Length();

	/* Every bend under the train limits its speed, and a bend ahead limits it once it is within braking distance. */
	double top_speed = train.TopSpeed() / 3.6;
	if (!train.to_depot && train.current_order < train.orders.size() && train.orders[train.current_order].top_speed > 0) {
		top_speed = std::min(top_speed, train.orders[train.current_order].top_speed / 3.6);
	}
	double limit = top_speed;
	const double leading = train.Leading();
	const double sight = train.speed * train.speed / (2 * PLANNED_BRAKING) + 10;
	const double far_step = std::max(5.0, sight / 160); // Fast trains look far ahead, and there every metre matters less.
	for (double d = -length; d <= std::min(sight, remaining); d += d < 0 ? 5 : far_step) {
		const double curvature = std::abs(RoutePose(world, train, leading + train.direction * d).curvature);
		const double curve = curvature < 1e-9 ? top_speed : std::min(top_speed, std::sqrt(rules::LATERAL_ACCELERATION / curvature));
		limit = std::min(limit, d <= 0 ? curve : std::sqrt(curve * curve + 2 * PLANNED_BRAKING * d));
	}
	limit = std::min(limit, std::max(0.3, std::sqrt(2 * PLANNED_BRAKING * std::max(0.0, remaining))));
	if (!go) limit = 0;

	double mass = 0, power = 0, tractive_effort = 0, resistance = 6.5 * train.speed * train.speed;
	double at = train.position;
	for (const Vehicle &vehicle : train.vehicles) {
		const VehicleSpec &spec = GetVehicleSpec(vehicle.kind);
		const double weight = spec.mass + (train.test ? 62.5 * vehicle.Capacity() * GetCargoSpec(vehicle.cargo_type).weight : vehicle.CargoMass() * (GetCargoSpec(vehicle.cargo_type).freight ? world.Settings().freight_weight : 1));
		const TrackPose pose = RoutePose(world, train, at - spec.length / 2);
		if (HasWires(world, train, spec, at - spec.length / 2)) {
			power += spec.power;
			tractive_effort += spec.tractive_effort;
		}
		at -= spec.length;
		mass += weight;
		/* Rolling, bend and slope resistance. */
		resistance += weight * GRAVITY * (0.0018 + 0.65 * std::abs(pose.curvature) + pose.grade * train.direction);
	}

	if (train.speed > limit) {
		train.speed = std::max(limit, train.speed - FULL_BRAKING * TICK_SECONDS);
		train.status = go ? TrainStatus::Braking : TrainStatus::Stopped;
	} else if (limit > 0) {
		const double force = std::min(tractive_effort, power / std::max(train.speed, 1.0));
		train.speed = std::clamp(train.speed + (force - resistance) / mass * TICK_SECONDS, 0.0, limit);
		train.status = TrainStatus::Running;
	}

	const double step = std::min(train.speed * TICK_SECONDS, std::max(0.0, remaining));
	train.position += train.direction * step;
	if (!go || remaining - step >= 0.02) return false;
	train.speed = 0;
	return true;
}

std::string DescribeTrain(const World &world, const Train &train)
{
	auto place = [&world](FacilityID id) -> std::string {
		auto it = world.Facilities().find(id);
		return it == world.Facilities().end() ? "a station that is gone" : it->second.name;
	};
	std::string next;
	if (train.current_order < train.orders.size()) {
		const Order &order = train.orders[train.current_order];
		next = order.kind == OrderKind::Station || order.station != INVALID_ID ? place(order.station) : "a depot";
	}
	if (train.clock.unbunching && train.running) return "Waits in the depot for some distance to the train before it.";
	if (train.life.broken_for > 0) return "Broken down. The crew repairs it.";
	if (train.running && !world.HasPower(train)) return "Has no power. Its locomotive needs overhead wires here.";
	switch (train.status) {
		case TrainStatus::Running:
		case TrainStatus::Braking:
			if (train.test) return "Test run along the whole line.";
			if (train.life.to_service) return "On its way to the depot for a service.";
			if (train.to_depot) return "On its way to the depot.";
			return "On its way to " + next + ".";
		case TrainStatus::WaitingAtEnd: return "Waits a moment at the end of the line.";
		case TrainStatus::Loading: return "Loads at " + place(train.at_station) + ".";
		case TrainStatus::Unloading: return "Unloads at " + place(train.at_station) + ".";
		case TrainStatus::WaitingForCargo: return "Waits at " + place(train.at_station) + " for a full load.";
		case TrainStatus::WaitingForRoom: return "Waits, because the mill is full.";
		case TrainStatus::NoOrders: return "Needs orders for at least two stations.";
		case TrainStatus::WaitingForTrack: return train.waiting < 60 * TICKS_PER_SECOND ? "Waits until the track ahead is free." : "Has waited long for another train. A passing loop with signals lets them get past each other.";
		case TrainStatus::InDepot: return train.running ? "Waits in the depot until the track is free." : "Stands in the depot. Press Go to start it.";
		case TrainStatus::Wrecked: return "Crashed into another train.";
		case TrainStatus::NoRoute: return "Finds no track to " + next + ".";
		default: return "Stands still. Press Go to start it.";
	}
}

} // namespace rf
