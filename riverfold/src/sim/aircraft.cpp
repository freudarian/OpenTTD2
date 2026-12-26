/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file aircraft.cpp Aeroplanes and helicopters. Adapted from OpenTTD's src/aircraft_cmd.cpp. */

#include "aircraft.h"
#include "world.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace rf {

using G = AirportGoal;

static constexpr double KMH = 1 / 3.6;
static constexpr double TAXI_SPEED = 100 * KMH;     ///< Twice that of OpenTTD, because airports are twice as large. This is the real speed on the ground.
static constexpr double APPROACH_SPEED = 230 * KMH; ///< The other limits also hold for the way that it really goes, and not for the speed that players see.
static constexpr double HOLDING_SPEED = 425 * KMH;
static constexpr double BROKEN_SPEED = 320 * KMH;   ///< But this one is for the speed that players see.
static constexpr double SLOWEST_TAXI = 5;           ///< m/s before a turn.
static constexpr double GROUND_TURN = 0.1;          ///< Radians in each step.
static constexpr double FLIGHT_LEVEL = 120;         ///< Metres above the ground.
static constexpr double HOLDING_LEVEL = 60;
static constexpr double HELICOPTER_LEVEL = 15;      ///< Higher than aeroplanes.
static constexpr double HELICOPTER_CLIMB = 14;      ///< m/s, straight up or down.
static constexpr double LOW = 30;                   ///< Metres above the ground, below which it climbs as fast as it can.

/* ---- What it does, in words. ---- */

std::string DescribeAircraft(const World &world, const Aircraft &a)
{
	auto place = [&world](FacilityID id) -> std::string {
		auto it = world.Facilities().find(id);
		return it == world.Facilities().end() ? "an airport that is gone" : it->second.name;
	};
	const std::string next = a.current_order < a.orders.size() ? place(a.orders[a.current_order].station) : "";
	switch (a.status) {
		case TrainStatus::Loading: return "Loads at " + place(a.at_station) + ".";
		case TrainStatus::Unloading: return "Unloads at " + place(a.at_station) + ".";
		case TrainStatus::WaitingForCargo: return "Waits at " + place(a.at_station) + " for a full load.";
		case TrainStatus::WaitingForRoom: return "Waits, because the stores are full.";
		case TrainStatus::NoOrders: return "Needs orders for at least two airports.";
		case TrainStatus::InQueue: return "Waits until its way at " + place(a.airport) + " is free.";
		case TrainStatus::InDepot: return "Stands in the hangar. Press Go to start it.";
		case TrainStatus::Wrecked: return "Has crashed.";
		case TrainStatus::Taxiing: return "Taxies at " + place(a.airport) + ".";
		case TrainStatus::TakingOff: return "Takes off from " + place(a.airport) + ".";
		case TrainStatus::Flying: return a.to_depot ? "Flies to the hangar at " + place(a.airport) + "." : "Flies to " + place(a.airport) + ".";
		case TrainStatus::Circling: return "Circles around " + place(a.airport) + " until it can land.";
		case TrainStatus::Landing: return "Lands at " + place(a.airport) + ".";
		case TrainStatus::TooFar: return next + " is too far away for this model.";
		default: return "Stands still. Press Go to start it.";
	}
}

/* ---- Airports. ---- */

Facility *World::AirportOf(const Aircraft &a)
{
	auto it = this->facilities.find(a.airport);
	return it == this->facilities.end() || !it->second.IsAirport() ? nullptr : &it->second;
}

/** Can it use this airport? */
bool World::CanLandAt(const Aircraft &a, const Facility &airport) const
{
	return airport.IsAirport() && airport.owner == a.owner && (a.IsHelicopter() || airport.AsAirport().planes);
}

/** The best hangar: where it is or where it flies to, and otherwise the nearest one. */
FacilityID World::HangarFor(const Aircraft &a) const
{
	FacilityID best = INVALID_ID;
	double nearest = 1e300;
	for (const auto &[id, f] : this->facilities) {
		if (!f.HasHangar() || !this->CanLandAt(a, f)) continue;
		if (id == a.airport) return id;
		const double distance = Distance(f.pos, a.pos.Flat());
		if (distance >= nearest) continue;
		best = id;
		nearest = distance;
	}
	return best;
}

/** First step of a place. It says to which block the place belongs. */
static const AirportStep &FirstStep(const AirportSpec &spec, uint8_t place) { return spec.StepsAt(place).front(); }

