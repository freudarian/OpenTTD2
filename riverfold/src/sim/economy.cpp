/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file economy.cpp Implementation of the rules for stations, cargo and news. */

#include "economy.h"
#include "cargo_income.h"
#include "world.h"

#include <cstdio>

namespace rf {

Money DeliveryIncome(CargoType cargo, uint32_t amount, double metres, uint32_t periods)
{
	const uint32_t tiles = static_cast<uint32_t>(std::lround(metres / scale::METRES_PER_TILE));
	return TransportIncome(amount, tiles, static_cast<uint16_t>(std::min(periods, 65535u)), GetCargoSpec(cargo).terms) * scale::PRICE_LEVEL;
}

Money TrainPrice(uint32_t wagons)
{
	return GetVehicleSpec(VehicleKind::Locomotive).price + wagons * GetVehicleSpec(VehicleKind::GrainWagon).price;
}

const IndustrySpec &GetIndustrySpec(IndustryKind kind)
{
	static const IndustrySpec specs[] = {
		{"Farm", {{CargoType::Grain, 12}}, {}},
		{"Mill", {{CargoType::Food, 0}}, {{CargoType::Grain, CargoType::Food, 16}}},
	};
	static_assert(std::size(specs) == static_cast<size_t>(IndustryKind::End));
	return specs[static_cast<size_t>(kind)];
}

static const IndustryStore *FindStore(const std::vector<IndustryStore> &stores, CargoType cargo)
{
	for (const IndustryStore &s : stores) {
		if (s.cargo == cargo) return &s;
	}
	return nullptr;
}

const IndustryStore *Industry::Output(CargoType cargo) const { return FindStore(this->outputs, cargo); }
const IndustryStore *Industry::Input(CargoType cargo) const { return FindStore(this->inputs, cargo); }

Industry MakeIndustry(IndustryKind kind, uint32_t building)
{
	Industry industry{kind, building};
	for (const IndustrySpec::Output &o : GetIndustrySpec(kind).outputs) {
		const uint32_t start = o.rate > 0 ? rules::STORE_START : 0;
		industry.outputs.push_back({o.cargo, start, start});
	}
	for (const IndustrySpec::Input &i : GetIndustrySpec(kind).inputs) industry.inputs.push_back({i.cargo});
	industry.working = industry.IsSupplier();
	return industry;
}

uint32_t Facility::Waiting() const
{
	uint32_t amount = 0;
	for (const StationCargo &c : this->cargo) amount += c.Waiting();
	return amount;
}

bool Facility::Blocks(Vec2 p, double space) const
{
	const Vec2 along = FromHeading(this->heading), rel = p - this->pos;
	return std::abs(Dot(rel, along)) <= rules::FACILITY_LENGTH / 2 + space && std::abs(Dot(rel, LeftOf(along))) <= 2.4 + space;
}

bool Serves(const World &world, const Facility &station, const Industry &industry)
{
	return station.kind == FacilityKind::Station && Distance(station.pos, world.Buildings()[industry.building].pos) <= rules::CATCHMENT;
}

std::string IndustryName(const World &world, const Industry &industry)
{
	const std::string &place = world.Buildings()[industry.building].place;
	return place == "Old Mill" ? "the old mill" : place;
}

/** Name after the closest place, with a number if it is taken. */
static std::string FacilityName(const World &world, const Facility &f)
{
	std::string base = "River Bend";
	double nearest = 350;
	for (const Building &b : world.Buildings()) {
		const double d = Distance(b.pos, f.pos);
		if (d >= nearest) continue;
		nearest = d;
		base = b.place;
	}
	if (f.kind == FacilityKind::Depot) base += " Depot";
	auto taken = [&world](const std::string &name) {
		return std::any_of(world.Facilities().begin(), world.Facilities().end(), [&name](const auto &p) { return p.second.name == name; });
	};
	std::string name = base;
	for (int i = 2; taken(name); i++) name = base + " " + std::to_string(i);
	return name;
}

FacilityPlan PlanFacility(const World &world, const FacilityDraft &draft, CompanyID company)
{
	FacilityPlan plan;
	const TrackSection *section = world.GetSection(draft.section);
	if (section == nullptr) {
		plan.error = "This must stand along a track.";
		plan.fix = "Point at a track that you built.";
		return plan;
	}
	const Alignment &a = section->alignment;
	const double half = rules::FACILITY_LENGTH / 2;
	constexpr double MARGIN = 6; // The train stops just before the end of the line.
	Facility &f = plan.facility;
	f.kind = draft.kind;
	f.owner = company;
	f.section = draft.section;
	f.side = draft.side < 0 ? -1 : 1;
	const bool fits = a.Length() >= rules::FACILITY_LENGTH + 2 * MARGIN;
	const double middle = fits ? std::clamp(draft.middle, half + MARGIN, a.Length() - half - MARGIN) : a.Length() / 2;
	f.from = middle - half;
	f.to = middle + half;
	const TrackPose centre = a.AtDistance(middle);
	f.pos = centre.pos.Flat() - LeftOf(FromHeading(centre.heading)) * (4.0 * f.side);
	f.heading = centre.heading;
	f.height = centre.pos.y;
	f.name = FacilityName(world, f);
	plan.total = f.kind == FacilityKind::Station ? rules::STATION_PRICE : rules::DEPOT_PRICE;

	if (section->owner != company) {
		plan.error = "This track belongs to another company.";
		plan.fix = "Build along your own track.";
		return plan;
	}
	if (!fits) {
		plan.error = "This track is too short.";
		plan.fix = "A platform takes " + std::to_string(static_cast<int>(rules::FACILITY_LENGTH + 2 * MARGIN)) + " m of track.";
		return plan;
	}
	double steepest = 0;
	std::vector<const Building *> near_buildings;
	for (const Building &b : world.Buildings()) {
		if (Distance(b.pos, f.pos) < rules::FACILITY_LENGTH + 40) near_buildings.push_back(&b);
	}
	for (double d = f.from; d <= f.to; d += 2) {
		const TrackPose p = a.AtDistance(d);
		if (StructureAt(section->spans, a.StationFromDistance(d)) != StructureType::Earth) {
			plan.error = "This stretch is on a bridge or in a tunnel.";
			plan.fix = "Move along the track to solid ground.";
			return plan;
		}
		steepest = std::max(steepest, std::abs(p.grade));
		if (std::abs(p.curvature) > 1 / rules::FACILITY_RADIUS) {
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
			if (!f.Blocks(p.Flat(), rules::TRACK_SPACING / 2) || std::abs(p.y - f.height) >= rules::TRACK_CLEARANCE) continue;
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
	if (steepest > rules::FACILITY_GRADE) {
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
	} else {
		plan.serves = "You can buy a train here.";
	}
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
	if (!world.CanPay(company, plan.total)) {
		plan.error = "There is not enough money for this.";
		plan.fix = "Wait for the next delivery.";
	}
	return plan;
}

std::string NewsText(const World &world, const NewsItem &item)
{
	const std::string company = item.company != 0 && item.company <= world.Companies().size() ? world.Companies()[item.company - 1].name : "";
	switch (item.type) {
		case NewsType::FirstTrain: return "Crowds cheer as the first train of " + company + " reaches " + item.place + "!";
		case NewsType::FirstDelivery: return company + " delivers its first " + GetCargoSpec(item.cargo).name + " to " + item.place + ".";
		case NewsType::MillStarts: return "The millstones turn again! Grain arrives at " + item.place + ".";
		case NewsType::MillStops: return "The millstones fall silent. There is no grain left at " + item.place + ".";
		case NewsType::FarmFull: return "The barns of " + item.place + " are full. The harvest waits for transport.";
		case NewsType::NoRoute: return "A train of " + company + " finds no way to " + item.place + ".";
		case NewsType::InDebt: return company + " has run out of money.";
		case NewsType::TownFounded: return company + " founds the new town of " + item.place + ".";
		case NewsType::RoadWorks: return "Traffic chaos in " + item.place + "! " + company + " pays for half a year of road works.";
		case NewsType::ExclusiveRights: return item.place + " signs with " + company + ": for one year, nobody else may carry its passengers and cargo.";
		default: return {};
	}
}

} // namespace rf
