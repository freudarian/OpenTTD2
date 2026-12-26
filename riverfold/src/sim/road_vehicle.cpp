/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/**
 * @file road_vehicle.cpp Buses and trucks: finding a way, driving, queueing and overtaking.
 * Adapted from OpenTTD's src/roadveh_cmd.cpp and src/pathfinder/yapf/yapf_road.cpp.
 */

#include "road_vehicle.h"
#include "bridge.h"
#include "world.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <utility>

namespace rf {

static constexpr double TICK_SECONDS = 1.0 / TICKS_PER_SECOND;
static constexpr double GRAVITY = 9.81;
static constexpr double SHARP_TURN = 0.35;    ///< Radians between two roads from which a junction is a bend.
static constexpr double TURN_RADIUS = 9;      ///< Metres, at a junction.
static constexpr double TURN_BACK_SPEED = 2.5; ///< m/s, at the end of a road.
static constexpr double AT_STOP = 1;          ///< Metres between the front of the first vehicle and the end of a stop.

/* ---- Traffic. ---- */

void RoadTraffic::Leave(TrainID vehicle, RoadLane lane)
{
	auto it = this->lanes.find(lane.Key());
	if (it == this->lanes.end()) return;
	auto found = std::find(it->second.begin(), it->second.end(), vehicle);
	if (found != it->second.end()) it->second.erase(found);
	if (it->second.empty()) this->lanes.erase(it);
}

const std::vector<TrainID> &RoadTraffic::On(RoadLane lane) const
{
	static const std::vector<TrainID> nobody;
	auto it = this->lanes.find(lane.Key());
	return it == this->lanes.end() ? nobody : it->second;
}

const std::vector<double> &RoadTraffic::Limits(const Road &road, RoadLane lane)
{
	std::vector<double> &speeds = this->limits[lane.road][lane.reversed ? 1 : 0];
	if (!speeds.empty()) return speeds;
	const double length = road.Length();
	const size_t steps = static_cast<size_t>(std::ceil(length / STEP));
	speeds.resize(steps + 1);
	for (size_t i = 0; i <= steps; i++) {
		const double along = std::min(length, STEP * static_cast<double>(i));
		const double at = lane.reversed ? length - along : along;
		speeds[i] = RoadCurveSpeed(road.At(at).curvature);
		if (const int bridge = BridgeSpeedAt(road.shape->spans, road.from + at); bridge != 0) speeds[i] = std::min(speeds[i], bridge / 3.6);
	}
	for (size_t i = steps; i-- > 0;) speeds[i] = std::min(speeds[i], std::sqrt(speeds[i + 1] * speeds[i + 1] + 2 * rules::ROAD_BRAKING * STEP));
	return speeds;
}

/* ---- Lanes. ---- */

static RoadNodeID EndOf(const Road &road, RoadLane lane) { return lane.reversed ? road.start : road.end; }
static RoadNodeID StartOf(const Road &road, RoadLane lane) { return lane.reversed ? road.end : road.start; }

/** Place on the centre line, with the direction and slope for someone who follows the lane. */
static TrackPose PoseOnLane(const Road &road, RoadLane lane, double at)
{
	TrackPose pose = road.At(lane.reversed ? road.Length() - at : at);
	if (lane.reversed) {
		pose.heading = WrapAngle(pose.heading + PI);
		pose.grade = -pose.grade;
		pose.curvature = -pose.curvature;
	}
	return pose;
}

/** Angle over which a vehicle turns from one lane into the next. */
static double TurnBetween(const Road &from, RoadLane lane, const Road &to, RoadLane next)
{
	return WrapAngle(PoseOnLane(to, next, 0).heading - PoseOnLane(from, lane, from.Length()).heading);
}

/** Speed at which a vehicle can go from one lane into the next. */
static double JunctionSpeed(const Road &from, RoadLane lane, const Road &to, RoadLane next)
{
	if (next == lane.Back()) return TURN_BACK_SPEED;
	const double turn = std::abs(TurnBetween(from, lane, to, next));
	return turn < SHARP_TURN ? 1e3 : RoadCurveSpeed(1 / (TURN_RADIUS * std::max(1.0, 1.6 / turn)));
}

double StopOnLane(const World &world, const Facility &facility, RoadLane lane)
{
	const double length = world.Roads().Get(lane.road)->Length();
	if (facility.kind == FacilityKind::RoadDepot) {
		const double middle = (facility.from + facility.to) / 2;
		return lane.reversed ? length - middle : middle;
	}
	return (lane.reversed ? length - facility.from : facility.to) - AT_STOP;
}

/* ---- Finding a way. ---- */

namespace {

/** Search over the lanes, with the penalties of YAPF. */
class PathFinder {
public:
	PathFinder(const World &world, const std::vector<FacilityID> &targets, bool tram) : world(world), roads(world.Roads()), tram(tram)
	{
		for (FacilityID id : targets) {
			const Facility &f = world.Facilities().at(id);
			if (!this->IsFor(*this->roads.Get(f.road))) continue;
			this->goals.emplace(f.road, id);
			this->goal_pos.push_back(f.pos);
		}
	}

	RoadPath Run(RoadLane lane, double at, bool both_ways)
	{
		RoadPath result;
		if (this->goals.empty()) return result;
		if (!both_ways || this->roads.Get(lane.road)->MayDrive(lane.reversed)) this->Start(lane, at);
		if (both_ways && this->roads.Get(lane.road)->MayDrive(!lane.reversed)) this->Start(lane.Back(), this->roads.Get(lane.road)->Length() - at);

		uint32_t closest = NOBODY;
		double closest_distance = 1e18;
		while (!this->open.empty()) {
			const Entry entry = this->open.top();
			this->open.pop();
			if (entry.goal != INVALID_ID) {
				result.found = true;
				result.target = entry.goal;
				result.cost = entry.estimate;
				this->Trace(result, entry.visit);
				return result;
			}
			Visit &visit = this->visits[entry.visit];
			if (visit.done || entry.estimate > visit.cost + visit.rest + 1e-9) continue;
			visit.done = true;
			if (visit.rest < closest_distance) {
				closest_distance = visit.rest;
				closest = entry.visit;
			}
			this->Follow(entry.visit);
		}
		if (closest != NOBODY) this->Trace(result, closest);
		return result;
	}

private:
	static constexpr uint32_t NOBODY = UINT32_MAX; ///< The parent of the first visit.
	static constexpr double PER_METRE = 100 / scale::METRES_PER_TILE;
	static constexpr double CURVE_PENALTY = 100;
	static constexpr double CLIMB_PENALTY = 180;     ///< For each metre. A tile that climbs costs 200 in OpenTTD.
	static constexpr double CROSSING_PENALTY = 300;
	static constexpr double STOP_PENALTY = 800;      ///< For driving through a stop.
	static constexpr double FULL_STOP_PENALTY = 800; ///< More, for a stop that is full of vehicles.
	static constexpr double TURN_BACK_PENALTY = 1e6; ///< Only when there is no other way.

	/** A lane that can be reached. Its cost is that of the whole lane. */
	struct Visit {
		RoadLane lane;
		uint32_t parent = NOBODY;
		double cost = 0;
		double rest = 0; ///< At least this much more to a target.
		bool done = false;
	};
	/** Something to look at next: a lane, or a target in the middle of a lane. */
	struct Entry {
		double estimate;
		uint32_t visit;
		FacilityID goal;

