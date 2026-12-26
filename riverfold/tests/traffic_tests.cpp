/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file traffic_tests.cpp Tests of buses and trucks. */

#include "test.h"
#include "sim/bridge.h"
#include "sim/save.h"
#include "sim/save_mechanics.h"
#include "sim/world.h"

#include <algorithm>
#include <chrono>
#include <map>

using namespace rf;

static CommandResult Do(World &w, const Command &command, CompanyID company = FIRST_COMPANY)
{
	CommandResult result = w.Execute(command, company);
	if (!result.Succeeded()) std::printf("    refused: %s\n", result.error.c_str());
	return result;
}

static ControlPoint OnGround(const World &w, Vec2 p) { return {p, w.Ground().HeightAt(p) + rules::ROAD_DEPTH}; }

static const RoadVehicle &Get(const World &w, TrainID id) { return w.RoadVehicles().at(id); }

/** Two vehicles must never be in the same place, unless one passes the other or squeezes through. */
static void CheckTraffic(const World &w)
{
	std::map<uint32_t, std::vector<std::pair<double, const RoadVehicle *>>> lanes;
	for (const auto &[id, v] : w.RoadVehicles()) {
		CHECK(w.Roads().Get(v.lane.road) != nullptr);
		if (w.Roads().Get(v.lane.road) == nullptr) return;
		CHECK(v.at >= 0 && v.at <= w.Roads().Get(v.lane.road)->Length() + 1e-6);
		CHECK(v.Amount() <= v.Capacity());
		if (v.OnRoad() && v.side == 0) lanes[v.lane.Key()].emplace_back(v.at, &v);
	}
	for (auto &[key, all] : lanes) {
		std::sort(all.begin(), all.end());
		for (size_t i = 1; i < all.size(); i++) {
			const double gap = all[i].first - all[i].second->Length() - all[i - 1].first;
			const bool squeezes = all[i - 1].second->blocked_ticks > rules::JUNCTION_PATIENCE;
			if (gap < -0.5 && !squeezes) {
				std::printf("    %s is %.1f m inside %s\n", all[i - 1].second->name.c_str(), -gap, all[i].second->name.c_str());
			}
			CHECK(gap >= -0.5 || squeezes);
		}
	}
}

static void CheckSave(const World &w)
{
	std::string error;
	auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	World go_on = w;
	for (int i = 0; i < 500; i++) {
		go_on.Tick();
		loaded->Tick();
	}
	CHECK(loaded->Hash() == go_on.Hash());
}

/** One straight road over the plain, with two stops and a depot. */
struct Line {
	RoadID road = INVALID_ID;
	FacilityID first = INVALID_ID, second = INVALID_ID, depot = INVALID_ID;
};

static Line BuildLine(World &w, FacilityKind kind)
{
	Line l;
	l.road = Do(w, BuildRoad{{{OnGround(w, {1250, 1500}), OnGround(w, {1400, 1500}), OnGround(w, {1550, 1500})}}}).id;
	if (w.Roads().Get(l.road) == nullptr) return l;
	auto build = [&](FacilityKind k, double at) { return Do(w, BuildFacility{{k, INVALID_ID, at, 1, l.road}}).id; };
	l.first = build(kind, 40);
	l.second = build(kind, 260);
	l.depot = build(FacilityKind::RoadDepot, 150);
	return l;
}

static TrainID BuyOn(World &w, const Line &l, VehicleKind kind)
{
	const CommandResult bought = Do(w, BuyRoadVehicle{l.depot, kind});
	if (!bought.Succeeded()) return INVALID_ID;
	Do(w, SetOrders{bought.id, {{l.first}, {l.second}}});
	Do(w, SetTrainRunning{bought.id, true});
	return bought.id;
}

TEST(traffic, DrivesBetweenStops)
{
	World w(1, GameMode::Creative);
	const Line l = BuildLine(w, FacilityKind::TruckStop);
	REQUIRE(l.depot != INVALID_ID && l.first != INVALID_ID && l.second != INVALID_ID);
	std::vector<TrainID> trucks;
	for (int i = 0; i < 6; i++) trucks.push_back(BuyOn(w, l, VehicleKind::GrainTruck1));
	std::map<TrainID, uint32_t> arrivals;
	std::map<TrainID, FacilityID> last;
	for (int i = 0; i < 12000; i++) {
		w.Tick();
		if (i % 20 == 0) CheckTraffic(w);
		for (TrainID id : trucks) {
			const FacilityID at = Get(w, id).at_station;
			if (at != INVALID_ID && last[id] != at) {
				arrivals[id]++;
				last[id] = at;
			}
		}
	}
	for (TrainID id : trucks) {
		std::printf("    %s: %u stops. %s\n", Get(w, id).name.c_str(), arrivals[id], DescribeRoadVehicle(w, Get(w, id)).c_str());
		CHECK(arrivals[id] >= 4);
	}
	CheckSave(w);

	/* Nobody takes the road or the stop away under a vehicle. */
	CHECK(!w.Execute(DemolishRoad{l.road}).Succeeded());
	/* To the depot, and sold. */
	const size_t count = w.RoadVehicles().size();
	REQUIRE(Do(w, SendToDepot{trucks[0]}).Succeeded());
	for (int i = 0; i < 4000 && !Get(w, trucks[0]).InDepot(); i++) w.Tick();
	CHECK(Get(w, trucks[0]).InDepot() && !Get(w, trucks[0]).running);
	CHECK(Do(w, SellTrain{trucks[0]}).Succeeded());
	CHECK(w.RoadVehicles().size() == count - 1);
}