/** Fly to an airport, from the side where the aircraft is now. */
void World::HeadFor(Aircraft &a, FacilityID id)
{
	const Facility &airport = this->facilities.at(id);
	const AirportSpec &spec = airport.AsAirport();
	const Vec2 rel = a.pos.Flat() - airport.pos, along = FromHeading(airport.heading);
	const double x = Dot(rel, along), z = Dot(rel, LeftOf(along));
	a.airport = id;
	a.goal = G::Flying;
	a.status = TrainStatus::Flying;
	a.at_rest = false;
	a.place = a.previous = spec.entries[std::abs(z) < std::abs(x) ? (x < 0 ? 0 : 2) : (z < 0 ? 3 : 1)];
}

/** Is the way of a step still used by someone? Like AirportHasBlock() in OpenTTD. */
bool World::IsBlocked(Aircraft &a, const AirportStep &step)
{
	const Facility &airport = this->facilities.at(a.airport);
	const AirportSpec &spec = airport.AsAirport();
	const AirportStep &here = FirstStep(spec, a.place);
	uint64_t blocks = FirstStep(spec, step.next).blocks;
	if (here.blocks == blocks) return false;
	if (&step != &here && step.blocks != block::Nothing) blocks |= step.blocks;
	return (airport.blocks & blocks) != 0;
}

/** Take the way of a step, if it is free. Like AirportSetBlocks() in OpenTTD. */
bool World::TakeBlocks(Aircraft &a, const AirportStep &step)
{
	Facility &airport = this->facilities.at(a.airport);
	const AirportSpec &spec = airport.AsAirport();
	const auto steps = spec.StepsAt(a.place);
	const uint64_t next = FirstStep(spec, step.next).blocks;
	if ((steps[0].blocks & next) == next) return true;
	uint64_t blocks = next;
	/* Other steps for the same goal can ask for more. */
	for (size_t i = std::max<size_t>(1, static_cast<size_t>(&step - steps.data())); i < steps.size(); i++) {
		if (steps[i].goal != step.goal || steps[i].blocks == 0) continue;
		blocks |= steps[i].blocks;
		break;
	}
	/* The aircraft has taken this already. */
	if (step.blocks == next) blocks ^= next;
	if ((airport.blocks & blocks) != 0) return false;
	if (next != block::Nothing) airport.blocks |= blocks;
	return true;
}

/** Stands of an airport in the order of their groups, and then the helipads. */
static constexpr std::pair<G, uint64_t> STANDS[] = {
	{G::Stand1, block::Term1}, {G::Stand2, block::Term2}, {G::Stand3, block::Term3}, {G::Stand4, block::Term4}, {G::Stand5, block::Term5}, {G::Stand6, block::Term6}, {G::Stand7, block::Term7}, {G::Stand8, block::Term8},
	{G::Helipad1, block::Helipad1}, {G::Helipad2, block::Helipad2}, {G::Helipad3, block::Helipad3},
};
static constexpr size_t FIRST_HELIPAD = 8;

/** Take the first free stand of some. */
bool World::TakeStand(Aircraft &a, size_t first, size_t last)
{
	Facility &airport = this->facilities.at(a.airport);
	for (size_t i = first; i < last; i++) {
		if ((airport.blocks & STANDS[i].second) != 0) continue;
		airport.blocks |= STANDS[i].second;
		a.goal = STANDS[i].first;
		return true;
	}
	return false;
}

/** Find a stand or helipad, like AirportFindFreeTerminal() and AirportFindFreeHelipad() in OpenTTD. */
bool World::FindStand(Aircraft &a)
{
	const Facility &airport = this->facilities.at(a.airport);
	const AirportSpec &spec = airport.AsAirport();
	if (a.IsHelicopter() && spec.helipads > 0) return this->TakeStand(a, FIRST_HELIPAD, FIRST_HELIPAD + spec.helipads);
	if (spec.stands[1] > 0) {
		const auto steps = spec.StepsAt(a.place);
		for (size_t i = 1; i < steps.size(); i++) {
			if (steps[i].goal != G::StandGroup) return false;
			if ((airport.blocks & steps[i].blocks) != 0) continue;
			const size_t first = steps[i].next == 0 ? 0 : spec.stands[0];
			if (this->TakeStand(a, first, first + spec.stands[steps[i].next])) return true;
		}
	}
	return this->TakeStand(a, 0, size_t{spec.stands[0]} + spec.stands[1]);
}

/* ---- Moving. ---- */

