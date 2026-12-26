/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file airport.cpp Building airports, and their noise. Adapted from OpenTTD's src/station_cmd.cpp and src/airport.cpp. */

#include "aircraft.h"
#include "town_builder.h"
#include "world.h"

#include <algorithm>
#include <cmath>

namespace rf {

Vec3 PlaceAt(const Facility &airport, uint8_t place)
{
	const AirportSpec &spec = airport.AsAirport();
	const Vec2 local = spec.Local(spec.places[place]), along = FromHeading(airport.heading);
	const Vec2 pos = airport.pos + along * local.x + LeftOf(along) * local.z;
	return {pos.x, airport.height + spec.pad_height, pos.z};
}

Money AirportDemolition(AirportKind kind)
{
	const AirportSpec &spec = GetAirportSpec(kind);
	return rules::AIRPORT_DEMOLITION_PER_TILE * spec.tiles_x * spec.tiles_z;
}

uint32_t NoiseFor(const World &world, const AirportSpec &spec, double distance)
{
	if (spec.noise < 2) return spec.noise;
	/* The better the mood of councils, the less they hear. */
	const uint32_t step = 8 + 4 * static_cast<uint32_t>(world.Settings().councils);
	const uint32_t less = static_cast<uint32_t>(std::max(0.0, distance) / scale::METRES_PER_TILE) / step;
	return less >= spec.noise ? 1 : spec.noise - less;
}

/** Distance from the sides of an airport to the middle of a town. */
static double DistanceTo(const Town &town, const Facility &airport)
{
	return DistanceToBox(town.centre, airport.pos, airport.heading, airport.AsAirport().HalfSize());
}

uint32_t World::NoiseAt(TownID town) const
{
	auto it = this->towns.find(town);
	if (it == this->towns.end()) return 0;
	uint32_t noise = 0;
	for (const auto &[id, f] : this->facilities) {
		if (f.IsAirport() && f.town == town) noise += NoiseFor(*this, f.AsAirport(), DistanceTo(it->second, f));
	}
	return noise;
}

uint32_t World::MostNoise(TownID town) const
{
	auto it = this->towns.find(town);
	if (it == this->towns.end() || it->second.population == 0) return 0;
	constexpr uint32_t PEOPLE[] = {800, 2000, 4000, 400}; // For each CouncilMood.
	return it->second.population / PEOPLE[static_cast<size_t>(this->settings.councils)] + 3;
}

/** Is a building, bridge or something else in a rectangle? @return What it is, or nothing. */
static std::string InTheWay(const World &world, Vec2 pos, double heading, Vec2 half)
{
	const double reach = Length(half);
	for (HouseID id : world.HousesNear(pos - Vec2{reach + 20, reach + 20}, pos + Vec2{reach + 20, reach + 20})) {
		const House &h = world.Houses().at(id);
		const HouseSpec &spec = GetHouseSpec(h.type);
		const Vec2 along = FromHeading(h.heading), across = LeftOf(along);
		for (int x = -1; x <= 1; x++) {
			for (int z = -1; z <= 1; z++) {
				if (DistanceToBox(h.pos + along * (x * spec.half_size.x) + across * (z * spec.half_size.z), pos, heading, half) < 1) return std::string("A building (") + spec.name + ")";
			}
		}
	}
	for (const Building &b : world.Buildings()) {
		if (Distance(b.pos, pos) > reach + Length(b.half_size)) continue;
		const Vec2 along = FromHeading(b.heading), across = LeftOf(along);
		for (double x = -1; x <= 1; x += 0.25) {
			for (double z = -1; z <= 1; z += 0.25) {
				if (DistanceToBox(b.pos + along * (x * b.half_size.x) + across * (z * b.half_size.z), pos, heading, half) < 2) return b.name;
			}
		}
	}
	/* Bridges do not touch the ground, but nobody can fly below them. */
	const auto crosses = [&](const TrackPose &p, StructureType type) { return type == StructureType::Bridge && DistanceToBox(p.pos.Flat(), pos, heading, half) < 6; };
	for (const auto &[id, s] : world.Sections()) {
		if (std::none_of(s.spans.begin(), s.spans.end(), [](const StructureSpan &span) { return span.type == StructureType::Bridge; })) continue;
		for (double at = 0; at <= s.alignment.Length(); at += 6) {
			if (crosses(s.alignment.AtDistance(at), StructureAt(s.spans, s.alignment.StationFromDistance(at)))) return "A bridge";
		}
	}
	for (const RoadID id : world.Roads().Near(pos - Vec2{reach + 10, reach + 10}, pos + Vec2{reach + 10, reach + 10})) {
		const Road &road = *world.Roads().Get(id);
		for (double at = 0; at <= road.Length(); at += 6) {
			if (crosses(road.At(at), road.StructureAt(at))) return "A bridge";
		}
	}
	for (const auto &[id, canal] : world.Canals()) {
		for (double at = 0; at <= canal.Length(); at += 6) {
			if (crosses(canal.shape->alignment.AtStation(at), canal.StructureAt(at))) return "An aqueduct";
		}
	}
	return {};
}

FacilityPlan PlanAirport(const World &world, const FacilityDraft &draft, CompanyID company)
{
	FacilityPlan plan;
	auto fail = [&plan](std::string error, std::string fix) {
		plan.error = std::move(error);
		plan.fix = std::move(fix);
		return plan;
	};
	if (draft.airport >= AirportKind::End) return fail("This is not an airport.", "Choose another kind.");
	const AirportSpec &spec = GetAirportSpec(draft.airport);
	const Terrain &terrain = world.Ground();
	const Vec2 half = spec.HalfSize();
	Facility &f = plan.facility;
	f.kind = FacilityKind::Airport;
	f.airport = draft.airport;
	f.owner = company;
	f.to = 2 * half.x;
	if (!std::isfinite(draft.pos.x) || !std::isfinite(draft.pos.z) || !std::isfinite(draft.heading) || !terrain.Contains(draft.pos)) return fail("This is outside the map.", "Point at the ground.");
	f.pos = draft.pos;
	f.heading = WrapAngle(draft.heading);
	f.height = terrain.HeightAt(f.pos);
	f.name = FacilityName(world, f);
	f.town = TownNear(world, f.pos, 1e9);
	plan.total = rules::AIRPORT_PRICE_PER_TILE * spec.tiles_x * spec.tiles_z;

	const int year = static_cast<int>(world.Year());
	if (year < spec.first_year) return fail("Nobody can build this kind of airport yet.", "It is possible from " + std::to_string(spec.first_year) + ".");
	if (year > spec.last_year && world.Settings().airports_expire) return fail("Nobody builds this kind of airport any more.", "Choose a newer kind.");
	const Vec2 along = FromHeading(f.heading), across = LeftOf(along);
	for (double x : {-1.0, 1.0}) {
		for (double z : {-1.0, 1.0}) {
			const Vec2 corner = f.pos + along * (x * (half.x + rules::AIRPORT_SLOPES)) + across * (z * (half.z + rules::AIRPORT_SLOPES));
			if (!terrain.Contains(corner)) return fail("This is too close to the edge of the map.", "Move it to the inside.");
		}
	}

	/* What is there now? */
	double sum = 0;
	size_t samples = 0;
	std::string problem;
	ForSamplesInBox(terrain, f.pos, f.heading, half, [&](int x, int z) {
		const uint32_t index = terrain.Index(x, z);
		const Vec2 p = terrain.SamplePos(index);
		const double height = terrain.RawHeight(index) / 1000.0;
		if (world.IsRiver(index) || height < world.WaterHeight(p)) problem = "An airport cannot stand in the water.";
		else if (world.IsLocked(index)) problem = "Something else is in the way.";
		sum += height;
		samples++;
		return problem.empty();
	});
	if (!problem.empty()) return fail(problem, "Move or turn it.");
	if (const std::string what = InTheWay(world, f.pos, f.heading, half); !what.empty()) return fail(what + " is in the way.", "Move or turn it, or take that away first.");
	for (double x = -1; x <= 1; x += 0.125) {
		for (double z = -1; z <= 1; z += 0.125) {
			const CompanyID owner = world.LandOwnerNear(f.pos + along * (x * half.x) + across * (z * half.z), 0, company);
			if (owner != 0) return fail(world.LandProblem(owner), "Move it to other land.");
		}
	}
	f.height = std::round(sum / static_cast<double>(std::max<size_t>(1, samples)) * 10) / 10;

	/* The council, as in CmdBuildAirport(). */
	if (const Town *town = CouncilAgainstStation(world, f.pos, company); town != nullptr) return fail("The council of " + town->name + " does not want an airport of yours.", "Improve its opinion of you, or build further away.");
	if (auto town = world.Towns().find(f.town); town != world.Towns().end()) {
		if (world.Settings().noise_levels) {
			const uint32_t noise = world.NoiseAt(f.town) + NoiseFor(world, spec, DistanceTo(town->second, f));
			if (noise > world.MostNoise(f.town)) return fail("It is too loud for the council of " + town->second.name + ".", "Build further away, or choose a smaller airport.");
		} else if (world.Settings().councils != CouncilMood::Permissive) {
			const auto airports = std::count_if(world.Facilities().begin(), world.Facilities().end(), [&f](const auto &other) { return other.second.IsAirport() && other.second.town == f.town; });
			if (airports >= rules::AIRPORTS_PER_TOWN) return fail("The council of " + town->second.name + " does not want another airport.", "Build near another town.");
		}
	}

	PadPlan pad = PlanPad(world, f.pos, f.heading, half, f.height, rules::AIRPORT_SLOPES);
	if (pad.worst > rules::AIRPORT_EARTHWORKS) return fail("The ground is too steep here.", "Find a place that is flatter, or turn it along the hill.");
	if (pad.gap > 1) return fail("Something beside it keeps the ground from being levelled.", "Move it further away.");
	double earth = 0;
	for (const TerrainChange &c : pad.terrain) earth += std::abs(c.after - c.before) / 1000.0 * Terrain::SPACING * Terrain::SPACING;
	plan.total += static_cast<Money>(std::llround(earth * rules::EARTH_PER_CUBIC_METRE));
	plan.terrain = std::move(pad.terrain);
	plan.trees = TreesNear(world, f.pos, f.heading, half, 4);
	plan.total += static_cast<Money>(plan.trees.size()) * rules::PER_TREE;
	plan.total += std::llround(FieldsUnder(world, f.pos, f.heading, half) * rules::FIELD_PER_SQUARE_METRE);

	uint32_t houses = 0;
	const Vec2 reach{f.HouseCatchment(), f.HouseCatchment()};
	for (HouseID id : world.HousesNear(f.pos - reach, f.pos + reach)) houses += Distance(world.Houses().at(id).pos, f.pos) <= f.HouseCatchment();
	plan.serves = houses > 0 ? "Collects passengers and mail of " + std::to_string(houses) + " buildings." : "No houses near enough.";
	JoinStation(world, draft, plan);
	if (!plan.error.empty()) return plan;
	plan.total = world.ConstructionPrice(plan.total);
	if (!world.CanPay(company, plan.total)) return fail("There is not enough money for this.", "Wait for the next delivery.");
	return plan;
}

} // namespace rf