TEST(traffic, PassesAndCallsAtStops)
{
	World w(1, GameMode::Creative);
	Do(w, ChangeSetting{SettingID::Breakdowns, 0});
	const Line l = BuildLine(w, FacilityKind::TruckStop);
	const FacilityID middle = Do(w, BuildFacility{{FacilityKind::TruckStop, INVALID_ID, 185, 1, l.road}}).id;
	REQUIRE(l.depot != INVALID_ID && middle != INVALID_ID);
	const TrainID truck = BuyOn(w, l, VehicleKind::GrainTruck1);
	auto arrivals = [&w](FacilityID f) { return w.Facilities().at(f).arrivals; };
	Order via{middle}, to_first{l.first}, to_second{l.second};
	via.via = true;
	Do(w, SetOrders{truck, {to_first, via, to_second, via}});
	for (int i = 0; i < 8000; i++) w.Tick();
	std::printf("    passing: %u, %u and %u stops\n", arrivals(l.first), arrivals(middle), arrivals(l.second));
	CHECK(arrivals(l.first) >= 3 && arrivals(l.second) >= 3 && arrivals(middle) == 0);
	to_first.calls = to_second.calls = true;
	Do(w, SetOrders{truck, {to_first, to_second}});
	const uint32_t before = arrivals(l.first) + arrivals(l.second);
	for (int i = 0; i < 8000; i++) w.Tick();
	const uint32_t ends = arrivals(l.first) + arrivals(l.second) - before;
	std::printf("    calling: %u at the ends, %u in the middle\n", ends, arrivals(middle));
	CHECK(ends >= 6 && arrivals(middle) + 2 >= ends && arrivals(middle) <= ends + 2);
	CheckSave(w);
}

TEST(traffic, FollowsRoadsThatAreCut)
{
	World w(1, GameMode::Creative);
	const Line l = BuildLine(w, FacilityKind::TruckStop);
	REQUIRE(l.depot != INVALID_ID && l.first != INVALID_ID && l.second != INVALID_ID);
	std::vector<TrainID> trucks;
	for (int i = 0; i < 4; i++) trucks.push_back(BuyOn(w, l, VehicleKind::GrainTruck1));
	for (int i = 0; i < 1500; i++) w.Tick();

	const Vec2 at = w.Roads().Get(l.road)->At(200).pos.Flat();
	const RoadNetwork::Place place = w.Roads().Closest(at, 20);
	RoadDraft side{{OnGround(w, at + Vec2{0, 80}), OnGround(w, at)}};
	side.end = {INVALID_ID, place.road, place.at};
	std::map<TrainID, Vec3> before;
	for (TrainID id : trucks) before[id] = PoseOf(w, Get(w, id)).front;
	REQUIRE(Do(w, BuildRoad{side}).Succeeded());
	CHECK(w.Roads().Get(l.road) == nullptr);
	for (TrainID id : trucks) CHECK(Distance(before[id].Flat(), PoseOf(w, Get(w, id)).front.Flat()) < 0.1);
	for (FacilityID f : {l.first, l.second, l.depot}) {
		const Road *road = w.Roads().Get(w.Facilities().at(f).road);
		REQUIRE(road != nullptr);
		CHECK(w.Facilities().at(f).to <= road->Length() + 1e-6);
	}
	CheckTraffic(w);
	CheckSave(w);
	/* And back together. */
	World undone = w;
	CHECK(undone.Undo());
	for (TrainID id : trucks) CHECK(Distance(before[id].Flat(), PoseOf(undone, Get(undone, id)).front.Flat()) < 0.1);
	CHECK(undone.Roads().Get(l.road) != nullptr);
	for (World *world : {&w, &undone}) {
		uint32_t arrived = 0;
		for (int i = 0; i < 5000; i++) {
			world->Tick();
			if (i % 20 == 0) CheckTraffic(*world);
			for (TrainID id : trucks) arrived += Get(*world, id).at_station != INVALID_ID;
		}
		CHECK(arrived > 0);
		for (TrainID id : trucks) CHECK(!Get(*world, id).lost);
	}
	/* No junction inside a stop. */
	const Facility &stop = w.Facilities().at(l.first);
	const Road &road = *w.Roads().Get(stop.road);
	const double middle = (stop.from + stop.to) / 2;
	const Vec2 in_stop = road.At(middle).pos.Flat();
	RoadDraft wrong{{OnGround(w, in_stop + Vec2{0, 80}), OnGround(w, in_stop)}};
	wrong.end = {INVALID_ID, stop.road, middle};
	const RoadPlan plan = PlanRoad(w, wrong);
	REQUIRE(!plan.issues.empty());
	std::printf("    %s %s\n", plan.issues[0].message.c_str(), plan.issues[0].fix.c_str());
}