		bool operator<(const Entry &o) const
		{
			/* The best one is on top. The rest makes the order the same on each computer. */
			if (this->estimate != o.estimate) return this->estimate > o.estimate;
			if (this->goal != o.goal) return this->goal > o.goal;
			return this->visit > o.visit;
		}
	};

	const World &world;
	const RoadNetwork &roads;
	const bool tram;
	std::multimap<RoadID, FacilityID> goals;
	std::vector<Vec2> goal_pos;
	std::vector<Visit> visits;
	std::unordered_map<uint32_t, uint32_t> known; ///< Visit of each lane.
	std::priority_queue<Entry> open;

	double Rest(Vec2 pos) const
	{
		double nearest = 1e18;
		for (Vec2 p : this->goal_pos) nearest = std::min(nearest, Distance(pos, p));
		return nearest * PER_METRE;
	}

	bool IsFor(const Road &road) const { return !this->tram || road.tram; }

	/** Part of a stop that has vehicles on this side of the road, from 0 to 1. */
	double Occupied(const Road &road, RoadLane lane, const Facility &stop) const
	{
		const double from = lane.reversed ? road.Length() - stop.to : stop.from, to = lane.reversed ? road.Length() - stop.from : stop.to;
		double taken = 0;
		for (TrainID id : this->world.VehiclesOn(lane)) {
			const RoadVehicle &v = this->world.RoadVehicles().at(id);
			taken += std::max(0.0, std::min(v.at, to) - std::max(v.at - v.Spec().length, from));
		}
		return std::min(1.0, taken / (to - from));
	}

	/** Cost of a part of a lane, without the stop at its end. */
	double Cost(const Road &road, RoadLane lane, double from, double to, FacilityID goal) const
	{
		double cost = (to - from) * PER_METRE;
		cost += std::max(0.0, PoseOnLane(road, lane, to).pos.y - PoseOnLane(road, lane, from).pos.y) * CLIMB_PENALTY;
		const double low = lane.reversed ? road.Length() - to : from, high = lane.reversed ? road.Length() - from : to;
		const auto &crossings = this->roads.Crossings();
		for (auto it = std::lower_bound(crossings.begin(), crossings.end(), lane.road, [](const LevelCrossing &c, RoadID r) { return c.road < r; }); it != crossings.end() && it->road == lane.road; ++it) {
			if (it->road_at > low && it->road_at < high) cost += CROSSING_PENALTY;
		}
		for (auto [it, end] = this->world.RoadFacilitiesOn(lane.road); it != end; ++it) {
			const Facility &f = this->world.Facilities().at(it->second);
			if (!f.TakesCargo() || f.from >= high || f.to <= low) continue;
			if (it->second != goal) cost += STOP_PENALTY;
			cost += FULL_STOP_PENALTY * this->Occupied(road, lane, f);
		}
		return cost;
	}

	void Enter(RoadLane lane, double at, uint32_t parent, double before)
	{
		const Road &road = *this->roads.Get(lane.road);
		for (auto [it, end] = this->goals.equal_range(lane.road); it != end; ++it) {
			const double stop = StopOnLane(this->world, this->world.Facilities().at(it->second), lane);
			if (stop < at - 0.01) continue;
			/* The visit of a target on the first lane is the lane itself. */
			this->visits.push_back({lane, parent, before, 0, true});
			this->open.push({before + this->Cost(road, lane, at, std::max(at, stop), it->second), static_cast<uint32_t>(this->visits.size() - 1), it->second});
		}
		const double cost = before + this->Cost(road, lane, at, road.Length(), INVALID_ID);
		auto [known_as, is_new] = this->known.emplace(lane.Key(), static_cast<uint32_t>(this->visits.size()));
		if (is_new) {
			this->visits.push_back({lane, parent, cost, this->Rest(this->roads.GetNode(EndOf(road, lane))->pos)});
		} else {
			Visit &visit = this->visits[known_as->second];
			if (visit.done || cost >= visit.cost) return;
			visit.cost = cost;
			visit.parent = parent;
		}
		const Visit &visit = this->visits[known_as->second];
		this->open.push({visit.cost + visit.rest, known_as->second, INVALID_ID});
	}

	void Start(RoadLane lane, double at) { this->Enter(lane, at, NOBODY, 0); }

	void Follow(uint32_t index)
	{
		const Visit from = this->visits[index];
		const Road &road = *this->roads.Get(from.lane.road);
		const RoadNodeID node = EndOf(road, from.lane);
		const std::vector<RoadID> &arms = this->roads.GetNode(node)->roads;
		/* At a dead end, a vehicle turns around on a one-way road too. */
		const bool dead_end = std::none_of(arms.begin(), arms.end(), [&](RoadID id) {
			const Road &next = *this->roads.Get(id);
			return !this->world.HasRoadWorks(id) && (!this->tram || id != from.lane.road) && this->IsFor(next) && ((next.start == node && next.MayDrive(false)) || (next.end == node && next.MayDrive(true)));
		});
		for (RoadID id : arms) {
			if (this->world.HasRoadWorks(id)) continue;
			const Road &next = *this->roads.Get(id);
			if (!this->IsFor(next)) continue;
			for (bool reversed : {false, true}) {
				const RoadLane lane{id, reversed};
				if (StartOf(next, lane) != node || (!next.MayDrive(reversed) && !(dead_end && lane == from.lane.Back()))) continue;
				double cost = from.cost;
				if (lane == from.lane.Back()) {
					/* A tram only turns around where its tracks end. */
					if (this->tram && !dead_end) continue;
					if (arms.size() > 1 && !this->tram) cost += TURN_BACK_PENALTY;
				} else if (std::abs(TurnBetween(road, from.lane, next, lane)) > SHARP_TURN) {
					cost += CURVE_PENALTY;
				}
				this->Enter(lane, 0, index, cost);
			}
		}
	}

