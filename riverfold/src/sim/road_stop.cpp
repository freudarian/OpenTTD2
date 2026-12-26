/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file road_stop.cpp Bus stops, truck stops and road depots. Adapted from the road stops of OpenTTD's src/station_cmd.cpp. */

#include "road_vehicle.h"
#include "world.h"

#include <algorithm>

namespace rf {

static constexpr double STOP_GRADE = 0.06;
static constexpr double STOP_RADIUS = 60;
static constexpr double DEPOT_SETBACK = 0.8; ///< Metres between the pavement and a depot.

FacilityID RoadFacilityAt(const World &world, RoadID road, double from, double to)
{
	for (auto [it, end] = world.RoadFacilitiesOn(road); it != end; ++it) {
		const Facility &f = world.Facilities().at(it->second);
		if (f.from <= to && f.to >= from) return it->second;
	}
	return INVALID_ID;
}

FacilityID RoadDepotNear(const World &world, Vec2 pos, double space)
{
	for (const auto &[road, id] : world.RoadFacilities()) {
		const Facility &f = world.Facilities().at(id);
		if (f.kind == FacilityKind::RoadDepot && Distance(f.pos, pos) < 12 + space && DistanceToBox(pos, f.pos, f.heading, ROAD_DEPOT_HALF_SIZE) < space) return id;
	}
	return INVALID_ID;
}

/** Name after the closest town or business, with a number if it is taken. */
static std::string RoadFacilityName(const World &world, const Facility &f)
{
	std::string base = "Country Road";
	double nearest = 1500;
	for (const auto &[id, town] : world.Towns()) {
		const double d = Distance(town.centre, f.pos);
		if (d - town.Radius() >= nearest) continue;
		nearest = d - town.Radius();
		base = town.name;
	}
	for (const Industry &i : world.Industries()) {
		if (i.closed || Distance(i.pos, f.pos) > 150 || nearest < 0) continue;
		base = IndustryName(world, i);
		base[0] = static_cast<char>(base[0] >= 'a' && base[0] <= 'z' ? base[0] - 'a' + 'A' : base[0]);
		break;
	}
	base += f.kind == FacilityKind::RoadDepot ? " Garage" : f.kind == FacilityKind::BusStop ? " Stop" : " Yard";
	auto taken = [&world](const std::string &name) {
		return std::any_of(world.Facilities().begin(), world.Facilities().end(), [&name](const auto &p) { return p.second.name == name; });
	};
	std::string name = base;
	for (int i = 2; taken(name); i++) name = base + " " + std::to_string(i);
	return name;
}

FacilityPlan PlanRoadFacility(const World &world, const FacilityDraft &draft, CompanyID company)
{
	FacilityPlan plan;
	auto fail = [&plan](std::string error, std::string fix) {
		plan.error = std::move(error);
		plan.fix = std::move(fix);
		return plan;
	};
	const Road *road = world.Roads().Get(draft.road);
	if (road != nullptr && world.HasRoadWorks(draft.road)) return fail("There are road works here.", "Wait until they are done, or build along another road.");
	if (road == nullptr) return fail("This must stand along a road.", "Point at a street or road.");

	const bool depot = draft.kind == FacilityKind::RoadDepot;
	const double margin = depot ? 4 : 9;
	const double half = (depot ? rules::ROAD_DEPOT_LENGTH : std::clamp(road->Length() - 2 * margin, rules::ROAD_STOP_SHORTEST, rules::ROAD_STOP_LENGTH)) / 2;
	const bool fits = road->Length() >= 2 * (half + margin);
	const double middle = fits ? std::clamp(draft.middle, half + margin, road->Length() - half - margin) : road->Length() / 2;
	Facility &f = plan.facility;
	f.kind = draft.kind;
	f.owner = company;
	f.road = draft.road;
	f.side = draft.side < 0 ? -1 : 1;
	f.from = middle - half;
	f.to = middle + half;
	const TrackPose centre = road->At(middle);
	f.pos = centre.pos.Flat();
	f.heading = centre.heading;
	f.height = centre.pos.y;
	if (depot) f.pos = f.pos - LeftOf(FromHeading(centre.heading)) * (f.side * (rules::ROAD_HALF_WIDTH + DEPOT_SETBACK + ROAD_DEPOT_HALF_SIZE.z));
	f.name = RoadFacilityName(world, f);
	plan.total = depot ? rules::ROAD_DEPOT_PRICE : rules::ROAD_STOP_PRICE;

	if (!fits) return fail("This piece of road is too short.", "It must be at least " + std::to_string(static_cast<int>(2 * (half + margin))) + " m long between two junctions.");
	for (double at = f.from; at <= f.to; at += 2) {
		const TrackPose p = road->At(at);
		if (road->StructureAt(at) != StructureType::Earth) return fail("This stretch is on a bridge or in a tunnel.", "Move along the road to solid ground.");
		if (std::abs(p.grade) > STOP_GRADE && !depot) return fail("The road is too steep here.", "Find a stretch with a slope of at most 6%.");
		if (std::abs(p.curvature) > 1 / STOP_RADIUS && !depot) return fail("The bend is too tight here.", "Find a stretch that is straighter than 60 m radius.");
	}
	for (const LevelCrossing &c : world.Roads().Crossings()) {
		if (c.road == f.road && c.road_at > f.from - 12 && c.road_at < f.to + 12) return fail("A level crossing is too close.", "Move further along the road.");
	}
	if (const FacilityID other = RoadFacilityAt(world, f.road, f.from - 2, f.to + 2); other != INVALID_ID) return fail(world.Facilities().at(other).name + " is already here.", "Move further along the road.");

	if (!depot) {
		if (road->town != INVALID_ID && road->owner == 0 && !world.Settings().stops_on_town_roads) return fail("Stops along the streets of a town are not allowed in this game.", "Build a road of your own.");
		if (road->owner != 0 && road->owner != company && !world.Settings().stops_on_competitor_roads) return fail("This road belongs to another company.", "Build along your own road, or a street of a town.");
		/* The council of the closest town must agree, as in CheckIfAuthorityAllowsNewStation(). */
		if (const Town *town = CouncilAgainstStation(world, f.pos, company); town != nullptr) return fail("The council of " + town->name + " does not want a stop of yours.", "Improve its opinion of you, or build further away.");
		std::string accepts;
		const uint32_t accepted = world.AcceptedCargo(f);
		for (size_t i = 0; i < CARGO_TYPES; i++) {
			const CargoType cargo = static_cast<CargoType>(i);
			if ((accepted >> i & 1) != 0 && (cargo == CargoType::Passengers) == (f.kind == FacilityKind::BusStop)) accepts += (accepts.empty() ? "" : ", ") + std::string(GetCargoSpec(cargo).name);
		}
		std::string collects;
		uint32_t houses = 0;
		for (HouseID id : world.HousesNear(f.pos - Vec2{f.HouseCatchment(), f.HouseCatchment()}, f.pos + Vec2{f.HouseCatchment(), f.HouseCatchment()})) houses += Distance(world.Houses().at(id).pos, f.pos) <= f.HouseCatchment();
		if (houses > 0) collects = f.kind == FacilityKind::BusStop ? "passengers" : "mail";
		if (f.kind == FacilityKind::TruckStop) {
			for (const Industry &i : world.Industries()) {
				if (!Serves(world, f, i)) continue;
				for (const IndustryStore &s : i.outputs) {
					if (s.cargo != CargoType::Passengers) collects += (collects.empty() ? "" : ", ") + std::string(GetCargoSpec(s.cargo).name);
				}
			}
		}
		if (!collects.empty()) plan.serves = "Collects " + collects + " here.";
		if (!accepts.empty()) plan.serves += (plan.serves.empty() ? "Takes " : " Takes ") + accepts + ".";
		if (plan.serves.empty()) plan.serves = f.kind == FacilityKind::BusStop ? "No houses near enough." : "No houses or industries near enough.";
	} else {
		plan.serves = "You can buy buses and trucks here.";
		const Vec2 along = FromHeading(f.heading), across = LeftOf(along);
		const double radius = Length(ROAD_DEPOT_HALF_SIZE);
		for (HouseID id : world.HousesNear(f.pos - Vec2{30, 30}, f.pos + Vec2{30, 30})) {
			const House &h = world.Houses().at(id);
			const HouseSpec &spec = GetHouseSpec(h.type);
			for (double x = -1; x <= 1; x += 0.25) {
				for (double z = -1; z <= 1; z += 0.25) {
					if (DistanceToBox(f.pos + along * (x * ROAD_DEPOT_HALF_SIZE.x) + across * (z * ROAD_DEPOT_HALF_SIZE.z), h.pos, h.heading, spec.half_size) < 0.4) return fail(std::string("A building (") + spec.name + ") is in the way.", "Demolish it first, or move along the road.");
				}
			}
		}
		if (RoadDepotNear(world, f.pos, radius) != INVALID_ID) return fail("Another depot is in the way.", "Move further along the road.");
		const Terrain &terrain = world.Ground();
		const int x0 = static_cast<int>((f.pos.x - radius) / Terrain::SPACING), x1 = static_cast<int>((f.pos.x + radius) / Terrain::SPACING) + 1;
		const int z0 = static_cast<int>((f.pos.z - radius) / Terrain::SPACING), z1 = static_cast<int>((f.pos.z + radius) / Terrain::SPACING) + 1;
		for (int z = z0; z <= z1; z++) {
			for (int x = x0; x <= x1; x++) {
				const Vec2 p{x * Terrain::SPACING, z * Terrain::SPACING};
				if (DistanceToBox(p, f.pos, f.heading, ROAD_DEPOT_HALF_SIZE) > 0) continue;
				if (x < 4 || z < 4 || x > terrain.SamplesX() - 5 || z > terrain.SamplesZ() - 5) return fail("This is outside the map.", "Move along the road.");
				const uint32_t index = terrain.Index(x, z);
				if (world.IsLocked(index)) return fail("Something else is in the way.", "Move along the road, or to the other side.");
				if (world.IsRiver(index)) return fail("A depot cannot stand in the water.", "Move along the road, or to the other side.");
			}
		}
		PadPlan pad = PlanPad(world, f.pos, f.heading, ROAD_DEPOT_HALF_SIZE, f.height);
		if (pad.worst > 5) return fail("The hill is too steep here.", "Move along the road, or to the other side.");
		double earth = 0;
		for (const TerrainChange &c : pad.terrain) earth += std::abs(c.after - c.before) / 1000.0 * Terrain::SPACING * Terrain::SPACING;
		plan.total += static_cast<Money>(std::llround(earth * rules::EARTH_PER_CUBIC_METRE));
		plan.terrain = std::move(pad.terrain);
		plan.trees = TreesNear(world, f.pos, f.heading, ROAD_DEPOT_HALF_SIZE, 2);
		plan.total += static_cast<Money>(plan.trees.size()) * rules::PER_TREE;
		plan.total += std::llround(FieldsUnder(world, f.pos, f.heading, ROAD_DEPOT_HALF_SIZE) * rules::FIELD_PER_SQUARE_METRE);
	}
	JoinStation(world, draft, plan);
	if (!plan.error.empty()) return plan;
	plan.total = world.ConstructionPrice(plan.total);
	if (!world.CanPay(company, plan.total)) return fail("There is not enough money for this.", "Wait for the next delivery.");
	return plan;
}

} // namespace rf
