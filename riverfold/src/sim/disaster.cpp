/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */



/** @file disaster.cpp Airships, UFOs, attacks on industries, and mines that sink. Adapted from OpenTTD's src/disaster_vehicle.cpp. */

#include "disaster.h"
#include "world.h"

#include <algorithm>

namespace rf {

constexpr double OUTSIDE = 9 * 16;            ///< How far from the map visitors come and go, in metres.
constexpr uint32_t ATTACK_STEPS = 61;         ///< From the first shot to the explosion.
constexpr uint32_t BURN_STEPS = 119;
constexpr double ATTACK_DISTANCE = 15 * 16;   ///< At which they start to shoot.
constexpr double TARGET_SIZE = 32;            ///< Half the side of an industry.
constexpr uint32_t UFO_PLACES = 6;            ///< That an UFO looks at before it chooses.
constexpr double LANDING_EFFECT = 12 * 16;    ///< Trains this close to a landing stop.
constexpr uint32_t LANDING_STOP = 519;        ///< Steps for which they stop.
constexpr uint32_t SUBMARINE_STEPS = 4800;
constexpr double SUBMARINE_DEPTH = 2;         ///< Water that it needs.

/** A place at random, a whole number of metres from the corner. */
Vec2 World::RandomPlace()
{
	const double x = this->RandomBelow(static_cast<uint32_t>(this->terrain.SizeX()));
	const double z = this->RandomBelow(static_cast<uint32_t>(this->terrain.SizeZ()));
	return {x, z};
}

/** Is there enough water for a submarine? */
static bool IsDeep(const World &world, Vec2 pos)
{
	if (!world.Ground().Contains(pos)) return false;
	const std::optional<double> water = world.GetLand().WaterAt(pos);
	return water.has_value() && *water - world.Ground().PeekHeightAt(pos) >= SUBMARINE_DEPTH;
}

/** Fly on, a bit further towards a height above the ground. */
static void Fly(const World &world, Visitor &v)
{
	constexpr double CLIMB = 0.5;
	v.pos = v.pos + FromHeading(v.heading) * rules::VISITOR_SPEED;
	const Terrain &ground = world.Ground();
	const Vec2 inside{std::clamp(v.pos.x, 0.0, ground.SizeX()), std::clamp(v.pos.z, 0.0, ground.SizeZ())};
	const double wanted = std::max(ground.PeekHeightAt(inside), World::WATER_LEVEL) + rules::VISITOR_HEIGHT;
	v.height += std::clamp(wanted - v.height, -CLIMB, CLIMB);
}

/** Turn towards the goal. @return True when it is there. */
static bool FlyToGoal(const World &world, Visitor &v, double close)
{
	constexpr double TURN = 0.15;
	const Vec2 rest = v.goal - v.pos;
	if (std::abs(rest.x) + std::abs(rest.z) < close) return true;
	v.heading = WrapAngle(v.heading + std::clamp(WrapAngle(Atan2(rest.z, rest.x) - v.heading), -TURN, TURN));
	Fly(world, v);
	return false;
}

/** News about a disaster at a place. */
void World::AddDisasterNews(NewsType type, std::string place, Vec2 pos)
{
	NewsItem item{this->tick, type, 0, std::move(place)};
	item.link = {NewsLinkKind::Place, 0, pos};
	this->AddNews(std::move(item));
}

/**
 * Take a stretch out of a track, unless a train is on it or needs it.
 * @param[in,out] id Track. Afterwards it is the part before the stretch, or INVALID_ID when there is none.
 */
bool World::DestroyTrack(SectionID &id, double from, double to)
{
	constexpr double SHORTEST = 4, SPACE = 8;
	const double length = this->sections.at(id).alignment.Length();
	if (from < SHORTEST) from = 0;
	if (to > length - SHORTEST) to = length;
	if (this->TrainHolding({{id, std::max(0.0, from - SPACE), std::min(length, to + SPACE)}}) != INVALID_ID) return false;
	for (auto &[train_id, t] : this->trains) {
		if (t.depot != INVALID_ID) continue;
		TrimRoute(t, 0);
		if (from == 0 && to == length && std::any_of(t.route.begin(), t.route.end(), [id](const RouteLeg &leg) { return leg.section == id; })) return false;
	}

	Edit edit;
	for (const auto &[signal_id, s] : this->signals) {
		if (s.section == id && s.at >= from && s.at <= to) edit.removed_signals.emplace(signal_id, s);
	}
	SectionID before = INVALID_ID, middle = id;
	if (from > 0) {
		TrackJoin cut{id, from};
		this->SplitSection(edit, cut, nullptr, this->next_id++);
		before = edit.splits.back().first;
		middle = edit.splits.back().second;
	}
	if (to < length) {
		TrackJoin cut{middle, to - from};
		this->SplitSection(edit, cut, nullptr, this->next_id++);
		middle = edit.splits.back().first;
	}
	if (edit.splits.empty()) {
		edit.removed.emplace(id, this->sections.at(id));
	} else {
		edit.added.erase(middle);
	}
	this->ApplyEdit(edit, true);
	id = before;
	return true;
}

/** Destroy the tracks on the ground in a box. Stations, depots, bridges, tunnels and the tracks of computers survive, as in OpenTTD. */
void World::DestroyTracks(Vec2 low, Vec2 high)
{
	constexpr double STEP = 2;
	for (SectionID id : this->SectionsNear(low, high)) {
		std::vector<std::pair<double, double>> parts;
		{
			const TrackSection &s = this->sections.at(id);
			if (this->GetCompany(s.owner).computer) continue;
			const double length = s.alignment.Length();
			bool open = false;
			for (double at = 0; at < length; at += STEP) {
				const double station = s.alignment.StationFromDistance(at);
				const Vec2 p = s.alignment.AtStation(station).pos.Flat();
				const bool hit = p.x >= low.x && p.z >= low.z && p.x <= high.x && p.z <= high.z && StructureAt(s.spans, station) == StructureType::Earth &&
					std::none_of(this->facilities.begin(), this->facilities.end(), [&](const auto &f) { return f.second.section == id && at > f.second.from - 2 * STEP && at < f.second.to + 2 * STEP; });
				if (hit && !open) parts.push_back({at, at});
				if (hit) parts.back().second = std::min(at + STEP, length);
				open = hit;
			}
		}
		/* From the end, so that the distances of the others stay right. */
		SectionID rest = id;
		for (auto part = parts.rbegin(); part != parts.rend() && rest != INVALID_ID; ++part) {
			if (part->second - part->first >= 2 * STEP) this->DestroyTrack(rest, part->first, part->second);
		}
	}
}

/** Destroy the tracks, houses and trees in a box. Industries, stations, roads and statues survive, as in OpenTTD. */
void World::DestroyGround(Vec2 low, Vec2 high)
{
	this->DestroyTracks(low, high);
	auto inside = [&](Vec2 p) { return p.x >= low.x && p.z >= low.z && p.x <= high.x && p.z <= high.z; };
	for (HouseID id : this->HousesNear(low, high)) {
		const House &house = this->houses.at(id);
		if (inside(house.pos) && GetHouseSpec(house.type).special != HouseSpec::Special::Statue) this->RemoveHouse(id);
	}
	constexpr double SIZE = Terrain::CHUNK_CELLS * Terrain::SPACING;
	for (int z = std::max(0, static_cast<int>(low.z / SIZE)); z <= std::min(this->terrain.ChunksZ() - 1, static_cast<int>(high.z / SIZE)); z++) {
		for (int x = std::max(0, static_cast<int>(low.x / SIZE)); x <= std::min(this->terrain.ChunksX() - 1, static_cast<int>(high.x / SIZE)); x++) {
			std::vector<TreeID> trees;
			this->ForTreesIn(static_cast<uint32_t>(z * this->terrain.BlocksX() + x), [&](TreeID id, const Tree &tree) {
				if (inside(tree.pos)) trees.push_back(id);
			});
			if (trees.empty()) continue;
			this->felled.insert(trees.begin(), trees.end());
			this->terrain.Touch(x * Terrain::CHUNK_CELLS + 32, z * Terrain::CHUNK_CELLS + 32);
		}
	}
	this->revision++;
}

/** An industry of a kind, chosen at random, or INVALID_ID. */
uint32_t World::PickVictim(IndustryKind kind)
{
	const uint32_t count = this->CountIndustries(kind);
	if (count == 0) return INVALID_ID;
	uint32_t skip = this->RandomBelow(count);
	for (uint32_t i = 0; i < this->industries.size(); i++) {
		if (!this->industries[i].closed && this->industries[i].kind == kind && skip-- == 0) return i;
	}
	return INVALID_ID;
}

/** The ground under a coal mine gives way, along a line of 30 tiles. */
void World::SinkMine()
{
	constexpr double LENGTH = 30 * 16, HALF_WIDTH = 8;
	const uint32_t victim = this->PickVictim(IndustryKind::CoalMine);
	if (victim == INVALID_ID) return;
	const Industry &mine = this->industries[victim];
	this->AddDisasterNews(NewsType::MineSinks, IndustryName(*this, mine), mine.pos);
	static const Vec2 directions[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
	const Vec2 end = mine.pos + directions[this->RandomBelow(4)] * LENGTH;
	const Vec2 side{HALF_WIDTH, HALF_WIDTH};
	this->DestroyGround(Vec2{std::min(mine.pos.x, end.x), std::min(mine.pos.z, end.z)} - side, Vec2{std::max(mine.pos.x, end.x), std::max(mine.pos.z, end.z)} + side);
}

/** Send one kind of visitor on its way. Nothing happens when there is nothing for it to do. */
void World::SendVisitor(VisitorKind kind)
{
	Visitor v;
	v.kind = kind;
	v.height = WATER_LEVEL + rules::VISITOR_HEIGHT;
	const Vec2 size{this->terrain.SizeX(), this->terrain.SizeZ()};
	switch (kind) {
		case VisitorKind::Airship:
		case VisitorKind::SmallUfo:
			v.pos = {this->RandomPlace().x, 0};
			v.heading = PI / 2;
			v.goal = size * 0.5;
			break;

		case VisitorKind::BigUfo:
			v.pos = {this->RandomPlace().x, size.z};
			v.heading = -PI / 2;
			v.goal = size * 0.5;
			break;

		case VisitorKind::Jet:
		case VisitorKind::Helicopter: {
			const bool jet = kind == VisitorKind::Jet;
			const uint32_t victim = this->PickVictim(jet ? IndustryKind::OilRefinery : IndustryKind::Factory);
			if (victim == INVALID_ID) return;
			v.pos = {jet ? size.x + OUTSIDE : -OUTSIDE, this->industries[victim].pos.z};
			v.heading = jet ? PI : 0;
			break;
		}

		case VisitorKind::SmallSubmarine:
		case VisitorKind::BigSubmarine: {
			const bool far_side = this->RandomBelow(2) == 1;
			v.pos = {this->RandomPlace().x, far_side ? size.z - 8 : 8};
			v.heading = far_side ? -PI / 2 : PI / 2;
			if (!IsDeep(*this, v.pos)) return;
			v.height = this->WaterHeight(v.pos);
			break;
		}

		default: return;
	}
	this->visitors.emplace(this->next_id++, v);
}

/** Let one of the disasters of this time happen. */
void World::StartDisaster()
{
	struct Period {
		VisitorKind kind; ///< VisitorKind::End for a mine that sinks.
		int first_year, last_year;
	};
	static const Period periods[] = {
		{VisitorKind::Airship, 1930, 1955},
		{VisitorKind::SmallUfo, 1940, 1970},
		{VisitorKind::Jet, 1960, 1990},
		{VisitorKind::Helicopter, 1970, 2000},
		{VisitorKind::BigUfo, 2000, 2100},
		{VisitorKind::SmallSubmarine, 1940, 1965},
		{VisitorKind::BigSubmarine, 1975, 2010},
		{VisitorKind::End, 1950, 1985},
	};
	const int year = this->Today().year;
	std::vector<VisitorKind> possible;
	for (const Period &p : periods) {
		if (year >= p.first_year && year < p.last_year) possible.push_back(p.kind);
	}
	if (possible.empty()) return;
	const VisitorKind kind = possible[this->RandomBelow(static_cast<uint32_t>(possible.size()))];
	if (kind == VisitorKind::End) {
		this->SinkMine();
	} else {
		this->SendVisitor(kind);
	}
}

void World::TickDisasterDay()
{
	if (!this->settings.disasters) return;
	const bool now = this->days_to_disaster == 1;
	if (this->days_to_disaster <= 1) {
		this->days_to_disaster = rules::DISASTER_DAYS + this->RandomBelow(rules::MORE_DISASTER_DAYS);
	} else {
		this->days_to_disaster--;
	}
	if (now) this->StartDisaster();
}

/** An industry is gone, so nobody can attack it any more. */
void World::ReleaseVisitors(uint32_t industry)
{
	for (auto &[id, v] : this->visitors) {
		if ((v.kind == VisitorKind::Jet || v.kind == VisitorKind::Helicopter) && v.stage != VisitorStage::Passing && v.target == industry) v.stage = VisitorStage::Leaving;
	}
}

/** A big UFO chooses a train in the open air, of a company that somebody plays. */
bool World::ChooseLandingPlace(Visitor &ufo)
{
	std::vector<Vec2> places;
	for (const auto &[id, t] : this->trains) {
		if (t.test || t.vehicles.empty() || this->GetCompany(t.owner).computer) continue;
		const std::vector<VehiclePose> poses = TrainPoses(*this, t);
		if (poses.empty()) continue;
		const Vec3 pos = poses.front().front.pos;
		if (!this->terrain.Contains(pos.Flat()) || this->terrain.PeekHeightAt(pos.Flat()) > pos.y + 3) continue; // In a tunnel.
		places.push_back(pos.Flat());
	}
	if (places.empty()) return false;
	ufo.goal = places[this->RandomBelow(static_cast<uint32_t>(places.size()))];
	ufo.stage = VisitorStage::Attacking;
	return true;
}

/** The big UFO stands on the ground. Trains stop, and somebody comes to help. */
void World::LandUfo(uint32_t id, Visitor &ufo)
{
	ufo.stage = VisitorStage::Landed;
	for (auto &[train_id, t] : this->trains) {
		if (t.test) continue;
		const std::vector<VehiclePose> poses = TrainPoses(*this, t);
		const bool close = std::any_of(poses.begin(), poses.end(), [&ufo](const VehiclePose &p) {
			const Vec2 rel = p.front.pos.Flat() - ufo.pos;
			return std::abs(rel.x) + std::abs(rel.z) <= LANDING_EFFECT;
		});
		if (close) t.life.broken_for = std::max(t.life.broken_for, LANDING_STOP);
	}
	this->AddDisasterNews(NewsType::UfoLands, NameOfPlace(*this, ufo.pos), ufo.pos);

	Visitor hunter;
	hunter.kind = VisitorKind::UfoHunter;
	hunter.pos = {-6 * 16, ufo.pos.z};
	hunter.height = ufo.height + rules::VISITOR_HEIGHT;
	hunter.target = id;
	this->visitors.emplace(this->next_id++, hunter);
}

/** Above an airport, the airship starts to burn. It flies a little further, and then it falls. */
void World::BurnAirship(Visitor &v)
{
	constexpr uint32_t BURNS = 41;
	if (v.stage == VisitorStage::Burning) {
		if (++v.age < BURNS) return;
		v.stage = VisitorStage::Landed;
		v.age = 0;
		return;
	}
	for (const auto &[id, f] : this->facilities) {
		if (!f.IsAirport() || DistanceToBox(v.pos, f.pos, f.heading, f.AsAirport().HalfSize()) > 0) continue;
		v.stage = VisitorStage::Burning;
		v.age = 0;
		v.target = id;
		this->AddDisasterNews(NewsType::AirshipCrash, f.name, f.pos);
		return;
	}
}

/** Its wreck closes the runway for half a year. @return False when it is gone. */
bool World::TickLostAirship(Visitor &v)
{
	constexpr uint32_t LIES = 7390;
	auto airport = this->facilities.find(v.target);
	const bool there = airport != this->facilities.end() && airport->second.IsAirport();
	v.height = std::max(this->terrain.HeightAt(v.pos), v.height - 0.5);
	if (++v.age <= LIES) {
		if (there) airport->second.blocks |= block::Airship | block::RunwayIn;
		return true;
	}
	if (there) airport->second.blocks &= ~(block::Airship | block::RunwayIn);
	return false;
}

/** The small UFO follows a bus or a truck, stops it, and comes down on it. @return False when it is gone. */
bool World::ChaseVehicle(Visitor &ufo)
{
	constexpr double CLOSE = 16, SINKING = 1.0;
	constexpr uint32_t STANDS_STILL = 140 * 100 / 185, EXPLODES = 50;
	auto it = this->road_vehicles.find(ufo.target);
	if (it == this->road_vehicles.end()) return false;
	RoadVehicle &v = it->second;
	const Vec3 place = PoseOf(*this, v).front;
	ufo.goal = place.Flat();
	const bool hidden = v.InDepot(), here = FlyToGoal(*this, ufo, CLOSE);
	if (!here) return true;
	if (!hidden && v.life.broken_for == 0) v.life.broken_for = STANDS_STILL;
	ufo.height = std::max(ufo.height - SINKING, place.y);
	if (ufo.height > place.y) return true;
	if (ufo.age++ == 0 && !hidden && v.wreck_ticks == 0) this->WreckRoadVehicle(ufo.target, v, NewsType::UfoHitsVehicle);
	return ufo.age <= EXPLODES;
}

/** @return False when it is gone. */
bool World::TickVisitor(uint32_t id, Visitor &v)
{
	const double size_x = this->terrain.SizeX(), size_z = this->terrain.SizeZ();
	switch (v.kind) {
		case VisitorKind::Airship:
			/* It is half as fast as the others. An airport is its end. */
			if (v.stage == VisitorStage::Landed) return this->TickLostAirship(v);
			if (this->tick % 2 == 0) Fly(*this, v);
			this->BurnAirship(v);
			return v.pos.z <= size_z + OUTSIDE;

		case VisitorKind::SmallUfo:
			if (v.stage != VisitorStage::Passing) return this->ChaseVehicle(v);
			if (!FlyToGoal(*this, v, 16)) return true;
			if (++v.age < UFO_PLACES) {
				v.goal = this->RandomPlace();
				return true;
			}
			/* Now it chases a bus or a truck. */
			if (this->road_vehicles.empty()) return false;
			v.target = std::next(this->road_vehicles.begin(), this->RandomBelow(static_cast<uint32_t>(this->road_vehicles.size())))->first;
			v.stage = VisitorStage::Attacking;
			v.age = 0;
			return this->road_vehicles.at(v.target).wreck_ticks == 0;

		case VisitorKind::Jet:
		case VisitorKind::Helicopter: {
			Fly(*this, v);
			const double ahead = v.kind == VisitorKind::Jet ? -1 : 1;
			v.age++;
			if (v.stage == VisitorStage::Passing) {
				const IndustryKind wanted = v.kind == VisitorKind::Jet ? IndustryKind::OilRefinery : IndustryKind::Factory;
				const Vec2 look = v.pos + Vec2{ahead * ATTACK_DISTANCE, 0};
				for (uint32_t i = 0; i < this->industries.size(); i++) {
					const Industry &industry = this->industries[i];
					if (industry.closed || industry.kind != wanted || std::abs(industry.pos.x - look.x) > TARGET_SIZE || std::abs(industry.pos.z - look.z) > TARGET_SIZE) continue;
					v.stage = VisitorStage::Attacking;
					v.target = i;
					v.age = 0;
					break;
				}
			} else if (v.stage == VisitorStage::Attacking && v.age >= ATTACK_STEPS) {
				/* The industry must be built up again. */
				Industry &industry = this->industries[v.target];
				industry.unfinished = Industry::BUILDING_PERIODS;
				v.stage = VisitorStage::Burning;
				v.age = 0;
				NewsItem item{this->tick, NewsType::IndustryAttacked, 0, IndustryName(*this, industry)};
				item.link = {NewsLinkKind::Industry, v.target, industry.pos};
				item.industry = industry.kind;
				this->AddNews(std::move(item));
			} else if (v.stage == VisitorStage::Burning && v.age >= BURN_STEPS) {
				v.stage = VisitorStage::Leaving;
			}
			return v.pos.x >= -OUTSIDE && v.pos.x <= size_x + OUTSIDE;
		}

		case VisitorKind::BigUfo:
			if (v.stage == VisitorStage::Passing) {
				if (!FlyToGoal(*this, v, 16)) return true;
				if (++v.age >= UFO_PLACES) return this->ChooseLandingPlace(v);
				v.goal = this->RandomPlace();
			} else if (v.stage == VisitorStage::Attacking) {
				if (!FlyToGoal(*this, v, 8)) return true;
				const double ground = this->terrain.PeekHeightAt(v.pos);
				v.height = std::max(ground, v.height - rules::VISITOR_SPEED);
				if (v.height <= ground) this->LandUfo(id, v);
			}
			return true;

		case VisitorKind::UfoHunter: {
			Fly(*this, v);
			if (v.stage != VisitorStage::Passing) return v.pos.x <= size_x + OUTSIDE;
			auto ufo = this->visitors.find(v.target);
			if (ufo == this->visitors.end()) {
				v.stage = VisitorStage::Leaving;
			} else if (v.pos.x >= ufo->second.pos.x - 16) {
				const Vec2 around{48, 48};
				this->DestroyGround(ufo->second.pos - around, ufo->second.pos + around);
				ufo->second.stage = VisitorStage::Leaving; // It is taken away after this step.
				v.stage = VisitorStage::Leaving;
			}
			return true;
		}

		case VisitorKind::SmallSubmarine:
		case VisitorKind::BigSubmarine: {
			if (++v.age > SUBMARINE_STEPS) return false;
			const Vec2 along = FromHeading(v.heading);
			if (IsDeep(*this, v.pos + along * 16) && this->RandomBelow(97) != 0) {
				v.pos = v.pos + along * (rules::VISITOR_SPEED / 2);
			} else {
				v.heading = WrapAngle(v.heading + (this->RandomBelow(2) == 0 ? PI / 2 : -PI / 2));
			}
			return true;
		}

		default: return false;
	}
}

void World::TickVisitors()
{
	if (this->visitors.empty()) return;
	std::vector<uint32_t> all;
	for (const auto &[id, v] : this->visitors) all.push_back(id);
	for (uint32_t id : all) {
		if (!this->TickVisitor(id, this->visitors.at(id))) this->visitors.erase(id);
	}
	std::erase_if(this->visitors, [](const auto &item) { return item.second.kind == VisitorKind::BigUfo && item.second.stage == VisitorStage::Leaving; });
}

} // namespace rf