	void Trace(RoadPath &path, uint32_t visit) const
	{
		for (; visit != NOBODY; visit = this->visits[visit].parent) path.lanes.push_back(this->visits[visit].lane);
		std::reverse(path.lanes.begin(), path.lanes.end());
		path.reversed = path.lanes[0].reversed;
		path.lanes.erase(path.lanes.begin());
	}
};

} // namespace

RoadPath FindRoadPath(const World &world, RoadLane lane, double at, const std::vector<FacilityID> &targets, bool both_ways, bool tram)
{
	RoadPath path = PathFinder(world, targets, tram).Run(lane, at, both_ways);
	if (!both_ways) path.reversed = lane.reversed;
	return path;
}

/* ---- Pictures. ---- */

/** Middle of the lane of a vehicle, with its way around the next and the last corner. */
static Vec3 PointBehind(const World &world, const RoadVehicle &v, double back)
{
	/* All lanes around the vehicle, in the order in which it drives over them. */
	std::vector<RoadLane> lanes(v.behind.rbegin(), v.behind.rend());
	size_t index = lanes.size();
	lanes.push_back(v.lane);
	if (!v.path.empty()) lanes.push_back(v.path[0]);
	auto road = [&](size_t i) -> const Road & { return *world.Roads().Get(lanes[i].road); };
	double at = v.at - back;
	while (at < 0 && index > 0) at += road(--index).Length();
	at = std::max(at, 0.0);

	const double offset = rules::ROAD_LANE * (1 - 2 * v.side) * (world.Settings().drive_left ? -1 : 1);
	auto beside = [&](size_t i, double s) {
		const TrackPose pose = PoseOnLane(road(i), lanes[i], std::clamp(s, 0.0, road(i).Length()));
		const Vec2 right = LeftOf(FromHeading(pose.heading)) * -offset;
		return Vec3{pose.pos.x + right.x, pose.pos.y, pose.pos.z + right.z};
	};
	auto turn = [&](size_t i, double s) {
		/* From lane i into the next one, with s from -reach to reach. */
		const double reach = std::min({rules::ROAD_TURN_REACH, road(i).Length() / 2, road(i + 1).Length() / 2});
		const Vec3 a = beside(i, road(i).Length() - reach), d = beside(i + 1, reach);
		const Vec2 out = FromHeading(PoseOnLane(road(i), lanes[i], road(i).Length() - reach).heading), in = FromHeading(PoseOnLane(road(i + 1), lanes[i + 1], reach).heading);
		const double pull = lanes[i + 1] == lanes[i].Back() ? reach * 1.3 : reach * 2 / 3; // On a straight road this is exactly the straight line.
		const Vec3 b{a.x + out.x * pull, a.y, a.z + out.z * pull}, c{d.x - in.x * pull, d.y, d.z - in.z * pull};
		const double t = std::clamp((s + reach) / (2 * reach), 0.0, 1.0), u = 1 - t;
		return a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
	};
	auto reach = [&](size_t i) { return std::min({rules::ROAD_TURN_REACH, road(i).Length() / 2, road(i + 1).Length() / 2}); };
	if (index > 0 && at < reach(index - 1)) return turn(index - 1, at);
	if (index + 1 < lanes.size() && at > road(index).Length() - reach(index)) return turn(index, at - road(index).Length());
	return beside(index, at);
}

/** Place of a part, with its front at a distance behind that of the vehicle. */
static RoadVehiclePose PoseOfPart(const World &world, const RoadVehicle &v, double before)
{
	const VehicleSpec &spec = v.Spec();
	const double overhang = before + (spec.length / spec.parts - spec.bogie_spacing) / 2;
	RoadVehiclePose pose;
	pose.visible = !v.InDepot();
	if (v.depot == INVALID_ID) {
		pose.front = PointBehind(world, v, overhang);
		pose.rear = PointBehind(world, v, overhang + spec.bogie_spacing);
		return pose;
	}
	/* Between the road and the shed: a curve that starts along the lane and ends straight into the door. */
	const Facility &depot = world.Facilities().at(v.depot);
	const Road &road = *world.Roads().Get(v.lane.road);
	const TrackPose on_road = PoseOnLane(road, v.lane, std::clamp(v.at, 0.0, road.Length()));
	const Vec2 along = FromHeading(on_road.heading), lane = on_road.pos.Flat() - LeftOf(along) * (world.Settings().drive_left ? -rules::ROAD_LANE : rules::ROAD_LANE);
	const Vec2 to_shed = depot.pos - on_road.pos.Flat(), into = to_shed * (1 / std::max(Length(to_shed), 0.1));
	const Vec2 a = lane, d = depot.pos + into * (spec.length / 2);
	auto point = [&](double t) {
		if (t < 0) return a + along * (t * Distance(a, d));
		const double u = 1 - t;
		const Vec2 b = a + along * 4, c = on_road.pos.Flat() + into * 2;
		return a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
	};
	const double t = static_cast<double>(v.door) / rules::DEPOT_DOOR_TICKS, whole = std::max(Distance(a, d), 1.0);
	const Vec2 front = point(t - overhang / whole), rear = point(t - (overhang + spec.bogie_spacing) / whole);
	pose.front = {front.x, on_road.pos.y, front.z};
	pose.rear = {rear.x, on_road.pos.y, rear.z};
	return pose;
}

RoadVehiclePose PoseOf(const World &world, const RoadVehicle &v) { return PoseOfPart(world, v, 0); }

std::vector<RoadVehiclePose> PartsOf(const World &world, const RoadVehicle &v)
{
	std::vector<RoadVehiclePose> parts;
	const VehicleSpec &spec = v.Spec();
	for (uint8_t i = 0; i < spec.parts; i++) parts.push_back(PoseOfPart(world, v, spec.length / spec.parts * i));
	return parts;
}

std::string DescribeRoadVehicle(const World &world, const RoadVehicle &v)
{
	auto place = [&world](FacilityID id) -> std::string {
		auto it = world.Facilities().find(id);
		return it == world.Facilities().end() ? "a stop that is gone" : it->second.name;
	};
	const std::string next = v.current_order < v.orders.size() ? place(v.orders[v.current_order].station) : "";
	switch (v.status) {
		case TrainStatus::Running:
		case TrainStatus::Braking: return v.to_depot ? "On its way to the depot." : "On its way to " + next + ".";
		case TrainStatus::Loading: return "Loads at " + place(v.at_station) + ".";
		case TrainStatus::Unloading: return "Unloads at " + place(v.at_station) + ".";
		case TrainStatus::WaitingForCargo: return "Waits at " + place(v.at_station) + " for a full load.";
		case TrainStatus::WaitingForRoom: return "Waits, because the stores are full.";
		case TrainStatus::NoOrders: return "Needs orders for at least two stops.";
		case TrainStatus::NoRoute: return "Is lost. No road leads to " + (v.to_depot ? "a depot" : next) + ".";
		case TrainStatus::InQueue: return "Waits behind other vehicles.";
		case TrainStatus::AtCrossing: return "Waits for a train to pass.";
		case TrainStatus::InDepot: return "Stands in the depot. Press Go to start it.";
		case TrainStatus::Wrecked: return "Was hit by a train.";
		default: return "Stands still. Press Go to start it.";
	}
}

/* ---- Driving. ---- */

/** Distance from the start of a lane to the front of a vehicle that has some part on it. */
static double FrontOnLane(const World &world, const RoadVehicle &v, RoadLane lane)
{
	double front = v.at;
	if (v.lane == lane) return front;
	for (RoadLane l : v.behind) {
		front += world.Roads().Get(l.road)->Length();
		if (l == lane) return front;
	}
	return -1e9;
}

/** Leave the lanes that the vehicle no longer stands on. */
void World::TrimRoadVehicle(TrainID id, RoadVehicle &v)
{
	double covered = v.at;
	size_t keep = 0;
	while (keep < v.behind.size() && covered < v.Spec().length + rules::ROAD_TURN_REACH) covered += this->roads.Get(v.behind[keep++].road)->Length();
	while (v.behind.size() > keep) {
		this->traffic.Leave(id, v.behind.back());
		v.behind.pop_back();
	}
}

/** Put a vehicle on the lists of the lanes that it stands on. */
void World::EnterTraffic(TrainID id, const RoadVehicle &v)
{
	if (v.InDepot()) return;
	this->traffic.Enter(id, v.lane);
	for (RoadLane l : v.behind) this->traffic.Enter(id, l);
}

void World::LeaveTraffic(TrainID id, const RoadVehicle &v)
{
	this->traffic.Leave(id, v.lane);
	for (RoadLane l : v.behind) this->traffic.Leave(id, l);
}

/** Work out which level crossings are closed, and wreck vehicles that a train hits. */
void World::TickCrossings()
{
	const std::vector<LevelCrossing> &crossings = this->roads.Crossings();
	this->crossing_states.assign(crossings.size(), CrossingState::Open);
	if (crossings.empty()) return;
	std::multimap<SectionID, size_t> on_section;
	for (size_t i = 0; i < crossings.size(); i++) on_section.emplace(crossings[i].section, i);
	for (const auto &[id, t] : this->trains) {
		if (t.depot != INVALID_ID) continue;
		const double tail = t.position - t.Length(), warning = t.speed * rules::CROSSING_WARNING + (t.speed > 0 ? 15 : 2);
		const double from = tail - (t.direction < 0 ? warning : 2), to = t.position + (t.direction > 0 ? warning : 2);
		for (const RouteLeg &leg : t.route) {
			if (leg.start > to || leg.start + leg.length < from) continue;
			for (auto [it, end] = on_section.equal_range(leg.section); it != end; ++it) {
				const LevelCrossing &c = crossings[it->second];
				const double along = this->sections.at(c.section).alignment.DistanceFromStation(c.section_at);
				const double at = leg.start + (leg.reversed ? leg.length - along : along);
				if (at < from || at > to) continue;
				const bool on_it = at > tail - 1 && at < t.position + 1;
				this->crossing_states[it->second] = std::max(this->crossing_states[it->second], on_it ? CrossingState::Train : CrossingState::Closed);
				if (!on_it || t.speed == 0) continue;
				for (bool reversed : {false, true}) {
					const RoadLane lane{c.road, reversed};
					const double place = reversed ? this->roads.Get(c.road)->Length() - c.road_at : c.road_at;
					for (TrainID vehicle : this->traffic.On(lane)) {
						RoadVehicle &v = this->road_vehicles.at(vehicle);
						const double front = FrontOnLane(*this, v, lane);
						if (v.wreck_ticks == 0 && front > place - 1.5 && front - v.Spec().length < place + 1.5) this->WreckRoadVehicle(vehicle, v, NewsType::RoadVehicleHit);
					}
				}
			}
		}
	}
}

void World::WreckRoadVehicle(TrainID id, RoadVehicle &v, NewsType cause)
{
	/* The driver counts too. */
	const uint32_t people = 1 + (v.vehicles[0].cargo_type == CargoType::Passengers ? v.Amount() : 0);
	for (Vehicle &part : v.vehicles) {
		for (const CargoPacket &p : part.cargo) this->wasted[p.cargo] += p.amount;
		part.cargo.clear();
	}
	v.wreck_ticks = 1;
	v.speed = 0;
	v.status = TrainStatus::Wrecked;
	v.at_station = INVALID_ID;
	NewsItem item{this->tick, cause, v.owner, v.name};
	item.value = static_cast<int32_t>(people);
	const Vec3 pos = PoseOf(*this, v).front;
	item.link = {NewsLinkKind::Place, id, pos.Flat()};
	this->AddNews(std::move(item));
	if (cause == NewsType::RoadVehicleHit) this->ChangeStationRatings(pos.Flat(), v.owner, -160, 22);
}

/** Take a vehicle out of the game. */
void World::RemoveRoadVehicle(TrainID id)
{
	RoadVehicle &v = this->road_vehicles.at(id);
	this->PayDelivery(v);
	for (const Vehicle &part : v.vehicles) {
		for (const CargoPacket &p : part.cargo) this->wasted[p.cargo] += p.amount;
	}
	this->LeaveTraffic(id, v);
	this->train_results.erase(id);
	this->DeleteNewsAbout(NewsLinkKind::RoadVehicle, id);
	this->road_vehicles.erase(id);
}

/** Room in front of a vehicle until the one ahead, at most as far as it needs to see. */
double World::RoomAhead(TrainID id, const RoadVehicle &v, double sight, TrainID &leader) const
{
	double room = 1e9, offset = -v.at;
	leader = INVALID_ID;
	for (size_t i = 0; i <= v.path.size() && offset < sight; i++) {
		const RoadLane lane = i == 0 ? v.lane : v.path[i - 1];
		for (TrainID other : this->traffic.On(lane)) {
			if (other == id) continue;
			const RoadVehicle &u = this->road_vehicles.at(other);
			if (u.overtaking) continue;
			const double front = FrontOnLane(*this, u, lane) + offset;
			/* Of two at the same place, the older one goes first. */
			if (i == 0 && (front < 0 || (front == 0 && other > id))) continue;
			const double gap = front - u.Spec().length;
			if (gap < room) {
				room = gap;
				leader = other;
			}
		}
		if (leader != INVALID_ID) break;
		offset += this->roads.Get(lane.road)->Length();
	}
	return room;
}

/** Must a vehicle let others pass before it drives over the junction at the end of its lane? */
bool World::GivesWay(TrainID id, const RoadVehicle &v) const
{
	const Road &road = *this->roads.Get(v.lane.road);
	const RoadNode &node = *this->roads.GetNode(EndOf(road, v.lane));
	if (node.roads.size() < 3) return false;
	const double heading = PoseOnLane(road, v.lane, road.Length()).heading;
	for (RoadID arm : node.roads) {
		const Road &other = *this->roads.Get(arm);
		for (bool reversed : {false, true}) {
			const RoadLane out{arm, reversed};
			if (StartOf(other, out) != EndOf(road, v.lane)) continue;
			for (TrainID crossing : this->traffic.On(out)) {
				const RoadVehicle &u = this->road_vehicles.at(crossing);
				if (crossing == id || u.lane != out || u.behind.empty() || u.behind[0] == v.lane || u.at - u.Spec().length > 2) continue;
				/* Vehicles in opposite directions can pass each other. */
				const Road &before = *this->roads.Get(u.behind[0].road);
				if (!v.path.empty() && v.path[0] != out && std::abs(Sin(PoseOnLane(before, u.behind[0], before.Length()).heading - heading)) < 0.5) continue;
				return true;
			}
		}
	}
	return false;
}

/** Start to overtake the vehicle ahead, if the road is free for long enough. */
void World::TryOvertake(TrainID id, RoadVehicle &v, TrainID leader, double room, double top)
{
	const RoadVehicle &u = this->road_vehicles.at(leader);
	if (v.IsTram() || v.Spec().parts > 1) return;
	if (u.lane != v.lane || room > 25 || u.at_station != INVALID_ID || u.depot != INVALID_ID || u.overtaking || u.status == TrainStatus::AtCrossing) return;
	const Road &road = *this->roads.Get(v.lane.road);
	const double their_speed = u.speed == 0 ? 0 : std::max(u.speed, u.Spec().top_speed / 3.6);
	if (their_speed >= top - 1) return;
	const double length = v.Spec().length, seconds = (std::max(room, 0.0) + u.Spec().length + length + 8) / (top - their_speed) + 3;
	if (seconds > 15) return;
	const double run = seconds * top, end = road.Length();
	constexpr double ONCOMING_SPEED = 20;
	if (v.at < length || v.at + run + seconds * ONCOMING_SPEED / 2 > end) return;
	/* No stop or level crossing on the way, and nobody else on either lane. */
	const double low = v.lane.reversed ? end - v.at - run : v.at - length, high = v.lane.reversed ? end - v.at + length : v.at + run;
	if (RoadFacilityAt(*this, v.lane.road, low, high) != INVALID_ID) return;
	for (const LevelCrossing &c : this->roads.Crossings()) {
		if (c.road == v.lane.road && c.road_at > low && c.road_at < high) return;
	}
	for (TrainID other : this->traffic.On(v.lane)) {
		const double front = FrontOnLane(*this, this->road_vehicles.at(other), v.lane);
		if (other != id && other != leader && front > v.at - length && front - 12 < v.at + run + 15) return;
	}
	for (TrainID other : this->traffic.On(v.lane.Back())) {
		const RoadVehicle &w = this->road_vehicles.at(other);
		const double front = end - FrontOnLane(*this, w, v.lane.Back());
		if (front + w.Spec().length > v.at - length && front - w.Spec().top_speed / 3.6 * seconds < v.at + run) return;
	}
	v.overtaking = true;
	v.overtake_ticks = 0;
}

/** Go back to the own lane when the other vehicles are passed. */
void World::TickOvertaking(TrainID id, RoadVehicle &v)
{
	constexpr double STEP = 1.0 / 30;
	if (v.overtaking) {
		v.overtake_ticks++;
		const double length = v.Spec().length;
		bool beside = false, no_room = false;
		for (TrainID other : this->traffic.On(v.lane)) {
			const RoadVehicle &u = this->road_vehicles.at(other);
			const double front = FrontOnLane(*this, u, v.lane);
			if (other == id) continue;
			if (front > v.at - length - 4 && front - u.Spec().length < v.at + 27) beside = true;
			if (front > v.at - length - 1 && front - u.Spec().length < v.at + 1) no_room = true;
		}
		if (!beside) {
			v.overtaking = false;
		} else if (v.overtake_ticks > 400 || v.at > this->roads.Get(v.lane.road)->Length() - 15) {
			/* It takes too long. Slow down until there is room in the own lane. */
			if (no_room) {
				v.speed = std::max(0.0, v.speed - 2 * rules::ROAD_FULL_BRAKING * TICK_SECONDS);
			} else {
				v.overtaking = false;
			}
		}
	}
	v.side = std::clamp(v.side + (v.overtaking ? STEP : -STEP), 0.0, 1.0);
}

/** Plan the way to a target, a few roads ahead. */
void World::PlanRoadVehicle(RoadVehicle &v, const std::vector<FacilityID> &targets)
{
	const RoadPath path = FindRoadPath(*this, v.lane, v.at, targets, false, v.IsTram());
	const bool was_lost = std::exchange(v.lost, !path.found);
	v.target = path.found ? path.target : targets.empty() ? INVALID_ID : targets[0];
	v.path.assign(path.lanes.begin(), path.lanes.begin() + static_cast<ptrdiff_t>(std::min(path.lanes.size(), rules::ROAD_PATH)));
	if (!v.lost || was_lost || v.target == INVALID_ID) return;
	this->AddNews(NewsType::NoRoute, v.owner, this->facilities.at(v.target).name);
	this->LinkNews(v, v.target);
}

/** Distance along the planned way to the target, if it is in sight. */
static std::optional<double> WayToTarget(const World &world, const RoadVehicle &v)
{
	auto it = world.Facilities().find(v.target);
	if (it == world.Facilities().end() || v.lost) return std::nullopt;
	double offset = -v.at;
	for (size_t i = 0; i <= v.path.size(); i++) {
		const RoadLane lane = i == 0 ? v.lane : v.path[i - 1];
		if (it->second.road == lane.road) {
			const double stop = offset + StopOnLane(world, it->second, lane);
			if (stop > -0.05) return std::max(0.0, stop);
		}
		offset += world.Roads().Get(lane.road)->Length();
	}
	return std::nullopt;
}

/** The next stop of the company before the target, where a vehicle can call on its way, and the distance to it. */
static std::optional<std::pair<FacilityID, double>> StopOnTheWay(const World &world, const RoadVehicle &v, double sight)
{
	std::optional<std::pair<FacilityID, double>> best;
	auto station_of = [&world](FacilityID id) {
		auto it = world.Facilities().find(id);
		return it == world.Facilities().end() || it->second.main == INVALID_ID ? id : it->second.main;
	};
	double offset = -v.at;
	for (size_t i = 0; i <= v.path.size() && offset < sight && !best.has_value(); i++) {
		const RoadLane lane = i == 0 ? v.lane : v.path[i - 1];
		for (auto [it, end] = world.RoadFacilitiesOn(lane.road); it != end; ++it) {
			const Facility &f = world.Facilities().at(it->second);
			if (f.owner != v.owner || !f.Fits(v.vehicles[0].cargo_type) || station_of(it->second) == station_of(v.target) || station_of(it->second) == station_of(v.last_stop)) continue;
			const double stop = offset + StopOnLane(world, f, lane);
			if (stop > -0.05 && stop < sight && (!best.has_value() || stop < best->second)) best = {it->second, std::max(0.0, stop)};
		}
		offset += world.Roads().Get(lane.road)->Length();
	}
	return best;
}

/** Depots of its company that it can use. */
static std::vector<FacilityID> RoadDepotsOf(const World &world, const RoadVehicle &v)
{
	std::vector<FacilityID> depots;
	for (const auto &[id, f] : world.Facilities()) {
		if (f.kind == FacilityKind::RoadDepot && f.owner == v.owner && (!v.IsTram() || world.Roads().Get(f.road)->tram)) depots.push_back(id);
	}
	return depots;
}

/** Drive in or out of a depot. @return True while it is busy with that. */
bool World::TickDepotDoor(TrainID id, RoadVehicle &v, const std::vector<FacilityID> &targets)
{
	if (v.depot == INVALID_ID) return false;
	v.speed = 0;
	if (v.entering) {
		v.status = TrainStatus::Running;
		if (++v.door < rules::DEPOT_DOOR_TICKS) return true;
		v.entering = false;
		v.door = rules::DEPOT_DOOR_TICKS;
		this->LeaveTraffic(id, v);
		v.behind.clear();
		v.path.clear();
		v.status = TrainStatus::InDepot;
		const bool sent = std::exchange(v.to_depot, false);
		if (!sent && v.current_order < v.orders.size() && v.orders[v.current_order].kind == OrderKind::Depot) {
			this->FollowDepotOrder(id, v);
			return true;
		}
		this->RenewRoadVehicle(id, v);
		this->ServiceTrain(v);
		if (!std::exchange(v.life.to_service, false) && sent) {
			v.running = false;
			this->AddTrainNews(NewsType::TrainInDepot, id, v);
		}
		return true;
	}
	if (v.door < rules::DEPOT_DOOR_TICKS) {
		/* On its way out. */
		v.status = TrainStatus::Running;
		if (--v.door == 0) v.depot = INVALID_ID;
		return true;
	}
	if (!v.running || targets.empty()) {
		v.status = v.running ? TrainStatus::NoOrders : TrainStatus::InDepot;
		return true;
	}
	/* Leave when there is a gap in the traffic. */
	const Facility &depot = this->facilities.at(v.depot);
	const Road &road = *this->roads.Get(depot.road);
	RoadLane lane{depot.road, false};
	const double middle = (depot.from + depot.to) / 2;
	const RoadPath path = FindRoadPath(*this, lane, middle, targets, true, v.IsTram());
	lane.reversed = path.reversed;
	if (!road.MayDrive(lane.reversed)) lane.reversed = !lane.reversed;
	const double at = lane.reversed ? road.Length() - middle : middle;
	v.status = TrainStatus::InQueue;
	for (TrainID other : this->traffic.On(lane)) {
		const RoadVehicle &u = this->road_vehicles.at(other);
		const double front = FrontOnLane(*this, u, lane);
		if (front > at - v.Spec().length - 4 - u.speed * 2 && front - u.Spec().length < at + rules::ROAD_GAP) return true;
	}
	v.lane = lane;
	v.at = at;
	v.behind.clear();
	v.path.clear();
	v.target = INVALID_ID;
	v.door--;
	this->EnterTraffic(id, v);
	return true;
}

void World::TickRoadVehicle(TrainID id, RoadVehicle &v)
{
	if (v.wreck_ticks > 0) {
		v.wreck_ticks++;
		return;
	}
	this->TickCarrier(v);
	const bool broken = this->IsBroken(v);
	if (v.InDepot() && v.running && this->TickUnbunching(v)) return;
	const bool has_orders = v.HasGoals();
	if (v.at_station != INVALID_ID) {
		if (this->StaysAtStation(v)) return;
		if (has_orders && this->ProcessOrders(v)) this->PlanRoadService(v);
	}

	std::vector<FacilityID> targets;
	bool depot_order = false, any_depot = false;
	auto skip_order = [&]() {
		this->UpdateTimetable(v, true);
		v.current_order = (v.current_order + 1) % static_cast<uint32_t>(v.orders.size());
		v.lost = false;
	};
	if (v.to_depot) {
		targets = RoadDepotsOf(*this, v);
		if (targets.empty()) v.to_depot = v.life.to_service = false;
	} else if (has_orders && this->ProcessOrders(v)) {
		const Order &order = v.orders[v.current_order];
		depot_order = order.kind == OrderKind::Depot;
		any_depot = depot_order && order.station == INVALID_ID;
		if (any_depot) {
			targets = RoadDepotsOf(*this, v);
			if (targets.empty()) skip_order();
		} else {
			targets = this->PlatformsFor(order.station, v);
			if (targets.empty()) skip_order(); // All its stops are gone, but not its platforms.
		}
	}
	if (this->TickDepotDoor(id, v, targets)) return;
	this->TickOvertaking(id, v);

	/* Where to? */
	const Road &road = *this->roads.Get(v.lane.road);
	if (v.turn_back) {
		if (v.path.empty() || v.path[0] != v.lane.Back()) v.path.assign(1, v.lane.Back());
	} else if (!targets.empty()) {
		const bool known = std::find(targets.begin(), targets.end(), v.target) != targets.end();
		const bool in_sight = known && WayToTarget(*this, v).has_value();
		if (!in_sight && (!known || v.path.size() < 2) && (!v.lost || !known || (this->tick + id) % 40 == 0)) this->PlanRoadVehicle(v, targets);
		/* As in OpenTTD, a vehicle without a depot nearby goes on with the next order. */
		if (any_depot && v.lost) {
			skip_order();
			return;
		}
	}
	std::optional<double> stop = v.turn_back || targets.empty() ? std::nullopt : WayToTarget(*this, v);
	const bool go = v.running && !broken && (!targets.empty() || v.turn_back);

	/* The road, its bends and the junctions. */
	const double sight = v.speed * v.speed / (2 * rules::ROAD_BRAKING) + 12;
	double own_top = v.Spec().top_speed / 3.6;
	if (!v.to_depot && v.current_order < v.orders.size() && v.orders[v.current_order].top_speed > 0) own_top = std::min(own_top, v.orders[v.current_order].top_speed / 3.6);
	FacilityID stop_at = v.target;
	if (stop.has_value() || !v.path.empty()) {
		const Order now = !v.to_depot && has_orders && !v.turn_back && !v.lost ? v.orders[v.current_order] : Order{};
		if (now.via && now.kind == OrderKind::Station && stop.has_value() && *stop < sight - 10) {
			/* It only has to pass here. */
			skip_order();
			stop.reset();
		} else if (const auto call = now.calls && v.running ? StopOnTheWay(*this, v, sight) : std::nullopt; call.has_value() && call->second < stop.value_or(1e9)) {
			stop_at = call->first;
			stop = call->second;
		}
	}
	double limit = own_top, offset = -v.at, standstill = stop.value_or(1e9);
	auto slow_for = [&](double speed, double distance) { limit = std::min(limit, std::sqrt(speed * speed + 2 * rules::ROAD_BRAKING * std::max(0.0, distance))); };
	bool at_crossing = false;
	for (size_t i = 0; i <= v.path.size() && offset < sight; i++) {
		const RoadLane lane = i == 0 ? v.lane : v.path[i - 1];
		const Road &r = *this->roads.Get(lane.road);
		const std::vector<double> &limits = this->traffic.Limits(r, lane);
		if (i == 0) {
			limit = std::min(limit, limits[std::min(limits.size() - 1, static_cast<size_t>(v.at / RoadTraffic::STEP))]);
		} else {
			slow_for(limits[0], offset);
		}
		auto town = this->towns.find(r.town);
		if (town != this->towns.end() && town->second.road_work_months > 0) slow_for(rules::ROAD_WORKS_SPEED, offset);
		const auto &crossings = this->roads.Crossings();
		for (auto it = std::lower_bound(crossings.begin(), crossings.end(), lane.road, [](const LevelCrossing &c, RoadID wanted) { return c.road < wanted; }); it != crossings.end() && it->road == lane.road; ++it) {
			const size_t index = static_cast<size_t>(it - crossings.begin());
			if (index >= this->crossing_states.size() || this->crossing_states[index] == CrossingState::Open) continue;
			const double line = offset + (lane.reversed ? r.Length() - it->road_at : it->road_at) - 4;
			/* Someone who can no longer stop drives on. */
			if (line < 0 || v.speed * v.speed / (2 * rules::ROAD_FULL_BRAKING) > line + 0.5 || line >= standstill) continue;
			standstill = line;
			at_crossing = true;
			stop.reset();
		}
		offset += r.Length();
		if (i < v.path.size()) {
			slow_for(JunctionSpeed(r, lane, *this->roads.Get(v.path[i].road), v.path[i]), offset);
		} else if (offset < standstill) {
			standstill = std::max(0.0, offset - 1);
			stop.reset();
		}
	}
	const double free_limit = limit;

	/* The others. */
	TrainID leader = INVALID_ID;
	bool queueing = false;
	if (!v.overtaking) {
		const double room = this->RoomAhead(id, v, sight, leader) - rules::ROAD_GAP;
		if (leader != INVALID_ID && v.blocked_ticks < rules::ROAD_PATIENCE) {
			const RoadVehicle &u = this->road_vehicles.at(leader);
			if (v.side == 0 && go) this->TryOvertake(id, v, leader, room, std::min(own_top, free_limit));
			if (!v.overtaking) {
				slow_for(u.speed, room);
				if (room < standstill) {
					queueing = room < 0.5 || limit < 0.5;
					if (u.speed == 0) {
						standstill = std::max(0.0, room);
						/* Someone who queues inside a stop can load there as well. */
						auto f = this->facilities.find(stop_at);
						const bool inside = stop.has_value() && f != this->facilities.end() && f->second.TakesCargo() && f->second.road == v.lane.road && *stop < f->second.to - f->second.from - v.Spec().length + 0.5;
						if (!inside) stop.reset();
					}
				}
				if (room <= 0) limit = 0;
			}
		} else if (leader == INVALID_ID) {
			v.blocked_ticks = 0;
		}
		const double to_junction = road.Length() - v.at - rules::ROAD_TURN_REACH;
		if (to_junction > -1 && to_junction < sight && to_junction < standstill && v.blocked_ticks < rules::JUNCTION_PATIENCE && this->GivesWay(id, v)) {
			standstill = std::max(0.0, to_junction);
			stop.reset();
			queueing = true;
		}
	}
	slow_for(0, standstill);
	if (!go) limit = 0;

	/* Engine, brakes and resistance. */
	const VehicleSpec &spec = v.Spec();
	const double mass = spec.mass + v.vehicles[0].CargoMass();
	const double grade = PoseOnLane(road, v.lane, std::clamp(v.at, 0.0, road.Length())).grade;
	if (v.speed > limit) {
		v.speed = std::max(limit, v.speed - rules::ROAD_FULL_BRAKING * TICK_SECONDS);
		v.status = TrainStatus::Braking;
	} else if (limit > 0) {
		const double force = std::min(spec.tractive_effort, spec.power / std::max(v.speed, 1.0));
		const double resistance = mass * (0.075 * (1 + v.speed / 20) + GRAVITY * grade * this->settings.road_slopes / 7) + 3 * v.speed * v.speed;
		/* However steep it is, first gear always goes a little. */
		v.speed = std::min(limit, std::max(v.speed + (force - resistance) / mass * TICK_SECONDS, std::min(v.speed, 1.0) + 0.02));
		v.status = TrainStatus::Running;
	}
	const double step = std::min(v.speed * TICK_SECONDS, standstill);
	if (step <= 0) v.speed = 0;
	v.at += step;
	v.blocked_ticks = queueing && v.speed < 0.3 ? v.blocked_ticks + 1 : v.speed > 1 ? 0 : v.blocked_ticks;

	/* On to the next road. */
	while (!v.path.empty() && v.at >= this->roads.Get(v.lane.road)->Length()) {
		v.at -= this->roads.Get(v.lane.road)->Length();
		v.behind.insert(v.behind.begin(), v.lane);
		if (v.path[0] == v.lane.Back()) v.turn_back = false;
		v.lane = v.path[0];
		v.path.erase(v.path.begin());
		v.overtaking = false;
		this->traffic.Enter(id, v.lane);
	}
	this->TrimRoadVehicle(id, v);

	if (!go) {
		if (broken && v.speed == 0) v.life.broken_for--;
		if (v.speed == 0) v.status = v.running && !broken ? TrainStatus::NoOrders : TrainStatus::Stopped;
		return;
	}
	if (stop.has_value() && standstill - step < 0.05) {
		v.speed = 0;
		v.overtaking = false;
		if (!v.to_depot && !depot_order) {
			this->Arrive(v, stop_at);
			v.last_stop = stop_at;
		} else if (v.side == 0) {
			v.depot = v.target;
			v.entering = true;
			v.door = 0;
		}
		return;
	}
	if (v.lost) {
		v.status = TrainStatus::NoRoute;
	} else if (v.speed < 0.3 && at_crossing) {
		v.status = TrainStatus::AtCrossing;
	} else if (v.speed < 0.3 && queueing) {
		v.status = TrainStatus::InQueue;
	}
}

void World::TickRoadVehicles()
{
	this->TickCrossings();
	std::vector<TrainID> gone;
	for (auto &[id, v] : this->road_vehicles) {
		this->TickRoadVehicle(id, v);
		if (v.wreck_ticks > rules::WRECK_TICKS) gone.push_back(id);
	}
	for (TrainID id : gone) this->RemoveRoadVehicle(id);
}

/* ---- Roads that change. ---- */

/** Pieces of a road that was cut, in the direction of a lane. */
static std::vector<std::pair<RoadLane, double>> PiecesOf(const Road &old, RoadLane lane, const std::map<RoadID, Road> &added)
{
	std::vector<std::pair<RoadLane, double>> pieces; ///< With where they start along the old lane. That is negative when pieces are joined again.
	for (const auto &[id, road] : added) {
		if (road.shape != old.shape || std::min(road.to, old.to) - std::max(road.from, old.from) < 1e-6) continue;
		pieces.emplace_back(RoadLane{id, lane.reversed}, lane.reversed ? old.to - road.to : road.from - old.from);
	}
	std::sort(pieces.begin(), pieces.end(), [](const auto &a, const auto &b) { return a.second < b.second; });
	return pieces;
}

/** Is something on a road that would disappear, instead of only being cut or joined? */
std::string World::RoadInUse(const std::map<RoadID, Road> &gone, const std::map<RoadID, Road> &added) const
{
	for (const auto &[id, road] : gone) {
		/* Trams need their tracks. */
		if (road.tram && std::any_of(added.begin(), added.end(), [&road](const auto &a) { return a.second.shape == road.shape && !a.second.tram; })) {
			for (const auto &[vehicle, v] : this->road_vehicles) {
				if (!v.IsTram()) continue;
				if (v.lane.road == id || std::any_of(v.behind.begin(), v.behind.end(), [id](RoadLane l) { return l.road == id; })) return "There is a tram on these tracks.";
			}
		}
		if (std::any_of(added.begin(), added.end(), [&road](const auto &a) { return a.second.shape == road.shape; })) continue;
		const FacilityID f = RoadFacilityAt(*this, id, 0, road.Length());
		if (f != INVALID_ID) return this->facilities.at(f).name + " stands on this road.";
		for (bool reversed : {false, true}) {
			if (!this->traffic.On({id, reversed}).empty()) return "There is a vehicle on this road.";
		}
	}
	return {};
}

/** Move stops and vehicles to the new pieces of roads that were cut or joined. */
void World::FollowRoads(const std::map<RoadID, Road> &gone, const std::map<RoadID, Road> &added)
{
	for (const auto &[id, road] : gone) {
		this->traffic.Forget(id);
		this->road_works.erase(id);
	}
	if (gone.empty() || (this->road_facilities.empty() && this->road_vehicles.empty())) return;

	for (const auto &[old_id, old] : gone) {
		std::vector<FacilityID> moved;
		for (auto [it, end] = this->road_facilities.equal_range(old_id); it != end; ++it) moved.push_back(it->second);
		this->road_facilities.erase(old_id);
		for (FacilityID id : moved) {
			Facility &f = this->facilities.at(id);
			const double from = old.from + f.from, to = old.from + f.to, middle = (from + to) / 2;
			for (const auto &[new_id, road] : added) {
				if (road.shape != old.shape || middle < road.from || middle > road.to) continue;
				f.road = new_id;
				f.from = std::max(0.0, from - road.from);
				f.to = std::min(road.Length(), to - road.from);
				break;
			}
			this->road_facilities.emplace(f.road, id);
		}
	}

	auto is_gone = [&gone](RoadLane lane) { return gone.contains(lane.road); };
	for (auto &[id, v] : this->road_vehicles) {
		if (v.IsTram() && std::any_of(v.path.begin(), v.path.end(), [&added](RoadLane l) { return added.contains(l.road) && !added.at(l.road).tram; })) v.path.clear();
		if (std::any_of(v.path.begin(), v.path.end(), is_gone)) {
			std::vector<RoadLane> path;
			for (RoadLane l : std::exchange(v.path, {})) {
				if (!is_gone(l)) {
					path.push_back(l);
					continue;
				}
				const std::vector<std::pair<RoadLane, double>> pieces = PiecesOf(gone.at(l.road), l, added);
				if (pieces.empty()) break;
				for (const auto &[piece, start] : pieces) {
					if (path.empty() || path.back() != piece) path.push_back(piece);
				}
			}
			v.path = std::move(path);
		}
		if (!is_gone(v.lane) && std::none_of(v.behind.begin(), v.behind.end(), is_gone)) continue;
		this->LeaveTraffic(id, v);
		std::vector<RoadLane> behind;
		if (is_gone(v.lane)) {
			const std::vector<std::pair<RoadLane, double>> pieces = PiecesOf(gone.at(v.lane.road), v.lane, added);
			size_t on = 0;
			while (on + 1 < pieces.size() && pieces[on + 1].second <= v.at) on++;
			for (size_t i = on; i-- > 0;) behind.push_back(pieces[i].first);
			for (size_t i = pieces.size(); i-- > on + 1;) v.path.insert(v.path.begin(), pieces[i].first);
			if (!pieces.empty() && !v.path.empty() && v.path[0] == pieces[on].first) v.path.erase(v.path.begin());
			if (!pieces.empty()) {
				v.at -= pieces[on].second;
				v.lane = pieces[on].first;
			}
		}
		for (RoadLane l : v.behind) {
			if (!is_gone(l)) {
				behind.push_back(l);
				continue;
			}
			const std::vector<std::pair<RoadLane, double>> pieces = PiecesOf(gone.at(l.road), l, added);
			for (size_t i = pieces.size(); i-- > 0;) behind.push_back(pieces[i].first);
		}
		/* Joined pieces are one lane. */
		std::erase_if(behind, [&v](RoadLane l) { return l == v.lane; });
		behind.erase(std::unique(behind.begin(), behind.end()), behind.end());
		v.behind = std::move(behind);
		v.overtaking = false;
		this->EnterTraffic(id, v);
		this->TrimRoadVehicle(id, v);
	}
}

/* ---- Services. ---- */

/** Send a vehicle that leaves a stop to a depot, when it needs a service and there is one near enough. */
void World::PlanRoadService(RoadVehicle &v)
{
	/* Whoever gives a depot order wants to decide about it. */
	if (v.to_depot || v.HasDepotOrder() || !this->NeedsService(v)) return;
	const RoadPath path = FindRoadPath(*this, v.lane, v.at, RoadDepotsOf(*this, v), false, v.IsTram());
	if (path.found && path.cost <= rules::ROAD_SERVICE_DETOUR * this->ServicesMissed(v)) v.to_depot = v.life.to_service = true;
}

void World::RenewCarrier(TrainID id, Carrier &carrier)
{
	auto it = this->road_vehicles.find(id);
	if (this->ships.contains(id)) {
		this->RenewShip(id, this->ships.at(id));
	} else if (it != this->road_vehicles.end()) {
		this->RenewRoadVehicle(id, it->second);
	} else if (auto plane = this->aircraft.find(id); plane != this->aircraft.end()) {
		this->RenewAircraft(id, plane->second);
	} else {
		this->RenewTrain(id, static_cast<Train &>(carrier));
	}
}

/** Buy a new vehicle for an old one, or another model. */
void World::RenewRoadVehicle(TrainID id, RoadVehicle &v)
{
	const VehicleKind kind = this->ReplacementFor(v, v.vehicles[0]);
	if (kind == VehicleKind::End) return;
	if (!this->CanBuyModel(kind, v.owner)) return this->AddTrainNews(NewsType::RenewalFailed, id, v, 0);
	Vehicle fresh = this->MakeVehicle(kind);
	const Money price = fresh.life.value - v.vehicles[0].life.value;
	const Company &company = this->Owner(v.owner);
	if (this->mode == GameMode::Company && company.money - price < company.renew.money) return this->AddTrainNews(NewsType::RenewalFailed, id, v, 2);
	/* The cargo comes along as far as it fits. */
	std::vector<CargoPacket> &cargo = v.vehicles[0].cargo;
	if (fresh.cargo_type == v.vehicles[0].cargo_type) MovePackets(cargo, fresh.cargo, std::min(CountCargo(cargo), GetVehicleSpec(kind).capacity));
	this->WasteCargo(v.vehicles[0]);
	this->Book(v.owner, LedgerKind::Vehicles, -price);
	v.vehicles[0] = std::move(fresh);
	v.UpdateValue();
}

/* ---- Commands. ---- */

CommandResult World::SendRoadVehicleToDepot(RoadVehicle &v)
{
	if (v.wreck_ticks > 0) return {"This vehicle was hit by a train."};
	if (v.InDepot()) return {"It is in the depot already."};
	const std::vector<FacilityID> depots = RoadDepotsOf(*this, v);
	if (depots.empty()) return {"You have no road depot yet."};
	if (!FindRoadPath(*this, v.lane, v.at, depots, false, v.IsTram()).found) return {"No road leads to a depot of yours."};
	v.to_depot = v.running = true;
	v.life.to_service = false;
	return {};
}

CommandResult World::Run(const BuyRoadVehicle &command, CompanyID company)
{
	auto depot = this->facilities.find(command.depot);
	if (depot == this->facilities.end() || depot->second.kind != FacilityKind::RoadDepot || depot->second.owner != company) return {"Choose one of your road depots first."};
	if (!IsRoadVehicle(command.kind)) return {"This is not a bus, truck or tram."};
	if (GetVehicleSpec(command.kind).tram && !this->roads.Get(depot->second.road)->tram) return {"There are no tram tracks at this depot."};
	if (!this->CanBuyModel(command.kind, company)) return {"This model is not for sale."};
	if (std::count_if(this->road_vehicles.begin(), this->road_vehicles.end(), [company](const auto &v) { return v.second.owner == company; }) >= this->settings.max_road_vehicles) return {"You have the most buses and trucks that a company can have."};
	const Money price = this->ModelPrice(command.kind);
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};

