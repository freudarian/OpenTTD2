/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file economy.cpp Implementation of the rules for stations, cargo and news. */

#include "economy.h"
#include "cargo_income.h"
#include "road_vehicle.h"
#include "world.h"

#include <cstdio>

namespace rf {

Money DeliveryIncome(CargoType cargo, uint32_t amount, double metres, uint32_t periods, Climate climate)
{
	CargoTerms terms = GetCargoSpec(cargo).terms;
	if (climate == Climate::Tropic) {
		/* These two pay more here, see _default_cargo. */
		if (cargo == CargoType::Oil) terms.payment = 4892;
		if (cargo == CargoType::Wood) terms.payment = 7964;
	}
	const uint32_t tiles = static_cast<uint32_t>(std::lround(metres / scale::METRES_PER_TILE));
	return TransportIncome(amount, tiles, static_cast<uint16_t>(std::min(periods, 65535u)), terms) * scale::PRICE_LEVEL;
}

Money TrainPrice(uint32_t wagons)
{
	return GetVehicleSpec(VehicleKind::Locomotive).price + wagons * GetVehicleSpec(VehicleKind::GrainWagon).price;
}

uint32_t Facility::Waiting() const
{
	uint32_t amount = 0;
	for (const StationCargo &c : this->cargo) amount += c.Waiting();
	return amount;
}

bool Facility::IsWithin(Vec2 p, double reach, double space) const
{
	if (this->places.empty()) return Distance(this->pos, p) <= reach + space;
	for (size_t i = 0; i < this->places.size(); i++) {
		if (Distance(this->places[i], p) <= reach * this->shares[i] + space) return true;
	}
	return false;
}

bool Facility::Blocks(Vec2 p, double space) const
{
	if (this->kind == FacilityKind::RoadDepot) return DistanceToBox(p, this->pos, this->heading, ROAD_DEPOT_HALF_SIZE) <= space;
	if (this->IsAirport()) return DistanceToBox(p, this->pos, this->heading, this->AsAirport().HalfSize()) <= space;
	if (this->IsOnRoad()) return false; // It is part of the road.
	if (this->kind == FacilityKind::Waypoint) return Distance(p, this->pos) <= 1.5 + space;
	if (this->IsOnWater()) return this->kind != FacilityKind::Buoy && DistanceToBox(p, this->pos, this->heading, WATER_FACILITY_HALF_SIZE) <= space;
	const Vec2 along = FromHeading(this->heading), rel = p - this->pos;
	return std::abs(Dot(rel, along)) <= rules::FACILITY_LENGTH / 2 + space && std::abs(Dot(rel, LeftOf(along))) <= 2.4 + space;
}

/** Name after the closest place, with a number if it is taken. */
std::string FacilityName(const World &world, const Facility &f)
{
	std::string base = "River Bend";
	double nearest = 350;
	for (const Building &b : world.Buildings()) {
		const double d = Distance(b.pos, f.pos);
		if (d >= nearest) continue;
		nearest = d;
		base = b.place;
	}
	/* Airports are called after their town, as long as there is one. */
	if (const Town *town = nullptr; f.IsAirport()) {
		for (const auto &[id, t] : world.Towns()) {
			if (town == nullptr || Distance(t.centre, f.pos) < Distance(town->centre, f.pos)) town = &t;
		}
		if (town != nullptr) base = town->name;
	}
	if (f.kind == FacilityKind::Depot) base += " Depot";
	if (f.kind == FacilityKind::Waypoint) base += " Waypoint";
	if (f.IsAirport()) base += f.AsAirport().planes ? " Airport" : " Heliport";
	auto taken = [&world](const std::string &name) {
		return std::any_of(world.Facilities().begin(), world.Facilities().end(), [&name](const auto &p) { return p.second.name == name; });
	};
	std::string name = base;
	for (int i = 2; taken(name); i++) name = base + " " + std::to_string(i);
	return name;
}

/** Box around the platforms of a station and a new one. @return The longest side. */
static double SpreadWith(const Facility &station, const Facility &f)
{
	Vec2 low{1e300, 1e300}, high{-1e300, -1e300};
	auto add = [&](Vec2 pos, double heading, double length) {
		for (double end : {-0.5, 0.5}) {
			const Vec2 p = pos + FromHeading(heading) * (end * length);
			low = {std::min(low.x, p.x), std::min(low.z, p.z)};
			high = {std::max(high.x, p.x), std::max(high.z, p.z)};
		}
	};
	for (const Facility *part : {&f, &station}) {
		add(part->pos, part->heading, part->to - part->from);
		if (part->IsAirport()) add(part->pos, part->heading + PI / 2, 2 * part->AsAirport().HalfSize().z);
	}
	/* The direction of the other platforms does not matter much. */
	for (Vec2 p : station.places) {
		low = {std::min(low.x, p.x), std::min(low.z, p.z)};
		high = {std::max(high.x, p.x), std::max(high.z, p.z)};
	}
	return std::max(high.x - low.x, high.z - low.z);
}

/** Do two platforms touch each other, side by side or end to end? */
static bool Touch(const Facility &a, const Facility &b)
{
	constexpr double SPACE = 24; // Two tracks with a platform at both outer sides.
	if (a.IsAirport() || b.IsAirport()) {
		const Facility &airport = a.IsAirport() ? a : b, &other = a.IsAirport() ? b : a;
		const double half = (other.to - other.from) / 2, across = other.IsAirport() ? other.AsAirport().HalfSize().z : 0;
		const Vec2 along = FromHeading(other.heading), left = LeftOf(along);
		for (int i = -4; i <= 4; i++) {
			for (int k = -4; k <= 4; k++) {
				if (DistanceToBox(other.pos + along * (half * i / 4) + left * (across * k / 4), airport.pos, airport.heading, airport.AsAirport().HalfSize()) <= SPACE) return true;
			}
		}
		return false;
	}
	if (a.IsOnRoad() || b.IsOnRoad() || a.IsOnWater() || b.IsOnWater()) {
		/* Roads, tracks and docks can lie in any direction. */
		for (int i = 0; i <= 8; i++) {
			const Vec2 p = a.pos + FromHeading(a.heading) * ((a.to - a.from) * (i / 8.0 - 0.5));
			const Vec2 dir = FromHeading(b.heading);
			const double half = (b.to - b.from) / 2;
			if (Distance(p, b.pos + dir * std::clamp(Dot(p - b.pos, dir), -half, half)) <= SPACE) return true;
		}
		return false;
	}
	const Vec2 rel = a.pos - b.pos, along = FromHeading(b.heading);
	if (std::abs(Dot(FromHeading(a.heading), along)) < 0.9) return false;
	const double ahead = std::abs(Dot(rel, along)), aside = std::abs(Dot(rel, LeftOf(along)));
	return (ahead < rules::FACILITY_LENGTH && aside <= SPACE) || (ahead <= rules::FACILITY_LENGTH + SPACE && aside < 8);
}

void JoinStation(const World &world, const FacilityDraft &draft, FacilityPlan &plan)
{
	Facility &f = plan.facility;
	const bool waypoint = f.kind == FacilityKind::Waypoint;
	if ((!f.TakesCargo() && !waypoint) || draft.alone) return;
	auto fits = [waypoint](const Facility &other) { return waypoint ? other.kind == FacilityKind::Waypoint : other.TakesCargo(); };
	FacilityID found = draft.join;
	if (found == INVALID_ID) {
		for (const auto &[id, other] : world.Facilities()) {
			if (!fits(other) || other.owner != f.owner || !Touch(f, other)) continue;
			found = other.main == INVALID_ID ? id : other.main;
			break;
		}
		if (found == INVALID_ID) return;
	}
	auto station = world.Facilities().find(found);
	if (station == world.Facilities().end() || station->second.owner != f.owner || station->second.main != INVALID_ID || !fits(station->second)) {
		plan.error = waypoint ? "Choose one of your own waypoints to join." : "Choose one of your own stations to join.";
		return;
	}
	if (f.IsAirport() && station->second.Has(FacilityKind::Airport)) {
		if (draft.join == INVALID_ID) return;
		plan.error = station->second.name + " has an airport already.";
		return;
	}
	/* The tiles of airports are larger here, so a station with one may be larger too. */
	const bool airport = f.IsAirport() || station->second.Has(FacilityKind::Airport);
	if (SpreadWith(station->second, f) > world.Settings().station_spread * (airport ? AirportSpec::TILE : scale::METRES_PER_TILE)) {
		if (draft.join == INVALID_ID) return; // It is a station of its own then.
		plan.error = station->second.name + " would get too large.";
		plan.fix = "Build closer to it.";
		return;
	}
	f.main = found;
	f.name = station->second.name;
}

FacilityPlan PlanFacility(const World &world, const FacilityDraft &draft, CompanyID company)
{
	FacilityPlan plan;
	if (draft.kind >= FacilityKind::End) {
		plan.error = "There is no such thing to build.";
		return plan;
	}
	Facility kind;
	kind.kind = draft.kind;
	if (kind.IsAirport()) return PlanAirport(world, draft, company);
	if (kind.IsOnWater()) return PlanWaterFacility(world, draft, company);
	if (kind.IsOnRoad()) return PlanRoadFacility(world, draft, company);
	const TrackSection *section = world.GetSection(draft.section);
	if (section == nullptr) {
		plan.error = "This must stand along a track.";
		plan.fix = "Point at a track that you built.";
		return plan;
	}
	const Alignment &a = section->alignment;
	const bool waypoint = draft.kind == FacilityKind::Waypoint;
	const double size = waypoint ? rules::WAYPOINT_LENGTH : rules::FACILITY_LENGTH, half = size / 2;
	constexpr double MARGIN = 6; // The train stops just before the end of the line.
	Facility &f = plan.facility;
	f.kind = draft.kind;
	f.owner = company;
	f.section = draft.section;
	f.side = draft.side < 0 ? -1 : 1;
	const bool fits = a.Length() >= size + 2 * MARGIN;
	const double middle = fits ? std::clamp(draft.middle, half + MARGIN, a.Length() - half - MARGIN) : a.Length() / 2;
	f.from = middle - half;
	f.to = middle + half;
	const TrackPose centre = a.AtDistance(middle);
	f.pos = centre.pos.Flat() - LeftOf(FromHeading(centre.heading)) * (4.0 * f.side);
	f.heading = centre.heading;
	f.height = centre.pos.y;
	f.name = FacilityName(world, f);
	plan.total = f.kind == FacilityKind::Station ? rules::STATION_PRICE : waypoint ? rules::WAYPOINT_PRICE : rules::DEPOT_PRICE;

	if (section->owner != company) {
		plan.error = "This track belongs to another company.";
		plan.fix = "Build along your own track.";
		return plan;
	}
	if (!fits) {
		plan.error = "This track is too short.";
		plan.fix = (waypoint ? "A waypoint takes " : "A platform takes ") + std::to_string(static_cast<int>(size + 2 * MARGIN)) + " m of track.";
		return plan;
	}
	/* The council of the closest town must agree, as in CheckIfAuthorityAllowsNewStation(). */
	if (const Town *town = f.kind == FacilityKind::Station ? CouncilAgainstStation(world, f.pos, company) : nullptr; town != nullptr) {
		plan.error = "The council of " + town->name + " does not want a station of yours.";
		plan.fix = "Improve its opinion of you, or build further away.";
		return plan;
	}
	double steepest = 0;
	std::vector<const Building *> near_buildings;
	for (const Building &b : world.Buildings()) {
		if (Distance(b.pos, f.pos) < rules::FACILITY_LENGTH + 40) near_buildings.push_back(&b);
	}
	for (double d = f.from; d <= f.to; d += 2) {
		const TrackPose p = a.AtDistance(d);
		if (StructureAt(section->spans, a.StationFromDistance(d)) != StructureType::Earth && !waypoint) {
			plan.error = "This stretch is on a bridge or in a tunnel.";
			plan.fix = "Move along the track to solid ground.";
			return plan;
		}
		steepest = std::max(steepest, std::abs(p.grade));
		if (!waypoint && std::abs(p.curvature) > 1 / rules::FACILITY_RADIUS) {
			plan.error = "The bend is too tight here.";
			plan.fix = "Find a stretch that is straighter than 250 m radius.";
			return plan;
		}
		const Vec2 sideways = LeftOf(FromHeading(p.heading));
		for (double off : {-6.5, 6.5}) {
			const Vec2 q = p.pos.Flat() + sideways * off;
			for (const Building *near_building : near_buildings) {
				const Building &b = *near_building;
				const Vec2 along = FromHeading(b.heading), rel = q - b.pos;
				if (std::abs(Dot(rel, along)) > b.half_size.x + 1 || std::abs(Dot(rel, LeftOf(along))) > b.half_size.z + 1) continue;
				plan.error = b.name + " is in the way.";
				plan.fix = "Move further along the track.";
				return plan;
			}
		}
	}
	for (const auto &[id, other] : world.Sections()) {
		if (id == f.section) continue;
		for (double s = 0; s <= other.alignment.HorizontalLength(); s += 2) {
			const Vec3 p = other.alignment.AtStation(s).pos;
			if (!f.Blocks(p.Flat(), rules::TRACK_SPACING / 2) || !f.IsAtLevel(p.y, rules::TRACK_CLEARANCE)) continue;
			plan.error = "Another track is in the way.";
			plan.fix = "Build on the other side of the track, or move along it.";
			return plan;
		}
	}
	for (const auto &[id, other] : world.Facilities()) {
		if (other.section != f.section || other.to + 4 < f.from || other.from - 4 > f.to) continue;
		plan.error = other.name + " is already here.";
		plan.fix = "Move further along the track.";
		return plan;
	}
	/* Track never climbs more than 3%, except on a ramp beside another platform. */
	if (steepest > rules::FACILITY_GRADE && !waypoint) {
		const double from = a.StationFromDistance(f.from), to = a.StationFromDistance(f.to);
		plan.level = PlanLevelling(world, f.section, from, to);
		if (!plan.level->error.empty()) {
			plan.error = plan.level->error;
			plan.fix = plan.level->fix;
			return plan;
		}
		const Alignment &now = plan.level->alignment;
		f.from = now.DistanceFromStation(from);
		f.to = now.DistanceFromStation(to);
		f.height = now.AtStation((from + to) / 2).pos.y;
		plan.total += static_cast<Money>(std::llround(plan.level->volume * rules::EARTH_PER_CUBIC_METRE));
	}
	if (f.kind == FacilityKind::Station) {
		for (const Industry &i : world.Industries()) {
			if (!Serves(world, f, i)) continue;
			if (!plan.serves.empty()) plan.serves += " ";
			std::string collects, accepts;
			for (const IndustryStore &s : i.outputs) collects += (collects.empty() ? "" : " and ") + std::string(GetCargoSpec(s.cargo).name);
			for (const IndustryStore &s : i.inputs) accepts += (accepts.empty() ? "" : " and ") + std::string(GetCargoSpec(s.cargo).name);
			if (!accepts.empty()) plan.serves += "Brings " + accepts + " to " + IndustryName(world, i) + (collects.empty() ? "." : ", and collects " + collects + ".");
			if (accepts.empty()) plan.serves += "Collects " + collects + " from " + IndustryName(world, i) + ".";
		}
		if (plan.serves.empty()) plan.serves = "No farm or mill within 200 m.";
	} else if (waypoint) {
		plan.serves = "Trains can be sent past this place.";
	} else {
		plan.serves = "You can buy a train here.";
	}
	JoinStation(world, draft, plan);
	if (!plan.error.empty()) return plan;
	const Terrain &terrain = world.Ground();
	constexpr double SIZE = Terrain::CHUNK_CELLS * Terrain::SPACING;
	const double reach = plan.level.has_value() ? 420 : rules::FACILITY_LENGTH / 2 + 12;
	for (int z = std::max(0, static_cast<int>((f.pos.z - reach) / SIZE)); z <= std::min(terrain.ChunksZ() - 1, static_cast<int>((f.pos.z + reach) / SIZE)); z++) {
		for (int x = std::max(0, static_cast<int>((f.pos.x - reach) / SIZE)); x <= std::min(terrain.ChunksX() - 1, static_cast<int>((f.pos.x + reach) / SIZE)); x++) {
			world.ForTreesIn(static_cast<uint32_t>(z * terrain.BlocksX() + x), [&](TreeID id, const Tree &tree) {
				bool clear = f.Blocks(tree.pos, 4);
				if (!clear && plan.level.has_value()) {
					const auto &ground = plan.level->terrain;
					const uint32_t index = terrain.Index(static_cast<int>(std::lround(tree.pos.x / Terrain::SPACING)), static_cast<int>(std::lround(tree.pos.z / Terrain::SPACING)));
					auto it = std::lower_bound(ground.begin(), ground.end(), index, [](const TerrainChange &c, uint32_t i) { return c.index < i; });
					clear = it != ground.end() && it->index == index && std::abs(it->after - it->before) > 250;
				}
				if (clear) plan.trees.push_back(id);
			});
		}
	}
	plan.total += static_cast<Money>(plan.trees.size()) * rules::PER_TREE;
	plan.total += std::llround(FieldsUnder(world, f.pos, f.heading, waypoint ? Vec2{2, 2} : Vec2{rules::FACILITY_LENGTH / 2, 8}) * rules::FIELD_PER_SQUARE_METRE);
	plan.total = world.ConstructionPrice(plan.total);
	if (!world.CanPay(company, plan.total)) {
		plan.error = "There is not enough money for this.";
		plan.fix = "Wait for the next delivery.";
	}
	return plan;
}

} // namespace rf