/** Turn towards a direction, by at most some angle. @return What is left. */
static double Turn(Aircraft &a, double heading, double most)
{
	const double off = WrapAngle(heading - a.heading);
	a.heading = WrapAngle(a.heading + std::clamp(off, -most, most));
	return std::max(0.0, std::abs(off) - most);
}

/** Go up or down to a height, when the aircraft moves some metres. */
static void Climb(Aircraft &a, double height, double ground, double move, double steepest)
{
	const double up = a.pos.y < ground + LOW ? std::max(0.8 * move, 0.5) : steepest * move;
	a.pos.y += std::clamp(height - a.pos.y, -0.25 * move, up);
}

/**
 * Move to its place at the airport, like AircraftController() in OpenTTD.
 * @return True when it is there.
 */
bool World::MoveAircraft(Aircraft &a)
{
	const Facility &airport = this->facilities.at(a.airport);
	const AirportSpec &spec = airport.AsAirport();
	const AirportPlace &place = spec.places[a.place];
	const VehicleSpec &model = a.Spec();
	const Vec3 target = PlaceAt(airport, a.place);
	const Vec2 rel = target.Flat() - a.pos.Flat();
	const double dist = Length(rel), slower = this->settings.plane_speed;
	const auto is = [&place](uint16_t flag) { return (place.flags & flag) != 0; };
	if (a.at_rest) return true;
	const bool in_air = is(airport_move::TAKE_OFF | airport_move::FLY | airport_move::LAND | airport_move::HOLD);

	if (is(airport_move::RISE)) {
		a.speed = 0;
		if (a.rotor < rules::ROTOR_TICKS) {
			a.rotor++;
			return false;
		}
		const double top = std::max(target.y, this->terrain.HeightAt(a.pos.Flat())) + HOLDING_LEVEL + HELICOPTER_LEVEL;
		a.pos.y = std::min(top, a.pos.y + HELICOPTER_CLIMB / TICKS_PER_SECOND);
		return a.pos.y >= top;
	}
	if (is(airport_move::LOWER)) {
		a.speed = 0;
		const double step = HELICOPTER_CLIMB / TICKS_PER_SECOND;
		if (dist > 0) {
			const Vec2 p = dist <= step ? target.Flat() : a.pos.Flat() + rel * (step / dist);
			a.pos.x = p.x;
			a.pos.z = p.z;
		}
		if (a.pos.y != target.y) {
			a.pos.y = std::max(target.y, a.pos.y - step);
			return false;
		}
		if (a.rotor > rules::ROTOR_TICKS / 2) a.rotor--;
		return a.rotor <= rules::ROTOR_TICKS / 2;
	}
	if (a.IsHelicopter() && in_air) a.rotor = rules::ROTOR_TICKS;

	/* Speed. Aircraft really go slower than players see, by the setting. */
	const double top = std::min(model.top_speed * KMH, a.life.broken_for > 0 ? BROKEN_SPEED : 1e9);
	double limit = top;
	bool soft = true;
	if (is(airport_move::BRAKE)) limit = std::min(limit, TAXI_SPEED * slower);
	else if (is(airport_move::LAND)) limit = std::min(limit, APPROACH_SPEED * slower);
	else if (is(airport_move::HOLD)) limit = std::min(limit, HOLDING_SPEED * slower);
	else if (!is(airport_move::FAST)) {
		/* Slow down for the turn, too. */
		limit = std::min({limit, TAXI_SPEED * slower, std::max(SLOWEST_TAXI, std::sqrt(2 * 8 * dist)) * slower});
		soft = false;
	}
	if (!a.to_depot && a.current_order < a.orders.size() && a.orders[a.current_order].top_speed > 0 && in_air) limit = std::min(limit, a.orders[a.current_order].top_speed * KMH);
	const double gain = model.acceleration * KMH;
	if (a.speed <= limit) {
		a.speed = std::min(limit, a.speed + gain);
	} else {
		const double shown = a.speed / KMH;
		a.speed = std::max(limit, a.speed - std::max(1.0, shown * shown / 16384 / slower) * KMH * (soft ? 1.1 : 3.3));
	}
	const double move = a.speed / slower / TICKS_PER_SECOND;

	if (!in_air) {
		if (a.pos.y > target.y) a.pos.y = std::max(target.y, a.pos.y - 0.3); // It just touched down.
		if (a.pos.y < target.y) a.pos.y = target.y;
		const bool exact = is(airport_move::EXACT);
		if (dist <= std::max(exact ? 0.05 : 1.5, move)) {
			if (!exact) return true;
			a.pos.x = target.x;
			a.pos.z = target.z;
			a.speed = std::min(a.speed, SLOWEST_TAXI);
			if (Turn(a, airport.heading + place.turn * PI / 4, GROUND_TURN) > 1e-9) return false;
			a.speed = 0;
			return true;
		}
		/* It hardly moves while it turns. */
		const double left = Turn(a, Atan2(rel.z, rel.x), GROUND_TURN);
		const double step = move * std::max(0.0, 1 - left / 0.6);
		a.pos.x += rel.x / dist * step;
		a.pos.z += rel.z / dist * step;
		return false;
	}

	const double below = this->terrain.HeightAt(a.pos.Flat());
	if (is(airport_move::LAND)) {
		/* Along the runway, and to its middle on the way. */
		const Vec2 end = PlaceAt(airport, FirstStep(spec, a.place).next).Flat() - target.Flat(), axis = end * (1 / std::max(1e-6, Length(end)));
		const double ahead = Dot(rel, axis), side = Cross(axis, rel);
		if (ahead <= move) {
			a.pos = {target.x, target.y, target.z};
			a.heading = Atan2(axis.z, axis.x);
			return true;
		}
		const double sideways = std::clamp(side, -0.5 * move, 0.5 * move);
		const Vec2 way = axis * move + LeftOf(axis) * sideways;
		Turn(a, Atan2(way.z, way.x), 0.08);
		a.pos.x += way.x;
		a.pos.z += way.z;
		a.pos.y += (target.y - a.pos.y) * move / ahead;
		return false;
	}

	/* The level depends on the direction and the speed, so that few aircraft seem to touch each other. */
	const Vec2 ahead = a.pos.Flat() + FromHeading(a.heading) * 120;
	const double ground = std::max({below, this->terrain.Contains(ahead) ? this->terrain.HeightAt(ahead) : below, WATER_LEVEL});
	double level = ground + FLIGHT_LEVEL + std::clamp(20 * std::floor(a.speed / KMH / 200) - 90, -50.0, 0.0) + (Cos(a.heading) > 0 ? 10 : 0);
	if (is(airport_move::HOLD) || a.goal == G::Landing || a.goal == G::HeliLanding) level = std::max(target.y, ground) + HOLDING_LEVEL;
	if (a.IsHelicopter()) level += HELICOPTER_LEVEL;

	if (is(airport_move::TAKE_OFF)) {
		Climb(a, level, below, move, 0.6);
		if (dist <= std::max(4.0, move)) return true;
		Turn(a, Atan2(rel.z, rel.x), 0.05);
		a.pos.x += rel.x / dist * move;
		a.pos.z += rel.z / dist * move;
		return false;
	}
	Climb(a, level, below, move, 0.35);
	if (a.IsHelicopter()) {
		if (dist <= std::max(2.0, move)) return true;
		const double left = Turn(a, Atan2(rel.z, rel.x), 0.08), step = move * std::max(0.1, 1 - left / 1.2);
		a.pos.x += rel.x / dist * step;
		a.pos.z += rel.z / dist * step;
		return false;
	}
	/* Aeroplanes fly in circles that are never larger than what counts as there. */
	const double radius = std::clamp(move * TICKS_PER_SECOND * 0.8, 30.0, 90.0);
	if (dist <= std::max(radius * 1.1, move)) return true;
	Turn(a, Atan2(rel.z, rel.x), move / radius);
	const Vec2 way = FromHeading(a.heading) * move;
	a.pos.x += way.x;
	a.pos.z += way.z;
	return false;
}