TEST(traffic, BusesInATown)
{
	World w(1, GameMode::Company);
	const TownID town = w.FoundTown(PlaceTowns(w).at(0));
	REQUIRE(town != INVALID_ID);
	const uint32_t people = w.Towns().at(town).population;
	/* The two stops that are furthest apart but still count for the growth of the town, and a depot. */
	std::vector<FacilityDraft> stops;
	for (const auto &[id, road] : w.Roads().Roads()) {
		const FacilityDraft draft{FacilityKind::BusStop, INVALID_ID, road.Length() / 2, 1, id};
		if (Distance(road.At(draft.middle).pos.Flat(), w.Towns().at(town).centre) < w.Towns().at(town).Radius() - 10 && PlanFacility(w, draft, 1).error.empty()) stops.push_back(draft);
	}
	std::printf("    %zu of %zu streets have room for a stop\n", stops.size(), w.Roads().Roads().size());
	REQUIRE(stops.size() >= 2);
	auto place = [&](const FacilityDraft &d) { return w.Roads().Get(d.road)->At(d.middle).pos.Flat(); };
	std::pair<FacilityDraft, FacilityDraft> best{stops[0], stops[1]};
	for (const FacilityDraft &a : stops) {
		for (const FacilityDraft &b : stops) {
			if (Distance(place(a), place(b)) > Distance(place(best.first), place(best.second))) best = {a, b};
		}
	}
	const FacilityPlan plan = PlanFacility(w, best.first, 1);
	std::printf("    %s: %s %lld pounds\n", plan.facility.name.c_str(), plan.serves.c_str(), static_cast<long long>(plan.total));
	Line l;
	l.first = Do(w, BuildFacility{best.first}).id;
	l.second = Do(w, BuildFacility{best.second}).id;
	for (const auto &[id, road] : w.Roads().Roads()) {
		for (double at = 10; at < road.Length() - 10 && l.depot == INVALID_ID; at += 10) {
			for (int8_t side : {-1, 1}) {
				const FacilityDraft draft{FacilityKind::RoadDepot, INVALID_ID, at, side, id};
				if (l.depot == INVALID_ID && PlanFacility(w, draft, 1).error.empty()) l.depot = Do(w, BuildFacility{draft}).id;
			}
		}
	}
	REQUIRE(l.first != INVALID_ID && l.second != INVALID_ID && l.depot != INVALID_ID);
	std::vector<TrainID> buses;
	for (int i = 0; i < 3; i++) buses.push_back(BuyOn(w, l, VehicleKind::RobinBus));
	/* The same town without buses. */
	World alone = w;
	for (TrainID id : buses) CHECK(alone.Execute(SellTrain{id}).Succeeded());
	const uint16_t slow = w.Towns().at(town).growth_rate;
	for (int i = 0; i < 12 * static_cast<int>(scale::MONTH); i++) {
		w.Tick();
		if (i % 50 == 0) CheckTraffic(w);
	}
	const Town &t = w.Towns().at(town);
	for (TrainID id : buses) std::printf("    %s: %u trips, %lld pounds income, %lld costs. %s\n", Get(w, id).name.c_str(), Get(w, id).trips, static_cast<long long>(Get(w, id).income), static_cast<long long>(Get(w, id).costs), DescribeRoadVehicle(w, Get(w, id)).c_str());
	std::printf("    %u%% of the passengers moved, opinion %d, %u people and then %u, growth rate %u and then %u\n", t.passengers.Percentage(), t.Rating(1), people, t.population, slow, t.growth_rate);
	Money income = 0;
	for (TrainID id : buses) income += Get(w, id).income;
	CHECK(income > 0);
	CHECK(t.passengers.last_moved > 0);
	CHECK(t.growing);
	CheckSave(w);
	for (int i = 0; i < 4 * 12 * static_cast<int>(scale::MONTH); i++) w.Tick();
	for (int i = 0; i < 5 * 12 * static_cast<int>(scale::MONTH); i++) alone.Tick();
	std::printf("    after five years: %u people with buses, %u without\n", w.Towns().at(town).population, alone.Towns().at(town).population);
	/* Chance decides how many houses fit, so look at the speed. In all of eight towns together, those with buses gain more houses. */
	CHECK(w.Towns().at(town).growth_rate < alone.Towns().at(town).growth_rate);
	CheckTraffic(w);
}

TEST(traffic, GrainByTruck)
{
	World w(1, GameMode::Company);
	const auto farm = std::find_if(w.Industries().begin(), w.Industries().end(), [](const Industry &i) { return i.Output(CargoType::Grain) != nullptr; });
	const auto mill = std::find_if(w.Industries().begin(), w.Industries().end(), [](const Industry &i) { return i.Input(CargoType::Grain) != nullptr; });
	REQUIRE(farm != w.Industries().end() && mill != w.Industries().end());
	const Vec2 along = (mill->pos - farm->pos) * (1 / Distance(mill->pos, farm->pos));
	const uint32_t from = static_cast<uint32_t>(farm - w.Industries().begin());
	Line l;
	l.road = Do(w, BuildRoad{{{OnGround(w, farm->pos + along * 60), OnGround(w, mill->pos - along * 60)}}}).id;
	REQUIRE(l.road != INVALID_ID);
	const double length = w.Roads().Get(l.road)->Length();
	auto find = [&](FacilityKind kind, double at, double step) -> FacilityID {
		for (; at > 0 && at < length; at += step) {
			const FacilityDraft draft{kind, INVALID_ID, at, 1, l.road};
			const FacilityPlan plan = PlanFacility(w, draft, 1);
			if (!plan.error.empty()) continue;
			std::printf("    %s at %.0f of %.0f m: %s\n", plan.facility.name.c_str(), at, length, plan.serves.c_str());
			return Do(w, BuildFacility{draft}).id;
		}
		return INVALID_ID;
	};
	l.first = find(FacilityKind::TruckStop, 25, 5);
	l.second = find(FacilityKind::TruckStop, length - 25, -5);
	l.depot = find(FacilityKind::RoadDepot, 80, 5);
	REQUIRE(l.first != INVALID_ID && l.second != INVALID_ID && l.depot != INVALID_ID);
	CHECK(!w.Execute(BuyRoadVehicle{l.depot, VehicleKind::GrainTruck3}).Succeeded()); // Not yet invented.
	const TrainID truck = BuyOn(w, l, VehicleKind::GrainTruck1);
	REQUIRE(truck != INVALID_ID);
	/* The orders of trains work here too, with sharing and depots. */
	REQUIRE(Do(w, SetOrders{truck, {{l.first, OrderLoad::Full}, {l.second}}}).Succeeded());
	Order service;
	service.kind = OrderKind::Depot;
	service.station = l.depot;
	REQUIRE(Do(w, InsertOrder{truck, 2, service}).Succeeded());
	const CommandResult copy = Do(w, CloneTrain{truck, l.depot, true});
	REQUIRE(copy.Succeeded());
	CHECK(Get(w, copy.id).orders.size() == 3 && Get(w, copy.id).sharing == Get(w, truck).sharing);
	Do(w, SetTrainRunning{copy.id, true});
	CHECK(!w.Execute(SetOrders{truck, {{l.first}, {l.depot}}}).Succeeded());

	const uint64_t bought = Get(w, truck).life.serviced;
	for (int i = 0; i < 12 * static_cast<int>(scale::MONTH); i++) {
		w.Tick();
		if (i % 50 == 0) CheckTraffic(w);
	}
	for (TrainID id : {truck, copy.id}) {
		const RoadVehicle &v = Get(w, id);
		std::printf("    %s: %u trips, %lld pounds income, %lld costs. %s\n", v.name.c_str(), v.trips, static_cast<long long>(v.income), static_cast<long long>(v.costs), DescribeRoadVehicle(w, v).c_str());
		CHECK(v.income > 0);
		CHECK(v.life.serviced > bought);
	}
	CHECK(w.Industries()[from].Output(CargoType::Grain)->last_moved + w.Industries()[from].Output(CargoType::Grain)->moved > 0);
	CheckSave(w);
}