	RoadVehicle v;
	v.owner = company;
	v.vehicles.push_back(this->MakeVehicle(command.kind));
	v.name = v.Prefix() + std::to_string(++this->Owner(company).road_vehicles_bought);
	v.lane = {depot->second.road, false};
	v.at = (depot->second.from + depot->second.to) / 2;
	v.depot = command.depot;
	v.door = rules::DEPOT_DOOR_TICKS;
	v.running = false;
	v.status = TrainStatus::InDepot;
	v.value = price;
	v.built = v.life.serviced = this->tick;
	v.life.service_days = this->Owner(company).road_service_days;
	v.life.service_percent = this->Owner(company).road_service_percent;
	this->Book(company, LedgerKind::Vehicles, -price);
	const TrainID id = this->next_id++;
	this->road_vehicles.emplace(id, std::move(v));
	return {{}, price, id};
}

CommandResult World::Run(const TurnRoadVehicle &command, CompanyID company)
{
	auto it = this->road_vehicles.find(command.vehicle);
	if (it == this->road_vehicles.end() || it->second.owner != company) return {"There is no vehicle."};
	RoadVehicle &v = it->second;
	if (!v.running || v.wreck_ticks > 0 || v.depot != INVALID_ID || v.at_station != INVALID_ID) return {"It can only turn around while it drives."};
	if (v.IsTram()) return {"Trams only turn around where their tracks end."};
	if (!this->roads.Get(v.lane.road)->MayDrive(!v.lane.reversed)) return {"This is a one-way road."};
	v.turn_back = true;
	return {};
}

} // namespace rf