/* ---- Decisions. ---- */

/** Where its orders lead to. Skips orders for airports that are gone. */
World::FlightGoal World::WhereTo(TrainID, Aircraft &a)
{
	if (a.to_depot) {
		const FacilityID hangar = this->HangarFor(a);
		if (hangar != INVALID_ID) return {hangar, true};
		a.to_depot = a.life.to_service = false;
	}
	if (!a.HasGoals() || !this->ProcessOrders(a)) return {};
	const Order &order = a.orders[a.current_order];
	if (order.kind == OrderKind::Depot && order.station == INVALID_ID) {
		const FacilityID hangar = this->HangarFor(a);
		if (hangar != INVALID_ID) return {hangar, true};
	} else {
		const std::vector<FacilityID> airports = this->PlatformsFor(order.station, a);
		if (!airports.empty() && (order.kind != OrderKind::Depot || this->facilities.at(airports[0]).HasHangar())) return {airports[0], order.kind == OrderKind::Depot};
	}
	this->UpdateTimetable(a, true);
	a.current_order = (a.current_order + 1) % static_cast<uint32_t>(a.orders.size());
	return {};
}

/** After a landing, visit the hangar if a service is due. Helicopters from airports without one look for another airport. */
void World::PlanAircraftService(Aircraft &a)
{
	if (a.to_depot || a.HasDepotOrder() || !this->NeedsService(a)) return;
	const Facility *airport = this->AirportOf(a);
	if (airport == nullptr || (!airport->HasHangar() && (a.goal != G::HeliTakeOff || this->HangarFor(a) == INVALID_ID))) return;
	a.to_depot = a.life.to_service = true;
}