TEST(traffic, WreckOnTheCrossing)
{
	World w(1, GameMode::Creative);
	const Line l = BuildLine(w, FacilityKind::TruckStop);
	REQUIRE(l.depot != INVALID_ID && l.first != INVALID_ID && l.second != INVALID_ID);
	const double y = w.Roads().Get(l.road)->At(200).pos.y;
	const TrackPlan plan = PlanTrack(w, {{{{1450, 1300}, y}, {{1450, 1700}, y}}});
	const CommandResult track = Do(w, BuildTrack{plan.draft});
	REQUIRE(track.Succeeded());
	REQUIRE(w.Roads().Crossings().size() == 1);
	const LevelCrossing c = w.Roads().Crossings()[0];
	const FacilityPlan refused = PlanFacility(w, {FacilityKind::TruckStop, INVALID_ID, c.road_at, 1, l.road}, 1);
	std::printf("    %s %s\n", refused.error.c_str(), refused.fix.c_str());
	CHECK(!refused.error.empty());
	std::vector<TrainID> trucks;
	for (int i = 0; i < 4; i++) trucks.push_back(BuyOn(w, l, VehicleKind::GrainTruck1));
	REQUIRE(Do(w, PlaceTrain{track.id}).Succeeded());

	/* Everybody waits for the train. */
	std::map<CrossingState, int> states;
	uint32_t waits = 0;
	for (int i = 0; i < 10000; i++) {
		w.Tick();
		REQUIRE(w.CrossingStates().size() == 1);
		states[w.CrossingStates()[0]]++;
		for (TrainID id : trucks) waits += Get(w, id).status == TrainStatus::AtCrossing;
		if (i % 20 == 0) CheckTraffic(w);
	}
	std::printf("    open %d, closed %d, with a train %d. Trucks waited %u steps\n", states[CrossingState::Open], states[CrossingState::Closed], states[CrossingState::Train], waits);
	CHECK(states[CrossingState::Open] > 1000 && states[CrossingState::Closed] > 0 && states[CrossingState::Train] > 0 && waits > 0);
	for (TrainID id : trucks) CHECK(Get(w, id).wreck_ticks == 0);
	CheckSave(w);

	/* Someone who stands still on the crossing is hit. */
	TrainID victim = INVALID_ID;
	for (int i = 0; i < 10000 && victim == INVALID_ID; i++) {
		w.Tick();
		for (TrainID id : trucks) {
			const RoadVehicle &v = Get(w, id);
			const double line = v.lane.reversed ? w.Roads().Get(l.road)->Length() - c.road_at : c.road_at;
			const double stop = v.at + v.speed * v.speed / (2 * rules::ROAD_FULL_BRAKING);
			if (v.OnRoad() && v.at < line && stop > line + 1 && stop < line + 5) victim = id;
		}
	}
	REQUIRE(victim != INVALID_ID);
	REQUIRE(Do(w, SetTrainRunning{victim, false}).Succeeded());
	for (int i = 0; i < 6000 && Get(w, victim).wreck_ticks == 0; i++) w.Tick();
	CHECK(Get(w, victim).wreck_ticks > 0);
	CHECK(std::any_of(w.News().begin(), w.News().end(), [](const NewsItem &n) { return n.type == NewsType::RoadVehicleHit; }));
	std::printf("    %s %s\n", Get(w, victim).name.c_str(), DescribeRoadVehicle(w, Get(w, victim)).c_str());
	CheckSave(w);
	for (uint32_t i = 0; i <= rules::WRECK_TICKS; i++) w.Tick();
	CHECK(!w.RoadVehicles().contains(victim));
}

