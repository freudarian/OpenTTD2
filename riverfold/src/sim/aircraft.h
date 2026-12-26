/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file aircraft.h Aeroplanes and helicopters: buying, taxiing, flying and landing. */

#ifndef RIVERFOLD_SIM_AIRCRAFT_H
#define RIVERFOLD_SIM_AIRCRAFT_H

#include "airport.h"
#include "economy.h"
#include "train.h"

namespace rf {

namespace rules {
	constexpr Money AIRPORT_PRICE_PER_TILE = 7200;    ///< 600 in OpenTTD.
	constexpr Money AIRPORT_DEMOLITION_PER_TILE = 360;
	constexpr double AIRPORT_EARTHWORKS = 12;         ///< Most metres that the ground can rise or sink.
	constexpr double AIRPORT_SLOPES = 40;             ///< Metres around an airport for slopes.
	constexpr int AIRPORTS_PER_TOWN = 2;              ///< When councils do not measure the noise.
	constexpr uint8_t ROTOR_TICKS = 40;               ///< Steps until the rotor is fast enough.
	constexpr uint32_t AIRCRAFT_WRECK_TICKS = 900;    ///< Steps before a wreck is taken off the runway.
}

/** Aeroplane or helicopter. Carrier::vehicles has its cabin, and then a hold for mail. */
struct Aircraft : Carrier {
	Vec3 pos;                          ///< Middle of the aircraft, on the ground below its wheels.
	double heading = 0;
	FacilityID airport = INVALID_ID;   ///< Where it is, or where it flies to.
	uint8_t place = 0;                 ///< Of that airport, to which it goes. See AirportSpec::places.
	uint8_t previous = 0;              ///< The place before that one.
	AirportGoal goal = AirportGoal::Hangar;
	uint8_t rotor = 0;                 ///< Speed of the rotor of a helicopter, up to rules::ROTOR_TICKS.
	bool at_rest = true;               ///< It stands at its place, in a hangar or at a stand.
	bool too_far = false;              ///< It cannot reach its next airport.
	uint32_t crash_ticks = 0;          ///< Time since it crashed, or 0.

	const VehicleSpec &Spec() const { return GetVehicleSpec(this->vehicles[0].kind); }
	bool IsHelicopter() const { return this->Spec().helicopter; }
	/** Name for a new one, without its number. */
	const char *Prefix() const { return this->IsHelicopter() ? "Helicopter " : "Aircraft "; }
	/** From the start on the runway until it leaves the runway again. */
	bool IsInFlight() const { return this->goal >= AirportGoal::StartTakeOff && this->goal <= AirportGoal::HeliEndLanding; }
	bool InHangar() const { return this->goal == AirportGoal::Hangar && this->at_rest && this->crash_ticks == 0; }
};

/** Why it does what it does, in one sentence. */
std::string DescribeAircraft(const World &world, const Aircraft &aircraft);

/** Where a place of an airport is, on the ground. */
Vec3 PlaceAt(const Facility &airport, uint8_t place);

/** Check an airport, and work out its price. */
FacilityPlan PlanAirport(const World &world, const FacilityDraft &draft, CompanyID company);

/** Price for taking away an airport. */
Money AirportDemolition(AirportKind kind);

/** Noise of an airport for a town at some distance, like GetAirportNoiseLevelForDistance() in OpenTTD. */
uint32_t NoiseFor(const World &world, const AirportSpec &spec, double distance);

} // namespace rf

#endif /* RIVERFOLD_SIM_AIRCRAFT_H */