/** Everything that happens in a hangar. */
void World::EnterHangar(TrainID id, Aircraft &a, FlightGoal goal)
{
	a.at_rest = true;
	a.speed = 0;
	a.rotor = 0;
	a.status = TrainStatus::InDepot;
	const bool sent = std::exchange(a.to_depot, false);
	if (!sent && goal.hangar && goal.airport == a.airport) {
		this->FollowDepotOrder(id, a);
		return;
	}
	this->RenewAircraft(id, a);
	this->ServiceTrain(a);
	if (!std::exchange(a.life.to_service, false) && sent) {
		a.running = false;
		this->AddTrainNews(NewsType::TrainInDepot, id, a);
	}
}

/** The aircraft is at the place that it wanted to go to. What now? Like the event handlers in OpenTTD. */
void World::DecideAtPlace(TrainID id, Aircraft &a, FlightGoal goal)
{
	Facility &airport = this->facilities.at(a.airport);
	const AirportSpec &spec = airport.AsAirport();
	const auto steps = spec.StepsAt(a.place);
	const bool stays = goal.airport == a.airport;
	switch (a.goal) {
		case G::Hangar:
			if (!a.at_rest) return this->EnterHangar(id, a, goal);
			if (goal.airport == INVALID_ID) {
				a.status = TrainStatus::NoOrders;
				return;
			}
			if (stays && goal.hangar) return this->EnterHangar(id, a, goal);
			a.status = TrainStatus::InQueue;
			if (this->IsBlocked(a, steps[0])) return;
			if (stays) {
				if (!this->FindStand(a)) return;
			} else {
				a.goal = a.IsHelicopter() ? G::HeliTakeOff : G::TakeOff;
			}
			a.at_rest = false;
			return this->NextStep(id, a, goal);

		case G::TakeOff: a.goal = G::StartTakeOff; return;
		case G::StartTakeOff: a.goal = G::EndTakeOff; return;
		case G::EndTakeOff:
		case G::HeliTakeOff:
			if (a.goal == G::HeliTakeOff && !airport.HasHangar()) {
				this->PlanAircraftService(a);
				if (a.to_depot) goal = this->WhereTo(id, a);
			}
			return this->HeadFor(a, goal.airport == INVALID_ID ? a.airport : goal.airport);

		case G::Flying: {
			const G landing = a.IsHelicopter() ? G::HeliLanding : G::Landing;
			if (this->CanLandAt(a, airport) && (airport.blocks & block::Closed) == 0) {
				/* There can be more than one runway. */
				for (const AirportStep &step : steps) {
					if (step.goal != landing || this->IsBlocked(a, step)) continue;
					a.goal = landing;
					a.place = step.next;
					airport.blocks |= FirstStep(spec, a.place).blocks;
					return;
				}
			}
			a.place = steps[0].next;
			a.status = TrainStatus::Circling;
			return;
		}
		case G::Landing:
			a.goal = G::EndLanding;
			if (this->MayCrash(a)) return this->CrashAircraft(id, a);
			this->PlanAircraftService(a);
			return;

		case G::HeliLanding: a.goal = G::HeliEndLanding; return;

		case G::EndLanding:
		case G::HeliEndLanding:
			if (this->IsBlocked(a, steps[0])) {
				a.speed = 0;
				a.status = TrainStatus::InQueue;
				return;
			}
			if (a.goal == G::HeliEndLanding) this->PlanAircraftService(a);
			/* Without a free stand, it gets out of the way. An aircraft without orders goes to the hangar as well. */
			if (!a.to_depot && !goal.hangar && (goal.airport != INVALID_ID || !airport.HasHangar()) && this->FindStand(a)) return;
			a.goal = airport.HasHangar() ? G::Hangar : G::HeliTakeOff;
			return;

		default: break;
	}

	/* A stand or helipad. */
	if (!a.at_rest) {
		a.at_rest = true;
		a.speed = 0;
		a.rotor = 0;
		a.status = TrainStatus::Stopped;
		if (stays && !goal.hangar) this->Arrive(a, a.airport);
		if (this->settings.helipad_service && a.IsHelicopter() && spec.helipads > 0) this->ServiceTrain(a);
		return;
	}
	if (goal.airport == INVALID_ID) {
		a.status = TrainStatus::NoOrders;
		return;
	}
	a.status = TrainStatus::InQueue;
	if (this->IsBlocked(a, steps[0])) return;
	a.goal = stays && goal.hangar ? G::Hangar : a.IsHelicopter() ? G::HeliTakeOff : G::TakeOff;
	a.at_rest = false;
	this->NextStep(id, a, goal);
}

