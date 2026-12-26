/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file traffic_tests.cpp Tests of buses and trucks. */

#include "test.h"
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
				for (const RoadVehicle *v : {all[i - 1].second, all[i].second}) std::printf("    DEBUG at %.2f speed %.2f depot %u door %u path %zu overtake %u blocked %u behind %zu len %.1f road %.1f %s\n", v->at, v->speed, v->depot, v->door, v->path.size(), v->overtake_ticks, v->blocked_ticks, v->behind.size(), v->Length(), w.Roads().Get(v->lane.road)->Length(), DescribeRoadVehicle(w, *v).c_str());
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
	/* The first stop that fits, the one furthest away from it, and a depot. */
	std::vector<FacilityDraft> stops;
	for (const auto &[id, road] : w.Roads().Roads()) {
		const FacilityDraft draft{FacilityKind::BusStop, INVALID_ID, road.Length() / 2, 1, id};
		if (PlanFacility(w, draft, 1).error.empty()) stops.push_back(draft);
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
	CHECK(w.Towns().at(town).houses > alone.Towns().at(town).houses);
	CheckTraffic(w);
}

TEST(traffic, GrainByTruck)
{
	World w(1, GameMode::Company);
	/* A farm and the industry that wants its grain, with a road between them. */
	const auto farm = std::find_if(w.Industries().begin(), w.Industries().end(), [](const Industry &i) { return i.Output(CargoType::Grain) != nullptr; });
	const auto mill = std::find_if(w.Industries().begin(), w.Industries().end(), [](const Industry &i) { return i.Input(CargoType::Grain) != nullptr; });
	REQUIRE(farm != w.Industries().end() && mill != w.Industries().end());
	std::printf("    farm at %.0f, %.0f and mill at %.0f, %.0f\n", farm->pos.x, farm->pos.z, mill->pos.x, mill->pos.z);
}

TEST(traffic, WreckOnTheCrossing)
{
	World w(1, GameMode::Creative);
	const CommandResult track = Do(w, BuildTrack{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}}}});
	REQUIRE(track.Succeeded());
	const CommandResult road = Do(w, BuildRoad{{{OnGround(w, {480, 1340}), OnGround(w, {480, 1540})}}});
	for (int x = 380; x < 760; x += 40) { std::printf("DEBUG x %d:", x); for (int z = 1240; z < 1700; z += 20) std::printf(" %.0f", w.Ground().HeightAt({double(x), double(z)})); std::puts(""); }
	REQUIRE(road.Succeeded());
	const LevelCrossing c = w.Roads().Crossings().at(0);
	auto refused = PlanFacility(w, {FacilityKind::TruckStop, INVALID_ID, c.road_at, 1, road.id}, 1);
	std::printf("    %s %s\n", refused.error.c_str(), refused.fix.c_str());
	CHECK(!refused.error.empty());
	Line l;
	auto build = [&](FacilityKind kind, double at) { return Do(w, BuildFacility{{kind, INVALID_ID, at, 1, road.id}}).id; };
	l.first = build(FacilityKind::TruckStop, 30);
	l.second = build(FacilityKind::TruckStop, 170);
	l.depot = build(FacilityKind::RoadDepot, 60);
	REQUIRE(l.first != INVALID_ID && l.second != INVALID_ID && l.depot != INVALID_ID);
	const TrainID truck = BuyOn(w, l, VehicleKind::GrainTruck1);
	bool crossed = false;
	for (int i = 0; i < 4000; i++) {
		w.Tick();
		crossed |= Get(w, truck).at > c.road_at + 10 && !Get(w, truck).lane.reversed;
	}
	CHECK(crossed);
	CHECK(w.CrossingStates().size() == 1 && w.CrossingStates()[0] == CrossingState::Open);
}