TEST(traffic, FoodForTheMountains)
{
	MapSettings settings;
	settings.climate = Climate::Arctic;
	settings.snow_percent = 80;
	World w(11, GameMode::Creative, {4, 4}, settings);
	w.FoundTowns(PlaceTowns(w));
	/* A town on the snow that is hungry, with room for two stops and a depot. */
	for (const auto &[id, t] : w.Towns()) {
		if (!w.NeedsFood(t)) continue;
		std::vector<FacilityDraft> stops;
		for (const auto &[road, r] : w.Roads().Roads()) {
			const FacilityDraft draft{FacilityKind::TruckStop, INVALID_ID, r.Length() / 2, 1, road};
			const FacilityPlan plan = PlanFacility(w, draft, 1);
			if (r.town == id && plan.error.empty()) stops.push_back(draft);
		}
		auto takes_food = [&w](const FacilityDraft &d) { return w.Consumes(PlanFacility(w, d, 1).facility, CargoType::Food); };
		const auto shop = std::find_if(stops.begin(), stops.end(), takes_food);
		if (shop == stops.end() || stops.size() < 2) continue;
		Line l;
		l.second = Do(w, BuildFacility{*shop}).id;
		l.first = Do(w, BuildFacility{shop == stops.begin() ? stops.back() : stops.front()}).id;
		for (const auto &[road, r] : w.Roads().Roads()) {
			for (double at = 10; r.town == id && at < r.Length() - 10 && l.depot == INVALID_ID; at += 10) {
				const FacilityDraft draft{FacilityKind::RoadDepot, INVALID_ID, at, 1, road};
				if (PlanFacility(w, draft, 1).error.empty()) l.depot = Do(w, BuildFacility{draft}).id;
			}
		}
		if (l.first == INVALID_ID || l.second == INVALID_ID || l.depot == INVALID_ID) continue;
		CHECK(w.Facilities().at(l.second).town == id);
		/* Food from elsewhere waits at the first stop. */
		const CommandResult bought = Do(w, BuyRoadVehicle{l.depot, VehicleKind::FoodTruck1});
		REQUIRE(bought.Succeeded());
		CHECK(Do(w, SetOrders{bought.id, {{l.first, OrderLoad::IfPossible, OrderUnload::None}, {l.second, OrderLoad::None}}}).Succeeded());
		CHECK(Do(w, SetTrainRunning{bought.id, true}).Succeeded());
		for (int i = 0; i < 3 * static_cast<int>(scale::MONTH) && t.last_food == 0; i++) {
			StationCargo &c = MechanicsAccess::Facilities(w).at(l.first).Cargo(CargoType::Food);
			if (c.packets.empty()) c.packets.push_back({CargoType::Food, 20, l.first, w.Facilities().at(l.first).pos});
			CHECK(!t.growing);
			w.Tick();
		}
		std::printf("    %s, %u people, got %u t of food and grows: %d\n", t.name.c_str(), t.population, t.last_food, t.growing);
		CHECK(t.last_food > 0);
		CHECK(t.growing);
		return;
	}
	CHECK(false); // No such town.
}

TEST(traffic, OneWayRoads)
{
	World w(1, GameMode::Creative);
	const Line l = BuildLine(w, FacilityKind::TruckStop);
	REQUIRE(l.depot != INVALID_ID && l.first != INVALID_ID && l.second != INVALID_ID);
	const TrainID truck = BuyOn(w, l, VehicleKind::GrainTruck1);
	for (int i = 0; i < 400; i++) w.Tick();
	REQUIRE(Get(w, truck).OnRoad());
	const RoadLane lane = Get(w, truck).lane;
	const int8_t along = lane.reversed ? -1 : 1;
	/* Not against the traffic that is there. */
	CHECK(!w.Execute(SetRoadDirection{lane.road, static_cast<int8_t>(-along)}).Succeeded());
	REQUIRE(Do(w, SetRoadDirection{lane.road, along}).Succeeded());
	CHECK(!w.Execute(TurnRoadVehicle{truck}).Succeeded());
	/* A dead end still lets it out. */
	uint32_t visits = 0;
	FacilityID last = INVALID_ID;
	for (int i = 0; i < 12000; i++) {
		w.Tick();
		const FacilityID at = Get(w, truck).at_station;
		if (at != INVALID_ID && at != last) visits++, last = at;
	}
	std::printf("    %u stops on a one-way road without a way back\n", visits);
	CHECK(visits >= 4);
	CheckSave(w);

	/* The side of the road can change when all vehicles are gone. */
	CHECK(!w.Execute(ChangeSetting{SettingID::DriveLeft, 1}).Succeeded());
	World empty(1, GameMode::Creative);
	CHECK(Do(empty, ChangeSetting{SettingID::DriveLeft, 1}).Succeeded());
}

TEST(traffic, TheSmallUfo)
{
	World w(1, GameMode::Creative);
	const Line l = BuildLine(w, FacilityKind::TruckStop);
	REQUIRE(l.depot != INVALID_ID);
	const TrainID truck = BuyOn(w, l, VehicleKind::GrainTruck1);
	for (int i = 0; i < 400; i++) w.Tick();
	Visitor ufo;
	ufo.kind = VisitorKind::SmallUfo;
	ufo.stage = VisitorStage::Attacking;
	ufo.pos = Get(w, truck).OnRoad() ? w.Roads().Get(Get(w, truck).lane.road)->At(0).pos.Flat() + Vec2{300, 300} : Vec2{300, 300};
	ufo.height = 200;
	ufo.target = truck;
	MechanicsAccess::Visitors(w).emplace(900000, ufo);
	bool hit = false;
	for (int i = 0; i < 6000 && !MechanicsAccess::Visitors(w).empty(); i++) {
		w.Tick();
		auto it = w.RoadVehicles().find(truck);
		hit |= it != w.RoadVehicles().end() && it->second.wreck_ticks > 0;
	}
	CHECK(hit);
	CHECK(MechanicsAccess::Visitors(w).empty());
	CHECK(std::any_of(w.News().begin(), w.News().end(), [](const NewsItem &n) { return n.type == NewsType::UfoHitsVehicle; }));
	for (int i = 0; i < 4000; i++) w.Tick();
	CHECK(w.RoadVehicles().empty());
	CheckSave(w);
}