/** Go on from a place, like AirportMove() in OpenTTD. */
void World::NextStep(TrainID id, Aircraft &a, FlightGoal goal)
{
	const auto steps = this->facilities.at(a.airport).AsAirport().StepsAt(a.place);
	if (steps[0].goal == a.goal) {
		const uint8_t before = a.place;
		this->DecideAtPlace(id, a, goal);
		if (a.goal != G::Flying) a.previous = before;
		return;
	}
	a.previous = a.place;
	for (const AirportStep &step : steps) {
		if (steps.size() > 1 && step.goal != a.goal && step.goal != G::Any) continue;
		if (this->TakeBlocks(a, step)) {
			a.place = step.next;
		} else {
			a.speed = 0;
			a.status = TrainStatus::InQueue;
		}
		return;
	}
}

/* ---- Crashes. ---- */

/** Does it miss the runway? One decision for each landing, with the chance of all those that OpenTTD makes while the aircraft brakes. */
bool World::MayCrash(const Aircraft &a)
{
	const Facility &airport = this->facilities.at(a.airport);
	const bool dangerous = a.Spec().fast && airport.AsAirport().short_runway;
	if (!dangerous && this->settings.plane_crashes == 0) return false;
	const double chance = dangerous ? 3276 : (0x4000u << this->settings.plane_crashes) / 1500;
	/* OpenTTD asks as long as the aircraft is faster than it may taxi, in km/h. */
	const double slower = this->settings.plane_speed, taxi = 50 * slower, speed = a.speed / KMH;
	if (speed <= taxi) return false;
	const double braking = 16384 * slower * (1 / taxi - 1 / speed);
	const AirportSpec &spec = airport.AsAirport();
	const Vec2 from = spec.Local(spec.places[a.place]), to = spec.Local(spec.places[FirstStep(spec, a.place).next]);
	const double rolling = Distance(from, to) / AirportSpec::UNIT / (0.0039 * (speed + taxi) / 2 / slower);
	const uint32_t dice = this->RandomBelow(1u << 22);
	return dice < chance * std::min(braking, rolling);
}

void World::CrashAircraft(TrainID id, Aircraft &a)
{
	const Facility *airport = this->AirportOf(a);
	const bool lost = airport == nullptr || a.goal == G::Flying;
	const uint32_t people = 2 + a.vehicles[0].Amount(); // With the pilots.
	for (Vehicle &v : a.vehicles) {
		this->WasteCargo(v);
		v.cargo.clear();
	}
	a.crash_ticks = 1;
	a.speed = 0;
	a.status = TrainStatus::Wrecked;
	a.at_rest = false;
	NewsItem item{this->tick, lost ? NewsType::AircraftLost : NewsType::AircraftCrash, a.owner, a.name};
	item.value = static_cast<int32_t>(people);
	item.link = {NewsLinkKind::Place, id, a.pos.Flat()};
	if (!lost) {
		item.place2 = airport->name;
		/* Nobody wants to wait there any more. */
		Facility &station = this->facilities.at(airport->main == INVALID_ID ? a.airport : airport->main);
		for (StationCargo &c : station.cargo) {
			for (const CargoPacket &p : c.packets) this->wasted[p.cargo] += p.amount;
			c.packets.clear();
			c.rating = std::min<uint8_t>(c.rating, 1);
		}
	}
	this->AddNews(std::move(item));
	this->ChangeStationRatings(a.pos.Flat(), a.owner, -160, 30);
}

