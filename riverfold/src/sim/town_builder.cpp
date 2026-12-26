/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_builder.cpp The growth of towns, after GrowTown() and TryBuildTownHouse() in OpenTTD's src/town_cmd.cpp. */

#include "town_builder.h"
#include "bridge.h"
#include "world.h"

#include <algorithm>

namespace rf {

/** Length of a step on the walk along the streets. A tile of OpenTTD. */
static constexpr double STEP = scale::METRES_PER_TILE;

TownBuilder::TownBuilder(World &world, TownID id) : world(world), id(id), town(world.towns.at(id)) {}

uint32_t TownBuilder::Pick(uint32_t count) { return static_cast<uint32_t>(static_cast<uint64_t>(this->world.Random()) * count >> 32); }
double TownBuilder::Between(double low, double high) { return low + (high - low) * (this->world.Random() / 4294967296.0); }

/** Smallest distance between streets that run beside each other. */
double TownBuilder::Spacing() const { return this->town.layout == TownLayout::Winding ? 44 : 56; }

/** Nobody builds along the streets of another town. */
bool TownBuilder::MayFollow(const Road &road) const { return road.owner != 0 || road.town == INVALID_ID || road.town == this->id; }

bool TownBuilder::Found(int size)
{
	this->founding = this->world.tick == 0;
	if (!this->BuildFirstStreet()) return false;
	/* A bigger town plans for more, so its zones are larger from the start. */
	this->town.houses += static_cast<uint32_t>(size);
	this->world.UpdateTownZones(this->town);
	this->may_build = true;
	for (int i = 0; i < size * 4; i++) this->Grow();
	this->may_build = false;
	this->town.houses -= static_cast<uint32_t>(size);
	this->world.UpdateTownZones(this->town);
	return true;
}

void TownBuilder::Expand(uint32_t amount)
{
	this->may_build = this->founding = true;
	if (amount != 0) {
		for (; amount > 0; amount--) {
			for (int tries = 0; tries < 25 && !this->Grow(); tries++) {}
		}
	} else {
		/* The more houses, the more it grows. */
		const uint32_t extra = this->Pick(this->town.houses / 10 + 1) + 3;
		this->town.houses += extra;
		this->world.UpdateTownZones(this->town);
		for (uint32_t i = 0; i < extra * 10; i++) this->Grow();
		this->town.houses -= extra;
	}
	this->world.UpdateTownZones(this->town);
	this->may_build = this->founding = false;
}

bool TownBuilder::BuildFirstStreet()
{
	const Terrain &ground = this->world.Ground();
	const Vec2 centre = this->town.centre;
	if (centre.x < 100 || centre.z < 100 || centre.x > ground.SizeX() - 100 || centre.z > ground.SizeZ() - 100) return false;
	const double turn = this->IsWinding() ? this->Between(0, PI) : 0;
	/* Along the contours first. */
	std::array<std::pair<double, double>, 6> headings;
	for (size_t i = 0; i < headings.size(); i++) {
		const double heading = turn + static_cast<double>(i) * PI / 6;
		const Vec2 d = FromHeading(heading) * 24;
		headings[i] = {std::abs(ground.HeightAt(centre + d) - ground.HeightAt(centre - d)), heading};
	}
	std::sort(headings.begin(), headings.end());
	for (const auto &[slope, heading] : headings) {
		const Vec2 d = FromHeading(heading) * 24;
		const double height = ground.HeightAt(centre) + rules::ROAD_DEPTH;
		auto level = [&](Vec2 p) { return std::clamp(ground.HeightAt(p) + rules::ROAD_DEPTH, height - 2.2, height + 2.2); };
		RoadDraft draft;
		draft.points = {{centre, height}, {centre + d, level(centre + d)}};
		if (!this->BuildStreet(draft)) continue;
		const RoadNetwork::Place place = this->world.Roads().Closest(centre, 4);
		const Road &road = *this->world.Roads().Get(place.road);
		this->town.heart = place.at < road.Length() / 2 ? road.start : road.end;
		draft.points = {{centre, height}, {centre - d, level(centre - d)}};
		draft.start.node = this->town.heart;
		this->BuildStreet(draft);
		return true;
	}
	return false;
}

bool TownBuilder::Grow()
{
	const RoadNetwork &roads = this->world.Roads();
	if (roads.GetNode(this->town.heart) == nullptr) {
		/* Somebody removed the middle of the town. */
		const RoadNetwork::Place place = roads.Closest(this->town.centre, 3 * STEP);
		if (place.road == INVALID_ID) return (this->may_build || this->world.settings.town_streets) && this->BuildFirstStreet();
		this->town.heart = roads.Get(place.road)->start;
	}
	static constexpr uint32_t NINTHS[] = {4, 2, 1, 1};
	int left = 10 + static_cast<int>(this->town.houses * NINTHS[static_cast<size_t>(this->town.layout)] / 9);

	RoadNodeID node = this->town.heart;
	RoadID arrival = INVALID_ID;
	while (left-- > 0) {
		const std::vector<RoadID> arms = roads.GetNode(node)->roads;
		const double ahead = WrapAngle(roads.Get(arrival != INVALID_ID ? arrival : arms[0])->HeadingFrom(node) + PI);
		if (this->GrowAt(node, ahead)) return true;
		if (arrival != INVALID_ID && arms.size() == 1) {
			/* A street here is longer than a tile, so first use some of the room beside it. */
			const double length = roads.Get(arrival)->Length();
			if (this->Chance(3, 4)) {
				/* One draw in each statement: compilers choose the order inside one themselves. */
				const int side = this->Chance(1, 2) ? 1 : -1;
				const double at = this->Between(0, length);
				if (this->TryHouse(arrival, at, side)) return true;
			}
			return this->Extend(node, ahead);
		}

		/* Walk on along a random street, but not back. */
		std::vector<RoadID> ways;
		for (RoadID arm : arms) {
			if (arm != arrival) ways.push_back(arm);
		}
		if (ways.empty()) return false;
		const RoadID way = ways[this->Pick(static_cast<uint32_t>(ways.size()))];
		const Road &road = *roads.Get(way);
		if (!this->MayFollow(road)) return false;
		const bool forward = road.start == node;
		const double length = road.Length();
		const RoadNodeID other = road.Other(node);
		for (double s = STEP / 2; s < length && left > 0; s += STEP, left--) {
			if (this->GrowBeside(way, forward ? s : length - s)) return true;
		}
		node = other;
		arrival = way;
	}
	return false;
}

/** Try the sides of a street. */
bool TownBuilder::GrowBeside(RoadID id, double at)
{
	const uint32_t dice = this->Pick(4);
	if (dice >= 2) return false; // There the street goes on.
	const int side = dice == 0 ? 1 : -1;
	const Road &road = *this->world.Roads().Get(id);
	if (road.StructureAt(at) != StructureType::Earth) return false;
	if (at >= 24 && road.Length() - at >= 24 && !this->Chance(6, 10)) {
		const TrackPose pose = road.At(at);
		const Outcome outcome = this->TryStreet({INVALID_ID, id, at}, pose.pos, pose.heading + side * PI / 2, false);
		if (outcome == Outcome::Built) return true;
		if (outcome == Outcome::Failed) return false;
	}
	return this->TryHouse(id, at, side);
}

/** Try to add an arm to a junction. */
bool TownBuilder::GrowAt(RoadNodeID id, double ahead)
{
	const double heading = ahead + this->Pick(4) * PI / 2;
	const RoadNode &node = *this->world.Roads().GetNode(id);
	if (node.roads.size() >= 4) return false;
	for (RoadID arm : node.roads) {
		if (std::abs(WrapAngle(this->world.Roads().Get(arm)->HeadingFrom(id) - heading)) < 1.0) return false;
	}
	if (node.roads.size() == 1 && std::abs(WrapAngle(heading - ahead)) < 1) return false; // Extend() does this.
	if (this->Chance(6, 10)) return false;
	return this->TryStreet({id}, {node.pos.x, node.height, node.pos.z}, heading, false) == Outcome::Built;
}

/** Continue a street at its end. */
bool TownBuilder::Extend(RoadNodeID id, double ahead)
{
	const RoadNode &node = *this->world.Roads().GetNode(id);
	return this->TryStreet({id}, {node.pos.x, node.height, node.pos.z}, ahead, true) == Outcome::Built;
}

/** Is a place on a new street far enough from the other streets? */
bool TownBuilder::HasRoom(const RoadEnd &start, Vec3 from, Vec2 p, double along, RoadID target) const
{
	const RoadNetwork &roads = this->world.Roads();
	const double spacing = this->Spacing();
	for (RoadID id : roads.Near(p - Vec2{spacing, spacing}, p + Vec2{spacing, spacing})) {
		if (id == target) continue;
		const Road &road = *roads.Get(id);
		const bool attached = id == start.road || (start.node != INVALID_ID && (road.start == start.node || road.end == start.node));
		const double wanted = std::min(spacing, attached ? 0.65 * along : std::max(0.65 * along, 18.0));
		const size_t steps = static_cast<size_t>(std::ceil(road.Length() / 8));
		for (size_t i = 0; i <= steps; i++) {
			const Vec2 q = road.At(road.Length() * static_cast<double>(i) / static_cast<double>(steps)).pos.Flat();
			if (Distance(q, p) < wanted && Distance(q, from.Flat()) > 1) return false;
		}
	}
	return true;
}

/** Build one block of a street, if there is a sensible route for it. */
TownBuilder::Outcome TownBuilder::TryStreet(const RoadEnd &start, Vec3 from, double heading, bool may_turn)
{
	if (!this->may_build && !this->world.settings.town_streets) return Outcome::NotAllowed;
	const Terrain &ground = this->world.Ground();
	const RoadNetwork &roads = this->world.Roads();
	const Vec2 origin = from.Flat();
	double length = this->town.layout == TownLayout::Grid2 ? 56 : this->town.layout == TownLayout::Grid3 ? 72 : this->Between(36, 72);
	double bend = 0;
	if (this->IsWinding()) {
		/* Follow the slope of the land, with some freedom. */
		const double freedom = this->town.layout == TownLayout::Winding ? 0.3 : 0.12;
		double best = 1e9, best_heading = heading;
		for (int i = -2; i <= 2; i++) {
			const double h = heading + freedom * i / 2;
			const Vec2 p = origin + FromHeading(h) * length;
			if (!ground.Contains(p)) continue;
			const double score = std::abs(ground.HeightAt(p) - ground.HeightAt(origin)) / length + this->Between(0, 0.06);
			if (score < best) {
				best = score;
				best_heading = h;
			}
		}
		heading = may_turn ? heading : best_heading; // The end of a street goes on smoothly, and bends later.
		bend = may_turn ? WrapAngle(best_heading - heading) * 1.6 : this->Between(-freedom, freedom);
		if (may_turn && this->Chance(1, 6)) {
			const int side = this->Chance(1, 2) ? 1 : -1;
			bend = side * this->Between(0.9, 1.4);
		}
	} else if (may_turn && this->Chance(1, 4)) {
		return Outcome::NotAllowed;
	}

	/* The route has two straight parts, and the road rounds the corner between them. */
	const Vec2 first = FromHeading(heading), second = FromHeading(heading + bend);
	const double corner = length * 0.45;
	auto point = [&](double d) { return d <= corner ? origin + first * d : origin + first * corner + second * (d - corner); };

	/* Look ahead for things in the way. */
	RoadNetwork::Place target;
	double tracks_until = 0;
	const double look = length + 0.6 * this->Spacing();
	for (double d = 14; d <= std::max(look, tracks_until + 26); d += 4) {
		const Vec2 p = point(d);
		if (p.x < 40 || p.z < 40 || p.x > ground.SizeX() - 40 || p.z > ground.SizeZ() - 40) return Outcome::NotAllowed;
		const uint32_t index = ground.Index(static_cast<int>(std::lround(p.x / Terrain::SPACING)), static_cast<int>(std::lround(p.z / Terrain::SPACING)));
		if (this->world.IsRiver(index)) {
			if (d < length + 10 && this->Chance(1, 2)) return this->TryBridge(start, from, heading, d);
			if (d < 50) return Outcome::NotAllowed;
			length = std::min(length, d - 14);
			break;
		}
		if (!this->world.IsLocked(index) || d < tracks_until) continue;

		target = roads.Closest(p, 9);
		if (target.road != INVALID_ID) {
			const Road &road = *roads.Get(target.road);
			if (d < 40 || !this->MayFollow(road)) return Outcome::NotAllowed;
			length = d;
			break;
		}
		bool track = false;
		for (SectionID id : this->world.SectionsNear(p, p)) {
			const Alignment &a = this->world.GetSection(id)->alignment;
			for (double s = 0; s <= a.HorizontalLength() && !track; s += 4) track = Distance(a.AtStation(s).pos.Flat(), p) < 9;
		}
		if (track && !this->world.settings.town_crossings) return Outcome::NotAllowed;
		if (track) {
			tracks_until = d + 18;
			length = std::max(length, d + 30);
			continue;
		}
		if (d > length + 8) break;
		if (d < 44) return Outcome::NotAllowed;
		length = d - 10;
		break;
	}

	for (double d = 20; d <= length; d += 12) {
		if (!this->HasRoom(start, from, point(d), target.road != INVALID_ID ? std::min(d, length - d + 14) : d, target.road)) return Outcome::NotAllowed;
	}

	RoadDraft draft;
	draft.start = start;
	draft.points.push_back({origin, from.y});
	Vec2 end = point(length);
	double end_height;
	if (target.road != INVALID_ID) {
		const Road &road = *roads.Get(target.road);
		/* Use a junction that is close. */
		double at = target.at;
		if (at < 30 && at <= road.Length() / 2) at = 0;
		if (road.Length() - at < 30) at = road.Length();
		draft.end = {INVALID_ID, target.road, at};
		const Vec3 pos = road.At(at).pos;
		end = pos.Flat();
		end_height = pos.y;
		if (std::abs(end_height - from.y) > 0.1 * length) return Outcome::Failed;
	} else {
		const double wanted = ground.HeightAt(end) + rules::ROAD_DEPTH;
		end_height = std::clamp(wanted, from.y - 0.09 * length, from.y + 0.09 * length);
		if (std::abs(end_height - wanted) > (this->Chance(1, 6) ? 5 : 2.5)) return wanted > end_height ? this->TryTunnel(start, from, heading) : Outcome::Failed;
	}
	if (std::abs(bend) > 0.02 && length > corner + 14) {
		const Vec2 middle = point(corner);
		const double share = corner / length, even = from.y + (end_height - from.y) * share;
		draft.points.push_back({middle, std::clamp(ground.HeightAt(middle) + rules::ROAD_DEPTH, even - 0.015 * length, even + 0.015 * length)});
	}
	draft.points.push_back({end, end_height});
	return this->BuildStreet(draft) ? Outcome::Built : target.road == INVALID_ID ? this->TryTunnel(start, from, heading) : Outcome::Failed;
}

/** Go through a hill that a street cannot climb. Adapted from GrowTownWithTunnel() in OpenTTD's src/town_cmd.cpp. */
TownBuilder::Outcome TownBuilder::TryTunnel(const RoadEnd &start, Vec3 from, double heading)
{
	constexpr double STEEP = 0.11, DEEP = 12;
	const Terrain &ground = this->world.Ground();
	const Vec2 origin = from.Flat(), dir = FromHeading(heading);
	/* A tunnel is a last resort for a big hill, so the land has to go up for four tiles. */
	for (int i = 1; i <= 4; i++) {
		const Vec2 p = origin + dir * (i * STEP);
		if (!ground.Contains(p) || ground.HeightAt(p) - ground.HeightAt(p - dir * STEP) < STEEP * STEP) return Outcome::Failed;
	}
	const double longest = (this->town.population / 1000 + 7) * STEP;
	double far = 0, top = 0;
	for (double d = 4 * STEP; d <= longest && far == 0; d += 4) {
		const Vec2 p = origin + dir * d;
		if (!ground.Contains(p + dir * 80) || this->world.IsRiver(p)) return Outcome::Failed;
		const double above = ground.HeightAt(p) - from.y;
		top = std::max(top, above);
		if (above < 3) far = d;
	}
	if (far == 0 || top < DEEP) return Outcome::Failed;
	const Vec2 end = origin + dir * (far + 24);
	const double land = ground.HeightAt(end) + rules::ROAD_DEPTH;
	if (this->world.IsRiver(end) || std::abs(land - from.y) > 5) return Outcome::Failed;
	RoadDraft draft;
	draft.start = start;
	draft.points = {{origin, from.y}, {end, land}};
	return this->BuildStreet(draft) ? Outcome::Built : Outcome::Failed;
}

/** Cross water that starts at a distance ahead. */
TownBuilder::Outcome TownBuilder::TryBridge(const RoadEnd &start, Vec3 from, double heading, double water)
{
	const Terrain &ground = this->world.Ground();
	const Vec2 origin = from.Flat(), dir = FromHeading(heading);
	/* Small towns do not build very long bridges. */
	const double longest = std::min(this->town.population / 1000 + 5, 11u) * STEP;
	double far = water;
	auto is_water = [&](double d) {
		const Vec2 p = origin + dir * d;
		return this->world.IsRiver(p) || this->world.IsRiver(p + LeftOf(dir) * 6) || this->world.IsRiver(p - LeftOf(dir) * 6);
	};
	while (is_water(far)) {
		far += 2;
		if (far - water > longest || !ground.Contains(origin + dir * (far + 60))) return Outcome::NotAllowed;
	}
	while (is_water(water)) {
		water -= 2;
		if (water < 16) return Outcome::NotAllowed;
	}
	/* One bridge is enough for this stretch of the river. */
	const Vec2 middle = origin + dir * ((water + far) / 2);
	const double around = (far - water) * 1.5 + 40;
	for (RoadID id : this->world.Roads().Near(middle - Vec2{around, around}, middle + Vec2{around, around})) {
		const Road &road = *this->world.Roads().Get(id);
		for (const StructureSpan &span : road.shape->spans) {
			if (span.type == StructureType::Bridge && span.from < road.to && span.to > road.from) return Outcome::NotAllowed;
		}
	}

	const double near_at = water - 6, far_at = far + 6, end_at = far + 40;
	const Vec2 near_bank = origin + dir * near_at, far_bank = origin + dir * far_at, end = origin + dir * end_at;
	const double height = std::max({ground.HeightAt(near_bank), ground.HeightAt(far_bank), this->world.WaterHeight(middle) + rules::WATER_CLEARANCE + 0.8}) + rules::ROAD_DEPTH;
	const double land = ground.HeightAt(end) + rules::ROAD_DEPTH;
	if (std::abs(height - from.y) > 0.11 * near_at || std::abs(land - height) > 0.11 * (end_at - far_at) + 2) return Outcome::NotAllowed;
	RoadDraft draft;
	draft.start = start;
	draft.points = {{origin, from.y}, {near_bank, height}, {far_bank, height}, {end, std::clamp(land, height - 0.11 * (end_at - far_at), height + 0.11 * (end_at - far_at))}};
	/* Any kind will do, except for the newest one. */
	std::vector<BridgeKind> kinds = BridgesFor(far_at - near_at, this->world.Today().year);
	std::erase(kinds, BridgeKind::CompositeTube);
	draft.bridge = kinds[this->Pick(static_cast<uint32_t>(kinds.size()))];
	return this->BuildStreet(draft) ? Outcome::Built : Outcome::Failed;
}

bool TownBuilder::BuildStreet(const RoadDraft &draft)
{
	const RoadPlan plan = PlanRoad(this->world, draft, 0);
	if (!plan.CanBuild()) return false;
	const World::Edit edit = this->world.PrepareRoad(plan, 0, this->id);
	for (const auto &[id, road] : edit.removed_roads) this->world.RemoveRoad(id);
	this->world.Reshape(edit.terrain, edit.trees);
	for (const auto &[id, road] : edit.added_roads) this->world.AddRoad(id, road);
	this->world.FollowRoads(edit.removed_roads, edit.added_roads);
	return true;
}

/* ---- Houses. ---- */

/** Is there a bridge above a place? */
bool TownBuilder::IsCovered(Vec2 pos, double reach) const
{
	const Vec2 low = pos - Vec2{reach, reach}, high = pos + Vec2{reach, reach};
	auto covers = [&](const std::vector<StructureSpan> &spans, const Alignment &a) {
		for (const StructureSpan &span : spans) {
			if (span.type != StructureType::Bridge) continue;
			for (double s = span.from; s <= span.to; s += 4) {
				if (Distance(a.AtStation(s).pos.Flat(), pos) < reach + 6) return true;
			}
		}
		return false;
	};
	for (RoadID id : this->world.Roads().Near(low, high)) {
		const RoadShape &shape = *this->world.Roads().Get(id)->shape;
		if (covers(shape.spans, shape.alignment)) return true;
	}
	for (SectionID id : this->world.SectionsNear(low, high)) {
		const TrackSection &section = *this->world.GetSection(id);
		if (covers(section.spans, section.alignment)) return true;
	}
	for (const auto &[id, f] : this->world.Facilities()) {
		if (Distance(f.pos, pos) < 100 && f.Blocks(pos, reach)) return true;
	}
	return false;
}

/** Try all kinds of building that fit in this part of the town, in random order. */
bool TownBuilder::TryHouse(RoadID id, double at, int side, int fixed_type, CompanyID owner)
{
	const Road road = *this->world.Roads().Get(id);
	const TrackPose pose = road.At(at);
	const Vec2 out = LeftOf(FromHeading(pose.heading)) * side;
	const Places places = FindPlaces(road, at);
	if (fixed_type >= 0) return this->PlaceHouse(static_cast<uint8_t>(fixed_type), places, side, owner);

	const TownZone zone = this->town.ZoneAt(pose.pos.Flat() + out * 14);
	std::array<uint8_t, 64> types;
	uint32_t count = 0;
	const uint32_t year = this->world.Year();
	const Land &land = this->world.GetLand();
	const uint8_t place = land.GetClimate() == Climate::Temperate ? TEMPERATE : land.GetClimate() == Climate::Tropic ? TROPIC : land.GetClimate() == Climate::Toyland ? TOYLAND : pose.pos.y > land.SnowLine() ? ON_SNOW : BELOW_SNOW;
	for (size_t i = 0; i < CountHouseSpecs(); i++) {
		const HouseSpec &spec = GetHouseSpec(static_cast<uint8_t>(i));
		if (!(spec.zones >> static_cast<uint8_t>(zone) & 1) || (spec.places & place) == 0 || year < spec.first_year || year > spec.last_year) continue;
		if (spec.special == HouseSpec::Special::Church && this->town.churches > 0) continue;
		if (spec.special == HouseSpec::Special::Stadium && this->town.stadiums > 0) continue;
		types[count++] = static_cast<uint8_t>(i);
	}
	for (bool first = true; count > 0; first = false) {
		const uint32_t i = this->Pick(count);
		const uint8_t type = types[i];
		types[i] = types[--count];
		/* Parks and statues are small, and would otherwise end up in every gap. */
		if (!first && GetHouseSpec(type).population == 0) continue;
		if (this->PlaceHouse(type, places, side, 0)) return true;
	}
	return false;
}

TownBuilder::Places TownBuilder::FindPlaces(const Road &road, double at)
{
	Places places;
	for (size_t i = 0; i < Places::SHIFTS.size(); i++) {
		const double s = at + Places::SHIFTS[i];
		if (s >= 0 && s <= road.Length() && road.StructureAt(s) == StructureType::Earth) places.poses[i] = road.At(s);
	}
	return places;
}

/** Try to fit a building beside a street. */
bool TownBuilder::PlaceHouse(uint8_t type, const Places &places, int side, CompanyID owner)
{
	const Terrain &ground = this->world.Ground();
	const HouseSpec &spec = GetHouseSpec(type);
	const double front = rules::ROAD_HALF_WIDTH + 2;
	for (const std::optional<TrackPose> &place : places.poses) {
		if (!place) continue;
		const TrackPose &pose = *place;
		const Vec2 pos = pose.pos.Flat() + LeftOf(FromHeading(pose.heading)) * (side * (front + spec.half_size.z));
		const double heading = WrapAngle(side > 0 ? pose.heading : pose.heading + PI);
		const double most = this->Chance(1, 6) ? 4.5 : 2.5; // Metres of earth to move.
		const double reach = Length(spec.half_size);
		if (pos.x < reach + 20 || pos.z < reach + 20 || pos.x > ground.SizeX() - reach - 20 || pos.z > ground.SizeZ() - reach - 20) continue;
		const bool free = ForSamplesInBox(ground, pos, heading, spec.half_size + Vec2{1, 1}, [&](int x, int z) {
			const uint32_t index = ground.Index(x, z);
			return !this->world.IsLocked(index) && !this->world.IsRiver(index) && std::abs(ground.SampleHeight(x, z) - pose.pos.y) <= most;
		});
		if (!free || this->IsCovered(pos, reach) || this->world.LandOwnerNear(pos, reach, 0) != 0) continue;

		/* Beside a road that goes down, the house stands a little lower, or it would hang in the air at one end. */
		double height = pose.pos.y;
		PadPlan pad = PlanPad(this->world, pos, heading, spec.half_size, height);
		if (pad.gap > 2 * rules::HOUSE_MAX_GAP) continue;
		if (pad.gap > rules::HOUSE_MAX_GAP / 2) {
			height -= pad.gap - rules::HOUSE_MAX_GAP / 2;
			pad = PlanPad(this->world, pos, heading, spec.half_size, height);
		}

		House house;
		house.town = this->id;
		house.type = type;
		house.variant = static_cast<uint8_t>(this->world.Random());
		house.owner = owner;
		house.pos = pos;
		house.heading = heading;
		house.height = height;
		house.stage = House::STAGES;
		house.built = this->world.tick;
		if (!this->founding) {
			house.stage = 0;
		} else if (this->Chance(1, 7)) {
			house.stage = static_cast<uint8_t>(this->Pick(4));
			house.progress = house.stage == House::STAGES ? 0 : static_cast<uint8_t>(this->Pick(4));
		}
		if (owner != 0) house.stage = House::STAGES;
		this->world.Reshape(pad.terrain, TreesNear(this->world, pos, heading, spec.half_size, 2.5));
		this->world.AddHouse(this->world.next_id++, house);
		return true;
	}
	return false;
}

bool TownBuilder::Rebuild(Vec2 pos)
{
	const RoadNetwork::Place place = this->world.Roads().Closest(pos, 40);
	if (place.road == INVALID_ID) return false;
	const TrackPose pose = this->world.Roads().Get(place.road)->At(place.at);
	return this->TryHouse(place.road, place.at, Cross(FromHeading(pose.heading), pos - pose.pos.Flat()) > 0 ? 1 : -1);
}

bool TownBuilder::BuildStatue(CompanyID company)
{
	/* An open place close to the middle is best. */
	const Vec2 centre = this->town.centre;
	struct Spot {
		double distance;
		RoadID road;
		double at;
	};
	std::vector<Spot> spots;
	const double reach = 4.5 * STEP;
	for (RoadID id : this->world.Roads().Near(centre - Vec2{reach, reach}, centre + Vec2{reach, reach})) {
		const Road &road = *this->world.Roads().Get(id);
		for (double at = 4; at < road.Length(); at += 8) {
			const double distance = Distance(road.At(at).pos.Flat(), centre);
			if (distance < reach) spots.push_back({distance, id, at});
		}
	}
	std::sort(spots.begin(), spots.end(), [](const Spot &a, const Spot &b) { return a.distance != b.distance ? a.distance < b.distance : a.road != b.road ? a.road < b.road : a.at < b.at; });
	for (const Spot &spot : spots) {
		for (int side : {1, -1}) {
			if (this->TryHouse(spot.road, spot.at, side, COMPANY_STATUE, company)) return true;
		}
	}
	/* Otherwise a building has to make room. */
	HouseID victim = INVALID_ID;
	double closest = reach;
	for (HouseID id : this->world.HousesNear(centre - Vec2{reach, reach}, centre + Vec2{reach, reach})) {
		const House &h = this->world.Houses().at(id);
		if (GetHouseSpec(h.type).special == HouseSpec::Special::Statue || Distance(h.pos, centre) >= closest) continue;
		victim = id;
		closest = Distance(h.pos, centre);
	}
	if (victim == INVALID_ID) return false;
	const House old = this->world.Houses().at(victim);
	const RoadNetwork::Place place = this->world.Roads().Closest(old.pos, 40);
	if (place.road == INVALID_ID) return false;
	const TrackPose pose = this->world.Roads().Get(place.road)->At(place.at);
	this->world.RemoveHouse(victim);
	if (this->TryHouse(place.road, place.at, Cross(FromHeading(pose.heading), old.pos - pose.pos.Flat()) > 0 ? 1 : -1, COMPANY_STATUE, company)) return true;
	this->world.AddHouse(victim, old);
	return false;
}

} // namespace rf