TEST(traffic, TrucksForEachClimate)
{
	for (Climate climate : {Climate::Temperate, Climate::Arctic, Climate::Tropic, Climate::Toyland}) {
		MapSettings settings;
		settings.climate = climate;
		const World w(1, GameMode::Creative, {4, 4}, settings);
		CHECK(w.CanBuyModel(VehicleKind::RobinBus, FIRST_COMPANY) == (climate != Climate::Toyland));
		/* Each cargo that is there can go by road, and nothing else can. */
		std::array<bool, CARGO_TYPES> road{};
		for (size_t i = 0; i < VEHICLE_KINDS; i++) {
			const VehicleKind kind = static_cast<VehicleKind>(i);
			if (IsRoadVehicle(kind) && w.CanBuyModel(kind, FIRST_COMPANY)) road[static_cast<size_t>(GetVehicleSpec(kind).cargo)] = true;
		}
		for (size_t i = 0; i < CARGO_TYPES; i++) CHECK(road[i] == ((ClimatesWith(static_cast<CargoType>(i)) & ClimateBit(climate)) != 0));
	}
	CHECK(IsRoadVehicle(VehicleKind::WaterTruck3) && !IsRoadVehicle(VehicleKind::WaterTanker) && !IsRoadVehicle(VehicleKind::Raven));
	CHECK(GetVehicleSpec(VehicleKind::BubbleTruck3).cargo == CargoType::Bubbles && GetVehicleSpec(VehicleKind::ToyTruck1).cargo == CargoType::Toys);
	CHECK(GetVehicleSpec(VehicleKind::GoldTruck1).cargo == CargoType::Gold && GetVehicleSpec(VehicleKind::WaterTruck3).cargo == CargoType::Water);
}

/** A bus stop beside a railway station is a part of it. */
TEST(traffic, BusStopAtTheStation)
{
	World w(1, GameMode::Creative);
	const Line l = BuildLine(w, FacilityKind::BusStop);
	REQUIRE(l.first != INVALID_ID && l.second != INVALID_ID && l.depot != INVALID_ID);
	/* A railway platform beside the stop joins it. */
	auto rail_at = [&w](double x) { return ControlPoint{{x, 1518}, w.Ground().HeightAt({x, 1518}) + 0.6}; };
	TrackDraft track;
	track.points = {rail_at(1180), rail_at(1400), rail_at(1620)};
	const SectionID section = Do(w, BuildTrack{track}).id;
	REQUIRE(w.GetSection(section) != nullptr);
	const Vec2 stop = w.Facilities().at(l.first).pos;
	double middle = 0;
	for (double at = 0; at < w.GetSection(section)->alignment.Length(); at += 2) {
		if (Distance(w.GetSection(section)->alignment.AtDistance(at).pos.Flat(), stop) < Distance(w.GetSection(section)->alignment.AtDistance(middle).pos.Flat(), stop)) middle = at;
	}
	const FacilityID platform = Do(w, BuildFacility{{FacilityKind::Station, section, middle, -1}}).id;
	REQUIRE(platform != INVALID_ID);
	CHECK(w.Facilities().at(platform).main == l.first);
	CHECK(w.Facilities().at(l.first).Has(FacilityKind::Station) && w.Facilities().at(l.first).Catchment() == rules::CATCHMENT);
	CHECK(w.Facilities().at(l.first).Handles(CargoType::Coal) && !w.Facilities().at(l.first).Fits(CargoType::Coal));
	/* The part with the bus stop still reaches less far. */
	const Vec2 beyond = stop - Vec2{0, rules::CATCHMENT - 2};
	CHECK(!w.Facilities().at(l.first).IsWithin(beyond, w.Facilities().at(l.first).Catchment()));
	CHECK(Do(w, DemolishFacility{platform}).Succeeded());
	CHECK(!w.Facilities().at(l.first).Has(FacilityKind::Station));

	const FacilityPlan apart = PlanFacility(w, {FacilityKind::TruckStop, INVALID_ID, w.Facilities().at(l.first).to + 20, 1, w.Facilities().at(l.first).road, INVALID_ID, true});
	FacilityDraft draft{FacilityKind::TruckStop, INVALID_ID, w.Facilities().at(l.first).to + 20, 1, w.Facilities().at(l.first).road};
	CHECK(apart.error.empty() && apart.facility.main == INVALID_ID);
	const FacilityID yard = Do(w, BuildFacility{draft}).id;
	REQUIRE(yard != INVALID_ID);
	const Facility &station = w.Facilities().at(l.first);
	CHECK(w.Facilities().at(yard).main == l.first && w.Facilities().at(yard).name == station.name);
	CHECK(station.Handles(CargoType::Passengers) && station.Handles(CargoType::Mail) && !station.Fits(CargoType::Mail));
	CHECK(w.PlatformsOf(l.first).size() == 2);

	/* A bus and a truck go to the same station, each to its own stop. */
	const TrainID bus = BuyOn(w, l, VehicleKind::RobinBus);
	const TrainID truck = Do(w, BuyRoadVehicle{l.depot, VehicleKind::MailTruck1}).id;
	CHECK(w.PlatformsFor(l.first, Get(w, bus)) == std::vector<FacilityID>{l.first});
	CHECK(w.PlatformsFor(l.first, Get(w, truck)) == std::vector<FacilityID>{yard});
	Order order;
	order.station = l.first;
	CHECK(Do(w, SetOrders{truck, {order}}).Succeeded());
	order.station = l.second;
	CHECK(!w.Execute(SetOrders{truck, {order}}).Succeeded());
	uint32_t visits = 0;
	for (int i = 0; i < 6000; i++) {
		w.Tick();
		visits += Get(w, bus).at_station == l.first;
	}
	CHECK(visits > 0);
	CheckSave(w);

	/* Without its first stop, the station goes on with the other, and the bus skips it. */
	for (int i = 0; i < 4000 && !w.Execute(DemolishFacility{l.first}).Succeeded(); i++) w.Tick();
	REQUIRE(w.Facilities().contains(l.first) && !w.Facilities().contains(yard));
	CHECK(w.Facilities().at(l.first).kind == FacilityKind::TruckStop);
	CHECK(w.PlatformsFor(l.first, Get(w, bus)).empty());
	for (int i = 0; i < 3000; i++) w.Tick();
	CheckSave(w);
}