/** @return False when nothing is left of it. */
bool World::TickWreck(Aircraft &a)
{
	const double ground = std::max(this->terrain.HeightAt(a.pos.Flat()), WATER_LEVEL);
	const Facility *airport = this->AirportOf(a);
	if (airport == nullptr || a.goal == G::Flying) a.pos.y = std::max(ground, a.pos.y - 1.5);
	return ++a.crash_ticks <= rules::AIRCRAFT_WRECK_TICKS;
}

/** Take an aircraft out of the game. */
void World::RemoveAircraft(TrainID id)
{
	Aircraft &a = this->aircraft.at(id);
	this->PayDelivery(a);
	for (const Vehicle &v : a.vehicles) this->WasteCargo(v);
	if (Facility *airport = this->AirportOf(a); airport != nullptr && a.goal != G::Flying) {
		const AirportSpec &spec = airport->AsAirport();
		uint64_t blocks = FirstStep(spec, a.place).blocks | FirstStep(spec, a.previous).blocks;
		for (const auto &[goal, stand] : STANDS) {
			if (goal == a.goal) blocks |= stand;
		}
		const bool alone = std::none_of(this->aircraft.begin(), this->aircraft.end(), [&](const auto &other) { return other.first != id && other.second.airport == a.airport && other.second.goal != G::Flying && !other.second.InHangar(); });
		airport->blocks &= alone ? block::Airship | block::Closed : ~(blocks & ~(block::Airship | block::Closed));
		if ((airport->blocks & block::Airship) != 0) airport->blocks |= block::RunwayIn;
	}
	this->train_results.erase(id);
	this->DeleteNewsAbout(NewsLinkKind::Aircraft, id);
	this->aircraft.erase(id);
}

/* ---- Each step. ---- */

void World::TickAircraft(TrainID id, Aircraft &a)
{
	this->TickCarrier(a);
	this->IsBroken(a);
	if (a.InHangar() && a.running && this->TickUnbunching(a)) return;
	if (a.at_station != INVALID_ID && this->StaysAtStation(a)) return;
	if (!a.running && !a.IsInFlight()) {
		a.speed = 0;
		a.status = a.InHangar() ? TrainStatus::InDepot : TrainStatus::Stopped;
		return;
	}
	const FlightGoal goal = this->WhereTo(id, a);

	/* Airports can disappear, and orders can change in the air. */
	const Facility *airport = this->AirportOf(a);
	if (a.goal == G::Flying) {
		if (goal.airport != INVALID_ID && goal.airport != a.airport) {
			this->HeadFor(a, goal.airport);
		} else if (goal.airport == INVALID_ID && (airport == nullptr || !this->CanLandAt(a, *airport))) {
			const FacilityID hangar = this->HangarFor(a);
			if (hangar == INVALID_ID) return this->CrashAircraft(id, a);
			this->HeadFor(a, hangar);
		}
		airport = this->AirportOf(a);
	}
	if (airport == nullptr) return;

	/* Its own models have no limit in OpenTTD, so this only counts with a setting. */
	const bool leaves = a.at_rest && goal.airport != INVALID_ID && goal.airport != a.airport;
	const bool too_far = leaves && this->settings.aircraft_range && a.Spec().range > 0 && Distance(airport->pos, this->facilities.at(goal.airport).pos) > a.Spec().range * 1000;
	if (too_far && !a.too_far) {
		NewsItem item{this->tick, NewsType::AircraftTooFar, a.owner, a.name};
		item.place2 = this->facilities.at(goal.airport).name;
		item.link = {NewsLinkKind::Aircraft, id, {}};
		this->AddNews(std::move(item));
	}
	a.too_far = too_far;
	if (too_far) {
		a.status = TrainStatus::TooFar;
		return;
	}

	const TrainStatus before = a.status;
	switch (a.goal) {
		case G::StartTakeOff:
		case G::EndTakeOff:
		case G::HeliTakeOff: a.status = TrainStatus::TakingOff; break;
		case G::Flying: a.status = before == TrainStatus::Circling ? before : TrainStatus::Flying; break;
		case G::Landing:
		case G::EndLanding:
		case G::HeliLanding:
		case G::HeliEndLanding: a.status = TrainStatus::Landing; break;
		default: a.status = TrainStatus::Taxiing; break;
	}
	if (!this->MoveAircraft(a)) return;
	if (!a.IsInFlight()) a.life.broken_for = 0; // Someone repairs it on the ground.

	/* Free what it has left behind. */
	Facility &here = this->facilities.at(a.airport);
	const AirportSpec &spec = here.AsAirport();
	const uint64_t old = FirstStep(spec, a.previous).blocks;
	if (old != FirstStep(spec, a.place).blocks && !((here.blocks & block::Airship) != 0 && old == block::RunwayIn)) here.blocks &= ~old;
	this->NextStep(id, a, goal);
}

