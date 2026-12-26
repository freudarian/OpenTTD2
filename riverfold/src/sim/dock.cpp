/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file dock.cpp Docks, ship depots and buoys. Adapted from CmdBuildDock() in src/station_cmd.cpp and src/water_cmd.cpp of OpenTTD. */

#include "industry_sites.h"
#include "ship.h"
#include "world.h"

#include <algorithm>

namespace rf {

/** Name after the closest town or rig, with a number if it is taken. */
static std::string WaterFacilityName(const World &world, const Facility &f, const Industry *rig)
{
	std::string base = f.kind == FacilityKind::Buoy ? "Open Water" : "Far Shore";
	double nearest = f.kind == FacilityKind::Buoy ? 1e9 : 2500;
	for (const auto &[id, town] : world.Towns()) {
		const double d = Distance(town.centre, f.pos) - town.Radius();
		if (d >= nearest) continue;
		nearest = d;
		base = town.name;
	}
	if (rig != nullptr) base = IndustryName(world, *rig);
	base += f.kind == FacilityKind::Buoy ? " Buoy" : f.kind == FacilityKind::ShipDepot ? " Shipyard" : " Dock";
	auto taken = [&world](const std::string &name) {
		return std::any_of(world.Facilities().begin(), world.Facilities().end(), [&name](const auto &p) { return p.second.name == name; });
	};
	std::string name = base;
	for (int i = 2; taken(name); i++) name = base + " " + std::to_string(i);
	return name;
}

/** Closest dry ground to a place. */
static std::optional<Vec2> NearestShore(const World &world, Vec2 pos, double reach)
{
	const Terrain &ground = world.Ground();
	std::optional<Vec2> best;
	double nearest = reach;
	for (int z = std::max(8, static_cast<int>((pos.z - reach) / Terrain::SPACING)); z <= std::min<double>(ground.SamplesZ() - 9, (pos.z + reach) / Terrain::SPACING); z++) {
		for (int x = std::max(8, static_cast<int>((pos.x - reach) / Terrain::SPACING)); x <= std::min<double>(ground.SamplesX() - 9, (pos.x + reach) / Terrain::SPACING); x++) {
			const Vec2 p{x * Terrain::SPACING, z * Terrain::SPACING};
			if (Distance(p, pos) >= nearest || world.IsRiver(ground.Index(x, z))) continue;
			nearest = Distance(p, pos);
			best = p;
		}
	}
	return best;
}

/** Call a function for each ground sample under a dock or beside it. */
template <typename Tfunc>
static void ForSamplesOfDock(const Terrain &ground, const Facility &f, double space, Tfunc func)
{
	const double reach = Length(WATER_FACILITY_HALF_SIZE) + space;
	for (int z = std::max(0, static_cast<int>((f.pos.z - reach) / Terrain::SPACING)); z <= std::min<double>(ground.SamplesZ() - 1, (f.pos.z + reach) / Terrain::SPACING); z++) {
		for (int x = std::max(0, static_cast<int>((f.pos.x - reach) / Terrain::SPACING)); x <= std::min<double>(ground.SamplesX() - 1, (f.pos.x + reach) / Terrain::SPACING); x++) {
			if (DistanceToBox({x * Terrain::SPACING, z * Terrain::SPACING}, f.pos, f.heading, WATER_FACILITY_HALF_SIZE) <= space) func(x, z);
		}
	}
}

/** Only the part on land keeps the ground. Ships can still pass beside the pier. */
void World::LockDock(const Facility &dock, int change)
{
	ForSamplesOfDock(this->terrain, dock, 0, [&](int x, int z) {
		if (!this->terrain.IsRiver(this->terrain.Index(x, z))) this->ChangeLock(x, z, change);
	});
}

FacilityPlan PlanWaterFacility(const World &world, const FacilityDraft &draft, CompanyID company)
{
	FacilityPlan plan;
	auto fail = [&plan](std::string error, std::string fix) {
		plan.error = std::move(error);
		plan.fix = std::move(fix);
		return plan;
	};
	Facility &f = plan.facility;
	f.kind = draft.kind;
	const bool dock = f.kind == FacilityKind::Dock, buoy = f.kind == FacilityKind::Buoy;
	f.owner = buoy ? 0 : company;
	f.to = 2 * WATER_FACILITY_HALF_SIZE.x;
	plan.total = dock ? rules::DOCK_PRICE : buoy ? rules::BUOY_PRICE : rules::SHIP_DEPOT_PRICE;
	if (!world.Ground().Contains(draft.pos)) return fail("This is outside the map.", "Point at the water.");

	/* A dock can stand on the shore, beside a canal, and at an oil rig. */
	const Industry *rig = nullptr;
	for (const Industry &i : world.Industries()) {
		if (dock && !i.closed && i.kind == IndustryKind::OilRig && Distance(i.pos, draft.pos) < IndustryRadius(i.kind) + rules::DOCK_REACH) rig = &i;
	}
	const double reach = rig != nullptr ? IndustryRadius(IndustryKind::OilRig) + rules::DOCK_REACH : dock ? rules::DOCK_REACH : 24;
	std::optional<Vec2> land;
	std::optional<WaterPlace> berth = NearestInCanal(world, draft.pos, 24);
	if (dock && rig == nullptr && !berth) {
		land = NearestShore(world, draft.pos, rules::DOCK_REACH);
		if (!land) return fail("A dock must stand on the shore.", "Point at the edge of the water.");
	}
	if (!berth) berth = world.Water().Nearest(world, rig != nullptr ? rig->pos : land.value_or(draft.pos), reach);
	if (!berth) return fail(dock ? "The water is too narrow or too far away here." : "The water is too narrow here.", "Ships need water that is at least 20 m wide and has no rapids.");
	f.berth = *berth;
	f.height = berth->level + rules::DOCK_RISE;
	f.pos = berth->pos;
	if (berth->canal != INVALID_ID) {
		const Canal &canal = world.Canals().at(berth->canal);
		if (canal.StructureAt(berth->at) != StructureType::Earth) return fail("This stretch of the canal is an aqueduct.", "Move along the canal.");
		if (std::any_of(canal.locks.begin(), canal.locks.end(), [&berth](const CanalLock &l) { return std::abs(l.at - berth->at) < 20; })) return fail("A lock is too close.", "Move along the canal.");
		f.heading = canal.shape->alignment.AtStation(berth->at).heading;
		if (dock) {
			const Vec2 left = LeftOf(FromHeading(f.heading));
			const double side = Dot(draft.pos - berth->pos, left) >= 0 ? 1 : -1;
			f.pos = berth->pos + left * (side * (rules::CANAL_HALF_WIDTH + 1 + WATER_FACILITY_HALF_SIZE.x));
			f.heading = WrapAngle(f.heading - side * PI / 2);
		}
	} else if (dock) {
		/* From the shore into the water. */
		const Vec2 from = rig != nullptr ? rig->pos : *land, way = berth->pos - from;
		if (Length(way) < 0.1) return fail("There is no room for a dock here.", "Move along the shore.");
		f.heading = Atan2(way.z, way.x);
		f.pos = rig != nullptr ? berth->pos - way * ((10 + WATER_FACILITY_HALF_SIZE.x) / Length(way)) : *land + way * ((WATER_FACILITY_HALF_SIZE.x - 8) / Length(way));
	}
	f.name = WaterFacilityName(world, f, rig);

	for (const auto &[id, other] : world.Facilities()) {
		if (other.IsOnWater() && Distance(other.berth.pos, f.berth.pos) < rules::WATER_FACILITY_SPACE) return fail(other.name + " is too close.", "Move further along the water.");
	}
	if (!buoy) {
		if (const CompanyID owner = world.LandOwnerNear(f.pos, WATER_FACILITY_HALF_SIZE.x, company); owner != 0) return fail(world.LandProblem(owner), "Choose another place.");
	}
	if (dock) {
		if (const Town *town = CouncilAgainstStation(world, f.pos, company); town != nullptr) return fail("The council of " + town->name + " does not want a dock of yours.", "Improve its opinion of you, or build further away.");
		if (rig == nullptr) {
			bool in_the_way = false, outside = false;
			ForSamplesOfDock(world.Ground(), f, 0, [&](int x, int z) {
				const uint32_t index = world.Ground().Index(x, z);
				in_the_way |= world.IsLocked(index) && !world.GetLand().WaterAt(x, z).has_value();
				outside |= x < 8 || z < 8 || x > world.Ground().SamplesX() - 9 || z > world.Ground().SamplesZ() - 9;
			});
			if (outside) return fail("This is too close to the edge of the map.", "Move along the shore.");
			if (in_the_way) return fail("Something else is in the way.", "Move along the shore.");
			PadPlan pad = PlanPad(world, f.pos, f.heading, WATER_FACILITY_HALF_SIZE, f.height);
			if (pad.worst > 6) return fail("The shore is too steep here.", "Find a place where the land is lower.");
			double earth = 0;
			for (const TerrainChange &c : pad.terrain) earth += std::abs(c.after - c.before) / 1000.0 * Terrain::SPACING * Terrain::SPACING;
			plan.total += static_cast<Money>(std::llround(earth * rules::EARTH_PER_CUBIC_METRE));
			plan.terrain = std::move(pad.terrain);
			plan.trees = TreesNear(world, f.pos, f.heading, WATER_FACILITY_HALF_SIZE, 2);
			plan.total += static_cast<Money>(plan.trees.size()) * rules::PER_TREE;
			plan.total += std::llround(FieldsUnder(world, f.pos, f.heading, WATER_FACILITY_HALF_SIZE) * rules::FIELD_PER_SQUARE_METRE);
		}
		std::string accepts, collects;
		const uint32_t accepted = world.AcceptedCargo(f);
		for (size_t i = 0; i < CARGO_TYPES; i++) {
			if ((accepted >> i & 1) != 0) accepts += (accepts.empty() ? "" : ", ") + std::string(GetCargoSpec(static_cast<CargoType>(i)).name);
		}
		const std::vector<HouseID> houses = world.HousesNear(f.pos - Vec2{f.HouseCatchment(), f.HouseCatchment()}, f.pos + Vec2{f.HouseCatchment(), f.HouseCatchment()});
		if (std::any_of(houses.begin(), houses.end(), [&](HouseID id) { return Distance(world.Houses().at(id).pos, f.pos) <= f.HouseCatchment(); })) collects = "passengers, mail";
		for (const Industry &i : world.Industries()) {
			if (!Serves(world, f, i)) continue;
			for (const IndustryStore &s : i.outputs) collects += (collects.empty() ? "" : ", ") + std::string(GetCargoSpec(s.cargo).name);
		}
		if (!collects.empty()) plan.serves = "Collects " + collects + " here.";
		if (!accepts.empty()) plan.serves += (plan.serves.empty() ? "Takes " : " Takes ") + accepts + ".";
		if (plan.serves.empty()) plan.serves = "No houses or industries near enough.";
	} else {
		plan.serves = buoy ? "Ships can go by this buoy." : "You can buy ships here.";
	}
	JoinStation(world, draft, plan);
	if (!plan.error.empty()) return plan;
	plan.total = world.ConstructionPrice(plan.total);
	if (!world.CanPay(company, plan.total)) return fail("There is not enough money for this.", "Wait for the next delivery.");
	return plan;
}

} // namespace rf