/** A stop that is full costs more, so that vehicles choose another one of the station. */
TEST(traffic, FullStopsCostMore)
{
	World w(1, GameMode::Creative);
	const Line l = BuildLine(w, FacilityKind::BusStop);
	REQUIRE(l.first != INVALID_ID && l.second != INVALID_ID && l.depot != INVALID_ID);
	const TrainID bus = BuyOn(w, l, VehicleKind::RobinBus);
	const Facility stop = w.Facilities().at(l.second);
	auto cost = [&](bool reversed) { return FindRoadPath(w, {stop.road, reversed}, 0, {l.second}, false).cost; };
	const double before[2] = {cost(false), cost(true)};
	double empty = 0, full = 0;
	for (int i = 0; i < 20000 && full == 0; i++) {
		w.Tick();
		if (Get(w, bus).at_station != l.second) continue;
		empty = before[Get(w, bus).lane.reversed];
		full = cost(Get(w, bus).lane.reversed);
	}
	std::printf("    %.0f with an empty stop, %.0f with a bus in it\n", empty, full);
	CHECK(full > empty && full <= empty + 800);
}

TEST(traffic, TramsNeedTracks)
{
	World w(1, GameMode::Creative);
	const Line l = BuildLine(w, FacilityKind::BusStop);
	REQUIRE(l.first != INVALID_ID && l.second != INVALID_ID && l.depot != INVALID_ID);
	CHECK(!w.Execute(BuyRoadVehicle{l.depot, VehicleKind::WagtailTram}).Succeeded());
	/* A side road without tracks, which cuts the road between the stops. */
	const double x = w.Roads().Get(l.road)->At(90).pos.x;
	RoadDraft side{{OnGround(w, {x, 1500}), OnGround(w, {x, 1580})}};
	side.start = {INVALID_ID, l.road, 90};
	REQUIRE(Do(w, BuildRoad{side}).Succeeded());
	const RoadID depot_road = w.Facilities().at(l.depot).road, first_road = w.Facilities().at(l.first).road;
	REQUIRE(depot_road != first_road);
	CHECK(Do(w, SetTramTracks{depot_road}).Succeeded());
	CHECK(!w.Execute(SetTramTracks{depot_road}).Succeeded());
	CHECK(!w.Execute(SetRoadDirection{depot_road, 1}).Succeeded());

	/* Tracks to one stop only. */
	const TrainID tram = Do(w, BuyRoadVehicle{l.depot, w.CanBuyModel(VehicleKind::KingfisherTram, 1) ? VehicleKind::KingfisherTram : VehicleKind::WagtailTram}).id;
	REQUIRE(tram != INVALID_ID);
	CHECK(Get(w, tram).IsTram() && !Get(w, tram).IsBus() && Get(w, tram).name == "Tram 1");
	CHECK(!w.Execute(SetOrders{tram, {{l.first}, {l.second}}}).Succeeded());
	CHECK(Do(w, SetTramTracks{first_road}).Succeeded());
	CHECK(Do(w, SetOrders{tram, {{l.first}, {l.second}}}).Succeeded());
	Do(w, SetTrainRunning{tram, true});
	const TrainID bus = BuyOn(w, l, VehicleKind::RobinBus);
	std::map<TrainID, int> arrivals;
	std::map<TrainID, FacilityID> last;
	bool off_tracks = false, torn = false;
	for (int i = 0; i < 12000; i++) {
		w.Tick();
		if (i % 20 == 0) CheckTraffic(w);
		for (TrainID id : {tram, bus}) {
			const FacilityID at = Get(w, id).at_station;
			if (at != INVALID_ID && last[id] != at) {
				arrivals[id]++;
				last[id] = at;
			}
		}
		const RoadVehicle &v = Get(w, tram);
		off_tracks |= !w.Roads().Get(v.lane.road)->tram;
		if (v.depot != INVALID_ID) continue;
		const std::vector<RoadVehiclePose> parts = PartsOf(w, v);
		const double part = v.Spec().length / v.Spec().parts;
		CHECK(parts.size() == v.Spec().parts);
		for (size_t p = 0; p + 1 < parts.size(); p++) torn |= Distance(parts[p].rear.Flat(), parts[p + 1].front.Flat()) > part - v.Spec().bogie_spacing + 0.5;
	}
	std::printf("    %d stops by tram, %d by bus. %s\n", arrivals[tram], arrivals[bus], DescribeRoadVehicle(w, Get(w, tram)).c_str());
	CHECK(arrivals[tram] >= 4 && arrivals[bus] >= 4);
	CHECK(!off_tracks && !torn);
	CHECK(!w.Execute(TurnRoadVehicle{tram}).Succeeded());
	CHECK(!w.Execute(SetTramTracks{Get(w, tram).lane.road, false}).Succeeded());
	CheckSave(w);

	/* Without its tracks it is lost, and does not leave them. */
	const RoadID other = Get(w, tram).lane.road == depot_road ? first_road : depot_road;
	bool removed = false;
	for (int i = 0; i < 4000 && !removed; i++) {
		w.Tick();
		const RoadID away = Get(w, tram).lane.road == depot_road ? first_road : depot_road;
		if (away == other) removed = w.Execute(SetTramTracks{away, false}).Succeeded();
	}
	CHECK(removed);
	for (int i = 0; i < 3000; i++) {
		w.Tick();
		CHECK(w.Roads().Get(Get(w, tram).lane.road)->tram);
	}
	std::printf("    %s\n", DescribeRoadVehicle(w, Get(w, tram)).c_str());
}