void World::TickAllAircraft()
{
	std::vector<TrainID> gone;
	for (auto &[id, a] : this->aircraft) {
		if (a.crash_ticks == 0) this->TickAircraft(id, a);
		else if (!this->TickWreck(a)) gone.push_back(id);
	}
	for (TrainID id : gone) this->RemoveAircraft(id);
}

/* ---- Buying and services. ---- */

/** Buy a new one for an old one, or another model. */
void World::RenewAircraft(TrainID id, Aircraft &a)
{
	const VehicleKind kind = this->ReplacementFor(a, a.vehicles[0]);
	if (kind == VehicleKind::End) return;
	if (!this->CanBuyModel(kind, a.owner)) return this->AddTrainNews(NewsType::RenewalFailed, id, a, 0);
	Vehicle fresh = this->MakeVehicle(kind);
	const Money price = fresh.life.value - a.vehicles[0].life.value;
	if (this->mode == GameMode::Company && this->Owner(a.owner).money - price < this->Owner(a.owner).renew.money) return this->AddTrainNews(NewsType::RenewalFailed, id, a, 2);
	/* The cargo comes along as far as it fits. */
	Vehicle hold = a.vehicles[1];
	hold.cargo.clear();
	hold.hold = GetVehicleSpec(kind).mail;
	MovePackets(a.vehicles[0].cargo, fresh.cargo, std::min(a.vehicles[0].Amount(), fresh.Capacity()));
	MovePackets(a.vehicles[1].cargo, hold.cargo, std::min(a.vehicles[1].Amount(), hold.Capacity()));
	for (const Vehicle &v : a.vehicles) this->WasteCargo(v);
	this->Book(a.owner, LedgerKind::Vehicles, -price);
	a.vehicles[0] = std::move(fresh);
	a.vehicles[1] = std::move(hold);
	a.UpdateValue();
}

CommandResult World::SendAircraftToHangar(Aircraft &a)
{
	if (a.crash_ticks > 0) return {"This aircraft crashed."};
	if (a.InHangar()) return {"It is in the hangar already."};
	if (this->HangarFor(a) == INVALID_ID) return {"You have no airport with a hangar for it."};
	a.to_depot = a.running = true;
	a.life.to_service = false;
	return {};
}

CommandResult World::Run(const BuyAircraft &command, CompanyID company)
{
	auto airport = this->facilities.find(command.airport);
	if (airport == this->facilities.end() || !airport->second.IsAirport() || airport->second.owner != company) return {"Choose one of your airports first."};
	if (!airport->second.HasHangar()) return {"There is no hangar at this airport."};
	if (!IsAircraft(command.kind)) return {"This is not an aircraft."};
	const VehicleSpec &spec = GetVehicleSpec(command.kind);
	if (!spec.helicopter && !airport->second.AsAirport().planes) return {"Aeroplanes cannot use this airport."};
	if (!this->CanBuyModel(command.kind, company)) return {"This model is not for sale."};
	if (std::count_if(this->aircraft.begin(), this->aircraft.end(), [company](const auto &a) { return a.second.owner == company; }) >= this->settings.max_aircraft) return {"You have the most aircraft that a company can have."};
	const Money price = this->ModelPrice(command.kind);
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};

	Aircraft a;
	a.owner = company;
	a.vehicles.push_back(this->MakeVehicle(command.kind));
	Vehicle hold(VehicleKind::MailHold);
	hold.hold = spec.mail;
	a.vehicles.push_back(std::move(hold));
	a.name = a.Prefix() + std::to_string(++this->Owner(company).aircraft_bought);
	a.airport = command.airport;
	a.pos = PlaceAt(airport->second, 0);
	a.heading = WrapAngle(airport->second.heading + airport->second.AsAirport().places[0].turn * PI / 4);
	a.running = false;
	a.status = TrainStatus::InDepot;
	a.value = price;
	a.built = a.life.serviced = this->tick;
	a.life.service_days = this->Owner(company).aircraft_service_days;
	a.life.service_percent = this->Owner(company).aircraft_service_percent;
	this->Book(company, LedgerKind::Vehicles, -price);
	const TrainID id = this->next_id++;
	this->aircraft.emplace(id, std::move(a));
	return {{}, price, id};
}

} // namespace rf