TEST(traffic, BridgesHaveKinds)
{
	/* The table of OpenTTD: a length of 64 m is two tiles between the ends. */
	CHECK(SuitsBridge(BridgeKind::Concrete, 64, 1950) && !SuitsBridge(BridgeKind::Concrete, 90, 1950));
	CHECK(!SuitsBridge(BridgeKind::Tube, 200, 1994) && SuitsBridge(BridgeKind::Tube, 200, 1995));
	CHECK(ChooseBridge(BridgeKind::Any, 400, 1950, rules::FAST_TRACK) == BridgeKind::HeavyCable);
	CHECK(ChooseBridge(BridgeKind::Timber, 400, 1950, rules::FAST_TRACK) == BridgeKind::Timber);
	CHECK(ChooseBridge(BridgeKind::Arch, 400, 1950, rules::FAST_ROAD) == BridgeKind::HeavyCable);
	CHECK(ChooseBridge(BridgeKind::Any, 400, 1920, rules::FAST_ROAD) == BridgeKind::Timber);
	CHECK(BridgesFor(60, 1950).back() == BridgeKind::Girder);

	World w(1, GameMode::Creative);
	Do(w, ChangeSetting{SettingID::Breakdowns, 0});
	/* A road over the plain on a viaduct of timber. */
	RoadDraft draft{{OnGround(w, {1250, 1500}), OnGround(w, {1320, 1500}), OnGround(w, {1400, 1500}), OnGround(w, {1480, 1500}), OnGround(w, {1550, 1500})}};
	draft.points[2].height += 6;
	draft.mode = StructureMode::Viaduct;
	draft.bridge = BridgeKind::Timber;
	const RoadPlan cheap = PlanRoad(w, draft);
	draft.bridge = BridgeKind::Any;
	const RoadPlan usual = PlanRoad(w, draft);
	REQUIRE(cheap.CanBuild() && usual.CanBuild());
	CHECK(cheap.total < usual.total);
	draft.bridge = BridgeKind::Timber;
	const RoadID road = Do(w, BuildRoad{draft}).id;
	REQUIRE(w.Roads().Get(road) != nullptr);
	auto kind = [&] { return BridgeSpeedAt(w.Roads().Get(road)->shape->spans, 150); };
	CHECK(kind() == 32);
	const FacilityID first = Do(w, BuildFacility{{FacilityKind::TruckStop, INVALID_ID, 20, 1, road}}).id, second = Do(w, BuildFacility{{FacilityKind::TruckStop, INVALID_ID, 280, 1, road}}).id;
	const FacilityID depot = Do(w, BuildFacility{{FacilityKind::RoadDepot, INVALID_ID, 55, 1, road}}).id;
	REQUIRE(first != INVALID_ID && second != INVALID_ID && depot != INVALID_ID);
	const TrainID truck = Do(w, BuyRoadVehicle{depot, VehicleKind::GrainTruck1}).id;
	Do(w, SetOrders{truck, {Order{first}, Order{second}}});
	Do(w, SetTrainRunning{truck, true});
	auto fastest = [&] {
		double speed = 0;
		for (int i = 0; i < 3000; i++) {
			w.Tick();
			if (Get(w, truck).at > 120 && Get(w, truck).at < 180) speed = std::max(speed, Get(w, truck).speed * 3.6);
		}
		return speed;
	};
	const double slow = fastest();
	CHECK(slow > 25 && slow < 32.01);
	CheckSave(w);

	CHECK(!w.Execute(ReplaceBridge{true, road, 150, BridgeKind::Tube}).Succeeded());
	CHECK(!w.Execute(ReplaceBridge{true, road, 5, BridgeKind::HeavyCable}).Succeeded());
	CHECK(!w.Execute(ReplaceBridge{true, road, 150, BridgeKind::Timber}).Succeeded());
	CHECK(Do(w, ReplaceBridge{true, road, 150, BridgeKind::HeavyCable}).Succeeded());
	CHECK(kind() == 112);
	CHECK(fastest() > slow + 5);

	/* No longer than the settings say. */
	Do(w, ChangeSetting{SettingID::LongestBridge, 5});
	const RoadPlan refused = PlanRoad(w, draft);
	CHECK(std::any_of(refused.issues.begin(), refused.issues.end(), [](const Issue &i) { return i.type == IssueType::Structure; }));
}
